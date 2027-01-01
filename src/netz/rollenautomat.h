// Rollenautomat eines Rechners innerhalb GENAU EINER Veranstaltung:
// getrennt / Arbeitsplatz / Hauptrechner / Konflikt.
// Reine Logik ohne Netz und ohne Timer: Ankündigungen und Zeit gehen hinein,
// Rolle und gefolgter Hauptrechner kommen heraus.
//
// Regeln (Konzept docs/architektur/mehrplatz.md, Abschnitt Rollen):
// - Hauptrechner wird man NUR durch ernennen(); nie automatisch.
// - Eine Ernennung vergibt Amtszeit = höchste gesehene + 1.
// - Ankündigungen anderer Veranstaltungen werden ignoriert.
// - Arbeitsplätze folgen dem lebenden Hauptrechner mit der höchsten Amtszeit.
//   Ältere Amtszeiten werden nie mehr gefolgt.
// - Zwei lebende Hauptrechner mit gleicher (höchster) Amtszeit: Konflikt bei
//   allen. Am Hauptrechner rastet er ein und endet nur von Hand (neu
//   ernennen oder zurücktreten); Arbeitsplätze folgen, sobald eindeutig.
// - Ein Hauptrechner, der eine höhere Amtszeit sieht, ist abgelöst: Konflikt,
//   nimmt nichts mehr an, bis er von Hand zurücktritt (oder neu ernannt wird).
#pragma once

#include "netz/protokoll.h"
#include "netz/uhr.h"

#include <QHash>
#include <QList>
#include <QString>

#include <optional>

namespace tz::netz {

struct HauptrechnerInfo {
    QString rechner;
    QString name;
    QString adresse;
    quint16 port = 0;
    quint64 amtszeit = 0;
    quint64 stand = 0;
    bool nimmtAn = true;
    QString fingerabdruck;
    QString programm; // Version, nur in der Netzuebersicht; leer: vor ADR-34 oder Top-Turnier-Bridge
    int protokoll = kProtokollVersion; // ebenso nur dort von Belang
    qint64 zuletztMs = 0;
};

class Rollenautomat {
public:
    Rollenautomat(QString eigeneKennung, QString veranstaltung, const Uhr &uhr, Zeiten zeiten = {});

    const QString &veranstaltung() const { return m_veranstaltung; }
    Rolle rolle() const;
    bool binHauptrechner() const { return m_binHauptrechner; }
    bool nimmtAenderungenAn() const { return rolle() == Rolle::Hauptrechner; }
    quint64 eigeneAmtszeit() const { return m_binHauptrechner ? m_eigeneAmtszeit : 0; }
    quint64 hoechsteAmtszeit() const { return m_hoechste; }
    // Der Hauptrechner, dem dieser Rechner als Arbeitsplatz folgt.
    std::optional<HauptrechnerInfo> gefolgterHauptrechner() const;
    // Andere lebende Hauptrechner dieser Veranstaltung (Anzeige im Konflikt
    // oder Hinweis auf einen veralteten, der sich noch meldet).
    QList<HauptrechnerInfo> andereHauptrechner() const;
    bool abgeloest() const { return m_abgeloest; }
    // Abgelöst, aber jeder, der diesen Rechner abgelöst hat, hat sich verabschiedet.
    // Bloßes Verstummen zählt nicht: Der andere kann ohne Netz weiterarbeiten.
    bool abloesendeVerabschiedet() const { return m_abgeloest && m_abloesende.isEmpty(); }

    // Ereignisse
    void ankuendigungEmpfangen(const Ankuendigung &a, const QString &adresse);
    // Lebenszeichen über eine bestehende Verbindung (ersetzt Ankündigungen,
    // wenn UDP im Netz nicht durchkommt und die Adresse von Hand kam).
    void lebenszeichen(const HauptrechnerInfo &info);
    // Höchste bekannte Amtszeit setzen (z. B. aus der Veranstaltungsdatei).
    void kenneAmtszeit(quint64 amtszeit);

    enum class Ernennung { Ernannt, AndererHauptrechnerAktiv };
    // Von Hand: diesen Rechner zum Hauptrechner machen. Ist ein anderer
    // lebender Hauptrechner mit höchster Amtszeit sichtbar, nur mit
    // trotzAktivemHauptrechner (zweite Bestätigung der Turnierleitung).
    Ernennung ernennen(bool trotzAktivemHauptrechner = false);
    // Von Hand: als Hauptrechner zurücktreten (Konfliktauflösung).
    void zuruecktreten();

private:
    void aufraeumen() const;
    bool lebt(const HauptrechnerInfo &h) const;

    QString m_ich;
    QString m_veranstaltung;
    const Uhr &m_uhr;
    Zeiten m_zeiten;
    bool m_binHauptrechner = false;
    bool m_abgeloest = false;
    bool m_zwilling = false; // gleiche Amtszeit gesehen: Konflikt bis Auflösung von Hand
    quint64 m_eigeneAmtszeit = 0;
    quint64 m_hoechste = 0;
    QHash<QString, quint64> m_abloesende; // Rechner mit höherer Amtszeit, die sich nicht verabschiedet haben
    mutable QHash<QString, HauptrechnerInfo> m_gesehen; // je Rechnerkennung
};

// Übersicht ALLER Veranstaltungen im Netz für die Auswahlliste beim
// Verbinden (Name, Datum, Hauptrechner). Unabhängig von der Teilnahme.
struct GefundeneVeranstaltung {
    QString kennung;
    QString name;
    QString datum;
    QList<HauptrechnerInfo> hauptrechner; // mehr als einer: Konflikt dort
};

class Netzuebersicht {
public:
    Netzuebersicht(const Uhr &uhr, Zeiten zeiten = {}) : m_uhr(uhr), m_zeiten(zeiten) {}
    void ankuendigungEmpfangen(const Ankuendigung &a, const QString &adresse);
    // Nur lebende Einträge; sortiert nach Name, dann Kennung.
    QList<GefundeneVeranstaltung> veranstaltungen() const;

private:
    struct Eintrag {
        Ankuendigung a;
        QString adresse;
        qint64 zuletztMs = 0;
    };
    const Uhr &m_uhr;
    Zeiten m_zeiten;
    QHash<QString, Eintrag> m_eintraege; // Schlüssel: Veranstaltung|Rechner
};

} // namespace tz::netz
