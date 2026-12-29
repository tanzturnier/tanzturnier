// Dialog „Ergebnisdaten für Grafik und Medien …“ (Menü „Datei“,
// docs/live-ergebnisdaten.md): Ordner und Schalter für den öffentlichen Zugang
// und den der Regie, dazu der Stand des Schreibens.
#pragma once

#include "feedausgabe.h"

#include <QDialog>

class QCheckBox;
class QLabel;
class QLineEdit;

namespace tz {

class FeedDialog : public QDialog {
    Q_OBJECT
public:
    FeedDialog(const Veranstaltung &v, const QString &datei, FeedAusgabe &oeffentlich, FeedAusgabe &regie, QWidget *eltern = nullptr);
    void accept() override; // speichert und schreibt gleich; bleibt bei unbrauchbaren Ordnern offen

    // Für den Selbsttest
    void setzeEingaben(FeedZugang z, bool an, const QString &ordner);
    QLabel *meldung() const { return m_meldung; }

private:
    struct Teil {
        FeedZugang zugang;
        FeedAusgabe *ausgabe;
        QCheckBox *an;
        QLineEdit *ordner;
        QLabel *stand;
    };
    QWidget *baueTeil(Teil &teil, const QString &titel, const QString &schalter, const QString &erklaerung, bool warnung);
    void zeigeStand();
    QString mangel(QLineEdit **feld) const; // leer = in Ordnung

    const Veranstaltung &m_v;
    const QString m_datei;
    Teil m_oeffentlich, m_regie;
    QCheckBox *m_einzelwertungen;
    QCheckBox *m_xml;
    QLabel *m_meldung;
};

} // namespace tz
