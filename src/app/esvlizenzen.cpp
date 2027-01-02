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
#include <memory>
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
EsvLizenzstand standAus(const EsvLizenztraeger *l, int jahr, const QDate &tag)
{
    EsvLizenzstand s;
    s.abgerufen = (tag.isValid() ? tag : QDate::currentDate()).toString(Qt::ISODate).toStdString();
    s.jahr = jahr;
    s.unbekannt = !l;
    if (l)
        for (const QString &x : l->lizenzen)
            s.lizenzen.push_back(x.toStdString());
    return s;
}
} // namespace

namespace {
QString mitLizenzjahr(const QString &text, int jahr) { return EsvLizenzDialog::tr("%1 (Lizenzjahr %2)").arg(text, QString::number(jahr)); }
} // namespace

QString esvLizenztext(const EsvLizenzstand &l, int soll)
{
    if (l.abgerufen.empty())
        return {};
    if (soll > 0 && l.jahr != soll)
        return mitLizenzjahr(esvLizenztext(l), l.jahr);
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
    if (anderesJahr() && !ziel.abgerufen.empty() && ziel.jahr == gefragt)
        return false;
    const EsvLizenzstand neu = standAus(gefunden ? &daten : nullptr, jahr, stand);
    const bool anders = !(neu == ziel);
    ziel = neu;
    return anders;
}

QString EsvIdPruefer::Ergebnis::text() const
{
    if (!gefunden && !unbekannt)
        return fehler;
    const QString t = unbekannt                  ? EsvLizenzDialog::tr("der ESV unbekannt")
                      : daten.lizenzen.isEmpty() ? EsvLizenzDialog::tr("keine Lizenz")
                                                 : EsvLizenzDialog::tr("Lizenzen: %1").arg(daten.lizenzen.join(QStringLiteral(", ")));
    return anderesJahr() ? mitLizenzjahr(t, jahr) + QStringLiteral(". ") + esvJahrhinweis(gefragt, jahr, ablehnung) : t;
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
    b.setzeLizenztraeger(daten.lizenztraeger, daten.lizenzjahr, daten.lizenzjahrGefragt);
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
    if (verbandDesTurniers(t) != Verband::DTV)
        return {};
    const QString name = f.name.empty() ? EsvLizenzDialog::tr("ohne Namen") : qs(f.name), id = qs(f.verbandsId).trimmed();
    if (id.isEmpty())
        return t.ausEsv ? EsvLizenzDialog::tr("%1 hat keine DTV-ID. Ob eine gültige Turnierleiterlizenz vorliegt, lässt sich nicht prüfen.").arg(name) : QString();
    const int jahr = QDate::fromString(qs(t.datum), Qt::ISODate).year();
    const auto passt = [&](int j) { return jahr < 2000 || j == jahr; };
    EsvLizenzstand s = f.esvLizenzen;
    if (s.abgerufen.empty() || !passt(s.jahr))
        s = bestand.hatLizenztraeger() && passt(bestand.lizenzjahr()) ? standAus(bestand.lizenztraeger(id), bestand.lizenzjahr(), bestand.lizenzstand()) : EsvLizenzstand{};
    if (s.abgerufen.empty() && t.ausEsv && bestand.beantwortet(jahr)) // neu laden hülfe nicht
        return EsvLizenzDialog::tr("Zu %1 (%2) kennt das Programm nur den Lizenzstand %3; für %4 gibt die ESV keinen heraus. Bitte die Turnierleiterlizenz selbst prüfen.")
            .arg(name, id)
            .arg(bestand.lizenzjahr())
            .arg(jahr);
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
    return pruefeAlle({dtvId}, jahr, {}, [antwort = std::move(antwort)](const QString &, const Ergebnis &e) { antwort(e); }) > 0;
}

namespace {
using EsvArt = EsvFehler::Art;
bool aussichtslos(const EsvFehler &f)
{
    return f.art == EsvArt::KeinZugang || f.art == EsvArt::Netz || f.art == EsvArt::Zertifikat || f.art == EsvArt::Anmeldung || f.art == EsvArt::Token
           || f.art == EsvArt::Medientyp || f.art == EsvArt::ProgrammVeraltet;
}

EsvIdPruefer::Ergebnis ausBestand(const EsvBestand &b, const QString &id, int jahr)
{
    EsvIdPruefer::Ergebnis e;
    e.gefragt = jahr;
    if (const EsvLizenztraeger *l = b.lizenztraeger(id)) {
        e.gefunden = true;
        e.daten = *l;
        e.jahr = b.lizenzjahr();
        e.stand = b.lizenzstand();
    }
    return e;
}

// Neue Gesamtliste in den Bestand. Vorhandene Starterlisten bleiben und behalten ihre Frist von sieben Tagen.
EsvBestand mitLizenztraegern(EsvBestand b, const QList<EsvLizenztraeger> &liste, int jahr, int gefragt)
{
    const QDateTime jetzt = QDateTime::currentDateTimeUtc();
    b.setzeLizenztraeger(liste, jahr, gefragt);
    b.lizenzenGeladen = jetzt;
    if (!b.hatNachmelder() || !b.geladen.isValid())
        b.geladen = jetzt;
    speichereEsvBestand(b, bestandSchluessel(true), esvBestandDatei());
    return b;
}
} // namespace

bool EsvIdPruefer::oeffneZugang(bool rueckfrage)
{
    m_grund.clear();
    return richteEsvEin(m_client, rueckfrage, &m_grund);
}

// Die ESV hilft nicht: Es antwortet der Bestand, soweit es einen gibt.
void EsvIdPruefer::antworteOhneEsv(const QStringList &ids, int jahr, const EsvBestand *bestand, const QString &grund, const Antwort &antwort)
{
    Ergebnis fehler;
    fehler.fehler = grund;
    fehler.aussichtslos = true;
    for (const QString &id : ids) {
        const Ergebnis ort = bestand ? ausBestand(*bestand, id, jahr) : Ergebnis{};
        antworteGleich(id, ort.gefunden ? ort : fehler, antwort);
    }
}

int EsvIdPruefer::pruefeAlle(const QStringList &dtvIds, int jahr, const Umfang &umfang, Antwort antwort)
{
    m_grund.clear();
    m_ablehnung.clear();
    QStringList ids;
    for (const QString &x : dtvIds)
        if (const QString id = x.trimmed(); !id.isEmpty())
            ids << id;
    if (ids.isEmpty())
        return 0;
    const EsvBestand bestand = esvBestand();
    const bool listeDa = bestand.hatLizenztraeger() && (jahr <= 0 || bestand.beantwortet(jahr));
    if (ids.size() < 2 || (listeDa && !umfang.frisch))
        return verteile(ids, jahr, umfang, bestand, std::nullopt, antwort);
    if (!oeffneZugang(umfang.rueckfrage))
        return verteile(ids, jahr, umfang, bestand, false, antwort);

    // Ein Abruf für alle statt einer je Person
    const int n = static_cast<int>(ids.size());
    m_offen += n;
    m_laedtListe = true;
    m_client.funktionaere(jahr, [this, ids, n, jahr, umfang, bestand, listeDa, antwort, lauf = m_lauf](const EsvErgebnis<QList<EsvLizenztraeger>> &e) {
        if (lauf != m_lauf)
            return;
        m_laedtListe = false;
        m_offen -= n; // zählt ab hier je Person
        if (e.ok() && !e.wert.isEmpty()) {
            m_ablehnung = e.ablehnung;
            verteile(ids, jahr, umfang, mitLizenztraegern(bestand, e.wert, e.jahr, jahr), true, antwort);
            return;
        }
        if (e.ok() || !aussichtslos(e.fehler)) { // nur die Liste gibt es nicht
            verteile(ids, jahr, umfang, bestand, true, antwort);
            return;
        }
        antworteOhneEsv(ids, jahr, listeDa ? &bestand : nullptr, e.fehler.text, antwort);
    });
    return n;
}

void EsvIdPruefer::antworteGleich(const QString &id, const Ergebnis &e, const Antwort &antwort)
{
    ++m_offen;
    QTimer::singleShot(0, this, [this, id, e, antwort, lauf = m_lauf] {
        if (lauf != m_lauf)
            return;
        --m_offen;
        antwort(id, e);
    });
}

namespace {

EsvIdPruefer::Ergebnis ausAntwort(const EsvErgebnis<EsvLizenztraeger> &e, int jahr)
{
    EsvIdPruefer::Ergebnis r;
    r.jahr = e.jahr;
    r.gefragt = jahr;
    r.ablehnung = e.ablehnung;
    r.stand = QDate::currentDate();
    r.gefunden = e.ok();
    r.unbekannt = !e.ok() && e.fehler.art == EsvArt::NichtGefunden;
    r.fehler = e.ok() ? QString() : e.fehler.text;
    r.aussichtslos = !e.ok() && aussichtslos(e.fehler);
    r.daten = e.wert;
    return r;
}

} // namespace

void EsvIdPruefer::frageEinzeln(const QString &id, int jahr, bool passt, const Ergebnis &ort, const Antwort &antwort)
{
    m_client.funktionaer(id, jahr, [this, id, jahr, passt, ort, antwort, lauf = m_lauf](const EsvErgebnis<EsvLizenztraeger> &e) {
        if (lauf != m_lauf)
            return;
        --m_offen;
        if (passt && !e.ok() && e.fehler.art != EsvArt::NichtGefunden)
            return antwort(id, ort); // ohne Netz: der Bestand
        antwort(id, ausAntwort(e, jahr));
    });
}

int EsvIdPruefer::verteile(const QStringList &ids, int jahr, const Umfang &umfang, const EsvBestand &bestand, std::optional<bool> zugang, const Antwort &antwort)
{
    // Der Bestand antwortet sofort. Für ein anderes Jahr zählt er nicht. Ohne Namen genügt er nur für eine Liste
    // von Personen, deren Name hier schon steht; sonst nur, wenn die ESV nicht hilft.
    int gefragt = 0;
    for (const QString &id : ids) {
        Ergebnis ort = ausBestand(bestand, id, jahr);
        ort.ablehnung = m_ablehnung;
        const bool passt = ort.gefunden && (jahr <= 0 || bestand.beantwortet(jahr));
        const bool genuegt = passt && (!ort.daten.nachname.isEmpty() || (ids.size() > 1 && !umfang.nameFehlt.contains(id)));
        if (!genuegt && !zugang) // erst öffnen, wenn der Bestand nicht reicht
            zugang = oeffneZugang(umfang.rueckfrage);
        if (genuegt || !*zugang) {
            if (!passt)
                continue;
            ++gefragt;
            antworteGleich(id, ort, antwort);
            continue;
        }
        ++m_offen;
        ++gefragt;
        frageEinzeln(id, jahr, passt, ort, antwort);
    }
    return gefragt;
}

void EsvIdPruefer::abbrechen()
{
    ++m_lauf;
    m_offen = 0;
    m_laedtListe = false;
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
        t << (e.anderesJahr() ? e.text() : e.text() + QStringLiteral(" (%1)").arg(e.jahr));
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
    auto *was = new QLabel(tr("Sucht jede Person mit DTV-ID in der Liste der Lizenzträger der ESV; wer dort fehlt, wird einzeln abgefragt. „Stammdaten übernehmen“ schreibt Name, Verein, "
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
    connect(m_abrufen, &QPushButton::clicked, this, [this] { rufeAb(true); });
    connect(m_uebernehmen, &QPushButton::clicked, this, &EsvLizenzDialog::uebernimm);

    fuelle();
    aktualisiere();
    // Erst nach dem Aufbau: der Schlüsselspeicher darf nachfragen.
    QTimer::singleShot(0, this, [this] { rufeAb(false); });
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
    m_abrufen->setEnabled(!laeuft());
    bool etwas = false;
    for (const Zeile &z : m_zeilen)
        etwas = etwas || z.gefunden;
    m_uebernehmen->setEnabled(!laeuft() && etwas);
}

// Leert die Spalten der ESV und sammelt die abzufragenden DTV-IDs.
QStringList EsvLizenzDialog::bereiteAbrufVor(EsvIdPruefer::Umfang &umfang)
{
    QStringList ids;
    for (int z = 0; z < m_zeilen.size(); ++z) {
        m_zeilen[z].gefunden = m_zeilen[z].beantwortet = false;
        for (int s : {NameEsv, VereinEsv, Lizenzen})
            m_tabelle->item(z, s)->setText(QString());
        const QString id = m_tabelle->item(z, DtvId)->text().trimmed();
        setzeStand(z, id.isEmpty() ? tr("keine DTV-ID eingetragen") : tr("wird abgefragt …"), false);
        if (id.isEmpty())
            continue;
        if (!ids.contains(id)) // dieselbe Person kann werten und leiten
            ids << id;
        if (m_tabelle->item(z, Name)->text().trimmed().isEmpty())
            umfang.nameFehlt.insert(id);
    }
    return ids;
}

void EsvLizenzDialog::rufeAb(bool frisch)
{
    if (laeuft())
        return;
    EsvIdPruefer::Umfang umfang{true, frisch, {}};
    const QStringList ids = bereiteAbrufVor(umfang);
    const auto stand = std::make_shared<QDate>();
    const auto jahrhinweis = std::make_shared<QString>();
    m_pruefer.pruefeAlle(ids, m_jahr, umfang, [this, stand, jahrhinweis](const QString &id, const EsvIdPruefer::Ergebnis &e) {
        if (e.stand.isValid() && (!stand->isValid() || e.stand < *stand))
            *stand = e.stand;
        if (e.anderesJahr() && (e.gefunden || e.unbekannt) && (jahrhinweis->isEmpty() || !e.ablehnung.isEmpty()))
            *jahrhinweis = esvJahrhinweis(e.gefragt, e.jahr, e.ablehnung);
        for (int z = 0; z < m_zeilen.size(); ++z)
            if (m_tabelle->item(z, DtvId)->text().trimmed() == id)
                zeigeAntwort(z, e);
        if (!laeuft())
            beende(*stand, *jahrhinweis);
        aktualisiere();
    });
    setzeTextrolle(m_meldung, Farbrolle::Keine);
    m_meldung->setText(m_pruefer.laedtListe() ? tr("Lade die Liste der Lizenzträger aus der ESV …") : QString());
    if (!laeuft())
        beende({}, {});
    aktualisiere();
}

void EsvLizenzDialog::zeigeAntwort(int zeile, const EsvIdPruefer::Ergebnis &e)
{
    Zeile &z = m_zeilen[zeile];
    z.beantwortet = true;
    // Der Stand geht in die Veranstaltung (Datei); Name und Verein erst mit „Stammdaten übernehmen“.
    const auto merke = [&](auto &liste) {
        const QString dtvId = m_tabelle->item(zeile, DtvId)->text().trimmed();
        for (auto &p : liste)
            if (p.id == z.id && qs(p.verbandsId).trimmed() == dtvId)
                m_geaendert = e.merke(p.esvLizenzen) || m_geaendert;
    };
    if (z.richter)
        merke(m_v.wertungsrichter);
    else
        merke(m_v.funktionaere);
    if (!e.gefunden) {
        setzeStand(zeile, !e.unbekannt ? e.fehler : e.anderesJahr() ? mitLizenzjahr(tr("der ESV unbekannt"), e.jahr) : tr("der ESV unbekannt"), true);
        return;
    }
    z.gefunden = true;
    z.daten = e.daten;
    const EsvLizenztraeger &l = e.daten;
    m_tabelle->item(zeile, NameEsv)->setText(QStringList{l.titel, l.vorname, l.nachname}.join(QLatin1Char(' ')).simplified());
    m_tabelle->item(zeile, VereinEsv)->setText(l.club.ltv.name.isEmpty() ? l.club.name : QStringLiteral("%1 (%2)").arg(l.club.name, l.club.ltv.name));
    const auto jahr = [&](const QString &text) { return e.anderesJahr() ? mitLizenzjahr(text, e.jahr) : text; }; // die Spalte nennt das der Veranstaltung
    m_tabelle->item(zeile, Lizenzen)->setText(l.lizenzen.isEmpty() ? QString() : jahr(l.lizenzen.join(QStringLiteral(", "))));
    setzeStand(zeile, l.lizenzen.isEmpty() ? jahr(tr("keine Lizenz")) : tr("abgerufen"), l.lizenzen.isEmpty());
}

void EsvLizenzDialog::beende(const QDate &stand, const QString &jahrhinweis)
{
    const QString grund = m_pruefer.grund();
    bool ohneNamen = false;
    for (int z = 0; z < m_zeilen.size(); ++z) {
        const Zeile &zeile = m_zeilen.at(z);
        ohneNamen = ohneNamen || (zeile.gefunden && zeile.daten.nachname.isEmpty());
        if (!zeile.beantwortet && !m_tabelle->item(z, DtvId)->text().trimmed().isEmpty())
            setzeStand(z, tr("nicht abgefragt"), true); // ohne Zugang und nicht im Bestand
    }
    for (int s : {NameEsv, VereinEsv, Stand})
        m_tabelle->resizeColumnToContents(s);
    QStringList text;
    if (!grund.isEmpty())
        text << grund;
    else
        text << tr("Abruf beendet.");
    if (!jahrhinweis.isEmpty())
        text << jahrhinweis;
    if (stand.isValid())
        text << tr("Stand der ESV: %1. Die Liste der Lizenzträger bleibt sieben Tage auf diesem Rechner, „Erneut abrufen“ lädt sie neu.")
                    .arg(stand.toString(QStringLiteral("dd.MM.yyyy")));
    if (ohneNamen)
        text << tr("Die Liste nennt keine Namen; sie sind nicht verglichen.");
    m_meldung->setText(text.join(QLatin1Char(' ')));
    setzeTextrolle(m_meldung, grund.isEmpty() ? Farbrolle::Keine : Farbrolle::Fehler);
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
    m_pruefer.abbrechen();
    QDialog::reject();
}

} // namespace tz
