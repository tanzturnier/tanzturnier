// Selbsttest des Vorlageneditors und der Vorlagen (Teil von --video-beispiele).
// Bedient den Editor ohne Maus, schreibt Bildschirmfotos und prüft, was sich
// rechnen lässt: Rundlauf der Datei, unveränderter Auslieferungszustand,
// Rückgängig, Erkennung halbdurchsichtiger Einblendungen, Bewegungsbögen.
#include "videoeditor.h"

#include "demo.h"
#include "grafikordnerdialog.h"
#include "videosaetze.h"
#include "videosignalzeile.h"

#include <QAbstractButton>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QMouseEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QTabBar>
#include <QTabWidget>
#include <QUndoStack>

namespace tz {

namespace {

QImage zeichne(const Videoszene &s, const Videogestaltung &g, double ms = -1)
{
    QImage b(960, 540, QImage::Format_ARGB32_Premultiplied);
    b.fill(Qt::transparent);
    QPainter p(&b);
    Videogestaltung h = g;
    h.hintergrund = Videohintergrund::Durchsichtig;
    if (ms < 0)
        zeichneVideoszene(p, b.rect(), s, h);
    else
        zeichneVideouebergang(p, b.rect(), Videoszene(), s, ms, h);
    return b;
}

int gedeckt(const QImage &b)
{
    int n = 0;
    for (int y = 0; y < b.height(); y += 2)
        for (int x = 0; x < b.width(); x += 2)
            n += qAlpha(b.pixel(x, y)) > 0;
    return n;
}

} // namespace

int pruefeVideoEditor(const QString &ordner, QStringList *bericht)
{
    int fehler = 0;
    const auto pruefe = [&](bool ok, const QString &text) {
        if (ok)
            return;
        ++fehler;
        if (bericht)
            *bericht << QStringLiteral("Vorlage: ") + text;
    };
    QDir().mkpath(ordner);
    const Videogestaltung basis;

    // 1. Eine Vorlage ohne eigenes Layout und mit dem Stil der Auslieferung ändert kein Bild;
    //    auch der Baustein in voller Größe nicht.
    auto leer = std::make_shared<Videovorlage>();
    leer->kennung = QStringLiteral("leer");
    auto baustein = std::make_shared<Videovorlage>(*leer);
    baustein->kennung = QStringLiteral("baustein");
    for (const Videobild b : alleVideobilder())
        baustein->layouts.insert(static_cast<int>(b), bausteinlayout());
    for (const Videobild b : alleVideobilder()) {
        const Videoszene s = videoBeispielszene(b);
        pruefe(!(s == Videoszene()), QStringLiteral("keine Beispielszene für %1").arg(videobildName(b)));
        const QImage ohne = zeichne(s, basis);
        pruefe(zeichne(mitVorlage(s, leer), mitStil(basis, leer.get())) == ohne,
               QStringLiteral("%1: Vorlage ohne Layout ändert das Bild").arg(videobildName(b)));
        pruefe(zeichne(mitVorlage(s, baustein), mitStil(basis, baustein.get())) == ohne,
               QStringLiteral("%1: Baustein in voller Größe ändert das Bild").arg(videobildName(b)));
        const double halb = videouebergangDauer(Videoszene(), s) / 2;
        pruefe(zeichne(mitVorlage(s, baustein), basis, halb) == zeichne(s, basis, halb),
               QStringLiteral("%1: Baustein ändert den Auftritt").arg(videobildName(b)));
        // 2. Aus Elementen nachgebaut: zeichnet etwas, auch mit langen Namen, und der Auftritt endet im Standbild.
        auto elemente = std::make_shared<Videovorlage>(*leer);
        elemente->kennung = QStringLiteral("elemente");
        elemente->layouts.insert(static_cast<int>(b), elementlayout(b));
        pruefe(!elemente->layouts.value(static_cast<int>(b)).elemente.isEmpty(), QStringLiteral("%1: leeres Elementlayout").arg(videobildName(b)));
        for (const bool lang : {false, true}) {
            const Videoszene e = mitVorlage(videoBeispielszene(b, lang), elemente);
            const QImage bild = zeichne(e, basis);
            pruefe(gedeckt(bild) > 500, QStringLiteral("%1: Elementlayout zeichnet nichts").arg(videobildName(b)));
            const double dauer = videouebergangDauer(Videoszene(), e);
            pruefe(dauer > 0 && dauer < 8000, QStringLiteral("%1: Auftritt dauert %2 ms").arg(videobildName(b)).arg(dauer));
            pruefe(zeichne(e, basis, dauer) == bild, QStringLiteral("%1: Auftritt endet nicht im Standbild").arg(videobildName(b)));
            pruefe(gedeckt(zeichne(e, basis, 0)) < gedeckt(bild), QStringLiteral("%1: Auftritt beginnt nicht leer").arg(videobildName(b)));
            // Die mitgelieferten Elementlayouts müssen auch über eine Key-Farbe gehen.
            if (!lang) {
                int teil = 0;
                QPoint wo;
                for (int y = 0; y < bild.height(); ++y)
                    for (int x = 0; x < bild.width(); ++x)
                        if (const int a = qAlpha(bild.pixel(x, y)); a != 0 && a != 255) {
                            if (!teil++)
                                wo = QPoint(x * 2, y * 2);
                        }
                pruefe(teil == 0, QStringLiteral("%1: Elementlayout ist halbdurchsichtig (%2 Bildpunkte, zuerst bei %3/%4)")
                                      .arg(videobildName(b)).arg(teil).arg(wo.x()).arg(wo.y()));
                pruefe(!layoutBlendet(elemente->layouts.value(static_cast<int>(b))), QStringLiteral("%1: Elementlayout blendet").arg(videobildName(b)));
                pruefe(!videoBrauchtAlpha(e, basis), QStringLiteral("%1: Elementlayout ist in der Bewegung halbdurchsichtig").arg(videobildName(b)));
                pruefe(vorlagenmaengel(e).isEmpty(), QStringLiteral("%1: Elementlayout hat Mängel: %2").arg(videobildName(b), vorlagenmaengel(e).join(QLatin1Char(' '))));
                pruefe(s.form == videoformVon(b), QStringLiteral("%1: Beispielszene hat eine andere Form als ihr Layout").arg(videobildName(b)));
            }
            if (!lang)
                bild.save(QDir(ordner).filePath(QStringLiteral("vorlage-elemente-%1.png").arg(videobildKennung(b))));
            const double ab = videouebergangDauer(e, Videoszene());
            QImage ende(960, 540, QImage::Format_ARGB32_Premultiplied);
            ende.fill(Qt::transparent);
            QPainter p(&ende);
            Videogestaltung h = basis;
            h.hintergrund = Videohintergrund::Durchsichtig;
            zeichneVideouebergang(p, ende.rect(), e, Videoszene(), ab, h);
            p.end();
            pruefe(gedeckt(ende) == 0, QStringLiteral("%1: nach dem Abgang bleibt etwas stehen").arg(videobildName(b)));
        }
    }

    // 2a. Podest aus Elementen: Bronze zuerst, der Sieger zuletzt. Große Felder (Kacheln) bleiben beim Baustein.
    {
        auto v = std::make_shared<Videovorlage>(*leer);
        v->kennung = QStringLiteral("podest");
        v->layouts.insert(static_cast<int>(Videobild::Podest), elementlayout(Videobild::Podest));
        v->layouts.insert(static_cast<int>(Videobild::Einteilung), elementlayout(Videobild::Einteilung));
        const Videoszene podest = mitVorlage(videoBeispielszene(Videobild::Podest), v);
        const double dauer = videouebergangDauer(Videoszene(), podest);
        bool bronzeZuerst = false;
        for (double t = 50; t < dauer && !bronzeZuerst; t += 50) {
            const QImage bild = zeichne(podest, basis, t);
            const auto gedecktIn = [&bild](int x0, int x1) {
                int n = 0;
                for (int y = 215; y < 505; y += 2) // nur die Karten, nicht der Kopf darüber
                    for (int x = x0; x < x1; x += 2)
                        n += qAlpha(bild.pixel(x, y)) > 0;
                return n;
            };
            // Die Karten stehen nebeneinander: links der Sieger, rechts Platz 3 (Raster halbiert).
            const int links = gedecktIn(48, 328), rechts = gedecktIn(630, 910);
            if (links > 0 && rechts == 0) {
                pruefe(false, QStringLiteral("Podest aus Elementen zeigt den Sieger vor Platz 3 (bei %1 ms)").arg(t));
                break;
            }
            bronzeZuerst = rechts > 0 && links == 0;
        }
        pruefe(bronzeZuerst, QStringLiteral("Podest aus Elementen: Platz 3 tritt nicht vor dem Sieger auf"));
        Videoszene gross = videoBeispielszene(Videobild::Einteilung);
        gross.form = Videoform::Nummern;
        for (int i = 0; i < 30; ++i)
            gross.nummern << QString::number(100 + i);
        pruefe(!layoutDer(mitVorlage(gross, v)), QStringLiteral("Elementlayout der Einteilung gilt auch für die Kacheln großer Felder"));
        pruefe(zeichne(mitVorlage(gross, v), basis) == zeichne(gross, basis), QStringLiteral("großes Feld sieht mit Elementlayout anders aus"));
        // Vorlagenwechsel: Das alte Bild geht in seinen Farben.
        auto rot = std::make_shared<Videovorlage>(*leer);
        rot->kennung = QStringLiteral("rot");
        rot->stil.balkenVon = QColor(140, 0, 30);
        rot->stil.balkenBis = QColor(200, 30, 60);
        const Videoszene paar = videoBeispielszene(Videobild::Paar);
        const auto uebergang = [&](const Videoszene &von, const Videoszene &nach, double ms) {
            QImage b(960, 540, QImage::Format_ARGB32_Premultiplied);
            b.fill(Qt::transparent);
            QPainter p(&b);
            Videogestaltung h = basis;
            h.hintergrund = Videohintergrund::Durchsichtig;
            zeichneVideouebergang(p, b.rect(), von, nach, ms, h);
            return b;
        };
        pruefe(uebergang(mitVorlage(paar, leer), mitVorlage(Videoszene(), rot), 0) == uebergang(mitVorlage(paar, leer), Videoszene(), 0),
               QStringLiteral("Abgang nimmt die Farben der neuen Vorlage"));
        pruefe(uebergang(mitVorlage(paar, leer), mitVorlage(paar, rot), 0) == zeichne(mitVorlage(paar, leer), basis),
               QStringLiteral("dasselbe Paar mit neuem Stil schaltet hart um"));
        pruefe(zeichne(mitVorlage(paar, rot), basis) != zeichne(paar, basis), QStringLiteral("Stil der Vorlage wirkt nicht"));
        // Unbekannte Elementart, halbdurchsichtige Stilfarbe, überlange Bewegung in einer Datei.
        QByteArray text = vorlageAlsText(*v);
        text.replace("\"art\":\"flaeche\"", "\"art\":\"hologramm\"");
        text.replace("\"balkenVon\":\"#", "\"balkenVon\":\"#80");
        Videovorlage gelesen;
        pruefe(vorlageAusText(text, gelesen), QStringLiteral("Vorlage mit unbekannter Elementart abgewiesen"));
        bool flaeche = false;
        for (const Vorlagenlayout &l : std::as_const(gelesen.layouts))
            for (const Vorlagenelement &e : l.elemente)
                flaeche = flaeche || e.art == Elementart::Flaeche;
        pruefe(!flaeche, QStringLiteral("unbekannte Elementart wird zur Fläche"));
        pruefe(gelesen.stil.balkenVon.alpha() == 255, QStringLiteral("halbdurchsichtige Stilfarbe angenommen"));
        // Was diese Fassung nicht lesen kann, bleibt in der Veranstaltung.
        Veranstaltung x;
        x.videovorlagen.push_back({"neu", "Von morgen", R"({"art":"tanzturnier-videovorlage","format":99})"});
        pruefe(videovorlagenDer(x).isEmpty() && unlesbareVideovorlagen(x) == 1, QStringLiteral("neueres Format gelesen"));
        setzeVideovorlagen(x, {*v}, v->kennung);
        pruefe(x.videovorlagen.size() == 2 && unlesbareVideovorlagen(x) == 1, QStringLiteral("unlesbare Vorlage ging beim Speichern verloren"));
        // Mängel: leeres Layout, fehlende Schrift, Zeilen außerhalb.
        auto mangel = std::make_shared<Videovorlage>(*v);
        mangel->layouts[static_cast<int>(Videobild::Paar)] = Vorlagenlayout();
        mangel->stil.schrift = QStringLiteral("Gibt Es Nicht Grotesk");
        pruefe(vorlagenmaengel(mitVorlage(paar, mangel)).size() == 2, QStringLiteral("leeres Layout und fehlende Schrift nicht gemeldet"));
        pruefe(nichtMitgegebeneSchriften(*mangel).contains(mangel->stil.schrift), QStringLiteral("nicht mitgegebene Schrift nicht genannt"));
        Videoszene vier = videoBeispielszene(Videobild::Podest);
        vier.zeilen << vier.zeilen.last();
        pruefe(!vorlagenmaengel(mitVorlage(vier, v)).isEmpty(), QStringLiteral("vierte Karte außerhalb des Bilds nicht gemeldet"));
    }

    // 2b. Tafel und kleine Uhr aus Elementen, Blättern mit anderer Zeilenzahl, unterbrochener Auftritt.
    {
        const auto teilalpha = [](const QImage &bild) {
            for (int y = 0; y < bild.height(); ++y)
                for (int x = 0; x < bild.width(); ++x)
                    if (const int a = qAlpha(bild.pixel(x, y)); a != 0 && a != 255)
                        return true;
            return false;
        };
        const auto uebergang = [&](const Videoszene &von, const Videoszene &nach, double ms, double stand = -1) {
            QImage b(960, 540, QImage::Format_ARGB32_Premultiplied);
            b.fill(Qt::transparent);
            QPainter p(&b);
            Videogestaltung h = basis;
            h.hintergrund = Videohintergrund::Durchsichtig;
            zeichneVideouebergang(p, b.rect(), von, nach, ms, h, Videostand{stand});
            return b;
        };
        auto v = std::make_shared<Videovorlage>(*leer);
        v->kennung = QStringLiteral("rand");
        for (const Videobild b : {kRandTafel, kRandUhr, Videobild::Ergebnis, Videobild::Paar})
            v->layouts.insert(static_cast<int>(b), elementlayout(b));
        Videovorlage gelesen;
        pruefe(vorlageAusText(vorlageAlsText(*v), gelesen) && gelesen == *v, QStringLiteral("Layouts für Tafel und Uhr überstehen die Datei nicht"));
        Videoszene rand = videoBeispielszene(kRandTafel);
        pruefe(!rand.ecke1.isEmpty() && rand.zusatzuhr, QStringLiteral("Beispielszene für Tafel und Uhr ist leer"));
        const QImage standard = zeichne(rand, basis), eigen = zeichne(mitVorlage(rand, v), basis);
        const auto deckt = [](const QImage &bild, const QRect &r) {
            int n = 0;
            for (int y = r.top(); y <= r.bottom(); ++y)
                for (int x = r.left(); x <= r.right(); ++x)
                    n += qAlpha(bild.pixel(x, y)) > 0;
            return n;
        };
        const QRect linksOben(48, 32, 260, 50), rechtsOben(807, 32, 105, 40);
        pruefe(deckt(standard, linksOben) > 5000 && deckt(eigen, linksOben) > 5000, QStringLiteral("Tafel am Rand fehlt (mit oder ohne Layout)"));
        pruefe(deckt(standard, rechtsOben) > 3000 && deckt(eigen, rechtsOben) > 3000, QStringLiteral("kleine Uhr am Rand fehlt (mit oder ohne Layout)"));
        pruefe(!teilalpha(eigen), QStringLiteral("Tafel und Uhr aus Elementen sind halbdurchsichtig"));
        const Videoszene randEigen = mitVorlage(rand, v);
        const double auf = videouebergangDauer(Videoszene(), randEigen);
        pruefe(auf > 0 && uebergang(Videoszene(), randEigen, auf) == eigen, QStringLiteral("Auftritt von Tafel und Uhr endet nicht im Standbild"));
        pruefe(gedeckt(uebergang(Videoszene(), randEigen, 0)) == 0, QStringLiteral("Auftritt von Tafel und Uhr beginnt nicht leer"));
        pruefe(gedeckt(uebergang(randEigen, Videoszene(), videouebergangDauer(randEigen, Videoszene()))) == 0,
               QStringLiteral("nach dem Abgang von Tafel und Uhr bleibt etwas stehen"));
        // Wechselt der Tanz, rollt der Text der Tafel; am Ende steht der neue.
        Videoszene rand2 = randEigen;
        rand2.ecke1 = QStringLiteral("Quickstep");
        const double wechsel = videouebergangDauer(randEigen, rand2);
        pruefe(wechsel > 0 && wechsel < 600 && uebergang(randEigen, rand2, 0) == eigen && uebergang(randEigen, rand2, wechsel) == zeichne(rand2, basis),
               QStringLiteral("Tanzwechsel in der Tafel aus Elementen stimmt nicht"));
        // Das Layout der Bauchbinde gilt nicht für die Tafel: Das Paar darunter bleibt, wie es ist.
        Videoszene paarMitRand = mitVorlage(videoBeispielszene(Videobild::Paar), v);
        paarMitRand.ecke1 = rand.ecke1;
        paarMitRand.ecke2 = rand.ecke2;
        pruefe(deckt(zeichne(paarMitRand, basis), linksOben) > 5000, QStringLiteral("Tafel fehlt neben der Bauchbinde"));

        // Blättern: Zeilen, die es nur auf einer Seite gibt, kommen und gehen; die anderen bleiben stehen.
        const Videoszene sechs = mitVorlage(videoBeispielszene(Videobild::Ergebnis, false, 6), v);
        const Videoszene drei = mitVorlage(videoBeispielszene(Videobild::Ergebnis, false, 3), v);
        pruefe(vorlagenzeilen(sechs) == 6 && vorlagenzeilen(drei) == 3, QStringLiteral("Beispieldaten mit gewählter Zeilenzahl stimmen nicht"));
        for (const auto &[von, nach] : {std::pair(sechs, drei), std::pair(drei, sechs)}) {
            const double d = videouebergangDauer(von, nach);
            pruefe(d > 0 && d < videouebergangDauer(Videoszene(), nach), QStringLiteral("Blättern tritt neu auf statt zu wechseln (%1 ms)").arg(d));
            pruefe(uebergang(von, nach, 0) == zeichne(von, basis), QStringLiteral("Blättern beginnt mit einem Sprung"));
            pruefe(uebergang(von, nach, d) == zeichne(nach, basis), QStringLiteral("Blättern endet nicht im neuen Bild"));
            const QImage mitte = uebergang(von, nach, d / 2);
            pruefe(mitte != zeichne(von, basis) && mitte != zeichne(nach, basis), QStringLiteral("Blättern bewegt nichts"));
            for (double t = 10; t < d; t += 10)
                if (teilalpha(uebergang(von, nach, t))) {
                    pruefe(false, QStringLiteral("Blättern ist in der Bewegung halbdurchsichtig (bei %1 ms)").arg(t));
                    break;
                }
        }

        // Ein langer Auftritt hält die nächste Einblendung nicht auf: Nach einer Sekunde geht er dort ab, wo er steht.
        auto lang = std::make_shared<Videovorlage>(*leer);
        lang->kennung = QStringLiteral("lang");
        Vorlagenlayout l;
        Vorlagenelement f = neuesElement(Elementart::Flaeche);
        f.feld = QRectF(96, 800, 1728, 200);
        f.bewegung = Bewegungsart::Wischen;
        f.dauer = 4000;
        l.elemente << f;
        lang->layouts.insert(static_cast<int>(Videobild::Paar), l);
        const Videoszene langsam = mitVorlage(videoBeispielszene(Videobild::Paar), lang);
        const Videoszene danach = mitVorlage(videoBeispielszene(Videobild::Tanz), lang);
        Videoablauf ablauf;
        ablauf.zeige(langsam, true, 0);
        ablauf.weiter(100);
        ablauf.zeige(danach, true, 100);
        ablauf.weiter(900);
        pruefe(ablauf.szene() == langsam, QStringLiteral("die nächste Einblendung unterbricht den Auftritt sofort"));
        const auto bildBei = [&](double jetzt) {
            QImage b(960, 540, QImage::Format_ARGB32_Premultiplied);
            b.fill(Qt::transparent);
            QPainter p(&b);
            Videogestaltung h = basis;
            h.hintergrund = Videohintergrund::Durchsichtig;
            ablauf.male(p, b.rect(), h, jetzt);
            return b;
        };
        const QImage vorher = bildBei(1100);
        ablauf.weiter(1100);
        pruefe(ablauf.szene() == danach, QStringLiteral("ein langer Auftritt hält die nächste Einblendung länger als eine Sekunde auf"));
        pruefe(gedeckt(vorher) > 0 && bildBei(1100) == vorher, QStringLiteral("der unterbrochene Auftritt springt, bevor er abgeht"));
        ablauf.weiter(1100 + 125);
        pruefe(gedeckt(bildBei(1100 + 125)) < gedeckt(vorher), QStringLiteral("der unterbrochene Auftritt geht nicht ab"));
        // Dieselbe Einblendung mit anderem Inhalt (nächstes Paar): Der Auftritt läuft stetig weiter bis zum Ende.
        Videoszene naechstes = langsam;
        naechstes.titel = QStringLiteral("Anderes Paar");
        ablauf = Videoablauf();
        ablauf.zeige(langsam, true, 0);
        ablauf.weiter(100);
        ablauf.zeige(naechstes, true, 100);
        const QImage davor = bildBei(1100);
        ablauf.weiter(1100);
        pruefe(ablauf.szene() == naechstes && bildBei(1100) == davor, QStringLiteral("nächstes Paar im laufenden Auftritt: Sprung beim Ablösen"));
        int vorige = gedeckt(davor);
        bool stetig = true;
        for (double t = 1200; t <= 4000; t += 100) {
            ablauf.weiter(t);
            const int jetzt = gedeckt(bildBei(t));
            stetig = stetig && jetzt >= vorige && jetzt - vorige < gedeckt(zeichne(langsam, basis)) / 10;
            vorige = jetzt;
        }
        pruefe(stetig, QStringLiteral("nächstes Paar im laufenden Auftritt: Der Auftritt springt ins fertige Bild"));
        ablauf.weiter(4200);
        pruefe(!ablauf.laeuft() && vorige == gedeckt(zeichne(naechstes, basis)), QStringLiteral("nächstes Paar im laufenden Auftritt: endet nicht im Standbild"));
        // A, B, A kurz hintereinander: Es bleibt bei A, dessen Auftritt ungestört zu Ende läuft.
        ablauf = Videoablauf();
        ablauf.zeige(langsam, true, 0);
        ablauf.weiter(100);
        ablauf.zeige(danach, true, 100);
        ablauf.zeige(langsam, true, 200);
        ablauf.weiter(1500);
        pruefe(ablauf.szene() == langsam && ablauf.laeuft() && gedeckt(bildBei(1500)) < gedeckt(zeichne(langsam, basis)),
               QStringLiteral("A, B, A: Der Auftritt von A springt ins fertige Bild"));
        // Ohne Vorlage ändert sich nichts: Das Podest baut sich zu Ende auf, auch wenn die Tafel am Rand geschaltet wird
        // oder die nächste Einblendung früh kommt.
        const Videoszene podest = videoBeispielszene(Videobild::Podest);
        Videoszene podestMitTafel = podest;
        podestMitTafel.ecke1 = QStringLiteral("Tango");
        const double aufbau = videoaufbauDauer(Videoszene(), podest);
        for (const Videoszene &folge : {podestMitTafel, videoBeispielszene(Videobild::Paar)}) {
            ablauf = Videoablauf();
            ablauf.zeige(podest, true, 0);
            ablauf.weiter(100);
            ablauf.zeige(folge, true, 100);
            ablauf.weiter(aufbau - 50);
            pruefe(aufbau > 1300 && ablauf.szene() == podest && ablauf.laeuft(), QStringLiteral("ohne Vorlage: Der Aufbau des Podests wird abgebrochen"));
            ablauf.weiter(aufbau + 1);
            pruefe(ablauf.szene() == folge, QStringLiteral("ohne Vorlage: Nach dem Aufbau folgt die nächste Einblendung nicht"));
        }
        // Eine kürzere Seite im laufenden Auftritt lässt sich nicht noch einmal ablösen: Die nächste wartet bis zum Ende,
        // auch kurz davor. Sonst sprängen die späten Zeilen ins fertige Bild.
        {
            auto seiten = std::make_shared<Videovorlage>(*leer);
            seiten->kennung = QStringLiteral("seiten");
            Vorlagenelement z = neuesElement(Elementart::Flaeche);
            z.feld = QRectF(96, 200, 1728, 80);
            z.jeZeile = true;
            z.bewegung = Bewegungsart::Wischen;
            z.dauer = 1500;
            Vorlagenlayout sl;
            sl.zeileDy = 90;
            sl.zeilentakt = 500;
            sl.elemente << z;
            seiten->layouts.insert(static_cast<int>(Videobild::Ergebnis), sl);
            const Videoszene sechsZeilen = mitVorlage(videoBeispielszene(Videobild::Ergebnis, false, 6), seiten); // 4000 ms
            const Videoszene fuenfZeilen = mitVorlage(videoBeispielszene(Videobild::Ergebnis, false, 5), seiten); // 3500 ms
            const Videoszene vierZeilen = mitVorlage(videoBeispielszene(Videobild::Ergebnis, false, 4), seiten);
            ablauf = Videoablauf();
            ablauf.zeige(sechsZeilen, true, 0);
            ablauf.weiter(100);
            ablauf.zeige(fuenfZeilen, true, 100);
            ablauf.weiter(1100);
            pruefe(ablauf.szene() == fuenfZeilen, QStringLiteral("kürzere Seite löst den langen Auftritt nicht ab"));
            // Der Rest dauert 2400 ms; 3100 liegt hinter vier Fünfteln davon, die letzte Zeile läuft noch.
            ablauf.weiter(3100);
            const QImage laeuft = bildBei(3100);
            ablauf.zeige(vierZeilen, true, 3100);
            pruefe(gedeckt(laeuft) < gedeckt(zeichne(fuenfZeilen, basis)) && ablauf.szene() == fuenfZeilen && bildBei(3100) == laeuft,
                   QStringLiteral("späte Zeilen springen, wenn kurz vor dem Ende weitergeblättert wird"));
            ablauf.weiter(3499);
            pruefe(ablauf.szene() == fuenfZeilen, QStringLiteral("abgelöster Auftritt läuft vor der nächsten Seite nicht zu Ende"));
            ablauf.weiter(3501);
            pruefe(ablauf.szene() == vierZeilen, QStringLiteral("nächste Seite folgt nicht, wenn der Auftritt fertig ist"));
        }
        // Der Lichtstreif des Bausteins hält nichts auf, eigene Elemente daneben laufen aber zu Ende.
        {
            auto streif = std::make_shared<Videovorlage>(*baustein);
            streif->kennung = QStringLiteral("streif");
            Vorlagenelement zusatz = neuesElement(Elementart::Flaeche);
            zusatz.feld = QRectF(96, 300, 1728, 60);
            zusatz.bewegung = Bewegungsart::Wischen;
            zusatz.dauer = 3000;
            for (const Videobild b : {Videobild::Siegerehrung, Videobild::Podest})
                streif->layouts[static_cast<int>(b)].elemente << zusatz;
            Videoszene ehrung = videoBeispielszene(Videobild::Siegerehrung);
            ehrung.sieger = true;
            for (const Videoszene &s : {ehrung, videoBeispielszene(Videobild::Podest)}) {
                const double nurBaustein = videoaufbauDauer(Videoszene(), s), eigen = videoaufbauDauer(Videoszene(), mitVorlage(s, streif));
                pruefe(nurBaustein < videouebergangDauer(Videoszene(), s) && videoaufbauDauer(Videoszene(), mitVorlage(s, baustein)) == nurBaustein && eigen == 3000,
                       QStringLiteral("Aufbau mit Lichtstreif falsch gerechnet (%1 ms, mit eigenem Element %2 ms)").arg(nurBaustein).arg(eigen));
            }
            const Videoszene erst = mitVorlage(ehrung, streif), dann = mitVorlage(videoBeispielszene(Videobild::Paar), streif);
            Videoszene mitTafel = erst;
            mitTafel.ecke1 = QStringLiteral("Tango");
            ablauf = Videoablauf();
            ablauf.zeige(erst, true, 0);
            ablauf.weiter(100);
            ablauf.zeige(mitTafel, true, 100);
            ablauf.weiter(1100);
            ablauf.zeige(dann, true, 2100);
            ablauf.weiter(2600);
            pruefe(ablauf.szene() == mitTafel && ablauf.laeuft(), QStringLiteral("eigenes Element neben dem Lichtstreif springt ins fertige Bild"));
            ablauf.weiter(3001);
            pruefe(ablauf.szene() == dann, QStringLiteral("nach dem eigenen Element neben dem Lichtstreif folgt die nächste Einblendung nicht"));
        }
        // Tafel am Rand mit langem Auftritt: Auch sie wird an ihrem Stand abgelöst, beim Tanzwechsel wie mit dem Hauptbild.
        {
            auto traege = std::make_shared<Videovorlage>(*lang);
            traege->kennung = QStringLiteral("traege");
            Vorlagenelement tafel = neuesElement(Elementart::Flaeche);
            tafel.feld = QRectF(96, 64, 520, 100);
            tafel.bewegung = Bewegungsart::Wischen;
            tafel.dauer = 3000;
            Vorlagenlayout tl;
            tl.elemente << tafel;
            traege->layouts.insert(static_cast<int>(kRandTafel), tl);
            const QRect ecke(48, 32, 260, 50);
            const auto deckt = [&ecke](const QImage &bild) {
                int n = 0;
                for (int y = ecke.top(); y <= ecke.bottom(); ++y)
                    for (int x = ecke.left(); x <= ecke.right(); ++x)
                        n += qAlpha(bild.pixel(x, y)) > 0;
                return n;
            };
            const int voll = ecke.width() * ecke.height();
            // a) Hauptbild ohne eigenes Layout (steht nach gut einer halben Sekunde), dann Tanzwechsel.
            Videoszene a = mitVorlage(videoBeispielszene(Videobild::Offizieller), traege);
            a.ecke1 = QStringLiteral("Tango");
            Videoszene a2 = a;
            a2.ecke1 = QStringLiteral("Quickstep");
            // b) Hauptbild mit langem eigenem Auftritt, dann eine andere Einblendung mit derselben Tafel.
            Videoszene b1 = mitVorlage(videoBeispielszene(Videobild::Paar), traege);
            b1.ecke1 = QStringLiteral("Tango");
            Videoszene b2 = mitVorlage(videoBeispielszene(Videobild::Tanz), traege);
            b2.ecke1 = QStringLiteral("Tango");
            for (const auto &[erst, dann] : {std::pair(a, a2), std::pair(b1, b2)}) {
                ablauf = Videoablauf();
                ablauf.zeige(erst, true, 0);
                ablauf.weiter(100);
                ablauf.zeige(dann, true, 100);
                ablauf.weiter(1099);
                const QImage davor = bildBei(1100);
                ablauf.weiter(1100);
                pruefe(ablauf.szene() == dann, QStringLiteral("langer Auftritt der Tafel hält die Sendung länger als eine Sekunde auf"));
                const int c0 = deckt(davor);
                pruefe(c0 > 0 && c0 < voll && deckt(bildBei(1100)) == c0, QStringLiteral("Tafel springt beim Ablösen (%1 → %2 von %3)").arg(c0).arg(deckt(bildBei(1100))).arg(voll));
                ablauf.weiter(1500);
                const int c1 = deckt(bildBei(1500));
                pruefe(c1 > c0 && c1 < voll, QStringLiteral("Tafel läuft nach dem Ablösen nicht stetig weiter (%1 → %2 von %3)").arg(c0).arg(c1).arg(voll));
                ablauf.weiter(4000);
                pruefe(!ablauf.laeuft() && deckt(bildBei(4000)) == voll, QStringLiteral("Tafel steht am Ende nicht ganz"));
            }
            // Ein Element mit Bedingung in der Tafel bekommt beim Textwechsel seinen ganzen Auftritt.
            Vorlagenelement zusatz = neuesElement(Elementart::Flaeche);
            zusatz.feld = QRectF(96, 170, 520, 20);
            zusatz.bedingung = Zeigebedingung::WennGefuellt;
            zusatz.bedingungFeld = QStringLiteral("untertitel");
            zusatz.dauer = 700;
            traege->layouts[static_cast<int>(kRandTafel)].elemente = {zusatz};
            Videoszene ohneRunde = mitVorlage(Videoszene(), traege);
            ohneRunde.ecke1 = QStringLiteral("Tango");
            Videoszene mitRunde = ohneRunde;
            mitRunde.ecke2 = QStringLiteral("Endrunde");
            const double d = videouebergangDauer(ohneRunde, mitRunde);
            pruefe(d >= 700 && uebergang(ohneRunde, mitRunde, d) == zeichne(mitRunde, basis) && uebergang(ohneRunde, mitRunde, 350) != zeichne(mitRunde, basis),
                   QStringLiteral("Bedingungselement der Tafel bricht seinen Auftritt ab (%1 ms)").arg(d));
        }
        // Die Legende kommt nach der letzten Zeile, nicht davor.
        {
            Videoszene mitLegende = mitVorlage(videoBeispielszene(Videobild::Ergebnis, false, 6), v);
            mitLegende.legende = QStringLiteral("Legende der Spalten");
            const auto deckt = [](const QImage &bild, const QRect &r) {
                int n = 0;
                for (int y = r.top(); y <= r.bottom(); ++y)
                    for (int x = r.left(); x <= r.right(); ++x)
                        n += qAlpha(bild.pixel(x, y)) > 0;
                return n;
            };
            const QRect legende(48, 366, 864, 24), letzte(48, 325, 864, 41);
            pruefe(deckt(zeichne(mitLegende, basis), legende) == legende.width() * legende.height(), QStringLiteral("Legende steht nicht unter der letzten Zeile"));
            bool zuFrueh = false;
            for (double t = 0; t < videouebergangDauer(Videoszene(), mitLegende); t += 20) {
                const QImage bild = uebergang(Videoszene(), mitLegende, t);
                zuFrueh = zuFrueh || (deckt(bild, legende) > 0 && deckt(bild, letzte) == 0);
            }
            pruefe(!zuFrueh, QStringLiteral("Legende erscheint vor der letzten Zeile"));
        }
        // Die Tafel ist so breit wie ihr Text, der Name der Liste rückt an den Platz fehlender Flaggen,
        // ein Vorlagenwechsel tauscht die Tafel mit Abgang und Auftritt, eine sichtbar beginnende freie Bewegung geht ganz.
        {
            auto rand = std::make_shared<Videovorlage>(*leer);
            rand->kennung = QStringLiteral("rand");
            rand->layouts.insert(static_cast<int>(kRandTafel), elementlayout(kRandTafel));
            rand->layouts.insert(static_cast<int>(Videobild::Ergebnis), elementlayout(Videobild::Ergebnis));
            const auto rechts = [](const QImage &bild, int y) {
                int x = bild.width() - 1;
                while (x > 0 && qAlpha(bild.pixel(x, y)) == 0)
                    --x;
                return x;
            };
            Videoszene kurz = mitVorlage(Videoszene(), rand);
            kurz.ecke1 = QStringLiteral("Jive");
            Videoszene weit = kurz;
            weit.ecke1 = QStringLiteral("Langsamer Walzer");
            Videoszene riesig = kurz;
            riesig.ecke1 = QString(80, QLatin1Char('W'));
            const int a = rechts(zeichne(kurz, basis), 60), b = rechts(zeichne(weit, basis), 60), c = rechts(zeichne(riesig, basis), 60);
            pruefe(a == 48 + 130 - 1 && b > a + 20 && c == 48 + 350 - 1, QStringLiteral("Tafel folgt der Textbreite nicht (%1, %2, %3)").arg(a).arg(b).arg(c));
            const int mitte = rechts(uebergang(kurz, weit, 140), 60);
            pruefe(mitte > a && mitte < b, QStringLiteral("Tafel wächst beim Tanzwechsel nicht stetig (%1 zwischen %2 und %3)").arg(mitte).arg(a).arg(b));
            // Vorlagenwechsel: Die mitgelieferte Tafel geht, die aus Elementen kommt; kein harter Schnitt.
            Videoszene ohne = mitVorlage(Videoszene(), leer);
            ohne.ecke1 = QStringLiteral("Langsamer Walzer");
            const double d = videouebergangDauer(ohne, weit);
            const QImage frueh = uebergang(ohne, weit, 120);
            pruefe(d >= 500 && frueh != zeichne(ohne, basis) && frueh != zeichne(weit, basis) && rechts(frueh, 60) < rechts(zeichne(ohne, basis), 60)
                       && uebergang(ohne, weit, d) == zeichne(weit, basis) && uebergang(weit, ohne, videouebergangDauer(weit, ohne)) == zeichne(ohne, basis),
                   QStringLiteral("Vorlagenwechsel schneidet die Tafel hart (%1 ms)").arg(d));
            // Die Schrift bleibt beim Tanzwechsel in der Tafel: Keine Zeile reicht weiter nach rechts als die Fläche.
            {
                bool drin = true;
                for (double ms = 20; ms < videouebergangDauer(weit, kurz); ms += 20) {
                    const QImage bild = uebergang(weit, kurz, ms);
                    const int kante = rechts(bild, 34); // über der Schrift: nur die Fläche
                    for (int y = 36; y < 80; ++y)
                        drin = drin && rechts(bild, y) <= kante;
                }
                pruefe(drin, QStringLiteral("Schrift ragt beim Tanzwechsel über die Tafel hinaus"));
            }
            // Zentrierter Text in einer Fläche, die sich ihm anpasst, steht in ihrer Mitte.
            {
                auto mittig = std::make_shared<Videovorlage>(*rand);
                mittig->kennung = QStringLiteral("mittig");
                Vorlagenlayout ml = elementlayout(kRandTafel);
                for (Vorlagenelement &e : ml.elemente) {
                    e.bewegung = Bewegungsart::Keine;
                    if (e.art == Elementart::Text)
                        e.ausrichtung = 1;
                }
                ml.elemente.first().mindestbreite = 500;
                mittig->layouts.insert(static_cast<int>(kRandTafel), ml);
                Videoszene m = mitVorlage(Videoszene(), mittig);
                m.ecke1 = QStringLiteral("Jive");
                const QImage bild = zeichne(m, basis);
                int l0 = 1000, r0 = 0;
                for (int y = 38; y < 58; ++y)
                    for (int x = 54; x < 400; ++x)
                        if (qGray(bild.pixel(x, y)) > 200) {
                            l0 = std::min(l0, x);
                            r0 = std::max(r0, x);
                        }
                // Fläche 96…596 im Raster, die Texte mit 28 Rand links und 20 rechts: Mitte bei 350, im Bild 175.
                pruefe(r0 > l0 && std::abs((l0 + r0) / 2 - 175) <= 3, QStringLiteral("zentrierter Text steht nicht in der Mitte der schmalen Fläche (%1…%2)").arg(l0).arg(r0));
            }
            // Vorlagenwechsel mit anderen Farben, gleiches Layout: Tafel und kleine Uhr gehen ab und treten neu auf.
            {
                auto bunt = std::make_shared<Videovorlage>(*rand);
                bunt->kennung = QStringLiteral("bunt");
                bunt->stil.balkenVon = QColor(120, 0, 40);
                bunt->stil.balkenBis = QColor(200, 40, 80);
                Videoszene a = weit, c = mitVorlage(Videoszene(), bunt);
                c.ecke1 = a.ecke1;
                a.zusatzuhr = c.zusatzuhr = true;
                const double d = videouebergangDauer(a, c);
                const QImage frueh = uebergang(a, c, 125);
                const auto deckt = [](const QImage &bild, const QRect &r) {
                    int n = 0;
                    for (int y = r.top(); y <= r.bottom(); ++y)
                        for (int x = r.left(); x <= r.right(); ++x)
                            n += qAlpha(bild.pixel(x, y)) > 0;
                    return n;
                };
                const QRect tafel(48, 32, 360, 50), uhrfeld(800, 32, 112, 44);
                const QImage spaet = uebergang(a, c, 200); // die Schrift geht zuerst, dann die Fläche
                pruefe(d >= 500 && deckt(spaet, tafel) > 0 && deckt(spaet, tafel) < deckt(zeichne(a, basis), tafel),
                       QStringLiteral("Tafel färbt beim Vorlagenwechsel hart um (%1 ms)").arg(d));
                pruefe(deckt(zeichne(a, basis), uhrfeld) > 0 && deckt(frueh, uhrfeld) > 0 && deckt(frueh, uhrfeld) < deckt(zeichne(a, basis), uhrfeld)
                           && uebergang(a, c, d) == zeichne(c, basis),
                       QStringLiteral("kleine Uhr schneidet beim Vorlagenwechsel hart"));
                // Ohne Vorlagenwechsel bleibt alles stehen.
                pruefe(videouebergangDauer(a, a) == 0, QStringLiteral("gleiche Szene hat eine Übergangsdauer"));
            }
            // Tafel schalten während eines langen Auftritts: nach einer Sekunde, und der Auftritt läuft stetig weiter.
            {
                Videoszene ohneTafel = langsam, mitTafel = langsam;
                mitTafel.ecke1 = QStringLiteral("Tango");
                ablauf = Videoablauf();
                ablauf.zeige(ohneTafel, true, 0);
                ablauf.weiter(100);
                ablauf.zeige(mitTafel, true, 100);
                ablauf.weiter(1099);
                const int davor = gedeckt(bildBei(1099));
                ablauf.weiter(1100);
                pruefe(ablauf.szene() == mitTafel, QStringLiteral("Tafel schalten wartet das Ende eines langen Auftritts ab"));
                const int danachBild = gedeckt(bildBei(1101));
                ablauf.weiter(2000);
                const int spaeter = gedeckt(bildBei(2000));
                pruefe(davor > 0 && std::abs(danachBild - davor) < davor / 20 && spaeter > danachBild,
                       QStringLiteral("langer Auftritt springt, wenn die Tafel geschaltet wird (%1 → %2 → %3)").arg(davor).arg(danachBild).arg(spaeter));
                ablauf.weiter(4200);
                pruefe(!ablauf.laeuft() && bildBei(4200) == zeichne(mitTafel, basis), QStringLiteral("Auftritt endet nach dem Schalten der Tafel nicht im Standbild"));
            }
            // Nur die Tafel auf Sendung, langer Auftritt: Der nächste Tanz schneidet nicht hart, sondern löst nach einer Sekunde ab.
            {
                auto zaeh = std::make_shared<Videovorlage>(*leer);
                zaeh->kennung = QStringLiteral("zaeh");
                Vorlagenelement platte = neuesElement(Elementart::Flaeche);
                platte.feld = QRectF(96, 64, 520, 100);
                platte.bewegung = Bewegungsart::Wischen;
                platte.dauer = 3000;
                Vorlagenlayout zl;
                zl.elemente << platte;
                zaeh->layouts.insert(static_cast<int>(kRandTafel), zl);
                Videoszene eins = mitVorlage(Videoszene(), zaeh), zwei = eins;
                eins.ecke1 = QStringLiteral("Tango");
                zwei.ecke1 = QStringLiteral("Jive");
                const QRect ecke(48, 32, 260, 50);
                const auto deckt = [&ecke](const QImage &bild) {
                    int n = 0;
                    for (int y = ecke.top(); y <= ecke.bottom(); ++y)
                        for (int x = ecke.left(); x <= ecke.right(); ++x)
                            n += qAlpha(bild.pixel(x, y)) > 0;
                    return n;
                };
                ablauf = Videoablauf();
                ablauf.zeige(eins, true, 0);
                ablauf.weiter(500);
                const int vorher = deckt(bildBei(500));
                ablauf.zeige(zwei, true, 500);
                ablauf.weiter(510);
                const int gleichDanach = deckt(bildBei(510));
                pruefe(ablauf.laeuft() && vorher > 0 && gleichDanach < ecke.width() * ecke.height() && std::abs(gleichDanach - vorher) < ecke.width() * ecke.height() / 50,
                       QStringLiteral("Tanzwechsel schneidet die auftretende Tafel hart (%1 → %2)").arg(vorher).arg(gleichDanach));
                ablauf.weiter(1499);
                const int kurzVor = deckt(bildBei(1499));
                ablauf.weiter(1500);
                const int kurzNach = deckt(bildBei(1501));
                pruefe(ablauf.szene() == zwei && std::abs(kurzNach - kurzVor) < ecke.width() * ecke.height() / 50,
                       QStringLiteral("Tafel springt, wenn der nächste Tanz sie ablöst (%1 → %2)").arg(kurzVor).arg(kurzNach));
                ablauf.weiter(4000);
                pruefe(!ablauf.laeuft() && deckt(bildBei(4000)) == ecke.width() * ecke.height(), QStringLiteral("abgelöste Tafel steht am Ende nicht"));
                // Ganz weggenommen (Fehlgriff): Die Tafel geht sofort ab, von ihrem Stand aus und ohne Schnitt.
                const Videoszene nichts = mitVorlage(Videoszene(), zaeh);
                ablauf = Videoablauf();
                ablauf.zeige(eins, true, 0);
                ablauf.weiter(500);
                const QImage stand = bildBei(500);
                ablauf.zeige(nichts, true, 500);
                pruefe(ablauf.szene() == nichts && ablauf.laeuft() && deckt(stand) > 0 && bildBei(500) == stand,
                       QStringLiteral("Wegnehmen der auftretenden Tafel wartet oder schneidet"));
                ablauf.weiter(625);
                const int halb = deckt(bildBei(625));
                ablauf.weiter(751);
                pruefe(halb > 0 && halb < deckt(stand) && !ablauf.laeuft() && deckt(bildBei(751)) == 0,
                       QStringLiteral("weggenommene Tafel geht nicht in 250 ms ab (%1 von %2)").arg(halb).arg(deckt(stand)));
                // Räumt davor noch ein anderes Bild oder eine Tafel mit anderem Stil, erscheint die neue Tafel gar nicht erst.
                auto anders = std::make_shared<Videovorlage>(*zaeh);
                anders->kennung = QStringLiteral("anders");
                anders->stil.akzent = QColor(200, 40, 80);
                Videoszene andereTafel = mitVorlage(Videoszene(), anders);
                andereTafel.ecke1 = QStringLiteral("Tango");
                for (const Videoszene &davor : {mitVorlage(videoBeispielszene(Videobild::Paar), zaeh), andereTafel}) {
                    ablauf = Videoablauf();
                    ablauf.zeige(davor, false, 0);
                    ablauf.zeige(eins, true, 0);
                    ablauf.weiter(100);
                    int zuletzt = gedeckt(bildBei(100));
                    bool faellt = zuletzt > 0;
                    ablauf.zeige(nichts, true, 100);
                    for (double t = 100; t <= 300; t += 10) {
                        ablauf.weiter(t);
                        const int n = gedeckt(bildBei(t));
                        faellt = faellt && n <= zuletzt && (t > 100 || n == zuletzt);
                        zuletzt = n;
                    }
                    ablauf.weiter(600);
                    pruefe(faellt && zuletzt == 0 && ablauf.szene() == nichts && !ablauf.laeuft(),
                           QStringLiteral("Tafel blitzt auf, wenn sie weggenommen wird, während das vorige Bild noch abgeht"));
                }
                // Ohne Vorlage bleibt es beim sofortigen Wechsel wie bisher.
                Videoszene frei1, frei2;
                frei1.ecke1 = QStringLiteral("Tango");
                ablauf = Videoablauf();
                ablauf.zeige(frei1, true, 0);
                ablauf.weiter(50);
                ablauf.zeige(frei2, true, 50);
                pruefe(ablauf.szene() == frei2 && !ablauf.laeuft(), QStringLiteral("ohne Vorlage wartet das Wegnehmen der Tafel"));
            }
            // Die Uhr als Einblendung tritt beim Vorlagenwechsel ab und neu auf, mit derselben Vorlage springt sie nur um.
            {
                auto andere = std::make_shared<Videovorlage>(*leer);
                andere->kennung = QStringLiteral("andere");
                andere->stil.balkenVon = QColor(120, 0, 40);
                const Videoszene u1 = mitVorlage(videoBeispielszene(Videobild::Uhr), leer), u2 = mitVorlage(videoBeispielszene(Videobild::Uhr), andere);
                Videoszene u3 = u1;
                u3.titel = QStringLiteral("23:59");
                pruefe(videouebergangDauer(u1, u2) >= 250 && videouebergangDauer(u1, u3) == 0, QStringLiteral("Uhr schneidet beim Vorlagenwechsel hart"));
            }
            // Elemente je Zeile ohne Bewegung bleiben im Abgang bis zum Schluss bei ihren Zeilen.
            {
                auto still = std::make_shared<Videovorlage>(*leer);
                still->kennung = QStringLiteral("still");
                Vorlagenelement z = neuesElement(Elementart::Flaeche);
                z.feld = QRectF(96, 200, 400, 60);
                z.jeZeile = true;
                z.bewegung = Bewegungsart::Keine;
                Vorlagenlayout sl;
                sl.zeileDy = 90;
                sl.zeilentakt = 80;
                sl.elemente << z;
                still->layouts.insert(static_cast<int>(Videobild::Ergebnis), sl);
                const Videoszene vier = mitVorlage(videoBeispielszene(Videobild::Ergebnis, false, 4), still);
                const QImage bild = uebergang(vier, Videoszene(), 60);
                pruefe(qAlpha(bild.pixel(60, 110)) > 0 && qAlpha(bild.pixel(60, 245)) > 0, QStringLiteral("Zeilen ohne Bewegung verschwinden im Abgang schlagartig"));
            }
            // Wenige Zahlenspalten stehen rechts und lassen dem Namen Platz.
            {
                rand->layouts.insert(static_cast<int>(Videobild::Tanzpunkte), elementlayout(Videobild::Tanzpunkte));
                const Videoszene punkte = mitVorlage(videoBeispielszene(Videobild::Tanzpunkte), rand);
                const QImage bild = zeichne(punkte, basis);
                bool leerLinks = true, vollRechts = false;
                // Die Summe zählt 1,4 Spalten.
                const int grenze = static_cast<int>((1800 - (static_cast<double>(punkte.spalten.size()) + (punkte.summenspalte ? 0.4 : 0.0)) * 130) / 2);
                for (int y = 37; y < 68; ++y) {
                    for (int x = 510; x < grenze - 2; ++x)
                        leerLinks = leerLinks && qGray(bild.pixel(x, y)) < 160;
                    for (int x = grenze; x < 900; ++x)
                        vollRechts = vollRechts || qGray(bild.pixel(x, y)) > 160;
                }
                pruefe(punkte.spalten.size() < 6 && leerLinks && vollRechts, QStringLiteral("wenige Zahlenspalten stehen nicht rechts im Feld"));
            }
            // Flaggen: Hat keine Zeile eine, beginnt der Name an ihrem Platz; hat eine Zeile eine, bleiben alle Namen in einer Flucht.
            const auto links = [](const QImage &bild, int y0) {
                for (int x = 150; x < 420; ++x)
                    for (int y = y0; y < y0 + 30; ++y)
                        if (qGray(bild.pixel(x, y)) > 200)
                            return x;
                return 420;
            };
            Videoszene liste = mitVorlage(videoBeispielszene(Videobild::Ergebnis, false, 4), rand);
            for (Videozeile &z : liste.zeilen)
                z.flagge.clear();
            const int ohneFlaggen = links(zeichne(liste, basis), 150);
            liste.zeilen[0].flagge = QStringLiteral("GER");
            const int mitFlaggen = links(zeichne(liste, basis), 150);
            pruefe(ohneFlaggen >= 158 && ohneFlaggen < 175 && mitFlaggen >= 212, QStringLiteral("Name der Liste hält den Flaggenplatz falsch frei (%1, %2)").arg(ohneFlaggen).arg(mitFlaggen));
            // Freie Bewegung, die sichtbar beginnt: Am Ende des Abgangs steht nichts mehr.
            Vorlagenelement frei = neuesElement(Elementart::Flaeche);
            frei.feld = QRectF(400, 400, 400, 200);
            frei.bewegung = Bewegungsart::Frei;
            Vorlagenkeyframe k0, k1;
            k0.dx = -200;
            k1.ms = 400;
            frei.keyframes = {k0, k1};
            Vorlagenlayout fl;
            fl.elemente << frei;
            rand->layouts.insert(static_cast<int>(Videobild::Tanz), fl);
            const Videoszene sichtbar = mitVorlage(videoBeispielszene(Videobild::Tanz), rand);
            const auto deckt = [](const QImage &bild) {
                int n = 0;
                for (int y = 0; y < bild.height(); ++y)
                    for (int x = 0; x < bild.width(); ++x)
                        n += qAlpha(bild.pixel(x, y)) > 0;
                return n;
            };
            const int voll = deckt(zeichne(sichtbar, basis)), amEnde = deckt(uebergang(sichtbar, Videoszene(), 249));
            pruefe(voll == 200 * 100 && amEnde < voll / 20 && deckt(uebergang(sichtbar, Videoszene(), 125)) < voll, QStringLiteral("frei bewegtes Element steht am Ende des Abgangs noch (%1 von %2)").arg(amEnde).arg(voll));
        }
        // Sichtbar beginnende freie Bewegung im Abgang: Der Text behält im ersten Bild sein Feld, vor den Zahlenspalten
        // wie in einer Fläche, die sich ihm anpasst; auch mitten im Auftritt.
        {
            auto feld = std::make_shared<Videovorlage>(*leer);
            feld->kennung = QStringLiteral("feld");
            for (const Videobild b : {Videobild::Wertung, kRandTafel}) {
                Vorlagenlayout fl = elementlayout(b);
                for (Vorlagenelement &e : fl.elemente) {
                    if (e.art != Elementart::Text || !(e.text == QLatin1String("{mitte}") || (b == kRandTafel && e.text == QLatin1String("{titel}"))))
                        continue;
                    Vorlagenkeyframe k0, k1;
                    k0.dy = -10;
                    k1.ms = 400;
                    e.bewegung = Bewegungsart::Frei;
                    e.keyframes = {k0, k1};
                    e.ausrichtung = 2; // rechtsbündig: Ein falsches Feld verschiebt den ganzen Text
                }
                feld->layouts.insert(static_cast<int>(b), fl);
            }
            Videoszene tafel = mitVorlage(Videoszene(), feld);
            tafel.ecke1 = QStringLiteral("Jive");
            for (const Videoszene &s : {mitVorlage(videoBeispielszene(Videobild::Wertung), feld), tafel}) {
                const QString was = s.form == Videoform::Leer ? QStringLiteral("Tafel") : QStringLiteral("Wertung");
                pruefe(uebergang(s, Videoszene(), 0) == zeichne(s, basis), QStringLiteral("%1: Text mit freier Bewegung springt zu Beginn des Abgangs").arg(was));
            }
            const Videoszene w = mitVorlage(videoBeispielszene(Videobild::Wertung), feld);
            pruefe(uebergang(w, Videoszene(), 0, 450) == uebergang(Videoszene(), w, 450), QStringLiteral("Text mit freier Bewegung springt, wenn sein Auftritt abgelöst wird"));
            pruefe(gedeckt(uebergang(w, Videoszene(), 249)) < gedeckt(zeichne(w, basis)) / 20, QStringLiteral("Text mit freier Bewegung steht am Ende des Abgangs noch"));
        }
        // Die Tafel am Rand zu schalten bewegt das Hauptbild nicht, auch nicht, wenn sie Felder ihres Turniers mitbringt.
        {
            const Videoszene podest = videoBeispielszene(Videobild::Siegerehrung);
            Videoszene nurText = podest;
            nurText.ecke1 = QStringLiteral("Tango");
            Videoszene mitFeldern = nurText;
            mitFeldern.randfelder.insert(QStringLiteral("tanz"), QStringLiteral("Tango"));
            pruefe(videouebergangDauer(podest, mitFeldern) == videouebergangDauer(podest, nurText)
                       && uebergang(podest, mitFeldern, 100) == uebergang(podest, nurText, 100),
                   QStringLiteral("Tafel am Rand schalten lässt das Hauptbild neu auftreten"));
        }
        // Zahlen stehen in Spalten unter ihren Köpfen: Jede Zahl liegt waagerecht dort, wo ihr Kopf liegt.
        {
            auto tabellen = std::make_shared<Videovorlage>(*leer);
            tabellen->kennung = QStringLiteral("tabellen");
            tabellen->layouts.insert(static_cast<int>(Videobild::Wertung), elementlayout(Videobild::Wertung));
            pruefe(!tabellen->layouts.value(static_cast<int>(Videobild::Wertung)).hatBaustein(), QStringLiteral("Wertung aus Elementen nutzt noch den Baustein"));
            const Videoszene wertung = mitVorlage(videoBeispielszene(Videobild::Wertung), tabellen);
            pruefe(wertung.spalten.size() >= 2 && !wertung.zeilen.isEmpty() && wertung.zeilen.first().werte.size() == wertung.spalten.size(),
                   QStringLiteral("Beispiel der Wertung hat keine Zahlenspalten"));
            // Spalten bis 130 breit, die Summe am Ende 1,4-mal so breit, rechtsbündig in 1020…1800 (Raster): In jeder muss in Kopf und Zeile etwas anderes stehen als der Grund.
            const QImage bild = zeichne(wertung, basis);
            pruefe(wertung.summenspalte, QStringLiteral("Beispiel der Wertung hat keine Summe"));
            const double einheiten = static_cast<double>(wertung.spalten.size()) + 0.4;
            const double breite = std::min(130.0, 780.0 / einheiten), anfang = 1800 - breite * einheiten;
            bool alle = true;
            for (qsizetype i = 0; i < wertung.spalten.size(); ++i) {
                const double ende = i == wertung.spalten.size() - 1 ? 1800 : anfang + static_cast<double>(i + 1) * breite;
                const int x0 = static_cast<int>((anfang + static_cast<double>(i) * breite) / 2) + 2, x1 = static_cast<int>(ende / 2) - 2;
                const auto bunt = [&](int y0, int y1) {
                    const QRgb grund = bild.pixel(x0, y0);
                    for (int y = y0; y < y1; ++y)
                        for (int x = x0; x < x1; ++x)
                            if (bild.pixel(x, y) != grund && qAbs(qGray(bild.pixel(x, y)) - qGray(grund)) > 60)
                                return true;
                    return false;
                };
                alle = alle && bunt(37, 68) && bunt(102, 139);
            }
            pruefe(alle, QStringLiteral("Zahlen der Wertung stehen nicht in Spalten unter ihren Köpfen"));
            // Eine Summe, die nur in ihre breitere Spalte passt, steht dort mittig und in voller Größe; die Plätze daneben werden nicht kleiner.
            {
                Videoszene sechs = wertung;
                sechs.spalten = {QStringLiteral("LW"), QStringLiteral("TG"), QStringLiteral("WW"), QStringLiteral("SF"), QStringLiteral("QS"), QStringLiteral("Σ")};
                for (Videozeile &z : sechs.zeilen)
                    z.werte = {QStringLiteral("2"), QStringLiteral("3"), QStringLiteral("4"), QStringLiteral("5"), QStringLiteral("6"), QStringLiteral("8")};
                const double b = 780.0 / 6.4;
                QFont f;
                f.setFamilies({basis.schrift});
                f.setPixelSize(40);
                f.setBold(true);
                QString summe;
                while (QFontMetricsF(f).horizontalAdvance(summe) <= b)
                    summe += QLatin1Char('8');
                Videoszene lang = sechs;
                for (Videozeile &z : lang.zeilen)
                    z.werte.last() = summe;
                nimmGekuerzteTexte();
                const QImage kurz = zeichne(sechs, basis), breit = zeichne(lang, basis);
                const int grenze = static_cast<int>((1020 + 5 * b) / 2);
                bool gleich = true;
                int l0 = 960, r0 = 0;
                for (int y = 102; y < 139; ++y) {
                    for (int x = 510; x < grenze - 1; ++x)
                        gleich = gleich && kurz.pixel(x, y) == breit.pixel(x, y);
                    for (int x = grenze; x < 900; ++x)
                        if (qGray(breit.pixel(x, y)) > 160) {
                            l0 = std::min(l0, x);
                            r0 = std::max(r0, x);
                        }
                }
                pruefe(gleich, QStringLiteral("eine breite Summe verkleinert die Zahlen der anderen Spalten"));
                pruefe(2 * (r0 - l0) > b - 8 && std::abs((l0 + r0) - (1800 - 0.7 * b)) <= 6 && nimmGekuerzteTexte().isEmpty(),
                       QStringLiteral("Summe steht nicht in ihrer breiteren Spalte (%1…%2)").arg(l0).arg(r0));
            }
            // Blättern auf eine kürzere Seite: Die Zeile, die geht, behält im ersten Bild ihr Namensfeld vor den Zahlen.
            const Videoszene fuenf = mitVorlage(videoBeispielszene(Videobild::Wertung, true, 5), tabellen);
            Videoszene vier = fuenf;
            vier.zeilen.removeLast();
            const QImage steht = zeichne(fuenf, basis), beginnt = uebergang(fuenf, vier, 0);
            bool gleich = true;
            for (int y = 281; y < 320; ++y)
                for (int x = 150; x < 900; ++x)
                    gleich = gleich && steht.pixel(x, y) == beginnt.pixel(x, y);
            pruefe(gleich, QStringLiteral("beim Blättern springt der Name der gehenden Zeile in die Zahlenspalten"));
        }
        // Ein Element ohne Bewegung in der Tafel erscheint erst, wenn das alte Bild abgegangen ist.
        auto still = std::make_shared<Videovorlage>(*v);
        still->kennung = QStringLiteral("still");
        Vorlagenelement fest = neuesElement(Elementart::Flaeche);
        fest.feld = QRectF(96, 64, 200, 100);
        fest.bewegung = Bewegungsart::Keine;
        still->layouts[static_cast<int>(kRandTafel)].elemente = {fest};
        const Videoszene liste = mitVorlage(videoBeispielszene(Videobild::Ergebnis), still);
        Videoszene paarTafel = mitVorlage(videoBeispielszene(Videobild::Paar), still);
        paarTafel.ecke1 = QStringLiteral("Tango");
        pruefe(uebergang(liste, paarTafel, 0) == zeichne(liste, basis), QStringLiteral("Tafel ohne Bewegung steht schon während des Abgangs"));
        // Uhrzeit in der Tafel: Das Bild muss mit der Uhr neu entstehen.
        auto uhrTafel = std::make_shared<Videovorlage>(*v);
        uhrTafel->kennung = QStringLiteral("uhrtafel");
        uhrTafel->layouts[static_cast<int>(kRandTafel)].elemente[2].text = QStringLiteral("{uhrzeit} {turnier}");
        Videoszene mitUhr = mitVorlage(Videoszene(), uhrTafel);
        pruefe(!vorlageZeigtUhrzeit(mitUhr), QStringLiteral("Uhrzeit gemeldet, obwohl die Tafel nicht gezeigt wird"));
        mitUhr.ecke1 = QStringLiteral("Tango");
        mitUhr.randfelder.insert(QStringLiteral("turnier"), QStringLiteral("Turnier der Tafel"));
        pruefe(vorlageZeigtUhrzeit(mitUhr), QStringLiteral("Uhrzeit in der Tafel am Rand bleibt stehen"));
        pruefe(fuellePlatzhalter(QStringLiteral("{turnier}"), randszene(mitUhr, kRandTafel)) == QStringLiteral("Turnier der Tafel"),
               QStringLiteral("Tafel am Rand nimmt das Turnier nicht aus ihren eigenen Feldern"));
        // Halbdurchsichtige Tafel: Der Hinweis auf den Alphakanal muss kommen, auch wenn sonst nichts im Bild ist.
        auto blass = std::make_shared<Videovorlage>(*v);
        blass->kennung = QStringLiteral("blass");
        blass->layouts[static_cast<int>(kRandTafel)].elemente[0].deckkraft = 0.5;
        Videoszene nurTafel = mitVorlage(Videoszene(), blass);
        nurTafel.ecke1 = QStringLiteral("Tango");
        pruefe(videoBrauchtAlpha(nurTafel, basis), QStringLiteral("halbdurchsichtige Tafel am Rand wird nicht gemeldet"));
        Videoszene nurTafelDeckend = mitVorlage(Videoszene(), v);
        nurTafelDeckend.ecke1 = QStringLiteral("Tango");
        pruefe(!videoBrauchtAlpha(nurTafelDeckend, basis), QStringLiteral("deckende Tafel am Rand gilt als halbdurchsichtig"));
    }

    // 3. Der Editor: Vorlage anlegen, Layout bauen, Elemente ändern, Rückgängig.
    VideoEditor ed({}, QString(), basis);
    pruefe(!ed.aktuell(), QStringLiteral("Editor beginnt nicht im Auslieferungszustand"));
    ed.zeigeEinblendung(Videobild::Paar);
    ed.fuegeEin(Elementart::Flaeche); // ohne Vorlage: nichts
    pruefe(ed.vorlagen().isEmpty(), QStringLiteral("Auslieferungszustand ließ sich ändern"));
    const QImage vorher = ed.bild(QSize(960, 540));
    ed.neueVorlage();
    pruefe(ed.aktuell() && ed.vorlagen().size() == 1, QStringLiteral("Neue Vorlage fehlt"));
    pruefe(ed.bild(QSize(960, 540)) == vorher, QStringLiteral("Neue Vorlage sieht anders aus als der Auslieferungszustand"));
    ed.beginneLayout(false);
    pruefe(ed.layout() && ed.layout()->hatBaustein(), QStringLiteral("Layout mit Baustein fehlt"));
    pruefe(ed.bild(QSize(960, 540)) == vorher, QStringLiteral("Layout mit Baustein sieht anders aus"));
    ed.fuegeEin(Elementart::Flaeche);
    ed.aendereElement(QStringLiteral("Lage"), [](Vorlagenelement &e) { e.feld = QRectF(96, 60, 900, 60); });
    ed.fuegeEin(Elementart::Text);
    ed.aendereElement(QStringLiteral("Text"), [](Vorlagenelement &e) {
        e.text = QStringLiteral("{veranstaltung} · {turnier}");
        e.feld = QRectF(104, 60, 880, 60);
    });
    pruefe(ed.auswahl() == 2 && ed.bild(QSize(960, 540)) != vorher, QStringLiteral("Textelement zeichnet nichts"));
    pruefe(!videoBrauchtAlpha(ed.szene(), ed.gestaltung()), QStringLiteral("deckendes Layout verlangt den Alphakanal"));
    pruefe(ed.hinweise().isEmpty(), QStringLiteral("unnötiger Hinweis: %1").arg(ed.hinweise()));
    // Schrift ohne Fläche darunter hat eine geglättete Kante und braucht deshalb den Alphakanal.
    ed.setzeFeld(ed.auswahl(), QRectF(104, 160, 880, 60));
    pruefe(videoBrauchtAlpha(ed.szene(), ed.gestaltung()), QStringLiteral("freistehende Schrift nicht erkannt"));
    ed.setzeFeld(ed.auswahl(), QRectF(40, 60, 880, 60));
    pruefe(ed.hinweise().contains(QStringLiteral("Sicherheitsrand")), QStringLiteral("Hinweis auf den Sicherheitsrand fehlt"));
    ed.setzeFeld(ed.auswahl(), QRectF(104, 60, 880, 60));
    ed.fuegeEin(Elementart::Flaeche);
    ed.aendereElement(QStringLiteral("Deckkraft"), [](Vorlagenelement &e) { e.deckkraft = 0.5; e.feld = QRectF(96, 140, 400, 80); });
    pruefe(videoBrauchtAlpha(ed.szene(), ed.gestaltung()), QStringLiteral("halbdurchsichtige Fläche nicht erkannt"));
    pruefe(ed.hinweise().contains(QStringLiteral("NDI")), QStringLiteral("Hinweis auf NDI/SDI fehlt"));
    ed.setzeFeld(ed.auswahl(), QRectF(-40, 140, 400, 80));
    const int schritte = ed.verlauf()->index();
    ed.beginneZiehen();
    for (int i = 0; i < 20; ++i)
        ed.zieheFeld(QRectF(100 + i * 10, 140, 400, 80));
    ed.beendeZiehen();
    pruefe(ed.verlauf()->index() == schritte + 1, QStringLiteral("Ziehen ist nicht ein Schritt"));
    pruefe(ed.layout()->elemente.at(ed.auswahl()).feld.left() == 290, QStringLiteral("Ziehen setzt die Lage nicht"));
    ed.verlauf()->undo();
    pruefe(ed.layout()->elemente.at(ed.auswahl()).feld.left() == -40, QStringLiteral("Rückgängig nach dem Ziehen stimmt nicht"));
    ed.verlauf()->redo();
    ed.bewegungFrei();
    pruefe(ed.layout()->elemente.at(ed.auswahl()).bewegung == Bewegungsart::Frei && ed.layout()->elemente.at(ed.auswahl()).keyframes.size() >= 2,
           QStringLiteral("Stützpunkte fehlen"));
    ed.aendereElement(QStringLiteral("Stützpunkte"), [](Vorlagenelement &e) {
        e.keyframes = {Vorlagenkeyframe{0, -300, 0, 0, 1, Kurve::Linear}, Vorlagenkeyframe{400, 20, 0, 1, 1, Kurve::WeichAus},
                       Vorlagenkeyframe{600, 0, 0, 1, 1, Kurve::Weich}};
    });
    const Vorlagenelement frei = ed.layout()->elemente.at(ed.auswahl());
    pruefe(elementdauer(frei) == 600, QStringLiteral("Dauer der Stützpunkte: %1").arg(elementdauer(frei)));
    pruefe(elementzustand(frei, 0).dx == -300 && elementzustand(frei, 600).dx == 0 && elementzustand(frei, 5000).deckkraft == 1,
           QStringLiteral("Stützpunkte rechnen falsch"));
    pruefe(elementzustand(frei, 200).dx > -300 && elementzustand(frei, 200).dx < 20, QStringLiteral("Zwischenwert der Stützpunkte falsch"));
    ed.waehle(0);
    ed.setzeFeld(0, QRectF(480, 270, 960, 540)); // Baustein halb so groß
    pruefe(ed.bild(QSize(960, 540)) != vorher, QStringLiteral("verkleinerter Baustein ändert nichts"));
    ed.aendereStil(QStringLiteral("Farbe"), [](Vorlagenstil &s) { s.balkenVon = QColor(120, 0, 40); s.balkenBis = QColor(200, 40, 80); });
    ed.resize(1500, 900);
    ed.waehle(3);
    ed.grab().save(QDir(ordner).filePath(QStringLiteral("vorlageneditor.png")));
    ed.zeigeEinblendung(Videobild::Ergebnis);
    ed.beginneLayout(true);
    ed.waehle(1);
    ed.grab().save(QDir(ordner).filePath(QStringLiteral("vorlageneditor-elemente.png")));
    // Rückgängig springt zu der Einblendung, an der geändert wurde.
    ed.zeigeEinblendung(Videobild::Uhr);
    ed.verlauf()->undo();
    pruefe(ed.einblendung() == Videobild::Ergebnis && !ed.layout(), QStringLiteral("Rückgängig bleibt bei der falschen Einblendung"));
    ed.verlauf()->redo();
    ed.zeigeEinblendung(Videobild::Paar);

    // 3a. Duplizieren, Kopieren in eine andere Einblendung, Layout übernehmen, Tafel am Rand.
    {
        const int anfang = ed.verlauf()->index();
        ed.zeigeEinblendung(Videobild::Tanz);
        ed.beginneLayout(true);
        const int n = ed.layout() ? static_cast<int>(ed.layout()->elemente.size()) : 0;
        ed.waehle(1);
        ed.dupliziere();
        pruefe(ed.layout() && ed.layout()->elemente.size() == n + 1 && ed.auswahl() == 2
                   && ed.layout()->elemente.at(2).feld == ed.layout()->elemente.at(1).feld.translated(24, 24),
               QStringLiteral("Duplizieren legt keine versetzte Kopie an"));
        ed.kopiere();
        pruefe(ed.hatKopie(), QStringLiteral("Kopieren merkt nichts"));
        const Vorlagenelement kopiert = ed.layout()->elemente.at(2);
        ed.zeigeEinblendung(Videobild::Offizieller);
        ed.beginneLayout(false);
        ed.fuegeKopieEin();
        pruefe(ed.layout() && ed.layout()->elemente.size() == 2 && ed.layout()->elemente.last() == kopiert,
               QStringLiteral("Einfügen in eine andere Einblendung stimmt nicht"));
        ed.uebernimmLayoutVon(Videobild::Tanz);
        ed.zeigeEinblendung(Videobild::Tanz);
        const Vorlagenlayout tanz = *ed.layout();
        ed.zeigeEinblendung(Videobild::Offizieller);
        pruefe(ed.layout() && *ed.layout() == tanz, QStringLiteral("Layout übernehmen kopiert nicht"));
        // Die Maus: Element in der Zeichenfläche greifen, ziehen, loslassen. Ein Schritt zum Rückgängigmachen.
        {
            ed.zeigeEinblendung(Videobild::Tanz);
            ed.fuegeEin(Elementart::Flaeche);
            ed.setzeFeld(ed.auswahl(), QRectF(400, 300, 200, 100));
            const int index = ed.auswahl();
            ed.waehle(-1);
            auto *flaeche = ed.findChild<QWidget *>(QStringLiteral("zeichenflaeche"));
            pruefe(flaeche != nullptr, QStringLiteral("Zeichenfläche nicht gefunden"));
            if (flaeche) {
                QCoreApplication::processEvents();
                const double k = std::min(flaeche->width() / 1920.0, flaeche->height() / 1080.0);
                const QPointF null((flaeche->width() - 1920 * k) / 2, (flaeche->height() - 1080 * k) / 2);
                const auto maus = [&](QEvent::Type art, const QPointF &raster, Qt::MouseButton knopf, Qt::MouseButtons gedrueckt) {
                    const QPointF ort = null + raster * k;
                    QMouseEvent e(art, ort, flaeche->mapToGlobal(ort), knopf, gedrueckt, Qt::NoModifier);
                    QCoreApplication::sendEvent(flaeche, &e);
                };
                const int schritte = ed.verlauf()->index();
                maus(QEvent::MouseButtonPress, QPointF(500, 350), Qt::LeftButton, Qt::LeftButton);
                pruefe(ed.auswahl() == index, QStringLiteral("Klick in die Zeichenfläche wählt das Element nicht"));
                for (int dx = 20; dx <= 200; dx += 20)
                    maus(QEvent::MouseMove, QPointF(500 + dx, 350 + dx / 2.0), Qt::NoButton, Qt::LeftButton);
                maus(QEvent::MouseButtonRelease, QPointF(700, 450), Qt::LeftButton, Qt::NoButton);
                const QRectF feld = ed.layout()->elemente.at(index).feld;
                pruefe(feld == QRectF(600, 400, 200, 100), QStringLiteral("Ziehen mit der Maus: Feld liegt bei %1/%2 statt 600/400").arg(feld.x()).arg(feld.y()));
                pruefe(ed.verlauf()->index() == schritte + 1, QStringLiteral("Ziehen mit der Maus ist nicht ein Schritt"));
                // Am Griff unten rechts größer ziehen.
                maus(QEvent::MouseButtonPress, QPointF(800, 500), Qt::LeftButton, Qt::LeftButton);
                maus(QEvent::MouseMove, QPointF(860, 540), Qt::NoButton, Qt::LeftButton);
                maus(QEvent::MouseButtonRelease, QPointF(860, 540), Qt::LeftButton, Qt::NoButton);
                const QRectF gross = ed.layout()->elemente.at(index).feld;
                pruefe(gross == QRectF(600, 400, 260, 140), QStringLiteral("Griff mit der Maus: Feld ist %1×%2 statt 260×140").arg(gross.width()).arg(gross.height()));
                // Ein Bild behält an der Ecke sein Seitenverhältnis, auch frei gezogen; an der Seite nicht.
                {
                    const int vorBild = ed.verlauf()->index();
                    const QString pfad = QDir(ordner).filePath(QStringLiteral("sponsor-9-4.png"));
                    QImage sponsor(900, 400, QImage::Format_RGB32);
                    sponsor.fill(Qt::red);
                    QString grund;
                    pruefe(sponsor.save(pfad) && ed.fuegeBildEin(pfad, &grund), QStringLiteral("Bild 900×400 nicht eingefügt: %1").arg(grund));
                    const auto lage = [&] { return ed.layout()->elemente.at(ed.auswahl()).feld; };
                    const QRectF ganz = lage();
                    maus(QEvent::MouseButtonPress, ganz.bottomLeft(), Qt::LeftButton, Qt::LeftButton);
                    maus(QEvent::MouseMove, ganz.bottomLeft() + QPointF(164, -92), Qt::NoButton, Qt::LeftButton);
                    maus(QEvent::MouseButtonRelease, ganz.bottomLeft() + QPointF(164, -92), Qt::LeftButton, Qt::NoButton);
                    const QRectF klein = lage();
                    pruefe(klein.width() < ganz.width() - 100 && std::abs(klein.width() / klein.height() - 900.0 / 400.0) < 0.01 && klein.topRight() == ganz.topRight(),
                           QStringLiteral("Bild an der Ecke gezogen: Rahmen %1×%2 statt im Verhältnis 9:4").arg(klein.width()).arg(klein.height()));
                    const QPointF unten(klein.center().x(), klein.bottom());
                    maus(QEvent::MouseButtonPress, unten, Qt::LeftButton, Qt::LeftButton);
                    maus(QEvent::MouseMove, unten + QPointF(0, 60), Qt::NoButton, Qt::LeftButton);
                    maus(QEvent::MouseButtonRelease, unten + QPointF(0, 60), Qt::LeftButton, Qt::NoButton);
                    pruefe(lage().width() == klein.width() && lage().height() > klein.height() + 40, QStringLiteral("Bild an der Seite gezogen: Rahmen lässt sich nicht frei ändern"));
                    while (ed.verlauf()->index() > vorBild)
                        ed.verlauf()->undo();
                    ed.waehle(index);
                }
                // Ein Klick ins Leere hebt die Auswahl auf.
                maus(QEvent::MouseButtonPress, QPointF(1700, 1000), Qt::LeftButton, Qt::LeftButton);
                maus(QEvent::MouseButtonRelease, QPointF(1700, 1000), Qt::LeftButton, Qt::NoButton);
                pruefe(ed.auswahl() == -1 || ed.auswahl() != index, QStringLiteral("Klick neben das Element lässt es gewählt"));
            }
        }
        // Eine eingebettete Schrift reist beim Einfügen in eine andere Vorlage mit.
        {
            QString fehler;
            pruefe(ed.ladeSchrift(QStringLiteral(":/schrift/Inter-Bold.otf"), &fehler), QStringLiteral("Schriftdatei nicht geladen: %1").arg(fehler));
            const QString quelle = ed.gewaehlt();
            const QString familie = ed.aktuell()->stil.schrift;
            ed.zeigeEinblendung(Videobild::Tanz);
            ed.fuegeEin(Elementart::Text);
            ed.aendereElement(QStringLiteral("Schrift"), [&familie](Vorlagenelement &e) { e.schrift = familie; });
            ed.kopiere();
            ed.neueVorlage();
            pruefe(ed.gewaehlt() != quelle && ed.aktuell() && ed.aktuell()->schriften.isEmpty(), QStringLiteral("neue Vorlage ist nicht leer"));
            ed.zeigeEinblendung(Videobild::Tanz);
            ed.beginneLayout(false);
            ed.fuegeKopieEin();
            pruefe(ed.aktuell() && ed.aktuell()->schriften.size() == 1 && ed.layout() && ed.layout()->elemente.last().schrift == familie,
                   QStringLiteral("eingebettete Schrift reist beim Einfügen nicht mit"));
            ed.zeigeVorlage(quelle);
        }
        // Ein Element „je Zeile“ wäre in einer Einblendung ohne Zeilen unsichtbar.
        ed.zeigeEinblendung(Videobild::Ergebnis);
        ed.beginneLayout(true);
        for (int i = 0; i < ed.layout()->elemente.size(); ++i)
            if (ed.layout()->elemente.at(i).jeZeile) {
                ed.waehle(i);
                break;
            }
        ed.kopiere();
        ed.zeigeEinblendung(Videobild::Offizieller);
        ed.fuegeKopieEin();
        pruefe(ed.layout() && !ed.layout()->elemente.last().jeZeile, QStringLiteral("Element je Zeile bleibt in der Bauchbinde unsichtbar"));
        ed.zeigeEinblendung(kRandTafel);
        ed.beginneLayout(false); // für die Tafel gibt es keinen Baustein
        pruefe(ed.layout() && !ed.layout()->hatBaustein() && ed.layout()->elemente.size() >= 3, QStringLiteral("Tafel am Rand bekommt kein Layout aus Elementen"));
        ed.fuegeEin(Elementart::Baustein);
        pruefe(ed.layout() && !ed.layout()->hatBaustein(), QStringLiteral("Baustein im Layout der Tafel am Rand"));
        ed.grab().save(QDir(ordner).filePath(QStringLiteral("vorlageneditor-tafel.png")));
        ed.zeigeEinblendung(Videobild::Ergebnis);
        ed.beginneLayout(true);
        ed.setzeBeispielzeilen(12);
        ed.zeigeRandstuecke(true);
        pruefe(vorlagenzeilen(ed.szene()) == 12, QStringLiteral("Zeilenzahl der Beispieldaten wirkt nicht"));
        pruefe(!ed.hinweise().isEmpty(), QStringLiteral("zwölf Zeilen passen nicht ins Bild und es steht kein Hinweis da"));
        ed.grab().save(QDir(ordner).filePath(QStringLiteral("vorlageneditor-volle-liste.png")));
        ed.setzeBeispielzeilen(0);
        ed.zeigeRandstuecke(false);
        while (ed.verlauf()->index() > anfang)
            ed.verlauf()->undo();
        ed.zeigeEinblendung(Videobild::Paar);
    }

    // 3b. Der Weg eines Ungeübten: Einblendung anklicken und ziehen, ergänzen, zerlegen, einzelne Teile ändern.
    {
        const int anfang = ed.verlauf()->index();
        ed.zeigeEinblendung(Videobild::Offizieller);
        pruefe(!ed.layout(), QStringLiteral("Offizielle haben schon ein Layout"));
        auto *flaeche = ed.findChild<QWidget *>(QStringLiteral("zeichenflaeche"));
        QCoreApplication::processEvents();
        const double k = std::min(flaeche->width() / 1920.0, flaeche->height() / 1080.0);
        const QPointF null((flaeche->width() - 1920 * k) / 2, (flaeche->height() - 1080 * k) / 2);
        const auto maus = [&](QEvent::Type art, const QPointF &raster, Qt::MouseButton knopf, Qt::MouseButtons gedrueckt,
                              Qt::KeyboardModifiers mit = Qt::NoModifier) {
            const QPointF ort = null + raster * k;
            QMouseEvent e(art, ort, flaeche->mapToGlobal(ort), knopf, gedrueckt, mit);
            QCoreApplication::sendEvent(flaeche, &e);
        };
        const auto ziehe = [&](const QPointF &von, const QPointF &nach) {
            maus(QEvent::MouseButtonPress, von, Qt::LeftButton, Qt::LeftButton);
            maus(QEvent::MouseMove, (von + nach) / 2, Qt::NoButton, Qt::LeftButton);
            maus(QEvent::MouseMove, nach, Qt::NoButton, Qt::LeftButton);
            maus(QEvent::MouseButtonRelease, nach, Qt::LeftButton, Qt::NoButton);
        };
        const auto klick = [&](const QPointF &p, Qt::KeyboardModifiers mit = Qt::NoModifier) {
            maus(QEvent::MouseButtonPress, p, Qt::LeftButton, Qt::LeftButton, mit);
            maus(QEvent::MouseButtonRelease, p, Qt::LeftButton, Qt::NoButton, mit);
        };
        const QRectF inhalt = ed.bausteinInhalt();
        pruefe(inhalt.width() < 1900 && inhalt.height() < 400 && inhalt.top() > 700, QStringLiteral("sichtbarer Teil der Bauchbinde falsch bestimmt"));
        klick(QPointF(960, 300));
        pruefe(!ed.layout(), QStringLiteral("Klick neben die Einblendung legt ein Layout an"));
        ziehe(inhalt.center(), inhalt.center() - QPointF(0, 300));
        pruefe(ed.layout() && ed.layout()->hatBaustein() && std::abs(ed.rahmen().top() - (inhalt.top() - 300)) <= 6,
               QStringLiteral("Einblendung lässt sich nicht gleich anfassen und verschieben"));
        ed.fuegeNeuEin(Elementart::Text, true);
        pruefe(ed.layout()->elemente.size() == 3 && !videoBrauchtAlpha(ed.szene(), ed.gestaltung()), QStringLiteral("Text mit Hintergrund stimmt nicht"));
        pruefe(ed.gruppeVon(ed.auswahl()).size() == 2, QStringLiteral("Text und Hintergrund sind keine Gruppe"));
        const Vorlagenelement eigener = ed.layout()->elemente.last();
        const QRectF rahmenVorher = ed.rahmenVon(0);
        ed.zerlege();
        pruefe(ed.layout() && !ed.layout()->hatBaustein() && ed.layout()->elemente.last() == eigener, QStringLiteral("Zerlegen verliert eigene Elemente"));
        pruefe(ed.gewaehlte().size() > 5 && std::abs(ed.rahmen().top() - rahmenVorher.top()) <= 8 && std::abs(ed.rahmen().left() - rahmenVorher.left()) <= 8,
               QStringLiteral("Zerlegen verliert die Lage der Einblendung"));
        pruefe(std::abs(ed.rahmen().width() - rahmenVorher.width()) <= 1, QStringLiteral("Zerlegen ändert die Breite: %1 statt %2").arg(ed.rahmen().width()).arg(rahmenVorher.width()));
        // Die Gruppe als Ganzes ziehen, dann mit einem zweiten Klick nur den Namen wählen.
        int name = -1;
        for (int i = 0; i < ed.layout()->elemente.size(); ++i)
            if (ed.layout()->elemente.at(i).fassung == QLatin1String("name") && ed.istZuSehen(i))
                name = i;
        pruefe(name >= 0, QStringLiteral("kein Name unter den Teilen"));
        // Anderer Inhalt: Der mitgelieferte Name geht, ein eigener bleibt; Ergänzen ändert nichts.
        {
            Vorlagenelement x = ed.layout()->elemente.at(name);
            const QString mitgeliefert = x.name;
            ed.setzeText(x, QStringLiteral("Paar: ") + x.text);
            pruefe(!mitgeliefert.isEmpty() && x.name == mitgeliefert, QStringLiteral("Ergänzter Text verliert den Namen"));
            ed.setzeText(x, QStringLiteral("{uhrzeit}"));
            pruefe(x.name.isEmpty() && x.text == QLatin1String("{uhrzeit}"), QStringLiteral("Name passt nicht mehr zum Inhalt"));
            x.name = QStringLiteral("Meine Uhr");
            ed.setzeText(x, QStringLiteral("{ort}"));
            pruefe(x.name == QLatin1String("Meine Uhr"), QStringLiteral("eigener Name geht verloren"));
        }
        const auto feld = [&](int i) { return ed.layout()->elemente.at(i).feld; };
        const QRectF nameVorher = feld(name), erstesVorher = feld(0);
        const int schritte = ed.verlauf()->index();
        ziehe(nameVorher.center(), nameVorher.center() + QPointF(0, 100));
        const QPointF d = feld(name).topLeft() - nameVorher.topLeft();
        pruefe(d.y() > 90 && feld(0).topLeft() - erstesVorher.topLeft() == d && feld(name).size() == nameVorher.size(), QStringLiteral("Gruppe bleibt beim Ziehen nicht zusammen"));
        pruefe(ed.verlauf()->index() == schritte + 1, QStringLiteral("Ziehen einer Gruppe ist nicht ein Schritt"));
        klick(feld(name).center());
        pruefe(ed.gewaehlte() == QList<int>{name}, QStringLiteral("zweiter Klick wählt nicht das einzelne Teil"));
        // Änderungen gelten für beide Fassungen (mit und ohne Flagge).
        ed.setzeSchriftgroesse(90);
        int gross = 0;
        for (const Vorlagenelement &e : ed.layout()->elemente)
            gross += e.fassung == QLatin1String("name") && e.groesse == 90;
        pruefe(gross == 2, QStringLiteral("nur %1 von 2 Fassungen des Namens geändert").arg(gross));
        klick(QPointF(1700, 60));
        pruefe(ed.gewaehlte().isEmpty(), QStringLiteral("Klick ins Leere hebt die Auswahl nicht auf"));
        klick(feld(name).center());
        pruefe(ed.gewaehlte().size() > 5, QStringLiteral("erster Klick wählt nicht die Gruppe"));
        // Der größere Name schiebt die zweite Zeile weiter, der Balken trägt beide.
        for (int i = 0; i < ed.layout()->elemente.size(); ++i)
            if (ed.layout()->elemente.at(i).fassung == QLatin1String("zusatz") && ed.istZuSehen(i))
                pruefe(feld(i).top() >= feld(name).bottom() - 1 && feld(name).height() >= 100, QStringLiteral("größerer Name überdeckt die zweite Zeile"));
        for (int i = 0; i < ed.layout()->elemente.size(); ++i)
            if (ed.layout()->elemente.at(i).folgt == QLatin1String("balken") && ed.layout()->elemente.at(i).mindestbreite > 0 && feld(i).height() > 100)
                pruefe(feld(i).top() <= feld(name).top() && feld(i).bottom() >= feld(name).bottom() + 50, QStringLiteral("Balken wächst nicht mit dem Namen"));
        // Größer ziehen: Schrift und Abstände gehen im selben Maß mit.
        const QRectF ganz = ed.rahmen();
        ed.setzeRahmen(QRectF(ganz.topLeft(), ganz.size() * 0.5));
        pruefe(ed.layout()->elemente.at(name).groesse == 45 && std::abs(ed.rahmen().width() - ganz.width() / 2) < 1, QStringLiteral("Gruppe verkleinert die Schrift nicht mit"));
        ed.loescheAuswahl();
        pruefe(ed.layout()->elemente.size() == 2, QStringLiteral("Löschen einer Gruppe lässt Teile stehen"));
        // Die Eingabetaste gehört dem Feld und schließt den Editor nicht.
        QKeyEvent eingabe(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QCoreApplication::sendEvent(&ed, &eingabe);
        pruefe(ed.result() == 0, QStringLiteral("Eingabetaste schließt den Editor"));
        // Doppelklick auf den eigenen Text führt ins Textfeld.
        maus(QEvent::MouseButtonDblClick, eigener.feld.center(), Qt::LeftButton, Qt::LeftButton);
        maus(QEvent::MouseButtonRelease, eigener.feld.center(), Qt::LeftButton, Qt::NoButton);
        pruefe(ed.gewaehlte().size() == 1 && ed.layout()->elemente.at(ed.auswahl()).text == eigener.text, QStringLiteral("Doppelklick wählt den Text nicht"));
        // Verständliche Namen im Textfeld, die alten Schlüssel in der Datei.
        for (const Videobild b : {Videobild::Paar, Videobild::Ergebnis, Videobild::Tanz, Videobild::Siegerehrung})
            for (const Platzhalter &x : vorlagenPlatzhalter(true)) {
                const QString t = QStringLiteral("Nr. {%1} – {unbekannt}").arg(x.name);
                pruefe(ohneKlarnamen(mitKlarnamen(t, b), b) == t, QStringLiteral("Klarname von {%1} ist nicht eindeutig").arg(x.name));
            }
        // Zerlegen und Gruppen überstehen die Datei.
        Videovorlage zurueck;
        pruefe(vorlageAusText(vorlageAlsText(*ed.aktuell()), zurueck) && zurueck == *ed.aktuell(), QStringLiteral("Gruppen gehen in der Datei verloren"));
        while (ed.verlauf()->index() > anfang)
            ed.verlauf()->undo();
        ed.zeigeEinblendung(Videobild::Paar);
    }

    // 4. Datei: Rundlauf mit Bild, beschädigte und fremde Dateien.
    QImage muster(64, 32, QImage::Format_ARGB32);
    muster.fill(QColor(0, 160, 90, 128));
    const QString musterpfad = QDir(ordner).filePath(QStringLiteral("vorlage-muster.png"));
    muster.save(musterpfad);
    QString meldung;
    pruefe(ed.fuegeBildEin(musterpfad, &meldung), QStringLiteral("Bild nicht aufgenommen: %1").arg(meldung));
    pruefe(ed.aktuell()->bilder.size() == 1, QStringLiteral("Bild nicht in der Vorlage"));
    pruefe(ed.setzeLogo(musterpfad, &meldung) && ed.aktuell()->bilder.size() == 1, QStringLiteral("dasselbe Bild doppelt abgelegt"));
    pruefe(!ed.fuegeBildEin(QDir(ordner).filePath(QStringLiteral("gibt-es-nicht.png")), &meldung) && !meldung.isEmpty(),
           QStringLiteral("fehlendes Bild ohne Meldung"));
    const QString datei = QDir(ordner).filePath(QStringLiteral("vorlage-probe.") + QLatin1String(kVideovorlageEndung));
    pruefe(ed.speichereDatei(datei, &meldung), QStringLiteral("Speichern: %1").arg(meldung));
    Videovorlage gelesen;
    pruefe(ladeVideovorlage(datei, gelesen, &meldung), QStringLiteral("Laden: %1").arg(meldung));
    pruefe(gelesen == *ed.aktuell(), QStringLiteral("Datei-Rundlauf ändert die Vorlage"));
    Videovorlage ausText;
    pruefe(vorlageAusText(vorlageAlsText(*ed.aktuell()), ausText) && ausText == *ed.aktuell(), QStringLiteral("Text-Rundlauf ändert die Vorlage"));
    const QImage mitBild = ed.bild(QSize(960, 540));
    pruefe(ed.ladeDatei(datei, &meldung) && ed.vorlagen().size() == 2, QStringLiteral("Laden im Editor: %1").arg(meldung));
    pruefe(ed.vorlagen().at(0).kennung != ed.vorlagen().at(1).kennung && ed.vorlagen().at(0).name != ed.vorlagen().at(1).name,
           QStringLiteral("geladene Vorlage nicht eindeutig"));
    pruefe(ed.bild(QSize(960, 540)) == mitBild, QStringLiteral("geladene Vorlage sieht anders aus"));
    ed.loescheVorlage();
    pruefe(ed.vorlagen().size() == 1 && !ed.aktuell(), QStringLiteral("Löschen der Vorlage"));
    ed.verlauf()->undo();
    pruefe(ed.vorlagen().size() == 2, QStringLiteral("Rückgängig nach dem Löschen"));
    Videovorlage kaputt;
    pruefe(!vorlageAusText("{\"art\":\"etwas-anderes\"}", kaputt, &meldung) && !meldung.isEmpty(), QStringLiteral("fremde Datei angenommen"));
    pruefe(!vorlageAusText("kein json", kaputt, &meldung), QStringLiteral("beschädigte Datei angenommen"));
    QByteArray neuer = vorlageAlsText(*ed.aktuell());
    neuer.replace("\"format\":1", "\"format\":99");
    pruefe(!vorlageAusText(neuer, kaputt, &meldung) && !meldung.isEmpty(), QStringLiteral("neueres Format angenommen"));

    // 5. Steuerfenster: Vorlage wählen, senden, wechseln. Was auf Sendung ist, behält seine Vorlage.
    {
        Veranstaltung v = druckDemo();
        VideoSteuerung st(v);
        st.setzeTurnier(0);
        int gespeichert = 0;
        st.speichereVorlagen = [&](const QList<Videovorlage> &liste, const QString &wahl) {
            ++gespeichert;
            setzeVideovorlagen(v, liste, wahl);
        };
        Videovorlage glas;
        glas.kennung = QStringLiteral("glas");
        glas.name = QStringLiteral("Glas");
        Vorlagenlayout l = bausteinlayout();
        Vorlagenelement f = neuesElement(Elementart::Flaeche);
        f.feld = QRectF(96, 60, 400, 80);
        f.deckkraft = 0.5;
        l.elemente << f;
        glas.layouts.insert(static_cast<int>(Videobild::Paar), l);
        st.waehle(Videobild::Paar);
        pruefe(!st.vorschauBrauchtAlpha(), QStringLiteral("Steuerfenster: Auslieferungszustand verlangt den Alphakanal"));
        st.setzeVorlagen({glas}, glas.kennung);
        pruefe(gespeichert == 1 && v.videovorlagen.size() == 1 && v.videovorlage == "glas", QStringLiteral("Steuerfenster speichert die Vorlage nicht"));
        pruefe(videovorlagenDer(v) == QList<Videovorlage>{glas}, QStringLiteral("Vorlage kommt verändert aus der Veranstaltung"));
        pruefe(gewaehlteVideovorlage(v) && *gewaehlteVideovorlage(v) == glas, QStringLiteral("gewählte Vorlage der Veranstaltung"));
        pruefe(st.vorschauBrauchtAlpha(), QStringLiteral("Steuerfenster erkennt die halbdurchsichtige Vorschau nicht"));
        st.waehle(Videobild::Tanz);
        pruefe(!st.vorschauBrauchtAlpha(), QStringLiteral("Einblendung ohne eigenes Layout verlangt den Alphakanal"));
        st.waehle(Videobild::Paar);
        st.setzeAusgabeAktiv(true);
        pruefe(st.sende(), QStringLiteral("Steuerfenster: Senden mit Vorlage"));
        pruefe(st.sendungBrauchtAlpha(), QStringLiteral("Steuerfenster erkennt die halbdurchsichtige Sendung nicht"));
        pruefe(st.sendegestaltung().vorlage && st.sendegestaltung().vorlage->kennung == glas.kennung, QStringLiteral("Sendung ohne Vorlage"));
        st.waehleVorlage(QString());
        pruefe(st.vorlagenkennung().isEmpty() && v.videovorlage.empty() && v.videovorlagen.size() == 1, QStringLiteral("Abwählen der Vorlage"));
        pruefe(!st.vorschauBrauchtAlpha(), QStringLiteral("Vorschau zeigt noch die abgewählte Vorlage"));
        pruefe(st.sendungBrauchtAlpha() && st.sendegestaltung().vorlage, QStringLiteral("Abwählen ändert, was auf Sendung ist"));
        pruefe(st.sende() && !st.sendungBrauchtAlpha() && !st.sendegestaltung().vorlage, QStringLiteral("neues Senden nimmt die neue Wahl nicht"));
        QString grund;
        pruefe(st.ladeVorlagendatei(datei, &grund) && st.vorlagen().size() == 2 && st.vorlagenkennung() == st.vorlagen().at(1).kennung,
               QStringLiteral("Steuerfenster lädt die Datei nicht: %1").arg(grund));
        // Dieselbe Datei noch einmal: In der Liste heißt jede Vorlage anders, auch anders als die mitgelieferten Sätze.
        {
            const QList<Videovorlage> vorher = st.vorlagen();
            Videovorlage wieSatz = glas;
            wieSatz.name = videosaetze().first().name;
            const QString satzdatei = QDir(ordner).filePath(QStringLiteral("wie-satz.tzvideo"));
            pruefe(st.ladeVorlagendatei(datei, &grund) && speichereVideovorlage(wieSatz, satzdatei, &grund) && st.ladeVorlagendatei(satzdatei, &grund),
                   QStringLiteral("Vorlage lässt sich nicht noch einmal laden: %1").arg(grund));
            if (const auto *wahl = st.findChild<QComboBox *>(QStringLiteral("videovorlagenwahl"))) {
                QStringList namen;
                for (int i = 0; i < wahl->count(); ++i)
                    namen << wahl->itemText(i);
                pruefe(namen.size() == 1 + videosaetze().size() + vorher.size() + 2 && namen.removeDuplicates() == 0,
                       QStringLiteral("Liste „Vorlage“ führt gleiche Namen: %1").arg(namen.join(QStringLiteral(", "))));
            } else {
                pruefe(false, QStringLiteral("Auswahl „Vorlage“ nicht gefunden"));
            }
            st.setzeVorlagen(vorher, vorher.last().kennung);
        }
        pruefe(!st.ladeVorlagendatei(musterpfad, &grund) && !grund.isEmpty() && st.vorlagen().size() == 2, QStringLiteral("Bilddatei als Vorlage angenommen"));
        st.resize(1400, 900);
        for (QTabWidget *reiter : st.findChildren<QTabWidget *>())
            for (int i = 0; i < reiter->count(); ++i)
                if (reiter->tabText(i).contains(QStringLiteral("Darstellung")))
                    reiter->setCurrentIndex(i);
        st.grab().save(QDir(ordner).filePath(QStringLiteral("steuerfenster-vorlage.png")));
        st.nimmWeg();
        st.setzeAusgabeAktiv(false);
        // Eine zweite Steuerung liest die Vorlagen aus der Veranstaltung.
        VideoSteuerung zweite(v);
        pruefe(zweite.vorlagen().size() == 2 && zweite.vorlagenkennung() == st.vorlagenkennung(), QStringLiteral("Vorlagen nicht aus der Veranstaltung gelesen"));
    }

    // 5-1. Mitgelieferte Sätze: alle Dateien da, jede Einblendung zeichnet, mit kurzen, langen und vielen Zeilen, ohne Mangel.
    for (const Videosatz &satz : videosaetze()) {
        const auto v = videosatz(satz.kennung);
        pruefe(v && v->name == satz.name && v->kennung == satz.kennung, QStringLiteral("Satz %1 lässt sich nicht laden").arg(satz.kennung));
        if (!v)
            continue;
        pruefe(videosatz(satz.kennung) == v, QStringLiteral("Satz %1 wird mehrmals geladen").arg(satz.kennung));
        QSet<QString> benutzt;
        for (const Vorlagenlayout &l : v->layouts)
            for (const Vorlagenelement &e : l.elemente)
                if (e.art == Elementart::Bild)
                    benutzt << e.bild;
        pruefe(benutzt.size() == v->bilder.size(), QStringLiteral("Satz %1: %2 Bilder, %3 benutzt").arg(satz.kennung).arg(v->bilder.size()).arg(benutzt.size()));
        pruefe(v->layouts.contains(static_cast<int>(Videobild::Paar)) && v->layouts.contains(static_cast<int>(Videobild::Ergebnis)),
               QStringLiteral("Satz %1 hat keine Bauchbinde oder kein Ergebnis").arg(satz.kennung));
        for (const Videobild b : alleVideobilder())
            for (const auto &[lang, zeilen] : {std::pair(false, 0), std::pair(true, 0), std::pair(false, kVideoZeilenJeSeite)}) {
                if (zeilen && videoformVon(b) != Videoform::Liste)
                    continue;
                const Videoszene s = mitVorlage(videoBeispielszene(b, lang, zeilen), v);
                const QImage bild = zeichne(s, basis);
                pruefe(gedeckt(bild) > 500, QStringLiteral("Satz %1, %2: zeichnet nichts").arg(satz.kennung, videobildName(b)));
                pruefe(vorlagenmaengel(s).isEmpty(), QStringLiteral("Satz %1, %2: %3").arg(satz.kennung, videobildName(b), vorlagenmaengel(s).join(QLatin1Char(' '))));
                if (!zeilen)
                    bild.save(QDir(ordner).filePath(QStringLiteral("%1-%2%3.png").arg(satz.kennung.mid(5), videobildKennung(b), lang ? QStringLiteral("-lang") : QString())));
            }
    }

    // 5-2. Steuerfenster mit Satz: In der Veranstaltung steht nur die Kennung, je Turnier geht ein anderer.
    {
        Veranstaltung v = druckDemo();
        VideoSteuerung st(v);
        st.speichereVorlagen = [&](const QList<Videovorlage> &liste, const QString &wahl) { setzeVideovorlagen(v, liste, wahl); };
        st.speichereTurniervorlage = [&](int t, const QString &k) { v.turniere.at(static_cast<std::size_t>(t)).videovorlage = k.toStdString(); };
        st.setzeTurnier(0);
        st.waehle(Videobild::Paar);
        const QString dtv = QStringLiteral("satz:dtv"), pd = QStringLiteral("satz:wdsf-pd");
        st.waehleVorlage(dtv);
        pruefe(v.videovorlage == dtv.toStdString() && v.videovorlagen.empty(), QStringLiteral("Satz landet als Inhalt in der Veranstaltung"));
        pruefe(gewaehlteVideovorlage(v) == videosatz(dtv) && st.geltendeVorlage() == dtv && st.vorschauBrauchtAlpha(), QStringLiteral("Satz gilt nicht"));
        VideoSteuerung zweite(v);
        zweite.setzeTurnier(0);
        pruefe(zweite.geltendeVorlage() == dtv, QStringLiteral("zweites Fenster kennt den Satz nicht"));
        st.waehleTurniervorlage(pd);
        pruefe(st.geltendeVorlage() == pd && st.vorlagenkennung() == dtv, QStringLiteral("Vorlage des Turniers gilt nicht"));
        zweite.aktualisiere();
        pruefe(zweite.geltendeVorlage() == pd, QStringLiteral("Vorlage des Turniers kommt am zweiten Fenster nicht an"));
        if (v.turniere.size() > 1) {
            st.setzeTurnier(1);
            pruefe(st.geltendeVorlage() == dtv, QStringLiteral("Vorlage eines Turniers gilt auch für ein anderes"));
            st.setzeTurnier(0);
            pruefe(st.geltendeVorlage() == pd, QStringLiteral("Vorlage des Turniers nach dem Zurückwechseln"));
        }
        st.resize(1400, 900);
        for (QTabWidget *reiter : st.findChildren<QTabWidget *>())
            for (int i = 0; i < reiter->count(); ++i)
                if (reiter->tabText(i).contains(QStringLiteral("Darstellung")))
                    reiter->setCurrentIndex(i);
        if (auto *wahl = st.findChild<QComboBox *>(QStringLiteral("videoturniervorlage"))) {
            pruefe(wahl->isEnabled() && wahl->currentData().toString() == pd && wahl->count() == 2 + videosaetze().size(), QStringLiteral("Auswahl der Turniervorlage"));
            wahl->parentWidget()->grab().save(QDir(ordner).filePath(QStringLiteral("steuerfenster-satz.png")));
        }
        st.waehleTurniervorlage(QStringLiteral("-"));
        pruefe(st.geltendeVorlage().isEmpty() && !st.vorschauBrauchtAlpha(), QStringLiteral("Auslieferungszustand für ein Turnier"));
        st.waehleTurniervorlage(QStringLiteral("satz:gibt-es-nicht"));
        pruefe(st.geltendeVorlage() == dtv, QStringLiteral("unbekannte Vorlage des Turniers: nicht wie die Veranstaltung"));
        // Ein Satz einer neueren Fassung: Auslieferungszustand, die Wahl bleibt in der Datei stehen.
        v.videovorlage = "satz:neuer";
        VideoSteuerung dritte(v);
        dritte.speichereVorlagen = st.speichereVorlagen;
        pruefe(dritte.geltendeVorlage().isEmpty() && dritte.vorlagenkennung() == QLatin1String("satz:neuer"), QStringLiteral("Satz einer neueren Fassung"));

        Turnier t;
        pruefe(vorgeschlagenerVideosatz(t) == dtv, QStringLiteral("Vorschlag für ein DTV-Turnier"));
        for (const auto &[form, soll] : {std::pair("WDSF Grand Slam", "satz:wdsf-grandslam"), std::pair("WDSF WM", "satz:wdsf-world-european"),
                                         std::pair("WDSF KM", "satz:wdsf-world-european"), std::pair("WDSF World Open", "satz:wdsf-open"),
                                         std::pair("WDSF Pd World Cup", "satz:wdsf-pd")}) {
            t.turnierform = form;
            pruefe(vorgeschlagenerVideosatz(t) == QLatin1String(soll), QStringLiteral("Vorschlag für %1: %2").arg(QLatin1String(form), vorgeschlagenerVideosatz(t)));
        }
    }

    // 5-3. Editor: Ein Satz ist nur zu sehen, die Kopie lässt sich ändern.
    {
        const QString pd = QStringLiteral("satz:wdsf-pd");
        VideoEditor e({}, pd, basis);
        e.zeigeEinblendung(Videobild::KissAndCry);
        pruefe(e.gewaehlt() == pd && e.gezeigt() && !e.aktuell() && !e.layout(), QStringLiteral("Editor: Satz ist änderbar"));
        e.grab().save(QDir(ordner).filePath(QStringLiteral("vorlageneditor-satz.png")));
        e.loescheVorlage();
        pruefe(e.gewaehlt() == pd && e.vorlagen().isEmpty(), QStringLiteral("Editor: Satz gelöscht"));
        e.kopiereVorlage();
        pruefe(e.vorlagen().size() == 1 && e.aktuell() && e.layout() && e.aktuell()->bilder == videosatz(pd)->bilder && e.gewaehlt() != pd,
               QStringLiteral("Editor: Kopie eines Satzes"));
    }

    // 5-4. Fertige Grafiken aus einem Ordner.
    {
        const QString pfad = QDir(ordner).filePath(QStringLiteral("grafiken"));
        QDir(pfad).removeRecursively();
        QDir().mkpath(pfad);
        const auto lege = [&pfad](const QString &name, QSize gr, QRect voll, QColor f) {
            QImage b(gr, QImage::Format_ARGB32);
            b.fill(qRgba(200, 0, 0, 1)); // Alpha 1: zu sehen ist davon nichts
            for (int y = voll.top(); y <= voll.bottom(); ++y)
                for (int x = voll.left(); x <= voll.right(); ++x)
                    b.setPixelColor(x, y, f);
            b.save(pfad + QLatin1Char('/') + name);
        };
        lege(QStringLiteral("Couples Lower.png"), {3840, 2160}, {400, 1700, 3000, 240}, QColor(10, 200, 30, 180));
        lege(QStringLiteral("Hintergrund.png"), {1920, 1080}, {0, 0, 1920, 1080}, QColor(20, 20, 90));
        lege(QStringLiteral("Ergebnis Zeile.png"), {1500, 72}, {0, 0, 1500, 72}, QColor(200, 200, 200));
        lege(QStringLiteral("leer.png"), {100, 100}, {0, 0, 0, 0}, Qt::black);
        const QList<Grafikdatei> dateien = grafikenIn(pfad);
        pruefe(dateien.size() == 4, QStringLiteral("Ordner: %1 Grafiken").arg(dateien.size()));
        pruefe(saetzeMitDateinamen(dateien).isEmpty(), QStringLiteral("Ordner passt zu einem Satz"));
        Videovorlage v;
        QString grund;
        pruefe(vorlageAusGrafiken(dateien, v, &grund), QStringLiteral("Ordner nicht eingelesen: %1").arg(grund));
        const Vorlagenlayout paar = v.layouts.value(static_cast<int>(Videobild::Paar));
        pruefe(!paar.elemente.isEmpty() && paar.elemente.first().art == Elementart::Bild && paar.elemente.first().feld == QRectF(200, 850, 1500, 120),
               QStringLiteral("Grafik in doppelter Größe liegt nicht an ihrer Stelle"));
        const Vorlagenlayout erg = v.layouts.value(static_cast<int>(Videobild::Ergebnis));
        pruefe(erg.elemente.size() > 2 && erg.elemente.at(0).name == QLatin1String("Hintergrund") && !erg.elemente.at(0).jeZeile && erg.elemente.at(1).jeZeile,
               QStringLiteral("Liste aus Grafiken: Hintergrund hinten, Balken je Zeile"));
        pruefe(v.bilder.size() == 3, QStringLiteral("%1 Bilder statt 3").arg(v.bilder.size()));
        meldeVorlageAn(v);
        pruefe(vorlagenbild(paar.elemente.first().bild).size() == QSize(3000, 240), QStringLiteral("Rand der Grafik nicht abgeschnitten"));
        pruefe(!vorlageAusGrafiken({}, v, &grund) && !grund.isEmpty(), QStringLiteral("leerer Ordner angenommen"));

        // Dieselben Dateinamen wie ein mitgelieferter Satz: sein Aufbau, die neuen Bilder.
        QDir(pfad).removeRecursively();
        QDir().mkpath(pfad);
        for (const char *n : {"mainbar.png", "startnr.png", "dance.png", "resultbar2.png", "resultbar3.png"})
            lege(QString::fromLatin1(n), {400, 200}, {40, 20, 200, 100}, QColor(0, 0, 200));
        const QList<Grafikdatei> wie = grafikenIn(pfad);
        pruefe(saetzeMitDateinamen(wie) == QStringList{QStringLiteral("satz:dtv")}, QStringLiteral("Dateinamen des Satzes nicht erkannt"));
        QStringList fehlt;
        pruefe(vorlageWieSatz(QStringLiteral("satz:dtv"), wie, v, &fehlt, &grund), QStringLiteral("Aufbau eines Satzes: %1").arg(grund));
        pruefe(fehlt.size() == 3 && fehlt.contains(QStringLiteral("background.jpg")), QStringLiteral("fehlende Dateien: %1").arg(fehlt.join(QLatin1Char(' '))));
        const Vorlagenlayout alt = videosatz(QStringLiteral("satz:dtv"))->layouts.value(static_cast<int>(Videobild::Paar));
        const Vorlagenlayout neu = v.layouts.value(static_cast<int>(Videobild::Paar));
        // Der Balken ist das erste Bild; darunter liegt nur der Streifen mit Turnier und Runde.
        const auto balken = [](const Vorlagenlayout &l) {
            const auto i = std::find_if(l.elemente.begin(), l.elemente.end(), [](const Vorlagenelement &e) { return e.art == Elementart::Bild; });
            return i == l.elemente.end() ? Vorlagenelement() : *i;
        };
        pruefe(alt.elemente.size() == neu.elemente.size() && !balken(neu).bild.isEmpty() && balken(neu).bild != balken(alt).bild
                   && neu.elemente.last().text == alt.elemente.last().text,
               QStringLiteral("Aufbau des Satzes nicht übernommen"));
        // mainbar.png: 3024 Punkte breit auf halbe Größe ab 207/836; das neue Bild füllt dieselbe Breite.
        const double k = 0.5 * 3024 / 400;
        const QRectF soll(207 + 40 * k, 836 + 20 * k, 200 * k, 100 * k);
        const QRectF ist = balken(neu).feld;
        pruefe(std::abs(ist.x() - soll.x()) < 1 && std::abs(ist.y() - soll.y()) < 1 && std::abs(ist.width() - soll.width()) < 1,
               QStringLiteral("neues Bild liegt bei %1/%2 statt %3/%4").arg(ist.x()).arg(ist.y()).arg(soll.x()).arg(soll.y()));
        Grafikordnerdialog d(pfad);
        Videovorlage x;
        pruefe(!d.leer() && d.baue(x, nullptr, &grund) && x.layouts == v.layouts, QStringLiteral("Dialog baut etwas anderes"));
        d.grab().save(QDir(ordner).filePath(QStringLiteral("grafiken-aus-ordner.png")));
        QDir(pfad).removeRecursively();
    }

    // 5a. Zerlegen verrutscht nichts: Bild jeder Bauchbinde vorher und nachher gleich, bis auf Kantenglättung; mit und ohne Logo.
    // Nicht die Siegerehrung: Sie zeichnet den ersten Platz größer, die Teile gelten für alle Plätze.
    for (const bool mitLogo : {false, true}) {
        Videogestaltung g = basis;
        QImage logo(400, 300, QImage::Format_ARGB32);
        logo.fill(QColor(20, 120, 60));
        g.logoPfad = mitLogo ? QDir(ordner).filePath(QStringLiteral("zerlegen-logo.png")) : QString();
        if (mitLogo)
            logo.save(g.logoPfad);
        VideoEditor e({}, QString(), g);
        e.neueVorlage();
        for (const Videobild b : {Videobild::Tanz, Videobild::Paar, Videobild::Offizieller, Videobild::Infotext, Videobild::AlsNaechstes}) {
            e.zeigeEinblendung(b);
            const QImage ganz = e.bild(QSize(1920, 1080));
            e.zerlege();
            const QImage teile = e.bild(QSize(1920, 1080));
            int anders = 0;
            for (int y = 0; y < ganz.height(); ++y)
                for (int x = 0; x < ganz.width(); ++x) {
                    const QRgb p = ganz.pixel(x, y), q = teile.pixel(x, y);
                    anders += std::max({std::abs(qRed(p) - qRed(q)), std::abs(qGreen(p) - qGreen(q)), std::abs(qBlue(p) - qBlue(q))}) > 60;
                }
            const QString datei = QStringLiteral("zerlegen-%1-%2").arg(static_cast<int>(b)).arg(mitLogo ? QStringLiteral("logo") : QStringLiteral("ohne"));
            ganz.save(QDir(ordner).filePath(datei + QStringLiteral("-vorher.png")));
            teile.save(QDir(ordner).filePath(datei + QStringLiteral("-nachher.png")));
            pruefe(anders < 300, QStringLiteral("%1: Zerlegen verändert das Bild an %2 Punkten").arg(datei).arg(anders));
        }
    }

    // 5a-2. Kopie eines Satzes, deren Listen kein Hintergrundbild haben: Das Bild der offiziellen Blätter hält das Video nicht auf.
    {
        const Videovorlage kopie = ohneHintergrundbild(*videosatz(QStringLiteral("satz:dtv")));
        const auto fest = [](const Videovorlage &v, Videobild b) {
            const QList<Vorlagenelement> e = v.layouts.value(static_cast<int>(b)).elemente;
            return std::any_of(e.begin(), e.end(), [](const Vorlagenelement &x) { return x.art == Elementart::Bild && x.feld.contains(QRectF(1, 1, 1918, 1078)); });
        };
        pruefe(fest(kopie, Videobild::Qualifizierte) && !fest(kopie, Videobild::Ergebnis) && !hatHintergrundbild(kopie),
               QStringLiteral("Kopie des Satzes ohne Listenbild: Ausgangslage stimmt nicht"));
        const auto v = std::make_shared<const Videovorlage>(mitHintergrundvideo(kopie));
        for (const auto &[b, soll] : {std::pair(Videobild::Ergebnis, true), std::pair(Videobild::Einteilung, true), std::pair(Videobild::Wertungsgericht, true),
                                      std::pair(Videobild::Qualifizierte, false), std::pair(Videobild::Tanzpunkte, false), std::pair(Videobild::Paar, false)}) {
            Videoszene s;
            s.bild = b;
            s.form = videoformVon(b);
            pruefe(zeigtHintergrundvideo(mitVorlage(s, v)) == soll,
                   QStringLiteral("Kopie des Satzes ohne Listenbild: Hintergrundvideo hinter Einblendung %1 %2").arg(static_cast<int>(b)).arg(soll ? QStringLiteral("fehlt") : QStringLiteral("zu viel")));
        }
    }

    // 5a-2b. Steuerfenster auf 1280×720: Im Reiter der Signalwege ist jeder Knopf ohne Querrollen zu sehen.
    for (const double mal : {1.0, 1.15}) {
        const QFont vorherSchrift = QApplication::font();
        QFont schrift = vorherSchrift;
        schrift.setPointSizeF(schrift.pointSizeF() * mal);
        QApplication::setFont(schrift);
        {
            Veranstaltung v = druckDemo();
            VideoSteuerung st(v);
            st.show();
            st.resize(1280, 690);
            QCoreApplication::processEvents();
            const QString wo = QStringLiteral("Steuerfenster auf 1280×720, Schrift %1 %: ").arg(qRound(mal * 100));
            const auto *zeile = st.findChild<VideoSignalzeile *>();
            QScrollArea *rollt = nullptr;
            for (QTabWidget *reiter : st.findChildren<QTabWidget *>())
                for (int i = 0; i < reiter->count(); ++i)
                    if (zeile && reiter->widget(i)->isAncestorOf(zeile)) {
                        reiter->setCurrentIndex(i);
                        rollt = qobject_cast<QScrollArea *>(reiter->widget(i));
                    }
            QCoreApplication::processEvents();
            st.grab().save(QDir(ordner).filePath(QStringLiteral("steuerfenster-signale-%1.png").arg(qRound(mal * 100))));
            pruefe(rollt && rollt->widget()->minimumSizeHint().width() <= rollt->viewport()->width() && rollt->horizontalScrollBar()->maximum() == 0,
                   wo + QStringLiteral("Reiter der Signalwege braucht %1 Punkte Breite, sichtbar sind %2")
                            .arg(rollt ? rollt->widget()->minimumSizeHint().width() : -1).arg(rollt ? rollt->viewport()->width() : -1));
            for (const VideoSignalzeile *z : st.findChildren<VideoSignalzeile *>())
                for (const QWidget *k : z->findChildren<QWidget *>())
                    if (k->isVisible() && (qobject_cast<const QAbstractButton *>(k) || qobject_cast<const QComboBox *>(k)))
                        pruefe(z->rect().contains(QRect(k->mapTo(z, QPoint(0, 0)), k->size())), wo + QStringLiteral("„%1“: ein Bedienelement ragt hinaus").arg(VideoSignalzeile::titel(z->art())));
            st.close();
        }
        QApplication::setFont(vorherSchrift);
    }

    // 5a-3. Kleiner Bildschirm (1280×720, oben die Titelleiste): Der Editor lässt sich so klein machen, und alles bleibt erreichbar;
    // auch mit 15 % breiterer Schrift.
    for (const double mal : {1.0, 1.15}) {
        const QFont vorherSchrift = QApplication::font();
        QFont schrift = vorherSchrift;
        schrift.setPointSizeF(schrift.pointSizeF() * mal);
        QApplication::setFont(schrift);
        {
            VideoEditor e({}, QString(), basis);
            e.neueVorlage();
            e.zeigeEinblendung(Videobild::Ergebnis);
            e.beginneLayout(true);
            e.waehle(1);
            e.show();
            QCoreApplication::processEvents();
            const QSize platz(1280, 690);
            e.resize(platz);
            QCoreApplication::processEvents();
            const QString wo = QStringLiteral("Editor auf 1280×720, Schrift %1 %: ").arg(qRound(mal * 100));
            pruefe(e.width() <= platz.width() && e.height() <= platz.height(),
                   wo + QStringLiteral("mindestens %1×%2").arg(e.minimumSizeHint().width()).arg(e.minimumSizeHint().height()));
            const QRect bildschirm(QPoint(0, 0), platz);
            for (QTabWidget *reiter : e.findChildren<QTabWidget *>())
                for (int i = 0; i < reiter->count(); ++i) {
                    reiter->setCurrentIndex(i);
                    QCoreApplication::processEvents();
                    e.grab().save(QDir(ordner).filePath(QStringLiteral("vorlageneditor-1280-%1-%2.png").arg(qRound(mal * 100)).arg(i)));
                    const auto *rollt = qobject_cast<QScrollArea *>(reiter->currentWidget());
                    pruefe(rollt && (mal > 1 || rollt->horizontalScrollBar()->maximum() == 0), wo + QStringLiteral("Reiter „%1“ ist seitlich abgeschnitten").arg(reiter->tabText(i)));
                }
            QList<QWidget *> bedienung;
            for (QWidget *k : e.findChildren<QWidget *>())
                if (k->isVisible() && (qobject_cast<QAbstractButton *>(k) || qobject_cast<QAbstractSpinBox *>(k) || qobject_cast<QComboBox *>(k) || qobject_cast<QAbstractSlider *>(k))) {
                    bool inRollbereich = false; // dort holt der Rollbalken heran, was nicht zu sehen ist
                    for (QWidget *p = k->parentWidget(); p; p = p->parentWidget())
                        inRollbereich = inRollbereich || qobject_cast<QAbstractScrollArea *>(p) || qobject_cast<QTabBar *>(p) || qobject_cast<QAbstractSpinBox *>(p);
                    if (!inRollbereich)
                        bedienung << k;
                }
            pruefe(bedienung.size() > 20, wo + QStringLiteral("nur %1 Bedienelemente gefunden").arg(bedienung.size()));
            for (qsizetype i = 0; i < bedienung.size(); ++i) {
                const auto lage = [&](const QWidget *k) { return QRect(k->mapTo(&e, QPoint(0, 0)), k->size()); };
                const auto *knopf = qobject_cast<const QAbstractButton *>(bedienung[i]);
                const QString name = knopf ? knopf->text() : bedienung[i]->accessibleName();
                pruefe(bildschirm.contains(lage(bedienung[i])) && bedienung[i]->width() >= std::min(bedienung[i]->minimumSizeHint().width(), bedienung[i]->sizeHint().width()),
                       wo + QStringLiteral("„%1“ ist nicht ganz zu sehen").arg(name));
                for (qsizetype j = i + 1; j < bedienung.size(); ++j)
                    pruefe(!lage(bedienung[i]).intersects(lage(bedienung[j])), wo + QStringLiteral("„%1“ überdeckt anderes").arg(name));
            }
            const auto *flaeche = e.findChild<QWidget *>(QStringLiteral("zeichenflaeche"));
            pruefe(flaeche && flaeche->width() >= 320 && flaeche->height() >= 180, wo + QStringLiteral("Zeichenfläche nur %1×%2").arg(flaeche ? flaeche->width() : 0).arg(flaeche ? flaeche->height() : 0));
            for (const QListWidget *l : e.findChildren<QListWidget *>())
                pruefe(l->viewport()->height() >= 2 * l->fontMetrics().height(), wo + QStringLiteral("eine Liste ist nur %1 hoch").arg(l->viewport()->height()));
        }
        QApplication::setFont(vorherSchrift);
    }

    // 5b. Programmende bei offenem Editor: Das Textfeld gibt beim Abbau den Fokus ab, seine Änderung darf nicht ins Leere gehen.
    {
        auto *offen = new VideoEditor({}, QString(), basis);
        offen->show();
        offen->activateWindow();
        offen->neueVorlage();
        offen->zeigeEinblendung(Videobild::Paar);
        offen->beginneLayout(false);
        offen->fuegeEin(Elementart::Text);
        const QString text = mitKlarnamen(offen->layout()->elemente.at(offen->auswahl()).text, Videobild::Paar);
        QCoreApplication::processEvents();
        QLineEdit *feld = nullptr;
        for (QLineEdit *x : offen->findChildren<QLineEdit *>())
            if (x->text() == text)
                feld = x;
        pruefe(feld != nullptr, QStringLiteral("Textfeld des Editors nicht gefunden"));
        if (feld) {
            feld->setFocus();
            QKeyEvent taste(QEvent::KeyPress, Qt::Key_X, Qt::NoModifier, QStringLiteral("x"));
            QCoreApplication::sendEvent(feld, &taste);
            pruefe(feld->hasFocus(), QStringLiteral("Textfeld hat keinen Fokus"));
            bool zuSpaet = false;
            QObject::connect(feld, &QLineEdit::editingFinished, feld, [&] { zuSpaet = !qobject_cast<VideoEditor *>(feld->window()); });
            delete offen;
            pruefe(!zuSpaet, QStringLiteral("Textfeld meldet sich erst nach dem Abbau des Editors"));
        } else {
            delete offen;
        }
    }

    // 6. Alles rückgängig: wieder der Anfang.
    while (ed.verlauf()->canUndo())
        ed.verlauf()->undo();
    pruefe(ed.vorlagen().isEmpty() && ed.bild(QSize(960, 540)) == vorher, QStringLiteral("Rückgängig bis zum Anfang stimmt nicht"));
    return fehler;
}

} // namespace tz
