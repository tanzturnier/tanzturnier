// Werkzeug für ganze Turnierabläufe: die WDSF als Gegenstelle (ablaufwdsfwerkzeugselbsttest.h).
#include "ablaufwdsfwerkzeugselbsttest.h"

#include "auswahl.h"
#include "exportdialoge.h"
#include "hauptfenster.h"
#include "wdsfdialog.h"
#include "wdsfhochladen.h"
#include "wdsflizenzen.h"
#include "wdsfoffiziellehochladen.h"
#include "wdsfturnier.h"
#include "wdsfveranstaltung.h"

#include "upload/zugangsdaten.h"
#include "wdsf/wdsfimport.h"

#include <QAction>
#include <QCheckBox>
#include <QJsonDocument>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTreeWidget>

namespace tz::ablauf {

WdsfGegenstelle::WdsfGegenstelle(Buehne &b) : m_b(b)
{
    setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>());
    const bool laeuft = api.starte();
    api.erfundeneOffizielle = false;
    api.gruppenangaben = {{"location", "Beispielstadt"}, {"country", "Austria"}}; // in Deutschland käme zuerst die ESV
    wdsfPrueferErsatz() = {QUrl(api.basis()), m_ordner.filePath(QStringLiteral("bestand.tzb"))};
    WdsfZugangSeite zugang;
    zugang.setzeEingabe(QStringLiteral("nur-im-speicher"));
    m_b.pruefe(laeuft && zugang.speichere() && !ladeWdsfToken(false).isEmpty(), QStringLiteral("WDSF-Nachbau läuft, Token eingetragen"));
    exportErsatz().lizenz = [](const QDate &) {
        return Lizenzpruefung{Lizenzbefund::Gueltig, {QStringLiteral("x"), {QStringLiteral("wdsf")}, QDate(2026, 1, 1), {}}};
    };
}

WdsfGegenstelle::~WdsfGegenstelle()
{
    exportErsatz() = {};
    // Wie main.cpp für den übrigen Selbsttest: eine Adresse, unter der niemand antwortet.
    wdsfPrueferErsatz() = {QUrl(QStringLiteral("http://localhost:9/api/2")), QStringLiteral("/kein-wdsf-bestand.tzb")};
    setzeGeheimspeicher(nullptr);
}

void WdsfGegenstelle::wettbewerb(int id, const QJsonObject &angaben)
{
    QJsonObject o{{"country", "Austria"}, {"location", "Beispielstadt"}};
    for (auto i = angaben.begin(); i != angaben.end(); ++i)
        o[i.key()] = i.value();
    o["competitionType"] = angaben["type"]; // in der Liste heißt das Feld anders
    api.wettbewerbeDerGruppe[id] = o;
    api.wettbewerbsstatus[id] = QStringLiteral("RegistrationClosed");
}

void WdsfGegenstelle::paar(int wettbewerb, int startnummer)
{
    const int id = teilnehmer(wettbewerb, startnummer);
    const auto person = [&](const char *vorname, const char *name, int n) {
        return QJsonObject{{"name", vorname}, {"surname", QStringLiteral("%1%2").arg(QLatin1String(name)).arg(startnummer)}, {"min", 10000000 + id % 100000 * 10 + n}, {"country", "Austria"}};
    };
    api.teilnehmer[id] = {{"id", id}, {"art", "couple"}, {"competitionId", wettbewerb}, {"number", startnummer}, {"status", "Registered"}, {"rank", "0"},
                          {"name", QStringLiteral("Muster%1, Herr - Probe%1, Dame").arg(startnummer)}, {"country", "Austria"}, {"coupleId", QStringLiteral("rls-%1").arg(id)},
                          {"athletes", QJsonArray{person("Herr", "Muster", 1), person("Dame", "Probe", 2)}}};
}

void WdsfGegenstelle::offizieller(int wettbewerb, const QString &buchstabe)
{
    const int n = buchstabe.isEmpty() ? 99 : buchstabe[0].unicode() - 'A';
    const int id = wettbewerb * 100 + n;
    static const QStringList laender{"Austria", "Italy", "France", "Poland", "Spain", "Hungary", "Denmark", "Finland", "Norway", "Portugal", "Romania", "Slovenia", "Estonia"}; // jeder aus einem anderen Land (C.3.6)
    api.offizielle[id] = {{"id", id}, {"competitionId", wettbewerb}, {"country", laender.value(n, "Sweden")}, {"min", 10090000 + n},
                          {"name", buchstabe.isEmpty() ? QStringLiteral("Chair Muster") : QStringLiteral("Wertung %1").arg(buchstabe)},
                          {"task", buchstabe.isEmpty() ? "Chairman" : "Adjudicator"}, {"letter", buchstabe.isEmpty() ? QJsonValue() : QJsonValue(buchstabe)}};
}

QString WdsfGegenstelle::lade(Hauptfenster &f)
{
    f.zeigeAuswahl();
    QStringList berichte;
    m_b.imDialog([&] { m_b.klick(f.auswahlSeite(), QStringLiteral("Aus WDSF-Datenbank")); }, [&](QWidget *w) {
        if (auto *d = qobject_cast<WdsfVeranstaltungDialog *>(w)) {
            d->setzeZeitraum(QDate(2027, 3, 1), QDate(2027, 3, 31));
            d->suchKnopf()->click();
            if (!m_b.warteBis([d] { return d->anlegeKnopf()->isEnabled(); })) { // die einzige Veranstaltung ist gleich gewählt
                m_b.pruefe(false, QStringLiteral("WDSF-Nachbau: %1").arg(d->meldung()->text()));
                return false;
            }
            d->anlegeKnopf()->click();
            return true;
        }
        if (auto *d = qobject_cast<QDialog *>(w)) { // Bericht der Übernahme
            for (QLabel *l : d->findChildren<QLabel *>())
                berichte << l->text();
            d->accept();
            return true;
        }
        return false;
    });
    m_b.pruefe(!f.pfad().isEmpty() && !f.zeigtAuswahl(), QStringLiteral("Veranstaltung aus der WDSF angelegt (%1)").arg(berichte.join(u' ').simplified()));
    // Die Lizenzen der Offiziellen kommen danach im Hintergrund.
    qsizetype zuvor = -1;
    while (zuvor != api.anfragen.size()) {
        zuvor = api.anfragen.size();
        m_b.warte(200);
    }
    return f.pfad();
}

void WdsfGegenstelle::menue(Hauptfenster &f, int turnier, const QString &text, const std::function<bool(QWidget *)> &bediene)
{
    m_b.warte(400); // Eingaben im Turnierfenster kommen verzögert ins Hauptfenster; so schnell ist dort sonst niemand
    // Die Menüpunkte wirken auf das links gewählte Turnier.
    for (QTreeWidgetItemIterator i(f.turnierNavigation()); *i; ++i)
        if ((*i)->data(0, Qt::UserRole + 1).toInt() == turnier && (*i)->data(0, Qt::UserRole + 1).isValid()) {
            f.turnierNavigation()->setCurrentItem(*i);
            break;
        }
    for (QAction *m : f.menuBar()->actions())
        if (m->menu())
            for (QAction *x : m->menu()->actions())
                if (x->text().remove(u'&').startsWith(text)) {
                    if (!x->isEnabled())
                        return m_b.pruefe(false, QStringLiteral("Menü „%1“ ist gesperrt").arg(text));
                    return m_b.imDialog([x] { x->trigger(); }, bediene);
                }
    m_b.pruefe(false, QStringLiteral("Menü „%1“").arg(text));
}

void WdsfGegenstelle::uebernimm(Hauptfenster &f, int turnier, bool offizielle, bool startliste)
{
    menue(f, turnier, QStringLiteral("WDSF: Offizielle, Startliste"), [&](QWidget *w) {
        auto *d = qobject_cast<WdsfTurnierDialog *>(w);
        if (!d) { // Bericht der Übernahme
            if (auto *x = qobject_cast<QDialog *>(w))
                x->accept();
            return qobject_cast<QDialog *>(w) != nullptr;
        }
        d->offizielleWahl()->setChecked(offizielle);
        d->startlisteWahl()->setChecked(startliste);
        d->abrufKnopf()->click();
        const bool da = m_b.warteBis([d] { return d->uebernehmKnopf()->isEnabled(); });
        m_b.pruefe(da, QStringLiteral("von der WDSF übernommen: %1").arg((da ? d->vorschau()->toPlainText() : d->meldung()->text()).simplified()));
        if (da)
            d->uebernehmKnopf()->click();
        return da;
    });
    m_b.warte(400); // das Turnierfenster zieht nach
}

void WdsfGegenstelle::meldeOffizielle(Hauptfenster &f, int turnier)
{
    menue(f, turnier, QStringLiteral("WDSF: Offizielle hochladen"), [&](QWidget *w) {
        auto *d = qobject_cast<WdsfOffizielleHochladenDialog *>(w);
        if (!d)
            return false;
        m_b.warteBis([d] { return !d->laedt() && d->bestaetigung()->isEnabled(); });
        d->bestaetigung()->setChecked(true);
        d->sendeKnopf()->click();
        m_b.warteBis([d] { return !d->laeuft() && !d->laedt() && !d->kennungen().empty(); });
        m_b.pruefe(!d->kennungen().empty(), QStringLiteral("Offizielle an den WDSF-Nachbau gesendet: %1").arg(d->meldung()->text().simplified()));
        d->reject();
        return true;
    });
}

void WdsfGegenstelle::melde(Hauptfenster &f, int turnier)
{
    const int wettbewerb = wdsfWettbewerbsnummer(f.veranstaltung().turniere.at(static_cast<std::size_t>(turnier)));
    menue(f, turnier, QStringLiteral("WDSF: Ergebnisse hochladen"), [&](QWidget *w) {
        auto *d = qobject_cast<WdsfHochladenDialog *>(w);
        if (!d)
            return false;
        m_b.pruefe(d->plan().moeglich(), QStringLiteral("Hochladen zur WDSF möglich %1").arg(d->plan().hindernisse.join(QStringLiteral(" | "))));
        d->bestaetigung()->setChecked(true);
        d->sendeKnopf()->click();
        m_b.warteBis([d] { return !d->laeuft(); });
        m_b.pruefe(d->ergebnis().ganz() && d->ergebnis().abbruch.isEmpty() && d->ergebnis().gesendet > 0, QStringLiteral("Ergebnis an den WDSF-Nachbau gesendet (%1)").arg(d->meldung()->text().simplified()));
        d->reject();
        return true;
    });
    QJsonArray l;
    for (const QJsonObject &p : std::as_const(api.teilnehmer))
        if (p["competitionId"].toInt() == wettbewerb)
            l << p;
    QJsonObject buchstaben;
    for (const QJsonObject &o : std::as_const(api.offizielle))
        buchstaben[QString::number(o["id"].toInt())] = o["letter"];
    m_b.meldung = QJsonDocument(QJsonObject{{"offizielle", buchstaben}, {"wdsf", l}}).toJson(QJsonDocument::Compact);
}

int WdsfGegenstelle::setzeStatus(int wettbewerb, const QString &status)
{
    WdsfClient client;
    richteWdsfEin(client, ladeWdsfToken(false));
    client.setzeSchreibenErlaubt(true);
    int nummer = -1;
    client.setzeWettbewerbStatus(wettbewerb, status, [&nummer](const WdsfErgebnis<WdsfStatus> &e) { nummer = e.ok() ? 0 : e.fehler.nummer; });
    m_b.warteBis([&nummer] { return nummer >= 0; });
    return nummer;
}

} // namespace tz::ablauf
