#include "spaltenbreiten.h"

#include <QEvent>
#include <QHash>
#include <QHeaderView>
#include <QProxyStyle>
#include <QScrollBar>
#include <QSet>
#include <QTableView>
#include <QTimer>

#include <algorithm>

namespace tz {

namespace {

constexpr int kHoechstensZeichen = 40; // so viel hält eine Spalte von sich aus frei

#ifdef Q_OS_MACOS
// macOS blendet Rollbalken aus, solange niemand rollt. Dann sieht niemand, dass rechts
// noch Spalten kommen; der waagerechte bleibt darum stehen, wenn er gebraucht wird.
class StehenderRollbalken final : public QProxyStyle {
public:
    int styleHint(StyleHint h, const QStyleOption *o, const QWidget *w, QStyleHintReturn *r) const override
    {
        return h == SH_ScrollBar_Transient ? 0 : QProxyStyle::styleHint(h, o, w, r);
    }
};
#endif

class Spaltenbreiten final : public QObject {
public:
    explicit Spaltenbreiten(QTableView *t)
        : QObject(t), m_t(t), m_kopf(t->horizontalHeader())
    {
        m_spaeter.setSingleShot(true);
        m_spaeter.setInterval(0);
        connect(&m_spaeter, &QTimer::timeout, this, &Spaltenbreiten::verteile);
        t->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
#ifdef Q_OS_MACOS
        auto *stil = new StehenderRollbalken;
        stil->setParent(t);
        t->horizontalScrollBar()->setStyle(stil);
#endif
        t->installEventFilter(this);
        t->viewport()->installEventFilter(this);
        m_kopf->viewport()->installEventFilter(this);
        connect(m_kopf, &QHeaderView::sectionResized, this, [this](int spalte, int, int neu) {
            if (m_setzt)
                return;
            if (m_zieht && neu > 0 && m_dehnbar.contains(spalte))
                m_vonHand.insert(spalte, neu);
            m_spaeter.start();
        });
        // Nach QTableView: Die Spalte hat dann schon die Breite ihres Inhalts.
        connect(m_kopf, &QHeaderView::sectionHandleDoubleClicked, this, [this](int spalte) {
            if (m_dehnbar.contains(spalte))
                m_vonHand.insert(spalte, m_kopf->sectionSize(spalte));
            m_spaeter.start();
        });
        connect(m_kopf, &QHeaderView::sectionCountChanged, this, [this] { neuMessen(); });
        verbindeModell();
        neuMessen();
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        const auto art = e->type();
        if (o == m_t) {
            if (art == QEvent::Show || art == QEvent::FontChange || art == QEvent::StyleChange)
                neuMessen();
        } else if (o == m_t->viewport()) {
            if (art == QEvent::Resize)
                verteile(); // sofort, sonst hinkt die Tabelle beim Ziehen am Fenster nach
        } else if (art == QEvent::MouseButtonPress) {
            m_zieht = true;
        } else if (art == QEvent::MouseButtonRelease) {
            m_zieht = false;
        }
        return false;
    }

private:
    void neuMessen()
    {
        m_bedarf.clear();
        m_spaeter.start();
    }

    void verbindeModell()
    {
        QAbstractItemModel *m = m_t->model();
        if (!m)
            return;
        const auto neu = [this] { neuMessen(); };
        connect(m, &QAbstractItemModel::dataChanged, this, neu);
        connect(m, &QAbstractItemModel::headerDataChanged, this, neu);
        connect(m, &QAbstractItemModel::rowsInserted, this, neu);
        connect(m, &QAbstractItemModel::rowsRemoved, this, neu);
        connect(m, &QAbstractItemModel::layoutChanged, this, neu);
        connect(m, &QAbstractItemModel::modelReset, this, neu);
    }

    // Spalten, die Qt strecken würde, übernehmen; andere, die inzwischen einen eigenen Modus haben, abgeben.
    void uebernimm()
    {
        const int n = m_kopf->count();
        m_dehnbar.removeIf([&](int s) {
            return s >= n || m_kopf->sectionResizeMode(s) == QHeaderView::Fixed || m_kopf->sectionResizeMode(s) == QHeaderView::ResizeToContents;
        });
        m_vonHand.removeIf([&](auto it) { return !m_dehnbar.contains(it.key()); });
        const auto nimm = [&](int s) {
            m_kopf->setSectionResizeMode(s, QHeaderView::Interactive);
            m_dehnbar.insert(s);
        };
        if (m_kopf->stretchLastSection() && n > 0) {
            m_kopf->setStretchLastSection(false);
            m_letzte = true;
        }
        if (m_letzte)
            for (int v = n - 1; v >= 0; --v)
                if (const int s = m_kopf->logicalIndex(v); !m_kopf->isSectionHidden(s)) {
                    if (!m_dehnbar.contains(s))
                        nimm(s);
                    break;
                }
        for (int s = 0; s < n; ++s)
            if (m_kopf->sectionResizeMode(s) == QHeaderView::Stretch)
                nimm(s);
    }

    int bedarf(int s)
    {
        if (const auto it = m_bedarf.constFind(s); it != m_bedarf.cend())
            return *it;
        const int inhalt = static_cast<QAbstractItemView *>(m_t)->sizeHintForColumn(s);
        const int kopf = m_kopf->isHidden() ? 0 : m_kopf->sectionSizeHint(s);
        const int b = std::max(kopf, std::min(inhalt, m_t->fontMetrics().averageCharWidth() * kHoechstensZeichen));
        m_bedarf.insert(s, b);
        return b;
    }

    void verteile()
    {
        m_spaeter.stop();
        if (m_setzt || !m_t->isVisible() || m_t->horizontalScrollBarPolicy() == Qt::ScrollBarAlwaysOff || m_t->property(kRestKuerzen).toBool())
            return;
        m_setzt = true;
        uebernimm();
        m_kopf->visualIndexAt(0); // holt ausstehende Breiten der übrigen Spalten nach

        int platz = m_t->viewport()->width();
        QList<int> offen;
        for (int s = 0; s < m_kopf->count(); ++s) {
            if (m_kopf->isSectionHidden(s))
                continue;
            if (!m_dehnbar.contains(s)) {
                platz -= m_kopf->sectionSize(s);
            } else if (const auto hand = m_vonHand.constFind(s); hand != m_vonHand.cend()) {
                m_kopf->resizeSection(s, *hand);
                platz -= m_kopf->sectionSize(s);
            } else {
                offen.append(s);
            }
        }
        // Gleich breit wie bei Qt; wer mehr braucht, bekommt es, die anderen teilen sich den Rest.
        std::sort(offen.begin(), offen.end(), [this](int a, int b) { return bedarf(a) > bedarf(b); });
        for (qsizetype i = 0; i < offen.size(); ++i) {
            const int anteil = std::max(platz, 0) / static_cast<int>(offen.size() - i);
            const int breite = std::max(anteil, bedarf(offen[i]));
            m_kopf->resizeSection(offen[i], breite);
            platz -= m_kopf->sectionSize(offen[i]);
        }
        m_setzt = false;
    }

    QTableView *m_t;
    QHeaderView *m_kopf;
    QTimer m_spaeter;
    QSet<int> m_dehnbar; // Spalten, deren Breite hier entsteht
    QHash<int, int> m_vonHand;  // gezogene Breiten
    QHash<int, int> m_bedarf;   // gemessen, bis sich der Inhalt ändert
    bool m_letzte = false;      // die letzte Spalte füllt den Rest
    bool m_setzt = false, m_zieht = false;
};

} // namespace

void haltSpaltenLesbar(QTableView *t)
{
    constexpr char schon[] = "tzSpaltenLesbar";
    if (t->property(schon).toBool())
        return;
    t->setProperty(schon, true);
    new Spaltenbreiten(t);
}

} // namespace tz
