// Selbsttest-Schritt Personalplanung (docs/personalplanung.md): Großveranstaltung
// mit 60 Wertungsrichtern. Einteilen, Vorschläge, Rückfrage bei fehlender Lizenz,
// Verfügbarkeit, Ausfall mit Ersatz, Sperre am Arbeitsplatz, Dialog
// „Wertungsrichter fällt aus“. Personen und Vereine ERFUNDEN.
#include "ablaufseite.h"
#include "hauptfenster.h"
#include "personalplanseite.h"
#include "turnierfenster.h"
#include "kern/zeitplan.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QTableWidget>
#include <QTabWidget>
#include <QTimer>
#include <QTreeWidget>

#include <functional>

namespace tz {

namespace {

const std::string kTag = "2027-03-13";

// 24 Turniere auf vier Flächen, 60 Wertungsrichter aus 15 Landesverbänden, vier Leitende.
Veranstaltung gross()
{
    Veranstaltung v;
    v.titel = "Personalplanung";
    v.kennung = "personalplanung";
    v.datumVon = kTag;
    v.datumBis = "2027-03-14";
    v.regelwerk.tso = "2027";
    for (int i = 0; i < 4; ++i)
        v.flaechen.push_back({i + 1, std::string(1, static_cast<char>('A' + i)), "Parkett", 20, 14, "", 0});
    const char *const klassen[] = {"D", "C", "B", "A", "S", "S"};
    for (int i = 0; i < 24; ++i) {
        Turnier t;
        t.id = i + 1;
        t.wettbewerbsart = "Einzel";
        t.turnierform = "OT";
        t.startgruppe = i % 2 ? "Senioren I" : "Hauptgruppe";
        t.startklasse = klassen[i / 4];
        t.turnierart = i % 4 < 2 ? "Standard" : "Latein";
        t.titel = t.startgruppe + " " + t.startklasse + " " + t.turnierart;
        t.taenze = i % 4 < 2 ? std::vector<std::string>{"LW", "TG", "WW", "SF", "QU"} : std::vector<std::string>{"SB", "CC", "RB", "PD", "JV"};
        t.datum = kTag;
        t.uhrzeit = i < 4 ? "10:00" : ""; // die übrigen folgen auf der Fläche
        t.flaecheId = i % 4 + 1;
        for (int n = 1; n <= 12; ++n) {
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
    const char *const ltv[] = {"TBW", "LTVB", "LTVBe", "LTVBr", "LTVHB", "HTV", "HATV", "TMV", "NTV", "TNW", "TRP", "SLT", "TVS", "LTVSa", "TSH"};
    const std::vector<std::string> lizenzen[] = {{"WR-S-Std", "WR-S-Lat"}, {"WR-A-Std", "WR-A-Lat"}, {"WR-S-Std", "WR-A-Lat"}, {"WR-C"}};
    for (int i = 0; i < 60; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = (i < 26 ? std::string() : std::string(1, static_cast<char>('A' + i / 26 - 1))) + static_cast<char>('A' + i % 26);
        w.name = "Richter " + std::to_string(i + 1);
        w.verein = {"TSC Probe " + std::to_string(i + 1), ltv[i % 15], "GER"};
        w.verbandsId = "DE" + std::to_string(100200300 + i);
        w.esvLizenzen = {lizenzen[i / 15], "2027-03-01", 2027, false};
        v.wertungsrichter.push_back(w);
    }
    for (int i = 0; i < 4; ++i) {
        Funktionaer x;
        x.id = i + 1;
        x.name = "Leitung " + std::to_string(i + 1);
        x.verbandsId = "DE" + std::to_string(100300300 + i);
        x.esvLizenzen = {i < 3 ? std::vector<std::string>{"TL"} : std::vector<std::string>{}, "2027-03-01", 2027, false};
        v.funktionaere.push_back(x);
    }
    for (const Turnier &t : std::vector<Turnier>(v.turniere))
        planeTurnierEin(v, t.id, kTag, t.flaecheId);
    return v;
}

} // namespace

void personalplanSelbsttest(Hauptfenster &f, const std::function<void(const QString &)> &foto,
                            const std::function<void(bool, const QString &)> &pruefe)
{
    PersonalplanSeite *s = f.personalplanSeite();
    s->setzeUhr([] { return std::string("2027-03-01T12:00:00"); });
    QString gefragt;
    bool ja = false;
    s->setzeRueckfrage([&](const QString &, const QString &x) { gefragt = x; return ja; });
    f.setzeVeranstaltung(gross());
    QElapsedTimer t;
    t.start();
    f.zeigeSeite(Seitenart::Personalplan);
    QApplication::processEvents();
    const auto dauer = t.elapsed();
    const Veranstaltung &v = f.veranstaltung();
    const auto turnier = [&](int id) -> const Turnier & { return v.turniere[static_cast<size_t>(id - 1)]; };
    const auto spalte = [&](QTableWidget *w, int id, int sp) {
        for (int z = 0; z < w->rowCount(); ++z)
            if (w->item(z, 0)->data(Qt::UserRole).toInt() == id)
                return w->item(z, sp)->text();
        return QString();
    };
    pruefe(s->isVisible() && s->turniere()->rowCount() == 24 && spalte(s->turniere(), 1, 0) == QStringLiteral("10:00") && s->turniere()->item(0, 6)->text() == QStringLiteral("offen"),
           QStringLiteral("Personalplanung: 24 Turniere mit Zeiten aus dem Zeitplan, alle offen (%1 ms)").arg(dauer));

    // S-Standard (17): nur die 30 mit WR-S-Std; ohne „nur Geeignete“ alle 60.
    s->waehleTurnier(17);
    const int geeignet = s->kandidaten()->rowCount();
    s->nurGeeignete()->setChecked(false);
    const int alle = s->kandidaten()->rowCount();
    pruefe(geeignet == 30 && alle == 60 && s->kandidaten()->item(0, 0)->text() == QStringLiteral("✓") && s->kandidaten()->item(59, 0)->text() == QStringLiteral("✕"),
           QStringLiteral("Personalplanung: für S Standard 30 von 60 geeignet (%1/%2), die Geeigneten zuerst").arg(geeignet).arg(alle));
    s->nurGeeignete()->setChecked(true);

    // WR-C für ein S-Turnier: Rückfrage mit Grund; Nein ändert nichts.
    const bool abgelehnt = !s->teileEin(46) && gefragt.contains(QStringLiteral("WR-S")) && turnier(17).wertungsrichterIds.empty();
    ja = true;
    const bool trotzdem = s->teileEin(46) && turnier(17).wertungsrichterIds == std::vector<int>{46} && spalte(s->turniere(), 17, 6).startsWith(QStringLiteral("✕"));
    s->waehleEingeteilten(Planrolle::Wertungsrichter, 46);
    const bool raus = s->nimmHeraus() && turnier(17).wertungsrichterIds.empty();
    pruefe(abgelehnt && trotzdem && raus, QStringLiteral("Personalplanung: zu niedrige Lizenz fragt mit Begründung nach, bleibt danach als ✕ sichtbar, Herausnehmen"));

    // Alle Turniere aus den Vorschlägen besetzen: immer der erste.
    ja = false;
    bool besetzt = true;
    for (const Turnier &x : std::vector<Turnier>(v.turniere)) {
        s->waehleTurnier(x.id);
        s->setzeRolle(Planrolle::Wertungsrichter);
        for (int n = besetzungssoll(v, x); n > 0; --n)
            besetzt = s->kandidaten()->rowCount() > 0 && s->teileEin(s->kandidaten()->item(0, 0)->data(Qt::UserRole).toInt()) && besetzt;
    }
    for (int id = 1; id <= 24; ++id)
        besetzt = besetzt && spalte(s->turniere(), id, 5) == QStringLiteral("fehlt");
    s->waehleTurnier(1);
    s->setzeRolle(Planrolle::Turnierleiter);
    const int leitende = s->kandidaten()->rowCount(); // ohne TL-Lizenz: ausgeblendet
    const bool tl = s->teileEin(1);
    s->setzeRolle(Planrolle::Beisitzer);
    const bool bs = s->teileEin(2);
    pruefe(besetzt && leitende == 3 && tl && bs && turnier(1).rollen.turnierleiterId == 1 && spalte(s->turniere(), 1, 6) == QStringLiteral("✓ besetzt"),
           QStringLiteral("Personalplanung: 24 Turniere aus den Vorschlägen besetzt, Leitung nur mit Turnierleiterlizenz (%1 von 4)").arg(leitende));
    // Dieselbe Person zur selben Zeit auf einer anderen Fläche.
    s->waehleTurnier(2);
    s->setzeRolle(Planrolle::Turnierleiter);
    gefragt.clear();
    const bool doppelt = !s->teileEin(1) && gefragt.contains(QStringLiteral("Gleichzeitig"));
    pruefe(doppelt, QStringLiteral("Personalplanung: Turnierleiter zur selben Zeit auf zwei Flächen fällt auf"));

    // Ausfall: nicht verfügbar melden, betroffene Turniere werden genannt, Ersatz vorschlagen.
    s->waehleTurnier(17);
    const int wer = turnier(17).wertungsrichterIds.front();
    const int betroffen = s->setzeVerfuegbarkeiten({{true, wer}}, {{kTag, true, {}, {}}}, {});
    const bool gemeldet = betroffen > 0 && s->meldung()->isVisible() && spalte(s->turniere(), 17, 6).startsWith(QStringLiteral("✕"));
    s->setzeRolle(Planrolle::Wertungsrichter);
    s->waehleEingeteilten(Planrolle::Wertungsrichter, wer);
    if (foto)
        foto(QStringLiteral("personalplanung"));
    const int neu = s->kandidaten()->rowCount() > 0 ? s->kandidaten()->item(0, 0)->data(Qt::UserRole).toInt() : 0;
    const size_t vorher = turnier(17).wertungsrichterIds.size();
    const auto sitzt = [&](int id) { const auto &l = turnier(17).wertungsrichterIds; return std::find(l.begin(), l.end(), id) != l.end(); };
    const bool ersetzt = neu && neu != wer && s->teileEin(neu) && sitzt(neu) && !sitzt(wer) && turnier(17).wertungsrichterIds.size() == vorher
                         && !spalte(s->turniere(), 17, 6).startsWith(QStringLiteral("✕"));
    pruefe(gemeldet && ersetzt, QStringLiteral("Personalplanung: Ausfall nennt %1 Turniere, der erste Vorschlag ersetzt die Person").arg(betroffen));
    s->reiter()->setCurrentIndex(1);
    pruefe(s->personen()->rowCount() == 64 && spalte(s->personen(), wer, 4).endsWith(QStringLiteral("nicht")), QStringLiteral("Personalplanung: Personen mit Verfügbarkeit"));
    if (foto)
        foto(QStringLiteral("personalplanung-personen"));
    s->reiter()->setCurrentIndex(0);

    // Dialog: Uhrzeit prüfen, Angaben je Tag.
    {
        VerfuegbarkeitDialog d(QStringLiteral("Richter 1"), veranstaltungstage(v), {{kTag, false, "09:00", ""}});
        const auto felder = d.findChildren<QLineEdit *>();
        const auto arten = d.findChildren<QComboBox *>();
        bool ok = felder.size() == 4 && arten.size() == 2;
        if (ok) {
            felder[1]->setText(QStringLiteral("25:00"));
            d.accept();
            ok = d.result() != QDialog::Accepted;
            felder[1]->setText(QStringLiteral("1730"));
            arten[1]->setCurrentIndex(2);
            d.accept();
            ok = ok && d.result() == QDialog::Accepted
                 && d.angaben() == std::vector<Verfuegbarkeit>{{kTag, false, "09:00", "17:30"}, {"2027-03-14", true, "", ""}};
        }
        pruefe(ok, QStringLiteral("Personalplanung: Verfügbarkeit je Tag, falsche Uhrzeit abgelehnt"));
    }

    // Turnierfenster: „Wertungsrichter fällt aus“ bietet dieselbe Reihenfolge und die Gründe.
    {
        Veranstaltung w = v;
        Turnier &x = w.turniere[16];
        Runde r;
        r.art = Rundenart::Vorrunde;
        r.zuQualifizieren = 6;
        for (const Meldung &m : x.meldungen)
            r.startnummern.push_back(m.startnummer);
        x.runden.push_back(r);
        x.ablauf.zustand = Ablaufzustand::Laeuft;
        x.ablauf.schritt = Ablaufschritt::Wertung;
        x.ablauf.runde = 0;
        f.setzeVeranstaltung(w);
        AblaufSeite *a = f.oeffneTurnierfenster(16)->ablauf();
        QApplication::processEvents();
        bool ok = false;
        QString text;
        QTimer::singleShot(0, a, [&] {
            QWidget *d = QApplication::activeModalWidget();
            if (!d)
                return;
            d->findChild<QComboBox *>(QStringLiteral("wrAusfallWer"))->setCurrentIndex(0);
            d->findChild<QRadioButton *>(QStringLiteral("wrAusfallErsatz"))->setChecked(true);
            auto *k = d->findChild<QComboBox *>(QStringLiteral("wrAusfallKandidat"));
            ok = k->itemText(0).startsWith(QStringLiteral("✓")) && k->itemData(k->count() - 1).toInt() == 0 && k->itemText(k->count() - 2).startsWith(QStringLiteral("✕"));
            k->setCurrentIndex(k->findData(46)); // WR-C
            text = d->findChild<QLabel *>(QStringLiteral("wrAusfallEignung"))->text();
            static_cast<QDialog *>(d)->reject();
        });
        a->wrAusfallAktion()->trigger();
        pruefe(ok && text.contains(QStringLiteral("WR-S")), QStringLiteral("Ablauf: Ersatz nach Eignung gereiht, Einwände stehen darunter (%1)").arg(text.simplified()));

        // Nach dem Beginn führt der Weg über das Turnierfenster.
        f.zeigeSeite(Seitenart::Personalplan);
        s->waehleTurnier(17);
        s->setzeRolle(Planrolle::Wertungsrichter);
        const auto gericht = turnier(17).wertungsrichterIds;
        pruefe(turnierHatBegonnen(turnier(17)) == !s->teileEin(5) || turnier(17).wertungsrichterIds != gericht,
               QStringLiteral("Personalplanung: nach dem Beginn Verweis auf das Turnierfenster"));
        f.oeffneTurnierfenster(16)->close();
    }
    { // R2-GV-5: Sammelersatz für den ganzen Tag. Drei Turniere heute (frei, begonnen, anderswo bearbeitet), eines morgen.
        Veranstaltung w = gross();
        w.turniere.resize(4);
        w.zeitplan = {};
        const char *const titel[] = {"Frei", "Begonnen", "Gesperrt", "Morgen"};
        for (int i = 0; i < 4; ++i) {
            w.turniere[static_cast<size_t>(i)].titel = titel[i];
            w.turniere[static_cast<size_t>(i)].wertungsrichterIds = {1};
        }
        w.turniere[1].runden.emplace_back();
        w.turniere[1].ablauf.zustand = Ablaufzustand::Laeuft;
        w.turniere[1].ablauf.schritt = Ablaufschritt::Wertung;
        w.turniere[3].datum = "2027-03-14";
        f.setzeVeranstaltung(w);
        f.zeigeSeite(Seitenart::Personalplan);
        s->setzeSperrpruefung([](int id) { return id == 3 ? QStringLiteral("AP2") : QString(); });
        s->waehleTurnier(1);
        s->setzeRolle(Planrolle::Wertungsrichter);
        s->waehleEingeteilten(Planrolle::Wertungsrichter, 1);
        const auto gerichte = [&] {
            std::vector<std::vector<int>> l;
            for (const Turnier &x : v.turniere)
                l.push_back(x.wertungsrichterIds);
            return l;
        };
        const auto vorher = gerichte();
        ja = false;
        gefragt.clear();
        const bool nichts = s->ersetzeAmTag(2) == 0 && gerichte() == vorher;
        const qsizetype wird = gefragt.indexOf(QStringLiteral("Wird ersetzt:")), bleibt = gefragt.indexOf(QStringLiteral("Bleibt unverändert:"));
        const bool vorschau = wird >= 0 && bleibt > wird && gefragt.mid(wird, bleibt - wird).contains(QStringLiteral("\nFrei"))
                              && gefragt.mid(bleibt).contains(QStringLiteral("Begonnen: hat begonnen"))
                              && gefragt.mid(bleibt).contains(QStringLiteral("Gesperrt: wird gerade an Rechner „AP2“"))
                              && !gefragt.contains(QStringLiteral("Morgen"));
        pruefe(nichts && vorschau, QStringLiteral("R2-GV-5: Vorschau nennt Ersatz, Begonnenes und Gesperrtes, ohne den Folgetag (%1)").arg(gefragt.simplified()));
        ja = true;
        s->waehleEingeteilten(Planrolle::Wertungsrichter, 1);
        const int n = s->ersetzeAmTag(2);
        pruefe(n == 1 && gerichte() == std::vector<std::vector<int>>{{2}, {1}, {1}, {1}} && s->meldung()->text().contains(QStringLiteral("AP2")),
               QStringLiteral("R2-GV-5: ersetzt nur im freien Turnier des Tages (%1)").arg(n));
        s->setzeSperrpruefung({});
        ja = false;
    }
    s->setzeRueckfrage({});
    s->setzeUhr({});
}

} // namespace tz
