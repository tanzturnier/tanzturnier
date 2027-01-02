// Selbsttest-Schritt Zeitplan (2026-12-24): Turniere einplanen, Blöcke mit der
// Maus ablegen (Drop-Ereignisse), Prüfungen beim Ziehen, Fläche wechseln mit
// Nachfrage, Tasten, Tabelle, Aufteilen, Widerrufen, Veröffentlichen,
// Höchstzahl je Fläche. Danach steht wieder die vorherige Veranstaltung.
#include "ablaufseite.h"
#include "displaysdialog.h"
#include "onlinedialog.h"
#include "upload/zugangsdaten.h"
#include "einstellungsseiten.h"
#include "hauptfenster.h"
#include "turnierfenster.h"
#include "videoausgabe.h"
#include "zeitachse.h"
#include "zeitplanseite.h"

#include <QAbstractButton>
#include <QApplication>
#include <QAction>
#include <QDate>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEventLoop>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMouseEvent>
#include <QPushButton>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTabBar>
#include <QTimer>
#include <QTreeWidget>
#include <QUndoStack>

#include <functional>
#include <type_traits>

namespace tz {

namespace {

const std::string kTag = "2026-12-19";

Veranstaltung probe(const std::string &tag = kTag)
{
    Veranstaltung v;
    v.titel = "Zeitplanprobe";
    v.kennung = "zeitplanprobe";
    v.datumVon = tag;
    v.datumBis = tag == kTag ? "2026-12-20" : tag;
    v.regelwerk.tso = "2027";
    v.flaechen = {{1, "A", "Parkett", 20, 14, "", 0}, {2, "B", "Parkett", 16, 12, "", 0}};
    const char *const klassen[] = {"A", "B", "C"};
    for (int i = 0; i < 3; ++i) {
        Turnier t;
        t.id = i + 1;
        t.titel = "Hgr. " + std::string(klassen[i]) + " Standard";
        t.wettbewerbsart = "Einzel";
        t.turnierform = "OT";
        t.startgruppe = "Hgr.";
        t.startklasse = klassen[i];
        t.turnierart = "Standard";
        t.taenze = {"LW", "TG", "WW", "SF", "QU"};
        t.datum = tag;
        t.uhrzeit = i == 0 ? "10:00" : i == 1 ? "13:00" : "";
        t.flaecheId = 1;
        for (int n = 1; n <= (i == 0 ? 24 : 12); ++n) {
            Starter s;
            s.id = static_cast<int>(v.starter.size()) + 1;
            s.partner.nachname = "Probe " + std::to_string(s.id);
            v.starter.push_back(s);
            Meldung m;
            m.starterId = s.id;
            m.startnummer = n;
            t.meldungen.push_back(m);
        }
        v.turniere.push_back(t);
    }
    return v;
}

int idVon(const Veranstaltung &v, int turnierId, const std::string &runde, int tanz = -1)
{
    for (const Zeitplantag &t : v.zeitplan.tage)
        for (const Zeitplanposition &p : t.positionen)
            if (p.turnierId == turnierId && p.runde == runde && p.tanz == tanz && p.art != Positionsart::FreierBlock)
                return p.id;
    return 0;
}
int flaecheVon(const Veranstaltung &v, int id)
{
    for (const Zeitplantag &t : v.zeitplan.tage)
        for (const Zeitplanposition &p : t.positionen)
            if (p.id == id)
                return t.flaecheId;
    return -1;
}

void warte(int ms)
{
    QEventLoop schleife;
    QTimer::singleShot(ms, &schleife, &QEventLoop::quit);
    schleife.exec();
}

// Turniertag (heute): Startsignale aus Turnierfenster, digitaler Wertung und
// Zeitplan, Prognose, Jetzt-Linie, Verspätung.
void turniertagTest(Hauptfenster &f, const std::function<void(const QString &)> &foto,
                    const std::function<void(bool, const QString &)> &pruefe)
{
    const std::string heute = QDate::currentDate().toString(Qt::ISODate).toStdString();
    Veranstaltung neu = probe(heute);
    for (int i = 1; i <= 3; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('A' + i - 1));
        w.name = "Richter " + w.kennung;
        neu.wertungsrichter.push_back(w);
        neu.turniere[0].wertungsrichterIds.push_back(i);
    }
    for (const Turnier &t : std::vector<Turnier>(neu.turniere))
        planeTurnierEin(neu, t.id, heute, 1);
    veroeffentlicheZeitplan(neu, heute + "T08:00:00");
    Turnier &t1 = neu.turniere[0];
    Runde r;
    r.art = Rundenart::Vorrunde;
    r.zuQualifizieren = 12;
    for (const Meldung &m : t1.meldungen)
        r.startnummern.push_back(m.startnummer);
    t1.runden.push_back(r);
    t1.ablauf.zustand = Ablaufzustand::Laeuft;
    t1.ablauf.schritt = Ablaufschritt::Wertung;
    t1.ablauf.runde = 0;

    ZeitplanSeite *s = f.zeitplanSeite();
    std::string uhr = heute + "T10:20:00";
    s->setzeUhr([&uhr] { return uhr; });
    f.setzeVeranstaltung(neu);
    f.zeigeSeite(Seitenart::Zeitplan);
    QApplication::processEvents();
    const Veranstaltung &v = f.veranstaltung();
    const int vr = idVon(v, 1, "vorrunde"), zr = idVon(v, 1, "zwischenrunde-1");
    auto zelle = [&](int id, int spalte) {
        for (int z = 0; z < s->tabelle()->rowCount(); ++z)
            if (s->tabelle()->item(z, 2)->data(Qt::UserRole).toInt() == id)
                return s->tabelle()->item(z, spalte)->text();
        return QString();
    };
    pruefe(zelle(vr, 0) == QStringLiteral("10:20") && s->achse()->jetztZeit() == 10 * 3600 + 20 * 60
               && s->tabelle()->item(0, 8)->text() == QStringLiteral("20 min hinter dem Plan"),
           QStringLiteral("Turniertag: Prognose ab jetzt, Jetzt-Linie um 10:20, 20 Minuten hinter dem Plan"));

    // Papier: Knopf „Start der Runde melden“ im Turnierfenster.
    TurnierFenster *tf = f.oeffneTurnierfenster(0);
    AblaufSeite *a = tf->ablauf();
    QApplication::processEvents();
    const bool knopf = !a->laeuftKnopf()->isHidden() && a->laeuftKnopf()->text() == QStringLiteral("Start der Runde melden")
                       && a->laufText()->text().contains(QStringLiteral("10:00"));
    a->laeuftKnopf()->click();
    warte(500); // Abgleich der Fenster
    pruefe(knopf && !istzeitDerPosition(v, vr)->start.empty() && a->laeuftKnopf()->isHidden()
               && a->laufText()->text().contains(QStringLiteral("läuft seit")) && zelle(vr, 8).contains(QStringLiteral("läuft")),
           QStringLiteral("Turniertag: gemeldeter Start im Turnierfenster erscheint im Zeitplan"));
    pruefe(s->nimmZurueck(vr) && istzeitDerPosition(v, vr)->start.empty() && !zelle(vr, 8).contains(QStringLiteral("läuft")),
           QStringLiteral("Turniertag: Start im Zeitplan zurückgenommen"));

    // Tablet der Turnierleitung und Displays (Schritt 4). Der Webserver rechnet
    // mit der echten Uhr, deshalb nur der Weg durchs Hauptfenster.
    const bool gemeldet = f.server().starteBlock(vr, false).isEmpty() && !istzeitDerPosition(v, vr)->start.empty();
    const bool nochmal = f.server().starteBlock(vr, false).isEmpty();
    pruefe(gemeldet && !nochmal && zelle(vr, 8).contains(QStringLiteral("läuft")) && !f.server().starteBlock(999999, false).isEmpty()
               && f.server().starteBlock(vr, true).isEmpty() && istzeitDerPosition(v, vr)->start.empty(),
           QStringLiteral("Turniertag: Start vom Tablet der Turnierleitung gemeldet und zurückgenommen"));
    QTimer::singleShot(0, &f, [] {
        auto *dlg = qobject_cast<DisplaysDialog *>(QApplication::activeModalWidget());
        if (!dlg)
            return;
        dlg->text(0)->setText(QStringLiteral("  Eintanzen ab 14 Uhr "));
        dlg->accept();
    });
    s->zeigeDisplays();
    const bool gesetzt = v.zeitplan.hinweise.size() == 1 && v.zeitplan.hinweise[0].text == "Eintanzen ab 14 Uhr" && v.zeitplan.hinweise[0].bis.empty();
    s->verlauf()->undo();
    pruefe(gesetzt && v.zeitplan.hinweise.empty(), QStringLiteral("Zeitplan: Hinweistext für die Displays gesetzt und widerrufen"));

    // Online-Tool (Phase 2): Einrichten im Dialog. Port 1 dieses Rechners nimmt
    // nichts an, der Fehler steht in der Statuszeile und hält nichts auf.
    {
        setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>());
        const QString praefix = QStringLiteral("onlineTool/veranstaltung/%1").arg(QString::fromStdString(v.kennung));
        QSettings().remove(praefix);
        bool ohneSchluesselOffen = false;
        QTimer::singleShot(0, &f, [&] {
            auto *dlg = qobject_cast<OnlineDialog *>(QApplication::activeModalWidget());
            if (!dlg)
                return;
            dlg->setzeEingaben(true, QStringLiteral("http://127.0.0.1:1"), QString());
            dlg->accept();
            ohneSchluesselOffen = dlg->isVisible() && dlg->meldung()->text().contains(QStringLiteral("fehlt"));
            dlg->setzeEingaben(true, QStringLiteral("http://127.0.0.1:1"), QStringLiteral("nur-im-speicher"));
            dlg->accept();
        });
        for (QPushButton *b : s->findChildren<QPushButton *>())
            if (b->text().startsWith(QStringLiteral("Online-Tool")))
                b->click();
        for (int i = 0; i < 50 && f.onlineSender()->stand() != OnlineSender::Stand::Fehler; ++i)
            warte(100);
        const auto *status = f.findChild<QLabel *>(QStringLiteral("onlinestatus"));
        QSettings einst;
        einst.sync();
        bool imKlartext = false;
        for (const QString &k : einst.allKeys())
            imKlartext |= einst.value(k).toString().contains(QStringLiteral("nur-im-speicher"));
        pruefe(ohneSchluesselOffen && f.onlineSender()->stand() == OnlineSender::Stand::Fehler && !status->isHidden()
                   && status->text().contains(QStringLiteral("Fehler")) && !imKlartext
                   && ladeOnlineZugang(v).schluessel == QStringLiteral("nur-im-speicher"),
               QStringLiteral("Online-Tool: eingerichtet, Ausfall steht in der Statuszeile, Schlüssel nicht in den Einstellungen (%1)")
                   .arg(f.onlineSender()->text()));
        // Gegenstelle da: ein Start im Programm kommt ohne weiteres Zutun an.
        HttpServer http;
        QJsonObject stand;
        http.route(QStringLiteral("/api/turnierprogramm/zeitplan"), HttpMethode::Put, [&](const HttpAnfrage &a) {
            if (a.value("Authorization") == "Bearer nur-im-speicher")
                stand = QJsonDocument::fromJson(a.body()).object();
            return HttpAntwort(HttpStatus::NoContent);
        });
        const bool horcht = http.oeffne(QHostAddress::LocalHost, 0);
        f.onlineSender()->setzeZugang({true, QStringLiteral("http://127.0.0.1:%1").arg(http.port()), QStringLiteral("nur-im-speicher")});
        const auto standVon = [&](int id) {
            for (const auto &w : stand["bloecke"].toArray())
                if (w.toObject()["kennung"].toString() == QString::number(id))
                    return w.toObject()["stand"].toString();
            return QString();
        };
        const auto bis = [&](const QString &soll) {
            for (int i = 0; i < 50 && standVon(vr) != soll; ++i)
                warte(100);
            return standVon(vr) == soll;
        };
        const bool geplant = bis(QStringLiteral("kommt"));
        f.server().starteBlock(vr, false);
        const bool laeuftOnline = bis(QStringLiteral("laeuft"));
        f.server().starteBlock(vr, true);
        pruefe(horcht && geplant && laeuftOnline && bis(QStringLiteral("kommt")),
               QStringLiteral("Online-Tool: Start und Rücknahme kommen von selbst an"));
        einst.remove(praefix);
        f.onlineSender()->setzeZugang({});
        pruefe(status->isHidden(), QStringLiteral("Online-Tool: ausgeschaltet verschwindet die Anzeige"));
        setzeGeheimspeicher(nullptr);
    }

    // Digital: das Öffnen der Runde ist das Signal, eine zweite ändert nichts.
    auto &digi = f.server().digi();
    digi.setzeVeranstaltung(v);
    QString fehler;
    const bool frei = !digi.gibFrei(1, 0, &fehler).isEmpty();
    warte(100);
    pruefe(frei && !istzeitDerPosition(v, vr)->start.empty() && zelle(vr, 8).contains(QStringLiteral("läuft")),
           QStringLiteral("Turniertag: Freigabe an die Wertungsrichter startet den Block %1").arg(fehler));
    digi.setzePinFreigabe(1, false, QStringLiteral("Selbsttest")); // sonst öffnet sich die Runde von selbst wieder
    s->nimmZurueck(vr);

    // Von Hand im Zeitplan, danach überzieht die Runde.
    const bool zuFrueh = !s->starte(zr) && s->meldung()->text().contains(QStringLiteral("noch nicht angelegt"));
    s->starte(vr);
    const bool laeuft = zelle(vr, 0) == QStringLiteral("10:20") && !s->verlauf()->canUndo();
    uhr = heute + "T11:30:00";
    s->nachziehen();
    const int dauer = berechneZeitplan(v).zeit(vr)->dauer / 60;
    pruefe(zuFrueh && laeuft && zelle(vr, 1) == QStringLiteral("11:30")
               && s->tabelle()->item(0, 8)->text() == QStringLiteral("%1 min hinter dem Plan").arg(90 - dauer),
           QStringLiteral("Turniertag: Runde überzieht, Ende rückt mit der Uhr, Verspätung %1 Minuten").arg(90 - dauer));
    if (foto)
        foto(QStringLiteral("zeitplan-turniertag"));
    tf->close();
    s->setzeUhr({});
}

// Neuere Qt-Fassungen nehmen die Stelle als QPointF, ältere (ab 6.8) nur als QPoint.
template <typename Ereignis>
Ereignis ziehEreignis(const QPointF &wo, const QMimeData *m)
{
    if constexpr (std::is_constructible_v<Ereignis, QPointF, Qt::DropActions, const QMimeData *, Qt::MouseButtons,
                                          Qt::KeyboardModifiers>)
        return Ereignis(wo, Qt::MoveAction, m, Qt::LeftButton, Qt::NoModifier);
    else
        return Ereignis(wo.toPoint(), Qt::MoveAction, m, Qt::LeftButton, Qt::NoModifier);
}

// R4-GV-2: Ein Saal fällt aus, die Turniere werden in einen anderen umgeplant. Das Programm fragt einmal, ob der
// Saalmonitor mit umzieht; er richtet sich nach der Fläche in den Turnierdaten.
void saalmonitorTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    f.setzeVeranstaltung(probe());
    f.zeigeSeite(Seitenart::Zeitplan);
    QApplication::processEvents();
    ZeitplanSeite *s = f.zeitplanSeite();
    const Veranstaltung &v = f.veranstaltung();
    QStringList fragen;
    bool antwort = true;
    s->setzeRueckfrage([&](const QString &, const QString &t) { fragen << t; return antwort; });
    s->setzeUmfangfrage([](const QString &) { return ZeitplanSeite::Umfang::GanzesTurnier; });
    const auto bloecke = [&](std::initializer_list<int> turniere) {
        QByteArrayList l;
        for (int t : turniere)
            for (int id : positionenMitPausen(v.zeitplan, t))
                l << QByteArray::number(id);
        return QByteArray("p:" + l.join(','));
    };
    const auto flaechen = [&] { return std::vector<int>{v.turniere[0].flaecheId, v.turniere[1].flaecheId, v.turniere[2].flaecheId}; };
    using F = std::vector<int>;
    s->planeAlleEin();
    pruefe(fragen.isEmpty(), QStringLiteral("Saalmonitor: Einplanen auf der eigenen Fläche fragt nicht"));

    s->legeAb(bloecke({1, 2}), 2, 0);
    pruefe(fragen.size() == 1 && fragen[0].contains(QStringLiteral("Saalmonitor")) && fragen[0].contains(QStringLiteral("A Standard"))
               && fragen[0].contains(QStringLiteral("B Standard")) && !fragen[0].contains(QStringLiteral("C Standard")) && flaechen() == F{2, 2, 1}
               && flaecheVon(v, idVon(v, 1, "vorrunde")) == 2,
           QStringLiteral("Saalmonitor: zwei Turniere in den anderen Saal, eine Frage, er zieht mit um (%1)").arg(fragen.value(0)));
    s->verlauf()->undo();
    const bool zurueck = flaechen() == F{1, 1, 1} && flaecheVon(v, idVon(v, 1, "vorrunde")) == 1;
    s->verlauf()->redo();
    pruefe(zurueck && flaechen() == F{2, 2, 1} && fragen.size() == 1, QStringLiteral("Saalmonitor: Widerrufen und Wiederholen nehmen ihn mit, ohne neue Frage"));

    antwort = false;
    s->legeAb(bloecke({3}), 2, 0);
    const bool nein = fragen.size() == 2 && flaechen() == F{2, 2, 1} && flaecheVon(v, idVon(v, 3, "vorrunde")) == 2;
    s->legeAb(bloecke({3}), 2, idVon(v, 1, "vorrunde")); // gleicher Saal, nur früher
    pruefe(nein && fragen.size() == 2, QStringLiteral("Saalmonitor: bei „Nein“ bleibt er, Umstellen im selben Saal fragt nicht"));

    // Nur ein Teil wechselt: Das Turnier läuft in beiden Sälen, der Monitor bleibt.
    antwort = true;
    s->setzeUmfangfrage([](const QString &) { return ZeitplanSeite::Umfang::NurRunde; });
    s->legeAb("p:" + QByteArray::number(idVon(v, 2, "endrunde")), 1, 0);
    pruefe(fragen.size() == 2 && flaechen()[1] == 2, QStringLiteral("Saalmonitor: eine einzelne Runde im anderen Saal fragt nicht"));

    // Kombiniertes Turnier: Der Partner steht nicht im Plan, zieht aber mit.
    Veranstaltung k = probe();
    k.turniere[0].kombination.mitTurnierIds = {2};
    f.setzeVeranstaltung(k);
    f.zeigeSeite(Seitenart::Zeitplan);
    QApplication::processEvents();
    fragen.clear();
    s->planeEin(1, QString::fromStdString(v.turniere[0].datum), 1);
    s->legeAb(bloecke({1}), 2, 0);
    pruefe(fragen.size() == 1 && flaechen() == F{2, 2, 1}, QStringLiteral("Saalmonitor: kombiniertes Turnier zieht als Ganzes um"));
    s->setzeRueckfrage({});
    s->setzeUmfangfrage({});
}

// Was Tabelle, Vorrat und Hinweise im Wortlaut zeigen und die Reihenfolge der Felder mit der Tabulatortaste.
void anzeigeTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    // Turnier 2 braucht auf Fläche B dieselben Paare wie Turnier 1 auf A, Turnier 3 tanzt Standard und Latein.
    Veranstaltung neu = probe();
    for (size_t i = 0; i < neu.turniere[1].meldungen.size(); ++i)
        neu.turniere[1].meldungen[i].starterId = neu.turniere[0].meldungen[i].starterId;
    neu.turniere[1].flaecheId = 2;
    neu.turniere[1].uhrzeit = "10:00";
    neu.turniere[2].turnierart = "Kombination";
    neu.turniere[2].taenze = {"LW", "TG", "WW", "SF", "QU", "SB", "CC", "RB", "PD", "JV"};
    f.setzeVeranstaltung(neu);
    f.zeigeSeite(Seitenart::Zeitplan);
    QApplication::processEvents();
    ZeitplanSeite *s = f.zeitplanSeite();
    const Veranstaltung &v = f.veranstaltung();
    s->setzeRueckfrage([](const QString &, const QString &) { return false; });

    QStringList folge;
    for (const QWidget *w = s->nextInFocusChain(); w != s && s->isAncestorOf(w); w = w->nextInFocusChain())
        if (const auto *b = qobject_cast<const QAbstractButton *>(w); b && w->focusPolicy() != Qt::NoFocus && !b->text().isEmpty())
            folge << b->text().remove(QStringLiteral(" …")); // Knöpfe aus einer QAction: Ob das „…“ stehen bleibt, hängt von der Qt-Fassung ab
    const QString soll = QStringLiteral("Regeln prüfen|Drucken|Veröffentlichen|Displays|Online-Tool|Widerrufen|Wiederholen|▲|▼|◀|▶|Bearbeiten|"
                                        "Aus dem Plan nehmen|Start melden|Beendet|Zeitvorgaben|Optimieren|−|+|Einplanen|Alle Turniere einplanen|Vorschlag übernehmen");
    pruefe(folge.join(QLatin1Char('|')) == soll, QStringLiteral("Zeitplan: Tabulatortaste geht in fester Reihenfolge durch die Knöpfe (%1)").arg(folge.join(QLatin1Char('|'))));

    s->planeAlleEin();
    const auto zelle = [&](int id, int spalte) {
        for (int z = 0; z < s->tabelle()->rowCount(); ++z)
            if (s->tabelle()->item(z, 2)->data(Qt::UserRole).toInt() == id)
                return s->tabelle()->item(z, spalte)->text();
        return QString();
    };
    const auto hinweis = [&](const QString &teil) {
        for (int i = 0; i < s->hinweise()->topLevelItemCount(); ++i)
            if (s->hinweise()->topLevelItem(i)->text(0).contains(teil))
                return s->hinweise()->topLevelItem(i);
        return static_cast<QTreeWidgetItem *>(nullptr);
    };
    const auto *zugleich = hinweis(QStringLiteral("laufen gleichzeitig"));
    const QString text = zugleich ? zugleich->text(0) : QString();
    const int vr1 = idVon(v, 1, "vorrunde"), vr2 = idVon(v, 2, "vorrunde");
    pruefe(text.startsWith(QStringLiteral("Achtung: Hgr. A Standard, Vorrunde und Hgr. B Standard, Vorrunde laufen gleichzeitig, beide brauchen: "))
               && text.contains(QStringLiteral(" und 9 weitere")) && text.contains(QStringLiteral("(und an"))
               && zelle(vr1, 8).contains(QStringLiteral("⚠ siehe Hinweise")) && zelle(vr2, 8).contains(QStringLiteral("⚠ siehe Hinweise")),
           QStringLiteral("Zeitplan: gemeinsame Paare auf zwei Flächen stehen einmal in den Hinweisen und an beiden Blöcken (%1)").arg(text));
    pruefe(zelle(idVon(v, 3, "vorrunde"), 8).contains(QStringLiteral("mit 20 min Umziehpause")),
           QStringLiteral("Zeitplan: Kombination zeigt ihre Umziehpause in der Bemerkung (%1)").arg(zelle(idVon(v, 3, "vorrunde"), 8)));

    // Eine Runde aus dem Plan genommen: Vorrat und Hinweis nennen sie, der Vorschlag setzt sie wieder ein.
    s->zeigePosition(idVon(v, 2, "endrunde"));
    for (QAction *a : s->actions())
        if (a->shortcut() == QKeySequence(QKeySequence::Delete))
            a->trigger();
    const auto *rest = s->vorrat()->topLevelItem(0);
    const QString teil = rest->text(0), runde = rest->childCount() == 1 ? rest->child(0)->text(0) : QString();
    QTreeWidgetItem *fehlt = hinweis(QStringLiteral("im Plan fehlt sie"));
    QPushButton *knopf = nullptr;
    if (fehlt) {
        s->hinweise()->setCurrentItem(fehlt);
        for (QPushButton *b : s->findChildren<QPushButton *>())
            if (b->text() == QStringLiteral("In den Plan einfügen"))
                knopf = b;
    }
    const bool weg = idVon(v, 2, "endrunde") == 0;
    if (knopf)
        knopf->click();
    pruefe(weg && teil.startsWith(QStringLiteral("Hgr. B Standard")) && teil.endsWith(QStringLiteral(" – teilweise")) && runde.startsWith(QStringLiteral("Endrunde, "))
               && knopf && idVon(v, 2, "endrunde") != 0 && !hinweis(QStringLiteral("im Plan fehlt sie")),
           QStringLiteral("Zeitplan: herausgenommene Runde steht im Vorrat (%1: %2), der Vorschlag setzt sie wieder ein").arg(teil, runde));

    // Anderer Saal als in den Turnierdaten.
    s->setzeUmfangfrage([](const QString &) { return ZeitplanSeite::Umfang::GanzesTurnier; });
    s->legeAb("p:" + QByteArray::number(idVon(v, 3, "vorrunde")), 2, 0);
    pruefe(hinweis(QStringLiteral("Hinweis: Hgr. C Standard: In den Turnierdaten steht noch Fläche A.")) != nullptr,
           QStringLiteral("Zeitplan: andere Fläche als in den Turnierdaten steht in den Hinweisen"));

    // Je Tanz, von Hand, ohne Meldungen: Bemerkungen der Tabelle.
    Veranstaltung w = v;
    teileJeTanz(w, idVon(w, 1, "endrunde"));
    findePosition(w.zeitplan, vr2)->gruppen = 3;
    findePosition(w.zeitplan, vr2)->dauer = 1500;
    findePosition(w.zeitplan, vr1)->paareJeGruppe = 6;
    findePosition(w.zeitplan, vr1)->nichtVor = "10:15";
    w.turniere[0].meldungen.resize(6);
    f.setzeVeranstaltung(w);
    f.zeigeSeite(Seitenart::Zeitplan);
    QApplication::processEvents();
    const QString erster = zelle(idVon(v, 1, "endrunde", 0), 2);
    bool entfallen = false; // mit sechs Paaren gibt es keine Zwischenrunde
    for (int z = 0; z < s->tabelle()->rowCount(); ++z)
        entfallen = entfallen || (s->tabelle()->item(z, 2)->text() == QStringLiteral("Hgr. A Standard – 1. Zwischenrunde")
                                  && s->tabelle()->item(z, 8)->text().contains(QStringLiteral("entfällt nach heutigem Stand")));
    pruefe(zelle(vr2, 8).contains(QStringLiteral("Gruppen von Hand · Dauer von Hand")) && zelle(vr1, 8).contains(QStringLiteral("höchstens 6 Paare je Gruppe"))
               && zelle(vr1, 7) == QStringLiteral("10:15") && entfallen
               && erster.startsWith(QStringLiteral("Hgr. A Standard – Endrunde – ")),
           QStringLiteral("Zeitplan: Bemerkungen nennen Werte von Hand und entfallene Runden (%1; %2)").arg(zelle(vr2, 8), erster));
    s->setzeRueckfrage({});
    s->setzeUmfangfrage({});
}

} // namespace

void zeitplanSelbsttest(Hauptfenster &f, const std::function<void(const QString &)> &foto,
                        const std::function<void(bool, const QString &)> &pruefe)
{
    saalmonitorTest(f, pruefe);
    anzeigeTest(f, pruefe);
    f.setzeVeranstaltung(probe());
    f.zeigeSeite(Seitenart::Zeitplan);
    QApplication::processEvents();
    ZeitplanSeite *s = f.zeitplanSeite();
    s->setzeRueckfrage([](const QString &, const QString &) { return false; }); // Saalmonitor: eigener Test oben
    Zeitachse *a = s->achse();
    // Videoausgabe: eigener Eintrag unter „Zeitplan“, öffnet ihr Fenster; die Seite bleibt markiert.
    {
        auto *nav = f.findChild<QTreeWidget *>(QStringLiteral("navigation"));
        QTreeWidgetItem *video = nav->itemBelow(nav->currentItem());
        const bool da = video && video->text(0) == QStringLiteral("Videoausgabe");
        if (da) {
            nav->scrollToItem(video);
            const QPointF ort = nav->visualItemRect(video).center();
            const QPointF global = nav->viewport()->mapToGlobal(ort);
            QMouseEvent ab(QEvent::MouseButtonPress, ort, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(nav->viewport(), &ab);
            QMouseEvent auf(QEvent::MouseButtonRelease, ort, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(nav->viewport(), &auf);
        }
        QApplication::processEvents();
        auto *fenster = f.findChild<VideoSteuerung *>();
        const auto gewaehlt = nav->selectedItems();
        pruefe(da && fenster && fenster->isVisible() && s->isVisible() && gewaehlt.size() == 1
                   && gewaehlt[0]->text(0) == QStringLiteral("Zeitplan"),
               QStringLiteral("Seitenleiste: „Videoausgabe“ unter „Zeitplan“ öffnet das Fenster, die Seite bleibt gewählt"));
        if (foto)
            foto(QStringLiteral("leiste-videoausgabe"));
        if (fenster)
            fenster->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    const Veranstaltung &v = f.veranstaltung();
    // Zieht `n` an die Stelle und lässt los; true, wenn das Ablegen erlaubt war.
    auto ziehe = [&](const QByteArray &n, const QPointF &wo) {
        QMimeData m;
        m.setData(kZeitplanMime, n);
        auto rein = ziehEreignis<QDragEnterEvent>(wo, &m);
        QApplication::sendEvent(a, &rein);
        auto zug = ziehEreignis<QDragMoveEvent>(wo, &m);
        QApplication::sendEvent(a, &zug);
        const bool erlaubt = zug.isAccepted();
        QDropEvent los(wo, Qt::MoveAction, &m, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(a, &los);
        QApplication::processEvents();
        return erlaubt;
    };
    auto p = [](int id) { return "p:" + QByteArray::number(id); };
    auto start = [&](int id) { return berechneZeitplan(v).zeit(id)->start.substr(11, 5); };
    auto taste = [&](QWidget *w, int t, Qt::KeyboardModifiers m = Qt::NoModifier) {
        QKeyEvent e(QEvent::KeyPress, t, m);
        QApplication::sendEvent(w, &e);
        QApplication::processEvents();
    };
    auto zeileVon = [&](int id) {
        for (int z = 0; z < s->tabelle()->rowCount(); ++z)
            if (s->tabelle()->item(z, 2)->data(Qt::UserRole).toInt() == id)
                return z;
        return -1;
    };

    // Frisch aus der ESV: Anfangszeiten ohne Meldungen. Der erste Plan enthält trotzdem alle Turniere.
    {
        Veranstaltung ohne = v;
        const Veranstaltung mit = v;
        for (Turnier &t : ohne.turniere)
            t.meldungen.clear();
        f.setzeVeranstaltung(ohne);
        f.zeigeSeite(Seitenart::Zeitplan);
        QApplication::processEvents();
        const int n = s->planeAlleEin();
        const int erste = idVon(v, 2, "vorrunde"), zeile = zeileVon(erste);
        pruefe(n == 3 && s->vorrat()->topLevelItemCount() == 1 && zeile >= 0 && start(erste) == "13:00" && s->tabelle()->item(zeile, 3)->text() == QStringLiteral("–"),
               QStringLiteral("Zeitplan: Turniere ohne Meldungen stehen zu ihrer Anfangszeit im ersten Plan, ohne erfundene Paarzahl"));
        if (foto)
            foto(QStringLiteral("zeitplan-ohne-meldungen"));
        f.setzeVeranstaltung(mit);
        f.zeigeSeite(Seitenart::Zeitplan);
        QApplication::processEvents();
    }
    pruefe(s->tagesleiste()->count() == 2 && s->tagesleiste()->height() > 10 && s->tabelle()->rowCount() == 2 && s->vorrat()->topLevelItemCount() == 4,
           QStringLiteral("Zeitplan: zwei Tage, zwei Flächen, drei Turniere und freie Blöcke im Vorrat"));
    pruefe(s->planeAlleEin() == 3 && s->vorrat()->topLevelItemCount() == 1 && start(idVon(v, 1, "vorrunde")) == "10:00"
               && start(idVon(v, 2, "vorrunde")) >= "13:00" && a->blockRechteck(idVon(v, 1, "endrunde")).height() > 0,
           QStringLiteral("Zeitplan: alle Turniere eingeplant, Beginn aus den Turnierdaten, Blöcke auf der Zeitachse"));

    // Reihenfolge: Endrunde vor ihre Vorrunde geht nicht.
    const int vr = idVon(v, 1, "vorrunde"), er = idVon(v, 1, "endrunde"), vr2 = idVon(v, 2, "vorrunde");
    const Zeitplan vorher = v.zeitplan;
    const bool falsch = ziehe(p(er), a->blockRechteck(vr).topLeft() + QPointF(20, 2));
    pruefe(!falsch && v.zeitplan == vorher
               && s->pruefeAblage(p(er), 1, vr).contains(QStringLiteral("bevor die 1. Zwischenrunde zu Ende ist")),
           QStringLiteral("Zeitplan: Endrunde vor die Vorrunde ziehen wird mit Grund abgelehnt (%1)").arg(s->pruefeAblage(p(er), 1, vr)));
    // Freier Block aus dem Vorrat.
    const bool block = ziehe("b:15:Show", a->blockRechteck(vr2).topLeft() + QPointF(20, 2));
    int show = 0;
    for (const auto &x : v.zeitplan.tage[0].positionen)
        if (x.titel == "Show")
            show = x.id;
    pruefe(block && show != 0 && a->auswahl() == QList<int>{show} && !v.zeitplan.tage[0].positionen.empty(),
           QStringLiteral("Zeitplan: freien Block „Show“ vor die Vorrunde des zweiten Turniers gezogen, er ist gewählt"));
    // Dauer am unteren Rand ziehen, Raster 5 Minuten.
    emit a->dauerGezogen(show, 1200);
    pruefe(findePosition(v.zeitplan, show)->dauer == 1200 && s->tabelle()->item(zeileVon(show), 6)->text() == QStringLiteral("20"),
           QStringLiteral("Zeitplan: gezogene Dauer steht sofort in der Tabelle"));

    // Fläche wechseln: Nachfrage, ganzes Turnier samt Pausen.
    int gefragt = 0;
    s->setzeUmfangfrage([&](const QString &) { ++gefragt; return ZeitplanSeite::Umfang::GanzesTurnier; });
    const QRectF ziel = a->blockRechteck(vr);
    const bool wechsel = ziehe(p(vr2), QPointF(a->width() - 40, ziel.top() + 5));
    pruefe(wechsel && gefragt == 1 && flaecheVon(v, vr2) == 2 && flaecheVon(v, idVon(v, 2, "endrunde")) == 2
               && flaecheVon(v, idVon(v, 2, "")) == 2 && flaecheVon(v, vr) == 1,
           QStringLiteral("Zeitplan: Runde auf Fläche B gezogen, auf Nachfrage wechselt das ganze Turnier"));
    s->setzeUmfangfrage({});
    // Fläche B hat noch keinen Beginn: in der Kopfzeile eintippen.
    int kopfB = -1;
    for (int z = 0; z < s->tabelle()->rowCount(); ++z)
        if (s->tabelle()->item(z, 0)->data(Qt::UserRole).toInt() == 0 && s->tabelle()->item(z, 0)->data(Qt::UserRole + 1).toInt() == 2)
            kopfB = z;
    s->tabelle()->item(kopfB, 0)->setText(QStringLiteral("930"));
    QApplication::processEvents();
    const bool beginn = v.zeitplan.tage[1].beginn == "09:30" || v.zeitplan.tage.back().beginn == "09:30";
    s->tabelle()->item(kopfB, 0)->setText(QStringLiteral("halb zehn"));
    QApplication::processEvents();
    pruefe(beginn && s->tabelle()->item(kopfB, 0)->text() == QStringLiteral("09:30") && s->meldung()->isVisible(),
           QStringLiteral("Zeitplan: Beginn „930“ wird 09:30, „halb zehn“ wird mit Hinweis abgelehnt"));

    // Gruppen von Hand, leeren rechnet wieder.
    const int gruppen = berechneZeitplan(v).zeit(vr)->gruppen;
    s->tabelle()->item(zeileVon(vr), 4)->setText(QStringLiteral("7"));
    QApplication::processEvents();
    const bool vonHand = berechneZeitplan(v).zeit(vr)->gruppen == 7;
    s->tabelle()->item(zeileVon(vr), 4)->setText(QString());
    QApplication::processEvents();
    pruefe(vonHand && berechneZeitplan(v).zeit(vr)->gruppen == gruppen,
           QStringLiteral("Zeitplan: Gruppenzahl in der Tabelle übersteuert und wieder berechnet"));

    // Ohne Maus: Pfeil wählt, Alt+Pfeil verschiebt, Entf nimmt heraus.
    a->setFocus();
    a->setzeAuswahl({show});
    emit a->auswahlGeaendert();
    const auto folge = [&] {
        QList<int> l;
        for (const auto &x : v.zeitplan.tage[0].positionen)
            l << x.id;
        return l;
    };
    const auto alt = folge();
    auto aktion = [&](const QKeySequence &k) {
        for (QAction *x : s->actions())
            if (x->shortcut() == k && x->isEnabled())
                x->trigger();
        QApplication::processEvents();
    };
    aktion(QKeySequence(Qt::ALT | Qt::Key_Up));
    const bool hoch = folge().indexOf(show) == alt.indexOf(show) - 1 && a->auswahl() == QList<int>{show};
    aktion(QKeySequence(Qt::ALT | Qt::Key_Down));
    const bool zurueck = folge() == alt;
    taste(a, Qt::Key_Up);
    const bool gewandert = a->auswahl().size() == 1 && a->auswahl().first() == alt[alt.indexOf(show) - 1];
    a->setzeAuswahl({show});
    emit a->auswahlGeaendert();
    aktion(QKeySequence(QKeySequence::Delete));
    pruefe(hoch && zurueck && gewandert && flaecheVon(v, show) == -1,
           QStringLiteral("Zeitplan ohne Maus: Pfeil wählt, Alt+Pfeil verschiebt, Entf nimmt aus dem Plan"));
    // Widerrufen bis zum leeren Plan und alles wiederholen.
    const Zeitplan ende = v.zeitplan;
    while (s->verlauf()->canUndo())
        s->verlauf()->undo();
    const bool leer = berechneZeitplan(v).zeiten.empty();
    while (s->verlauf()->canRedo())
        s->verlauf()->redo();
    pruefe(leer && v.zeitplan == ende, QStringLiteral("Zeitplan: alles widerrufen (leerer Plan) und alles wiederholt"));

    // Regelprüfung läuft mit; Optimieren verdichtet, hält Uhrzeiten und lässt sich widerrufen.
    {
        const Veranstaltung merke = v;
        Veranstaltung w = probe();
        for (Turnier &t : w.turniere)
            t.uhrzeit = t.id == 1 ? "10:00" : t.id == 3 ? "14:00" : "";
        f.setzeVeranstaltung(w);
        f.zeigeSeite(Seitenart::Zeitplan);
        s->setzeTag(QString::fromStdString(kTag));
        const bool leerAus = !s->regelknopf()->isEnabled();
        for (int id : {1, 2, 3})
            s->planeEin(id, QString::fromStdString(kTag), 1);
        const bool gut = s->regelknopf()->text() == QStringLiteral("Regeln eingehalten");
        s->zeigeRegeln();
        const int regeln = s->regelliste()->topLevelItemCount();
        // Eingetragene Uhrzeit, die nicht zu halten ist: Knopf und offenes Fenster ziehen sofort mit.
        const int er = idVon(v, 1, "endrunde");
        s->tabelle()->item(zeileVon(er), 7)->setText(QStringLiteral("10:05"));
        QApplication::processEvents();
        const bool mit = s->regelknopf()->text() == QStringLiteral("Regeln: 1 Hinweis") && s->regelliste()->topLevelItem(6)->childCount() == 1;
        pruefe(leerAus && gut && regeln == 10 && mit, QStringLiteral("Zeitplan: Regelprüfung läuft nach jeder Änderung mit (%1)").arg(s->regelknopf()->text()));
        s->verlauf()->undo();
        s->regelliste()->window()->close();
        s->tabelle()->item(zeileVon(idVon(v, 3, "vorrunde")), 7)->setText(QStringLiteral("12:00"));
        QApplication::processEvents();
        const Zeitplan davor = v.zeitplan;
        const bool ueberzogen = berechneZeitplan(v).zeit(idVon(v, 3, "vorrunde"))->start > kTag + "T12:00:00";
        QString frage;
        s->setzeRueckfrage([&](const QString &, const QString &t) { frage = t; return false; });
        const bool nein = !s->optimiere() && v.zeitplan == davor;
        s->setzeRueckfrage([](const QString &, const QString &) { return true; });
        const bool ja = s->optimiere();
        const auto e = berechneZeitplan(v);
        pruefe(nein && ja && ueberzogen && frage.contains(QStringLiteral("Leerlauf")) && frage.contains(QStringLiteral("wieder eingehalten"))
                   && e.zeit(idVon(v, 3, "vorrunde"))->start == kTag + "T12:00:00"
                   && s->regelknopf()->text() == QStringLiteral("Regeln: 1 Hinweis"), // 12:00 statt der angekündigten 14:00
               QStringLiteral("Zeitplan: Optimieren verkürzt den Tag und hält 12:00 Uhr wieder ein (%1)").arg((frage.isEmpty() ? s->meldung()->text() : frage).section(QLatin1Char('\n'), 0, 0)));
        s->verlauf()->undo();
        pruefe(v.zeitplan == davor, QStringLiteral("Zeitplan: Optimieren widerrufen"));
        f.setzeVeranstaltung(merke);
        f.zeigeSeite(Seitenart::Zeitplan);
    }

    // Höchstzahl Paare je Fläche wirkt auf Gruppen und Zeiten.
    f.zeigeSeite(Seitenart::Flaechen);
    f.flaechenSeite()->tabelle()->item(0, 6)->setText(QStringLiteral("12"));
    f.flaechenSeite()->tabelle()->item(1, 6)->setText(QStringLiteral("viele"));
    f.zeigeSeite(Seitenart::Zeitplan);
    pruefe(v.flaechen[0].maxPaare == 12 && v.flaechen[1].maxPaare == 0 && berechneZeitplan(v).zeit(vr)->gruppen == 2
               && s->tabelle()->item(zeileVon(vr), 4)->text() == QStringLiteral("2"),
           QStringLiteral("Zeitplan: „Max. Paare“ 12 an Fläche A ergibt 2 statt %1 Gruppen").arg(gruppen));

    // Veröffentlichen, dann ändern: Stand und Schatten.
    s->setzeRueckfrage([](const QString &, const QString &) { return true; });
    s->veroeffentliche();
    const bool raus = s->stand()->text().startsWith(QStringLiteral("Veröffentlicht am"));
    int kopfA = 0;
    s->tabelle()->item(kopfA, 0)->setText(QStringLiteral("10:30"));
    QApplication::processEvents();
    pruefe(raus && s->stand()->text().startsWith(QStringLiteral("Geändert seit")),
           QStringLiteral("Zeitplan: veröffentlicht, nach einer Änderung als geändert gekennzeichnet"));
    // Fremde Änderung am Plan (Netz): Widerrufen darf sie nicht zurücknehmen.
    Veranstaltung fremd = v;
    fremd.zeitplan.tage[0].beginn = "11:00";
    const bool vorherWiderrufbar = s->verlauf()->canUndo();
    f.setzeVeranstaltung(fremd);
    f.zeigeSeite(Seitenart::Zeitplan);
    pruefe(vorherWiderrufbar && !s->verlauf()->canUndo() && v.zeitplan.tage[0].beginn == "11:00",
           QStringLiteral("Zeitplan: nach einer Änderung von anderer Stelle beginnt der Verlauf neu"));
    if (foto)
        foto(QStringLiteral("zeitplan"));
    s->setzeRueckfrage({});
    turniertagTest(f, foto, pruefe);
}

} // namespace tz
