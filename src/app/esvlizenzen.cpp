#include "esvlizenzen.h"

#include "exportdialoge.h"

#include "esv/esvimport.h"
#include "kern/personalplan.h"
#include "kern/stammdaten.h"
#include "esvzugang.h"
#include "kern/regelfassung.h"
#include "systemmeldung.h"
#include "upload/zugangsdaten.h"
#include "systemfarben.h"

#include <QDate>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFile>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <optional>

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
    if (l.quelle == kLizenzquelleZwe)
        return EsvLizenzDialog::tr("Aus einem Export des ZWE-Portals, eingelesen am %1, für das Lizenzjahr %2. Bei der ESV nicht abgefragt.")
            .arg(tag.isValid() ? tag.toString(QStringLiteral("dd.MM.yyyy")) : qs(l.abgerufen))
            .arg(l.jahr);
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

namespace {
const QString kBestandKonto = QStringLiteral("esv-bestand|schluessel");

QByteArray bestandSchluessel(bool anlegen)
{
    if (const auto da = geheimspeicher().lies(kBestandKonto, anlegen))
        return QByteArray::fromBase64(da->toLatin1());
    if (!anlegen)
        return {};
    QByteArray neu(32, '\0');
    std::generate(neu.begin(), neu.end(), [] { return static_cast<char>(QRandomGenerator::system()->bounded(256)); });
    QString grund;
    return geheimspeicher().schreibe(kBestandKonto, QString::fromLatin1(neu.toBase64()), geheimspeicher().dauerhaftMoeglich(), &grund) ? neu : QByteArray();
}
} // namespace

void merkeEsvBestand(const EsvVeranstaltungsdaten &daten)
{
    if (daten.lizenztraeger.isEmpty() && daten.nachmelder.isEmpty())
        return;
    EsvBestand b;
    for (auto it = daten.nachmelder.cbegin(); it != daten.nachmelder.cend(); ++it)
        b.setzeNachmelder(it.key(), it.value());
    b.setzeLizenztraeger(daten.lizenztraeger, daten.lizenzjahr);
    b.geladen = QDateTime::currentDateTimeUtc();
    speichereEsvBestand(b, bestandSchluessel(true), esvBestandDatei());
}

EsvBestand esvBestand()
{
    EsvBestand b;
    if (QFile::exists(esvBestandDatei())) // sonst den Geheimspeicher nicht anfassen
        ladeEsvBestand(b, bestandSchluessel(false), esvBestandDatei());
    return b;
}

QString leitungslizenzWarnung(const Funktionaer &f, const Turnier &t, const EsvBestand &bestand)
{
    if (verbandDesTurniers(t) == Verband::WDSF)
        return {};
    const QString name = f.name.empty() ? EsvLizenzDialog::tr("ohne Namen") : qs(f.name), id = qs(f.verbandsId).trimmed();
    if (id.isEmpty())
        return t.ausEsv ? EsvLizenzDialog::tr("%1 hat keine DTV-ID. Ob eine gültige Turnierleiterlizenz vorliegt, lässt sich nicht prüfen.").arg(name) : QString();
    const int jahr = QDate::fromString(qs(t.datum), Qt::ISODate).year();
    const auto passt = [&](int j) { return jahr < 2000 || j == jahr; };
    EsvLizenzstand s = f.esvLizenzen;
    if (s.abgerufen.empty() || !passt(s.jahr))
        s = bestand.hatLizenztraeger() && passt(bestand.lizenzjahr()) ? standAus(bestand.lizenztraeger(id), bestand.lizenzjahr()) : EsvLizenzstand{};
    if (s.abgerufen.empty())
        return t.ausEsv ? EsvLizenzDialog::tr("Zu %1 (%2) liegen für das Jahr des Turniers keine Lizenzdaten der ESV vor. Bitte die Startliste der ESV aktualisieren.").arg(name, id)
                        : QString();
    if (s.unbekannt)
        return EsvLizenzDialog::tr("%1 (%2) ist unter den Lizenzträgern der ESV nicht zu finden.").arg(name, id);
    const std::string noetig = leitungslizenz(t);
    if (std::find(s.lizenzen.begin(), s.lizenzen.end(), noetig) != s.lizenzen.end())
        return {};
    return EsvLizenzDialog::tr("%1 (%2) hat laut ESV keine gültige Turnierleiterlizenz „%3“ (geführt: %4).").arg(name, id, qs(noetig), esvLizenztext(s));
}

std::function<void(const QString &)> &leitungslizenzErsatz()
{
    static std::function<void(const QString &)> f;
    return f;
}

void warneLeitungslizenz(QWidget *eltern, const Veranstaltung &v, const Turnier &t, const Rollen &vorher)
{
    QStringList texte;
    std::optional<EsvBestand> bestand; // nur laden, wenn sich etwas geändert hat
    const auto pruefe = [&](int id, bool schonDa, const QString &rolle) {
        const Funktionaer *f = id && !schonDa ? findeFunktionaer(v, id) : nullptr;
        if (!f)
            return;
        if (!bestand)
            bestand = esvBestand();
        if (const QString w = leitungslizenzWarnung(*f, t, *bestand); !w.isEmpty())
            texte << QStringLiteral("%1: %2").arg(rolle, w);
    };
    pruefe(t.rollen.turnierleiterId, t.rollen.turnierleiterId == vorher.turnierleiterId, EsvLizenzDialog::tr("Turnierleiter"));
    for (int id : t.rollen.beisitzerIds)
        pruefe(id, std::find(vorher.beisitzerIds.begin(), vorher.beisitzerIds.end(), id) != vorher.beisitzerIds.end(), EsvLizenzDialog::tr("Beisitzer"));
    pruefe(t.rollen.chairmanId, t.rollen.chairmanId == vorher.chairmanId, EsvLizenzDialog::tr("Chairperson"));
    if (texte.isEmpty())
        return;
    if (leitungslizenzErsatz())
        return leitungslizenzErsatz()(texte.join(QLatin1Char('\n')));
    Systemmeldung::warning(eltern, EsvLizenzDialog::tr("Turnierleiterlizenz prüfen"), texte.join(QLatin1Char('\n')));
}

bool EsvIdPruefer::pruefe(const QString &dtvId, int jahr, std::function<void(const Ergebnis &)> antwort)
{
    return pruefeAlle({dtvId}, jahr, false, [antwort = std::move(antwort)](const QString &, const Ergebnis &e) { antwort(e); }) > 0;
}

int EsvIdPruefer::pruefeAlle(const QStringList &dtvIds, int jahr, bool rueckfrage, std::function<void(const QString &, const Ergebnis &)> antwort)
{
    QStringList ids;
    for (const QString &x : dtvIds)
        if (const QString id = x.trimmed(); !id.isEmpty())
            ids << id;
    if (ids.isEmpty())
        return 0;
    // Der Bestand antwortet sofort; ohne Namen (Fassung 1.6.2) oder für ein anderes Jahr nur, wenn die ESV nicht hilft.
    const EsvBestand bestand = esvBestand();
    std::optional<bool> zugang; // erst öffnen, wenn der Bestand nicht reicht
    int gefragt = 0;
    for (const QString &id : std::as_const(ids)) {
        Ergebnis ort;
        if (const EsvLizenztraeger *l = bestand.lizenztraeger(id)) {
            ort.gefunden = true;
            ort.daten = *l;
            ort.jahr = bestand.lizenzjahr();
        }
        const bool passt = ort.gefunden && (jahr <= 0 || ort.jahr == jahr);
        const bool genuegt = passt && !ort.daten.nachname.isEmpty();
        if (!genuegt && !zugang)
            zugang = richteEsvEin(m_client, rueckfrage);
        if (genuegt || !*zugang) {
            if (!passt)
                continue;
            ++m_offen;
            ++gefragt;
            QTimer::singleShot(0, this, [this, id, ort, antwort, lauf = m_lauf] {
                if (lauf != m_lauf)
                    return;
                --m_offen;
                antwort(id, ort);
            });
            continue;
        }
        ++m_offen;
        ++gefragt;
        m_client.funktionaer(id, jahr, [this, id, jahr, passt, ort, antwort, lauf = m_lauf](const EsvErgebnis<EsvLizenztraeger> &e) {
            if (lauf != m_lauf)
                return;
            --m_offen;
            using Art = EsvFehler::Art;
            if (passt && !e.ok() && e.fehler.art != Art::NichtGefunden)
                return antwort(id, ort); // ohne Netz: der Bestand
            Ergebnis r;
            r.jahr = antwortjahr(m_client, jahr);
            r.gefunden = e.ok();
            r.unbekannt = !e.ok() && e.fehler.art == Art::NichtGefunden;
            r.fehler = e.ok() ? QString() : e.fehler.text;
            r.aussichtslos = !e.ok()
                             && (e.fehler.art == Art::KeinZugang || e.fehler.art == Art::Netz || e.fehler.art == Art::Zertifikat
                                 || e.fehler.art == Art::Anmeldung || e.fehler.art == Art::Token || e.fehler.art == Art::Medientyp
                                 || e.fehler.art == Art::ProgrammVeraltet);
            r.daten = e.wert;
            antwort(id, r);
        });
    }
    return gefragt;
}

void EsvIdPruefer::abbrechen()
{
    ++m_lauf;
    m_offen = 0;
    m_client.abbrechen();
}

EsvLizenzsucheDialog::EsvLizenzsucheDialog(int lizenzjahr, QWidget *eltern) : QDialog(eltern), m_jahr(lizenzjahr)
{
    setWindowTitle(tr("Lizenzträger der ESV suchen"));
    auto *l = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Sucht mit der vollständigen DE-Nummer. Eine Suche nach Namen lässt der DTV nicht zu."), this);
    was->setWordWrap(true);
    l->addWidget(was);
    auto *zeile = new QHBoxLayout;
    m_nummer = new QLineEdit(this);
    m_nummer->setPlaceholderText(QStringLiteral("DE…"));
    m_nummer->setAccessibleName(tr("DE-Nummer"));
    m_suchen = new QPushButton(tr("Suchen"), this);
    m_suchen->setDefault(true);
    zeile->addWidget(m_nummer, 1);
    zeile->addWidget(m_suchen);
    l->addLayout(zeile);
    m_ergebnis = new QLabel(this);
    m_ergebnis->setWordWrap(true);
    m_ergebnis->setMinimumWidth(420);
    l->addWidget(m_ergebnis, 1);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Close, this);
    knoepfe->button(QDialogButtonBox::Close)->setAutoDefault(false);
    l->addWidget(knoepfe);
    connect(m_suchen, &QPushButton::clicked, this, &EsvLizenzsucheDialog::suche);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void EsvLizenzsucheDialog::suche()
{
    const auto zeige = [this](const QString &text, bool fehler) {
        m_ergebnis->setText(text);
        setzeTextrolle(m_ergebnis, fehler ? Farbrolle::Fehler : Farbrolle::Keine);
    };
    const QString id = m_nummer->text().simplified().remove(QLatin1Char(' ')).toUpper();
    static const QRegularExpression muster(QStringLiteral("^DE[0-9]{6,}$"));
    if (!muster.match(id).hasMatch())
        return zeige(tr("Bitte die vollständige DE-Nummer eingeben, zum Beispiel DE123456789."), true);
    m_suchen->setEnabled(false);
    zeige(tr("Suche %1 …").arg(id), false);
    const bool fragt = m_pruefer.pruefe(id, m_jahr, [this, id, zeige](const EsvIdPruefer::Ergebnis &e) {
        m_suchen->setEnabled(true);
        if (!e.gefunden)
            return zeige(QStringLiteral("%1: %2").arg(id, e.text()), true);
        const EsvLizenztraeger &l = e.daten;
        const QString name = QStringList{l.titel, l.vorname, l.nachname}.join(QLatin1Char(' ')).simplified();
        QStringList t{QStringLiteral("%1   %2").arg(id, name.isEmpty() ? tr("(die ESV nennt keinen Namen)") : name)};
        if (!l.club.name.isEmpty())
            t << (l.club.ltv.name.isEmpty() ? l.club.name : QStringLiteral("%1 (%2)").arg(l.club.name, l.club.ltv.name));
        t << e.text() + QStringLiteral(" (%1)").arg(e.jahr);
        zeige(t.join(QLatin1Char('\n')), e.auffaellig());
    });
    if (!fragt) {
        m_suchen->setEnabled(true);
        zeige(tr("%1 ist im geladenen Bestand nicht enthalten, und ein Zugang zur ESV ist nicht hinterlegt.").arg(id), true);
    }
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
