// „Startnummern vergeben“ (Seite „Starter“): alle gemeldeten Starter nach den Einstellungen
// der Veranstaltung (Reichweite, dreistellige Nummern zuerst für WDSF-Turniere) neu
// nummerieren. Der Dialog zeigt das Ergebnis vorab; vergeben wird erst danach
// (StarterSeite::vergebeNummern).
#pragma once

#include "kern/modell.h"

#include <QDialog>
#include <QStringList>

#include <vector>

class QLabel;
class QPushButton;

namespace tz {

struct Kontext;

class StartnummernvergabeDialog : public QDialog {
    Q_OBJECT
public:
    // `sicherung`: Satz zur Sicherung vor dem Vergeben.
    StartnummernvergabeDialog(const Veranstaltung &v, const QString &sicherung, QWidget *eltern = nullptr);
    // Für den Selbsttest
    QLabel *vorschau() const { return m_vorschau; }
    QLabel *warnung() const { return m_warnung; }
    // Regel und Ergebnis als Text: zum Vergleich, ob sich seit dem Öffnen etwas geändert hat.
    QString inhalt() const;
    QPushButton *vergebenKnopf() const { return m_vergeben; }

private:
    void zeige(Veranstaltung probe);
    QString m_regel;
    QLabel *m_vorschau, *m_warnung;
    QPushButton *m_vergeben;
};

// Widersprüche und für WDSF unzulässige Nummern, je Turnier eine Zeile.
QStringList nummernHinweise(const Veranstaltung &v);

// Wer aus `starterIds` in `t` eine unzulässige Nummer hat und hier umgestellt werden darf.
std::vector<int> wdsfUmnummern(const Kontext &k, const Turnier &t, const std::vector<int> &starterIds);
// Gibt ihnen freie Nummern von 10 bis 999; `zeilen`: „alt → neu   Name“. Liefert die Zahl der Umgestellten.
int stelleWdsfNummernUm(Veranstaltung &v, Turnier &t, const std::vector<int> &starterIds, QStringList *zeilen = nullptr);

// Rückfrage, wenn ein Starter mit einer für WDSF unzulässigen Nummer zu einem WDSF-Turnier
// gemeldet ist: neue Nummer, wo sie sonst noch gilt, schon begonnene Turniere.
QString wdsfUmnummernText(const Veranstaltung &v, const Turnier &t, int starterId, int neu);
// Bietet den gerade gemeldeten Startern freie Nummern von 10 bis 999 an, mehreren in einer gemeinsamen Rückfrage.
// true: Es wurde etwas geändert. Am Arbeitsplatz und neben fremden Sperren keine Rückfrage.
bool bieteWdsfNummernAn(QWidget *eltern, const Kontext &k, Turnier &t, const std::vector<int> &starterIds);

} // namespace tz
