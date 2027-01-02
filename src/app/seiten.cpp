#include "seiten.h"
#include "app/expertenmodus.h"
#include "app/paarsperre.h"
#include "tabellenaufbau.h"
#include "esvlizenzen.h"
#include "einstellungsseiten.h"
#include "gestaltung.h"
#include "ordner.h"
#include "wdsflizenzen.h"
#include "startnummerndialog.h"

#include "anzeigenamen.h"
#include "sprache.h"
#include "systemfarben.h"
#include "umbruchzeile.h"
#include "ablaufplanansicht.h"
#include "starterbezeichnung.h"
#include <QIntValidator>
#include <QScrollArea>
#include <QScopeGuard>
#include <QFileDialog>
#include "daten/regelwerkdatei.h"
#include "nativ/formspiegel.h"

#include "abgleich/personenabgleich.h"
#include "kern/auslosung.h"
#include "kern/nachtrag.h"
#include "kern/personalplan.h"
#include "kern/satz.h"
#include "kern/testmodus.h"
#include "kern/ablauf.h"
#include "kern/engine.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/fundstellen.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/skating.h"
#include "kern/startgeld.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"
#include "server/monitorfolge.h"
#include "runden.h"
#include "chairfreigabe.h"
#include "systemmeldung.h"

#include <QApplication>
#include <QHash>
#include <QPainter>
#include <QPixmap>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDateTime>
#include <QInputDialog>
#include <QIntValidator>
#include <QKeySequence>
#include <QLocale>
#include <QStyle>
#include <QToolButton>
#include <QTimeEdit>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <tuple>
#include <utility>
#include <cmath>
#include <map>
#include <numeric>
#include <set>

namespace tz {

// ---------------------------------------------------------------------------
// Hilfsfunktionen
// ---------------------------------------------------------------------------

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }
std::string ss(const QString &s) { return s.trimmed().toStdString(); }

bool hatWertungen(const Runde &r) { return !ohneWertungen(r); }

QString tanzKuerzel(const std::string &name)
{
    const QString kurz = anzeigeTanzkuerzel(name);
    return kurz.isEmpty() ? qs(name).left(3) : kurz;
}

QTableWidgetItem *festesItem(const QString &text, Qt::Alignment ausrichtung = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *i = new QTableWidgetItem(text);
    i->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    i->setTextAlignment(ausrichtung);
    return i;
}

// Doppelte/fehlerhafte Eingaben: Zellhintergrund aus der Farbtabelle.
QColor fehlerFarbe() { return markierung(Farbrolle::Fehler, 90); }

} // namespace

Runde *endrunde(Turnier &t)
{
    const int i = indexDerPlatzierungsrunde(t);
    return i < 0 ? nullptr : &t.runden[static_cast<std::size_t>(i)];
}

const Runde *endrunde(const Turnier &t)
{
    return endrunde(const_cast<Turnier &>(t));
}

QString tagFilterText(const std::string &iso)
{
    const QDate d = QDate::fromString(qs(iso), Qt::ISODate);
    return d.isValid() ? anzeigeLocale().toString(d, datumsmuster(QStringLiteral("ddd dd.MM."))) : qs(iso);
}

QString flaechenFilterText(const Flaeche &f)
{
    QString text = qs(f.kuerzel).trimmed();
    if (text.isEmpty())
        text = qs(f.halle).trimmed();
    if (text.isEmpty())
        text = QString::number(f.id);
    return QObject::tr("Fläche %1").arg(text);
}

QString anzeigeTitel(const Turnier &t, int index)
{
    if (!t.titel.empty()) {
        const QString original = qs(t.titel).trimmed();
        static const QRegularExpression datumImTitel(QStringLiteral(R"(^\s*\d{1,2}\.\d{1,2}\.,?\s*)"));
        const QDate d = QDate::fromString(qs(t.datum), Qt::ISODate);
        if (d.isValid()) {
            const QString tag = d.toString(QStringLiteral("dd.MM."));
            if (original.startsWith(tag)) {
                QString kurz = original.mid(tag.size()).trimmed();
                if (kurz.startsWith(QLatin1Char(',')))
                    kurz = kurz.mid(1).trimmed();
                if (!kurz.isEmpty())
                    return anzeigeBezeichnung(kurz);
            }
        }
        return anzeigeBezeichnung(original);
    }
    QStringList teile;
    const std::string art = artzusatz(t), turnierart = artImNamen(t);
    for (const std::string *s : {&art, &t.startgruppe, &t.startklasse, &turnierart})
        if (!s->empty())
            teile << qs(*s);
    return teile.isEmpty() ? QObject::tr("Turnier %1").arg(index + 1) : anzeigeBezeichnung(teile.join(QLatin1Char(' ')));
}

QString anzeigeTitelMitForm(const Veranstaltung &v, const Turnier &t, int index)
{
    const QString titel = anzeigeTitel(t, index);
    if (verbandDesTurniers(t) != Verband::WDSF || t.turnierform.empty()) // nur WDSF
        return titel;
    QString form = qs(t.turnierform);
    for (const Wettbewerbsart &w : regelnDesTurniers(v, t).wettbewerbsarten)
        if (const Turnierform *f = w.name == t.wettbewerbsart ? w.turnierform(t.turnierform) : nullptr)
            form = qs(f->name);
    QString kurz = form;
    if (kurz.startsWith(QStringLiteral("WDSF ")))
        kurz.remove(0, 5);
    const bool genannt = titel.contains(kurz, Qt::CaseInsensitive) || titel.contains(qs(t.turnierform), Qt::CaseInsensitive);
    return genannt ? titel : titel + QStringLiteral(" (%1)").arg(form);
}

QString titelzusatz(const Veranstaltung &v, int index)
{
    if (index < 0 || index >= static_cast<int>(v.turniere.size()))
        return {};
    const Turnier &t = v.turniere[static_cast<std::size_t>(index)];
    const QString titel = anzeigeTitel(t, index);
    bool tag = false, zeit = false, nummer = false;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &x = v.turniere[static_cast<std::size_t>(i)];
        if (i == index || anzeigeTitel(x, i) != titel || anzeigeTitelMitForm(v, x, i) != anzeigeTitelMitForm(v, t, index))
            continue;
        (x.datum != t.datum ? tag : x.uhrzeit != t.uhrzeit ? zeit : nummer) = true;
    }
    QStringList teile;
    if (tag && !t.datum.empty())
        teile << tagFilterText(t.datum);
    if (zeit && !t.uhrzeit.empty())
        teile << qs(t.uhrzeit);
    if (nummer)
        teile << QObject::tr("Turnier %1").arg(index + 1);
    return teile.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(teile.join(QStringLiteral(", ")));
}

QString paarName(const Starter &s)
{
    const QString name = qs(anzeigename(s));
    return name.isEmpty() ? QObject::tr("(ohne Namen)") : name;
}

QString personText(const Person &p)
{
    return (qs(p.vorname) + QLatin1Char(' ') + qs(p.nachname)).trimmed();
}

Person personAus(const QString &text)
{
    const QString t = text.simplified();
    const qsizetype i = t.lastIndexOf(QLatin1Char(' '));
    Person p;
    if (i < 0) {
        p.nachname = t.toStdString();
    } else {
        p.vorname = t.left(i).toStdString();
        p.nachname = t.mid(i + 1).toStdString();
    }
    return p;
}

QPushButton *knopf(const QString &text, QWidget *eltern)
{
    auto *b = new QPushButton(text, eltern);
    b->setAutoDefault(false);
    return b;
}

std::vector<const Wertungsrichter *> richterDerRunde(const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    std::vector<const Wertungsrichter *> l;
    for (int id : effektiveWertungsrichter(t, r))
        l.push_back(findeWertungsrichter(v, id));
    return l;
}

QString kennungText(const std::vector<const Wertungsrichter *> &richter, int spalte)
{
    const Wertungsrichter *w = spalte >= 0 && spalte < static_cast<int>(richter.size())
                                   ? richter[static_cast<size_t>(spalte)]
                                   : nullptr;
    return w && !w->kennung.empty() ? qs(w->kennung) : qs(wrKennung(spalte));
}

QString richterName(const std::vector<const Wertungsrichter *> &richter, int spalte)
{
    const Wertungsrichter *w = spalte >= 0 && spalte < static_cast<int>(richter.size())
                                   ? richter[static_cast<size_t>(spalte)]
                                   : nullptr;
    return w ? qs(w->name) : QString();
}

QString zahlText(double wert)
{
    if (std::fabs(wert - std::round(wert)) < 1e-9)
        return QString::number(static_cast<long long>(std::llround(wert)));
    return QString::number(wert, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(','));
}

QString strgPlus()
{
    QString t = QKeySequence(Qt::CTRL | Qt::Key_A).toString(QKeySequence::NativeText);
    t.chop(1); // „A“
    return t;
}

QString sicherungVorErsetzenText(const Kontext &k)
{
    const bool sichern = k.kannSichern && k.sichereVorErsetzen && k.kannSichern();
    if (sichern && k.arbeitsplatz && k.arbeitsplatz())
        return QObject::tr("Der Hauptrechner sichert vorher den jetzigen Stand (wenn dort die Sicherung eingeschaltet ist). Ohne "
                           "Verbindung bleibt er an diesem Rechner unter „Nicht übertragene Eingaben“ im Netzwerkstatus.");
    return sichern ? mitMenuenamen(QObject::tr("Vorher wird automatisch eine Sicherung des jetzigen Stands angelegt "
                                               "(wiederherstellbar über Datei → Sicherungen …)."))
                   : QObject::tr("Eine automatische Sicherung ist nicht möglich (Veranstaltung noch nicht gespeichert "
                                 "oder Sicherung ausgeschaltet). Das Löschen lässt sich nicht rückgängig machen.");
}

QString rundenErsetzenText(const Kontext &k, const Turnier &t, int ab, bool ersteRunde, const QString &anlass, bool ersatzlos)
{
    if (ab < 0 || ab >= static_cast<int>(t.runden.size()))
        return {};
    const int runden = static_cast<int>(t.runden.size()) - ab;
    int wertungen = 0;
    for (int i = ab; i < static_cast<int>(t.runden.size()); ++i)
        wertungen += erfassteWertungen(t.runden[static_cast<std::size_t>(i)]);
    const QString wieviel = runden == 1
                                ? (ersteRunde ? QObject::tr("Die vorhandene Runde") : QObject::tr("Die folgende Runde"))
                                : (ersteRunde ? QObject::tr("Alle %1 Runden") : QObject::tr("Die %1 folgenden Runden")).arg(runden);
    QString text = anlass.isEmpty() ? QString() : anlass + QStringLiteral("\n\n");
    if (wertungen > 0)
        text += (runden == 1 ? QObject::tr("%1 samt %2 erfasster %3 wird gelöscht.")
                             : QObject::tr("%1 samt %2 erfasster %3 werden gelöscht."))
                    .arg(wieviel)
                    .arg(wertungen)
                    .arg(wertungen == 1 ? QObject::tr("Wertung") : QObject::tr("Wertungen"));
    else if (ersatzlos)
        text += (runden == 1 ? QObject::tr("%1 (noch ohne Wertungen) wird gelöscht.")
                             : QObject::tr("%1 (noch ohne Wertungen) werden gelöscht."))
                    .arg(wieviel);
    else
        text += (runden == 1 ? QObject::tr("%1 (noch ohne Wertungen) wird ersetzt.")
                             : QObject::tr("%1 (noch ohne Wertungen) werden ersetzt."))
                    .arg(wieviel);
    if (anlass.isEmpty())
        text += QStringLiteral(" ") + (ersteRunde ? QObject::tr("Die erste Runde wird neu aus der Startliste angelegt.")
                                                  : runden == 1 ? QObject::tr("Sie wird neu angelegt.")
                                                                : QObject::tr("Sie werden neu angelegt."));
    if (std::any_of(t.runden.begin() + ab, t.runden.end(), [](const Runde &r) { return hatAuslosung(r); }))
        text += QStringLiteral(" ") + QObject::tr("Die Auslosung geht verloren; schon gedruckte Zettel und Listen gelten nicht mehr.");
    if (wertungen > 0)
        text += QStringLiteral("\n\n") + sicherungVorErsetzenText(k);
    return text + QStringLiteral("\n\n") + QObject::tr("Fortfahren?");
}

bool bestaetigeRundenErsetzen(QWidget *eltern, const Kontext &k, const Turnier &t, int ab, bool ersteRunde,
                              const QString &titel, const QString &anlass,
                              const std::function<bool(const QString &, const QString &)> &frage,
                              const std::function<void(const QString &, const QString &)> &meldung, const QString &verb)
{
    const QString text = rundenErsetzenText(k, t, ab, ersteRunde, anlass, !verb.isEmpty());
    if (text.isEmpty())
        return true;
    if (k.v) // abgegebene Wertungen löscht bei WDSF-Turnieren nur die Chairperson (Zertifizierung 1.1)
        for (Turnier &x : k.v->turniere)
            for (int i = ab; x.id == t.id && verbandDesTurniers(x) == Verband::WDSF && i < static_cast<int>(x.runden.size()); ++i)
                for (int id : effektiveWertungsrichter(x, x.runden[static_cast<std::size_t>(i)]))
                    if (!chairFreigabe(eltern, *k.v, x, x.runden[static_cast<std::size_t>(i)], id))
                        return false;
    const bool ja = frage ? frage(titel, text)
                          : Systemmeldung::bestaetige(eltern, titel, text,
                                                      !verb.isEmpty()                               ? verb
                                                      : static_cast<int>(t.runden.size()) - ab == 1 ? QObject::tr("Runde ersetzen")
                                                                                                    : QObject::tr("Runden ersetzen"),
                                                      QMessageBox::Warning);
    if (!ja)
        return false;
    bool wertungen = false;
    for (int i = ab; i < static_cast<int>(t.runden.size()); ++i)
        wertungen |= hatWertungen(t.runden[static_cast<std::size_t>(i)])
                     || erfassteWertungen(t.runden[static_cast<std::size_t>(i)]) > 0;
    if (wertungen && k.kannSichern && k.sichereVorErsetzen && k.kannSichern()) {
        QString fehler;
        if (!k.sichereVorErsetzen(&fehler)) {
            const QString m = QObject::tr("Die Sicherung vor dem Ersetzen ist fehlgeschlagen; die Runden bleiben "
                                          "unverändert.\n\n%1")
                                  .arg(fehler);
            if (meldung)
                meldung(titel, m);
            else
                Systemmeldung::warning(eltern, titel, m);
            return false;
        }
    }
    return true;
}

QString platzText(double platz, int anzahlGleich)
{
    if (anzahlGleich <= 1)
        return zahlText(platz) + QLatin1Char('.');
    const double halb = (anzahlGleich - 1) / 2.0;
    return QStringLiteral("%1.–%2.").arg(zahlText(platz - halb), zahlText(platz + halb));
}

// ---------------------------------------------------------------------------
// Seite
// ---------------------------------------------------------------------------

Seite::Seite(Kontext &k, QWidget *eltern)
    : QWidget(eltern)
    , m_k(k)
{
}

Turnier *Seite::turnier() const
{
    if (m_turnier < 0 || m_turnier >= static_cast<int>(m_k.v->turniere.size()))
        return nullptr;
    return &m_k.v->turniere[static_cast<size_t>(m_turnier)];
}

bool Seite::abgeschlossen(bool melden)
{
    const Turnier *t = turnier();
    if (!t || t->ablauf.zustand != Ablaufzustand::Abgeschlossen)
        return false;
    if (melden)
        Systemmeldung::information(this, tr("Turnier abgeschlossen"),
                                   tr("Das Turnier ist abgeschlossen. Änderungen sind nur nach „Korrektur: Turnier "
                                      "wieder öffnen …“ im Reiter „Abschluss“ möglich (mit Vermerk im Turnierbericht)."));
    return true;
}

QLabel *Seite::ueberschrift(const QString &text)
{
    auto *l = new QLabel(text, this);
    l->setObjectName(QStringLiteral("ueberschrift"));
    return l;
}

QPushButton *Seite::druckKnopf(const QString &text, Liste liste)
{
    auto *b = knopf(text, this);
    setzeDrucksymbol(b);
    b->setToolTip(tr("Öffnet die Druckvorschau; von dort drucken oder als PDF speichern."));
    b->setProperty("druckListe", static_cast<int>(liste));
    connect(b, &QPushButton::clicked, this, [this, liste] {
        if (!m_k.drucken || m_turnier < 0)
            return;
        // Absolut gewertete Endrunde: keine Skating-Tabelle, sondern Punkte je Tanz und Komponente.
        const Turnier *t = turnier();
        const Runde *p = t && liste == Liste::Wertungstabelle ? platzierungsrunde(*t) : nullptr;
        m_k.drucken(p && istAjsRunde(*p) ? Liste::AjsErgebnis : liste, m_turnier);
    });
    return b;
}

// ---------------------------------------------------------------------------
// Veranstaltung
// ---------------------------------------------------------------------------

namespace {

QDateEdit *datumsfeld(QWidget *eltern)
{
    auto *d = new QDateEdit(eltern);
    d->setCalendarPopup(true);
    d->setDisplayFormat(datumsmuster(QStringLiteral("dd.MM.yyyy")));
    d->setMinimumDate(QDate(2000, 1, 1));
    d->setSpecialValueText(QStringLiteral("–")); // Mindestdatum = nicht gesetzt
    return d;
}

void setzeDatum(QDateEdit *d, const std::string &iso)
{
    const QDate datum = QDate::fromString(qs(iso), Qt::ISODate);
    d->setDate(datum.isValid() ? datum : d->minimumDate());
}

std::string datumAus(const QDateEdit *d)
{
    return d->date() == d->minimumDate() ? std::string() : d->date().toString(Qt::ISODate).toStdString();
}

} // namespace

VeranstaltungSeite::VeranstaltungSeite(Kontext &k, QWidget *eltern)
    : Seite(k, eltern)
{
    auto *layout = new QVBoxLayout(this);
    QLabel *kopf = ueberschrift(tr("Veranstaltung"));
    layout->addWidget(kopf);

    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setLabelAlignment(Qt::AlignRight);

    auto feld = [this](const QString &platzhalter = QString()) {
        auto *e = new QLineEdit(this);
        e->setPlaceholderText(platzhalter);
        connect(e, &QLineEdit::textEdited, this, &VeranstaltungSeite::uebernehme);
        return e;
    };
    m_titel = feld(tr("z. B. Herbstpokal 2026"));
    m_von = datumsfeld(this);
    m_bis = datumsfeld(this);
    for (QDateEdit *d : {m_von, m_bis})
        connect(d, &QDateEdit::dateChanged, this, &VeranstaltungSeite::uebernehme);
    connect(m_bis, &QDateEdit::editingFinished, this, &VeranstaltungSeite::pruefeEnddatum);
    auto *datum = new QHBoxLayout;
    datum->addWidget(m_von);
    datum->addWidget(new QLabel(tr("bis")));
    datum->addWidget(m_bis);
    datum->addStretch();
    // „bis“ darf nicht vor „von“ liegen (B12): Hinweis unter dem Datum.
    m_datumHinweis = new QLabel(this);
    m_datumHinweis->setObjectName(QStringLiteral("hinweis"));
    m_datumHinweis->setWordWrap(true);
    m_datumHinweis->setVisible(false);

    m_staette = feld(tr("Name der Halle"));
    m_anschrift = feld(tr("Straße und Hausnummer"));
    m_plz = feld(tr("PLZ"));
    m_plz->setMaximumWidth(90);
    m_ort = feld(tr("Ort"));
    auto *ort = new QHBoxLayout;
    ort->addWidget(m_plz);
    ort->addWidget(m_ort, 1);

    m_veranstalter = feld(tr("Verein"));
    m_veranstalterLtv = feld(tr("LTV"));
    m_veranstalterLtv->setMaximumWidth(90);
    auto *va = new QHBoxLayout;
    va->addWidget(m_veranstalter, 1);
    va->addWidget(m_veranstalterLtv);
    m_ausrichter = feld(tr("Verein"));
    m_ausrichterLtv = feld(tr("LTV"));
    m_ausrichterLtv->setMaximumWidth(90);
    auto *au = new QHBoxLayout;
    au->addWidget(m_ausrichter, 1);
    au->addWidget(m_ausrichterLtv);

    m_modus = new QComboBox(this);
    m_modus->addItem(tr("einheitlich – ein Starter hat in allen Turnieren dieselbe Nummer"));
    m_modus->addItem(tr("je Turnier – jedes Turnier nummeriert für sich"));
    m_modus->addItem(tr("je Turniertag – ein Starter hat am selben Tag überall dieselbe Nummer"));
    m_dreistellig = new QCheckBox(tr("möglichst dreistellig – die Zählung beginnt bei %1").arg(kDreistelligVon), this);
    m_dreistellig->setToolTip(tr("Reichen die Nummern bis %1 nicht für alle, beginnt die Zählung wie sonst bei 1, mit WDSF-Turnieren bei %2.")
                                  .arg(kDreistelligBis)
                                  .arg(kWdsfStartnummerVon));
    connect(m_dreistellig, &QCheckBox::toggled, this, &VeranstaltungSeite::nummernEinstellungGeaendert);
    m_wdsfZuerst = new QCheckBox(tr("Nummern bis %1 zuerst an Starter, die ein WDSF-Turnier tanzen").arg(kWdsfStartnummerBis), this);
    m_wdsfZuerst->setToolTip(tr("In WDSF-Turnieren sind nur Nummern von %1 bis %2 zulässig. Es zählt die Meldung zu einem "
                                "WDSF-Turnier, nicht die WDSF-Kennung.")
                                 .arg(kWdsfStartnummerVon)
                                 .arg(kWdsfStartnummerBis));
    connect(m_wdsfZuerst, &QCheckBox::toggled, this, &VeranstaltungSeite::nummernEinstellungGeaendert);
    m_uebrigeAb = new QLineEdit(this);
    m_uebrigeAb->setValidator(new QIntValidator(kWdsfStartnummerVon, 9000, m_uebrigeAb));
    m_uebrigeAb->setMaximumWidth(80);
    m_uebrigeAb->setToolTip(tr("Ab 1000 bleiben alle dreistelligen Nummern für Nachmeldungen zu WDSF-Turnieren frei. Wo niemand "
                               "WDSF tanzt (etwa bei den Einzelstartern), gilt diese Nummer nicht."));
    connect(m_uebrigeAb, &QLineEdit::editingFinished, this, &VeranstaltungSeite::nummernEinstellungGeaendert);
    m_uebrigeAbText = new QLabel(tr("alle übrigen Starter ab Nummer"), this);
    auto *nummernZeile = new QHBoxLayout;
    nummernZeile->addWidget(m_uebrigeAbText);
    nummernZeile->addWidget(m_uebrigeAb);
    nummernZeile->addStretch();
    m_nummernHinweis = new QLabel(this);
    m_nummernHinweis->setObjectName(QStringLiteral("hinweis"));
    m_nummernHinweis->setWordWrap(true);
    connect(m_modus, &QComboBox::activated, this, &VeranstaltungSeite::modusGewaehlt);

    form->addRow(tr("Titel"), m_titel);
    form->addRow(tr("Datum"), datum);
    form->addRow(QString(), m_datumHinweis);
    form->addRow(tr("Turnierstätte"), m_staette);
    form->addRow(tr("Anschrift"), m_anschrift);
    form->addRow(QString(), ort);
    form->addRow(tr("Veranstalter"), va);
    form->addRow(tr("Ausrichter"), au);
    form->addRow(tr("Startnummern"), m_modus);
    form->addRow(QString(), m_dreistellig);
    form->addRow(QString(), m_wdsfZuerst);
    form->addRow(QString(), nummernZeile);
    form->addRow(QString(), m_nummernHinweis);

    // Regelwerksfassungen (ADR 2026-12-19): Vorgabe aus dem Datum, von Hand umstellbar.
    m_tso = new QComboBox(this);
    m_wdsf = new QComboBox(this);
    m_taf = new QComboBox(this);
    m_taf->setAccessibleName(tr("TAF"));
    m_taf->setToolTip(tr("Fassung des TAF-Reglements für die TAF-Turniere dieser Veranstaltung"));
    m_tafName = new QLabel(tr("TAF"), this);
    fuelleFassungen();
    m_tso->setToolTip(tr("Fassung der DTV-Turnier- und Sportordnung für die DTV-Turniere dieser Veranstaltung"));
    m_wdsf->setToolTip(tr("Fassung der WDSF Competition Rules für WDSF-Turniere (Rundenfolge mit Redance noch nicht "
                          "umgesetzt)"));
    // Je Verband eine Zeile, weitere kommen darunter.
    auto *fassung = new QGridLayout;
    fassung->setColumnStretch(1, 1);
    const std::vector<std::pair<QLabel *, QComboBox *>> verbandszeilen{{new QLabel(tr("DTV"), this), m_tso}, {new QLabel(tr("WDSF"), this), m_wdsf}, {m_tafName, m_taf}};
    for (int z = 0; z < static_cast<int>(verbandszeilen.size()); ++z) {
        fassung->addWidget(verbandszeilen[static_cast<std::size_t>(z)].first, z, 0);
        fassung->addWidget(verbandszeilen[static_cast<std::size_t>(z)].second, z, 1);
    }
    // Ablaufplan (2026-12-21): Rundenablauf je Wettbewerbsart, aus den Regeldaten gezeichnet.
    auto *ablaufplan = new QPushButton(tr("Abläufe …"), this);
    ablaufplan->setObjectName(QStringLiteral("ablaufplanRegelwerk"));
    ablaufplan->setToolTip(tr("Runden, zulässige Wertungen und Übergänge aller Wettbewerbsarten zeigen, als Plan drucken"));
    fassung->addWidget(ablaufplan, static_cast<int>(verbandszeilen.size()), 1, Qt::AlignLeft); // gilt für alle Verbände
    connect(ablaufplan, &QPushButton::clicked, this, [this] {
        auto *d = new AblaufplanAnsicht("DTV", m_tso->currentData().toString().toStdString(), this);
        d->setAttribute(Qt::WA_DeleteOnClose);
        d->show();
    });
    form->addRow(tr("Regelwerk"), fassung);
    m_fassungInfo = new QLabel(this);
    m_fassungInfo->setObjectName(QStringLiteral("hinweis"));
    m_fassungInfo->setWordWrap(true);
    form->addRow(QString(), m_fassungInfo);
    // Eigene Regelwerke (ADR „Regelwerk als Daten“): einspielen, Kopie exportieren.
    // Mitgelieferte Fassungen sind schreibgeschützt; es gibt keinen Editor.
    // Selten gebraucht (B12): eingeklappt unter „Regelwerke verwalten“.
    auto *verwalten = new QToolButton(this);
    verwalten->setObjectName(QStringLiteral("regelwerkeVerwalten"));
    verwalten->setText(tr("Regelwerke verwalten (eigene Fassung einspielen, Kopie exportieren)"));
    verwalten->setCheckable(true);
    verwalten->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    verwalten->setArrowType(Qt::RightArrow);
    verwalten->setAutoRaise(true);
    form->addRow(QString(), verwalten);
    auto *knoepfe = new QHBoxLayout;
    auto *einspielen = new QPushButton(tr("Regelwerk einspielen …"), this);
    auto *exportieren = new QPushButton(tr("Als Kopie exportieren …"), this);
    einspielen->setToolTip(tr("Eigene Regeldatei (JSON) prüfen und übernehmen; die Kennung darf keine mitgelieferte "
                              "Fassung überdecken."));
    exportieren->setToolTip(tr("Die gewählte DTV-Fassung als Ausgangsdatei für eine eigene Fassung speichern."));
    knoepfe->addWidget(einspielen);
    knoepfe->addWidget(exportieren);
    knoepfe->addStretch();
    form->addRow(QString(), knoepfe);
    m_fassungListe = new QLabel(this);
    m_fassungListe->setObjectName(QStringLiteral("hinweis"));
    m_fassungListe->setWordWrap(true);
    form->addRow(tr("Vorhanden"), m_fassungListe);
    auto zeigeVerwaltung = [form, knoepfe, verwalten, this](bool an) {
        verwalten->setArrowType(an ? Qt::DownArrow : Qt::RightArrow);
        form->setRowVisible(knoepfe, an);
        form->setRowVisible(m_fassungListe, an);
    };
    zeigeVerwaltung(false);
    connect(verwalten, &QToolButton::toggled, this, zeigeVerwaltung);
    connect(einspielen, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getOpenFileName(this, tr("Regelwerk einspielen"), QString(), tr("Regeldatei (*.json)"));
        if (!pfad.isEmpty())
            spieleRegelwerkEin(pfad);
    });
    connect(exportieren, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getSaveFileName(this, tr("Regelwerk als Kopie exportieren"), regelwerkExportstart(), tr("Regeldatei (*.json)"));
        if (!pfad.isEmpty())
            exportiereRegelwerk(pfad);
    });
    connect(m_tso, &QComboBox::activated, this, &VeranstaltungSeite::fassungGewaehlt);
    connect(m_wdsf, &QComboBox::activated, this, &VeranstaltungSeite::fassungGewaehlt);
    connect(m_taf, &QComboBox::activated, this, &VeranstaltungSeite::fassungGewaehlt);

    auto *rahmen = new QWidget(this);
    rahmen->setLayout(form);
    rahmen->setMaximumWidth(760);
    auto *inhalt = new QWidget;
    auto *il = new QVBoxLayout(inhalt);
    il->setContentsMargins(0, 0, 0, 0);
    il->addWidget(rahmen);

    m_zusammenfassung = new QLabel(this);
    m_zusammenfassung->setObjectName(QStringLiteral("hinweis"));
    m_zusammenfassung->setWordWrap(true);
    il->addSpacing(abstand::kMittel);
    il->addWidget(m_zusammenfassung);
    il->addStretch();
    QScrollArea *rolle = rollbar(inhalt); // aufgeklappt höher als kleine Bildschirme
    layout->addWidget(rolle, 1);
    m_spiegel = FormSpiegel::erzeuge(this, [this] { return m_k.eingabeGesperrt && m_k.eingabeGesperrt(this); });
    if (!m_spiegel)
        return;
    rolle->hide();
    m_zusammenfassung->hide();
    layout->insertWidget(1, m_spiegel->ansicht(), 1000);
    m_spiegel->ueberschrift(kopf);
    m_spiegel->gruppe(QString(), [this] { return m_zusammenfassung->text(); });
    m_spiegel->feld(tr("Titel"), m_titel);
    m_spiegel->feld(tr("Von"), m_von);
    m_spiegel->feld(tr("Bis"), m_bis, {}, m_von);
    m_spiegel->hinweis(m_datumHinweis);
    m_spiegel->gruppe(tr("Turnierstätte"));
    m_spiegel->feld(tr("Name"), m_staette);
    m_spiegel->feld(tr("Anschrift"), m_anschrift);
    m_spiegel->feld(tr("Postleitzahl"), m_plz);
    m_spiegel->feld(tr("Ort"), m_ort);
    m_spiegel->gruppe(tr("Veranstalter"));
    m_spiegel->feld(tr("Verein"), m_veranstalter);
    m_spiegel->feld(tr("Landesverband"), m_veranstalterLtv);
    m_spiegel->gruppe(tr("Ausrichter"));
    m_spiegel->feld(tr("Verein"), m_ausrichter);
    m_spiegel->feld(tr("Landesverband"), m_ausrichterLtv);
    m_spiegel->gruppe(tr("Startnummern"), [this] {
        switch (static_cast<StartnummernModus>(m_modus->currentIndex())) {
        case StartnummernModus::JeTurnier: return tr("Jedes Turnier nummeriert für sich.");
        case StartnummernModus::JeTag: return tr("Ein Starter hat am selben Turniertag überall dieselbe Nummer.");
        case StartnummernModus::Einheitlich: break;
        }
        return tr("Ein Starter hat in allen Turnieren dieselbe Nummer.");
    });
    m_spiegel->feld(tr("Vergabe"), m_modus, {tr("Einheitlich"), tr("Je Turnier"), tr("Je Turniertag")});
    m_spiegel->feld(tr("Möglichst dreistellig, ab Nummer 100"), m_dreistellig);
    m_spiegel->feld(tr("Nummern bis 999 zuerst für WDSF-Turniere"), m_wdsfZuerst);
    m_spiegel->feld(tr("Alle übrigen Starter ab Nummer"), m_uebrigeAb);
    m_spiegel->hinweis(m_nummernHinweis);
    m_spiegel->gruppe(tr("Regelwerk"), [this] { return m_fassungInfo->text(); });
    m_spiegel->feld(tr("DTV"), m_tso);
    m_spiegel->feld(tr("WDSF"), m_wdsf);
    m_spiegel->feld(tr("TAF"), m_taf);
    m_spiegel->feld(tr("Rundenablauf der Wettbewerbsarten"), ablaufplan);
    m_spiegel->gruppe(tr("Eigene Regelwerke"), [this] { return m_fassungListe->text(); });
    m_spiegel->feld(tr("Eigene Regeldatei übernehmen"), einspielen, {tr("Einspielen …")});
    m_spiegel->feld(tr("Gewählte DTV-Fassung als Ausgangsdatei"), exportieren, {tr("Kopie exportieren …")});
}

void VeranstaltungSeite::modusGewaehlt(int index)
{
    Veranstaltung &v = *m_k.v;
    const auto neu = static_cast<StartnummernModus>(index);
    if (neu == v.startnummernModus)
        return;
    // Alte Nummern am Starter zählen nicht als Widerspruch, die Meldungen gehen vor.
    Veranstaltung angeglichen = v;
    if (neu == StartnummernModus::Einheitlich)
        uebernimmStarternummern(angeglichen);
    if (!nummernPassenZu(angeglichen, neu)) {
        const auto zurueck = [&] {
            const QSignalBlocker b(m_modus);
            m_modus->setCurrentIndex(static_cast<int>(v.startnummernModus));
        };
        // Am Arbeitsplatz lässt sich danach nichts neu vergeben.
        QString grund = m_k.starterGesperrt ? m_k.starterGesperrt() : QString();
        if (grund.isEmpty()) {
            Veranstaltung probe = v;
            probe.startnummernModus = neu;
            grund = kernText(vergebeStartnummern(probe).fehler);
        }
        if (!grund.isEmpty()) {
            melde(tr("Startnummern"), tr("Die vergebenen Nummern passen nicht zu dieser Einstellung.") + QLatin1Char('\n') + grund);
            zurueck();
            return;
        }
        if (!frage(tr("Startnummern umstellen"),
                   tr("Die vergebenen Nummern passen nicht zu dieser Einstellung: Ein Starter hat mehrere Nummern, oder eine Nummer "
                      "gehört zwei Startern.\n\nTrotzdem umstellen? Die Nummern bleiben zunächst, wie sie sind. Danach bitte unter "
                      "„Starter“ auf „Startnummern vergeben …“ gehen."),
                   tr("Umstellen"))) {
            zurueck();
            return;
        }
    }
    v.startnummernModus = neu;
    if (neu == StartnummernModus::Einheitlich)
        uebernimmStarternummern(v);
    m_k.geaendert();
    zeigeNummernEinstellung();
}

void VeranstaltungSeite::nummernEinstellungGeaendert()
{
    Veranstaltung &v = *m_k.v;
    bool ok = false;
    const int ab = m_uebrigeAb->text().toInt(&ok);
    const int neuAb = ok ? std::clamp(ab, kWdsfStartnummerVon, 9000) : v.startnummernUebrigeAb;
    if (m_wdsfZuerst->isChecked() != v.startnummernWdsfZuerst || neuAb != v.startnummernUebrigeAb
        || m_dreistellig->isChecked() != v.startnummernDreistellig) {
        v.startnummernWdsfZuerst = m_wdsfZuerst->isChecked();
        v.startnummernUebrigeAb = neuAb;
        v.startnummernDreistellig = m_dreistellig->isChecked();
        m_k.geaendert();
    }
    zeigeNummernEinstellung();
}

// Einstellungen und Hinweis, was damit unter „Starter“ zu tun ist.
void VeranstaltungSeite::zeigeNummernEinstellung()
{
    const Veranstaltung &v = *m_k.v;
    const bool jeTurnier = v.startnummernModus == StartnummernModus::JeTurnier;
    {
        const QSignalBlocker a(m_wdsfZuerst), b(m_uebrigeAb), c(m_dreistellig);
        m_dreistellig->setChecked(v.startnummernDreistellig);
        m_wdsfZuerst->setChecked(v.startnummernWdsfZuerst);
        m_uebrigeAb->setText(QString::number(v.startnummernUebrigeAb));
    }
    m_wdsfZuerst->setVisible(!jeTurnier);
    m_uebrigeAb->setVisible(!jeTurnier);
    m_uebrigeAbText->setVisible(!jeTurnier);
    m_uebrigeAb->setEnabled(v.startnummernWdsfZuerst);
    m_uebrigeAbText->setEnabled(v.startnummernWdsfZuerst);

    bool warnung = false;
    QString text = tr("Vergeben werden die Nummern unter „Starter“, „Startnummern vergeben …“. Vorhandene Nummern bleiben bis dahin.");
    if (jeTurnier && !v.startnummernDreistellig)
        text += QLatin1Char(' ') + tr("WDSF-Turniere beginnen bei %1.").arg(kWdsfStartnummerVon);
    const bool unzulaessig = std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) { return !wdsfNummernHinweis(v, t).empty(); });
    if (!nummernPassenZu(v, v.startnummernModus)) {
        warnung = true;
        text = tr("Die vergebenen Nummern passen nicht zu dieser Einstellung: Ein Starter hat mehrere Nummern, oder eine Nummer gehört "
                  "zwei Startern. Bitte unter „Starter“ neu vergeben.");
    } else if (unzulaessig) {
        warnung = true;
        text = tr("In WDSF-Turnieren gibt es Nummern außerhalb %1 bis %2. Bitte unter „Starter“ ändern oder neu vergeben.")
                   .arg(kWdsfStartnummerVon)
                   .arg(kWdsfStartnummerBis);
    } else if (!jeTurnier && !v.startnummernWdsfZuerst) {
        std::map<StarterArt, std::set<int>> gemeldet;
        bool wdsf = false;
        std::map<int, StarterArt> arten;
        for (const Starter &s : v.starter)
            arten.emplace(s.id, s.art);
        for (const Turnier &t : v.turniere) {
            wdsf = wdsf || (verbandDesTurniers(t) == Verband::WDSF && !t.meldungen.empty());
            for (const Meldung &m : t.meldungen)
                if (const auto a = arten.find(m.starterId); a != arten.end())
                    gemeldet[a->second].insert(m.starterId);
        }
        if (wdsf && std::any_of(gemeldet.begin(), gemeldet.end(), [](const auto &g) { return g.second.size() > 900; })) {
            warnung = true;
            text = tr("Es sind über 900 Starter gemeldet, die dreistelligen Nummern werden knapp. Empfehlung: Nummern bis %1 zuerst an "
                      "Starter der WDSF-Turniere vergeben.")
                       .arg(kWdsfStartnummerBis);
        }
    }
    m_nummernHinweis->setObjectName(warnung ? QStringLiteral("warnung") : QStringLiteral("hinweis"));
    m_nummernHinweis->style()->unpolish(m_nummernHinweis);
    m_nummernHinweis->style()->polish(m_nummernHinweis);
    m_nummernHinweis->setText(text);
    if (m_spiegel)
        m_spiegel->spiegele();
}

void VeranstaltungSeite::zeige(int)
{
    m_turnier = -1;
    const Veranstaltung &v = *m_k.v;
    const QList<QWidget *> felder{m_titel, m_von, m_bis, m_staette, m_anschrift, m_plz, m_ort,
                                  m_veranstalter, m_veranstalterLtv, m_ausrichter, m_ausrichterLtv, m_modus};
    for (QWidget *w : felder)
        w->blockSignals(true);
    m_titel->setText(qs(v.titel));
    setzeDatum(m_von, v.datumVon);
    setzeDatum(m_bis, v.datumBis);
    m_staette->setText(qs(v.turnierstaette.name));
    m_anschrift->setText(qs(v.turnierstaette.anschrift));
    m_plz->setText(qs(v.turnierstaette.plz));
    m_ort->setText(qs(v.turnierstaette.ort));
    m_veranstalter->setText(qs(v.veranstalter.name));
    m_veranstalterLtv->setText(qs(v.veranstalter.ltv));
    m_ausrichter->setText(qs(v.ausrichter.name));
    m_ausrichterLtv->setText(qs(v.ausrichter.ltv));
    m_modus->setCurrentIndex(static_cast<int>(v.startnummernModus));
    for (QWidget *w : felder)
        w->blockSignals(false);
    zeigeDatumHinweis(QString(), false);
    zeigeNummernEinstellung();
    {
        const QSignalBlocker a(m_tso), b(m_wdsf), c(m_taf);
        fuelleFassungen();
        // Gespeicherte, aber nicht geladene Fassung: als eigener Eintrag stehen
        // lassen (kein stiller Wechsel); umgestellt wird nur durch bewusste Wahl.
        auto waehle = [](QComboBox *c, const std::string &kennung) {
            int i = c->findData(qs(kennung));
            if (i < 0 && !kennung.empty()) {
                c->insertItem(0, tr("„%1“ (nicht geladen)").arg(qs(kennung)), qs(kennung));
                i = 0;
            }
            c->setCurrentIndex(std::max(0, i));
        };
        waehle(m_tso, tsoFassung(v));
        waehle(m_wdsf, wdsfFassung(v));
        const std::vector<Verband> verbaende = verbaendeDerVeranstaltung(v);
        const bool mitTaf = std::find(verbaende.begin(), verbaende.end(), Verband::TAF) != verbaende.end();
        if (mitTaf)
            waehle(m_taf, fassungDerVeranstaltung(v, Verband::TAF));
        m_taf->setVisible(mitTaf);
        m_tafName->setVisible(mitTaf);
        m_taf->setEnabled(mitTaf);
        const Fassungswahl vorgabe = waehleFassungFuerDatum(Verband::DTV, bezugsdatum(v));
        QString info = tsoFassung(v) == vorgabe.kennung ? tr("Vorgabe aus dem Datum der Veranstaltung.")
                                                        : tr("Abweichend von der Vorgabe aus dem Datum (%1).")
                                                              .arg(qs(fassungsName(Verband::DTV, vorgabe.kennung)));
        // „Solange es kein aktuelles Regelwerk gibt, gilt das letzte vorhandene“
        // (Nutzer, 2026-12-19): ruhiger Hinweis, kein Sperrgrund.
        if (vorgabe.ersatz && tsoFassung(v) == vorgabe.kennung)
            info += u' ' + kernText(vorgabe.hinweis);
        const bool mitWdsf = std::any_of(v.turniere.begin(), v.turniere.end(),
                                         [](const Turnier &t) { return verbandDesTurniers(t) == Verband::WDSF; });
        const Fassungswahl wdsfVorgabe = waehleFassungFuerDatum(Verband::WDSF, bezugsdatum(v));
        if (mitWdsf && wdsfVorgabe.ersatz && wdsfFassung(v) == wdsfVorgabe.kennung)
            info += u' ' + tr("WDSF: %1").arg(kernText(wdsfVorgabe.hinweis));
        for (const Verband vb : verbaende) {
            const Regelwerk &rw = regelnDerVeranstaltung(v, vb);
            if (rw.fehlt) {
                const std::string letzte = neuesteFassung(vb);
                info += u' ' + tr("Die gespeicherte Fassung „%1“ (%2) ist nicht geladen; die Prüfung bleibt gesperrt.")
                                   .arg(qs(rw.fassung), QLatin1String(verbandKennung(vb)));
                if (!letzte.empty())
                    info += u' ' + tr("Zum bewussten Umstellen steht die letzte vorhandene Fassung %1 zur Auswahl.")
                                       .arg(qs(fassungsName(vb, letzte)));
            } else if ((vb == Verband::DTV || vb == Verband::TAF) && rw.eigen()) {
                info += u' ' + tr("Eigene Fassung: Listen und Bericht tragen „%1“.").arg(kernText(regelwerkVermerk(rw)));
            }
        }
        m_fassungInfo->setText(info);
    }

    size_t meldungen = 0;
    for (const Turnier &t : v.turniere)
        meldungen += t.meldungen.size();
    m_zusammenfassung->setText(
        v.turniere.empty()
            ? tr("Noch keine Turniere. Über das Menü „Turnier“ → „Neues Turnier“ oder auf der Seite „Turniere“ anlegen.")
            : tr("%1 Turnier(e) · %2 Starter in der zentralen Liste · %3 Meldungen · %4 Wertungsrichter · "
                 "%5 Fläche(n) · %6 Wertungspanel(s)")
                  .arg(v.turniere.size())
                  .arg(v.starter.size())
                  .arg(meldungen)
                  .arg(v.wertungsrichter.size())
                  .arg(v.flaechen.size())
                  .arg(v.panels.size()));
    if (m_spiegel)
        m_spiegel->spiegele();
}

bool VeranstaltungSeite::frage(const QString &titel, const QString &text, const QString &verb)
{
    if (m_frage)
        return m_frage(titel, text);
    if (!verb.isEmpty())
        return Systemmeldung::bestaetige(this, titel, text, verb);
    return Systemmeldung::question(this, titel, text) == QMessageBox::Yes;
}

void VeranstaltungSeite::fuelleFassungen()
{
    std::array<QString, kVerbaende.size()> bisher;
    for (const Verband verband : kVerbaende) {
        bisher[static_cast<std::size_t>(verband)] = fassungswahl(verband)->currentData().toString();
        fassungswahl(verband)->clear();
    }
    QStringList liste;
    for (const Regelfassung &f : regelfassungen()) {
        const bool eigen = f.herkunft != Regelherkunft::Mitgeliefert;
        QString name = qs(f.name);
        if (eigen)
            name += f.basiertAuf.empty() ? tr(" (eigen)") : tr(" (eigen, Basis %1)").arg(qs(fassungsName(f.verband, f.basiertAuf)));
        fassungswahl(f.verband)->addItem(name, qs(f.kennung));
        liste << QStringLiteral("%1 %2 – %3").arg(QLatin1String(verbandKennung(f.verband)), qs(f.name),
                                                  eigen ? tr("eigen") : tr("mitgeliefert"));
    }
    for (const Verband verband : kVerbaende)
        fassungswahl(verband)->setCurrentIndex(std::max(0, fassungswahl(verband)->findData(bisher[static_cast<std::size_t>(verband)])));
    // Lader-Warnungen (unbekannte Zusatzfelder) sichtbar machen statt verwerfen.
    const QStringList warnungen = regelwerkLaderWarnungen();
    if (!warnungen.isEmpty())
        liste << QString() << tr("Hinweise beim Laden:") << warnungen;
    if (m_fassungListe)
        m_fassungListe->setText(liste.join(QStringLiteral("\n")));
}

void VeranstaltungSeite::melde(const QString &titel, const QString &text)
{
    if (m_meldung)
        m_meldung(titel, text);
    else
        Systemmeldung::information(this, titel, text);
}

bool VeranstaltungSeite::spieleRegelwerkEin(const QString &pfad)
{
    QString fehler;
    QStringList warnungen;
    Regelwerk r;
    if (!tz::spieleRegelwerkEin(pfad, &fehler, &warnungen, &r)) {
        melde(tr("Regelwerk abgelehnt"), tr("Die Datei wurde nicht übernommen:\n%1").arg(kernText(fehler)));
        return false;
    }
    zeige(-1);
    melde(tr("Regelwerk eingespielt"),
          tr("„%1“ (%2) ist jetzt als eigene Fassung wählbar.%3")
              .arg(qs(r.anzeigename), qs(r.fassung),
                   warnungen.isEmpty() ? QString() : tr("\n\nHinweise:\n%1").arg(warnungen.join(u'\n'))));
    return true;
}

QString VeranstaltungSeite::regelwerkExportstart() const
{
    return ordner::speichervorgabe(QStringLiteral("%1-kopie.json").arg(m_tso->currentData().toString()));
}

bool VeranstaltungSeite::exportiereRegelwerk(const QString &pfad)
{
    const Regelwerk *r = findeRegelwerk(Verband::DTV, ss(m_tso->currentData().toString()));
    QString fehler;
    if (!r || !tz::exportiereRegelwerk(*r, pfad, &fehler)) {
        melde(tr("Export fehlgeschlagen"), r ? fehler : tr("Fassung nicht geladen."));
        return false;
    }
    return true;
}

namespace {

// Liegt für den Verband ein in der Datei gespeicherter Stand vor, der vom
// installierten abweicht (oder dessen Fassung gar nicht installiert ist)? Er
// fiele beim Wechsel der Fassung weg; die Auswahl bietet ihn nicht wieder an.
bool gespeicherterStandFaelltWeg(const Veranstaltung &v, Verband verband)
{
    const Fassungsfelder &feld = fassungsfelder(verband);
    if ((v.regelwerk.*feld.inhalt).empty())
        return false;
    const std::string &summe = v.regelwerk.*feld.pruefsumme;
    const Regelwerk *installiert = findeRegelwerk(verband, fassungDerVeranstaltung(v, verband));
    return !installiert || installiert->pruefsumme != summe;
}

QString standFaelltWegText(const Veranstaltung &v, Verband verband)
{
    const std::string kennung = fassungDerVeranstaltung(v, verband);
    return VeranstaltungSeite::tr("Der in der Datei gespeicherte Stand von „%1“ weicht von der installierten Fassung ab oder ist nicht "
              "installiert. Er entfällt beim Umstellen und lässt sich danach nicht mehr auswählen.")
        .arg(qs(fassungsName(verband, kennung)));
}

} // namespace

void VeranstaltungSeite::fassungGewaehlt()
{
    Veranstaltung &v = *m_k.v;
    std::vector<std::pair<Verband, std::string>> neu;
    for (const Verband verband : verbaendeDerVeranstaltung(v))
        if (const std::string k = ss(fassungswahl(verband)->currentData().toString()); k != fassungDerVeranstaltung(v, verband))
            neu.emplace_back(verband, k);
    if (neu.empty())
        return;
    for (const auto &[verband, kennung] : neu)
        if (const std::string grund = fassungswechselGesperrt(v, verband); !grund.empty()) {
            melde(tr("Regelwerksfassung umstellen"), kernText(grund));
            zeige(-1);
            return;
        }
    bool begonnen = false;
    for (const Turnier &t : v.turniere)
        begonnen = begonnen || turnierHatBegonnen(t);
    QStringList gruende;
    if (begonnen)
        gruende << tr("In dieser Veranstaltung sind schon Runden gewertet. Nach einer anderen Fassung können "
                      "Rundenfolge, Kreuzvorgabe und Hinweise anders ausfallen; vorhandene Wertungen bleiben, "
                      "wie sie sind. Der Turnierbericht vermerkt die Umstellung.");
    for (const auto &[verband, kennung] : neu)
        if (gespeicherterStandFaelltWeg(v, verband))
            gruende << standFaelltWegText(v, verband);
    if (!gruende.isEmpty()
        && !frage(tr("Regelwerksfassung umstellen"), gruende.join(QStringLiteral("\n\n")) + tr(" Trotzdem umstellen?"))) {
        zeige(-1);
        return;
    }
    // Neue Wahl: es gilt der angemeldete Stand (Prüfsumme/Inhalt beim Speichern neu).
    const std::string jetzt = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
    for (const auto &[verband, kennung] : neu)
        wechsleFassung(v, verband, kennung, jetzt);
    if (m_k.regelwerkGewechselt)
        m_k.regelwerkGewechselt();
    m_k.geaendert();
    zeige(-1);
}

void VeranstaltungSeite::uebernehme()
{
    Veranstaltung &v = *m_k.v;
    v.titel = ss(m_titel->text());
    // Datum über eine Fassungsgrenze verschoben: nachfragen, nicht stillschweigend wechseln.
    const std::string neuVon = datumAus(m_von);
    belegeRegelwerkVor(v); // bisherige Fassung festhalten, bevor sich das Datum ändert
    // Je Verband gleich: Die Fassungen sind an der Veranstaltung gespeichert und
    // beim Anlegen aus dem Datum bestimmt.
    for (const Verband verband : verbaendeDerVeranstaltung(v)) {
        if (neuVon == v.datumVon || fassungFuerDatum(verband, v.datumVon) == fassungFuerDatum(verband, neuVon))
            continue; // keine Fassungsgrenze überschritten
        const std::string bisher = fassungDerVeranstaltung(v, verband);
        const std::string neu = fassungFuerDatum(verband, neuVon);
        if (neu.empty() || neu == bisher)
            continue;
        // Nur fragen, wenn die Veranstaltung Turniere dieses Verbands hat (Schritt 8,
        // Kleinfund 5b). Ohne solche Turniere wirkt die Fassung noch nirgends: sie
        // folgt still dem Datum wie beim Anlegen, außer ein gespeicherter Stand
        // (eigene oder abweichende Fassung) fiele weg – dann bleibt sie.
        const bool betroffen = std::any_of(v.turniere.begin(), v.turniere.end(),
                                           [verband](const Turnier &t) { return verbandDesTurniers(t) == verband; });
        if ((!betroffen && gespeicherterStandFaelltWeg(v, verband)) || !fassungswechselGesperrt(v, verband).empty())
            continue; // ein abgeschlossenes Turnier behält seine Fassung
        QString text = tr("Das neue Datum fällt unter %1. Soll die Veranstaltung nach %1 statt nach %2 laufen?")
                           .arg(qs(fassungsName(verband, neu)), qs(fassungsName(verband, bisher)));
        if (gespeicherterStandFaelltWeg(v, verband))
            text += QStringLiteral("\n\n") + standFaelltWegText(v, verband);
        if (betroffen && !frage(tr("Regelwerksfassung"), text))
            continue;
        wechsleFassung(v, verband, neu, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
        if (m_k.regelwerkGewechselt)
            m_k.regelwerkGewechselt();
        QComboBox *auswahl = fassungswahl(verband);
        const QSignalBlocker b(auswahl);
        auswahl->setCurrentIndex(std::max(0, auswahl->findData(qs(neu))));
    }
    // „bis“ nicht vor „von“: Wird „von“ verschoben, zieht „bis“ mit. Wird „bis“
    // gerade bearbeitet, gilt bis zum Verlassen des Feldes der Starttag.
    const bool vonGeaendert = neuVon != v.datumVon;
    v.datumVon = neuVon;
    const QDate von = QDate::fromString(qs(neuVon), Qt::ISODate);
    const QDate bis = QDate::fromString(qs(datumAus(m_bis)), Qt::ISODate);
    if (von.isValid() && bis.isValid() && bis < von) {
        if (vonGeaendert) {
            const QSignalBlocker b(m_bis);
            m_bis->setDate(von);
            zeigeDatumHinweis(tr("Das Enddatum lag vor dem neuen Starttag und wurde auf %1 nachgezogen.")
                                  .arg(anzeigeLocale().toString(von, datumsmuster(QStringLiteral("dd.MM.yyyy")))),
                              false);
        } else {
            zeigeDatumHinweis(tr("„bis“ liegt vor „von“. Das Enddatum darf nicht vor dem Starttag liegen; beim "
                                 "Verlassen des Feldes wird es auf den Starttag gesetzt."),
                              true);
        }
        v.datumBis = neuVon;
    } else {
        // Ein Hinweis „nachgezogen“ bleibt stehen, bis wieder ein Datum geändert wird.
        if (vonGeaendert || m_datumHinweis->property("warnung").toBool())
            zeigeDatumHinweis(QString(), false);
        v.datumBis = datumAus(m_bis);
    }
    v.turnierstaette.name = ss(m_staette->text());
    v.turnierstaette.anschrift = ss(m_anschrift->text());
    v.turnierstaette.plz = ss(m_plz->text());
    v.turnierstaette.ort = ss(m_ort->text());
    v.veranstalter.name = ss(m_veranstalter->text());
    v.veranstalter.ltv = ss(m_veranstalterLtv->text());
    v.ausrichter.name = ss(m_ausrichter->text());
    v.ausrichter.ltv = ss(m_ausrichterLtv->text());
    m_k.geaendert();
}

void VeranstaltungSeite::zeigeDatumHinweis(const QString &text, bool warnung)
{
    m_datumHinweis->setText(text);
    m_datumHinweis->setObjectName(warnung ? QStringLiteral("warnung") : QStringLiteral("hinweis"));
    m_datumHinweis->setProperty("warnung", warnung && !text.isEmpty());
    m_datumHinweis->style()->unpolish(m_datumHinweis);
    m_datumHinweis->style()->polish(m_datumHinweis);
    m_datumHinweis->setVisible(!text.isEmpty());
}

void VeranstaltungSeite::pruefeEnddatum()
{
    const QDate von = QDate::fromString(qs(datumAus(m_von)), Qt::ISODate);
    const QDate bis = QDate::fromString(qs(datumAus(m_bis)), Qt::ISODate);
    if (!von.isValid() || !bis.isValid() || bis >= von)
        return;
    {
        const QSignalBlocker b(m_bis);
        m_bis->setDate(von);
    }
    uebernehme();
    zeigeDatumHinweis(tr("Das Enddatum lag vor dem Starttag und wurde auf %1 gesetzt.")
                          .arg(anzeigeLocale().toString(von, datumsmuster(QStringLiteral("dd.MM.yyyy")))),
                      false);
}

// ---------------------------------------------------------------------------
// Turnier
// ---------------------------------------------------------------------------

namespace {

const QString kAndereAngabe = QStringLiteral("\n"); // Eintrag „Andere …“, kein möglicher Wert

// Füllt eine Auswahlliste. Werte, die nicht im Regelwerk stehen (Import,
// ältere Dateien), bleiben als eigener Eintrag erhalten.
void setzeListe(QComboBox *box, const QList<QPair<QString, QString>> &eintraege, const QString &aktuell)
{
    box->clear();
    if (aktuell.isEmpty())
        box->addItem(QStringLiteral("–"), QString());
    bool gefunden = aktuell.isEmpty();
    for (const auto &[wert, anzeige] : eintraege) {
        box->addItem(anzeige, wert);
        gefunden = gefunden || wert == aktuell;
    }
    if (!gefunden)
        box->addItem(QObject::tr("%1 (nicht im Regelwerk)").arg(aktuell), aktuell);
    box->setCurrentIndex(box->findData(aktuell));
}

QList<QPair<QString, QString>> einfach(const std::vector<std::string> &werte)
{
    QList<QPair<QString, QString>> l;
    for (const auto &w : werte)
        l.append({qs(w), anzeigeBezeichnung(qs(w))});
    return l;
}

} // namespace

TurnierSeite::TurnierSeite(Kontext &k, QWidget *eltern)
    : Seite(k, eltern)
{
    auto *layout = new QVBoxLayout(this);
    m_kopf = ueberschrift(QString());
    layout->addWidget(m_kopf);
    m_reiter = new QTabWidget(this);
#ifndef Q_OS_MACOS
    // macOS: ohne Dokumentmodus zeichnet der Stil die Reiter als mittiges Segment (Mac-üblich).
    m_reiter->setDocumentMode(true);
#endif
    layout->addWidget(m_reiter, 1);

    // --- Reiter „Allgemein“: Angaben links, Tänze rechts
    auto *allgemein = new QWidget;
    auto *spalten = new QHBoxLayout(allgemein);
    spalten->setContentsMargins(0, abstand::kMittel, 0, 0);
    auto *form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignRight);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setFormAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_titel = new QLineEdit(allgemein);
    m_titel->setMinimumWidth(320);
    connect(m_titel, &QLineEdit::textEdited, this, [this](const QString &text) {
        if (Turnier *t = turnier()) {
            t->titel = ss(text);
            m_kopf->setText(anzeigeTitel(*t, m_turnier));
            m_k.geaendert();
        }
    });
    m_sperre = new QLabel(allgemein);
    m_sperre->setObjectName(QStringLiteral("warnung"));
    m_sperre->setWordWrap(true);
    m_sperre->hide();
    form->addRow(m_sperre);
    form->addRow(tr("Titel"), m_titel);

    m_datum = datumsfeld(allgemein);
    m_uhrzeit = new QTimeEdit(allgemein);
    m_uhrzeit->setDisplayFormat(QStringLiteral("HH:mm"));
    m_uhrzeit->setMinimumTime(QTime(0, 0));
    m_uhrzeit->setSpecialValueText(QStringLiteral("–")); // 00:00 = nicht gesetzt
    auto *beginn = new QHBoxLayout;
    beginn->addWidget(m_datum);
    beginn->addWidget(new QLabel(tr("um"), allgemein));
    beginn->addWidget(m_uhrzeit);
    beginn->addStretch();
    connect(m_datum, &QDateEdit::dateChanged, this, &TurnierSeite::beginnUebernehmen);
    connect(m_uhrzeit, &QTimeEdit::timeChanged, this, &TurnierSeite::beginnUebernehmen);
    form->addRow(tr("Beginn"), beginn);
    m_nummernHinweis = new QLabel(allgemein);
    m_nummernHinweis->setObjectName(QStringLiteral("warnung"));
    m_nummernHinweis->setWordWrap(true);
    m_nummernHinweis->hide();
    form->addRow(QString(), m_nummernHinweis);

    auto textfeld = [this, allgemein, form](const QString &beschriftung, std::string Turnier::*feld) {
        auto *e = new QLineEdit(allgemein);
        connect(e, &QLineEdit::textEdited, this, [this, feld](const QString &text) {
            if (Turnier *t = turnier()) {
                if (feld == &Turnier::zulassung && !m_zulassungVorher)
                    m_zulassungVorher = t->zulassung;
                if (feld == &Turnier::zulassung && !zulassungHindernis(*m_k.v, *t, ss(text)).empty())
                    return; // bleibt nur im Feld; zulassungGeaendert stellt es zurück
                t->*feld = ss(text);
                m_k.geaendert();
            }
        });
        form->addRow(beschriftung, e);
        return e;
    };
    m_nummer = textfeld(tr("Turniernummer"), &Turnier::turnierNummer);
    m_nummer->setToolTip(tr("Nummer des Turniers beim eigenen Verband (DTV, ESV). Die Nummer bei der WDSF hat ein eigenes Feld."));
    m_wdsfNummer = textfeld(tr("WDSF-Nummer"), &Turnier::wdsfNummer);
    m_wdsfNummer->setPlaceholderText(tr("Nummer des Wettbewerbs bei der WDSF"));
    m_wdsfNummer->setToolTip(tr("Über diese Nummer holt „WDSF aktualisieren“ Offizielle, Startliste und Ergebnisse. Ein WDSF-Turnier in "
                                "Deutschland hat zusätzlich eine Turniernummer des DTV."));
    m_kuerzel = textfeld(tr("Kürzel"), &Turnier::kuerzel);
    m_zulassung = textfeld(tr("Zulassung"), &Turnier::zulassung);
    m_zulassung->setPlaceholderText(tr("z. B. offen, nur Landesverband"));
    m_zulassung->setToolTip(tr("Beginnt der Eintrag mit „WDSF“, gelten die Regeln der WDSF: Wettbewerbsarten, Turnierformen, Startgruppen und Tänze kommen dann "
                               "aus ihrem Regelwerk."));
    connect(m_zulassung, &QLineEdit::editingFinished, this, &TurnierSeite::zulassungGeaendert);

    auto auswahl = [this, allgemein, form](const QString &beschriftung) {
        auto *b = new QComboBox(allgemein);
        b->setSizeAdjustPolicy(QComboBox::AdjustToContents);
        connect(b, &QComboBox::activated, this, [this, b] { auswahlGeaendert(b); });
        form->addRow(beschriftung, b);
        return b;
    };
    m_form = form;
    m_verband = new QComboBox(allgemein);
    m_verband->setObjectName(QStringLiteral("turnierVerband"));
    m_verband->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_verband->addItem(tr("nach Turnierform (DTV/WDSF)"), false);
    m_verband->addItem(tr("TAF"), true);
    connect(m_verband, &QComboBox::activated, this, &TurnierSeite::verbandGewaehlt);
    form->addRow(tr("Verband"), m_verband);
    m_wettbewerbsart = auswahl(tr("Wettbewerbsart"));
    m_turnierform = auswahl(tr("Turnierform"));
    m_startgruppe = auswahl(tr("Startgruppe"));
    m_startklasse = auswahl(tr("Startklasse"));
    m_turnierart = auswahl(tr("Turnierart"));
    m_flaeche = new QComboBox(allgemein);
    m_flaeche->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    connect(m_flaeche, &QComboBox::activated, this, [this] {
        if (Turnier *t = turnier(); t && !m_fuellt) {
            t->flaecheId = m_flaeche->currentData().toInt();
            m_k.geaendert();
        }
    });
    form->addRow(tr("Fläche"), m_flaeche);
    m_erwartet = new QLineEdit(allgemein);
    m_erwartet->setValidator(new QIntValidator(0, 999, m_erwartet));
    m_erwartet->setPlaceholderText(tr("für den Zeitplan, bis genug Meldungen da sind"));
    m_erwartet->setToolTip(tr("Damit rechnet der Zeitplan bis zum Check-in, solange weniger Paare gemeldet sind. Danach zählen nur die gemeldeten Paare. Leer lassen, wenn der Zeitplan nur mit den Meldungen rechnen soll."));
    connect(m_erwartet, &QLineEdit::textEdited, this, [this](const QString &text) {
        if (Turnier *t = turnier()) {
            t->erwartetePaare = std::clamp(text.trimmed().toInt(), 0, 999);
            m_k.geaendert();
        }
    });
    form->addRow(tr("Erwartete Paare"), m_erwartet);
    m_berechtigt = new QLineEdit(allgemein);
    m_berechtigt->setValidator(new QIntValidator(0, 99, m_berechtigt));
    m_berechtigt->setToolTip(tr("Nur wenn das Turnier zum Start bei einer Meisterschaft berechtigt: So viele Plätze zählen dafür. Endet diese Zahl bei "
                                "einem Gleichstand unter den Ausgeschiedenen, verlangt das Programm eine Stichrunde, bei JMC eine Platzierungsrunde."));
    connect(m_berechtigt, &QLineEdit::textEdited, this, [this](const QString &text) {
        if (Turnier *t = turnier(); t && !abgewiesen(aenderungGesperrt(*m_k.v, *t))) {
            t->meisterschaftsplaetze = std::clamp(text.trimmed().toInt(), 0, 99);
            m_k.geaendert();
        }
    });
    form->addRow(tr("Plätze zur Meisterschaft"), m_berechtigt);
    spalten->addLayout(form, 3);
    spalten->addSpacing(abstand::kGruppe);

    auto *taenze = new QVBoxLayout;
    m_taenzeHinweis = new QLabel(allgemein);
    m_taenzeHinweis->setWordWrap(true);
    taenze->addWidget(m_taenzeHinweis);
    m_taenze = new QListWidget(allgemein);
    m_taenze->setMaximumWidth(360);
    connect(m_taenze, &QListWidget::itemChanged, this, [this] { taenzeUebernehmen(); });
    taenze->addWidget(m_taenze, 1);
    spalten->addLayout(taenze, 2);
    // Mit Systemformular bleibt die Qt-Seite unsichtbar das Modell dahinter.
    auto reiter = [this, rollt = allgemein](QWidget *seite, const QString &titel, auto fuelle) {
        FormSpiegel *f = FormSpiegel::erzeuge(this, [this] { return m_k.eingabeGesperrt && m_k.eingabeGesperrt(this); });
        if (f) {
            fuelle(*f);
            m_spiegel.append(f);
            seite->setParent(this);
            seite->hide();
        }
        // Eine lange Warnung (Startnummern) macht die Seite höher als das Fenster: rollen statt quetschen.
        m_reiter->addTab(f ? f->ansicht() : seite == rollt ? rollbar(seite) : seite, titel);
    };
    reiter(allgemein, tr("Allgemein"), [this](FormSpiegel &f) {
        f.gruppe(QString());
        f.hinweis(m_sperre);
        f.feld(tr("Titel"), m_titel);
        f.feld(tr("Datum"), m_datum);
        f.feld(tr("Beginn"), m_uhrzeit);
        f.feld(tr("Fläche"), m_flaeche);
        f.feld(tr("Erwartete Paare"), m_erwartet);
        f.gruppe(tr("Wettbewerb"));
        f.feld(tr("Verband"), m_verband);
        f.feld(tr("Wettbewerbsart"), m_wettbewerbsart);
        f.feld(tr("Turnierform"), m_turnierform);
        f.feld(tr("Plätze zur Meisterschaft"), m_berechtigt);
        f.feld(tr("Startgruppe"), m_startgruppe);
        f.feld(tr("Startklasse"), m_startklasse);
        f.feld(tr("Turnierart"), m_turnierart);
        f.gruppe(tr("Tänze"), [this] {
            const int n = tanzanzahl();
            return n ? tr("Nach dem Regelwerk zu wählen: %1.").arg(n) : tr("Vorbelegung aus der Turnierart, abwählbar.");
        });
        f.ankreuzliste(m_taenze);
        f.gruppe(tr("Angaben zur Meldung"));
        f.feld(tr("Turniernummer"), m_nummer);
        f.feld(tr("WDSF-Nummer"), m_wdsfNummer);
        f.feld(tr("Kürzel"), m_kuerzel);
        f.feld(tr("Zulassung"), m_zulassung);
    });

    // --- Reiter „Wertungsrichter“: Ankreuzen aus der zentralen Liste
    auto *wrSeite = new QWidget;
    auto *wrLayout = new QVBoxLayout(wrSeite);
    wrLayout->setContentsMargins(0, abstand::kMittel, 0, 0);
    auto *wrKopf = new QHBoxLayout;
    m_wrZaehler = new QLabel(wrSeite);
    wrKopf->addWidget(m_wrZaehler, 1);
    m_panelKnopf = knopf(tr("Wertungspanel übernehmen …"), wrSeite);
    m_panelKnopf->setToolTip(tr("Eine der unter „Wertungspanels“ angelegten Gruppen für dieses Turnier übernehmen"));
    m_panelKnopf->setMenu(new QMenu(m_panelKnopf));
    connect(m_panelKnopf->menu(), &QMenu::aboutToShow, this, &TurnierSeite::panelMenue);
    wrKopf->addWidget(m_panelKnopf);
    auto *kopieren = knopf(tr("Zuteilung in andere Turniere kopieren …"), wrSeite);
    wrKopf->addWidget(kopieren);
    wrLayout->addLayout(wrKopf);
    m_wrGesperrt = new QLabel(tr("Nur Anzeige: Es sind schon Wertungen erfasst. Ausfall oder Ersatz: Reiter der laufenden Runde, „Sonderfall …“, "
                                 "„Wertungsrichter: Ausfall / Tausch …“."),
                              wrSeite);
    m_wrGesperrt->setObjectName(QStringLiteral("ablaufstatus"));
    m_wrGesperrt->setProperty("zustand", QStringLiteral("hinweis"));
    m_wrGesperrt->setWordWrap(true);
    m_wrGesperrt->hide();
    wrLayout->addWidget(m_wrGesperrt);
    m_wr = new QTableWidget(0, 4, wrSeite);
    m_wr->setHorizontalHeaderLabels({tr("Im Turnier"), tr("Kennung"), tr("Name"), tr("Verein")});
    m_wr->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_wr->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_wr->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_wr->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_wr->verticalHeader()->hide();
    m_wr->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_wr->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_wr->setAlternatingRowColors(true);
    connect(m_wr, &QTableWidget::itemChanged, this, &TurnierSeite::wrAngekreuzt);
    wrLayout->addWidget(m_wr, 1);
    auto *wrHinweis = new QLabel(tr("Neue Wertungsrichter werden in der zentralen Liste (links „Wertungsrichter“) "
                                    "angelegt. Die Reihenfolge der Spalten in der Wertung folgt dieser Liste."),
                                 wrSeite);
    wrHinweis->setObjectName(QStringLiteral("hinweis"));
    wrHinweis->setWordWrap(true);
    wrLayout->addWidget(wrHinweis);
    m_wrWarnung = new QLabel(wrSeite);
    m_wrWarnung->setObjectName(QStringLiteral("warnung"));
    m_wrWarnung->setWordWrap(true);
    wrLayout->addWidget(m_wrWarnung);
    connect(kopieren, &QPushButton::clicked, this, [this] {
        if (const auto d = kopierdialog(false))
            d->exec();
    });
    m_reiter->addTab(wrSeite, tr("Wertungsrichter"));

    // --- Reiter „Turnierleitung“: Rollen aus der Liste der Offiziellen
    auto *rollenSeite = new QWidget;
    auto *rollenLayout = new QVBoxLayout(rollenSeite);
    rollenLayout->setContentsMargins(0, abstand::kMittel, 0, 0);
    auto *rollenForm = new QFormLayout;
    rollenForm->setLabelAlignment(Qt::AlignRight);
    rollenForm->setFormAlignment(Qt::AlignLeft | Qt::AlignTop);
    auto rolle = [this, rollenSeite, rollenForm](const QString &beschriftung) {
        auto *b = new QComboBox(rollenSeite);
        b->setMinimumWidth(320);
        connect(b, &QComboBox::activated, this, &TurnierSeite::rolleGewaehlt);
        rollenForm->addRow(beschriftung, b);
        return b;
    };
    m_rollenForm = rollenForm;
    m_turnierleiter = rolle(tr("Turnierleiter"));
    m_beisitzer = rolle(tr("Beisitzer"));
    auto mehrere = [this, rollenSeite, rollenForm](const QString &beschriftung, std::vector<int> Rollen::*feld) {
        auto *b = new QPushButton(rollenSeite);
        b->setMinimumWidth(320);
        b->setAccessibleName(beschriftung);
        b->setToolTip(tr("Eine oder mehrere Personen wählen"));
        connect(b, &QPushButton::clicked, this, [this, beschriftung, feld] { waehlePersonen(beschriftung, feld); });
        rollenForm->addRow(beschriftung, b);
        return b;
    };
    m_protokoll = mehrere(tr("Protokoll"), &Rollen::protokollIds);
    m_chairman = rolle(tr("Chairperson"));
    m_musik = mehrere(tr("Musik/DJ"), &Rollen::musikIds);
    rollenLayout->addLayout(rollenForm);
    m_leitungKopieren = knopf(tr("In andere Turniere kopieren …"), rollenSeite);
    m_leitungKopieren->setToolTip(tr("Turnierleiter, Beisitzer und weitere Aufgaben dieses Turniers in andere Turniere übernehmen"));
    connect(m_leitungKopieren, &QPushButton::clicked, this, [this] {
        if (const auto d = kopierdialog(true))
            d->exec();
    });
    rollenLayout->addWidget(m_leitungKopieren, 0, Qt::AlignLeft);
    auto *rollenHinweis = new QLabel(tr("Die Personen kommen aus der Liste „Turnierleitung“ der Veranstaltung."),
                                     rollenSeite);
    rollenHinweis->setObjectName(QStringLiteral("hinweis"));
    rollenLayout->addWidget(rollenHinweis);
    rollenLayout->addStretch();
    reiter(rollenSeite, tr("Turnierleitung"), [this, rollenHinweis](FormSpiegel &f) {
        f.gruppe(QString(), [rollenHinweis] { return rollenHinweis->text(); });
        f.feld(tr("Turnierleiter"), m_turnierleiter);
        f.feld(tr("Beisitzer"), m_beisitzer);
        f.feld(tr("Protokoll"), m_protokoll);
        f.feld(tr("Chairperson"), m_chairman);
        f.feld(tr("Musik/DJ"), m_musik);
        f.feld(QString(), m_leitungKopieren);
    });

    // --- Reiter „Startgeld“ (2026-12-20): Gebühr je Meldung und Nachmeldezuschlag
    auto *geldSeite = new QWidget;
    auto *geldLayout = new QVBoxLayout(geldSeite);
    geldLayout->setContentsMargins(0, abstand::kMittel, 0, 0);
    auto *geldForm = new QFormLayout;
    geldForm->setLabelAlignment(Qt::AlignRight);
    geldForm->setFormAlignment(Qt::AlignLeft | Qt::AlignTop);
    auto betragsfeld = [this, geldSeite](const QString &name) {
        auto *e = new QLineEdit(geldSeite);
        e->setMaximumWidth(140);
        e->setPlaceholderText(tr("0,00"));
        e->setAccessibleName(name);
        connect(e, &QLineEdit::editingFinished, this, &TurnierSeite::startgeldUebernehmen);
        return e;
    };
    m_startgeld = betragsfeld(tr("Startgeld je Meldung"));
    m_nachmeldezuschlag = betragsfeld(tr("Nachmeldezuschlag"));
    geldForm->addRow(tr("Startgeld je Meldung (€)"), m_startgeld);
    geldForm->addRow(tr("Zuschlag bei Nachmeldung (€)"), m_nachmeldezuschlag);
    geldLayout->addLayout(geldForm);
    m_startgeldHinweis = new QLabel(geldSeite);
    m_startgeldHinweis->setObjectName(QStringLiteral("hinweis"));
    m_startgeldHinweis->setWordWrap(true);
    geldLayout->addWidget(m_startgeldHinweis);
    auto *sammeln = knopf(tr("Für mehrere Turniere festlegen …"), geldSeite);
    connect(sammeln, &QPushButton::clicked, this, [this] {
        if (m_k.startgelderFestlegen)
            m_k.startgelderFestlegen();
    });
    geldLayout->addWidget(sammeln, 0, Qt::AlignLeft);
    geldLayout->addStretch();
    reiter(geldSeite, tr("Startgeld"), [this, sammeln](FormSpiegel &f) {
        f.gruppe(QString(), [this] { return m_startgeldHinweis->text(); });
        f.feld(tr("Startgeld je Meldung (€)"), m_startgeld);
        f.feld(tr("Zuschlag bei Nachmeldung (€)"), m_nachmeldezuschlag);
        f.gruppe(QString());
        f.feld(QString(), sammeln);
    });

    auto *unten = new QHBoxLayout;
    unten->addStretch();
    auto *loeschen = knopf(tr("Turnier löschen …"), this);
    unten->addWidget(loeschen);
    layout->addLayout(unten);
    connect(loeschen, &QPushButton::clicked, this, [this] {
        Turnier *t = turnier();
        if (!t)
            return;
        // Netzbetrieb: Löschen ändert die Turnierliste – nur mit deren Sperre.
        if (const QString grund = m_k.turnierlisteHalten ? m_k.turnierlisteHalten() : QString(); !grund.isEmpty()) {
            Systemmeldung::information(this, tr("Turnier löschen"), kernText(grund));
            return;
        }
        const auto loslassen = qScopeGuard([this] {
            if (m_k.turnierlisteLoslassen)
                m_k.turnierlisteLoslassen();
        });
        const int platz = m_turnier;
        if (!TurniereSeite::darfLoeschen(m_k, this, platz))
            return;
        entferneTurnier(*m_k.v, platz); // gibt die Meldungen eines Partnerturniers zurück
        m_k.struktur(std::min(platz, static_cast<int>(m_k.v->turniere.size()) - 1));
    });
}

const Regelwerk *TurnierSeite::regelwerk() const
{
    const Turnier *t = turnier();
    const Verband verband = t ? verbandDesTurniers(*t) : Verband::DTV;
    return verband != Verband::DTV ? &regelnDerVeranstaltung(*m_k.v, verband) : m_k.regelwerk;
}

const Wettbewerbsart *TurnierSeite::wettbewerbsart() const
{
    const Turnier *t = turnier();
    const Regelwerk *r = regelwerk();
    return t && r ? r->wettbewerbsart(t->wettbewerbsart) : nullptr;
}

// Zur Wahl steht der TAF erst, wenn ein Regelwerk dafür geladen ist.
void TurnierSeite::zeigeVerband()
{
    const Turnier *t = turnier();
    if (!t)
        return;
    const bool taf = verbandDesTurniers(*t) == Verband::TAF;
    const auto fassungen = regelfassungen();
    const bool geladen = std::any_of(fassungen.begin(), fassungen.end(), [](const Regelfassung &f) { return f.verband == Verband::TAF; });
    const std::string hindernis = verbandswechselHindernis(*m_k.v, *t);
    {
        const QSignalBlocker b(m_verband);
        m_verband->setCurrentIndex(m_verband->findData(taf));
    }
    m_verband->setEnabled(hindernis.empty() && (geladen || taf));
    m_verband->setToolTip(hindernis.empty() ? tr("Bei „nach Turnierform“ entscheidet die Turnierform bzw. die Zulassung. TAF-Turniere werden nie an die ESV oder "
                                                 "die WDSF gemeldet.")
                                            : kernText(hindernis));
    const auto beschrifte = [](QFormLayout *form, QWidget *feld, const QString &text) {
        if (auto *l = qobject_cast<QLabel *>(form->labelForField(feld)))
            l->setText(text);
    };
    m_form->setRowVisible(m_verband, geladen || taf);
    m_form->setRowVisible(m_nummer, !taf); // Schlüssel der ESV bzw. der WDSF
    m_form->setRowVisible(m_wdsfNummer, !taf);
    m_nummer->setEnabled(!taf);
    m_wdsfNummer->setEnabled(!taf);
    beschrifte(m_form, m_wettbewerbsart, taf ? tr("Disziplin") : tr("Wettbewerbsart"));
    beschrifte(m_form, m_startgruppe, taf ? tr("Altersklasse") : tr("Startgruppe"));
    beschrifte(m_rollenForm, m_turnierleiter, kernText(leiterbezeichnung(*t)));
    // Ein eingetragener Beisitzer bleibt sichtbar, damit er sich austragen lässt.
    const bool beisitzer = !taf || !t->rollen.beisitzerIds.empty();
    m_rollenForm->setRowVisible(m_beisitzer, beisitzer);
    m_beisitzer->setEnabled(beisitzer);
}

// Fragt nach, wenn beim Umstellen auf `ziel` eingetragene Angaben wechseln. Ein noch unbearbeitetes Turnier wechselt ohne Frage.
bool TurnierSeite::bestaetigeUmstellung(const Turnier &alt, const Turnier &neu, Verband ziel)
{
    QStringList verlust;
    const auto feld = [&](const QString &name, const std::string &a, const std::string &b) {
        if (a != b && !a.empty())
            verlust << tr("%1: %2 → %3").arg(name, qs(a), b.empty() ? tr("leer") : qs(b));
    };
    feld(tr("Wettbewerbsart"), alt.wettbewerbsart, neu.wettbewerbsart);
    feld(tr("Turnierform"), alt.turnierform, neu.turnierform);
    feld(tr("Startgruppe"), alt.startgruppe, neu.startgruppe);
    feld(tr("Startklasse"), alt.startklasse, neu.startklasse);
    feld(tr("Turnierart"), alt.turnierart, neu.turnierart);
    const auto taenze = [](const Turnier &x) {
        QStringList l;
        for (const std::string &tanz : x.taenze)
            l << anzeigeTanz(tanz);
        return l.join(QStringLiteral(", ")).toStdString();
    };
    feld(tr("Tänze"), taenze(alt), taenze(neu));
    if (alt.meisterschaftsplaetze != neu.meisterschaftsplaetze && alt.meisterschaftsplaetze > 0)
        verlust << tr("Meisterschaftsplätze: %1 → %2").arg(alt.meisterschaftsplaetze).arg(neu.meisterschaftsplaetze);
    if (alt.rollen.beisitzerIds.size() != neu.rollen.beisitzerIds.size())
        verlust << tr("Beisitzer: entfällt");
    const Turnier leer = vorlageTurnier(*m_k.v, m_k.regelwerk);
    const bool unbearbeitet = ziel != Verband::DTV && alt.meldungen.empty() && alt.rollen.beisitzerIds.empty() && alt.wettbewerbsart == leer.wettbewerbsart
                              && alt.turnierform == leer.turnierform && alt.startgruppe == leer.startgruppe
                              && alt.startklasse == leer.startklasse && alt.turnierart == leer.turnierart && alt.taenze == leer.taenze
                              && alt.meisterschaftsplaetze == leer.meisterschaftsplaetze;
    if (verlust.isEmpty() || unbearbeitet)
        return true;
    const QString text = (ziel == Verband::TAF    ? tr("Das Turnier auf TAF umstellen? Diese Angaben ändern sich:")
                          : ziel == Verband::WDSF ? tr("Das Turnier auf WDSF umstellen? Diese Angaben ändern sich:")
                                                  : tr("Das Turnier auf DTV umstellen? Diese Angaben ändern sich:"))
                         + QStringLiteral("\n\n") + verlust.join(u'\n');
    return m_verbandsfrage ? m_verbandsfrage(text) : Systemmeldung::bestaetige(this, tr("Verband"), text, tr("Umstellen"));
}

// Stand vor dem Umstellen auf einen anderen Verband, für den Weg zurück nach einem Fehlgriff.
std::string TurnierSeite::wechselschluessel(const Turnier &t) const
{
    return m_k.v->kennung + '|' + std::to_string(t.id);
}

void TurnierSeite::vergissGeloeschte()
{
    std::erase_if(m_vorWechsel, [this](const auto &x) {
        return std::none_of(m_k.v->turniere.begin(), m_k.v->turniere.end(), [&](const Turnier &t) { return wechselschluessel(t) == x.first; });
    });
}

static void uebernimmAngaben(Turnier &t, const Turnier &a)
{
    t.wettbewerbsart = a.wettbewerbsart;
    t.turnierform = a.turnierform;
    t.startgruppe = a.startgruppe;
    t.startklasse = a.startklasse;
    t.turnierart = a.turnierart;
    t.taenze = a.taenze;
    t.meisterschaftsplaetze = a.meisterschaftsplaetze;
}

static bool gleicheAngaben(const Turnier &a, const Turnier &b)
{
    return a.wettbewerbsart == b.wettbewerbsart && a.turnierform == b.turnierform && a.startgruppe == b.startgruppe && a.startklasse == b.startklasse
           && a.turnierart == b.turnierart && a.taenze == b.taenze && a.meisterschaftsplaetze == b.meisterschaftsplaetze;
}

// „WDSF“ am Anfang der Zulassung kam dazu oder fiel weg: Die Listen folgen dem Regelwerk des Verbands, die Angaben auf
// Wunsch auch. Ohne Umstellen bleiben sie stehen und lassen sich einzeln ändern.
void TurnierSeite::zulassungGeaendert()
{
    Turnier *t = turnier();
    if (m_fuellt || !t || !m_zulassungVorher)
        return;
    const auto istWdsf = [](const std::string &s) { return s.rfind("WDSF", 0) == 0; };
    const bool vorher = istWdsf(*m_zulassungVorher), wdsf = istWdsf(t->zulassung);
    if (const std::string grund = zulassungHindernis(*m_k.v, *t, ss(m_zulassung->text())); !grund.empty()) {
        if (t->zulassung != *m_zulassungVorher) { // unterwegs getippt
            t->zulassung = *m_zulassungVorher;
            m_k.geaendert();
        }
        m_zulassungVorher.reset();
        zeige(m_turnier);
        const QString text = tr("Die Zulassung bleibt „%1“. %2").arg(t->zulassung.empty() ? tr("leer") : qs(t->zulassung), kernText(grund));
        m_verbandshinweis ? m_verbandshinweis(text) : void(Systemmeldung::information(this, tr("Zulassung"), text));
        return;
    }
    m_zulassungVorher.reset(); // vor der Frage: Sie nimmt dem Feld den Fokus und meldet noch einmal
    if (vorher == wdsf || verbandDesTurniers(*t) == Verband::TAF)
        return;
    Turnier neu = *t;
    const std::string schluessel = wechselschluessel(*t);
    const auto gemerkt = m_vorWechsel.find(schluessel);
    if (wdsf)
        if (const QString g = wdsfGruppeZurDtvGruppe(qs(neu.startgruppe)); !g.isEmpty())
            neu.startgruppe = ss(g);
    if (passeAnZulassung(*m_k.v, neu)) {
        // Zurück nach einem Fehlgriff: der Stand von vorher. Ohne Frage nur, wenn die Angaben noch die Vorgaben vom Umstellen sind.
        const bool zurueck = gemerkt != m_vorWechsel.end() && istWdsf(gemerkt->second.vorher.turnierform) == wdsf;
        if (zurueck)
            uebernimmAngaben(neu, gemerkt->second.vorher);
        if (!meisterschaftsplaetzeMoeglich(neu, regelnDesTurniers(*m_k.v, neu)))
            neu.meisterschaftsplaetze = 0;
        const bool still = zurueck && gemerkt->second.vorgaben && gleicheAngaben(*t, gemerkt->second.nachher);
        const bool umstellen = still || bestaetigeUmstellung(*t, neu, wdsf ? Verband::WDSF : Verband::DTV);
        t = turnier();
        if (!t)
            return;
        if (umstellen) {
            Verbandswechsel &w = m_vorWechsel[schluessel] = {*t, neu, !zurueck};
            uebernimmAngaben(*t, neu);
            m_k.geaendert();
            zeige(m_turnier); // ergänzt Vorgaben
            if ((t = turnier()))
                w.nachher = *t;
            return;
        }
    }
    zeige(m_turnier);
}

void TurnierSeite::verbandGewaehlt()
{
    Turnier *t = turnier();
    if (m_fuellt || !t)
        return;
    if (abgewiesen(aenderungGesperrt(*m_k.v, *t)))
        return;
    const bool taf = m_verband->currentData().toBool();
    if (taf == (verbandDesTurniers(*t) == Verband::TAF))
        return;
    // Erst an einer Kopie: Was es beim anderen Verband nicht gibt, ginge sonst wortlos verloren.
    Veranstaltung probe;
    probe.datumVon = m_k.v->datumVon;
    probe.regelwerk = m_k.v->regelwerk;
    probe.funktionaere = m_k.v->funktionaere;
    probe.turniere.push_back(*t);
    const Turnier vorher = *t;
    const std::string schluessel = wechselschluessel(*t);
    const auto gemerkt = m_vorWechsel.find(schluessel);
    const bool zurueck = !taf && gemerkt != m_vorWechsel.end();
    const bool still = zurueck && gleicheAngaben(*t, gemerkt->second.nachher);
    if (!still && wechsleVerband(probe, probe.turniere.front(), taf)) {
        if (zurueck)
            uebernimmAngaben(probe.turniere.front(), gemerkt->second.vorher);
        if (!bestaetigeUmstellung(*t, probe.turniere.front(), taf ? Verband::TAF : Verband::DTV)) {
            zeigeVerband();
            return;
        }
    }
    if (!wechsleVerband(*m_k.v, *t, taf)) {
        const std::string grund = verbandswechselHindernis(*m_k.v, *t);
        Systemmeldung::information(this, tr("Verband"), grund.empty() ? tr("Es ist kein Regelwerk des TAF geladen.") : kernText(grund));
        zeigeVerband();
        return;
    }
    if (taf) {
        m_vorWechsel[schluessel] = {vorher, *t, true};
    } else if (zurueck) { // Fehlgriff: alles wieder wie vor dem Umstellen
        const Turnier &a = gemerkt->second.vorher;
        uebernimmAngaben(*t, a);
        t->rollen.beisitzerIds = a.rollen.beisitzerIds;
        std::erase_if(t->rollen.beisitzerIds, [&](int id) { return !findeFunktionaer(*m_k.v, id); }); // inzwischen gelöscht
        m_vorWechsel.erase(gemerkt);
    }
    zeige(m_turnier);
    m_k.geaendert();
}

QString TurnierSeite::wertungsrichterWarnung() const { return m_wrWarnung->text(); }

void TurnierSeite::zeige(int index)
{
    if (index != m_turnier)
        m_zulassungVorher.reset();
    m_turnier = index;
    Turnier *t = turnier();
    if (!t)
        return;
    m_kopf->setText(anzeigeTitel(*t, m_turnier));
    m_fuellt = true;
    for (QWidget *w : std::initializer_list<QWidget *>{m_titel, m_nummer, m_kuerzel, m_zulassung, m_datum, m_uhrzeit})
        w->blockSignals(true);
    m_titel->setText(qs(t->titel));
    m_nummer->setText(qs(t->turnierNummer));
    m_nummer->setReadOnly(t->ausEsv); // Schlüssel des Hochladens, kommt mit dem Turnier
    {
        const QSignalBlocker sperre(m_wdsfNummer);
        m_wdsfNummer->setText(qs(t->wdsfNummer));
    }
    m_kuerzel->setText(qs(t->kuerzel));
    m_zulassung->setText(qs(t->zulassung));
    setzeDatum(m_datum, t->datum);
    const QTime zeit = QTime::fromString(qs(t->uhrzeit), QStringLiteral("HH:mm"));
    m_uhrzeit->setTime(zeit.isValid() ? zeit : QTime(0, 0));
    zeigeNummernHinweis();
    for (QWidget *w : std::initializer_list<QWidget *>{m_titel, m_nummer, m_kuerzel, m_zulassung, m_datum, m_uhrzeit})
        w->blockSignals(false);
    m_flaeche->clear();
    m_flaeche->addItem(tr("–"), 0);
    for (const Flaeche &f : m_k.v->flaechen) {
        QString text = qs(f.kuerzel);
        if (!f.belag.empty() || f.laenge > 0)
            text += QStringLiteral(" (%1%2)")
                        .arg(qs(f.belag))
                        .arg(f.laenge > 0 ? QStringLiteral(" %1 × %2 m")
                                                .arg(QLocale().toString(f.laenge), QLocale().toString(f.breite))
                                          : QString());
        if (!f.halle.empty())
            text += QStringLiteral(" – ") + qs(f.halle);
        m_flaeche->addItem(text, f.id);
    }
    m_flaeche->setCurrentIndex(std::max(0, m_flaeche->findData(t->flaecheId)));
    m_erwartet->setText(t->erwartetePaare > 0 ? QString::number(t->erwartetePaare) : QString());
    m_fuellt = false;
    zeigeVerband();
    fuelleAuswahl();
    fuelleTaenze();
    fuelleWertungsrichter();
    fuelleRollen();
    {
        const QSignalBlocker a(m_startgeld), b(m_nachmeldezuschlag);
        auto text = [](Cent c) { return c ? betragFuerEingabe(betragText(c)) : QString(); };
        m_startgeld->setText(text(t->startgeld));
        m_nachmeldezuschlag->setText(text(t->nachmeldezuschlag));
        m_startgeldHinweis->setText(startgeldHinweisText(*t));
    }
    for (FormSpiegel *f : std::as_const(m_spiegel))
        f->spiegele();
}

QString TurnierSeite::startgeldHinweisText(const Turnier &t)
{
    const QString grenze = kernText(startgeldHinweis(t));
    return (grenze.isEmpty() ? QString() : grenze + QLatin1Char('\n')) + tr("Gilt für jede Meldung des Turniers; ein Paar mit mehreren Meldungen zahlt die Summe. Befreiung oder "
              "abweichender Betrag je Paar: Check-in → „Startgeld …“. Kassiert wird im Check-in.");
}

void TurnierSeite::startgeldUebernehmen()
{
    Turnier *t = turnier();
    if (m_fuellt || !t)
        return;
    const auto gebuehr = leseBetrag(m_startgeld->text().toStdString());
    const auto zuschlag = leseBetrag(m_nachmeldezuschlag->text().toStdString());
    if (!gebuehr || !zuschlag) {
        m_startgeldHinweis->setText(tr("Bitte Beträge in Euro eingeben, z. B. 12,50 (höchstens zwei Nachkommastellen)."));
        return;
    }
    const bool gleich = t->startgeld == *gebuehr && t->nachmeldezuschlag == *zuschlag;
    t->startgeld = *gebuehr;
    t->nachmeldezuschlag = *zuschlag;
    m_startgeldHinweis->setText(startgeldHinweisText(*t));
    if (gleich)
        return;
    m_k.geaendert();
}

void TurnierSeite::beginnUebernehmen()
{
    Turnier *t = turnier();
    if (m_fuellt || !t || abgewiesen(aenderungGesperrt(*m_k.v, *t)))
        return;
    t->datum = datumAus(m_datum);
    t->uhrzeit = m_uhrzeit->time() == QTime(0, 0) ? std::string()
                                                   : m_uhrzeit->time().toString(QStringLiteral("HH:mm")).toStdString();
    zeigeNummernHinweis();
    m_k.geaendert();
}

// Nummern je Turniertag: Nach dem Verlegen auf einen anderen Tag können sie dort schon vergeben sein.
void TurnierSeite::zeigeNummernHinweis()
{
    const Turnier *t = turnier();
    const std::string h = t ? nummernkonfliktHinweis(*m_k.v, *t) : std::string();
    m_nummernHinweis->setText(kernText(h));
    m_nummernHinweis->setVisible(!h.empty());
}

void TurnierSeite::fuelleAuswahl()
{
    const Turnier *t = turnier();
    if (!t)
        return;
    m_fuellt = true;
    QList<QPair<QString, QString>> arten;
    if (const Regelwerk *r = regelwerk())
        for (const auto &w : r->wettbewerbsarten)
            arten.append({qs(w.name), anzeigeWettbewerbsart(w.name)});
    setzeListe(m_wettbewerbsart, arten, qs(t->wettbewerbsart));

    const Wettbewerbsart *wa = wettbewerbsart();
    QList<QPair<QString, QString>> formen, turnierarten;
    if (wa) {
        for (const auto &f : wa->turnierformen)
            formen.append({qs(f.kuerzel), QStringLiteral("%1 – %2").arg(qs(f.kuerzel), kernText(f.name))});
        for (const auto &a : wa->turnierarten)
            turnierarten.append({qs(a.name), anzeigeBezeichnung(qs(a.name))});
    }
    setzeListe(m_turnierform, formen, qs(t->turnierform));
    setzeListe(m_startgruppe, wa ? einfach(wa->startgruppen) : QList<QPair<QString, QString>>{},
               qs(t->startgruppe));
    setzeListe(m_startklasse, wa ? einfach(wa->startklassen) : QList<QPair<QString, QString>>{},
               qs(t->startklasse));
    if (verbandDesTurniers(*t) == Verband::TAF) // Weitere Klassen stehen im Turnierkalender des TAF.
        for (QComboBox *box : {m_startgruppe, m_startklasse})
            box->addItem(tr("Andere …"), kAndereAngabe);
    setzeListe(m_turnierart, turnierarten, qs(t->turnierart));
    Turnier ohneTitel;
    ohneTitel.startgruppe = t->startgruppe;
    ohneTitel.startklasse = t->startklasse;
    ohneTitel.turnierart = t->turnierart;
    m_titel->setPlaceholderText(anzeigeTitel(ohneTitel, m_turnier));
    // Platzierungsrunde zur Qualifikation (JMC, TSO I 21.3) und Stichrunde um Meisterschaftsplätze (F I 6.5.6).
    const Stichrundenregel *q = m_k.regelwerk ? qualifikationsregel(*t, *m_k.regelwerk) : nullptr;
    const bool jmc = q && q->zweck == "qualifikation";
    QStringList ueblich;
    if (jmc)
        for (const int n : q->berechtigt)
            ueblich << QString::number(n);
    const bool moeglich = m_k.regelwerk && meisterschaftsplaetzeMoeglich(*t, *m_k.regelwerk);
    m_berechtigt->setEnabled(moeglich);
    m_berechtigt->setPlaceholderText(!moeglich         ? tr("nur bei Meisterschaften und Qualifikationsturnieren")
                                     : !jmc            ? tr("keine")
                                     : ueblich.isEmpty() ? tr("laut Ausschreibung")
                                                         : tr("nach der TSO: %1").arg(ueblich.join(tr(" oder "))));
    m_berechtigt->setText(moeglich && t->meisterschaftsplaetze > 0 ? QString::number(t->meisterschaftsplaetze) : QString());
    // Abgeschlossen: Titel und Nummern bleiben offen, alles, was Ergebnis und Bericht betrifft, ist zu.
    const QString zu = kernText(aenderungGesperrt(*m_k.v, *t));
    for (QWidget *w : std::initializer_list<QWidget *>{m_datum, m_uhrzeit, m_wettbewerbsart, m_turnierform, m_startgruppe, m_startklasse, m_turnierart, m_taenze})
        w->setEnabled(zu.isEmpty());
    if (!zu.isEmpty()) {
        m_berechtigt->setEnabled(false);
        m_verband->setEnabled(false);
    }
    m_sperre->setText(zu);
    m_sperre->setVisible(!zu.isEmpty());
    m_fuellt = false;
}

void TurnierSeite::auswahlGeaendert(QComboBox *box)
{
    Turnier *t = turnier();
    if (m_fuellt || !t || abgewiesen(aenderungGesperrt(*m_k.v, *t)))
        return;
    std::string wert = ss(box->currentData().toString());
    if (box->currentData().toString() == kAndereAngabe) {
        wert = ss(QInputDialog::getText(this, tr("Andere Angabe"), box == m_startgruppe ? tr("Altersklasse laut Turnierkalender") : tr("Startklasse laut Turnierkalender")).trimmed());
        if (wert.empty()) {
            fuelleAuswahl();
            return;
        }
    }
    const auto angaben = [t] { return std::tie(t->wettbewerbsart, t->turnierform, t->startgruppe, t->startklasse, t->turnierart, t->taenze); };
    const auto vorher = std::make_tuple(t->wettbewerbsart, t->turnierform, t->startgruppe, t->startklasse, t->turnierart, t->taenze);
    if (box == m_wettbewerbsart) {
        if (wert != t->wettbewerbsart && turnierGewertet(*t)) { // UX3-4, wie bei der Turnierart
            fuelleAuswahl();
            abgewiesen(satz("Für dieses Turnier sind schon Wertungen erfasst. Die Wettbewerbsart lässt sich nicht mehr ändern."));
            return;
        }
        t->wettbewerbsart = wert;
        // Andere Wettbewerbsart, andere Listen: Was es dort nicht gibt, bekommt den
        // ersten Wert der Art (Formation: Liga statt Startklasse, „Vortrag“ statt
        // Tänze). Sind schon Runden angelegt, bleibt alles stehen.
        if (const Wettbewerbsart *wa = wettbewerbsart(); wa && t->runden.empty())
            passeAnWettbewerbsart(*t, *wa);
    } else if (box == m_turnierform) {
        t->turnierform = wert;
    } else if (box == m_startgruppe) {
        // WDSF Solo und Synchro: Juvenile I tanzt weniger Tänze. Nur wenn die Tänze bisher die der alten Gruppe waren.
        const Wettbewerbsart *wa = wettbewerbsart();
        const auto alt = wa ? wa->vorbelegteTaenze(t->turnierart, t->startklasse, t->startgruppe) : std::vector<std::string>{};
        t->startgruppe = wert;
        const auto neu = wa ? wa->vorbelegteTaenze(t->turnierart, t->startklasse, wert) : alt;
        if (neu != alt && t->taenze == alt)
            setzeTaenze(*t, neu); // mit Wertungen bleiben die Tänze stehen
    } else if (box == m_startklasse) {
        wechsleStartklasse(*t, wettbewerbsart(), wert); // Tänze folgen der Klasse, eigene Auswahl bleibt
    } else if (box == m_turnierart) {
        if (wert != t->turnierart && turnierGewertet(*t)) {
            abgewiesen(satz("Für dieses Turnier sind schon Wertungen erfasst. Die Turnierart lässt sich nicht mehr ändern."));
            return;
        }
        t->turnierart = wert;
        const Wettbewerbsart *wa = wettbewerbsart();
        if (wa && wa->turnierart(wert))
            belegeTaenzeVor(*t, *wa);
    }
    if ((box == m_wettbewerbsart || box == m_turnierform) && m_k.regelwerk && t->stichrunden.empty()) {
        const Stichrundenregel *q = qualifikationsregel(*t, *m_k.regelwerk);
        if (q && q->zweck == "qualifikation") {
            if (t->meisterschaftsplaetze == 0 && q->berechtigt.size() == 1)
                t->meisterschaftsplaetze = q->berechtigt.front();
        } else if (!meisterschaftsplaetzeMoeglich(*t, *m_k.regelwerk)) {
            t->meisterschaftsplaetze = 0;
        }
    }
    if (angaben() != vorher) // UX3-2: Ergebnisliste, Bericht und ESV-Datei nennen diese Angaben
        unterlagenVeraltet(*t);
    fuelleAuswahl();
    fuelleTaenze();
    pruefeWertungsrichter();
    m_kopf->setText(anzeigeTitel(*t, m_turnier));
    m_k.geaendert();
}

int TurnierSeite::tanzanzahl() const
{
    const Turnier *t = turnier();
    const Wettbewerbsart *wa = wettbewerbsart();
    return t && wa ? wa->tanzanzahl(t->turnierart, t->startklasse, t->startgruppe) : 0;
}

void TurnierSeite::fuelleTaenze()
{
    const Turnier *t = turnier();
    if (!t)
        return;
    m_fuellt = true;
    const int zuWaehlen = tanzanzahl();
    m_taenzeHinweis->setText(zuWaehlen ? tr("<b>Tänze</b> (nach dem Regelwerk zu wählen: %1)").arg(zuWaehlen)
                                       : tr("<b>Tänze</b> (Vorbelegung aus der Turnierart, abwählbar)"));
    m_taenze->clear();
    std::vector<std::string> alle;
    const Wettbewerbsart *wa = wettbewerbsart();
    if (const Turnierart *art = wa ? wa->turnierart(t->turnierart) : nullptr)
        alle = art->taenze;
    for (const auto &tanz : t->taenze)
        if (std::find(alle.begin(), alle.end(), tanz) == alle.end())
            alle.push_back(tanz);
    for (const auto &name : alle) {
        auto *item = new QListWidgetItem(anzeigeTanz(name), m_taenze);
        item->setData(Qt::UserRole, qs(name)); // gespeichert wird immer der Name des Regelwerks
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        const bool an = std::find(t->taenze.begin(), t->taenze.end(), name) != t->taenze.end();
        item->setCheckState(an ? Qt::Checked : Qt::Unchecked);
    }
    m_fuellt = false;
}

void TurnierSeite::taenzeUebernehmen()
{
    Turnier *t = turnier();
    if (m_fuellt || !t)
        return;
    std::vector<std::string> neu;
    for (int i = 0; i < m_taenze->count(); ++i)
        if (m_taenze->item(i)->checkState() == Qt::Checked)
            neu.push_back(m_taenze->item(i)->data(Qt::UserRole).toString().toStdString());
    if (abgewiesen(aenderungGesperrt(*m_k.v, *t)) || abgewiesen(taenzeGesperrt(*t, neu)))
        return;
    m_sperre->hide();
    setzeTaenze(*t, neu);
    m_k.geaendert();
}

// Nennt den Grund und stellt die Felder auf den gespeicherten Stand zurück. false = nichts gesperrt.
bool TurnierSeite::abgewiesen(const std::string &grund)
{
    if (grund.empty())
        return false;
    const Turnier *t = turnier();
    m_fuellt = true;
    setzeDatum(m_datum, t->datum);
    const QTime zeit = QTime::fromString(qs(t->uhrzeit), QStringLiteral("HH:mm"));
    m_uhrzeit->setTime(zeit.isValid() ? zeit : QTime(0, 0));
    m_fuellt = false;
    zeigeVerband();
    fuelleAuswahl();
    fuelleTaenze();
    m_sperre->setText(kernText(grund));
    m_sperre->show();
    return true;
}

void TurnierSeite::fuelleWertungsrichter()
{
    const Turnier *t = turnier();
    if (!t)
        return;
    m_fuellt = true;
    const auto &pool = m_k.v->wertungsrichter;
    const bool gesperrt = wertungsgerichtGesperrt(*t);
    m_wrGesperrt->setVisible(gesperrt);
    const Tabellenaufbau aufbau(m_wr);
    m_wr->setRowCount(static_cast<int>(pool.size()));
    for (int z = 0; z < m_wr->rowCount(); ++z) {
        const Wertungsrichter &w = pool[static_cast<size_t>(z)];
        auto *an = new QTableWidgetItem;
        an->setFlags(gesperrt ? Qt::ItemIsSelectable : Qt::ItemIsEnabled | Qt::ItemIsUserCheckable | Qt::ItemIsSelectable);
        const bool drin = std::find(t->wertungsrichterIds.begin(), t->wertungsrichterIds.end(), w.id)
                          != t->wertungsrichterIds.end();
        an->setCheckState(drin ? Qt::Checked : Qt::Unchecked);
        an->setData(Qt::UserRole, w.id);
        m_wr->setItem(z, 0, an);
        m_wr->setItem(z, 1, festesItem(qs(w.kennung), Qt::AlignCenter));
        m_wr->setItem(z, 2, festesItem(qs(w.name)));
        QString verein = qs(w.verein.name);
        if (!w.verein.ltv.empty())
            verein += QStringLiteral(" (%1)").arg(qs(w.verein.ltv));
        m_wr->setItem(z, 3, festesItem(verein));
    }
    m_fuellt = false;
    pruefeWertungsrichter();
}

void TurnierSeite::wrAngekreuzt(QTableWidgetItem *item)
{
    Turnier *t = turnier();
    if (m_fuellt || !t || item->column() != 0)
        return;
    const int id = item->data(Qt::UserRole).toInt();
    const bool an = item->checkState() == Qt::Checked;
    auto zuruecksetzen = [&] {
        const QSignalBlocker b(m_wr);
        item->setCheckState(an ? Qt::Unchecked : Qt::Checked);
    };
    if (wertungsgerichtGesperrt(*t)) { // inzwischen gewertet, z. B. über ein Digi
        zuruecksetzen();
        QMetaObject::invokeMethod(this, &TurnierSeite::fuelleWertungsrichter, Qt::QueuedConnection); // Sperre zeigen
        return;
    }
    // Läuft die erste Runde schon, ist aber noch nichts erfasst: Korrektur einer falschen
    // Zuteilung, mit Vermerk. Ein Austausch (TSO D 8.2, D 6.2) geht über den Ablauf.
    std::string vermerk;
    if (turnierHatBegonnen(*t)) {
        const QString titel = tr("Zuteilung berichtigen");
        const QString text = tr("Das Turnier hat begonnen, es ist aber noch nichts erfasst: Eine falsche Zuteilung lässt sich noch "
                                "berichtigen. Ausfall oder Ersatz: Turnierfenster, Reiter der laufenden Runde, „Wertungsrichter: Ausfall / Tausch …“.\n\n"
                                "Mit OK bestätigen: Die Eingabe war falsch und wird berichtigt, es wird niemand ausgetauscht.\n\n"
                                "Begründung für den Turnierbericht:");
        const QString grund = (m_abfrage ? m_abfrage(titel, text) : QInputDialog::getText(this, titel, text)).trimmed();
        if (grund.isEmpty()) {
            zuruecksetzen();
            return;
        }
        const Wertungsrichter *w = findeWertungsrichter(*m_k.v, id);
        const std::string wer = w ? w->kennung + " " + w->name : std::to_string(id);
        const std::string fs = tsoFundstelle(regelnDesTurniers(*m_k.v, *t), Fundstelle::KeinAustauschWertungsrichter);
        const std::string kein = fs.empty() ? satz("kein Austausch") : satz("kein Austausch, %1", fs);
        vermerk = (an ? satz("Zuteilung vor der ersten Erfassung berichtigt (%1): %2 zugeteilt", kein, wer)
                      : satz("Zuteilung vor der ersten Erfassung berichtigt (%1): %2 abgewählt", kein, wer))
                  + satz(". Begründung: %1", grund.toStdString());
    }
    // Neue Zuteilung in der Reihenfolge der zentralen Liste.
    std::vector<int> neu;
    for (const Wertungsrichter &w : m_k.v->wertungsrichter) {
        const bool drin = w.id == id ? an
                                     : std::find(t->wertungsrichterIds.begin(), t->wertungsrichterIds.end(), w.id)
                                           != t->wertungsrichterIds.end();
        if (drin)
            neu.push_back(w.id);
    }
    if (!aendereZuteilung(*t, neu)) {
        zuruecksetzen();
        return;
    }
    if (!vermerk.empty())
        vermerke(*t, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), "Wertungsgericht", vermerk);
    pruefeWertungsrichter();
    m_k.geaendert();
}

void TurnierSeite::kopiereZuteilung(const std::vector<int> &ziele)
{
    kopiereWertungsrichter(*m_k.v, m_turnier, ziele);
    m_k.geaendert();
}

bool TurnierSeite::uebernehmePanel(int panelId)
{
    Turnier *t = turnier();
    if (!t || !wendePanelAn(*m_k.v, *t, panelId))
        return false;
    fuelleWertungsrichter();
    m_k.geaendert();
    return true;
}

void TurnierSeite::panelMenue()
{
    QMenu *menue = m_panelKnopf->menu();
    menue->clear();
    if (m_k.v->panels.empty()) {
        menue->addAction(tr("Noch keine Wertungspanels – unter „Stammdaten → Wertungspanels“ anlegen"))->setEnabled(false);
        return;
    }
    // Nach Turnierbeginn kein Tausch des ganzen Wertungsgerichts (TSO D 8.2); der Kern lehnt ihn ebenfalls ab.
    const Turnier *t = turnier();
    const bool begonnen = t && turnierHatBegonnen(*t);
    if (begonnen)
        menue->addAction(tr("Das Turnier hat begonnen – das Wertungsgericht bleibt"))->setEnabled(false);
    for (const Panel &p : m_k.v->panels) {
        const int id = p.id;
        menue->addAction(tr("%1 (%2 Wertungsrichter)").arg(qs(p.name)).arg(p.wertungsrichterIds.size()), this,
                         [this, id] { uebernehmePanel(id); })
            ->setEnabled(!begonnen);
    }
    m_panelKnopf->setToolTip(begonnen ? tr("Das Turnier hat begonnen: Das Wertungsgericht wird nicht mehr als Ganzes getauscht. Ausfall oder Ersatz: Turnierfenster, Reiter der laufenden Runde, „Wertungsrichter: Ausfall / Tausch …“.")
                                      : tr("Eine der unter „Wertungspanels“ angelegten Gruppen für dieses Turnier übernehmen"));
}

void TurnierSeite::setzeFlaeche(int flaecheId)
{
    Turnier *t = turnier();
    if (!t)
        return;
    t->flaecheId = flaecheId;
    m_flaeche->setCurrentIndex(std::max(0, m_flaeche->findData(flaecheId)));
    m_k.geaendert();
}

static QString rollenname(const Turnier &t, Planrolle r)
{
    switch (r) {
    case Planrolle::Turnierleiter: return kernText(leiterbezeichnung(t));
    case Planrolle::Beisitzer: return TurnierSeite::tr("Beisitzer");
    case Planrolle::Chairperson: return TurnierSeite::tr("Chairperson");
    case Planrolle::Protokoll: return TurnierSeite::tr("Protokoll");
    case Planrolle::Musik: return TurnierSeite::tr("Musik/DJ");
    case Planrolle::Wertungsrichter: break;
    }
    return {};
}

// R4-DTV-Z-02: nach dem Kopieren dieselbe Warnung wie bei der Auswahl von Hand, für alle Ziele in einer Meldung. Gesperrt wird nichts.
static void warneKopierteLeitung(QWidget *eltern, const Veranstaltung &v, const std::vector<std::pair<int, Rollen>> &vorher)
{
    QStringList texte;
    std::optional<EsvBestand> bestand; // nur laden, wenn sich etwas geändert hat
    for (const auto &[index, rollen] : vorher) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(index)];
        Turnier alt = t;
        alt.rollen = rollen;
        for (const Planrolle r : {Planrolle::Turnierleiter, Planrolle::Beisitzer, Planrolle::Chairperson}) {
            const std::vector<int> schon = eingeteilte(alt, r);
            for (int id : eingeteilte(t, r)) {
                const Funktionaer *f = std::find(schon.begin(), schon.end(), id) == schon.end() ? findeFunktionaer(v, id) : nullptr;
                if (!f)
                    continue;
                if (!bestand)
                    bestand = esvBestand();
                if (const QString w = leitungslizenzWarnung(*f, t, *bestand); !w.isEmpty())
                    texte << QStringLiteral("%1, %2: %3").arg(anzeigeTitel(t, index), rollenname(t, r), w);
            }
        }
    }
    if (!texte.isEmpty()) {
        if (leitungslizenzErsatz())
            leitungslizenzErsatz()(texte.join(u'\n'));
        else
            Systemmeldung::warning(eltern, EsvLizenzDialog::tr("Turnierleiterlizenz prüfen"), texte.join(u'\n'));
    }
    for (const auto &[index, rollen] : vorher) // nur WDSF, sonst ohne Wirkung
        warneDjLizenz(eltern, v, v.turniere[static_cast<std::size_t>(index)], rollen);
}

std::unique_ptr<QDialog> TurnierSeite::kopierdialog(bool leitung)
{
    const Turnier *t = turnier();
    if (!t)
        return nullptr;
    auto dialog = std::make_unique<QDialog>(this);
    dialog->setWindowTitle(leitung ? tr("Turnierleitung kopieren") : tr("Zuteilung kopieren"));
    auto *l = new QVBoxLayout(dialog.get());
    const QString titel = anzeigeTitel(*t, m_turnier);
    auto *kopf = new QLabel(leitung ? tr("Diese Aufgaben von „%1“ in andere Turniere übernehmen:").arg(titel)
                                    : tr("Die %1 Wertungsrichter von „%2“ in diese Turniere übernehmen:").arg(t->wertungsrichterIds.size()).arg(titel),
                            dialog.get());
    kopf->setWordWrap(true);
    l->addWidget(kopf);

    // Nur besetzte Rollen: Eine leere würde im Ziel nichts ändern.
    std::vector<std::pair<Planrolle, QCheckBox *>> haken;
    std::vector<Planrolle> besetzt;
    QStringList namen;
    for (const Planrolle r : kLeitungsrollen) {
        QStringList personen;
        for (int id : eingeteilte(*t, r))
            if (const Funktionaer *f = findeFunktionaer(*m_k.v, id))
                personen << qs(f->name);
        if (personen.isEmpty())
            continue;
        besetzt.push_back(r);
        namen << rollenname(*t, r);
        if (!leitung)
            continue;
        const QString voll = QStringLiteral("%1: %2").arg(namen.last(), personen.join(QStringLiteral(", ")));
        const QString kurz = dialog->fontMetrics().elidedText(voll, Qt::ElideRight, 480);
        auto *h = new QCheckBox(QString(kurz).replace(u'&', QStringLiteral("&&")), dialog.get());
        h->setChecked(true);
        if (kurz != voll)
            h->setToolTip(voll);
        l->addWidget(h);
        haken.emplace_back(r, h);
    }
    if (leitung) {
        if (haken.empty()) {
            auto *leer = new QLabel(tr("In diesem Turnier ist noch niemand eingetragen."), dialog.get());
            leer->setWordWrap(true);
            l->addWidget(leer);
        }
        l->addWidget(new QLabel(tr("In diese Turniere:"), dialog.get()));
    }

    auto *liste = new QListWidget(dialog.get());
    liste->setAccessibleName(tr("Turniere"));
    bool rolleFehlt = false; // ein Ziel kennt eine der Rollen nicht
    for (int i = 0; i < static_cast<int>(m_k.v->turniere.size()); ++i) {
        if (i == m_turnier)
            continue;
        const Turnier &x = m_k.v->turniere[static_cast<size_t>(i)];
        // Begonnene Turniere behalten Wertungsgericht (TSO D 8.2) und Turnierleitung (D 2.2): nicht wählbar.
        const bool begonnen = turnierHatBegonnen(x);
        auto *item = new QListWidgetItem(begonnen ? tr("%1 – hat begonnen").arg(anzeigeTitel(x, i)) : anzeigeTitel(x, i), liste);
        item->setFlags(begonnen ? Qt::NoItemFlags : Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Unchecked);
        item->setData(Qt::UserRole, x.id);
        if (begonnen)
            item->setToolTip(leitung ? tr("Das Turnier hat begonnen: Turnierleiter und Beisitzer wechseln während des Turniers nicht (TSO D 2.2). Einen begründeten Ausnahmefall im Turnier selbst eintragen.")
                                     : tr("Das Turnier hat begonnen: Das Wertungsgericht wird nicht mehr als Ganzes getauscht. Ausfall oder Ersatz: Turnierfenster, Reiter der laufenden Runde, „Wertungsrichter: Ausfall / Tausch …“."));
        else
            rolleFehlt = rolleFehlt || std::any_of(besetzt.begin(), besetzt.end(), [&x](Planrolle r) { return !rolleVorgesehen(x, r); });
    }
    l->addWidget(liste);
    QCheckBox *mit = nullptr;
    if (!leitung && !besetzt.empty()) {
        mit = new QCheckBox(tr("Turnierleitung mitkopieren (%1)").arg(namen.join(QStringLiteral(", "))), dialog.get());
        l->addWidget(mit);
    }
    if (rolleFehlt) {
        auto *hinweis = new QLabel(tr("Aufgaben, die der Verband eines Turniers nicht kennt (z. B. Beisitzer bei der WDSF), werden dort nicht eingetragen."), dialog.get());
        hinweis->setObjectName(QStringLiteral("hinweis"));
        hinweis->setWordWrap(true);
        l->addWidget(hinweis);
    }
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, dialog.get());
    l->addWidget(knoepfe);
    QPushButton *ok = knoepfe->button(QDialogButtonBox::Ok);
    ok->setText(tr("Kopieren"));
    const auto ziele = [liste] {
        std::vector<int> ids;
        for (int i = 0; i < liste->count(); ++i)
            if (liste->item(i)->checkState() == Qt::Checked)
                ids.push_back(liste->item(i)->data(Qt::UserRole).toInt());
        return ids;
    };
    const auto rollen = [haken, besetzt, mit, leitung] {
        std::vector<Planrolle> r;
        for (const auto &[rolle, h] : haken)
            if (h->isChecked())
                r.push_back(rolle);
        return !leitung && mit && mit->isChecked() ? besetzt : r;
    };
    const auto aktualisiere = [ok, ziele, rollen, leitung] { ok->setEnabled(!ziele().empty() && (!leitung || !rollen().empty())); };
    connect(liste, &QListWidget::itemChanged, dialog.get(), aktualisiere);
    for (const auto &[rolle, h] : haken)
        connect(h, &QCheckBox::toggled, dialog.get(), aktualisiere);
    aktualisiere();
    connect(knoepfe, &QDialogButtonBox::accepted, dialog.get(), &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, dialog.get(), &QDialog::reject);
    connect(dialog.get(), &QDialog::accepted, this, [this, ziele, rollen, leitung, von = t->id] {
        // Im Netz kann während des Dialogs ein neuer Stand gekommen sein: über die IDs suchen.
        const auto &turniere = m_k.v->turniere;
        const auto index = [&turniere](int id) {
            const auto x = std::find_if(turniere.begin(), turniere.end(), [id](const Turnier &y) { return y.id == id; });
            return x == turniere.end() ? -1 : static_cast<int>(x - turniere.begin());
        };
        const int quelle = index(von);
        std::vector<int> nach;
        for (int id : ziele())
            nach.push_back(index(id));
        if (quelle < 0 || nach.empty())
            return;
        std::vector<std::pair<int, Rollen>> vorher;
        for (int i : nach)
            if (i >= 0)
                vorher.emplace_back(i, turniere[static_cast<std::size_t>(i)].rollen);
        if (!leitung)
            kopiereWertungsrichter(*m_k.v, quelle, nach);
        kopiereTurnierleitung(*m_k.v, quelle, nach, rollen());
        m_k.geaendert();
        warneKopierteLeitung(this, *m_k.v, vorher);
    });
    return dialog;
}

void TurnierSeite::pruefeWertungsrichter()
{
    const Turnier *t = turnier();
    if (!t)
        return;
    int minimum = 3;
    QString form = qs(t->turnierform);
    WrZahlPruefung zahl;
    if (const Wettbewerbsart *wa = wettbewerbsart())
        for (const auto &f : wa->turnierformen)
            if (f.kuerzel == t->turnierform) {
                minimum = f.wertungsrichterMin;
                form = qs(f.name);
                if (verbandDesTurniers(*t) != Verband::TAF) // dort nur ein Hinweis (kern/ablaufhinweise.cpp)
                    zahl = pruefeWertungsrichterzahl(static_cast<int>(t->wertungsrichterIds.size()), f.wertungsrichterZulaessig,
                                                     f.wertungsrichterGenehmigungMoeglich, f.name, regelnDesTurniers(*m_k.v, *t));
            }
    const int n = static_cast<int>(t->wertungsrichterIds.size());
    m_wrZaehler->setText(tr("<b>%1</b> von %2 Wertungsrichtern der Veranstaltung zugeteilt")
                             .arg(n)
                             .arg(m_k.v->wertungsrichter.size()));
    QStringList w;
    if (zahl.status != WrZahl::InOrdnung) // derselbe Satz wie in der Prüfung vor dem Start
        w << kernText(zahl.text);
    else if (n < minimum)
        w << tr("%1 Wertungsrichter zugeteilt – für %2 sind mindestens %3 vorgesehen.")
                 .arg(n)
                 .arg(form.isEmpty() ? tr("diese Turnierform") : kernText(form))
                 .arg(minimum);
    const std::vector<int> zulaessig = wertungsgerichtslage(*m_k.v, *t, 0).zulaessig;
    if (zahl.status == WrZahl::InOrdnung && n > 0 && n % 2 == 0 && !geradeWertungsrichterzahlVorgesehen(*t)
        && std::find(zulaessig.begin(), zulaessig.end(), n) == zulaessig.end())
        w << tr("Gerade Anzahl: Eine Mehrheit ist dann nicht immer eindeutig. Üblich ist eine "
                "ungerade Zahl von Wertungsrichtern.");
    for (const Pruefhinweis &p : pruefeWertungsgericht(wertungsgerichtslage(*m_k.v, *t, 0))) // Vereine, Doppelrollen wie vor dem Start
        if (!p.zahl && !p.abweichung)
            w << kernText(p.text);
    for (const std::string &x : doppelrollenHinweise(*m_k.v, *t)) // R4-BC-1
        w << kernText(x);
    m_wrWarnung->setText(w.join(QLatin1Char('\n')));
}

void TurnierSeite::fuelleRollen()
{
    const Turnier *t = turnier();
    if (!t)
        return;
    m_fuellt = true;
    const std::pair<QComboBox *, int> rollen[] = {
        {m_turnierleiter, t->rollen.turnierleiterId},
        {m_beisitzer, t->rollen.beisitzerIds.empty() ? 0 : t->rollen.beisitzerIds.front()},
        {m_chairman, t->rollen.chairmanId}};
    for (const auto &[box, id] : rollen) {
        box->clear();
        box->addItem(tr("–"), 0);
        for (const Funktionaer &f : m_k.v->funktionaere) {
            QString text = qs(f.name);
            if (!f.verein.name.empty())
                text += QStringLiteral(" (%1)").arg(qs(f.verein.name));
            box->addItem(text, f.id);
        }
        box->setCurrentIndex(std::max(0, box->findData(id)));
    }
    for (const auto &[knopf, ids] : {std::pair{m_protokoll, &t->rollen.protokollIds}, std::pair{m_musik, &t->rollen.musikIds}}) {
        QStringList namen;
        for (int id : *ids)
            if (const Funktionaer *f = findeFunktionaer(*m_k.v, id))
                namen << qs(f->name).replace(u'&', QStringLiteral("&&"));
        knopf->setText(namen.isEmpty() ? tr("– wählen …") : namen.join(QStringLiteral(", ")));
    }
    m_fuellt = false;
}

// Auswahl für Rollen mit mehreren Personen. Wer schon eingetragen ist, behält seinen Platz in der Reihenfolge.
void TurnierSeite::waehlePersonen(const QString &rolle, std::vector<int> Rollen::*feld)
{
    Turnier *t = turnier();
    if (m_fuellt || !t)
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(rolle);
    auto *l = new QVBoxLayout(&dialog);
    auto *liste = new QListWidget(&dialog);
    liste->setAccessibleName(rolle);
    const std::vector<int> &alt = t->rollen.*feld;
    for (const Funktionaer &f : m_k.v->funktionaere) {
        QStringList zusatz;
        for (const std::string &x : {f.funktion, f.verein.name})
            if (!x.empty())
                zusatz << qs(x);
        auto *item = new QListWidgetItem(zusatz.isEmpty() ? qs(f.name) : QStringLiteral("%1 (%2)").arg(qs(f.name), zusatz.join(QStringLiteral(", "))), liste);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        item->setCheckState(std::find(alt.begin(), alt.end(), f.id) != alt.end() ? Qt::Checked : Qt::Unchecked);
        item->setData(Qt::UserRole, f.id);
    }
    if (liste->count() == 0)
        l->addWidget(new QLabel(tr("Die Liste „Turnierleitung“ der Veranstaltung ist noch leer. Dort zuerst die Personen anlegen."), &dialog));
    l->addWidget(liste);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(knoepfe, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    l->addWidget(knoepfe);
    if (dialog.exec() != QDialog::Accepted)
        return;
    t = turnier(); // im Netz kann während des Dialogs ein neuer Stand gekommen sein
    if (!t)
        return;
    std::vector<int> gewaehlt;
    for (int i = 0; i < liste->count(); ++i)
        if (liste->item(i)->checkState() == Qt::Checked)
            gewaehlt.push_back(liste->item(i)->data(Qt::UserRole).toInt());
    std::vector<int> neu;
    for (int id : t->rollen.*feld)
        if (std::find(gewaehlt.begin(), gewaehlt.end(), id) != gewaehlt.end())
            neu.push_back(id);
    for (int id : gewaehlt)
        if (std::find(neu.begin(), neu.end(), id) == neu.end())
            neu.push_back(id);
    if (neu == t->rollen.*feld)
        return;
    const Rollen vorher = t->rollen;
    t->rollen.*feld = std::move(neu);
    fuelleRollen();
    for (FormSpiegel *s : std::as_const(m_spiegel))
        s->spiegele();
    m_k.geaendert();
    warneDjLizenz(this, *m_k.v, *t, vorher);
}

void TurnierSeite::beginneNeu()
{
    zeigeTurnierdaten();
    m_startgruppe->setFocus();
}

QString sonderstartName(Sonderstart s)
{
    switch (s) {
    case Sonderstart::Keine: break;
    case Sonderstart::MittanzenderSieger: return QObject::tr("mittanzender Sieger");
    case Sonderstart::Aufsteiger: return QObject::tr("Aufsteiger");
    }
    return QObject::tr("ohne Besonderheit");
}

QString sonderstartZusatz(Sonderstart s)
{
    return s == Sonderstart::Keine ? QString() : QStringLiteral(" (") + sonderstartName(s) + u')';
}

bool leitungswechselBestaetigt(QWidget *eltern, const Veranstaltung &v, Turnier &t, const Rollen &neu,
                               const std::string &jetzt,
                               const std::function<QString(const QString &, const QString &)> &abfrage)
{
    const auto hinweise = pruefeLeitungswechsel(t.rollen, neu, turnierHatBegonnen(t), verbandDesTurniers(t));
    // R4-BC-1: Übernimmt während des Turniers jemand die Leitung, der hier wertet, gehört auch das in Frage und Bericht.
    std::vector<std::string> doppelt;
    if (turnierHatBegonnen(t)) {
        Turnier danach = t;
        danach.rollen = neu;
        doppelt = doppelrollenHinweise(v, danach);
        const std::vector<std::string> schon = doppelrollenHinweise(v, t);
        std::erase_if(doppelt, [&schon](const std::string &x) { return std::find(schon.begin(), schon.end(), x) != schon.end(); });
    }
    if (hinweise.empty() && doppelt.empty())
        return true;
    QStringList texte;
    for (const auto &h : hinweise)
        texte << kernText(h.text);
    for (const std::string &x : doppelt)
        texte << kernText(x);
    const QString titel = QObject::tr("Wechsel in der Turnierleitung");
    const bool d22 = verbandDesTurniers(t) != Verband::TAF && (t.rollen.turnierleiterId != neu.turnierleiterId || t.rollen.beisitzerIds != neu.beisitzerIds); // D 2.2 nennt die Chairperson nicht
    const QString frage = texte.join(QLatin1Char('\n'))
                          + (d22 ? QObject::tr("\n\nNur in begründeten Ausnahmefällen. Begründung für den Turnierbericht:")
                                 : QObject::tr("\n\nBegründung für den Turnierbericht:"));
    QString grund;
    if (abfrage) {
        grund = abfrage(titel, frage);
    } else {
        bool ok = false;
        grund = QInputDialog::getText(eltern, titel, frage, QLineEdit::Normal, QString(), &ok);
        if (!ok)
            grund.clear();
    }
    grund = grund.trimmed();
    if (grund.isEmpty())
        return false;
    auto name = [&](int id) {
        const Funktionaer *f = id ? findeFunktionaer(v, id) : nullptr;
        return f ? f->name : std::string("–");
    };
    std::string text;
    if (t.rollen.turnierleiterId != neu.turnierleiterId)
        text += verbandDesTurniers(t) == Verband::TAF
                    ? satz("Supervisor gewechselt: %1 → %2. ", name(t.rollen.turnierleiterId), name(neu.turnierleiterId))
                    : satz("Turnierleiter gewechselt: %1 → %2. ", name(t.rollen.turnierleiterId), name(neu.turnierleiterId));
    const int bAlt = t.rollen.beisitzerIds.empty() ? 0 : t.rollen.beisitzerIds.front();
    const int bNeu = neu.beisitzerIds.empty() ? 0 : neu.beisitzerIds.front();
    if (t.rollen.beisitzerIds != neu.beisitzerIds)
        text += satz("Beisitzer gewechselt: %1 → %2. ", name(bAlt), name(bNeu));
    if (t.rollen.chairmanId != neu.chairmanId)
        text += satz("Chairperson gewechselt: %1 → %2. ", name(t.rollen.chairmanId), name(neu.chairmanId));
    for (const std::string &x : doppelt)
        text += x + " ";
    vermerke(t, jetzt, "Turnierleitung",
             text + (d22 ? satz("Begründung: %1 (TSO D 2.2)", grund.toStdString()) : satz("Begründung: %1", grund.toStdString())));
    return true;
}

void TurnierSeite::rolleGewaehlt()
{
    Turnier *t = turnier();
    if (m_fuellt || !t)
        return;
    Rollen neu = t->rollen;
    neu.turnierleiterId = m_turnierleiter->currentData().toInt();
    const int beisitzer = m_beisitzer->currentData().toInt();
    // Weitere Beisitzer (z. B. aus einer Datei) bleiben hinter dem ersten erhalten.
    if (beisitzer == 0) {
        if (!neu.beisitzerIds.empty())
            neu.beisitzerIds.erase(neu.beisitzerIds.begin());
    } else if (neu.beisitzerIds.empty()) {
        neu.beisitzerIds.push_back(beisitzer);
    } else {
        neu.beisitzerIds.front() = beisitzer;
    }
    neu.chairmanId = m_chairman->currentData().toInt();
    if (!leitungswechselBestaetigt(this, *m_k.v, *t, neu,
                                   QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), m_abfrage)) {
        fuelleRollen(); // abgelehnt: Auswahl zurücksetzen
        return;
    }
    const Rollen vorher = std::exchange(t->rollen, neu);
    m_k.geaendert();
    pruefeWertungsrichter();
    warneLeitungslizenz(this, *m_k.v, *t, vorher);
}

// ---------------------------------------------------------------------------
// Startliste
// ---------------------------------------------------------------------------

namespace {

const char *const kAnwesenheitText[] = {"offen", "anwesend", "fehlt entschuldigt", "fehlt unentschuldigt"};
const char *const kMeldestatusText[] = {"regulär", "nachgemeldet", "abgemeldet"};
// F I 6.6, C 16.3.4 (Reihenfolge wie Sonderstart)
const char *const kSonderstartText[] = {"–", "mittanzender Sieger", "Aufsteiger"};

} // namespace

StartlisteSeite::StartlisteSeite(Kontext &k, QWidget *eltern)
    : Seite(k, eltern)
{
    auto *layout = new QVBoxLayout(this);
    m_kopf = ueberschrift(QString());
    layout->addWidget(m_kopf);

    auto *knoepfe = new Umbruchzeile; // bricht um, statt das Hauptfenster breiter als kleine Bildschirme zu machen
    auto *plus = knopf(tr("Starter hinzufügen …"), this);
    auto *minus = knopf(tr("Aus dem Turnier nehmen …"), this);
    minus->setToolTip(tr("Streicht die Meldung aus diesem Turnier, samt schon erfassten Wertungen (mit Rückfrage). "
                         "Für eine Abmeldung die Spalte „Meldung“ benutzen."));
    knoepfe->addWidget(plus);
    knoepfe->addWidget(minus);
    m_sperren = knopf(tr("Vorläufig sperren …"), this);
    m_sperren->setObjectName(QStringLiteral("starterSperren"));
    m_sperren->setToolTip(tr("Der Starter ist nirgends mehr öffentlich zu sehen und tanzt nicht weiter. Nichts wird gelöscht; "
                             "die Sperre lässt sich jederzeit aufheben."));
    knoepfe->addWidget(m_sperren);
    // Testmodus (kern/testmodus.h): nur bei Veranstaltungen „Test: …“ sichtbar.
    m_teststarter = knopf(tr("Testpaare anlegen …"), this);
    m_teststarter->setToolTip(tr("Testmodus: legt die gewünschte Zahl erfundener Starter an und meldet sie in diesem Turnier."));
    knoepfe->addWidget(m_teststarter);
    knoepfe->addStretch();
    m_zaehler = new QLabel(this);
    knoepfe->addWidget(m_zaehler);
    knoepfe->addSpacing(abstand::kMittel);
    knoepfe->addWidget(druckKnopf(tr("Startliste drucken …"), Liste::Startliste));
    layout->addLayout(knoepfe);

    m_tabelle = new QTableWidget(0, 8, this);
    m_tabelle->setHorizontalHeaderLabels({tr("Startnr."), tr("Partner / Einzel / Team"), tr("Partnerin"), tr("Verein"),
                                         tr("Anwesenheit"), tr("Meldung"), tr("Sonderstart"), tr("Gesetzt")});
    QHeaderView *h = m_tabelle->horizontalHeader();
    h->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    h->setSectionResizeMode(1, QHeaderView::Stretch);
    h->setSectionResizeMode(2, QHeaderView::Stretch);
    h->setSectionResizeMode(3, QHeaderView::Stretch);
    h->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    h->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    h->setSectionResizeMode(6, QHeaderView::ResizeToContents);
    h->setSectionResizeMode(7, QHeaderView::ResizeToContents);
    m_tabelle->horizontalHeaderItem(7)->setToolTip(
        tr("Sternchenpaare (DM/RLT ab 18 Paaren, TSO F I 4.2.4/4.4.4): ★ gesetzt für die 1. Zwischenrunde, "
           "★★ für die 2. Zwischenrunde. Sie tanzen die Runden davor nicht; die Kreuzvorgabe sinkt um ihre Zahl "
           "(6.5.4.7)."));
    m_tabelle->verticalHeader()->hide();
    m_tabelle->setAlternatingRowColors(true);
    layout->addWidget(m_tabelle, 1);

    m_hinweis = new QLabel(this);
    m_hinweis->setObjectName(QStringLiteral("warnung"));
    m_hinweis->setWordWrap(true); // sonst wird das Turnierfenster so breit wie die Warnung
    layout->addWidget(m_hinweis);
    auto *erklaerung = new QLabel(tr("Namen und Verein gehören zum Starter der zentralen Liste und gelten in allen "
                                     "Turnieren, in denen er startet."),
                                  this);
    erklaerung->setObjectName(QStringLiteral("hinweis"));
    erklaerung->setWordWrap(true);
    layout->addWidget(erklaerung);

    connect(m_tabelle, &QTableWidget::itemChanged, this, &StartlisteSeite::zelleGeaendert);
    connect(plus, &QPushButton::clicked, this, &StartlisteSeite::fuegeHinzu);
    connect(minus, &QPushButton::clicked, this, &StartlisteSeite::entferne);
    connect(m_tabelle, &QTableWidget::currentCellChanged, this, &StartlisteSeite::zeigeSperrknopf);
    connect(&Expertenmodus::instanz(), &Expertenmodus::geaendert, this, [this] { zeigeSperrknopf(); });
    connect(m_sperren, &QPushButton::clicked, this, [this] {
        const QTableWidgetItem *nr = m_tabelle->item(m_tabelle->currentRow(), 0);
        if (nr && schalteSperre(this, m_k, nr->data(Qt::UserRole).toInt()))
            zeige(m_turnier);
    });
    connect(m_teststarter, &QPushButton::clicked, this, [this] {
        bool ok = false;
        const int n = QInputDialog::getInt(this, m_teststarter->text().remove(QStringLiteral(" …")),
                                           tr("Wie viele sollen zu diesem Turnier hinzukommen?"), 48, 1, 500, 1, &ok);
        if (ok)
            legeTeststarterAn(n);
    });
}

void StartlisteSeite::setzeEingebettet()
{
    m_kopf->hide();
    layout()->setContentsMargins(0, 0, 0, 0);
}

void StartlisteSeite::zeigeSperrknopf()
{
    const QTableWidgetItem *nr = m_tabelle->item(m_tabelle->currentRow(), 0);
    const Starter *s = nr ? findeStarter(*m_k.v, nr->data(Qt::UserRole).toInt()) : nullptr;
    // Ohne Expertenmodus nur das Aufheben; sichtbar, sobald irgendein Starter gesperrt ist.
    const bool sperren = expertenmodus();
    m_sperren->setVisible(sperren || std::any_of(m_k.v->starter.begin(), m_k.v->starter.end(), [](const Starter &x) { return x.gesperrt; }));
    m_sperren->setEnabled(s && (sperren || s->gesperrt));
    m_sperren->setText((s ? s->gesperrt : !sperren) ? tr("Sperre aufheben …") : tr("Vorläufig sperren …"));
}

void StartlisteSeite::zeileFuellen(int z, const Meldung &m)
{
    const Starter *s = findeStarter(*m_k.v, m.starterId);
    auto *nr = new QTableWidgetItem(QString::number(m.startnummer));
    nr->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    nr->setData(Qt::UserRole, m.starterId);
    if (s && s->gesperrt) {
        nr->setIcon(style()->standardIcon(QStyle::SP_MessageBoxWarning));
        nr->setToolTip(tr("Vorläufig gesperrt: öffentlich nicht zu sehen, tanzt nicht weiter."));
    }
    m_tabelle->setItem(z, 0, nr);
    const bool team = s && s->art == StarterArt::Team;
    m_tabelle->setItem(z, 1, new QTableWidgetItem(s ? (team ? qs(s->teamname) : personText(s->partner)) : QString()));
    auto *dame = new QTableWidgetItem(s && s->art == StarterArt::Paar ? personText(s->partnerin) : QString());
    if (s && s->art != StarterArt::Paar)
        dame->setFlags(Qt::ItemIsEnabled);
    m_tabelle->setItem(z, 2, dame);
    m_tabelle->setItem(z, 3, new QTableWidgetItem(s ? qs(s->verein.name) : QString()));
    if (s && s->ausEsv)
        for (int spalte : {1, 2, 3}) {
            QTableWidgetItem *i = m_tabelle->item(z, spalte);
            i->setFlags(i->flags() & ~Qt::ItemIsEditable);
            i->setToolTip(tr("Aus der ESV, hier nicht änderbar"));
        }

    // Vorhandene Auswahlfelder wiederverwenden: neu erzeugte würden erst später
    // gelöscht und bis dahin über den neuen liegen.
    const QString zu = turnier() ? kernText(aenderungGesperrt(*m_k.v, *turnier())) : QString();
    auto auswahl = [this, z, zu](int spalte, const char *const *texte, int anzahl, int wert, auto setzen) {
        if (auto *alt = qobject_cast<QComboBox *>(m_tabelle->cellWidget(z, spalte))) {
            const QSignalBlocker b(alt);
            alt->setCurrentIndex(wert);
            alt->setEnabled(zu.isEmpty());
            alt->setToolTip(zu);
            return;
        }
        auto *box = new QComboBox;
        box->setEnabled(zu.isEmpty());
        box->setToolTip(zu);
        for (int i = 0; i < anzahl; ++i)
            box->addItem(kernText(texte[i]));
        box->setCurrentIndex(wert);
        connect(box, &QComboBox::activated, this, [this, z, setzen](int i) {
            Turnier *t = turnier();
            if (!t || z >= static_cast<int>(t->meldungen.size()))
                return;
            const Meldung alt = t->meldungen[static_cast<size_t>(z)];
            Meldung neu = alt;
            setzen(neu, i);
            std::string grund = aenderungGesperrt(*m_k.v, *t); // inzwischen abgeschlossen
            if (grund.empty())
                grund = anwesenheitGesperrt(*m_k.v, *t, alt.starterId, neu.anwesenheit);
            if (grund.empty() && neu.status == Meldestatus::Abgemeldet && alt.status != neu.status)
                grund = teilnahmeGesperrt(*m_k.v, *t, alt.starterId);
            if (!grund.empty()) {
                zeige(m_turnier);
                m_hinweis->setText(kernText(grund));
                return;
            }
            setzen(t->meldungen[static_cast<size_t>(z)], i);
            if (t->meldungen[static_cast<size_t>(z)].status != alt.status) // Handeingabe: die ESV nimmt sie nicht zurück
                t->meldungen[static_cast<size_t>(z)].abmeldungAusEsv = false;
            m_k.geaendert();
            zeige(m_turnier);
        });
        m_tabelle->setCellWidget(z, spalte, box);
    };
    auswahl(4, kAnwesenheitText, 4, static_cast<int>(m.anwesenheit),
            [](Meldung &x, int i) { x.anwesenheit = static_cast<Anwesenheit>(i); });
    auswahl(5, kMeldestatusText, 3, static_cast<int>(m.status),
            [](Meldung &x, int i) { x.status = static_cast<Meldestatus>(i); });
    auswahl(6, kSonderstartText, 3, static_cast<int>(m.sonderstart),
            [](Meldung &x, int i) { x.sonderstart = static_cast<Sonderstart>(i); });

    // Sternchen: 0 = ungesetzt, 2 = ★ (1. ZR), 3 = ★★ (2. ZR). Andere
    // Werte (z. B. aus einem Import) werden angezeigt, aber nicht angeboten.
    // Nach dem Anlegen der ersten Runde gesperrt: das Starterfeld steht dann.
    const Turnier *tu = turnier();
    const bool gesperrt = tu && !tu->runden.empty();
    auto *stern = qobject_cast<QComboBox *>(m_tabelle->cellWidget(z, 7));
    if (!stern) {
        stern = new QComboBox;
        connect(stern, &QComboBox::activated, this, [this, z, stern](int i) {
            Turnier *t = turnier();
            if (!t || z >= static_cast<int>(t->meldungen.size()) || !t->runden.empty())
                return;
            t->meldungen[static_cast<size_t>(z)].gesetztFuerRunde = stern->itemData(i).toInt();
            m_k.geaendert();
            zeige(m_turnier);
        });
        m_tabelle->setCellWidget(z, 7, stern);
    }
    {
        const QSignalBlocker b(stern);
        stern->clear();
        stern->addItem(QStringLiteral("–"), 0);
        stern->addItem(tr("★ 1. Zwischenrunde"), 2);
        stern->addItem(tr("★★ 2. Zwischenrunde"), 3);
        if (m.gesetztFuerRunde != 0 && m.gesetztFuerRunde != 2 && m.gesetztFuerRunde != 3)
            stern->addItem(tr("gesetzt für Runde %1").arg(m.gesetztFuerRunde), m.gesetztFuerRunde);
        stern->setCurrentIndex(std::max(0, stern->findData(m.gesetztFuerRunde)));
        stern->setEnabled(!gesperrt);
        QStringList hilfe;
        if (m.weltranglistenplatz > 0)
            hilfe << tr("Weltrangliste der WDSF: Platz %1 (Stand %2).")
                         .arg(m.weltranglistenplatz)
                         .arg(QDate::fromString(QString::fromStdString(tu ? tu->weltranglisteStand : std::string()), Qt::ISODate)
                                  .toString(datumsmuster(QStringLiteral("dd.MM.yyyy"))));
        if (gesperrt)
            hilfe << tr("Nach dem Anlegen der ersten Runde nicht mehr änderbar.");
        stern->setToolTip(hilfe.join(QLatin1Char('\n')));
    }
}

void StartlisteSeite::zeige(int index)
{
    m_turnier = index;
    const Turnier *t = turnier();
    if (!t)
        return;
    m_kopf->setText(tr("Startliste – %1").arg(anzeigeTitel(*t, m_turnier)));
    m_teststarter->setVisible(istTestveranstaltung(*m_k.v));
    switch (starterartDesTurniers(*t, regelnDesTurniers(*m_k.v, *t))) {
    case StarterArt::Team: m_teststarter->setText(tr("Testteams anlegen …")); break;
    case StarterArt::Einzel: m_teststarter->setText(tr("Teststarter anlegen …")); break;
    case StarterArt::Paar: m_teststarter->setText(tr("Testpaare anlegen …")); break;
    }
    m_fuellt = true;
    const Tabellenaufbau aufbau(m_tabelle);
    m_tabelle->setRowCount(static_cast<int>(t->meldungen.size()));
    QMap<int, int> anzahl;
    for (const Meldung &m : t->meldungen)
        ++anzahl[m.startnummer];
    int anwesend = 0;
    for (int z = 0; z < m_tabelle->rowCount(); ++z) {
        const Meldung &m = t->meldungen[static_cast<size_t>(z)];
        zeileFuellen(z, m);
        if (anzahl.value(m.startnummer) > 1)
            m_tabelle->item(z, 0)->setBackground(fehlerFarbe());
        anwesend += m.anwesenheit == Anwesenheit::Anwesend ? 1 : 0;
    }
    m_fuellt = false;
    zeigeSperrknopf();
    m_zaehler->setText(tr("%1 gemeldet · %2 anwesend").arg(t->meldungen.size()).arg(anwesend));
    QStringList hinweise;
    for (const Meldung &m : t->meldungen)
        if (const Starter *s = findeStarter(*m_k.v, m.starterId); s && s->gesperrt)
            hinweise << tr("Nr. %1 ist vorläufig gesperrt: öffentlich nicht zu sehen, tanzt nicht weiter.").arg(m.startnummer);
    if (anzahl.size() < static_cast<int>(t->meldungen.size()))
        hinweise << tr("Startnummern sind nicht eindeutig (rot markiert).");
    for (const std::string &n : {nummernkonfliktHinweis(*m_k.v, *t), wdsfNummernHinweis(*m_k.v, *t)})
        if (!n.empty())
            hinweise << kernText(n);
    // Sternchenregeln (DM/RLT): Schwelle, Tabelle 4.2.4.5, Kreuzvorgabe nach Abzug.
    for (const std::string &s : sternchenHinweise(*t, regelnDesTurniers(*m_k.v, *t)))
        hinweise << kernText(s);
    m_hinweis->setText(hinweise.join(QLatin1Char('\n')));
}

QString nummerGesperrt(const Kontext &k, const Turnier &t, int starterId)
{
    if (k.turnierBearbeitetVon)
        for (int i = 0; i < static_cast<int>(k.v->turniere.size()); ++i) {
            const Turnier &x = k.v->turniere[static_cast<size_t>(i)];
            if (x.id != t.id && (!gleicherNummernkreis(*k.v, x, t) || !meldungVon(x, starterId)))
                continue;
            if (const QString wer = k.turnierBearbeitetVon(x.id); !wer.isEmpty())
                return StartlisteSeite::tr("„%1“ wird gerade an %2 bearbeitet. Bitte dort die Seite verlassen und "
                    "hier noch einmal versuchen.").arg(anzeigeTitel(x, i), wer);
        }
    return {};
}

void StartlisteSeite::geaendert()
{
    m_k.geaendert();
    if (beiAenderung)
        beiAenderung();
}

void StartlisteSeite::zelleGeaendert(QTableWidgetItem *item)
{
    Turnier *t = turnier();
    if (m_fuellt || !t || item->row() >= static_cast<int>(t->meldungen.size()))
        return;
    Meldung &m = t->meldungen[static_cast<size_t>(item->row())];
    Starter *s = findeStarter(*m_k.v, m.starterId);
    // Arbeitsplatz (2026-12-21): Starterdaten und einheitliche Startnummern
    // gehören dem Hauptrechner; nur die Meldungen dieses Turniers sind frei.
    if (const QString grund = m_k.starterGesperrt ? m_k.starterGesperrt() : QString();
        !grund.isEmpty()
        && (item->column() != 0 || m_k.v->startnummernModus != StartnummernModus::JeTurnier)) {
        m_hinweis->setText(kernText(grund));
        const QSignalBlocker b(m_tabelle);
        zeileFuellen(item->row(), m);
        return;
    }
    switch (item->column()) {
    case 0: {
        bool ok = false;
        const int nr = item->text().trimmed().toInt(&ok);
        if (const QString grund = nummerGesperrt(m_k, *t, m.starterId); !grund.isEmpty() && nr != m.startnummer) {
            m_hinweis->setText(grund);
            const QSignalBlocker b(m_tabelle);
            item->setText(QString::number(m.startnummer));
            return;
        }
        if (!ok || !setzeStartnummer(*m_k.v, *t, m.starterId, nr)) {
            m_hinweis->setText(ok && nr > 0 ? (m_k.v->startnummernModus == StartnummernModus::Einheitlich
                                                   ? tr("Startnummer %1 ist in der Veranstaltung schon vergeben.").arg(nr)
                                               : m_k.v->startnummernModus == StartnummernModus::JeTag
                                                   ? tr("Startnummer %1 ist an diesem Turniertag schon vergeben.").arg(nr)
                                                   : tr("Startnummer %1 ist schon vergeben.").arg(nr))
                                            : tr("Bitte eine positive ganze Zahl eingeben."));
            const QSignalBlocker b(m_tabelle);
            item->setText(QString::number(m.startnummer));
            return;
        }
        item->setBackground(QBrush());
        m_hinweis->setText(kernText(wdsfNummernHinweis(*m_k.v, *t)));
        break;
    }
    case 1:
        if (!s)
            return;
        if (s->art == StarterArt::Team)
            s->teamname = ss(item->text());
        else
            s->partner = [&] { Person p = personAus(item->text()); p.dtvId = s->partner.dtvId; p.wdsfId = s->partner.wdsfId; return p; }();
        break;
    case 2:
        if (!s)
            return;
        s->partnerin = [&] { Person p = personAus(item->text()); p.dtvId = s->partnerin.dtvId; p.wdsfId = s->partnerin.wdsfId; return p; }();
        break;
    case 3:
        if (!s)
            return;
        s->verein.name = ss(item->text());
        break;
    default: return;
    }
    geaendert();
}

// Partner eines kombinierten Turniers: Die Meldung stünde im führenden und damit nicht in dieser Liste, und am Arbeitsplatz
// geht nur das eigene Turnier an den Hauptrechner.
bool StartlisteSeite::meldenImFuehrenden()
{
    const Turnier *t = turnier();
    const Turnier *f = t ? fuehrendesTurnier(*m_k.v, *t) : nullptr;
    if (f)
        m_hinweis->setText(tr("Gemeinsam getanzt wird in „%1“, dort stehen auch die Meldungen zu diesem Turnier. Neue Paare bitte im Check-in "
                              "nachmelden oder unter „Starter“ dieses Turnier anhaken.")
                               .arg(anzeigeTitel(*f, static_cast<int>(f - m_k.v->turniere.data()))));
    return f;
}

int StartlisteSeite::meldeStarter(int starterId)
{
    Turnier *t = turnier();
    const Starter *starter = findeStarter(*m_k.v, starterId);
    if (!t || !starter)
        return -1;
    // Arbeitsplatz: eine einheitliche Nummer würde die zentrale Starterliste ändern.
    if (const QString grund = m_k.starterGesperrt ? m_k.starterGesperrt() : QString();
        !grund.isEmpty() && m_k.v->startnummernModus != StartnummernModus::JeTurnier && brauchtNeueNummer(*m_k.v, *t, starterId)
        && !meldungVon(*t, starterId)) {
        m_hinweis->setText(kernText(grund));
        return -1;
    }
    std::string grund;
    Meldung *m = meldungVon(*t, starterId);
    if (!m && meldenImFuehrenden())
        return -1;
    // Nach der Auslosung ist es eine Nachmeldung: so kennzeichnen wie „Paar nachmelden …“.
    if (!m)
        m = meldeVonHand(*m_k.v, *t, starterId, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), &grund);
    if (!m) {
        m_hinweis->setText(kernText(grund));
        return -1;
    }
    const int z = static_cast<int>(m - t->meldungen.data());
    zeige(m_turnier);
    geaendert();
    return z;
}

int StartlisteSeite::neuerStarter()
{
    if (const QString grund = m_k.starterGesperrt ? m_k.starterGesperrt() : QString(); !grund.isEmpty()) {
        m_hinweis->setText(kernText(grund)); // Arbeitsplatz: zentrale Starterliste gehört dem Hauptrechner
        return -1;
    }
    if (meldenImFuehrenden())
        return -1;
    if (const std::string grund = turnier() ? nachmeldungGesperrt(*m_k.v, *turnier(), 0) : std::string(); !grund.empty()) {
        m_hinweis->setText(kernText(grund));
        return -1;
    }
    Starter s;
    s.id = naechsteId(m_k.v->starter);
    if (const Turnier *t = turnier())
        s.art = starterartDesTurniers(*t, regelnDesTurniers(*m_k.v, *t));
    m_k.v->starter.push_back(s);
    const int z = meldeStarter(s.id);
    if (z >= 0) {
        m_tabelle->setCurrentCell(z, 1);
        m_tabelle->editItem(m_tabelle->item(z, 1));
    }
    return z;
}

int StartlisteSeite::legeTeststarterAn(int anzahl)
{
    if (!turnier() || !istTestveranstaltung(*m_k.v))
        return 0;
    if (const QString grund = m_k.starterGesperrt ? m_k.starterGesperrt() : QString(); !grund.isEmpty()) {
        m_hinweis->setText(kernText(grund)); // Arbeitsplatz: zentrale Starterliste gehört dem Hauptrechner
        return 0;
    }
    if (meldenImFuehrenden())
        return 0;
    const int neu = tz::legeTeststarterAn(*m_k.v, m_turnier, anzahl,
                                          starterartDesTurniers(*turnier(), regelnDesTurniers(*m_k.v, *turnier())));
    zeige(m_turnier);
    geaendert();
    return neu;
}

void StartlisteSeite::fuegeHinzu()
{
    Turnier *t = turnier();
    if (!t)
        return;
    if (meldenImFuehrenden())
        return;
    if (const std::string grund = nachmeldungGesperrt(*m_k.v, *t, 0); !grund.empty()) {
        m_hinweis->setText(kernText(grund));
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Starter hinzufügen"));
    dialog.resize(520, 480);
    auto *l = new QVBoxLayout(&dialog);
    l->addWidget(new QLabel(tr("Starter aus der zentralen Liste wählen (Mehrfachauswahl möglich):"), &dialog));
    auto *suche = new QLineEdit(&dialog);
    suche->setPlaceholderText(tr("Suchen nach Name, Verein oder Nummer"));
    suche->setClearButtonEnabled(true);
    l->addWidget(suche);
    auto *liste = new QListWidget(&dialog);
    liste->setSelectionMode(QAbstractItemView::ExtendedSelection);
    for (const Starter &s : m_k.v->starter) {
        if (meldungVon(*t, s.id))
            continue;
        QString text = paarName(s);
        if (!s.verein.name.empty())
            text += QStringLiteral(" – ") + qs(s.verein.name);
        if (s.globaleNummer > 0 && m_k.v->startnummernModus == StartnummernModus::Einheitlich)
            text = QStringLiteral("%1   %2").arg(s.globaleNummer).arg(text);
        auto *item = new QListWidgetItem(text, liste);
        item->setData(Qt::UserRole, s.id);
    }
    l->addWidget(liste, 1);
    connect(suche, &QLineEdit::textChanged, liste, [liste](const QString &text) {
        for (int i = 0; i < liste->count(); ++i)
            liste->item(i)->setHidden(!liste->item(i)->text().contains(text, Qt::CaseInsensitive));
    });
    auto *knoepfe = new QDialogButtonBox(&dialog);
    auto *hinzu = knoepfe->addButton(tr("Hinzufügen"), QDialogButtonBox::AcceptRole);
    auto *neu = knoepfe->addButton(tr("Neuen Starter anlegen"), QDialogButtonBox::ActionRole);
    const QString starterGrund = m_k.starterGesperrt ? m_k.starterGesperrt() : QString();
    neu->setEnabled(starterGrund.isEmpty()); // Arbeitsplatz: neue Starter nur am Hauptrechner
    neu->setToolTip(starterGrund);
    knoepfe->addButton(QDialogButtonBox::Cancel);
    hinzu->setEnabled(false);
    connect(liste, &QListWidget::itemSelectionChanged, hinzu,
            [liste, hinzu] { hinzu->setEnabled(!liste->selectedItems().isEmpty()); });
    connect(liste, &QListWidget::itemDoubleClicked, &dialog, &QDialog::accept);
    bool neuAnlegen = false;
    connect(neu, &QPushButton::clicked, &dialog, [&] {
        neuAnlegen = true;
        dialog.accept();
    });
    connect(knoepfe, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    l->addWidget(knoepfe);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (neuAnlegen) {
        neuerStarter();
        return;
    }
    std::vector<int> ids;
    for (QListWidgetItem *item : liste->selectedItems())
        ids.push_back(item->data(Qt::UserRole).toInt());
    for (int id : ids)
        meldeStarter(id);
    if (Turnier *neuGemeldet = turnier(); neuGemeldet && bieteWdsfNummernAn(this, m_k, *neuGemeldet, ids)) {
        zeige(m_turnier);
        geaendert();
    }
}

void StartlisteSeite::entferne()
{
    Turnier *t = turnier();
    const int z = m_tabelle->currentRow();
    if (!t || z < 0 || z >= static_cast<int>(t->meldungen.size()))
        return;
    const Meldung m = t->meldungen[static_cast<size_t>(z)];
    if (const std::string grund = teilnahmeGesperrt(*m_k.v, *t, m.starterId); !grund.empty()) {
        m_hinweis->setText(kernText(grund));
        return;
    }
    if (m.ausEsv) { // die ESV erwartet auch zu Abgemeldeten einen Eintrag
        m_hinweis->setText(tr("Nr. %1 kommt aus der Startliste der ESV. Bitte in der Spalte „Meldung“ abmelden.").arg(m.startnummer));
        return;
    }
    const bool inRunde = std::any_of(t->runden.begin(), t->runden.end(), [&](const Runde &r) {
        return std::find(r.startnummern.begin(), r.startnummern.end(), m.startnummer) != r.startnummern.end();
    });
    if (!Systemmeldung::bestaetige(this, tr("Aus dem Turnier nehmen"),
                              inRunde ? tr("Nr. %1 steht schon in einer Runde und wird dort gestrichen. "
                                           "Trotzdem aus dem Turnier nehmen? (Der Starter bleibt in der zentralen "
                                           "Liste.)")
                                                .arg(m.startnummer) + QStringLiteral("\n\n") + herausnehmenText(m_k)
                                      : tr("Nr. %1 aus diesem Turnier nehmen? Der Starter bleibt in der zentralen "
                                           "Liste.")
                                            .arg(m.startnummer),
                                  tr("Aus dem Turnier nehmen")))
        return;
    if (inRunde && !sichereVorHerausnehmen(this, m_k))
        return;
    t = turnier(); // nach der Sicherung neu holen
    if (!t || !meldungVon(*t, m.starterId))
        return;
    meldeAb(*m_k.v, *t, m.starterId);
    zeige(m_turnier);
    geaendert();
}

// ---------------------------------------------------------------------------
// Wertungseingabe
// ---------------------------------------------------------------------------

WertungsTabelle::WertungsTabelle(QWidget *eltern)
    : QTableWidget(eltern)
{
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setTabKeyNavigation(false);
    horizontalHeader()->setDefaultSectionSize(64);
    horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    verticalHeader()->setDefaultSectionSize(30);
    setFont(schrift(font(), Schriftstufe::Titel));
}

void WertungsTabelle::setzeWert(int zeile, int spalte, int platz)
{
    QTableWidgetItem *i = item(zeile, spalte);
    if (!i) {
        i = festesItem(QString(), Qt::AlignCenter);
        setItem(zeile, spalte, i);
    }
    i->setText(platz > 0 ? QString::number(platz) : QString());
}

void WertungsTabelle::weiter()
{
    const int z = currentRow(), s = currentColumn();
    if (z + 1 < rowCount())
        setCurrentCell(z + 1, s);
    else if (s + 1 < columnCount())
        setCurrentCell(0, s + 1);
    else
        emit ende();
}

void WertungsTabelle::keyPressEvent(QKeyEvent *e)
{
    const int n = rowCount();
    const int z = currentRow(), s = currentColumn();
    if (n == 0 || z < 0 || s < 0) {
        QTableWidget::keyPressEvent(e);
        return;
    }
    if (z != m_pufferZeile || s != m_pufferSpalte)
        m_puffer = 0;

    const QString text = e->text();
    const bool ziffer = text.size() == 1 && text.at(0).isDigit() && !(e->modifiers() & Qt::ControlModifier);
    if (m_nurLesen && (ziffer || e->key() == Qt::Key_Backspace || e->key() == Qt::Key_Delete)) {
        QApplication::beep();
        return;
    }
    if (ziffer) {
        const int ziffer = text.at(0).digitValue();
        int wert = m_puffer * 10 + ziffer;
        if (wert < 1 || wert > n) {
            if (ziffer < 1 || ziffer > n) {
                QApplication::beep();
                return;
            }
            wert = ziffer;
        }
        setzeWert(z, s, wert);
        emit wertGeaendert(z, s, wert);
        if (wert * 10 > n) { // keine zweite Ziffer möglich
            m_puffer = 0;
            weiter();
        } else {
            m_puffer = wert;
            m_pufferZeile = z;
            m_pufferSpalte = s;
        }
        return;
    }
    m_puffer = 0;
    switch (e->key()) {
    case Qt::Key_Backspace:
    case Qt::Key_Delete:
        setzeWert(z, s, 0);
        emit wertGeaendert(z, s, 0);
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        weiter();
        return;
    default:
        QTableWidget::keyPressEvent(e);
    }
}

// ---------------------------------------------------------------------------
// Ergebnistabelle
// ---------------------------------------------------------------------------

namespace {

// Wortlaut wie im Ergebnis der Webseiten (html/htmlexport.cpp): Verletzung neutral als Aufgabe.
QString ausfallvermerk(const Rundenausfall &a, const std::vector<std::string> &taenze)
{
    QString s;
    switch (a.art) {
    case Ausfallart::NichtAngetreten: s = ErgebnisTabelle::tr("nicht angetreten"); break;
    case Ausfallart::Aufgabe:
    case Ausfallart::Verletzung: s = ErgebnisTabelle::tr("Aufgabe"); break;
    case Ausfallart::Disqualifikation: return ErgebnisTabelle::tr("disqualifiziert");
    }
    if (a.abTanz > 0 && a.abTanz < static_cast<int>(taenze.size()))
        s = ErgebnisTabelle::tr("%1 ab %2").arg(s, anzeigeTanz(taenze[static_cast<size_t>(a.abTanz)]));
    return s;
}

} // namespace

ErgebnisTabelle::ErgebnisTabelle(QWidget *eltern)
    : QTableWidget(eltern)
{
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionMode(QAbstractItemView::NoSelection);
    setFocusPolicy(Qt::NoFocus);
    verticalHeader()->hide();
    setAlternatingRowColors(true);
}

namespace {
// Ergebnis ohne Tanzplätze: Klassen einer Sichtung oder die Plätze eines Partnerturniers.
struct Kurzzeile {
    QString vorn;
    int startnummer = 0;
    int geschlagen = -2; // -2: Spalte entfällt
};
void zeigeKurz(QTableWidget *tab, const Veranstaltung &v, const Turnier &getanzt, const QString &spalte, const std::vector<Kurzzeile> &zeilen)
{
    QStringList kopf{spalte, ErgebnisTabelle::tr("Nr."), starterText(v, getanzt, ErgebnisTabelle::tr("Paar"))};
    if (!zeilen.empty() && zeilen.front().geschlagen > -2)
        kopf << ErgebnisTabelle::tr("Geschlagen");
    for (int i = 0; i < tab->columnCount(); ++i)
        tab->setColumnHidden(i, false); // vom vorigen Turnier
    tab->setColumnCount(static_cast<int>(kopf.size()));
    for (int i = 0; i < static_cast<int>(kopf.size()); ++i)
        tab->setColumnHidden(i, false);
    tab->setHorizontalHeaderLabels(kopf);
    tab->setRowCount(static_cast<int>(zeilen.size()));
    for (int i = 0; i < static_cast<int>(zeilen.size()); ++i) {
        const Kurzzeile &z = zeilen[static_cast<std::size_t>(i)];
        const Starter *s = starterMitNummer(v, getanzt, z.startnummer);
        auto *vorn = festesItem(z.vorn, Qt::AlignCenter);
        QFont fett = vorn->font();
        fett.setBold(true);
        vorn->setFont(fett);
        tab->setItem(i, 0, vorn);
        tab->setItem(i, 1, festesItem(QString::number(z.startnummer), Qt::AlignCenter));
        tab->setItem(i, 2, festesItem(s ? paarName(*s) : ErgebnisTabelle::tr("(nicht in der Startliste)")));
        if (kopf.size() > 3)
            tab->setItem(i, 3, festesItem(z.geschlagen < 0 ? ErgebnisTabelle::tr("–") : QString::number(z.geschlagen), Qt::AlignCenter));
    }
    tab->resizeColumnsToContents();
    tab->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
}
} // namespace

bool ErgebnisTabelle::zeige(const Veranstaltung &v, const Turnier &t, QString *grund, const Runde *nur)
{
    clear();
    setRowCount(0);
    setColumnCount(0);
    m_mitStichrunde = false;
    auto nicht = [grund](const QString &text) {
        if (grund)
            *grund = text;
        return false;
    };
    if (const Turnier *f = nur ? nullptr : fuehrendesTurnier(v, t)) { // Partner: getanzt wird im führenden, hier die eigenen Plätze (F I 7.1.10)
        if (!endrundeAuswertbar(*f))
            return nicht(tr("Gemeinsam getanzt mit „%1“. Das Ergebnis folgt, sobald dort die Endrunde ausgewertet ist.")
                             .arg(anzeigeBezeichnung(QString::fromStdString(turnierTitel(*f)))));
        std::vector<Kurzzeile> zeilen;
        for (const Ergebniszeile &z : endstandDesTurniers(v, t).ergebnis.zeilen)
            zeilen.push_back({QString::fromStdString(platzMitStatus(z)).remove(u'.'), z.startnummer, std::max(-1, z.geschlagen)});
        zeigeKurz(this, v, *f, tr("Platz"), zeilen);
        return true;
    }
    const Runde *r = nur ? nur : endrunde(t);
    if (!r)
        return nicht(tr("Noch keine Endrunde angelegt."));
    const auto &taenze = effektiveTaenze(t, *r);
    if (r->startnummern.empty() || taenze.empty() || effektiveWertungsrichter(t, *r).empty())
        return nicht(starterText(v, t, tr("Endrunde ohne Paare, Tänze oder Wertungsrichter.")));
    const Endrundenauswertung a = werteEndrundeImTurnier(t, *r);
    if (!a.auswertbar)
        return nicht(a.vollstaendig ? tr("Ergebnis folgt, sobald alle Wertungen gültig sind "
                                         "(%1 offene Hinweise).")
                                          .arg(a.fehler.size())
                                    : tr("Ergebnis folgt, sobald alle Wertungen vollständig sind."));
    if (!nur && istSichtung(t)) { // TAF F.2.8.10: Klassen statt Plätzen und Punkten
        const std::map<int, std::string> klassen = sichtungsklassen(t);
        std::vector<Kurzzeile> zeilen;
        for (const Ergebniszeile &z : nachKlassen(t, gesamtergebnisImTurnier(t, regelnDesTurniers(v, t))).zeilen)
            zeilen.push_back({klassen.count(z.startnummer) ? anzeigeBezeichnung(QString::fromStdString(klassen.at(z.startnummer))) : tr("–"), z.startnummer});
        zeigeKurz(this, v, t, tr("Klasse"), zeilen);
        return true;
    }
    const int nt = static_cast<int>(taenze.size());
    QStringList kopf{tr("Platz"), tr("Nr."), starterText(v, t, tr("Paar"))};
    for (const auto &tanz : taenze)
        kopf << tanzKuerzel(tanz);
    const bool punkte = istAjsPunkterunde(*r); // Punkte statt Tanzplätzen, keine Skating-Regel
    kopf << (punkte ? tr("Punkte") : tr("Summe")) << tr("Regel") << tr("Geschlagen");
    for (int i = 0; i < columnCount(); ++i)
        setColumnHidden(i, false); // vom vorigen Turnier
    setColumnCount(static_cast<int>(kopf.size()));
    setHorizontalHeaderLabels(kopf);
    horizontalHeaderItem(0)->setToolTip(tr("Platz im Endergebnis; D = disqualifiziert"));
    // Starterbezeichnung (Schritt 8): „des Paares“/„Paarname“ abweichend neutral.
    const bool abweichend = starterAbweichend(v, t);
    horizontalHeaderItem(1)->setToolTip(abweichend ? tr("Startnummer") : tr("Startnummer des Paares"));
    horizontalHeaderItem(2)->setToolTip(abweichend ? tr("Name und Verein") : tr("Paarname und Verein"));
    for (int i = 0; i < nt; ++i)
        horizontalHeaderItem(3 + i)->setToolTip(anzeigeTanz(taenze[static_cast<size_t>(i)]));
    horizontalHeaderItem(3 + nt)->setToolTip(punkte ? tr("Summe der Punkte über alle Tänze; höher ist besser")
                                                    : tr("Summe der Platzierungen über alle Tänze; niedriger ist besser"));
    setColumnHidden(4 + nt, punkte);
    horizontalHeaderItem(4 + nt)->setToolTip(tr("Angewandte Skating-Regel: 9 = Summe der Tanzplätze, 10/11 = Gleichstand aufgelöst, SR = durch Stichrunde entschieden"));
    // Der Satz beginnt mit der Abkürzung der gedruckten Spalte („Geschl. = …“).
    horizontalHeaderItem(5 + nt)->setToolTip(kernText(geschlagenHinweis(regelnDesTurniers(v, t))).section(QStringLiteral(" = "), 1));
    haengeAn(v, t, *r, a);
    for (const Runde &x : t.runden)
        if (!nur && &x != r && istPlatzierungsrunde(x) && effektiveTaenze(t, x).size() == taenze.size())
            if (const Endrundenauswertung ax = werteEndrundeImTurnier(t, x); ax.auswertbar)
                haengeAn(v, t, x, ax);
    resizeColumnsToContents();
    horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    return true;
}

// Die übrigen Spalten erklärt der Spaltenkopf (Tooltip).
QString ErgebnisTabelle::legende() const
{
    return m_mitStichrunde ? tr("<b>SR</b> = durch Stichrunde entschieden") : QString();
}

void ErgebnisTabelle::haengeAn(const Veranstaltung &v, const Turnier &t, const Runde &runde, const Endrundenauswertung &a)
{
    const Runde *r = &runde;
    const Endergebnis &e = a.ergebnis;
    const int nt = static_cast<int>(e.tanzplaetze.size());
    const int davor = plaetzeVorDerEndrunde(t, runde);
    const int ab = rowCount();
    const bool punkte = istAjsPunkterunde(runde);
    const AjsAuswertung absolut = punkte ? werteAjsRunde(t, runde) : AjsAuswertung(); // Paare wie die Startnummern
    // C 16.2.2 / C 19.1 aus dem Gesamtergebnis (ein Auswertungsweg).
    std::map<int, const Ergebniszeile *> gesamt;
    const Gesamtergebnis g = gesamtergebnisImTurnier(t, regelnDesTurniers(v, t));
    const std::map<int, Platzbereich> imGesamt = plaetzeImGesamt(g, static_cast<int>(r - t.runden.data()));
    for (const Ergebniszeile &x : g.zeilen)
        gesamt[x.startnummer] = &x;

    // Disqualifizierte hinter den platzierten Paaren (C 19.1), Plätze unverändert.
    std::vector<int> folge;
    for (std::size_t i : endrundenAnzeigefolge(t, *r, e.plaetze))
        folge.push_back(static_cast<int>(i));
    const int n = static_cast<int>(folge.size()); // ohne Paare, die nie auf der Fläche standen
    // Stichrunde um Platz 1 (kern/stichrunde.h): wo sie entschieden hat, gilt der Platz des
    // Gesamtergebnisses, wie in der gedruckten Ergebnisliste (druck/listen.cpp). Die
    // betroffenen Zeilen stehen danach geordnet, alle übrigen bleiben unverändert.
    std::map<int, Platzbereich> durchStichrunde;
    for (const Ergebniszeile &x : g.zeilen)
        if (x.nachStichrunde && x.status == Ergebnisstatus::Platziert && !x.platz.ohnePlatz())
            durchStichrunde[x.startnummer] = x.platz;
    if (!durchStichrunde.empty()) {
        std::vector<std::size_t> stellen;
        std::vector<int> block;
        for (std::size_t k = 0; k < folge.size(); ++k)
            if (durchStichrunde.count(r->startnummern[static_cast<size_t>(folge[k])])) {
                stellen.push_back(k);
                block.push_back(folge[k]);
            }
        std::stable_sort(block.begin(), block.end(), [&](int x, int y) {
            return durchStichrunde.at(r->startnummern[static_cast<size_t>(x)]).von
                   < durchStichrunde.at(r->startnummern[static_cast<size_t>(y)]).von;
        });
        for (std::size_t k = 0; k < stellen.size(); ++k)
            folge[stellen[k]] = block[k];
    }

    setRowCount(ab + n);
    const Qt::Alignment mitte = Qt::AlignCenter;
    for (int k = 0; k < n; ++k) {
        const int z = ab + k;
        const size_t i = static_cast<size_t>(folge[static_cast<size_t>(k)]);
        const Endplatz &p = e.plaetze[i];
        const int gleich = static_cast<int>(std::count_if(e.plaetze.begin(), e.plaetze.end(),
                                                          [&](const Endplatz &o) { return o.platz == p.platz; }));
        const int nr = r->startnummern[i];
        const Starter *s = starterMitNummer(v, t, nr);
        const auto gz = gesamt.find(r->startnummern[i]);
        const bool dq = gz != gesamt.end() && gz->second->status == Ergebnisstatus::Disqualifiziert;
        const auto sr = durchStichrunde.find(nr);
        const bool stichrunde = !dq && sr != durchStichrunde.end();
        const bool entschieden = stichrunde && sr->second.von == sr->second.bis;
        // Platz des Gesamtergebnisses: nach Stichrunde und Disqualifikation (WDSF: aufgerückt) wie im Ausdruck.
        const auto im = imGesamt.find(nr);
        QString platzfeld = im == imGesamt.end() ? platzText(p.platz + davor, gleich)
                                                 : platzText((im->second.von + im->second.bis) / 2.0, im->second.bis - im->second.von + 1);
        if (dq)
            platzfeld = im == imGesamt.end() ? tr("D") : platzfeld + QLatin1Char(' ') + tr("D");
        auto *platz = festesItem(platzfeld, mitte);
        QFont fett = platz->font();
        fett.setBold(true);
        platz->setFont(fett);
        setItem(z, 0, platz);
        setItem(z, 1, festesItem(QString::number(nr), mitte));
        auto *paar = festesItem(s ? paarName(*s) : tr("(nicht in der Startliste)"));
        if (const auto a = std::find_if(r->ausfaelle.begin(), r->ausfaelle.end(), [nr](const Rundenausfall &x) { return x.startnummer == nr; });
            a != r->ausfaelle.end()) {
            const QString vermerk = ausfallvermerk(*a, effektiveTaenze(t, *r));
            paar->setText(QStringLiteral("%1 (%2)").arg(paar->text(), vermerk));
            paar->setToolTip(vermerk + QLatin1Char('\n')
                             + (a->begruendung.empty() ? tr("Kein Grund eingetragen.") : tr("Grund: %1").arg(qs(a->begruendung))));
        }
        setItem(z, 2, paar);
        for (int d = 0; d < nt; ++d)
            setItem(z, 3 + d, festesItem(punkte ? anzeigeZahl(ajsPunkteText(absolut.paare[i].taenze[static_cast<size_t>(d)].summe))
                                                : zahlText(e.tanzplaetze[static_cast<size_t>(d)][i]), mitte));
        setItem(z, 3 + nt, festesItem(punkte ? anzeigeZahl(ajsPunkteText(absolut.paare[i].gesamt)) : zahlText(p.summe), mitte));
        QString regel = punkte ? QString() : QString::number(p.regel);
        m_mitStichrunde |= entschieden;
        if (entschieden)
            regel = tr("SR");
        else if (p.geteilt && (im == imGesamt.end() || im->second.geteilt()))
            regel += tr(" · geteilt");
        auto *ri = festesItem(regel, mitte);
        if (entschieden)
            ri->setToolTip(tr("Gleichstand auch nach Regel 11, entschieden durch die Stichrunde um Platz 1"));
        else if (p.regel > 9)
            ri->setToolTip(tr("Gleichstand in der Summe, entschieden nach Regel %1").arg(p.regel));
        setItem(z, 4 + nt, ri);
        const int geschlagen = gz == gesamt.end() ? -1 : gz->second->geschlagen;
        setItem(z, 5 + nt, festesItem(geschlagen < 0 ? tr("–") : QString::number(geschlagen), mitte));
    }
}

// ---------------------------------------------------------------------------
// Endrunde
// ---------------------------------------------------------------------------

EndrundeSeite::EndrundeSeite(Kontext &k, QWidget *eltern)
    : Seite(k, eltern)
{
    auto *layout = new QVBoxLayout(this);
    m_kopf = ueberschrift(QString());
    layout->addWidget(m_kopf);

    auto *zeile = new QHBoxLayout;
    m_hinweis = new QLabel(this);
    m_hinweis->setWordWrap(true);
    zeile->addWidget(m_hinweis, 1);
    m_korrigieren = knopf(tr("Korrigieren …"), this);
    m_korrigieren->setObjectName(QStringLiteral("endrundeKorrigieren"));
    m_korrigieren->setAutoDefault(false);
    m_korrigieren->setToolTip(tr("Die Runde ist beendet: Plätze lassen sich erst nach dieser Freigabe ändern."));
    m_korrigieren->hide();
    zeile->addWidget(m_korrigieren);
    m_frage = [this](const QString &titel, const QString &text) {
        return Systemmeldung::bestaetige(this, titel, text, titel, QMessageBox::Warning);
    };
    connect(m_korrigieren, &QPushButton::clicked, this, [this] {
        Turnier *t = turnier();
        const Runde *r = t ? platzrunde(*t) : nullptr;
        if (!r || abgeschlossen())
            return;
        const std::pair<int, int> ziel{t->id, static_cast<int>(r - t->runden.data())};
        if (!(m_frage && m_frage(tr("Runde korrigieren"), tr("Diese Runde ist beendet. Jede Änderung wird als Korrektur im Turnierbericht vermerkt.\n\n"
                                                           "Zum Ändern freigeben?"))))
            return;
        m_entsperrt = ziel;
        zeige(m_turnier);
        if (auto *tab = qobject_cast<WertungsTabelle *>(m_taenzeTabs->currentWidget()))
            tab->setFocus(); // der Knopf verschwindet, sonst läge der Fokus auf „Neu … anlegen“
    });
    m_anlegen = knopf(QString(), this);
    zeile->addWidget(m_anlegen);
    layout->addLayout(zeile);
    connect(m_anlegen, &QPushButton::clicked, this, &EndrundeSeite::legeAn);

    m_inhalt = new QStackedWidget(this);
    m_leer = new QLabel(this);
    m_leer->setAlignment(Qt::AlignCenter);
    m_leer->setWordWrap(true);
    m_inhalt->addWidget(m_leer);

    auto *split = m_split = new QSplitter(Qt::Vertical, this);
    auto *oben = new QWidget(split);
    auto *obenLayout = new QHBoxLayout(oben);
    obenLayout->setContentsMargins(0, 0, 0, 0);
    m_taenzeTabs = new QTabWidget(oben);
    m_taenzeTabs->setDocumentMode(true);
    obenLayout->addWidget(m_taenzeTabs, 3);
    auto *pruefung = new QVBoxLayout;
    pruefung->addWidget(new QLabel(tr("<b>Prüfung</b>"), oben));
    m_meldungen = new QListWidget(oben);
    m_meldungen->setFocusPolicy(Qt::NoFocus);
    pruefung->addWidget(m_meldungen, 1);
    auto *bedienung = new QLabel(tr("Ziffer = Platz, springt zum nächsten Paar. "
                                    "Entf löscht, Eingabetaste springt weiter."),
                                 oben);
    m_bedienung = bedienung;
    bedienung->setObjectName(QStringLiteral("hinweis"));
    bedienung->setWordWrap(true);
    pruefung->addWidget(bedienung);
    obenLayout->addLayout(pruefung, 2);

    auto *unten = new QWidget(split);
    auto *untenLayout = new QVBoxLayout(unten);
    untenLayout->setContentsMargins(0, abstand::kKlein, 0, 0);
    m_ergebnisStatus = new QLabel(unten);
    m_ergebnisStatus->setObjectName(QStringLiteral("ablaufstatus"));
    m_ergebnisStatus->setWordWrap(true);
    untenLayout->addWidget(m_ergebnisStatus);
    auto *legende = new QLabel(unten);
    m_legende = legende;
    legende->setObjectName(QStringLiteral("hinweis"));
    legende->setWordWrap(true);
    untenLayout->addWidget(legende);
    m_ergebnis = new ErgebnisTabelle(unten);
    untenLayout->addWidget(m_ergebnis, 1);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);
    m_inhalt->addWidget(split);
    layout->addWidget(m_inhalt, 1);
}

Runde *EndrundeSeite::platzrunde(Turnier &t) const
{
    if (m_runde >= 0 && m_runde < static_cast<int>(t.runden.size())
        && istPlatzierungsrunde(t.runden[static_cast<std::size_t>(m_runde)]))
        return &t.runden[static_cast<std::size_t>(m_runde)];
    return endrunde(t);
}

bool EndrundeSeite::beendetGesperrt() const
{
    Turnier *t = turnier();
    const Runde *r = t ? platzrunde(*t) : nullptr;
    return r && !r->beendet.empty() && m_entsperrt != std::pair<int, int>{t->id, static_cast<int>(r - t->runden.data())};
}

void EndrundeSeite::setzeEingebettet()
{
    m_kopf->hide();
    layout()->setContentsMargins(0, abstand::kKlein, 0, 0);
}

WertungsTabelle *EndrundeSeite::tabelle(int tanz) const
{
    return qobject_cast<WertungsTabelle *>(m_taenzeTabs->widget(tanz));
}

void EndrundeSeite::zeige(int index)
{
    m_turnier = index;
    Turnier *t = turnier();
    if (!t)
        return;
    m_kopf->setText(tr("Endrunde – %1").arg(anzeigeTitel(*t, m_turnier)));
    // Starterbezeichnung (Schritt 8): aus der tr()-Quelle neu setzen; „zum
    // nächsten Paar“ abweichend neutral, Einzel unverändert.
    m_bedienung->setText(starterAbweichend(*m_k.v, *t) ? tr("Ziffer = Platz, springt zur nächsten Startnummer. "
                                                            "Entf löscht, Eingabetaste springt weiter.")
                                                       : tr("Ziffer = Platz, springt zum nächsten Paar. "
                                                            "Entf löscht, Eingabetaste springt weiter."));
    const int teilnehmer = static_cast<int>(
        std::count_if(t->meldungen.begin(), t->meldungen.end(), [](const Meldung &m) { return startet(m); }));

    QStringList hinweis;
    Runde *r = platzrunde(*t);
    if (!r || m_entsperrt != std::pair<int, int>{t->id, static_cast<int>(r - t->runden.data())})
        m_entsperrt = {-1, -1}; // nach einem Wechsel gilt die Sperre wieder
    const bool gesperrt = beendetGesperrt() && !abgeschlossen(false);
    m_korrigieren->setVisible(gesperrt);
    if (gesperrt)
        m_bedienung->setText(tr("Die Runde ist beendet. Ändern erst über „Korrigieren …“."));
    const auto &wrIds = r ? effektiveWertungsrichter(*t, *r) : t->wertungsrichterIds;
    const auto &taenze = r ? effektiveTaenze(*t, *r) : t->taenze;
    if (r)
        hinweis << starterText(*m_k.v, *t, tr("%1 Paare · %2 Wertungsrichter · %3 Tänze"))
                       .arg(r->startnummern.size())
                       .arg(wrIds.size())
                       .arg(taenze.size());
    if (wrIds.empty())
        hinweis << tr("Keine Wertungsrichter zugeteilt (Seite Turnier, Reiter Wertungsrichter).");
    if (taenze.empty())
        hinweis << tr("Keine Tänze gewählt (Seite Turnier).");
    m_hinweis->setText(hinweis.join(QStringLiteral(" — ")));
    // Eigener Ablauf (Großes und Kleines Finale): Welche Runde folgt, bestimmt die
    // Auswertung davor; angelegt wird von dort oder im geführten Ablauf.
    m_anlegen->setVisible(!hatEigenenRundenplan(*t, regelnDesTurniers(*m_k.v, *t)));

    const int kreuzrunde = letzteKreuzrunde(*t);
    if (kreuzrunde >= 0) {
        const QString quelle = anzeigeRunde(*m_k.v, *t, kreuzrunde);
        const int paare = static_cast<int>(qualifizierte(*t, kreuzrunde, regelnDesTurniers(*m_k.v, *t)).size());
        m_anlegen->setText(r ? tr("Neu aus %1 anlegen …").arg(quelle)
                             : starterText(*m_k.v, *t, tr("Endrunde aus %1 anlegen (%2 Paare)")).arg(quelle).arg(paare));
    } else {
        m_anlegen->setText(r ? tr("Neu aus Startliste anlegen …")
                             : starterText(*m_k.v, *t, tr("Endrunde aus Startliste anlegen (%1 Paare)")).arg(teilnehmer));
    }
    if (!r) {
        m_leer->setText(starterText(*m_k.v, *t,
                                    kreuzrunde >= 0
                                        ? tr("Für dieses Turnier gibt es noch keine Endrunde.\n\n"
                                             "Sie wird aus den Paaren angelegt, die nach der letzten Kreuzrunde "
                                             "weiterkommen.")
                                        : tr("Für dieses Turnier gibt es noch keine Endrunde.\n\n"
                                             "Sie wird aus allen gemeldeten und anwesenden Paaren der Startliste "
                                             "angelegt.")));
        m_inhalt->setCurrentIndex(0);
        return;
    }
    normalisiere(*t);
    baueTabellen();
    m_inhalt->setCurrentIndex(1);
    // Eingabe nur so hoch wie nötig, der Rest gehört dem Ergebnis.
    const int oben = 90 + 32 * static_cast<int>(r->startnummern.size());
    m_split->setSizes({oben, std::max(200, m_split->height() - oben)});
    aktualisiereAuswertung();
}

void EndrundeSeite::baueTabellen()
{
    Turnier *t = turnier();
    Runde *r = t ? platzrunde(*t) : nullptr;
    if (!r)
        return;
    const int vorher = m_taenzeTabs->currentIndex();
    while (m_taenzeTabs->count() > 0) {
        QWidget *w = m_taenzeTabs->widget(0);
        m_taenzeTabs->removeTab(0);
        delete w;
    }
    const int n = static_cast<int>(r->startnummern.size());
    const auto richter = richterDerRunde(*m_k.v, *t, *r);
    const auto &taenze = effektiveTaenze(*t, *r);
    const int nw = static_cast<int>(richter.size());
    QStringList zeilen, spalten;
    for (int nr : r->startnummern) {
        const Starter *s = starterMitNummer(*m_k.v, *t, nr);
        zeilen << QStringLiteral("%1   %2").arg(nr).arg(s ? paarName(*s) : QStringLiteral("?"));
    }
    for (int w = 0; w < nw; ++w)
        spalten << kennungText(richter, w);

    for (int d = 0; d < static_cast<int>(taenze.size()); ++d) {
        auto *tab = new WertungsTabelle;
        tab->setzeNurLesen(abgeschlossen(false) || beendetGesperrt());
        tab->setRowCount(n);
        tab->setColumnCount(nw);
        tab->setVerticalHeaderLabels(zeilen);
        tab->setHorizontalHeaderLabels(spalten);
        for (int w = 0; w < nw; ++w)
            tab->horizontalHeaderItem(w)->setToolTip(richterName(richter, w));
        for (int s = 0; s < n; ++s)
            for (int w = 0; w < nw; ++w)
                tab->setzeWert(s, w, r->wertungen[static_cast<size_t>(d)][static_cast<size_t>(s)][static_cast<size_t>(w)]);
        connect(tab, &WertungsTabelle::wertGeaendert, this,
                [this, d](int s, int w, int p) { wertGeaendert(d, s, w, p); });
        connect(tab, &WertungsTabelle::ende, this, [this, d] {
            if (d + 1 < m_taenzeTabs->count()) {
                m_taenzeTabs->setCurrentIndex(d + 1);
                WertungsTabelle *naechste = tabelle(d + 1);
                naechste->setCurrentCell(0, 0);
                naechste->setFocus();
            }
        });
        m_taenzeTabs->addTab(tab, anzeigeTanz(taenze[static_cast<size_t>(d)]));
        tab->setCurrentCell(0, 0);
        markiere(d);
    }
    if (vorher >= 0 && vorher < m_taenzeTabs->count())
        m_taenzeTabs->setCurrentIndex(vorher);
}

void EndrundeSeite::markiere(int tanz)
{
    Turnier *t = turnier();
    Runde *r = t ? platzrunde(*t) : nullptr;
    WertungsTabelle *tab = tabelle(tanz);
    if (!r || !tab)
        return;
    const auto &w = r->wertungen[static_cast<size_t>(tanz)];
    const int n = static_cast<int>(w.size());
    const auto richter = richterDerRunde(*m_k.v, *t, *r);
    bool tanzFertig = true;
    for (int sp = 0; sp < tab->columnCount(); ++sp) {
        std::vector<int> anzahl(static_cast<size_t>(n) + 1, 0);
        for (int z = 0; z < n; ++z) {
            const int p = w[static_cast<size_t>(z)][static_cast<size_t>(sp)];
            if (p >= 1 && p <= n)
                ++anzahl[static_cast<size_t>(p)];
        }
        QStringList fehlt, doppelt;
        for (int p = 1; p <= n; ++p) {
            if (anzahl[static_cast<size_t>(p)] == 0)
                fehlt << QString::number(p);
            else if (anzahl[static_cast<size_t>(p)] > 1)
                doppelt << QString::number(p);
        }
        for (int z = 0; z < n; ++z) {
            const int p = w[static_cast<size_t>(z)][static_cast<size_t>(sp)];
            QTableWidgetItem *i = tab->item(z, sp);
            if (i)
                i->setBackground(p >= 1 && p <= n && anzahl[static_cast<size_t>(p)] > 1 ? QBrush(fehlerFarbe())
                                                                                         : QBrush());
        }
        QTableWidgetItem *kopf = tab->horizontalHeaderItem(sp);
        const QString kennung = kennungText(richter, sp);
        const bool fertig = fehlt.isEmpty() && doppelt.isEmpty();
        tanzFertig = tanzFertig && fertig;
        if (kopf) {
            kopf->setText(fertig ? kennung + QStringLiteral(" ✓") : kennung);
            QStringList tip{richterName(richter, sp)};
            if (!fehlt.isEmpty())
                tip << tr("fehlt: %1").arg(fehlt.join(QStringLiteral(", ")));
            if (!doppelt.isEmpty())
                tip << tr("doppelt: %1").arg(doppelt.join(QStringLiteral(", ")));
            kopf->setToolTip(tip.join(QLatin1Char('\n')));
        }
    }
    m_taenzeTabs->setTabText(tanz, anzeigeTanz(effektiveTaenze(*t, *r)[static_cast<size_t>(tanz)])
                                       + (tanzFertig ? QStringLiteral(" ✓") : QString()));
}

void EndrundeSeite::wertGeaendert(int tanz, int starter, int wr, int platz)
{
    Turnier *t = turnier();
    Runde *r = t ? platzrunde(*t) : nullptr;
    if (!r || abgeschlossen(false) || beendetGesperrt())
        return;
    int &feld = r->wertungen[static_cast<size_t>(tanz)][static_cast<size_t>(starter)][static_cast<size_t>(wr)];
    if (!chairFreigabe(this, *m_k.v, *t, *r, effektiveWertungsrichter(*t, *r)[static_cast<size_t>(wr)])) {
        if (WertungsTabelle *tab = tabelle(tanz))
            tab->setzeWert(starter, wr, feld);
        return;
    }
    unterlagenVeraltet(*t);
    vermerkeKorrektur(*t, static_cast<int>(r - t->runden.data()), QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(),
                      wertungsfeld(*m_k.v, *t, *r, wr, tanz, starter), platzwertText(feld), platzwertText(platz));
    feld = platz;
    markiere(tanz);
    aktualisiereAuswertung();
    m_k.geaendert();
}

void EndrundeSeite::aktualisiereAuswertung()
{
    Turnier *t = turnier();
    Runde *r = t ? platzrunde(*t) : nullptr;
    if (!r)
        return;
    m_meldungen->clear();
    const Endrundenauswertung a = werteEndrundeImTurnier(*t, *r);
    std::vector<std::string> hinweise = a.fehler;
    hinweise.insert(hinweise.end(), a.hinweise.begin(), a.hinweise.end());
    if (!a.vollstaendig)
        hinweise.insert(hinweise.begin(), tr("Noch nicht alle Plätze eingegeben.").toStdString());
    if (hinweise.empty()) {
        auto *ok = new QListWidgetItem(tr("Alle Wertungen vollständig und gültig."), m_meldungen);
        ok->setForeground(farbe(Farbrolle::Erfolg));
    }
    for (const auto &h : hinweise)
        new QListWidgetItem(regelText(*m_k.v, *t, kernText(h)), m_meldungen);
    QString grund;
    const bool ok = m_ergebnis->zeige(*m_k.v, *t, &grund, r);
    m_legende->setText(m_ergebnis->legende());
    m_legende->setVisible(!m_legende->text().isEmpty());
    m_ergebnisStatus->setText(ok ? tr("<b>Ergebnis</b> – wird bei jeder Eingabe neu berechnet") : regelText(*m_k.v, *t, kernText(grund)));
}

void EndrundeSeite::leereTanz(int tanz)
{
    Turnier *t = turnier();
    Runde *r = t ? platzrunde(*t) : nullptr;
    if (!r || tanz < 0 || tanz >= static_cast<int>(r->wertungen.size()))
        return;
    if (abgeschlossen() || beendetGesperrt())
        return;
    for (int id : effektiveWertungsrichter(*t, *r))
        if (!chairFreigabe(this, *m_k.v, *t, *r, id))
            return;
    unterlagenVeraltet(*t);
    if (!r->beendet.empty())
        vermerke(*t, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), "Korrektur",
                 satz("%1: Wertungen im Tanz %2 geleert.", rundenName(*t, static_cast<int>(r - t->runden.data())),
                      effektiveTaenze(*t, *r)[static_cast<size_t>(tanz)]));
    for (auto &zeile : r->wertungen[static_cast<size_t>(tanz)])
        std::fill(zeile.begin(), zeile.end(), 0);
    WertungsTabelle *tab = tabelle(tanz);
    for (int z = 0; tab && z < tab->rowCount(); ++z)
        for (int s = 0; s < tab->columnCount(); ++s)
            tab->setzeWert(z, s, 0);
    markiere(tanz);
    aktualisiereAuswertung();
    m_k.geaendert();
}

void EndrundeSeite::legeAn()
{
    Turnier *t = turnier();
    if (!t)
        return;
    if (abgeschlossen())
        return;
    // Ablauf nicht startbar/ausführbar (Regel-Engine Schritt 5): keine Endrunde.
    if (const std::string sperre = ablaufsperre(*t, regelnDesTurniers(*m_k.v, *t)); !sperre.empty()) {
        Systemmeldung::information(this, tr("Endrunde anlegen"), kernText(sperre));
        return;
    }
    // Gibt es eine Vor-/Zwischenrunde, kommen die Paare aus deren Auswertung.
    std::vector<int> nummern;
    const int kreuzrunde = letzteKreuzrunde(*t);
    if (kreuzrunde >= 0) {
        // Sternchenpaare steigen nur in Zwischenrunden ein (F I 4.2.4.1).
        if (const auto offen = offeneSternchenpaare(*t, regelnDesTurniers(*m_k.v, *t), kreuzrunde); !offen.empty()) {
            QStringList nr;
            for (int n : offen)
                nr << QString::number(n);
            Systemmeldung::information(this, tr("Endrunde anlegen"),
                                     tr("Es stehen noch Sternchenpaare aus (%1); sie sind für eine Zwischenrunde "
                                        "gesetzt. Bitte auf der Kreuzrunde „Nächste Runde anlegen“ verwenden.")
                                         .arg(nr.join(QStringLiteral(", "))));
            return;
        }
        nummern = qualifizierte(*t, kreuzrunde, regelnDesTurniers(*m_k.v, *t));
    } else {
        if (t->runden.empty()) {
            QString grund;
            if (!beginneMitErsterRunde(m_k, m_turnier, m_frage, &grund, this) && !grund.isEmpty())
                Systemmeldung::information(this, tr("Endrunde anlegen"), grund);
            zeige(m_turnier);
            return;
        }
        for (const Meldung &m : t->meldungen)
            if (startet(m))
                nummern.push_back(m.startnummer);
        std::sort(nummern.begin(), nummern.end());
    }
    if (static_cast<int>(nummern.size()) < mindestpaareAmTurniertag(*t, regelnDesTurniers(*m_k.v, *t))) {
        Systemmeldung::information(this, tr("Endrunde anlegen"),
                                 kreuzrunde >= 0
                                     ? tr("Die Auswertung der letzten Kreuzrunde ergibt keine Endrunde. "
                                          "Bitte die Kreuze vervollständigen oder auf der Kreuzrunde "
                                          "„Nächste Runde anlegen“ verwenden.")
                                     : starterText(*m_k.v, *t, tr("Es braucht mindestens zwei gemeldete oder anwesende Paare.")));
        return;
    }
    Runde *alt = platzrunde(*t);
    if (alt && (hatWertungen(*alt) || erfassteWertungen(*alt) > 0)) {
        for (int id : effektiveWertungsrichter(*t, *alt))
            if (verbandDesTurniers(*t) == Verband::WDSF && !chairFreigabe(this, *m_k.v, *t, *alt, id))
                return;
        // Wie „Runden ersetzen“ (runden.cpp): Zahl nennen, vorher sichern, Vorgabe „Nein“.
        const int wertungen = erfassteWertungen(*alt);
        const bool sichern = m_k.kannSichern && m_k.sichereVorErsetzen && m_k.kannSichern();
        QString text = wertungen > 0
                           ? tr("Die vorhandene Endrunde samt %1 erfasster %2 wird gelöscht und neu angelegt.")
                                 .arg(wertungen)
                                 .arg(wertungen == 1 ? tr("Wertung") : tr("Wertungen"))
                           : tr("Die vorhandene Endrunde enthält Wertungen, die dabei gelöscht werden.");
        text += QStringLiteral("\n\n") + sicherungVorErsetzenText(m_k) + QStringLiteral("\n\n") + tr("Fortfahren?");
        if (Systemmeldung::warning(this, tr("Endrunde neu anlegen"), text, QMessageBox::Yes | QMessageBox::No,
                                 QMessageBox::No)
            != QMessageBox::Yes)
            return;
        if (sichern) {
            QString fehler;
            if (!m_k.sichereVorErsetzen(&fehler)) {
                Systemmeldung::warning(this, tr("Endrunde neu anlegen"),
                                     tr("Die Sicherung vor dem Ersetzen ist fehlgeschlagen; die Endrunde bleibt "
                                        "unverändert.\n\n%1")
                                         .arg(fehler));
                return;
            }
        }
        alt = platzrunde(*t); // Zeiger nach der Sicherung neu holen
    }
    Runde r;
    r.art = Rundenart::Endrunde;
    r.startnummern = nummern;
    const int ri = alt ? static_cast<int>(alt - t->runden.data()) : static_cast<int>(t->runden.size());
    if (alt)
        *alt = r;
    else
        t->runden.push_back(r);
    normalisiere(*t);
    belegeAjsVor(*t, ri, regelnDesTurniers(*m_k.v, *t));
    beginneMitRunde(*t, ri);
    m_taenzeTabs->setCurrentIndex(0);
    zeige(m_turnier);
    m_k.geaendert();
    if (m_inhalt->currentIndex() == 1) {
        if (WertungsTabelle *tab = tabelle(0))
            tab->setFocus();
    }
}

// ---------------------------------------------------------------------------
// Ergebnis
// ---------------------------------------------------------------------------

ErgebnisSeite::ErgebnisSeite(Kontext &k, QWidget *eltern)
    : Seite(k, eltern)
{
    auto *layout = new QVBoxLayout(this);
    m_kopf = ueberschrift(QString());
    layout->addWidget(m_kopf);
    auto *zeile = new QHBoxLayout;
    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("ablaufstatus"));
    m_status->setWordWrap(true);
    zeile->addWidget(m_status, 1);
    zeile->addWidget(druckKnopf(tr("Ergebnisliste drucken …"), Liste::Ergebnisliste));
    zeile->addWidget(druckKnopf(tr("Wertungstabelle drucken …"), Liste::Wertungstabelle));
    layout->addLayout(zeile);
    m_ergebnis = new ErgebnisTabelle(this);
    auto *legende = new QLabel(this);
    m_legende = legende;
    legende->setObjectName(QStringLiteral("hinweis"));
    legende->setWordWrap(true);
    layout->addWidget(legende);
    layout->addWidget(m_ergebnis, 1);
}

void ErgebnisSeite::zeige(int index)
{
    m_turnier = index;
    const Turnier *t = turnier();
    if (!t)
        return;
    m_kopf->setText(tr("Ergebnis – %1").arg(anzeigeTitel(*t, m_turnier)));
    QString grund;
    const bool ok = m_ergebnis->zeige(*m_k.v, *t, &grund);
    m_legende->setText(m_ergebnis->legende());
    m_legende->setVisible(!m_legende->text().isEmpty());
    m_status->setText(ok ? QString() : grund);
    m_status->setVisible(!ok);
}

// Zustandszeichen, gemeinsam für das Menü „Turnier öffnen“, die Turnierliste links,
// die Tabelle „Turniere der Veranstaltung“ und die geöffneten Turnierfenster: nicht begonnen, läuft, abgeschlossen, ausgefallen.
QString zustandsZeichen(Turnierzustand z)
{
    static const char *const zeichen[] = {"○", "●", "✓", "⊘"};
    return QString::fromUtf8(zeichen[static_cast<int>(z)]);
}

// Farbe nur zusätzlich zum Zeichen (Design-System: Farbe trägt nie allein).
QColor zustandsFarbe(Turnierzustand z)
{
    switch (z) {
    case Turnierzustand::Laeuft: return farbe(Farbrolle::Aktiv);
    case Turnierzustand::Abgeschlossen: return farbe(Farbrolle::Erfolg);
    case Turnierzustand::Ausgefallen: return farbe(Farbrolle::Fehler);
    case Turnierzustand::NichtBegonnen: break;
    }
    return farbe(Farbrolle::Gedaempft);
}

// Das Zeichen als Symbol vor dem Turniernamen (Text in Spalte 0 bleibt der Name).
QIcon zustandsSymbol(Turnierzustand z)
{
    static QHash<int, QIcon> cache; // je Zustand und Hell/Dunkel
    const int schluessel = static_cast<int>(z) + (dunkelModus() ? 100 : 0);
    if (const auto it = cache.constFind(schluessel); it != cache.constEnd())
        return *it;
    const qreal dpr = 2.0;
    QPixmap bild(QSize(16, 16) * dpr);
    bild.setDevicePixelRatio(dpr);
    bild.fill(Qt::transparent);
    QPainter p(&bild);
    p.setRenderHint(QPainter::TextAntialiasing);
    QFont f = QApplication::font();
    f.setPixelSize(13);
    f.setBold(z != Turnierzustand::NichtBegonnen);
    p.setFont(f);
    p.setPen(zustandsFarbe(z));
    p.drawText(QRectF(0, 0, 16, 16), Qt::AlignCenter, zustandsZeichen(z));
    p.end();
    const QIcon icon(bild);
    cache.insert(schluessel, icon);
    return icon;
}

} // namespace tz
