#include "zeitplanablage.h"

#include "kern/kombiniert.h"
#include "kern/stammdaten.h"

#include <tuple>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }

// Flächen je Turnier im Plan.
std::map<int, std::set<int>> flaechenVon(const Zeitplan &z)
{
    std::map<int, std::set<int>> l;
    for (const Zeitplantag &t : z.tage)
        for (const Zeitplanposition &p : t.positionen)
            if (p.art != Positionsart::FreierBlock)
                l[p.turnierId].insert(t.flaecheId);
    return l;
}
} // namespace

QList<int> idsAusNutzlast(const QByteArray &nutzlast)
{
    QList<int> ids;
    if (nutzlast.startsWith("p:"))
        for (const QByteArray &x : nutzlast.mid(2).split(','))
            ids << x.toInt();
    return ids;
}

QByteArray nutzlastAus(const QList<int> &ids)
{
    QByteArrayList l;
    for (int id : ids)
        l << QByteArray::number(id);
    return "p:" + l.join(',');
}

void entferneVerwaistes(Veranstaltung &v)
{
    std::set<int> turniere, flaechen;
    for (const Zeitplantag &t : v.zeitplan.tage) {
        flaechen.insert(t.flaecheId);
        for (const Zeitplanposition &p : t.positionen)
            if (p.art != Positionsart::FreierBlock)
                turniere.insert(p.turnierId);
    }
    for (int id : turniere)
        if (!findeTurnierMitId(v, id))
            entferneTurnierAusZeitplan(v, id);
    for (int id : flaechen)
        if (id != 0 && !findeFlaeche(v, id))
            entferneFlaecheAusZeitplan(v, id);
}

std::optional<QList<int>> planeTurnierVor(Veranstaltung &v, int turnierId, const std::string &tag, Planstelle wo)
{
    const Zeitplan alt = v.zeitplan;
    const int ab = naechstePositionId(v.zeitplan);
    if (!planeTurnierEin(v, turnierId, tag, wo.flaecheId))
        return std::nullopt;
    QList<int> neu;
    for (int id = ab; id < naechstePositionId(v.zeitplan); ++id)
        neu << id;
    if (wo.vorId != 0 && !verschiebePositionen(v, {neu.begin(), neu.end()}, tag, wo.flaecheId, wo.vorId)) {
        v.zeitplan = alt;
        return std::nullopt;
    }
    return neu;
}

int planeAlleTurniereEin(Veranstaltung &v)
{
    std::vector<const Turnier *> l;
    for (const Turnier &t : v.turniere)
        if (!t.datum.empty() && t.ablauf.zustand != Ablaufzustand::Abgeschlossen)
            l.push_back(&t);
    // Ohne Uhrzeit hinten: Die Uhrzeit des ersten wird Beginn des Tages.
    std::stable_sort(l.begin(), l.end(), [](const Turnier *a, const Turnier *b) {
        return std::tuple(a->datum, a->uhrzeit.empty(), a->uhrzeit) < std::tuple(b->datum, b->uhrzeit.empty(), b->uhrzeit);
    });
    int n = 0;
    for (const Turnier *t : l)
        n += planeTurnierEin(v, t->id, t->datum, t->flaecheId);
    return n;
}

bool ersetzePosition(Zeitplan &z, const Zeitplanposition &neu)
{
    Zeitplanposition *x = findePosition(z, neu.id);
    if (!x)
        return false;
    *x = neu;
    // Gruppen und Paare je Gruppe gelten für die Runde, also für alle ihre Tanzblöcke.
    if (neu.art == Positionsart::Tanz)
        for (Zeitplantag &t : z.tage)
            for (Zeitplanposition &y : t.positionen)
                if (y.art == Positionsart::Tanz && y.turnierId == neu.turnierId && y.runde == neu.runde) {
                    y.gruppen = neu.gruppen;
                    y.paareJeGruppe = neu.paareJeGruppe;
                }
    return true;
}

QString Zeitplanablage::dahinterFest() const { return tr("Dahinter hat schon etwas begonnen."); }

std::optional<Veranstaltung> Zeitplanablage::probe(const QByteArray &nutzlast, Planstelle wo, bool ganzesTurnier, QString *grund) const
{
    if (m_t.tag().isEmpty()) {
        *grund = tr("Kein Tag gewählt.");
        return std::nullopt;
    }
    Veranstaltung v = m_t.veranstaltung();
    const QList<QByteArray> teile = nutzlast.split(':');
    const QByteArray art = teile.value(0);
    QString hindernis = art == "p"   ? verschiebe(v, idsAusNutzlast(nutzlast), wo, ganzesTurnier)
                        : art == "t" ? planeEin(v, teile.value(1).toInt(), wo)
                                     : fuegeEin(v, teile, wo);
    if (hindernis.isEmpty())
        if (const auto x = neuerVerstoss(m_t.veranstaltung(), v))
            hindernis = m_t.verstossText(*x);
    if (hindernis.isEmpty())
        return v;
    *grund = hindernis;
    return std::nullopt;
}

QString Zeitplanablage::verschiebe(Veranstaltung &v, QList<int> ids, Planstelle wo, bool ganzesTurnier) const
{
    std::vector<int> l(ids.begin(), ids.end());
    if (const int turnierId = ganzesTurnier ? teilweiseGewaehlt(ids, wo.flaecheId) : 0) {
        l = positionenMitPausen(v.zeitplan, turnierId);
        for (int id : ids) // mitgewählte freie Blöcke
            if (std::find(l.begin(), l.end(), id) == l.end())
                l.push_back(id);
    }
    if (std::any_of(l.begin(), l.end(), [&](int id) { return istFest(v, id); }))
        return tr("Begonnene Blöcke lassen sich nicht verschieben.");
    return verschiebePositionen(v, l, tag(), wo.flaecheId, wo.vorId) ? QString() : dahinterFest();
}

QString Zeitplanablage::planeEin(Veranstaltung &v, int turnierId, Planstelle wo) const
{
    const int ab = naechstePositionId(v.zeitplan);
    if (!planeTurnierEin(v, turnierId, tag(), wo.flaecheId))
        return tr("Das Turnier ist schon eingeplant oder hat keine Runden.");
    std::vector<int> l;
    for (int id = ab; id < naechstePositionId(v.zeitplan); ++id)
        l.push_back(id);
    return verschiebePositionen(v, l, tag(), wo.flaecheId, wo.vorId) ? QString() : dahinterFest();
}

// Einzelne Runde "r:<turnier>:<kennung>" oder freier Block "b:<minuten>:<titel>".
QString Zeitplanablage::fuegeEin(Veranstaltung &v, const QList<QByteArray> &teile, Planstelle wo) const
{
    Zeitplanposition p;
    if (teile.value(0) == "r") {
        const int turnierId = teile.value(1).toInt();
        const std::string runde = teile.value(2).toStdString();
        const auto offen = positionenDesTurniers(v, turnierId);
        const auto it = std::find_if(offen.begin(), offen.end(), [&](const Zeitplanposition &x) { return x.runde == runde; });
        if (it == offen.end())
            return tr("Die Runde ist schon eingeplant.");
        p = *it;
    } else if (teile.value(0) == "b") {
        p.art = Positionsart::FreierBlock;
        p.dauer = teile.value(1).toInt() * 60;
        p.titel = teile.mid(2).join(':').toStdString();
        p.startetVonSelbst = p.endetVonSelbst = p.titel == "Pause";
    } else {
        return tr("Unbekannter Inhalt.");
    }
    return fuegePositionEin(v, p, tag(), wo.flaecheId, wo.vorId) == 0 ? dahinterFest() : QString();
}

QString Zeitplanablage::hindernis(const QByteArray &nutzlast, Planstelle wo) const
{
    QString grund, zweiter;
    if (probe(nutzlast, wo, false, &grund))
        return {};
    // Vielleicht geht es mit dem ganzen Turnier; gefragt wird beim Ablegen.
    if (nutzlast.startsWith("p:") && probe(nutzlast, wo, true, &zweiter))
        return {};
    return grund;
}

int Zeitplanablage::teilweiseGewaehlt(const QList<int> &ids, int flaecheId) const
{
    const auto &tage = m_t.veranstaltung().zeitplan.tage;
    int turnier = 0;
    bool wechselt = false;
    for (const Zeitplantag &t : tage)
        for (const Zeitplanposition &p : t.positionen)
            if (ids.contains(p.id) && p.art != Positionsart::FreierBlock) {
                if (turnier != 0 && turnier != p.turnierId)
                    return 0; // mehrere Turniere: es gilt die Auswahl
                turnier = p.turnierId;
                wechselt = wechselt || t.flaecheId != flaecheId || qs(t.tag) != m_t.tag();
            }
    if (!wechselt)
        return 0;
    const bool fehltEtwas = std::any_of(tage.begin(), tage.end(), [&](const Zeitplantag &t) {
        return std::any_of(t.positionen.begin(), t.positionen.end(), [&](const Zeitplanposition &p) {
            return p.art != Positionsart::FreierBlock && p.turnierId == turnier && !ids.contains(p.id);
        });
    });
    return fehltEtwas ? turnier : 0;
}

Saalwechsel Zeitplanablage::saalwechsel(const Zeitplan &neu, const std::function<QString(int)> &bearbeitetVon) const
{
    const Veranstaltung &v = m_t.veranstaltung();
    const auto vorher = flaechenVon(v.zeitplan);
    Saalwechsel w;
    for (const auto &[id, flaechen] : flaechenVon(neu)) {
        const auto alt = vorher.find(id);
        const int ziel = *flaechen.begin();
        if (flaechen.size() != 1 || ziel == 0 || (alt != vorher.end() && alt->second == flaechen))
            continue; // läuft in mehreren Sälen oder bleibt, wo es war
        const Turnier *t = findeTurnierMitId(v, id);
        if (!t)
            continue;
        std::vector<const Turnier *> alle = partnerturniere(v, *t); // stehen nicht selbst im Plan
        alle.insert(alle.begin(), t);
        for (const Turnier *x : alle) {
            if (x->flaecheId == 0 || x->flaecheId == ziel)
                continue;
            if (const QString bei = bearbeitetVon ? bearbeitetVon(x->id) : QString(); !bei.isEmpty()) {
                w.gesperrt = tr("Der Saalmonitor von „%1“ zieht nicht mit um, das Turnier wird gerade an Rechner „%2“ bearbeitet.")
                                 .arg(m_t.turnierName(x->id), bei);
                continue;
            }
            w.umzug[x->id] = ziel;
            w.namen << m_t.turnierName(x->id);
            w.ziele.insert(ziel);
        }
    }
    return w;
}

std::optional<Zeitplanablage::Schritt> Zeitplanablage::verschoben(const QList<int> &auswahl, int richtung) const
{
    for (const Zeitplantag &t : m_t.veranstaltung().zeitplan.tage) {
        QList<int> alle, ids;
        for (const Zeitplanposition &p : t.positionen) {
            alle << p.id;
            if (auswahl.contains(p.id))
                ids << p.id;
        }
        if (ids.isEmpty())
            continue;
        const qsizetype erste = alle.indexOf(ids.first()), letzte = alle.indexOf(ids.last());
        if (richtung < 0 ? erste == 0 : letzte + 1 >= alle.size())
            return std::nullopt;
        return Schritt{nutzlastAus(ids), {t.flaecheId, richtung < 0 ? alle[erste - 1] : alle.value(letzte + 2)}};
    }
    return std::nullopt;
}

std::optional<Zeitplanablage::Schritt> Zeitplanablage::aufNachbarflaeche(const QList<int> &auswahl, int richtung) const
{
    const Veranstaltung &v = m_t.veranstaltung();
    const auto flaechen = m_t.flaechen();
    qsizetype von = -1;
    std::string start;
    QList<int> ids;
    for (const Zeitplantag &t : v.zeitplan.tage)
        for (const Zeitplanposition &p : t.positionen)
            if (auswahl.contains(p.id)) {
                ids << p.id;
                if (von < 0) {
                    von = flaechen.indexOf(t.flaecheId);
                    start = m_t.rechnung().zeit(p.id)->start;
                }
            }
    const qsizetype nach = von + richtung;
    if (von < 0 || nach < 0 || nach >= flaechen.size())
        return std::nullopt;
    Schritt s{nutzlastAus(ids), {flaechen[nach], 0}};
    // Gleiche Uhrzeit: vor den ersten Block, der dort nicht früher beginnt.
    if (const Zeitplantag *plan = m_t.plan(flaechen[nach]); plan && !start.empty()) {
        const auto it = std::find_if(plan->positionen.begin(), plan->positionen.end(), [&](const Zeitplanposition &p) {
            return m_t.rechnung().zeit(p.id)->start >= start && !istFest(v, p.id);
        });
        if (it != plan->positionen.end())
            s.wo.vorId = it->id;
    }
    return s;
}

Planstelle Zeitplanablage::hinter(const QList<int> &auswahl) const
{
    Planstelle wo{m_t.flaechen().value(0), 0};
    if (auswahl.isEmpty())
        return wo;
    for (const Zeitplantag &t : m_t.veranstaltung().zeitplan.tage)
        for (size_t i = 0; i < t.positionen.size(); ++i)
            if (t.positionen[i].id == auswahl.last() && qs(t.tag) == m_t.tag())
                wo = {t.flaecheId, i + 1 < t.positionen.size() ? t.positionen[i + 1].id : 0};
    return wo;
}

} // namespace tz
