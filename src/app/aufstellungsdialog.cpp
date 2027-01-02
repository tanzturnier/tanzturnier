#include "aufstellungsdialog.h"

#include "kern/aufstellung.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/testmodus.h"
#include "anzeigenamen.h"
#include "druckoptionen.h"
#include "esvzugang.h"
#include "exportdialoge.h"
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QHeaderView>
#include <QListWidget>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

QHBoxLayout *AufstellungsDialog::baueTeams()
{
    auto *z = new QHBoxLayout;
    m_teams = new QListWidget(this);
    m_teams->setAccessibleName(tr("Teams"));
    m_aktive = new QTableWidget(0, 2, this);
    m_aktive->setHorizontalHeaderLabels({tr("Tanzt"), tr("Ersatz")});
    m_aktive->horizontalHeaderItem(Tanzt)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_aktive->horizontalHeaderItem(Ersatz)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_aktive->horizontalHeader()->setSectionResizeMode(Tanzt, QHeaderView::Stretch);
    m_aktive->horizontalHeader()->setSectionResizeMode(Ersatz, QHeaderView::ResizeToContents);
    m_aktive->horizontalHeader()->setSectionsClickable(false);
    m_aktive->horizontalHeader()->setHighlightSections(false);
    m_aktive->verticalHeader()->hide();
    m_aktive->setShowGrid(false);
    m_aktive->setAlternatingRowColors(true);
    m_aktive->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_aktive->setSelectionMode(QAbstractItemView::SingleSelection);
    m_aktive->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_aktive->setTabKeyNavigation(false);
    m_aktive->setAccessibleName(tr("Aktive"));
    m_aktive->setMinimumSize(480, 340);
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
    return z;
}

void AufstellungsDialog::baueEsv()
{
    m_esv = new QGroupBox(tr("Digitale Startaufstellung (ESV)"), this);
    auto *e = new QVBoxLayout(m_esv);
    m_esvStand = new QLabel(m_esv);
    m_esvStand->setWordWrap(true);
    m_esvStand->setTextFormat(Qt::PlainText);
    e->addWidget(m_esvStand);
    auto *abruf = new QHBoxLayout;
    const auto esvKnopf = [&](const QString &text, auto &&tut) {
        auto *b = new QPushButton(text, m_esv);
        b->setAutoDefault(false);
        connect(b, &QPushButton::clicked, this, tut);
        abruf->addWidget(b);
        return b;
    };
    m_esvNachsehen = esvKnopf(tr("Alle Teams nachsehen"), [this] { seheNach(); });
    m_esvNachsehen->setToolTip(tr("Welche Teams haben online aufgestellt? Ändert nichts, auch nicht bei der ESV."));
    m_esvAlle = esvKnopf(tr("Alle Teams übernehmen …"), [this] { rufeAb(offeneTeams(), true); });
    m_esvTeam = esvKnopf(tr("Dieses Team übernehmen …"), [this] {
        if (const Starter *s = gewaehlt())
            rufeAb({s->id}, true);
    });
    m_esvVorschau = esvKnopf(tr("Vorschau"), [this] {
        if (const Starter *s = gewaehlt())
            rufeAb({s->id}, false);
    });
    abruf->addStretch();
    m_esvStartkarte = esvKnopf(tr("Neue Startkarte geprüft …"), [this] { bestaetigeKarte(); });
    e->addLayout(abruf);
    m_esvMeldung = new QLabel(m_esv);
    m_esvMeldung->setWordWrap(true);
    m_esvMeldung->setTextFormat(Qt::PlainText);
    e->addWidget(m_esvMeldung);
    m_esvMeldung->hide();
}

AufstellungsDialog::AufstellungsDialog(const Veranstaltung &v, int turnierId, int runde, QWidget *eltern)
    : QDialog(eltern), m_v(v), m_turnier(-1), m_runde(runde), m_aktuell(runde)
{
    for (std::size_t i = 0; i < m_v.turniere.size(); ++i)
        if (m_v.turniere[i].id == turnierId)
            m_turnier = static_cast<int>(i);
    setWindowTitle(tr("Aufstellungen"));
    auto *l = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Angekreuzt ist, wer in dieser Runde tanzt. Spätere Runden übernehmen die Aufstellung, bis sie geändert wird."), this);
    if (turnier() && hatErsatz(*turnier(), regelnDesTurniers(m_v, *turnier())))
        was->setText(was->text() + QLatin1Char('\n')
                     + tr("Den Ersatz melden Sie einmal, in der ersten Runde des Teams. Danach lassen sich nur diese Personen einwechseln."));
    was->setWordWrap(true);
    l->addWidget(was);
    if (m_turnier >= 0 && m_v.turniere[static_cast<std::size_t>(m_turnier)].runden.size() > 1) {
        const Turnier &t = m_v.turniere[static_cast<std::size_t>(m_turnier)];
        auto *zeile = new QFormLayout;
        m_rundenwahl = new QComboBox(this);
        for (int i = 0; i < static_cast<int>(t.runden.size()); ++i)
            m_rundenwahl->addItem(anzeigeRunde(m_v, t, i));
        m_rundenwahl->setCurrentIndex(m_runde);
        m_rundenwahl->setToolTip(tr("Eine frühere Runde berichtigen. Die Runden danach behalten ihre Aufstellung."));
        zeile->addRow(tr("Runde"), m_rundenwahl);
        l->addLayout(zeile);
        connect(m_rundenwahl, &QComboBox::currentIndexChanged, this, [this](int i) {
            m_runde = i;
            m_vorschau.clear();
            m_esvMeldung->hide();
            zeigeRunde();
        });
    }
    l->addLayout(baueTeams(), 1);
    m_befund = new QLabel(this);
    m_befund->setWordWrap(true);
    l->addWidget(m_befund);
    baueEsv();
    l->addWidget(m_esv);
    m_esv->setVisible(turnier() && hatDigitaleAufstellung(m_v, *turnier(), true));
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = k->button(QDialogButtonBox::Ok);
    l->addWidget(k);
    connect(k, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_teams, &QListWidget::currentRowChanged, this, &AufstellungsDialog::zeigeTeam);
    connect(m_aktive, &QTableWidget::itemChanged, this, &AufstellungsDialog::uebernimm);
    connect(m_aktive, &QTableWidget::currentCellChanged, this, &AufstellungsDialog::setzeKnoepfe);
    zeigeRunde();
}

void AufstellungsDialog::zeigeRunde()
{
    const Starter *vorher = gewaehlt();
    const int id = vorher ? vorher->id : 0, runde = m_runde;
    m_fuellt = true;
    m_teams->clear();
    m_aktive->setRowCount(0);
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
    const bool offen = s && !m_laeuft && aktiveBearbeitbar(*s);
    m_neu->setEnabled(offen);
    m_bearbeiten->setEnabled(offen && m_aktive->currentRow() >= 0);
    m_entfernen->setEnabled(offen && m_aktive->currentRow() >= 0);
    m_alle->setEnabled(!m_laeuft && m_aktive->rowCount() > 0);
    m_neu->setToolTip(s && !offen && !m_laeuft ? tr("Die Aktiven dieses Teams kommen aus der ESV und lassen sich nur dort ändern.") : QString());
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
        for (int i = 0; i < m_aktive->rowCount(); ++i) {
            Aktiver x = *neu;
            x.vonHand = true;
            if (m_aktive->item(i, Tanzt)->data(Qt::UserRole).toString().toStdString() == aktivenschluessel(x))
                m_aktive->setCurrentCell(i, Tanzt);
        }
    return {};
}

void AufstellungsDialog::kreuzeAlleAn()
{
    const Starter *s = gewaehlt();
    if (!s)
        return;
    const auto ersatz = ersatzleute(*turnier(), s->id);
    m_fuellt = true;
    for (int i = 0; i < m_aktive->rowCount(); ++i) // ohne Ersatz und ohne alle, die nicht einsetzbar sind
        if (QTableWidgetItem *x = m_aktive->item(i, Tanzt);
            x->flags().testFlag(Qt::ItemIsEnabled) && std::find(ersatz.begin(), ersatz.end(), x->data(Qt::UserRole).toString().toStdString()) == ersatz.end())
            x->setCheckState(Qt::Checked);
    m_fuellt = false;
    uebernimm();
}

void AufstellungsDialog::entferne()
{
    if (const int i = m_aktive->currentRow(); i >= 0)
        if (const QString f = aendere(m_aktive->item(i, Tanzt)->data(Qt::UserRole).toString().toStdString(), std::nullopt); !f.isEmpty())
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
        if (m_aktive->currentRow() < 0)
            return;
        alt = m_aktive->item(m_aktive->currentRow(), Tanzt)->data(Qt::UserRole).toString().toStdString();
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
    auto fehler = aufstellungsbefund(m_v, t, regelnDesTurniers(m_v, t), *s, i->data(Qt::UserRole + 2).toInt(), m_runde);
    if (!kDigitaleAufstellungErprobung && rundenabruf(t, m_runde, s->id)) // was noch gar nicht abgerufen ist, bekommt kein Warnzeichen
        if (const std::string f = digitalerBefund(m_v, t, s->id, m_runde); !f.empty())
            fehler.push_back(f);
    const QString online = onlineText(s->id);
    i->setText((fehler.empty() ? QString() : QStringLiteral("⚠ ")) + i->data(Qt::UserRole + 1).toString()
               + (online.isEmpty() ? QString() : QStringLiteral("\n      ") + online));
    i->setForeground(fehler.empty() ? QBrush() : QBrush(farbe(Farbrolle::Fehler)));
    if (zeile != m_teams->currentRow())
        return;
    QStringList text{tr("%n Aktive aufgestellt.", nullptr, static_cast<int>(stand(s->id).size()))};
    if (meldetErsatz(s->id)) {
        const int n = static_cast<int>(ersatzleute(t, s->id).size());
        text[0] += QLatin1Char(' ') + (n ? tr("%1 als Ersatz gemeldet.").arg(n) : tr("Kein Ersatz gemeldet."));
    }
    for (const std::string &f : fehler)
        text << kernText(f);
    m_befund->setText(s->aufstellung.empty() ? tr("Zu diesem Team liegen keine Aktiven vor. Sie kommen mit der Startliste der ESV oder der WDSF, oder Sie tragen sie hier ein.") : text.join(QLatin1Char('\n')));
    setzeTextrolle(m_befund, fehler.empty() ? Farbrolle::Keine : Farbrolle::Fehler);
}

namespace {

bool steht(const std::vector<std::string> &l, const std::string &id) { return std::find(l.begin(), l.end(), id) != l.end(); }

QString esvZusatz(const DigitaleAufstellung &laut, const std::string &dtvId)
{
    if (steht(laut.einsatz, dtvId))
        return QStringLiteral("   · ") + AufstellungsDialog::tr("ESV: Einsatz");
    return steht(laut.ersatz, dtvId) ? QStringLiteral("   · ") + AufstellungsDialog::tr("ESV: Ersatz") : QString();
}

// Spalte „Ersatz“, solange das Team Ersatz melden darf.
QTableWidgetItem *ersatzwahl(const QString &text, bool gemeldet)
{
    auto *e = new QTableWidgetItem;
    e->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
    e->setCheckState(gemeldet ? Qt::Checked : Qt::Unchecked);
    e->setData(Qt::AccessibleTextRole, AufstellungsDialog::tr("%1: Ersatz").arg(text));
    return e;
}

// Spalte „Ersatz“ danach: nur noch Anzeige; der Hinweis steht auch an `tanzt`, dem Eintrag links daneben.
QTableWidgetItem *ersatzanzeige(QTableWidgetItem &tanzt, bool einsetzbar, bool gemeldet)
{
    auto *e = new QTableWidgetItem;
    e->setFlags(tanzt.flags() & ~Qt::ItemIsUserCheckable);
    e->setText(!einsetzbar ? AufstellungsDialog::tr("nicht gemeldet") : gemeldet ? AufstellungsDialog::tr("gemeldet") : QString());
    if (!einsetzbar) {
        const QString hilfe = AufstellungsDialog::tr("Einsetzbar ist nur, wer in der ersten Runde des Teams getanzt hat oder dort als Ersatz gemeldet ist. "
                                                     "Zum Berichtigen oben die erste Runde wählen.");
        tanzt.setToolTip(hilfe);
        e->setToolTip(hilfe);
    }
    return e;
}

} // namespace

// Einsatz und Ersatz laut ESV: aus der Vorschau, sonst aus dem Abruf der Runde, sonst der letzte Stand.
const DigitaleAufstellung *AufstellungsDialog::bekannteAufstellung(const Turnier &t, int starterId) const
{
    if (const auto vorschau = m_vorschau.constFind(starterId); vorschau != m_vorschau.constEnd())
        return vorschau->version > 0 ? &*vorschau : nullptr;
    if (const DigitaleAufstellung *abruf = rundenabruf(t, m_runde, starterId))
        return abruf->version > 0 ? abruf : nullptr;
    return fruehereRunde() || !m_esv->isVisibleTo(this) ? nullptr : letzteAufstellung(t, starterId);
}

void AufstellungsDialog::zeigeTeam()
{
    m_fuellt = true;
    m_aktive->setRowCount(0);
    const QListWidgetItem *team = m_teams->currentItem();
    if (const Starter *s = team ? findeStarter(m_v, team->data(Qt::UserRole).toInt()) : nullptr) {
        const auto dabei = stand(s->id);
        const Turnier &t = m_v.turniere[static_cast<std::size_t>(m_turnier)];
        const DigitaleAufstellung *laut = bekannteAufstellung(t, s->id);
        const Regelwerk &regeln = regelnDesTurniers(m_v, t);
        const bool melden = meldetErsatz(s->id);
        const auto ersatz = ersatzleute(t, s->id), erlaubt = einsetzbare(t, regeln, *s, startnummer(s->id), m_runde);
        m_aktive->setColumnHidden(Ersatz, !hatErsatz(t, regeln));
        for (const Aktiver *a : sortierteAktive(*s)) {
            const std::string id = aktivenschluessel(*a);
            QString text = QString::fromStdString(aktiverText(*a) + (a->person.dtvId.empty() ? "" : "   " + a->person.dtvId));
            if (laut)
                text += esvZusatz(*laut, a->person.dtvId);
            const int zeile = m_aktive->rowCount();
            m_aktive->insertRow(zeile);
            auto *i = new QTableWidgetItem(text);
            const bool einsetzbar = steht(erlaubt, id), tanzt = steht(dabei, id);
            // Wer trotzdem angekreuzt ist (ältere Dateien), muss sich abwählen lassen.
            i->setFlags(einsetzbar || tanzt ? Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable : Qt::NoItemFlags);
            i->setCheckState(tanzt ? Qt::Checked : Qt::Unchecked);
            i->setData(Qt::UserRole, QString::fromStdString(id));
            QTableWidgetItem *e = melden ? ersatzwahl(text, steht(ersatz, id)) : ersatzanzeige(*i, einsetzbar, steht(ersatz, id));
            m_aktive->setItem(zeile, Tanzt, i);
            m_aktive->setItem(zeile, Ersatz, e);
        }
    }
    m_fuellt = false;
    pruefeTeam(m_teams->currentRow());
    setzeKnoepfe();
    zeigeEsv();
}

void AufstellungsDialog::uebernimm(QTableWidgetItem *was)
{
    const QListWidgetItem *team = m_teams->currentItem();
    if (m_fuellt || !team)
        return;
    const int id = team->data(Qt::UserRole).toInt();
    const bool melden = meldetErsatz(id);
    // Entweder tanzt jemand oder ist Ersatz: Der neue Haken nimmt den anderen weg.
    if (melden && was && was->checkState() == Qt::Checked) {
        m_fuellt = true;
        m_aktive->item(was->row(), was->column() == Tanzt ? Ersatz : Tanzt)->setCheckState(Qt::Unchecked);
        m_fuellt = false;
    }
    const auto angekreuzt = [&](int spalte) {
        std::vector<std::string> l;
        for (int i = 0; i < m_aktive->rowCount(); ++i)
            if (m_aktive->item(i, spalte)->checkState() == Qt::Checked)
                l.push_back(m_aktive->item(i, Tanzt)->data(Qt::UserRole).toString().toStdString());
        return l;
    };
    if (melden)
        setzeErsatz(id, angekreuzt(Ersatz));
    if (const auto neu = angekreuzt(Tanzt); !was || was->column() == Tanzt || neu.size() != stand(id).size())
        setzeAufstellung(id, neu);
    else
        pruefeTeam(m_teams->currentRow());
    zeigeEsv();
}

int AufstellungsDialog::startnummer(int starterId) const
{
    for (const Meldung &m : turnier()->meldungen)
        if (m.starterId == starterId)
            return m.startnummer;
    return 0;
}

bool AufstellungsDialog::meldetErsatz(int starterId) const
{
    const Turnier *t = turnier();
    const Starter *s = findeStarter(m_v, starterId);
    return t && s && hatErsatz(*t, regelnDesTurniers(m_v, *t)) && stammrunde(*t, *s, startnummer(starterId), m_runde) == m_runde;
}

void AufstellungsDialog::setzeErsatz(int id, const std::vector<std::string> &ersatz)
{
    Turnier &t = m_v.turniere[static_cast<std::size_t>(m_turnier)];
    const auto vorher = ersatzleute(t, id);
    if (const Starter *s = findeStarter(m_v, id))
        meldeErsatz(t, *s, ersatz);
    if (ersatzleute(t, id) != vorher && std::find(m_ersatz.begin(), m_ersatz.end(), id) == m_ersatz.end())
        m_ersatz.push_back(id);
}

std::vector<Rundenaufstellung> AufstellungsDialog::ersatzmeldungen() const
{
    std::vector<Rundenaufstellung> l;
    for (const int id : m_ersatz)
        l.push_back({id, ersatzleute(*turnier(), id)});
    return l;
}

void AufstellungsDialog::setzeAufstellung(int id, const std::vector<std::string> &neu)
{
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

// --- Digitale Startaufstellung ---------------------------------------------

namespace {
QString zeitpunktText(const std::string &iso)
{
    const QDateTime z = QDateTime::fromString(QString::fromStdString(iso), Qt::ISODate).toLocalTime();
    return z.isValid() ? anzeigeLocale().toString(z, datumsmuster(QStringLiteral("dd.MM. HH:mm"))) : AufstellungsDialog::tr("unbekannt");
}
std::string iso(const QDateTime &z) { return z.isValid() ? z.toString(Qt::ISODate).toStdString() : std::string(); }

QString fassung(const DigitaleAufstellung &a)
{
    return AufstellungsDialog::tr("Version %1, vom Team gespeichert %2").arg(a.version).arg(zeitpunktText(a.erstelltAm));
}

} // namespace

const Turnier *AufstellungsDialog::turnier() const
{
    return m_turnier >= 0 ? &m_v.turniere[static_cast<std::size_t>(m_turnier)] : nullptr;
}

bool AufstellungsDialog::fruehereRunde() const
{
    const Turnier *t = turnier();
    return t && m_runde >= 0 && m_runde < static_cast<int>(t->runden.size())
           && (m_runde < m_aktuell || !t->runden[static_cast<std::size_t>(m_runde)].beendet.empty());
}

QDateTime AufstellungsDialog::rundenbeginn() const
{
    if (!fruehereRunde())
        return {};
    const auto &l = turnier()->runden[static_cast<std::size_t>(m_runde)].istzeiten;
    return l.empty() ? QDateTime() : QDateTime::fromString(QString::fromStdString(l.front().start), Qt::ISODate);
}

QString AufstellungsDialog::verbindlichGrund() const
{
    const Turnier *t = turnier();
    if (!t || aufstellungskuerzel(*t, m_runde).empty())
        return tr("Übernommen wird vor jeder Runde, sobald sie angelegt ist. Bis dahin gibt es die Vorschau.");
    if (istTestveranstaltung(m_v))
        return tr("In einer Testveranstaltung gibt es nur die Vorschau: Der Abruf legt die Teams bei der ESV wirklich fest.");
    if (m_runde != m_aktuell || fruehereRunde())
        return tr("Übernommen wird nur für die anstehende oder laufende Runde.");
    return {};
}

QList<int> AufstellungsDialog::offeneTeams() const
{
    QList<int> l;
    const Turnier *t = turnier();
    for (int i = 0; t && i < m_teams->count(); ++i) {
        const int id = m_teams->item(i)->data(Qt::UserRole).toInt();
        const DigitaleAufstellung *a = rundenabruf(*t, m_runde, id);
        // Wer laut Nachsehen nichts hinterlegt hat oder abgelehnt wurde, bleibt draußen, bis jemand neu nachsieht.
        if (const auto v = m_vorschau.constFind(id); v != m_vorschau.constEnd() && v->version == 0)
            continue;
        // Ein abgelehnter Abruf wird nicht wiederholt, bevor jemand mit dem Team geredet hat; danach einzeln.
        if (aufstellungsanfrage(m_v, *t, id, true).turnier > 0 && (!a || a->stand == Abrufstand::Veraltet || a->stand == Abrufstand::KeineAufstellung))
            l << id;
    }
    return l;
}

QString AufstellungsDialog::onlineText(int starterId) const
{
    const DigitaleAufstellung *a = turnier() ? rundenabruf(*turnier(), m_runde, starterId) : nullptr;
    const bool uebernommen = a && a->stand == Abrufstand::Uebernommen;
    if (const auto v = m_vorschau.constFind(starterId); v != m_vorschau.constEnd()) {
        if (v->version == 0)
            return v->stand == Abrufstand::Konflikt ? tr("bitte klären") : tr("nicht online");
        if (!uebernommen)
            return tr("online");
        if (v->version > a->version)
            return tr("online geändert");
    }
    return uebernommen ? tr("übernommen") : QString();
}

void AufstellungsDialog::seheNach()
{
    QList<int> l;
    for (int i = 0; turnier() && i < m_teams->count(); ++i)
        if (const int id = m_teams->item(i)->data(Qt::UserRole).toInt(); aufstellungsanfrage(m_v, *turnier(), id, true).turnier > 0)
            l << id;
    if (m_laeuft || l.isEmpty() || (fruehereRunde() && !rundenbeginn().isValid()))
        return;
    m_vorschau.clear();
    m_alleNachsehen = true;
    rufeAb(l, false);
}

QStringList AufstellungsDialog::nachsehergebnis() const
{
    int online = 0;
    QStringList nicht, klaeren, neu;
    for (int i = 0; i < m_teams->count(); ++i) {
        const int id = m_teams->item(i)->data(Qt::UserRole).toInt();
        const QString nr = m_teams->item(i)->data(Qt::UserRole + 2).toString();
        const auto v = m_vorschau.constFind(id);
        if (v == m_vorschau.constEnd()) { // von Hand gemeldet: kennt die ESV nicht; sonst ohne Antwort geblieben
            if (aufstellungsanfrage(m_v, *turnier(), id, true).turnier == 0)
                nicht << nr;
            continue;
        }
        if (v->version == 0) {
            (v->stand == Abrufstand::Konflikt ? klaeren : nicht) << nr;
            continue;
        }
        ++online;
        if (const DigitaleAufstellung *a = rundenabruf(*turnier(), m_runde, id); a && a->stand == Abrufstand::Uebernommen && v->version > a->version)
            neu << nr;
    }
    QStringList l{online ? tr("Online aufgestellt: %1 von %2 Teams.").arg(online).arg(m_teams->count()) : tr("Kein Team hat online aufgestellt.")};
    const QString trenner = QStringLiteral(", ");
    if (!neu.isEmpty())
        l << tr("Seit der Übernahme online geändert, bitte einzeln übernehmen: Nr. %1").arg(neu.join(trenner));
    if (!nicht.isEmpty())
        l << tr("Nicht online, bitte von Hand ankreuzen: Nr. %1").arg(nicht.join(trenner));
    if (!klaeren.isEmpty())
        l << tr("Von der ESV abgelehnt, bitte mit dem Team klären: Nr. %1").arg(klaeren.join(trenner));
    return l;
}

bool AufstellungsDialog::frage(const QString &text, const QString &verb)
{
    return exportErsatz().rueckfrage ? exportErsatz().rueckfrage(windowTitle(), text) : Systemmeldung::bestaetige(this, windowTitle(), text, verb);
}

void AufstellungsDialog::rufeAb(const QList<int> &starter, bool verbindlich)
{
    if (m_laeuft || starter.isEmpty() || !turnier() || (verbindlich && !verbindlichGrund().isEmpty()))
        return;
    QString grund;
    if (!richteEsvEin(m_client, true, &grund))
        return beendeAbruf(grund);
    if (verbindlich
        && !frage(tr("%1: Aufstellung von %n Team(s) bei der ESV abrufen und übernehmen? Was für diese Runde angekreuzt ist, wird ersetzt.", nullptr,
                     static_cast<int>(starter.size())).arg(anzeigeRunde(m_v, *turnier(), m_runde))
                      + QStringLiteral("\n\n")
                      + tr("Die ESV vermerkt die Aufstellung als gelesen. Ab dem ersten Mal darf das Team in diesem Turnier nur noch zwischen den Personen "
                           "wechseln, die dann im Einsatz oder als Ersatz stehen. Das lässt sich nicht zurücknehmen."),
                  tr("Übernehmen")))
        return;
    m_offen = starter;
    m_verbindlich = verbindlich;
    m_uebernommen = m_ohne = m_konflikte = 0;
    m_laeuft = true;
    m_esvMeldung->setText(tr("Rufe die ESV ab …"));
    setzeTextrolle(m_esvMeldung, Farbrolle::Keine);
    m_esvMeldung->show();
    zeigeTeam();
    naechsterAbruf();
}

void AufstellungsDialog::naechsterAbruf()
{
    if (m_offen.isEmpty())
        return beendeAbruf();
    const int id = m_offen.first(); // bleibt stehen, bis die Antwort da ist
    const Aufstellungsanfrage a = aufstellungsanfrage(m_v, *turnier(), id, true);
    if (a.turnier <= 0) {
        m_offen.removeFirst();
        return naechsterAbruf();
    }
    m_client.startaufstellung(a.turnier, a.mannschaft, a.startkarte,
                              m_verbindlich ? QString::fromStdString(aufstellungskuerzel(*turnier(), m_runde)) : QString(),
                              m_verbindlich ? QDateTime() : rundenbeginn(),
                              [this, id](const EsvErgebnis<EsvStartaufstellung> &e) { beantworte(id, e); });
}

void AufstellungsDialog::uebernimmAntwort(const Starter &s, DigitaleAufstellung &a)
{
    m_gelesen = true;
    const auto aktive = aktiveImEinsatz(s, a, &a.meldung);
    a.stand = aktive.empty() ? Abrufstand::Konflikt : Abrufstand::Uebernommen;
    ++(aktive.empty() ? m_konflikte : m_uebernommen);
    merke(a);
    if (!aktive.empty()) {
        if (meldetErsatz(s.id))
            setzeErsatz(s.id, aktiveAlsErsatz(s, a));
        setzeAufstellung(s.id, aktive);
    }
}

// Nicht jedes Team einzeln auf die Zeitüberschreitung warten lassen: Alle übrigen behalten den letzten Stand.
void AufstellungsDialog::behalteLetztenStand(const Turnier &t, const std::string &kuerzel, const std::string &meldung)
{
    for (const int offen : std::as_const(m_offen)) {
        const Starter &x = *findeStarter(m_v, offen);
        const DigitaleAufstellung *l = letzteAufstellung(t, offen);
        DigitaleAufstellung alt = l ? *l : DigitaleAufstellung();
        alt.starterId = offen;
        alt.kuerzel = kuerzel;
        alt.stand = Abrufstand::Veraltet;
        alt.meldung = meldung;
        if (!l)
            alt.abgerufen.clear();
        const bool gilt = !kDigitaleAufstellungErprobung && letzterStandGilt(t, m_runde, x);
        merke(alt);
        m_vorschau.remove(offen);
        if (gilt) {
            if (meldetErsatz(offen))
                setzeErsatz(offen, aktiveAlsErsatz(x, alt));
            setzeAufstellung(offen, aktiveImEinsatz(x, alt));
        }
    }
}

void AufstellungsDialog::beantworte(int id, const EsvErgebnis<EsvStartaufstellung> &e)
{
    const Turnier &t = *turnier();
    const Starter *s = findeStarter(m_v, id);
    if (!s)
        return beendeAbruf();
    DigitaleAufstellung a;
    a.starterId = id;
    a.abgerufen = iso(QDateTime::currentDateTime());
    if (m_verbindlich)
        a.kuerzel = aufstellungskuerzel(t, m_runde);
    using Art = EsvFehler::Art;
    switch (e.fehler.art) {
    case Art::Keiner: {
        a.startkarte = e.wert.startkarte;
        a.version = e.wert.version;
        a.erstelltAm = iso(e.wert.erstelltAm);
        for (const EsvPerson &p : e.wert.einsatz)
            a.einsatz.push_back(p.id.toStdString());
        for (const EsvPerson &p : e.wert.ersatz)
            a.ersatz.push_back(p.id.toStdString());
        if (!m_verbindlich)
            break;
        uebernimmAntwort(*s, a);
        break;
    }
    case Art::NichtGefunden:
        a.stand = Abrufstand::KeineAufstellung;
        a.meldung = e.fehler.text.toStdString();
        ++m_ohne;
        break;
    case Art::Konflikt:
        a.stand = Abrufstand::Konflikt;
        a.meldung = e.fehler.text.toStdString();
        ++m_konflikte;
        break;
    case Art::Netz:
    case Art::Zertifikat:
    case Art::Server:
        if (m_verbindlich)
            behalteLetztenStand(t, a.kuerzel, e.fehler.text.toStdString());
        return beendeAbruf(e.fehler.text);
    default: // Zugang, Berechtigung, Programmfehler: träfe jedes weitere Team genauso
        return beendeAbruf(e.fehler.detail.isEmpty() ? e.fehler.text : e.fehler.text + QLatin1Char('\n') + e.fehler.detail);
    }
    if (!m_verbindlich) {
        m_vorschau.insert(id, a);
        if (a.version > 0 && !rundenbeginn().isValid()) // ein alter Stand ist nicht der letzte
            merke(a);
    } else if (e.fehler) {
        merke(a);
    }
    if (m_verbindlich)
        m_vorschau.remove(id);
    m_offen.removeFirst();
    zeigeTeam();
    naechsterAbruf();
}

void AufstellungsDialog::merke(const DigitaleAufstellung &a)
{
    merkeAbruf(m_v.turniere[static_cast<std::size_t>(m_turnier)], m_runde, a);
    m_abrufe.push_back({m_runde, a});
}

void AufstellungsDialog::beendeAbruf(const QString &fehler)
{
    const bool lief = std::exchange(m_laeuft, false), alle = std::exchange(m_alleNachsehen, false);
    m_offen.clear();
    QStringList l;
    if (lief && m_verbindlich) {
        if (m_uebernommen)
            l << tr("%n Team(s) übernommen.", nullptr, m_uebernommen);
        if (m_ohne)
            l << tr("%n Team(s) ohne Aufstellung bei der ESV: Es gilt der Papierausdruck.", nullptr, m_ohne);
        if (m_konflikte)
            l << tr("%n Team(s) nicht übernommen: bitte mit dem Team klären.", nullptr, m_konflikte);
    }
    if (lief && alle && !m_vorschau.isEmpty())
        l << nachsehergebnis();
    if (!fehler.isEmpty())
        l << fehler;
    if (alle && !fehler.isEmpty())
        l << tr("Alle Teams lassen sich weiter von Hand ankreuzen.");
    if (kDigitaleAufstellungErprobung && lief && m_verbindlich && (!fehler.isEmpty() || m_konflikte))
        l << tr("Wo nichts übernommen wurde, bleibt die Aufstellung, wie sie ist.");
    m_esvMeldung->setText(l.join(QLatin1Char('\n')));
    setzeTextrolle(m_esvMeldung, kDigitaleAufstellungErprobung || (fehler.isEmpty() && !(m_verbindlich && m_konflikte)) ? Farbrolle::Keine : Farbrolle::Fehler);
    m_esvMeldung->setVisible(!l.isEmpty());
    for (int i = 0; i < m_teams->count(); ++i)
        pruefeTeam(i);
    zeigeTeam();
}

void AufstellungsDialog::bestaetigeKarte()
{
    const Starter *s = gewaehlt();
    if (!s || m_laeuft || !turnier())
        return;
    const int bisher = vorliegendeStartkarte(*turnier(), *s);
    if (s->startkarteEsv <= bisher)
        return;
    if (!frage(tr("%1: Liegt Ihnen die Startkarte Version %2 vor, und haben Sie sie geprüft? Bisher gilt Version %3.")
                   .arg(QString::fromStdString(anzeigename(*s))).arg(s->startkarteEsv).arg(bisher),
               tr("Startkarte geprüft")))
        return;
    m_bestaetigt.push_back(s->id);
    bestaetigeStartkarte(m_v.turniere[static_cast<std::size_t>(m_turnier)], *s);
    zeigeEsv();
}

void AufstellungsDialog::setzeEsvKnoepfe(bool digital)
{
    const QString grund = verbindlichGrund();
    const bool alle = grund.isEmpty() && !offeneTeams().isEmpty(), ohneBeginn = fruehereRunde() && !rundenbeginn().isValid();
    m_esvNachsehen->setEnabled(!m_laeuft && !ohneBeginn);
    m_esvAlle->setEnabled(!m_laeuft && alle);
    m_esvAlle->setToolTip(!grund.isEmpty() ? grund
                          : alle           ? tr("Alle Teams, die für diese Runde noch nicht abgerufen sind")
                                           : tr("Es gibt online nichts mehr zu übernehmen. Meldet ein Team eine Änderung, dieses Team einzeln übernehmen."));
    m_esvTeam->setEnabled(!m_laeuft && digital && grund.isEmpty());
    m_esvTeam->setToolTip(!grund.isEmpty() ? grund : tr("Auch noch einmal, wenn das Team eine Änderung meldet"));
    m_esvVorschau->setText(fruehereRunde() ? tr("Stand zu Rundenbeginn") : tr("Vorschau"));
    m_esvVorschau->setEnabled(!m_laeuft && digital && !ohneBeginn);
    m_esvVorschau->setToolTip(ohneBeginn ? tr("Der Beginn dieser Runde ist nicht festgehalten.")
                                         : tr("Zeigt, wen die ESV im Einsatz und als Ersatz führt. Ändert nichts, auch nicht bei der ESV."));
}

// Was für die gewählte Runde vom Team vorliegt.
QStringList AufstellungsDialog::abrufstand(const Turnier &t, const Starter &s) const
{
    QStringList l;
    const DigitaleAufstellung *a = rundenabruf(t, m_runde, s.id);
    if (!a) {
        const QString grund = verbindlichGrund();
        l << (grund.isEmpty() ? tr("Für diese Runde noch nicht übernommen.") : grund);
        if (const DigitaleAufstellung *x = letzteAufstellung(t, s.id); x && !m_vorschau.contains(s.id) && !fruehereRunde())
            l << tr("Letzter bekannter Stand: %1, abgerufen %2.").arg(fassung(*x), zeitpunktText(x->abgerufen));
    } else if (a->stand == Abrufstand::Uebernommen) {
        l << tr("Übernommen für %1: %2, abgerufen %3.").arg(QString::fromStdString(a->kuerzel), fassung(*a), zeitpunktText(a->abgerufen));
        if (!entsprichtAbruf(t, m_runde, s))
            l << tr("Danach von Hand geändert.");
    } else if (a->stand == Abrufstand::KeineAufstellung) {
        l << kernText(a->meldung) + QLatin1Char('\n') + tr("Es gilt der Papierausdruck. Bitte das Team ansprechen und von Hand ankreuzen.");
    } else if (a->stand == Abrufstand::Konflikt) {
        l << tr("Nicht übernommen: %1").arg(kernText(a->meldung)) << tr("Bitte mit dem Team klären. Danach dieses Team noch einmal übernehmen oder von Hand ankreuzen.");
    } else {
        l << tr("Nicht aktuell: %1").arg(kernText(a->meldung))
          << (a->version > 0 ? tr("Letzter bekannter Stand: %1, abgerufen %2.").arg(fassung(*a), zeitpunktText(a->abgerufen))
                             : tr("Es liegt kein früherer Stand vor."));
    }
    return l;
}

void AufstellungsDialog::zeigeEsv()
{
    const Turnier *t = turnier();
    m_aktive->setEnabled(!m_laeuft);
    m_ok->setEnabled(!m_laeuft);
    if (m_rundenwahl)
        m_rundenwahl->setEnabled(!m_laeuft);
    if (!t || !m_esv->isVisibleTo(this))
        return;
    const Starter *s = gewaehlt();
    const bool digital = s && aufstellungsanfrage(m_v, *t, s->id, true).turnier > 0;
    setzeEsvKnoepfe(digital);
    const int geprueft = digital ? vorliegendeStartkarte(*t, *s) : -1;
    const bool karte = digital && s->startkarteEsv > geprueft;
    m_esvStartkarte->setVisible(karte);
    m_esvStartkarte->setEnabled(!m_laeuft);
    if (!digital) {
        m_esvStand->setText(s ? tr("Für dieses Team gibt es keine digitale Aufstellung.") : QString());
        return;
    }
    QStringList l = abrufstand(*t, *s);
    if (aufstellungsanfrage(m_v, *t, s->id).turnier == 0)
        l << tr("Die ESV hat dieses Turnier in der Startliste nicht als digital gemeldet. Nachsehen geht trotzdem.");
    if (const auto v = m_vorschau.constFind(s->id); v != m_vorschau.constEnd())
        l << (v->version > 0 ? tr("Vorschau: %1, %2 im Einsatz, %3 Ersatz.").arg(fassung(*v)).arg(v->einsatz.size()).arg(v->ersatz.size())
                             : tr("Vorschau: %1").arg(kernText(v->meldung)));
    if (karte)
        l << tr("Geprüft ist Startkarte Version %1, die ESV führt Version %2.").arg(geprueft).arg(s->startkarteEsv);
    const DigitaleAufstellung *a = rundenabruf(*t, m_runde, s->id);
    const bool warnen = a && a->stand != Abrufstand::Uebernommen && a->stand != Abrufstand::KeineAufstellung;
    m_esvStand->setText(l.join(QLatin1Char('\n')));
    setzeTextrolle(m_esvStand, warnen && !kDigitaleAufstellungErprobung ? Farbrolle::Fehler : Farbrolle::Keine);
}

void AufstellungsDialog::reject()
{
    if (m_laeuft) { // nur anhalten; was schon da ist, bleibt im Dialog
        m_client.abbrechen();
        m_gelesen = m_gelesen || m_verbindlich;
        return beendeAbruf(tr("Abruf angehalten."));
    }
    if (m_gelesen
        && !frage(tr("Die ESV hat Aufstellungen aus diesem Dialog schon als gelesen vermerkt. Ohne OK übernimmt das Programm sie nicht. Trotzdem verwerfen?"),
                  tr("Verwerfen")))
        return;
    QDialog::reject();
}

} // namespace tz
