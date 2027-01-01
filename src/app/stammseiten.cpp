#include "stammseiten.h"
#include "app/expertenmodus.h"
#include "app/paarsperre.h"
#include "tabellenaufbau.h"
#include "esvlizenzen.h"
#include "flaggen.h"
#include "wdsflizenzen.h"
#include "systemfarben.h"
#include "umbruchzeile.h"
#include "esv/esvimport.h"
#include "esv/zweimport.h"
#include "anzeigenamen.h"
#include "startnummerndialog.h"
#include "kern/kombiniert.h"
#include "kern/nachtrag.h"
#include "kern/startgeld.h"
#include "kern/equality.h"
#include "kern/doppelstart.h"
#include "kern/startbuchpunkte.h"
#include "systemmeldung.h"

#include <QApplication>
#include <QDateTime>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QFile>
#include <QFileDialog>
#include <QFontMetrics>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <memory>
#include <set>
#include <type_traits>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }
std::string ss(const QString &s) { return s.trimmed().toStdString(); }

QTableWidgetItem *festesItem(const QString &text, Qt::Alignment ausrichtung = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    i->setTextAlignment(ausrichtung);
    return i;
}

// Liste von Personen: Eine neue beginnt bei der ID, denn ESV und WDSF liefern dazu Name und Verein. Ohne ID führt Tab zum Namen.
class Personentabelle : public QTableWidget {
public:
    using QTableWidget::QTableWidget;
    static constexpr int kName = 1, kDtvId = 5;
    int wdsfSpalte = -1;
    std::function<bool()> fragtNoch; // ESV oder WDSF antworten noch: Der Name kommt vielleicht von selbst

    void beginne(int zeile, int spalte)
    {
        QTableWidgetItem *i = item(zeile, spalte);
        setCurrentCell(zeile, spalte);
        scrollToItem(i);
        editItem(i);
    }
    void beginneNeue(const Veranstaltung &v)
    {
        bool dtv = v.turniere.empty(), wdsf = false; // noch keine Turniere: DTV ist der Regelfall
        for (const Turnier &t : v.turniere) {
            dtv = dtv || verbandDesTurniers(t) == Verband::DTV;
            wdsf = wdsf || verbandDesTurniers(t) == Verband::WDSF;
        }
        beginne(rowCount() - 1, dtv ? kDtvId : wdsf ? wdsfSpalte : kName); // der TAF vergibt keine ID, die etwas ausfüllt
    }

protected:
    void closeEditor(QWidget *editor, QAbstractItemDelegate::EndEditHint hinweis) override
    {
        const int zeile = currentRow();
        const QTableWidgetItem *name = item(zeile, kName);
        const bool zumNamen = hinweis == QAbstractItemDelegate::EditNextItem && (currentColumn() == kDtvId || currentColumn() == wdsfSpalte)
                              && name && name->text().isEmpty() && !(fragtNoch && fragtNoch());
        QTableWidget::closeEditor(editor, zumNamen ? QAbstractItemDelegate::NoHint : hinweis);
        if (zumNamen)
            beginne(zeile, kName);
    }
};

QString idHinweis()
{
    return QObject::tr("Mit der ID kommen Name und Verein von selbst, sobald ESV oder WDSF antworten. Ohne ID mit Tab weiter zum Namen.");
}

template <typename T = QTableWidget>
T *neueTabelle(QWidget *eltern, const QStringList &kopf)
{
    auto *t = new T(0, static_cast<int>(kopf.size()), eltern);
    t->setHorizontalHeaderLabels(kopf);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->verticalHeader()->hide();
    t->setAlternatingRowColors(true);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    return t;
}

QLabel *hinweis(const QString &text, QWidget *eltern)
{
    auto *l = new QLabel(text, eltern);
    l->setObjectName(QStringLiteral("hinweis"));
    l->setWordWrap(true);
    return l;
}

} // namespace

// ---------------------------------------------------------------------------
// Spalte „Lizenzen (WDSF)“
// ---------------------------------------------------------------------------

WdsfLizenzspalte::WdsfLizenzspalte(Kontext &k, bool richter, QTableWidget *tabelle, int spalteMin, int spalteLizenz, bool &fuellt, QWidget *eltern)
    : QObject(eltern), m_k(k), m_richter(richter), m_tabelle(tabelle), m_spalteMin(spalteMin), m_spalteLizenz(spalteLizenz), m_fuellt(fuellt),
      m_pruefer(new WdsfMinPruefer(this)), m_knopf(tz::knopf(tr("Lizenzen aus der WDSF"), eltern)), m_meldung(new QLabel(eltern))
{
    m_knopf->setObjectName(QStringLiteral("wdsfLizenzen"));
    m_knopf->setToolTip(tr("Fragt zu jeder Person mit WDSF-ID (MIN) die Lizenzen bei der WDSF ab."));
    m_meldung->setObjectName(QStringLiteral("wdsfMeldung"));
    m_meldung->setWordWrap(true);
    m_meldung->hide();
    m_tabelle->horizontalHeaderItem(m_spalteMin)->setToolTip(tr("MIN der WDSF (Member ID Number). Mit ihr lassen sich die Lizenzen bei der WDSF abrufen."));
    m_tabelle->horizontalHeaderItem(m_spalteLizenz)
        ->setToolTip(tr("Lizenzen als Offizieller laut WDSF beim letzten Abruf, ohne Athletenlizenzen. Tag des Abrufs, Ablauf und Sperren stehen am Feld."));
    connect(m_knopf, &QPushButton::clicked, this, [this] { holeAlle(Umfang::Alle, true); });
}

template <typename F>
bool WdsfLizenzspalte::mit(int personId, F f)
{
    const auto suche = [&](auto &liste) {
        for (size_t i = 0; i < liste.size(); ++i)
            if (liste[i].id == personId) {
                f(liste[i], static_cast<int>(i));
                return true;
            }
        return false;
    };
    return m_richter ? suche(m_k.v->wertungsrichter) : suche(m_k.v->funktionaere);
}

bool WdsfLizenzspalte::laeuft() const { return m_wartetAufBestand || m_pruefer->laeuft(); }

void WdsfLizenzspalte::melde(const QString &text, bool fehler)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, fehler ? Farbrolle::Fehler : Farbrolle::Keine);
    m_meldung->setVisible(!text.isEmpty());
}

void WdsfLizenzspalte::zeige(int zeile)
{
    QTableWidgetItem *i = m_tabelle->item(zeile, m_spalteLizenz);
    if (!i)
        return;
    const QDate tag = wdsfLizenztag(*m_k.v);
    // Bei rein nationalen Veranstaltungen ist eine fehlende WDSF-Lizenz kein Mangel.
    const bool noetig = !wdsfTurniereZurPruefung(*m_k.v).isEmpty();
    const auto fuelle = [&](const auto &p) {
        const WdsfLizenzstand stand = wdsfStandGilt(p) ? p.wdsfLizenzen : WdsfLizenzstand{};
        const bool vorher = m_fuellt;
        m_fuellt = true;
        i->setText(wdsfAmtslizenztext(stand, tag));
        i->setToolTip(wdsfMin(p) > 0 ? wdsfLizenzherkunft(wdsfOhneAthlet(stand)) : QString());
        i->setForeground(noetig && wdsfAmtslizenzAuffaellig(stand, tag) ? QBrush(farbe(Farbrolle::Fehler)) : QBrush());
        m_fuellt = vorher;
    };
    const size_t z = static_cast<size_t>(zeile);
    if (m_richter && z < m_k.v->wertungsrichter.size())
        fuelle(m_k.v->wertungsrichter[z]);
    else if (!m_richter && z < m_k.v->funktionaere.size())
        fuelle(m_k.v->funktionaere[z]);
}

void WdsfLizenzspalte::pruefe(int personId)
{
    int min = 0;
    bool verfallen = false;
    mit(personId, [&](auto &p, int zeile) {
        min = wdsfMin(p);
        if (p.wdsfLizenzen.min != min) { // gehörte zur alten MIN
            verfallen = !(p.wdsfLizenzen == WdsfLizenzstand{});
            p.wdsfLizenzen = {};
        }
        zeige(zeile);
    });
    if (verfallen)
        m_k.geaendert();
    if (m_offen > 0 || m_wartetAufBestand) // die Meldung gehört dem Abruf der Liste
        return;
    melde(QString(), false);
    const bool fragt = m_pruefer->pruefe(min, false, [this, personId, min](const WdsfMinPruefer::Ergebnis &e) {
        QString text;
        bool warnen = false, geaendert = false;
        mit(personId, [&](auto &p, int zeile) {
            if (wdsfMin(p) != min)
                return; // inzwischen geändert
            // Leere Angaben ergänzen; was schon dasteht, bleibt.
            const auto vorher = p;
            if (e.gefunden && p.name.empty())
                p.name = ss(e.daten.name);
            if (e.gefunden && p.verein.nation.empty() && p.verein.ltv.empty())
                p.verein.nation = ss(laenderkennung(ss(e.daten.land)));
            const bool stamm = p.name != vorher.name || p.verein.nation != vorher.verein.nation;
            if constexpr (std::is_same_v<std::decay_t<decltype(p)>, Wertungsrichter>)
                vermerkeWertungsrichterangaben(*m_k.v, vorher, p, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
            if (!e.stand.abgerufen.empty())
                p.wdsfLizenzen = e.stand;
            geaendert = stamm || !(p.wdsfLizenzen == vorher.wdsfLizenzen);
            m_fuellt = true;
            if (QTableWidgetItem *i = m_tabelle->item(zeile, 1); i && stamm)
                i->setText(qs(p.name));
            if (QTableWidgetItem *i = m_tabelle->item(zeile, 4); i && stamm)
                i->setText(qs(p.verein.nation));
            m_fuellt = false;
            zeige(zeile);
            if (stamm && beiStammdaten)
                beiStammdaten(zeile);
            const QDate tag = wdsfLizenztag(*m_k.v);
            const QString name = e.gefunden ? e.daten.name : qs(p.name);
            text = tr("WDSF zu %1 (%2): %3").arg(min).arg(name.isEmpty() ? tr("ohne Namen") : name, e.text(tag, true));
            const bool andere = e.gefunden && !wdsfNamePasst(e.daten, qs(p.name));
            if (andere)
                text += QLatin1Char(' ') + tr("Achtung: Hier eingetragen ist „%1“.").arg(qs(p.name));
            warnen = andere || e.stand.abgerufen.empty() || wdsfAmtslizenzAuffaellig(e.stand, tag);
        });
        if (m_offen == 0)
            melde(text, warnen);
        if (geaendert)
            m_k.geaendert();
    });
    if (fragt)
        melde(tr("Frage die WDSF zu %1 ab …").arg(min), false);
}

void WdsfLizenzspalte::holeAlle(Umfang umfang, bool vonHand)
{
    if (m_offen > 0 || m_wartetAufBestand)
        return;
    QList<Frage> wen;
    const QDate tag = wdsfLizenztag(*m_k.v);
    m_ohneMin = 0;
    const auto sammle = [&](const auto &liste) {
        for (const auto &p : liste) {
            if (const int min = wdsfMin(p); min <= 0)
                ++m_ohneMin;
            else if (umfang == Umfang::Alle || !wdsfStandGilt(p))
                // Galt hier zuletzt eine Lizenz als Offizieller und fehlt sie nun im Bestand, soll die WDSF sagen, warum.
                wen.append({p.id, min, !(wdsfStandGilt(p) && !wdsfOhneAthlet(p.wdsfLizenzen).lizenzen.empty() && !wdsfAmtslizenzAuffaellig(p.wdsfLizenzen, tag))});
        }
    };
    if (m_richter)
        sammle(m_k.v->wertungsrichter);
    else
        sammle(m_k.v->funktionaere);
    if (wen.isEmpty()) {
        if (vonHand)
            melde(tr("Keine Person trägt eine WDSF-ID. Sie wird in der Spalte „WDSF-ID“ eingetragen."), false);
        return;
    }
    if (wen.size() < 2)
        return frage(wen, vonHand);
    // Der Bestand sortiert vor: Online gefragt wird nur, wer dort eine Lizenz als Offizieller hat (Ablauf und Sperren stehen nur online).
    m_wartetAufBestand = true;
    m_pruefer->sorgeFuerBestand(vonHand, [this, wen, vonHand] {
        m_wartetAufBestand = false;
        m_knopf->setEnabled(true);
        frage(wen, vonHand);
    });
    if (m_wartetAufBestand) {
        m_knopf->setEnabled(false);
        melde(tr("Lade den Bestand der WDSF …"), false);
    }
}

void WdsfLizenzspalte::frage(const QList<Frage> &wen, bool vonHand)
{
    m_auffaellig = m_ausBestand = 0;
    m_bestandstag.clear();
    m_geaendert = false;
    m_fehler.clear();
    m_andereNamen.clear();
    m_gesamt = static_cast<int>(wen.size());
    for (const auto &[id, min, bestandZuerst] : wen) {
        const bool fragt = m_pruefer->pruefe(min, vonHand, [this, id = id, min = min](const WdsfMinPruefer::Ergebnis &e) {
            --m_offen;
            mit(id, [&](auto &p, int zeile) {
                if (wdsfMin(p) != min || e.stand.abgerufen.empty())
                    return;
                const QDate tag = wdsfLizenztag(*m_k.v);
                if (e.ausBestand) {
                    ++m_ausBestand;
                    m_bestandstag = e.stand.abgerufen;
                }
                // Der Bestand führt nur Aktive: Dass eine Lizenz abgelaufen oder die MIN unbekannt ist, weiß nur ein früherer Onlineabruf.
                const bool weissMehr = e.ausBestand && wdsfOhneAthlet(e.stand).lizenzen.empty() && wdsfStandGilt(p)
                                       && wdsfAmtslizenzAuffaellig(p.wdsfLizenzen, tag) && !(e.gefunden && p.wdsfLizenzen.unbekannt);
                if (!weissMehr) {
                    m_geaendert = m_geaendert || !(p.wdsfLizenzen == e.stand);
                    p.wdsfLizenzen = e.stand;
                }
                zeige(zeile);
                m_auffaellig += wdsfAmtslizenzAuffaellig(p.wdsfLizenzen, tag);
                if (e.gefunden && !wdsfNamePasst(e.daten, qs(p.name)))
                    m_andereNamen << QStringLiteral("%1: %2 / %3").arg(min).arg(qs(p.name), e.daten.name);
            });
            if (m_fehler.isEmpty())
                m_fehler = e.fehler;
            if (e.aussichtslos) { // die übrigen scheitern genauso
                m_pruefer->abbrechen();
                m_offen = 0;
            }
            if (m_offen == 0)
                beende();
            else
                melde(tr("Frage die WDSF: %1 von %2 …").arg(m_gesamt - m_offen).arg(m_gesamt), false);
        }, bestandZuerst);
        if (!fragt) { // gilt für alle gleich: weder Token noch Bestand
            if (vonHand)
                melde(tr("Für den Abruf fehlt das API-Token der WDSF. Es wird unter Turnier → „Zugangsdaten DTV/WDSF …“ eingetragen."), true);
            return;
        }
        ++m_offen;
    }
    m_knopf->setEnabled(false);
    melde(tr("Frage die WDSF: %1 von %2 …").arg(0).arg(m_gesamt), false);
}

void WdsfLizenzspalte::beende()
{
    m_knopf->setEnabled(true);
    QStringList t;
    if (m_fehler.isEmpty())
        t << (m_auffaellig > 0 ? tr("WDSF: %1 Personen geprüft, davon %2 unbekannt oder mit abgelaufener Offiziellenlizenz.").arg(m_gesamt).arg(m_auffaellig)
                               : tr("WDSF: %1 Personen geprüft.").arg(m_gesamt));
    else
        t << tr("Der Abruf bei der WDSF ist nicht vollständig: %1").arg(m_fehler);
    if (m_ausBestand > 0)
        t << tr("%1 davon ohne Onlineabfrage aus dem Bestand vom %2.")
                 .arg(m_ausBestand)
                 .arg(QDate::fromString(qs(m_bestandstag), Qt::ISODate).toString(QStringLiteral("dd.MM.yyyy")));
    if (m_ohneMin > 0)
        t << tr("%1 ohne WDSF-ID nicht abgefragt.").arg(m_ohneMin);
    if (!m_andereNamen.isEmpty())
        t << tr("Name hier und bei der WDSF verschieden: %1.").arg(m_andereNamen.join(QStringLiteral("; ")));
    melde(t.join(QLatin1Char(' ')), !m_fehler.isEmpty() || !m_andereNamen.isEmpty());
    if (m_geaendert)
        m_k.geaendert();
}

// ---------------------------------------------------------------------------
// Wertungsrichter
// ---------------------------------------------------------------------------

WertungsrichterSeite::WertungsrichterSeite(Kontext &k, QWidget *eltern)
    : Seite(k, eltern)
{
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(ueberschrift(tr("Wertungsrichter der Veranstaltung")));
    auto *knoepfe = new QHBoxLayout;
    auto *plus = knopf(tr("Wertungsrichter hinzufügen"), this);
    auto *minus = knopf(tr("Entfernen …"), this);
    auto *kennungen = knopf(tr("Kennungen neu vergeben"), this);
    kennungen->setToolTip(tr("Vergibt A, B, C … fortlaufend in der Reihenfolge der Liste"));
    knoepfe->addWidget(plus);
    knoepfe->addWidget(minus);
    knoepfe->addWidget(kennungen);
    QPushButton *zwe = m_zwe = knopf(tr("Aus dem ZWE-Portal importieren …"), this);
    zwe->setObjectName(QStringLiteral("zweImport"));
    zwe->setToolTip(tr("Liest die Wertungsrichter aus einer Exportdatei des ZWE-Portals (*.zwex). Wer schon in der Liste steht, wird ergänzt, niemand wird entfernt. "
                       "Ist ein Zugang zur ESV hinterlegt, werden Name, Verein und Lizenzen danach dort anhand der DTV-ID geprüft."));
    auto *quellen = new QHBoxLayout; // zweite Zeile: In einer bräuchte die Seite 1400 Pixel Breite
    quellen->addWidget(zwe);
    connect(zwe, &QPushButton::clicked, this, [this] {
        const QString titel = tr("Aus dem ZWE-Portal importieren");
        const QString pfad = QFileDialog::getOpenFileName(this, titel, QString(), tr("ZWE-Export (*.zwex);;Alle Dateien (*)"));
        if (QString fehler; !pfad.isEmpty() && !importiereZwe(pfad, &fehler))
            Systemmeldung::warning(this, titel, fehler);
    });
    auto *esv = knopf(tr("Lizenzen und Stammdaten aus der ESV …"), this);
    esv->setObjectName(QStringLiteral("esvLizenzen"));
    esv->setToolTip(tr("Vergleicht Lizenzen, Name und Verein jeder Person mit DTV-ID mit der Liste der Lizenzträger der ESV."));
    quellen->addWidget(esv);
    connect(esv, &QPushButton::clicked, this, [this] {
        EsvLizenzDialog d(*m_k.v, this);
        d.exec();
        if (d.geaendert()) {
            zeige(-1);
            m_k.geaendert();
            m_wdsf->holeAlle(WdsfLizenzspalte::Umfang::Fehlende, false); // die ESV kann MIN nachgetragen haben
        }
    });
    knoepfe->addStretch();
    m_zaehler = new QLabel(this);
    knoepfe->addWidget(m_zaehler);
    layout->addLayout(knoepfe);
    quellen->addStretch();
    layout->addLayout(quellen);

    auto *personen = neueTabelle<Personentabelle>(this, {tr("Kennung"), tr("Name"), tr("Verein"), tr("LTV"), tr("Nation"), tr("DTV-ID"),
                               tr("Turniere"), tr("Sprache am Gerät"), tr("WDSF-ID"), tr("Lizenzen (ESV)"), tr("Lizenzen (WDSF)")});
    m_tabelle = personen;
    m_tabelle->horizontalHeaderItem(9)->setToolTip(tr("Lizenzen laut ESV beim letzten Abruf. Der Tag des Abrufs steht am Feld."));
    m_tabelle->horizontalHeaderItem(5)->setToolTip(tr("Personen-ID des DTV (ESV), z. B. DE100000001. Mit ihr lassen sich Lizenzen und Stammdaten aus der ESV abrufen."));
    m_tabelle->horizontalHeaderItem(7)->setToolTip(
        tr("Sprache der digitalen Wertung nach der Anmeldung. „Automatisch“ nach der Nation: Deutsch für Deutschland, Österreich, die Schweiz "
           "und Liechtenstein, sonst Englisch. Am Gerät lässt sie sich jederzeit umstellen."));
    m_tabelle->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tabelle->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    layout->addWidget(m_tabelle, 1);
    m_esvMeldung = new QLabel(this);
    m_esvMeldung->setObjectName(QStringLiteral("esvMeldung"));
    m_esvMeldung->setWordWrap(true);
    m_esvMeldung->hide();
    layout->addWidget(m_esvMeldung);
    m_esv = new EsvIdPruefer(this);
    m_abgleich = new EsvIdPruefer(this);
    m_wdsf = new WdsfLizenzspalte(k, true, m_tabelle, 8, 10, m_fuellt, this);
    quellen->insertWidget(quellen->indexOf(esv) + 1, m_wdsf->knopf());
    layout->addWidget(m_wdsf->meldung());
    m_wdsf->beiStammdaten = [this](int zeile) { zeigeNationssprache(zeile); };
    layout->addWidget(hinweis(tr("Die Zuteilung zu den Turnieren erfolgt je Turnier im Reiter „Wertungsrichter“ "
                                 "durch Ankreuzen. Die Kennung ist zugleich die Spalte auf den Wertungsbögen."),
                              this));

    connect(m_tabelle, &QTableWidget::itemChanged, this, &WertungsrichterSeite::zelleGeaendert);
    personen->wdsfSpalte = 8;
    personen->fragtNoch = [this] { return m_esv->laeuft() || m_wdsf->laeuft(); };
    plus->setToolTip(idHinweis());
    connect(plus, &QPushButton::clicked, this, [this, personen] {
        fuegeHinzu();
        personen->beginneNeue(*m_k.v);
    });
    connect(minus, &QPushButton::clicked, this, &WertungsrichterSeite::entferne);
    connect(kennungen, &QPushButton::clicked, this, [this] {
        vergebeKennungen(*m_k.v);
        zeige(-1);
        m_k.geaendert();
    });
}

namespace {
// Stammdaten aus der ESV sind hier nicht änderbar (docs/anforderungen-dtv.md 1.2.9).
// Die DTV-ID bleibt frei: Mit einer anderen ID ist es eine andere Person.
void sperreEsvSpalten(QTableWidget *t, int zeile, bool sperren)
{
    for (int spalte = 1; spalte <= 4; ++spalte)
        if (QTableWidgetItem *i = t->item(zeile, spalte)) {
            i->setFlags(sperren ? i->flags() & ~Qt::ItemIsEditable : i->flags() | Qt::ItemIsEditable);
            i->setToolTip(sperren ? QObject::tr("Aus der ESV, hier nicht änderbar") : QString());
        }
}

template <typename P>
std::string stammwert(const P &p, int spalte)
{
    return spalte == 1 ? p.name : spalte == 2 ? p.verein.name : spalte == 3 ? p.verein.ltv : p.verein.nation;
}
} // namespace

int WertungsrichterSeite::fuegeHinzu()
{
    auto &pool = m_k.v->wertungsrichter;
    const Wertungsrichter w = neuerWertungsrichter(*m_k.v);
    pool.push_back(w);
    zeige(-1);
    m_k.geaendert();
    return w.id;
}

bool WertungsrichterSeite::importiereZwe(const QString &pfad, QString *fehler)
{
    const auto scheitert = [fehler](const QString &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    if (m_abgleich->laeuft())
        return scheitert(tr("Die Prüfung des letzten Imports bei der ESV läuft noch."));
    QFile datei(pfad);
    if (!datei.open(QIODevice::ReadOnly))
        return scheitert(tr("Die Datei lässt sich nicht lesen: %1").arg(datei.errorString()));
    constexpr qint64 kHoechstens = 16 * 1024 * 1024; // ein Export hat einige zehn Kilobyte
    if (datei.size() > kHoechstens)
        return scheitert(tr("Die Datei ist zu groß für einen Export des ZWE-Portals."));
    const ZweImportbericht b = uebernimmZwe(*m_k.v, datei.readAll(), zweLizenzjahr(pfad, esvLizenzjahr(*m_k.v)), QDateTime::currentDateTime(),
                                            [](const QString &name) { return !laenderkennung(name.toStdString()).isEmpty(); });
    if (!b.fehler.isEmpty())
        return scheitert(b.fehler);
    QStringList text{tr("Import aus dem ZWE-Portal: %1 neu, %2 aktualisiert, %3 unverändert.").arg(b.neu).arg(b.aktualisiert).arg(b.unveraendert)};
    text << b.hinweise;
    zeige(-1);
    if (b.neu > 0 || b.aktualisiert > 0)
        m_k.geaendert();
    gleicheMitEsvAb(b.personen, text.join(QLatin1Char(' ')), !b.hinweise.isEmpty());
    return true;
}

// Der Export kann älter sein als die ESV. Es gelten deren Angaben, wie beim Eintragen einer DTV-ID;
// was dadurch anders ist als im Export, nennt die Meldung.
void WertungsrichterSeite::gleicheMitEsvAb(const std::vector<int> &personen, const QString &importtext, bool auffaellig)
{
    struct Stand {
        QHash<QString, int> wen; // DTV-ID → Person
        int gesamt = 0, erledigt = 0;
        bool geaendert = false;
        QStringList anders, unbekannt, ohneLizenz;
        QString fehler;
    };
    const auto s = std::make_shared<Stand>();
    QStringList ids;
    EsvIdPruefer::Umfang umfang;
    umfang.rueckfrage = true;
    for (const Wertungsrichter &w : m_k.v->wertungsrichter)
        if (const QString id = qs(w.verbandsId).trimmed(); !id.isEmpty() && std::count(personen.begin(), personen.end(), w.id)) {
            s->wen.insert(id, w.id);
            ids << id;
            if (w.name.empty())
                umfang.nameFehlt.insert(id);
        }
    const auto melde = [this, importtext](const QString &zusatz, bool rot) {
        m_esvMeldung->setText(zusatz.isEmpty() ? importtext : importtext + QLatin1Char(' ') + zusatz);
        m_esvMeldung->setToolTip(QString());
        setzeTextrolle(m_esvMeldung, rot ? Farbrolle::Fehler : Farbrolle::Keine);
        m_esvMeldung->show();
    };
    const auto beende = [this, s, melde, auffaellig] {
        m_zwe->setEnabled(true);
        QStringList t, alles;
        t << (s->fehler.isEmpty() ? tr("ESV: %1 Personen anhand der DTV-ID geprüft.").arg(s->erledigt)
                                  : tr("Die Prüfung bei der ESV ist nicht vollständig (%1 von %2): %3").arg(s->erledigt).arg(s->gesamt).arg(s->fehler));
        const auto nenne = [&](const QString &was, const QStringList &namen) {
            constexpr int kHoechstens = 8; // alle stehen im Hinweis zur Meldung
            if (namen.isEmpty())
                return;
            QString kurz = namen.mid(0, kHoechstens).join(QStringLiteral("; "));
            if (namen.size() > kHoechstens)
                kurz += QLatin1Char(' ') + tr("und %1 weitere").arg(namen.size() - kHoechstens);
            t << was.arg(kurz);
            alles << was.arg(QLatin1Char('\n') + namen.join(QLatin1Char('\n')));
        };
        nenne(tr("Vom Export abweichend, es gilt die ESV: %1."), s->anders);
        nenne(tr("Der ESV unbekannt: %1."), s->unbekannt);
        nenne(tr("Laut ESV ohne Lizenz: %1."), s->ohneLizenz);
        melde(t.join(QLatin1Char(' ')), auffaellig || !s->fehler.isEmpty() || !alles.isEmpty());
        m_esvMeldung->setToolTip(alles.join(QStringLiteral("\n\n")));
        if (s->geaendert) {
            zeige(-1);
            m_k.geaendert();
        }
        m_wdsf->holeAlle(WdsfLizenzspalte::Umfang::Fehlende, false); // die ESV kann MIN nachgetragen haben
    };
    s->gesamt = m_abgleich->pruefeAlle(ids, esvLizenzjahr(*m_k.v), umfang, [this, s, melde, beende, auffaellig](const QString &dtvId, const EsvIdPruefer::Ergebnis &e) {
        auto &pool = m_k.v->wertungsrichter;
        const auto p = std::find_if(pool.begin(), pool.end(), [id = s->wen.value(dtvId)](const Wertungsrichter &x) { return x.id == id; });
        if (e.gefunden || e.unbekannt)
            ++s->erledigt;
        else if (s->fehler.isEmpty())
            s->fehler = e.fehler;
        if (p != pool.end() && qs(p->verbandsId).trimmed() == dtvId) { // sonst inzwischen entfernt oder die ID geändert
            const Wertungsrichter vorher = *p;
            if (e.gefunden)
                s->geaendert = uebernimmEsvStammdaten(*p, e.daten) || s->geaendert;
            s->geaendert = e.merke(p->esvLizenzen) || s->geaendert;
            vermerkeWertungsrichterangaben(*m_k.v, vorher, *p, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
            const QString name = qs(p->name);
            QStringList felder;
            if (p->name != vorher.name)
                felder << tr("Name bisher %1").arg(qs(vorher.name));
            if (p->verein.name != vorher.verein.name || p->verein.ltv != vorher.verein.ltv)
                felder << tr("Verein");
            if (p->verein.nation != vorher.verein.nation)
                felder << tr("Nation");
            const auto sortiert = [](std::vector<std::string> l) {
                std::sort(l.begin(), l.end());
                return l;
            };
            if (e.gefunden && !e.daten.lizenzen.isEmpty() && !vorher.esvLizenzen.abgerufen.empty()
                && sortiert(p->esvLizenzen.lizenzen) != sortiert(vorher.esvLizenzen.lizenzen))
                felder << tr("Lizenzen");
            if (!felder.isEmpty())
                s->anders << QStringLiteral("%1 (%2)").arg(name, felder.join(QStringLiteral(", ")));
            if (e.unbekannt)
                s->unbekannt << QStringLiteral("%1 (%2)").arg(name, dtvId);
            else if (e.gefunden && e.daten.lizenzen.isEmpty())
                s->ohneLizenz << name;
        }
        if (e.aussichtslos)
            m_abgleich->abbrechen(); // die übrigen scheitern genauso
        if (!m_abgleich->laeuft())
            beende();
        else
            melde(tr("Frage die ESV: %1 von %2 …").arg(s->erledigt).arg(s->gesamt), auffaellig);
    });
    if (s->gesamt == 0) { // kein Zugang und kein Bestand: es bleibt beim Export
        melde(QString(), auffaellig);
        m_wdsf->holeAlle(WdsfLizenzspalte::Umfang::Fehlende, false); // wer mit WDSF-ID dazukam
        return;
    }
    m_zwe->setEnabled(false);
    melde(m_abgleich->laedtListe() ? tr("Lade die Liste der Lizenzträger aus der ESV …") : tr("Frage die ESV: %1 von %2 …").arg(0).arg(s->gesamt), auffaellig);
}

void WertungsrichterSeite::zeige(int)
{
    m_turnier = -1;
    m_fuellt = true;
    const Veranstaltung &v = *m_k.v;
    const Tabellenaufbau aufbau(m_tabelle);
    m_tabelle->setRowCount(static_cast<int>(v.wertungsrichter.size()));
    for (int z = 0; z < m_tabelle->rowCount(); ++z) {
        const Wertungsrichter &w = v.wertungsrichter[static_cast<size_t>(z)];
        m_tabelle->setItem(z, 0, new QTableWidgetItem(qs(w.kennung)));
        m_tabelle->setItem(z, 1, new QTableWidgetItem(qs(w.name)));
        m_tabelle->setItem(z, 2, new QTableWidgetItem(qs(w.verein.name)));
        m_tabelle->setItem(z, 3, new QTableWidgetItem(qs(w.verein.ltv)));
        m_tabelle->setItem(z, 4, new QTableWidgetItem(qs(w.verein.nation)));
        m_tabelle->setItem(z, 5, new QTableWidgetItem(qs(w.verbandsId)));
        int turniere = 0;
        for (const Turnier &t : v.turniere)
            turniere += std::count(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), w.id) ? 1 : 0;
        m_tabelle->setItem(z, 6, festesItem(QString::number(turniere), Qt::AlignCenter));
        auto *sprache = new QComboBox(m_tabelle);
        sprache->setAccessibleName(tr("Sprache am Gerät"));
        for (const char *k : {"", "de", "en"})
            sprache->addItem(QString(), QString::fromLatin1(k));
        sprache->setItemText(1, QStringLiteral("Deutsch"));
        sprache->setItemText(2, QStringLiteral("English"));
        sprache->setCurrentIndex(std::max(0, sprache->findData(qs(w.sprache))));
        connect(sprache, &QComboBox::activated, this, [this, sprache, id = w.id] {
            for (Wertungsrichter &x : m_k.v->wertungsrichter)
                if (const std::string neu = ss(sprache->currentData().toString()); x.id == id && x.sprache != neu) {
                    x.sprache = neu;
                    m_k.geaendert();
                }
        });
        m_tabelle->setCellWidget(z, 7, sprache);
        m_tabelle->setItem(z, 8, new QTableWidgetItem(qs(w.wdsfId)));
        m_tabelle->setItem(z, 9, festesItem(QString()));
        m_tabelle->setItem(z, 10, festesItem(QString()));
        zeigeEsvStand(z);
        m_wdsf->zeige(z);
        zeigeNationssprache(z);
        sperreEsvSpalten(m_tabelle, z, w.ausEsv);
    }
    m_fuellt = false;
    m_zaehler->setText(tr("%1 Wertungsrichter").arg(v.wertungsrichter.size()));
}

// Erster Eintrag der Sprachauswahl nennt, was sich aus der Nation ergibt.
void WertungsrichterSeite::zeigeNationssprache(int zeile)
{
    Wertungsrichter w = m_k.v->wertungsrichter[static_cast<size_t>(zeile)];
    w.sprache.clear();
    if (auto *box = qobject_cast<QComboBox *>(m_tabelle->cellWidget(zeile, 7)))
        box->setItemText(0, tr("Automatisch (%1)")
                                .arg(spracheDesWertungsrichters(*m_k.v, w) == "de" ? QStringLiteral("Deutsch") : QStringLiteral("English")));
}

void WertungsrichterSeite::zelleGeaendert(QTableWidgetItem *item)
{
    auto &pool = m_k.v->wertungsrichter;
    if (m_fuellt || item->row() >= static_cast<int>(pool.size()))
        return;
    Wertungsrichter &w = pool[static_cast<size_t>(item->row())];
    const Wertungsrichter vorher = w;
    const std::string text = ss(item->text());
    if (w.ausEsv && item->column() >= 1 && item->column() <= 4) {
        m_fuellt = true;
        item->setText(qs(stammwert(w, item->column())));
        m_fuellt = false;
        return;
    }
    switch (item->column()) {
    case 0: {
        // Kürzel je Person für die ganze Veranstaltung: 1–3 Zeichen, Großbuchstaben.
        const QString k = item->text().trimmed().toUpper().left(3);
        if (k.isEmpty()) {
            m_fuellt = true;
            item->setText(qs(w.kennung));
            m_fuellt = false;
            return;
        }
        if (k != item->text()) {
            m_fuellt = true;
            item->setText(k);
            m_fuellt = false;
        }
        w.kennung = ss(k);
        break;
    }
    case 1: w.name = text; break;
    case 2: w.verein.name = text; break;
    case 3: w.verein.ltv = text; break;
    case 4: w.verein.nation = text; break;
    case 5:
        // Feld verlassen: Die ESV wird von selbst gefragt, wenn ein Zugang hinterlegt ist.
        if (const std::string neu = ss(item->text().trimmed()); neu != w.verbandsId) {
            w.verbandsId = neu;
            w.ausEsv = false;
            m_fuellt = true;
            sperreEsvSpalten(m_tabelle, item->row(), false);
            m_fuellt = false;
            m_k.geaendert();
            pruefeEsv(w.id);
        }
        return;
    case 8:
        // Wie bei der DTV-ID: Feld verlassen, die WDSF wird von selbst gefragt.
        if (const std::string neu = ss(item->text()); neu != w.wdsfId) {
            w.wdsfId = neu;
            m_k.geaendert();
            m_wdsf->pruefe(w.id);
        }
        return;
    default: return;
    }
    vermerkeWertungsrichterangaben(*m_k.v, vorher, w, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
    zeigeNationssprache(item->row());
    m_k.geaendert();
}

// Prüfung der DTV-ID bei der ESV, sobald sie eingetragen ist: Lizenzen zeigen,
// Stammdaten übernehmen und sperren (docs/anforderungen-dtv.md 1.2.9).
void WertungsrichterSeite::pruefeEsv(int personId)
{
    auto &pool = m_k.v->wertungsrichter;
    const auto finde = [&pool](int id) { return std::find_if(pool.begin(), pool.end(), [id](const Wertungsrichter &x) { return x.id == id; }); };
    const auto p = finde(personId);
    if (p == pool.end())
        return;
    const bool verfallen = !(p->esvLizenzen == EsvLizenzstand{});
    p->esvLizenzen = {}; // gehörte zur alten DTV-ID
    if (verfallen)
        m_k.geaendert();
    zeigeEsvStand(static_cast<int>(p - pool.begin()));
    m_esvMeldung->hide();
    const QString dtvId = qs(p->verbandsId);
    const bool fragt = m_esv->pruefe(dtvId, esvLizenzjahr(*m_k.v), [this, personId, dtvId, finde](const EsvIdPruefer::Ergebnis &e) {
        auto &pool = m_k.v->wertungsrichter;
        const auto p = finde(personId);
        if (p == pool.end() || qs(p->verbandsId) != dtvId)
            return; // inzwischen entfernt oder die ID geändert
        const int z = static_cast<int>(p - pool.begin());
        const Wertungsrichter vorher = *p;
        const bool neu = e.gefunden && uebernimmEsvStammdaten(*p, e.daten);
        vermerkeWertungsrichterangaben(*m_k.v, vorher, *p, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
        const bool gemerkt = e.merke(p->esvLizenzen);
        if (z < m_tabelle->rowCount()) {
            m_fuellt = true;
            const QList<QPair<int, std::string>> felder{{1, p->name}, {2, p->verein.name}, {3, p->verein.ltv}, {4, p->verein.nation}, {8, p->wdsfId}};
            for (const auto &f : felder)
                if (QTableWidgetItem *i = m_tabelle->item(z, f.first); i && i->text() != qs(f.second))
                    i->setText(qs(f.second));
            sperreEsvSpalten(m_tabelle, z, p->ausEsv);
            m_fuellt = false;
            zeigeEsvStand(z);
            zeigeNationssprache(z);
        }
        m_esvMeldung->setText(tr("ESV zu %1 (%2): %3").arg(dtvId, p->name.empty() ? tr("ohne Namen") : qs(p->name), e.text()));
        setzeTextrolle(m_esvMeldung, e.auffaellig() ? Farbrolle::Fehler : Farbrolle::Keine);
        m_esvMeldung->show();
        if (neu || gemerkt)
            m_k.geaendert();
        if (e.gefunden) // mit der MIN aus der ESV gleich weiter zur WDSF
            m_wdsf->pruefe(personId);
    });
    if (fragt) {
        m_esvMeldung->setText(tr("Frage die ESV zu %1 ab …").arg(dtvId));
        setzeTextrolle(m_esvMeldung, Farbrolle::Keine);
        m_esvMeldung->show();
    }
}

void WertungsrichterSeite::zeigeEsvStand(int zeile)
{
    const auto &pool = m_k.v->wertungsrichter;
    QTableWidgetItem *i = m_tabelle->item(zeile, 5);
    if (!i || zeile < 0 || zeile >= static_cast<int>(pool.size()))
        return;
    const EsvLizenzstand &stand = pool[static_cast<size_t>(zeile)].esvLizenzen;
    const QString text = esvLizenztext(stand);
    const QBrush farbton = esvLizenzAuffaellig(stand) ? QBrush(farbe(Farbrolle::Fehler)) : QBrush();
    const bool vorher = m_fuellt;
    m_fuellt = true;
    i->setToolTip(text.isEmpty() ? QString() : (stand.quelle == kLizenzquelleZwe ? tr("ZWE-Portal: %1") : tr("ESV: %1")).arg(text) + QLatin1Char('\n') + esvLizenzherkunft(stand));
    i->setForeground(farbton);
    if (QTableWidgetItem *l = m_tabelle->item(zeile, 9)) {
        l->setText(text);
        l->setToolTip(pool[static_cast<size_t>(zeile)].verbandsId.empty() && stand.abgerufen.empty() ? QString() : esvLizenzherkunft(stand));
        l->setForeground(farbton);
    }
    m_fuellt = vorher;
}

bool WertungsrichterSeite::esvLaeuft() const { return m_esv->laeuft() || m_abgleich->laeuft(); }

void WertungsrichterSeite::entferne()
{
    const int z = m_tabelle->currentRow();
    auto &pool = m_k.v->wertungsrichter;
    if (z < 0 || z >= static_cast<int>(pool.size()))
        return;
    const Wertungsrichter &w = pool[static_cast<size_t>(z)];
    // Laufende Turniere und gewertete Runden behalten ihr Wertungsgericht, auch gegen das Löschen aus der Liste.
    if (const std::string sperre = wertungsrichterEntfernenGesperrt(*m_k.v, w.id); !sperre.empty()) {
        Systemmeldung::information(this, tr("Wertungsrichter entfernen"), kernText(sperre));
        return;
    }
    QStringList turniere;
    for (int i = 0; i < static_cast<int>(m_k.v->turniere.size()); ++i) {
        const Turnier &t = m_k.v->turniere[static_cast<size_t>(i)];
        if (std::count(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), w.id)) {
            turniere << anzeigeTitel(t, i);
        }
    }
    QString frage = tr("„%1“ aus der Liste der Veranstaltung entfernen?").arg(qs(w.name));
    if (!turniere.isEmpty())
        frage += QLatin1Char('\n') + tr("Zugeteilt in: %1.").arg(turniere.join(QStringLiteral(", ")));
    if (Systemmeldung::question(this, tr("Wertungsrichter entfernen"), frage) != QMessageBox::Yes)
        return;
    entferneWertungsrichter(*m_k.v, w.id);
    zeige(-1);
    m_k.geaendert();
}

// ---------------------------------------------------------------------------
// Turnierleitung / Offizielle
// ---------------------------------------------------------------------------

OffizielleSeite::OffizielleSeite(Kontext &k, QWidget *eltern)
    : Seite(k, eltern)
{
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(ueberschrift(tr("Turnierleitung und Offizielle")));
    auto *knoepfe = new QHBoxLayout;
    auto *plus = knopf(tr("Person hinzufügen"), this);
    auto *minus = knopf(tr("Entfernen"), this);
    knoepfe->addWidget(plus);
    knoepfe->addWidget(minus);
    auto *esv = knopf(tr("Lizenzen und Stammdaten aus der ESV …"), this);
    esv->setObjectName(QStringLiteral("esvLizenzen"));
    esv->setToolTip(tr("Vergleicht Lizenzen, Name und Verein jeder Person mit DTV-ID mit der Liste der Lizenzträger der ESV."));
    knoepfe->addWidget(esv);
    connect(esv, &QPushButton::clicked, this, [this] {
        EsvLizenzDialog d(*m_k.v, this);
        d.exec();
        if (d.geaendert()) {
            zeige(-1);
            m_k.geaendert();
            m_wdsf->holeAlle(WdsfLizenzspalte::Umfang::Fehlende, false); // die ESV kann MIN nachgetragen haben
        }
    });
    knoepfe->addStretch();
    layout->addLayout(knoepfe);
    auto *personen = neueTabelle<Personentabelle>(this, {tr("Funktion"), tr("Name"), tr("Verein"), tr("LTV"), tr("Nation"), tr("DTV-ID"), tr("Einsätze"), tr("WDSF-ID"), tr("Lizenzen (ESV)"), tr("Lizenzen (WDSF)")});
    m_tabelle = personen;
    m_tabelle->horizontalHeaderItem(8)->setToolTip(tr("Lizenzen laut ESV beim letzten Abruf. Der Tag des Abrufs steht am Feld."));
    m_tabelle->horizontalHeaderItem(5)->setToolTip(tr("Personen-ID des DTV (ESV), z. B. DE100000001. Mit ihr lassen sich Lizenzen und Stammdaten aus der ESV abrufen."));
    m_tabelle->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tabelle->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    layout->addWidget(m_tabelle, 1);
    m_esvMeldung = new QLabel(this);
    m_esvMeldung->setObjectName(QStringLiteral("esvMeldung"));
    m_esvMeldung->setWordWrap(true);
    m_esvMeldung->hide();
    layout->addWidget(m_esvMeldung);
    m_esv = new EsvIdPruefer(this);
    m_wdsf = new WdsfLizenzspalte(k, false, m_tabelle, 7, 9, m_fuellt, this);
    knoepfe->insertWidget(knoepfe->indexOf(esv) + 1, m_wdsf->knopf());
    layout->addWidget(m_wdsf->meldung());
    layout->addWidget(hinweis(tr("Turnierleiter, Beisitzer, Protokoll, Chairperson und Musik/DJ werden je Turnier im Reiter "
                                 "„Turnierleitung“ aus dieser Liste gewählt."),
                              this));

    connect(m_tabelle, &QTableWidget::itemChanged, this, &OffizielleSeite::zelleGeaendert);
    personen->wdsfSpalte = 7;
    personen->fragtNoch = [this] { return m_esv->laeuft() || m_wdsf->laeuft(); };
    plus->setToolTip(idHinweis());
    connect(plus, &QPushButton::clicked, this, [this, personen] {
        Funktionaer f;
        f.id = naechsteId(m_k.v->funktionaere);
        m_k.v->funktionaere.push_back(f);
        zeige(-1);
        m_k.geaendert();
        personen->beginneNeue(*m_k.v);
    });
    connect(minus, &QPushButton::clicked, this, [this] {
        const int z = m_tabelle->currentRow();
        auto &liste = m_k.v->funktionaere;
        if (z < 0 || z >= static_cast<int>(liste.size()))
            return;
        if (Systemmeldung::question(this, tr("Person entfernen"),
                                  tr("„%1“ entfernen? Ihre Rollen in den Turnieren werden geleert.")
                                      .arg(qs(liste[static_cast<size_t>(z)].name)))
            != QMessageBox::Yes)
            return;
        entferneFunktionaer(*m_k.v, liste[static_cast<size_t>(z)].id);
        zeige(-1);
        m_k.geaendert();
    });
}

void OffizielleSeite::zeige(int)
{
    m_turnier = -1;
    m_fuellt = true;
    const Veranstaltung &v = *m_k.v;
    const Tabellenaufbau aufbau(m_tabelle);
    m_tabelle->setRowCount(static_cast<int>(v.funktionaere.size()));
    for (int z = 0; z < m_tabelle->rowCount(); ++z) {
        const Funktionaer &f = v.funktionaere[static_cast<size_t>(z)];
        m_tabelle->setItem(z, 0, new QTableWidgetItem(qs(f.funktion)));
        m_tabelle->setItem(z, 1, new QTableWidgetItem(qs(f.name)));
        m_tabelle->setItem(z, 2, new QTableWidgetItem(qs(f.verein.name)));
        m_tabelle->setItem(z, 3, new QTableWidgetItem(qs(f.verein.ltv)));
        m_tabelle->setItem(z, 4, new QTableWidgetItem(qs(f.verein.nation)));
        m_tabelle->setItem(z, 5, new QTableWidgetItem(qs(f.verbandsId)));
        int einsaetze = 0;
        for (const Turnier &t : v.turniere) {
            const Rollen &r = t.rollen;
            einsaetze += (r.turnierleiterId == f.id) + (r.chairmanId == f.id);
            for (const std::vector<int> *rolle : {&r.beisitzerIds, &r.protokollIds, &r.musikIds})
                einsaetze += static_cast<int>(std::count(rolle->begin(), rolle->end(), f.id));
        }
        m_tabelle->setItem(z, 6, festesItem(QString::number(einsaetze), Qt::AlignCenter));
        m_tabelle->setItem(z, 7, new QTableWidgetItem(qs(f.wdsfId)));
        m_tabelle->setItem(z, 8, festesItem(QString()));
        m_tabelle->setItem(z, 9, festesItem(QString()));
        zeigeEsvStand(z);
        m_wdsf->zeige(z);
        sperreEsvSpalten(m_tabelle, z, f.ausEsv);
    }
    m_fuellt = false;
}

void OffizielleSeite::zelleGeaendert(QTableWidgetItem *item)
{
    auto &liste = m_k.v->funktionaere;
    if (m_fuellt || item->row() >= static_cast<int>(liste.size()))
        return;
    Funktionaer &f = liste[static_cast<size_t>(item->row())];
    const std::string text = ss(item->text());
    if (f.ausEsv && item->column() >= 1 && item->column() <= 4) {
        m_fuellt = true;
        item->setText(qs(stammwert(f, item->column())));
        m_fuellt = false;
        return;
    }
    switch (item->column()) {
    case 0: f.funktion = text; break;
    case 1: f.name = text; break;
    case 2: f.verein.name = text; break;
    case 3: f.verein.ltv = text; break;
    case 4: f.verein.nation = text; break;
    case 5:
        if (const std::string neu = ss(item->text().trimmed()); neu != f.verbandsId) {
            f.verbandsId = neu;
            f.ausEsv = false;
            m_fuellt = true;
            sperreEsvSpalten(m_tabelle, item->row(), false);
            m_fuellt = false;
            m_k.geaendert();
            pruefeEsv(f.id);
        }
        return;
    case 7:
        if (const std::string neu = ss(item->text()); neu != f.wdsfId) {
            f.wdsfId = neu;
            m_k.geaendert();
            m_wdsf->pruefe(f.id);
        }
        return;
    default: return;
    }
    m_k.geaendert();
}

// Prüfung der DTV-ID bei der ESV, sobald sie eingetragen ist: Lizenzen zeigen,
// Stammdaten übernehmen und sperren (docs/anforderungen-dtv.md 1.2.9).
void OffizielleSeite::pruefeEsv(int personId)
{
    auto &pool = m_k.v->funktionaere;
    const auto finde = [&pool](int id) { return std::find_if(pool.begin(), pool.end(), [id](const Funktionaer &x) { return x.id == id; }); };
    const auto p = finde(personId);
    if (p == pool.end())
        return;
    const bool verfallen = !(p->esvLizenzen == EsvLizenzstand{});
    p->esvLizenzen = {}; // gehörte zur alten DTV-ID
    if (verfallen)
        m_k.geaendert();
    zeigeEsvStand(static_cast<int>(p - pool.begin()));
    m_esvMeldung->hide();
    const QString dtvId = qs(p->verbandsId);
    const bool fragt = m_esv->pruefe(dtvId, esvLizenzjahr(*m_k.v), [this, personId, dtvId, finde](const EsvIdPruefer::Ergebnis &e) {
        auto &pool = m_k.v->funktionaere;
        const auto p = finde(personId);
        if (p == pool.end() || qs(p->verbandsId) != dtvId)
            return; // inzwischen entfernt oder die ID geändert
        const int z = static_cast<int>(p - pool.begin());
        const bool neu = e.gefunden && uebernimmEsvStammdaten(*p, e.daten);
        const bool gemerkt = e.merke(p->esvLizenzen);
        if (z < m_tabelle->rowCount()) {
            m_fuellt = true;
            const QList<QPair<int, std::string>> felder{{1, p->name}, {2, p->verein.name}, {3, p->verein.ltv}, {4, p->verein.nation}, {7, p->wdsfId}};
            for (const auto &f : felder)
                if (QTableWidgetItem *i = m_tabelle->item(z, f.first); i && i->text() != qs(f.second))
                    i->setText(qs(f.second));
            sperreEsvSpalten(m_tabelle, z, p->ausEsv);
            m_fuellt = false;
            zeigeEsvStand(z);
        }
        m_esvMeldung->setText(tr("ESV zu %1 (%2): %3").arg(dtvId, p->name.empty() ? tr("ohne Namen") : qs(p->name), e.text()));
        setzeTextrolle(m_esvMeldung, e.auffaellig() ? Farbrolle::Fehler : Farbrolle::Keine);
        m_esvMeldung->show();
        if (neu || gemerkt)
            m_k.geaendert();
        if (e.gefunden) // mit der MIN aus der ESV gleich weiter zur WDSF
            m_wdsf->pruefe(personId);
    });
    if (fragt) {
        m_esvMeldung->setText(tr("Frage die ESV zu %1 ab …").arg(dtvId));
        setzeTextrolle(m_esvMeldung, Farbrolle::Keine);
        m_esvMeldung->show();
    }
}

void OffizielleSeite::zeigeEsvStand(int zeile)
{
    const auto &pool = m_k.v->funktionaere;
    QTableWidgetItem *i = m_tabelle->item(zeile, 5);
    if (!i || zeile < 0 || zeile >= static_cast<int>(pool.size()))
        return;
    const EsvLizenzstand &stand = pool[static_cast<size_t>(zeile)].esvLizenzen;
    const QString text = esvLizenztext(stand);
    const QBrush farbton = esvLizenzAuffaellig(stand) ? QBrush(farbe(Farbrolle::Fehler)) : QBrush();
    const bool vorher = m_fuellt;
    m_fuellt = true;
    i->setToolTip(text.isEmpty() ? QString() : tr("ESV: %1").arg(text) + QLatin1Char('\n') + esvLizenzherkunft(stand));
    i->setForeground(farbton);
    if (QTableWidgetItem *l = m_tabelle->item(zeile, 8)) {
        l->setText(text);
        l->setToolTip(pool[static_cast<size_t>(zeile)].verbandsId.empty() ? QString() : esvLizenzherkunft(stand));
        l->setForeground(farbton);
    }
    m_fuellt = vorher;
}

bool OffizielleSeite::esvLaeuft() const { return m_esv->laeuft(); }

// ---------------------------------------------------------------------------
// Starter
// ---------------------------------------------------------------------------

StarterSeite::StarterSeite(Kontext &k, QWidget *eltern)
    : Seite(k, eltern)
{
    auto *layout = new QVBoxLayout(this);
    auto *kopf = new Umbruchzeile;
    kopf->addWidget(ueberschrift(tr("Starter der Veranstaltung")));
    kopf->addStretch();
    m_knopfAlle = knopf(tr("Alle Starter"), this);
    m_knopfTurniere = knopf(tr("Nach Turnieren"), this);
    auto *gruppe = new QButtonGroup(this);
    for (QPushButton *b : {m_knopfAlle, m_knopfTurniere}) {
        b->setCheckable(true);
        b->setObjectName(QStringLiteral("umschalter"));
        gruppe->addButton(b);
        kopf->addWidget(b);
    }
    kopf->setSpacing(4);
    m_knopfAlle->setChecked(true);
    kopf->addSpacing(12);
    m_nummernKnopf = knopf(tr("Startnummern vergeben …"), this);
    m_nummernKnopf->setToolTip(tr("Alle gemeldeten Starter neu nummerieren, mit Vorschau. Einheitlich, je Turnier oder je Turniertag "
                                  "stellen Sie unter „Veranstaltung“ ein."));
    connect(m_nummernKnopf, &QPushButton::clicked, this, &StarterSeite::oeffneNummernvergabe);
    kopf->addWidget(m_nummernKnopf);
    auto *nummernDruck = knopf(tr("Startnummern drucken …"), this);
    setzeDrucksymbol(nummernDruck);
    connect(nummernDruck, &QPushButton::clicked, this, [this] {
        if (m_k.drucken)
            m_k.drucken(Liste::Startnummern, nachTurnieren() || m_k.v->startnummernModus == StartnummernModus::JeTurnier
                                                 ? std::max(0, m_turnierWahl->currentIndex())
                                                 : -1);
    });
    kopf->addWidget(nummernDruck);
    layout->addLayout(kopf);
    m_nummernHinweise = new QLabel(this);
    m_nummernHinweise->setWordWrap(true);
    m_nummernHinweise->hide();
    layout->addWidget(m_nummernHinweise);
    m_ansichten = new QStackedWidget(this);
    layout->addWidget(m_ansichten, 1);
    auto *split = new QSplitter(m_ansichten);
    split->setChildrenCollapsible(false);
    m_ansichten->addWidget(split);

    // Ansicht „nach Turnieren“
    auto *proTurnier = new QWidget(m_ansichten);
    auto *pl = new QVBoxLayout(proTurnier);
    pl->setContentsMargins(0, 4, 0, 0);
    auto *wahl = new QHBoxLayout;
    wahl->addWidget(new QLabel(tr("Turnier"), proTurnier));
    m_turnierWahl = new QComboBox(proTurnier);
    m_turnierWahl->setMinimumWidth(360);
    m_turnierWahl->setMaxVisibleItems(25);
    wahl->addWidget(m_turnierWahl);
    wahl->addStretch();
    pl->addLayout(wahl);
    m_startliste = new StartlisteSeite(k, proTurnier);
    m_startliste->setzeEingebettet();
    m_startliste->beiAenderung = [this] { zeigeNummernHinweise(); };
    pl->addWidget(m_startliste, 1);
    m_ansichten->addWidget(proTurnier);
    connect(m_knopfAlle, &QPushButton::clicked, this, &StarterSeite::zeigeAlle);
    connect(m_knopfTurniere, &QPushButton::clicked, this,
            [this] { zeigeNachTurnieren(std::max(0, m_turnierWahl->currentIndex())); });
    connect(m_turnierWahl, &QComboBox::activated, this, [this](int i) { m_startliste->zeige(i); });

    // Links: Liste mit Suche
    auto *links = new QWidget(split);
    auto *ll = new QVBoxLayout(links);
    ll->setContentsMargins(0, 0, 8, 0);
    m_filterleiste = new QWidget(links);
    auto *fl = new QVBoxLayout(m_filterleiste);
    fl->setContentsMargins(0, 0, 0, 0);
    auto *arten = new Umbruchzeile; // bricht um, statt das Hauptfenster breiter als kleine Bildschirme zu machen
    arten->setSpacing(4);
    m_artFilter = new QButtonGroup(this);
    for (int i = 0; i < 4; ++i) { // Beschriftung mit Anzahl: zaehleArten()
        auto *b = knopf(QString(), m_filterleiste);
        b->setCheckable(true);
        b->setObjectName(QStringLiteral("umschalter"));
        m_artFilter->addButton(b, i);
        arten->addWidget(b);
    }
    m_artFilter->button(0)->setChecked(true);
    arten->addStretch();
    fl->addLayout(arten);
    auto *filter = new QHBoxLayout;
    m_suche = new QLineEdit(m_filterleiste);
    m_suche->setPlaceholderText(tr("Suchen nach Name, Verein oder Nummer"));
    m_suche->setClearButtonEnabled(true);
    m_suche->setMinimumWidth(fontMetrics().averageCharWidth() * 20); // ein Name bleibt lesbar
    m_disziplin = new QComboBox(m_filterleiste);
    m_disziplin->setToolTip(tr("Nur Starter zeigen, die in einem Turnier dieser Disziplin gemeldet sind"));
    m_disziplin->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    filter->addWidget(m_suche, 1);
    filter->addWidget(m_disziplin);
    fl->addLayout(filter);
    ll->addWidget(m_filterleiste);
    m_liste = neueTabelle(links, {tr("Nr."), tr("Name"), tr("Verein"), tr("Turniere")});
    m_liste->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_liste->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_liste->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_liste->setSelectionMode(QAbstractItemView::SingleSelection);
    m_liste->setSortingEnabled(false);
    ll->addWidget(m_liste, 1);
    auto *knoepfe = new Umbruchzeile;
    auto *plus = knopf(tr("Neuer Starter"), links);
    auto *minus = knopf(tr("Löschen …"), links);
    knoepfe->addWidget(plus);
    knoepfe->addWidget(minus);
    m_sperren = knopf(tr("Vorläufig sperren …"), links);
    m_sperren->setObjectName(QStringLiteral("starterSperren"));
    m_sperren->setToolTip(tr("Der Starter ist nirgends mehr öffentlich zu sehen und tanzt nicht weiter. Nichts wird gelöscht; "
                             "die Sperre lässt sich jederzeit aufheben."));
    knoepfe->addWidget(m_sperren);
    knoepfe->addStretch();
    m_zaehler = new QLabel(links);
    knoepfe->addWidget(m_zaehler);
    ll->addLayout(knoepfe);

    // Rechts: Angaben und Teilnahme
    m_detail = new QWidget(split);
    auto *rl = new QVBoxLayout(m_detail);
    rl->setContentsMargins(8, 0, 0, 0);
    auto *form = m_formular = new QFormLayout;
    form->setLabelAlignment(Qt::AlignRight);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_art = new QComboBox(m_detail);
    m_art->addItems({tr("Paar"), tr("Einzel / Solo"), tr("Team / Formation")});
    form->addRow(tr("Art"), m_art);
    auto feld = [this](const QString &platzhalter) {
        auto *e = new QLineEdit(m_detail);
        e->setPlaceholderText(platzhalter);
        connect(e, &QLineEdit::textEdited, this, &StarterSeite::detailGeaendert);
        return e;
    };
    auto personZeile = [&](QLineEdit *&vor, QLineEdit *&nach, QLineEdit *&dtv, QLineEdit *&wdsf) {
        vor = feld(tr("Vorname"));
        nach = feld(tr("Nachname"));
        dtv = feld(tr("DTV-ID"));
        wdsf = feld(tr("WDSF-ID"));
        auto *z = new QGridLayout;
        z->addWidget(vor, 0, 0);
        z->addWidget(nach, 0, 1);
        z->addWidget(dtv, 1, 0);
        z->addWidget(wdsf, 1, 1);
        // In niedrigen Fenstern sonst auf dem Mac gestaucht, der Text wird abgeschnitten.
        for (QLineEdit *e : {vor, nach, dtv, wdsf})
            e->setMinimumHeight(std::max(e->minimumHeight(), e->sizeHint().height()));
        return z;
    };
    m_beschriftungPartner = new QLabel(tr("Partner"), m_detail);
    m_beschriftungPartnerin = new QLabel(tr("Partnerin"), m_detail);
    m_zeilePartner = personZeile(m_herrVor, m_herrNach, m_herrDtv, m_herrWdsf);
    m_zeilePartnerin = personZeile(m_dameVor, m_dameNach, m_dameDtv, m_dameWdsf);
    form->addRow(m_beschriftungPartner, m_zeilePartner);
    form->addRow(m_beschriftungPartnerin, m_zeilePartnerin);
    m_team = feld(tr("Name des Teams / der Formation"));
    form->addRow(tr("Teamname"), m_team);
    m_kurzname = feld(tr("optional, für schmale Felder"));
    m_kurzname->setToolTip(tr("Steht in der Videoausgabe und in schmalen Tabellen der Webseiten, wenn der volle Name nicht passt. "
                              "Leer: Das Programm kürzt selbst. Druck, Urkunden und TV-Export zeigen immer den vollen Namen."));
    form->addRow(tr("Kurzname"), m_kurzname);
    m_musik = feld(tr("erscheint in der Videoausgabe"));
    form->addRow(tr("Musikthema"), m_musik);
    m_trainer = feld(tr("erscheint in der Videoausgabe"));
    form->addRow(tr("Trainer/in"), m_trainer);
    m_verein = feld(tr("Verein"));
    m_ltv = feld(tr("LTV"));
    m_nation = feld(tr("Nation"));
    m_ltv->setMaximumWidth(80);
    m_nation->setMaximumWidth(70);
    auto *verein = new QHBoxLayout;
    verein->addWidget(m_verein, 1);
    verein->addWidget(m_ltv);
    verein->addWidget(m_nation);
    form->addRow(tr("Verein"), verein);
    m_paarId = feld(tr("optional"));
    m_beschriftungId = new QLabel(tr("Paar-ID"), m_detail);
    form->addRow(m_beschriftungId, m_paarId);
    m_wdsfKennung = feld(tr("z. B. rls-12345, optional"));
    m_wdsfKennung->setToolTip(tr("Kennung des Paares oder Teams bei der WDSF; kommt mit der Startliste der WDSF."));
    form->addRow(tr("WDSF-Kennung"), m_wdsfKennung);
    m_equality = new QCheckBox(tr("Equality-Paar (DVET-Zulassung)"), m_detail);
    m_equality->setToolTip(tr("Gleichgeschlechtliches oder geschlechtsunabhängiges Paar mit DVET-Zulassung (Pilot, TSO Anhang 8): "
                              "startet ohne Aufstiegswertung; Startberechtigung je Turnier wird als Hinweis geprüft."));
    connect(m_equality, &QCheckBox::toggled, this, &StarterSeite::detailGeaendert);
    form->addRow(QString(), m_equality);
    m_nummer = new QSpinBox(m_detail);
    m_nummer->setRange(0, 99999);
    m_nummer->setSpecialValueText(tr("keine"));
    m_nummer->setKeyboardTracking(false);
    m_nummerHinweis = new QLabel(m_detail);
    m_nummerHinweis->setObjectName(QStringLiteral("hinweis"));
    m_nummerHinweis->setWordWrap(true);
    auto *nummer = new QHBoxLayout;
    nummer->addWidget(m_nummer);
    nummer->addWidget(m_nummerHinweis, 1);
    form->addRow(tr("Startnummer"), nummer);
    rl->addLayout(form);
    m_wdsf = new WdsfMinPruefer(this);
    m_wdsfMeldung = new QLabel(m_detail);
    m_wdsfMeldung->setObjectName(QStringLiteral("wdsfMeldung"));
    m_wdsfMeldung->setWordWrap(true);
    m_wdsfMeldung->hide();
    rl->addWidget(m_wdsfMeldung);
    connect(m_herrWdsf, &QLineEdit::editingFinished, this, [this] { pruefeWdsf(false); });
    connect(m_dameWdsf, &QLineEdit::editingFinished, this, [this] { pruefeWdsf(true); });
    m_esvHinweis = hinweis(tr("Stammdaten aus der ESV: Namen, DTV-ID, Verein und ID sind hier nicht änderbar."), m_detail);
    rl->addWidget(m_esvHinweis);
    connect(m_art, &QComboBox::activated, this, &StarterSeite::detailGeaendert);
    connect(m_nummer, &QSpinBox::valueChanged, this, &StarterSeite::nummerGeaendert);

    rl->addSpacing(8);
    rl->addWidget(new QLabel(tr("<b>Teilnahme an den Turnieren</b>"), m_detail));
    m_teilnahme = new QListWidget(m_detail);
    connect(m_teilnahme, &QListWidget::itemChanged, this, &StarterSeite::teilnahmeGeaendert);
    rl->addWidget(m_teilnahme, 1);
    rl->addWidget(hinweis(tr("Ankreuzen meldet den Starter zum Turnier und vergibt die Startnummer. "
                             "Nachmeldungen nach Turnierbeginn sind möglich, aber regelabhängig."),
                          m_detail));
    m_zulassungHinweis = new QLabel(m_detail);
    m_zulassungHinweis->setObjectName(QStringLiteral("warnung"));
    m_zulassungHinweis->setWordWrap(true);
    m_zulassungHinweis->setVisible(false);
    rl->addWidget(m_zulassungHinweis);
    m_buchLoeschen = new QPushButton(tr("Startbuchstand löschen"), m_detail);
    m_buchLoeschen->setObjectName(QStringLiteral("startbuchLoeschen"));
    m_buchLoeschen->setToolTip(tr("Klasse, Punkte und Platzierungen aus dem Check-in verwerfen, etwa nach einem Partnerwechsel"));
    m_buchLoeschen->setVisible(false);
    rl->addWidget(m_buchLoeschen, 0, Qt::AlignLeft);
    connect(m_buchLoeschen, &QPushButton::clicked, this, [this] {
        Starter *s = starter();
        if (!s)
            return;
        std::erase_if(s->startbuch, [&](const Startbuchstand &b) { return mitStartbuchregel(*m_k.v, b); });
        zeigeZulassung(s);
        m_k.geaendert();
    });
    split->addWidget(rollbar(m_detail)); // mehrere Nummernkonflikte brauchen mehr Höhe als das Fenster
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);

    connect(m_suche, &QLineEdit::textChanged, this, &StarterSeite::filtere);
    connect(m_artFilter, &QButtonGroup::idClicked, this, &StarterSeite::filterGewaehlt);
    connect(m_disziplin, &QComboBox::activated, this, &StarterSeite::filterGewaehlt);
    connect(m_liste, &QTableWidget::itemSelectionChanged, this, [this] {
        if (m_fuellt)
            return;
        const int z = m_liste->currentRow();
        m_starter = z >= 0 && m_liste->item(z, 0) ? m_liste->item(z, 0)->data(Qt::UserRole).toInt() : 0;
        zeigeDetail();
    });
    connect(plus, &QPushButton::clicked, this, [this] {
        neuerStarter();
        (starter()->art == StarterArt::Team ? m_team : m_herrVor)->setFocus();
    });
    connect(minus, &QPushButton::clicked, this, &StarterSeite::loesche);
    connect(&Expertenmodus::instanz(), &Expertenmodus::geaendert, this, [this] { zeigeSperrknopf(); });
    connect(m_sperren, &QPushButton::clicked, this, [this] {
        if (m_starter > 0 && schalteSperre(this, m_k, m_starter))
            zeige(-1);
    });
}

void StarterSeite::zeigeSperrknopf()
{
    const Starter *s = starter();
    // Ohne Expertenmodus nur das Aufheben; sichtbar, sobald irgendein Starter gesperrt ist.
    const bool sperren = expertenmodus();
    m_sperren->setVisible(sperren || std::any_of(m_k.v->starter.begin(), m_k.v->starter.end(), [](const Starter &x) { return x.gesperrt; }));
    m_sperren->setEnabled(s && (sperren || s->gesperrt));
    m_sperren->setText((s ? s->gesperrt : !sperren) ? tr("Sperre aufheben …") : tr("Vorläufig sperren …"));
}

Starter *StarterSeite::starter() const
{
    return findeStarter(*m_k.v, m_starter);
}

void StarterSeite::zeige(int)
{
    m_turnier = -1;
    fuelleListe();
    if (!starter())
        waehleSichtbaren();
    zeigeDetail();
    fuelleTurnierWahl();
    if (nachTurnieren())
        m_startliste->zeige(m_turnierWahl->currentIndex());
    zeigeNummernHinweise();
}

// Rückmeldung der letzten Vergabe und was an den Nummern nicht stimmt.
void StarterSeite::zeigeNummernHinweise(const QString &meldung)
{
    QStringList zeilen = nummernHinweise(*m_k.v);
    const qsizetype alle = zeilen.size();
    const bool warnung = alle > 0;
    if (alle > 3) {
        zeilen = zeilen.mid(0, 3);
        zeilen << tr("… und %1 weitere; siehe „Nach Turnieren“.").arg(alle - 3);
    }
    if (!meldung.isEmpty())
        zeilen.prepend(meldung);
    m_nummernHinweise->setObjectName(warnung ? QStringLiteral("warnung") : QStringLiteral("hinweis"));
    m_nummernHinweise->style()->unpolish(m_nummernHinweise);
    m_nummernHinweise->style()->polish(m_nummernHinweise);
    m_nummernHinweise->setText(zeilen.join(QLatin1Char('\n')));
    m_nummernHinweise->setVisible(!zeilen.isEmpty());
}

QString StarterSeite::nummernvergabeGesperrt() const
{
    if (const QString grund = m_k.starterGesperrt ? m_k.starterGesperrt() : QString(); !grund.isEmpty())
        return grund;
    if (m_k.turnierBearbeitetVon)
        for (int i = 0; i < static_cast<int>(m_k.v->turniere.size()); ++i) {
            const Turnier &t = m_k.v->turniere[static_cast<size_t>(i)];
            if (const QString wer = m_k.turnierBearbeitetVon(t.id); !wer.isEmpty())
                return tr("„%1“ wird gerade an %2 bearbeitet. Bitte dort die Seite verlassen und "
                    "hier noch einmal versuchen.").arg(anzeigeTitel(t, i), wer);
        }
    return {};
}

void StarterSeite::oeffneNummernvergabe()
{
    if (const QString grund = nummernvergabeGesperrt(); !grund.isEmpty()) {
        Systemmeldung::information(this, tr("Startnummern vergeben"), grund);
        return;
    }
    const bool sichern = m_k.kannSichern && m_k.sichereVorErsetzen && m_k.kannSichern();
    StartnummernvergabeDialog d(*m_k.v,
                                sichern ? sicherungVorErsetzenText(m_k) + QLatin1Char(' ')
                                              + tr("Das Wiederherstellen setzt die ganze Veranstaltung auf diesen Stand zurück, auch "
                                                   "alles, was danach eingegeben wurde.")
                                        : tr("Eine automatische Sicherung ist nicht möglich (Veranstaltung noch nicht gespeichert oder "
                                             "Sicherung ausgeschaltet); die bisherigen Nummern lassen sich dann nicht zurückholen."),
                                this);
    if (d.exec() != QDialog::Accepted)
        return;
    // Solange der Dialog offen war, können andere Rechner Einstellungen oder Meldungen geändert haben.
    if (StartnummernvergabeDialog jetzt(*m_k.v, QString(), this); jetzt.inhalt() != d.inhalt()) {
        Systemmeldung::information(this, tr("Startnummern vergeben"),
                                   tr("Einstellungen oder Meldungen haben sich inzwischen geändert. Es wurde nichts vergeben; bitte die "
                                      "Vorschau noch einmal prüfen."));
        oeffneNummernvergabe();
        return;
    }
    if (QString fehler; !vergebeNummern(&fehler))
        Systemmeldung::warning(this, tr("Startnummern vergeben"), fehler);
}

bool StarterSeite::vergebeNummern(QString *fehler)
{
    const auto fehlt = [&](const QString &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    // Während der Dialog offen war, kann ein anderer Rechner ein Turnier geöffnet haben.
    if (const QString grund = nummernvergabeGesperrt(); !grund.isEmpty())
        return fehlt(grund);
    if (m_k.kannSichern && m_k.sichereVorErsetzen && m_k.kannSichern())
        if (QString grund; !m_k.sichereVorErsetzen(&grund))
            return fehlt(tr("Die Sicherung vor dem Vergeben ist fehlgeschlagen; die Nummern bleiben unverändert.\n\n%1").arg(grund));
    const Nummernvergabe e = vergebeStartnummern(*m_k.v);
    if (!e.fehler.empty())
        return fehlt(kernText(e.fehler));
    int alle = 0, behalten = 0;
    for (const Nummernkreisergebnis &k : e.kreise) {
        alle += k.wdsf.anzahl + k.uebrige.anzahl;
        behalten += k.behalten;
    }
    zeige(-1);
    zeigeNummernHinweise(tr("Startnummern vergeben: %1 neu, %2 behalten.").arg(alle - behalten).arg(behalten));
    m_k.geaendert();
    if (m_k.verteile) // bevor ein Arbeitsplatz eine Startliste mit alten Nummern öffnet
        m_k.verteile();
    return true;
}

void StarterSeite::fuelleTurnierWahl()
{
    const int vorher = m_turnierWahl->currentIndex();
    const QSignalBlocker b(m_turnierWahl);
    m_turnierWahl->clear();
    for (int i = 0; i < static_cast<int>(m_k.v->turniere.size()); ++i) {
        const Turnier &t = m_k.v->turniere[static_cast<size_t>(i)];
        m_turnierWahl->addItem(tr("%1  (%2 gemeldet)").arg(anzeigeTitel(t, i)).arg(t.meldungen.size()));
    }
    m_turnierWahl->setCurrentIndex(std::clamp(vorher, 0, m_turnierWahl->count() - 1));
    m_knopfTurniere->setEnabled(m_turnierWahl->count() > 0);
}

bool StarterSeite::nachTurnieren() const
{
    return m_ansichten->currentIndex() == 1;
}

void StarterSeite::zeigeAlle()
{
    m_knopfAlle->setChecked(true);
    m_ansichten->setCurrentIndex(0);
    fuelleListe();
    zeigeDetail();
}

void StarterSeite::zeigeNachTurnieren(int turnier)
{
    fuelleTurnierWahl();
    if (m_turnierWahl->count() == 0) {
        zeigeAlle();
        return;
    }
    m_turnierWahl->setCurrentIndex(std::clamp(turnier, 0, m_turnierWahl->count() - 1));
    m_knopfTurniere->setChecked(true);
    m_ansichten->setCurrentIndex(1);
    m_startliste->zeige(m_turnierWahl->currentIndex());
}

int StarterSeite::neuerStarter()
{
    Starter s;
    s.id = naechsteId(m_k.v->starter);
    if (artFilter() >= 0) // unter „Formationen“ entsteht eine Formation
        s.art = static_cast<StarterArt>(artFilter());
    m_k.v->starter.push_back(s);
    m_starter = s.id;
    m_suche->clear();
    m_disziplin->setCurrentIndex(0); // noch nirgends gemeldet
    fuelleListe();
    zeigeDetail();
    m_k.geaendert();
    return s.id;
}

void StarterSeite::waehleStarter(int id)
{
    m_starter = id;
    fuelleListe();
    if (const int z = m_liste->currentRow(); z >= 0 && m_liste->isRowHidden(z)) {
        filterAufheben();
        m_liste->scrollToItem(m_liste->item(z, 0));
    }
    zeigeDetail();
}

namespace {
// Name in der Starterliste mit Kennzeichen: Equality-Paar (TSO 2027 Anhang 8),
// Doppelstarter (TSO F I 5.3, eigene Einstufung laut Startbuch).
QString listenName(const Veranstaltung &v, const Starter &s)
{
    QString n = paarName(s);
    if (istEquality(s))
        n += QStringLiteral(" (%1)").arg(QLatin1String(kEqualityKennzeichen));
    if (istDoppelstarter(v, s))
        n += QCoreApplication::translate("tz::StarterSeite", " (Doppelstart)");
    return n;
}

const QString kOhneMeldung = QStringLiteral("-");

// Disziplin eines Turniers, z. B. „Latein“ oder „Formation Latein“; „Einzel“ ist in den
// Regelwerken die gewöhnliche Wettbewerbsart der Paare und bleibt deshalb weg.
QString disziplin(const Turnier &t)
{
    QStringList teile;
    if (!t.wettbewerbsart.empty() && t.wettbewerbsart != "Einzel")
        teile << anzeigeWettbewerbsart(t.wettbewerbsart);
    if (!t.turnierart.empty())
        teile << qs(t.turnierart);
    return teile.join(u' ');
}

// Starter der gewählten Disziplin; `schluessel` = kOhneMeldung: in keinem Turnier gemeldet.
std::set<int> starterDerDisziplin(const Veranstaltung &v, const QString &schluessel)
{
    std::set<int> gemeldet;
    for (const Turnier &t : v.turniere)
        if (schluessel == kOhneMeldung || disziplin(t) == schluessel)
            for (const Meldung &m : t.meldungen)
                gemeldet.insert(m.starterId);
    if (schluessel != kOhneMeldung)
        return gemeldet;
    std::set<int> ohne;
    for (const Starter &s : v.starter)
        if (!gemeldet.contains(s.id))
            ohne.insert(s.id);
    return ohne;
}
} // namespace

int StarterSeite::artFilter() const
{
    return m_artFilter->checkedId() - 1;
}

QPushButton *StarterSeite::artKnopf(int art) const
{
    return qobject_cast<QPushButton *>(m_artFilter->button(art + 1));
}

// Disziplinen der angelegten Turniere, je mit der Zahl der gemeldeten Starter. Gibt es
// nichts zu unterscheiden, bleibt die Auswahl verborgen.
void StarterSeite::fuelleDisziplinen()
{
    const Veranstaltung &v = *m_k.v;
    const QString vorher = m_disziplin->currentData().toString();
    QStringList paare, uebrige;
    for (const Turnier &t : v.turniere) {
        const QString d = disziplin(t);
        QStringList &ziel = t.wettbewerbsart.empty() || t.wettbewerbsart == "Einzel" ? paare : uebrige;
        if (!d.isEmpty() && !paare.contains(d) && !uebrige.contains(d))
            ziel << d;
    }
    const QSignalBlocker b(m_disziplin);
    m_disziplin->clear();
    m_disziplin->addItem(tr("Alle Disziplinen"));
    for (const QString &d : paare + uebrige)
        m_disziplin->addItem(QStringLiteral("%1 (%2)").arg(anzeigeBezeichnung(d)).arg(starterDerDisziplin(v, d).size()), d);
    if (const auto ohne = starterDerDisziplin(v, kOhneMeldung).size(); ohne > 0 && ohne < v.starter.size())
        m_disziplin->addItem(tr("Ohne Meldung (%1)").arg(ohne), kOhneMeldung);
    m_disziplin->setCurrentIndex(vorher.isEmpty() ? 0 : std::max(0, m_disziplin->findData(vorher)));
    m_disziplin->setVisible(m_disziplin->count() > 2);
    if (m_disziplin->count() <= 2)
        m_disziplin->setCurrentIndex(0); // nie nach etwas Unsichtbarem filtern
}

// Anzahl je Art in der gewählten Disziplin, unabhängig von der Suche.
void StarterSeite::zaehleArten()
{
    const QString d = m_disziplin->currentData().toString();
    const std::set<int> erlaubt = d.isEmpty() ? std::set<int>() : starterDerDisziplin(*m_k.v, d);
    std::array<int, 4> n{};
    for (const Starter &s : m_k.v->starter)
        if (d.isEmpty() || erlaubt.contains(s.id)) {
            ++n[0];
            ++n[static_cast<size_t>(s.art) + 1];
        }
    const QString namen[] = {tr("Alle"), tr("Paare"), tr("Einzel/Solo"), tr("Formationen/Teams")};
    for (int i = 0; i < 4; ++i)
        m_artFilter->button(i)->setText(QStringLiteral("%1 (%2)").arg(namen[i]).arg(n[static_cast<size_t>(i)]));
}

void StarterSeite::filterAufheben()
{
    const QSignalBlocker b(m_suche);
    m_suche->clear();
    m_artFilter->button(0)->setChecked(true);
    m_disziplin->setCurrentIndex(0);
    filtere();
}

void StarterSeite::filterGewaehlt()
{
    filtere();
    // Sonst ließe sich rechts ein Starter ändern oder löschen, den die Liste nicht zeigt.
    const int z = m_liste->currentRow();
    if (z < 0 || m_liste->isRowHidden(z)) {
        waehleSichtbaren();
        zeigeDetail();
    }
}

// Erster sichtbarer Starter; ohne Treffer keiner.
void StarterSeite::waehleSichtbaren()
{
    const QSignalBlocker b(m_liste);
    m_starter = 0;
    m_liste->setCurrentItem(nullptr);
    m_liste->clearSelection();
    for (int z = 0; z < m_liste->rowCount() && !m_starter; ++z)
        if (!m_liste->isRowHidden(z)) {
            m_starter = m_liste->item(z, 0)->data(Qt::UserRole).toInt();
            m_liste->selectRow(z);
            m_liste->scrollToItem(m_liste->item(z, 0));
        }
}

void StarterSeite::fuelleListe()
{
    m_fuellt = true;
    const Veranstaltung &v = *m_k.v;
    // Mindestens Platz für vier Ziffern; auf dem Mac waren schon dreistellige Nummern abgeschnitten („1…“).
    // Beide Schriften, weil Listen dort eine kleinere haben können als die übrige Oberfläche.
    const QString vierstellig = QStringLiteral("0000");
    const int ziffern = std::max(m_liste->fontMetrics().horizontalAdvance(vierstellig),
                                 QFontMetrics(QApplication::font()).horizontalAdvance(vierstellig));
    m_liste->horizontalHeaderItem(0)->setSizeHint(QSize(ziffern + 16, 0));
    const Tabellenaufbau aufbau(m_liste);
    m_liste->setRowCount(static_cast<int>(v.starter.size()));
    int auswahl = -1;
    for (int z = 0; z < m_liste->rowCount(); ++z) {
        const Starter &s = v.starter[static_cast<size_t>(z)];
        int turniere = 0;
        // Je Turnier oder Turniertag kann er mehrere haben: alle zeigen, sonst findet ihn die Suche nicht.
        QStringList nummern;
        const auto dazu = [&](int n) {
            if (n > 0 && !nummern.contains(QString::number(n)))
                nummern << QString::number(n);
        };
        if (v.startnummernModus == StartnummernModus::Einheitlich)
            dazu(s.globaleNummer);
        for (const Turnier &t : v.turniere)
            if (const Meldung *m = meldungVon(t, s.id)) {
                ++turniere;
                dazu(m->startnummer);
            }
        auto *nr = festesItem(nummern.join(QStringLiteral(", ")), Qt::AlignRight | Qt::AlignVCenter);
        nr->setData(Qt::UserRole, s.id);
        m_liste->setItem(z, 0, nr);
        auto *name = festesItem(s.gesperrt ? tr("%1 (gesperrt)").arg(listenName(v, s)) : listenName(v, s));
        if (s.gesperrt) {
            name->setIcon(style()->standardIcon(QStyle::SP_MessageBoxWarning));
            name->setToolTip(tr("Vorläufig gesperrt: öffentlich nicht zu sehen, tanzt nicht weiter."));
        }
        m_liste->setItem(z, 1, name);
        QString verein = qs(s.verein.name);
        const std::string &land = s.verein.ltv.empty() ? s.verein.nation : s.verein.ltv;
        if (!land.empty())
            verein += QStringLiteral(" (%1)").arg(qs(land));
        m_liste->setItem(z, 2, festesItem(verein));
        m_liste->setItem(z, 3, festesItem(QString::number(turniere), Qt::AlignCenter));
        if (s.id == m_starter)
            auswahl = z;
    }
    if (auswahl >= 0)
        m_liste->selectRow(auswahl);
    m_fuellt = false;
    fuelleDisziplinen();
    filtere();
}

void StarterSeite::filtere()
{
    const QString text = m_suche->text().trimmed();
    const int art = artFilter();
    const QString d = m_disziplin->currentData().toString();
    const std::set<int> erlaubt = d.isEmpty() ? std::set<int>() : starterDerDisziplin(*m_k.v, d);
    zaehleArten();
    int sichtbar = 0;
    for (int z = 0; z < m_liste->rowCount(); ++z) {
        const Starter *s = findeStarter(*m_k.v, m_liste->item(z, 0)->data(Qt::UserRole).toInt());
        bool zeigen = s && (art < 0 || static_cast<int>(s->art) == art) && (d.isEmpty() || erlaubt.contains(s->id));
        if (zeigen && !text.isEmpty())
            zeigen = m_liste->item(z, 0)->text() == text
                     || m_liste->item(z, 1)->text().contains(text, Qt::CaseInsensitive)
                     || m_liste->item(z, 2)->text().contains(text, Qt::CaseInsensitive);
        m_liste->setRowHidden(z, !zeigen);
        sichtbar += zeigen ? 1 : 0;
    }
    m_zaehler->setText(sichtbar == m_liste->rowCount()
                           ? tr("%1 Starter").arg(m_liste->rowCount())
                           : tr("%1 von %2 Startern").arg(sichtbar).arg(m_liste->rowCount()));
}

bool StarterSeite::wdsfLaeuft() const { return m_wdsf->laeuft(); }

// MIN eingetragen und Feld verlassen: Lizenz bei der WDSF nachsehen, wie auf den
// Seiten Wertungsrichter und Turnierleitung. Leere Namen werden ergänzt.
void StarterSeite::pruefeWdsf(bool partnerin)
{
    QLineEdit *feld = partnerin ? m_dameWdsf : m_herrWdsf;
    if (m_fuellt || !starter() || !feld->isModified())
        return; // nur verlassen, nichts geändert
    feld->setModified(false);
    m_wdsfMeldung->hide();
    const int id = m_starter, min = feld->text().trimmed().toInt();
    const bool fragt = m_wdsf->pruefe(min, false, [this, partnerin, feld, id, min](const WdsfMinPruefer::Ergebnis &e) {
        if (!starter() || m_starter != id || feld->text().trimmed().toInt() != min)
            return; // inzwischen ein anderer Starter oder eine andere MIN
        QLineEdit *vor = partnerin ? m_dameVor : m_herrVor, *nach = partnerin ? m_dameNach : m_herrNach;
        if (e.gefunden && !vor->isReadOnly() && vor->text().trimmed().isEmpty() && nach->text().trimmed().isEmpty()) {
            vor->setText(e.daten.vorname);
            nach->setText(e.daten.nachname);
            detailGeaendert();
        }
        const QDate tag = wdsfLizenztag(*m_k.v);
        const QString unser = (vor->text() + QLatin1Char(' ') + nach->text()).simplified(), name = e.gefunden ? e.daten.name : unser;
        QString text = tr("WDSF zu %1 (%2): %3").arg(min).arg(name.isEmpty() ? tr("ohne Namen") : name, e.text(tag));
        const bool andere = e.gefunden && !wdsfNamePasst(e.daten, unser);
        if (andere)
            text += QLatin1Char(' ') + tr("Achtung: Hier eingetragen ist „%1“.").arg(unser);
        m_wdsfMeldung->setText(text);
        m_wdsfMeldung->setToolTip(wdsfLizenzherkunft(e.stand));
        setzeTextrolle(m_wdsfMeldung, andere || e.stand.abgerufen.empty() || wdsfLizenzAuffaellig(e.stand, tag) ? Farbrolle::Fehler : Farbrolle::Keine);
        m_wdsfMeldung->show();
    });
    if (fragt) {
        m_wdsfMeldung->setText(tr("Frage die WDSF zu %1 ab …").arg(min));
        setzeTextrolle(m_wdsfMeldung, Farbrolle::Keine);
        m_wdsfMeldung->show();
    }
}

void StarterSeite::zeigeDetail()
{
    m_wdsfMeldung->hide();
    const Starter *s = starter();
    m_detail->setEnabled(s != nullptr);
    zeigeSperrknopf();
    m_fuellt = true;
    const Starter leer;
    const Starter &x = s ? *s : leer;
    m_art->setCurrentIndex(static_cast<int>(x.art));
    const std::pair<QLineEdit *, std::string> felder[] = {
        {m_herrVor, x.partner.vorname}, {m_herrNach, x.partner.nachname}, {m_herrDtv, x.partner.dtvId},
        {m_herrWdsf, x.partner.wdsfId}, {m_dameVor, x.partnerin.vorname}, {m_dameNach, x.partnerin.nachname},
        {m_dameDtv, x.partnerin.dtvId}, {m_dameWdsf, x.partnerin.wdsfId}, {m_team, x.teamname},
        {m_kurzname, x.kurzname}, {m_musik, x.musikthema}, {m_trainer, x.trainer},
        {m_verein, x.verein.name},      {m_ltv, x.verein.ltv},            {m_nation, x.verein.nation},
        {m_paarId, x.paarId}, {m_wdsfKennung, x.wdsfKennung}};
    for (const auto &[e, wert] : felder) {
        e->setText(qs(wert));
        e->setCursorPosition(0);
    }
    // Stammdaten aus der ESV (docs/anforderungen-dtv.md 1.2.9); die WDSF-ID führt sie nicht immer.
    for (QLineEdit *e : {m_herrVor, m_herrNach, m_herrDtv, m_dameVor, m_dameNach, m_dameDtv, m_team, m_verein, m_ltv, m_nation, m_paarId})
        e->setReadOnly(x.ausEsv);
    m_art->setEnabled(!x.ausEsv);
    m_esvHinweis->setVisible(x.ausEsv);
    zeigeFelder(x);
    m_equality->setChecked(istEquality(x));

    const bool einheitlich = m_k.v->startnummernModus == StartnummernModus::Einheitlich;
    m_nummer->setEnabled(einheitlich);
    m_nummer->setValue(einheitlich ? x.globaleNummer : 0);
    m_nummerHinweis->setText(einheitlich ? tr("gilt in allen Turnieren")
                             : m_k.v->startnummernModus == StartnummernModus::JeTag
                                 ? tr("je Turniertag – in der Startliste eines Turniers ändern")
                                 : tr("je Turnier – in der Startliste des Turniers ändern"));

    m_teilnahme->clear();
    for (int i = 0; i < static_cast<int>(m_k.v->turniere.size()); ++i) {
        const Turnier &t = m_k.v->turniere[static_cast<size_t>(i)];
        const Meldung *m = s ? meldungZu(*m_k.v, t, s->id) : nullptr;
        QString text = anzeigeTitel(t, i);
        if (m)
            text += tr("  – Nr. %1").arg(m->startnummer);
        auto *item = new QListWidgetItem(text, m_teilnahme);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        item->setCheckState(m ? Qt::Checked : Qt::Unchecked);
        item->setData(Qt::UserRole, i);
        if (!t.runden.empty())
            item->setToolTip(tr("Das Turnier hat schon begonnen (Runden angelegt)."));
    }
    zeigeZulassung(s);
    m_fuellt = false;
}

void StarterSeite::zeigeFelder(const Starter &s)
{
    const bool paar = s.art == StarterArt::Paar, team = s.art == StarterArt::Team;
    // Eine Person beim Team kennt nur die Datei (früher eintragbar): zeigen, wenn sie dasteht.
    const Person &p = s.partner;
    const bool person = !team || !p.vorname.empty() || !p.nachname.empty() || !p.dtvId.empty() || !p.wdsfId.empty();
    m_formular->setRowVisible(m_zeilePartner, person);
    m_formular->setRowVisible(m_zeilePartnerin, paar);
    for (QLineEdit *e : {m_team, m_musik, m_trainer})
        m_formular->setRowVisible(e, team);
    m_formular->setRowVisible(m_equality, paar || istEquality(s));
    m_beschriftungId->setText(team ? tr("Team-ID") : paar ? tr("Paar-ID") : tr("Starter-ID"));
}

// Equality-Paar: neutrale Beschriftung „Partner/in“ und die Zulassungshinweise
// der gemeldeten Turniere (Hinweis, keine Sperre; TSO 2027 Anhang 8).
// Doppelstart (TSO F I 5.3): je gemeldetem Turnier mit abweichender Startgruppe.
void StarterSeite::zeigeZulassung(const Starter *s)
{
    const bool eq = s && istEquality(*s);
    m_equality->setEnabled(!s || s->art == StarterArt::Paar || eq);
    m_beschriftungPartner->setText(s && s->art != StarterArt::Paar ? tr("Person") : eq ? tr("Partner/in") : tr("Partner"));
    m_beschriftungPartnerin->setText(eq ? tr("Partner/in") : tr("Partnerin"));
    QStringList zeilen;
    const Turnier *erstes = nullptr;
    if (eq)
        for (int i = 0; i < static_cast<int>(m_k.v->turniere.size()); ++i) {
            const Turnier &t = m_k.v->turniere[static_cast<size_t>(i)];
            const Meldung *m = meldungVon(t, s->id);
            if (!m)
                continue;
            erstes = erstes ? erstes : &t;
            for (const std::string &h : zulassungshinweise(*m_k.v, t, *s, m->startnummer, false))
                zeilen << (m_k.v->turniere.size() > 1 ? anzeigeTitel(t, i) + QStringLiteral(": ") : QString()) + kernText(h);
        }
    // Mindestalter ist nicht erfasst: bei jeder Meldung bestätigen lassen.
    if (erstes)
        if (const std::string a = mindestalterHinweis(*m_k.v, *erstes); !a.empty())
            zeilen << qs(a);
    if (s)
        for (int i = 0; i < static_cast<int>(m_k.v->turniere.size()); ++i) {
            const Turnier &t = m_k.v->turniere[static_cast<size_t>(i)];
            if (const Meldung *m = meldungVon(t, s->id); m && startet(*m))
                for (const std::string &h : doppelstarthinweise(*m_k.v, t, *s, m->startnummer))
                    zeilen << (m_k.v->turniere.size() > 1 ? anzeigeTitel(t, i) + QStringLiteral(": ") : QString()) + kernText(h);
        }
    bool buch = false;
    if (s)
        for (const Startbuchstand &b : s->startbuch)
            if (mitStartbuchregel(*m_k.v, b)) {
                buch = true;
                zeilen << tr("Startbuch %1, %2: %3-Klasse, %4 Punkte, %5 Platzierungen. Bei einem Partnerwechsel erlöschen Punkte und Platzierungen.")
                              .arg(anzeigeBezeichnung(qs(b.turnierart)), anzeigeBezeichnung(qs(b.startgruppe)), qs(b.startklasse),
                                   b.punkte < 0 ? QStringLiteral("–") : QString::number(b.punkte),
                                   b.platzierungen < 0 ? QStringLiteral("–") : QString::number(b.platzierungen));
            }
    m_buchLoeschen->setVisible(buch);
    m_zulassungHinweis->setText(zeilen.join(u'\n'));
    m_zulassungHinweis->setVisible(!zeilen.isEmpty());
}

void StarterSeite::detailGeaendert()
{
    Starter *s = starter();
    if (m_fuellt || !s)
        return;
    if (const auto art = static_cast<StarterArt>(m_art->currentIndex()); art != s->art) {
        // Paare, Einzelstarter und Teams haben getrennte Nummernkreise: Die Nummer kann dort schon vergeben sein.
        if (!starterartMoeglich(*m_k.v, s->id, art)) {
            const QSignalBlocker b(m_art);
            m_art->setCurrentIndex(static_cast<int>(s->art));
            m_nummerHinweis->setText(tr("Art nicht geändert: Die Nummer trägt dort schon ein anderer Starter. Zuerst die Nummer ändern."));
            return;
        }
        s->art = art;
        zeigeFelder(*s);
        zaehleArten(); // die Zeile bleibt bis zum nächsten Aufbau stehen
    }
    s->partner.vorname = ss(m_herrVor->text());
    s->partner.nachname = ss(m_herrNach->text());
    s->partner.dtvId = ss(m_herrDtv->text());
    s->partner.wdsfId = ss(m_herrWdsf->text());
    s->partnerin.vorname = ss(m_dameVor->text());
    s->partnerin.nachname = ss(m_dameNach->text());
    s->partnerin.dtvId = ss(m_dameDtv->text());
    s->partnerin.wdsfId = ss(m_dameWdsf->text());
    s->teamname = ss(m_team->text());
    s->kurzname = ss(m_kurzname->text().simplified());
    s->musikthema = ss(m_musik->text());
    s->trainer = ss(m_trainer->text());
    s->verein.name = ss(m_verein->text());
    s->verein.ltv = ss(m_ltv->text());
    s->verein.nation = ss(m_nation->text());
    s->paarId = ss(m_paarId->text());
    s->wdsfKennung = ss(m_wdsfKennung->text());
    s->zulassung = m_equality->isChecked() ? Startzulassung::DvetEquality : Startzulassung::Regulaer;
    zeigeZulassung(s);
    // Nur die Zeile in der Liste nachziehen, das Eingabefeld behält den Fokus.
    for (int z = 0; z < m_liste->rowCount(); ++z)
        if (m_liste->item(z, 0)->data(Qt::UserRole).toInt() == s->id)
            m_liste->item(z, 1)->setText(listenName(*m_k.v, *s));
    QString verein = qs(s->verein.name);
    const std::string &land = s->verein.ltv.empty() ? s->verein.nation : s->verein.ltv;
    if (!land.empty())
        verein += QStringLiteral(" (%1)").arg(qs(land));
    for (int z = 0; z < m_liste->rowCount(); ++z)
        if (m_liste->item(z, 0)->data(Qt::UserRole).toInt() == s->id)
            m_liste->item(z, 2)->setText(verein);
    m_k.geaendert();
}

void StarterSeite::nummerGeaendert()
{
    Starter *s = starter();
    if (m_fuellt || !s || m_k.v->startnummernModus != StartnummernModus::Einheitlich)
        return;
    const int nr = m_nummer->value();
    for (const Turnier &t : m_k.v->turniere)
        if (meldungVon(t, s->id))
            if (const QString grund = nummerGesperrt(m_k, t, s->id); !grund.isEmpty()) {
                m_nummerHinweis->setText(grund);
                const QSignalBlocker b(m_nummer);
                m_nummer->setValue(s->globaleNummer);
                return;
            }
    bool ok = true;
    if (nr == 0) {
        ok = std::none_of(m_k.v->turniere.begin(), m_k.v->turniere.end(),
                          [&](const Turnier &t) { return meldungVon(t, s->id) != nullptr; });
        if (ok)
            s->globaleNummer = 0;
    } else {
        // Frei in allen Turnieren, in denen er gemeldet ist (und veranstaltungsweit).
        Turnier ohne;
        ok = startnummerFrei(*m_k.v, ohne, nr, s->id);
        if (ok) {
            Turnier *irgendeins = nullptr;
            for (Turnier &t : m_k.v->turniere)
                if (meldungVon(t, s->id))
                    irgendeins = &t;
            if (irgendeins)
                ok = setzeStartnummer(*m_k.v, *irgendeins, s->id, nr);
            else
                s->globaleNummer = nr;
        }
    }
    if (!ok) {
        m_nummerHinweis->setText(nr == 0 ? tr("Gemeldete Starter brauchen eine Nummer.")
                                         : tr("Nummer %1 ist schon vergeben.").arg(nr));
        const QSignalBlocker b(m_nummer);
        m_nummer->setValue(s->globaleNummer);
        return;
    }
    m_nummerHinweis->setText(tr("gilt in allen Turnieren"));
    fuelleListe();
    zeigeDetail();
    zeigeNummernHinweise();
    m_k.geaendert();
}

void StarterSeite::teilnahmeGeaendert(QListWidgetItem *item)
{
    Starter *s = starter();
    if (m_fuellt || !s)
        return;
    const int ti = item->data(Qt::UserRole).toInt();
    if (ti < 0 || ti >= static_cast<int>(m_k.v->turniere.size()))
        return;
    Turnier &gewaehlt = m_k.v->turniere[static_cast<size_t>(ti)];
    Turnier &t = meldeort(*m_k.v, gewaehlt); // kombiniert: Die Meldung steht im führenden Turnier
    const int ort = static_cast<int>(&t - m_k.v->turniere.data());
    if (const QString wer = m_k.turnierBearbeitetVon ? m_k.turnierBearbeitetVon(t.id) : QString(); !wer.isEmpty()) {
        Systemmeldung::information(this, tr("Teilnahme an den Turnieren"),
                                   tr("„%1“ wird gerade an %2 bearbeitet. Bitte dort die Seite verlassen und "
                    "hier noch einmal versuchen.").arg(anzeigeTitel(t, ort), wer));
        const QSignalBlocker b(m_teilnahme);
        item->setCheckState(meldungZu(*m_k.v, gewaehlt, s->id) ? Qt::Checked : Qt::Unchecked);
        return;
    }
    const Meldung *gemeldet = meldungZu(*m_k.v, gewaehlt, s->id);
    if (const QString grund = !aenderungGesperrt(*m_k.v, t).empty() ? kernText(aenderungGesperrt(*m_k.v, t))
                              : item->checkState() != Qt::Checked && !teilnahmeGesperrt(*m_k.v, t, s->id).empty() ? kernText(teilnahmeGesperrt(*m_k.v, t, s->id))
                              : item->checkState() == Qt::Checked && !gemeldet ? kernText(nachmeldungGesperrt(*m_k.v, gewaehlt, s->id))
                              : item->checkState() != Qt::Checked && gemeldet && gemeldet->ausEsv
                                  ? tr("Diese Meldung kommt aus der Startliste der ESV. Bitte in der Startliste des Turniers, Spalte „Meldung“, abmelden.")
                                  : QString();
        !grund.isEmpty()) {
        Systemmeldung::information(this, tr("Teilnahme an den Turnieren"), grund);
        const QSignalBlocker b(m_teilnahme);
        item->setCheckState(gemeldet ? Qt::Checked : Qt::Unchecked);
        return;
    }
    if (item->checkState() == Qt::Checked) {
        if (!gemeldet)
            meldeVonHand(*m_k.v, gewaehlt, s->id, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), nullptr);
        bieteWdsfNummernAn(this, m_k, t, {s->id});
    } else if (const Meldung *m = gemeldet) {
        const int nr = m->startnummer;
        const bool inRunde = std::any_of(t.runden.begin(), t.runden.end(), [nr](const Runde &r) {
            return std::find(r.startnummern.begin(), r.startnummern.end(), nr) != r.startnummern.end();
        });
        if (inRunde
            && (Systemmeldung::question(this, tr("Teilnahme zurücknehmen"),
                                     tr("Nr. %1 steht in „%2“ schon in einer Runde und wird dort gestrichen. "
                                        "Trotzdem zurücknehmen?")
                                         .arg(nr)
                                         .arg(anzeigeTitel(t, ort)) + QStringLiteral("\n\n") + herausnehmenText(m_k))
                    != QMessageBox::Yes
                || !sichereVorHerausnehmen(this, m_k))) {
            const QSignalBlocker b(m_teilnahme);
            item->setCheckState(Qt::Checked);
            return;
        }
        meldeAb(*m_k.v, meldungVon(t, s->id) == m ? t : gewaehlt, s->id); // in einer älteren Datei noch im Partner
    }
    fuelleListe();
    zeigeDetail();
    zeigeNummernHinweise();
    m_k.geaendert();
}

void StarterSeite::loesche()
{
    Starter *s = starter();
    if (!s)
        return;
    if (!zahlungenDesStarters(*m_k.v, s->id).empty()) {
        // Buchungen bleiben nachvollziehbar und gehen nie auf ein neues Paar mit derselben ID über.
        Systemmeldung::information(this, tr("Starter löschen"),
                                 tr("Für „%1“ sind Startgeld-Buchungen vorhanden. Das Paar kann deshalb nicht gelöscht "
                                    "werden; bitte stattdessen in den Turnieren abmelden.")
                                     .arg(paarName(*s)));
        return;
    }
    if (std::any_of(m_k.v->turniere.begin(), m_k.v->turniere.end(), [&](const Turnier &t) {
            const Meldung *m = meldungVon(t, s->id);
            return m && m->ausEsv;
        })) {
        Systemmeldung::information(this, tr("Starter löschen"),
                                   tr("„%1“ kommt aus der Startliste der ESV und kann nicht gelöscht werden; bitte stattdessen in den "
                                      "Turnieren abmelden.")
                                       .arg(paarName(*s)));
        return;
    }
    for (int i = 0; i < static_cast<int>(m_k.v->turniere.size()); ++i)
        if (const Turnier &t = m_k.v->turniere[static_cast<size_t>(i)]; meldungVon(t, s->id) && !teilnahmeGesperrt(*m_k.v, t, s->id).empty()) {
            Systemmeldung::information(this, tr("Starter löschen"),
                                       tr("„%1“ ist zu „%2“ gemeldet und kann nicht gelöscht werden.").arg(paarName(*s), anzeigeTitel(t, i))
                                           + QLatin1Char(' ') + kernText(teilnahmeGesperrt(*m_k.v, t, s->id)));
            return;
        }
    QStringList turniere;
    for (int i = 0; i < static_cast<int>(m_k.v->turniere.size()); ++i)
        if (meldungVon(m_k.v->turniere[static_cast<size_t>(i)], s->id))
            turniere << anzeigeTitel(m_k.v->turniere[static_cast<size_t>(i)], i);
    QString frage = tr("„%1“ aus der Veranstaltung löschen?").arg(paarName(*s));
    if (!turniere.isEmpty())
        frage += QLatin1Char('\n')
                 + tr("Gemeldet in: %1. Die Meldungen dort werden gelöscht.")
                       .arg(turniere.join(QStringLiteral(", ")));
    const bool inRunde = std::any_of(m_k.v->turniere.begin(), m_k.v->turniere.end(), [&](const Turnier &t) { return stehtInRunde(t, s->id); });
    if (inRunde)
        frage += QStringLiteral("\n\n") + herausnehmenText(m_k);
    if (Systemmeldung::question(this, tr("Starter löschen"), frage) != QMessageBox::Yes)
        return;
    if (inRunde && !sichereVorHerausnehmen(this, m_k))
        return;
    s = starter(); // nach der Sicherung neu holen
    if (!s)
        return;
    entferneStarter(*m_k.v, s->id);
    m_starter = 0;
    zeige(-1);
    m_k.geaendert();
}

} // namespace tz
