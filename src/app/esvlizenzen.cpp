#include "esvlizenzen.h"

#include "esv/esvimport.h"
#include "kern/stammdaten.h"
#include "esvzugang.h"
#include "systemfarben.h"

#include <QDate>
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
    m_client.funktionaer(dtvId.trimmed(), jahr, [this, antwort = std::move(antwort)](const EsvErgebnis<EsvLizenztraeger> &e) {
        --m_offen;
        Ergebnis r;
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
                              "LTV, Nation und WDSF-ID der ESV in die Veranstaltung. Ob eine Lizenz für ein Turnier ausreicht, ist hier "
                              "nicht geprüft."),
                           this);
    was->setWordWrap(true);
    layout->addWidget(was);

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
                    neu = uebernimmEsvStammdaten(w, zeile.daten);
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
