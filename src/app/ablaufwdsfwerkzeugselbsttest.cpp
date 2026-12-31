// Werkzeug für ganze Turnierabläufe: die WDSF als Gegenstelle (ablaufwdsfwerkzeugselbsttest.h).
#include "ablaufwdsfwerkzeugselbsttest.h"

#include "ablaufseite.h"
#include "ajsdialog.h"
#include "auswahl.h"
#include "exportdialoge.h"
#include "hauptfenster.h"
#include "wdsfdialog.h"
#include "wdsfhochladen.h"
#include "wdsflizenzen.h"
#include "wdsfoffiziellehochladen.h"
#include "wdsfturnier.h"
#include "wdsfveranstaltung.h"

#include "kern/ajs.h"
#include "upload/zugangsdaten.h"
#include "wdsf/wdsfimport.h"

#include <QAction>
#include <QCheckBox>
#include <QInputDialog>
#include <QJsonDocument>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QTimer>
#include <QTableWidget>
#include <QTreeWidget>

#include <algorithm>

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

AjsTanz ajsTanz(const QStringList &jeKriterium)
{
    AjsTanz t;
    for (const QString &folge : jeKriterium) {
        int wert = 950;
        for (int nr : nummern(folge)) {
            t[nr] << wert;
            wert -= 20;
        }
    }
    return t;
}

QString digiAjs(Buehne &b, const QString &wr, const AjsTanz &werte, const QString &abgelehnt)
{
    const QString sitzung = b.digiSitzung(wr);
    QJsonObject r;
    b.warteBis([&] {
        const QJsonArray runden = b.http("GET", QStringLiteral("/api/digi/v1/auftrag"), {}, sitzung)["runden"].toArray();
        r = runden.isEmpty() ? QJsonObject() : runden.last().toObject();
        if (r["art"] != QJsonValue("ajs") || r["bogen"].toObject()["abgesendet"].toBool())
            return false;
        // Fehlt ein Paar auf dem Zettel, muss das Gerät wissen, dass es ausgefallen ist (erfährt es mit dem nächsten Takt).
        const QJsonArray aus = r["taenze"].toArray().at(0)["ausgefallen"].toArray(), alle = r["startnummern"].toArray();
        return std::all_of(alle.begin(), alle.end(), [&](const QJsonValue &nr) { return werte.contains(nr.toInt()) || aus.contains(nr); });
    }, 2000);
    QList<QJsonArray> zeilen(werte.isEmpty() ? 0 : werte.first().size());
    for (const QJsonValue &nr : r["startnummern"].toArray())
        for (int k = 0; k < zeilen.size(); ++k)
            zeilen[k].append(werte[nr.toInt()].value(k, -1));
    QJsonArray weitere;
    for (int k = 1; k < zeilen.size(); ++k)
        weitere.append(zeilen[k]);
    int status = 0;
    static int revision = 0;
    const QJsonObject o = b.http("POST", QStringLiteral("/api/digi/v1/runde/%1/absenden").arg(r["freigabe"].toString()),
                                 {{"werte", QJsonArray{zeilen.value(0)}}, {"werte2", weitere}, {"revision", ++revision}}, sitzung, &status);
    const QString text = o["text"].toString(), tanz = r["tanzName"].toString();
    if (abgelehnt.isEmpty())
        b.pruefe(status == 200, QStringLiteral("Digi %1, %2: abgesendet %3").arg(wr, tanz, text));
    else
        b.pruefe(status == 422 && text.startsWith(abgelehnt), QStringLiteral("Digi %1, %2: so nicht abzusenden (%3)").arg(wr, tanz, text));
    QStringList heats;
    for (const QJsonValue &g : r["taenze"].toArray().at(0)["gruppen"].toArray()) {
        QStringList n;
        for (const QJsonValue &nr : g.toArray())
            n << QString::number(nr.toInt());
        n.sort();
        heats << n.join(u' ');
    }
    return heats.join(QStringLiteral(" | "));
}

void naechsterTanz(Buehne &b)
{
    auto *frei = b.a()->findChild<QPushButton *>(QStringLiteral("digiTanzFrei"));
    if (!frei || !frei->isVisibleTo(b.a()))
        b.klick(b.a(), QStringLiteral("Digis"));
    b.warteBis([&] { frei = b.a()->findChild<QPushButton *>(QStringLiteral("digiTanzFrei")); return frei && frei->isEnabled(); }, 3000);
    b.klick(b.a(), QStringLiteral("Tanz freigeben"));
}

void rueckzugAjs(Buehne &b, int nr, const QString &abTanz)
{
    if (!b.a()->ajsErfassenKnopf()->isVisibleTo(b.a()))
        b.klick(b.a(), QStringLiteral("Erfassung"));
    int fragen = 0;
    b.imDialog([&] { b.a()->ajsErfassenKnopf()->click(); }, [&](QWidget *w) {
        if (auto *d = qobject_cast<AjsRundenDialog *>(w)) {
            // Der Knopf öffnet eigene Fragen: erst auslösen, wenn dieser Aufruf zurück ist.
            QTimer::singleShot(0, d, [&b, d] {
                for (auto *k : d->findChildren<QPushButton *>())
                    if (k->text().startsWith(QStringLiteral("Rückzug / Disqualifikation")))
                        k->click();
                d->accept();
            });
            return true;
        }
        auto *d = qobject_cast<QInputDialog *>(w);
        const QString antwort = fragen == 0 ? QString::number(nr) + u' ' : fragen == 1 ? QStringLiteral("Rückzug ab einem Tanz") : abTanz;
        if (!d)
            return false;
        ++fragen;
        for (const QString &x : d->comboBoxItems())
            if (x.startsWith(antwort)) {
                d->setTextValue(x);
                d->accept();
                return true;
            }
        return false;
    });
    b.pruefe(fragen == 3, QStringLiteral("Rückzug von %1 ab %2 vermerkt").arg(nr).arg(abTanz));
}

void papierAjs(Buehne &b, const QMap<QString, QList<AjsTanz>> &jeRichter)
{
    if (!b.a()->ajsErfassenKnopf()->isVisibleTo(b.a())) // bei digitaler Wertung stehen dort zuerst die Digis
        b.klick(b.a(), QStringLiteral("Erfassung"));
    if (!b.a()->ajsErfassenKnopf()->isVisibleTo(b.a()))
        return b.pruefe(false, QStringLiteral("Papierzettel: „Wertungen erfassen …“ ist nicht zu sehen"));
    QStringList rot;
    b.imDialog([&] { b.a()->ajsErfassenKnopf()->click(); }, [&](QWidget *w) {
        auto *d = qobject_cast<AjsRundenDialog *>(w);
        if (!d)
            return false;
        for (auto i = jeRichter.cbegin(); i != jeRichter.cend(); ++i)
            for (int tanz = 0; tanz < i.value().size(); ++tanz) {
                d->waehleZettel(b.wrId(i.key()), tanz);
                for (int z = 0; z < d->erfassung()->rowCount(); ++z) {
                    const QString kopf = d->erfassung()->item(z, 0)->text();
                    const int nr = QRegularExpression(QStringLiteral("\\d+")).match(kopf).captured().toInt();
                    const QList<int> werte = i.value()[tanz][nr];
                    if (werte.size() != d->erfassung()->columnCount() - 1)
                        rot << QStringLiteral("%1 Nr. %2: %3 Spalten").arg(i.key()).arg(nr).arg(d->erfassung()->columnCount() - 1);
                    for (int k = 0; k < werte.size() && k + 1 < d->erfassung()->columnCount(); ++k) {
                        d->tippe(z, k + 1, QString::number(werte[k] / 100.0, 'f', 1).replace(u'.', u','));
                        if (const auto *f = d->erfassung()->item(z, k + 1); f && !f->toolTip().isEmpty())
                            rot << QStringLiteral("%1 Nr. %2: %3").arg(i.key()).arg(nr).arg(f->toolTip());
                    }
                }
            }
        d->accept();
        return true;
    });
    b.pruefe(rot.isEmpty(), QStringLiteral("Papierzettel %1 erfasst %2").arg(QStringList(jeRichter.keys()).join(u' '), rot.mid(0, 5).join(QStringLiteral("; "))));
}

void pruefeEnglisch(Buehne &b, const QString &was, const QStringList &stellen, const QStringList &bekannt)
{
    static const QRegularExpression deutsch(QStringLiteral(
        "[äöüÄÖÜß]|\\b(Platz|Paare?|Kreuze?|Vorrunde|Halbfinale|Endrunde|Zwischenrunde|weiter|disqualifiziert|disq\\.|Summe|ausgeschieden|Wertungsrichter|"
        "Startnummern?|Tanz|Gruppe|Ergebnis|Verein|Runde|Punkte|Aufgabe|Verletzung|Unterschrift|Datum|nicht|und|oder|der|die|das|von|mit|Nr\\. und)\\b"));
    static const QRegularExpression zahl(QStringLiteral("\\d+")), nurZahl(QStringLiteral("^[\\d\\s.,–/()+-]+$")), datum(QStringLiteral("\\d+\\.\\d+\\.\\d{4}"));
    const auto ziffern = [](const QString &x) {
        QStringList l;
        for (auto i = zahl.globalMatch(x); i.hasNext();)
            l << i.next().captured();
        return l;
    };
    const Veranstaltung &v = b.veranstaltung();
    const int turnier = static_cast<int>(&b.t() - v.turniere.data());
    QStringList fehler, offen = stellen, nochDeutsch = bekannt;
    int listen = 0;
    const auto einer = [&](Liste liste, int runde) {
        Druckauftrag auftrag{liste, turnier, runde};
        const Dokument de = erzeuge(v, auftrag);
        auftrag.sprache = DruckSprache::Englisch;
        const Dokument en = erzeuge(v, auftrag);
        if (!de.fehler.isEmpty() && !en.fehler.isEmpty())
            return;
        ++listen;
        const QString name = runde < 0 ? de.kennung : QStringLiteral("%1 Runde %2").arg(de.kennung).arg(runde + 1);
        const auto melde = [&](const QString &x) { fehler << name + QStringLiteral(": ") + x; };
        if (de.fehler != en.fehler || de.abschnitte.size() != en.abschnitte.size() || de.zettel.size() != en.zettel.size())
            return melde(QStringLiteral("anderer Aufbau"));
        QStringList texte{en.liste, en.titel, en.runde};
        for (qsizetype i = 0; i < en.abschnitte.size(); ++i) {
            const Abschnitt &x = de.abschnitte[i], &y = en.abschnitte[i];
            texte << y.ueberschrift << y.kopfzeilen << y.hinweise << y.unterschriften;
            for (const Spalte &s : y.spalten)
                texte << s.titel;
            if (x.zeilen.size() != y.zeilen.size() || x.spalten.size() != y.spalten.size()) {
                melde(QStringLiteral("%1 statt %2 Zeilen in „%3“").arg(y.zeilen.size()).arg(x.zeilen.size()).arg(x.ueberschrift));
                continue;
            }
            for (qsizetype z = 0; z < x.zeilen.size(); ++z)
                for (qsizetype c = 0; c < std::max(x.zeilen[z].zellen.size(), y.zeilen[z].zellen.size()); ++c) {
                    const QString d = x.zeilen[z].zellen.value(c), e = y.zeilen[z].zellen.value(c);
                    texte << e;
                    if (nurZahl.match(d).hasMatch() && !datum.match(d).hasMatch() && ziffern(d) != ziffern(e))
                        melde(QStringLiteral("„%1“ statt „%2“").arg(e, d));
                }
        }
        for (qsizetype i = 0; i < en.zettel.size(); ++i) {
            texte << en.zettel[i].runde << en.zettel[i].taenze << en.zettel[i].vorgabe << en.zettel[i].paareText;
            if (en.zettel[i].nummern != de.zettel[i].nummern || en.zettel[i].kuerzel != de.zettel[i].kuerzel)
                melde(QStringLiteral("Zettel %1 mit anderen Nummern").arg(de.zettel[i].kuerzel));
        }
        for (const QString &x : texte)
            if (const auto m = deutsch.match(x); m.hasMatch()) {
                const auto k = std::find_if(bekannt.begin(), bekannt.end(), [&](const QString &anfang) { return x.startsWith(anfang); });
                if (k == bekannt.end())
                    melde(QStringLiteral("deutsch: „%1“").arg(x));
                else
                    nochDeutsch.removeAll(*k);
            }
        for (const QString &s : stellen)
            if (const int stelle = s.section(u'|', 1, 1).toInt(); stelle == runde + 1 && s.section(u'|', 0, 0) == de.kennung && texte.contains(s.section(u'|', 2)))
                offen.removeAll(s);
    };
    for (Liste l : listenDerEbene(Ebene::Turnier))
        einer(l, -1);
    for (int i = 0; i < static_cast<int>(b.t().runden.size()); ++i) {
        for (Liste l : listenDerEbene(Ebene::Runde))
            einer(l, i);
        if (istAjsRunde(b.t().runden[static_cast<std::size_t>(i)])) // im Katalog beim Turnier, aber je Runde
            for (Liste l : {Liste::AjsZettel, Liste::AjsErgebnis, Liste::AjsEinzelwertungen})
                einer(l, i);
    }
    for (const QString &s : offen)
        fehler << QStringLiteral("fehlt: ") + s;
    for (const QString &s : nochDeutsch)
        fehler << QStringLiteral("nicht mehr deutsch, bitte streichen: ") + s;
    fehler.removeDuplicates();
    b.pruefe(fehler.isEmpty(), QStringLiteral("%1: %2 Listen englisch wie deutsch%3").arg(was).arg(listen).arg(fehler.isEmpty() ? QString() : QStringLiteral("\n            ") + fehler.join(QStringLiteral("\n            "))));
}

} // namespace tz::ablauf
