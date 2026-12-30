#include "wdsflizenzen.h"

#include "esvlizenzen.h" // leitungslizenzErsatz()
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "seiten.h" // anzeigeTitel()
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "wdsfdialog.h" // ladeWdsfToken(), richteWdsfEin()

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QRadioButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {
QTableWidget *liste(QWidget *eltern, const QStringList &kopf, int breit)
{
    auto *t = new QTableWidget(0, static_cast<int>(kopf.size()), eltern);
    t->setHorizontalHeaderLabels(kopf);
    t->verticalHeader()->hide();
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setWordWrap(true);
    t->horizontalHeader()->setSectionResizeMode(breit, QHeaderView::Stretch);
    return t;
}
QString datum(const QDate &d)
{
    return d.toString(datumsmuster(QStringLiteral("dd.MM.yyyy")));
}
} // namespace

WdsfLizenzDialog::WdsfLizenzDialog(const QString &token, const Veranstaltung &v, QWidget *eltern, const QString &datei)
    : QDialog(eltern), m_v(v), m_datei(datei.isEmpty() ? wdsfBestandDatei() : datei)
{
    setWindowTitle(tr("WDSF: Bestand und Lizenzen"));
    richteWdsfEin(m_client, token);
    auto *layout = new QVBoxLayout(this);

    auto *kopf = new QHBoxLayout;
    m_stand = new QLabel(this);
    m_stand->setWordWrap(true);
    kopf->addWidget(m_stand, 1);
    m_laden = new QPushButton(tr("Bestand herunterladen"), this);
    m_laden->setToolTip(tr("Holt alle aktiven Personen mit ihren Lizenzen und alle aktiven Paare von der WDSF und legt sie auf diesem "
                           "Rechner ab. Der Bestand gilt %1 Tage; in dieser Zeit laufen Prüfung und Suche ohne Internet.")
                            .arg(WdsfBestand::gueltigTage));
    kopf->addWidget(m_laden);
    layout->addLayout(kopf);

    auto *reiter = new QTabWidget(this);
    layout->addWidget(reiter, 1);

    auto *pruefseite = new QWidget(this);
    auto *pl = new QVBoxLayout(pruefseite);
    auto *zeile = new QHBoxLayout;
    m_offline = new QRadioButton(tr("gegen den heruntergeladenen Bestand (ohne Internet)"), pruefseite);
    m_online = new QRadioButton(tr("online bei der WDSF, mit Ablaufdatum und Sperren"), pruefseite);
    m_online->setToolTip(tr("Fragt jede Person und jedes Paar einzeln ab. Das dauert bei einer großen Veranstaltung einige Minuten."));
    m_offline->setChecked(true);
    zeile->addWidget(m_offline);
    zeile->addWidget(m_online);
    zeile->addStretch();
    m_pruefen = new QPushButton(tr("Prüfen"), pruefseite);
    zeile->addWidget(m_pruefen);
    pl->addLayout(zeile);
    m_nurAuffaellige = new QCheckBox(tr("nur Auffälligkeiten zeigen"), pruefseite);
    m_nurAuffaellige->setChecked(true);
    pl->addWidget(m_nurAuffaellige);
    m_tabelle = liste(pruefseite, {tr("Turnier"), tr("Nr."), tr("Wer"), tr("Als"), tr("Befund")}, 4);
    m_tabelle->setMinimumSize(820, 340);
    pl->addWidget(m_tabelle, 1);
    m_uebersicht = new QLabel(pruefseite);
    m_uebersicht->setWordWrap(true);
    pl->addWidget(m_uebersicht);
    reiter->addTab(pruefseite, tr("Lizenzen prüfen"));

    auto *suchseite = new QWidget(this);
    auto *sl = new QVBoxLayout(suchseite);
    m_suche = new QLineEdit(suchseite);
    m_suche->setPlaceholderText(tr("Name, MIN oder Paarkennung"));
    m_suche->setClearButtonEnabled(true);
    sl->addWidget(m_suche);
    m_treffer = liste(suchseite, {tr("Art"), tr("Name"), tr("MIN / Kennung"), tr("Land"), tr("Altersgruppe"), tr("Lizenzen / Division")}, 1);
    sl->addWidget(m_treffer, 1);
    reiter->addTab(suchseite, tr("Im Bestand suchen"));

    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    layout->addWidget(m_meldung);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Close, this);
    m_eintragen = knoepfe->addButton(tr("Gefundene MIN und Paarkennungen eintragen"), QDialogButtonBox::AcceptRole);
    layout->addWidget(knoepfe);

    connect(m_laden, &QPushButton::clicked, this, &WdsfLizenzDialog::ladeBestand);
    connect(m_pruefen, &QPushButton::clicked, this, &WdsfLizenzDialog::pruefe);
    connect(m_offline, &QRadioButton::toggled, this, &WdsfLizenzDialog::stelleKnoepfe);
    connect(m_nurAuffaellige, &QCheckBox::toggled, this, &WdsfLizenzDialog::fuelle);
    connect(m_suche, &QLineEdit::textChanged, this, &WdsfLizenzDialog::suche);
    connect(m_eintragen, &QPushButton::clicked, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);

    QString grund;
    ladeWdsfBestand(m_bestand, m_datei, &grund);
    zeigeStand();
    if (!grund.isEmpty())
        zeige(grund, true);
    if (wdsfTurniereZurPruefung(m_v).isEmpty())
        zeige(tr("Diese Veranstaltung hat kein WDSF-Turnier. Die Suche im Bestand geht trotzdem."));
    else if (!m_bestand.leer() && !m_bestand.abgelaufen())
        pruefe();
    stelleKnoepfe();
}

void WdsfLizenzDialog::zeige(const QString &text, bool fehler)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, fehler ? Farbrolle::Fehler : Farbrolle::Keine);
}

void WdsfLizenzDialog::zeigeStand()
{
    const QLocale l;
    if (m_bestand.leer()) {
        m_stand->setText(tr("Auf diesem Rechner liegt noch kein Bestand der WDSF."));
        setzeTextrolle(m_stand, Farbrolle::Keine);
        return;
    }
    const QString zahlen = tr("%1 Personen, %2 Paare").arg(l.toString(m_bestand.personen.size()), l.toString(m_bestand.paare.size()));
    const bool alt = m_bestand.abgelaufen();
    m_stand->setText((alt ? tr("WDSF-Bestand vom %1 (%2) ist abgelaufen: gültig war er bis %3. Bitte neu herunterladen.")
                          : tr("WDSF-Bestand vom %1 (%2), gültig bis %3."))
                         .arg(m_bestand.stand.toString(datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm"))), zahlen, datum(m_bestand.gueltigBis())));
    setzeTextrolle(m_stand, alt ? Farbrolle::Fehler : Farbrolle::Keine);
}

void WdsfLizenzDialog::stelleKnoepfe()
{
    const bool turniere = !wdsfTurniereZurPruefung(m_v).isEmpty();
    const bool bestandGut = !m_bestand.leer() && !m_bestand.abgelaufen();
    m_laden->setEnabled(!m_laedt);
    m_pruefen->setEnabled(!m_laedt && turniere && (m_online->isChecked() || bestandGut));
    m_pruefen->setToolTip(turniere && !m_online->isChecked() && !bestandGut ? tr("Dafür zuerst den Bestand herunterladen.") : QString());
    m_eintragen->setEnabled(!m_laedt && m_pruefung.vorschlaege > 0);
    m_suche->setEnabled(!m_bestand.leer());
}

void WdsfLizenzDialog::ladeBestand()
{
    if (m_laedt)
        return;
    m_laedt = true;
    stelleKnoepfe();
    auto *lader = new WdsfBestandLader(&m_client, this);
    connect(lader, &WdsfBestandLader::fortschritt, this, [this](const QString &t) { zeige(t); });
    connect(lader, &WdsfBestandLader::fertig, this, [this, lader](bool ok, const QString &fehler) {
        lader->deleteLater();
        m_laedt = false;
        QString grund;
        if (!ok) {
            zeige(fehler, true);
        } else {
            m_bestand = lader->bestand();
            m_bestand.indiziere();
            if (speichereWdsfBestand(m_bestand, m_datei, &grund))
                zeige(tr("Bestand heruntergeladen und gespeichert."));
            else
                zeige(grund, true);
            zeigeStand();
            suche();
        }
        stelleKnoepfe();
        if (ok && m_offline->isChecked() && !wdsfTurniereZurPruefung(m_v).isEmpty())
            pruefe();
    });
    lader->lade();
}

void WdsfLizenzDialog::pruefe()
{
    if (m_laedt)
        return;
    if (!m_online->isChecked()) {
        m_pruefung = pruefeWdsfLizenzen(m_v, {}, m_bestand);
        fuelle();
        stelleKnoepfe();
        return;
    }
    m_laedt = true;
    stelleKnoepfe();
    auto *abruf = new WdsfLizenzabruf(&m_client, this);
    connect(abruf, &WdsfLizenzabruf::fortschritt, this, [this](int erledigt, int gesamt) { zeige(tr("Frage die WDSF: %1 von %2 …").arg(erledigt).arg(gesamt)); });
    connect(abruf, &WdsfLizenzabruf::fertig, this, [this, abruf](bool ok, const QString &fehler) {
        abruf->deleteLater();
        m_laedt = false;
        if (ok) {
            m_pruefung = pruefeWdsfLizenzen(m_v, {}, abruf->bestand());
            fuelle();
            zeige(QString());
        } else {
            zeige(tr("Die Onlineprüfung ist nicht durchgelaufen: %1").arg(fehler), true);
        }
        stelleKnoepfe();
    });
    abruf->lade(m_v, {});
}

void WdsfLizenzDialog::fuelle()
{
    QHash<int, QString> titel;
    for (size_t i = 0; i < m_v.turniere.size(); ++i)
        titel.insert(m_v.turniere[i].id, anzeigeTitel(m_v.turniere[i], static_cast<int>(i)));
    m_tabelle->setRowCount(0);
    for (const WdsfLizenzbefund &f : m_pruefung.befunde) {
        if (m_nurAuffaellige->isChecked() && f.stufe == WdsfBefundstufe::InOrdnung && !f.hatVorschlag())
            continue;
        const int z = m_tabelle->rowCount();
        m_tabelle->insertRow(z);
        QStringList text = f.texte;
        if (!f.paarId.isEmpty())
            text << tr("Paarkennung %1 kann eingetragen werden.").arg(f.paarId);
        if (text.isEmpty())
            text << tr("in Ordnung");
        const QStringList spalten{titel.value(f.turnierId), f.startnummer > 0 ? QString::number(f.startnummer) : QString(), f.wer, f.rolle,
                                  text.join(QLatin1Char('\n'))};
        for (int s = 0; s < spalten.size(); ++s) {
            auto *item = new QTableWidgetItem(spalten.at(s));
            if (f.stufe == WdsfBefundstufe::Fehler && s == 4)
                item->setForeground(farbe(Farbrolle::Fehler));
            m_tabelle->setItem(z, s, item);
        }
    }
    m_tabelle->resizeColumnsToContents();
    m_tabelle->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    m_tabelle->resizeRowsToContents();
    QStringList teile{tr("%1 geprüft: %2 mit Fehler, %3 mit Hinweis.").arg(m_pruefung.geprueft).arg(m_pruefung.fehler).arg(m_pruefung.hinweise)};
    if (m_pruefung.vorschlaege > 0)
        teile << tr("Für %1 Starter stehen fehlende MIN oder Paarkennungen im Bestand.").arg(m_pruefung.vorschlaege);
    if (m_pruefung.teams > 0)
        teile << tr("%1 Formationen sind nicht geprüft: Der Bestand führt keine Teams.").arg(m_pruefung.teams);
    m_uebersicht->setText(teile.join(QLatin1Char(' ')));
    setzeTextrolle(m_uebersicht, m_pruefung.fehler > 0 ? Farbrolle::Fehler : Farbrolle::Keine);
}

void WdsfLizenzDialog::suche()
{
    m_treffer->setRowCount(0);
    const QString text = m_suche->text().trimmed();
    if (text.size() < 2)
        return;
    const auto zeile = [&](const QStringList &spalten) {
        const int z = m_treffer->rowCount();
        m_treffer->insertRow(z);
        for (int s = 0; s < spalten.size(); ++s)
            m_treffer->setItem(z, s, new QTableWidgetItem(spalten.at(s)));
    };
    for (const WdsfPaar *p : m_bestand.suchePaare(text, 100))
        zeile({tr("Paar"), p->name, QStringLiteral("%1 · %2 / %3").arg(p->id).arg(p->minHerr).arg(p->minDame), p->land, p->altersgruppe, p->division});
    for (const WdsfPerson *p : m_bestand.suchePersonen(text, 100)) {
        QStringList l;
        for (const WdsfLizenz &x : p->lizenzen)
            l << (x.division.isEmpty() ? x.art : QStringLiteral("%1 (%2)").arg(x.art, x.division));
        zeile({tr("Person"), p->name, QString::number(p->min), p->land, p->altersgruppe, l.join(QStringLiteral(", "))});
    }
    m_treffer->resizeColumnsToContents();
    m_treffer->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
}

void warneDjLizenz(QWidget *eltern, const Veranstaltung &v, const Turnier &t, const Rollen &vorher, const QString &datei)
{
    if (verbandDesTurniers(t) != Verband::WDSF) // nur WDSF
        return;
    // Kleine Veranstaltung nur mit den neuen DJs: So gilt dieselbe Prüfung wie im Dialog.
    Turnier probe;
    probe.id = t.id;
    probe.turnierform = t.turnierform;
    probe.zulassung = t.zulassung;
    probe.datum = t.datum;
    QStringList texte;
    for (int id : t.rollen.musikIds) {
        if (std::find(vorher.musikIds.begin(), vorher.musikIds.end(), id) != vorher.musikIds.end())
            continue;
        const Funktionaer *f = findeFunktionaer(v, id);
        if (f && QString::fromStdString(verbandsnummer(*f, t)).trimmed().toInt() <= 0)
            texte << WdsfLizenzDialog::tr("%1 hat keine WDSF-ID (MIN). Ob eine Lizenz als DJ vorliegt, lässt sich nicht prüfen.")
                         .arg(QString::fromStdString(f->name));
        else if (f)
            probe.rollen.musikIds.push_back(id);
    }
    const QString ort = datei.isEmpty() ? wdsfBestandDatei() : datei;
    WdsfBestand bestand;
    if (!probe.rollen.musikIds.empty() && QFile::exists(ort) && ladeWdsfBestand(bestand, ort) && !bestand.abgelaufen()) {
        Veranstaltung w;
        w.funktionaere = v.funktionaere;
        w.turniere.push_back(probe);
        for (const WdsfLizenzbefund &b : pruefeWdsfLizenzen(w, {}, bestand).befunde)
            texte << b.texte;
    }
    if (texte.isEmpty())
        return;
    if (leitungslizenzErsatz())
        return leitungslizenzErsatz()(texte.join(QLatin1Char('\n')));
    Systemmeldung::warning(eltern, WdsfLizenzDialog::tr("DJ-Lizenz prüfen"), texte.join(QLatin1Char('\n')));
}

// --- Lizenzstand an der Person ---------------------------------------------------

namespace {
QDate tagAus(const std::string &s)
{
    return QDate::fromString(QString::fromStdString(s).left(10), Qt::ISODate);
}
std::string iso(const QDate &d)
{
    return d.isValid() ? d.toString(Qt::ISODate).toStdString() : std::string();
}
bool istAktiv(const WdsfLizenzeintrag &l, const QDate &tag)
{
    const QDate bis = tagAus(l.gueltigBis);
    return (l.status.empty() || QString::fromStdString(l.status).compare(QLatin1String("Active"), Qt::CaseInsensitive) == 0)
           && (!bis.isValid() || bis >= tag);
}
QString lizenzname(const WdsfLizenzeintrag &l)
{
    const QString art = QString::fromStdString(l.art);
    return l.division.empty() ? art : QStringLiteral("%1 (%2)").arg(art, QString::fromStdString(l.division));
}
WdsfLizenzstand standAus(const WdsfPerson &p, int min, const QDate &abgerufen)
{
    WdsfLizenzstand s;
    s.min = min;
    s.abgerufen = iso(abgerufen);
    for (const WdsfLizenz &l : p.lizenzen)
        s.lizenzen.push_back({l.art.toStdString(), l.status.toStdString(), l.division.toStdString(), iso(l.gueltigBis), iso(l.ranglisteGesperrtBis),
                              iso(l.meisterschaftGesperrtBis)});
    return s;
}
} // namespace

QDate wdsfLizenztag(const Veranstaltung &v)
{
    for (const std::string *s : {&v.datumBis, &v.datumVon})
        if (const QDate d = tagAus(*s); d.isValid())
            return d;
    return QDate::currentDate();
}

QString wdsfLizenztext(const WdsfLizenzstand &l, const QDate &tag)
{
    if (l.abgerufen.empty())
        return {};
    if (l.unbekannt)
        return WdsfLizenzDialog::tr("der WDSF unbekannt");
    QStringList aktive, uebrige;
    for (const WdsfLizenzeintrag &x : l.lizenzen) {
        if (istAktiv(x, tag))
            aktive << lizenzname(x);
        else if (const QDate bis = tagAus(x.gueltigBis); bis.isValid() && bis < tag)
            uebrige << WdsfLizenzDialog::tr("%1 – gültig nur bis %2").arg(lizenzname(x), datum(bis));
        else
            uebrige << QStringLiteral("%1 – %2").arg(lizenzname(x), QString::fromStdString(x.status));
    }
    if (aktive.isEmpty())
        aktive << WdsfLizenzDialog::tr("keine aktive Lizenz");
    aktive << uebrige;
    aktive.removeDuplicates();
    return aktive.join(QStringLiteral(", "));
}

QString wdsfLizenzherkunft(const WdsfLizenzstand &l)
{
    if (l.abgerufen.empty())
        return WdsfLizenzDialog::tr("Noch nicht bei der WDSF abgefragt.");
    QStringList t{WdsfLizenzDialog::tr("Stand der WDSF vom %1. Seither kann sich etwas geändert haben.").arg(datum(tagAus(l.abgerufen)))};
    for (const WdsfLizenzeintrag &x : l.lizenzen) {
        QStringList teile{lizenzname(x)};
        if (!x.status.empty())
            teile << QString::fromStdString(x.status);
        if (const QDate d = tagAus(x.gueltigBis); d.isValid())
            teile << WdsfLizenzDialog::tr("gültig bis %1").arg(datum(d));
        if (const QDate d = tagAus(x.ranglisteGesperrtBis); d.isValid())
            teile << WdsfLizenzDialog::tr("für Ranglistenturniere gesperrt bis %1").arg(datum(d));
        if (const QDate d = tagAus(x.meisterschaftGesperrtBis); d.isValid())
            teile << WdsfLizenzDialog::tr("für Meisterschaften und Cups gesperrt bis %1").arg(datum(d));
        t << teile.join(QStringLiteral(", "));
    }
    t.removeDuplicates();
    return t.join(QLatin1Char('\n'));
}

bool wdsfLizenzAuffaellig(const WdsfLizenzstand &l, const QDate &tag)
{
    return !l.abgerufen.empty()
           && (l.unbekannt || std::none_of(l.lizenzen.begin(), l.lizenzen.end(), [&](const WdsfLizenzeintrag &x) { return istAktiv(x, tag); }));
}

WdsfLizenzstand wdsfOhneAthlet(const WdsfLizenzstand &l)
{
    WdsfLizenzstand r = l;
    std::erase_if(r.lizenzen, [](const WdsfLizenzeintrag &x) {
        return QString::fromStdString(x.art).trimmed().compare(QLatin1String("Athlete"), Qt::CaseInsensitive) == 0;
    });
    return r;
}

QString wdsfAmtslizenztext(const WdsfLizenzstand &l, const QDate &tag)
{
    const WdsfLizenzstand r = wdsfOhneAthlet(l);
    if (!r.abgerufen.empty() && !r.unbekannt && r.lizenzen.empty())
        return WdsfLizenzDialog::tr("keine aktive Offiziellenlizenz");
    return wdsfLizenztext(r, tag);
}

bool wdsfAmtslizenzAuffaellig(const WdsfLizenzstand &l, const QDate &tag)
{
    const WdsfLizenzstand r = wdsfOhneAthlet(l);
    return (r.unbekannt || !r.lizenzen.empty()) && wdsfLizenzAuffaellig(r, tag);
}

WdsfPerson wdsfPersonAus(const WdsfLizenzstand &l, const QString &name)
{
    WdsfPerson p;
    p.min = l.min;
    p.name = name;
    for (const WdsfLizenzeintrag &x : l.lizenzen) {
        WdsfLizenz z;
        z.art = QString::fromStdString(x.art);
        z.status = QString::fromStdString(x.status);
        z.division = QString::fromStdString(x.division);
        z.gueltigBis = tagAus(x.gueltigBis);
        z.ranglisteGesperrtBis = tagAus(x.ranglisteGesperrtBis);
        z.meisterschaftGesperrtBis = tagAus(x.meisterschaftGesperrtBis);
        p.lizenzen << z;
    }
    return p;
}

WdsfPrueferErsatz &wdsfPrueferErsatz()
{
    static WdsfPrueferErsatz e;
    return e;
}

QString WdsfMinPruefer::Ergebnis::text(const QDate &tag, bool amt) const
{
    if (stand.abgerufen.empty())
        return fehler;
    const QString t = amt ? wdsfAmtslizenztext(stand, tag) : wdsfLizenztext(stand, tag);
    return ausBestand ? WdsfLizenzDialog::tr("%1 (aus dem Bestand vom %2)").arg(t, datum(tagAus(stand.abgerufen))) : t;
}

WdsfMinPruefer::WdsfMinPruefer(QObject *eltern) : QObject(eltern)
{
    if (const QUrl basis = wdsfPrueferErsatz().basis; !basis.isEmpty()) {
        m_client.setzeBasis(basis);
        m_client.setzeAbstaende(0, 0, 0, 0, 5000);
    }
}

const WdsfBestand *WdsfMinPruefer::bestand()
{
    if (!m_bestandGelesen) {
        m_bestandGelesen = true;
        const QString ort = wdsfPrueferErsatz().bestand.isEmpty() ? wdsfBestandDatei() : wdsfPrueferErsatz().bestand;
        auto b = std::make_unique<WdsfBestand>();
        if (QFile::exists(ort) && ladeWdsfBestand(*b, ort) && !b->leer() && !b->abgelaufen())
            m_bestand = std::move(b);
    }
    return m_bestand.get();
}

WdsfMinPruefer::Ergebnis WdsfMinPruefer::ausBestand(int min)
{
    // Der Bestand führt alle aktiven Personen: Wer fehlt, hat keine aktive Lizenz.
    Ergebnis r;
    r.ausBestand = true;
    if (const WdsfPerson *p = m_bestand->person(min)) {
        r.gefunden = true;
        r.daten = *p;
    }
    r.stand = standAus(r.daten, min, m_bestand->stand.date());
    return r;
}

namespace {
// Wertungsrichter und Turnierleitung fragen oft gleichzeitig: Den Bestand lädt nur einer, der andere wartet.
// Beide Seiten gehören demselben Fenster und verschwinden zusammen.
QPointer<WdsfMinPruefer> &bestandsholer()
{
    static QPointer<WdsfMinPruefer> p;
    return p;
}
} // namespace

void WdsfMinPruefer::oeffne(bool rueckfrage)
{
    if (m_offen > 0) // Ein neues Token verwirft laufende Anfragen
        return;
    m_bestandGelesen = false; // vielleicht inzwischen neu geladen oder abgelaufen
    m_bestand.reset();
    m_token = ladeWdsfToken(rueckfrage).trimmed();
    richteWdsfEin(m_client, m_token); // jedes Mal: Der Schalter fürs Aufzeichnen kann sich geändert haben
}

void WdsfMinPruefer::sorgeFuerBestand(bool rueckfrage, std::function<void()> dann)
{
    oeffne(rueckfrage);
    if (m_token.isEmpty() || bestand())
        return dann();
    ++m_offen;
    const auto weiter = [this, lauf = m_lauf, dann = std::move(dann)] {
        if (lauf != m_lauf)
            return;
        --m_offen;
        dann();
    };
    if (WdsfMinPruefer *anderer = bestandsholer(); anderer && anderer != this) {
        connect(anderer, &WdsfMinPruefer::bestandVersucht, this, weiter, Qt::SingleShotConnection);
        return;
    }
    bestandsholer() = this;
    m_lader = new WdsfBestandLader(&m_client, this);
    connect(m_lader, &WdsfBestandLader::fertig, this, [this, weiter](bool ok) {
        if (ok)
            speichereWdsfBestand(m_lader->bestand(), wdsfPrueferErsatz().bestand.isEmpty() ? wdsfBestandDatei() : wdsfPrueferErsatz().bestand);
        m_lader->deleteLater();
        m_lader = nullptr;
        bestandsholer() = nullptr;
        m_bestandGelesen = false;
        weiter();
        emit bestandVersucht();
    });
    m_lader->lade();
}

void WdsfMinPruefer::abbrechen()
{
    ++m_lauf;
    m_client.abbrechen();
    if (m_lader) { // sein Rückruf kommt nicht mehr
        m_lader->deleteLater();
        m_lader = nullptr;
        bestandsholer() = nullptr;
        emit bestandVersucht();
    }
    m_offen = 0;
    m_bestand.reset();
    m_bestandGelesen = false;
}

bool WdsfMinPruefer::pruefe(int min, bool rueckfrage, std::function<void(const Ergebnis &)> antwort, bool bestandZuerst)
{
    if (min <= 0)
        return false;
    oeffne(rueckfrage);
    const auto fertig = [this, lauf = m_lauf, antwort = std::move(antwort)](const Ergebnis &e) {
        if (lauf != m_lauf)
            return;
        if (--m_offen == 0) {
            m_bestand.reset();
            m_bestandGelesen = false;
        }
        antwort(e);
    };
    if (m_token.isEmpty() && !bestand())
        return false;
    if ((m_token.isEmpty() || bestandZuerst) && bestand()) {
        if (const Ergebnis e = ausBestand(min); m_token.isEmpty() || wdsfOhneAthlet(e.stand).lizenzen.empty()) {
            ++m_offen;
            QTimer::singleShot(0, this, [fertig, e] { fertig(e); });
            return true;
        }
    }
    ++m_offen;
    m_client.person(min, [this, min, fertig](const WdsfErgebnis<WdsfPerson> &e) {
        using Art = WdsfFehler::Art;
        const Art art = e.fehler.art;
        Ergebnis r;
        if (e.ok() && e.wert.min > 0) {
            r.gefunden = true;
            r.daten = e.wert;
            r.stand = standAus(e.wert, min, QDate::currentDate());
        } else if (art == Art::NichtGefunden) {
            r.unbekannt = true;
            r.stand = standAus({}, min, QDate::currentDate());
            r.stand.unbekannt = true;
        } else if ((art == Art::Netz || art == Art::Server || art == Art::ZuVieleAnfragen) && bestand()) {
            r = ausBestand(min);
        } else {
            r.fehler = e.ok() ? WdsfLizenzDialog::tr("Die Antwort der WDSF nennt keine Person.") : e.fehler.text;
            r.aussichtslos = art == Art::Netz || art == Art::Zertifikat || art == Art::Token || art == Art::Verboten || art == Art::ZuVieleAnfragen;
        }
        fertig(r);
    });
    return true;
}

} // namespace tz
