// Welche Unterlagen die Ablaufseite zum Schritt, zu einer Runde oder zum ganzen Turnier anbietet. Ohne Oberfläche;
// gedruckt wird auf der Ablaufseite, immer erst in die Vorschau.
#pragma once

#include "druck/druck.h"
#include "kern/modell.h"

#include <QCoreApplication>
#include <QList>
#include <QString>

#include <utility>

namespace tz {

struct Unterlage {
    enum Sonderfall { kStartnummern = 1000, kUrkunden = 1001, kPaket = 1002, kRundenpaket = 1003 };
    QString name;
    int code = 0;   // Liste oder Sonderfall
    int runde = -1; // Runde bzw. Stichrunde, -1: Turnier
    bool operator==(const Unterlage &) const = default;
};

// Wird nach der laufenden Runde mit Einzelvorträgen noch eine getanzt (Großes nach dem Kleinen Finale)? Ihr Index, sonst -1.
int spaetereVortragsrunde(const Turnier &t);

class Unterlagenliste {
    Q_DECLARE_TR_FUNCTIONS(tz::AblaufSeite)
public:
    static constexpr int kAktuellerSchritt = -2, kTurnierGesamt = -1; // sonst der Index der Runde

    Unterlagenliste(const Veranstaltung &v, int turnier); // Index

    // Auswahlfeld über der Liste: Name und Wert.
    static QList<std::pair<QString, int>> auswahl(const Veranstaltung &v, const Turnier &t);
    QList<Unterlage> fuer(int auswahl);

private:
    void fuege(const QString &name, int code, int runde = -1);
    void fuege(Liste l, int runde = -1);
    void fuegeAlleVerfuegbaren(int auswahl); // wie „Drucken …“, aber nur, was es schon gibt
    void fuelleSchritt();
    void pruefung();
    void rundenermittlung();
    void qualifikation();
    void endrundenergebnis();
    void turnierende();

    const Veranstaltung &m_v;
    int m_turnier;
    const Turnier &m_t;
    int m_ri;
    const Runde *m_r; // die laufende; nullptr = keine
    bool m_ajs;
    QList<Unterlage> m_liste;
};

} // namespace tz
