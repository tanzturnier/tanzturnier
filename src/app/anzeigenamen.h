// Namen aus dem Kern in der Sprache der Oberfläche (docs/mehrsprachigkeit.md).
//
// Der Kern liefert und speichert Runden, Tänze, Startgruppen und Zustände auf
// Deutsch. Diese Funktionen übersetzen nur für die Anzeige; ihr Ergebnis gehört
// nie in die Veranstaltung. Auf Deutsch bleibt jeder Text unverändert.
#pragma once

#include "kern/modell.h"

#include <QString>

#include <string>

namespace tz {

// Text aus dem Kern: Zustand, Ablaufschritt, Planregel, Listenname oder eine
// ganze Meldung (Hinweis, Fehler, Sperrgrund; texte/kernsaetze.h). Unbekannte Texte
// kommen unverändert zurück.
QString kernText(const QString &deutsch);
QString kernText(const char *deutsch);
QString kernText(const std::string &deutsch);

// „Hauptgruppe C Standard“ → „Adult C Standard“; freie Titel nur in diesen Wörtern.
QString anzeigeBezeichnung(const QString &deutsch);
// Name einer Wettbewerbsart: „FormationJMC“ (Schlüssel der ESV) → „Formation JMC“.
QString anzeigeWettbewerbsart(const std::string &art);
// Name einer Wertung aus Erfassung und Auswertungsbaustein: „Kreuze“, „Skating“,
// „Plätze (Majorität)“, „Absolute Wertung (AJS)“.
QString anzeigeWertung(const std::string &erfassung, const std::string &auswertung);
QString anzeigeTanz(const std::string &tanz);
QString anzeigeTanzkuerzel(const std::string &tanz);
// Für schmale Spaltenköpfe: das Kürzel, bei eigenen Tänzen ohne Kürzel der volle Name.
QString anzeigeTanzspalte(const std::string &tanz);
// Rundenname in Worten: „1. Zwischenrunde“ → „Intermediate round 1“.
QString anzeigeRundenname(const QString &deutsch, bool vorEndrunde = false);
// Rundenname im Satz: „die Endrunde“, „das Große Finale“ → „the Final“; `dativ`: „der Endrunde“.
QString anzeigeRundeMitArtikel(const std::string &name, bool dativ = false);
// Wie rundenName bzw. planrundenName des Kerns.
// Im Turnier; englisch heißt die letzte Zwischenrunde vor der Endrunde „Semi-final“, wie in Druck und Webseite.
QString anzeigeRunde(const Turnier &t, int runde, const Regelwerk &regeln);
QString anzeigeRunde(const Veranstaltung &v, const Turnier &t, int runde);
QString anzeigeRundeMitArtikel(const Veranstaltung &v, const Turnier &t, int runde);
QString anzeigePlanrunde(const std::string &kennung, bool generalLook = false);
// Im Turnier: bei der WDSF „Halbfinale“ bzw. „Viertelfinale“ wie anzeigeRunde.
QString anzeigePlanrunde(const Veranstaltung &v, int turnierId, const std::string &kennung, bool generalLook = false);
QString anzeigePlanrundeMitArtikel(const Veranstaltung &v, const Turnier &t, const std::string &kennung, bool dativ = false);
// Freier Block im Zeitplan: „Pause“ → „Break“, eigene Titel unverändert.
QString anzeigeBlocktitel(const std::string &titel);
// Betrag oder Punktzahl des Kerns: „2.610,00 €“ → „2,610.00 €“, „8,75“ → „8.75“.
QString anzeigeZahl(const std::string &zahl);
// Dasselbe für Eingabefelder: ohne Tausendertrennung und ohne „ €“.
QString betragFuerEingabe(const std::string &betrag);
// Kurzstand (Turnierstand::kurz): „1. ZwR: 12“ → „IR 1: 12“, „20 von 21 anw.“.
QString anzeigeKurzstand(const std::string &kurz);

} // namespace tz
