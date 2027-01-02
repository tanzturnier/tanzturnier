#include "wdsfrangliste.h"
#include "wdsfdialog.h" // richteWdsfEin()

#include "sprache.h"
#include "systemfarben.h"

#include "kern/regelfassung.h"

#include <QCheckBox>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tz {

namespace {
enum Spalte { SpPlatz, SpPunkte, SpPaar, SpLand, SpNummer, SpFreilos, SpAnzahl };
}

WdsfRanglisteDialog::WdsfRanglisteDialog(const QString &token, const Veranstaltung &v, int turnierId, QWidget *eltern)
    : QDialog(eltern), m_v(v), m_turnierId(turnierId)
{
    setWindowTitle(tr("Weltrangliste und Sternpaare"));
    richteWdsfEin(m_client, token);
    const Turnier *t = turnier();
    QString grund;
    const bool moeglich = t && wdsfRanglisteZumTurnier(*t, m_filter, &grund);

    auto *layout = new QVBoxLayout(this);
    auto *kopf = new QLabel(
        moeglich ? tr("Weltrangliste %1 %2 der WDSF. Angekreuzte Paare bekommen ein Freilos für die erste Runde und steigen in der zweiten ein. "
                      "Maßgeblich ist die Rangliste vom Ersten des Turniermonats, ein Freilos gibt es nur für die Plätze 1 bis 50. "
                      "Die Festlegung trifft die Chairperson.")
                       .arg(m_filter.altersgruppe, m_filter.disziplin)
                 : grund,
        this);
    kopf->setWordWrap(true);
    layout->addWidget(kopf);

    auto *zeile = new QHBoxLayout;
    zeile->addWidget(new QLabel(tr("Stand der Rangliste"), this));
    m_stand = new QDateEdit(moeglich ? m_filter.datum : QDate::currentDate(), this);
    m_stand->setCalendarPopup(true);
    m_stand->setDisplayFormat(datumsmuster(QStringLiteral("dd.MM.yyyy")));
    m_stand->setMaximumDate(QDate::currentDate());
    zeile->addWidget(m_stand);
    m_abrufen = new QPushButton(tr("Abrufen"), this);
    zeile->addWidget(m_abrufen);
    m_nurGemeldete = new QCheckBox(tr("nur gemeldete Paare zeigen"), this);
    zeile->addWidget(m_nurGemeldete);
    zeile->addStretch();
    layout->addLayout(zeile);

    m_tabelle = new QTableWidget(0, SpAnzahl, this);
    m_tabelle->setHorizontalHeaderLabels({tr("Platz"), tr("Punkte"), tr("Paar"), tr("Land"), tr("Startnr."), tr("Freilos")});
    m_tabelle->verticalHeader()->hide();
    m_tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabelle->horizontalHeader()->setSectionResizeMode(SpPaar, QHeaderView::Stretch);
    m_tabelle->setMinimumSize(680, 360);
    layout->addWidget(m_tabelle, 1);
    m_uebersicht = new QLabel(this);
    m_uebersicht->setWordWrap(true);
    layout->addWidget(m_uebersicht);
    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    layout->addWidget(m_meldung);

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Close, this);
    m_uebernehmen = knoepfe->addButton(tr("Plätze und Freilose übernehmen"), QDialogButtonBox::AcceptRole);
    m_uebernehmen->setEnabled(false);
    layout->addWidget(knoepfe);

    m_stand->setEnabled(moeglich);
    m_abrufen->setEnabled(moeglich);
    connect(m_abrufen, &QPushButton::clicked, this, &WdsfRanglisteDialog::rufeAb);
    connect(m_nurGemeldete, &QCheckBox::toggled, this, [this] {
        for (int z = 0; z < m_tabelle->rowCount(); ++z)
            m_tabelle->setRowHidden(z, m_nurGemeldete->isChecked() && m_vorschlag.zeilen.at(z).starterId == 0);
    });
    connect(m_tabelle, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
        if (item->column() == SpFreilos)
            zaehle();
    });
    connect(m_uebernehmen, &QPushButton::clicked, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    if (moeglich)
        QMetaObject::invokeMethod(this, &WdsfRanglisteDialog::rufeAb, Qt::QueuedConnection);
}

const Turnier *WdsfRanglisteDialog::turnier() const
{
    for (const Turnier &t : m_v.turniere)
        if (t.id == m_turnierId)
            return &t;
    return nullptr;
}

void WdsfRanglisteDialog::zeige(const QString &text, bool fehler)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, fehler ? Farbrolle::Fehler : Farbrolle::Keine);
}

QSet<int> WdsfRanglisteDialog::gesetzt() const
{
    QSet<int> ids;
    for (int z = 0; z < m_tabelle->rowCount() && z < m_vorschlag.zeilen.size(); ++z)
        if (const QTableWidgetItem *item = m_tabelle->item(z, SpFreilos); item && item->checkState() == Qt::Checked)
            ids.insert(m_vorschlag.zeilen.at(z).starterId);
    return ids;
}

void WdsfRanglisteDialog::rufeAb()
{
    if (m_laedt)
        return;
    m_laedt = true;
    m_geladen = false;
    m_abrufen->setEnabled(false);
    m_uebernehmen->setEnabled(false);
    zeige(tr("Rufe die Rangliste ab …"));
    m_filter.datum = m_stand->date();
    const int lauf = ++m_lauf;
    const QDate stand = m_filter.datum;
    m_client.rangliste(m_filter, [this, lauf, stand](const WdsfErgebnis<QList<WdsfRanglistenplatz>> &e) {
        if (lauf != m_lauf)
            return;
        m_laedt = false;
        m_abrufen->setEnabled(true);
        const Turnier *t = turnier();
        if (!e.ok() || !t) {
            zeige(e.fehler.text, true);
            return;
        }
        m_vorschlag = wdsfSternpaare(m_v, *t, e.wert, regelnDesTurniers(m_v, *t));
        m_geladenerStand = stand;
        m_geladen = true;
        fuelle();
        zeige(e.wert.isEmpty() ? tr("Die WDSF führt zu diesem Stand keine Rangliste.") : QString(), e.wert.isEmpty());
        m_uebernehmen->setEnabled(!e.wert.isEmpty());
    });
}

// `vergeben`: Es gibt schon Freilose; dann gelten sie statt des Vorschlags.
void WdsfRanglisteDialog::fuelleZeile(int i, bool begonnen, bool vergeben)
{
    const WdsfSternzeile &z = m_vorschlag.zeilen.at(i);
    const auto zelle = [&](int spalte, const QString &text, bool rechts = false) {
        auto *item = new QTableWidgetItem(text);
        if (rechts)
            item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        if (z.starterId == 0)
            item->setForeground(palette().color(QPalette::Disabled, QPalette::Text));
        m_tabelle->setItem(i, spalte, item);
        return item;
    };
    zelle(SpPlatz, QString::number(z.platz), true);
    zelle(SpPunkte, QString::number(z.punkte), true);
    zelle(SpPaar, z.name);
    zelle(SpLand, z.land);
    zelle(SpNummer, z.starterId == 0 ? QString() : z.startet ? QString::number(z.startnummer) : tr("%1 (startet nicht)").arg(z.startnummer), true);
    QTableWidgetItem *frei = zelle(SpFreilos, QString());
    if (z.starterId != 0 && z.startet) {
        frei->setFlags(begonnen ? Qt::ItemIsSelectable : Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        frei->setCheckState((vergeben || begonnen ? z.gesetztFuerRunde >= 2 : z.vorschlag) ? Qt::Checked : Qt::Unchecked);
        if (z.platz > m_vorschlag.grenze)
            frei->setToolTip(tr("Platz %1 liegt hinter Platz %2: nach den Regeln kein Freilos.").arg(z.platz).arg(m_vorschlag.grenze));
    }
    m_tabelle->setRowHidden(i, m_nurGemeldete->isChecked() && z.starterId == 0);
}

void WdsfRanglisteDialog::fuelle()
{
    const Turnier *t = turnier();
    const bool begonnen = t && !t->runden.empty();
    // Schon vergebene Freilose bleiben angekreuzt; ohne solche gilt der Vorschlag.
    bool vergeben = false;
    for (const WdsfSternzeile &z : m_vorschlag.zeilen)
        vergeben = vergeben || z.gesetztFuerRunde >= 2;
    const QSignalBlocker sperre(m_tabelle);
    m_tabelle->setRowCount(static_cast<int>(m_vorschlag.zeilen.size()));
    for (int i = 0; i < m_vorschlag.zeilen.size(); ++i)
        fuelleZeile(i, begonnen, vergeben);
    m_tabelle->resizeColumnsToContents();
    m_tabelle->horizontalHeader()->setSectionResizeMode(SpPaar, QHeaderView::Stretch);
    zaehle();
}

void WdsfRanglisteDialog::zaehle()
{
    const Turnier *t = turnier();
    const int gewaehlt = static_cast<int>(gesetzt().size());
    QStringList teile;
    teile << tr("%1 von %2 startenden Paaren stehen in der Rangliste.").arg(m_vorschlag.inRangliste).arg(m_vorschlag.paare);
    teile << (m_vorschlag.hoechstens >= 0
                  ? tr("Bei %1 Paaren sieht die Rundentabelle höchstens %2 Freilose vor; angekreuzt sind %3.")
                        .arg(m_vorschlag.paare).arg(m_vorschlag.hoechstens).arg(gewaehlt)
                  : tr("Zu %1 Paaren nennt die Rundentabelle dieses Turniers keine Zahl der Freilose; angekreuzt sind %2.")
                        .arg(m_vorschlag.paare).arg(gewaehlt));
    if (t && !t->runden.empty())
        teile << tr("Das Turnier hat schon Runden: Die Freilose bleiben, wie sie sind; übernommen werden nur die Plätze.");
    m_uebersicht->setText(teile.join(QLatin1Char(' ')));
    setzeTextrolle(m_uebersicht, m_vorschlag.hoechstens >= 0 && gewaehlt > m_vorschlag.hoechstens ? Farbrolle::Fehler : Farbrolle::Keine);
}

} // namespace tz
