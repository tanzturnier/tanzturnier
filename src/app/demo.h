// Selbsttest der Oberfläche und Beispielausgaben; die Beispielveranstaltungen stehen in demodaten.h.
#pragma once

#include "demodaten.h"

#include <QString>
#include <QStringList>

namespace tz {

class Hauptfenster;

// Spielt den Ablauf im Fenster durch (Demo laden, Ergebnis gegen
// werteEndrunde, Tastatureingabe, Doppelplatz, Kreuzrunde mit Auswertung und
// „Nächste Runde anlegen“, Auslosung, zentrale Listen mit Meldungen,
// Startnummern und Wertungsrichter-Zuteilung, Speichern/Laden, PDFs)
// und schreibt auf Wunsch Bildschirmfotos. Rückgabe 0 = alles bestanden.
int selbsttest(Hauptfenster &fenster, bool serverOk, const QString &bildPfad);

// Schreibt jedes verfügbare Druckstück der Druck-Demo als <kennung>.pdf in
// `ordner` (Wertungsrichterzettel und Wertungen je für Kreuz- und Endrunde).
// `bericht`: je Datei bzw. nicht verfügbarer Liste eine Zeile. Rückgabe:
// Anzahl der Fehler (nicht geschriebene, aber verfügbare Listen).
int schreibeDruckBeispiele(const QString &ordner, QStringList *bericht = nullptr);

// Bilder der Seitenleiste und der Übersicht (--demo --uebersichtfotos ORDNER) mit
// einer erzeugten Veranstaltung über zwei Tage und drei Flächen. 0 = geschrieben.
int schreibeUebersichtFotos(Hauptfenster &fenster, const QString &ordner);

} // namespace tz
