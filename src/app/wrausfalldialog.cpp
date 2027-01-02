#include "wrausfalldialog.h"

#include "gerichtstext.h"
#include "personalplanseite.h"
#include "seiten.h"
#include "anzeigenamen.h"
#include "systemfarben.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/fundstellen.h"
#include "kern/gerichtswechsel.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "wdsf/wdsfimport.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <initializer_list>

namespace tz {

namespace {
constexpr int kEinruecken = Qt::UserRole + 1; // true: schon ohne Ersatz ausgefallen

QString qs(const std::string &s) { return QString::fromStdString(s); }
bool dabei(const std::vector<int> &l, int id) { return std::find(l.begin(), l.end(), id) != l.end(); }

// Umbrechende Texte brauchen im Formular eine feste Mindesthöhe, sonst schneidet es sie ab.
void halteHoehe(QLabel *l, int breite)
{
    l->ensurePolished();
    l->setMinimumWidth(breite);
    l->setMinimumHeight(l->heightForWidth(breite));
}
} // namespace

WrAusfallDialog::WrAusfallDialog(Ablaufzugriff zugriff, const Vorgaben &vorgaben, QWidget *eltern)
    : Ablaufdialog(std::move(zugriff), eltern), m_vorgaben(vorgaben), m_plan(v(), lizenzquellen(v()), vorgaben.jetzt)
{
    const Turnier &t = *turnier();
    const Runde &r = *runde();
    const Regelwerk &fassung = regelnDesTurniers(v(), t);
    const bool chair = t.rollen.chairmanId && findeFunktionaer(v(), t.rollen.chairmanId);
    m_ersatz = pruefeWertungsrichterErsatz(turnierHatBegonnen(t), chair, fassung);
    m_gericht = t.wertungsrichterIds;
    m_ausgefallen = t.ablauf.ajsAusgefallen;
    // Die Datenbank der WDSF nimmt nach Erfahrung aus der Praxis keine wechselnde Zahl von Wertungsrichtern an (Annahme,
    // docs/schnittstelle-wdsf.md): erst den Ersatz anbieten, beim Weiterwerten warnen, späteres Einrücken zulassen.
    m_wdsf = fassung.verband == "WDSF" || wdsfWettbewerbsnummer(t) > 0;
    setWindowTitle(tr("Wertungsrichter: Ausfall / Tausch"));
    // R2-FL-2: Bei großer Schrift rollt der Inhalt, die Knöpfe darunter bleiben auf dem Bildschirm.
    auto *aussen = new QVBoxLayout(this);
    auto *inhalt = new QWidget;
    m_form = new QFormLayout(inhalt);
    m_form->setContentsMargins(0, 0, 0, 0);
    aussen->addWidget(rollbar(inhalt, true));
    baueWer(t, r);
    baueWeiter(t);
    baueKandidaten();
    baueNeuePerson();
    baueEntscheidung(t);
    verbinde();
    ordne(t, aussen);
}

void WrAusfallDialog::baueWer(const Turnier &t, const Runde &r)
{
    m_wer = new QComboBox(this);
    m_wer->setObjectName(QStringLiteral("wrAusfallWer"));
    m_wer->setPlaceholderText(tr("bitte wählen"));
    const bool ajs = istAjsRunde(r);
    for (int id : t.wertungsrichterIds)
        if (!dabei(t.ablauf.ajsAusgefallen, id))
            m_wer->addItem(wrName(id), id);
    // Schon ausgetauscht, wertet aber die laufende Runde noch zu Ende: Dort lässt er sich noch streichen.
    const bool inDerRunde = !gerichtswechselAbLaufenderRunde(t);
    const int inRunde = static_cast<int>(effektiveWertungsrichter(t, r).size()) - static_cast<int>(ajs ? r.ajs.ausgefallen.size() : 0);
    // Ist die Runde schon ausgewertet, liegen alle Zettel vor: Daran ändert ein späterer Ausfall nichts mehr.
    m_streichbar = inDerRunde && inRunde > kMindestWertungsrichter && r.beendet.empty();
    if (m_streichbar)
        for (int id : effektiveWertungsrichter(t, r))
            if (m_wer->findData(id) < 0 && !(ajs && ajsAusgefallen(r.ajs, id)))
                m_wer->addItem(tr("%1 (nur noch in der laufenden Runde)").arg(wrName(id)), id);
    if (m_wdsf)
        for (int id : ausgefalleneOhneErsatz(t)) {
            m_wer->addItem(tr("%1 (ausgefallen, noch ohne Ersatz)").arg(wrName(id)), id);
            m_wer->setItemData(m_wer->count() - 1, true, kEinruecken);
        }
    m_wer->setCurrentIndex(-1); // niemand vorgewählt: eine schnelle Eingabetaste nimmt keinen heraus
}

void WrAusfallDialog::baueWeiter(const Turnier &t)
{
    const int rest = aktiveWertungsrichter(t) - 1;
    const Wertungsgerichtslage gericht = wertungsgerichtslage(v(), t, m_vorgaben.soll);
    QStringList lage;
    for (const Pruefhinweis &h : pruefeWertungsrichterAusfall(rest + 1, 1, m_vorgaben.soll, regelnDesTurniers(v(), t), gericht.zulaessig,
                                                              gericht.genehmigungMoeglich, gericht.breitensport))
        lage << regelsatz(h.text);
    // Die Regeln im Wortlaut auf Abruf; im Dialog stehen nur Wirkung und Sperrgründe.
    auto *regeln = knopf(QStringLiteral("?"), this);
    m_regeln = regeln;
    regeln->setObjectName(QStringLiteral("wrAusfallRegeln"));
    regeln->setAccessibleName(tr("Regeln zum Ausfall und Ersatz"));
    regeln->setToolTip(lage.join(QStringLiteral("\n")) + QStringLiteral("\n\n") + regelsatz(m_ersatz.text));
    regeln->setAutoDefault(false);
    regeln->setMaximumWidth(regeln->sizeHint().height());
    connect(regeln, &QPushButton::clicked, this, [regeln] {
        QToolTip::showText(regeln->mapToGlobal(QPoint(0, regeln->height())), regeln->toolTip(), regeln);
    });
    m_geltung = new QLabel(Gerichtstext(v(), t).wechsel(), this);
    m_geltung->setObjectName(QStringLiteral("ablaufstatus"));
    m_geltung->setProperty("zustand", QStringLiteral("hinweis"));
    m_geltung->setWordWrap(true);
    m_genug = rest >= kMindestWertungsrichter;
    m_weiter = new QRadioButton(m_genug ? tr("Mit den verbliebenen Wertungsrichtern weiterwerten")
                                        : tr("Mit den verbliebenen weiterwerten: gesperrt, nur noch %1 (mindestens %2)")
                                              .arg(rest)
                                              .arg(kMindestWertungsrichter),
                                this);
    m_weiter->setObjectName(QStringLiteral("wrAusfallWeiter"));
    m_weiter->setEnabled(m_genug);
    // Was mit einem weniger anders ist als vorgesehen (Wortlaut hinter „?“).
    m_weniger = new QLabel(this);
    m_weniger->setObjectName(QStringLiteral("hinweis"));
    m_weniger->setText(Gerichtstext(v(), t).weiterOhne(rest, m_vorgaben.soll));
    m_ersetzen = new QRadioButton(this);
    m_offen = new QRadioButton(tr("Nur vermerken, noch nichts ändern"), this);
    // Mitten in der Runde ausgefallen: Ohne seine Zettel ließe sich die laufende Runde sonst nie beenden.
    m_streichen = new QCheckBox(tr("Auch in der laufenden Runde: dort schon erfasste Wertungen streichen"), this);
    m_streichen->setObjectName(QStringLiteral("wrAusfallStreichen"));
    m_streichen->setVisible(m_streichbar);
    m_ersetzen->setObjectName(QStringLiteral("wrAusfallErsatz"));
    m_offen->setObjectName(QStringLiteral("wrAusfallOffen"));
}

void WrAusfallDialog::baueKandidaten()
{
    m_kandidat = new QComboBox(this);
    m_kandidat->setObjectName(QStringLiteral("wrAusfallKandidat"));
    m_kandidat->setPlaceholderText(tr("bitte wählen"));
    reiheErsatz();
    m_eignungsHinweis = new QLabel(this);
    m_eignungsHinweis->setObjectName(QStringLiteral("wrAusfallEignung"));
    m_eignungsHinweis->setWordWrap(true);
    m_eignungsHinweis->setMinimumWidth(430);
    // Jemand aus dem Saal springt ein: gleich hier eintragen, ohne den Ablauf zu verlassen.
    const bool moeglich = m_vorgaben.neuGesperrt.isEmpty();
    const bool nurNeu = m_kandidat->count() == 0 && moeglich;
    if (moeglich)
        m_kandidat->addItem(tr("Neue Person eintragen …"), 0); // 0 = noch ohne ID
    m_kandidat->setCurrentIndex(nurNeu ? 0 : -1);
    m_ersatzMoeglich = m_kandidat->count() > 0;
}

void WrAusfallDialog::baueNeuePerson()
{
    m_neuName = new QLineEdit(this);
    m_neuVerein = new QLineEdit(this);
    m_neuLtv = new QLineEdit(this);
    m_neuNation = new QLineEdit(this);
    m_neuePerson = new QWidget(this);
    auto *z = new QHBoxLayout(m_neuePerson);
    z->setContentsMargins(0, 0, 0, 0);
    const auto feld = [&](QLineEdit *e, const QString &name, const QString &was, int dehnung) {
        e->setObjectName(name);
        e->setPlaceholderText(was);
        e->setAccessibleName(was);
        z->addWidget(e, dehnung);
    };
    feld(m_neuName, QStringLiteral("wrNeuName"), tr("Vorname Nachname"), 4);
    feld(m_neuVerein, QStringLiteral("wrNeuVerein"), tr("Verein"), 4);
    feld(m_neuLtv, QStringLiteral("wrNeuLtv"), tr("LTV"), 1);
    feld(m_neuNation, QStringLiteral("wrNeuNation"), tr("Nation"), 1);
    // Bekannte Vereine anbieten: Die Vereinsregel vergleicht den Namen, und LTV und Nation stehen dann schon fest.
    std::map<QString, Verein> vereine;
    for (const Wertungsrichter &w : v().wertungsrichter)
        if (!w.verein.name.empty())
            vereine.emplace(qs(w.verein.name), w.verein);
    for (const Starter &s : v().starter)
        if (!s.verein.name.empty())
            vereine.emplace(qs(s.verein.name), s.verein);
    QStringList vereinsnamen;
    for (const auto &[name, x] : vereine)
        vereinsnamen << name;
    auto *vorschlag = new QCompleter(vereinsnamen, m_neuVerein);
    vorschlag->setCaseSensitivity(Qt::CaseInsensitive);
    vorschlag->setFilterMode(Qt::MatchContains);
    m_neuVerein->setCompleter(vorschlag);
    connect(m_neuVerein, &QLineEdit::textChanged, this, [this, vereine](const QString &text) {
        if (const auto x = vereine.find(text.trimmed()); x != vereine.end()) {
            m_neuLtv->setText(qs(x->second.ltv));
            m_neuNation->setText(qs(x->second.nation));
        }
    });
    m_neuHinweis = new QLabel(m_vorgaben.neuGesperrt.isEmpty()
                                  ? tr("Ohne Verein wird die Vereinsregel nicht geprüft. Lizenz und Verbandsnummer später unter „Wertungsrichter“ ergänzen.")
                                  : m_vorgaben.neuGesperrt,
                              this);
    m_neuHinweis->setObjectName(QStringLiteral("hinweis"));
    m_neuHinweis->setWordWrap(true);
    m_neuHinweis->ensurePolished();
    m_neuHinweis->setMinimumHeight(m_neuHinweis->heightForWidth(430));
}

QLabel *WrAusfallDialog::warnung(const QString &name, const QString &text)
{
    auto *l = new QLabel(QStringLiteral("⚠ ") + text, this);
    l->setObjectName(name);
    l->setWordWrap(true);
    setzeTextrolle(l, Farbrolle::Fehler);
    halteHoehe(l, 430);
    return l;
}

void WrAusfallDialog::baueEntscheidung(const Turnier &t)
{
    const Funktionaer *cp = t.rollen.chairmanId ? findeFunktionaer(v(), t.rollen.chairmanId) : nullptr;
    m_bestaetigt = new QCheckBox(cp ? tr("Die Chairperson %1 hat den Ersatz entschieden").arg(qs(cp->name))
                                    : tr("Entscheidung der Chairperson"),
                                 this);
    // Keine Chairperson benannt: kein Riegel, aber eine deutliche Warnung und die Pflichtangabe, wer entschieden hat.
    m_warnung = warnung(QStringLiteral("wrAusfallWarnung"), regelsatz(m_ersatz.text));
    m_zahlWarnung = warnung(QStringLiteral("wrAusfallZahlWarnung"),
                            tr("WDSF: Nach Erfahrung aus der Praxis nimmt ihre Datenbank keine wechselnde Zahl von "
                               "Wertungsrichtern an; bestätigt ist das nicht. Besser einen Ersatz einsetzen. Ohne Ersatz "
                               "bleibt der Ausgefallene bis zum Ende gemeldet, ohne Wertung; gerechnet wird mit den "
                               "übrigen. Ein Ersatz kann später noch einrücken."));
    // R3-DTV-Z-02: Formation mit WR-Gruppen. Nur Warnung, die Sperre greift erst vor der nächsten Runde.
    std::size_t gruppen = 0;
    for (const Runde &x : t.runden)
        gruppen = std::max(gruppen, x.wrGruppen.size());
    m_gruppenWarnung = warnung(QStringLiteral("wrAusfallGruppenWarnung"),
                               tr("Ohne Ersatz werden die Gruppen der Wertungsrichter ungleich groß. Die nächste Runde "
                                  "lässt sich dann erst starten, wenn ein Ersatz da ist oder ein weiterer herausgenommen wird."));
    m_gruppenUngleich = gruppen > 1 && !t.wertungsrichterIds.empty() && (t.wertungsrichterIds.size() - 1) % gruppen != 0;
    m_entschieden = new QLineEdit(this);
    m_entschieden->setObjectName(QStringLiteral("wrAusfallEntschieden"));
    m_entschieden->setPlaceholderText(tr("Name und Funktion, z. B. LTV-Sportwart, telefonisch"));
    beschrifteErsetzen();
    m_ersetzen->setEnabled(m_ersatzMoeglich);
    m_bestaetigt->setVisible(m_ersatz.regel == Ersatzregel::NurDurchChairperson);
    (m_genug && !(m_wdsf && m_ersatzMoeglich) ? m_weiter : m_ersatzMoeglich ? m_ersetzen : m_offen)->setChecked(true);
}

void WrAusfallDialog::beschrifteErsetzen()
{
    const QString durchChair = qs(fundstelle(regelnDesTurniers(v(), *turnier()), Fundstelle::ErsatzDurchChairperson));
    m_ersetzen->setText(!m_ersatzMoeglich ? tr("Ersatzwertungsrichter einsetzen: gesperrt, kein weiterer in der Liste")
                        : m_ersatz.regel == Ersatzregel::NurDurchChairperson
                            ? (durchChair.isEmpty() ? tr("Ersatzwertungsrichter einsetzen (Entscheidung der Chairperson)")
                                                    : tr("Ersatzwertungsrichter einsetzen (Entscheidung der Chairperson, %1)").arg(durchChair))
                        : m_ersatz.regel == Ersatzregel::OhneChairperson ? tr("Ersatzwertungsrichter einsetzen (keine Chairperson benannt)")
                                                                         : tr("Ersatzwertungsrichter einsetzen"));
}

void WrAusfallDialog::verbinde()
{
    connect(m_wer, &QComboBox::currentIndexChanged, this, [this] { reiheErsatz(); }); // wer geht, zählt im Gericht nicht mehr mit
    connect(m_wer, &QComboBox::currentIndexChanged, this, [this] { zeigeWirkung(); });
    for (QRadioButton *b : {m_weiter, m_ersetzen, m_offen})
        connect(b, &QRadioButton::toggled, this, [this] { zeigeWirkung(); });
    connect(m_streichen, &QCheckBox::toggled, this, [this] { zeigeWirkung(); });
    connect(m_kandidat, &QComboBox::currentIndexChanged, this, [this] { zeigeWirkung(); });
    connect(m_kandidat, &QComboBox::activated, this, [this] {
        if (istNeu())
            m_neuName->setFocus();
    });
}

void WrAusfallDialog::ordne(const Turnier &t, QVBoxLayout *aussen)
{
    m_grund = new QLineEdit(this);
    m_grund->setObjectName(QStringLiteral("wrAusfallGrund"));
    m_grund->setPlaceholderText(tr("z. B. Erkrankung, Befangenheit, Tausch"));
    halteHoehe(m_geltung, 520);
    auto *oben = new QHBoxLayout;
    oben->addWidget(m_geltung, 1);
    oben->addWidget(m_regeln, 0, Qt::AlignTop);
    m_form->addRow(oben);
    ordneLetztenWechsel(t);
    m_form->addRow(tr("Wertungsrichter"), m_wer);
    m_form->addRow(QString(), m_weiter);
    if (m_weniger->text().isEmpty())
        m_weniger->hide();
    else
        m_form->addRow(QString(), m_weniger);
    m_form->addRow(QString(), m_zahlWarnung);
    m_form->addRow(QString(), m_gruppenWarnung);
    m_form->addRow(QString(), m_ersetzen);
    m_form->addRow(tr("Ersatz"), m_kandidat);
    m_form->addRow(QString(), m_eignungsHinweis);
    m_form->addRow(tr("Neue Person"), m_neuePerson);
    m_form->addRow(QString(), m_neuHinweis);
    m_form->addRow(QString(), m_bestaetigt);
    m_form->addRow(QString(), m_warnung);
    m_form->addRow(tr("Entschieden von"), m_entschieden);
    m_form->addRow(QString(), m_offen);
    if (m_streichbar)
        m_form->addRow(QString(), m_streichen);
    m_form->addRow(tr("Begründung"), m_grund);
    m_knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    aussen->addWidget(m_knoepfe);
    zeigeWirkung(); // erst jetzt stehen alle Zeilen im Formular
    connect(m_neuName, &QLineEdit::textChanged, this, [this] { zeigeFreigabe(); });
    connect(m_wer, &QComboBox::currentIndexChanged, this, [this] { zeigeFreigabe(); });
    connect(m_kandidat, &QComboBox::currentIndexChanged, this, [this] { zeigeFreigabe(); });
    connect(m_ersetzen, &QRadioButton::toggled, this, [this] { zeigeFreigabe(); });
    zeigeFreigabe();
    connect(m_knoepfe, &QDialogButtonBox::accepted, this, [this] { pruefeUndSchliesse(); });
    connect(m_knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

// Falsch gemeldet: der letzte Wechsel lässt sich zurücknehmen, bis mit dem neuen Gericht etwas erfasst ist.
void WrAusfallDialog::ordneLetztenWechsel(const Turnier &t)
{
    if (!letzterGerichtswechsel(t))
        return;
    const QString sperre = regelsatz(gerichtswechselRuecknahmeGesperrt(t)), zuletzt = Gerichtstext(v(), t).zuletzt();
    auto *text = new QLabel(sperre.isEmpty() ? zuletzt : zuletzt + QLatin1Char('\n') + sperre, this);
    text->setObjectName(QStringLiteral("wrAusfallZuletzt"));
    text->setWordWrap(true);
    halteHoehe(text, 430); // neben dem Knopf
    auto *zurueck = knopf(tr("Zurücknehmen …"), this);
    zurueck->setObjectName(QStringLiteral("wrAusfallZurueck"));
    zurueck->setAutoDefault(false);
    zurueck->setEnabled(sperre.isEmpty());
    connect(zurueck, &QPushButton::clicked, this, [this] { done(kZuruecknehmen); });
    auto *zeile = new QHBoxLayout;
    zeile->addWidget(text, 1);
    zeile->addWidget(zurueck);
    m_form->addRow(zeile);
}

bool WrAusfallDialog::einruecken() const { return m_wer->currentIndex() >= 0 && m_wer->currentData(kEinruecken).toBool(); }

bool WrAusfallDialog::nurLaufend() const
{
    const int id = m_wer->currentData().toInt();
    return m_wer->currentIndex() >= 0 && !einruecken() && (!dabei(m_gericht, id) || dabei(m_ausgefallen, id));
}

bool WrAusfallDialog::istNeu() const { return m_kandidat->currentIndex() >= 0 && m_kandidat->currentData().toInt() == 0; }

// Die Geeigneten zuerst (docs/personalplanung.md); bei 60 Wertungsrichtern sucht sonst jemand von Hand.
void WrAusfallDialog::reiheErsatz()
{
    const QSignalBlocker still(m_kandidat);
    const QVariant gewaehlt = m_kandidat->currentData();
    while (m_kandidat->count() > 0 && m_kandidat->itemData(0).toInt() != 0) // „Neue Person“ bleibt stehen
        m_kandidat->removeItem(0);
    m_eignung.clear();
    int z = 0;
    const Turnier *t = turnier(); // ein Netzstand kann das Turnier neu angelegt haben
    if (!t)
        return;
    const int geht = m_wer->currentData().toInt();
    for (const Eignung &e : m_plan.kandidaten(*t, Planrolle::Wertungsrichter, geht)) {
        if (e.personId == geht) // der Ausgefallene selbst; kommt er zurück, den Ausfall zurücknehmen
            continue;
        m_kandidat->insertItem(z, eignungszeichen(e.stufe()) + QLatin1Char(' ') + wrName(e.personId), e.personId);
        m_kandidat->setItemData(z, eignungsliste(e), Qt::ToolTipRole);
        m_kandidat->setItemData(z++, eignungsfarbe(e.stufe()), Qt::ForegroundRole);
        m_eignung[e.personId] = e;
    }
    m_kandidat->setCurrentIndex(gewaehlt.isValid() ? m_kandidat->findData(gewaehlt) : -1);
}

void WrAusfallDialog::zeigeGeltung()
{
    const bool mit = m_streichbar && m_streichen->isEnabled() && m_streichen->isChecked();
    const Turnier *t = turnier();
    const Runde *r = runde();
    const bool gewertet = m_wer->currentIndex() >= 0 && t && r && hatGewertet(*t, *r, m_wer->currentData().toInt());
    m_streichen->setText(gewertet ? tr("Auch in der laufenden Runde: dort schon erfasste Wertungen streichen")
                                  : tr("Auch in der laufenden Runde: ohne den Ausgefallenen zu Ende werten"));
    m_geltung->setText((t ? Gerichtstext(v(), *t).wechsel(mit) : QString())
                       + (m_streichbar && !mit && t && letzteRunde(*t)
                              ? QLatin1Char('\n') + tr("Kommt vom Ausgefallenen kein Zettel mehr, unten „Auch in der laufenden Runde“ ankreuzen.")
                              : QString()));
    m_geltung->setMinimumHeight(m_geltung->heightForWidth(520));
}

void WrAusfallDialog::zeigeWirkung()
{
    const bool nur = nurLaufend();  // sein Wechsel gilt schon, es geht nur noch um diese Runde
    const bool rein = einruecken(); // schon ausgefallen: Für ihn kann nur noch jemand einrücken
    if (rein && m_ersatzMoeglich && !m_ersetzen->isChecked()) {
        m_ersetzen->setChecked(true); // ruft zeigeWirkung erneut auf
        return;
    }
    m_weiter->setEnabled(!nur && m_genug && !rein);
    m_ersetzen->setEnabled(!nur && m_ersatzMoeglich);
    m_offen->setEnabled(!nur && !rein);
    m_weniger->setVisible(!nur && !rein && !m_weniger->text().isEmpty()); // dann ändert sich für die nächste Runde nichts
    if (nur || rein)
        m_streichen->setChecked(nur);
    m_streichen->setEnabled(!nur && !rein && !m_offen->isChecked());
    zeigeGeltung();
    m_kandidat->setEnabled(!nur && m_ersetzen->isChecked());
    m_bestaetigt->setEnabled(!nur && m_ersetzen->isChecked());
    zeigeEignung();
    const bool mitErsatz = m_kandidat->isEnabled(), neu = mitErsatz && istNeu();
    const bool ohneErsatz = !nur && m_weiter->isChecked() && m_weiter->isEnabled();
    const bool ohneChair = m_ersatz.regel == Ersatzregel::OhneChairperson;
    m_form->setRowVisible(m_warnung, ohneChair && mitErsatz);
    m_form->setRowVisible(m_zahlWarnung, m_wdsf && ohneErsatz);
    m_form->setRowVisible(m_gruppenWarnung, m_gruppenUngleich && ohneErsatz);
    m_form->setRowVisible(m_entschieden, ohneChair && mitErsatz);
    m_form->setRowVisible(m_neuePerson, neu);
    m_form->setRowVisible(m_neuHinweis, neu || (mitErsatz && !m_vorgaben.neuGesperrt.isEmpty()));
    adjustSize();
}

void WrAusfallDialog::zeigeEignung()
{
    const auto e = m_eignung.find(m_kandidat->currentData().toInt());
    const bool zeige = m_kandidat->isEnabled() && e != m_eignung.end();
    if (zeige) {
        m_eignungsHinweis->setText(eignungsliste(e->second));
        setzeTextrolle(m_eignungsHinweis, e->second.stufe() == Eignungsstufe::Nein ? Farbrolle::Fehler : Farbrolle::Keine);
        m_eignungsHinweis->ensurePolished();
        m_eignungsHinweis->setMinimumHeight(m_eignungsHinweis->heightForWidth(430)); // siehe halteHoehe
    }
    m_form->setRowVisible(m_eignungsHinweis, zeige);
}

void WrAusfallDialog::zeigeFreigabe()
{
    // Wer getauscht wird, muss nicht ausgefallen sein: Der Knopf nennt, was geschieht.
    auto *ok = m_knoepfe->button(QDialogButtonBox::Ok);
    const bool nur = nurLaufend();
    ok->setText(!nur && m_ersetzen->isChecked() ? tr("Ersatz einsetzen") : tr("Ausfall eintragen"));
    ok->setEnabled(m_wer->currentIndex() >= 0
                   && (nur || (!m_ersetzen->isChecked() && !einruecken())
                       || (istNeu() ? !m_neuName->text().trimmed().isEmpty() : m_kandidat->currentIndex() >= 0)));
}

void WrAusfallDialog::pruefeUndSchliesse()
{
    const bool ohneGrund = m_grund->text().trimmed().isEmpty(), ersetzt = !nurLaufend() && m_ersetzen->isChecked();
    if ((m_weiter->isChecked() || nurLaufend()) && ohneGrund) {
        meldung(tr("Wertungsrichter fällt aus"), tr("Bitte eine Begründung angeben, sie steht im Turnierbericht."));
        m_grund->setFocus();
        return;
    }
    if (ersetzt && m_ersatz.regel == Ersatzregel::NurDurchChairperson && (!m_bestaetigt->isChecked() || ohneGrund)) {
        meldung(tr("Ersatzwertungsrichter"), tr("Der Ersatz nach Turnierbeginn braucht die bestätigte "
                                                "Entscheidung der Chairperson und eine Begründung."));
        (m_bestaetigt->isChecked() ? static_cast<QWidget *>(m_grund) : m_bestaetigt)->setFocus();
        return;
    }
    const bool entscheiderFehlt = m_entschieden->text().trimmed().isEmpty();
    if (ersetzt && m_ersatz.regel == Ersatzregel::OhneChairperson && (entscheiderFehlt || ohneGrund)) {
        meldung(tr("Ersatzwertungsrichter"), tr("Ohne Chairperson braucht der Ersatz die Angabe, wer entschieden hat, und eine Begründung. "
                                                "Beides steht im Turnierbericht."));
        (entscheiderFehlt ? m_entschieden : m_grund)->setFocus();
        return;
    }
    if (ersetzt && istNeu() && stehtSchonInDerListe()) // keinen zweiten Eintrag anlegen
        return;
    accept();
}

bool WrAusfallDialog::stehtSchonInDerListe()
{
    const QString name = m_neuName->text().simplified(), verein = m_neuVerein->text().simplified();
    for (const Wertungsrichter &w : v().wertungsrichter) {
        if (qs(w.name).simplified().compare(name, Qt::CaseInsensitive) != 0
            || (!verein.isEmpty() && !w.verein.name.empty() && qs(w.verein.name).simplified().compare(verein, Qt::CaseInsensitive) != 0))
            continue;
        const int i = m_kandidat->findData(w.id);
        meldung(tr("Ersatzwertungsrichter"), i < 0 ? tr("%1 gehört schon zum Wertungsgericht dieses Turniers.").arg(qs(w.kennung + " " + w.name))
                                                   : tr("%1 steht schon in der Liste und ist jetzt ausgewählt.").arg(qs(w.kennung + " " + w.name)));
        if (i >= 0)
            m_kandidat->setCurrentIndex(i);
        else
            m_neuName->setFocus();
        return true;
    }
    return false;
}

WrAusfallDialog::Auswahl WrAusfallDialog::auswahl() const
{
    Auswahl a;
    a.wer = m_wer->currentData().toInt();
    a.werText = m_wer->currentText();
    a.nurLaufend = nurLaufend();
    a.einruecken = einruecken();
    a.weiter = m_weiter->isChecked();
    a.ersetzen = m_ersetzen->isChecked();
    a.streichen = m_streichen->isVisibleTo(this) && m_streichen->isChecked() && (a.nurLaufend || !m_offen->isChecked());
    a.ersatzId = m_kandidat->currentData().toInt();
    if (!a.nurLaufend && a.ersetzen && istNeu()) {
        a.neu.emplace();
        a.neu->name = m_neuName->text().simplified().toStdString();
        a.neu->verein = {m_neuVerein->text().simplified().toStdString(), m_neuLtv->text().trimmed().toStdString(), m_neuNation->text().trimmed().toUpper().toStdString()};
    }
    a.bestaetigt = m_bestaetigt->isChecked();
    a.entschieden = m_entschieden->text().trimmed();
    a.grund = m_grund->text().trimmed();
    return a;
}

} // namespace tz
