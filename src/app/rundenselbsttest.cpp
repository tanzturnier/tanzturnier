// Selbsttest-Schritt zur Prüfrunde 2026-12-31: Paare in begonnenen Runden sind vor dem Herausnehmen geschützt (R2-BC-1,
// R2-CH-1), der Reiter „Runden“ prüft den Turnierstart (R2-UX-1), „Korrigieren …“ verstellt die Kreuzvorgabe nicht (R2-PF-1).
#include "ablaufseite.h"
#include "checkin.h"
#include "hauptfenster.h"
#include "runden.h"
#include "seiten.h"
#include "stammseiten.h"
#include "turnierfenster.h"
#include "daten/speicher.h"
#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/verfahren.h"
#include "kern/stammdaten.h"

#include <QApplication>
#include <QComboBox>
#include <QDate>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>

#include <algorithm>
#include <functional>

namespace tz {

namespace {

// Führt `tun` aus und bestätigt dabei jedes Meldungsfenster. Rückgabe: deren Texte.
QString meldungenBei(const std::function<void()> &tun)
{
    QStringList texte;
    QTimer uhr;
    QObject::connect(&uhr, &QTimer::timeout, &uhr, [&texte] {
        for (QWidget *w : QApplication::topLevelWidgets())
            if (auto *m = qobject_cast<QMessageBox *>(w); m && m->isVisible()) {
                texte << m->text() + QLatin1Char('\n') + m->informativeText();
                m->accept();
            }
    });
    uhr.start(10);
    tun();
    return texte.join(QLatin1Char('\n'));
}

void taste(QWidget *w, int code)
{
    QKeyEvent druck(QEvent::KeyPress, code, Qt::NoModifier);
    QApplication::sendEvent(w, &druck);
}

QPushButton *knopfMit(QWidget &w, const QString &text)
{
    for (QPushButton *b : w.findChildren<QPushButton *>())
        if (b->text().startsWith(text))
            return b;
    return nullptr;
}

} // namespace

void rundenSelbsttest(Hauptfenster &f, const Veranstaltung &demo, const std::function<void(bool, const QString &)> &pruefe)
{
    Veranstaltung v = demo;
    Kontext k;
    k.v = &v;
    k.geaendert = [] {};
    const auto waehle = [&](std::size_t i) { k.regelwerk = &regelnDesTurniers(v, v.turniere[i]); };
    const QString weg = QStringLiteral("Ausfall / Disqualifikation");

    // --- Paar in einer gewerteten Runde
    {
        waehle(0);
        Turnier &t = v.turniere[0];
        const int id = t.meldungen[0].starterId;
        const auto unveraendert = [&] {
            return turnierNachJson(v.turniere[0]) == turnierNachJson(demo.turniere[0]) && v.starter.size() == demo.starter.size();
        };
        StartlisteSeite liste(k);
        liste.zeige(0);
        const auto hinweis = [&] {
            for (const QLabel *l : liste.findChildren<QLabel *>())
                if (l->text().contains(weg))
                    return true;
            return false;
        };
        liste.tabelle()->setCurrentCell(0, 0);
        QPushButton *raus = knopfMit(liste, QStringLiteral("Aus dem Turnier nehmen"));
        const QString fragen = raus ? meldungenBei([&] { raus->click(); }) : QStringLiteral("kein Knopf");
        pruefe(unveraendert() && hinweis() && fragen.isEmpty(),
               QStringLiteral("Startliste: Paar mit Wertungen bleibt im Turnier, Hinweis auf „Ausfall / Disqualifikation“ (%1)").arg(fragen));
        const auto waehleAus = [&](int spalte, int wert) {
            liste.zeige(0);
            auto *box = qobject_cast<QComboBox *>(liste.tabelle()->cellWidget(0, spalte));
            if (!box)
                return false;
            box->setCurrentIndex(wert);
            emit box->activated(wert);
            box = qobject_cast<QComboBox *>(liste.tabelle()->cellWidget(0, spalte));
            return unveraendert() && hinweis() && box && box->currentIndex() != wert;
        };
        pruefe(waehleAus(4, static_cast<int>(Anwesenheit::FehltUnentschuldigt)), QStringLiteral("Startliste: Paar mit Wertungen lässt sich nicht auf „fehlt“ setzen"));
        pruefe(waehleAus(5, static_cast<int>(Meldestatus::Abgemeldet)), QStringLiteral("Startliste: Paar mit Wertungen lässt sich nicht abmelden"));

        StarterSeite starter(k);
        starter.zeige(0);
        starter.waehleStarter(id);
        QListWidgetItem *teilnahme = nullptr;
        for (int i = 0; i < starter.teilnahme()->count(); ++i)
            if (starter.teilnahme()->item(i)->data(Qt::UserRole).toInt() == 0)
                teilnahme = starter.teilnahme()->item(i);
        const bool angekreuzt = teilnahme && teilnahme->checkState() == Qt::Checked;
        const QString grund = angekreuzt ? meldungenBei([&] { teilnahme->setCheckState(Qt::Unchecked); }) : QString();
        pruefe(angekreuzt && unveraendert() && grund.contains(weg), QStringLiteral("Starter: Teilnahme mit Wertungen lässt sich nicht zurücknehmen (%1)").arg(grund));
        QPushButton *loeschen = knopfMit(starter, QStringLiteral("Löschen"));
        const QString nein = loeschen ? meldungenBei([&] { loeschen->click(); }) : QString();
        pruefe(unveraendert() && nein.contains(weg), QStringLiteral("Starter: Löschen mit Wertungen verweigert, mit Weg (%1)").arg(nein));

        PaarCheckinDialog d(v, Checkinbereich{t.datum, -1}, id);
        int zeile = -1;
        for (int z = 0; z < static_cast<int>(d.zeilen().size()); ++z)
            if (d.zeilen()[static_cast<std::size_t>(z)].turnier == 0)
                zeile = z;
        bool sofort = false;
        QString fehler;
        bool gespeichert = true;
        if (zeile >= 0) {
            const int fehlt = static_cast<int>(Anwesenheit::FehltUnentschuldigt);
            for (const QTableWidget *l : d.findChildren<QTableWidget *>())
                if (auto *box = qobject_cast<QComboBox *>(l->cellWidget(zeile, 2)); box && box->findData(fehlt) >= 0) {
                    box->setCurrentIndex(box->findData(fehlt));
                    emit box->activated(box->currentIndex());
                }
            for (const QLabel *l : d.findChildren<QLabel *>())
                sofort = sofort || l->text().contains(weg);
            gespeichert = d.speichere(&fehler);
        }
        pruefe(sofort && !gespeichert && fehler.contains(weg) && unveraendert(),
               QStringLiteral("Check-in: Paar mit Wertungen wird nicht auf „fehlt“ gebucht, der Hinweis steht schon vor dem Speichern (%1)").arg(fehler));
        v = demo;
    }

    // --- Reiter „Runden“ ohne „Turnier beginnen“
    {
        waehle(1);
        Turnier &t = v.turniere[1];
        for (Meldung &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Anwesend;
        RundenSeite seite(k);
        seite.zeige(1);
        const QString text = meldungenBei([&] { seite.ersteRundeKnopf(); });
        pruefe(t.runden.empty() && text.contains(QStringLiteral("Wertungsrichter")) && text.contains(QStringLiteral("Reiter „Check-in“")),
               QStringLiteral("Runden: keine erste Runde, solange „Turnier beginnen“ gesperrt ist (%1)").arg(text));
        EndrundeSeite endrunde(k);
        endrunde.zeige(1);
        QPushButton *anlegen = knopfMit(endrunde, QStringLiteral("Endrunde aus"));
        const QString text2 = anlegen ? meldungenBei([&] { anlegen->click(); }) : QString();
        pruefe(anlegen && t.runden.empty() && text2.contains(QStringLiteral("Reiter „Check-in“")),
               QStringLiteral("Endrunde: nicht angelegt, solange „Turnier beginnen“ gesperrt ist (%1)").arg(text2));

        t.wertungsrichterIds = {1, 2, 3, 4, 5};
        t.rollen = v.turniere[0].rollen;
        for (const bool ueberEndrunde : {false, true}) {
            t.runden.clear();
            t.ablauf = {};
            QString offen;
            if (ueberEndrunde) {
                endrunde.zeige(1);
                offen = meldungenBei([&] { if (anlegen) anlegen->click(); });
            } else {
                seite.zeige(1);
                offen = meldungenBei([&] { seite.ersteRundeKnopf(); });
            }
            const bool da = t.runden.size() == 1 && t.ablauf.zustand == Ablaufzustand::Laeuft;
            if (da)
                for (auto &tanz : t.runden[0].wertungen)
                    for (std::size_t s = 0; s < tanz.size(); ++s)
                        std::fill(tanz[s].begin(), tanz[s].end(), static_cast<int>(s) + 1);
            pruefe(da && istPlatzierungsrunde(t.runden[0]) && turnierstand(t).zustand != Turnierzustand::Abgeschlossen,
                   QStringLiteral("%1: vollständig gewertet ist das Turnier ohne Turnierende nicht abgeschlossen (%2)")
                       .arg(ueberEndrunde ? QStringLiteral("Endrunde") : QStringLiteral("Runden"), offen));
        }
        v = demo;
    }

    // --- Turnierfenster: im Reiter „Runden“ begonnen, live oder als Nachtrag ohne Check-in, bis zum Reiter „Abschluss“
    const Veranstaltung vorher = f.veranstaltung();
    for (const bool nachtrag : {false, true}) {
        const QString fall = nachtrag ? QStringLiteral("Nachtrag") : QStringLiteral("eingecheckt");
        Turnier &neu = v.turniere[0];
        neu.runden.clear();
        neu.stichrunden.clear();
        neu.ablauf = {};
        for (Meldung &m : neu.meldungen)
            m.anwesenheit = nachtrag ? Anwesenheit::Offen : Anwesenheit::Anwesend;
        Startbuchstand buch; // abweichende Klasse: Rückfrage nach docs/anforderungen-dtv.md 2.7
        buch.turnierart = neu.turnierart;
        buch.startgruppe = neu.startgruppe;
        buch.startklasse = "D";
        for (Starter &s : v.starter)
            if (s.id == neu.meldungen[0].starterId)
                s.startbuch = {buch};
        v.datumVon = v.datumBis = QDate::currentDate().toString(Qt::ISODate).toStdString();
        v.esv.veranstaltung = 1;
        v.esv.status = 1; // nicht final

        f.setzeVeranstaltung(v);
        Turnier &t = const_cast<Veranstaltung &>(f.veranstaltung()).turniere[0]; // Test greift direkt ins Modell
        TurnierFenster *tf = f.oeffneTurnierfenster(0);
        tf->waehleReiter(2);
        QStringList fragen;
        QString ablehnen;
        const auto frage = [&](const QString &titel, const QString &) {
            fragen << titel;
            return titel != ablehnen;
        };
        tf->runden()->setzeRueckfrage(frage);
        tf->ablauf()->setzeRueckfrage(frage);
        for (const QString &nein : {QStringLiteral("Finaler Meldestand fehlt"), QStringLiteral("Startberechtigung prüfen")}) {
            fragen.clear();
            ablehnen = nein;
            const QString text = meldungenBei([&] { tf->runden()->ersteRundeKnopf(); });
            pruefe(fragen.contains(nein) && t.runden.empty() && t.ablauf.zustand != Ablaufzustand::Laeuft && text.isEmpty(),
                   QStringLiteral("Runden (%1): Rückfrage „%2“ wie bei „Turnier beginnen“, „Nein“ legt nichts an (%3)").arg(fall, nein, fragen.join(QStringLiteral(", ")) + text));
        }
        int raus = 0; // nachgemeldet, beim Bestätigen abgelehnt und dann abgemeldet: darf nicht in die Runde
        if (nachtrag) {
            // „Turnier beginnen“ ist schon gedrückt, die Nachmeldung kommt danach.
            beginneTurnier(t, "2026-12-19T10:00:00");
            Meldung &m = t.meldungen.back();
            raus = m.startnummer;
            m.status = Meldestatus::Nachgemeldet;
            m.nachmeldungOffen = true;
            fragen.clear();
            ablehnen = QStringLiteral("Nachmeldung bestätigen");
            meldungenBei([&] { tf->runden()->ersteRundeKnopf(); });
            pruefe(fragen == QStringList{ablehnen} && t.runden.empty() && t.meldungen.back().nachmeldungOffen,
                   QStringLiteral("Runden: Nachmeldung nicht bestätigt, keine Runde angelegt (%1)").arg(t.runden.size()));
            t.meldungen.back().status = Meldestatus::Abgemeldet;
        }
        ablehnen.clear();
        const QString text = meldungenBei([&] { tf->runden()->ersteRundeKnopf(); });
        QApplication::processEvents();
        pruefe(t.runden.size() == 1 && t.ablauf.zustand == Ablaufzustand::Laeuft && t.ablauf.schritt == Ablaufschritt::Rundenermittlung
                   && t.ablauf.runde == 0 && tf->ablauf()->isVisible() && !tf->runden()->isVisible(),
               QStringLiteral("Runden (%1): erste Runde angelegt, der geführte Ablauf übernimmt im selben Reiter (%2)").arg(fall, text));
        if (nachtrag && t.runden.size() == 1) {
            const auto &nummern = t.runden[0].startnummern;
            pruefe(!nummern.empty() && std::find(nummern.begin(), nummern.end(), raus) == nummern.end(),
                   QStringLiteral("Runden: abgemeldete Nachmeldung steht nicht in der Runde (Nr. %1)").arg(raus));
            // Nicht ausgelost: einmal fragen, ob schon getanzt.
            AblaufSeite *a = tf->ablauf();
            fragen.clear();
            ablehnen = QStringLiteral("Noch nicht ausgelost");
            const bool zeile = a->statusZeile()->isVisible() && a->statusZeile()->text().contains(ablehnen);
            const bool geht = a->weiter();
            pruefe(zeile && !geht && fragen == QStringList{ablehnen} && t.ablauf.schritt == Ablaufschritt::Rundenermittlung,
                   QStringLiteral("Ohne Check-in, nicht ausgelost: Statuszeile sagt es, „Nein“ bleibt bei der Auslosung (%1)").arg(a->statusZeile()->text()));
            ablehnen.clear();
            fragen.clear();
            const bool ja = a->weiter() && t.ablauf.schritt == Ablaufschritt::Wertung && fragen == QStringList{QStringLiteral("Noch nicht ausgelost")};
            t.runden[0].wertungen[0][0][0] = 1;
            schrittZurueck(t);
            a->zeige(0);
            fragen.clear();
            const bool wieder = a->weiter() && fragen.isEmpty();
            pruefe(ja && wieder, QStringLiteral("Ohne Check-in, schon getanzt: „Ja“ führt zu den Wertungen, danach keine Frage mehr (%1)").arg(fragen.join(QStringLiteral(", "))));
            t.runden[0].wertungen[0][0][0] = 0;
            tf->runden()->waehleRunde(0);
        }
        const auto werte = [&t](std::size_t ri) {
            Runde &r = t.runden[ri];
            for (auto &tanz : r.wertungen)
                for (std::size_t s = 0; s < tanz.size(); ++s)
                    std::fill(tanz[s].begin(), tanz[s].end(), istPlatzierungsrunde(r) ? static_cast<int>(s) + 1 : static_cast<int>(s) < r.zuQualifizieren);
        };
        // Auf der freien Seite weiter: Kreuze ohne Zettelvermerk, dort die Endrunde.
        QString grund;
        if (t.runden.size() == 1) {
            werte(0);
            tf->runden()->legeNaechsteRundeAn(t.runden[0].zuQualifizieren, Rundenart::Endrunde, &grund);
            QApplication::processEvents();
        }
        const bool zwei = t.runden.size() == 2;
        pruefe(zwei && t.ablauf.runde == 1 && t.ablauf.schritt == Ablaufschritt::Rundenermittlung && tf->runden()->aktuelleRunde() == 1,
               QStringLiteral("Runden (%1): Der Ablauf folgt der dort angelegten Endrunde (%2)").arg(fall, grund));
        if (zwei) {
            werte(1);
            tf->aktualisiere();
            const QString meldungen = meldungenBei([&] {
                for (int i = 0; i < 6 && t.ablauf.schritt != Ablaufschritt::Turnierende && tf->ablauf()->weiter(); ++i)
                    QApplication::processEvents();
            });
            bool abschluss = false;
            for (int i = 0; i < tf->reiter()->count(); ++i)
                abschluss = abschluss || (tf->reiter()->isTabVisible(i) && tf->reiter()->tabText(i).endsWith(QStringLiteral("Abschluss")));
            pruefe(t.ablauf.schritt == Ablaufschritt::Turnierende && abschluss && endergebnisFuerUnterlagen(t),
                   QStringLiteral("Runden (%1): mit „Weiter“ bis zum Reiter „Abschluss“ (%2)")
                       .arg(fall, QString::fromStdString(weiterGesperrt(f.veranstaltung(), t, AblaufSeite::kontextFuer(f.veranstaltung(), &t, &regelnDesTurniers(f.veranstaltung(), t)))) + meldungen));
        }
        f.schliesseTurnierfenster();
        v = demo;
    }
    f.setzeVeranstaltung(vorher);

    // --- Beendete Runde mit Kreuzsummen, auf Einzelkreuze umgestellt: Die Zettel sind neu zu erfassen
    {
        waehle(0);
        Turnier &t = v.turniere[0];
        for (Meldung &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Anwesend;
        t.runden.resize(1);
        Runde &r = t.runden[0];
        r.zettelstandBekannt = false;
        r.erfassteZettel.clear();
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.kreuzsummen.assign(r.startnummern.size(), 10);
        r.beendet = "2026-12-19T12:00:00";
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        t.ablauf.runde = 0;
        AblaufSeite seite(k, nullptr);
        seite.setzeRueckfrage([](const QString &, const QString &) { return true; });
        seite.zeige(0);
        QComboBox *art = seite.eingabeart();
        for (int i = 0; i < art->count(); ++i)
            if (art->itemData(i).toInt() / 10 == static_cast<int>(Eingabeart::Einzelkreuze)) {
                art->setCurrentIndex(i);
                emit art->activated(i);
                break;
            }
        t.ablauf.schritt = Ablaufschritt::Wertung;
        r.wertungen[0][0][0] = 1;
        const std::string grund = weiterGesperrt(v, t, {});
        pruefe(r.eingabeart == Eingabeart::Einzelkreuze && grund.find("Zetteln erfasst") != std::string::npos,
               QStringLiteral("Kreuzsummen verworfen: ein Kreuz ohne bestätigten Zettel reicht nicht für „Weiter“ (%1)").arg(QString::fromStdString(grund)));
        v = demo;
    }

    // --- „Korrigieren …“ in einer beendeten Runde
    {
        waehle(0);
        Turnier &t = v.turniere[0];
        t.runden[0].beendet = t.runden[1].beendet = "2026-12-19T12:00:00";
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        t.ablauf.runde = 1;
        t.ablauf.berichtErstellt = true;
        const int vorgabe = t.runden[0].zuQualifizieren;
        RundenSeite seite(k);
        seite.setzeRueckfrage([](const QString &, const QString &) { return true; });
        seite.resize(1200, 800);
        seite.show();
        seite.zeige(0);
        seite.waehleRunde(0);
        QApplication::processEvents();
        seite.korrigierenKnopf()->setFocus();
        seite.korrigierenKnopf()->click();
        QApplication::processEvents();
        QWidget *ziel = seite.focusWidget();
        const bool tabelle = qobject_cast<KreuzTabelle *>(ziel);
        if (ziel)
            taste(ziel, Qt::Key_Down);
        pruefe(tabelle && t.runden[0].zuQualifizieren == vorgabe,
               QStringLiteral("„Korrigieren …“: Fokus in den Kreuzen, Pfeiltaste ändert die Kreuzvorgabe nicht (%1, %2)")
                   .arg(ziel ? QString::fromLatin1(ziel->metaObject()->className()) : QStringLiteral("–"))
                   .arg(t.runden[0].zuQualifizieren));
        t.runden[0].zuQualifizieren = vorgabe;
        seite.waehleRunde(0);
        QSpinBox *feld = nullptr;
        for (QSpinBox *b : seite.kreuzAnsicht()->findChildren<QSpinBox *>())
            if (b != seite.gruppenzahl() && b != seite.startwert())
                feld = b;
        t.ablauf.vermerke.clear();
        if (feld)
            feld->setValue(vorgabe - 1);
        const QString vermerk = t.ablauf.vermerke.empty() ? QString() : QString::fromStdString(t.ablauf.vermerke.back().text);
        pruefe(feld && t.runden[0].zuQualifizieren == vorgabe - 1 && t.ablauf.vermerke.size() == 1
                   && vermerk.contains(QStringLiteral("Kreuzvorgabe: %1 → %2").arg(vorgabe).arg(vorgabe - 1)) && !t.ablauf.berichtErstellt,
               QStringLiteral("Beendete Runde: geänderte Kreuzvorgabe steht als Korrektur im Turnierbericht (%1)").arg(vermerk));

        // Ebenso im geführten Ablauf, mit „‹ Zurück“ wieder beim Festlegen der Runde.
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        t.ablauf.runde = 0;
        t.ablauf.vermerke.clear();
        t.ablauf.berichtErstellt = true;
        AblaufSeite ablauf(k, &seite);
        ablauf.setzeMeldung([](const QString &, const QString &) {});
        ablauf.setzeRueckfrage([](const QString &, const QString &) { return true; });
        ablauf.zeige(0);
        if (ablauf.vorgabe()->value() == vorgabe - 1)
            ablauf.vorgabe()->setValue(vorgabe);
        pruefe(t.runden[0].zuQualifizieren == vorgabe && t.ablauf.vermerke.size() == 1 && !t.ablauf.berichtErstellt
                   && QString::fromStdString(t.ablauf.vermerke.back().text).contains(QStringLiteral("Kreuzvorgabe: %1 → %2").arg(vorgabe - 1).arg(vorgabe)),
               QStringLiteral("Ablauf, beendete Runde: geänderte Kreuzvorgabe steht als Korrektur im Turnierbericht (%1)").arg(t.ablauf.vermerke.size()));

        EndrundeSeite endrunde(k);
        endrunde.setzeRueckfrage([](const QString &, const QString &) { return true; });
        endrunde.resize(1200, 800);
        endrunde.show();
        endrunde.zeige(0);
        QApplication::processEvents();
        endrunde.korrigierenKnopf()->setFocus();
        endrunde.korrigierenKnopf()->click();
        QApplication::processEvents();
        ziel = endrunde.focusWidget();
        pruefe(qobject_cast<WertungsTabelle *>(ziel), QStringLiteral("Endrunde, „Korrigieren …“: Fokus in den Plätzen (%1)")
                                                          .arg(ziel ? QString::fromLatin1(ziel->metaObject()->className()) : QStringLiteral("–")));
    }
}

} // namespace tz
