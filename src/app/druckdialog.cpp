#include "druckdialog.h"

#include "anzeigenamen.h"

#include "sprache.h"
#include "kern/partnerlosung.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/qsatz.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/startbuchpunkte.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "druckoptionen.h"
#include "gestaltung.h"
#include "seiten.h"
#include "starterbezeichnung.h"
#include "systemfarben.h"
#include "vorschau.h"
#include "systemmeldung.h"

#include <QComboBox>
#include <QDate>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <type_traits>

namespace tz {

// ---------------------------------------------------------------------------
// Druckauswahl
// ---------------------------------------------------------------------------

void Druckauswahl::waehle(int turnier, int runde)
{
    if (turnier < 0 || turnier >= static_cast<int>(m_v->turniere.size())) {
        m_turnier = -1;
        m_runde = -1;
        return;
    }
    m_turnier = turnier;
    m_runde = runde < 0 ? -1 : runde;
}

Ebene Druckauswahl::ebene() const
{
    if (m_turnier < 0)
        return Ebene::Veranstaltung;
    return m_runde < 0 ? Ebene::Turnier : Ebene::Runde;
}

QList<Liste> Druckauswahl::angebot() const
{
    QList<Liste> l;
    for (Liste liste : listenDerEbene(ebene()))
        if (vorgesehen(liste))
            l << liste;
    return l;
}

bool Druckauswahl::vorgesehen(Liste liste) const
{
    const bool ajs = liste == Liste::AjsZettel || liste == Liste::AjsErgebnis || liste == Liste::AjsEinzelwertungen
                     || liste == Liste::AjsAbweichungen;
    const bool stich = liste == Liste::StichrundenZettel || liste == Liste::Stichrundenwertung;
    const bool platz = liste == Liste::Platzabweichungen || liste == Liste::Wertungstabelle || liste == Liste::WertungstabelleSkating;
    const bool startbuch = liste == Liste::Startbuchpunkte;
    const bool partner = liste == Liste::Partnerliste;
    if ((!ajs && !stich && !platz && !startbuch && !partner) || m_turnier < 0 || m_turnier >= static_cast<int>(m_v->turniere.size()))
        return true;
    const Turnier &t = m_v->turniere[static_cast<std::size_t>(m_turnier)];
    const Regelwerk &rw = regelnDesTurniers(*m_v, t);
    if (rw.fehlt)
        return !partner; // ohne Regelwerk nichts ausschließen; Partner lost nur, wer die Regel dazu hat
    if (partner)
        return mitPartnerlosung(t, rw);
    if (startbuch)
        return startbuchregel(*m_v, t) != nullptr;
    if (ajs) {
        // Absolute Wertung nur, wenn die Regeldatei einen AJS-Block hat (WDSF)
        // oder das Turnier schon eine AJS-Runde hat.
        if (ajsRegelnFuer(rw, t).vorhanden)
            return true;
        return std::any_of(t.runden.begin(), t.runden.end(), [](const Runde &r) { return istAjsRunde(r); });
    }
    // Plätze: nicht, wenn jede angelegte Endrunde absolut gewertet wird.
    if (platz) {
        const auto endrunde = [](const Runde &r) { return istPlatzierungsrunde(r); };
        const auto passt = [&](const Runde &r) { // AJS 24 vergibt Plätze: dafür gibt es die Skating-Tabelle
            return endrunde(r) && !(liste == Liste::WertungstabelleSkating ? istAjsPunkterunde(r) : istAjsRunde(r));
        };
        return std::none_of(t.runden.begin(), t.runden.end(), endrunde) || std::any_of(t.runden.begin(), t.runden.end(), passt);
    }
    // Stichrunden
    if (!t.stichrunden.empty())
        return true;
    if (rw.regeln.verfahrenFuer("stichrunde") == "keine")
        return false; // z. B. WDSF: im Regelwerk nicht vorgesehen
    if (const Stichrundenregel *q = qualifikationsregel(t, rw); q && q->zweck == "meisterschaft" && t.meisterschaftsplaetze > 0)
        return true; // Stichrunde zur Meisterschaftsqualifikation möglich
    // Sonst nur um Platz 1 nach der Endrunde: vor der ausgewerteten Endrunde
    // „noch nicht“ (ausgegraut), danach nur bei geteiltem Platz 1.
    if (!platzierungAusgewertet(t))
        return true;
    return stichrundeUmPlatzEins(t, rw).moeglich || stichrundeZurMeisterschaft(t, rw).moeglich;
}

Druckauftrag Druckauswahl::auftrag(Liste liste) const
{
    Druckauftrag a;
    a.liste = liste;
    a.turnierIndex = m_turnier;
    a.rundenIndex = m_runde;
    a.ausrichtung = m_ausrichtung;
    a.zettelJeBlatt = m_zettelJeBlatt;
    a.sprache = m_sprache;
    a.siegerehrungAbPlatzEins = m_siegerehrungAbPlatzEins;
    a.nachGruppen = m_nachGruppen;
    if (liste == Liste::DigiAbgleich && m_digidaten)
        a.digi = m_digidaten(m_turnier);
    return a;
}

QString Druckauswahl::grund(Liste liste) const
{
    if (!listenDerEbene(ebene()).contains(liste))
        return QSATZ("Gehört nicht zur gewählten Ebene.");
    if (!vorgesehen(liste))
        return QSATZ("Kommt bei diesem Turnier nicht vor.");
    return nichtVerfuegbar(*m_v, auftrag(liste));
}

void Druckauswahl::setzeHaken(Liste liste, bool an)
{
    if (an)
        m_haken.insert(static_cast<int>(liste));
    else
        m_haken.remove(static_cast<int>(liste));
}

QList<Liste> Druckauswahl::gewaehlt() const
{
    QList<Liste> l;
    for (Liste liste : angebot())
        if (haken(liste) && verfuegbar(liste))
            l << liste;
    return l;
}

QList<Dokument> Druckauswahl::dokumente(QString *fehler) const
{
    QList<Dokument> d;
    for (Liste liste : gewaehlt())
        d << erzeuge(*m_v, auftrag(liste));
    if (d.isEmpty() && fehler)
        *fehler = QStringLiteral("Keine verfügbare Liste angehakt.");
    return d;
}

// ---------------------------------------------------------------------------
// Dialog
// ---------------------------------------------------------------------------

DruckDialog::DruckDialog(const Veranstaltung &v, int turnier, int runde, const QString &ordner, QWidget *eltern)
    : QDialog(eltern)
    , m_v(v)
    , m_auswahl(v)
    , m_ordner(ordner)
{
    setWindowTitle(tr("Listen drucken"));
    auto *layout = new QVBoxLayout(this);
    auto *spalten = new QHBoxLayout;
    auto spalte = [&](const QString &titel, auto *&liste, int breite) {
        auto *l = new QVBoxLayout;
        auto *k = new QLabel(QStringLiteral("<b>%1</b>").arg(titel), this);
        l->addWidget(k);
        liste = new std::remove_reference_t<decltype(*liste)>(this);
        liste->setMinimumWidth(breite);
        l->addWidget(liste, 1);
        spalten->addLayout(l, breite);
    };
    spalte(tr("Turnier"), m_turniere, 300);
    spalte(tr("Runde"), m_runden, 170);
    spalte(tr("Listen"), m_listen, 400);
    // Name und Knopf in eigenen Zellen: Der Stil „windows11“ lässt den Text einer Zelle weg,
    // sobald in ihr ein Widget sitzt (setItemWidget, setCellWidget).
    m_listen->setColumnCount(2);
    m_listen->setAccessibleName(tr("Listen"));
    m_listen->horizontalHeader()->hide();
    m_listen->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_listen->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_listen->verticalHeader()->hide();
    m_listen->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_listen->setSelectionMode(QAbstractItemView::SingleSelection);
    m_listen->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_listen->setTabKeyNavigation(false);
    // Der Grund unter dem Namen bricht um; die Zeilenhöhe folgt der Breite.
    connect(m_listen->horizontalHeader(), &QHeaderView::sectionResized, this, &DruckDialog::richteZeilenEin);
    layout->addLayout(spalten, 1);

    // Format (hoch/quer) wählt nur noch die Vorschau; hier gilt die Vorgabe je Liste.
    auto *unten = new QHBoxLayout;
    unten->addWidget(new QLabel(tr("WR-Zettel je Blatt:"), this));
    m_zettelJeBlatt = zettelJeBlattAuswahl(this); // die Felder merken sich jede Änderung (druckoptionen.h)
    unten->addWidget(m_zettelJeBlatt);
    unten->addSpacing(12);
    unten->addWidget(new QLabel(tr("Siegerehrung:"), this));
    m_siegerehrung = tz::siegerehrungAuswahl(this);
    unten->addWidget(m_siegerehrung);
    m_reihenfolge = zettelReihenfolgeAuswahl(this);
    unten->addWidget(m_reihenfolge);
    unten->addSpacing(12);
    unten->addWidget(new QLabel(tr("Sprache:"), this));
    m_sprache = druckSpracheAuswahl(this);
    unten->addWidget(m_sprache);
    m_auswahl.setzeSprache(druckSprache());
    m_auswahl.setzeZettelJeBlatt(m_zettelJeBlatt->currentData().toInt());
    m_auswahl.setzeSiegerehrungAbPlatzEins(m_siegerehrung->currentData().toBool());
    m_auswahl.setzeNachGruppen(m_reihenfolge->currentData().toBool());
    m_hinweis = new QLabel(this);
    m_hinweis->setObjectName(QStringLiteral("hinweis"));
    m_hinweis->setWordWrap(true); // sonst macht der lange Text den Dialog breiter als kleine Bildschirme
    unten->addStretch(1);
    layout->addLayout(unten);

    auto *knoepfe = new QDialogButtonBox(this);
    m_vorschau = knoepfe->addButton(tr("Angehakte zusammen …"), QDialogButtonBox::AcceptRole);
    m_vorschau->setToolTip(tr("Zeigt alle angehakten Listen in einer Vorschau; dort drucken oder als PDF speichern."));
    knoepfe->addButton(tr("Schließen"), QDialogButtonBox::RejectRole);
    auto *fuss = new QHBoxLayout;
    fuss->addWidget(m_hinweis, 1);
    fuss->addWidget(knoepfe);
    layout->addLayout(fuss);
    connect(m_vorschau, &QPushButton::clicked, this, &DruckDialog::vorschau);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);

    connect(m_turniere, &QListWidget::currentRowChanged, this, [this](int zeile) {
        if (m_fuellt)
            return;
        m_auswahl.waehle(zeile - 1, -1);
        fuelleRunden();
        fuelleListen();
    });
    connect(m_runden, &QListWidget::currentRowChanged, this, [this](int zeile) {
        if (m_fuellt || zeile < 0)
            return;
        m_auswahl.waehle(m_auswahl.turnier(), m_runden->item(zeile)->data(Qt::UserRole).toInt());
        fuelleListen();
    });
    connect(m_listen, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *i) {
        if (m_fuellt || i->column() != 0)
            return;
        m_auswahl.setzeHaken(static_cast<Liste>(i->data(Qt::UserRole).toInt()), i->checkState() == Qt::Checked);
        m_vorschau->setEnabled(!m_auswahl.gewaehlt().isEmpty());
    });
    connect(m_listen, &QTableWidget::itemDoubleClicked, this, [this](QTableWidgetItem *i) {
        if (i->flags() & Qt::ItemIsEnabled)
            zeigeEine(static_cast<Liste>(i->data(Qt::UserRole).toInt()));
    });
    connect(m_zettelJeBlatt, &QComboBox::activated, this,
            [this] { m_auswahl.setzeZettelJeBlatt(m_zettelJeBlatt->currentData().toInt()); });
    connect(m_siegerehrung, &QComboBox::activated, this,
            [this] { m_auswahl.setzeSiegerehrungAbPlatzEins(m_siegerehrung->currentData().toBool()); });
    connect(m_reihenfolge, &QComboBox::activated, this, [this] { m_auswahl.setzeNachGruppen(m_reihenfolge->currentData().toBool()); });
    connect(m_sprache, &QComboBox::activated, this,
            [this] { m_auswahl.setzeSprache(static_cast<DruckSprache>(m_sprache->currentData().toInt())); });

    m_auswahl.waehle(turnier, runde);
    aktualisiere();
    resize(980, 600);
}

void DruckDialog::aktualisiere()
{
    m_auswahl.waehle(m_auswahl.turnier(), m_auswahl.runde());
    fuelleTurniere();
    fuelleRunden();
    fuelleListen();
}

void DruckDialog::fuelleTurniere()
{
    m_fuellt = true;
    m_turniere->clear();
    m_turniere->addItem(tr("Veranstaltung (übergreifende Listen)"));
    for (std::size_t i = 0; i < m_v.turniere.size(); ++i) {
        const Turnier &t = m_v.turniere[i];
        QString datum;
        const QDate d = QDate::fromString(QString::fromStdString(t.datum), Qt::ISODate);
        if (d.isValid())
            datum = d.toString(datumsmuster(QStringLiteral("dd.MM.")));
        if (!t.uhrzeit.empty())
            datum += (datum.isEmpty() ? QString() : QStringLiteral(" ")) + QString::fromStdString(t.uhrzeit);
        QString titel = anzeigeBezeichnung(turnierBezeichnung(t));
        if (titel.isEmpty())
            titel = tr("Turnier %1").arg(i + 1);
        auto *item = new QListWidgetItem(QStringLiteral("%1  %2%3").arg(zustandsZeichen(anzeigestand(m_v, t).zustand), titel,
                                                                        datum.isEmpty() ? QString()
                                                                                        : QStringLiteral("  ·  ") + datum),
                                         m_turniere);
        const Turnierstand st = anzeigestand(m_v, t);
        item->setToolTip(kernText(standText(st))
                         + (st.kurz.empty() ? QString() : QStringLiteral(" · ") + anzeigeKurzstand(st.kurz)));
    }
    m_turniere->setCurrentRow(m_auswahl.turnier() + 1);
    m_fuellt = false;
}

void DruckDialog::fuelleRunden()
{
    m_fuellt = true;
    m_runden->clear();
    if (m_auswahl.turnier() >= 0) {
        const Turnier &t = m_v.turniere[static_cast<std::size_t>(m_auswahl.turnier())];
        auto *gesamt = new QListWidgetItem(tr("Turnier gesamt"), m_runden);
        gesamt->setData(Qt::UserRole, -1);
        int zeile = 0;
        const auto eintraege = rundenEintraege(t, regelnDesTurniers(m_v, t));
        for (std::size_t i = 0; i < eintraege.size(); ++i) {
            const Rundeneintrag &e = eintraege[i];
            const QString name = e.geplant ? anzeigeRundenname(e.name, i + 1 < eintraege.size() && eintraege[i + 1].name == QStringLiteral("Endrunde"))
                                           : anzeigeRunde(m_v, t, e.index);
            // Starterbezeichnung der Wettbewerbsart (Schritt 8) im festen Text vor .arg().
            auto *item = new QListWidgetItem(
                e.geplant ? starterText(m_v, t, tr("%1 (geplant, %2 Paare)")).arg(name).arg(e.paare)
                          : starterText(m_v, t, tr("%1 (%2 Paare)")).arg(name).arg(e.paare),
                m_runden);
            item->setData(Qt::UserRole, e.index);
            if (e.geplant) {
                item->setForeground(palette().color(QPalette::Disabled, QPalette::Text));
                item->setToolTip(tr("Runde noch nicht angelegt"));
            }
            if (e.index == m_auswahl.runde())
                zeile = m_runden->count() - 1;
        }
        m_runden->setCurrentRow(zeile);
    }
    m_fuellt = false;
}

void DruckDialog::fuelleListen()
{
    m_fuellt = true;
    m_listen->setRowCount(0);
    int verfuegbar = 0;
    for (Liste liste : m_auswahl.angebot()) {
        const int z = m_listen->rowCount();
        m_listen->insertRow(z);
        const QString name = kernText(listenName(liste));
        auto *item = new QTableWidgetItem(name);
        item->setData(Qt::UserRole, static_cast<int>(liste));
        const QString grund = kernText(m_auswahl.grund(liste));
        if (grund.isEmpty()) {
            item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            item->setCheckState(m_auswahl.haken(liste) ? Qt::Checked : Qt::Unchecked);
            item->setToolTip(eintrag(liste).quer ? tr("Vorgabe: A4 quer") : tr("Vorgabe: A4 hoch"));
            ++verfuegbar;
        } else {
            item->setText(name + u'\n' + grund);
            item->setFlags(Qt::ItemIsUserCheckable); // ausgegraut, der Grund bleibt lesbar
            item->setForeground(farbe(Farbrolle::Gedaempft));
            item->setCheckState(Qt::Unchecked);
            item->setToolTip(grund);
        }
        m_listen->setItem(z, 0, item);
        auto *knopfzelle = new QTableWidgetItem;
        knopfzelle->setFlags(Qt::NoItemFlags); // Pfeiltasten und Leertaste bleiben beim Namen
        m_listen->setItem(z, 1, knopfzelle);
        auto *zeile = new QWidget(m_listen);
        auto *zl = new QHBoxLayout(zeile);
        zl->setContentsMargins(0, 1, 4, 1);
        auto *b = new QPushButton(tr("Vorschau …"), zeile);
        b->setAutoDefault(false);
        b->setAccessibleName(tr("Vorschau: %1").arg(name));
        b->setEnabled(grund.isEmpty());
        b->setToolTip(grund.isEmpty() ? tr("Zeigt nur diese Liste; dort drucken oder als PDF speichern.") : grund);
        connect(b, &QPushButton::clicked, this, [this, liste] { zeigeEine(liste); });
        zl->addWidget(b);
        m_listen->setCellWidget(z, 1, zeile);
    }
    richteZeilenEin();
    m_hinweis->setText(tr("%1 von %2 Listen verfügbar · Mehrere Listen: anhaken und zusammen öffnen · Format hoch/quer in der Vorschau")
                           .arg(verfuegbar)
                           .arg(m_listen->rowCount()));
    m_vorschau->setEnabled(!m_auswahl.gewaehlt().isEmpty());
    m_fuellt = false;
}

void DruckDialog::richteZeilenEin()
{
    m_listen->resizeRowsToContents();
    for (int z = 0; z < m_listen->rowCount(); ++z)
        m_listen->setRowHeight(z, std::max(32, m_listen->rowHeight(z) + abstand::kKlein));
}

QPushButton *DruckDialog::listenKnopf(Liste liste) const
{
    for (int i = 0; i < m_listen->rowCount(); ++i)
        if (m_listen->item(i, 0)->data(Qt::UserRole).toInt() == static_cast<int>(liste))
            return m_listen->cellWidget(i, 1)->findChild<QPushButton *>();
    return nullptr;
}

void DruckDialog::zeigeEine(Liste liste)
{
    const Dokument d = erzeuge(m_v, m_auswahl.auftrag(liste));
    const int turnier = m_auswahl.turnier(); // vor der Vorschau: der Melder ändert die Veranstaltung nicht in ihrer Struktur
    if (d.fehler.isEmpty() && m_gedruckt)
        m_gedruckt(liste, turnier);
    zeigeVorschau({d}, this, QString(), m_ordner);
}

void DruckDialog::vorschau()
{
    const QList<Dokument> d = m_auswahl.dokumente();
    if (d.isEmpty()) {
        Systemmeldung::information(this, windowTitle(), tr("Bitte mindestens eine verfügbare Liste anhaken."));
        return;
    }
    if (m_gedruckt) {
        const QList<Liste> listen = m_auswahl.gewaehlt(); // gleiche Reihenfolge wie die Dokumente
        for (qsizetype i = 0; i < listen.size() && i < d.size(); ++i)
            if (d.at(i).fehler.isEmpty())
                m_gedruckt(listen.at(i), m_auswahl.turnier());
    }
    zeigeVorschau(d, this, QString(), m_ordner);
}

} // namespace tz
