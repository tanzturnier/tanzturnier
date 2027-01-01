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

QString uhr(const std::string &iso) { return iso.size() >= 16 ? qs(iso.substr(11, 5)) : QString(); }

QString vereinText(const Verein &v)
{
    return v.ltv.empty() ? qs(v.name) : QStringLiteral("%1 (%2)").arg(qs(v.name), qs(v.ltv));
}

QString angabenText(const std::vector<Verfuegbarkeit> &l)
{
    QStringList t;
    for (const Verfuegbarkeit &x : l)
        t << verfuegbarkeitstext(x);
    return t.join(QStringLiteral(", "));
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

Lizenzquellen lizenzquellen(const Veranstaltung &v)
{
    Lizenzquellen q;
    auto esv = std::make_shared<std::optional<EsvBestand>>();
    q.esv = [esv](const std::string &dtvId, int jahr) {
        if (!*esv)
            *esv = esvBestand();
        const EsvBestand &b = **esv;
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
    };
    if (wdsfTurniereZurPruefung(v).isEmpty())
        return q;
    // Der an der Person gespeicherte Stand (mit Ablauf und Sperren) gilt so lange wie ein Bestand und geht einem älteren vor.
    const auto frisch = [](const auto &p) {
        return wdsfStandGilt(p) && QDate::fromString(QString::fromStdString(p.wdsfLizenzen.abgerufen), Qt::ISODate).addDays(WdsfBestand::gueltigTage) >= QDate::currentDate();
    };
    const auto ort = wdsfBestandDatei();
    auto wdsf = std::make_shared<WdsfBestand>();
    if (!QFile::exists(ort) || !ladeWdsfBestand(*wdsf, ort) || wdsf->abgelaufen())
        wdsf.reset();
    if (!wdsf && std::none_of(v.wertungsrichter.begin(), v.wertungsrichter.end(), frisch)
        && std::none_of(v.funktionaere.begin(), v.funktionaere.end(), frisch))
        return q;
    q.wdsf = [wdsf, frisch, &v](const Turnier &t, Planrolle r, int id) {
        WdsfBestand einzeln;
        einzeln.vollstaendig = false;
        bool eigener = false;
        const auto nimm = [&](const auto &p) {
            eigener = frisch(p) && (!wdsf || QDate::fromString(QString::fromStdString(p.wdsfLizenzen.abgerufen), Qt::ISODate) >= wdsf->stand.date());
            if (eigener && !p.wdsfLizenzen.unbekannt)
                einzeln.personen << wdsfPersonAus(p.wdsfLizenzen, QString::fromStdString(p.name));
            einzeln.indiziere();
        };
        // Eine Probe nur mit dieser Person: Die Prüfung der WDSF arbeitet auf Turnieren.
        Veranstaltung w;
        Turnier probe;
        probe.id = t.id;
        probe.turnierform = t.turnierform;
        probe.zulassung = t.zulassung;
        probe.datum = t.datum;
        if (r == Planrolle::Wertungsrichter) {
            if (const Wertungsrichter *x = findeWertungsrichter(v, id))
                w.wertungsrichter.push_back(*x), nimm(*x);
            probe.wertungsrichterIds = {id};
        } else {
            if (const Funktionaer *x = findeFunktionaer(v, id))
                w.funktionaere.push_back(*x), nimm(*x);
            (r == Planrolle::Chairperson ? probe.rollen.chairmanId = id : (probe.rollen.musikIds.push_back(id), 0));
        }
        w.turniere.push_back(probe);
        Eignungsbefund b;
        if (!eigener && !wdsf) {
            b.stufe = Eignungsstufe::Klaeren;
            b.text = satz("WDSF-Lizenz nicht geprüft: kein gültiger Bestand der WDSF auf diesem Rechner");
            return b;
        }
        b.text = satz("WDSF-Lizenz gültig");
        for (const WdsfLizenzbefund &f : pruefeWdsfLizenzen(w, {}, eigener ? einzeln : *wdsf).befunde) {
            b.stufe = f.stufe == WdsfBefundstufe::Fehler    ? Eignungsstufe::Nein
                      : f.stufe == WdsfBefundstufe::Hinweis ? Eignungsstufe::Klaeren
                                                            : Eignungsstufe::Passt;
            if (!f.texte.isEmpty())
                b.text = f.texte.join(QLatin1Char(' ')).toStdString();
        }
        return b;
    };
    return q;
}

QString eignungszeichen(Eignungsstufe s)
{
    return s == Eignungsstufe::Passt ? QStringLiteral("✓") : s == Eignungsstufe::Klaeren ? QStringLiteral("?") : QStringLiteral("✕");
}

QColor eignungsfarbe(Eignungsstufe s)
{
    return farbe(s == Eignungsstufe::Passt ? Farbrolle::Erfolg : s == Eignungsstufe::Klaeren ? Farbrolle::Wartet : Farbrolle::Fehler);
}

QString eignungstext(const Eignung &e)
{
    QStringList l;
    for (const Eignungsstufe s : {Eignungsstufe::Nein, Eignungsstufe::Klaeren})
        for (const Eignungsbefund &b : e.befunde)
            if (b.stufe == s)
                l << kernText(b.text);
    return l.isEmpty() ? PersonalplanSeite::tr("passt") : l.join(QStringLiteral(" · "));
}

QString eignungsliste(const Eignung &e)
{
    QStringList l;
    for (const Eignungsbefund &b : e.befunde)
        l << eignungszeichen(b.stufe) + QLatin1Char(' ') + kernText(b.text);
    return l.join(QLatin1Char('\n'));
}

std::vector<std::string> veranstaltungstage(const Veranstaltung &v)
{
    std::set<std::string> tage;
    for (const Turnier &t : v.turniere)
        if (!t.datum.empty())
            tage.insert(t.datum.substr(0, 10));
    for (const Zeitplantag &t : v.zeitplan.tage)
        if (!t.positionen.empty())
            tage.insert(t.tag);
    const QDate von = QDate::fromString(qs(v.datumVon), Qt::ISODate), bis = QDate::fromString(qs(v.datumBis), Qt::ISODate);
    if (von.isValid())
        for (QDate d = von; d <= (bis.isValid() ? bis : von) && d < von.addDays(31); d = d.addDays(1))
            tage.insert(d.toString(Qt::ISODate).toStdString());
    return {tage.begin(), tage.end()};
}

QString verfuegbarkeitstext(const Verfuegbarkeit &x)
{
    const QString tag = tagFilterText(x.tag);
    if (x.abwesend)
        return PersonalplanSeite::tr("%1 nicht").arg(tag);
    if (x.von.empty() && x.bis.empty())
        return PersonalplanSeite::tr("%1 ganztägig").arg(tag);
    if (x.bis.empty())
        return PersonalplanSeite::tr("%1 ab %2").arg(tag, qs(x.von));
    if (x.von.empty())
        return PersonalplanSeite::tr("%1 bis %2").arg(tag, qs(x.bis));
    return QStringLiteral("%1 %2–%3").arg(tag, qs(x.von), qs(x.bis));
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

    teiler->setStretchFactor(0, 1);
    teiler->setStretchFactor(1, 1);
    teiler->setSizes({520, 480});
    senkrecht->setStretchFactor(0, 2);
    senkrecht->setStretchFactor(1, 3);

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
    const Veranstaltung &v = *m_k.v;
    struct Zeile {
        const Turnier *t;
        int index;
        std::string von, bis;
        bool geschaetzt;
    };
    std::vector<Zeile> zeilen;
    const std::string tag = m_tag->currentData().toString().toStdString();
    int offen = 0, alle = 0;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &t = v.turniere[static_cast<size_t>(i)];
        // Aufgegangene Turniere tanzen im führenden mit, ausgefallene brauchen niemanden.
        if (fuehrendesTurnier(v, t) || t.ablauf.zustand == Ablaufzustand::Ausgefallen)
            continue;
        const Personalplan::Besetzung b = m_plan->besetzung(t);
        const bool fertig = b.vollstaendig() && b.nein == 0;
        ++alle;
        offen += !fertig;
        if ((!tag.empty() && t.datum.substr(0, 10) != tag) || (m_nurOffene->isChecked() && fertig))
            continue;
        Zeile z{&t, i, t.datum.substr(0, 10) + (t.uhrzeit.empty() ? std::string() : "T" + t.uhrzeit), {}, false};
        if (const Einsatzzeit *e = m_plan->zeit(t.id); e && !e->mitEhrung.empty())
            z = {&t, i, e->mitEhrung.front().von, e->mitEhrung.back().bis, e->geschaetzt};
        zeilen.push_back(z);
    }
    std::stable_sort(zeilen.begin(), zeilen.end(), [](const Zeile &a, const Zeile &b) {
        return a.von.empty() != b.von.empty() ? !a.von.empty() : a.von < b.von;
    });
    m_stand->setText(alle == 0 ? QString() : offen == 0 ? tr("Alle %1 Turniere besetzt").arg(alle) : tr("%1 von %2 Turnieren noch offen").arg(offen).arg(alle));

    {
        const QScopedValueRollback f(m_fuellt, true);
        const Tabellenaufbau aufbau(m_turniere);
        m_turniere->setRowCount(static_cast<int>(zeilen.size()));
        for (int z = 0; z < m_turniere->rowCount(); ++z) {
            const Zeile &x = zeilen[static_cast<size_t>(z)];
            const Turnier &t = *x.t;
            const Personalplan::Besetzung b = m_plan->besetzung(t);
            const QString vor = tag.empty() && x.von.size() >= 10 ? tagFilterText(x.von.substr(0, 10)) + QLatin1Char(' ') : QString();
            const QString ca = x.geschaetzt ? QStringLiteral("~") : QString();
            auto *beginn = zelle(vor + uhr(x.von));
            beginn->setData(RolleId, t.id);
            m_turniere->setItem(z, TBeginn, beginn);
            m_turniere->setItem(z, TEnde, zelle(x.bis.empty() ? QString() : ca + uhr(x.bis)));
            const Flaeche *fl = findeFlaeche(v, t.flaecheId);
            m_turniere->setItem(z, TFlaeche, zelle(fl ? qs(fl->kuerzel) : QString(), Qt::AlignCenter));
            m_turniere->setItem(z, TTurnier, zelle(anzeigeTitel(t, x.index)));
            m_turniere->setItem(z, TRichter, zelle(b.soll > 0 ? QStringLiteral("%1/%2").arg(b.ist).arg(b.soll) : QString::number(b.ist), Qt::AlignCenter));
            m_turniere->setItem(z, TLeitung, zelle(b.ohneLeitung ? tr("fehlt") : QStringLiteral("✓"), Qt::AlignCenter));
            const Eignungsstufe s = b.nein > 0 || !b.vollstaendig() ? Eignungsstufe::Nein : b.klaeren > 0 ? Eignungsstufe::Klaeren : Eignungsstufe::Passt;
            auto *stand = zelle(b.nein > 0             ? tr("✕ %1 passt nicht").arg(b.nein)
                                : !b.vollstaendig()    ? tr("offen")
                                : b.klaeren > 0        ? tr("? %1 klären").arg(b.klaeren)
                                                       : tr("✓ besetzt"));
            stand->setForeground(b.nein == 0 && !b.vollstaendig() ? farbe(Farbrolle::Gedaempft) : eignungsfarbe(s));
            m_turniere->setItem(z, TStand, stand);
        }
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
    zeigeTurnier();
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
        const auto ids = eingeteilte(*t, r);
        for (int id : ids) {
            const Eignung e = m_plan->pruefe(*t, r, id);
            auto *x = new QTreeWidgetItem(m_besetzung, {QStringLiteral("%1: %2").arg(m_rolle->itemText(i), personName(r, id)), eignungszeichen(e.stufe()), eignungstext(e)});
            x->setData(0, RolleId, id);
            x->setData(0, RollePlan, static_cast<int>(r));
            x->setForeground(1, eignungsfarbe(e.stufe()));
            for (int s = 0; s < 3; ++s)
                x->setToolTip(s, eignungsliste(e));
            if (r == m_planrolle && id == m_statt) {
                x->setSelected(true);
                m_besetzung->setCurrentItem(x);
                da = true;
            }
        }
        // Lücken stehen da, wo jemand hingehört; ein Klick zeigt gleich, wer passt.
        const bool leitung = verbandDesTurniers(*t) == Verband::WDSF ? r == Planrolle::Chairperson : r == Planrolle::Turnierleiter || (r == Planrolle::Beisitzer && beisitzerVorgesehen(*t));
        const int soll = r == Planrolle::Wertungsrichter ? besetzungssoll(*m_k.v, *t) : leitung ? 1 : 0;
        if (const int fehlt = soll - static_cast<int>(ids.size()); fehlt > 0) {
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
        const bool richter = m_planrolle == Planrolle::Wertungsrichter;
        const QString suche = m_suche->text().trimmed();
        const QDate tag = wdsfLizenztag(v);
        for (const Eignung &e : m_plan->kandidaten(*t, m_planrolle, m_statt)) {
            if (m_nurGeeignete->isChecked() && e.stufe() == Eignungsstufe::Nein)
                continue;
            const auto zeile = [&](const auto *p) {
                const QString name = personName(m_planrolle, e.personId), verein = vereinText(p->verein), lizenz = lizenzenText(*p, tag);
                if (!suche.isEmpty() && !(name + u'\n' + verein + u'\n' + lizenz).contains(suche, Qt::CaseInsensitive))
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
                const Verfuegbarkeit *a = verfuegbarkeitAm(p->verfuegbar, t->datum.substr(0, 10));
                m_kandidaten->setItem(z, KZeit, zelle(a ? verfuegbarkeitstext(*a) : QString()));
                m_kandidaten->setItem(z, KEinsaetze, zelle(QString::number(e.einsaetze), Qt::AlignCenter));
                m_kandidaten->setItem(z, KBemerkung, zelle(eignungstext(e)));
                for (int s = 0; s < KAnzahl; ++s)
                    m_kandidaten->item(z, s)->setToolTip(eignungsliste(e));
            };
            if (richter)
                zeile(findeWertungsrichter(v, e.personId));
            else
                zeile(findeFunktionaer(v, e.personId));
        }
    }
    stelleKnoepfe();
}

void PersonalplanSeite::fuellePersonen()
{
    const Veranstaltung &v = *m_k.v;
    std::set<std::pair<bool, int>> gewaehlt;
    for (const Wer &w : gewaehltePersonen())
        gewaehlt.insert({w.richter, w.id});
    const QScopedValueRollback f(m_fuellt, true);
    m_personen->clearSelection();
    const Tabellenaufbau aufbau(m_personen);
    m_personen->setRowCount(0);
    const QString suche = m_personenSuche->text().trimmed();
    const QDate tag = wdsfLizenztag(v);
    const auto zeige = [&](const auto &p, bool richter, const QString &aufgabe, int einsaetze, const QStringList &wo) {
        const QString name = personName(richter ? Planrolle::Wertungsrichter : Planrolle::Turnierleiter, p.id);
        const QString verein = vereinText(p.verein), lizenz = lizenzenText(p, tag);
        if (!suche.isEmpty() && !(name + u'\n' + verein + u'\n' + lizenz).contains(suche, Qt::CaseInsensitive))
            return;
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
        auto *e = zelle(QString::number(einsaetze), Qt::AlignCenter);
        e->setToolTip(wo.join(QLatin1Char('\n')));
        m_personen->setItem(z, PEinsaetze, e);
        if (gewaehlt.count({richter, p.id}))
            m_personen->selectionModel()->select(m_personen->model()->index(z, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    };
    // Einsätze je Person: ein Turnier zählt einmal, auch bei zwei Aufgaben darin.
    std::map<std::pair<bool, int>, QStringList> wo;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &t = v.turniere[static_cast<size_t>(i)];
        if (fuehrendesTurnier(v, t) || t.ablauf.zustand == Ablaufzustand::Ausgefallen)
            continue;
        std::set<std::pair<bool, int>> hier;
        for (int k = 0; k < m_rolle->count(); ++k) {
            const auto r = static_cast<Planrolle>(m_rolle->itemData(k).toInt());
            for (int id : eingeteilte(t, r))
                hier.insert({r == Planrolle::Wertungsrichter, id});
        }
        const Einsatzzeit *z = m_plan ? m_plan->zeit(t.id) : nullptr;
        const QString wann = z && !z->mitEhrung.empty() ? QStringLiteral("%1 %2–%3 ").arg(tagFilterText(z->mitEhrung.front().tag), uhr(z->mitEhrung.front().von), uhr(z->mitEhrung.back().bis))
                                                        : QString();
        for (const auto &x : hier)
            wo[x] << wann + anzeigeTitel(t, i);
    }
    for (const Wertungsrichter &w : v.wertungsrichter)
        zeige(w, true, tr("Wertungsrichter"), static_cast<int>(wo[{true, w.id}].size()), wo[{true, w.id}]);
    for (const Funktionaer &x : v.funktionaere)
        zeige(x, false, x.funktion.empty() ? tr("Turnierleitung") : kernText(x.funktion), static_cast<int>(wo[{false, x.id}].size()), wo[{false, x.id}]);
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
    const auto titel = [this](int id) {
        for (const Turnier &x : m_k.v->turniere)
            if (x.id == id)
                return qs(titelOderArt(x));
        return QString::number(id);
    };
    QStringList ersetzt, bleibt;
    std::set<int> vorgesehen;
    for (const Ersatzzeile &z : plane()) {
        const QString name = titel(z.turnierId);
        if (z.stand == Ersatzzeile::Stand::Uebernehmen) {
            vorgesehen.insert(z.turnierId);
            ersetzt << name;
            for (const std::string &b : z.bedenken)
                ersetzt << QStringLiteral("    ! ") + kernText(b);
        } else if (z.stand == Ersatzzeile::Stand::Begonnen)
            bleibt << tr("%1: hat begonnen, Ersatz im Turnierfenster").arg(name);
        else if (z.stand == Ersatzzeile::Stand::Gesperrt)
            bleibt << tr("%1: wird gerade an Rechner „%2“ bearbeitet").arg(name, qs(z.rechner));
        else
            bleibt << tr("%1: %2 wertet dort schon").arg(name, personName(m_planrolle, neuId));
    }
    const QString wer = tr("%1 statt %2").arg(personName(m_planrolle, neuId), personName(m_planrolle, alt));
    QStringList text{wer};
    if (!ersetzt.isEmpty())
        text << QString() << tr("Wird ersetzt:") << ersetzt;
    if (!bleibt.isEmpty())
        text << QString() << tr("Bleibt unverändert:") << bleibt;
    if (vorgesehen.empty()) {
        melde(bleibt.isEmpty() ? tr("An diesem Tag gibt es kein Turnier, in dem ersetzt werden kann.") : text.join(u'\n'));
        return 0;
    }
    const QString frage = tr("Für den ganzen Tag ersetzen?");
    if (!(m_frage ? m_frage(frage, text.join(u'\n')) : Systemmeldung::bestaetige(this, frage, text.join(u'\n'), tr("Ersetzen"), QMessageBox::Question)))
        return 0;
    int n = 0;
    for (const Ersatzzeile &z : plane()) { // im Netz kann während der Frage ein neuer Stand gekommen sein
        if (z.stand != Ersatzzeile::Stand::Uebernehmen || !vorgesehen.count(z.turnierId))
            continue;
        for (Turnier &x : m_k.v->turniere)
            if (x.id == z.turnierId && aendereZuteilung(x, wertungsgerichtMit(*m_k.v, x, neuId, alt)))
                ++n;
    }
    m_statt = 0;
    melde(tr("%1: in %2 Turnieren eingeteilt.").arg(wer).arg(n) + (bleibt.isEmpty() ? QString() : QStringLiteral("\n") + bleibt.join(u'\n')), false);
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
    QStringList wo;
    int zahl = 0;
    for (int i = 0; i < static_cast<int>(m_k.v->turniere.size()); ++i) {
        const Turnier &t = m_k.v->turniere[static_cast<size_t>(i)];
        if (fuehrendesTurnier(*m_k.v, t) || t.ablauf.zustand == Ablaufzustand::Ausgefallen || t.ablauf.zustand == Ablaufzustand::Abgeschlossen)
            continue;
        bool betroffen = false;
        for (int k = 0; k < m_rolle->count(); ++k) {
            const auto r = static_cast<Planrolle>(m_rolle->itemData(k).toInt());
            for (int id : eingeteilte(t, r))
                for (const Wer &w : wer)
                    betroffen = betroffen
                                || (w.id == id && w.richter == (r == Planrolle::Wertungsrichter)
                                    && m_plan->pruefe(t, r, id).stufe(Eignungsbefund::Art::Zeit) == Eignungsstufe::Nein);
        }
        if (betroffen) {
            ++zahl;
            if (wo.size() < 5)
                wo << anzeigeTitel(t, i);
        }
    }
    if (zahl > wo.size())
        wo << QStringLiteral("…");
    melde(zahl == 0 ? QString() : tr("Ersatz nötig in %1 Turnieren: %2. Im Reiter „Turniere“ die Person anklicken, darunter steht, wer passt.").arg(zahl).arg(wo.join(QStringLiteral(", "))));
    return zahl;
}

void PersonalplanSeite::bearbeiteVerfuegbarkeit(const QList<Wer> &wer)
{
    if (wer.isEmpty() || gesperrt(nullptr))
        return;
    std::optional<std::vector<Verfuegbarkeit>> gemeinsam;
    for (const Wer &w : wer) {
        std::vector<Verfuegbarkeit> l;
        if (w.richter) {
            if (const Wertungsrichter *x = findeWertungsrichter(*m_k.v, w.id))
                l = x->verfuegbar;
        } else if (const Funktionaer *x = findeFunktionaer(*m_k.v, w.id)) {
            l = x->verfuegbar;
        }
        if (!gemeinsam)
            gemeinsam = l;
        else
            std::erase_if(*gemeinsam, [&](const Verfuegbarkeit &x) { return std::find(l.begin(), l.end(), x) == l.end(); });
    }
    const QString name = wer.size() == 1 ? personName(wer.first().richter ? Planrolle::Wertungsrichter : Planrolle::Turnierleiter, wer.first().id)
                                         : tr("%1 Personen").arg(wer.size());
    VerfuegbarkeitDialog d(name, veranstaltungstage(*m_k.v), *gemeinsam, this);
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
