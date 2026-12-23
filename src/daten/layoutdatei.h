// Layouts (kern/layout.h) als JSON: in der Veranstaltungsdatei (Schlüssel
// "layouts", "layoutBilder", "layoutWahl"; additiv ohne neue Formatversion,
// fehlt → keine Layouts) und als Vorlagendatei (.json im Benutzerordner,
// ein Layout samt seiner Bilder).
#pragma once

#include "kern/modell.h"

#include <QJsonObject>
#include <QString>

namespace tz {

QJsonObject layoutNachJson(const Layout &l);
Layout layoutAusJson(const QJsonObject &o);

// Schreibt die Layouts der Veranstaltung in das Dateiobjekt (nichts, wenn es
// keine gibt und keins gewählt ist) bzw. liest sie (fehlende Schlüssel:
// leer). Gespeichert werden nur Bilder, auf die ein Layout verweist.
void layoutsInsJson(const Veranstaltung &v, QJsonObject &o);
void layoutsAusJson(const QJsonObject &o, Veranstaltung &v);

// Vorlagendatei: {"art": "tanzturnier-layout", "format": 1, "layout": …, "bilder": […]}.
QJsonObject layoutVorlageNachJson(const Layout &l, const std::vector<LayoutBild> &bilder);
bool layoutVorlageAusJson(const QJsonObject &o, Layout &l, std::vector<LayoutBild> &bilder, QString *fehler = nullptr);
bool speichereLayoutVorlage(const Layout &l, const std::vector<LayoutBild> &bilder, const QString &pfad,
                            QString *fehler = nullptr);
bool ladeLayoutVorlage(const QString &pfad, Layout &l, std::vector<LayoutBild> &bilder, QString *fehler = nullptr);

// Übernimmt ein Layout aus einer Vorlage in die Veranstaltung: neue Kennung,
// Bilder nur, wenn noch nicht vorhanden. Liefert die neue Kennung.
std::string uebernimmLayout(Veranstaltung &v, Layout l, const std::vector<LayoutBild> &bilder);
// Neue, eindeutige Kennung (UUID ohne Klammern).
std::string neueLayoutKennung();

} // namespace tz
