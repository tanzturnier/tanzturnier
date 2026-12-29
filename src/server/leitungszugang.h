// Zugang der Turnierleitung (Turnierleiter, Beisitzer) zur Tablet-Seite.
//
// Gleiches Muster wie die Anmeldung der digitalen Wertung (digidienst.h):
// Der Turnierrechner zeigt einen Kopplungscode, das Tablet tauscht ihn einmal
// gegen eine zufällige Sitzungskennung (zufallsKennung), die es danach im
// Kopf „Authorization: Bearer …“ mitschickt. Fehlversuche je Adresse: nach 5
// falschen Codes 30 s Sperre. Code und Kennungen stehen nie in der
// Adresszeile und in keinem Protokoll.
//
// Sitzungen gehören zur laufenden Veranstaltung (Kennung, sonst Titel); ein
// Wechsel der Veranstaltung beendet alle und erzeugt einen neuen Code. Sie
// laufen am Morgen nach dem Koppeln ab (Ende des Turniertags, 05:00 Uhr
// Ortszeit) und sind in der App einzeln oder gesamt widerrufbar. Nur im
// Speicher: nach einem Neustart des Programms wird neu gekoppelt.
#pragma once

#include "kern/modell.h"

#include <QHash>
#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QString>

#include <functional>
#include <string>
#include <utility>

namespace tz {

class Leitungszugang : public QObject {
    Q_OBJECT
public:
    using Uhr = std::function<qint64()>; // ms seit Epoche

    struct Sitzung {
        QString nummer;   // kurze Anzeigenummer für die App (keine Kennung)
        QString geraet;   // Gerätebezeichnung des Browsers (frei, gekürzt)
        QString adresse;
        qint64 gekoppelt = 0;
        qint64 letzterKontakt = 0;
        qint64 ablauf = 0;
    };

    enum class Ergebnis { Ok, CodeFalsch, Gesperrt, Ungueltig };
    struct Kopplung {
        Ergebnis ergebnis = Ergebnis::Ungueltig;
        QString sitzung;   // nur bei Ok
        int sekunden = 0;  // Restsperre bei Gesperrt
    };

    explicit Leitungszugang(QObject *eltern = nullptr);

    void setzeUhr(Uhr uhr) { m_uhr = std::move(uhr); }
    // Kopplung gilt bis zum Morgen nach dem letzten Veranstaltungstag statt nur
    // bis zum nächsten Morgen (fest aufgestellte Geräte: Check-in-Terminals).
    void setzeBisVeranstaltungsende(bool an) { m_bisEnde = an; }

    // Neue Fassung der Veranstaltung; bei anderer Veranstaltung enden alle
    // Sitzungen und ein neuer Code entsteht.
    void setzeVeranstaltung(const Veranstaltung &v);

    // Kopplungscode zum Anzeigen in der App (8 Zeichen).
    QString code() const { return m_code; }
    void erneuereCode();
    // Nur für Tests und Testserver: fester Code.
    void setzeCode(const QString &code) { m_code = code.trimmed().toUpper(); }

    Kopplung koppeln(const QString &code, const QString &geraet, const QHostAddress &von);
    // Gültige Sitzung? Aktualisiert den letzten Kontakt.
    bool pruefe(const QString &sitzung);
    void abmelden(const QString &sitzung);
    // Anzeigenummer und Gerät einer Sitzung für das Protokoll, z. B. „Nr. 2, iPad“.
    QString bezeichnung(const QString &sitzung) const;

    // Für die App: Liste ohne Kennungen, Widerruf über die Anzeigenummer.
    QList<Sitzung> sitzungen() const;
    bool widerrufe(const QString &nummer);
    void widerrufeAlle();

signals:
    void geaendert();

private:
    qint64 jetzt() const;
    qint64 ablaufFuer(qint64 gekoppelt) const;
    void raeumeAuf();

    Uhr m_uhr;
    QString m_code;
    QString m_veranstaltung; // Kennung oder Titel
    bool m_hatVeranstaltung = false;
    bool m_bisEnde = false;
    std::string m_letzterTag; // Veranstaltung::datumBis
    QHash<QString, Sitzung> m_sitzungen; // Kennung → Sitzung
    QHash<QString, std::pair<int, qint64>> m_fehlversuche; // Adresse → Anzahl, Sperre bis
    int m_naechsteNummer = 1;
};

} // namespace tz
