// Sperrverwaltung „exklusiver Zugriff" (läuft auf dem Hauptrechner, Stand
// wird an alle Kopien verteilt).
// - Schlüssel ist ein Sperrbereich (2026-12-21, Nutzervorgabe „netzwerkweites
//   Locking“): „turnier:<id>“ (Durchführung im Turnierfenster, Turnierdaten
//   und Startliste), „veranstaltung“ (Kopffelder der Veranstaltung),
//   „flaechen“, „turniere“ (Turnierliste). Eine Sperre deckt genau eine
//   Schreibeinheit. Check-in, Starter, Wertungsrichter sind nicht gesperrt.
// - JSON abwärtsverträglich: geschrieben wird „bereich“ und bei Turnieren
//   zusätzlich „turnier“ (int); gelesen wird „bereich“ oder ersatzweise
//   „turnier“ (Stand älterer Programme).
// - Gehalten durch den Herzschlag des Inhabers. Bleibt er aus, wird die
//   Sperre „hängend". Die Sperre eines Turniers verfällt nie von selbst: Der
//   Rechner wertet ohne Verbindung weiter und gleicht danach ab (V9, V10).
//   Sperren des Kopfs verfallen, wenn eine Frist gesetzt ist
//   (Zeiten::sperreVerfaelltAbMs; Vorgabe 0 = nie, im Netzbetrieb der
//   Oberfläche 30 s, HauptrechnerDienst::sperrenVerfallenLassen).
// - Lösen von Hand durch die Turnierleitung (hängend; am Hauptrechner der
//   Oberfläche auch aktiv: „Bearbeitung freigeben …“).
#pragma once

#include "netz/protokoll.h"
#include "netz/uhr.h"

#include <QJsonArray>
#include <QList>
#include <QMap>
#include <QString>

namespace tz::netz {

// "turnier:12" (Sperrbereich eines Turniers).
QString turnierSperrbereich(int turnier);
// Sperrbereich, dem ein Auftragsbereich unterliegt: "turnier:<id>" -> gleich,
// "kopf:<x>" -> "<x>"; sonst leer (keine Sperre, z. B. "veranstaltung" =
// vollständiger Stand, "stand:kopf", "startgeld:<id>").
QString sperrbereichFuerAuftrag(const QString &auftragsbereich);
// Kopf-Teilaufträge ("kopf:<x>") verlangen, dass der Urheber die Sperre HÄLT;
// Turnier-Aufträge nur, dass kein anderer sie hält (Stufe 2b).
bool sperreVerlangt(const QString &auftragsbereich);

struct Sperre {
    QString bereich;
    int turnier = 0;      // abgeleitet: ID bei "turnier:<id>", sonst 0
    QString inhaber;      // Rechnerkennung
    QString inhaberName;
    qint64 seitMs = 0;
    qint64 letzterHerzschlagMs = 0;
    bool haengend = false; // nur in liste() gefüllt
};

class Sperrverwaltung {
public:
    Sperrverwaltung(const Uhr &uhr, Zeiten zeiten = {}) : m_uhr(uhr), m_zeiten(zeiten) {}

    struct Ergebnis {
        bool erteilt = false;
        QString inhaber;
        QString inhaberName;
    };
    // Erteilt, wenn frei oder schon bei diesem Rechner (Wiederaufnahme nach
    // Verbindungsabbruch). Eine hängende Sperre eines ANDEREN bleibt belegt.
    Ergebnis anfordern(const QString &bereich, const QString &rechner, const QString &name);
    Ergebnis anfordern(int turnier, const QString &rechner, const QString &name)
    {
        return anfordern(turnierSperrbereich(turnier), rechner, name);
    }
    // Nur der Inhaber kann freigeben (Turnierfenster geschlossen, Seite verlassen).
    bool freigeben(const QString &bereich, const QString &rechner);
    bool freigeben(int turnier, const QString &rechner) { return freigeben(turnierSperrbereich(turnier), rechner); }
    // Herzschlag eines Rechners hält alle seine Sperren.
    void herzschlag(const QString &rechner);

    enum class Loesung { Geloest, NichtGesperrt, NichtHaengend };
    // Von Hand durch die Turnierleitung; ohne `auchAktiv` nur bei hängender
    // Sperre. Stufe 2b: mit `auchAktiv` auch eine aktive (nach Rückfrage).
    Loesung vonHandLoesen(const QString &bereich, bool auchAktiv = false);
    Loesung vonHandLoesen(int turnier, bool auchAktiv = false)
    {
        return vonHandLoesen(turnierSperrbereich(turnier), auchAktiv);
    }
    // Stufe 2b: Sperren, deren Inhaber seit `fristMs` keinen Herzschlag
    // gesendet hat, entfernen (außer denen von `ausser`, dem Hauptrechner
    // selbst, und außer denen eines Turniers). Liefert die entfernten Sperren.
    QList<Sperre> verfallenLassen(qint64 fristMs, const QString &ausser);

    bool gesperrt(const QString &bereich) const { return m_sperren.contains(bereich); }
    bool gesperrt(int turnier) const { return gesperrt(turnierSperrbereich(turnier)); }
    QString inhaber(const QString &bereich) const { return m_sperren.value(bereich).inhaber; }
    QString inhaber(int turnier) const { return inhaber(turnierSperrbereich(turnier)); }
    QString inhaberName(const QString &bereich) const { return m_sperren.value(bereich).inhaberName; }
    bool haengend(const QString &bereich) const;
    bool haengend(int turnier) const { return haengend(turnierSperrbereich(turnier)); }
    QList<Sperre> liste() const;

    QJsonArray alsJson() const;
    // Übernahme durch einen neuen Hauptrechner: Herzschläge gelten ab jetzt,
    // damit Inhaber Zeit haben, sich beim neuen Hauptrechner zu melden.
    void uebernehmen(const QJsonArray &a);
    static QList<Sperre> ausJson(const QJsonArray &a);

private:
    const Uhr &m_uhr;
    Zeiten m_zeiten;
    QMap<QString, Sperre> m_sperren;
};

} // namespace tz::netz
