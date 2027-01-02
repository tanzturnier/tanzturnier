// Fenster der Netzanbindung: Bereitstellung, Suche und Netzwerkstatus. Sie zeigen den Stand des Netzbetriebs und geben
// Entscheidungen an NetzAnbindung weiter; deren Übersetzungskontext gilt auch hier.
#pragma once

#include "netzbetrieb.h"

#include <QDialog>
#include <QMessageBox>

#include <optional>

class QLabel;
class QPushButton;
class QTableWidget;
class QToolButton;

namespace tz {

class NetzAnbindung;

// Hauptrechner in den Listen; seine Version nur, wenn sie von der eigenen abweicht.
QString hauptrechnerText(const Netzziel &z);
// Fingerabdruck in Vierergruppen, zum Vorlesen und Vergleichen.
QString gruppiert(const QString &fp);

class Bereitstellungsfenster final : public QDialog {
    Q_OBJECT
public:
    Bereitstellungsfenster(NetzAnbindung &n, QWidget *eltern);
    void setzeStatus(const QString &text);

private:
    void fuelle();

    NetzAnbindung &m_n;
    QLabel *m_kopf = nullptr;
    QLabel *m_code = nullptr;
    QLabel *m_qrBild = nullptr;
    QLabel *m_daten = nullptr;
    QLabel *m_status = nullptr;
    QPushButton *m_neu = nullptr;
};

// Darf ein Rechner Turniere führen? Nicht modal und ohne Fokus: Ein Enter beim Werten soll nichts erlauben.
class Freigabefrage final : public QMessageBox {
    Q_OBJECT
public:
    Freigabefrage(const QString &titel, const QString &text, QWidget *eltern);
    const QPushButton *ja() const { return m_ja; }

private:
    QPushButton *m_ja = nullptr;
};

class Suchfenster final : public QDialog {
    Q_OBJECT
public:
    Suchfenster(NetzAnbindung &n, QWidget *eltern);
    void fuelle();
    void setzeHinweis(const QString &text);

private:
    std::optional<Netzziel> gewaehlt() const;
    void zeigeHinweis(int anzahl, const QStringList &unpassend);

    NetzAnbindung &m_n;
    QTableWidget *m_tabelle = nullptr;
    QLabel *m_hinweis = nullptr;
};

class Netzstatusfenster final : public QDialog {
    Q_OBJECT
public:
    Netzstatusfenster(NetzAnbindung &n, Netzbetrieb &b, QWidget *eltern);

private:
    void fuelle();
    void fuelleKopf();
    void fuelleAdressen();
    void fuelleRechner();
    void hebeSperreAuf();
    void beende();
    void freigaben(); // wer Turniere führen darf

    NetzAnbindung &m_n;
    Netzbetrieb &m_b;
    QLabel *m_kopf = nullptr;
    QLabel *m_adressen = nullptr;
    QLabel *m_sperren = nullptr;
    QTableWidget *m_tabelle = nullptr;
    QLabel *m_konflikt = nullptr;
    QLabel *m_technik = nullptr;
    QToolButton *m_technikKnopf = nullptr;
    QPushButton *m_ende = nullptr;
    QPushButton *m_aufheben = nullptr;
    QPushButton *m_pruef = nullptr;
};

} // namespace tz
