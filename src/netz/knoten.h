// Knoten = ein Rechner im Mehrplatzbetrieb. Fasst Rollenautomat,
// Ankündigung, Hauptrechnerdienst bzw. Arbeitsplatzverbindung, Kopie des
// Änderungsprotokolls und Sperren zusammen. Das ist die Schnittstelle, an
// die in Stufe 2 die Oberfläche angebunden wird.
//
// Vorgabe des Nutzers: Ein Rechner nimmt zu jedem Zeitpunkt an GENAU EINER
// Veranstaltung teil (als Hauptrechner oder Arbeitsplatz). teilnehmen()
// lehnt eine zweite Teilnahme ab, bis verlassen() aufgerufen wurde.
#pragma once

#include "netz/aenderungsprotokoll.h"
#include "netz/ampel.h"
#include "netz/ankuendigung.h"
#include "netz/identitaet.h"
#include "netz/rollenautomat.h"
#include "netz/sperrverwaltung.h"
#include "netz/verbindung.h"

#include <QCoreApplication>
#include <QHostAddress>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUuid>

#include <memory>

namespace tz::netz {

// Vorgabe-Port des Hauptrechnerdienstes (WebSocket).
constexpr quint16 kDienstPort = 47801;

struct Veranstaltungsangabe {
    QString kennung; // stabile UUID aus der Veranstaltungsdatei (Stufe 2)
    QString name;
    QString datum;
};

class Knoten final : public QObject {
    Q_OBJECT
public:
    Knoten(QString rechnerKennung, QString rechnerName, AnkuendigungsKanal *kanal, const Uhr &uhr,
           Zeiten zeiten = {}, QObject *eltern = nullptr);
    ~Knoten() override;

    // Wo der Hauptrechnerdienst lauscht (Vorgabe: alle Adressen, kDienstPort;
    // Tests: LocalHost, 0 = vom System vergeben).
    void setzeDienstAdresse(const QHostAddress &adresse, quint16 port);
    // TLS-Identität dieses Rechners (Pflicht, um Hauptrechner zu sein).
    // Wechsel gilt für neue Verbindungen.
    void setzeIdentitaet(const Identitaet &identitaet);
    const Identitaet &identitaet() const { return m_identitaet; }
    // Programmversion, die dieser Rechner mitteilt (ADR-34). Vorgabe: die des Programms;
    // nur Tests setzen eine andere, vor teilnehmen().
    void setzeProgramm(const QString &version) { m_programm = version; }
    const QString &programm() const { return m_programm; }
    // Angeheftete Fingerabdrücke je Hauptrechner (Stufe 2: speichern).
    void setzeAngeheftete(const QHash<QString, QString> &a);
    QHash<QString, QString> angeheftete() const { return m_angeheftet; }
    void fingerabdruckVergessen(const QString &hauptrechner);
    // Verworfene Ankündigungen der eigenen Veranstaltung ohne gültigen MAC.
    int unechteAnkuendigungen() const { return m_unecht; }

    enum class Teilnahme { Ok, SchonInVeranstaltung, Ungueltig };
    Teilnahme teilnehmen(const Veranstaltungsangabe &v, const QString &kopplungscode);
    void verlassen();
    // Vor verlassen(), nur am Hauptrechner: den anderen sagen, dass er aufhört und nichts Neueres hinterlässt.
    void verabschieden();
    bool nimmtTeil() const { return m_automat != nullptr; }
    const Veranstaltungsangabe &veranstaltung() const { return m_veranstaltung; }
    const QString &rechner() const { return m_ich; }

    Rolle rolle() const;
    Ampelfarbe ampel() const;
    Rollenautomat *automat() const { return m_automat.get(); }
    const Aenderungsprotokoll *protokoll() const { return m_protokoll.get(); }
    HauptrechnerDienst *dienst() const { return m_dienst; }
    ArbeitsplatzVerbindung *verbindung() const { return m_verbindung; }
    const Netzuebersicht &uebersicht() const { return m_uebersicht; }

    // Von Hand (Turnierleitung). Nie automatisch.
    Rollenautomat::Ernennung ernennen(bool trotzAktivemHauptrechner = false);
    void zuruecktreten();
    // Ausweg ohne UDP: Hauptrechner von Hand (Adresse/QR-Code).
    void manuelleAdresse(const QString &adresse, quint16 port, const QString &fingerabdruck = {});

    // Auftrag stellen; am Hauptrechner sofort eingeordnet, am Arbeitsplatz
    // über den Ausgang (auch ohne Verbindung, Abgleich später).
    quint64 auftrag(const QString &bereich, const QByteArray &nutzlast, qint64 erwartet = -1);
    // Sperrbereich (2026-12-21): "turnier:<id>", "veranstaltung", "flaechen",
    // "turniere". Die int-Fassungen meinen "turnier:<id>".
    void sperreAnfordern(const QString &bereich);
    void sperreAnfordern(int turnier) { sperreAnfordern(turnierSperrbereich(turnier)); }
    void sperreFreigeben(const QString &bereich);
    void sperreFreigeben(int turnier) { sperreFreigeben(turnierSperrbereich(turnier)); }
    // Nur am Hauptrechner (Turnierleitung), ohne `auchAktiv` nur bei
    // hängender Sperre (Stufe 2b: mit `auchAktiv` auch eine aktive).
    Sperrverwaltung::Loesung sperreVonHandLoesen(const QString &bereich, bool auchAktiv = false);
    Sperrverwaltung::Loesung sperreVonHandLoesen(int turnier, bool auchAktiv = false)
    {
        return sperreVonHandLoesen(turnierSperrbereich(turnier), auchAktiv);
    }
    // Fachliche Auftragsprüfung am Hauptrechner (HauptrechnerDienst::
    // setzeAuftragspruefung); gilt auch für einen später gestarteten Dienst.
    void setzeAuftragspruefung(std::function<QString(Auftrag &)> f);
    // Wie HauptrechnerDienst; gilt auch für einen später gestarteten Dienst.
    void setzeSpeicherpruefung(std::function<QString()> f);
    void setzeFreigabepruefung(HauptrechnerDienst::Freigabepruefung f);
    void setzeVorErteilung(HauptrechnerDienst::VorErteilung f);
    // Zwischen teilnehmen() und ernennen(): Sperren von vor einem Neustart des
    // Hauptrechners. Sie bleiben belegt, bis ihr Rechner sich meldet oder die
    // Turnierleitung sie löst.
    void setzeFruehereSperren(const QJsonArray &a) { m_sperrenKopie = a; }
    QList<Sperre> sperren() const;
    // Protokolle der verbundenen Rechner holen (HauptrechnerDienst::setzeDiagnosequelle).
    // Antworten kommen einzeln über diagnoseEmpfangen; Rückgabe = erwartete Anzahl.
    void setzeDiagnosequelle(std::function<QByteArray()> quelle) { m_diagnosequelle = std::move(quelle); }
    int frageDiagnose(quint64 nr);
    // Änderungen, die nach einem Hauptrechnerwechsel nicht übernommen
    // wurden, und abgelehnte Aufträge: zur Prüfung durch die Turnierleitung.
    QList<Aenderung> uebernahmeliste() const { return m_uebernahmeliste; }
    QList<QPair<Auftrag, QString>> abgelehnt() const { return m_abgelehnt; }

    // Netzverlust simulieren/diagnostizieren: trennt alles, ohne die Rolle zu
    // ändern (Hauptrechner bleibt Hauptrechner, wertet lokal weiter).
    void setzeNetzUnterbrochen(bool ab);

    // Stufe 2a: Verdichten der eigenen Kopie. Setzt die Basis auf die
    // aktuelle Position mit `stand` als Nutzlast (vollständiger Stand) und
    // verwirft ältere Änderungen. Arbeitsplätze hinter der Basis bekommen
    // beim Nachholen einen Abzug. Doppelterkennung und Bereichsstände der
    // verdichteten Änderungen entfallen (siehe Aenderungsprotokoll::setzeBasis).
    void verdichten(const QByteArray &stand);

signals:
    void rolleGeaendert(tz::netz::Rolle r);
    void ampelGeaendert(tz::netz::Ampelfarbe f);
    void aenderung(const tz::netz::Aenderung &a);
    void sperreBeantwortet(const QString &bereich, bool erteilt, const QString &inhaberName);
    void freigabeOffen(const QString &bereich, bool verweigert); // wie ArbeitsplatzVerbindung
    void sperrenGeaendert();
    void uebernahmelisteGeaendert();
    void auftragAbgelehnt(const tz::netz::Auftrag &a, const QString &grund);
    void fingerabdruckAbgelehnt(const QString &hauptrechner, const QString &erwartet,
                                const QString &gesehen);
    void andererRechnerAntwortet(const QString &rechner, const QString &name); // wie ArbeitsplatzVerbindung
    void angehefteteGeaendert();
    void gleicheKennung(const QString &name); // ein anderer Rechner sendet mit der eigenen Kennung
    void diagnoseEmpfangen(quint64 nr, const QString &name, const QByteArray &daten);

private:
    void takt();
    void ankuendigen(bool abschied = false);
    void ankuendigungEmpfangen(const Ankuendigung &a, const QString &adresse);
    void abgleichen();
    void alsHauptrechner(Rolle r);
    void alsArbeitsplatz();
    void zielWaehlen();
    void dienstStarten();
    void dienstBeenden();
    void verbindungAnlegen();
    void verbindungBeenden();
    QByteArray diagnose();

    QString m_ich;
    QString m_name;
    QString m_programm = QCoreApplication::applicationVersion();
    const QString m_lauf = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QPointer<AnkuendigungsKanal> m_kanal;
    const Uhr &m_uhr;
    Zeiten m_zeiten;
    QTimer m_takt;
    QHostAddress m_dienstAdresse = QHostAddress::Any;
    quint16 m_dienstPort = kDienstPort;
    quint16 m_letzterDienstPort = 0;

    Veranstaltungsangabe m_veranstaltung;
    QByteArray m_schluessel;
    std::unique_ptr<Rollenautomat> m_automat;
    std::unique_ptr<Aenderungsprotokoll> m_protokoll;
    Sperrverwaltung m_sperren;
    QJsonArray m_sperrenKopie; // letzter vom Hauptrechner verteilter Stand
    HauptrechnerDienst *m_dienst = nullptr;
    std::function<QString(Auftrag &)> m_pruefung;
    std::function<QString()> m_speicherpruefung;
    HauptrechnerDienst::Freigabepruefung m_freigabe;
    HauptrechnerDienst::VorErteilung m_vorErteilung;
    ArbeitsplatzVerbindung *m_verbindung = nullptr;
    Netzuebersicht m_uebersicht;
    QString m_manuelleAdresse;
    quint16 m_manuellerPort = 0;
    QString m_manuellerFingerabdruck;
    Identitaet m_identitaet;
    QHash<QString, QString> m_angeheftet;
    int m_unecht = 0;
    bool m_unterbrochen = false;
    qint64 m_letzteAnkuendigung = -1000000;
    Rolle m_rolle = Rolle::Getrennt;
    Ampelfarbe m_ampel = Ampelfarbe::Rot;
    QList<Aenderung> m_uebernahmeliste;
    QList<QPair<Auftrag, QString>> m_abgelehnt;
    quint64 m_eigeneNr = 0;
    std::function<QByteArray()> m_diagnosequelle;
    QByteArray m_diagnose; // letzte Antwort, siehe diagnose()
    qint64 m_diagnoseUm = -1000000;
};

} // namespace tz::netz
