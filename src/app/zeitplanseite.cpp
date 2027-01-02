#include "zeitplanseite.h"

#include "tabellenaufbau.h"
#include "anzeigenamen.h"

#include "gestaltung.h"
#include "sprache.h"
#include "displaysdialog.h"
#include "kern/planoptimierung.h"
#include "kern/stammdaten.h"
#include "systemfarben.h"
#include "umbruchzeile.h"
#include "systemmeldung.h"
#include "zeitachse.h"
#include "zeitplanablage.h"
#include "zeitplanachse.h"
#include "zeitplanhinweise.h"
#include "zeitplanstand.h"
#include "zeitplanvorrat.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDate>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMimeData>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QUndoCommand>
#include <QUndoStack>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <set>

namespace tz {

using namespace planspalte;

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

constexpr int RolleId = Qt::UserRole;          // Positions-ID, 0 = Kopfzeile einer Fläche
constexpr int RolleFlaeche = Qt::UserRole + 1;
constexpr int RolleNutzlast = Qt::UserRole + 2; // Vorrat

const Plannamen &plannamen()
{
    static const Plannamen n{anzeigeTitel, paarName};
    return n;
}

Farbrolle rolle(Planton t)
{
    switch (t) {
    case Planton::Erfolg: return Farbrolle::Erfolg;
    case Planton::Wartet: return Farbrolle::Wartet;
    case Planton::Fehler: return Farbrolle::Fehler;
    case Planton::Gedaempft: break;
    }
    return Farbrolle::Gedaempft;
}
Farbrolle ernstrolle(int art) { return art == Planhinweis::Hart ? Farbrolle::Fehler : Farbrolle::Wartet; }

// Liste, aus der man auf die Zeitachse zieht; Blöcke von dort nimmt sie zurück.
class Vorratsliste final : public QTreeWidget {
public:
    explicit Vorratsliste(QWidget *eltern) : QTreeWidget(eltern)
    {
        setHeaderHidden(true);
        setDragEnabled(true);
        setAcceptDrops(true);
        setDragDropMode(QAbstractItemView::DragDrop);
        setDefaultDropAction(Qt::MoveAction);
    }
    std::function<void(const QList<int> &)> zurueck;

protected:
    QMimeData *mimeData(const QList<QTreeWidgetItem *> &l) const override
    {
        const QByteArray n = l.isEmpty() ? QByteArray() : l.first()->data(0, RolleNutzlast).toByteArray();
        if (n.isEmpty())
            return nullptr;
        auto *m = new QMimeData;
        m->setData(kZeitplanMime, n);
        return m;
    }
    void startDrag(Qt::DropActions) override { QTreeWidget::startDrag(Qt::MoveAction); }
    static bool ausPlan(const QMimeData *m) { return m->data(kZeitplanMime).startsWith("p:"); }
    void dragEnterEvent(QDragEnterEvent *e) override { e->setAccepted(ausPlan(e->mimeData())); }
    void dragMoveEvent(QDragMoveEvent *e) override { e->setAccepted(ausPlan(e->mimeData())); }
    void dropEvent(QDropEvent *e) override
    {
        if (!ausPlan(e->mimeData()))
            return;
        const QList<int> ids = idsAusNutzlast(e->mimeData()->data(kZeitplanMime));
        e->acceptProposedAction();
        QMetaObject::invokeMethod(this, [this, ids] { zurueck(ids); }, Qt::QueuedConnection);
    }
};

} // namespace

class Planbefehl final : public QUndoCommand {
public:
    Planbefehl(ZeitplanSeite *s, const QString &name, ZeitplanSeite::Planstand vorher, ZeitplanSeite::Planstand nachher)
        : QUndoCommand(name), m_seite(s), m_vorher(std::move(vorher)), m_nachher(std::move(nachher))
    {
    }
    void undo() override { m_seite->wendeAn(m_vorher); }
    void redo() override
    {
        if (!std::exchange(m_ersterLauf, false)) // beim Einfügen ist die Änderung schon geschehen
            m_seite->wendeAn(m_nachher);
    }

private:
    ZeitplanSeite *m_seite;
    ZeitplanSeite::Planstand m_vorher, m_nachher;
    bool m_ersterLauf = true;
};

ZeitplanSeite::ZeitplanSeite(Kontext &k, QWidget *eltern) : Seite(k, eltern)
{
    m_verlauf = new QUndoStack(this);
    auto *layout = new QVBoxLayout(this);
    // Die Tabulatortaste folgt der Reihenfolge, in der die Felder hier entstehen.
    layout->addLayout(erstelleKopf());
    erstelleTagesleiste();
    layout->addWidget(m_tage);
    layout->addLayout(erstelleBefehle());

    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    m_meldung->hide();
    layout->addWidget(m_meldung);

    layout->addWidget(erstelleAnsichten(), 1);

    verbindeKopf();
    verbindeTabelle();
    verbindeAchse();
    verbindeVorrat();
    connect(m_hinweise, &QTreeWidget::itemSelectionChanged, this, &ZeitplanSeite::hinweisGewaehlt);
    connect(m_vorschlag, &QPushButton::clicked, this, &ZeitplanSeite::uebernimmVorschlag);
    auto *takt = new QTimer(this);
    takt->setInterval(5000); // die Minute wechselt spätestens fünf Sekunden später
    connect(takt, &QTimer::timeout, this, &ZeitplanSeite::tick);
    takt->start();
    connect(Farbschema::instanz(), &Farbschema::geaendert, this, [this] {
        if (isVisible())
            aktualisiere();
    });
}

// --- Aufbau ------------------------------------------------------------------------

QLayout *ZeitplanSeite::erstelleKopf()
{
    auto *kopf = new QHBoxLayout;
    kopf->addWidget(ueberschrift(tr("Zeitplan")));
    kopf->addSpacing(abstand::kMittel);
    m_stand = new QLabel(this);
    m_stand->setObjectName(QStringLiteral("zeitplanStand"));
    kopf->addWidget(m_stand, 1);
    m_regeln = knopf(tr("Regeln prüfen"), this);
    m_regeln->setObjectName(QStringLiteral("zeitplanRegeln"));
    m_regeln->setToolTip(tr("Pausen, Umziehpausen, Schutzzeiten und eingetragene Uhrzeiten. Geprüft wird nach jeder Änderung von selbst."));
    connect(m_regeln, &QPushButton::clicked, this, &ZeitplanSeite::zeigeRegeln);
    kopf->addWidget(m_regeln);
    m_drucken = knopf(tr("Drucken …"), this);
    setzeDrucksymbol(m_drucken);
    m_veroeffentlichen = knopf(tr("Veröffentlichen …"), this);
    m_veroeffentlichen->setToolTip(tr("Die geplanten Zeiten festschreiben. An ihnen wird am Turniertag die Verspätung gemessen."));
    m_displays = knopf(tr("Displays …"), this);
    m_displays->setToolTip(tr("Adressen der Zeitplan-Displays im Saal, Hinweistexte, Logo und Sponsoren"));
    connect(m_displays, &QPushButton::clicked, this, &ZeitplanSeite::zeigeDisplays);
    kopf->addWidget(m_displays);
    auto *online = knopf(tr("Online-Tool …"), this);
    online->setToolTip(tr("Den veröffentlichten Zeitplan ins Internet übertragen"));
    connect(online, &QPushButton::clicked, this, [this] {
        if (!gesperrt() && m_k.onlineTool)
            m_k.onlineTool();
    });
    kopf->addWidget(online);
    kopf->addWidget(m_drucken);
    kopf->addWidget(m_veroeffentlichen);
    return kopf;
}

void ZeitplanSeite::erstelleTagesleiste()
{
    m_tage = new QTabBar(this);
    m_tage->setAccessibleName(tr("Tag"));
    m_tage->setExpanding(false);
    m_tage->setDrawBase(false);
    m_tage->setAcceptDrops(true);
    m_tage->setChangeCurrentOnDrag(true); // beim Ziehen über einen Tag wechselt die Ansicht dorthin
}

QAction *ZeitplanSeite::befehl(Umbruchzeile *zeile, const QString &text, const QString &hilfe, const QKeySequence &taste, const std::function<void()> &f,
                               bool mitAuswahl)
{
    auto *a = new QAction(text, this);
    a->setShortcut(taste);
    a->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    a->setToolTip(taste.isEmpty() ? hilfe : QStringLiteral("%1 (%2)").arg(hilfe, taste.toString(QKeySequence::NativeText)));
    connect(a, &QAction::triggered, this, f);
    addAction(a);
    auto *b = new QToolButton(this);
    b->setDefaultAction(a);
    b->setToolButtonStyle(Qt::ToolButtonTextOnly);
    zeile->addWidget(b);
    if (mitAuswahl)
        m_auswahlAktionen << a;
    return a;
}

// Befehle: Knöpfe und Tasten, alles auch ohne Maus.
QLayout *ZeitplanSeite::erstelleBefehle()
{
    auto *zeile = new Umbruchzeile; // 15 Knöpfe: auf schmalen Bildschirmen zweizeilig
    auto *zurueck = befehl(zeile, tr("Widerrufen"), tr("Letzte Änderung am Zeitplan zurücknehmen"), QKeySequence::Undo,
                           [this] { pruefeVerlauf(); m_verlauf->undo(); }, false);
    auto *vor = befehl(zeile, tr("Wiederholen"), tr("Zurückgenommene Änderung wiederholen"), QKeySequence::Redo,
                       [this] { pruefeVerlauf(); m_verlauf->redo(); }, false);
    connect(m_verlauf, &QUndoStack::canUndoChanged, zurueck, &QAction::setEnabled);
    connect(m_verlauf, &QUndoStack::canRedoChanged, vor, &QAction::setEnabled);
    zurueck->setEnabled(false);
    vor->setEnabled(false);
    zeile->addSpacing(abstand::kMittel);
    befehl(zeile, QStringLiteral("▲"), tr("Nach oben verschieben"), QKeySequence(Qt::ALT | Qt::Key_Up), [this] { verschiebeAuswahl(-1); }, true);
    befehl(zeile, QStringLiteral("▼"), tr("Nach unten verschieben"), QKeySequence(Qt::ALT | Qt::Key_Down), [this] { verschiebeAuswahl(1); }, true);
    befehl(zeile, QStringLiteral("◀"), tr("Auf die Fläche links verschieben"), QKeySequence(Qt::ALT | Qt::Key_Left), [this] { wechsleFlaeche(-1); }, true);
    befehl(zeile, QStringLiteral("▶"), tr("Auf die Fläche rechts verschieben"), QKeySequence(Qt::ALT | Qt::Key_Right), [this] { wechsleFlaeche(1); }, true);
    erstellePlanbefehle(zeile);
    zeile->addStretch();
    befehl(zeile, QStringLiteral("−"), tr("Zeitachse verkleinern"), {}, [this] { m_achse->zoome(1 / 1.25); }, false);
    befehl(zeile, QStringLiteral("+"), tr("Zeitachse vergrößern (auch Strg und Mausrad)"), {}, [this] { m_achse->zoome(1.25); }, false);
    return zeile;
}

void ZeitplanSeite::erstellePlanbefehle(Umbruchzeile *zeile)
{
    zeile->addSpacing(abstand::kMittel);
    befehl(zeile, tr("Bearbeiten …"), tr("Gruppen, Paare je Gruppe, Tänze, Dauer und „nicht vor“ der gewählten Position"), {},
           [this] { if (!m_auswahl.isEmpty()) bearbeite(m_auswahl.first()); }, true);
    befehl(zeile, tr("Aus dem Plan nehmen"), tr("Gewählte Positionen in den Vorrat zurücklegen"), QKeySequence::Delete,
           [this] { entferneAuswahl(); }, true);
    zeile->addSpacing(abstand::kMittel);
    m_start = befehl(zeile, tr("Start melden"), tr("Turniertag: Der gewählte Block hat gerade begonnen; der laufende Block der Fläche endet damit"), {},
                     [this] { if (m_auswahl.size() == 1) starte(m_auswahl.first()); }, false);
    m_ende = befehl(zeile, tr("Beendet"), tr("Turniertag: Der gewählte Block ist zu Ende, ohne dass schon der nächste beginnt"), {},
                    [this] { if (m_auswahl.size() == 1) beende(m_auswahl.first()); }, false);
    zeile->addSpacing(abstand::kMittel);
    befehl(zeile, tr("Zeitvorgaben …"), tr("Minuten je Tanz und Gruppe, Paare je Gruppe, Siegerehrung"), {}, [this] { bearbeiteVorgaben(0); }, false);
    m_optimieren = befehl(zeile, tr("Optimieren …"), tr("Den gezeigten Tag so umordnen, dass möglichst wenig Leerlauf bleibt. Eingetragene Uhrzeiten und Pausen gelten weiter."), {},
                          [this] { optimiere(); }, false);
}

// Links Tabelle über Vorrat und Hinweisen, rechts die Zeitachse.
QWidget *ZeitplanSeite::erstelleAnsichten()
{
    auto *teiler = new QSplitter(Qt::Horizontal, this);
    teiler->setChildrenCollapsible(false);
    auto *links = new QSplitter(Qt::Vertical, teiler);
    links->setChildrenCollapsible(false);
    erstelleTabelle(links);
    m_unten = new QTabWidget(links);
    m_unten->addTab(erstelleVorratsseite(), QString());
    m_unten->addTab(erstelleHinweisseite(), QString());
    links->addWidget(m_tabelle);
    links->addWidget(m_unten);
    links->setSizes({420, 230});

    auto *rollen = new QScrollArea(teiler);
    rollen->setWidgetResizable(true);
    m_achse = new Zeitachse;
    rollen->setWidget(m_achse);
    teiler->addWidget(links);
    teiler->addWidget(rollen);
    teiler->setStretchFactor(0, 1);
    teiler->setStretchFactor(1, 1);
    teiler->setSizes({560, 520});
    return teiler;
}

void ZeitplanSeite::erstelleTabelle(QWidget *eltern)
{
    m_tabelle = new QTableWidget(0, Spaltenzahl, eltern);
    m_tabelle->setHorizontalHeaderLabels({tr("Beginn"), tr("Ende"), tr("Programmpunkt"), tr("Paare"), tr("Gruppen"),
                                          tr("Tänze"), tr("Min."), tr("Nicht vor"), tr("Bemerkung")});
    m_tabelle->verticalHeader()->hide();
    m_tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabelle->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tabelle->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::AnyKeyPressed);
    m_tabelle->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tabelle->setWordWrap(false);
    auto *kopfzeile = m_tabelle->horizontalHeader();
    kopfzeile->setSectionResizeMode(QHeaderView::ResizeToContents);
    kopfzeile->setSectionResizeMode(Punkt, QHeaderView::Interactive);
    kopfzeile->resizeSection(Punkt, 250);
    kopfzeile->setStretchLastSection(true);
}

QWidget *ZeitplanSeite::erstelleVorratsseite()
{
    auto *vorratSeite = new QWidget;
    auto *vl = new QVBoxLayout(vorratSeite);
    vl->setContentsMargins(0, abstand::kKlein, 0, 0);
    auto *liste = new Vorratsliste(vorratSeite);
    liste->zurueck = [this](const QList<int> &ids) {
        uebernimmAuswahl(ids);
        entferneAuswahl();
    };
    m_vorrat = liste;
    m_vorrat->setAccessibleName(tr("Noch nicht eingeplant"));
    vl->addWidget(m_vorrat, 1);
    auto *vk = new QHBoxLayout;
    m_einplanen = knopf(tr("Einplanen"), vorratSeite);
    m_einplanen->setToolTip(tr("Die Auswahl hinten anhängen: ein Turnier an seinem Tag und auf seiner Fläche, sonst auf der gezeigten"));
    m_alle = knopf(tr("Alle Turniere einplanen"), vorratSeite);
    m_alle->setToolTip(tr("Alle noch nicht eingeplanten Turniere nach Tag und Uhrzeit auf ihren Flächen anhängen"));
    vk->addWidget(m_einplanen);
    vk->addWidget(m_alle);
    vk->addStretch();
    vl->addLayout(vk);
    return vorratSeite;
}

QWidget *ZeitplanSeite::erstelleHinweisseite()
{
    auto *hinweisSeite = new QWidget;
    auto *hl = new QVBoxLayout(hinweisSeite);
    hl->setContentsMargins(0, abstand::kKlein, 0, 0);
    m_hinweise = new QTreeWidget(hinweisSeite);
    m_hinweise->setHeaderHidden(true);
    m_hinweise->setRootIsDecorated(false);
    m_hinweise->setAccessibleName(tr("Hinweise"));
    hl->addWidget(m_hinweise, 1);
    m_vorschlag = knopf(tr("Vorschlag übernehmen"), hinweisSeite);
    auto *hk = new QHBoxLayout;
    hk->addWidget(m_vorschlag);
    hk->addStretch();
    hl->addLayout(hk);
    return hinweisSeite;
}

void ZeitplanSeite::verbindeKopf()
{
    connect(m_drucken, &QPushButton::clicked, this, [this] {
        if (m_k.drucken)
            m_k.drucken(Liste::Zeitplan, -1);
    });
    connect(m_veroeffentlichen, &QPushButton::clicked, this, &ZeitplanSeite::veroeffentliche);
    connect(m_tage, &QTabBar::currentChanged, this, [this] {
        if (!m_fuellt) {
            m_auswahl.clear();
            aktualisiere();
        }
    });
}

void ZeitplanSeite::verbindeTabelle()
{
    connect(m_tabelle, &QTableWidget::itemChanged, this, &ZeitplanSeite::zelleGeaendert);
    connect(m_tabelle, &QTableWidget::itemSelectionChanged, this, [this] {
        if (m_fuellt)
            return;
        QList<int> ids;
        for (int z = 0; z < m_tabelle->rowCount(); ++z)
            if (m_tabelle->item(z, Punkt)->isSelected())
                if (const int id = m_tabelle->item(z, Punkt)->data(RolleId).toInt())
                    ids << id;
        uebernimmAuswahl(ids);
    });
    connect(m_tabelle, &QTableWidget::customContextMenuRequested, this, [this](const QPoint &p) {
        if (const auto *i = m_tabelle->itemAt(p); i && i->data(RolleId).toInt() != 0)
            zeigeMenue(i->data(RolleId).toInt(), m_tabelle->viewport()->mapToGlobal(p));
    });
    connect(m_tabelle, &QTableWidget::cellDoubleClicked, this, [this](int z, int s) {
        // Felder zum Eintippen öffnen sich selbst, alles andere den Dialog.
        if (const auto *i = m_tabelle->item(z, s); i && !(i->flags() & Qt::ItemIsEditable) && i->data(RolleId).toInt() != 0)
            bearbeite(i->data(RolleId).toInt());
    });
}

void ZeitplanSeite::verbindeAchse()
{
    connect(m_achse, &Zeitachse::auswahlGeaendert, this, [this] { uebernimmAuswahl(m_achse->auswahl()); });
    connect(m_achse, &Zeitachse::bearbeiten, this, &ZeitplanSeite::bearbeite);
    connect(m_achse, &Zeitachse::menueGewuenscht, this, &ZeitplanSeite::zeigeMenue);
    connect(m_achse, &Zeitachse::abgelegt, this, &ZeitplanSeite::legeAb);
    connect(m_achse, &Zeitachse::dauerGezogen, this, [this](int id, int sekunden) {
        aendere(tr("Dauer ändern"), [=](Veranstaltung &v) {
            Zeitplanposition *p = findePosition(v.zeitplan, id);
            if (!p)
                return false;
            p->dauer = sekunden;
            return true;
        });
    });
    m_achse->setzePruefung([this](const QByteArray &n, int f, int vorId) { return pruefeAblage(n, f, vorId); });
}

void ZeitplanSeite::verbindeVorrat()
{
    connect(m_vorrat, &QTreeWidget::itemSelectionChanged, this, [this] {
        const auto l = m_vorrat->selectedItems();
        m_einplanen->setEnabled(!l.isEmpty() && !l.first()->data(0, RolleNutzlast).toByteArray().isEmpty());
    });
    connect(m_einplanen, &QPushButton::clicked, this, &ZeitplanSeite::planeAuswahlEin);
    connect(m_alle, &QPushButton::clicked, this, &ZeitplanSeite::planeAlleEin);
}

void ZeitplanSeite::hinweisGewaehlt()
{
    const int i = m_hinweise->indexOfTopLevelItem(m_hinweise->currentItem());
    const bool da = i >= 0 && i < m_hinweisliste.size();
    m_vorschlag->setEnabled(da && m_hinweisliste[i].vorschlag);
    m_vorschlag->setText(da && m_hinweisliste[i].vorschlag ? m_hinweisliste[i].knopf : tr("Vorschlag übernehmen"));
    if (!da || m_fuellt || m_hinweisliste[i].positionId == 0)
        return;
    const QString vorher = tag();
    zeigePosition(m_hinweisliste[i].positionId);
    if (tag() != vorher) { // die Liste ist neu gefüllt
        const QSignalBlocker b(m_hinweise);
        m_hinweise->setCurrentItem(m_hinweise->topLevelItem(i));
    }
}

void ZeitplanSeite::uebernimmVorschlag()
{
    const int i = m_hinweise->indexOfTopLevelItem(m_hinweise->currentItem());
    if (i < 0 || i >= m_hinweisliste.size() || !m_hinweisliste[i].vorschlag)
        return;
    const Planhinweis h = m_hinweisliste[i]; // die Liste füllt sich während der Änderung neu
    aendere(h.knopf, h.vorschlag);
}

// --- Stand, Widerrufen -------------------------------------------------------------

ZeitplanSeite::Planstand ZeitplanSeite::planstand() const
{
    Planstand s{m_k.v->zeitplan, {}, {}, {}};
    for (const Turnier &t : m_k.v->turniere)
    {
        s.vorgaben[t.id] = t.zeitvorgaben;
        s.flaechen[t.id] = t.flaecheId;
        std::vector<Istzeit> ist{t.siegerehrungIst};
        for (const Runde &r : t.runden)
            ist.insert(ist.end(), r.istzeiten.begin(), r.istzeiten.end());
        s.istzeiten[t.id] = std::move(ist);
    }
    return s;
}

// Tastenkürzel gehen an der Ansichtssperre des Hauptfensters vorbei.
bool ZeitplanSeite::gesperrt()
{
    if (!m_k.eingabeGesperrt || !m_k.eingabeGesperrt(this))
        return false;
    melde(tr("Geplant wird am Hauptrechner, hier ist nur Ansicht."));
    return true;
}

// Zeitvorgaben und Flächen der Turniere auf den Stand `s`; ein anderswo bearbeitetes Turnier bleibt.
void ZeitplanSeite::stelleTurniereZurueck(const Planstand &s)
{
    Veranstaltung &v = *m_k.v;
    for (Turnier &t : v.turniere) {
        const auto it = s.vorgaben.find(t.id);
        if (it == s.vorgaben.end())
            continue;
        const int flaeche = s.flaechen.at(t.id);
        const bool umzug = flaeche != t.flaecheId && (flaeche == 0 || findeFlaeche(v, flaeche));
        if (it->second == t.zeitvorgaben && !umzug)
            continue;
        if (const QString bei = bearbeitetVon(t.id); !bei.isEmpty()) {
            melde((umzug ? tr("Der Saalmonitor von „%1“ zieht nicht mit um, das Turnier wird gerade an Rechner „%2“ bearbeitet.")
                         : tr("Die Zeitvorgaben von „%1“ bleiben, das Turnier wird gerade an Rechner „%2“ bearbeitet."))
                      .arg(texte().turnierName(t.id), bei));
            continue;
        }
        t.zeitvorgaben = it->second;
        if (umzug)
            t.flaecheId = flaeche;
    }
}

bool ZeitplanSeite::wendeAn(const Planstand &s)
{
    if (gesperrt())
        return false;
    stelleTurniereZurueck(s);
    m_k.v->zeitplan = s.plan;
    entferneVerwaistes(*m_k.v); // inzwischen gelöschte Turniere und Flächen nicht wiederbeleben
    m_letzter = planstand();
    {
        const QScopedValueRollback r(m_aendert, true); // das Hauptfenster zieht die sichtbare Seite sonst selbst nach
        m_k.geaendert();
    }
    aktualisiere();
    return true;
}

bool ZeitplanSeite::aendere(const QString &name, const std::function<bool(Veranstaltung &)> &f)
{
    if (gesperrt())
        return false;
    pruefeVerlauf();
    const Planstand vorher = planstand();
    if (!f(*m_k.v))
        return false;
    const Planstand nachher = planstand();
    m_meldung->hide();
    if (nachher == vorher) {
        aktualisiere();
        return true;
    }
    m_letzter = nachher;
    m_verlauf->push(new Planbefehl(this, name, vorher, nachher));
    {
        const QScopedValueRollback r(m_aendert, true); // das Hauptfenster zieht die sichtbare Seite sonst selbst nach
        m_k.geaendert();
    }
    aktualisiere();
    return true;
}

void ZeitplanSeite::melde(const QString &text, bool fehler)
{
    m_meldung->setText(text);
    setzeBandrolle(m_meldung, fehler ? Farbrolle::Wartet : Farbrolle::Hinweis, false, 10);
    m_meldung->setVisible(!text.isEmpty());
}

// --- Anzeige -------------------------------------------------------------------------

void ZeitplanSeite::zeige(int)
{
    m_turnier = -1;
    m_meldung->hide();
    nachziehen();
}

bool ZeitplanSeite::inEingabe() const
{
    const QWidget *w = QApplication::focusWidget();
    return qobject_cast<const QLineEdit *>(w) && m_tabelle->isAncestorOf(w);
}

void ZeitplanSeite::showEvent(QShowEvent *e)
{
    Seite::showEvent(e);
    QTimer::singleShot(0, this, [this] { m_achse->rolleZuJetzt(); }); // nach dem Layout
}

void ZeitplanSeite::nachziehen()
{
    if (m_aendert)
        return;
    // Eine offene Eingabe in der Tabelle nicht wegnehmen; danach wird ohnehin neu gerechnet.
    if (inEingabe())
        return;
    pruefeVerlauf();
    aktualisiere();
}

// Von anderer Stelle geändert (Netz, gelöschtes Turnier, andere Datei): Der
// Verlauf passt nicht mehr dazu, Widerrufen nähme die fremde Änderung zurück.
void ZeitplanSeite::pruefeVerlauf()
{
    if (Planstand s = planstand(); s != m_letzter || m_kennung != m_k.v->kennung) {
        m_verlauf->clear();
        m_letzter = std::move(s);
        m_kennung = m_k.v->kennung;
    }
}

QString ZeitplanSeite::tag() const { return m_tage->tabData(m_tage->currentIndex()).toString(); }

void ZeitplanSeite::setzeTag(const QString &iso)
{
    for (int i = 0; i < m_tage->count(); ++i)
        if (m_tage->tabData(i).toString() == iso)
            m_tage->setCurrentIndex(i);
}

Zeitplantexte ZeitplanSeite::texte(const Zeitplanrechnung &e) const
{
    return {*m_k.v, e, m_prognose ? &*m_prognose : nullptr, tag(), plannamen()};
}

QString ZeitplanSeite::bearbeitetVon(int turnierId) const
{
    return m_k.turnierBearbeitetVon ? m_k.turnierBearbeitetVon(turnierId) : QString();
}

void ZeitplanSeite::fuelleTage()
{
    const Veranstaltung &v = *m_k.v;
    std::set<QDate> tage;
    const QDate von = QDate::fromString(qs(v.datumVon), Qt::ISODate), bis = QDate::fromString(qs(v.datumBis), Qt::ISODate);
    if (von.isValid())
        for (QDate d = von; d <= (bis.isValid() ? std::min(bis, von.addDays(30)) : von) || d == von; d = d.addDays(1))
            tage.insert(d);
    for (const Turnier &t : v.turniere)
        if (const QDate d = QDate::fromString(qs(t.datum), Qt::ISODate); d.isValid())
            tage.insert(d);
    for (const Zeitplantag &t : v.zeitplan.tage)
        if (const QDate d = QDate::fromString(qs(t.tag), Qt::ISODate); d.isValid() && !t.positionen.empty())
            tage.insert(d);
    QStringList neu, alt;
    for (const QDate &d : tage)
        neu << d.toString(Qt::ISODate);
    for (int i = 0; i < m_tage->count(); ++i)
        alt << m_tage->tabData(i).toString();
    if (neu == alt)
        return;
    const QString vorher = tag(), heute = QDate::currentDate().toString(Qt::ISODate);
    while (m_tage->count() > 0)
        m_tage->removeTab(0);
    for (const QDate &d : tage) {
        const int i = m_tage->addTab(anzeigeLocale().toString(d, datumsmuster(QStringLiteral("ddd dd.MM."))));
        m_tage->setTabData(i, d.toString(Qt::ISODate));
    }
    const qsizetype i = neu.contains(vorher) ? neu.indexOf(vorher) : neu.indexOf(heute);
    m_tage->setCurrentIndex(static_cast<int>(std::max<qsizetype>(i, 0)));
    m_tage->updateGeometry(); // verborgen gefüllt behält die Leiste sonst die Höhe 0
}

std::string ZeitplanSeite::jetzt() const
{
    return m_uhr ? m_uhr() : QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
}

// Prognose zeigen, sobald am Tag etwas begonnen hat, am Turniertag selbst auch
// vorher, wenn der Plan veröffentlicht ist.
void ZeitplanSeite::rechne()
{
    const Zeitplan &z = m_k.v->zeitplan;
    m_rechnung = berechneZeitplan(*m_k.v);
    m_prognose.reset();
    const std::string t = tag().toStdString(), uhr = jetzt();
    m_minute = uhr.substr(0, 16);
    const bool heute = !t.empty() && t == uhr.substr(0, 10) && !z.veroeffentlichtUm.empty();
    const bool begonnen = std::any_of(z.tage.begin(), z.tage.end(), [&](const Zeitplantag &x) {
        return x.tag == t && std::any_of(x.positionen.begin(), x.positionen.end(),
                                         [&](const Zeitplanposition &p) { return istFest(*m_k.v, p.id); });
    });
    if (heute || begonnen)
        m_prognose = berechnePrognose(*m_k.v, t, uhr);
}

// Jede Minute: nur die Zeiten, damit Auswahl und Rollstand bleiben. Nicht
// während einer Eingabe oder beim Ziehen.
void ZeitplanSeite::tick()
{
    if (!isVisible() || QApplication::mouseButtons() != Qt::NoButton || inEingabe()
        || jetzt().substr(0, 16) == m_minute)
        return;
    m_fuellt = true;
    rechne();
    fuelleTabelle();
    fuelleAchse();
    aktualisiereStand();
    m_fuellt = false;
    uebernimmAuswahl(m_auswahl);
}

void ZeitplanSeite::aktualisiere()
{
    m_fuellt = true;
    fuelleTage();
    m_tage->setVisible(m_tage->count() > 0);
    rechne();
    m_auswahl.removeIf([&](int id) { return !m_rechnung.zeit(id); });
    fuelleHinweise(); // zuerst: Tabelle und Achse zeigen die Warnungen an den Blöcken
    fuelleTabelle();
    fuelleAchse();
    fuelleVorrat();
    aktualisiereStand();
    m_fuellt = false;
    uebernimmAuswahl(m_auswahl);
}

void ZeitplanSeite::fuelleTabelle()
{
    const int gerollt = m_tabelle->verticalScrollBar()->value();
    const auto wiederRollen = qScopeGuard([&] { m_tabelle->verticalScrollBar()->setValue(gerollt); });
    const Tabellenaufbau aufbau(m_tabelle);
    m_tabelle->setRowCount(0);
    m_tabelle->clearSpans();
    const auto zeilen = Zeitplantabelle(texte(), m_hinweisliste).zeilen();
    for (int z = 0; z < zeilen.size(); ++z) {
        m_tabelle->insertRow(z);
        for (int s = 0; s < Spaltenzahl; ++s)
            m_tabelle->setItem(z, s, zelle(zeilen[z], s));
    }
}

QTableWidgetItem *ZeitplanSeite::zelle(const Planzeile &z, int spalte)
{
    const Planzelle &inhalt = z.zellen[static_cast<size_t>(spalte)];
    const bool kopfzeile = z.positionId == 0;
    auto *i = new QTableWidgetItem(inhalt.text);
    i->setData(RolleId, z.positionId);
    i->setData(RolleFlaeche, z.flaecheId);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | (inhalt.bearbeitbar ? Qt::ItemIsEditable : Qt::NoItemFlags));
    if (spalte != Punkt && spalte != Bemerkung)
        i->setTextAlignment(Qt::AlignCenter);
    if (!inhalt.hilfe.isEmpty())
        i->setToolTip(inhalt.hilfe);
    if (kopfzeile || z.laeuft) {
        QFont fett = i->font();
        fett.setBold(true);
        i->setFont(fett);
    }
    if (kopfzeile)
        i->setBackground(flaechenfarbe(Farbrolle::Keine));
    if (spalte == Bemerkung && z.ernst > Planhinweis::Vorschlag)
        i->setForeground(farbe(ernstrolle(z.ernst)));
    if (spalte == Bemerkung ? z.bemerkungGedaempft : z.gedaempft)
        i->setForeground(farbe(Farbrolle::Gedaempft));
    return i;
}

void ZeitplanSeite::fuelleAchse()
{
    const Zeitplanachse achse(texte(), m_hinweisliste);
    m_achse->setzeDaten(achse.spalten(), achse.bloecke());
    m_achse->setzeJetzt(achse.jetzt(jetzt()));
}

void ZeitplanSeite::fuelleVorrat()
{
    const Zeitplanvorrat vorrat(texte());
    const QByteArray gewaehlt = m_vorrat->currentItem() ? m_vorrat->currentItem()->data(0, RolleNutzlast).toByteArray() : QByteArray();
    m_vorrat->clear();
    for (const Vorratseintrag &e : vorrat.eintraege()) {
        QTreeWidgetItem *oben = vorratszeile(nullptr, e, gewaehlt);
        for (const Vorratseintrag &k : e.kinder)
            vorratszeile(oben, k, gewaehlt);
        oben->setExpanded(e.offen);
    }
    m_unten->setTabText(0, vorrat.reiter());
    m_alle->setEnabled(vorrat.ganze() > 0);
    m_einplanen->setEnabled(m_vorrat->currentItem() && !m_vorrat->selectedItems().isEmpty());
}

QTreeWidgetItem *ZeitplanSeite::vorratszeile(QTreeWidgetItem *eltern, const Vorratseintrag &e, const QByteArray &gewaehlt)
{
    auto *i = eltern ? new QTreeWidgetItem(eltern, {e.text}) : new QTreeWidgetItem(m_vorrat, {e.text});
    i->setData(0, RolleNutzlast, e.nutzlast);
    i->setFlags(Qt::ItemIsEnabled | (e.nutzlast.isEmpty() ? Qt::NoItemFlags : Qt::ItemIsSelectable | Qt::ItemIsDragEnabled));
    i->setToolTip(0, e.hilfe.isEmpty() ? e.text : e.hilfe);
    if (e.gedaempft)
        i->setForeground(0, farbe(Farbrolle::Gedaempft));
    if (!e.nutzlast.isEmpty() && e.nutzlast == gewaehlt)
        m_vorrat->setCurrentItem(i);
    return i;
}

void ZeitplanSeite::fuelleHinweise()
{
    const auto *aktuell = m_hinweise->currentItem();
    const QString vorher = aktuell ? aktuell->text(0) : QString();
    m_pruefung = pruefePlanregeln(*m_k.v);
    const Zeitplanhinweise hinweise(texte(), m_pruefung);
    m_hinweisliste = hinweise.liste();
    m_hinweise->clear();
    for (int i = 0; i < hinweise.zeilen(); ++i) {
        const Planhinweis &h = m_hinweisliste[i];
        auto *z = new QTreeWidgetItem(m_hinweise, {Zeitplanhinweise::zeile(h)});
        z->setToolTip(0, kernText(h.text));
        if (h.art > Planhinweis::Vorschlag)
            z->setForeground(0, farbe(ernstrolle(h.art)));
        if (z->text(0) == vorher)
            m_hinweise->setCurrentItem(z);
    }
    m_unten->setTabText(1, hinweise.zeilen() > 0 ? tr("Hinweise (%1)").arg(hinweise.zeilen()) : tr("Hinweise"));
    m_unten->setTabIcon(1, hinweise.ernst() > Planhinweis::Vorschlag ? farbpunkt(ernstrolle(hinweise.ernst())) : QIcon());
    const int i = m_hinweise->indexOfTopLevelItem(m_hinweise->currentItem());
    const bool mitVorschlag = i >= 0 && !m_hinweise->selectedItems().isEmpty() && m_hinweisliste[i].vorschlag;
    m_vorschlag->setEnabled(mitVorschlag);
    m_vorschlag->setText(mitVorschlag ? m_hinweisliste[i].knopf : tr("Vorschlag übernehmen"));
}

void ZeitplanSeite::aktualisiereStand()
{
    const Zeitplanstand stand(texte());
    const bool leer = stand.leer();
    m_veroeffentlichen->setEnabled(!leer);
    m_drucken->setEnabled(!leer);
    aktualisiereRegeln();
    const Standtext s = stand.stand(m_tage->count() == 0, m_minute);
    m_stand->setText(s.text);
    m_stand->setWordWrap(true);
    setzeTextrolle(m_stand, rolle(s.ton));
}

void ZeitplanSeite::uebernimmAuswahl(const QList<int> &ids)
{
    m_auswahl = ids;
    m_fuellt = true;
    m_achse->setzeAuswahl(ids);
    {
        const QSignalBlocker b(m_tabelle);
        QItemSelection s;
        int erste = -1;
        for (int z = 0; z < m_tabelle->rowCount(); ++z)
            if (const int id = m_tabelle->item(z, Punkt)->data(RolleId).toInt(); id != 0 && ids.contains(id)) {
                s.select(m_tabelle->model()->index(z, 0), m_tabelle->model()->index(z, Spaltenzahl - 1));
                if (erste < 0)
                    erste = z;
            }
        // Kopfzeilen dürfen gewählt bleiben (Beginn eintippen).
        const int aktuell = m_tabelle->currentRow();
        const bool kopfzeile = ids.isEmpty() && aktuell >= 0 && m_tabelle->item(aktuell, Punkt)->data(RolleId).toInt() == 0;
        if (!kopfzeile) {
            m_tabelle->selectionModel()->select(s, QItemSelectionModel::ClearAndSelect);
            if (erste >= 0 && !ids.contains(aktuell >= 0 ? m_tabelle->item(aktuell, Punkt)->data(RolleId).toInt() : 0)) {
                m_tabelle->selectionModel()->setCurrentIndex(m_tabelle->model()->index(erste, Punkt), QItemSelectionModel::NoUpdate);
                m_tabelle->scrollTo(m_tabelle->model()->index(erste, Punkt));
            }
        }
        m_tabelle->viewport()->update();
    }
    m_fuellt = false;
    for (QAction *a : std::as_const(m_auswahlAktionen))
        a->setEnabled(!ids.isEmpty());
    const QString grund = ids.size() == 1 ? kernText(startHindernis(*m_k.v, ids.first(), jetzt())) : tr("Bitte einen Block wählen.");
    m_start->setEnabled(grund.isEmpty());
    m_start->setToolTip(grund.isEmpty() ? tr("Der gewählte Block hat gerade begonnen; der laufende Block der Fläche endet damit") : grund);
    const Prognosezeit *l = ids.size() == 1 ? lauf(ids.first()) : nullptr;
    m_ende->setEnabled(l && l->stand == Prognosezeit::Stand::Laeuft);
}

// --- Eingaben in der Tabelle ----------------------------------------------------------

void ZeitplanSeite::zelleGeaendert(QTableWidgetItem *item)
{
    if (m_fuellt)
        return;
    const int id = item->data(RolleId).toInt(), fl = item->data(RolleFlaeche).toInt(), spalte = item->column();
    const QString text = item->text().trimmed();
    const std::string t = tag().toStdString();
    // Nach dem Eintippen: Der Neuaufbau löscht die Zelle, deren Eingabefeld hier noch schließt.
    QTimer::singleShot(0, this, [=, this] {
        if (spalte == Beginn)
            uebernimmUhrzeit(text, tr("Beginn ändern"), [&](Veranstaltung &v, const std::string &uhrzeit) { zeitplantag(v.zeitplan, t, fl).beginn = uhrzeit; });
        else if (spalte == NichtVor)
            uebernimmUhrzeit(text, tr("„Nicht vor“ ändern"), [&](Veranstaltung &v, const std::string &uhrzeit) {
                if (Zeitplanposition *p = findePosition(v.zeitplan, id))
                    p->nichtVor = uhrzeit;
            });
        else
            uebernimmZahl(id, text, spalte == Gruppen);
    });
}

void ZeitplanSeite::lehneEingabeAb(const QString &grund)
{
    aktualisiere();
    melde(kernText(grund));
}

void ZeitplanSeite::uebernimmUhrzeit(const QString &text, const QString &name, const std::function<void(Veranstaltung &, const std::string &)> &setze)
{
    const auto u = leseUhrzeit(text);
    if (!u) {
        lehneEingabeAb(tr("„%1“ ist keine Uhrzeit. Bitte so eingeben: 09:30").arg(text));
        return;
    }
    aendere(name, [&](Veranstaltung &v) {
        setze(v, u->toStdString());
        return true;
    });
}

void ZeitplanSeite::uebernimmZahl(int id, const QString &text, bool gruppen)
{
    const Zeitplanposition *p = findePosition(m_k.v->zeitplan, id);
    if (!p)
        return;
    const Zelleneingabe e = Zellenpruefung::lies(text, gruppen, p->art == Positionsart::FreierBlock);
    if (!e.fehler.isEmpty()) {
        lehneEingabeAb(e.fehler);
        return;
    }
    aendere(gruppen ? tr("Gruppen ändern") : tr("Dauer ändern"), [&](Veranstaltung &v) {
        Zeitplanposition *x = findePosition(v.zeitplan, id);
        if (gruppen)
            x->gruppen = std::max(0, e.zahl);
        else
            x->dauer = e.zahl < 0 ? -1 : e.zahl * 60;
        return true;
    });
}

// --- Einplanen und Verschieben ----------------------------------------------------------

bool ZeitplanSeite::planeEin(int turnierId, const QString &t, int flaecheId, int vorId)
{
    return aendere(tr("Turnier einplanen"), [&](Veranstaltung &v) {
        const Zeitplan alt = v.zeitplan;
        const int ab = naechstePositionId(v.zeitplan);
        if (!planeTurnierEin(v, turnierId, t.toStdString(), flaecheId))
            return false;
        QList<int> neu;
        for (int id = ab; id < naechstePositionId(v.zeitplan); ++id)
            neu << id;
        if (vorId != 0 && !verschiebePositionen(v, {neu.begin(), neu.end()}, t.toStdString(), flaecheId, vorId)) {
            v.zeitplan = alt;
            return false;
        }
        m_auswahl = neu;
        return true;
    });
}

int ZeitplanSeite::planeAlleEin()
{
    int n = 0;
    aendere(tr("Alle Turniere einplanen"), [&](Veranstaltung &v) {
        std::vector<const Turnier *> l;
        for (const Turnier &t : v.turniere)
            if (!t.datum.empty() && t.ablauf.zustand != Ablaufzustand::Abgeschlossen)
                l.push_back(&t);
        // Ohne Uhrzeit hinten: Die Uhrzeit des ersten wird Beginn des Tages.
        std::stable_sort(l.begin(), l.end(), [](const Turnier *a, const Turnier *b) {
            return std::tuple(a->datum, a->uhrzeit.empty(), a->uhrzeit) < std::tuple(b->datum, b->uhrzeit.empty(), b->uhrzeit);
        });
        for (const Turnier *t : l)
            n += planeTurnierEin(v, t->id, t->datum, t->flaecheId);
        return n > 0;
    });
    if (n > 0 && std::none_of(m_k.v->zeitplan.tage.begin(), m_k.v->zeitplan.tage.end(), [&](const Zeitplantag &t) {
            return qs(t.tag) == tag() && !t.positionen.empty();
        }))
        setzeTag(qs(m_k.v->zeitplan.tage.front().tag));
    if (n == 0)
        melde(tr("Kein Turnier eingeplant: Es fehlt überall das Datum, oder es sind noch keine Runden berechenbar."));
    return n;
}

void ZeitplanSeite::planeAuswahlEin()
{
    const auto l = m_vorrat->selectedItems();
    if (l.isEmpty())
        return;
    const QByteArray n = l.first()->data(0, RolleNutzlast).toByteArray();
    if (n.startsWith("t:")) {
        const Turnier *t = findeTurnierMitId(*m_k.v, n.mid(2).toInt());
        if (!t)
            return;
        const QString ziel = t->datum.empty() ? tag() : qs(t->datum);
        if (planeEin(t->id, ziel, t->flaecheId))
            setzeTag(ziel);
        return;
    }
    // Runde oder freier Block: hinter die Auswahl, sonst ans Ende der ersten Fläche.
    const Planstelle wo = Zeitplanablage(texte()).hinter(m_auswahl);
    if (const QString grund = pruefeAblage(n, wo.flaecheId, wo.vorId); !grund.isEmpty())
        melde(kernText(grund));
    else
        legeAb(n, wo.flaecheId, wo.vorId);
}

QString ZeitplanSeite::pruefeAblage(const QByteArray &nutzlast, int flaecheId, int vorId) const
{
    return Zeitplanablage(texte()).hindernis(nutzlast, {flaecheId, vorId});
}

std::map<int, int> ZeitplanSeite::frageSaalmonitor(const Zeitplan &neu, QString *gesperrt)
{
    const Zeitplantexte t = texte();
    const Saalwechsel w = Zeitplanablage(t).saalwechsel(neu, [this](int id) { return bearbeitetVon(id); });
    *gesperrt = w.gesperrt;
    if (w.umzug.empty())
        return {};
    const QString titel = tr("Saalmonitor mit umziehen?");
    const QString text = tr("Soll der Saalmonitor mit auf %1 umziehen? Er zeigt diese Turniere sonst weiter im bisherigen Saal, ebenso das Tablet der Turnierleitung:")
                             .arg(t.flaechenName(*w.ziele.begin()))
                         + QStringLiteral("\n\n") + w.namen.join(QLatin1Char('\n'));
    return bestaetigt(titel, text, QMessageBox::Yes) ? w.umzug : std::map<int, int>{};
}

bool ZeitplanSeite::bestaetigt(const QString &titel, const QString &text, int vorgabe)
{
    if (m_frage)
        return m_frage(titel, text);
    return Systemmeldung::question(this, titel, text, QMessageBox::Yes | QMessageBox::No, static_cast<QMessageBox::StandardButton>(vorgabe)) == QMessageBox::Yes;
}

// Wechselt nur ein Teil eines Turniers Fläche oder Tag: das ganze oder nur die Auswahl?
ZeitplanSeite::Umfang ZeitplanSeite::frageUmfang(const QByteArray &nutzlast, int flaecheId, int vorId)
{
    const Zeitplantexte t = texte();
    const Zeitplanablage ablage(t);
    const int turnierId = ablage.teilweiseGewaehlt(idsAusNutzlast(nutzlast), flaecheId);
    if (turnierId == 0)
        return Umfang::NurRunde;
    QString grund;
    const bool einzeln = ablage.probe(nutzlast, {flaecheId, vorId}, false, &grund).has_value();
    const QString frage = tr("Soll das ganze Turnier „%1“ wechseln oder nur die Auswahl?").arg(t.turnierName(turnierId))
                          + (einzeln ? QString() : QStringLiteral("\n\n") + tr("Nur die Auswahl geht hier nicht: %1").arg(grund));
    if (m_umfang)
        return m_umfang(frage);
    QMessageBox box(QMessageBox::Question, tr("Fläche oder Tag wechseln"), frage, QMessageBox::NoButton, this);
    auto *alles = box.addButton(tr("Ganzes Turnier"), QMessageBox::AcceptRole);
    QPushButton *teil = einzeln ? box.addButton(tr("Nur die Auswahl"), QMessageBox::ActionRole) : nullptr;
    box.setDefaultButton(box.addButton(tr("Abbrechen"), QMessageBox::RejectRole));
    Systemmeldung::zeige(box, tr("Fläche oder Tag wechseln"));
    return box.clickedButton() == alles ? Umfang::GanzesTurnier : teil && box.clickedButton() == teil ? Umfang::NurRunde : Umfang::Abbruch;
}

void ZeitplanSeite::legeAb(const QByteArray &nutzlast, int flaecheId, int vorId)
{
    if (gesperrt())
        return;
    QList<int> ids = idsAusNutzlast(nutzlast);
    const Umfang umfang = ids.isEmpty() ? Umfang::NurRunde : frageUmfang(nutzlast, flaecheId, vorId);
    if (umfang == Umfang::Abbruch)
        return;
    QString grund;
    const auto probe = [&] { return Zeitplanablage(texte()).probe(nutzlast, {flaecheId, vorId}, umfang == Umfang::GanzesTurnier, &grund); };
    auto neu = probe();
    if (!neu) {
        melde(kernText(grund));
        return;
    }
    QString monitorGesperrt;
    const auto umzug = frageSaalmonitor(neu->zeitplan, &monitorGesperrt);
    neu = probe(); // während der Frage kann im Netz etwas dazugekommen sein
    if (!neu) {
        melde(kernText(grund));
        return;
    }
    if (ids.isEmpty())
        for (int id = naechstePositionId(m_k.v->zeitplan); id < naechstePositionId(neu->zeitplan); ++id)
            ids << id;
    m_auswahl = ids;
    aendere(nutzlast.startsWith("p:") ? tr("Verschieben") : tr("Einplanen"), [&](Veranstaltung &v) {
        v.zeitplan = std::move(neu->zeitplan);
        for (Turnier &t : v.turniere)
            if (const auto it = umzug.find(t.id); it != umzug.end())
                t.flaecheId = it->second;
        return true;
    });
    if (!monitorGesperrt.isEmpty())
        melde(monitorGesperrt);
}

void ZeitplanSeite::verschiebeAuswahl(int schritt)
{
    const Zeitplantexte t = texte();
    const Zeitplanablage ablage(t);
    const auto s = ablage.verschoben(m_auswahl, schritt);
    if (!s)
        return;
    QString grund;
    if (!ablage.probe(s->nutzlast, s->wo, false, &grund))
        melde(kernText(grund));
    else
        legeAb(s->nutzlast, s->wo.flaecheId, s->wo.vorId);
}

void ZeitplanSeite::wechsleFlaeche(int richtung)
{
    const Zeitplanrechnung e = berechneZeitplan(*m_k.v);
    const auto s = Zeitplanablage(texte(e)).aufNachbarflaeche(m_auswahl, richtung);
    if (!s)
        return;
    if (const QString grund = pruefeAblage(s->nutzlast, s->wo.flaecheId, s->wo.vorId); !grund.isEmpty())
        melde(kernText(grund));
    else
        legeAb(s->nutzlast, s->wo.flaecheId, s->wo.vorId);
}

// Ist-Zeiten stehen nicht im Verlauf: zurück geht es über „Start zurücknehmen“.
bool ZeitplanSeite::aendereIstzeit(int id, const std::function<bool(Veranstaltung &)> &f)
{
    const Zeitplanposition *p = findePosition(m_k.v->zeitplan, id);
    if (!p || gesperrt())
        return false;
    if (p->art != Positionsart::FreierBlock)
        if (const QString bei = bearbeitetVon(p->turnierId); !bei.isEmpty()) {
            melde(tr("Das Turnier wird gerade an Rechner „%1“ bearbeitet. Den Start dort im Turnierfenster melden oder zurücknehmen.").arg(bei));
            return false;
        }
    if (!f(*m_k.v))
        return false;
    m_meldung->hide();
    {
        const QScopedValueRollback r(m_aendert, true);
        m_k.geaendert();
    }
    pruefeVerlauf();
    aktualisiere();
    return true;
}

bool ZeitplanSeite::starte(int id)
{
    if (const std::string grund = startHindernis(*m_k.v, id, jetzt()); !grund.empty()) {
        melde(kernText(grund));
        return false;
    }
    return aendereIstzeit(id, [&](Veranstaltung &v) { return startePosition(v, id, jetzt()); });
}

bool ZeitplanSeite::beende(int id)
{
    return aendereIstzeit(id, [&](Veranstaltung &v) {
        // Von selbst gefolgte Blöcke (Pause, nächster Tanz) haben noch keinen gespeicherten Beginn.
        if (const Istzeit *i = istzeitDerPosition(v, id); !i || i->start.empty())
            if (const Prognosezeit *l = lauf(id); !l || l->start.empty() || !startePosition(v, id, l->start))
                return false;
        return beendePosition(v, id, jetzt());
    });
}

bool ZeitplanSeite::nimmZurueck(int id)
{
    return aendereIstzeit(id, [&](Veranstaltung &v) { return nimmStartZurueck(v, id); });
}

void ZeitplanSeite::entferneAuswahl()
{
    const std::vector<int> ids(m_auswahl.begin(), m_auswahl.end());
    if (!aendere(tr("Aus dem Plan nehmen"), [&](Veranstaltung &v) { return entfernePositionen(v, ids) > 0; }) && !ids.empty())
        melde(tr("Begonnene Blöcke bleiben im Plan."));
}

// --- Dialoge --------------------------------------------------------------------------

void ZeitplanSeite::fuelleStartmenue(QMenu &m, int id)
{
    if (startHindernis(*m_k.v, id, jetzt()).empty())
        m.addAction(tr("Start melden"), this, [this, id] { starte(id); });
    if (const Prognosezeit *l = lauf(id); l && l->stand == Prognosezeit::Stand::Laeuft)
        m.addAction(tr("Beendet"), this, [this, id] { beende(id); });
    if (const Istzeit *i = istzeitDerPosition(*m_k.v, id); i && !i->start.empty())
        m.addAction(tr("Start zurücknehmen"), this, [this, id] { nimmZurueck(id); });
}

void ZeitplanSeite::fuelleTurniermenue(QMenu &m, int turnierId)
{
    m.addSeparator();
    m.addAction(tr("Ganzes Turnier markieren"), this, [this, turnierId] {
        const auto l = positionenMitPausen(m_k.v->zeitplan, turnierId);
        uebernimmAuswahl({l.begin(), l.end()});
    });
    m.addAction(tr("Zeitvorgaben dieses Turniers …"), this, [this, turnierId] { bearbeiteVorgaben(turnierId); });
    if (m_k.zeigeTurnier)
        m.addAction(tr("Turnier öffnen"), this, [this, turnierId] {
            const auto &ts = m_k.v->turniere;
            for (size_t i = 0; i < ts.size(); ++i)
                if (ts[i].id == turnierId) {
                    m_k.zeigeTurnier(static_cast<int>(i));
                    return;
                }
        });
}

void ZeitplanSeite::zeigeMenue(int id, const QPoint &wo)
{
    const Zeitplanposition *p = findePosition(m_k.v->zeitplan, id);
    if (!p)
        return;
    if (!m_auswahl.contains(id))
        uebernimmAuswahl({id});
    QMenu m(this);
    fuelleStartmenue(m, id);
    if (!m.isEmpty())
        m.addSeparator();
    m.addAction(tr("Bearbeiten …"), this, [this, id] { bearbeite(id); });
    if (p->art == Positionsart::Runde)
        m.addAction(tr("Je Tanz aufteilen"), this, [this, id] {
            if (!aendere(tr("Je Tanz aufteilen"), [id](Veranstaltung &v) { return teileJeTanz(v, id); }))
                melde(tr("Nicht möglich: Die Runde hat nur einen Tanz oder hat schon begonnen."));
        });
    if (p->art == Positionsart::Tanz)
        m.addAction(tr("Tänze wieder zusammenfassen"), this, [this, id] {
            if (!aendere(tr("Tänze zusammenfassen"), [id](Veranstaltung &v) { return fasseTaenzeZusammen(v, id); }))
                melde(tr("Nicht möglich: Die Runde hat schon begonnen."));
        });
    if (p->art != Positionsart::FreierBlock)
        fuelleTurniermenue(m, p->turnierId);
    m.addSeparator();
    m.addAction(tr("Aus dem Plan nehmen"), this, [this] { entferneAuswahl(); });
    m.exec(wo);
}

void ZeitplanSeite::bearbeite(int id)
{
    const Zeitplanposition *p = findePosition(m_k.v->zeitplan, id);
    if (!p)
        return;
    if (istFest(*m_k.v, id)) {
        melde(tr("Der Block hat schon begonnen und lässt sich nicht mehr ändern."));
        return;
    }
    const Zeitplanrechnung e = berechneZeitplan(*m_k.v);
    PositionDialog d(*m_k.v, *p, texte(e).nennung(id), this);
    alsSheet(&d);
    if (d.exec() != QDialog::Accepted)
        return;
    const Zeitplanposition neu = d.ergebnis();
    aendere(tr("Position ändern"), [&](Veranstaltung &v) {
        Zeitplanposition *x = findePosition(v.zeitplan, id);
        if (!x)
            return false;
        *x = neu;
        // Gruppen und Paare je Gruppe gelten für die Runde, also für alle ihre Tanzblöcke.
        if (neu.art == Positionsart::Tanz)
            for (Zeitplantag &t : v.zeitplan.tage)
                for (Zeitplanposition &y : t.positionen)
                    if (y.art == Positionsart::Tanz && y.turnierId == neu.turnierId && y.runde == neu.runde) {
                        y.gruppen = neu.gruppen;
                        y.paareJeGruppe = neu.paareJeGruppe;
                    }
        return true;
    });
}

void ZeitplanSeite::bearbeiteVorgaben(int turnierId)
{
    if (turnierId != 0)
        if (const QString bei = bearbeitetVon(turnierId); !bei.isEmpty()) {
            melde(tr("Das Turnier wird gerade an Rechner „%1“ bearbeitet.").arg(bei));
            return;
        }
    ZeitvorgabenDialog d(*m_k.v, turnierId, turnierId ? texte().turnierName(turnierId) : QString(), this);
    alsSheet(&d);
    if (d.exec() != QDialog::Accepted)
        return;
    aendere(tr("Zeitvorgaben ändern"), [&](Veranstaltung &v) {
        if (turnierId == 0) {
            v.zeitplan.vorgaben = d.vorgaben();
        } else if (Turnier *t = findeTurnierMitId(v, turnierId)) {
            t->zeitvorgaben = d.abweichungen();
        }
        return true;
    });
}

void ZeitplanSeite::veroeffentliche()
{
    if (!bestaetigt(tr("Zeitplan veröffentlichen?"), Zeitplanstand(texte()).frageVeroeffentlichen(), QMessageBox::No))
        return;
    const std::string jetzt = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
    aendere(tr("Veröffentlichen"), [&](Veranstaltung &v) {
        veroeffentlicheZeitplan(v, jetzt);
        return true;
    });
}

void ZeitplanSeite::zeigePosition(int id)
{
    for (const Zeitplantag &t : m_k.v->zeitplan.tage)
        if (qs(t.tag) != tag() && std::any_of(t.positionen.begin(), t.positionen.end(), [id](const Zeitplanposition &p) { return p.id == id; })) {
            setzeTag(qs(t.tag));
            break;
        }
    uebernimmAuswahl({id});
}

void ZeitplanSeite::aktualisiereRegeln()
{
    const Zeitplanstand stand(texte());
    const bool leer = stand.leer();
    const Standtext knopf = stand.regelknopf(m_pruefung);
    m_regeln->setEnabled(!leer);
    m_regeln->setText(knopf.text);
    m_regeln->setIcon(leer ? QIcon() : farbpunkt(rolle(knopf.ton)));
    m_optimieren->setEnabled(!leer);
    if (!m_regelfenster)
        return;

    const Standtext s = stand.regelstand(m_pruefung);
    m_regelstand->setText(s.text);
    setzeTextrolle(m_regelstand, rolle(s.ton), true);
    m_regelliste->clear();
    for (const Regelzeile &r : stand.regelzeilen(m_pruefung)) {
        auto *z = new QTreeWidgetItem(m_regelliste, {r.name, r.stand, r.fundstelle});
        z->setFlags(Qt::ItemIsEnabled);
        for (int i = 0; i < 3; ++i)
            z->setToolTip(i, z->text(i));
        if (r.ton == Planton::Gedaempft)
            z->setForeground(1, farbe(Farbrolle::Gedaempft));
        else
            z->setIcon(1, farbpunkt(rolle(r.ton)));
        for (const Regelzeile::Befund &b : r.befunde) {
            auto *k = new QTreeWidgetItem(z, {b.text});
            k->setData(0, RolleId, b.positionId);
            k->setToolTip(0, b.text);
            k->setFirstColumnSpanned(true);
            k->setForeground(0, farbe(b.verstoss ? Farbrolle::Fehler : Farbrolle::Wartet));
        }
        z->setExpanded(true);
    }
}

void ZeitplanSeite::zeigeRegeln()
{
    if (!m_regelfenster) {
        m_regelfenster = new QDialog(this);
        m_regelfenster->setWindowTitle(tr("Regeln im Zeitplan"));
        auto *l = new QVBoxLayout(m_regelfenster);
        m_regelstand = new QLabel(m_regelfenster);
        m_regelstand->setWordWrap(true);
        l->addWidget(m_regelstand);
        m_regelliste = new QTreeWidget(m_regelfenster);
        m_regelliste->setHeaderLabels({tr("Regel"), tr("Ergebnis"), tr("Quelle")});
        m_regelliste->setAccessibleName(tr("Geprüfte Regeln"));
        m_regelliste->setRootIsDecorated(false);
        m_regelliste->setUniformRowHeights(true);
        m_regelliste->setColumnWidth(0, 470);
        m_regelliste->setColumnWidth(1, 120);
        l->addWidget(m_regelliste, 1);
        auto *hilfe = new QLabel(tr("Geprüft werden die geplanten Zeiten, nach jeder Änderung neu. Eine Zeile anklicken zeigt den Block im Plan."), m_regelfenster);
        hilfe->setWordWrap(true);
        setzeTextrolle(hilfe, Farbrolle::Gedaempft);
        l->addWidget(hilfe);
        auto *k = new QDialogButtonBox(QDialogButtonBox::Close, m_regelfenster);
        connect(k, &QDialogButtonBox::rejected, m_regelfenster, &QDialog::close);
        l->addWidget(k);
        auto zeigen = [this](QTreeWidgetItem *i) {
            if (const int id = i ? i->data(0, RolleId).toInt() : 0; id != 0)
                QMetaObject::invokeMethod(this, [this, id] { // der Tageswechsel füllt die Liste neu
                    if (m_rechnung.zeit(id))
                        zeigePosition(id);
                }, Qt::QueuedConnection);
        };
        connect(m_regelliste, &QTreeWidget::itemClicked, this, zeigen);
        connect(m_regelliste, &QTreeWidget::itemActivated, this, zeigen);
        m_regelfenster->resize(900, 480);
    }
    aktualisiereRegeln();
    m_regelfenster->show();
    m_regelfenster->raise();
    m_regelfenster->activateWindow();
}

bool ZeitplanSeite::optimiere()
{
    if (gesperrt() || tag().isEmpty())
        return false;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const Planoptimierung o = optimiereZeitplan(*m_k.v, tag().toStdString());
    QApplication::restoreOverrideCursor();
    if (!o.besser) {
        melde(Zeitplanstand(texte()).ohneVerbesserung(o), false);
        return false;
    }
    if (!bestaetigt(tr("Neuen Zeitplan übernehmen?"), Zeitplanstand(texte()).frageOptimieren(o), QMessageBox::Yes))
        return false;
    return aendere(tr("Optimieren"), [&](Veranstaltung &v) {
        v.zeitplan = o.plan;
        return true;
    });
}

void ZeitplanSeite::zeigeDisplays()
{
    if (gesperrt())
        return;
    const Anzeigebilder alt = ladeAnzeigebilder(*m_k.v);
    DisplaysDialog dlg(*m_k.v, m_k.webadresse ? m_k.webadresse() : QString(), alt, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    if (const auto h = dlg.hinweise(); h != m_k.v->zeitplan.hinweise)
        aendere(tr("Hinweise für Displays"), [&](Veranstaltung &v) {
            v.zeitplan.hinweise = h;
            return true;
        });
    if (const Anzeigebilder b = dlg.bilder(); b != alt) {
        speichereAnzeigebilder(*m_k.v, b);
        if (m_k.anzeigebilderGewaehlt)
            m_k.anzeigebilderGewaehlt();
    }
}

namespace {

int flaecheDerPosition(const Veranstaltung &v, const Turnier &t, int positionId)
{
    int flaeche = t.flaecheId;
    for (const Zeitplantag &x : v.zeitplan.tage)
        for (const Zeitplanposition &y : x.positionen)
            if (y.id == positionId)
                flaeche = x.flaecheId;
    return flaeche;
}

} // namespace

PositionDialog::PositionDialog(const Veranstaltung &v, const Zeitplanposition &p, const QString &name, QWidget *eltern)
    : QDialog(eltern), m_p(p)
{
    setWindowTitle(tr("Position bearbeiten"));
    auto *layout = new QVBoxLayout(this);
    auto *kopf = new QLabel(name, this);
    kopf->setWordWrap(true);
    setzeTextrolle(kopf, Farbrolle::Keine, true);
    layout->addWidget(kopf);
    auto *form = new QFormLayout;
    layout->addLayout(form);
    const Turnier *t = findeTurnierMitId(v, p.turnierId);
    const Planzeit z = *berechneZeitplan(v).zeit(p.id);
    const bool frei = p.art == Positionsart::FreierBlock;
    if (frei) {
        m_titel = new QLineEdit(qs(p.titel), this);
        form->addRow(tr("Titel"), m_titel);
    }
    if (istRundenblock(p) && t)
        fuegeRundenfelderEin(form, v, *t);
    m_dauer = zahl(1440, frei ? QString() : tr("berechnet"), tr(" min"));
    m_dauer->setValue(p.dauer > 0 ? (p.dauer + 59) / 60 : 0);
    form->addRow(tr("Dauer"), m_dauer);
    if (!frei && p.dauer < 0)
        form->addRow(QString(), new QLabel(tr("Berechnet sind zurzeit %1 Minuten.").arg(minutenText(z.dauer)), this));
    m_nichtVor = new QLineEdit(qs(p.nichtVor), this);
    m_nichtVor->setPlaceholderText(tr("ohne, sonst z. B. 14:00"));
    form->addRow(tr("Nicht vor"), m_nichtVor);
    if (frei)
        fuegeBlockfelderEin(form);
    auto *fehler = new QLabel(this);
    fehler->setWordWrap(true);
    setzeTextrolle(fehler, Farbrolle::Fehler);
    fehler->hide();
    layout->addWidget(fehler);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    layout->addWidget(knoepfe);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(knoepfe, &QDialogButtonBox::accepted, this, [this, fehler] {
        const QString grund = hindernis();
        fehler->setText(kernText(grund));
        fehler->setVisible(!grund.isEmpty());
        if (grund.isEmpty())
            accept();
    });
}

QSpinBox *PositionDialog::zahl(int hoechstens, const QString &nullText, const QString &einheit)
{
    auto *s = new QSpinBox(this);
    s->setRange(0, hoechstens);
    s->setSpecialValueText(nullText);
    s->setSuffix(einheit);
    s->setMinimumWidth(180);
    return s;
}

void PositionDialog::fuegeRundenfelderEin(QFormLayout *form, const Veranstaltung &v, const Turnier &t)
{
    const auto runden = planrunden(v, t);
    const auto r = std::find_if(runden.begin(), runden.end(), [&](const Planrunde &x) { return x.kennung == m_p.runde; });
    m_paare = zahl(99, tr("wie Vorgabe (%1)").arg(zeitvorgabenDesTurniers(v, t, flaecheDerPosition(v, t, m_p.id)).paareJeGruppe));
    m_paare->setValue(m_p.paareJeGruppe);
    form->addRow(tr("Höchstens Paare je Gruppe"), m_paare);
    m_gruppen = zahl(99, tr("berechnet"));
    m_gruppen->setValue(m_p.gruppen);
    form->addRow(tr("Gruppen"), m_gruppen);
    if (r != runden.end() && !r->gruppenJeTanz.empty()) {
        m_paare->setEnabled(false);
        m_gruppen->setEnabled(false);
        form->addRow(QString(), new QLabel(tr("Die Runde ist ausgelost, es gelten ihre Gruppen."), this));
    }
    // Tänze sind nur vor dem Anlegen der Runde Sache des Plans.
    if (m_p.art == Positionsart::Runde && r != runden.end() && r->rundenIndex < 0)
        fuegeTanzwahlEin(form, t, r->taenze);
}

void PositionDialog::fuegeTanzwahlEin(QFormLayout *form, const Turnier &t, const std::vector<std::string> &rundentaenze)
{
    auto *kasten = new QWidget(this);
    auto *g = new QGridLayout(kasten);
    g->setContentsMargins(0, 0, 0, 0);
    m_rundentaenze = rundentaenze;
    for (size_t i = 0; i < t.taenze.size(); ++i) {
        auto *c = new QCheckBox(anzeigeTanz(t.taenze[i]), kasten);
        const auto &gewaehlt = m_p.taenze.empty() ? rundentaenze : m_p.taenze; // ohne Angabe: was die Runde nach dem Regelwerk tanzt
        c->setChecked(std::find(gewaehlt.begin(), gewaehlt.end(), t.taenze[i]) != gewaehlt.end());
        c->setProperty("tanz", qs(t.taenze[i])); // gespeicherter Name, unabhängig von der Anzeigesprache
        g->addWidget(c, static_cast<int>(i) / 3, static_cast<int>(i) % 3);
        m_taenze << c;
    }
    form->addRow(tr("Tänze"), kasten);
}

void PositionDialog::fuegeBlockfelderEin(QFormLayout *form)
{
    m_vonSelbst = new QCheckBox(tr("Beginnt von selbst nach dem Vorgänger"), this);
    m_vonSelbst->setChecked(m_p.startetVonSelbst);
    m_endet = new QCheckBox(tr("Endet von selbst nach der Dauer"), this);
    m_endet->setChecked(m_p.endetVonSelbst);
    form->addRow(tr("Am Turniertag"), m_vonSelbst);
    form->addRow(QString(), m_endet);
    m_mindest = zahl(1440, tr("nicht kürzen"), tr(" min"));
    m_mindest->setValue(m_p.mindestdauer > 0 ? m_p.mindestdauer / 60 : 0);
    m_mindest->setToolTip(tr("So weit darf der Block bei Verspätung schrumpfen, damit sie aufgeholt wird."));
    form->addRow(tr("Bei Verspätung kürzbar bis"), m_mindest);
}

// Was der Übernahme der Eingaben entgegensteht, leer = nichts.
QString PositionDialog::hindernis() const
{
    if (!leseUhrzeit(m_nichtVor->text()))
        return tr("„%1“ ist keine Uhrzeit. Bitte so eingeben: 14:00").arg(m_nichtVor->text());
    if (m_titel && m_titel->text().trimmed().isEmpty())
        return tr("Der Block braucht einen Titel.");
    if (!m_taenze.isEmpty() && std::none_of(m_taenze.begin(), m_taenze.end(), [](const QCheckBox *c) { return c->isChecked(); }))
        return tr("Mindestens ein Tanz muss gewählt sein.");
    return {};
}

Zeitplanposition PositionDialog::ergebnis() const
{
    Zeitplanposition p = m_p;
    const bool frei = p.art == Positionsart::FreierBlock;
    if (m_titel)
        p.titel = m_titel->text().trimmed().toStdString();
    if (m_gruppen)
        p.gruppen = m_gruppen->value();
    if (m_paare)
        p.paareJeGruppe = m_paare->value();
    if (!m_taenze.isEmpty()) {
        std::vector<std::string> gewaehlt;
        bool wieRunde = true;
        for (const QCheckBox *c : m_taenze) {
            const std::string tanz = c->property("tanz").toString().toStdString();
            if (c->isChecked())
                gewaehlt.push_back(tanz);
            wieRunde = wieRunde && c->isChecked() == (std::find(m_rundentaenze.begin(), m_rundentaenze.end(), tanz) != m_rundentaenze.end());
        }
        p.taenze = wieRunde ? std::vector<std::string>{} : gewaehlt; // leer: wie Regelwerk und Turnier
    }
    // Sekunden einer nicht geänderten Dauer behalten (aufgeteilte Runden).
    if (m_dauer->value() != (m_p.dauer > 0 ? (m_p.dauer + 59) / 60 : 0))
        p.dauer = m_dauer->value() > 0 || frei ? m_dauer->value() * 60 : -1;
    p.nichtVor = leseUhrzeit(m_nichtVor->text()).value_or(QString()).toStdString();
    if (frei) {
        p.startetVonSelbst = m_vonSelbst->isChecked();
        p.endetVonSelbst = m_endet->isChecked();
        p.mindestdauer = m_mindest->value() > 0 ? m_mindest->value() * 60 : -1;
    }
    return p;
}

ZeitvorgabenDialog::ZeitvorgabenDialog(const Veranstaltung &v, int turnierId, const QString &name, QWidget *eltern)
    : QDialog(eltern), m_vorgaben(v.zeitplan.vorgaben), m_turnier(turnierId != 0)
{
    setWindowTitle(m_turnier ? tr("Zeitvorgaben – %1").arg(name) : tr("Zeitvorgaben der Veranstaltung"));
    const Turnier *t = findeTurnierMitId(v, turnierId);
    Zeitvorgaben geerbt = m_vorgaben;
    if (t) {
        m_abweichungen = t->zeitvorgaben;
        Turnier ohne = *t; // Vorgabe ohne die Abweichungen dieses Turniers
        ohne.zeitvorgaben = {};
        geerbt = zeitvorgabenDesTurniers(v, ohne);
    }
    auto *layout = new QVBoxLayout(this);
    auto *text = new QLabel(m_turnier ? tr("Nur Angehaktes weicht für dieses Turnier ab, alles andere folgt der Fläche und der Veranstaltung.")
                                      : tr("Gilt für alle Turniere. Abweichungen je Turnier über das Kontextmenü eines Blocks, je Runde über „Bearbeiten“."), this);
    text->setWordWrap(true);
    layout->addWidget(text);
    auto *gitter = new QGridLayout;
    layout->addLayout(gitter);
    auto feld = [&](const QString &name2, int Zeitvorgaben::*wert, std::optional<int> ZeitvorgabenTurnier::*abw, double faktor,
                    int stellen, double von, double bis, const QString &einheit, const QString &hilfe = {}) {
        const int z = static_cast<int>(m_felder.size());
        auto *s = new QDoubleSpinBox(this);
        s->setLocale(anzeigeLocale()); // Komma
        s->setDecimals(stellen);
        s->setSingleStep(stellen > 0 ? 0.1 : 1);
        s->setRange(von, bis);
        s->setSuffix(einheit);
        s->setToolTip(hilfe);
        s->setAccessibleName(name2);
        QCheckBox *c = nullptr;
        const auto eigen = m_abweichungen.*abw;
        s->setValue((m_turnier ? eigen.value_or(geerbt.*wert) : m_vorgaben.*wert) / faktor);
        if (m_turnier) {
            c = new QCheckBox(name2, this);
            c->setChecked(eigen.has_value());
            s->setEnabled(c->isChecked());
            const double vorgabe = geerbt.*wert / faktor;
            connect(c, &QCheckBox::toggled, s, [s, vorgabe](bool an) {
                s->setEnabled(an);
                if (!an)
                    s->setValue(vorgabe);
            });
            gitter->addWidget(c, z, 0);
        } else {
            auto *l = new QLabel(name2, this);
            l->setBuddy(s);
            gitter->addWidget(l, z, 0);
        }
        gitter->addWidget(s, z, 1);
        m_felder.append({wert, abw, s, c, faktor});
    };
    using Z = Zeitvorgaben;
    using A = ZeitvorgabenTurnier;
    const QString je = tr(" min je Tanz und Gruppe"), min = tr(" min");
    feld(tr("Erste Runde"), &Z::faktorErsteRunde, &A::faktorErsteRunde, 60, 2, 0.1, 30, je);
    feld(tr("Zwischenrunden"), &Z::faktorZwischenrunde, &A::faktorZwischenrunde, 60, 2, 0.1, 30, je);
    feld(tr("Endrunde"), &Z::faktorEndrunde, &A::faktorEndrunde, 60, 2, 0.1, 30, je);
    feld(tr("General Look"), &Z::faktorGeneralLook, &A::faktorGeneralLook, 60, 2, 0.1, 30, je);
    feld(tr("Zuschlag Vorstellung (erste Runde)"), &Z::zuschlagVorstellung, &A::zuschlagVorstellung, 60, 1, 0, 120, min);
    feld(tr("Siegerehrung"), &Z::siegerehrung, &A::siegerehrung, 60, 1, 0, 240, min);
    feld(tr("Umziehpause Standard/Latein"), &Z::umziehpause, &A::umziehpause, 60, 0, 0, 120, min,
         tr("Bei Turnieren über Standard und Latein in jeder Runde einmal. Steckt in der Dauer der Runde; je Tanz aufgeteilt ist sie ein eigener Block."));
    feld(tr("Höchstens Paare je Gruppe"), &Z::paareJeGruppe, &A::paareJeGruppe, 1, 0, 1, 99, {},
         m_turnier ? QString() : tr("Gilt für Flächen ohne eigene Höchstzahl (Stammdaten, Flächen)."));
    feld(tr("Aufteilung je Tanz vorschlagen ab"), &Z::aufteilenAbGruppen, &A::aufteilenAbGruppen, 1, 0, 0, 99, tr(" Gruppen"),
         tr("0 = nie vorschlagen"));
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    layout->addWidget(knoepfe);
    connect(knoepfe, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void ZeitvorgabenDialog::accept()
{
    for (const Feld &f : std::as_const(m_felder)) {
        const int wert = static_cast<int>(std::lround(f.feld->value() * f.faktor));
        if (m_turnier)
            m_abweichungen.*f.abweichung = f.abweichend->isChecked() ? std::optional<int>(wert) : std::nullopt;
        else
            m_vorgaben.*f.wert = wert;
    }
    QDialog::accept();
}

} // namespace tz
