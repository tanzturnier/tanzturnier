// Eine Vorlage ansehen und beurteilen, ohne Fenster: Vorschaubild mit Beispieldaten und
// was daran auffällt (zu kleine, gekürzte, verdeckte oder schlecht lesbare Schrift …).
// Für Vorschläge des KI-Assistenten (ADR-37), am Bildschirm wie über das Werkzeug.
#pragma once

#include "videoausgabe.h"

#include <QImage>

#include <memory>

namespace tz {

struct Vorschauwunsch {
    Videobild einblendung{};
    bool langeNamen = false;
    bool logo = true;           // ohne Logo in der Vorlage: ein graues Platzhalterbild
    bool flagge = true;
    int zeilen = 0;             // 0 = wie im Beispiel
    double ms = -1;             // Zeitpunkt des Auftritts, < 0 = fertig
    int breite = 960;
    bool bilderZeigen = true;   // false: Bilder und Logo der Vorlage als graue Felder gleicher Form
};

// Beispielszene samt Vorlage. `v` darf leer sein (Auslieferungszustand).
Videoszene probeszene(const std::shared_ptr<const Videovorlage> &v, const Vorschauwunsch &w);
// Vor grauem Grund statt der Key-Farbe.
QImage vorlagenvorschau(const std::shared_ptr<const Videovorlage> &v, const Vorschauwunsch &w);

struct Probebefund {
    bool schwer = false; // so nicht senden; sonst ein Hinweis
    QString text;
};
// Prüft eine Einblendung mit üblichen und mit langen Namen, mit und ohne Flagge und Logo.
QList<Probebefund> pruefeDarstellung(const std::shared_ptr<const Videovorlage> &v, Videobild b);

} // namespace tz
