// Die Teile des Netzbetriebs ohne Netz und ohne Signale: Zerlegen und Ausschnitte (netzteile), Anzeige (netzstatus), Dateien
// (netzablage) und der Vergleich nach einem Wechsel des Hauptrechners (netzvergleich). Das Zusammenspiel prüft tst_netzbetrieb.
#include "netzablage.h"
#include "netzanzeige.h"
#include "netzauftrag.h"
#include "netzkopfverlauf.h"
#include "netzstatus.h"
#include "netzteile.h"
#include "netzvergleich.h"

#include "daten/speicher.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

using namespace tz;
using namespace tz::netzteile;

namespace {

Turnier turnier(int id, const char *titel, int starter = 1)
{
    Turnier t;
    t.id = id;
    t.titel = titel;
    Meldung m;
    m.starterId = starter;
    t.meldungen.push_back(m);
    return t;
}

Veranstaltung probe()
{
    Veranstaltung v;
    v.kennung = "v-1";
    v.titel = "Pokal";
    v.datumVon = v.datumBis = "2027-03-14";
    Starter s;
    s.id = 1;
    s.partner = {"Max", "Muster", {}, {}};
    s.partnerin = {"Erika", "Beispiel", {}, {}};
    v.starter.push_back(s);
    v.turniere = {turnier(1, "Erstes"), turnier(2, "Zweites")};
    return v;
}

QList<int> ids(const Veranstaltung &v)
{
    QList<int> l;
    for (const Turnier &t : v.turniere)
        l << t.id;
    return l;
}

netz::HauptrechnerInfo hauptrechner(const QString &kennung, quint64 amtszeit, bool nimmtAn = true)
{
    netz::HauptrechnerInfo h;
    h.rechner = kennung;
    h.name = QStringLiteral("Rechner ") + kennung;
    h.adresse = QStringLiteral("10.0.0.") + QString::number(amtszeit);
    h.amtszeit = amtszeit;
    h.nimmtAn = nimmtAn;
    return h;
}

netz::Sperre sperre(int turnier, const QString &inhaber, const QString &bereich = {})
{
    netz::Sperre s;
    s.turnier = turnier;
    s.bereich = bereich;
    s.inhaber = inhaber;
    s.inhaberName = QStringLiteral("Platz ") + inhaber;
    return s;
}

// Dieser Rechner „ich“ ist Hauptrechner, sonst niemand im Netz.
Netzlage alsHauptrechner()
{
    Netzlage l;
    l.modus = Netzbetrieb::Modus::Hauptrechner;
    l.nimmtTeil = l.automat = true;
    l.rolle = netz::Rolle::Hauptrechner;
    l.ampel = netz::Ampelfarbe::Gruen;
    l.veranstaltung = QStringLiteral("Pokal");
    l.eigeneKennung = QStringLiteral("ich");
    l.eigenerName = QStringLiteral("Büro");
    l.eigenesProgramm = QStringLiteral("1.0");
    l.eigeneAmtszeit = l.hoechsteAmtszeit = 5;
    l.sperreVerfaelltAbMs = 30'000;
    l.imNetz = {hauptrechner(QStringLiteral("ich"), 5)};
    l.arbeitsplaetze.emplace();
    return l;
}

// Arbeitsplatz „ich“ am Hauptrechner „hr“.
Netzlage alsArbeitsplatz()
{
    Netzlage l = alsHauptrechner();
    l.modus = Netzbetrieb::Modus::Arbeitsplatz;
    l.rolle = netz::Rolle::Arbeitsplatz;
    l.arbeitsplaetze.reset();
    l.ziel.hauptrechner = QStringLiteral("hr");
    l.ziel.adresse = QStringLiteral("10.0.0.5");
    l.hauptrechnerName = QStringLiteral("Saal");
    l.gefolgt = QStringLiteral("hr");
    l.imNetz = {hauptrechner(QStringLiteral("hr"), 5)};
    l.angemeldet = true;
    return l;
}

QJsonObject gemerkteZahlung(const char *kennung, const char *ruecknahmeVon = "")
{
    Zahlung z;
    z.kennung = kennung;
    z.starterId = 1;
    z.betrag = *ruecknahmeVon ? -1500 : 1500;
    z.ruecknahmeVon = ruecknahmeVon;
    return {{QStringLiteral("zahlung"), zahlungNachJson(z)}, {QStringLiteral("starter"), QJsonArray{QJsonObject{{QStringLiteral("id"), 1}}}}};
}

QJsonObject gemerkterCheckin(const char *kennung, int turnierId, Anwesenheit neu, quint64 amtszeit, quint64 auftrag)
{
    Checkinbuchung b;
    b.kennung = kennung;
    b.starterId = 1;
    Checkinbuchung::Eintrag e;
    e.turnierId = turnierId;
    e.neu = neu;
    b.eintraege.push_back(e);
    return {{QStringLiteral("buchung"), checkinbuchungNachJson(b)}, {QStringLiteral("amtszeit"), QString::number(amtszeit)}, {QStringLiteral("auftrag"), QString::number(auftrag)}};
}

// Stand eines Hauptrechners mit Amtszeit 9, dessen Datei den Auftrag 7 der Amtszeit 5 von „ich“ schon enthält.
Vergleichsstand vergleichsstand(const Veranstaltung &v)
{
    const QJsonObject bis{{QStringLiteral("ich"), QStringLiteral("5/7")}};
    return {v, QJsonObject{{QLatin1String(kNetzCheckins), bis}}, QStringLiteral("ich"), 9, QStringLiteral("9@x")};
}

} // namespace

class TestNetzteile : public QObject {
    Q_OBJECT
private slots:
    void zerlegenUndZusammensetzen();
    void heatdrawZuordnungReistMit();
    void unbekannteBausteine();
    void stammdatenAusschnitt();
    void flaechenAusschnitt();
    void turnierliste();
    void turnierlisteGesperrt();
    void unbekannterAusschnitt();
    void anwesenheitZusammenfuehren();
    void checkinauftrag();
    void turnierauftragNachNeustart();
    void turnierauftragNummern();
    void kopfauftragLoeschen();
    void adresseVonHand();
    void vorwahlDerSuchliste();
    void schrittDerAutomatik();
    void ampelUndStatusHauptrechner();
    void statusArbeitsplatz();
    void konflikttext();
    void rechnerlisteHauptrechner();
    void rechnerlisteArbeitsplatz();
    void ablagePfade();
    void merkliste();
    void aeltererStand();
    void vermissteZahlungen();
    void kopfverlaufAeltererStand();
    void kopfverlaufDatei();
    void kopfverlaufBestaetigt();
    void checkinVergleich();
    void zahlungsvergleich();
    void turnierlistenvergleich();
};

void TestNetzteile::zerlegenUndZusammensetzen()
{
    const QJsonObject doc = nachJson(probe());
    QJsonObject kopf;
    QMap<int, QJsonObject> teile;
    zerlegen(doc, kopf, teile);
    QVERIFY(!kopf.contains(QStringLiteral("turniere")));
    QCOMPARE(kopf.value(QStringLiteral("turnierIds")).toArray(), (QJsonArray{1, 2}));
    QCOMPARE(teile.keys(), (QList<int>{1, 2}));
    // Was nur die Hülle im Netz ist, darf nicht in die Veranstaltung.
    kopf.insert(QLatin1String(kBausteinliste), QJsonArray{QStringLiteral("x")});
    kopf.insert(QLatin1String(kNimmtCheckin), true);
    QCOMPARE(zusammensetzen(kopf, teile), doc);
    // Ein gelöschtes Turnier steht nur noch in den Teilen.
    kopf.insert(QStringLiteral("turnierIds"), QJsonArray{2});
    QCOMPARE(zusammensetzen(kopf, teile).value(QStringLiteral("turniere")).toArray().size(), 1);
    QCOMPARE(objektAus(qCompress(kompakt(doc))), doc);
}

// Ein neuer Hauptrechner muss unter derselben Kennung weitersenden. Fehlte sie in seiner Kopie, stünde
// die Veranstaltung doppelt bei HeatDraw.
void TestNetzteile::heatdrawZuordnungReistMit()
{
    Veranstaltung v = probe();
    v.kennung = "probe";
    v.heatdraw = {"probe", "0f0e0d0c-1111-4222-8333-444455556666", true};
    QJsonObject kopf;
    QMap<int, QJsonObject> teile;
    zerlegen(nachJson(v), kopf, teile);
    QVERIFY(kopf.contains(QStringLiteral("heatdraw")));
    Veranstaltung kopie;
    QString fehler;
    QVERIFY2(ausJson(zusammensetzen(objektAus(qCompress(kompakt(kopf))), teile), kopie, &fehler), qPrintable(fehler));
    QCOMPARE(kopie.heatdraw, v.heatdraw);
}

void TestNetzteile::unbekannteBausteine()
{
    const QString gibtsNicht = QStringLiteral("gibt-es-nicht@1");
    QJsonArray l = bausteinliste(probe(), {gibtsNicht});
    QVERIFY(l.contains(gibtsNicht));
    QCOMPARE(fehlendeBausteine({{QLatin1String(kBausteinliste), l}}), QStringList{gibtsNicht});
    QVERIFY(fehlendeBausteine({}).isEmpty());
}

void TestNetzteile::stammdatenAusschnitt()
{
    Veranstaltung dort = probe(), hier = probe();
    hier.titel = "Neuer Titel";
    hier.startnummernModus = StartnummernModus::Einheitlich;
    hier.starter.clear(); // gehört nicht zum Ausschnitt
    dort.startnummernModus = StartnummernModus::JeTurnier;
    dort.turniere[0].meldungen[0].startnummer = 17;
    QVERIFY(wendeKopfteilAn(dort, kSperreVeranstaltung, kopfteil(hier, kSperreVeranstaltung)));
    QCOMPARE(dort.titel, std::string("Neuer Titel"));
    QCOMPARE(dort.starter.size(), 1u);
    QCOMPARE(dort.turniere.size(), 2u);
    QCOMPARE(dort.starter[0].globaleNummer, 17);
    // Der Rest des Kopfs zählt beim Vergleich weiter mit, der Ausschnitt nicht.
    const QJsonObject a = nachJson(probe()), b = nachJson(hier);
    QVERIFY(kopfOhne(a, {kSperreVeranstaltung}) != kopfOhne(b, {kSperreVeranstaltung}));
    hier.starter = probe().starter;
    QCOMPARE(kopfOhne(nachJson(hier), {kSperreVeranstaltung}), kopfOhne(a, {kSperreVeranstaltung}));
    QVERIFY(kopfAusschnitt(nachJson(hier), kSperreVeranstaltung) != kopfAusschnitt(a, kSperreVeranstaltung));
}

void TestNetzteile::flaechenAusschnitt()
{
    Veranstaltung dort = probe();
    dort.flaechen = {Flaeche{1, "A"}, Flaeche{2, "B"}};
    dort.turniere[0].flaecheId = 2;
    dort.turniere[1].flaecheId = 2;
    Veranstaltung hier = dort;
    hier.flaechen = {Flaeche{1, "A"}, Flaeche{3, "C"}};
    QVERIFY(wendeKopfteilAn(dort, kSperreFlaechen, kopfteil(hier, kSperreFlaechen), {2}));
    QCOMPARE(dort.flaechen.size(), 2u);
    QCOMPARE(dort.flaechen[1].id, 3);
    QCOMPARE(dort.turniere[0].flaecheId, 0); // die Fläche gibt es nicht mehr
    QCOMPARE(dort.turniere[1].flaecheId, 2); // an einem anderen Rechner geöffnet: bleibt unberührt
}

void TestNetzteile::turnierliste()
{
    Veranstaltung hier = probe();
    hier.turniere = {turnier(4, "Angelegt"), hier.turniere[0]}; // 2 gelöscht, 4 neu
    const QJsonObject teil = kopfteil(hier, kSperreTurniere, {1, 2});
    QCOMPARE(teil.value(QStringLiteral("neu")).toObject().keys(), QStringList{QStringLiteral("4")});
    Veranstaltung dort = probe();
    dort.turniere.push_back(turnier(3, "Inzwischen dort angelegt"));
    QString fehler;
    QVERIFY2(wendeKopfteilAn(dort, kSperreTurniere, teil, {}, &fehler), qPrintable(fehler));
    QCOMPARE(ids(dort), (QList<int>{4, 1, 3}));
    QCOMPARE(dort.turniere[0].titel, std::string("Angelegt"));
}

void TestNetzteile::turnierlisteGesperrt()
{
    Veranstaltung hier = probe();
    hier.turniere.pop_back();
    const QJsonObject teil = kopfteil(hier, kSperreTurniere, {1, 2});
    Veranstaltung dort = probe();
    QString fehler;
    QVERIFY(!wendeKopfteilAn(dort, kSperreTurniere, teil, {2}, &fehler));
    QVERIFY2(fehler.contains(QStringLiteral("Zweites")), qPrintable(fehler));
    QCOMPARE(ids(dort), (QList<int>{1, 2}));
    // Ein neues Turnier ohne lesbaren Inhalt lehnt den ganzen Ausschnitt ab.
    QVERIFY(!wendeKopfteilAn(dort, kSperreTurniere, {{QStringLiteral("turnierIds"), QJsonArray{1, 2, 8}}}, {}, &fehler));
    QVERIFY2(fehler.contains(QStringLiteral("Neues Turnier 8")), qPrintable(fehler));
    QCOMPARE(ids(dort), (QList<int>{1, 2}));
}

void TestNetzteile::unbekannterAusschnitt()
{
    Veranstaltung v = probe();
    QString fehler;
    QVERIFY(!wendeKopfteilAn(v, QStringLiteral("quatsch"), {}, {}, &fehler));
    QVERIFY(fehler.contains(QStringLiteral("quatsch")));
    QVERIFY(istKopfAuftrag(QStringLiteral("kopf:turniere")));
    QVERIFY(!istKopfAuftrag(QStringLiteral("kopf:quatsch")));
}

void TestNetzteile::anwesenheitZusammenfuehren()
{
    const Turnier grundlage = turnier(1, "T");
    const QJsonObject basis = anwesenheiten(turnierTeil(grundlage));
    Turnier dort = grundlage, hier = grundlage;
    dort.meldungen[0].anwesenheit = Anwesenheit::Anwesend;
    QCOMPARE(ohneAnwesenheit(turnierTeil(dort)), ohneAnwesenheit(turnierTeil(hier)));
    const auto nach = anwesenheitNachtragen(dort, hier, basis, false);
    QVERIFY(nach);
    QCOMPARE(nach->size(), 1);
    QVERIFY(trageCheckinEin(hier, nach->first()));
    QCOMPARE(hier.meldungen[0].anwesenheit, Anwesenheit::Anwesend);
    // Beide haben dieselbe Anwesenheit verschieden geändert: nicht von selbst.
    hier.meldungen[0].anwesenheit = Anwesenheit::FehltEntschuldigt;
    QVERIFY(!anwesenheitNachtragen(dort, hier, basis, false));
    // Die neu bereitgestellte Datei kennt den Check-in nicht, den die Grundlage schon hatte: keine neuere Buchung.
    const QJsonObject eingecheckt = anwesenheiten(turnierTeil(dort));
    QVERIFY(anwesenheitNachtragen(grundlage, dort, eingecheckt, false));
    QVERIFY(!anwesenheitNachtragen(grundlage, dort, eingecheckt, true));
}

namespace {
netz::Auftrag auftrag(const QString &bereich, const QJsonObject &o)
{
    netz::Auftrag a;
    a.urheber = QStringLiteral("ap");
    a.bereich = bereich;
    a.erwarteterBereichsstand = 7;
    a.nutzlast = qCompress(kompakt(o), 6);
    return a;
}
Auftragsumfeld umfeld(const Veranstaltung &v, const QList<netz::Sperre> &sperren = {}) { return {v, sperren, QStringLiteral("hr"), 5, false}; }
} // namespace

void TestNetzteile::checkinauftrag()
{
    const Veranstaltung v = probe();
    Checkinbuchung b;
    b.kennung = "b1";
    b.zeitpunkt = "2027-03-14T09:00:00";
    b.starterId = 1;
    b.eintraege.push_back({1, Anwesenheit::Offen, Anwesenheit::Anwesend, false, Sonderstart::Keine});
    const auto pruefe = [&](const QList<netz::Sperre> &l) { return pruefeCheckinauftrag(umfeld(v, l), auftrag(checkinBereich(b), checkinbuchungNachJson(b))); };
    QCOMPARE(pruefe({sperre(1, QStringLiteral("x"))}), QString()); // bloßes Einchecken stört die Sperre nicht
    b.eintraege[0].nachmeldung = true;
    QVERIFY(pruefe({sperre(1, QStringLiteral("x"))}).contains(QStringLiteral("Platz x")));
    QVERIFY(!pruefe({sperre(1, QStringLiteral("hr")), sperre(2, QStringLiteral("x"))}).contains(QStringLiteral("Platz"))); // hier oder ein anderes Turnier
    QVERIFY(pruefeCheckinauftrag(umfeld(v), auftrag(QStringLiteral("checkin:s1"), {})).contains(QStringLiteral("nicht lesbar")));
    QCOMPARE(v.turniere[0].meldungen[0].anwesenheit, Anwesenheit::Offen); // nur geprüft, nicht gebucht
}

void TestNetzteile::turnierauftragNachNeustart()
{
    Veranstaltung v = probe();
    const Turnier grundlage = v.turniere[0];
    Turnier neu = grundlage;
    neu.titel = "Erstes, geändert";
    QJsonObject huelle{{QStringLiteral("t"), turnierTeil(neu)},
                       {QStringLiteral("amtszeit"), QStringLiteral("5")},
                       {QStringLiteral("basis"), pruefsumme(turnierTeil(grundlage))}};
    QSet<int> doppelt;
    const auto pruefe = [&](Turnierpruefung &erg, netz::Auftrag &a) {
        a = auftrag(turnierBereich(1), huelle);
        return pruefeTurnierauftrag(umfeld(v), 1, a, erg);
    };
    netz::Auftrag a;
    Turnierpruefung erg{doppelt, {}};
    QCOMPARE(pruefe(erg, a), QString());
    QCOMPARE(a.erwarteterBereichsstand, 7); // dasselbe Protokoll
    huelle.insert(QStringLiteral("amtszeit"), QStringLiteral("4"));
    QCOMPARE(pruefe(erg, a), QString());
    QCOMPARE(a.erwarteterBereichsstand, -1);
    // Inzwischen am Hauptrechner eingecheckt: nachzutragen. Sonst geändert: veraltet.
    v.turniere[0].meldungen[0].anwesenheit = Anwesenheit::Anwesend;
    QVERIFY(!pruefe(erg, a).isEmpty());
    huelle.insert(QStringLiteral("basisAnwesenheit"), anwesenheiten(turnierTeil(grundlage)));
    huelle.insert(QStringLiteral("basisOhneAnwesenheit"), pruefsumme(ohneAnwesenheit(turnierTeil(grundlage))));
    QCOMPARE(pruefe(erg, a), QString());
    QCOMPARE(erg.nachtragen.size(), 1);
    QCOMPARE(erg.nachtragen[0].eintraege[0].neu, Anwesenheit::Anwesend);
    v.turniere[0].titel = "Dort geändert";
    QVERIFY(!pruefe(erg, a).isEmpty());
    QCOMPARE(a.erwarteterBereichsstand, 7);
    v.turniere.erase(v.turniere.begin());
    QVERIFY(pruefe(erg, a).contains(QStringLiteral("nicht (mehr)")));
}

void TestNetzteile::turnierauftragNummern()
{
    Veranstaltung v = probe();
    v.startnummernModus = StartnummernModus::Einheitlich;
    v.starter.push_back(v.starter[0]);
    v.starter.back().id = 2;
    v.turniere[1].meldungen[0].startnummer = 11;
    Turnier neu = v.turniere[0];
    Meldung m;
    m.starterId = 2;
    m.startnummer = 11; // hat im zweiten Turnier schon Starter 1
    neu.meldungen.push_back(m);
    QSet<int> doppelt;
    Turnierpruefung erg{doppelt, {}};
    const auto pruefe = [&] {
        netz::Auftrag a = auftrag(turnierBereich(1), {{QStringLiteral("t"), turnierTeil(neu)}});
        return pruefeTurnierauftrag(umfeld(v), 1, a, erg);
    };
    QCOMPARE(pruefe(), QString()); // angenommen und vermerkt
    QCOMPARE(doppelt, QSet<int>{1});
    neu.meldungen.back().startnummer = 12;
    QCOMPARE(pruefe(), QString());
    QCOMPARE(doppelt, QSet<int>());
    neu.meldungen.front().startnummer = 12; // im selben Turnier bleibt sie eindeutig
    QVERIFY(pruefe().contains(QStringLiteral("12")));
}

void TestNetzteile::kopfauftragLoeschen()
{
    Veranstaltung v = probe();
    v.turniere.push_back(turnier(3, "Drittes"));
    // Der Absender kennt 1 und 2 und löscht 2; 3 ist ihm unbekannt und bleibt.
    const QJsonObject teil{{QStringLiteral("turnierIds"), QJsonArray{1}}, {QStringLiteral("bekannt"), QJsonArray{1, 2}}};
    const netz::Auftrag a = auftrag(QStringLiteral("kopf:turniere"), teil);
    QCOMPARE(pruefeKopfauftrag(umfeld(v), a), QString());
    QCOMPARE(pruefeKopfauftrag(umfeld(v, {sperre(2, QStringLiteral("ap")), sperre(3, QStringLiteral("x"))}), a), QString());
    QVERIFY(pruefeKopfauftrag(umfeld(v, {sperre(2, QStringLiteral("x"))}), a).contains(QStringLiteral("Platz x")));
    v.turniere[1].runden.emplace_back();
    QVERIFY(pruefeKopfauftrag(umfeld(v), a).contains(QStringLiteral("hat schon Runden")));
    Auftragsumfeld darf = umfeld(v);
    darf.darfFuehren = true;
    QCOMPARE(pruefeKopfauftrag(darf, a), QString());
    QCOMPARE(v.turniere.size(), size_t{3}); // nur geprüft
}

void TestNetzteile::adresseVonHand()
{
    const auto pruefe = [](const char *t) {
        const Handadresse a = zerlegeAdresse(QString::fromLatin1(t), 4711);
        return QStringLiteral("%1|%2").arg(a.rechner).arg(a.port);
    };
    QCOMPARE(pruefe("192.168.1.20"), QStringLiteral("192.168.1.20|4711"));
    QCOMPARE(pruefe("192.168.1.20:5000"), QStringLiteral("192.168.1.20|5000"));
    QCOMPARE(pruefe("rechner:abc"), QStringLiteral("rechner|0")); // ungültig
    QCOMPARE(pruefe(":5000"), QStringLiteral(":5000|4711"));
}

void TestNetzteile::vorwahlDerSuchliste()
{
    const QString a = QStringLiteral("a"), b = QStringLiteral("b"), c = QStringLiteral("c");
    QCOMPARE(suchvorwahl({a}, {}), 0);
    QCOMPARE(suchvorwahl({a, b}, {}), -1);
    QCOMPARE(suchvorwahl({a, b, c}, b), 1);
    QCOMPARE(suchvorwahl({c}, b), -1); // gewählte ist verschwunden: nicht still eine andere
    QCOMPARE(suchvorwahl({}, {}), -1);
    Netzziel z;
    z.kennung = a;
    z.hauptrechner = b;
    z.adresse = c;
    z.port = 7;
    const QString s = suchschluessel(z);
    z.hauptrechner = c; // dieselbe Veranstaltung an einem zweiten Hauptrechner
    QVERIFY(suchschluessel(z) != s);
}

void TestNetzteile::schrittDerAutomatik()
{
    Netzschrittlage l;
    QCOMPARE(netzschritt(l), Netzschritt::ErstSpeichern);
    l.gespeichert = true;
    QCOMPARE(netzschritt(l), Netzschritt::ErstSpeichern); // ohne Kennung
    l.kennung = QStringLiteral("v1");
    QCOMPARE(netzschritt(l), Netzschritt::Bereitstellen);
    l.gespeichert = false; // neu angelegt, noch ohne Datei
    QCOMPARE(netzschritt(l), Netzschritt::ErstSpeichern);
    l.gespeichert = true;
    l.nichtVonSelbst = QStringLiteral("v2");
    QCOMPARE(netzschritt(l), Netzschritt::Bereitstellen);
    l.nichtVonSelbst = l.kennung;
    QCOMPARE(netzschritt(l), Netzschritt::NichtVonSelbst);
    l.vonSelbst = false;
    QCOMPARE(netzschritt(l), Netzschritt::Abgeschaltet);
    l.auswahl = true; // geschlossen beendet auch eine Bereitstellung von Hand
    QCOMPARE(netzschritt(l), Netzschritt::Geschlossen);
}

void TestNetzteile::ampelUndStatusHauptrechner()
{
    QCOMPARE(statusText(Netzlage()), QStringLiteral("Netz: aus"));
    QCOMPARE(ampelVon(Netzlage()), netz::Ampelfarbe::Rot);

    Netzlage l = alsHauptrechner();
    QCOMPARE(ampelVon(l), netz::Ampelfarbe::Gruen);
    l.arbeitsplaetze->append({QStringLiteral("a"), QStringLiteral("Kasse"), {}});
    l.sperren = {sperre(1, QStringLiteral("a")), sperre(3, QStringLiteral("a")), sperre(0, QStringLiteral("a"), kSperreFlaechen), sperre(2, QStringLiteral("ich"))};
    const QString t = statusText(l);
    QVERIFY2(t.startsWith(QStringLiteral("Hauptrechner · Pokal · 1 Arbeitsplatz")), qPrintable(t));
    QVERIFY2(t.contains(QStringLiteral("2 Turnier(e) an Arbeitsplätzen")) && t.contains(QStringLiteral("1 Stammdatenbereich(e)")), qPrintable(t));

    Netzlage zwei = l;
    zwei.imNetz << hauptrechner(QStringLiteral("anderer"), 6);
    QCOMPARE(ampelVon(zwei), netz::Ampelfarbe::Gelb);
    QVERIFY(statusText(zwei).contains(QStringLiteral("KONFLIKT: auch „Rechner anderer“ ist Hauptrechner")));

    // Der andere nimmt nichts mehr an: Er ist abgelöst, kein Konflikt. Nur ein früher bereitgestellter zählt.
    Netzlage alt = l;
    alt.imNetz << hauptrechner(QStringLiteral("alter"), 4, false);
    QCOMPARE(ampelVon(alt), netz::Ampelfarbe::Gelb);
    QVERIFY(weitereHauptrechner(alt).isEmpty());
    QVERIFY(statusText(alt).contains(QStringLiteral("hat „Rechner alter“ abgelöst")));
    alt.eigeneAmtszeit = 4;
    QVERIFY(abgeloesteHauptrechner(alt).isEmpty());

    l.rolle = netz::Rolle::Konflikt;
    QVERIFY(statusText(l).endsWith(QStringLiteral("KONFLIKT: zweiter Hauptrechner")));
}

void TestNetzteile::statusArbeitsplatz()
{
    Netzlage l = alsArbeitsplatz();
    QCOMPARE(statusText(l), QStringLiteral("Arbeitsplatz · Pokal · Hauptrechner „Saal“"));
    l.nichtUebertragen = 2;
    QVERIFY(statusText(l).endsWith(QStringLiteral(" · 2 Eingabe(n) nicht übertragen")));
    l.ampel = netz::Ampelfarbe::Rot;
    QVERIFY(statusText(l).contains(QStringLiteral("warten auf Verbindung")));
    l.ampel = netz::Ampelfarbe::Gruen;
    l.imNetz << hauptrechner(QStringLiteral("anderer"), 6);
    QCOMPARE(weitereHauptrechner(l).size(), 1);
    // Ohne Automat gilt das Ziel; mit von Hand eingegebener Adresse ist der eigene Hauptrechner noch unbekannt.
    l.gefolgt.reset();
    QCOMPARE(weitereHauptrechner(l).size(), 1);
    l.ziel.hauptrechner.clear();
    QVERIFY(weitereHauptrechner(l).isEmpty());
}

void TestNetzteile::konflikttext()
{
    Netzlage l = alsHauptrechner();
    QVERIFY(konfliktText(l).isEmpty());
    l.imNetz << hauptrechner(QStringLiteral("anderer"), 6);
    QVERIFY(konfliktText(l).startsWith(QStringLiteral("Auch „Rechner anderer“ (10.0.0.6) kündigt „Pokal“")));
    Netzlage alt = alsHauptrechner();
    alt.imNetz << hauptrechner(QStringLiteral("alter"), 4, false);
    QCOMPARE(konfliktText(alt), abloesungText(alt));
    QVERIFY(abloesungText(alt).startsWith(QStringLiteral("Dieser Rechner hat „Rechner alter“ (10.0.0.4) als Hauptrechner")));

    l.rolle = netz::Rolle::Konflikt;
    l.andere = {hauptrechner(QStringLiteral("anderer"), 6)};
    QVERIFY(konfliktText(l).startsWith(QStringLiteral("Für „Pokal“ sind zwei Hauptrechner aktiv: „Rechner anderer“ (10.0.0.6) und dieser Rechner.")));
    l.hoechsteAmtszeit = 6;
    QVERIFY(konfliktText(l).contains(QStringLiteral("dieser Rechner nimmt keine Änderungen mehr an")));
    l.nimmtTeil = false;
    QVERIFY(konfliktText(l).isEmpty());
}

void TestNetzteile::rechnerlisteHauptrechner()
{
    const Veranstaltung v = probe();
    QVERIFY(rechnerliste(Netzlage(), &v).isEmpty());
    Netzlage l = alsHauptrechner();
    l.eigenerStand = 12;
    l.arbeitsplaetze = QList<Netzlage::Platz>{{QStringLiteral("a"), QStringLiteral("Kasse"), QStringLiteral("0.9")}, {QStringLiteral("b"), QStringLiteral("Saal"), {}}};
    l.sperren = {sperre(1, QStringLiteral("ich")), sperre(2, QStringLiteral("a")), sperre(0, QStringLiteral("weg"), kSperreFlaechen)};
    l.sperren[1].haengend = true;
    const auto z = rechnerliste(l, &v);
    QCOMPARE(z.size(), 4);
    QCOMPARE(z[0].name, QStringLiteral("Büro (dieser Rechner)"));
    QVERIFY(z[0].zustand.endsWith(QStringLiteral(" · bearbeitet: Erstes")));
    QCOMPARE(z[0].stand, QStringLiteral("12"));
    QCOMPARE(z[1].zustand, QStringLiteral("verbunden · bearbeitet: Zweites (hängt)"));
    QVERIFY(z[1].andereVersion);
    QCOMPARE(z[2].zustand, QStringLiteral("verbunden"));
    QVERIFY(!z[2].andereVersion); // unbekannte Version
    QCOMPARE(z[3].name, QStringLiteral("Platz weg"));
    QCOMPARE(z[3].zustand, QStringLiteral("nicht verbunden · hält: Flächen (verfällt nach 30 s)"));
}

void TestNetzteile::rechnerlisteArbeitsplatz()
{
    Netzlage l = alsArbeitsplatz();
    l.programmHauptrechner = QStringLiteral("2.0");
    l.standHauptrechner = 8;
    l.imNetz << hauptrechner(QStringLiteral("anderer"), 6);
    auto z = rechnerliste(l, nullptr);
    QCOMPARE(z.size(), 3);
    QVERIFY(z[0].andereVersion && z[0].konflikt);
    QCOMPARE(z[1].name, QStringLiteral("Saal"));
    QCOMPARE(z[1].zustand, QStringLiteral("verbunden"));
    QCOMPARE(z[1].stand, QStringLiteral("8"));
    QCOMPARE(z[2].name, QStringLiteral("Rechner anderer"));
    // Denselben nennt auch der Automat: nur eine Zeile.
    l.andere = {hauptrechner(QStringLiteral("anderer"), 6)};
    QCOMPARE(rechnerliste(l, nullptr).size(), 3);
    l.hauptrechnerName.clear();
    l.angemeldet = false;
    l.standHauptrechner.reset();
    z = rechnerliste(l, nullptr);
    QCOMPARE(z[1].name, QStringLiteral("10.0.0.5"));
    QCOMPARE(z[1].zustand, QStringLiteral("nicht verbunden"));
    QCOMPARE(z[1].stand, QStringLiteral("–"));
}

void TestNetzteile::ablagePfade()
{
    QTemporaryDir dir;
    const Netzablage a(dir.path(), QStringLiteral("v-1")), andere(dir.path(), QStringLiteral("v-2"));
    // Die Namen stehen auf der Platte: Ein anderes Programm desselben Rechners muss sie wiederfinden.
    const QString anfang = dir.path() + QStringLiteral("/laufend/") + QString::fromLatin1(QCryptographicHash::hash("v-1", QCryptographicHash::Sha256).toHex().left(16));
    QCOMPARE(a.laufend(7), anfang + QStringLiteral("-7.json"));
    QCOMPARE(a.kopfLaufend(kSperreFlaechen), anfang + QStringLiteral("-kopf-flaechen.json"));
    QVERIFY(a.bestaetigt(7).endsWith(QStringLiteral("-7.json")) && a.bestaetigt(7).contains(QStringLiteral("/bestaetigt/")));
    QVERIFY(a.kopfverlauf().endsWith(QStringLiteral("-kopf.json")));
    QVERIFY(a.merkliste(QStringLiteral("checkin")).pfad().endsWith(QStringLiteral("-checkin.jsonl")));

    QDir(dir.path()).mkpath(QStringLiteral("laufend"));
    const QJsonObject inhalt{{QStringLiteral("x"), 1}};
    for (const QString &p : {a.laufend(7), a.kopfLaufend(kSperreFlaechen), andere.laufend(8)})
        QVERIFY(schreibeGeschuetzt(p, kompakt(inhalt)));
    QCOMPARE(liesObjekt(a.laufend(7)), inhalt);
    QVERIFY(liesObjekt(a.laufend(99)).isEmpty());
    const auto l = a.laufende();
    QCOMPARE(l.size(), 2);
    QCOMPARE(l[0].turnier, 7);
    QCOMPARE(l[1].turnier, 0);
    QCOMPARE(l[1].bereich, kSperreFlaechen);
#ifndef Q_OS_WIN
    QVERIFY(!(QFile::permissions(a.laufend(7)) & (QFileDevice::ReadGroup | QFileDevice::ReadOther)));
#endif
    QString fehler;
    QVERIFY(!schreibeGeschuetzt(dir.path() + QStringLiteral("/gibtsnicht/x.json"), "{}", &fehler));
    QVERIFY(!fehler.isEmpty());
}

void TestNetzteile::merkliste()
{
    QTemporaryDir dir;
    const Netzablage a(dir.path(), QStringLiteral("v-1"));
    const Merkliste m = a.merkliste(QStringLiteral("checkin"));
    QVERIFY(!m.lies()); // gibt es noch nicht
    const auto eintrag = [](int nr, int tage) {
        return QJsonObject{{QStringLiteral("nr"), nr}, {QStringLiteral("zeit"), QDateTime::currentDateTimeUtc().addDays(-tage).toString(Qt::ISODate)}};
    };
    QVERIFY(m.haengeAn(eintrag(1, 0)));
    QVERIFY(m.haengeAn(eintrag(2, 8))); // zu alt
    QFile f(m.pfad());
    QVERIFY(f.open(QIODevice::Append));
    f.write("{\"nr\":3,\"ze\n"); // beim Absturz halb geschrieben
    f.close();
    QVERIFY(m.haengeAn(eintrag(4, 1)));
    auto l = m.lies();
    QVERIFY(l);
    QCOMPARE(l->size(), 2);
    QCOMPARE(l->at(1).value(QStringLiteral("nr")).toInt(), 4);
    QVERIFY(m.schreibe({l->at(1)}));
    l = m.lies();
    QCOMPARE(l->size(), 1);

    // Aufräumen trifft nur Altes und nur die eigene Art.
    const QString stand = a.bestaetigt(1);
    QVERIFY(schreibeGeschuetzt(stand, "{}"));
    for (const QString &p : {m.pfad(), stand}) {
        QFile alt(p);
        QVERIFY(alt.open(QIODevice::ReadWrite));
        QVERIFY(alt.setFileTime(QDateTime::currentDateTime().addDays(-9), QFileDevice::FileModificationTime));
    }
    a.raeumeBestaetigteAuf();
    QVERIFY(!QFile::exists(stand));
    QVERIFY(QFile::exists(m.pfad()));
    a.raeumeMerklistenAuf();
    QVERIFY(!QFile::exists(m.pfad()));
}

void TestNetzteile::aeltererStand()
{
    const QString v = QStringLiteral("v-1"), erste = QStringLiteral("1@a"), zweite = QStringLiteral("2@b");
    const auto niemand = [](int) { return false; };
    const auto stand = [](const QJsonObject &teil) { return Empfangsverlauf::Stand{nachJson(probe()), {{1, teil}}}; };
    const QJsonObject leer = turnierTeil(turnier(1, "T"));
    Turnier t = turnier(1, "T");
    t.runden.emplace_back();
    const QJsonObject weiter = turnierTeil(t);

    Empfangsverlauf e;
    QVERIFY(!e.kennt(v));
    QVERIFY(e.merke(v, erste, stand(leer), {}, true, niemand).isEmpty());
    QVERIFY(e.merke(v, erste, stand(weiter), {1}, false, niemand).isEmpty());
    QVERIFY(e.kennt(v));
    // Dieselbe Bereitstellung nimmt die Runde zurück: gewollt.
    Empfangsverlauf gewollt = e;
    QVERIFY(gewollt.merke(v, erste, stand(leer), {}, true, niemand).isEmpty());
    // Eine andere hat sie nicht: ältere Fassung. Was hier geführt wird, meldet sich anders.
    Empfangsverlauf gefuehrt = e;
    QVERIFY(gefuehrt.merke(v, zweite, stand(leer), {}, true, [](int id) { return id == 1; }).isEmpty());
    Empfangsverlauf andere = e;
    QVERIFY(andere.merke(QStringLiteral("v-2"), zweite, stand(leer), {}, true, niemand).isEmpty());
    const auto aelter = e.merke(v, zweite, stand(leer), {}, true, niemand);
    QCOMPARE(aelter.size(), 1);
    QCOMPARE(aelter[0].turnier, 1);
    QCOMPARE(aelter[0].teil, weiter);
    QCOMPARE(aelter[0].starter.size(), 1);
    QCOMPARE(aelter[0].frueher, (QStringList{vergleichssumme(leer), vergleichssumme(weiter)}));
    // Danach ein neuerer: nichts zu melden.
    QVERIFY(e.merke(v, QStringLiteral("3@c"), stand(weiter), {}, true, niemand).isEmpty());
}

void TestNetzteile::vermissteZahlungen()
{
    const QString v = QStringLiteral("v-1");
    const auto niemand = [](int) { return false; };
    Veranstaltung mit = probe();
    Zahlung z;
    z.kennung = "z1";
    z.starterId = 1;
    z.betrag = 1500;
    mit.zahlungen.push_back(z);
    Empfangsverlauf e;
    e.merke(v, QStringLiteral("1@a"), {nachJson(mit), {}}, {}, true, niemand);
    e.merke(v, QStringLiteral("2@b"), {nachJson(probe()), {}}, {}, true, niemand);
    QCOMPARE(e.vermissteZahlungen().size(), 1);
    QCOMPARE(e.vermissteZahlungen()[0].value(QStringLiteral("starter")).toArray().size(), 1);
    e.vergissVermisste();
    QVERIFY(e.vermissteZahlungen().isEmpty());
    QVERIFY(e.kennt(v));
}

namespace {
Kopfverlauf::Ausschnitt ausschnitt(const char *titel) { return {QStringLiteral("veranstaltung"), {{QStringLiteral("titel"), QLatin1String(titel)}}}; }
// Liefert, was gesichert wurde.
struct Sicherung {
    QStringList l;
    bool gelingt = true;
    Kopfverlauf::Sichern ruf()
    {
        return [this](const QString &b, const QJsonObject &o) { l << b + u':' + o.value(QStringLiteral("titel")).toString(); return gelingt; };
    }
};
} // namespace

void TestNetzteile::kopfverlaufAeltererStand()
{
    Kopfverlauf k;
    Sicherung s;
    QVERIFY(k.vergleiche(QStringLiteral("1/a"), {ausschnitt("A")}, s.ruf()));
    QVERIFY(!k.vergleiche(QStringLiteral("1/a"), {ausschnitt("A")}, s.ruf())); // nichts neu
    QVERIFY(k.vergleiche(QStringLiteral("1/a"), {ausschnitt("B")}, s.ruf()));
    QVERIFY(k.vergleiche(QStringLiteral("1/a"), {ausschnitt("C")}, s.ruf()));
    QVERIFY(k.vergleiche(QStringLiteral("1/a"), {ausschnitt("B")}, s.ruf())); // dieselbe Bereitstellung: Absicht
    QVERIFY(k.vergleiche(QStringLiteral("2/b"), {ausschnitt("D")}, s.ruf())); // unbekannt: neuer
    QCOMPARE(s.l, QStringList());
    // Das Sichern misslingt: Die nächste Bereitstellung versucht es wieder.
    s.gelingt = false;
    QVERIFY(k.vergleiche(QStringLiteral("3/c"), {ausschnitt("A")}, s.ruf()));
    s.gelingt = true;
    QVERIFY(k.vergleiche(QStringLiteral("4/d"), {ausschnitt("A")}, s.ruf()));
    QCOMPARE(s.l, (QStringList{QStringLiteral("veranstaltung:D"), QStringLiteral("veranstaltung:D")}));
    // Danach gilt A. Geht es wieder zu einem neueren Stand, ist nichts zu melden.
    QVERIFY(k.vergleiche(QStringLiteral("5/e"), {ausschnitt("C")}, s.ruf()));
    QCOMPARE(s.l.size(), 2);
}

void TestNetzteile::kopfverlaufDatei()
{
    QTemporaryDir ordner;
    const QString pfad = ordner.filePath(QStringLiteral("neu/kopf.json")), v = QStringLiteral("v-1");
    Sicherung s;
    Kopfverlauf k;
    k.lade(v, pfad);
    k.vergleiche(QStringLiteral("1/a"), {ausschnitt("A")}, s.ruf());
    QVERIFY(k.schreibe(pfad)); // noch kein früherer Stand
    QVERIFY(!QFile::exists(pfad));
    k.vergleiche(QStringLiteral("1/a"), {ausschnitt("B")}, s.ruf());
    QVERIFY(k.schreibe(pfad));
    const QJsonObject datei = liesObjekt(pfad), b = datei.value(QStringLiteral("bereiche")).toObject().value(QStringLiteral("veranstaltung")).toObject();
    QCOMPARE(datei.value(QStringLiteral("bereitstellung")).toString(), QStringLiteral("1/a"));
    QCOMPARE(b.value(QStringLiteral("stand")).toObject(), ausschnitt("B").teil);
    QCOMPARE(b.value(QStringLiteral("verlauf")).toArray(), QJsonArray{kurzsumme(ausschnitt("A").teil)});
    // Nach einem Neustart.
    Kopfverlauf neu;
    neu.lade(v, pfad);
    neu.vergleiche(QStringLiteral("2/b"), {ausschnitt("A")}, s.ruf());
    QCOMPARE(s.l, QStringList{QStringLiteral("veranstaltung:B")});
    // Älter als sieben Tage zählt nicht mehr.
    QFile f(pfad);
    QVERIFY(f.open(QIODevice::ReadWrite) && f.setFileTime(QDateTime::currentDateTime().addDays(-8), QFileDevice::FileModificationTime));
    f.close();
    Kopfverlauf alt;
    alt.lade(v, pfad);
    alt.vergleiche(QStringLiteral("2/b"), {ausschnitt("A")}, s.ruf());
    QCOMPARE(s.l.size(), 1);
    // Andere Veranstaltung: von vorn. Vergessen entfernt die Datei.
    neu.lade(QStringLiteral("v-2"), ordner.filePath(QStringLiteral("fehlt.json")));
    QVERIFY(!neu.merkeBestaetigt(QStringLiteral("v-2"), QStringLiteral("2/b"), ausschnitt("C")));
    k.vergiss();
    QVERIFY(k.schreibe(pfad));
    QVERIFY(!QFile::exists(pfad));
}

void TestNetzteile::kopfverlaufBestaetigt()
{
    const QString v = QStringLiteral("v-1"), hier = QStringLiteral("1/a");
    Sicherung s;
    Kopfverlauf k;
    k.lade(v, QStringLiteral("/gibt/es/nicht"));
    QVERIFY(!k.merkeBestaetigt(v, {}, ausschnitt("B"))); // noch nichts empfangen
    k.vergleiche(hier, {ausschnitt("A")}, s.ruf());
    QVERIFY(!k.merkeBestaetigt(v, QStringLiteral("2/b"), ausschnitt("B")));
    QVERIFY(!k.merkeBestaetigt(QStringLiteral("v-2"), hier, ausschnitt("B")));
    QVERIFY(!k.merkeBestaetigt(v, hier, ausschnitt("A")));
    QVERIFY(k.merkeBestaetigt(v, hier, ausschnitt("B")));
    QVERIFY(!k.merkeBestaetigt(v, hier, ausschnitt("A"))); // hatte er schon
    // Der Hauptrechner fällt aus, bevor er B verteilt.
    k.vergleiche(QStringLiteral("2/b"), {ausschnitt("A")}, s.ruf());
    QCOMPARE(s.l, QStringList{QStringLiteral("veranstaltung:B")});
}

void TestNetzteile::checkinVergleich()
{
    Veranstaltung v = probe();
    v.turniere[1].meldungen[0].anwesenheit = Anwesenheit::Anwesend;
    const Vergleichsstand s = vergleichsstand(v);
    const auto da = Anwesenheit::Anwesend;
    // Fehlt dort, ist dort, und: Die Datei nennt den Auftrag schon, also ist die Änderung danach Absicht.
    auto erg = vergleicheCheckins({gemerkterCheckin("fehlt", 1, da, 5, 8), gemerkterCheckin("da", 2, da, 5, 9)}, s);
    QCOMPARE(erg.fehlend.size(), 1);
    QCOMPARE(erg.fehlend[0].toObject().value(QStringLiteral("kennung")).toString(), QStringLiteral("fehlt"));
    QCOMPARE(erg.bleiben.size(), 1);
    QCOMPARE(erg.bleiben[0].value(QStringLiteral("gesehen")).toString(), QStringLiteral("9"));
    erg = vergleicheCheckins({gemerkterCheckin("alt", 1, da, 5, 7)}, s);
    QVERIFY(erg.fehlend.isEmpty());
    QCOMPARE(erg.bleiben.size(), 1);
    // Nur die letzte Buchung gilt, die überholte entfällt ganz.
    erg = vergleicheCheckins({gemerkterCheckin("erst", 1, da, 5, 8), gemerkterCheckin("dann", 1, Anwesenheit::Offen, 5, 9)}, s);
    QVERIFY(erg.fehlend.isEmpty());
    QCOMPARE(erg.bleiben.size(), 1);
}

void TestNetzteile::zahlungsvergleich()
{
    Veranstaltung v = probe();
    Zahlung z;
    z.kennung = "da";
    z.starterId = 1;
    z.betrag = 1500;
    v.zahlungen.push_back(z);
    const Vergleichsstand s = vergleichsstand(v);
    auto erg = vergleicheZahlungen({gemerkteZahlung("da"), gemerkteZahlung("eigene")}, {gemerkteZahlung("fremde"), gemerkteZahlung("eigene")}, {}, s);
    QCOMPARE(erg.fehlend.size(), 2); // „eigene“ nur einmal
    QCOMPARE(erg.eigene, 1);
    QCOMPARE(erg.starter.size(), 1);
    QCOMPARE(erg.bleiben.size(), 1);
    erg = vergleicheZahlungen({gemerkteZahlung("eigene")}, {}, {QStringLiteral("eigene")}, s);
    QVERIFY(erg.fehlend.isEmpty());
    // Zahlung und Rücknahme heben sich auf.
    erg = vergleicheZahlungen({gemerkteZahlung("x"), gemerkteZahlung("y", "x")}, {}, {}, s);
    QVERIFY(erg.fehlend.isEmpty());
    QCOMPARE(erg.bleiben.size(), 2);
    // Vom jetzigen Hauptrechner bestätigt: nur noch nicht im angewandten Stand.
    QJsonObject eben = gemerkteZahlung("eben");
    eben.insert(QStringLiteral("bereitstellung"), s.bereitstellung);
    QVERIFY(vergleicheZahlungen({eben}, {}, {}, s).fehlend.isEmpty());
}

void TestNetzteile::turnierlistenvergleich()
{
    const auto gemerkt = [](int id, const char *titel) { return QJsonObject{{QStringLiteral("turnier"), turnierTeil(turnier(id, titel))}}; };
    const Veranstaltung v = probe();
    Vergleichsstand s = vergleichsstand(v);
    auto erg = vergleicheTurnierliste({gemerkt(1, "Erstes"), gemerkt(3, "Fehlt")}, s);
    QCOMPARE(erg.titel, QStringList{QStringLiteral("Fehlt")});
    QCOMPARE(erg.reihe, (QJsonArray{1, 2, 3}));
    QCOMPARE(erg.neu.keys(), QStringList{QStringLiteral("3")});
    QCOMPARE(erg.bleiben.size(), 1);
    // Die Datei kennt es von diesem Rechner: dort später gelöscht.
    s.netzstand.insert(QStringLiteral("staende"), QJsonObject{{QStringLiteral("3"), QJsonObject{{QStringLiteral("ich"), QStringLiteral("x")}}}});
    erg = vergleicheTurnierliste({gemerkt(3, "Fehlt")}, s);
    QVERIFY(erg.neu.isEmpty());
    QCOMPARE(erg.bleiben.size(), 1);
}

QTEST_GUILESS_MAIN(TestNetzteile)
#include "tst_netzteile.moc"
