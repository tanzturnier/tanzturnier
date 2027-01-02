// „Verbindung prüfen“ (docs/diagnose.md): macht aus Messwerten Sätze, mit denen
// jemand ohne Netzwerkkenntnisse etwas anfangen kann. Reine Auswertung; die Werte
// sammelt die Oberfläche.
#pragma once

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>

namespace tz {

// Ab hier gilt der Akku eines Digis als fast leer; wer lädt oder nichts meldet, nicht.
inline constexpr int kAkkuLeer = 15;
inline bool akkuFastLeer(int akku, bool laedt) { return akku >= 0 && akku <= kAkkuLeer && !laedt; }

struct Digilage {
    QString name;         // „Tablet 3“, „C (Browser)“
    bool verbunden = false;
    qint64 sekunden = -1; // seit dem letzten Kontakt, -1 = nie
    int signal = -1;      // WLAN in Prozent
    int akku = -1;
    bool laedt = false;
    QString wlan;
};

struct Verbindungslage {
    QStringList adressen;            // eigene IPv4 im Hallennetz
    bool nurFunk = false;            // einzige Verbindung ist WLAN
    quint16 port = 0;                // Webserver, 0 = läuft nicht
    bool selbstErreichbar = false;   // über die eigene Netzadresse, nicht 127.0.0.1
    bool appZugang = false;          // verschlüsselter Zugang für die Digi-App
    bool kennungBeschaedigt = false; // deshalb kein Zugang für die App, siehe netz/identitaet.h
    QString kennungOrdner;
    bool browserweg = true;
    bool wertungLaeuft = false;      // es gibt freigegebene Runden
    QList<Digilage> digis;
    bool windows = false;
    // Mehrplatz
    bool arbeitsplatz = false, hauptrechnerVerbunden = false;
    QString hauptrechner;
    int arbeitsplaetze = 0;
    QString konflikt;
};

struct Befund {
    enum class Art { Gut, Hinweis, Fehler };
    Art art = Art::Gut;
    QString text;
    QString rat; // was jetzt zu tun ist, leer bei Gut
};

class Verbindungsbefund {
    Q_DECLARE_TR_FUNCTIONS(tz::Verbindungsbefund)
public:
    static QList<Befund> werteAus(const Verbindungslage &l);
    // Ersetzt Adressen, Geräte-, Rechner- und WLAN-Namen durch „Digi 1“, „WLAN 1“ …
    static Verbindungslage ohneNamen(const Verbindungslage &l);
    static QString alsText(const QList<Befund> &b); // für den Bericht

private:
    // Anzeigetexte je Befund, in der Reihenfolge der Digis.
    struct Digigruppen {
        QStringList da, weg, schwach, leer, netze;
    };
    static Digigruppen gruppiere(const QList<Digilage> &digis);
    // Die Teile von werteAus, in dieser Reihenfolge.
    static void eigenesNetz(QList<Befund> &aus, const Verbindungslage &l);
    static void mehrplatz(QList<Befund> &aus, const Verbindungslage &l);
    static void zugang(QList<Befund> &aus, const Verbindungslage &l);
    static void keineDigis(QList<Befund> &aus, const Verbindungslage &l);
    static void erreichbarkeit(QList<Befund> &aus, const Digigruppen &x);
    static void geraete(QList<Befund> &aus, const Digigruppen &x);
};

} // namespace tz
