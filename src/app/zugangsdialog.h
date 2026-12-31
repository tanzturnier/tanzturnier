// Dialog „Zugangsdaten DTV/WDSF“: die Zugänge zu den beiden Verbänden in zwei
// Reitern (esvzugang.h, wdsfdialog.h). Erreichbar über das Menü „Turnier“ und
// die Veranstaltungsauswahl. Die Zugänge gehören zum Rechner, nicht zur
// Veranstaltung; der Dialog braucht deshalb keine geöffnete.
#pragma once

#include <QDialog>

class QScrollArea;
class QTabWidget;

namespace tz {

class EsvZugangSeite;
class WdsfZugangSeite;

class ZugangsDialog : public QDialog {
    Q_OBJECT
public:
    enum class Reiter { Esv, Wdsf };
    explicit ZugangsDialog(Reiter reiter, QWidget *eltern = nullptr);
    void accept() override; // speichert beide Reiter

    // Für den Selbsttest
    QTabWidget *reiter() const { return m_reiter; }
    EsvZugangSeite *esv() const { return m_esv; }
    WdsfZugangSeite *wdsf() const { return m_wdsf; }

private:
    void zeigeGrund(QWidget *seite, QWidget *meldung);
    QScrollArea *m_rolle;
    QTabWidget *m_reiter;
    EsvZugangSeite *m_esv;
    WdsfZugangSeite *m_wdsf;
};

} // namespace tz
