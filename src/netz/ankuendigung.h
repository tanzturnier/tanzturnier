// Transport der Ankündigungen. Der Rest des Moduls kennt nur die
// Schnittstelle AnkuendigungsKanal; UdpKanal ist der echte Weg im Hallennetz
// (Multicast UND Broadcast), Speichernetz/Speicherkanal ersetzt ihn in Tests.
#pragma once

#include "netz/protokoll.h"
#include "netz/rundruf.h"

#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QPointer>

namespace tz::netz {

// Adresse dieses Rechners? Was von hier kommt (zweiter Programmlauf), ist kein kopiertes Abbild (R2-NP-03).
bool vomEigenenRechner(const QString &adresse);

class AnkuendigungsKanal : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    virtual void senden(const Ankuendigung &a) = 0;
signals:
    void empfangen(const tz::netz::Ankuendigung &a, const QString &adresse);
};

// UDP: sendet an die Multicast-Gruppe und an alle Broadcast-Adressen der
// Netzschnittstellen (plus 255.255.255.255). Empfängt beides auf `port`.
// Doppelte Zustellung ist harmlos (Ankündigungen sind idempotent).
class UdpKanal final : public AnkuendigungsKanal {
    Q_OBJECT
public:
    explicit UdpKanal(QObject *eltern = nullptr);
    // false, wenn der Port nicht gebunden werden kann. Scheitert nur der
    // Multicast-Beitritt, läuft Broadcast weiter (multicastAktiv() == false).
    bool starte(quint16 port = kAnkuendigungsPort,
                const QHostAddress &gruppe = QHostAddress(QString::fromLatin1(kMulticastGruppe)))
    {
        return m_rundruf.starte(port, gruppe);
    }
    void stoppe() { m_rundruf.stoppe(); }
    bool multicastAktiv() const { return m_rundruf.multicastAktiv(); }
    void senden(const Ankuendigung &a) override { m_rundruf.senden(a.kodieren()); }

private:
    Rundruf m_rundruf;
};

// In-Speicher-Netz für Tests: jede Ankündigung geht an alle anderen Kanäle.
class Speicherkanal;
class Speichernetz final : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    Speicherkanal *neuerKanal(QObject *eltern = nullptr);

private:
    friend class Speicherkanal;
    void verteilen(const Speicherkanal *von, const Ankuendigung &a);
    QList<QPointer<Speicherkanal>> m_kanaele;
};

class Speicherkanal final : public AnkuendigungsKanal {
    Q_OBJECT
public:
    void senden(const Ankuendigung &a) override;
    // Simuliert Netzverlust dieses Rechners (weder senden noch empfangen).
    void setzeAbgeschnitten(bool ab) { m_abgeschnitten = ab; }
    bool abgeschnitten() const { return m_abgeschnitten; }

private:
    friend class Speichernetz;
    Speicherkanal(Speichernetz *netz, QObject *eltern) : AnkuendigungsKanal(eltern), m_netz(netz) {}
    QPointer<Speichernetz> m_netz;
    bool m_abgeschnitten = false;
};

} // namespace tz::netz
