// Gemeinsames der Dateien videoszene*.cpp; nur dort einbinden. Was in einer einzigen Datei gebraucht wird, steht
// dort. Texte bleiben unmittelbar in `tz`: Danach ordnet lupdate sie ein.
#pragma once

#include "videoszene.h"

#include "kern/ajs.h"
#include "kern/modell.h"

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>

#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tz {

static inline QString q(const std::string &s)
{
    return QString::fromStdString(s);
}

static inline QString tr(const char *text, const char *wozu = nullptr)
{
    return QCoreApplication::translate("tz", text, wozu);
}

// Index in einen Container prüfen (int gegen size_t ohne Verengung).
template <typename C>
bool gueltig(const C &c, int i)
{
    return i >= 0 && static_cast<std::size_t>(i) < c.size();
}

// --- videoszene_teile.cpp

Videoszene leereSzene(const QString &hinweis);
QString vereinVon(const Starter &s);
QStringList kurzfassungen(const Starter &s);
void setzeHerkunft(Videoszene &s, const Verein &verein, const Turnier &t);
QString nationVon(const QString &flagge);
Videozeile zeileFuer(const Starter *st, const Turnier &t, Videoszene &s);
Videozeile zeileFuer(const Veranstaltung &v, const Turnier &t, int nr, Videoszene &s);
QString partnerText(const Veranstaltung &v, int turnier, int nr);
QString verbinde(const QString &a, const QString &b);
QString zahl(double x);
void ohnePlatzNachUnten(QList<Videozeile> &alle);

// Ausschnitt der Seite `seite` von `n` Einträgen, gleichmäßig verteilt (neun als 5 + 4, nicht 8 + 1);
// setzt `s.seiten`. Anzahl 0 = die Seite gibt es nicht.
struct Ausschnitt {
    int von = 0, anzahl = 0;
};

Ausschnitt ausschnitt(Videoszene &s, int n, int jeSeite, int seite);
bool setzeSeite(Videoszene &s, const QList<Videozeile> &alle, int seite, int zusammen = 0);

// Startnummern als Raster, seitenweise, damit sie lesbar bleiben; false, wenn die Seite nicht existiert.
template <typename C>
bool setzeNummern(Videoszene &s, const C &nummern, int jeSeite, int seite)
{
    s.form = Videoform::Nummern;
    const Ausschnitt a = ausschnitt(s, static_cast<int>(nummern.size()), jeSeite, seite);
    auto it = nummern.begin();
    std::advance(it, a.von);
    for (int i = 0; i < a.anzahl; ++i, ++it)
        s.nummern << QString::number(*it);
    return a.anzahl > 0;
}

QString seitenText(const Videoszene &s, int seite);

// Startnummern mit Namen und Verein, seitenweise; große Felder als Nummernraster.
// false, wenn die Seite nicht existiert.
template <typename C>
bool setzeFeld(Videoszene &s, const Veranstaltung &v, const Turnier &t, const C &nummern, int seite)
{
    if (nummern.size() > static_cast<std::size_t>(kVideoNamenHoechstens))
        return setzeNummern(s, nummern, kVideoNummernJeSeite, seite);
    QList<Videozeile> alle;
    for (int nr : nummern) {
        Videozeile z = zeileFuer(v, t, nr, s);
        z.links = QString::number(nr);
        alle.append(z);
    }
    s.form = Videoform::Liste;
    return setzeSeite(s, alle, seite);
}

bool disqualifiziert(const Runde &r, int nr);
const Turnier &turnierDesPaars(const Veranstaltung &v, const Turnier &t, int nr);
QString lage(const Veranstaltung &v, const Turnier &t, int runde, int nr = 0);
QStringList ajsWerte(const AjsAuswertung &e, const AjsPaarergebnis &p, bool gesamt);
const AjsPaarergebnis *ajsPaar(const AjsAuswertung &e, int nr);
QString umPlaetze(const Turnier &t, int ri);
QString bisherigeFuehrung(const Turnier &t, const Runde &r, int startnummer);
std::vector<std::pair<std::size_t, QString>> offeneWertung(const Veranstaltung &v, const Turnier &t, const Runde &r);
void setzeUntertitel(Videoszene &s, const QString &rolle, const QString &verein);
void setzeLegende(Videoszene &s, const Runde &r);

// Mehr als fünf Tänze: jede Seite zweimal, erst die vordere, dann die hintere
// Hälfte der Tänze, dafür mit ausgeschriebenen Namen und lesbaren Zahlen.
struct Tanzteil {
    std::size_t von = 0, bis = 0;
    bool geteilt = false;
    std::size_t alle = 0; // so viele Tänze stecken in der Summe
    QString text() const { return QCoreApplication::translate("tz", "Tanz %1 bis %2").arg(von + 1).arg(bis); }
};

Tanzteil setzeTanzspalten(Videoszene &s, const std::vector<std::string> &taenze, const Videowahl &w);
void beschrifteSumme(Videoszene &s, const Tanzteil &t);
bool setzeTanzseite(Videoszene &s, QList<Videozeile> alle, const Tanzteil &t, int seite);

// --- videoszene_stand.cpp

Videoszene punkteszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w);
QList<Videozeile> kategorienListe(Videoszene &s, const Veranstaltung &v, const Turnier &t, const Runde &r, const AjsAuswertung &e, int tanz);
Videoszene tanzpunkteszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w);
Videoszene zwischenstandszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w);

// --- videoszene_ergebnis.cpp

std::optional<Videoszene> sichtungsszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w);
Videoszene ergebnisszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w);
Videoszene wertungsszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w);

// --- videoszene_einteilung.cpp

Videoszene tanzszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w);
Videoszene einteilungsszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w);
QString weiterkommenssperre(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w);
Videoszene qualifiziertenszene(const Veranstaltung &v, const Turnier &t, const Runde &r, const Videowahl &w);
Videoszene ausgeschiedenenszene(const Veranstaltung &v, const Turnier &t, const Videowahl &w);

} // namespace tz
