// Fensterteile, die sich schmalen Bildschirmen anpassen (1920 x 1080 bei 150 % sind nur 1280 Punkte).
#pragma once

#include <QLabel>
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
    int legeZeile(QList<QLayoutItem *> zeile, int y, const QRect &r, bool setzen) const; // Rückgabe: Höhe der Zeile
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

// Einzeiliger Text, der bei Platzmangel gekürzt wird; ganz steht er dann in der Sprechblase.
class Kurztext final : public QLabel {
public:
    explicit Kurztext(const QString &text = {}, Qt::TextElideMode wo = Qt::ElideRight, QWidget *eltern = nullptr);
    // `sprechblase`: anders gegliederter voller Text, z. B. eine Zeile je Eintrag; leer = `text`.
    void setzeText(const QString &text, const QString &sprechblase = {});
    QSize sizeHint() const override { return {fontMetrics().horizontalAdvance(m_voll) + 2, QLabel::sizeHint().height()}; }
    QSize minimumSizeHint() const override { return {fontMetrics().averageCharWidth() * 6, QLabel::minimumSizeHint().height()}; }

protected:
    void resizeEvent(QResizeEvent *e) override;
    void changeEvent(QEvent *e) override;

private:
    void kuerze();
    QString m_voll, m_sprechblase;
    Qt::TextElideMode m_wo;
};

// Umbrechender Text, der seine Höhe bei der jetzigen Breite verlangt. QLabel nennt sie nur auf Nachfrage; ein
// QSplitter und die Mindesthöhe eines Fensters fragen nicht, dann fehlte unten eine Zeile.
class Umbruchtext final : public QLabel {
public:
    explicit Umbruchtext(QWidget *eltern = nullptr) : QLabel(eltern) { setWordWrap(true); }
    QSize minimumSizeHint() const override { return mitUmbruch(QLabel::minimumSizeHint()); }
    QSize sizeHint() const override { return mitUmbruch(QLabel::sizeHint()); }
    // Sonst gälte für den ganzen Kasten darum die Wunschhöhe als Mindesthöhe, und seine Tabelle gäbe nicht nach.
    bool hasHeightForWidth() const override { return false; }

protected:
    void resizeEvent(QResizeEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    QSize mitUmbruch(const QSize &s) const;
};

} // namespace tz
