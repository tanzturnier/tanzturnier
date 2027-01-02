#pragma once

#include "netz/knoten.h" // Vorgaben der Ports

#include <QHash>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace tz {

// Dauerhafte Einstellungen dieses Rechners für den Netzbetrieb. Ablage:
// `<datenOrdner>/netz.json` (Rechte 0600) neben der TLS-Identität
// (`netz-schluessel.pem`, `netz-zertifikat.pem`). datenOrdner ist der
// AppData-Ordner des Programms (QStandardPaths::AppDataLocation).
struct Netzeinstellungen {
    QString datenOrdner;
    QString rechnerKennung;      // UUID je Installation
    QString neueKennung;         // gezogen, weil ein zweiter Rechner dieselbe hat; gilt ab der nächsten Teilnahme
    QString rechnerName;         // Vorgabe: Name des Rechners im Netz
    quint16 ankuendigungsPort = netz::kAnkuendigungsPort;
    quint16 dienstPort = netz::kDienstPort;
    QHash<QString, QString> angeheftet;     // Hauptrechner-Kennung -> Fingerabdruck
    QHash<QString, quint64> amtszeiten;     // Veranstaltungskennung -> höchste Amtszeit (Hauptrechner)
    // Kopplungscode je Veranstaltung, nur am Hauptrechner (Klartext in der
    // 0600-Datei, Schutzklasse wie der private Schlüssel; Risiko siehe arc42 R3).
    QHash<QString, QString> kopplungscodes;
    // Zuletzt genutzte Kopplung (Arbeitsplatz): zur Vorauswahl, ohne Code.
    QString letzteVeranstaltung;
    QString letzteVeranstaltungName;
    QString letzteAdresse;
    quint16 letzterPort = 0;
    // Nutzervorgabe 2026-12-20: Eine gespeicherte, offene Veranstaltung wird
    // von selbst im Netz bereitgestellt, ohne Kopplungscode. Beides abschaltbar.
    bool vonSelbstBereitstellen = true;
    bool kopplungscodeVerlangen = false;
    // Hauptrechner: Rechner, die Turniere führen dürfen (Veranstaltung -> Rechnerkennungen), einmal
    // gefragt. Die Kennung gibt der Rechner selbst an: Schutz vor Versehen, nicht vor Angreifern.
    QHash<QString, QStringList> turnierRechner;
    // Hauptrechner: Turniersperren anderer Rechner (Veranstaltung -> {zeit, liste}). Nach einem Absturz
    // bleiben sie belegt; drüben wird vielleicht ohne Verbindung weitergewertet.
    QHash<QString, QJsonObject> turniersperren;

    static QString standardOrdner();
    // Lädt oder legt an (Rechnerkennung, Rechnername = Hostname).
    static Netzeinstellungen laden(const QString &ordner);
    bool speichern(QString *fehler = nullptr) const;
    // Programmschalter: --netz-datenordner PFAD, --netz-port-ankuendigung N,
    // --netz-port-dienst N, --netz-rechnername NAME (für zwei Instanzen auf
    // einem Rechner und Hallen mit belegten Ports).
    static Netzeinstellungen ausArgumenten(const QStringList &argumente);
};

} // namespace tz
