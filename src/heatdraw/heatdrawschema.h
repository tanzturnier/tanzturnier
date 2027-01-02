// Prüft Dokumente gegen die Schemata der HeatDraw-Schnittstelle, für Attrappe und Tests. Strenger als die
// Schnittstelle: Ein Feld, das dort nicht steht, ist ein Fehler, damit nichts ungewollt hinausgeht.
#pragma once

#include <QJsonObject>
#include <QString>

namespace tz {

class HeatdrawSchema {
public:
    HeatdrawSchema(); // eigener Auszug (heatdrawschema.cpp)
    // `schemata`: der Abschnitt components/schemas einer OpenAPI-Datei als JSON.
    explicit HeatdrawSchema(const QJsonObject &schemata) : m_schemata(schemata) {}

    // `name`: Event, Competition, Round, Result, Schedule. Leer = in Ordnung, sonst Stelle und Grund.
    QString pruefe(const QJsonValue &dokument, const QString &name) const;

private:
    QString pruefe(const QJsonValue &w, const QJsonObject &s, const QString &wo) const;
    QString pruefeText(const QString &t, const QJsonObject &s, const QString &wo) const;
    QString pruefeListe(const QJsonArray &a, const QJsonObject &s, const QString &wo) const;
    QString pruefeObjekt(const QJsonObject &o, const QJsonObject &s, const QString &wo) const;

    QJsonObject m_schemata;
};

} // namespace tz
