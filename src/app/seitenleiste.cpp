#include "seitenleiste.h"

#include "anzeigenamen.h"
#include "gestaltung.h"
#include "nativ/nativrahmen.h"
#include "seiten.h"
#include "seitenleistenstand.h"
#include "sprache.h"
#include "systemfarben.h"
#include "turniertitel.h"
#include "uebersicht.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QSplitter>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

// Liste der Seitenleiste: so hoch wie ihr Inhalt; wird es eng, gibt sie bis auf `kZeilenMindestens` nach und rollt.
template<typename Liste>
class Inhaltsliste final : public Liste {
public:
    QSize sizeHint() const override { return {Liste::sizeHint().width(), this->maximumHeight()}; }
    void setzeInhalt(int zeilen, int zeile, int rand)
    {
        constexpr int kZeilenMindestens = 3;
        this->setMinimumHeight(std::min(zeilen, kZeilenMindestens) * zeile + rand);
        this->setMaximumHeight(zeilen * zeile + rand);
        this->updateGeometry();
        if (this->parentWidget() && this->parentWidget()->layout())
            this->parentWidget()->layout()->activate(); // gleich, sonst rollt die Liste erst kurz
    }
};

// Zeilenhöhe der Navigation ohne Stylesheet: Der Systemstil zeichnet die Zeile,
// nur die Höhe wächst um `zusatz` Pixel.
class Zeilenabstand final : public QStyledItemDelegate {
public:
    explicit Zeilenabstand(QObject *eltern, int zusatz = 8) : QStyledItemDelegate(eltern), m_zusatz(zusatz) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize s = QStyledItemDelegate::sizeHint(option, index);
        s.rheight() += m_zusatz;
        return s;
    }

private:
    int m_zusatz;
};

// Turnierliste: Ein Name, der nicht in die Spalte passt, bricht um; die Zeile wird so hoch wie nötig.
class Namensumbruch final : public QStyledItemDelegate {
public:
    explicit Namensumbruch(QTreeWidget *baum, int zusatz = 8) : QStyledItemDelegate(baum), m_baum(baum), m_zusatz(zusatz) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize s = QStyledItemDelegate::sizeHint(option, index);
        s.rheight() += m_zusatz;
        if (index.column() != 0)
            return s;
        QStyleOptionViewItem o = option;
        initStyleOption(&o, index);
        int tiefe = 1;
        for (QModelIndex e = index.parent(); e.isValid(); e = e.parent())
            ++tiefe;
        const int deko = o.icon.isNull() ? 0 : o.decorationSize.width() + 6;
        const int breite = m_baum->header()->sectionSize(0) - tiefe * m_baum->indentation() - deko - 10;
        if (breite < 40)
            return s;
        const QFontMetrics fm(o.font);
        const int hoehe = fm.boundingRect(QRect(0, 0, breite, 10000), Qt::TextWordWrap, o.text).height();
        s.setHeight(std::max(s.height(), hoehe + m_zusatz));
        return s;
    }

private:
    QTreeWidget *m_baum;
    int m_zusatz;
};

enum Rolle { RolleArt = Qt::UserRole, RolleTurnier, RolleTag, RolleFlaeche };

// Turnierzeile der Navigation: Name (Spalte 0, mit Zustandszeichen), Kurzstand
// wie im Menü „Turnier öffnen“ (Spalte 1). Spalte 0 trägt in der ToolTip-Rolle
// den Suchtext des Filters; sie bleibt unangetastet.
void setzeNavigationsZeile(QTreeWidgetItem *item, const Veranstaltung &v, int i, bool turniertag)
{
    const Turnierzeile z = turnierzeile(v, i, turniertag);
    item->setText(0, turnierNavigationsTitel(v.turniere[static_cast<size_t>(i)], i));
    item->setIcon(0, zustandsSymbol(z.zustand));
    item->setText(1, z.rechts);
    item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
    item->setForeground(1, farbe(Farbrolle::Gedaempft));
    item->setToolTip(1, z.hinweis);
}

QTreeWidgetItem *eintrag(QTreeWidget *baum, QTreeWidgetItem *eltern, const QString &text, Seitenart a, int t)
{
    auto *i = eltern ? new QTreeWidgetItem(eltern, {text}) : new QTreeWidgetItem(baum, {text});
    i->setData(0, RolleArt, static_cast<int>(a));
    i->setData(0, RolleTurnier, t);
    return i;
}

QFont fett(const QTreeWidgetItem *i)
{
    QFont f = i->font(0);
    f.setBold(true);
    return f;
}

// Vom Filter ausgeblendet, selbst oder mit seiner Gruppe.
bool verdeckt(const QTreeWidgetItem *i) { return i->isHidden() || (i->parent() && i->parent()->isHidden()); }

// Stammdaten auf- oder zugeklappt: gemerkt je Betriebsart, nicht je Veranstaltung.
QString stammdatenSchluessel(bool turniertag)
{
    return turniertag ? QStringLiteral("seitenleiste/stammdatenTurniertag") : QStringLiteral("seitenleiste/stammdatenVorbereitung");
}

// Programmseitig auf- und zuklappen, ohne es als Wunsch des Nutzers zu merken.
void klappe(QTreeWidgetItem *i, bool offen)
{
    const QSignalBlocker b(i->treeWidget());
    i->setExpanded(offen);
}

} // namespace

// Navigation links: oben die Turniere, unten Starter und die Stammdaten.
Seitenleiste::Seitenleiste(const Veranstaltung &v, QObject *eltern) : QObject(eltern), m_v(v), m_leiste(new QWidget)
{
    m_leiste->setObjectName(QStringLiteral("navigationsleiste"));
    auto *leisteLayout = new QVBoxLayout(m_leiste);
    leisteLayout->setContentsMargins(0, 0, 0, 8);
    leisteLayout->setSpacing(0);
    // Kopf: Name der Veranstaltung (aktualisiereTitel), ohne Veranstaltung „Tanzturnier“.
    m_marke = new QLabel(Texte::tr("Tanzturnier"));
    m_marke->setObjectName(QStringLiteral("marke"));
    m_marke->setTextFormat(Qt::PlainText);
    m_marke->setWordWrap(true);
    leisteLayout->addWidget(m_marke);
    baueStammdaten();
    baueFilter(leisteLayout);
    baueTurniere(leisteLayout);
    baueOffeneListe(leisteLayout);
    baueOeffnenKnopf(leisteLayout);
}

QTreeWidget *Seitenleiste::richteBaumEin(const QString &name, QTreeWidget *b)
{
    b->setObjectName(name);
    b->setHeaderHidden(true);
    // Ohne Stylesheet (Systemstil zeichnet): Rahmen und Zeilenhöhe im Code.
    b->setFrameShape(QFrame::NoFrame);
    b->setItemDelegate(new Zeilenabstand(b));
    b->setIndentation(16);
    b->setFocusPolicy(Qt::NoFocus);
    b->setUniformRowHeights(true);
    connect(b, &QTreeWidget::currentItemChanged, this, [this, b](QTreeWidgetItem *aktuell) {
        if (aktuell && aktuell->flags().testFlag(Qt::ItemIsSelectable))
            baumGewaehlt(b);
    });
    // Klick auf einen Gruppenkopf: Die gezeigte Seite bleibt markiert.
    connect(b, &QTreeWidget::itemSelectionChanged, this, [this, b] {
        if (m_gewaehlt && m_gewaehlt->treeWidget() == b && b->selectedItems().isEmpty()) {
            const QSignalBlocker sperre(b);
            m_gewaehlt->setSelected(true);
        }
    });
    return b;
}

void Seitenleiste::baueStammdaten()
{
    m_navigation = richteBaumEin(QStringLiteral("navigation"), new Inhaltsliste<QTreeWidget>);
    m_navigation->setExpandsOnDoubleClick(false); // schon der einfache Klick klappt
    connect(m_navigation, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *i) {
        if (i->data(0, RolleArt).toInt() == static_cast<int>(Seitenart::Video))
            emit videoGewuenscht();
        else if (i->childCount() > 0)
            i->setExpanded(!i->isExpanded());
    });
    auto stammdatenGeklappt = [this](const QTreeWidgetItem *i) {
        QSettings().setValue(stammdatenSchluessel(istTurniertag(m_v)), i->isExpanded());
        passeHoeheAn();
        spiegele();
    };
    connect(m_navigation, &QTreeWidget::itemExpanded, this, stammdatenGeklappt);
    connect(m_navigation, &QTreeWidget::itemCollapsed, this, stammdatenGeklappt);
}

void Seitenleiste::baueFilter(QVBoxLayout *layout)
{
    m_turnierKopf = new QLabel(Texte::tr("TURNIERE"));
    m_turnierKopf->setObjectName(QStringLiteral("abschnitt"));
    layout->addWidget(m_turnierKopf);
    m_filter = new QLineEdit;
    m_filter->setObjectName(QStringLiteral("filter"));
    m_filter->setPlaceholderText(Texte::tr("Turniere filtern …"));
    m_filter->setClearButtonEnabled(true);
    layout->addWidget(m_filter);
    connect(m_filter, &QLineEdit::textChanged, this, &Seitenleiste::filtere);
    // Auswahl nach Tag und Fläche; nur sichtbar, wenn es mehr als einen Tag
    // bzw. mehr als eine Fläche gibt.
    auto *auswahlZeile = new QHBoxLayout;
    auswahlZeile->setContentsMargins(abstand::kKlein, abstand::kEng, abstand::kKlein, abstand::kKlein);
    auswahlZeile->setSpacing(abstand::kKlein);
    m_tagFilter = new QComboBox;
    m_tagFilter->setObjectName(QStringLiteral("tagfilter"));
    m_tagFilter->setToolTip(Texte::tr("Nur Turniere dieses Tages zeigen"));
    m_tagFilter->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_tagFilter->setMinimumContentsLength(6);
    m_flaechenFilter = new QComboBox;
    m_flaechenFilter->setObjectName(QStringLiteral("flaechenfilter"));
    m_flaechenFilter->setToolTip(Texte::tr("Nur Turniere auf dieser Fläche zeigen"));
    m_flaechenFilter->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_flaechenFilter->setMinimumContentsLength(6);
    auswahlZeile->addWidget(m_tagFilter, 1);
    auswahlZeile->addWidget(m_flaechenFilter, 1);
    layout->addLayout(auswahlZeile);
    connect(m_tagFilter, &QComboBox::currentIndexChanged, this, [this] {
        gruppiereNeu(); // der gewählte Tag gilt als aktueller Tag
        filtere();
    });
    connect(m_flaechenFilter, &QComboBox::currentIndexChanged, this, &Seitenleiste::filtere);
}

void Seitenleiste::baueTurniere(QVBoxLayout *layout)
{
    m_turnierNav = richteBaumEin(QStringLiteral("turniernavigation"), new QTreeWidget);
    m_turnierNav->setRootIsDecorated(true);
    // Spalte 0: Zustandszeichen und Turniername, Spalte 1: Kurzstand („VR: 36“).
    m_turnierNav->setColumnCount(2);
    m_turnierNav->header()->setStretchLastSection(false);
    m_turnierNav->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_turnierNav->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    // Reicht die Breite nicht (die Seite rechts hat eine Mindestbreite), bricht ein langer
    // Turniername in eine zweite Zeile um, statt mit „…“ abgeschnitten zu werden.
    m_turnierNav->setUniformRowHeights(false);
    m_turnierNav->setWordWrap(true);
    m_turnierNav->setTextElideMode(Qt::ElideNone);
    m_turnierNav->setItemDelegate(new Namensumbruch(m_turnierNav));
    connect(m_turnierNav->header(), &QHeaderView::sectionResized, m_turnierNav, [this](int spalte) {
        if (spalte == 0)
            QTimer::singleShot(0, m_turnierNav, [this] { m_turnierNav->doItemsLayout(); });
    });
    layout->addWidget(m_turnierNav, 1);
    auto gruppeGeklappt = [this](const QTreeWidgetItem *i) {
        if (i->parent())
            return;
        m_klappwunsch.insert(i->data(0, RolleTag).toString(), i->isExpanded());
        spiegele();
    };
    connect(m_turnierNav, &QTreeWidget::itemExpanded, this, gruppeGeklappt);
    connect(m_turnierNav, &QTreeWidget::itemExpanded, this, [this] { passeBreiteAn(); }, Qt::QueuedConnection);
    connect(m_turnierNav, &QTreeWidget::itemCollapsed, this, gruppeGeklappt);
    connect(m_turnierNav, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *i) {
        if (i->data(0, RolleArt).toInt() == static_cast<int>(Seitenart::Turnier))
            emit turnierGewuenscht(i->data(0, RolleTurnier).toInt());
    });
}

void Seitenleiste::baueOffeneListe(QVBoxLayout *layout)
{
    m_offenKopf = new QLabel(Texte::tr("GEÖFFNETE TURNIERFENSTER"));
    m_offenKopf->setObjectName(QStringLiteral("abschnitt"));
    layout->addWidget(m_offenKopf);
    m_offeneListe = new Inhaltsliste<QListWidget>;
    m_offeneListe->setObjectName(QStringLiteral("offene"));
    m_offeneListe->setFrameShape(QFrame::NoFrame);
    m_offeneListe->setItemDelegate(new Zeilenabstand(m_offeneListe, 6));
    m_offeneListe->setFocusPolicy(Qt::NoFocus);
    m_offeneListe->setToolTip(Texte::tr("Klick holt das Turnierfenster nach vorne"));
    layout->addWidget(m_offeneListe);
    layout->addSpacing(abstand::kKlein);
    layout->addWidget(m_navigation);
    connect(m_offeneListe, &QListWidget::itemClicked, this, [this](QListWidgetItem *i) { emit fensterGewuenscht(m_offeneListe->row(i)); });
}

void Seitenleiste::baueOeffnenKnopf(QVBoxLayout *layout)
{
    layout->addSpacing(abstand::kKlein);
    auto *knoepfe = new QHBoxLayout;
    knoepfe->setContentsMargins(8, 0, 8, 0);
    auto *oeffnen = new QPushButton(Texte::tr("Turnier öffnen"));
    oeffnen->setToolTip(Texte::tr("Turnier in einem eigenen Fenster öffnen (auch Doppelklick auf ein Turnier in der "
                           "Liste; ein einfacher Klick zeigt die Turnierdaten)"));
    auto *oeffnenMenue = new QMenu(oeffnen);
    connect(oeffnenMenue, &QMenu::aboutToShow, this, [this, oeffnenMenue] { fuelleOeffnenMenue(oeffnenMenue); });
    oeffnen->setMenu(oeffnenMenue);
    // B24: kein eigenes „+ Turnier“ mehr; neue Turniere über Menü Turnier → Neues Turnier
    // oder die Seite „Turniere der Veranstaltung“.
    knoepfe->addWidget(oeffnen, 1);
    layout->addLayout(knoepfe);
}

std::optional<Seitenleiste::Wahl> Seitenleiste::wahl() const
{
    if (!m_gewaehlt)
        return {};
    return Wahl{static_cast<Seitenart>(m_gewaehlt->data(0, RolleArt).toInt()), m_gewaehlt->data(0, RolleTurnier).toInt()};
}

int Seitenleiste::turnier() const
{
    const auto w = wahl();
    return w ? w->turnier : -1;
}

void Seitenleiste::baue(Seitenart art, int turnier, bool nutzer)
{
    if (fuelle(art, turnier)->isHidden() && nutzer) {
        hebeFilterAuf();
        fuelle(art, turnier);
    }
    if (nutzer && m_gewaehlt->treeWidget() == m_turnierNav)
        m_turnierNav->scrollToItem(m_gewaehlt);
    meldeWahl();
}

void Seitenleiste::zeigeTurnierzeile(int turnier)
{
    const QTreeWidgetItem *zeile = nullptr;
    for (QTreeWidgetItemIterator it(m_turnierNav); *it; ++it)
        if ((*it)->data(0, RolleTurnier).toInt() == turnier) {
            zeile = *it;
            break;
        }
    if (zeile && verdeckt(zeile))
        hebeFilterAuf();
}

void Seitenleiste::waehle(Seitenart art, int turnier)
{
    for (QTreeWidget *baum : {m_navigation, m_turnierNav}) {
        for (QTreeWidgetItemIterator it(baum); *it; ++it) {
            if ((*it)->data(0, RolleArt).toInt() != static_cast<int>(art)
                || (art == Seitenart::Turnier && (*it)->data(0, RolleTurnier).toInt() != turnier))
                continue;
            if (verdeckt(*it)) {
                hebeFilterAuf(); // gefiltert: Filter aufheben, damit die Auswahl sichtbar ist
                waehle(art, turnier); // die Liste kann neu gruppiert sein
                return;
            }
            if ((*it)->parent())
                klappe((*it)->parent(), true);
            passeHoeheAn();
            baum->setCurrentItem(*it);
            baumGewaehlt(baum); // auch wenn die Seite schon gewählt war: neu laden
            return;
        }
    }
}

void Seitenleiste::baumGewaehlt(QTreeWidget *baum)
{
    QTreeWidget *andere = baum == m_navigation ? m_turnierNav : m_navigation;
    m_gewaehlt = baum->currentItem();
    {
        const QSignalBlocker b(andere);
        andere->setCurrentItem(nullptr);
        andere->clearSelection();
    }
    meldeWahl();
}

void Seitenleiste::meldeWahl()
{
    spiegele();
    if (const auto w = wahl())
        emit seiteGewaehlt(w->art, w->turnier);
}

void Seitenleiste::neueVeranstaltung() { m_klappwunsch.clear(); }

void Seitenleiste::rolleNachOben() { m_turnierNav->verticalScrollBar()->setValue(0); }

void Seitenleiste::setzeKopf(const QString &name)
{
    m_marke->setText(name.isEmpty() ? Texte::tr("Tanzturnier") : name);
    m_marke->setToolTip(name.isEmpty() ? QString() : Texte::tr("Veranstaltung: %1").arg(name));
}

// Füllt beide Bäume und wählt den Eintrag, ohne die Seite zu wechseln.
// turnier: Index des Turniers.
QTreeWidgetItem *Seitenleiste::fuelle(Seitenart art, int turnier)
{
    const QSignalBlocker b1(m_navigation);
    const QSignalBlocker b2(m_turnierNav);
    const int rollstand = m_turnierNav->verticalScrollBar()->value();
    m_stammdaten = nullptr;
    m_gewaehlt = nullptr;
    m_navigation->clear();
    m_turnierNav->clear();
    QTreeWidgetItem *auswahl = fuelleStammdaten(art, fuelleSeiten(art));
    fuelleFilter();
    if (QTreeWidgetItem *zeile = fuelleTurniere(art, turnier))
        auswahl = zeile;
    QTreeWidget *auswahlBaum = auswahl->treeWidget();
    filtere();
    auswahlBaum->setCurrentItem(auswahl);
    (auswahlBaum == m_navigation ? m_turnierNav : m_navigation)->setCurrentItem(nullptr);
    m_gewaehlt = auswahl;
    auswahl->setSelected(true);
    if (auswahlBaum == m_turnierNav && !auswahl->isHidden())
        auswahl->parent()->setExpanded(true);
    m_turnierNav->doItemsLayout();
    m_turnierNav->verticalScrollBar()->setValue(rollstand);
    passeBreiteAn();
    return auswahl;
}

// Einträge über den Stammdaten; liefert den gewählten oder nullptr.
QTreeWidgetItem *Seitenleiste::fuelleSeiten(Seitenart art)
{
    QTreeWidgetItem *auswahl = nullptr;
    auto *ue = eintrag(m_navigation, nullptr, Texte::tr("Übersicht"), Seitenart::Uebersicht, -1);
    if (art == Seitenart::Uebersicht)
        auswahl = ue;
    if (auto *zp = eintrag(m_navigation, nullptr, Texte::tr("Zeitplan"), Seitenart::Zeitplan, -1); art == Seitenart::Zeitplan)
        auswahl = zp;
    // Öffnet ein eigenes Fenster: nicht wählbar, die gezeigte Seite bleibt markiert.
    auto *video = eintrag(m_navigation, nullptr, Texte::tr("Videoausgabe"), Seitenart::Video, -1);
    video->setFlags(video->flags() & ~Qt::ItemIsSelectable);
    video->setToolTip(0, Texte::tr("Einblendungen für Livestream und Saalbild in eigenem Fenster steuern"));
    if (auto *pp = eintrag(m_navigation, nullptr, Texte::tr("Personalplanung"), Seitenart::Personalplan, -1); art == Seitenart::Personalplan)
        auswahl = pp;
    auto *st = eintrag(m_navigation, nullptr, Texte::tr("Starter"), Seitenart::Starter, -1);
    if (art == Seitenart::Starter)
        auswahl = st;
    return auswahl;
}

QTreeWidgetItem *Seitenleiste::fuelleStammdaten(Seitenart art, QTreeWidgetItem *auswahl)
{
    m_stammdaten = new QTreeWidgetItem(m_navigation, {Texte::tr("Stammdaten")});
    m_stammdaten->setData(0, RolleArt, -1);
    m_stammdaten->setData(0, RolleTurnier, -1);
    m_stammdaten->setFlags(m_stammdaten->flags() & ~Qt::ItemIsSelectable);
    m_stammdaten->setFont(0, fett(m_stammdaten));
    m_stammdaten->setToolTip(0, Texte::tr("Vor der Veranstaltung gepflegte Daten auf- oder zuklappen"));
    const std::pair<Seitenart, QString> stammdaten[] = {{Seitenart::Veranstaltung, Texte::tr("Veranstaltung")},
                                                        {Seitenart::Turniere, Texte::tr("Turniere")},
                                                        {Seitenart::Flaechen, Texte::tr("Flächen")},
                                                        {Seitenart::Wertungsrichter, Texte::tr("Wertungsrichter")},
                                                        {Seitenart::Offizielle, Texte::tr("Turnierleitung")},
                                                        {Seitenart::Panels, Texte::tr("Wertungspanels")}};
    for (const auto &[ea, text] : stammdaten) {
        auto *e = eintrag(m_navigation, m_stammdaten, text, ea, -1);
        if (art == ea || (!auswahl && ea == Seitenart::Veranstaltung))
            auswahl = e;
    }
    // Am Turniertag zu: Dann geht es um die Turniere.
    const bool turniertag = istTurniertag(m_v);
    m_stammdaten->setExpanded(QSettings().value(stammdatenSchluessel(turniertag), !turniertag).toBool()
                              || auswahl->parent() == m_stammdaten); // gewählte Seite nicht verstecken
    passeHoeheAn();
    return auswahl;
}

// Gruppen mit ihren Turnieren; liefert das gewählte oder nullptr.
QTreeWidgetItem *Seitenleiste::fuelleTurniere(Seitenart art, int turnier)
{
    m_gruppen = aktuelleGruppen();
    const bool turniertag = istTurniertag(m_v);
    QTreeWidgetItem *auswahl = nullptr;
    for (const Turniergruppe &g : m_gruppen) {
        const QString schluessel = QString::fromStdString(g.schluessel);
        auto *gruppe = new QTreeWidgetItem(m_turnierNav); // Text setzt filtere()
        gruppe->setFirstColumnSpanned(true);
        gruppe->setData(0, RolleArt, -1);
        gruppe->setData(0, RolleTurnier, -1);
        gruppe->setData(0, RolleTag, schluessel);
        gruppe->setFlags(gruppe->flags() & ~Qt::ItemIsSelectable);
        gruppe->setFont(0, fett(gruppe));
        if (const QDate d = QDate::fromString(schluessel, Qt::ISODate); d.isValid())
            gruppe->setToolTip(0, Texte::tr("Turniere am %1").arg(anzeigeLocale().toString(d, datumsmuster(QStringLiteral("dddd, dd.MM.yyyy")))));
        for (int i : g.turniere) {
            const Turnier &tu = m_v.turniere[static_cast<size_t>(i)];
            auto *t = eintrag(m_turnierNav, gruppe, turnierNavigationsTitel(tu, i), Seitenart::Turnier, i);
            setzeNavigationsZeile(t, m_v, i, turniertag);
            t->setData(0, RolleFlaeche, tu.flaecheId);
            t->setData(0, RolleTag, QString::fromStdString(tu.datum));
            t->setData(0, Qt::ToolTipRole, turnierSuchtext(tu, i).simplified());
            if (art == Seitenart::Turnier && turnier == i)
                auswahl = t;
        }
    }
    return auswahl;
}

std::vector<Turniergruppe> Seitenleiste::aktuelleGruppen() const
{
    const QString tag = m_tagFilter->currentIndex() > 0 ? m_tagFilter->currentData().toString()
                                                        : turnierdatum().toString(Qt::ISODate);
    return turniergruppen(m_v, tag.toStdString());
}

void Seitenleiste::gruppiereNeu()
{
    if (aktuelleGruppen() == m_gruppen)
        return;
    const Wahl w = wahl().value_or(Wahl{Seitenart::Uebersicht, -1});
    fuelle(w.art, w.turnier);
}

void Seitenleiste::aktualisiereZeilen()
{
    const bool turniertag = istTurniertag(m_v);
    for (QTreeWidgetItemIterator it(m_turnierNav); *it; ++it) {
        const int t = (*it)->data(0, RolleTurnier).toInt();
        if (t >= 0 && t < static_cast<int>(m_v.turniere.size()))
            setzeNavigationsZeile(*it, m_v, t, turniertag);
    }
}

void Seitenleiste::setzeOffeneFenster(const QList<OffenesFenster> &fenster)
{
    m_offeneListe->clear();
    for (const OffenesFenster &f : fenster) {
        auto *i = new QListWidgetItem(f.titel, m_offeneListe);
        i->setToolTip(f.stand);
        // B24: Zustandszeichen wie in der Navigation.
        if (f.turnier >= 0 && f.turnier < static_cast<int>(m_v.turniere.size()))
            i->setIcon(zustandsSymbol(anzeigestand(m_v, m_v.turniere[static_cast<size_t>(f.turnier)]).zustand));
    }
    const int zeile = std::max(m_offeneListe->sizeHintForRow(0), 22);
    static_cast<Inhaltsliste<QListWidget> *>(m_offeneListe)->setzeInhalt(std::min<int>(static_cast<int>(fenster.size()), 5), zeile, 6);
    m_offeneListe->setVisible(!fenster.isEmpty());
    m_offenKopf->setVisible(!fenster.isEmpty());
    spiegele();
}

void Seitenleiste::fuelleOeffnenMenue(QMenu *menue)
{
    menue->clear();
    if (m_v.turniere.empty()) {
        menue->addAction(Texte::tr("Noch keine Turniere"))->setEnabled(false);
        return;
    }
    for (const auto &[tag, indizes] : turniereNachTagen(m_v)) {
        const QDate d = QDate::fromString(QString::fromStdString(tag), Qt::ISODate);
        int fertig = 0;
        for (int i : indizes)
            fertig += anzeigestand(m_v, m_v.turniere[static_cast<size_t>(i)]).zustand == Turnierzustand::Abgeschlossen;
        QAction *kopf = menue->addAction(
            Texte::tr("%1  (%2 von %3 erledigt)")
                .arg(d.isValid() ? QLocale().toString(d, datumsmuster(QStringLiteral("dddd, dd.MM.yyyy"))) : Texte::tr("Ohne Datum"))
                .arg(fertig)
                .arg(indizes.size()));
        QFont fett = kopf->font();
        fett.setBold(true);
        kopf->setFont(fett);
        kopf->setEnabled(false);
        for (int i : indizes) {
            const Turnier &t = m_v.turniere[static_cast<size_t>(i)];
            const Turnierstand st = anzeigestand(m_v, t);
            QString text = QStringLiteral("%1   %2").arg(zustandsZeichen(st.zustand), turnierNavigationsTitel(t, i));
            if (!t.uhrzeit.empty())
                text = QString::fromStdString(t.uhrzeit) + QStringLiteral("   ") + text;
            if (!st.kurz.empty())
                text += QStringLiteral("   —  ") + anzeigeKurzstand(st.kurz);
            menue->addAction(text, this, [this, i] { emit turnierGewuenscht(i); });
        }
        menue->addSeparator();
    }
}

// Untere Liste: so hoch wie ihr sichtbarer Inhalt, gerollt wird nur in niedrigen Fenstern.
void Seitenleiste::passeHoeheAn()
{
    int zeilen = m_navigation->topLevelItemCount();
    if (m_stammdaten && m_stammdaten->isExpanded())
        zeilen += m_stammdaten->childCount();
    const int zeile = std::max(m_navigation->sizeHintForRow(0), 24);
    static_cast<Inhaltsliste<QTreeWidget> *>(m_navigation)->setzeInhalt(zeilen, zeile, 2 * m_navigation->frameWidth() + 4);
}

// Die Liste zeigt Turniernamen ungekürzt: Die Seitenleiste wächst auf die Breite des längsten
// sichtbaren Namens samt Kurzstand, höchstens auf gut ein Drittel des Fensters. Sie wird hier
// nie schmaler, damit eine von Hand gezogene Breite bleibt.
void Seitenleiste::passeBreiteAn()
{
    if (!m_teiler || m_teiler->count() < 2)
        return;
    const QWidget *leiste = m_teiler->widget(0);
    const int rand = leiste->width() - m_turnierNav->viewport()->width();
    const QAbstractItemView *sicht = m_turnierNav; // sizeHintForColumn ist am Baum geschützt
    // Der Hinweis des Baums rechnet nur schon ausgelegte Zeilen; die Namen selbst zählen deshalb mit.
    int namen = sicht->sizeHintForColumn(0);
    for (QTreeWidgetItemIterator it(m_turnierNav); *it; ++it) {
        const QTreeWidgetItem *z = *it;
        int tiefe = 1;
        bool sichtbar = !z->isHidden();
        for (const QTreeWidgetItem *e = z->parent(); e && sichtbar; e = e->parent(), ++tiefe)
            sichtbar = !e->isHidden() && e->isExpanded();
        if (!sichtbar)
            continue;
        const QFontMetrics fm(z->data(0, Qt::FontRole).isValid() ? z->font(0) : m_turnierNav->font());
        namen = std::max(namen, tiefe * m_turnierNav->indentation() + m_turnierNav->iconSize().width() + 14
                                    + fm.horizontalAdvance(z->text(0)));
    }
    const int bedarf = namen + sicht->sizeHintForColumn(1) + std::max(rand, 0) + 6;
    const int grenze = std::max(260, m_teiler->width() * 38 / 100);
    const int ziel = std::min(bedarf, grenze);
    QList<int> g = m_teiler->sizes();
    if (g.size() < 2 || ziel <= g[0])
        return;
    g[1] = std::max(g[1] - (ziel - g[0]), 1);
    g[0] = ziel;
    m_teiler->setSizes(g);
}

void Seitenleiste::fuelleFilter()
{
    // Bisherige Auswahl merken und nach dem Neuaufbau wieder setzen, solange es
    // den Tag bzw. die Fläche noch gibt.
    const QVariant tagVorher = m_tagFilter->currentData();
    const QVariant flaecheVorher = m_flaechenFilter->currentData();
    const QSignalBlocker b1(m_tagFilter);
    const QSignalBlocker b2(m_flaechenFilter);

    m_tagFilter->clear();
    m_tagFilter->addItem(Texte::tr("Alle Tage"), QString());
    for (const auto &[tag, indizes] : turniereNachTagen(m_v)) {
        // Jedes Turnier hat einen Tag (ergaenzeTurniertageAusTiteln).
        m_tagFilter->addItem(tagFilterText(tag), QString::fromStdString(tag));
    }
    const int tagIndex = tagVorher.isValid() ? m_tagFilter->findData(tagVorher) : -1;
    m_tagFilter->setCurrentIndex(std::max(tagIndex, 0));
    m_tagFilter->setVisible(m_tagFilter->count() > 2);

    m_flaechenFilter->clear();
    m_flaechenFilter->addItem(Texte::tr("Alle Flächen"), -1);
    const QSet<int> bekannt = flaechenIds(m_v);
    for (const Flaeche &fl : m_v.flaechen)
        m_flaechenFilter->addItem(flaechenFilterText(fl), fl.id);
    bool ohneFlaeche = false;
    for (const Turnier &t : m_v.turniere)
        ohneFlaeche = ohneFlaeche || !bekannt.contains(t.flaecheId);
    if (ohneFlaeche && !m_v.flaechen.empty())
        m_flaechenFilter->addItem(Texte::tr("Ohne Fläche"), 0);
    const int flaechenIndex = flaecheVorher.isValid() ? m_flaechenFilter->findData(flaecheVorher) : -1;
    m_flaechenFilter->setCurrentIndex(std::max(flaechenIndex, 0));
    m_flaechenFilter->setVisible(m_flaechenFilter->count() > 2);
}

Turnierfilter Seitenleiste::gewaehlterFilter() const
{
    Turnierfilter f;
    f.text = m_filter->text().trimmed();
    if (m_tagFilter->currentIndex() > 0)
        f.tag = m_tagFilter->currentData().toString();
    if (m_flaechenFilter->currentIndex() > 0)
        f.flaeche = m_flaechenFilter->currentData().toInt();
    f.bekannteFlaechen = flaechenIds(m_v);
    return f;
}

void Seitenleiste::hebeFilterAuf()
{
    {
        const QSignalBlocker b1(m_filter);
        const QSignalBlocker b2(m_tagFilter);
        const QSignalBlocker b3(m_flaechenFilter);
        m_filter->clear();
        m_tagFilter->setCurrentIndex(0);
        m_flaechenFilter->setCurrentIndex(0);
    }
    gruppiereNeu();
    filtere();
}

void Seitenleiste::filtere()
{
    const Turnierfilter filter = gewaehlterFilter();
    const QString tagWahl = filter.tag.value_or(QString());
    const bool teilweise = filter.aktiv();
    const bool turniertag = istTurniertag(m_v);
    int sichtbar = 0;
    int gesamt = 0;
    for (int i = 0; i < m_turnierNav->topLevelItemCount(); ++i) {
        QTreeWidgetItem *gruppe = m_turnierNav->topLevelItem(i);
        const QString schluessel = gruppe->data(0, RolleTag).toString();
        int gruppenSichtbar = 0;
        for (int j = 0; j < gruppe->childCount(); ++j) {
            QTreeWidgetItem *item = gruppe->child(j);
            const bool zeigen = filter.passt(item->data(0, RolleTag).toString(), item->data(0, RolleFlaeche).toInt(),
                                             item->data(0, Qt::ToolTipRole).toString());
            item->setHidden(!zeigen);
            gruppenSichtbar += zeigen ? 1 : 0;
        }
        gruppe->setHidden(gruppenSichtbar == 0);
        gruppe->setText(0, gruppenZeile(schluessel, gruppenSichtbar, gruppe->childCount(), teilweise));
        // Textsuche: Gruppen mit Treffern aufklappen. Sonst wie gewünscht; der
        // gewählte Tag und die Gruppe der gezeigten Seite sind offen.
        const bool auswahlHier = m_gewaehlt && m_gewaehlt->parent() == gruppe && !m_gewaehlt->isHidden();
        klappe(gruppe, !filter.text.isEmpty() ? gruppenSichtbar > 0
                                              : gruppeOffen(schluessel, m_klappwunsch, turniertag, static_cast<int>(m_gruppen.size()), static_cast<int>(m_v.turniere.size())) || auswahlHier
                                                    || (filter.tag && schluessel == tagWahl && !m_klappwunsch.contains(schluessel)));
        sichtbar += gruppenSichtbar;
        gesamt += gruppe->childCount();
    }
    m_turnierKopf->setText(turnierlistenKopf(sichtbar, gesamt, teilweise));
    m_filter->setVisible(gesamt > 1 || !filter.text.isEmpty());
    QStringList filterText;
    for (const QComboBox *box : {m_tagFilter, m_flaechenFilter})
        if (box->currentIndex() > 0)
            filterText << box->currentText();
    emit gefiltert(filter, filterText.join(QStringLiteral(", ")));
    spiegele();
}

void Seitenleiste::verbindeRahmen(NativRahmen *rahmen)
{
    m_rahmen = rahmen;
    connect(m_rahmen, &NativRahmen::gewaehlt, this, &Seitenleiste::waehleImRahmen);
    connect(m_rahmen, &NativRahmen::geoeffnet, this, [this](const QString &id) {
        if (id.startsWith(QLatin1String("turnier:")))
            emit turnierGewuenscht(id.section(QLatin1Char(':'), 1).toInt());
    });
    connect(m_rahmen, &NativRahmen::geklappt, this, &Seitenleiste::klappeImRahmen);
    connect(m_rahmen, &NativRahmen::gefiltert, this, [this](const QString &id, int index) {
        QComboBox *box = id == QLatin1String("tag") ? m_tagFilter : m_flaechenFilter;
        if (index >= 0 && index < box->count())
            box->setCurrentIndex(index);
    });
    connect(m_rahmen, &NativRahmen::gesucht, this, [this](const QString &text) { m_filter->setText(text); });
}

void Seitenleiste::waehleImRahmen(const QString &id)
{
    const QString art = id.section(QLatin1Char(':'), 0, 0);
    const int nr = id.section(QLatin1Char(':'), 1).toInt();
    if (art == QLatin1String("fenster")) {
        emit fensterGewuenscht(nr);
        spiegele(); // Auswahl der Leiste bleibt auf der Seite
        return;
    }
    if (art == QLatin1String("seite") && nr == static_cast<int>(Seitenart::Video)) {
        emit videoGewuenscht();
        spiegele(); // Auswahl der Leiste bleibt auf der Seite
        return;
    }
    QTreeWidget *baum = art == QLatin1String("turnier") ? m_turnierNav : m_navigation;
    const int rolle = art == QLatin1String("seite") ? RolleArt : RolleTurnier;
    for (QTreeWidgetItemIterator it(baum); *it; ++it) {
        const QVariant wert = (*it)->data(0, rolle);
        if (wert.isValid() && wert.toInt() == nr && (*it)->flags().testFlag(Qt::ItemIsSelectable)) {
            baum->setCurrentItem(*it); // löst den Seitenwechsel aus
            return;
        }
    }
}

void Seitenleiste::klappeImRahmen(const QString &id, bool offen)
{
    QTreeWidgetItem *gruppe = nullptr;
    if (id == QLatin1String("stammdaten")) {
        gruppe = m_stammdaten;
    } else {
        for (int i = 0; i < m_turnierNav->topLevelItemCount() && !gruppe; ++i)
            if (QStringLiteral("gruppe:") + m_turnierNav->topLevelItem(i)->data(0, RolleTag).toString() == id)
                gruppe = m_turnierNav->topLevelItem(i);
    }
    if (gruppe && gruppe->isExpanded() != offen)
        gruppe->setExpanded(offen); // merkt den Wunsch und spiegelt zurück
}

void Seitenleiste::spiegele()
{
    if (!m_rahmen || m_spiegelnGeplant)
        return;
    m_spiegelnGeplant = true;
    // Gesammelt: Neuaufbau, Filter und Auswahl ändern die Bäume in einem Zug.
    QTimer::singleShot(0, this, [this] {
        m_spiegelnGeplant = false;
        m_rahmen->setzeStand(seitenleistenstand(m_v, inhalt()));
    });
}

Leistenzeile Seitenleiste::leistenzeile(const QTreeWidgetItem *i) const
{
    return {.art = static_cast<Seitenart>(i->data(0, RolleArt).toInt()),
            .turnier = i->data(0, RolleTurnier).toInt(),
            .titel = i->text(0),
            .zusatz = i->text(1),
            .hinweis = i->toolTip(1),
            .gewaehlt = i == m_gewaehlt};
}

// Was die Qt-Bäume gerade zeigen, für den nativen Rahmen.
Leisteninhalt Seitenleiste::inhalt() const
{
    Leisteninhalt l;
    for (int g = 0; g < m_turnierNav->topLevelItemCount(); ++g) {
        const QTreeWidgetItem *gruppe = m_turnierNav->topLevelItem(g);
        Leistengruppe a{.schluessel = gruppe->data(0, RolleTag).toString(), .titel = gruppe->text(0), .offen = gruppe->isExpanded(), .zeilen = {}};
        for (int j = 0; j < gruppe->childCount(); ++j)
            if (!gruppe->child(j)->isHidden())
                a.zeilen << leistenzeile(gruppe->child(j));
        l.gruppen << a;
    }
    for (int i = 0; i < m_offeneListe->count(); ++i)
        l.fenster << m_offeneListe->item(i)->text();
    for (int i = 0; i < m_navigation->topLevelItemCount(); ++i)
        if (m_navigation->topLevelItem(i) != m_stammdaten)
            l.schnell << leistenzeile(m_navigation->topLevelItem(i));
    for (int i = 0; m_stammdaten && i < m_stammdaten->childCount(); ++i)
        l.stammdaten << leistenzeile(m_stammdaten->child(i));
    l.stammdatenOffen = m_stammdaten && m_stammdaten->isExpanded();
    const auto filter = [&l](const QString &id, const QString &titel, const QComboBox *box) {
        Leistenfilter f{.id = id, .titel = titel, .wahl = box->currentIndex(), .optionen = {}};
        for (int i = 0; i < box->count(); ++i)
            f.optionen << box->itemText(i);
        l.filter << f;
    };
    filter(QStringLiteral("tag"), Texte::tr("Tag"), m_tagFilter);
    filter(QStringLiteral("flaeche"), Texte::tr("Fläche"), m_flaechenFilter);
    return l;
}

} // namespace tz
