// Selbsttest der Vorbereitung durch den KI-Assistenten (ADR-37, Stufe 3): jedes Werkzeug mit richtigen
// und falschen Eingaben, Beispielausschreibung, Sperre, Übernehmen und Rückgängig, ESV-Datei.
#include "assistentanbindung.h"
#include "assistentdialog.h"
#include "assistentsperre.h"
#include "assistentvorbereitung.h"
#include "hauptfenster.h"

#include "daten/speicher.h"
#include "esv/esv.h"
#include "kern/ablauf.h"
#include "kern/planregeln.h"
#include "kern/stammdaten.h"
#include "kern/zeitplan.h"

#include <QApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QPushButton>
#include <QAbstractButton>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QMessageBox>
#include <QSet>
#include <QSettings>
#include <QTimer>

#include <functional>

namespace tz {

namespace {

QString text(const Assistentwerkzeuge::Ergebnis &e) { return e.ergebnis["content"].toArray().at(0)["text"].toString(); }
QJsonObject json(const Assistentwerkzeuge::Ergebnis &e) { return QJsonDocument::fromJson(text(e).toUtf8()).object(); }
bool gut(const Assistentwerkzeuge::Ergebnis &e) { return !e.unbekannt && !e.ergebnis["isError"].toBool(); }

QJsonObject turnier(const char *k, const char *gruppe, const char *klasse, const char *art, const QString &tag, const char *beginn, int paare, const char *flaeche)
{
    return {{"kennung", k}, {"wettbewerbsart", "Einzel"}, {"turnierform", "OT"}, {"startgruppe", gruppe}, {"startklasse", klasse}, {"turnierart", art}, {"datum", tag}, {"beginn", beginn}, {"flaeche", flaeche}, {"erwartete_paare", paare}};
}

QStringList saetze(const QJsonObject &o, const char *feld)
{
    QStringList l;
    for (const QJsonValue &x : o[QLatin1String(feld)].toArray())
        l << x["wo"].toString() + QStringLiteral(": ") + x["text"].toString() + QStringLiteral(" [") + x["fundstelle"].toString() + QLatin1Char(']');
    return l;
}

} // namespace

// `f` zeigt eine Veranstaltung, in der jeder Name und freie Text `zeichen` enthält.
void vorbereitungTest(Hauptfenster &f, const std::function<void(QWidget *, const char *)> &bild, const QString &zeichen, const std::function<void(bool, const QString &)> &sage)
{
    AssistentAnbindung &a = *f.assistent();
    Assistentwerkzeuge &w = a.werkzeuge();
    const auto stand = [&f] { return QJsonDocument(nachJson(f.veranstaltung())).toJson(QJsonDocument::Compact); };
    const QByteArray anfang = stand();
    QString fehler;

    // --- Rechte ---
    const QStringList lesend = {QStringLiteral("vorbereitung_regeln"), QStringLiteral("vorbereitung_stand"), QStringLiteral("vorbereitung_pruefen")},
                      schreibend = {QStringLiteral("vorbereitung_vorschlag_anlegen"), QStringLiteral("vorschlag_verwerfen")};
    const auto namen = [&w](const Assistentrechte &r) {
        QStringList l;
        for (const QJsonValue &x : w.liste(r))
            l << x["name"].toString();
        return l;
    };
    Assistentrechte r;
    r.an = true;
    bool zu = r.vorbereitung == Assistentstufe::Aus;
    for (const QString &x : lesend + schreibend.mid(0, 1))
        zu &= w.rufe(r, x, {}).unbekannt && !namen(r).contains(x);
    r.video = Assistentstufe::Aus;
    r.vorbereitung = Assistentstufe::Lesen;
    const bool nurLesen = namen(r) == lesend && w.rufe(r, schreibend.at(0), {}).unbekannt && w.rufe(r, schreibend.at(1), {}).unbekannt;
    r.vorbereitung = Assistentstufe::Aendern;
    const bool hoechstens = !r.erlaubt(Assistentbereich::Vorbereitung, Assistentstufe::Aendern);
    r.vorbereitung = Assistentstufe::Vorschlagen;
    sage(zu && nurLesen && hoechstens && namen(r) == lesend + schreibend, QStringLiteral("Vorbereitung: ab Werk aus, je Stufe die richtigen Werkzeuge, nie ändern"));
    {
        QSettings s;
        const QString k = QStringLiteral("assistent/vorbereitung");
        const QVariant vorher = s.value(k);
        s.remove(k);
        const bool aus = Assistentrechte::laden().vorbereitung == Assistentstufe::Aus;
        s.setValue(k, 3);
        sage(aus && Assistentrechte::laden().vorbereitung == Assistentstufe::Vorschlagen, QStringLiteral("Vorbereitung: ein Update schaltet nichts frei, „ändern“ gibt es auch über die Einstellungen nicht"));
        vorher.isValid() ? s.setValue(k, vorher) : s.remove(k);
    }

    QStringList verraten;
    const auto rufe = [&](const QString &name, const QJsonObject &e) {
        const auto x = w.rufe(r, name, e);
        if (QJsonDocument(x.ergebnis).toJson().contains(zeichen.toUtf8()))
            verraten << name + QLatin1Char(' ') + text(x).left(400);
        return x;
    };
    const QString anlegen = schreibend.at(0), verwerfen = schreibend.at(1), pruefen = lesend.at(2);

    // --- Regeln und Stand ---
    const QJsonObject regeln = json(rufe(lesend.at(0), {{"verband", "DTV"}, {"wettbewerbsart", "Einzel"}}))["DTV"].toObject();
    const QJsonArray weniger = regeln["weniger_taenze"].toArray();
    const auto eins = std::count_if(weniger.begin(), weniger.end(), [](const QJsonValue &x) { return x["startklasse"] == QStringLiteral("E") && x["anzahl_taenze"].toInt() == 1; });
    sage(regeln["startgruppen"].toArray().contains(QStringLiteral("Hauptgruppe")) && regeln["startklassen_je_gruppe"]["Kinder I"].toArray() == QJsonArray({"E", "D", "C", "BSW"})
             && weniger.size() == 4 && eins == 2 && !json(rufe(lesend.at(0), QJsonObject{}))[QStringLiteral("WDSF")].toObject()["wettbewerbsarten"].toArray().isEmpty(),
         QStringLiteral("Vorbereitung: Regelwerk nennt Startgruppen, Klassen je Gruppe und Tänze"));
    const QJsonObject da = json(rufe(lesend.at(1), {}));
    int fest = 0, frei = 0;
    for (const QJsonValue &x : da["turniere"].toArray())
        (x["zeitplan"].toString().contains(QStringLiteral("ausgelost")) ? fest : frei)++;
    sage(da["turniere"].toArray().size() == static_cast<qsizetype>(f.veranstaltung().turniere.size()) && fest > 0, QStringLiteral("Vorbereitung: Stand nennt %1 Turniere, %2 davon unberührbar").arg(fest + frei).arg(fest));

    // --- Beispielausschreibung ---
    const QString tag = QString::fromStdString(f.veranstaltung().datumVon);
    const QJsonArray flaechen{QJsonObject{{"kuerzel", "Saal 1"}, {"belag", "Parkett"}, {"laenge", 14}, {"breite", 12}, {"max_paare", 8}}, QJsonObject{{"kuerzel", "Saal 2"}}};
    const QJsonArray turniere{turnier("t1", "Senioren II", "D", "Standard", tag, "11:00", 14, "Saal 1"), turnier("t2", "Hauptgruppe II", "B", "Latein", tag, "14:00", 9, "Saal 1"),
                              turnier("t3", "Junioren I", "C", "Latein", tag, "11:30", 7, "Saal 2")};
    const QJsonArray plan{QJsonObject{{"tag", tag}, {"flaeche", "Saal 1"}, {"beginn", "10:30"},
                                      {"eintraege", QJsonArray{QJsonObject{{"block", "Eintanzen"}, {"minuten", 30}}, QJsonObject{{"turnier", "t1"}}, QJsonObject{{"block", "Mittagspause"}, {"minuten", 45}}, QJsonObject{{"turnier", "t2"}}}}},
                          QJsonObject{{"tag", tag}, {"flaeche", "Saal 2"}, {"beginn", "11:30"}, {"eintraege", QJsonArray{QJsonObject{{"turnier", "t3"}}}}}};
    const QJsonObject gutes{{"name", "Turniertag"}, {"notiz", "Aus der Ausschreibung"}, {"flaechen", flaechen}, {"turniere", turniere}, {"zeitplan", plan}, {"offene_fragen", QJsonArray{"Gibt es eine Siegerehrung für alle?"}}};
    const auto angelegt = rufe(anlegen, gutes);
    const QJsonObject o = json(angelegt);
    const QString k = o["vorschlag"].toString();
    const auto finde = [&]() -> const Vorbereitungsvorschlag * { return a.vorschlaege().findeVorbereitung(k); };
    sage(gut(angelegt) && finde() && angelegt.geaendert == k && o["neue_turniere"].toInt() == 3 && o["neue_flaechen"].toInt() == 2 && o["zeitplan"].toArray().size() == 2 && !o.contains(QLatin1String("verstoesse")),
         QStringLiteral("Vorbereitung: Beispielausschreibung ergibt einen vollständigen Vorschlag %1").arg(gut(angelegt) ? saetze(o, "verstoesse").join(QLatin1Char('|')) : text(angelegt)));
    const QJsonArray saal1 = o["zeitplan"][0]["eintraege"].toArray();
    sage(saal1.size() == 4 && saal1[1]["von"].toString() == QLatin1String("11:00") && saal1[3]["von"].toString() >= QLatin1String("14:00") && saal1[1]["runden"].toString().contains(QStringLiteral("Siegerehrung")),
         QStringLiteral("Vorbereitung: Uhrzeiten aus demselben Zeitplan wie in der Oberfläche"));
    sage(stand() == anfang, QStringLiteral("Vorbereitung: ein Vorschlag ändert die Veranstaltung nicht"));
    const auto nachgerechnet = rufe(pruefen, {{"vorschlag", k}});
    const QJsonObject nachgelesen = json(nachgerechnet);
    sage(nachgelesen["inhalt"]["turniere"].toArray() == turniere && nachgelesen["zeitplan"] == o["zeitplan"], QStringLiteral("Vorbereitung: Prüfen rechnet nach und nennt den Inhalt %1").arg(gut(nachgerechnet) ? QString() : text(nachgerechnet).left(1500)));

    // --- Verstöße und Unklares benennen ---
    {
        QJsonObject kind = turnier("k", "Kinder I", "A", "Standard", tag, "20:30", 12, "vorhanden-1"), tanz = turnier("d", "Hauptgruppe", "D", "Standard", tag, "10:00", 12, "vorhanden-1"),
                    offen{{"kennung", "u"}, {"wettbewerbsart", "Einzel"}, {"turnierform", "OT"}, {"startgruppe", "Hauptgruppe"}, {"turnierart", "Latein"}, {"datum", "2031-01-01"}};
        tanz["taenze"] = QJsonArray{"Langsamer Walzer", "Tango", "Wiener Walzer", "Quickstep"};
        QJsonObject spaet = turnier("w", "Junior II", "", "Standard", tag, "22:45", 12, "vorhanden-1");
        spaet["turnierform"] = "WDSF Open";
        spaet.remove(QStringLiteral("startklasse"));
        const QJsonObject x{{"name", "Mit Fehlern"}, {"turniere", QJsonArray{spaet, kind, tanz, offen, turnier("d2", "Hauptgruppe", "D", "Standard", tag, "10:00", 12, "vorhanden-1")}},
                            {"zeitplan", QJsonArray{QJsonObject{{"tag", tag}, {"flaeche", "vorhanden-1"}, {"beginn", "20:30"}, {"eintraege", QJsonArray{QJsonObject{{"turnier", "k"}}, QJsonObject{{"turnier", "w"}}}}}}}};
        const auto e = rufe(anlegen, x);
        const QString verstoss = saetze(json(e), "verstoesse").join(QLatin1Char('\n')), unklar = saetze(json(e), "unklar").join(QLatin1Char('\n'));
        sage(verstoss.contains(QStringLiteral("F I 2.1")) && verstoss.contains(QStringLiteral("F I 3.2")) && verstoss.contains(QStringLiteral("erlaubt ist bis")), QStringLiteral("Vorbereitung: Verstöße mit Fundstelle: Klasse, Tänze, Uhrzeit für Junioren\n%1").arg(verstoss));
        sage(unklar.contains(QStringLiteral("Startklasse fehlt")) && unklar.contains(QStringLiteral("außerhalb der Veranstaltung")) && unklar.contains(QStringLiteral("u: Der Beginn fehlt")) && unklar.contains(QStringLiteral("zweimal"))
                 && unklar.contains(QStringLiteral("Zahl der Paare")) && unklar.contains(QStringLiteral("nicht im Zeitplan")),
             QStringLiteral("Vorbereitung: Unklares wird genannt, nicht geraten\n%1").arg(unklar));
        rufe(verwerfen, {{"vorschlag", json(e)["vorschlag"]}});

        // Ein vorhandenes, nicht eingeplantes Turnier auf derselben Fläche fällt auf, ohne seinen Titel zu verraten.
        const auto alt = std::find_if(f.veranstaltung().turniere.begin(), f.veranstaltung().turniere.end(),
                                      [&](const Turnier &t) { return t.datum == tag.toStdString() && t.flaecheId && t.uhrzeit.size() == 5 && t.uhrzeit < "20:00"; });
        if (alt == f.veranstaltung().turniere.end()) {
            sage(false, QStringLiteral("Vorbereitung: Testbestand ohne Turnier mit Fläche und Beginn"));
        } else {
            const QString fl = QStringLiteral("vorhanden-%1").arg(alt->flaecheId), beginn = QString::fromStdString(alt->uhrzeit);
            const auto g = rufe(anlegen, {{"name", "Überschneidung"}, {"turniere", QJsonArray{turnier("n", "Senioren I", "B", "Standard", tag, alt->uhrzeit.c_str(), 12, qPrintable(fl))}},
                                          {"zeitplan", QJsonArray{QJsonObject{{"tag", tag}, {"flaeche", fl}, {"beginn", beginn}, {"eintraege", QJsonArray{QJsonObject{{"turnier", "n"}}}}}}}});
            const QString gu = saetze(json(g), "unklar").join(QLatin1Char('\n'));
            sage(gut(g) && gu.contains(QStringLiteral("vorhanden-%1: Dieses vorhandene Turnier beginnt um %2").arg(alt->id).arg(beginn)), QStringLiteral("Vorbereitung: Überschneidung mit einem vorhandenen Turnier\n%1").arg(gut(g) ? gu : text(g)));
            rufe(verwerfen, {{"vorschlag", json(g)["vorschlag"]}});
        }

        // Klasse E: ein Tanz ist richtig, keiner und alle sind unklar, zwei Tänze am selben Tag keine Dopplung.
        QJsonObject tango = turnier("e1", "Hauptgruppe", "E", "Standard", tag, "09:00", 8, "vorhanden-1"), walzer = turnier("e2", "Hauptgruppe", "E", "Standard", tag, "09:30", 8, "vorhanden-1"),
                    ohne = turnier("e3", "Hauptgruppe II", "E", "Standard", tag, "10:00", 8, "vorhanden-1");
        tango["taenze"] = QJsonArray{"Tango"};
        walzer["taenze"] = QJsonArray{"Langsamer Walzer"};
        const auto g = rufe(anlegen, {{"name", "Klasse E"}, {"turniere", QJsonArray{tango, walzer, ohne}}});
        const QString ev = saetze(json(g), "verstoesse").join(QLatin1Char('\n')), eu = saetze(json(g), "unklar").join(QLatin1Char('\n'));
        sage(gut(g) && ev.isEmpty() && eu.count(QStringLiteral("einzelner Tanz")) == 1 && eu.contains(QStringLiteral("e3: In der Klasse E")) && !eu.contains(QStringLiteral("zweimal")),
             QStringLiteral("Vorbereitung: Klasse E mit einem Tanz ist kein Verstoß\n%1\n%2").arg(ev, eu));
        rufe(verwerfen, {{"vorschlag", json(g)["vorschlag"]}});
    }

    // --- Falsche Eingaben: abgelehnt mit Grund, nichts angelegt ---
    int falsch = 0, abgelehnt = 0;
    const qsizetype vorher = a.vorschlaege().vorbereitungen().size();
    const auto falschRufe = [&](const QString &name, const QJsonObject &e) {
        ++falsch;
        const auto x = rufe(name, e);
        const bool ok = !x.unbekannt && x.ergebnis["isError"].toBool() && text(x).size() > 10;
        abgelehnt += ok;
        if (!ok)
            sage(false, QStringLiteral("%1 nimmt falsche Eingabe %2").arg(name, QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Compact)).left(600)));
    };
    const auto mitTurnier = [&](const QJsonObject &anders) {
        QJsonObject t = turniere.at(0).toObject();
        t.remove(QStringLiteral("flaeche"));
        for (auto it = anders.constBegin(); it != anders.constEnd(); ++it)
            it.value().isNull() ? t.remove(it.key()) : void(t[it.key()] = it.value());
        return QJsonObject{{"name", "x"}, {"turniere", QJsonArray{t}}};
    };
    const auto mitPlan = [&](const QJsonObject &tagplan) { QJsonObject x = gutes; x["zeitplan"] = QJsonArray{tagplan}; return x; };
    const auto eintrag = [&](const QJsonObject &e) { return mitPlan({{"tag", tag}, {"flaeche", "Saal 1"}, {"eintraege", QJsonArray{e}}}); };
    falschRufe(lesend.at(0), {{"verband", "XY"}});
    falschRufe(lesend.at(0), {{"fassung", 2027}});
    falschRufe(lesend.at(1), {{"alles", true}});
    falschRufe(pruefen, {});
    falschRufe(pruefen, {{"vorschlag", "v999"}});
    falschRufe(pruefen, {{"vorschlag", 3}});
    falschRufe(verwerfen, {{"vorschlag", "v999"}});
    falschRufe(anlegen, {});
    falschRufe(anlegen, {{"name", "leer"}});
    falschRufe(anlegen, {{"name", "\u202E"}, {"turniere", turniere}});
    falschRufe(anlegen, {{"name", "x"}, {"turniere", "alle"}});
    falschRufe(anlegen, {{"name", "x"}, {"meldungen", QJsonArray{}}});
    falschRufe(anlegen, {{"name", "x"}, {"ersetzt", "v999"}, {"turniere", turniere}});
    for (const char *feld : {"meldungen", "wertungsrichter", "runden", "turnierNummer", "ausEsv", "ablauf", "startgeld", "id"})
        falschRufe(anlegen, mitTurnier({{QLatin1String(feld), 1}}));
    for (const char *feld : {"kennung", "wettbewerbsart", "turnierform", "startgruppe", "turnierart", "datum"})
        falschRufe(anlegen, mitTurnier({{QLatin1String(feld), QJsonValue()}}));
    for (const char *feld : {"wettbewerbsart", "turnierform", "startgruppe", "startklasse", "turnierart"})
        falschRufe(anlegen, mitTurnier({{QLatin1String(feld), "Quatsch"}}));
    for (const QJsonObject &x : {QJsonObject{{"datum", "14.03.2027"}}, QJsonObject{{"datum", "2027-02-30"}}, QJsonObject{{"beginn", "25:00"}}, QJsonObject{{"beginn", "9 Uhr"}}, QJsonObject{{"erwartete_paare", 1}},
                                 QJsonObject{{"erwartete_paare", 7.5}}, QJsonObject{{"flaeche", "Saal 9"}}, QJsonObject{{"flaeche", "vorhanden-999"}}, QJsonObject{{"kennung", "vorhanden-1"}}, QJsonObject{{"kennung", "a b"}},
                                 QJsonObject{{"taenze", QJsonArray{"Samba"}}}, QJsonObject{{"taenze", QJsonArray{"Tango", "Tango"}}}, QJsonObject{{"taenze", QJsonArray{}}}, QJsonObject{{"zulassung", "WDSF Open"}}})
        falschRufe(anlegen, mitTurnier(x));
    falschRufe(anlegen, {{"name", "x"}, {"turniere", QJsonArray{turniere.at(0), turniere.at(0)}}, {"flaechen", flaechen}});
    falschRufe(anlegen, {{"name", "x"}, {"flaechen", QJsonArray{flaechen.at(0), flaechen.at(0)}}});
    falschRufe(anlegen, {{"name", "x"}, {"flaechen", QJsonArray{QJsonObject{{"kuerzel", "A"}, {"laenge", 10}}}}});
    falschRufe(anlegen, eintrag({}));
    falschRufe(anlegen, eintrag({{"turnier", "t9"}}));
    falschRufe(anlegen, eintrag({{"turnier", "t3"}})); // steht auf Saal 2
    falschRufe(anlegen, eintrag({{"turnier", "t1"}, {"block", "Pause"}}));
    falschRufe(anlegen, eintrag({{"turnier", "t1"}, {"minuten", 5}}));
    falschRufe(anlegen, eintrag({{"block", "Pause"}}));
    falschRufe(anlegen, eintrag({{"block", "Pause"}, {"minuten", 5}, {"nicht_vor", "24:10"}}));
    falschRufe(anlegen, mitPlan({{"tag", tag}, {"flaeche", "Saal 1"}, {"eintraege", QJsonArray{QJsonObject{{"turnier", "t1"}}, QJsonObject{{"turnier", "t1"}}}}}));
    falschRufe(anlegen, mitPlan({{"tag", "2031-01-01"}, {"flaeche", "Saal 1"}, {"eintraege", QJsonArray{QJsonObject{{"turnier", "t1"}}}}}));
    falschRufe(anlegen, mitPlan({{"tag", tag}, {"flaeche", "Saal 1"}, {"eintraege", QJsonArray{}}}));
    const auto beruehrt = std::find_if(f.veranstaltung().turniere.begin(), f.veranstaltung().turniere.end(), unberuehrbar);
    if (beruehrt == f.veranstaltung().turniere.end())
        return sage(false, QStringLiteral("Probe hat ein begonnenes Turnier"));
    const int beruehrtesTurnier = beruehrt->id;
    const QString begonnen = QStringLiteral("vorhanden-%1").arg(beruehrtesTurnier);
    {
        const auto x = rufe(anlegen, eintrag({{"turnier", begonnen}}));
        sage(x.ergebnis["isError"].toBool() && text(x).contains(begonnen) && text(x).contains(QStringLiteral("ausgelost")), QStringLiteral("Vorbereitung: ein begonnenes Turnier bleibt unberührt"));
    }
    sage(falsch == abgelehnt && a.vorschlaege().vorbereitungen().size() == vorher && stand() == anfang, QStringLiteral("Vorbereitung: %1 falsche Eingaben abgelehnt, nichts angelegt").arg(falsch));

    // --- Ersetzen, fremder Bereich ---
    {
        QJsonObject x = gutes;
        x["name"] = "Turniertag, berichtigt";
        x["ersetzt"] = k;
        const bool ersetzt = json(rufe(anlegen, x))["vorschlag"].toString() == k && finde()->name == QStringLiteral("Turniertag, berichtigt") && a.vorschlaege().vorbereitungen().size() == vorher;
        Assistentrechte nurVideo;
        nurVideo.an = true;
        const bool fremd = w.rufe(nurVideo, verwerfen, {{"vorschlag", k}}).ergebnis["isError"].toBool() && finde();
        Videovorschlag vv;
        a.vorschlaege().legeAn(vv, nullptr);
        const bool andersrum = rufe(verwerfen, {{"vorschlag", vv.kennung}}).ergebnis["isError"].toBool() && a.vorschlaege().finde(vv.kennung);
        a.vorschlaege().entferne(vv.kennung);
        sage(ersetzt && fremd && andersrum, QStringLiteral("Vorbereitung: ersetzen behält die Kennung; verwerfen nur im freigegebenen Bereich"));
    }

    // --- Feste Sperre ---
    {
        Veranstaltung jetztV = f.veranstaltung(); // mit einem Plan, damit auch der gehalten wird
        for (const Turnier &t : f.veranstaltung().turniere)
            planeTurnierEin(jetztV, t.id, "2027-01-02", t.flaecheId);
        const Vorbereitungsprobe p = pruefeVorbereitung(jetztV, finde()->inhalt, "2027-01-01T10:00:00");
        const QJsonObject neu = nachJson(p.danach);
        sage(p.fehler.isEmpty() && gesperrteVorbereitung(jetztV, p.danach).isEmpty(), QStringLiteral("Vorbereitung: die Sperre lässt einen gültigen Vorschlag durch %1").arg(gesperrteVorbereitung(jetztV, p.danach)));
        int felder = 0, gehalten = 0;
        QStringList durch;
        const std::function<void(const QJsonValue &, const QString &, const std::function<void(QJsonValue)> &)> gehe = [&](const QJsonValue &x, const QString &pfad, const std::function<void(QJsonValue)> &setze) {
            if (x.isObject()) {
                const QJsonObject q = x.toObject();
                for (auto it = q.constBegin(); it != q.constEnd(); ++it)
                    if (pfad.size() || it.key() != QLatin1String("assistentProtokoll"))
                        gehe(it.value(), pfad + QLatin1Char('/') + it.key(), [&, key = it.key()](QJsonValue n) { QJsonObject c = q; c[key] = n; setze(c); });
            } else if (x.isArray()) {
                const QJsonArray q = x.toArray();
                if (!q.isEmpty())
                    gehe(q.at(0), pfad + QStringLiteral("/0"), [&](QJsonValue n) { QJsonArray c = q; c[0] = n; setze(c); });
            } else {
                setze(x.isBool() ? QJsonValue(!x.toBool()) : x.isDouble() ? QJsonValue(x.toDouble() + 1) : QJsonValue(x.toString() + QLatin1Char('1')));
            }
        };
        // Verändert wird der Stand mit dem Vorschlag: Vorhandenes steht vorn und darf sich nie bewegen.
        QStringList offen;
        const auto pfadVon = [&neu](const QJsonObject &c) {
            for (const QString &x : neu.keys())
                if (c[x] != neu[x])
                    return x + QLatin1Char(' ') + QString::fromUtf8(QJsonDocument(QJsonArray{c[x]}).toJson(QJsonDocument::Compact)).left(160);
            return QString();
        };
        gehe(neu, {}, [&](const QJsonValue &c) {
            Veranstaltung x;
            if (!ausJson(c.toObject(), x) || nachJson(x) == neu)
                return;
            ++felder;
            const bool haelt = !gesperrteVorbereitung(jetztV, x).isEmpty();
            gehalten += haelt;
            if (!haelt)
                offen << pfadVon(c.toObject());
        });
        sage(felder > 100 && felder == gehalten, QStringLiteral("Vorbereitung: Sperre hält %1 von %2 Feldern des Vorhandenen %3").arg(gehalten).arg(felder).arg(offen.join(QStringLiteral("\n    "))));
        // Am neuen Turnier: nichts, was nicht in einer Ausschreibung steht.
        int verboten = 0, verbotenGehalten = 0;
        const auto probiere = [&](const std::function<void(Veranstaltung &)> &tu) {
            Veranstaltung x = p.danach;
            tu(x);
            ++verboten;
            const bool haelt = !gesperrteVorbereitung(jetztV, x).isEmpty();
            verbotenGehalten += haelt;
            if (!haelt)
                durch << QString::number(verboten);
        };
        probiere([](Veranstaltung &x) { x.turniere.back().meldungen.push_back({}); });
        probiere([](Veranstaltung &x) { x.turniere.back().wertungsrichterIds = {1}; });
        probiere([](Veranstaltung &x) { x.turniere.back().runden.push_back({}); });
        probiere([](Veranstaltung &x) { x.turniere.back().turnierNummer = "12345"; });
        probiere([](Veranstaltung &x) { x.turniere.back().ausEsv = true; });
        probiere([](Veranstaltung &x) { x.turniere.back().rollen.turnierleiterId = 1; });
        probiere([](Veranstaltung &x) { x.turniere.back().ablauf.zustand = Ablaufzustand::Laeuft; });
        probiere([](Veranstaltung &x) { x.turniere.back().ablauf.vermerke.clear(); });
        probiere([](Veranstaltung &x) { x.turniere.back().ablauf.vermerke.front().art = "Chairperson"; });
        probiere([](Veranstaltung &x) { x.turniere.back().startgeld = 500; });
        probiere([](Veranstaltung &x) { x.turniere.back().kombination.mitTurnierIds = {1}; });
        probiere([](Veranstaltung &x) { std::swap(x.turniere.front(), x.turniere.back()); });
        probiere([](Veranstaltung &x) { x.turniere.erase(x.turniere.begin()); });
        probiere([](Veranstaltung &x) { x.flaechen.erase(x.flaechen.begin()); });
        probiere([](Veranstaltung &x) { x.starter.clear(); });
        probiere([](Veranstaltung &x) { x.zeitplan.vorgaben.zuschlagVorstellung += 1; });
        probiere([](Veranstaltung &x) { x.zeitplan.tage.back().positionen.back().ist.start = "2027-01-01T10:00:00"; });
        probiere([](Veranstaltung &x) { x.zeitplan.tage.back().positionen.back().veroeffentlicht = "10:00"; });
        probiere([id = beruehrtesTurnier](Veranstaltung &x) { x.zeitplan.tage.back().positionen.back().turnierId = id; });
        probiere([](Veranstaltung &x) { x.zeitplan.veroeffentlichtUm = "2027-01-01T10:00:00"; });
        sage(verboten == verbotenGehalten, QStringLiteral("Vorbereitung: Sperre hält %1 von %2 Eingriffen am Neuen %3").arg(verbotenGehalten).arg(verboten).arg(durch.join(QLatin1Char(','))));
    }

    // --- Dialog, Übernehmen, Rückgängig ---
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); // das eben geschlossene Fenster des Tests davor
    a.zeigeVorschlaege(k);
    VorschlagDialog *d = a.vorschlagfenster();
    sage(d, QStringLiteral("Vorbereitung: Fenster der Vorschläge geht auf"));
    if (!d)
        return;
    QApplication::processEvents();
    auto *seite = d->findChild<QLabel *>(QStringLiteral("vorbereitungsseite"));
    sage(seite && seite->text().contains(QStringLiteral("Saal 1")) && seite->text().contains(QStringLiteral("Siegerehrung für alle")) && seite->text().contains(QStringLiteral("Mittagspause")), QStringLiteral("Vorbereitung: der Dialog zeigt alles, was übernommen würde"));
    bild(d, "assistent-vorbereitung");
    const std::size_t turniereVorher = f.veranstaltung().turniere.size();
    // Beantwortet Rückfragen und Meldungen; `beiFrage` läuft, während die erste offen ist.
    QStringList fragen;
    std::function<void()> beiFrage;
    QTimer antworter;
    QObject::connect(&antworter, &QTimer::timeout, d, [&] {
        auto *b = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!b)
            return;
        fragen << b->text() + b->informativeText();
        if (const auto tu = std::exchange(beiFrage, {}))
            tu();
        for (QAbstractButton *x : b->buttons())
            if (b->buttonRole(x) != QMessageBox::RejectRole || b->buttons().size() == 1)
                return x->click();
    });
    antworter.start(50);
    auto *nimm = d->findChild<QPushButton *>(QStringLiteral("vorschlagUebernehmen"));
    {
        // Der Assistent tauscht den Vorschlag aus, während die Rückfrage offen ist.
        const QByteArray davor = stand();
        const auto tausche = [&] {
            QJsonObject x = gutes;
            x["ersetzt"] = k;
            x["notiz"] = "ausgetauscht";
            rufe(anlegen, x);
            d->aktualisiere(k); // wie nach jedem Aufruf über den Sockel
        };
        beiFrage = tausche;
        nimm->click();
        const bool getauscht = finde()->notiz == QStringLiteral("ausgetauscht") && finde()->stand == Vorbereitungsvorschlag::Stand::Offen;
        const bool gesagt = fragen.size() == 2 && fragen.at(0).contains(QStringLiteral("ESV")) && fragen.at(1).contains(QStringLiteral("gerade geändert"));
        const QString alles = fragen.join(QStringLiteral(" || "));
        fragen.clear();
        nimm->click(); // gleich darauf: noch immer nicht gesehen
        sage(getauscht && gesagt && fragen.size() == 1 && stand() == davor, QStringLiteral("Vorbereitung: was der Mensch nicht gesehen hat, wird nicht übernommen %1").arg(alles));
        QEventLoop l;
        QTimer::singleShot(1100, &l, &QEventLoop::quit);
        l.exec();
        fragen.clear();
    }
    nimm->click();
    QApplication::processEvents();
    const Veranstaltung &v = f.veranstaltung();
    const Turnier neues = v.turniere.back();
    sage(v.turniere.size() == turniereVorher + 3 && finde()->stand == Vorbereitungsvorschlag::Stand::Uebernommen && v.assistentProtokoll.back().bereich == "Vorbereitung" && neues.ablauf.vermerke.size() == 1
             && neues.ablauf.vermerke[0].art == "Assistent" && neues.turnierNummer.empty() && !neues.ausEsv && neues.meldungen.empty() && !berechneZeitplan(v).zeiten.empty(),
         QStringLiteral("Vorbereitung: Übernehmen legt alles an, von Hand angelegt und mit Vermerk"));
    bild(d, "assistent-vorbereitung-uebernommen");
    {
        QJsonObject jetztJ = nachJson(v), altJ = QJsonDocument::fromJson(anfang).object();
        QJsonArray t = jetztJ["turniere"].toArray();
        for (int i = 0; i < 3; ++i)
            t.removeLast();
        sage(t == altJ["turniere"].toArray(), QStringLiteral("Vorbereitung: vorhandene Turniere Byte für Byte gleich"));
        Veranstaltung rund;
        sage(ausJson(jetztJ, rund) && nachJson(rund) == jetztJ, QStringLiteral("Vorbereitung: übersteht Speichern und Laden"));
        // Der Vermerk steht im Turnierbericht, nicht in der ESV-Datei.
        Veranstaltung e = v;
        const auto stelle = std::find_if(e.turniere.begin(), e.turniere.end(), unberuehrbar);
        const int nr = static_cast<int>(stelle - e.turniere.begin());
        const QByteArray ohne = esv::erzeugeErgebnis(e, nr).daten;
        vermerkeAssistent(*stelle, "2027-01-01T10:00:00");
        const QByteArray mit = esv::erzeugeErgebnis(e, nr).daten;
        sage(ohne.size() > 100 && ohne == mit, QStringLiteral("Vorbereitung: der Vermerk „Assistent“ kommt nicht in die ESV-Datei"));
    }
    sage(rufe(pruefen, {{"vorschlag", k}}).ergebnis["isError"].toBool() && rufe(verwerfen, {{"vorschlag", k}}).ergebnis["isError"].toBool(), QStringLiteral("Vorbereitung: Übernommenes kann der Assistent weder ändern noch löschen"));
    {
        const Vorbereitungsvorschlag x = *finde();
        const auto haelt = [&](const std::function<void(Veranstaltung &)> &tu) {
            Veranstaltung y = v;
            tu(y);
            const QJsonObject davor = nachJson(y);
            QString grund;
            return !nimmVorbereitungZurueck(y, x, &grund) && !grund.isEmpty() && nachJson(y) == davor;
        };
        const int fl = x.zugang["flaechen"][0]["id"].toInt(), t = x.zugang["turniere"][0]["id"].toInt();
        sage(haelt([](Veranstaltung &y) { y.turniere.back().titel = "Umbenannt"; }) && haelt([](Veranstaltung &y) { y.turniere.back().meldungen.push_back({}); }) && haelt([](Veranstaltung &y) { y.turniere.pop_back(); })
                 && haelt([](Veranstaltung &y) { y.zeitplan.tage.back().positionen.back().dauer = 600; }) && haelt([&](Veranstaltung &y) { y.turniere.front().flaecheId = fl; })
                 && haelt([&](Veranstaltung &y) { y.turniere.front().kombination.mitTurnierIds = {t}; }) && haelt([](Veranstaltung &y) { y.flaechen.back().belag = "Laminat"; }),
             QStringLiteral("Vorbereitung: Rückgängig nur, solange niemand daran gearbeitet hat"));
        // Eine veränderte Vorschlagsdatei löscht über „Rückgängig“ kein fremdes Turnier.
        Vorbereitungsvorschlag gefaelscht = x;
        int geschuetzt = 0;
        const QJsonArray da = nachJson(v)["turniere"].toArray();
        for (qsizetype i = 0; i < da.size() - 3; ++i) {
            gefaelscht.zugang = {{"turniere", QJsonArray{da.at(i)}}};
            Veranstaltung y = v;
            geschuetzt += !nimmVorbereitungZurueck(y, gefaelscht, &fehler) && nachJson(y) == nachJson(v);
        }
        sage(geschuetzt == da.size() - 3 && geschuetzt > 0, QStringLiteral("Vorbereitung: Rückgängig löscht nur, was aus einem Vorschlag stammt"));
    }
    d->findChild<QPushButton *>(QStringLiteral("vorschlagRueckgaengig"))->click();
    QApplication::processEvents();
    {
        QJsonObject x = nachJson(v), y = QJsonDocument::fromJson(anfang).object();
        for (QJsonObject *q : {&x, &y})
            q->remove(QStringLiteral("assistentProtokoll"));
        sage(x == y && finde()->stand == Vorbereitungsvorschlag::Stand::Offen && v.assistentProtokoll.back().aktion == "zurückgenommen", QStringLiteral("Vorbereitung: Rückgängig stellt den Stand davor Byte für Byte her"));
    }
    antworter.stop();
    // Ein eingetragener Beginn an einem leeren Plantag bleibt, beim Übernehmen und beim Rückgängig.
    {
        bool ok = true;
        for (const char *beginn : {"08:30", ""}) {
            Veranstaltung y = v;
            y.zeitplan.tage.push_back({tag.toStdString(), y.flaechen.front().id, beginn, {}});
            Vorbereitungsvorschlag x = *finde();
            x.inhalt = {{"zeitplan", QJsonArray{QJsonObject{{"tag", tag}, {"flaeche", QStringLiteral("vorhanden-%1").arg(y.flaechen.front().id)}, {"beginn", "10:00"},
                                                            {"eintraege", QJsonArray{QJsonObject{{"block", "Pause"}, {"minuten", 45}}, QJsonObject{{"block", "Show"}, {"minuten", 10}}}}}}}};
            const Vorbereitungsprobe p = pruefeVorbereitung(y, x.inhalt, {});
            ok &= p.tage.size() == 1 && p.tage.at(0).zeilen.size() == 2; // „Pause“ gehört zu keinem Turnier und ist zu sehen
            const QJsonObject davor = nachJson(y)["zeitplan"].toObject();
            ok &= uebernimmVorbereitung(y, x, &fehler) && y.zeitplan.tage.back().beginn == (*beginn ? beginn : "10:00");
            ok &= nimmVorbereitungZurueck(y, x, &fehler) && nachJson(y)["zeitplan"].toObject() == davor;
        }
        sage(ok, QStringLiteral("Vorbereitung: ein leerer Plantag behält seinen Beginn %1").arg(fehler));
    }
    // Aus Zeiten und Hinweisen lässt sich weder die Zahl weniger Paare noch ein Doppeleinsatz ablesen.
    {
        Veranstaltung y = v;
        y.zeitplan = {};
        Turnier a1, b1;
        for (Turnier *t : {&a1, &b1}) {
            t->id = t == &a1 ? 9001 : 9002;
            t->wettbewerbsart = "Einzel";
            t->turnierform = "OT";
            t->startgruppe = "Hauptgruppe";
            t->startklasse = "B";
            t->turnierart = "Standard";
            t->taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
            t->datum = tag.toStdString();
            t->wertungsrichterIds = {1};
        }
        const QJsonObject inhalt{{"flaechen", QJsonArray{QJsonObject{{"kuerzel", "X"}, {"max_paare", 1}}, QJsonObject{{"kuerzel", "Y"}, {"max_paare", 1}}}},
                                 {"zeitplan", QJsonArray{QJsonObject{{"tag", tag}, {"flaeche", "X"}, {"beginn", "10:00"}, {"eintraege", QJsonArray{QJsonObject{{"turnier", "vorhanden-9001"}}}}},
                                                         QJsonObject{{"tag", tag}, {"flaeche", "Y"}, {"beginn", "10:00"}, {"eintraege", QJsonArray{QJsonObject{{"turnier", "vorhanden-9002"}}}}}}}};
        QSet<QByteArray> antworten, stande, echte;
        for (int n = 2; n <= 5; ++n)
            for (const bool gemeinsam : {false, true}) {
                a1.meldungen.clear();
                b1.meldungen.clear();
                for (int i = 1; i <= n; ++i) {
                    Meldung m;
                    m.startnummer = i;
                    m.starterId = i;
                    a1.meldungen.push_back(m);
                    m.starterId = gemeinsam ? i : 100 + i;
                    b1.meldungen.push_back(m);
                }
                Veranstaltung z = y;
                z.turniere.push_back(a1);
                z.turniere.push_back(b1);
                const Vorbereitungsprobe p = pruefeVorbereitung(ohnePersonen(z), inhalt, {});
                antworten << QJsonDocument(vorbereitungErgebnis(p)).toJson() + p.fehlerAssistent.join(QLatin1Char('\n')).toUtf8();
                echte << QJsonDocument(vorbereitungErgebnis(pruefeVorbereitung(z, inhalt, {}))).toJson();
                for (Turnier &t : z.turniere)
                    if (t.id > 9000)
                        planeTurnierEin(z, t.id, tag.toStdString(), z.flaechen.front().id);
                stande << QJsonDocument(vorbereitungStand(z)).toJson();
            }
        Veranstaltung z = y;
        a1.meldungen.clear();
        z.turniere.push_back(a1);
        const QByteArray keine = QJsonDocument(vorbereitungStand(z)).toJson();
        z.turniere.back().meldungen.resize(1);
        sage(antworten.size() == 1 && stande.size() == 1 && echte.size() > 1 && QJsonDocument(vorbereitungStand(z)).toJson() == keine,
             QStringLiteral("Vorbereitung: Zeiten und Hinweise verraten keine kleine Paarzahl und keinen Doppeleinsatz (%1, %2, ohne Schutz %3)").arg(antworten.size()).arg(stande.size()).arg(echte.size()));
    }
    // Der Titel widerspricht der Klasse; zu viele Einträge.
    {
        QJsonObject t = turniere.at(1).toObject();
        t.remove(QStringLiteral("flaeche"));
        const auto widerspricht = [&](const char *titel) {
            t["titel"] = titel;
            const Vorbereitungsprobe p = pruefeVorbereitung(v, {{"turniere", QJsonArray{t}}}, {});
            return std::any_of(p.befunde.cbegin(), p.befunde.cend(), [](const Vorbereitungsbefund &b) { return b.text.contains(QStringLiteral("eigene Titel")); });
        };
        sage(widerspricht("Pokal Hauptgruppe II A Latein") && widerspricht("Hauptgruppe B Latein") && !widerspricht("Hauptgruppe II B Latein") && !widerspricht("Goldener Stern"), QStringLiteral("Vorbereitung: ein Titel mit falscher Klasse fällt auf"));
        QJsonArray viele;
        for (int i = 0; i < 100; ++i)
            viele.append(QJsonObject{{"block", "x"}, {"minuten", 1}});
        QJsonArray tage;
        for (const char *t2 : {"2027-01-01", "2027-01-02", "2027-01-03"})
            tage.append(QJsonObject{{"tag", t2}, {"eintraege", viele}});
        QElapsedTimer uhr;
        uhr.start();
        const bool zuViel = !pruefeVorbereitung(v, {{"zeitplan", tage}}, {}).fehler.isEmpty();
        tage.removeLast();
        const bool geht = pruefeVorbereitung(v, {{"zeitplan", tage}}, {}).fehler.isEmpty();
        sage(zuViel && geht && uhr.elapsed() < 1000, QStringLiteral("Vorbereitung: höchstens 200 Einträge, gerechnet in %1 ms").arg(uhr.elapsed()));
    }
    // Verändert sich die Veranstaltung nach dem Vorschlag, wird nichts halb übernommen.
    {
        Veranstaltung y = v;
        Vorbereitungsvorschlag x = *finde();
        QJsonArray t = turniere;
        QJsonObject eins = t.at(0).toObject();
        eins["flaeche"] = QStringLiteral("vorhanden-%1").arg(y.flaechen.back().id);
        x.inhalt = {{"turniere", QJsonArray{eins}}};
        const bool vorherOk = pruefeVorbereitung(y, x.inhalt, {}).fehler.isEmpty();
        y.flaechen.pop_back();
        const QJsonObject davor = nachJson(y);
        const bool weg = !uebernimmVorbereitung(y, x, &fehler) && nachJson(y) == davor && !fehler.isEmpty();
        x.inhalt = {{"turniere", QJsonArray{QJsonObject{{"kennung", "t"}, {"runden", 1}}}}};
        sage(vorherOk && weg && !uebernimmVorbereitung(y, x, &fehler) && nachJson(y) == davor, QStringLiteral("Vorbereitung: veralteter oder veränderter Vorschlag wird ganz abgelehnt"));
    }
    d->close();
    sage(verraten.isEmpty(), QStringLiteral("Vorbereitung: keine Antwort enthält einen Kunstnamen %1").arg(verraten.join(QStringLiteral("\n    "))));
    a.vorschlaege().entferne(k);
}

} // namespace tz
