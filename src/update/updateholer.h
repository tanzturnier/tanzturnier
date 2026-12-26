// Besorgt ein Paket auf dem sparsamsten Weg (ADR-33): aus der eigenen Ablage, von
// einem Nachbarn im lokalen Netz, und erst zuletzt aus dem Internet. Lädt gerade ein
// anderer dasselbe Paket aus dem Internet, wartet der Holer und holt es dann dort.
#pragma once

#include "update/spiegel.h"

#include <QSet>

namespace tz {

class Updateholer final : public QObject {
    Q_OBJECT
public:
    explicit Updateholer(Updatespiegel *spiegel, QObject *eltern = nullptr);
    ~Updateholer() override { brichAb(); }

    void hole(const Updateangebot &a, bool internetErlaubt = true); // -> geladen oder fehlgeschlagen
    // Verzeichnis bei den Nachbarn erfragen, wenn der Server nicht erreichbar ist. false: Niemand hat Neueres.
    bool frageNachbarn(const QString &system = updateSystem()); // -> geprueft
    // Genau diese Version suchen, auch eine ältere (ADR-34): eigene Ablage, Nachbarn, Server.
    void frageVersion(const QString &version, const QString &system = updateSystem()); // -> geprueft
    void brichAb(); // ohne Signal
    bool beschaeftigt() const { return m_taetig; }
    void behalteDatei() { m_dienst.behalteDatei(); }

signals:
    void geprueft(const tz::Updateauskunft &auskunft);
    void fortschritt(qint64 bytes, qint64 gesamt, bool ausNetz); // ausNetz: aus dem lokalen Netz
    void wartet(int prozent); // auf den Download eines anderen Rechners; -1: Stand unbekannt
    void geladen(const QString &pfad); // geprüft und, wenn möglich, schon in der Ablage
    void fehlgeschlagen(const QString &fehler);

private:
    enum class Weg { Keiner, Netz, Internet };
    void suche();
    void frageNaechsten();
    void gescheitert(const QString &fehler);

    Updatespiegel *m_spiegel;
    Updatedienst m_dienst;
    Updateangebot m_angebot;
    QTimer m_warte;
    QSet<QString> m_versucht;
    QList<QUrl> m_verzeichnisse;
    QString m_system, m_version; // m_version: gesucht wird genau diese
    Weg m_weg = Weg::Keiner;
    bool m_taetig = false, m_internet = true, m_angemeldet = false, m_serverGefragt = false;
};

// Legt im Hintergrund Pakete für alle Systeme auf Vorrat, damit dieser Rechner sie
// weitergeben kann. Nacheinander, ohne Meldung; was scheitert, kommt beim nächsten Start.
class Updatevorrat final : public QObject {
    Q_OBJECT
public:
    explicit Updatevorrat(Updatespiegel *spiegel, QObject *eltern = nullptr);

    struct Eintrag { // je System, für die Anzeige
        enum class Zustand {
            Geplant,
            Wartet, // auf den Download eines anderen Rechners
            Laedt,
            Da,
            KeinPaket, // auf dem Server gibt es keins
            Fehlt      // siehe grund
        };
        Zustand zustand = Zustand::Geplant;
        QString version;
        int prozent = -1; // Wartet und Laedt; -1: unbekannt
        bool ausNetz = false;
        QString grund;
    };
    // Leer vor dem ersten Lauf und nach brichAb.
    const QMap<QString, Eintrag> &stand() const { return m_stand; }
    bool hatGeladen() const { return m_hatGeladen; } // in diesem Lauf etwas geholt

    void starte();
    void brichAb();
    bool laeuft() const { return m_laeuft; }
    void setzeSchluessel(const QByteArray &s) { m_dienst.setzeSchluessel(s); } // nur für Tests

signals:
    void fertig();
    void geaendert(); // stand()

private:
    void pruefeNaechstes();
    void naechstes();
    void setze(const QString &system, const Eintrag &e);

    Updatespiegel *m_spiegel;
    Updatedienst m_dienst;
    Updateholer m_holer;
    QStringList m_offen;             // noch beim Server zu erfragen
    QList<Updateangebot> m_zuLaden;
    QMap<QString, Eintrag> m_stand;
    Updateangebot m_aktuell;
    QString m_fragt;
    bool m_laeuft = false, m_getaktet = false, m_hatGeladen = false;
};

} // namespace tz
