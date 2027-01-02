// Selbsttest-Schritt Check-in-Erweiterung (2026-12-20): Uhrzeit beim Paar,
// Wertungsrichter-Modus mit Ein-/Auschecken, Startbuch-Bereich mit und ohne
// Hinweis, zwei Scans hintereinander über simulierte Tastendrücke (wie ein
// Handscanner: Zeichen, dann Eingabetaste), unbekannter Code, Check-in-Liste
// mit Codes als PDF. Dialoge über die Ersatzfunktionen statt exec(). Mit
// Bildpfad: Bildschirmfotos (QWidget::grab) und das PDF neben das Bild.
#include "checkin.h"
#include "kern/startgeld.h"
#include "startgeld.h"
#include "demo.h"
#include "demoturnier.h"
#include "ordner.h"
#include "vorschau.h"
#include "druckoptionen.h"

#include "kern/ablauf.h"
#include "kern/ablaufdefinition.h"
#include "kern/ajs.h"
#include "kern/kombiniert.h"
#include "kern/rundenablauf.h"
#include "kern/testmodus.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "hauptfenster.h"
#include "uebersicht.h"
#include "seiten.h"
#include "starterbezeichnung.h"
#include "videoausgabe.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QGroupBox>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTimer>

#include <algorithm>
#include <functional>

namespace tz {

namespace {

// Tippt wie ein Handscanner: jedes Zeichen als Tastendruck, dann Eingabe.
void scanne(QLineEdit *feld, const QString &code)
{
    for (const QChar c : code) {
        QKeyEvent druck(QEvent::KeyPress, 0, Qt::NoModifier, QString(c));
        QCoreApplication::sendEvent(feld, &druck);
    }
    QKeyEvent eingabe(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QCoreApplication::sendEvent(feld, &eingabe);
    QApplication::processEvents();
}

QString zelle(const QTableWidget *t, int z, int s)
{
    const QTableWidgetItem *i = t->item(z, s);
    return i ? i->text() : QString();
}

// Befunde der Gruppe „Check-in, Startgeld“ (P2, Januar 2027), je Prüfung mit Kennung.
Veranstaltung kleineVeranstaltung(int paare)
{
    Veranstaltung v;
    v.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
    Turnier t;
    t.id = 1;
    t.titel = "Hgr. C Latein";
    t.taenze = {"SB", "CC"};
    t.startgeld = 1200;
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    v.turniere.push_back(t);
    for (int i = 1; i <= paare; ++i) {
        Starter s;
        s.id = i;
        s.partner = {"Max", "Muster" + std::to_string(i), {}, {}};
        s.partnerin = {"Erika", "Probe" + std::to_string(i), {}, {}};
        s.verein.name = "TSC Beispielstadt";
        v.starter.push_back(s);
        melde(v, v.turniere[0], i);
    }
    return v;
}

void p2Tests(const std::function<void(bool, const QString &)> &pruefe)
{
    const auto kasse = [](Veranstaltung &v) {
        return Zahlungsweg([&v](const Zahlung &z, QString *f) {
            const std::string e = bucheZahlung(v, z);
            if (f)
                *f = QString::fromStdString(e);
            return e.empty();
        });
    };
    { // R2-CH-3
        Veranstaltung v = kleineVeranstaltung(2);
        StartgeldBereich g(v, 1);
        g.setzeZahlungsweg(kasse(v));
        g.betragFeld()->setText(QStringLiteral("5,00"));
        g.buche();
        g.aktualisiereStand();
        g.aktualisiere();
        pruefe(g.buchungen()->currentRow() == 0 && g.zuruecknehmenKnopf()->isEnabled(),
               QStringLiteral("R2-CH-3: „Buchung zurücknehmen“ bleibt nach erneutem Aufbau frei"));
    }
    { // R2-KW-5
        Veranstaltung v = kleineVeranstaltung(1);
        StartgeldBereich g(v, 1);
        g.setzeZahlungsweg(kasse(v));
        g.betragFeld()->setText(QStringLiteral("12,00"));
        g.buche();
        int gefragt = 0;
        g.setzeRuecknahmefrage([&](Cent hoechstens) -> std::optional<std::pair<Cent, QString>> {
            if (++gefragt == 1)
                return std::nullopt; // abgebrochen
            return std::pair<Cent, QString>{hoechstens - 700, QStringLiteral("zu viel kassiert")};
        });
        g.zuruecknehmenKnopf()->click();
        const size_t nachAbbruch = v.zahlungen.size();
        g.zuruecknehmenKnopf()->click();
        pruefe(nachAbbruch == 1 && v.zahlungen.size() == 2 && v.zahlungen[1].betrag == -500 && v.zahlungen[1].vermerk == "zu viel kassiert",
               QStringLiteral("R2-KW-5: Rücknahme fragt nach Betrag und Grund, Teilerstattung als eigene Buchung"));
        g.buchungen()->setCurrentCell(0, 0);
        pruefe(g.zuruecknehmenKnopf()->isEnabled() && g.buchungen()->item(0, 4)->text() == QStringLiteral("teilweise erstattet")
                   && g.buchungen()->item(1, 4)->text() == QStringLiteral("Teilerstattung: zu viel kassiert"),
               QStringLiteral("R2-KW-5: Buchungsliste nennt Teilerstattung und Grund"));
    }
    { // R4-KW-2: am echten Fenster, die Auszahlung in anderer Zahlart als die Zahlung
        Veranstaltung v = kleineVeranstaltung(1);
        StartgeldBereich g(v, 1);
        g.setzeZahlungsweg(kasse(v));
        g.betragFeld()->setText(QStringLiteral("12,00"));
        g.zahlartWahl()->setCurrentIndex(g.zahlartWahl()->findData(static_cast<int>(Zahlart::Ueberweisung)));
        g.buche();
        int vorgabe = -1;
        QTimer::singleShot(0, &g, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d)
                return;
            if (auto *art = d->findChild<QComboBox *>()) {
                vorgabe = art->currentData().toInt();
                art->setCurrentIndex(art->findData(static_cast<int>(Zahlart::Bar)));
            }
            for (QLineEdit *x : d->findChildren<QLineEdit *>())
                if (x->text().isEmpty())
                    x->setText(QStringLiteral("Turnier abgesagt"));
            if (auto *b = d->findChild<QDialogButtonBox *>(); b && b->button(QDialogButtonBox::Ok))
                b->button(QDialogButtonBox::Ok)->click();
            if (d->isVisible()) // nicht angenommen: schließen, sonst wartet der Selbsttest endlos
                d->reject();
        });
        g.zuruecknehmenKnopf()->click();
        const StartgeldSumme s = berechneStartgeld(v).gesamt;
        pruefe(vorgabe == static_cast<int>(Zahlart::Ueberweisung) && v.zahlungen.size() == 2 && s.bar == -1200 && s.ueberweisung == 1200,
               QStringLiteral("R4-KW-2: Überweisung bar erstattet, die Zahlart der Auszahlung ist wählbar"));
    }
    { // R2-KW-10
        Veranstaltung v = kleineVeranstaltung(1);
        StartgeldStarterDialog d(v, 1, {}, false);
        auto *art = qobject_cast<QComboBox *>(d.meldungen()->cellWidget(0, 2));
        auto *feld = qobject_cast<QLineEdit *>(d.meldungen()->cellWidget(0, 3));
        const int abweichend = art->findData(static_cast<int>(Gebuehrart::Abweichend));
        art->setCurrentIndex(abweichend);
        emit art->activated(abweichend);
        const Cent ohneBetrag = startgeldDesStarters(v, 1).soll;
        const bool frei = feld->isEnabled();
        feld->setText(QStringLiteral("0"));
        emit feld->editingFinished();
        pruefe(ohneBetrag == 1200 && frei && startgeldDesStarters(v, 1).soll == 0,
               QStringLiteral("R2-KW-10: „abweichend“ gilt erst mit einem Betrag (%1)").arg(ohneBetrag));
    }
    { // R2-KW-8
        Veranstaltung v = kleineVeranstaltung(3);
        StartgeldFenster f(v, {});
        f.suche()->setText(QStringLiteral("Muster2"));
        pruefe(f.tabelle()->rowCount() == 1 && f.summe()->text().contains(QStringLiteral("Angezeigt: Soll 12,00")),
               QStringLiteral("R2-KW-8: Summe zur Suche (%1)").arg(f.summe()->text()));
        f.suche()->clear();
        pruefe(!f.summe()->text().contains(QStringLiteral("Angezeigt")), QStringLiteral("R2-KW-8: ohne Filter nur die Gesamtsumme"));
    }
    { // R2-WC-4
        Veranstaltung v = kleineVeranstaltung(1);
        v.starter[0].verein = {"", "", "AUT"};
        CheckinFenster c(v, [] {}, {});
        c.setzeBereich({"", 0});
        c.suche(QString());
        StartgeldFenster s(v, {});
        pruefe(c.treffer()->rowCount() == 1 && c.treffer()->item(0, 2)->text() == QStringLiteral("AUT")
                   && s.tabelle()->item(0, 2)->text() == QStringLiteral("AUT"),
               QStringLiteral("R2-WC-4: ohne Verein steht die Nation in der Spalte"));
    }
    { // R2-UX-8
        Veranstaltung v = kleineVeranstaltung(3);
        v.turniere[0].uhrzeit = "10:00";
        v.turniere.push_back(v.turniere[0]);
        v.turniere[1].id = 2;
        v.turniere[1].uhrzeit = "14:00";
        v.turniere[1].meldungen.clear();
        v.turniere[0].meldungen[0].anwesenheit = Anwesenheit::Anwesend;
        CheckinFenster c(v, [] {}, {});
        c.setzeBereich({"", -1});
        c.suche(QString());
        const int alle = c.treffer()->rowCount();
        c.nurOffene()->setChecked(true);
        const QString erstes = c.bereichWahl()->itemText(c.bereichWahl()->count() - 2), zweites = c.bereichWahl()->itemText(c.bereichWahl()->count() - 1);
        pruefe(alle == 3 && c.treffer()->rowCount() == 2, QStringLiteral("R2-UX-8: „Nur offene“ zeigt, wer noch fehlt"));
        pruefe(erstes.contains(QStringLiteral("10:00")) && zweites.contains(QStringLiteral("14:00")),
               QStringLiteral("R2-UX-8: gleichnamige Turniere mit Uhrzeit (%1 | %2)").arg(erstes, zweites));
    }
    { // R4-CH-1: Wen „Nur offene“ ausblendet, der ist nicht „nicht gemeldet“
        Veranstaltung v = kleineVeranstaltung(3);
        v.turniere[0].meldungen[0].anwesenheit = Anwesenheit::Anwesend;
        CheckinFenster c(v, [] {}, {});
        c.setzeBereich({"", -1});
        const auto hinweis = [&](const QString &suche) {
            c.suche(suche);
            QStringList l;
            for (const QLabel *x : c.findChildren<QLabel *>(QStringLiteral("warnung")))
                if (!x->isHidden() && (x->text().contains(QStringLiteral("Nichts gefunden")) || x->text().contains(QStringLiteral("„Nur offene“"))))
                    l << x->text();
            return l.join(QLatin1Char('|'));
        };
        const QString ohneFilter = hinweis(QStringLiteral("Muster1"));
        c.nurOffene()->setChecked(true);
        const QString eingecheckt = hinweis(QStringLiteral("Muster1")), teils = hinweis(QStringLiteral("Muster"));
        const int zeilen = c.treffer()->rowCount();
        const QString unbekannt = hinweis(QStringLiteral("Xylophon")), leer = hinweis({});
        pruefe(ohneFilter.isEmpty() && eingecheckt.contains(QStringLiteral("„Nur offene“")) && !eingecheckt.contains(QStringLiteral("Nichts gefunden"))
                   && zeilen == 2 && teils.contains(QStringLiteral("„Nur offene“")) && unbekannt.contains(QStringLiteral("Nichts gefunden")) && leer.isEmpty(),
               QStringLiteral("R4-CH-1: Suche nennt Treffer, die „Nur offene“ ausblendet (%1 | %2 | %3)").arg(eingecheckt, teils, unbekannt));
    }
    { // R2-CH-2
        Veranstaltung v = kleineVeranstaltung(2);
        v.turniere[0].turnierart = "Standard";
        v.turniere[0].startgruppe = "Hgr.";
        v.turniere.push_back(v.turniere[0]);
        v.turniere[1].id = 2;
        v.turniere[1].startgruppe = "Sen. I";
        v.turniere[1].meldungen.clear();
        PaarCheckinDialog d(v, {"", -1}, 1);
        QString gefragt;
        d.setzeRueckfrage([&](const QString &t) {
            gefragt = t;
            return false;
        });
        for (auto *b : d.findChildren<QPushButton *>())
            if (b->text() == QStringLiteral("&Nachmelden"))
                b->click();
        pruefe(gefragt.contains(QStringLiteral("Trotzdem nachmelden?")) && d.zeilen().size() == 1,
               QStringLiteral("R2-CH-2: fremde Startgruppe wird rückgefragt (%1)").arg(gefragt));
    }
    { // R2-CH-4
        Veranstaltung v = kleineVeranstaltung(2);
        v.turniere[0].meldungen.back().status = Meldestatus::Nachgemeldet;
        PaarCheckinDialog d(v, {"", -1}, 2);
        d.setzeRueckfrage([](const QString &) { return true; });
        d.ruecknahmeKnopf()->click();
        const bool vorgemerkt = d.tabelle()->item(0, 3)->text() == QStringLiteral("wird zurückgenommen") && v.turniere[0].meldungen.size() == 2;
        QString f;
        const bool ok = d.speichere(&f);
        pruefe(vorgemerkt && ok && v.turniere[0].meldungen.size() == 1,
               QStringLiteral("R2-CH-4: Nachmeldung am Check-in zurücknehmen, erst mit dem Speichern (%1)").arg(f));
    }
    { // CH3-2
        Veranstaltung v = kleineVeranstaltung(8);
        for (Meldung &m : v.turniere[0].meldungen)
            m.anwesenheit = Anwesenheit::Anwesend;
        legeErsteRundeAn(v.turniere[0], true, regelnDesTurniers(v, v.turniere[0]));
        PaarCheckinDialog d(v, {"", 0}, 3);
        auto *box = qobject_cast<QComboBox *>(d.tabelle()->cellWidget(0, 2));
        const int fehlt = box->findData(static_cast<int>(Anwesenheit::FehltEntschuldigt));
        box->setCurrentIndex(fehlt);
        emit box->activated(fehlt);
        pruefe(d.meldung()->text().contains(QStringLiteral("steht noch darin")),
               QStringLiteral("CH3-2: Hinweis bei Abmeldung nach angelegter erster Runde (%1)").arg(d.meldung()->text()));
    }
    { // R3-FL-2
        Veranstaltung v = kleineVeranstaltung(1);
        for (int i = 2; i <= 3; ++i) {
            v.turniere.push_back(v.turniere[0]);
            v.turniere.back().id = i;
        }
        PaarCheckinDialog d(v, {}, 1);
        d.setzeZahlungsweg(kasse(v), Kasse{QStringLiteral("Selbsttest"), {}});
        d.setFixedSize(680, 300);
        d.show();
        QApplication::processEvents();
        StartgeldBereich *g = d.startgeldBereich();
        g->betragFeld()->setText(QStringLiteral("abc"));
        g->buchenKnopf()->click();
        for (int i = 0; i < 3; ++i)
            QApplication::processEvents();
        const auto *rollen = d.findChild<QScrollArea *>();
        const QRect r(g->meldung()->mapTo(rollen->viewport(), QPoint()), g->meldung()->size());
        pruefe(!g->meldung()->text().isEmpty() && r.top() >= 0 && r.bottom() < rollen->viewport()->height(),
               QStringLiteral("R3-FL-2: Meldung der Kasse liegt im sichtbaren Ausschnitt (%1+%2 in %3, Dialog %4)")
                   .arg(r.top()).arg(r.height()).arg(rollen->viewport()->height())
                   .arg(QStringLiteral("%1, x %2+%3 in %4").arg(d.height()).arg(r.x()).arg(r.width()).arg(rollen->viewport()->width())));
    }
}

} // namespace

void checkinZusatzTest(const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe)
{
    Veranstaltung v = demoVeranstaltung();
    for (auto &t : v.turniere) {
        t.runden.clear();
        for (auto &m : t.meldungen) {
            m.anwesenheit = Anwesenheit::Offen;
            m.eingechecktUm.clear();
        }
    }
    v.wrCheckin.clear();
    const QDir bilder = bildPfad.isEmpty() ? QDir() : QFileInfo(bildPfad).dir();
    auto foto = [&](QWidget &w, const char *name) {
        if (bildPfad.isEmpty())
            return;
        QApplication::processEvents();
        const QString pfad = bilder.filePath(QString::fromLatin1(name));
        pruefe(w.grab().save(pfad), QStringLiteral("Bildschirmfoto %1").arg(pfad));
    };
    // Startbuch (erfunden): Paar 1 mit passender Klasse, Paar 2 mit anderer Klasse
    // und erfüllten Bedingungen laut Quelle; Paar 3 ohne Buchdaten.
    const std::string klasse = v.turniere.front().startklasse;
    const std::string art = v.turniere.front().turnierart;
    v.starter[0].startbuch = {{art, "Hauptgruppe", klasse, 40, 2, 200, 7, 3, "Startliste Verbandsportal", "2026-12-15"}};
    v.starter[1].startbuch = {{art, "Hauptgruppe", "D", 250, 9, 200, 7, 3, "Startliste Verbandsportal", "2026-12-15"}};

    int aenderungen = 0;
    CheckinFenster c(v, [&] { ++aenderungen; }, {});
    c.setzeUhr([] { return std::string("2026-12-19T09:42:00"); });
    c.resize(900, 600);
    c.setzeBereich({"", 0}); // erstes Turnier: Tag 19.12.2026 für die Wertungsrichter

    // 1. Paar einchecken, Uhrzeit sehen; Startbuch-Bereich mit/ohne Hinweis.
    QString startbuch1, startbuch3;
    bool sichtbar1 = false;
    c.setzeDialogErsatz([&](PaarCheckinDialog &d) {
        d.resize(700, 520);
        if (d.startbuchHinweis()) {
            sichtbar1 = !d.startbuchBereich()->isHidden();
            startbuch1 = d.startbuchHinweis()->text();
        }
        foto(d, "checkin-paar-ohne-hinweis.png");
        for (auto *b : d.findChildren<QPushButton *>())
            if (b->text().contains(QStringLiteral("Nur")) && b->text().contains(QStringLiteral("speichern"))) {
                b->click();
                return d.result() == QDialog::Accepted;
            }
        return false;
    });
    c.oeffnePaar(v.starter[0].id);
    const Meldung *m1 = meldungVon(v.turniere.front(), v.starter[0].id);
    pruefe(m1 && m1->anwesenheit == Anwesenheit::Anwesend && m1->eingechecktUm == "2026-12-19T09:42:00" && aenderungen == 1,
           QStringLiteral("Check-in+: Einchecken vermerkt die Uhrzeit"));
    pruefe(sichtbar1 && startbuch1.isEmpty(), QStringLiteral("Check-in+: Startbuch-Bereich ohne Hinweis im Normalfall"));
    c.suche(QString());
    bool seitInListe = false;
    for (int z = 0; z < c.treffer()->rowCount(); ++z)
        seitInListe = seitInListe || zelle(c.treffer(), z, 4).contains(QStringLiteral("anwesend 09:42"));
    pruefe(seitInListe, QStringLiteral("Check-in+: Trefferliste zeigt „anwesend 09:42“"));
    {
        // B25: „Einstellungen …“ als gewöhnlicher Knopf, nie durch die Eingabetaste ausgelöst;
        // Spalte „IDs“ nur mit Werten.
        QPushButton *ek = c.einstellungenKnopf();
        bool idsDa = false;
        for (int z = 0; z < c.treffer()->rowCount(); ++z)
            idsDa = idsDa || !zelle(c.treffer(), z, 3).trimmed().isEmpty();
        pruefe(ek && !ek->autoDefault() && !ek->isDefault() && !ek->isFlat()
                   && c.treffer()->isColumnHidden(3) == !idsDa,
               QStringLiteral("Check-in+: Knopf „Einstellungen …“ im Knopfstil ohne Eingabetaste; Spalte „IDs“ %1")
                   .arg(idsDa ? QStringLiteral("mit Werten sichtbar") : QStringLiteral("ohne Werte ausgeblendet")));
    }
    foto(c, "checkin-trefferliste-uhrzeit.png");

    // Paar-Dialog erneut: Uhrzeit je Meldung; Paar 2 mit Hinweisen, Paar 3 ohne Buchdaten.
    QString seitImDialog;
    c.setzeDialogErsatz([&](PaarCheckinDialog &d) {
        seitImDialog = zelle(d.tabelle(), 0, 3);
        return false;
    });
    c.oeffnePaar(v.starter[0].id);
    pruefe(seitImDialog == QStringLiteral("anwesend 09:42"), QStringLiteral("Check-in+: Paar-Dialog zeigt die Uhrzeit je Meldung"));
    c.setzeDialogErsatz([&](PaarCheckinDialog &d) {
        d.resize(700, 520);
        startbuch1 = d.startbuchHinweis()->text();
        foto(d, "checkin-paar-mit-hinweis.png");
        return false;
    });
    c.oeffnePaar(v.starter[1].id);
    pruefe(startbuch1.contains(QStringLiteral("weicht")), QStringLiteral("Check-in+: Startbuch-Hinweis bei abweichender Klasse"));
    c.setzeDialogErsatz([&](PaarCheckinDialog &d) {
        startbuch3 = d.startbuchHinweis()->text();
        return false;
    });
    c.oeffnePaar(v.starter[2].id);
    pruefe(startbuch3.contains(QStringLiteral("Startbuch vorlegen")), QStringLiteral("Check-in+: Hinweis ohne Buchdaten"));

    // 2. Wertungsrichter-Modus: einchecken, auschecken.
    c.setzeBereich({"2026-12-19", -1}); // der ganze Tag; mit einem Turnier zählt die Zahl nur dessen Wertungsrichter
    c.setzeWrModus(true);
    const int wrZeilen = c.treffer()->rowCount();
    const int wrId = wrZeilen ? c.treffer()->item(0, 0)->data(Qt::UserRole).toInt() : 0;
    pruefe(wrZeilen > 0 && c.zahl()->text().contains(QStringLiteral("0 von %1<").arg(wrZeilen)) && c.zahl()->text().contains(QStringLiteral("Wertungsrichter anwesend")),
           QStringLiteral("Check-in+: WR-Modus listet die eingesetzten WR des Tages (%1)").arg(c.zahl()->text()));
    c.setzeWrDialogErsatz([&](WrCheckinDialog &d) {
        foto(d, "checkin-wr-dialog.png");
        return d.einchecken();
    });
    c.oeffneWertungsrichter(wrId);
    pruefe(wrAnwesenheit(v, wrId, "2026-12-19") == WrAnwesenheit::Anwesend
               && c.zahl()->text().contains(QStringLiteral("1 von %1<").arg(wrZeilen))
               && zelle(c.treffer(), 0, 4) == QStringLiteral("anwesend 09:42"),
           QStringLiteral("Check-in+: WR eingecheckt mit Uhrzeit, Zusammenfassung „1 von %1“").arg(wrZeilen));
    foto(c, "checkin-wr-modus.png");
    c.suchfeld()->setText(QString::fromStdString(findeWertungsrichter(v, wrId)->kennung).toLower());
    pruefe(c.treffer()->rowCount() == 1, QStringLiteral("Check-in+: WR-Schnellsuche nach Kennbuchstabe"));
    c.suchfeld()->clear();
    c.setzeWrDialogErsatz([](WrCheckinDialog &d) { return d.auschecken(); });
    c.oeffneWertungsrichter(wrId);
    pruefe(wrAnwesenheit(v, wrId, "2026-12-19") == WrAnwesenheit::Abgemeldet,
           QStringLiteral("Check-in+: WR ausgecheckt (abgemeldet)"));

    // 3. Zwei Scans hintereinander, ohne Mausklick: Paar-Code, dann WR-Code.
    c.setzeWrModus(false);
    c.setzeBereich({"", 0});
    int paarDialoge = 0, wrDialoge = 0;
    c.setzeDialogErsatz([&](PaarCheckinDialog &d) {
        ++paarDialoge;
        d.alleAnwesend();
        return d.speichere();
    });
    c.setzeWrDialogErsatz([&](WrCheckinDialog &d) {
        ++wrDialoge;
        return d.einchecken();
    });
    scanne(c.suchfeld(), QString::fromStdString(checkincodeStarter(v, v.starter[2].id)));
    const bool feldLeer1 = c.suchfeld()->text().isEmpty();
    scanne(c.suchfeld(), QString::fromStdString(checkincodeWertungsrichter(v, wrId)));
    pruefe(paarDialoge == 1 && wrDialoge == 1 && feldLeer1 && c.suchfeld()->text().isEmpty()
               && meldungVon(v.turniere.front(), v.starter[2].id)->anwesenheit == Anwesenheit::Anwesend
               && wrAnwesenheit(v, wrId, "2026-12-19") == WrAnwesenheit::Anwesend,
           QStringLiteral("Check-in+: zwei Scans hintereinander öffnen je sofort den Dialog, Feld danach leer"));
    scanne(c.suchfeld(), QStringLiteral("TZ-S-99999"));
    pruefe(paarDialoge == 1 && c.stand()->text().startsWith(QStringLiteral("Unbekannter Code")),
           QStringLiteral("Check-in+: unbekannter Code öffnet nichts"));
    foto(c, "checkin-unbekannter-code.png");
    c.suchfeld()->clear();

    // 4. Check-in-Liste mit Codes als PDF.
    Druckauftrag auftrag;
    auftrag.liste = Liste::CheckinCodes;
    auftrag.turnierIndex = -1;
    const Dokument liste = erzeuge(v, auftrag);
    pruefe(liste.fehler.isEmpty() && !liste.freieSeiten.isEmpty(), QStringLiteral("Check-in+: Check-in-Liste mit Codes erzeugt"));
    if (!bildPfad.isEmpty())
        pruefe(speicherePdf(liste, bilder.filePath(QStringLiteral("checkin-codes.pdf"))) > 0,
               QStringLiteral("Check-in+: Check-in-Liste mit Codes als PDF"));

    // 5. Startgeld (2026-12-20): offener Betrag im Paar-Dialog, buchen,
    // zurücknehmen, Übersicht mit Filter „nur offene“.
    v.turniere.front().startgeld = 1200;
    int buchungen = 0;
    c.setzeZahlungsweg(
        [&](const Zahlung &z, QString *f) {
            const std::string e = bucheZahlung(v, z);
            if (f)
                *f = QString::fromStdString(e);
            buchungen += e.empty();
            return e.empty();
        },
        Kasse{QStringLiteral("Selbsttest"), QStringLiteral("kasse")});
    c.suche(QString());
    const int sp = 5; // Spalte „Startgeld offen“
    pruefe(!c.treffer()->isColumnHidden(sp), QStringLiteral("Startgeld: Spalte „Startgeld offen“ in der Trefferliste"));
    const int paar = v.starter[0].id;
    const Cent soll = startgeldDesStarters(v, paar).soll;
    QString standVorher, standNachher;
    bool zurueck = false;
    // Belege gehen nur in die Vorschau: hier abfangen statt Fenster.
    QList<Dokument> belege;
    const auto vorschauVorher = vorschauAbfangen();
    vorschauAbfangen() = [&](const QList<Dokument> &d) { belege << d; };
    bool quittungVorBuchung = true;
    c.setzeDialogErsatz([&](PaarCheckinDialog &d) {
        StartgeldBereich *g = d.startgeldBereich();
        standVorher = g->stand()->text();
        quittungVorBuchung = g->quittungKnopf()->isEnabled();
        g->betragFeld()->setText(QStringLiteral("0"));
        g->buchenKnopf()->click();
        const bool fehlerRot = !g->meldung()->text().isEmpty() && g->meldung()->objectName() == QStringLiteral("warnung");
        g->betragFeld()->setText(QStringLiteral("5,00"));
        g->buchenKnopf()->click();
        standNachher = g->stand()->text();
        pruefe(fehlerRot && g->meldung()->text().endsWith(QStringLiteral("gebucht.")) && g->meldung()->objectName() == QStringLiteral("erfolg"),
               QStringLiteral("Startgeld: „… gebucht.“ als Erfolg, nur Fehler rot"));
        const size_t einmal = v.zahlungen.size();
        g->betragFeld()->clear();
        g->buchenKnopf()->click(); // Doppelklick: Das Feld ist nach dem Buchen leer
        pruefe(v.zahlungen.size() == einmal && g->meldung()->text().contains(QStringLiteral("schon gebucht")),
               QStringLiteral("Startgeld: Zweiter Klick nach dem Buchen sagt, dass schon gebucht ist (%1)").arg(g->meldung()->text()));
        if (g->quittungKnopf()->isEnabled())
            g->quittungKnopf()->click();
        foto(d, "checkin-startgeld.png");
        zurueck = g->nimmZurueck(v.zahlungen.front().kennung);
        g->betragFeld()->setText(QString::fromStdString(betragText(soll)));
        g->buchenKnopf()->click();
        return false; // Abbrechen: Buchungen bleiben (Geld ist geflossen)
    });
    c.oeffnePaar(paar);
    pruefe(soll > 0 && standVorher.contains(QString::fromStdString(betragText(soll))) && standNachher.contains(QStringLiteral("bezahlt 5,00")),
           QStringLiteral("Startgeld: Paar-Dialog zeigt Soll/offen und bucht „bezahlt“ (%1)").arg(standNachher));
    pruefe(zurueck && buchungen == 3 && v.zahlungen.size() == 3 && istZurueckgenommen(v, v.zahlungen.front().kennung)
               && startgeldDesStarters(v, paar).offen == 0 && v.zahlungen.front().rechner == "Selbsttest",
           QStringLiteral("Startgeld: Rücknahme als Gegenbuchung, danach voll bezahlt, auch nach Abbrechen"));
    pruefe(!quittungVorBuchung && belege.size() == 1 && belege.front().kennung == QStringLiteral("startgeld-quittung")
               && belege.front().fehler.isEmpty(),
           QStringLiteral("Startgeld: Knopf „Quittung“ erst nach dem Buchen, öffnet die Vorschau"));
    if (StartgeldFenster *u = c.oeffneStartgeld()) {
        belege.clear();
        const bool q = u->zeigeQuittung(paar);
        u->abrechnungKnopf()->click();
        pruefe(q && belege.size() == 2 && belege[1].kennung == QStringLiteral("startgeld-abrechnung")
                   && belege[0].abschnitte.size() >= 4,
               QStringLiteral("Startgeld: Übersicht öffnet Quittung und Abrechnung in der Vorschau"));
        if (!bildPfad.isEmpty() && belege.size() == 2) {
            speicherePdf(belege[0], bilder.filePath(QStringLiteral("startgeld-quittung.pdf")));
            speicherePdf(belege[1], bilder.filePath(QStringLiteral("startgeld-abrechnung.pdf")));
        }
        const int alle = u->tabelle()->rowCount();
        u->nurOffene()->setChecked(true);
        const int offen = u->tabelle()->rowCount();
        pruefe(alle > 0 && offen == alle - 1 && u->summe()->text().contains(QStringLiteral("Kasse: bar")),
               QStringLiteral("Startgeld: Übersicht mit Filter „nur offene“ (%1 von %2)").arg(offen).arg(alle));
        foto(*u, "startgeld-uebersicht.png");
        u->close();
    } else {
        pruefe(false, QStringLiteral("Startgeld: Übersicht öffnet nicht"));
    }
    { // Gemeinsam getanzt: Zeile und Betrag vom Ursprungsturnier, geändert wird die Meldung im führenden (Befund KW3-2).
        Veranstaltung k;
        for (int i = 1; i <= 2; ++i) {
            k.starter.push_back({});
            k.starter.back().id = i;
            Turnier t;
            t.id = i;
            t.turnierform = "OT";
            t.wettbewerbsart = "Einzel";
            t.turnierart = "Standard";
            t.startgruppe = "Hauptgruppe";
            t.startklasse = i == 1 ? "A" : "S";
            t.startgeld = i == 1 ? 1500 : 2000;
            k.turniere.push_back(t);
            melde(k, k.turniere.back(), i).startnummer = i;
        }
        const bool kombiniert = kombiniere(k, 1, 2, "Test", "").empty();
        StartgeldStarterDialog d(k, 2, {}, false);
        const QString vorher = d.meldungen()->item(0, 4)->text();
        const bool gesetzt = d.setzeGebuehr(0, Gebuehrart::Abweichend, 800);
        pruefe(kombiniert && vorher.startsWith(QStringLiteral("20,00")) && gesetzt && startgeldDesStarters(k, 2).soll == 800
                   && k.turniere[0].meldungen.back().gebuehr.betrag == 800,
               QStringLiteral("Startgeld: im kombinierten Turnier gilt das Ursprungsturnier, die Gebühr lässt sich ändern (%1)").arg(vorher));
        const auto summe = [&k] { return StartgeldFenster(k, {}).summe()->text(); };
        const QString mit = summe();
        k.turniere[1].startgeld = 0; // Gegenprüfung N2: Die Übersicht sagt, warum die Paare des Partners nichts schulden.
        const QString ohne = summe();
        pruefe(!mit.contains(QStringLiteral("Gemeinsam getanzt")) && ohne.contains(QStringLiteral("Gemeinsam getanzt, aber nur für")),
               QStringLiteral("Startgeld: Übersicht meldet ein kombiniertes Turnier ohne Startgeld (%1)").arg(ohne));
    }
    // Abbau bei offenem Fenster: Das Betragsfeld gibt erst dabei den Fokus ab.
    {
        const std::vector<Turnier> turniereVorher = v.turniere;
        int geaendert = 0;
        auto *offen = new StartgeldStarterDialog(v, paar, [&] { ++geaendert; }, false);
        offen->show();
        offen->activateWindow();
        const bool gesetzt = offen->setzeGebuehr(0, Gebuehrart::Abweichend, 300);
        QApplication::processEvents();
        auto *feld = qobject_cast<QLineEdit *>(offen->meldungen()->cellWidget(0, 3));
        const int davor = geaendert;
        bool zuSpaet = false, fokus = false;
        if (feld) {
            feld->setFocus();
            fokus = feld->hasFocus();
            feld->selectAll();
            QKeyEvent taste(QEvent::KeyPress, Qt::Key_7, Qt::NoModifier, QStringLiteral("7"));
            QApplication::sendEvent(feld, &taste);
            QObject::connect(feld, &QLineEdit::editingFinished, feld,
                             [&] { zuSpaet = !qobject_cast<StartgeldStarterDialog *>(feld->window()); });
        }
        delete offen;
        pruefe(gesetzt && fokus && geaendert == davor + 1 && !zuSpaet,
               QStringLiteral("Startgeld: Abbau bei offenem Fenster, Betrag noch übernommen"));
        v.turniere = turniereVorher;
    }
    // Eingabetaste im Betragsfeld bucht, schließt den Dialog aber nicht
    // (sonst „Speichern und Startnummer drucken“ über den Standardknopf).
    bool offenNachEingabe = false;
    const std::size_t vorher = v.zahlungen.size();
    c.setzeDialogErsatz([&](PaarCheckinDialog &d) {
        d.show();
        StartgeldBereich *g = d.startgeldBereich();
        g->betragFeld()->setFocus();
        g->betragFeld()->setText(QStringLiteral("3"));
        QKeyEvent druck(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QApplication::sendEvent(g->betragFeld(), &druck);
        QKeyEvent los(QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier);
        QApplication::sendEvent(g->betragFeld(), &los);
        QApplication::processEvents();
        offenNachEingabe = d.isVisible() && d.result() != QDialog::Accepted;
        d.hide();
        return false;
    });
    c.oeffnePaar(v.starter[1].id);
    pruefe(offenNachEingabe && v.zahlungen.size() == vorher + 1 && v.zahlungen.back().betrag == 300,
           QStringLiteral("Startgeld: Eingabetaste im Betragsfeld bucht und lässt den Dialog offen"));
    // Prüfrunde 2026-12-31, R2-KW-1 und R2-KW-2: zweites Enter nach einer Teilzahlung, zwei Kassen am selben Paar.
    {
        const std::vector<Zahlung> zahlungenVorher = v.zahlungen;
        const std::vector<Turnier> turniereVorher = v.turniere;
        const int wen = v.starter[1].id;
        std::erase_if(v.zahlungen, [wen](const Zahlung &z) { return z.starterId == wen; });
        Turnier *mit = nullptr;
        for (Turnier &t : v.turniere)
            if (Meldung *m = meldungVon(t, wen)) {
                m->gebuehr = mit ? Meldungsgebuehr{Gebuehrart::Befreit, 0} : Meldungsgebuehr{Gebuehrart::Abweichend, 2250};
                m->status = Meldestatus::Regulaer;
                mit = &t;
            }
        const auto bezahlt = [&] { return startgeldDesStarters(v, wen).bezahlt; };
        const auto enter = [](StartgeldBereich &g) {
            QKeyEvent taste(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
            QApplication::sendEvent(g.betragFeld(), &taste);
        };
        const auto tippe = [](StartgeldBereich &g, const QString &text) {
            g.betragFeld()->selectAll();
            for (const QChar z : text) {
                QKeyEvent taste(QEvent::KeyPress, 0, Qt::NoModifier, QString(z));
                QApplication::sendEvent(g.betragFeld(), &taste);
            }
        };
        StartgeldBereich a(v, wen), b(v, wen);
        QStringList fragen;
        bool ja = false;
        for (StartgeldBereich *g : {&a, &b}) {
            g->setzeZahlungsweg([&](const Zahlung &z, QString *) {
                const bool ok = bucheZahlung(v, z).empty();
                a.aktualisiereStand(); // wie Hauptfenster::bearbeitet noch während des Buchens
                b.aktualisiereStand();
                return ok;
            });
            g->setzeRueckfrage([&](const QString &t) { fragen << t; return ja; });
        }
        const QString voll = b.betragFeld()->text();
        tippe(a, QStringLiteral("10"));
        enter(a);
        const bool leer = a.betragFeld()->text().isEmpty();
        enter(a);
        a.buchenKnopf()->click();
        a.aktualisiereStand(); // der nachgezogene Stand belegt es auch nicht wieder vor
        enter(a);
        pruefe(leer && bezahlt() == 1000 && a.betragFeld()->text().isEmpty() && fragen.isEmpty(),
               QStringLiteral("Startgeld: zweites Enter nach einer Teilzahlung bucht den Rest nicht (%1)").arg(bezahlt()));
        // Kasse B hat nichts eingetragen: Ihr Feld folgt dem offenen Betrag, und es steht dabei.
        const bool folgt = voll == QStringLiteral("22,50") && b.betragFeld()->text() == QStringLiteral("12,50")
                           && b.meldung()->text().contains(QStringLiteral("12,50")) && b.meldung()->text().contains(QStringLiteral("22,50"));
        tippe(a, QStringLiteral("12,5"));
        enter(a);
        const bool nichts = b.betragFeld()->text().isEmpty();
        enter(b);
        b.buchenKnopf()->click();
        pruefe(folgt && nichts && bezahlt() == 2250 && fragen.isEmpty(),
               QStringLiteral("Startgeld: zweite Kasse bietet Bezahltes nicht mehr an (%1, %2)").arg(b.meldung()->text()).arg(bezahlt()));
        // Eingetragenes bleibt stehen; mehr als offen geht nur nach der Rückfrage.
        v.zahlungen.clear();
        a.aktualisiere();
        b.aktualisiere();
        tippe(b, QStringLiteral("22,50"));
        enter(a);
        const bool bleibt = b.betragFeld()->text() == QStringLiteral("22,50") && b.meldung()->text().contains(QStringLiteral("bleibt stehen"));
        enter(b);
        const bool nein = fragen.size() == 1 && bezahlt() == 2250 && b.betragFeld()->text() == QStringLiteral("22,50");
        ja = true;
        enter(b);
        pruefe(bleibt && nein && fragen.size() == 2 && bezahlt() == 4500 && startgeldDesStarters(v, wen).ueberzahlt == 2250,
               QStringLiteral("Startgeld: über den offenen Betrag hinaus nur nach Rückfrage (%1)").arg(fragen.value(0)));
        // Arbeitsplatz: Bucht der Hauptrechner im selben Augenblick selbst, steht es bei der Bestätigung.
        v.zahlungen.clear();
        StartgeldBereich n(v, wen);
        std::optional<Zahlung> unterwegs;
        n.setzeUeberNetz(true);
        n.setzeZahlungsweg([&](const Zahlung &z, QString *) { unterwegs = z; return true; });
        enter(n);
        const bool wartet = n.wartet() && unterwegs;
        bucheZahlung(v, neueZahlung(wen, 2250, Zahlart::Bar, {}));
        n.aktualisiereStand();
        const bool leerBeimWarten = n.betragFeld()->text().isEmpty() && n.wartet();
        if (unterwegs)
            bucheZahlung(v, *unterwegs);
        n.aktualisiereStand();
        const bool gewarnt = n.meldung()->text().contains(QStringLiteral("überzahlt")) && n.meldung()->objectName() == QStringLiteral("warnung");
        v.zahlungen.clear();
        n.aktualisiere();
        enter(n);
        if (unterwegs)
            bucheZahlung(v, *unterwegs);
        n.aktualisiereStand();
        pruefe(wartet && leerBeimWarten && gewarnt && !n.wartet() && n.betragFeld()->text().isEmpty()
                   && n.meldung()->text() == QStringLiteral("Vom Hauptrechner gebucht."),
               QStringLiteral("Startgeld am Arbeitsplatz: gleichzeitig kassiert wird gemeldet, sonst nur die Bestätigung"));
        // Gegenprüfung zu R2-KW-1: abgelehnt → der eingegebene Betrag steht wieder da, nicht der ganze offene;
        // unbestätigt → leer, denn er kann gebucht sein.
        v.zahlungen.clear();
        n.aktualisiere();
        tippe(n, QStringLiteral("10"));
        enter(n);
        n.zahlungAbgelehnt(unterwegs->kennung, QStringLiteral("Probe"));
        const bool wieder = !n.wartet() && n.betragFeld()->text() == QStringLiteral("10") && n.meldung()->text().contains(QStringLiteral("Nicht gebucht"));
        n.aktualisiereStand();
        const bool bleibtStehen = n.betragFeld()->text() == QStringLiteral("10");
        enter(n);
        const Zahlung offeneZahlung = *unterwegs;
        n.zahlungAbgelehnt(offeneZahlung.kennung, QStringLiteral("Probe"), true);
        const bool leerOffen = n.betragFeld()->text().isEmpty() && n.meldung()->text() == QStringLiteral("Probe");
        enter(n);
        bucheZahlung(v, offeneZahlung); // war doch angekommen
        n.aktualisiereStand();
        pruefe(wieder && bleibtStehen && leerOffen && unterwegs->kennung == offeneZahlung.kennung && n.betragFeld()->text().isEmpty(),
               QStringLiteral("Startgeld am Arbeitsplatz: abgelehnt steht der eingegebene Betrag wieder da, unbestätigt bleibt das Feld leer"));
        // Gegenprüfung: Sinkt inzwischen nur die Gebühr, hat niemand sonst kassiert.
        v.zahlungen.clear();
        n.aktualisiere();
        enter(n);
        const auto gebuehr = [&](Cent c) {
            for (Turnier &t : v.turniere)
                if (Meldung *m = meldungVon(t, wen); m && m->gebuehr.art == Gebuehrart::Abweichend)
                    m->gebuehr.betrag = c;
        };
        gebuehr(2000);
        bucheZahlung(v, *unterwegs);
        n.aktualisiereStand();
        pruefe(startgeldDesStarters(v, wen).ueberzahlt == 250 && n.meldung()->text() == QStringLiteral("Vom Hauptrechner gebucht."),
               QStringLiteral("Startgeld am Arbeitsplatz: gesunkene Gebühr ist keine zweite Kasse (%1)").arg(n.meldung()->text()));
        gebuehr(2250);
        // Aus der Übersicht geöffnetes Paar: Auch dort kommt der neue Stand an.
        v.zahlungen.clear();
        StartgeldFenster *offen = nullptr;
        StartgeldFenster u(v, [&offen] {
            if (offen)
                offen->aktualisiere(); // wie über Hauptfenster::bearbeitet
        });
        offen = &u;
        QString feld;
        bool eigeneStill = false, restBleibtWeg = false;
        u.setzeDialogErsatz([&](StartgeldStarterDialog &d) {
            const StartgeldStarter s = startgeldDesStarters(v, wen);
            for (int i = 0; i < static_cast<int>(s.meldungen.size()); ++i)
                if (s.meldungen[static_cast<std::size_t>(i)].soll == 2250) {
                    d.setzeGebuehr(i, Gebuehrart::Abweichend, 3000);
                    eigeneStill = d.kasse()->betragFeld()->text() == QStringLiteral("30,00") && d.kasse()->meldung()->text().isEmpty();
                    d.setzeGebuehr(i, Gebuehrart::Abweichend, 2250);
                    // Gegenprüfung: Das Gebührenfeld meldet sich auch beim bloßen Verlassen.
                    d.kasse()->setzeZahlungsweg([&](const Zahlung &z, QString *) { return bucheZahlung(v, z).empty(); });
                    tippe(*d.kasse(), QStringLiteral("5"));
                    enter(*d.kasse());
                    d.setzeGebuehr(i, Gebuehrart::Abweichend, 2250);
                    enter(*d.kasse());
                    restBleibtWeg = d.kasse()->betragFeld()->text().isEmpty() && bezahlt() == 500;
                    v.zahlungen.clear();
                    d.kasse()->aktualisiere();
                }
            bucheZahlung(v, neueZahlung(wen, 1000, Zahlart::Bar, {}));
            u.aktualisiere();
            feld = d.kasse()->betragFeld()->text();
        });
        u.oeffneStarter(wen);
        pruefe(eigeneStill, QStringLiteral("Startgeld: eigene Änderung der Gebühr gilt nicht als Änderung von außen"));
        pruefe(restBleibtWeg, QStringLiteral("Startgeld: unverändertes Gebührenfeld bietet nach einer Teilzahlung den Rest nicht wieder an"));
        pruefe(feld == QStringLiteral("12,50"), QStringLiteral("Startgeld: Kasse aus der Übersicht folgt dem Stand (%1)").arg(feld));
        v.zahlungen = zahlungenVorher;
        v.turniere = turniereVorher;
    }
    // Befund CH3-1 vom 1.1.2027: Zweitägig, das Paar tanzt an beiden Tagen.
    {
        Veranstaltung w = demoVeranstaltung();
        w.turniere.resize(1);
        w.turniere.front().runden.clear();
        w.turniere.front().ablauf = {};
        w.turniere.front().datum = "2026-12-19";
        for (Meldung &m : w.turniere.front().meldungen)
            m.anwesenheit = Anwesenheit::Offen;
        w.turniere.push_back(w.turniere.front());
        w.turniere.back().id = naechsteId(w.turniere);
        w.turniere.back().datum = "2026-12-20";
        const int wen = w.turniere.front().meldungen.front().starterId;
        const auto vorbelegt = [&](const Checkinbereich &b, const char *uhr, QString *meldung = nullptr) {
            PaarCheckinDialog d(w, b, wen, nullptr, [uhr] { return std::string(uhr); });
            if (meldung)
                *meldung = d.meldung()->text();
            QString l;
            for (const Checkinzeile &z : d.zeilen())
                l += QStringLiteral("%1%2 ").arg(z.turnier).arg(z.anwesenheit == Anwesenheit::Anwesend ? QLatin1Char('+') : QLatin1Char('-'));
            return l.trimmed();
        };
        QString meldung, ohne;
        const QStringList ist{vorbelegt({}, "2026-12-19T08:00:00", &meldung), vorbelegt({}, "2026-12-20T00:30:00"), vorbelegt({}, "2026-12-18T18:00:00"),
                              vorbelegt({"2026-12-20", -1}, "2026-12-19T18:00:00", &ohne)};
        pruefe(ist == QStringList{QStringLiteral("0+ 1-"), QStringLiteral("0+ 1-"), QStringLiteral("0- 1-"), QStringLiteral("1+")}
                   && meldung.contains(QStringLiteral("Nicht heute")) && !ohne.contains(QStringLiteral("Nicht heute")),
               QStringLiteral("Check-in: „anwesend“ vorbelegt nur für heute oder den gewählten Tag (%1)").arg(ist.join(QStringLiteral(" | "))));

        Hauptfenster hf;
        hf.setzeVeranstaltung(w);
        hf.setzeHeute(QDate(2026, 12, 19));
        emit hf.uebersichtSeite()->checkinGewuenscht({}); // Kachel „Anwesenheit“, wie das Menü
        const QString erster = hf.checkinFenster() ? hf.checkinFenster()->bereichWahl()->currentText() : QString();
        if (hf.checkinFenster())
            hf.checkinFenster()->reject();
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        // Wie am Arbeitsplatz im Netz eingebettet: folgt über Nacht dem Tag, außer dort ist etwas anderes gewählt.
        QWidget platz;
        CheckinFenster *e = hf.bettCheckinEin(&platz);
        const auto tag = [&] { return e ? e->bereich().tag : std::string("?"); };
        const std::string morgens = tag();
        hf.setzeHeute(QDate(2026, 12, 20));
        hf.zieheCheckintagNach();
        const std::string naechster = tag();
        if (e)
            e->setzeBereich({});
        hf.setzeHeute(QDate(2026, 12, 19));
        hf.zieheCheckintagNach();
        pruefe(erster.startsWith(QStringLiteral("Tag ")) && morgens == "2026-12-19" && naechster == "2026-12-20" && tag().empty(),
               QStringLiteral("Check-in: steht am ersten Morgen auf heute, auch am Arbeitsplatz (%1, %2, %3, %4)")
                   .arg(erster, QString::fromStdString(morgens), QString::fromStdString(naechster), QString::fromStdString(tag())));
        delete e;
    }
    // Arbeitsplatz, der Hauptrechner nimmt gerade nichts an: Der Grund steht da, die Eingaben bleiben stehen.
    {
        PaarCheckinDialog d(v, {"", -1}, v.starter[1].id);
        const auto ablehnen = [](QString *f) {
            *f = QStringLiteral("Warten auf Verbindung");
            return false;
        };
        d.setzeZahlungsweg([&](const Zahlung &, QString *f) { return ablehnen(f); }, Kasse{QStringLiteral("Selbsttest"), QStringLiteral("kasse")}, true);
        d.setzeCheckinweg([&](const Checkinbuchung &, QString *f) { return ablehnen(f); });
        StartgeldBereich *g = d.startgeldBereich();
        g->betragFeld()->setText(QStringLiteral("7,50"));
        g->buchenKnopf()->click();
        const bool geld = g->meldung()->text() == QStringLiteral("Warten auf Verbindung") && g->betragFeld()->text() == QStringLiteral("7,50") && g->buchenKnopf()->isEnabled();
        const Anwesenheit neu = d.zeilen().front().anwesenheit == Anwesenheit::FehltUnentschuldigt ? Anwesenheit::Anwesend : Anwesenheit::FehltUnentschuldigt;
        d.setzeZustand(0, neu);
        d.schliesseAb(false);
        const bool checkin = d.meldung()->text() == QStringLiteral("Warten auf Verbindung") && d.result() != QDialog::Accepted && d.zeilen().front().anwesenheit == neu
                             && d.tabelle()->isEnabled() && !d.warten()->wartet();
        pruefe(geld && checkin, QStringLiteral("Check-in-Platz: abgelehnte Buchung nennt den Grund, Betrag und Auswahl bleiben stehen (%1, %2)").arg(geld).arg(checkin));
    }
    // Startnummern aus dem Check-in in der gespeicherten Drucksprache.
    const DruckSprache spracheVorher = druckSprache();
    setzeDruckSprache(DruckSprache::Englisch);
    QList<Dokument> nummern;
    c.setzeDialogErsatz([&](PaarCheckinDialog &d) {
        nummern = d.startnummernDokumente();
        return false;
    });
    c.oeffnePaar(v.starter[2].id);
    setzeDruckSprache(spracheVorher);
    pruefe(!nummern.isEmpty() && std::all_of(nummern.begin(), nummern.end(),
                                             [](const Dokument &d) { return d.sprache == DruckSprache::Englisch; }),
           QStringLiteral("Check-in: Startnummern in der gespeicherten Drucksprache (%1 Dokumente)").arg(nummern.size()));
    // Gesperrtes Paar: deutlich, ohne Grund, kein Vorschlag „anwesend“.
    {
        const int id = v.starter[2].id;
        v.starter[2].gesperrt = true;
        for (Turnier &t : v.turniere) // oben schon eingecheckt
            for (Meldung &m : t.meldungen)
                if (m.starterId == id)
                    m.anwesenheit = Anwesenheit::Offen;
        bool band = false, offen = false, vorgabe = false;
        c.setzeDialogErsatz([&](PaarCheckinDialog &d) {
            band = !d.sperrhinweis()->isHidden();
            offen = d.zeilen().empty() || d.zeilen().front().anwesenheit == Anwesenheit::Offen;
            for (auto *b : d.findChildren<QPushButton *>())
                vorgabe = vorgabe || (b->isDefault() && !b->text().contains(QStringLiteral("peichern")));
            foto(d, "checkin-gesperrt.png");
            return false;
        });
        c.oeffnePaar(id);
        c.suche(QString());
        bool liste = false; // vorn, damit eine schmale Spalte es nicht kürzt
        for (int z = 0; z < c.treffer()->rowCount(); ++z)
            liste = liste || zelle(c.treffer(), z, 1).startsWith(QStringLiteral("(gesperrt) "));
        pruefe(band && offen && vorgabe && liste,
               QStringLiteral("Check-in: gesperrtes Paar mit Hinweis, ohne Vorschlag „anwesend“ (%1/%2/%3/%4)").arg(band).arg(offen).arg(vorgabe).arg(liste));
        v.starter[2].gesperrt = false;
    }
    // Nichts gefunden: Der Hinweis nennt den nächsten Schritt.
    c.suche(QStringLiteral("Gibtesnicht"));
    const bool leer = !c.leerhinweis()->isHidden() && c.treffer()->rowCount() == 0;
    c.suche(QString());
    pruefe(leer && c.leerhinweis()->isHidden(), QStringLiteral("Check-in: Suche ohne Treffer sagt, wie es weitergeht"));
    // Anlass: Prüfrunde 2026-12-31, CH-2. Ein ähnlicher Name steht zur Wahl, geöffnet wird er nie von selbst.
    {
        Starter &s = v.starter[2];
        const std::string vorher = s.partner.nachname;
        s.partner.nachname = "Zwirnmacher";
        int geoeffnet = 0;
        c.setzeDialogErsatz([&](PaarCheckinDialog &) { ++geoeffnet; return false; });
        c.show();
        c.suchfeld()->clear();
        scanne(c.suchfeld(), QStringLiteral("Zwirnmacer"));
        const bool gezeigt = c.treffer()->rowCount() == 1 && c.treffer()->currentRow() < 0 && !c.stand()->isHidden() && c.leerhinweis()->isHidden();
        QKeyEvent nochmal(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QCoreApplication::sendEvent(c.suchfeld(), &nochmal);
        const bool markiert = c.suchfeld()->selectedText() == QStringLiteral("Zwirnmacer");
        pruefe(gezeigt && geoeffnet == 0 && markiert,
               QStringLiteral("Check-in: ähnlicher Name wird gezeigt, die Eingabetaste öffnet ihn nicht (%1/%2/%3)").arg(gezeigt).arg(geoeffnet).arg(markiert));
        // Der nächste Scan ersetzt den markierten Text und öffnet genau sein Paar.
        scanne(c.suchfeld(), QString::fromStdString(checkincodeStarter(v, v.starter[0].id)));
        const int nachScan = geoeffnet;
        // Bewusst gewählt: Pfeil runter, Eingabe in der Liste.
        c.suchfeld()->setText(QStringLiteral("Zwirnmacer"));
        QKeyEvent runter(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier);
        QCoreApplication::sendEvent(c.suchfeld(), &runter);
        const bool gewaehlt = c.treffer()->currentRow() == 0;
        emit c.treffer()->cellActivated(0, 0);
        pruefe(nachScan == 1 && gewaehlt && geoeffnet == 2, QStringLiteral("Check-in: nach dem ähnlichen Namen gehen Scan und bewusste Wahl (%1/%2/%3)").arg(nachScan).arg(gewaehlt).arg(geoeffnet));
        c.suchfeld()->setText(QStringLiteral("Zwirnmacher"));
        pruefe(c.treffer()->currentRow() == 0 && c.stand()->isHidden(), QStringLiteral("Check-in: genauer Name ohne Hinweis „ähnlich“"));
        s.partner.nachname = vorher;
        c.suchfeld()->clear();
        c.hide();
    }
    // CH-3: Fehlende im Kopf und je Turnier in der Bereichsauswahl. CH-5: Vorschlag und gespeicherter Stand im Paar-Dialog.
    {
        const Veranstaltung vorher = v;
        Turnier &t = v.turniere.front();
        for (Meldung &m : t.meldungen) {
            m.anwesenheit = Anwesenheit::Anwesend;
            m.eingechecktUm.clear();
        }
        t.meldungen[0].anwesenheit = t.meldungen[1].anwesenheit = Anwesenheit::FehltUnentschuldigt;
        t.meldungen[2].anwesenheit = Anwesenheit::Offen;
        c.setzeBereich({"", 0});
        c.aktualisiere();
        const QString kopf = c.zahl()->text(), wahl = c.bereichWahl()->currentText();
        t.meldungen[1].anwesenheit = Anwesenheit::Anwesend;
        c.aktualisiere();
        pruefe(kopf.contains(QStringLiteral("1 offen")) && kopf.contains(QStringLiteral("2 fehlen")) && wahl.endsWith(QStringLiteral("1 offen, 2 fehlen"))
                   && c.zahl()->text().contains(QStringLiteral("1 fehlt")),
               QStringLiteral("Check-in: Kopf und Bereichsauswahl nennen die Fehlenden: %1 | %2").arg(kopf, wahl));

        PaarCheckinDialog offen(v, {"", 0}, t.meldungen[2].starterId), da(v, {"", 0}, t.meldungen[1].starterId);
        const QString vorschlag = zelle(offen.tabelle(), 0, 3), gespeichert = zelle(da.tabelle(), 0, 3);
        auto *box = qobject_cast<QComboBox *>(offen.tabelle()->cellWidget(0, 2));
        const bool beideAnwesend = box && box->currentText() == QStringLiteral("anwesend");
        offen.setzeZustand(0, Anwesenheit::Offen);
        const QString zurueck = zelle(offen.tabelle(), 0, 3);
        box->setCurrentIndex(box->findData(static_cast<int>(Anwesenheit::FehltUnentschuldigt)));
        emit box->activated(box->currentIndex());
        const QString vonHand = zelle(offen.tabelle(), 0, 3);
        pruefe(beideAnwesend && vorschlag == QStringLiteral("bisher offen") && gespeichert == QStringLiteral("anwesend") && zurueck == QStringLiteral("offen")
                   && vonHand == QStringLiteral("bisher offen"),
               QStringLiteral("Check-in: Vorschlag „anwesend“ ist vom gespeicherten Stand zu unterscheiden: %1 | %2 | %3 | %4").arg(vorschlag, gespeichert, zurueck, vonHand));

        // CH-4: Soll aus einem Turnier außerhalb des Arbeitsbereichs wird aufgeschlüsselt.
        Turnier zweites = t;
        zweites.id = 9002;
        zweites.titel = "Zweiter Tag";
        zweites.datum = "2026-12-20";
        t.startgeld = zweites.startgeld = 1200;
        const int starter = t.meldungen[2].starterId;
        v.turniere.push_back(zweites);
        PaarCheckinDialog einTurnier(v, {"", 0}, starter), alle(v, {}, starter);
        const QLabel *anteile = einTurnier.startgeldBereich()->anteile();
        pruefe(!anteile->isHidden() && anteile->text().contains(QStringLiteral("Zweiter Tag, So. 20.12.: Soll 12,00")) && anteile->text().count(QStringLiteral("Soll 12,00")) == 2
                   && alle.startgeldBereich()->anteile()->isHidden(),
               QStringLiteral("Check-in: Startgeld nennt je Turnier den Anteil, wenn es über den Arbeitsbereich hinausgeht: %1").arg(anteile->text()));
        v = vorher;
        c.aktualisiere();
    }
    // Prüfrunde 2026-12-31, CH-6 bis CH-8, UX-9 und VA-4.
    {
        Veranstaltung w = v;
        w.checkin.entschuldigteEinchecken = false;
        w.checkin.nachmeldung = Nachmeldemodus::NichtErlauben;
        Turnier &t = w.turniere.front();
        t.uhrzeit = "10:30";
        t.wertungsrichterIds.resize(3);
        Turnier zweites = t;
        zweites.id = 9003;
        zweites.datum = "2026-12-20";
        zweites.uhrzeit = "14:00";
        const int starter = t.meldungen[0].starterId;
        w.turniere.push_back(zweites); // ab hier gilt `t` nicht mehr
        for (Turnier &x : w.turniere)
            for (Meldung &m : x.meldungen)
                m.anwesenheit = Anwesenheit::Offen;
        meldungVon(w.turniere.front(), starter)->anwesenheit = Anwesenheit::FehltEntschuldigt;

        PaarCheckinDialog alle(w, {}, starter), einer(w, {"", 0}, starter);
        QString zeilen;
        for (int z = 0; z < alle.tabelle()->rowCount(); ++z)
            zeilen += zelle(alle.tabelle(), z, 0) + QLatin1Char('|');
        pruefe(zeilen.contains(QStringLiteral(", Sa. 19.12., 10:30")) && zeilen.contains(QStringLiteral(", So. 20.12., 14:00")),
               QStringLiteral("Check-in: Paar-Dialog nennt je Turnier Tag und Uhrzeit: %1").arg(zeilen));

        einer.alleAnwesend();
        pruefe(einer.zeilen().front().anwesenheit == Anwesenheit::FehltEntschuldigt && einer.meldung()->text().contains(QStringLiteral("„offen“ wählen und speichern")),
               QStringLiteral("Check-in: „In allen … anwesend“ sagt, warum ein entschuldigtes Paar bleibt: %1").arg(einer.meldung()->text()));

        const bool ausgeblendet = einer.nachmeldeGrund()->isHidden();
        const QString grund = einer.nachmeldeGrund()->text();
        w.checkin.nachmeldung = Nachmeldemodus::DirektEinchecken;
        Turnier drittes = zweites;
        drittes.id = 9004;
        drittes.meldungen.clear();
        drittes.runden.clear();
        drittes.ablauf = {};
        w.turniere.push_back(drittes);
        PaarCheckinDialog frei(w, {}, starter);
        pruefe(!ausgeblendet && grund.contains(QStringLiteral("nicht erlaubt")) && frei.nachmeldeGrund()->isHidden()
                   && frei.sonderstartWahl()->itemText(0) == QStringLiteral("ohne Besonderheit"),
               QStringLiteral("Check-in: gesperrtes Nachmelden nennt den Grund sichtbar: %1").arg(grund));

        PaarCheckinDialog ohneBuch(w, {"", 0}, w.starter[2].id);
        const auto *buch = ohneBuch.startbuchBereich()->findChild<QTableWidget *>();
        pruefe(ohneBuch.startbuchHinweis()->text().contains(QStringLiteral("mit der gemeldeten vergleichen")) && buch
                   && buch->horizontalHeaderItem(0)->text() == QStringLiteral("Disziplin") && buch->horizontalHeaderItem(2)->text() == QStringLiteral("Klasse laut Buch")
                   && zelle(buch, 0, 2) == QStringLiteral("–"),
               QStringLiteral("Check-in: Startbuch sagt, was mit dem vorgelegten Buch zu tun ist: %1").arg(ohneBuch.startbuchHinweis()->text()));

        CheckinFenster fw(w, {}, {});
        const auto text = [&fw] {
            QStringList l;
            for (const QLabel *x : fw.einstellungenDialog()->findChildren<QLabel *>())
                l << x->text();
            return l.join(QLatin1Char('|'));
        };
        const QString amHauptrechner = text();
        fw.setzeCheckinweg([](const Checkinbuchung &, QString *) { return true; });
        pruefe(amHauptrechner.contains(QStringLiteral("gelten sofort")) && !text().contains(QStringLiteral("gelten sofort"))
                   && text().contains(QStringLiteral("geändert wird am Hauptrechner")),
               QStringLiteral("Check-in-Platz: Einstellungen sagen, dass nur der Hauptrechner sie ändert: %1").arg(text()));

        fw.setzeWrModus(true);
        fw.setzeBereich({"2026-12-19", -1});
        const int amTag = fw.treffer()->rowCount();
        // Die drei letzten des Tages werten im gewählten Turnier: Ohne Umsortieren stünden sie unten.
        std::vector<int> gericht;
        for (int z = amTag - 3; z >= 0 && z < amTag; ++z)
            gericht.push_back(fw.treffer()->item(z, 0)->data(Qt::UserRole).toInt());
        for (Turnier &x : w.turniere)
            if (&x != &w.turniere.front() && x.datum == w.turniere.front().datum) // alle anderen bleiben am Tag im Einsatz
                for (const Wertungsrichter &r : w.wertungsrichter)
                    if (std::find(x.wertungsrichterIds.begin(), x.wertungsrichterIds.end(), r.id) == x.wertungsrichterIds.end())
                        x.wertungsrichterIds.push_back(r.id);
        w.turniere.front().wertungsrichterIds = gericht;
        fw.setzeBereich({"", 0});
        fw.aktualisiere();
        std::vector<int> oben;
        for (int z = 0; z < 3 && z < fw.treffer()->rowCount(); ++z)
            oben.push_back(fw.treffer()->item(z, 0)->data(Qt::UserRole).toInt());
        pruefe(gericht.size() == 3 && fw.zahl()->text().contains(QStringLiteral("0 von 3<")) && fw.zahl()->text().contains(QStringLiteral("in diesem Turnier"))
                   && fw.treffer()->rowCount() > 3 && oben == gericht,
               QStringLiteral("Check-in: Wertungsrichter des gewählten Turniers zuerst, nur sie zählen (%1 von %2 am Tag): %3")
                   .arg(oben == gericht).arg(fw.treffer()->rowCount()).arg(fw.zahl()->text()));

        const Vorschau ohneOrdner({}, QStringLiteral("Quittung.pdf"), QString()), mitOrdner({}, QStringLiteral("Quittung.pdf"), QDir::tempPath());
        const QString start = QFileInfo(ohneOrdner.pdfStart()).path();
        pruefe(QDir::isAbsolutePath(ohneOrdner.pdfStart()) && (start == ordner::gemerkterOrdner() || start == QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
                   && mitOrdner.pdfStart() == QDir(QDir::tempPath()).filePath(QStringLiteral("Quittung.pdf")),
               QStringLiteral("Vorschau: „Als PDF speichern“ beginnt nie im Arbeitsverzeichnis: %1").arg(ohneOrdner.pdfStart()));
    }
    // Ein anderer Rechner bearbeitet das Turnier: Die Anwesenheit wird eingeordnet statt abgelehnt.
    {
        Meldung *m = nullptr;
        for (Meldung &x : v.turniere.front().meldungen)
            if (x.starterId == v.starter[2].id)
                m = &x;
        const int turnier = v.turniere.front().id;
        if (m)
            m->anwesenheit = Anwesenheit::Offen;
        std::vector<Checkinbuchung> eingeordnet;
        c.setzeSperrpruefung([turnier](int id) { return id == turnier ? QStringLiteral("Saal 2") : QString(); });
        auto speichern = [&](QString *grund) {
            bool ok = false;
            c.setzeDialogErsatz([&](PaarCheckinDialog &d) {
                for (int z = 0; z < static_cast<int>(d.zeilen().size()); ++z)
                    d.setzeZustand(z, v.turniere[static_cast<std::size_t>(d.zeilen()[static_cast<std::size_t>(z)].turnier)].id == turnier ? Anwesenheit::Anwesend
                                                                                                                                     : Anwesenheit::Offen);
                ok = d.speichere(grund);
                return false;
            });
            c.oeffnePaar(v.starter[2].id);
            return ok;
        };
        QString grund;
        const bool ohneWeg = speichern(&grund);
        c.setzeEinordnung([&](const Checkinbuchung &b) {
            eingeordnet.push_back(b);
            return QString();
        });
        const bool mitWeg = speichern(nullptr);
        const Meldung *n = meldungVon(v.turniere.front(), v.starter[2].id);
        pruefe(m && !ohneWeg && grund.contains(QStringLiteral("Saal 2")) && mitWeg && eingeordnet.size() == 1 && eingeordnet.front().eintraege.size() == 1
                   && eingeordnet.front().eintraege.front().turnierId == turnier && n && n->anwesenheit == Anwesenheit::Anwesend,
               QStringLiteral("Check-in: Anwesenheit im Turnier eines anderen Rechners geht über das Protokoll (%1)").arg(grund));
        c.setzeSperrpruefung({});
        c.setzeEinordnung({});
    }
    // Prüfrunde 2026-12-31, CH-1: „Alle anwesend“ und „Speichern“ lassen das abgeschlossene Turnier in Ruhe.
    {
        const int id = v.starter[0].id;
        const auto t = [&v]() -> Turnier & { return v.turniere.front(); }; // Speichern tauscht die Turniere aus
        const Ablaufzustand zustand = t().ablauf.zustand;
        t().ablauf.zustand = Ablaufzustand::Abgeschlossen;
        Meldung *m = meldungVon(t(), id);
        const Anwesenheit vorher = m ? m->anwesenheit : Anwesenheit::Offen;
        const Anwesenheit probe = Anwesenheit::FehltUnentschuldigt;
        if (m)
            m->anwesenheit = probe;
        bool gesperrt = false, beschriftet = false;
        c.setzeDialogErsatz([&](PaarCheckinDialog &d) {
            for (const QTableWidget *l : d.findChildren<QTableWidget *>())
                for (int z = 0; z < l->rowCount(); ++z)
                    for (int s = 0; s < l->columnCount(); ++s)
                        beschriftet = beschriftet || zelle(l, z, s).contains(QStringLiteral("abgeschlossen"));
            for (const QComboBox *b : d.findChildren<QComboBox *>())
                gesperrt = gesperrt || (!b->isEnabled() && b->toolTip().contains(QStringLiteral("abgeschlossen")));
            for (auto *b : d.findChildren<QPushButton *>())
                if (b->isDefault() || b->text().contains(QStringLiteral("lle anwesend"))) {
                    b->click();
                    break;
                }
            return d.result() == QDialog::Accepted;
        });
        c.oeffnePaar(id);
        m = meldungVon(t(), id);
        pruefe(m && m->anwesenheit == probe && gesperrt && beschriftet,
               QStringLiteral("Check-in: abgeschlossenes Turnier ist gesperrt und bleibt unverändert (%1/%2)").arg(gesperrt).arg(beschriftet));
        if (m)
            m->anwesenheit = vorher;
        t().ablauf.zustand = zustand;
    }
    c.setzeDialogErsatz({});
    vorschauAbfangen() = vorschauVorher;

    // Regel-Engine Schritt 8: Starterbezeichnung im Check-in. Eine Wettbewerbsart
    // mit „Formation/Formationen“ (eingebettete Testfassung, erscheint nicht im
    // Katalog); der Bereich „erstes Turnier“ zeigt sie, Einzel bleibt „Paar“.
    {
        Regelwerk r = regelnDesTurniers(v, v.turniere.front());
        r.fassung = "selbsttest-bezeichnung-formation";
        r.herkunft = Regelherkunft::Eingebettet;
        r.pruefsumme = "selbsttest-bezeichnung-formation";
        r.ablaeufe = impliziteAblaufdaten(r);
        r.ablaeufe.implizit = false;
        Artablauf *ablaufart = r.ablaeufe.arten.empty() ? nullptr : &r.ablaeufe.arten.front();
        for (Artablauf &a : r.ablaeufe.arten)
            if (a.art == v.turniere.front().wettbewerbsart)
                ablaufart = &a;
        std::string fehler;
        bool ok = ablaufart != nullptr;
        if (ablaufart) {
            ablaufart->bezeichnungStarter = "Formation";
            ablaufart->bezeichnungStarterMehrzahl = "Formationen";
            ok = registriereRegelwerk(r, &fehler);
        }
        Veranstaltung w = v;
        w.regelwerk.tso = r.fassung;
        w.regelwerk.tsoPruefsumme = r.pruefsumme;
        if (ablaufart)
            w.turniere.front().wettbewerbsart = ablaufart->art;
        ok = ok && starterAbweichend(w, w.turniere.front()) && !starterAbweichend(v, v.turniere.front());
        pruefe(ok, QStringLiteral("Starterbezeichnung: Testfassung „Formation“ angemeldet %1").arg(QString::fromStdString(fehler)));
        CheckinFenster f(w, [] {}, {});
        f.setzeBereich({"", 0});
        f.suche(QString());
        const QString kopf = f.treffer()->horizontalHeaderItem(1) ? f.treffer()->horizontalHeaderItem(1)->text() : QString();
        pruefe(kopf == QStringLiteral("Formation") && f.zahl()->text().contains(QStringLiteral(" Formationen anwesend")),
               QStringLiteral("Check-in: Formation-Turnier zeigt „Formation(en)“ (%1 / %2)").arg(kopf, f.zahl()->text()));
        c.setzeBereich({"", 0});
        c.suche(QString());
        const QString kopfEinzel = c.treffer()->horizontalHeaderItem(1) ? c.treffer()->horizontalHeaderItem(1)->text() : QString();
        pruefe(kopfEinzel == QStringLiteral("Paar") && c.zahl()->text().contains(QStringLiteral(" Paare anwesend")),
               QStringLiteral("Check-in: Einzel-Turnier bleibt bei „Paar(e)“ (%1)").arg(kopfEinzel));
        // Gemischter Bereich (Formation und Einzel): unverändert „Paar“. Ein
        // zweites Turnier mit einer Art ohne Bezeichnung (nicht auflösbar = Standard).
        Veranstaltung gem = w;
        pruefe(gem.turniere.size() >= 2, QStringLiteral("Starterbezeichnung: Demo hat mindestens zwei Turniere"));
        if (gem.turniere.size() >= 2) {
            for (std::size_t i = 1; i < gem.turniere.size(); ++i)
                gem.turniere[i].wettbewerbsart = "selbsttest-ohne-bezeichnung";
            std::vector<const Turnier *> gemischt{&gem.turniere[0], &gem.turniere[1]};
            pruefe(starterAbweichend(gem, gem.turniere[0]) && !starterAbweichend(gem, gem.turniere[1])
                       && starterTextGemeinsam(gem, gemischt, QStringLiteral("Paar")) == QStringLiteral("Paar"),
                   QStringLiteral("Starterbezeichnung: gemischte Turniere bleiben bei „Paar“"));
            CheckinFenster fg(gem, [] {}, {});
            fg.setzeBereich({"", -1}); // alle Tage: Formation und Einzel gemischt
            fg.suche(QString());
            const QString kg = fg.treffer()->horizontalHeaderItem(1) ? fg.treffer()->horizontalHeaderItem(1)->text() : QString();
            pruefe(kg == QStringLiteral("Paar") && fg.zahl()->text().contains(QStringLiteral(" Paare")),
                   QStringLiteral("Check-in: gemischter Bereich (alle Tage) bleibt bei „Paar(e)“ (%1)").arg(kg));
            fg.setzeBereich({"", 0});
            fg.suche(QString());
            const QString kf = fg.treffer()->horizontalHeaderItem(1) ? fg.treffer()->horizontalHeaderItem(1)->text() : QString();
            pruefe(kf == QStringLiteral("Formation"),
                   QStringLiteral("Check-in: Bereichswechsel auf das Formation-Turnier zeigt „Formation“ (%1)").arg(kf));
        }
        // Videobild: Sätze mit Genus über die Startnummer, Einzel unverändert.
        Videowahl vw;
        vw.bild = Videobild::Paar;
        vw.turnier = 0;
        pruefe(baueVideoszene(w, vw).hinweis == QStringLiteral("Keine Startnummer gewählt.")
                   && baueVideoszene(v, vw).hinweis == QStringLiteral("Kein Paar gewählt."),
               QStringLiteral("Videobild: „Keine Startnummer gewählt.“ bei Formation, „Kein Paar gewählt.“ bei Einzel (%1 / %2)")
                   .arg(baueVideoszene(w, vw).hinweis, baueVideoszene(v, vw).hinweis));
        // Vorläufig gesperrt (kern/paarsperre.h): in keiner Einblendung, weder Name noch Startnummer.
        {
            Veranstaltung sv = demoVeranstaltung();
            const std::string geheim = "Zyxgeheim";
            const auto treffer = [&](const Turnier &t, int nr) {
                QSet<int> bilder;
                Videowahl x;
                x.turnier = static_cast<int>(&t - sv.turniere.data());
                x.startnummer = nr;
                for (int b = 0; b <= static_cast<int>(Videobild::Tanzpunkte); ++b)
                    for (x.runde = 0; x.runde < static_cast<int>(t.runden.size()); ++x.runde)
                        for (int i = 0; i < 10; ++i) { // Tanz, Gruppe, Platz und Seite zugleich
                            x.bild = static_cast<Videobild>(b);
                            x.tanz = x.gruppe = x.platz = x.seite = i;
                            const Videoszene z = baueVideoszene(sv, x);
                            QStringList texte = QStringList{z.titel, z.oberzeile, z.untertitel, z.hervorgehoben, z.hinweis} + z.titelKurz + z.untertitelKurz
                                                + z.felder.values() + z.randfelder.values();
                            bool drin = z.nummern.contains(QString::number(nr));
                            for (const Videozeile &zeile : z.zeilen) {
                                texte << zeile.mitte << zeile.rechts << zeile.mitteKurz;
                                drin = drin || zeile.nummer == QString::number(nr);
                            }
                            if (drin || texte.join(u' ').contains(QString::fromStdString(geheim)))
                                bilder.insert(b);
                        }
                return bilder;
            };
            QSet<int> offen, gesperrt;
            for (const Turnier &t : sv.turniere) {
                if (t.runden.empty() || t.runden.back().startnummern.empty())
                    continue;
                const int nr = t.runden.back().startnummern.front();
                const Starter *s = starterMitNummer(sv, t, nr);
                Starter *paar = s ? findeStarter(sv, s->id) : nullptr;
                if (!paar)
                    continue;
                paar->partner.nachname = paar->partnerin.nachname = paar->verein.name = geheim;
                offen += treffer(t, nr);
                paar->gesperrt = true;
                gesperrt += treffer(t, nr);
                paar->gesperrt = false;
                paar->partner.nachname = paar->partnerin.nachname = paar->verein.name = "Probe";
            }
            pruefe(offen.contains(static_cast<int>(Videobild::Paar)) && offen.size() >= 6 && gesperrt.isEmpty(),
                   QStringLiteral("Videobild: gesperrtes Paar in keiner Einblendung (ohne Sperre in %1 Arten, gesperrt in %2)")
                       .arg(offen.size()).arg(gesperrt.size()));
        }
        // Ergebnistabelle: dieselbe Tabelle Formation → Einzel → Formation; der
        // Spaltenkopf folgt dem Turnier (Rückwechsel zeigt wieder „Paar“).
        Veranstaltung mitErgebnis = demoVeranstaltung();
        int ti = -1;
        {
            ErgebnisTabelle probe;
            for (int i = 0; i < static_cast<int>(mitErgebnis.turniere.size()) && ti < 0; ++i)
                if (probe.zeige(mitErgebnis, mitErgebnis.turniere[static_cast<std::size_t>(i)]))
                    ti = i;
        }
        pruefe(ti >= 0, QStringLiteral("Starterbezeichnung: Demo hat ein Turnier mit Endergebnis"));
        if (ti >= 0) {
            Veranstaltung fe = mitErgebnis;
            fe.regelwerk.tso = r.fassung;
            fe.regelwerk.tsoPruefsumme = r.pruefsumme;
            if (ablaufart)
                fe.turniere[static_cast<std::size_t>(ti)].wettbewerbsart = ablaufart->art;
            const Turnier &tf = fe.turniere[static_cast<std::size_t>(ti)];
            const Turnier &te = mitErgebnis.turniere[static_cast<std::size_t>(ti)];
            ErgebnisTabelle tab;
            auto kopf2 = [&] { return tab.horizontalHeaderItem(2) ? tab.horizontalHeaderItem(2)->text() : QString(); };
            const bool f1 = tab.zeige(fe, tf) && kopf2() == QStringLiteral("Formation");
            const bool e1 = tab.zeige(mitErgebnis, te) && kopf2() == QStringLiteral("Paar");
            const bool f2 = tab.zeige(fe, tf) && kopf2() == QStringLiteral("Formation");
            pruefe(!starterAbweichend(fe, tf) || (f1 && e1 && f2),
                   QStringLiteral("Ergebnistabelle: Spaltenkopf Formation → Paar → Formation (%1 %2 %3)")
                       .arg(f1).arg(e1).arg(f2));
            pruefe(starterAbweichend(fe, tf), QStringLiteral("Ergebnistabelle: Turnier mit Formation-Bezeichnung"));
        }
        // Prüfrunde 2 vom 31.12.2026, R2-AG-4: Beim Partner eines kombinierten Turniers stand „Noch keine Endrunde angelegt.“
        {
            const Veranstaltung demo = laufendeDemoVeranstaltung(QDateTime(QDate(2027, 3, 6), QTime(14, 0)));
            bool offen = false; // das führende Turnier läuft noch
            int partner = 0, richtig = 0;
            for (const Turnier &t : demo.turniere) {
                const Turnier *f = fuehrendesTurnier(demo, t);
                ErgebnisTabelle tab;
                if (!f)
                    continue;
                if (!tab.zeige(demo, *f)) {
                    QString grund;
                    offen |= !tab.zeige(demo, t, &grund) && grund.contains(QStringLiteral("Gemeinsam getanzt mit"));
                    continue;
                }
                ++partner;
                const auto soll = endstandDesTurniers(demo, t).ergebnis.zeilen;
                const bool da = tab.zeige(demo, t) && !soll.empty() && tab.rowCount() == static_cast<int>(soll.size()) && tab.columnCount() == 4;
                bool gleich = da;
                for (int i = 0; gleich && i < tab.rowCount(); ++i) {
                    const Ergebniszeile &z = soll[static_cast<std::size_t>(i)];
                    gleich = zelle(&tab, i, 1).toInt() == z.startnummer && (z.platz.von < 1 || zelle(&tab, i, 0).startsWith(QString::number(z.platz.von)));
                }
                richtig += gleich;
            }
            pruefe(offen, QStringLiteral("Ergebnistabelle: Partnerturnier nennt vor dem Ergebnis das führende Turnier"));
            pruefe(partner > 0 && richtig == partner, QStringLiteral("Ergebnistabelle: Partnerturnier zeigt seine eigenen Plätze (%1 von %2)").arg(richtig).arg(partner));
        }
        // R2-AG-3: Bei einer Sichtung standen hier Punkte und Plätze.
        if (const Regelwerk *taf = findeRegelwerk(Verband::TAF, "2027")) {
            Veranstaltung v;
            v.regelwerk.taf = "2027";
            Turnier t;
            t.zulassung = t.verband = "TAF";
            const Wettbewerbsart *art = taf->wettbewerbsart("Discofox Sichtung");
            t.wettbewerbsart = art ? art->name : std::string();
            if (art) {
                t.turnierart = art->turnierarten.front().name;
                t.turnierform = art->turnierformen.front().kuerzel;
                t.startgruppe = art->startgruppen.empty() ? "" : art->startgruppen.back();
                t.startklasse = art->startklassen.empty() ? "" : art->startklassen.back();
                t.taenze = art->taenzeFuer(t.turnierart, t.startklasse, t.startgruppe);
            }
            t.datum = "2027-03-06";
            t.wertungsrichterIds = {1, 2, 3, 4, 5};
            for (int i = 1; i <= 8; ++i) {
                Meldung m;
                m.starterId = m.startnummer = i;
                m.anwesenheit = Anwesenheit::Anwesend;
                t.meldungen.push_back(m);
            }
            std::string fehler;
            const bool angelegt = legeErsteRundeAn(t, false, *taf, &fehler);
            if (angelegt)
                fuelleRundeZufaellig(t, 0, 5);
            v.turniere = {t};
            ErgebnisTabelle tab;
            const std::map<int, std::string> klassen = sichtungsklassen(t);
            bool gleich = angelegt && tab.zeige(v, v.turniere.front()) && tab.rowCount() == 8 && tab.columnCount() == 3
                && tab.horizontalHeaderItem(0)->text() == QStringLiteral("Klasse");
            for (int i = 0; gleich && i < tab.rowCount(); ++i) {
                const auto k = klassen.find(zelle(&tab, i, 1).toInt());
                gleich = k != klassen.end() && zelle(&tab, i, 0) == QString::fromStdString(k->second);
            }
            pruefe(gleich, QStringLiteral("Ergebnistabelle: Sichtung nennt nur Klassen %1").arg(QString::fromStdString(fehler)));
        } else {
            pruefe(false, QStringLiteral("Ergebnistabelle: TAF-Regelwerk für die Sichtung fehlt"));
        }
        pruefe(starterTextGemeinsam(w, {&w.turniere.front()}, QStringLiteral("%1 Paare")) == QStringLiteral("%1 Formationen"),
               QStringLiteral("Starterbezeichnung: gemeinsamer Text eines Formation-Turniers"));
    }
    p2Tests(pruefe);
}

} // namespace tz
