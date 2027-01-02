#include "netzteile.h"

#include "netzbetrieb.h" // Netzbetrieb::tr

#include "daten/speicher.h"
#include "kern/ablaufdefinition.h"
#include "kern/errechnetekombination.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/startgeld.h"
#include "kern/startnummern.h"
#include "kern/zeitplan.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUuid>

#include <algorithm>

namespace tz {

namespace netzteile {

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

std::optional<Turnier> turnierAus(const QJsonObject &teil, QString *fehler)
{
    const QJsonObject doc{{QStringLiteral("format"), kFormatVersion},
                          {QStringLiteral("turniere"), QJsonArray{teil}}};
    Veranstaltung v;
    if (teil.isEmpty() || !ausJson(doc, v, fehler) || v.turniere.size() != 1)
        return std::nullopt;
    return v.turniere.front();
}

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
static constexpr const char *kBereichStartgeld = "startgeld:";
static constexpr const char *kBereichCheckin = "checkin:";

QString turnierBereich(int id) { return QStringLiteral("turnier:%1").arg(id); }

QString startgeldBereich(int starterId) { return QLatin1String(kBereichStartgeld) + QString::number(starterId); }

bool istStartgeldBereich(const QString &b) { return b.startsWith(QLatin1String(kBereichStartgeld)); }

QString checkinBereich(const Checkinbuchung &b)
{
    return QLatin1String(kBereichCheckin)
           + (b.wertungsrichterId > 0 ? QStringLiteral("w%1").arg(b.wertungsrichterId) : QStringLiteral("s%1").arg(b.starterId));
}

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

} // namespace netzteile

using namespace netzteile;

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

static bool fehlschlag(QString &fehler, const QString &text)
{
    fehler = text;
    return false;
}

// Gelöscht wird nichts, woran gerade ein anderer Rechner arbeitet.
static bool pruefeLoeschen(const Veranstaltung &v, const Turnier &t, const QSet<int> &gesperrt, QString &fehler)
{
    if (gesperrt.contains(t.id))
        return fehlschlag(fehler, Netzbetrieb::tr("„%1“ wird gerade an einem anderen Rechner bearbeitet und kann nicht "
                                          "gelöscht werden.")
                              .arg(QString::fromStdString(t.titel)));
    // Gemeinsam getanzt: Das Löschen ändert auch das führende Turnier bzw. die Partner.
    std::vector<const Turnier *> mit = partnerturniere(v, t);
    if (const Turnier *f = fuehrendesTurnier(v, t))
        mit.push_back(f);
    for (const Turnier *p : mit)
        if (gesperrt.contains(p->id))
            return fehlschlag(fehler, Netzbetrieb::tr("„%1“ tanzt gemeinsam mit „%2“, und das wird gerade an einem anderen Rechner "
                                              "bearbeitet. Gelöscht werden kann es erst danach.")
                                  .arg(QString::fromStdString(t.titel), QString::fromStdString(p->titel)));
    return true;
}

static void haengeUnbekannteAn(const Veranstaltung &v, const QJsonObject &teil, QList<int> &reihe, QSet<int> &drin)
{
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
}

static bool wendeTurnierlisteAn(Veranstaltung &v, const QJsonObject &teil, const QSet<int> &gesperrt, QString &fehler)
{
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
            return fehlschlag(fehler, Netzbetrieb::tr("Turnierliste ungültig (Turnier %1)").arg(id));
        drin.insert(id);
        reihe.append(id);
        if (finde(id))
            continue;
        QString f;
        const auto t = turnierAus(neu.value(QString::number(id)).toObject(), &f);
        if (!t || t->id != id)
            return fehlschlag(fehler, Netzbetrieb::tr("Neues Turnier %1 nicht lesbar%2").arg(id).arg(f.isEmpty() ? QString() : QStringLiteral(": ") + f));
        neue.push_back(*t);
    }
    haengeUnbekannteAn(v, teil, reihe, drin);
    QList<int> weg;
    for (const Turnier &t : v.turniere) {
        if (drin.contains(t.id))
            continue;
        weg.append(t.id);
        if (!pruefeLoeschen(v, t, gesperrt, fehler))
            return false;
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

static void uebernimmFlaechen(Veranstaltung &v, const std::vector<Flaeche> &neu, const QSet<int> &gesperrt)
{
    QSet<int> bleibt;
    for (const Flaeche &fl : neu)
        bleibt.insert(fl.id);
    for (Turnier &t : v.turniere)
        if (t.flaecheId != 0 && !bleibt.contains(t.flaecheId) && !gesperrt.contains(t.id))
            t.flaecheId = 0; // wie entferneFlaeche
    for (const Flaeche &fl : v.flaechen)
        if (!bleibt.contains(fl.id))
            entferneFlaecheAusZeitplan(v, fl.id);
    v.flaechen = neu;
}

static bool wendeStammdatenAn(Veranstaltung &v, const QString &bereich, const QJsonObject &teil, const QSet<int> &gesperrt, QString &fehler)
{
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
        return fehlschlag(fehler, f.isEmpty() ? Netzbetrieb::tr("Ausschnitt nicht lesbar") : f);
    if (bereich == kSperreFlaechen) {
        uebernimmFlaechen(v, x.flaechen, gesperrt);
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

bool wendeKopfteilAn(Veranstaltung &v, const QString &bereich, const QJsonObject &teil, const QSet<int> &gesperrt,
                     QString *fehler)
{
    QString f;
    bool ok = false;
    if (bereich == kSperreVeranstaltung || bereich == kSperreFlaechen)
        ok = wendeStammdatenAn(v, bereich, teil, gesperrt, f);
    else if (bereich == kSperreTurniere)
        ok = wendeTurnierlisteAn(v, teil, gesperrt, f);
    else
        f = Netzbetrieb::tr("Unbekannter Bereich „%1“").arg(bereich);
    if (!ok && fehler)
        *fehler = f;
    return ok;
}

} // namespace tz
