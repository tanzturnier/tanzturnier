#include "personalplanseite.h"

#include "tabellenaufbau.h"
#include "anzeigenamen.h"
#include "esvlizenzen.h"
#include "kern/auswertung.h"
#include "kern/kombiniert.h"
#include "kern/satz.h"
#include "gestaltung.h"
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "wdsflizenzen.h"
#include "zeitplanseite.h" // leseUhrzeit()

#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFile>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTabWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <map>
#include <optional>
#include <set>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

constexpr int RolleId = Qt::UserRole, RollePlan = Qt::UserRole + 1;

enum TSpalte { TBeginn, TEnde, TFlaeche, TTurnier, TRichter, TLeitung, TStand, TAnzahl };
enum KSpalte { KUrteil, KName, KEinsaetze, KBemerkung, KLizenz, KZeit, KVerein, KAnzahl };
enum PSpalte { PName, PAufgabe, PVerein, PLizenz, PZeit, PEinsaetze, PAnzahl };

QTableWidgetItem *zelle(const QString &text, Qt::Alignment a = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    i->setTextAlignment(a);
    return i;
}

QTableWidget *tabelle(QWidget *eltern, const QStringList &kopf, const QString &name, int dehnbar)
{
    auto *t = new QTableWidget(0, static_cast<int>(kopf.size()), eltern);
    t->setHorizontalHeaderLabels(kopf);
    t->setAccessibleName(name);
    t->verticalHeader()->hide();
    t->setAlternatingRowColors(true);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setWordWrap(false);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(dehnbar, QHeaderView::Stretch);
    return t;
}

QString vereinText(const Verein &v)
{
    return v.ltv.empty() ? qs(v.name) : QStringLiteral("%1 (%2)").arg(qs(v.name), qs(v.ltv));
}

// Zeile zu einer ID; -1 = nicht (mehr) da.
int zeileMit(const QTableWidget *t, int id)
{
    for (int z = 0; z < t->rowCount(); ++z)
        if (t->item(z, 0)->data(RolleId).toInt() == id)
            return z;
    return -1;
}

// Lizenzen laut ESV und WDSF in einer Spalte.
template <typename P> QString lizenzenText(const P &p, const QDate &tag)
{
    QStringList t{esvLizenztext(p.esvLizenzen)};
    if (wdsfStandGilt(p))
        t << QStringLiteral("WDSF: %1").arg(wdsfAmtslizenztext(p.wdsfLizenzen, tag));
    t.removeAll(QString());
    return t.join(QStringLiteral(" · "));
}

} // namespace

namespace {

// Der an der Person gespeicherte Stand (mit Ablauf und Sperren) gilt so lange wie ein Bestand und geht einem älteren vor.
template <typename P> bool wdsfFrisch(const P &p)
{
    return wdsfStandGilt(p) && QDate::fromString(QString::fromStdString(p.wdsfLizenzen.abgerufen), Qt::ISODate).addDays(WdsfBestand::gueltigTage) >= QDate::currentDate();
}

EsvLizenzstand esvLizenzstand(const EsvBestand &b, const std::string &dtvId, int jahr)
{
    EsvLizenzstand s;
    if (!b.hatLizenztraeger() || (jahr > 0 && b.lizenzjahr() != jahr))
        return s;
    s.abgerufen = b.lizenzstand().toString(Qt::ISODate).toStdString();
    s.jahr = b.lizenzjahr();
    const EsvLizenztraeger *l = b.lizenztraeger(QString::fromStdString(dtvId).trimmed());
    s.unbekannt = !l;
    if (l)
        for (const QString &x : l->lizenzen)
            s.lizenzen.push_back(x.toStdString());
    return s;
}

// Der gültige Bestand der WDSF auf diesem Rechner; leer = keiner.
std::shared_ptr<WdsfBestand> wdsfBestandVonHier()
{
    const auto ort = wdsfBestandDatei();
    auto wdsf = std::make_shared<WdsfBestand>();
    if (!QFile::exists(ort) || !ladeWdsfBestand(*wdsf, ort) || wdsf->abgelaufen())
        wdsf.reset();
    return wdsf;
}

// Eine Probe nur mit dieser Person: Die Prüfung der WDSF arbeitet auf Turnieren.
struct WdsfProbe {
    Veranstaltung v;
    WdsfBestand einzeln;
    bool eigener = false; // der Stand an der Person gilt, nicht der Bestand

    template <typename P> void nimm(const P &p, const WdsfBestand *wdsf)
    {
        eigener = wdsfFrisch(p) && (!wdsf || QDate::fromString(QString::fromStdString(p.wdsfLizenzen.abgerufen), Qt::ISODate) >= wdsf->stand.date());
        if (eigener && !p.wdsfLizenzen.unbekannt)
            einzeln.personen << wdsfPersonAus(p.wdsfLizenzen, QString::fromStdString(p.name));
        einzeln.indiziere();
    }
};

WdsfProbe wdsfProbe(const Veranstaltung &v, const Turnier &t, Planrolle r, int id, const WdsfBestand *wdsf)
{
    WdsfProbe w;
    w.einzeln.vollstaendig = false;
    Turnier probe;
    probe.id = t.id;
    probe.turnierform = t.turnierform;
    probe.zulassung = t.zulassung;
    probe.datum = t.datum;
    if (r == Planrolle::Wertungsrichter) {
        if (const Wertungsrichter *x = findeWertungsrichter(v, id)) {
            w.v.wertungsrichter.push_back(*x);
            w.nimm(*x, wdsf);
        }
        probe.wertungsrichterIds = {id};
    } else {
        if (const Funktionaer *x = findeFunktionaer(v, id)) {
            w.v.funktionaere.push_back(*x);
            w.nimm(*x, wdsf);
        }
        if (r == Planrolle::Chairperson)
            probe.rollen.chairmanId = id;
        else
            probe.rollen.musikIds.push_back(id);
    }
    w.v.turniere.push_back(probe);
    return w;
}

Eignungsbefund wdsfBefund(const Veranstaltung &v, const Turnier &t, Planrolle r, int id, const WdsfBestand *wdsf)
{
    const WdsfProbe w = wdsfProbe(v, t, r, id, wdsf);
    Eignungsbefund b;
    if (!w.eigener && !wdsf) {
        b.stufe = Eignungsstufe::Klaeren;
        b.text = satz("WDSF-Lizenz nicht geprüft: kein gültiger Bestand der WDSF auf diesem Rechner");
        return b;
    }
    b.text = satz("WDSF-Lizenz gültig");
    for (const WdsfLizenzbefund &f : pruefeWdsfLizenzen(w.v, {}, w.eigener ? w.einzeln : *wdsf).befunde) {
        b.stufe = f.stufe == WdsfBefundstufe::Fehler    ? Eignungsstufe::Nein
                  : f.stufe == WdsfBefundstufe::Hinweis ? Eignungsstufe::Klaeren
                                                        : Eignungsstufe::Passt;
        if (!f.texte.isEmpty())
            b.text = f.texte.join(QLatin1Char(' ')).toStdString();
    }
    return b;
}

} // namespace

Lizenzquellen lizenzquellen(const Veranstaltung &v)
{
    Lizenzquellen q;
    auto esv = std::make_shared<std::optional<EsvBestand>>();
    q.esv = [esv](const std::string &dtvId, int jahr) {
        if (!*esv)
            *esv = esvBestand();
        return esvLizenzstand(**esv, dtvId, jahr);
    };
    if (wdsfTurniereZurPruefung(v).isEmpty())
        return q;
    const auto wdsf = wdsfBestandVonHier();
    const auto frisch = [](const auto &p) { return wdsfFrisch(p); };
    if (!wdsf && std::none_of(v.wertungsrichter.begin(), v.wertungsrichter.end(), frisch)
        && std::none_of(v.funktionaere.begin(), v.funktionaere.end(), frisch))
        return q;
    q.wdsf = [wdsf, &v](const Turnier &t, Planrolle r, int id) { return wdsfBefund(v, t, r, id, wdsf.get()); };
    return q;
}

QColor eignungsfarbe(Eignungsstufe s)
{
    return farbe(s == Eignungsstufe::Passt ? Farbrolle::Erfolg : s == Eignungsstufe::Klaeren ? Farbrolle::Wartet : Farbrolle::Fehler);
}

// ---------------------------------------------------------------------------
// Seite
// ---------------------------------------------------------------------------

PersonalplanSeite::PersonalplanSeite(Kontext &k, QWidget *eltern) : Seite(k, eltern)
{
    auto *layout = new QVBoxLayout(this);
    auto *kopf = new QHBoxLayout;
    kopf->addWidget(ueberschrift(tr("Personalplanung")));
    kopf->addSpacing(abstand::kMittel);
    m_stand = new QLabel(this);
    m_stand->setObjectName(QStringLiteral("personalStand"));
    kopf->addWidget(m_stand, 1);
    layout->addLayout(kopf);
    m_meldung = new QLabel(this);
    m_meldung->setObjectName(QStringLiteral("personalMeldung"));
    m_meldung->setWordWrap(true);
    m_meldung->hide();
    layout->addWidget(m_meldung);

    m_reiter = new QTabWidget(this);
    auto *turniere = new QWidget(m_reiter);
    baueTurniere(turniere);
    m_reiter->addTab(turniere, tr("Turniere"));
    auto *personen = new QWidget(m_reiter);
    bauePersonen(personen);
    m_reiter->addTab(personen, tr("Personen und Verfügbarkeit"));
    layout->addWidget(m_reiter, 1);
}

void PersonalplanSeite::baueTurniere(QWidget *seite)
{
    auto *layout = new QVBoxLayout(seite);
    auto *teiler = new QSplitter(Qt::Horizontal, seite);
    teiler->setChildrenCollapsible(false);
    layout->addWidget(teiler);
    baueTurnierliste(teiler);

    auto *rechts = new QWidget(teiler);
    auto *rl = new QVBoxLayout(rechts);
    rl->setContentsMargins(abstand::kKlein, 0, 0, 0);
    m_titel = new QLabel(rechts);
    m_titel->setWordWrap(true);
    setzeTextrolle(m_titel, Farbrolle::Keine, true);
    rl->addWidget(m_titel);
    m_bedarf = new QLabel(rechts);
    m_bedarf->setObjectName(QStringLiteral("personalBedarf"));
    m_bedarf->setWordWrap(true);
    rl->addWidget(m_bedarf);
    auto *senkrecht = new QSplitter(Qt::Vertical, rechts);
    senkrecht->setChildrenCollapsible(false);
    rl->addWidget(senkrecht, 1);
    baueBesetzung(senkrecht);
    baueKandidaten(senkrecht);

    teiler->setStretchFactor(0, 1);
    teiler->setStretchFactor(1, 1);
    teiler->setSizes({520, 480});
    senkrecht->setStretchFactor(0, 2);
    senkrecht->setStretchFactor(1, 3);

    verbindeTurniere();
    verbindeKandidaten();
}

void PersonalplanSeite::baueTurnierliste(QWidget *teiler)
{
    auto *links = new QWidget(teiler);
    auto *ll = new QVBoxLayout(links);
    ll->setContentsMargins(0, 0, abstand::kKlein, 0);
    auto *filter = new QHBoxLayout;
    m_tag = new QComboBox(links);
    m_tag->setAccessibleName(tr("Tag"));
    filter->addWidget(m_tag);
    m_nurOffene = new QCheckBox(tr("nur offene"), links);
    m_nurOffene->setToolTip(tr("Turniere, in denen jemand fehlt oder eine Einteilung nicht passt"));
    filter->addWidget(m_nurOffene);
    filter->addStretch();
    ll->addLayout(filter);
    m_turniere = tabelle(links, {tr("Beginn"), tr("Ende"), tr("Fläche"), tr("Turnier"), tr("WR"), tr("Leitung"), tr("Stand")}, tr("Turniere"), TTurnier);
    m_turniere->horizontalHeaderItem(TRichter)->setToolTip(tr("Eingeteilte Wertungsrichter von der vorgesehenen Zahl"));
    m_turniere->horizontalHeaderItem(TBeginn)->setToolTip(tr("Aus dem Zeitplan; „~“: noch nicht eingeplant, Dauer geschätzt"));
    ll->addWidget(m_turniere, 1);
}

void PersonalplanSeite::baueBesetzung(QWidget *senkrecht)
{
    auto *oben = new QWidget(senkrecht);
    auto *ol = new QVBoxLayout(oben);
    ol->setContentsMargins(0, 0, 0, 0);
    m_besetzung = new QTreeWidget(oben);
    m_besetzung->setHeaderLabels({tr("Eingeteilt"), QString(), tr("Bemerkung")});
    m_besetzung->setAccessibleName(tr("Eingeteilt"));
    m_besetzung->setRootIsDecorated(false);
    m_besetzung->header()->setStretchLastSection(true);
    ol->addWidget(m_besetzung, 1);
    m_herausnehmen = knopf(tr("Herausnehmen"), oben);
    m_herausnehmen->setToolTip(tr("Die gewählte Person aus diesem Turnier nehmen. Wer sie ersetzen soll, wird unten gewählt."));
    auto *oz = new QHBoxLayout;
    oz->addWidget(m_herausnehmen);
    oz->addStretch();
    ol->addLayout(oz);
}

void PersonalplanSeite::baueKandidaten(QWidget *senkrecht)
{
    auto *unten = new QWidget(senkrecht);
    auto *ul = new QVBoxLayout(unten);
    ul->setContentsMargins(0, 0, 0, 0);
    auto *wahl = new QHBoxLayout;
    wahl->addWidget(new QLabel(tr("Wer kann als"), unten));
    m_rolle = new QComboBox(unten);
    m_rolle->setObjectName(QStringLiteral("personalRolle"));
    m_rolle->setAccessibleName(tr("Aufgabe"));
    for (const auto &[text, r] : {std::pair{tr("Wertungsrichter"), Planrolle::Wertungsrichter}, std::pair{tr("Turnierleiter"), Planrolle::Turnierleiter},
                                  std::pair{tr("Beisitzer"), Planrolle::Beisitzer}, std::pair{tr("Chairperson"), Planrolle::Chairperson},
                                  std::pair{tr("Protokoll"), Planrolle::Protokoll}, std::pair{tr("Musik/DJ"), Planrolle::Musik}})
        m_rolle->addItem(text, static_cast<int>(r));
    wahl->addWidget(m_rolle);
    m_suche = new QLineEdit(unten);
    m_suche->setPlaceholderText(tr("Name, Verein oder Lizenz"));
    m_suche->setAccessibleName(tr("Suchen"));
    m_suche->setClearButtonEnabled(true);
    wahl->addWidget(m_suche, 1);
    m_nurGeeignete = new QCheckBox(tr("nur Geeignete"), unten);
    m_nurGeeignete->setToolTip(tr("Alle ausblenden, die nicht dürfen oder nicht können"));
    m_nurGeeignete->setChecked(true);
    wahl->addWidget(m_nurGeeignete);
    ul->addLayout(wahl);
    m_kandidaten = tabelle(unten, {QString(), tr("Name"), tr("Einsätze"), tr("Bemerkung"), tr("Lizenzen"), tr("Verfügbar"), tr("Verein")}, tr("Vorschläge"), KVerein);
    m_kandidaten->horizontalHeader()->setMaximumSectionSize(320); // lange Einwände stehen ganz im Tooltip
    m_kandidaten->horizontalHeaderItem(KEinsaetze)->setToolTip(tr("Weitere Turniere der Person am selben Tag"));
    m_kandidaten->horizontalHeaderItem(KUrteil)->setToolTip(tr("✓ passt, ? bitte klären, ✕ darf oder kann nicht"));
    ul->addWidget(m_kandidaten, 1);
    auto *uz = new QHBoxLayout;
    m_einteilen = knopf(tr("Einteilen"), unten);
    m_zeiten = knopf(tr("Verfügbarkeit …"), unten);
    m_tagErsetzen = knopf(tr("Für den ganzen Tag ersetzen …"), unten);
    m_tagErsetzen->setToolTip(tr("Oben die ausgefallene Person wählen, unten den Ersatz: gilt für alle noch nicht begonnenen Turniere dieses Tages, mit Vorschau."));
    uz->addWidget(m_einteilen);
    uz->addWidget(m_tagErsetzen);
    uz->addWidget(m_zeiten);
    uz->addStretch();
    ul->addLayout(uz);
}

void PersonalplanSeite::verbindeTurniere()
{
    connect(m_tag, &QComboBox::currentIndexChanged, this, [this] {
        if (!m_fuellt)
            fuelleTurniere();
    });
    connect(m_nurOffene, &QCheckBox::toggled, this, &PersonalplanSeite::fuelleTurniere);
    connect(m_turniere, &QTableWidget::itemSelectionChanged, this, [this] {
        const int z = m_turniere->currentRow();
        if (m_fuellt || z < 0)
            return;
        m_turnierId = m_turniere->item(z, 0)->data(RolleId).toInt();
        m_statt = 0;
        if (m_minute != jetzt().substr(0, 16))
            rechne(); // am Turniertag wandern die voraussichtlichen Zeiten
        zeigeTurnier();
    });
    connect(m_besetzung, &QTreeWidget::itemSelectionChanged, this, [this] {
        if (m_fuellt)
            return;
        const auto l = m_besetzung->selectedItems();
        const int id = l.isEmpty() ? 0 : l.first()->data(0, RolleId).toInt();
        if (!l.isEmpty()) {
            const QSignalBlocker b(m_rolle);
            m_planrolle = static_cast<Planrolle>(l.first()->data(0, RollePlan).toInt());
            m_rolle->setCurrentIndex(m_rolle->findData(static_cast<int>(m_planrolle)));
        }
        m_statt = id;
        fuelleKandidaten();
    });
}

void PersonalplanSeite::verbindeKandidaten()
{
    connect(m_rolle, &QComboBox::currentIndexChanged, this, [this] { setzeRolle(static_cast<Planrolle>(m_rolle->currentData().toInt())); });
    connect(m_suche, &QLineEdit::textChanged, this, &PersonalplanSeite::fuelleKandidaten);
    connect(m_nurGeeignete, &QCheckBox::toggled, this, &PersonalplanSeite::fuelleKandidaten);
    connect(m_kandidaten, &QTableWidget::itemSelectionChanged, this, &PersonalplanSeite::stelleKnoepfe);
    const auto gewaehlter = [this] {
        const int z = m_kandidaten->currentRow();
        return z < 0 || m_kandidaten->selectedItems().isEmpty() ? 0 : m_kandidaten->item(z, 0)->data(RolleId).toInt();
    };
    connect(m_einteilen, &QPushButton::clicked, this, [this, gewaehlter] { teileEin(gewaehlter()); });
    connect(m_kandidaten, &QTableWidget::cellDoubleClicked, this, [this, gewaehlter] { teileEin(gewaehlter()); });
    connect(m_tagErsetzen, &QPushButton::clicked, this, [this, gewaehlter] { ersetzeAmTag(gewaehlter()); });
    connect(m_herausnehmen, &QPushButton::clicked, this, &PersonalplanSeite::nimmHeraus);
    connect(m_zeiten, &QPushButton::clicked, this, [this, gewaehlter] {
        const int id = gewaehlter() ? gewaehlter() : m_statt;
        if (id)
            bearbeiteVerfuegbarkeit({{m_planrolle == Planrolle::Wertungsrichter, id}});
    });
}

void PersonalplanSeite::bauePersonen(QWidget *seite)
{
    auto *layout = new QVBoxLayout(seite);
    auto *zeile = new QHBoxLayout;
    m_personenZeiten = knopf(tr("Verfügbarkeit …"), seite);
    m_personenZeiten->setToolTip(tr("Von wann bis wann die gewählten Personen können, je Tag. Auch für einen Ausfall. Mehrere lassen sich zusammen wählen."));
    zeile->addWidget(m_personenZeiten);
    m_personenSuche = new QLineEdit(seite);
    m_personenSuche->setPlaceholderText(tr("Name, Verein oder Lizenz"));
    m_personenSuche->setAccessibleName(tr("Suchen"));
    m_personenSuche->setClearButtonEnabled(true);
    zeile->addWidget(m_personenSuche, 1);
    layout->addLayout(zeile);
    m_personen = tabelle(seite, {tr("Name"), tr("Aufgabe"), tr("Verein"), tr("Lizenzen"), tr("Verfügbar"), tr("Einsätze")}, tr("Personen"), PZeit);
    m_personen->setSelectionMode(QAbstractItemView::ExtendedSelection);
    layout->addWidget(m_personen, 1);
    auto *h = new QLabel(tr("Ohne Angabe gilt eine Person als verfügbar. Personen anlegen und Lizenzen abrufen: Stammdaten → „Wertungsrichter“ und „Turnierleitung“."), seite);
    h->setObjectName(QStringLiteral("hinweis"));
    h->setWordWrap(true);
    layout->addWidget(h);
    connect(m_personenSuche, &QLineEdit::textChanged, this, &PersonalplanSeite::fuellePersonen);
    connect(m_personen, &QTableWidget::itemSelectionChanged, this, &PersonalplanSeite::stelleKnoepfe);
    connect(m_personenZeiten, &QPushButton::clicked, this, [this] { bearbeiteVerfuegbarkeit(gewaehltePersonen()); });
    connect(m_personen, &QTableWidget::cellDoubleClicked, this, [this] { bearbeiteVerfuegbarkeit(gewaehltePersonen()); });
}

std::string PersonalplanSeite::jetzt() const
{
    return m_uhr ? m_uhr() : QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
}

Turnier *PersonalplanSeite::gewaehltes() const
{
    auto &l = m_k.v->turniere;
    const auto it = std::find_if(l.begin(), l.end(), [this](const Turnier &t) { return t.id == m_turnierId; });
    return it == l.end() ? nullptr : &*it;
}

QString PersonalplanSeite::personName(Planrolle r, int id) const
{
    if (r == Planrolle::Wertungsrichter) {
        const Wertungsrichter *w = findeWertungsrichter(*m_k.v, id);
        return w ? qs(w->kennung + " " + w->name) : QString();
    }
    const Funktionaer *f = findeFunktionaer(*m_k.v, id);
    return f ? qs(f->name) : QString();
}

void PersonalplanSeite::zeige(int)
{
    m_turnier = -1;
    m_meldung->hide();
    m_quellen = lizenzquellen(*m_k.v); // Bestände können inzwischen geladen sein
    aktualisiere();
}

void PersonalplanSeite::showEvent(QShowEvent *e)
{
    Seite::showEvent(e);
    if (m_plan)
        aktualisiere();
}

void PersonalplanSeite::nachziehen()
{
    if (!m_aendert)
        aktualisiere();
}

void PersonalplanSeite::rechne()
{
    const std::string j = jetzt();
    m_minute = j.substr(0, 16);
    m_plan = std::make_unique<Personalplan>(*m_k.v, m_quellen, j);
}

void PersonalplanSeite::aktualisiere()
{
    rechne();
    fuelleTage();
    fuelleTurniere();
    fuellePersonen();
}

void PersonalplanSeite::fuelleTage()
{
    const QScopedValueRollback f(m_fuellt, true);
    const auto tage = veranstaltungstage(*m_k.v);
    QVariant alt = m_tag->currentData();
    // Vorgabe: heute, sonst der erste Tag. Bei mehreren Tagen steht so nur eine Uhrzeit in den Spalten.
    if (!alt.isValid() || (!alt.toString().isEmpty() && std::find(tage.begin(), tage.end(), alt.toString().toStdString()) == tage.end())) {
        const std::string heute = jetzt().substr(0, 10);
        alt = tage.empty() ? QString() : qs(std::find(tage.begin(), tage.end(), heute) != tage.end() ? heute : tage.front());
    }
    m_tag->clear();
    m_tag->addItem(tr("Alle Tage"), QString());
    for (const std::string &t : tage)
        m_tag->addItem(tagFilterText(t), qs(t));
    m_tag->setCurrentIndex(std::max(0, m_tag->findData(alt)));
}

void PersonalplanSeite::fuelleTurniere()
{
    const auto l = Personalplantexte::turnierliste(*m_k.v, *m_plan, m_tag->currentData().toString().toStdString(), m_nurOffene->isChecked());
    m_stand->setText(l.stand);
    {
        const QScopedValueRollback f(m_fuellt, true);
        const Tabellenaufbau aufbau(m_turniere);
        m_turniere->setRowCount(static_cast<int>(l.zeilen.size()));
        for (int z = 0; z < m_turniere->rowCount(); ++z) {
            const auto &x = l.zeilen[static_cast<size_t>(z)];
            auto *beginn = zelle(x.beginn);
            beginn->setData(RolleId, x.turnierId);
            m_turniere->setItem(z, TBeginn, beginn);
            m_turniere->setItem(z, TEnde, zelle(x.ende));
            m_turniere->setItem(z, TFlaeche, zelle(x.flaeche, Qt::AlignCenter));
            m_turniere->setItem(z, TTurnier, zelle(x.titel));
            m_turniere->setItem(z, TRichter, zelle(x.richter, Qt::AlignCenter));
            m_turniere->setItem(z, TLeitung, zelle(x.leitung, Qt::AlignCenter));
            auto *stand = zelle(x.stand);
            stand->setForeground(x.gedaempft ? farbe(Farbrolle::Gedaempft) : eignungsfarbe(x.stufe));
            m_turniere->setItem(z, TStand, stand);
        }
        waehleTurnierzeile();
    }
    zeigeTurnier();
}

// Die Auswahl bleibt beim Turnier; ist es nicht mehr da, gilt die erste Zeile.
void PersonalplanSeite::waehleTurnierzeile()
{
    const int z = zeileMit(m_turniere, m_turnierId);
    if (z >= 0)
        m_turniere->selectRow(z);
    else if (m_turniere->rowCount() > 0 && !gewaehltes()) {
        m_turniere->selectRow(0);
        m_turnierId = m_turniere->item(0, 0)->data(RolleId).toInt();
        m_statt = 0;
    } else {
        m_turniere->clearSelection(); // durch den Filter gefallen: rechts bleibt es stehen
    }
}

void PersonalplanSeite::zeigeTurnier()
{
    const Turnier *t = gewaehltes();
    if (!t) {
        m_titel->setText(m_k.v->turniere.empty() ? tr("Noch keine Turniere angelegt.") : tr("Links ein Turnier wählen."));
        m_bedarf->clear();
    } else {
        m_titel->setText(anzeigeTitel(*t, static_cast<int>(t - m_k.v->turniere.data())));
        const Lizenzbedarf b = lizenzbedarf(*m_k.v, *t);
        m_bedarf->setText(b.bereich == Lizenzbedarf::Bereich::Wdsf ? tr("Wertungsrichter: %1").arg(kernText(b.text))
                                                                  : tr("Wertungsrichter: %1. Leitung: %2.").arg(kernText(b.text), qs(leitungslizenz(*t))));
    }
    fuelleBesetzung();
    fuelleKandidaten();
}

QTreeWidgetItem *PersonalplanSeite::zeigeEingeteilten(const Turnier &t, Planrolle r, int id, const QString &aufgabe)
{
    const Eignung e = m_plan->pruefe(t, r, id);
    auto *x = new QTreeWidgetItem(m_besetzung, {QStringLiteral("%1: %2").arg(aufgabe, personName(r, id)), eignungszeichen(e.stufe()), eignungstext(e)});
    x->setData(0, RolleId, id);
    x->setData(0, RollePlan, static_cast<int>(r));
    x->setForeground(1, eignungsfarbe(e.stufe()));
    for (int s = 0; s < 3; ++s)
        x->setToolTip(s, eignungsliste(e));
    return x;
}

void PersonalplanSeite::fuelleBesetzung()
{
    const QScopedValueRollback f(m_fuellt, true);
    m_besetzung->clear();
    const Turnier *t = gewaehltes();
    if (!t)
        return;
    bool da = false;
    for (int i = 0; i < m_rolle->count(); ++i) {
        const auto r = static_cast<Planrolle>(m_rolle->itemData(i).toInt());
        for (int id : eingeteilte(*t, r)) {
            QTreeWidgetItem *x = zeigeEingeteilten(*t, r, id, m_rolle->itemText(i));
            if (r == m_planrolle && id == m_statt) {
                x->setSelected(true);
                m_besetzung->setCurrentItem(x);
                da = true;
            }
        }
        // Lücken stehen da, wo jemand hingehört; ein Klick zeigt gleich, wer passt.
        if (const int fehlt = fehlendePersonen(*m_k.v, *t, r); fehlt > 0) {
            auto *x = new QTreeWidgetItem(m_besetzung, {r == Planrolle::Wertungsrichter ? tr("%1: noch %2 gesucht").arg(m_rolle->itemText(i)).arg(fehlt)
                                                                                       : tr("%1: noch offen").arg(m_rolle->itemText(i))});
            x->setData(0, RolleId, 0);
            x->setData(0, RollePlan, static_cast<int>(r));
            x->setForeground(0, farbe(Farbrolle::Gedaempft));
        }
    }
    if (!da)
        m_statt = 0;
    m_besetzung->resizeColumnToContents(0);
    m_besetzung->resizeColumnToContents(1);
}

template <typename P> void PersonalplanSeite::zeigeKandidat(const P &p, const Eignung &e, const Turnier &t, const QDate &lizenztag)
{
    const QString name = personName(m_planrolle, e.personId), verein = vereinText(p.verein), lizenz = lizenzenText(p, lizenztag);
    if (!passtZurSuche(m_suche->text().trimmed(), name, verein, lizenz))
        return;
    const int z = m_kandidaten->rowCount();
    m_kandidaten->insertRow(z);
    auto *urteil = zelle(eignungszeichen(e.stufe()), Qt::AlignCenter);
    urteil->setData(RolleId, e.personId);
    urteil->setForeground(eignungsfarbe(e.stufe()));
    m_kandidaten->setItem(z, KUrteil, urteil);
    m_kandidaten->setItem(z, KName, zelle(e.anwesend ? tr("%1 (anwesend)").arg(name) : name));
    m_kandidaten->setItem(z, KVerein, zelle(verein));
    m_kandidaten->setItem(z, KLizenz, zelle(lizenz));
    const Verfuegbarkeit *a = verfuegbarkeitAm(p.verfuegbar, t.datum.substr(0, 10));
    m_kandidaten->setItem(z, KZeit, zelle(a ? verfuegbarkeitstext(*a) : QString()));
    m_kandidaten->setItem(z, KEinsaetze, zelle(QString::number(e.einsaetze), Qt::AlignCenter));
    m_kandidaten->setItem(z, KBemerkung, zelle(eignungstext(e)));
    for (int s = 0; s < KAnzahl; ++s)
        m_kandidaten->item(z, s)->setToolTip(eignungsliste(e));
}

void PersonalplanSeite::fuelleKandidaten()
{
    if (m_fuellt)
        return;
    m_kandidaten->clearSelection();
    const Tabellenaufbau aufbau(m_kandidaten);
    m_kandidaten->setRowCount(0);
    const Turnier *t = gewaehltes();
    if (t && m_plan) {
        const Veranstaltung &v = *m_k.v;
        const QDate tag = wdsfLizenztag(v);
        for (const Eignung &e : m_plan->kandidaten(*t, m_planrolle, m_statt)) {
            if (m_nurGeeignete->isChecked() && e.stufe() == Eignungsstufe::Nein)
                continue;
            if (m_planrolle == Planrolle::Wertungsrichter)
                zeigeKandidat(*findeWertungsrichter(v, e.personId), e, *t, tag);
            else
                zeigeKandidat(*findeFunktionaer(v, e.personId), e, *t, tag);
        }
    }
    stelleKnoepfe();
}

// Zeile im Reiter „Personen“; -1 = durch die Suche gefallen.
template <typename P> int PersonalplanSeite::zeigePerson(const P &p, bool richter, const QString &aufgabe, const QStringList &wo, const QDate &lizenztag)
{
    const QString name = personName(richter ? Planrolle::Wertungsrichter : Planrolle::Turnierleiter, p.id);
    const QString verein = vereinText(p.verein), lizenz = lizenzenText(p, lizenztag);
    if (!passtZurSuche(m_personenSuche->text().trimmed(), name, verein, lizenz))
        return -1;
    const int z = m_personen->rowCount();
    m_personen->insertRow(z);
    auto *n = zelle(name);
    n->setData(RolleId, p.id);
    n->setData(RollePlan, richter);
    m_personen->setItem(z, PName, n);
    m_personen->setItem(z, PAufgabe, zelle(aufgabe));
    m_personen->setItem(z, PVerein, zelle(verein));
    auto *l = zelle(lizenz);
    QStringList woher;
    if (!p.esvLizenzen.abgerufen.empty())
        woher << esvLizenzherkunft(p.esvLizenzen);
    if (wdsfStandGilt(p))
        woher << wdsfLizenzherkunft(p.wdsfLizenzen);
    l->setToolTip(woher.join(QLatin1Char('\n')));
    m_personen->setItem(z, PLizenz, l);
    m_personen->setItem(z, PZeit, zelle(angabenText(p.verfuegbar)));
    auto *e = zelle(QString::number(wo.size()), Qt::AlignCenter);
    e->setToolTip(wo.join(QLatin1Char('\n')));
    m_personen->setItem(z, PEinsaetze, e);
    return z;
}

void PersonalplanSeite::fuellePersonen()
{
    const Veranstaltung &v = *m_k.v;
    std::set<Planperson> gewaehlt;
    for (const Wer &w : gewaehltePersonen())
        gewaehlt.insert({w.richter, w.id});
    const QScopedValueRollback f(m_fuellt, true);
    m_personen->clearSelection();
    const Tabellenaufbau aufbau(m_personen);
    m_personen->setRowCount(0);
    const QDate tag = wdsfLizenztag(v);
    auto wo = einsaetzeJePerson(v, m_plan.get());
    const auto zeige = [&](const auto &p, bool richter, const QString &aufgabe) {
        const int z = zeigePerson(p, richter, aufgabe, wo[{richter, p.id}], tag);
        if (z >= 0 && gewaehlt.count({richter, p.id}))
            m_personen->selectionModel()->select(m_personen->model()->index(z, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    };
    for (const Wertungsrichter &w : v.wertungsrichter)
        zeige(w, true, tr("Wertungsrichter"));
    for (const Funktionaer &x : v.funktionaere)
        zeige(x, false, x.funktion.empty() ? tr("Turnierleitung") : kernText(x.funktion));
    stelleKnoepfe();
}

void PersonalplanSeite::stelleKnoepfe()
{
    const bool kandidat = !m_kandidaten->selectedItems().isEmpty();
    m_einteilen->setText(m_statt ? tr("Statt %1 einteilen").arg(personName(m_planrolle, m_statt)).replace(u'&', QStringLiteral("&&")) : tr("Einteilen"));
    m_einteilen->setEnabled(kandidat);
    m_tagErsetzen->setVisible(m_planrolle == Planrolle::Wertungsrichter);
    m_tagErsetzen->setEnabled(kandidat && m_statt != 0);
    m_herausnehmen->setEnabled(m_statt != 0);
    m_zeiten->setEnabled(kandidat || m_statt != 0);
    m_personenZeiten->setEnabled(!m_personen->selectedItems().isEmpty());
}

void PersonalplanSeite::melde(const QString &text, bool fehler)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, fehler ? Farbrolle::Fehler : Farbrolle::Keine);
    m_meldung->setVisible(!text.isEmpty());
}

bool PersonalplanSeite::gesperrt(const Turnier *t)
{
    if (m_k.eingabeGesperrt && m_k.eingabeGesperrt(this)) {
        melde(tr("Eingeteilt wird am Hauptrechner, hier ist nur Ansicht."));
        return true;
    }
    if (t && m_k.turnierBearbeitetVon)
        if (const QString bei = m_k.turnierBearbeitetVon(t->id); !bei.isEmpty()) {
            melde(tr("Das Turnier wird gerade an Rechner „%1“ bearbeitet.").arg(bei));
            return true;
        }
    return false;
}

void PersonalplanSeite::waehleTurnier(int turnierId)
{
    m_reiter->setCurrentIndex(0);
    m_turnierId = turnierId;
    m_statt = 0;
    if (const Turnier *t = gewaehltes(); t && !m_tag->currentData().toString().isEmpty()) {
        const QSignalBlocker still(m_tag);
        m_tag->setCurrentIndex(std::max(0, m_tag->findData(qs(t->datum.substr(0, 10)))));
    }
    fuelleTurniere();
}

void PersonalplanSeite::setzeRolle(Planrolle r)
{
    if (r != m_planrolle) {
        m_planrolle = r;
        m_statt = 0;
        const QScopedValueRollback f(m_fuellt, true);
        m_besetzung->clearSelection();
        m_besetzung->setCurrentItem(nullptr);
        m_rolle->setCurrentIndex(m_rolle->findData(static_cast<int>(r)));
    }
    fuelleKandidaten();
}

void PersonalplanSeite::waehleEingeteilten(Planrolle r, int personId)
{
    for (int i = 0; i < m_besetzung->topLevelItemCount(); ++i)
        if (QTreeWidgetItem *x = m_besetzung->topLevelItem(i);
            x->data(0, RolleId).toInt() == personId && x->data(0, RollePlan).toInt() == static_cast<int>(r))
            m_besetzung->setCurrentItem(x);
}

bool PersonalplanSeite::teileEin(int personId)
{
    Turnier *t = gewaehltes();
    if (!t || !personId || gesperrt(t))
        return false;
    const bool richter = m_planrolle == Planrolle::Wertungsrichter;
    // Nach dem Beginn ist ein Tausch eine Entscheidung mit Vermerk; das führt der Ablauf.
    if (richter && turnierHatBegonnen(*t)) {
        melde(tr("Das Turnier hat begonnen. Ausfall oder Ersatz: Turnierfenster, Reiter der laufenden Runde, „Wertungsrichter: Ausfall / Tausch …“. Dort stehen dieselben Vorschläge."));
        return false;
    }
    const Eignung e = m_plan->pruefe(*t, m_planrolle, personId, m_statt);
    const QString name = personName(m_planrolle, personId);
    if (e.stufe() == Eignungsstufe::Nein) {
        const QString titel = tr("Trotzdem einteilen?");
        const QString text = QStringLiteral("%1\n\n%2").arg(name, eignungsliste(e));
        if (!(m_frage ? m_frage(titel, text) : Systemmeldung::bestaetige(this, titel, text, tr("Trotzdem einteilen"), QMessageBox::Warning)))
            return false;
        t = gewaehltes(); // im Netz kann während der Frage ein neuer Stand gekommen sein
        if (!t || (richter && turnierHatBegonnen(*t)))
            return false;
    }
    if (richter) {
        if (!aendereZuteilung(*t, wertungsgerichtMit(*m_k.v, *t, personId, m_statt)))
            return false;
    } else {
        const Rollen neu = rollenMit(t->rollen, m_planrolle, personId, m_statt);
        if (!leitungswechselBestaetigt(this, *m_k.v, *t, neu, jetzt(), {}))
            return false;
        t->rollen = neu;
    }
    m_statt = 0;
    melde(e.stufe() == Eignungsstufe::Klaeren ? tr("%1 ist eingeteilt. Bitte klären: %2").arg(name, eignungstext(e)) : QString(), false);
    {
        const QScopedValueRollback a(m_aendert, true);
        m_k.geaendert();
    }
    aktualisiere();
    return true;
}

int PersonalplanSeite::ersetzeAmTag(int neuId)
{
    const Turnier *t = gewaehltes();
    const int alt = m_statt;
    if (!t || !alt || !neuId || m_planrolle != Planrolle::Wertungsrichter || gesperrt(nullptr))
        return 0;
    const std::string tag = t->datum.substr(0, 10);
    const auto plane = [&] {
        const auto bei = [this](int id) {
            const auto &f = m_sperrpruefung ? m_sperrpruefung : m_k.turnierBearbeitetVon;
            return f ? f(id).toStdString() : std::string();
        };
        return planeSammelersatz(*m_k.v, tag, alt, neuId, bei, m_quellen, jetzt());
    };
    const QString ersatz = personName(m_planrolle, neuId);
    const auto vorschau = Personalplantexte::ersatzvorschau(*m_k.v, plane(), ersatz);
    const QString wer = tr("%1 statt %2").arg(ersatz, personName(m_planrolle, alt)), text = vorschau.text(wer);
    if (vorschau.vorgesehen.empty()) {
        melde(vorschau.bleibt.isEmpty() ? tr("An diesem Tag gibt es kein Turnier, in dem ersetzt werden kann.") : text);
        return 0;
    }
    const QString frage = tr("Für den ganzen Tag ersetzen?");
    if (!(m_frage ? m_frage(frage, text) : Systemmeldung::bestaetige(this, frage, text, tr("Ersetzen"), QMessageBox::Question)))
        return 0;
    int n = 0;
    for (const Ersatzzeile &z : plane()) { // im Netz kann während der Frage ein neuer Stand gekommen sein
        if (z.stand != Ersatzzeile::Stand::Uebernehmen || !vorschau.vorgesehen.count(z.turnierId))
            continue;
        for (Turnier &x : m_k.v->turniere)
            if (x.id == z.turnierId && aendereZuteilung(x, wertungsgerichtMit(*m_k.v, x, neuId, alt)))
                ++n;
    }
    m_statt = 0;
    melde(tr("%1: in %2 Turnieren eingeteilt.").arg(wer).arg(n) + (vorschau.bleibt.isEmpty() ? QString() : QStringLiteral("\n") + vorschau.bleibt.join(u'\n')), false);
    {
        const QScopedValueRollback a(m_aendert, true);
        m_k.geaendert();
    }
    aktualisiere();
    return n;
}

bool PersonalplanSeite::nimmHeraus()
{
    Turnier *t = gewaehltes();
    if (!t || !m_statt || gesperrt(t))
        return false;
    if (m_planrolle == Planrolle::Wertungsrichter) {
        if (turnierHatBegonnen(*t)) {
            melde(tr("Das Turnier hat begonnen. Ausfall oder Ersatz: Turnierfenster, Reiter der laufenden Runde, „Wertungsrichter: Ausfall / Tausch …“. Dort stehen dieselben Vorschläge."));
            return false;
        }
        if (!aendereZuteilung(*t, wertungsgerichtMit(*m_k.v, *t, 0, m_statt)))
            return false;
    } else {
        const Rollen neu = rollenMit(t->rollen, m_planrolle, 0, m_statt);
        if (!leitungswechselBestaetigt(this, *m_k.v, *t, neu, jetzt(), {}))
            return false;
        t->rollen = neu;
    }
    m_statt = 0;
    melde({});
    {
        const QScopedValueRollback a(m_aendert, true);
        m_k.geaendert();
    }
    aktualisiere();
    return true;
}

QList<PersonalplanSeite::Wer> PersonalplanSeite::gewaehltePersonen() const
{
    QList<Wer> l;
    for (const QModelIndex &i : m_personen->selectionModel()->selectedRows())
        l << Wer{m_personen->item(i.row(), 0)->data(RollePlan).toBool(), m_personen->item(i.row(), 0)->data(RolleId).toInt()};
    return l;
}

int PersonalplanSeite::setzeVerfuegbarkeiten(const QList<Wer> &wer, const std::vector<Verfuegbarkeit> &neu, const std::vector<std::string> &ohneAngabe)
{
    if (gesperrt(nullptr))
        return 0;
    const auto trageEin = [&](auto &liste, int id) {
        for (auto &p : liste)
            if (p.id == id) {
                for (const Verfuegbarkeit &x : neu)
                    setzeVerfuegbarkeit(p.verfuegbar, x);
                for (const std::string &t : ohneAngabe)
                    entferneVerfuegbarkeit(p.verfuegbar, t);
            }
    };
    for (const Wer &w : wer)
        w.richter ? trageEin(m_k.v->wertungsrichter, w.id) : trageEin(m_k.v->funktionaere, w.id);
    {
        const QScopedValueRollback a(m_aendert, true);
        m_k.geaendert();
    }
    aktualisiere();
    // Wer jetzt nicht mehr kann, aber noch eingeteilt ist, braucht Ersatz.
    std::set<Planperson> personen;
    for (const Wer &w : wer)
        personen.insert({w.richter, w.id});
    const auto bedarf = Personalplantexte::ersatzbedarf(*m_k.v, *m_plan, personen);
    melde(bedarf.meldung);
    return bedarf.zahl;
}

void PersonalplanSeite::bearbeiteVerfuegbarkeit(const QList<Wer> &wer)
{
    if (wer.isEmpty() || gesperrt(nullptr))
        return;
    std::vector<std::vector<Verfuegbarkeit>> angaben;
    for (const Wer &w : wer) {
        std::vector<Verfuegbarkeit> l;
        if (w.richter) {
            if (const Wertungsrichter *x = findeWertungsrichter(*m_k.v, w.id))
                l = x->verfuegbar;
        } else if (const Funktionaer *x = findeFunktionaer(*m_k.v, w.id)) {
            l = x->verfuegbar;
        }
        angaben.push_back(std::move(l));
    }
    const QString name = wer.size() == 1 ? personName(wer.first().richter ? Planrolle::Wertungsrichter : Planrolle::Turnierleiter, wer.first().id)
                                         : tr("%1 Personen").arg(wer.size());
    VerfuegbarkeitDialog d(name, veranstaltungstage(*m_k.v), gemeinsameAngaben(angaben), this);
    if (d.exec() == QDialog::Accepted)
        setzeVerfuegbarkeiten(wer, d.angaben(), d.ohneAngabe());
}

// ---------------------------------------------------------------------------
// Dialog „Verfügbarkeit“
// ---------------------------------------------------------------------------

namespace {
enum Tagesart { OhneAngabe, Verfuegbar, NichtDa };
}

VerfuegbarkeitDialog::VerfuegbarkeitDialog(const QString &wer, const std::vector<std::string> &tage, const std::vector<Verfuegbarkeit> &stand, QWidget *eltern)
    : QDialog(eltern)
{
    setWindowTitle(tr("Verfügbarkeit: %1").arg(wer));
    auto *layout = new QVBoxLayout(this);
    auto *g = new QGridLayout;
    g->addWidget(new QLabel(tr("ab"), this), 0, 2);
    g->addWidget(new QLabel(tr("bis"), this), 0, 3);
    for (const std::string &tag : tage) {
        const int z = static_cast<int>(m_zeilen.size()) + 1;
        const QString name = tagFilterText(tag);
        g->addWidget(new QLabel(name, this), z, 0);
        auto *art = new QComboBox(this);
        art->addItems({tr("keine Angabe"), tr("verfügbar"), tr("nicht verfügbar")});
        art->setAccessibleName(name);
        auto *von = new QLineEdit(this), *bis = new QLineEdit(this);
        for (QLineEdit *e : {von, bis}) {
            e->setPlaceholderText(tr("offen"));
            e->setMaximumWidth(90);
        }
        von->setAccessibleName(tr("%1, ab").arg(name));
        bis->setAccessibleName(tr("%1, bis").arg(name));
        if (const Verfuegbarkeit *x = verfuegbarkeitAm(stand, tag)) {
            art->setCurrentIndex(x->abwesend ? NichtDa : Verfuegbar);
            von->setText(qs(x->von));
            bis->setText(qs(x->bis));
        }
        const auto sperre = [=] {
            von->setEnabled(art->currentIndex() == Verfuegbar);
            bis->setEnabled(art->currentIndex() == Verfuegbar);
        };
        connect(art, &QComboBox::currentIndexChanged, this, sperre);
        sperre();
        g->addWidget(art, z, 1);
        g->addWidget(von, z, 2);
        g->addWidget(bis, z, 3);
        m_zeilen << Zeile{tag, art, von, bis};
    }
    auto *inhalt = new QWidget(this);
    inhalt->setLayout(g);
    auto *rolle = new QScrollArea(this);
    rolle->setWidgetResizable(true);
    rolle->setFrameShape(QFrame::NoFrame);
    rolle->setWidget(inhalt);
    layout->addWidget(rolle, 1);
    auto *h = new QLabel(tr("Uhrzeiten wie 9:30 oder 930. Leer heißt offen. „bis“ vor „ab“ gilt für die Zeit nach Mitternacht."), this);
    h->setObjectName(QStringLiteral("hinweis"));
    h->setWordWrap(true);
    layout->addWidget(h);
    m_fehler = new QLabel(this);
    m_fehler->setWordWrap(true);
    setzeTextrolle(m_fehler, Farbrolle::Fehler);
    m_fehler->hide();
    layout->addWidget(m_fehler);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(k, &QDialogButtonBox::accepted, this, &VerfuegbarkeitDialog::accept);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(k);
    setMinimumWidth(440);
}

void VerfuegbarkeitDialog::accept()
{
    for (const Zeile &z : m_zeilen)
        for (QLineEdit *e : {z.von, z.bis})
            if (z.art->currentIndex() == Verfuegbar && !leseUhrzeit(e->text())) {
                m_fehler->setText(tr("„%1“ ist keine Uhrzeit.").arg(e->text()));
                m_fehler->show();
                e->setFocus();
                e->selectAll();
                return;
            }
    QDialog::accept();
}

std::vector<Verfuegbarkeit> VerfuegbarkeitDialog::angaben() const
{
    std::vector<Verfuegbarkeit> l;
    for (const Zeile &z : m_zeilen) {
        const auto zeit = [](const QLineEdit *e) { return leseUhrzeit(e->text()).value_or(QString()).toStdString(); };
        if (z.art->currentIndex() == NichtDa)
            l.push_back({z.tag, true, {}, {}});
        else if (z.art->currentIndex() == Verfuegbar)
            l.push_back({z.tag, false, zeit(z.von), zeit(z.bis)});
    }
    return l;
}

std::vector<std::string> VerfuegbarkeitDialog::ohneAngabe() const
{
    std::vector<std::string> l;
    for (const Zeile &z : m_zeilen)
        if (z.art->currentIndex() == OhneAngabe)
            l.push_back(z.tag);
    return l;
}

} // namespace tz
