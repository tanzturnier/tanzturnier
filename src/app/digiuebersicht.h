// Übersicht aller Digis, die sich bei diesem Rechner gemeldet haben: Name,
// Zustand, feste Bindung an diesen Rechner und feste Zuordnung zu einem
// Wertungsrichter (docs/digitale-wertung.md, „Digi-App: Suche und Verbindung“).
#pragma once

class QWidget;

namespace tz {
class Webserver;

// Nicht modal; ist die Übersicht unter `eltern` schon offen, kommt sie nach vorn.
void zeigeDigiUebersicht(Webserver &server, QWidget *eltern);
}
