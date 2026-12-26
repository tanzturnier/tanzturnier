#include "ordner.h"

#include "daten/speicher.h"
#include "kern/regelfassung.h"

#include "daten/sicherung.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>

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
    return text.left(80).trimmed();
}

} // namespace

QString standardOrdner()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
        .filePath(QStringLiteral("Tanzturnier/Veranstaltungen"));
}

QString gemerkterOrdner()
{
    const QString p = QSettings().value(QLatin1String(kSchluessel)).toString();
    return p.isEmpty() ? standardOrdner() : p;
}

void merkeOrdner(const QString &pfad)
{
    QSettings().setValue(QLatin1String(kSchluessel), pfad);
}

QList<Veranstaltungseintrag> liste(const QString &ordner)
{
    QList<Veranstaltungseintrag> l;
    const QDir dir(ordner);
    const QFileInfoList dateien =
        dir.entryInfoList({QStringLiteral("*.") + QLatin1String(kEndung)}, QDir::Files | QDir::Readable, QDir::Name);
    for (const QFileInfo &f : dateien) {
        Veranstaltungseintrag e;
        e.pfad = f.absoluteFilePath();
        e.geaendert = f.lastModified();
        Veranstaltung v;
        if (lade(e.pfad, v, &e.fehler)) {
            e.titel = QString::fromStdString(v.titel);
            e.datumVon = QString::fromStdString(v.datumVon);
            e.datumBis = QString::fromStdString(v.datumBis);
            e.ort = QString::fromStdString(v.turnierstaette.ort);
            e.turniere = static_cast<int>(v.turniere.size());
            e.kennung = QString::fromStdString(v.kennung);
        } else {
            e.lesbar = false;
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
        if ((!ausser.isEmpty() && e.pfad == ausser) || !e.lesbar || !a.isValid() || e.titel.startsWith(QStringLiteral("Test:")))
            continue;
        if ((b.isValid() ? b : a).addDays(1) == von || ende.addDays(1) == a)
            r << e.titel;
    }
    return r;
}

QString freierPfad(const QString &ordner, const QString &titel, const QString &datum)
{
    QDir().mkpath(ordner);
    QString basis = dateiname(datum.isEmpty() ? titel : datum + QLatin1Char(' ') + titel);
    if (basis.isEmpty())
        basis = QStringLiteral("Veranstaltung");
    const QDir dir(ordner);
    const QString endung = QStringLiteral(".") + QLatin1String(kEndung);
    QString pfad = dir.filePath(basis + endung);
    for (int i = 2; QFileInfo::exists(pfad); ++i)
        pfad = dir.filePath(QStringLiteral("%1 (%2)%3").arg(basis).arg(i).arg(endung));
    return pfad;
}

QString neueVeranstaltungskennung()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString neu(const QString &ordner, const QString &titel, const QString &datumIso, const QString &ort, QString *fehler)
{
    if (!QDir().mkpath(ordner)) {
        if (fehler)
            *fehler = QObject::tr("Der Ordner „%1“ lässt sich nicht anlegen.").arg(ordner);
        return {};
    }
    Veranstaltung v;
    v.kennung = neueVeranstaltungskennung().toStdString(); // Mehrplatz
    v.titel = titel.trimmed().toStdString();
    v.datumVon = v.datumBis = datumIso.toStdString();
    v.turnierstaette.ort = ort.trimmed().toStdString();
    belegeRegelwerkVor(v); // das Datum bestimmt die Vorgabe der Regelwerksfassung
    const QString pfad = freierPfad(ordner, titel.trimmed(), datumIso);
    if (!speichere(v, pfad, fehler))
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
    const QString ziel =
        freierPfad(QFileInfo(pfad).absolutePath(), QString::fromStdString(v.titel), QString::fromStdString(v.datumVon));
    if (!speichere(v, ziel, fehler))
        return {};
    return ziel;
}

bool inPapierkorb(const QString &pfad, QString *fehler)
{
    QFile datei(pfad);
    if (!datei.moveToTrash()) {
        if (fehler)
            *fehler = QObject::tr("„%1“ ließ sich nicht in den Papierkorb legen: %2")
                          .arg(QFileInfo(pfad).fileName(), datei.errorString());
        return false;
    }
    // R4/R17: Digi-Zustand (mit PINs) und Protokoll gehören zur Datei.
    const QFileInfo info(pfad);
    for (const char *endung : {".digi", ".digiprotokoll"})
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
