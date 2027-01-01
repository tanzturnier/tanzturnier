// Videovorlagen: Modell, Datei, Platzhalter und Bewegung (siehe videovorlage.h).
// Gezeichnet werden die Elemente in videozeichnen.cpp.
#include "videovorlage.h"

#include "videosaetze.h"

#include "demo.h"
#include "flaggen.h"
#include "kern/ajs.h"
#include "kern/namensform.h"
#include "kern/stammdaten.h"

#include <QBuffer>
#include <QCache>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QMutex>
#include <QMutexLocker>
#include <QPainter>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QTime>
#include <QUuid>

#include <algorithm>
#include <functional>
#include <cmath>

namespace tz {

namespace {

QString tr(const char *text) { return QCoreApplication::translate("tz", text); }

void setzeFehler(QString *fehler, const QString &text)
{
    if (fehler)
        *fehler = text;
}

const QList<std::pair<QString, Videobild>> &kennungen()
{
    // Dieselben Namen wie in der Fernsteuerung; sie stehen in Dateien und bleiben fest.
    static const QList<std::pair<QString, Videobild>> k = {
        {QStringLiteral("randtafel"), kRandTafel},
        {QStringLiteral("randuhr"), kRandUhr},
        {QStringLiteral("startnummern"), kStartnummern},
        {QStringLiteral("tanz"), Videobild::Tanz},
        {QStringLiteral("paar"), Videobild::Paar},
        {QStringLiteral("offizielle"), Videobild::Offizieller},
        {QStringLiteral("einteilung"), Videobild::Einteilung},
        {QStringLiteral("qualifizierte"), Videobild::Qualifizierte},
        {QStringLiteral("ausgeschiedene"), Videobild::Ausgeschiedene},
        {QStringLiteral("ergebnis"), Videobild::Ergebnis},
        {QStringLiteral("wertung"), Videobild::Wertung},
        {QStringLiteral("siegerehrung"), Videobild::Siegerehrung},
        {QStringLiteral("pause"), Videobild::Pause},
        {QStringLiteral("infotext"), Videobild::Infotext},
        {QStringLiteral("uhr"), Videobild::Uhr},
        {QStringLiteral("eroeffnung"), Videobild::Eroeffnung},
        {QStringLiteral("wertungsgericht"), Videobild::Wertungsgericht},
        {QStringLiteral("zwischenstand"), Videobild::Zwischenstand},
        {QStringLiteral("podest"), Videobild::Podest},
        {QStringLiteral("zeitplan"), Videobild::Zeitplan},
        {QStringLiteral("naechstes"), Videobild::AlsNaechstes},
        {QStringLiteral("kissandcry"), Videobild::KissAndCry},
        {QStringLiteral("tanzpunkte"), Videobild::Tanzpunkte},
    };
    return k;
}

const char *const kElementart[] = {"baustein", "flaeche", "text", "bild", "flagge", "logo"};
const char *const kBewegung[] = {"keine", "wischen", "schieben", "einblenden", "frei"};
const char *const kRichtung[] = {"links", "rechts", "oben", "unten", "mitte"};
const char *const kKurve[] = {"linear", "weichAus", "weichEin", "weich"};
const char *const kBedingung[] = {"immer", "gefuellt", "leer"};
const char *const kEinpassen[] = {"ganz", "fuellen", "strecken"};
const char *const kAusrichtung[] = {"links", "mitte", "rechts"};

template <std::size_t N>
int index(const char *const (&namen)[N], const QString &wert, int ersatz)
{
    for (std::size_t i = 0; i < N; ++i)
        if (wert == QLatin1String(namen[i]))
            return static_cast<int>(i);
    return ersatz;
}

QString farbtext(const QColor &c) { return c.name(c.alpha() < 255 ? QColor::HexArgb : QColor::HexRgb); }

QColor farbe(const QJsonValue &w, const QColor &ersatz)
{
    const QColor c(w.toString());
    return c.isValid() ? c : ersatz;
}

// Farben des Stils decken immer: Sie färben auch die mitgelieferten Einblendungen, die über eine Key-Farbe gehen.
QColor deckend(QColor c)
{
    c.setAlpha(255);
    return c;
}

QJsonValue json(const Vorlagenfarbe &f) { return f.stil.isEmpty() ? farbtext(f.farbe) : QLatin1Char('@') + f.stil; }

Vorlagenfarbe vorlagenfarbe(const QJsonValue &w, const Vorlagenfarbe &ersatz)
{
    const QString t = w.toString();
    if (t.startsWith(QLatin1Char('@')))
        return {t.mid(1), ersatz.farbe};
    const QColor c(t);
    return c.isValid() ? Vorlagenfarbe{QString(), c} : ersatz;
}

QJsonObject json(const Vorlagenelement &e)
{
    QJsonObject o{{"art", kElementart[static_cast<int>(e.art)]},
                  {"x", e.feld.x()},
                  {"y", e.feld.y()},
                  {"b", e.feld.width()},
                  {"h", e.feld.height()}};
    if (!e.name.isEmpty())
        o["name"] = e.name;
    if (e.art == Elementart::Baustein)
        return o;
    if (e.deckkraft < 1)
        o["deckkraft"] = e.deckkraft;
    switch (e.art) {
    case Elementart::Flaeche:
        o["farbe"] = json(e.farbe);
        if (e.verlauf) {
            o["farbeBis"] = json(e.farbeBis);
            o["verlauf"] = e.verlaufSenkrecht ? "senkrecht" : "waagrecht";
        }
        if (e.radius > 0)
            o["radius"] = e.radius;
        break;
    case Elementart::Text:
        o["text"] = e.text;
        if (!e.schrift.isEmpty())
            o["schrift"] = e.schrift;
        o["groesse"] = e.groesse;
        o["kleinste"] = e.kleinste;
        o["fett"] = e.fett;
        if (e.kursiv)
            o["kursiv"] = true;
        if (e.versalien)
            o["versalien"] = true;
        if (e.zweizeilig)
            o["zweizeilig"] = true;
        if (e.spaltenbreite > 0)
            o["spaltenbreite"] = e.spaltenbreite;
        o["ausrichtung"] = kAusrichtung[std::clamp(e.ausrichtung, 0, 2)];
        o["farbe"] = json(e.textfarbe);
        break;
    case Elementart::Bild:
        o["bild"] = e.bild;
        o["einpassen"] = kEinpassen[static_cast<int>(e.einpassen)];
        break;
    case Elementart::Baustein:
    case Elementart::Flagge:
    case Elementart::Logo:
        break;
    }
    if (e.bedingung != Zeigebedingung::Immer) {
        o["nur"] = kBedingung[static_cast<int>(e.bedingung)];
        o["nurFeld"] = e.bedingungFeld;
    }
    if (!e.gruppe.isEmpty())
        o["gruppe"] = e.gruppe;
    if (!e.fassung.isEmpty())
        o["fassung"] = e.fassung;
    if (e.jeZeile)
        o["jeZeile"] = true;
    if (e.nachZeilen)
        o["nachZeilen"] = true;
    if (e.art == Elementart::Flaeche && e.mindestbreite > 0)
        o["mindestbreite"] = e.mindestbreite;
    if (!e.folgt.isEmpty())
        o["folgt"] = e.folgt;
    o["bewegung"] = kBewegung[static_cast<int>(e.bewegung)];
    if (e.bewegung == Bewegungsart::Frei) {
        QJsonArray k;
        for (const Vorlagenkeyframe &x : e.keyframes)
            k.append(QJsonObject{{"ms", x.ms}, {"dx", x.dx}, {"dy", x.dy}, {"deckkraft", x.deckkraft},
                                 {"aufgedeckt", x.aufgedeckt}, {"kurve", kKurve[static_cast<int>(x.kurve)]}});
        o["keyframes"] = k;
        o["richtung"] = kRichtung[static_cast<int>(e.richtung)];
    } else if (e.bewegung != Bewegungsart::Keine) {
        o["richtung"] = kRichtung[static_cast<int>(e.richtung)];
        o["verzoegerung"] = e.verzoegerung;
        o["dauer"] = e.dauer;
    }
    return o;
}

Vorlagenelement element(const QJsonObject &o)
{
    Vorlagenelement e;
    e.art = static_cast<Elementart>(index(kElementart, o["art"].toString(), 1)); // unbekannte Arten lässt layout() weg
    e.name = o["name"].toString();
    e.feld = QRectF(o["x"].toDouble(), o["y"].toDouble(), std::max(1.0, o["b"].toDouble(e.feld.width())),
                    std::max(1.0, o["h"].toDouble(e.feld.height())));
    e.deckkraft = std::clamp(o["deckkraft"].toDouble(1), 0.0, 1.0);
    if (e.art == Elementart::Text)
        e.textfarbe = vorlagenfarbe(o["farbe"], e.textfarbe);
    else
        e.farbe = vorlagenfarbe(o["farbe"], e.farbe);
    e.verlauf = o.contains("verlauf");
    e.verlaufSenkrecht = o["verlauf"].toString() == QLatin1String("senkrecht");
    e.farbeBis = vorlagenfarbe(o["farbeBis"], e.farbeBis);
    e.radius = std::max(0.0, o["radius"].toDouble());
    e.text = o["text"].toString();
    e.schrift = o["schrift"].toString();
    e.groesse = std::clamp(o["groesse"].toDouble(e.groesse), 8.0, 600.0);
    e.kleinste = std::clamp(o["kleinste"].toDouble(e.kleinste), 8.0, e.groesse);
    e.fett = o["fett"].toBool(true);
    e.kursiv = o["kursiv"].toBool();
    e.versalien = o["versalien"].toBool();
    e.zweizeilig = o["zweizeilig"].toBool();
    e.spaltenbreite = std::clamp(o["spaltenbreite"].toDouble(), 0.0, 1920.0);
    e.ausrichtung = index(kAusrichtung, o["ausrichtung"].toString(), 0);
    e.bild = o["bild"].toString();
    e.einpassen = static_cast<Einpassen>(index(kEinpassen, o["einpassen"].toString(), 0));
    e.bedingung = static_cast<Zeigebedingung>(index(kBedingung, o["nur"].toString(), 0));
    e.bedingungFeld = o["nurFeld"].toString();
    e.gruppe = o["gruppe"].toString();
    e.fassung = o["fassung"].toString();
    e.folgt = o["folgt"].toString();
    e.jeZeile = o["jeZeile"].toBool();
    e.nachZeilen = !e.jeZeile && o["nachZeilen"].toBool();
    if (e.art == Elementart::Flaeche)
        e.mindestbreite = std::clamp(o["mindestbreite"].toDouble(), 0.0, 1920.0);
    e.bewegung = static_cast<Bewegungsart>(index(kBewegung, o["bewegung"].toString(), e.art == Elementart::Baustein ? 0 : 1));
    e.richtung = static_cast<Richtung>(index(kRichtung, o["richtung"].toString(), 0));
    e.verzoegerung = std::clamp(o["verzoegerung"].toDouble(), 0.0, kVorlageBewegungMax);
    e.dauer = std::clamp(o["dauer"].toDouble(e.dauer), 0.0, kVorlageBewegungMax);
    for (const QJsonValue &w : o["keyframes"].toArray()) {
        const QJsonObject k = w.toObject();
        Vorlagenkeyframe x;
        x.ms = std::clamp(k["ms"].toDouble(), 0.0, kVorlageStuetzpunktMax);
        x.dx = k["dx"].toDouble();
        x.dy = k["dy"].toDouble();
        x.deckkraft = std::clamp(k["deckkraft"].toDouble(1), 0.0, 1.0);
        x.aufgedeckt = std::clamp(k["aufgedeckt"].toDouble(1), 0.0, 1.0);
        x.kurve = static_cast<Kurve>(index(kKurve, k["kurve"].toString(), 1));
        e.keyframes << x;
    }
    std::stable_sort(e.keyframes.begin(), e.keyframes.end(),
                     [](const Vorlagenkeyframe &a, const Vorlagenkeyframe &b) { return a.ms < b.ms; });
    return e;
}

QJsonObject json(const Vorlagenlayout &l)
{
    QJsonArray elemente;
    for (const Vorlagenelement &e : l.elemente)
        elemente.append(json(e));
    QJsonObject o{{"elemente", elemente},      {"zeileDx", l.zeileDx},     {"zeileDy", l.zeileDy},
                  {"umbruchNach", l.umbruchNach}, {"umbruchDx", l.umbruchDx}, {"umbruchDy", l.umbruchDy},
                  {"zeilentakt", l.zeilentakt}};
    if (l.zeilenVonHinten)
        o["zeilenVonHinten"] = true;
    return o;
}

Vorlagenlayout layout(const QJsonObject &o)
{
    Vorlagenlayout l;
    // Eine Art, die diese Fassung nicht kennt, bleibt weg; sonst stünde eine Fläche im Bild.
    for (const QJsonValue &w : o["elemente"].toArray())
        if (index(kElementart, w.toObject()["art"].toString(), -1) >= 0)
            l.elemente << element(w.toObject());
    l.zeileDx = o["zeileDx"].toDouble(l.zeileDx);
    l.zeileDy = o["zeileDy"].toDouble(l.zeileDy);
    l.umbruchNach = std::max(0, o["umbruchNach"].toInt());
    l.umbruchDx = o["umbruchDx"].toDouble();
    l.umbruchDy = o["umbruchDy"].toDouble();
    l.zeilentakt = std::clamp(o["zeilentakt"].toDouble(l.zeilentakt), 0.0, kVorlageZeilentaktMax);
    l.zeilenVonHinten = o["zeilenVonHinten"].toBool();
    return l;
}

QString pruefsumme(const QByteArray &daten)
{
    return QString::fromLatin1(QCryptographicHash::hash(daten, QCryptographicHash::Sha256).toHex());
}

// Begrenzt (Kosten in KiB): Wer viele Vorlagen mit großen Bildern öffnet, füllt sonst den Speicher,
// bis das Programm endet. Was verdrängt ist, entsteht aus der Vorlage der Szene neu.
QMutex bildersperre;
QCache<QString, QImage> &bilderspeicher()
{
    static QCache<QString, QImage> b(256 * 1024);
    return b;
}

void merkeBild(const QString &kennung, const QImage &bild)
{
    const QMutexLocker halt(&bildersperre);
    bilderspeicher().insert(kennung, new QImage(bild), 1 + static_cast<int>(bild.sizeInBytes() / 1024));
}

// Schriftfamilien einer Schriftdatei; je Inhalt nur einmal angemeldet.
QStringList meldeSchriftAn(const QByteArray &daten)
{
    static QHash<QString, QStringList> bekannt;
    const QString k = pruefsumme(daten);
    if (const auto it = bekannt.constFind(k); it != bekannt.constEnd())
        return *it;
    const int id = QFontDatabase::addApplicationFontFromData(daten);
    const QStringList familien = id < 0 ? QStringList() : QFontDatabase::applicationFontFamilies(id);
    bekannt.insert(k, familien);
    return familien;
}

double kurve(Kurve k, double x)
{
    x = std::clamp(x, 0.0, 1.0);
    switch (k) {
    case Kurve::Linear: return x;
    case Kurve::WeichAus: return 1.0 - std::pow(1.0 - x, 3.0);
    case Kurve::WeichEin: return x * x * x;
    case Kurve::Weich: return x * x * (3.0 - 2.0 * x);
    }
    return x;
}

} // namespace

bool Vorlagenzeiger::operator==(const Vorlagenzeiger &o) const
{
    return p == o.p || (p && o.p && *p == *o.p);
}

bool Vorlagenlayout::hatBaustein() const
{
    return std::any_of(elemente.begin(), elemente.end(), [](const Vorlagenelement &e) { return e.art == Elementart::Baustein; });
}

QString videobildKennung(Videobild b)
{
    for (const auto &[n, x] : kennungen())
        if (x == b)
            return n;
    return {};
}

Videobild videobildAusKennung(const QString &k, bool *ok)
{
    for (const auto &[n, x] : kennungen())
        if (n == k) {
            if (ok)
                *ok = true;
            return x;
        }
    if (ok)
        *ok = false;
    return Videobild::Nichts;
}

QList<Videobild> alleVideobilder()
{
    return {Videobild::Tanz,          Videobild::Paar,           Videobild::Offizieller,  Videobild::Einteilung,
            Videobild::Qualifizierte, Videobild::Ausgeschiedene, Videobild::Ergebnis,     Videobild::Wertung,
            Videobild::Siegerehrung,  Videobild::Pause,          Videobild::Infotext,     Videobild::Uhr,
            Videobild::Eroeffnung,    Videobild::Wertungsgericht, Videobild::Zwischenstand, Videobild::Podest,
            Videobild::Zeitplan,      Videobild::AlsNaechstes,   Videobild::KissAndCry,   Videobild::Tanzpunkte};
}

bool istRandstueck(Videobild b)
{
    return b == kRandTafel || b == kRandUhr;
}

QList<Videobild> vorlagenEinblendungen()
{
    return alleVideobilder() << kStartnummern << kRandTafel << kRandUhr;
}

QString einblendungsname(Videobild b)
{
    return b == kRandTafel ? tr("Tafel am Rand (Tanz, Runde)") : b == kRandUhr ? tr("Kleine Uhr am Rand") : b == kStartnummern ? tr("Startnummern (Einteilung, große Felder)") : videobildName(b);
}

Videoform videoformVon(Videobild b)
{
    if (b == kRandTafel)
        return Videoform::Bauchbinde;
    if (b == kRandUhr)
        return Videoform::Uhr;
    if (b == kStartnummern)
        return Videoform::Nummern;
    switch (b) {
    case Videobild::Nichts: return Videoform::Leer;
    case Videobild::Tanz:
    case Videobild::Paar:
    case Videobild::Offizieller:
    case Videobild::Siegerehrung:
    case Videobild::Infotext:
    case Videobild::AlsNaechstes: return Videoform::Bauchbinde;
    case Videobild::Pause:
    case Videobild::Eroeffnung: return Videoform::Tafel;
    case Videobild::Uhr: return Videoform::Uhr;
    case Videobild::Podest: return Videoform::Podest;
    case Videobild::KissAndCry: return Videoform::Punkte;
    default: return Videoform::Liste;
    }
}

// --- Datei -------------------------------------------------------------------

QJsonObject elementNachJson(const Vorlagenelement &e) { return json(e); }
Vorlagenelement elementAusJson(const QJsonObject &o) { return element(o); }
QJsonObject videolayoutNachJson(const Vorlagenlayout &l) { return json(l); }
Vorlagenlayout videolayoutAusJson(const QJsonObject &o) { return layout(o); }

QStringList vorlagenwoerter(const QString &schluessel)
{
    const auto liste = [](const auto &namen) {
        QStringList l;
        for (const char *n : namen)
            l << QLatin1String(n);
        return l;
    };
    if (schluessel == QLatin1String("art")) return liste(kElementart);
    if (schluessel == QLatin1String("bewegung")) return liste(kBewegung);
    if (schluessel == QLatin1String("richtung")) return liste(kRichtung);
    if (schluessel == QLatin1String("kurve")) return liste(kKurve);
    if (schluessel == QLatin1String("nur")) return liste(kBedingung);
    if (schluessel == QLatin1String("einpassen")) return liste(kEinpassen);
    if (schluessel == QLatin1String("ausrichtung")) return liste(kAusrichtung);
    return {};
}

QJsonObject stilNachJson(const Vorlagenstil &s)
{
    return {{"balkenVon", farbtext(s.balkenVon)}, {"balkenBis", farbtext(s.balkenBis)},
                     {"akzent", farbtext(s.akzent)},       {"text", farbtext(s.text)},
                     {"silber", farbtext(s.silber)},       {"bronze", farbtext(s.bronze)},
                     {"schrift", s.schrift},               {"logo", s.logo},
                     {"logoplatte", farbtext(s.logoplatte)}};
}

Vorlagenstil stilAusJson(const QJsonObject &o)
{
    Vorlagenstil x;
    x.balkenVon = deckend(farbe(o["balkenVon"], x.balkenVon));
    x.balkenBis = deckend(farbe(o["balkenBis"], x.balkenBis));
    x.akzent = deckend(farbe(o["akzent"], x.akzent));
    x.text = deckend(farbe(o["text"], x.text));
    x.silber = deckend(farbe(o["silber"], x.silber));
    x.bronze = deckend(farbe(o["bronze"], x.bronze));
    x.schrift = o["schrift"].toString();
    x.logo = o["logo"].toString();
    x.logoplatte = farbe(o["logoplatte"], x.logoplatte);
    return x;
}

QJsonObject vorlageNachJson(const Videovorlage &v)
{
    QJsonObject einblendungen;
    for (auto it = v.layouts.constBegin(); it != v.layouts.constEnd(); ++it)
        if (const QString k = videobildKennung(static_cast<Videobild>(it.key())); !k.isEmpty())
            einblendungen[k] = json(it.value());
    QJsonArray bilder, schriften;
    for (const Vorlagenbild &b : v.bilder)
        bilder.append(QJsonObject{{"kennung", b.kennung}, {"typ", b.typ}, {"daten", QString::fromLatin1(b.daten.toBase64())}});
    for (const Vorlagenschrift &s : v.schriften)
        schriften.append(QJsonObject{{"name", s.name}, {"daten", QString::fromLatin1(s.daten.toBase64())}});
    return QJsonObject{{"art", "tanzturnier-videovorlage"},
                       {"format", kVideovorlageFormat},
                       {"kennung", v.kennung},
                       {"name", v.name},
                       {"stil", stilNachJson(v.stil)},
                       {"einblendungen", einblendungen},
                       {"bilder", bilder},
                       {"schriften", schriften}};
}

bool vorlageAusJson(const QJsonObject &o, Videovorlage &v, QString *fehler)
{
    if (o["art"].toString() != QLatin1String("tanzturnier-videovorlage")) {
        setzeFehler(fehler, tr("Die Datei ist keine Videovorlage."));
        return false;
    }
    if (const int f = o["format"].toInt(); f < 1 || f > kVideovorlageFormat) {
        setzeFehler(fehler, tr("Die Vorlage stammt aus einer neueren Programmfassung (Format %1).").arg(f));
        return false;
    }
    v = Videovorlage();
    v.kennung = o["kennung"].toString();
    v.name = o["name"].toString();
    v.stil = stilAusJson(o["stil"].toObject());
    const QJsonObject e = o["einblendungen"].toObject();
    for (auto it = e.constBegin(); it != e.constEnd(); ++it) {
        bool ok = false;
        const Videobild b = videobildAusKennung(it.key(), &ok);
        if (!ok) // unbekannte Einblendungen einer neueren Fassung bleiben weg
            continue;
        Vorlagenlayout l = layout(it.value().toObject());
        if (istRandstueck(b)) // für die Randstücke gibt es keinen Baustein im Layout
            l.elemente.removeIf([](const Vorlagenelement &x) { return x.art == Elementart::Baustein; });
        v.layouts.insert(static_cast<int>(b), l);
    }
    for (const QJsonValue &w : o["bilder"].toArray()) {
        const QJsonObject b = w.toObject();
        Vorlagenbild x{b["kennung"].toString(), b["typ"].toString(), QByteArray::fromBase64(b["daten"].toString().toLatin1())};
        if (x.kennung != pruefsumme(x.daten)) {
            setzeFehler(fehler, tr("Ein Bild der Vorlage ist beschädigt."));
            return false;
        }
        v.bilder << x;
    }
    for (const QJsonValue &w : o["schriften"].toArray()) {
        const QJsonObject x = w.toObject();
        v.schriften << Vorlagenschrift{x["name"].toString(), QByteArray::fromBase64(x["daten"].toString().toLatin1())};
    }
    return true;
}

QByteArray vorlageAlsText(const Videovorlage &v, bool lesbar)
{
    return QJsonDocument(vorlageNachJson(v)).toJson(lesbar ? QJsonDocument::Indented : QJsonDocument::Compact);
}

bool vorlageAusText(const QByteArray &text, Videovorlage &v, QString *fehler)
{
    QJsonParseError p;
    const QJsonDocument d = QJsonDocument::fromJson(text, &p);
    if (p.error != QJsonParseError::NoError) {
        setzeFehler(fehler, tr("Die Datei ist keine Videovorlage: %1").arg(p.errorString()));
        return false;
    }
    return vorlageAusJson(d.object(), v, fehler);
}

bool speichereVideovorlage(const Videovorlage &v, const QString &pfad, QString *fehler)
{
    Videovorlage sauber = v;
    entferneUnbenutzteBilder(sauber);
    QSaveFile f(pfad);
    if (!f.open(QIODevice::WriteOnly) || f.write(vorlageAlsText(sauber, true)) < 0 || !f.commit()) {
        setzeFehler(fehler, f.errorString());
        return false;
    }
    return true;
}

bool ladeVideovorlage(const QString &pfad, Videovorlage &v, QString *fehler)
{
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly)) {
        setzeFehler(fehler, f.errorString());
        return false;
    }
    if (f.size() > 256 * 1024 * 1024) {
        setzeFehler(fehler, tr("Die Datei ist zu groß für eine Videovorlage."));
        return false;
    }
    if (!vorlageAusText(f.readAll(), v, fehler))
        return false;
    if (v.name.isEmpty())
        v.name = QFileInfo(pfad).completeBaseName();
    return true;
}

QString videovorlagenOrdner()
{
    const QString basis = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString ordner = QDir(basis).filePath(QStringLiteral("Tanzturnier/Videovorlagen"));
    QDir().mkpath(ordner);
    return ordner;
}

QString neueVorlagenkennung() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

QString freierVorlagenname(const QString &basis, const QList<Videovorlage> &vorlagen)
{
    const auto vergeben = [&](const QString &name) {
        return std::any_of(vorlagen.begin(), vorlagen.end(), [&name](const Videovorlage &v) { return v.name == name; })
            || std::any_of(videosaetze().begin(), videosaetze().end(), [&name](const Videosatz &s) { return s.name == name; });
    };
    QString name = basis;
    for (int n = 2; vergeben(name); ++n)
        name = QStringLiteral("%1 %2").arg(basis).arg(n);
    return name;
}

// --- Veranstaltung ------------------------------------------------------------

QList<Videovorlage> videovorlagenDer(const Veranstaltung &v)
{
    QList<Videovorlage> liste;
    for (const Videovorlagedaten &d : v.videovorlagen) {
        Videovorlage x;
        if (!vorlageAusText(QByteArray::fromStdString(d.inhalt), x))
            continue;
        x.kennung = QString::fromStdString(d.kennung);
        x.name = QString::fromStdString(d.name);
        liste << x;
    }
    return liste;
}

int unlesbareVideovorlagen(const Veranstaltung &v)
{
    int n = 0;
    for (const Videovorlagedaten &d : v.videovorlagen) {
        Videovorlage x;
        n += !vorlageAusText(QByteArray::fromStdString(d.inhalt), x);
    }
    return n;
}

QStringList vorlagenschriftFamilien(const Vorlagenschrift &schrift)
{
    return meldeSchriftAn(schrift.daten);
}

std::shared_ptr<const Videovorlage> gewaehlteVideovorlage(const Veranstaltung &v)
{
    if (v.videovorlage.empty())
        return nullptr;
    if (istVideosatz(v.videovorlage))
        return videosatz(QString::fromStdString(v.videovorlage));
    const auto it = std::find_if(v.videovorlagen.begin(), v.videovorlagen.end(),
                                 [&v](const Videovorlagedaten &d) { return d.kennung == v.videovorlage; });
    if (it == v.videovorlagen.end())
        return nullptr;
    // Dieselbe Vorlage liefert denselben Zeiger: Das Steuerfenster fragt nach jeder Änderung am Modell.
    static Videovorlagedaten zuletzt;
    static std::shared_ptr<const Videovorlage> zeiger;
    if (zeiger && zuletzt == *it)
        return zeiger;
    Videovorlage x;
    if (!vorlageAusText(QByteArray::fromStdString(it->inhalt), x))
        return nullptr;
    x.kennung = QString::fromStdString(it->kennung);
    x.name = QString::fromStdString(it->name);
    meldeVorlageAn(x);
    zuletzt = *it;
    zeiger = std::make_shared<const Videovorlage>(std::move(x));
    return zeiger;
}

bool setzeVideovorlagen(Veranstaltung &v, const QList<Videovorlage> &vorlagen, const QString &gewaehlt)
{
    std::vector<Videovorlagedaten> neu;
    for (Videovorlage x : vorlagen) {
        entferneUnbenutzteBilder(x);
        neu.push_back({x.kennung.toStdString(), x.name.toStdString(), vorlageAlsText(x).toStdString()});
    }
    // Was diese Fassung nicht lesen kann (neueres Format), bleibt unverändert in der Veranstaltung.
    for (const Videovorlagedaten &d : v.videovorlagen) {
        Videovorlage x;
        if (!vorlageAusText(QByteArray::fromStdString(d.inhalt), x)
            && std::none_of(neu.begin(), neu.end(), [&d](const Videovorlagedaten &n) { return n.kennung == d.kennung; }))
            neu.push_back(d);
    }
    std::string wahl = gewaehlt.toStdString();
    if (!istVideosatz(wahl) && std::none_of(neu.begin(), neu.end(), [&wahl](const Videovorlagedaten &d) { return d.kennung == wahl; }))
        wahl.clear();
    if (neu == v.videovorlagen && wahl == v.videovorlage)
        return false;
    v.videovorlagen = std::move(neu);
    v.videovorlage = std::move(wahl);
    return true;
}

// --- Bilder und Schriften -----------------------------------------------------

void meldeVorlageAn(const Videovorlage &v)
{
    for (const Vorlagenbild &b : v.bilder) {
        {
            const QMutexLocker halt(&bildersperre);
            if (bilderspeicher().contains(b.kennung))
                continue;
        }
        merkeBild(b.kennung, QImage::fromData(b.daten).convertToFormat(QImage::Format_ARGB32_Premultiplied));
    }
    for (const Vorlagenschrift &s : v.schriften)
        meldeSchriftAn(s.daten);
}

QImage vorlagenbild(const QString &kennung, const Videovorlage *quelle)
{
    {
        const QMutexLocker halt(&bildersperre);
        if (const QImage *b = bilderspeicher().object(kennung))
            return *b;
    }
    if (!quelle)
        return {};
    for (const Vorlagenbild &b : quelle->bilder) {
        if (b.kennung != kennung)
            continue;
        const QImage bild = QImage::fromData(b.daten).convertToFormat(QImage::Format_ARGB32_Premultiplied);
        merkeBild(kennung, bild);
        return bild;
    }
    return {};
}

QString nimmBildAuf(Videovorlage &v, const QString &pfad, QString *fehler)
{
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly)) {
        setzeFehler(fehler, f.errorString());
        return {};
    }
    QByteArray daten = f.readAll();
    QImage bild = QImage::fromData(daten);
    if (bild.isNull()) {
        setzeFehler(fehler, tr("Die Datei ist kein Bild, das das Programm lesen kann (PNG, JPEG)."));
        return {};
    }
    QString typ = QFileInfo(pfad).suffix().toLower();
    if (typ == QLatin1String("jpeg"))
        typ = QStringLiteral("jpg");
    // Größer als 4K nützt nichts und bläht die Veranstaltungsdatei auf; andere Formate werden PNG.
    if (bild.width() > 3840 || bild.height() > 2160 || (typ != QLatin1String("png") && typ != QLatin1String("jpg"))) {
        if (bild.width() > 3840 || bild.height() > 2160)
            bild = bild.scaled(3840, 2160, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        typ = bild.hasAlphaChannel() || typ != QLatin1String("jpg") ? QStringLiteral("png") : QStringLiteral("jpg");
        QByteArray neu;
        QBuffer puffer(&neu);
        puffer.open(QIODevice::WriteOnly);
        bild.save(&puffer, typ == QLatin1String("png") ? "PNG" : "JPG", 92);
        daten = neu;
    }
    return nimmBildAuf(v, daten, typ, bild);
}

QString nimmBildAuf(Videovorlage &v, const QByteArray &daten, const QString &typ, const QImage &bild)
{
    const QString k = pruefsumme(daten);
    if (std::none_of(v.bilder.begin(), v.bilder.end(), [&k](const Vorlagenbild &b) { return b.kennung == k; }))
        v.bilder << Vorlagenbild{k, typ, daten};
    merkeBild(k, bild.convertToFormat(QImage::Format_ARGB32_Premultiplied));
    return k;
}

QString nimmSchriftAuf(Videovorlage &v, const QString &pfad, QString *fehler)
{
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly)) {
        setzeFehler(fehler, f.errorString());
        return {};
    }
    const QByteArray daten = f.readAll();
    const QStringList familien = meldeSchriftAn(daten);
    if (familien.isEmpty()) {
        setzeFehler(fehler, tr("Die Datei ist keine Schrift, die das Programm lesen kann (TTF, OTF)."));
        return {};
    }
    if (std::none_of(v.schriften.begin(), v.schriften.end(), [&daten](const Vorlagenschrift &s) { return s.daten == daten; }))
        v.schriften << Vorlagenschrift{QFileInfo(pfad).fileName(), daten};
    return familien.first();
}

void entferneUnbenutzteBilder(Videovorlage &v)
{
    QSet<QString> benutzt;
    if (!v.stil.logo.isEmpty())
        benutzt << v.stil.logo;
    for (const Vorlagenlayout &l : v.layouts)
        for (const Vorlagenelement &e : l.elemente)
            if (e.art == Elementart::Bild && !e.bild.isEmpty())
                benutzt << e.bild;
    v.bilder.erase(std::remove_if(v.bilder.begin(), v.bilder.end(), [&benutzt](const Vorlagenbild &b) { return !benutzt.contains(b.kennung); }),
                   v.bilder.end());
}

// --- Anwenden ------------------------------------------------------------------

Videogestaltung mitStil(Videogestaltung g, const Videovorlage *v)
{
    if (!v)
        return g;
    g.balkenVon = v->stil.balkenVon;
    g.balkenBis = v->stil.balkenBis;
    g.akzent = v->stil.akzent;
    g.text = v->stil.text;
    g.silber = v->stil.silber;
    g.bronze = v->stil.bronze;
    g.schrift = v->stil.schrift;
    g.logoplatte = v->stil.logoplatte;
    if (!v->stil.logo.isEmpty())
        g.logoBild = v->stil.logo;
    return g;
}

Videoszene mitVorlage(Videoszene s, const std::shared_ptr<const Videovorlage> &v)
{
    s.vorlage.p = v; // auch ohne eigenes Layout: Farben, Schrift und Logo gehören zur Szene
    return s;
}

Videoszene tanzAlsTafel(Videoszene s)
{
    if (s.bild != Videobild::Tanz || s.form == Videoform::Leer || !s.vorlage.p)
        return s;
    const auto &l = s.vorlage.p->layouts;
    const auto tanz = l.constFind(static_cast<int>(Videobild::Tanz)), tafel = l.constFind(static_cast<int>(kRandTafel));
    if (tanz == l.constEnd() || tafel == l.constEnd())
        return s;
    if (*tanz == *tafel) {
        Videoszene r;
        r.ecke1 = s.titel;
        r.ecke2 = s.felder.value(QStringLiteral("rundeTanz"));
        r.zusatzuhr = s.zusatzuhr;
        r.randfelder = s.felder;
        r.vorlage = s.vorlage;
        return r;
    }
    for (const Vorlagenelement &a : tanz->elemente)
        for (const Vorlagenelement &b : tafel->elemente)
            if (a.art != Elementart::Baustein && b.art != Elementart::Baustein && a.feld.intersects(b.feld)) {
                s.ecke1.clear();
                s.ecke2.clear();
                return s;
            }
    return s;
}

namespace {

// Ein Bild hinter allem: deckt die ganze Fläche und gehört zu keiner Zeile.
bool istHintergrundbild(const Vorlagenelement &e)
{
    return e.art == Elementart::Bild && !e.jeZeile && !e.nachZeilen && e.feld.contains(QRectF(1, 1, 1918, 1078));
}

} // namespace

bool hintergrundbildFest(Videobild b)
{
    return b == Videobild::Qualifizierte || b == Videobild::Ausgeschiedene || b == Videobild::Tanzpunkte;
}

bool hatHintergrundbild(const Videovorlage &v)
{
    // Die offiziellen Blätter zählen nicht: Ihr Bild bleibt immer stehen und sagt nichts über die übrigen Tafeln.
    for (auto it = v.layouts.cbegin(); it != v.layouts.cend(); ++it)
        if (!hintergrundbildFest(static_cast<Videobild>(it.key())) && std::any_of(it->elemente.begin(), it->elemente.end(), istHintergrundbild))
            return true;
    return false;
}

Videovorlage ohneHintergrundbild(Videovorlage v)
{
    for (auto it = v.layouts.begin(); it != v.layouts.end(); ++it)
        if (!hintergrundbildFest(static_cast<Videobild>(it.key())))
            it->elemente.removeIf(istHintergrundbild);
    return v;
}

Videovorlage mitHintergrundvideo(Videovorlage v)
{
    // Ohne eigenes Hintergrundbild: das Video von selbst ganz hinten hinter Listen und Tafeln (nicht hinter Bauchbinden).
    if (!hatHintergrundbild(v)) {
        for (int i = static_cast<int>(Videobild::Tanz); i <= static_cast<int>(Videobild::AlsNaechstes); ++i) {
            const auto b = static_cast<Videobild>(i);
            const Videoform form = videoformVon(b);
            if (hintergrundbildFest(b) || form == Videoform::Bauchbinde || form == Videoform::Uhr || form == Videoform::Leer)
                continue;
            if (!v.layouts.contains(i))
                v.layouts.insert(i, bausteinlayout());
            Vorlagenelement e;
            e.art = Elementart::Bild;
            e.feld = QRectF(0, 0, 1920, 1080);
            v.layouts[i].elemente.prepend(e);
            if (b == Videobild::Einteilung && v.layouts.contains(static_cast<int>(kStartnummern)))
                v.layouts[static_cast<int>(kStartnummern)].elemente.prepend(e);
        }
    }
    for (auto it = v.layouts.begin(); it != v.layouts.end(); ++it)
        if (!hintergrundbildFest(static_cast<Videobild>(it.key())))
            for (Vorlagenelement &e : it->elemente)
                e.alsVideo = istHintergrundbild(e);
    return v;
}

bool zeigtHintergrundvideo(const Videoszene &s)
{
    const Vorlagenlayout *l = layoutDer(s);
    return l && std::any_of(l->elemente.begin(), l->elemente.end(), [](const Vorlagenelement &e) { return e.alsVideo; });
}

bool zeigtTanzspalten(const Videovorlage *v, Videobild b)
{
    if (!v)
        return true;
    const auto it = v->layouts.constFind(static_cast<int>(b));
    if (it == v->layouts.constEnd() || it->hatBaustein())
        return true;
    static const QRegularExpression zahlen(QStringLiteral("\\{(werte|spalten|wert\\d+|spalte\\d+)\\}"));
    return std::any_of(it->elemente.cbegin(), it->elemente.cend(), [](const Vorlagenelement &e) { return e.art == Elementart::Text && e.text.contains(zahlen); });
}

const Vorlagenlayout *layoutDer(const Videoszene &s)
{
    if (!s.vorlage.p || s.form == Videoform::Leer)
        return nullptr;
    if (s.form == Videoform::Nummern)
        if (const auto n = s.vorlage.p->layouts.constFind(static_cast<int>(kStartnummern)); n != s.vorlage.p->layouts.constEnd())
            return &n.value();
    const auto it = s.vorlage.p->layouts.constFind(static_cast<int>(s.bild));
    if (it == s.vorlage.p->layouts.constEnd())
        return nullptr;
    // Dieselbe Einblendung kann eine andere Form annehmen (Einteilung ohne Namen, Qualifizierte ab
    // 25 Paaren: Kacheln statt Zeilen). Eigene Elemente passen dann nicht; es zeichnet die mitgelieferte Fassung.
    if (!it->hatBaustein() && s.form != videoformVon(s.bild))
        return nullptr;
    return &it.value();
}

// --- Platzhalter ---------------------------------------------------------------

QList<Platzhalter> vorlagenPlatzhalter(bool zeile)
{
    QList<Platzhalter> p = {
        {QStringLiteral("titel"), tr("Hauptzeile: Name, Tanz oder Überschrift")},
        {QStringLiteral("untertitel"), tr("Zweite Zeile: Verein, Runde")},
        {QStringLiteral("untertitelOhneLand"), tr("Zweite Zeile ohne das Länderkürzel, das {nation} schon zeigt")},
        {QStringLiteral("kennung"), tr("Feld links: Startnummer, Platz oder Uhrzeit")},
        {QStringLiteral("oberzeile"), tr("Zeile über dem Balken: Turnier und Runde")},
        {QStringLiteral("hervorgehoben"), tr("Tafel: hervorgehobene Zeile („Weiter um 15:30 Uhr“)")},
        {QStringLiteral("legende"), tr("Liste: Erklärung der Spalten")},
        {QStringLiteral("danachTitel"), tr("Startnummern: nächster Tanz und nächste Gruppe („Danach: Tango, Gruppe 1 / 2“)")},
        {QStringLiteral("danach"), tr("Startnummern der nächsten Gruppe nebeneinander")},
        {QStringLiteral("turnier"), tr("Name des Turniers")},
        {QStringLiteral("runde"), tr("Name der Runde (bei Einblendungen zu einer Runde)")},
        {QStringLiteral("disziplinRunde"), tr("Startnummern: Disziplin und Runde („Standard / Vorrunde“)")},
        {QStringLiteral("disziplinTitel"), tr("Disziplin und Überschrift, beim Ergebnis nach Tanz der Tanz („Standard / Tango“)")},
        {QStringLiteral("tanz"), tr("Gewählter Tanz (bei Einblendungen zu einem Tanz)")},
        {QStringLiteral("rundeTanz"), tr("Tanz und Tafel oben links: Runde und Fortschritt („Endrunde · Tanz 2 von 5“)")},
        {QStringLiteral("startnummer"), tr("Startnummer des Paars")},
        {QStringLiteral("nation"), tr("Nation als Kürzel („GER“)")},
        {QStringLiteral("komponente1"), tr("Kiss and Cry: Kürzel der ersten Kategorie (komponente2 …)")},
        {QStringLiteral("punkte1"), tr("Kiss and Cry: Punkte der ersten Kategorie (punkte2 …)")},
        {QStringLiteral("gesamt"), tr("Kiss and Cry: Punkte insgesamt")},
        {QStringLiteral("gesamtWort"), tr("Kiss and Cry: das Wort „Gesamt“ in der Sprache der Einblendung")},
        {QStringLiteral("platz"), tr("Kiss and Cry: Platz")},
        {QStringLiteral("platzWort"), tr("Kiss and Cry: das Wort „Platz“ in der Sprache der Einblendung")},
        {QStringLiteral("veranstaltung"), tr("Titel der Veranstaltung")},
        {QStringLiteral("ort"), tr("Ort der Veranstaltung")},
        {QStringLiteral("ortNation"), tr("Land des Ausrichters als Kürzel")},
        {QStringLiteral("uhrzeit"), tr("Uhrzeit jetzt")},
        {QStringLiteral("datum"), tr("Datum heute")},
        {QStringLiteral("spalte1"), tr("Liste mit Zahlen: Kopf der ersten Spalte (spalte2 …)")},
        {QStringLiteral("spalten"), tr("Liste mit Zahlen: alle Spaltenköpfe nebeneinander")},
    };
    if (kAjsAbzugSichtbar)
        p << Platzhalter{QStringLiteral("abzug"), tr("Kiss and Cry: Abzug, leer ohne Abzug")}
          << Platzhalter{QStringLiteral("abzugWort"), tr("Kiss and Cry: das Wort „Abzug“ in der Sprache der Einblendung")};
    if (zeile)
        p << Platzhalter{QStringLiteral("links"), tr("Zeile: Platz oder Startnummer")}
          << Platzhalter{QStringLiteral("mitte"), tr("Zeile: Name")}
          << Platzhalter{QStringLiteral("rechts"), tr("Zeile: Verein oder Wert")}
          << Platzhalter{QStringLiteral("rechtsUnten"), tr("Zeile: Bundesland oder Land")}
          << Platzhalter{QStringLiteral("platzangabe"), tr("Zeile: Platz in Worten („Platz 31–48“, „ohne Platz“), sonst leer")}
          << Platzhalter{QStringLiteral("kuerzel"), tr("Zeile: Nation als Kürzel")}
          << Platzhalter{QStringLiteral("wert1"), tr("Zeile: Zahl der ersten Spalte (wert2 …)")}
          << Platzhalter{QStringLiteral("werte"), tr("Zeile: alle Zahlen nebeneinander")}
          << Platzhalter{QStringLiteral("nr"), tr("Zeile: laufende Nummer")};
    return p;
}

QString platzhalterKlarname(const QString &name, Videobild b)
{
    const bool paar = b == Videobild::Paar || b == Videobild::KissAndCry || b == Videobild::Siegerehrung;
    if (name == QLatin1String("titel")) return paar || b == Videobild::Offizieller ? tr("Name") : tr("Überschrift");
    if (name == QLatin1String("untertitel")) return paar ? tr("Verein") : b == Videobild::Offizieller ? tr("Aufgabe") : tr("Unterzeile");
    if (name == QLatin1String("untertitelOhneLand")) return paar ? tr("Verein ohne Land") : b == Videobild::Offizieller ? tr("Aufgabe ohne Land") : tr("Unterzeile ohne Land");
    if (name == QLatin1String("rundeTanz")) return tr("Runde und Tanz");
    if (name == QLatin1String("kennung"))
        return b == Videobild::Siegerehrung ? tr("Platz") : paar ? tr("Startnummer") : b == Videobild::AlsNaechstes ? tr("Beginn") : tr("Feld links");
    if (name == QLatin1String("oberzeile")) return tr("Zeile darüber");
    if (name == QLatin1String("hervorgehoben")) return tr("Hervorgehobene Zeile");
    if (name == QLatin1String("legende")) return tr("Erklärung");
    if (name == QLatin1String("danachTitel")) return tr("Nächste Gruppe");
    if (name == QLatin1String("danach")) return tr("Nummern der nächsten Gruppe");
    if (name == QLatin1String("turnier")) return tr("Turnier");
    if (name == QLatin1String("runde")) return tr("Runde");
    if (name == QLatin1String("disziplinRunde")) return tr("Disziplin und Runde");
    if (name == QLatin1String("disziplinTitel")) return tr("Disziplin und Überschrift");
    if (name == QLatin1String("tanz")) return tr("Tanz");
    if (name == QLatin1String("startnummer")) return b == Videobild::Paar || b == Videobild::KissAndCry ? tr("Startnummer (Ziffern)") : tr("Startnummer");
    if (name == QLatin1String("nation")) return tr("Ländercode");
    if (name == QLatin1String("gesamt")) return tr("Gesamtpunkte");
    if (name == QLatin1String("platz")) return b == Videobild::Siegerehrung ? tr("Platz (Kiss and Cry)") : tr("Platz");
    if (name == QLatin1String("abzug")) return tr("Abzug");
    if (name == QLatin1String("gesamtWort")) return tr("Wort „Gesamt“");
    if (name == QLatin1String("platzWort")) return tr("Wort „Platz“");
    if (name == QLatin1String("abzugWort")) return tr("Wort „Abzug“");
    if (name == QLatin1String("ortNation")) return tr("Land des Orts");
    if (name == QLatin1String("veranstaltung")) return tr("Veranstaltung");
    if (name == QLatin1String("ort")) return tr("Ort");
    if (name == QLatin1String("uhrzeit")) return tr("Uhrzeit");
    if (name == QLatin1String("datum")) return tr("Datum");
    if (name == QLatin1String("spalten")) return tr("Alle Spaltenköpfe");
    if (name == QLatin1String("links")) return tr("Zeile links");
    if (name == QLatin1String("mitte")) return tr("Zeile Mitte");
    if (name == QLatin1String("rechts")) return tr("Zeile rechts");
    if (name == QLatin1String("rechtsUnten")) return tr("Zeile rechts unten");
    if (name == QLatin1String("platzangabe")) return tr("Platz in Worten");
    if (name == QLatin1String("kuerzel")) return tr("Nation");
    if (name == QLatin1String("werte")) return tr("Alle Zahlen");
    if (name == QLatin1String("nr")) return tr("Laufende Nummer");
    static const QRegularExpression nummer(QStringLiteral("^(spalte|wert|komponente|punkte)(\\d{1,2})$"));
    if (const auto m = nummer.match(name); m.hasMatch())
        return (m.captured(1) == QLatin1String("wert")         ? tr("Zahl %1")
                : m.captured(1) == QLatin1String("komponente") ? tr("Kategorie %1")
                : m.captured(1) == QLatin1String("punkte")     ? tr("Punkte %1")
                                                               : tr("Spaltenkopf %1"))
            .arg(m.captured(2));
    return name;
}

namespace {

QString klammernErsetzt(const QString &text, const std::function<QString(const QString &)> &f)
{
    static const QRegularExpression klammer(QStringLiteral("\\{([^{}]+)\\}"));
    QString aus;
    qsizetype ende = 0;
    for (auto it = klammer.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        aus += QStringView(text).mid(ende, m.capturedStart() - ende);
        aus += QLatin1Char('{') + f(m.captured(1)) + QLatin1Char('}');
        ende = m.capturedEnd();
    }
    return aus + text.mid(ende);
}

} // namespace

QString mitKlarnamen(const QString &text, Videobild b)
{
    return klammernErsetzt(text, [b](const QString &n) { return platzhalterKlarname(n, b); });
}

QString ohneKlarnamen(const QString &text, Videobild b)
{
    QStringList namen;
    for (const Platzhalter &p : vorlagenPlatzhalter(true))
        namen << p.name;
    for (int i = 1; i <= 20; ++i)
        namen << QStringLiteral("spalte%1").arg(i) << QStringLiteral("wert%1").arg(i)
              << QStringLiteral("komponente%1").arg(i) << QStringLiteral("punkte%1").arg(i);
    return klammernErsetzt(text, [&](const QString &n) {
        for (const QString &x : std::as_const(namen))
            if (n == x || platzhalterKlarname(x, b).compare(n.trimmed(), Qt::CaseInsensitive) == 0)
                return x;
        return n;
    });
}

int vorlagenzeilen(const Videoszene &s)
{
    return static_cast<int>(s.form == Videoform::Nummern ? s.nummern.size() : s.zeilen.size());
}

QString ohneLand(const QString &untertitel, const Videoszene &s)
{
    const QString trenner = QStringLiteral(" · ");
    QStringList teile = untertitel.split(trenner);
    if (s.flagge.startsWith(QLatin1String("land/")))
        if (const qsizetype i = teile.lastIndexOf(flaggentext(s.flagge)); i >= 0)
            teile.removeAt(i);
    return teile.join(trenner);
}

namespace {

QString platzhalterwert(const QString &name, const Videoszene &s, int zeile)
{
    if (name == QLatin1String("titel")) return s.titel;
    if (name == QLatin1String("untertitel")) return s.untertitel;
    if (name == QLatin1String("untertitelOhneLand")) return ohneLand(s.untertitel, s);
    if (name == QLatin1String("kennung")) return s.kennung;
    if (name == QLatin1String("oberzeile")) return s.oberzeile;
    if (name == QLatin1String("hervorgehoben")) return s.hervorgehoben;
    if (name == QLatin1String("legende")) return s.legende;
    if (name == QLatin1String("danachTitel")) return s.danachTitel;
    if (name == QLatin1String("danach")) return s.danach.join(QStringLiteral("   "));
    if (name == QLatin1String("uhrzeit")) return QTime::currentTime().toString(QStringLiteral("HH:mm"));
    if (name == QLatin1String("datum")) return QLocale().toString(QDate::currentDate(), QLocale::ShortFormat);
    if (name == QLatin1String("spalten")) return s.spalten.join(QStringLiteral("   "));
    if (name.startsWith(QLatin1String("spalte"))) {
        const int i = name.mid(6).toInt() - 1;
        return i >= 0 && i < s.spalten.size() ? s.spalten.at(i) : QString();
    }
    if (zeile >= 0) {
        if (s.form == Videoform::Nummern) {
            if (name == QLatin1String("links") || name == QLatin1String("mitte"))
                return zeile < s.nummern.size() ? s.nummern.at(zeile) : QString();
        } else if (zeile < s.zeilen.size()) {
            const Videozeile &z = s.zeilen.at(zeile);
            if (name == QLatin1String("links")) return z.links;
            if (name == QLatin1String("mitte")) return z.mitte;
            if (name == QLatin1String("rechts")) return z.rechts;
            if (name == QLatin1String("rechtsUnten")) return z.rechtsUnten;
            if (name == QLatin1String("platzangabe")) // Zeilen mit Zahlen tragen „ohne Platz“ statt des Vereins
                return s.bild == Videobild::Ausgeschiedene ? z.rechtsUnten : z.rang != kOhnePlatz ? QString() : z.rechtsUnten.isEmpty() ? z.rechts : z.rechtsUnten;
            if (name == QLatin1String("kuerzel")) return z.kuerzel;
            if (name == QLatin1String("startnummer")) return z.nummer;
            if (name == QLatin1String("nation")) return z.nation;
            if (name == QLatin1String("platz")) return z.rang != 0 ? z.links : QString();
            if (name == QLatin1String("gesamt")) return !z.werte.isEmpty() && (s.summenspalte || z.werte.size() == 1) ? z.werte.last() : QString();
            if (name == QLatin1String("hervor")) return z.hervor ? QStringLiteral("1") : QString();
            if (name == QLatin1String("werte")) return z.werte.join(QStringLiteral("   "));
            if (name.startsWith(QLatin1String("wert"))) {
                const int i = name.mid(4).toInt() - 1;
                return i >= 0 && i < z.werte.size() ? z.werte.at(i) : QString();
            }
        }
        if (name == QLatin1String("nr"))
            return QString::number(zeile + 1);
        if (name == QLatin1String("gerade")) // nur für Bedingungen: jede zweite Zeile
            return zeile % 2 == 1 ? QStringLiteral("1") : QString();
    }
    if (name == QLatin1String("flaggen")) // nur für Bedingungen: Irgendeine Zeile hat eine Flagge, die Spalte bleibt dann für alle frei
        return std::any_of(s.zeilen.begin(), s.zeilen.end(), [](const Videozeile &z) { return !z.flagge.isEmpty(); }) ? QStringLiteral("1") : QString();
    if (name == QLatin1String("plaetze")) // nur für Bedingungen: Die Liste ist nach Plätzen gereiht, das Feld links trägt also einen Platz
        return std::any_of(s.zeilen.begin(), s.zeilen.end(), [](const Videozeile &z) { return z.rang > 0; }) ? QStringLiteral("1") : QString();
    if (name == QLatin1String("flagge")) // nur für Bedingungen
        return zeile >= 0 && zeile < s.zeilen.size() ? s.zeilen.at(zeile).flagge : s.flagge;
    return s.felder.value(name);
}

} // namespace

bool elementGezeigt(const Vorlagenelement &e, const Videoszene &s, int zeile, bool logo)
{
    if (e.bedingung == Zeigebedingung::Immer)
        return true;
    // Mehrere Platzhalter mit Komma: „wenn gefüllt“ verlangt alle, „wenn leer“ keinen.
    // Ein Ausrufezeichen davor kehrt den einen um: „rechtsUnten,!wert1“.
    const bool gefuellt = e.bedingung == Zeigebedingung::WennGefuellt;
    for (const QString &roh : e.bedingungFeld.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        QString feld = roh.trimmed();
        const bool umgekehrt = feld.startsWith(QLatin1Char('!'));
        if (umgekehrt)
            feld.remove(0, 1);
        const bool voll = feld == QLatin1String("logo") ? logo : !platzhalterwert(feld, s, zeile).isEmpty();
        if ((voll != umgekehrt) != gefuellt)
            return false;
    }
    return true;
}

Videoszene randszene(const Videoszene &s, Videobild stueck)
{
    Videoszene r;
    if (!s.vorlage.p || !s.vorlage.p->layouts.contains(static_cast<int>(stueck)))
        return r;
    r.bild = stueck;
    r.form = videoformVon(stueck);
    r.vorlage = s.vorlage;
    r.felder = s.randfelder;
    if (stueck == kRandTafel) {
        r.titel = s.ecke1;
        r.untertitel = s.ecke2;
    } else {
        r.titel = QTime::currentTime().toString(QStringLiteral("HH:mm"));
    }
    return r;
}

QString fuellePlatzhalter(const QString &text, const Videoszene &s, int zeile)
{
    QString aus;
    qsizetype i = 0;
    while (i < text.size()) {
        const qsizetype auf = text.indexOf(QLatin1Char('{'), i);
        const qsizetype zu = auf < 0 ? -1 : text.indexOf(QLatin1Char('}'), auf);
        if (auf < 0 || zu < 0) {
            aus += text.mid(i);
            break;
        }
        aus += text.mid(i, auf - i);
        aus += platzhalterwert(text.mid(auf + 1, zu - auf - 1).trimmed(), s, zeile);
        i = zu + 1;
    }
    return aus;
}

// --- Bewegung ------------------------------------------------------------------

QList<Vorlagenkeyframe> bewegungAlsKeyframes(const Vorlagenelement &e)
{
    const double ab = e.verzoegerung, bis = e.verzoegerung + std::max(1.0, e.dauer);
    Vorlagenkeyframe a, z;
    a.ms = ab;
    z.ms = bis;
    switch (e.bewegung) {
    case Bewegungsart::Keine:
        return {};
    case Bewegungsart::Frei:
        return e.keyframes;
    case Bewegungsart::Wischen:
        a.aufgedeckt = 0;
        break;
    case Bewegungsart::Einblenden:
        a.deckkraft = 0;
        z.kurve = Kurve::Weich;
        break;
    case Bewegungsart::Schieben:
        // Bleibt hinter der eigenen Kante verborgen und schiebt sich in sein Feld.
        switch (e.richtung) {
        case Richtung::Links: a.dx = -e.feld.width(); break;
        case Richtung::Rechts: a.dx = e.feld.width(); break;
        case Richtung::Oben: a.dy = -e.feld.height(); break;
        case Richtung::Unten:
        case Richtung::Mitte: a.dy = e.feld.height(); break;
        }
        break;
    }
    return {a, z};
}

Vorlagenkeyframe elementzustand(const Vorlagenelement &e, double ms)
{
    const QList<Vorlagenkeyframe> k = bewegungAlsKeyframes(e);
    if (k.isEmpty())
        return {};
    if (ms <= k.first().ms)
        return k.first();
    if (ms >= k.last().ms)
        return k.last();
    for (qsizetype i = 1; i < k.size(); ++i) {
        const Vorlagenkeyframe &a = k.at(i - 1), &b = k.at(i);
        if (ms > b.ms)
            continue;
        const double x = kurve(b.kurve, b.ms > a.ms ? (ms - a.ms) / (b.ms - a.ms) : 1.0);
        Vorlagenkeyframe z = b;
        z.ms = ms;
        z.dx = a.dx + (b.dx - a.dx) * x;
        z.dy = a.dy + (b.dy - a.dy) * x;
        z.deckkraft = a.deckkraft + (b.deckkraft - a.deckkraft) * x;
        z.aufgedeckt = a.aufgedeckt + (b.aufgedeckt - a.aufgedeckt) * x;
        return z;
    }
    return k.last();
}

double elementdauer(const Vorlagenelement &e)
{
    const QList<Vorlagenkeyframe> k = bewegungAlsKeyframes(e);
    return k.isEmpty() ? 0.0 : k.last().ms;
}

bool layoutBlendet(const Vorlagenlayout &l)
{
    for (const Vorlagenelement &e : l.elemente)
        for (const Vorlagenkeyframe &k : bewegungAlsKeyframes(e))
            if (k.deckkraft < 1)
                return true;
    return false;
}

// --- Vorgaben für den Editor ----------------------------------------------------

QString elementartName(Elementart a)
{
    switch (a) {
    case Elementart::Baustein: return tr("Baustein (mitgelieferte Einblendung)");
    case Elementart::Flaeche: return tr("Fläche");
    case Elementart::Text: return tr("Text");
    case Elementart::Bild: return tr("Bild");
    case Elementart::Flagge: return tr("Flagge");
    case Elementart::Logo: return tr("Logo");
    }
    return {};
}

Vorlagenelement neuesElement(Elementart a)
{
    Vorlagenelement e;
    e.art = a;
    switch (a) {
    case Elementart::Baustein:
        e.feld = QRectF(0, 0, 1920, 1080);
        e.bewegung = Bewegungsart::Keine;
        break;
    case Elementart::Flaeche:
        e.feld = QRectF(96, 860, 900, 156);
        break;
    case Elementart::Text:
        e.feld = QRectF(132, 880, 820, 76);
        e.text = QStringLiteral("{titel}");
        e.bewegung = Bewegungsart::Schieben;
        e.richtung = Richtung::Unten;
        e.verzoegerung = 200;
        e.dauer = 250;
        break;
    case Elementart::Bild:
        e.feld = QRectF(1500, 80, 320, 180);
        break;
    case Elementart::Flagge:
        e.feld = QRectF(132, 884, 132, 100);
        e.bewegung = Bewegungsart::Keine;
        break;
    case Elementart::Logo:
        e.feld = QRectF(1560, 870, 240, 130);
        e.bewegung = Bewegungsart::Keine;
        break;
    }
    return e;
}

QList<int> mitFassungen(const Vorlagenlayout &l, QList<int> welche)
{
    for (int i = 0; i < l.elemente.size(); ++i)
        if (!l.elemente.at(i).fassung.isEmpty() && !welche.contains(i)
            && std::any_of(welche.begin(), welche.end(), [&](int k) { return l.elemente.at(k).fassung == l.elemente.at(i).fassung; }))
            welche << i;
    return welche;
}

Vorlagenlayout bausteinlayout()
{
    Vorlagenlayout l;
    l.elemente << neuesElement(Elementart::Baustein);
    return l;
}

namespace {

Vorlagenelement flaeche(const QString &name, const QRectF &r, const QString &stil, double ab = 0, Richtung von = Richtung::Links)
{
    Vorlagenelement e = neuesElement(Elementart::Flaeche);
    e.name = name;
    e.feld = r;
    e.farbe.stil = stil;
    e.verzoegerung = ab;
    e.richtung = von;
    return e;
}

Vorlagenelement balken(const QString &name, const QRectF &r, double ab = 0, Richtung von = Richtung::Links)
{
    Vorlagenelement e = flaeche(name, r, QStringLiteral("balkenVon"), ab, von);
    e.verlauf = true;
    return e;
}

Vorlagenelement text(const QString &name, const QRectF &r, const QString &t, double groesse, double kleinste, bool fett,
                     int ausrichtung = 0, const QString &stil = QStringLiteral("text"), double ab = 180)
{
    Vorlagenelement e = neuesElement(Elementart::Text);
    e.name = name;
    e.feld = r;
    e.text = t;
    e.groesse = groesse;
    e.kleinste = kleinste;
    e.fett = fett;
    e.ausrichtung = ausrichtung;
    e.textfarbe.stil = stil;
    e.verzoegerung = ab;
    return e;
}

Vorlagenelement wennGefuellt(Vorlagenelement e, const QString &feld)
{
    e.bedingung = Zeigebedingung::WennGefuellt;
    e.bedingungFeld = feld;
    return e;
}

Vorlagenelement wennLeer(Vorlagenelement e, const QString &feld)
{
    e.bedingung = Zeigebedingung::WennLeer;
    e.bedingungFeld = feld;
    return e;
}

// Dasselbe Teil in zwei Fassungen, von denen die Bedingung eine wählt: Der Editor ändert beide zusammen.
Vorlagenelement fassung(Vorlagenelement e, const char *kennung)
{
    e.fassung = QLatin1String(kennung);
    return e;
}

Vorlagenelement jeZeile(Vorlagenelement e)
{
    e.jeZeile = true;
    return e;
}

void kopf(Vorlagenlayout &l)
{
    l.elemente << balken(tr("Kopf"), QRectF(96, 64, 1728, 128)) << flaeche(tr("Kopf, Linie"), QRectF(96, 192, 1728, 8), QStringLiteral("akzent"))
               << text(tr("Überschrift"), QRectF(132, 74, 1656, 66), QStringLiteral("{titel}"), 56, 36, true)
               << text(tr("Unterzeile"), QRectF(132, 138, 1656, 44), QStringLiteral("{untertitel}"), 34, 26, false);
}

} // namespace

namespace {
Vorlagenlayout rohlayout(Videobild b);
}

Vorlagenlayout elementlayout(Videobild b)
{
    Vorlagenlayout l = rohlayout(b);
    // Schrift, Flaggen und Bilder kommen erst, wenn ihre Fläche steht: Über einer halb
    // aufgedeckten Fläche stünde geglättete Schrift frei, und das trennt keine Key-Farbe.
    // Getrennt für die festen Elemente, die je Zeile und die unter der letzten Zeile.
    double ende[3] = {0, 0, 0};
    const auto klasse = [](const Vorlagenelement &e) { return e.jeZeile ? 1 : e.nachZeilen ? 2 : 0; };
    for (const Vorlagenelement &e : l.elemente)
        if (e.art == Elementart::Flaeche && e.bewegung != Bewegungsart::Keine)
            ende[klasse(e)] = std::max(ende[klasse(e)], e.verzoegerung + e.dauer);
    for (Vorlagenelement &e : l.elemente)
        if (e.art != Elementart::Flaeche && e.art != Elementart::Baustein)
            e.verzoegerung = std::max(e.verzoegerung, ende[klasse(e)]);
    if (videoformVon(b) == Videoform::Podest)
        l.zeilenVonHinten = true; // Bronze zuerst, der Sieger zuletzt
    return l;
}

namespace {

// Name einer Listenzeile, an der Stelle `x` und nur unter der Bedingung `nur`.
Vorlagenelement listenname(const QString &n, double x, double b, const QString &nur, bool zweizeilig = false)
{
    Vorlagenelement e = text(n, QRectF(x, 200, b, 82), QStringLiteral("{mitte}"), 44, 30, true, 0, QStringLiteral("text"), 300);
    e.zweizeilig = zweizeilig; // lange Paare neben Zahlen untereinander statt klein
    return jeZeile(wennGefuellt(e, nur));
}

// Zahlen und ihre Köpfe: Spalten bis 130 breit, rechts im Feld, sodass wenige Spalten dem Namen Platz lassen.
Vorlagenelement spalten(Vorlagenelement e)
{
    e.spaltenbreite = 130;
    e.ausrichtung = 2;
    return e;
}

Vorlagenlayout rohlayout(Videobild b)
{
    Vorlagenlayout l;
    if (b == kRandTafel) {
        // So breit wie der längere Text, zwischen 260 und 700 wie die mitgelieferte Tafel.
        l.elemente << balken(tr("Tafel"), QRectF(96, 64, 700, 100)) << flaeche(tr("Tafel, Kante"), QRectF(96, 64, 8, 100), QStringLiteral("akzent"))
                   << text(tr("Tanz"), QRectF(124, 72, 652, 48), QStringLiteral("{titel}"), 38, 26, true)
                   << text(tr("Runde"), QRectF(124, 120, 652, 34), QStringLiteral("{untertitel}"), 26, 20, false, 0, QStringLiteral("blass"));
        l.elemente.first().mindestbreite = 260;
        for (Vorlagenelement &e : l.elemente)
            e.dauer = 300;
        return l;
    }
    if (b == kRandUhr) {
        l.elemente << balken(tr("Feld"), QRectF(1614, 64, 210, 80), 0, Richtung::Oben)
                   << flaeche(tr("Linie"), QRectF(1614, 138, 210, 6), QStringLiteral("akzent"), 0, Richtung::Oben)
                   << text(tr("Uhrzeit"), QRectF(1614, 64, 210, 74), QStringLiteral("{uhrzeit}"), 50, 30, true, 1);
        for (Vorlagenelement &e : l.elemente)
            e.dauer = 300;
        return l;
    }
    switch (videoformVon(b)) {
    case Videoform::Leer:
        break;
    case Videoform::Bauchbinde: {
        // Feld für Nummer, Platz oder Uhrzeit; Tanz, Offizielle und Infotext haben nie eins, ihr Text beginnt am Rand.
        const bool ohneFeld = b == Videobild::Tanz || b == Videobild::Offizieller || b == Videobild::Infotext;
        const double feldB = ohneFeld ? 0 : b == Videobild::AlsNaechstes ? 296 : b == Videobild::Paar ? 165 : 156; // wie die mitgelieferte mit „11“ und „15:10“
        const bool mitLinie = b == Videobild::Paar || b == Videobild::AlsNaechstes; // neben einem Platz steht keine
        const double links = 96 + feldB, mindestens = 860 - feldB;
        // Balken und Linie sind so breit wie der längere Text, wie in der mitgelieferten Einblendung; das Logo folgt ihnen.
        const auto mit = [](Vorlagenelement e, double mindestens = 0) {
            e.folgt = QStringLiteral("balken");
            e.mindestbreite = mindestens;
            return e;
        };
        const auto oben = [](Vorlagenelement e) {
            e.mindestbreite = 200;
            return e;
        };
        l.elemente << oben(wennGefuellt(flaeche(tr("Oberzeile, Feld"), QRectF(96, 812, 760, 48), QStringLiteral("dunkel"), 200), QStringLiteral("oberzeile")))
                   << wennGefuellt(text(tr("Oberzeile"), QRectF(124, 812, 704, 48), QStringLiteral("{oberzeile}"), 28, 20, true, 0,
                                        QStringLiteral("akzent"), 300),
                                   QStringLiteral("oberzeile"));
        if (!ohneFeld)
            l.elemente << wennGefuellt(flaeche(tr("Feld links"), QRectF(96, 860, feldB, 156), QStringLiteral("platz")), QStringLiteral("kennung"))
                   << wennGefuellt(text(tr("Nummer oder Platz"), QRectF(102, 860, feldB - (mitLinie ? 20 : 12), 156), QStringLiteral("{kennung}"), 84, 40, true, 1,
                                        QStringLiteral("platztext"), 80),
                                   QStringLiteral("kennung"))
                   // Ohne Nummer oder Platz beginnt der Balken am Rand.
                   << wennLeer(flaeche(tr("Balken, Anfang"), QRectF(96, 860, feldB, 156), QStringLiteral("balkenVon")), QStringLiteral("kennung"))
                   << wennLeer(flaeche(tr("Linie, Anfang"), QRectF(96, 1008, feldB, 8), QStringLiteral("akzent")), QStringLiteral("kennung"));
        if (mitLinie)
            l.elemente << wennGefuellt(flaeche(tr("Linie, Feld links"), QRectF(links - 8, 860, 8, 156), QStringLiteral("akzent")), QStringLiteral("kennung"));
        l.elemente << mit(balken(tr("Balken"), QRectF(links, 860, 1376 - links, 156), 100), mindestens)
                   << mit(flaeche(tr("Linie"), QRectF(links, 1008, 1376 - links, 8), QStringLiteral("akzent"), 100), mindestens);
        Vorlagenelement fl = neuesElement(Elementart::Flagge);
        fl.feld = QRectF(links + 36, 876, 132, 116);
        fl.bewegung = Bewegungsart::Schieben;
        fl.richtung = Richtung::Unten;
        fl.verzoegerung = 280;
        fl.dauer = 250;
        // Das Logo des Stils rechts neben dem Balken, auf seiner Platte.
        {
            Vorlagenelement logo = neuesElement(Elementart::Logo);
            logo.feld = QRectF(1396, 874, 408, 128);
            logo.bewegung = Bewegungsart::Wischen;
            logo.verzoegerung = 280;
            logo.dauer = 250;
            l.elemente << mit(wennGefuellt(flaeche(tr("Logo, Platte"), QRectF(1376, 860, 448, 156), QStringLiteral("logoplatte"), 200), QStringLiteral("logo")))
                       << mit(wennGefuellt(logo, QStringLiteral("logo")));
        }
        // Ohne Flagge rückt die Schrift an ihren Platz; je eine Fassung, die Bedingung wählt.
        const QString flagge = QStringLiteral("flagge");
        l.elemente << fl
                   << mit(fassung(wennGefuellt(text(tr("Name (mit Flagge)"), QRectF(links + 196, 876, 1136 - links, 72), QStringLiteral("{titel}"), 62, 40, true, 0, QStringLiteral("text"), 280), flagge), "name"))
                   << mit(fassung(wennGefuellt(text(tr("Verein, Zusatz (mit Flagge)"), QRectF(links + 196, 948, 1136 - links, 52), QStringLiteral("{untertitel}"), 38, 28, false, 0, QStringLiteral("text"), 330), flagge), "zusatz"))
                   << mit(fassung(wennLeer(text(tr("Name (ohne Flagge)"), QRectF(links + 36, 876, 1296 - links, 72), QStringLiteral("{titel}"), 62, 40, true, 0, QStringLiteral("text"), 280), flagge), "name"))
                   << mit(fassung(wennLeer(text(tr("Verein, Zusatz (ohne Flagge)"), QRectF(links + 36, 948, 1296 - links, 52), QStringLiteral("{untertitel}"), 38, 28, false, 0, QStringLiteral("text"), 330), flagge), "zusatz"));
        break;
    }
    case Videoform::Tafel: {
        Vorlagenelement grund = balken(tr("Tafel"), QRectF(360, 330, 1200, 420), 0, Richtung::Mitte);
        grund.dauer = 400;
        l.elemente << grund << flaeche(tr("Linie"), QRectF(360, 330, 1200, 12), QStringLiteral("akzent"), 100)
                   << text(tr("Titel"), QRectF(408, 372, 1104, 180), QStringLiteral("{titel}"), 140, 60, true, 1)
                   << text(tr("Hervorgehoben"), QRectF(408, 552, 1104, 100), QStringLiteral("{hervorgehoben}"), 76, 44, true, 1, QStringLiteral("akzent"), 260)
                   << text(tr("Unterzeile"), QRectF(408, 652, 1104, 70), QStringLiteral("{untertitel}"), 48, 30, false, 1, QStringLiteral("text"), 320);
        break;
    }
    case Videoform::Uhr:
        l.elemente << balken(tr("Feld"), QRectF(1524, 64, 300, 120), 0, Richtung::Oben)
                   << flaeche(tr("Linie"), QRectF(1524, 178, 300, 6), QStringLiteral("akzent"), 100)
                   << text(tr("Uhrzeit"), QRectF(1524, 64, 300, 114), QStringLiteral("{titel}"), 76, 40, true, 1, QStringLiteral("text"), 100);
        break;
    case Videoform::Liste:
        kopf(l);
        l.zeileDy = 90;
        // Mit Zahlenspalten stehen ihre Köpfe rechts im Kopf, genau über den Zahlen der Zeilen.
        // Die Überschrift macht ihnen Platz, die Unterzeile behält die ganze Breite für Leseregel und Seitenzahl.
        l.elemente[l.elemente.size() - 2] = fassung(wennLeer(l.elemente.at(l.elemente.size() - 2), QStringLiteral("spalte1")), "titel");
        l.elemente << fassung(wennGefuellt(text(tr("Überschrift neben den Spaltenköpfen"), QRectF(132, 74, 868, 66), QStringLiteral("{titel}"), 56, 32, true),
                                           QStringLiteral("spalte1")), "titel")
                   << wennGefuellt(spalten(text(tr("Spaltenköpfe"), QRectF(1020, 72, 780, 66), QStringLiteral("{spalten}"), 28, 20, true, 1, QStringLiteral("blass"))),
                                   QStringLiteral("spalte1"));
        l.elemente << jeZeile(flaeche(tr("Zeile"), QRectF(96, 200, 1728, 82), QStringLiteral("dunkel"), 200))
                   << jeZeile(wennGefuellt(flaeche(tr("Zeile, jede zweite"), QRectF(96, 200, 1728, 82), QStringLiteral("zeileHell"), 200), QStringLiteral("gerade")))
                   << jeZeile(wennGefuellt(flaeche(tr("Zeile, hervorgehoben"), QRectF(96, 200, 1728, 82), QStringLiteral("hervor"), 200), QStringLiteral("hervor")))
                   << jeZeile(flaeche(tr("Zeile, Feld"), QRectF(96, 200, 190, 82), QStringLiteral("platz"), 200))
                   << jeZeile(wennGefuellt(flaeche(tr("Zeile, Marke"), QRectF(286, 200, 10, 82), QStringLiteral("akzent"), 200), QStringLiteral("hervor")))
                   << jeZeile(text(tr("Platz oder Nummer"), QRectF(106, 200, 170, 82), QStringLiteral("{links}"), 46, 30, true, 1,
                                   QStringLiteral("platztext"), 260));
        {
            Vorlagenelement fl = neuesElement(Elementart::Flagge);
            fl.feld = QRectF(310, 213, 88, 56);
            fl.jeZeile = true;
            fl.bewegung = Bewegungsart::Wischen;
            fl.verzoegerung = 320;
            fl.dauer = 200;
            l.elemente << fl;
        }
        // Der Name beginnt neben den Flaggen; hat keine Zeile eine, rückt er an ihren Platz.
        l.elemente << listenname(tr("Name"), 424, 760, QStringLiteral("flaggen,!wert1"))
                   << listenname(tr("Name ohne Flaggen"), 316, 868, QStringLiteral("!flaggen,!wert1"))
                   // Neben Zahlen reicht das Feld bis an den Rand; das Programm lässt es vor der ersten Spalte enden.
                   << listenname(tr("Name neben den Zahlen"), 424, 1376, QStringLiteral("flaggen,wert1"), true)
                   << listenname(tr("Name neben den Zahlen, ohne Flaggen"), 316, 1484, QStringLiteral("!flaggen,wert1"), true)
                   // Rechts je nach Inhalt: Verein allein, Verein über dem Land, oder die Zahlen.
                   << jeZeile(wennLeer(text(tr("Verein"), QRectF(1204, 200, 596, 82), QStringLiteral("{rechts}"), 34, 24, false, 2, QStringLiteral("blass"), 340),
                                       QStringLiteral("wert1,rechtsUnten")))
                   << jeZeile(wennGefuellt(text(tr("Verein über dem Land"), QRectF(1204, 205, 596, 38), QStringLiteral("{rechts}"), 32, 24, false, 2,
                                                            QStringLiteral("blass"), 340),
                                           QStringLiteral("rechtsUnten,!wert1")))
                   << jeZeile(wennGefuellt(text(tr("Land"), QRectF(1204, 243, 596, 34), QStringLiteral("{rechtsUnten}"), 28, 22, false, 2,
                                                            QStringLiteral("blass"), 340),
                                           QStringLiteral("rechtsUnten,!wert1")))
                   // Zahlen in Spalten: so viele, wie die Tabelle Köpfe hat.
                   << jeZeile(wennGefuellt(spalten(text(tr("Zahlen"), QRectF(1020, 200, 780, 82), QStringLiteral("{werte}"), 40, 20, true, 1, QStringLiteral("text"), 340)),
                                           QStringLiteral("wert1")));
        {
            // Erklärung der Spalten unter der letzten Zeile.
            // Tritt im Takt der Zeilen auf, als wäre sie die nächste.
            Vorlagenelement feld = wennGefuellt(flaeche(tr("Legende, Feld"), QRectF(96, 192, 1728, 48), QStringLiteral("balkenVon"), 200), QStringLiteral("legende"));
            Vorlagenelement schrift = wennGefuellt(text(tr("Legende"), QRectF(124, 192, 1672, 48), QStringLiteral("{legende}"), 28, 22, false, 0, QStringLiteral("blass"), 300),
                                                   QStringLiteral("legende"));
            feld.nachZeilen = schrift.nachZeilen = true;
            l.elemente << feld << schrift;
        }
        break;
    case Videoform::Nummern: {
        kopf(l);
        l.zeileDx = 268;
        l.zeileDy = 0;
        l.umbruchNach = 6;
        l.umbruchDy = 188;
        l.zeilentakt = 50;
        l.elemente << jeZeile(balken(tr("Kachel"), QRectF(168, 280, 240, 160), 200, Richtung::Oben))
                   << jeZeile(flaeche(tr("Kachel, Linie"), QRectF(168, 280, 240, 8), QStringLiteral("akzent"), 200, Richtung::Oben))
                   << jeZeile(text(tr("Nummer"), QRectF(178, 288, 220, 152), QStringLiteral("{links}"), 96, 40, true, 1, QStringLiteral("text"), 260))
                   << wennGefuellt(flaeche(tr("Nächste Gruppe, Feld"), QRectF(96, 880, 1728, 136), QStringLiteral("dunkel"), 500), QStringLiteral("danach"))
                   << wennGefuellt(text(tr("Nächste Gruppe"), QRectF(132, 890, 1656, 48), QStringLiteral("{danachTitel}"), 36, 26, false, 1, QStringLiteral("blass"), 600), QStringLiteral("danach"))
                   << wennGefuellt(text(tr("Nummern der nächsten Gruppe"), QRectF(132, 944, 1656, 60), QStringLiteral("{danach}"), 46, 24, true, 1, QStringLiteral("text"), 600), QStringLiteral("danach"));
        break;
    }
    case Videoform::Podest: {
        kopf(l);
        l.zeileDx = 580;
        l.zeileDy = 0;
        l.zeilentakt = 400;
        Vorlagenelement karte = jeZeile(balken(tr("Karte"), QRectF(96, 340, 560, 676), 250, Richtung::Unten));
        karte.dauer = 500;
        Vorlagenelement fl = neuesElement(Elementart::Flagge);
        fl.feld = QRectF(256, 546, 240, 150);
        fl.jeZeile = true;
        fl.bewegung = Bewegungsart::Wischen;
        fl.verzoegerung = 600;
        l.elemente << karte << jeZeile(flaeche(tr("Karte, Platzfarbe"), QRectF(96, 340, 560, 190), QStringLiteral("platz"), 250, Richtung::Unten))
                   << jeZeile(text(tr("Platz"), QRectF(110, 350, 532, 170), QStringLiteral("{links}"), 140, 60, true, 1, QStringLiteral("platztext"), 500))
                   << fl;
        Vorlagenelement n = jeZeile(text(tr("Name"), QRectF(120, 720, 512, 140), QStringLiteral("{mitte}"), 46, 28, true, 1, QStringLiteral("text"), 600));
        n.zweizeilig = true;
        l.elemente << n << jeZeile(text(tr("Verein"), QRectF(120, 880, 512, 50), QStringLiteral("{rechts}"), 30, 22, false, 1, QStringLiteral("text"), 650));
        break;
    }
    case Videoform::Punkte: {
        l.zeileDx = 216;
        l.zeileDy = 0;
        l.zeilentakt = 50;
        l.elemente << wennGefuellt(flaeche(tr("Oberzeile, Feld"), QRectF(96, 660, 900, 48), QStringLiteral("dunkel")), QStringLiteral("oberzeile"))
                   << text(tr("Oberzeile"), QRectF(124, 660, 844, 48), QStringLiteral("{oberzeile}"), 28, 20, true, 0, QStringLiteral("akzent"), 100)
                   << balken(tr("Namensbalken"), QRectF(96, 708, 1728, 116)) << flaeche(tr("Nummer, Feld"), QRectF(96, 708, 140, 116), QStringLiteral("dunkel"))
                   << text(tr("Nummer"), QRectF(100, 708, 132, 116), QStringLiteral("{kennung}"), 62, 30, true, 1, QStringLiteral("text"), 100)
                   << text(tr("Name"), QRectF(264, 708, 1000, 116), QStringLiteral("{titel}"), 56, 36, true, 0, QStringLiteral("text"), 150)
                   << text(tr("Verein"), QRectF(1284, 708, 512, 116), QStringLiteral("{untertitel}"), 32, 24, false, 2, QStringLiteral("text"), 200)
                   << jeZeile(flaeche(tr("Punktefeld"), QRectF(96, 824, 212, 192), QStringLiteral("dunkel"), 250, Richtung::Oben))
                   << jeZeile(flaeche(tr("Punktefeld, Linie"), QRectF(96, 824, 212, 4), QStringLiteral("akzent"), 250, Richtung::Oben))
                   << jeZeile(text(tr("Kategorie"), QRectF(102, 832, 200, 72), QStringLiteral("{mitte}"), 26, 18, false, 1, QStringLiteral("text"), 300))
                   << jeZeile(text(tr("Wert"), QRectF(102, 908, 200, 100), QStringLiteral("{rechts}"), 64, 34, true, 1, QStringLiteral("akzent"), 350));
        break;
    }
    }
    return l;
}

Videozeile zeile(const QString &links, const QString &mitte, const QString &rechts, int rang, const QString &flagge = QString())
{
    Videozeile z;
    z.links = links;
    z.mitte = mitte;
    z.rechts = rechts;
    z.rang = rang;
    z.flagge = flagge;
    z.nummer = links;
    z.nation = flagge.startsWith(QLatin1String("land/")) ? flagge.mid(5) : QString();
    return z;
}

// Von Hand gefüllt, wo die Demo nichts hergibt (Zeitplan, absolute Wertung).
Videoszene handszene(Videobild b)
{
    Videoszene s;
    s.bild = b;
    s.form = videoformVon(b);
    const QStringList namen = {QStringLiteral("Anna Muster / Ben Beispiel"), QStringLiteral("Clara Probe / David Test"),
                               QStringLiteral("Eva Entwurf / Felix Vorlage"), QStringLiteral("Greta Raster / Henri Feld"),
                               QStringLiteral("Ida Zeile / Jonas Spalte"), QStringLiteral("Kira Balken / Lars Linie")};
    const QStringList vereine = {QStringLiteral("TSC Musterstadt"), QStringLiteral("Tanzclub Beispielhausen"), QStringLiteral("TSG Probeheim"),
                                 QStringLiteral("TC Entwurf"), QStringLiteral("TSA Rasterfeld"), QStringLiteral("TSV Vorlage")};
    // Kennungen, zu denen es ein Flaggenbild gibt, wie sie auch die Sendung liefert.
    const QString laender[] = {QStringLiteral("land/GER"), QStringLiteral("land/AUT"), QStringLiteral("land/SUI"),
                               QStringLiteral("land/ITA"), QStringLiteral("land/FRA"), QStringLiteral("land/NED")};
    switch (b) {
    case Videobild::Zwischenstand:
    case Videobild::Wertung:
    case Videobild::Tanzpunkte:
        s.titel = b == Videobild::Tanzpunkte ? tr("Punkte Tango") : b == Videobild::Wertung ? tr("Wertung") : tr("Zwischenstand nach 3 von 5 Tänzen");
        s.untertitel = tr("Hauptgruppe S Standard · Endrunde");
        s.spalten = {QStringLiteral("LW"), QStringLiteral("TG"), QStringLiteral("WW"), QStringLiteral("Σ")};
        s.summenspalte = true;
        for (int i = 0; i < 6; ++i) {
            Videozeile z = zeile(QString::number(i + 1), namen.at(i), QString(), i + 1, laender[i]);
            z.werte = {QString::number(i + 1), QString::number((i + 1) % 6 + 1), QString::number(i + 1), QString::number(3 * i + 4)};
            if (b == Videobild::Tanzpunkte)
                z.werte = {QStringLiteral("%1,250").arg(38 - i)};
            s.zeilen << z;
        }
        if (b == Videobild::Tanzpunkte) { // je Paar nur die Punkte in diesem Tanz
            s.spalten = {tr("Punkte")};
            s.summenspalte = false;
        }
        break;
    case Videobild::Zeitplan:
        s.titel = tr("Zeitplan");
        s.untertitel = tr("Fläche A");
        s.zeilen << zeile(tr("Jetzt"), tr("Hauptgruppe S Standard · Endrunde"), QString(), 0) << zeile(QStringLiteral("15:10"), tr("Siegerehrung"), QString(), 0)
                 << zeile(QStringLiteral("15:20"), tr("Pause"), QString(), 0) << zeile(QStringLiteral("15:40"), tr("Hauptgruppe S Latein · Vorrunde"), QString(), 0);
        break;
    case Videobild::AlsNaechstes:
        s.kennung = QStringLiteral("15:10");
        s.titel = tr("Siegerehrung");
        s.untertitel = tr("Als Nächstes · Fläche A");
        break;
    case Videobild::KissAndCry:
        s.kennung = QStringLiteral("42");
        s.titel = namen.at(0);
        s.untertitel = vereine.at(0);
        s.flagge = laender[0];
        s.oberzeile = tr("Hauptgruppe S Standard · Endrunde · Tango");
        for (const auto &[k, n, w] : {std::tuple(QStringLiteral("TQ"), tr("Technical Quality"), QStringLiteral("9,25")),
                                      std::tuple(QStringLiteral("MM"), tr("Movement to Music"), QStringLiteral("9,00")),
                                      std::tuple(QStringLiteral("PS"), tr("Partnering Skill"), QStringLiteral("9,25")),
                                      std::tuple(QStringLiteral("CP"), tr("Choreography"), QStringLiteral("9,50")),
                                      std::tuple(QString(), tr("Gesamt"), QStringLiteral("37,00")),
                                      std::tuple(QString(), tr("Platz"), QStringLiteral("1."))}) {
            Videozeile z = zeile(k, n, w, 0);
            s.zeilen << z;
        }
        break;
    case Videobild::Podest:
        s.titel = tr("Siegerehrung");
        s.untertitel = tr("Hauptgruppe S Standard");
        for (int i = 0; i < 3; ++i)
            s.zeilen << zeile(QString::number(i + 1), namen.at(i), vereine.at(i), i + 1, laender[i]);
        break;
    case Videobild::Uhr:
        s.titel = QStringLiteral("15:30");
        break;
    case Videobild::Pause:
    case Videobild::Eroeffnung:
        s.titel = b == Videobild::Pause ? tr("Pause") : tr("Tanzturnier");
        s.hervorgehoben = b == Videobild::Pause ? tr("Weiter um 15:30 Uhr") : QString();
        s.untertitel = tr("Hauptgruppe S Standard");
        break;
    default:
        if (s.form == Videoform::Bauchbinde) {
            s.kennung = QStringLiteral("42");
            s.titel = namen.at(0);
            s.untertitel = vereine.at(0);
            s.oberzeile = tr("Hauptgruppe S Standard · Endrunde");
            s.flagge = laender[0];
        } else {
            s.titel = videobildName(b);
            s.untertitel = tr("Hauptgruppe S Standard · Endrunde");
            for (int i = 0; i < 6; ++i)
                s.zeilen << zeile(QString::number(i + 1), namen.at(i), vereine.at(i), b == Videobild::Ergebnis ? i + 1 : 0, laender[i]);
        }
        break;
    }
    s.felder = {{QStringLiteral("turnier"), tr("Hauptgruppe S Standard")}, {QStringLiteral("runde"), tr("Endrunde")},
                {QStringLiteral("tanz"), tr("Tango")}, {QStringLiteral("rundeTanz"), tr("Endrunde · Tanz 2 von 5")}, {QStringLiteral("veranstaltung"), tr("Tanzturnier")},
                {QStringLiteral("ort"), tr("Musterstadt")}, {QStringLiteral("nation"), QStringLiteral("GER")},
                {QStringLiteral("ortNation"), QStringLiteral("GER")}, {QStringLiteral("startnummer"), QStringLiteral("42")},
                {QStringLiteral("disziplinTitel"), tr("Standard") + QStringLiteral(" / ") + (b == Videobild::Tanzpunkte ? tr("Tango") : s.titel)}};
    if (b == Videobild::KissAndCry && s.zeilen.size() > 2) {
        const qsizetype n = s.zeilen.size();
        for (qsizetype i = 0; i < n - 2; ++i) {
            s.felder.insert(QStringLiteral("komponente%1").arg(i + 1), s.zeilen.at(i).links);
            s.felder.insert(QStringLiteral("punkte%1").arg(i + 1), s.zeilen.at(i).rechts);
        }
        s.felder.insert(QStringLiteral("gesamtWort"), s.zeilen.at(n - 2).mitte);
        s.felder.insert(QStringLiteral("gesamt"), s.zeilen.at(n - 2).rechts);
        s.felder.insert(QStringLiteral("platzWort"), s.zeilen.at(n - 1).mitte);
        s.felder.insert(QStringLiteral("platz"), s.zeilen.at(n - 1).rechts);
    }
    return s;
}

} // namespace

Videoszene videoBeispielszene(Videobild b, bool langeNamen, int zeilen)
{
    if (istRandstueck(b)) { // leeres Bild, an dem nur Tafel und kleine Uhr stehen
        Videoszene r;
        r.ecke1 = langeNamen ? tr("Langsamer Walzer") : tr("Tango");
        r.ecke2 = tr("Endrunde · Tanz 2 von 5");
        r.zusatzuhr = true;
        r.randfelder = {{QStringLiteral("tanz"), r.ecke1},
                        {QStringLiteral("rundeTanz"), r.ecke2},
                        {QStringLiteral("runde"), tr("Endrunde")},
                        {QStringLiteral("turnier"), tr("Hauptgruppe S Standard")},
                        {QStringLiteral("veranstaltung"), tr("Tanzturnier")}};
        return r;
    }
    static const Veranstaltung demo = druckDemo();
    Videoszene s;
    if (!demo.turniere.empty() && !demo.turniere.front().runden.empty()) {
        const Turnier &t = demo.turniere.front();
        Videowahl w;
        w.bild = b == kStartnummern ? Videobild::Einteilung : b;
        w.namen = b == Videobild::Einteilung; // das Layout der Einteilung ist für Zeilen, das der Nummern liegt unter kStartnummern
        w.turnier = 0;
        w.runde = static_cast<int>(t.runden.size()) - 1;
        const Runde &er = t.runden.back();
        if (!er.startnummern.empty())
            w.startnummer = er.startnummern.front();
        if (b == kStartnummern || b == Videobild::Einteilung || b == Videobild::Qualifizierte || b == Videobild::Ausgeschiedene)
            w.runde = 0;
        if (b == Videobild::Offizieller)
            w.offizieller = t.rollen.turnierleiterId > 0 ? t.rollen.turnierleiterId : demo.funktionaere.empty() ? 0 : demo.funktionaere.front().id;
        if (b == Videobild::Infotext) {
            w.text1 = tr("Herzlich willkommen");
            w.text2 = QString::fromStdString(demo.titel);
        }
        if (b == Videobild::Pause) {
            w.pauseBis = QTime(15, 30);
            w.jetzt = QDateTime(QDate(2026, 12, 19), QTime(15, 10));
            w.pauseMit = tr("Hauptgruppe S Standard · Endrunde");
        }
        // Der Zwischenstand zeigte nach dem letzten Tanz die Wertung, „Ergebnis nach Tanz“ nur bei absoluter Wertung Zahlenspalten.
        if (b != Videobild::Zwischenstand && b != Videobild::Tanzpunkte)
            s = baueVideoszene(demo, w);
    }
    if (s.form == Videoform::Leer)
        s = handszene(b);
    if (zeilen > 0 && s.form == Videoform::Nummern && !s.nummern.isEmpty()) {
        const QStringList alt = s.nummern;
        s.nummern.clear();
        for (int i = 0; i < zeilen; ++i)
            s.nummern << alt.at(i % alt.size());
    } else if (zeilen > 0 && !s.zeilen.isEmpty()) {
        const QList<Videozeile> alt = s.zeilen;
        s.zeilen.clear();
        for (int i = 0; i < zeilen; ++i)
            s.zeilen << alt.at(i % alt.size());
    }
    if (langeNamen) {
        Starter paar;
        paar.partner = {"Maximilian-Alexander", "von Hohenstein-Wittgenberg", "", ""};
        paar.partnerin = {"Anna-Katharina", "Schulze-Delitzsch", "", ""};
        const QString lang = QString::fromStdString(anzeigename(paar));
        QStringList kurz;
        for (const std::string &x : kurznamen(paar))
            kurz << QString::fromStdString(x);
        const QString verein = QStringLiteral("Tanzsportgemeinschaft Schwarz-Weiß Oberhausen-Rheinhausen im TSV 1899 e. V.");
        if (s.form == Videoform::Bauchbinde || s.form == Videoform::Punkte) {
            s.titel = lang;
            s.titelKurz = kurz;
            if (!s.untertitel.isEmpty())
                s.untertitel = verein;
        }
        for (qsizetype i = 0; i < s.zeilen.size(); i += 2) {
            if (s.form == Videoform::Punkte)
                break;
            s.zeilen[i].mitte = lang;
            s.zeilen[i].mitteKurz = kurz;
            if (!s.zeilen[i].rechts.isEmpty())
                s.zeilen[i].rechts = verein;
        }
    }
    return s;
}

// --- Prüfen --------------------------------------------------------------------

namespace {

bool hatTeilalpha(const QImage &bild)
{
    for (int y = 0; y < bild.height(); ++y) {
        const auto *z = reinterpret_cast<const quint32 *>(bild.constScanLine(y));
        for (int x = 0; x < bild.width(); ++x)
            if (const quint32 a = z[x] >> 24; a != 0 && a != 255)
                return true;
    }
    return false;
}

// Tafel und kleine Uhr, soweit die Szene sie trägt und die Vorlage ihnen ein Layout gibt.
QList<Videoszene> randszenen(const Videoszene &s)
{
    QList<Videoszene> r;
    if (!s.ecke1.isEmpty())
        if (const Videoszene x = randszene(s, kRandTafel); x.form != Videoform::Leer)
            r << x;
    if (s.zusatzuhr)
        if (const Videoszene x = randszene(s, kRandUhr); x.form != Videoform::Leer)
            r << x;
    return r;
}

QPointF versatz(const Vorlagenlayout &l, int i)
{
    if (l.umbruchNach <= 0)
        return QPointF(l.zeileDx * i, l.zeileDy * i);
    return QPointF(l.zeileDx * (i % l.umbruchNach) + l.umbruchDx * (i / l.umbruchNach),
                   l.zeileDy * (i % l.umbruchNach) + l.umbruchDy * (i / l.umbruchNach));
}

} // namespace

QPointF vorlagenversatz(const Vorlagenlayout &l, int i) { return versatz(l, i); }

bool videoBrauchtAlpha(const Videoszene &s, const Videogestaltung &g)
{
    const QList<Videoszene> rand = randszenen(s);
    if (s.form == Videoform::Leer && rand.isEmpty())
        return false;
    if (const Vorlagenlayout *l = layoutDer(s); l && layoutBlendet(*l))
        return true;
    for (const Videoszene &x : rand)
        if (layoutBlendet(*layoutDer(x)))
            return true;
    Videogestaltung durch = g;
    durch.hintergrund = Videohintergrund::Durchsichtig;
    QImage bild(960, 540, QImage::Format_ARGB32_Premultiplied);
    const auto zeichne = [&](const Videoszene &von, const Videoszene &nach, double ms) {
        bild.fill(Qt::transparent);
        QPainter p(&bild);
        zeichneVideouebergang(p, bild.rect(), von, nach, ms, durch);
        p.end();
        return hatTeilalpha(bild);
    };
    const double auf = videouebergangDauer(Videoszene(), s);
    if (zeichne(Videoszene(), s, auf + 1))
        return true;
    if (!layoutDer(s) && rand.isEmpty()) // die mitgelieferten Bewegungen sind in --video-signale geprüft
        return false;
    // Auch in der Bewegung: Schrift, die vor ihrer Fläche erscheint, stünde frei.
    for (int i = 1; i <= 8; ++i)
        if (zeichne(Videoszene(), s, auf * i / 9.0))
            return true;
    const double ab = videouebergangDauer(s, Videoszene());
    for (int i = 1; i <= 3; ++i)
        if (zeichne(s, Videoszene(), ab * i / 4.0))
            return true;
    return false;
}

bool vorlageZeigtUhrzeit(const Videoszene &s)
{
    const auto zeigt = [](const Videoszene &x) {
        const Vorlagenlayout *l = layoutDer(x);
        return l && std::any_of(l->elemente.begin(), l->elemente.end(), [](const Vorlagenelement &e) {
            return e.art == Elementart::Text && (e.text.contains(QLatin1String("{uhrzeit}")) || e.text.contains(QLatin1String("{datum}")));
        });
    };
    if (zeigt(s))
        return true;
    const QList<Videoszene> rand = randszenen(s);
    return std::any_of(rand.begin(), rand.end(), zeigt);
}

QStringList nichtMitgegebeneSchriften(const Videovorlage &v)
{
    QStringList eingebettet, aus;
    for (const Vorlagenschrift &x : v.schriften)
        eingebettet << meldeSchriftAn(x.daten);
    const auto nimm = [&](const QString &f) {
        if (!f.isEmpty() && !eingebettet.contains(f, Qt::CaseInsensitive) && !aus.contains(f, Qt::CaseInsensitive))
            aus << f;
    };
    nimm(v.stil.schrift);
    for (const Vorlagenlayout &l : v.layouts)
        for (const Vorlagenelement &e : l.elemente)
            if (e.art == Elementart::Text)
                nimm(e.schrift);
    return aus;
}

QStringList vorlagenmaengel(const Videoszene &s)
{
    QStringList m;
    const Videovorlage *v = s.vorlage.p.get();
    if (!v)
        return m;
    const Vorlagenlayout *l = layoutDer(s);
    QStringList eingebettet;
    for (const Vorlagenschrift &x : v->schriften)
        eingebettet << meldeSchriftAn(x.daten);
    QStringList schriften{v->stil.schrift}, bilder;
    if (!v->stil.logo.isEmpty())
        bilder << v->stil.logo;
    QList<const Vorlagenlayout *> layouts;
    if (l)
        layouts << l;
    const QList<Videoszene> rand = randszenen(s);
    for (const Videoszene &x : rand)
        layouts << layoutDer(x);
    for (const Vorlagenlayout *x : std::as_const(layouts)) {
        for (const Vorlagenelement &e : x->elemente) {
            if (e.art == Elementart::Text)
                schriften << e.schrift;
            if (e.art == Elementart::Bild)
                bilder << e.bild;
        }
    }
    schriften.removeDuplicates();
    for (const QString &f : std::as_const(schriften)) {
        if (f.isEmpty() || eingebettet.contains(f, Qt::CaseInsensitive))
            continue;
        if (!QFontDatabase::hasFamily(f))
            m << tr("Die Schrift „%1“ fehlt auf diesem Rechner; gezeichnet wird mit der mitgelieferten Schrift.").arg(f);
    }
    bilder.removeDuplicates();
    for (const QString &k : std::as_const(bilder))
        if (k.isEmpty() || vorlagenbild(k, v).isNull())
            m << tr("Ein Bild der Vorlage fehlt; an seiner Stelle bleibt das Bild leer.");
    if (!l)
        return m;
    if (l->elemente.isEmpty())
        m << tr("Das Layout dieser Einblendung hat keine Elemente: Auf Sendung bliebe das Bild leer.");
    const int n = vorlagenzeilen(s);
    int draussen = 0;
    double dauer = 0;
    const QRectF bildfeld(0, 0, 1920, 1080);
    for (int i = 0; i < n; ++i) {
        bool raus = false;
        for (const Vorlagenelement &e : l->elemente)
            raus = raus || (e.jeZeile && e.art != Elementart::Baustein && elementGezeigt(e, s, i, true)
                            && !bildfeld.contains(e.feld.translated(versatz(*l, i))));
        draussen += raus;
    }
    for (const Vorlagenelement &e : l->elemente)
        if (e.nachZeilen && elementGezeigt(e, s, -1, true) && !bildfeld.contains(e.feld.translated(versatz(*l, n)))) {
            m << tr("„%1“ steht unter der letzten Zeile und passt bei %2 Zeilen nicht mehr ins Bild.").arg(e.name).arg(n);
            break;
        }
    if (draussen > 0)
        m << tr("%1 von %2 Zeilen passen nicht ganz ins Bild (Versatz je Zeile im Reiter „Einblendung“).").arg(draussen).arg(n);
    for (const Vorlagenelement &e : l->elemente)
        if (e.art != Elementart::Baustein)
            dauer = std::max(dauer, elementdauer(e) + (e.jeZeile ? std::max(0, n - 1) : e.nachZeilen && !l->zeilenVonHinten ? n : 0) * l->zeilentakt);
    if (dauer > 3000)
        m << tr("Der Auftritt dauert %1 Sekunden. Wird in dieser Zeit die nächste Einblendung gesendet, bricht er nach einer Sekunde ab.")
                 .arg(QLocale().toString(dauer / 1000, 'f', 1));
    return m;
}

QStringList elementeAusserhalb(const Vorlagenlayout &l)
{
    const QRectF sicher(96, 54, 1728, 972);
    QStringList namen;
    for (const Vorlagenelement &e : l.elemente) {
        if (e.art != Elementart::Text && e.art != Elementart::Flagge && e.art != Elementart::Logo)
            continue;
        if (!sicher.contains(e.feld))
            namen << (e.name.isEmpty() ? elementartName(e.art) : e.name);
    }
    return namen;
}

} // namespace tz
