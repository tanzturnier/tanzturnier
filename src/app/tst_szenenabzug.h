// Alle Felder einer Videoszene als Text, für die Tests mit Solldatei (tst_videoszenen, tst_videobeispiel).
#pragma once

#include "videoszene.h"

#include <utility>
#include <vector>

namespace tz {

inline QString text(const QString &s) { return s; }
inline QString text(const QStringList &l) { return l.join(u'¦'); }
inline QString text(bool b) { return b ? QStringLiteral("ja") : QString(); }
inline QString text(int i) { return i ? QString::number(i) : QString(); }
inline QString text(const QMap<QString, QString> &m)
{
    QStringList l;
    for (auto it = m.begin(); it != m.end(); ++it)
        l << it.key() + u'=' + it.value();
    // Steht in fast jeder Szene: kurz.
    return l.join(u'¦').replace(QStringLiteral("ort=Musterstadt¦ortNation=GER"), QStringLiteral("ORT"))
        .replace(QStringLiteral("veranstaltung=Erfundener Abend"), QStringLiteral("VERANSTALTUNG"));
}

// Nur was nicht leer ist, mit dem Namen des Felds davor.
struct Abzug {
    QStringList teile;
    template <typename T>
    Abzug &feld(const char *name, const T &wert)
    {
        if (const QString s = text(wert); !s.isEmpty())
            teile << QLatin1String(name) + u':' + s;
        return *this;
    }
};

inline QString abzug(const Videozeile &z)
{
    // Ein neues Feld bricht hier den Bau: Es gehört in den Abzug.
    const auto &[links, mitte, rechts, rechtsUnten, rang, flagge, kuerzel, hervor, mitteKurz, nummer, nation, werte] = z;
    Abzug a;
    a.feld("links", links).feld("mitte", mitte).feld("rechts", rechts).feld("rechtsUnten", rechtsUnten).feld("rang", rang);
    a.feld("flagge", flagge).feld("kuerzel", kuerzel).feld("hervor", hervor).feld("mitteKurz", mitteKurz).feld("nummer", nummer);
    a.feld("nation", nation).feld("werte", werte);
    return a.teile.join(QStringLiteral(" | "));
}

inline QStringList abzug(const Videoszene &s)
{
    const auto &[form, kennung, titel, titelKurz, oberzeile, untertitel, untertitelKurz, untertitelOhneLogo, hervorgehoben, flagge, zeilen,
                 ecke1, ecke2, zusatzuhr, spalten, legende, summenspalte, rang, sieger, herkunftHinweis, nummern, danachTitel, danach,
                 kopfImLayout, seiten, hinweis, bild, felder, randfelder, vorlage] = s;
    Abzug a;
    a.feld("form", static_cast<int>(form)).feld("bild", static_cast<int>(bild)).feld("kennung", kennung).feld("titel", titel);
    a.feld("titelKurz", titelKurz).feld("oberzeile", oberzeile).feld("untertitel", untertitel).feld("untertitelKurz", untertitelKurz);
    a.feld("untertitelOhneLogo", untertitelOhneLogo).feld("hervorgehoben", hervorgehoben).feld("flagge", flagge);
    a.feld("ecke1", ecke1).feld("ecke2", ecke2).feld("zusatzuhr", zusatzuhr).feld("spalten", spalten).feld("legende", legende);
    a.feld("summenspalte", summenspalte).feld("rang", rang).feld("sieger", sieger).feld("herkunftHinweis", herkunftHinweis);
    a.feld("nummern", nummern).feld("danachTitel", danachTitel).feld("danach", danach).feld("kopfImLayout", kopfImLayout);
    a.feld("seiten", seiten).feld("hinweis", hinweis).feld("felder", felder).feld("randfelder", randfelder).feld("vorlage", vorlage.p != nullptr);
    for (const Videozeile &z : zeilen)
        a.teile << QStringLiteral("- ") + abzug(z);
    return a.teile;
}

inline const std::vector<std::pair<Videobild, const char *>> kBilder{
    {Videobild::Nichts, "Nichts"}, {Videobild::Tanz, "Tanz"}, {Videobild::Paar, "Paar"}, {Videobild::Offizieller, "Offizieller"},
    {Videobild::Einteilung, "Einteilung"}, {Videobild::Qualifizierte, "Qualifizierte"}, {Videobild::Ausgeschiedene, "Ausgeschiedene"},
    {Videobild::Ergebnis, "Ergebnis"}, {Videobild::Wertung, "Wertung"}, {Videobild::Siegerehrung, "Siegerehrung"}, {Videobild::Pause, "Pause"},
    {Videobild::Infotext, "Infotext"}, {Videobild::Uhr, "Uhr"}, {Videobild::Eroeffnung, "Eroeffnung"}, {Videobild::Wertungsgericht, "Wertungsgericht"},
    {Videobild::Zwischenstand, "Zwischenstand"}, {Videobild::Podest, "Podest"}, {Videobild::Zeitplan, "Zeitplan"},
    {Videobild::AlsNaechstes, "AlsNaechstes"}, {Videobild::KissAndCry, "KissAndCry"}, {Videobild::Tanzpunkte, "Tanzpunkte"}};

} // namespace tz
