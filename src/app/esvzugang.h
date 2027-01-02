// Reiter „DTV (ESV)“ im Dialog „Zugangsdaten DTV/WDSF“ (zugangsdialog.h): Adresse der ESV, Zugangsdaten des
// Vereinsportals und Kennschlüssel des Programms eintragen und prüfen
// (docs/schnittstelle-esv.md Abschnitt 9).
//
// Benutzer, Kennwort und Kennschlüssel liegen nur im Geheimspeicher
// (upload/zugangsdaten.h), nie in der Datei und nie in den Einstellungen.
// Die Adresse steht in den Einstellungen. Ist der Kennschlüssel beim Bau eingebaut
// (esv/esvtoken.h), gilt immer der, mit der Vorgabe
// als Kennung: Beide Felder sind dann nicht zu sehen, gespeichert wird er nicht.
#pragma once

#include "esv/esvclient.h"

#include <QWidget>

#include <optional>

class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

namespace tz {

// Die gespeicherten Zugangsdaten, leer wenn keine da sind. `rueckfrage`
// false: nie einen Dialog des Systems auslösen (Turnierablauf).
EsvZugang ladeEsvZugang(bool rueckfrage);
QString esvAdresse(); // wie eingetragen, leer = noch keine
bool esvAufzeichnen(); // Antworten der ESV zur Fehlersuche ablegen (esv/esvaufzeichnung.h); Vorgabe: nein
// Nur für Selbsttest und Prüfstand: so tun, als sei dieser Kennschlüssel eingebaut
// (leer = keiner); nullopt = wieder der echte.
void ersetzeEingebautenEsvToken(const std::optional<QString> &token);
// Kennung des Programms im Kopf User-Agent („Name/Version“).
// Eintragbar nur ohne eingebauten Kennschlüssel; Vorgabe
// „Tanzturnier/<Programmversion>“.
QString esvKennung();
QString esvKennungVorgabe();

// Adresse, Programmname und Zugang in den Client. false mit Grund,
// wenn etwas fehlt; dann ist der Client nicht bereit.
bool richteEsvEin(EsvClient &client, bool rueckfrage, QString *grund = nullptr);

class EsvZugangSeite : public QWidget {
    Q_OBJECT
public:
    explicit EsvZugangSeite(QWidget *eltern = nullptr);
    bool speichere(); // false: nicht gespeichert, der Grund steht auf der Seite

    // Für den Selbsttest
    void setzeEingabe(const QString &adresse, const QString &benutzer, const QString &kennwort, const QString &token) const;
    QLineEdit *kennungFeld() const { return m_kennung; }
    QLabel *kopfVorschau() const { return m_vorschau; }
    QString adresse() const;
    QLineEdit *tokenFeld() const { return m_token; }
    QComboBox *systemWahl() const { return m_system; }
    QPushButton *pruefKnopf() const { return m_pruefen; }
    QPushButton *entfernKnopf() const { return m_entfernen; }
    QLabel *meldung() const { return m_meldung; }
    QCheckBox *aufzeichnenWahl() const { return m_aufzeichnen; }

private:
    void baueAdresse(QGroupBox *kasten);
    void baueFelder(QGroupBox *kasten);
    void baueAufzeichnung(QVBoxLayout *layout);
    void verbinde();
    void pruefeVerbindung();
    EsvZugang eingabe(bool rueckfrage) const;
    void aktualisiere();
    void zeigeMeldung(bool ok, const QString &text);

    EsvClient m_client;
    QLineEdit *m_adresse, *m_benutzer, *m_kennwort, *m_token, *m_kennung;
    QLabel *m_vorschau;
    QComboBox *m_system;
    QCheckBox *m_merken, *m_aufzeichnen;
    QPushButton *m_pruefen, *m_entfernen;
    QLabel *m_meldung;
    bool m_entfernt = false;
};

} // namespace tz
