// Verbindung Arbeitsplatz <-> Hauptrechner über WebSocket (Stern).
//
// Anmeldung (Challenge-Response, Kopplungscode wird nie übertragen):
//   HR -> AP  herausforderung {veranstaltung, rechner, amtszeit, nonceS}   (Klartext)
//   AP -> HR  hallo {rechner, stand, nonceC, nachweis=HMAC(K, ...)}        (Klartext)
//   HR -> AP  willkommen                                                    (geschützt)
//   danach alle Rahmen mit Sitzungsschlüssel HMAC(K, nonceS|nonceC) geschützt.
// K = kopplungsschluessel(Kopplungscode, Veranstaltungskennung).
//
// Transport: wss:// (TLS 1.2+) mit selbstsigniertem Zertifikat je Rechner
// (identitaet.h). Der Arbeitsplatz prüft keine Zertifizierungsstelle, sondern
// heftet den SHA-256-Fingerabdruck an:
// - Der Fingerabdruck des TLS-Zertifikats geht in Nachweis und
//   Sitzungsschlüssel ein (Kanalbindung). Ein Mittelsmann mit eigenem
//   Zertifikat kann ohne Kopplungscode kein gültiges „willkommen" bilden.
// - Nach der ersten erfolgreichen Kopplung ist der Fingerabdruck je
//   Hauptrechner-Kennung angeheftet. Ein anderer Fingerabdruck wird
//   abgelehnt und gemeldet (fingerabdruckAbgelehnt), bis er von Hand
//   vergessen wird.
// Der Rahmenschutz (HMAC je Rahmen) bleibt zusätzlich bestehen.
#pragma once

#include "netz/aenderungsprotokoll.h"
#include "netz/identitaet.h"
#include "netz/ampel.h"
#include "netz/protokoll.h"
#include "netz/rollenautomat.h"
#include "netz/sperrverwaltung.h"
#include "netz/uhr.h"

#include <QDeadlineTimer>
#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QWebSocketServer>

#include <algorithm>
#include <functional>

class QWebSocket;

namespace tz::netz {

class HauptrechnerDienst final : public QObject {
    Q_OBJECT
public:
    HauptrechnerDienst(QString veranstaltung, QString ich, QString name, QByteArray schluessel,
                       const Identitaet &identitaet, Aenderungsprotokoll &protokoll,
                       Sperrverwaltung &sperren, const Uhr &uhr, Zeiten zeiten = {},
                       QObject *eltern = nullptr);
    // Neue Identität gilt für neue Verbindungen.
    void setzeIdentitaet(const Identitaet &identitaet);
    QString fingerabdruck() const { return m_fingerabdruck; }
    ~HauptrechnerDienst() override;

    bool starte(const QHostAddress &adresse, quint16 port);
    void stoppe();
    bool laeuft() const { return m_server.isListening(); }
    quint16 port() const { return m_server.serverPort(); }

    void setzeAmtszeit(quint64 amtszeit) { m_amtszeit = amtszeit; }
    quint64 amtszeit() const { return m_amtszeit; }
    // false im Konflikt: Aufträge werden mit NimmtNichtAn beantwortet.
    void setzeAnnahme(bool an) { m_annahme = an; }
    bool nimmtAn() const { return m_annahme; }

    // Für eigene und fremde Aufträge: Sperrprüfung, Einordnen, Verteilen.
    AnordnungsErgebnis auftragAusfuehren(const Auftrag &a);
    Sperrverwaltung::Ergebnis sperreAnfordern(const QString &bereich, const QString &rechner, const QString &name);
    Sperrverwaltung::Ergebnis sperreAnfordern(int turnier, const QString &rechner, const QString &name)
    {
        return sperreAnfordern(turnierSperrbereich(turnier), rechner, name);
    }
    bool sperreFreigeben(const QString &bereich, const QString &rechner);
    Sperrverwaltung::Loesung sperreVonHandLoesen(const QString &bereich, bool auchAktiv = false);
    // Fachliche Prüfung eines Auftrags vor dem Einordnen (2026-12-21): liefert
    // einen Ablehnungsgrund oder leer. Das Netzmodul kennt die Nutzlast nicht;
    // die Kopplungsschicht prüft z. B., ob ein zu löschendes Turnier bei einem
    // anderen Rechner gesperrt ist.
    // Darf erwarteterBereichsstand auf -1 setzen, wenn sie die Grundlage selbst geprüft hat.
    void setzeAuftragspruefung(std::function<QString(Auftrag &)> f) { m_pruefung = std::move(f); }
    // Kann der Hauptrechner gerade nicht speichern? Text oder leer; geht mit jeder Bestätigung hinaus.
    void setzeSpeicherpruefung(std::function<QString()> f) { m_speicherpruefung = std::move(f); }
    // Darf dieser Rechner Turniere führen? Gefragt vor jeder Turniersperre und
    // jedem Turnier-Auftrag eines Arbeitsplatzes; ohne Prüfung darf es jeder.
    // „Offen“: Die Turnierleitung wird gerade gefragt. Der Arbeitsplatz erfährt
    // das („sperreFragt“), seine Aufträge bleiben so lange in seinem Ausgang.
    enum class Freigabe { Erlaubt, Verweigert, Offen };
    using Freigabepruefung = std::function<Freigabe(const QString &rechner, const QString &name)>;
    void setzeFreigabepruefung(Freigabepruefung f) { m_freigabe = std::move(f); }
    // Unmittelbar bevor ein freier Bereich an einen Arbeitsplatz geht: noch nicht verteilte
    // Änderungen des Hauptrechners senden. Der Arbeitsplatz hat sie dann vor der Antwort.
    using VorErteilung = std::function<void(const QString &bereich, const QString &rechner)>;
    void setzeVorErteilung(VorErteilung f) { m_vorErteilung = std::move(f); }
    // Die Turnierleitung hat entschieden: wartende Anfragen des Rechners beantworten.
    void freigabeEntschieden(const QString &rechner);
    // Stufe 2b: Kopf-Sperren ohne Herzschlag seit Zeiten::sperreVerfaelltAbMs
    // entfernen und verteilen (Takt des Knotens). Liefert die Anzahl.
    int sperrenVerfallenLassen();
    // Angemeldet und in den letzten Zeiten::rotAbMs gehört. Einen stromlosen Rechner meldet TCP erst nach etwa einer Minute ab.
    QStringList arbeitsplaetze() const;
    // Meldet verstummte Arbeitsplätze als getrennt (Takt des Knotens). Die Verbindung bleibt offen: Kommt wieder etwas,
    // gilt er ohne neue Anmeldung als verbunden.
    void verstummtePruefen();
    // Programmversion (ADR-34): die eigene, vor der ersten Verbindung setzen, und die eines
    // angemeldeten Arbeitsplatzes (leer: Stand vor ADR-34).
    void setzeProgramm(const QString &version) { m_programm = version; }
    QString programmVon(const QString &rechner) const;
    // Protokolle anderer Rechner für einen Fehlerbericht (docs/diagnose.md): `quelle`
    // liefert die eigenen, schon verschlossen. Fragt alle angemeldeten Arbeitsplätze,
    // Rückgabe = Anzahl; ältere Programmstände antworten nicht.
    void setzeDiagnosequelle(std::function<QByteArray()> quelle) { m_diagnose = std::move(quelle); }
    int frageDiagnose(quint64 nr);

signals:
    void aenderungVerteilt(const tz::netz::Aenderung &a);
    void sperrenGeaendert();
    void arbeitsplatzVerbunden(const QString &rechner, const QString &name);
    void arbeitsplatzGetrennt(const QString &rechner);
    void anmeldungAbgelehnt(const QString &grund);
    void diagnoseEmpfangen(quint64 nr, const QString &name, const QByteArray &daten);
    // TLS-/Handshake-Fehler (Text mit Backend); zusätzlich im Protokoll (qWarning).
    void tlsFehler(const QString &text);

private:
    struct Sitzung {
        QWebSocket *ws = nullptr;
        QByteArray nonce;
        bool angemeldet = false;
        bool verstummt = false;
        qint64 letzteNachricht = 0; // auch ein Teil einer großen Nachricht
        qint64 letzterTeilpuls = 0;
        Rahmenschutz schutz;
        QString rechner;
        QString name;
        QString programm;
        QStringList wartend; // Turniersperren, über die noch nicht entschieden ist
        QDeadlineTimer diagnosePause;
    };
    void neueVerbindung();
    void textEmpfangen(QWebSocket *ws, const QString &text);
    void teilEmpfangen(QWebSocket *ws);
    void lebenszeichen(Sitzung &s);
    void getrennt(QWebSocket *ws);
    void hallo(QWebSocket *ws, const QJsonObject &o);
    void nachricht(QWebSocket *ws, const QJsonObject &o);
    void auftragEmpfangen(QWebSocket *ws, const QJsonObject &o, const Sitzung &s);
    void ablehnen(QWebSocket *ws, const QString &grund);
    void senden(QWebSocket *ws, const QJsonObject &o);
    void anAlle(const QJsonObject &o);
    void abgleichen(QWebSocket *ws, const Position &p);
    QJsonObject puls() const;
    void sperrenVerteilen();
    void sperreBeantworten(QWebSocket *ws, const QString &bereich);
    Freigabe freigabe(const QString &bereich, const Sitzung &s) const;

    QString m_veranstaltung;
    QString m_ich;
    QString m_name;
    QByteArray m_schluessel;
    QString m_fingerabdruck;
    QString m_programm;
    Aenderungsprotokoll &m_protokoll;
    Sperrverwaltung &m_sperren;
    const Uhr &m_uhr;
    Zeiten m_zeiten;
    quint64 m_amtszeit = 0;
    bool m_annahme = true;
    std::function<QString(Auftrag &)> m_pruefung;
    std::function<QString()> m_speicherpruefung;
    Freigabepruefung m_freigabe;
    VorErteilung m_vorErteilung;
    std::function<QByteArray()> m_diagnose;
    QWebSocketServer m_server;
    QHash<QWebSocket *, Sitzung> m_sitzungen;
};

class ArbeitsplatzVerbindung final : public QObject {
    Q_OBJECT
public:
    ArbeitsplatzVerbindung(QString veranstaltung, QString ich, QString name, QByteArray schluessel,
                           Aenderungsprotokoll &kopie, const Uhr &uhr, Zeiten zeiten = {},
                           QObject *eltern = nullptr);
    ~ArbeitsplatzVerbindung() override;

    // Verbindet (und verbindet nach Abbrüchen von selbst neu). Ist
    // `fingerabdruck` angegeben (aus Ankündigung oder QR-Code), muss das
    // Zertifikat des Hauptrechners ihn tragen.
    void verbindeMit(const QString &adresse, quint16 port, const QString &fingerabdruck = {});
    const QString &zielFingerabdruck() const { return m_erwartet; }
    void setzeProgramm(const QString &version) { m_programm = version; } // geht mit der Anmeldung mit
    // Angeheftete Fingerabdrücke je Hauptrechner-Kennung (Stufe 2: speichern).
    void setzeAngeheftete(const QHash<QString, QString> &a) { m_angeheftet = a; }
    QHash<QString, QString> angeheftete() const { return m_angeheftet; }
    // Von Hand (z. B. nach Neuinstallation des Hauptrechners).
    void vergessen(const QString &hauptrechner);
    // Ausgehandelte Verschlüsselung, leer ohne Verbindung.
    QString verschluesselung() const;
    // Trennt ohne Wiederverbinden (bis zum nächsten verbindeMit).
    void trennen();
    const QString &zielAdresse() const { return m_adresse; }
    quint16 zielPort() const { return m_port; }
    void setzeHoechsteAmtszeit(quint64 a) { m_hoechsteAmtszeit = std::max(m_hoechsteAmtszeit, a); }

    bool angemeldet() const { return m_angemeldet; }
    Ampelfarbe ampel() const;
    // Seit zuletzt etwas vom Hauptrechner kam, auch nur ein Teil einer großen Nachricht.
    qint64 msSeitLebenszeichen() const { return m_uhr.jetztMs() - m_letztesLebenszeichen; }
    quint64 standHauptrechner() const { return m_standHR; }
    quint64 amtszeitHauptrechner() const { return m_amtszeitHR; }
    const QString &rechnerHauptrechner() const { return m_hrRechner; } // Rechnerkennung

    // Stellt einen Auftrag in den Ausgang; wird gesendet, sobald verbunden.
    // Liefert die auftragNr.
    quint64 auftrag(const QString &bereich, const QByteArray &nutzlast, qint64 erwartet = -1);
    QList<Auftrag> ausgang() const;
    // Ausgang entnehmen (z. B. beim Wechsel zum Hauptrechner selbst ausführen).
    QList<Auftrag> ausgangEntnehmen();
    QList<QPair<Auftrag, QString>> abgelehnt() const { return m_abgelehnt; }
    QList<Aenderung> uebernahmeliste() const { return m_uebernahmeliste; }

    // Stufe 2b: angeforderte Sperren merkt sich die Verbindung und fordert sie
    // nach jedem Wiederverbinden erneut an – VOR dem Ausgang, damit dessen
    // Turnier-Aufträge nicht an einer inzwischen verfallenen Sperre scheitern.
    void sperreAnfordern(const QString &bereich);
    void sperreFreigeben(const QString &bereich);
    QJsonArray sperren() const { return m_sperren; }
    void setzeDiagnosequelle(std::function<QByteArray()> quelle) { m_diagnose = std::move(quelle); }
    int frageDiagnose(quint64 nr); // wie HauptrechnerDienst, hier an den Hauptrechner

signals:
    void angemeldetGeaendert(bool angemeldet);
    void ampelGeaendert(tz::netz::Ampelfarbe f);
    void aenderungEmpfangen(const tz::netz::Aenderung &a);
    void abzugEmpfangen(const QList<tz::netz::Aenderung> &verwaist);
    // `ungesichert`: Der Hauptrechner hat ihn eingeordnet, kann aber gerade nicht speichern (Grund); sonst leer.
    void auftragErledigt(quint64 auftragNr, quint64 nummer, const QString &ungesichert);
    void auftragAbgelehnt(const tz::netz::Auftrag &a, const QString &grund);
    void sperreBeantwortet(const QString &bereich, bool erteilt, const QString &inhaberName);
    // Vor einer Antwort: Am Hauptrechner wird gefragt, ob dieser Rechner Turniere führen darf
    // (`verweigert` false), bzw. es wurde verneint (true; sperreBeantwortet folgt).
    void freigabeOffen(const QString &bereich, bool verweigert);
    void sperrenGeaendert();
    void anmeldungAbgelehnt(const QString &grund);
    // Programmversion des Hauptrechners (ADR-34), sein Zertifikat ist da schon geprüft.
    // `vereinbar`: gleich nach der Anmeldung. Sonst passt die Protokollversion nicht, und
    // anmeldungAbgelehnt folgt. Hauptrechner vor ADR-34 teilen nichts mit.
    void programmGemeldet(const QString &version, bool vereinbar);
    void puls(const tz::netz::HauptrechnerInfo &info);
    void diagnoseEmpfangen(quint64 nr, const QString &name, const QByteArray &daten);
    void fingerabdruckAngeheftet(const QString &hauptrechner, const QString &fingerabdruck);
    void fingerabdruckAbgelehnt(const QString &hauptrechner, const QString &erwartet,
                                const QString &gesehen);
    // Schon angemeldet gewesen, und jetzt antwortet unter der Adresse ein anderer Rechner (Ersatzrechner). Es wird
    // nicht verbunden, aber alle rotAbMs weiter versucht; das Signal kommt jedes Mal.
    void andererRechnerAntwortet(const QString &rechner, const QString &name);
    // TLS-/Verbindungsfehler (Text mit Backend); zusätzlich im Protokoll (qWarning).
    void tlsFehler(const QString &text);

private:
    struct Eintrag {
        Auftrag a;
        bool gesendet = false;
    };
    void takt();
    void neuVerbinden();
    void schliessen();
    void textEmpfangen(const QString &text);
    void herausgefordert(const QString &text);
    QString geprueftesZertifikat(const QString &rechner, const QString &name);
    void halloSenden(const QByteArray &nonceS);
    void willkommen(const QString &text);
    void teilEmpfangen();
    HauptrechnerInfo hauptrechner() const;
    void nachricht(const QJsonObject &o);
    void pulsEmpfangen(const QJsonObject &o);
    void ergebnisEmpfangen(const QJsonObject &o);
    void sperreEmpfangen(const QJsonObject &o);
    void uebernehmeEine(const Aenderung &a);
    void ausgangSenden();
    void senden(const QJsonObject &o);
    void sendeNachholen();
    void ablehnungBehandeln(const QString &grund);
    void ampelPruefen();

    QString m_veranstaltung;
    QString m_ich;
    QString m_name;
    QString m_programm;
    QByteArray m_schluessel;
    Aenderungsprotokoll &m_kopie;
    const Uhr &m_uhr;
    Zeiten m_zeiten;
    QTimer m_takt;

    QString m_adresse;
    quint16 m_port = 0;
    QString m_erwartet;
    QString m_fpAktuell;
    QHash<QString, QString> m_angeheftet;
    bool m_manuellGetrennt = true;
    bool m_kopplungGescheitert = false;
    bool m_andererRechner = false; // unter der Adresse antwortet ein fremder: seltener anklopfen
    QString m_angemeldetBei;       // Rechnerkennung der letzten Anmeldung
    QWebSocket *m_ws = nullptr;
    qint64 m_letzterVersuch = -1000000;
    bool m_angemeldet = false;
    Rahmenschutz m_schutz;
    QString m_hrRechner;
    QString m_hrName;
    quint64 m_hoechsteAmtszeit = 0;
    quint64 m_amtszeitHR = 0;
    quint64 m_standHR = 0;
    bool m_hrNimmtAn = true;
    qint64 m_letzteAntwort = 0;        // letzte vollständige Nachricht
    qint64 m_letztesLebenszeichen = 0; // oder ein Teil davon
    qint64 m_letzterTeilpuls = 0;
    Ampelfarbe m_ampel = Ampelfarbe::Rot;

    QList<Eintrag> m_ausgang;
    quint64 m_letzteNr = 0;
    QList<QPair<Auftrag, QString>> m_abgelehnt;
    QList<Aenderung> m_uebernahmeliste;
    QJsonArray m_sperren;
    QSet<QString> m_gewuenscht;
    std::function<QByteArray()> m_diagnose;
    QDeadlineTimer m_diagnosePause;
    void geisterFreigeben();
};

} // namespace tz::netz
