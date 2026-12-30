// „Datei → Sicherungen …“: Liste der Sicherungskopien, Jetzt sichern,
// Wiederherstellen (mit Rückfrage und Unterschieden), Ordner öffnen und die
// Einstellungen der automatischen Sicherung (daten/sicherung.h).
#pragma once

#include "daten/sicherung.h"

#include <QDialog>

#include <functional>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTreeWidget;

namespace tz {

class SicherungsDialog : public QDialog
{
    Q_OBJECT
public:
    using Rueckfrage = std::function<bool(const QString &text)>;

    SicherungsDialog(Sicherungsdienst *dienst, std::function<const Veranstaltung *()> stand,
                     std::function<QString()> pfad, std::function<void(const Veranstaltung &)> uebernehmen,
                     QWidget *parent = nullptr);

    void aktualisiere();
    QTreeWidget *liste() const { return m_liste; }
    // „Jetzt sichern“: gesperrt, solange die Veranstaltung noch nicht gespeichert ist
    // (Grund daneben und als Tooltip). jetztSichern() selbst prüft nicht den Knopf.
    QPushButton *jetztKnopf() const { return m_jetzt; }
    Sicherungsergebnis jetztSichern();
    // Ohne Dialoge nutzbar: `frage` bekommt den Rückfragetext und entscheidet.
    bool wiederherstellen(const QString &sicherungsPfad, const Rueckfrage &frage, QString *meldung = nullptr);

    // Vor dem Überschreiben: Fehlertext, wenn die Datei nicht mehr der eigene Stand ist (sonst leer).
    void setzeDateipruefung(std::function<QString()> f) { m_dateipruefung = std::move(f); }

private:
    void uebernehmeEinstellungen();
    void wiederherstellenGewaehlt();

    Sicherungsdienst *m_dienst;
    std::function<const Veranstaltung *()> m_stand;
    std::function<QString()> m_pfad;
    std::function<void(const Veranstaltung &)> m_uebernehmen;
    std::function<QString()> m_dateipruefung;

    QLabel *m_ordner = nullptr;
    QLabel *m_meldung = nullptr;
    QTreeWidget *m_liste = nullptr;
    QPushButton *m_wiederherstellen = nullptr;
    QPushButton *m_jetzt = nullptr;
    QLabel *m_jetztGrund = nullptr;
    QCheckBox *m_aktiv = nullptr;
    QSpinBox *m_intervall = nullptr;
    QCheckBox *m_auslosung = nullptr;
    QCheckBox *m_zettel = nullptr;
    QCheckBox *m_rundenende = nullptr;
    QCheckBox *m_abschluss = nullptr;
    QLineEdit *m_zweitesZiel = nullptr;
    QSpinBox *m_obergrenze = nullptr;
    bool m_fuelle = false;
};

} // namespace tz
