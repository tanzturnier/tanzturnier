// Selbsttest-Schritt TAF: ein Turnier an der Turnierseite auf den TAF umstellen, im geführten Ablauf bis zum Ergebnis
// bringen und prüfen, dass nirgends eine Meldung an ESV oder WDSF angeboten wird. Die Regeldatei kommt aus
// TANZTURNIER_REGELWERKE (tests/daten/regelwerke/taf). Namen ERFUNDEN.
#include "ablaufseite.h"
#include "exportdialoge.h"
#include "hauptfenster.h"
#include "seiten.h"
#include "turnierfenster.h"
#include "kern/ablauf.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QFileInfo>
#include <QDir>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpression>

#include <functional>

namespace tz {

namespace {

Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.titel = "Probe";
    v.datumVon = v.datumBis = "2027-05-01";
    Funktionaer f;
    f.id = 1;
    f.name = "Sina Leitung";
    v.funktionaere.push_back(f);
    Turnier t = vorlageTurnier(v, findeRegelwerk(Verband::DTV, "2027"));
    t.datum = v.datumVon;
    t.turnierNummer = "4711";
    t.rollen.turnierleiterId = 1;
    for (int i = 1; i <= 3; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('@' + i));
        w.name = "Richter " + w.kennung;
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(i);
    }
    for (int i = 1; i <= 5; ++i) {
        Starter s;
        s.id = i;
        s.partner.vorname = s.partnerin.vorname = "Probe";
        s.partner.nachname = "Erste" + std::to_string(i);
        s.partnerin.nachname = "Zweite" + std::to_string(i);
        v.starter.push_back(s);
        Meldung m;
        m.starterId = m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    v.turniere.push_back(t);
    return v;
}

// Alles, was in `w` gerade zu lesen ist.
QString sichtbarerText(QWidget &w)
{
    QStringList l;
    for (const QLabel *x : w.findChildren<QLabel *>())
        if (x->isVisibleTo(&w))
            l << x->text();
    for (const QAbstractButton *x : w.findChildren<QAbstractButton *>())
        if (x->isVisibleTo(&w))
            l << x->text() + u' ' + x->toolTip();
    return l.join(u'\n');
}

} // namespace

void tafTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe)
{
    f.setzeVeranstaltung(veranstaltung());
    const auto turnier = [&]() -> Turnier & { return const_cast<Turnier &>(f.veranstaltung().turniere.front()); };
    const auto bild = [&](QWidget &w, const QString &name) {
        if (!bildPfad.isEmpty()) {
            QApplication::processEvents();
            w.grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("taf-%1.png").arg(name)));
        }
    };
    f.zeigeSeite(Seitenart::Turnier, 0);
    QApplication::processEvents();
    TurnierSeite *s = f.turnierSeite();
    QComboBox *wahl = s->verbandWahl();
    QString gefragt;
    bool antwort = true;
    s->setzeVerbandsfrage([&](const QString &x) { gefragt = x; return antwort; });
    pruefe(wahl->isEnabled() && !wahl->currentData().toBool() && !f.veranstaltungSeite()->tafWahl()->isEnabled(),
           QStringLiteral("TAF: Verband wählbar, Vorgabe DTV oder WDSF, keine TAF-Fassung ohne TAF-Turnier"));
    const auto waehle = [&](bool taf) {
        wahl->setCurrentIndex(wahl->findData(taf));
        emit wahl->activated(wahl->currentIndex());
        QApplication::processEvents();
    };
    waehle(true);
    pruefe(verbandDesTurniers(turnier()) == Verband::TAF && s->wettbewerbsartWahl()->currentText() == QStringLiteral("Discofox")
               && s->wettbewerbsartWahl()->findText(QStringLiteral("Einzel")) < 0 && s->beisitzerWahl()->isHidden()
               && turnier().taenze == std::vector<std::string>{"Slow", "Quick"},
           QStringLiteral("TAF: Turnierseite zeigt Disziplin und Tänze der Regeldatei, keinen Beisitzer"));
    bild(f, QStringLiteral("1-turnierseite"));
    // Fehlgriff und zurück: Alle Angaben stehen wieder da.
    waehle(false);
    turnier().turnierform = "WDSF Open";
    turnier().startgruppe = "Adult";
    turnier().rollen.beisitzerIds = {1};
    antwort = false;
    waehle(true);
    pruefe(verbandDesTurniers(turnier()) == Verband::WDSF && turnier().startgruppe == "Adult" && !wahl->currentData().toBool()
               && gefragt.contains(QStringLiteral("WDSF Open → DM")) && gefragt.contains(QStringLiteral("Beisitzer")),
           QStringLiteral("TAF: Rückfrage nennt den Verlust, Abbrechen ändert nichts (%1)").arg(gefragt));
    antwort = true;
    waehle(true);
    gefragt.clear();
    waehle(false);
    pruefe(verbandDesTurniers(turnier()) == Verband::WDSF && turnier().startgruppe == "Adult" && turnier().rollen.beisitzerIds == std::vector<int>{1}
               && gefragt.isEmpty(),
           QStringLiteral("TAF: zurück bringt WDSF-Form, Startgruppe und Beisitzer wieder"));
    turnier().turnierform = "OT";
    turnier().startgruppe = "Hauptgruppe";
    turnier().rollen.beisitzerIds.clear();
    waehle(true);
    waehle(false);
    pruefe(verbandDesTurniers(turnier()) == Verband::DTV && !s->beisitzerWahl()->isHidden(), QStringLiteral("TAF: zurück auf DTV"));
    waehle(true);
    f.zeigeSeite(Seitenart::Veranstaltung);
    QApplication::processEvents();
    pruefe(f.veranstaltungSeite()->tafWahl()->isEnabled() && f.veranstaltungSeite()->tafWahl()->currentData().toString() == QStringLiteral("2027-test"),
           QStringLiteral("TAF: Fassung an der Veranstaltung"));
    bild(f, QStringLiteral("2-veranstaltung"));

    TurnierFenster *tf = f.oeffneTurnierfenster(0);
    tf->resize(1280, 760);
    AblaufSeite *a = tf->ablauf();
    QString gemeldet;
    a->setzeRueckfrage([](const QString &, const QString &) { return true; });
    a->setzeMeldung([&](const QString &, const QString &x) { gemeldet += x + u'\n'; });
    a->setzeUhr([] { return std::string("2027-05-01T10:30:00"); });
    const QRegularExpression fremd(QStringLiteral("TSO|\\bESV\\b|Turnierleiter|Beisitzer|4711"));
    QStringList funde;
    const auto lies = [&](const QString &wo) {
        QApplication::processEvents();
        const QString x = sichtbarerText(*tf);
        if (const auto m = fremd.match(x); m.hasMatch())
            funde << QStringLiteral("%1: …%2…").arg(wo, x.mid(std::max<qsizetype>(0, m.capturedStart() - 60), 140).replace(u'\n', u'|'));
    };
    a->zeige(0);
    lies(QStringLiteral("Prüfung"));
    bild(*tf, QStringLiteral("3-pruefung"));
    pruefe(sichtbarerText(*tf).contains(QStringLiteral("Supervisor")), QStringLiteral("TAF: Prüfung nennt den Supervisor"));
    for (int i = 0; i < 12 && turnier().ablauf.schritt != Ablaufschritt::Turnierende; ++i) {
        if (turnier().ablauf.schritt == Ablaufschritt::Wertung) {
            Runde &r = turnier().runden.back();
            for (auto &tanz : r.wertungen)
                for (std::size_t p = 0; p < tanz.size(); ++p)
                    for (int &w : tanz[p])
                        w = static_cast<int>(p) + 1;
            r.erfassteZettel = turnier().wertungsrichterIds;
            r.zettelstandBekannt = true;
            a->zeige(0);
        }
        a->weiter();
        lies(QStringLiteral("Schritt %1").arg(static_cast<int>(turnier().ablauf.schritt)));
    }
    pruefe(turnier().ablauf.schritt == Ablaufschritt::Turnierende, QStringLiteral("TAF: bis zum Turnierende (%1)").arg(gemeldet));
    bild(*tf, QStringLiteral("4-ende"));
    pruefe(funde.isEmpty(), QStringLiteral("TAF: kein Text zu TSO, ESV, Turnierleiter oder Beisitzer im Ablauf (%1)").arg(funde.join(QStringLiteral(" // "))));
    pruefe(!a->esvKnopf()->isVisible(), QStringLiteral("TAF: kein Knopf für die ESV"));
    pruefe(ungemeldeteAusfaelle(f.veranstaltung()).empty(), QStringLiteral("TAF: keine Ausfallmeldung offen"));
    f.zeigeSeite(Seitenart::Turnier, 0);
    QApplication::processEvents();
    pruefe(!wahl->isEnabled(), QStringLiteral("TAF: Verband nach dem Start gesperrt (%1)").arg(wahl->toolTip()));
    s->setzeVerbandsfrage({});
    tf->close();
}

} // namespace tz
