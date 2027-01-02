#include "netzvergleich.h"

#include "netzteile.h"

#include "daten/speicher.h"
#include "kern/checkin.h"
#include "kern/kombiniert.h"
#include "kern/startgeld.h"
#include "kern/startbuchpunkte.h"
#include "kern/stammdaten.h"
#include "kern/startnummern.h"

#include <algorithm>
#include <array>
#include <optional>

namespace tz {

using namespace netzteile;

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

QString vergleichssumme(const QJsonObject &teil) { return kurzsumme(ohneAnwesenheit(teil)); }

static QSet<int> gemeldeteStarter(const QJsonObject &teil)
{
    QSet<int> l;
    for (const QJsonValue &m : teil.value(QStringLiteral("meldungen")).toArray())
        l.insert(m.toObject().value(QStringLiteral("starter")).toInt());
    return l;
}

// Fehlt am Hauptrechner nur, was der Check-in einträgt (Anwesenheit, Nachmeldungen)?
static bool nurCheckinFehlt(QJsonObject hier, const QJsonObject &dort)
{
    const QSet<int> gemeldet = gemeldeteStarter(dort);
    QJsonArray l;
    for (const QJsonValue &m : hier.value(QStringLiteral("meldungen")).toArray())
        if (gemeldet.contains(m.toObject().value(QStringLiteral("starter")).toInt()))
            l.append(m);
    hier.insert(QStringLiteral("meldungen"), l);
    return vergleichssumme(hier) == vergleichssumme(dort);
}

// --- Empfangsverlauf ----------------------------------------------------------

QJsonArray Empfangsverlauf::starterMit(const QSet<int> &ids) const
{
    QJsonArray l;
    for (const QJsonValue &w : m_starter)
        if (ids.contains(w.toObject().value(QStringLiteral("id")).toInt()))
            l.append(w);
    return l;
}

// Was am Hauptrechner oder an einem anderen Platz geführt wurde, merkt sich `bestaetigt/` nicht. Nach dem Wechsel auf eine alte
// Kopie wüsste sonst niemand, dass dieser Arbeitsplatz schon weiter war. Was der Check-in einträgt, zählt nicht mit, das
// meldet vergleicheCheckins().
QList<Empfangsverlauf::Aelter> Empfangsverlauf::vergleiche(const Stand &s, const std::function<bool(int)> &gefuehrt)
{
    QList<Aelter> aelter;
    QList<int> bekannt = m_turniere.keys();
    std::sort(bekannt.begin(), bekannt.end());
    for (int id : std::as_const(bekannt)) {
        Empfangen &e = m_turniere[id];
        const QJsonObject heute = s.teile.value(id);
        if (heute == e.teil)
            continue;
        const QString summe = heute.isEmpty() ? QString() : vergleichssumme(heute), zuletzt = vergleichssumme(e.teil);
        if (summe == zuletzt || nurCheckinFehlt(e.teil, heute))
            continue;
        const qsizetype stelle = e.verlauf.indexOf(summe);
        const auto bisher = fortschritt(e.teil), jetztDort = fortschritt(heute);
        const bool zurueck = heute.isEmpty() ? bisher[0] > 0 : bisher > jetztDort || (stelle >= 0 && bisher == jetztDort);
        if (!zurueck)
            continue;
        if (!gefuehrt(id))
            aelter.append({id, e.teil, starterMit(gemeldeteStarter(e.teil)), e.verlauf + QStringList{zuletzt}});
        // Geht es danach zum neueren Stand zurück, ist nichts zu melden.
        e.verlauf = stelle >= 0 ? e.verlauf.first(stelle) : QStringList();
        e.teil = heute;
    }
    vermisseZahlungen(s.kopf.value(QStringLiteral("zahlungen")).toArray());
    return aelter;
}

// Zahlungen werden nie gelöscht, nur zurückgenommen. vergleicheZahlungen() entscheidet, was davon fehlt.
void Empfangsverlauf::vermisseZahlungen(const QJsonArray &heute)
{
    if (heute == m_zahlungen)
        return;
    QSet<QString> da;
    for (const QJsonValue &w : heute)
        da.insert(w.toObject().value(QStringLiteral("kennung")).toString());
    for (const QJsonValue &w : std::as_const(m_zahlungen))
        if (const QJsonObject z = w.toObject(); !da.contains(z.value(QStringLiteral("kennung")).toString()))
            m_zahlungenVermisst.append({{QStringLiteral("zahlung"), z}, {QStringLiteral("starter"), starterMit({z.value(QStringLiteral("starter")).toInt()})}});
}

// Bei bestehender Bereitstellung ist jede Änderung gewollt, auch eine zurückgenommene Runde.
QList<Empfangsverlauf::Aelter> Empfangsverlauf::merke(const QString &veranstaltung, const QString &bereitstellung, const Stand &s,
                                                      const QList<int> &geaendert, bool voll, const std::function<bool(int)> &gefuehrt)
{
    if (m_veranstaltung != veranstaltung) {
        vergiss();
        m_veranstaltung = veranstaltung;
    }
    QList<Aelter> aelter;
    if (voll && !m_bereitstellung.isEmpty() && m_bereitstellung != bereitstellung)
        aelter = vergleiche(s, gefuehrt);
    m_bereitstellung = bereitstellung;
    m_starter = s.kopf.value(QStringLiteral("starter")).toArray();
    m_zahlungen = s.kopf.value(QStringLiteral("zahlungen")).toArray();
    m_turniere.removeIf([&s](const QHash<int, Empfangen>::iterator &x) { return !s.teile.contains(x.key()); });
    const QList<int> ids = voll ? s.teile.keys() : geaendert;
    for (int id : ids) {
        const QJsonObject teil = s.teile.value(id);
        Empfangen &e = m_turniere[id];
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

void Empfangsverlauf::vergiss()
{
    *this = {};
}

// --- Merklisten ---------------------------------------------------------------

static quint64 zahl(const QJsonObject &o, const char *feld) { return o.value(QLatin1String(feld)).toString().toULongLong(); }

bool Vergleichsstand::hierBestaetigt(const QJsonObject &gemerkt) const
{
    const QString b = gemerkt.value(QStringLiteral("bereitstellung")).toString();
    return !b.isEmpty() && b == bereitstellung;
}

bool Vergleichsstand::schonEnthalten(const QJsonObject &gemerkt, const char *liste) const
{
    using Nummer = std::pair<quint64, quint64>; // Amtszeit, Auftrag: Nach einem Neustart zählen die Aufträge wieder von vorn
    const QStringList l = netzstand.value(QLatin1String(liste)).toObject().value(rechner).toString().split(u'/');
    const Nummer hatte = l.size() == 2 ? Nummer(l[0].toULongLong(), l[1].toULongLong()) : Nummer(0, 0);
    const Nummer nr(zahl(gemerkt, "amtszeit"), zahl(gemerkt, "auftrag"));
    const quint64 gesehen = zahl(gemerkt, "gesehen");
    return (nr.first > 0 && nr <= hatte) || (gesehen > 0 && (gesehen == amtszeit || gesehen <= zahl(netzstand, kNetzVorher)));
}

namespace {

struct GemerkterCheckin {
    QJsonObject o;
    Checkinbuchung b;
    bool enthalten = false;
};

QString stelle(const Checkinbuchung &b, const Checkinbuchung::Eintrag &e)
{
    return QStringLiteral("s%1|%2|%3").arg(b.starterId).arg(e.turnierId).arg(e.nachmeldung || e.ruecknahme ? 1 : 0);
}
QString stelle(const Checkinbuchung &b) { return QStringLiteral("w%1|%2").arg(b.wertungsrichterId).arg(QString::fromStdString(b.tag)); }
QString stelle(const Checkinbuchung &b, const Startbuchstand &x)
{
    return QStringLiteral("b%1|%2|%3").arg(b.starterId).arg(QString::fromStdString(x.turnierart), QString::fromStdString(x.startgruppe));
}

// Nur die letzte Buchung eines Starters je Turnier gilt; eine Nachmeldung bleibt daneben nötig. Nachmeldung und Rücknahme
// überholen einander, und mit der Rücknahme ist auch der Check-in davor hinfällig.
QHash<QString, std::size_t> letzteBuchungen(const std::vector<GemerkterCheckin> &alle)
{
    QHash<QString, std::size_t> letzte;
    for (std::size_t i = 0; i < alle.size(); ++i) {
        const Checkinbuchung &b = alle[i].b;
        if (b.wertungsrichterId > 0)
            letzte.insert(stelle(b), i);
        for (const Checkinbuchung::Eintrag &e : b.eintraege) {
            letzte.insert(stelle(b, e), i);
            if (e.ruecknahme)
                letzte.insert(stelle(b, Checkinbuchung::Eintrag{e.turnierId}), i);
        }
        for (const Startbuchstand &x : b.startbuch)
            letzte.insert(stelle(b, x), i);
    }
    return letzte;
}

bool eintragFehlt(const Veranstaltung &v, int starterId, const Checkinbuchung::Eintrag &e)
{
    const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.id == e.turnierId; });
    const Meldung *m = t == v.turniere.end() ? nullptr : meldungVon(*t, starterId);
    if (!m && t != v.turniere.end()) // kombiniert: steht im führenden Turnier
        m = meldungZu(v, *t, starterId);
    if (e.ruecknahme)
        return m && m->status != Meldestatus::Abgemeldet;
    return !m || m->status == Meldestatus::Abgemeldet || (!e.nachmeldung && m->anwesenheit != e.neu);
}

enum class Befund { Da, Ueberholt, Fehlt };

// Kürzt die Einträge von `b` auf die, die noch gelten, wenn etwas davon fehlt.
Befund pruefeBuchung(const Veranstaltung &v, Checkinbuchung &b, const std::function<bool(const QString &)> &istLetzte)
{
    if (b.wertungsrichterId > 0) {
        if (!istLetzte(stelle(b)))
            return Befund::Ueberholt;
        return wrAnwesenheit(v, b.wertungsrichterId, b.tag) != b.wrNeu ? Befund::Fehlt : Befund::Da;
    }
    bool fehlt = false;
    std::vector<Checkinbuchung::Eintrag> gelten;
    for (const Checkinbuchung::Eintrag &e : b.eintraege) {
        if (!istLetzte(stelle(b, e)))
            continue;
        gelten.push_back(e);
        fehlt = fehlt || eintragFehlt(v, b.starterId, e);
    }
    bool ueberholt = gelten.empty();
    const Starter *s = findeStarter(v, b.starterId);
    for (const Startbuchstand &x : b.startbuch)
        if (istLetzte(stelle(b, x))) {
            ueberholt = false;
            fehlt = fehlt || !s || !startbuchUnveraendert(*s, x, x);
        }
    if (fehlt && !gelten.empty())
        b.eintraege = gelten;
    return fehlt ? Befund::Fehlt : ueberholt ? Befund::Ueberholt : Befund::Da;
}

} // namespace

Checkinvergleich vergleicheCheckins(const QList<QJsonObject> &gemerkt, const Vergleichsstand &s)
{
    std::vector<GemerkterCheckin> alle;
    for (const QJsonObject &o : gemerkt) {
        GemerkterCheckin g{o, {}, false};
        if (!checkinbuchungAusJson(o.value(QStringLiteral("buchung")).toObject(), g.b))
            continue;
        g.enthalten = zahl(o, "amtszeit") == s.amtszeit || s.schonEnthalten(o, kNetzCheckins);
        alle.push_back(std::move(g));
    }
    const QHash<QString, std::size_t> letzte = letzteBuchungen(alle);
    Checkinvergleich erg;
    QSet<int> genannt;
    for (std::size_t i = 0; i < alle.size(); ++i) {
        GemerkterCheckin &g = alle[i];
        if (g.enthalten) {
            erg.bleiben << g.o;
            continue;
        }
        const Befund befund = pruefeBuchung(s.dort, g.b, [&](const QString &st) { return letzte.value(st) == i; });
        if (befund == Befund::Fehlt) {
            erg.fehlend.append(checkinbuchungNachJson(g.b));
            if (const QJsonValue st = g.o.value(QStringLiteral("starter")); st.isObject() && !genannt.contains(g.b.starterId)) {
                genannt.insert(g.b.starterId);
                erg.starter.append(st);
            }
        } else if (befund == Befund::Da) {
            g.o.insert(QStringLiteral("gesehen"), QString::number(s.amtszeit));
            erg.bleiben << g.o;
        }
    }
    return erg;
}

Zahlungsvergleich vergleicheZahlungen(const QList<QJsonObject> &gemerkt, const QList<QJsonObject> &vermisst, const QSet<QString> &inPruefliste,
                                      const Vergleichsstand &s)
{
    struct Gemerkt {
        QJsonObject o;
        Zahlung z;
        bool eigene;
    };
    Zahlungsvergleich erg;
    QList<Gemerkt> fehlend;
    QSet<QString> kennungen, zurueckgenommen;
    const auto pruefe = [&](const QJsonObject &o, bool eigene) {
        Zahlung z;
        if (!zahlungAusJson(o.value(QStringLiteral("zahlung")).toObject(), z) || kennungen.contains(QString::fromStdString(z.kennung)))
            return;
        kennungen.insert(QString::fromStdString(z.kennung));
        if (!findeZahlung(s.dort, z.kennung) && !(eigene && s.hierBestaetigt(o)))
            fehlend.append({o, z, eigene});
        else if (eigene)
            erg.bleiben << o;
    };
    for (const QJsonObject &o : gemerkt)
        pruefe(o, true);
    for (const QJsonObject &o : vermisst)
        pruefe(o, false);
    std::vector<Zahlung> ohne;
    for (const Gemerkt &g : std::as_const(fehlend))
        ohne.push_back(g.z);
    for (const std::string &k : nichtNachzutragen(ohne, s.dort))
        zurueckgenommen << QString::fromStdString(k);
    QSet<int> genannt;
    for (const Gemerkt &g : std::as_const(fehlend)) {
        const QString kennung = QString::fromStdString(g.z.kennung);
        if (zurueckgenommen.contains(kennung)) { // hebt sich auf oder ginge allein nicht zu buchen
            if (g.eigene)
                erg.bleiben << g.o;
            continue;
        }
        if (inPruefliste.contains(kennung))
            continue;
        erg.eigene += g.eigene;
        erg.fehlend.append(zahlungNachJson(g.z));
        const QJsonArray starter = g.o.value(QStringLiteral("starter")).toArray();
        if (!starter.isEmpty() && !genannt.contains(g.z.starterId)) {
            genannt.insert(g.z.starterId);
            erg.starter.append(starter.first());
        }
    }
    return erg;
}

Turnierlistenvergleich vergleicheTurnierliste(const QList<QJsonObject> &gemerkt, const Vergleichsstand &s)
{
    const QJsonObject staende = s.netzstand.value(QStringLiteral("staende")).toObject();
    const std::vector<Turnier> &dort = s.dort.turniere;
    Turnierlistenvergleich erg;
    QJsonArray ids;
    for (const QJsonObject &o : gemerkt) {
        const QJsonObject t = o.value(QStringLiteral("turnier")).toObject();
        const QString id = QString::number(t.value(QStringLiteral("id")).toInt());
        const auto da = std::find_if(dort.begin(), dort.end(), [&](const Turnier &x) { return QString::number(x.id) == id; });
        if (staende.value(id).toObject().contains(s.rechner) || s.hierBestaetigt(o)
            || (da != dort.end() && QString::fromStdString(da->titel) == t.value(QStringLiteral("titel")).toString())) {
            erg.bleiben << o;
            continue;
        }
        if (!erg.neu.contains(id)) {
            ids.append(id.toInt());
            erg.titel << t.value(QStringLiteral("titel")).toString();
        }
        erg.neu.insert(id, t);
    }
    // Wie ein gesicherter Ausschnitt der Turnierliste: hinter die heutigen Turniere, gelöscht wird nichts.
    for (const Turnier &t : dort)
        if (!erg.neu.contains(QString::number(t.id)))
            erg.reihe.append(t.id);
    for (const QJsonValue &w : std::as_const(ids))
        erg.reihe.append(w);
    return erg;
}

} // namespace tz
