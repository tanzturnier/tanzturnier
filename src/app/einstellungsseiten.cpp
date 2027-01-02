#include "einstellungsseiten.h"

#include "tabellenaufbau.h"
#include "anzeigenamen.h"
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "umbruchzeile.h"

#include "kern/errechnetekombination.h"
#include "kern/kombiniert.h"
#include "kern/startgeld.h"

#include <QCheckBox>
#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTime>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }
std::string ss(const QString &s) { return s.trimmed().toStdString(); }

QTableWidgetItem *festesItem(const QString &text, Qt::Alignment a = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    i->setTextAlignment(a);
    return i;
}

QTableWidget *neueTabelle(QWidget *eltern, const QStringList &kopf)
{
    auto *t = new QTableWidget(0, static_cast<int>(kopf.size()), eltern);
    t->setHorizontalHeaderLabels(kopf);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->verticalHeader()->hide();
    t->setAlternatingRowColors(true);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    return t;
}

QLabel *hinweis(const QString &text, QWidget *eltern)
{
    auto *l = new QLabel(text, eltern);
    l->setObjectName(QStringLiteral("hinweis"));
    l->setWordWrap(true);
    return l;
}

bool hatWertungen(const Turnier &t)
{
    return std::any_of(t.runden.begin(), t.runden.end(), [](const Runde &r) { return !ohneWertungen(r); });
}

QString beginnText(const Turnier &t)
{
    const QDate d = QDate::fromString(qs(t.datum), Qt::ISODate);
    QString text = d.isValid() ? QLocale().toString(d, datumsmuster(QStringLiteral("ddd dd.MM.yyyy"))) : QString();
    if (!t.uhrzeit.empty())
        text += (text.isEmpty() ? QString() : QStringLiteral("  ")) + qs(t.uhrzeit);
    return text;
}

QString zahl(double x)
{
    return x > 0 ? QLocale().toString(x) : QString();
}

} // namespace

// ---------------------------------------------------------------------------
// Turniere
// ---------------------------------------------------------------------------

TurniereSeite::TurniereSeite(Kontext &k, QWidget *eltern)
    : Seite(k, eltern)
{
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(ueberschrift(tr("Turniere der Veranstaltung")));

    auto *knoepfe = new Umbruchzeile;
    auto *neu = knopf(tr("Neues Turnier"), this);
    auto *dupl = knopf(tr("Duplizieren …"), this);
    auto *weg = knopf(tr("Löschen …"), this);
    auto *hoch = knopf(tr("Nach oben"), this);
    auto *runter = knopf(tr("Nach unten"), this);
    auto *sortieren = knopf(tr("Nach Beginn sortieren"), this);
    sortieren->setToolTip(tr("Ordnet alle Turniere nach Datum und Uhrzeit; Turniere ohne Datum ans Ende"));
    for (QPushButton *b : {neu, dupl, weg})
        knoepfe->addWidget(b);
    knoepfe->addSpacing(16);
    for (QPushButton *b : {hoch, runter, sortieren})
        knoepfe->addWidget(b);
    auto *kombi = knopf(tr("Errechnete Kombination …"), this);
    kombi->setToolTip(tr("Ergebnis der Kombination aus einem Standard- und einem Lateinturnier errechnen"));
    knoepfe->addSpacing(16);
    knoepfe->addWidget(kombi);
    connect(kombi, &QPushButton::clicked, this, [this] {
        if (m_k.errechneteKombination)
            m_k.errechneteKombination();
    });
    auto *startgeld = knopf(tr("Startgelder festlegen …"), this);
    startgeld->setObjectName(QStringLiteral("startgelderFestlegen"));
    startgeld->setToolTip(tr("Startgeld und Nachmeldezuschlag einmal eingeben und auf mehrere Turniere verteilen"));
    knoepfe->addWidget(startgeld);
    connect(startgeld, &QPushButton::clicked, this, [this] {
        if (m_k.startgelderFestlegen)
            m_k.startgelderFestlegen();
    });
    knoepfe->addStretch();
    m_zaehler = new QLabel(this);
    knoepfe->addWidget(m_zaehler);
    layout->addLayout(knoepfe);

    m_tabelle = neueTabelle(this, {tr("Pos."), tr("Kürzel"), tr("Turnier"), tr("Beginn"), tr("Fläche"),
                                   tr("Meldungen"), tr("WR"), tr("Runden"), tr("Stand")});
    m_tabelle->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(m_tabelle, 1);
    layout->addWidget(hinweis(tr("Doppelklick öffnet das Turnier. Die Reihenfolge hier ist auch die Reihenfolge "
                                 "links in der Navigation."),
                              this));

    connect(neu, &QPushButton::clicked, this, [this] { neuesTurnier(); });
    connect(dupl, &QPushButton::clicked, this, &TurniereSeite::duplizierenDialog);
    connect(weg, &QPushButton::clicked, this, &TurniereSeite::loeschenDialog);
    connect(hoch, &QPushButton::clicked, this, [this] {
        if (gewaehlt() > 0)
            verschiebe(gewaehlt(), -1);
    });
    connect(runter, &QPushButton::clicked, this, [this] {
        if (gewaehlt() >= 0 && gewaehlt() + 1 < m_tabelle->rowCount())
            verschiebe(gewaehlt(), 1);
    });
    connect(sortieren, &QPushButton::clicked, this, [this] { sortiere(); });
    connect(m_tabelle, &QTableWidget::cellDoubleClicked, this, [this](int z) {
        if (m_k.zeigeTurnier)
            m_k.zeigeTurnier(z);
    });
}

void TurniereSeite::zeige(int)
{
    m_turnier = -1;
    fuelle();
}

void TurniereSeite::fuelle()
{
    const int vorher = gewaehlt();
    const Veranstaltung &v = *m_k.v;
    const Tabellenaufbau aufbau(m_tabelle);
    m_tabelle->setRowCount(static_cast<int>(v.turniere.size()));
    for (int z = 0; z < m_tabelle->rowCount(); ++z) {
        const Turnier &t = v.turniere[static_cast<size_t>(z)];
        m_tabelle->setItem(z, 0, festesItem(QString::number(z + 1), Qt::AlignRight | Qt::AlignVCenter));
        m_tabelle->setItem(z, 1, festesItem(qs(t.kuerzel)));
        m_tabelle->setItem(z, 2, festesItem(anzeigeTitel(t, z)));
        m_tabelle->setItem(z, 3, festesItem(beginnText(t)));
        const Flaeche *f = findeFlaeche(v, t.flaecheId);
        m_tabelle->setItem(z, 4, festesItem(f ? qs(f->kuerzel) : QString(), Qt::AlignCenter));
        m_tabelle->setItem(z, 5, festesItem(QString::number(t.meldungen.size()), Qt::AlignCenter));
        m_tabelle->setItem(z, 6, festesItem(QString::number(t.wertungsrichterIds.size()), Qt::AlignCenter));
        m_tabelle->setItem(z, 7, festesItem(t.runden.empty() ? QStringLiteral("–") : QString::number(t.runden.size()),
                                            Qt::AlignCenter));
        // B24: Zustandszeichen und Kurzstand wie in der Navigation („● läuft · VR: 36“).
        const Turnierstand st = anzeigestand(v, t);
        const QString zustand = kernText(standText(st));
        auto *stand = festesItem(st.kurz.empty() ? zustand : QStringLiteral("%1 · %2").arg(zustand, anzeigeKurzstand(st.kurz)));
        stand->setIcon(zustandsSymbol(st.zustand));
        stand->setToolTip(stand->text());
        m_tabelle->setItem(z, 8, stand);
    }
    m_zaehler->setText(tr("%1 Turnier(e)").arg(v.turniere.size()));
    waehle(std::min(vorher, m_tabelle->rowCount() - 1));
}

int TurniereSeite::gewaehlt() const
{
    return m_tabelle->selectedItems().isEmpty() ? -1 : m_tabelle->currentRow();
}

void TurniereSeite::waehle(int index)
{
    if (index >= 0 && index < m_tabelle->rowCount())
        m_tabelle->selectRow(index);
}

void TurniereSeite::nachAenderung(int auswahl)
{
    if (m_k.turnierliste)
        m_k.turnierliste(); // baut die Navigation neu, ruft zeige() und meldet die Änderung
    else
        m_k.geaendert();
    fuelle();
    waehle(auswahl);
}

int TurniereSeite::neuesTurnier()
{
    m_k.v->turniere.push_back(vorlageTurnier(*m_k.v, m_k.regelwerk));
    uebernimmVerband(*m_k.v, m_k.v->turniere.back());
    const int i = static_cast<int>(m_k.v->turniere.size()) - 1;
    nachAenderung(i);
    return i;
}

int TurniereSeite::dupliziere(int index, bool mitMeldungen)
{
    const int i = dupliziereTurnier(*m_k.v, index, mitMeldungen);
    if (i >= 0)
        nachAenderung(i);
    return i;
}

int TurniereSeite::verschiebe(int index, int schritte)
{
    const int i = verschiebeTurnier(*m_k.v, index, schritte);
    if (i != index)
        nachAenderung(i);
    return i;
}

void TurniereSeite::sortiere()
{
    const int id = gewaehlt() >= 0 ? m_k.v->turniere[static_cast<size_t>(gewaehlt())].id : 0;
    sortiereTurniereNachBeginn(*m_k.v);
    int auswahl = 0;
    for (int i = 0; i < static_cast<int>(m_k.v->turniere.size()); ++i)
        if (m_k.v->turniere[static_cast<size_t>(i)].id == id)
            auswahl = i;
    nachAenderung(auswahl);
}

void TurniereSeite::loesche(int index)
{
    entferneTurnier(*m_k.v, index);
    nachAenderung(std::min(index, static_cast<int>(m_k.v->turniere.size()) - 1));
}

void TurniereSeite::duplizierenDialog()
{
    const int i = gewaehlt();
    if (i < 0)
        return;
    const Turnier &t = m_k.v->turniere[static_cast<size_t>(i)];
    QDialog dialog(this);
    alsSheet(&dialog); // macOS: Sheet am Hauptfenster
    dialog.setWindowTitle(tr("Turnier duplizieren"));
    auto *l = new QVBoxLayout(&dialog);
    l->addWidget(new QLabel(tr("Kopie von „%1“ anlegen: Angaben, Tänze, Fläche, Wertungsrichter und "
                               "Turnierleitung werden übernommen, Runden und Wertungen nicht.")
                                .arg(anzeigeTitel(t, i)),
                            &dialog));
    l->itemAt(0)->widget()->setProperty("wordWrap", true);
    auto *meldungen = new QCheckBox(tr("Auch die %1 Meldungen übernehmen").arg(t.meldungen.size()), &dialog);
    meldungen->setEnabled(!t.meldungen.empty());
    l->addWidget(meldungen);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    knoepfe->button(QDialogButtonBox::Ok)->setText(tr("Duplizieren"));
    connect(knoepfe, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    l->addWidget(knoepfe);
    dialog.resize(460, dialog.sizeHint().height());
    if (dialog.exec() != QDialog::Accepted)
        return;
    dupliziere(i, meldungen->isChecked());
}

void TurniereSeite::loeschenDialog()
{
    if (const int i = gewaehlt(); darfLoeschen(m_k, this, i))
        loesche(i);
}

bool TurniereSeite::darfLoeschen(Kontext &k, QWidget *fenster, int i)
{
    if (i < 0 || i >= static_cast<int>(k.v->turniere.size()))
        return false;
    const Turnier &t = k.v->turniere[static_cast<size_t>(i)];
    if (const QString bei = k.turnierBearbeitetVon ? k.turnierBearbeitetVon(t.id) : QString(); !bei.isEmpty()) {
        Systemmeldung::information(fenster, tr("Turnier löschen"),
                                 tr("„%1“ wird gerade an Rechner „%2“ bearbeitet und kann nicht gelöscht werden.")
                                     .arg(anzeigeTitel(t, i), bei));
        return false;
    }
    // Kombiniert: Das Löschen gibt die Meldungen der Partner zurück (entferneTurnier), ändert also auch diese Turniere.
    if (k.turnierBearbeitetVon)
        for (const Turnier *p : partnerturniere(*k.v, t))
            if (const QString bei = k.turnierBearbeitetVon(p->id); !bei.isEmpty()) {
                Systemmeldung::information(fenster, tr("Turnier löschen"), tr("„%1“ tanzt gemeinsam mit „%2“, und das wird gerade an Rechner „%3“ "
                                                                         "bearbeitet. Bitte dort die Seite verlassen und dann noch einmal löschen.")
                                                                          .arg(anzeigeTitel(t, i), anzeigeTitel(*p, static_cast<int>(p - k.v->turniere.data())), bei));
                return false;
            }
    QString frage = tr("„%1“ löschen?").arg(anzeigeTitel(t, i));
    const auto eigene = std::count_if(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) { return ursprungDerMeldung(t, m) == t.id; });
    if (eigene > 0)
        frage += QLatin1Char('\n') + tr("%1 Meldungen fallen weg; die Starter bleiben in der zentralen Liste.").arg(eigene);
    for (const Turnier *p : partnerturniere(*k.v, t))
        frage += QLatin1Char('\n') + tr("Das Turnier ist mit „%1“ kombiniert. Dessen %2 Meldungen gehen dorthin zurück und bleiben erhalten.")
                                         .arg(anzeigeTitel(*p, static_cast<int>(p - k.v->turniere.data())))
                                         .arg(std::count_if(t.meldungen.begin(), t.meldungen.end(), [p](const Meldung &m) { return m.ursprungTurnierId == p->id; }));
    if (const Turnier *f = fuehrendesTurnier(*k.v, t))
        frage += QLatin1Char('\n') + tr("Das Turnier wird gemeinsam mit „%1“ getanzt. Seine %2 Meldungen stehen dort und bleiben dort stehen; seine eigenen Plätze "
                                         "gibt es danach nicht mehr. Sollen die Meldungen wegfallen, bitte zuerst dort die Kombination lösen. Das Startgeld dieser Paare bleibt so hoch wie bisher.")
                                         .arg(anzeigeTitel(*f, static_cast<int>(f - k.v->turniere.data())))
                                         .arg(std::count_if(f->meldungen.begin(), f->meldungen.end(), [&](const Meldung &m) { return m.ursprungTurnierId == t.id; }));
    if (hatWertungen(t))
        frage += QLatin1Char('\n') + tr("Das Turnier enthält schon Wertungen – sie gehen verloren.");
    // R2-KW-6: Bezahltes Geld bleibt gebucht und muss von Hand erstattet werden.
    if (const Cent bezahlt = berechneStartgeld(*k.v).turniere[static_cast<size_t>(i)].bezahlt; bezahlt > 0)
        frage += QLatin1Char('\n') + tr("Für dieses Turnier ist Startgeld bezahlt: %1. Die Buchungen bleiben stehen; zurückgezahlt wird nichts von selbst.")
                                         .arg(anzeigeZahl(betragText(bezahlt)));
    for (const ErrechneteKombination &e : k.v->errechneteKombinationen)
        if (e.standardId == t.id || e.lateinId == t.id)
            frage += QLatin1Char('\n') + tr("Die errechnete Kombination „%1“ entfällt.").arg(qs(kombinationstitel(*k.v, e)));
    return Systemmeldung::question(fenster, tr("Turnier löschen"), frage, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
           == QMessageBox::Yes;
}

// ---------------------------------------------------------------------------
// Flächen
// ---------------------------------------------------------------------------

FlaechenSeite::FlaechenSeite(Kontext &k, QWidget *eltern)
    : Seite(k, eltern)
{
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(ueberschrift(tr("Tanzflächen")));
    auto *knoepfe = new QHBoxLayout;
    auto *plus = knopf(tr("Fläche hinzufügen"), this);
    auto *minus = knopf(tr("Entfernen …"), this);
    knoepfe->addWidget(plus);
    knoepfe->addWidget(minus);
    knoepfe->addStretch();
    layout->addLayout(knoepfe);
    m_tabelle = neueTabelle(this, {tr("Kürzel"), tr("Belag"), tr("Länge (m)"), tr("Breite (m)"), tr("Halle"),
                                   tr("Turniere"), tr("Max. Paare")});
    m_tabelle->horizontalHeaderItem(6)->setToolTip(tr("So viele Paare tanzen im Normalfall höchstens zugleich. Leer = Vorgabe "
                                                      "des Zeitplans; je Turnier und je Runde im Zeitplan übersteuerbar."));
    m_tabelle->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tabelle->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    layout->addWidget(m_tabelle, 1);
    layout->addWidget(hinweis(tr("Die Fläche wird je Turnier im Reiter „Allgemein“ gewählt. Felder direkt in der "
                                 "Tabelle bearbeiten. „Max. Paare“: so viele tanzen im Normalfall höchstens zugleich; danach "
                                 "richten sich die Gruppen im Zeitplan und der Vorschlag beim Auslosen (leer = Vorgabe des "
                                 "Zeitplans)."),
                              this));
    connect(m_tabelle, &QTableWidget::itemChanged, this, &FlaechenSeite::zelleGeaendert);
    connect(plus, &QPushButton::clicked, this, [this] {
        fuegeHinzu();
        const int z = m_tabelle->rowCount() - 1;
        m_tabelle->setCurrentCell(z, 1);
        m_tabelle->editItem(m_tabelle->item(z, 1));
    });
    connect(minus, &QPushButton::clicked, this, &FlaechenSeite::entfernenDialog);
}

void FlaechenSeite::zeige(int)
{
    m_turnier = -1;
    m_fuellt = true;
    const Veranstaltung &v = *m_k.v;
    m_tabelle->setRowCount(static_cast<int>(v.flaechen.size()));
    for (int z = 0; z < m_tabelle->rowCount(); ++z) {
        const Flaeche &f = v.flaechen[static_cast<size_t>(z)];
        m_tabelle->setItem(z, 0, new QTableWidgetItem(qs(f.kuerzel)));
        m_tabelle->setItem(z, 1, new QTableWidgetItem(qs(f.belag)));
        m_tabelle->setItem(z, 2, new QTableWidgetItem(zahl(f.laenge)));
        m_tabelle->setItem(z, 3, new QTableWidgetItem(zahl(f.breite)));
        m_tabelle->setItem(z, 4, new QTableWidgetItem(qs(f.halle)));
        m_tabelle->setItem(z, 5, festesItem(QString::number(turniereAufFlaeche(v, f.id)), Qt::AlignCenter));
        auto *paare = new QTableWidgetItem(f.maxPaare > 0 ? QString::number(f.maxPaare) : QString());
        paare->setTextAlignment(Qt::AlignCenter);
        m_tabelle->setItem(z, 6, paare);
    }
    m_fuellt = false;
}

int FlaechenSeite::fuegeHinzu()
{
    auto &liste = m_k.v->flaechen;
    Flaeche f;
    f.id = naechsteId(liste);
    for (int i = 0;; ++i) {
        const std::string k = wrKennung(i);
        if (std::none_of(liste.begin(), liste.end(), [&](const Flaeche &x) { return x.kuerzel == k; })) {
            f.kuerzel = k;
            break;
        }
    }
    liste.push_back(f);
    zeige(-1);
    m_k.geaendert();
    return f.id;
}

void FlaechenSeite::entferne(int id)
{
    entferneFlaeche(*m_k.v, id);
    zeige(-1);
    m_k.geaendert();
}

void FlaechenSeite::entfernenDialog()
{
    const int z = m_tabelle->currentRow();
    const auto &liste = m_k.v->flaechen;
    if (z < 0 || z >= static_cast<int>(liste.size()))
        return;
    const Flaeche &f = liste[static_cast<size_t>(z)];
    const int n = turniereAufFlaeche(*m_k.v, f.id);
    QString frage = tr("Fläche „%1“ entfernen?").arg(qs(f.kuerzel));
    if (n > 0)
        frage += QLatin1Char('\n') + tr("%1 Turnier(e) sind ihr zugeordnet; dort ist danach keine Fläche gewählt.").arg(n);
    if (Systemmeldung::question(this, tr("Fläche entfernen"), frage, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes)
        return;
    entferne(f.id);
}

void FlaechenSeite::zelleGeaendert(QTableWidgetItem *item)
{
    auto &liste = m_k.v->flaechen;
    if (m_fuellt || item->row() >= static_cast<int>(liste.size()))
        return;
    Flaeche &f = liste[static_cast<size_t>(item->row())];
    const QString text = item->text().trimmed();
    switch (item->column()) {
    case 0: f.kuerzel = ss(text); break;
    case 1: f.belag = ss(text); break;
    case 2: f.laenge = QLocale().toDouble(text); break;
    case 3: f.breite = QLocale().toDouble(text); break;
    case 4: f.halle = ss(text); break;
    case 6: {
        bool ok = false;
        const int n = text.toInt(&ok);
        f.maxPaare = ok && n > 0 ? std::min(n, 99) : 0;
        m_fuellt = true; // ungültige Eingabe nicht stehen lassen
        item->setText(f.maxPaare > 0 ? QString::number(f.maxPaare) : QString());
        m_fuellt = false;
        break;
    }
    default: return;
    }
    m_k.geaendert();
}

// ---------------------------------------------------------------------------
// WR-Panels
// ---------------------------------------------------------------------------

PanelSeite::PanelSeite(Kontext &k, QWidget *eltern)
    : Seite(k, eltern)
{
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(ueberschrift(tr("Wertungspanels")));
    auto *split = new QSplitter(this);
    split->setChildrenCollapsible(false);
    layout->addWidget(split, 1);

    auto *links = new QWidget(split);
    auto *ll = new QVBoxLayout(links);
    ll->setContentsMargins(0, 0, 8, 0);
    ll->addWidget(new QLabel(tr("<b>Wertungspanels</b>"), links));
    m_liste = new QListWidget(links);
    ll->addWidget(m_liste, 1);
    auto *knoepfe = new QHBoxLayout;
    auto *plus = knopf(tr("Neues Wertungspanel"), links);
    auto *minus = knopf(tr("Löschen …"), links);
    knoepfe->addWidget(plus);
    knoepfe->addWidget(minus);
    knoepfe->addStretch();
    ll->addLayout(knoepfe);

    m_rechts = new QWidget(split);
    auto *rl = new QVBoxLayout(m_rechts);
    rl->setContentsMargins(8, 0, 0, 0);
    auto *kopf = new QHBoxLayout;
    m_kopf = new QLabel(m_rechts);
    m_zaehler = new QLabel(m_rechts);
    kopf->addWidget(m_kopf, 1);
    kopf->addWidget(m_zaehler);
    rl->addLayout(kopf);
    m_mitglieder = neueTabelle(m_rechts, {tr("Dabei"), tr("Kennung"), tr("Name"), tr("Verein")});
    m_mitglieder->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_mitglieder->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_mitglieder->setEditTriggers(QAbstractItemView::NoEditTriggers);
    rl->addWidget(m_mitglieder, 1);
    rl->addWidget(hinweis(tr("Ein Wertungspanel ist hier eine benannte Gruppe von Wertungsrichtern. Im Turnier übernimmt "
                             "„Wertungspanel übernehmen …“ (Reiter „Wertungsrichter“) die Auswahl. Doppelklick auf den "
                             "Namen benennt das Wertungspanel um."),
                          m_rechts));
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 3);

    connect(m_liste, &QListWidget::currentRowChanged, this, [this](int z) {
        if (m_fuellt)
            return;
        m_panel = z >= 0 ? m_liste->item(z)->data(Qt::UserRole).toInt() : 0;
        fuelleMitglieder();
    });
    connect(m_liste, &QListWidget::itemChanged, this, &PanelSeite::nameGeaendert);
    connect(m_mitglieder, &QTableWidget::itemChanged, this, &PanelSeite::mitgliedAngekreuzt);
    connect(plus, &QPushButton::clicked, this, [this] {
        neuesPanel(tr("Wertungspanel %1").arg(m_k.v->panels.size() + 1));
        if (QListWidgetItem *i = m_liste->currentItem())
            m_liste->editItem(i);
    });
    connect(minus, &QPushButton::clicked, this, [this] {
        const Panel *p = findePanel(*m_k.v, m_panel);
        if (!p
            || Systemmeldung::question(this, tr("Wertungspanel löschen"),
                                     tr("Wertungspanel „%1“ löschen? Die Zuteilungen in den Turnieren bleiben unverändert.")
                                         .arg(qs(p->name)),
                                     QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                   != QMessageBox::Yes)
            return;
        loesche(m_panel);
    });
}

void PanelSeite::zeige(int)
{
    m_turnier = -1;
    if (!findePanel(*m_k.v, m_panel))
        m_panel = m_k.v->panels.empty() ? 0 : m_k.v->panels.front().id;
    fuelleListe();
    fuelleMitglieder();
}

void PanelSeite::fuelleListe()
{
    m_fuellt = true;
    m_liste->clear();
    for (const Panel &p : m_k.v->panels) {
        auto *i = new QListWidgetItem(qs(p.name), m_liste);
        i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable);
        i->setData(Qt::UserRole, p.id);
        if (p.id == m_panel)
            m_liste->setCurrentItem(i);
    }
    m_fuellt = false;
}

void PanelSeite::fuelleMitglieder()
{
    const Panel *p = findePanel(*m_k.v, m_panel);
    m_rechts->setEnabled(p != nullptr);
    m_fuellt = true;
    const auto &pool = m_k.v->wertungsrichter;
    const Tabellenaufbau aufbau(m_mitglieder);
    m_mitglieder->setRowCount(static_cast<int>(pool.size()));
    int drin = 0;
    for (int z = 0; z < m_mitglieder->rowCount(); ++z) {
        const Wertungsrichter &w = pool[static_cast<size_t>(z)];
        const bool an = p && std::count(p->wertungsrichterIds.begin(), p->wertungsrichterIds.end(), w.id) > 0;
        drin += an ? 1 : 0;
        auto *item = new QTableWidgetItem;
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable | Qt::ItemIsSelectable);
        item->setCheckState(an ? Qt::Checked : Qt::Unchecked);
        item->setData(Qt::UserRole, w.id);
        m_mitglieder->setItem(z, 0, item);
        m_mitglieder->setItem(z, 1, festesItem(qs(w.kennung), Qt::AlignCenter));
        m_mitglieder->setItem(z, 2, festesItem(qs(w.name)));
        m_mitglieder->setItem(z, 3, festesItem(qs(w.verein.name)));
    }
    m_fuellt = false;
    m_kopf->setText(p ? tr("<b>Wertungsrichter in „%1“</b>").arg(qs(p->name).toHtmlEscaped())
                      : tr("<b>Kein Wertungspanel gewählt</b> – links „Neues Wertungspanel“ anlegen"));
    m_zaehler->setText(p ? tr("%1 von %2 gewählt").arg(drin).arg(pool.size()) : QString());
}

int PanelSeite::neuesPanel(const QString &name)
{
    Panel p;
    p.id = naechsteId(m_k.v->panels);
    p.name = ss(name);
    m_k.v->panels.push_back(p);
    m_panel = p.id;
    fuelleListe();
    fuelleMitglieder();
    m_k.geaendert();
    return p.id;
}

void PanelSeite::waehlePanel(int id)
{
    m_panel = id;
    fuelleListe();
    fuelleMitglieder();
}

void PanelSeite::loesche(int id)
{
    entfernePanel(*m_k.v, id);
    m_panel = 0;
    zeige(-1);
    m_k.geaendert();
}

void PanelSeite::nameGeaendert(QListWidgetItem *item)
{
    if (m_fuellt)
        return;
    Panel *p = findePanel(*m_k.v, item->data(Qt::UserRole).toInt());
    if (!p)
        return;
    p->name = ss(item->text());
    fuelleMitglieder();
    m_k.geaendert();
}

void PanelSeite::mitgliedAngekreuzt(QTableWidgetItem *item)
{
    Panel *p = findePanel(*m_k.v, m_panel);
    if (m_fuellt || !p || item->column() != 0)
        return;
    const int id = item->data(Qt::UserRole).toInt();
    auto &ids = p->wertungsrichterIds;
    ids.erase(std::remove(ids.begin(), ids.end(), id), ids.end());
    if (item->checkState() == Qt::Checked) {
        // In der Reihenfolge der zentralen Liste halten.
        std::vector<int> neu;
        for (const Wertungsrichter &w : m_k.v->wertungsrichter)
            if (w.id == id || std::count(ids.begin(), ids.end(), w.id))
                neu.push_back(w.id);
        ids = neu;
    }
    int drin = 0;
    for (int z = 0; z < m_mitglieder->rowCount(); ++z)
        drin += m_mitglieder->item(z, 0)->checkState() == Qt::Checked ? 1 : 0;
    m_zaehler->setText(tr("%1 von %2 gewählt").arg(drin).arg(m_k.v->wertungsrichter.size()));
    m_k.geaendert();
}

} // namespace tz
