#include "ergebniszeilen.h"

#include "anzeigenamen.h"
#include "namenstext.h"
#include "starterbezeichnung.h"

#include "kern/ablauf.h"
#include "kern/fundstellen.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "server/monitorfolge.h" // turnierTitel

#include <algorithm>
#include <cmath>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

QString tanzKuerzel(const std::string &name)
{
    const QString kurz = anzeigeTanzkuerzel(name);
    return kurz.isEmpty() ? qs(name).left(3) : kurz;
}

} // namespace

QString zahlText(double wert)
{
    if (std::fabs(wert - std::round(wert)) < 1e-9)
        return QString::number(static_cast<long long>(std::llround(wert)));
    return QString::number(wert, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(','));
}

QString platzText(double platz, int anzahlGleich)
{
    if (anzahlGleich <= 1)
        return zahlText(platz) + QLatin1Char('.');
    const double halb = (anzahlGleich - 1) / 2.0;
    return QStringLiteral("%1.–%2.").arg(zahlText(platz - halb), zahlText(platz + halb));
}

// ---------------------------------------------------------------------------
// Zeilen einer Platzierungsrunde
// ---------------------------------------------------------------------------

Endrundenzeilen::Endrundenzeilen(const Veranstaltung &v, const Turnier &t, const Runde &r, const Endrundenauswertung &a)
    : m_v(v), m_t(t), m_r(r), m_e(a.ergebnis), m_punkte(istAjsPunkterunde(r)),
      m_absolut(m_punkte ? werteAjsRunde(t, r) : AjsAuswertung()),
      m_gesamt(gesamtergebnisImTurnier(t, regelnDesTurniers(v, t))), // C 16.2.2 / C 19.1, ein Auswertungsweg
      m_imGesamt(plaetzeImGesamt(m_gesamt, static_cast<int>(&r - t.runden.data())))
{
    // Disqualifizierte hinter den platzierten Paaren (C 19.1), Plätze unverändert; ohne Paare, die nie auf der Fläche standen.
    for (std::size_t i : endrundenAnzeigefolge(t, r, m_e.plaetze))
        m_folge.push_back(i);
    sammleStichrunde();
    ordneNachStichrunde();
}

// Stichrunde um Platz 1 (kern/stichrunde.h): wo sie entschieden hat, gilt der Platz des
// Gesamtergebnisses, wie in der gedruckten Ergebnisliste (druck/listen.cpp).
void Endrundenzeilen::sammleStichrunde()
{
    for (const Ergebniszeile &x : m_gesamt.zeilen)
        if (x.nachStichrunde && x.status == Ergebnisstatus::Platziert && !x.platz.ohnePlatz())
            m_durchStichrunde[x.startnummer] = x.platz;
}

// Die betroffenen Zeilen stehen danach geordnet, alle übrigen bleiben unverändert.
void Endrundenzeilen::ordneNachStichrunde()
{
    const auto nummer = [this](std::size_t i) { return m_r.startnummern[i]; };
    std::vector<std::size_t> stellen;
    std::vector<std::size_t> block;
    for (std::size_t k = 0; k < m_folge.size(); ++k)
        if (m_durchStichrunde.count(nummer(m_folge[k]))) {
            stellen.push_back(k);
            block.push_back(m_folge[k]);
        }
    std::stable_sort(block.begin(), block.end(), [&](std::size_t x, std::size_t y) {
        return m_durchStichrunde.at(nummer(x)).von < m_durchStichrunde.at(nummer(y)).von;
    });
    for (std::size_t k = 0; k < stellen.size(); ++k)
        m_folge[stellen[k]] = block[k];
}

std::vector<Endrundenzeile> Endrundenzeilen::zeilen() const
{
    std::vector<Endrundenzeile> z;
    for (std::size_t i : m_folge)
        z.push_back(zeile(i));
    return z;
}

// Kommt eine Startnummer mehrfach vor, gilt die letzte Zeile.
const Ergebniszeile *Endrundenzeilen::gesamtzeile(int startnummer) const
{
    const auto z = std::find_if(m_gesamt.zeilen.rbegin(), m_gesamt.zeilen.rend(),
                                [startnummer](const Ergebniszeile &x) { return x.startnummer == startnummer; });
    return z == m_gesamt.zeilen.rend() ? nullptr : &*z;
}

Endrundenzeile Endrundenzeilen::zeile(std::size_t i) const
{
    Endrundenzeile z;
    z.startnummer = m_r.startnummern[i];
    const Ergebniszeile *g = gesamtzeile(z.startnummer);
    const bool dq = g && g->status == Ergebnisstatus::Disqualifiziert;
    const auto sr = m_durchStichrunde.find(z.startnummer);
    z.nachStichrunde = !dq && sr != m_durchStichrunde.end() && sr->second.von == sr->second.bis;
    z.platz = platzfeld(i, dq);
    setzePaar(z);
    setzeWerte(z, i);
    setzeRegel(z, m_e.plaetze[i]);
    const int geschlagen = g ? g->geschlagen : -1;
    z.geschlagen = geschlagen < 0 ? tr("–") : QString::number(geschlagen);
    return z;
}

// Platz des Gesamtergebnisses: nach Stichrunde und Disqualifikation (WDSF: aufgerückt) wie im Ausdruck.
QString Endrundenzeilen::platzfeld(std::size_t i, bool disqualifiziert) const
{
    const auto im = m_imGesamt.find(m_r.startnummern[i]);
    if (im != m_imGesamt.end()) {
        const QString platz = platzText((im->second.von + im->second.bis) / 2.0, im->second.bis - im->second.von + 1);
        return disqualifiziert ? platz + QLatin1Char(' ') + tr("D") : platz;
    }
    if (disqualifiziert)
        return tr("D");
    const Endplatz &p = m_e.plaetze[i];
    const auto gleich = std::count_if(m_e.plaetze.begin(), m_e.plaetze.end(), [&p](const Endplatz &o) { return o.platz == p.platz; });
    return platzText(p.platz + plaetzeVorDerEndrunde(m_t, m_r), static_cast<int>(gleich));
}

// Wortlaut wie im Ergebnis der Webseiten (html/htmlexport.cpp): Verletzung neutral als Aufgabe.
static QString ausfallvermerk(const Rundenausfall &a, const std::vector<std::string> &taenze)
{
    QString s;
    switch (a.art) {
    case Ausfallart::NichtAngetreten: s = Endrundenzeilen::tr("nicht angetreten"); break;
    case Ausfallart::Aufgabe:
    case Ausfallart::Verletzung: s = Endrundenzeilen::tr("Aufgabe"); break;
    case Ausfallart::Disqualifikation: return Endrundenzeilen::tr("disqualifiziert");
    }
    if (a.abTanz > 0 && a.abTanz < static_cast<int>(taenze.size()))
        s = Endrundenzeilen::tr("%1 ab %2").arg(s, anzeigeTanz(taenze[static_cast<std::size_t>(a.abTanz)]));
    return s;
}

void Endrundenzeilen::setzePaar(Endrundenzeile &z) const
{
    const Starter *s = starterMitNummer(m_v, m_t, z.startnummer);
    z.paar = s ? paarName(*s) : tr("(nicht in der Startliste)");
    const auto a = std::find_if(m_r.ausfaelle.begin(), m_r.ausfaelle.end(),
                                [&z](const Rundenausfall &x) { return x.startnummer == z.startnummer; });
    if (a == m_r.ausfaelle.end())
        return;
    const QString vermerk = ausfallvermerk(*a, effektiveTaenze(m_t, m_r));
    z.paar = QStringLiteral("%1 (%2)").arg(z.paar, vermerk);
    z.paarHinweis = vermerk + QLatin1Char('\n')
                    + (a->begruendung.empty() ? tr("Kein Grund eingetragen.") : tr("Grund: %1").arg(qs(a->begruendung)));
}

void Endrundenzeilen::setzeWerte(Endrundenzeile &z, std::size_t i) const
{
    for (std::size_t d = 0; d < m_e.tanzplaetze.size(); ++d)
        z.taenze << (m_punkte ? anzeigeZahl(ajsPunkteText(m_absolut.paare[i].taenze[d].summe)) : zahlText(m_e.tanzplaetze[d][i]));
    z.summe = m_punkte ? anzeigeZahl(ajsPunkteText(m_absolut.paare[i].gesamt)) : zahlText(m_e.plaetze[i].summe);
}

void Endrundenzeilen::setzeRegel(Endrundenzeile &z, const Endplatz &p) const
{
    const auto im = m_imGesamt.find(z.startnummer);
    z.regel = m_punkte ? QString() : QString::number(p.regel);
    if (z.nachStichrunde)
        z.regel = tr("SR");
    else if (p.geteilt && (im == m_imGesamt.end() || im->second.geteilt()))
        z.regel += tr(" · geteilt");
    if (z.nachStichrunde)
        z.regelHinweis = tr("Gleichstand auch nach Regel 11, entschieden durch die Stichrunde um Platz 1");
    else if (p.regel > 9)
        z.regelHinweis = tr("Gleichstand in der Summe, entschieden nach Regel %1").arg(p.regel);
}

// ---------------------------------------------------------------------------
// Spalten, kurze Fassungen und was noch fehlt
// ---------------------------------------------------------------------------

std::vector<Ergebnisspalte> Ergebnistext::spalten(const Runde &r) const
{
    const bool punkte = istAjsPunkterunde(r); // Punkte statt Tanzplätzen, keine Skating-Regel
    // Starterbezeichnung (Schritt 8): „des Paares“/„Paarname“ abweichend neutral.
    const bool abweichend = starterAbweichend(m_v, m_t);
    std::vector<Ergebnisspalte> s{
        {tr("Platz"), tr("Platz im Endergebnis; D = disqualifiziert")},
        {tr("Nr."), abweichend ? tr("Startnummer") : tr("Startnummer des Paares")},
        {starterText(m_v, m_t, tr("Paar")), abweichend ? tr("Name und Verein") : tr("Paarname und Verein")}};
    for (const auto &tanz : effektiveTaenze(m_t, r))
        s.push_back({tanzKuerzel(tanz), anzeigeTanz(tanz)});
    s.push_back({punkte ? tr("Punkte") : tr("Summe"), punkte ? tr("Summe der Punkte über alle Tänze; höher ist besser")
                                                             : tr("Summe der Platzierungen über alle Tänze; niedriger ist besser")});
    s.push_back({tr("Regel"),
                 tr("Angewandte Skating-Regel: 9 = Summe der Tanzplätze, 10/11 = Gleichstand aufgelöst, SR = durch Stichrunde entschieden"), punkte});
    // Der Satz beginnt mit der Abkürzung der gedruckten Spalte („Geschl. = …“).
    s.push_back({tr("Geschlagen"), kernText(geschlagenHinweis(regelnDesTurniers(m_v, m_t))).section(QStringLiteral(" = "), 1)});
    return s;
}

QString Ergebnistext::ohneWertung(const Runde *r) const
{
    if (!r)
        return tr("Noch keine Endrunde angelegt.");
    if (r->startnummern.empty() || effektiveTaenze(m_t, *r).empty() || effektiveWertungsrichter(m_t, *r).empty())
        return starterText(m_v, m_t, tr("Endrunde ohne Paare, Tänze oder Wertungsrichter."));
    return {};
}

QString Ergebnistext::nichtAuswertbar(const Endrundenauswertung &a)
{
    if (a.auswertbar)
        return {};
    return a.vollstaendig ? tr("Ergebnis folgt, sobald alle Wertungen gültig sind "
                               "(%1 offene Hinweise).")
                                .arg(a.fehler.size())
                          : tr("Ergebnis folgt, sobald alle Wertungen vollständig sind.");
}

QString Ergebnistext::wartetAuf(const Turnier &fuehrend)
{
    return tr("Gemeinsam getanzt mit „%1“. Das Ergebnis folgt, sobald dort die Endrunde ausgewertet ist.")
        .arg(anzeigeBezeichnung(qs(turnierTitel(fuehrend))));
}

std::vector<Kurzzeile> Ergebnistext::partnerzeilen() const
{
    std::vector<Kurzzeile> zeilen;
    for (const Ergebniszeile &z : endstandDesTurniers(m_v, m_t).ergebnis.zeilen)
        zeilen.push_back({qs(platzMitStatus(z)).remove(u'.'), z.startnummer, std::max(-1, z.geschlagen)});
    return zeilen;
}

std::vector<Kurzzeile> Ergebnistext::sichtungszeilen() const
{
    const std::map<int, std::string> klassen = sichtungsklassen(m_t);
    std::vector<Kurzzeile> zeilen;
    for (const Ergebniszeile &z : nachKlassen(m_t, gesamtergebnisImTurnier(m_t, regelnDesTurniers(m_v, m_t))).zeilen) {
        const auto k = klassen.find(z.startnummer);
        zeilen.push_back({k == klassen.end() ? tr("–") : anzeigeBezeichnung(qs(k->second)), z.startnummer});
    }
    return zeilen;
}

} // namespace tz
