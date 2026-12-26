// Dialog „WDSF: Bestand und Lizenzen …“ im Menü „Turnier“: lädt den Bestand
// der WDSF (alle aktiven Personen mit Lizenzen, alle aktiven Paare) auf den
// Rechner, prüft die Starter und Offiziellen der WDSF-Turniere dagegen (ohne
// Internet) oder einzeln online, und sucht im Bestand. Dazu die Abfrage zu einer
// einzelnen MIN für die Stammseiten (WdsfMinPruefer). Nur lesend.
#pragma once

#include "wdsf/wdsfbestand.h"

#include <QDialog>
#include <QPointer>

#include <functional>
#include <memory>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QTableWidget;

namespace tz {

class WdsfLizenzDialog : public QDialog {
    Q_OBJECT
public:
    // `v` muss den Dialog überleben; gelesen wird nur. `datei` leer = Ablage des Programms.
    WdsfLizenzDialog(const QString &token, const Veranstaltung &v, QWidget *eltern = nullptr, const QString &datei = {});

    // Nach accept(): die Prüfung, deren Vorschläge eingetragen werden sollen.
    const WdsfLizenzpruefung &pruefung() const { return m_pruefung; }

    // Für den Selbsttest
    void setzeBasis(const QUrl &basis) { m_client.setzeBasis(basis); }
    WdsfClient &client() { return m_client; }
    const WdsfBestand &bestand() const { return m_bestand; }
    QPushButton *ladeKnopf() const { return m_laden; }
    QPushButton *pruefKnopf() const { return m_pruefen; }
    QPushButton *eintragKnopf() const { return m_eintragen; }
    QRadioButton *onlineWahl() const { return m_online; }
    QTableWidget *tabelle() const { return m_tabelle; }
    QTableWidget *treffer() const { return m_treffer; }
    QLineEdit *suchfeld() const { return m_suche; }
    QLabel *bestandZeile() const { return m_stand; }
    QLabel *uebersicht() const { return m_uebersicht; }
    bool beschaeftigt() const { return m_laedt; }

private:
    void zeigeStand();
    void ladeBestand();
    void pruefe();
    void fuelle();
    void suche();
    void zeige(const QString &text, bool fehler = false);
    void stelleKnoepfe();

    const Veranstaltung &m_v;
    QString m_datei;
    WdsfClient m_client;
    WdsfBestand m_bestand;
    WdsfLizenzpruefung m_pruefung;
    bool m_laedt = false;

    QLabel *m_stand, *m_uebersicht, *m_meldung;
    QPushButton *m_laden, *m_pruefen, *m_eintragen;
    QRadioButton *m_offline, *m_online;
    QCheckBox *m_nurAuffaellige;
    QTableWidget *m_tabelle, *m_treffer;
    QLineEdit *m_suche;
};

// Bei WDSF-Turnieren braucht der DJ eine WDSF-Lizenz. Warnt zu jeder neu gewählten Person ohne MIN und,
// wenn ein gültiger Bestand auf dem Rechner liegt (`datei` leer = Ablage des Programms), ohne Lizenz als DJ.
void warneDjLizenz(QWidget *eltern, const Veranstaltung &v, const Turnier &t, const Rollen &vorher, const QString &datei = {});

// --- Lizenzstand an der Person (Wertungsrichter, Turnierleitung) ---------------

// MIN einer Person: die WDSF-ID; ältere Dateien führen sie als DTV-ID (dort nur Ziffern). 0 = keine.
template <typename P> int wdsfMin(const P &p)
{
    return QString::fromStdString(p.wdsfId.empty() ? p.verbandsId : p.wdsfId).trimmed().toInt();
}
// Gehört der gespeicherte Stand zur MIN, die jetzt eingetragen ist?
template <typename P> bool wdsfStandGilt(const P &p)
{
    return !p.wdsfLizenzen.abgerufen.empty() && p.wdsfLizenzen.min == wdsfMin(p);
}
// Tag, an dem die Lizenzen gelten müssen: letzter Tag der Veranstaltung, sonst heute.
QDate wdsfLizenztag(const Veranstaltung &v);
// „Adjudicator (General), Athlete – abgelaufen am 01.11.2026“, „keine aktive Lizenz“, „der WDSF unbekannt“; nie abgefragt: leer.
QString wdsfLizenztext(const WdsfLizenzstand &l, const QDate &tag);
QString wdsfLizenzherkunft(const WdsfLizenzstand &l); // Tag des Abrufs, je Lizenz Ablauf und Sperren
bool wdsfLizenzAuffaellig(const WdsfLizenzstand &l, const QDate &tag); // unbekannt oder keine aktive Lizenz
// Für Wertungsrichter und Turnierleitung: Athletenlizenzen zählen nicht und werden nicht genannt, auch keine abgelaufene.
// Auffällig ist nur „der WDSF unbekannt“ oder eine Lizenz als Offizieller, die nicht (mehr) gilt; wer nie eine hatte, ist es nicht.
WdsfLizenzstand wdsfOhneAthlet(const WdsfLizenzstand &l);
QString wdsfAmtslizenztext(const WdsfLizenzstand &l, const QDate &tag); // ohne eine solche Lizenz: „keine aktive Offiziellenlizenz“
bool wdsfAmtslizenzAuffaellig(const WdsfLizenzstand &l, const QDate &tag);
WdsfPerson wdsfPersonAus(const WdsfLizenzstand &l, const QString &name); // für pruefeWdsfLizenzen

// Einzelne Abfrage zu einer MIN, ohne Dialog, wie EsvIdPruefer: online mit dem
// hinterlegten Token; ohne Token oder ohne Netz aus dem gültigen Bestand auf dem
// Rechner. Gibt es beides nicht, geschieht nichts.
class WdsfMinPruefer : public QObject {
    Q_OBJECT
public:
    struct Ergebnis {
        bool gefunden = false;
        bool unbekannt = false;
        bool ausBestand = false;
        bool aussichtslos = false; // Token oder Netz: Weitere Abfragen scheitern genauso
        QString fehler;
        WdsfPerson daten; // ausBestand und nicht gefunden: leer, d. h. keine aktive Lizenz
        WdsfLizenzstand stand; // `abgerufen` leer bei einem Fehler
        QString text(const QDate &tag, bool amt = false) const; // `amt`: ohne Athletenlizenzen
    };
    explicit WdsfMinPruefer(QObject *eltern = nullptr);
    // false: weder Token noch gültiger Bestand, es wird nichts abgefragt. `rueckfrage`: Der Schlüsselspeicher darf nachfragen.
    // `bestandZuerst`: Führt der gültige Bestand zur MIN keine Lizenz als Offizieller, antwortet er; online käme nur Athlete, Abgelaufenes oder nichts.
    bool pruefe(int min, bool rueckfrage, std::function<void(const Ergebnis &)> antwort, bool bestandZuerst = false);
    // Vor einer ganzen Liste: Liegt kein gültiger Bestand auf dem Rechner, wird er mit dem Token geladen und sieben Tage behalten.
    // `dann` kommt in jedem Fall, auch wenn das Laden scheitert; ohne etwas zu laden sofort.
    void sorgeFuerBestand(bool rueckfrage, std::function<void()> dann);
    void abbrechen(); // die offenen Antworten kommen nicht mehr
    bool laeuft() const { return m_offen > 0; }

signals:
    void bestandVersucht(); // Laden beendet, gleich wie

private:
    void oeffne(bool rueckfrage); // Token holen, Bestand neu lesen; nur solange nichts offen ist
    const WdsfBestand *bestand(); // nullptr: keiner da oder abgelaufen
    Ergebnis ausBestand(int min);
    WdsfClient m_client;
    QPointer<WdsfBestandLader> m_lader;
    QString m_token;
    std::unique_ptr<WdsfBestand> m_bestand; // nur solange Abfragen offen sind
    bool m_bestandGelesen = false;
    int m_offen = 0, m_lauf = 0;
};

// Selbsttest: andere Gegenstelle und anderer Bestand; muss vor dem Anlegen der Seiten stehen.
struct WdsfPrueferErsatz {
    QUrl basis;
    QString bestand;
};
WdsfPrueferErsatz &wdsfPrueferErsatz();

} // namespace tz
