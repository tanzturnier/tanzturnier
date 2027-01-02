#include "zeitplanseite.h"

#include "tabellenaufbau.h"
#include "anzeigenamen.h"

#include "gestaltung.h"
#include "sprache.h"
#include "displaysdialog.h"
#include "kern/kombiniert.h"
#include "kern/planoptimierung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "systemfarben.h"
#include "umbruchzeile.h"
#include "systemmeldung.h"
#include "zeitachse.h"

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
#include <QRegularExpression>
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

std::optional<QString> leseUhrzeit(const QString &eingabe)
{
    const QString t = eingabe.trimmed();
    if (t.isEmpty())
        return QString();
    static const QRegularExpression muster(QStringLiteral("^(\\d{1,2})(?:[:.]?(\\d{2}))?$"));
    const auto m = muster.match(t);
    const int h = m.captured(1).toInt(), min = m.captured(2).toInt();
    if (!m.hasMatch() || h > 23 || min > 59)
        return std::nullopt;
    return QStringLiteral("%1:%2").arg(h, 2, 10, QLatin1Char('0')).arg(min, 2, 10, QLatin1Char('0'));
}

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

constexpr int RolleId = Qt::UserRole;          // Positions-ID, 0 = Kopfzeile einer Fläche
constexpr int RolleFlaeche = Qt::UserRole + 1;
constexpr int RolleNutzlast = Qt::UserRole + 2; // Vorrat

enum Spalte { Beginn, Ende, Punkt, Paare, Gruppen, Taenze, Dauer, NichtVor, Bemerkung, Spaltenzahl };

QString uhr(const std::string &iso) { return iso.size() >= 16 ? qs(iso.substr(11, 5)) : QString(); }

// Sekunden ab Mitternacht des Tages; über Mitternacht hinaus größer als 24 h.
int sekundenAmTag(const std::string &iso, const QDate &tag)
{
    const QDateTime z = QDateTime::fromString(qs(iso), Qt::ISODate);
    return static_cast<int>(tag.daysTo(z.date())) * 86400 + z.time().msecsSinceStartOfDay() / 1000;
}

QString minutenText(int sekunden) { return QString::number((sekunden + 59) / 60); }

template <typename V>
auto *findeTurnierMitId(V &v, int id)
{
    const auto it = std::find_if(v.turniere.begin(), v.turniere.end(), [id](const Turnier &t) { return t.id == id; });
    return it == v.turniere.end() ? nullptr : &*it;
}

bool istRunde(const Zeitplanposition &p) { return p.art == Positionsart::Runde || p.art == Positionsart::Tanz; }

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
        QList<int> ids;
        for (const QByteArray &t : e->mimeData()->data(kZeitplanMime).mid(2).split(','))
            ids << t.toInt();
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
    layout->addLayout(kopf);

    m_tage = new QTabBar(this);
    m_tage->setAccessibleName(tr("Tag"));
    m_tage->setExpanding(false);
    m_tage->setDrawBase(false);
    m_tage->setAcceptDrops(true);
    m_tage->setChangeCurrentOnDrag(true); // beim Ziehen über einen Tag wechselt die Ansicht dorthin
    layout->addWidget(m_tage);

    // Befehle: Knöpfe und Tasten, alles auch ohne Maus.
    auto *zeile = new Umbruchzeile; // 15 Knöpfe: auf schmalen Bildschirmen zweizeilig
    auto befehl = [&](const QString &text, const QString &hilfe, const QKeySequence &taste, auto &&f, bool mitAuswahl) {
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
    };
    auto *zurueck = befehl(tr("Widerrufen"), tr("Letzte Änderung am Zeitplan zurücknehmen"), QKeySequence::Undo,
                           [this] { pruefeVerlauf(); m_verlauf->undo(); }, false);
    auto *vor = befehl(tr("Wiederholen"), tr("Zurückgenommene Änderung wiederholen"), QKeySequence::Redo,
                       [this] { pruefeVerlauf(); m_verlauf->redo(); }, false);
    connect(m_verlauf, &QUndoStack::canUndoChanged, zurueck, &QAction::setEnabled);
    connect(m_verlauf, &QUndoStack::canRedoChanged, vor, &QAction::setEnabled);
    zurueck->setEnabled(false);
    vor->setEnabled(false);
    zeile->addSpacing(abstand::kMittel);
    befehl(QStringLiteral("▲"), tr("Nach oben verschieben"), QKeySequence(Qt::ALT | Qt::Key_Up), [this] { verschiebeAuswahl(-1); }, true);
    befehl(QStringLiteral("▼"), tr("Nach unten verschieben"), QKeySequence(Qt::ALT | Qt::Key_Down), [this] { verschiebeAuswahl(1); }, true);
    befehl(QStringLiteral("◀"), tr("Auf die Fläche links verschieben"), QKeySequence(Qt::ALT | Qt::Key_Left), [this] { wechsleFlaeche(-1); }, true);
    befehl(QStringLiteral("▶"), tr("Auf die Fläche rechts verschieben"), QKeySequence(Qt::ALT | Qt::Key_Right), [this] { wechsleFlaeche(1); }, true);
    zeile->addSpacing(abstand::kMittel);
    befehl(tr("Bearbeiten …"), tr("Gruppen, Paare je Gruppe, Tänze, Dauer und „nicht vor“ der gewählten Position"), {},
           [this] { if (!m_auswahl.isEmpty()) bearbeite(m_auswahl.first()); }, true);
    befehl(tr("Aus dem Plan nehmen"), tr("Gewählte Positionen in den Vorrat zurücklegen"), QKeySequence::Delete,
           [this] { entferneAuswahl(); }, true);
    zeile->addSpacing(abstand::kMittel);
    m_start = befehl(tr("Start melden"), tr("Turniertag: Der gewählte Block hat gerade begonnen; der laufende Block der Fläche endet damit"), {},
                     [this] { if (m_auswahl.size() == 1) starte(m_auswahl.first()); }, false);
    m_ende = befehl(tr("Beendet"), tr("Turniertag: Der gewählte Block ist zu Ende, ohne dass schon der nächste beginnt"), {},
                    [this] { if (m_auswahl.size() == 1) beende(m_auswahl.first()); }, false);
    zeile->addSpacing(abstand::kMittel);
    befehl(tr("Zeitvorgaben …"), tr("Minuten je Tanz und Gruppe, Paare je Gruppe, Siegerehrung"), {}, [this] { bearbeiteVorgaben(0); }, false);
    m_optimieren = befehl(tr("Optimieren …"), tr("Den gezeigten Tag so umordnen, dass möglichst wenig Leerlauf bleibt. Eingetragene Uhrzeiten und Pausen gelten weiter."), {},
                          [this] { optimiere(); }, false);
    zeile->addStretch();
    befehl(QStringLiteral("−"), tr("Zeitachse verkleinern"), {}, [this] { m_achse->zoome(1 / 1.25); }, false);
    befehl(QStringLiteral("+"), tr("Zeitachse vergrößern (auch Strg und Mausrad)"), {}, [this] { m_achse->zoome(1.25); }, false);
    layout->addLayout(zeile);

    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    m_meldung->hide();
    layout->addWidget(m_meldung);

    auto *teiler = new QSplitter(Qt::Horizontal, this);
    teiler->setChildrenCollapsible(false);
    auto *links = new QSplitter(Qt::Vertical, teiler);
    links->setChildrenCollapsible(false);
    m_tabelle = new QTableWidget(0, Spaltenzahl, links);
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

    m_unten = new QTabWidget(links);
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
    m_unten->addTab(vorratSeite, QString());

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
    m_unten->addTab(hinweisSeite, QString());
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
    layout->addWidget(teiler, 1);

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
    connect(m_vorrat, &QTreeWidget::itemSelectionChanged, this, [this] {
        const auto l = m_vorrat->selectedItems();
        m_einplanen->setEnabled(!l.isEmpty() && !l.first()->data(0, RolleNutzlast).toByteArray().isEmpty());
    });
    connect(m_einplanen, &QPushButton::clicked, this, &ZeitplanSeite::planeAuswahlEin);
    connect(m_alle, &QPushButton::clicked, this, &ZeitplanSeite::planeAlleEin);
    connect(m_hinweise, &QTreeWidget::itemSelectionChanged, this, [this] {
        const int i = m_hinweise->indexOfTopLevelItem(m_hinweise->currentItem());
        const bool da = i >= 0 && i < m_hinweisliste.size();
        m_vorschlag->setEnabled(da && m_hinweisliste[i].vorschlag);
        m_vorschlag->setText(da && m_hinweisliste[i].vorschlag ? m_hinweisliste[i].knopf : tr("Vorschlag übernehmen"));
        if (da && !m_fuellt && m_hinweisliste[i].positionId != 0) {
            const QString vorher = tag();
            zeigePosition(m_hinweisliste[i].positionId);
            if (tag() != vorher) { // die Liste ist neu gefüllt
                const QSignalBlocker b(m_hinweise);
                m_hinweise->setCurrentItem(m_hinweise->topLevelItem(i));
            }
        }
    });
    connect(m_vorschlag, &QPushButton::clicked, this, [this] {
        const int i = m_hinweise->indexOfTopLevelItem(m_hinweise->currentItem());
        if (i < 0 || i >= m_hinweisliste.size() || !m_hinweisliste[i].vorschlag)
            return;
        const auto f = m_hinweisliste[i].vorschlag;
        aendere(m_hinweisliste[i].knopf, f);
    });
    auto *takt = new QTimer(this);
    takt->setInterval(5000); // die Minute wechselt spätestens fünf Sekunden später
    connect(takt, &QTimer::timeout, this, &ZeitplanSeite::tick);
    takt->start();
    connect(Farbschema::instanz(), &Farbschema::geaendert, this, [this] {
        if (isVisible())
            aktualisiere();
    });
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

bool ZeitplanSeite::wendeAn(const Planstand &s)
{
    if (gesperrt())
        return false;
    Veranstaltung &v = *m_k.v;
    for (Turnier &t : v.turniere) {
        const auto it = s.vorgaben.find(t.id);
        if (it == s.vorgaben.end())
            continue;
        const int flaeche = s.flaechen.at(t.id);
        const bool umzug = flaeche != t.flaecheId && (flaeche == 0 || findeFlaeche(v, flaeche));
        if (it->second == t.zeitvorgaben && !umzug)
            continue;
        if (const QString bei = m_k.turnierBearbeitetVon ? m_k.turnierBearbeitetVon(t.id) : QString(); !bei.isEmpty()) {
            melde((umzug ? tr("Der Saalmonitor von „%1“ zieht nicht mit um, das Turnier wird gerade an Rechner „%2“ bearbeitet.")
                         : tr("Die Zeitvorgaben von „%1“ bleiben, das Turnier wird gerade an Rechner „%2“ bearbeitet."))
                      .arg(turnierName(t.id), bei));
            continue;
        }
        t.zeitvorgaben = it->second;
        if (umzug)
            t.flaecheId = flaeche;
    }
    v.zeitplan = s.plan;
    // Inzwischen gelöschte Turniere und Flächen nicht wiederbeleben.
    std::set<int> turniere, flaechen;
    for (const Zeitplantag &t : v.zeitplan.tage) {
        flaechen.insert(t.flaecheId);
        for (const Zeitplanposition &p : t.positionen)
            if (p.art != Positionsart::FreierBlock)
                turniere.insert(p.turnierId);
    }
    for (int id : turniere)
        if (!findeTurnierMitId(v, id))
            entferneTurnierAusZeitplan(v, id);
    for (int id : flaechen)
        if (id != 0 && !findeFlaeche(v, id))
            entferneFlaecheAusZeitplan(v, id);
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

QString ZeitplanSeite::flaechenName(int id) const
{
    const Flaeche *f = findeFlaeche(*m_k.v, id);
    return f ? tr("Fläche %1").arg(qs(f->kuerzel)) : tr("Ohne Fläche");
}

QString ZeitplanSeite::turnierName(int id) const
{
    const auto &ts = m_k.v->turniere;
    for (size_t i = 0; i < ts.size(); ++i)
        if (ts[i].id == id)
            return anzeigeTitel(ts[i], static_cast<int>(i));
    return tr("Turnier %1").arg(id);
}

QString ZeitplanSeite::positionsName(const Zeitplanposition &p, const Planzeit *z) const
{
    if (p.art == Positionsart::FreierBlock)
        return {};
    if (p.art == Positionsart::Siegerehrung)
        return tr("Siegerehrung");
    QString n = anzeigePlanrunde(*m_k.v, p.turnierId, p.runde, z && z->generalLook);
    if (p.art == Positionsart::Tanz)
        n += QStringLiteral(" – ") + (z && !z->taenze.empty() ? anzeigeTanz(z->taenze.front()) : tr("Tanz %1").arg(p.tanz + 1));
    return n;
}

QString ZeitplanSeite::nennung(int id, const Zeitplanrechnung &e) const
{
    const Zeitplanposition *p = findePosition(m_k.v->zeitplan, id);
    if (!p)
        return {};
    return p->art == Positionsart::FreierBlock ? anzeigeBlocktitel(p->titel) : turnierName(p->turnierId) + QStringLiteral(", ") + positionsName(*p, e.zeit(id));
}

QList<int> ZeitplanSeite::flaechenDesTags() const
{
    QList<int> l;
    for (const Flaeche &f : m_k.v->flaechen)
        l << f.id;
    // „Ohne Fläche“ nur, wenn es keine gibt oder schon etwas dort steht.
    const bool ohne = std::any_of(m_k.v->zeitplan.tage.begin(), m_k.v->zeitplan.tage.end(), [&](const Zeitplantag &t) {
        return t.flaecheId == 0 && qs(t.tag) == tag() && !t.positionen.empty();
    });
    if (l.isEmpty() || ohne)
        l << 0;
    return l;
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

std::pair<std::string, std::string> ZeitplanSeite::zeiten(int id) const
{
    if (const Prognosezeit *l = lauf(id))
        return {l->start, l->ende};
    const Planzeit *z = m_rechnung.zeit(id);
    return z ? std::pair{z->start, z->ende} : std::pair<std::string, std::string>{};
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

// "12 min hinter dem Plan", leer = unbekannt.
QString ZeitplanSeite::verspaetungText(int flaecheId) const
{
    if (m_prognose)
        for (const Flaechenverspaetung &f : m_prognose->flaechen)
            if (f.flaecheId == flaecheId && f.bekannt)
                return f.minuten == 0 ? tr("im Plan")
                       : f.minuten < 0 ? tr("%1 min vor dem Plan").arg(-f.minuten)
                                       : tr("%1 min hinter dem Plan").arg(f.minuten);
    return {};
}

bool ZeitplanSeite::istVerspaetet(int flaecheId) const
{
    return m_prognose && std::any_of(m_prognose->flaechen.begin(), m_prognose->flaechen.end(), [&](const Flaechenverspaetung &f) {
               return f.flaecheId == flaecheId && f.bekannt && f.minuten >= 5; // Schwelle wie in der Übersicht
           });
}

void ZeitplanSeite::fuelleTabelle()
{
    const Zeitplanrechnung &e = m_rechnung;
    const Veranstaltung &v = *m_k.v;
    const int gerollt = m_tabelle->verticalScrollBar()->value();
    const auto wiederRollen = qScopeGuard([&] { m_tabelle->verticalScrollBar()->setValue(gerollt); });
    const Tabellenaufbau aufbau(m_tabelle);
    m_tabelle->setRowCount(0);
    m_tabelle->clearSpans();
    if (tag().isEmpty())
        return;
    int z = 0;
    auto setze = [&](int s, const QString &text, int id, int flaeche, bool bearbeitbar, const QString &hilfe = {}) {
        auto *i = new QTableWidgetItem(text);
        i->setData(RolleId, id);
        i->setData(RolleFlaeche, flaeche);
        i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | (bearbeitbar ? Qt::ItemIsEditable : Qt::NoItemFlags));
        if (s != Punkt && s != Bemerkung)
            i->setTextAlignment(Qt::AlignCenter);
        if (!hilfe.isEmpty())
            i->setToolTip(hilfe);
        m_tabelle->setItem(z, s, i);
        return i;
    };
    for (int fl : flaechenDesTags()) {
        const Zeitplantag *plan = nullptr;
        for (const Zeitplantag &t : v.zeitplan.tage)
            if (qs(t.tag) == tag() && t.flaecheId == fl)
                plan = &t;
        const Planzeit *letzte = plan && !plan->positionen.empty() ? e.zeit(plan->positionen.back().id) : nullptr;
        m_tabelle->insertRow(z);
        for (int s = 0; s < Spaltenzahl; ++s) {
            const Flaeche *f = findeFlaeche(v, fl);
            QTableWidgetItem *i = setze(
                s, s == Beginn ? (plan ? qs(plan->beginn) : QString()) : s == Ende ? (letzte ? uhr(zeiten(letzte->positionId).second) : QString())
                   : s == Punkt ? flaechenName(fl) + (f && f->maxPaare > 0 ? tr(" (höchstens %1 Paare zugleich)").arg(f->maxPaare) : QString())
                                : QString(),
                0, fl, s == Beginn, s == Beginn ? tr("Beginn des Tages auf dieser Fläche, z. B. 09:30") : QString());
            QFont fett = i->font();
            fett.setBold(true);
            i->setFont(fett);
            i->setBackground(flaechenfarbe(Farbrolle::Keine));
            if (s == Bemerkung && plan && !plan->positionen.empty() && plan->beginn.empty()) {
                i->setText(tr("Beginn fehlt, noch keine Uhrzeiten"));
                i->setForeground(farbe(Farbrolle::Wartet));
            } else if (const QString w = verspaetungText(fl); s == Bemerkung && !w.isEmpty()) {
                i->setText(w);
                if (istVerspaetet(fl))
                    i->setForeground(farbe(Farbrolle::Wartet));
            }
        }
        ++z;
        if (!plan)
            continue;
        for (const Zeitplanposition &p : plan->positionen) {
            const Planzeit &t = *e.zeit(p.id);
            m_tabelle->insertRow(z);
            const bool runde = istRunde(p) && !t.ohneRunde;
            const bool frei = p.art == Positionsart::FreierBlock;
            const bool fest = istFest(v, p.id);
            const Prognosezeit *l = lauf(p.id);
            const auto [von, bis] = zeiten(p.id);
            QStringList geplant;
            if (l && !t.start.empty())
                geplant << tr("geplant %1 bis %2").arg(uhr(t.start), uhr(t.ende));
            if (l && !p.veroeffentlicht.empty())
                geplant << tr("veröffentlicht %1").arg(uhr(p.veroeffentlicht));
            setze(Beginn, uhr(von), p.id, fl, false, geplant.join(QStringLiteral(", ")));
            setze(Ende, uhr(bis), p.id, fl, false, geplant.join(QStringLiteral(", ")));
            auto *name = setze(Punkt, frei ? anzeigeBlocktitel(p.titel) : turnierName(p.turnierId) + QStringLiteral(" – ") + positionsName(p, &t), p.id, fl, false);
            name->setToolTip(name->text());
            setze(Paare, !runde ? QString() : t.vorlaeufig ? QStringLiteral("–") : (t.erwartet ? tr("etwa %1") : QStringLiteral("%1")).arg(t.paare), p.id, fl, false,
                  runde && t.vorlaeufig ? tr("Noch zu wenige Meldungen: vorläufig mit der kürzesten Rundenfolge geplant") : QString());
            setze(Gruppen, runde ? QString::number(t.gruppen) : QString(), p.id, fl, runde && !fest,
                  tr("Zahl der Gruppen von Hand; leeren = wieder berechnen"));
            setze(Taenze, runde ? QString::number(t.taenze.size()) : QString(), p.id, fl, false, [&] {
                QStringList l;
                for (const auto &x : t.taenze)
                    l << anzeigeTanz(x);
                return l.join(QStringLiteral(", "));
            }());
            setze(Dauer, minutenText(t.dauer), p.id, fl, !t.ohneRunde && !fest,
                  frei ? tr("Dauer in Minuten") : tr("Dauer in Minuten von Hand; leeren = wieder berechnen"));
            setze(NichtVor, qs(p.nichtVor), p.id, fl, !fest, tr("Frühester Beginn, z. B. 14:00; leeren = ohne"));
            QStringList bemerkung;
            int art = 0;
            for (const Hinweis &h : std::as_const(m_hinweisliste))
                if (h.positionId == p.id && h.art > art)
                    art = h.art;
            if (l && l->stand == Prognosezeit::Stand::Laeuft)
                bemerkung << tr("▶ läuft");
            else if (l && l->stand == Prognosezeit::Stand::Beendet)
                bemerkung << (!l->ende.empty() ? tr("✓ beendet") : frei ? tr("übersprungen") : tr("✓ vorbei, Zeit nicht gemeldet"));
            else if (fest)
                bemerkung << tr("begonnen");
            if (l && l->geschaetzt)
                bemerkung << tr("Beginn geschätzt");
            if (t.ohneRunde)
                bemerkung << tr("entfällt nach heutigem Stand");
            if (art > 0)
                bemerkung << (art == 2 ? tr("⚠ Verstoß, siehe Hinweise") : tr("⚠ siehe Hinweise"));
            if (p.gruppen > 0 && runde)
                bemerkung << tr("Gruppen von Hand");
            else if (p.paareJeGruppe > 0 && runde)
                bemerkung << tr("höchstens %1 Paare je Gruppe").arg(p.paareJeGruppe);
            if (p.dauer >= 0 && !frei)
                bemerkung << tr("Dauer von Hand");
            if (p.art == Positionsart::Runde && !t.ohneRunde && hatSektionswechsel(t.taenze))
                if (const int s = zeitvorgabenDesTurniers(v, *findeTurnierMitId(v, p.turnierId), fl).umziehpause; s > 0)
                    bemerkung << tr("mit %1 min Umziehpause").arg(minutenText(s));
            auto *b = setze(Bemerkung, bemerkung.join(QStringLiteral(" · ")), p.id, fl, false, bemerkung.join(QStringLiteral(" · ")));
            if (art > 0)
                b->setForeground(farbe(art == 2 ? Farbrolle::Fehler : Farbrolle::Wartet));
            if (l && l->stand == Prognosezeit::Stand::Laeuft)
                for (int s = 0; s < Spaltenzahl; ++s) {
                    QFont fett = m_tabelle->item(z, s)->font();
                    fett.setBold(true);
                    m_tabelle->item(z, s)->setFont(fett);
                }
            else if (t.ohneRunde || frei || (l && l->stand == Prognosezeit::Stand::Beendet))
                for (int s = 0; s < Spaltenzahl; ++s)
                    if (s != Bemerkung || t.ohneRunde)
                        m_tabelle->item(z, s)->setForeground(farbe(Farbrolle::Gedaempft));
            ++z;
        }
    }
}

void ZeitplanSeite::fuelleAchse()
{
    const Zeitplanrechnung &e = m_rechnung;
    const Veranstaltung &v = *m_k.v;
    QList<Achsenspalte> spalten;
    QList<Achsenblock> bloecke;
    if (tag().isEmpty()) {
        m_achse->setzeDaten({}, {});
        m_achse->setzeJetzt({});
        return;
    }
    const QDate d = QDate::fromString(tag(), Qt::ISODate);
    const auto flaechen = flaechenDesTags();
    // Ohne Beginn eines Plans: Blöcke ab dem frühesten Beginn des Tages, Uhrzeiten zeigt die Tabelle nicht.
    int ersatz = 48 * 3600;
    for (const Zeitplantag &t : v.zeitplan.tage)
        if (qs(t.tag) == tag() && !t.positionen.empty())
            if (const auto *x = e.zeit(t.positionen.front().id); !x->start.empty())
                ersatz = std::min(ersatz, sekundenAmTag(x->start, d));
    if (ersatz == 48 * 3600)
        ersatz = 9 * 3600;
    // Farbe je Turnier nach der Lage in der Turnierliste: bleibt beim Verschieben gleich.
    QHash<int, int> farbe;
    for (const Turnier &t : v.turniere)
        farbe.insert(t.id, static_cast<int>(farbe.size()));
    for (int s = 0; s < flaechen.size(); ++s) {
        const Zeitplantag *plan = nullptr;
        for (const Zeitplantag &t : v.zeitplan.tage)
            if (qs(t.tag) == tag() && t.flaecheId == flaechen[s])
                plan = &t;
        QString titel = flaechenName(flaechen[s]);
        if (plan && !plan->positionen.empty() && plan->beginn.empty())
            titel += tr(" – Beginn fehlt");
        Achsenspalte spalte{flaechen[s], titel, {}, istVerspaetet(flaechen[s])};
        if (m_prognose)
            for (const Flaechenverspaetung &f : m_prognose->flaechen)
                if (f.flaecheId == flaechen[s] && f.bekannt)
                    spalte.verspaetung = tr("%1 min").arg((f.minuten < 0 ? QStringLiteral("−") : f.minuten > 0 ? QStringLiteral("+") : QStringLiteral("±"))
                                                          + QString::number(std::abs(f.minuten)));
        spalten.append(spalte);
        if (!plan)
            continue;
        int laufend = ersatz;
        for (const Zeitplanposition &p : plan->positionen) {
            const Planzeit &t = *e.zeit(p.id);
            Achsenblock b;
            b.id = p.id;
            b.spalte = s;
            const bool frei = p.art == Positionsart::FreierBlock;
            b.titel = frei ? anzeigeBlocktitel(p.titel) : turnierName(p.turnierId);
            b.zeile = positionsName(p, &t);
            b.farbe = frei ? -1 : farbe.value(p.turnierId);
            const Prognosezeit *l = lauf(p.id);
            const auto [von, bis] = zeiten(p.id);
            if (l && l->stand == Prognosezeit::Stand::Beendet && von.empty())
                continue; // übersprungen, steht nur in der Tabelle
            b.start = von.empty() ? laufend : sekundenAmTag(von, d);
            b.dauer = von.empty() || bis.empty() ? t.dauer : sekundenAmTag(bis, d) - b.start;
            if (l)
                b.lauf = l->stand == Prognosezeit::Stand::Laeuft    ? Achsenblock::Lauf::Laeuft
                         : l->stand == Prognosezeit::Stand::Beendet ? Achsenblock::Lauf::Beendet
                                                                    : Achsenblock::Lauf::Offen;
            laufend = b.start + b.dauer;
            if (!p.veroeffentlicht.empty() && !von.empty() && qs(p.veroeffentlicht).startsWith(tag())
                && std::abs(sekundenAmTag(p.veroeffentlicht, d) - b.start) >= 60)
                b.schatten = sekundenAmTag(p.veroeffentlicht, d);
            b.fest = istFest(v, p.id) || b.lauf != Achsenblock::Lauf::Offen;
            b.entfallen = t.ohneRunde;
            QStringList h{b.zeile.isEmpty() ? b.titel : b.titel + QStringLiteral(", ") + b.zeile};
            if (!von.empty())
                h << (b.lauf == Achsenblock::Lauf::Laeuft    ? tr("läuft seit %1, voraussichtlich bis %2")
                      : b.lauf == Achsenblock::Lauf::Beendet ? tr("%1 bis %2, beendet")
                      : l                                    ? tr("voraussichtlich %1 bis %2")
                                                             : tr("%1 bis %2")).arg(uhr(von), uhr(bis))
                         + tr(", %1 Minuten").arg(minutenText(b.dauer))
                         + (l && l->geschaetzt ? tr(", Beginn geschätzt") : QString());
            else
                h << tr("%1 Minuten").arg(minutenText(t.dauer));
            if (istRunde(p) && !t.ohneRunde)
                h << (t.vorlaeufig ? tr("Noch zu wenige Meldungen: vorläufig mit der kürzesten Rundenfolge geplant") : (t.erwartet ? tr("etwa %1 Paare erwartet, %2 Gruppen, %3 Tänze") : tr("%1 Paare, %2 Gruppen, %3 Tänze")).arg(t.paare).arg(t.gruppen).arg(t.taenze.size()));
            if (!p.nichtVor.empty())
                h << tr("nicht vor %1").arg(qs(p.nichtVor));
            if (b.schatten)
                h << tr("veröffentlicht: %1").arg(uhr(p.veroeffentlicht));
            for (const Hinweis &x : std::as_const(m_hinweisliste))
                if (x.positionId == p.id) {
                    h << QStringLiteral("⚠ ") + (x.text.isEmpty() ? tr("gleichzeitig mit einem anderen Turnier derselben Personen") : x.text);
                    if (x.art > 0)
                        b.warnung = std::max(b.warnung, x.art == 2 ? Achsenblock::Warnung::Hart : Achsenblock::Warnung::Weich);
                }
            b.hinweis = h.join(QLatin1Char('\n'));
            bloecke.append(b);
        }
    }
    // Vorgezogene und nachgeholte Blöcke stehen dort, wo sie wirklich liegen.
    if (m_prognose)
        std::stable_sort(bloecke.begin(), bloecke.end(), [](const Achsenblock &a, const Achsenblock &b) {
            return std::pair(a.spalte, a.start) < std::pair(b.spalte, b.start);
        });
    m_achse->setzeDaten(spalten, bloecke);
    const std::string uhrzeit = jetzt();
    const int sek = sekundenAmTag(uhrzeit, d);
    m_achse->setzeJetzt(m_prognose && sek >= 0 && sek < 30 * 3600 ? std::optional(sek) : std::nullopt);
}

void ZeitplanSeite::fuelleVorrat()
{
    const Veranstaltung &v = *m_k.v;
    const QByteArray gewaehlt = m_vorrat->currentItem() ? m_vorrat->currentItem()->data(0, RolleNutzlast).toByteArray() : QByteArray();
    m_vorrat->clear();
    auto eintrag = [&](QTreeWidgetItem *eltern, const QString &text, const QByteArray &nutzlast) {
        auto *i = eltern ? new QTreeWidgetItem(eltern, {text}) : new QTreeWidgetItem(m_vorrat, {text});
        i->setData(0, RolleNutzlast, nutzlast);
        i->setFlags(Qt::ItemIsEnabled | (nutzlast.isEmpty() ? Qt::NoItemFlags : Qt::ItemIsSelectable | Qt::ItemIsDragEnabled));
        i->setToolTip(0, text);
        if (nutzlast.isEmpty() && !eltern && text.contains(QStringLiteral(" – noch keine")))
            i->setForeground(0, farbe(Farbrolle::Gedaempft));
        if (!nutzlast.isEmpty() && nutzlast == gewaehlt)
            m_vorrat->setCurrentItem(i);
        return i;
    };
    int offen = 0, ganze = 0;
    for (size_t n = 0; n < v.turniere.size(); ++n) {
        const Turnier &t = v.turniere[n];
        const auto runden = planrunden(v, t);
        const auto fehlt = positionenDesTurniers(v, t.id);
        if (fehlt.empty() && !runden.empty())
            continue;
        QString text = anzeigeTitel(t, static_cast<int>(n));
        const QDate d = QDate::fromString(qs(t.datum), Qt::ISODate);
        QStringList wann;
        if (d.isValid())
            wann << anzeigeLocale().toString(d, datumsmuster(QStringLiteral("ddd dd.MM.")));
        if (!t.uhrzeit.empty())
            wann << qs(t.uhrzeit);
        if (runden.empty()) {
            if (t.ablauf.zustand == Ablaufzustand::Ausgefallen || t.ablauf.zustand == Ablaufzustand::Abgeschlossen)
                continue;
            eintrag(nullptr, text + tr(" – noch keine Runden berechenbar"), {})
                ->setToolTip(0, tr("Zu wenige Paare nach dem Check-in, Teil eines kombinierten Turniers oder keine Rundentabelle im "
                                   "Regelwerk. Hier hilft ein eigener Block."));
            continue;
        }
        ++offen;
        const bool ganz = fehlt.size() == runden.size() + 1;
        ganze += ganz;
        if (!wann.isEmpty())
            text += QStringLiteral(" (%1)").arg(wann.join(QStringLiteral(", ")));
        const QByteArray nr = QByteArray::number(t.id);
        auto *oben = eintrag(nullptr, ganz ? text : text + tr(" – teilweise"), ganz ? "t:" + nr : QByteArray());
        for (const Zeitplanposition &p : fehlt) {
            const auto r = std::find_if(runden.begin(), runden.end(), [&](const Planrunde &x) { return x.kennung == p.runde; });
            const bool runde = p.art == Positionsart::Runde && r != runden.end();
            eintrag(oben, !runde ? tr("Siegerehrung") : r->vorlaeufig ? anzeigePlanrunde(v, t.id, p.runde, r->generalLook)
                          : (r->erwartet ? tr("%1, etwa %2 Paare") : tr("%1, %2 Paare")).arg(anzeigePlanrunde(v, t.id, p.runde, r->generalLook)).arg(r->paare),
                    "r:" + nr + ":" + QByteArray::fromStdString(p.runde));
        }
        oben->setExpanded(!ganz);
    }
    auto *bloecke = eintrag(nullptr, tr("Freie Blöcke"), {});
    // Gespeichert wird der deutsche Titel: Pausen und die englischen Anzeigen
    // (kern/programm.cpp, blockTitel) erkennen ihn wieder.
    for (const auto &[titel, minuten] : std::initializer_list<std::pair<const char *, int>>{
             {QT_TR_NOOP("Pause"), 15}, {QT_TR_NOOP("Ehrung"), 10}, {QT_TR_NOOP("Eintanzen"), 30}, {QT_TR_NOOP("Show"), 15},
             {QT_TR_NOOP("Eigener Block"), 15}})
        eintrag(bloecke, tr("%1, %2 Minuten").arg(tr(titel)).arg(minuten),
                "b:" + QByteArray::number(minuten) + ":" + QByteArray(titel));
    bloecke->setExpanded(true);
    m_unten->setTabText(0, offen > 0 ? tr("Noch nicht eingeplant (%1)").arg(offen) : tr("Vorrat"));
    m_alle->setEnabled(ganze > 0);
    m_einplanen->setEnabled(m_vorrat->currentItem() && !m_vorrat->selectedItems().isEmpty());
}

QString ZeitplanSeite::verstossText(const Planverstoss &x) const
{
    const auto &ts = m_k.v->turniere;
    const auto t = std::find_if(ts.begin(), ts.end(), [&](const Turnier &y) { return y.id == x.turnierId; });
    // Mit Artikel: „die Endrunde“, „das Halbfinale“.
    const auto name = [&](const std::string &runde, bool dativ) {
        return runde.empty() ? (dativ ? tr("der Siegerehrung") : tr("die Siegerehrung"))
                             : t == ts.end() ? anzeigeRundeMitArtikel(planrundenName(runde), dativ)
                                             : anzeigePlanrundeMitArtikel(*m_k.v, *t, runde, dativ);
    };
    if (x.art == Planverstoss::Art::Pause)
        return tr("%1: Vor %2 liegen nur %3 von %4 Minuten Pflichtpause.")
            .arg(turnierName(x.turnierId), name(x.runde, true)).arg(x.istMinuten).arg(x.sollMinuten);
    const Zeitplanposition *vor = findePosition(m_k.v->zeitplan, x.vorherigeId);
    QString runde = name(x.runde, false);
    runde[0] = runde[0].toUpper();
    return tr("%1: %2 beginnt, bevor %3 zu Ende ist.").arg(turnierName(x.turnierId), runde, vor ? name(vor->runde, false) : tr("die Runde davor"));
}

void ZeitplanSeite::fuelleHinweise()
{
    const Zeitplanrechnung &e = m_rechnung;
    const Veranstaltung &v = *m_k.v;
    const auto *aktuell = m_hinweise->currentItem();
    const QString vorher = aktuell ? aktuell->text(0) : QString();
    m_hinweisliste.clear();
    m_pruefung = pruefePlanregeln(v);
    for (const Regelergebnis &r : m_pruefung)
        for (const Planbefund &b : r.befunde)
            if (r.regel != Planregel::Gleichzeitig) // unten, mit Namen
                m_hinweisliste.append({QStringLiteral("%1: %2").arg(nennung(b.positionId, e), kernText(b.text)), b.positionId, {}, {}, b.verstoss ? 2 : 1});
    // Je Turnierpaar ein Eintrag, gekennzeichnet werden alle betroffenen Blöcke.
    std::map<std::pair<int, int>, std::pair<qsizetype, int>> paare; // → Zeile, weitere Stellen
    for (const Planueberschneidung &u : pruefeUeberschneidungen(v)) {
        const Zeitplanposition *pa = findePosition(v.zeitplan, u.positionA), *pb = findePosition(v.zeitplan, u.positionB);
        const auto [neu, erster] = paare.try_emplace(std::minmax({pa->turnierId, pb->turnierId}), m_hinweisliste.size(), 0);
        if (!erster) {
            ++neu->second.second;
            m_hinweisliste.append({{}, u.positionA, {}, {}, 1});
            m_hinweisliste.append({{}, u.positionB, {}, {}, 1});
            continue;
        }
        QStringList wer;
        for (int id : u.wertungsrichterIds)
            if (const Wertungsrichter *w = findeWertungsrichter(v, id))
                wer << tr("WR %1").arg(w->name.empty() ? qs(w->kennung) : qs(w->name));
        for (int id : u.starterIds)
            if (const Starter *s = findeStarter(v, id))
                wer << paarName(*s);
        const QString text = tr("%1 und %2 laufen gleichzeitig, beide brauchen: %3")
                                 .arg(nennung(u.positionA, e), nennung(u.positionB, e),
                                      wer.size() > 3 ? wer.mid(0, 3).join(QStringLiteral(", ")) + tr(" und %1 weitere").arg(wer.size() - 3)
                                                     : wer.join(QStringLiteral(", ")));
        m_hinweisliste.append({text, u.positionA, {}, {}, 1});
        m_hinweisliste.append({{}, u.positionB, {}, {}, 1}); // nur Kennzeichen am zweiten Block
    }
    for (const auto &[turniere, stelle] : paare)
        if (stelle.second > 0)
            m_hinweisliste[stelle.first].text += stelle.second == 1 ? tr(" (und an einer weiteren Stelle)")
                                                                    : tr(" (und an %1 weiteren Stellen)").arg(stelle.second);
    for (const Planabweichung &a : pruefeZeitplan(v)) {
        const QString runde = a.runde.empty() ? tr("Siegerehrung") : anzeigePlanrunde(v, a.turnierId, a.runde) + (a.tanz >= 0 ? tr(", Tanz %1").arg(a.tanz + 1) : QString());
        const bool fehlt = a.art == Planabweichung::Art::Fehlt;
        m_hinweisliste.append({(fehlt ? tr("%1: Die Meldungen ergeben jetzt auch „%2“, im Plan fehlt sie.")
                                      : tr("%1: „%2“ entfällt nach den heutigen Meldungen."))
                                   .arg(turnierName(a.turnierId), runde),
                               fehlt ? a.nachPositionId : a.positionId, fehlt ? tr("In den Plan einfügen") : tr("Aus dem Plan nehmen"),
                               [a](Veranstaltung &x) { return uebernimmAbweichung(x, a); }, 0});
    }
    for (const Planzeit &z : e.zeiten)
        if (z.aufteilungVorgeschlagen)
            m_hinweisliste.append({tr("%1: %2 Gruppen, je Tanz in eigene Blöcke aufteilen?").arg(nennung(z.positionId, e)).arg(z.gruppen),
                                   z.positionId, tr("Je Tanz aufteilen"),
                                   [id = z.positionId](Veranstaltung &x) { return teileJeTanz(x, id); }, 0});
    // Turnier steht im Plan auf anderem Tag oder anderer Fläche als in den Turnierdaten.
    std::set<int> genannt;
    for (const Zeitplantag &t : v.zeitplan.tage)
        for (const Zeitplanposition &p : t.positionen) {
            const Turnier *x = p.art == Positionsart::FreierBlock ? nullptr : findeTurnierMitId(v, p.turnierId);
            if (!x || !genannt.insert(p.turnierId).second)
                continue; // nur die erste Position zählt, das ist der Turnierbeginn
            QStringList anders;
            if (x->flaecheId != 0 && x->flaecheId != t.flaecheId)
                anders << flaechenName(x->flaecheId);
            if (!x->datum.empty() && x->datum != t.tag)
                anders << anzeigeLocale().toString(QDate::fromString(qs(x->datum), Qt::ISODate), datumsmuster(QStringLiteral("dddd, dd.MM.")));
            if (!anders.isEmpty())
                m_hinweisliste.append({tr("%1: In den Turnierdaten steht noch %2. Danach richten sich Saalmonitor und Tablet.")
                                           .arg(turnierName(p.turnierId), anders.join(QStringLiteral(", "))),
                                       p.id, {}, {}, 0});
        }

    m_hinweise->clear();
    int anzahl = 0, ernst = 0;
    QList<Hinweis> kennzeichen; // ohne Text, gehören nicht in die Liste
    for (qsizetype i = 0; i < m_hinweisliste.size();) {
        const Hinweis &h = m_hinweisliste[i];
        if (h.text.isEmpty()) {
            kennzeichen << m_hinweisliste.takeAt(i);
            continue;
        }
        auto *z = new QTreeWidgetItem(m_hinweise, {(h.art == 2 ? tr("Verstoß: ") : h.art == 1 ? tr("Achtung: ") : h.vorschlag ? tr("Vorschlag: ") : tr("Hinweis: ")) + h.text});
        z->setToolTip(0, kernText(h.text));
        if (h.art > 0)
            z->setForeground(0, farbe(h.art == 2 ? Farbrolle::Fehler : Farbrolle::Wartet));
        ernst = std::max(ernst, h.art);
        if (z->text(0) == vorher)
            m_hinweise->setCurrentItem(z);
        ++anzahl;
        ++i;
    }
    m_hinweisliste += kennzeichen; // hinten, damit die Zeilen zu den Einträgen passen
    m_unten->setTabText(1, anzahl > 0 ? tr("Hinweise (%1)").arg(anzahl) : tr("Hinweise"));
    m_unten->setTabIcon(1, ernst > 0 ? farbpunkt(ernst == 2 ? Farbrolle::Fehler : Farbrolle::Wartet) : QIcon());
    const int i = m_hinweise->indexOfTopLevelItem(m_hinweise->currentItem());
    const bool mitVorschlag = i >= 0 && !m_hinweise->selectedItems().isEmpty() && m_hinweisliste[i].vorschlag;
    m_vorschlag->setEnabled(mitVorschlag);
    m_vorschlag->setText(mitVorschlag ? m_hinweisliste[i].knopf : tr("Vorschlag übernehmen"));
}

void ZeitplanSeite::aktualisiereStand()
{
    const Zeitplan &z = m_k.v->zeitplan;
    const bool leer = std::all_of(z.tage.begin(), z.tage.end(), [](const Zeitplantag &t) { return t.positionen.empty(); });
    m_veroeffentlichen->setEnabled(!leer);
    m_drucken->setEnabled(!leer);
    aktualisiereRegeln();
    QString text;
    Farbrolle rolle = Farbrolle::Gedaempft;
    if (m_tage->count() == 0) {
        text = tr("Zuerst das Datum der Veranstaltung oder eines Turniers eintragen.");
        rolle = Farbrolle::Wartet;
    } else if (leer) {
        text = tr("Noch leer. Turniere aus „Noch nicht eingeplant“ auf die Zeitachse ziehen oder alle auf einmal einplanen.");
    } else if (z.veroeffentlichtUm.empty()) {
        text = tr("Entwurf");
    } else {
        const QString um = anzeigeLocale().toString(QDateTime::fromString(qs(z.veroeffentlichtUm), Qt::ISODate), datumsmuster(QStringLiteral("dd.MM.yyyy, HH:mm")));
        const bool anders = abweichendVomVeroeffentlichten(*m_k.v);
        text = anders ? tr("Geändert seit der Veröffentlichung am %1").arg(um) : tr("Veröffentlicht am %1").arg(um);
        rolle = anders ? Farbrolle::Wartet : Farbrolle::Erfolg;
    }
    if (m_prognose)
        text += tr(" · Turniertag: Ist-Zeiten und Prognose, Stand %1 Uhr").arg(uhr(m_minute));
    m_stand->setText(text);
    m_stand->setWordWrap(true);
    setzeTextrolle(m_stand, rolle);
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
        auto abgelehnt = [&](const QString &grund) {
            aktualisiere();
            melde(kernText(grund));
        };
        if (spalte == Beginn || spalte == NichtVor) {
            const auto u = leseUhrzeit(text);
            if (!u) {
                abgelehnt(tr("„%1“ ist keine Uhrzeit. Bitte so eingeben: 09:30").arg(text));
                return;
            }
            aendere(spalte == Beginn ? tr("Beginn ändern") : tr("„Nicht vor“ ändern"), [&](Veranstaltung &v) {
                if (spalte == Beginn) {
                    zeitplantag(v.zeitplan, t, fl).beginn = u->toStdString();
                } else if (Zeitplanposition *p = findePosition(v.zeitplan, id)) {
                    p->nichtVor = u->toStdString();
                }
                return true;
            });
            return;
        }
        bool ok = true;
        const int n = text.isEmpty() ? -1 : text.toInt(&ok);
        const Zeitplanposition *p = findePosition(m_k.v->zeitplan, id);
        if (!p)
            return;
        const bool gruppen = spalte == Gruppen;
        const bool frei = p->art == Positionsart::FreierBlock;
        if (!ok || (!text.isEmpty() && (n < (gruppen ? 1 : 0) || n > (gruppen ? 99 : 1440))) || (text.isEmpty() && frei)) {
            abgelehnt(gruppen ? tr("Bitte eine Zahl von 1 bis 99 eingeben oder das Feld leeren.")
                              : tr("Bitte die Dauer in ganzen Minuten eingeben."));
            return;
        }
        aendere(gruppen ? tr("Gruppen ändern") : tr("Dauer ändern"), [&](Veranstaltung &v) {
            Zeitplanposition *x = findePosition(v.zeitplan, id);
            if (gruppen)
                x->gruppen = std::max(0, n);
            else
                x->dauer = n < 0 ? -1 : n * 60;
            return true;
        });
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
    int flaeche = flaechenDesTags().value(0), vor = 0;
    for (const Zeitplantag &t : m_k.v->zeitplan.tage)
        for (size_t i = 0; i < t.positionen.size(); ++i)
            if (!m_auswahl.isEmpty() && t.positionen[i].id == m_auswahl.last() && qs(t.tag) == tag()) {
                flaeche = t.flaecheId;
                vor = i + 1 < t.positionen.size() ? t.positionen[i + 1].id : 0;
            }
    if (const QString grund = pruefeAblage(n, flaeche, vor); !grund.isEmpty())
        melde(kernText(grund));
    else
        legeAb(n, flaeche, vor);
}

int ZeitplanSeite::teilweiseGewaehlt(const QList<int> &ids, int flaecheId) const
{
    // Wechselt eine Runde Fläche oder Tag, ohne dass ihr ganzes Turnier gewählt ist?
    int turnier = 0;
    bool wechselt = false;
    for (const Zeitplantag &t : m_k.v->zeitplan.tage)
        for (const Zeitplanposition &p : t.positionen)
            if (ids.contains(p.id) && p.art != Positionsart::FreierBlock) {
                if (turnier != 0 && turnier != p.turnierId)
                    return 0; // mehrere Turniere: es gilt die Auswahl
                turnier = p.turnierId;
                wechselt = wechselt || t.flaecheId != flaecheId || qs(t.tag) != tag();
            }
    if (!wechselt)
        return 0;
    for (const Zeitplantag &t : m_k.v->zeitplan.tage)
        for (const Zeitplanposition &p : t.positionen)
            if (p.art != Positionsart::FreierBlock && p.turnierId == turnier && !ids.contains(p.id))
                return turnier;
    return 0;
}

std::optional<Veranstaltung> ZeitplanSeite::probe(const QByteArray &nutzlast, int flaecheId, int vorId, bool ganzesTurnier,
                                                  QString *grund) const
{
    auto abgelehnt = [&](const QString &g) {
        *grund = g;
        return std::nullopt;
    };
    const std::string t = tag().toStdString();
    if (t.empty())
        return abgelehnt(tr("Kein Tag gewählt."));
    const QString festgrund = tr("Dahinter hat schon etwas begonnen.");
    Veranstaltung v = *m_k.v;
    const QList<QByteArray> teile = nutzlast.split(':');
    const QByteArray art = teile.value(0);
    if (art == "p") {
        QList<int> ids;
        for (const QByteArray &x : teile.value(1).split(','))
            ids << x.toInt();
        std::vector<int> l(ids.begin(), ids.end());
        if (ganzesTurnier)
            if (const int turnierId = teilweiseGewaehlt(ids, flaecheId)) {
                l = positionenMitPausen(v.zeitplan, turnierId);
                for (int id : ids) // mitgewählte freie Blöcke
                    if (std::find(l.begin(), l.end(), id) == l.end())
                        l.push_back(id);
            }
        for (int id : l)
            if (istFest(v, id))
                return abgelehnt(tr("Begonnene Blöcke lassen sich nicht verschieben."));
        if (!verschiebePositionen(v, l, t, flaecheId, vorId))
            return abgelehnt(festgrund);
    } else if (art == "t") {
        const int ab = naechstePositionId(v.zeitplan);
        if (!planeTurnierEin(v, teile.value(1).toInt(), t, flaecheId))
            return abgelehnt(tr("Das Turnier ist schon eingeplant oder hat keine Runden."));
        std::vector<int> l;
        for (int id = ab; id < naechstePositionId(v.zeitplan); ++id)
            l.push_back(id);
        if (!verschiebePositionen(v, l, t, flaecheId, vorId))
            return abgelehnt(festgrund);
    } else {
        Zeitplanposition p;
        if (art == "r") {
            p.turnierId = teile.value(1).toInt();
            p.runde = teile.value(2).toStdString();
            const auto offen = positionenDesTurniers(v, p.turnierId);
            const auto it = std::find_if(offen.begin(), offen.end(), [&](const Zeitplanposition &x) { return x.runde == p.runde; });
            if (it == offen.end())
                return abgelehnt(tr("Die Runde ist schon eingeplant."));
            p = *it;
        } else if (art == "b") {
            p.art = Positionsart::FreierBlock;
            p.dauer = teile.value(1).toInt() * 60;
            p.titel = teile.mid(2).join(':').toStdString();
            p.startetVonSelbst = p.endetVonSelbst = p.titel == "Pause";
        } else {
            return abgelehnt(tr("Unbekannter Inhalt."));
        }
        if (fuegePositionEin(v, p, t, flaecheId, vorId) == 0)
            return abgelehnt(festgrund);
    }
    if (const auto x = neuerVerstoss(*m_k.v, v))
        return abgelehnt(verstossText(*x));
    return v;
}

QString ZeitplanSeite::pruefeAblage(const QByteArray &nutzlast, int flaecheId, int vorId) const
{
    QString grund, zweiter;
    if (probe(nutzlast, flaecheId, vorId, false, &grund))
        return {};
    // Vielleicht geht es mit dem ganzen Turnier; gefragt wird beim Ablegen.
    if (nutzlast.startsWith("p:") && probe(nutzlast, flaecheId, vorId, true, &zweiter))
        return {};
    return grund;
}

std::map<int, int> ZeitplanSeite::frageSaalmonitor(const Zeitplan &neu, QString *gesperrt)
{
    const Veranstaltung &v = *m_k.v;
    const auto flaechenVon = [](const Zeitplan &z) {
        std::map<int, std::set<int>> l;
        for (const Zeitplantag &t : z.tage)
            for (const Zeitplanposition &p : t.positionen)
                if (p.art != Positionsart::FreierBlock)
                    l[p.turnierId].insert(t.flaecheId);
        return l;
    };
    const auto vorher = flaechenVon(v.zeitplan);
    std::map<int, int> umzug;
    QStringList namen;
    std::set<int> ziele;
    for (const auto &[id, flaechen] : flaechenVon(neu)) {
        const auto alt = vorher.find(id);
        const int ziel = *flaechen.begin();
        if (flaechen.size() != 1 || ziel == 0 || (alt != vorher.end() && alt->second == flaechen))
            continue; // läuft in mehreren Sälen oder bleibt, wo es war
        const Turnier *t = findeTurnierMitId(v, id);
        if (!t)
            continue;
        std::vector<const Turnier *> alle = partnerturniere(v, *t); // stehen nicht selbst im Plan
        alle.insert(alle.begin(), t);
        for (const Turnier *x : alle) {
            if (x->flaecheId == 0 || x->flaecheId == ziel)
                continue;
            if (const QString bei = m_k.turnierBearbeitetVon ? m_k.turnierBearbeitetVon(x->id) : QString(); !bei.isEmpty()) {
                *gesperrt = tr("Der Saalmonitor von „%1“ zieht nicht mit um, das Turnier wird gerade an Rechner „%2“ bearbeitet.")
                                .arg(turnierName(x->id), bei);
                continue;
            }
            umzug[x->id] = ziel;
            namen << turnierName(x->id);
            ziele.insert(ziel);
        }
    }
    if (umzug.empty())
        return {};
    const QString titel = tr("Saalmonitor mit umziehen?");
    const QString text = tr("Soll der Saalmonitor mit auf %1 umziehen? Er zeigt diese Turniere sonst weiter im bisherigen Saal, ebenso das Tablet der Turnierleitung:")
                             .arg(flaechenName(*ziele.begin()))
                         + QStringLiteral("\n\n") + namen.join(QLatin1Char('\n'));
    if (m_frage ? !m_frage(titel, text)
                : Systemmeldung::question(this, titel, text, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) != QMessageBox::Yes)
        return {};
    return umzug;
}

void ZeitplanSeite::legeAb(const QByteArray &nutzlast, int flaecheId, int vorId)
{
    if (gesperrt())
        return;
    bool ganz = false;
    QList<int> ids;
    if (nutzlast.startsWith("p:")) {
        for (const QByteArray &x : nutzlast.mid(2).split(','))
            ids << x.toInt();
        if (const int turnierId = teilweiseGewaehlt(ids, flaecheId)) {
            QString grund;
            const bool einzeln = probe(nutzlast, flaecheId, vorId, false, &grund).has_value();
            const QString frage = tr("Soll das ganze Turnier „%1“ wechseln oder nur die Auswahl?").arg(turnierName(turnierId))
                                  + (einzeln ? QString() : QStringLiteral("\n\n") + tr("Nur die Auswahl geht hier nicht: %1").arg(grund));
            Umfang u = Umfang::Abbruch;
            if (m_umfang) {
                u = m_umfang(frage);
            } else {
                QMessageBox box(QMessageBox::Question, tr("Fläche oder Tag wechseln"), frage, QMessageBox::NoButton, this);
                auto *alles = box.addButton(tr("Ganzes Turnier"), QMessageBox::AcceptRole);
                QPushButton *teil = einzeln ? box.addButton(tr("Nur die Auswahl"), QMessageBox::ActionRole) : nullptr;
                box.setDefaultButton(box.addButton(tr("Abbrechen"), QMessageBox::RejectRole));
                Systemmeldung::zeige(box, tr("Fläche oder Tag wechseln"));
                u = box.clickedButton() == alles ? Umfang::GanzesTurnier : teil && box.clickedButton() == teil ? Umfang::NurRunde : Umfang::Abbruch;
            }
            if (u == Umfang::Abbruch)
                return;
            ganz = u == Umfang::GanzesTurnier;
        }
    }
    QString grund;
    auto neu = probe(nutzlast, flaecheId, vorId, ganz, &grund);
    if (!neu) {
        melde(kernText(grund));
        return;
    }
    QString monitorGesperrt;
    const auto umzug = frageSaalmonitor(neu->zeitplan, &monitorGesperrt);
    // Während der Frage kann im Netz etwas dazugekommen sein.
    neu = probe(nutzlast, flaecheId, vorId, ganz, &grund);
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
    // Nächste Stelle in der Richtung, an der die Auswahl als Ganzes stehen kann.
    for (const Zeitplantag &t : m_k.v->zeitplan.tage) {
        const auto &l = t.positionen;
        int erste = -1, letzte = -1;
        for (int i = 0; i < static_cast<int>(l.size()); ++i)
            if (m_auswahl.contains(l[static_cast<size_t>(i)].id)) {
                erste = erste < 0 ? i : erste;
                letzte = i;
            }
        if (erste < 0)
            continue;
        const int n = static_cast<int>(l.size());
        int vor = 0;
        if (schritt < 0) {
            if (erste == 0)
                return;
            vor = l[static_cast<size_t>(erste - 1)].id;
        } else {
            if (letzte + 1 >= n)
                return;
            vor = letzte + 2 < n ? l[static_cast<size_t>(letzte + 2)].id : 0;
        }
        QStringList ids;
        for (const Zeitplanposition &p : l)
            if (m_auswahl.contains(p.id))
                ids << QString::number(p.id);
        const QByteArray n2 = "p:" + ids.join(QLatin1Char(',')).toUtf8();
        const int flaeche = t.flaecheId;
        QString grund;
        if (!probe(n2, flaeche, vor, false, &grund))
            melde(kernText(grund));
        else
            legeAb(n2, flaeche, vor);
        return;
    }
}

void ZeitplanSeite::wechsleFlaeche(int richtung)
{
    if (m_auswahl.isEmpty())
        return;
    const auto flaechen = flaechenDesTags();
    int von = -1;
    std::string start;
    const Zeitplanrechnung e = berechneZeitplan(*m_k.v);
    QStringList ids;
    for (const Zeitplantag &t : m_k.v->zeitplan.tage)
        for (const Zeitplanposition &p : t.positionen)
            if (m_auswahl.contains(p.id)) {
                ids << QString::number(p.id);
                if (von < 0) {
                    von = static_cast<int>(flaechen.indexOf(t.flaecheId));
                    start = e.zeit(p.id)->start;
                }
            }
    const int nach = von + richtung;
    if (von < 0 || nach < 0 || nach >= flaechen.size())
        return;
    // Gleiche Uhrzeit: vor den ersten Block, der dort nicht früher beginnt.
    int vor = 0;
    for (const Zeitplantag &t : m_k.v->zeitplan.tage)
        if (qs(t.tag) == tag() && t.flaecheId == flaechen[nach])
            for (const Zeitplanposition &p : t.positionen)
                if (vor == 0 && !start.empty() && e.zeit(p.id)->start >= start && !istFest(*m_k.v, p.id))
                    vor = p.id;
    const QByteArray n = "p:" + ids.join(QLatin1Char(',')).toUtf8();
    if (const QString grund = pruefeAblage(n, flaechen[nach], vor); !grund.isEmpty())
        melde(kernText(grund));
    else
        legeAb(n, flaechen[nach], vor);
}

// Ist-Zeiten stehen nicht im Verlauf: zurück geht es über „Start zurücknehmen“.
bool ZeitplanSeite::aendereIstzeit(int id, const std::function<bool(Veranstaltung &)> &f)
{
    const Zeitplanposition *p = findePosition(m_k.v->zeitplan, id);
    if (!p || gesperrt())
        return false;
    if (p->art != Positionsart::FreierBlock && m_k.turnierBearbeitetVon)
        if (const QString bei = m_k.turnierBearbeitetVon(p->turnierId); !bei.isEmpty()) {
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

void ZeitplanSeite::zeigeMenue(int id, const QPoint &wo)
{
    const Zeitplanposition *p = findePosition(m_k.v->zeitplan, id);
    if (!p)
        return;
    if (!m_auswahl.contains(id))
        uebernimmAuswahl({id});
    QMenu m(this);
    if (startHindernis(*m_k.v, id, jetzt()).empty())
        m.addAction(tr("Start melden"), this, [this, id] { starte(id); });
    if (const Prognosezeit *l = lauf(id); l && l->stand == Prognosezeit::Stand::Laeuft)
        m.addAction(tr("Beendet"), this, [this, id] { beende(id); });
    if (const Istzeit *i = istzeitDerPosition(*m_k.v, id); i && !i->start.empty())
        m.addAction(tr("Start zurücknehmen"), this, [this, id] { nimmZurueck(id); });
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
    if (p->art != Positionsart::FreierBlock) {
        const int turnierId = p->turnierId;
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
    PositionDialog d(*m_k.v, *p, nennung(id, berechneZeitplan(*m_k.v)), this);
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
    if (turnierId != 0 && m_k.turnierBearbeitetVon)
        if (const QString bei = m_k.turnierBearbeitetVon(turnierId); !bei.isEmpty()) {
            melde(tr("Das Turnier wird gerade an Rechner „%1“ bearbeitet.").arg(bei));
            return;
        }
    ZeitvorgabenDialog d(*m_k.v, turnierId, turnierId ? turnierName(turnierId) : QString(), this);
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
    const int fehler = zaehleBefunde(pruefePlanregeln(*m_k.v)).verstoesse;
    QString text = tr("Die geplanten Zeiten werden festgeschrieben. Am Turniertag wird die Verspätung an ihnen gemessen. "
                      "Der Plan lässt sich danach weiter ändern.");
    if (!m_k.v->zeitplan.veroeffentlichtUm.empty())
        text += QStringLiteral("\n\n") + tr("Die bisher veröffentlichten Zeiten werden ersetzt.");
    if (fehler > 0)
        text += QStringLiteral("\n\n") + tr("Achtung: Der Plan verstößt an %1 Stellen gegen die Regeln, siehe „Hinweise“.").arg(fehler);
    const QString titel = tr("Zeitplan veröffentlichen?");
    if (m_frage ? !m_frage(titel, text)
                : Systemmeldung::question(this, titel, text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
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
    const Befundzahl n = zaehleBefunde(m_pruefung);
    const auto belegt = [](const Zeitplantag &t) { return !t.positionen.empty(); };
    const auto &tage = m_k.v->zeitplan.tage;
    const bool leer = std::none_of(tage.begin(), tage.end(), belegt);
    const bool ohneBeginn = std::any_of(tage.begin(), tage.end(), [&](const Zeitplantag &t) { return belegt(t) && t.beginn.empty(); });
    auto hinweise = [](int z) { return z == 1 ? tr("1 Hinweis") : tr("%1 Hinweise").arg(z); };
    QString text = tr("Regeln eingehalten");
    Farbrolle rolle = Farbrolle::Erfolg;
    if (leer) {
        text = tr("Regeln prüfen");
    } else if (n.verstoesse > 0) {
        text = n.verstoesse == 1 ? tr("1 Regelverstoß") : tr("%1 Regelverstöße").arg(n.verstoesse);
        rolle = Farbrolle::Fehler;
    } else if (ohneBeginn) {
        text = tr("Regeln: Beginn fehlt");
        rolle = Farbrolle::Wartet;
    } else if (n.hinweise > 0) {
        text = tr("Regeln: %1").arg(hinweise(n.hinweise));
        rolle = Farbrolle::Wartet;
    }
    m_regeln->setEnabled(!leer);
    m_regeln->setText(text);
    m_regeln->setIcon(leer ? QIcon() : farbpunkt(rolle));
    m_optimieren->setEnabled(!leer);
    if (!m_regelfenster)
        return;

    m_regelstand->setText(leer               ? tr("Der Zeitplan ist leer.")
                          : n.verstoesse > 0 ? (n.hinweise > 0 ? tr("%1 und %2.").arg(text, hinweise(n.hinweise)) : text + QLatin1Char('.'))
                          : ohneBeginn       ? tr("Für mindestens eine Fläche fehlt der Beginn, ihre Zeiten sind nicht geprüft.")
                          : n.hinweise > 0   ? tr("Kein Regelverstoß, aber %1.").arg(hinweise(n.hinweise))
                                             : tr("Alle Regeln sind eingehalten."));
    setzeTextrolle(m_regelstand, leer ? Farbrolle::Gedaempft : rolle, true);
    m_regelliste->clear();
    for (const Regelergebnis &r : m_pruefung) {
        const bool verstoss = std::any_of(r.befunde.begin(), r.befunde.end(), [](const Planbefund &b) { return b.verstoss; });
        const QString stand = r.geprueft == 0 && r.befunde.empty() ? tr("trifft nicht zu")
                              : r.befunde.empty()                  ? tr("eingehalten")
                              : verstoss                           ? tr("Verstoß")
                                                                   : tr("Hinweis");
        auto *z = new QTreeWidgetItem(m_regelliste, {kernText(r.name), stand, kernText(r.fundstelle)});
        z->setFlags(Qt::ItemIsEnabled);
        for (int s = 0; s < 3; ++s)
            z->setToolTip(s, z->text(s));
        if (r.geprueft > 0 || !r.befunde.empty())
            z->setIcon(1, farbpunkt(r.befunde.empty() ? Farbrolle::Erfolg : verstoss ? Farbrolle::Fehler : Farbrolle::Wartet));
        else
            z->setForeground(1, farbe(Farbrolle::Gedaempft));
        for (const Planbefund &b : r.befunde) {
            const QString t = QStringLiteral("%1: %2").arg(nennung(b.positionId, m_rechnung), kernText(b.text));
            auto *k = new QTreeWidgetItem(z, {t});
            k->setData(0, RolleId, b.positionId);
            k->setToolTip(0, t);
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
    QStringList warten;
    for (const Wartezeit &w : o.warten)
        warten << tr("%1 Uhr %2 (%3 min)").arg(qs(w.uhrzeit), nennung(w.positionId, m_rechnung)).arg(w.minuten);
    if (warten.size() > 6)
        warten = warten.mid(0, 6) << tr("%1 weitere").arg(o.warten.size() - 6);
    const QString leerlauf = warten.isEmpty() ? QString() : tr("Leerlauf bleibt vor eingetragenen Uhrzeiten: %1.").arg(warten.join(QStringLiteral(", ")));
    if (!o.besser) {
        melde(tr("Kein besserer Plan: %1 %2").arg(kernText(o.grund), leerlauf).trimmed(), false);
        return false;
    }
    QStringList text;
    for (const Flaechenvergleich &x : o.flaechen)
        text << tr("%1: Ende %2 statt %3 Uhr, Leerlauf %4 statt %5 Minuten")
                    .arg(flaechenName(x.flaecheId), uhr(x.endeNachher), uhr(x.endeVorher)).arg(x.leerlaufNachher).arg(x.leerlaufVorher);
    QStringList spaeter;
    const auto wieder = std::count_if(o.feste.begin(), o.feste.end(), [](const Zeitverschiebung &z) { return z.spaeterNachher == 0; });
    if (wieder > 0)
        text << (wieder == 1 ? tr("Eine eingetragene Uhrzeit, die bisher überzogen war, wird wieder eingehalten.")
                             : tr("%1 eingetragene Uhrzeiten, die bisher überzogen waren, werden wieder eingehalten.").arg(wieder));
    if (!leerlauf.isEmpty())
        text << leerlauf;
    for (const Zeitverschiebung &z : o.feste)
        if (z.spaeterNachher > 0)
            spaeter << tr("%1: eingetragen %2 Uhr, beginnt %3 Minuten später (bisher %4)")
                           .arg(nennung(z.positionId, m_rechnung), qs(z.soll)).arg(z.spaeterNachher).arg(z.spaeterVorher);
    if (!spaeter.isEmpty())
        text << QString() << tr("Achtung, diese eingetragenen Uhrzeiten lassen sich nicht halten:") << spaeter;
    Veranstaltung neu = *m_k.v;
    neu.zeitplan = o.plan;
    const Befundzahl n = zaehleBefunde(pruefePlanregeln(neu));
    text << QString()
         << (n.verstoesse > 0 ? tr("Im ganzen Plan bleiben %1 Regelverstöße, siehe „Hinweise“.").arg(n.verstoesse)
                              : tr("Alle Pflichtregeln sind eingehalten."))
         << tr("Die Reihenfolge der Blöcke ändert sich. „Widerrufen“ stellt den alten Plan wieder her.");
    if (!m_k.v->zeitplan.veroeffentlichtUm.empty())
        text << QString() << tr("Der Zeitplan ist schon veröffentlicht. Die neuen Zeiten gelten nach außen erst, wenn du erneut veröffentlichst.");
    const QString titel = tr("Neuen Zeitplan übernehmen?"), frage = text.join(QLatin1Char('\n'));
    if (m_frage ? !m_frage(titel, frage)
                : Systemmeldung::question(this, titel, frage, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) != QMessageBox::Yes)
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
    auto zahl = [&](int hoechstens, const QString &nullText, const QString &einheit = {}) {
        auto *s = new QSpinBox(this);
        s->setRange(0, hoechstens);
        s->setSpecialValueText(nullText);
        s->setSuffix(einheit);
        s->setMinimumWidth(180);
        return s;
    };
    const Turnier *t = findeTurnierMitId(v, p.turnierId);
    const Planzeit z = *berechneZeitplan(v).zeit(p.id);
    if (p.art == Positionsart::FreierBlock) {
        m_titel = new QLineEdit(qs(p.titel), this);
        form->addRow(tr("Titel"), m_titel);
    }
    if (istRunde(p) && t) {
        const auto runden = planrunden(v, *t);
        const auto r = std::find_if(runden.begin(), runden.end(), [&](const Planrunde &x) { return x.kennung == p.runde; });
        int flaeche = t->flaecheId;
        for (const Zeitplantag &x : v.zeitplan.tage)
            for (const Zeitplanposition &y : x.positionen)
                if (y.id == p.id)
                    flaeche = x.flaecheId;
        m_paare = zahl(99, tr("wie Vorgabe (%1)").arg(zeitvorgabenDesTurniers(v, *t, flaeche).paareJeGruppe));
        m_paare->setValue(p.paareJeGruppe);
        form->addRow(tr("Höchstens Paare je Gruppe"), m_paare);
        m_gruppen = zahl(99, tr("berechnet"));
        m_gruppen->setValue(p.gruppen);
        form->addRow(tr("Gruppen"), m_gruppen);
        if (r != runden.end() && !r->gruppenJeTanz.empty()) {
            m_paare->setEnabled(false);
            m_gruppen->setEnabled(false);
            form->addRow(QString(), new QLabel(tr("Die Runde ist ausgelost, es gelten ihre Gruppen."), this));
        }
        // Tänze sind nur vor dem Anlegen der Runde Sache des Plans.
        if (p.art == Positionsart::Runde && r != runden.end() && r->rundenIndex < 0) {
            auto *kasten = new QWidget(this);
            auto *g = new QGridLayout(kasten);
            g->setContentsMargins(0, 0, 0, 0);
            m_rundentaenze = r->taenze;
            for (size_t i = 0; i < t->taenze.size(); ++i) {
                auto *c = new QCheckBox(anzeigeTanz(t->taenze[i]), kasten);
                const auto &gewaehlt = p.taenze.empty() ? r->taenze : p.taenze; // ohne Angabe: was die Runde nach dem Regelwerk tanzt
                c->setChecked(std::find(gewaehlt.begin(), gewaehlt.end(), t->taenze[i]) != gewaehlt.end());
                c->setProperty("tanz", qs(t->taenze[i])); // gespeicherter Name, unabhängig von der Anzeigesprache
                g->addWidget(c, static_cast<int>(i) / 3, static_cast<int>(i) % 3);
                m_taenze << c;
            }
            form->addRow(tr("Tänze"), kasten);
        }
    }
    const bool frei = p.art == Positionsart::FreierBlock;
    m_dauer = zahl(1440, frei ? QString() : tr("berechnet"), tr(" min"));
    m_dauer->setValue(p.dauer > 0 ? (p.dauer + 59) / 60 : 0);
    form->addRow(tr("Dauer"), m_dauer);
    if (!frei && p.dauer < 0)
        form->addRow(QString(), new QLabel(tr("Berechnet sind zurzeit %1 Minuten.").arg(minutenText(z.dauer)), this));
    m_nichtVor = new QLineEdit(qs(p.nichtVor), this);
    m_nichtVor->setPlaceholderText(tr("ohne, sonst z. B. 14:00"));
    form->addRow(tr("Nicht vor"), m_nichtVor);
    if (frei) {
        m_vonSelbst = new QCheckBox(tr("Beginnt von selbst nach dem Vorgänger"), this);
        m_vonSelbst->setChecked(p.startetVonSelbst);
        m_endet = new QCheckBox(tr("Endet von selbst nach der Dauer"), this);
        m_endet->setChecked(p.endetVonSelbst);
        form->addRow(tr("Am Turniertag"), m_vonSelbst);
        form->addRow(QString(), m_endet);
        m_mindest = zahl(1440, tr("nicht kürzen"), tr(" min"));
        m_mindest->setValue(p.mindestdauer > 0 ? p.mindestdauer / 60 : 0);
        m_mindest->setToolTip(tr("So weit darf der Block bei Verspätung schrumpfen, damit sie aufgeholt wird."));
        form->addRow(tr("Bei Verspätung kürzbar bis"), m_mindest);
    }
    auto *fehler = new QLabel(this);
    fehler->setWordWrap(true);
    setzeTextrolle(fehler, Farbrolle::Fehler);
    fehler->hide();
    layout->addWidget(fehler);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    layout->addWidget(knoepfe);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(knoepfe, &QDialogButtonBox::accepted, this, [this, fehler] {
        QString grund;
        if (!leseUhrzeit(m_nichtVor->text()))
            grund = tr("„%1“ ist keine Uhrzeit. Bitte so eingeben: 14:00").arg(m_nichtVor->text());
        else if (m_titel && m_titel->text().trimmed().isEmpty())
            grund = tr("Der Block braucht einen Titel.");
        else if (!m_taenze.isEmpty() && std::none_of(m_taenze.begin(), m_taenze.end(), [](const QCheckBox *c) { return c->isChecked(); }))
            grund = tr("Mindestens ein Tanz muss gewählt sein.");
        fehler->setText(kernText(grund));
        fehler->setVisible(!grund.isEmpty());
        if (grund.isEmpty())
            accept();
    });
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
