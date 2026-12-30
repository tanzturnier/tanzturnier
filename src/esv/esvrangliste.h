// Sternchenpaare aus der DTV-Rangliste der ESV (TSO 2027 F I 4.2.4 und 4.4.4): stellt eine Rangliste den Meldungen
// gegenüber und schlägt die Sterne vor. Ohne Netz und ohne Oberfläche; eintragen nur über uebernimmEsvSterne.
#pragma once

#include "esv/esvtypen.h"
#include "kern/regelwerk.h"
#include "kern/stammdaten.h"

#include <QHash>
#include <QList>

namespace tz {

// Kennung der Rangliste zum Turnier: wie von der ESV geliefert, sonst aus Startgruppe und Turnierart („Hgr-Std“).
// Leer mit Grund, wenn es zu diesem Turnier keine Sterne nach der Rangliste gibt.
QString esvRanglisteZumTurnier(const Turnier &t, const Regelwerk &regeln, QString *grund = nullptr);

struct EsvSternzeile {
    int rang = 0, rangDm = 0;
    double punkte = 0;
    QString name, club;
    int starterId = 0;   // 0 = nicht gemeldet
    int startnummer = 0;
    bool startet = false;
    int sterne = 0;      // eingetragen: 0, 1 oder 2
    int vorschlag = 0;
};

struct EsvSternvorschlag {
    int paare = 0;                      // startende Paare
    int inRangliste = 0;                // davon in der Rangliste
    int einStern = 0, zweiSterne = 0;   // Zahlen der Tabelle 4.2.4.5
    bool geteilt = false;               // geteilter Platz an einer Grenze: 4.2.4.3
    QList<EsvSternzeile> zeilen;        // nach Rang
};

EsvSternvorschlag esvSternvorschlag(const Veranstaltung &v, const Turnier &t, const EsvRangliste &liste, const Regelwerk &regeln);

// Trägt die Sterne ein (Starter-ID → 0, 1, 2); Paare, die nicht genannt sind, verlieren ihre. Mit Vermerk im
// Turnierbericht. Rückgabe: Zahl der Änderungen; 0 auch, wenn schon Runden da sind.
int uebernimmEsvSterne(Turnier &t, const QHash<int, int> &sterne, const EsvRangliste &liste, const std::string &jetzt);

} // namespace tz
