#include "zettelleiste.h"

#include <QEvent>
#include <QFontMetrics>
#include <QPushButton>
#include <QStyle>

#include <algorithm>

namespace tz {

namespace {

constexpr int kAbstand = 4;

QString zeichen(Zettelzustand z)
{
    switch (z) {
    case Zettelzustand::Offen: return QStringLiteral("○");
    case Zettelzustand::Fertig: return QStringLiteral("✓");
    case Zettelzustand::Abweichend:
    case Zettelzustand::Fehlerhaft: return QStringLiteral("⚠");
    }
    return {};
}

const char *schluessel(Zettelzustand z)
{
    switch (z) {
    case Zettelzustand::Offen: return "offen";
    case Zettelzustand::Fertig: return "fertig";
    case Zettelzustand::Abweichend: return "abweichend";
    case Zettelzustand::Fehlerhaft: return "fehlerhaft";
    }
    return "";
}

} // namespace

ZettelLeiste::ZettelLeiste(QWidget *eltern)
    : QWidget(eltern)
{
    // Nicht Fixed: sonst begrenzt das Layout die Höhe auf eine Zeile, trotz Umbruch.
    QSizePolicy p(QSizePolicy::Preferred, QSizePolicy::Minimum);
    p.setHeightForWidth(true);
    setSizePolicy(p);
    setAccessibleName(tr("Zettel der Wertungsrichter"));
}

int ZettelLeiste::id(int index) const
{
    return index >= 0 && index < anzahl() ? m_eintraege[index].id : 0;
}

QString ZettelLeiste::gewaehlterName() const
{
    if (m_index < 0)
        return {};
    const Eintrag &e = m_eintraege[m_index];
    return (e.kennung + QLatin1Char(' ') + e.name).trimmed();
}

void ZettelLeiste::setze(const QList<Eintrag> &eintraege, int id)
{
    m_eintraege = eintraege;
    while (m_knoepfe.size() > m_eintraege.size())
        delete m_knoepfe.takeLast();
    while (m_knoepfe.size() < m_eintraege.size()) {
        const int i = static_cast<int>(m_knoepfe.size());
        auto *k = new QPushButton(this);
        k->setObjectName(QStringLiteral("zettelwahl"));
        k->setCheckable(true);
        k->setAutoExclusive(true);
        connect(k, &QPushButton::clicked, this, [this, i] { emit geklickt(i); });
        k->show();
        m_knoepfe << k;
    }
    m_index = m_eintraege.isEmpty() ? -1 : 0;
    for (int i = 0; i < anzahl(); ++i) {
        if (m_eintraege[i].id == id)
            m_index = i;
        beschrifte(i);
    }
    if (m_index >= 0)
        m_knoepfe[m_index]->setChecked(true);
    miss();
}

void ZettelLeiste::setzeZustand(int index, Zettelzustand z)
{
    if (index < 0 || index >= anzahl() || m_eintraege[index].zustand == z)
        return;
    m_eintraege[index].zustand = z;
    beschrifte(index);
}

void ZettelLeiste::waehle(int index)
{
    if (index < 0 || index >= anzahl())
        return;
    m_knoepfe[index]->setChecked(true);
    if (index == m_index)
        return;
    m_index = index;
    emit gewaehlt(index);
}

void ZettelLeiste::beschrifte(int index)
{
    const Eintrag &e = m_eintraege[index];
    QPushButton *k = m_knoepfe[index];
    k->setText(zeichen(e.zustand) + QLatin1Char(' ') + e.kennung);
    const QString zustand = e.zustand == Zettelzustand::Offen        ? tr("Zettel offen")
                            : e.zustand == Zettelzustand::Fertig     ? tr("Zettel vollständig")
                            : e.zustand == Zettelzustand::Fehlerhaft ? tr("Plätze doppelt oder fehlend, bitte korrigieren")
                                                                     : tr("Zettel vollständig, Kreuzzahl weicht vom Soll ab");
    const QString text = (e.kennung + QLatin1Char(' ') + e.name).trimmed() + QStringLiteral(": ") + zustand;
    k->setToolTip(text + QLatin1Char('\n') + tr("Bild ab/auf = Zettel blättern"));
    k->setAccessibleName(text);
    k->setProperty("zustand", QString::fromLatin1(schluessel(e.zustand)));
    k->style()->unpolish(k);
    k->style()->polish(k);
}

void ZettelLeiste::miss()
{
    QFont fett = font();
    fett.setBold(true); // der gewählte Knopf ist fett
    const QFontMetrics fm(fett);
    int breite = 0;
    for (const Eintrag &e : m_eintraege)
        for (const Zettelzustand z : {Zettelzustand::Offen, Zettelzustand::Fertig, Zettelzustand::Abweichend})
            breite = std::max(breite, fm.horizontalAdvance(zeichen(z) + QLatin1Char(' ') + e.kennung));
    m_mass = QSize(breite + 14, fm.height() + 10);
    for (const QPushButton *k : m_knoepfe)
        m_mass = m_mass.expandedTo(k->minimumSize()); // Windows: mindestens 32 Pixel hoch (tabellenoptik.cpp)
    updateGeometry();
    ordne();
}

int ZettelLeiste::jeZeile(int breite) const
{
    return std::max(1, (breite + kAbstand) / (m_mass.width() + kAbstand));
}

void ZettelLeiste::ordne()
{
    const int n = jeZeile(width());
    for (int i = 0; i < anzahl(); ++i)
        m_knoepfe[i]->setGeometry(QRect(QPoint(i % n * (m_mass.width() + kAbstand), i / n * (m_mass.height() + kAbstand)), m_mass));
}

QSize ZettelLeiste::sizeHint() const
{
    return {std::max(0, anzahl() * (m_mass.width() + kAbstand) - kAbstand), m_mass.height()};
}

QSize ZettelLeiste::minimumSizeHint() const
{
    return {std::max(0, std::min(anzahl(), 4) * (m_mass.width() + kAbstand) - kAbstand), m_mass.height()};
}

int ZettelLeiste::heightForWidth(int breite) const
{
    const int n = jeZeile(breite), zeilen = std::max(1, (anzahl() + n - 1) / n);
    return zeilen * (m_mass.height() + kAbstand) - kAbstand;
}

void ZettelLeiste::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    ordne();
}

void ZettelLeiste::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    miss(); // die Mindestgröße der Knöpfe steht erst fest, wenn sie gezeigt werden
}

void ZettelLeiste::changeEvent(QEvent *e)
{
    QWidget::changeEvent(e);
    if (e->type() == QEvent::FontChange || e->type() == QEvent::StyleChange)
        miss();
}

} // namespace tz
