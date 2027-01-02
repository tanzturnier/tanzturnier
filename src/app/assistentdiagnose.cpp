#include "assistentdiagnose.h"

#include "ablaufseite.h"
#include "kern/ablauf.h"
#include "kern/begriffe.h"
#include "kern/checkin.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/testmodus.h"
#include "texte/kernsaetze.h"

#include <optional>
#include <QCoreApplication>
#include <QHash>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

namespace tz {

namespace {

const QString kWeg = QStringLiteral("[ausgeblendet]");
constexpr int kDavor = 90; // Nummern der Bruchstücke, texte/kernsaetze.h

// Form der Werte in der Reihenfolge, in der sie im Satz stehen:
//   z Anzahl, Platz oder Rundennummer · u Uhrzeit · f Fundstelle · t Tänze · r Runde
//   k Startgruppe, Klasse, Turnierart oder -form · s Teilsatz (für sich geprüft) · - nie
//   p Zahl der Paare: nur ab kKleinesFeld, sonst verriete sie mit der Startliste, wer fehlt
// Startnummern, Kennungen der Wertungsrichter, Vereine und Titel bekommen immer „-“.
constexpr int kKleinesFeld = 6;
struct Freigabe {
    const char *vorlage;
    const char *werte;
};
constexpr Freigabe kErlaubt[] = {
    // Vor „Weiter“
    {"Weniger Wertungsrichter als vorgesehen: Genehmigung nach %1 bestätigen (wer, wann).", "f"},
    {"Mehr Wertungsrichter als vorgesehen: Genehmigung nach %1 bestätigen (wer, wann).", "f"},
    {"%1 Das geht mit „Zurück“ in der Prüfung vor dem Start.", "s"},
    {"%1: vorgesehen sind %2, eine ungerade Zahl ist nicht zulässig (%3).", "szf"},
    {"%1: vorgesehen sind %2 (%3). Eine Genehmigung für weniger gibt es bei dieser Turnierform nicht.", "szf"},
    {"%1 Wertungsrichter (%2)", "zk"},
    {"%1 von %2 Paaren anwesend", "pp"},
    {"%1 von %2 Paaren anwesend, %3 offen", "ppp"},
    {"%1 – mindestens zwei anwesende Paare nötig.", "s"},
    {"%1 von %2 Zetteln", "zz"},
    // Zeitplan (kern/planregeln.cpp); „läuft gleichzeitig mit …“ nennt einen Titel und bleibt hier
    {"eingetragen ist %1 Uhr, nach dem Plan beginnt der Block erst um %2 Uhr (%3 min später)", "uuz"},
    {"davor nur %1 von %2 Minuten Pflichtpause", "zz"},
    {"davor nur %1 von %2 empfohlenen Minuten Pause", "zz"},
    {"zum Umziehen bleiben nur %1 von %2 Minuten", "zz"},
    {"endet um %1 Uhr, erlaubt ist bis %2 Uhr", "uu"},
    {"beginnt um %1 Uhr, angekündigt ist %2 Uhr; vorverlegen nur, wenn alle startbereit sind", "uu"},
    {"beginnt um %1 Uhr, empfohlen ist nicht vor 9 Uhr", "u"},
    {"davor %1 Minuten Pause, empfohlen sind höchstens 240", "z"},
    {"%1 von %2 Kreuzsummen", "zz"},
    {"%1 von %2 Tänzen", "zz"},
    {"%1 erfasst", "s"},
    {"%1 erfasst – %2 %3 noch.", "szs"},
    {"%1 erfasst. %2.", "ss"},
    {"%1 · %2 davon mit abweichender Kreuzzahl", "sz"},
    {"Noch %1 Kreuzsummen offen.", "z"},
    {"Plätze doppelt oder fehlend auf Zettel %1", "-"},
    {"Noch %1 von %2 Wertungsrichterzetteln nicht vollständig eingegeben.", "zz"},
    {"AJS-Festlegung unvollständig: %1", "s"},
    {"%1: %2 erfasst. Offen: %3.", "rs-"},
    {"%1: Wertungen unvollständig", "r"},
    {"%1 Paare sind wegen Kreuzgleichheit nicht möglich.", "z"},
    {"%1 Paare sind wegen Kreuzgleichheit nicht möglich. Unter „Nächste Runde“ eine andere Zahl wählen, zum Beispiel %2.", "zz"},
    {"%1 Paare kommen weiter", "z"},
    {"Nächster Schritt: Die Turnierleitung entscheidet, denn die %1 läuft schon. War der Start ein Versehen, zuerst „Start zurücknehmen“ wählen.", "r"},
    {"Nächster Schritt: mit „‹ Zurück“ bis zum Check-in, dort mit dem Knopf unten rechts die erste Runde neu anlegen. Aufnehmen geht hier nicht: %1", "s"},
    {"%1 %2 vor dem Abschluss offen", "zs"},
    {"%1, davon %2 Fehler – erst korrigieren.", "sz"},
    {"%1, davon %2 Fehler (nicht mehr korrigierbar).", "sz"},
    // Hinweise und Startwarnungen
    {"Klasse %1 ist in der Startgruppe %2 nach dem Regelwerk nicht vorgesehen.", "kk"},
    {"Tänze weichen vom Regelwerk ab (%1 %2: %3).", "kkt"},
    {"Für %1 Paare hat die WDSF keine Rundentabelle: Die Rundenfolge ist ein Vorschlag. Von der Runde mit 96 Paaren an tanzen alle; zusätzliche Freilose bestätigt der Sports Director.", "z"},
    {"Das WDSF Competition Management sieht bei %1 Paaren keine Freilose vor.", "z"},
    {"Das WDSF Competition Management sieht bei %1 Paaren höchstens %2 Freilose vor.", "zz"},
    {"Beginn vor der angesetzten Zeit (%1 Uhr): Entscheidung des Turnierleiters, bitte vermerken.", "u"},
    {"Beginn vor der angesetzten Zeit (%1 Uhr): Entscheidung der Chairperson, bitte vermerken.", "u"},
    {"Frühestens ab %1 Uhr (%2 %3 Minuten, %4).", "uszf"},
    {"Empfohlen ab %1 Uhr (Pause %2 Minuten, %3).", "uzf"},
    {"Kreuzzahl weicht vom Soll %1 ab bei Zettel %2 (wird wie abgegeben gewertet).", "z-"},
    {"Kreuzzahl weicht vom Soll %1 ab bei Zettel %2 (wird wie abgegeben gewertet, TSO F I 6.7.3).", "z-"},
    {"Gerade Zahl von Wertungsrichtern (%1): Mehrheiten können unentschieden bleiben", "z"},
    {"Gerade Zahl von Wertungsrichtern (%1); vorgesehen sind nur ungerade Zahlen (TSO D 8.1.1 bis 8.1.5, 8.1.8)", "z"},
    {"Weniger Wertungsrichter (%1) als für die Turnierform vorgesehen (%2); nur mit Genehmigung nach TSO D 8.1.8, im Turnierbericht vermerken", "zz"},
    {"Mehr Wertungsrichter (%1) als vorgesehen (%2); zulässig nur nach D 8.1.7 oder mit Genehmigung D 8.1.8", "zz"},
    {"Sternchen erst ab %1 Paaren (TSO F I 4.2.4.1/4.4.4.1); gemeldet sind %2 Paare.", "zz"},
    {"Für Runde %1 gesetzte Paare: Bei %2 Paaren sieht die Rundenfolge diese Runde nicht als Zwischenrunde vor.", "zz"},
    {"Rundenfolge und Kreuzvorgabe nach %1: für dieses Regelwerk noch nicht umgesetzt (Regeldatei: nichtUmgesetzt).", "-"},
    {"Kombination: nicht vermerkt, wer genehmigt hat – Entscheidung vor Turnierbeginn (%1), Vermerk im Turnierbericht mit Namen (%2).", "ff"},
    {"Kombiniertes Turnier: vermerken, wer genehmigt hat (%1; Entscheidung vor Turnierbeginn, %2) – im Kasten „Kombiniertes Turnier“ eintragen.", "ff"},
    {"Kombiniertes Turnier: %1 %2 noch im Partnerturnier – im Kasten „Kombiniertes Turnier“ übernehmen (im Netz am Hauptrechner; das Turnier vorher am Arbeitsplatz schließen).", "zs"},
    {"Diese Paarzahl ist nach dem Regelwerk nicht zulässig. Zulässig: %1.", "-"},
    // Vor dem Abschluss
    {"%1: Teilnehmer der nächsten Runde nicht festgelegt", "r"},
    {"%1: Teilnehmer der nächsten Runde nicht festgelegt (TSO D 4.5)", "r"},
    {"%1: Qualifizierte nicht schriftlich bekanntgegeben", "r"},
    {"%1: Qualifizierte nicht schriftlich bekanntgegeben (TSO %2, D 4.5.4)", "rf"},
    {"%1: Ergebnis der Ausgeschiedenen nicht ausgehängt", "r"},
    {"%1: Ergebnis der Ausgeschiedenen nicht ausgehängt (TSO %2)", "rf"},
    {"%1: Das Starterfeld passt nach einer Korrektur nicht mehr zum Ergebnis der Runde davor. Mit „Zurück“ bis „%2“ gehen und dort entscheiden", "rr"},
    {"%1: Das Starterfeld passt nach einer Korrektur nicht mehr zum Ergebnis der Runde davor. Mit „Zurück“ bis „%2“ gehen und dort entscheiden (TSO %3)", "rrf"},
    {"Wertungszettel zur Einsendung binnen drei Tagen nicht vorbereitet (TSO %1)", "f"},
    {"Turnierform verschieden (%1 / %2) – es gilt die des führenden Turniers.", "kk"},
    {"%1 Wertung(en) fehlen (zuerst %2). Eine fehlende Wertung zählt nicht als 0: nachtragen oder den Wertungsrichter für diese Runde als ausgefallen markieren.", "z-"},
    {"Stichrunde(n) offen (TSO %1)", "f"},
    {"Turnierbericht fehlt (TSO %1)", "f"},
    {"Entscheidungen des Turnierleiters ohne Begründung im Turnierbericht (TSO %1)", "f"},
};

// Sätze und Satzteile ohne Werte. Auch fester Text geht nur hinaus, wenn er hier oder oben steht: Ein Satz
// wie „Equality-Paar …: Mindestalter bestätigen“ sagt ohne jeden Namen etwas über ein einzelnes Paar.
constexpr const char *kErlaubtFest[] = {
    "beginnt, bevor die Runde davor zu Ende ist",
    "liegt an einem anderen Tag als die erste Runde",
    "fehlt",
    "fehlen",
    "Punkt",
    "Punkte",
    "Pause mindestens",
    "Wertungsgericht: ",
    "Meldung steht",
    "Meldungen stehen",
    "Das Turnier fällt aus.",
    "Das Turnier ist abgeschlossen.",
    "Es braucht mindestens drei Wertungsrichter.",
    "Keine Tänze festgelegt.",
    "Weniger als zwei gemeldete Paare.",
    "Kein Turnierleiter benannt.",
    "Keine Chairperson benannt.",
    "Wertungsrichter, Tänze und Turnierleiter sind festgelegt",
    "Wertungsrichter, Tänze und Chairperson sind festgelegt",
    "Es braucht mindestens zwei anwesende Paare.",
    "Es braucht mindestens zwei gemeldete oder anwesende Paare.",
    "Kein Beisitzer benannt.",
    "Mindestens drei Wertungsrichter (TSO D 8.1.5/8.1.8: kleinste vorgesehene Zahl)",
    "Noch kein Wertungsrichter als anwesend eingecheckt.",
    "Die Runde ist noch nicht angelegt.",
    "Die Runde hat keine Tänze.",
    "Die Runde hat keine Wertungsrichter.",
    "Die Runde hat keine Paare.",
    "Der Runde sind keine Wertungsrichter zugeteilt.",
    "Kreuzvorgabe (Paare der nächsten Runde) fehlt oder passt nicht.",
    "Es liegt keine Auslosung vor.",
    "Die Auslosung passt nicht zum Starterfeld.",
    "Die Startfolge ist noch nicht gelost.",
    "Die Startfolge passt nicht zum Starterfeld.",
    "Startfolge liegt vor",
    "Die Startfolge der Solotänze ist noch nicht gelost.",
    "Die Startfolge der Solotänze passt nicht zum Starterfeld.",
    "Die Duelle sind noch nicht gelost.",
    "Die Auslosung der Duelle passt nicht zum Starterfeld.",
    "Startfolge der Solotänze liegt vor",
    "Auslosung liegt vor",
    "Noch nicht ausgelost",
    "Keine Auslosung nötig",
    "Die WR-Gruppen sind noch nicht gelost.",
    "Die WR-Gruppen passen nicht zum Wertungsgericht: bitte neu losen.",
    "Die WR-Gruppen sind nicht gleich groß: bitte neu losen.",
    "Die WR-Gruppen sind nicht gleich groß; es braucht eine gerade Zahl von Wertungsrichtern. Auswege unter „Sonderfall …“: einen Ersatz einsetzen, den Ausfall zurücknehmen oder einen weiteren Wertungsrichter herausnehmen. Danach die Gruppen neu losen.",
    "Eine Gruppe enthält einen Wertungsrichter, der nicht zum Wertungsgericht der Runde gehört.",
    "Die Wertungen der Endrunde sind unvollständig.",
    "Die Endrunde ist nicht auswertbar.",
    "Noch nicht alle Plätze eingegeben.",
    "Noch nicht alle AJS-Wertungen eingegeben.",
    "Keine Kreuzrunde.",
    "Keine Endrunde.",
    "Die Paarzahl der nächsten Runde ist nicht gewählt.",
    "Diese Paarzahl ist nach dem Regelwerk nicht zulässig.",
    "Die Entscheidung braucht eine Begründung für den Turnierbericht.",
    "Platzgleichheit am Schnitt (WDSF E.8.1.2).",
    "Platzgleichheit am Teiler: mehr Paare als vorgesehen können weiterkommen (TSO F I 6.5.4.3).",
    "Die Chairperson entscheidet über den Finalschnitt und vermerkt ihre Begründung.",
    "Die TSO regelt diesen Fall nicht ausdrücklich: der Turnierleiter entscheidet mit Begründung.",
    "Die schon angelegte nächste Runde hat ein anderes Starterfeld und wird beim Weiter ersetzt.",
    "Die Stichrunde ist noch nicht gewertet.",
    "Das Ergebnis liegt vor",
    "Alle Punkte vor dem Abschluss erledigt",
    "Chairperson nicht benannt",
    "Turnierleiter nicht benannt (TSO D 2.1)",
    "Beisitzer nicht benannt (TSO D 2.1, D 4.4)",
    "Keine Runde getanzt",
    "Letzte Runde ist keine Endrunde",
    "Letzte Runde ist keine Endrunde (TSO F I 6.5.1.1)",
    "Stichrunde(n) offen",
    "Nächster Schritt: „In die Runde aufnehmen …“. Aufgenommene tanzen in jedem Tanz in der letzten Gruppe mit, alle anderen behalten ihre Gruppen.",
    "Ergebnisliste nicht erstellt",
    "Ergebnisliste nicht erstellt (TSO D 5.5.5)",
    "Aufstiegspunkte und -plätze nicht eingetragen (TSO F I 7.1, D 5.5.5)",
    "Turnierbericht fehlt",
    "Entscheidungen des Turnierleiters ohne Begründung im Turnierbericht",
    "Unterschriften von Turnierleiter und Beisitzer unter den Turnierunterlagen fehlen",
    "Unterschriften von Turnierleiter und Beisitzer unter den Turnierunterlagen fehlen (TSO D 7.2)",
    "ESV-Ergebnisdatei nicht erstellt (TSO D 7.2)",
    "Wertungszettel zur Einsendung nicht vorbereitet",
    "Datensicherung des Turniers fehlt (Betrieb, keine TSO-Vorgabe)",
};

// Sätze, die Teilergebnisse oder Vorfälle nennen: hinaus geht nur, was zu tun ist.
constexpr const char *kKombi = "Dieses Turnier ist kombiniert: Getanzt wird im führenden Turnier, die Plätze kommen von dort.";
constexpr const char *kBericht = "Im Turnierbericht fehlt noch ein Vermerk oder eine Begründung.";
struct Ersatz {
    const char *vorlage;
    const char *text;
};
constexpr Ersatz kErsatz[] = {
    {"Nr. %1 (%2) ist anwesend, steht aber in keiner Gruppe der %3 und auf keinem Wertungsrichterzettel.", "Ein Starter ist anwesend, steht aber in keiner Gruppe der ersten Runde."},
    {"Nr. %1 (%2) ist anwesend, fehlt aber in der schon angelegten %3.", "Ein Starter ist anwesend, fehlt aber in der schon angelegten ersten Runde."},
    {"%1 %2 erst in der zweiten Runde ein (Startnummern %3).", "Gesetzte Paare steigen erst in einer späteren Runde ein."},
    {"%1 %2 nicht in der Vorrunde und %3 erst in der Zwischenrunde ein, für die sie gesetzt sind (Startnummern %4; TSO F I 4.2.4/4.4.4).", "Gesetzte Paare steigen erst in einer späteren Runde ein."},
    {"Mit „%1“ kombiniert: gemeinsam getanzt wird dort, die Plätze kommen aus dem Teilergebnis.", kKombi},
    {"Kombiniert mit „%1“: gemeinsam getanzt wird dort, die Plätze dieses Turniers ergeben sich aus dem Teilergebnis (%2).", kKombi},
    {"Platz %1 ist geteilt: Stichrunde noch nicht entschieden.", "Über eine Stichrunde ist noch zu entscheiden."},
    {"Platz %1 ist geteilt: Das Regelwerk sieht eine Stichrunde vor.", "Über eine Stichrunde ist noch zu entscheiden."},
    {"Stichrunde wegen Gleichstand über einen Meisterschaftsplatz ist Pflicht (%1).", "Über eine Stichrunde ist noch zu entscheiden."},
    {"Stichrunde(n) auch nach Skating geteilt – Entscheidung der Turnierleitung dokumentieren (TSO %1, %2)", kBericht},
    {"Disqualifikation(en) ohne Begründung", kBericht},
    {"Disqualifikation(en) ohne Begründung (TSO %1)", kBericht},
    {"Ausfall-Vermerk(e) unvollständig", kBericht},
    {"Vorkommnis(se) nicht im Turnierbericht (TSO %1)", kBericht},
    {"ESV-Ergebnisdatei für „%1“ nicht erstellt (gemeinsam getanzt, TSO D 7.2)", "Die ESV-Ergebnisdatei des mitgetanzten Turniers ist nicht erstellt."},
};

QString q(const std::string &s) { return QString::fromStdString(s); }

const QHash<QString, QString> &erlaubt()
{
    static const QHash<QString, QString> h = [] {
        QHash<QString, QString> x;
        for (const Freigabe &f : kErlaubt)
            x.insert(QString::fromUtf8(f.vorlage), QString::fromLatin1(f.werte));
        for (const char *f : kErlaubtFest)
            x.insert(QString::fromUtf8(f), QString());
        return x;
    }();
    return h;
}

const QHash<QString, QString> &ersatz()
{
    static const QHash<QString, QString> h = [] {
        QHash<QString, QString> x;
        for (const Ersatz &e : kErsatz)
            x.insert(QString::fromUtf8(e.vorlage), QString::fromUtf8(e.text));
        return x;
    }();
    return h;
}

} // namespace

// Startgruppen, Klassen, Turnierarten und -formen der mitgelieferten Regelwerke. Eigene Regeldateien
// und freie Eingaben können dort beliebigen Text haben.
void sammleBegriffe(const Regelwerk &r, QSet<QString> &l)
{
    for (const Wettbewerbsart &w : r.wettbewerbsarten) {
        l << q(w.name);
        for (const auto *x : {&w.startgruppen, &w.startklassen})
            for (const std::string &y : *x)
                l << q(y);
        for (const Turnierart &a : w.turnierarten)
            l << q(a.name);
        for (const Turnierform &f : w.turnierformen)
            l << q(f.kuerzel);
    }
}

bool bekannterBegriff(const QString &s)
{
    static const QSet<QString> liste = [] {
        QSet<QString> l;
        for (const Regelwerk *r : angemeldeteRegelwerke())
            if (r->herkunft == Regelherkunft::Mitgeliefert)
                sammleBegriffe(*r, l);
        return l;
    }();
    return liste.contains(s) || !englischerBegriff(s.toStdString()).empty();
}

namespace {

bool bekannteRunde(const QString &s)
{
    static const QRegularExpression zahl(QStringLiteral("^(\\d{1,2}\\. (Zwischenrunde|Runde)|Runde \\d{1,2})$"));
    return zahl.match(s).hasMatch() || !englischerBegriff(s.toStdString()).empty();
}

bool passtZu(QChar form, const QString &s)
{
    static const QRegularExpression z(QStringLiteral("^\\d{1,3}(\\.?[-–]\\d{1,3}\\.?)?$")), u(QStringLiteral("^\\d{1,2}:\\d{2}$")),
        f(QStringLiteral("^(TSO |WDSF |Rules |HB |Chairperson's Handbook |Anhang )*[A-P]?( ?[IVX]+)?[ .]?\\d{1,2}(\\.\\d{1,2}){0,5}\\.?$"));
    switch (form.toLatin1()) {
    case 'z':
    case 'p': return z.match(s).hasMatch();
    case 'u': return u.match(s).hasMatch();
    case 'f': return f.match(s).hasMatch();
    case 'k': return bekannterBegriff(s);
    case 'r': return bekannteRunde(s);
    case 't': {
        const QStringList l = s.split(QStringLiteral(", "));
        return std::all_of(l.begin(), l.end(), [](const QString &x) { return !tanzkuerzel(x.toStdString()).empty() || !englischerBegriff(x.toStdString()).empty(); });
    }
    }
    return false;
}

struct Geprueft {
    QString text;
    qsizetype verdeckt = 0; // Zeichen, die nicht hinausgehen
};

constexpr int kTeilsatz = 10; // ab dieser Tiefe ein Wert in einem anderen Satz
Geprueft pruefe(const QString &s, int tiefe);

Geprueft wert(QChar form, const QString &s, int tiefe)
{
    if (s.isEmpty())
        return {};
    if (form == u's')
        return pruefe(s, tiefe + kTeilsatz);
    return passtZu(form, s) ? Geprueft{s, 0} : Geprueft{kWeg, s.size()};
}

Geprueft setzeEin(const Kernzerlegung &z, const QString &formen, int tiefe)
{
    QStringList werte = z.werte;
    QString je; // Form je Wert; Bruchstücke haben vor und hinter sich einen Teilsatz
    for (qsizetype i = 0, n = 0; i < z.nummern.size(); ++i)
        je += z.nummern[i] >= kDavor ? QChar(u's') : n < formen.size() ? formen[n++] : QChar(u'-');
    // Zwei Werte, die nur ein Leerzeichen trennt („Pause mindestens“ + „10“): Grenze dort, wo beide passen.
    for (qsizetype i = 0; i + 1 < werte.size(); ++i) {
        if (z.fest[i + 1] != QLatin1String(" "))
            continue;
        const QString beide = werte[i] + u' ' + werte[i + 1];
        for (qsizetype p = beide.indexOf(u' '); p >= 0; p = beide.indexOf(u' ', p + 1))
            if (!wert(je[i], beide.left(p), tiefe).verdeckt && !wert(je[i + 1], beide.mid(p + 1), tiefe).verdeckt) {
                werte[i] = beide.left(p);
                werte[i + 1] = beide.mid(p + 1);
                break;
            }
    }
    int felder = 0;
    for (qsizetype i = 0; i < werte.size(); ++i)
        if (je[i] == u'p')
            felder = std::max(felder, werte[i].toInt());
    if (felder < kKleinesFeld)
        je.replace(u'p', u'-');
    Geprueft g{z.fest.front(), 0};
    for (qsizetype i = 0; i < werte.size(); ++i) {
        const Geprueft w = wert(je[i], werte[i], tiefe);
        g.text += w.text + z.fest[i + 1];
        g.verdeckt += w.verdeckt;
    }
    return g;
}

std::optional<Geprueft> pruefeAnzahl(const QString &s, int tiefe)
{
    // „3 Unterschriften fehlen“
    static const QRegularExpression anzahl(QStringLiteral("^(\\d{1,3} )(.+)$"));
    if (const auto m = anzahl.match(s); m.hasMatch() && tiefe < kTeilsatz) {
        for (const Kernzerlegung &z : zerlegeKernsatz(m.captured(2)))
            if (const auto e = ersatz().constFind(z.vorlage); e != ersatz().cend())
                return Geprueft{*e, 0};
        if (const Geprueft g = pruefe(m.captured(2), tiefe + 1); !g.verdeckt)
            return Geprueft{m.captured(1) + g.text, 0};
    }
    return std::nullopt;
}

Geprueft pruefe(const QString &s, int tiefe)
{
    Geprueft bestes{kWeg, s.size()};
    if (tiefe > 6 * kTeilsatz || s.isEmpty())
        return bestes;
    const auto nimm = [&bestes](const Geprueft &g) {
        if (g.verdeckt < bestes.verdeckt)
            bestes = g;
    };
    // Die genaueste Vorlage entscheidet. Ist sie nicht freigegeben, geht der ganze Satz nicht hinaus.
    bool fremd = false;
    for (const Kernzerlegung &z : zerlegeKernsatz(s)) {
        if (const auto e = ersatz().constFind(z.vorlage); e != ersatz().cend())
            return {*e, 0};
        const auto f = erlaubt().constFind(z.vorlage);
        if (f == erlaubt().cend()) {
            // Ein Bruchstück („Kreuz“) steckt auch in freigegebenen Sätzen und sagt für sich nichts.
            fremd |= z.nummern.isEmpty() || std::any_of(z.nummern.begin(), z.nummern.end(), [](int n) { return n < kDavor; });
        } else if (!fremd) {
            nimm(setzeEin(z, *f, tiefe));
        }
        if (!bestes.verdeckt)
            return bestes;
    }
    if (!fremd)
        if (const auto g = pruefeAnzahl(s, tiefe))
            return *g;
    // „Endrunde: Hinweis“
    if (const qsizetype i = s.indexOf(QLatin1String(": ")); i > 0 && !fremd && bekannteRunde(s.left(i))) {
        Geprueft g = pruefe(s.mid(i + 2), tiefe + 1);
        if (g.text != kWeg) {
            g.text.prepend(s.left(i + 2));
            nimm(g);
        }
    }
    return bestes;
}

QString zustandKurz(const Turnier &t)
{
    switch (t.ablauf.zustand) {
    case Ablaufzustand::Laeuft: return QStringLiteral("läuft");
    case Ablaufzustand::Abgeschlossen: return QStringLiteral("abgeschlossen");
    case Ablaufzustand::Ausgefallen: return QStringLiteral("ausgefallen");
    default: return QString::fromUtf8(zustandText(turnierstand(t).zustand));
    }
}

QString weiterKurz(const Hindernis &h)
{
    return h.art == Hindernisart::Keins ? QStringLiteral("frei") : h.art == Hindernisart::Wartet ? QStringLiteral("wartet auf eine Eingabe") : QStringLiteral("blockiert");
}

QString fassung(const Veranstaltung &v, const Turnier &t)
{
    if (!mitgelieferteFassung(v, t))
        return QStringLiteral("eigene Regeldatei");
    const std::string name = regelwerkDesTurniers(v, t).name;
    for (const Regelwerk *r : angemeldeteRegelwerke())
        if (r->herkunft == Regelherkunft::Mitgeliefert && r->anzeigename == name)
            return q(name);
    return QStringLiteral("mitgelieferte Fassung");
}

QString sperre(const Turnier &t, const Programmlage &p)
{
    if (p.nurAnsicht)
        return QStringLiteral("Dieser Rechner ist Arbeitsplatz mit „nur Ansicht“. Bearbeitet wird am Hauptrechner oder an einem Rechner, der das Turnier übernommen hat.");
    if (p.woandersBearbeitet.contains(t.id))
        return QStringLiteral("Das Turnier wird gerade an einem anderen Rechner bearbeitet. Hier ist es nur zu sehen, „Weiter“ ist grau. Ist es dort geschlossen, lässt es sich im Turnierfenster mit "
                              "„Bearbeiten übernehmen“ hierher holen.");
    return {};
}

} // namespace

QString kernmeldungOhnePersonen(const QString &meldung)
{
    const Geprueft g = pruefe(meldung.trimmed(), 0);
    return g.text == kWeg ? QStringLiteral("[Meldung ausgeblendet, sie steht auf dem Bildschirm]") : g.text;
}

QStringList freigegebeneKernvorlagen() { return erlaubt().keys() + ersatz().keys(); }

QString turnierOhneTitel(const Turnier &t)
{
    QStringList l;
    for (const std::string &s : {t.wettbewerbsart == "Einzel" ? std::string() : t.wettbewerbsart, t.startgruppe, t.startklasse, t.turnierart})
        if (!s.empty())
            l << (bekannterBegriff(q(s)) ? q(s) : kWeg);
    if (!t.turnierform.empty())
        l << (bekannterBegriff(q(t.turnierform)) ? QStringLiteral("(%1)").arg(q(t.turnierform)) : kWeg);
    return l.isEmpty() ? QStringLiteral("ohne Startgruppe und Klasse") : l.join(u' ');
}

namespace {

const char *rechnerstand(const Programmlage &p)
{
    if (p.rolle == Programmlage::Rolle::Arbeitsplatz)
        return p.verbunden ? "Arbeitsplatz, mit dem Hauptrechner verbunden" : "Arbeitsplatz, ohne Verbindung zum Hauptrechner";
    return p.rolle == Programmlage::Rolle::Hauptrechner ? "Hauptrechner, im Netz bereitgestellt" : "einzelner Rechner, nicht im Netz bereitgestellt";
}

const char *speicherstand(const Programmlage &p)
{
    if (p.rolle == Programmlage::Rolle::Arbeitsplatz)
        return "wird am Hauptrechner gespeichert";
    if (!p.datei)
        return "nein, die Veranstaltung hat noch keine Datei";
    return p.gespeichert ? "ja" : "die letzte Änderung noch nicht, das geschieht von selbst nach wenigen Sekunden";
}

QJsonObject turnierzeile(const Veranstaltung &v, const Turnier &t, int nr, const std::vector<std::string> &tage, const Programmlage &p)
{
    const Hindernis h = weiterHindernis(v, t, AblaufSeite::kontextFuer(v, &t, p.regelwerk));
    QJsonObject o{{"nummer", nr}, {"turnier", turnierOhneTitel(t)}, {"zustand", zustandKurz(t)}};
    if (const auto i = std::find(tage.begin(), tage.end(), t.datum); i != tage.end())
        o["turniertag"] = static_cast<int>(i - tage.begin()) + 1;
    if (passtZu(u'u', q(t.uhrzeit)))
        o["beginn"] = q(t.uhrzeit);
    if (t.ablauf.zustand != Ablaufzustand::Abgeschlossen && t.ablauf.zustand != Ablaufzustand::Ausgefallen) {
        o["schritt"] = QString::fromUtf8(schrittName(t.ablauf.schritt));
        const Turnier *fuehrend = fuehrendesTurnier(v, t);
        o["weiter"] = fuehrend ? QStringLiteral("wird in Nummer %1 mitgetanzt").arg(fuehrend - v.turniere.data() + 1) : weiterKurz(h);
    }
    if (p.offeneFenster.contains(t.id))
        o["im_fenster_offen"] = true;
    if (p.woandersBearbeitet.contains(t.id))
        o["an_anderem_rechner"] = true;
    return o;
}

} // namespace

QJsonObject diagnoseVeranstaltung(const Veranstaltung &v, const Programmlage &p)
{
    const std::vector<std::string> tage = turniertage(v);
    QJsonArray liste, fassungen;
    int nr = 0;
    for (const Turnier &t : v.turniere) {
        liste.append(turnierzeile(v, t, ++nr, tage, p));
        if (const QString f = fassung(v, t); !fassungen.contains(f))
            fassungen.append(f);
    }
    static const QRegularExpression version(QStringLiteral("^[0-9][0-9A-Za-z.+-]{0,30}$"));
    const QString programm = QCoreApplication::applicationVersion();
    QJsonObject o{{"programmversion", version.match(programm).hasMatch() ? programm : QStringLiteral("unbekannt")},
                  {"regelwerke", fassungen},
                  {"turniertage", static_cast<int>(tage.size())},
                  {"turniere", liste},
                  {"testveranstaltung", istTestveranstaltung(v)},
                  {"rechner", rechnerstand(p)},
                  {"gespeichert", speicherstand(p)}};
    if (v.turniere.empty())
        o["hinweis"] = "Es sind noch keine Turniere angelegt.";
    return o;
}

namespace {

QJsonObject weiterstand(const Turnier &t, const Hindernis &h, const std::vector<Startwarnung> &warnungen)
{
    const bool startfehler = std::any_of(warnungen.begin(), warnungen.end(), [](const Startwarnung &w) { return w.schwere == Pruefhinweis::Schwere::Fehler; });
    const QString knopf = AblaufSeite::weiterText(t.ablauf.schritt, t.ablauf.schritt == Ablaufschritt::Pruefung && startfehler);
    QJsonObject weiter{{"knopf", knopf.isEmpty() ? QStringLiteral("Knopf unten rechts") : knopf}, {"stand", weiterKurz(h)}};
    if (!h.text.empty())
        weiter["grund"] = kernmeldungOhnePersonen(q(h.text));
    if (!h.stand.empty() && h.stand != h.text)
        weiter["fortschritt"] = kernmeldungOhnePersonen(q(h.stand));
    return weiter;
}

QJsonArray warnliste(const std::vector<Startwarnung> &warnungen)
{
    QJsonArray warn;
    for (const Startwarnung &w : warnungen)
        warn.append(QJsonObject{{"schwere", w.schwere == Pruefhinweis::Schwere::Fehler ? "Fehler, sperrt aber nicht" : "Warnung"}, {"text", kernmeldungOhnePersonen(q(w.text))}});
    return warn;
}

// Was schon als Startwarnung dasteht, steht nicht noch einmal unter den Hinweisen.
QJsonArray hinweisliste(const std::vector<std::string> &texte, const std::vector<Startwarnung> &warnungen)
{
    QJsonArray hinweise;
    for (const std::string &x : texte)
        if (std::none_of(warnungen.begin(), warnungen.end(), [&x](const Startwarnung &w) { return w.text == x; }))
            if (const QString s = kernmeldungOhnePersonen(q(x)); !hinweise.contains(s))
                hinweise.append(s);
    return hinweise;
}

QJsonArray abschlusspunkte(const std::vector<Abschlusspunkt> &offen)
{
    QJsonArray punkte;
    for (const Abschlusspunkt &x : offen)
        punkte.append(QJsonObject{{"text", kernmeldungOhnePersonen(q(x.text))}, {"fehler", x.fehler}, {"noch_zu_beheben", x.korrigierbar}});
    return punkte;
}

} // namespace

QJsonObject diagnoseTurnier(const Veranstaltung &v, const Turnier &t, int nummer, const Programmlage &p, const std::string &jetzt)
{
    const Ablaufkontext k = AblaufSeite::kontextFuer(v, &t, p.regelwerk);
    const Hindernis h = weiterHindernis(v, t, k);
    QJsonObject o{{"nummer", nummer}, {"turnier", turnierOhneTitel(t)}, {"zustand", zustandKurz(t)}, {"regelwerk", fassung(v, t)}};
    if (p.offeneFenster.contains(t.id))
        o["im_fenster_offen"] = true;
    if (const QString s = sperre(t, p); !s.isEmpty())
        o["gesperrt"] = s;
    if (const Turnier *f = fuehrendesTurnier(v, t)) // die Meldung nennt nur den Titel, und der bleibt verdeckt
        o["getanzt_wird_in_nummer"] = static_cast<int>(f - v.turniere.data()) + 1;
    if (t.ablauf.zustand == Ablaufzustand::Abgeschlossen) {
        o["erklaerung"] = "Das Turnier ist abgeschlossen. Ändern geht nur über „Korrektur: Turnier wieder öffnen …“ im Reiter „Abschluss“, mit Begründung.";
        return o;
    }
    if (t.ablauf.zustand == Ablaufzustand::Ausgefallen) {
        o["erklaerung"] = "Das Turnier ist als ausgefallen vermerkt. Zurücknehmen lässt sich das unter „Sonderfall …“, „Ausfall zurücknehmen …“.";
        return o;
    }
    const auto warnungen = startwarnungen(v, t, k);
    o["schritt"] = QString::fromUtf8(schrittName(t.ablauf.schritt));
    if (const int r = t.ablauf.runde; r >= 0 && r < static_cast<int>(t.runden.size()) && t.ablauf.schritt >= Ablaufschritt::Rundenermittlung && t.ablauf.schritt < Ablaufschritt::Turnierende) {
        const QString name = q(rundenName(t, r));
        o["runde"] = bekannteRunde(name) ? name : QStringLiteral("Runde %1").arg(r + 1);
    }
    o["weiter"] = weiterstand(t, h, warnungen);
    if (const QJsonArray warn = warnliste(warnungen); !warn.isEmpty())
        o["startwarnungen"] = warn;
    if (const QJsonArray hinweise = hinweisliste(schrittHinweise(v, t, k, jetzt), warnungen); !hinweise.isEmpty())
        o["hinweise"] = hinweise;
    if (t.ablauf.schritt == Ablaufschritt::Turnierende)
        o["offen_vor_dem_abschluss"] = abschlusspunkte(offeneAbschlusspunkte(abschlusslageImTurnier(v, t, k.abschluss)));
    return o;
}

QJsonObject diagnoseVerbindung(const QList<Befund> &b)
{
    QJsonArray l;
    for (const Befund::Art art : {Befund::Art::Fehler, Befund::Art::Hinweis, Befund::Art::Gut})
        for (const Befund &x : b) {
            if (x.art != art)
                continue;
            QJsonObject o{{"art", art == Befund::Art::Fehler ? "Fehler" : art == Befund::Art::Hinweis ? "Hinweis" : "in Ordnung"}, {"text", x.text}};
            if (!x.rat.isEmpty())
                o["rat"] = x.rat;
            l.append(o);
        }
    return {{"befunde", l},
            {"anmerkung", "Namen von Geräten, Rechnern und WLANs sowie Adressen sind durch Nummern ersetzt. Mit den richtigen Namen steht dasselbe unter „Hilfe → Verbindung prüfen“."}};
}

} // namespace tz
