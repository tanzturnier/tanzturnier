// Layouts aus dem Designer: Platzhalter, Blatt nach Layout, Standardlayouts,
// Bilder einlesen. Die Werte je Urkunde/Startnummer liefert urkunden.cpp.

#include "druck.h"
#include "intern.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QImage>
#include <QImageReader>

#include <cmath>
#include <functional>

namespace tz {

using namespace druckintern;

namespace {

constexpr double kA4Breite = 210, kA4Hoehe = 297;

// Ein Durchgang: Literale über `literal`, Platzhalter aus `werte`.
QString ersetze(const QString &vorlage, const QHash<QString, QString> &werte,
                const std::function<QString(const QString &)> &literal)
{
    QString aus;
    QString stueck; // Literal seit dem letzten Platzhalter
    auto schiebe = [&] {
        if (!stueck.isEmpty())
            aus += literal ? literal(stueck) : stueck;
        stueck.clear();
    };
    const int n = static_cast<int>(vorlage.size());
    for (int i = 0; i < n; ++i) {
        const QChar c = vorlage[i];
        if (c == QLatin1Char('{') && i + 1 < n && vorlage[i + 1] == QLatin1Char('{')) {
            stueck += c;
            ++i;
            continue;
        }
        if (c == QLatin1Char('}') && i + 1 < n && vorlage[i + 1] == QLatin1Char('}')) {
            stueck += c;
            ++i;
            continue;
        }
        if (c == QLatin1Char('{')) {
            const int ende = static_cast<int>(vorlage.indexOf(QLatin1Char('}'), i + 1));
            if (ende > i) {
                const QString name = vorlage.mid(i + 1, ende - i - 1);
                const auto it = werte.constFind(name.trimmed().toLower());
                if (it != werte.constEnd()) {
                    schiebe();
                    aus += it.value(); // nicht weiter durchsucht
                    i = ende;
                    continue;
                }
            }
        }
        stueck += c;
    }
    schiebe();
    return aus;
}

// Literal übersetzen, Leerraum am Rand bleibt (", den " u. a. tragen ihn selbst).
QString uebersetzeLiteral(const QString &literal)
{
    const QString kern = literal.trimmed();
    if (kern.isEmpty())
        return literal;
    const int vorn = static_cast<int>(literal.indexOf(kern));
    return literal.left(vorn) + txOhneBezeichnung(kern) + literal.mid(vorn + kern.size());
}

LayoutObjekt textObjekt(double x, double y, double b, double h, const char *text, double punkt, bool fett = false,
                        int ausrichtung = layoutausrichtung::mitte | layoutausrichtung::vmitte)
{
    LayoutObjekt o;
    o.art = LayoutObjektArt::Text;
    o.x = x;
    o.y = y;
    o.b = b;
    o.h = h;
    o.text = text;
    o.punkt = punkt;
    o.fett = fett;
    o.ausrichtung = ausrichtung;
    return o;
}

LayoutObjekt linienObjekt(double x, double y, double b)
{
    LayoutObjekt o;
    o.art = LayoutObjektArt::Linie;
    o.x = x;
    o.y = y;
    o.b = b;
    o.h = 0;
    return o;
}

} // namespace

QString ersetzePlatzhalter(const QString &vorlage, const QHash<QString, QString> &werte)
{
    return ersetze(vorlage, werte, nullptr);
}

QList<QPair<QString, QString>> layoutPlatzhalter(LayoutArt art)
{
    if (art == LayoutArt::Startnummer)
        return {{QStringLiteral("startnummer"), QStringLiteral("Startnummer")},
                {QStringLiteral("kopf"), QStringLiteral("Kopfzeile aus dem Druckdialog")},
                {QStringLiteral("fuss"), QStringLiteral("Fußzeile aus dem Druckdialog (z. B. Sponsor)")},
                {QStringLiteral("paar"), QStringLiteral("Paar, „Partner / Partnerin“")},
                {QStringLiteral("name1"), QStringLiteral("Partner bzw. Einzelstarter oder Team")},
                {QStringLiteral("name2"), QStringLiteral("Partnerin")},
                {QStringLiteral("verein"), QStringLiteral("Verein")},
                {QStringLiteral("veranstaltung"), QStringLiteral("Titel der Veranstaltung")},
                {QStringLiteral("turnier"), QStringLiteral("Turnierbezeichnung (nur je Turnier)")},
                {QStringLiteral("klasse"), QStringLiteral("Startgruppe, Klasse, Turnierart (nur je Turnier)")},
                {QStringLiteral("datum"), QStringLiteral("Datum (Drucksprache)")},
                {QStringLiteral("ort"), QStringLiteral("Ort der Turnierstätte")}};
    return {{QStringLiteral("platz"), QStringLiteral("Platz, „1.“ (englisch „1“)")},
            {QStringLiteral("platzzeile"), QStringLiteral("„1. Platz“ bzw. „Place 1“")},
            {QStringLiteral("name"), QStringLiteral("Empfänger: Paar, bei 2 Urkunden je Paar die Person")},
            {QStringLiteral("name1"), QStringLiteral("Partner bzw. Einzelstarter oder Team")},
            {QStringLiteral("name2"), QStringLiteral("Partnerin")},
            {QStringLiteral("paar"), QStringLiteral("Paar, „Partner / Partnerin“")},
            {QStringLiteral("verein"), QStringLiteral("Verein")},
            {QStringLiteral("startnummer"), QStringLiteral("Startnummer")},
            {QStringLiteral("veranstaltung"), QStringLiteral("Titel der Veranstaltung")},
            {QStringLiteral("turnier"), QStringLiteral("Turnierbezeichnung (Drucksprache)")},
            {QStringLiteral("klasse"), QStringLiteral("Startgruppe, Klasse, Turnierart (Drucksprache)")},
            {QStringLiteral("datum"), QStringLiteral("Datum des Turniers (Drucksprache)")},
            {QStringLiteral("ort"), QStringLiteral("Ort der Turnierstätte")},
            {QStringLiteral("ortdatum"), QStringLiteral("„Ort, den Datum“")},
            {QStringLiteral("turnierleiter"), QStringLiteral("Name des Turnierleiters")},
            {QStringLiteral("turnierleiterzeile"), QStringLiteral("„Turnierleiter: Name“ (Drucksprache)")}};
}

QHash<QString, QString> beispielWerte(LayoutArt art, DruckSprache sprache)
{
    const Sprachrahmen rahmen(sprache);
    QHash<QString, QString> w;
    const QString tag = datum("2027-03-13");
    w[QStringLiteral("startnummer")] = QStringLiteral("123");
    w[QStringLiteral("name1")] = QStringLiteral("Max Mustermann");
    w[QStringLiteral("name2")] = QStringLiteral("Erika Musterfrau");
    w[QStringLiteral("paar")] = QStringLiteral("Max Mustermann / Erika Musterfrau");
    w[QStringLiteral("verein")] = QStringLiteral("TSC Beispielstadt");
    w[QStringLiteral("veranstaltung")] = QStringLiteral("Beispiel-Pokal 2027");
    w[QStringLiteral("turnier")] = bezeichnung(QStringLiteral("Hgr. D Standard"));
    w[QStringLiteral("klasse")] = bezeichnung(QStringLiteral("Hgr. D Standard"));
    w[QStringLiteral("datum")] = tag;
    w[QStringLiteral("ort")] = QStringLiteral("Musterstadt");
    if (art == LayoutArt::Startnummer) {
        w[QStringLiteral("kopf")] = w[QStringLiteral("veranstaltung")];
        w[QStringLiteral("fuss")] = QString();
        return w;
    }
    w[QStringLiteral("platz")] = platzAusgabe("1.");
    w[QStringLiteral("platzzeile")] = englisch() ? tx("Platz %1").arg(platzAusgabe("1.")) : QStringLiteral("1. Platz");
    w[QStringLiteral("name")] = w[QStringLiteral("paar")];
    w[QStringLiteral("ortdatum")] = QStringLiteral("Musterstadt") + tx(", den ") + tag;
    w[QStringLiteral("turnierleiter")] = QStringLiteral("Toni Turnierleiter");
    w[QStringLiteral("turnierleiterzeile")] = tx("Turnierleiter") + QStringLiteral(": Toni Turnierleiter");
    return w;
}

// Inhalt des Felds aus dem Objekt des Layouts; false = nichts zu setzen.
static bool setzeInhalt(FreiesFeld &f, const LayoutObjekt &o, const std::vector<LayoutBild> &bilder, const QHash<QString, QString> &werte)
{
    switch (o.art) {
    case LayoutObjektArt::Text: {
        f.text = ersetze(q(o.text), werte, o.uebersetzbar ? std::function<QString(const QString &)>(uebersetzeLiteral)
                                                          : nullptr);
        if (f.text.isEmpty())
            return false; // leeres Feld (z. B. ohne Verein) wird nicht gesetzt
        f.punkt = o.punkt;
        f.fett = o.fett;
        f.kursiv = o.kursiv;
        f.ausrichtung = o.ausrichtung;
        if (o.schrift != "Helvetica")
            f.schrift = q(o.schrift);
        break;
    }
    case LayoutObjektArt::Bild: {
        const LayoutBild *b = findeLayoutBild(bilder, o.bild);
        if (!b)
            return false;
        f.bild = QByteArray::fromBase64(QByteArray::fromStdString(b->daten));
        break;
    }
    case LayoutObjektArt::Linie:
        if (std::abs(o.h) < 1e-9) { // waagrecht: wie die feste Ausgabe (Linie an der Unterkante)
            f.y = o.y - 1;
            f.h = 1;
            f.linie = true;
        } else {
            f.strecke = true;
        }
        break;
    case LayoutObjektArt::Rahmen:
        f.rahmen = true;
        break;
    }
    return true;
}

FreieSeite layoutSeite(const Layout &l, const std::vector<LayoutBild> &bilder, const QHash<QString, QString> &werte,
                       DruckSprache sprache, bool mitHintergrund)
{
    const Sprachrahmen rahmen(sprache);
    FreieSeite s;
    if (!l.hintergrund.empty() && (l.hintergrundDrucken || mitHintergrund))
        if (const LayoutBild *b = findeLayoutBild(bilder, l.hintergrund))
            s.bildDaten = QByteArray::fromBase64(QByteArray::fromStdString(b->daten));
    for (const LayoutObjekt &o : l.objekte) {
        FreiesFeld f;
        f.x = o.x;
        f.y = o.y;
        f.b = o.b;
        f.h = o.h;
        const QString farbe = q(o.farbe);
        if (!farbe.isEmpty() && farbe.compare(QLatin1String("#000000"), Qt::CaseInsensitive) != 0)
            f.farbe = farbe;
        f.strichMm = o.strichMm;
        if (!setzeInhalt(f, o, bilder, werte))
            continue;
        s.felder << f;
    }
    return s;
}

Layout standardUrkundenLayout(const Urkundeneinstellung &e)
{
    namespace a = layoutausrichtung;
    Layout l;
    l.name = e.aufVordruck ? "Urkunde (Vordruck)" : "Urkunde";
    l.art = LayoutArt::Urkunde;
    l.format = Seitenformat::A4;
    // Dieselben Lagen wie die feste Ausgabe in urkunden.cpp.
    const double li = e.aufVordruck ? e.linksMm : 25, re = e.aufVordruck ? e.rechtsMm : 25;
    const double b = kA4Breite - li - re;
    double y = e.aufVordruck ? e.obenMm : 40;
    if (!e.aufVordruck) {
        LayoutObjekt rahmen;
        rahmen.art = LayoutObjektArt::Rahmen;
        rahmen.x = 12;
        rahmen.y = 12;
        rahmen.b = kA4Breite - 24;
        rahmen.h = kA4Hoehe - 24;
        l.objekte.push_back(rahmen);
        LayoutObjekt titel = textObjekt(li, y, b, 22, "Urkunde", 40, true);
        titel.uebersetzbar = true;
        l.objekte.push_back(titel);
        y += 34;
    }
    l.objekte.push_back(textObjekt(li, y, b, 10, "{veranstaltung}", 16));
    y += 13;
    l.objekte.push_back(textObjekt(li, y, b, 10, "{turnier}", 14));
    y += 24;
    l.objekte.push_back(textObjekt(li, y, b, 22, "{platzzeile}", 36, true));
    y += 32;
    l.objekte.push_back(textObjekt(li, y, b, 12, "{name}", 20, true));
    y += 15;
    l.objekte.push_back(textObjekt(li, y, b, 9, "{verein}", 14));
    y += 50;
    l.objekte.push_back(textObjekt(li, y, b / 2 - 5, 8, "{ortdatum}", 11, false, a::links | a::vmitte));
    l.objekte.push_back(linienObjekt(li + b / 2 + 5, y + 8, b / 2 - 5));
    l.objekte.push_back(textObjekt(li + b / 2 + 5, y + 9, b / 2 - 5, 6, "{turnierleiterzeile}", 9));
    return l;
}

Layout standardStartnummernLayout(bool a5, bool mitKopf, bool mitFuss)
{
    Layout l;
    l.art = LayoutArt::Startnummer;
    double breite = 0, hoehe = 0;
    if (a5) { // halbes A4-Blatt (zwei je Blatt, wie die feste Ausgabe)
        l.name = "Startnummer A5";
        l.format = Seitenformat::Eigen;
        l.breiteMm = breite = kA4Breite;
        l.hoeheMm = hoehe = kA4Hoehe / 2;
    } else {
        l.name = "Startnummer A4";
        l.format = Seitenformat::A4;
        l.quer = true;
        breite = kA4Hoehe;
        hoehe = kA4Breite;
    }
    // Dieselben Lagen wie startnummernFelder in urkunden.cpp.
    const double rand = 8;
    const double band = hoehe * 0.08;
    if (mitKopf)
        l.objekte.push_back(textObjekt(rand, rand, breite - 2 * rand, band, "{kopf}", 0));
    if (mitFuss)
        l.objekte.push_back(textObjekt(rand, hoehe - rand - band, breite - 2 * rand, band, "{fuss}", 0));
    const double y0 = rand + (mitKopf ? band : 0);
    const double y1 = hoehe - rand - (mitFuss ? band : 0);
    l.objekte.push_back(textObjekt(rand, y0, breite - 2 * rand, y1 - y0, "{startnummer}", 0, true));
    return l;
}

bool layoutBildAusDatei(const QString &pfad, LayoutBild &bild, QString *fehler, int kante)
{
    QImageReader leser(pfad);
    leser.setAutoTransform(true);
    QImage img = leser.read();
    if (img.isNull()) {
        if (fehler)
            *fehler = leser.errorString();
        return false;
    }
    if (std::max(img.width(), img.height()) > kante)
        img = img.scaled(kante, kante, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QByteArray daten;
    QBuffer puffer(&daten);
    puffer.open(QIODevice::WriteOnly);
    const bool png = img.hasAlphaChannel();
    if (!img.save(&puffer, png ? "PNG" : "JPG", png ? -1 : 85)) {
        if (fehler)
            *fehler = QStringLiteral("Bild lässt sich nicht umwandeln.");
        return false;
    }
    bild.typ = png ? "png" : "jpg";
    bild.daten = daten.toBase64().toStdString();
    bild.kennung = QCryptographicHash::hash(daten, QCryptographicHash::Sha256).toHex().toStdString();
    return true;
}

} // namespace tz
