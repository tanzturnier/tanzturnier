// Selbsttest-Schritt „Aufstieg durch Beschluss“: Teilen sich zwei Paare den Platz 3 bis 4, fragt der Dialog nach, bevor er
// etwas einträgt. Anlass: Rückmeldung vom 30.12.2026, die TSO regelt den Fall nicht (AdB1). Namen ERFUNDEN.
#include "ablaufseite.h"
#include "assistenthilfe.h"
#include "hauptfenster.h"
#include "turnierfenster.h"
#include "kern/ablauf.h"

#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QTimer>

#include <functional>
#include <set>

namespace tz {

namespace {

// Endrunde ausgewertet, Nr. 3 und 4 auf dem geteilten Platz 3 bis 4.
Veranstaltung veranstaltung(const std::string &form)
{
    Veranstaltung v;
    v.titel = "Beschluss";
    v.datumVon = v.datumBis = "2027-03-06";
    v.regelwerk.tso = "2027";
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = form;
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "A";
    t.turnierart = "Standard";
    t.datum = v.datumVon;
    t.taenze = {"Langsamer Walzer", "Tango"};
    for (int i = 1; i <= 3; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, static_cast<char>('@' + i));
        v.wertungsrichter.push_back(w);
        t.wertungsrichterIds.push_back(i);
    }
    Runde er;
    er.art = Rundenart::Endrunde;
    for (int i = 1; i <= 6; ++i) {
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
        er.startnummern.push_back(i);
    }
    er.wertungen = {{{1, 1, 1}, {2, 2, 2}, {3, 4, 3}, {4, 3, 4}, {5, 5, 5}, {6, 6, 6}},
                    {{1, 1, 1}, {2, 2, 2}, {4, 3, 4}, {3, 4, 3}, {5, 5, 5}, {6, 6, 6}}};
    er.erfassteZettel = t.wertungsrichterIds;
    er.zettelstandBekannt = true;
    t.runden.push_back(er);
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
    v.turniere.push_back(t);
    return v;
}

} // namespace

void beschlussTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    struct Fall {
        std::string form;
        std::set<int> kreuze;    // im Dialog angekreuzt
        bool antwort;            // auf die Rückfrage
        QString inFrage;         // leer: keine Rückfrage erwartet
        std::set<int> erfasst;   // danach eingetragen
        QString name;
    };
    const Fall faelle[] = {
        {"LM", {1, 3, 4}, true, QStringLiteral("LTV"), {1, 3, 4}, QStringLiteral("LM, beide, bestätigt")},
        {"LM", {1, 3, 4}, false, QStringLiteral("LTV"), {1}, QStringLiteral("LM, beide, abgelehnt: nur der eindeutige Platz")},
        {"LM", {3}, true, QStringLiteral("Nr. 3."), {3}, QStringLiteral("LM, nur einer der beiden")},
        {"LM", {1, 2}, true, {}, {1, 2}, QStringLiteral("LM, ohne die beiden: keine Rückfrage")},
        {"DC", {1, 2, 3, 4}, true, QStringLiteral("Deutschland-Cup sollten alle"), {1, 2, 3, 4}, QStringLiteral("DC, alle")},
    };
    for (const Fall &x : faelle) {
        f.setzeVeranstaltung(veranstaltung(x.form));
        TurnierFenster *tf = f.oeffneTurnierfenster(0);
        AblaufSeite *a = tf->ablauf();
        QStringList gefragt, gemeldet;
        a->setzeRueckfrage([&](const QString &, const QString &text) { gefragt << text; return x.antwort; });
        a->setzeMeldung([&](const QString &, const QString &text) { gemeldet << text; });
        a->zeige(0);
        bool bedient = false;
        QTimer::singleShot(0, qApp, [&] {
            auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            auto *l = d ? d->findChild<QListWidget *>() : nullptr;
            if (!l) {
                if (d)
                    d->reject();
                return;
            }
            for (int i = 0; i < l->count(); ++i)
                if (x.kreuze.contains(l->item(i)->data(Qt::UserRole).toInt()))
                    l->item(i)->setCheckState(Qt::Checked);
            bedient = true;
            d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        });
        const bool vorher = a->beschlussHinweis()->isVisibleTo(a) && a->beschlussHinweis()->text().contains(QStringLiteral("„Aufstieg durch Beschluss …“"));
        a->beschlussAktion()->trigger();
        std::set<int> erfasst;
        for (const Meldung &m : f.veranstaltung().turniere.front().meldungen)
            if (m.beschluss.erfasst)
                erfasst.insert(m.startnummer);
        const bool frageOk = x.inFrage.isEmpty() ? gefragt.isEmpty() : gefragt.size() == 1 && gefragt.front().contains(x.inFrage);
        pruefe(bedient && frageOk && erfasst == x.erfasst && gemeldet.isEmpty(),
               QStringLiteral("Aufstieg durch Beschluss, geteilter Platz 3 bis 4: %1 (%2)").arg(x.name, (gefragt + gemeldet).join(u'|')));
        // Rückmeldung aus der Praxis (2027-01-01): „Wo trage ich Beschlussaufsteiger ein?“
        QStringList nummern;
        for (const int n : x.erfasst)
            nummern << QString::number(n);
        pruefe(vorher && a->beschlussHinweis()->text() == QStringLiteral("Beschlussaufsteiger: Nr. ") + nummern.join(QStringLiteral(", ")),
               QStringLiteral("Ergebnis nennt den Weg zu den Beschlussaufsteigern, danach die erfassten (%1)").arg(a->beschlussHinweis()->text()));
        tf->close();
    }
    // Wo die Regel nicht gilt, steht auch kein Hinweis.
    f.setzeVeranstaltung(veranstaltung("OT"));
    TurnierFenster *tf = f.oeffneTurnierfenster(0);
    tf->ablauf()->zeige(0);
    pruefe(!tf->ablauf()->beschlussHinweis()->isVisibleTo(tf->ablauf()), QStringLiteral("Offenes Turnier: kein Hinweis auf Beschlussaufsteiger"));
    tf->close();
    const QJsonArray hilfe = sucheHilfe(QStringLiteral("Wo trage ich Beschlussaufsteiger ein?"));
    pruefe(!hilfe.isEmpty() && QJsonDocument(hilfe.first().toObject()).toJson().contains("Beschlussaufsteiger"),
           QStringLiteral("Hilfe: Suche nach „Beschlussaufsteiger“ findet den Abschnitt"));
}

} // namespace tz
