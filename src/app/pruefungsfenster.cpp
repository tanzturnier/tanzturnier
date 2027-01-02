#include "pruefungsfenster.h"

#include "anzeigenamen.h"
#include "gestaltung.h"
#include "personalplanseite.h" // lizenzquellen()
#include "seiten.h"            // anzeigeTitel()
#include "starterbezeichnung.h"
#include "systemfarben.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QGuiApplication>
#include <QHeaderView>
#include <QLabel>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyledItemDelegate>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {

constexpr int kRolleBefund = Qt::UserRole + 1; // Index in befunde

QString qs(const std::string &s) { return QString::fromStdString(s); }

QString fehlerzahl(int n) { return n == 1 ? Pruefungsfenster::tr("1 Fehler") : Pruefungsfenster::tr("%1 Fehler").arg(n); }
QString hinweiszahl(int n) { return n == 1 ? Pruefungsfenster::tr("1 Hinweis") : Pruefungsfenster::tr("%1 Hinweise").arg(n); }
QString turnierzahl(int n) { return n == 1 ? Pruefungsfenster::tr("1 Turnier") : Pruefungsfenster::tr("%1 Turniere").arg(n); }

QString zahlen(int fehler, int hinweise)
{
    return fehler == 0     ? hinweiszahl(hinweise)
           : hinweise == 0 ? fehlerzahl(fehler)
                           : Pruefungsfenster::tr("%1, %2").arg(fehlerzahl(fehler), hinweiszahl(hinweise));
}

QString stellenname(Pruefstelle s)
{
    switch (s) {
    case Pruefstelle::Veranstaltung: return Pruefungsfenster::tr("Veranstaltung");
    case Pruefstelle::Turnierdaten: return Pruefungsfenster::tr("Turnier, Allgemein");
    case Pruefstelle::Wertungsrichter: return Pruefungsfenster::tr("Turnier, Wertungsrichter");
    case Pruefstelle::Turnierleitung: return Pruefungsfenster::tr("Turnier, Turnierleitung");
    case Pruefstelle::Startgeld: return Pruefungsfenster::tr("Turnier, Startgeld");
    case Pruefstelle::Startliste: return Pruefungsfenster::tr("Startliste");
    case Pruefstelle::Turnierfenster: return Pruefungsfenster::tr("Turnierfenster, Prüfung");
    case Pruefstelle::Starter: return Pruefungsfenster::tr("Starter");
    case Pruefstelle::Zeitplan: return Pruefungsfenster::tr("Zeitplan");
    case Pruefstelle::Personalplanung: return Pruefungsfenster::tr("Personalplanung");
    }
    return {};
}

QString meldungszahl(int n) { return n == 1 ? Pruefungsfenster::tr("1 Meldung") : Pruefungsfenster::tr("%1 Meldungen").arg(n); }
QString einsatzzahl(int n) { return n == 1 ? Pruefungsfenster::tr("1 Einsatz") : Pruefungsfenster::tr("%1 Einsätze").arg(n); }
QString blockzahl(int n) { return n == 1 ? Pruefungsfenster::tr("1 Block") : Pruefungsfenster::tr("%1 Blöcke").arg(n); }

struct Bereichstext {
    QString name, umfang;
};

Bereichstext bereichstext(Pruefbereich b, int n)
{
    using F = Pruefungsfenster;
    switch (b) {
    case Pruefbereich::Termin: return {F::tr("Datum, Uhrzeit, Fläche und Turniernummer"), turnierzahl(n)};
    case Pruefbereich::Starter: return {F::tr("Solo, Paar oder Team; doppelte Meldungen; Startnummern"), meldungszahl(n)};
    case Pruefbereich::Regelwerk: return {F::tr("Startgruppe, Klasse, Tänze und Ablauf nach dem Regelwerk"), turnierzahl(n)};
    case Pruefbereich::Zulassung: return {F::tr("Klasse laut Startbuch, Doppelstart, Aufstellung der Teams"), meldungszahl(n)};
    case Pruefbereich::Gericht: return {F::tr("Wertungsgericht und Turnierleitung vollständig und regelgerecht"), turnierzahl(n)};
    case Pruefbereich::Einsaetze: return {F::tr("Lizenz, Verfügbarkeit und gleichzeitige Einsätze"), einsatzzahl(n)};
    case Pruefbereich::Zeitplan: return {F::tr("Zeitplan: Reihenfolge, Pausen, Überschneidungen, fehlende Turniere"), blockzahl(n)};
    case Pruefbereich::Startgeld: return {F::tr("Startgeld eingetragen"), turnierzahl(n)};
    }
    return {};
}

// QTreeView misst Zeilen, als hätten sie beliebig viel Breite; umbrochener Text wäre abgeschnitten.
class Umbruchhoehe : public QStyledItemDelegate {
public:
    explicit Umbruchhoehe(QTreeWidget *w) : QStyledItemDelegate(w), m_w(w) {}
    QSize sizeHint(const QStyleOptionViewItem &o, const QModelIndex &i) const override
    {
        QSize g = QStyledItemDelegate::sizeHint(o, i);
        int tiefe = m_w->rootIsDecorated() ? 1 : 0;
        for (QModelIndex p = i.parent(); p.isValid(); p = p.parent())
            ++tiefe;
        const int rand = 2 * (m_w->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, m_w) + 1) + 8;
        const int breite = m_w->columnWidth(0) - tiefe * m_w->indentation() - rand;
        QStyleOptionViewItem x = o;
        initStyleOption(&x, i);
        if (breite > 0)
            g.setHeight(std::max(g.height(), x.fontMetrics.boundingRect(0, 0, breite, 10000, Qt::TextWordWrap, x.text).height() + 4));
        return g;
    }

private:
    QTreeWidget *m_w;
};

} // namespace

Pruefungsfenster::Pruefungsfenster(const Veranstaltung &v, QWidget *eltern) : QDialog(eltern), m_v(v), m_quellen(lizenzquellen(v))
{
    setObjectName(QStringLiteral("pruefungsfenster"));
    setWindowTitle(tr("Veranstaltung prüfen"));
    auto *l = new QVBoxLayout(this);
    m_stand = new QLabel(this);
    m_stand->setWordWrap(true);
    m_stand->setTextFormat(Qt::PlainText);
    l->addWidget(m_stand);
    m_auslassung = new QLabel(this);
    m_auslassung->setWordWrap(true);
    setzeTextrolle(m_auslassung, Farbrolle::Gedaempft);
    l->addWidget(m_auslassung);
    m_mitHinweisen = new QCheckBox(tr("Auch Hinweise zeigen"), this);
    m_mitHinweisen->setChecked(true);
    m_mitHinweisen->setToolTip(tr("Hinweise können richtig sein, zum Beispiel bei einer Genehmigung. Fehler verhindern den Start oder widersprechen sich."));
    connect(m_mitHinweisen, &QCheckBox::toggled, this, &Pruefungsfenster::fuelleBefunde);
    l->addWidget(m_mitHinweisen);

    auto *teiler = new QSplitter(Qt::Vertical, this);
    m_befunde = new QTreeWidget(teiler);
    m_befunde->setHeaderLabels({tr("Befund"), tr("Art"), tr("Zu ändern unter")});
    m_befunde->setAccessibleName(tr("Befunde nach Turnier"));
    m_befunde->setWordWrap(true);
    m_befunde->header()->setStretchLastSection(false);
    m_befunde->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_befunde->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_befunde->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_umfang = new QTreeWidget(teiler);
    m_umfang->setHeaderLabels({tr("Geprüft wurde"), tr("Umfang"), tr("Ergebnis")});
    m_umfang->setAccessibleName(tr("Umfang der Prüfung"));
    m_umfang->setRootIsDecorated(false);
    m_umfang->setSelectionMode(QAbstractItemView::NoSelection);
    m_umfang->setWordWrap(true);
    m_umfang->header()->setStretchLastSection(false);
    m_umfang->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_umfang->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_umfang->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    teiler->setStretchFactor(0, 3);
    teiler->setStretchFactor(1, 2);
    teiler->setChildrenCollapsible(false);
    teiler->setSizes({380, 250});
    // Umbrochene Zeilen brauchen nach jeder Breitenänderung neue Höhen.
    for (QTreeWidget *w : {m_befunde, m_umfang}) {
        w->setItemDelegateForColumn(0, new Umbruchhoehe(w));
        connect(w->header(), &QHeaderView::sectionResized, w, [w](int spalte) {
            if (spalte == 0)
                QMetaObject::invokeMethod(w, [w] { w->doItemsLayout(); }, Qt::QueuedConnection);
        });
    }
    l->addWidget(teiler, 1);

    auto *hilfe = new QLabel(tr("Eine Zeile anklicken öffnet die Stelle; geändert wird nur von Hand. Nicht geprüft werden das Alter der Starter "
                                "(Geburtsdaten liegen nicht vor), Verwandtschaft im Wertungsgericht und ohne Zeitplan, ob zwei Turniere auf "
                                "derselben Fläche zusammenstoßen."),
                             this);
    hilfe->setWordWrap(true);
    setzeTextrolle(hilfe, Farbrolle::Gedaempft);
    l->addWidget(hilfe);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::close);
    l->addWidget(knoepfe);

    // Maus und Eingabetaste; itemActivated allein käme auf manchen Systemen erst beim Doppelklick.
    connect(m_befunde, &QTreeWidget::itemClicked, this, &Pruefungsfenster::springe);
    connect(m_befunde, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *i) {
        if (!(QGuiApplication::mouseButtons() & Qt::LeftButton))
            springe(i);
    });
    m_takt.setSingleShot(true);
    m_takt.setInterval(500);
    connect(&m_takt, &QTimer::timeout, this, [this] {
        if (isVisible())
            pruefe();
    });
    resize(940, 680);
}

void Pruefungsfenster::nachziehen()
{
    if (isVisible())
        m_takt.start();
}

void Pruefungsfenster::pruefe()
{
    m_takt.stop();
    m_ergebnis = pruefeVeranstaltung(m_v, m_quellen);
    zeige();
}

void Pruefungsfenster::zeige()
{
    const Veranstaltungspruefung &e = m_ergebnis;
    const int fehler = e.fehler(), hinweise = e.hinweise();
    QStringList ausgelassen;
    if (e.begonnen > 0)
        ausgelassen << tr("%1 schon begonnen oder beendet").arg(turnierzahl(e.begonnen));
    if (e.ausgefallen > 0)
        ausgelassen << tr("%1 ausgefallen").arg(turnierzahl(e.ausgefallen));
    m_auslassung->setText(tr("Nicht geprüft: %1.").arg(ausgelassen.join(QStringLiteral(", "))));
    m_auslassung->setVisible(!ausgelassen.isEmpty());
    if (e.turniere == 0) {
        m_stand->setText(m_v.turniere.empty() ? tr("Noch keine Turniere angelegt, es gibt nichts zu prüfen.")
                                              : tr("Kein Turnier steht mehr bevor, es gibt nichts zu prüfen."));
        setzeTextrolle(m_stand, Farbrolle::Gedaempft, true);
    } else if (fehler + hinweise == 0) {
        m_stand->setText(tr("Nichts gefunden. Geprüft: %1.").arg(turnierzahl(e.turniere)));
        setzeTextrolle(m_stand, Farbrolle::Erfolg, true);
    } else {
        m_stand->setText(tr("%1. Geprüft: %2.").arg(zahlen(fehler, hinweise), turnierzahl(e.turniere)));
        setzeTextrolle(m_stand, fehler > 0 ? Farbrolle::Fehler : Farbrolle::Wartet, true);
    }
    fuelleBefunde();
    fuelleUmfang();
}

// Zeile eines Turniers mit seinen Befunden `von` bis vor `bis`; nullptr = keiner zu zeigen.
QTreeWidgetItem *Pruefungsfenster::baueGruppe(int von, int bis) const
{
    const int id = m_ergebnis.befunde[static_cast<size_t>(von)].turnierId;
    int fehler = 0, hinweise = 0;
    const auto t = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [id](const Turnier &x) { return x.id == id; });
    const bool ganz = t == m_v.turniere.end();
    auto *gruppe = new QTreeWidgetItem({ganz ? tr("Ganze Veranstaltung") : anzeigeTitel(*t, static_cast<int>(t - m_v.turniere.begin()))});
    gruppe->setData(0, Qt::UserRole, id);
    for (int i = von; i < bis; ++i) {
        const Veranstaltungsbefund &b = m_ergebnis.befunde[static_cast<size_t>(i)];
        const bool istFehler = b.schwere == Befundschwere::Fehler;
        ++(istFehler ? fehler : hinweise);
        if (!istFehler && !m_mitHinweisen->isChecked())
            continue;
        QString text = kernText(b.text);
        if (!ganz)
            text = regelText(m_v, *t, text);
        if (!b.wer.empty())
            text = QStringLiteral("%1: %2").arg(kernText(b.wer), text);
        auto *z = new QTreeWidgetItem(gruppe, {text, istFehler ? tr("Fehler") : tr("Hinweis"), stellenname(b.stelle)});
        z->setData(0, kRolleBefund, i);
        z->setIcon(1, farbpunkt(istFehler ? Farbrolle::Fehler : Farbrolle::Wartet, !istFehler));
        z->setToolTip(0, text);
    }
    if (gruppe->childCount() == 0) {
        delete gruppe;
        return nullptr;
    }
    gruppe->setText(1, zahlen(fehler, hinweise));
    gruppe->setFlags(Qt::ItemIsEnabled);
    QFont f = gruppe->font(0);
    f.setBold(true);
    gruppe->setFont(0, f);
    return gruppe;
}

void Pruefungsfenster::fuelleBefunde()
{
    // Nach einer Änderung bleiben Zugeklapptes, Auswahl und Rollstand erhalten.
    QSet<int> zu;
    for (int i = 0; i < m_befunde->topLevelItemCount(); ++i)
        if (const QTreeWidgetItem *g = m_befunde->topLevelItem(i); !g->isExpanded() && g->childCount() > 0)
            zu.insert(g->data(0, Qt::UserRole).toInt());
    const int rollen = m_befunde->verticalScrollBar()->value();
    const QTreeWidgetItem *vorher = m_befunde->currentItem();
    const QString gewaehlt = vorher && vorher->parent() ? vorher->parent()->text(0) + vorher->text(0) : QString();

    const QSignalBlocker still(m_befunde);
    m_befunde->clear();
    const auto &l = m_ergebnis.befunde;
    const int n = static_cast<int>(l.size());
    QTreeWidgetItem *wieder = nullptr;
    for (int i = 0; i < n;) {
        const int von = i, id = l[static_cast<size_t>(i)].turnierId;
        while (i < n && l[static_cast<size_t>(i)].turnierId == id)
            ++i;
        QTreeWidgetItem *gruppe = baueGruppe(von, i);
        if (!gruppe)
            continue;
        m_befunde->addTopLevelItem(gruppe);
        gruppe->setExpanded(!zu.contains(id));
        for (int z = 0; z < gruppe->childCount() && !gewaehlt.isEmpty(); ++z)
            if (gruppe->text(0) + gruppe->child(z)->text(0) == gewaehlt)
                wieder = gruppe->child(z);
    }
    if (m_befunde->topLevelItemCount() == 0) {
        auto *leer = new QTreeWidgetItem(m_befunde, {m_ergebnis.turniere == 0 ? tr("Nichts zu prüfen")
                                                     : l.empty()              ? tr("Nichts gefunden")
                                                                              : tr("Keine Fehler, nur Hinweise")});
        leer->setFlags(Qt::ItemIsEnabled);
        leer->setForeground(0, farbe(Farbrolle::Gedaempft));
    }
    if (wieder)
        m_befunde->setCurrentItem(wieder);
    m_befunde->verticalScrollBar()->setValue(rollen);
}

void Pruefungsfenster::fuelleUmfang()
{
    m_umfang->clear();
    for (int i = 0; i < kPruefbereiche; ++i) {
        const auto b = static_cast<Pruefbereich>(i);
        const Bereichsumfang u = m_ergebnis.umfang.empty() ? Bereichsumfang{} : m_ergebnis.bereich(b);
        const Bereichstext text = bereichstext(b, u.geprueft);
        const bool gefunden = u.fehler + u.hinweise > 0;
        QString name = text.name;
        if (!u.nichtGeprueft.empty())
            name += QLatin1Char('\n') + tr("Nicht geprüft: %1").arg(kernText(u.nichtGeprueft));
        const QString ergebnis = gefunden          ? zahlen(u.fehler, u.hinweise)
                                 : u.geprueft == 0 ? tr("nicht geprüft")
                                                   : tr("nichts gefunden");
        auto *z = new QTreeWidgetItem(m_umfang, {name, u.geprueft > 0 ? text.umfang : QStringLiteral("–"), ergebnis});
        z->setFlags(Qt::ItemIsEnabled);
        if (gefunden || u.geprueft > 0)
            z->setIcon(2, farbpunkt(u.fehler > 0 ? Farbrolle::Fehler : gefunden ? Farbrolle::Wartet : Farbrolle::Erfolg, gefunden && u.fehler == 0));
        else
            z->setForeground(2, farbe(Farbrolle::Gedaempft));
    }
}

void Pruefungsfenster::springe(const QTreeWidgetItem *zeile)
{
    const QVariant nr = zeile ? zeile->data(0, kRolleBefund) : QVariant();
    if (!nr.isValid() || nr.toInt() >= static_cast<int>(m_ergebnis.befunde.size()))
        return;
    // Eine Kopie: Der Sprung kann eine Eingabe abschließen und damit neu prüfen.
    const Veranstaltungsbefund b = m_ergebnis.befunde[static_cast<size_t>(nr.toInt())];
    emit sprung(b);
}

} // namespace tz
