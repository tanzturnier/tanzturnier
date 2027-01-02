#include "nachmeldedialog.h"

#include "esvlizenzen.h"
#include "namenstext.h"
#include "seiten.h"
#include "starterbezeichnung.h"

#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/startbuch.h"
#include "kern/testmodus.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardItemModel>

#include <algorithm>
#include <utility>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
QString vollerName(const Person &p) { return qs(p.vorname + " " + p.nachname).simplified(); }
// Die Felder „Partner“ (bzw. Team) eines Starters.
QString ersterName(const Starter &s) { return s.art == StarterArt::Team ? qs(s.teamname) : vollerName(s.partner); }
bool gleich(const QString &a, const QString &b) { return a.simplified().compare(b.simplified(), Qt::CaseInsensitive) == 0; }
} // namespace

Starter *vorhandenerStarter(Veranstaltung &v, const Nachmeldung &n)
{
    Starter *vorhanden = nullptr;
    if (n.esv)
        for (Starter &x : v.starter)
            if (istDerselbeStarter(x, *n.esv))
                vorhanden = &x;
    if (vorhanden)
        return vorhanden;
    for (Starter &x : v.starter)
        if (x.art == n.art && gleich(n.name, ersterName(x)) && (n.art != StarterArt::Paar || gleich(n.partnerin, vollerName(x.partnerin)))
            && (n.verein.isEmpty() || x.verein.name.empty() || gleich(n.verein, qs(x.verein.name))))
            vorhanden = &x;
    return vorhanden;
}

NachmeldeDialog::NachmeldeDialog(Ablaufzugriff zugriff, const Turnier &t, QWidget *eltern)
    : Ablaufdialog(std::move(zugriff), eltern), m_t(t), m_starterart(starterartDesTurniers(t, regelnDesTurniers(v(), t))), m_gemeinsam{&t}
{
    setWindowTitle(starterText(v(), t, tr("Paar nachmelden")));
    m_form = new QFormLayout(this);
    // Gemeinsam getanzt: Zu welchem der Turniere das Paar gehört, entscheidet über Platz, Startgeld und ESV-Datei (F I 7.1.10).
    for (const Turnier *p : partnerturniere(v(), t))
        m_gemeinsam.push_back(p);
    baueTurnierwahl();
    baueNamen();
    baueArt();
    // Nachmelder mit der Starterliste der ESV abgleichen (docs/anforderungen-dtv.md 5.1): nur per Nummer, nur hier.
    if (std::any_of(m_gemeinsam.begin(), m_gemeinsam.end(), [](const Turnier *p) { return p->ausEsv && p->esvNachmeldung; }))
        baueEsvSuche();
    baueVorschlaege();
    baueKnoepfe();
}

const Turnier &NachmeldeDialog::ursprung() const { return *m_gemeinsam[static_cast<std::size_t>(std::max(0, m_zuTurnier->currentIndex()))]; }

void NachmeldeDialog::baueTurnierwahl()
{
    m_zuTurnier = new QComboBox(this);
    m_zuTurnier->setObjectName(QStringLiteral("nachmeldenZu"));
    m_zuTurnier->setPlaceholderText(tr("Bitte wählen"));
    for (const Turnier *p : m_gemeinsam)
        m_zuTurnier->addItem(titelVon(v(), *p), p->id);
    m_zuTurnier->setCurrentIndex(m_gemeinsam.size() > 1 ? -1 : 0);
    if (m_gemeinsam.size() > 1)
        m_form->addRow(tr("Nachmelden zu"), m_zuTurnier);
    else
        m_zuTurnier->hide();
}

void NachmeldeDialog::baueNamen()
{
    m_partner = new QLineEdit(this);
    m_partnerin = new QLineEdit(this);
    m_verein = new QLineEdit(this);
    // Formation/Mannschaft: ein Name; Solo: eine Person.
    m_form->addRow(m_starterart == StarterArt::Team ? tr("Name") : m_starterart == StarterArt::Einzel ? tr("Starter") : tr("Partner"),
                   m_partner);
    if (m_starterart == StarterArt::Paar)
        m_form->addRow(tr("Partnerin"), m_partnerin);
    else
        m_partnerin->hide();
    m_form->addRow(tr("Verein"), m_verein);
}

// F I 6.6, C 12.4.1: mittanzender Sieger / Aufsteiger als solche vermerken.
void NachmeldeDialog::baueArt()
{
    m_art = new QComboBox(this);
    m_form->addRow(tr("Art der Nachmeldung"), m_art);
    m_esvGesperrt = new QLabel(tr("Die ESV erlaubt zu diesem Turnier keine Nachmeldungen, nur mittanzende Sieger und Aufsteiger."), this);
    m_esvGesperrt->setObjectName(QStringLiteral("hinweis"));
    m_esvGesperrt->setWordWrap(true);
    m_form->addRow(m_esvGesperrt);
    zeigeArten();
    connect(m_zuTurnier, &QComboBox::currentIndexChanged, this, [this] { zeigeArten(); });
}

void NachmeldeDialog::zeigeArten()
{
    const QVariant vorher = m_art->currentData();
    m_art->clear();
    for (Sonderstart s : {Sonderstart::Keine, Sonderstart::MittanzenderSieger, Sonderstart::Aufsteiger})
        if (nachmeldungGesperrt(ursprung(), s).empty())
            m_art->addItem(sonderstartName(s), static_cast<int>(s));
    m_art->setCurrentIndex(std::max(0, m_art->findData(vorher)));
    m_form->setRowVisible(m_esvGesperrt, !nachmeldungGesperrt(ursprung()).empty());
}

void NachmeldeDialog::baueEsvSuche()
{
    m_nummer = new QLineEdit(this);
    m_nummer->setPlaceholderText(tr("DE-Nummer einer Person oder Starter-ID"));
    auto *holen = new QPushButton(tr("Aus der ESV ergänzen"), this);
    holen->setAutoDefault(false);
    m_befund = new QLabel(this);
    m_befund->setWordWrap(true);
    auto *zeile = new QHBoxLayout;
    zeile->addWidget(m_nummer, 1);
    zeile->addWidget(holen);
    m_form->addRow(tr("Nummer bei der ESV"), zeile);
    m_form->addRow(m_befund);
    const EsvBestand bestand = esvBestand();
    if (!bestand.hatNachmelder(esvWettbewerbsartSchluessel(m_t))) {
        holen->setEnabled(false);
        m_befund->setText(tr("Auf diesem Rechner liegt keine Starterliste der ESV vor. Sie kommt mit „ESV: Startliste aktualisieren …“."));
    }
    connect(m_nummer, &QLineEdit::textChanged, this, [this] { // andere Nummer: der Fund gilt nicht mehr
        if (m_esvStarter)
            m_befund->clear();
        m_esvStarter.reset();
        for (QLineEdit *e : {m_partner, m_partnerin, m_verein})
            e->setReadOnly(false);
    });
    connect(holen, &QPushButton::clicked, this, [this, bestand] { ergaenzeAusEsv(bestand); });
}

QString NachmeldeDialog::esvText(const EsvStarter &es) const
{
    Starter x;
    uebernimmNachmelder(x, es, m_t);
    QStringList buch;
    for (const Startbuchstand &b : x.startbuch)
        buch << QStringLiteral("%1 %2 %3").arg(qs(b.turnierart), qs(b.startgruppe), qs(b.startklasse)).simplified();
    const QString name = paarName(x).trimmed();
    return QStringLiteral("%1 %2 (%3)").arg(QString::number(es.id), name, buch.join(QStringLiteral(", "))).simplified();
}

void NachmeldeDialog::ergaenzeAusEsv(const EsvBestand &bestand)
{
    const QList<EsvStarter> treffer = bestand.nachmelder(esvWettbewerbsartSchluessel(m_t), m_nummer->text());
    if (treffer.isEmpty()) {
        m_befund->setText(tr("Zu dieser Nummer führt die Starterliste der ESV niemanden."));
        return;
    }
    int wahl = 0;
    if (treffer.size() > 1) {
        QStringList l;
        for (const EsvStarter &es : treffer)
            l << esvText(es);
        bool ok = false;
        wahl = static_cast<int>(l.indexOf(QInputDialog::getItem(this, tr("Mehrere Starter"), tr("Welcher Starter?"), l, 0, false, &ok)));
        if (!ok || wahl < 0)
            return;
    }
    Starter x;
    x.art = m_starterart;
    uebernimmNachmelder(x, treffer.at(wahl), m_t);
    if (x.art != m_starterart) {
        m_befund->setText(tr("Dieser Eintrag passt nicht zur Wettbewerbsart des Turniers."));
        return;
    }
    m_esvStarter = treffer.at(wahl);
    m_befund->setText(tr("Gefunden: %1").arg(esvText(*m_esvStarter)));
    const std::pair<QLineEdit *, QString> felder[] = {
        {m_partner, ersterName(x)}, {m_partnerin, vollerName(x.partnerin)}, {m_verein, qs(x.verein.name)}};
    for (const auto &[feld, wert] : felder)
        if (!wert.isEmpty()) {
            feld->setText(wert);
            feld->setReadOnly(true);
        }
}

// Aus der Starterliste vervollständigen, damit niemand ein zweites Mal angelegt wird (eine Sperre gälte dann nicht).
void NachmeldeDialog::baueVorschlaege()
{
    auto *modell = new QStandardItemModel(this);
    for (const Starter &x : v().starter) {
        if (x.art != m_starterart)
            continue;
        const QString eins = ersterName(x);
        auto *item = new QStandardItem(m_starterart == StarterArt::Paar ? eins + QStringLiteral(" / ") + vollerName(x.partnerin) : eins);
        if (!x.verein.name.empty())
            item->setText(item->text() + QStringLiteral(" – ") + qs(x.verein.name));
        item->setData(eins, Qt::UserRole + 1);
        item->setData(x.id, Qt::UserRole);
        modell->appendRow(item);
    }
    auto *fertig = new QCompleter(modell, m_partner);
    fertig->setObjectName(QStringLiteral("starterVorschlag"));
    fertig->setCaseSensitivity(Qt::CaseInsensitive);
    fertig->setFilterMode(Qt::MatchContains);
    m_partner->setCompleter(fertig);
    // So breit wie der längste Eintrag: Erst Partnerin und Verein unterscheiden gleiche Namen.
    int breite = 0;
    for (int z = 0; z < modell->rowCount(); ++z)
        breite = std::max(breite, m_partner->fontMetrics().horizontalAdvance(modell->item(z)->text()));
    fertig->popup()->setMinimumWidth(std::min(breite + 48, 760));
    connect(fertig, qOverload<const QModelIndex &>(&QCompleter::activated), this, [this](const QModelIndex &wahl) {
        const Starter *x = findeStarter(v(), wahl.data(Qt::UserRole).toInt());
        if (!x)
            return;
        const QString eins = wahl.data(Qt::UserRole + 1).toString(), zwei = vollerName(x->partnerin), verein = qs(x->verein.name);
        // Nach dem Vervollständiger setzen: Er schreibt sonst den ganzen Eintrag ins Feld.
        QMetaObject::invokeMethod(m_partner, [=, this] {
            m_partner->setText(eins);
            m_partnerin->setText(zwei);
            m_verein->setText(verein);
        }, Qt::QueuedConnection);
    });
}

void NachmeldeDialog::baueKnoepfe()
{
    auto *k = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_form->addRow(k);
    connect(k, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
    k->button(QDialogButtonBox::Ok)->setEnabled(m_zuTurnier->currentIndex() >= 0);
    connect(m_zuTurnier, &QComboBox::currentIndexChanged, this, [k](int i) { k->button(QDialogButtonBox::Ok)->setEnabled(i >= 0); });
}

Nachmeldung NachmeldeDialog::nachmeldung() const
{
    return {&ursprung(), m_starterart, m_partner->text().trimmed(), m_partnerin->text(), m_verein->text().trimmed(),
            static_cast<Sonderstart>(m_art->currentData().toInt()), m_esvStarter};
}

} // namespace tz
