#include "wdsfupload.h"

#include "wdsfimport.h"

#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/kombiniert.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/testmodus.h"
#include "kern/verfahren.h"

#include <QSet>

#include <algorithm>
#include <iterator>

namespace tz {

namespace {


QString qs(const std::string &s) { return QString::fromStdString(s); }
bool enthaelt(const std::vector<int> &l, int wert) { return std::find(l.begin(), l.end(), wert) != l.end(); }

QString statusText(const QString &status)
{
    return status == QLatin1String("Present")        ? WdsfHochlader::tr("anwesend")
           : status == QLatin1String("Excused")      ? WdsfHochlader::tr("fehlt entschuldigt")
           : status == QLatin1String("Noshow")       ? WdsfHochlader::tr("nicht erschienen")
           : status == QLatin1String("Withdrawn")    ? WdsfHochlader::tr("zurückgezogen")
           : status == QLatin1String("Disqualified") ? WdsfHochlader::tr("disqualifiziert")
                                                     : status;
}

WdsfWertung wertung(const char *art, int offizieller)
{
    WdsfWertung w;
    w.art = QLatin1String(art);
    w.wertungsrichter = offizieller;
    return w;
}

bool hatWertungen(const Runde &r)
{
    for (const auto &tanz : r.wertungen)
        for (const auto &zeile : tanz)
            for (int x : zeile)
                if (x != 0)
                    return true;
    return false;
}

// Tanzt das Paar diese Runde gar nicht mehr (Ausfall vor dem ersten Tanz)?
const Rundenausfall *ausfallVorBeginn(const Runde &r, int nummer)
{
    for (const Rundenausfall &a : r.ausfaelle)
        if (a.startnummer == nummer && a.abTanz <= 0)
            return &a;
    return nullptr;
}

// Eine Runde, die gesendet wird.
struct Senderunde {
    int index = 0;      // in Turnier::runden
    QString name;       // 1, R, 2 … 9, F
    int nummer = 0;     // Zählung ohne Redance; die Redance trägt die der Runde davor
    bool redance = false;
    QStringList taenze; // Namen bei der WDSF, Reihenfolge der Runde
    std::vector<int> ausgefallen; // ohne Ersatz, nicht mehr im Wertungsgericht der Runde
};

} // namespace

QString wdsfTanzname(const Turnier &t, const std::string &tanz)
{
    if (t.wettbewerbsart == "Formation")
        return t.turnierart == "Latein"     ? QStringLiteral("FORMATION LATIN")
               : t.turnierart == "Standard" ? QStringLiteral("FORMATION STANDARD")
                                            : QString();
    if (t.turnierart == "Smooth") // die Namen der American-Smooth-Tänze in der Schnittstelle sind nicht belegt
        return {};
    static const QHash<QString, QString> namen{
        {QStringLiteral("Langsamer Walzer"), QStringLiteral("WALTZ")}, {QStringLiteral("Tango"), QStringLiteral("TANGO")},
        {QStringLiteral("Wiener Walzer"), QStringLiteral("VIENNESE WALTZ")}, {QStringLiteral("Slowfox"), QStringLiteral("SLOW FOXTROT")},
        {QStringLiteral("Quickstep"), QStringLiteral("QUICKSTEP")}, {QStringLiteral("Samba"), QStringLiteral("SAMBA")},
        {QStringLiteral("Cha-Cha-Cha"), QStringLiteral("CHA CHA CHA")}, {QStringLiteral("Rumba"), QStringLiteral("RUMBA")},
        {QStringLiteral("Paso Doble"), QStringLiteral("PASO DOBLE")}, {QStringLiteral("Jive"), QStringLiteral("JIVE")}};
    return namen.value(qs(tanz));
}

WdsfUploadplan planeWdsfUpload(const Veranstaltung &v, const Turnier &t)
{
    WdsfUploadplan plan;
    plan.wettbewerb = wdsfWettbewerbsnummer(t);
    const auto halt = [&](const QString &text) {
        if (!plan.hindernisse.contains(text))
            plan.hindernisse << text;
    };
    const auto hinweis = [&](const QString &text) {
        if (!plan.hinweise.contains(text))
            plan.hinweise << text;
    };
    if (istTestveranstaltung(v)) // docs/testmodus.md: Üben ändert nichts beim Verband
        halt(WdsfHochlader::tr("Testveranstaltung: Es wird nichts an die WDSF gesendet."));
    if (verbandDesTurniers(t) == Verband::TAF) {
        halt(WdsfHochlader::tr("TAF-Turnier: Es wird nicht an die WDSF gesendet."));
        return plan;
    }
    if (plan.wettbewerb <= 0) {
        halt(WdsfHochlader::tr("Das Turnier hat keine WDSF-Nummer. Sie steht in den Turnierdaten."));
        return plan;
    }
    if (istKombiniert(v, t)) {
        halt(WdsfHochlader::tr("Das Turnier ist mit einem anderen kombiniert. Die Schnittstelle der WDSF kennt nur getrennte Wettbewerbe."));
        return plan;
    }
    if (t.wdsfZuordnung.wettbewerb != plan.wettbewerb) {
        halt(t.wdsfZuordnung.wettbewerb == 0
                 ? WdsfHochlader::tr("Zu diesem Turnier fehlen die Kennungen der WDSF. Bitte zuerst „WDSF: Offizielle, Startliste und Ergebnisse "
                         "übernehmen …“ mit Offiziellen und Startliste ausführen.")
                 : WdsfHochlader::tr("Die Kennungen der WDSF gehören zum Wettbewerb %1, das Turnier trägt die Nummer %2. Bitte Offizielle und Startliste neu übernehmen.")
                       .arg(t.wdsfZuordnung.wettbewerb).arg(plan.wettbewerb));
        return plan;
    }

    // --- Welche Runden? Von vorn, so weit sie vollständig gewertet sind. ----------
    std::vector<Senderunde> runden;
    const int anzahl = static_cast<int>(t.runden.size());
    int nummer = 0, letzteVollstaendige = -1;
    bool redanceOffen = false;
    for (int i = 0; i < anzahl; ++i) {
        const Runde &r = t.runden[static_cast<std::size_t>(i)];
        const QString name = qs(rundenName(t, i));
        if (istGeneralLook(r) && !hatWertungen(r) && !istAjsRunde(r)) {
            hinweis(WdsfHochlader::tr("%1: wird nicht gesendet, die WDSF führt diese Runde nicht.").arg(name));
            letzteVollstaendige = i;
            continue;
        }
        if (istPlatzierungsrunde(r) && i + 1 < anzahl) {
            halt(WdsfHochlader::tr("Das Turnier hat mehr als eine Endrunde. Die Schnittstelle der WDSF kennt nur eine."));
            return plan;
        }
        const Rundenergebnis e = werteRunde(t, r);
        if (!e.vollstaendig || !e.auswertbar) {
            hinweis(WdsfHochlader::tr("%1: noch nicht vollständig gewertet, wird nicht gesendet.").arg(name));
            break;
        }
        if (!istAjsRunde(r) && !istPlatzierungsrunde(r) && r.eingabeart == Eingabeart::Kreuzsumme) {
            halt(WdsfHochlader::tr("%1: Es sind nur Kreuzsummen erfasst. Die WDSF verlangt die Kreuze jedes Wertungsrichters.").arg(name));
            return plan;
        }
        Senderunde s;
        s.index = i;
        s.redance = istHoffnungsrunde(t, i);
        if (!s.redance && r.bezeichnung == "Redance") {
            // Wer an ihr vorbei weiterkam, steht erst mit der nächsten Runde fest.
            hinweis(WdsfHochlader::tr("%1: wird erst gesendet, wenn die nächste Runde angelegt ist.").arg(name));
            redanceOffen = true;
            break;
        }
        nummer += !s.redance;
        s.nummer = nummer;
        s.name = s.redance ? QStringLiteral("R") : istPlatzierungsrunde(r) ? QStringLiteral("F") : QString::number(nummer);
        if (s.name.size() > 1) {
            halt(WdsfHochlader::tr("Das Turnier hat mehr als neun Runden vor der Endrunde. Die WDSF kennt dafür keinen Namen."));
            return plan;
        }
        for (const std::string &tanz : effektiveTaenze(t, r)) {
            const QString wdsf = wdsfTanzname(t, tanz);
            if (wdsf.isEmpty())
                halt(WdsfHochlader::tr("Den Tanz „%1“ kann das Programm keinem Namen der WDSF zuordnen.").arg(qs(tanz)));
            s.taenze << wdsf;
        }
        runden.push_back(s);
        plan.runden << s.name;
        letzteVollstaendige = i;
    }
    if (runden.empty()) {
        halt(WdsfHochlader::tr("Es gibt noch keine vollständig gewertete Runde."));
        return plan;
    }

    // --- Kennungen der Wertungsrichter ---------------------------------------------
    QHash<int, int> offizielle; // Wertungsrichter-ID → Kennung bei der WDSF
    int chair = 0;
    for (const WdsfOffizielleneintrag &e : t.wdsfZuordnung.offizielle) {
        if (e.wertungsrichterId && !offizielle.contains(e.wertungsrichterId))
            offizielle.insert(e.wertungsrichterId, e.id);
        if (e.funktionaerId && e.funktionaerId == t.rollen.chairmanId && !chair)
            chair = e.id;
    }
    // Die Zahl der Wertungsrichter soll bei der WDSF gleich bleiben (Annahme, docs/schnittstelle-wdsf.md): Wer ohne Ersatz
    // ausfiel, bleibt gemeldet, soweit er in einer der Runden im Wertungsgericht stand.
    std::vector<int> gesendet, ohneErsatz;
    for (const Senderunde &s : runden)
        for (int id : effektiveWertungsrichter(t, t.runden[static_cast<std::size_t>(s.index)]))
            if (!enthaelt(gesendet, id))
                gesendet.push_back(id);
    for (const Gerichtswechsel &w : t.ablauf.gerichtswechsel) // mitten in einer Runde gestrichen: Dort steht er nicht mehr im Gericht
        if (!enthaelt(gesendet, w.altId) && std::ranges::any_of(runden, [&](const Senderunde &s) { return s.index == w.gestrichen.runde; }))
            gesendet.push_back(w.altId);
    for (Senderunde &s : runden) {
        const Runde &r = t.runden[static_cast<std::size_t>(s.index)];
        const std::vector<int> &da = effektiveWertungsrichter(t, r);
        for (int id : ausgefalleneOhneErsatz(t, s.index))
            if (enthaelt(gesendet, id) && !enthaelt(da, id))
                s.ausgefallen.push_back(id);
        std::vector<int> alle = s.ausgefallen;
        if (istAjsRunde(r))
            std::ranges::copy_if(da, std::back_inserter(alle), [&](int id) { return ajsAusgefallen(r.ajs, id); });
        for (int id : alle)
            if (!enthaelt(ohneErsatz, id) && !wertungsrichterErsetzt(t, id))
                ohneErsatz.push_back(id);
    }
    for (int id : ohneErsatz)
        if (const auto w = std::ranges::find(v.wertungsrichter, id, &Wertungsrichter::id); w != v.wertungsrichter.end())
            hinweis(WdsfHochlader::tr("Wertungsrichter %1 ist ohne Ersatz ausgefallen und bleibt bei der WDSF gemeldet. Bei absoluter Wertung "
                                      "geht für ihn 0 („nicht gewertet“) hinaus, in Kreuzrunden kein Kreuz, in der Endrunde kein Platz. Ob die WDSF "
                                      "das annimmt, ist nicht bestätigt.").arg(qs(w->kennung + " " + w->name)));
    for (int id : gesendet)
        if (!offizielle.contains(id)) {
            const auto w = std::ranges::find(v.wertungsrichter, id, &Wertungsrichter::id);
            halt(WdsfHochlader::tr("Wertungsrichter %1 ist bei der WDSF für diesen Wettbewerb nicht gemeldet oder noch nicht zugeordnet.")
                     .arg(w == v.wertungsrichter.end() ? QString::number(id) : qs(w->kennung + " " + w->name)));
        }

    // --- Plätze --------------------------------------------------------------------
    // Ist nach der letzten vollständigen Runde schon eine weitere angelegt, stehen die
    // Ausgeschiedenen fest. Für die Rechnung tritt an die Stelle aller offenen Runden
    // eine leere mit denselben Paaren: Sie belegt die Plätze davor.
    const Regelwerk regeln = regelnDesTurniers(v, t);
    QHash<int, int> plaetze; // Startnummer → Platz
    // Fehlen in der Runde danach noch die Besten (erst die Redance ist angelegt), wären „ausgeschieden“ und „weiter“ vertauscht.
    const bool weiterOffen = redanceOffen || folgerundeOhneBeste(t, letzteVollstaendige);
    {
        Turnier k = t;
        if (letzteVollstaendige + 1 < anzahl) {
            const std::vector<int> spaeter = nummernSpaetererRunden(t, letzteVollstaendige);
            k.stichrunden.clear();
            k.runden.resize(static_cast<std::size_t>(letzteVollstaendige) + 1);
            Runde offen;
            offen.art = Rundenart::Zwischenrunde;
            offen.startnummern = spaeter;
            offen.zuQualifizieren = 1;
            k.runden.push_back(offen);
            normalisiere(k);
        }
        for (const Ergebniszeile &z : gesamtergebnisImTurnier(k, regeln).zeilen) {
            if (z.platz.ohnePlatz() || z.letzteRunde < 0 || z.letzteRunde > letzteVollstaendige || (weiterOffen && z.letzteRunde == letzteVollstaendige))
                continue;
            // Nach der letzten angelegten Auswahlrunde ist noch offen, wer weiterkommt.
            if (z.letzteRunde + 1 < anzahl || istPlatzierungsrunde(t.runden[static_cast<std::size_t>(z.letzteRunde)]))
                plaetze.insert(z.startnummer, z.platz.von);
        }
        if (weiterOffen || (letzteVollstaendige + 1 == anzahl && !platzierungErreicht(t)))
            hinweis(WdsfHochlader::tr("Nach der letzten Runde ist noch nicht entschieden, wer weiterkommt. Ihre Paare werden ohne Platz gesendet."));
    }

    // --- Runden je Paar ------------------------------------------------------------
    const std::vector<int> dq = disqualifizierte(t);
    const auto baueRunde = [&](const Senderunde &s, const Meldung &m, bool gesetzt) {
        const Runde &r = t.runden[static_cast<std::size_t>(s.index)];
        const std::vector<int> &richter = effektiveWertungsrichter(t, r);
        const bool ajs = istAjsRunde(r);
        const bool platz = istPlatzierungsrunde(r) && !ajs;
        const auto stelle = std::find(r.startnummern.begin(), r.startnummern.end(), m.startnummer) - r.startnummern.begin();
        const auto si = static_cast<std::size_t>(stelle);
        const std::vector<TanzWertungen> endrunde = platz ? werteEndrundeImTurnier(t, r).wertungen : std::vector<TanzWertungen>();
        WdsfRunde w;
        w.name = s.name;
        const bool skating = ajs && ajsMitSkating(r.ajs.regeln);
        const char *artAjs = skating ? "onScaleSkating" : "onScale3";
        if (ajs && !skating)
            w.maxAbweichung = r.ajs.toleranz / 100.0;
        if (skating && !istPlatzierungsrunde(r)) {
            w.weiter = r.schnitt;
            if (r.zuQualifizieren != r.schnitt) // nur wenn ein Gleichstand mehr oder weniger Paare weiterbringt
                w.kreuzeVerlangt = r.zuQualifizieren;
        }
        for (int ti = 0; ti < s.taenze.size(); ++ti) {
            const auto d = static_cast<std::size_t>(ti);
            WdsfTanz tanz;
            tanz.name = s.taenze.at(ti);
            const bool zweiWerte = ajs && (r.ajs.regeln.immerZweiWerte || ajsTanzart(r, ti) == AjsTanzart::Solo);
            tanz.gruppentanz = ajs && !zweiWerte;
            for (std::size_t k = 0; k < richter.size(); ++k) {
                const int offizieller = offizielle.value(richter[k]);
                if (gesetzt) { // ein Eintrag von jedem Wertungsrichter für jeden Tanz
                    WdsfWertung e = wertung(ajs ? artAjs : "mark", offizieller);
                    e.gesetzt = true;
                    tanz.wertungen << e;
                } else if (ajs) {
                    const AjsEintrag *e = ajsWertung(r.ajs, ti, m.startnummer, richter[k]);
                    const bool aus = ajsAusgefallen(r.ajs, richter[k]); // ohne Ersatz: 0 heißt bei der WDSF „nicht gewertet“ und zählt nicht mit
                    if ((!e && !aus) || feldDurchAusfall(r, ti, static_cast<int>(stelle)))
                        continue;
                    WdsfWertung x = wertung(artAjs, offizieller);
                    for (const AjsKomponentenregel &regel : r.ajs.regeln.komponenten) {
                        if (!skating && (regel.gruppe != ajsGruppeVon(r.ajs, richter[k]) || (!zweiWerte && regel.wert != 0)))
                            continue; // im Gruppentanz ein Wert für beide Komponenten, bei der WDSF unter der ersten
                        // AJS 24: alle vier Komponenten, zusammengefasste mit demselben Wert.
                        const int wert = aus ? 0 : ajsWert(e, skating ? ajsSpalteDerKomponente(r.ajs, ti, regel) : regel.wert);
                        static const QHash<QString, QString> namen{{QStringLiteral("TQ"), QStringLiteral("tq")}, {QStringLiteral("MM"), QStringLiteral("mm")},
                                                                   {QStringLiteral("PS"), QStringLiteral("ps")}, {QStringLiteral("TS"), QStringLiteral("ps")},
                                                                   {QStringLiteral("CP"), QStringLiteral("cp")}};
                        const QString name = namen.value(qs(regel.kuerzel));
                        if (name.isEmpty())
                            halt(WdsfHochlader::tr("Die Komponente „%1“ der absoluten Wertung kann das Programm der WDSF nicht zuordnen.").arg(qs(regel.kuerzel)));
                        else if (wert >= 0)
                            x.komponenten.insert(name, wert / 100.0);
                    }
                    if (!x.komponenten.isEmpty())
                        tanz.wertungen << x;
                } else if (platz) {
                    WdsfWertung e = wertung("final", offizieller);
                    e.platz = d < endrunde.size() && si < endrunde[d].size() && k < endrunde[d][si].size() ? endrunde[d][si][k] : 0;
                    tanz.wertungen << e;
                } else if (d < r.wertungen.size() && si < r.wertungen[d].size() && k < r.wertungen[d][si].size() && r.wertungen[d][si][k] != 0
                           && !feldDurchAusfall(r, ti, static_cast<int>(stelle))) {
                    tanz.wertungen << wertung("mark", offizieller);
                }
            }
            if (gesetzt) // auch von denen, die nicht mehr im Wertungsgericht stehen
                for (int id : s.ausgefallen) {
                    WdsfWertung e = wertung(ajs ? artAjs : "mark", offizielle.value(id));
                    e.gesetzt = true;
                    tanz.wertungen << e;
                }
            else if (skating && !feldDurchAusfall(r, ti, static_cast<int>(stelle))) // vor der Runde ausgefallen: 0 wie bei einem Ausfall mittendrin
                for (int id : s.ausgefallen) {
                    WdsfWertung e = wertung(artAjs, offizielle.value(id));
                    e.komponenten = {{"tq", 0.0}, {"mm", 0.0}, {"ps", 0.0}, {"cp", 0.0}};
                    tanz.wertungen << e;
                }
            if (const int abzug = ajs && !gesetzt ? ajsAbzug(r.ajs, ti, m.startnummer) : 0; abzug > 0) {
                if (!chair)
                    halt(WdsfHochlader::tr("%1: Es gibt Abzüge der Chairperson, sie ist aber keinem Offiziellen der WDSF zugeordnet.").arg(qs(rundenName(t, s.index))));
                WdsfWertung e = wertung("onScale3", chair);
                e.komponenten.insert(QStringLiteral("reduction"), abzug / 1000.0);
                tanz.wertungen << e;
                hinweis(WdsfHochlader::tr("Abzüge der Chairperson gehen als eigene Wertung mit ihrer Kennung mit. Bitte auf der Seite der WDSF nachsehen."));
            }
            w.taenze << tanz;
        }
        return w;
    };

    QSet<int> kennungen;
    for (const Meldung &m : t.meldungen) {
        const Starter *starter = findeStarter(v, m.starterId);
        const QString wer = QStringLiteral("%1 %2").arg(m.startnummer).arg(starter ? qs(anzeigename(*starter)) : QString()).trimmed();
        WdsfTeilnehmeraenderung a;
        a.art = !starter || starter->art == StarterArt::Paar ? WdsfTeilnehmerart::Paar
                : starter->art == StarterArt::Team           ? WdsfTeilnehmerart::Team
                                                             : WdsfTeilnehmerart::Einzel;
        a.id = m.wdsfTeilnehmer;
        a.wettbewerb = plan.wettbewerb;
        a.startnummer = m.startnummer;

        // Getanzt hat, wer in irgendeiner Runde steht und nicht schon vor deren erstem Tanz ausfiel.
        int erste = -1; // erste Runde des Paares, auch eine noch offene
        for (int i = 0; i < anzahl && erste < 0; ++i)
            if (enthaelt(t.runden[static_cast<std::size_t>(i)].startnummern, m.startnummer))
                erste = i;
        const Rundenausfall *nieDa = erste >= 0 ? ausfallVorBeginn(t.runden[static_cast<std::size_t>(erste)], m.startnummer) : nullptr;
        const bool freilos = erste < 0 && startet(m) && m.gesetztFuerRunde >= 2; // steigt erst später ein

        if (enthaelt(dq, m.startnummer)) {
            a.status = QStringLiteral("Disqualified");
            hinweis(WdsfHochlader::tr("Disqualifizierte Paare: Die WDSF löscht mit diesem Status Platz und Wertungen des Paares. Welchen Platz sie dort "
                          "bekommen, beschreibt die Schnittstelle nicht."));
        } else if (nieDa && nieDa->art == Ausfallart::NichtAngetreten) {
            a.status = nieDa->entschuldigt ? QStringLiteral("Excused") : QStringLiteral("Noshow");
        } else if (nieDa) {
            a.status = QStringLiteral("Withdrawn");
        } else if (erste >= 0 || freilos) {
            a.status = QStringLiteral("Present");
        } else if (m.status == Meldestatus::Abgemeldet) {
            a.status = QStringLiteral("Withdrawn");
        } else if (m.anwesenheit == Anwesenheit::FehltEntschuldigt) {
            a.status = QStringLiteral("Excused");
        } else if (m.anwesenheit == Anwesenheit::FehltUnentschuldigt) {
            a.status = QStringLiteral("Noshow");
        } else {
            hinweis(WdsfHochlader::tr("%1 ist gemeldet, steht aber in keiner Runde; wird nicht gesendet.").arg(wer));
            continue;
        }
        const bool dabei = a.status == QLatin1String("Present");
        if (a.id <= 0) {
            if (dabei)
                halt(WdsfHochlader::tr("%1 hat bei der WDSF keine Kennung in diesem Wettbewerb. Bitte dort melden und die Startliste neu übernehmen.").arg(wer));
            else
                hinweis(WdsfHochlader::tr("%1 (%2) hat bei der WDSF keine Kennung in diesem Wettbewerb; wird nicht gesendet.").arg(wer, statusText(a.status)));
            continue;
        }
        if (kennungen.contains(a.id)) {
            halt(WdsfHochlader::tr("%1 teilt sich die Kennung der WDSF mit einem anderen Starter. Bitte die Startliste neu übernehmen.").arg(wer));
            continue;
        }
        kennungen.insert(a.id);
        if (istGesperrt(v, m.starterId))
            hinweis(WdsfHochlader::tr("%1 ist vorläufig gesperrt und wird trotzdem mit Namen gemeldet. Soll der Name vorerst nicht erscheinen, bitte vor dem Hochladen mit der WDSF sprechen.").arg(wer));

        QStringList namen;
        if (dabei) {
            QList<WdsfRunde> l;
            for (std::size_t n = 0; n < runden.size(); ++n) {
                const Senderunde &s = runden[n];
                const Runde &r = t.runden[static_cast<std::size_t>(s.index)];
                const bool tanzt = enthaelt(r.startnummern, m.startnummer);
                // Freilos der Sternregel: vor dem Einstieg; in der Redance auch, wer direkt qualifiziert ist.
                const bool gesetzt = !tanzt
                                     && ((startet(m) && m.gesetztFuerRunde > s.nummer && (erste < 0 || erste > s.index))
                                         || (s.redance && enthaelt(nummernSpaetererRunden(t, s.index), m.startnummer)));
                if (!tanzt && !gesetzt)
                    continue;
                l << baueRunde(s, m, gesetzt);
                namen << (gesetzt ? WdsfHochlader::tr("%1 (gesetzt)").arg(s.name) : s.name);
                if (tanzt)
                    for (const Rundenausfall &x : r.ausfaelle)
                        if (x.startnummer == m.startnummer)
                            hinweis(istPlatzierungsrunde(r) && !istAjsRunde(r)
                                        ? WdsfHochlader::tr("%1 ist in der Endrunde ausgefallen; gesendet werden ab dann die letzten Plätze, wie das Programm sie rechnet.").arg(wer)
                                        : WdsfHochlader::tr("%1 ist in Runde %2 ausgefallen; für die Tänze ab dann werden keine Wertungen gesendet.").arg(wer, s.name));
                if (tanzt && !r.lifts.empty())
                    hinweis(WdsfHochlader::tr("Die Wertung „L“ (Lift) kennt die Schnittstelle nicht; gesendet wird der letzte Platz, wie das Programm ihn rechnet."));
            }
            a.runden = l;
            a.platz = plaetze.value(m.startnummer, 0);
        }
        plan.teilnehmer << a;
        plan.schritte << (!dabei            ? QStringLiteral("%1: %2").arg(wer, statusText(a.status))
                          : *a.platz > 0 ? WdsfHochlader::tr("%1: Platz %2, Runden %3").arg(wer).arg(*a.platz).arg(namen.join(QStringLiteral(", ")))
                                         : WdsfHochlader::tr("%1: noch ohne Platz, Runden %2").arg(wer, namen.join(QStringLiteral(", "))));
    }
    if (!plan.hindernisse.isEmpty()) {
        plan.teilnehmer.clear();
        plan.schritte.clear();
    }
    return plan;
}

// --- Senden -------------------------------------------------------------------

bool wdsfFehlerNurEintrag(const WdsfFehler &f)
{
    // Wettbewerb abgeschlossen (3002, 3003) oder Auswerter ohne Rechte (9500 bis 9503): trifft alle.
    const int n = f.nummer;
    return (f.art == WdsfFehler::Art::Abgewiesen && n != 3002 && n != 3003 && !(n >= 9500 && n <= 9503))
           || f.art == WdsfFehler::Art::NichtGefunden;
}

WdsfNummernpruefung pruefeStartnummern(const WdsfUploadplan &plan, const QList<WdsfTeilnehmer> &beiDerWdsf)
{
    WdsfNummernpruefung p;
    QHash<int, WdsfTeilnehmer> dort;
    QSet<int> imPlan;
    for (const WdsfTeilnehmeraenderung &a : plan.teilnehmer)
        imPlan.insert(a.id);
    for (const WdsfTeilnehmer &t : beiDerWdsf) {
        dort.insert(t.id, t);
        if (!imPlan.contains(t.id) && (t.platz > 0 || t.status == QLatin1String("Registered") || t.status == QLatin1String("Present")))
            p.nurBeiDerWdsf << t;
    }
    const auto halter = [&](const WdsfTeilnehmeraenderung &a) -> const WdsfTeilnehmer * {
        if (a.startnummer > 0)
            for (auto it = dort.cbegin(); it != dort.cend(); ++it)
                if (it->startnummer == a.startnummer && it->id != a.id)
                    return &*it;
        return nullptr;
    };
    QList<int> offen;
    for (int i = 0; i < plan.teilnehmer.size(); ++i)
        offen << i;
    for (bool weiter = true; weiter;) {
        weiter = false;
        QList<int> spaeter;
        for (int i : std::as_const(offen)) {
            const WdsfTeilnehmeraenderung &a = plan.teilnehmer.at(i);
            if (halter(a)) {
                spaeter << i;
                continue;
            }
            WdsfTeilnehmer &t = dort[a.id];
            t.id = a.id;
            if (a.startnummer > 0)
                t.startnummer = a.startnummer;
            p.reihenfolge << i;
            weiter = true;
        }
        offen = spaeter;
    }
    for (int i : std::as_const(offen)) {
        const WdsfTeilnehmeraenderung &a = plan.teilnehmer.at(i);
        const WdsfTeilnehmer *h = halter(a);
        p.konflikte << WdsfNummernkonflikt{a.id, a.startnummer,
                                           WdsfHochlader::tr("Startnummer %1 trägt bei der WDSF: %2. Nicht gesendet: %3")
                                               .arg(QString::number(a.startnummer), h->name.isEmpty() ? QString::number(h->id) : h->name,
                                                    plan.schritte.value(i))};
    }
    return p;
}

WdsfUploadplan ohneKonflikte(const WdsfUploadplan &plan, const QList<WdsfNummernkonflikt> &konflikte)
{
    WdsfUploadplan p = plan;
    for (qsizetype i = p.teilnehmer.size(); i-- > 0;)
        if (std::ranges::any_of(konflikte, [&](const WdsfNummernkonflikt &k) { return k.teilnehmer == p.teilnehmer.at(i).id; })) {
            p.teilnehmer.removeAt(i);
            if (i < p.schritte.size())
                p.schritte.removeAt(i);
        }
    return p;
}

WdsfHochlader::WdsfHochlader(WdsfClient &client, QObject *eltern) : QObject(eltern), m_client(client) {}

void WdsfHochlader::starte(const WdsfUploadplan &plan)
{
    if (m_laeuft)
        return;
    m_plan = plan;
    m_ergebnis = {};
    m_stelle = 0;
    m_serverfehler = 0;
    m_stopp = false;
    m_laeuft = true;
    if (!plan.moeglich()) {
        m_plan.teilnehmer.clear();
        QMetaObject::invokeMethod(this, [this] { beende(tr("Es gibt nichts zu senden.")); }, Qt::QueuedConnection);
        return;
    }
    emit fortschritt(0, static_cast<int>(m_plan.teilnehmer.size()));
    if (!m_client.schreibenErlaubt())
        return naechster(); // meldet den Grund, ohne etwas abzurufen
    const QPointer<WdsfHochlader> ich(this);
    m_client.teilnehmerliste(m_plan.wettbewerb, [ich, this](const WdsfErgebnis<QList<WdsfTeilnehmer>> &e) {
        if (!ich)
            return;
        if (!e.ok())
            return beende(tr("Die Startnummern bei der WDSF lassen sich nicht prüfen, es wurde nichts gesendet. %1").arg(e.fehler.text));
        ordne(pruefeStartnummern(m_plan, e.wert));
    });
}

void WdsfHochlader::ordne(const WdsfNummernpruefung &pruefung)
{
    m_ergebnis.nurBeiDerWdsf = pruefung.nurBeiDerWdsf;
    if (!pruefung.konflikte.isEmpty()) {
        m_ergebnis.nummernkonflikte = pruefung.konflikte;
        return beende(tr("Startnummern sind bei der WDSF an andere Teilnehmer vergeben, es wurde nichts gesendet."));
    }
    WdsfUploadplan geordnet = m_plan;
    geordnet.teilnehmer.clear();
    geordnet.schritte.clear();
    for (int i : pruefung.reihenfolge) {
        geordnet.teilnehmer << m_plan.teilnehmer.at(i);
        geordnet.schritte << m_plan.schritte.value(i);
    }
    m_plan = geordnet;
    naechster();
}

void WdsfHochlader::abbrechen()
{
    m_stopp = true;
}

void WdsfHochlader::naechster()
{
    if (m_stelle >= m_plan.teilnehmer.size())
        return beende({});
    if (m_stopp)
        return beende(tr("Auf Wunsch abgebrochen."));
    const QPointer<WdsfHochlader> ich(this);
    m_client.aendereTeilnehmer(m_plan.teilnehmer.at(m_stelle), [ich, this](const WdsfErgebnis<WdsfStatus> &e) {
        if (!ich)
            return;
        if (e.ok()) {
            ++m_ergebnis.gesendet;
            m_serverfehler = 0;
        } else {
            const bool server = e.fehler.art == WdsfFehler::Art::Server;
            if (!server && !wdsfFehlerNurEintrag(e.fehler))
                return beende(e.fehler.text);
            m_ergebnis.nummerVergeben = m_ergebnis.nummerVergeben || e.fehler.nummer == 1014;
            const QString zeile = QStringLiteral("%1 – %2").arg(m_plan.schritte.value(m_stelle), e.fehler.text);
            m_ergebnis.fehler << zeile;
            // Ein Serverfehler kann an diesem einen Eintrag liegen; erst drei hintereinander beenden den Lauf.
            m_serverfehler = server ? m_serverfehler + 1 : 0;
            if (m_serverfehler >= 3) {
                ++m_stelle;
                return beende(zeile);
            }
        }
        ++m_stelle;
        emit fortschritt(static_cast<int>(m_stelle), static_cast<int>(m_plan.teilnehmer.size()));
        if (ich)
            naechster();
    });
}

void WdsfHochlader::beende(const QString &abbruch)
{
    m_laeuft = false;
    m_ergebnis.abbruch = abbruch;
    m_ergebnis.offen = static_cast<int>(m_plan.teilnehmer.size() - m_stelle);
    emit fertig(m_ergebnis);
}

} // namespace tz
