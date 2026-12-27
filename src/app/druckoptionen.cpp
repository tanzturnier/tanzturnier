#include "druckoptionen.h"
#include "anzeigenamen.h"

#include "designer.h"
#include "systemmeldung.h"
#include "starterbezeichnung.h"
#include "kern/stammdaten.h"
#include "seiten.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <set>

namespace tz {

std::function<bool(QDialog &)> &druckoptionenAbfangen()
{
    static std::function<bool(QDialog &)> f;
    return f;
}

namespace {
constexpr auto kSpracheSchluessel = "druck/sprache";
} // namespace

DruckSprache druckSprache()
{
    return QSettings().value(QLatin1String(kSpracheSchluessel)).toString() == QLatin1String("en") ? DruckSprache::Englisch
                                                                                                 : DruckSprache::Deutsch;
}

void setzeDruckSprache(DruckSprache s)
{
    QSettings().setValue(QLatin1String(kSpracheSchluessel),
                         s == DruckSprache::Englisch ? QStringLiteral("en") : QStringLiteral("de"));
}

Druckauftrag druckauftrag(Liste liste, int turnier, int runde)
{
    Druckauftrag a;
    a.liste = liste;
    a.turnierIndex = turnier;
    a.rundenIndex = runde;
    a.sprache = druckSprache();
    return a;
}

QComboBox *druckSpracheAuswahl(QWidget *eltern)
{
    auto *c = new QComboBox(eltern);
    // Sprachnamen in der jeweiligen Sprache, wie bei Sprachwahlen üblich.
    c->addItem(QStringLiteral("Deutsch"), static_cast<int>(DruckSprache::Deutsch));
    c->addItem(QStringLiteral("English"), static_cast<int>(DruckSprache::Englisch));
    c->setCurrentIndex(c->findData(static_cast<int>(druckSprache())));
    c->setToolTip(QObject::tr("Sprache der gedruckten Listen, unabhängig von der Sprache der Oberfläche. "
                              "Gilt auch für die übrigen Druckwege."));
    QObject::connect(c, &QComboBox::activated, c,
                     [c] { setzeDruckSprache(static_cast<DruckSprache>(c->currentData().toInt())); });
    return c;
}

bool fuehreAus(QDialog &d)
{
    if (druckoptionenAbfangen())
        return druckoptionenAbfangen()(d);
    return d.exec() == QDialog::Accepted;
}

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
} // namespace

// --- Layoutwahl -----------------------------------------------------------------

LayoutWahl::LayoutWahl(const Veranstaltung &v, LayoutArt art, QWidget *eltern)
    : QWidget(eltern)
    , m_v(v)
    , m_art(art)
    , m_layouts(v.layouts)
    , m_bilder(v.layoutBilder)
{
    m_auswahl = new QComboBox(this);
    m_auswahl->setToolTip(art == LayoutArt::Urkunde
                              ? tr("Feste Ausgabe oder ein im Designer gestaltetes Layout")
                              : tr("Feste Vorlage oder ein im Designer gestaltetes Layout.\n"
                                   "WDSF Kinder ist bei Juvenile I und II und Junior I Pflicht, "
                                   "WDSF Standard gilt ab Junior II."));
    auto *designer = new QPushButton(tr("Designer …"), this);
    designer->setAutoDefault(false);
    designer->setToolTip(art == LayoutArt::Urkunde ? tr("Urkunden-Layouts gestalten") : tr("Startnummern-Layouts gestalten"));
    auto *l = new QHBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->addWidget(m_auswahl, 1);
    l->addWidget(designer);
    fuelle(art == LayoutArt::Urkunde ? v.urkundenLayout : v.startnummernLayout);
    connect(designer, &QPushButton::clicked, this, &LayoutWahl::oeffneDesigner);
    connect(m_auswahl, &QComboBox::currentIndexChanged, this, [this] {
        if (beiAenderung)
            beiAenderung();
    });
}

void LayoutWahl::fuelle(const std::string &wahl)
{
    const QSignalBlocker sperre(m_auswahl);
    m_auswahl->clear();
    if (m_art == LayoutArt::Urkunde) {
        m_auswahl->addItem(tr("Feste Ausgabe (Einstellungen unten)"), kFesteAusgabe);
    } else { // die erste ist die Vorgabe
        m_auswahl->addItem(tr("Standard – A5 quer, bis vier Ziffern"), qs(kNummerStandard));
        m_auswahl->addItem(tr("WDSF Standard – A5 quer, zwei bis drei Ziffern"), qs(kNummerWdsf));
        m_auswahl->addItem(tr("WDSF Kinder – 17 × 13 cm, zwei bis drei Ziffern"), qs(kNummerWdsfKinder));
        m_auswahl->addItem(tr("WDSF Standard mit Werbefläche – 21 × 18 cm"), qs(kNummerWdsfWerbung));
        m_auswahl->addItem(tr("WDSF Kinder mit Werbefläche – 17 × 15 cm"), qs(kNummerWdsfKinderWerbung));
        m_auswahl->addItem(tr("Formatfüllend – A5 oder A4 quer"), kFesteAusgabe);
    }
    for (const Layout &l : m_layouts)
        if (l.art == m_art)
            m_auswahl->addItem(qs(l.name), qs(l.kennung));
    m_auswahl->setCurrentIndex(std::max(0, m_auswahl->findData(qs(wahl))));
}

QString LayoutWahl::kennung() const { return m_auswahl->currentData().toString(); }

void LayoutWahl::oeffneDesigner()
{
    Veranstaltung kopie = m_v; // Designer arbeitet auf den Profilen dieses Dialogs
    kopie.layouts = m_layouts;
    kopie.layoutBilder = m_bilder;
    const QString k = kennung();
    const bool eigenes = findeLayout(m_layouts, k.toStdString()) != nullptr;
    LayoutDesigner d(kopie, m_art, eigenes ? k.toStdString() : std::string(), this);
    if (!fuehreAus(d))
        return;
    m_layouts = d.layouts();
    m_bilder = benutzteLayoutBilder(m_layouts, d.bilder(), m_v.startnummernWerbebild);
    m_geaendert = true;
    fuelle(d.gewaehlt().empty() ? k.toStdString() : d.gewaehlt()); // das zuletzt gezeigte Profil wird gewählt
    if (beiAenderung)
        beiAenderung();
}

bool LayoutWahl::uebernimm(Veranstaltung &v, bool mitWahl) const
{
    bool geaendert = false;
    if (m_geaendert) {
        v.layouts = m_layouts;
        v.layoutBilder = m_bilder;
        geaendert = true;
    }
    std::string &ziel = m_art == LayoutArt::Urkunde ? v.urkundenLayout : v.startnummernLayout;
    if (m_art == LayoutArt::Urkunde ? !findeLayout(v.layouts, ziel) : !gueltigeStartnummernWahl(v.layouts, ziel)) {
        geaendert = geaendert || !ziel.empty();
        ziel.clear();
    }
    if (mitWahl) {
        const QString k = kennung();
        const QString vorgabe = m_art == LayoutArt::Urkunde ? kFesteAusgabe : qs(kNummerStandard);
        const std::string neu = k == vorgabe ? std::string() : k.toStdString(); // Vorgabe = leer
        geaendert = geaendert || neu != ziel;
        ziel = neu;
    }
    return geaendert;
}

// --- Startnummern ---------------------------------------------------------------

StartnummernDialog::StartnummernDialog(const Veranstaltung &v, int turnier, QWidget *eltern)
    : QDialog(eltern)
    , m_v(v)
{
    setWindowTitle(tr("Startnummern drucken"));
    auto *form = new QFormLayout;
    m_turnier = new QComboBox(this);
    m_turnier->addItem(tr("Alle Turniere der Veranstaltung"), -1);
    std::set<std::string> tage;
    for (const Turnier &t : v.turniere)
        tage.insert(nummerntag(v, t));
    if (tage.size() > 1)
        for (const std::string &tag : tage) {
            m_turnier->addItem(tr("Alle Turniere am %1").arg(tagFilterText(tag)), -1);
            m_turnier->setItemData(m_turnier->count() - 1, qs(tag), Qt::UserRole + 1);
        }
    int hoechste = 1;
    for (const Turnier &t : v.turniere)
        for (const Meldung &m : t.meldungen)
            hoechste = std::max(hoechste, m.startnummer);
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &t = v.turniere[static_cast<size_t>(i)];
        m_turnier->addItem(qs(t.titel.empty() ? t.kuerzel : t.titel), i);
    }
    m_turnier->setCurrentIndex(std::max(0, m_turnier->findData(turnier)));
    form->addRow(tr("Für"), m_turnier);
    m_auswahl = new QComboBox(this);
    m_auswahl->addItems({tr("Alle Startnummern"), tr("Nur anwesende Paare"), tr("Nummernbereich"),
                         tr("Einzelne Nummer (Nachdruck)")});
    form->addRow(tr("Auswahl"), m_auswahl);
    auto *bereich = new QHBoxLayout;
    m_von = new QSpinBox(this);
    m_bis = new QSpinBox(this);
    m_nummer = new QSpinBox(this);
    for (QSpinBox *s : {m_von, m_bis, m_nummer})
        s->setRange(1, 99999);
    m_bis->setValue(hoechste);
    bereich->addWidget(new QLabel(tr("von"), this));
    bereich->addWidget(m_von);
    bereich->addWidget(new QLabel(tr("bis"), this));
    bereich->addWidget(m_bis);
    bereich->addSpacing(12);
    bereich->addWidget(new QLabel(tr("Nr."), this));
    bereich->addWidget(m_nummer);
    form->addRow(tr("Nummern"), bereich);
    m_a5 = new QRadioButton(tr("A5 quer (zwei je A4-Blatt)"), this);
    m_a4 = new QRadioButton(tr("A4 quer"), this);
    m_a5->setChecked(true);
    auto *format = new QHBoxLayout;
    format->addWidget(m_a5);
    format->addWidget(m_a4);
    form->addRow(tr("Format"), format);
    m_layout = new LayoutWahl(v, LayoutArt::Startnummer, this);
    form->addRow(tr("Layout"), m_layout);
    m_kopf = new QLineEdit(qs(v.titel), this);
    m_fuss = new QLineEdit(this);
    m_fuss->setPlaceholderText(tr("z. B. Sponsor"));
    m_kopfText = new QLabel(tr("Kopfzeile"), this);
    m_kopfText->setBuddy(m_kopf);
    form->addRow(m_kopfText, m_kopf);
    form->addRow(tr("Fußzeile"), m_fuss);
    if (const LayoutBild *b = findeLayoutBild(v.layoutBilder, v.startnummernWerbebild))
        m_werbebild = *b;
    auto *bildZeile = new QHBoxLayout;
    m_bildWahl = new QPushButton(this);
    m_bildWahl->setAutoDefault(false);
    m_bildWahl->setToolTip(tr("Logo oder Banner für die Werbefläche der WDSF-Karten. Es wird ohne Verzerrung eingepasst "
                              "und mit der Veranstaltung gespeichert."));
    m_bildWeg = new QPushButton(tr("Entfernen"), this);
    m_bildWeg->setAutoDefault(false);
    bildZeile->addWidget(m_bildWahl, 1);
    bildZeile->addWidget(m_bildWeg);
    form->addRow(tr("Werbebild"), bildZeile);
    connect(m_bildWahl, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getOpenFileName(this, tr("Bild wählen"), QString(),
                                                          tr("Bilder (*.png *.jpg *.jpeg)"));
        if (!pfad.isEmpty() && !setzeWerbebild(pfad))
            Systemmeldung::warning(this, tr("Werbebild"), tr("Das Bild lässt sich nicht lesen."));
    });
    connect(m_bildWeg, &QPushButton::clicked, this, [this] { setzeWerbebild({}); });
    m_sprache = druckSpracheAuswahl(this);
    form->addRow(tr("Sprache"), m_sprache);
    m_info = new QLabel(this);
    m_info->setObjectName(QStringLiteral("hinweis"));
    m_info->setWordWrap(true);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    knoepfe->button(QDialogButtonBox::Ok)->setText(tr("Vorschau …"));
    connect(knoepfe, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *l = new QVBoxLayout(this);
    l->addLayout(form);
    l->addWidget(m_info);
    l->addWidget(knoepfe);
    for (QComboBox *c : {m_turnier, m_auswahl})
        connect(c, &QComboBox::currentIndexChanged, this, &StartnummernDialog::aktualisiere);
    for (QSpinBox *s : {m_von, m_bis, m_nummer})
        connect(s, &QSpinBox::valueChanged, this, &StartnummernDialog::aktualisiere);
    connect(m_a5, &QRadioButton::toggled, this, &StartnummernDialog::aktualisiere);
    m_layout->beiAenderung = [this] { aktualisiere(); };
    aktualisiere();
}

bool StartnummernDialog::setzeWerbebild(const QString &pfad)
{
    LayoutBild b;
    if (!pfad.isEmpty() && !layoutBildAusDatei(pfad, b))
        return false;
    m_werbebild = b;
    aktualisiere();
    return true;
}

bool StartnummernDialog::uebernimm(Veranstaltung &v, bool angenommen) const
{
    bool geaendert = m_layout->uebernimm(v, angenommen);
    if (angenommen && v.startnummernWerbebild != m_werbebild.kennung) {
        v.startnummernWerbebild = m_werbebild.kennung;
        if (!m_werbebild.kennung.empty() && !findeLayoutBild(v.layoutBilder, m_werbebild.kennung))
            v.layoutBilder.push_back(m_werbebild);
        v.layoutBilder = benutzteLayoutBilder(v.layouts, v.layoutBilder, v.startnummernWerbebild);
        geaendert = true;
    }
    return geaendert;
}

Startnummernauftrag StartnummernDialog::auftrag() const
{
    Startnummernauftrag a;
    a.turnierIndex = m_turnier->currentData().toInt();
    a.tag = m_turnier->currentData(Qt::UserRole + 1).toString().toStdString();
    a.a5 = m_a5->isChecked();
    a.kopf = m_kopf->text().trimmed();
    a.fuss = m_fuss->text().trimmed();
    a.auswahl = static_cast<Startnummernauftrag::Auswahl>(m_auswahl->currentIndex());
    a.von = m_von->value();
    a.bis = m_bis->value();
    a.nummer = m_nummer->value();
    a.sprache = static_cast<DruckSprache>(m_sprache->currentData().toInt());
    a.layout = m_layout->kennung();
    return a;
}

void StartnummernDialog::aktualisiere()
{
    const int art = m_auswahl->currentIndex();
    // Starterbezeichnung (Schritt 8): gewähltes Turnier, bei „alle“ nur eine
    // gemeinsame abweichende Bezeichnung; sonst „Paare“.
    std::vector<const Turnier *> turniere;
    {
        const int ti = m_turnier->currentData().toInt();
        const std::string tag = m_turnier->currentData(Qt::UserRole + 1).toString().toStdString();
        for (int i = 0; i < static_cast<int>(m_v.turniere.size()); ++i)
            if (ti < 0 ? tag.empty() || nummerntag(m_v, m_v.turniere[static_cast<size_t>(i)]) == tag : i == ti)
                turniere.push_back(&m_v.turniere[static_cast<size_t>(i)]);
        m_auswahl->setItemText(1, starterTextGemeinsam(m_v, turniere, tr("Nur anwesende Paare")));
    }
    m_von->setEnabled(art == 2);
    m_bis->setEnabled(art == 2);
    m_nummer->setEnabled(art == 3);
    const std::string wahl = m_layout->kennung().toStdString();
    const bool vorlage = istStartnummernVorlage(wahl);
    const bool werbung = hatWerbeflaeche(wahl);
    m_a5->setText(werbung   ? tr("eine je A4-Blatt")
                  : vorlage ? tr("zwei je A4-Blatt") : tr("A5 quer (zwei je A4-Blatt)"));
    m_a4->setText(vorlage ? tr("einzeln, Blatt in Kartengröße") : tr("A4 quer"));
    // Auf WDSF-Karten steht nur die Nummer, in der Werbefläche ein Bild oder Text.
    const bool bild = !m_werbebild.kennung.empty();
    m_kopfText->setText(werbung ? tr("Werbetext") : tr("Kopfzeile"));
    m_kopf->setEnabled(werbung ? !bild : !istWdsfVorlage(wahl));
    m_fuss->setEnabled(!istWdsfVorlage(wahl));
    m_bildWahl->setText(bild ? tr("Anderes Bild …") : tr("Bild wählen …"));
    m_bildWahl->setEnabled(werbung);
    m_bildWeg->setEnabled(werbung && bild);
    Veranstaltung v = m_v; // samt der hier im Designer übernommenen Layouts
    uebernimm(v, true);
    const Dokument d = startnummern(v, auftrag());
    const std::vector<int> ausserhalb = nummernAusserhalbWdsf(v, auftrag());
    if (!d.fehler.isEmpty())
        m_info->setText(kernText(d.fehler));
    else {
        const size_t anzahl = startnummernFuer(m_v, auftrag()).size();
        QStringList zeilen{tr("%1 Startnummern auf %2 Blatt").arg(anzahl).arg(d.freieSeiten.size())};
        if (!ausserhalb.empty())
            zeilen << tr("WDSF: Startnummern haben zwei bis drei Ziffern. Nicht zulässig: %1. Für diese Starter eine andere "
                         "Vorlage wählen.")
                          .arg(ausserhalb.size() == 1
                                   ? QString::number(ausserhalb.front())
                                   : tr("%1 und %2 weitere").arg(ausserhalb.front()).arg(ausserhalb.size() - 1));
        std::set<int> starter; // derselbe Starter an zwei Tagen ist kein Fall für den Hinweis
        for (const Turnier *t : turniere)
            for (const Meldung &m : t->meldungen)
                if (m.startnummer == m_nummer->value() && m.status != Meldestatus::Abgemeldet)
                    starter.insert(m.starterId);
        if (art == 3 && anzahl > 1 && starter.size() > 1)
            zeilen << (istWdsfVorlage(wahl)
                           ? tr("Nr. %1 tragen mehrere Starter (Paar und Solist, an verschiedenen Tagen oder in verschiedenen "
                                "Turnieren). Gedruckt wird ein Blatt für jeden; auf WDSF-Karten steht nur die Nummer.")
                           : tr("Nr. %1 tragen mehrere Starter (Paar und Solist, an verschiedenen Tagen oder in verschiedenen "
                                "Turnieren). Gedruckt wird ein Blatt für jeden, unterschieden in der Fußzeile."))
                          .arg(m_nummer->value());
        m_info->setText(zeilen.join(QLatin1Char('\n')));
    }
}

// --- Urkunden -------------------------------------------------------------------

UrkundenDialog::UrkundenDialog(const Veranstaltung &v, int turnier, QWidget *eltern, int kombination)
    : QDialog(eltern)
    , m_v(v)
    , m_turnierIndex(turnier)
    , m_kombination(kombination)
{
    setWindowTitle(tr("Urkunden drucken"));
    auto *form = new QFormLayout;
    m_auswahl = new QComboBox(this);
    m_auswahl->addItems({tr("Alle platzierten Paare"), tr("Nur Endrunde"), tr("Plätze von–bis"), tr("Ein Paar")});
    // Starterbezeichnung des Turniers (Schritt 8); „Ein Paar“ abweichend ohne Genus.
    if (turnier >= 0 && turnier < static_cast<int>(v.turniere.size())) {
        const Turnier &t = v.turniere[static_cast<size_t>(turnier)];
        if (starterAbweichend(v, t)) {
            m_auswahl->setItemText(0, starterText(v, t, tr("Alle platzierten Paare")));
            m_auswahl->setItemText(3, tr("Eine Startnummer"));
        }
    }
    form->addRow(tr("Auswahl"), m_auswahl);
    auto *zeile = new QHBoxLayout;
    m_von = new QSpinBox(this);
    m_bis = new QSpinBox(this);
    m_nr = new QSpinBox(this);
    m_von->setRange(1, 999);
    m_bis->setRange(1, 999);
    m_bis->setValue(3);
    m_nr->setRange(1, 99999);
    zeile->addWidget(new QLabel(tr("Platz"), this));
    zeile->addWidget(m_von);
    zeile->addWidget(new QLabel(tr("bis"), this));
    zeile->addWidget(m_bis);
    zeile->addSpacing(12);
    zeile->addWidget(new QLabel(tr("Nr."), this));
    zeile->addWidget(m_nr);
    form->addRow(QString(), zeile);
    m_jePaar = new QComboBox(this);
    m_jePaar->addItem(tr("Eine je Paar"), 1);
    m_jePaar->addItem(tr("Zwei je Paar (gleiches Blatt zweimal)"), 2);
    m_jePaar->setToolTip(tr("Jedes Paar bekommt zwei gleiche Urkunden mit beiden Namen, eine für jede Person. "
                            "Einzelstarter und Teams bekommen eine."));
    form->addRow(tr("Urkunden"), m_jePaar);
    m_layout = new LayoutWahl(v, LayoutArt::Urkunde, this);
    form->addRow(tr("Layout"), m_layout);
    m_komplett = new QRadioButton(tr("Komplett auf weißem Papier"), this);
    m_vordruck = new QRadioButton(tr("Nur Text auf Vordruck des Vereins"), this);
    (v.urkunden.aufVordruck ? m_vordruck : m_komplett)->setChecked(true);
    auto *art = new QVBoxLayout;
    art->addWidget(m_komplett);
    art->addWidget(m_vordruck);
    form->addRow(tr("Druck"), art);
    auto *masse = new QHBoxLayout;
    m_oben = new QDoubleSpinBox(this);
    m_links = new QDoubleSpinBox(this);
    m_rechts = new QDoubleSpinBox(this);
    for (QDoubleSpinBox *s : {m_oben, m_links, m_rechts}) {
        s->setRange(0, 250);
        s->setDecimals(0);
        s->setSuffix(tr(" mm"));
    }
    m_oben->setValue(v.urkunden.obenMm);
    m_links->setValue(v.urkunden.linksMm);
    m_rechts->setValue(v.urkunden.rechtsMm);
    masse->addWidget(new QLabel(tr("oben"), this));
    masse->addWidget(m_oben);
    masse->addWidget(new QLabel(tr("links"), this));
    masse->addWidget(m_links);
    masse->addWidget(new QLabel(tr("rechts"), this));
    masse->addWidget(m_rechts);
    form->addRow(tr("Vordruck"), masse);
    auto *bildZeile = new QHBoxLayout;
    m_bild = new QLineEdit(qs(v.urkunden.bildPfad), this);
    m_bild->setPlaceholderText(tr("kein Hintergrundbild"));
    auto *waehlen = new QPushButton(tr("Wählen …"), this);
    auto *weg = new QPushButton(tr("Entfernen"), this);
    for (QPushButton *b : {waehlen, weg})
        b->setAutoDefault(false);
    bildZeile->addWidget(m_bild, 1);
    bildZeile->addWidget(waehlen);
    bildZeile->addWidget(weg);
    form->addRow(tr("Hintergrund"), bildZeile);
    m_sprache = druckSpracheAuswahl(this);
    form->addRow(tr("Sprache"), m_sprache);
    m_info = new QLabel(this);
    m_info->setObjectName(QStringLiteral("hinweis"));
    m_info->setWordWrap(true);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    knoepfe->button(QDialogButtonBox::Ok)->setText(tr("Vorschau …"));
    connect(knoepfe, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *l = new QVBoxLayout(this);
    l->addLayout(form);
    l->addWidget(m_info);
    l->addWidget(knoepfe);
    connect(waehlen, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getOpenFileName(this, tr("Hintergrundbild wählen"), QString(),
                                                          tr("Bilder (*.png *.jpg *.jpeg)"));
        if (!pfad.isEmpty())
            m_bild->setText(pfad);
    });
    connect(weg, &QPushButton::clicked, m_bild, &QLineEdit::clear);
    connect(m_auswahl, &QComboBox::currentIndexChanged, this, &UrkundenDialog::aktualisiere);
    for (QSpinBox *s : {m_von, m_bis, m_nr})
        connect(s, &QSpinBox::valueChanged, this, &UrkundenDialog::aktualisiere);
    connect(m_vordruck, &QRadioButton::toggled, this, &UrkundenDialog::aktualisiere);
    connect(m_bild, &QLineEdit::textChanged, this, &UrkundenDialog::aktualisiere);
    connect(m_jePaar, &QComboBox::currentIndexChanged, this, &UrkundenDialog::aktualisiere);
    m_layout->beiAenderung = [this] { aktualisiere(); };
    aktualisiere();
}

bool UrkundenDialog::uebernimm(Veranstaltung &v, bool angenommen) const
{
    bool geaendert = m_layout->uebernimm(v, angenommen);
    if (angenommen) {
        const Urkundeneinstellung e = darstellung();
        const Urkundeneinstellung &alt = v.urkunden;
        geaendert = geaendert || e.aufVordruck != alt.aufVordruck || e.obenMm != alt.obenMm
                    || e.linksMm != alt.linksMm || e.rechtsMm != alt.rechtsMm || e.bildPfad != alt.bildPfad;
        v.urkunden = e;
    }
    return geaendert;
}

Urkundeneinstellung UrkundenDialog::darstellung() const
{
    Urkundeneinstellung e;
    e.aufVordruck = m_vordruck->isChecked();
    e.obenMm = m_oben->value();
    e.linksMm = m_links->value();
    e.rechtsMm = m_rechts->value();
    e.bildPfad = m_bild->text().trimmed().toStdString();
    return e;
}

Urkundenauftrag UrkundenDialog::auftrag() const
{
    Urkundenauftrag a;
    a.turnierIndex = m_turnierIndex;
    a.auswahl = static_cast<Urkundenauftrag::Auswahl>(m_auswahl->currentIndex());
    a.von = m_von->value();
    a.bis = m_bis->value();
    a.startnummer = m_nr->value();
    a.eigeneDarstellung = true;
    a.darstellung = darstellung();
    a.sprache = static_cast<DruckSprache>(m_sprache->currentData().toInt());
    a.layout = m_layout->kennung();
    a.jePaar = m_jePaar->currentData().toInt();
    a.kombination = m_kombination;
    return a;
}

void UrkundenDialog::aktualisiere()
{
    const int art = m_auswahl->currentIndex();
    m_von->setEnabled(art == 2);
    m_bis->setEnabled(art == 2);
    m_nr->setEnabled(art == 3);
    const bool vd = m_vordruck->isChecked();
    const bool fest = m_layout->kennung() == kFesteAusgabe; // Einstellungen gelten nur für die feste Ausgabe
    for (QWidget *w : std::initializer_list<QWidget *>{m_oben, m_links, m_rechts})
        w->setEnabled(fest && vd);
    m_bild->setEnabled(fest && !vd);
    m_komplett->setEnabled(fest);
    m_vordruck->setEnabled(fest);
    const Dokument d = urkunden(m_v, auftrag());
    m_info->setText(d.fehler.isEmpty() ? tr("%1 Urkunden").arg(d.freieSeiten.size()) : kernText(d.fehler));
}

} // namespace tz
