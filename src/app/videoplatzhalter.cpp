// Platzhalter der Videovorlagen: ihre Werte aus der Szene und ihre Namen im Editor (videovorlage.h). Ohne Oberfläche.
#include "videovorlage.h"

#include "flaggen.h"
#include "kern/ajs.h"

#include <QCoreApplication>
#include <QDate>
#include <QLocale>
#include <QRegularExpression>
#include <QTime>

#include <algorithm>
#include <functional>
#include <optional>
#include <utility>

namespace tz {

namespace {
QString tr(const char *text) { return QCoreApplication::translate("tz", text); }
} // namespace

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

namespace {

bool zeigtPaar(Videobild b) { return b == Videobild::Paar || b == Videobild::KissAndCry || b == Videobild::Siegerehrung; }

// Haupt- und Unterzeile heißen beim Paar und bei den Offiziellen anders; leer = kein solcher Platzhalter.
QString zeilenname(const QString &name, Videobild b)
{
    const int art = zeigtPaar(b) ? 0 : b == Videobild::Offizieller ? 1 : 2;
    if (name == QLatin1String("titel")) return QStringList{tr("Name"), tr("Name"), tr("Überschrift")}.at(art);
    if (name == QLatin1String("untertitel")) return QStringList{tr("Verein"), tr("Aufgabe"), tr("Unterzeile")}.at(art);
    if (name == QLatin1String("untertitelOhneLand")) return QStringList{tr("Verein ohne Land"), tr("Aufgabe ohne Land"), tr("Unterzeile ohne Land")}.at(art);
    return {};
}

// Klarnamen, die von der Einblendung abhängen; leer = keiner.
QString klarnameJeBild(const QString &name, Videobild b)
{
    if (name == QLatin1String("kennung"))
        return b == Videobild::Siegerehrung ? tr("Platz") : zeigtPaar(b) ? tr("Startnummer") : b == Videobild::AlsNaechstes ? tr("Beginn") : tr("Feld links");
    if (name == QLatin1String("startnummer")) return b == Videobild::Paar || b == Videobild::KissAndCry ? tr("Startnummer (Ziffern)") : tr("Startnummer");
    if (name == QLatin1String("platz")) return b == Videobild::Siegerehrung ? tr("Platz (Kiss and Cry)") : tr("Platz");
    return zeilenname(name, b);
}

// Klarnamen, die immer gleich heißen; leer = keiner.
QString festerKlarname(const QString &name)
{
    static constexpr std::pair<const char *, const char *> namen[] = {
        {"rundeTanz", QT_TRANSLATE_NOOP("tz", "Runde und Tanz")},
        {"oberzeile", QT_TRANSLATE_NOOP("tz", "Zeile darüber")},
        {"hervorgehoben", QT_TRANSLATE_NOOP("tz", "Hervorgehobene Zeile")},
        {"legende", QT_TRANSLATE_NOOP("tz", "Erklärung")},
        {"danachTitel", QT_TRANSLATE_NOOP("tz", "Nächste Gruppe")},
        {"danach", QT_TRANSLATE_NOOP("tz", "Nummern der nächsten Gruppe")},
        {"turnier", QT_TRANSLATE_NOOP("tz", "Turnier")},
        {"runde", QT_TRANSLATE_NOOP("tz", "Runde")},
        {"disziplinRunde", QT_TRANSLATE_NOOP("tz", "Disziplin und Runde")},
        {"disziplinTitel", QT_TRANSLATE_NOOP("tz", "Disziplin und Überschrift")},
        {"tanz", QT_TRANSLATE_NOOP("tz", "Tanz")},
        {"nation", QT_TRANSLATE_NOOP("tz", "Ländercode")},
        {"gesamt", QT_TRANSLATE_NOOP("tz", "Gesamtpunkte")},
        {"abzug", QT_TRANSLATE_NOOP("tz", "Abzug")},
        {"gesamtWort", QT_TRANSLATE_NOOP("tz", "Wort „Gesamt“")},
        {"platzWort", QT_TRANSLATE_NOOP("tz", "Wort „Platz“")},
        {"abzugWort", QT_TRANSLATE_NOOP("tz", "Wort „Abzug“")},
        {"ortNation", QT_TRANSLATE_NOOP("tz", "Land des Orts")},
        {"veranstaltung", QT_TRANSLATE_NOOP("tz", "Veranstaltung")},
        {"ort", QT_TRANSLATE_NOOP("tz", "Ort")},
        {"uhrzeit", QT_TRANSLATE_NOOP("tz", "Uhrzeit")},
        {"datum", QT_TRANSLATE_NOOP("tz", "Datum")},
        {"spalten", QT_TRANSLATE_NOOP("tz", "Alle Spaltenköpfe")},
        {"links", QT_TRANSLATE_NOOP("tz", "Zeile links")},
        {"mitte", QT_TRANSLATE_NOOP("tz", "Zeile Mitte")},
        {"rechts", QT_TRANSLATE_NOOP("tz", "Zeile rechts")},
        {"rechtsUnten", QT_TRANSLATE_NOOP("tz", "Zeile rechts unten")},
        {"platzangabe", QT_TRANSLATE_NOOP("tz", "Platz in Worten")},
        {"kuerzel", QT_TRANSLATE_NOOP("tz", "Nation")},
        {"werte", QT_TRANSLATE_NOOP("tz", "Alle Zahlen")},
        {"nr", QT_TRANSLATE_NOOP("tz", "Laufende Nummer")},
    };
    for (const auto &[kennung, klar] : namen)
        if (name == QLatin1String(kennung))
            return tr(klar);
    return {};
}

// „Spaltenkopf 3“ für spalte3 und die übrigen Platzhalter mit Nummer; leer = keiner.
QString klarnameMitNummer(const QString &name)
{
    static const QRegularExpression nummer(QStringLiteral("^(spalte|wert|komponente|punkte)(\\d{1,2})$"));
    const auto m = nummer.match(name);
    if (!m.hasMatch())
        return {};
    return (m.captured(1) == QLatin1String("wert")         ? tr("Zahl %1")
            : m.captured(1) == QLatin1String("komponente") ? tr("Kategorie %1")
            : m.captured(1) == QLatin1String("punkte")     ? tr("Punkte %1")
                                                           : tr("Spaltenkopf %1"))
        .arg(m.captured(2));
}

} // namespace

QString platzhalterKlarname(const QString &name, Videobild b)
{
    if (const QString klar = klarnameJeBild(name, b); !klar.isEmpty())
        return klar;
    if (const QString klar = festerKlarname(name); !klar.isEmpty())
        return klar;
    const QString klar = klarnameMitNummer(name);
    return klar.isEmpty() ? name : klar;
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

// „wert3“ bei `vorsatz` „wert“: der dritte Eintrag; außerhalb der Liste leer.
QString eintragNach(const QString &name, QLatin1String vorsatz, const QStringList &werte)
{
    return werte.value(name.mid(vorsatz.size()).toInt() - 1);
}

using Wert = std::optional<QString>; // leer = diesen Platzhalter gibt es hier nicht

Wert wertDerSzene(const QString &name, const Videoszene &s)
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
    if (name.startsWith(QLatin1String("spalte"))) return eintragNach(name, QLatin1String("spalte"), s.spalten);
    return {};
}

// Zeilen mit Zahlen tragen „ohne Platz“ statt des Vereins.
QString platzangabe(const Videozeile &z, Videobild b)
{
    if (b == Videobild::Ausgeschiedene)
        return z.rechtsUnten;
    if (z.rang != kOhnePlatz)
        return {};
    return z.rechtsUnten.isEmpty() ? z.rechts : z.rechtsUnten;
}

Wert wertDerListenzeile(const QString &name, const Videoszene &s, const Videozeile &z)
{
    if (name == QLatin1String("links")) return z.links;
    if (name == QLatin1String("mitte")) return z.mitte;
    if (name == QLatin1String("rechts")) return z.rechts;
    if (name == QLatin1String("rechtsUnten")) return z.rechtsUnten;
    if (name == QLatin1String("platzangabe")) return platzangabe(z, s.bild);
    if (name == QLatin1String("kuerzel")) return z.kuerzel;
    if (name == QLatin1String("startnummer")) return z.nummer;
    if (name == QLatin1String("nation")) return z.nation;
    if (name == QLatin1String("platz")) return z.rang != 0 ? z.links : QString();
    if (name == QLatin1String("gesamt")) return !z.werte.isEmpty() && (s.summenspalte || z.werte.size() == 1) ? z.werte.last() : QString();
    if (name == QLatin1String("hervor")) return z.hervor ? QStringLiteral("1") : QString();
    if (name == QLatin1String("werte")) return z.werte.join(QStringLiteral("   "));
    if (name.startsWith(QLatin1String("wert"))) return eintragNach(name, QLatin1String("wert"), z.werte);
    return {};
}

Wert wertDerZeile(const QString &name, const Videoszene &s, int zeile)
{
    if (s.form == Videoform::Nummern) {
        if (name == QLatin1String("links") || name == QLatin1String("mitte"))
            return s.nummern.value(zeile);
    } else if (zeile < s.zeilen.size()) {
        if (const Wert w = wertDerListenzeile(name, s, s.zeilen.at(zeile)))
            return w;
    }
    if (name == QLatin1String("nr"))
        return QString::number(zeile + 1);
    if (name == QLatin1String("gerade")) // nur für Bedingungen: jede zweite Zeile
        return zeile % 2 == 1 ? QStringLiteral("1") : QString();
    return {};
}

// Nur für Bedingungen.
Wert wertDerBedingung(const QString &name, const Videoszene &s, int zeile)
{
    const auto irgendeine = [&s](const auto &f) { return std::any_of(s.zeilen.begin(), s.zeilen.end(), f) ? QStringLiteral("1") : QString(); };
    if (name == QLatin1String("flaggen")) // Irgendeine Zeile hat eine Flagge, die Spalte bleibt dann für alle frei
        return irgendeine([](const Videozeile &z) { return !z.flagge.isEmpty(); });
    if (name == QLatin1String("plaetze")) // Die Liste ist nach Plätzen gereiht, das Feld links trägt also einen Platz
        return irgendeine([](const Videozeile &z) { return z.rang > 0; });
    if (name == QLatin1String("flagge"))
        return zeile >= 0 && zeile < s.zeilen.size() ? s.zeilen.at(zeile).flagge : s.flagge;
    return {};
}

QString platzhalterwert(const QString &name, const Videoszene &s, int zeile)
{
    if (const Wert w = wertDerSzene(name, s))
        return *w;
    if (zeile >= 0)
        if (const Wert w = wertDerZeile(name, s, zeile))
            return *w;
    if (const Wert w = wertDerBedingung(name, s, zeile))
        return *w;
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

} // namespace tz
