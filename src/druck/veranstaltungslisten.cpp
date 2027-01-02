// Veranstaltungsweite Listen: Wertungsrichter, Panels, Offizielle,
// Einsatzpläne, gesamte Startliste, Programm, Zeitplan, Blanko-Endrundentabelle
// (Medaillenspiegel: moderationslisten.cpp).
#include "druck.h"
#include "intern.h"

#include "kern/qsatz.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/zeitplan.h"

#include <QDate>
#include <QDateTime>
#include <QLocale>

#include <algorithm>
#include <map>
#include <set>
#include <tuple>

namespace tz::druckintern {

QString kurzTitel(const Turnier &t, int index)
{
    const QString b = bezeichnung(turnierBezeichnung(t));
    return b.isEmpty() ? tx("Turnier %1").arg(index + 1) : b;
}

namespace {

QString beginn(const Turnier &t)
{
    QStringList s;
    const QDate d = QDate::fromString(q(t.datum), Qt::ISODate);
    if (d.isValid())
        s << (englisch() ? QLocale(QLocale::English).toString(d, QStringLiteral("d MMM"))
                         : d.toString(QStringLiteral("dd.MM.")));
    if (!t.uhrzeit.empty())
        s << q(t.uhrzeit);
    return s.join(u' ');
}

QString funktionaerName(const Veranstaltung &v, int id)
{
    const Funktionaer *f = findeFunktionaer(v, id);
    return f ? q(f->name) : QString();
}

int einsaetze(const Veranstaltung &v, int wrId)
{
    int n = 0;
    for (const auto &t : v.turniere)
        n += std::count(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), wrId) > 0;
    return n;
}

// R4-WC-2: Bei WDSF-Turnieren steht das Land statt des LTV, in gemischten Veranstaltungen beides.
struct Landspalten {
    bool ltv = true, nation = false;
};
Landspalten landspalten(const Veranstaltung &v)
{
    const auto wdsf = [](const Turnier &t) { return verbandDesTurniers(t) == Verband::WDSF; };
    return {v.turniere.empty() || !std::all_of(v.turniere.begin(), v.turniere.end(), wdsf), std::any_of(v.turniere.begin(), v.turniere.end(), wdsf)};
}
void setzeLandspalten(Abschnitt &a, const Landspalten &l)
{
    if (l.ltv)
        a.spalten.append({tx("LTV"), 0.9});
    if (l.nation)
        a.spalten.append({tx("Nation"), 0.9});
}
QStringList landZellen(const Verein &x, const Landspalten &l)
{
    QStringList z;
    if (l.ltv)
        z << q(x.ltv);
    if (l.nation)
        z << q(x.nation);
    return z;
}

Dokument wertungsrichterliste(const Veranstaltung &v)
{
    Dokument d = kopf(v, -1, Liste::Wertungsrichterliste);
    if (v.wertungsrichter.empty()) {
        d.fehler = QSATZ("Es sind keine Wertungsrichter erfasst.");
        return d;
    }
    Abschnitt a;
    a.spalten = {{tx("Kennung"), 1.0, false, true}, {tx("Name"), 4},
                 {tx("Verein"), 4},                 {tx("LTV"), 0.9},
                 {tx("Nation"), 0.9},               {tx("Turniere"), 1.0, true}};
    for (const auto &w : v.wertungsrichter)
        a.zeilen.append({{q(w.kennung), q(w.name), q(w.verein.name), q(w.verein.ltv), q(w.verein.nation),
                          QString::number(einsaetze(v, w.id))}});
    a.hinweise << tx("%1 Wertungsrichter.").arg(v.wertungsrichter.size());
    d.abschnitte << a;
    return d;
}

Dokument panels(const Veranstaltung &v)
{
    Dokument d = kopf(v, -1, Liste::WertungsrichterPanels);
    if (v.panels.empty()) {
        d.fehler = QSATZ("Es sind keine Wertungspanels angelegt.");
        return d;
    }
    const Landspalten land = landspalten(v);
    for (const auto &p : v.panels) {
        Abschnitt a;
        a.ueberschrift = p.name.empty() ? tx("Wertungspanel %1").arg(p.id) : q(p.name);
        a.zusammenhalten = true;
        a.spalten = {{tx("Kennung"), 1.0, false, true},
                     {tx("Name"), 4},
                     {tx("Verein"), 4}};
        setzeLandspalten(a, land);
        for (int id : p.wertungsrichterIds)
            if (const Wertungsrichter *w = findeWertungsrichter(v, id))
                a.zeilen.append({QStringList{q(w->kennung), q(w->name), q(w->verein.name)} + landZellen(w->verein, land)});
        a.hinweise << tx("%1 Wertungsrichter.").arg(a.zeilen.size());
        d.abschnitte << a;
    }
    return d;
}

Dokument offizielle(const Veranstaltung &v)
{
    Dokument d = kopf(v, -1, Liste::Offizielle);
    if (v.funktionaere.empty()) {
        d.fehler = QSATZ("Es sind keine Turnierleiter oder Offiziellen erfasst.");
        return d;
    }
    Abschnitt a;
    a.spalten = {{tx("Funktion"), 2.5}, {tx("Name"), 4},
                 {tx("Verein"), 4}};
    const Landspalten land = landspalten(v);
    setzeLandspalten(a, land);
    for (const auto &f : v.funktionaere)
        a.zeilen.append({QStringList{begriffOderWert(f.funktion), q(f.name), q(f.verein.name)} + landZellen(f.verein, land)});
    d.abschnitte << a;
    return d;
}

QStringList turnierLegende(const Veranstaltung &v)
{
    QStringList l;
    for (std::size_t i = 0; i < v.turniere.size(); ++i) {
        const QString b = beginn(v.turniere[i]);
        l << QStringLiteral("%1 = %2%3").arg(i + 1).arg(kurzTitel(v.turniere[i], static_cast<int>(i)),
                                                      b.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(b));
    }
    return l;
}

Dokument wrEinsatzplan(const Veranstaltung &v)
{
    Dokument d = kopf(v, -1, Liste::WertungsrichterEinsatzplan);
    if (v.wertungsrichter.empty() || v.turniere.empty()) {
        d.fehler = v.turniere.empty() ? QSATZ("Die Veranstaltung hat noch keine Turniere.")
                                      : QSATZ("Es sind keine Wertungsrichter erfasst.");
        return d;
    }
    Abschnitt a;
    a.gitter = true;
    a.spalten = {{tx("WR"), 0.9, false, true}, {tx("Name"), 4.5}};
    for (std::size_t i = 0; i < v.turniere.size(); ++i)
        a.spalten.append({QString::number(i + 1), 0.55, false, true});
    a.spalten.append({QStringLiteral("Σ"), 0.7, true});
    for (const auto &w : v.wertungsrichter) {
        Zeile z;
        z.zellen << q(w.kennung) << q(w.name);
        int n = 0;
        for (const auto &t : v.turniere) {
            const bool dabei = std::count(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), w.id) > 0;
            z.zellen << (dabei ? QStringLiteral("x") : QString());
            n += dabei;
        }
        z.zellen << QString::number(n);
        a.zeilen << z;
    }
    a.hinweise << tx("Turniere: ") + turnierLegende(v).join(QStringLiteral("; "));
    d.abschnitte << a;
    return d;
}

Dokument tlEinsatzplan(const Veranstaltung &v)
{
    Dokument d = kopf(v, -1, Liste::EinsatzplanTurnierleitung);
    if (v.turniere.empty()) {
        d.fehler = QSATZ("Die Veranstaltung hat noch keine Turniere.");
        return d;
    }
    Abschnitt a;
    a.spalten = {{tx("Beginn"), 1.4},     {tx("Turnier"), 4},
                 {tx("Turnierleiter"), 2.6}, {tx("Beisitzer"), 3.4},
                 {tx("Protokoll"), 2.4},  {tx("Chairman"), 2.4}};
    const bool musik = std::any_of(v.turniere.begin(), v.turniere.end(), [](const Turnier &t) { return !t.rollen.musikIds.empty(); });
    if (musik)
        a.spalten.append({tx("Musik/DJ"), 2.4});
    for (const auto &[tag, indizes] : turniereNachTagen(v))
        for (int i : indizes) {
            const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
            const auto namen = [&v](const std::vector<int> &ids) {
                QStringList l;
                for (int id : ids)
                    l << funktionaerName(v, id);
                return l.join(QStringLiteral(", "));
            };
            a.zeilen.append({{beginn(t), kurzTitel(t, i), funktionaerName(v, t.rollen.turnierleiterId),
                              namen(t.rollen.beisitzerIds), namen(t.rollen.protokollIds),
                              funktionaerName(v, t.rollen.chairmanId)}});
            if (musik)
                a.zeilen.last().zellen << namen(t.rollen.musikIds);
        }
    d.abschnitte << a;
    return d;
}

namespace {

struct Startlisteneintrag {
    const Starter *s;
    int nummer;
    QStringList turniere;
};

// Eine Nummer kann als Paar und als Solist vergeben sein, bei Nummern je Turniertag auch an
// jedem Tag anders: je Tag und Starterart eine Gruppe, damit keine Nummer doppelt steht.
struct Gesamtmeldungen {
    std::map<std::pair<std::string, StarterArt>, std::vector<Startlisteneintrag>> gruppen; // je Gruppe nach Nummer
    std::set<int> starter;
    std::set<StarterArt> arten;
};

Gesamtmeldungen gesamtmeldungen(const Veranstaltung &v)
{
    Gesamtmeldungen g;
    std::map<std::tuple<std::string, StarterArt, int>, Startlisteneintrag> nachStarter;
    for (std::size_t ti = 0; ti < v.turniere.size(); ++ti)
        for (const auto &m : v.turniere[ti].meldungen) {
            const Starter *s = findeStarter(v, m.starterId);
            if (!s)
                continue;
            g.starter.insert(s->id);
            g.arten.insert(s->art);
            const std::string tag = v.startnummernModus == StartnummernModus::JeTag ? nummerntag(v, v.turniere[ti]) : std::string();
            const int nummer = v.startnummernModus == StartnummernModus::Einheitlich && s->globaleNummer > 0 ? s->globaleNummer
                                                                                                            : m.startnummer;
            auto &e = nachStarter.try_emplace(std::tuple(tag, s->art, s->id), Startlisteneintrag{s, nummer, {}}).first->second;
            QString t = QString::number(ti + 1);
            if (m.startnummer != e.nummer)
                t += tx(" (Nr. %1)").arg(m.startnummer);
            if (m.status == Meldestatus::Abgemeldet)
                t += tx(" abgem.");
            e.turniere << t;
        }
    for (const auto &[schluessel, e] : nachStarter)
        g.gruppen[{std::get<0>(schluessel), std::get<1>(schluessel)}].push_back(e);
    for (auto &[schluessel, liste] : g.gruppen)
        std::stable_sort(liste.begin(), liste.end(), [](const Startlisteneintrag &a, const Startlisteneintrag &b) { return a.nummer < b.nummer; });
    return g;
}

} // namespace

Dokument gesamteStartliste(const Veranstaltung &v)
{
    Dokument d = kopf(v, -1, Liste::GesamteStartliste);
    const Gesamtmeldungen g = gesamtmeldungen(v);
    if (g.gruppen.empty()) {
        d.fehler = QSATZ("Zu keinem Turnier ist ein Paar gemeldet.");
        return d;
    }
    const Landspalten land = landspalten(v);
    for (const auto &[schluessel, liste] : g.gruppen) {
        const auto &[tag, art] = schluessel;
        Abschnitt a;
        QStringList titel;
        if (v.startnummernModus == StartnummernModus::JeTag)
            titel << datum(tag);
        if (g.arten.size() > 1)
            titel << (art == StarterArt::Paar ? tx("Paare") : art == StarterArt::Einzel ? tx("Einzelstarter") : tx("Teams"));
        a.ueberschrift = titel.join(QStringLiteral(" – "));
        a.spalten = {{tx("Nr."), 0.7, true},
                     {g.arten.size() < 2 || art == StarterArt::Paar ? tx("Paar") : art == StarterArt::Einzel ? tx("Name") : tx("Team"), 5},
                     {tx("Verein"), 3.6}};
        setzeLandspalten(a, land);
        a.spalten.append({tx("Turniere"), 2.4});
        for (const auto &e : liste)
            a.zeilen.append({QStringList{QString::number(e.nummer), paar(*e.s), q(e.s->verein.name)} + landZellen(e.s->verein, land)
                             + QStringList{e.turniere.join(QStringLiteral(", "))}});
        d.abschnitte << a;
    }
    d.abschnitte.last().hinweise << tx("%1 Starter.").arg(g.starter.size());
    d.abschnitte.last().hinweise << tx("Turniere: ") + turnierLegende(v).join(QStringLiteral("; "));
    return d;
}

Dokument programm(const Veranstaltung &v)
{
    Dokument d = kopf(v, -1, Liste::Programm);
    if (v.turniere.empty()) {
        d.fehler = QSATZ("Die Veranstaltung hat noch keine Turniere.");
        return d;
    }
    const QLocale deutsch(QLocale::German, QLocale::Germany);
    for (const auto &[tag, indizes] : turniereNachTagen(v)) {
        Abschnitt a;
        const QDate dt = QDate::fromString(q(tag), Qt::ISODate);
        a.ueberschrift = dt.isValid() ? (englisch() ? QLocale(QLocale::English).toString(dt, QStringLiteral("dddd, d MMMM yyyy"))
                                                  : deutsch.toString(dt, QStringLiteral("dddd, d. MMMM yyyy")))
                                      : tx("Ohne Datum");
        a.spalten = {{tx("Beginn"), 0.9},
                     {tx("Turnier"), 5},
                     {tx("Fläche"), 1.2},
                     {tx("Meldungen"), 1.2, true},
                     {tx("WR"), 0.6, true}};
        int summe = 0;
        for (int i : indizes) {
            const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
            int gemeldet = 0;
            for (const auto &m : t.meldungen)
                gemeldet += m.status != Meldestatus::Abgemeldet;
            summe += gemeldet;
            const Flaeche *f = findeFlaeche(v, t.flaecheId);
            const bool aus = t.ablauf.zustand == Ablaufzustand::Ausgefallen;
            a.zeilen.append({{q(t.uhrzeit), kurzTitel(t, i) + (aus ? tx(" – fällt aus") : QString()),
                              f ? q(f->kuerzel) : QString(), QString::number(gemeldet),
                              QString::number(t.wertungsrichterIds.size())}});
        }
        a.hinweise << tx("%1 Turniere, %2 Meldungen.").arg(indizes.size()).arg(summe);
        d.abschnitte << a;
    }
    return d;
}

namespace {

// „Stand: …“ über jedem Tag.
QString zeitplanstand(const Veranstaltung &v)
{
    const auto am = [](const std::string &iso) { return zeitpunkt(QDateTime::fromString(q(iso), Qt::ISODate), sprache()); };
    const std::string &um = v.zeitplan.veroeffentlichtUm;
    if (um.empty())
        return tx("Stand: Entwurf");
    return abweichendVomVeroeffentlichten(v) ? tx("Stand: Entwurf, geändert seit der Veröffentlichung am %1").arg(am(um))
                                             : tx("Stand: veröffentlicht am %1").arg(am(um));
}

// Tage mit Programm, nach Datum und Reihenfolge der Flächen.
std::vector<const Zeitplantag *> tageMitProgramm(const Veranstaltung &v)
{
    std::vector<const Zeitplantag *> tage;
    for (const Zeitplantag &t : v.zeitplan.tage)
        if (!t.positionen.empty())
            tage.push_back(&t);
    const auto rang = [&](const Zeitplantag *t) {
        return std::find_if(v.flaechen.begin(), v.flaechen.end(), [&](const Flaeche &f) { return f.id == t->flaecheId; }) - v.flaechen.begin();
    };
    std::stable_sort(tage.begin(), tage.end(), [&](const Zeitplantag *a, const Zeitplantag *b) {
        return a->tag != b->tag ? a->tag < b->tag : rang(a) < rang(b);
    });
    return tage;
}

// Geplante Runden je Turnier, erst bei Bedarf berechnet.
class Planrunden {
public:
    explicit Planrunden(const Veranstaltung &v) : v_(v) {}
    // Für „Semi-final“ in der englischen Ausgabe.
    bool letzteVorEndrunde(const Zeitplanposition &p)
    {
        auto [it, neu] = runden_.try_emplace(p.turnierId);
        if (neu)
            for (const Turnier &t : v_.turniere)
                if (t.id == p.turnierId)
                    it->second = planrunden(v_, t);
        for (std::size_t i = 0; i + 1 < it->second.size(); ++i)
            if (it->second[i].kennung == p.runde)
                return it->second[i + 1].kennung == "endrunde";
        return false;
    }

private:
    const Veranstaltung &v_;
    std::map<int, std::vector<Planrunde>> runden_;
};

// Spalte „Programmpunkt“.
QString programmpunkt(const Veranstaltung &v, const Zeitplanposition &p, const Planzeit &z, Planrunden &runden)
{
    if (p.art == Positionsart::FreierBlock)
        return p.titel == "Pause" ? tx("Pause") : q(p.titel);
    const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.id == p.turnierId; });
    QString name = kurzTitel(*t, static_cast<int>(t - v.turniere.begin())) + QStringLiteral(" – ");
    name += p.art == Positionsart::Siegerehrung ? tx("Siegerehrung")
                                                : rundeText(planrundenName(v, *t, p.runde, z.generalLook), runden.letzteVorEndrunde(p));
    if (p.art == Positionsart::Tanz)
        name += QStringLiteral(", ") + tanzName(z.taenze.front());
    return name;
}

Zeile planzeile(const Veranstaltung &v, const Zeitplanposition &p, const Planzeit &z, Planrunden &runden)
{
    const auto uhr = [](const std::string &iso) { return iso.size() >= 16 ? q(iso.substr(11, 5)) : QString(); };
    Zeile zeile;
    zeile.zellen << uhr(z.start) << uhr(z.ende) << programmpunkt(v, p, z, runden);
    if (p.art != Positionsart::Runde && p.art != Positionsart::Tanz) {
        zeile.zellen << QString() << QString() << QString();
        return zeile;
    }
    zeile.zellen << (z.vorlaeufig ? QStringLiteral("–") : (z.erwartet ? tx("etwa %1") : QStringLiteral("%1")).arg(z.paare))
                 << QString::number(z.gruppen) << QString::number(z.taenze.size());
    return zeile;
}

} // namespace

// Zeitplan je Tag und Fläche mit den geplanten Zeiten (nicht der Prognose).
Dokument zeitplan(const Veranstaltung &v)
{
    Dokument d = kopf(v, -1, Liste::Zeitplan);
    const Zeitplanrechnung e = berechneZeitplan(v);
    if (e.zeiten.empty()) {
        d.fehler = QSATZ("Der Zeitplan ist noch leer.");
        return d;
    }
    const QString stand = zeitplanstand(v);
    Planrunden runden(v);
    for (const Zeitplantag *tag : tageMitProgramm(v)) {
        Abschnitt a;
        const QDate dt = QDate::fromString(q(tag->tag), Qt::ISODate);
        a.ueberschrift = englisch() ? QLocale(QLocale::English).toString(dt, QStringLiteral("dddd, d MMMM yyyy"))
                                    : QLocale(QLocale::German).toString(dt, QStringLiteral("dddd, d. MMMM yyyy"));
        if (const Flaeche *f = findeFlaeche(v, tag->flaecheId))
            a.ueberschrift += QStringLiteral(" – ") + tx("Fläche") + QLatin1Char(' ') + q(f->kuerzel);
        a.kopfzeilen << stand;
        a.spalten = {{tx("Beginn"), 0.8}, {tx("Ende"), 0.8},           {tx("Programmpunkt"), 6},
                     {tx("Paare"), 0.8, true}, {tx("Gruppen"), 0.9, true}, {tx("Tänze"), 0.8, true}};
        for (const Zeitplanposition &p : tag->positionen)
            if (const Planzeit &z = *e.zeit(p.id); !z.ohneRunde) // sonst: kommt nach dem heutigen Stand nicht mehr vor
                a.zeilen << planzeile(v, p, z, runden);
        d.abschnitte << a;
    }
    return d;
}

Dokument blanko(const Veranstaltung &v)
{
    Dokument d = kopf(v, -1, Liste::BlankoEndrundentabelle);
    const int paare = 8, richter = 7, taenze = 5;
    d.angabenLinks = ortAngaben(v, nullptr);
    d.angabenRechts = turnierAngaben(nullptr);
    for (int t = 0; t < taenze; ++t) {
        Abschnitt a;
        a.ueberschrift = tx("Tanz %1: ______________________").arg(t + 1);
        a.zusammenhalten = true;
        a.gitter = true;
        a.zeilenFaktor = 1.3;
        a.spalten.append({tx("Nr."), 1.0, true});
        for (int k = 0; k < richter; ++k)
            a.spalten.append({q(wrKennung(k)), 0.7, false, true});
        for (int c = 1; c <= paare; ++c)
            a.spalten.append({ausrechnungsTitel(c), 1.0, false, true});
        a.spalten.append({tx("Platz"), 1.0, true});
        a.spalten.append({tx("Summe"), 1.0, true});
        for (int i = 0; i < paare; ++i)
            a.zeilen.append(Zeile{});
        d.abschnitte << a;
    }
    Abschnitt g;
    g.ueberschrift = tx("Gesamtergebnis");
    g.zusammenhalten = true;
    g.gitter = true;
    g.zeilenFaktor = 1.3;
    g.spalten = {{tx("Nr."), 0.8, true}, {tx("Paar"), 5}};
    for (int t = 0; t < taenze; ++t)
        g.spalten.append({QString::number(t + 1), 0.7, false, true});
    g.spalten.append({tx("Summe"), 1.0, true});
    g.spalten.append({tx("Platz"), 1.0, true});
    g.spalten.append({tx("Regel"), 1.0, false, true});
    for (int i = 0; i < paare; ++i)
        g.zeilen.append(Zeile{});
    g.unterschriften << tx("Turnierleiter") << tx("Auswertung");
    d.abschnitte << g;
    return d;
}

} // namespace

Dokument erzeugeVeranstaltungsliste(const Veranstaltung &v, Liste liste)
{
    switch (liste) {
    case Liste::Wertungsrichterliste: return wertungsrichterliste(v);
    case Liste::WertungsrichterPanels: return panels(v);
    case Liste::Offizielle: return offizielle(v);
    case Liste::WertungsrichterEinsatzplan: return wrEinsatzplan(v);
    case Liste::EinsatzplanTurnierleitung: return tlEinsatzplan(v);
    case Liste::GesamteStartliste: return gesamteStartliste(v);
    case Liste::Programm: return programm(v);
    case Liste::Zeitplan: return zeitplan(v);
    case Liste::BlankoEndrundentabelle: return blanko(v);
    case Liste::Medaillenspiegel: return medaillenspiegelInhalt(v);
    case Liste::StartgeldAbrechnung: return startgeldabrechnungInhalt(v, true);
    default: break;
    }
    Dokument d = kopf(v, -1, liste);
    d.fehler = QSATZ("Keine veranstaltungsweite Liste.");
    return d;
}

} // namespace tz::druckintern
