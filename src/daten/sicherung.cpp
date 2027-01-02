#include "sicherung.h"
#include "kern/qsatz.h"

#include "kern/stammdaten.h"
#include "kern/startgeld.h"
#include "speicher.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QTimer>

#include <algorithm>
#include <set>
#include <functional>

namespace tz {

namespace {

constexpr const char *kZeitformat = "yyyyMMdd-HHmmss-zzz";

const QRegularExpression &namensmuster()
{
    static const QRegularExpression re(QStringLiteral("^(\\d{8}-\\d{6}-\\d{3})_([a-z-]+)(?:~\\d+)?\\.json$"));
    return re;
}

struct Name {
    QDateTime zeit;
    Sicherungsanlass anlass = Sicherungsanlass::Unbekannt;
};

bool zerlegeName(const QString &datei, Name *n)
{
    const auto m = namensmuster().match(datei);
    if (!m.hasMatch())
        return false;
    n->zeit = QDateTime::fromString(m.captured(1), QLatin1String(kZeitformat));
    n->anlass = anlassAusKennung(m.captured(2));
    return n->zeit.isValid();
}

QString freierName(const QDir &dir, const QDateTime &zeit, Sicherungsanlass a)
{
    const QString basis = zeit.toString(QLatin1String(kZeitformat)) + QLatin1Char('_') + anlassKennung(a);
    QString name = basis + QStringLiteral(".json");
    for (int i = 2; dir.exists(name); ++i)
        name = basis + QStringLiteral("~%1.json").arg(i);
    return name;
}

// Prüft, ob die Daten eine vollständige Veranstaltungsdatei sind.
bool pruefeInhalt(const QByteArray &daten, Veranstaltung *v, QString *fehler)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(daten, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (fehler)
            *fehler = QSATZ("kein gültiges JSON (%1)").arg(pe.errorString());
        return false;
    }
    Veranstaltung tmp;
    if (!ausDatei(doc.object(), v ? *v : tmp, fehler))
        return false;
    return true;
}

// Schreibt atomar und liest zur Prüfung wieder ein.
bool schreibeGeprueft(const QString &pfad, const QByteArray &daten, QString *fehler)
{
    QSaveFile f(pfad);
    if (!f.open(QIODevice::WriteOnly)) {
        *fehler = mitPlattenursache(pfad, QSATZ("„%1“ lässt sich nicht schreiben: %2").arg(QDir::toNativeSeparators(pfad), f.errorString()));
        return false;
    }
    nurFuerBesitzer(f);
    if (f.write(daten) != daten.size() || !f.commit()) {
        *fehler = mitPlattenursache(pfad, QSATZ("Schreiben von „%1“ fehlgeschlagen: %2").arg(QDir::toNativeSeparators(pfad), f.errorString()));
        return false;
    }
    QFile zurueck(pfad);
    if (!zurueck.open(QIODevice::ReadOnly) || zurueck.readAll() != daten) {
        *fehler = QSATZ("Prüflesen von „%1“ ergab nicht den geschriebenen Inhalt").arg(QDir::toNativeSeparators(pfad));
        return false;
    }
    QString f2;
    if (!pruefeInhalt(daten, nullptr, &f2)) {
        *fehler = QSATZ("Sicherung „%1“ ist nicht einlesbar: %2").arg(QDir::toNativeSeparators(pfad), f2);
        return false;
    }
    return true;
}

Sicherungsergebnis schreibeSicherung(const QByteArray &daten, const QString &veranstaltungsPfad, Sicherungsanlass a,
                                     const Sicherungseinstellungen &e, const QDateTime &zeit)
{
    Sicherungsergebnis r;
    if (veranstaltungsPfad.isEmpty()) {
        r.fehler = QSATZ("Die Veranstaltung ist noch nicht gespeichert.");
        return r;
    }
    const QString ordner = sicherungsordner(veranstaltungsPfad);
    QDir dir(ordner);
    if (!dir.exists() && !QDir().mkpath(ordner)) {
        r.fehler = QSATZ("Sicherungsordner „%1“ lässt sich nicht anlegen.").arg(QDir::toNativeSeparators(ordner));
        return r;
    }
    const QString name = freierName(dir, zeit, a);
    const QString pfad = dir.filePath(name);
    if (!schreibeGeprueft(pfad, daten, &r.fehler))
        return r;
    r.ok = true;
    r.pfad = pfad;
    r.platzWarnung = plattenWarnung(pfad);
    r.entfernt = raeumeAuf(ordner, e.obergrenze, zeit);

    if (!e.zweitesZiel.trimmed().isEmpty()) {
        const QString ziel = e.zweitesZiel.trimmed();
        // Den Wurzelordner des Ziels nie selbst anlegen: ein fehlender USB-Stick
        // soll als Fehler auffallen, nicht als Ordner auf der Festplatte.
        if (!QFileInfo(ziel).isDir() || !QFileInfo(ziel).isWritable()) {
            r.zweitFehler = QSATZ("Zweites Sicherungsziel „%1“ ist nicht erreichbar.").arg(QDir::toNativeSeparators(ziel));
        } else {
            const QString ordner2 = sicherungsordnerIn(ziel, veranstaltungsPfad);
            if (!QDir().mkpath(ordner2)) {
                r.zweitFehler = QSATZ("Ordner „%1“ im zweiten Sicherungsziel lässt sich nicht anlegen.")
                                    .arg(QDir::toNativeSeparators(ordner2));
            } else {
                QDir dir2(ordner2);
                QString f;
                if (!schreibeGeprueft(dir2.filePath(freierName(dir2, zeit, a)), daten, &f))
                    r.zweitFehler = QSATZ("Zweites Sicherungsziel: %1").arg(f);
                else
                    raeumeAuf(ordner2, e.obergrenze, zeit);
            }
        }
    }
    return r;
}

int rundenZahl(const Veranstaltung &v)
{
    int n = 0;
    for (const Turnier &t : v.turniere)
        n += static_cast<int>(t.runden.size());
    return n;
}

int zettelZahl(const Veranstaltung &v)
{
    int n = 0;
    for (const Turnier &t : v.turniere)
        for (const Runde &r : t.runden)
            n += static_cast<int>(r.erfassteZettel.size());
    return n;
}

int abgeschlosseneZahl(const Veranstaltung &v)
{
    return static_cast<int>(std::ranges::count_if(
        v.turniere, [](const Turnier &t) { return t.ablauf.zustand == Ablaufzustand::Abgeschlossen; }));
}

int meldungenZahl(const Veranstaltung &v)
{
    int n = 0;
    for (const Turnier &t : v.turniere)
        n += static_cast<int>(t.meldungen.size());
    return n;
}

int anwesendeZahl(const Veranstaltung &v)
{
    int n = 0;
    for (const Turnier &t : v.turniere)
        n += static_cast<int>(std::ranges::count_if(t.meldungen, [](const Meldung &m) { return m.anwesenheit == Anwesenheit::Anwesend; }));
    return n;
}

Cent startgeldSumme(const Veranstaltung &v)
{
    Cent c = 0;
    for (const Zahlung &z : v.zahlungen)
        c += z.betrag;
    return c;
}

} // namespace

// ---------------------------------------------------------------------------

QString anlassKennung(Sicherungsanlass a)
{
    switch (a) {
    case Sicherungsanlass::Zeit: return QStringLiteral("zeit");
    case Sicherungsanlass::VonHand: return QStringLiteral("hand");
    case Sicherungsanlass::Auslosung: return QStringLiteral("auslosung");
    case Sicherungsanlass::Wertungszettel: return QStringLiteral("zettel");
    case Sicherungsanlass::Rundenende: return QStringLiteral("rundenende");
    case Sicherungsanlass::Turnierabschluss: return QStringLiteral("turnierende");
    case Sicherungsanlass::VorImport: return QStringLiteral("vor-import");
    case Sicherungsanlass::VorWiederherstellen: return QStringLiteral("vor-wiederherstellen");
    case Sicherungsanlass::VorFassungswechsel: return QStringLiteral("vor-fassungswechsel");
    case Sicherungsanlass::VorRundenErsetzen: return QStringLiteral("vor-runden-ersetzen");
    case Sicherungsanlass::VorHerausnehmen: return QStringLiteral("vor-herausnehmen");
    case Sicherungsanlass::VorUeberschreiben: return QStringLiteral("vor-ueberschreiben");
    case Sicherungsanlass::Unbekannt: break;
    }
    return QStringLiteral("unbekannt");
}

Sicherungsanlass anlassAusKennung(const QString &k)
{
    for (auto a : {Sicherungsanlass::Zeit, Sicherungsanlass::VonHand, Sicherungsanlass::Auslosung,
                   Sicherungsanlass::Wertungszettel, Sicherungsanlass::Rundenende, Sicherungsanlass::Turnierabschluss,
                   Sicherungsanlass::VorImport, Sicherungsanlass::VorWiederherstellen,
                   Sicherungsanlass::VorFassungswechsel, Sicherungsanlass::VorRundenErsetzen,
                   Sicherungsanlass::VorHerausnehmen, Sicherungsanlass::VorUeberschreiben})
        if (anlassKennung(a) == k)
            return a;
    return Sicherungsanlass::Unbekannt;
}

QString anlassText(Sicherungsanlass a)
{
    switch (a) {
    case Sicherungsanlass::Zeit: return QStringLiteral("zeitgesteuert");
    case Sicherungsanlass::VonHand: return QSATZ("von Hand");
    case Sicherungsanlass::Auslosung: return QSATZ("nach Auslosung");
    case Sicherungsanlass::Wertungszettel: return QSATZ("nach Wertungsrichterzettel");
    case Sicherungsanlass::Rundenende: return QStringLiteral("Rundenende");
    case Sicherungsanlass::Turnierabschluss: return QStringLiteral("Turnierende");
    case Sicherungsanlass::VorImport: return QSATZ("vor Import");
    case Sicherungsanlass::VorWiederherstellen: return QSATZ("vor Wiederherstellen");
    case Sicherungsanlass::VorFassungswechsel: return QSATZ("vor Fassungswechsel");
    case Sicherungsanlass::VorRundenErsetzen: return QSATZ("vor Ersetzen der Runden");
    case Sicherungsanlass::VorHerausnehmen: return QSATZ("vor Herausnehmen eines Paares");
    case Sicherungsanlass::VorUeberschreiben: return QSATZ("vor Überschreiben");
    case Sicherungsanlass::Unbekannt: break;
    }
    return QStringLiteral("unbekannt");
}

bool anlassImmerBehalten(Sicherungsanlass a)
{
    return a == Sicherungsanlass::Turnierabschluss
           || a == Sicherungsanlass::VorWiederherstellen || a == Sicherungsanlass::VorFassungswechsel
           || a == Sicherungsanlass::VorRundenErsetzen || a == Sicherungsanlass::VorHerausnehmen
           || a == Sicherungsanlass::VorUeberschreiben;
}

Sicherungseinstellungen Sicherungseinstellungen::laden()
{
    Sicherungseinstellungen e;
    QSettings s;
    s.beginGroup(QStringLiteral("sicherung"));
    e.aktiv = s.value(QStringLiteral("aktiv"), e.aktiv).toBool();
    e.intervallMinuten = s.value(QStringLiteral("intervallMinuten"), e.intervallMinuten).toInt();
    e.beiAuslosung = s.value(QStringLiteral("beiAuslosung"), e.beiAuslosung).toBool();
    e.beiWertungszettel = s.value(QStringLiteral("beiWertungszettel"), e.beiWertungszettel).toBool();
    e.beiRundenende = s.value(QStringLiteral("beiRundenende"), e.beiRundenende).toBool();
    e.beiTurnierabschluss = s.value(QStringLiteral("beiTurnierabschluss"), e.beiTurnierabschluss).toBool();
    e.zweitesZiel = s.value(QStringLiteral("zweitesZiel"), e.zweitesZiel).toString();
    e.obergrenze = s.value(QStringLiteral("obergrenze"), e.obergrenze).toInt();
    return e;
}

void Sicherungseinstellungen::speichern() const
{
    QSettings s;
    s.beginGroup(QStringLiteral("sicherung"));
    s.setValue(QStringLiteral("aktiv"), aktiv);
    s.setValue(QStringLiteral("intervallMinuten"), intervallMinuten);
    s.setValue(QStringLiteral("beiAuslosung"), beiAuslosung);
    s.setValue(QStringLiteral("beiWertungszettel"), beiWertungszettel);
    s.setValue(QStringLiteral("beiRundenende"), beiRundenende);
    s.setValue(QStringLiteral("beiTurnierabschluss"), beiTurnierabschluss);
    s.setValue(QStringLiteral("zweitesZiel"), zweitesZiel);
    s.setValue(QStringLiteral("obergrenze"), obergrenze);
}

bool anlassAktiv(const Sicherungseinstellungen &e, Sicherungsanlass a)
{
    if (a == Sicherungsanlass::VonHand)
        return true;
    if (!e.aktiv)
        return false;
    switch (a) {
    case Sicherungsanlass::Zeit: return e.intervallMinuten > 0;
    case Sicherungsanlass::Auslosung: return e.beiAuslosung;
    case Sicherungsanlass::Wertungszettel: return e.beiWertungszettel;
    case Sicherungsanlass::Rundenende: return e.beiRundenende;
    case Sicherungsanlass::Turnierabschluss: return e.beiTurnierabschluss;
    default: return true;
    }
}

QString sicherungsordnerIn(const QString &zielOrdner, const QString &veranstaltungsPfad)
{
    return QDir(zielOrdner).filePath(QFileInfo(veranstaltungsPfad).completeBaseName() + QStringLiteral(".sicherungen"));
}

QString sicherungsordner(const QString &veranstaltungsPfad)
{
    return sicherungsordnerIn(QFileInfo(veranstaltungsPfad).absolutePath(), veranstaltungsPfad);
}

Sicherungsergebnis legeSicherungAn(const Veranstaltung &v, const QString &veranstaltungsPfad, Sicherungsanlass anlass,
                                   const Sicherungseinstellungen &e, const QDateTime &zeit)
{
    // Ohne Einrückung: derselbe Inhalt, aber ein Bruchteil der Größe (jede Wertung stünde sonst auf einer eigenen Zeile).
    const QByteArray daten = QJsonDocument(nachJson(v)).toJson(QJsonDocument::Compact);
    return schreibeSicherung(daten, veranstaltungsPfad, anlass, e, zeit);
}

Sicherungsergebnis sichereDateistand(const QString &veranstaltungsPfad, Sicherungsanlass anlass,
                                     const Sicherungseinstellungen &e, const QDateTime &zeit)
{
    QFile f(veranstaltungsPfad);
    if (!f.open(QIODevice::ReadOnly)) {
        Sicherungsergebnis r;
        r.fehler = QSATZ("Veranstaltungsdatei „%1“ ist nicht lesbar: %2")
                       .arg(QDir::toNativeSeparators(veranstaltungsPfad), f.errorString());
        return r;
    }
    return schreibeSicherung(f.readAll(), veranstaltungsPfad, anlass, e, zeit);
}

static Sicherungseintrag eintragAus(const QFileInfo &fi)
{
    Sicherungseintrag s;
    s.pfad = fi.filePath();
    s.groesse = fi.size();
    Name n;
    if (zerlegeName(fi.fileName(), &n)) {
        s.zeit = n.zeit;
        s.anlass = n.anlass;
    } else {
        s.zeit = fi.lastModified();
    }
    return s;
}

Sicherungseintrag pruefeSicherung(const QString &pfad)
{
    Sicherungseintrag s = eintragAus(QFileInfo(pfad));
    s.geprueft = true;
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly)) {
        s.fehler = f.errorString();
        return s;
    }
    Veranstaltung v;
    if (!pruefeInhalt(f.readAll(), &v, &s.fehler))
        return s;
    s.lesbar = true;
    s.titel = QString::fromStdString(v.titel);
    s.turniere = static_cast<int>(v.turniere.size());
    s.runden = rundenZahl(v);
    return s;
}

QList<Sicherungseintrag> sicherungsliste(const QString &veranstaltungsPfad)
{
    QList<Sicherungseintrag> liste;
    const QDir dir(sicherungsordner(veranstaltungsPfad));
    if (!dir.exists())
        return liste;
    for (const QFileInfo &fi : dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files)) {
        Name n;
        if (zerlegeName(fi.fileName(), &n))
            liste << eintragAus(QFileInfo(fi.absoluteFilePath()));
    }
    std::ranges::sort(liste, [jetzt = QDateTime::currentDateTime()](const Sicherungseintrag &a, const Sicherungseintrag &b) {
        if ((a.zeit > jetzt) != (b.zeit > jetzt))
            return b.zeit > jetzt;
        return a.zeit != b.zeit ? a.zeit > b.zeit : a.pfad > b.pfad;
    });
    return liste;
}

QList<Sicherungseintrag> sicherungen(const QString &veranstaltungsPfad)
{
    QList<Sicherungseintrag> liste = sicherungsliste(veranstaltungsPfad);
    for (Sicherungseintrag &s : liste)
        s = pruefeSicherung(s.pfad);
    return liste;
}

Sicherungseintrag letzteLesbareSicherung(const QString &veranstaltungsPfad)
{
    for (const Sicherungseintrag &e : sicherungsliste(veranstaltungsPfad))
        if (const Sicherungseintrag s = pruefeSicherung(e.pfad); s.lesbar)
            return s;
    return {};
}

// Löscht die Dateien; liefert, welche wirklich weg sind.
static QStringList entferne(const QStringList &pfade)
{
    QStringList entfernt;
    for (const QString &p : pfade)
        if (QFile::remove(p))
            entfernt << p;
    return entfernt;
}

QStringList raeumeAuf(const QString &ordner, int obergrenze, const QDateTime &jetzt)
{
    struct E {
        QString pfad;
        Name n;
    };
    QList<E> alle;
    const QDir dir(ordner);
    for (const QFileInfo &fi : dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files)) {
        E e{fi.absoluteFilePath(), {}};
        if (zerlegeName(fi.fileName(), &e.n))
            alle << e;
    }
    std::ranges::sort(alle, [](const E &a, const E &b) { return a.n.zeit != b.n.zeit ? a.n.zeit > b.n.zeit : a.pfad > b.pfad; });

    QStringList weg;
    QList<E> duennbar; // behaltene, ausdünnbare (neueste zuerst)
    QSet<QString> stunden, tage, rundenstunden;
    for (const E &e : alle) {
        if (anlassImmerBehalten(e.n.anlass))
            continue;
        const qint64 alter = e.n.zeit.secsTo(jetzt);
        // Zeit in der Zukunft (Uhr zurückgestellt): bleibt liegen und belegt keinen Platz, sonst
        // fiele jede eben geschriebene Sicherung aus der Obergrenze.
        if (alter < 0)
            continue;
        if (e.n.anlass == Sicherungsanlass::Rundenende) { // zählt nicht zur Obergrenze
            const QString stunde = e.n.zeit.toString(QStringLiteral("yyyyMMddHH"));
            if (alter > kRundenendenAlleTage * 24 * 3600 && rundenstunden.contains(stunde))
                weg << e.pfad;
            rundenstunden.insert(stunde);
            continue;
        }
        const QString tag = e.n.zeit.date().toString(Qt::ISODate);
        const QString stunde = e.n.zeit.toString(QStringLiteral("yyyyMMddHH"));
        bool behalten = true;
        if (alter > 24 * 3600)
            behalten = !tage.contains(tag);
        else if (alter > 3600)
            behalten = !stunden.contains(stunde);
        // Auch Behaltene jüngeren Alters vertreten ihre Stunde bzw. ihren Tag.
        tage.insert(tag);
        stunden.insert(stunde);
        if (behalten)
            duennbar << e;
        else
            weg << e.pfad;
    }
    if (obergrenze > 0)
        for (qsizetype i = obergrenze; i < duennbar.size(); ++i)
            weg << duennbar[i].pfad;
    return entferne(weg);
}

namespace {

const std::string kArtWiederherstellung = "Wiederherstellung";

// Disqualifizierte Startnummern mit Runde, auch nach Schritt- und Trickbegrenzung.
std::set<std::pair<int, std::size_t>> disqualifikationen(const Turnier &t)
{
    std::set<std::pair<int, std::size_t>> l;
    for (std::size_t i = 0; i < t.runden.size(); ++i) {
        const Runde &r = t.runden[i];
        for (const Rundenausfall &a : r.ausfaelle)
            if (a.art == Ausfallart::Disqualifikation)
                l.insert({a.startnummer, i});
        for (const Schrittvermerk &a : r.schrittvermerke)
            if (a.disqualifikation)
                l.insert({a.startnummer, i});
        for (const Trickvermerk &a : r.trickvermerke)
            if (a.disqualifikation)
                l.insert({a.startnummer, i});
    }
    return l;
}

// Disqualifizierte, die nur in `jetzt` stehen.
std::vector<int> entfalleneDisqualifikationen(const Turnier &jetzt, const Turnier &dort)
{
    const auto alt = disqualifikationen(dort);
    std::set<int> l;
    for (const auto &d : disqualifikationen(jetzt))
        if (!alt.contains(d))
            l.insert(d.first);
    return {l.begin(), l.end()};
}

std::vector<Vermerk> entfalleneVermerke(const Turnier &jetzt, const Turnier &dort)
{
    std::vector<Vermerk> l;
    for (const Vermerk &m : jetzt.ablauf.vermerke)
        if (std::ranges::none_of(dort.ablauf.vermerke, [&](const Vermerk &x) { return x.zeitpunkt == m.zeitpunkt && x.art == m.art && x.text == m.text; }))
            l.push_back(m);
    return l;
}

QByteArray turnierInhalt(const Veranstaltung &v, const Turnier &t)
{
    Veranstaltung nur;
    nur.turniere = {t};
    return QJsonDocument(nachJson(nur).value(QStringLiteral("turniere")).toArray()).toJson(QJsonDocument::Compact);
}

// R2-BC-5: dauerhafter Vermerk im Turnierbericht jedes Turniers, das sich durch die Wiederherstellung ändert.
void vermerkeWiederherstellung(Veranstaltung &v, const Veranstaltung &aktuell)
{
    const std::string jetzt = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
    for (Turnier &t : v.turniere) {
        const auto alt = std::ranges::find(aktuell.turniere, t.id, &Turnier::id);
        if (alt == aktuell.turniere.end() || turnierInhalt(aktuell, *alt) == turnierInhalt(v, t))
            continue;
        QString text = QSATZ("Der Stand wurde aus einer Sicherung wiederhergestellt.");
        for (const int nr : entfalleneDisqualifikationen(*alt, t))
            text += u' ' + QSATZ("Dabei entfallen: Disqualifikation Nr. %1.").arg(nr);
        // Frühere Vermerke dieser Art bleiben stehen, auch wenn die Sicherung älter ist.
        for (const Vermerk &m : entfalleneVermerke(*alt, t))
            if (m.art == kArtWiederherstellung)
                t.ablauf.vermerke.push_back(m);
        t.ablauf.vermerke.push_back({jetzt, kArtWiederherstellung, text.toStdString()});
    }
}

// R2-KW-9: welche Buchungen nach dem Zurückspielen fehlen, mit Paar.
QStringList fehlendeZahlungen(const Veranstaltung &aktuell, const Veranstaltung &sicherung)
{
    QStringList z;
    for (const Zahlung &b : aktuell.zahlungen) {
        if (findeZahlung(sicherung, b.kennung))
            continue;
        const auto s = std::ranges::find(aktuell.starter, b.starterId, &Starter::id);
        z << QSATZ("Buchung fehlt in der Sicherung: %1, %2")
                 .arg(s == aktuell.starter.end() ? QString::number(b.starterId) : QString::fromStdString(anzeigename(*s)),
                      QString::fromStdString(betragText(b.betrag)));
    }
    return z;
}

} // namespace

QStringList standUnterschiede(const Veranstaltung &aktuell, const Veranstaltung &sicherung)
{
    QStringList z;
    auto zeile = [&z](const QString &was, int jetzt, int dort) {
        if (jetzt != dort)
            z << QSATZ("%1: jetzt %2, in der Sicherung %3").arg(was).arg(jetzt).arg(dort);
    };
    zeile(QStringLiteral("Turniere"), static_cast<int>(aktuell.turniere.size()), static_cast<int>(sicherung.turniere.size()));
    zeile(QStringLiteral("Runden"), rundenZahl(aktuell), rundenZahl(sicherung));
    zeile(QSATZ("Erfasste Wertungsrichterzettel"), zettelZahl(aktuell), zettelZahl(sicherung));
    zeile(QSATZ("Abgeschlossene Turniere"), abgeschlosseneZahl(aktuell), abgeschlosseneZahl(sicherung));
    zeile(QStringLiteral("Starter"), static_cast<int>(aktuell.starter.size()), static_cast<int>(sicherung.starter.size()));
    zeile(QSATZ("Meldungen"), meldungenZahl(aktuell), meldungenZahl(sicherung));
    zeile(QSATZ("Als anwesend erfasste Meldungen"), anwesendeZahl(aktuell), anwesendeZahl(sicherung));
    zeile(QSATZ("Startgeldbuchungen"), static_cast<int>(aktuell.zahlungen.size()), static_cast<int>(sicherung.zahlungen.size()));
    if (const Cent jetzt = startgeldSumme(aktuell), dort = startgeldSumme(sicherung); jetzt != dort)
        z << QSATZ("Startgeld: jetzt %1, in der Sicherung %2")
                 .arg(QString::fromStdString(betragText(jetzt)), QString::fromStdString(betragText(dort)));
    z << fehlendeZahlungen(aktuell, sicherung);
    for (const Turnier &t : aktuell.turniere) {
        const auto dort = std::ranges::find(sicherung.turniere, t.id, &Turnier::id);
        if (dort == sicherung.turniere.end())
            continue;
        const QString titel = QString::fromStdString(t.titel);
        for (const int nr : entfalleneDisqualifikationen(t, *dort))
            z << QSATZ("%1: Disqualifikation Nr. %2 fehlt in der Sicherung").arg(titel).arg(nr);
        for (const Vermerk &m : entfalleneVermerke(t, *dort))
            z << QSATZ("%1: Vermerk fehlt in der Sicherung: %2").arg(titel, QString::fromStdString(m.text));
        if (!t.ablauf.vorkommnisse.empty() && t.ablauf.vorkommnisse != dort->ablauf.vorkommnisse)
            z << QSATZ("%1: Die besonderen Vorkommnisse weichen ab").arg(titel);
    }
    if (aktuell.titel != sicherung.titel)
        z << QSATZ("Titel: jetzt „%1“, in der Sicherung „%2“").arg(QString::fromStdString(aktuell.titel), QString::fromStdString(sicherung.titel));
    for (const Turnier &t : aktuell.turniere)
        if (const auto dort = std::ranges::find(sicherung.turniere, t.id, &Turnier::id); dort != sicherung.turniere.end() && dort->titel != t.titel)
            z << QSATZ("Titel: jetzt „%1“, in der Sicherung „%2“").arg(QString::fromStdString(t.titel), QString::fromStdString(dort->titel));
    for (const Turnier &t : aktuell.turniere)
        if (std::ranges::find(sicherung.turniere, t.id, &Turnier::id) == sicherung.turniere.end())
            z << QSATZ("Nur jetzt vorhanden: %1").arg(QString::fromStdString(t.titel));
    for (const Turnier &t : sicherung.turniere)
        if (std::ranges::find(aktuell.turniere, t.id, &Turnier::id) == aktuell.turniere.end())
            z << QSATZ("Nur in der Sicherung: %1").arg(QString::fromStdString(t.titel));
    if (aktuell.regelwerk.tso != sicherung.regelwerk.tso)
        z << QSATZ("Regelwerksfassung: jetzt TSO %1, in der Sicherung TSO %2")
                 .arg(QString::fromStdString(aktuell.regelwerk.tso), QString::fromStdString(sicherung.regelwerk.tso));
    return z;
}

bool stelleSicherungWiederHer(const QString &sicherungsPfad, const QString &veranstaltungsPfad,
                              const Veranstaltung &aktuell, const Sicherungseinstellungen &e,
                              Veranstaltung *wiederhergestellt, QString *vorSicherung, QString *fehler)
{
    auto scheitere = [fehler](const QString &m) {
        if (fehler)
            *fehler = m;
        return false;
    };
    Veranstaltung v;
    QString f;
    if (!lade(sicherungsPfad, v, &f))
        return scheitere(QSATZ("Die Sicherung ist beschädigt oder nicht lesbar: %1").arg(f));
    const Sicherungsergebnis vor = legeSicherungAn(aktuell, veranstaltungsPfad, Sicherungsanlass::VorWiederherstellen, e);
    if (!vor.ok)
        return scheitere(QSATZ("Der aktuelle Stand ließ sich nicht vorher sichern, daher wurde nichts "
                                        "wiederhergestellt: %1").arg(vor.fehler));
    if (vorSicherung)
        *vorSicherung = vor.pfad;
    vermerkeWiederherstellung(v, aktuell);
    if (!speichere(v, veranstaltungsPfad, &f))
        return scheitere(QSATZ("Die Veranstaltungsdatei ließ sich nicht schreiben: %1").arg(f));
    if (wiederhergestellt)
        *wiederhergestellt = std::move(v);
    return true;
}

bool ersetzeBeschaedigteDatei(const QString &sicherungsPfad, const QString &veranstaltungsPfad, QString *aufgehoben, QString *fehler)
{
    const auto scheitere = [fehler](const QString &m) {
        if (fehler)
            *fehler = m;
        return false;
    };
    QFile quelle(sicherungsPfad);
    if (!quelle.open(QIODevice::ReadOnly))
        return scheitere(QSATZ("Die Sicherung ist beschädigt oder nicht lesbar: %1").arg(quelle.errorString()));
    const QByteArray daten = quelle.readAll();
    QString f;
    if (!pruefeInhalt(daten, nullptr, &f))
        return scheitere(QSATZ("Die Sicherung ist beschädigt oder nicht lesbar: %1").arg(f));
    // Nicht als *.json: Das wäre eine Sicherung.
    const QString kopie = QStringLiteral("%1/%2-beschaedigt.bin")
                              .arg(sicherungsordner(veranstaltungsPfad), QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz")));
    if (QFile alt(veranstaltungsPfad); !alt.copy(kopie))
        return scheitere(QSATZ("Die beschädigte Datei ließ sich nicht aufheben, daher wurde nichts wiederhergestellt: %1").arg(alt.errorString()));
    if (!schreibeGeprueft(veranstaltungsPfad, daten, &f))
        return scheitere(QSATZ("Die Veranstaltungsdatei ließ sich nicht schreiben: %1").arg(f));
    if (aufgehoben)
        *aufgehoben = kopie;
    return true;
}

// ---------------------------------------------------------------------------

Sicherungsmerkmale sicherungsmerkmale(const Veranstaltung &v)
{
    Sicherungsmerkmale m;
    m.tso = v.regelwerk.tso;
    for (const Turnier &t : v.turniere) {
        auto &rs = m.runden[t.id];
        for (const Runde &r : t.runden) {
            Sicherungsmerkmale::RundeM rm;
            if (r.auslosung.herkunft != Losherkunft::Keine)
                rm.los = std::to_string(static_cast<int>(r.auslosung.herkunft)) + '|' + r.auslosung.zeitpunkt + '|'
                         + std::to_string(r.auslosung.startwert);
            rm.zettel = r.erfassteZettel.size();
            rm.beendet = !r.beendet.empty();
            rs.push_back(std::move(rm));
        }
        m.abgeschlossen[t.id] = t.ablauf.zustand == Ablaufzustand::Abgeschlossen;
    }
    return m;
}

namespace {

struct Rundenanlaesse {
    bool los = false, zettel = false, ende = false;
};

// Was in den Runden eines Turniers seit dem letzten Stand dazukam; `alt`: nullptr = Turnier war noch nicht da.
void merkeRundenanlaesse(const std::vector<Sicherungsmerkmale::RundeM> *alt, const std::vector<Sicherungsmerkmale::RundeM> &neu, Rundenanlaesse &an)
{
    for (std::size_t i = 0; i < neu.size(); ++i) {
        const Sicherungsmerkmale::RundeM a = alt && i < alt->size() ? (*alt)[i] : Sicherungsmerkmale::RundeM{};
        an.los |= !neu[i].los.empty() && a.los != neu[i].los;
        an.zettel |= neu[i].zettel > a.zettel;
        an.ende |= neu[i].beendet && !a.beendet;
    }
}

} // namespace

std::vector<Sicherungsanlass> erkenneAnlaesse(const Sicherungsmerkmale &vorher, const Sicherungsmerkmale &nachher)
{
    Rundenanlaesse an;
    for (const auto &[id, rs] : nachher.runden) {
        const auto alt = vorher.runden.find(id);
        merkeRundenanlaesse(alt == vorher.runden.end() ? nullptr : &alt->second, rs, an);
    }
    const bool abschluss = std::any_of(nachher.abgeschlossen.begin(), nachher.abgeschlossen.end(), [&](const auto &x) {
        const auto alt = vorher.abgeschlossen.find(x.first);
        return x.second && (alt == vorher.abgeschlossen.end() || !alt->second);
    });
    std::vector<Sicherungsanlass> r;
    if (vorher.tso != nachher.tso && !vorher.tso.empty())
        r.push_back(Sicherungsanlass::VorFassungswechsel);
    // Eine Sicherung des neuen Stands genügt; der gewichtigste Anlass gibt den Namen.
    if (abschluss)
        r.push_back(Sicherungsanlass::Turnierabschluss);
    else if (an.ende)
        r.push_back(Sicherungsanlass::Rundenende);
    else if (an.zettel)
        r.push_back(Sicherungsanlass::Wertungszettel);
    else if (an.los)
        r.push_back(Sicherungsanlass::Auslosung);
    return r;
}

// ---------------------------------------------------------------------------

Sicherungsdienst::Sicherungsdienst(QObject *parent)
    : QObject(parent)
    , m_takt(new QTimer(this))
    , m_zettelTakt(new QTimer(this))
{
    m_zettelTakt->setSingleShot(true);
    m_zettelTakt->setInterval(1000);
    connect(m_zettelTakt, &QTimer::timeout, this, [this] {
        if (m_geaendert && anlassAktiv(m_einst, Sicherungsanlass::Wertungszettel))
            fuehreAus(Sicherungsanlass::Wertungszettel);
    });
    connect(m_takt, &QTimer::timeout, this, &Sicherungsdienst::zeitpunktErreicht);
}

void Sicherungsdienst::setzeQuelle(std::function<const Veranstaltung *()> stand, std::function<QString()> pfad)
{
    m_stand = std::move(stand);
    m_pfad = std::move(pfad);
}

void Sicherungsdienst::setzeEinstellungen(const Sicherungseinstellungen &e)
{
    m_einst = e;
    if (e.aktiv && e.intervallMinuten > 0)
        m_takt->start(e.intervallMinuten * 60 * 1000);
    else
        m_takt->stop();
}

void Sicherungsdienst::neuerStand()
{
    m_geaendert = false;
    m_zettelTakt->stop();
    const Veranstaltung *v = m_stand ? m_stand() : nullptr;
    m_merkmale = v ? sicherungsmerkmale(*v) : Sicherungsmerkmale{};
}

void Sicherungsdienst::aenderung()
{
    const Veranstaltung *v = m_stand ? m_stand() : nullptr;
    if (!v)
        return;
    m_geaendert = true;
    Sicherungsmerkmale neu = sicherungsmerkmale(*v);
    const auto anlaesse = erkenneAnlaesse(m_merkmale, neu);
    m_merkmale = std::move(neu);
    const QString pfad = m_pfad ? m_pfad() : QString();
    if (pfad.isEmpty())
        return;
    for (Sicherungsanlass a : anlaesse) {
        if (!anlassAktiv(m_einst, a))
            continue;
        if (a == Sicherungsanlass::VorFassungswechsel) {
            // Die Änderung ist im Speicher schon geschehen, die Datei hat noch den alten Stand.
            if (QFileInfo::exists(pfad))
                melde(sichereDateistand(pfad, a, m_einst), a);
        } else if (a == Sicherungsanlass::Wertungszettel) {
            // Digitale Bögen kommen oft im selben Moment. Eine Sicherung für alle statt je Bogen eine, sonst warten die Geräte.
            if (!m_zettelTakt->isActive())
                m_zettelTakt->start();
        } else {
            fuehreAus(a);
        }
    }
}

Sicherungsergebnis Sicherungsdienst::ereignis(Sicherungsanlass a)
{
    if (!anlassAktiv(m_einst, a))
        return {};
    return fuehreAus(a);
}

void Sicherungsdienst::zeitpunktErreicht()
{
    if (m_geaendert && anlassAktiv(m_einst, Sicherungsanlass::Zeit))
        fuehreAus(Sicherungsanlass::Zeit);
}

Sicherungsergebnis Sicherungsdienst::fuehreAus(Sicherungsanlass a)
{
    const Veranstaltung *v = m_stand ? m_stand() : nullptr;
    const QString pfad = m_pfad ? m_pfad() : QString();
    Sicherungsergebnis r;
    if (!v || pfad.isEmpty()) {
        r.fehler = QSATZ("Die Veranstaltung ist noch nicht gespeichert.");
        if (a == Sicherungsanlass::VonHand)
            melde(r, a);
        return r;
    }
    r = legeSicherungAn(*v, pfad, a, m_einst);
    if (r.ok)
        m_geaendert = false;
    melde(r, a);
    return r;
}

void Sicherungsdienst::melde(const Sicherungsergebnis &r, Sicherungsanlass a)
{
    if (r.ok) {
        m_fehler = r.zweitFehler.isEmpty() ? r.platzWarnung : r.zweitFehler;
        emit gesichert(r, a); // ein Fehler im zweiten Ziel steht in r.zweitFehler
    } else {
        m_fehler = r.fehler;
        emit fehlgeschlagen(r.fehler, a);
    }
}

} // namespace tz
