#include "seitenleistenstand.h"

#include "anzeigenamen.h"
#include "kern/kombiniert.h"
#include "kern/qsatz.h"
#include "kern/uebersicht.h"

#include <QCoreApplication>
#include <QJsonArray>

#include <algorithm>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

const Turnier *turnierAn(const Veranstaltung &v, int i)
{
    return i >= 0 && i < static_cast<int>(v.turniere.size()) ? &v.turniere[static_cast<std::size_t>(i)] : nullptr;
}

// Symbole nach „SF Symbols“; der Rahmen für Windows übersetzt sie. Leer = die Zeile zeigt ein Turnier.
QString seitensymbol(Seitenart art)
{
    switch (art) {
    case Seitenart::Veranstaltung: return QStringLiteral("calendar");
    case Seitenart::Turniere: return QStringLiteral("trophy");
    case Seitenart::Flaechen: return QStringLiteral("square.dashed");
    case Seitenart::Wertungsrichter: return QStringLiteral("checklist");
    case Seitenart::Offizielle: return QStringLiteral("person.badge.key");
    case Seitenart::Panels: return QStringLiteral("rectangle.3.group");
    case Seitenart::Uebersicht: return QStringLiteral("chart.bar");
    case Seitenart::Zeitplan: return QStringLiteral("clock");
    case Seitenart::Video: return QStringLiteral("video");
    case Seitenart::Personalplan: return QStringLiteral("person.badge.clock");
    case Seitenart::Starter: return QStringLiteral("person.2");
    default: return {};
    }
}

struct Zustandsbild {
    QString symbol, zustand;
};

Zustandsbild zustandsbild(const Veranstaltung &v, int turnier)
{
    const Turnier *t = turnierAn(v, turnier);
    switch (t ? zustandImAblauf(v, *t) : Turnierzustand::NichtBegonnen) {
    case Turnierzustand::NichtBegonnen: break;
    case Turnierzustand::Laeuft: return {QStringLiteral("circle.inset.filled"), QStringLiteral("laeuft")};
    case Turnierzustand::Abgeschlossen: return {QStringLiteral("checkmark.circle.fill"), QStringLiteral("erledigt")};
    case Turnierzustand::Ausgefallen: return {QStringLiteral("xmark.circle"), QStringLiteral("ausgefallen")};
    }
    return {QStringLiteral("circle"), QStringLiteral("bereit")};
}

QString zeilenId(const Leistenzeile &z)
{
    return seitensymbol(z.art).isEmpty() ? QStringLiteral("turnier:%1").arg(z.turnier)
                                         : QStringLiteral("seite:%1").arg(static_cast<int>(z.art));
}

QJsonObject eintrag(const QString &id, const QString &titel, const QString &symbol, const QString &zusatz = {}, const QString &hinweis = {},
                    const QString &zustand = {})
{
    return {{QStringLiteral("id"), id},         {QStringLiteral("titel"), titel},     {QStringLiteral("symbol"), symbol},
            {QStringLiteral("zusatz"), zusatz}, {QStringLiteral("hinweis"), hinweis}, {QStringLiteral("zustand"), zustand}};
}

QJsonArray eintraege(const Veranstaltung &v, const QList<Leistenzeile> &zeilen)
{
    QJsonArray l;
    for (const Leistenzeile &z : zeilen) {
        const QString symbol = seitensymbol(z.art);
        const Zustandsbild bild = symbol.isEmpty() ? zustandsbild(v, z.turnier) : Zustandsbild{symbol, {}};
        l.append(eintrag(zeilenId(z), z.titel, bild.symbol, z.zusatz, z.hinweis, bild.zustand));
    }
    return l;
}

QJsonObject abschnitt(const QString &id, const QString &titel, const QJsonArray &eintraege, const QString &symbol = {}, bool klappbar = false,
                      bool offen = true, bool fuss = false)
{
    return {{QStringLiteral("id"), id},
            {QStringLiteral("titel"), titel},
            {QStringLiteral("symbol"), symbol},
            {QStringLiteral("klappbar"), klappbar},
            {QStringLiteral("offen"), offen},
            {QStringLiteral("fuss"), fuss},
            {QStringLiteral("eintraege"), eintraege}};
}

bool immerOffen(const QString &schluessel)
{
    return schluessel == QLatin1String("laeuft") || schluessel == QLatin1String("naechste");
}

QString gewaehlteId(const Leisteninhalt &inhalt)
{
    QString id;
    const auto suche = [&id](const QList<Leistenzeile> &zeilen) {
        for (const Leistenzeile &z : zeilen)
            if (z.gewaehlt)
                id = zeilenId(z);
    };
    for (const Leistengruppe &g : inhalt.gruppen)
        suche(g.zeilen);
    suche(inhalt.schnell);
    suche(inhalt.stammdaten);
    return id;
}

// Filter nur, wenn es etwas zu wählen gibt (mehrere Tage bzw. Flächen).
QJsonArray filterliste(const QList<Leistenfilter> &filter)
{
    QJsonArray l;
    for (const Leistenfilter &f : filter)
        if (f.optionen.size() > 2)
            l.append(QJsonObject{{QStringLiteral("id"), f.id},
                                 {QStringLiteral("titel"), f.titel},
                                 {QStringLiteral("wahl"), f.wahl},
                                 {QStringLiteral("optionen"), QJsonArray::fromStringList(f.optionen)}});
    return l;
}

} // namespace

Turnierzeile turnierzeile(const Veranstaltung &v, int turnier, bool turniertag)
{
    const Turnier &t = v.turniere[static_cast<std::size_t>(turnier)];
    const Turnierstand st = anzeigestand(v, t);
    const Turnier *fuehrend = fuehrendesTurnier(v, t);
    const Checkinstand da = checkinStand(t);
    Turnierzeile z{.zustand = st.zustand, .rechts = anzeigeKurzstand(st.kurz), .hinweis = kernText(standText(st))};
    // Noch nicht begonnen: Startzeit, dazu die Anwesenheit kurz („14:30 · 20/21“).
    if (st.zustand == Turnierzustand::NichtBegonnen) {
        if (!fuehrend)
            z.rechts = da.gesamt > 0 && (turniertag || da.fertig > 0) ? QStringLiteral("%1/%2").arg(da.fertig).arg(da.gesamt) : QString();
        const QString zeit = QString::fromStdString(t.uhrzeit);
        z.rechts = zeit.isEmpty() || z.rechts.isEmpty() ? zeit + z.rechts : zeit + QStringLiteral(" · ") + z.rechts;
    }
    // Die Leiste ist schmal: „fertig“ genügt, was noch offen ist, steht im Tooltip.
    if (st.endeOffen && !fuehrend) {
        z.rechts = z.hinweis;
        z.hinweis += QStringLiteral(" · ") + anzeigeKurzstand(st.kurz);
    }
    if (fuehrend) {
        z.hinweis += QObject::tr(" – tanzt gemeinsam mit „%1“").arg(anzeigeBezeichnung(QString::fromStdString(fuehrend->titel)));
    } else if (st.zustand == Turnierzustand::Laeuft && !t.runden.empty()) {
        z.hinweis += QObject::tr(" – %1 mit %2").arg(anzeigeRunde(v, t, static_cast<int>(t.runden.size()) - 1))
                         .arg(t.runden.back().startnummern.size());
    } else if (st.zustand == Turnierzustand::NichtBegonnen || st.zustand == Turnierzustand::Laeuft) {
        z.hinweis += QObject::tr(" – %1 von %2 anwesend").arg(da.fertig).arg(da.gesamt);
        if (da.fehlen)
            z.hinweis += QObject::tr(", %1 als fehlend vermerkt").arg(da.fehlen);
    }
    return z;
}

bool gruppeOffen(const QString &schluessel, const QHash<QString, bool> &wunsch, bool turniertag, int gruppen, int turniere)
{
    if (const auto w = wunsch.constFind(schluessel); w != wunsch.cend())
        return *w;
    return immerOffen(schluessel) || (!turniertag && (gruppen == 1 || turniere <= 40));
}

QJsonObject seitenleistenstand(const Veranstaltung &v, const Leisteninhalt &inhalt)
{
    QJsonArray abschnitte;
    for (const Leistengruppe &g : inhalt.gruppen)
        if (!g.zeilen.isEmpty())
            abschnitte.append(abschnitt(QStringLiteral("gruppe:") + g.schluessel, g.titel, eintraege(v, g.zeilen),
                                        g.schluessel == QLatin1String("erledigt") ? QStringLiteral("checkmark") : QStringLiteral("calendar"),
                                        !immerOffen(g.schluessel), immerOffen(g.schluessel) || g.offen));
    QJsonArray fenster;
    for (const QString &titel : inhalt.fenster)
        fenster.append(eintrag(QStringLiteral("fenster:%1").arg(fenster.size()), titel, QStringLiteral("macwindow")));
    if (!fenster.isEmpty())
        abschnitte.append(abschnitt(QStringLiteral("fenster"), Texte::tr("Geöffnete Fenster"), fenster));
    // Unten fest: Starter (und Zusatzansichten), darunter die Stammdaten.
    abschnitte.append(abschnitt(QStringLiteral("schnell"), QString(), eintraege(v, inhalt.schnell), QString(), false, true, true));
    abschnitte.append(abschnitt(QStringLiteral("stammdaten"), Texte::tr("Stammdaten"), eintraege(v, inhalt.stammdaten),
                                QStringLiteral("folder"), true, inhalt.stammdatenOffen, true));
    return {{QStringLiteral("titel"), QString::fromStdString(v.titel)},
            {QStringLiteral("auswahl"), gewaehlteId(inhalt)},
            {QStringLiteral("filter"), filterliste(inhalt.filter)},
            {QStringLiteral("abschnitte"), abschnitte}};
}

} // namespace tz
