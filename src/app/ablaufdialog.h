// Grundlage der Dialoge zum Turnierablauf: Was sie von der Ablaufseite brauchen, kommt als Ablaufzugriff herein. Der
// Dialog fragt nur ab; übernommen und vermerkt wird in der Ablaufseite, die das Turnier danach neu holt.
#pragma once

#include "kern/modell.h"

#include <QCoreApplication>
#include <QDialog>

#include <functional>
#include <string>

class QComboBox;
class QFormLayout;

namespace tz {

// Name wie in der Turnierliste: Titel oder Gruppe, Klasse und Art.
QString titelVon(const Veranstaltung &v, const Turnier &t);

struct Ablaufzugriff {
    Veranstaltung &v;
    std::function<Turnier *()> turnier; // jedes Mal neu geholt: Ein Netzstand kann das Turnier neu angelegt haben
    std::function<void(const QString &titel, const QString &text)> meldung;
};

// Ohne Q_OBJECT, mit den Übersetzungen der Ablaufseite; jede Ableitung braucht die Zeile Q_DECLARE_TR_FUNCTIONS selbst.
class Ablaufdialog : public QDialog {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    Ablaufdialog(Ablaufzugriff zugriff, QWidget *eltern);

protected:
    Veranstaltung &v() const { return m_zugriff.v; }
    Turnier *turnier() const { return m_zugriff.turnier(); }
    Runde *runde() const; // die laufende
    void meldung(const QString &titel, const QString &text) const { m_zugriff.meldung(titel, text); }
    QString wrName(int id) const;                       // „A Nachname“ im Wertungsgericht der Runde
    QString regelsatz(const std::string &deutsch) const; // Kernsatz mit den Begriffen des Turniers
    // „12 Name“ zu einer Startnummer, ohne Starter nur die Nummer.
    QString nummerMitName(const Turnier &t, int startnummer, int abstand = 1) const;
    // Zeile mit den direkt Qualifizierten, die in der Runde fehlen; ohne welche nichts.
    void direktHinweis(QFormLayout *form);

private:
    Ablaufzugriff m_zugriff;
};

} // namespace tz
