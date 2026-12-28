#include "aufstellungsdialog.h"

#include "kern/aufstellung.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "anzeigenamen.h"
#include "druckoptionen.h"
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

AufstellungsDialog::AufstellungsDialog(const Veranstaltung &v, int turnierId, int runde, QWidget *eltern)
    : QDialog(eltern), m_v(v), m_turnier(-1), m_runde(runde)
{
    for (std::size_t i = 0; i < m_v.turniere.size(); ++i)
        if (m_v.turniere[i].id == turnierId)
            m_turnier = static_cast<int>(i);
    setWindowTitle(tr("Aufstellungen"));
    auto *l = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Angekreuzt ist, wer in dieser Runde tanzt. Spätere Runden übernehmen die Aufstellung, bis sie geändert wird."), this);
    was->setWordWrap(true);
    l->addWidget(was);
    if (m_turnier >= 0 && m_v.turniere[static_cast<std::size_t>(m_turnier)].runden.size() > 1) {
        const Turnier &t = m_v.turniere[static_cast<std::size_t>(m_turnier)];
        auto *zeile = new QFormLayout;
        m_rundenwahl = new QComboBox(this);
        for (int i = 0; i < static_cast<int>(t.runden.size()); ++i)
            m_rundenwahl->addItem(anzeigeRunde(t, i));
        m_rundenwahl->setCurrentIndex(m_runde);
        m_rundenwahl->setToolTip(tr("Eine frühere Runde berichtigen. Die Runden danach behalten ihre Aufstellung."));
        zeile->addRow(tr("Runde"), m_rundenwahl);
        l->addLayout(zeile);
        connect(m_rundenwahl, &QComboBox::currentIndexChanged, this, [this](int i) {
            m_runde = i;
            zeigeRunde();
        });
    }
    auto *z = new QHBoxLayout;
    m_teams = new QListWidget(this);
    m_teams->setAccessibleName(tr("Teams"));
    m_aktive = new QListWidget(this);
    m_aktive->setAccessibleName(tr("Aktive"));
    m_aktive->setMinimumSize(420, 340);
    m_teams->setMinimumWidth(260);
    z->addWidget(m_teams, 1);
    auto *rechts = new QVBoxLayout;
    rechts->addWidget(m_aktive, 1);
    auto *leiste = new QHBoxLayout;
    const auto knopf = [&](const QString &text, auto &&tut) {
        auto *b = new QPushButton(text, this);
        b->setAutoDefault(false);
        connect(b, &QPushButton::clicked, this, tut);
        leiste->addWidget(b);
        return b;
    };
    m_neu = knopf(tr("Hinzufügen …"), [this] { bearbeite(true); });
    m_bearbeiten = knopf(tr("Bearbeiten …"), [this] { bearbeite(false); });
    m_entfernen = knopf(tr("Entfernen"), [this] { entferne(); });
    leiste->addStretch();
    m_alle = knopf(tr("Alle ankreuzen"), [this] { kreuzeAlleAn(); });
    rechts->addLayout(leiste);
    z->addLayout(rechts, 2);
    l->addLayout(z, 1);
    m_befund = new QLabel(this);
    m_befund->setWordWrap(true);
    l->addWidget(m_befund);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    l->addWidget(k);
    connect(k, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_teams, &QListWidget::currentRowChanged, this, &AufstellungsDialog::zeigeTeam);
    connect(m_aktive, &QListWidget::itemChanged, this, &AufstellungsDialog::uebernimm);
    connect(m_aktive, &QListWidget::currentRowChanged, this, &AufstellungsDialog::setzeKnoepfe);
    zeigeRunde();
}

void AufstellungsDialog::zeigeRunde()
{
    const Starter *vorher = gewaehlt();
    const int id = vorher ? vorher->id : 0, runde = m_runde;
    m_fuellt = true;
    m_teams->clear();
    m_aktive->clear();
    m_befund->clear();
    if (m_turnier >= 0) {
        const Turnier &t = m_v.turniere[static_cast<std::size_t>(m_turnier)];
        std::vector<const Meldung *> ms;
        for (const Meldung &m : t.meldungen)
            if (m.status != Meldestatus::Abgemeldet
                && (runde >= static_cast<int>(t.runden.size())
                    || std::count(t.runden[static_cast<std::size_t>(runde)].startnummern.begin(),
                                  t.runden[static_cast<std::size_t>(runde)].startnummern.end(), m.startnummer)))
                ms.push_back(&m);
        std::sort(ms.begin(), ms.end(), [](const Meldung *a, const Meldung *b) { return a->startnummer < b->startnummer; });
        for (const Meldung *m : ms)
            if (const Starter *s = findeStarter(m_v, m->starterId)) {
                auto *i = new QListWidgetItem(m_teams);
                i->setData(Qt::UserRole, s->id);
                i->setData(Qt::UserRole + 2, m->startnummer);
                i->setData(Qt::UserRole + 1, QStringLiteral("%1  %2").arg(m->startnummer).arg(QString::fromStdString(anzeigename(*s))));
                pruefeTeam(m_teams->count() - 1);
            }
    }
    m_fuellt = false;
    int zeile = 0; // dasselbe Team, wenn es auch in dieser Runde tanzt
    for (int i = 0; i < m_teams->count(); ++i)
        if (m_teams->item(i)->data(Qt::UserRole).toInt() == id)
            zeile = i;
    m_teams->setCurrentRow(zeile);
    zeigeTeam();
}

const Starter *AufstellungsDialog::gewaehlt() const
{
    const QListWidgetItem *team = m_teams->currentItem();
    return team ? findeStarter(m_v, team->data(Qt::UserRole).toInt()) : nullptr;
}

void AufstellungsDialog::setzeKnoepfe()
{
    const Starter *s = gewaehlt();
    const bool offen = s && aktiveBearbeitbar(*s);
    m_neu->setEnabled(offen);
    m_bearbeiten->setEnabled(offen && m_aktive->currentItem());
    m_entfernen->setEnabled(offen && m_aktive->currentItem());
    m_alle->setEnabled(m_aktive->count() > 0);
    m_neu->setToolTip(s && !offen ? tr("Die Aktiven dieses Teams kommen aus der ESV und lassen sich nur dort ändern.") : QString());
}

QString AufstellungsDialog::aendere(const std::string &alt, const std::optional<Aktiver> &neu)
{
    const Starter *s = gewaehlt();
    if (!s)
        return {};
    const Aktivenaenderung a{s->id, alt, neu};
    switch (aendereAktive(m_v, a)) {
    case Aktivenfehler::Keiner: break;
    case Aktivenfehler::NameFehlt: return tr("Bitte Vor- und Nachnamen eintragen.");
    case Aktivenfehler::Doppelt: return tr("Diese Person steht schon in der Liste. Namensgleiche brauchen eine DTV-ID oder MIN.");
    case Aktivenfehler::HatGetanzt: return tr("Diese Person ist in einer Runde aufgestellt und lässt sich deshalb nicht entfernen.");
    case Aktivenfehler::NichtBearbeitbar: return tr("Die Aktiven dieses Teams kommen aus der ESV und lassen sich nur dort ändern.");
    case Aktivenfehler::Unbekannt: return tr("Diese Person steht nicht mehr in der Liste.");
    }
    m_stamm.push_back(a);
    for (Aenderung &r : m_geaendert) // Schlüssel kann neu sein
        if (r.starterId == a.starterId)
            r.aktive = startende(m_v.turniere[static_cast<std::size_t>(m_turnier)], r.runde, *findeStarter(m_v, a.starterId));
    zeigeTeam();
    if (neu)
        for (int i = 0; i < m_aktive->count(); ++i) {
            Aktiver x = *neu;
            x.vonHand = true;
            if (m_aktive->item(i)->data(Qt::UserRole).toString().toStdString() == aktivenschluessel(x))
                m_aktive->setCurrentRow(i);
        }
    return {};
}

void AufstellungsDialog::kreuzeAlleAn()
{
    m_fuellt = true;
    for (int i = 0; i < m_aktive->count(); ++i)
        m_aktive->item(i)->setCheckState(Qt::Checked);
    m_fuellt = false;
    uebernimm();
}

void AufstellungsDialog::entferne()
{
    if (const QListWidgetItem *i = m_aktive->currentItem())
        if (const QString f = aendere(i->data(Qt::UserRole).toString().toStdString(), std::nullopt); !f.isEmpty())
            QMessageBox::information(this, tr("Aktive entfernen"), f);
}

void AufstellungsDialog::bearbeite(bool neu)
{
    const Starter *s = gewaehlt();
    Aktiver a;
    std::string alt;
    if (!s)
        return;
    if (!neu) {
        if (!m_aktive->currentItem())
            return;
        alt = m_aktive->currentItem()->data(Qt::UserRole).toString().toStdString();
        for (const Aktiver &x : s->aufstellung)
            if (aktivenschluessel(x) == alt)
                a = x;
    } else {
        a.nationalitaet = s->verein.nation;
    }
    QDialog d(this);
    d.setWindowTitle(neu ? tr("Aktive hinzufügen") : tr("Aktive bearbeiten"));
    auto *f = new QFormLayout(&d);
    const auto feld = [&](const QString &name, const std::string &wert) {
        auto *e = new QLineEdit(QString::fromStdString(wert), &d);
        f->addRow(name, e);
        return e;
    };
    auto *nach = feld(tr("Nachname"), a.person.nachname);
    auto *vor = feld(tr("Vorname"), a.person.vorname);
    auto *geschlecht = new QComboBox(&d);
    geschlecht->addItem(tr("keine Angabe"), QString());
    geschlecht->addItem(tr("Herr"), QStringLiteral("m"));
    geschlecht->addItem(tr("Dame"), QStringLiteral("w"));
    geschlecht->setCurrentIndex(std::max(0, geschlecht->findData(QString::fromStdString(a.geschlecht))));
    f->addRow(tr("Geschlecht"), geschlecht);
    auto *nation = feld(tr("Nationalität"), a.nationalitaet);
    nation->setPlaceholderText(tr("Kürzel, z. B. GER"));
    nation->setMaxLength(3);
    auto *dtv = feld(tr("DTV-ID"), a.person.dtvId);
    auto *min = feld(tr("MIN (WDSF)"), a.person.wdsfId);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    f->addRow(k);
    connect(k, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    connect(k, &QDialogButtonBox::accepted, &d, [&] {
        const auto text = [](const QLineEdit *e) { return e->text().simplified().toStdString(); };
        a.person.nachname = text(nach);
        a.person.vorname = text(vor);
        a.person.dtvId = text(dtv);
        a.person.wdsfId = text(min);
        a.geschlecht = geschlecht->currentData().toString().toStdString();
        a.nationalitaet = nation->text().trimmed().toUpper().toStdString();
        if (const QString grund = aendere(alt, a); !grund.isEmpty())
            QMessageBox::information(&d, d.windowTitle(), grund);
        else
            d.accept();
    });
    fuehreAus(d);
}

std::vector<std::string> AufstellungsDialog::stand(int starterId) const
{
    const Starter *s = findeStarter(m_v, starterId);
    return s && m_turnier >= 0 ? startende(m_v.turniere[static_cast<std::size_t>(m_turnier)], m_runde, *s) : std::vector<std::string>();
}

void AufstellungsDialog::pruefeTeam(int zeile)
{
    QListWidgetItem *i = m_teams->item(zeile);
    const Starter *s = i ? findeStarter(m_v, i->data(Qt::UserRole).toInt()) : nullptr;
    if (!s)
        return;
    const Turnier &t = m_v.turniere[static_cast<std::size_t>(m_turnier)];
    const auto fehler = aufstellungsbefund(m_v, t, regelnDesTurniers(m_v, t), *s, i->data(Qt::UserRole + 2).toInt(), m_runde);
    i->setText((fehler.empty() ? QString() : QStringLiteral("⚠ ")) + i->data(Qt::UserRole + 1).toString());
    i->setForeground(fehler.empty() ? QBrush() : QBrush(farbe(Farbrolle::Fehler)));
    if (zeile != m_teams->currentRow())
        return;
    QStringList text{tr("%n Aktive aufgestellt.", nullptr, static_cast<int>(stand(s->id).size()))};
    for (const std::string &f : fehler)
        text << kernText(f);
    m_befund->setText(s->aufstellung.empty() ? tr("Zu diesem Team liegen keine Aktiven vor. Sie kommen mit der Startliste der ESV oder der WDSF, oder Sie tragen sie hier ein.") : text.join(QLatin1Char('\n')));
    setzeTextrolle(m_befund, fehler.empty() ? Farbrolle::Keine : Farbrolle::Fehler);
}

void AufstellungsDialog::zeigeTeam()
{
    m_fuellt = true;
    m_aktive->clear();
    const QListWidgetItem *team = m_teams->currentItem();
    if (const Starter *s = team ? findeStarter(m_v, team->data(Qt::UserRole).toInt()) : nullptr) {
        const auto dabei = stand(s->id);
        for (const Aktiver *a : sortierteAktive(*s)) {
            const std::string id = aktivenschluessel(*a);
            auto *i = new QListWidgetItem(QString::fromStdString(aktiverText(*a) + (a->person.dtvId.empty() ? "" : "   " + a->person.dtvId)), m_aktive);
            i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            i->setCheckState(std::find(dabei.begin(), dabei.end(), id) != dabei.end() ? Qt::Checked : Qt::Unchecked);
            i->setData(Qt::UserRole, QString::fromStdString(id));
        }
    }
    m_fuellt = false;
    pruefeTeam(m_teams->currentRow());
    setzeKnoepfe();
}

void AufstellungsDialog::uebernimm()
{
    const QListWidgetItem *team = m_teams->currentItem();
    if (m_fuellt || !team)
        return;
    const int id = team->data(Qt::UserRole).toInt();
    std::vector<std::string> neu;
    for (int i = 0; i < m_aktive->count(); ++i)
        if (m_aktive->item(i)->checkState() == Qt::Checked)
            neu.push_back(m_aktive->item(i)->data(Qt::UserRole).toString().toStdString());
    Turnier &t = m_v.turniere[static_cast<std::size_t>(m_turnier)];
    const auto da = std::find_if(m_geaendert.begin(), m_geaendert.end(), [&](const Aenderung &a) { return a.starterId == id && a.runde == m_runde; });
    if (da == m_geaendert.end()) {
        berichtigeStartende(m_v, t, m_runde, id, neu);
        m_geaendert.push_back({m_runde, id, neu});
    } else { // ob spätere Runden ihren Stand behalten, hat die erste Änderung entschieden
        setzeStartende(m_v, t, m_runde, id, neu);
        da->aktive = neu;
    }
    for (int i = 0; i < m_teams->count(); ++i) // auch andere Teams: niemand darf in zweien tanzen
        pruefeTeam(i);
}

} // namespace tz
