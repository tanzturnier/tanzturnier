// Vorlagenformat: Tabelle der Schlüssel, strenge Prüfung und Beschreibung (siehe videoformat.h).
#include "videoformat.h"

#include "videoausgabe.h"

#include <QRegularExpression>

#include <cmath>

namespace tz {

namespace {

enum class Wert { Zahl, Ganzzahl, JaNein, Text, Wort, Farbe, Festfarbe, Bedingung, Bild, Schrift, Stuetzpunkte };

constexpr int bit(Elementart a) { return 1 << static_cast<int>(a); }
constexpr int kAlle = 0x3f, kOhneBaustein = kAlle & ~bit(Elementart::Baustein);
constexpr int kFl = bit(Elementart::Flaeche), kTx = bit(Elementart::Text), kBi = bit(Elementart::Bild);

struct Schluessel {
    const char *name;
    Wert wert;
    int arten; // Elementarten, für die er gilt
    double von, bis; // Zahl: Bereich; Text: höchste Länge in `bis`
    const char *vorgabe;
    const char *zweck;
};

// Bereiche wie beim Laden (element() in videovorlage.cpp); der Selbsttest vergleicht beide.
const Schluessel kElement[] = {
    {"name", Wert::Text, kAlle, 0, 60, "", "Name im Editor, kurz und eindeutig"},
    {"x", Wert::Zahl, kAlle, -1920, 3840, "", "linke Kante, Raster 1920 × 1080"},
    {"y", Wert::Zahl, kAlle, -1080, 2160, "", "obere Kante"},
    {"b", Wert::Zahl, kAlle, 1, 3840, "", "Breite"},
    {"h", Wert::Zahl, kAlle, 1, 2160, "", "Höhe"},
    {"deckkraft", Wert::Zahl, kOhneBaustein, 0, 1, "1", "unter 1 nur über NDI oder SDI mit Key und Fill sauber"},
    {"farbe", Wert::Farbe, kFl | kTx, 0, 0, "@balkenVon, bei Text @text", "Fläche oder Schrift"},
    {"verlauf", Wert::Wort, kFl, 0, 0, "", "Verlauf von farbe nach farbeBis; null = keiner"},
    {"farbeBis", Wert::Farbe, kFl, 0, 0, "@balkenBis", "zweite Farbe, nur mit verlauf"},
    {"radius", Wert::Zahl, kFl, 0, 540, "0", "runde Ecken; über 0 braucht den Alphakanal"},
    {"mindestbreite", Wert::Zahl, kFl, 0, 1920, "0", "über 0: Die Fläche wird so schmal, wie die Texte in ihr es zulassen, b ist die größte Breite"},
    {"text", Wert::Text, kTx, 0, 300, "", "Text mit Platzhaltern in geschweiften Klammern"},
    {"schrift", Wert::Schrift, kTx, 0, 0, "Schrift des Stils", "Schriftfamilie; leer = die des Stils"},
    {"groesse", Wert::Zahl, kTx, 8, 600, "48", "Schriftgröße; Schrift braucht etwa das 1,2-Fache als Höhe h"},
    {"kleinste", Wert::Zahl, kTx, 8, 600, "28", "so klein darf das Programm sie für lange Texte machen, danach kürzt es; höchstens groesse"},
    {"fett", Wert::JaNein, kTx, 0, 0, "true", ""},
    {"kursiv", Wert::JaNein, kTx, 0, 0, "false", ""},
    {"versalien", Wert::JaNein, kTx, 0, 0, "false", "alles groß"},
    {"zweizeilig", Wert::JaNein, kTx, 0, 0, "false", "lange Texte in zwei Zeilen statt klein; h für zwei Zeilen wählen"},
    {"spaltenbreite", Wert::Zahl, kTx, 0, 1920, "0", "nur bei {werte} oder {spalten} allein: höchste Breite einer Spalte"},
    {"ausrichtung", Wert::Wort, kTx, 0, 0, "links", "im Feld"},
    {"bild", Wert::Bild, kBi, 0, 0, "", "Kennung eines Bilds, das schon in der Vorlage steckt"},
    {"einpassen", Wert::Wort, kBi, 0, 0, "ganz", ""},
    {"nur", Wert::Wort, kOhneBaustein, 0, 0, "immer", "zeigen, wenn nurFeld gefüllt beziehungsweise leer ist"},
    {"nurFeld", Wert::Bedingung, kOhneBaustein, 0, 0, "", "Platzhalter ohne Klammern, mehrere mit Komma, ! davor kehrt um; dazu flagge, flaggen, plaetze, logo, hervor, gerade"},
    {"gruppe", Wert::Text, kOhneBaustein, 0, 60, "", "gleiche Kennung = im Editor gemeinsam gewählt"},
    {"fassung", Wert::Text, kOhneBaustein, 0, 60, "", "gleiche Kennung = dasselbe Teil für zwei Fälle (mit und ohne Flagge)"},
    {"folgt", Wert::Text, kOhneBaustein, 0, 60, "", "gleiche Kennung wie eine Fläche mit mindestbreite = rückt mit ihr"},
    {"jeZeile", Wert::JaNein, kOhneBaustein, 0, 0, "false", "einmal je Zeile der Liste, versetzt um zeileDx und zeileDy"},
    {"nachZeilen", Wert::JaNein, kOhneBaustein, 0, 0, "false", "einmal unter der letzten Zeile; nicht zusammen mit jeZeile"},
    {"bewegung", Wert::Wort, kOhneBaustein, 0, 0, "wischen", "Auftritt"},
    {"richtung", Wert::Wort, kOhneBaustein, 0, 0, "links", "von wo"},
    {"verzoegerung", Wert::Zahl, kOhneBaustein, 0, kVorlageBewegungMax, "0", "Beginn in ms; Schrift erst, wenn ihre Fläche steht"},
    {"dauer", Wert::Zahl, kOhneBaustein, 0, kVorlageBewegungMax, "350", "ms"},
    {"keyframes", Wert::Stuetzpunkte, kOhneBaustein, 0, 0, "", "nur bei bewegung frei: Liste aus ms (0–10000), dx, dy, deckkraft (0–1), aufgedeckt (0–1), kurve"},
};

const Schluessel kLayout[] = {
    {"zeileDx", Wert::Zahl, kAlle, -1920, 1920, "0", "Versatz von Zeile zu Zeile nach rechts"},
    {"zeileDy", Wert::Zahl, kAlle, -1080, 1080, "90", "Versatz von Zeile zu Zeile nach unten"},
    {"umbruchNach", Wert::Ganzzahl, kAlle, 0, 100, "0", "nach so vielen Zeilen neue Spalte oder Reihe; 0 = nie"},
    {"umbruchDx", Wert::Zahl, kAlle, -1920, 1920, "0", "Versatz der neuen Spalte oder Reihe"},
    {"umbruchDy", Wert::Zahl, kAlle, -1080, 1080, "0", "Versatz der neuen Spalte oder Reihe"},
    {"zeilentakt", Wert::Zahl, kAlle, 0, kVorlageZeilentaktMax, "80", "Abstand der Auftritte je Zeile in ms"},
    {"zeilenVonHinten", Wert::JaNein, kAlle, 0, 0, "false", "die letzte Zeile tritt zuerst auf"},
};

const Schluessel kStil[] = {
    {"balkenVon", Wert::Festfarbe, kAlle, 0, 0, "#122856", "Balken links; daraus auch @dunkel, @zeileHell"},
    {"balkenBis", Wert::Festfarbe, kAlle, 0, 0, "#2454a0", "Balken rechts (Verlauf); daraus auch @hervor, @blass"},
    {"akzent", Wert::Festfarbe, kAlle, 0, 0, "#e8b020", "Linien und Oberzeile, zugleich das Feld von Platz 1 (ab Werk Gold)"},
    {"text", Wert::Festfarbe, kAlle, 0, 0, "#ffffff", "Schrift auf dem Balken"},
    {"silber", Wert::Festfarbe, kAlle, 0, 0, "#c8ced6", "Feld von Platz 2"},
    {"bronze", Wert::Festfarbe, kAlle, 0, 0, "#cd8950", "Feld von Platz 3"},
    {"schrift", Wert::Schrift, kAlle, 0, 0, "", "leer = Inter, mitgeliefert"},
    {"logo", Wert::Bild, kAlle, 0, 0, "", "Kennung eines Bilds der Vorlage; leer = Logo aus dem Steuerfenster. Ein neues Logo wählt der Anwender"},
    {"logoplatte", Wert::Festfarbe, kAlle, 0, 0, "#ffffff", "Platte unter dem Logo; #00000000 = keine"},
};

const QStringList &stilfarben()
{
    static const QStringList f = {QStringLiteral("balkenVon"), QStringLiteral("balkenBis"), QStringLiteral("akzent"), QStringLiteral("text"),
                                  QStringLiteral("dunkel"),    QStringLiteral("zeileHell"), QStringLiteral("hervor"), QStringLiteral("blass"),
                                  QStringLiteral("logoplatte"), QStringLiteral("platz"),    QStringLiteral("platztext")};
    return f;
}

QStringList worte(const QString &schluessel)
{
    if (schluessel == QLatin1String("verlauf"))
        return {QStringLiteral("waagrecht"), QStringLiteral("senkrecht")};
    return vorlagenwoerter(schluessel);
}

bool nummeriert(const QString &n, QLatin1String stamm)
{
    static const QRegularExpression zahl(QStringLiteral("^[1-9][0-9]?$"));
    return n.startsWith(stamm) && zahl.match(n.mid(stamm.size())).hasMatch();
}

bool istZeilenplatzhalter(const QString &n)
{
    static const QStringList z = [] {
        QStringList alle, fest;
        for (const Platzhalter &p : vorlagenPlatzhalter(false))
            fest << p.name;
        for (const Platzhalter &p : vorlagenPlatzhalter(true))
            if (!fest.contains(p.name))
                alle << p.name;
        return alle;
    }();
    return z.contains(n) || nummeriert(n, QLatin1String("wert"));
}

const QStringList &bedingungszusatz()
{
    static const QStringList z = {QStringLiteral("flagge"), QStringLiteral("flaggen"), QStringLiteral("plaetze"), QStringLiteral("logo"), QStringLiteral("hervor"), QStringLiteral("gerade")};
    return z;
}

bool istPlatzhalter(const QString &n)
{
    static const QStringList fest = [] {
        QStringList l;
        for (const Platzhalter &p : vorlagenPlatzhalter(false))
            l << p.name;
        return l;
    }();
    return fest.contains(n) || istZeilenplatzhalter(n) || nummeriert(n, QLatin1String("spalte"));
}

QStringList platzhalterIn(const QString &text)
{
    static const QRegularExpression klammer(QStringLiteral("\\{([^{}]*)\\}"));
    QStringList l;
    for (auto it = klammer.globalMatch(text); it.hasNext();)
        l << it.next().captured(1).trimmed();
    return l;
}

QString kurz(const QJsonValue &w)
{
    return w.isString() ? QLatin1Char('"') + w.toString().left(40) + QLatin1Char('"') : w.toVariant().toString().left(40);
}

bool festeFarbe(const QString &t)
{
    static const QRegularExpression hex(QStringLiteral("^#([0-9a-fA-F]{6}|[0-9a-fA-F]{8})$"));
    return hex.match(t).hasMatch();
}

QString zahlfehler(const Schluessel &s, const QJsonValue &w, bool ganz)
{
    if (!w.isDouble() || !std::isfinite(w.toDouble()))
        return QStringLiteral("eine Zahl erwartet");
    if (w.toDouble() < s.von || w.toDouble() > s.bis)
        return QStringLiteral("erlaubt sind %1 bis %2").arg(s.von).arg(s.bis);
    return ganz && std::floor(w.toDouble()) != w.toDouble() ? QStringLiteral("eine ganze Zahl erwartet") : QString();
}

QString textfehler(const Schluessel &s, const QJsonValue &w)
{
    if (!w.isString())
        return QStringLiteral("ein Text erwartet");
    const QString t = w.toString();
    if (t.size() > s.bis)
        return QStringLiteral("höchstens %1 Zeichen").arg(s.bis);
    for (const QChar c : t)
        if (!c.isPrint())
            return QStringLiteral("Zeilenumbrüche und Steuerzeichen sind nicht erlaubt");
    if (QLatin1String(s.name) != QLatin1String("text"))
        return {};
    if (t.count(QLatin1Char('{')) != t.count(QLatin1Char('}')))
        return QStringLiteral("eine geschweifte Klammer ist offen");
    for (const QString &n : platzhalterIn(t))
        if (!istPlatzhalter(n))
            return QStringLiteral("unbekannter Platzhalter {%1}; video_format nennt die bekannten").arg(n.left(40));
    return {};
}

QString farbfehler(const QJsonValue &w)
{
    const QString t = w.toString();
    if (w.isString() && t.startsWith(QLatin1Char('@')))
        return stilfarben().contains(t.mid(1)) ? QString() : QStringLiteral("unbekannte Stilfarbe; erlaubt: @%1").arg(stilfarben().join(QStringLiteral(", @")));
    return w.isString() && festeFarbe(t) ? QString() : QStringLiteral("#rrggbb, #aarrggbb oder eine Stilfarbe wie @akzent erwartet");
}

QString bedingungsfehler(const QJsonValue &w)
{
    if (!w.isString())
        return QStringLiteral("ein Text erwartet");
    for (const QString &roh : w.toString().split(QLatin1Char(',')))
        if (!bedingungBekannt(roh))
            return QStringLiteral("unbekannter Name „%1“ (Platzhalter ohne Klammern oder %2)").arg(roh.trimmed().left(40), bedingungszusatz().join(QStringLiteral(", ")));
    return {};
}

QString bildfehler(const Schluessel &s, const QJsonValue &w, const Formatkontext &k)
{
    if (w.isString() && ((QLatin1String(s.name) == QLatin1String("logo") && w.toString().isEmpty()) || k.bilder.contains(w.toString())))
        return {};
    return k.bilder.isEmpty() ? QStringLiteral("die Vorlage enthält keine Bilder; ein neues fügt nur der Anwender ein")
                              : QStringLiteral("unbekanntes Bild; in der Vorlage: %1").arg(k.bilder.join(QStringLiteral(", ")));
}

QString stuetzpunktfehler(qsizetype i, const QJsonObject &o)
{
    static const QMap<QString, std::pair<double, double>> felder = {
        {QStringLiteral("ms"), {0, kVorlageStuetzpunktMax}}, {QStringLiteral("dx"), {-3840, 3840}}, {QStringLiteral("dy"), {-2160, 2160}},
        {QStringLiteral("deckkraft"), {0, 1}},               {QStringLiteral("aufgedeckt"), {0, 1}}};
    if (!o.contains(QLatin1String("ms")))
        return QStringLiteral("Stützpunkt %1: ms fehlt").arg(i);
    for (auto it = o.constBegin(); it != o.constEnd(); ++it) {
        if (it.key() == QLatin1String("kurve")) {
            if (!worte(it.key()).contains(it.value().toString()))
                return QStringLiteral("Stützpunkt %1, kurve: erlaubt: %2").arg(i).arg(worte(it.key()).join(QStringLiteral(", ")));
        } else if (const auto f = felder.constFind(it.key()); f == felder.constEnd()) {
            return QStringLiteral("Stützpunkt %1: unbekannter Schlüssel „%2“").arg(i).arg(it.key().left(40));
        } else if (!it.value().isDouble() || it.value().toDouble() < f->first || it.value().toDouble() > f->second) {
            return QStringLiteral("Stützpunkt %1, %2: erlaubt sind %3 bis %4").arg(i).arg(it.key()).arg(f->first).arg(f->second);
        }
    }
    return {};
}

QString stuetzpunktefehler(const QJsonValue &w)
{
    const QJsonArray a = w.toArray();
    if (!w.isArray() || a.size() > 20)
        return QStringLiteral("eine Liste mit höchstens 20 Stützpunkten erwartet");
    for (qsizetype i = 0; i < a.size(); ++i) {
        if (const QString grund = stuetzpunktfehler(i, a.at(i).toObject()); !grund.isEmpty())
            return grund;
    }
    return {};
}

QString wertfehler(const Schluessel &s, const QJsonValue &w, const Formatkontext &k)
{
    switch (s.wert) {
    case Wert::Zahl: return zahlfehler(s, w, false);
    case Wert::Ganzzahl: return zahlfehler(s, w, true);
    case Wert::JaNein: return w.isBool() ? QString() : QStringLiteral("true oder false erwartet");
    case Wert::Text: return textfehler(s, w);
    case Wert::Wort: {
        const QStringList erlaubt = worte(QLatin1String(s.name));
        return w.isString() && erlaubt.contains(w.toString()) ? QString() : QStringLiteral("erlaubt: %1").arg(erlaubt.join(QStringLiteral(", ")));
    }
    case Wert::Festfarbe:
        return w.isString() && festeFarbe(w.toString()) ? QString() : QStringLiteral("eine Farbe als #rrggbb erwartet");
    case Wert::Farbe: return farbfehler(w);
    case Wert::Bedingung: return bedingungsfehler(w);
    case Wert::Bild: return bildfehler(s, w, k);
    case Wert::Schrift:
        return w.isString() && (w.toString().isEmpty() || k.schriften.contains(w.toString(), Qt::CaseInsensitive))
            ? QString()
            : QStringLiteral("nur Schriften, die auf jedem Rechner da sind: leer oder %1").arg(k.schriften.join(QStringLiteral(", ")));
    case Wert::Stuetzpunkte: return stuetzpunktefehler(w);
    }
    return {};
}

template <std::size_t N>
QStringList pruefe(const Schluessel (&tabelle)[N], const QJsonObject &felder, int art, const Formatkontext &k, const QString &pfad)
{
    QStringList f;
    for (auto it = felder.constBegin(); it != felder.constEnd(); ++it) {
        const auto s = std::find_if(std::begin(tabelle), std::end(tabelle), [&](const Schluessel &x) { return it.key() == QLatin1String(x.name); });
        const QString ort = pfad + QLatin1Char('.') + it.key().left(40);
        if (s == std::end(tabelle)) {
            QStringList namen;
            for (const Schluessel &x : tabelle)
                if (x.arten & art)
                    namen << QLatin1String(x.name);
            f << QStringLiteral("%1: unbekannter Schlüssel. Bekannt: %2.").arg(ort, namen.join(QStringLiteral(", ")));
        } else if (!(s->arten & art)) {
            f << QStringLiteral("%1: gibt es bei dieser Elementart nicht.").arg(ort);
        } else if (it.value().isNull()) {
            continue; // zurück auf die Vorgabe
        } else if (const QString grund = wertfehler(*s, it.value(), k); !grund.isEmpty()) {
            f << QStringLiteral("%1 = %2: %3.").arg(ort, kurz(it.value()), grund);
        }
    }
    return f;
}

template <std::size_t N>
QJsonObject beschreibe(const Schluessel (&tabelle)[N], bool mitArten)
{
    QJsonObject o;
    for (const Schluessel &s : tabelle) {
        QStringList t;
        switch (s.wert) {
        case Wert::Zahl: t << QStringLiteral("Zahl %1 bis %2").arg(s.von).arg(s.bis); break;
        case Wert::Ganzzahl: t << QStringLiteral("ganze Zahl %1 bis %2").arg(s.von).arg(s.bis); break;
        case Wert::JaNein: t << QStringLiteral("true oder false"); break;
        case Wert::Text: t << QStringLiteral("Text bis %1 Zeichen").arg(s.bis); break;
        case Wert::Wort: t << worte(QLatin1String(s.name)).join(QStringLiteral(" | ")); break;
        case Wert::Farbe: t << QStringLiteral("#rrggbb, #aarrggbb oder @Stilfarbe"); break;
        case Wert::Festfarbe: t << QStringLiteral("#rrggbb"); break;
        case Wert::Bedingung:
        case Wert::Bild:
        case Wert::Schrift:
        case Wert::Stuetzpunkte: break;
        }
        if (mitArten && s.arten != kAlle && s.arten != kOhneBaustein) {
            QStringList a;
            for (int i = 0; i < 6; ++i)
                if (s.arten & (1 << i))
                    a << vorlagenwoerter(QStringLiteral("art")).at(i);
            t << QStringLiteral("nur ") + a.join(QStringLiteral(" und "));
        }
        if (*s.vorgabe)
            t << QStringLiteral("Vorgabe ") + QString::fromUtf8(s.vorgabe);
        if (*s.zweck)
            t << QString::fromUtf8(s.zweck);
        o[QLatin1String(s.name)] = t.join(QStringLiteral("; "));
    }
    return o;
}

} // namespace

bool platzhalterBekannt(const QString &n) { return istPlatzhalter(n); }

bool bedingungBekannt(const QString &t)
{
    const QStringList namen = t.split(QLatin1Char(','));
    return std::all_of(namen.begin(), namen.end(), [](const QString &roh) {
        QString n = roh.trimmed();
        if (n.startsWith(QLatin1Char('!')))
            n.remove(0, 1);
        return bedingungszusatz().contains(n) || istPlatzhalter(n);
    });
}

Formatkontext formatkontext(const Videovorlage &v, Videobild b)
{
    Formatkontext k;
    k.einblendung = b;
    for (const Vorlagenbild &x : v.bilder)
        k.bilder << x.kennung;
    k.schriften << QStringLiteral("Inter");
    // Was die Vorlage schon benutzt, auch als Marke (assistentschutz.h); andere gibt es vielleicht nicht auf jedem Rechner.
    k.schriften << v.stil.schrift;
    for (const Vorlagenlayout &l : v.layouts)
        for (const Vorlagenelement &e : l.elemente)
            k.schriften << e.schrift;
    k.schriften.removeAll(QString());
    k.schriften.removeDuplicates();
    return k;
}

QStringList stilfehler(const QJsonObject &felder, const Formatkontext &k, const QString &pfad) { return pruefe(kStil, felder, kAlle, k, pfad); }

QStringList layoutfehler(const QJsonObject &felder, const QString &pfad) { return pruefe(kLayout, felder, kAlle, {}, pfad); }

QStringList elementfehler(const QJsonObject &felder, Elementart art, const Formatkontext &k, const QString &pfad)
{
    return pruefe(kElement, felder, bit(art), k, pfad);
}

QStringList zusammenhangsfehler(const Vorlagenelement &e, const Formatkontext &k, const QString &pfad)
{
    QStringList f;
    if (e.art == Elementart::Baustein) {
        if (istRandstueck(k.einblendung))
            f << QStringLiteral("%1: Tafel und Uhr am Rand haben keinen Baustein.").arg(pfad);
        if (std::abs(e.feld.width() * 9 - e.feld.height() * 16) > 16)
            f << QStringLiteral("%1: Der Baustein ist immer 16:9 (b = 16/9 × h).").arg(pfad);
        return f;
    }
    if (e.art == Elementart::Text) {
        if (e.text.trimmed().isEmpty())
            f << QStringLiteral("%1: text fehlt.").arg(pfad);
        if (!e.jeZeile)
            for (const QString &n : platzhalterIn(e.text))
                if (istZeilenplatzhalter(n))
                    f << QStringLiteral("%1: {%2} gibt es nur in einer Zeile, also mit jeZeile: true.").arg(pfad, n);
    }
    if (e.art == Elementart::Bild && e.bild.isEmpty())
        f << QStringLiteral("%1: bild fehlt.").arg(pfad);
    if (e.bedingung != Zeigebedingung::Immer && e.bedingungFeld.trimmed().isEmpty())
        f << QStringLiteral("%1: nur braucht nurFeld.").arg(pfad);
    if (e.bewegung == Bewegungsart::Frei && e.keyframes.isEmpty())
        f << QStringLiteral("%1: bewegung frei braucht keyframes.").arg(pfad);
    if (e.jeZeile && (videoformVon(k.einblendung) == Videoform::Bauchbinde || videoformVon(k.einblendung) == Videoform::Tafel
                      || videoformVon(k.einblendung) == Videoform::Uhr))
        f << QStringLiteral("%1: Diese Einblendung hat keine Zeilen, jeZeile zeigte nichts.").arg(pfad);
    return f;
}

QStringList vorlagenlayoutfehler(const Vorlagenlayout &l, const Formatkontext &k)
{
    QStringList f;
    QJsonObject rahmen = videolayoutNachJson(l);
    rahmen.remove(QStringLiteral("elemente"));
    f << layoutfehler(rahmen, QStringLiteral("layout"));
    if (l.elemente.size() > kElementeHoechstens)
        f << QStringLiteral("layout: höchstens %1 Elemente.").arg(kElementeHoechstens);
    for (qsizetype i = 0; i < l.elemente.size(); ++i) {
        const QString pfad = QStringLiteral("element %1").arg(i);
        QJsonObject o = elementNachJson(l.elemente.at(i));
        o.remove(QStringLiteral("art"));
        f << elementfehler(o, l.elemente.at(i).art, k, pfad) << zusammenhangsfehler(l.elemente.at(i), k, pfad);
    }
    return f;
}

QList<Formatgrenze> elementgrenzen()
{
    QList<Formatgrenze> g;
    for (const Schluessel &s : kElement)
        if (s.wert == Wert::Zahl || s.wert == Wert::Ganzzahl)
            for (const Elementart a : {Elementart::Text, Elementart::Flaeche, Elementart::Bild, Elementart::Flagge, Elementart::Logo})
                if (s.arten & bit(a)) {
                    g << Formatgrenze{QLatin1String(s.name), a, double(s.von), double(s.bis)};
                    break;
                }
    return g;
}

QJsonObject formatbeschreibung()
{
    QJsonObject einblendungen;
    for (const Videobild b : vorlagenEinblendungen())
        einblendungen[videobildKennung(b)] = einblendungsname(b);
    return {
        {"raster", "1920 × 1080, Ursprung oben links; Elemente werden in Listenreihenfolge von hinten nach vorn gezeichnet"},
        {"sicherheitsrand", "Text, Flagge und Logo zwischen x 96 und 1824, y 54 und 1026; außerhalb schneiden manche Bildschirme ab"},
        {"einblendungen", einblendungen},
        {"elementarten", QJsonObject{{"baustein", "die mitgelieferte Einblendung als Ganzes, unveränderlich; für eigene Gestaltung die Einblendung zerlegen"},
                                     {"flaeche", "Rechteck"},
                                     {"text", "eine Zeile Text"},
                                     {"bild", "Bild der Vorlage"},
                                     {"flagge", "Flagge des Paars oder der Zeile"},
                                     {"logo", "Logo des Stils oder des Steuerfensters"}}},
        {"stil", beschreibe(kStil, false)},
        {"layout", beschreibe(kLayout, false)},
        {"element", beschreibe(kElement, true)},
        {"stilfarben",
         QJsonObject{{"@balkenVon, @balkenBis, @akzent, @text, @logoplatte", "wie im Stil"},
                     {"@dunkel", "balkenVon, 35 % schwarz"},
                     {"@zeileHell", "zwischen balkenVon und balkenBis (35 %), jede zweite Zeile"},
                     {"@hervor", "balkenBis, 12 % weiß, hervorgehobene Zeile"},
                     {"@blass", "text, 18 % balkenBis, für Nebentexte"},
                     {"@platz", "Feld von Platz oder Nummer: 1 akzent, 2 silber, 3 bronze, weitere balkenBis, Startnummern @dunkel, ohne Platz grau"},
                     {"@platztext", "Schrift darauf: auf akzent @dunkel, auf silber und bronze balkenVon, sonst text"}}},
        {"regeln",
         QJsonArray{"Zuerst nur den Stil ändern: Er färbt alle Einblendungen um, auch die ohne eigenes Layout. Ein eigenes Layout nur, wo Lage oder Größe sich ändern sollen.",
                    "Für ein eigenes Layout die Einblendung mit der Aktion „zerlegen“ in ihre mitgelieferten Elemente zerlegen und diese ändern, nicht neu bauen.",
                    "Farben möglichst als Stilfarbe (@akzent) angeben, dann folgen sie dem Stil.",
                    "akzent ist auch das Gold von Platz 1. Bei Vereinsfarben prüfen, ob Podest, Ergebnis und Siegerehrung noch erkennbar sind. Soll Gold bleiben, akzent golden lassen und die Vereinsfarben über balkenVon, balkenBis und einzelne Elemente setzen.",
                    "Das Logo sitzt ab Werk rechts: in der Bauchbinde am Ende des Balkens (rückt über folgt mit), in Tafeln rechts im Kopf.",
                    "„Name größer“ gilt je Einblendung: Bauchbinden sind tanz, paar, offizielle, siegerehrung, infotext und naechstes; Listen haben wenig Platz für größere Schrift.",
                    "Schrift braucht eine Fläche dahinter; frei stehende Schrift bekommt über eine Key-Farbe farbige Säume."}},
    };
}

QJsonObject einblendungsbeschreibung(Videobild b)
{
    Videoszene s = videoBeispielszene(b);
    if (istRandstueck(b)) {
        Videovorlage v;
        v.layouts.insert(static_cast<int>(b), elementlayout(b));
        s = randszene(mitVorlage(s, std::make_shared<const Videovorlage>(v)), b);
    }
    const char *form = "";
    switch (s.form) {
    case Videoform::Leer: break;
    case Videoform::Bauchbinde: form = "Bauchbinde"; break;
    case Videoform::Tafel: form = "Tafel"; break;
    case Videoform::Liste: form = "Liste"; break;
    case Videoform::Nummern: form = "Nummernraster"; break;
    case Videoform::Uhr: form = "Uhr"; break;
    case Videoform::Podest: form = "Podest"; break;
    case Videoform::Punkte: form = "Punkte"; break;
    }
    QJsonObject platzhalter;
    const auto nimm = [&](const QString &n, const QString &zweck, int zeile) {
        const QString inhalt = fuellePlatzhalter(QLatin1Char('{') + n + QLatin1Char('}'), s, zeile);
        platzhalter[QLatin1Char('{') + n + QLatin1Char('}')] =
            inhalt.isEmpty() ? QStringLiteral("(im Beispiel leer) ") + zweck : QStringLiteral("„%1“ – %2").arg(inhalt, zweck);
    };
    for (const Platzhalter &p : vorlagenPlatzhalter(false))
        if (p.name != QLatin1String("spalte1") || !s.spalten.isEmpty())
            nimm(p.name, p.beschreibung, -1);
    const int n = vorlagenzeilen(s);
    if (n > 0)
        for (const Platzhalter &p : vorlagenPlatzhalter(true))
            if (istZeilenplatzhalter(p.name))
                nimm(p.name, p.beschreibung + QStringLiteral("; nur mit jeZeile"), 0);
    if (n > 0)
        platzhalter[QStringLiteral("{nr}")] = QStringLiteral("„1“ – zählt die Zeilen 1, 2, 3 …; das ist nicht die Startnummer und nicht der Platz, die stehen in {links}");
    return {{"einblendung", videobildKennung(b)}, {"name", einblendungsname(b)}, {"form", QLatin1String(form)}, {"zeilen_im_beispiel", n}, {"platzhalter", platzhalter}};
}

} // namespace tz
