// Selbsttest des Vorlageneditors und der Vorlagen (Teil von --video-beispiele).
// Bedient den Editor ohne Maus, schreibt Bildschirmfotos und prüft, was sich
// rechnen lässt: Rundlauf der Datei, unveränderter Auslieferungszustand,
// Rückgängig, Erkennung halbdurchsichtiger Einblendungen, Bewegungsbögen.
#include "videoeditor.h"

#include "demo.h"

#include <QDir>
#include <QPainter>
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
        Videoszene vier = videoBeispielszene(Videobild::Podest);
        vier.zeilen << vier.zeilen.last();
        pruefe(!vorlagenmaengel(mitVorlage(vier, v)).isEmpty(), QStringLiteral("vierte Karte außerhalb des Bilds nicht gemeldet"));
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

    // 6. Alles rückgängig: wieder der Anfang.
    while (ed.verlauf()->canUndo())
        ed.verlauf()->undo();
    pruefe(ed.vorlagen().isEmpty() && ed.bild(QSize(960, 540)) == vorher, QStringLiteral("Rückgängig bis zum Anfang stimmt nicht"));
    return fehler;
}

} // namespace tz
