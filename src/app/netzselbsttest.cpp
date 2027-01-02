// Selbsttest-Schritt Mehrplatz Stufe 2a: Kennungsvergabe, Hauptrechner
// (Hauptfenster des Selbsttests) stellt bereit, ein zweites Hauptfenster im
// selben Prozess findet die Veranstaltung, koppelt, zeigt sie nur lesend und
// bekommt Änderungen. Ankündigungen über das In-Speicher-Netz, Verbindung
// über TLS auf localhost mit Port 0 (keine festen Ports, stört keine offene
// App). Dialoge über die Ersatzfunktionen von NetzAnbindung.
#include "ablaufseite.h"
#include "aufstellungsdialog.h"
#include "auswahl.h"
#include "hauptfenster.h"
#include "kern/stammdaten.h"
#include "netzdialoge.h"
#include "ordner.h"
#include "runden.h"
#include "seiten.h"
#include "turnierfenster.h"
#include "server/qr/qrcode.h"

#include "daten/speicher.h"
#include "kern/startgeld.h"
#include "checkin.h"
#include "checkinplatz.h"
#include "druckoptionen.h"
#include "startgeldzuweisung.h"
#include "pruefliste.h"

#include <QComboBox>
#include <QAction>
#include <QApplication>
#include <QMessageBox>
#include <QCheckBox>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QDir>
#include <QTextBrowser>
#include <QDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPointer>
#include <QPushButton>
#include <QScopeGuard>
#include <QTableWidget>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QToolButton>

#include <algorithm>
#include <functional>

namespace tz {

namespace {

bool warteBis(const std::function<bool()> &bedingung, int ms)
{
    QElapsedTimer t;
    t.start();
    while (!bedingung()) {
        if (t.elapsed() > ms)
            return false;
        QApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    return true;
}

netz::Zeiten kurz()
{
    netz::Zeiten z;
    z.ankuendigungMs = 100;
    z.hauptrechnerVerlorenMs = 600;
    z.herzschlagMs = 100;
    z.gelbAbMs = 300;
    z.rotAbMs = 800;
    z.wiederverbindenMs = 100;
    return z;
}

Netzbetrieb *testbetrieb(const QString &ordner, const QString &name, netz::Speichernetz &netz, QObject *eltern)
{
    Netzeinstellungen e = Netzeinstellungen::laden(ordner);
    e.rechnerName = name;
    e.dienstPort = 0;
    auto *b = new Netzbetrieb(e, eltern);
    b->setzeKanal(netz.neuerKanal(b));
    b->setzeDienstAdresse(QHostAddress::LocalHost);
    b->setzeZeiten(kurz());
    b->setzeFluechtig(true);
    return b;
}

// Prüfrunde 3, R3-NP-1: „Aufstellungen …“ meldet Änderungen am Team, bevor das Turnier hinausgeht.
void aufstellungMelden(const std::function<void(bool, const QString &)> &pruefe)
{
    Veranstaltung v;
    v.regelwerk.tso = "2027";
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "FormationJMC";
    t.taenze = {"Vortrag"};
    Starter s;
    s.id = 7;
    s.art = StarterArt::Team;
    s.teamname = "Team Erfunden";
    s.aufstellung = {{{"Probe", "Alt", {}, {}}, "w", "GER", false}};
    v.starter = {s};
    Meldung m;
    m.starterId = m.startnummer = 7;
    t.meldungen = {m};
    v.turniere = {t};
    Kontext k;
    k.v = &v;
    k.regelwerk = &regelnDesTurniers(v, v.turniere[0]);
    QStringList folge;
    Teamaenderung gemeldet;
    k.teamGeaendert = [&](int turnier, int starter, const Teamaenderung &a) {
        folge << QStringLiteral("Team %1/%2").arg(turnier).arg(starter);
        gemeldet = a;
    };
    k.geaendert = [&folge] { folge << QStringLiteral("geändert"); };
    RundenSeite runden(k);
    AblaufSeite seite(k, &runden);
    seite.zeige(0);
    const auto vorher = druckoptionenAbfangen();
    druckoptionenAbfangen() = [](QDialog &x) {
        auto *d = qobject_cast<AufstellungsDialog *>(&x);
        if (!d)
            return false;
        d->teams()->setCurrentRow(0);
        const QString grund = d->aendere({}, Aktiver{{"Probe", "Neu", {}, {}}, "w", "GER", false});
        d->kreuzeAlleAn();
        return grund.isEmpty();
    };
    for (QPushButton *b : seite.findChildren<QPushButton *>())
        if (b->text() == AblaufSeite::tr("Aufstellungen …")) {
            b->click();
            break;
        }
    druckoptionenAbfangen() = vorher;
    pruefe(folge.value(0) == QStringLiteral("Team 1/7") && folge.contains(QStringLiteral("geändert")) && gemeldet.startende && gemeldet.aktive.size() == 1
               && gemeldet.aktive[0].jetzt == "Neu, Probe",
           QStringLiteral("Aufstellungen: neue Person und Startende als Änderung am Team gemeldet (%1)").arg(folge.join(QStringLiteral(", "))));
}

// Am Arbeitsplatz bleiben von der Arbeit an der Veranstaltung nur Drucken und der Webseiten-Export.
void menuesAmArbeitsplatz(const Hauptfenster &platz, const std::function<void(bool, const QString &)> &pruefe)
{
    const auto frei = [&platz](const QString &text) {
        const auto alle = platz.menuBar()->findChildren<QAction *>();
        const auto a = std::ranges::find_if(alle, [&](const QAction *x) { return x->text().remove(u'&') == text; });
        return a == alle.end() ? QStringLiteral("fehlt") : (*a)->isEnabled() ? QStringLiteral("frei") : QStringLiteral("gesperrt");
    };
    QStringList ist;
    for (const QString &text : {QStringLiteral("Drucken"), QStringLiteral("Ergebnisse als Webseiten exportieren …"), QStringLiteral("Videoausgabe …"),
                                QStringLiteral("Jetzt speichern"), QStringLiteral("Neues Turnier"), QStringLiteral("Errechnete Kombination …")})
        ist << frei(text);
    pruefe(ist.join(u' ') == QStringLiteral("frei frei frei gesperrt gesperrt gesperrt"),
           QStringLiteral("Menüs am Arbeitsplatz: Drucken, Webseiten und Video frei, Speichern, Neues Turnier und Kombination gesperrt (%1)").arg(ist.join(u' ')));
}

} // namespace

void netzSelbsttest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    qInfo("Mehrplatz Stufe 2a (Finden und Verbinden, Arbeitsplatz nur Ansicht)");
    aufstellungMelden(pruefe);
    QTemporaryDir dir;

    // Kennung: Neu, Duplizieren (neue Kennung), alte Datei bekommt beim Speichern eine.
    const QString neu = ordner::neu(dir.path(), QStringLiteral("Netzprobe"), QStringLiteral("2027-05-01"),
                                    QStringLiteral("Musterstadt"));
    Veranstaltung a, b;
    pruefe(!neu.isEmpty() && lade(neu, a) && !a.kennung.empty(), QStringLiteral("Neue Veranstaltung hat eine Kennung"));
    const QString kopie = ordner::dupliziere(neu);
    pruefe(!kopie.isEmpty() && lade(kopie, b) && !b.kennung.empty() && b.kennung != a.kennung,
           QStringLiteral("Duplizieren vergibt eine neue Kennung"));
    pruefe(a.checkin.codeSchluessel.size() == 32 && b.checkin.codeSchluessel.size() == 32 && a.checkin.codeSchluessel != b.checkin.codeSchluessel,
           QStringLiteral("Neue und duplizierte Veranstaltung haben je ein eigenes Geheimnis für die Check-in-Codes"));
    QJsonObject alt = nachJson(a);
    alt.remove(QStringLiteral("kennung"));
    const QString altPfad = dir.filePath(QStringLiteral("alt.json"));
    {
        QFile d(altPfad);
        const bool offen = d.open(QIODevice::WriteOnly);
        pruefe(offen && d.write(QJsonDocument(alt).toJson()) > 0, QStringLiteral("Alte Datei ohne Kennung geschrieben"));
    }
    pruefe(f.oeffneVeranstaltungsdatei(altPfad) && f.veranstaltung().kennung.empty(),
           QStringLiteral("Alte Datei ohne Kennung geöffnet"));
    Veranstaltung gespeichert;
    pruefe(f.speichereJetzt() && !f.veranstaltung().kennung.empty() && lade(altPfad, gespeichert)
               && gespeichert.kennung == f.veranstaltung().kennung,
           QStringLiteral("Alte Datei bekommt beim ersten Speichern eine Kennung"));
    {
        Veranstaltung v = f.veranstaltung();
        Turnier t;
        t.id = 1;
        t.titel = "Probeturnier";
        t.startgeld = 1250; // Startgeld: Kassieren am Arbeitsplatz prüfen
        Starter st;
        st.partner = {"Max", "Muster", {}, {}};
        st.partnerin = {"Erika", "Beispiel", {}, {}};
        st.id = 1;
        v.starter.push_back(st);
        Meldung m;
        m.starterId = 1;
        m.startnummer = 1;
        t.meldungen.push_back(m);
        t.datum = "2026-10-03";
        for (const auto &[id, kennung, name] : {std::tuple{901, "A", "Ada Probe"}, std::tuple{902, "B", "Ben Probe"}}) {
            Wertungsrichter w;
            w.id = id;
            w.kennung = kennung;
            w.name = name;
            v.wertungsrichter.push_back(w);
            t.wertungsrichterIds.push_back(id);
        }
        v.turniere.push_back(t);
        f.setzeVeranstaltung(v);
        f.speichereJetzt();
    }

    // Hauptrechner = Selbsttest-Fenster, Arbeitsplatz = zweites Fenster.
    netz::Speichernetz netz;
    NetzAnbindung *hrNetz = f.netz();
    Netzbetrieb *hr = testbetrieb(dir.filePath(QStringLiteral("hr")), QStringLiteral("Hauptrechner-Test"), netz, hrNetz);
    hrNetz->setzeBetrieb(hr);
    QStringList hinweise;
    hrNetz->hinweis = [&hinweise](const QString &t, const QString &x) { hinweise << t + QStringLiteral(": ") + x; };
    hrNetz->rueckfrage = [](const QString &, const QString &) { return true; };
    // Von selbst: gespeicherte, offene Veranstaltung wird ohne Menü bereitgestellt.
    hr->setzeAutomatikWarteMs(300);
    TurnierFenster *vorher = f.oeffneTurnierfenster(0); // steht schon offen, wenn bereitgestellt wird
    hrNetz->setzeAutomatik(true);
    pruefe(warteBis([&] { return hr->modus() == Netzbetrieb::Modus::Hauptrechner; }, 5000) && !hr->codeVerlangt(),
           QStringLiteral("Gespeicherte Veranstaltung von selbst bereitgestellt, ohne Kopplungscode"));
    if (vorher) {
        auto *hinweis = vorher->findChild<QLabel *>(QStringLiteral("sperrhinweis"));
        pruefe(hr->haeltSperre(vorher->turnierId()) && hinweis && !hinweis->isVisibleTo(vorher),
               QStringLiteral("Offenes Turnierfenster bleibt nach dem Bereitstellen bearbeitbar"));
        vorher->close();
    } else {
        pruefe(false, QStringLiteral("Turnierfenster vor dem Bereitstellen öffnet nicht"));
    }
    pruefe(hrNetz->statusAnzeige()->isVisibleTo(&f) && hrNetz->statusAnzeige()->text().contains(QStringLiteral("Hauptrechner")),
           QStringLiteral("Ampel in der Statusleiste: %1").arg(hrNetz->statusAnzeige()->text()));

    // R2-TQ-5, R2-GV-4: Die Warnung erscheint wirklich am Bildschirm und nennt den älteren Stand.
    {
        const auto ersatz = std::exchange(hrNetz->hinweis, {});
        emit hr->laufendErledigt(0, QStringLiteral("probe.json"));
        QMessageBox *box = nullptr;
        warteBis([&] {
            for (QWidget *w : QApplication::topLevelWidgets())
                if (auto *m = qobject_cast<QMessageBox *>(w); m && m->isVisible() && m->text().contains(QStringLiteral("Nicht übertragene")))
                    box = m;
            return box != nullptr;
        }, 3000);
        pruefe(box && box->text().contains(QStringLiteral("ältere Fassung")),
               QStringLiteral("Warnung am Bildschirm nennt auch die ältere Fassung: %1").arg(box ? box->text() : QStringLiteral("(keine)")));
        if (box)
            box->close();
        hrNetz->hinweis = ersatz;
    }

    hrNetz->bereitstellenDialog();
    QDialog *bereit = hrNetz->offenerBereitstellungsdialog();
    QLabel *codeLabel = bereit ? bereit->findChild<QLabel *>(QStringLiteral("kopplungscode")) : nullptr;
    pruefe(bereit && codeLabel && !codeLabel->isVisibleTo(bereit),
           QStringLiteral("Bereitstellungsfenster ohne Kopplungscode"));
    pruefe(qr::erzeuge(hr->verbindungstext().toUtf8()).gueltig(),
           QStringLiteral("QR-Code des Verbindungstexts erzeugbar (%1 Byte)").arg(hr->verbindungstext().size()));
    if (bereit)
        bereit->close();
    hrNetz->statusDialog();

    Hauptfenster ap;
    ap.setzeVeranstaltungsordner(dir.path(), false);
    ap.show();
    NetzAnbindung *apNetz = ap.netz();
    Netzbetrieb *apb = testbetrieb(dir.filePath(QStringLiteral("ap")), QStringLiteral("Arbeitsplatz-Test"), netz, apNetz);
    apNetz->setzeBetrieb(apb);
    int fingerabdruckFragen = 0;
    apNetz->rueckfrage = [&fingerabdruckFragen](const QString &titel, const QString &) {
        fingerabdruckFragen += titel.contains(QStringLiteral("Fingerabdruck")) ? 1 : 0;
        return true;
    };
    int codeFragen = 0;
    apNetz->eingabe = [&codeFragen](const QString &, const QString &) {
        ++codeFragen;
        return QString();
    };
    apNetz->hinweis = [&hinweise](const QString &t, const QString &x) { hinweise << t + QStringLiteral(": ") + x; };
    // Auch bei vorzeitigem Ende: der Hauptrechner-Betrieb hängt an `netz`,
    // `hinweise` und `dir`, das Selbsttest-Fenster lebt aber weiter.
    const auto aufraeumen = qScopeGuard([&] {
        f.zeigeAuswahl();
        hrNetz->setzeAutomatik(false);
        apNetz->setzeNetzsuche(false);
        hrNetz->hinweis = nullptr;
        hrNetz->rueckfrage = nullptr;
        for (QLabel *l : f.findChildren<QLabel *>(QStringLiteral("eigeneadressen")))
            delete l->window(); // Netzwerkstatus: sein Zeitgeber fragt sonst den gelöschten Betrieb
        hrNetz->setzeBetrieb(nullptr);
        delete hr;
    });
    apb->starte();
    const QString kennung = QString::fromStdString(f.veranstaltung().kennung);
    apNetz->suchenDialog();
    QDialog *suche = apNetz->offenerSuchdialog();
    pruefe(suche && warteBis([&] {
               auto *t = suche->findChild<QTableWidget *>();
               return t && t->rowCount() >= 1;
           }, 5000),
           QStringLiteral("Suchdialog listet die Veranstaltung live"));
    std::optional<Netzziel> ziel;
    pruefe(warteBis([&] {
               for (const Netzziel &z : apb->gefunden())
                   if (z.kennung == kennung)
                       ziel = z;
               return ziel.has_value();
           }, 5000),
           QStringLiteral("Arbeitsplatz findet die Veranstaltung in der Liste"));
    if (!ziel)
        return;
    if (suche)
        suche->close();
    // Startauswahl: Netzsuche von selbst, Eintrag „Im Netz“ neben den lokalen.
    ap.zeigeAuswahl(); // wie nach dem Programmstart
    apNetz->setzeAutomatik(false); // eigene Bereitstellung aus, Netzsuche bleibt aktiv
    AuswahlSeite *start = ap.auswahlSeite();
    apNetz->setzeNetzsuche(true);
    const QString schluessel = kennung + QLatin1Char('|') + ziel->hauptrechner;
    pruefe(warteBis([&] {
               for (const AuswahlNetzeintrag &e : start->netzeintraege())
                   if (e.schluessel == schluessel)
                       return true;
               return false;
           }, 5000),
           QStringLiteral("Startauswahl zeigt die Veranstaltung im Netz (%1 Einträge, Auswahl %2, gefunden %3)")
               .arg(start->netzeintraege().size()).arg(ap.zeigtAuswahl()).arg(apb->gefunden().size()));
    {
        // Gleiche Kennung lokal (Datei im selben Ordner): Hinweis „läuft auf …“.
        start->markiere(altPfad);
        const int z = start->tabelle()->currentRow();
        const QString ort = z >= 0 && start->tabelle()->item(z, 2) ? start->tabelle()->item(z, 2)->text() : QString();
        pruefe(ort.contains(QStringLiteral("läuft auf")), QStringLiteral("Lokaler Eintrag derselben Veranstaltung: %1").arg(ort));
    }
    {
        // Rückmeldung 2027-01-01: Hauptrechner mit unpassender Version (hier die Top-Turnier-Bridge, sie nennt keine
        // Programmversion). Die Veranstaltung steht in der Liste, mit Grund; Öffnen verbindet nicht.
        QObject fremd;
        auto *kanal = netz.neuerKanal(&fremd);
        netz::Ankuendigung a;
        a.protokoll = netz::kProtokollVersion - 1;
        a.veranstaltung = QStringLiteral("kennung-alte-bridge");
        a.veranstaltungName = QStringLiteral("Alter Stand");
        a.rechner = QStringLiteral("alte-bridge");
        a.rechnerName = QStringLiteral("Bridge-Test");
        a.amtszeit = 1;
        a.port = 47803;
        const QString alt = a.veranstaltung + QLatin1Char('|') + a.rechner;
        const auto hinweiszeile = [&] {
            const QList<QLabel *> felder = start->findChildren<QLabel *>(QStringLiteral("hinweis"));
            return std::any_of(felder.begin(), felder.end(), [](const QLabel *l) {
                return !l->isHidden() && l->text().contains(QStringLiteral("Alter Stand")) && l->text().contains(QStringLiteral("Bridge-Test"));
            });
        };
        pruefe(warteBis([&] {
                   kanal->senden(a);
                   start->markiereNetz(alt);
                   return start->gewaehlterNetzschluessel() == alt && hinweiszeile();
               }, 5000),
               QStringLiteral("Unpassende Version im Netz: Veranstaltung in der Liste, Grund darunter"));
        const int z = start->tabelle()->currentRow();
        const QString ort = z >= 0 && start->tabelle()->item(z, 2) ? start->tabelle()->item(z, 2)->text() : QString();
        const qsizetype vorher = hinweise.size();
        start->oeffnenGewaehlt();
        pruefe(ort.contains(QStringLiteral("Version passt nicht")) && apb->modus() == Netzbetrieb::Modus::Aus && hinweise.size() == vorher + 1
                   && hinweise.last().contains(QStringLiteral("Bridge-Test")),
               QStringLiteral("Unpassende Version im Netz: Öffnen nennt den Grund (%1)").arg(ort));
        if (hinweise.size() > vorher)
            hinweise.removeLast();
        a.port = 0; // Abschied
        kanal->senden(a);
        warteBis([&] { return start->netzeintraege().size() == 1; }, 3000);
    }
    start->markiereNetz(schluessel);
    pruefe(start->gewaehlterNetzschluessel() == schluessel && start->knopfOeffnen()->isEnabled()
               && !start->knopfUmbenennen()->isEnabled() && !start->knopfDuplizieren()->isEnabled() && !start->knopfExport()->isEnabled() && !start->knopfLoeschen()->isEnabled(),
           QStringLiteral("Netzeintrag: Öffnen möglich, Umbenennen, Duplizieren und Papierkorb gesperrt"));
    start->oeffnenGewaehlt(); // wie Doppelklick/Enter
    pruefe(apb->modus() == Netzbetrieb::Modus::Arbeitsplatz && fingerabdruckFragen == 0 && codeFragen == 0,
           QStringLiteral("Öffnen aus der Startauswahl verbindet ohne Rückfrage und ohne Kopplungscode"));
    const bool verbundenMitStand =
        warteBis([&] { return ap.nurAnsicht() && ap.veranstaltung().kennung == f.veranstaltung().kennung; }, 8000);
    pruefe(verbundenMitStand, QStringLiteral("Arbeitsplatz zeigt die Veranstaltung des Hauptrechners"));
    if (!verbundenMitStand) {
        // Ohne Stand des Hauptrechners ist die Veranstaltung am Arbeitsplatz leer, alles Weitere baut darauf auf.
        qInfo("  Keine Verbindung über localhost, übrige Mehrplatz-Prüfungen übersprungen");
        return;
    }
    pruefe(ap.veranstaltung().turniere.size() == 1 && ap.pfad().isEmpty()
               && ap.windowTitle().contains(QStringLiteral("nur Ansicht")),
           QStringLiteral("Nur Ansicht, ohne eigene Datei: %1").arg(ap.windowTitle()));
    // Turnierfenster am Arbeitsplatz: hält das Turnier, der Hauptrechner sieht es nur noch an.
    if (QPointer<TurnierFenster> tf = ap.oeffneTurnierfenster(0)) {
        const int id = tf->turnierId();
        auto *hinweis = tf->findChild<QLabel *>(QStringLiteral("sperrhinweis"));
        pruefe(warteBis([&] { return apb->haeltSperre(id); }, 5000) && hinweis && !hinweis->isVisibleTo(tf) && !hr->sperreBei(id).isEmpty(),
               QStringLiteral("Turnierfenster am Arbeitsplatz führt das Turnier"));
        // Prüfrunde 3, R3-NP-1: Lässt sich eine Aufstellung vom Arbeitsplatz nicht eintragen, sagt es der Hauptrechner.
        Starter fremd;
        fremd.id = 987654;
        fremd.art = StarterArt::Team;
        fremd.teamname = "Team Erfunden";
        emit hr->teamEmpfangen(fremd, Teamaenderung{{{{}, "Neu, Probe"}}, false});
        const QStringList dazu = hinweise.filter(QStringLiteral("Team Erfunden"));
        pruefe(dazu.size() == 1, QStringLiteral("Nicht eintragbare Aufstellung vom Arbeitsplatz gemeldet (%1)").arg(dazu.value(0)));
        // Prüfrunde 2026-12-31, FL-9: Reicht der Platz in der Statuszeile nicht, steht der ganze Text in der Sprechblase.
        if (auto *s = ap.findChild<QLabel *>(QStringLiteral("netzsperren"))) {
            warteBis([s] { return s->isVisible(); }, 5000);
            const QSize vorher = s->size();
            s->resize(90, s->height());
            pruefe(s->text().endsWith(QStringLiteral("…")) && s->toolTip().contains(QStringLiteral("wird an diesem Rechner bearbeitet")),
                   QStringLiteral("Statuszeile: lange Bearbeitungshinweise gekürzt, ganz in der Sprechblase (%1 | %2)").arg(s->text(), s->toolTip()));
            s->resize(vorher);
        } else {
            pruefe(false, QStringLiteral("Statuszeile: Bearbeitungshinweis vorhanden"));
        }
        auto *digis = tf->findChild<QPushButton *>(QStringLiteral("digisEinrichten"));
        pruefe(digis && !digis->isEnabled(), QStringLiteral("Digis am Arbeitsplatz gesperrt"));
        menuesAmArbeitsplatz(ap, pruefe);
        if (QPointer<TurnierFenster> dort = f.oeffneTurnierfenster(0)) {
            auto *h = dort->findChild<QLabel *>(QStringLiteral("sperrhinweis"));
            pruefe(h && h->isVisibleTo(dort) && h->text().contains(QStringLiteral("Arbeitsplatz-Test")) && !hr->haeltSperre(id),
                   QStringLiteral("Dasselbe Turnier am Hauptrechner: nur Ansicht mit Rechnername"));
            const QComboBox *wr = dort->ablauf()->wrListe(Ablaufschritt::Pruefung)->auswahl(901);
            pruefe(wr && wr->isVisibleTo(dort) && !wr->isEnabled(), QStringLiteral("Dasselbe Turnier am Hauptrechner: Auswahl der Wertungsrichter gesperrt"));
            dort->close();
        }
        // Wertungsrichter auf der Seite des hier geführten Turniers einchecken: Der Vermerk gilt je Tag und gehört dem
        // Hauptrechner. Die Felder sind bis zu dessen Bestätigung gesperrt.
        if (WrAnwesenheitsliste *l = tf->ablauf()->wrListe(Ablaufschritt::Pruefung);
            l->isVisibleTo(tf->ablauf()) && !f.veranstaltung().turniere[0].wertungsrichterIds.empty()) {
            const auto gericht = f.veranstaltung().turniere[0].wertungsrichterIds;
            const std::string tag = f.veranstaltung().turniere[0].datum;
            const auto alle = [&](const Veranstaltung &v, WrAnwesenheit z) {
                return std::all_of(gericht.begin(), gericht.end(), [&](int wr) { return wrAnwesenheit(v, wr, tag) == z; });
            };
            const auto wrVorher = f.veranstaltung().wrCheckin;
            l->buche(gericht, WrAnwesenheit::Abgemeldet);
            const bool wartet = l->wartet() && !l->auswahl(gericht.front())->isEnabled();
            const bool da = warteBis([&] { return !l->wartet() && alle(ap.veranstaltung(), WrAnwesenheit::Abgemeldet); }, 20000);
            warteBis([&] { return l->auswahl(gericht.front())->isEnabled(); }, 2000);
            pruefe(wartet && da && alle(f.veranstaltung(), WrAnwesenheit::Abgemeldet) && l->auswahl(gericht.front())->isEnabled()
                       && l->auswahl(gericht.front())->currentData().toInt() == static_cast<int>(WrAnwesenheit::Abgemeldet) && !l->meldung()->isVisibleTo(l),
                   QStringLiteral("Arbeitsplatz: Wertungsrichter im geführten Turnier eingecheckt, am Hauptrechner gebucht (%1/%2)").arg(wartet).arg(da));
            f.bearbeitbareVeranstaltung().wrCheckin = wrVorher;
            hr->standJetztSenden();
            pruefe(warteBis([&] { return l->auswahl(gericht.front())->currentData().toInt()
                                         == static_cast<int>(wrAnwesenheit(f.veranstaltung(), gericht.front(), tag)); }, 8000),
                   QStringLiteral("Arbeitsplatz: Auswahl im geführten Turnier folgt dem Hauptrechner"));
        } else {
            pruefe(false, QStringLiteral("Arbeitsplatz: Auswahl der Wertungsrichter im geführten Turnier vorhanden"));
        }
        // Hauptrechner kommt unter einem anderen Port zurück: Die Eingabe von dazwischen kommt an, das Fenster führt weiter.
        const std::string titelVorher = f.veranstaltung().turniere[0].titel;
        const auto eingeben = [&](const char *titel) {
            ap.bearbeitbareVeranstaltung().turniere[0].titel = titel;
            apb->turnierBearbeitet(id);
            return warteBis([&] { return f.veranstaltung().turniere[0].titel == titel; }, 10000);
        };
        bool an = eingeben("Vor dem Neustart");
        hrNetz->setzeAutomatik(false);
        hr->beenden();
        warteBis([&] { return !apb->kannBuchen(); }, 5000);
        ap.bearbeitbareVeranstaltung().turniere[0].titel = "Während des Neustarts";
        apb->turnierBearbeitet(id);
        warteBis([] { return false; }, 600);
        bool empfangen = false;
        const auto erster = QObject::connect(apb, &Netzbetrieb::veranstaltungEmpfangen, apb, [&empfangen](const Veranstaltung &) { empfangen = true; });
        hr->bereitstellen([&f] { return &f.veranstaltung(); });
        hrNetz->setzeAutomatik(true);
        an = an && warteBis([&] { return f.veranstaltung().turniere[0].titel == "Während des Neustarts"; }, 15000);
        pruefe(an && warteBis([&] { return apb->haeltSperre(id) && tf && !hinweis->isVisibleTo(tf); }, 5000) && eingeben("Danach"),
               QStringLiteral("Hauptrechner neu gestartet: Eingaben am Arbeitsplatz kommen an, das Fenster führt weiter (%1)")
                   .arg(QString::fromStdString(f.veranstaltung().turniere[0].titel)));
        // Erst mit dem Stand der neuen Bereitstellung zurücknehmen: Kommt er danach an, gilt der zurückgenommene Titel
        // als älterer Stand und liegt zu Recht in der Prüfliste (G-V16).
        pruefe(warteBis([&] { return empfangen; }, 5000), QStringLiteral("Hauptrechner neu gestartet: Arbeitsplatz hat den neuen Stand empfangen"));
        QObject::disconnect(erster);
        eingeben(titelVorher.c_str());
        tf->close();
        pruefe(warteBis([&] { return hr->sperren().isEmpty(); }, 5000), QStringLiteral("Turnierfenster geschlossen, Turnier wieder frei"));
    } else {
        pruefe(false, QStringLiteral("Turnierfenster am Arbeitsplatz öffnet nicht"));
    }
    // Check-in am Arbeitsplatz: Die Einstellungen bleiben beim Hauptrechner.
    if (CheckinFenster *c = ap.oeffneCheckin()) {
        pruefe(c->einstellungenKnopf()->toolTip().contains(QStringLiteral("nur zur Ansicht")),
               QStringLiteral("Check-in am Arbeitsplatz: Einstellungen nur zur Ansicht"));
        c->close();
    } else {
        pruefe(false, QStringLiteral("Check-in am Arbeitsplatz zum Kassieren öffnet nicht"));
    }
    pruefe(warteBis([&] { return hr->arbeitsplatzAnzahl() == 1 && apb->ampel() == netz::Ampelfarbe::Gruen; }, 5000),
           QStringLiteral("Hauptrechner zählt 1 Arbeitsplatz, Ampel am Arbeitsplatz grün"));
    // Startgeld am Arbeitsplatz über den Paar-Dialog kassiert: läuft über das
    // Netz zum Hauptrechner, wird dort gespeichert und kommt mit dem Stand
    // zurück; bis dahin ist „Bezahlt buchen“ gesperrt (kein Doppelkassieren).
    if (CheckinFenster *c = ap.oeffneCheckin(); c && !ap.veranstaltung().starter.empty()) {
        bool gesperrtBisBestaetigt = false, feldLeer = false, freiNachher = false, nurStartgeld = false;
        QString standNachher;
        c->setzeDialogErsatz([&](PaarCheckinDialog &d) {
            StartgeldBereich *g = d.startgeldBereich();
            nurStartgeld = !g->isHidden() && g->buchenKnopf()->isEnabled();
            g->betragFeld()->setText(QStringLiteral("12,50"));
            g->buchenKnopf()->click();
            gesperrtBisBestaetigt = g->wartet() && !g->buchenKnopf()->isEnabled();
            feldLeer = g->betragFeld()->text().isEmpty() && ap.veranstaltung().zahlungen.empty();
            warteBis([&] { return !g->wartet(); }, 5000); // Stand des Hauptrechners kommt zurück
            freiNachher = !g->wartet() && g->buchenKnopf()->isEnabled();
            standNachher = g->stand()->text();
            return false;
        });
        c->oeffnePaar(ap.veranstaltung().starter.front().id);
        pruefe(nurStartgeld, QStringLiteral("Arbeitsplatz: Paar-Dialog zeigt den Startgeld-Bereich zum Kassieren"));
        pruefe(gesperrtBisBestaetigt && feldLeer,
               QStringLiteral("Arbeitsplatz: nach „Bezahlt buchen“ gesperrt bis zur Bestätigung, Modell unverändert"));
        pruefe(f.veranstaltung().zahlungen.size() == 1 && f.veranstaltung().zahlungen.front().betrag == 1250
                   && f.veranstaltung().zahlungen.front().rechner != "",
               QStringLiteral("Hauptrechner hat die Buchung übernommen"));
        Veranstaltung gespeichertHr;
        pruefe(lade(f.pfad(), gespeichertHr) && gespeichertHr.zahlungen.size() == 1,
               QStringLiteral("Buchung am Hauptrechner sofort gespeichert"));
        pruefe(freiNachher && ap.veranstaltung().zahlungen.size() == 1 && standNachher.contains(QStringLiteral("offen 0,00")),
               QStringLiteral("Arbeitsplatz: Buchung erscheint im offenen Dialog, Buchen wieder frei (%1)").arg(standNachher));
        // Anwesenheit: Der Dialog schließt erst mit der Bestätigung des Hauptrechners.
        const int starter = ap.veranstaltung().turniere.front().meldungen.front().starterId;
        bool offenBisBestaetigt = false, geschlossen = false;
        c->setzeDialogErsatz([&](PaarCheckinDialog &d) {
            d.setzeZustand(0, Anwesenheit::Anwesend);
            QObject::connect(&d, &QDialog::accepted, c, [&geschlossen] { geschlossen = true; });
            d.schliesseAb(false);
            offenBisBestaetigt = d.warten()->wartet() && !geschlossen
                                 && meldungVon(ap.veranstaltung().turniere.front(), starter)->anwesenheit == Anwesenheit::Offen;
            warteBis([&] { return geschlossen; }, 6000);
            return geschlossen;
        });
        c->oeffnePaar(starter);
        pruefe(!c->bestaetigung()->isHidden() && c->bestaetigung()->text().startsWith(QStringLiteral("Gespeichert: ")),
               QStringLiteral("Arbeitsplatz: nach dem Speichern steht der Name (%1)").arg(c->bestaetigung()->text()));
        pruefe(offenBisBestaetigt && geschlossen, QStringLiteral("Arbeitsplatz: Paar einchecken wartet auf den Hauptrechner und schließt dann (%1/%2)").arg(offenBisBestaetigt).arg(geschlossen));
        pruefe(meldungVon(f.veranstaltung().turniere.front(), starter)->anwesenheit == Anwesenheit::Anwesend
                   && meldungVon(ap.veranstaltung().turniere.front(), starter)->anwesenheit == Anwesenheit::Anwesend
                   && lade(f.pfad(), gespeichertHr)
                   && meldungVon(gespeichertHr.turniere.front(), starter)->anwesenheit == Anwesenheit::Anwesend,
               QStringLiteral("Check-in steht am Hauptrechner, in der Datei und am Arbeitsplatz"));
        // Am Hauptrechner ist dasselbe Paar offen, während der Arbeitsplatz bucht: Der
        // ältere Stand überschreibt den Check-in nicht.
        if (CheckinFenster *h = f.oeffneCheckin()) {
            QString grund;
            bool gespeichert = true;
            h->setzeDialogErsatz([&](PaarCheckinDialog &d) {
                d.setzeZustand(0, Anwesenheit::FehltUnentschuldigt);
                Checkinbuchung b;
                b.kennung = "selbsttest-konflikt";
                b.zeitpunkt = "2027-01-01T09:00:00";
                b.starterId = starter;
                b.eintraege = {{f.veranstaltung().turniere.front().id, Anwesenheit::Anwesend, Anwesenheit::FehltEntschuldigt, false, Sonderstart::Keine}};
                apb->checkinStellen(b);
                warteBis([&] { return meldungVon(f.veranstaltung().turniere.front(), starter)->anwesenheit == Anwesenheit::FehltEntschuldigt; }, 5000);
                gespeichert = d.speichere(&grund);
                return false;
            });
            h->oeffnePaar(starter);
            pruefe(!gespeichert && grund.contains(QStringLiteral("anderen Rechner"))
                       && meldungVon(f.veranstaltung().turniere.front(), starter)->anwesenheit == Anwesenheit::FehltEntschuldigt,
                   QStringLiteral("Hauptrechner überschreibt einen gleichzeitigen Check-in vom Arbeitsplatz nicht (%1)").arg(grund));
            h->setzeDialogErsatz({});
            h->close();
        }
        // Der Hauptrechner nimmt den Check-in an, kann aber nicht speichern (Prüfrunde 2026-12-31, GV-04). Ein Ordner
        // anstelle der Datei wirkt auch für root.
        {
            const QString datei = f.pfad(), weg = datei + QStringLiteral(".weg");
            const bool versperrt = QFile::rename(datei, weg) && QDir().mkpath(datei + QStringLiteral("/x"));
            // Der Stand der vorigen Prüfung muss angekommen sein, sonst lehnt der Dialog ab.
            warteBis([&] { return meldungVon(ap.veranstaltung().turniere.front(), starter)->anwesenheit == Anwesenheit::FehltEntschuldigt; }, 5000);
            const auto buche = [&](Anwesenheit neu) {
                bool fertig = false;
                c->setzeDialogErsatz([&](PaarCheckinDialog &d) {
                    d.setzeZustand(0, neu);
                    QObject::connect(&d, &QDialog::accepted, c, [&fertig] { fertig = true; });
                    d.schliesseAb(false);
                    warteBis([&] { return fertig; }, 6000);
                    return fertig;
                });
                c->oeffnePaar(starter);
                return c->bestaetigung()->text();
            };
            const qsizetype vorher = hinweise.size();
            const QString ohne = buche(Anwesenheit::FehltUnentschuldigt);
            warteBis([&] { return hinweise.size() > vorher; }, 2000);
            const bool gemeldet = std::any_of(hinweise.cbegin() + vorher, hinweise.cend(), [](const QString &h) { return h.startsWith(QStringLiteral("Am Hauptrechner nicht gespeichert")); });
            const bool frei = QDir(datei).removeRecursively() && QFile::rename(weg, datei) && f.speichereJetzt();
            const QString mit = buche(Anwesenheit::Anwesend);
            pruefe(versperrt && frei && gemeldet && ohne.startsWith(QStringLiteral("Gebucht, aber am Hauptrechner nicht gespeichert")) && mit.startsWith(QStringLiteral("Gespeichert: ")),
                   QStringLiteral("Hauptrechner kann nicht speichern: Der Check-in am Arbeitsplatz sagt es (%1 / %2)").arg(ohne, mit));
        }
        c->setzeDialogErsatz({});
        c->close();
    } else {
        pruefe(false, QStringLiteral("Arbeitsplatz: Check-in zum Kassieren nicht prüfbar"));
    }

    pruefe(warteBis([&] { return apb->istAngeheftet(ziel->hauptrechner); }, 3000),
           QStringLiteral("Fingerabdruck still angeheftet"));

    // Self-Service-Terminal: Buchung über den Webserver des Hauptrechners kommt auch am Arbeitsplatz an.
    {
        const int turnierId = f.veranstaltung().turniere.front().id, starter = f.veranstaltung().turniere.front().meldungen.front().starterId;
        const auto stand = [starter](const Hauptfenster &w) { return meldungVon(w.veranstaltung().turniere.front(), starter)->anwesenheit; };
        Checkinbuchung b;
        b.kennung = "selbsttest-terminal";
        b.zeitpunkt = "2027-01-01T09:00:00";
        b.starterId = starter;
        // Von oben noch als entschuldigt vermerkt; das Terminal bucht nur offene.
        Checkinbuchung offen = b;
        offen.kennung = "selbsttest-terminal-offen";
        offen.eintraege = {{turnierId, stand(f), Anwesenheit::Offen, false, Sonderstart::Keine}};
        f.server().bucheCheckin(offen);
        const bool vorherOffen = stand(f) == Anwesenheit::Offen && warteBis([&] { return stand(ap) == Anwesenheit::Offen; }, 5000);
        b.eintraege = {{turnierId, stand(f), Anwesenheit::Anwesend, false, Sonderstart::Keine}};
        f.sichereCodeschluessel(); // wie vor dem Drucken der Codes
        const QString grund = f.server().bucheCheckin(b);
        Veranstaltung datei;
        pruefe(vorherOffen && grund.isEmpty() && stand(f) == Anwesenheit::Anwesend && lade(f.pfad(), datei)
                   && meldungVon(datei.turniere.front(), starter)->anwesenheit == Anwesenheit::Anwesend
                   && warteBis([&] { return stand(ap) == Anwesenheit::Anwesend; }, 5000),
               QStringLiteral("Check-in-Terminal: gebucht, gespeichert und am Arbeitsplatz angekommen (%1)").arg(grund));
        pruefe(!f.veranstaltung().checkin.codeSchluessel.empty() && datei.checkin.codeSchluessel == f.veranstaltung().checkin.codeSchluessel
                   && ap.veranstaltung().checkin.codeSchluessel == f.veranstaltung().checkin.codeSchluessel,
               QStringLiteral("Check-in-Codes: Geheimnis gespeichert und an allen Rechnern gleich"));
        pruefe(!ap.server().bucheCheckin(b).isEmpty(), QStringLiteral("Check-in-Terminal: Der Arbeitsplatz selbst nimmt nichts an"));
    }

    // Check-in-Platz (checkinplatz.h): findet die Veranstaltung und verbindet sich von selbst.
    {
        Hauptfenster kasse;
        kasse.setzeVeranstaltungsordner(dir.filePath(QStringLiteral("leer")), false);
        kasse.zeigeAuswahl();
        NetzAnbindung *kn = kasse.netz();
        Netzbetrieb *kb = testbetrieb(dir.filePath(QStringLiteral("checkin")), QStringLiteral("Check-in-Test"), netz, kn);
        kn->setzeBetrieb(kb);
        QStringList meldungen;
        kn->hinweis = [&meldungen](const QString &t, const QString &x) { meldungen << t + QStringLiteral(": ") + x; };
        CheckinPlatz platz(kasse);
        platz.show();
        const bool da = warteBis([&] { return platz.checkin() && kb->kannBuchen(); }, 12000);
        pruefe(da && !kasse.isVisible() && !platz.checkin()->isWindow() && platz.checkin()->verbindungshinweis()->isHidden(),
               QStringLiteral("Check-in-Platz: verbindet sich von selbst und zeigt nur den Check-in (%1)").arg(meldungen.join(QLatin1Char(' '))));
        if (da) {
            platz.pruefe();
            pruefe(platz.checkin()->treffer()->rowCount() > 0, QStringLiteral("Check-in-Platz: Paare in der Liste"));
            platz.checkin()->reject();
            pruefe(platz.checkin() && platz.checkin()->isVisible(), QStringLiteral("Check-in-Platz: Esc schließt den Check-in nicht"));
            // Vom Hauptrechner getrennt: nichts öffnet mehr.
            platz.checkin()->setzeVerbunden(false);
            bool geoeffnet = false;
            platz.checkin()->setzeDialogErsatz([&geoeffnet](PaarCheckinDialog &) { return !(geoeffnet = true); });
            platz.checkin()->oeffnePaar(kasse.veranstaltung().starter.front().id);
            pruefe(!geoeffnet && !platz.checkin()->verbindungshinweis()->isHidden(),
                   QStringLiteral("Check-in-Platz: ohne Verbindung Hinweis statt Check-in"));
            platz.waehleNeu();
            pruefe(!platz.checkin() && kb->modus() == Netzbetrieb::Modus::Aus && kasse.zeigtAuswahl()
                       && platz.liste()->count() == 1 && platz.verbindenKnopf()->isEnabled(),
                   QStringLiteral("Check-in-Platz: „Andere Veranstaltung“ führt zur Auswahl zurück"));
        }
        platz.close();
    }

    // Zweite Kopie derselben Veranstaltung auf einem dritten Rechner: stellt
    // nicht von selbst bereit, sondern fragt „als Arbeitsplatz verbinden?“.
    {
        const QString kopiePfad = dir.filePath(QStringLiteral("kopie.json"));
        if (!QFile::copy(f.pfad(), kopiePfad))
            pruefe(false, QStringLiteral("Kopie der Veranstaltungsdatei nicht angelegt"));
        Hauptfenster dritter;
        dritter.setzeVeranstaltungsordner(dir.path(), false);
        NetzAnbindung *dn = dritter.netz();
        Netzbetrieb *db = testbetrieb(dir.filePath(QStringLiteral("dritter")), QStringLiteral("Kopie-Test"), netz, dn);
        db->setzeAutomatikWarteMs(800);
        dn->setzeBetrieb(db);
        QString frageTitel;
        dn->rueckfrage = [&frageTitel](const QString &t, const QString &) {
            frageTitel = t;
            return false;
        };
        dn->hinweis = [&hinweise](const QString &t, const QString &x) { hinweise << t + QStringLiteral(": ") + x; };
        pruefe(dritter.oeffneVeranstaltungsdatei(kopiePfad), QStringLiteral("Kopie geöffnet"));
        dn->setzeAutomatik(true);
        pruefe(warteBis([&] { return !frageTitel.isEmpty(); }, 5000) && frageTitel.contains(QStringLiteral("läuft schon"))
                   && db->modus() == Netzbetrieb::Modus::Aus && hr->konfliktText().isEmpty(),
               QStringLiteral("Kopie derselben Veranstaltung stellt nicht von selbst bereit (%1)").arg(frageTitel));
        QString grund;
        pruefe(!dn->bereitstellen(&grund) && db->modus() == Netzbetrieb::Modus::Aus && hr->konfliktText().isEmpty()
                   && grund.contains(QStringLiteral("läuft schon")),
               QStringLiteral("Auch von Hand keine zweite Bereitstellung der Kopie"));
        dn->setzeAutomatik(false);
        dritter.zeigeAuswahl();
        dn->setzeBetrieb(nullptr);
        delete db;
    }

    // Tippen in ein Eingabefeld des Arbeitsplatzes wirkt nicht.
    ap.zeigeSeite(Seitenart::Veranstaltung);
    QLineEdit *feld = nullptr;
    for (QLineEdit *e : ap.veranstaltungSeite()->findChildren<QLineEdit *>())
        if (e->isVisible() && e->isEnabled()) {
            feld = e;
            break;
        }
    if (feld) {
        const QString vorher = feld->text();
        QKeyEvent druck(QEvent::KeyPress, Qt::Key_X, Qt::NoModifier, QStringLiteral("x"));
        QApplication::sendEvent(feld, &druck);
        pruefe(feld->text() == vorher, QStringLiteral("Eingabe am Arbeitsplatz gesperrt"));
        // Sperrbereiche (2026-12-21): die erste Eingabe fordert die Stammdaten
        // beim Hauptrechner an; der Hauptrechner sieht den Arbeitsplatz als Inhaber.
        pruefe(warteBis([&] { return apb->haeltBereich(kSperreVeranstaltung); }, 8000),
               QStringLiteral("Arbeitsplatz erhält die Stammdaten zum Bearbeiten"));
        pruefe(warteBis([&] { return hr->bereichBei(kSperreVeranstaltung) == QStringLiteral("Arbeitsplatz-Test"); }, 8000),
               QStringLiteral("Hauptrechner zeigt den bearbeitenden Arbeitsplatz"));
        f.zeigeSeite(Seitenart::Veranstaltung);
        pruefe(f.seitenHinweis() && f.seitenHinweis()->text().contains(QStringLiteral("Arbeitsplatz-Test")),
               QStringLiteral("Hauptrechner-Seite: Hinweis „wird an Rechner … bearbeitet – nur Ansicht“"));
        // Mit der Sperre kommt eine Eingabe am Arbeitsplatz beim Hauptrechner an.
        QLineEdit *apFeld = nullptr;
        for (QLineEdit *e : ap.veranstaltungSeite()->findChildren<QLineEdit *>())
            if (e->isVisible() && e->isEnabled() && !e->isReadOnly()) {
                apFeld = e;
                break;
            }
        if (apFeld) {
            apFeld->setFocus();
            apFeld->end(false);
            apFeld->insert(QStringLiteral(" AP"));
            emit apFeld->editingFinished();
            const QString soll = apFeld->text();
            pruefe(warteBis([&] {
                       const Veranstaltung &w = f.veranstaltung();
                       return QString::fromStdString(w.titel) == soll
                              || QString::fromStdString(w.turnierstaette.name) == soll
                              || QString::fromStdString(w.turnierstaette.ort) == soll
                              || QString::fromStdString(w.veranstalter.name) == soll;
                   }, 8000),
                   QStringLiteral("Bearbeitung am Arbeitsplatz mit Sperre kommt am Hauptrechner an"));
        }
        // Seite verlassen gibt die Sperre zurück.
        ap.zeigeSeite(Seitenart::Starter);
        pruefe(warteBis([&] { return hr->bereichBei(kSperreVeranstaltung).isEmpty(); }, 8000),
               QStringLiteral("Seite verlassen gibt die Stammdaten frei"));

        // Startliste am Arbeitsplatz mit Turniersperre (2026-12-21).
        const QString tb = netz::turnierSperrbereich(ap.veranstaltung().turniere.front().id);
        // Turnierliste am Arbeitsplatz: „Turnier löschen …“ am Hauptrechner verweigert (Befund 6).
        ap.zeigeSeite(Seitenart::Turniere);
        if (auto *liste = ap.turniereSeite()->findChild<QTableWidget *>()) {
            QKeyEvent t(QEvent::KeyPress, Qt::Key_F2, Qt::NoModifier);
            QApplication::sendEvent(liste->viewport(), &t);
            pruefe(warteBis([&] { return apb->haeltBereich(kSperreTurniere); }, 8000),
                   QStringLiteral("Arbeitsplatz erhält die Turnierliste"));
            pruefe(f.turnierlisteHalten().contains(QStringLiteral("Arbeitsplatz-Test")),
                   QStringLiteral("Hauptrechner: Turnier löschen/anlegen ohne Turnierliste verweigert (mit Rechnername)"));
            ap.zeigeSeite(Seitenart::Starter);
            pruefe(warteBis([&] { return hr->bereichBei(kSperreTurniere).isEmpty(); }, 8000),
                   QStringLiteral("Turnierliste verlassen gibt sie frei"));
            pruefe(f.turnierlisteHalten().isEmpty(), QStringLiteral("Hauptrechner hält die freie Turnierliste kurz"));
            f.turnierlisteLoslassen();
        }
        // Ein gemeldeter Kandidat mit fester Nummer (berührt beim Melden die zentrale Liste nicht).
        int probeStarter = 0;
        {
            Veranstaltung w = f.veranstaltung();
            Starter probe;
            probe.id = 1;
            for (const Starter &st : w.starter)
                probe.id = std::max(probe.id, st.id + 1);
            probe.partner.nachname = "Netzprobe";
            probe.globaleNummer = 900;
            w.starter.push_back(probe);
            probeStarter = probe.id;
            // Ein zweites, freies Turnier für „Startgelder festlegen“.
            Turnier zweites;
            zweites.titel = "Zweites Turnier";
            for (const Turnier &t : w.turniere)
                zweites.id = std::max(zweites.id, t.id + 1);
            w.turniere.push_back(zweites);
            f.setzeVeranstaltung(w);
            pruefe(warteBis([&] { return findeStarter(ap.veranstaltung(), probeStarter) != nullptr; }, 8000),
                   QStringLiteral("Probestarter für die Startliste erreicht den Arbeitsplatz"));
        }
        // Startliste im Hauptfenster: Starterseite, Ansicht „nach Turnieren“.
        ap.zeigeSeite(Seitenart::Starter);
        ap.starterSeite()->zeigeNachTurnieren(0);
        QTableWidget *apTab = ap.starterSeite()->startliste()->tabelle();
        pruefe(apTab && apTab->rowCount() > 0,
               QStringLiteral("Startliste am Arbeitsplatz zeigt Meldungen (%1 Zeilen, %2 Meldungen)")
                   .arg(apTab ? apTab->rowCount() : -1)
                   .arg(ap.veranstaltung().turniere.front().meldungen.size()));
        if (apTab && apTab->rowCount() > 0) {
            QKeyEvent t(QEvent::KeyPress, Qt::Key_F2, Qt::NoModifier);
            QApplication::sendEvent(apTab->viewport(), &t);
            pruefe(warteBis([&] { return apb->haeltBereich(tb); }, 8000),
                   QStringLiteral("Arbeitsplatz erhält das Turnier für die Startliste"));
            f.zeigeSeite(Seitenart::Starter);
            f.starterSeite()->zeigeNachTurnieren(0);
            f.aktualisiereSeitenHinweis();
            pruefe(f.seitenHinweis() && f.seitenHinweis()->text().contains(QStringLiteral("Arbeitsplatz-Test")),
                   QStringLiteral("Hauptrechner-Startliste: Hinweis „wird an Rechner … bearbeitet – nur Ansicht“"));
            // Startgelder für alle Turniere festlegen, während der Arbeitsplatz das erste bearbeitet.
            {
                auto festlegen = [](Hauptfenster &w) {
                    for (QAction *akt : w.findChildren<QAction *>())
                        if (akt->text().contains(QStringLiteral("Startgelder festlegen"))) {
                            akt->trigger();
                            return true;
                        }
                    return false;
                };
                const int gesperrt = f.veranstaltung().turniere.front().id;
                const Cent gesperrtVorher = f.veranstaltung().turniere.front().startgeld;
                const Cent probe = 1777;
                const auto alterErsatz = druckoptionenAbfangen();
                int dialoge = 0;
                druckoptionenAbfangen() = [&](QDialog &dlg) {
                    auto *d = qobject_cast<StartgeldzuweisungDialog *>(&dlg);
                    if (!d)
                        return false;
                    ++dialoge;
                    d->rueckfrage = [](const QString &) { return true; };
                    bool hinweis = false;
                    for (int z = 0; z < d->tabelle()->rowCount(); ++z)
                        if (const QTableWidgetItem *i = d->tabelle()->item(z, StartgeldzuweisungDialog::SpHinweis))
                            hinweis = hinweis || i->text().contains(QStringLiteral("Arbeitsplatz-Test"));
                    d->alle()->click();
                    d->startgeldFeld()->setText(QStringLiteral("17,77"));
                    const std::size_t andere = f.veranstaltung().turniere.size() - 1;
                    pruefe(d->weiseZu() && d->uebernimm() && hinweis,
                           QStringLiteral("Startgelder festlegen: gesperrtes Turnier nennt den Rechner"));
                    auto traegt = [&](const Veranstaltung &w) {
                        std::size_t n = 0;
                        for (const Turnier &t : w.turniere)
                            n += t.id != gesperrt && t.startgeld == probe ? 1 : 0;
                        return n;
                    };
                    pruefe(andere > 0 && traegt(f.veranstaltung()) == andere
                               && f.veranstaltung().turniere.front().startgeld == gesperrtVorher,
                           QStringLiteral("Startgelder festlegen: %1 Turniere gesetzt, das gesperrte bleibt").arg(andere));
                    pruefe(warteBis([&] { return traegt(ap.veranstaltung()) == andere; }, 8000),
                           QStringLiteral("Startgelder festlegen: Beträge erreichen den Arbeitsplatz"));
                    pruefe(d->nimmZurueck() && traegt(f.veranstaltung()) == 0
                               && warteBis([&] { return traegt(ap.veranstaltung()) == 0; }, 8000),
                           QStringLiteral("Startgelder festlegen: zurückgenommen, auch am Arbeitsplatz"));
                    return false;
                };
                const bool gefunden = festlegen(f);
                druckoptionenAbfangen() = alterErsatz;
                pruefe(gefunden && dialoge == 1, QStringLiteral("Menü „Startgelder festlegen …“ öffnet den Dialog"));
            }
            // Name des Starters: gehört der zentralen Liste, am Arbeitsplatz abgewiesen.
            const std::string nameVorher = f.veranstaltung().starter.front().partner.nachname;
            if (QTableWidgetItem *name = apTab->item(0, 1))
                name->setText(QStringLiteral("Heimlich, Hans"));
            // Startnummer (ohne einheitliche Nummern): kommt am Hauptrechner an.
            if (ap.veranstaltung().startnummernModus != StartnummernModus::Einheitlich)
                if (QTableWidgetItem *nr = apTab->item(0, 0)) {
                    nr->setText(QStringLiteral("987"));
                    pruefe(warteBis([&] {
                               for (const Meldung &m : f.veranstaltung().turniere.front().meldungen)
                                   if (m.startnummer == 987)
                                       return true;
                               return false;
                           }, 8000),
                           QStringLiteral("Startnummer aus der Startliste des Arbeitsplatzes kommt am Hauptrechner an"));
                }
            // Melden eines vorhandenen Starters (berührt die zentrale Liste nicht): kommt an.
            {
                const Turnier &t0 = ap.veranstaltung().turniere.front();
                int kandidat = 0;
                for (const Starter &st : ap.veranstaltung().starter)
                    if (!meldungVon(t0, st.id)
                        && (ap.veranstaltung().startnummernModus != StartnummernModus::Einheitlich || st.globaleNummer > 0)) {
                        kandidat = st.id;
                        break;
                    }
                if (kandidat > 0) {
                    pruefe(ap.starterSeite()->startliste()->meldeStarter(kandidat) >= 0,
                           QStringLiteral("Arbeitsplatz meldet einen vorhandenen Starter in der Startliste"));
                    pruefe(warteBis([&] { return meldungVon(f.veranstaltung().turniere.front(), kandidat) != nullptr; },
                                    8000),
                           QStringLiteral("Meldung aus der Startliste des Arbeitsplatzes kommt am Hauptrechner an"));
                }
                // Neuer Starter (zentrale Liste) am Arbeitsplatz gesperrt.
                const size_t starterVorher = ap.veranstaltung().starter.size();
                pruefe(ap.starterSeite()->startliste()->neuerStarter() < 0
                           && ap.veranstaltung().starter.size() == starterVorher,
                       QStringLiteral("Neuer Starter aus der Startliste des Arbeitsplatzes nicht übernommen"));
            }
            pruefe(f.veranstaltung().starter.front().partner.nachname == nameVorher,
                   QStringLiteral("Starterdaten aus der Startliste des Arbeitsplatzes werden nicht übernommen"));
            ap.starterSeite()->zeigeAlle();
            emit ap.starterSeite()->knopfAlle()->clicked(); // wie der Knopf „alle Starter“
            pruefe(warteBis([&] { return hr->bereichBei(tb).isEmpty(); }, 8000),
                   QStringLiteral("Startliste verlassen gibt das Turnier frei"));
        }
    }

    // Änderung am Hauptrechner kommt an.
    Veranstaltung v = f.veranstaltung();
    v.titel += " (geändert)";
    f.setzeVeranstaltung(v);
    pruefe(warteBis([&] { return ap.veranstaltung().titel == v.titel; }, 8000),
           QStringLiteral("Änderung am Hauptrechner erscheint am Arbeitsplatz"));

    // Änderung über einen echten Bearbeitungsweg (Seite -> bearbeitet()).
    {
        Veranstaltung w = f.veranstaltung();
        w.turniere.front().titel = "Probeturnier (bearbeitet)";
        f.setzeVeranstaltung(w);
    }
    f.zeigeSeite(Seitenart::Veranstaltung);
    QLineEdit *hrFeld = nullptr;
    for (QLineEdit *e : f.veranstaltungSeite()->findChildren<QLineEdit *>())
        if (e->isVisible() && e->isEnabled() && !e->isReadOnly()) {
            hrFeld = e;
            break;
        }
    if (hrFeld) {
        hrFeld->setFocus();
        hrFeld->end(false);
        hrFeld->insert(QStringLiteral(" X"));
        emit hrFeld->editingFinished();
        const QString soll = hrFeld->text();
        pruefe(warteBis([&] {
                   const Veranstaltung &w = ap.veranstaltung();
                   return QString::fromStdString(w.titel) == soll || QString::fromStdString(w.turnierstaette.name) == soll
                          || QString::fromStdString(w.turnierstaette.ort) == soll
                          || QString::fromStdString(w.veranstalter.name) == soll;
               }, 8000),
               QStringLiteral("Bearbeitung im Hauptrechner-Fenster erscheint am Arbeitsplatz"));
    }
    // Prüfliste (2026-12-21): gesicherte Eingabe des Arbeitsplatzes (Format
    // wie Netzbetrieb::sichereKopfteil) über Netzwerkstatus -> „Nicht
    // übertragene Eingaben …“ -> „Übernehmen …“ an den Hauptrechner.
    {
        const QString neuerTitel = QStringLiteral("Titel aus der Prüfliste");
        QJsonObject stand = kopfteil(ap.veranstaltung(), kSperreVeranstaltung);
        stand.insert(QStringLiteral("titel"), neuerTitel);
        const QString ordner = apb->nichtUebertragenOrdner();
        QDir().mkpath(ordner);
        const QString pfad = QDir(ordner).filePath(QStringLiteral("20261221-120000-000-veranstaltung.json"));
        QFile d(pfad);
        const bool geschrieben = d.open(QIODevice::WriteOnly)
                                 && d.write(QJsonDocument(QJsonObject{
                                                {QStringLiteral("veranstaltung"), kennung},
                                                {QStringLiteral("bereich"), kSperreVeranstaltung},
                                                {QStringLiteral("grund"), QStringLiteral("Selbsttest")},
                                                {QStringLiteral("rechner"), QStringLiteral("Arbeitsplatz-Test")},
                                                {QStringLiteral("zeit"), QStringLiteral("2026-12-21T12:00:00")},
                                                {QStringLiteral("stand"), stand}})
                                                .toJson())
                                        > 0;
        d.close();
        pruefe(geschrieben, QStringLiteral("Prüfliste: gesicherte Eingabe angelegt"));
        apNetz->statusDialog();
        QPushButton *oeffnen = nullptr;
        for (QPushButton *k : ap.findChildren<QPushButton *>(QStringLiteral("prueflisteOeffnen")))
            if (k->isVisible())
                oeffnen = k;
        pruefe(oeffnen && oeffnen->text().contains(QStringLiteral("(1)")),
               QStringLiteral("Netzwerkstatus zeigt eine nicht übertragene Eingabe"));
        if (oeffnen)
            oeffnen->click();
        QDialog *liste = apNetz->offenePruefliste();
        auto *tab = liste ? liste->findChild<QTableWidget *>(QStringLiteral("prueflisteTabelle")) : nullptr;
        auto *vergleich = liste ? liste->findChild<QTextBrowser *>(QStringLiteral("prueflisteVergleich")) : nullptr;
        auto *uebernehmen = liste ? liste->findChild<QPushButton *>(QStringLiteral("prueflisteUebernehmen")) : nullptr;
        pruefe(tab && tab->rowCount() == 1 && tab->item(0, 2)->text().contains(QStringLiteral("Arbeitsplatz-Test"))
                   && vergleich && vergleich->toPlainText().contains(neuerTitel),
               QStringLiteral("Prüfliste zeigt Bereich, Rechner und Vergleich mit dem aktuellen Stand"));
        pruefe(uebernehmen && uebernehmen->isEnabled(), QStringLiteral("Prüfliste: Übernehmen möglich"));
        if (uebernehmen && uebernehmen->isEnabled()) {
            uebernehmen->click(); // Sperre holen, Rückfrage (Selbsttest: ja), Auftrag stellen
            pruefe(warteBis([&] { return QString::fromStdString(f.veranstaltung().titel) == neuerTitel; }, 8000),
                   QStringLiteral("Prüfliste: übernommene Eingabe kommt am Hauptrechner an"));
            pruefe(warteBis([&] { return !QFile::exists(pfad) && tab->rowCount() == 0; }, 8000)
                       && QDir(QDir(ordner).filePath(QStringLiteral("uebernommen"))).entryList({QStringLiteral("*.json")}).size() == 1,
                   QStringLiteral("Prüfliste: nach Bestätigung mit Vermerk abgelegt"));
            pruefe(warteBis([&] { return hr->bereichBei(kSperreVeranstaltung).isEmpty(); }, 8000),
                   QStringLiteral("Prüfliste gibt die Stammdaten danach frei"));
        }
        if (liste)
            liste->close();
    }
    // Prüfliste: bestätigter Check-in, der am Hauptrechner fehlt (Prüfung 2026-12-30, P1-16), über den Dialog nachtragen.
    {
        const Turnier *turnier = nullptr;
        const Meldung *meldung = nullptr;
        for (const Turnier &x : f.veranstaltung().turniere)
            for (const Meldung &m : x.meldungen)
                if (!meldung && m.status != Meldestatus::Abgemeldet && x.runden.empty()) {
                    turnier = &x;
                    meldung = &m;
                }
        pruefe(meldung, QStringLiteral("Prüfliste Check-in: Meldung für die Probe vorhanden"));
        if (meldung) {
            const int turnierId = turnier->id, starterId = meldung->starterId;
            const Anwesenheit soll = meldung->anwesenheit == Anwesenheit::Anwesend ? Anwesenheit::FehltEntschuldigt : Anwesenheit::Anwesend;
            Checkinbuchung b;
            b.kennung = "selbsttest-checkin";
            b.zeitpunkt = "2026-12-30T12:00:00";
            b.starterId = starterId;
            b.eintraege.push_back({turnierId, Anwesenheit::Offen, soll, false, Sonderstart::Keine});
            const QString ordner = apb->nichtUebertragenOrdner();
            QDir().mkpath(ordner);
            const QString pfad = QDir(ordner).filePath(QStringLiteral("20261230-120000-000-checkin.json"));
            QFile d(pfad);
            const bool geschrieben = d.open(QIODevice::WriteOnly)
                                     && d.write(QJsonDocument(QJsonObject{
                                                    {QStringLiteral("veranstaltung"), kennung},
                                                    {QStringLiteral("bereich"), kPruefCheckin},
                                                    {QStringLiteral("grund"), QStringLiteral("Selbsttest")},
                                                    {QStringLiteral("rechner"), QStringLiteral("Arbeitsplatz-Test")},
                                                    {QStringLiteral("zeit"), QStringLiteral("2026-12-30T12:00:00")},
                                                    {QStringLiteral("stand"), QJsonObject{{QStringLiteral("buchungen"), QJsonArray{checkinbuchungNachJson(b)}}}}})
                                                    .toJson())
                                            > 0;
            d.close();
            const auto stand = [&](Hauptfenster &x) {
                const auto &l = x.veranstaltung().turniere;
                const auto t = std::find_if(l.begin(), l.end(), [turnierId](const Turnier &y) { return y.id == turnierId; });
                const Meldung *m = t != l.end() ? meldungVon(*t, starterId) : nullptr;
                return m ? m->anwesenheit : Anwesenheit::Offen;
            };
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); // die eben geschlossene Liste ist sonst noch da
            apNetz->prueflisteDialog();
            QDialog *liste = apNetz->offenePruefliste();
            auto *tab = liste ? liste->findChild<QTableWidget *>(QStringLiteral("prueflisteTabelle")) : nullptr;
            auto *uebernehmen = liste ? liste->findChild<QPushButton *>(QStringLiteral("prueflisteUebernehmen")) : nullptr;
            pruefe(geschrieben && tab && tab->rowCount() == 1 && uebernehmen && uebernehmen->isEnabled() && stand(f) != soll,
                   QStringLiteral("Prüfliste Check-in: steht zur Übernahme bereit, nichts trägt sich von selbst ein"));
            if (uebernehmen && uebernehmen->isEnabled())
                uebernehmen->click(); // Rückfrage (Selbsttest: ja)
            pruefe(warteBis([&] { return stand(f) == soll && stand(ap) == soll; }, 8000),
                   QStringLiteral("Prüfliste Check-in: nachgetragen an Hauptrechner und Arbeitsplatz"));
            pruefe(warteBis([&] { return !QFile::exists(pfad) && tab && tab->rowCount() == 0; }, 8000),
                   QStringLiteral("Prüfliste Check-in: Eintrag danach abgelegt"));
            if (liste)
                liste->close();
        }
    }
    // Ebenso eine bestätigte Zahlung, die am Hauptrechner fehlt (Prüfrunde 2026-12-31, NP-2).
    {
        Zahlung z;
        z.kennung = "selbsttest-nachtrag";
        z.starterId = f.veranstaltung().starter.empty() ? 0 : f.veranstaltung().starter.front().id;
        z.betrag = 700;
        z.zeitpunkt = "2026-12-31T12:00:00";
        z.rechner = "Arbeitsplatz-Test";
        z.benutzer = "kasse";
        const QString ordner = apb->nichtUebertragenOrdner();
        QDir().mkpath(ordner);
        const QString pfad = QDir(ordner).filePath(QStringLiteral("20261231-120000-000-startgeld.json"));
        QFile d(pfad);
        const bool geschrieben = d.open(QIODevice::WriteOnly)
                                 && d.write(QJsonDocument(QJsonObject{
                                                {QStringLiteral("veranstaltung"), kennung},
                                                {QStringLiteral("bereich"), kPruefStartgeld},
                                                {QStringLiteral("grund"), QStringLiteral("Selbsttest")},
                                                {QStringLiteral("rechner"), QStringLiteral("Arbeitsplatz-Test")},
                                                {QStringLiteral("zeit"), QStringLiteral("2026-12-31T12:00:00")},
                                                {QStringLiteral("stand"), QJsonObject{{QStringLiteral("zahlungen"), QJsonArray{zahlungNachJson(z)}}}}})
                                                .toJson())
                                        > 0;
        d.close();
        const auto da = [&z](Hauptfenster &x) {
            const auto &l = x.veranstaltung().zahlungen;
            return std::count_if(l.begin(), l.end(), [&z](const Zahlung &y) { return y.kennung == z.kennung; });
        };
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        apNetz->prueflisteDialog();
        QDialog *liste = apNetz->offenePruefliste();
        auto *tab = liste ? liste->findChild<QTableWidget *>(QStringLiteral("prueflisteTabelle")) : nullptr;
        auto *uebernehmen = liste ? liste->findChild<QPushButton *>(QStringLiteral("prueflisteUebernehmen")) : nullptr;
        pruefe(geschrieben && z.starterId > 0 && tab && tab->rowCount() == 1 && uebernehmen && uebernehmen->isEnabled() && da(f) == 0,
               QStringLiteral("Prüfliste Startgeld: steht zur Übernahme bereit, nichts bucht sich von selbst"));
        if (uebernehmen && uebernehmen->isEnabled())
            uebernehmen->click(); // Rückfrage (Selbsttest: ja)
        pruefe(warteBis([&] { return da(f) == 1 && da(ap) == 1; }, 8000), QStringLiteral("Prüfliste Startgeld: einmal nachgetragen, an Hauptrechner und Arbeitsplatz"));
        pruefe(warteBis([&] { return !QFile::exists(pfad) && tab && tab->rowCount() == 0; }, 8000), QStringLiteral("Prüfliste Startgeld: Eintrag danach abgelegt"));
        if (liste)
            liste->close();
    }
    QTemporaryDir pdfDir;
    QString pdfFehler;
    pruefe(ap.schreibePdf(Liste::Startliste, 0, pdfDir.filePath(QStringLiteral("ap.pdf")), &pdfFehler) > 0,
           QStringLiteral("Drucken am Arbeitsplatz möglich %1").arg(pdfFehler));

    // Ohne Netz gewertet, Teilnahme beendet und neu verbunden (Prüfrunde 2026-12-31, GV-02): Das offene Turnierfenster
    // führt das Turnier wieder, die Eingabe kommt an.
    if (QPointer<TurnierFenster> tf = ap.oeffneTurnierfenster(0)) {
        const int id = tf->turnierId();
        QPointer<QLabel> hinweis = tf->findChild<QLabel *>(QStringLiteral("sperrhinweis"));
        const bool gefuehrt = warteBis([&] { return apb->haeltSperre(id); }, 5000);
        const std::string titelVorher = f.veranstaltung().turniere[0].titel;
        apb->knoten()->setzeNetzUnterbrochen(true);
        warteBis([&] { return !apb->kannBuchen(); }, 5000);
        ap.bearbeitbareVeranstaltung().turniere[0].titel = "Ohne Netz gewertet";
        apb->turnierBearbeitet(id);
        apb->beenden(); // wie nach einer Ablehnung: Die Teilnahme endet, das Fenster bleibt offen
        warteBis([] { return false; }, 300);
        apb->knoten()->setzeNetzUnterbrochen(false);
        std::optional<Netzziel> z2;
        warteBis([&] {
            for (const Netzziel &z : apb->gefunden())
                if (z.kennung == kennung)
                    z2 = z;
            return z2.has_value();
        }, 5000);
        const bool verbunden = z2 && apNetz->verbindeMit(*z2);
        const bool angekommen = warteBis([&] { return f.veranstaltung().turniere[0].titel == "Ohne Netz gewertet"; }, 10000);
        const bool wieder = warteBis([&] { return tf && apb->haeltSperre(id) && hinweis && !hinweis->isVisibleTo(tf); }, 5000);
        pruefe(gefuehrt && verbunden && angekommen && wieder,
               QStringLiteral("Teilnahme verloren und neu verbunden: Eingabe von dazwischen kommt an, das Turnierfenster führt wieder (%1/%2/%3/%4)")
                   .arg(gefuehrt).arg(verbunden).arg(angekommen).arg(wieder));
        if (wieder) {
            ap.bearbeitbareVeranstaltung().turniere[0].titel = titelVorher;
            apb->turnierBearbeitet(id);
            warteBis([&] { return f.veranstaltung().turniere[0].titel == titelVorher; }, 10000);
        }
        if (tf)
            tf->close();
        warteBis([&] { return hr->sperren().isEmpty(); }, 5000);
    } else {
        pruefe(false, QStringLiteral("Turnierfenster am Arbeitsplatz öffnet nicht (GV-02)"));
    }

    // Trennen: Arbeitsplatz verlässt die Nur-Ansicht und zeigt die Auswahl.
    apNetz->beenden();
    pruefe(!ap.nurAnsicht() && ap.zeigtAuswahl() && apb->modus() == Netzbetrieb::Modus::Aus,
           QStringLiteral("Verbindung getrennt, Arbeitsplatz zurück in der Auswahl"));
    // Veranstaltung wechseln am Hauptrechner beendet die Bereitstellung.
    f.zeigeAuswahl();
    pruefe(warteBis([&] { return hr->modus() == Netzbetrieb::Modus::Aus; }, 3000),
           QStringLiteral("Schließen der Veranstaltung beendet die Bereitstellung"));
    pruefe(warteBis([&] {
               for (const AuswahlNetzeintrag &e : start->netzeintraege())
                   if (e.kennung == kennung)
                       return false;
               return true;
           }, 5000),
           QStringLiteral("Eintrag verschwindet aus der Startauswahl, wenn die Bereitstellung endet"));

    // Von Hand beendet: bleibt aus; nach Schließen und erneutem Öffnen wieder von selbst.
    pruefe(f.oeffneVeranstaltungsdatei(altPfad), QStringLiteral("Veranstaltung wieder geöffnet"));
    pruefe(warteBis([&] { return hr->modus() == Netzbetrieb::Modus::Hauptrechner; }, 5000),
           QStringLiteral("Erneut geöffnet: wieder von selbst bereitgestellt"));
    hrNetz->beenden(false);
    warteBis([] { return false; }, 1200);
    pruefe(hr->modus() == Netzbetrieb::Modus::Aus, QStringLiteral("Von Hand beendet: nicht gleich wieder bereitgestellt"));
    f.zeigeAuswahl();
    warteBis([] { return false; }, 700);
    pruefe(f.oeffneVeranstaltungsdatei(altPfad), QStringLiteral("Veranstaltung wieder geöffnet"));
    pruefe(warteBis([&] { return hr->modus() == Netzbetrieb::Modus::Hauptrechner; }, 5000),
           QStringLiteral("Nach Schließen und Öffnen wieder bereitgestellt"));

    // Option „Kopplungscode verlangen“ bei verbundenem Arbeitsplatz: Code wird erfragt.
    {
        std::optional<Netzziel> z2;
        warteBis([&] {
            for (const Netzziel &z : apb->gefunden())
                if (z.kennung == kennung)
                    z2 = z;
            return z2.has_value();
        }, 5000);
        const bool verbunden = z2 && apNetz->verbindeMit(*z2)
                               && warteBis([&] { return apb->ampel() == netz::Ampelfarbe::Gruen && ap.nurAnsicht(); }, 8000);
        codeFragen = 0;
        apNetz->eingabe = [&codeFragen, hr](const QString &, const QString &) {
            ++codeFragen;
            return hr->kopplungscode();
        };
        hr->setzeKopplungscodeVerlangen(true);
        const bool gefragt = warteBis([&] { return codeFragen >= 1; }, 10000);
        const bool wieder = gefragt && warteBis([&] { return apb->modus() == Netzbetrieb::Modus::Arbeitsplatz
                                                             && apb->ampel() == netz::Ampelfarbe::Gruen; }, 8000);
        pruefe(verbunden && gefragt && wieder,
               QStringLiteral("Code eingeschaltet: Arbeitsplatz fragt nach dem Code und ist wieder verbunden (%1/%2/%3, %4)")
                   .arg(verbunden).arg(gefragt).arg(wieder).arg(hinweise.isEmpty() ? QString() : hinweise.last().left(120)));
        apNetz->beenden();
        hr->setzeKopplungscodeVerlangen(false);
    }

    // Alte gespeicherte Datei ohne Kennung: wird beim Öffnen gespeichert und bereitgestellt.
    f.zeigeAuswahl();
    warteBis([] { return false; }, 700);
    {
        const QString alt2 = dir.filePath(QStringLiteral("alt2.json"));
        QFile d(alt2);
        const bool offen = d.open(QIODevice::WriteOnly);
        const bool geschrieben = offen && d.write(QJsonDocument(alt).toJson()) > 0;
        d.close();
        if (!geschrieben)
            pruefe(false, QStringLiteral("alt2.json nicht schreibbar"));
        pruefe(f.oeffneVeranstaltungsdatei(alt2), QStringLiteral("alt2.json geöffnet"));
        pruefe(warteBis([&] { return hr->modus() == Netzbetrieb::Modus::Hauptrechner; }, 5000)
                   && !f.veranstaltung().kennung.empty(),
               QStringLiteral("Alte Datei ohne Kennung wird von selbst bereitgestellt"));
    }

    // Ein anderer Rechner stellt dieselbe Veranstaltung später bereit (Prüfrunde 2026-12-31, NP-1): Hier ist dann nur noch
    // Ansicht, sonst liefen zwei Fassungen auseinander. Nach „Bereitstellung beenden“ geht es wie gewohnt weiter.
    {
        Veranstaltung kopie = f.veranstaltung();
        Netzbetrieb *ersatz = testbetrieb(dir.filePath(QStringLiteral("ersatz")), QStringLiteral("Ersatz-Test"), netz, hrNetz);
        f.zeigeSeite(Seitenart::Veranstaltung);
        QLineEdit *feld = nullptr;
        for (QLineEdit *e : f.veranstaltungSeite()->findChildren<QLineEdit *>())
            if (!feld && e->isVisibleTo(&f) && e->isEnabled() && !e->isReadOnly())
                feld = e;
        const auto tippe = [&feld] { // true = angekommen
            const QString vorher = feld ? feld->text() : QString();
            QKeyEvent k(QEvent::KeyPress, Qt::Key_X, Qt::NoModifier, QStringLiteral("x"));
            if (feld)
                QCoreApplication::sendEvent(feld, &k);
            QApplication::processEvents();
            return feld && feld->text() != vorher;
        };
        const bool vorherFrei = tippe();
        warteBis([] { return false; }, 2200); // die Amtszeit zählt Sekunden
        const bool bereit = ersatz->bereitstellen([&kopie] { return &kopie; }, true) == Netzbetrieb::Bereitstellung::Ok;
        const bool abgeloest = warteBis([&] { return hr->abgeloest(); }, 8000);
        const QString hinweis = f.seitenHinweis() ? f.seitenHinweis()->text() : QString();
        pruefe(vorherFrei && bereit && abgeloest && !tippe() && hinweis.contains(QStringLiteral("Ein anderer Rechner ist jetzt Hauptrechner")),
               QStringLiteral("Abgelöster Hauptrechner: nur Ansicht, mit Hinweis (%1/%2/%3, %4)").arg(vorherFrei).arg(bereit).arg(abgeloest).arg(hinweis));
        hrNetz->beenden(false);
        pruefe(warteBis([&] { return !hr->abgeloest() && tippe(); }, 5000), QStringLiteral("Bereitstellung dort beendet: wieder bearbeitbar"));
        ersatz->beenden();
        ersatz->deleteLater();
    }
}

} // namespace tz
