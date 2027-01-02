// Zeitachse des Zeitplans: Flächen als Spalten, Blöcke in der Höhe ihrer Dauer.
// Reine Anzeige mit Maus- und Tastenbedienung; sie kennt nur `Achsenblock` und
// meldet jede Handlung über Signale. Den Plan ändert die Seite „Zeitplan“
// (zeitplanseite.h), geprüft wird im Kern (kern/zeitplan.h).
#pragma once

#include <QByteArray>
#include <QColor>
#include <QList>
#include <QPen>
#include <QString>
#include <QWidget>

#include <functional>
#include <optional>

namespace tz {

// Nutzlast beim Ziehen, Text: "p:3,4" (Positionen im Plan), "t:7" (ganzes
// Turnier), "r:7:<kennung>" (Runde, ohne Kennung Siegerehrung), "b:15:Pause" (freier Block, Minuten).
inline const QString kZeitplanMime = QStringLiteral("application/x-tanzturnier-zeitplan");

struct Achsenspalte {
    int flaecheId = 0;
    QString titel;
    QString verspaetung;     // am Turniertag, "+12 min"; leer = keine Angabe
    bool verspaetet = false; // hervorheben
};
struct Achsenblock {
    int id = 0;
    int spalte = 0;
    QString titel;              // Turnier bzw. Titel des freien Blocks
    QString zeile;              // Runde
    QString hinweis;            // Hinweisfeld unter der Maus, alles ausgeschrieben
    int farbe = -1;             // Turnier in der Reihenfolge des Plans; -1 = freier Block
    int start = 0, dauer = 0;   // Sekunden ab Mitternacht bzw. Dauer
    std::optional<int> schatten; // veröffentlichter Beginn, wenn er abweicht
    bool fest = false;          // begonnen oder beendet
    enum class Lauf { Offen, Laeuft, Beendet } lauf = Lauf::Offen;
    bool entfallen = false;
    enum class Warnung { Keine, Weich, Hart } warnung = Warnung::Keine;
};

// Fläche der Blöcke eines Turniers, passend zum Farbschema (Name steht immer dabei).
QColor zeitplanfarbe(int index, bool kraeftig);

class Zeitachse : public QWidget {
    Q_OBJECT
public:
    explicit Zeitachse(QWidget *eltern = nullptr);

    void setzeDaten(const QList<Achsenspalte> &spalten, const QList<Achsenblock> &bloecke);
    // Jetzt-Linie, Sekunden ab Mitternacht; leer = keine.
    void setzeJetzt(std::optional<int> sekunden);
    std::optional<int> jetztZeit() const { return m_jetzt; }
    void rolleZuJetzt();
    void setzeAuswahl(const QList<int> &ids);
    QList<int> auswahl() const { return m_auswahl; }
    // Leer = Ablegen erlaubt, sonst der Grund (steht an der Einfügemarke).
    void setzePruefung(std::function<QString(const QByteArray &, int flaecheId, int vorId)> f) { m_pruefung = std::move(f); }

    void zoome(double faktor);
    double pixelJeMinute() const { return m_masstab; }
    // Lage eines Blocks (leer, wenn es ihn nicht gibt); auch für den Selbsttest.
    QRectF blockRechteck(int id) const;
    QSize sizeHint() const override;

signals:
    void auswahlGeaendert();
    void bearbeiten(int id);
    void menueGewuenscht(int id, const QPoint &global);
    void dauerGezogen(int id, int sekunden); // nur freie Blöcke
    void abgelegt(const QByteArray &nutzlast, int flaecheId, int vorId);

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    bool event(QEvent *) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dragMoveEvent(QDragMoveEvent *) override;
    void dragLeaveEvent(QDragLeaveEvent *) override;
    void dropEvent(QDropEvent *) override;

private:
    struct Ziel {
        int spalte = -1;
        int vorId = 0;
        double y = 0;
        bool operator==(const Ziel &z) const { return spalte == z.spalte && vorId == z.vorId; }
    };
    void maleRaster(QPainter &p) const;
    void maleSchatten(QPainter &p) const;
    QPen rahmen(const Achsenblock &b) const;
    void maleBlock(QPainter &p, qsizetype i) const;
    double maleZeichen(QPainter &p, const Achsenblock &b, const QRectF &t) const;
    void maleText(QPainter &p, const Achsenblock &b, const QRectF &t, double rechts, bool gezogen) const;
    void maleJetzt(QPainter &p) const;
    void maleZiel(QPainter &p) const;
    void maleKopf(QPainter &p) const;
    int darueber(int i, int richtung) const;
    int daneben(int i, int richtung) const;
    void ordne(); // Rechtecke aus Zeiten, Maßstab und Breite
    double yVon(double sekunden) const;
    double spaltenbreite() const;
    int blockBei(const QPointF &p) const; // Index oder -1
    bool amUnterenRand(int index, const QPointF &p) const;
    std::optional<Ziel> zielBei(const QPointF &p) const;
    void waehle(int id, bool dazu);
    void beginneZiehen();

    QList<Achsenspalte> m_spalten;
    QList<Achsenblock> m_bloecke;
    QList<QRectF> m_rechtecke;
    QList<int> m_auswahl;
    std::function<QString(const QByteArray &, int, int)> m_pruefung;
    double m_masstab = 3.0; // Bildpunkte je Minute
    int m_von = 9 * 3600, m_bis = 18 * 3600;
    double m_hoehe = 0;
    std::optional<int> m_jetzt;

    QPointF m_gedrueckt;
    int m_ziehBlock = -1;    // Index des gedrückten Blocks
    bool m_groesse = false;  // unterer Rand gegriffen
    int m_neueDauer = 0;     // Sekunden, während des Ziehens am Rand
    bool m_einzelnBeimLoslassen = false;

    std::optional<Ziel> m_ziel;
    QString m_grund;         // Ablegen nicht möglich
};

} // namespace tz
