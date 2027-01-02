#include "esvveranstaltung.h"

#include "esvlizenzen.h"
#include "exportdialoge.h"

#include "esvwartebalken.h"
#include "esvzugang.h"
#include "sprache.h"
#include "systemfarben.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace tz {

namespace {
QString tag(const QDate &d)
{
    return d.isValid() ? d.toString(datumsmuster(QStringLiteral("dd.MM.yyyy"))) : QString();
}
int gemeldete(const EsvVeranstaltungsdaten &daten, int turnierId)
{
    int n = 0;
    for (const EsvStarter &s : daten.startliste.starter)
        for (const EsvMeldung &m : s.meldungen)
            n += m.turnierId == turnierId && m.meldung;
    return n;
}
} // namespace

EsvVeranstaltungDialog::EsvVeranstaltungDialog(QWidget *eltern) : QDialog(eltern), m_lader(m_client)
{
    setWindowTitle(tr("Veranstaltung aus der ESV"));
    auto *layout = new QVBoxLayout(this);
    auto *erklaerung = new QLabel(tr("Zeigt die Veranstaltungen, die die ESV für den eingetragenen Zugang freigibt, und legt aus einer davon "
                                     "eine neue Veranstaltung an: Turniere, Wertungsrichter, Turnierleitung und gemeldete Paare. "
                                     "Es wird nur gelesen, nichts an die ESV gesendet."),
                                  this);
    erklaerung->setWordWrap(true);
    layout->addWidget(erklaerung);
    if (const QString h = esvHerunterladenHinweis(); !h.isEmpty()) {
        auto *lizenz = new QLabel(h, this);
        lizenz->setObjectName(QStringLiteral("programmlizenzHinweis"));
        lizenz->setWordWrap(true);
        setzeTextrolle(lizenz, Farbrolle::Gedaempft);
        layout->addWidget(lizenz);
    }

    auto *zeile = new QHBoxLayout;
    m_laden = new QPushButton(tr("Liste neu laden"), this);
    m_laden->setAutoDefault(false);
    zeile->addStretch(1);
    zeile->addWidget(m_laden);
    layout->addLayout(zeile);

    baueListen(layout);
    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    m_meldung->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_meldung->setMinimumHeight(2 * m_meldung->fontMetrics().lineSpacing()); // sonst schöbe sich der Text über die Liste
    layout->addWidget(m_meldung);
    layout->addWidget(new EsvWartebalken(m_client, this));

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_anlegen = knoepfe->addButton(tr("Anlegen und öffnen"), QDialogButtonBox::ActionRole);
    layout->addWidget(knoepfe);

    verbinde(knoepfe);
    resize(720, std::max(660, sizeHint().height())); // Luft für längere Meldungen
    aktualisiere();
    // Erst nach dem Aufbau: der Schlüsselspeicher darf nachfragen.
    QTimer::singleShot(0, this, &EsvVeranstaltungDialog::ladeListe);
}

void EsvVeranstaltungDialog::baueListen(QVBoxLayout *layout)
{
    m_tabelle = new QTableWidget(0, 3, this);
    m_tabelle->setHorizontalHeaderLabels({tr("Datum"), tr("Veranstaltung"), tr("Ort")});
    m_tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabelle->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabelle->verticalHeader()->hide();
    m_tabelle->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tabelle->setMinimumSize(640, 140);
    layout->addWidget(m_tabelle, 1);

    m_turniere = new QTreeWidget(this);
    m_turniere->setHeaderLabels({tr("Turnier"), tr("Beginn"), tr("ESV-Nr."), tr("Hinweis")});
    m_turniere->setRootIsDecorated(false);
    m_turniere->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_turniere->header()->setStretchLastSection(false);
    m_turniere->setMinimumHeight(170);
    layout->addWidget(m_turniere, 2);
}

void EsvVeranstaltungDialog::verbinde(QDialogButtonBox *knoepfe)
{
    connect(m_laden, &QPushButton::clicked, this, &EsvVeranstaltungDialog::ladeListe);
    connect(m_tabelle, &QTableWidget::itemSelectionChanged, this, &EsvVeranstaltungDialog::gewaehlt);
    connect(m_turniere, &QTreeWidget::itemChanged, this, &EsvVeranstaltungDialog::aktualisiere);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &EsvVeranstaltungDialog::reject);
    connect(m_anlegen, &QPushButton::clicked, this, [this] {
        if (!m_datenDa || angekreuzt().isEmpty())
            return;
        m_veranstaltung = veranstaltungAusEsv(m_daten, angekreuzt(), &m_bericht);
        accept();
    });

    connect(&m_lader, &EsvVeranstaltungslader::schritt, this, [this](const QString &text) { zeige(text); });
    connect(&m_lader, &EsvVeranstaltungslader::listeGeladen, this, &EsvVeranstaltungDialog::zeigeListe);
    connect(&m_lader, &EsvVeranstaltungslader::datenGeladen, this, &EsvVeranstaltungDialog::zeigeTurniere);
    connect(&m_lader, &EsvVeranstaltungslader::fehlgeschlagen, this, [this](const QString &text) {
        m_laedt = false;
        zeige(text, true);
        aktualisiere();
    });
}

void EsvVeranstaltungDialog::zeigeListe(const QList<EsvVeranstaltungKurz> &l)
{
    m_laedt = false;
    m_liste = l;
    std::stable_sort(m_liste.begin(), m_liste.end(), [](const EsvVeranstaltungKurz &a, const EsvVeranstaltungKurz &b) { return a.von < b.von; });
    m_tabelle->setRowCount(static_cast<int>(m_liste.size()));
    for (int z = 0; z < m_liste.size(); ++z) {
        const EsvVeranstaltungKurz &k = m_liste.at(z);
        const QString datum = !k.bis.isValid() || k.bis == k.von ? tag(k.von) : QStringLiteral("%1 – %2").arg(tag(k.von), tag(k.bis));
        const QStringList zellen{datum, k.titel.isEmpty() ? tr("(ohne Titel)") : k.titel, k.ort};
        for (int s = 0; s < zellen.size(); ++s)
            m_tabelle->setItem(z, s, new QTableWidgetItem(zellen.at(s)));
    }
    m_tabelle->resizeColumnToContents(0);
    zeige(m_liste.isEmpty() ? tr("Die ESV gibt für diesen Zugang zurzeit keine Veranstaltung frei.")
                            : tr("%n Veranstaltung(en). Eine auswählen, um ihre Turniere zu sehen.", nullptr, static_cast<int>(m_liste.size())));
    aktualisiere();
    if (m_liste.size() == 1)
        m_tabelle->selectRow(0);
}

void EsvVeranstaltungDialog::zeigeTurniere(const EsvVeranstaltungsdaten &daten)
{
    m_laedt = false;
    m_daten = daten;
    merkeEsvBestand(daten);
    m_datenDa = true;
    m_turniere->clear();
    int moeglich = 0;
    for (const EsvTurnier &t : daten.veranstaltung.turniere) {
        QString grund;
        const bool ok = esvTurnierUebernehmbar(t, &grund);
        const QString zeit = t.startzeitKorrigiert.isEmpty() ? t.startzeit : t.startzeitKorrigiert;
        auto *z = new QTreeWidgetItem(m_turniere, {esvTurnierKurz(t), zeit, QString::number(t.id),
                                                   ok ? tr("%n Meldung(en)", nullptr, gemeldete(daten, t.id)) : grund});
        z->setData(0, Qt::UserRole, t.id);
        z->setFlags(ok ? z->flags() | Qt::ItemIsUserCheckable : z->flags() & ~Qt::ItemIsEnabled);
        z->setCheckState(0, ok ? Qt::Checked : Qt::Unchecked);
        moeglich += ok;
    }
    QString text = tr("%1 von %2 Turnieren lassen sich übernehmen.").arg(moeglich).arg(daten.veranstaltung.turniere.size());
    if (daten.startliste.status == 0 || daten.startliste.status == 1)
        text += QLatin1Char(' ') + tr("Der Meldestand ist bei der ESV noch nicht final.");
    for (const QString &h : daten.hinweise)
        text += QLatin1Char(' ') + h;
    zeige(text);
    aktualisiere();
}

void EsvVeranstaltungDialog::zeige(const QString &text, bool fehler)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, fehler ? Farbrolle::Fehler : Farbrolle::Keine);
}

QList<int> EsvVeranstaltungDialog::angekreuzt() const
{
    QList<int> l;
    for (int i = 0; i < m_turniere->topLevelItemCount(); ++i)
        if (m_turniere->topLevelItem(i)->checkState(0) == Qt::Checked)
            l << m_turniere->topLevelItem(i)->data(0, Qt::UserRole).toInt();
    return l;
}

void EsvVeranstaltungDialog::aktualisiere()
{
    m_laden->setEnabled(!m_laedt);
    m_tabelle->setEnabled(!m_laedt);
    m_anlegen->setEnabled(!m_laedt && m_datenDa && !angekreuzt().isEmpty());
}

void EsvVeranstaltungDialog::ladeListe()
{
    if (m_laedt)
        return;
    m_lader.abbrechen();
    m_liste.clear();
    m_tabelle->setRowCount(0);
    m_turniere->clear();
    m_datenDa = false;
    QString grund;
    if (!richteEsvEin(m_client, true, &grund)) {
        zeige(grund, true);
        aktualisiere();
        return;
    }
    m_laedt = true;
    aktualisiere();
    m_lader.ladeListe();
}

void EsvVeranstaltungDialog::gewaehlt()
{
    const int z = m_tabelle->currentRow();
    if (m_laedt || z < 0 || z >= m_liste.size() || m_tabelle->selectedItems().isEmpty())
        return;
    m_turniere->clear();
    m_datenDa = false;
    m_laedt = true;
    aktualisiere();
    m_lader.ladeDaten(m_liste.at(z).id);
}

void EsvVeranstaltungDialog::reject()
{
    m_lader.abbrechen();
    QDialog::reject();
}

// --- Startliste erneut laden --------------------------------------------------

QString esvAbgleichText(const EsvAbgleichbericht &b)
{
    if (b.neu + b.abgemeldet + b.entfernt + b.gesperrt == 0)
        return EsvStartlisteDialog::tr("Meldungen unverändert. Stammdaten und Startbuch von %1 Startern neu geschrieben.").arg(b.aktualisiert);
    return EsvStartlisteDialog::tr("%1 neue Meldungen, %2 abgemeldet, %3 entfallen, %4 wegen Startsperre entfernt. Stammdaten und Startbuch von %5 "
                                   "Startern neu geschrieben.")
        .arg(b.neu).arg(b.abgemeldet).arg(b.entfernt).arg(b.gesperrt).arg(b.aktualisiert);
}

EsvStartlisteDialog::EsvStartlisteDialog(const Veranstaltung &v, QWidget *eltern) : QDialog(eltern), m_veranstaltung(v), m_lader(m_client)
{
    setWindowTitle(tr("Startliste aus der ESV aktualisieren"));
    auto *layout = new QVBoxLayout(this);
    const QDateTime stand = QDateTime::fromString(QString::fromStdString(v.esv.geladen), Qt::ISODate);
    auto *erklaerung = new QLabel(tr("Zuletzt geladen: %1, Meldestand %2.\n\nDie Daten der ESV ersetzen Stammdaten, Startbuch und Meldungen. "
                                     "Startnummern, Check-in, von Hand gemeldete Starter und Abmeldungen im Programm bleiben. Begonnene "
                                     "Turniere behalten ihr Starterfeld.")
                                      .arg(stand.isValid() ? stand.toString(datumsmuster(QStringLiteral("dd.MM.yyyy hh:mm"))) : tr("nie"),
                                           esvMeldestandText(v.esv.status)),
                                  this);
    erklaerung->setWordWrap(true);
    erklaerung->setMinimumWidth(560);
    layout->addWidget(erklaerung);
    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    layout->addWidget(m_meldung);
    layout->addWidget(new EsvWartebalken(m_client, this));
    m_hinweise = new QPlainTextEdit(this);
    m_hinweise->setReadOnly(true);
    m_hinweise->setMinimumHeight(140);
    m_hinweise->hide();
    layout->addWidget(m_hinweise, 1);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_laden = knoepfe->addButton(tr("Neu laden"), QDialogButtonBox::ActionRole);
    m_uebernehmen = knoepfe->addButton(tr("Übernehmen"), QDialogButtonBox::ActionRole);
    m_uebernehmen->setEnabled(false);
    layout->addWidget(knoepfe);
    const auto zeige = [this](const QString &text, bool fehler) {
        m_meldung->setText(text);
        setzeTextrolle(m_meldung, fehler ? Farbrolle::Fehler : Farbrolle::Keine);
    };
    connect(m_laden, &QPushButton::clicked, this, &EsvStartlisteDialog::lade);
    connect(m_uebernehmen, &QPushButton::clicked, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &EsvStartlisteDialog::reject);
    connect(&m_lader, &EsvVeranstaltungslader::schritt, this, [zeige](const QString &text) { zeige(text, false); });
    connect(&m_lader, &EsvVeranstaltungslader::datenGeladen, this, [this, zeige](const EsvVeranstaltungsdaten &daten) {
        m_laden->setEnabled(true);
        m_daten = daten;
        Veranstaltung probe = m_veranstaltung; // Vorschau; übernommen wird erst nach dem Dialog
        const EsvAbgleichbericht b = aktualisiereAusEsv(probe, daten);
        m_uebernehmen->setEnabled(b.fehler.isEmpty());
        zeige(!b.fehler.isEmpty() ? b.fehler
                                  : tr("Meldestand der ESV: %1.").arg(esvMeldestandText(daten.startliste.status)) + QLatin1Char(' ') + esvAbgleichText(b),
              !b.fehler.isEmpty());
        merkeEsvBestand(daten);
        const QStringList hinweise = daten.hinweise + b.hinweise;
        m_hinweise->setPlainText(hinweise.join(QLatin1Char('\n')));
        m_hinweise->setVisible(!hinweise.isEmpty());
        if (b.fehler.isEmpty())
            m_uebernehmen->setDefault(true);
    });
    connect(&m_lader, &EsvVeranstaltungslader::fehlgeschlagen, this, [this, zeige](const QString &text) {
        m_laden->setEnabled(true);
        zeige(text, true);
    });
    QTimer::singleShot(0, this, &EsvStartlisteDialog::lade);
}

void EsvStartlisteDialog::lade()
{
    m_uebernehmen->setEnabled(false);
    m_hinweise->hide();
    QString grund;
    const bool bereit = richteEsvEin(m_client, true, &grund);
    m_laden->setEnabled(!bereit);
    if (bereit) {
        m_lader.ladeDaten(m_veranstaltung.esv.veranstaltung); // meldet seine Schritte selbst
    } else {
        m_meldung->setText(grund);
        setzeTextrolle(m_meldung, Farbrolle::Fehler);
    }
}

void EsvStartlisteDialog::reject()
{
    m_lader.abbrechen();
    QDialog::reject();
}

} // namespace tz
