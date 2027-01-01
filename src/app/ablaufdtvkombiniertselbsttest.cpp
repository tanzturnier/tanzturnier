// Ganzer Turnierablauf DTV kombiniert: Hauptgruppe A und Hauptgruppe B Standard tanzen gemeinsam (TSO 2027, F I 6.1, 6.2) und
// werden getrennt gewertet (F I 7.1.10): die A-Klasse mit den Plätzen laut Gesamtergebnis, die B-Klasse neu durchnummeriert.
// Von der ESV (Nachbau) und mit zwei Dateien zurück. Einmal führt die A-Klasse, einmal die B-Klasse: Kein Sollwert hängt daran.
// Bedienung, Lesen und Vergleichen: ablaufwerkzeugselbsttest.h. Doku: docs/bauen.md.
//
// Alle Sollwerte sind nach dem Regeltext von Hand gerechnet, bevor das Programm lief; der Rechenweg steht daneben. Weicht eine
// Ausgabe ab, zuerst den Rechenweg prüfen und dann das Programm, nie den Sollwert anpassen.
#include "ablaufwerkzeugselbsttest.h"

#include "ablaufseite.h"
#include "checkin.h"
#include "einstellungsseiten.h"
#include "hauptfenster.h"
#include "seiten.h"
#include "stammseiten.h"
#include "startgeld.h"
#include "turnierfenster.h"
#include "videoausgabe.h"

#include "feed/feed.h"
#include "server/monitorfolge.h"
#include "tvexport/tvexport.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRegularExpression>
#include <QTableWidget>
#include <QTextDocumentFragment>

#include <algorithm>
#include <array>

namespace tz {

namespace {
using namespace ablauf;

constexpr int kA = 0, kB = 1; // Stelle der beiden Turniere in der Veranstaltung

// Sachverhalte eines der beiden Turniere
enum class Teil {
    Starter,  // wer dazu gehört
    Anzahl,   // so viele
    Gestartet, // so viele haben getanzt
    Fehlt,    // wer nicht am Start war
    Gericht,  // Wertungsrichter am Ende
    Plaetze,  // „201=1 202=2“
    Endrunde, // davon die Paare der Endrunde
    Treppe,   // davon die Plätze 1 bis 3
    Raus,     // davon die in der Zwischenrunde Ausgeschiedenen
    Geschlagen, // Zahl der geschlagenen Paare, „201=10“
    Bericht,  // Zählung und Ausfälle im Turnierbericht
    Zuordnung, // Vorstellungsliste: führt sie zum anderen Turnier bzw. trennt sie die beiden?
};
struct Teilaussage {
    QString ausgabe;
    Teil was;
    QString text;
    bool oeffentlich = false;
};
using Teilbild = QMap<Teil, QString>;
struct Teilausnahme {
    int turnier;
    QString ausgabe, zeigt, grund;
};

QString q(const std::string &s) { return QString::fromStdString(s); }
QString euro(const QString &betrag) { return betrag + QStringLiteral(" €"); }

QString liste(QList<int> l)
{
    std::sort(l.begin(), l.end());
    QStringList t;
    for (int nr : l)
        t << QString::number(nr);
    return t.join(u' ');
}

struct Platzliste {
    QMap<int, QString> plaetze;
    void nimm(int nr, const QString &text) // „5.–6.“; „–“, „D“ und leer sind kein Platz
    {
        static const QRegularExpression form(QStringLiteral("^(\\d+)\\.?(?:[–-](\\d+)\\.?)?$"));
        if (const auto m = form.match(text.simplified()); m.hasMatch())
            nimm(nr, m.captured(1).toInt(), m.captured(2).toInt());
    }
    void nimm(int nr, int von, int bis)
    {
        if (von > 0)
            plaetze[nr] = bis > von ? QStringLiteral("%1-%2").arg(von).arg(bis) : QString::number(von);
    }
    QString text() const
    {
        QStringList t;
        for (auto i = plaetze.cbegin(); i != plaetze.cend(); ++i)
            t << QStringLiteral("%1=%2").arg(i.key()).arg(i.value());
        return t.join(u' ');
    }
};
int nummerImNamen(const QString &text) // „Herr Muster208“: so heißen die Paare hier
{
    static const QRegularExpression form(QStringLiteral("Muster(\\d+)"));
    return form.match(text).captured(1).toInt();
}

class Kombibuehne : public Buehne {
public:
    using Buehne::Buehne;

    // Gemeinsam: die Runden und das Gesamtergebnis. Was nur ein Turnier nennt, liest liesTurnier().
    QList<Ausgabe> lies(int runde) override;
    QList<Teilaussage> liesTurnier(int ti);
    // `fertig`: abgeschlossen; davor nennt keine öffentliche Ausgabe einen Platz
    void vergleicheTurniere(const QString &name, const std::array<Teilbild, 2> &soll, bool fertig, const QList<Teilausnahme> &ausnahmen = {});

    void setzeZuschlag(int ti, const QString &betrag);              // Turnierdaten, Reiter „Startgeld“
    void kombiniere(int partner);                                   // Schritt „Prüfung“, mit Genehmigung
    void meldeNach(int ti, const QString &esvNummer);               // „Paar nachmelden …“ im führenden Turnier
    void kassiere(int nr, const QString &betrag, const QString &zahlart); // Check-in → „Startgeld …“
    void vergleicheStartgeld(const QString &name, const QList<QStringList> &jeTurnier, const QStringList &kasse, const QString &offen);
    void rundeNurNachFrage(int partner);                           // ältere Datei: im Partner steht noch eine Meldung
    void meldetZumPartner(int partner, int gewandert, bool runde); // Startliste, Starter und Check-in
    void loeschenNenntPartner(int partner, int seine);
    void sendeAnEsv(EsvGegenstelle &esv, int ti, const QStringList &erwarteteFehler);

private:
    QString seite(const QString &datei) const
    {
        QFile f(m_web.filePath(datei));
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    }
    int id(int ti) const { return veranstaltung().turniere[static_cast<std::size_t>(ti)].id; }
    std::array<QByteArray, 2> m_esv; // je Turnier die zuletzt gesendete Datei
};

void Kombibuehne::setzeZuschlag(int ti, const QString &betrag)
{
    m_f.zeigeSeite(Seitenart::Turnier, ti);
    TurnierSeite *s = m_f.turnierSeite();
    s->zeigeStartgeld();
    s->nachmeldezuschlagFeld()->setText(betrag);
    emit s->nachmeldezuschlagFeld()->editingFinished();
}

void Kombibuehne::kombiniere(int partner)
{
    fragen.clear();
    a()->kombiPartner()->setCurrentIndex(a()->kombiPartner()->findData(id(partner)));
    a()->kombiKnopf()->click();
    const bool ohneGenehmigung = a()->weiter(); // F I 6.2.7: erst mit Genehmigung
    a()->kombiGenehmigtVon()->setText(QStringLiteral("Sportwart des LTV"));
    a()->kombiGenehmigtAm()->setText(QStringLiteral("13.03.2027"));
    a()->kombiKnopf()->click();
    pruefe(!ohneGenehmigung && fragen == QStringList{QStringLiteral("Kombiniertes Turnier")} && a()->kombiText()->text().contains(QStringLiteral("zulässig")),
           QStringLiteral("kombiniert und genehmigt: %1").arg(a()->kombiText()->text().simplified()));
}

void Kombibuehne::meldeNach(int ti, const QString &esvNummer)
{
    imDialog([this] { klick(a(), QStringLiteral("Paar nachmelden")); }, [&](QWidget *d) {
        auto *zu = d->findChild<QComboBox *>(QStringLiteral("nachmeldenZu"));
        auto *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
        pruefe(zu && zu->isVisibleTo(d) && zu->currentIndex() < 0 && !ok->isEnabled(), QStringLiteral("Nachmeldung: erst wählen, zu welchem der beiden Turniere"));
        if (!zu)
            return false;
        zu->setCurrentIndex(zu->findData(id(ti)));
        for (QLineEdit *l : d->findChildren<QLineEdit *>())
            if (l->placeholderText().startsWith(QStringLiteral("DE-Nummer")))
                l->setText(esvNummer);
        klick(d, QStringLiteral("Aus der ESV ergänzen"));
        ok->click();
        return true;
    });
}

// Datei eines älteren Programmstands: Im Partner steht noch eine Meldung. Die erste Runde entsteht nicht stillschweigend ohne das
// Paar, der Schritt nennt es, und „Meldungen übernehmen …“ holt es herüber.
void Kombibuehne::rundeNurNachFrage(int partner)
{
    const Veranstaltung vorher = veranstaltung();
    Veranstaltung &v = const_cast<Veranstaltung &>(veranstaltung());
    Starter s;
    s.id = naechsteId(v.starter);
    s.partner.nachname = s.partnerin.nachname = "Muster210";
    v.starter.push_back(s);
    Meldung m;
    m.starterId = s.id;
    m.startnummer = 210;
    m.anwesenheit = Anwesenheit::Anwesend;
    v.turniere[static_cast<std::size_t>(partner)].meldungen.push_back(m); // heute nur noch aus einer Datei, die Programmwege melden ins führende
    a()->zeige(m_turnier);
    const QString hinweis = a()->hinweise()->text();
    QString text;
    imDialog([this] { a()->weiterKnopf()->click(); }, [&](QWidget *d) {
        for (const QLabel *l : d->findChildren<QLabel *>())
            text += l->text();
        d->close(); // abbrechen
        return true;
    });
    pruefe(text.contains(QStringLiteral("noch nicht übernommen: 1")) && text.contains(QStringLiteral("Hauptrechner")) && t().runden.empty()
               && hinweis.contains(QStringLiteral("1 Meldung steht noch im Partnerturnier")),
           QStringLiteral("erste Runde erst nach Rückfrage zur Meldung im Partner, der Schritt nennt sie: %1 | %2").arg(text.simplified(), hinweis));
    const bool da = klick(a(), QStringLiteral("Meldungen übernehmen"));
    const Meldung *drueben = findeMeldung(t(), 210);
    pruefe(da && drueben && drueben->ursprungTurnierId == id(partner) && v.turniere[static_cast<std::size_t>(partner)].meldungen.empty()
               && !a()->hinweise()->text().contains(QStringLiteral("noch im Partnerturnier")),
           QStringLiteral("„Sonderfall …“, „Meldungen übernehmen …“ holt sie ins gemeinsame Turnier"));
    v = vorher; // zurück zum Ablauf
    a()->zeige(m_turnier);
}

// Ein gemeldetes Paar wird zum Partner nicht noch einmal gemeldet (sonst doppeltes Startgeld), ein neues steht sofort im
// gemeinsam getanzten Turnier, auch wenn die Vorrunde schon steht.
void Kombibuehne::meldetZumPartner(int partner, int gewandert, bool runde)
{
    const Veranstaltung anfang = veranstaltung();
    Veranstaltung &v = const_cast<Veranstaltung &>(veranstaltung());
    const auto stand = [&] { return v.turniere[static_cast<std::size_t>(partner)].meldungen.size() * 1000 + t().meldungen.size(); };
    const auto vorher = stand();
    const int wer = findeMeldung(t(), gewandert)->starterId;
    m_f.zeigeSeite(Seitenart::Startliste, partner);
    const bool inListe = m_f.startlisteSeite()->neuerStarter() >= 0;
    Starter neu;
    neu.id = naechsteId(v.starter);
    neu.partner.nachname = neu.partnerin.nachname = "Muster211";
    v.starter.push_back(neu);
    StarterSeite *s = m_f.starterSeite();
    const auto hake = [&](int starter, Qt::CheckState an) {
        m_f.zeigeSeite(Seitenart::Starter);
        s->zeigeAlle();
        s->waehleStarter(starter);
        for (int i = 0; i < s->teilnahme()->count(); ++i)
            if (QListWidgetItem *x = s->teilnahme()->item(i); x->data(Qt::UserRole).toInt() == partner) {
                const bool vorherAn = x->checkState() == Qt::Checked;
                x->setCheckState(an);
                return vorherAn;
            }
        return false;
    };
    // Starterliste: der Haken zeigt die Zugehörigkeit, auch wenn die Meldung im führenden Turnier steht.
    const bool gehaktVorher = hake(wer, Qt::Checked);
    const bool nichtDoppelt = stand() == vorher;
    hake(neu.id, Qt::Checked);
    const Meldung *m = meldungVon(t(), neu.id);
    const bool sofort = m && m->ursprungTurnierId == id(partner) && m->status == Meldestatus::Nachgemeldet && stand() == vorher + 1;
    const bool wiederWeg = hake(neu.id, Qt::Unchecked) && stand() == vorher;
    pruefe(!inListe && gehaktVorher && nichtDoppelt && sofort && wiederWeg,
           QStringLiteral("Starter melden zum Partner gleich ins gemeinsame Turnier%1, niemand doppelt (%2%3%4%5%6)")
               .arg(runde ? QStringLiteral(" (Vorrunde steht)") : QString()).arg(inListe).arg(gehaktVorher).arg(nichtDoppelt).arg(sofort).arg(wiederWeg));
    bool angenommen = true, neuesPaar = false;
    CheckinFenster *c = m_f.oeffneCheckin();
    c->setzeDialogErsatz([&](PaarCheckinDialog &d) { // sonst exec()
        angenommen = d.nachmelden(partner);
        return false;
    });
    c->oeffnePaar(wer);
    c->setzeDialogErsatz([&](PaarCheckinDialog &d) {
        QString f;
        neuesPaar = d.nachmelden(partner, &f);
        d.alleAnwesend();
        neuesPaar = neuesPaar && d.speichere(&f);
        return neuesPaar;
    });
    c->oeffnePaar(neu.id);
    c->close();
    m = meldungVon(t(), neu.id);
    a()->zeige(m_turnier);
    const auto knoepfe = a()->findChildren<QPushButton *>();
    const bool aufnehmen = std::any_of(knoepfe.begin(), knoepfe.end(), [this](const QPushButton *k) { return k->text().startsWith(QStringLiteral("In die Runde aufnehmen")) && k->isVisibleTo(a()); });
    pruefe(!angenommen && neuesPaar && m && m->ursprungTurnierId == id(partner) && m->status == Meldestatus::Nachgemeldet && stand() == vorher + 1 && aufnehmen == runde,
           QStringLiteral("Check-in meldet zum Partner gleich ins gemeinsame Turnier%1").arg(runde ? QStringLiteral(" und bietet die Aufnahme in die Vorrunde an") : QString()));
    v = anfang;
    a()->zeige(m_turnier);
}

// Das führende Turnier zu löschen nähme sonst die Paare des Partners mit, ohne es zu sagen.
void Kombibuehne::loeschenNenntPartner(int partner, int seine)
{
    m_f.zeigeSeite(Seitenart::Turniere);
    m_f.turniereSeite()->waehle(m_turnier);
    QString text;
    imDialog([this] { klick(m_f.turniereSeite(), QStringLiteral("Löschen")); }, [&](QWidget *d) {
        for (const QLabel *l : d->findChildren<QLabel *>())
            text += l->text();
        d->close();
        return true;
    });
    pruefe(text.contains(anzeigeTitel(veranstaltung().turniere[static_cast<std::size_t>(partner)], partner)) && text.contains(QStringLiteral("Dessen %1 Meldungen gehen dorthin zurück").arg(seine)),
           QStringLiteral("Löschen nennt die Meldungen des Partners: %1").arg(text.simplified()));
}

void Kombibuehne::kassiere(int nr, const QString &betrag, const QString &zahlart)
{
    CheckinFenster *c = m_f.oeffneCheckin();
    StartgeldFenster *s = c->oeffneStartgeld();
    bool gebucht = false;
    s->setzeDialogErsatz([&](StartgeldStarterDialog &d) { // sonst exec()
        d.kasse()->setzeRueckfrage([](const QString &) { return false; }); // mehr als offen: nie
        d.kasse()->betragFeld()->setText(betrag);
        d.kasse()->zahlartWahl()->setCurrentIndex(d.kasse()->zahlartWahl()->findText(zahlart));
        d.kasse()->buchenKnopf()->click();
        gebucht = d.kasse()->buchungen()->rowCount() == 1;
    });
    for (int z = 0; z < s->tabelle()->rowCount(); ++z)
        if (s->tabelle()->item(z, 0)->text() == QString::number(nr)) {
            emit s->tabelle()->cellActivated(z, 0);
            break;
        }
    pruefe(gebucht, QStringLiteral("Startgeld: %1 zahlt %2 € (%3)").arg(nr).arg(betrag, zahlart));
    s->close();
    c->close();
}

// Übersicht im Check-in, Abrechnung und Quittungen: dieselben Beträge.
void Kombibuehne::vergleicheStartgeld(const QString &name, const QList<QStringList> &jeTurnier, const QStringList &kasse, const QString &offen)
{
    QStringList fehler;
    const auto gleich = [&](const QString &wo, const QString &ist, const QString &soll) {
        if (ist != soll)
            fehler << QStringLiteral("%1 „%2“ statt „%3“").arg(wo, ist, soll);
    };
    const Dokument d = startgeldabrechnung(veranstaltung(), true);
    QStringList offeneBetraege;
    for (const Abschnitt &x : d.abschnitte) {
        const auto zeile = [&](qsizetype i, int ab) { return i < x.zeilen.size() ? QStringList(x.zeilen[i].zellen.mid(ab)).join(u' ').remove(QStringLiteral(" €")) : QString(); };
        if (x.ueberschrift == QStringLiteral("Je Turnier"))
            for (qsizetype i = 0; i < jeTurnier.size(); ++i)
                gleich(QStringLiteral("Abrechnung je Turnier, Zeile %1").arg(i + 1), zeile(i, 1), jeTurnier[i].join(u' '));
        else if (x.ueberschrift == QStringLiteral("Kasse nach Zahlart"))
            for (qsizetype i = 0; i < kasse.size(); ++i)
                gleich(QStringLiteral("Kasse nach Zahlart, Zeile %1").arg(i + 1), zeile(i, 1), kasse[i]);
        else if (x.ueberschrift == QStringLiteral("Offene Beträge"))
            for (const Zeile &z : x.zeilen)
                offeneBetraege << z.zellen.first() + u'=' + QString(z.zellen.last()).remove(QStringLiteral(" €"));
    }
    offeneBetraege.sort();
    gleich(QStringLiteral("Offene Beträge"), offeneBetraege.join(u' '), offen);
    CheckinFenster *c = m_f.oeffneCheckin();
    StartgeldFenster *s = c->oeffneStartgeld();
    offeneBetraege.clear();
    for (int z = 0; z < s->tabelle()->rowCount(); ++z) {
        const QString nr = s->tabelle()->item(z, 0)->text(), rest = s->tabelle()->item(z, 5)->text().remove(QStringLiteral(" €"));
        if (!rest.isEmpty())
            offeneBetraege << nr + u'=' + rest;
        const int ti = nr.toInt() == 208 || nr.toInt() < 200 ? kA : kB;
        const Dokument quittung = startgeldquittung(veranstaltung(), s->tabelle()->item(z, 0)->data(Qt::UserRole).toInt());
        QStringList beleg;
        for (const Abschnitt &x : quittung.abschnitte)
            if (x.ueberschrift == QStringLiteral("Meldungen"))
                for (const Zeile &y : x.zeilen)
                    beleg << y.zellen.first() + u' ' + y.zellen[3];
        gleich(QStringLiteral("Quittung %1").arg(nr), beleg.join(u' '), anzeigeTitel(veranstaltung().turniere[static_cast<std::size_t>(ti)], ti) + u' ' + s->tabelle()->item(z, 3)->text());
    }
    offeneBetraege.sort();
    gleich(QStringLiteral("Übersicht im Check-in, offen"), offeneBetraege.join(u' '), offen);
    const QString summe = QTextDocumentFragment::fromHtml(s->summe()->text()).toPlainText();
    for (const auto &[was, betrag] : {std::pair{"Soll ", jeTurnier.last()[2]}, {"bezahlt ", jeTurnier.last()[3]}, {"offen ", jeTurnier.last()[4]}})
        if (!summe.contains(QString::fromLatin1(was) + euro(betrag)))
            fehler << QStringLiteral("Übersicht im Check-in: „%1“ nennt nicht %2%3").arg(summe, QString::fromLatin1(was), euro(betrag));
    s->close();
    c->close();
    pruefe(fehler.isEmpty(), QStringLiteral("%1: Startgeld %2").arg(name, fehler.isEmpty() ? QStringLiteral("stimmt in Abrechnung, Übersicht und Quittungen") : fehler.join(QStringLiteral("\n            "))));
}

void Kombibuehne::sendeAnEsv(EsvGegenstelle &esv, int ti, const QStringList &erwarteteFehler)
{
    esv.melde(m_f, ti, erwarteteFehler);
    m_esv[static_cast<std::size_t>(ti)] = std::exchange(meldung, {}); // die gemeinsamen Vergleiche kennen nur eine Datei mit allen
}

QList<Ausgabe> Kombibuehne::lies(int runde)
{
    QList<Ausgabe> l = Buehne::lies(runde);
    for (Ausgabe &x : l) {
        if (x.name == QStringLiteral("Siegerehrungsliste") || (x.quelle == Quelle::Monitor && runde == kGesamt))
            x.bild.remove(Feld::Plaetze); // nennt nur Plätze je Turnier
        if (x.name == QStringLiteral("Ergebnisliste") && runde == kGesamt) { // darunter stehen die beiden Teilergebnisse
            Platzliste p;
            for (const Abschnitt &y : druck(Liste::Ergebnisliste, 0).abschnitte)
                if (!y.ueberschrift.startsWith(QStringLiteral("Teilergebnis")))
                    for (const Zeile &z : y.zeilen)
                        p.nimm(z.zellen.value(1).toInt(), z.zellen.value(0));
            x.bild[Feld::Plaetze] = p.text();
        }
    }
    return l;
}

QList<Teilaussage> Kombibuehne::liesTurnier(int ti)
{
    using enum Teil;
    QList<Teilaussage> aus;
    const Veranstaltung &v = veranstaltung();
    const Turnier &turnier = v.turniere[static_cast<std::size_t>(ti)];
    const QString titel = anzeigeTitel(turnier, ti), nr = QStringLiteral("Nr."), platz = QStringLiteral("Platz");
    const auto sagt = [&](const QString &ausgabe, Teil was, const QString &text, bool oeffentlich = false) { aus << Teilaussage{ausgabe, was, text, oeffentlich}; };

    // --- Druck: je Liste die Spalten „Nr.“ und „Platz“
    const auto tabelle = [&](Liste welche, const std::function<void(const QString &ueberschrift, int nr, const QString &platz)> &je) {
        for (const Abschnitt &x : erzeuge(v, {welche, ti, 0}).abschnitte) {
            int spNr = -1, spPlatz = -1;
            for (int i = 0; i < x.spalten.size(); ++i) {
                if (x.spalten[i].titel == nr)
                    spNr = i;
                else if (x.spalten[i].titel == platz)
                    spPlatz = i;
            }
            for (const Zeile &z : x.zeilen)
                if (spNr >= 0 && !z.trenner && z.zellen.value(spNr).toInt() > 0)
                    je(x.ueberschrift, z.zellen[spNr].toInt(), z.zellen.value(spPlatz));
        }
    };
    const bool kombiniert = t().kombination.gesetzt();
    for (const auto &[welche, name] : {std::pair{Liste::Startliste, "Druck Startliste"}, {Liste::StartlisteMitErgebnis, "Druck Startliste mit Ergebnis"}}) {
        if (kombiniert && ti == m_turnier && welche == Liste::Startliste)
            continue; // die des führenden nennt alle, die gemeinsam tanzen
        QList<int> l;
        tabelle(welche, [&](const QString &, int n, const QString &) { l << n; });
        sagt(QString::fromUtf8(name), Starter, liste(l));
    }
    for (const auto &[welche, name, was] : {std::tuple{Liste::StartlisteMitErgebnis, "Druck Startliste mit Ergebnis", Plaetze}, {Liste::ErgebnisNachLtv, "Druck Ergebnis nach LTV", Plaetze},
                                            {Liste::Siegerehrungsliste, "Druck Siegerehrungsliste", Endrunde}}) {
        Platzliste l;
        tabelle(welche, [&](const QString &, int n, const QString &p) { l.nimm(n, p); });
        sagt(QString::fromUtf8(name), was, l.text());
    }
    {
        QStringList l;
        for (const Abschnitt &x : erzeuge(v, {Liste::StartlisteMitErgebnis, ti}).abschnitte)
            for (const Zeile &z : x.zeilen)
                if (const int zahl = z.zellen.last().toInt(); zahl > 0 || z.zellen.last() == QStringLiteral("0"))
                    l << z.zellen.first() + u'=' + QString::number(zahl);
        sagt(QStringLiteral("Druck Startliste mit Ergebnis"), Geschlagen, l.join(u' '));
    }
    if (ti != m_turnier) { // der des führenden nennt alle, den lesen die gemeinsamen Vergleiche
        QString gezaehlt;
        QStringList ausfaelle;
        for (const Abschnitt &x : erzeuge(v, {Liste::Turnierbericht, ti}).abschnitte)
            for (const Zeile &z : x.zeilen) {
                if (z.zellen.first() == QStringLiteral("Paare gemeldet") || z.zellen.first() == QStringLiteral("Paare angetreten") || z.zellen.first() == QStringLiteral("Nicht angetreten"))
                    gezaehlt += z.zellen.value(1) + QStringLiteral("; ");
                if (x.ueberschrift == QStringLiteral("Ausfälle und Disqualifikationen"))
                    ausfaelle << z.zellen.value(1) + u' ' + z.zellen.value(3);
            }
        sagt(QStringLiteral("Druck Turnierbericht"), Bericht, gezaehlt + ausfaelle.join(QStringLiteral(", ")));
    }
    {
        // Partner: keine eigene Runde, also ein Verweis auf das führende. Führendes: Zu welchem Turnier gehört das Paar?
        const Dokument vor = erzeuge(v, {Liste::Vorstellungsliste, ti, 0});
        const int anderes = ti == m_turnier ? (ti == kA ? kB : kA) : m_turnier;
        const QString gesucht = anzeigeTitel(v.turniere[static_cast<std::size_t>(anderes)], anderes);
        bool nennt = vor.fehler.contains(gesucht);
        for (const Abschnitt &x : vor.abschnitte)
            nennt = nennt || (QStringList(x.ueberschrift) + x.kopfzeilen + x.hinweise).join(u' ').contains(gesucht)
                    || std::any_of(x.zeilen.begin(), x.zeilen.end(), [&](const Zeile &z) { return QStringList(z.zellen).join(u' ').contains(gesucht); });
        sagt(QStringLiteral("Druck Vorstellungsliste"), Zuordnung, nennt ? QStringLiteral("nennt das andere Turnier") : vor.fehler.isEmpty() ? QStringLiteral("gemischte Liste") : vor.fehler);
    }
    {
        Platzliste l; // Gesamtergebnis und je Turnier eine eigene Tabelle
        tabelle(Liste::Ergebnisliste, [&](const QString &kopf, int n, const QString &p) {
            if (kopf.contains(titel))
                l.nimm(n, p);
        });
        sagt(QStringLiteral("Druck Ergebnisliste"), Plaetze, l.text());
    }
    {
        Platzliste l;
        static const QRegularExpression form(QStringLiteral("^Platz: (\\S+) von (\\d+) "));
        for (const Abschnitt &x : erzeuge(v, {Liste::IndividuelleWertungen, ti}).abschnitte)
            for (const QString &k : x.kopfzeilen)
                if (const auto m = form.match(k); m.hasMatch())
                    l.nimm(x.ueberschrift.section(u')', 0, 0).toInt(), m.captured(1));
        sagt(QStringLiteral("Druck individuelle Wertungen"), Plaetze, l.text());
    }
    for (const auto &[auswahl, name, was] : {std::tuple{Urkundenauftrag::Auswahl::Alle, "Urkunden", Plaetze}, {Urkundenauftrag::Auswahl::Endrunde, "Urkunden der Endrunde", Endrunde}}) {
        Urkundenauftrag auftrag;
        auftrag.turnierIndex = ti;
        auftrag.auswahl = auswahl;
        Platzliste l;
        for (const FreieSeite &s : urkunden(v, auftrag).freieSeiten) {
            int n = 0;
            QString p;
            for (const FreiesFeld &f : s.felder) {
                n = std::max(n, nummerImNamen(f.text));
                if (f.text.endsWith(QStringLiteral(" Platz")))
                    p = f.text.chopped(6);
            }
            l.nimm(n, p);
        }
        sagt(QString::fromUtf8(name), was, l.text());
    }
    {
        QStringList wr; // Offizielle des Turniers
        for (const Abschnitt &x : erzeuge(v, {Liste::OffizielleDesTurniers, ti}).abschnitte)
            for (const Zeile &z : x.zeilen)
                if (z.zellen.first().startsWith(QStringLiteral("Wertungsrichter ")))
                    wr << z.zellen.first().section(u' ', -1);
        sagt(QStringLiteral("Druck Offizielle"), Gericht, wr.join(u' '));
    }

    // --- Fenster: das führende nennt beide, der Partner sich selbst
    TurnierFenster *fenster = m_f.oeffneTurnierfenster(ti);
    {
        Platzliste l;
        const QLabel *text = ti == m_turnier ? fenster->ablauf()->teilergebnisAnzeige() : fenster->ablauf()->kombiText();
        const QString html = text->isVisibleTo(fenster->ablauf()) ? text->text() : QString();
        const qsizetype von = html.indexOf(QStringLiteral("<b>") + titel.toHtmlEscaped() + QStringLiteral("</b>"));
        static const QRegularExpression zeile(QStringLiteral("<tr><td>([^<]*)</td><td>[^<]*</td><td>(\\d+)</td>"));
        for (auto i = zeile.globalMatch(von < 0 ? QString() : html.mid(von, html.indexOf(QStringLiteral("</table>"), von) - von)); i.hasNext();) {
            const auto m = i.next();
            l.nimm(m.captured(2).toInt(), m.captured(1));
        }
        if (ti != m_turnier || a()->ergebnis()->isVisibleTo(a())) // im führenden nur im Schritt „Endrundenergebnis“
            sagt(QStringLiteral("Turnierfenster Teilergebnis"), Plaetze, l.text());
    }

    if (ti != m_turnier) { // Reiter „Ergebnis“; im führenden steht dort die gemeinsame Endrunde
        fenster->ergebnis()->zeige(ti);
        const QTableWidget *tab = fenster->ergebnis()->ergebnis();
        Platzliste l;
        QStringList geschlagen;
        for (int z = 0; tab->isVisibleTo(fenster->ergebnis()) && z < tab->rowCount(); ++z) {
            l.nimm(tab->item(z, 1)->text().toInt(), tab->item(z, 0)->text());
            if (tab->item(z, 3) && tab->item(z, 3)->text() != QStringLiteral("–"))
                geschlagen << tab->item(z, 1)->text() + u'=' + tab->item(z, 3)->text();
        }
        geschlagen.sort();
        sagt(QStringLiteral("Turnierfenster Reiter Ergebnis"), Plaetze, l.text());
        sagt(QStringLiteral("Turnierfenster Reiter Ergebnis"), Geschlagen, geschlagen.join(u' '));
    }

    // --- Tablet
    for (const QJsonValue &x : http("GET", QStringLiteral("/api/leitung/uebersicht"), {}, m_tablet)["turniere"].toArray())
        if (x["id"].toInt() == turnier.id) {
            sagt(QStringLiteral("Tablet Übersicht"), Anzahl, QString::number(x["starter"].toInt()));
        }
    {
        Platzliste l;
        for (const QJsonValue &x : http("GET", QStringLiteral("/api/leitung/turnier/%1/ergebnis").arg(id(m_turnier)), {}, m_tablet)["teilergebnisse"].toArray())
            if (x["turnier"].toString() == q(turnierTitel(turnier)))
                for (const QJsonValue &z : x["zeilen"].toArray())
                    l.nimm(z["startnummer"].toInt(), z["platz"].toString());
        sagt(QStringLiteral("Tablet Ergebnis"), Plaetze, l.text());
    }
    for (const QJsonValue &x : http("GET", QStringLiteral("/api/leitung/besetzung"), {}, m_tablet)["turniere"].toArray())
        if (x["id"].toInt() == turnier.id) {
            QStringList wr;
            for (const QJsonValue &w : x["wertungsgericht"].toArray())
                wr << w["kennung"].toString();
            sagt(QStringLiteral("Tablet Besetzung"), Gericht, wr.join(u' '));
        }

    // --- Saalmonitor, Ergebnis im Browser
    {
        Platzliste l;
        for (const QJsonValue &b : http("GET", QStringLiteral("/api/monitor?turniere=%1&zeilen=30&listen=ergebnis").arg(turnier.id))["bildschirme"].toArray())
            if (b["turnier"].toString() == q(turnierTitel(turnier)))
                for (const QJsonValue &z : b["zeilen"].toArray())
                    l.nimm(z["startnummer"].toInt(), z["platz"].toString());
        sagt(QStringLiteral("Saalmonitor"), Plaetze, l.text(), true);
        Platzliste e;
        for (const QJsonValue &z : http("GET", QStringLiteral("/api/turnier/%1/ergebnis").arg(turnier.id))["starter"].toArray())
            e.nimm(z["startnummer"].toInt(), z["platzText"].toString());
        sagt(QStringLiteral("Ergebnis im Browser"), Endrunde, e.text(), true);
    }

    // --- Webseite: eigene Seite, und im führenden Turnier die Tabelle dieses Turniers; Sieger auf der ersten Seite
    const auto webplaetze = [&](const QString &html) {
        Platzliste l;
        const QRegularExpression zeile(QStringLiteral("<tr id=\"t%1-teil-(\\d+)\">\\s*<td[^>]*>([^<]*)</td>").arg(turnier.id));
        for (auto i = zeile.globalMatch(html); i.hasNext();) {
            const auto m = i.next();
            l.nimm(m.captured(1).toInt(), m.captured(2));
        }
        return l.text();
    };
    const QString eigene = seite(QStringLiteral("turnier-%1.html").arg(turnier.id));
    sagt(QStringLiteral("Webseite des Turniers"), Plaetze, webplaetze(eigene), true);
    sagt(QStringLiteral("Webseite des führenden Turniers"), Plaetze, webplaetze(seite(QStringLiteral("turnier-%1.html").arg(id(m_turnier)))), true);
    {
        QStringList wr;
        static const QRegularExpression zeile(QStringLiteral("<tr><th scope=\"row\">([A-Z])</th><td[^>]*>([^<]*)</td>"));
        for (auto i = zeile.globalMatch(eigene.mid(eigene.indexOf(QStringLiteral("id=\"offizielle\"")))); i.hasNext();)
            if (const auto m = i.next(); !m.captured(2).contains(QStringLiteral("(ersetzt)")))
                wr << m.captured(1);
        if (!wr.isEmpty()) // erst, wenn Runden da sind
            sagt(QStringLiteral("Webseite Offizielle"), Gericht, wr.join(u' '));
        const QString erste = seite(QStringLiteral("index.html"));
        const qsizetype von = erste.indexOf(QStringLiteral("href=\"turnier-%1.html\"").arg(turnier.id));
        const QString eintrag = von < 0 ? QString() : erste.mid(von, erste.indexOf(QStringLiteral("</li>"), von) - von);
        static const QRegularExpression amStart(QStringLiteral("(\\d+) am Start"));
        if (const auto m = amStart.match(eintrag); m.hasMatch())
            sagt(QStringLiteral("Webseite Übersicht"), Gestartet, m.captured(1));
    }

    for (const char *datei : {"paare.html", "vereine.html"}) { // je Paar: Nummer, sein Turnier, sein Platz dort
        const QString html = seite(QString::fromUtf8(datei));
        if (html.isEmpty() && v.turniere[static_cast<std::size_t>(m_turnier)].runden.empty())
            continue; // die Seiten gibt es erst, wenn getanzt wird
        QStringList wer;
        Platzliste l;
        const QRegularExpression eintrag(QStringLiteral("<strong>(\\d+)</strong> <a href=\"[^\"]*\">%1</a>(?: <span class=\"verein\">Platz ([^<]*)</span>)?")
                                             .arg(QRegularExpression::escape(titel.toHtmlEscaped())));
        for (auto i = eintrag.globalMatch(html); i.hasNext();) {
            const auto m = i.next();
            if (wer.contains(m.captured(1)))
                continue; // „Alle Paare A–Z“ nennt jedes Paar unter beiden Nachnamen
            wer << m.captured(1);
            l.nimm(m.captured(1).toInt(), m.captured(2));
        }
        wer.sort();
        sagt(QStringLiteral("Webseite ") + QString::fromUtf8(datei), Starter, wer.join(u' '));
        sagt(QStringLiteral("Webseite ") + QString::fromUtf8(datei), Plaetze, l.text(), true);
    }

    // --- Ergebnisdaten: gemeinsame Rangliste, je Zeile Herkunft und Platz dort
    {
        Platzliste l;
        QList<int> wer;
        for (const FeedDokument &d : feedDokumente(v)) {
            for (const QJsonValue &z : d.inhalt["results"].toArray())
                if (z["origin"].toString() == QStringLiteral("t%1").arg(turnier.id))
                    l.nimm(z["number"].toInt(), z["originRank"].toInt(), z["originRankTo"].toInt());
            for (const QJsonValue &z : d.inhalt["entries"].toArray())
                if (kombiniert ? z["origin"].toString() == QStringLiteral("t%1").arg(turnier.id) : d.name().startsWith(QStringLiteral("t%1.").arg(turnier.id)))
                    wer << z["number"].toInt();
        }
        sagt(QStringLiteral("Feed"), Plaetze, l.text(), true);
        sagt(QStringLiteral("Feed Meldungen"), Starter, liste(wer));
    }

    // --- Fernsehen: Tabellen und Einblendungen
    if (t().ablauf.zustand == Ablaufzustand::Abgeschlossen) { // davor der laufende Stand des gemeinsamen Turniers
        const TvExportPlan tv = planeTvExport(v, m_web.path());
        for (const auto &[csv, was] : {std::pair{"final/results.csv", Endrunde}, {"overall/data.csv", Plaetze}}) {
            const auto datei = tv.dateien.find(QStringLiteral("turnier-%1/").arg(ti + 1) + QLatin1String(csv));
            QStringList l;
            if (datei != tv.dateien.end())
                for (const QByteArray &z : datei->second.split('\n').mid(1))
                    if (const auto f = z.split(','); f.size() > 2 && !f[1].isEmpty())
                        l << QString::fromUtf8(f[0] + '=' + f[1]);
            l.sort();
            sagt(QStringLiteral("TV-Export %1 (nur „von“)").arg(QLatin1String(csv)), was, l.join(u' '));
        }
    }
    {
        for (const auto &[bild, name, was] : {std::tuple{Videobild::Ergebnis, "Video Ergebnis", Plaetze}, {Videobild::Podest, "Video Podest", Treppe}, {Videobild::Wertung, "Video Wertung", Endrunde}}) {
            Videowahl w;
            w.turnier = ti;
            w.bild = bild;
            Platzliste l;
            for (int seiten = 1; w.seite < seiten; ++w.seite) {
                const Videoszene s = baueVideoszene(v, w);
                seiten = std::max(1, s.seiten);
                for (const Videozeile &z : s.zeilen)
                    if (z.rang != kOhnePlatz)
                        l.nimm(z.nummer.toInt(), z.links);
            }
            sagt(QString::fromUtf8(name), was, l.text());
        }
        Videowahl raus;
        raus.turnier = ti;
        raus.runde = 1;
        raus.bild = Videobild::Ausgeschiedene;
        Platzliste ausgeschieden;
        for (const Videozeile &z : baueVideoszene(v, raus).zeilen)
            ausgeschieden.nimm(z.links.toInt(), QString(z.rechtsUnten).remove(QStringLiteral("gemeinsam ")).remove(QStringLiteral("Platz ")));
        sagt(QStringLiteral("Video Ausgeschiedene"), Raus, ausgeschieden.text());
        Platzliste ehrung;
        Videowahl w;
        w.turnier = ti;
        w.bild = Videobild::Siegerehrung;
        for (w.platz = 0; w.platz < 20; ++w.platz)
            if (const Videoszene s = baueVideoszene(v, w); nummerImNamen(s.titel) > 0)
                ehrung.nimm(nummerImNamen(s.titel), s.kennung);
        sagt(QStringLiteral("Video Siegerehrung"), Plaetze, ehrung.text());
    }

    // --- Datei an die ESV
    if (const QJsonObject o = QJsonDocument::fromJson(m_esv[static_cast<std::size_t>(ti)]).object(); !o.isEmpty()) {
        Platzliste l;
        QList<int> wer, fehlt;
        for (const QJsonValue &x : o["starter"].toArray()) {
            wer << x["startNr"].toInt();
            if (x["status"].toInt() != 1)
                fehlt << wer.last();
            l.nimm(wer.last(), x["ergebnis"]["platzTurnierVon"].toInt(), x["ergebnis"]["platzTurnierBis"].toInt());
        }
        sagt(QStringLiteral("ESV-Datei"), Starter, liste(wer));
        sagt(QStringLiteral("ESV-Datei"), Fehlt, liste(fehlt));
        sagt(QStringLiteral("ESV-Datei"), Plaetze, l.text());
    }
    m_f.oeffneTurnierfenster(m_turnier); // wieder vorn
    return aus;
}

void Kombibuehne::vergleicheTurniere(const QString &name, const std::array<Teilbild, 2> &soll, bool fertig, const QList<Teilausnahme> &ausnahmen)
{
    warteAufAusgaben();
    for (int ti : {kA, kB}) {
        QStringList fehler;
        QList<qsizetype> benutzt;
        const QList<Teilaussage> alle = liesTurnier(ti);
        for (const Teilaussage &x : alle) {
            if (m_zeige)
                printf("  %s, Turnier %c, %s: %d „%s“\n", qPrintable(name), ti == kA ? 'A' : 'B', qPrintable(x.ausgabe), static_cast<int>(x.was), qPrintable(x.text));
            if (!soll[static_cast<std::size_t>(ti)].contains(x.was))
                continue;
            QString erwartet = soll[static_cast<std::size_t>(ti)][x.was];
            if (x.oeffentlich && !fertig)
                erwartet.clear();
            if (x.ausgabe.contains(QStringLiteral("(nur „von“)")))
                erwartet.remove(QRegularExpression(QStringLiteral("-\\d+")));
            if (x.text == erwartet)
                continue;
            const auto aus = std::find_if(ausnahmen.begin(), ausnahmen.end(), [&](const Teilausnahme &y) { return y.turnier == ti && y.ausgabe == x.ausgabe && y.zeigt == x.text; });
            if (aus != ausnahmen.end())
                benutzt << aus - ausnahmen.begin();
            else
                fehler << QStringLiteral("%1 „%2“ statt „%3“").arg(x.ausgabe, x.text, erwartet);
        }
        for (qsizetype i = 0; i < ausnahmen.size(); ++i)
            if (ausnahmen[i].turnier == ti && !benutzt.contains(i))
                fehler << QStringLiteral("Ausnahme gilt nicht mehr, bitte streichen: %1").arg(ausnahmen[i].ausgabe);
        pruefe(fehler.isEmpty(), QStringLiteral("%1, nur die %2-Klasse: %3").arg(name, ti == kA ? QStringLiteral("A") : QStringLiteral("B"),
                                                                              fehler.isEmpty() ? QStringLiteral("alle Ausgaben stimmen (%1)").arg(alle.size()) : fehler.join(QStringLiteral("\n            "))));
    }
}

// Hauptgruppe A (Turnier 9001, 12,50 €): 101–107, ohne Meldung 208. Hauptgruppe B (9002, 10 €): 201–207, ohne Meldung 209.
// Die nächste freie Nummer in beiden zusammen ist 208. Sechs Wertungsrichter, davon fünf (A–E) in beiden Turnieren.
void fuelleEsv(EsvGegenstelle &esv)
{
    constexpr int kTurnierB = EsvAttrappe::kTurnierLatein; // die Nummer, die der Nachbau kennt; getanzt wird Standard
    QJsonObject v = EsvAttrappe::vorlageVeranstaltung(), s = EsvAttrappe::vorlageStartliste();
    QJsonObject a = v["turniere"].toArray().first().toObject();
    a["startklasseLiga"] = "A";
    QJsonArray wr, ids, starter;
    for (int i = 1; i <= 6; ++i) {
        wr.append(EsvGegenstelle::lizenztraeger(20 + i, {QStringLiteral("WR-S-Std")}));
        if (i <= 5)
            ids.append(wr.last().toObject()["id"]);
    }
    a["wertungsrichter"] = ids;
    QJsonObject b = a;
    b["id"] = kTurnierB;
    b["startklasseLiga"] = "B";
    b["startgebuehr"] = 10;
    b["startzeitPlan"] = "14:05";
    v["wertungsrichter"] = wr;
    v["turniere"] = QJsonArray{a, b};
    for (int i = 1; i <= 7; ++i) {
        starter.append(EsvGegenstelle::paar(70100 + i, 100 + i, EsvAttrappe::kTurnierStandard, QStringLiteral("A")));
        starter.append(EsvGegenstelle::paar(70200 + i, 200 + i, kTurnierB, QStringLiteral("B")));
    }
    s["starter"] = starter;
    QJsonArray nachmeldungen = s["nachmeldungen"].toArray(); // welche Turniere Nachmeldungen erlauben
    nachmeldungen.append(kTurnierB);
    s["nachmeldungen"] = nachmeldungen;
    QJsonObject nachmelder = s;
    nachmelder["starter"] = QJsonArray{EsvGegenstelle::paar(70208, 208, 0, QStringLiteral("A")), EsvGegenstelle::paar(70209, 209, 0, QStringLiteral("B"))};
    esv.setze(v, s, nachmelder);
}

void ablaufKombiniert(Hauptfenster &f, const Pruefer &pruefe, int fuehrt)
{
    using enum Feld;
    const int partner = fuehrt == kA ? kB : kA;
    const QList<Feld> ergebnis{Summen, Weiter, Raus, Plaetze}; // vor der Entscheidung nicht öffentlich
    Kombibuehne b(f, pruefe, fuehrt == kA ? QStringLiteral("dtv-kombiniert (A führt)") : QStringLiteral("dtv-kombiniert (B führt)"));
    EsvGegenstelle esv(b);
    fuelleEsv(esv);
    const QString pfad = esv.lade(f);
    if (pfad.isEmpty())
        return;
    b.setzeZuschlag(kA, QStringLiteral("3,00"));
    b.setzeZuschlag(kB, QStringLiteral("2,00"));
    b.oeffne(pfad, fuehrt);

    // --- Startgeld vor dem Kombinieren, dann gemeinsam ----------------------------------------------------
    b.kassiere(101, QStringLiteral("12,50"), QStringLiteral("bar"));
    b.kassiere(201, QStringLiteral("10,00"), QStringLiteral("Überweisung"));
    b.vergleicheTurniere(QStringLiteral("aus der ESV geladen"), {Teilbild{{Teil::Starter, "101 102 103 104 105 106 107"}, {Teil::Plaetze, ""}}, Teilbild{{Teil::Starter, "201 202 203 204 205 206 207"}, {Teil::Plaetze, ""}}}, false);
    b.kombiniere(partner);

    // --- Check-in: 207 (B) fehlt, 208 meldet zur A-Klasse nach, 209 zur B-Klasse ------------------------------
    // Offen (P2): Die Klasse im Startbuch wird mit der des führenden Turniers verglichen, die Rückfrage nennt deshalb alle Paare des Partners.
    b.weiter("Turnier beginnen", {"Startberechtigung prüfen"});
    for (int nr : nummern("101-107 201-207"))
        b.anwesend(nr, nr != 207);
    b.meldeNach(kA, "70208");
    b.meldeNach(kB, "70209");
    b.kassiere(208, QStringLiteral("15,50"), QStringLiteral("bar"));
    b.kassiere(209, QStringLiteral("12,00"), QStringLiteral("bar"));
    b.kassiere(102, QStringLiteral("5,00"), QStringLiteral("bar")); // eine Anzahlung
    const QString gemeldet("101 102 103 104 105 106 107 201 202 203 204 205 206 207 208 209");
    b.vergleiche({.name = "Check-in", .runde = kGesamt, .soll = {{Starter, gemeldet}, {Ausgefallen, "207"}}, .zeigt = zeigt(Stand::Meldungen), .geheim = {Plaetze}});
    const QString starterA("101 102 103 104 105 106 107 208"), starterB("201 202 203 204 205 206 207 209");
    b.vergleicheTurniere(QStringLiteral("Check-in"), {Teilbild{{Teil::Starter, starterA}, {Teil::Anzahl, "8"}, {Teil::Gericht, "A B C D E"}, {Teil::Plaetze, ""}},
                                                      Teilbild{{Teil::Starter, starterB}, {Teil::Anzahl, "8"}, {Teil::Gericht, "A B C D E"}, {Teil::Plaetze, ""}}}, false,
                         {{fuehrt, "Tablet Übersicht", "16", "wie MOD3-1, P3: Das führende Turnier zählt die Paare beider"}});
    // Soll: A 7 × 12,50 + (12,50 + 3,00) = 103,00; B 7 × 10,00 + (10,00 + 2,00) = 82,00, auch die fehlende 207 (Startgeld ist mit der Meldung fällig).
    // Bezahlt: A 12,50 + 15,50 + 5,00 = 33,00; B 10,00 + 12,00 = 22,00. Offen sind in A alle außer 101 und 208, in B alle außer 201 und 209.
    const auto startgeld = [&](const QString &wann) {
        b.vergleicheStartgeld(wann, {{"8", "6", "103,00", "33,00", "70,00"}, {"8", "6", "82,00", "22,00", "60,00"}, {"16", "12", "185,00", "55,00", "130,00"}},
                              {"45,00", "10,00", "0,00", "55,00"},
                              QStringLiteral("102=7,50 103=12,50 104=12,50 105=12,50 106=12,50 107=12,50 202=10,00 203=10,00 204=10,00 205=10,00 206=10,00 207=10,00"));
    };
    b.meldetZumPartner(partner, partner == kB ? 201 : 101, false);
    b.rundeNurNachFrage(partner);
    b.loeschenNenntPartner(partner, 8);
    startgeld(QStringLiteral("nach dem Check-in"));

    // --- Vorrunde ------------------------------------------------------------------------------------------
    // 15 Paare: 12 Kreuze je Wertungsrichter und Tanz (F I 6.5.1: 13 bis 24 Paare).
    const QString feld1("101-107 201-206 208 209"), starter1("101 102 103 104 105 106 107 201 202 203 204 205 206 208 209");
    b.weiter("Vorrunde anlegen");
    b.a()->losKnopf()->click();
    b.meldetZumPartner(partner, partner == kB ? 201 : 101, true);
    b.vergleiche({.name = "Vorrunde ausgelost", .runde = 0, .soll = {{Starter, starter1}, {Richter, "A B C D E"}, {Ausgefallen, ""}}, .zeigt = zeigt(Stand::Ausgelost), .geheim = ergebnis});
    b.weiter("Vorrunde: zur Wertung");
    b.klick(b.fenster(), "Digis einrichten");
    b.klick(b.fenster(), "PINs freigeben");
    // Auf den Zetteln hier: die drei Paare ohne Kreuz in LW, TG, WW, SF, QS. A, B, C werten auf dem Digi, D und E auf Papier.
    b.digi("A", kreuzeOhne(feld1, {"107 208 209", "107 206 208", "206 208 209", "105 206 208", "205 206 209"}));
    b.ausfall(206, 2, "Verletzung", "umgeknickt"); // tanzt ab dem Wiener Walzer nicht mehr
    b.digi("B", kreuzeOhne(feld1, {"107 205 208", "206 208 209", "107 206 208", "106 107 206", "206 208 209"}));
    b.digi("C", kreuzeOhne(feld1, {"206 208 209", "105 107 205", "107 206 208", "206 208 209", "204 206 208"}));
    b.papier("D", kreuzeOhne(feld1, {"105 107 208", "104 208 209", "106 205 206", "107 206 208", "204 206 208"}));
    b.papier("E", kreuzeOhne(feld1, {"105 106 209", "107 203 208", "206 208 209", "205 206 208", "103 206 208"}));
    // Summe = 25 Zettelfelder minus fehlende Kreuze: 103, 104, 203 je 1×, 204 2×, 106 3× (B D E), 105 4× (A C D E), 205 5× (A B C D E),
    // 107 10× (A2 B3 C2 D2 E1), 209 10× (A3 B2 C2 D1 E2), 206 18×, 208 20×. Probe: 25 × 12 Kreuze = 300 = 4·25 + 3·24 + 23 + 22 + 21 + 20 + 15 + 15 + 7 + 5.
    const QString summen1("101=25 102=25 103=24 104=24 105=21 106=22 107=15 201=25 202=25 203=24 204=23 205=20 206=7 208=5 209=15");
    b.vergleiche({.name = "Vorrunde gewertet", .runde = 0, .soll = {{Starter, starter1}, {Summen, summen1}, {Ausgefallen, "206"}, {Richter, "A B C D E"}},
                  .zeigt = zeigt(Stand::Gewertet), .geheim = ergebnis});
    b.weiter("Vorrunde auswerten");
    // 12 sollen weiter, 107 (A) und 209 (B) teilen Platz 12–13: beide weiter, also 13 (F I 6.5.4.3). 206 ist 14., 208 ist 15.
    const Bild soll1{{Starter, starter1}, {Summen, summen1}, {Richter, "A B C D E"}, {Weiter, "101 102 103 104 105 106 107 201 202 203 204 205 209"},
                     {Raus, "206 208"}, {Ausgefallen, "206"}, {Disqualifiziert, ""}, {Plaetze, "206=14 208=15"}};
    b.vergleiche({.name = "Vorrunde ausgewertet", .runde = 0, .soll = soll1, .zeigt = zeigt(Stand::Ausgewertet), .geheim = ergebnis});
    b.weiter("Zwischenrunde anlegen");
    b.vergleiche({.name = "Vorrunde entschieden", .runde = 0, .soll = soll1, .zeigt = zeigt(Stand::Entschieden)});

    // --- Korrektur nach angelegter Zwischenrunde: Zettel D im Tango, das Kreuz gehört 209 statt 107 ------------
    b.a()->losKnopf()->click();
    b.a()->zurueck();
    b.a()->zurueck();
    b.papier("D", kreuzeOhne(feld1, {"105 107 208", "104 107 208", "106 205 206", "107 206 208", "204 206 208"}));
    b.weiter("Vorrunde neu auswerten");
    b.weiter("Zwischenrunde neu anlegen", {"Nächste Runde"});
    // 107 hat 14, 209 hat 16 Kreuze: kein Gleichstand mehr, 12 weiter, 107 ist 13.
    const Bild soll1neu{{Starter, starter1}, {Richter, "A B C D E"}, {Weiter, "101 102 103 104 105 106 201 202 203 204 205 209"}, {Raus, "107 206 208"},
                        {Summen, "101=25 102=25 103=24 104=24 105=21 106=22 107=14 201=25 202=25 203=24 204=23 205=20 206=7 208=5 209=16"},
                        {Ausgefallen, "206"}, {Disqualifiziert, ""}, {Plaetze, "107=13 206=14 208=15"}};
    b.vergleiche({.name = "Vorrunde korrigiert", .runde = 0, .soll = soll1neu, .zeigt = zeigt(Stand::Entschieden)});

    // --- Zwischenrunde: 12 Paare, 6 Kreuze -----------------------------------------------------------------
    b.a()->losKnopf()->click();
    b.wechsleWertungsrichter("E", "F", "erkrankt", "Turnierleitung und Beisitz"); // D 8.2, D 6.2
    b.weiter("Zwischenrunde: zur Wertung");
    // Ab hier stehen auf den Zetteln die Paare mit Kreuz.
    b.digi("A", kreuze({"101 102 103 104 202 204", "101 102 104 106 201 204", "101 102 103 104 106 202", "101 102 103 201 202 205", "101 103 104 105 201 204"}));
    b.vergleiche({.name = "Zwischenrunde mit 12 Paaren und neuem Gericht", .runde = 1, .soll = {{Starter, soll1neu[Weiter]}, {Richter, "A B C D F"}, {Ausgefallen, ""}},
                  .zeigt = zeigt(Stand::Gewertet), .geheim = ergebnis});
    b.oeffneNeu(); // mitten in der Wertung
    startgeld(QStringLiteral("nach dem Öffnen"));
    b.digi("B", kreuze({"101 102 103 104 201 203", "101 102 103 106 201 202", "101 102 103 105 201 204", "101 102 103 104 106 201", "101 103 104 201 202 209"}));
    b.papier("C", kreuze({"102 103 104 201 202 203", "101 103 104 201 202 204", "101 102 104 201 202 204", "101 102 104 201 202 209", "101 102 104 201 202 203"}));
    b.papier("D", kreuze({"101 102 103 104 105 203", "101 102 103 105 201 205", "101 102 104 201 202 209", "101 102 103 201 202 203", "102 103 104 105 201 204"}));
    b.digi("F", kreuze({"101 102 103 201 202 204", "101 102 104 105 201 203", "101 102 103 104 105 205", "101 102 103 105 201 209", "101 102 103 105 201 205"}));
    b.ausfall(204, -1, "Disqualifikation", "Kleidung"); // ein Paar der neu nummerierten Liste; die Kreuze bleiben stehen
    b.weiter("Zwischenrunde auswerten");
    // Je Tanz (LW TG WW SF QS) gezählt: 101 4 5 5 5 4, 102 5 4 5 5 3, 103 5 3 3 4 4, 104 4 3 4 2 4, 105 1 2 2 1 3, 106 0 2 1 1 0,
    // 201 3 5 3 5 5, 202 3 2 3 3 2, 203 3 1 0 1 1, 204 2 2 2 0 2, 205 0 1 1 1 1, 209 0 0 1 2 1. Probe: 25 × 6 = 150.
    // 6 weiter; 105 ist 7. Die 8 Kreuze von 204 ergäben Platz 8; disqualifiziert heißt ohne Platz, und der 8. bleibt frei (C 19.1).
    // 203 ist 9., 106, 205 und 209 teilen 10–12.
    const Bild soll2{{Starter, soll1neu[Weiter]}, {Richter, "A B C D F"}, {Weiter, "101 102 103 104 201 202"}, {Raus, "105 106 203 204 205 209"},
                     {Summen, "101=23 102=22 103=19 104=17 105=9 106=4 201=21 202=13 203=6 204=8 205=4 209=4"},
                     {Ausgefallen, ""}, {Disqualifiziert, "204"}, {Plaetze, "105=7 106=10-12 203=9 205=10-12 209=10-12"}};
    b.vergleiche({.name = "Zwischenrunde ausgewertet", .runde = 1, .soll = soll2, .zeigt = zeigt(Stand::Ausgewertet), .geheim = ergebnis + QList{Disqualifiziert}});
    b.weiter("Endrunde anlegen");
    b.vergleiche({.name = "Zwischenrunde entschieden", .runde = 1, .soll = soll2, .zeigt = zeigt(Stand::Entschieden)});

    // --- Endrunde --------------------------------------------------------------------------------------------
    b.weiter("Endrunde: zur Wertung");
    // Plätze der Paare 101, 102, 103, 104, 201, 202 in LW, TG, WW, SF, QS.
    const QString feld3("101-104 201 202");
    b.digi("A", plaetze(feld3, {"123546", "124536", "123546", "123546", "124536"}));
    b.digi("B", plaetze(feld3, {"123546", "124536", "123456", "123546", "124536"}));
    b.digi("C", plaetze(feld3, {"123546", "124536", "124536", "123546", "124536"}));
    b.papier("D", plaetze(feld3, {"213546", "124536", "124536", "123546", "124536"}));
    b.digi("F", plaetze(feld3, {"123546", "124536", "125346", "123546", "124536"}));
    b.weiter("Endrunde auswerten");
    // Skating, Mehrheit 3 von 5 (Anhang 2). Alle Tänze: 101 1., 102 2., 202 6. LW, SF: 103 3., 201 4., 104 5. TG, QS: 201 3., 103 4., 104 5.
    // WW: 103 hat 3 3 4 4 5, 201 hat 4 5 3 3 4: je zwei Dreien, je vier „4 und besser“ mit Summe 14, je Summe 19: beide 3,5. 104 (5 4 5 5 3) ist 5.
    // Summen: 101 5, 102 10, 103 3+4+3,5+3+4, 201 4+3+3,5+4+3, 104 25, 202 30. Probe: 5 × 21 = 105.
    // Regel 10: 103 und 201 haben je zwei dritte Plätze (Summe 6). Regel 11: je 12 Dreien, 24-mal „4 und besser“ mit Summe 84, Summe 89.
    // Beide bleiben auf 3–4; nur um Platz 1 gibt es eine Stichrunde.
    const Bild soll3{{Starter, soll2[Weiter]}, {Richter, "A B C D F"}, {Summen, "101=5 102=10 103=17,5 104=25 201=17,5 202=30"}, {Ausgefallen, ""}, {Disqualifiziert, ""},
                     {Plaetze, "101=1 102=2 103=3-4 104=5 201=3-4 202=6"}};
    b.vergleiche({.name = "Endrunde ausgewertet", .runde = 2, .soll = soll3, .zeigt = zeigt(Stand::Endrunde), .geheim = ergebnis});
    // A-Klasse laut Gesamtergebnis (F I 7.1.10.2.1). B-Klasse neu durchnummeriert (7.1.10.2.2): Vor 202 liegt nur 201; die
    // disqualifizierte 204 lässt auch hier ihren Platz frei (C 19.1), 203 ist also 4.; 205 und 209 teilen 5–6, 206 ist 7.
    // Geschlagene Paare (C 16.2.2, F I 7.1.10.2.3, 7.1.10.2.4; Disqualifizierte zählen nicht): In A zählen nur die eigenen sieben. In B
    // zählen beide Klassen: hinter 201 (geteilt mit 103) liegen 104 202 105 203 106 205 209 107 206 208 = 10, hinter 202 davon 8 (ohne 104 und 202),
    // hinter 203 dann 106 205 209 107 206 208 = 6, hinter 205 und 209 je 3, hinter 206 nur 208.
    const Teilbild endstandA{{Teil::Starter, starterA}, {Teil::Anzahl, "8"}, {Teil::Fehlt, ""}, {Teil::Gericht, "A B C D F"},
                             {Teil::Plaetze, "101=1 102=2 103=3-4 104=5 105=7 106=10-12 107=13 208=15"}, {Teil::Endrunde, "101=1 102=2 103=3-4 104=5"}, {Teil::Treppe, "101=1 102=2 103=3-4"},
                             {Teil::Raus, "105=7 106=10-12"}, {Teil::Gestartet, "8"}, {Teil::Zuordnung, "nennt das andere Turnier"},
                             {Teil::Geschlagen, "101=7 102=6 103=5 104=4 105=3 106=2 107=1 208=0"}, {Teil::Bericht, "8 (davon 1 nachgemeldet), 0 abgemeldet; 8; 0 entschuldigt, 0 unentschuldigt; "}};
    const Teilbild endstandB{{Teil::Starter, starterB}, {Teil::Anzahl, "8"}, {Teil::Fehlt, "207"}, {Teil::Gericht, "A B C D F"},
                             {Teil::Plaetze, "201=1 202=2 203=4 205=5-6 206=7 209=5-6"}, {Teil::Endrunde, "201=1 202=2"}, {Teil::Treppe, "201=1 202=2"},
                             {Teil::Raus, "203=4 205=5-6 209=5-6"}, {Teil::Gestartet, "7"}, {Teil::Zuordnung, "nennt das andere Turnier"},
                             {Teil::Geschlagen, "201=10 202=8 203=6 205=3 206=1 209=3"},
                             {Teil::Bericht, "8 (davon 1 nachgemeldet), 0 abgemeldet; 7; 0 entschuldigt, 1 unentschuldigt; 206 Verletzung, 204 Disqualifikation"}};
    // Bekannte Abweichungen (Prüfrunde 3), noch nicht behoben:
    const QString alt("A B C D E"), alleRaus("105=7 106=10-12 203=9 205=10-12 209=10-12");
    const QList<Teilausnahme> bekannt{
        {fuehrt, "Tablet Übersicht", "16", "wie MOD3-1, P3: Das führende Turnier zählt die Paare beider"},
        {fuehrt, "Webseite Übersicht", "15", "MOD3-1, P3: „am Start“ zählt im führenden Turnier die Paare beider"},
        {fuehrt, "Druck Vorstellungsliste", "gemischte Liste", "MOD3-2, P3: Zu welchem Turnier ein Paar gehört, steht nicht dabei"},
        {partner, "Druck Vorstellungsliste", "Die Runde ist erst geplant und noch nicht angelegt.", "MT3-8, P3: Der Partner verweist nicht auf das führende Turnier"},
        {partner, "Druck Offizielle", alt, "MT3-3, P2: Der Wechsel E → F kommt im Partner nicht an"},
        {partner, "Tablet Besetzung", alt, "MT3-3, P2"},
        {partner, "Webseite Offizielle", alt, "MT3-3, P2"},
        {fuehrt, "Video Ausgeschiedene", alleRaus, "TV3-1: gemeinsame Plätze, als „gemeinsam“ bezeichnet und unter beiden Klassen"},
        {partner, "Video Ausgeschiedene", "", "TV3-1, P2: Bilder der Runden bleiben im Partner leer"},
    };
    b.vergleicheTurniere(QStringLiteral("Endrunde ausgewertet"), {endstandA, endstandB}, false, bekannt);

    // --- Siegerehrung, Abschluss, Meldung ----------------------------------------------------------------------
    b.weiter("zum Turnierende");
    const Bild ganz{{Starter, gemeldet}, {Ausgefallen, "207"}, {Disqualifiziert, "204"},
                    {Plaetze, "101=1 102=2 103=3-4 104=5 105=7 106=10-12 107=13 201=3-4 202=6 203=9 205=10-12 206=14 208=15 209=10-12"}};
    b.vergleiche({.name = "Siegerehrung steht bevor", .runde = kGesamt, .soll = ganz, .zeigt = {{Quelle::Druck, {Plaetze, Disqualifiziert}}, {Quelle::Tablet, {Plaetze}}},
                  .oeffentlich = {{Plaetze, "105=7 106=10-12 107=13 203=9 205=10-12 206=14 208=15 209=10-12"}}});
    b.unterlagen();
    b.sendeAnEsv(esv, kA, {});
    b.sendeAnEsv(esv, kB, {"Startnummer 204"});
    b.weiter("Turnier abschließen", {"Turnier abschließen"});
    b.vergleiche({.name = "abgeschlossen: Vorrunde", .runde = 0, .soll = soll1neu, .zeigt = ohneMonitor(zeigt(Stand::Entschieden))});
    b.vergleiche({.name = "abgeschlossen: Zwischenrunde", .runde = 1, .soll = soll2, .zeigt = ohneMonitor(zeigt(Stand::Entschieden))});
    b.vergleiche({.name = "abgeschlossen: Endrunde", .runde = 2, .soll = soll3, .zeigt = zeigt(Stand::EndrundeFertig)});
    b.vergleiche({.name = "abgeschlossen", .runde = kGesamt, .soll = ganz, .zeigt = ohneMonitor(zeigt(Stand::Endstand))}); // der Saalmonitor nennt die Plätze je Turnier
    b.vergleicheTurniere(QStringLiteral("abgeschlossen"), {endstandA, endstandB}, true, bekannt);
    b.oeffneNeu();
    b.vergleicheTurniere(QStringLiteral("abgeschlossen und neu geöffnet"), {endstandA, endstandB}, true, bekannt);
    startgeld(QStringLiteral("nach dem Abschluss"));
}
} // namespace

void ablaufDtvKombiniertTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    ablaufKombiniert(f, pruefe, kA);
    ablaufKombiniert(f, pruefe, kB);
}

} // namespace tz
