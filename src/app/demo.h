// Beispielveranstaltung (erfundene Namen) und Selbsttest der Oberfläche.
#pragma once

#include "kern/modell.h"

#include <QString>
#include <QStringList>

namespace tz {

class Hauptfenster;

// Zwei Turniere aus zentralen Listen (12 Paare, 7 Wertungsrichter, 3
// Offizielle, 1 Fläche). Turnier 1: 9 Paare, 5 Wertungsrichter, Vorrunde (6
// kommen weiter) und vollständig gewertete Endrunde (5 Tänze) mit einem
// Gleichstand, den Regel 10 auflöst. Turnier 2: Nr. 11 und 12 aus Turnier 1
// plus 3 weitere Paare, 3 Wertungsrichter, noch keine Runde.
Veranstaltung demoVeranstaltung();

// Spielt den Ablauf im Fenster durch (Demo laden, Ergebnis gegen
// werteEndrunde, Tastatureingabe, Doppelplatz, Kreuzrunde mit Auswertung und
// „Nächste Runde anlegen“, Auslosung, zentrale Listen mit Meldungen,
// Startnummern und Wertungsrichter-Zuteilung, Speichern/Laden, PDFs)
// und schreibt auf Wunsch Bildschirmfotos. Rückgabe 0 = alles bestanden.
int selbsttest(Hauptfenster &fenster, bool serverOk, const QString &bildPfad);

// Demo für die Druck- und Videobeispiele (--video-beispiele, schreibeVideoBeispiele
// in videoausgabe.h): demoVeranstaltung mit gespeicherter Auslosung
// der Vorrunde (2 Gruppen) und einem Wertungsrichter-Panel.
Veranstaltung druckDemo();
// Schreibt jedes verfügbare Druckstück der Druck-Demo als <kennung>.pdf in
// `ordner` (Wertungsrichterzettel und Wertungen je für Kreuz- und Endrunde).
// `bericht`: je Datei bzw. nicht verfügbarer Liste eine Zeile. Rückgabe:
// Anzahl der Fehler (nicht geschriebene, aber verfügbare Listen).
int schreibeDruckBeispiele(const QString &ordner, QStringList *bericht = nullptr);

// Bilder der Seitenleiste und der Übersicht (--demo --uebersichtfotos ORDNER) mit
// einer erzeugten Veranstaltung über zwei Tage und drei Flächen. 0 = geschrieben.
int schreibeUebersichtFotos(Hauptfenster &fenster, const QString &ordner);

} // namespace tz
