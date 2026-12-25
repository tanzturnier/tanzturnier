#include "esvlizenzen.h"

#include "exportdialoge.h"

#include "esv/esvimport.h"
#include "kern/stammdaten.h"
#include "esvzugang.h"
#include "systemfarben.h"

#include <QDate>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace tz {

namespace {
enum Spalte { Rolle, Name, DtvId, NameEsv, VereinEsv, Lizenzen, Stand, Anzahl };
QString qs(const std::string &s) { return QString::fromStdString(s); }
} // namespace

int esvLizenzjahr(const Veranstaltung &v)
{
    const int jahr = QDate::fromString(qs(v.datumVon), Qt::ISODate).year();
    return jahr < 2000 ? QDate::currentDate().year() : jahr;
}

namespace {
EsvLizenzstand standAus(const EsvLizenztraeger *l, int jahr)
{
    EsvLizenzstand s;
    s.abgerufen = QDate::currentDate().toString(Qt::ISODate).toStdString();
    s.jahr = jahr;
    s.unbekannt = !l;
    if (l)
        for (const QString &x : l->lizenzen)
            s.lizenzen.push_back(x.toStdString());
    return s;
}
// 1.6.2 kennt kein Jahr in der Abfrage: Es gilt das laufende.
int antwortjahr(const EsvClient &c, int jahr) { return c.version() == esv::Version::V1_6_2 || jahr <= 0 ? QDate::currentDate().year() : jahr; }
} // namespace

QString esvLizenztext(const EsvLizenzstand &l)
{
    if (l.abgerufen.empty())
        return {};
    if (l.unbekannt)
        return EsvLizenzDialog::tr("der ESV unbekannt");
    if (l.lizenzen.empty())
        return EsvLizenzDialog::tr("keine Lizenz");
    QStringList t;
    for (const std::string &x : l.lizenzen)
        t << qs(x);
    return t.join(QStringLiteral(", "));
}

QString esvLizenzherkunft(const EsvLizenzstand &l)
{
    if (l.abgerufen.empty())
        return EsvLizenzDialog::tr("Noch nicht bei der ESV abgefragt.");
    const QDate tag = QDate::fromString(qs(l.abgerufen), Qt::ISODate);
    return EsvLizenzDialog::tr("Stand der ESV vom %1 für das Lizenzjahr %2. Seither kann sich etwas geändert haben.")
        .arg(tag.isValid() ? tag.toString(QStringLiteral("dd.MM.yyyy")) : qs(l.abgerufen))
        .arg(l.jahr);
}

bool esvLizenzAuffaellig(const EsvLizenzstand &l) { return !l.abgerufen.empty() && (l.unbekannt || l.lizenzen.empty()); }

bool EsvIdPruefer::Ergebnis::merke(EsvLizenzstand &ziel) const
{
    if (!gefunden && !unbekannt)
        return false;
    const EsvLizenzstand neu = standAus(gefunden ? &daten : nullptr, jahr);
    const bool anders = !(neu == ziel);
    ziel = neu;
    return anders;
}

QString EsvIdPruefer::Ergebnis::text() const
{
    if (gefunden)
        return daten.lizenzen.isEmpty() ? EsvLizenzDialog::tr("keine Lizenz")
                                        : EsvLizenzDialog::tr("Lizenzen: %1").arg(daten.lizenzen.join(QStringLiteral(", ")));
    return unbekannt ? EsvLizenzDialog::tr("der ESV unbekannt") : fehler;
}

bool EsvIdPruefer::pruefe(const QString &dtvId, int jahr, std::function<void(const Ergebnis &)> antwort)
{
    if (dtvId.trimmed().isEmpty() || !richteEsvEin(m_client, false))
        return false;
    ++m_offen;
    m_client.funktionaer(dtvId.trimmed(), jahr, [this, jahr, antwort = std::move(antwort)](const EsvErgebnis<EsvLizenztraeger> &e) {
        --m_offen;
        Ergebnis r;
        r.jahr = antwortjahr(m_client, jahr);
        r.gefunden = e.ok();
        r.unbekannt = !e.ok() && e.fehler.art == EsvFehler::Art::NichtGefunden;
        r.fehler = e.ok() ? QString() : e.fehler.text;
        r.daten = e.wert;
        antwort(r);
    });
    return true;
}

EsvLizenzDialog::EsvLizenzDialog(Veranstaltung &v, QWidget *eltern) : QDialog(eltern), m_v(v)
{
    setWindowTitle(tr("Lizenzen und Stammdaten aus der ESV"));
    // Lizenzen gelten je Jahr: das der Veranstaltung, sonst das laufende.
    m_jahr = esvLizenzjahr(v);

    auto *layout = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Fragt zu jeder Person mit DTV-ID den Lizenzträger bei der ESV ab. „Stammdaten übernehmen“ schreibt Name, Verein, "
                              "LTV, Nation und WDSF-ID der ESV in die Veranstaltung. Die Lizenzen merkt sich die Veranstaltung mit dem Tag des Abrufs. Ob eine Lizenz für ein Turnier ausreicht, ist hier "
                              "nicht geprüft."),
                           this);
    was->setWordWrap(true);
    layout->addWidget(was);
    if (const QString h = esvHerunterladenHinweis(); !h.isEmpty()) {
        auto *lizenz = new QLabel(h, this);
        lizenz->setObjectName(QStringLiteral("programmlizenzHinweis"));
        lizenz->setWordWrap(true);
        setzeTextrolle(lizenz, Farbrolle::Gedaempft);
        layout->addWidget(lizenz);
    }

    m_tabelle = new QTableWidget(0, Anzahl, this);
    m_tabelle->setHorizontalHeaderLabels({tr("Aufgabe"), tr("Name"), tr("DTV-ID"), tr("Name laut ESV"), tr("Verein laut ESV"),
                                          tr("Lizenzen %1").arg(m_jahr), tr("Stand")});
    m_tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabelle->verticalHeader()->hide();
    m_tabelle->horizontalHeader()->setSectionResizeMode(Name, QHeaderView::Stretch);
    m_tabelle->horizontalHeader()->setSectionResizeMode(Lizenzen, QHeaderView::Stretch);
    m_tabelle->setMinimumSize(860, 320);
    layout->addWidget(m_tabelle, 1);

    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    layout->addWidget(m_meldung);

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Close, this);
    m_abrufen = knoepfe->addButton(tr("Erneut abrufen"), QDialogButtonBox::ActionRole);
    m_uebernehmen = knoepfe->addButton(tr("Stammdaten übernehmen"), QDialogButtonBox::ActionRole);
    layout->addWidget(knoepfe);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &EsvLizenzDialog::reject);
    connect(m_abrufen, &QPushButton::clicked, this, &EsvLizenzDialog::rufeAb);
    connect(m_uebernehmen, &QPushButton::clicked, this, &EsvLizenzDialog::uebernimm);

    fuelle();
    aktualisiere();
    // Erst nach dem Aufbau: der Schlüsselspeicher darf nachfragen.
    QTimer::singleShot(0, this, &EsvLizenzDialog::rufeAb);
}

void EsvLizenzDialog::fuelle()
{
    m_zeilen.clear();
    for (const Wertungsrichter &w : m_v.wertungsrichter)
        m_zeilen << Zeile{true, w.id, false, {}};
    for (const Funktionaer &f : m_v.funktionaere)
        m_zeilen << Zeile{false, f.id, false, {}};
    m_tabelle->setRowCount(static_cast<int>(m_zeilen.size()));
    for (int z = 0; z < m_zeilen.size(); ++z) {
        const Zeile &zeile = m_zeilen.at(z);
        QString rolle, name, id;
        if (const Wertungsrichter *w = zeile.richter ? findeWertungsrichter(m_v, zeile.id) : nullptr) {
            rolle = tr("Wertungsrichter %1").arg(qs(w->kennung));
            name = qs(w->name);
            id = qs(w->verbandsId);
        } else if (const Funktionaer *f = zeile.richter ? nullptr : findeFunktionaer(m_v, zeile.id)) {
            rolle = f->funktion.empty() ? tr("Turnierleitung") : qs(f->funktion);
            name = qs(f->name);
            id = qs(f->verbandsId);
        }
        const QStringList zellen{rolle, name, id, QString(), QString(), QString(), QString()};
        for (int s = 0; s < zellen.size(); ++s)
            m_tabelle->setItem(z, s, new QTableWidgetItem(zellen.at(s)));
    }
    m_tabelle->resizeColumnsToContents();
}

void EsvLizenzDialog::setzeStand(int zeile, const QString &text, bool fehler)
{
    QTableWidgetItem *i = m_tabelle->item(zeile, Stand);
    i->setText(text);
    i->setForeground(fehler ? QBrush(farbe(Farbrolle::Fehler)) : QBrush());
}

void EsvLizenzDialog::aktualisiere()
{
    m_abrufen->setEnabled(m_offen == 0);
    bool etwas = false;
    for (const Zeile &z : m_zeilen)
        etwas = etwas || z.gefunden;
    m_uebernehmen->setEnabled(m_offen == 0 && etwas);
}

void EsvLizenzDialog::rufeAb()
{
    if (m_offen > 0)
        return;
    const int lauf = ++m_lauf;
    for (int z = 0; z < m_zeilen.size(); ++z) {
        m_zeilen[z].gefunden = false;
        for (int s : {NameEsv, VereinEsv, Lizenzen})
            m_tabelle->item(z, s)->setText(QString());
        setzeStand(z, QString(), false);
    }
    QString grund;
    if (!richteEsvEin(m_client, true, &grund)) {
        m_meldung->setText(grund);
        setzeTextrolle(m_meldung, Farbrolle::Fehler);
        aktualisiere();
        return;
    }
    setzeTextrolle(m_meldung, Farbrolle::Keine);
    int ohne = 0;
    for (int z = 0; z < m_zeilen.size(); ++z) {
        const QString id = m_tabelle->item(z, DtvId)->text().trimmed();
        if (id.isEmpty()) {
            setzeStand(z, tr("keine DTV-ID eingetragen"), false);
            ++ohne;
            continue;
        }
        setzeStand(z, tr("wird abgefragt …"), false);
        ++m_offen;
        m_client.funktionaer(id, m_jahr, [this, z, lauf](const EsvErgebnis<EsvLizenztraeger> &e) {
            if (lauf != m_lauf)
                return;
            --m_offen;
            // Der Stand geht in die Veranstaltung (Datei); Name und Verein erst mit „Stammdaten übernehmen“.
            if (e.ok() || e.fehler.art == EsvFehler::Art::NichtGefunden) {
                const EsvLizenzstand neu = standAus(e.ok() ? &e.wert : nullptr, antwortjahr(m_client, m_jahr));
                const auto merke = [&](EsvLizenzstand &ziel) {
                    m_geaendert = m_geaendert || !(ziel == neu);
                    ziel = neu;
                };
                const QString dtvId = m_tabelle->item(z, DtvId)->text().trimmed();
                if (m_zeilen.at(z).richter) {
                    for (Wertungsrichter &w : m_v.wertungsrichter)
                        if (w.id == m_zeilen.at(z).id && qs(w.verbandsId).trimmed() == dtvId)
                            merke(w.esvLizenzen);
                } else {
                    for (Funktionaer &f : m_v.funktionaere)
                        if (f.id == m_zeilen.at(z).id && qs(f.verbandsId).trimmed() == dtvId)
                            merke(f.esvLizenzen);
                }
            }
            if (e.ok()) {
                m_zeilen[z].gefunden = true;
                m_zeilen[z].daten = e.wert;
                const EsvLizenztraeger &l = e.wert;
                m_tabelle->item(z, NameEsv)->setText(QStringList{l.titel, l.vorname, l.nachname}.join(QLatin1Char(' ')).simplified());
                m_tabelle->item(z, VereinEsv)->setText(l.club.ltv.name.isEmpty() ? l.club.name
                                                                                 : QStringLiteral("%1 (%2)").arg(l.club.name, l.club.ltv.name));
                m_tabelle->item(z, Lizenzen)->setText(l.lizenzen.join(QStringLiteral(", ")));
                if (l.lizenzen.isEmpty())
                    setzeStand(z, tr("keine Lizenz"), true);
                else
                    setzeStand(z, tr("abgerufen"), false);
            } else if (e.fehler.art == EsvFehler::Art::NichtGefunden) {
                setzeStand(z, tr("der ESV unbekannt"), true);
            } else {
                setzeStand(z, e.fehler.text, true);
            }
            if (m_offen == 0) {
                m_tabelle->resizeColumnToContents(NameEsv);
                m_tabelle->resizeColumnToContents(VereinEsv);
                m_tabelle->resizeColumnToContents(Stand);
                QString text = tr("Abruf beendet.");
                if (m_client.version() == esv::Version::V1_6_2)
                    text += QLatin1Char(' ') + tr("Die Fassung 1.6.2 kennt kein Jahr in der Abfrage und liefert die Lizenzen des laufenden Jahres.");
                m_meldung->setText(text);
            }
            aktualisiere();
        });
    }
    m_meldung->setText(m_offen > 0 ? tr("Frage die ESV ab …")
                                   : ohne > 0 ? tr("Keine Person trägt eine DTV-ID. Sie wird in der Spalte „DTV-ID“ eingetragen.") : QString());
    aktualisiere();
}

void EsvLizenzDialog::uebernimm()
{
    int n = 0;
    for (int z = 0; z < m_zeilen.size(); ++z) {
        const Zeile &zeile = m_zeilen.at(z);
        if (!zeile.gefunden)
            continue;
        bool neu = false;
        QString name;
        if (zeile.richter) {
            for (Wertungsrichter &w : m_v.wertungsrichter)
                if (w.id == zeile.id) {
                    const Wertungsrichter vorher = w;
                    neu = uebernimmEsvStammdaten(w, zeile.daten);
                    vermerkeWertungsrichterangaben(m_v, vorher, w, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
                    name = qs(w.name);
                }
        } else {
            for (Funktionaer &f : m_v.funktionaere)
                if (f.id == zeile.id) {
                    neu = uebernimmEsvStammdaten(f, zeile.daten);
                    name = qs(f.name);
                }
        }
        if (!name.isEmpty())
            m_tabelle->item(z, Name)->setText(name);
        n += neu;
    }
    m_geaendert = m_geaendert || n > 0;
    m_meldung->setText(n > 0 ? tr("%n Person(en) aus der ESV aktualisiert.", nullptr, n) : tr("Die Stammdaten stimmen schon mit der ESV überein."));
}

void EsvLizenzDialog::reject()
{
    ++m_lauf;
    m_client.abbrechen();
    QDialog::reject();
}

} // namespace tz
