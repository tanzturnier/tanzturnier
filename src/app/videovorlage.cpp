// Videovorlagen: Modell, Datei, Platzhalter und Bewegung (siehe videovorlage.h).
// Gezeichnet werden die Elemente in videozeichnen.cpp.
#include "videovorlage.h"

#include "videoausgabe.h"
#include "videosaetze.h"

#include "kern/stammdaten.h"

#include <QBuffer>
#include <QCache>
#include <QCoreApplication>
#include <QCryptographicHash>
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
#include <cmath>
#include <memory>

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

void schreibeFlaeche(QJsonObject &o, const Vorlagenelement &e)
{
    o["farbe"] = json(e.farbe);
    if (e.verlauf) {
        o["farbeBis"] = json(e.farbeBis);
        o["verlauf"] = e.verlaufSenkrecht ? "senkrecht" : "waagrecht";
    }
    if (e.radius > 0)
        o["radius"] = e.radius;
    if (e.mindestbreite > 0)
        o["mindestbreite"] = e.mindestbreite;
}

void schreibeText(QJsonObject &o, const Vorlagenelement &e)
{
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
}

void schreibeBewegung(QJsonObject &o, const Vorlagenelement &e)
{
    o["bewegung"] = kBewegung[static_cast<int>(e.bewegung)];
    if (e.bewegung == Bewegungsart::Keine)
        return;
    o["richtung"] = kRichtung[static_cast<int>(e.richtung)];
    if (e.bewegung != Bewegungsart::Frei) {
        o["verzoegerung"] = e.verzoegerung;
        o["dauer"] = e.dauer;
        return;
    }
    QJsonArray k;
    for (const Vorlagenkeyframe &x : e.keyframes)
        k.append(QJsonObject{{"ms", x.ms}, {"dx", x.dx}, {"dy", x.dy}, {"deckkraft", x.deckkraft},
                             {"aufgedeckt", x.aufgedeckt}, {"kurve", kKurve[static_cast<int>(x.kurve)]}});
    o["keyframes"] = k;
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
    if (e.art == Elementart::Flaeche)
        schreibeFlaeche(o, e);
    if (e.art == Elementart::Text)
        schreibeText(o, e);
    if (e.art == Elementart::Bild) {
        o["bild"] = e.bild;
        o["einpassen"] = kEinpassen[static_cast<int>(e.einpassen)];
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
    if (!e.folgt.isEmpty())
        o["folgt"] = e.folgt;
    schreibeBewegung(o, e);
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

QList<Videobild> vorlagenEinblendungen()
{
    return alleVideobilder() << kStartnummern << kRandTafel << kRandUhr;
}

QString einblendungsname(Videobild b)
{
    return b == kRandTafel ? tr("Tafel am Rand (Tanz, Runde)") : b == kRandUhr ? tr("Kleine Uhr am Rand") : b == kStartnummern ? tr("Startnummern (Einteilung, große Felder)") : videobildName(b);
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


} // namespace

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

namespace {

// Schriften und Bilder der Layouts, die dieser Rechner nicht hat.
QStringList fehlendes(const Videovorlage &v, const QList<const Vorlagenlayout *> &layouts)
{
    QStringList eingebettet;
    for (const Vorlagenschrift &x : v.schriften)
        eingebettet << meldeSchriftAn(x.daten);
    QStringList schriften{v.stil.schrift}, bilder;
    if (!v.stil.logo.isEmpty())
        bilder << v.stil.logo;
    for (const Vorlagenlayout *x : layouts) {
        for (const Vorlagenelement &e : x->elemente) {
            if (e.art == Elementart::Text)
                schriften << e.schrift;
            if (e.art == Elementart::Bild)
                bilder << e.bild;
        }
    }
    QStringList m;
    schriften.removeDuplicates();
    for (const QString &f : std::as_const(schriften)) {
        if (f.isEmpty() || eingebettet.contains(f, Qt::CaseInsensitive))
            continue;
        if (!QFontDatabase::hasFamily(f))
            m << tr("Die Schrift „%1“ fehlt auf diesem Rechner; gezeichnet wird mit der mitgelieferten Schrift.").arg(f);
    }
    bilder.removeDuplicates();
    for (const QString &k : std::as_const(bilder))
        if (k.isEmpty() || vorlagenbild(k, &v).isNull())
            m << tr("Ein Bild der Vorlage fehlt; an seiner Stelle bleibt das Bild leer.");
    return m;
}

// Was bei den `n` Zeilen der Szene nicht mehr ins Bild passt.
QStringList ausserhalbDesBilds(const Vorlagenlayout &l, const Videoszene &s, int n)
{
    const QRectF bildfeld(0, 0, 1920, 1080);
    const auto drin = [&](const Vorlagenelement &e, int zeile) { return bildfeld.contains(e.feld.translated(vorlagenversatz(l, zeile))); };
    int draussen = 0;
    for (int i = 0; i < n; ++i)
        draussen += std::any_of(l.elemente.begin(), l.elemente.end(), [&](const Vorlagenelement &e) {
            return e.jeZeile && e.art != Elementart::Baustein && elementGezeigt(e, s, i, true) && !drin(e, i);
        });
    QStringList m;
    const auto darunter = std::find_if(l.elemente.begin(), l.elemente.end(),
                                       [&](const Vorlagenelement &e) { return e.nachZeilen && elementGezeigt(e, s, -1, true) && !drin(e, n); });
    if (darunter != l.elemente.end())
        m << tr("„%1“ steht unter der letzten Zeile und passt bei %2 Zeilen nicht mehr ins Bild.").arg(darunter->name).arg(n);
    if (draussen > 0)
        m << tr("%1 von %2 Zeilen passen nicht ganz ins Bild (Versatz je Zeile im Reiter „Einblendung“).").arg(draussen).arg(n);
    return m;
}

// Auftritt des ganzen Layouts in ms, mit dem Takt der `n` Zeilen.
double auftrittsdauer(const Vorlagenlayout &l, int n)
{
    double dauer = 0;
    for (const Vorlagenelement &e : l.elemente) {
        if (e.art == Elementart::Baustein)
            continue;
        const int takte = e.jeZeile ? std::max(0, n - 1) : e.nachZeilen && !l.zeilenVonHinten ? n : 0;
        dauer = std::max(dauer, elementdauer(e) + takte * l.zeilentakt);
    }
    return dauer;
}

} // namespace

QStringList vorlagenmaengel(const Videoszene &s)
{
    const Videovorlage *v = s.vorlage.p.get();
    if (!v)
        return {};
    const Vorlagenlayout *l = layoutDer(s);
    QList<const Vorlagenlayout *> layouts;
    if (l)
        layouts << l;
    const QList<Videoszene> rand = randszenen(s);
    for (const Videoszene &x : rand)
        layouts << layoutDer(x);
    QStringList m = fehlendes(*v, layouts);
    if (!l)
        return m;
    if (l->elemente.isEmpty())
        m << tr("Das Layout dieser Einblendung hat keine Elemente: Auf Sendung bliebe das Bild leer.");
    const int n = vorlagenzeilen(s);
    m << ausserhalbDesBilds(*l, s, n);
    if (const double dauer = auftrittsdauer(*l, n); dauer > 3000)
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
