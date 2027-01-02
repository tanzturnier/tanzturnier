#include "html/seitenbau.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/annahmen.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/beschluss.h"
#include "kern/engine.h"
#include "kern/equality.h"
#include "kern/errechnetekombination.h"
#include "kern/freigabe.h"
#include "kern/gesamtergebnis.h"
#include "kern/kombiniert.h"
#include "kern/namensform.h"
#include "kern/paarsperre.h"
#include "kern/programm.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <QDate>
#include <QLocale>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace tz::htmlseiten {

bool Seitenbau::imUmfang(const Turnier &t) const
{
    switch (o_.umfang) {
    case HtmlUmfang::Veranstaltung: return true;
    case HtmlUmfang::Tag: return q(t.datum) == o_.tag;
    case HtmlUmfang::Turnier: {
        // Kombiniertes Turnier: die mitgeführten gehören dazu, ihr Stand ist der des führenden.
        const Turnier *f = fuehrendesTurnier(v_, t);
        return t.id == o_.turnierId || (f && f->id == o_.turnierId);
    }
    }
    return true;
}

QString Seitenbau::T(const char *de, const char *en) const
{
    const QString s = QString::fromUtf8(en_ ? en : de);
    if (bezeichnung_.standard())
        return s;
    return QString::fromStdString(mitStarterbezeichnung(s.toStdString(), bezeichnung_, en_));
}

bool Seitenbau::zurRunde(const Turnier &t, const Stichrunde &st, int ri)
{
    const int letzte = static_cast<int>(t.runden.size()) - 1;
    const bool finale = st.nachRunde >= 0 && st.nachRunde <= letzte && istPlatzierungsrunde(t.runden[static_cast<std::size_t>(st.nachRunde)]);
    return finale ? st.nachRunde == ri : ri == letzte;
}

QString Seitenbau::stichrundenVermerk(const Turnier &t, const Stichrunde &st) const
{
    const Regelwerk &regeln = regelnDesTurniers(v_, t);
    if (!en_)
        return q(stichrundenText(t, st, regeln));
    const Stichrundenbericht b = stichrundenBericht(t, st, regeln);
    if (!b.vorhanden)
        return {};
    auto nummern = [](const std::vector<int> &l) {
        QStringList n;
        for (int nr : l)
            n << QString::number(nr);
        return QStringLiteral("No. ") + n.join(QStringLiteral(", "));
    };
    QStringList reihe;
    for (const auto &[p, nr] : b.reihe)
        reihe << QStringLiteral("%1 No. %2").arg(platz(p)).arg(nr);
    const QString f = q(b.fundstelleGeteilt);
    if (b.zweck == Stichrundenzweck::PlatzEins) {
        QString x = (b.imErgebnis.von > 1 ? QStringLiteral("Dance-off for place %1 (skating): ").arg(b.imErgebnis.von) + QStringLiteral("%1.")
                                    : QStringLiteral("Dance-off for 1st place (skating): %1.")).arg(reihe.join(QStringLiteral(", ")));
        if (b.nochEine)
            x += QStringLiteral(" Still equal after the dance-off.");
        else if (b.platzEinsGeteilt && f.isEmpty())
            x += QStringLiteral(" Still equal after the dance-off: the place remains shared.");
        else if (b.platzEinsGeteilt)
            x += QStringLiteral(" Still equal after the dance-off: the place remains shared (assumption as %1).").arg(f);
        return x;
    }
    if (b.zweck == Stichrundenzweck::Schnitt) {
        const QString x = QStringLiteral("Redance at the cut (skating): rank %1. Qualified: %2")
                              .arg(reihe.join(QStringLiteral(", ")), b.berechtigt.empty() ? QStringLiteral("–") : nummern(b.berechtigt));
        return x + (b.weiterGeteilt.empty() ? QStringLiteral(".") : QStringLiteral("; still equal: %1.").arg(nummern(b.weiterGeteilt)));
    }
    if (b.zweck == Stichrundenzweck::Qualifikation) {
        QString x = QStringLiteral("Placement round for qualification: %1. Qualified: %2")
                        .arg(reihe.join(QStringLiteral(", ")), b.berechtigt.empty() ? QStringLiteral("–") : nummern(b.berechtigt));
        if (!b.weiterGeteilt.empty())
            x += QStringLiteral("; still equal for the last place: %1").arg(nummern(b.weiterGeteilt));
        return x + u'.';
    }
    if (b.zweck == Stichrundenzweck::Relegation) {
        QString x = QStringLiteral("Placement round for relegation: rank %1. Place in the 1st division: %2")
                        .arg(reihe.join(QStringLiteral(", ")), b.berechtigt.empty() ? QStringLiteral("–") : nummern(b.berechtigt));
        if (!b.weiterGeteilt.empty())
            x += QStringLiteral("; still equal for the last place: %1").arg(nummern(b.weiterGeteilt));
        return x + u'.';
    }
    QString x = QStringLiteral("Dance-off for championship qualification (skating): rank %1. Qualified: %2")
                    .arg(reihe.join(QStringLiteral(", ")),
                         b.berechtigt.empty() ? QStringLiteral("–") : nummern(b.berechtigt));
    if (!b.weiterGeteilt.empty())
        x += QStringLiteral("; still shared (%1): %2").arg(f, nummern(b.weiterGeteilt));
    x += QStringLiteral(". The shared place %1 remains in the result; the dance-off only decides the qualification "
                        "(%2 and the following clause).")
             .arg(platz(b.imErgebnis), f);
    return x;
}

QString Seitenbau::stichrundenHinweise(const Turnier &t, int ri) const
{
    QString s;
    for (const Stichrunde &st : t.stichrunden)
        if (const QString x = zurRunde(t, st, ri) ? stichrundenVermerk(t, st) : QString(); !x.isEmpty())
            s += hinweis(h(x));
    return s;
}

QString Seitenbau::datum(const std::string &iso) const
{
    const QDate d = QDate::fromString(q(iso), Qt::ISODate);
    if (!d.isValid())
        return q(iso);
    return en_ ? QLocale(QLocale::English).toString(d, QStringLiteral("d MMM yyyy"))
               : d.toString(QStringLiteral("dd.MM.yyyy"));
}

QString Seitenbau::endrundenzahl(const Runde &r, double x) const
{
    if (!istAjsRunde(r) || ajsMitSkating(r.ajs.regeln))
        return zahl(x);
    const QString s = q(ajsPunkteText(static_cast<int>(std::lround(x * 1000))));
    return en_ ? QString(s).replace(u',', u'.') : s;
}

QString Seitenbau::zahl(double x) const
{
    if (x == std::floor(x))
        return QString::number(static_cast<long long>(x));
    QString s = QString::number(x, 'f', 3); // OP-6: AJS-Punkte haben bis zu drei Stellen
    while (s.endsWith(u'0'))
        s.chop(1);
    if (s.endsWith(u'.'))
        s.chop(1);
    return en_ ? s : s.replace(u'.', u',');
}

QString Seitenbau::begriff(const std::string &deutsch) const
{
    const std::string e = en_ ? englischerBegriff(deutsch) : std::string();
    return q(e.empty() ? deutsch : e);
}

QString Seitenbau::tanzKuerzel(const std::string &tanz) const
{
    const std::string kurz = en_ ? englischesTanzkuerzel(tanz) : tanzkuerzel(tanz);
    return kurz.empty() ? q(tanz).left(2).toUpper() : q(kurz);
}

QString Seitenbau::turnierName(const Turnier &t) const
{
    if (!t.titel.empty())
        return q(t.titel);
    QStringList teile;
    for (const auto &s : {artzusatz(t), t.startgruppe, t.startklasse, artImNamen(t)})
        if (!s.empty())
            teile << q(s);
    if (teile.isEmpty())
        return T("Turnier %1", "Competition %1").arg(t.id);
    const QString name = teile.join(u' ');
    return en_ ? q(englischeBezeichnung(name.toStdString())) : name;
}

QString Seitenbau::rundenName(const Turnier &t, int index) const
{
    return q(en_ ? rundenNameEnglisch(t, index, regelnDesTurniers(v_, t)) : tz::rundenName(t, index)); // letzte vor der Endrunde: „Semi-final“
}

QString Seitenbau::inRunde(const Turnier &t, int index) const
{
    if (en_)
        return QStringLiteral("in the ") + rundenName(t, index);
    QString s = QStringLiteral("in ") + QString::fromStdString(rundeMitArtikel(tz::rundenName(t, index), true));
    return s.startsWith(QStringLiteral("in dem ")) ? QStringLiteral("im ") + s.mid(7) : s;
}

QString Seitenbau::paarName(const Turnier &t, int nr) const
{
    const Starter *s = starterMitNummer(v_, t, nr);
    if (s && istEquality(*s)) // Equality-Paar (TSO 2027 Anhang 8), Legende unter der Seitennavigation
        return q(anzeigename(*s)) + QStringLiteral(" (%1)").arg(QLatin1String(kEqualityKennzeichen));
    return s ? q(anzeigename(*s)) : QString();
}

QString Seitenbau::equalityHinweis(const Turnier &t) const
{
    if (!equalityImTurnierGemeldet(v_, t))
        return {};
    QString f = q(equalityFundstelle(v_, t));
    if (en_)
        f.replace(QStringLiteral("Anhang"), QStringLiteral("Annex"));
    return QStringLiteral("<p class=\"hinweis\">%1</p>\n")
        .arg(h(T("%1: Equality-Paar, ohne Aufstiegswertung (Pilot DVET, %2)",
                 "%1: equality couple, no promotion points or placings (DVET pilot, %2)")
                   .arg(QLatin1String(kEqualityKennzeichen), f)));
}

QString Seitenbau::vereinVon(const Turnier &t, int nr) const
{
    const Starter *s = starterMitNummer(v_, t, nr);
    if (!s)
        return {};
    // WDSF: Die Paare starten für ihre Nation; ohne Verein steht sie allein.
    const std::string &nation = s->verein.nation;
    if (verbandDesTurniers(t) == Verband::WDSF && !nation.empty() && nation != s->verein.name)
        return s->verein.name.empty() ? q(nation) : q(s->verein.name) + QStringLiteral(", ") + q(nation);
    return q(s->verein.name);
}

QString Seitenbau::startgruppeLang(const QString &gruppe) const
{
    struct Kuerzel { const char *kurz, *de, *en; };
    static const Kuerzel liste[] = {{"Hgr", "Hauptgruppe", "Adults"}, {"Mas", "Masters", "Masters"},    {"Sen", "Senioren", "Seniors"},
                                    {"Jug", "Jugend", "Youth"},       {"Jun", "Junioren", "Juniors"}, {"Kin", "Kinder", "Juveniles"}};
    const QString wort = gruppe.section(u' ', 0, 0), rest = gruppe.section(u' ', 1);
    const QString ohnePunkt = wort.endsWith(u'.') ? wort.chopped(1) : wort;
    for (const Kuerzel &k : liste)
        if (ohnePunkt == QLatin1String(k.kurz) || ohnePunkt == QString::fromUtf8(k.de))
            return T(k.de, k.en) + (rest.isEmpty() ? QString() : u' ' + rest);
    return gruppe;
}

QString Seitenbau::paarZelle(const Turnier &t, int nr, const QString &vermerk, const QString &ziel) const
{
    QString s = h(paarName(t, nr));
    if (!ziel.isEmpty())
        s = QStringLiteral("<a href=\"") + ziel + QStringLiteral("\">") + s + QStringLiteral("</a>");
    const QString verein = o_.vereine ? vereinVon(t, nr) : QString();
    if (!verein.isEmpty())
        s += QStringLiteral("<br><span class=\"verein\">") + h(verein) + QStringLiteral("</span>");
    if (!vermerk.isEmpty())
        s += QStringLiteral("<br><span class=\"vermerk\">") + h(vermerk) + QStringLiteral("</span>");
    return QStringLiteral("<td class=\"paar\">") + s + QStringLiteral("</td>");
}

QString Seitenbau::vermerkVon(const std::map<int, QStringList> &vm, int nr)
{
    const auto it = vm.find(nr);
    return it == vm.end() ? QString() : it->second.join(QStringLiteral("; "));
}

QString Seitenbau::gruppenzeile(const QString &text, int spalten)
{
    return QStringLiteral("<tr class=\"gruppe\"><th colspan=\"%1\" scope=\"colgroup\"><span>").arg(spalten) + h(text)
           + QStringLiteral("</span></th></tr>\n");
}

QString Seitenbau::platz(const Platzbereich &p) const
{
    const QString s = q(platzText(p));
    return en_ ? QString(s).remove(u'.') : s;
}

QString Seitenbau::platzZelle(const Ergebniszeile &z) const
{
    const bool dq = z.status == Ergebnisstatus::Disqualifiziert && !z.platz.ohnePlatz();
    return platzOderStrich(z.platz) + (dq ? u' ' + T("D", "DQ") : QString());
}

QString Seitenbau::kurzName(const Turnier &t, int nr) const
{
    const Starter *s = starterMitNummer(v_, t, nr);
    if (!s)
        return {};
    return q(schmalerName(*s)).replace(QStringLiteral(" / "), QStringLiteral("\u00a0/ "));
}

QString Seitenbau::nummerMitName(const Turnier &t, int nr) const
{
    return QStringLiteral("<th scope=\"row\" class=\"f1 nr\">") + QString::number(nr) + QStringLiteral(" <span class=\"kurz\">")
           + h(kurzName(t, nr)) + QStringLiteral("</span></th>");
}

QString Seitenbau::erklaerung(const QStringList &absaetze) const
{
    QString s = QStringLiteral("<details class=\"erklaerung\"><summary>") + T("So liest man diese Seite", "How to read this page")
                + QStringLiteral("</summary>\n");
    for (const QString &a : absaetze)
        s += QStringLiteral("<p>") + h(a) + QStringLiteral("</p>\n");
    return s + QStringLiteral("</details>\n");
}

QString Seitenbau::erklaerungKreuze() const
{
    return T("In Vor- und Zwischenrunden kreuzt jeder Wertungsrichter in jedem Tanz die Paare an, die er in der nächsten "
             "Runde sehen möchte. Die Paare mit den meisten Kreuzen kommen weiter. Gleich viele Kreuze ergeben einen "
             "geteilten Platz, zum Beispiel 7.–9.",
             "In the first and intermediate rounds each adjudicator marks, in every dance, the couples they want to see in the "
             "next round. The couples with the most marks advance. Equal marks give a shared place, for example 7–9.");
}

QString Seitenbau::erklaerungEndrunde() const
{
    return T("In der Endrunde setzt jeder Wertungsrichter die Paare in jedem Tanz auf die Plätze 1, 2, 3 und so weiter. Den "
             "Platz im Tanz entscheidet die Mehrheit der Wertungsrichter; 4,5 heißt: zwei Paare teilen sich Platz 4 und 5. "
             "Die Plätze aller Tänze werden zusammengezählt, die kleinste Summe gewinnt.",
             "In the final each adjudicator ranks the couples 1, 2, 3 and so on in every dance. The majority of adjudicators "
             "decides the place in the dance; 4.5 means that two couples share places 4 and 5. The places of all dances are "
             "added up, the lowest total wins.");
}

bool Seitenbau::istBattle(const Turnier &t) const
{
    const Ablaufbezug a = ablaufDesTurniers(t, regelnDesTurniers(v_, t), false);
    return a.ablauf && std::any_of(a.ablauf->phasen.begin(), a.ablauf->phasen.end(), [&](const Phase &p) {
        const Wertungsschema *w = a.daten->wertung(p.wertung);
        return w && w->auswertung && w->auswertung->kennung == kBuchstaben;
    });
}

QString Seitenbau::erklaerungSetzliste() const
{
    return T("In der Vorrunde gibt jeder Wertungsrichter Punkte und den Besten einen Buchstaben von A bis D. Es zählt zuerst die Summe "
             "der Buchstaben, dann ihre Zahl, dann die Punkte. Daraus entsteht die Setzliste, die Besten kommen in die Battles.",
             "In the first round each adjudicator gives points and awards the letters A to D to the best. The sum of the letters counts "
             "first, then their number, then the points. This gives the seeding list, and the best go on to the battles.");
}

QString Seitenbau::erklaerungBattle() const
{
    return T("Im Battle treten zwei Paare gegeneinander an. Jeder Wertungsrichter hat eine Stimme, es entscheidet die Mehrheit "
             "aller Wertungsrichter.",
             "In a battle two couples compete against each other. Each adjudicator votes for one of them, and the majority of all "
             "adjudicators decides.");
}

QString Seitenbau::erklaerungKlassen(const Turnier &t) const
{
    if (verbandDesTurniers(t) != Verband::TAF)
        return T("Hauptgruppe, Masters oder Jugend bezeichnet das Alter der Paare. Die Klassen steigen von D über C, B und "
                 "A bis S.",
                 "Adults, Masters or Youth describes the age of the couples. The classes rise from D through C, B and A to "
                 "S.");
    // TAF B.3, F.2.2; andere Klassen (New Star, Level 1, Kür …) haben eigene Namen.
    const QString alter = T("Mini Kids, Kinder, Junioren oder Erwachsene bezeichnet das Alter der Paare.",
                            "Mini Kids, Kinder (children), Junioren (juniors) or Erwachsene (adults) describes the age of the couples.");
    const std::string &k = t.startklasse;
    return k == "C" || k == "B" || k == "A" || k == "S"
               ? alter + u' ' + T("Die Klassen steigen von C über B und A bis S.", "The classes rise from C through B and A to S.")
               : alter;
}

QString Seitenbau::tanzLegende(const std::vector<std::string> &taenze) const
{
    QStringList l;
    for (const auto &d : taenze)
        l << tanzKuerzel(d) + QStringLiteral(" = ") + begriff(d);
    return l.isEmpty() ? QString() : hinweis(h(l.join(QStringLiteral(", "))));
}

QString Seitenbau::tanzspalten(const std::vector<std::string> &taenze, const QString &klasse) const
{
    QString k;
    for (const auto &d : taenze)
        k += QStringLiteral("<th scope=\"col\" class=\"%1\"><abbr title=\"%2\">%3</abbr></th>").arg(klasse, h(begriff(d)), h(tanzKuerzel(d)));
    return k;
}

QString Seitenbau::wertungsrichterspalten(const QStringList &kennung, const QStringList &namen)
{
    QString k;
    for (int w = 0; w < kennung.size(); ++w)
        k += QStringLiteral("<th scope=\"col\" class=\"mitte\"><abbr title=\"%1\">%2</abbr></th>")
                 .arg(h(namen[w].isEmpty() ? kennung[w] : namen[w]), h(kennung[w]));
    return k;
}

QString Seitenbau::wertungsrichterzeile(const QStringList &kennung, const QStringList &namen, const QString &trenner) const
{
    QStringList liste;
    for (int w = 0; w < kennung.size(); ++w)
        liste << (namen[w].isEmpty() ? kennung[w] : kennung[w] + trenner + namen[w]);
    return hinweis(T("Wertungsrichter:", "Adjudicators:") + u' ' + h(liste.join(QStringLiteral("; "))));
}

QString Seitenbau::unterzeile(const Turnier &t) const
{
    const QString w = wann(t);
    return w.isEmpty() ? QString() : QStringLiteral("<p class=\"unterzeile\">") + h(w) + QStringLiteral("</p>\n");
}

QString Seitenbau::wann(const Turnier &t) const
{
    QString s = datum(t.datum);
    if (!t.uhrzeit.empty())
        s += (s.isEmpty() ? QString() : QStringLiteral(", ")) + q(t.uhrzeit) + (en_ ? QString() : QStringLiteral(" Uhr"));
    return s;
}

QStringList Seitenbau::wrKennungen(const Turnier &t, const Runde &r, int anzahl, QStringList *namen) const
{
    const auto &ids = effektiveWertungsrichter(t, r);
    QStringList k;
    for (int i = 0; i < anzahl; ++i) {
        const Wertungsrichter *w = i < static_cast<int>(ids.size()) ? findeWertungsrichter(v_, ids[static_cast<std::size_t>(i)]) : nullptr;
        k << (w && !w->kennung.empty() ? q(w->kennung) : q(wrKennung(i)));
        if (namen)
            *namen << (w ? q(w->name) : QString());
    }
    return k;
}

QString Seitenbau::endrundeDatei(const Turnier &t, int ri)
{
    return ri + 1 == static_cast<int>(t.runden.size()) ? QStringLiteral("turnier-%1-endrunde.html").arg(t.id)
                                                       : QStringLiteral("turnier-%1-endrunde-%2.html").arg(t.id).arg(ri + 1);
}

Lage Seitenbau::lage(const Turnier &t) const
{
    // Kombiniertes Turnier (TSO F I 6.1): das Partnerturnier hat keine eigenen
    // Runden, sein Stand ist der des führenden Turniers.
    if (const Turnier *f = fuehrendesTurnier(v_, t)) {
        Lage l = lage(*f);
        l.laufend = -1;
        return l;
    }
    Lage l;
    static_cast<Freigabestand &>(l) = freigabestand(t, o_.ergebnisErstNachAbschluss);
    // „Nicht durchgeführte Turniere als ausgefallen kennzeichnen“: ohne
    // jede Runde und nicht begonnen → fällt aus (am Ende der Veranstaltung).
    if (o_.nichtDurchgefuehrteAlsAusgefallen && t.runden.empty() && l.zustand == Turnierzustand::NichtBegonnen)
        l.zustand = Turnierzustand::Ausgefallen;
    // Mit „Turnier beginnen“ läuft der Check-in, getanzt wird noch nicht: für die
    // Webseiten beginnt das Turnier mit der ersten Runde (Startliste bleibt stehen).
    if (l.zustand == Turnierzustand::Laeuft && t.runden.empty())
        l.zustand = Turnierzustand::NichtBegonnen;
    if (l.laufend == 0 && l.zustand != Turnierzustand::Abgeschlossen && l.zustand != Turnierzustand::Ausgefallen)
        l.beginn = beginnErwartet(t);
    // R4-MP-1 (OP-1): Die widersprüchliche Runde gilt auf allen Seiten wieder als offen.
    for (int ri = 0; ri + 1 < static_cast<int>(t.runden.size()) && (l.laufend < 0 || ri < l.laufend); ++ri)
        if (!folgefeldWarnung(t, ri, regelnDesTurniers(v_, t)).empty()) {
            l.laufend = ri;
            l.ergebnisFertig = false;
            l.wirdGeprueft = true;
        }
    l.phase = l.zustand == Turnierzustand::Abgeschlossen || l.ergebnisFertig ? 2
              : t.runden.empty() && l.zustand == Turnierzustand::NichtBegonnen ? 0
                                                                               : 1;
    l.sichtbar = !(l.zustand == Turnierzustand::Ausgefallen && o_.ausgefalleneNichtExportieren);
    l.seite = l.sichtbar
              && (l.zustand == Turnierzustand::Ausgefallen || l.phase == 2 || o_.zwischenstaende);
    return l;
}

std::string Seitenbau::beginnErwartet(const Turnier &t) const
{
    if (x_.jetzt.size() < 16 || t.datum.empty() || !t.runden.front().beendet.empty() || kreuzeLiegenVor(t.runden.front()))
        return {};
    std::string start;
    const auto tage = programmtage(v_);
    if (std::find(tage.begin(), tage.end(), t.datum) != tage.end()) {
        const std::vector<Programmpunkt> punkte = programmpunkte(t);
        if (std::any_of(punkte.begin(), punkte.end(), [](const Programmpunkt &x) { return x.stand != Prognosezeit::Stand::Kommt; }))
            return {};
        for (const Programmpunkt &x : punkte)
            if (x.start.size() >= 16 && (start.empty() || x.start < start))
                start = x.start;
    }
    if (start.empty() && t.uhrzeit.size() == 5)
        start = t.datum + "T" + t.uhrzeit;
    return start.size() >= 16 && start.substr(0, 16) > x_.jetzt.substr(0, 16) ? start.substr(11, 5) : std::string();
}

std::vector<Programmpunkt> Seitenbau::programmpunkte(const Turnier &t) const
{
    std::vector<Programmpunkt> punkte;
    for (const Programmflaeche &f : berechneProgramm(v_, t.datum, x_.jetzt, en_).flaechen)
        std::copy_if(f.punkte.begin(), f.punkte.end(), std::back_inserter(punkte), [&](const Programmpunkt &x) { return x.turnierId == t.id; });
    return punkte;
}

QString Seitenbau::geprueftHinweis(const Lage &l) const
{
    return l.wirdGeprueft ? hinweis(T("Das Ergebnis wird geprüft.", "The result is being checked.")) : QString();
}

QString Seitenbau::laufendeRunde(const Turnier &t, const Lage &l) const
{
    QStringList n;
    for (int i = l.laufend; i >= 0 && i < static_cast<int>(t.runden.size()); ++i)
        n << rundenName(t, i);
    return n.join(T(" und ", " and "));
}

bool Seitenbau::einzelwertungen(const Turnier &t) const
{
    return o_.wertungenJeWertungsrichter
           && (o_.wertungenAuchGegenRegel || regelnDesTurniers(v_, t).regeln.schalter.einzelwertungenVeroeffentlichen);
}

bool Seitenbau::endrundentabelleZeigen(const Turnier &t, const Lage &l, const Runde &r) const
{
    // AJS: keine Einzelwertungen veröffentlichen (Rules E.8.6.3, Annahme AJS-A6).
    return einzelwertungen(t) && !istAjsRunde(r) && zeigt(l, o_.phasen.endrundentabelle)
           && (l.ergebnisFertig || (l.laufend > 0 && &r < &t.runden[static_cast<std::size_t>(l.laufend)])) && werteRunde(t, r).auswertbar;
}

QString Seitenbau::zustandsText(const Turnier &t, const Lage &l) const
{
    switch (l.zustand) {
    case Turnierzustand::Ausgefallen: return T("fällt aus", "cancelled");
    case Turnierzustand::Abgeschlossen:
        if (l.wirdGeprueft)
            return T("abgeschlossen – Ergebnis wird geprüft", "finished – result being checked");
        if (l.laufend >= 0)
            return T("abgeschlossen – Ergebnis fehlt", "finished – result missing");
        return T("abgeschlossen", "finished");
    case Turnierzustand::NichtBegonnen:
        if (t.runden.empty())
            return T("noch nicht begonnen", "not started yet");
        [[fallthrough]];
    case Turnierzustand::Laeuft: break;
    }
    if (l.wirdGeprueft)
        return T("läuft – Ergebnis wird geprüft", "running – result being checked");
    if (l.ergebnisFertig)
        return T("läuft – Ergebnis der Endrunde liegt vor", "running – final result available");
    if (!l.beginn.empty())
        return T("Beginn voraussichtlich %1 Uhr", "expected to start at %1").arg(q(l.beginn));
    if (l.laufend >= 0)
        return T("läuft – %1", "running – %1").arg(laufendeRunde(t, l));
    return T("läuft", "running");
}

QString Seitenbau::zustandsKlasse(const Lage &l)
{
    switch (l.zustand) {
    case Turnierzustand::Ausgefallen: return QStringLiteral("z-aus");
    case Turnierzustand::Abgeschlossen: return QStringLiteral("z-fertig");
    case Turnierzustand::Laeuft: return l.beginn.empty() ? QStringLiteral("z-laeuft") : QStringLiteral("z-offen");
    case Turnierzustand::NichtBegonnen: break;
    }
    return l.laufend >= 0 && l.beginn.empty() ? QStringLiteral("z-laeuft") : QStringLiteral("z-offen");
}

Gesamtergebnis Seitenbau::rangliste(const Turnier &t, const Lage &l) const
{
    const Regelwerk &regeln = regelnDesTurniers(v_, t);
    return l.ergebnisFertig ? gesamtergebnisImTurnier(t, regeln) : zwischenergebnis(t, l.laufend, regeln);
}

std::map<int, QStringList> Seitenbau::vermerke(const Turnier &t, const Lage &l) const
{
    std::map<int, QStringList> m;
    auto nochOffen = [&l](int ri) { return l.laufend >= 0 && ri >= l.laufend && l.zustand != Turnierzustand::Abgeschlossen; };
    for (const Ausfall &a : alleAusfaelle(t))
        if (!nochOffen(a.runde))
            m[a.startnummer] << ausfallvermerk(t, a);
    const auto disqualifizierte = [&](const auto &vermerke, std::size_t i) {
        for (const auto &x : vermerke)
            if (x.disqualifikation)
                m[x.startnummer] << T("disqualifiziert", "disqualified") + QStringLiteral(" (%1)").arg(rundenName(t, static_cast<int>(i)));
    };
    for (std::size_t i = 0; i < t.runden.size() && !nochOffen(static_cast<int>(i)); ++i)
        disqualifizierte(t.runden[i].schrittvermerke, i);
    for (std::size_t i = 0; i < t.runden.size() && !nochOffen(static_cast<int>(i)); ++i)
        disqualifizierte(t.runden[i].trickvermerke, i);
    if (l.ergebnisFertig)
        for (int nr : aufsteigerDurchBeschluss(t))
            m[nr] << T("Aufstieg durch Beschluss", "Promoted by decision");
    return m;
}

QString Seitenbau::ausfallvermerk(const Turnier &t, const Ausfall &a) const
{
    QString s;
    switch (a.art) {
    case Ausfallart::NichtAngetreten: s = T("nicht angetreten", "did not start"); break;
    case Ausfallart::Aufgabe:
    case Ausfallart::Verletzung: s = T("Aufgabe", "withdrew"); break;
    case Ausfallart::Disqualifikation: s = T("disqualifiziert", "disqualified"); break;
    }
    if (a.abTanz > 0 && a.art != Ausfallart::Disqualifikation && a.runde < static_cast<int>(t.runden.size())) {
        const auto &taenze = effektiveTaenze(t, t.runden[static_cast<std::size_t>(a.runde)]);
        if (a.abTanz < static_cast<int>(taenze.size()))
            s += u' ' + T("ab %1", "from %1").arg(begriff(taenze[static_cast<std::size_t>(a.abTanz)]));
    }
    return s + QStringLiteral(" (%1)").arg(rundenName(t, a.runde));
}

std::vector<int> Seitenbau::aufsteigerDurchBeschluss(const Turnier &t) const
{
    std::vector<int> nummern;
    if (std::none_of(t.meldungen.begin(), t.meldungen.end(), [](const Meldung &m) { return m.beschluss.erfasst; }))
        return nummern;
    const Regelwerk &regeln = regelnDesTurniers(v_, t);
    const Gesamtergebnis g = gesamtergebnisImTurnier(t, regeln);
    for (const Meldung &m : t.meldungen)
        if (m.status != Meldestatus::Abgemeldet && beschlussWirksam(t, regeln, g, m.startnummer, beschlussangaben(v_, t)))
            nummern.push_back(m.startnummer);
    return nummern;
}

QString Seitenbau::tabelle(const QString &beschriftung, const QString &kopf, const QString &rumpf,
                const QString &klasse) const
{
    // Breite Tabellen scrollen waagerecht; der Rahmen ist fokussierbar,
    // damit er auch per Tastatur scrollt.
    // Lange Platzbereiche („100.–104.“) brauchen eine breitere erste Spalte.
    static const QRegularExpression breit(QStringLiteral("class=\"f1\">[^<]{9,}<"));
    const QString k = klasse + (rumpf.contains(breit) ? QStringLiteral(" platzbreit") : QString());
    return QStringLiteral("<div class=\"rahmen\" role=\"region\" tabindex=\"0\" aria-label=\"%1\">\n"
                          "<table class=\"liste%4\">\n<caption>%1</caption>\n<thead>\n%2</thead>\n<tbody>\n%3</tbody>\n"
                          "</table>\n</div>\n")
        .arg(h(beschriftung), kopf, rumpf, k.isEmpty() ? QString() : u' ' + k.trimmed());
}

QString Seitenbau::th(const QString &text, const QString &klasse)
{
    return QStringLiteral("<th scope=\"col\"%2>%1</th>").arg(text, klasse.isEmpty() ? QString() : QStringLiteral(" class=\"%1\"").arg(klasse));
}

QString Seitenbau::td(const QString &textHtml, const QString &klasse)
{
    return QStringLiteral("<td%2>%1</td>").arg(textHtml, klasse.isEmpty() ? QString() : QStringLiteral(" class=\"%1\"").arg(klasse));
}

QString Seitenbau::brot(const Turnier *t, const QString &aktuell) const
{
    QString s = QStringLiteral("<nav class=\"brot\" aria-label=\"%1\"><a href=\"index.html\">%2</a>")
                    .arg(T("Navigation", "Navigation"), T("Übersicht", "Overview"));
    if (t)
        s += QStringLiteral(" › <a href=\"%1\">%2</a>").arg(htmlTurnierDatei(*t), h(turnierName(*t)));
    if (!aktuell.isEmpty())
        s += QStringLiteral(" › <span aria-current=\"page\">%1</span>").arg(h(aktuell));
    return s + QStringLiteral("</nav>\n");
}
QString Seitenbau::veranstaltungsDatum() const
{
    QString d = datum(v_.datumVon);
    if (!v_.datumBis.empty() && v_.datumBis != v_.datumVon)
        d += QStringLiteral(" – ") + datum(v_.datumBis);
    return d;
}

QString Seitenbau::kopfUntertitel() const
{
    if (!o_.untertitel.isEmpty())
        return o_.untertitel;
    QStringList teile;
    if (const QString d = veranstaltungsDatum(); !d.isEmpty())
        teile << d;
    if (!v_.turnierstaette.ort.empty())
        teile << q(v_.turnierstaette.ort);
    return teile.join(QStringLiteral(" · "));
}

// Ein Durchgang über den Text des Nutzers: Platzhalter {{name}} werden durch
// maskierte Werte ersetzt, alles andere bleibt roh. Kein Verketten von
// arg()/replace(), damit Daten (z. B. „%1“ oder „{{titel}}“ in einem Namen)
// nie erneut ausgewertet werden.
QString Seitenbau::setzePlatzhalter(const QString &roh, const QString &seitentitel) const
{
    static const QRegularExpression platzhalter(QStringLiteral("\\{\\{\\s*([a-z]+)\\s*\\}\\}"));
    const std::map<QString, QString> werte = {
        {QStringLiteral("titel"), kopfTitel()},
        {QStringLiteral("untertitel"), kopfUntertitel()},
        {QStringLiteral("seitentitel"), seitentitel.isEmpty() ? kopfTitel() : seitentitel},
        {QStringLiteral("datum"), veranstaltungsDatum()},
        {QStringLiteral("ort"), q(v_.turnierstaette.ort)},
        {QStringLiteral("veranstalter"), q(v_.veranstalter.name)},
        {QStringLiteral("ausrichter"), q(v_.ausrichter.name)},
        {QStringLiteral("stand"), x_.stand},
        {QStringLiteral("sprache"), en_ ? QStringLiteral("en") : QStringLiteral("de")},
        {QStringLiteral("startseite"), QStringLiteral("index.html")},
    };
    QString aus;
    qsizetype pos = 0;
    auto it = platzhalter.globalMatch(roh);
    while (it.hasNext()) {
        const auto m = it.next();
        aus += roh.mid(pos, m.capturedStart() - pos);
        const auto w = werte.find(m.captured(1));
        aus += w != werte.end() ? h(w->second) : m.captured(0); // unbekannt: unverändert
        pos = m.capturedEnd();
    }
    return aus + roh.mid(pos);
}

QString Seitenbau::seite(const QString &titel, const QString &brotHtml, const QString &inhalt, const QString &datei, bool laeuft) const
{
    const QString kopfTitel = this->kopfTitel();
    const QString unter = kopfUntertitel();
    QString stile;
    // Zwischenspeicher: nach jeder Runde sollen Handys die neue Fassung holen.
    stile += QStringLiteral("<meta http-equiv=\"Cache-Control\" content=\"no-cache\">\n");
    if (!o_.suchmaschinen)
        stile += QStringLiteral("<meta name=\"robots\" content=\"noindex\">\n");
    if (x_.standardStil)
        stile += QStringLiteral("<link rel=\"stylesheet\" href=\"%1\">\n").arg(kStil);
    if (x_.eigenesCss)
        stile += QStringLiteral("<link rel=\"stylesheet\" href=\"%1\">\n").arg(kEigenerStil);
    QString s;
    s += QStringLiteral("<!DOCTYPE html>\n<html lang=\"%1\">\n<head>\n<meta charset=\"utf-8\">\n"
                        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
                        "<title>%2</title>\n%3</head>\n<body>\n")
             .arg(en_ ? QStringLiteral("en") : QStringLiteral("de"),
                  h(titel == kopfTitel || titel.isEmpty() ? kopfTitel : titel + QStringLiteral(" – ") + kopfTitel), stile);
    // Vorlage des Nutzers: roh, nur die Platzhalter werden (maskiert) ersetzt.
    if (!x_.vorlageKopf.isEmpty())
        s += QStringLiteral("<div class=\"vorlage-kopf\">\n") + setzePlatzhalter(x_.vorlageKopf, titel) + QStringLiteral("\n</div>\n");
    s += QStringLiteral("<header class=\"kopf\"><div class=\"kopf-innen\">");
    if (!x_.logo.isEmpty())
        s += QStringLiteral("<img class=\"logo\" src=\"%1\" alt=\"\">").arg(x_.logo);
    s += QStringLiteral("<div><p class=\"kopf-titel\"><a href=\"index.html\">%1</a></p>").arg(h(kopfTitel));
    if (!unter.isEmpty())
        s += QStringLiteral("<p class=\"kopf-unter\">%1</p>").arg(h(unter));
    s += QStringLiteral("</div></div></header>\n");
    s += QStringLiteral("<div class=\"leiste\">\n") + brotHtml;
    s += QStringLiteral("<p class=\"stand\">") + T("Stand:", "As of:") + u' ' + h(x_.stand);
    if (laeuft)
        s += QStringLiteral(" <a href=\"") + datei + QStringLiteral("\">") + T("Neu laden", "Reload") + QStringLiteral("</a>");
    s += QStringLiteral("</p>\n</div>\n");
    s += QStringLiteral("<main>\n") + inhalt + QStringLiteral("</main>\n");
    if (!x_.vorlageFuss.isEmpty())
        s += QStringLiteral("<div class=\"vorlage-fuss\">\n") + setzePlatzhalter(x_.vorlageFuss, titel) + QStringLiteral("\n</div>\n");
    s += QStringLiteral("<footer class=\"fuss\">%1 %2</footer>\n</body>\n</html>\n").arg(T("Stand:", "As of:"), h(x_.stand));
    return s;
}

QString Seitenbau::unterseitenNav(const Turnier &t, const Lage &l, const QString &aktuell) const
{
    QStringList punkte;
    auto punkt = [&](const QString &datei, const QString &text) {
        punkte << (datei == aktuell ? QStringLiteral("<li><span aria-current=\"page\">%1</span></li>").arg(h(text))
                                    : QStringLiteral("<li><a href=\"%1\">%2</a></li>").arg(datei, h(text)));
    };
    punkt(htmlTurnierDatei(t), l.phase == 0 || !l.beginn.empty() || (fuehrendesTurnier(v_, t) && !l.ergebnisFertig) ? T("Übersicht", "Overview")
                               : l.laufend >= 0 && l.zustand != Turnierzustand::Abgeschlossen ? T("Zwischenstand", "Standings")
                                                                                              : T("Ergebnis", "Result"));
    if (!t.meldungen.empty() && zeigt(l, o_.phasen.startliste))
        punkt(startlisteDatei(t), T("Startliste", "Start list"));
    if (wertungenZeigen(t, l))
        punkt(wertungenDatei(t), T("Wertungen je Paar", "Marks per couple"));
    for (int i = 0; i < static_cast<int>(t.runden.size()); ++i) {
        const Runde &r = t.runden[static_cast<std::size_t>(i)];
        if (istAuswahlrunde(r)) {
            if (zeigt(l, o_.phasen.runden))
                punkt(rundeDatei(t, i), rundenName(t, i));
        } else if (endrundentabelleZeigen(t, l, r))
            punkt(endrundeDatei(t, i), endrundenTitel(t, i));
    }
    return QStringLiteral("<nav class=\"unterseiten\" aria-label=\"%1\"><ul>%2</ul></nav>\n")
               .arg(T("Seiten dieses Turniers", "Pages of this competition"), punkte.join(QString()))
           + equalityHinweis(t);
}

// Eine Runde mit veröffentlichten Einzelwertungen genügt für „Wertungen je Paar“.
bool Seitenbau::wertungenZeigen(const Turnier &t, const Lage &l) const
{
    if (!einzelwertungen(t) || l.phase == 0 || !zeigt(l, o_.phasen.ergebnis) || !(ranglisteVorhanden(t, l) || l.wirdGeprueft))
        return false;
    for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
        const Runde &r = t.runden[static_cast<std::size_t>(ri)];
        if (istAjsRunde(r))
            continue; // keine Einzelwertungen (Rules E.8.6.3, Annahme AJS-A6)
        if (istAuswahlrunde(r) ? zeigt(l, o_.phasen.runden) && rundeEntschieden(t, l, ri) && kreuzeLiegenVor(r)
                               : endrundentabelleZeigen(t, l, r))
            return true;
    }
    return false;
}

// Wer nicht angetreten ist, steht in keinem Teilergebnis.
bool Seitenbau::imTeilergebnis(const Turnier &fuehrend, int nr) const
{
    const std::vector<Teilergebnis> l = teilergebnisse(v_, fuehrend);
    return std::any_of(l.begin(), l.end(), [nr](const Teilergebnis &te) {
        return std::any_of(te.zeilen.begin(), te.zeilen.end(), [nr](const Teilzeile &z) { return z.startnummer == nr; });
    });
}

QString Seitenbau::paarVerweis(const Turnier &t, const Lage &l, int nr) const
{
    // R4-DTV-2: Vor dem Start stünde die Startnummer sonst in der Adresse des Verweises.
    const bool verdeckt = startnummernVerdeckt(v_, t);
    const bool gestartet = std::any_of(t.runden.begin(), t.runden.end(), [&](const Runde &r) {
        return std::find(r.startnummern.begin(), r.startnummern.end(), nr) != r.startnummern.end();
    });
    if (gestartet && !fuehrendesTurnier(v_, t) && zeigt(l, o_.phasen.ergebnis) && ranglisteVorhanden(t, l))
        return htmlTurnierDatei(t) + QStringLiteral("#t%1-nr-%2").arg(t.id).arg(nr);
    if (const Turnier *f = fuehrendesTurnier(v_, t); f && l.ergebnisFertig && zeigt(l, o_.phasen.ergebnis) && imTeilergebnis(*f, nr))
        return htmlTurnierDatei(t) + QStringLiteral("#t%1-teil-%2").arg(t.id).arg(nr);
    const QString sl = startlisteDatei(t);
    if (zeigt(l, o_.phasen.startliste) && (imUmfang(t) || x_.behalten.count(sl)))
        return verdeckt ? sl : sl + QStringLiteral("#t%1-sl-%2").arg(t.id).arg(nr);
    return htmlTurnierDatei(t);
}

// Nächster Punkt des veröffentlichten Zeitplans („Endrunde, voraussichtlich
// 14:35 Uhr“); leer ohne veröffentlichten Zeitplan.
QString Seitenbau::naechsteRundeText(const Turnier &t) const
{
    const auto tage = programmtage(v_);
    if (t.datum.empty() || std::find(tage.begin(), tage.end(), t.datum) == tage.end())
        return {};
    const Programm p = berechneProgramm(v_, t.datum, x_.jetzt, en_);
    const Programmpunkt *naechster = nullptr;
    for (const Programmflaeche &f : p.flaechen)
        for (const Programmpunkt &x : f.punkte)
            if (x.turnierId == t.id && x.stand == Prognosezeit::Stand::Kommt && x.start.size() >= 16
                && (!naechster || x.start < naechster->start))
                naechster = &x;
    if (!naechster)
        return {};
    const QString uhr = q(naechster->start.substr(11, 5));
    return q(naechster->text) + QStringLiteral(", ")
           + (p.prognose ? T("voraussichtlich %1 Uhr", "expected at %1") : T("geplant %1 Uhr", "scheduled for %1")).arg(uhr);
}

QString Seitenbau::naechsteRunde(const Turnier &t) const
{
    const QString text = naechsteRundeText(t);
    return text.isEmpty() ? QString()
                          : h(text) + QStringLiteral(" (<a href=\"") + kZeitplan + QStringLiteral("\">") + T("Zeitplan", "Schedule") + QStringLiteral("</a>)");
}

QString Seitenbau::kopfangaben(const Turnier &t, const Lage &l) const
{
    QString dl = QStringLiteral("<dl class=\"angaben\">\n");
    auto zeile = [&](const QString &k, const QString &wertHtml) {
        if (!wertHtml.isEmpty())
            dl += QStringLiteral("<div><dt>") + h(k) + QStringLiteral("</dt><dd>") + wertHtml + QStringLiteral("</dd></div>\n");
    };
    zeile(T("Stand", "Status"), QStringLiteral("<span class=\"zustand ") + zustandsKlasse(l) + QStringLiteral("\">") + h(zustandsText(t, l))
                                    + QStringLiteral("</span>"));
    if (l.zustand != Turnierzustand::Abgeschlossen && l.zustand != Turnierzustand::Ausgefallen)
        zeile(T("Als Nächstes", "Next"), naechsteRunde(t));
    zeile(T("Datum", "Date"), h(wann(t)));
    // Startgruppe und -klasse ausgeschrieben: „Hgr. B“ versteht nur, wer selbst tanzt.
    QStringList klasse;
    if (!t.startgruppe.empty())
        klasse << startgruppeLang(q(t.startgruppe));
    if (!t.startklasse.empty())
        klasse << (t.startklasse.size() == 1 ? T("Klasse %1", "class %1").arg(q(t.startklasse)) : q(t.startklasse));
    if (!t.turnierart.empty())
        klasse << begriff(t.turnierart);
    zeile(T("Klasse", "Class"), h(klasse.join(QStringLiteral(", "))));
    const Turnierform *form = nullptr;
    for (const Wettbewerbsart &w : regelnDesTurniers(v_, t).wettbewerbsarten)
        if (!form)
            form = w.turnierform(t.turnierform);
    zeile(T("Turnierform", "Type"), h(form && !en_ ? q(form->name) : begriff(t.turnierform)));
    QStringList taenze;
    for (const auto &d : t.taenze)
        taenze << begriff(d);
    zeile(T("Tänze", "Dances"), h(taenze.join(QStringLiteral(", "))));
    int gemeldet = 0;
    // Kombination: Die Meldungen des mitgeführten Turniers liegen beim führenden.
    const Turnier *fuehrend = fuehrendesTurnier(v_, t);
    for (const auto &m : t.meldungen)
        gemeldet += m.status != Meldestatus::Abgemeldet ? 1 : 0;
    if (fuehrend)
        for (const auto &m : fuehrend->meldungen)
            gemeldet += m.ursprungTurnierId == t.id && m.status != Meldestatus::Abgemeldet ? 1 : 0;
    QString paare = gemeldet ? QString::number(gemeldet) : QString();
    if (!t.runden.empty())
        paare = T("%1 gemeldet, %2 gestartet", "%1 entered, %2 started").arg(gemeldet).arg(gestartetePaare(t, t.runden.front()));
    zeile(T("Paare", "Couples"), h(paare));
    return dl + QStringLiteral("</dl>\n");
}

// Regelwerk am Ende der Seite: für das Publikum nebensächlich, eine
// angepasste Fassung muss aber erkennbar sein (ADR 2026-12-19).
QString Seitenbau::regelwerkZeile(const Turnier &t) const
{
    const QString name = q(regelwerkDesTurniers(v_, t).name);
    return name.isEmpty() ? QString() : hinweis(T("Regelwerk:", "Rules:") + QStringLiteral(" <span>") + h(name) + QStringLiteral("</span>"));
}

QString Seitenbau::offizielle(const Turnier &t) const
{
    QString s;
    QString rumpf;
    auto rolle = [&](const QString &titel, int id) {
        const Funktionaer *f = findeFunktionaer(v_, id);
        if (!f)
            return;
        rumpf += QStringLiteral("<tr><th scope=\"row\">%1</th>%2%3</tr>\n")
                     .arg(h(titel), td(h(f->name)), o_.vereine ? td(h(f->verein.name)) : QString());
    };
    rolle(verbandDesTurniers(t) == Verband::TAF ? T("Supervisor", "Supervisor") : T("Turnierleiter", "Tournament Director"), t.rollen.turnierleiterId);
    for (int id : t.rollen.beisitzerIds)
        rolle(T("Beisitzer", "Assessor"), id);
    for (int id : t.rollen.protokollIds)
        rolle(T("Protokoll", "Scrutineer"), id);
    rolle(T("Chairperson", "Chairperson"), t.rollen.chairmanId); // TSO D 6
    for (int id : t.rollen.musikIds)
        rolle(T("Musik/DJ", "Music/DJ"), id);
    if (!rumpf.isEmpty())
        s += tabelle(T("Turnierleitung", "Officials"),
                     QStringLiteral("<tr>%1%2%3</tr>\n").arg(th(T("Aufgabe", "Role")), th(T("Name", "Name")),
                                                          o_.vereine ? th(T("Verein", "Club")) : QString()),
                     rumpf);
    QString wr;
    for (std::size_t i = 0; i < t.wertungsrichterIds.size(); ++i) {
        const Wertungsrichter *w = findeWertungsrichter(v_, t.wertungsrichterIds[i]);
        if (!w)
            continue;
        const auto &aus = t.ablauf.ajsAusgefallen; // absolute Wertung: bleibt in seiner Gruppe stehen
        const bool weg = std::find(aus.begin(), aus.end(), w->id) != aus.end();
        wr += QStringLiteral("<tr><th scope=\"row\">%1</th>%2%3</tr>\n")
                  .arg(h(w->kennung.empty() ? wrKennung(static_cast<int>(i)) : w->kennung),
                       td(weg ? T("%1 (ausgefallen)", "%1 (withdrawn)").arg(h(w->name)) : h(w->name)),
                       o_.vereine ? td(h(w->verein.name)) : QString());
    }
    // Ersetzte und ausgefallene: ihre Kennung steht noch in den Tabellen der früheren Runden.
    for (int id : ehemaligeWertungsrichter(t))
        if (const Wertungsrichter *w = findeWertungsrichter(v_, id))
            wr += QStringLiteral("<tr><th scope=\"row\">%1</th>%2%3</tr>\n")
                      .arg(h(w->kennung), td((wertungsrichterErsetzt(t, id) ? T("%1 (ersetzt)", "%1 (replaced)") : T("%1 (ausgefallen)", "%1 (withdrawn)")).arg(h(w->name))),
                           o_.vereine ? td(h(w->verein.name)) : QString());
    if (!wr.isEmpty())
        s += tabelle(T("Wertungsrichter", "Adjudicators"),
                     QStringLiteral("<tr>%1%2%3</tr>\n").arg(th(T("Kennung", "Code")), th(T("Name", "Name")),
                                                          o_.vereine ? th(T("Verein", "Club")) : QString()),
                     wr);
    if (s.isEmpty())
        return {};
    return QStringLiteral("<section aria-labelledby=\"offizielle\">\n<h2 id=\"offizielle\">%1</h2>\n").arg(T("Turnierleitung und Wertungsrichter", "Officials and adjudicators"))
           + s + QStringLiteral("</section>\n");
}

} // namespace tz::htmlseiten
