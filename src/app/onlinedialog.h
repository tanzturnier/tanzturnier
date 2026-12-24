// Dialog „Online-Tool …“ auf der Seite „Zeitplan“ (Phase 2, docs/online-tool.md):
// Adresse und Zugangsschlüssel, Verbindung prüfen, Stand der Übertragung.
//
// Schalter und Adresse stehen je Veranstaltung auf diesem Rechner (QSettings),
// nicht in der Datei: Sonst würde jeder Rechner senden, der sie öffnet. Der
// Schlüssel liegt nur im Geheimspeicher (upload/zugangsdaten.h), abgelegt unter
// Adresse und Veranstaltung. Eine neue Adresse bekommt ihn also nicht von selbst.
#pragma once

#include "online/onlinesender.h"

#include <QDialog>

class QCheckBox;
class QDialogButtonBox;
class QLabel;
class QLineEdit;
class QPushButton;

namespace tz {

// Ohne Kennung (noch nie gespeicherte Veranstaltung) aus. Fragt nie nach.
OnlineZugang ladeOnlineZugang(const Veranstaltung &v);

class OnlineDialog : public QDialog {
    Q_OBJECT
public:
    OnlineDialog(const Veranstaltung &v, OnlineSender &sender, QWidget *eltern = nullptr);
    void accept() override; // speichert; bleibt bei unvollständigen Angaben offen

    // Für den Selbsttest
    void setzeEingaben(bool an, const QString &adresse, const QString &schluessel);
    QPushButton *pruefKnopf() const { return m_pruefen; }
    QLabel *meldung() const { return m_meldung; }

private:
    OnlineZugang eingaben(bool rueckfrage) const;
    void aktualisiere();
    void zeigeStand();
    void zeigeMeldung(bool ok, const QString &text);

    const Veranstaltung &m_v;
    OnlineSender &m_sender;
    QCheckBox *m_an, *m_merken;
    QLineEdit *m_adresse, *m_schluessel;
    QPushButton *m_pruefen;
    QLabel *m_meldung, *m_stand;
};

} // namespace tz
