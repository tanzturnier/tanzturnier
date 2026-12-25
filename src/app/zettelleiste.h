// Leiste der Wertungsrichterzettel im Schritt „Wertungen erfassen“: je
// Wertungsrichter ein Knopf mit Zeichen für den Zustand und Kennung
// (○ offen, ✓ vollständig, ⚠ abweichende Kreuzzahl oder doppelte/fehlende
// Plätze). Ein Klick wählt den Zettel. Reicht die Breite nicht, bricht die
// Leiste um.
#pragma once

#include "kern/auswertung.h"

#include <QList>
#include <QString>
#include <QWidget>

class QPushButton;

namespace tz {

class ZettelLeiste : public QWidget {
    Q_OBJECT
public:
    struct Eintrag {
        int id = 0; // Wertungsrichter
        QString kennung, name;
        Zettelzustand zustand = Zettelzustand::Offen;
    };
    explicit ZettelLeiste(QWidget *eltern = nullptr);

    // Einträge neu setzen, ohne Signal; gewählt bleibt `id`, sonst der erste.
    void setze(const QList<Eintrag> &eintraege, int id);
    const QList<Eintrag> &eintraege() const { return m_eintraege; }
    void setzeZustand(int index, Zettelzustand z);
    int anzahl() const { return static_cast<int>(m_eintraege.size()); }
    int index() const { return m_index; } // -1: keiner
    int id(int index) const;
    int gewaehlteId() const { return id(m_index); }
    QString gewaehlterName() const; // „A Vorname Nachname“
    void waehle(int index);         // meldet `gewaehlt`, wenn sich die Wahl ändert
    QPushButton *knopf(int index) const { return m_knoepfe.value(index); }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    int heightForWidth(int breite) const override;

signals:
    void gewaehlt(int index);
    void geklickt(int index);

protected:
    void resizeEvent(QResizeEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void changeEvent(QEvent *e) override;

private:
    void beschrifte(int index);
    void miss();   // einheitliche Knopfgröße, damit beim Wechsel nichts springt
    void ordne();
    int jeZeile(int breite) const;

    QList<Eintrag> m_eintraege;
    QList<QPushButton *> m_knoepfe;
    int m_index = -1;
    QSize m_mass;
};

} // namespace tz
