#include "feed/feed.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/freigabe.h"
#include "kern/kombiniert.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/testmodus.h"
#include "kern/verfahren.h"

#include <QJsonArray>

#include <algorithm>
#include <map>

namespace tz {

namespace {

QString q(const std::string &s) { return QString::fromStdString(s); }

bool enthaelt(const std::vector<int> &l, int nr) { return std::find(l.begin(), l.end(), nr) != l.end(); }

// Fehlende Angaben fehlen ganz, statt leer zu sein.
void setze(QJsonObject &o, const char *feld, const QString &wert)
{
    if (!wert.isEmpty())
        o[QLatin1String(feld)] = wert;
}

void setzePlatz(QJsonObject &o, const Platzbereich &p)
{
    if (p.ohnePlatz())
        return;
    o["rank"] = p.von;
    o["rankTo"] = p.bis;
}

QJsonObject person(const Person &p)
{
    QJsonObject o;
    setze(o, "given", q(p.vorname));
    setze(o, "family", q(p.nachname));
    return o;
}

// Volle Namen; für Kurzformen sind im Format „nameShort“ und „short“ vorgesehen.
QJsonObject starterAngaben(const Starter *s)
{
    if (!s)
        return {{"type", "couple"}, {"name", ""}};
    QJsonObject o{{"type", s->art == StarterArt::Team ? "team" : s->art == StarterArt::Einzel ? "solo" : "couple"},
                  {"name", q(anzeigename(*s))}};
    if (s->art != StarterArt::Team) {
        QJsonArray personen;
        for (const Person *p : {&s->partner, s->art == StarterArt::Einzel ? nullptr : &s->partnerin})
            if (const QJsonObject x = p ? person(*p) : QJsonObject(); !x.isEmpty())
                personen.append(x);
        o["members"] = personen;
    }
    setze(o, "club", q(s->verein.name));
    setze(o, "nation", q(s->verein.nation));
    return o;
}

QJsonArray tanzliste(const std::vector<std::string> &taenze)
{
    QJsonArray a;
    for (const std::string &tanz : taenze) {
        std::string en = englischerBegriff(tanz);
        if (tanz == "Vortrag") // Formation: ein Vortrag statt einzelner Tänze
            en = "Performance";
        QJsonObject o{{"name", q(en.empty() ? tanz : en)}};
        setze(o, "code", q(englischesTanzkuerzel(tanz)));
        a.append(o);
    }
    return a;
}

template <typename T> QJsonArray zahlen(const std::vector<T> &l)
{
    QJsonArray a;
    for (const T &x : l)
        a.append(x);
    return a;
}

const char *ausfallKennung(Ausfallart art, int abTanz)
{
    if (art == Ausfallart::Disqualifikation)
        return "DSQ";
    // Aufgabe und Verletzung bleiben ununterscheidbar.
    return art == Ausfallart::NichtAngetreten && abTanz <= 0 ? "DNS" : "DNF";
}

// Ausfall des Paares in dieser Runde; nullptr = keiner.
const char *ausfall(const Runde &r, int nr)
{
    for (const Schrittvermerk &x : r.schrittvermerke)
        if (x.startnummer == nr && x.disqualifikation)
            return "DSQ";
    for (const Trickvermerk &x : r.trickvermerke)
        if (x.startnummer == nr && x.disqualifikation)
            return "DSQ";
    const char *k = nullptr;
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.startnummer == nr && (!k || a.art == Ausfallart::Disqualifikation))
            k = ausfallKennung(a.art, a.abTanz);
    return k;
}

bool hatBegonnen(const Runde &r)
{
    const auto wert = [](const std::vector<int> &l) { return std::any_of(l.begin(), l.end(), [](int w) { return w > 0; }); };
    if (std::any_of(r.istzeiten.begin(), r.istzeiten.end(), [](const Istzeit &i) { return !i.start.empty(); })
        || !r.beendet.empty() || !r.ajs.wertungen.empty() || !r.erfassteZettel.empty() || !r.erfassteTanzzettel.empty() || !r.zettelsummen.empty() || wert(r.kreuzsummen))
        return true;
    for (const auto &tanz : r.wertungen)
        if (std::any_of(tanz.begin(), tanz.end(), wert))
            return true;
    return false;
}

// Ein Turnier aus Sicht eines Zugangs.
class Schreiber {
public:
    Schreiber(const Veranstaltung &v, const Turnier &t, const FeedOptionen &o)
        : v_(v), t_(t), o_(o), regeln_(regelnDesTurniers(v, t)), regie_(o.zugang == FeedZugang::Regie), partner_(partnerturniere(v, t)), frei_(freigabestandNachAbschluss(t)),
          klassen_(sichtungsklassen(t))
    {
        // Der Regie steht das Ergebnis zu, sobald es feststeht, auch über eine Stichrunde hinaus.
        vorab_ = regie_ && !frei_.ergebnisFertig && !t.runden.empty() && endergebnisSteht(t);
        // R4-MP-1 (OP-1): Passt ein Feld nach einer Korrektur nicht mehr, gilt seine Vorrunde im Gesamtstand wieder als offen.
        for (int ri = 0; geprueft_ < 0 && ri + 1 < static_cast<int>(t.runden.size()); ++ri)
            if (!folgefeldWarnung(t, ri, regeln_).empty())
                geprueft_ = ri;
        if (geprueft_ >= 0)
            vorab_ = frei_.ergebnisFertig = false;
        Freigabestand stand = vorab_ ? freigabestand(t, false) : frei_;
        if (geprueft_ >= 0 && (stand.laufend < 0 || geprueft_ < stand.laufend))
            stand.laufend = geprueft_;
        if (!t.runden.empty())
            stand_ = freigegebenerStand(t, stand, regeln_, &offen_);
        if (frei_.ergebnisFertig || vorab_) // Sichtung: auch die Reihenfolge verrät keine Plätze
            stand_ = nachKlassen(t, stand_);
        for (const Ergebniszeile &z : stand_.zeilen)
            platz_[z.startnummer] = &z;
    }
    Schreiber(const Schreiber &) = delete;
    Schreiber &operator=(const Schreiber &) = delete;

    std::vector<FeedDokument> dokumente() const
    {
        std::vector<FeedDokument> l{startliste()};
        if (t_.runden.empty())
            return l;
        for (int ri = 0; ri < static_cast<int>(t_.runden.size()); ++ri)
            l.push_back(runde(ri));
        for (std::size_t i = 0; i < t_.stichrunden.size(); ++i)
            if (stichrundeZeigen(t_.stichrunden[i]))
                l.push_back(stichrunde(static_cast<int>(i)));
        l.push_back(rangliste());
        return l;
    }

private:
    static QString titel(const Turnier &t)
    {
        return t.titel.empty() ? QStringList{q(artzusatz(t)), q(t.startgruppe), q(t.startklasse), q(artImNamen(t))}.join(u' ').simplified() : q(t.titel);
    }

    FeedDokument dokument(const char *art, const QString &zusatz, const QString &status) const
    {
        FeedDokument d;
        d.art = QLatin1String(art);
        d.kennung = QStringLiteral("t%1").arg(t_.id) + zusatz;
        d.status = status;
        QJsonObject turnier{{"title", titel(t_)}};
        const std::string en = englischerBegriff(t_.turnierart);
        setze(turnier, "category", q(en.empty() ? t_.turnierart : en));
        setze(turnier, "date", q(t_.datum));
        QJsonArray mit;
        for (const Turnier *p : partner_)
            mit.append(QJsonObject{{"code", QStringLiteral("t%1").arg(p->id)}, {"title", titel(*p)}});
        if (!mit.isEmpty())
            turnier["combinedWith"] = mit;
        d.inhalt["competition"] = turnier;
        d.inhalt["test"] = istTestveranstaltung(v_);
        return d;
    }

    QJsonObject zeile(int nr, int stelle) const
    {
        QJsonObject o{{"number", nr}, {"sort", stelle}, {"entry", starterAngaben(starterMitNummer(v_, t_, nr))}};
        if (partner_.empty())
            return o;
        // Gemeinsam getanzt: Aus welchem Turnier kommt das Paar?
        for (const Meldung &m : t_.meldungen)
            if (m.startnummer == nr)
                o["origin"] = QStringLiteral("t%1").arg(m.ursprungTurnierId ? m.ursprungTurnierId : t_.id);
        return o;
    }

    FeedDokument startliste() const
    {
        FeedDokument d = dokument("entries", {}, t_.runden.empty() ? QStringLiteral("start_list") : QStringLiteral("official"));
        std::vector<const Meldung *> l;
        for (const Meldung &m : t_.meldungen)
            if (m.status != Meldestatus::Abgemeldet)
                l.push_back(&m);
        // R2-DTV-1: verdeckt nach Namen geordnet und mit „number“ 0 (das Schema verlangt das Feld).
        const bool verdeckt = !regie_ && startnummernVerdeckt(v_, t_);
        std::stable_sort(l.begin(), l.end(), [&](const Meldung *a, const Meldung *b) {
            if (!verdeckt)
                return a->startnummer < b->startnummer;
            const Starter *x = findeStarter(v_, a->starterId), *y = findeStarter(v_, b->starterId);
            return x && y && std::tie(x->partner.nachname, x->partner.vorname) < std::tie(y->partner.nachname, y->partner.vorname);
        });
        QJsonArray a;
        for (const Meldung *m : l) {
            QJsonObject z = zeile(m->startnummer, static_cast<int>(a.size()) + 1);
            if (verdeckt)
                z["number"] = 0;
            if (!startet(*m))
                z["irm"] = "DNS";
            a.append(z);
        }
        d.inhalt["entries"] = a;
        return d;
    }

    // Buchstaben der Wertungsrichter; ohne eigenen nach der Stelle.
    QJsonArray buchstaben(const std::vector<int> &ids) const
    {
        QJsonArray a;
        for (std::size_t i = 0; i < ids.size(); ++i) {
            const Wertungsrichter *w = findeWertungsrichter(v_, ids[i]);
            a.append(q(w && !w->kennung.empty() ? w->kennung : wrKennung(static_cast<int>(i))));
        }
        return a;
    }

    // Wertungen eines Paares: [Tanz][Wertungsrichter].
    static QJsonArray wertungen(const std::vector<std::vector<std::vector<int>>> &w, std::size_t starter)
    {
        QJsonArray a;
        for (const auto &tanz : w)
            a.append(starter < tanz.size() ? zahlen(tanz[starter]) : QJsonArray());
        return a;
    }

    // Ergebnis einer nach Skating gewerteten Runde für das Paar an Stelle i.
    void setzeSkating(QJsonObject &z, const std::vector<TanzWertungen> &w, const Endergebnis &e, std::size_t i) const
    {
        if (i < e.plaetze.size())
            z["total"] = e.plaetze[i].summe;
        QJsonArray plaetze;
        for (const auto &tanz : e.tanzplaetze)
            if (i < tanz.size())
                plaetze.append(tanz[i]);
        z["dancePlaces"] = plaetze;
        // AA3-1: Bei absoluter Wertung stehen in `w` nur Nullen als Platzhalter.
        const bool gewertet = std::any_of(w.begin(), w.end(), [](const TanzWertungen &tanz) {
            return std::any_of(tanz.begin(), tanz.end(), [](const auto &paar) { return std::any_of(paar.begin(), paar.end(), [](int x) { return x > 0; }); });
        });
        if (einzelwertungen() && gewertet)
            z["marks"] = wertungen(w, i);
    }

    // Punkte eines Paares, je Tanz nur im Finale. Nicht gewertete Tänze fehlen am Ende.
    static void setzePunkte(QJsonObject &z, const AjsAuswertung &a, std::size_t i, bool finale)
    {
        if (i >= a.paare.size() || a.paare[i].letzter)
            return;
        const AjsPaarergebnis &p = a.paare[i];
        z["total"] = p.gesamt / 1000.0;
        QJsonArray taenze;
        for (std::size_t d = 0; finale && d < p.taenze.size() && (p.gewertetBis < 0 || static_cast<int>(d) < p.gewertetBis); ++d)
            taenze.append(p.taenze[d].summe / 1000.0);
        if (!taenze.isEmpty())
            z["dancePoints"] = taenze;
    }

    bool istHoffnung(int ri) const
    {
        return istHoffnungsrunde(t_, ri)
            || (ri > 0 && ri + 1 == static_cast<int>(t_.runden.size()) && istAuswahlrunde(t_.runden[static_cast<std::size_t>(ri)])
                && folgerundeOhneBeste(t_, ri - 1));
    }

    static bool mitPunkten(const Runde &r) { return istAjsRunde(r) && !ajsMitSkating(r.ajs.regeln); }
    static const char *wertung(const Runde &r) { return mitPunkten(r) ? "absolute" : auswertungskennung(r) == kMajoritaet ? "majority" : "skating"; }

    // Großes und Kleines Finale: Index des anderen, -1 = keines.
    int anderesFinale(int ri) const
    {
        for (int i = 0; i < static_cast<int>(t_.runden.size()); ++i)
            if (i != ri && istPlatzierungsrunde(t_.runden[static_cast<std::size_t>(i)]) && istPlatzierungsrunde(t_.runden[static_cast<std::size_t>(ri)]))
                return i;
        return -1;
    }

    FeedDokument runde(int ri) const
    {
        const Runde &r = t_.runden[static_cast<std::size_t>(ri)];
        // Absolute Wertung: Punkte, nie die Noten der Wertungsrichter (WDSF CR E.8.6.3).
        // AJS 24 rechnet mit Kreuzen und Plätzen und steht hier wie eine Skatingrunde.
        const bool ajs = istAjsRunde(r), punktwertung = mitPunkten(r);
        const bool finale = istPlatzierungsrunde(r), sichtung = !ajs && istGeneralLook(r);
        const Endrundenauswertung e = finale ? werteEndrundeImTurnier(t_, r) : Endrundenauswertung();
        const bool frei = rundeFreigegeben(t_, frei_, ri) && (!finale || e.auswertbar);
        const AjsAuswertung punkte = ajs ? werteAjsRunde(t_, r) : AjsAuswertung();
        const bool gewertet = finale ? e.auswertbar : ajs ? punkte.auswertbar : !sichtung && kreuzrundeUnvollstaendig(t_, r).empty();
        const bool zeigen = frei || (regie_ && gewertet);
        FeedDokument d = dokument("round", QStringLiteral(".r%1").arg(ri + 1),
                                  frei                ? QStringLiteral("official")
                                  : zeigen            ? QStringLiteral("unofficial")
                                  : hatBegonnen(r)    ? QStringLiteral("live")
                                                      : QStringLiteral("start_list"));
        QJsonObject kopf{{"name", istHoffnung(ri) ? QStringLiteral("Re-dance") : q(rundenNameEnglisch(t_, ri, regeln_))},
                         {"kind", finale ? "final" : sichtung ? "general_look" : istHoffnung(ri) ? "redance" : "recall"}};
        if (finale || punktwertung)
            kopf["scoring"] = wertung(r);
        else if (!sichtung)
            kopf["advance"] = r.zuQualifizieren;
        if (const int x = anderesFinale(ri); x >= 0 && !r.plaetze.leer()) {
            const int ab = r.plaetze.ab > 0 ? r.plaetze.ab : static_cast<int>(t_.runden[static_cast<std::size_t>(x)].startnummern.size()) + 1;
            kopf["places"] = QJsonArray{ab, ab + static_cast<int>(r.startnummern.size()) - 1};
        }
        d.inhalt["round"] = kopf;
        QJsonArray taenze = tanzliste(effektiveTaenze(t_, r));
        for (int i = 0; i < taenze.size(); ++i)
            if (ajs ? istAjsSolotanz(r, i) : istSolotanz(t_, r, i)) {
                QJsonObject o = taenze[i].toObject();
                o["solo"] = true;
                taenze[i] = o;
            }
        d.inhalt["dances"] = taenze;
        if (feldZurueckgehalten(t_, ri, regeln_) || (geprueft_ >= 0 && ri > geprueft_)) { // OP-1: widersprüchliches Feld weder Gruppen noch Paare
            d.status = QStringLiteral("start_list");
            d.inhalt["results"] = QJsonArray();
            return d;
        }
        QJsonArray gruppen;
        for (const auto &tanz : r.auslosung.gruppen) {
            QJsonArray g;
            for (const auto &x : tanz)
                g.append(zahlen(x));
            gruppen.append(g);
        }
        if (!gruppen.isEmpty())
            d.inhalt["heats"] = gruppen;

        // Ohne Kreuze (Import, General Look) steht nur fest, wer weiter ist.
        const bool werte = zeigen && (finale || (ajs ? punkte.auswertbar : kreuzeLiegenVor(r)));
        const bool einzeln = werte && !ajs && einzelwertungen() && (finale || r.eingabeart == Eingabeart::Einzelkreuze);
        if (einzeln)
            d.inhalt["judges"] = buchstaben(effektiveWertungsrichter(t_, r));

        std::vector<int> summen = finale || ajs ? std::vector<int>() : kreuzsummenDerRunde(r);
        const bool summiert = !finale && !ajs && !r.kreuzeAusRunden.empty();
        const std::vector<int> rang = summiert ? wertungskreuze(t_, r) : std::vector<int>();
        if (ajs && werte)
            for (const AjsPaarergebnis &p : punkte.paare)
                summen.push_back(p.letzter ? 0 : p.gesamt);
        const auto kreuze = finale || ajs ? std::vector<std::vector<std::vector<int>>>() : effektiveKreuze(r);
        // Weiter ist, wer in einer späteren Runde steht; wer erst durch die Hoffnungsrunde muss, noch nicht.
        const bool weiterBekannt = frei && !finale && ri + 1 < static_cast<int>(t_.runden.size())
                                   && folgefeldWarnung(t_, ri, regeln_).empty(); // OP-1
        const std::vector<int> weiter = weiterBekannt ? weitergekommene(t_, ri) : std::vector<int>();
        const std::vector<int> hoffnung = weiterBekannt && istHoffnung(ri + 1) ? t_.runden[static_cast<std::size_t>(ri) + 1].startnummern : std::vector<int>();
        // Nach der Vorrunde einer Formation tanzen alle weiter, im Großen oder im Kleinen Finale.
        const bool geteilt = weiterBekannt && istPlatzierungsrunde(t_.runden[static_cast<std::size_t>(ri) + 1]) && anderesFinale(ri + 1) >= 0;
        const auto qualifiziert = [&](int nr) { return enthaelt(weiter, nr) && !enthaelt(hoffnung, nr); };

        QJsonArray results;
        for (std::size_t i : reihenfolge(r, ri, zeigen, e, summiert ? rang : summen, qualifiziert)) {
            const int nr = r.startnummern[i];
            QJsonObject z = zeile(nr, static_cast<int>(results.size()) + 1);
            if (zeigen) {
                if (const char *irm = ausfall(r, nr))
                    z["irm"] = irm;
                if (ajs && i < punkte.paare.size() && punkte.paare[i].letzter)
                    ; // vor der Runde zurückgezogen oder disqualifiziert: kein Ergebnis
                else if (const auto k = klassen_.find(nr); finale && istSichtung(t_)) { // Klassen statt Punkten: Die Stufen dahinter sind Rechenwerte
                    if (k != klassen_.end())
                        z["class"] = q(k->second);
                } else if (punktwertung) {
                    if (werte)
                        setzePunkte(z, punkte, i, finale);
                } else if (finale)
                    setzeSkating(z, e.wertungen, e.ergebnis, i);
                else if (werte) {
                    z["total"] = i < summen.size() ? summen[i] : 0;
                    if (summiert)
                        z["combinedTotal"] = i < rang.size() ? rang[i] : 0;
                    if (einzeln)
                        z["marks"] = wertungen(kreuze, i);
                }
                if (weiterBekannt) {
                    z["qualified"] = qualifiziert(nr);
                    if (enthaelt(hoffnung, nr))
                        z["redance"] = true;
                    for (int x = ri + 1; geteilt && x < static_cast<int>(t_.runden.size()); ++x)
                        if (enthaelt(t_.runden[static_cast<std::size_t>(x)].startnummern, nr))
                            z["next"] = QStringLiteral("t%1.r%2").arg(t_.id).arg(x + 1);
                }
                // Der Platz aus dem Gesamtstand, damit beide Dokumente dasselbe sagen.
                if (const Platzbereich *p = platzAusRunde(nr, ri))
                    setzePlatz(z, *p);
            }
            results.append(z);
        }
        d.inhalt["results"] = results;
        return d;
    }

    // Platz eines Paares, das in dieser Runde ausgeschieden ist. Wer weiterkam, hat hier
    // keinen: Sonst änderte sich die Vorrunde mit dem Endergebnis.
    const Platzbereich *platzAusRunde(int nr, int ri) const
    {
        const auto it = platz_.find(nr);
        return it != platz_.end() && it->second->letzteRunde == ri && !nochDabei(nr) ? &it->second->platz : nullptr;
    }

    // Stellen in r.startnummern: ohne Ergebnis nach Startnummer, sonst bester zuerst.
    template <typename F>
    std::vector<std::size_t> reihenfolge(const Runde &r, int ri, bool zeigen, const Endrundenauswertung &e, const std::vector<int> &summen, const F &qualifiziert) const
    {
        if (zeigen && istPlatzierungsrunde(r) && istSichtung(t_)) {
            std::vector<std::size_t> l;
            for (const Ergebniszeile &z : stand_.zeilen)
                if (const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), z.startnummer); it != r.startnummern.end())
                    l.push_back(static_cast<std::size_t>(it - r.startnummern.begin()));
            return l;
        }
        if (zeigen && istPlatzierungsrunde(r))
            return endrundenAnzeigefolge(t_, r, e.ergebnis.plaetze);
        std::vector<std::size_t> l(r.startnummern.size());
        for (std::size_t i = 0; i < l.size(); ++i)
            l[i] = i;
        const auto hinten = [&](int nr) {
            const char *k = ausfall(r, nr);
            return k && qstrcmp(k, "DNF") != 0;
        };
        const auto platz = [&](int nr) {
            const Platzbereich *p = platzAusRunde(nr, ri);
            return p && !p->ohnePlatz() ? p->von : 0;
        };
        std::sort(l.begin(), l.end(), [&](std::size_t a, std::size_t b) {
            const int x = r.startnummern[a], y = r.startnummern[b];
            if (zeigen) {
                if (hinten(x) != hinten(y))
                    return hinten(y);
                if (a < summen.size() && b < summen.size() && summen[a] != summen[b])
                    return summen[a] > summen[b];
                if (qualifiziert(x) != qualifiziert(y))
                    return static_cast<bool>(qualifiziert(x));
                if (platz(x) != platz(y))
                    return platz(x) < platz(y);
            }
            return x < y;
        });
        return l;
    }

    // Eine Stichrunde verrät den Gleichstand. Öffentlich erscheint sie wie auf den
    // Webseiten erst neben dem Endergebnis, der Regie sofort.
    bool stichrundeZeigen(const Stichrunde &s) const
    {
        return !stichrundeUeberholt(t_, s) && (regie_ || (frei_.ergebnisFertig && stichrundenBericht(t_, s, regeln_).vorhanden));
    }

    FeedDokument stichrunde(int index) const
    {
        const Stichrunde &s = t_.stichrunden[static_cast<std::size_t>(index)];
        const Stichrundenauswertung w = werteStichrundeImTurnier(t_, s, regeln_);
        const Stichrundenbericht b = stichrundenBericht(t_, s, regeln_);
        const bool fertig = b.vorhanden;
        bool begonnen = !s.erfassteZettel.empty();
        for (const auto &tanz : s.wertungen)
            for (const auto &z : tanz)
                begonnen |= std::any_of(z.begin(), z.end(), [](int x) { return x > 0; });
        FeedDokument d = dokument("round", QStringLiteral(".s%1").arg(index + 1),
                                  fertig ? (frei_.ergebnisFertig ? QStringLiteral("official") : QStringLiteral("unofficial"))
                                  : begonnen ? QStringLiteral("live")
                                             : QStringLiteral("start_list"));
        const bool umPlatz = s.zweck == Stichrundenzweck::PlatzEins;
        QJsonObject kopf{{"name", "Dance-off"}, {"kind", "danceoff"}, {"scoring", "skating"},
                         {"purpose", umPlatz ? "place" : "qualification"},
                         {"after", QStringLiteral("t%1.r%2").arg(t_.id).arg(s.nachRunde + 1)}};
        if (s.platzVon > 0)
            kopf["places"] = QJsonArray{s.platzVon, s.platzBis};
        d.inhalt["round"] = kopf;
        d.inhalt["dances"] = tanzliste(taenzeDerStichrunde(t_, s));
        if (fertig && einzelwertungen())
            d.inhalt["judges"] = buchstaben(richterDerStichrunde(t_, s));
        std::vector<std::pair<Platzbereich, int>> reihe = b.reihe;
        if (!fertig) {
            std::vector<int> nr = s.startnummern;
            std::sort(nr.begin(), nr.end());
            for (int n : nr)
                reihe.push_back({{}, n});
        }
        QJsonArray a;
        for (const auto &[platz, nr] : reihe) {
            QJsonObject z = zeile(nr, static_cast<int>(a.size()) + 1);
            if (fertig) {
                const auto i = static_cast<std::size_t>(std::find(s.startnummern.begin(), s.startnummern.end(), nr) - s.startnummern.begin());
                setzeSkating(z, s.wertungen, w.ergebnis.auswertung, i);
                // Nach F I 6.5.6.4 bleibt der geteilte Platz im Ergebnis stehen, nach I 21.3 nicht.
                if (aendertPlaetze(s))
                    setzePlatz(z, platz);
                if (!umPlatz && !enthaelt(b.weiterGeteilt, nr))
                    z["qualified"] = enthaelt(b.berechtigt, nr);
            }
            a.append(z);
        }
        d.inhalt["results"] = a;
        return d;
    }

    bool nochDabei(int nr) const { return offen_ >= 0 && enthaelt(nochImTurnier(t_, offen_), nr); }

    FeedDokument rangliste() const
    {
        FeedDokument d = dokument("ranking", {},
                                  frei_.ergebnisFertig ? QStringLiteral("official")
                                  : vorab_             ? QStringLiteral("unofficial")
                                                       : QStringLiteral("live"));
        // Plätze je Ursprungsturnier wie auf den Webseiten erst mit dem Endergebnis.
        std::map<int, Platzbereich> eigene;
        if (!partner_.empty() && (frei_.ergebnisFertig || vorab_))
            for (const Teilergebnis &te : teilergebnisse(v_, t_, stand_))
                for (const Teilzeile &z : te.zeilen)
                    eigene[z.startnummer] = z.turnier;
        QJsonArray a;
        for (const Ergebniszeile &z : stand_.zeilen) {
            QJsonObject o = zeile(z.startnummer, static_cast<int>(a.size()) + 1);
            if (nochDabei(z.startnummer)) {
                o["competing"] = true;
            } else {
                setzePlatz(o, z.platz);
                if (const auto k = klassen_.find(z.startnummer); k != klassen_.end() && (frei_.ergebnisFertig || vorab_))
                    o["class"] = q(k->second);
                if (const auto it = eigene.find(z.startnummer); it != eigene.end() && !it->second.ohnePlatz()) {
                    o["originRank"] = it->second.von;
                    o["originRankTo"] = it->second.bis;
                }
                if (z.letzteRunde >= 0 && z.letzteRunde < static_cast<int>(t_.runden.size())) {
                    o["lastRound"] = QStringLiteral("t%1.r%2").arg(t_.id).arg(z.letzteRunde + 1);
                    if (const char *irm = ausfall(t_.runden[static_cast<std::size_t>(z.letzteRunde)], z.startnummer))
                        o["irm"] = irm;
                }
                if (z.status == Ergebnisstatus::Disqualifiziert)
                    o["irm"] = "DSQ";
            }
            a.append(o);
        }
        d.inhalt["results"] = a;
        return d;
    }

    const Veranstaltung &v_;
    const Turnier &t_;
    // Öffentlich nicht, wo das Regelwerk die Einzelwertungen für sich behält (TAF F.2.7).
    bool einzelwertungen() const { return o_.einzelwertungen && (regie_ || regeln_.regeln.schalter.einzelwertungenVeroeffentlichen); }
    const FeedOptionen &o_;
    const Regelwerk &regeln_;
    const bool regie_;
    const std::vector<const Turnier *> partner_; // im führenden mitgetanzte Turniere
    Freigabestand frei_;       // was die Öffentlichkeit wissen darf
    const std::map<int, std::string> klassen_; // Sichtung: Startnummer -> Klasse
    bool vorab_ = false;       // Endergebnis steht, ist aber noch nicht frei (nur Regie)
    int offen_ = -1;           // erste offene Runde in stand_
    int geprueft_ = -1; // erste Runde, deren Wertungen nicht mehr zum nächsten Feld passen
    Gesamtergebnis stand_;
    std::map<int, const Ergebniszeile *> platz_;
};

} // namespace

std::vector<FeedDokument> feedDokumente(const Veranstaltung &alleStarter, const FeedOptionen &optionen)
{
    const OeffentlicheFassung fassung(alleStarter); // auch die Regie: Ihre Daten gehen auf Sendung
    const Veranstaltung &v = fassung.v();
    std::vector<FeedDokument> alle;
    for (const Turnier &t : v.turniere) {
        // Mitgetanzte Turniere stehen im führenden.
        if (fuehrendesTurnier(v, t) || turnierstand(t).zustand == Turnierzustand::Ausgefallen)
            continue;
        std::vector<FeedDokument> l = Schreiber(v, t, optionen).dokumente();
        if (optionen.zugang == FeedZugang::Regie) {
            FeedOptionen oeffentlich = optionen;
            oeffentlich.zugang = FeedZugang::Oeffentlich;
            const std::vector<FeedDokument> frei = Schreiber(v, t, oeffentlich).dokumente();
            for (FeedDokument &d : l)
                d.vorab = std::none_of(frei.begin(), frei.end(), [&](const FeedDokument &x) {
                    return x.name() == d.name() && x.status == d.status && x.inhalt == d.inhalt;
                });
        }
        std::move(l.begin(), l.end(), std::back_inserter(alle));
    }
    return alle;
}

} // namespace tz
