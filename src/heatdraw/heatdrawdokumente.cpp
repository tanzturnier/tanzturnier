#include "heatdrawdokumente.h"

#include "heatdrawabbildung.h"
#include "kern/auswertung.h"
#include "kern/beschluss.h"
#include "kern/kombiniert.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"

#include <QCryptographicHash>
#include <QDate>
#include <QDateTime>
#include <QJsonDocument>
#include <QRegularExpression>

#include <algorithm>
#include <functional>

namespace tz {

namespace {

constexpr int kSchritt = 10; // Abstand der Runden in `sequence`, dazwischen liegen Stichrunden

QString q(const std::string &s) { return QString::fromStdString(s).trimmed(); }

// Fehlende Angaben fehlen ganz; zu Langes wird auf die Grenze der Schnittstelle gekürzt.
void setze(QJsonObject &o, const char *feld, const QString &wert, int hoechstens)
{
    if (!wert.isEmpty())
        o[QLatin1String(feld)] = wert.left(hoechstens);
}

void setzeNation(QJsonObject &o, const QString &nation)
{
    static const QRegularExpression muster(QStringLiteral("^[A-Z]{3}$"));
    if (muster.match(nation).hasMatch())
        o["nation"] = nation;
}

// Eine Nummer länger als erlaubt ist keine; gekürzt wäre sie die eines anderen.
bool brauchbareNummer(const QString &n) { return !n.isEmpty() && n.size() <= 32; }

QJsonObject person(const Person &p, bool mitName, bool dtv)
{
    QJsonObject o;
    if (mitName)
        setze(o, "name", (q(p.vorname) + u' ' + q(p.nachname)).trimmed(), 120);
    if (const QString min = q(p.wdsfId); brauchbareNummer(min))
        o["wdsfMin"] = min;
    if (const QString id = q(p.dtvId); dtv && brauchbareNummer(id))
        o["nationalId"] = QJsonObject{{"federation", "DTV"}, {"number", id}};
    return o;
}

// Paar genau zwei, Solo genau eine. Vom Team nur die Kennungen; wer keine hat, den kann niemand beobachten.
QJsonArray personen(const Starter &s, bool dtv)
{
    QJsonArray a;
    if (s.art != StarterArt::Team) {
        a.append(person(s.partner, true, dtv));
        if (s.art == StarterArt::Paar)
            a.append(person(s.partnerin, true, dtv));
        return a;
    }
    for (const Aktiver &x : s.aufstellung)
        if (const QJsonObject p = person(x.person, false, dtv); !p.isEmpty())
            a.append(p);
    if (a.isEmpty())
        a.append(QJsonObject()); // die Schnittstelle verlangt mindestens eine
    return a;
}

const char *meldestand(const Meldung &m, bool disqualifiziert)
{
    if (disqualifiziert)
        return "disqualified";
    if (m.status == Meldestatus::Abgemeldet)
        return "withdrawn";
    switch (m.anwesenheit) {
    case Anwesenheit::Anwesend: return "present";
    case Anwesenheit::FehltEntschuldigt: return "excused";
    case Anwesenheit::FehltUnentschuldigt: return "no_show";
    case Anwesenheit::Offen: break;
    }
    return "registered";
}

QString starterId(int id) { return QStringLiteral("s%1").arg(id); }

void setzePlatz(QJsonObject &o, int von, int bis)
{
    if (von <= 0)
        return;
    o["rank"] = von;
    if (bis > von)
        o["rankTo"] = bis;
}

// Ein Starter in der Runde; alles außer der Kennung steht im Feed erst nach der Freigabe.
QJsonObject rundenstarter(const QJsonObject &z, const Meldung &m, bool endrunde, bool plaetze)
{
    QJsonObject o{{"entryId", starterId(m.starterId)}};
    if (z.contains("irm"))
        o["irm"] = z["irm"];
    if (endrunde || !z.contains("qualified"))
        return o;
    const bool weiter = z["qualified"].toBool();
    o["outcome"] = z["redance"].toBool() ? "redance" : weiter ? "advanced" : "eliminated";
    if (!weiter && !z["redance"].toBool() && plaetze)
        setzePlatz(o, z["rank"].toInt(), z["rankTo"].toInt());
    return o;
}

QDate tagAus(const std::string &iso) { return QDate::fromString(QString::fromStdString(iso), Qt::ISODate); }

// Erster und letzter Tag: wie eingetragen, sonst nach den Turnieren.
std::pair<QDate, QDate> zeitraum(const Veranstaltung &v)
{
    QDate von = tagAus(v.datumVon), bis = tagAus(v.datumBis);
    for (const Turnier &t : v.turniere)
        if (const QDate d = tagAus(t.datum); d.isValid()) {
            if (!von.isValid() || (v.datumVon.empty() && d < von))
                von = d;
            if (v.datumBis.empty() && (!bis.isValid() || d > bis))
                bis = d;
        }
    return {von, bis.isValid() && bis > von ? bis : von};
}

} // namespace

QString heatdrawTurnierId(int id) { return QStringLiteral("t%1").arg(id); }

HeatdrawAbbildung::HeatdrawAbbildung(const Veranstaltung &v, const HeatdrawUmfeld &u, const std::vector<FeedDokument> &feed)
    : m_v(v), m_jetzt(u.jetzt), m_zone(u.zeitzone.toLatin1()), m_plan(berechneZeitplan(v)), m_offizielle(v)
{
    for (const FeedDokument &d : feed)
        m_feed[d.name()] = &d;
}

const FeedDokument *HeatdrawAbbildung::feed(const QString &name) const
{
    const auto it = m_feed.find(name);
    return it == m_feed.end() ? nullptr : it->second;
}

QString HeatdrawAbbildung::flaeche(int id) const { return findeFlaeche(m_v, id) ? QStringLiteral("f%1").arg(id) : QString(); }

QString HeatdrawAbbildung::zeit(const std::string &iso) const
{
    const QDateTime d = QDateTime::fromString(QString::fromStdString(iso), Qt::ISODate);
    if (!d.isValid())
        return {};
    const QDateTime ort(d.date(), QTime(d.time().hour(), d.time().minute()), m_zone); // auf die Minute
    return ort.toOffsetFromUtc(ort.offsetFromUtc()).toString(Qt::ISODate);
}

HeatdrawDokument HeatdrawAbbildung::veranstaltung() const
{
    HeatdrawDokument d;
    const auto [von, bis] = zeitraum(m_v);
    QJsonArray flaechen;
    for (const Flaeche &f : m_v.flaechen) {
        const QString name = q(f.kuerzel);
        QJsonObject o{{"floorId", flaeche(f.id)}, {"name", name.isEmpty() ? QString::number(f.id) : name.left(80)}};
        setze(o, "hall", q(f.halle), 80);
        flaechen.append(o);
    }
    const QString titel = q(m_v.titel);
    d.inhalt = {{"name", titel.isEmpty() ? QStringLiteral("Tanzturnier") : titel.left(200)},
                {"startDate", von.toString(Qt::ISODate)},
                {"endDate", bis.toString(Qt::ISODate)},
                {"timeZone", QString::fromLatin1(m_zone.id())},
                {"floors", flaechen}};
    setze(d.inhalt, "venue", q(m_v.turnierstaette.name), 200);
    setze(d.inhalt, "city", q(m_v.turnierstaette.ort), 120);
    setze(d.inhalt, "organizer", q(m_v.veranstalter.name.empty() ? m_v.ausrichter.name : m_v.veranstalter.name), 200);
    if (const QJsonArray l = m_offizielle.personen(); !l.isEmpty())
        d.inhalt["officials"] = l;
    if (m_v.heatdraw.test) // in jeder Fassung: Fehlt es, hieße das „echt“
        d.inhalt["test"] = true;
    return d;
}

HeatdrawDokument HeatdrawAbbildung::startliste(const Turnier &getanzt, const Turnier &eigenes, const QString &titel) const
{
    QSet<int> disqualifiziert; // erst, wenn es im öffentlichen Gesamtstand steht
    if (const FeedDokument *r = feed(heatdrawTurnierId(getanzt.id) + QStringLiteral(".ranking")))
        for (const auto &z : r->inhalt["results"].toArray())
            if (z.toObject()["irm"] == QStringLiteral("DSQ"))
                disqualifiziert.insert(z.toObject()["number"].toInt());
    const bool verdeckt = startnummernVerdeckt(m_v, getanzt) || startnummernVerdeckt(m_v, eigenes);
    const bool dtv = verbandDesTurniers(eigenes) != Verband::TAF; // dort ist es die Nummer eines anderen Verbands
    std::map<int, QJsonObject> starter;                           // nach Kennung: Die Reihenfolge verrät keine Startnummern
    for (const Meldung &m : getanzt.meldungen) {
        const Starter *s = ursprungDerMeldung(getanzt, m) == eigenes.id ? findeStarter(m_v, m.starterId) : nullptr;
        if (!s || (m.status == Meldestatus::Abgemeldet && starter.count(s->id)))
            continue;
        const QString name = q(anzeigename(*s));
        QJsonObject o{{"entryId", starterId(s->id)},
                      {"kind", s->art == StarterArt::Team ? "team" : s->art == StarterArt::Einzel ? "single" : "couple"},
                      {"displayName", name.isEmpty() ? starterId(s->id) : name.left(200)},
                      {"status", meldestand(m, disqualifiziert.contains(m.startnummer))},
                      {"persons", personen(*s, dtv)}};
        if (m.startnummer > 0 && !verdeckt)
            o["startNumber"] = m.startnummer;
        setze(o, "club", q(s->verein.name), 200);
        setzeNation(o, q(s->verein.nation));
        starter[s->id] = o;
    }
    QJsonArray entries;
    for (const auto &[id, o] : starter)
        entries.append(o);
    const QDate tag = tagAus(eigenes.datum);
    HeatdrawDokument d{HeatdrawDokument::Art::Turnier, QStringLiteral("/competitions/") + heatdrawTurnierId(eigenes.id), titel, {}};
    d.inhalt = {{"title", titel.left(200)},
                {"date", (tag.isValid() ? tag : zeitraum(m_v).first).toString(Qt::ISODate)},
                {"disciplines", QJsonArray::fromStringList(heatdrawDisziplinen(eigenes))},
                {"entries", entries}};
    if (const QJsonArray l = m_offizielle.aufgaben(getanzt); !l.isEmpty())
        d.inhalt["officials"] = l;
    return d;
}

void HeatdrawAbbildung::lege(const Turnier &eigenes, const QString &rundenId, const QString &titel, const QJsonObject &inhalt)
{
    m_runden.insert(heatdrawTurnierId(eigenes.id) + u'/' + rundenId);
    m_l.push_back({HeatdrawDokument::Art::Runde, QStringLiteral("/competitions/%1/rounds/%2").arg(heatdrawTurnierId(eigenes.id), rundenId),
                   titel, inhalt});
}

// Gruppen mit den Nummern von der Fläche. Haben alle Tänze dieselbe Einteilung, steht sie einmal ohne Tanz da.
QJsonArray HeatdrawAbbildung::gruppen(const QJsonObject &feedrunde, const std::vector<HeatdrawTanz> &taenze, const Nummern &nummern,
                                      const QString &flaeche) const
{
    const QJsonArray alle = feedrunde["heats"].toArray();
    QSet<int> dabei;
    for (const auto &z : feedrunde["results"].toArray())
        dabei.insert(z.toObject()["number"].toInt());
    const auto mitglieder = [&](const QJsonArray &gruppe, const QSet<int> &erlaubt) {
        QJsonArray ids;
        for (const auto &nr : gruppe)
            if (const auto it = nummern.find(nr.toInt()); it != nummern.end() && erlaubt.contains(nr.toInt()))
                ids.append(starterId(it->second->starterId));
        return ids;
    };
    bool gleich = true;
    for (const auto &x : alle)
        gleich &= x == alle.first();
    QJsonArray heats;
    for (int d = 0; d < (gleich ? std::min<int>(1, static_cast<int>(alle.size())) : static_cast<int>(alle.size())); ++d) {
        const QJsonArray tanz = alle[d].toArray();
        if (!gleich && d >= static_cast<int>(taenze.size()))
            break;
        for (int g = 0; g < tanz.size(); ++g) {
            const QJsonArray ids = mitglieder(tanz[g].toArray(), dabei);
            if (ids.isEmpty())
                continue; // nur Starter des mitgetanzten Turniers
            QJsonObject o{{"number", g + 1}, {"entryIds", ids}};
            if (!gleich)
                o["dance"] = taenze[static_cast<std::size_t>(d)].code;
            if (!flaeche.isEmpty())
                o["floorId"] = flaeche;
            heats.append(o);
        }
    }
    return heats;
}

// Was gerade getanzt wird, nur wenn das Programm es sicher weiß: Der Tanz hat ein eigenes Startsignal, ist nach seiner
// geplanten Dauer noch nicht vorbei und hat nur eine Gruppe. Welche von mehreren Gruppen tanzt, ist nirgends vermerkt.
std::optional<QJsonObject> HeatdrawAbbildung::laufend(const Turnier &t, int ri, const std::vector<HeatdrawTanz> &taenze) const
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const QDateTime jetzt = QDateTime::fromString(m_jetzt, Qt::ISODate);
    std::string juengster;
    std::optional<QJsonObject> aktuell;
    for (int d = 0; d < static_cast<int>(taenze.size()); ++d) {
        const Zeitplanposition *p = findePosition(m_v.zeitplan, positionDerRunde(m_v, t.id, ri, d));
        if (!p || (taenze.size() > 1 && (p->art != Positionsart::Tanz || p->tanz != d)))
            continue;
        const Istzeit *ist = istzeitDerPosition(m_v, p->id);
        if (!ist || ist->start.empty() || ist->start < juengster)
            continue;
        juengster = ist->start;
        aktuell.reset();
        const Planzeit *plan = m_plan.zeit(p->id);
        const QDateTime start = QDateTime::fromString(QString::fromStdString(ist->start), Qt::ISODate);
        const auto &g = r.auslosung.gruppen;
        const std::size_t tanz = g.size() > 1 ? static_cast<std::size_t>(d) : 0;
        if (ist->ende.empty() && !ist->geschaetzt && plan && jetzt >= start && jetzt < start.addSecs(plan->dauer) && tanz < g.size()
            && g[tanz].size() == 1)
            aktuell = QJsonObject{{"dance", taenze[static_cast<std::size_t>(d)].code}, {"heats", QJsonArray{1}}};
    }
    return aktuell;
}

void HeatdrawAbbildung::runde(const Turnier &getanzt, const Turnier &eigenes, int ri, const Nummern &nummern, const QString &titel)
{
    const FeedDokument *f = feed(QStringLiteral("%1.r%2.round").arg(heatdrawTurnierId(getanzt.id)).arg(ri + 1));
    if (!f)
        return;
    const Runde &r = getanzt.runden[static_cast<std::size_t>(ri)];
    const QJsonObject kopf = f->inhalt["round"].toObject();
    const QString kind = kopf["kind"].toString();
    QJsonArray entries;
    bool mitLaufenden = false;
    const QJsonArray zeilen = f->inhalt["results"].toArray();
    for (const auto &z : zeilen)
        if (const auto it = nummern.find(z.toObject()["number"].toInt()); it != nummern.end()) {
            // Gemeinsam getanzt: Der Platz im Feed ist der gemeinsame, der eigene steht erst mit dem Endergebnis fest.
            entries.append(rundenstarter(z.toObject(), *it->second, kind == QLatin1String("final"), !istKombiniert(m_v, getanzt)));
            mitLaufenden = true;
        }
    if (!zeilen.isEmpty() && !mitLaufenden)
        return; // nur das andere Turnier tanzt diese Runde
    const std::vector<HeatdrawTanz> taenze = heatdrawTaenze(effektiveTaenze(getanzt, r));
    const Zeitplanposition *p = findePosition(m_v.zeitplan, positionDerRunde(m_v, getanzt.id, ri));
    int ort = getanzt.flaecheId;
    for (const Zeitplantag &tag : m_v.zeitplan.tage)
        for (const Zeitplanposition &x : tag.positionen)
            if (p && x.id == p->id && tag.flaecheId)
                ort = tag.flaecheId;
    const QString name = kind == QLatin1String("redance") ? QStringLiteral("Hoffnungsrunde") : q(rundenName(getanzt, ri));
    QJsonObject o{{"status", f->status},
                  {"code", m_codes[getanzt.id][ri]},
                  {"kind", kind},
                  {"sequence", (ri + 1) * kSchritt},
                  {"name", QJsonObject{{"de", name}, {"en", kopf["name"]}}},
                  {"dances", heatdrawTanzliste(taenze)},
                  {"entries", entries},
                  {"heats", gruppen(f->inhalt, taenze, nummern, flaeche(ort))}};
    if (f->status == QLatin1String("live") && !o["heats"].toArray().isEmpty())
        if (const auto x = laufend(getanzt, ri, taenze))
            o["current"] = *x;
    lege(eigenes, QStringLiteral("r%1").arg(ri + 1), titel + QStringLiteral(", ") + name, o);
}

void HeatdrawAbbildung::stichrunde(const Turnier &getanzt, const Turnier &eigenes, int index, const Nummern &nummern, const QString &titel)
{
    const FeedDokument *f = feed(QStringLiteral("%1.s%2.round").arg(heatdrawTurnierId(getanzt.id)).arg(index + 1));
    if (!f)
        return; // öffentlich erst mit dem Endergebnis
    const Stichrunde &s = getanzt.stichrunden[static_cast<std::size_t>(index)];
    QJsonArray entries;
    for (const auto &z : f->inhalt["results"].toArray())
        if (const auto it = nummern.find(z.toObject()["number"].toInt()); it != nummern.end())
            entries.append(rundenstarter(z.toObject(), *it->second, false, false));
    if (entries.isEmpty())
        return;
    const QJsonObject o{{"status", f->status},
                        {"code", QStringLiteral("S%1").arg(index + 1)},
                        {"kind", "danceoff"},
                        {"sequence", (s.nachRunde + 1) * kSchritt + std::min(index, kSchritt - 2) + 1},
                        {"name", QJsonObject{{"de", "Stichrunde"}, {"en", "Dance-off"}}},
                        {"dances", heatdrawTanzliste(heatdrawTaenze(taenzeDerStichrunde(getanzt, s)))},
                        {"entries", entries},
                        {"heats", QJsonArray()}};
    lege(eigenes, QStringLiteral("s%1").arg(index + 1), titel + QStringLiteral(", Stichrunde"), o);
}

// Erst mit dem abgeschlossenen Turnier. Wird es wieder geöffnet, fehlt das Dokument und der Versand zieht es zurück.
void HeatdrawAbbildung::ergebnis(const Turnier &getanzt, const Turnier &eigenes, const Nummern &nummern, const QString &titel)
{
    const FeedDokument *f = feed(heatdrawTurnierId(getanzt.id) + QStringLiteral(".ranking"));
    if (!f || f->status != QLatin1String("official"))
        return;
    std::optional<Gesamtergebnis> gesamt; // nur für Aufstiege durch Beschluss
    QJsonArray entries;
    for (const auto &w : f->inhalt["results"].toArray()) {
        const QJsonObject z = w.toObject();
        const auto it = nummern.find(z["number"].toInt());
        if (it == nummern.end())
            continue;
        const bool eigenerPlatz = z.contains("originRank");
        const int von = z[eigenerPlatz ? "originRank" : "rank"].toInt(), bis = z[eigenerPlatz ? "originRankTo" : "rankTo"].toInt();
        const QString irm = z["irm"].toString();
        QJsonObject o{{"entryId", starterId(it->second->starterId)}};
        if (von > 0 && irm != QLatin1String("DSQ"))
            setzePlatz(o, von, bis);
        else if (!irm.isEmpty())
            o["irm"] = irm;
        else
            continue; // Sichtung: Klasse statt Platz, dafür hat die Schnittstelle kein Feld
        if (it->second->beschluss.erfasst) {
            const Regelwerk &regeln = regelnDesTurniers(m_v, getanzt);
            if (!gesamt)
                gesamt = gesamtergebnisImTurnier(getanzt, regeln);
            if (beschlussWirksam(getanzt, regeln, *gesamt, it->first, beschlussangaben(m_v, getanzt)))
                o["promoted"] = true;
        }
        entries.append(o);
    }
    if (!entries.isEmpty())
        m_l.push_back({HeatdrawDokument::Art::Ergebnis, QStringLiteral("/competitions/%1/result").arg(heatdrawTurnierId(eigenes.id)), titel,
                       QJsonObject{{"status", "official"}, {"entries", entries}}});
}

void HeatdrawAbbildung::turnier(const Turnier &getanzt, const Turnier &eigenes)
{
    const FeedDokument *f = feed(heatdrawTurnierId(getanzt.id) + QStringLiteral(".entries"));
    if (!f)
        return; // ausgefallen
    const QJsonObject wettbewerb = f->inhalt["competition"].toObject();
    QString titel = wettbewerb["title"].toString();
    for (const auto &x : wettbewerb["combinedWith"].toArray())
        if (x.toObject()["code"] == heatdrawTurnierId(eigenes.id))
            titel = x.toObject()["title"].toString();
    titel = titel.trimmed().isEmpty() ? heatdrawTurnierId(eigenes.id) : titel.trimmed();
    Nummern nummern;
    for (const Meldung &m : getanzt.meldungen)
        if (ursprungDerMeldung(getanzt, m) == eigenes.id && m.startnummer > 0 && findeStarter(m_v, m.starterId))
            nummern[m.startnummer] = &m;
    m_l.push_back(startliste(getanzt, eigenes, titel));
    for (int ri = 0; ri < static_cast<int>(getanzt.runden.size()); ++ri)
        runde(getanzt, eigenes, ri, nummern, titel);
    for (int i = 0; i < static_cast<int>(getanzt.stichrunden.size()); ++i)
        stichrunde(getanzt, eigenes, i, nummern, titel);
    ergebnis(getanzt, eigenes, nummern, titel);
}

// Auswahlrunden zählen durch, „R“ Hoffnungsrunde, „F“ Endrunde, „FA“ und „FB“ bei zweien.
static std::map<int, QString> rundencodes(const Turnier &t, const std::function<const FeedDokument *(int)> &feed)
{
    std::map<int, QString> codes;
    int nummer = 0;
    for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
        const FeedDokument *f = feed(ri);
        const QJsonObject kopf = f ? f->inhalt["round"].toObject() : QJsonObject();
        const QString kind = kopf["kind"].toString();
        if (kind == QLatin1String("final")) {
            const int ab = kopf["places"].toArray().first().toInt();
            codes[ri] = ab == 0 ? QStringLiteral("F") : ab == 1 ? QStringLiteral("FA") : QStringLiteral("FB");
        } else {
            codes[ri] = kind == QLatin1String("redance") ? QStringLiteral("R") : QString::number(++nummer);
        }
    }
    return codes;
}

std::vector<HeatdrawDokument> HeatdrawAbbildung::dokumente()
{
    m_l = {veranstaltung()};
    for (const Turnier &t : m_v.turniere) {
        if (fuehrendesTurnier(m_v, t))
            continue;
        m_codes[t.id] = rundencodes(t, [&](int ri) { return feed(QStringLiteral("%1.r%2.round").arg(heatdrawTurnierId(t.id)).arg(ri + 1)); });
        turnier(t, t);
        for (const Turnier *p : partnerturniere(m_v, t))
            turnier(t, *p);
    }
    if (auto z = zeitplan())
        m_l.push_back(std::move(*z));
    return std::move(m_l);
}

QByteArray heatdrawPruefsumme(const QJsonObject &inhalt)
{
    return QCryptographicHash::hash(QJsonDocument(inhalt).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256).toHex();
}

HeatdrawSatz heatdrawDokumente(const Veranstaltung &alleStarter, const HeatdrawUmfeld &umfeld)
{
    HeatdrawSatz satz;
    if (!zeitraum(alleStarter).first.isValid())
        satz.hindernis = HeatdrawHindernis::OhneDatum;
    else if (!QTimeZone(umfeld.zeitzone.toLatin1()).isValid())
        satz.hindernis = HeatdrawHindernis::OhneZeitzone;
    if (satz.hindernis != HeatdrawHindernis::Keins)
        return satz;
    FeedOptionen o;
    o.einzelwertungen = false;
    const std::vector<FeedDokument> feed = feedDokumente(alleStarter, o);
    const OeffentlicheFassung fassung(alleStarter);
    satz.dokumente = HeatdrawAbbildung(fassung.v(), umfeld, feed).dokumente();
    for (HeatdrawDokument &d : satz.dokumente)
        d.pruefsumme = heatdrawPruefsumme(d.inhalt);
    return satz;
}

} // namespace tz
