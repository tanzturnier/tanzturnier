#include "wdsfturnier.h"
#include "wdsfdialog.h" // richteWdsfEin()

#include "importbericht.h"

#include "abgleich/personenabgleich.h"

#include "anzeigenamen.h"
#include "seiten.h" // anzeigeTitel()
#include "flaggen.h"
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"

#include "kern/regelfassung.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QTime>
#include <QListWidget>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

namespace tz {

QString wdsfErgebnisText(const WdsfImportbericht &b)
{
    if (b.rundenUnveraendert > 0) {
        const QString gleich = WdsfTurnierDialog::tr("Ergebnisse: %n Runde(n) wie bei der WDSF, nichts geändert.", nullptr, b.rundenUnveraendert);
        WdsfImportbericht neue = b;
        neue.rundenUnveraendert = 0;
        if (b.runden > 0)
            return gleich + QLatin1Char(' ') + wdsfErgebnisText(neue);
        return b.abgeschlossen > 0 ? gleich + QLatin1Char(' ') + WdsfTurnierDialog::tr("%n Turnier(e) mit Endergebnis als abgeschlossen übernommen.", nullptr, b.abgeschlossen) : gleich;
    }
    if (b.runden == 0)
        return b.ohneErgebnisse > 0 && b.ohneErgebnisse >= b.turniere ? WdsfTurnierDialog::tr("Ergebnisse: Die WDSF führt noch keine.")
                                                                      : WdsfTurnierDialog::tr("Ergebnisse: keine Runde übernommen.");
    QString text = WdsfTurnierDialog::tr("Ergebnisse: %n Runde(n) mit Wertungen übernommen.", nullptr, b.runden);
    if (b.rundenRoh > 0)
        text += QLatin1Char(' ') + WdsfTurnierDialog::tr("%n davon weichen vom Rundenplan des Regelwerks ab.", nullptr, b.rundenRoh);
    if (b.abgeschlossen > 0)
        text += QLatin1Char(' ') + WdsfTurnierDialog::tr("%n Turnier(e) mit Endergebnis als abgeschlossen übernommen.", nullptr, b.abgeschlossen);
    if (b.plaetzeVerglichen > 0)
        text += QLatin1Char(' ') + WdsfTurnierDialog::tr("Plätze nachgerechnet: %1 von %2 wie bei der WDSF.").arg(b.plaetzeGleich).arg(b.plaetzeVerglichen);
    return text;
}

QString wdsfUebernahmeText(const WdsfImportbericht &b, const WdsfUebernahme &was, bool mitHinweisen)
{
    QStringList z;
    if (was.offizielle) {
        z << (b.gerichtGesetzt ? WdsfTurnierDialog::tr("Wertungsgericht: wird nach der WDSF zugeteilt, %n Wertungsrichter neu in der Liste.",
                                                       nullptr, b.wertungsrichterNeu)
                               : WdsfTurnierDialog::tr("Wertungsgericht: keine Änderung."));
        if (b.offizielleNeu > 0)
            z << WdsfTurnierDialog::tr("Offizielle: %n neu in der Liste.", nullptr, b.offizielleNeu);
    }
    if (was.startliste) {
        z << WdsfTurnierDialog::tr("Startliste: %1 neue Meldungen, davon %2 neu in der Starterliste.").arg(b.meldungen).arg(b.paare);
        if (b.nummernGeaendert > 0)
            z << WdsfTurnierDialog::tr("Startnummern: %n an die WDSF angeglichen.", nullptr, b.nummernGeaendert);
        if (b.ergaenzt > 0)
            z << WdsfTurnierDialog::tr("Bekannte Starter: bei %n MIN, Kennung der WDSF oder Land nachgetragen.", nullptr, b.ergaenzt);
    }
    if (was.ergebnisse) {
        if (b.rundenVerworfen > 0)
            z << WdsfTurnierDialog::tr("Runden: %n durch den Stand der WDSF ersetzt.", nullptr, b.rundenVerworfen);
        z << wdsfErgebnisText(b);
    }
    if (mitHinweisen && !b.hinweise.isEmpty())
        z << QString() << b.hinweise;
    return z.join(QLatin1Char('\n'));
}

void zeigeWdsfBericht(QWidget *eltern, const QString &titel, const QString &zusammenfassung, const QStringList &hinweise)
{
    zeigeImportbericht(eltern, titel, zusammenfassung, punkteAusHinweisen(hinweise));
}

QFormLayout *WdsfTurnierDialog::baueFormular(const Turnier *t, bool nurOffizielle)
{
    auto *form = new QFormLayout;
    m_nummer = new QLineEdit(this);
    m_nummer->setValidator(new QIntValidator(1, 99999999, this));
    m_nummer->setPlaceholderText(tr("Nummer des Wettbewerbs bei der WDSF"));
    if (t && wdsfWettbewerbsnummer(*t) > 0)
        m_nummer->setText(QString::number(wdsfWettbewerbsnummer(*t)));
    form->addRow(tr("Wettbewerb"), m_nummer);
    m_liste = new QComboBox(this);
    m_liste->setMinimumWidth(460);
    m_liste->addItem(tr("Wettbewerbe am Tag des Turniers werden gesucht …"), 0);
    m_liste->setEnabled(false);
    form->addRow(tr("oder wählen"), m_liste);
    m_offizielle = new QCheckBox(tr("Offizielle (Wertungsgericht, Chairperson)"), this);
    m_startliste = new QCheckBox(tr("Startliste (Paare oder Formationen mit Startnummer)"), this);
    m_offizielle->setChecked(true);
    m_startliste->setChecked(!nurOffizielle);
    form->addRow(tr("Übernehmen"), m_offizielle);
    form->addRow(QString(), m_startliste);
    m_ergebnisse = new QCheckBox(tr("Ergebnisse (Runden mit Wertungen, soweit die WDSF sie hat)"), this);
    m_ergebnisse->setToolTip(tr("Für den Wechsel der Software mitten im Turnier: Die bei der WDSF gemeldeten Runden kommen mit Kreuzen, "
                                "Plätzen oder absoluter Wertung ins Turnier, die nächste Runde läuft dann hier."));
    form->addRow(QString(), m_ergebnisse);
    m_ersetzen = new QCheckBox(this);
    m_ersetzen->setVisible(false);
    if (t && !t->runden.empty()) {
        m_ersetzen->setText(tr("Die %n Runde(n), die das Turnier hier schon hat, verwerfen und durch die der WDSF ersetzen", nullptr,
                               static_cast<int>(t->runden.size())));
        form->addRow(QString(), m_ersetzen);
    }
    return form;
}

void WdsfTurnierDialog::verbindeLader()
{
    connect(&m_lader, &WdsfVeranstaltungslader::fortschritt, this, [this](int erledigt, int gesamt) {
        m_fortschritt->setRange(0, gesamt);
        m_fortschritt->setValue(erledigt);
    });
    connect(&m_lader, &WdsfVeranstaltungslader::fehlgeschlagen, this, [this](const QString &text) {
        m_laedt = false;
        m_fortschritt->hide();
        zeige(text, true);
        aktualisiere();
    });
    connect(&m_lader, &WdsfVeranstaltungslader::datenGeladen, this, [this](const WdsfVeranstaltungsdaten &daten) {
        m_laedt = false;
        m_fortschritt->hide();
        const Turnier *t = turnier();
        if (daten.wettbewerbe.isEmpty() || !t)
            return;
        m_daten = daten.wettbewerbe.first();
        // Vorschau auf einer Kopie; übernommen wird später in den dann aktuellen Stand.
        Veranstaltung kopie = m_v;
        WdsfImportbericht b;
        Turnier &ziel = kopie.turniere[static_cast<size_t>(t - m_v.turniere.data())];
        uebernimmWdsf(kopie, ziel, m_daten, auswahl(), b, [this](const QString &land) { return kuerzel(land); },
                      QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
        m_vorschau->setPlainText(wdsfUebernahmeText(b, auswahl()));
        m_geladen = true;
        const WdsfWettbewerb &w = m_daten.wettbewerb;
        zeige(tr("Abgerufen: %1, %2 Offizielle, %3 Teilnehmer.").arg(w.name).arg(m_daten.offizielle.size()).arg(m_daten.teilnehmer.size()));
        aktualisiere();
    });
}

WdsfTurnierDialog::WdsfTurnierDialog(const QString &token, const Veranstaltung &v, int turnierId, QWidget *eltern, bool nurOffizielle)
    : QDialog(eltern), m_v(v), m_turnierId(turnierId), m_lader(m_client)
{
    setWindowTitle(nurOffizielle ? tr("WDSF: Offizielle herunterladen") : tr("WDSF: Offizielle und Startliste übernehmen"));
    richteWdsfEin(m_client, token);
    auto *layout = new QVBoxLayout(this);
    const Turnier *t = turnier();
    const int index = t ? static_cast<int>(t - m_v.turniere.data()) : -1;

    auto *kopf = new QLabel(tr("Turnier: %1").arg(t ? anzeigeTitel(*t, index) : QString()), this);
    setzeTextrolle(kopf, Farbrolle::Keine, true);
    layout->addWidget(kopf);
    auto *erklaerung = new QLabel(tr("Holt Wertungsrichter, Chairperson und gemeldete Paare oder Formationen des Wettbewerbs aus der WDSF-Datenbank. Bekannte "
                                     "Personen, Paare und Teams werden wiedererkannt und ergänzt; niemand wird entfernt oder abgemeldet. Es wird nur "
                                     "gelesen, nichts an die WDSF gesendet."),
                                  this);
    erklaerung->setWordWrap(true);
    layout->addWidget(erklaerung);

    layout->addLayout(baueFormular(t, nurOffizielle));

    auto *zeile = new QHBoxLayout;
    m_abrufen = new QPushButton(tr("Abrufen und vergleichen"), this);
    zeile->addWidget(m_abrufen);
    m_fortschritt = new QProgressBar(this);
    m_fortschritt->hide();
    zeile->addWidget(m_fortschritt, 1);
    zeile->addStretch();
    layout->addLayout(zeile);

    m_vorschau = new QPlainTextEdit(this);
    m_vorschau->setReadOnly(true);
    m_vorschau->setPlaceholderText(tr("Nach dem Abruf steht hier, was sich im Turnier ändern würde."));
    m_vorschau->setMinimumHeight(180);
    layout->addWidget(m_vorschau, 1);
    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    layout->addWidget(m_meldung);

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_uebernehmen = knoepfe->addButton(tr("Übernehmen"), QDialogButtonBox::AcceptRole);
    layout->addWidget(knoepfe);

    const auto veraltet = [this] { // andere Eingabe: die Vorschau gilt nicht mehr
        if (m_laedt)
            return;
        m_geladen = false;
        m_vorschau->clear();
        aktualisiere();
    };
    connect(m_nummer, &QLineEdit::textChanged, this, veraltet);
    connect(m_offizielle, &QCheckBox::toggled, this, veraltet);
    connect(m_startliste, &QCheckBox::toggled, this, veraltet);
    connect(m_ergebnisse, &QCheckBox::toggled, this, veraltet);
    connect(m_ersetzen, &QCheckBox::toggled, this, veraltet);
    connect(m_liste, &QComboBox::activated, this, [this](int i) {
        if (const int id = m_liste->itemData(i).toInt(); id > 0)
            m_nummer->setText(QString::number(id));
    });
    connect(m_abrufen, &QPushButton::clicked, this, &WdsfTurnierDialog::rufeAb);
    connect(m_uebernehmen, &QPushButton::clicked, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &WdsfTurnierDialog::reject);

    verbindeLader();
    aktualisiere();
    QMetaObject::invokeMethod(this, &WdsfTurnierDialog::sucheWettbewerbe, Qt::QueuedConnection);
}

const Turnier *WdsfTurnierDialog::turnier() const
{
    for (const Turnier &t : m_v.turniere)
        if (t.id == m_turnierId)
            return &t;
    return nullptr;
}

WdsfUebernahme WdsfTurnierDialog::auswahl() const
{
    WdsfUebernahme was;
    was.ergebnisse = m_ergebnisse->isChecked();
    was.offizielle = m_offizielle->isChecked() || was.ergebnisse;
    was.startliste = m_startliste->isChecked() || was.ergebnisse;
    was.rundenErsetzen = was.ergebnisse && m_ersetzen->isChecked();
    return was;
}

QString WdsfTurnierDialog::kuerzel(const QString &land) const
{
    const QString eigen = laenderkennung(land.toStdString());
    return eigen.isEmpty() ? m_kuerzel.value(land.toLower()) : eigen;
}

void WdsfTurnierDialog::zeige(const QString &text, bool fehler)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, fehler ? Farbrolle::Fehler : Farbrolle::Keine);
}

void WdsfTurnierDialog::aktualisiere()
{
    const bool erg = m_ergebnisse->isChecked();
    const bool wahl = m_offizielle->isChecked() || m_startliste->isChecked() || erg;
    m_nummer->setEnabled(!m_laedt);
    // Ergebnisse brauchen Paare und Wertungsgericht der WDSF.
    m_offizielle->setEnabled(!m_laedt && !erg);
    m_startliste->setEnabled(!m_laedt && !erg);
    m_ergebnisse->setEnabled(!m_laedt);
    const Turnier *t = turnier();
    m_ersetzen->setVisible(erg && t && !t->runden.empty());
    m_ersetzen->setEnabled(!m_laedt);
    m_abrufen->setEnabled(!m_laedt && wahl && m_nummer->text().toInt() > 0 && turnier());
    m_uebernehmen->setEnabled(!m_laedt && m_geladen);
}

namespace {

struct Treffer {
    QList<WdsfWettbewerb> wettbewerbe;
    bool gruppePasst;
};

// Gleiche Turnierart und Startgruppe; gibt es keine, dann nur gleiche Turnierart.
Treffer passendeWettbewerbe(const QList<WdsfWettbewerb> &alle, const Regelwerk &regeln, const QString &wettbewerbsart, const QString &art, const QString &gruppe)
{
    QList<WdsfWettbewerb> l;
    QList<WdsfWettbewerb> andereGruppe; // z. B. Startgruppe des DTV ohne Entsprechung bei der WDSF
    for (const WdsfWettbewerb &w : alle)
        if (const WdsfArt a = wdsfArtDesWettbewerbs(w, regeln);
            a.wettbewerbsart.empty() ? wdsfWettbewerbsart(w.disziplin) == wettbewerbsart && wdsfTurnierart(w.disziplin) == art
                                     : QString::fromStdString(a.wettbewerbsart) == wettbewerbsart && QString::fromStdString(a.turnierart) == art)
            (wdsfStartgruppe(w.altersgruppe).compare(gruppe, Qt::CaseInsensitive) == 0 ? l : andereGruppe) << w;
    const bool gruppePasst = !l.isEmpty();
    if (!gruppePasst)
        l = andereGruppe;
    return {l, gruppePasst};
}

// Gleicher Ort zuerst.
void nachOrt(QList<WdsfWettbewerb> &l, const QString &ort)
{
    std::stable_sort(l.begin(), l.end(), [&](const WdsfWettbewerb &a, const WdsfWettbewerb &b) {
        const bool ao = a.ort.compare(ort, Qt::CaseInsensitive) == 0, bo = b.ort.compare(ort, Qt::CaseInsensitive) == 0;
        return ao != bo ? ao : a.ort.compare(b.ort, Qt::CaseInsensitive) < 0;
    });
}

} // namespace

void WdsfTurnierDialog::zeigeTreffer(const QList<WdsfWettbewerb> &l, bool gruppePasst, const QString &ort, const QDate &tag)
{
    m_liste->addItem(l.isEmpty() ? tr("Kein passender Wettbewerb am %1 gefunden").arg(tag.toString(datumsmuster(QStringLiteral("dd.MM.yyyy"))))
                                 : tr("%n passende(r) Wettbewerb(e) – bitte wählen", nullptr, static_cast<int>(l.size())),
                     0);
    for (const WdsfWettbewerb &w : l)
        m_liste->addItem(QStringLiteral("%1 (%2) – %3 – %4").arg(w.ort, w.land, w.name).arg(w.id), w.id);
    m_liste->setEnabled(!l.isEmpty());
    // Eingetragene Nummer zeigen; ohne Nummer einen eindeutigen Treffer am Ort vorschlagen.
    const int nummer = m_nummer->text().toInt();
    int amOrt = 0, treffer = -1;
    for (int i = 0; i < l.size(); ++i) {
        if (l.at(i).id == nummer)
            m_liste->setCurrentIndex(i + 1);
        if (l.at(i).ort.compare(ort, Qt::CaseInsensitive) == 0) {
            ++amOrt;
            treffer = i;
        }
    }
    if (nummer == 0 && gruppePasst && (amOrt == 1 || l.size() == 1)) {
        const int i = amOrt == 1 ? treffer : 0;
        m_liste->setCurrentIndex(i + 1);
        m_nummer->setText(QString::number(l.at(i).id));
    }
}

void WdsfTurnierDialog::sucheWettbewerbe()
{
    const auto wdsfGruppe = [](const QString &g) {
        const QString w = wdsfGruppeZurDtvGruppe(g);
        return w.isEmpty() ? g : w;
    };
    const Turnier *t = turnier();
    const QDate tag = QDate::fromString(QString::fromStdString(t && !t->datum.empty() ? t->datum : m_v.datumVon).left(10), Qt::ISODate);
    if (!t || !tag.isValid() || !m_client.hatToken()) {
        m_liste->setItemText(0, tr("Kein Datum am Turnier: bitte die Nummer eintragen."));
        return;
    }
    if (m_kuerzel.isEmpty())
        m_client.laender([this](const WdsfErgebnis<QList<WdsfLand>> &e) {
            for (const WdsfLand &l : e.wert)
                if (const QString k = laenderkennung(l.iso2.toStdString()); !k.isEmpty())
                    m_kuerzel.insert(l.name.toLower(), k);
        });
    WdsfWettbewerbFilter f;
    f.von = f.bis = tag;
    const QString wettbewerbsart = QString::fromStdString(t->wettbewerbsart);
    const QString art = QString::fromStdString(t->turnierart), gruppe = wdsfGruppe(QString::fromStdString(t->startgruppe)),
                  ort = QString::fromStdString(m_v.turnierstaette.ort);
    const Regelwerk regeln = regelnDesTurniers(m_v, *t);
    m_client.wettbewerbe(f, [this, wettbewerbsart, art, gruppe, ort, tag, regeln](const WdsfErgebnis<QList<WdsfWettbewerb>> &e) {
        m_liste->clear();
        if (!e.ok()) {
            m_liste->addItem(tr("Suche fehlgeschlagen: bitte die Nummer eintragen."), 0);
            zeige(e.fehler.text, true);
            return;
        }
        auto [l, gruppePasst] = passendeWettbewerbe(e.wert, regeln, wettbewerbsart, art, gruppe);
        nachOrt(l, ort);
        zeigeTreffer(l, gruppePasst, ort, tag);
    });
}

void WdsfTurnierDialog::rufeAb()
{
    const int id = m_nummer->text().toInt();
    if (m_laedt || id <= 0)
        return;
    m_laedt = true;
    m_geladen = false;
    m_vorschau->clear();
    m_fortschritt->setRange(0, 0);
    m_fortschritt->show();
    zeige(auswahl().startliste ? tr("Rufe ab. Jeder Starter wird einzeln abgerufen; bei großen Feldern dauert das etwas.") : tr("Rufe ab …"));
    aktualisiere();
    const int lauf = ++m_lauf;
    const WdsfUebernahme was = auswahl();
    // Erst der Wettbewerb selbst: Name für die Anzeige, und eine falsche Nummer fällt sofort auf.
    m_client.wettbewerb(id, [this, lauf, was](const WdsfErgebnis<WdsfWettbewerb> &e) {
        if (lauf != m_lauf)
            return;
        if (!e.ok()) {
            m_laedt = false;
            m_fortschritt->hide();
            zeige(e.fehler.text, true);
            aktualisiere();
            return;
        }
        if (const QString grund = turnier() ? wdsfErstEsvGrund(e.wert, *turnier()) : QString(); !grund.isEmpty()) {
            m_laedt = false;
            m_fortschritt->hide();
            zeige(grund, true);
            aktualisiere();
            return;
        }
        m_lader.ladeDaten({}, {e.wert}, was);
    });
}

void WdsfTurnierDialog::reject()
{
    ++m_lauf;
    m_lader.abbrechen();
    QDialog::reject();
}

// --- Alle Turniere der Veranstaltung aktualisieren -----------------------------

namespace {

QString turniername(const Turnier &t)
{
    QStringList teile;
    for (const std::string &x : {t.turnierform, t.startgruppe, t.turnierart})
        if (!x.empty())
            teile << QString::fromStdString(x);
    const QString name = t.titel.empty() ? teile.join(QStringLiteral(" · ")) : QString::fromStdString(t.titel);
    return QStringLiteral("%1 (%2)").arg(name).arg(wdsfWettbewerbsnummer(t));
}

} // namespace

std::vector<int> WdsfAktualisierenDialog::wdsfTurniere(const Veranstaltung &v)
{
    std::vector<int> l;
    for (std::size_t i = 0; i < v.turniere.size(); ++i)
        if (const Turnier &t = v.turniere[i]; wdsfWettbewerbsnummer(t) > 0)
            l.push_back(static_cast<int>(i));
    return l;
}

void WdsfAktualisierenDialog::verbindeLader()
{
    connect(&m_lader, &WdsfVeranstaltungslader::fortschritt, this, [this](int erledigt, int gesamt) {
        m_fortschritt->setRange(0, gesamt);
        m_fortschritt->setValue(erledigt);
    });
    connect(&m_lader, &WdsfVeranstaltungslader::fehlgeschlagen, this, [this](const QString &text) {
        m_laedt = false;
        m_fortschritt->hide();
        zeige(text, true);
        aktualisiere();
    });
    connect(&m_lader, &WdsfVeranstaltungslader::datenGeladen, this, [this](const WdsfVeranstaltungsdaten &daten) {
        m_laedt = false;
        m_fortschritt->hide();
        m_daten = daten;
        m_abgerufen = QTime::currentTime();
        zeigeVorschau();
    });
}

WdsfAktualisierenDialog::WdsfAktualisierenDialog(const QString &token, const Veranstaltung &v, QWidget *eltern)
    : QDialog(eltern), m_v(v), m_lader(m_client)
{
    setWindowTitle(tr("WDSF-Daten aktualisieren"));
    richteWdsfEin(m_client, token);
    auto *layout = new QVBoxLayout(this);
    auto *erklaerung = new QLabel(tr("Holt für die angekreuzten Turniere den aktuellen Stand aus der WDSF-Datenbank: Offizielle, Startliste und "
                                     "die schon gemeldeten Runden mit ihren Wertungen. Es wird nur gelesen, nichts an die WDSF gesendet."),
                                  this);
    erklaerung->setWordWrap(true);
    layout->addWidget(erklaerung);
    m_liste = new QListWidget(this);
    for (int i : wdsfTurniere(v)) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
        auto *item = new QListWidgetItem(turniername(t), m_liste);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Checked);
        item->setData(Qt::UserRole, t.id);
    }
    m_liste->setMaximumHeight(160);
    layout->addWidget(m_liste);
    m_ergebnisse = new QCheckBox(tr("Runden mit Wertungen übernehmen, soweit die WDSF sie hat"), this);
    m_ergebnisse->setChecked(true);
    layout->addWidget(m_ergebnisse);
    m_ersetzen = new QCheckBox(tr("Runden, die ein Turnier hier schon hat, durch den Stand der WDSF ersetzen"), this);
    m_ersetzen->setChecked(true);
    m_ersetzen->setToolTip(tr("Nötig, um einen früher übernommenen Stand zu erneuern. Hat ein Turnier hier mehr Runden als bei der WDSF, "
                              "bleiben seine Runden in jedem Fall stehen."));
    layout->addWidget(m_ersetzen);
    m_abweichende = new QCheckBox(tr("Auch Turniere ersetzen, die hier anders stehen"), this);
    m_abweichende->setToolTip(tr("Eigene Korrekturen, Ausfälle und Disqualifikationen gehen dabei verloren, soweit die WDSF sie nicht hat. "
                                 "Die Vorschau nennt die Startnummern."));
    layout->addWidget(m_abweichende);

    auto *zeile = new QHBoxLayout;
    m_abrufen = new QPushButton(tr("Erneut abrufen"), this);
    zeile->addWidget(m_abrufen);
    m_fortschritt = new QProgressBar(this);
    m_fortschritt->hide();
    zeile->addWidget(m_fortschritt, 1);
    zeile->addStretch();
    layout->addLayout(zeile);
    m_vorschau = new QPlainTextEdit(this);
    m_vorschau->setReadOnly(true);
    m_vorschau->setMinimumSize(600, 240);
    layout->addWidget(m_vorschau, 1);
    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    layout->addWidget(m_meldung);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_uebernehmen = knoepfe->addButton(tr("Übernehmen"), QDialogButtonBox::AcceptRole);
    layout->addWidget(knoepfe);

    const auto veraltet = [this] {
        if (m_laedt)
            return;
        m_geladen = false;
        m_vorschau->clear();
        aktualisiere();
    };
    connect(m_liste, &QListWidget::itemChanged, this, veraltet);
    connect(m_ergebnisse, &QCheckBox::toggled, this, veraltet);
    connect(m_ersetzen, &QCheckBox::toggled, this, veraltet);
    connect(m_abweichende, &QCheckBox::toggled, this, [this] { // ändert nur, was mit den abgerufenen Daten geschieht
        if (m_geladen)
            zeigeVorschau();
    });
    connect(m_abrufen, &QPushButton::clicked, this, &WdsfAktualisierenDialog::rufeAb);
    connect(m_uebernehmen, &QPushButton::clicked, this, &WdsfAktualisierenDialog::uebernimm);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &WdsfAktualisierenDialog::reject);
    verbindeLader();
    m_client.laender([this](const WdsfErgebnis<QList<WdsfLand>> &e) {
        for (const WdsfLand &l : e.wert)
            if (const QString k = laenderkennung(l.iso2.toStdString()); !k.isEmpty())
                m_kuerzel.insert(l.name.toLower(), k);
    });
    aktualisiere();
    QMetaObject::invokeMethod(this, &WdsfAktualisierenDialog::rufeAb, Qt::QueuedConnection);
}

void WdsfAktualisierenDialog::zeigeVorschau()
{
    // Vorschau auf einer Kopie; übernommen wird später in den dann aktuellen Stand.
    Veranstaltung kopie = m_v;
    m_posten.clear();
    m_inDeutschland = 0;
    QStringList text;
    int runden = 0;
    const std::string jetzt = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
    for (const WdsfWettbewerbsdaten &d : m_daten.wettbewerbe)
        for (Turnier &t : kopie.turniere) {
            if (wdsfWettbewerbsnummer(t) != d.wettbewerb.id)
                continue;
            m_inDeutschland += !wdsfErstEsvGrund(d.wettbewerb, t).isEmpty();
            WdsfImportbericht b;
            WdsfUebernahme was = auswahl();
            was.ohneEsv = true; // nur die Vorschau; vor dem Übernehmen kommt die Rückfrage
            uebernimmWdsf(kopie, t, d, was, b, [this](const QString &land) { return kuerzel(land); }, jetzt);
            text << turniername(t) << wdsfUebernahmeText(b, auswahl()) << QString();
            runden += b.runden;
            m_posten << Posten{t.id, d};
            break;
        }
    m_vorschau->setPlainText(text.join(QLatin1Char('\n')));
    m_geladen = !m_posten.isEmpty();
    QString stand = tr("Abgerufen um %1: %2 Turniere, %3 Runden mit Wertungen.")
                        .arg(m_abgerufen.toString(QStringLiteral("HH:mm")))
                        .arg(m_posten.size())
                        .arg(runden);
    if (m_inDeutschland > 0)
        stand += QLatin1Char('\n') + tr("Turniere in Deutschland, die nicht aus der ESV stammen: %1. „Übernehmen“ fragt deshalb nach.").arg(m_inDeutschland);
    zeige(stand, m_inDeutschland > 0);
    aktualisiere();
}

WdsfUebernahme WdsfAktualisierenDialog::auswahl() const
{
    WdsfUebernahme was;
    was.ergebnisse = m_ergebnisse->isChecked();
    was.rundenErsetzen = was.ergebnisse && m_ersetzen->isChecked();
    was.auchAbweichende = was.rundenErsetzen && m_abweichende->isChecked();
    was.ohneEsv = m_ohneEsv;
    return was;
}

QString WdsfAktualisierenDialog::kuerzel(const QString &land) const
{
    const QString eigen = laenderkennung(land.toStdString());
    return eigen.isEmpty() ? m_kuerzel.value(land.toLower()) : eigen;
}

void WdsfAktualisierenDialog::zeige(const QString &text, bool fehler)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, fehler ? Farbrolle::Fehler : Farbrolle::Keine);
}

void WdsfAktualisierenDialog::aktualisiere()
{
    bool wahl = false;
    for (int i = 0; i < m_liste->count(); ++i)
        wahl = wahl || m_liste->item(i)->checkState() == Qt::Checked;
    m_liste->setEnabled(!m_laedt);
    m_ergebnisse->setEnabled(!m_laedt);
    m_ersetzen->setEnabled(!m_laedt && m_ergebnisse->isChecked());
    m_abweichende->setEnabled(m_ersetzen->isEnabled() && m_ersetzen->isChecked());
    m_abrufen->setEnabled(!m_laedt && wahl);
    m_uebernehmen->setEnabled(!m_laedt && m_geladen);
}

void WdsfAktualisierenDialog::rufeAb()
{
    if (m_laedt)
        return;
    QList<WdsfWettbewerb> wettbewerbe;
    for (int i = 0; i < m_liste->count(); ++i) {
        if (m_liste->item(i)->checkState() != Qt::Checked)
            continue;
        for (const Turnier &t : m_v.turniere)
            if (t.id == m_liste->item(i)->data(Qt::UserRole).toInt()) {
                WdsfWettbewerb w;
                w.id = wdsfWettbewerbsnummer(t);
                wettbewerbe << w;
            }
    }
    if (wettbewerbe.isEmpty()) {
        zeige(tr("Kein Turnier dieser Veranstaltung trägt eine Wettbewerbsnummer der WDSF."), true);
        return;
    }
    m_laedt = true;
    m_geladen = false;
    m_vorschau->clear();
    m_fortschritt->setRange(0, 0);
    m_fortschritt->show();
    zeige(tr("Rufe ab. Jeder Starter wird einzeln abgerufen; bei großen Feldern dauert das etwas."));
    aktualisiere();
    m_lader.ladeDaten({}, wettbewerbe, auswahl());
}

void WdsfAktualisierenDialog::uebernimm()
{
    if (m_inDeutschland > 0
        && !Systemmeldung::bestaetige(this, tr("Ohne die ESV aktualisieren?"),
                                      tr("Turniere in Deutschland, die nicht aus der ESV stammen: %1.\n\n"
                                         "Vorgesehen ist, sie zuerst über „Aus der ESV …“ anzulegen. Ohne die ESV lassen sich ihre Ergebnisse "
                                         "nicht an die ESV senden.\n\n"
                                         "Daten der WDSF trotzdem übernehmen?").arg(m_inDeutschland),
                                      tr("Trotzdem übernehmen"), QMessageBox::Warning))
        return;
    m_ohneEsv = m_inDeutschland > 0;
    accept();
}

void WdsfAktualisierenDialog::reject()
{
    m_lader.abbrechen();
    QDialog::reject();
}

} // namespace tz
