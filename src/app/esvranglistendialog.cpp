#include "esvranglistendialog.h"

#include "esvzugang.h"
#include "kern/regelfassung.h"
#include "sprache.h"
#include "systemfarben.h"

#include <QComboBox>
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
enum Spalte { SpRang, SpDm, SpPunkte, SpPaar, SpVerein, SpNummer, SpSterne, SpAnzahl };

// Am Vortag des Turnierwochenendes gilt die Rangliste (4.2.4.1): der Freitag vor Samstag und Sonntag, sonst der Vortag.
QDate stichtag(const Veranstaltung &v, const Turnier &t)
{
    const QDate tag = QDate::fromString(QString::fromStdString(t.datum.empty() ? v.datumVon : t.datum), Qt::ISODate);
    if (!tag.isValid())
        return QDate::currentDate();
    return std::min(tag.addDays(tag.dayOfWeek() == Qt::Sunday ? -2 : -1), QDate::currentDate());
}
} // namespace

EsvRanglisteDialog::EsvRanglisteDialog(const Veranstaltung &v, int turnierId, QWidget *eltern)
    : QDialog(eltern), m_v(v), m_turnierId(turnierId)
{
    setWindowTitle(tr("DTV-Rangliste und Sternchenpaare"));
    const Turnier *t = turnier();
    QString grund;
    if (t)
        m_id = esvRanglisteZumTurnier(*t, regelnDesTurniers(m_v, *t), &grund);
    const bool moeglich = !m_id.isEmpty();

    auto *layout = new QVBoxLayout(this);
    auto *kopf = new QLabel(moeglich ? tr("DTV-Rangliste %1. Ein Stern setzt ein Paar für die erste Zwischenrunde, zwei Sterne für die zweite "
                                          "(TSO F I 4.2.4 und 4.4.4). Vorgeschlagen sind die bestplatzierten startenden Paare. Die Festlegung trifft die Turnierleitung.")
                                           .arg(m_id)
                                     : grund, this);
    kopf->setObjectName(QStringLiteral("esvRanglisteKopf"));
    kopf->setWordWrap(true);
    layout->addWidget(kopf);

    auto *zeile = new QHBoxLayout;
    zeile->addWidget(new QLabel(tr("Stichtag"), this));
    m_stand = new QDateEdit(t ? stichtag(m_v, *t) : QDate::currentDate(), this);
    m_stand->setCalendarPopup(true);
    m_stand->setDisplayFormat(datumsmuster(QStringLiteral("dd.MM.yyyy")));
    m_stand->setMaximumDate(QDate::currentDate());
    zeile->addWidget(m_stand);
    m_abrufen = new QPushButton(tr("Abrufen"), this);
    zeile->addWidget(m_abrufen);
    zeile->addStretch();
    layout->addLayout(zeile);

    m_tabelle = new QTableWidget(0, SpAnzahl, this);
    m_tabelle->setHorizontalHeaderLabels({tr("Rang"), tr("Platz DM"), tr("Punkte"), tr("Paar"), tr("Verein"), tr("Startnr."), tr("Sterne")});
    m_tabelle->verticalHeader()->hide();
    m_tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabelle->setMinimumSize(720, 360);
    layout->addWidget(m_tabelle, 1);
    m_uebersicht = new QLabel(this);
    m_uebersicht->setWordWrap(true);
    layout->addWidget(m_uebersicht);
    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    layout->addWidget(m_meldung);

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Close, this);
    m_uebernehmen = knoepfe->addButton(tr("Sterne übernehmen"), QDialogButtonBox::AcceptRole);
    m_uebernehmen->setEnabled(false);
    layout->addWidget(knoepfe);
    m_stand->setEnabled(moeglich);
    m_abrufen->setEnabled(moeglich);
    connect(m_abrufen, &QPushButton::clicked, this, &EsvRanglisteDialog::rufeAb);
    connect(m_uebernehmen, &QPushButton::clicked, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    if (moeglich)
        QMetaObject::invokeMethod(this, &EsvRanglisteDialog::rufeAb, Qt::QueuedConnection);
}

const Turnier *EsvRanglisteDialog::turnier() const
{
    for (const Turnier &t : m_v.turniere)
        if (t.id == m_turnierId)
            return &t;
    return nullptr;
}

void EsvRanglisteDialog::rufeAb()
{
    if (m_laedt)
        return;
    const auto fehler = [this](const QString &text) {
        m_meldung->setText(text);
        setzeTextrolle(m_meldung, Farbrolle::Fehler);
    };
    QString grund;
    if (!richteEsvEin(m_client, true, &grund)) {
        fehler(grund);
        return;
    }
    m_laedt = true;
    m_abrufen->setEnabled(false);
    m_uebernehmen->setEnabled(false);
    m_meldung->setText(tr("Rufe die Rangliste ab …"));
    setzeTextrolle(m_meldung, Farbrolle::Keine);
    // Heute gibt es den aktuellen Stand ohne Stichtag.
    const QDate stand = m_stand->date() == QDate::currentDate() ? QDate() : m_stand->date();
    m_client.ranglisten({m_id}, stand, [this, fehler](const EsvErgebnis<QList<EsvRangliste>> &e) {
        m_laedt = false;
        m_abrufen->setEnabled(true);
        const Turnier *t = turnier();
        if (!e.ok() || !t) {
            fehler(e.fehler.text);
            return;
        }
        const auto liste = std::find_if(e.wert.begin(), e.wert.end(), [this](const EsvRangliste &l) { return l.id == m_id; });
        if (liste == e.wert.end() || liste->starter.isEmpty()) {
            m_tabelle->setRowCount(0);
            m_uebersicht->clear();
            fehler(tr("Die ESV führt zu diesem Stichtag keine Rangliste %1.").arg(m_id));
            return;
        }
        m_liste = *liste;
        m_vorschlag = esvSternvorschlag(m_v, *t, m_liste, regelnDesTurniers(m_v, *t));
        fuelle();
        m_meldung->setText(tr("Stand der Rangliste: %1").arg(m_liste.stand.toString(datumsmuster(QStringLiteral("dd.MM.yyyy")))));
        m_uebernehmen->setEnabled(t->runden.empty());
    });
}

void EsvRanglisteDialog::fuelle()
{
    const Turnier *t = turnier();
    const bool begonnen = t && !t->runden.empty();
    // Schon vergebene Sterne bleiben stehen; ohne solche gilt der Vorschlag.
    bool vergeben = false;
    for (const EsvSternzeile &z : m_vorschlag.zeilen)
        vergeben = vergeben || z.sterne > 0;
    m_tabelle->setRowCount(static_cast<int>(m_vorschlag.zeilen.size()));
    for (int i = 0; i < m_vorschlag.zeilen.size(); ++i) {
        const EsvSternzeile &z = m_vorschlag.zeilen.at(i);
        const auto zelle = [&](int spalte, const QString &text, bool rechts = false) {
            auto *item = new QTableWidgetItem(text);
            if (rechts)
                item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            if (z.starterId == 0)
                item->setForeground(palette().color(QPalette::Disabled, QPalette::Text));
            m_tabelle->setItem(i, spalte, item);
        };
        zelle(SpRang, QString::number(z.rang), true);
        zelle(SpDm, z.rangDm > 0 ? QString::number(z.rangDm) : QString(), true);
        zelle(SpPunkte, locale().toString(z.punkte, 'f', 1), true);
        zelle(SpPaar, z.name);
        zelle(SpVerein, z.club);
        zelle(SpNummer, z.starterId == 0 ? tr("nicht gemeldet") : z.startet ? QString::number(z.startnummer) : tr("%1 (startet nicht)").arg(z.startnummer), true);
        zelle(SpSterne, QString());
        m_tabelle->removeCellWidget(i, SpSterne);
        if (z.starterId == 0 || !z.startet)
            continue;
        auto *wahl = new QComboBox;
        wahl->addItems({tr("ohne"), tr("★ 1. Zwischenrunde"), tr("★★ 2. Zwischenrunde")});
        wahl->setAccessibleName(tr("Sterne für %1").arg(z.name));
        wahl->setCurrentIndex(vergeben || begonnen ? z.sterne : z.vorschlag);
        wahl->setEnabled(!begonnen);
        connect(wahl, &QComboBox::currentIndexChanged, this, &EsvRanglisteDialog::zaehle);
        m_tabelle->setCellWidget(i, SpSterne, wahl);
    }
    m_tabelle->resizeColumnsToContents();
    m_tabelle->horizontalHeader()->setSectionResizeMode(SpPaar, QHeaderView::Stretch);
    zaehle();
}

QHash<int, int> EsvRanglisteDialog::sterne() const
{
    QHash<int, int> h;
    for (int i = 0; i < m_tabelle->rowCount() && i < m_vorschlag.zeilen.size(); ++i)
        if (const auto *wahl = qobject_cast<QComboBox *>(m_tabelle->cellWidget(i, SpSterne)); wahl && wahl->currentIndex() > 0)
            h.insert(m_vorschlag.zeilen.at(i).starterId, wahl->currentIndex());
    return h;
}

void EsvRanglisteDialog::zaehle()
{
    const Turnier *t = turnier();
    int eins = 0, zwei = 0;
    const QHash<int, int> gewaehlt = sterne();
    for (const int s : gewaehlt) {
        eins += s == 1;
        zwei += s == 2;
    }
    QStringList teile{tr("%1 von %2 startenden Paaren stehen in der Rangliste.").arg(m_vorschlag.inRangliste).arg(m_vorschlag.paare),
                      tr("Die Tabelle 4.2.4.5 sieht %1 Paare mit einem Stern und %2 mit zwei Sternen vor; gewählt sind %3 und %4.")
                          .arg(m_vorschlag.einStern).arg(m_vorschlag.zweiSterne).arg(eins).arg(zwei)};
    if (m_vorschlag.geteilt)
        teile << tr("Ein Rang an der Grenze ist geteilt: Alle Paare auf diesem Rang bekommen einen Stern (4.2.4.3).");
    // Die Übernahme ersetzt alle Sterne; wer nicht in der Rangliste steht, verlöre seinen sonst unbemerkt.
    int ohneRang = 0;
    if (t)
        for (const Meldung &m : t->meldungen)
            ohneRang += m.gesetztFuerRunde >= 2
                        && std::none_of(m_vorschlag.zeilen.begin(), m_vorschlag.zeilen.end(), [&](const EsvSternzeile &z) { return z.starterId == m.starterId; });
    if (ohneRang > 0)
        teile << tr("Gesetzt, aber nicht in der Rangliste: %1. Diese Sterne entfallen beim Übernehmen.").arg(ohneRang);
    if (t && !t->runden.empty())
        teile << tr("Das Turnier hat schon Runden: Die Sterne bleiben, wie sie sind.");
    m_uebersicht->setText(teile.join(QLatin1Char(' ')));
}

} // namespace tz
