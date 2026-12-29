// Bedienung der vorläufigen Sperre (kern/paarsperre.h) und Sicherung vor dem Herausnehmen eines Starters.
#pragma once

#include "app/seiten.h"

#include <functional>

namespace tz {

// Rückfrage und Meldung; leer = Dialog (die Tests setzen eigene).
struct Sperrfragen {
    std::function<bool(const QString &titel, const QString &text)> frage;
    std::function<void(const QString &titel, const QString &text)> meldung;
};

// Sperrt den Starter bzw. hebt die Sperre auf, mit Rückfrage. Gleicht alle Turniere ab, die kein anderer Rechner
// bearbeitet, und veröffentlicht sofort. true = geändert.
bool schalteSperre(QWidget *eltern, Kontext &k, int starterId, const Sperrfragen &f = {});

// Vor dem Löschen erfasster Wertungen: Sicherung anlegen. Gelingt sie nicht, wird gefragt. false = abgebrochen.
bool sichereVorHerausnehmen(QWidget *eltern, const Kontext &k);
// Satz für die Rückfrage davor: ob gesichert wird, und der Hinweis auf die Sperre.
QString herausnehmenText(const Kontext &k);
// Steht der Starter schon in einer Runde?
bool stehtInRunde(const Turnier &t, int starterId);

} // namespace tz
