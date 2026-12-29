// Fensterteile, die sich schmalen Bildschirmen anpassen (1920 x 1080 bei 150 % sind nur 1280 Punkte).
#pragma once

#include <QLayout>
#include <QList>
#include <QStackedWidget>

namespace tz {

// Zeile aus Knöpfen, die bei Platzmangel in die nächste Zeile umbricht, statt das Fenster
// breiter zu machen. Dehnbare Zwischenräume (addStretch) schieben den Rest nach rechts.
class Umbruchzeile final : public QLayout {
public:
    explicit Umbruchzeile(QWidget *eltern = nullptr) : QLayout(eltern) { setContentsMargins(0, 0, 0, 0); }
    ~Umbruchzeile() override;

    void addSpacing(int breite);
    void addStretch();

    void addItem(QLayoutItem *teil) override { m_teile << teil; }
    int count() const override { return static_cast<int>(m_teile.size()); }
    QLayoutItem *itemAt(int i) const override { return m_teile.value(i); }
    QLayoutItem *takeAt(int i) override { return i >= 0 && i < m_teile.size() ? m_teile.takeAt(i) : nullptr; }
    Qt::Orientations expandingDirections() const override { return Qt::Horizontal; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int breite) const override { return lege(QRect(0, 0, breite, 0), false); }
    QSize sizeHint() const override;
    QSize minimumSize() const override;
    void setGeometry(const QRect &r) override;

private:
    int lege(const QRect &r, bool setzen) const; // Rückgabe: benötigte Höhe
    int abstand() const;
    QList<QLayoutItem *> m_teile;
};

// Stapel, dessen Mindestgröße nur die gezeigte Seite bestimmt. QStackedWidget nimmt die größte
// aller Seiten: Eine breite, nicht gezeigte Seite macht dann das ganze Fenster zu breit.
class Seitenstapel final : public QStackedWidget {
public:
    explicit Seitenstapel(QWidget *eltern = nullptr);
    QSize minimumSizeHint() const override;
};

} // namespace tz
