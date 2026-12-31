#include "anzeigenamen.h"

#include "sprache.h"

#include "kern/begriffe.h"
#include "kern/programm.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/zeitplan.h"
#include "texte/kernsaetze.h"

#include <QCoreApplication>
#include <QRegularExpression>

#include <algorithm>

namespace tz {

namespace {

// Nur zum Einsammeln durch lupdate: Texte, die kernText übersetzt.
[[maybe_unused]] const char *const kKerntexte[] = {
    // zustandText
    QT_TRANSLATE_NOOP("Kern", "noch nicht begonnen"),
    QT_TRANSLATE_NOOP("Kern", "läuft"),
    QT_TRANSLATE_NOOP("Kern", "abgeschlossen"),
    QT_TRANSLATE_NOOP("Kern", "ausgefallen"),
    QT_TRANSLATE_NOOP("Kern", "kombiniert"),
    // standText und Kurzstand mit Endergebnis
    QT_TRANSLATE_NOOP("Kern", "fertig"),
    QT_TRANSLATE_NOOP("Kern", "Turnierende offen"),
    QT_TRANSLATE_NOOP("Kern", "Platz 1 geteilt"),
    QT_TRANSLATE_NOOP("Kern", "Redance offen"),
    // anzeigeWertung
    QT_TRANSLATE_NOOP("Kern", "Kreuze"),
    QT_TRANSLATE_NOOP("Kern", "Skating"),
    QT_TRANSLATE_NOOP("Kern", "Plätze (Majorität)"),
    QT_TRANSLATE_NOOP("Kern", "Absolute Wertung (AJS)"),
    // schrittName
    QT_TRANSLATE_NOOP("Kern", "Prüfung vor dem Start"),
    QT_TRANSLATE_NOOP("Kern", "Check-in"),
    QT_TRANSLATE_NOOP("Kern", "Rundenermittlung"),
    QT_TRANSLATE_NOOP("Kern", "Wertungen erfassen"),
    QT_TRANSLATE_NOOP("Kern", "Qualifikation"),
    QT_TRANSLATE_NOOP("Kern", "Endrundenergebnis"),
    QT_TRANSLATE_NOOP("Kern", "Turnierende"),
    // zahlartText
    QT_TRANSLATE_NOOP("Kern", "bar"),
    QT_TRANSLATE_NOOP("Kern", "Überweisung"),
    QT_TRANSLATE_NOOP("Kern", "sonstige"),
    // Startliste (seiten.cpp) und anlassText
    QT_TRANSLATE_NOOP("Kern", "offen"),
    QT_TRANSLATE_NOOP("Kern", "anwesend"),
    QT_TRANSLATE_NOOP("Kern", "fehlt entschuldigt"),
    QT_TRANSLATE_NOOP("Kern", "fehlt unentschuldigt"),
    QT_TRANSLATE_NOOP("Kern", "regulär"),
    QT_TRANSLATE_NOOP("Kern", "nachgemeldet"),
    QT_TRANSLATE_NOOP("Kern", "abgemeldet"),
    QT_TRANSLATE_NOOP("Kern", "mittanzender Sieger"),
    QT_TRANSLATE_NOOP("Kern", "Aufsteiger"),
    QT_TRANSLATE_NOOP("Kern", "zeitgesteuert"),
    QT_TRANSLATE_NOOP("Kern", "von Hand"),
    QT_TRANSLATE_NOOP("Kern", "nach Auslosung"),
    QT_TRANSLATE_NOOP("Kern", "nach Wertungsrichterzettel"),
    QT_TRANSLATE_NOOP("Kern", "Rundenende"),
    QT_TRANSLATE_NOOP("Kern", "vor Import"),
    QT_TRANSLATE_NOOP("Kern", "vor Wiederherstellen"),
    QT_TRANSLATE_NOOP("Kern", "vor Fassungswechsel"),
    QT_TRANSLATE_NOOP("Kern", "vor Ersetzen der Runden"),
    QT_TRANSLATE_NOOP("Kern", "unbekannt"),
    // Listennamen (listenkatalog)
    QT_TRANSLATE_NOOP("Kern", "Startliste"),
    QT_TRANSLATE_NOOP("Kern", "Korrigierte Startliste"),
    QT_TRANSLATE_NOOP("Kern", "Ergebnisliste"),
    QT_TRANSLATE_NOOP("Kern", "Wertungstabelle Endrunde"),
    QT_TRANSLATE_NOOP("Kern", "Wertungsrichterzettel"),
    QT_TRANSLATE_NOOP("Kern", "Rundenauslosung nach Gruppen"),
    QT_TRANSLATE_NOOP("Kern", "Rundenauslosung nach Paaren"),
    QT_TRANSLATE_NOOP("Kern", "Qualifizierte Paare"),
    QT_TRANSLATE_NOOP("Kern", "Ausgeschiedene Paare"),
    QT_TRANSLATE_NOOP("Kern", "Wertungen der Runde"),
    QT_TRANSLATE_NOOP("Kern", "Nationen und Vereine"),
    QT_TRANSLATE_NOOP("Kern", "Wertungsrichter"),
    QT_TRANSLATE_NOOP("Kern", "Wertungsgerichte"),
    QT_TRANSLATE_NOOP("Kern", "Turnierleitung und Offizielle"),
    QT_TRANSLATE_NOOP("Kern", "Wertungsrichter-Einsatzplan"),
    QT_TRANSLATE_NOOP("Kern", "Einsatzplan Turnierleitung"),
    QT_TRANSLATE_NOOP("Kern", "Gesamte Startliste"),
    QT_TRANSLATE_NOOP("Kern", "Programm"),
    QT_TRANSLATE_NOOP("Kern", "Zeitplan"),
    QT_TRANSLATE_NOOP("Kern", "Blanko-Endrundentabelle"),
    QT_TRANSLATE_NOOP("Kern", "Turnierbericht"),
    QT_TRANSLATE_NOOP("Kern", "Startliste mit Ergebnis"),
    QT_TRANSLATE_NOOP("Kern", "Wertungstabelle gesamt"),
    QT_TRANSLATE_NOOP("Kern", "Qualifikationsübersicht"),
    QT_TRANSLATE_NOOP("Kern", "Deckblatt"),
    QT_TRANSLATE_NOOP("Kern", "Urkunden"),
    QT_TRANSLATE_NOOP("Kern", "Startnummern"),
    QT_TRANSLATE_NOOP("Kern", "Wertungsrichterzettel Stichrunde"),
    QT_TRANSLATE_NOOP("Kern", "Wertung der Stichrunde"),
    QT_TRANSLATE_NOOP("Kern", "Wertungsrichterzettel AJS"),
    QT_TRANSLATE_NOOP("Kern", "Ergebnisliste AJS"),
    QT_TRANSLATE_NOOP("Kern", "Einzelwertungen AJS"),
    QT_TRANSLATE_NOOP("Kern", "Wertungsabweichungen AJS (vertraulich)"),
    QT_TRANSLATE_NOOP("Kern", "Wertungsabweichungen Endrunde (vertraulich)"),
    QT_TRANSLATE_NOOP("Kern", "Check-in-Liste mit Codes"),
    QT_TRANSLATE_NOOP("Kern", "Siegerehrungsliste"),
    QT_TRANSLATE_NOOP("Kern", "Vorstellungsliste"),
    QT_TRANSLATE_NOOP("Kern", "Medaillenspiegel"),
    QT_TRANSLATE_NOOP("Kern", "Errechnete Kombination"),
    QT_TRANSLATE_NOOP("Kern", "Startgeld-Abrechnung"),
    QT_TRANSLATE_NOOP("Kern", "Individuelle Wertungen"),
    QT_TRANSLATE_NOOP("Kern", "Abgleich der digitalen Wertung"),
    QT_TRANSLATE_NOOP("Kern", "Vorläufige Wertungstabelle"),
    QT_TRANSLATE_NOOP("Kern", "Wertungstabelle Skating"),
    QT_TRANSLATE_NOOP("Kern", "Ergebnis nach LTV"),
    QT_TRANSLATE_NOOP("Kern", "Punkte und Aufstieg"),
    QT_TRANSLATE_NOOP("Kern", "Zugeloste Partner"),
    QT_TRANSLATE_NOOP("Kern", "Ausgefüllte Wertungsrichterzettel"),
    QT_TRANSLATE_NOOP("Kern", "WDSF-Turnierbericht"),
    // Wettbewerbsarten und Turnierformen (regelwerk/*.json)
    QT_TRANSLATE_NOOP("Kern", "Einzel"),
    QT_TRANSLATE_NOOP("Kern", "Einzeltanzwettbewerb"),
    QT_TRANSLATE_NOOP("Kern", "Formation JMC"),
    QT_TRANSLATE_NOOP("Kern", "Small Group"),
    QT_TRANSLATE_NOOP("Kern", "Solo"),
    QT_TRANSLATE_NOOP("Kern", "Solo männlich"),
    QT_TRANSLATE_NOOP("Kern", "Solo weiblich"),
    QT_TRANSLATE_NOOP("Kern", "Duo"),
    QT_TRANSLATE_NOOP("Kern", "Solo Standard/Latein"),
    QT_TRANSLATE_NOOP("Kern", "Synchro Duo"),
    QT_TRANSLATE_NOOP("Kern", "Synchro Duo weiblich"),
    QT_TRANSLATE_NOOP("Kern", "Synchro Duo männlich"),
    QT_TRANSLATE_NOOP("Kern", "Synchro Trio weiblich"),
    QT_TRANSLATE_NOOP("Kern", "Synchro Trio männlich"),
    QT_TRANSLATE_NOOP("Kern", "Synchro Trio mix"),
    QT_TRANSLATE_NOOP("Kern", "Synchro Small Team"),
    QT_TRANSLATE_NOOP("Kern", "Synchro Big Team"),
    QT_TRANSLATE_NOOP("Kern", "Choreographic Small Team"),
    QT_TRANSLATE_NOOP("Kern", "Choreographic Big Team"),
    QT_TRANSLATE_NOOP("Kern", "Caribbean Einzeltanz"),
    QT_TRANSLATE_NOOP("Kern", "Caribbean Shine Duo männlich"),
    QT_TRANSLATE_NOOP("Kern", "Caribbean Shine Duo weiblich"),
    QT_TRANSLATE_NOOP("Kern", "Caribbean Shine Solo männlich"),
    QT_TRANSLATE_NOOP("Kern", "Caribbean Shine Solo weiblich"),
    QT_TRANSLATE_NOOP("Kern", "Caribbean Show Dance Solo männlich"),
    QT_TRANSLATE_NOOP("Kern", "Caribbean Show Dance Solo weiblich"),
    QT_TRANSLATE_NOOP("Kern", "Electric Boogie Solo männlich"),
    QT_TRANSLATE_NOOP("Kern", "Electric Boogie Solo weiblich"),
    QT_TRANSLATE_NOOP("Kern", "Folklore Solo weiblich"),
    QT_TRANSLATE_NOOP("Kern", "Stage Show Dance Solo männlich"),
    QT_TRANSLATE_NOOP("Kern", "Stage Show Dance Solo weiblich"),
    QT_TRANSLATE_NOOP("Kern", "Stage Solo männlich"),
    QT_TRANSLATE_NOOP("Kern", "Stage Solo weiblich"),
    QT_TRANSLATE_NOOP("Kern", "Street Solo männlich"),
    QT_TRANSLATE_NOOP("Kern", "Street Solo weiblich"),
    QT_TRANSLATE_NOOP("Kern", "Techno Solo männlich"),
    QT_TRANSLATE_NOOP("Kern", "Techno Solo weiblich"),
    QT_TRANSLATE_NOOP("Kern", "Qualifikationsturnier"),
    QT_TRANSLATE_NOOP("Kern", "Offenes Turnier"),
    QT_TRANSLATE_NOOP("Kern", "Einladungsturnier"),
    QT_TRANSLATE_NOOP("Kern", "Einladungsturnier mit internationaler Beteiligung"),
    QT_TRANSLATE_NOOP("Kern", "Qualifikationsturnier Senioren Gold/Diamond Cup"),
    QT_TRANSLATE_NOOP("Kern", "Abschlussturnier Senioren Gold/Diamond Cup"),
    QT_TRANSLATE_NOOP("Kern", "Internationales Turnier"),
    QT_TRANSLATE_NOOP("Kern", "Ranglistenturnier"),
    QT_TRANSLATE_NOOP("Kern", "Landesmeisterschaft"),
    QT_TRANSLATE_NOOP("Kern", "Gebietsmeisterschaft"),
    QT_TRANSLATE_NOOP("Kern", "Regionale Meisterschaft"),
    QT_TRANSLATE_NOOP("Kern", "Deutsche Meisterschaft"),
    QT_TRANSLATE_NOOP("Kern", "Deutschland-Cup"),
    QT_TRANSLATE_NOOP("Kern", "Kombination"),
    // Planregeln
    QT_TRANSLATE_NOOP("Kern", "Reihenfolge der Runden"),
    QT_TRANSLATE_NOOP("Kern", "Pause zwischen den Runden"),
    QT_TRANSLATE_NOOP("Kern", "WDSF Rules E.9.1; TSO F I 6.5.1.4 und 6.5.5"),
    QT_TRANSLATE_NOOP("Kern", "Umziehpause zwischen Standard und Latein"),
    QT_TRANSLATE_NOOP("Kern", "Zeitvorgabe, für Amateure ohne Minutenangabe in den Regeln"),
    QT_TRANSLATE_NOOP("Kern", "Finale und Siegerehrung der Kinder und Junioren rechtzeitig zu Ende"),
    QT_TRANSLATE_NOOP("Kern", "Kinder, Junioren und Jugend nicht geteilt"),
    QT_TRANSLATE_NOOP("Kern", "Beginn nicht vor der angekündigten Zeit"),
    QT_TRANSLATE_NOOP("Kern", "Eingetragene Uhrzeiten eingehalten"),
    QT_TRANSLATE_NOOP("Kern", "„Nicht vor“ im Zeitplan"),
    QT_TRANSLATE_NOOP("Kern", "Meisterschaften und Cups: nicht vor 9 Uhr, höchstens 4 Stunden zwischen zwei Runden"),
    QT_TRANSLATE_NOOP("Kern", "WDSF-Organisationshinweise"),
    QT_TRANSLATE_NOOP("Kern", "Paare und Wertungsrichter nicht gleichzeitig auf zwei Flächen"),
    // startbuchhinweisText
    QT_TRANSLATE_NOOP("Kern", "Keine Buchdaten vorhanden – Startbuch vorlegen lassen."),
    QT_TRANSLATE_NOOP("Kern", "Gemeldete Klasse weicht von der Klasse laut Buchdaten ab."),
    QT_TRANSLATE_NOOP("Kern", "Aufstiegsbedingungen laut Buchdaten bereits erfüllt."),
    // geschlagenHinweis
    QT_TRANSLATE_NOOP("Kern", "Geschl. = Zahl der geschlagenen Teilnehmenden (Angabe des Programms, nach dieser TSO-Fassung keine Pflicht); disqualifizierte Paare zählen nicht mit."),
    QT_TRANSLATE_NOOP("Kern", "Geschl. = Zahl der geschlagenen Teilnehmenden (TSO C 16.2.2); disqualifizierte Paare zählen nicht mit."),
    // Ausfälle
    QT_TRANSLATE_NOOP("Kern", "nicht angetreten"),
    QT_TRANSLATE_NOOP("Kern", "Aufgabe"),
    QT_TRANSLATE_NOOP("Kern", "Verletzung"),
    QT_TRANSLATE_NOOP("Kern", "Disqualifikation"),
    // layoutPlatzhalter
    QT_TRANSLATE_NOOP("Kern", "Startnummer"),
    QT_TRANSLATE_NOOP("Kern", "Kopfzeile aus dem Druckdialog"),
    QT_TRANSLATE_NOOP("Kern", "Fußzeile aus dem Druckdialog (z. B. Sponsor)"),
    QT_TRANSLATE_NOOP("Kern", "Paar, „Partner / Partnerin“"),
    QT_TRANSLATE_NOOP("Kern", "Partner bzw. Einzelstarter oder Team"),
    QT_TRANSLATE_NOOP("Kern", "Partnerin"),
    QT_TRANSLATE_NOOP("Kern", "Verein"),
    QT_TRANSLATE_NOOP("Kern", "Titel der Veranstaltung"),
    QT_TRANSLATE_NOOP("Kern", "Turnierbezeichnung (nur je Turnier)"),
    QT_TRANSLATE_NOOP("Kern", "Startgruppe, Klasse, Turnierart (nur je Turnier)"),
    QT_TRANSLATE_NOOP("Kern", "Datum (Drucksprache)"),
    QT_TRANSLATE_NOOP("Kern", "Ort der Turnierstätte"),
    QT_TRANSLATE_NOOP("Kern", "Platz, „1.“ (englisch „1“)"),
    QT_TRANSLATE_NOOP("Kern", "„1. Platz“ bzw. „Place 1“"),
    QT_TRANSLATE_NOOP("Kern", "Empfänger: Paar, bei 2 Urkunden je Paar die Person"),
    QT_TRANSLATE_NOOP("Kern", "Turnierbezeichnung (Drucksprache)"),
    QT_TRANSLATE_NOOP("Kern", "Startgruppe, Klasse, Turnierart (Drucksprache)"),
    QT_TRANSLATE_NOOP("Kern", "Datum des Turniers (Drucksprache)"),
    QT_TRANSLATE_NOOP("Kern", "„Ort, den Datum“"),
    QT_TRANSLATE_NOOP("Kern", "Name des Turnierleiters"),
    QT_TRANSLATE_NOOP("Kern", "„Turnierleiter: Name“ (Drucksprache)"),
};

bool englisch() { return aktiveSprache() == Oberflaechensprache::Englisch; }
QString q(const std::string &s) { return QString::fromStdString(s); }

} // namespace

QString kernText(const QString &deutsch) { return englisch() ? uebersetzeKernsatz(deutsch) : deutsch; }
QString kernText(const char *deutsch) { return kernText(QString::fromUtf8(deutsch)); }
QString kernText(const std::string &deutsch) { return kernText(q(deutsch)); }

QString anzeigeBezeichnung(const QString &deutsch)
{
    return englisch() ? q(englischeBezeichnung(deutsch.toStdString())) : deutsch;
}

QString anzeigeWettbewerbsart(const std::string &art)
{
    static const std::pair<const char *, const char *> namen[] = {{"FormationJMC", "Formation JMC"},
                                                                  {"SmallGroup", "Small Group"},
                                                                  {"SoloMaennlich", "Solo männlich"},
                                                                  {"SoloWeiblich", "Solo weiblich"},
                                                                  {"SoloStdLat", "Solo Standard/Latein"}};
    for (const auto &[schluessel, name] : namen)
        if (art == schluessel)
            return kernText(name);
    return kernText(art);
}

QString anzeigeWertung(const std::string &erfassung, const std::string &auswertung)
{
    if (erfassung == "kreuze")
        return kernText("Kreuze");
    if (erfassung == "ajsWerte")
        return kernText("Absolute Wertung (AJS)");
    if (erfassung == "plaetze")
        return auswertung == "majoritaet@1" ? kernText("Plätze (Majorität)") : kernText("Skating");
    return QString::fromStdString(erfassung);
}

QString anzeigeTanz(const std::string &tanz)
{
    const std::string e = englisch() ? englischerBegriff(tanz) : std::string();
    return q(e.empty() ? tanz : e);
}

QString anzeigeTanzkuerzel(const std::string &tanz)
{
    return q(englisch() ? englischesTanzkuerzel(tanz) : tanzkuerzel(tanz));
}

QString anzeigeTanzspalte(const std::string &tanz)
{
    const QString kurz = anzeigeTanzkuerzel(tanz);
    return kurz.isEmpty() ? anzeigeTanz(tanz) : kurz;
}

QString anzeigeRundenname(const QString &deutsch, bool vorEndrunde)
{
    return englisch() ? q(englischerRundenname(deutsch.toStdString(), vorEndrunde)) : deutsch;
}

namespace {
QString mitArtikel(const QString &englisch) { return !englisch.isEmpty() && englisch.back().isDigit() ? englisch : QStringLiteral("the ") + englisch; } // „Round 2“ ohne Artikel
}

QString anzeigeRundeMitArtikel(const std::string &name, bool dativ)
{
    if (!englisch())
        return q(rundeMitArtikel(name, dativ));
    return mitArtikel(anzeigeRundenname(q(name)));
}

QString anzeigeRunde(const Turnier &t, int runde, const Regelwerk &regeln)
{
    return q(englisch() ? rundenNameEnglisch(t, runde, regeln) : rundenName(t, runde));
}

QString anzeigeRunde(const Veranstaltung &v, const Turnier &t, int runde) { return anzeigeRunde(t, runde, regelnDesTurniers(v, t)); }

QString anzeigeRundeMitArtikel(const Veranstaltung &v, const Turnier &t, int runde)
{
    return englisch() ? mitArtikel(anzeigeRunde(v, t, runde)) : q(rundeMitArtikel(rundenName(t, runde)));
}

QString anzeigePlanrundeMitArtikel(const Veranstaltung &v, const Turnier &t, const std::string &kennung, bool dativ)
{
    return englisch() ? mitArtikel(q(programmrundenName(v, t, kennung, false, true))) : q(rundeMitArtikel(planrundenName(v, t, kennung), dativ));
}

QString anzeigePlanrunde(const Veranstaltung &v, int turnierId, const std::string &kennung, bool generalLook)
{
    const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.id == turnierId; });
    return t == v.turniere.end() ? anzeigePlanrunde(kennung, generalLook) : q(programmrundenName(v, *t, kennung, generalLook, englisch()));
}

QString anzeigePlanrunde(const std::string &kennung, bool generalLook)
{
    return q(englisch() ? programmrundenName(kennung, generalLook, true) : planrundenName(kennung, generalLook));
}

QString anzeigeBlocktitel(const std::string &titel) { return q(blockTitel(titel, englisch())); }

QString anzeigeZahl(const std::string &zahl)
{
    QString s = q(zahl);
    if (englisch())
        for (QChar &c : s)
            c = c == u',' ? u'.' : c == u'.' ? u',' : c;
    return s;
}

QString betragFuerEingabe(const std::string &betrag)
{
    QString s = anzeigeZahl(betrag).remove(QStringLiteral(" €"));
    return englisch() ? s.remove(u',') : s;
}

QString anzeigeKurzstand(const std::string &kurz)
{
    if (!englisch())
        return q(kurz);
    QString s = q(kurz);
    static const QRegularExpression zwischen(QStringLiteral(R"((\d+)\. ZwR)"));
    static const QRegularExpression anwesend(QStringLiteral(R"(^(\d+) von (\d+) anw\.$)"));
    s.replace(zwischen, QStringLiteral("IR \\1"));
    s.replace(anwesend, QStringLiteral("\\1 of \\2 present"));
    s.replace(QStringLiteral("VR"), QStringLiteral("R1"));
    s.replace(QStringLiteral("HR"), QStringLiteral("RD"));
    s.replace(QStringLiteral("VF"), QStringLiteral("QF"));
    s.replace(QStringLiteral("HF"), QStringLiteral("SF"));
    s.replace(QStringLiteral("ER"), QStringLiteral("F"));
    return kernText(s);
}

} // namespace tz
