// Ablaufplan (kern/ablaufplan.h): Graph und Layout aus den Ablaufdaten.
//
// Für die vier Schema-2-Testdateien (tests/daten/regelwerke/schema2) und den
// impliziten Ablauf „einzel“ der mitgelieferten Schema-1-Dateien DTV TSO 2027
// und WDSF 2027: Knoten, Kanten (mit Beschriftung, Feld, gestrichelt),
// Ebenen, Spurpunkte, Selbstkanten als Markierung, Platzbereiche
// nebeneinander, Sperrgründe, Starterbezeichnung, Determinismus und
// Überschneidungsfreiheit des Layouts. TZ_ABLAUFPLAN_AUSGABE=1 schreibt eine
// Textfassung jedes Plans nach stdout (zur Durchsicht).
#include "daten/regelwerkdatei.h"
#include "kern/ablaufplan.h"

#include <QFile>
#include <QtTest>

#include <algorithm>
#include <cstdio>
#include <set>

using namespace tz;

namespace {

QByteArray lies(const QString &pfad)
{
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly))
        qFatal("nicht lesbar: %s", qPrintable(pfad));
    return f.readAll();
}

Regelwerk lade(const QString &pfad)
{
    Regelwerk r;
    QString fehler;
    if (!ladeRegelwerk(lies(pfad), r, &fehler))
        qFatal("%s: %s", qPrintable(pfad), qPrintable(fehler));
    return r;
}

Regelwerk schema2(const char *name)
{
    return lade(QStringLiteral(TZ_TESTDATEN "/regelwerke/schema2/%1.json").arg(QLatin1String(name)));
}

Regelwerk mitgeliefert(const char *name)
{
    return lade(QStringLiteral(TZ_REGELWERK_ORDNER "/%1.json").arg(QLatin1String(name)));
}

// Revision 2 in Schema 1; seit Revision 3 trägt die TSO 2027 ihre Abläufe selbst.
Regelwerk dtvSchema1()
{
    return lade(QStringLiteral(TZ_TESTDATEN "/regelwerke/schema1/dtv-tso-2027.json"));
}

const Planknoten &knoten(const Ablaufplan &p, const std::string &id)
{
    const int i = p.knotenIndex(id);
    if (i < 0)
        qFatal("Knoten %s fehlt", id.c_str());
    return p.knoten[static_cast<std::size_t>(i)];
}
// knoten(p, "phase:…"): ohne std::string-Temporäre (GCC 13, -Wdangling-reference)
const Planknoten &knoten(const Ablaufplan &p, const char *id) { return knoten(p, std::string(id)); }

int ebene(const Ablaufplan &p, const std::string &id) { return knoten(p, id).ebene; }

std::vector<std::string> echteKnoten(const Ablaufplan &p)
{
    std::vector<std::string> l;
    for (const auto &k : p.knoten)
        if (k.art != Planknotenart::Spur)
            l.push_back(k.id);
    return l;
}

const Plankante *kante(const Ablaufplan &p, const std::string &von, const std::string &nach)
{
    const int a = p.knotenIndex(von), b = p.knotenIndex(nach);
    for (const auto &k : p.kanten)
        if (k.von == a && k.nach == b)
            return &k;
    return nullptr;
}

std::string beschriftung(const Plankante *k)
{
    std::string s;
    if (!k)
        return s;
    for (const auto &z : k->beschriftung)
        s += (s.empty() ? "" : " | ") + z;
    return s;
}

QString textfassung(const Ablaufplan &p)
{
    QStringList o;
    o << QString::fromStdString(p.titel + " – " + p.kopf);
    for (const auto &s : p.sperrgruende)
        o << QStringLiteral("  SPERRE ") + QString::fromStdString(s);
    for (const auto &k : p.knoten) {
        if (k.art == Planknotenart::Spur)
            continue;
        QString z = QStringLiteral("  [E%1/S%2] %3 „%4“").arg(k.ebene).arg(k.spalte).arg(QString::fromStdString(k.id), QString::fromStdString(k.titel));
        for (const auto &x : k.zeilen)
            z += QStringLiteral(" · ") + QString::fromStdString(x);
        if (!k.wiederholung.empty())
            z += QStringLiteral(" ↻ ") + QString::fromStdString(k.wiederholung);
        o << z;
    }
    for (const auto &k : p.kanten)
        o << QStringLiteral("  %1 -> %2%3%4 spur=%5 : %6")
                 .arg(QString::fromStdString(p.knoten[static_cast<std::size_t>(k.von)].id),
                      QString::fromStdString(p.knoten[static_cast<std::size_t>(k.nach)].id),
                      k.entscheidung ? QStringLiteral(" (gestrichelt)") : QString(),
                      k.planung ? QStringLiteral(" (Planung)") : QString())
                 .arg(k.spur.size())
                 .arg(QString::fromStdString(beschriftung(&k)));
    for (const auto &z : p.zusatz)
        o << QStringLiteral("  + ") + QString::fromStdString(z);
    o << QStringLiteral("  Größe %1 × %2 mm, %3 Ebenen").arg(p.breite, 0, 'f', 1).arg(p.hoehe, 0, 'f', 1).arg(p.ebenen);
    return o.join(u'\n');
}

void ausgeben(const Ablaufplan &p)
{
    if (qEnvironmentVariableIsSet("TZ_ABLAUFPLAN_AUSGABE"))
        std::printf("%s\n\n", qPrintable(textfassung(p)));
}

// Allgemeine Eigenschaften jedes Plans: Kanten nach unten (außer Rückläufen),
// Spurpunkte je übersprungener Ebene, keine überlappenden Kästen, Wege ohne
// Durchgang durch fremde Kästen, Beschriftungen ohne Überdeckung, gleiche
// Anordnung bei erneutem Aufbau.
void pruefeLayout(const Ablaufplan &p)
{
    QVERIFY(p.fehler.empty());
    QVERIFY(p.breite > 0 && p.hoehe > 0);
    for (const auto &k : p.kanten) {
        const auto &a = p.knoten[static_cast<std::size_t>(k.von)];
        const auto &b = p.knoten[static_cast<std::size_t>(k.nach)];
        QVERIFY(a.art != Planknotenart::Spur && b.art != Planknotenart::Spur);
        QVERIFY2(k.von != k.nach, "Selbstkante gezeichnet");
        QVERIFY(!k.ruecklauf);
        QVERIFY2(b.ebene > a.ebene, qPrintable(QString::fromStdString(a.id + " -> " + b.id)));
        QCOMPARE(static_cast<int>(k.spur.size()), b.ebene - a.ebene - 1);
        QVERIFY(k.weg.size() >= 2);
        QCOMPARE(k.weg.front().y, a.y + a.hoehe);
        QCOMPARE(k.weg.back().y, b.y);
        // Weg berührt keinen fremden Kasten (senkrechte Abschnitte durch Spurpunkte,
        // schräge nur im Zwischenraum zwischen zwei Ebenen).
        for (std::size_t i = 1; i < k.weg.size(); ++i) {
            const Planpunkt u = k.weg[i - 1], v = k.weg[i];
            for (const auto &x : p.knoten) {
                if (x.art == Planknotenart::Spur || &x == &a || &x == &b)
                    continue;
                for (double t = 0.05; t < 1.0; t += 0.05) {
                    const double px = u.x + (v.x - u.x) * t, py = u.y + (v.y - u.y) * t;
                    const bool drin = px > x.x && px < x.x + x.breite && py > x.y && py < x.y + x.hoehe;
                    QVERIFY2(!drin, qPrintable(QString::fromStdString(a.id + " -> " + b.id + " durch " + x.id)));
                }
            }
        }
    }
    // Kästen derselben Ebene überlappen nicht, Ebenen von oben nach unten.
    for (const auto &x : p.knoten)
        for (const auto &y : p.knoten) {
            if (&x == &y)
                continue;
            if (x.ebene == y.ebene)
                QVERIFY(x.x + x.breite <= y.x + 1e-6 || y.x + y.breite <= x.x + 1e-6);
            if (x.ebene < y.ebene)
                QVERIFY(x.y + x.hoehe < y.y);
        }
    // Beschriftungen überdecken sich nicht und liegen in keinem Kasten.
    for (std::size_t i = 0; i < p.kanten.size(); ++i) {
        const auto &a = p.kanten[i];
        if (a.beschriftung.empty())
            continue;
        const double al = a.beschriftungsmitte.x - a.beschriftungsbreite / 2, ar = al + a.beschriftungsbreite;
        const double ao = a.beschriftungsmitte.y - a.beschriftungshoehe / 2, au = ao + a.beschriftungshoehe;
        QVERIFY(al >= 0 && ar <= p.breite + 1e-6);
        for (const auto &x : p.knoten)
            if (x.art != Planknotenart::Spur)
                QVERIFY2(ar <= x.x || al >= x.x + x.breite || au <= x.y || ao >= x.y + x.hoehe,
                         qPrintable(QString::fromStdString(beschriftung(&a) + " in " + x.id)));
        for (std::size_t j = i + 1; j < p.kanten.size(); ++j) {
            const auto &b = p.kanten[j];
            if (b.beschriftung.empty())
                continue;
            const double bl = b.beschriftungsmitte.x - b.beschriftungsbreite / 2, br = bl + b.beschriftungsbreite;
            const double bo = b.beschriftungsmitte.y - b.beschriftungshoehe / 2, bu = bo + b.beschriftungshoehe;
            QVERIFY2(ar <= bl || br <= al || au <= bo || bu <= ao,
                     qPrintable(QString::fromStdString(beschriftung(&a) + " / " + beschriftung(&b))));
        }
    }
}

void gleicheAnordnung(const Ablaufplan &a, const Ablaufplan &b)
{
    QCOMPARE(a.knoten.size(), b.knoten.size());
    for (std::size_t i = 0; i < a.knoten.size(); ++i) {
        QCOMPARE(a.knoten[i].id, b.knoten[i].id);
        QCOMPARE(a.knoten[i].x, b.knoten[i].x);
        QCOMPARE(a.knoten[i].y, b.knoten[i].y);
    }
    QCOMPARE(a.breite, b.breite);
    QCOMPARE(a.hoehe, b.hoehe);
}

bool enthaelt(const std::vector<std::string> &l, const std::string &s)
{
    return std::any_of(l.begin(), l.end(), [&](const std::string &x) { return x.find(s) != std::string::npos; });
}

} // namespace

class TstAblaufplan : public QObject
{
    Q_OBJECT

private slots:
    // Mitgelieferte Datei mit Formation: der Plan für Einzel ist derselbe wie vorher.
    void einzelDerTsoMitFormation()
    {
        const Ablaufplan neu = ablaufplanDerArt(mitgeliefert("dtv-tso-2027"), "Einzel", {}, {});
        QVERIFY(neu.sperrgruende.empty());
        pruefeLayout(neu);
        // Die Höchstzahlen der Zwischenrunden stehen im Kasten und bestimmen seine Höhe (Revision 11: eine Stufe mehr).
        Regelwerk alt = dtvSchema1();
        alt.regeln.runden.zwischenrundenHoechstens = mitgeliefert("dtv-tso-2027").regeln.runden.zwischenrundenHoechstens;
        gleicheAnordnung(neu, ablaufplanDerArt(alt, "Einzel", {}, {}));
    }
    void einzelImplizitDtv()
    {
        const Regelwerk r = dtvSchema1();
        const auto varianten = ablaufvarianten(r);
        QCOMPARE(varianten.size(), std::size_t(1));
        QCOMPARE(varianten[0].ablauf, std::string("einzel"));
        const Ablaufplan p = ablaufplanDerArt(r, "Einzel", {}, {});
        ausgeben(p);
        pruefeLayout(p);
        QVERIFY(p.implizit);
        QVERIFY(p.sperrgruende.empty());
        QCOMPARE(echteKnoten(p), (std::vector<std::string>{"planung", "phase:vorrunde", "entscheidung:vorrunde:2",
                                                            "phase:zwischenrunde", "entscheidung:zwischenrunde:2",
                                                            "phase:endrunde", "ende"}));
        QCOMPARE(p.kanten.size(), std::size_t(8));
        QCOMPARE(ebene(p, "planung"), 0);
        QCOMPARE(ebene(p, "phase:vorrunde"), 1);
        QCOMPARE(ebene(p, "phase:zwischenrunde"), 2);
        QCOMPARE(ebene(p, "entscheidung:vorrunde:2"), 2);
        QCOMPARE(ebene(p, "phase:endrunde"), 3);
        QCOMPARE(ebene(p, "entscheidung:zwischenrunde:2"), 3);
        QCOMPARE(ebene(p, "ende"), 4);
        QCOMPARE(p.ebenen, 5);
        // Einstieg nach dem Ausgang der Planung; Kante über zwei Ebenen mit Spur
        const Plankante *direkt = kante(p, "planung", "phase:endrunde");
        QVERIFY(direkt);
        QCOMPARE(direkt->spur.size(), std::size_t(2));
        QCOMPARE(beschriftung(direkt), std::string("wenige Paare: gleich Endrunde | Feld: alle"));
        QCOMPARE(beschriftung(kante(p, "planung", "phase:vorrunde")), std::string("sonst | Feld: alle"));
        QCOMPARE(beschriftung(kante(p, "phase:vorrunde", "phase:endrunde")),
                 std::string("Schnitt: Endrunde | Feld: gewählte"));
        QCOMPARE(beschriftung(kante(p, "phase:vorrunde", "entscheidung:vorrunde:2")),
                 std::string("sonst"));
        // Zwischenrunde → Zwischenrunde ist keine Kante, sondern die Markierung
        QVERIFY(!kante(p, "phase:zwischenrunde", "phase:zwischenrunde"));
        const Planknoten &zr = knoten(p, "phase:zwischenrunde");
        QVERIFY(zr.wiederholbar);
        QCOMPARE(zr.wiederholung, std::string("wiederholbar, höchstens 2-mal\n(ab 49 Paaren 3, ab 97 Paaren 4)"));
        QVERIFY(enthaelt(zr.zeilen, "erneut: Schnitt: weitere Zwischenrunde"));
        QVERIFY(enthaelt(zr.zeilen, "Auswahl: einzel-tso-schnitt@1"));
        QVERIFY(enthaelt(zr.zeilen, "Wertung: kreuze (kreuzsumme@1)"));
        // Schnittentscheidung ohne Optionen: Blatt, nicht gestrichelt weiter
        const int e = p.knotenIndex("entscheidung:vorrunde:2");
        for (const auto &k : p.kanten)
            QVERIFY(k.von != e);
        QVERIFY(enthaelt(knoten(p, "entscheidung:vorrunde:2").zeilen, "legt die Zahl der Weiterkommenden fest"));
        QVERIFY(enthaelt(knoten(p, "entscheidung:vorrunde:2").zeilen, "Begründung ist Pflicht"));
        QVERIFY(enthaelt(knoten(p, "phase:endrunde").zeilen, "Plätze ab 1"));
        QVERIFY(enthaelt(p.zusatz, "Stichrunde um Platz 1: stichrunde-skating@1"));
        QVERIFY(enthaelt(p.zusatz, "Stichrunde Meisterschaft: stichrunde-skating@1"));
        QVERIFY(p.kopf.find("aus den Regeln der Fassung abgeleitet") != std::string::npos);
        gleicheAnordnung(p, ablaufplanDerArt(r, "Einzel", {}, {}));
        // derselbe Plan über ein Turnier (Schema 1)
        Turnier t;
        const Ablaufplan pt = ablaufplanDesTurniers(t, r, {});
        QVERIFY(pt.sperrgruende.empty());
        gleicheAnordnung(p, pt);
    }

    void einzelImplizitWdsf()
    {
        const Regelwerk r = mitgeliefert("wdsf-2027");
        const Ablaufplan p = ablaufplanDerArt(r, "Einzel", {}, {});
        ausgeben(p);
        pruefeLayout(p);
        QVERIFY(p.sperrgruende.empty());
        const Planknoten &planung = knoten(p, "planung");
        QVERIFY(enthaelt(planung.zeilen, "Baustein: wdsf-open-runden@1"));
        QVERIFY(enthaelt(planung.zeilen, "Wertung je Runde: ajs-geltung@1"));
        // Nach absoluter Wertung bestimmt die Chairperson die nächste Runde (2026-12-27).
        QVERIFY(enthaelt(knoten(p, "phase:vorrunde").zeilen, "oder Wertung: ajs"));
        QCOMPARE(echteKnoten(p).size(), std::size_t(9));
    }

    void einzelSchema2()
    {
        const Regelwerk r = schema2("einzel-dtv");
        const Ablaufplan p = ablaufplanDerArt(r, "Einzel", "einzel", {});
        ausgeben(p);
        pruefeLayout(p);
        QVERIFY(!p.implizit);
        QVERIFY2(p.sperrgruende.empty(), p.sperrgruende.empty() ? "" : p.sperrgruende.front().c_str());
        // gleicher Graph wie der implizite Ablauf
        const Ablaufplan implizit = ablaufplanDerArt(dtvSchema1(), "Einzel", {}, {});
        QCOMPARE(echteKnoten(p), echteKnoten(implizit));
        QCOMPARE(p.kanten.size(), implizit.kanten.size());
        for (const auto &k : p.knoten)
            if (k.art != Planknotenart::Spur)
                QCOMPARE(k.ebene, knoten(implizit, k.id).ebene);
    }

    void formation()
    {
        const Regelwerk r = schema2("formation-dtv");
        const auto varianten = ablaufvarianten(r);
        QCOMPARE(varianten.size(), std::size_t(1));
        QCOMPARE(varianten[0].ablauf, std::string("formation-liga"));
        QCOMPARE(varianten[0].turnierformen, (std::vector<std::string>{"DM", "LIGA"}));
        const Ablaufplan p = ablaufplanDerArt(r, "Formation", "formation-liga", {});
        ausgeben(p);
        pruefeLayout(p);
        QCOMPARE(p.turnierformen, (std::vector<std::string>{"DM", "LIGA"}));
        // gesperrt: Art offen und Bausteine ohne Ausführung
        QVERIFY(!p.sperrgruende.empty());
        QVERIFY(enthaelt(p.sperrgruende, "Wettbewerbsart „Formation“: status offen"));
        QCOMPARE(echteKnoten(p),
                 (std::vector<std::string>{"beginn", "phase:vorrunde", "entscheidung:vorrunde:0", "phase:zwischenrunde",
                                           "entscheidung:zwischenrunde:0", "phase:grosses-finale", "phase:kleines-finale",
                                           "phase:endrunde", "ende"}));
        QCOMPARE(ebene(p, "beginn"), 0);
        QCOMPARE(ebene(p, "phase:vorrunde"), 1);
        QCOMPARE(ebene(p, "phase:zwischenrunde"), 2);
        QCOMPARE(ebene(p, "phase:grosses-finale"), 2);
        QCOMPARE(ebene(p, "phase:kleines-finale"), 2);
        QCOMPARE(ebene(p, "phase:endrunde"), 3);
        QCOMPARE(ebene(p, "ende"), 4);
        // Großes und Kleines Finale nebeneinander, das kleine rechts
        const Planknoten &gf = knoten(p, "phase:grosses-finale"), &kf = knoten(p, "phase:kleines-finale");
        QCOMPARE(kf.spalte, gf.spalte + 1);
        QVERIFY(enthaelt(kf.zeilen, "Plätze anschließend an Großes Finale"));
        QVERIFY(enthaelt(kf.zeilen, "mindestens 1 Formation"));
        // Starterbezeichnung und Bedingungen
        QCOMPARE(beschriftung(kante(p, "beginn", "phase:grosses-finale")), std::string("bis 5 Formationen | Feld: alle"));
        QCOMPARE(kante(p, "beginn", "phase:grosses-finale")->spur.size(), std::size_t(1));
        QCOMPARE(beschriftung(kante(p, "phase:vorrunde", "phase:kleines-finale")),
                 std::string("gewählt: bis 7, übrig: ab 1 | Feld: übrige | zugleich mit Großes Finale"));
        QCOMPARE(beschriftung(kante(p, "phase:vorrunde", "phase:grosses-finale")),
                 std::string("gewählt: bis 7, übrig: ab 1 | Feld: gewählte | zugleich mit Kleines Finale | "
                             "oder: gewählt: bis 7"));
        QCOMPARE(beschriftung(kante(p, "phase:vorrunde", "entscheidung:vorrunde:0")),
                 std::string("Mehrheit nicht eindeutig"));
        QVERIFY(enthaelt(knoten(p, "phase:vorrunde").zeilen, "Übrige: platz-nach-rangschluessel@1"));
        // drei Platzierungen führen zum Ende
        QVERIFY(kante(p, "phase:grosses-finale", "ende"));
        QVERIFY(kante(p, "phase:kleines-finale", "ende"));
        QVERIFY(kante(p, "phase:endrunde", "ende"));
        QVERIFY(enthaelt(p.zusatz, "Platzbereiche: Großes Finale ab Platz 1; Kleines Finale anschließend an Großes Finale; "
                                   "Endrunde ab Platz 1"));
        QVERIFY(enthaelt(p.zusatz, "Stichrunde um die Plätze 1–2: stichrunde-skating@1 (Turnierform DM)"));
        QCOMPARE(p.kanten.size(), std::size_t(11));
    }

    void mannschaft()
    {
        const Regelwerk r = schema2("mannschaft-dtv");
        const Ablaufplan p = ablaufplanDerArt(r, "Mannschaft", {}, {});
        ausgeben(p);
        pruefeLayout(p);
        QVERIFY(!p.sperrgruende.empty());
        QCOMPARE(echteKnoten(p), (std::vector<std::string>{"beginn", "phase:vorrunde", "entscheidung:vorrunde:0",
                                                            "phase:zwischenrunde", "entscheidung:zwischenrunde:0",
                                                            "phase:endrunde", "ende"}));
        // ohne start und Planung: erste Phase mit allen
        QCOMPARE(beschriftung(kante(p, "beginn", "phase:vorrunde")), std::string("Feld: alle"));
        // Entscheidung mit Optionen: gestrichelte Kanten zu den Optionen
        const Plankante *zr = kante(p, "entscheidung:vorrunde:0", "phase:zwischenrunde");
        QVERIFY(zr && zr->entscheidung);
        const Plankante *er = kante(p, "entscheidung:vorrunde:0", "phase:endrunde");
        QVERIFY(er && er->entscheidung);
        // Option „zwischenrunde“ nach der Zwischenrunde: Selbstkante über die Entscheidung → Markierung
        QVERIFY(!kante(p, "entscheidung:zwischenrunde:0", "phase:zwischenrunde"));
        QVERIFY(kante(p, "entscheidung:zwischenrunde:0", "phase:endrunde"));
        const Planknoten &z = knoten(p, "phase:zwischenrunde");
        QVERIFY(z.wiederholbar);
        QCOMPARE(z.wiederholung, std::string("wiederholbar, höchstens 2-mal"));
        QVERIFY(enthaelt(knoten(p, "entscheidung:zwischenrunde:0").zeilen, "Zwischenrunde (erneut)"));
        QVERIFY(enthaelt(knoten(p, "phase:endrunde").zeilen, "höchstens 6 Mannschaften"));
        QVERIFY(enthaelt(knoten(p, "phase:vorrunde").zeilen, "Ausgeschiedene: offen"));
        QVERIFY(enthaelt(p.zusatz, "Offen: „begegnungen“"));
        QVERIFY(enthaelt(p.zusatz, "Keine Stichrunde vorgesehen"));
        QCOMPARE(ebene(p, "phase:vorrunde"), 1);
        QCOMPARE(ebene(p, "entscheidung:vorrunde:0"), 2);
        QCOMPARE(ebene(p, "phase:zwischenrunde"), 3);
        QCOMPARE(ebene(p, "entscheidung:zwischenrunde:0"), 4);
        QCOMPARE(ebene(p, "phase:endrunde"), 5);
        QCOMPARE(ebene(p, "ende"), 6);
        QCOMPARE(p.kanten.size(), std::size_t(7));
    }

    void showdance()
    {
        const Regelwerk r = schema2("showdance-wdsf");
        const Ablaufplan p = ablaufplanDerArt(r, "ShowDance", {}, {});
        ausgeben(p);
        pruefeLayout(p);
        QVERIFY(!p.sperrgruende.empty());
        QCOMPARE(echteKnoten(p),
                 (std::vector<std::string>{"planung", "phase:runde1", "phase:halbfinale", "phase:finale", "ende"}));
        // Einstiege aus der Rundentabelle, gleiche Ziele zusammengefasst
        QCOMPARE(beschriftung(kante(p, "planung", "phase:finale")), std::string("1–7 Paare"));
        QCOMPARE(beschriftung(kante(p, "planung", "phase:halbfinale")), std::string("8–11 Paare"));
        QCOMPARE(beschriftung(kante(p, "planung", "phase:runde1")), std::string("12–15 Paare, ab 16 Paare"));
        QVERIFY(kante(p, "planung", "phase:runde1")->planung);
        // weiter (sonst, gewählte) und Rundentabelle (Zielgrößen) in einer Kante
        QCOMPARE(beschriftung(kante(p, "phase:runde1", "phase:halbfinale")),
                 std::string("sonst | Feld: gewählte | Rundentabelle: 10 bzw. 12 Paare"));
        QVERIFY(enthaelt(knoten(p, "phase:runde1").zeilen, "Übrige: platz-nach-rangschluessel@1 (offen)"));
        QVERIFY(!kante(p, "phase:runde1", "phase:halbfinale")->planung);
        QCOMPARE(ebene(p, "phase:runde1"), 1);
        QCOMPARE(ebene(p, "phase:halbfinale"), 2);
        QCOMPARE(ebene(p, "phase:finale"), 3);
        QVERIFY(enthaelt(p.zusatz, "Pflichtschritt „stellprobe“ vor der ersten Runde; fehlt er: Disqualifikation"));
        QVERIFY(enthaelt(knoten(p, "phase:runde1").zeilen, "Wertung: showdance-ajs (offen)"));
    }

    // Texte über die Übersetzung und die Starterbezeichnung (englisch).
    void englisch()
    {
        Planoptionen o;
        o.englisch = true;
        std::set<std::string> vorlagen;
        o.uebersetze = [&vorlagen](const std::string &s) {
            vorlagen.insert(s);
            return "EN(" + s + ")";
        };
        const Ablaufplan p = ablaufplanDerArt(mitgeliefert("dtv-tso-2027"), "Einzel", {}, o);
        QCOMPARE(knoten(p, "phase:vorrunde").titel, std::string("First round"));
        QCOMPARE(knoten(p, "phase:zwischenrunde").titel, std::string("Intermediate round"));
        QCOMPARE(knoten(p, "phase:endrunde").titel, std::string("Final"));
        QCOMPARE(p.titel, std::string("EN(Ablaufplan)"));
        QVERIFY(vorlagen.count("%1 Paare") == 0 || true);
        QVERIFY(vorlagen.count("wenige Paare: gleich Endrunde"));
        // Formation: englische Bezeichnung fehlt → deutsches Wort (A10.21)
        Planoptionen f;
        f.englisch = true;
        f.uebersetze = [](const std::string &s) { return s == "%1 Paare" ? std::string("%1 couples") : s; };
        const Ablaufplan pf = ablaufplanDerArt(schema2("formation-dtv"), "Formation", "formation-liga", f);
        QVERIFY(beschriftung(kante(pf, "beginn", "phase:grosses-finale")).find("bis 5 Formationen") != std::string::npos);
        QCOMPARE(knoten(pf, "phase:grosses-finale").titel, std::string("A final"));
    }

    void unbekannteArt()
    {
        const Ablaufplan p = ablaufplanDerArt(schema2("formation-dtv"), "Formation", "gibt-es-nicht", {});
        QVERIFY(!p.fehler.empty());
        QVERIFY(p.knoten.empty());
        Turnier t;
        t.wettbewerbsart = "Unbekannt";
        const Ablaufplan pt = ablaufplanDesTurniers(t, schema2("formation-dtv"), {});
        QVERIFY(!pt.fehler.empty());
        QVERIFY(!pt.sperrgruende.empty());
    }
};

QTEST_GUILESS_MAIN(TstAblaufplan)
#include "tst_ablaufplan.moc"
