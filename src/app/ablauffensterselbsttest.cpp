// Selbsttest-Schritt „ablauffenster“: Befunde zu Turnierablauf und Fenstern (P2, 2027-01-01).
#include "uebersicht.h"
#include "ablaufseite.h"
#include "einstellungsseiten.h"
#include "hauptfenster.h"
#include "runden.h"
#include "seiten.h"
#include "stammseiten.h"
#include "zeitplanseite.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/engine.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/startgeld.h"
#include "kern/verfahren.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontInfo>
#include <QListWidget>
#include <QRadioButton>
#include <QStatusBar>
#include <QTableWidget>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace tz {

namespace {

// Führt `tun` aus; Meldungsfenster werden abgelehnt, Eingabefenster leer mit „OK“ bestätigt. Rückgabe: deren Texte.
QString fensterBei(const std::function<void()> &tun)
{
    QStringList texte;
    QTimer uhr;
    QObject::connect(&uhr, &QTimer::timeout, &uhr, [&texte] {
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (!w->isVisible())
                continue;
            if (auto *m = qobject_cast<QMessageBox *>(w)) {
                texte << m->text() + QLatin1Char('\n') + m->informativeText();
                m->reject();
            } else if (auto *e = qobject_cast<QInputDialog *>(w)) {
                texte << e->windowTitle();
                e->accept();
            }
        }
    });
    uhr.start(10);
    tun();
    return texte.join(QLatin1Char('\n'));
}

void beruhige()
{
    for (int i = 0; i < 6; ++i)
        QApplication::processEvents();
}

// Schrift wie bei 150 %, solange es das Objekt gibt.
class GrosseSchrift {
public:
    GrosseSchrift() : m_vorher(QApplication::font())
    {
        QFont f = m_vorher;
        if (f.pointSizeF() > 0)
            f.setPointSizeF(f.pointSizeF() * 1.5);
        else
            f.setPixelSize(f.pixelSize() * 3 / 2);
        QApplication::setFont(f);
    }
    ~GrosseSchrift() { QApplication::setFont(m_vorher); }

private:
    QFont m_vorher;
};

constexpr int kHoehe = 680; // 1280 x 720 ohne Titelleiste

} // namespace

void ablauffensterTest(const Veranstaltung &demo, const std::function<void(bool, const QString &)> &pruefe)
{
    Veranstaltung v = demo;
    Kontext k;
    k.v = &v;
    k.geaendert = [] {};
    const auto waehle = [&](std::size_t i) { k.regelwerk = &regelnDesTurniers(v, v.turniere[i]); };
    // Fragen und Meldungen der Ablaufseite mitschreiben.
    QStringList gefragt, gemeldet;
    const auto haken = [&](AblaufSeite &s, bool ja) {
        s.setzeRueckfrage([&gefragt, ja](const QString &t, const QString &x) { gefragt << t + QStringLiteral(": ") + x; return ja; });
        s.setzeMeldung([&gemeldet](const QString &t, const QString &x) { gemeldet << t + QStringLiteral(": ") + x; });
    };
    const auto aktion = [](QWidget &w, const char *name) { return w.findChild<QAction *>(QLatin1String(name)); };
    const auto neu = [&] { v = demo; gefragt.clear(); gemeldet.clear(); };

    // G-A12: nach „Zurück“ zum Check-in mit Sternchenpaaren keine falsche „Anwesenheit hat sich geändert“
    {
        neu();
        v.regelwerk.tso = "2027"; // erst diese Fassung kennt Sternchenpaare
        waehle(1);
        Turnier &t = v.turniere[1];
        // Genug Paare, damit nach der Vorrunde eine Zwischenrunde folgt, für die man gesetzt sein kann.
        for (int n = 0; static_cast<int>(t.meldungen.size()) < 30; ++n) {
            Starter neuer = v.starter.front();
            neuer.id = 7000 + n;
            v.starter.push_back(neuer);
            Meldung m = t.meldungen.front();
            m.starterId = neuer.id;
            m.startnummer = 700 + n;
            t.meldungen.push_back(m);
        }
        for (Meldung &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen[0].gesetztFuerRunde = t.meldungen[1].gesetztFuerRunde = 2;
        if (const auto &formen = regelnDesTurniers(v, t).regeln.sternchen.formen; !formen.empty())
            t.turnierform = formen.front();
        for (int n = 0; v.wertungsrichter.size() < 9; ++n) {
            Wertungsrichter w = v.wertungsrichter.front();
            w.id = 8000 + n;
            w.name += " " + std::to_string(n);
            w.verein.name = "Verein " + std::to_string(n);
            v.wertungsrichter.push_back(w);
        }
        t.wertungsrichterIds.clear();
        for (std::size_t n = 0; n < 9; ++n)
            t.wertungsrichterIds.push_back(v.wertungsrichter[n].id);
        t.rollen = v.turniere[0].rollen;
        t.runden.clear();
        t.ablauf = {};
        t.ablauf.schritt = Ablaufschritt::Checkin;
        AblaufSeite s(k, nullptr);
        haken(s, true);
        s.zeige(1);
        const bool sterne = !sternchenpaare(t, regelnDesTurniers(v, t), true, true).empty();
        const bool angelegt = s.weiter() && !t.runden.empty();
        t.ablauf.schritt = Ablaufschritt::Checkin;
        gefragt.clear();
        s.zeige(1);
        const bool weiter = s.weiter();
        pruefe(sterne && angelegt && weiter && !gefragt.join(u' ').contains(QStringLiteral("neu angelegt")),
               QStringLiteral("G-A12: erneutes „Weiter“ im Check-in fragt bei Sternchenpaaren nicht nach (%1 %2 %3: %4 %5)")
                   .arg(sterne).arg(angelegt).arg(weiter).arg((gefragt + gemeldet).join(u' '), QString::fromStdString(weiterGesperrt(v, t, AblaufSeite::kontextFuer(v, &t, k.regelwerk)))));
    }

    // UX3-3: eine getanzte, beendete Runde wird nicht neu ausgelost
    {
        neu();
        waehle(0);
        v.turniere[0].runden[0].beendet = "2026-12-19T12:00:00";
        RundenSeite s(k);
        s.zeige(0);
        s.waehleRunde(0);
        pruefe(!s.losKnopf()->isEnabled(), QStringLiteral("UX3-3: „Neu auslosen“ in der beendeten Runde gesperrt"));
    }

    // UX3-2 und UX3-4: Angaben auf der Turnierseite
    {
        neu();
        waehle(0);
        Turnier &t = v.turniere[0];
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.ergebnislisteErstellt = t.ablauf.berichtErstellt = t.ablauf.esvErstellt = true;
        TurnierSeite s(k);
        s.zeige(0);
        const auto waehleAnderes = [&](QComboBox *b) {
            const QString bisher = b->currentData().toString();
            for (int i = 0; i < b->count(); ++i)
                if (const QString d = b->itemData(i).toString(); !d.isEmpty() && d != bisher && !d.startsWith(u'\x01')) {
                    b->setCurrentIndex(i);
                    emit b->activated(i);
                    return true;
                }
            return false;
        };
        const std::string klasse = t.startklasse;
        const bool gewechselt = waehleAnderes(s.startklassenWahl());
        pruefe(gewechselt && t.startklasse != klasse && !t.ablauf.ergebnislisteErstellt && !t.ablauf.berichtErstellt && !t.ablauf.esvErstellt,
               QStringLiteral("UX3-2: nach der Klassenänderung gelten Ergebnisliste, Bericht und ESV-Datei nicht mehr als erledigt"));
        const std::string art = t.wettbewerbsart;
        bool versucht = false;
        const QString text = fensterBei([&] { versucht = waehleAnderes(s.wettbewerbsartWahl()); });
        pruefe(versucht && t.wettbewerbsart == art,
               QStringLiteral("UX3-4: Wettbewerbsart im gewerteten Turnier bleibt (%1 → %2, %3)")
                   .arg(QString::fromStdString(art), QString::fromStdString(t.wettbewerbsart), text));
    }

    // OP-3: Der Reiter „Runden“ zeigt den an der Runde festgelegten Schnitt
    {
        neu();
        waehle(0);
        Turnier &t = v.turniere[0];
        RundenSeite s(k);
        int r = -1, wahl = 0;
        for (int i = 0; i < static_cast<int>(t.runden.size()) && r < 0; ++i) {
            s.zeige(0);
            s.waehleRunde(i);
            for (int e = 0; e < s.schnitt()->count(); ++e)
                if (e != s.schnitt()->currentIndex()) {
                    r = i;
                    wahl = s.schnitt()->itemData(e).toInt();
                }
        }
        if (r >= 0) {
            t.runden[static_cast<std::size_t>(r)].schnitt = wahl;
            RundenSeite neue(k);
            neue.zeige(0);
            neue.waehleRunde(r);
            pruefe(neue.schnitt()->currentData().toInt() == wahl,
                   QStringLiteral("OP-3: festgelegter Schnitt %1 ist vorgewählt (%2)").arg(wahl).arg(neue.schnitt()->currentData().toInt()));
        } else {
            pruefe(false, QStringLiteral("OP-3: keine Runde mit mehreren Schnitten"));
        }
    }

    // R2-UX-5: Die leere Veranstaltung nennt nur Wege, die es gibt
    {
        neu();
        waehle(0);
        v.turniere.clear();
        VeranstaltungSeite s(k);
        s.zeige(-1);
        QString text;
        for (const QLabel *l : s.findChildren<QLabel *>())
            if (l->text().startsWith(QStringLiteral("Noch keine Turniere")))
                text = l->text();
        pruefe(text.contains(QStringLiteral("Neues Turnier")) && !text.contains(QStringLiteral("Turnier hinzufügen")),
               QStringLiteral("R2-UX-5: %1").arg(text));
    }

    // R2-UX-4: Die Übersicht nennt ein Turnier ohne Turnierende offen und zählt es nicht als erledigt
    {
        neu();
        waehle(0);
        v.turniere.resize(1);
        Turnier &t = v.turniere[0];
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        UebersichtSeite s(k);
        s.resize(1200, 800);
        s.show();
        s.zeige(-1);
        beruhige();
        QString text;
        for (const QLabel *l : s.findChildren<QLabel *>())
            text += l->text() + u'\n';
        pruefe(text.contains(QStringLiteral("1 Turnierende offen")) && text.contains(QStringLiteral("0 von 1")),
               QStringLiteral("R2-UX-4: Übersicht nennt das offene Turnierende (%1)").arg(berechneUebersicht(v).erledigt));
    }

    // R2-UX-6 und R2-MOD-4: Abschluss trotz offener Punkte
    {
        neu();
        waehle(0);
        Turnier &t = v.turniere[0];
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = static_cast<int>(t.runden.size()) - 1;
        AblaufSeite s(k, nullptr);
        haken(s, false);
        s.zeige(0);
        fensterBei([&] { s.trotzdemKnopf()->click(); });
        pruefe(gemeldet.join(u' ').contains(QStringLiteral("Ohne Begründung")),
               QStringLiteral("R2-UX-6: „OK“ ohne Begründung wird gemeldet (%1)").arg(gemeldet.join(u' ')));
        gefragt.clear();
        s.schliesseTrotzdemAb(QStringLiteral("Selbsttest"));
        pruefe(gefragt.join(u' ').contains(QStringLiteral("Saalmonitor")),
               QStringLiteral("R2-MOD-4: die Rückfrage zum Abschluss nennt den Saalmonitor (%1)").arg(gefragt.join(u' ')));
    }

    // R2-KW-6: Löschen mit bezahlten Meldungen nennt das Geld
    {
        neu();
        waehle(0);
        v.turniere[0].startgeld = 1200;
        Zahlung z;
        z.kennung = "selbsttest-1";
        z.starterId = v.turniere[0].meldungen[0].starterId;
        z.betrag = 1200;
        z.zeitpunkt = "2026-12-19T10:00:00";
        v.zahlungen.push_back(z);
        const QString text = fensterBei([&] { TurniereSeite::darfLoeschen(k, nullptr, 0); });
        pruefe(text.contains(QStringLiteral("Startgeld")), QStringLiteral("R2-KW-6: %1").arg(text));
    }

    // R2-UX-2: Vorkommnisse schon während des Turniers
    {
        neu();
        waehle(0);
        Turnier &t = v.turniere[0];
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        AblaufSeite s(k, nullptr);
        haken(s, true);
        s.setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Musikanlage ausgefallen"); });
        s.zeige(0);
        QAction *a = aktion(s, "vorkommnis");
        if (a && a->isVisible())
            a->trigger();
        pruefe(a && QString::fromStdString(t.ablauf.vorkommnisse).contains(QStringLiteral("Musikanlage ausgefallen")),
               QStringLiteral("R2-UX-2: Vorkommnis im Schritt „Wertung“ eintragen"));
    }

    // R2-UX-3: Disqualifikation und Rückzug auch im Schritt „Qualifikation“
    {
        neu();
        waehle(0);
        Turnier &t = v.turniere[0];
        t.ablauf.schritt = Ablaufschritt::Qualifikation;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 0;
        AblaufSeite s(k, nullptr);
        haken(s, true);
        s.zeige(0);
        QAction *dq = aktion(s, "ausfallPaar"), *zurueck = aktion(s, "rueckzug");
        const auto vorher = t.runden[0].ausfaelle.size();
        if (zurueck && zurueck->isVisible())
            fensterBei([&] { zurueck->trigger(); });
        pruefe(dq && dq->isVisible() && zurueck && zurueck->isVisible() && t.runden[0].ausfaelle.size() == vorher
                   && gemeldet.join(u' ').contains(QStringLiteral("nächste Runde"), Qt::CaseInsensitive),
               QStringLiteral("R2-UX-3: „Qualifikation“ bietet Disqualifikation und Rückzug (mit Weg) (%1)").arg(gemeldet.join(u' ')));
    }

    // R4-UX-1 (Prüfrunde 4, 2027-01-01): Auch nach der Endrunde wird noch disqualifiziert, ohne „Zurück“.
    for (const Ablaufschritt schritt : {Ablaufschritt::Endrundenergebnis, Ablaufschritt::Turnierende}) {
        neu();
        waehle(0);
        Turnier &t = v.turniere[0];
        t.ablauf.schritt = schritt;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = static_cast<int>(t.runden.size()) - 1;
        t.ablauf.ergebnislisteErstellt = true;
        t.runden.back().ausfaelle.clear();
        const int nr = t.runden.back().startnummern.front(), taenze = static_cast<int>(effektiveTaenze(t, t.runden.back()).size());
        AblaufSeite s(k, nullptr);
        haken(s, true);
        s.zeige(0);
        QAction *dq = aktion(s, "ausfallPaar");
        bool vorgewaehlt = false;
        const bool da = dq && dq->isVisible();
        if (da) {
            QTimer::singleShot(0, [&] {
                auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                const auto felder = d ? d->findChildren<QComboBox *>() : QList<QComboBox *>{};
                if (felder.size() != 3)
                    return d ? d->reject() : void();
                vorgewaehlt = felder[1]->currentIndex() == taenze && felder[2]->currentIndex() == static_cast<int>(Ausfallart::Disqualifikation);
                felder[0]->setCurrentIndex(0);
                for (QLineEdit *e : d->findChildren<QLineEdit *>())
                    e->setText(QStringLiteral("Selbsttest"));
                d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
            });
            dq->trigger();
        }
        const auto &aus = t.runden.back().ausfaelle;
        pruefe(da && vorgewaehlt && aus.size() == 1 && aus[0].startnummer == nr && aus[0].abTanz == taenze
                   && aus[0].art == Ausfallart::Disqualifikation && !t.ablauf.ergebnislisteErstellt && t.ablauf.schritt == schritt,
               QStringLiteral("R4-UX-1: Disqualifikation im Schritt %1 (angeboten %2, „nach der Runde“ vorgewählt %3, Vermerke %4)")
                   .arg(static_cast<int>(schritt)).arg(da).arg(vorgewaehlt).arg(aus.size()));
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        s.zeige(0);
        pruefe(dq && !dq->isVisible(), QStringLiteral("R4-UX-1: im abgeschlossenen Turnier nicht mehr"));
    }

    // R4-TL-3 (Prüfrunde 4, 2027-01-01): Der Wechsel des Wertungssystems im Finale verwirft Startfolge und Tanzfolge nur nach Rückfrage.
    for (const bool vonAjs : {true, false}) {
        neu();
        v.regelwerk.wdsf = "2027";
        Turnier &t = v.turniere[0];
        t.zulassung = "WDSF";
        t.verband = "WDSF";
        t.turnierform = "WDSF Open";
        t.startgruppe = "Adult";
        t.startklasse.clear();
        t.runden.clear();
        t.stichrunden.clear();
        t.meldungen.resize(std::min<std::size_t>(t.meldungen.size(), 6));
        for (Meldung &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Anwesend;
        waehle(0);
        const Regelwerk &w = regelnDesTurniers(v, t);
        std::string f;
        const bool angelegt = legeErsteRundeAn(t, false, w, &f) && istPlatzierungsrunde(t.runden[0]);
        std::string ajs, plaetze;
        if (angelegt)
            for (const Wertungsangebot &x : zulaessigeWertungen(t, 0, w))
                (x.erfassung == "ajsWerte" ? ajs : plaetze) = x.name;
        const bool bereit = angelegt && !ajs.empty() && !plaetze.empty() && stelleRundeAufWertungUm(t, 0, vonAjs ? ajs : plaetze, w, &f);
        pruefe(bereit && istAjsRunde(t.runden[0]) == vonAjs, QStringLiteral("R4-TL-3: Lage angelegt (%1)").arg(QString::fromStdString(f)));
        if (!bereit)
            continue;
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 0;
        AblaufSeite s(k, nullptr);
        const auto wechsle = [&](bool ja) {
            gefragt.clear();
            haken(s, ja);
            s.zeige(0);
            auto *c = s.findChild<QComboBox *>(QStringLiteral("wertungsverfahren"));
            c->setCurrentIndex(1 - c->currentIndex());
            emit c->activated(c->currentIndex());
            return c->currentData().toInt() == static_cast<int>(t.runden[0].verfahren); // die Auswahl zeigt den Stand
        };
        // Ohne Startfolge ist nichts verloren: keine Frage.
        const bool a1 = wechsle(false), frei = gefragt.isEmpty() && istAjsRunde(t.runden[0]) != vonAjs;
        const bool a2 = wechsle(false), zurueck = gefragt.isEmpty() && istAjsRunde(t.runden[0]) == vonAjs;
        pruefe(a1 && a2 && frei && zurueck, QStringLiteral("R4-TL-3: ohne Startfolge wird nicht gefragt (%1)").arg(gefragt.join(u' ')));
        t.runden[0].auslosung.herkunft = Losherkunft::VonHand;
        t.runden[0].auslosung.gruppen.assign(effektiveTaenze(t, t.runden[0]).size(), {t.runden[0].startnummern});
        const bool b1 = wechsle(false);
        pruefe(b1 && gefragt.size() == 1 && hatAuslosung(t.runden[0]) && istAjsRunde(t.runden[0]) == vonAjs,
               QStringLiteral("R4-TL-3: mit Startfolge fragt der Wechsel, „Nein“ lässt alles stehen (von AJS %1: %2)").arg(vonAjs).arg(gefragt.join(u' ')));
        wechsle(true);
        pruefe(gefragt.size() == 1 && istAjsRunde(t.runden[0]) != vonAjs, QStringLiteral("R4-TL-3: „Ja“ stellt um"));
        // Eigene Tanzfolge, noch nichts gelost.
        t.runden[0].auslosung = {};
        t.runden[0].taenze = effektiveTaenze(t, t.runden[0]);
        std::reverse(t.runden[0].taenze.begin(), t.runden[0].taenze.end());
        const auto eigene = t.runden[0].taenze;
        const bool vorher = istAjsRunde(t.runden[0]);
        wechsle(false);
        pruefe(gefragt.size() == 1 && t.runden[0].taenze == eigene && istAjsRunde(t.runden[0]) == vorher,
               QStringLiteral("R4-TL-3: eigene Tanzfolge geht nicht ungefragt verloren (%1)").arg(gefragt.join(u' ')));
    }

    // R2-FL-1: Die Knöpfe der offenen Punkte bleiben in der Liste
    {
        neu();
        waehle(0);
        Turnier &t = v.turniere[0];
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = static_cast<int>(t.runden.size()) - 1;
        AblaufSeite s(k, nullptr);
        haken(s, false);
        s.zeige(0);
        s.resize(1280, kHoehe);
        s.show();
        beruhige();
        const GrosseSchrift gross; // erst jetzt: größere Schrift im laufenden Programm
        s.resize(640, kHoehe);
        beruhige();
        QListWidget *l = s.offenePunkte();
        int knoepfe = 0;
        QStringList draussen;
        for (const QPushButton *b : l->findChildren<QPushButton *>()) {
            ++knoepfe;
            const QRect r(b->mapTo(l->viewport(), QPoint()), b->size());
            const QRect zeile = b->parentWidget()->rect();
            if (r.left() < 0 || r.right() >= l->viewport()->width() || !zeile.contains(b->geometry()) || b->width() < b->sizeHint().width())
                draussen << b->text();
        }
        pruefe(knoepfe > 0 && draussen.isEmpty(), QStringLiteral("R2-FL-1: Knöpfe der offenen Punkte sichtbar (%1, Liste %2, außerhalb: %3)")
                                                      .arg(knoepfe).arg(l->viewport()->width()).arg(draussen.join(u',')));
    }

    // R2-FL-2: „Wertungsrichter: Ausfall / Tausch“ passt auf den Bildschirm
    {
        neu();
        waehle(0);
        const GrosseSchrift gross;
        Turnier &t = v.turniere[0];
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 0;
        AblaufSeite s(k, nullptr);
        haken(s, false);
        s.zeige(0);
        QSize mindest;
        QTimer::singleShot(0, [&] {
            if (auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                const auto radios = d->findChildren<QRadioButton *>();
                if (radios.size() > 1 && radios[1]->isEnabled())
                    radios[1]->setChecked(true);
                for (QComboBox *b : d->findChildren<QComboBox *>())
                    if (b->count() && b->itemData(b->count() - 1).toInt() == 0)
                        b->setCurrentIndex(b->count() - 1);
                beruhige();
                mindest = d->minimumSizeHint().expandedTo(d->minimumSize());
                if (d->layout())
                    mindest = mindest.expandedTo(d->layout()->totalMinimumSize());
                d->reject();
            }
        });
        s.wrAusfallAktion()->trigger();
        pruefe(mindest.isValid() && mindest.height() <= kHoehe && mindest.width() <= 1280,
               QStringLiteral("R2-FL-2: Dialog mindestens %1 x %2").arg(mindest.width()).arg(mindest.height()));
    }

    // R2-FL-4: Die Rundenansicht passt und zeigt Zeilen der Auswertung
    {
        neu();
        waehle(0);
        const GrosseSchrift gross;
        RundenSeite s(k);
        s.zeige(0);
        s.waehleRunde(0);
        s.resize(1000, kHoehe);
        s.show();
        beruhige();
        const QTableWidget *a = s.auswertung();
        const int sichtbar = a->visibleRegion().boundingRect().height();
        const int zeile = a->rowCount() ? a->rowHeight(0) : 30;
        const int hoch = s.minimumSizeHint().height();
        pruefe(hoch <= kHoehe && a->viewport()->height() >= 2 * zeile,
               QStringLiteral("R2-FL-4: Rundenansicht mindestens %1 hoch, Auswertung %2 (sichtbar %3, Zeile %4)")
                   .arg(hoch).arg(a->viewport()->height()).arg(sichtbar).arg(zeile));
    }

    // R2-FL-5: Der Standtext quetscht den Zeitplan nicht
    {
        neu();
        waehle(0);
        const GrosseSchrift gross;
        ZeitplanSeite s(k);
        s.zeige(-1);
        auto *stand = s.findChild<QLabel *>(QStringLiteral("zeitplanStand"));
        if (stand)
            stand->setText(QStringLiteral("Noch leer. Turniere aus „Noch nicht eingeplant“ auf die Zeitachse ziehen oder alle auf einmal einplanen."));
        beruhige();
        const int breit = s.minimumSizeHint().width();
        pruefe(stand && breit <= 1000, QStringLiteral("R2-FL-5: Zeitplanseite mindestens %1 breit").arg(breit));
    }

    // R2-FL-6: „Starter“, „Nach Turnieren“ macht das Hauptfenster nicht breiter als den Bildschirm
    {
        neu();
        const GrosseSchrift gross;
        Hauptfenster h;
        h.setzeVeranstaltung(demo);
        h.zeigeSeite(Seitenart::Starter);
        if (auto *seite = h.findChild<StarterSeite *>())
            seite->zeigeNachTurnieren(0);
        h.resize(1280, kHoehe);
        h.show();
        beruhige();
        const int breit = h.minimumSizeHint().width();
        pruefe(breit <= 1280, QStringLiteral("R2-FL-6: Hauptfenster mindestens %1 breit").arg(breit));
    }

    // R2-DB-3: Hinweis bei vielen offenen Turnierfenstern
    {
        neu();
        while (v.turniere.size() < 11) {
            Turnier t = v.turniere[0];
            t.id = 5000 + static_cast<int>(v.turniere.size());
            v.turniere.push_back(t);
        }
        Hauptfenster h;
        h.setzeVeranstaltung(v);
        for (int i = 0; i < 4; ++i)
            h.oeffneTurnierfenster(i);
        const QString wenige = h.statusBar()->currentMessage();
        for (int i = 4; i < 10; ++i)
            h.oeffneTurnierfenster(i);
        const QString viele = h.statusBar()->currentMessage();
        pruefe(!wenige.contains(QStringLiteral("Turnierfenster")) && viele.contains(QStringLiteral("10 Turnierfenster")),
               QStringLiteral("R2-DB-3: ab 10 offenen Turnierfenstern ein Hinweis (%1)").arg(viele));
        h.schliesseTurnierfenster();
    }

    // R3-DTV-Z-02: Der Ausfalldialog warnt vor ungleich großen WR-Gruppen
    {
        neu();
        waehle(0);
        Turnier &t = v.turniere[0];
        t.wertungsrichterIds.resize(4);
        t.runden[0].wrGruppen.resize(2);
        t.runden[0].wrGruppen[0].wertungsrichterIds = {t.wertungsrichterIds[0], t.wertungsrichterIds[1]};
        t.runden[0].wrGruppen[1].wertungsrichterIds = {t.wertungsrichterIds[2], t.wertungsrichterIds[3]};
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 0;
        AblaufSeite s(k, nullptr);
        haken(s, false);
        s.zeige(0);
        QString warnung;
        QTimer::singleShot(0, [&] {
            if (auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                if (auto *w = d->findChild<QComboBox *>()) {
                    w->setCurrentIndex(0);
                }
                for (QRadioButton *r : d->findChildren<QRadioButton *>())
                    if (r->isEnabled()) {
                        r->setChecked(true); // der erste: „mit den verbliebenen weiterwerten“
                        break;
                    }
                beruhige();
                if (const auto *l = d->findChild<QLabel *>(QStringLiteral("wrAusfallGruppenWarnung")); l && l->isVisibleTo(d))
                    warnung = l->text();
                d->reject();
            }
        });
        s.wrAusfallAktion()->trigger();
        pruefe(warnung.contains(QStringLiteral("ungleich")), QStringLiteral("R3-DTV-Z-02: %1").arg(warnung));
    }

    const auto knopfMit = [](QWidget &w, const QString &anfang) -> QPushButton * {
        for (QPushButton *b : w.findChildren<QPushButton *>())
            if (b->text().startsWith(anfang))
                return b;
        return nullptr;
    };

    // R2-TQ-1: „Korrektur: Turnier wieder öffnen …“
    {
        neu();
        waehle(0);
        Turnier &t = v.turniere[0];
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        AblaufSeite s(k, nullptr);
        haken(s, true);
        s.setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Tippfehler"); });
        s.zeige(0);
        if (QPushButton *b = knopfMit(s, QStringLiteral("Korrektur: Turnier wieder")))
            b->click();
        pruefe(t.ablauf.zustand != Ablaufzustand::Abgeschlossen, QStringLiteral("R2-TQ-1: „Turnier wieder öffnen“ über den Knopf"));
    }

    // R2-TQ-1: „Paar zieht zurück …“ und „Rückzug zurücknehmen …“
    {
        neu();
        waehle(0);
        Turnier &t = v.turniere[0];
        t.runden.resize(1);
        Runde &r = t.runden[0];
        r.kreuzsummen.clear();
        r.wertungen.assign(r.wertungen.size(), std::vector<std::vector<int>>(r.wertungen.empty() ? 0 : r.wertungen[0].size(), std::vector<int>(r.startnummern.size(), 0)));
        r.erfassteZettel.clear();
        r.beendet.clear();
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 0;
        AblaufSeite s(k, nullptr);
        haken(s, true);
        s.setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Selbsttest"); });
        s.zeige(0);
        const auto vorher = r.ausfaelle.size();
        QTimer::singleShot(0, [] {
            if (auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                if (auto *paar = d->findChild<QComboBox *>())
                    paar->setCurrentIndex(0);
                d->accept();
            }
        });
        if (QAction *a = aktion(s, "rueckzug"))
            a->trigger();
        const bool gezogen = t.runden[0].ausfaelle.size() == vorher + 1;
        pruefe(gezogen, QStringLiteral("R2-TQ-1: Rückzug über „Sonderfall“ (%1)").arg(gemeldet.join(u' ')));
        if (QPushButton *b = knopfMit(s, QStringLiteral("Rückzug zurücknehmen")))
            fensterBei([&] { b->click(); });
        pruefe(gezogen && t.runden[0].ausfaelle.size() == vorher, QStringLiteral("R2-TQ-1: „Rückzug zurücknehmen“ über den Knopf"));
    }

    // R2-TQ-1: „Wertungsrichter einchecken …“
    {
        neu();
        waehle(0);
        int gerufen = -2;
        k.wrCheckin = [&gerufen](int i) { gerufen = i; };
        Turnier &t = v.turniere[0];
        t.ablauf.schritt = Ablaufschritt::Pruefung;
        AblaufSeite s(k, nullptr);
        haken(s, true);
        s.zeige(0);
        s.wrEincheckenKnopf()->click();
        pruefe(gerufen == 0, QStringLiteral("R2-TQ-1: „Wertungsrichter einchecken“ öffnet den Check-in (%1)").arg(gerufen));
        k.wrCheckin = {};
    }

    // R2-TQ-1: „Paar nachrücken lassen …“ und „Nachrücken zurücknehmen …“, „Vermerk entfernen …“, „Stichrunde entfernen …“,
    // „Kleines Finale zurücknehmen …“, Wertungsrichter-Tausch zurücknehmen
    {
        const auto menue = [](QWidget &w, const QString &anfang) -> QAction * {
            for (QAction *a : w.findChildren<QAction *>())
                if (a->text().startsWith(anfang))
                    return a;
            return nullptr;
        };
        const auto bediene = [&](const char *was, const std::function<void(Turnier &)> &lage,
                                 const std::function<void(AblaufSeite &, Turnier &)> &tun) {
            neu();
            waehle(0);
            Turnier &t = v.turniere[0];
            t.ablauf.zustand = Ablaufzustand::Laeuft;
            t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
            t.ablauf.runde = 0;
            lage(t);
            AblaufSeite s(k, nullptr);
            haken(s, true);
            s.setzeTexteingabe([](const QString &, const QString &) { return QStringLiteral("Selbsttest"); });
            s.zeige(0);
            pruefe(true, QStringLiteral("R2-TQ-1: Lage für %1").arg(QString::fromUtf8(was)));
            tun(s, t);
        };
        bediene(
            "Nachrücken",
            [](Turnier &t) {
                t.verband = "TAF"; // beim DTV rückt niemand nach
                t.runden.resize(1);
                Runde zweite = t.runden[0];
                zweite.startnummern.resize(zweite.startnummern.size() / 2);
                zweite.kreuzsummen.clear();
                zweite.wertungen.clear();
                zweite.erfassteZettel.clear();
                zweite.beendet.clear();
                t.runden.push_back(zweite);
                t.ablauf.runde = 1;
            },
            [&](AblaufSeite &s, Turnier &t) {
                QAction *a = menue(s, QStringLiteral("Paar nachrücken lassen"));
                if (a)
                    a->trigger();
                const auto nach = t.runden[1].nachgerueckt.size();
                pruefe(a && nach > 0, QStringLiteral("R2-TQ-1: „Paar nachrücken lassen“ (%1 %2)").arg(nach).arg(gemeldet.join(u' ')));
                QPushButton *b = knopfMit(s, QStringLiteral("Nachrücken zurücknehmen"));
                if (b)
                    fensterBei([&] { b->click(); });
                pruefe(b && nach > 0 && t.runden[1].nachgerueckt.size() < nach, QStringLiteral("R2-TQ-1: „Nachrücken zurücknehmen“ (%1)").arg(gemeldet.join(u' ')));
            });
        bediene(
            "Vermerk",
            [](Turnier &t) {
                t.runden[0].ausfaelle.clear(); // genau ein Vermerk, dann braucht es keine Auswahl
                t.runden[0].trickvermerke.clear();
                t.runden[0].verwarnungen.clear();
                t.ablauf.schritt = Ablaufschritt::Wertung; // nur dort steht die Liste
                t.runden[0].schrittvermerke = {{t.runden[0].startnummern.front(), false}};
            },
            [&](AblaufSeite &s, Turnier &t) {
                if (QPushButton *b = knopfMit(s, QStringLiteral("Vermerk entfernen")))
                    fensterBei([&] { b->click(); });
                pruefe(t.runden[0].schrittvermerke.empty(), QStringLiteral("R2-TQ-1: „Vermerk entfernen“ (%1)").arg(gemeldet.join(u' ')));
            });
        bediene(
            "Stichrunde",
            [](Turnier &t) {
                Stichrunde r;
                r.startnummern = {t.runden[0].startnummern[0], t.runden[0].startnummern[1]};
                t.stichrunden.push_back(r);
                t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
                t.ablauf.runde = static_cast<int>(t.runden.size()) - 1;
            },
            [&](AblaufSeite &s, Turnier &t) {
                QAction *a = menue(s, QStringLiteral("Stichrunde entfernen"));
                if (a)
                    fensterBei([&] { a->trigger(); });
                pruefe(a && t.stichrunden.empty(), QStringLiteral("R2-TQ-1: „Stichrunde entfernen“ (%1)").arg(gemeldet.join(u' ')));
            });
        bediene(
            "Kleines Finale",
            [](Turnier &t) {
                t.runden.resize(1);
                t.runden.resize(3, t.runden[0]);
                t.runden[1].siegerWeiter = true;
                for (int i : {1, 2}) {
                    t.runden[static_cast<std::size_t>(i)].wertungen.clear();
                    t.runden[static_cast<std::size_t>(i)].kreuzsummen.clear();
                    t.runden[static_cast<std::size_t>(i)].erfassteZettel.clear();
                    t.runden[static_cast<std::size_t>(i)].beendet.clear();
                }
                t.ablauf.schritt = Ablaufschritt::Qualifikation;
            },
            [&](AblaufSeite &s, Turnier &t) {
                if (QPushButton *b = knopfMit(s, QStringLiteral("Kleines Finale zurücknehmen")))
                    fensterBei([&] { b->click(); });
                pruefe(t.runden.size() == 1, QStringLiteral("R2-TQ-1: „Kleines Finale zurücknehmen“ (%1 %2)").arg(t.runden.size()).arg(gemeldet.join(u' ')));
            });
        bediene(
            "Wertungsrichter-Tausch",
            [](Turnier &t) {
                Gerichtswechsel w;
                w.nachher = t.wertungsrichterIds;
                w.vorher = t.wertungsrichterIds;
                w.altId = 7999;
                w.vorher.back() = w.altId;
                w.abRunde = 1;
                t.runden.resize(1);
                t.ablauf.gerichtswechsel.push_back(w);
            },
            [&](AblaufSeite &s, Turnier &t) {
                QAction *a = menue(s, QStringLiteral("Ausfall / Tausch eines Wertungsrichters zurücknehmen"));
                if (a)
                    fensterBei([&] { a->trigger(); });
                pruefe(a && !t.wertungsrichterIds.empty() && t.wertungsrichterIds.back() == 7999,
                       QStringLiteral("R2-TQ-1: Wertungsrichter-Tausch zurücknehmen (%1)").arg(gemeldet.join(u' ')));
            });
    }

    // R2-TQ-9: „Papierhafte Durchführung“
    {
        neu();
        waehle(0);
        Turnier &t = v.turniere[0];
        t.ablauf.schritt = Ablaufschritt::Turnierende;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = static_cast<int>(t.runden.size()) - 1;
        AblaufSeite s(k, nullptr);
        haken(s, true);
        s.zeige(0);
        s.papierhaft()->setChecked(true);
        const bool papier = t.ablauf.papierhaft && !s.unterschrieben()->isHidden();
        s.papierhaft()->setChecked(false);
        pruefe(papier && !t.ablauf.papierhaft && s.unterschrieben()->isHidden(),
               QStringLiteral("R2-TQ-9: „Papierhafte Durchführung“ wirkt und zeigt die Unterschriften"));
    }

    // R2-TQ-3: Schließen mit offener Veranstaltung fragt nach
    {
        neu();
        Hauptfenster h;
        h.setzeVeranstaltung(demo);
        h.show();
        h.zeigeSeite(Seitenart::Veranstaltung);
        beruhige();
        QDateEdit *bis = h.veranstaltungSeite()->bisFeld(); // eine Änderung, sonst gibt es nichts zu verwerfen
        bis->setDate(bis->date().addDays(1));
        emit bis->editingFinished();
        beruhige();
        bool zu = true;
        const QString frage = fensterBei([&] { zu = h.close(); });
        pruefe(!zu && h.isVisible() && !frage.isEmpty(), QStringLiteral("R2-TQ-3: Schließen fragt und lässt sich abbrechen (%1)").arg(frage));
    }

    // R2-TQ-6: Sperrabgleich vor dem Rundenstart, über „Weiter“
    {
        neu();
        waehle(0);
        Turnier &t = v.turniere[0];
        t.runden.resize(1);
        Runde &r = t.runden[0];
        r.beendet.clear();
        r.erfassteZettel.clear();
        r.kreuzsummen.clear();
        for (auto &wr : r.wertungen)
            for (auto &tanz : wr)
                std::fill(tanz.begin(), tanz.end(), 0);
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 0;
        for (const Meldung &m : t.meldungen)
            if (m.startnummer == r.startnummern.front())
                for (Starter &x : v.starter)
                    if (x.id == m.starterId)
                        x.gesperrt = true;
        AblaufSeite s(k, nullptr);
        haken(s, true);
        s.zeige(0);
        const bool gelost = s.lose(2);
        gemeldet.clear();
        const bool weiter = s.weiter();
        pruefe(gelost && !weiter && gemeldet.join(u' ').contains(QStringLiteral("Feld der Runde geändert")),
               QStringLiteral("R2-TQ-6: „Weiter“ meldet die Sperre und hält an (%1 %2 %3)").arg(gelost)
                   .arg(gemeldet.join(u' '), QString::fromStdString(weiterGesperrt(v, t, AblaufSeite::kontextFuer(v, &t, k.regelwerk)))));
    }

    // R5-TL-1: Auch nach „Zurück“ wird eine gewertete Runde im Ablauf nicht neu ausgelost
    for (const bool gewertet : {false, true}) {
        neu();
        waehle(0);
        Turnier &t = v.turniere[0];
        t.runden.resize(1);
        Runde &r = t.runden[0];
        r.beendet.clear();
        r.erfassteZettel.clear();
        r.kreuzsummen.clear();
        r.lifts.clear();
        for (auto &tanz : r.wertungen)
            for (auto &zeile : tanz)
                std::fill(zeile.begin(), zeile.end(), 0);
        loseRunde(t, r, losartDerRunde(t, r, regelnDesTurniers(v, t)), 2, 1, "2027-01-02T12:00:00");
        t.ablauf.schritt = Ablaufschritt::Rundenermittlung;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.runde = 0;
        if (gewertet)
            r.wertungen[0][0][0] = 1;
        const auto vorher = r.auslosung.gruppen;
        AblaufSeite s(k, nullptr);
        haken(s, true);
        s.zeige(0);
        const bool gelost = s.lose(3);
        pruefe(hatAuslosung(r) && gelost == !gewertet && (r.auslosung.gruppen == vorher) == gewertet,
               QStringLiteral("R5-TL-1: Runde %1 gewertet, neu gelost: %2").arg(gewertet ? QStringLiteral("schon") : QStringLiteral("noch nicht")).arg(gelost));
    }

    // R2-TQ-7: Der Startgeldhinweis steht auf der Turnierseite
    {
        neu();
        waehle(0);
        v.turniere[0].startgeld = 99900;
        v.turniere[0].turnierform = "OT";
        v.turniere[0].startgruppe = "Junioren I";
        TurnierSeite s(k);
        s.zeige(0);
        bool gesehen = false;
        for (const QLabel *l : s.findChildren<QLabel *>())
            gesehen = gesehen || (l->text().contains(QStringLiteral("höchstens")) && l->text().contains(QStringLiteral("Gilt für jede Meldung")));
        const bool grenze = !startgeldHinweis(v.turniere[0]).empty();
        pruefe(grenze && gesehen, QStringLiteral("R2-TQ-7: Höchstgrenze des Startgelds auf der Seite (%1 %2)").arg(grenze).arg(gesehen));
    }
}

} // namespace tz
