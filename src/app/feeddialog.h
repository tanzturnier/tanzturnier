// Dialog „Ergebnisdaten für Grafik und Medien …“ (Menü „Datei“,
// docs/live-ergebnisdaten.md): Ordner und Schalter für den öffentlichen Zugang
// und den der Regie, dazu je Zugang ein Empfänger, an den die Daten gesendet
// werden (feed/feedsender.h), und der Stand von beidem.
#pragma once

#include "feedausgabe.h"
#include "systemfarben.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTabWidget;

namespace tz {

class FeedDialog : public QDialog {
    Q_OBJECT
public:
    FeedDialog(const Veranstaltung &v, const QString &datei, FeedAusgabe &oeffentlich, FeedAusgabe &regie, QWidget *eltern = nullptr);
    void accept() override; // speichert und schreibt gleich; bleibt bei unbrauchbaren Ordnern offen

    // Für den Selbsttest
    void setzeEingaben(FeedZugang z, bool an, const QString &ordner);
    void setzeEmpfaenger(FeedZugang z, bool an, const QString &adresse, const QString &schluessel, bool xml);
    QPushButton *pruefKnopf(FeedZugang z) const { return z == FeedZugang::Regie ? m_regie.pruefen : m_oeffentlich.pruefen; }
    QLabel *meldung() const { return m_meldung; }

private:
    struct Teil {
        FeedZugang zugang;
        FeedAusgabe *ausgabe;
        QCheckBox *an;
        QLineEdit *ordner;
        QLabel *stand;
        QCheckBox *senden;
        QLineEdit *adresse, *schluessel;
        QPushButton *pruefen;
        QLabel *sendestand;
        QWidget *seite;
    };
    struct Standtext {
        QString text;
        Farbrolle rolle;
    };
    void baueTeil(Teil &teil, const QString &titel, const QString &schalter, const QString &erklaerung, bool warnung);
    void baueEmpfaenger(Teil &teil, const QString &titel);
    void zeigeStand();
    Standtext dateistand(const Teil &t) const;
    Standtext sendestand(const Teil &t) const;
    void zeigeSchluessel();
    void zeigeMeldung(const QString &text, bool fehler);
    QString schluessel(const Teil &t, bool rueckfrage) const; // eingegeben, sonst gespeichert
    QString mangel(QLineEdit **feld) const; // leer = in Ordnung

    const Veranstaltung &m_v;
    const QString m_datei;
    Teil m_oeffentlich, m_regie;
    QCheckBox *m_einzelwertungen;
    QCheckBox *m_xml, *m_merken;
    QComboBox *m_format;
    QTabWidget *m_reiter;
    QLabel *m_meldung;
};

} // namespace tz
