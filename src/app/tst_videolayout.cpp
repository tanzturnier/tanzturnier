// Auswahl, Lage, Kopien und Zerlegen im Editor der Videovorlagen (videolayout.h).
#include "videolayout.h"

#include <QtTest>

#include <algorithm>

using namespace tz;

namespace {

Vorlagenelement element(Elementart art, const QRectF &feld, const QString &gruppe = {})
{
    Vorlagenelement e = neuesElement(art);
    e.feld = feld;
    e.gruppe = gruppe;
    e.mindestbreite = 0;
    return e;
}

Vorlagenlayout layout(const QList<Vorlagenelement> &elemente)
{
    Vorlagenlayout l;
    l.elemente = elemente;
    return l;
}

const QRectF kFeld(100, 200, 300, 60);

} // namespace

class TestVideolayout : public QObject
{
    Q_OBJECT
private slots:
    void gruppe()
    {
        const Vorlagenlayout l = layout({element(Elementart::Text, kFeld, "a"), element(Elementart::Text, kFeld), element(Elementart::Text, kFeld, "a")});
        QCOMPARE(elementgruppe(l, 0), QList<int>({0, 2}));
        QCOMPARE(elementgruppe(l, 1), QList<int>({1}));
        QVERIFY(elementgruppe(l, 3).isEmpty());
        QVERIFY(elementgruppe(l, -1).isEmpty());
    }

    void auswahl()
    {
        QCOMPARE(auswahlAus({3, 1, 2}, 2, 4), (Elementauswahl{2, {1, 3}}));
        QCOMPARE(auswahlAus({3, 1}, -1, 4), (Elementauswahl{1, {3}})); // ohne Vorgabe führt das hinterste
        QCOMPARE(auswahlAus({3, 1, -1, 4}, 4, 4), (Elementauswahl{1, {3}}));
        QCOMPARE(auswahlAus({}, 0, 4), Elementauswahl());
        // Nach dem Löschen bleibt nur, was es noch gibt; ohne Hauptelement ist nichts gewählt.
        QCOMPARE(bereinigt({1, {0, 1, 2, 5, -1}}, 3), (Elementauswahl{1, {0, 2}}));
        QCOMPARE(bereinigt({3, {0}}, 3), Elementauswahl());
        QCOMPARE(bereinigt({-1, {0}}, 3), Elementauswahl());
    }

    void klickMitUmschalttaste()
    {
        QCOMPARE(umgeschaltet({0, 4}, {1, 2}, true), QList<int>({0, 4, 1, 2}));
        QCOMPARE(umgeschaltet({0, 1, 2}, {1, 2}, false), QList<int>({0}));
        QCOMPARE(umgeschaltet({0, 1}, {1, 2}, true), QList<int>({0, 1, 2})); // nichts doppelt
    }

    void quellenZumUebernehmen()
    {
        Videovorlage v;
        for (const Videobild b : {Videobild::Paar, Videobild::Tanz, kRandTafel, kRandUhr})
            v.layouts.insert(static_cast<int>(b), {});
        QCOMPARE(QSet<Videobild>({Videobild::Tanz, Videobild::Paar}), ([&] { const auto q = layoutquellen(v, Videobild::Ergebnis); return QSet<Videobild>(q.begin(), q.end()); })());
        QCOMPARE(layoutquellen(v, Videobild::Paar), QList<Videobild>({Videobild::Tanz})); // nicht sich selbst
        QCOMPARE(layoutquellen(v, kRandTafel), QList<Videobild>({kRandUhr}));
    }

    void angabenZumAuftritt()
    {
        Vorlagenelement e = element(Elementart::Text, kFeld);
        const auto bei = [&e](Bewegungsart b) { e.bewegung = b; return bewegungsangaben(e); };
        QCOMPARE(bei(Bewegungsart::Keine), Bewegungsangaben());
        QCOMPARE(bei(Bewegungsart::Einblenden), (Bewegungsangaben{true, false, false}));
        QCOMPARE(bei(Bewegungsart::Wischen), (Bewegungsangaben{true, false, true}));
        QCOMPARE(bei(Bewegungsart::Schieben), (Bewegungsangaben{true, false, true}));
        QCOMPARE(bei(Bewegungsart::Frei), (Bewegungsangaben{false, true, true}));
        e.art = Elementart::Baustein; // bewegt sich, wie er mitgeliefert ist
        QCOMPARE(bei(Bewegungsart::Frei), Bewegungsangaben());
    }

    void naechsterSchrittUeberDemBild()
    {
        const Vorlagenlayout l = layout({element(Elementart::Baustein, kFeld), element(Elementart::Text, kFeld, "a"), element(Elementart::Text, kFeld, "a"),
                                         element(Elementart::Text, kFeld)});
        QCOMPARE(naechsterSchritt(nullptr, {}, true), Editorschritt::RandstueckZerlegen);
        QCOMPARE(naechsterSchritt(nullptr, {}, false), Editorschritt::Anklicken);
        QCOMPARE(naechsterSchritt(&l, {}, true), Editorschritt::Anklicken);
        QCOMPARE(naechsterSchritt(&l, {0, {}}, false), Editorschritt::BausteinZerlegen);
        QCOMPARE(naechsterSchritt(&l, {3, {}}, false), Editorschritt::Bearbeiten);
        QCOMPARE(naechsterSchritt(&l, {2, {1}}, false), Editorschritt::GruppeAufloesen);
        QCOMPARE(naechsterSchritt(&l, {2, {1, 3}}, false), Editorschritt::Gruppieren); // mehr als die Gruppe
        QCOMPARE(naechsterSchritt(&l, {3, {1}}, false), Editorschritt::Gruppieren);
    }

    void sichtbar()
    {
        Vorlagenelement nurMitOberzeile = element(Elementart::Text, kFeld), jeZeile = element(Elementart::Text, kFeld);
        nurMitOberzeile.bedingung = Zeigebedingung::WennGefuellt;
        nurMitOberzeile.bedingungFeld = QStringLiteral("oberzeile");
        jeZeile.jeZeile = true;
        jeZeile.bedingung = Zeigebedingung::WennGefuellt;
        jeZeile.bedingungFeld = QStringLiteral("rechts");
        const Vorlagenlayout l = layout({element(Elementart::Baustein, kFeld), nurMitOberzeile, jeZeile, element(Elementart::Logo, kFeld), element(Elementart::Flagge, kFeld)});
        Videoszene s;
        s.form = Videoform::Liste;
        QCOMPARE(sichtbareElemente(l, s, false), QSet<int>({0}));
        QCOMPARE(sichtbareElemente(l, s, true), QSet<int>({0, 3}));
        s.oberzeile = QStringLiteral("Endrunde");
        s.flagge = QStringLiteral("land/GER");
        s.zeilen.resize(2);
        QCOMPARE(sichtbareElemente(l, s, false), QSet<int>({0, 1, 4}));
        s.zeilen[1].rechts = QStringLiteral("TSC Musterstadt"); // eine Zeile genügt
        QCOMPARE(sichtbareElemente(l, s, false), QSet<int>({0, 1, 2, 4}));
        // Die Flagge je Zeile hängt nicht an der Flagge der Szene.
        Vorlagenelement zeilenflagge = element(Elementart::Flagge, kFeld);
        zeilenflagge.jeZeile = true;
        s.flagge.clear();
        QCOMPARE(sichtbareElemente(layout({zeilenflagge, element(Elementart::Flagge, kFeld)}), s, false), QSet<int>({0}));
    }

    void rahmenAbbilden()
    {
        Vorlagenelement e = element(Elementart::Text, QRectF(20, 10, 100, 40));
        e.groesse = 40;
        e.kleinste = 20;
        e.spaltenbreite = 30;
        e.keyframes = {{}};
        e.keyframes[0].dx = 5;
        e.jeZeile = true;
        Vorlagenlayout l = layout({e, element(Elementart::Text, kFeld)});
        l.zeileDy = 90;
        // Verschieben lässt Schrift und Zeilen, wie sie sind.
        bildeRahmenAb(l, {0}, QRectF(0, 0, 200, 100), QRectF(50, 60, 200, 100));
        QCOMPARE(l.elemente[0].feld, QRectF(70, 70, 100, 40));
        QCOMPARE(l.elemente[0].groesse, 40.0);
        QCOMPARE(l.zeileDy, 90.0);
        bildeRahmenAb(l, {0}, QRectF(50, 60, 200, 100), QRectF(50, 60, 400, 200));
        QCOMPARE(l.elemente[0].feld, QRectF(90, 80, 200, 80));
        QCOMPARE(l.elemente[0].groesse, 80.0);
        QCOMPARE(l.elemente[0].kleinste, 40.0);
        QCOMPARE(l.elemente[0].spaltenbreite, 60.0);
        QCOMPARE(l.elemente[0].keyframes[0].dx, 10.0);
        QCOMPARE(l.zeileDy, 180.0);
        QCOMPARE(l.elemente[1].feld, kFeld); // nicht gewählt
        bildeRahmenAb(l, {1}, QRectF(0, 0, 200, 100), QRectF(0, 0, 400, 200));
        QCOMPARE(l.zeileDy, 180.0); // der Zeilenabstand gehört nur zu Teilen je Zeile
        bildeRahmenAb(l, {0}, QRectF(0, 0, 400, 200), QRectF(0, 0, 4, 2)); // die Schrift bleibt lesbar
        QCOMPARE(l.elemente[0].groesse, 8.0);
        QCOMPARE(l.elemente[0].kleinste, 8.0);
    }

    void feldSetzen()
    {
        Vorlagenelement a = element(Elementart::Text, kFeld), b = element(Elementart::Text, QRectF(150, 200, 250, 60));
        a.fassung = b.fassung = QStringLiteral("name");
        Vorlagenlayout l = layout({a, b, element(Elementart::Bild, kFeld)});
        setzeElementfeld(l, 0, kFeld.adjusted(10, 5, 30, 15), kFeld);
        QCOMPARE(l.elemente[0].feld, kFeld.adjusted(10, 5, 30, 15));
        QCOMPARE(l.elemente[1].feld, QRectF(160, 205, 270, 70)); // die andere Fassung um dasselbe Maß
        QCOMPARE(l.elemente[2].feld, kFeld);
        Vorlagenlayout schmal = l;
        schmal.elemente[1].feld.setWidth(40);
        setzeElementfeld(schmal, 0, QRectF(100, 200, 100, 60), kFeld); // 200 schmaler, als die andere breit ist
        QCOMPARE(schmal.elemente[1].feld.width(), 8.0);
        const Vorlagenlayout vorher = l;
        setzeElementfeld(l, 0, QRectF(0, 0, 0.5, 10), kFeld);
        setzeElementfeld(l, 3, kFeld, kFeld);
        setzeElementfeld(l, -1, kFeld, kFeld);
        QCOMPARE(l, vorher);
    }

    // Eine Fläche, die so breit ist wie ihr Text: Die Breite im Bild ist ihre Mindestbreite.
    void feldNachText()
    {
        Vorlagenelement balken = element(Elementart::Flaeche, QRectF(100, 860, 1000, 150)), text = element(Elementart::Text, QRectF(120, 870, 900, 70)),
                        logo = element(Elementart::Logo, QRectF(1100, 860, 200, 150)), fremd = element(Elementart::Logo, QRectF(1400, 860, 200, 150));
        balken.mindestbreite = 400;
        balken.folgt = text.folgt = logo.folgt = QStringLiteral("balken");
        Vorlagenlayout l = layout({balken, text, logo, fremd});
        const QRectF gezeigt(100, 860, 600, 150); // schmaler gezeichnet als gespeichert
        setzeElementfeld(l, 0, QRectF(100, 860, 700, 150), gezeigt);
        QCOMPARE(l.elemente[0].feld, balken.feld);
        QCOMPARE(l.elemente[0].mindestbreite, 700.0);
        QCOMPARE(l.elemente[1].feld, text.feld);
        setzeElementfeld(l, 0, QRectF(100, 850, 1200, 160), gezeigt); // breiter als bisher erlaubt: alles geht mit
        QCOMPARE(l.elemente[0].feld, QRectF(100, 850, 1200, 160));
        QCOMPARE(l.elemente[0].mindestbreite, 1200.0);
        QCOMPARE(l.elemente[1].feld, QRectF(120, 870, 1100, 70));
        QCOMPARE(l.elemente[2].feld, QRectF(1300, 860, 200, 150));
        QCOMPARE(l.elemente[3].feld, fremd.feld);
    }

    void schriftgroesse()
    {
        Vorlagenelement text = element(Elementart::Text, QRectF(100, 200, 300, 50));
        text.groesse = 40;
        text.kleinste = 30;
        // Allein wächst das Feld nach beiden Seiten.
        Vorlagenlayout l = layout({text});
        setzeElementschrift(l, 0, 80);
        QCOMPARE(l.elemente[0].groesse, 80.0);
        QCOMPARE(l.elemente[0].feld, QRectF(100, 175, 300, 100));
        setzeElementschrift(l, 0, 20);
        QCOMPARE(l.elemente[0].kleinste, 20.0);
        QCOMPARE(l.elemente[0].feld.height(), 100.0); // kleiner wird es allein nicht
        // Im geräumigen Feld ist Platz.
        text.feld.setHeight(200);
        l = layout({text});
        setzeElementschrift(l, 0, 80);
        QCOMPARE(l.elemente[0].feld, text.feld);
        setzeElementschrift(l, 1, 10);
        QCOMPARE(l.elemente[0].groesse, 80.0);
    }

    void schriftgroesseInDerGruppe()
    {
        Vorlagenelement text = element(Elementart::Text, QRectF(100, 200, 300, 50), "g");
        text.groesse = 40;
        const QList<Vorlagenelement> teile = {element(Elementart::Flaeche, QRectF(90, 190, 400, 200), "g"), text, element(Elementart::Text, QRectF(100, 260, 300, 40), "g"),
                                              element(Elementart::Flagge, QRectF(420, 200, 60, 80), "g"), element(Elementart::Text, QRectF(100, 260, 300, 40))};
        Vorlagenlayout l = layout(teile);
        setzeElementschrift(l, 1, 80);
        QCOMPARE(l.elemente[1].feld, QRectF(100, 200, 300, 100));
        QCOMPARE(l.elemente[0].feld, QRectF(90, 190, 400, 250)); // die Fläche dahinter wächst
        QCOMPARE(l.elemente[2].feld, QRectF(100, 310, 300, 40)); // was darunter steht, rückt
        QCOMPARE(l.elemente[3].feld, QRectF(420, 225, 60, 80)); // die Flagge bleibt in der Mitte
        QCOMPARE(l.elemente[4].feld, teile[4].feld);
        // Unten am Rand wächst der Balken nach oben.
        l = layout(teile);
        for (Vorlagenelement &e : l.elemente)
            e.feld.translate(0, 620); // die Fläche endet bei 1010
        setzeElementschrift(l, 1, 80);
        QCOMPARE(l.elemente[0].feld, QRectF(90, 810 - 34, 400, 250));
        QCOMPARE(l.elemente[1].feld.top(), 820.0 - 34);
    }

    void duplizieren()
    {
        Vorlagenelement a = element(Elementart::Text, kFeld, "alt"), b = element(Elementart::Flaeche, kFeld, "alt");
        a.name = QStringLiteral("Name");
        a.fassung = QStringLiteral("name");
        b.folgt = QStringLiteral("balken");
        b.mindestbreite = 200;
        const QList<Vorlagenelement> alle = {element(Elementart::Baustein, kFeld), a, b, element(Elementart::Logo, kFeld)};
        const QRectF gezeigt(100, 200, 250, 60);
        const auto kopiere = [&](Vorlagenlayout &l, const QList<int> &welche) {
            return dupliziereElemente(l, welche, "neu", [&](int) { return gezeigt; }, [](const QString &n) { return n + u'2'; });
        };
        Vorlagenlayout l = layout(alle);
        QCOMPARE(kopiere(l, {1, 2}), QList<int>({3, 4})); // über dem obersten Original
        QCOMPARE(l.elemente.size(), 6);
        QCOMPARE(l.elemente[5], alle[3]);
        QCOMPARE(l.elemente[3].name, QStringLiteral("Name2"));
        QCOMPARE(l.elemente[3].feld, kFeld.translated(24, 24));
        QCOMPARE(l.elemente[3].gruppe, QStringLiteral("neu"));
        QCOMPARE(l.elemente[3].fassung, QStringLiteral("name+neu"));
        QCOMPARE(l.elemente[4].folgt, QStringLiteral("balken+neu"));
        QCOMPARE(l.elemente[4].mindestbreite, 200.0);
        // Allein: so breit, wie es zu sehen war, ohne Gruppe und Fassung.
        l = layout(alle);
        QCOMPARE(kopiere(l, {2}), QList<int>({3}));
        QCOMPARE(l.elemente[3].feld, gezeigt.translated(24, 24));
        QCOMPARE(l.elemente[3].mindestbreite, 0.0);
        QVERIFY(l.elemente[3].folgt.isEmpty() && l.elemente[3].gruppe.isEmpty());
        l = layout(alle);
        QVERIFY(kopiere(l, {0}).isEmpty()); // den Baustein gibt es nur einmal
        QCOMPARE(l, layout(alle));
    }

    void logoplatte()
    {
        const Vorlagenlayout vorher = elementlayout(Videobild::Paar);
        const auto logo = [](const Vorlagenlayout &l) {
            return *std::find_if(l.elemente.begin(), l.elemente.end(), [](const Vorlagenelement &e) { return e.art == Elementart::Logo; });
        };
        const auto platte = [](const Vorlagenlayout &l) {
            return *std::find_if(l.elemente.begin(), l.elemente.end(), [](const Vorlagenelement &e) { return e.farbe.stil == QLatin1String("logoplatte"); });
        };
        Vorlagenlayout l = vorher;
        passeLogoplatteAn(l, QSizeF(100, 100)); // quadratisch: die Platte so breit wie hoch
        QCOMPARE(logo(l).feld.width(), 128.0);
        QCOMPARE(platte(l).feld.width(), 168.0);
        l = vorher;
        passeLogoplatteAn(l, QSizeF(1000, 100)); // breite Logos enden bei 300
        QCOMPARE(logo(l).feld.width(), 260.0);
        QCOMPARE(platte(l).feld.width(), 300.0);
        for (int i = 0; i < l.elemente.size(); ++i) // Balken und Linie machen der Platte Platz
            if (const Vorlagenelement &e = vorher.elemente.at(i); !e.folgt.isEmpty() && e.mindestbreite > 0)
                QCOMPARE(l.elemente.at(i).mindestbreite, std::max(200.0, e.mindestbreite - 300));
    }

    void bausteinErsetzen()
    {
        const Vorlagenelement eigenes = element(Elementart::Text, kFeld), vorn = element(Elementart::Bild, kFeld);
        const Vorlagenlayout alt = layout({eigenes, element(Elementart::Baustein, QRectF(100, 50, 960, 540)), vorn});
        Vorlagenlayout teile = layout({element(Elementart::Flaeche, QRectF(200, 400, 600, 100)), element(Elementart::Text, QRectF(220, 410, 500, 80))});
        QCOMPARE(ersetzeBaustein(alt, teile), 1);
        QCOMPARE(teile.elemente.size(), 4);
        QCOMPARE(teile.elemente[0], eigenes);
        QCOMPARE(teile.elemente[1].feld, QRectF(200, 250, 300, 50)); // halb so groß, an der Stelle des Bausteins
        QCOMPARE(teile.elemente[2].feld, QRectF(210, 255, 250, 40));
        QCOMPARE(teile.elemente[3], vorn);
    }

    void platzFuerNeues()
    {
        const QRectF neu(96, 300, 600, 84);
        QCOMPARE(freierPlatz(neu, {}).top(), 54.0);
        QCOMPARE(freierPlatz(neu, {QRectF(0, 0, 1920, 200)}).top(), 54.0 + 7 * 24); // der erste Schritt unter 200
        QCOMPARE(freierPlatz(neu, {QRectF(1000, 0, 900, 1080)}).top(), 54.0); // daneben stört nichts
        QCOMPARE(freierPlatz(neu, {QRectF(0, 0, 1920, 1080)}).top(), 54.0);
    }

    void zeilenversatz()
    {
        Vorlagenlayout l;
        l.zeileDx = 10;
        l.zeileDy = 90;
        QCOMPARE(vorlagenversatz(l, 7), QPointF(70, 630));
        l.umbruchNach = 3;
        l.umbruchDx = 500;
        QCOMPARE(vorlagenversatz(l, 7), QPointF(10 + 1000, 90));
    }

    void ziehen()
    {
        const auto frei = Seitenverhaeltnis::Frei;
        QCOMPARE(gezogenerRahmen(kFeld, -1, {13, 21}, true, frei), kFeld.translated(13, 21));
        QCOMPARE(gezogenerRahmen(kFeld, -1, {13, 21}, false, frei).topLeft(), QPointF(112, 220)); // auf 4 Punkte
        QCOMPARE(gezogenerRahmen(kFeld, -1, {1, -141}, false, frei).topLeft(), QPointF(96, 54)); // Sicherheitsrand
        QCOMPARE(gezogenerRahmen(kFeld, -1, {713, 0}, false, frei).left(), 810.0); // Bildmitte
        QCOMPARE(gezogenerRahmen(kFeld, 3, {51, 99}, false, frei), QRectF(100, 200, 352, 60));
        QCOMPARE(gezogenerRahmen(kFeld, 3, {51, 99}, true, frei), QRectF(100, 200, 351, 60));
        QCOMPARE(gezogenerRahmen(kFeld, 7, {900, 0}, true, frei), QRectF(392, 200, 8, 60)); // nie schmaler als 8
        QCOMPARE(gezogenerRahmen(kFeld, 1, {0, -40}, true, frei), QRectF(100, 160, 300, 100));
        QCOMPARE(gezogenerRahmen(kFeld, 5, {0, 40}, true, frei), QRectF(100, 200, 300, 100));
        QCOMPARE(gezogenerRahmen(kFeld, 4, {300, 0}, true, frei), QRectF(100, 200, 600, 60));
    }

    void ziehenImVerhaeltnis()
    {
        const auto immer = Seitenverhaeltnis::Immer, ecken = Seitenverhaeltnis::AnDenEcken;
        QCOMPARE(gezogenerRahmen(kFeld, 4, {300, 0}, true, immer), QRectF(100, 200, 600, 120));
        QCOMPARE(gezogenerRahmen(kFeld, 4, {300, 0}, true, ecken), QRectF(100, 200, 600, 120));
        QCOMPARE(gezogenerRahmen(kFeld, 2, {300, 0}, true, immer), QRectF(100, 140, 600, 120)); // oben gezogen: die Unterkante steht
        QCOMPARE(gezogenerRahmen(kFeld, 3, {300, 0}, true, immer), QRectF(100, 200, 600, 120));
        QCOMPARE(gezogenerRahmen(kFeld, 3, {300, 0}, true, ecken), QRectF(100, 200, 600, 60)); // ein Bild ist an den Seiten frei
        QCOMPARE(gezogenerRahmen(kFeld, 5, {0, 60}, true, immer), QRectF(100, 200, 600, 120)); // unten bestimmt die Höhe
    }
};

QTEST_GUILESS_MAIN(TestVideolayout)
#include "tst_videolayout.moc"
