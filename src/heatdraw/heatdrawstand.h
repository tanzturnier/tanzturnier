// Welche Fassung jedes Dokuments zuletzt vergeben wurde. Die Version steigt nur mit geändertem Inhalt. Der Stand liegt
// je Rechner neben den Einstellungen; geht er verloren, nennt der Server seine Version und der Sender setzt darauf auf.
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QMap>
#include <QString>

namespace tz {

class HeatdrawStand {
public:
    explicit HeatdrawStand(const QString &eventId = {}) : m_eventId(eventId) {}
    // Beschädigt oder für eine andere Kennung: leer.
    static HeatdrawStand lies(const QByteArray &json, const QString &eventId);
    QByteArray alsJson() const;

    QString eventId() const { return m_eventId; }
    // Version für diesen Inhalt: die bisherige, sonst die nächste.
    qint64 fuehreFort(const QString &pfad, const QByteArray &pruefsumme);
    // Der Server kennt schon `aktuelle`: darüber hinaus.
    void hebeUeber(const QString &pfad, qint64 aktuelle);
    // Vielleicht beim Server veröffentlicht; nach dem Zurückziehen nicht mehr.
    QStringList veroeffentlicht() const;
    void zurueckgezogen(const QString &pfad);

    QDateTime zuletzt() const { return m_zuletzt; } // letzte Quittung
    void setzeZuletzt(const QDateTime &t) { m_zuletzt = t; }

private:
    struct Eintrag {
        qint64 version = 0;
        QByteArray pruefsumme; // leer: zurückgezogen
    };
    QString m_eventId;
    QMap<QString, Eintrag> m_eintraege;
    QDateTime m_zuletzt;
};

} // namespace tz
