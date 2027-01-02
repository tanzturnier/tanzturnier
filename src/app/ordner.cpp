#include "ordner.h"

#include "daten/dateisperre.h"
#include "daten/speicher.h"
#include "kern/regelfassung.h"
#include "kern/testmodus.h"

#include "daten/sicherung.h"
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <QUuid>

#include <algorithm>
#include <filesystem>
#include <memory>

namespace tz::ordner {

namespace {

const char *const kSchluessel = "veranstaltungen/ordner";

QString dateiname(QString text)
{
    static const QRegularExpression verboten(QStringLiteral("[\\\\/:*?\"<>|\\x00-\\x1f]"));
    text.replace(verboten, QStringLiteral("-"));
    text = text.simplified();
    while (text.startsWith(QLatin1Char('.')))
        text.remove(0, 1);
    text = text.left(80);
    // Der Name wird auch zum Ordner; Windows verträgt dort keinen Punkt am Ende („… e.V.“).
    while (text.endsWith(QLatin1Char('.')) || text.endsWith(QLatin1Char(' ')))
        text.chop(1);
    return text;
}

const QString kMuster = QStringLiteral("*.") + QLatin1String(kEndung);

QFileInfoList veranstaltungsdateien(const QString &ordner)
{
    return QDir(ordner).entryInfoList({kMuster}, QDir::Files | QDir::Readable, QDir::Name);
}

// Reines Umbenennen: QFile::rename würde notfalls kopieren und könnte halbe Stände hinterlassen.
bool verschiebe(const QString &von, const QString &nach, QString *fehler)
{
    std::error_code ec;
    std::filesystem::rename(QFileInfo(von).filesystemAbsoluteFilePath(), QFileInfo(nach).filesystemAbsoluteFilePath(), ec);
    if (ec && fehler)
        *fehler = QString::fromLocal8Bit(ec.message());
    return !ec;
}

} // namespace

QString standardOrdner()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
        .filePath(QStringLiteral("Tanzturnier/Veranstaltungen"));
}

QString gemerkterOrdner()
{
    if (const QString fest = qEnvironmentVariable("TANZTURNIER_VERANSTALTUNGEN"); !fest.isEmpty())
        return fest;
    const QString p = QSettings().value(QLatin1String(kSchluessel)).toString();
    return p.isEmpty() ? standardOrdner() : p;
}

void merkeOrdner(const QString &pfad)
{
    QSettings().setValue(QLatin1String(kSchluessel), pfad);
}

void warteAufZugriff(const QString &ordner, const std::function<void()> &dauertAn, int geduldMs, const std::function<void()> &zugriff)
{
    const std::unique_ptr<QThread> faden(QThread::create([&] {
        if (zugriff)
            zugriff();
        else
            QDir(ordner).entryList(QDir::AllEntries | QDir::NoDotAndDotDot); // nur auflisten, nichts lesen
    }));
    QEventLoop schleife;
    bool fertig = false;
    QObject::connect(faden.get(), &QThread::finished, &schleife, [&] {
        fertig = true;
        schleife.quit();
    });
    if (dauertAn)
        QTimer::singleShot(geduldMs, &schleife, dauertAn);
    faden->start();
    while (!fertig) // auch nach einem „Beenden“: Der Faden muss vor dem Aufräumen fertig sein
        schleife.exec();
    faden->wait();
}

QList<Veranstaltungseintrag> liste(const QString &ordner)
{
    QList<Veranstaltungseintrag> l;
    QFileInfoList dateien = veranstaltungsdateien(ordner);
    for (const QFileInfo &u : QDir(ordner).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
        if (!u.fileName().endsWith(QStringLiteral(".sicherungen"))) // Sicherungen sind keine eigenen Veranstaltungen
            dateien += veranstaltungsdateien(u.absoluteFilePath());
    const QString oben = QDir(ordner).absolutePath();
    for (const QFileInfo &f : std::as_const(dateien)) {
        Veranstaltungseintrag e;
        e.pfad = f.absoluteFilePath();
        e.geaendert = f.lastModified();
        Veranstaltungskopf k; // nicht die ganze Veranstaltung: Die Liste entsteht bei jedem Start neu
        if (ladeKopf(e.pfad, k, &e.fehler)) {
            e.titel = k.titel;
            e.datumVon = k.datumVon;
            e.datumBis = k.datumBis;
            e.ort = k.ort;
            e.turniere = k.turniere;
            e.kennung = k.kennung;
        } else if (f.absolutePath() != oben && !imEigenenOrdner(e.pfad)) {
            continue; // fremde JSON-Datei in einem Unterordner
        } else {
            e.lesbar = false;
            e.neueresFormat = k.neueresFormat;
        }
        if (e.titel.isEmpty())
            e.titel = f.completeBaseName();
        l.append(e);
    }
    std::stable_sort(l.begin(), l.end(), [](const Veranstaltungseintrag &a, const Veranstaltungseintrag &b) {
        if (a.datumVon.isEmpty() != b.datumVon.isEmpty())
            return b.datumVon.isEmpty();
        if (a.datumVon != b.datumVon)
            return a.datumVon > b.datumVon;
        return a.titel.localeAwareCompare(b.titel) < 0;
    });
    return l;
}

QStringList anNachbartagen(const QList<Veranstaltungseintrag> &liste, const QDate &von, const QDate &bis, const QString &ausser)
{
    QStringList r;
    const QDate ende = bis.isValid() ? bis : von;
    if (!von.isValid())
        return r;
    for (const Veranstaltungseintrag &e : liste) {
        const QDate a = QDate::fromString(e.datumVon, Qt::ISODate), b = QDate::fromString(e.datumBis, Qt::ISODate);
        if ((!ausser.isEmpty() && e.pfad == ausser) || !e.lesbar || !a.isValid() || istTesttitel(e.titel.toStdString()))
            continue;
        if ((b.isValid() ? b : a).addDays(1) == von || ende.addDays(1) == a)
            r << e.titel;
    }
    return r;
}

QString freierPfad(const QString &ordner, const QString &titel, const QString &datum)
{
    return freierPfadFuer(ordner, dateiname(datum.isEmpty() ? titel : datum + QLatin1Char(' ') + titel));
}

QString freierPfadFuer(const QString &ordner, const QString &name)
{
    const QString basis = name.isEmpty() ? QStringLiteral("Veranstaltung") : name;
    const QDir dir(ordner);
    const QString endung = QStringLiteral(".") + QLatin1String(kEndung);
    QString frei = basis;
    // Auch eine noch nicht eingeordnete Datei gleichen Namens belegt ihn.
    for (int i = 2; QFileInfo::exists(dir.filePath(frei)) || QFileInfo::exists(dir.filePath(frei + endung)); ++i)
        frei = QStringLiteral("%1 (%2)").arg(basis).arg(i);
    return dir.filePath(frei + QLatin1Char('/') + frei + endung);
}

bool imEigenenOrdner(const QString &pfad)
{
    const QFileInfo f(pfad);
    return QDir(f.absolutePath()).dirName() == f.completeBaseName();
}

QString ordnerVon(const QString &pfad)
{
    const QString dort = QFileInfo(pfad).absolutePath();
    return imEigenenOrdner(pfad) ? QFileInfo(dort).absolutePath() : dort;
}

QString hindernis(const QString &ordner)
{
    QFileInfo f(QDir::cleanPath(QDir(ordner).absolutePath()));
    while (!f.exists()) { // der Ordner entsteht erst mit der ersten Veranstaltung
        const QString oben = f.absolutePath();
        if (oben == f.absoluteFilePath())
            return QObject::tr("Das Laufwerk ist nicht erreichbar.");
        f.setFile(oben);
    }
    const QString pfad = QDir::toNativeSeparators(f.absoluteFilePath());
    if (!f.isDir())
        return QObject::tr("„%1“ ist eine Datei, kein Ordner.").arg(pfad);
    if (!f.isReadable() || !f.isWritable())
        return QObject::tr("In „%1“ fehlt das Recht zum Lesen oder Schreiben.").arg(pfad);
    return {};
}

// Ein bloßer Dateiname führte ins Arbeitsverzeichnis, unter Windows der Programmordner.
QString speichervorgabe(const QString &name, const QString &ordner)
{
    QString o = ordner.isEmpty() ? gemerkterOrdner() : ordner;
    if (!QFileInfo(o).isDir())
        o = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return QDir(o).filePath(name);
}

bool speichereNeu(const Veranstaltung &v, const QString &pfad, QString *fehler)
{
    const QString ordner = QFileInfo(pfad).absolutePath();
    const bool neu = !QFileInfo::exists(ordner);
    if (!QDir().mkpath(ordner)) {
        if (fehler) {
            QStringList teile{QObject::tr("Der Ordner „%1“ lässt sich nicht anlegen.").arg(QDir::toNativeSeparators(ordner)), hindernis(ordner),
                              QObject::tr("Mit „Ordner ändern …“ auf der Startseite einen anderen Ordner wählen.")};
            teile.removeAll(QString());
            *fehler = teile.join(QLatin1Char(' '));
        }
        return false;
    }
    if (speichere(v, pfad, fehler))
        return true;
    if (neu)
        QDir().rmdir(ordner); // nur, wenn leer
    return false;
}

namespace {

// Begleitdateien gehören zum längsten passenden Namen: „Ball.Herbst.digi“ nicht zu „Ball“.
QHash<QString, QStringList> begleitdateien(const QDir &dir, const QStringList &namen)
{
    QHash<QString, QStringList> begleiter;
    for (const QString &eintrag : dir.entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot)) {
        QString besitzer;
        for (const QString &n : namen)
            if (n.size() > besitzer.size() && eintrag.startsWith(n + QLatin1Char('.')))
                besitzer = n;
        if (!besitzer.isEmpty())
            begleiter[besitzer] << eintrag;
    }
    return begleiter;
}

// Verschiebt alle `teile` nach `ziel` oder, wenn eines nicht geht, keines; `grund` ist zu Beginn leer.
bool zieheUm(const QDir &dir, const QDir &ziel, const QStringList &teile, QString *grund)
{
    for (const QString &t : teile)
        if (QFileInfo::exists(ziel.filePath(t)))
            *grund = QObject::tr("im Unterordner liegt schon „%1“").arg(t);
    const bool neuerOrdner = !ziel.exists();
    if (grund->isEmpty() && !QDir().mkpath(ziel.path()))
        *grund = QObject::tr("der Unterordner lässt sich nicht anlegen");
    QStringList fertig;
    if (grund->isEmpty())
        for (const QString &t : teile) {
            if (!verschiebe(dir.filePath(t), ziel.filePath(t), grund))
                break;
            fertig << t;
        }
    if (fertig.size() == teile.size())
        return true;
    for (const QString &t : std::as_const(fertig))
        if (QString zurueck; !verschiebe(ziel.filePath(t), dir.filePath(t), &zurueck))
            *grund += QStringLiteral("; ") + QObject::tr("„%1“ liegt jetzt im Unterordner").arg(t);
    if (neuerOrdner)
        QDir().rmdir(ziel.path());
    return false;
}

} // namespace

Einordnung raeumeEin(const QString &ordner, int ruheSekunden)
{
    Einordnung r;
    const QDir dir(ordner);
    const QFileInfoList dateien = veranstaltungsdateien(ordner);
    if (dateien.isEmpty())
        return r;
    QStringList namen;
    for (const QFileInfo &f : dateien)
        namen << f.completeBaseName();
    const QHash<QString, QStringList> begleiter = begleitdateien(dir, namen);
    const QDateTime grenze = QDateTime::currentDateTime().addSecs(-ruheSekunden);
    for (const QFileInfo &f : dateien) {
        const QString name = f.completeBaseName();
        const QStringList eigene = begleiter.value(name); // samt der Veranstaltungsdatei
        if (ruheSekunden > 0 && std::ranges::any_of(eigene, [&](const QString &t) {
                return QFileInfo(dir.filePath(t)).lastModified() > grenze;
            }))
            continue;
        if (Dateisperre::belegt(f.absoluteFilePath())) // ein anderes Programm hat sie offen
            continue;
        Veranstaltung v;
        // Wer den Unterordner einer Veranstaltung selbst als Ordner wählt, bekommt keinen weiteren darin.
        if (name.isEmpty() || dir.dirName() == name || name.endsWith(QLatin1Char('.')) || name.endsWith(QLatin1Char(' '))
            || !lade(f.absoluteFilePath(), v))
            continue;
        const QDir ziel(dir.filePath(name));
        // Die Veranstaltungsdatei zuletzt: Bricht der Umzug ab (Stromausfall), macht der nächste Aufruf weiter.
        QStringList teile = eigene;
        teile.removeAll(f.fileName());
        teile << f.fileName();
        QString grund;
        if (zieheUm(dir, ziel, teile, &grund)) {
            r.umgezogen.insert(f.absoluteFilePath(), QFileInfo(ziel.filePath(f.fileName())).absoluteFilePath());
            continue;
        }
        r.fehler << QObject::tr("„%1“ bleibt ohne eigenen Ordner: %2").arg(f.fileName(), grund);
    }
    return r;
}

QString neueVeranstaltungskennung()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

std::string neuerCodeschluessel()
{
    return QUuid::createUuid().toString(QUuid::Id128).toStdString(); // 122 Bit aus dem Systemzufall
}

QString neu(const QString &ordner, const QString &titel, const QString &datumIso, const QString &ort, QString *fehler)
{
    Veranstaltung v;
    v.kennung = neueVeranstaltungskennung().toStdString(); // Mehrplatz
    v.checkin.codeSchluessel = neuerCodeschluessel();
    v.titel = titel.trimmed().toStdString();
    v.datumVon = v.datumBis = datumIso.toStdString();
    v.turnierstaette.ort = ort.trimmed().toStdString();
    belegeRegelwerkVor(v); // das Datum bestimmt die Vorgabe der Regelwerksfassung
    const QString pfad = freierPfad(ordner, titel.trimmed(), datumIso);
    if (!speichereNeu(v, pfad, fehler))
        return {};
    return pfad;
}

QString dupliziere(const QString &pfad, QString *fehler)
{
    Veranstaltung v;
    if (!lade(pfad, v, fehler))
        return {};
    v.titel = (QString::fromStdString(v.titel).trimmed() + QObject::tr(" (Kopie)")).trimmed().toStdString();
    v.kennung = neueVeranstaltungskennung().toStdString(); // Kopie = neue Veranstaltung (Mehrplatz)
    v.checkin.codeSchluessel = neuerCodeschluessel(); // Codes des Originals gelten hier nicht
    const QString ziel =
        freierPfad(ordnerVon(pfad), QString::fromStdString(v.titel), QString::fromStdString(v.datumVon));
    if (!speichereNeu(v, ziel, fehler))
        return {};
    return ziel;
}

bool benenneUm(const QString &pfad, const QString &titel, QString *fehler)
{
    const auto scheitert = [fehler](const QString &grund) {
        if (fehler)
            *fehler = grund;
        return false;
    };
    if (titel.trimmed().isEmpty())
        return scheitert(QObject::tr("Der Titel darf nicht leer sein."));
    Dateisperre sperre; // bis nach dem Schreiben: Niemand darf die Datei dazwischen öffnen
    if (const auto e = sperre.nimm(pfad); e == Dateisperre::Ergebnis::HierOffen || e == Dateisperre::Ergebnis::AndererRechner)
        return scheitert(QObject::tr("„%1“ ist noch in einem anderen Programmfenster oder auf einem anderen Rechner geöffnet.")
                             .arg(QFileInfo(pfad).completeBaseName()));
    QFile quelle(pfad);
    if (!quelle.open(QIODevice::ReadOnly))
        return scheitert(quelle.errorString());
    QJsonObject o = QJsonDocument::fromJson(quelle.readAll()).object();
    quelle.close(); // Windows ersetzt keine geöffnete Datei
    Veranstaltung v;
    if (!ausJson(o, v, fehler)) // Beschädigtes und Dateien neuerer Programmstände nicht anfassen
        return false;
    // Nicht über speichere(): Das schriebe die ganze Datei im heutigen Stand und überginge die Hinweise beim Öffnen.
    o[QLatin1String("titel")] = titel.trimmed();
    const QByteArray inhalt = QJsonDocument(o).toJson(QJsonDocument::Indented);
    QSaveFile datei(pfad);
    const bool offen = datei.open(QIODevice::WriteOnly);
    if (offen)
        nurFuerBesitzer(datei); // wie speichere()
    if (!offen || datei.write(inhalt) != inhalt.size() || !datei.commit())
        return scheitert(datei.errorString());
    return true;
}

bool exportiere(const QString &ordner, const QString &pfad, const QString &ziel, QString *fehler, QString *fremdesBild)
{
    const auto scheitert = [fehler](const QString &grund) {
        if (fehler)
            *fehler = grund;
        return false;
    };
    // canonicalPath() löst Verknüpfungen auf; fehlt der Zielordner, ist es leer und das Schreiben meldet den Fehler.
    const QString dort = QFileInfo(ziel).absoluteDir().canonicalPath() + QLatin1Char('/');
    const QString hier = QDir(ordner).canonicalPath() + QLatin1Char('/');
#ifdef Q_OS_LINUX
    constexpr auto schreibweise = Qt::CaseSensitive;
#else
    constexpr auto schreibweise = Qt::CaseInsensitive;
#endif
    if (QFileInfo::exists(ordner) && dort.startsWith(hier, schreibweise))
        return scheitert(QObject::tr("Bitte einen Ordner außerhalb des Veranstaltungsordners wählen, sonst erscheint die "
                                     "exportierte Datei als zweite Veranstaltung in der Liste."));
    Veranstaltung v;
    if (!lade(pfad, v, fehler)) // Beschädigtes nicht weitergeben
        return false;
    QFile quelle(pfad);
    if (!quelle.open(QIODevice::ReadOnly))
        return scheitert(quelle.errorString());
    const QByteArray inhalt = quelle.readAll();
    QSaveFile datei(ziel);
    const bool offen = datei.open(QIODevice::WriteOnly);
    if (offen)
        nurFuerBesitzer(datei); // die Kopie enthält dieselben Personendaten
    if (!offen || datei.write(inhalt) != inhalt.size() || !datei.commit())
        return scheitert(datei.errorString());
    if (fremdesBild)
        *fremdesBild = QString::fromStdString(v.urkunden.bildPfad);
    return true;
}

QString importiere(const QString &ordner, const QString &quelle, bool alsKopie, QString *fehler)
{
    Veranstaltung v;
    if (!lade(quelle, v, fehler))
        return {};
    if (alsKopie)
        v.titel = (QString::fromStdString(v.titel).trimmed() + QObject::tr(" (importiert)")).trimmed().toStdString();
    if (alsKopie || v.kennung.empty())
        v.kennung = neueVeranstaltungskennung().toStdString();
    const QString titel = v.titel.empty() ? QFileInfo(quelle).completeBaseName() : QString::fromStdString(v.titel);
    const QString ziel = freierPfad(ordner, titel, QString::fromStdString(v.datumVon));
    if (!speichereNeu(v, ziel, fehler))
        return {};
    return ziel;
}

bool ordnerGehtMit(const QString &pfad)
{
    if (!imEigenenOrdner(pfad))
        return false;
    // Auch Unterordner zählen: Der Sammelordner kann zufällig so heißen wie die Datei.
    const QString selbst = QFileInfo(pfad).absoluteFilePath();
    const auto alle = liste(QFileInfo(pfad).absolutePath());
    return std::ranges::all_of(alle, [&](const Veranstaltungseintrag &e) { return e.pfad == selbst; });
}

bool inPapierkorb(const QString &pfad, QString *fehler)
{
    if (Dateisperre::belegt(pfad)) {
        if (fehler)
            *fehler = QObject::tr("„%1“ ist noch in einem anderen Programmfenster oder auf einem anderen Rechner geöffnet.")
                          .arg(QFileInfo(pfad).completeBaseName());
        return false;
    }
    if (ordnerGehtMit(pfad)) {
        QFile eigener(QFileInfo(pfad).absolutePath());
        if (eigener.moveToTrash())
            return true;
        if (fehler)
            *fehler = QObject::tr("„%1“ ließ sich nicht in den Papierkorb legen: %2")
                          .arg(QFileInfo(pfad).completeBaseName(), eigener.errorString());
        return false;
    }
    QFile datei(pfad);
    if (!datei.moveToTrash()) {
        if (fehler)
            *fehler = QObject::tr("„%1“ ließ sich nicht in den Papierkorb legen: %2")
                          .arg(QFileInfo(pfad).fileName(), datei.errorString());
        return false;
    }
    // R4/R17: Digi-Zustand (mit PINs) und Protokoll gehören zur Datei, ebenso die Vorschläge des KI-Assistenten.
    const QFileInfo info(pfad);
    for (const char *endung : {".digi", ".digiprotokoll", ".assistent"})
        if (QFile digi(info.absolutePath() + QLatin1Char('/') + info.completeBaseName() + QLatin1String(endung));
            digi.exists())
            digi.moveToTrash();
    // Die Sicherungen sind vollständige Kopien der Veranstaltung: ohne sie mitzunehmen,
    // blieben alle Personendaten im Ordner liegen.
    if (const QString sich = sicherungsordner(pfad); QFileInfo::exists(sich) && !QFile::moveToTrash(sich)) {
        if (fehler)
            *fehler = QObject::tr("„%1“ liegt im Papierkorb, der Ordner mit den Sicherungen aber nicht:\n%2\n\n"
                                  "Bitte von Hand löschen – er enthält alle Daten der Veranstaltung.")
                          .arg(info.fileName(), QDir::toNativeSeparators(sich));
        return false;
    }
    return true;
}

} // namespace tz::ordner
