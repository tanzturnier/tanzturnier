#include "netzbetrieb.h"

#include "diagnose/flugschreiber.h"

#include "pruefliste.h"

#include "daten/speicher.h"
#include "kern/ablaufdefinition.h"
#include "kern/errechnetekombination.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/startbuchpunkte.h"
#include "kern/startgeld.h"
#include "kern/startnummern.h"
#include "kern/zeitplan.h"

#include <QNetworkProxy>
#include <QCryptographicHash>
#include <QDateTime>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QHostInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QSaveFile>
#include <QScopedValueRollback>
#include <QSslConfiguration>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>
#include <QWebSocket>

#include <algorithm>
#include <array>

namespace tz {

namespace {
const QString kMerkeTeams = QStringLiteral("teams"); // Merkliste der bestätigten Aufstellungen

const char *const kBereich = "veranstaltung";
const char *const kBereichKopf = "stand:kopf";
// Amtszeiten sind Epochensekunden: so weit auseinander gelten zwei Hauptrechner als gleichzeitig gestartet.
constexpr quint64 kGleichzeitigSekunden = 60;

QString turnierBereich(int id) { return QStringLiteral("turnier:%1").arg(id); }
// Startgeld-Buchungen (2026-12-20): eigener Bereich je Starter, keine Sperre.
const char *const kBereichStartgeld = "startgeld:";
QString startgeldBereich(int starterId) { return QLatin1String(kBereichStartgeld) + QString::number(starterId); }
bool istStartgeldBereich(const QString &b) { return b.startsWith(QLatin1String(kBereichStartgeld)); }
// Check-in-Buchungen (2026-12-28): ebenso, je Starter bzw. Wertungsrichter.
const char *const kBereichCheckin = "checkin:";
bool istCheckinBereich(const QString &b) { return b.startsWith(QLatin1String(kBereichCheckin)); }
QString zahlungKurz(const Zahlung &z)
{
    return QStringLiteral("%1 Starter %2, %3 Cent, %4%5")
        .arg(QString::fromStdString(z.kennung))
        .arg(z.starterId)
        .arg(z.betrag)
        .arg(QString::fromStdString(zahlartText(z.art)))
        .arg(z.ruecknahmeVon.empty() ? QString()
                                     : QStringLiteral(", Rücknahme von %1").arg(QString::fromStdString(z.ruecknahmeVon)));
}
QString teilSchluessel(int id) { return QStringLiteral("t:%1").arg(id); }
QByteArray kompakt(const QJsonObject &o) { return QJsonDocument(o).toJson(QJsonDocument::Compact); }
QJsonObject objektAus(const QByteArray &gepackt) { return QJsonDocument::fromJson(qUncompress(gepackt)).object(); }

// Stufe 2b: nachJson() in Kopf (ohne Turniere, mit ihrer Reihenfolge) und
// Turniere zerlegen bzw. wieder zusammensetzen. Keine eigene Feldliste: was
// speicher.cpp schreibt, geht mit.
void zerlegen(const QJsonObject &doc, QJsonObject &kopf, QMap<int, QJsonObject> &teile)
{
    kopf = doc;
    kopf.remove(QStringLiteral("turniere"));
    teile.clear();
    QJsonArray ids;
    for (const QJsonValue &w : doc.value(QStringLiteral("turniere")).toArray()) {
        const QJsonObject t = w.toObject();
        const int id = t.value(QStringLiteral("id")).toInt();
        ids.append(id);
        teile.insert(id, t);
    }
    kopf.insert(QStringLiteral("turnierIds"), ids);
}

// Bausteinvergleich beim Koppeln (Regel-Engine Schritt 8, Entwurf 5.3): Der
// Hauptrechner legt in den Kopf des Stands die Liste aller Bausteine, die die
// Veranstaltung verwendet (Schnappschüsse der Runden und `bausteine.erfordert`
// der Regelfassungen ihrer Turniere, auch nur eingebettet). Der Arbeitsplatz
// prüft sie vor dem Zusammensetzen gegen seinen Katalog (findeBaustein). Nur
// Hülle des Netzes, nicht Teil des Dateiformats: zusammensetzen nimmt sie
// heraus. Keine neue Protokollversion: Version 3 ist noch nicht ausgeliefert.
const char *const kBausteinliste = "bausteine";
// Ebenso nur Hülle: Der Hauptrechner nimmt Check-in-Buchungen an. Ein älterer
// Stand bestätigte sie und buchte nichts.
const char *const kNimmtCheckin = "nimmtCheckin";
// Im Netzstand, den der Hauptrechner verteilt: „checkins“ ist hier immer da (auch leer), sonst ist er ein älterer Stand und
// sagt nichts über Check-ins. „vorher“ gibt es nur hier: Amtszeit der vorigen Bereitstellung, aus der seine Datei stammt.
const char *const kNetzCheckins = "checkins";
const char *const kNetzVorher = "vorher";
const char *const kNetzTeams = "teams";

QJsonArray bausteinliste(const Veranstaltung &v, const QStringList &zusatz)
{
    QStringList l;
    auto dazu = [&l](const std::string &k) {
        const QString q = QString::fromStdString(k);
        if (!q.isEmpty() && !l.contains(q))
            l << q;
    };
    for (const Turnier &t : v.turniere) {
        for (const std::string &k : regelnDesTurniers(v, t).ablaeufe.erfordert)
            dazu(k);
        for (const Runde &r : t.runden)
            for (const Bausteinvermerk &b : r.schnappschuss.bausteine)
                dazu(b.kennung);
    }
    for (const QString &z : zusatz)
        if (!l.contains(z))
            l << z;
    l.sort();
    return QJsonArray::fromStringList(l);
}

// Bausteine der Liste, die dieser Programmstand nicht kennt (leer = alle bekannt).
QStringList fehlendeBausteine(const QJsonObject &kopf)
{
    QStringList f;
    for (const QJsonValue &w : kopf.value(QLatin1String(kBausteinliste)).toArray())
        if (!findeBaustein(w.toString().toStdString()))
            f << w.toString();
    return f;
}

QJsonObject zusammensetzen(QJsonObject kopf, const QMap<int, QJsonObject> &teile)
{
    kopf.remove(QLatin1String(kBausteinliste));
    kopf.remove(QLatin1String(kNimmtCheckin));
    const QJsonArray ids = kopf.take(QStringLiteral("turnierIds")).toArray();
    QJsonArray turniere;
    for (const QJsonValue &w : ids) {
        const auto it = teile.constFind(w.toInt());
        if (it != teile.constEnd())
            turniere.append(it.value());
    }
    kopf.insert(QStringLiteral("turniere"), turniere);
    return kopf;
}

QString pruefsumme(const QJsonObject &teil)
{
    return QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(teil).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256).toHex());
}

// Gekürzt: steht je Turnier und Rechner in der Datei.
QString kurzsumme(const QJsonObject &teil) { return pruefsumme(teil).left(16); }

const char *const kNetzstand = "netz"; // Schlüssel in nachJson

// Turnierteil ohne das, was der Check-in ändert.
QJsonObject ohneAnwesenheit(QJsonObject teil)
{
    QJsonArray l = teil.value(QStringLiteral("meldungen")).toArray();
    for (qsizetype i = 0; i < l.size(); ++i) {
        QJsonObject m = l.at(i).toObject();
        m.remove(QStringLiteral("anwesenheit"));
        m.remove(QStringLiteral("eingechecktUm"));
        l[i] = m;
    }
    teil.insert(QStringLiteral("meldungen"), l);
    return teil;
}

// Starter -> Anwesenheit, wie sie in der Datei steht.
QJsonObject anwesenheiten(const QJsonObject &teil)
{
    QJsonObject o;
    for (const QJsonValue &w : teil.value(QStringLiteral("meldungen")).toArray())
        o.insert(QString::number(w.toObject().value(QStringLiteral("starter")).toInt()), w.toObject().value(QStringLiteral("anwesenheit")));
    return o;
}

QJsonObject turnierTeil(const Turnier &t)
{
    // Gleicher Inhalt wie nachJson(…)["turniere"][0], aber ohne die
    // Regelfassungen einer Hilfsveranstaltung zu serialisieren.
    return turnierNachJson(t);
}

// Was seit der Grundlage `basis` in `heute` ein- oder ausgecheckt wurde, als Buchungen für den Stand `neu`. nullopt, wenn dort
// dieselbe Anwesenheit anders geändert ist: Das entscheidet ein Mensch. `neuBereitgestellt`: `heute` kann aus einer älteren
// Datei stammen. Fehlt dort, was die Grundlage schon hatte, ist das keine neuere Buchung; auch das entscheidet ein Mensch.
std::optional<QList<Checkinbuchung>> anwesenheitNachtragen(const Turnier &heute, const Turnier &neu, const QJsonObject &basis,
                                                           bool neuBereitgestellt)
{
    const QJsonObject dort = anwesenheiten(turnierTeil(heute)), hier = anwesenheiten(turnierTeil(neu));
    Turnier leer;
    leer.meldungen.emplace_back();
    const QJsonValue offen = anwesenheiten(turnierTeil(leer)).begin().value();
    QList<Checkinbuchung> l;
    for (const Meldung &m : heute.meldungen) {
        const QString s = QString::number(m.starterId);
        const Meldung *n = meldungVon(neu, m.starterId);
        if (!n || n->anwesenheit == m.anwesenheit || dort.value(s) == basis.value(s))
            continue;
        if (hier.value(s) != basis.value(s))
            return std::nullopt;
        if (neuBereitgestellt && basis.contains(s) && basis.value(s) != offen)
            return std::nullopt;
        Checkinbuchung b;
        b.kennung = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
        b.zeitpunkt = m.eingechecktUm;
        b.starterId = m.starterId;
        b.eintraege.push_back({heute.id, n->anwesenheit, m.anwesenheit, false, Sonderstart::Keine});
        l.append(b);
    }
    return l;
}

std::optional<Turnier> turnierAus(const QJsonObject &teil, QString *fehler = nullptr)
{
    const QJsonObject doc{{QStringLiteral("format"), kFormatVersion},
                          {QStringLiteral("turniere"), QJsonArray{teil}}};
    Veranstaltung v;
    if (teil.isEmpty() || !ausJson(doc, v, fehler) || v.turniere.size() != 1)
        return std::nullopt;
    return v.turniere.front();
}

// --- Sperrbereiche des Kopfs (2026-12-21) -----------------------------------
const char *const kHalterFenster = "fenster";
const char *const kKopfAuftrag = "kopf:";

bool istKopfSperre(const QString &b)
{
    return b == kSperreVeranstaltung || b == kSperreFlaechen || b == kSperreTurniere;
}

// Feste Feldliste je Ausschnitt (Schlüssel in nachJson). Bewusst ohne
// „checkin“ (enthält wrCheckin), „urkunden“, „starter“, „zahlungen“ usw.
QStringList kopfFelder(const QString &b)
{
    if (b == kSperreVeranstaltung)
        return {QStringLiteral("titel"),       QStringLiteral("datumVon"),          QStringLiteral("datumBis"),
                QStringLiteral("turnierstaette"), QStringLiteral("veranstalter"),   QStringLiteral("ausrichter"),
                QStringLiteral("startnummernModus"), QStringLiteral("startnummernWdsfZuerst"),
                QStringLiteral("startnummernUebrigeAb"), QStringLiteral("startnummernDreistellig"),
                QStringLiteral("aufstiegBerechnen"), QStringLiteral("regelwerk")};
    if (b == kSperreFlaechen)
        return {QStringLiteral("flaechen")};
    if (b == kSperreTurniere)
        return {QStringLiteral("turnierIds")};
    return {};
}

QJsonObject kopfOhne(QJsonObject kopf, const QStringList &bereiche)
{
    for (const QString &b : bereiche)
        for (const QString &f : kopfFelder(b))
            kopf.remove(f);
    kopf.remove(QStringLiteral("format")); // folgt aus den Turnieren (daten/speicher.h, Version 4), keine Stammdaten
    kopf.remove(QLatin1String(kBausteinliste));
    kopf.remove(QLatin1String(kNimmtCheckin));
    return kopf;
}

// Felder eines Kopf-Ausschnitts als kompakter Text (Vergleich vorher/nachher).
QByteArray kopfAusschnitt(const QJsonObject &kopf, const QString &b)
{
    QJsonObject o;
    for (const QString &f : kopfFelder(b))
        if (kopf.contains(f))
            o.insert(f, kopf.value(f));
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

bool istKopfAuftrag(const QString &auftragsbereich)
{
    return auftragsbereich.startsWith(QLatin1String(kKopfAuftrag)) && istKopfSperre(auftragsbereich.mid(5));
}
} // namespace

QString sperrbereichName(const Veranstaltung &v, const QString &bereich)
{
    if (bereich == kSperreVeranstaltung)
        return Netzbetrieb::tr("Stammdaten der Veranstaltung");
    if (bereich == kSperreFlaechen)
        return Netzbetrieb::tr("Flächen");
    if (bereich == kSperreTurniere)
        return Netzbetrieb::tr("Turnierliste");
    if (bereich == kPruefCheckin)
        return Netzbetrieb::tr("Check-in");
    if (bereich == kPruefStartgeld)
        return Netzbetrieb::tr("Startgeld");
    if (const auto id = netz::turnierAusBereich(bereich)) {
        for (const Turnier &t : v.turniere)
            if (t.id == *id)
                return Netzbetrieb::tr("Turnier „%1“").arg(QString::fromStdString(t.titel.empty() ? std::to_string(t.id) : t.titel));
        return Netzbetrieb::tr("Turnier %1").arg(*id);
    }
    return bereich;
}

QJsonObject kopfteil(const Veranstaltung &v, const QString &bereich, const QSet<int> &bekannt)
{
    QJsonObject kopf;
    QMap<int, QJsonObject> teile;
    zerlegen(nachJson(v), kopf, teile);
    QJsonObject t;
    for (const QString &f : kopfFelder(bereich))
        if (kopf.contains(f))
            t.insert(f, kopf.value(f));
    if (bereich == kSperreTurniere) {
        QJsonObject neu;
        for (auto it = teile.constBegin(); it != teile.constEnd(); ++it)
            if (!bekannt.contains(it.key()))
                neu.insert(QString::number(it.key()), it.value());
        t.insert(QStringLiteral("neu"), neu);
        // Turniere, die der Absender kannte: nur diese kann er gelöscht haben.
        if (!bekannt.isEmpty()) {
            QList<int> b(bekannt.begin(), bekannt.end());
            std::sort(b.begin(), b.end());
            QJsonArray a;
            for (int id : b)
                a.append(id);
            t.insert(QStringLiteral("bekannt"), a);
        }
    }
    return t;
}

bool wendeKopfteilAn(Veranstaltung &v, const QString &bereich, const QJsonObject &teil, const QSet<int> &gesperrt,
                     QString *fehler)
{
    auto fehlschlag = [fehler](const QString &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    if (bereich == kSperreVeranstaltung || bereich == kSperreFlaechen) {
        // Nur die Felder des Ausschnitts über den Dateileser lesen, dann einzeln
        // übernehmen: alles andere (Starter, Zahlungen, Check-in, Turniere)
        // bleibt wie im Modell des Hauptrechners.
        QJsonObject doc{{QStringLiteral("format"), kFormatVersion}, {QStringLiteral("turniere"), QJsonArray()}};
        for (const QString &f : kopfFelder(bereich))
            if (teil.contains(f))
                doc.insert(f, teil.value(f));
        Veranstaltung x;
        QString f;
        if (!ausJson(doc, x, &f))
            return fehlschlag(f.isEmpty() ? Netzbetrieb::tr("Ausschnitt nicht lesbar") : f);
        if (bereich == kSperreFlaechen) {
            QSet<int> bleibt;
            for (const Flaeche &fl : x.flaechen)
                bleibt.insert(fl.id);
            for (Turnier &t : v.turniere)
                if (t.flaecheId != 0 && !bleibt.contains(t.flaecheId) && !gesperrt.contains(t.id))
                    t.flaecheId = 0; // wie entferneFlaeche
            for (const Flaeche &fl : v.flaechen)
                if (!bleibt.contains(fl.id))
                    entferneFlaecheAusZeitplan(v, fl.id);
            v.flaechen = x.flaechen;
            return true;
        }
        const bool wirdEinheitlich = x.startnummernModus == StartnummernModus::Einheitlich
                                     && v.startnummernModus != StartnummernModus::Einheitlich;
        v.titel = x.titel;
        v.datumVon = x.datumVon;
        v.datumBis = x.datumBis;
        v.turnierstaette = x.turnierstaette;
        v.veranstalter = x.veranstalter;
        v.ausrichter = x.ausrichter;
        v.startnummernModus = x.startnummernModus;
        v.startnummernWdsfZuerst = x.startnummernWdsfZuerst;
        v.startnummernUebrigeAb = x.startnummernUebrigeAb;
        v.startnummernDreistellig = x.startnummernDreistellig;
        v.aufstiegBerechnen = x.aufstiegBerechnen;
        if (teil.contains(QStringLiteral("regelwerk")))
            v.regelwerk = x.regelwerk;
        if (wirdEinheitlich) // wie VeranstaltungSeite::modusGewaehlt
            for (const Turnier &t : v.turniere)
                for (const Meldung &m : t.meldungen)
                    if (Starter *s = findeStarter(v, m.starterId); s && m.startnummer > 0)
                        s->globaleNummer = m.startnummer;
        return true;
    }
    if (bereich == kSperreTurniere) {
        const QJsonArray ids = teil.value(QStringLiteral("turnierIds")).toArray();
        const QJsonObject neu = teil.value(QStringLiteral("neu")).toObject();
        const auto finde = [&v](int id) {
            const auto it = std::find_if(v.turniere.begin(), v.turniere.end(), [id](const Turnier &t) { return t.id == id; });
            return it == v.turniere.end() ? nullptr : &*it;
        };
        QList<int> reihe;
        std::vector<Turnier> neue;
        QSet<int> drin;
        for (const QJsonValue &w : ids) {
            const int id = w.toInt();
            if (id <= 0 || drin.contains(id))
                return fehlschlag(Netzbetrieb::tr("Turnierliste ungültig (Turnier %1)").arg(id));
            drin.insert(id);
            reihe.append(id);
            if (finde(id))
                continue;
            QString f;
            const auto t = turnierAus(neu.value(QString::number(id)).toObject(), &f);
            if (!t || t->id != id)
                return fehlschlag(Netzbetrieb::tr("Neues Turnier %1 nicht lesbar%2").arg(id).arg(f.isEmpty() ? QString() : QStringLiteral(": ") + f));
            neue.push_back(*t);
        }
        // Nur Reihenfolge und neue IDs übernehmen: Turniere, die der Absender
        // nicht kannte (inzwischen am Hauptrechner angelegt), bleiben, hinten.
        QSet<int> bekannt;
        const bool mitBekannt = teil.contains(QStringLiteral("bekannt"));
        for (const QJsonValue &w : teil.value(QStringLiteral("bekannt")).toArray())
            bekannt.insert(w.toInt());
        for (const Turnier &t : v.turniere)
            if (!drin.contains(t.id) && mitBekannt && !bekannt.contains(t.id)) {
                reihe.append(t.id);
                drin.insert(t.id);
            }
        QList<int> weg;
        for (const Turnier &t : v.turniere) {
            if (drin.contains(t.id))
                continue;
            weg.append(t.id);
            if (gesperrt.contains(t.id))
                return fehlschlag(Netzbetrieb::tr("„%1“ wird gerade an einem anderen Rechner bearbeitet und kann nicht "
                                                  "gelöscht werden.")
                                      .arg(QString::fromStdString(t.titel)));
            // Gemeinsam getanzt: Das Löschen ändert auch das führende Turnier bzw. die Partner.
            std::vector<const Turnier *> mit = partnerturniere(v, t);
            if (const Turnier *f = fuehrendesTurnier(v, t))
                mit.push_back(f);
            for (const Turnier *p : mit)
                if (gesperrt.contains(p->id))
                    return fehlschlag(Netzbetrieb::tr("„%1“ tanzt gemeinsam mit „%2“, und das wird gerade an einem anderen Rechner "
                                                      "bearbeitet. Gelöscht werden kann es erst danach.")
                                          .arg(QString::fromStdString(t.titel), QString::fromStdString(p->titel)));
        }
        // Wie am eigenen Rechner löschen: Die Paare der Partner gehen zurück, keine Kombination nennt das Turnier weiter.
        for (int id : weg)
            entferneTurnier(v, static_cast<int>(finde(id) - v.turniere.data()));
        std::vector<Turnier> liste;
        for (int id : reihe) {
            if (Turnier *t = finde(id))
                liste.push_back(std::move(*t));
            else
                liste.push_back(std::move(*std::find_if(neue.begin(), neue.end(), [id](const Turnier &x) { return x.id == id; })));
        }
        v.turniere = std::move(liste);
        raeumeErrechneteKombinationen(v);
        return true;
    }
    return fehlschlag(Netzbetrieb::tr("Unbekannter Bereich „%1“").arg(bereich));
}

namespace {

QString kurz(const QString &fp)
{
    // Fingerabdruck zum Vorlesen: erste 16 Zeichen in Vierergruppen.
    QStringList g;
    for (int i = 0; i < 16 && i < fp.size(); i += 4)
        g << fp.mid(i, 4);
    return g.join(QLatin1Char(' '));
}

QJsonObject hashAlsJson(const QHash<QString, QString> &h)
{
    QJsonObject o;
    for (auto it = h.constBegin(); it != h.constEnd(); ++it)
        o.insert(it.key(), it.value());
    return o;
}

QHash<QString, QString> hashAusJson(const QJsonObject &o)
{
    QHash<QString, QString> h;
    for (auto it = o.constBegin(); it != o.constEnd(); ++it)
        h.insert(it.key(), it.value().toString());
    return h;
}

bool privateAdresse(const QHostAddress &a)
{
    const quint32 v = a.toIPv4Address();
    return (v >> 24) == 10 || (v >> 20) == (172u << 4 | 1u) || (v >> 16) == (192u << 8 | 168u);
}

} // namespace

// ---------------------------------------------------------------------------
// Einstellungen

QString Netzeinstellungen::standardOrdner()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

Netzeinstellungen Netzeinstellungen::laden(const QString &ordner)
{
    Netzeinstellungen e;
    e.datenOrdner = ordner;
    QFile f(QDir(ordner).filePath(QStringLiteral("netz.json")));
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        e.rechnerKennung = o.value(QStringLiteral("rechnerKennung")).toString();
        e.rechnerName = o.value(QStringLiteral("rechnerName")).toString();
        if (const int p = o.value(QStringLiteral("ankuendigungsPort")).toInt(); p > 0 && p < 65536)
            e.ankuendigungsPort = static_cast<quint16>(p);
        if (const int p = o.value(QStringLiteral("dienstPort")).toInt(); p > 0 && p < 65536)
            e.dienstPort = static_cast<quint16>(p);
        e.angeheftet = hashAusJson(o.value(QStringLiteral("angeheftet")).toObject());
        e.kopplungscodes = hashAusJson(o.value(QStringLiteral("kopplungscodes")).toObject());
        const QJsonObject a = o.value(QStringLiteral("amtszeiten")).toObject();
        for (auto it = a.constBegin(); it != a.constEnd(); ++it)
            e.amtszeiten.insert(it.key(), static_cast<quint64>(it.value().toDouble()));
        const QJsonObject l = o.value(QStringLiteral("letzteKopplung")).toObject();
        e.letzteVeranstaltung = l.value(QStringLiteral("veranstaltung")).toString();
        e.letzteVeranstaltungName = l.value(QStringLiteral("name")).toString();
        e.letzteAdresse = l.value(QStringLiteral("adresse")).toString();
        e.letzterPort = static_cast<quint16>(l.value(QStringLiteral("port")).toInt());
        e.vonSelbstBereitstellen = o.value(QStringLiteral("vonSelbstBereitstellen")).toBool(true);
        e.kopplungscodeVerlangen = o.value(QStringLiteral("kopplungscodeVerlangen")).toBool(false);
        const QJsonObject tr = o.value(QStringLiteral("turnierRechner")).toObject();
        for (auto it = tr.constBegin(); it != tr.constEnd(); ++it)
            for (const QJsonValue &w : it.value().toArray())
                e.turnierRechner[it.key()] << w.toString();
        const QJsonObject sp = o.value(QStringLiteral("turniersperren")).toObject();
        for (auto it = sp.constBegin(); it != sp.constEnd(); ++it)
            e.turniersperren.insert(it.key(), it.value().toObject());
    }
    if (e.rechnerKennung.isEmpty())
        e.rechnerKennung = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (e.rechnerName.trimmed().isEmpty()) {
        QString n = QHostInfo::localHostName();
        if (n.endsWith(QLatin1String(".local")))
            n.chop(6);
        e.rechnerName = n.isEmpty() ? QStringLiteral("Rechner") : n;
    }
    return e;
}

bool Netzeinstellungen::speichern(QString *fehler) const
{
    if (!QDir().mkpath(datenOrdner)) {
        if (fehler)
            *fehler = QStringLiteral("Ordner %1 lässt sich nicht anlegen").arg(datenOrdner);
        return false;
    }
    const QString pfad = QDir(datenOrdner).filePath(QStringLiteral("netz.json"));
    // Vorhandene Werte (z. B. Ports, Name) bleiben, wenn sie nur für diesen
    // Lauf über Programmschalter überschrieben sind.
    QJsonObject o;
    {
        QFile alt(pfad);
        if (alt.open(QIODevice::ReadOnly))
            o = QJsonDocument::fromJson(alt.readAll()).object();
    }
    o[QStringLiteral("format")] = 1;
    o[QStringLiteral("rechnerKennung")] = neueKennung.isEmpty() ? rechnerKennung : neueKennung;
    if (!o.contains(QStringLiteral("rechnerName")))
        o[QStringLiteral("rechnerName")] = rechnerName;
    o[QStringLiteral("angeheftet")] = hashAlsJson(angeheftet);
    o[QStringLiteral("kopplungscodes")] = hashAlsJson(kopplungscodes);
    o[QStringLiteral("vonSelbstBereitstellen")] = vonSelbstBereitstellen;
    o[QStringLiteral("kopplungscodeVerlangen")] = kopplungscodeVerlangen;
    QJsonObject rechner, sperren;
    for (auto it = turnierRechner.constBegin(); it != turnierRechner.constEnd(); ++it)
        rechner.insert(it.key(), QJsonArray::fromStringList(it.value()));
    for (auto it = turniersperren.constBegin(); it != turniersperren.constEnd(); ++it)
        sperren.insert(it.key(), it.value());
    o[QStringLiteral("turnierRechner")] = rechner;
    o[QStringLiteral("turniersperren")] = sperren;
    QJsonObject a;
    for (auto it = amtszeiten.constBegin(); it != amtszeiten.constEnd(); ++it)
        a.insert(it.key(), static_cast<double>(it.value()));
    o[QStringLiteral("amtszeiten")] = a;
    o[QStringLiteral("letzteKopplung")] = QJsonObject{{QStringLiteral("veranstaltung"), letzteVeranstaltung},
                                                      {QStringLiteral("name"), letzteVeranstaltungName},
                                                      {QStringLiteral("adresse"), letzteAdresse},
                                                      {QStringLiteral("port"), letzterPort}};
    QSaveFile f(pfad);
    if (!f.open(QIODevice::WriteOnly)) {
        if (fehler)
            *fehler = f.errorString();
        return false;
    }
    f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (fehler)
            *fehler = f.errorString();
        return false;
    }
    // Enthält am Hauptrechner Kopplungscodes: nur für den Eigentümer.
    QFile::setPermissions(pfad, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return true;
}

Netzeinstellungen Netzeinstellungen::ausArgumenten(const QStringList &argumente)
{
    auto wert = [&argumente](const char *name) -> QString {
        const qsizetype i = argumente.indexOf(QString::fromLatin1(name));
        return i >= 0 && i + 1 < argumente.size() ? argumente.at(i + 1) : QString();
    };
    QString ordner = wert("--netz-datenordner");
    if (ordner.isEmpty())
        ordner = standardOrdner();
    Netzeinstellungen e = laden(ordner);
    if (const int p = wert("--netz-port-ankuendigung").toInt(); p > 0 && p < 65536)
        e.ankuendigungsPort = static_cast<quint16>(p);
    if (const int p = wert("--netz-port-dienst").toInt(); p > 0 && p < 65536)
        e.dienstPort = static_cast<quint16>(p);
    if (const QString n = wert("--netz-rechnername"); !n.isEmpty())
        e.rechnerName = n;
    return e;
}

// ---------------------------------------------------------------------------
// Netzbetrieb

Netzbetrieb::Netzbetrieb(Netzeinstellungen e, QObject *eltern) : QObject(eltern), m_e(std::move(e))
{
    m_sendeTakt.setSingleShot(true);
    m_sendeTakt.setInterval(400);
    connect(&m_sendeTakt, &QTimer::timeout, this, &Netzbetrieb::sendeStand);
    m_anwendeTakt.setSingleShot(true);
    m_anwendeTakt.setInterval(60);
    connect(&m_anwendeTakt, &QTimer::timeout, this, &Netzbetrieb::anwenden);
    m_pruefTakt.setInterval(250);
    connect(&m_pruefTakt, &QTimer::timeout, this, &Netzbetrieb::pruefen);
    // Stufe 2b: Eingaben am Arbeitsplatz entprellt stellen; hängende Sperren des
    // Kopfs verfallen nach 30 s ohne Verbindung, die eines Turniers nie.
    m_apTakt.setSingleShot(true);
    m_apTakt.setInterval(300);
    connect(&m_apTakt, &QTimer::timeout, this, &Netzbetrieb::apSenden);
    m_zeiten.sperreVerfaelltAbMs = 30000;
    // 2026-12-21: Turniersperren erscheinen auch als Sperrbereiche.
    connect(this, &Netzbetrieb::sperreErgebnis, this, [this](int id, bool erteilt, const QString &name) {
        if (!erteilt)
            m_halter.remove(netz::turnierSperrbereich(id)); // kein Halter ohne Sperre
        emit bereichErgebnis(netz::turnierSperrbereich(id), erteilt, name);
    });
    connect(this, &Netzbetrieb::sperreVerloren, this, [this](int id, const QString &grund, const QString &gesichert) {
        m_halter.remove(netz::turnierSperrbereich(id));
        emit bereichVerloren(netz::turnierSperrbereich(id), grund, gesichert);
    });
    connect(this, &Netzbetrieb::eingabeAbgelehnt, this, [this](int id, const QString &grund, const QString &gesichert) {
        m_halter.remove(netz::turnierSperrbereich(id));
        emit bereichVerloren(netz::turnierSperrbereich(id), grund, gesichert);
    });
}

Netzbetrieb::~Netzbetrieb()
{
    m_pruefTakt.stop();
    if (m_knoten && m_knoten->nimmtTeil())
        protokolliere(QStringLiteral("Programmende: Teilnahme beendet"));
    m_knoten.reset(); // vor dem Kanal (Kind dieses Objekts)
}

void Netzbetrieb::setzeKanal(netz::AnkuendigungsKanal *kanal)
{
    m_kanal = kanal;
    m_kanalEigen = false;
}

void Netzbetrieb::setzeProtokolldatei(const QString &pfad)
{
    if (m_protokoll.isOpen())
        m_protokoll.close();
    if (pfad.isEmpty())
        return;
    m_protokoll.setFileName(pfad);
    if (!m_protokoll.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        qWarning("netzprotokoll: %s nicht beschreibbar", qPrintable(pfad));
}

void Netzbetrieb::protokolliere(const QString &text)
{
    Flugschreiber::vermerke(QStringLiteral("netz"), text);
    const QString zeile = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"))
                          + QStringLiteral("  ") + text;
    if (m_protokoll.isOpen()) {
        m_protokoll.write(zeile.toUtf8() + '\n');
        m_protokoll.flush();
    }
}

void Netzbetrieb::einstellungenSichern()
{
    if (m_fluechtig)
        return;
    QString f;
    if (!m_e.speichern(&f))
        protokolliere(QStringLiteral("FEHLER Einstellungen nicht gespeichert: %1").arg(f));
}

void Netzbetrieb::melde(Fehlerart art, const QString &text)
{
    protokolliere(QStringLiteral("MELDUNG %1: %2").arg(static_cast<int>(art)).arg(text));
    emit fehler(art, text);
}

bool Netzbetrieb::starte(QString *fehlerText)
{
    if (m_knoten)
        return true;
    protokolliere(QStringLiteral("Start: Rechner „%1“ (%2), Datenordner %3, UDP %4, Dienst %5, Qt %6, %7")
                      .arg(m_e.rechnerName, m_e.rechnerKennung, QDir::toNativeSeparators(m_e.datenOrdner))
                      .arg(m_e.ankuendigungsPort)
                      .arg(m_e.dienstPort)
                      .arg(QString::fromLatin1(qVersion()), QSysInfo::prettyProductName()));
    QDir().mkpath(m_e.datenOrdner);
    QString f;
    const auto id = netz::identitaetLadenOderErzeugen(m_e.datenOrdner, m_e.rechnerName, &f);
    if (!id)
        protokolliere(QStringLiteral("FEHLER TLS-Identität: %1 (Hauptrechner nicht möglich)").arg(f));
    if (!m_kanal) {
        auto *udp = new netz::UdpKanal(this);
        m_kanal = udp;
        m_kanalEigen = true;
        if (udp->starte(m_e.ankuendigungsPort)) {
            m_multicast = udp->multicastAktiv();
            protokolliere(QStringLiteral("UDP-Ankündigung auf Port %1 gebunden, Multicast %2 %3")
                              .arg(m_e.ankuendigungsPort)
                              .arg(QString::fromLatin1(netz::kMulticastGruppe),
                                   m_multicast ? QStringLiteral("aktiv") : QStringLiteral("NICHT aktiv (nur Broadcast)")));
        } else {
            m_udpBereit = false;
            protokolliere(QStringLiteral("FEHLER UDP-Port %1 nicht belegbar: Suche im Netz nicht möglich, "
                                         "Adresse von Hand geht weiter")
                              .arg(m_e.ankuendigungsPort));
        }
    }
    if (!m_e.neueKennung.isEmpty())
        m_e.rechnerKennung = std::exchange(m_e.neueKennung, {});
    m_knoten = std::make_unique<netz::Knoten>(m_e.rechnerKennung, m_e.rechnerName, m_kanal.data(), m_uhr, m_zeiten);
    m_knoten->setzeDienstAdresse(m_dienstAdresse, m_e.dienstPort);
    m_knoten->setzeProgramm(m_programm);
    if (id) {
        m_knoten->setzeIdentitaet(*id);
        protokolliere(QStringLiteral("Eigener Fingerabdruck: %1").arg(id->fingerabdruck()));
    }
    m_knoten->setzeAngeheftete(m_e.angeheftet);
    m_knoten->setzeDiagnosequelle([this] { return m_diagnosequelle ? m_diagnosequelle() : QByteArray(); });
    connect(m_knoten.get(), &netz::Knoten::diagnoseEmpfangen, this, &Netzbetrieb::diagnoseEmpfangen);
    // R2-NP-03: kopiertes Rechnerabbild. Die laufende Teilnahme behält die alte Kennung, an ihr hängen die Sperren.
    connect(m_knoten.get(), &netz::Knoten::gleicheKennung, this, [this](const QString &name) {
        if (!m_e.neueKennung.isEmpty())
            return;
        m_e.neueKennung = QUuid::createUuid().toString(QUuid::WithoutBraces);
        m_e.speichern();
        melde(Fehlerart::AndererHauptrechner,
              tr("Der Rechner „%1“ hat dieselbe Rechnerkennung wie dieser, vermutlich stammen beide aus demselben Rechnerabbild. "
                 "Dieser Rechner hat sich eine neue Kennung gegeben. Bitte Tanzturnier hier neu starten.")
                  .arg(name));
    });

    connect(m_knoten.get(), &netz::Knoten::rolleGeaendert, this, [this](netz::Rolle r) {
        protokolliere(QStringLiteral("Rolle: %1").arg(netz::rolleText(r)));
        emit zustandGeaendert();
    });
    connect(m_knoten.get(), &netz::Knoten::ampelGeaendert, this, [this](netz::Ampelfarbe a) {
        protokolliere(QStringLiteral("Ampel: %1").arg(netz::ampelText(a)));
        if (a != netz::Ampelfarbe::Rot && m_modus == Modus::Arbeitsplatz)
            m_warAngemeldet = true;
        emit zustandGeaendert();
    });
    connect(m_knoten.get(), &netz::Knoten::aenderung, this, [this](const netz::Aenderung &a) {
        if (m_modus == Modus::Arbeitsplatz)
            m_anwendeTakt.start();
        else if (m_modus == Modus::Hauptrechner)
            fremdeAenderungAmHauptrechner(a);
    });
    m_knoten->setzeAuftragspruefung([this](netz::Auftrag &a) { return pruefeAuftrag(a); });
    m_knoten->setzeSpeicherpruefung([this] { return m_speicherpruefung ? m_speicherpruefung() : QString(); });
    connect(m_knoten.get(), &netz::Knoten::andererRechnerAntwortet, this, [this](const QString &rechner, const QString &name) {
        if (m_modus != Modus::Arbeitsplatz || ++m_andererGemeldet > 2)
            return;
        // Beim ersten Mal nur vermerken: Kündigt sich der Ersatzrechner im Netz an, folgt ihm das Netzmodul gleich von selbst.
        if (m_andererGemeldet < 2) {
            protokolliere(QStringLiteral("Unter der Adresse des Hauptrechners antwortet „%1“ (%2)").arg(name, rechner));
            return;
        }
        const QString bisher = m_ziel.hauptrechnerName.isEmpty() ? veranstaltungName() : m_ziel.hauptrechnerName;
        melde(Fehlerart::AndererHauptrechner,
              tr("Unter der Adresse des Hauptrechners „%1“ antwortet jetzt ein anderer Rechner: „%2“. Hier geöffnete Turniere lassen sich "
                 "weiter bearbeiten, übertragen wird vorerst nichts.\n\nErsetzt „%2“ den Hauptrechner: Netzwerk → Verbindung trennen, dann neu "
                 "suchen und mit „%2“ verbinden. Noch nicht übertragene Eingaben gehen danach dorthin. Passen sie nicht zum Stand dort, liegen "
                 "sie unter „Nicht übertragene Eingaben“ (Netzwerkstatus).")
                  .arg(bisher, name.isEmpty() ? tr("unbekannt") : name));
    });
    connect(m_knoten.get(), &netz::Knoten::sperreBeantwortet, this, &Netzbetrieb::sperreAntwort);
    connect(m_knoten.get(), &netz::Knoten::freigabeOffen, this, [this](const QString &bereich, bool verneint) {
        const auto id = netz::turnierAusBereich(bereich);
        if (!id || m_modus != Modus::Arbeitsplatz)
            return;
        m_freigabeWartet.insert(*id, verneint);
        protokolliere(verneint ? QStringLiteral("Turnier %1: Der Hauptrechner lässt diesen Rechner keine Turniere führen").arg(*id)
                               : QStringLiteral("Turnier %1: Der Hauptrechner fragt, ob dieser Rechner Turniere führen darf").arg(*id));
        if (!verneint)
            emit freigabeWartet(*id);
    });
    m_knoten->setzeFreigabepruefung([this](const QString &rechner, const QString &name) { return pruefeFreigabe(rechner, name); });
    m_knoten->setzeVorErteilung([this](const QString &bereich, const QString &rechner) { vorErteilung(bereich, rechner); });
    connect(m_knoten.get(), &netz::Knoten::sperrenGeaendert, this, [this] { sperrenPruefen(); });
    connect(m_knoten.get(), &netz::Knoten::angehefteteGeaendert, this, [this] {
        m_e.angeheftet = m_knoten->angeheftete();
        protokolliere(QStringLiteral("Angeheftete Fingerabdrücke: %1").arg(m_e.angeheftet.size()));
        einstellungenSichern();
    });
    connect(m_knoten.get(), &netz::Knoten::fingerabdruckAbgelehnt, this,
            [this](const QString &hr, const QString &erwartet, const QString &gesehen) {
                const bool angeheftet = !m_e.angeheftet.value(hr).isEmpty() && m_e.angeheftet.value(hr) == erwartet;
                const QString name = m_ziel.hauptrechnerName.isEmpty() ? hr : m_ziel.hauptrechnerName;
                if (angeheftet)
                    melde(Fehlerart::FingerabdruckGeaendert,
                          tr("Der Hauptrechner „%1“ weist sich mit einem anderen Zertifikat aus als bei der ersten "
                             "Kopplung.\n\nGespeichert: %2\nJetzt:      %3\n\nDas passiert nach einer Neuinstallation "
                             "des Hauptrechners – oder wenn sich ein anderer Rechner für ihn ausgibt. Nur wenn Sie "
                             "sicher sind, den alten Fingerabdruck bewusst verwerfen.")
                              .arg(name, kurz(erwartet), kurz(gesehen)));
                else
                    melde(Fehlerart::FingerabdruckPasstNicht,
                          tr("Das Zertifikat des Hauptrechners „%1“ passt nicht zum angekündigten Fingerabdruck.\n\n"
                             "Erwartet: %2\nGesehen:  %3\n\nVerbindung abgelehnt.")
                              .arg(name, kurz(erwartet), kurz(gesehen)));
            });
    connect(m_knoten.get(), &netz::Knoten::auftragAbgelehnt, this,
            [this](const netz::Auftrag &a, const QString &grund) {
                protokolliere(QStringLiteral("Auftrag %1 (%2) abgelehnt: %3").arg(a.auftragNr).arg(a.bereich, grund));
                if (m_modus == Modus::Arbeitsplatz && a.urheber == m_e.rechnerKennung)
                    apAbgelehnt(a, grund);
            });
    m_pruefTakt.start();
    if (fehlerText)
        fehlerText->clear();
    return true;
}

void Netzbetrieb::sperreAntwort(const QString &bereich, bool erteilt, const QString &name)
{
    if (!netz::turnierAusBereich(bereich)) {
        // Kopf-Ausschnitt (2026-12-21)
        const bool erneut = m_kopfNeuAngefragt.remove(bereich);
        protokolliere(QStringLiteral("Sperre %1: %2%3")
                          .arg(bereich, erteilt ? QStringLiteral("erteilt") : QStringLiteral("nicht erteilt"),
                               name.isEmpty() ? QString() : QStringLiteral(" (Inhaber „%1“)").arg(name)));
        if (!m_kopfHalte.contains(bereich))
            return;
        if (erteilt) {
            if (m_kopfHalte.value(bereich) == Halt::Angefragt) {
                m_kopfHalte[bereich] = Halt::Gehalten;
                // Grundlage: zuletzt empfangener Ausschnitt (gleicher Stand wird nicht gesendet).
                if (m_modus == Modus::Arbeitsplatz && !m_kopf.isEmpty()) {
                    QSet<int> bekannt;
                    for (auto it = m_teile.constBegin(); it != m_teile.constEnd(); ++it)
                        bekannt.insert(it.key());
                    if (const auto v = zusammenbauen())
                        m_kopfGesendet[bereich] = kompakt(kopfteil(*v, bereich, bekannt));
                }
                emit bereichErgebnis(bereich, true, name);
            }
        } else if (m_kopfHalte.value(bereich) == Halt::Gehalten && erneut) {
            kopfVerlieren(bereich, tr("„%1“ wird inzwischen an Rechner „%2“ bearbeitet.")
                                       .arg(sperrbereichName(m_empfangen.value_or(Veranstaltung()), bereich), name),
                          sichereKopfteil(bereich, tr("Sperre vergeben")));
        } else if (m_kopfHalte.value(bereich) == Halt::Angefragt) {
            m_kopfHalte.remove(bereich);
            m_halter.remove(bereich);
            emit bereichErgebnis(bereich, false, name);
        }
        emit uebertragungGeaendert();
        return;
    }
    const int t = *netz::turnierAusBereich(bereich);
    if (erteilt && m_modus == Modus::Arbeitsplatz && m_aufschub && m_aufschub()) {
        // Der Arbeitsstand muss erst nachziehen, sonst ginge ein alter als neuer hinaus.
        QTimer::singleShot(200, this, [this, bereich, name] { 
            // Inzwischen kann der Hauptrechner sie gelöst und ein anderer sie bekommen haben.
            QString bei;
            bool meins = false;
            for (const netz::Sperre &s : sperren())
                if (s.bereich == bereich) {
                    meins = s.inhaber == m_e.rechnerKennung;
                    bei = s.inhaberName;
                }
            sperreAntwort(bereich, meins, meins ? name : bei);
        });
        return;
    }
    const bool erneut = m_neuAngefragt.remove(t);
    protokolliere(QStringLiteral("Sperre Turnier %1: %2%3")
                      .arg(t)
                      .arg(erteilt ? QStringLiteral("erteilt") : QStringLiteral("nicht erteilt"))
                      .arg(name.isEmpty() ? QString() : QStringLiteral(" (Inhaber „%1“)").arg(name)));
    if (erteilt)
        m_freigabeWartet.remove(t);
    if (!m_halte.contains(t))
        return;
    if (erteilt) {
        // Schon empfangene, noch nicht angewandte Änderungen zuerst: Ab jetzt gilt für
        // das Turnier der Arbeitsstand, sie kämen nicht mehr hinein.
        if (m_modus == Modus::Arbeitsplatz && m_halte.value(t) == Halt::Angefragt) {
            anwenden();
            // Was hier bearbeitet wird, muss der Stand des Hauptrechners sein, sonst überschriebe ihn die erste Eingabe.
            if (const Veranstaltung *v = m_arbeit ? m_arbeit() : nullptr; v && m_empfangen && m_teile.contains(t))
                for (const Turnier &x : v->turniere)
                    if (x.id == t && kompakt(turnierTeil(x)) != kompakt(m_teile.value(t))) {
                        zeigeEmpfangenes();
                        break;
                    }
            if (!m_halte.contains(t))
                return;
        }
        if (m_halte.value(t) == Halt::Angefragt) {
            pruefeBestaetigte(); // bevor unten der Stand von dort als bestätigt gilt
            m_halte[t] = Halt::Gehalten;
            m_gesendet[t] = m_teile.contains(t) ? kompakt(m_teile.value(t)) : QByteArray();
            m_grundlage.insert(t, m_knoten->protokoll()->bereichsstand(turnierBereich(t)));
            m_nachpruefen.remove(t);
            m_checkinEingetragen.remove(t);
            // Schon früher hier bearbeitet: Ab jetzt zählt der eben übernommene Stand.
            if (m_modus == Modus::Arbeitsplatz && m_bestaetigtGeprueft == bereitstellungJetzt() && m_teile.contains(t) && QFile::exists(bestaetigtPfad(t)))
                m_bestaetigt.insert(t, {m_teile.value(t), bereitstellungJetzt()});
            nimmLaufendAuf(t, true); // vor dem Fenster: Es zeigt dann gleich den eigenen Stand
            emit sperreErgebnis(t, true, name);
            checkinsEintragen(t); // gebucht, aber im empfangenen Stand noch nicht enthalten
        }
    } else if (m_halte.value(t) == Halt::Gehalten && erneut) {
        // Nach dem Wiederverbinden: inzwischen an einen anderen vergeben.
        sperrenPruefen();
        if (m_halte.contains(t))
            verliereTurnier(t, hindernis(t).isEmpty() ? tr("Das Turnier ist inzwischen an Rechner „%1“ geöffnet.").arg(name) : hindernis(t),
                            tr("Sperre vergeben"));
    } else if (m_halte.value(t) == Halt::Angefragt) {
        m_halte.remove(t);
        nimmLaufendAuf(t, false);
        emit sperreErgebnis(t, false, name);
    }
    emit uebertragungGeaendert();
}

// Gehaltene Turniersperre ist weg. Nicht Gestelltes geht in die Prüfliste; über einen
// gestellten Auftrag entscheidet noch die Antwort des Hauptrechners.
void Netzbetrieb::verliereTurnier(int turnierId, const QString &grund, const QString &sicherungsgrund)
{
    QString pfad;
    // Neu bereitgestellt: Dort kann eine ältere Sicherung geöffnet sein. Dann fehlt auch schon Bestätigtes.
    const bool neuBereitgestellt = m_modus == Modus::Arbeitsplatz && m_knoten && m_knoten->verbindung()
                                   && bereitstellungJetzt() != bereitstellung(m_angewandt.amtszeit, m_angewandt.ordner);
    const bool offen = m_schmutzig.contains(turnierId) || m_unterwegs.contains(turnierId);
    if ((neuBereitgestellt || m_schmutzig.contains(turnierId)) && m_arbeit && m_arbeit())
        for (const Turnier &x : m_arbeit()->turniere)
            if (x.id == turnierId && (offen || !hauptrechnerHatte(turnierId, turnierTeil(x), m_bestaetigt.value(turnierId).auftrag)))
                pfad = sichereEingabe(turnierId, kompakt(turnierTeil(x)), sicherungsgrund);
    if (!pfad.isEmpty() && m_unterwegs.contains(turnierId))
        m_verlustGesichert.insert(turnierId);
    m_halte.remove(turnierId);
    m_schmutzig.remove(turnierId);
    m_freigebenNach.remove(turnierId);
    m_gesendet.remove(turnierId);
    m_grundlage.remove(turnierId);
    m_nachpruefen.remove(turnierId);
    m_aenderungen.remove(turnierId);
    if (const auto teams = m_teams.find(turnierId); teams != m_teams.end()) { // gesichert; im Auftrag entscheidet erst der Kopf danach
        teams->removeIf([&](const QMap<int, Teamstand>::iterator &x) { return x->bestaetigt == 0 && !(m_unterwegs.contains(turnierId) && x->gestellt == x->stand); });
        if (teams->isEmpty())
            m_teams.erase(teams);
    }
    if (pfad.isEmpty())
        hebeBestaetigtAuf(turnierId);
    if (m_knoten && m_knoten->verbindung())
        m_knoten->verbindung()->sperreFreigeben(netz::turnierSperrbereich(turnierId)); // nicht erneut anfordern
    protokolliere(QStringLiteral("Sperre Turnier %1 verloren: %2").arg(turnierId).arg(grund));
    emit sperreVerloren(turnierId, grund, pfad);
}

// --- Wer darf Turniere führen? ---------------------------------------------

netz::HauptrechnerDienst::Freigabe Netzbetrieb::pruefeFreigabe(const QString &rechner, const QString &name)
{
    using F = netz::HauptrechnerDienst::Freigabe;
    if (darfTurniereFuehren(rechner))
        return F::Erlaubt;
    if (m_freigabeVerneint.contains(rechner))
        return F::Verweigert;
    if (!m_freigabeGefragt.contains(rechner)) {
        m_freigabeGefragt.insert(rechner, name);
        protokolliere(QStringLiteral("„%1“ (%2) möchte ein Turnier führen: Frage an die Turnierleitung").arg(name, rechner));
        emit freigabeErbeten(rechner, name);
    }
    return F::Offen;
}

bool Netzbetrieb::darfTurniereFuehren(const QString &rechner) const
{
    return !m_freigabePflicht || m_codeVerlangt || m_e.turnierRechner.value(m_kennung).contains(rechner);
}

void Netzbetrieb::entscheideFreigabe(const QString &rechner, bool erlaubt)
{
    if (m_modus != Modus::Hauptrechner || !m_knoten || !m_knoten->dienst())
        return;
    protokolliere(QStringLiteral("„%1“ darf Turniere führen: %2")
                      .arg(m_apNamen.value(rechner, m_freigabeGefragt.value(rechner, rechner)), erlaubt ? QStringLiteral("ja") : QStringLiteral("nein")));
    m_freigabeGefragt.remove(rechner);
    QStringList &l = m_e.turnierRechner[m_kennung];
    l.removeAll(rechner);
    if (erlaubt) {
        l.append(rechner);
        m_freigabeVerneint.remove(rechner);
    } else {
        m_freigabeVerneint.insert(rechner);
    }
    einstellungenSichern();
    m_knoten->dienst()->freigabeEntschieden(rechner);
}

QMap<QString, QString> Netzbetrieb::verbundeneRechner() const
{
    QMap<QString, QString> m;
    if (m_knoten && m_knoten->dienst())
        for (const QString &r : m_knoten->dienst()->arbeitsplaetze())
            m.insert(r, m_apNamen.value(r, r));
    return m;
}

QString Netzbetrieb::hindernis(int turnierId) const
{
    if (m_modus != Modus::Arbeitsplatz)
        return {};
    if (!kannBuchen())
        return tr("Keine Verbindung zum Hauptrechner. Sobald sie steht, wird das Turnier von selbst angefragt.");
    const auto it = m_freigabeWartet.constFind(turnierId);
    if (it == m_freigabeWartet.constEnd())
        return {};
    return *it ? tr("Der Hauptrechner lässt diesen Rechner keine Turniere führen. Ändern lässt sich das dort unter Netzwerk → Netzwerkstatus.")
               : tr("Am Hauptrechner wird gerade gefragt, ob dieser Rechner Turniere führen darf …");
}

// Hauptrechner: Turniersperren der Arbeitsplätze für einen Neustart merken.
void Netzbetrieb::merkeTurniersperren()
{
    QJsonArray liste;
    for (const netz::Sperre &s : sperren())
        if (s.turnier > 0 && s.inhaber != m_e.rechnerKennung)
            liste.append(QJsonObject{{QStringLiteral("bereich"), s.bereich},
                                     {QStringLiteral("inhaber"), s.inhaber},
                                     {QStringLiteral("inhaberName"), s.inhaberName}});
    const QJsonObject bisher = m_e.turniersperren.value(m_kennung);
    const bool frisch = QDateTime::fromString(bisher.value(QStringLiteral("zeit")).toString(), Qt::ISODate).secsTo(QDateTime::currentDateTimeUtc()) < 3600;
    if (liste == bisher.value(QStringLiteral("liste")).toArray() && (frisch || liste.isEmpty()))
        return; // stündlich auffrischen: Die Frist beim Neustart zählt ab dem letzten Betrieb
    if (liste.isEmpty())
        m_e.turniersperren.remove(m_kennung);
    else
        m_e.turniersperren.insert(m_kennung, {{QStringLiteral("zeit"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
                                              {QStringLiteral("liste"), liste}});
    einstellungenSichern();
}

// --- Laufender Stand auf der Platte ------------------------------------------
// Was der Hauptrechner noch nicht bestätigt hat, steht auch auf der Platte dieses
// Rechners. Stürzt er ohne Verbindung ab, nimmt er das Turnier nach dem nächsten
// Verbinden damit wieder auf (gleiches Format wie die Prüfliste, dazu „bekannt“:
// Prüfsummen der Stände am Hauptrechner, auf denen es aufsetzt).

QString Netzbetrieb::laufendPfad(int turnierId) const
{
    const QByteArray k = QCryptographicHash::hash(m_kennung.toUtf8(), QCryptographicHash::Sha256).toHex().left(16);
    return QDir(m_e.datenOrdner).filePath(QStringLiteral("laufend/%1-%2.json").arg(QString::fromLatin1(k)).arg(turnierId));
}

bool Netzbetrieb::schreibeLaufend(int turnierId, const QJsonObject &teil, const QJsonArray &starter, bool bestaetigt)
{
    const QByteArray j = kompakt(teil) + kompakt(QJsonObject{{QStringLiteral("starter"), starter}});
    if (m_laufendStand.value(turnierId) == j)
        return true;
    // bestaetigt: von diesem Hauptrechner in dieser Amtszeit
    if (!schreibeStand(laufendPfad(turnierId), turnierId, teil, starter, bestaetigt ? bereitstellung(m_angewandt.amtszeit, m_angewandt.ordner) : QString(),
                      bestaetigt ? m_bestaetigt.value(turnierId).auftrag : 0))
        return false;
    m_laufendStand.insert(turnierId, j);
    return true;
}

QString Netzbetrieb::kopfLaufendPfad(const QString &bereich) const
{
    const QFileInfo laufend(laufendPfad(0));
    return laufend.dir().filePath(laufend.fileName().chopped(6) + QStringLiteral("kopf-%1.json").arg(bereich));
}

void Netzbetrieb::schreibeKopfLaufend(const QString &bereich, const QByteArray &teil)
{
    if (m_kopfLaufendStand.value(bereich) == teil)
        return;
    const QString pfad = kopfLaufendPfad(bereich);
    // Von vor einem Absturz und noch nicht geprüft: nicht überschreiben.
    if (!m_kopfLaufendStand.contains(bereich) && QFileInfo::exists(pfad)
        && !kopfLaufendInPruefliste(bereich, tr("Programm beendet, bevor der Hauptrechner bestätigt hat")).isEmpty())
        emit kopfteileGesichert({bereich});
    QDir().mkpath(QFileInfo(pfad).path());
    const QJsonObject o{{QStringLiteral("veranstaltung"), m_kennung},
                        {QStringLiteral("veranstaltungName"), veranstaltungName()},
                        {QStringLiteral("bereich"), bereich},
                        {QStringLiteral("grund"), tr("Programm beendet, bevor der Hauptrechner bestätigt hat")},
                        {QStringLiteral("zeit"), QDateTime::currentDateTime().toString(Qt::ISODate)},
                        {QStringLiteral("rechner"), m_e.rechnerName},
                        {QStringLiteral("rechnerKennung"), m_e.rechnerKennung},
                        {QStringLiteral("hauptrechner"), hauptrechnerName()},
                        {QStringLiteral("stand"), QJsonDocument::fromJson(teil).object()}};
    QSaveFile f(pfad);
    if (!f.open(QIODevice::WriteOnly) || !f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) || f.write(kompakt(o)) < 0 || !f.commit()) {
        protokolliere(QStringLiteral("FEHLER %1: Stand nicht auf diesem Rechner gesichert: %2").arg(bereich, f.errorString()));
        return;
    }
    m_kopfLaufendStand.insert(bereich, teil);
}

void Netzbetrieb::loescheKopfLaufend(const QString &bereich)
{
    if (m_kopfLaufendStand.remove(bereich))
        QFile::remove(kopfLaufendPfad(bereich));
}

QString Netzbetrieb::kopfLaufendInPruefliste(const QString &bereich, const QString &grund)
{
    const QString quelle = kopfLaufendPfad(bereich);
    QFile f(quelle);
    const QJsonObject teil = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("stand")).toObject() : QJsonObject();
    f.close();
    if (!teil.isEmpty()) {
        const QString pfad = sichereDatei(bereich, bereich, QJsonObject{{QStringLiteral("bereich"), bereich}}, teil, grund);
        if (!pfad.isEmpty())
            QFile::remove(quelle);
        return pfad;
    }
    // Nicht lesbar: aufheben, die Prüfliste zeigt sie an.
    QDir().mkpath(nichtUebertragenOrdner());
    const QString pfad = QDir(nichtUebertragenOrdner()).filePath(QStringLiteral("%1-%2.json").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz")), bereich));
    return QFile::rename(quelle, pfad) ? pfad : QString();
}

// Nach dem ersten vollständigen Stand: Was dieser Rechner vor einem Absturz an Stammdaten, Flächen und Turnierliste
// geändert hat, steht dort oder kommt in die Prüfliste. Eintragen darf es nur, wer es verglichen hat.
void Netzbetrieb::pruefeKopfLaufende()
{
    QStringList gesichert;
    for (const QString &b : {kSperreVeranstaltung, kSperreFlaechen, kSperreTurniere}) {
        QFile f(kopfLaufendPfad(b));
        if (m_kopfLaufendStand.contains(b) || !f.open(QIODevice::ReadOnly)) // von jetzt oder keine da
            continue;
        const QJsonObject teil = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("stand")).toObject();
        f.close();
        bool gleich = !teil.isEmpty();
        for (const QString &feld : kopfFelder(b))
            gleich = gleich && teil.value(feld) == m_kopf.value(feld);
        const QJsonObject neu = teil.value(QStringLiteral("neu")).toObject();
        for (auto it = neu.constBegin(); it != neu.constEnd(); ++it) // dieselbe Nummer kann dort ein anderes Turnier haben
            gleich = gleich && m_teile.value(it.key().toInt()).value(QStringLiteral("titel")) == it.value().toObject().value(QStringLiteral("titel"));
        if (gleich)
            QFile::remove(f.fileName());
        else if (!kopfLaufendInPruefliste(b, tr("Programm beendet, bevor der Hauptrechner bestätigt hat")).isEmpty())
            gesichert << b;
    }
    if (!gesichert.isEmpty())
        emit kopfteileGesichert(gesichert);
}

// Dieser Rechner wird selbst Hauptrechner: Was er als Arbeitsplatz nicht mehr übertragen hat, nimmt ihm niemand mehr ab.
void Netzbetrieb::laufendeInPruefliste(const QString &grund)
{
    const QFileInfo muster(laufendPfad(0));
    const QString anfang = muster.fileName().chopped(6);
    int anzahl = 0;
    for (const QFileInfo &fi : muster.dir().entryInfoList({anfang + QStringLiteral("*.json")}, QDir::Files)) {
        const QString rest = fi.completeBaseName().mid(anfang.size());
        if (rest.startsWith(QLatin1String("kopf-"))) {
            anzahl += !kopfLaufendInPruefliste(rest.mid(5), grund).isEmpty();
            continue;
        }
        QFile f(fi.filePath());
        const QJsonObject o = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
        f.close();
        const QJsonObject teil = o.value(QStringLiteral("stand")).toObject();
        const int id = rest.toInt();
        if (id <= 0 || teil.isEmpty())
            continue;
        const Veranstaltung *v = m_quelle ? m_quelle() : nullptr;
        if (v && std::any_of(v->turniere.begin(), v->turniere.end(), [&](const Turnier &t) { return t.id == id && pruefsumme(turnierTeil(t)) == pruefsumme(teil); })) {
            QFile::remove(fi.filePath());
            continue;
        }
        const QString b = netz::turnierSperrbereich(id);
        if (!sichereDatei(b, QStringLiteral("turnier%1").arg(id),
                          QJsonObject{{QStringLiteral("turnier"), id}, {QStringLiteral("bereich"), b}, {QStringLiteral("starter"), o.value(QStringLiteral("starter"))}},
                          teil, grund).isEmpty()) {
            QFile::remove(fi.filePath());
            ++anzahl;
        }
    }
    if (anzahl > 0) { // neu dazugekommen: noch einmal sagen
        m_prueflisteGemeldet.remove(m_kennung);
        meldeOffenePruefliste();
    }
}

void Netzbetrieb::meldeOffenePruefliste()
{
    if (m_prueflisteGemeldet.contains(m_kennung))
        return;
    m_prueflisteGemeldet.insert(m_kennung);
    int offen = 0;
    for (const GesicherteEingabe &e : gesicherteEingaben(m_e.datenOrdner))
        offen += e.veranstaltung == m_kennung;
    if (offen > 0)
        emit prueflisteOffen(offen);
}

// Grundlage der Eingaben hier: Damit lässt sich zusammenführen, was am Hauptrechner inzwischen nur eingecheckt wurde.
void Netzbetrieb::nenneBasis(QJsonObject &o, int turnierId) const
{
    // Hinkt der empfangene Stand nach, ist der zuletzt bestätigte die Grundlage.
    const QJsonObject basis = m_bestaetigt.contains(turnierId) ? m_bestaetigt.value(turnierId).teil : m_teile.value(turnierId);
    o.insert(QStringLiteral("basisOhneAnwesenheit"), pruefsumme(ohneAnwesenheit(basis)));
    o.insert(QStringLiteral("basisAnwesenheit"), anwesenheiten(basis));
}

// Nur das Team geändert, am Turnier nichts: Beim Übernehmen aus der Prüfliste bleibt es dann, wie es inzwischen ist.
bool Netzbetrieb::nurTeamGeaendert(int turnierId, const QJsonObject &teil, const QJsonArray &starter) const
{
    return !starter.isEmpty() && teamsAus(starter).size() == starter.size() && kompakt(teil) == kompakt(m_teile.value(turnierId));
}

bool Netzbetrieb::schreibeStand(const QString &pfad, int turnierId, const QJsonObject &teil, const QJsonArray &starter, const QString &bestaetigtBei,
                                quint64 auftrag)
{
    const bool bestaetigt = !bestaetigtBei.isEmpty();
    QDir().mkpath(QFileInfo(pfad).path());
    QJsonObject o{{QStringLiteral("veranstaltung"), m_kennung},
                        {QStringLiteral("veranstaltungName"), veranstaltungName()},
                        {QStringLiteral("turnier"), turnierId},
                        {QStringLiteral("bereich"), netz::turnierSperrbereich(turnierId)},
                        {QStringLiteral("grund"), bestaetigt ? tr("Stand bei der Trennung vom Hauptrechner") : tr("Programm beendet, bevor der Hauptrechner bestätigt hat")},
                        {QStringLiteral("zeit"), QDateTime::currentDateTime().toString(Qt::ISODate)},
                        {QStringLiteral("rechner"), m_e.rechnerName},
                        {QStringLiteral("rechnerKennung"), m_e.rechnerKennung},
                        {QStringLiteral("hauptrechner"), hauptrechnerName()},
                        {QStringLiteral("bekannt"), QJsonArray::fromStringList(QStringList(m_gestellt.value(turnierId)) << pruefsumme(m_teile.value(turnierId)))},
                        {QStringLiteral("starter"), starter},
                        {QStringLiteral("stand"), teil}};
    if (bestaetigt) {
        o.insert(QStringLiteral("bestaetigt"), bestaetigtBei);
        if (auftrag > 0)
            o.insert(QStringLiteral("auftrag"), QString::number(auftrag));
    } else {
        nenneBasis(o, turnierId);
        if (nurTeamGeaendert(turnierId, teil, starter)) // gilt nur gegenüber derselben Bereitstellung, eine andere kann das Turnier älter haben
            o.insert(QStringLiteral("nurTeam"), bereitstellung(m_angewandt.amtszeit, m_angewandt.ordner));
    }
    QSaveFile f(pfad);
    if (!f.open(QIODevice::WriteOnly) || !f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
        || f.write(QJsonDocument(o).toJson(QJsonDocument::Compact)) < 0 || !f.commit()) {
        protokolliere(QStringLiteral("FEHLER Turnier %1: Stand nicht auf diesem Rechner gesichert: %2").arg(turnierId).arg(f.errorString()));
        return false;
    }
    return true;
}

void Netzbetrieb::loescheLaufend(int turnierId)
{
    m_laufendStand.remove(turnierId);
    m_laufend.remove(turnierId); // m_gestellt bleibt: Bei offenem Dialog hinkt m_teile dem Hauptrechner nach
    QFile::remove(laufendPfad(turnierId));
}

// --- Bestätigte Stände geschlossener Turniere --------------------------------
// Was der Hauptrechner bestätigt hat, steht in seiner Datei. Fällt er aus und wird danach eine ältere Fassung
// bereitgestellt, fehlt es dort. Für Turniere, die dieser Rechner gerade hält, sorgen verliereTurnier() und
// nimmLaufendAuf(); für die schon geschlossenen bleibt der letzte Stand einige Tage hier liegen und wird mit dem
// Netzstand jeder neuen Bereitstellung verglichen.

QString Netzbetrieb::bestaetigtPfad(int turnierId) const
{
    const QFileInfo laufend(laufendPfad(turnierId));
    return QDir(m_e.datenOrdner).filePath(QStringLiteral("bestaetigt/") + laufend.fileName());
}

void Netzbetrieb::hebeBestaetigtAuf(int turnierId)
{
    const Bestaetigt b = m_bestaetigt.take(turnierId);
    if (b.teil.isEmpty() || b.bei.isEmpty())
        return;
    // Mit allen Gemeldeten: Einer älteren Fassung können auch Starter fehlen.
    QJsonArray starter;
    QSet<int> gemeldet;
    for (const QJsonValue &w : b.teil.value(QStringLiteral("meldungen")).toArray())
        gemeldet.insert(w.toObject().value(QStringLiteral("starter")).toInt());
    if (const Veranstaltung *v = m_arbeit ? m_arbeit() : nullptr) {
        Veranstaltung nurStarter;
        for (const Starter &s : v->starter)
            if (gemeldet.contains(s.id))
                nurStarter.starter.push_back(s);
        starter = nachJson(nurStarter).value(QStringLiteral("starter")).toArray();
    }
    schreibeStand(bestaetigtPfad(turnierId), turnierId, b.teil, starter, b.bei, b.auftrag);
}

bool Netzbetrieb::hauptrechnerHatte(int turnierId, const QJsonObject &teil, quint64 auftrag) const
{
    if (!m_knoten || !m_knoten->protokoll() || amtszeitJetzt() == 0)
        return false;
    // Aus dem empfangenen Protokoll: Eine Sperrantwort kommt, bevor der neue Kopf angewandt ist.
    QJsonObject n;
    if (m_modus == Modus::Arbeitsplatz)
        n = objektAus(m_knoten->protokoll()->abzug().basisNutzlast).value(QLatin1String(kNetzstand)).toObject();
    if (n.isEmpty())
        n = m_kopf.value(QLatin1String(kNetzstand)).toObject();
    if (n.value(QStringLiteral("amtszeit")).toString().toULongLong() != amtszeitJetzt())
        return false;
    const QJsonObject r = n.value(QStringLiteral("staende")).toObject().value(QString::number(turnierId)).toObject();
    const QString summe = kurzsumme(teil);
    // Nur der jüngste Stand zählt: Derselbe Inhalt kann auch früher schon einmal gegolten haben. Dann nennt der Netzstand
    // einen früheren Auftrag dieses Rechners.
    const QStringList hier = r.value(m_e.rechnerKennung).toString().split(u'/');
    return r.value(QString()).toString() == summe
           || (hier.first() == summe && (auftrag == 0 || hier.size() < 2 || hier.at(1).toULongLong() >= auftrag));
}

// Nach dem ersten Stand einer Bereitstellung.
void Netzbetrieb::pruefeBestaetigte()
{
    const QString jetzt = bereitstellungJetzt();
    if (jetzt.isEmpty() || jetzt == m_bestaetigtGeprueft || !m_kopf.contains(QLatin1String(kNetzstand))
        || jetzt != bereitstellung(m_angewandt.amtszeit, m_angewandt.ordner))
        return;
    m_bestaetigtGeprueft = jetzt;
    pruefeBestaetigtes(jetzt);
}

void Netzbetrieb::pruefeBestaetigtes(const QString &jetzt)
{
    const QFileInfo muster(bestaetigtPfad(0));
    const QString anfang = muster.fileName().chopped(6);
    QList<int> fehlt;
    for (const QFileInfo &fi : muster.dir().entryInfoList({QStringLiteral("*.json")}, QDir::Files)) {
        if (fi.lastModified().daysTo(QDateTime::currentDateTime()) > 7) { // auch die anderer Veranstaltungen
            QFile::remove(fi.filePath());
            continue;
        }
        bool ok = false;
        const int id = fi.completeBaseName().mid(anfang.size()).toInt(&ok);
        // Nur angefragt (Fenster während des Ausfalls geöffnet) schützt nicht: Mit der Sperre käme der alte Stand ins Fenster.
        if (!fi.fileName().startsWith(anfang) || !ok || m_halte.value(id, Halt::Angefragt) == Halt::Gehalten || m_laufend.contains(id))
            continue;
        QFile f(fi.filePath());
        const QJsonObject o = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
        f.close();
        const QJsonObject teil = o.value(QStringLiteral("stand")).toObject();
        if (teil.isEmpty() || o.value(QStringLiteral("bestaetigt")).toString() == jetzt || hauptrechnerHatte(id, teil, o.value(QStringLiteral("auftrag")).toString().toULongLong()))
            continue;
        const QString b = netz::turnierSperrbereich(id);
        const QString pfad = sichereDatei(b, QStringLiteral("turnier%1").arg(id),
                                          QJsonObject{{QStringLiteral("turnier"), id}, {QStringLiteral("bereich"), b}, {QStringLiteral("starter"), o.value(QStringLiteral("starter"))}},
                                          teil, tr("War bestätigt, fehlt aber am Hauptrechner: Dort ist eine ältere Fassung geöffnet"));
        if (pfad.isEmpty())
            continue; // bleibt liegen
        QFile::remove(fi.filePath());
        fehlt.append(id);
    }
    if (!fehlt.isEmpty())
        emit bestaetigtesFehlt(fehlt);
    pruefeBestaetigteCheckins();
    pruefeBestaetigteTeams();
    pruefeBestaetigteZahlungen();
    pruefeBestaetigteTurnierliste();
}

// Wie weit ein Turnier ist: Runden, erfasste Zettel, Stichrunden, abgeschlossen.
static std::array<qsizetype, 4> fortschritt(const QJsonObject &teil)
{
    const QJsonArray runden = teil.value(QStringLiteral("runden")).toArray();
    qsizetype zettel = 0;
    for (const QJsonValue &r : runden)
        zettel += r.toObject().value(QStringLiteral("erfassteZettel")).toArray().size();
    return {runden.size(), zettel, teil.value(QStringLiteral("stichrunden")).toArray().size(),
            teil.value(QStringLiteral("ablauf")).toObject().value(QStringLiteral("zustand")).toString() == QLatin1String("abgeschlossen")};
}

static QString vergleichssumme(const QJsonObject &teil) { return kurzsumme(ohneAnwesenheit(teil)); }

// Fehlt am Hauptrechner nur, was der Check-in einträgt (Anwesenheit, Nachmeldungen)?
static bool nurCheckinFehlt(QJsonObject hier, const QJsonObject &dort)
{
    QSet<int> gemeldet;
    for (const QJsonValue &m : dort.value(QStringLiteral("meldungen")).toArray())
        gemeldet.insert(m.toObject().value(QStringLiteral("starter")).toInt());
    QJsonArray l;
    for (const QJsonValue &m : hier.value(QStringLiteral("meldungen")).toArray())
        if (gemeldet.contains(m.toObject().value(QStringLiteral("starter")).toInt()))
            l.append(m);
    hier.insert(QStringLiteral("meldungen"), l);
    return vergleichssumme(hier) == vergleichssumme(dort);
}

// Was am Hauptrechner oder an einem anderen Platz geführt wurde, merkt sich `bestaetigt/` nicht. Nach dem Wechsel auf eine alte
// Kopie wüsste sonst niemand, dass dieser Arbeitsplatz schon weiter war. Was der Check-in einträgt, zählt nicht mit, das
// meldet pruefeBestaetigteCheckins(). Verglichen wird mit m_kopf und m_teile.
QList<Netzbetrieb::Aelter> Netzbetrieb::vergleicheVerlauf()
{
    QList<Aelter> aelter;
    const auto starterMit = [this](const QSet<int> &ids) {
        QJsonArray l;
        for (const QJsonValue &w : std::as_const(m_verlaufStarter))
            if (ids.contains(w.toObject().value(QStringLiteral("id")).toInt()))
                l.append(w);
        return l;
    };
    QList<int> bekannt = m_verlauf.keys();
    std::sort(bekannt.begin(), bekannt.end());
    for (int id : std::as_const(bekannt)) {
        Empfangen &e = m_verlauf[id];
        const QJsonObject heute = m_teile.value(id);
        if (heute == e.teil)
            continue;
        const QString summe = heute.isEmpty() ? QString() : vergleichssumme(heute), zuletzt = vergleichssumme(e.teil);
        if (summe == zuletzt || nurCheckinFehlt(e.teil, heute))
            continue;
        const qsizetype stelle = e.verlauf.indexOf(summe);
        const auto bisher = fortschritt(e.teil), jetztDort = fortschritt(heute);
        const bool zurueck = heute.isEmpty() ? bisher[0] > 0 : bisher > jetztDort || (stelle >= 0 && bisher == jetztDort);
        // Was hier geführt wird, sichert verliereTurnier() oder nimmLaufendAuf().
        if (zurueck && m_halte.value(id, Halt::Angefragt) != Halt::Gehalten && !m_laufend.contains(id)) {
            QSet<int> gemeldet;
            for (const QJsonValue &w : e.teil.value(QStringLiteral("meldungen")).toArray())
                gemeldet.insert(w.toObject().value(QStringLiteral("starter")).toInt());
            aelter.append({id, e.teil, starterMit(gemeldet), e.verlauf + QStringList{zuletzt}});
        }
        // Geht es danach zum neueren Stand zurück, ist nichts zu melden.
        if (zurueck) {
            e.verlauf = stelle >= 0 ? e.verlauf.first(stelle) : QStringList();
            e.teil = heute;
        }
    }
    // Zahlungen werden nie gelöscht, nur zurückgenommen. pruefeBestaetigteZahlungen() entscheidet, was davon fehlt.
    const QJsonArray zahlungen = m_kopf.value(QStringLiteral("zahlungen")).toArray();
    if (zahlungen != m_verlaufZahlungen) {
        QSet<QString> da;
        for (const QJsonValue &w : zahlungen)
            da.insert(w.toObject().value(QStringLiteral("kennung")).toString());
        for (const QJsonValue &w : std::as_const(m_verlaufZahlungen))
            if (const QJsonObject z = w.toObject(); !da.contains(z.value(QStringLiteral("kennung")).toString()))
                m_zahlungenVermisst.append({{QStringLiteral("zahlung"), z}, {QStringLiteral("starter"), starterMit({z.value(QStringLiteral("starter")).toInt()})}});
    }
    return aelter;
}

// Bei bestehender Bereitstellung ist jede Änderung gewollt, auch eine zurückgenommene Runde.
QList<Netzbetrieb::Aelter> Netzbetrieb::merkeEmpfangene(const netz::Position &pos, const QList<int> &geaendert, bool voll)
{
    const QString jetzt = bereitstellung(pos.amtszeit, pos.ordner);
    if (m_verlaufVeranstaltung != m_kennung) {
        vergissVerlauf();
        m_verlaufVeranstaltung = m_kennung;
    }
    QList<Aelter> aelter;
    if (voll && !m_verlaufBereitstellung.isEmpty() && m_verlaufBereitstellung != jetzt)
        aelter = vergleicheVerlauf();
    m_verlaufBereitstellung = jetzt;
    m_verlaufStarter = m_kopf.value(QStringLiteral("starter")).toArray();
    m_verlaufZahlungen = m_kopf.value(QStringLiteral("zahlungen")).toArray();
    m_verlauf.removeIf([this](const QHash<int, Empfangen>::iterator &x) { return !m_teile.contains(x.key()); });
    const QList<int> ids = voll ? m_teile.keys() : geaendert;
    for (int id : ids) {
        const QJsonObject teil = m_teile.value(id);
        Empfangen &e = m_verlauf[id];
        if (teil.isEmpty() || teil == e.teil)
            continue;
        // Erst beim Ersetzen gerechnet: Der erste Stand einer großen Veranstaltung kommt so ohne Verzögerung an.
        if (!e.teil.isEmpty())
            e.verlauf.append(vergleichssumme(e.teil));
        e.teil = teil;
        if (e.verlauf.size() > 500) // davor hilft der Vergleich, wie weit das Turnier ist
            e.verlauf.removeFirst();
    }
    return aelter;
}

void Netzbetrieb::vergissVerlauf()
{
    m_verlauf.clear();
    m_verlaufStarter = {};
    m_verlaufZahlungen = {};
    m_verlaufVeranstaltung.clear();
    m_verlaufBereitstellung.clear();
    m_zahlungenVermisst.clear();
}

// Stammdaten und Flächen: Anders als bei einem Turnier sagt der Inhalt nicht, welcher Stand weiter ist. Älter ist, was dieser
// Rechner schon einmal hatte und was danach ersetzt wurde. Steht auch auf der Platte und übersteht so einen Neustart.
QString Netzbetrieb::kopfverlaufPfad() const
{
    const QFileInfo muster(bestaetigtPfad(0));
    return muster.dir().filePath(muster.fileName().chopped(6) + QStringLiteral("kopf.json"));
}

void Netzbetrieb::ladeKopfverlauf()
{
    if (m_kopfverlaufVeranstaltung == m_kennung)
        return;
    m_kopfverlaufVeranstaltung = m_kennung;
    m_kopfverlauf.clear();
    m_kopfverlaufBei.clear();
    QFile f(kopfverlaufPfad());
    if (QFileInfo(f).lastModified().daysTo(QDateTime::currentDateTime()) > 7 || !f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object(), bereiche = o.value(QStringLiteral("bereiche")).toObject();
    m_kopfverlaufBei = o.value(QStringLiteral("bereitstellung")).toString();
    for (auto it = bereiche.begin(); it != bereiche.end(); ++it) {
        Empfangen e{it.value().toObject().value(QStringLiteral("stand")).toObject(), {}};
        for (const QJsonValue &w : it.value().toObject().value(QStringLiteral("verlauf")).toArray())
            e.verlauf << w.toString();
        m_kopfverlauf.insert(it.key(), e);
    }
}

void Netzbetrieb::schreibeKopfverlauf()
{
    QJsonObject bereiche;
    for (auto it = m_kopfverlauf.cbegin(); it != m_kopfverlauf.cend(); ++it)
        if (!it->verlauf.isEmpty())
            bereiche.insert(it.key(), QJsonObject{{QStringLiteral("stand"), it->teil}, {QStringLiteral("verlauf"), QJsonArray::fromStringList(it->verlauf)}});
    if (bereiche.isEmpty()) { // noch nie geändert: nichts zu vergleichen
        QFile::remove(kopfverlaufPfad());
        return;
    }
    QDir().mkpath(QFileInfo(kopfverlaufPfad()).path());
    QSaveFile f(kopfverlaufPfad());
    if (!f.open(QIODevice::WriteOnly) || !f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
        || f.write(kompakt(QJsonObject{{QStringLiteral("bereitstellung"), m_kopfverlaufBei}, {QStringLiteral("bereiche"), bereiche}})) < 0 || !f.commit())
        protokolliere(QStringLiteral("FEHLER Verlauf der Stammdaten nicht auf diesem Rechner gemerkt: %1").arg(f.errorString()));
}

void Netzbetrieb::merkeKopfteil(const QString &bereich, const QJsonObject &teil)
{
    Empfangen &e = m_kopfverlauf[bereich];
    e.verlauf.append(kurzsumme(e.teil));
    e.teil = teil;
    if (e.verlauf.size() > 500)
        e.verlauf.removeFirst();
}

// Nach jedem empfangenen Kopf; verglichen wird nur mit dem ersten einer neuen Bereitstellung. Danach ist jede Änderung gewollt.
void Netzbetrieb::pruefeKopfverlauf(const QString &jetzt)
{
    ladeKopfverlauf();
    const bool gewechselt = !m_kopfverlaufBei.isEmpty() && m_kopfverlaufBei != jetzt;
    bool neu = m_kopfverlaufBei != jetzt;
    QStringList gesichert;
    for (const QString &b : {kSperreVeranstaltung, kSperreFlaechen}) {
        const QJsonObject heute = QJsonDocument::fromJson(kopfAusschnitt(m_kopf, b)).object();
        const auto e = m_kopfverlauf.find(b);
        if (e == m_kopfverlauf.end()) {
            m_kopfverlauf.insert(b, {heute, {}});
            continue;
        }
        if (heute == e->teil)
            continue;
        neu = true;
        const qsizetype stelle = gewechselt ? e->verlauf.indexOf(kurzsumme(heute)) : -1;
        if (stelle < 0) {
            merkeKopfteil(b, heute);
            continue;
        }
        // Was hier noch unterwegs ist, setzt auf dem neueren Stand auf: Es geht gleich hinaus oder kommt selbst in die Prüfliste.
        if (!m_kopfSchmutzig.contains(b) && !m_kopfUnterwegs.contains(b)) {
            const auto offen = gesicherteEingaben(m_e.datenOrdner);
            const bool schonDa = std::any_of(offen.begin(), offen.end(), [&](const GesicherteEingabe &x) {
                return x.veranstaltung == m_kennung && x.bereich == b && x.stand == e->teil;
            });
            if (!schonDa) {
                if (sichereDatei(b, b, QJsonObject{{QStringLiteral("bereich"), b}}, e->teil,
                                 tr("Hier zuletzt empfangen; am Hauptrechner ist jetzt ein älterer Stand geöffnet")).isEmpty())
                    continue; // Verlauf bleibt, die nächste Bereitstellung versucht es wieder
                gesichert << b;
            }
        }
        e->verlauf = e->verlauf.first(stelle);
        e->teil = heute;
    }
    m_kopfverlaufBei = jetzt;
    if (neu)
        schreibeKopfverlauf();
    if (gesichert.isEmpty())
        return;
    protokolliere(QStringLiteral("Der neue Hauptrechner hat einen älteren Stand (%1), der hier empfangene liegt in der Prüfliste").arg(gesichert.join(QStringLiteral(", "))));
    emit aeltereKopfteileEmpfangen(gesichert);
}

// Ein Arbeitsplatz wird selbst Hauptrechner (Ersatzrechner): Seine geöffnete Datei kann älter sein als das, was er bis eben
// empfangen hatte. Einmal wie beim Wechsel zu einem fremden Hauptrechner prüfen, mit dem eigenen Stand als dem neuen.
void Netzbetrieb::pruefeEigenenStand()
{
    const Veranstaltung *v = m_quelle ? m_quelle() : nullptr;
    if (!v || m_verlaufVeranstaltung != m_kennung || m_verlaufBereitstellung.isEmpty())
        return;
    QJsonObject kopf;
    QMap<int, QJsonObject> teile;
    zerlegen(nachJson(*v), kopf, teile);
    kopf.insert(QLatin1String(kNetzstand), m_netzHuelle);
    const QScopedValueRollback kopfZurueck(m_kopf, kopf);
    const QScopedValueRollback teileZurueck(m_teile, teile);
    const QScopedValueRollback empfangenZurueck(m_empfangen, std::optional<Veranstaltung>(*v));
    sichereAeltere(vergleicheVerlauf());
    pruefeKopfverlauf(bereitstellung(amtszeitJetzt(), m_e.rechnerKennung));
    pruefeBestaetigtes(bereitstellung(amtszeitJetzt(), m_e.rechnerKennung));
    vergissVerlauf(); // wer hier später absichtlich eine Sicherung öffnet, wird nicht noch einmal gefragt
    m_kopfverlauf.clear();
    schreibeKopfverlauf();
    m_kopfverlaufVeranstaltung.clear();
}

void Netzbetrieb::sichereAeltere(const QList<Aelter> &l)
{
    const auto lies = [](const QString &pfad) {
        QFile f(pfad);
        return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    };
    // Ein fehlendes Turnier lässt sich nur über die Turnierliste wieder anlegen, und nur, wenn es seine Starter dort gibt.
    const auto starterDa = [this](const QJsonArray &starter) {
        QHash<int, QJsonObject> da;
        for (const QJsonValue &w : m_kopf.value(QStringLiteral("starter")).toArray())
            da.insert(w.toObject().value(QStringLiteral("id")).toInt(), w.toObject());
        return std::all_of(starter.begin(), starter.end(), [&](const QJsonValue &w) {
            const QJsonObject s = w.toObject(), hier = da.value(s.value(QStringLiteral("id")).toInt());
            return !hier.isEmpty() && hier.value(QStringLiteral("partner")) == s.value(QStringLiteral("partner"))
                   && hier.value(QStringLiteral("partnerin")) == s.value(QStringLiteral("partnerin"));
        });
    };
    const QString grund = tr("Hier zuletzt empfangen; am Hauptrechner ist jetzt ein älterer Stand geöffnet");
    const auto schonDa = l.isEmpty() ? decltype(gesicherteEingaben(QString())){} : gesicherteEingaben(m_e.datenOrdner);
    QStringList titel, fehlende;
    QJsonArray reihe = m_kopf.value(QStringLiteral("turnierIds")).toArray();
    QJsonObject neu;
    for (const Aelter &a : l) {
        // Hat dieser Rechner den letzten Stand selbst eingegeben, meldet ihn pruefeBestaetigte().
        const QJsonObject eigener = lies(bestaetigtPfad(a.turnier)).value(QStringLiteral("stand")).toObject();
        const QString eigeneSumme = eigener.isEmpty() ? QString() : vergleichssumme(eigener);
        if (!eigener.isEmpty() && eigeneSumme == a.frueher.last() && m_kopf.contains(QLatin1String(kNetzstand)))
            continue;
        if (std::any_of(schonDa.begin(), schonDa.end(), [&](const GesicherteEingabe &e) {
                return e.veranstaltung == m_kennung && e.bereich == netz::turnierSperrbereich(a.turnier) && vergleichssumme(e.stand) == a.frueher.last();
            }))
            continue; // z. B. gerade von nimmLaufendAuf() hineingelegt und gemeldet
        const QString name = a.teil.value(QStringLiteral("titel")).toString();
        if (!m_teile.contains(a.turnier) && starterDa(a.starter)) { // alle zusammen in eine Datei
            reihe.append(a.turnier);
            neu.insert(QString::number(a.turnier), a.teil);
            fehlende << name;
            continue;
        }
        const QString b = netz::turnierSperrbereich(a.turnier);
        if (sichereDatei(b, QStringLiteral("turnier%1").arg(a.turnier),
                         QJsonObject{{QStringLiteral("turnier"), a.turnier}, {QStringLiteral("bereich"), b}, {QStringLiteral("starter"), a.starter}}, a.teil, grund)
                .isEmpty())
            continue;
        if (a.frueher.contains(eigeneSumme)) // überholt, der gesicherte ist neuer
            QFile::remove(bestaetigtPfad(a.turnier));
        titel << name;
    }
    if (!neu.isEmpty()
        && !sichereDatei(kSperreTurniere, kSperreTurniere, QJsonObject{{QStringLiteral("bereich"), kSperreTurniere}},
                         QJsonObject{{QStringLiteral("turnierIds"), reihe}, {QStringLiteral("neu"), neu}}, grund)
                .isEmpty())
        titel << fehlende;
    if (titel.isEmpty())
        return;
    protokolliere(QStringLiteral("Der neue Hauptrechner hat %1 Turniere in einem älteren Stand, der hier empfangene liegt in der Prüfliste").arg(titel.size()));
    emit aeltererStandEmpfangen(titel);
}

// Bestätigte Zahlungen und am Arbeitsplatz angelegte Turniere, eine Zeile je Eintrag wie bei den Check-ins.
// Alte Dateien räumt pruefeBestaetigteCheckins ab.
QString Netzbetrieb::merklistePfad(const QString &art) const
{
    const QFileInfo muster(bestaetigtPfad(0));
    return muster.dir().filePath(muster.fileName().chopped(6) + art + QStringLiteral(".jsonl"));
}

void Netzbetrieb::merke(const QString &art, const QJsonObject &eintrag)
{
    QJsonObject o = eintrag;
    o.insert(QStringLiteral("bereitstellung"), bereitstellungJetzt());
    o.insert(QStringLiteral("zeit"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    const QString pfad = merklistePfad(art);
    QDir().mkpath(QFileInfo(pfad).path());
    QFile f(pfad);
    const bool neu = !f.exists();
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append) || (neu && !f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner))
        || f.write(kompakt(o) + '\n') < 0 || !f.flush())
        protokolliere(QStringLiteral("FEHLER Bestätigtes (%1) nicht auf diesem Rechner gemerkt: %2").arg(art, f.errorString()));
}

QList<QJsonObject> Netzbetrieb::gemerkte(const QString &art) const
{
    QList<QJsonObject> l;
    QFile f(merklistePfad(art));
    if (!f.open(QIODevice::ReadOnly))
        return l;
    const QDateTime grenze = QDateTime::currentDateTimeUtc().addDays(-7);
    while (!f.atEnd()) {
        const QJsonObject o = QJsonDocument::fromJson(f.readLine()).object();
        if (!o.isEmpty() && QDateTime::fromString(o.value(QStringLiteral("zeit")).toString(), Qt::ISODate) >= grenze)
            l << o;
    }
    return l;
}

bool Netzbetrieb::schreibeMerkliste(const QString &art, const QList<QJsonObject> &eintraege)
{
    QSaveFile f(merklistePfad(art));
    QByteArray zeilen;
    for (const QJsonObject &o : eintraege)
        zeilen += kompakt(o) + '\n';
    const bool ok = f.open(QIODevice::WriteOnly) && f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) && f.write(zeilen) >= 0 && f.commit();
    if (!ok)
        protokolliere(QStringLiteral("FEHLER Liste des Bestätigten (%1) nicht geschrieben: %2").arg(art, f.errorString()));
    return ok;
}

QJsonArray Netzbetrieb::starterFuerMerkliste(int starterId) const
{
    const Starter *s = m_empfangen && starterId > 0 ? findeStarter(*m_empfangen, starterId) : nullptr;
    if (!s)
        return {};
    Veranstaltung nur;
    nur.starter.push_back(*s);
    return nachJson(nur).value(QStringLiteral("starter")).toArray();
}

// Vom jetzigen Hauptrechner bestätigt: Fehlt der Eintrag im gerade angewandten Stand, ist er nur noch nicht darin.
bool Netzbetrieb::hierBestaetigt(const QJsonObject &gemerkt) const
{
    const QString b = gemerkt.value(QStringLiteral("bereitstellung")).toString();
    return !b.isEmpty() && b == bereitstellungJetzt();
}

// Die Datei des Hauptrechners nennt je Rechner den letzten übernommenen Auftrag (Netzstand::checkins, ::teams): Bis dahin ist
// alles darin angekommen, was danach geändert wurde, ist Absicht. „gesehen“: Bereitstellung, deren Stand den Eintrag schon
// einmal enthielt. Stammt die Datei von dort oder später, ist er darin.
bool Netzbetrieb::schonEnthalten(const QJsonObject &gemerkt, const char *liste) const
{
    using Nummer = std::pair<quint64, quint64>; // Amtszeit, Auftrag: Nach einem Neustart zählen die Aufträge wieder von vorn
    const QJsonObject n = m_kopf.value(QLatin1String(kNetzstand)).toObject();
    const auto zahl = [](const QJsonObject &o, const char *feld) { return o.value(QLatin1String(feld)).toString().toULongLong(); };
    const QStringList l = n.value(QLatin1String(liste)).toObject().value(m_e.rechnerKennung).toString().split(u'/');
    const Nummer hatte = l.size() == 2 ? Nummer(l[0].toULongLong(), l[1].toULongLong()) : Nummer(0, 0);
    const Nummer nr(zahl(gemerkt, "amtszeit"), zahl(gemerkt, "auftrag"));
    const quint64 gesehen = zahl(gemerkt, "gesehen");
    return (nr.first > 0 && nr <= hatte) || (gesehen > 0 && (gesehen == amtszeitJetzt() || gesehen <= zahl(n, kNetzVorher)));
}

// Zahlungen werden nie gelöscht, nur zurückgenommen (eigene Buchung): Fehlt eine Kennung, fehlt die Buchung. Eigene stehen in
// der Merkliste, die übrigen hatte dieser Rechner empfangen (vergleicheVerlauf).
// Bestätigte Aufstellungen stehen am Starter, nicht im Turnier: `bestaetigt/` sieht sie nicht (G-V5).
void Netzbetrieb::pruefeBestaetigteTeams()
{
    if (!m_empfangen)
        return;
    QList<QJsonObject> bleiben;
    // Je Team alles, was der Netzstand dort nicht nennt, zusammen: Einzeln sähe eine überholte Änderung aus, als fehlte sie.
    struct Offen {
        Teamstand t;
        int turnier = 0; // der letzten Änderung
        QList<QJsonObject> herkunft;
    };
    QMap<int, Offen> offen;
    for (const QJsonObject &o : gemerkte(kMerkeTeams)) {
        const QList<Teameingabe> l = teamsAus(QJsonArray{o.value(QStringLiteral("starter"))});
        if (l.isEmpty())
            continue;
        const int turnier = o.value(QStringLiteral("turnier")).toInt();
        if (hierBestaetigt(o) || schonEnthalten(o, kNetzTeams)) {
            bleiben << o;
            continue;
        }
        Offen &x = offen[l.first().team.id];
        merkeAenderung(x.t.aenderung, l.first().aenderung);
        x.t.team = l.first().team;
        x.t.stand = 1;
        x.turnier = turnier;
        x.herkunft << o;
    }
    QMap<int, QMap<int, Teamstand>> fehlend; // je Turnier und Starter
    QMap<int, QList<QJsonObject>> herkunft;
    for (auto x = offen.begin(); x != offen.end(); ++x) {
        const bool da = teamaenderungWirkt(*m_empfangen, x->t.team, x->t.aenderung);
        for (QJsonObject &o : x->herkunft)
            if (da) {
                o.insert(QStringLiteral("gesehen"), QString::number(amtszeitJetzt()));
                bleiben << o;
            }
        if (!da) {
            fehlend[x->turnier].insert(x.key(), x->t);
            herkunft[x->turnier] << x->herkunft;
        }
    }
    if (fehlend.isEmpty()) {
        if (!offen.isEmpty())
            schreibeMerkliste(kMerkeTeams, bleiben);
        return;
    }
    Veranstaltung ohne = *m_empfangen;
    ohne.turniere.clear();
    const QJsonObject dort = nachJson(ohne);
    QList<int> gemeldet;
    for (auto it = fehlend.cbegin(); it != fehlend.cend(); ++it) {
        const int id = it.key();
        const QString b = netz::turnierSperrbereich(id);
        const auto vorher = m_teams.value(id);
        m_teams[id] = it.value(); // starterImAuftrag() nimmt die offenen Änderungen von dort
        const QJsonArray starter = starterImAuftrag(id, dort, m_teile.value(id));
        if (vorher.isEmpty())
            m_teams.remove(id);
        else
            m_teams[id] = vorher;
        const QString pfad = starter.isEmpty() ? QString()
                                               : sichereDatei(b, QStringLiteral("turnier%1").arg(id),
                                                              QJsonObject{{QStringLiteral("turnier"), id}, {QStringLiteral("bereich"), b},
                                                                          {QStringLiteral("starter"), starter}, {QStringLiteral("nurTeam"), true}},
                                                              m_teile.value(id), tr("War bestätigt, fehlt aber am Hauptrechner: Dort ist eine ältere Fassung geöffnet"));
        if (pfad.isEmpty())
            bleiben << herkunft.value(id); // das nächste Verbinden versucht es wieder
        else
            gemeldet << id;
    }
    schreibeMerkliste(kMerkeTeams, bleiben);
    if (!gemeldet.isEmpty())
        emit bestaetigtesFehlt(gemeldet);
}

void Netzbetrieb::pruefeBestaetigteZahlungen()
{
    if (!m_empfangen)
        return;
    struct Gemerkt {
        QJsonObject o;
        Zahlung z;
        bool eigene;
    };
    QList<Gemerkt> fehlend;
    QList<QJsonObject> bleiben;
    QSet<QString> kennungen, inPruefliste, zurueckgenommen;
    const auto pruefe = [&](const QJsonObject &o, bool eigene) {
        Zahlung z;
        if (!zahlungAusJson(o.value(QStringLiteral("zahlung")).toObject(), z) || kennungen.contains(QString::fromStdString(z.kennung)))
            return;
        kennungen.insert(QString::fromStdString(z.kennung));
        if (!findeZahlung(*m_empfangen, z.kennung) && !(eigene && hierBestaetigt(o)))
            fehlend.append({o, z, eigene});
        else if (eigene)
            bleiben << o;
    };
    for (const QJsonObject &o : gemerkte(kPruefStartgeld))
        pruefe(o, true);
    for (const QJsonObject &o : std::as_const(m_zahlungenVermisst))
        pruefe(o, false);
    if (!m_zahlungenVermisst.isEmpty())
        for (const GesicherteEingabe &e : gesicherteEingaben(m_e.datenOrdner))
            if (e.veranstaltung == m_kennung && e.bereich == kPruefStartgeld)
                for (const QJsonValue &w : e.stand.value(QStringLiteral("zahlungen")).toArray())
                    inPruefliste.insert(w.toObject().value(QStringLiteral("kennung")).toString());
    std::vector<Zahlung> ohne;
    for (const Gemerkt &g : std::as_const(fehlend))
        ohne.push_back(g.z);
    for (const std::string &k : nichtNachzutragen(ohne, *m_empfangen))
        zurueckgenommen << QString::fromStdString(k);
    QJsonArray zahlungen, starter;
    QSet<int> genannt;
    int eigene = 0;
    for (const Gemerkt &g : std::as_const(fehlend)) {
        const QString kennung = QString::fromStdString(g.z.kennung);
        if (zurueckgenommen.contains(kennung)) { // hebt sich auf oder ginge allein nicht zu buchen
            if (g.eigene)
                bleiben << g.o;
            continue;
        }
        if (inPruefliste.contains(kennung))
            continue;
        eigene += g.eigene;
        zahlungen.append(zahlungNachJson(g.z));
        const QJsonArray s = g.o.value(QStringLiteral("starter")).toArray();
        if (!s.isEmpty() && !genannt.contains(g.z.starterId)) {
            genannt.insert(g.z.starterId);
            starter.append(s.first());
        }
    }
    if (zahlungen.isEmpty()) {
        m_zahlungenVermisst.clear();
        return;
    }
    if (sichereDatei(kPruefStartgeld, kPruefStartgeld, QJsonObject{{QStringLiteral("bereich"), kPruefStartgeld}, {QStringLiteral("starter"), starter}},
                     QJsonObject{{QStringLiteral("zahlungen"), zahlungen}}, tr("War bestätigt, fehlt aber am Hauptrechner: Dort ist eine ältere Fassung geöffnet"))
            .isEmpty())
        return; // Listen bleiben, das nächste Verbinden versucht es wieder
    m_zahlungenVermisst.clear();
    schreibeMerkliste(kPruefStartgeld, bleiben);
    const int empfangene = static_cast<int>(zahlungen.size()) - eigene;
    protokolliere(QStringLiteral("%1 bestätigte Zahlungen fehlen am Hauptrechner, liegen in der Prüfliste (%2 hier gebucht)").arg(zahlungen.size()).arg(eigene));
    if (eigene > 0)
        emit zahlungenFehlen(eigene);
    if (empfangene > 0)
        emit empfangeneZahlungenFehlen(empfangene);
}

// Der Netzstand der Datei nennt je Turnier, von welchen Rechnern es kam, auch wenn es dort später gelöscht wurde. Fehlt dieser
// Rechner, ist die Fassung älter als das Anlegen. Hauptrechner mit älterem Programm vermerken das nicht: Dann zählt, ob es da ist.
void Netzbetrieb::pruefeBestaetigteTurnierliste()
{
    if (!m_empfangen)
        return;
    const QJsonObject staende = m_kopf.value(QLatin1String(kNetzstand)).toObject().value(QStringLiteral("staende")).toObject();
    QList<QJsonObject> bleiben;
    QJsonObject neu;
    QJsonArray ids;
    QStringList titel;
    for (const QJsonObject &o : gemerkte(kSperreTurniere)) {
        const QJsonObject t = o.value(QStringLiteral("turnier")).toObject();
        const QString id = QString::number(t.value(QStringLiteral("id")).toInt());
        const auto da = std::find_if(m_empfangen->turniere.begin(), m_empfangen->turniere.end(), [&](const Turnier &x) { return QString::number(x.id) == id; });
        if (staende.value(id).toObject().contains(m_e.rechnerKennung) || hierBestaetigt(o)
            || (da != m_empfangen->turniere.end() && QString::fromStdString(da->titel) == t.value(QStringLiteral("titel")).toString())) {
            bleiben << o;
            continue;
        }
        if (!neu.contains(id)) {
            ids.append(id.toInt());
            titel << t.value(QStringLiteral("titel")).toString();
        }
        neu.insert(id, t);
    }
    if (neu.isEmpty())
        return;
    // Wie ein gesicherter Ausschnitt der Turnierliste: hinter die heutigen Turniere, gelöscht wird nichts.
    QJsonArray reihe;
    for (const Turnier &t : m_empfangen->turniere)
        if (!neu.contains(QString::number(t.id)))
            reihe.append(t.id);
    for (const QJsonValue &w : ids)
        reihe.append(w);
    if (sichereDatei(kSperreTurniere, kSperreTurniere, QJsonObject{{QStringLiteral("bereich"), kSperreTurniere}},
                     QJsonObject{{QStringLiteral("turnierIds"), reihe}, {QStringLiteral("neu"), neu}},
                     tr("War bestätigt, fehlt aber am Hauptrechner: Dort ist eine ältere Fassung geöffnet"))
            .isEmpty())
        return;
    schreibeMerkliste(kSperreTurniere, bleiben);
    protokolliere(QStringLiteral("%1 hier angelegte Turniere fehlen am Hauptrechner, liegen in der Prüfliste").arg(titel.size()));
    emit angelegteTurniereFehlen(titel);
}

// Bestätigte Check-ins dieses Rechners, eine Zeile je Buchung. Anhängen genügt: So kostet eine Buchung auch nach
// Hunderten nichts, und eine beim Absturz halb geschriebene Zeile stört die übrigen nicht.
QString Netzbetrieb::checkinPfad() const
{
    const QFileInfo muster(bestaetigtPfad(0));
    return muster.dir().filePath(muster.fileName().chopped(6) + QStringLiteral("checkin.jsonl"));
}

void Netzbetrieb::merkeCheckin(const Checkinbuchung &b, quint64 auftragNr)
{
    const auto *vb = m_knoten ? m_knoten->verbindung() : nullptr;
    if (!vb)
        return;
    QJsonObject o{{QStringLiteral("buchung"), checkinbuchungNachJson(b)},
                  {QStringLiteral("amtszeit"), QString::number(vb->amtszeitHauptrechner())},
                  {QStringLiteral("auftrag"), QString::number(auftragNr)},
                  {QStringLiteral("zeit"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}};
    // Wer es war: In einer älteren Fassung kann der Starter fehlen oder die ID einem anderen gehören.
    if (const Starter *s = m_empfangen && b.starterId > 0 ? findeStarter(*m_empfangen, b.starterId) : nullptr) {
        Veranstaltung nur;
        nur.starter.push_back(*s);
        o.insert(QStringLiteral("starter"), nachJson(nur).value(QStringLiteral("starter")).toArray().first());
    }
    const QString pfad = checkinPfad();
    QDir().mkpath(QFileInfo(pfad).path());
    QFile f(pfad);
    const bool neu = !f.exists();
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append) || (neu && !f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner))
        || f.write(kompakt(o) + '\n') < 0 || !f.flush())
        protokolliere(QStringLiteral("FEHLER bestätigter Check-in nicht auf diesem Rechner gemerkt: %1").arg(f.errorString()));
}

// Wie pruefeBestaetigte, für Check-ins. Was schonEnthalten() nicht kennt, fehlt, außer der Stand enthält es trotzdem.
void Netzbetrieb::pruefeBestaetigteCheckins()
{
    const QString pfad = checkinPfad();
    for (const QFileInfo &fi : QFileInfo(pfad).dir().entryInfoList({QStringLiteral("*.jsonl")}, QDir::Files))
        if (fi.lastModified().daysTo(QDateTime::currentDateTime()) > 7) // auch die anderer Veranstaltungen
            QFile::remove(fi.filePath());
    const QJsonObject n = m_kopf.value(QLatin1String(kNetzstand)).toObject();
    const quint64 jetzt = amtszeitJetzt();
    QFile f(pfad);
    if (!m_empfangen || !n.contains(QLatin1String(kNetzCheckins)) || n.value(QStringLiteral("amtszeit")).toString().toULongLong() != jetzt
        || !f.open(QIODevice::ReadOnly))
        return;
    struct Gemerkt {
        QJsonObject o;
        Checkinbuchung b;
        bool enthalten = false;
    };
    std::vector<Gemerkt> alle;
    const QDateTime grenze = QDateTime::currentDateTimeUtc().addDays(-7);
    while (!f.atEnd()) {
        Gemerkt g{QJsonDocument::fromJson(f.readLine()).object(), {}, false};
        if (!checkinbuchungAusJson(g.o.value(QStringLiteral("buchung")).toObject(), g.b)
            || QDateTime::fromString(g.o.value(QStringLiteral("zeit")).toString(), Qt::ISODate) < grenze)
            continue;
        g.enthalten = g.o.value(QStringLiteral("amtszeit")).toString().toULongLong() == jetzt || schonEnthalten(g.o, kNetzCheckins);
        alle.push_back(std::move(g));
    }
    f.close();
    // Nur die letzte Buchung eines Starters je Turnier gilt; eine Nachmeldung bleibt daneben nötig. Nachmeldung und Rücknahme
    // überholen einander, und mit der Rücknahme ist auch der Check-in davor hinfällig.
    QHash<QString, std::size_t> letzte;
    const auto stelle = [](const Checkinbuchung &b, const Checkinbuchung::Eintrag &e) {
        return QStringLiteral("s%1|%2|%3").arg(b.starterId).arg(e.turnierId).arg(e.nachmeldung || e.ruecknahme ? 1 : 0);
    };
    const auto wrStelle = [](const Checkinbuchung &b) { return QStringLiteral("w%1|%2").arg(b.wertungsrichterId).arg(QString::fromStdString(b.tag)); };
    const auto buchStelle = [](const Checkinbuchung &b, const Startbuchstand &x) {
        return QStringLiteral("b%1|%2|%3").arg(b.starterId).arg(QString::fromStdString(x.turnierart), QString::fromStdString(x.startgruppe));
    };
    for (std::size_t i = 0; i < alle.size(); ++i) {
        const Checkinbuchung &b = alle[i].b;
        if (b.wertungsrichterId > 0)
            letzte.insert(wrStelle(b), i);
        for (const Checkinbuchung::Eintrag &e : b.eintraege) {
            letzte.insert(stelle(b, e), i);
            if (e.ruecknahme)
                letzte.insert(stelle(b, {e.turnierId}), i);
        }
        for (const Startbuchstand &x : b.startbuch)
            letzte.insert(buchStelle(b, x), i);
    }
    const Veranstaltung &v = *m_empfangen;
    QJsonArray buchungen, starter;
    QSet<int> genannt;
    QList<QJsonObject> bleiben;
    for (std::size_t i = 0; i < alle.size(); ++i) {
        Gemerkt &g = alle[i];
        if (g.enthalten) {
            bleiben << g.o;
            continue;
        }
        bool fehlt = false, ueberholt = false;
        if (g.b.wertungsrichterId > 0) {
            ueberholt = letzte.value(wrStelle(g.b)) != i;
            fehlt = !ueberholt && wrAnwesenheit(v, g.b.wertungsrichterId, g.b.tag) != g.b.wrNeu;
        } else {
            std::vector<Checkinbuchung::Eintrag> gelten;
            for (const Checkinbuchung::Eintrag &e : g.b.eintraege) {
                if (letzte.value(stelle(g.b, e)) != i)
                    continue;
                gelten.push_back(e);
                const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.id == e.turnierId; });
                const Meldung *m = t == v.turniere.end() ? nullptr : meldungVon(*t, g.b.starterId);
                if (!m && t != v.turniere.end()) // kombiniert: steht im führenden Turnier
                    m = meldungZu(v, *t, g.b.starterId);
                if (e.ruecknahme) {
                    fehlt = fehlt || (m && m->status != Meldestatus::Abgemeldet);
                    continue;
                }
                fehlt = fehlt || !m || m->status == Meldestatus::Abgemeldet || (!e.nachmeldung && m->anwesenheit != e.neu);
            }
            ueberholt = gelten.empty();
            const Starter *s = findeStarter(v, g.b.starterId);
            for (const Startbuchstand &x : g.b.startbuch)
                if (letzte.value(buchStelle(g.b, x)) == i) {
                    ueberholt = false;
                    fehlt = fehlt || !s || !startbuchUnveraendert(*s, x, x);
                }
            if (fehlt && !gelten.empty())
                g.b.eintraege = gelten;
        }
        if (fehlt) {
            buchungen.append(checkinbuchungNachJson(g.b));
            if (const QJsonValue s = g.o.value(QStringLiteral("starter")); s.isObject() && !genannt.contains(g.b.starterId)) {
                genannt.insert(g.b.starterId);
                starter.append(s);
            }
        } else if (!ueberholt) {
            g.o.insert(QStringLiteral("gesehen"), QString::number(jetzt));
            bleiben << g.o;
        }
    }
    if (!buchungen.isEmpty()
        && sichereDatei(kPruefCheckin, QStringLiteral("checkin"), QJsonObject{{QStringLiteral("bereich"), kPruefCheckin}, {QStringLiteral("starter"), starter}},
                        QJsonObject{{QStringLiteral("buchungen"), buchungen}}, tr("War bestätigt, fehlt aber am Hauptrechner: Dort ist eine ältere Fassung geöffnet"))
               .isEmpty())
        return; // Liste bleibt, das nächste Verbinden versucht es wieder
    QSaveFile neu(pfad);
    QByteArray zeilen;
    for (const QJsonObject &o : std::as_const(bleiben))
        zeilen += kompakt(o) + '\n';
    if (!neu.open(QIODevice::WriteOnly) || !neu.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) || neu.write(zeilen) < 0 || !neu.commit())
        protokolliere(QStringLiteral("FEHLER Liste der bestätigten Check-ins nicht geschrieben: %1").arg(neu.errorString()));
    if (!buchungen.isEmpty()) {
        protokolliere(QStringLiteral("%1 bestätigte Check-ins fehlen am Hauptrechner, liegen in der Prüfliste").arg(buchungen.size()));
        emit checkinsFehlen(static_cast<int>(buchungen.size()));
    }
}

bool Netzbetrieb::sichereGehaltene(const QString &grund)
{
    if (m_modus != Modus::Arbeitsplatz || !m_arbeit || !m_arbeit())
        return false;
    standJetztSenden();
    if (kannBuchen())
        return true;
    bool ok = true;
    for (const Turnier &t : m_arbeit()->turniere)
        if (haeltSperre(t.id) && m_aenderungen.value(t.id) > 0)
            ok = !sichereEingabe(t.id, kompakt(turnierTeil(t)), grund).isEmpty() && ok;
    apSenden(); // der laufende Stand gehört weiter auf die Platte
    return ok;
}

// Beim Verbinden: Sperren der Turniere mit offenem Stand gehören zu den gewünschten
// und werden mit der Anmeldung angefordert, bevor sie jemand anders bekommt.
void Netzbetrieb::fordereLaufende()
{
    m_laufend.clear();
    const QFileInfo muster(laufendPfad(0));
    const QString anfang = muster.fileName().chopped(6); // ohne „0.json“
    for (const QFileInfo &fi : muster.dir().entryInfoList({anfang + QStringLiteral("*.json")}, QDir::Files)) {
        bool ok = false;
        const int id = fi.completeBaseName().mid(anfang.size()).toInt(&ok);
        if (!ok || !m_knoten->verbindung())
            continue;
        const QString b = netz::turnierSperrbereich(id);
        m_laufend.insert(id);
        m_halter[b].insert(QStringLiteral("wiederaufnahme"));
        m_halte.insert(id, Halt::Angefragt);
        m_knoten->verbindung()->sperreAnfordern(b);
        protokolliere(QStringLiteral("Turnier %1: nicht übertragener Stand gefunden, wird wieder aufgenommen").arg(id));
    }
}

// Welche Bereitstellung welches Rechners: Ein Ersatzrechner, der den alten Hauptrechner nie gesehen hat, zählt die Amtszeit
// von vorn. Die Zahl allein unterscheidet die beiden nicht.
QString Netzbetrieb::bereitstellung(quint64 amtszeit, const QString &rechner)
{
    return QStringLiteral("%1/%2").arg(amtszeit).arg(rechner);
}

quint64 Netzbetrieb::amtszeitJetzt() const
{
    if (m_modus == Modus::Hauptrechner)
        return m_knoten && m_knoten->automat() ? m_knoten->automat()->eigeneAmtszeit() : 0;
    return m_knoten && m_knoten->verbindung() ? m_knoten->verbindung()->amtszeitHauptrechner() : 0;
}

QString Netzbetrieb::bereitstellungJetzt() const
{
    const auto *a = m_knoten ? m_knoten->verbindung() : nullptr;
    return a ? bereitstellung(a->amtszeitHauptrechner(), a->rechnerHauptrechner()) : QString();
}

void Netzbetrieb::nimmLaufendAuf(int turnierId, bool erteilt)
{
    if (!m_laufend.contains(turnierId))
        return;
    QFile f(laufendPfad(turnierId));
    const QJsonObject o = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    f.close();
    const QJsonObject teil = o.value(QStringLiteral("stand")).toObject();
    const QJsonArray starter = o.value(QStringLiteral("starter")).toArray();
    auto t = turnierAus(teil);
    const QString heute = pruefsumme(m_teile.value(turnierId)), b = netz::turnierSperrbereich(turnierId);
    m_laufend.remove(turnierId);
    // Schon Bestätigtes hatte der Hauptrechner. Derselbe hat es seither geändert: Dann gilt sein Stand. Ein neu bereitgestellter
    // kennt es vielleicht nicht: Prüfliste, nie von selbst eintragen (es kann auch dort berichtigt worden sein).
    const QString bestaetigt = o.value(QStringLiteral("bestaetigt")).toString();
    const bool ueberholt = !bestaetigt.isEmpty() && (bestaetigt == bereitstellungJetzt() || hauptrechnerHatte(turnierId, teil, o.value(QStringLiteral("auftrag")).toString().toULongLong()));
    QString pfad;
    if (!t && QFile::exists(laufendPfad(turnierId))) { // nicht lesbar: aufheben, die Prüfliste zeigt sie an
        QDir().mkpath(nichtUebertragenOrdner());
        pfad = QDir(nichtUebertragenOrdner()).filePath(QStringLiteral("%1-turnier%2.json").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"))).arg(turnierId));
        const bool ok = QFile::rename(laufendPfad(turnierId), pfad);
        protokolliere(QStringLiteral("FEHLER Turnier %1: laufender Stand nicht lesbar, %2: %3").arg(turnierId).arg(ok ? QStringLiteral("aufgehoben unter") : QStringLiteral("nicht verschoben nach"), QDir::toNativeSeparators(pfad)));
        if (ok) {
            loescheLaufend(turnierId);
            emit laufendErledigt(turnierId, pfad);
        }
    } else if (const QList<Teameingabe> teams = teamsAus(starter); t && !ueberholt && (heute != pruefsumme(teil) || !teams.isEmpty())) {
        bool passt = heute == pruefsumme(teil) || o.value(QStringLiteral("bekannt")).toArray().contains(heute);
        if (const QString ohne = pruefsumme(ohneAnwesenheit(m_teile.value(turnierId))); erteilt && bestaetigt.isEmpty() && !passt
            && o.contains(QStringLiteral("basisAnwesenheit"))
            && (ohne == o.value(QStringLiteral("basisOhneAnwesenheit")).toString() || ohne == pruefsumme(ohneAnwesenheit(teil)))) {
            const auto dort = turnierAus(m_teile.value(turnierId)); // dort nur eingecheckt: zusammenführen
            if (const auto nach = dort ? anwesenheitNachtragen(*dort, *t, o.value(QStringLiteral("basisAnwesenheit")).toObject(), true) : std::nullopt) {
                for (const Checkinbuchung &x : *nach)
                    trageCheckinEin(*t, x);
                passt = true;
            }
        }
        if (erteilt && bestaetigt.isEmpty() && passt) {
            m_gestellt.insert(turnierId, {heute});
            emit laufenderStand(*t, starterAus(starter));
            for (const Teameingabe &x : teams) {
                emit teamEmpfangen(x.team, x.aenderung);
                m_teams[turnierId].insert(x.team.id, {x.aenderung, 1, 0, 0, x.team});
            }
            m_schmutzig.insert(turnierId);
            m_aenderungen.insert(turnierId, 1);
            m_apTakt.start();
        } else {
            QJsonObject kopf{{QStringLiteral("turnier"), turnierId}, {QStringLiteral("bereich"), b}, {QStringLiteral("starter"), starter}};
            if (const QString nurTeam = o.value(QStringLiteral("nurTeam")).toString(); !nurTeam.isEmpty() && nurTeam == bereitstellungJetzt())
                kopf.insert(QStringLiteral("nurTeam"), true);
            pfad = sichereDatei(b, QStringLiteral("turnier%1").arg(turnierId), kopf, teil, erteilt ? tr("Am Hauptrechner geändert") : tr("Sperre vergeben"));
            if (pfad.isEmpty())
                return; // Datei bleibt liegen, nächstes Verbinden versucht es wieder
            loescheLaufend(turnierId);
        }
        protokolliere(QStringLiteral("Turnier %1: laufender Stand %2").arg(turnierId).arg(pfad.isEmpty() ? QStringLiteral("wieder aufgenommen") : QStringLiteral("in die Prüfliste gelegt")));
        emit laufendErledigt(turnierId, pfad);
    } else {
        loescheLaufend(turnierId);
    }
    if (erteilt) // nach dem Fenster, das vielleicht mithält
        QTimer::singleShot(0, this, [this, b] { bereichFreigeben(b, QStringLiteral("wiederaufnahme")); });
}

// Am Arbeitsplatz nachgemeldete Starter dieses Turniers, die der Hauptrechner noch nicht kennt.
QJsonArray Netzbetrieb::neueStarter(int turnierId, const QJsonObject &kopf, const QJsonObject &teil) const
{
    if (m_modus != Modus::Arbeitsplatz || !m_halte.contains(turnierId))
        return {};
    QSet<int> bekannt, gemeldet;
    for (const QJsonValue &w : m_kopf.value(QStringLiteral("starter")).toArray())
        bekannt.insert(w.toObject().value(QStringLiteral("id")).toInt());
    for (const QJsonValue &w : teil.value(QStringLiteral("meldungen")).toArray())
        gemeldet.insert(w.toObject().value(QStringLiteral("starter")).toInt());
    QJsonArray l;
    for (const QJsonValue &w : kopf.value(QStringLiteral("starter")).toArray())
        if (const int id = w.toObject().value(QStringLiteral("id")).toInt(); gemeldet.contains(id) && !bekannt.contains(id))
            l.append(w);
    return l;
}

QJsonArray Netzbetrieb::starterImAuftrag(int turnierId, const QJsonObject &kopf, const QJsonObject &teil) const
{
    QJsonArray l = neueStarter(turnierId, kopf, teil);
    const auto teams = m_teams.value(turnierId);
    for (auto it = teams.cbegin(); it != teams.cend(); ++it) {
        if (it->bestaetigt > 0)
            continue;
        for (qsizetype i = l.size() - 1; i >= 0; --i)
            if (l.at(i).toObject().value(QStringLiteral("id")).toInt() == it.key())
                l.removeAt(i);
        for (const QJsonValue &w : kopf.value(QStringLiteral("starter")).toArray())
            if (QJsonObject s = w.toObject(); s.value(QStringLiteral("id")).toInt() == it.key()) {
                Veranstaltung nur;
                nur.starter.push_back(it->team);
                const QString liste = QStringLiteral("aufstellung");
                s.insert(liste, nachJson(nur).value(QStringLiteral("starter")).toArray().first().toObject().value(liste));
                l.append(mitTeamaenderung(s, it->aenderung));
            }
    }
    return l;
}

void Netzbetrieb::teamGeaendert(int turnierId, int starterId, const Teamaenderung &a)
{
    if (m_modus != Modus::Arbeitsplatz || a.leer())
        return; // ohne Sperre auch merken: Ging sie bei offenem Dialog verloren, sichert sichereVerspaetete() die Änderung
    Teamstand &t = m_teams[turnierId][starterId];
    merkeAenderung(t.aenderung, a);
    if (const Starter *s = m_arbeit && m_arbeit() ? findeStarter(*m_arbeit(), starterId) : nullptr) {
        // Wer vorher berichtigt wurde und hier nicht mehr steht, weil der Hauptrechner es inzwischen anders hat, bleibt gemerkt.
        const std::vector<Aktiver> alt = std::exchange(t.team, *s).aufstellung;
        for (const Aktivenwechsel &w : t.aenderung.aktive)
            if (!w.jetzt.empty() && std::ranges::none_of(t.team.aufstellung, [&](const Aktiver &x) { return aktivenschluessel(x) == w.jetzt; }))
                std::ranges::copy_if(alt, std::back_inserter(t.team.aufstellung), [&](const Aktiver &x) { return aktivenschluessel(x) == w.jetzt; });
    }
    t.bestaetigt = 0;
    ++t.stand;
}

bool Netzbetrieb::schliesseTeamsAb(bool voll)
{
    bool fehlt = false;
    const Veranstaltung *arbeit = m_arbeit ? m_arbeit() : nullptr;
    const quint64 kopf = m_knoten->protokoll()->bereichsstand(QLatin1String(kBereichKopf));
    const QList<int> turniere = m_teams.keys();
    for (int id : turniere) {
        // Dieser Kopf entstand nach der Änderung: Jetzt gilt der Starter von dort.
        const auto fertig = [&](const Teamstand &x) { return x.bestaetigt > 0 && (voll || kopf > x.bestaetigt); };
        QMap<int, Teamstand> offen;
        QStringList namen;
        for (auto x = m_teams[id].cbegin(); x != m_teams[id].cend(); ++x)
            if (fertig(x.value()) && m_empfangen && !teamaenderungWirkt(*m_empfangen, x->team, x->aenderung)) {
                offen.insert(x.key(), {x->aenderung, 1, 0, 0, x->team}); // offen, damit die Prüfliste sie mitnimmt
                namen << QString::fromStdString(anzeigename(x->team));
            }
        // Eingetragenes merken: Ein später geöffneter älterer Stand hat es nicht (G-V5).
        for (auto x = m_teams[id].cbegin(); x != m_teams[id].cend(); ++x)
            if (fertig(x.value()) && !offen.contains(x.key())) {
                Veranstaltung nur;
                nur.starter.push_back(x->team);
                const QJsonObject s = nachJson(nur).value(QStringLiteral("starter")).toArray().first().toObject();
                merke(kMerkeTeams, {{QStringLiteral("turnier"), id},
                                    {QStringLiteral("starter"), mitTeamaenderung(s, x->aenderung)},
                                    {QStringLiteral("amtszeit"), QString::number(x->amtszeit)},
                                    {QStringLiteral("auftrag"), QString::number(x->auftrag)}});
            }
        m_teams[id].removeIf([&](const QMap<int, Teamstand>::iterator &x) { return fertig(x.value()); });
        const bool ausstehend = m_schmutzig.contains(id) || m_unterwegs.contains(id);
        if (!offen.isEmpty()) {
            fehlt = true;
            const auto rest = m_teams.value(id);
            m_teams[id] = offen;
            QJsonObject teil = m_teile.value(id);
            if (arbeit && m_halte.contains(id))
                for (const Turnier &t : arbeit->turniere)
                    if (t.id == id)
                        teil = turnierTeil(t);
            const QString pfad = sichereEingabe(id, kompakt(teil), tr("Aufstellung am Hauptrechner nicht eingetragen"), {}, true);
            m_teams[id] = rest;
            if (ausstehend) { // sichereEingabe() hat den laufenden Stand gelöscht, er wird noch gebraucht
                m_schmutzig.insert(id);
                m_apTakt.start();
            }
            emit teamAbgelehnt(id, namen.join(QStringLiteral(", ")), pfad);
        }
        if (m_teams.value(id).isEmpty()) {
            m_teams.remove(id);
            if (!ausstehend)
                loescheLaufend(id);
        }
    }
    return fehlt;
}

// --- Hauptrechner ----------------------------------------------------------

QString Netzbetrieb::offenerCode(const QString &veranstaltung)
{
    // Gleiches Alphabet wie netz::kopplungscodeErzeugen (ohne I L O 0 1).
    static constexpr char kAlphabet[] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
    const int n = static_cast<int>(sizeof(kAlphabet) - 1);
    const QByteArray h = QCryptographicHash::hash(
        QByteArrayLiteral("tanzturnier/stufe-2a/ohne-kopplungscode/") + veranstaltung.toUtf8(),
        QCryptographicHash::Sha256);
    QString code;
    for (int i = 0; i < 12; ++i) {
        if (i > 0 && i % 3 == 0)
            code += QLatin1Char('-');
        code += QLatin1Char(kAlphabet[static_cast<unsigned char>(h.at(i)) % n]);
    }
    return code;
}

Netzbetrieb::Automatik Netzbetrieb::automatischBereitstellen(std::function<const Veranstaltung *()> quelle)
{
    if (!m_e.vonSelbstBereitstellen)
        return Automatik::Abgeschaltet;
    const Veranstaltung *v = quelle ? quelle() : nullptr;
    if (!v || v->kennung.empty())
        return Automatik::NichtGespeichert;
    const QString kennung = QString::fromStdString(v->kennung);
    if (m_modus == Modus::Hauptrechner && m_kennung == kennung)
        return Automatik::Bereitgestellt;
    if (m_modus == Modus::Arbeitsplatz)
        return Automatik::Fehler;
    if (m_modus == Modus::Hauptrechner) {
        protokolliere(QStringLiteral("Bereitstellung wechselt zu „%1“").arg(QString::fromStdString(v->titel)));
        beenden();
    }
    if (!starte())
        return Automatik::Fehler;
    if (m_automatikKennung != kennung || !m_automatikUhr.isValid()) {
        m_automatikKennung = kennung;
        m_automatikUhr.start();
        m_laeuftSchon = {};
        protokolliere(QStringLiteral("Automatische Bereitstellung: warte auf Ankündigungen für „%1“")
                          .arg(QString::fromStdString(v->titel)));
    }
    const int warte = m_automatikWarteMs >= 0 ? m_automatikWarteMs : static_cast<int>(m_zeiten.ankuendigungMs * 3 / 2 + 500);
    if (m_automatikUhr.elapsed() < warte)
        return Automatik::Wartet;
    for (const Netzziel &z : gefunden())
        if (z.kennung == kennung && z.hauptrechner != m_e.rechnerKennung) {
            m_laeuftSchon = z;
            protokolliere(QStringLiteral("Nicht von selbst bereitgestellt: „%1“ läuft schon auf „%2“ (%3:%4)")
                              .arg(z.name, z.hauptrechnerName, z.adresse)
                              .arg(z.port));
            return Automatik::LaeuftSchon;
        }
    switch (bereitstellen(std::move(quelle))) {
    case Bereitstellung::Ok:
        return Automatik::Bereitgestellt;
    case Bereitstellung::AndererHauptrechnerAktiv:
        return Automatik::LaeuftSchon;
    case Bereitstellung::NichtGespeichert:
        return Automatik::NichtGespeichert;
    default:
        return Automatik::Fehler;
    }
}

void Netzbetrieb::setzeVonSelbstBereitstellen(bool an)
{
    m_e.vonSelbstBereitstellen = an;
    protokolliere(QStringLiteral("Einstellung: von selbst bereitstellen %1").arg(an ? "an" : "aus"));
    einstellungenSichern();
}

void Netzbetrieb::setzeKopplungscodeVerlangen(bool an)
{
    m_e.kopplungscodeVerlangen = an;
    protokolliere(QStringLiteral("Einstellung: Kopplungscode verlangen %1").arg(an ? "an" : "aus"));
    einstellungenSichern();
    if (m_modus == Modus::Hauptrechner && m_codeVerlangt != an) {
        auto quelle = m_quelle;
        beenden();
        bereitstellen(quelle);
    }
}

Netzbetrieb::Bereitstellung Netzbetrieb::bereitstellen(std::function<const Veranstaltung *()> quelle,
                                                       bool trotzAktivem)
{
    if (!starte())
        return Bereitstellung::NichtGestartet;
    const Veranstaltung *v = quelle ? quelle() : nullptr;
    if (!v || v->kennung.empty())
        return Bereitstellung::NichtGespeichert;
    const QString kennung = QString::fromStdString(v->kennung);
    if (m_knoten->nimmtTeil())
        return m_modus == Modus::Hauptrechner && m_kennung == kennung ? Bereitstellung::Ok
                                                                       : Bereitstellung::SchonInVeranstaltung;
    // Vorgabe: ohne Kopplungscode (fester, aus der Kennung abgeleiteter Wert).
    QString code = offenerCode(kennung);
    if (m_e.kopplungscodeVerlangen) {
        code = m_e.kopplungscodes.value(kennung);
        if (netz::kopplungscodeNormalisieren(code).size() != 12) {
            code = netz::kopplungscodeErzeugen();
            m_e.kopplungscodes.insert(kennung, code);
        }
    }
    netz::Veranstaltungsangabe angabe{kennung, QString::fromStdString(v->titel), QString::fromStdString(v->datumVon)};
    if (m_knoten->teilnehmen(angabe, code) != netz::Knoten::Teilnahme::Ok)
        return Bereitstellung::SchonInVeranstaltung;
    // Mindestens die Uhrzeit: Die Zählung kennt nur dieser Rechner. Ein Ersatzrechner mit einer Kopie der Datei finge
    // sonst wieder bei 1 an, und der alte Hauptrechner verdrängte ihn nach seiner Rückkehr.
    // Die Uhr allein genügt nicht, sie kann falsch gehen: Auch die Datei und jeder Rechner merken sich die höchste.
    merkeAmtszeiten();
    m_knoten->automat()->kenneAmtszeit(std::max({m_e.amtszeiten.value(kennung), static_cast<quint64>(v->netz.amtszeit), static_cast<quint64>(QDateTime::currentSecsSinceEpoch())}));
    if (const QJsonObject frueher = m_e.turniersperren.value(kennung);
        QDateTime::fromString(frueher.value(QStringLiteral("zeit")).toString(), Qt::ISODate).secsTo(QDateTime::currentDateTimeUtc()) < 24 * 3600)
        m_knoten->setzeFruehereSperren(frueher.value(QStringLiteral("liste")).toArray());
    for (auto it = m_e.turniersperren.begin(); it != m_e.turniersperren.end();) // Einträge alter Veranstaltungen
        it = QDateTime::fromString(it->value(QStringLiteral("zeit")).toString(), Qt::ISODate).secsTo(QDateTime::currentDateTimeUtc()) < 24 * 3600
                 ? std::next(it) : m_e.turniersperren.erase(it);
    if (m_knoten->ernennen(trotzAktivem) != netz::Rollenautomat::Ernennung::Ernannt) {
        m_knoten->verlassen();
        protokolliere(QStringLiteral("Bereitstellung abgelehnt: anderer Hauptrechner für „%1“ aktiv").arg(angabe.name));
        return Bereitstellung::AndererHauptrechnerAktiv;
    }
    if (!m_knoten->dienst() || !m_knoten->dienst()->laeuft()) {
        m_knoten->verlassen();
        protokolliere(QStringLiteral("FEHLER Dienst nicht gestartet (Port %1 belegt oder keine Identität)")
                          .arg(m_e.dienstPort));
        return Bereitstellung::DienstNichtGestartet;
    }
    m_e.amtszeiten.insert(kennung, m_knoten->automat()->eigeneAmtszeit());
    einstellungenSichern();
    m_modus = Modus::Hauptrechner;
    m_code = code;
    m_codeVerlangt = m_e.kopplungscodeVerlangen;
    m_kennung = kennung;
    m_name = angabe.name;
    m_quelle = std::move(quelle);
    m_freigabeGefragt.clear();
    m_freigabeVerneint.clear();
    m_letzteNutzlast.clear();
    m_apNamen.clear();
    m_verteilt.clear();
    m_hinweisGegeben.clear();
    m_halte.clear();
    m_doppelteNummer.clear();
    {
        Netzstand n = v->netz;
        n.amtszeit = m_knoten->automat()->eigeneAmtszeit();
        Veranstaltung huelle;
        huelle.netz = n;
        for (const Turnier &t : v->turniere) // womit diese Bereitstellung beginnt
            huelle.netz.staende[t.id][std::string()] = kurzsumme(turnierTeil(t)).toStdString();
        m_netzHuelle = nachJson(huelle).value(QLatin1String(kNetzstand)).toObject();
        if (!m_netzHuelle.contains(QLatin1String(kNetzCheckins)))
            m_netzHuelle.insert(QLatin1String(kNetzCheckins), QJsonObject());
        m_netzHuelle.insert(QLatin1String(kNetzVorher), QString::number(v->netz.amtszeit));
        emit netzstandGeaendert(n);
    }
    auto *dienst = m_knoten->dienst();
    connect(dienst, &netz::HauptrechnerDienst::arbeitsplatzVerbunden, this,
            [this](const QString &r, const QString &n) {
                m_apNamen.insert(r, n);
                protokolliere(QStringLiteral("Arbeitsplatz verbunden: „%1“ (%2)").arg(n, r));
                emit zustandGeaendert();
            });
    connect(dienst, &netz::HauptrechnerDienst::arbeitsplatzGetrennt, this, [this](const QString &r) {
        protokolliere(QStringLiteral("Arbeitsplatz getrennt: „%1“").arg(m_apNamen.value(r, r)));
        emit zustandGeaendert();
    });
    connect(dienst, &netz::HauptrechnerDienst::anmeldungAbgelehnt, this, [this](const QString &grund) {
        protokolliere(QStringLiteral("Anmeldung eines Arbeitsplatzes abgelehnt: %1").arg(grund));
    });
    protokolliere(QStringLiteral("Bereitgestellt: „%1“ (%2), %6, Amtszeit %3, Dienst-Port %4, Adressen %5")
                      .arg(m_name, m_kennung)
                      .arg(m_knoten->automat()->eigeneAmtszeit())
                      .arg(dienst->port())
                      .arg(eigeneAdressen().join(QStringLiteral(", ")))
                      .arg(m_codeVerlangt ? QStringLiteral("mit Kopplungscode") : QStringLiteral("ohne Kopplungscode")));
    laufendeInPruefliste(tr("Dieser Rechner ist jetzt selbst Hauptrechner"));
    pruefeEigenenStand();
    sendeStand();
    m_beginnNummer = m_knoten->protokoll()->position().nummer;
    emit zustandGeaendert();
    return Bereitstellung::Ok;
}

Netzbetrieb::Bereitstellung Netzbetrieb::neuerKopplungscode()
{
    if (m_modus != Modus::Hauptrechner || !m_codeVerlangt)
        return Bereitstellung::NichtGespeichert;
    auto quelle = m_quelle;
    const QString kennung = m_kennung;
    beenden();
    m_e.kopplungscodes.insert(kennung, netz::kopplungscodeErzeugen());
    protokolliere(QStringLiteral("Neuer Kopplungscode erzeugt"));
    return bereitstellen(quelle);
}

void Netzbetrieb::standErsetzt()
{
    const Veranstaltung *v = m_modus == Modus::Hauptrechner && m_quelle ? m_quelle() : nullptr;
    if (!v || QString::fromStdString(v->kennung) != m_kennung)
        return; // eine andere Veranstaltung: Das erledigt die automatische Bereitstellung
    protokolliere(QStringLiteral("Stand ersetzt, wird neu bereitgestellt"));
    auto quelle = m_quelle;
    beenden();
    bereitstellen(quelle);
}

void Netzbetrieb::standGeaendert()
{
    if (m_modus != Modus::Hauptrechner)
        return;
    // Nach der letzten Änderung, bei durchgehender Eingabe aber spätestens nach zwei Sekunden.
    if (!m_sendeTakt.isActive())
        m_sendeWartet.start();
    if (!m_sendeTakt.isActive() || m_sendeWartet.elapsed() < 2000)
        m_sendeTakt.start();
}

quint64 Netzbetrieb::standJetztSenden()
{
    m_sendeTakt.stop();
    m_apTakt.stop();
    sendeStand();
    return m_knoten && m_knoten->protokoll() ? m_knoten->protokoll()->position().nummer : 0;
}

void Netzbetrieb::sendeStand()
{
    if (m_modus == Modus::Arbeitsplatz) {
        apSenden();
        return;
    }
    if (m_modus != Modus::Hauptrechner || !m_knoten || !m_knoten->nimmtTeil())
        return;
    const Veranstaltung *v = m_quelle ? m_quelle() : nullptr;
    if (!v || QString::fromStdString(v->kennung) != m_kennung) {
        beenden(tr("Die bereitgestellte Veranstaltung ist an diesem Rechner nicht mehr geöffnet (gewechselt oder "
                   "„Speichern unter“ mit neuer Kennung). Die Bereitstellung wurde beendet."));
        return;
    }
    if (m_knoten->rolle() != netz::Rolle::Hauptrechner) {
        m_ausstehend = true; // im Konflikt nimmt niemand an; später senden
        return;
    }
    m_ausstehend = false;
    QJsonObject doc = nachJson(*v);
    doc.insert(QLatin1String(kBausteinliste), bausteinliste(*v, m_zusatzbausteine));
    doc.insert(QLatin1String(kNimmtCheckin), true);
    doc.insert(QLatin1String(kNetzstand), m_netzHuelle); // unverändert, sonst ginge mit jedem Turnierstand der ganze Kopf hinaus
    verteileTeile(doc, m_verteilt.isEmpty());
}

void Netzbetrieb::verteileTeile(const QJsonObject &doc, bool erzwingen)
{
    QElapsedTimer uhr;
    uhr.start();
    QJsonObject kopf;
    QMap<int, QJsonObject> teile;
    zerlegen(doc, kopf, teile);
    const quint64 vorher = m_knoten->protokoll()->position().nummer;
    if (erzwingen) {
        // Erste Verteilung: vollständiger Stand, sofort Basis (wie Stufe 2a).
        const QByteArray json = kompakt(doc);
        const QByteArray nutzlast = qCompress(json, 6);
        m_knoten->auftrag(QString::fromLatin1(kBereich), nutzlast);
        m_knoten->verdichten(nutzlast);
        m_verteilt.clear();
        m_verteilt.insert(QStringLiteral("kopf"), kompakt(kopf));
        for (auto it = teile.constBegin(); it != teile.constEnd(); ++it)
            m_verteilt.insert(teilSchluessel(it.key()), kompakt(it.value()));
        m_letzteNutzlastBytes = nutzlast.size();
        const quint64 nr = m_knoten->protokoll()->position().nummer;
        protokolliere(QStringLiteral("Stand %1 gesendet: vollständig (%2 Byte, gepackt %3, %4 ms)")
                          .arg(nr)
                          .arg(json.size())
                          .arg(nutzlast.size())
                          .arg(uhr.elapsed()));
        emit standGesendet(nr);
        return;
    }
    QStringList gesendet;
    qint64 bytes = 0;
    const QByteArray k = kompakt(kopf);
    if (std::exchange(m_kopfErneut, false) || k != m_verteilt.value(QStringLiteral("kopf"))) {
        // Geänderte Kopf-Ausschnitte zählen ihren Bereichsstand hoch (leere
        // Stand-Marke „kopf:<x>“), damit ein veralteter Auftrag eines
        // Sperrinhabers abgelehnt wird – außer die Änderung stammt gerade aus
        // dessen eigenem Auftrag.
        const QJsonObject alt = QJsonDocument::fromJson(m_verteilt.value(QStringLiteral("kopf"))).object();
        for (const QString &b : {kSperreVeranstaltung, kSperreFlaechen, kSperreTurniere}) {
            const QByteArray jetzt = kopfAusschnitt(kopf, b);
            if (jetzt == kopfAusschnitt(alt, b))
                continue;
            if (m_kopfVonAuftrag.take(b) == jetzt)
                continue;
            // Nur nötig, solange ein anderer Rechner den Ausschnitt hält (nur er
            // kann einen Auftrag auf veraltetem Stand senden).
            const auto liste = m_knoten->sperren();
            if (std::none_of(liste.begin(), liste.end(), [&](const netz::Sperre &sp) {
                    return sp.bereich == b && sp.inhaber != m_e.rechnerKennung;
                }))
                continue;
            m_knoten->auftrag(QLatin1String(kKopfAuftrag) + b, QByteArray());
        }
        const QByteArray n = qCompress(k, 6);
        m_knoten->auftrag(QString::fromLatin1(kBereichKopf), n);
        m_verteilt.insert(QStringLiteral("kopf"), k);
        bytes += n.size();
        gesendet << QStringLiteral("Kopf");
    }
    const QList<netz::Sperre> gesperrt = m_knoten->sperren();
    for (auto it = teile.constBegin(); it != teile.constEnd(); ++it) {
        const QString schluessel = teilSchluessel(it.key());
        const QByteArray j = kompakt(it.value());
        if (j == m_verteilt.value(schluessel)) {
            m_checkinOffen.remove(it.key());
            m_hinweisGegeben.remove(it.key());
            continue;
        }
        QString inhaber;
        for (const netz::Sperre &sp : gesperrt)
            if (sp.turnier == it.key() && sp.inhaber != m_e.rechnerKennung)
                inhaber = sp.inhaberName;
        if (!inhaber.isEmpty()) {
            // Fremd gesperrt: nicht verteilen. Der Sperrinhaber überschreibt
            // das Turnier mit seinem nächsten Stand (Teil 1, dokumentiert).
            // Offene Check-in-Buchungen trägt der Sperrinhaber selbst ein: kein Hinweis.
            if (!m_hinweisGegeben.contains(it.key()) && !m_checkinOffen.contains(it.key())) {
                m_hinweisGegeben.insert(it.key());
                // Ohne eigenen Titel heißt das Turnier wie in den Listen nach Startgruppe, Klasse und Art.
                const auto feld = [&](const char *k) { return it.value().value(QLatin1String(k)).toString(); };
                QString titel = feld("titel").trimmed();
                if (titel.isEmpty())
                    titel = QStringList{feld("startgruppe"), feld("startklasse"), feld("turnierart")}.join(QLatin1Char(' ')).simplified();
                const QString text = tr("Eine Änderung am Turnier „%1“ wurde nicht verteilt: Es wird gerade an „%2“ "
                                        "bearbeitet. Bitte die Änderung nach dem Schließen dort wiederholen.")
                                         .arg(titel, inhaber);
                protokolliere(QStringLiteral("HINWEIS %1").arg(text));
                emit hinweis(text);
            }
            continue;
        }
        m_hinweisGegeben.remove(it.key());
        const QJsonObject huelle{{QStringLiteral("t"), it.value()}, {QStringLiteral("bis"), QStringLiteral("0")}};
        const QByteArray n = qCompress(kompakt(huelle), 6);
        const auto abgelehntVorher = m_knoten->abgelehnt().size();
        m_knoten->auftrag(turnierBereich(it.key()), n);
        if (m_knoten->abgelehnt().size() > abgelehntVorher)
            continue; // nicht verteilt (Meldung im Protokoll); beim nächsten Mal erneut
        m_verteilt.insert(schluessel, j);
        m_checkinOffen.remove(it.key());
        bytes += n.size();
        gesendet << QString::number(it.key());
    }
    // Entfernte Turniere: der Kopf trägt die neue Liste.
    for (auto it = m_verteilt.begin(); it != m_verteilt.end();) {
        if (it.key().startsWith(QLatin1String("t:")) && !teile.contains(it.key().mid(2).toInt()))
            it = m_verteilt.erase(it);
        else
            ++it;
    }
    if (gesendet.isEmpty())
        return;
    m_letzteNutzlastBytes = bytes;
    verdichtenWennNoetig();
    const quint64 nr = m_knoten->protokoll()->position().nummer;
    protokolliere(QStringLiteral("Stand %1 gesendet: %2 Teil(e) [%3], %4 Byte gepackt, %5 ms")
                      .arg(nr)
                      .arg(gesendet.size())
                      .arg(gesendet.join(QStringLiteral(", ")))
                      .arg(bytes)
                      .arg(uhr.elapsed()));
    if (nr != vorher)
        emit standGesendet(nr);
}

void Netzbetrieb::verdichtenWennNoetig()
{
    if (!m_knoten || !m_knoten->protokoll() || m_knoten->protokoll()->aenderungen().size() < m_verdichtenAb)
        return;
    QByteArray basis;
    if (m_modus == Modus::Hauptrechner) {
        // Basis aus dem VERTEILTEN Stand (nicht aus dem Modell: fremd gesperrte,
        // nicht verteilte Änderungen gehören nicht hinein).
        const QJsonObject kopf = QJsonDocument::fromJson(m_verteilt.value(QStringLiteral("kopf"))).object();
        QMap<int, QJsonObject> teile;
        for (auto it = m_verteilt.constBegin(); it != m_verteilt.constEnd(); ++it)
            if (it.key().startsWith(QLatin1String("t:")))
                teile.insert(it.key().mid(2).toInt(), QJsonDocument::fromJson(it.value()).object());
        QJsonObject doc = zusammensetzen(kopf, teile);
        for (const char *feld : {kBausteinliste, kNimmtCheckin}) // Hülle des Kopfs, zusammensetzen nimmt sie heraus
            if (kopf.contains(QLatin1String(feld)))
                doc.insert(QLatin1String(feld), kopf.value(QLatin1String(feld)));
        basis = qCompress(kompakt(doc), 6);
    } else if (!m_kopf.isEmpty()) {
        basis = qCompress(kompakt(zusammensetzen(m_kopf, m_teile)), 6);
    }
    if (basis.isEmpty())
        return;
    m_knoten->verdichten(basis);
    protokolliere(QStringLiteral("Verdichtet bei Stand %1 (Basis %2 Byte)")
                      .arg(m_knoten->protokoll()->position().nummer)
                      .arg(basis.size()));
}

QStringList Netzbetrieb::eigeneAdressen() const
{
    QList<QHostAddress> l;
    for (const QHostAddress &a : QNetworkInterface::allAddresses())
        if (a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback() && !a.isLinkLocal())
            l.append(a);
    std::stable_sort(l.begin(), l.end(),
                     [](const QHostAddress &a, const QHostAddress &b) { return privateAdresse(a) && !privateAdresse(b); });
    QStringList s;
    for (const QHostAddress &a : l)
        s << a.toString();
    return s;
}

QString Netzbetrieb::eigenerFingerabdruck() const
{
    if (m_knoten && m_knoten->dienst())
        return m_knoten->dienst()->fingerabdruck();
    return m_knoten ? m_knoten->identitaet().fingerabdruck() : QString();
}

QString Netzbetrieb::verbindungstext() const
{
    if (m_modus != Modus::Hauptrechner || !m_knoten || !m_knoten->dienst())
        return {};
    const QStringList adressen = eigeneAdressen();
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("a"), adressen.isEmpty() ? QStringLiteral("127.0.0.1") : adressen.first());
    q.addQueryItem(QStringLiteral("p"), QString::number(m_knoten->dienst()->port()));
    q.addQueryItem(QStringLiteral("v"), m_kennung);
    q.addQueryItem(QStringLiteral("r"), m_e.rechnerKennung);
    q.addQueryItem(QStringLiteral("fp"), eigenerFingerabdruck());
    return QStringLiteral("tznetz:1?") + q.toString(QUrl::FullyEncoded);
}

std::optional<Netzziel> Netzbetrieb::ausVerbindungstext(const QString &text)
{
    const QString t = text.trimmed();
    if (!t.startsWith(QLatin1String("tznetz:1?")))
        return std::nullopt;
    const QUrlQuery q(t.mid(9));
    Netzziel z;
    z.adresse = q.queryItemValue(QStringLiteral("a"));
    z.port = static_cast<quint16>(q.queryItemValue(QStringLiteral("p")).toUInt());
    z.kennung = q.queryItemValue(QStringLiteral("v"));
    z.hauptrechner = q.queryItemValue(QStringLiteral("r"));
    z.fingerabdruck = q.queryItemValue(QStringLiteral("fp")).toLower();
    if (z.adresse.isEmpty() || z.port == 0 || z.kennung.isEmpty())
        return std::nullopt;
    return z;
}

// --- Arbeitsplatz ----------------------------------------------------------

QList<Netzziel> Netzbetrieb::gefunden() const
{
    QList<Netzziel> l;
    if (!m_knoten)
        return l;
    for (const netz::GefundeneVeranstaltung &g : m_knoten->uebersicht().veranstaltungen()) {
        for (const netz::HauptrechnerInfo &h : g.hauptrechner) {
            if (h.rechner == m_e.rechnerKennung)
                continue; // die eigene Bereitstellung
            Netzziel z;
            z.kennung = g.kennung;
            z.name = g.name;
            z.datum = g.datum;
            z.adresse = h.adresse;
            z.port = h.port;
            z.fingerabdruck = h.fingerabdruck;
            z.hauptrechner = h.rechner;
            z.hauptrechnerName = h.name;
            z.stand = h.stand;
            z.programm = h.programm;
            z.protokoll = h.protokoll;
            l.append(z);
        }
    }
    return l;
}

QString Netzbetrieb::versionshinweis(const Netzziel &z)
{
    if (z.vereinbar())
        return {};
    const QString rechner = z.hauptrechnerName.isEmpty() ? z.adresse : z.hauptrechnerName;
    if (!z.programm.isEmpty())
        return tr("Der Hauptrechner „%1“ arbeitet mit Version %2, dieser Rechner mit Version %3. Diese beiden Versionen können nicht "
                  "zusammenarbeiten. Beim Öffnen bietet das Programm an, die Version anzugleichen.")
            .arg(rechner, z.programm, QCoreApplication::applicationVersion());
    return z.protokoll < netz::kProtokollVersion
               ? tr("Das Programm auf „%1“ ist zu alt für diesen Rechner (Version %2). Bitte dort Tanzturnier oder die Top-Turnier-Bridge "
                    "aktualisieren.")
                     .arg(rechner, QCoreApplication::applicationVersion())
               : tr("Das Programm auf „%1“ ist neuer als auf diesem Rechner (Version %2). Bitte hier Tanzturnier aktualisieren.")
                     .arg(rechner, QCoreApplication::applicationVersion());
}

QString Netzbetrieb::nichtsBereitgestellt(const QString &adresse, quint16 port, const QString &grund)
{
    return tr("Unter %1 (Port %2) ist keine Veranstaltung bereitgestellt (%3).\n\n"
              "Am Hauptrechner muss eine gespeicherte Veranstaltung geöffnet sein – sie wird dann von selbst "
              "bereitgestellt (Statusleiste unten rechts: „Hauptrechner …“). Sonst die Adresse prüfen "
              "(Netzwerk → Bereitstellung im Netz zeigt sie am Hauptrechner) und ob die Firewall am Hauptrechner "
              "das Programm zulässt.")
        .arg(adresse)
        .arg(port)
        .arg(grund);
}

void Netzbetrieb::sondieren(const QString &adresse, quint16 port)
{
    if (m_sonde)
        m_sonde->deleteLater();
    auto *ws = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    ws->setProxy(QNetworkProxy::NoProxy); // Saalnetz: nie über den Internet-Proxy des Rechners
    m_sonde = ws;
    protokolliere(QStringLiteral("Sondiere %1:%2").arg(adresse).arg(port));
    auto fertig = std::make_shared<bool>(false);
    // Selbstsigniertes Zertifikat: hier nur lesen (Kennung, Fingerabdruck);
    // vertraut wird erst nach Bestätigung des Fingerabdrucks und der Kopplung.
    {
        // Wie die echte Verbindung (verbindung.cpp, tlsGrundlage).
        QSslConfiguration c = QSslConfiguration::defaultConfiguration();
        c.setProtocol(QSsl::TlsV1_2OrLater);
        c.setPeerVerifyMode(QSslSocket::VerifyNone);
        ws->setSslConfiguration(c);
    }
    connect(ws, &QWebSocket::sslErrors, ws, [ws](const QList<QSslError> &) { ws->ignoreSslErrors(); });
    connect(ws, &QWebSocket::textMessageReceived, this, [this, ws, adresse, port, fertig](const QString &text) {
        if (*fertig)
            return;
        *fertig = true;
        const QJsonObject o = QJsonDocument::fromJson(text.toUtf8()).object();
        if (o.value(QStringLiteral("typ")).toString() != QLatin1String("herausforderung")) {
            protokolliere(QStringLiteral("Sondierung: keine Herausforderung erhalten"));
            emit sondierungFehlgeschlagen(nichtsBereitgestellt(adresse, port, tr("dort antwortet ein anderes Programm")));
        } else {
            Netzziel z;
            z.kennung = o.value(QStringLiteral("veranstaltung")).toString();
            z.hauptrechner = o.value(QStringLiteral("rechner")).toString();
            z.hauptrechnerName = o.value(QStringLiteral("name")).toString();
            z.adresse = adresse;
            z.port = port;
            z.programm = o.value(QStringLiteral("programm")).toString().left(32);
            z.protokoll = o.value(QStringLiteral("protokoll")).toInt();
            z.fingerabdruck = netz::fingerabdruck(ws->sslConfiguration().peerCertificate());
            protokolliere(QStringLiteral("Sondierung: Hauptrechner „%1“, Veranstaltung %2, Fingerabdruck %3")
                              .arg(z.hauptrechnerName, z.kennung, z.fingerabdruck));
            emit sondiert(z);
        }
        ws->close();
        ws->deleteLater();
    });
    auto scheitern = [this, ws, adresse, port, fertig] {
        if (*fertig)
            return;
        *fertig = true;
        protokolliere(QStringLiteral("Sondierung %1:%2 fehlgeschlagen: %3").arg(adresse).arg(port).arg(ws->errorString()));
        emit sondierungFehlgeschlagen(nichtsBereitgestellt(adresse, port, ws->errorString()));
        ws->deleteLater();
    };
    connect(ws, &QWebSocket::disconnected, this, scheitern);
    // Verbindung abgewiesen o. ä.: sofort melden, nicht erst nach der Zeitgrenze.
    connect(ws, &QWebSocket::errorOccurred, this, [scheitern](QAbstractSocket::SocketError) { scheitern(); });
    QTimer::singleShot(6000, ws, [this, ws, adresse, port, fertig] {
        if (*fertig)
            return;
        *fertig = true;
        protokolliere(QStringLiteral("Sondierung %1:%2: Zeitüberschreitung").arg(adresse).arg(port));
        emit sondierungFehlgeschlagen(nichtsBereitgestellt(adresse, port, tr("keine Antwort nach 6 Sekunden")));
        ws->abort();
        ws->deleteLater();
    });
    QUrl url;
    url.setScheme(QStringLiteral("wss"));
    url.setHost(adresse);
    url.setPort(port);
    url.setPath(QStringLiteral("/"));
    ws->open(url);
}

bool Netzbetrieb::istAngeheftet(const QString &hauptrechner) const
{
    return !hauptrechner.isEmpty() && !m_e.angeheftet.value(hauptrechner).isEmpty();
}

QString Netzbetrieb::angehefteter(const QString &hauptrechner) const
{
    return m_e.angeheftet.value(hauptrechner);
}

void Netzbetrieb::fingerabdruckVerwerfen(const QString &hauptrechner)
{
    protokolliere(QStringLiteral("Fingerabdruck von Hand verworfen: %1 (%2)")
                      .arg(hauptrechner, m_e.angeheftet.value(hauptrechner)));
    m_e.angeheftet.remove(hauptrechner);
    if (m_knoten)
        m_knoten->fingerabdruckVergessen(hauptrechner); // meldet angehefteteGeaendert
    einstellungenSichern();
}

Netzbetrieb::Verbinden Netzbetrieb::verbinden(const Netzziel &ziel, const QString &kopplungscode)
{
    if (!starte())
        return Verbinden::NichtGestartet;
    if (m_knoten->nimmtTeil()) {
        melde(Fehlerart::SchonInVeranstaltung,
              tr("Dieser Rechner nimmt schon an „%1“ teil. Ein Rechner kann nur an einer Veranstaltung gleichzeitig "
                 "teilnehmen; zuerst die Verbindung trennen bzw. die Bereitstellung beenden.")
                  .arg(veranstaltungName()));
        return Verbinden::SchonInVeranstaltung;
    }
    const bool ohneCode = kopplungscode.trimmed().isEmpty();
    const QString code = ohneCode ? offenerCode(ziel.kennung) : kopplungscode;
    if (netz::kopplungscodeNormalisieren(code).size() != 12)
        return Verbinden::CodeUngueltig;
    if (ziel.kennung.isEmpty() || ziel.adresse.isEmpty() || ziel.port == 0)
        return Verbinden::ZielUnvollstaendig;
    const netz::Veranstaltungsangabe angabe{ziel.kennung, ziel.name, ziel.datum};
    if (m_knoten->teilnehmen(angabe, code) != netz::Knoten::Teilnahme::Ok)
        return Verbinden::SchonInVeranstaltung;
    m_modus = Modus::Arbeitsplatz;
    m_ohneCode = ohneCode;
    m_apCode = ohneCode ? QString() : kopplungscode; // nur im Speicher
    m_ziel = ziel;
    m_programmHR.clear();
    m_kennung = ziel.kennung;
    m_name = ziel.name;
    m_empfangen.reset();
    m_angewandt = {};
    m_kopf = {};
    m_teile.clear();
    m_kopfBasis = {};
    m_halte.clear();
    m_neuAngefragt.clear();
    m_freigebenNach.clear();
    m_unterwegs.clear();
    m_gesendet.clear();
    m_grundlage.clear();
    m_nachpruefen.clear();
    m_schmutzig.clear();
    m_teams.clear();
    m_zahlungUnterwegs.clear();
    m_aenderungen.clear();
    m_gestellteAenderungen.clear();
    m_verlustGesichert.clear();
    m_freigabeWartet.clear();
    m_laufendStand.clear();
    m_kopfLaufendStand.clear();
    m_andererGemeldet = 0;
    m_gestellt.clear();
    m_bestaetigt.clear();
    m_unterwegsTeil.clear();
    m_bestaetigtGeprueft.clear();
    m_warAngemeldet = false;
    m_nichtErreichbarGemeldet = false;
    m_seitVerbinden.start();
    // Immer direkt zur bekannten Adresse: so meldet der Hauptrechner einen
    // falschen Code ausdrücklich (über Ankündigungen allein bliebe es stumm).
    m_knoten->manuelleAdresse(ziel.adresse, ziel.port, ziel.fingerabdruck);
    verbindungVerknuepfen();
    fordereLaufende();
    m_e.letzteVeranstaltung = ziel.kennung;
    m_e.letzteVeranstaltungName = ziel.name;
    m_e.letzteAdresse = ziel.adresse;
    m_e.letzterPort = ziel.port;
    einstellungenSichern();
    protokolliere(QStringLiteral("Verbinde mit „%1“ (%2) bei „%3“ %4:%5, Fingerabdruck %6, %7")
                      .arg(ziel.name, ziel.kennung, ziel.hauptrechnerName, ziel.adresse)
                      .arg(ziel.port)
                      .arg(ziel.fingerabdruck.isEmpty() ? QStringLiteral("(unbekannt)") : ziel.fingerabdruck)
                      .arg(ohneCode ? QStringLiteral("ohne Kopplungscode") : QStringLiteral("mit Kopplungscode")));
    emit zustandGeaendert();
    return Verbinden::Ok;
}

void Netzbetrieb::verbindungVerknuepfen()
{
    if (!m_knoten)
        return;
    netz::ArbeitsplatzVerbindung *vb = m_knoten->verbindung();
    if (!vb || vb == m_verknuepft)
        return;
    m_verknuepft = vb;
    connect(vb, &netz::ArbeitsplatzVerbindung::angemeldetGeaendert, this, [this](bool an) {
        protokolliere(an ? QStringLiteral("Angemeldet beim Hauptrechner") : QStringLiteral("Abgemeldet"));
        if (an) {
            m_warAngemeldet = true;
            m_andererGemeldet = 0;
            // Die Verbindung fordert gehaltene Sperren erneut an (vor dem
            // Ausgang); bis zur Antwort zählt die Sperrliste nicht als Verlust.
            m_neuAngefragt.clear();
            for (auto it = m_halte.constBegin(); it != m_halte.constEnd(); ++it)
                if (it.value() == Halt::Gehalten)
                    m_neuAngefragt.insert(it.key());
            m_kopfNeuAngefragt.clear();
            for (auto it = m_kopfHalte.constBegin(); it != m_kopfHalte.constEnd(); ++it)
                if (it.value() == Halt::Gehalten)
                    m_kopfNeuAngefragt.insert(it.key());
        }
        emit zustandGeaendert();
        emit uebertragungGeaendert();
    });
    connect(vb, &netz::ArbeitsplatzVerbindung::programmGemeldet, this, [this](const QString &version, bool vereinbar) {
        if (m_modus != Modus::Arbeitsplatz)
            return;
        m_programmHR = version;
        if (version != m_programm)
            protokolliere(QStringLiteral("Hauptrechner arbeitet mit Version %1, dieser Rechner mit %2%3")
                              .arg(version, m_programm, vereinbar ? QString() : QStringLiteral(" (nicht vereinbar)")));
        m_schonVerbunden = m_warAngemeldet;
        emit programmVorgabe(version, vereinbar, m_schonVerbunden);
    });
    connect(vb, &netz::ArbeitsplatzVerbindung::auftragErledigt, this,
            [this](quint64 nr, quint64 nummer, const QString &ungesichert) { apErledigt(nr, nummer, ungesichert); });
    connect(vb, &netz::ArbeitsplatzVerbindung::anmeldungAbgelehnt, this, [this](const QString &grund) {
        protokolliere(QStringLiteral("Anmeldung abgelehnt: %1").arg(grund));
        if (m_modus != Modus::Arbeitsplatz)
            return;
        const QString name = m_ziel.name.isEmpty() ? m_ziel.hauptrechnerName : m_ziel.name;
        bool aufgeben = true;
        if (grund == QLatin1String("kopplung") || grund.contains(QLatin1String("Kopplungscode"))) {
            melde(Fehlerart::KopplungscodeFalsch,
                  m_ohneCode
                      ? tr("Der Hauptrechner von „%1“ verlangt einen Kopplungscode (dort eingeschaltet). Der Code "
                           "steht am Hauptrechner unter Netzwerk → Bereitstellung im Netz.")
                            .arg(name)
                      : tr("Der Kopplungscode passt nicht zu „%1“. Bitte den Code am Hauptrechner (Netzwerk → "
                           "Bereitstellung im Netz) ablesen und erneut eingeben.")
                            .arg(name));
        } else if (grund == QLatin1String("andere Veranstaltung")) {
            melde(Fehlerart::AndereVeranstaltung,
                  tr("Unter dieser Adresse läuft eine andere Veranstaltung als „%1“.").arg(name));
        } else if (grund == QLatin1String("fingerabdruck")) {
            // Meldung kam schon über fingerabdruckAbgelehnt.
        } else if (grund == QLatin1String("andere Protokollversion")) {
            if (m_programmHR.isEmpty()) // sonst geht es über programmVorgabe weiter
                melde(Fehlerart::Sonstiges,
                  tr("Der Hauptrechner von „%1“ hat einen anderen Programmstand. Bitte auf allen Rechnern dieselbe "
                     "Programmversion installieren.")
                      .arg(name));
        } else if (grund == QLatin1String("veraltet")) {
            aufgeben = false; // neuerer Hauptrechner bekannt: Netzmodul folgt ihm
        } else {
            melde(Fehlerart::Sonstiges, tr("Der Hauptrechner hat die Anmeldung abgelehnt: %1").arg(grund));
        }
        if (aufgeben) // nach dem Signal, nicht mitten in der Verbindung
            QTimer::singleShot(0, this, [this] { beenden(); });
    });
}

void Netzbetrieb::anwenden()
{
    if (m_modus != Modus::Arbeitsplatz || !m_knoten || !m_knoten->protokoll())
        return;
    const netz::Aenderungsprotokoll *p = m_knoten->protokoll();
    const netz::Position pos = p->position();
    const bool nachpruefen = std::any_of(m_nachpruefen.cbegin(), m_nachpruefen.cend(), [this](int id) { return !m_unterwegs.contains(id); });
    if (pos == m_angewandt && !m_neuZeigen && !nachpruefen)
        return;
    const QScopedValueRollback wendetAn(m_wendetAn, true); // Wer dabei sendet, ruft nicht noch einmal hierher
    if (m_aufschub && m_aufschub()) {
        m_anwendeTakt.start(300);
        return;
    }
    m_anwendeTakt.setInterval(60);
    const bool zeigen = std::exchange(m_neuZeigen, false) && m_empfangen;
    if (pos == m_angewandt && !nachpruefen) {
        if (zeigen)
            emit veranstaltungEmpfangen(*m_empfangen);
        return;
    }
    QElapsedTimer uhr;
    uhr.start();
    const netz::Abzug z = p->abzug();
    // Vollständig neu aufbauen nach Abzug oder beim ersten Mal; sonst nur die
    // Änderungen nach der zuletzt angewandten Position.
    const bool voll = m_kopf.isEmpty() || m_angewandt.nummer < z.basis.nummer || !p->passt(m_angewandt);
    QJsonObject kopf = voll ? QJsonObject() : m_kopf;
    QMap<int, QJsonObject> teile = voll ? QMap<int, QJsonObject>() : m_teile;
    bool kopfNeu = voll;
    QList<int> neu;
    QSet<int> echo; // im empfangenen Stand nachziehen, aber nicht anzeigen
    QSet<int> checkinTurniere;
    if (voll)
        m_checkinOffen.clear();
    if (voll && !z.basisNutzlast.isEmpty())
        zerlegen(objektAus(z.basisNutzlast), kopf, teile);
    for (const netz::Aenderung &a : z.aenderungen) {
        if (!voll && a.nummer <= m_angewandt.nummer)
            continue;
        if (a.bereich == QLatin1String(kBereich)) {
            zerlegen(objektAus(a.nutzlast), kopf, teile);
            kopfNeu = true;
            m_checkinOffen.clear();
        } else if (istCheckinBereich(a.bereich)) {
            Checkinbuchung b;
            if (checkinbuchungAusJson(objektAus(a.nutzlast), b))
                for (const Checkinbuchung::Eintrag &e : b.eintraege) {
                    m_checkinOffen[e.turnierId].append(b);
                    checkinTurniere.insert(e.turnierId);
                }
        } else if (a.bereich == QLatin1String(kBereichKopf)) {
            kopf = objektAus(a.nutzlast);
            kopfNeu = true;
        } else if (const auto id = netz::turnierAusBereich(a.bereich)) {
            const QJsonObject huelle = objektAus(a.nutzlast);
            const QJsonObject t = huelle.value(QStringLiteral("t")).toObject();
            if (t.isEmpty()) {
                protokolliere(QStringLiteral("FEHLER Änderung %1 (%2) nicht lesbar").arg(a.nummer).arg(a.bereich));
                continue;
            }
            teile.insert(*id, t);
            // Der Stand des Hauptrechners enthält alle bisherigen Buchungen, der eines
            // Sperrinhabers nur die, die er nennt.
            if (const QJsonValue kennt = huelle.value(QStringLiteral("checkin")); kennt.isArray()) {
                if (auto offen = m_checkinOffen.find(*id); offen != m_checkinOffen.end())
                    offen->removeIf([l = kennt.toArray()](const Checkinbuchung &b) { return l.contains(QString::fromStdString(b.kennung)); });
            } else {
                m_checkinOffen.remove(*id);
            }
            // Eigenes Echo: Solange das Turnier hier geführt wird, ist der Arbeitsstand schon weiter oder gleich.
            if (a.urheber == m_e.rechnerKennung && m_halte.contains(*id))
                echo.insert(*id);
            else if (!neu.contains(*id))
                neu.append(*id);
        }
    }
    if (kopf.isEmpty()) {
        m_angewandt = pos;
        return;
    }
    QSet<int> gelistet;
    for (const QJsonValue &w : kopf.value(QStringLiteral("turnierIds")).toArray())
        gelistet.insert(w.toInt());
    for (auto it = teile.begin(); it != teile.end();)
        it = gelistet.contains(it.key()) ? std::next(it) : teile.erase(it);
    const QJsonObject kopfVorher = m_kopf;
    const QMap<int, QJsonObject> teileVorher = m_teile;
    m_kopf = kopf;
    m_teile = teile;
    // Streng abgelehnt (Format, Phasentyp oder Baustein, den dieser Stand
    // nicht kennt; speicher.h): nicht still weiterlaufen, sondern
    // „Programmstand zu alt“ melden und die Kopplung beenden
    // (Regel-Engine-Entwurf 5.3). Der Text stammt aus ausJson (nicht übersetzt).
    const auto zuAlt = [this](const QString &grund) {
        if (!grund.contains(QLatin1String("neueren Programmstand")))
            return false;
        const QString name = m_ziel.name.isEmpty() ? m_ziel.hauptrechnerName : m_ziel.name;
        if (!m_programmHR.isEmpty() && m_programmHR != m_programm) // die Oberfläche bietet die Version an (ADR-34)
            emit programmVorgabe(m_programmHR, false, m_schonVerbunden);
        else
            melde(Fehlerart::Sonstiges,
                  tr("Programmstand zu alt: Der Hauptrechner von „%1“ arbeitet mit einem neueren Programmstand, "
                     "dessen Daten dieser Rechner nicht richtig rechnen kann (%2). Bitte auf allen Rechnern "
                     "dieselbe Programmversion installieren.")
                      .arg(name, grund));
        QTimer::singleShot(0, this, [this] { beenden(); });
        return true;
    };
    if (kopfNeu || !m_empfangen) {
        // Bausteinvergleich: fehlt diesem Stand ein Baustein der Veranstaltung,
        // nicht zusammensetzen, sondern „Programmstand zu alt“.
        if (const QStringList fehlt = fehlendeBausteine(kopf); !fehlt.isEmpty()) {
            const QString grund = QStringLiteral("Bausteine %1 fehlen in diesem Programmstand; die Veranstaltung braucht "
                                                 "einen neueren Programmstand")
                                      .arg(fehlt.join(QStringLiteral(", ")));
            protokolliere(QStringLiteral("FEHLER Stand %1: %2").arg(pos.nummer).arg(grund));
            m_kopf = kopfVorher;
            m_teile = teileVorher;
            m_angewandt = pos;
            zuAlt(grund);
            return;
        }
        QString grund;
        const auto v = zusammenbauen(&grund);
        if (!v || QString::fromStdString(v->kennung) != m_kennung) {
            protokolliere(QStringLiteral("FEHLER Stand %1 nicht lesbar oder andere Veranstaltung%2")
                              .arg(pos.nummer)
                              .arg(grund.isEmpty() ? QString() : QStringLiteral(": ") + grund));
            m_kopf = kopfVorher;
            m_teile = teileVorher;
            m_angewandt = pos;
            zuAlt(grund);
            return;
        }
        m_empfangen = *v;
        kopfNeu = true;
    } else {
        // Erst alle neuen Turnierteile lesen, dann übernehmen: ein streng
        // abgelehnter Teil lässt den bisherigen Stand unverändert.
        std::vector<std::pair<int, Turnier>> gelesen;
        QList<int> lesen = neu;
        for (int id : std::as_const(echo))
            if (!lesen.contains(id))
                lesen.append(id);
        for (int id : std::as_const(lesen)) {
            QString grund;
            const auto t = turnierAus(m_teile.value(id), &grund);
            if (t) {
                gelesen.emplace_back(id, *t);
                continue;
            }
            protokolliere(QStringLiteral("FEHLER Turnier %1 in Stand %2 nicht lesbar%3")
                              .arg(id)
                              .arg(pos.nummer)
                              .arg(grund.isEmpty() ? QString() : QStringLiteral(": ") + grund));
            if (zuAlt(grund)) {
                m_kopf = kopfVorher;
                m_teile = teileVorher;
                m_angewandt = pos;
                return;
            }
        }
        for (const auto &g : gelesen) {
            auto &ts = m_empfangen->turniere;
            const int id = g.first;
            const auto stelle = std::find_if(ts.begin(), ts.end(), [id](const Turnier &x) { return x.id == id; });
            if (stelle != ts.end())
                *stelle = g.second;
        }
    }
    const QList<Aelter> aelter = merkeEmpfangene(pos, neu + echo.values(), voll); // solange noch feststeht, was hier geführt wird
    // Ein gehaltenes Turnier kommt geändert zurück: Der Hauptrechner hat es bearbeitet, nachdem
    // die Sperre dort gelöst war. Der Stand hier ist überholt; sonst überschriebe die nächste Eingabe
    // still, was dort inzwischen eingegeben wurde (z. B. neu vergebene Startnummern).
    const QList<int> gehalten = m_halte.keys();
    for (int id : gehalten) {
        if (m_halte.value(id) != Halt::Gehalten)
            continue;
        const bool geaendert = voll || neu.contains(id) || m_nachpruefen.contains(id);
        // Unterwegs: Meist wird der Auftrag als veraltet abgelehnt. War er schon angenommen und fehlte nur die Antwort, gilt
        // die spätere Änderung von dort: vergleichen, sobald die Antwort da ist (apErledigt).
        if (m_unterwegs.contains(id)) {
            if (geaendert)
                m_nachpruefen.insert(id);
            continue;
        }
        m_nachpruefen.remove(id);
        m_grundlage.insert(id, p->bereichsstand(turnierBereich(id)));
        const QByteArray jetzt = m_teile.contains(id) ? kompakt(m_teile.value(id)) : QByteArray();
        if (!geaendert || jetzt.isEmpty() || jetzt == m_gesendet.value(id))
            continue;
        // Dort nur eingecheckt: zusammenführen, die Wertung von hier bleibt.
        const QJsonObject basis = QJsonDocument::fromJson(m_gesendet.value(id)).object(), heute = m_teile.value(id);
        if (!basis.isEmpty() && ohneAnwesenheit(basis) == ohneAnwesenheit(heute) && m_arbeit && m_arbeit()) {
            const auto &ts = m_arbeit()->turniere;
            const auto hier = std::find_if(ts.begin(), ts.end(), [id](const Turnier &x) { return x.id == id; });
            const auto dort = turnierAus(heute);
            if (const auto nach = hier != ts.end() && dort ? anwesenheitNachtragen(*dort, *hier, anwesenheiten(basis), bereitstellungJetzt() != bereitstellung(m_angewandt.amtszeit, m_angewandt.ordner)) : std::nullopt) {
                m_gesendet.insert(id, jetzt);
                m_bestaetigt.insert(id, {heute, bereitstellungJetzt()});
                m_checkinOffen[id] += *nach;
                checkinTurniere.insert(id);
                neu.removeAll(id); // hier gilt der eigene Stand
                continue;
            }
        }
        verliereTurnier(id, tr("Es wurde während der Unterbrechung am Hauptrechner geändert. Jetzt gilt der Stand von dort."),
                        tr("Am Hauptrechner geändert"));
        if (!neu.contains(id))
            neu.append(id);
    }
    schliesseTeamsAb(voll);
    m_letzteKopf = kopfNeu;
    m_letzteTurniere = neu;
    verdichtenWennNoetig(); // Kopie klein halten
    m_angewandt = m_knoten->protokoll()->position();
    m_name = QString::fromStdString(m_empfangen->titel);
    if (m_ziel.name.isEmpty())
        m_ziel.name = m_name;
    protokolliere(QStringLiteral("Stand %1 empfangen (%2%3 Turnier(e) neu, %4 ms)")
                      .arg(pos.nummer)
                      .arg(kopfNeu ? QStringLiteral("Kopf/vollständig, ") : QString())
                      .arg(neu.size())
                      .arg(uhr.elapsed()));
    if (kopfNeu || !neu.isEmpty() || zeigen)
        emit veranstaltungEmpfangen(*m_empfangen);
    if (voll) {
        meldeOffenePruefliste(); // vor den folgenden: Die melden selbst, was sie dazulegen
        pruefeKopfLaufende();
        sichereAeltere(aelter);
        pruefeBestaetigte();
    }
    if (kopfNeu)
        pruefeKopfverlauf(bereitstellung(m_angewandt.amtszeit, m_angewandt.ordner));
    for (int id : std::as_const(checkinTurniere)) // nach der Übernahme, in den Arbeitsstand
        checkinsEintragen(id);
    if (!m_schmutzig.isEmpty() && !m_apTakt.isActive()) // kann auf diesen Stand gewartet haben (fremdGeaendert)
        m_apTakt.start();
    emit zustandGeaendert();
}

void Netzbetrieb::zeigeEmpfangenes()
{
    m_neuZeigen = true;
    anwenden();
}

QString Netzbetrieb::sichereVerspaetete(int turnierId)
{
    if (m_modus != Modus::Arbeitsplatz || !m_arbeit || !m_arbeit() || !m_teile.contains(turnierId) || m_halte.contains(turnierId))
        return {};
    const auto teams = m_teams.value(turnierId);
    const bool teamOffen = std::any_of(teams.cbegin(), teams.cend(), [](const Teamstand &x) { return x.bestaetigt == 0 && x.gestellt != x.stand; });
    for (const Turnier &x : m_arbeit()->turniere)
        if (x.id == turnierId && (teamOffen || kompakt(turnierTeil(x)) != kompakt(m_teile.value(turnierId)))) {
            const QString pfad = sichereEingabe(turnierId, kompakt(turnierTeil(x)), tr("Sperre aufgehoben"));
            m_teams.remove(turnierId);
            return pfad;
        }
    return {};
}

void Netzbetrieb::checkinsEintragen(int turnierId)
{
    if (m_modus != Modus::Arbeitsplatz || m_halte.value(turnierId, Halt::Angefragt) != Halt::Gehalten)
        return;
    const QList<Checkinbuchung> offen = m_checkinOffen.value(turnierId);
    QStringList &eingetragen = m_checkinEingetragen[turnierId];
    bool neu = false;
    for (const Checkinbuchung &b : offen) {
        const QString kennung = QString::fromStdString(b.kennung);
        if (eingetragen.contains(kennung))
            continue;
        eingetragen.append(kennung);
        neu = true;
        protokolliere(QStringLiteral("Check-in Starter %1 in gehaltenes Turnier %2 eingetragen (%3)").arg(b.starterId).arg(turnierId).arg(kennung));
        emit checkinEintragen(turnierId, b);
    }
    if (!neu)
        return;
    m_schmutzig.insert(turnierId); // auch während der Freigabe: erst senden, dann freigeben
    m_apTakt.start();
    emit uebertragungGeaendert();
}

std::optional<Veranstaltung> Netzbetrieb::zusammenbauen(QString *fehler) const
{
    Veranstaltung v;
    QString f;
    if (m_kopf.isEmpty() || !ausJson(zusammensetzen(m_kopf, m_teile), v, &f)) {
        if (fehler)
            *fehler = f;
        return std::nullopt;
    }
    return v;
}

std::optional<Veranstaltung> Netzbetrieb::mitEmpfangenemKopf(const Veranstaltung &arbeit) const
{
    QMap<int, QJsonObject> teile = m_teile;
    QJsonObject kopf = m_kopf;
    const QStringList kopfbereiche = gehalteneKopfbereiche();
    if (!kopfbereiche.isEmpty()) {
        QJsonObject arbeitsKopf;
        QMap<int, QJsonObject> arbeitsTeile;
        zerlegen(nachJson(arbeit), arbeitsKopf, arbeitsTeile);
        for (const QString &b : kopfbereiche)
            for (const QString &f : kopfFelder(b))
                kopf.insert(f, arbeitsKopf.value(f));
        if (kopfbereiche.contains(kSperreTurniere)) // neu angelegte Turniere
            for (auto it = arbeitsTeile.constBegin(); it != arbeitsTeile.constEnd(); ++it)
                if (!m_teile.contains(it.key()))
                    teile.insert(it.key(), it.value());
    }
    QJsonArray starter = kopf.value(QStringLiteral("starter")).toArray();
    std::optional<QJsonObject> eigenerKopf;
    for (const Turnier &t : arbeit.turniere) {
        // Nur angefragt heißt: Hier wird noch nichts bearbeitet, es gilt der Stand des Hauptrechners.
        if (m_halte.value(t.id, Halt::Angefragt) != Halt::Gehalten && !m_freigebenNach.contains(t.id))
            continue;
        const QJsonObject teil = turnierTeil(t);
        teile.insert(t.id, teil);
        if (!eigenerKopf) {
            Veranstaltung nurKopf = arbeit;
            nurKopf.turniere.clear();
            eigenerKopf = nachJson(nurKopf);
        }
        for (const QJsonValue &w : neueStarter(t.id, *eigenerKopf, teil))
            starter.append(w);
    }
    if (eigenerKopf)
        kopf.insert(QStringLiteral("starter"), starter);
    Veranstaltung v;
    if (kopf.isEmpty() || !ausJson(zusammensetzen(kopf, teile), v))
        return std::nullopt;
    for (const auto &teams : m_teams)
        for (auto it = teams.cbegin(); it != teams.cend(); ++it)
            uebernimmTeamaenderung(v, it->team, it->aenderung);
    return v;
}

void Netzbetrieb::arbeitsstandUebernommen()
{
    if (m_modus != Modus::Arbeitsplatz || !m_arbeit)
        return;
    if (const Veranstaltung *v = m_arbeit()) {
        QJsonObject kopf;
        QMap<int, QJsonObject> teile;
        zerlegen(nachJson(*v), kopf, teile);
        m_kopfBasis = kopf;
    }
}

// --- Stufe 2b: Sperren und Bearbeiten ---------------------------------------

void Netzbetrieb::sperreAnfordern(int turnierId)
{
    bereichAnfordern(netz::turnierSperrbereich(turnierId), QString::fromLatin1(kHalterFenster));
}

void Netzbetrieb::sperreFreigeben(int turnierId)
{
    bereichFreigeben(netz::turnierSperrbereich(turnierId), QString::fromLatin1(kHalterFenster));
}

void Netzbetrieb::turnierAnfordern(int turnierId)
{
    if (m_modus == Modus::Aus || !m_knoten || !m_knoten->nimmtTeil()) {
        emit sperreErgebnis(turnierId, true, QString()); // Einzelplatz
        return;
    }
    if (m_halte.value(turnierId, Halt::Angefragt) == Halt::Gehalten && m_halte.contains(turnierId)) {
        m_freigebenNach.remove(turnierId);
        emit sperreErgebnis(turnierId, true, m_e.rechnerName);
        return;
    }
    m_halte.insert(turnierId, Halt::Angefragt);
    m_knoten->sperreAnfordern(turnierId); // Antwort: Knoten::sperreBeantwortet (am HR sofort)
}

void Netzbetrieb::turnierFreigeben(int turnierId)
{
    if (!m_halte.contains(turnierId))
        return;
    if (m_modus == Modus::Arbeitsplatz && (m_unterwegs.contains(turnierId) || m_schmutzig.contains(turnierId))) {
        m_freigebenNach.insert(turnierId); // erst übertragen, dann freigeben
        apSenden();
        return;
    }
    m_halte.remove(turnierId);
    m_gesendet.remove(turnierId);
    m_grundlage.remove(turnierId);
    m_nachpruefen.remove(turnierId);
    m_checkinEingetragen.remove(turnierId);
    m_freigebenNach.remove(turnierId);
    m_aenderungen.remove(turnierId);
    if (m_modus == Modus::Arbeitsplatz) {
        loescheLaufend(turnierId); // alles bestätigt
        hebeBestaetigtAuf(turnierId);
    }
    if (m_modus == Modus::Hauptrechner)
        standJetztSenden(); // erst verteilen, dann freigeben: Der nächste Rechner beginnt nicht mit einem alten Stand
    if (m_knoten && m_knoten->nimmtTeil())
        m_knoten->sperreFreigeben(turnierId);
    protokolliere(QStringLiteral("Sperre Turnier %1 freigegeben").arg(turnierId));
    pruefeintragFrei(netz::turnierSperrbereich(turnierId));
    emit uebertragungGeaendert();
}

bool Netzbetrieb::haeltSperre(int turnierId) const
{
    return m_halte.value(turnierId, Halt::Angefragt) == Halt::Gehalten && m_halte.contains(turnierId)
           && !m_freigebenNach.contains(turnierId);
}

bool Netzbetrieb::fuehrtTurniere() const
{
    return !m_freigebenNach.isEmpty() || std::any_of(m_halte.cbegin(), m_halte.cend(), [](Halt h) { return h == Halt::Gehalten; });
}

QList<netz::Sperre> Netzbetrieb::sperren() const
{
    return m_knoten && m_knoten->nimmtTeil() ? m_knoten->sperren() : QList<netz::Sperre>();
}

QString Netzbetrieb::sperreBei(int turnierId) const
{
    for (const netz::Sperre &s : sperren())
        if (s.turnier == turnierId && s.inhaber != m_e.rechnerKennung)
            return s.inhaberName;
    return {};
}

bool Netzbetrieb::sperreAufheben(int turnierId)
{
    if (m_modus != Modus::Hauptrechner || !m_knoten)
        return false;
    QString inhaber;
    for (const netz::Sperre &s : sperren())
        if (s.turnier == turnierId)
            inhaber = s.inhaberName;
    const bool ok = m_knoten->sperreVonHandLoesen(turnierId, true) == netz::Sperrverwaltung::Loesung::Geloest;
    protokolliere(QStringLiteral("Sperre Turnier %1 (bei „%2“) von Hand aufgehoben: %3")
                      .arg(turnierId)
                      .arg(inhaber, ok ? QStringLiteral("ja") : QStringLiteral("nein")));
    if (ok) {
        m_halte.remove(turnierId);
        m_halter.remove(netz::turnierSperrbereich(turnierId));
    }
    return ok;
}

// --- Sperrbereiche (2026-12-21) ----------------------------------------------

void Netzbetrieb::bereichAnfordern(const QString &bereich, const QString &halter)
{
    const bool teil = m_modus != Modus::Aus && m_knoten && m_knoten->nimmtTeil();
    if (const auto id = netz::turnierAusBereich(bereich)) {
        if (teil)
            m_halter[bereich].insert(halter);
        turnierAnfordern(*id);
        return;
    }
    if (!istKopfSperre(bereich))
        return;
    if (!teil) {
        emit bereichErgebnis(bereich, true, QString()); // Einzelplatz
        return;
    }
    m_halter[bereich].insert(halter);
    if (m_kopfHalte.contains(bereich) && m_kopfHalte.value(bereich) == Halt::Gehalten) {
        m_kopfFreigebenNach.remove(bereich);
        emit bereichErgebnis(bereich, true, m_e.rechnerName);
        return;
    }
    if (m_kopfHalte.contains(bereich))
        return; // schon angefragt, Antwort folgt
    m_kopfHalte.insert(bereich, Halt::Angefragt);
    m_knoten->sperreAnfordern(bereich); // am Hauptrechner sofort beantwortet
}

void Netzbetrieb::bereichFreigeben(const QString &bereich, const QString &halter)
{
    if (auto it = m_halter.find(bereich); it != m_halter.end()) {
        it->remove(halter);
        if (!it->isEmpty())
            return; // eine andere Stelle dieses Rechners hält noch
        m_halter.erase(it);
    }
    if (const auto id = netz::turnierAusBereich(bereich))
        turnierFreigeben(*id);
    else
        kopfFreigeben(bereich);
}

void Netzbetrieb::kopfFreigeben(const QString &bereich)
{
    if (!m_kopfHalte.contains(bereich))
        return;
    if (m_modus == Modus::Arbeitsplatz && (m_kopfUnterwegs.contains(bereich) || m_kopfSchmutzig.contains(bereich))) {
        m_kopfFreigebenNach.insert(bereich); // erst übertragen, dann freigeben
        apSenden();
        return;
    }
    m_kopfHalte.remove(bereich);
    m_kopfGesendet.remove(bereich);
    m_kopfFreigebenNach.remove(bereich);
    m_kopfNeuAngefragt.remove(bereich);
    if (m_modus == Modus::Hauptrechner)
        standJetztSenden(); // erst verteilen (zählt den Ausschnitt hoch), dann freigeben
    if (m_knoten && m_knoten->nimmtTeil())
        m_knoten->sperreFreigeben(bereich);
    protokolliere(QStringLiteral("Sperre %1 freigegeben").arg(bereich));
    pruefeintragFrei(bereich);
    emit uebertragungGeaendert();
}

void Netzbetrieb::kopfVerlieren(const QString &bereich, const QString &grund, const QString &gesichert)
{
    m_kopfHalte.remove(bereich);
    m_kopfSchmutzig.remove(bereich);
    // m_kopfUnterwegs bleibt: die Antwort des Hauptrechners entscheidet, ob der
    // gesendete Auftrag angenommen wurde (dann kein Verlust) oder gesichert wird.
    m_kopfFreigebenNach.remove(bereich);
    m_kopfGesendet.remove(bereich);
    m_kopfNeuAngefragt.remove(bereich);
    m_halter.remove(bereich);
    if (m_knoten && m_knoten->verbindung())
        m_knoten->verbindung()->sperreFreigeben(bereich); // nicht erneut anfordern
    protokolliere(QStringLiteral("Sperre %1 verloren: %2").arg(bereich, grund));
    emit bereichVerloren(bereich, grund, gesichert);
    emit uebertragungGeaendert();
}

bool Netzbetrieb::haeltBereich(const QString &bereich) const
{
    if (m_modus == Modus::Aus || !m_knoten || !m_knoten->nimmtTeil())
        return true;
    if (const auto id = netz::turnierAusBereich(bereich))
        return haeltSperre(*id);
    return m_kopfHalte.contains(bereich) && m_kopfHalte.value(bereich) == Halt::Gehalten
           && !m_kopfFreigebenNach.contains(bereich);
}

QString Netzbetrieb::bereichBei(const QString &bereich) const
{
    for (const netz::Sperre &s : sperren())
        if (s.bereich == bereich && s.inhaber != m_e.rechnerKennung)
            return s.inhaberName.isEmpty() ? s.inhaber : s.inhaberName;
    return {};
}

bool Netzbetrieb::bereichAufheben(const QString &bereich)
{
    if (const auto id = netz::turnierAusBereich(bereich))
        return sperreAufheben(*id);
    if (m_modus != Modus::Hauptrechner || !m_knoten)
        return false;
    const QString inhaber = bereichBei(bereich);
    const bool ok = m_knoten->sperreVonHandLoesen(bereich, true) == netz::Sperrverwaltung::Loesung::Geloest;
    protokolliere(QStringLiteral("Sperre %1 (bei „%2“) von Hand aufgehoben: %3")
                      .arg(bereich, inhaber, ok ? QStringLiteral("ja") : QStringLiteral("nein")));
    if (ok) {
        m_kopfHalte.remove(bereich);
        m_halter.remove(bereich);
    }
    return ok;
}

void Netzbetrieb::kopfBearbeitet(const QString &bereich)
{
    if (m_modus == Modus::Hauptrechner) {
        standGeaendert();
        return;
    }
    if (m_modus != Modus::Arbeitsplatz || !istKopfSperre(bereich) || !haeltBereich(bereich))
        return;
    m_kopfSchmutzig.insert(bereich);
    m_apTakt.start();
    emit uebertragungGeaendert();
}

QStringList Netzbetrieb::gehalteneKopfbereiche() const
{
    QStringList l;
    for (auto it = m_kopfHalte.constBegin(); it != m_kopfHalte.constEnd(); ++it)
        if (it.value() == Halt::Gehalten || m_kopfFreigebenNach.contains(it.key()))
            l << it.key();
    for (const QString &b : m_kopfUnterwegs.keys())
        if (!l.contains(b))
            l << b;
    l.sort();
    return l;
}

QString Netzbetrieb::sichereKopfteil(const QString &bereich, const QString &grund, bool auchUnterwegs)
{
    if (!m_kopfSchmutzig.contains(bereich) && !(auchUnterwegs && m_kopfUnterwegs.contains(bereich)))
        return {};
    const Veranstaltung *v = m_arbeit ? m_arbeit() : nullptr;
    if (!v)
        return {};
    const QString pfad = sichereDatei(bereich, bereich, QJsonObject{{QStringLiteral("bereich"), bereich}}, kopfteil(*v, bereich), grund);
    if (!pfad.isEmpty())
        loescheKopfLaufend(bereich);
    return pfad;
}

// Gemeinsamer Schreibweg beider Sicherungen (Prüfliste, 2026-12-21: mit
// Bereich, Rechner und Hauptrechner). Läuft für den Bereich gerade eine
// Übernahme aus der Prüfliste und ist der Stand unverändert, bleibt die
// offene Datei die einzige (kein Duplikat); sonst kommt eine neue Datei dazu.
QString Netzbetrieb::sichereDatei(const QString &bereich, const QString &dateiTeil, QJsonObject kopf,
                                  const QJsonObject &stand, const QString &grund)
{
    if (m_pruefOffen.contains(bereich)) {
        const QString offen = m_pruefOffen.take(bereich);
        const QByteArray uebernommen = m_pruefStand.take(bereich);
        const bool gleich = kompakt(stand) == uebernommen && QFileInfo::exists(offen);
        protokolliere(QStringLiteral("Prüfliste: Übernahme von %1 nicht bestätigt (%2), Datei bleibt offen: %3")
                          .arg(bereich, grund, QDir::toNativeSeparators(offen)));
        emit pruefeintragErledigt(offen, false, grund);
        if (gleich)
            return offen;
    }
    const QString ordner = nichtUebertragenOrdner();
    QDir().mkpath(ordner);
    const QString pfad = QDir(ordner).filePath(
        QStringLiteral("%1-%2.json").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz")), dateiTeil));
    kopf.insert(QStringLiteral("veranstaltung"), m_kennung);
    kopf.insert(QStringLiteral("veranstaltungName"), veranstaltungName());
    kopf.insert(QStringLiteral("grund"), grund);
    kopf.insert(QStringLiteral("zeit"), QDateTime::currentDateTime().toString(Qt::ISODate));
    kopf.insert(QStringLiteral("rechner"), m_e.rechnerName);
    kopf.insert(QStringLiteral("rechnerKennung"), m_e.rechnerKennung);
    kopf.insert(QStringLiteral("hauptrechner"), hauptrechnerName());
    kopf.insert(QStringLiteral("stand"), stand);
    QSaveFile f(pfad);
    if (!f.open(QIODevice::WriteOnly) || !f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)) { // enthält Starterdaten
        protokolliere(QStringLiteral("FEHLER Eingabe nicht gesichert: %1").arg(f.errorString()));
        return {};
    }
    f.write(QJsonDocument(kopf).toJson(QJsonDocument::Indented));
    if (!f.commit())
        return {};
    protokolliere(QStringLiteral("Nicht übernommene Eingaben zu %1 gesichert: %2 (%3)")
                      .arg(bereich, QDir::toNativeSeparators(pfad), grund));
    return pfad;
}

QString Netzbetrieb::nichtUebertragenOrdner() const
{
    return tz::nichtUebertragenOrdner(m_e.datenOrdner);
}

QByteArray Netzbetrieb::arbeitsstandVon(const QString &bereich) const
{
    const Veranstaltung *v = m_arbeit ? m_arbeit() : nullptr;
    if (!v)
        return {};
    if (const auto id = netz::turnierAusBereich(bereich)) {
        for (const Turnier &x : v->turniere)
            if (x.id == *id)
                return kompakt(turnierTeil(x));
        return {};
    }
    return kompakt(kopfteil(*v, bereich));
}

void Netzbetrieb::pruefeintragGestellt(const QString &bereich, const QString &pfad)
{
    m_pruefOffen.insert(bereich, pfad);
    m_pruefStand.insert(bereich, arbeitsstandVon(bereich));
    protokolliere(QStringLiteral("Prüfliste: %1 aus %2 übernommen, geht als Auftrag an den Hauptrechner")
                      .arg(bereich, QDir::toNativeSeparators(pfad)));
}

QString Netzbetrieb::pruefeintragUnterwegs(const QString &pfad) const
{
    for (auto it = m_pruefOffen.constBegin(); it != m_pruefOffen.constEnd(); ++it)
        if (it.value() == pfad)
            return it.key();
    return pfad.isEmpty() ? QString() : pfad == m_pruefCheckins.pfad ? kPruefCheckin : pfad == m_pruefZahlungen.pfad ? kPruefStartgeld : QString();
}

void Netzbetrieb::pruefvermerk(const QString &text)
{
    protokolliere(QStringLiteral("Prüfliste: %1").arg(text));
}

// Bereich ist bestätigt (nichts mehr unterwegs) oder frei: laufende Übernahme
// aus der Prüfliste abschließen und die Datei mit Vermerk ablegen.
void Netzbetrieb::pruefeintragFrei(const QString &bereich)
{
    if (!m_pruefOffen.contains(bereich))
        return;
    const QString pfad = m_pruefOffen.take(bereich);
    m_pruefStand.remove(bereich);
    QString ziel, fehler;
    const bool ok = legeGesicherteEingabeAb(pfad, Pruefablage::Uebernommen, m_e.rechnerName,
                                            tr("An den Hauptrechner übertragen und bestätigt."), &ziel, &fehler);
    protokolliere(ok ? QStringLiteral("Prüfliste: %1 bestätigt, abgelegt unter %2").arg(bereich, QDir::toNativeSeparators(ziel))
                     : QStringLiteral("FEHLER Prüfliste: %1 bestätigt, Datei nicht abgelegt: %2").arg(bereich, fehler));
    emit pruefeintragErledigt(pfad, ok,
                              ok ? tr("Vom Hauptrechner übernommen.")
                                 : tr("Vom Hauptrechner übernommen, die Datei konnte aber nicht abgelegt werden: %1").arg(fehler));
}

// Hauptrechner: fachliche Prüfung vor dem Einordnen. Löschen eines Turniers,
// das ein anderer Rechner hält, wird abgelehnt (mit Rechnername).
QString Netzbetrieb::pruefeAuftrag(netz::Auftrag &a)
{
    // Angenommen heißt angewendet (2026-12-21): Aufträge, die der Hauptrechner
    // nicht anwenden könnte, werden vor dem Einordnen abgelehnt; der
    // Arbeitsplatz sichert dann seine Eingabe.
    if (a.urheber == m_e.rechnerKennung)
        return {};
    const bool kopf = istKopfAuftrag(a.bereich);
    const auto id = netz::turnierAusBereich(a.bereich);
    const bool checkin = istCheckinBereich(a.bereich);
    // Ganze Stände verteilt nur der Hauptrechner; ein anders geschriebenes „turnier:01“ ginge an der Sperre vorbei.
    if ((!kopf && !id && !checkin && !istStartgeldBereich(a.bereich)) || (id && a.bereich != netz::turnierSperrbereich(*id)))
        return tr("Diese Änderung nimmt nur der Hauptrechner vor.");
    if (!kopf && !id && !checkin)
        return {};
    const Veranstaltung *v = m_quelle ? m_quelle() : nullptr;
    if (!v)
        return tr("Die Veranstaltung ist am Hauptrechner nicht geöffnet.");
    if (checkin) {
        Checkinbuchung b;
        if (!checkinbuchungAusJson(objektAus(a.nutzlast), b))
            return tr("Die Check-in-Buchung ist nicht lesbar.");
        if (const QStringList bei = nachmeldungGesperrtBei(b); !bei.isEmpty())
            return tr("Nachmelden geht gerade nicht: %1. Bitte dort die Turnierseite verlassen, dann hier noch einmal speichern.")
                .arg(bei.join(QStringLiteral(", ")));
        Veranstaltung probe = *v;
        return QString::fromStdString(bucheCheckin(probe, b));
    }
    if (id) {
        if (std::none_of(v->turniere.begin(), v->turniere.end(), [&](const Turnier &t) { return t.id == *id; }))
            return tr("Das Turnier gibt es am Hauptrechner nicht (mehr).");
        const QJsonObject huelle = objektAus(a.nutzlast);
        const QJsonObject teil = huelle.value(QStringLiteral("t")).toObject();
        const auto t = turnierAus(teil);
        if (!t || t->id != *id)
            return tr("Die Turnier-Änderung ist nicht lesbar.");
        bool eingecheckt = false;
        // Vor einem Neustart des Hauptrechners begonnen: Das Protokoll zählt wieder ab 0, der
        // erwartete Stand sagt dann nichts. Es zählt, ob der Absender vom heutigen Stand ausging
        // (oder sein Auftrag schon angewendet ist, nur die Bestätigung fehlte).
        if (huelle.contains(QStringLiteral("amtszeit"))
            && huelle.value(QStringLiteral("amtszeit")).toString().toULongLong() != m_knoten->protokoll()->position().amtszeit) {
            const auto x = std::find_if(v->turniere.begin(), v->turniere.end(), [&](const Turnier &y) { return y.id == *id; });
            const QString heute = pruefsumme(turnierTeil(*x));
            const auto nurAnwesenheit = [&] { // inzwischen nur eingecheckt: lässt sich zusammenführen wie ohne den Neustart
                const QString ohne = pruefsumme(ohneAnwesenheit(turnierTeil(*x)));
                return ohne == huelle.value(QStringLiteral("basisOhneAnwesenheit")).toString() || ohne == pruefsumme(ohneAnwesenheit(teil));
            };
            if (heute != huelle.value(QStringLiteral("basis")).toString() && heute != pruefsumme(teil)
                && !huelle.value(QStringLiteral("gestellt")).toArray().contains(heute)) {
                if (!huelle.contains(QStringLiteral("basisAnwesenheit")) || !nurAnwesenheit())
                    return netz::anordnungText(netz::Anordnung::VersionVeraltet);
                eingecheckt = true;
            }
            a.erwarteterBereichsstand = -1; // gezählt im alten Protokoll
        }
        // Am Arbeitsplatz nachgemeldet: Bei gemeinsamen Nummern kann sie ein anderer Rechner gleichzeitig vergeben haben, auch
        // länger unbemerkt, wenn die Verbindung weg war. Dann hängt schon die Arbeit eines ganzen Turniers daran: übernehmen und
        // die Turnierleitung eine der beiden Nummern ändern lassen. Im selben Turnier bleibt jede Nummer eindeutig.
        m_doppelteNummer.remove(*id);
        if (v->startnummernModus != StartnummernModus::JeTurnier) {
            const auto x = std::find_if(v->turniere.begin(), v->turniere.end(), [&](const Turnier &y) { return y.id == *id; });
            for (const Meldung &m : t->meldungen) {
                if (m.startnummer <= 0
                    || std::any_of(x->meldungen.begin(), x->meldungen.end(), [&](const Meldung &y) { return y.starterId == m.starterId; }))
                    continue;
                Veranstaltung probe = *v;
                Turnier &y = probe.turniere[static_cast<size_t>(x - v->turniere.begin())];
                y = *t;
                if (startnummerFrei(probe, y, m.startnummer, m.starterId))
                    continue;
                if (std::none_of(t->meldungen.begin(), t->meldungen.end(), [&](const Meldung &o) { return o.startnummer == m.startnummer && o.starterId != m.starterId; }))
                    m_doppelteNummer.insert(*id);
                else
                    return tr("Die Startnummer %1 ist inzwischen anderweitig vergeben.").arg(m.startnummer);
            }
        }
        if (eingecheckt) { // Der Hauptrechner und der Absender tragen es in den neuen Stand ein.
            const auto x = std::find_if(v->turniere.begin(), v->turniere.end(), [&](const Turnier &y) { return y.id == *id; });
            const auto nach = anwesenheitNachtragen(*x, *t, huelle.value(QStringLiteral("basisAnwesenheit")).toObject(), true);
            if (!nach)
                return netz::anordnungText(netz::Anordnung::VersionVeraltet);
            for (const Checkinbuchung &b : *nach)
                checkinEinordnen(b);
        }
        return {};
    }
    const QString b = a.bereich.mid(5);
    const QJsonObject teil = objektAus(a.nutzlast);
    QSet<int> gesperrt;
    for (const netz::Sperre &s : m_knoten->sperren())
        if (s.turnier > 0 && s.inhaber != a.urheber)
            gesperrt.insert(s.turnier);
    Veranstaltung probe = *v;
    QString fehler;
    const bool anwendbar = wendeKopfteilAn(probe, b, teil, gesperrt, &fehler);
    if (b != kSperreTurniere)
        return anwendbar ? QString() : fehler;
    QSet<int> bleibt;
    for (const QJsonValue &w : teil.value(QStringLiteral("turnierIds")).toArray())
        bleibt.insert(w.toInt());
    if (teil.contains(QStringLiteral("bekannt"))) { // dem Absender unbekannte Turniere bleiben
        QSet<int> bekannt;
        for (const QJsonValue &w : teil.value(QStringLiteral("bekannt")).toArray())
            bekannt.insert(w.toInt());
        for (const Turnier &t : v->turniere)
            if (!bekannt.contains(t.id))
                bleibt.insert(t.id);
    }
    for (const Turnier &t : v->turniere) {
        if (bleibt.contains(t.id))
            continue;
        if (!t.runden.empty() && !darfTurniereFuehren(a.urheber))
            return tr("„%1“ hat schon Runden. Löschen darf es nur ein Rechner, der Turniere führen darf.").arg(QString::fromStdString(t.titel));
        for (const netz::Sperre &s : m_knoten->sperren())
            if (s.turnier == t.id && s.inhaber != a.urheber)
                return tr("„%1“ wird gerade an Rechner „%2“ bearbeitet und kann nicht gelöscht werden.")
                    .arg(QString::fromStdString(t.titel), s.inhaberName);
    }
    return anwendbar ? QString() : fehler;
}

void Netzbetrieb::turnierBearbeitet(int turnierId)
{
    if (m_modus == Modus::Hauptrechner) {
        standGeaendert();
        return;
    }
    if (m_modus != Modus::Arbeitsplatz || !haeltSperre(turnierId))
        return;
    m_schmutzig.insert(turnierId);
    ++m_aenderungen[turnierId];
    m_apTakt.start();
    emit uebertragungGeaendert();
}

int Netzbetrieb::nichtUebertragen() const
{
    QSet<int> offen = m_schmutzig;
    for (auto it = m_unterwegs.constBegin(); it != m_unterwegs.constEnd(); ++it)
        offen.insert(it.key());
    QSet<QString> kopfOffen = m_kopfSchmutzig;
    for (auto it = m_kopfUnterwegs.constBegin(); it != m_kopfUnterwegs.constEnd(); ++it)
        kopfOffen.insert(it.key());
    return static_cast<int>(offen.size() + kopfOffen.size());
}

void Netzbetrieb::apSenden()
{
    if (m_modus != Modus::Arbeitsplatz || !m_knoten || !m_knoten->nimmtTeil() || !m_arbeit)
        return;
    // Empfangen, aber noch nicht angewandt: zuerst berücksichtigen, sonst ginge der alte Stand als neuer hinaus.
    if (!m_wendetAn && std::any_of(m_schmutzig.cbegin(), m_schmutzig.cend(), [this](int id) { return fremdGeaendert(id); }))
        anwenden();
    if (m_modus != Modus::Arbeitsplatz) // anwenden() kann die Teilnahme beenden
        return;
    const Veranstaltung *v = m_arbeit();
    if (!v)
        return;
    QElapsedTimer uhr;
    uhr.start();
    QJsonObject kopf;
    QMap<int, QJsonObject> teile;
    zerlegen(nachJson(*v), kopf, teile);
    // Wächter: Stammdaten sind dem Hauptrechner vorbehalten – außer den
    // Ausschnitten, deren Sperre dieser Rechner hält (2026-12-21).
    const QStringList kopfbereiche = gehalteneKopfbereiche();
    if (!m_kopfBasis.isEmpty() && kompakt(kopfOhne(kopf, kopfbereiche)) != kompakt(kopfOhne(m_kopfBasis, kopfbereiche))) {
        protokolliere(QStringLiteral("Stammdaten am Arbeitsplatz geändert: verworfen"));
        emit stammdatenVerworfen();
    }
    // Kopf-Ausschnitte der gehaltenen Sperren (je Bereich höchstens ein Auftrag unterwegs).
    const QList<QString> kopfOffen = m_kopfSchmutzig.values();
    for (const QString &b : kopfOffen) {
        if (!m_kopfHalte.contains(b)) {
            m_kopfSchmutzig.remove(b);
            continue;
        }
        QSet<int> bekannt;
        for (auto it = m_teile.constBegin(); it != m_teile.constEnd(); ++it)
            bekannt.insert(it.key());
        const QByteArray j = kompakt(kopfteil(*v, b, bekannt));
        schreibeKopfLaufend(b, j); // zuerst auf die Platte
        if (m_kopfUnterwegs.contains(b))
            continue; // nach der Bestätigung (erwarteter Stand) erneut
        m_kopfSchmutzig.remove(b);
        if (j == m_kopfGesendet.value(b)) {
            loescheKopfLaufend(b); // zurückgenommen, der Hauptrechner hat diesen Stand schon
            continue;
        }
        const QString auftragsbereich = QLatin1String(kKopfAuftrag) + b;
        const quint64 erwartet = m_knoten->protokoll()->bereichsstand(auftragsbereich);
        const QByteArray n = qCompress(j, 6);
        const quint64 nr = m_knoten->auftrag(auftragsbereich, n, static_cast<qint64>(erwartet));
        m_kopfUnterwegs.insert(b, nr);
        m_kopfGesendet.insert(b, j);
        m_letzteNutzlastBytes = n.size();
        protokolliere(QStringLiteral("%1 gestellt: Auftrag %2, %3 Byte (gepackt %4), erwartet %5")
                          .arg(auftragsbereich)
                          .arg(nr)
                          .arg(j.size())
                          .arg(n.size())
                          .arg(erwartet));
    }
    const QList<QString> kopfFrei = m_kopfFreigebenNach.values();
    for (const QString &b : kopfFrei)
        if (!m_kopfUnterwegs.contains(b) && !m_kopfSchmutzig.contains(b)) {
            m_kopfFreigebenNach.remove(b);
            kopfFreigeben(b);
        }
    const QList<int> offen = m_schmutzig.values();
    for (int id : offen) {
        if (!m_halte.contains(id)) {
            m_schmutzig.remove(id);
            continue;
        }
        const auto it = teile.constFind(id);
        const QJsonArray starter = it == teile.constEnd() ? QJsonArray() : starterImAuftrag(id, kopf, it.value());
        if (it != teile.constEnd())
            schreibeLaufend(id, it.value(), starter); // zuerst auf die Platte
        if (m_unterwegs.contains(id))
            continue; // nach der Bestätigung (erwarteter Stand) erneut
        if (fremdGeaendert(id))
            continue; // bleibt offen, bis anwenden() die Änderung von dort berücksichtigt hat (Dialog offen)
        m_schmutzig.remove(id);
        if (it == teile.constEnd())
            continue;
        const QByteArray j = kompakt(it.value());
        auto teams = m_teams.find(id);
        const bool teamOffen = teams != m_teams.end() && std::any_of(teams->cbegin(), teams->cend(), [](const Teamstand &x) { return x.bestaetigt == 0; });
        if (j == m_gesendet.value(id) && !teamOffen) {
            m_aenderungen.remove(id); // zurückgenommen, der Hauptrechner hat diesen Stand schon
            loescheLaufend(id);
            continue;
        }
        const quint64 erwartet = m_knoten->protokoll()->bereichsstand(turnierBereich(id));
        QJsonObject huelle{{QStringLiteral("t"), it.value()},
                                 {QStringLiteral("bis"), QString::number(m_angewandt.nummer)},
                                 {QStringLiteral("amtszeit"), QString::number(m_angewandt.amtszeit)},
                                 {QStringLiteral("basis"), pruefsumme(m_teile.value(id))},
                                 {QStringLiteral("checkin"), QJsonArray::fromStringList(m_checkinEingetragen.value(id))}};
        nenneBasis(huelle, id);
        if (!starter.isEmpty())
            huelle.insert(QStringLiteral("starter"), starter);
        if (m_gestellt.contains(id)) // eigene, vielleicht schon übernommene Stände
            huelle.insert(QStringLiteral("gestellt"), QJsonArray::fromStringList(m_gestellt.value(id)));
        const QByteArray n = qCompress(kompakt(huelle), 6);
        QStringList &gestellt = m_gestellt[id];
        gestellt.append(pruefsumme(it.value()));
        if (gestellt.size() > 3)
            gestellt.removeFirst();
        m_gestellteAenderungen.insert(id, m_aenderungen.value(id));
        if (teams != m_teams.end())
            for (Teamstand &x : *teams)
                x.gestellt = x.stand;
        const quint64 nr = m_knoten->auftrag(turnierBereich(id), n, static_cast<qint64>(erwartet));
        m_unterwegs.insert(id, nr);
        m_unterwegsTeil.insert(id, it.value());
        m_gesendet.insert(id, j);
        m_letzteNutzlastBytes = n.size();
        protokolliere(QStringLiteral("Turnier %1 gestellt: Auftrag %2, %3 Byte (gepackt %4), erwartet %5, %6 ms")
                          .arg(id)
                          .arg(nr)
                          .arg(j.size())
                          .arg(n.size())
                          .arg(erwartet)
                          .arg(uhr.elapsed()));
    }
    const QList<int> frei = m_freigebenNach.values();
    for (int id : frei)
        if (!m_unterwegs.contains(id) && !m_schmutzig.contains(id)) {
            m_freigebenNach.remove(id);
            m_halte.insert(id, Halt::Gehalten);
            turnierFreigeben(id);
        }
    emit uebertragungGeaendert();
}

bool Netzbetrieb::fremdGeaendert(int turnierId) const
{
    if (m_halte.value(turnierId, Halt::Angefragt) != Halt::Gehalten || m_unterwegs.contains(turnierId) || !m_knoten || !m_knoten->protokoll())
        return false;
    const quint64 dort = m_knoten->protokoll()->bereichsstand(turnierBereich(turnierId));
    return m_nachpruefen.contains(turnierId) || dort != m_grundlage.value(turnierId, dort);
}

void Netzbetrieb::apErledigt(quint64 auftragNr, quint64 nummer, const QString &ungesichert)
{
    if (const auto z = m_zahlungUnterwegs.constFind(auftragNr); z != m_zahlungUnterwegs.constEnd()) {
        const QString kennung = QString::fromStdString(z->kennung);
        protokolliere(QStringLiteral("Zahlung bestätigt: Auftrag %1 (%2)").arg(auftragNr).arg(kennung));
        const Zahlung zahlung = *z;
        merke(kPruefStartgeld, {{QStringLiteral("zahlung"), zahlungNachJson(*z)}, {QStringLiteral("starter"), starterFuerMerkliste(z->starterId)}});
        m_zahlungUnterwegs.remove(auftragNr);
        if (!zahlungBeantwortet(kennung, true, {}))
            emit zahlungBestaetigt(kennung);
        if (!ungesichert.isEmpty()) {
            protokolliere(QStringLiteral("HINWEIS Zahlung %1: am Hauptrechner nicht gespeichert (%2)").arg(kennung, ungesichert));
            emit zahlungUngesichert(zahlung, ungesichert);
        }
        emit uebertragungGeaendert();
        return;
    }
    if (const Checkinbuchung b = m_checkinUnterwegs.take(auftragNr); !b.kennung.empty()) {
        const QString kennung = QString::fromStdString(b.kennung);
        protokolliere(QStringLiteral("Check-in bestätigt: Auftrag %1 (%2)").arg(auftragNr).arg(kennung));
        merkeCheckin(b, auftragNr);
        if (!ungesichert.isEmpty())
            protokolliere(QStringLiteral("HINWEIS Check-in %1: am Hauptrechner nicht gespeichert (%2)").arg(kennung, ungesichert));
        checkinBeantwortet(kennung, true, ungesichert);
        emit uebertragungGeaendert();
        return;
    }
    for (auto it = m_kopfUnterwegs.begin(); it != m_kopfUnterwegs.end(); ++it) {
        if (it.value() != auftragNr)
            continue;
        const QString b = it.key();
        m_kopfUnterwegs.erase(it);
        protokolliere(QStringLiteral("%1: Auftrag %2 bestätigt").arg(b).arg(auftragNr));
        if (b == kSperreTurniere) // hier angelegt: fehlt es nach einem Wechsel auf eine ältere Fassung, fällt das auf
            for (const QJsonValue t : QJsonDocument::fromJson(m_kopfGesendet.value(b)).object().value(QStringLiteral("neu")).toObject())
                merke(kSperreTurniere, {{QStringLiteral("turnier"), t.toObject()}});
        // Sofort merken: Der Hauptrechner kann ausfallen, bevor er den neuen Kopf verteilt.
        if (const auto e = m_kopfverlauf.constFind(b); e != m_kopfverlauf.cend() && m_kopfverlaufVeranstaltung == m_kennung && m_kopfverlaufBei == bereitstellungJetzt())
            if (const QJsonObject teil = QJsonDocument::fromJson(m_kopfGesendet.value(b)).object(); teil != e->teil && !e->verlauf.contains(kurzsumme(teil))) {
                merkeKopfteil(b, teil);
                schreibeKopfverlauf();
            }
        if (!m_kopfSchmutzig.contains(b)) {
            loescheKopfLaufend(b);
            pruefeintragFrei(b);
        }
        if (m_kopfSchmutzig.contains(b) || m_kopfFreigebenNach.contains(b))
            apSenden();
        emit uebertragungGeaendert();
        return;
    }
    for (auto it = m_unterwegs.begin(); it != m_unterwegs.end(); ++it) {
        if (it.value() != auftragNr)
            continue;
        const int id = it.key();
        m_unterwegs.erase(it);
        protokolliere(QStringLiteral("Turnier %1: Auftrag %2 bestätigt").arg(id).arg(auftragNr));
        m_bestaetigt.insert(id, {m_unterwegsTeil.take(id), bereitstellungJetzt(), auftragNr});
        if (const auto teams = m_teams.find(id); teams != m_teams.end())
            for (Teamstand &x : *teams)
                if (x.bestaetigt == 0 && x.gestellt == x.stand) {
                    x.bestaetigt = nummer;
                    x.amtszeit = amtszeitJetzt();
                    x.auftrag = auftragNr;
                }
        // Der Kopf danach kann schon vor der Bestätigung da gewesen sein.
        if (!m_wendetAn && m_angewandt.nummer >= m_knoten->protokoll()->bereichsstand(QLatin1String(kBereichKopf)))
            if (schliesseTeamsAb(false))
                QTimer::singleShot(0, this, &Netzbetrieb::zeigeEmpfangenes);
        if (!m_halte.contains(id)) // Sperre schon weg
            hebeBestaetigtAuf(id);
        m_verlustGesichert.remove(id);
        if (int &offen = m_aenderungen[id]; (offen -= m_gestellteAenderungen.take(id)) <= 0)
            m_aenderungen.remove(id);
        if (!m_schmutzig.contains(id) && !m_teams.contains(id)) // sonst, wenn feststeht, dass das Team dort eingetragen ist
            loescheLaufend(id);
        if (!m_schmutzig.contains(id))
            pruefeintragFrei(netz::turnierSperrbereich(id));
        // Nach diesem Auftrag hat der Hauptrechner das Turnier schon wieder geändert (die Bestätigung war verloren gegangen):
        // erst vergleichen. Sonst stellte die nächste Eingabe den alten Stand als neuen und überschriebe das still.
        if (m_halte.value(id, Halt::Angefragt) == Halt::Gehalten) {
            const quint64 dort = m_knoten->protokoll()->bereichsstand(turnierBereich(id));
            if (dort == nummer) {
                m_grundlage.insert(id, dort);
                m_nachpruefen.remove(id);
            } else {
                m_nachpruefen.insert(id);
                if (!m_wendetAn)
                    anwenden();
            }
        }
        if (m_schmutzig.contains(id) || m_freigebenNach.contains(id))
            apSenden();
        emit uebertragungGeaendert();
        return;
    }
}

void Netzbetrieb::apAbgelehnt(const netz::Auftrag &a, const QString &grund)
{
    if (istStartgeldBereich(a.bereich)) {
        Zahlung z = m_zahlungUnterwegs.take(a.auftragNr);
        if (z.kennung.empty())
            zahlungAusJson(objektAus(a.nutzlast), z);
        protokolliere(QStringLiteral("FEHLER Zahlung abgelehnt: %1 (%2)").arg(zahlungKurz(z), grund));
        if (!zahlungBeantwortet(QString::fromStdString(z.kennung), false, grund))
            emit zahlungAbgelehnt(z, grund);
        emit uebertragungGeaendert();
        return;
    }
    if (istCheckinBereich(a.bereich)) {
        const QString kennung = QString::fromStdString(m_checkinUnterwegs.take(a.auftragNr).kennung);
        checkinBeantwortet(kennung.isEmpty() ? objektAus(a.nutzlast).value(QStringLiteral("kennung")).toString() : kennung, false, grund);
        emit uebertragungGeaendert();
        return;
    }
    if (istKopfAuftrag(a.bereich)) {
        // Veraltet oder Sperre weg: Eingabe sichern, Sperre abgeben (wie beim Turnier).
        const QString b = a.bereich.mid(5);
        if (m_kopfUnterwegs.value(b) == a.auftragNr)
            m_kopfUnterwegs.remove(b);
        m_kopfSchmutzig.insert(b); // damit sichereKopfteil den Arbeitsstand sichert
        if (!m_kopfHalte.contains(b)) { // Sperre schon weg: nur sichern und melden
            const QString pfad = sichereKopfteil(b, grund);
            m_kopfSchmutzig.remove(b);
            emit bereichVerloren(b, tr("Der Hauptrechner hat die Änderung nicht übernommen: %1").arg(grund), pfad);
            emit uebertragungGeaendert();
            return;
        }
        const QString pfad = sichereKopfteil(b, grund);
        kopfVerlieren(b, tr("Der Hauptrechner hat die Änderung nicht übernommen: %1").arg(grund), pfad);
        return;
    }
    const auto id = netz::turnierAusBereich(a.bereich);
    if (!id)
        return;
    if (m_unterwegs.value(*id) == a.auftragNr)
        m_unterwegs.remove(*id);
    m_gestellteAenderungen.remove(*id);
    m_unterwegsTeil.remove(*id);
    m_bestaetigt.remove(*id); // steckt im abgelehnten Stand
    if (m_verlustGesichert.remove(*id)) { // Sperre schon weg, der spätere Stand liegt in der Prüfliste
        emit uebertragungGeaendert();
        return;
    }
    // Gesichert wird der aktuelle Arbeitsstand des Turniers: er enthält den
    // abgelehnten Auftrag und alle späteren, noch nicht gesendeten Eingaben. Ist
    // die Sperre schon weg, zeigt der Arbeitsstand wieder den Hauptrechner: Dann
    // gilt der Auftrag selbst.
    QByteArray stand = kompakt(objektAus(a.nutzlast).value(QStringLiteral("t")).toObject());
    if (const Veranstaltung *arbeit = m_arbeit && m_halte.contains(*id) ? m_arbeit() : nullptr)
        for (const Turnier &x : arbeit->turniere)
            if (x.id == *id)
                stand = kompakt(turnierTeil(x));
    const QString pfad = sichereEingabe(*id, stand, grund, objektAus(a.nutzlast).value(QStringLiteral("starter")).toArray());
    m_halte.remove(*id);
    m_schmutzig.remove(*id);
    m_freigebenNach.remove(*id);
    m_gesendet.remove(*id);
    m_grundlage.remove(*id);
    m_nachpruefen.remove(*id);
    m_aenderungen.remove(*id);
    m_teams.remove(*id);
    if (m_knoten && m_knoten->verbindung())
        m_knoten->sperreFreigeben(*id); // nicht erneut anfordern
    emit eingabeAbgelehnt(*id, grund, pfad);
    emit uebertragungGeaendert();
}

void Netzbetrieb::sperrenPruefen()
{
    if (m_modus == Modus::Arbeitsplatz && m_knoten && m_knoten->verbindung() && m_knoten->verbindung()->angemeldet()) {
        const QList<netz::Sperre> liste = m_knoten->sperren();
        const QList<int> gehalten = m_halte.keys();
        for (int id : gehalten) {
            if (m_halte.value(id) != Halt::Gehalten || m_neuAngefragt.contains(id))
                continue;
            QString bei;
            bool meins = false;
            for (const netz::Sperre &s : liste)
                if (s.turnier == id) {
                    meins = s.inhaber == m_e.rechnerKennung;
                    bei = s.inhaberName;
                }
            if (meins)
                continue;
            verliereTurnier(id,
                            bei.isEmpty() ? tr("Der Hauptrechner hat das Bearbeiten an diesem Rechner beendet (dort freigegeben).")
                                          : tr("Das Turnier ist inzwischen an Rechner „%1“ geöffnet.").arg(bei),
                            tr("Sperre aufgehoben"));
        }
        // Kopf-Ausschnitte (2026-12-21)
        const QList<QString> kopfGehalten = m_kopfHalte.keys();
        for (const QString &b : kopfGehalten) {
            if (m_kopfHalte.value(b) != Halt::Gehalten || m_kopfNeuAngefragt.contains(b))
                continue;
            QString bei;
            bool meins = false;
            for (const netz::Sperre &s : liste)
                if (s.bereich == b) {
                    meins = s.inhaber == m_e.rechnerKennung;
                    bei = s.inhaberName;
                }
            if (meins)
                continue;
            const QString name = sperrbereichName(m_empfangen.value_or(Veranstaltung()), b);
            const QString grund = bei.isEmpty()
                                      ? tr("Der Hauptrechner hat das Bearbeiten von „%1“ an diesem Rechner beendet (dort "
                                           "freigegeben oder nach längerer Unterbrechung der Verbindung verfallen).")
                                            .arg(name)
                                      : tr("„%1“ wird inzwischen an Rechner „%2“ bearbeitet.").arg(name, bei);
            kopfVerlieren(b, grund, sichereKopfteil(b, tr("Sperre aufgehoben")));
        }
    }
    for (auto it = m_checkinEingetragen.begin(); it != m_checkinEingetragen.end();)
        it = m_halte.contains(it.key()) ? std::next(it) : m_checkinEingetragen.erase(it);
    // Hauptrechner: Der Sperrinhaber ist weg, seine Buchungen verteilt jetzt dieser Rechner.
    // Ebenso, was hier geändert und wegen der fremden Sperre nicht verteilt wurde.
    if (m_modus == Modus::Hauptrechner && (!m_checkinOffen.isEmpty() || !m_hinweisGegeben.isEmpty()))
        standGeaendert();
    if (m_modus == Modus::Hauptrechner)
        merkeTurniersperren();
    emit sperrenGeaendert();
    emit uebertragungGeaendert();
}

QString Netzbetrieb::sichereEingabe(int turnierId, const QByteArray &teilJson, const QString &grund, const QJsonArray &starterImAuftrag, bool nurTeam)
{
    // Nichts geht still verloren: nicht übernommene Eingaben als Datei.
    const QString b = netz::turnierSperrbereich(turnierId);
    const QJsonObject teil = QJsonDocument::fromJson(teilJson).object();
    QJsonObject kopf{{QStringLiteral("turnier"), turnierId}, {QStringLiteral("bereich"), b}};
    if (!starterImAuftrag.isEmpty())
        kopf.insert(QStringLiteral("starter"), starterImAuftrag);
    if (const Veranstaltung *v = m_arbeit ? m_arbeit() : nullptr) { // am Arbeitsplatz nachgemeldete Starter
        Veranstaltung nurKopf = *v;
        nurKopf.turniere.clear();
        if (const QJsonArray l = this->starterImAuftrag(turnierId, nachJson(nurKopf), teil); !l.isEmpty())
            kopf.insert(QStringLiteral("starter"), l);
    }
    if (nurTeam || (nurTeamGeaendert(turnierId, teil, kopf.value(QStringLiteral("starter")).toArray()) && bereitstellung(m_angewandt.amtszeit, m_angewandt.ordner) == bereitstellungJetzt()))
        kopf.insert(QStringLiteral("nurTeam"), true);
    const QString pfad = sichereDatei(b, QStringLiteral("turnier%1").arg(turnierId), kopf, teil, grund);
    if (!pfad.isEmpty())
        loescheLaufend(turnierId);
    return pfad;
}

bool Netzbetrieb::kannBuchen() const
{
    if (m_modus != Modus::Arbeitsplatz)
        return !abgeloest();
    if (!m_knoten || !m_knoten->verbindung() || !m_knoten->verbindung()->angemeldet() || ampel() == netz::Ampelfarbe::Rot || !m_knoten->protokoll())
        return false;
    // Ohne den ersten Stand kennt er seine früheren Auftragsnummern nicht: Eine schon vergebene gälte dort als erledigt. Gleich
    // nach einem Wechsel steht hier noch der des vorigen Hauptrechners.
    const netz::Position p = m_knoten->protokoll()->position();
    return p.nummer > 0 && bereitstellung(p.amtszeit, p.ordner) == bereitstellungJetzt();
}

bool Netzbetrieb::zahlungStellen(const Zahlung &z, QString *grund)
{
    auto fehler = [&](const QString &text) {
        if (grund)
            *grund = text;
        protokolliere(QStringLiteral("Zahlung nicht gestellt: %1 (%2)").arg(zahlungKurz(z), text));
        return false;
    };
    if (m_modus != Modus::Arbeitsplatz || !m_knoten)
        return fehler(tr("Dieser Rechner ist kein Arbeitsplatz."));
    if (!kannBuchen())
        return fehler(tr("Warten auf Verbindung zum Hauptrechner. Die Zahlung wurde nicht gebucht."));
    const QByteArray j = kompakt(zahlungNachJson(z));
    const QByteArray n = qCompress(j, 6);
    const quint64 nr = m_knoten->auftrag(startgeldBereich(z.starterId), n, -1);
    if (nr == 0)
        return fehler(tr("Die Zahlung konnte nicht an den Hauptrechner gestellt werden."));
    m_zahlungUnterwegs.insert(nr, z);
    protokolliere(QStringLiteral("Zahlung gestellt: Auftrag %1, %2").arg(nr).arg(zahlungKurz(z)));
    emit uebertragungGeaendert();
    return true;
}

static QString checkinBereich(const Checkinbuchung &b)
{
    return QLatin1String(kBereichCheckin)
           + (b.wertungsrichterId > 0 ? QStringLiteral("w%1").arg(b.wertungsrichterId) : QStringLiteral("s%1").arg(b.starterId));
}

// Hauptrechner: Bevor ein Arbeitsplatz einen Bereich bekommt, geht alles hinaus, was hier noch wartet. Sonst begänne er mit
// einem alten Stand und überschriebe die Änderung mit seiner ersten Eingabe.
void Netzbetrieb::vorErteilung(const QString &bereich, const QString &rechner)
{
    const Veranstaltung *v = m_modus == Modus::Hauptrechner && m_quelle ? m_quelle() : nullptr;
    if (!v || QString::fromStdString(v->kennung) != m_kennung)
        return;
    m_sendeTakt.stop();
    sendeStand();
    if (const auto id = netz::turnierAusBereich(bereich))
        for (const Turnier &t : v->turniere)
            if (t.id == *id)
                merkeNetzstand(*id, rechner, kurzsumme(turnierTeil(t)));
}

void Netzbetrieb::merkeNetzstand(int turnierId, const QString &rechner, const QString &summe)
{
    const Veranstaltung *v = m_quelle ? m_quelle() : nullptr;
    if (!v)
        return;
    Netzstand n = v->netz; // aus der Datei: Wird eine ältere geöffnet, gilt deren Netzstand
    std::string &s = n.staende[turnierId][rechner.toStdString()];
    // Vergeben ohne neuen Auftrag: Hatte der Rechner denselben Stand zuletzt selbst geschickt, bleibt die Nummer stehen.
    if (s == summe.toStdString() || s.starts_with(summe.toStdString() + "/"))
        return;
    s = summe.toStdString();
    emit netzstandGeaendert(n);
}

// Höchste gehörte Amtszeit je Veranstaltung. Wird dieser Rechner später Hauptrechner, zählt er darüber weiter.
void Netzbetrieb::merkeAmtszeiten()
{
    if (!m_knoten)
        return;
    constexpr quint64 kHoechstens = quint64{1} << 40; // unbestätigte Ankündigungen: Unsinn nicht übernehmen
    bool neu = false;
    const auto merke = [&](const QString &kennung, quint64 amtszeit) {
        if (amtszeit > kHoechstens || amtszeit <= m_e.amtszeiten.value(kennung))
            return;
        m_e.amtszeiten.insert(kennung, amtszeit);
        neu = true;
    };
    for (const netz::GefundeneVeranstaltung &g : m_knoten->uebersicht().veranstaltungen())
        for (const netz::HauptrechnerInfo &h : g.hauptrechner)
            merke(g.kennung, h.amtszeit);
    if (m_knoten->automat())
        merke(m_knoten->automat()->veranstaltung(), m_knoten->automat()->hoechsteAmtszeit());
    if (neu)
        einstellungenSichern();
}

bool Netzbetrieb::checkinEinordnen(const Checkinbuchung &b)
{
    if (m_modus != Modus::Hauptrechner || !m_knoten || !m_knoten->protokoll())
        return m_modus != Modus::Arbeitsplatz; // kein Netz: nichts einzuordnen
    const quint64 vorher = m_knoten->protokoll()->position().nummer;
    m_knoten->auftrag(checkinBereich(b), qCompress(kompakt(checkinbuchungNachJson(b)), 6), -1);
    if (m_knoten->protokoll()->position().nummer == vorher)
        return false; // z. B. zweiter Hauptrechner im Netz
    for (const Checkinbuchung::Eintrag &e : b.eintraege)
        m_checkinOffen[e.turnierId].append(b);
    protokolliere(QStringLiteral("Check-in hier gebucht: %1 (%2)").arg(checkinBereich(b), QString::fromStdString(b.kennung)));
    return true;
}

QString Netzbetrieb::checkinVeraltet() const
{
    if (m_modus != Modus::Arbeitsplatz || m_kopf.isEmpty() || m_kopf.value(QLatin1String(kNimmtCheckin)).toBool())
        return {};
    return tr("Der Hauptrechner hat einen älteren Programmstand und nimmt keinen Check-in über das Netz an. "
              "Bitte auf allen Rechnern dieselbe Programmversion installieren.");
}

bool Netzbetrieb::checkinStellen(const Checkinbuchung &b, QString *grund)
{
    auto fehler = [&](const QString &text) {
        if (grund)
            *grund = text;
        protokolliere(QStringLiteral("Check-in nicht gestellt: %1").arg(text));
        return false;
    };
    if (m_modus != Modus::Arbeitsplatz || !m_knoten)
        return fehler(tr("Dieser Rechner ist kein Arbeitsplatz."));
    if (!checkinMoeglich())
        return fehler(tr("Warten auf Verbindung zum Hauptrechner. Es wurde nichts gespeichert."));
    if (const QString alt = checkinVeraltet(); !alt.isEmpty())
        return fehler(alt);
    const QString bereich = checkinBereich(b);
    const quint64 nr = m_knoten->auftrag(bereich, qCompress(kompakt(checkinbuchungNachJson(b)), 6), -1);
    if (nr == 0)
        return fehler(tr("Der Check-in konnte nicht an den Hauptrechner gestellt werden."));
    m_checkinUnterwegs.insert(nr, b);
    protokolliere(QStringLiteral("Check-in gestellt: Auftrag %1, %2 (%3)").arg(nr).arg(bereich, QString::fromStdString(b.kennung)));
    emit uebertragungGeaendert();
    return true;
}

bool Netzbetrieb::checkinsNachtragen(const QString &pfad, const QList<Checkinbuchung> &buchungen, bool vollstaendig, QString *grund)
{
    if (!m_pruefCheckins.pfad.isEmpty()) {
        if (grund)
            *grund = tr("Es werden noch Check-ins aus der Prüfliste übertragen.");
        return false;
    }
    m_pruefCheckins = {pfad, {}, {}, vollstaendig};
    for (const Checkinbuchung &b : buchungen) {
        QString f;
        if (checkinStellen(b, &f)) {
            m_pruefCheckins.offen.insert(QString::fromStdString(b.kennung));
        } else {
            if (grund)
                *grund = f;
            m_pruefCheckins.fehler << f;
            break; // keine Verbindung: Der Rest ginge ebenso wenig
        }
    }
    protokolliere(QStringLiteral("Prüfliste: %1 von %2 Check-ins aus %3 gestellt")
                      .arg(m_pruefCheckins.offen.size())
                      .arg(buchungen.size())
                      .arg(QDir::toNativeSeparators(pfad)));
    if (!m_pruefCheckins.offen.isEmpty())
        return true;
    m_pruefCheckins = {};
    return false;
}

void Netzbetrieb::checkinBeantwortet(const QString &kennung, bool gebucht, const QString &grund)
{
    if (!m_pruefCheckins.offen.remove(kennung)) {
        emit checkinErgebnis(kennung, gebucht, grund);
        return;
    }
    if (!gebucht && !m_pruefCheckins.fehler.contains(grund))
        m_pruefCheckins.fehler << grund;
    if (!m_pruefCheckins.offen.isEmpty())
        return;
    const auto p = std::exchange(m_pruefCheckins, {});
    if (!p.fehler.isEmpty() || !p.vollstaendig) { // Datei bleibt offen; schon Gebuchtes ist beim nächsten Mal kein Unterschied mehr
        protokolliere(QStringLiteral("Prüfliste: Check-ins nur zum Teil übernommen, Datei bleibt offen (%1)").arg(p.fehler.join(QStringLiteral("; "))));
        emit pruefeintragErledigt(p.pfad, false, p.fehler.join(u'\n'));
        return;
    }
    m_pruefOffen.insert(kPruefCheckin, p.pfad);
    pruefeintragFrei(kPruefCheckin);
}

bool Netzbetrieb::zahlungenNachtragen(const QString &pfad, const QList<Zahlung> &zahlungen, bool vollstaendig, QString *grund)
{
    if (!m_pruefZahlungen.pfad.isEmpty()) {
        if (grund)
            *grund = tr("Es werden noch Zahlungen aus der Prüfliste übertragen.");
        return false;
    }
    m_pruefZahlungen = {pfad, {}, {}, vollstaendig};
    for (const Zahlung &z : zahlungen) {
        QString f;
        if (!zahlungStellen(z, &f)) {
            if (grund)
                *grund = f;
            m_pruefZahlungen.fehler << f;
            break;
        }
        m_pruefZahlungen.offen.insert(QString::fromStdString(z.kennung));
    }
    protokolliere(QStringLiteral("Prüfliste: %1 von %2 Zahlungen aus %3 gestellt").arg(m_pruefZahlungen.offen.size()).arg(zahlungen.size()).arg(QDir::toNativeSeparators(pfad)));
    if (!m_pruefZahlungen.offen.isEmpty())
        return true;
    m_pruefZahlungen = {};
    return false;
}

bool Netzbetrieb::zahlungBeantwortet(const QString &kennung, bool gebucht, const QString &grund)
{
    if (!m_pruefZahlungen.offen.remove(kennung))
        return false;
    if (!gebucht && !m_pruefZahlungen.fehler.contains(grund))
        m_pruefZahlungen.fehler << grund;
    if (!m_pruefZahlungen.offen.isEmpty())
        return true;
    const auto p = std::exchange(m_pruefZahlungen, {});
    if (!p.fehler.isEmpty() || !p.vollstaendig) {
        protokolliere(QStringLiteral("Prüfliste: Zahlungen nur zum Teil übernommen, Datei bleibt offen (%1)").arg(p.fehler.join(QStringLiteral("; "))));
        emit pruefeintragErledigt(p.pfad, false, p.fehler.join(u'\n'));
        return true;
    }
    m_pruefOffen.insert(kPruefStartgeld, p.pfad);
    pruefeintragFrei(kPruefStartgeld);
    return true;
}

QStringList Netzbetrieb::nachmeldungGesperrtBei(const Checkinbuchung &b) const
{
    QStringList l;
    const Veranstaltung *v = m_quelle ? m_quelle() : nullptr;
    if (!v || !m_knoten)
        return l;
    // Kombiniert: Eine Nachmeldung zum Partner steht im führenden Turnier.
    const auto ort = [v](int id) {
        const auto t = std::find_if(v->turniere.begin(), v->turniere.end(), [id](const Turnier &x) { return x.id == id; });
        const Turnier *f = t == v->turniere.end() ? nullptr : fuehrendesTurnier(*v, *t);
        return f ? f->id : id;
    };
    // Abgemeldet noch im Partner (ältere Datei): Die Meldung zieht mit um.
    const auto liegt = [&](int id) {
        return std::any_of(v->turniere.begin(), v->turniere.end(), [&](const Turnier &x) { return x.id == id && meldungVon(x, b.starterId); });
    };
    for (const netz::Sperre &s : m_knoten->sperren())
        for (const Checkinbuchung::Eintrag &e : b.eintraege)
            if ((s.turnier == ort(e.turnierId) || (s.turnier == e.turnierId && liegt(e.turnierId))) && s.inhaber != m_e.rechnerKennung && (e.nachmeldung || e.ruecknahme))
                l << tr("%1 wird an Rechner „%2“ bearbeitet").arg(sperrbereichName(*v, s.bereich), s.inhaberName);
    return l;
}

void Netzbetrieb::zahlungVermerken(const Zahlung &z, const QString &ergebnis)
{
    protokolliere(QStringLiteral("Zahlung am Hauptrechner gebucht: %1 – %2")
                      .arg(zahlungKurz(z), ergebnis.isEmpty() ? QStringLiteral("ok") : ergebnis));
}

void Netzbetrieb::fremdeAenderungAmHauptrechner(const netz::Aenderung &a)
{
    if (a.urheber == m_e.rechnerKennung)
        return;
    if (istStartgeldBereich(a.bereich)) {
        Zahlung z;
        if (!zahlungAusJson(objektAus(a.nutzlast), z)) {
            protokolliere(QStringLiteral("FEHLER Zahlung %1 von „%2“ nicht lesbar").arg(a.nummer).arg(a.urheberName));
            return;
        }
        const Veranstaltung *offen = m_quelle ? m_quelle() : nullptr;
        if (!offen || QString::fromStdString(offen->kennung) != m_kennung) {
            protokolliere(QStringLiteral("FEHLER Zahlung von „%1“ nicht gebucht: bereitgestellte Veranstaltung nicht "
                                         "mehr geöffnet (%2)")
                              .arg(a.urheberName, zahlungKurz(z)));
            return;
        }
        protokolliere(QStringLiteral("Zahlung von „%1“ empfangen (Änderung %2): %3")
                          .arg(a.urheberName)
                          .arg(a.nummer)
                          .arg(zahlungKurz(z)));
        emit zahlungEmpfangen(z, a.urheberName); // bucht, speichert und verteilt (Kopf)
        return;
    }
    if (istCheckinBereich(a.bereich)) {
        Checkinbuchung b;
        const Veranstaltung *offen = m_quelle ? m_quelle() : nullptr;
        if (!checkinbuchungAusJson(objektAus(a.nutzlast), b) || !offen || QString::fromStdString(offen->kennung) != m_kennung) {
            protokolliere(QStringLiteral("FEHLER Check-in %1 von „%2“ nicht gebucht").arg(a.nummer).arg(a.urheberName));
            return;
        }
        protokolliere(QStringLiteral("Check-in von „%1“ empfangen (Änderung %2): %3 (%4)")
                          .arg(a.urheberName)
                          .arg(a.nummer)
                          .arg(a.bereich, QString::fromStdString(b.kennung)));
        for (const Checkinbuchung::Eintrag &e : b.eintraege)
            m_checkinOffen[e.turnierId].append(b); // bis das Turnier verteilt oder vom Sperrinhaber zurück ist
        // Vor der Buchung, damit dieselbe Speicherung beides ablegt: Fehlt der Vermerk in einer Datei, fehlt auch die Buchung.
        Netzstand n = offen->netz;
        n.checkins[a.urheber.toStdString()] = std::to_string(m_knoten->automat()->eigeneAmtszeit()) + "/" + std::to_string(a.auftragNr);
        emit netzstandGeaendert(n);
        emit checkinEmpfangen(b, a.urheberName); // bucht, speichert und verteilt
        // Nachmeldungen sofort: Nähme sich gleich danach jemand das Turnier, begänne er
        // ohne das Paar, und sein nächster Stand löschte es (trageCheckinEin legt keins an).
        if (std::any_of(b.eintraege.begin(), b.eintraege.end(), [](const Checkinbuchung::Eintrag &e) { return e.nachmeldung || e.ruecknahme; }))
            standJetztSenden();
        return;
    }
    if (istKopfAuftrag(a.bereich)) {
        const QJsonObject teil = objektAus(a.nutzlast);
        protokolliere(QStringLiteral("%1 von „%2“ empfangen (Änderung %3, %4 Byte gepackt)")
                          .arg(a.bereich, a.urheberName)
                          .arg(a.nummer)
                          .arg(a.nutzlast.size()));
        const QString b = a.bereich.mid(5);
        QSet<int> vorher;
        if (const Veranstaltung *v = m_quelle ? m_quelle() : nullptr)
            for (const Turnier &t : v->turniere)
                vorher.insert(t.id);
        m_kopfVonAuftrag.insert(b, kopfAusschnitt(teil, b));
        // Vor dem Anwenden, damit dieselbe Speicherung Turnier und Vermerk ablegt (pruefeBestaetigteTurnierliste).
        if (b == kSperreTurniere) {
            const QJsonObject neu = teil.value(QStringLiteral("neu")).toObject();
            for (auto it = neu.begin(); it != neu.end(); ++it)
                if (!vorher.contains(it.key().toInt()))
                    merkeNetzstand(it.key().toInt(), a.urheber, kurzsumme(it.value().toObject()));
        }
        emit kopfteilEmpfangen(b, teil, a.urheberName, a.urheber); // anwenden, speichern, Kopf verteilen
        // Gelöschte Turniere: ihre Sperren entfallen (sonst Geistersperre).
        if (const Veranstaltung *v = m_quelle ? m_quelle() : nullptr) {
            for (const Turnier &t : v->turniere)
                vorher.remove(t.id);
            for (int id : std::as_const(vorher))
                if (m_knoten->sperreVonHandLoesen(netz::turnierSperrbereich(id), true)
                    == netz::Sperrverwaltung::Loesung::Geloest)
                    protokolliere(QStringLiteral("Sperre des gelöschten Turniers %1 entfernt").arg(id));
        }
        return;
    }
    const auto id = netz::turnierAusBereich(a.bereich);
    if (!id)
        return;
    const QJsonObject huelle = objektAus(a.nutzlast);
    const QJsonObject teil = huelle.value(QStringLiteral("t")).toObject();
    auto t = turnierAus(teil);
    if (!t || t->id != *id) {
        protokolliere(QStringLiteral("FEHLER Turnier-Änderung %1 von „%2“ nicht lesbar").arg(a.nummer).arg(a.urheberName));
        return;
    }
    m_verteilt.insert(teilSchluessel(*id), kompakt(teil));
    merkeNetzstand(*id, a.urheber, QStringLiteral("%1/%2").arg(kurzsumme(teil)).arg(a.auftragNr));
    // Check-ins, die der Sperrinhaber beim Senden noch nicht kannte, nachtragen.
    bool nachgetragen = false;
    if (auto offen = m_checkinOffen.find(*id); offen != m_checkinOffen.end()) {
        const QJsonArray kennt = huelle.value(QStringLiteral("checkin")).toArray();
        offen->removeIf([&](const Checkinbuchung &b) { return kennt.contains(QString::fromStdString(b.kennung)); });
        for (const Checkinbuchung &b : std::as_const(*offen))
            nachgetragen = trageCheckinEin(*t, b) || nachgetragen;
        if (offen->isEmpty())
            m_checkinOffen.erase(offen);
    }
    protokolliere(QStringLiteral("Turnier %1 von „%2“ übernommen (Änderung %3, %4 Byte gepackt)")
                      .arg(*id)
                      .arg(a.urheberName)
                      .arg(a.nummer)
                      .arg(a.nutzlast.size()));
    const QList<Starter> neu = starterAus(huelle.value(QStringLiteral("starter")).toArray());
    for (const Starter &x : neu)
        emit starterEmpfangen(x);
    emit turnierEmpfangen(*t, a.urheberName);
    const QList<Teameingabe> teams = teamsAus(huelle.value(QStringLiteral("starter")).toArray());
    if (const Veranstaltung *v = m_quelle ? m_quelle() : nullptr; v && !teams.isEmpty()) { // wie beim Check-in vor der Aufstellung selbst
        Netzstand n = v->netz;
        n.teams[a.urheber.toStdString()] = std::to_string(m_knoten->automat()->eigeneAmtszeit()) + "/" + std::to_string(a.auftragNr);
        emit netzstandGeaendert(n);
    }
    for (const Teameingabe &x : teams) // nach dem Turnier: Wer dort nicht mehr aufgestellt ist, lässt sich entfernen
        emit teamEmpfangen(x.team, x.aenderung);
    if (m_doppelteNummer.remove(*id))
        if (const Veranstaltung *v = m_quelle ? m_quelle() : nullptr)
            for (const Turnier &x : v->turniere)
                if (x.id == *id)
                    if (const QString text = QString::fromStdString(nummernkonfliktHinweis(*v, x)); !text.isEmpty()) {
                        protokolliere(QStringLiteral("HINWEIS Turnier %1: %2").arg(*id).arg(text));
                        emit nummernkonflikt(*id, text);
                    }
    m_kopfErneut = !teams.isEmpty(); // auch unverändert: Erst daran sieht der Arbeitsplatz, ob seine Änderung am Team eingetragen ist
    if (!neu.isEmpty() || !teams.isEmpty())
        standJetztSenden(); // die anderen sollen das Turnier nicht ohne seinen Starter sehen
    // Darstellung des eigenen Modells gilt als verteilt (kein Echo) – außer mit
    // nachgetragenen Check-ins: Die gehen nach der Sperre hinaus.
    if (nachgetragen) {
        verdichtenWennNoetig();
        return;
    }
    if (const Veranstaltung *v = m_quelle ? m_quelle() : nullptr)
        for (const Turnier &x : v->turniere)
            if (x.id == *id)
                m_verteilt.insert(teilSchluessel(*id), kompakt(turnierTeil(x)));
    verdichtenWennNoetig();
}

// --- beide -----------------------------------------------------------------

void Netzbetrieb::beenden(const QString &grund)
{
    beendeTeilnahme(grund, false);
}

void Netzbetrieb::beendeTeilnahme(const QString &grund, bool wechsel)
{
    const Modus vorher = m_modus;
    // Verabschieden nur, wenn seit dem Bereitstellen nichts dazukam: Dann darf ein gleichzeitig gestarteter Hauptrechner von
    // selbst weitermachen (pruefen). Sonst hätte er einen älteren Stand, und das entscheidet ein Mensch.
    if (vorher == Modus::Hauptrechner && m_knoten && m_knoten->protokoll() && !m_sendeTakt.isActive()
        && m_knoten->protokoll()->position().nummer == m_beginnNummer)
        m_knoten->verabschieden();
    m_sendeTakt.stop();
    m_apTakt.stop();
    // Ohne Verbindung oder beim Wechsel des Hauptrechners kann drüben ein älterer Stand warten. Was hier geführt wird, bleibt
    // deshalb auch bestätigt auf der Platte; das nächste Verbinden vergleicht (nimmLaufendAuf) und löscht es, wenn es gleich ist.
    if (vorher == Modus::Arbeitsplatz && (wechsel || !kannBuchen()) && m_arbeit && m_arbeit())
        for (const Turnier &x : m_arbeit()->turniere)
            if (m_halte.value(x.id, Halt::Angefragt) == Halt::Gehalten && !m_schmutzig.contains(x.id) && !m_unterwegs.contains(x.id)) {
                const QJsonObject teil = turnierTeil(x);
                Veranstaltung nurKopf = *m_arbeit();
                nurKopf.turniere.clear();
                schreibeLaufend(x.id, teil, starterImAuftrag(x.id, nachJson(nurKopf), teil), true);
                m_bestaetigt.remove(x.id);
            }
    if (vorher == Modus::Arbeitsplatz)
        for (int id : m_bestaetigt.keys())
            hebeBestaetigtAuf(id);
    QList<QPair<int, QString>> verloren;
    if (vorher == Modus::Arbeitsplatz && nichtUebertragen() > 0 && m_arbeit && m_arbeit()) {
        QSet<int> offen = m_schmutzig;
        for (auto it = m_unterwegs.constBegin(); it != m_unterwegs.constEnd(); ++it)
            offen.insert(it.key());
        for (const Turnier &x : m_arbeit()->turniere) {
            if (!offen.contains(x.id))
                continue;
            // Der Stand bleibt auf der Platte. Das nächste Verbinden überträgt ihn oder legt ihn mit Meldung in die Prüfliste.
            const QJsonObject teil = turnierTeil(x);
            Veranstaltung nurKopf = *m_arbeit();
            nurKopf.turniere.clear();
            // Aus der Prüfliste übernommen und noch nicht bestätigt: Der Eintrag dort bleibt der einzige.
            if (!m_pruefOffen.contains(netz::turnierSperrbereich(x.id)) && schreibeLaufend(x.id, teil, starterImAuftrag(x.id, nachJson(nurKopf), teil)))
                verloren.emplaceBack(x.id, QString());
            else
                verloren.emplaceBack(x.id, sichereEingabe(x.id, kompakt(teil), tr("Verbindung beendet")));
        }
    }
    // Nichts still verlieren: im Protokoll vermerken und der Oberfläche melden.
    const QList<Zahlung> unbestaetigt = m_zahlungUnterwegs.values();
    m_zahlungUnterwegs.clear();
    for (const Zahlung &z : unbestaetigt) {
        protokolliere(QStringLiteral("HINWEIS Zahlung bei Verbindungsende unbestätigt (am Hauptrechner prüfen): %1")
                          .arg(zahlungKurz(z)));
        if (!zahlungBeantwortet(QString::fromStdString(z.kennung), false, tr("Die Verbindung wurde beendet, bevor der Hauptrechner bestätigt hat. Bitte dort prüfen.")))
            emit zahlungUnbestaetigt(z);
    }
    const QList<Checkinbuchung> checkins = m_checkinUnterwegs.values();
    m_checkinUnterwegs.clear();
    for (const Checkinbuchung &b : checkins)
        checkinBeantwortet(QString::fromStdString(b.kennung), false, tr("Die Verbindung wurde beendet, bevor der Hauptrechner bestätigt hat. Bitte dort prüfen."));
    m_checkinOffen.clear();
    m_checkinEingetragen.clear();
    if (vorher == Modus::Arbeitsplatz) {
        // Nicht übertragene Kopf-Ausschnitte sichern, dann alle Sperren
        // ausdrücklich freigeben (sonst hingen sie bis zum Verfall).
        for (const QString &b : gehalteneKopfbereiche())
            if (m_kopfSchmutzig.contains(b) || m_kopfUnterwegs.contains(b)) {
                const QString pfad = sichereKopfteil(b, tr("Verbindung beendet"), true);
                emit bereichVerloren(b, tr("Die Verbindung zum Hauptrechner wurde beendet."), pfad);
            }
        if (m_knoten && m_knoten->verbindung() && m_knoten->verbindung()->angemeldet()) {
            for (auto it = m_kopfHalte.constBegin(); it != m_kopfHalte.constEnd(); ++it)
                m_knoten->sperreFreigeben(it.key());
            for (auto it = m_halte.constBegin(); it != m_halte.constEnd(); ++it)
                m_knoten->sperreFreigeben(it.key());
        }
    }
    m_halte.clear();
    m_neuAngefragt.clear();
    m_freigebenNach.clear();
    m_unterwegs.clear();
    m_gesendet.clear();
    m_grundlage.clear();
    m_nachpruefen.clear();
    m_schmutzig.clear();
    m_teams.clear();
    m_aenderungen.clear();
    m_laufend.clear();
    m_halter.clear();
    m_kopfHalte.clear();
    m_kopfNeuAngefragt.clear();
    m_kopfFreigebenNach.clear();
    m_kopfUnterwegs.clear();
    m_kopfGesendet.clear();
    m_kopfSchmutzig.clear();
    // Prüfliste: nicht bestätigte Übernahmen bleiben offen (Datei unverändert).
    for (auto it = m_pruefOffen.constBegin(); it != m_pruefOffen.constEnd(); ++it)
        emit pruefeintragErledigt(it.value(), false, tr("Die Verbindung zum Hauptrechner wurde beendet."));
    m_pruefOffen.clear();
    m_pruefStand.clear();
    m_kopfBasis = {};
    if (m_knoten && m_knoten->nimmtTeil())
        m_knoten->verlassen();
    m_modus = Modus::Aus;
    m_quelle = nullptr;
    m_verknuepft = nullptr;
    m_apNamen.clear();
    if (vorher != Modus::Aus)
        protokolliere(QStringLiteral("Teilnahme beendet%1").arg(grund.isEmpty() ? QString() : QStringLiteral(": ") + grund));
    if (vorher == Modus::Hauptrechner)
        emit bereitstellungBeendet(grund);
    // Erst jetzt: Wer darauf reagiert, soll sehen, dass die Teilnahme zu Ende ist und nicht nur diese eine Sperre.
    if (!wechsel)
        for (const auto &[id, pfad] : std::as_const(verloren))
            emit sperreVerloren(id,
                                pfad.isEmpty() ? tr("Die Verbindung zum Hauptrechner wurde beendet. Was noch nicht übertragen war, ist an diesem "
                                                    "Rechner gesichert und wird beim nächsten Verbinden mit der Veranstaltung übertragen.")
                                               : tr("Die Verbindung zum Hauptrechner wurde beendet."),
                                pfad);
    emit zustandGeaendert();
}

netz::Rolle Netzbetrieb::rolle() const
{
    return m_knoten ? m_knoten->rolle() : netz::Rolle::Getrennt;
}

netz::Ampelfarbe Netzbetrieb::ampel() const
{
    if (!m_knoten || m_modus == Modus::Aus)
        return netz::Ampelfarbe::Rot;
    const netz::Ampelfarbe a = m_knoten->ampel();
    // Es wird weitergearbeitet, aber an zwei Stellen: nicht grün.
    return a == netz::Ampelfarbe::Gruen && (!weitereHauptrechner().isEmpty() || !abgeloesteHauptrechner().isEmpty()) ? netz::Ampelfarbe::Gelb : a;
}

QList<netz::HauptrechnerInfo> Netzbetrieb::weitereHauptrechner() const
{
    QList<netz::HauptrechnerInfo> l;
    if (!m_knoten || !m_knoten->nimmtTeil() || m_knoten->rolle() == netz::Rolle::Konflikt)
        return l;
    QString gefolgt = m_modus == Modus::Arbeitsplatz ? m_ziel.hauptrechner : QString();
    if (m_knoten->automat())
        if (const auto h = m_knoten->automat()->gefolgterHauptrechner())
            gefolgt = h->rechner;
    if (m_modus == Modus::Arbeitsplatz && gefolgt.isEmpty())
        return l; // Adresse von Hand: noch unbekannt, welcher der eigene ist
    for (const netz::GefundeneVeranstaltung &g : m_knoten->uebersicht().veranstaltungen())
        if (g.kennung == m_kennung)
            for (const netz::HauptrechnerInfo &h : g.hauptrechner)
                if (h.nimmtAn && h.rechner != m_e.rechnerKennung && h.rechner != gefolgt)
                    l.append(h);
    return l;
}

QList<netz::HauptrechnerInfo> Netzbetrieb::abgeloesteHauptrechner() const
{
    QList<netz::HauptrechnerInfo> l;
    if (m_modus != Modus::Hauptrechner || !m_knoten || !m_knoten->nimmtTeil() || m_knoten->rolle() != netz::Rolle::Hauptrechner || !m_knoten->automat())
        return l;
    for (const netz::GefundeneVeranstaltung &g : m_knoten->uebersicht().veranstaltungen())
        if (g.kennung == m_kennung)
            for (const netz::HauptrechnerInfo &h : g.hauptrechner)
                if (!h.nimmtAn && h.rechner != m_e.rechnerKennung && h.amtszeit < m_knoten->automat()->eigeneAmtszeit())
                    l.append(h);
    return l;
}

bool Netzbetrieb::abgeloest() const
{
    return m_modus == Modus::Hauptrechner && m_knoten && m_knoten->automat() && m_knoten->automat()->abgeloest();
}

QString Netzbetrieb::abloesungText() const
{
    QStringList andere;
    for (const netz::HauptrechnerInfo &h : abgeloesteHauptrechner())
        andere << QStringLiteral("„%1“ (%2)").arg(h.name, h.adresse);
    if (andere.isEmpty())
        return {};
    return tr("Dieser Rechner hat %1 als Hauptrechner für „%2“ abgelöst, weil die Veranstaltung hier später bereitgestellt wurde. Die Arbeitsplätze "
              "folgen jetzt diesem Rechner.\n\nWurde hier eine ältere Kopie geöffnet, fehlen die neueren Eingaben: Dann hier die Bereitstellung beenden "
              "und am anderen Rechner neu bereitstellen. Ist der Stand hier der richtige, am anderen Rechner die Bereitstellung beenden.")
        .arg(andere.join(QStringLiteral(", ")), veranstaltungName());
}

QString Netzbetrieb::veranstaltungName() const
{
    return m_name.isEmpty() ? m_ziel.name : m_name;
}

int Netzbetrieb::arbeitsplatzAnzahl() const
{
    return m_knoten && m_knoten->dienst() ? static_cast<int>(m_knoten->dienst()->arbeitsplaetze().size()) : 0;
}

QString Netzbetrieb::hauptrechnerName() const
{
    if (m_knoten && m_knoten->automat())
        if (const auto h = m_knoten->automat()->gefolgterHauptrechner())
            return h->name;
    return m_ziel.hauptrechnerName;
}

QString Netzbetrieb::statusText() const
{
    QStringList weitere;
    for (const netz::HauptrechnerInfo &h : weitereHauptrechner())
        weitere << h.name;
    switch (m_modus) {
    case Modus::Aus:
        return tr("Netz: aus");
    case Modus::Hauptrechner:
        if (rolle() == netz::Rolle::Konflikt)
            return tr("Hauptrechner · %1 · KONFLIKT: zweiter Hauptrechner").arg(veranstaltungName());
        if (!weitere.isEmpty())
            return tr("Hauptrechner · %1 · KONFLIKT: auch „%2“ ist Hauptrechner").arg(veranstaltungName(), weitere.join(QStringLiteral("“, „")));
        if (const auto alte = abgeloesteHauptrechner(); !alte.isEmpty()) {
            QStringList namen;
            for (const netz::HauptrechnerInfo &h : alte)
                namen << h.name;
            return tr("Hauptrechner · %1 · ACHTUNG: hat „%2“ abgelöst, Stand prüfen").arg(veranstaltungName(), namen.join(QStringLiteral("“, „")));
        }
    {
        int fremd = 0, fremdKopf = 0;
        for (const netz::Sperre &sp : sperren())
            if (sp.inhaber != m_e.rechnerKennung)
                ++(sp.turnier > 0 ? fremd : fremdKopf);
        QString t = tr("Hauptrechner · %1 · %n Arbeitsplatz/-plätze", nullptr, arbeitsplatzAnzahl()).arg(veranstaltungName());
        if (fremd > 0)
            t += tr(" · %n Turnier(e) an Arbeitsplätzen in Bearbeitung", nullptr, fremd);
        if (fremdKopf > 0)
            t += tr(" · %n Stammdatenbereich(e) an Arbeitsplätzen in Bearbeitung", nullptr, fremdKopf);
        return t;
    }
    case Modus::Arbeitsplatz: {
        const int offen = nichtUebertragen();
        const QString rest = offen > 0 ? tr(" · %n Eingabe(n) nicht übertragen", nullptr, offen) : QString();
        if (rolle() == netz::Rolle::Konflikt)
            return tr("Arbeitsplatz · %1 · KONFLIKT: zwei Hauptrechner").arg(veranstaltungName()) + rest;
        if (ampel() == netz::Ampelfarbe::Rot)
            return tr("Arbeitsplatz · %1 · warten auf Verbindung …").arg(veranstaltungName()) + rest;
        if (!weitere.isEmpty())
            return tr("Arbeitsplatz · %1 · Hauptrechner „%2“ · KONFLIKT: auch „%3“ ist Hauptrechner")
                       .arg(veranstaltungName(), hauptrechnerName(), weitere.join(QStringLiteral("“, „")))
                   + rest;
        return tr("Arbeitsplatz · %1 · Hauptrechner „%2“").arg(veranstaltungName(), hauptrechnerName()) + rest;
    }
    }
    return {};
}

QString Netzbetrieb::konfliktText() const
{
    if (!m_knoten || !m_knoten->nimmtTeil())
        return {};
    QStringList andere;
    if (m_knoten->rolle() == netz::Rolle::Konflikt && m_knoten->automat()) {
        for (const netz::HauptrechnerInfo &h : m_knoten->automat()->andereHauptrechner())
            andere << QStringLiteral("„%1“ (%2)").arg(h.name, h.adresse);
        // Später bereitgestellt gewinnt: Der andere arbeitet weiter, nur dieser Rechner ist überholt.
        if (m_modus == Modus::Hauptrechner && m_knoten->automat()->hoechsteAmtszeit() > m_knoten->automat()->eigeneAmtszeit())
            return tr("„%1“ wurde inzwischen an einem anderen Rechner bereitgestellt: %2. Dort geht es weiter, dieser Rechner nimmt keine Änderungen mehr an.\n\n"
                      "Hier die Bereitstellung beenden. Soll doch dieser Rechner Hauptrechner sein: dort beenden, dann hier neu bereitstellen.")
                .arg(veranstaltungName(), andere.isEmpty() ? tr("ein weiterer Rechner") : andere.join(QStringLiteral(", ")));
        return tr("Für „%1“ sind zwei Hauptrechner aktiv: %2%3. Solange das so ist, nimmt niemand Änderungen an.\n\n"
                  "Auflösen von Hand: an einem der beiden Rechner die Bereitstellung beenden.")
            .arg(veranstaltungName(), andere.isEmpty() ? tr("ein weiterer Rechner") : andere.join(QStringLiteral(", ")),
                 m_modus == Modus::Hauptrechner ? tr(" und dieser Rechner") : QString());
    }
    QString gefolgt;
    if (m_knoten->automat())
        if (const auto h = m_knoten->automat()->gefolgterHauptrechner())
            gefolgt = h->rechner;
    for (const netz::GefundeneVeranstaltung &g : m_knoten->uebersicht().veranstaltungen()) {
        if (g.kennung != m_kennung)
            continue;
        for (const netz::HauptrechnerInfo &h : g.hauptrechner)
            if (h.rechner != m_e.rechnerKennung && h.rechner != gefolgt
                && !(m_modus == Modus::Arbeitsplatz && h.rechner == m_ziel.hauptrechner))
                andere << QStringLiteral("„%1“ (%2)").arg(h.name, h.adresse);
    }
    if (const QString text = abloesungText(); !text.isEmpty())
        return text;
    if (andere.isEmpty())
        return {};
    return tr("Auch %1 kündigt „%2“ als Hauptrechner an. Vermutlich wurde die "
              "Veranstaltungsdatei kopiert und dort ebenfalls bereitgestellt. Zwei Hauptrechner derselben "
              "Veranstaltung dürfen nicht nebeneinander laufen: an dem Rechner die Bereitstellung beenden, der nicht mehr gebraucht wird.")
        .arg(andere.join(QStringLiteral(", ")), veranstaltungName());
}

QList<Netzbetrieb::Rechnerzeile> Netzbetrieb::rechnerliste() const
{
    QList<Rechnerzeile> l;
    if (!m_knoten || m_modus == Modus::Aus)
        return l;
    const quint64 eigenerStand = m_knoten->protokoll() ? m_knoten->protokoll()->position().nummer : 0;
    const QList<netz::HauptrechnerInfo> weitere = weitereHauptrechner();
    const bool konflikt = rolle() == netz::Rolle::Konflikt || !weitere.isEmpty();
    Rechnerzeile ich{m_e.rechnerName + tr(" (dieser Rechner)"),
                     m_modus == Modus::Hauptrechner ? tr("Hauptrechner") : tr("Arbeitsplatz"),
                     weitere.isEmpty() ? netz::ampelText(ampel()) : tr("zweiter Hauptrechner im Netz"), QString::number(eigenerStand), konflikt, m_programm,
                     m_modus == Modus::Arbeitsplatz && !m_programmHR.isEmpty() && m_programmHR != m_programm};
    l.append(ich);
    if (m_modus == Modus::Hauptrechner && m_knoten->dienst()) {
        const QList<netz::Sperre> sp = sperren();
        const Veranstaltung *v = m_quelle ? m_quelle() : nullptr;
        auto titel = [v](const netz::Sperre &s) {
            if (s.turnier <= 0) // Kopf-Ausschnitt (2026-12-21)
                return v ? sperrbereichName(*v, s.bereich) : s.bereich;
            if (v)
                for (const Turnier &t : v->turniere)
                    if (t.id == s.turnier)
                        return QString::fromStdString(t.titel);
            return QStringLiteral("Turnier %1").arg(s.turnier);
        };
        QStringList eigene;
        for (const netz::Sperre &s : sp)
            if (s.inhaber == m_e.rechnerKennung)
                eigene << titel(s);
        if (!eigene.isEmpty())
            l.first().zustand += tr(" · bearbeitet: %1").arg(eigene.join(QStringLiteral(", ")));
        QSet<QString> verbunden;
        for (const QString &r : m_knoten->dienst()->arbeitsplaetze()) {
            verbunden.insert(r);
            QStringList h;
            for (const netz::Sperre &s : sp)
                if (s.inhaber == r)
                    h << titel(s) + (s.haengend ? tr(" (hängt)") : QString());
            // Stand je Arbeitsplatz gibt das Netzmodul nicht heraus.
            const QString programm = m_knoten->dienst()->programmVon(r);
            l.append({m_apNamen.value(r, r), tr("Arbeitsplatz"),
                      h.isEmpty() ? tr("verbunden") : tr("verbunden · bearbeitet: %1").arg(h.join(QStringLiteral(", "))),
                      tr("–"), false, programm, !programm.isEmpty() && programm != m_programm});
        }
        for (const netz::Sperre &s : sp) // Sperre eines getrennten Arbeitsplatzes
            if (s.inhaber != m_e.rechnerKennung && !verbunden.contains(s.inhaber))
                l.append({s.inhaberName, tr("Arbeitsplatz"),
                          s.turnier > 0 ? tr("nicht verbunden · führt weiter: %1").arg(titel(s)) :
                          tr("nicht verbunden · hält: %1 (verfällt nach %2 s)")
                              .arg(titel(s))
                              .arg(m_zeiten.sperreVerfaelltAbMs / 1000),
                          tr("–"), false});
    }
    if (m_modus == Modus::Arbeitsplatz) {
        Rechnerzeile hr{hauptrechnerName().isEmpty() ? m_ziel.adresse : hauptrechnerName(), tr("Hauptrechner"),
                        m_knoten->verbindung() && m_knoten->verbindung()->angemeldet() ? tr("verbunden")
                                                                                         : tr("nicht verbunden"),
                        m_knoten->verbindung() ? QString::number(m_knoten->verbindung()->standHauptrechner()) : tr("–"),
                        konflikt, m_programmHR};
        l.append(hr);
    }
    if (m_knoten->automat())
        for (const netz::HauptrechnerInfo &h : m_knoten->automat()->andereHauptrechner())
            l.append({h.name, tr("weiterer Hauptrechner"), h.adresse, QString::number(h.stand), true});
    for (const netz::HauptrechnerInfo &h : weitere)
        if (std::none_of(l.cbegin(), l.cend(), [&](const Rechnerzeile &z) { return z.name == h.name && z.zustand == h.adresse; }))
            l.append({h.name, tr("weiterer Hauptrechner"), h.adresse, QString::number(h.stand), true});
    return l;
}

void Netzbetrieb::pruefen()
{
    if (m_modus == Modus::Hauptrechner && (!m_sperrenMerkUhr.isValid() || m_sperrenMerkUhr.elapsed() > 600'000)) {
        m_sperrenMerkUhr.start();
        merkeTurniersperren();
    }
    if (!m_knoten)
        return;
    merkeAmtszeiten();
    verbindungVerknuepfen();
    // Ohne Kopplungscode tragen Kopien derselben Veranstaltung denselben Wert;
    // ein Konflikt zweier Hauptrechner ist dann echt und bleibt im Netzmodul
    // stehen. Ist der andere weg (keine Ankündigung mehr), stellt dieser
    // Rechner mit neuer Amtszeit neu bereit, statt gesperrt zu bleiben.
    // Nicht, wenn er abgelöst ist: Der andere wurde später bereitgestellt, und
    // dass er verstummt, kann am Netz liegen. Er arbeitet dann mit dem neueren
    // Stand weiter und würde verdrängt. Ausnahme: beide fast gleichzeitig
    // gestartet, und der andere hat sich ohne Änderungen verabschiedet.
    const netz::Rollenautomat *rollen = m_knoten->automat();
    if (m_modus == Modus::Hauptrechner && m_knoten->rolle() == netz::Rolle::Konflikt && rollen
        && rollen->andereHauptrechner().isEmpty()
        && (!rollen->abgeloest()
            || (rollen->abloesendeVerabschiedet()
                && rollen->hoechsteAmtszeit() - rollen->eigeneAmtszeit() <= kGleichzeitigSekunden))) {
        protokolliere(QStringLiteral("Konflikt beendet: anderer Hauptrechner nicht mehr im Netz – neu bereitgestellt"));
        auto quelle = m_quelle;
        beenden();
        bereitstellen(quelle);
        return;
    }
    if (m_modus == Modus::Arbeitsplatz) {
        if (m_knoten->protokoll() && m_knoten->protokoll()->position() != m_angewandt && !m_anwendeTakt.isActive())
            anwenden(); // auch nach einem Abzug (dafür gibt es kein Signal)
        const bool angemeldet = m_knoten->verbindung() && m_knoten->verbindung()->angemeldet();
        // Hauptrechner unter neuer Adresse/neuem Port (Neustart, DHCP): dorthin
        // verbinden. Verlangt er jetzt einen Code, lehnt er ab -> Codeabfrage.
        if (!angemeldet && m_warAngemeldet)
            for (const Netzziel &z : gefunden())
                if (z.kennung == m_kennung && z.hauptrechner == m_ziel.hauptrechner && !z.nurAnzeige()
                    && (z.adresse != m_ziel.adresse || z.port != m_ziel.port)) {
                    protokolliere(QStringLiteral("Hauptrechner jetzt unter %1:%2 – verbinde dorthin").arg(z.adresse).arg(z.port));
                    Netzziel neu = m_ziel;
                    neu.adresse = z.adresse;
                    neu.port = z.port;
                    neu.fingerabdruck = z.fingerabdruck;
                    // Nur eine andere Adresse desselben Rechners (LAN/WLAN): Das Netzmodul folgt
                    // ihr selbst, und was noch nicht bestätigt ist, bleibt im Ausgang.
                    if (z.port == m_ziel.port && z.fingerabdruck == m_ziel.fingerabdruck) {
                        m_ziel = neu;
                        break;
                    }
                    const QString code = m_apCode;
                    // Neu anmelden wie beim ersten Verbinden (gleicher, getesteter Weg).
                    QTimer::singleShot(0, this, [this, neu, code] {
                        if (m_modus != Modus::Arbeitsplatz)
                            return;
                        m_wechselt = true;
                        beendeTeilnahme(QStringLiteral("Hauptrechner unter neuer Adresse"), true);
                        verbinden(neu, code);
                        m_wechselt = false;
                        emit zustandGeaendert();
                    });
                    break;
                }
        if (!angemeldet && !m_warAngemeldet && !m_nichtErreichbarGemeldet
            && m_seitVerbinden.isValid() && m_seitVerbinden.elapsed() > m_nichtErreichbarMs) {
            m_nichtErreichbarGemeldet = true;
            melde(Fehlerart::NichtErreichbar,
                  tr("Der Hauptrechner „%1“ unter %2:%3 ist nicht erreichbar. Es wird im Hintergrund weiter "
                     "versucht.\n\nPrüfen: beide Rechner im selben Netz, Firewall am Hauptrechner (Port %3/TCP "
                     "erlauben), Adresse richtig.")
                      .arg(m_ziel.hauptrechnerName.isEmpty() ? m_ziel.name : m_ziel.hauptrechnerName, m_ziel.adresse)
                      .arg(m_ziel.port));
        }
    } else if (m_modus == Modus::Hauptrechner && m_ausstehend && rolle() == netz::Rolle::Hauptrechner) {
        sendeStand();
    }
    // Übersicht: nur bei Änderung melden (und neue Einträge protokollieren).
    QStringList sig;
    for (const Netzziel &z : gefunden())
        sig << z.kennung + QLatin1Char('|') + z.hauptrechner + QLatin1Char('|') + z.adresse;
    sig.sort();
    const QString s = sig.join(QLatin1Char(';'));
    if (s != m_uebersichtSignatur) {
        const QStringList vorher = m_uebersichtSignatur.split(QLatin1Char(';'), Qt::SkipEmptyParts);
        for (const Netzziel &z : gefunden())
            if (!vorher.contains(z.kennung + QLatin1Char('|') + z.hauptrechner + QLatin1Char('|') + z.adresse))
                protokolliere(QStringLiteral("Gefunden: „%1“ %2 (%3) bei „%4“ %5:%6")
                                  .arg(z.name, z.datum, z.kennung, z.hauptrechnerName, z.adresse)
                                  .arg(z.port));
        m_uebersichtSignatur = s;
        emit uebersichtGeaendert();
    }
    const QString zs = statusText() + konfliktText() + QString::number(static_cast<int>(ampel()));
    if (zs != m_zustandSignatur) {
        m_zustandSignatur = zs;
        emit zustandGeaendert();
    }
}

} // namespace tz
