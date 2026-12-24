// Dialog „WDSF-Zugang …“ im Menü „Turnier“: API-Token der WDSF eintragen und
// prüfen (docs/schnittstelle-wdsf.md Abschnitt 7).
//
// Das Token gehört der Person am Rechner, nicht der Veranstaltung: Es liegt
// nur im Geheimspeicher (upload/zugangsdaten.h), nie in der Datei und nie in
// den Einstellungen. Mit ihm wird zurzeit ausschließlich gelesen.
#pragma once

#include "wdsf/wdsfclient.h"

#include <QDialog>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;

namespace tz {

// Das gespeicherte Token, leer wenn keines da ist. `rueckfrage` false: nie
// einen Dialog des Systems auslösen (Turnierablauf).
QString ladeWdsfToken(bool rueckfrage);

class WdsfDialog : public QDialog {
    Q_OBJECT
public:
    explicit WdsfDialog(QWidget *eltern = nullptr);
    void accept() override; // speichert

    // Für den Selbsttest
    void setzeEingabe(const QString &token) const;
    void setzeBasis(const QUrl &basis) { m_client.setzeBasis(basis); }
    QPushButton *pruefKnopf() const { return m_pruefen; }
    QPushButton *entfernKnopf() const { return m_entfernen; }
    QLabel *meldung() const { return m_meldung; }

private:
    QString eingabe(bool rueckfrage) const;
    void aktualisiere();
    void zeigeMeldung(bool ok, const QString &text);

    WdsfClient m_client;
    QLineEdit *m_token;
    QCheckBox *m_merken;
    QPushButton *m_pruefen, *m_entfernen;
    QLabel *m_meldung;
    bool m_entfernt = false;
};

} // namespace tz
