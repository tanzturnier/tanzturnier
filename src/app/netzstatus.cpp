#include "netzstatus.h"

#include <QSet>

#include <algorithm>

namespace tz {

using Modus = Netzbetrieb::Modus;
using Rechnerzeile = Netzbetrieb::Rechnerzeile;

QList<netz::HauptrechnerInfo> weitereHauptrechner(const Netzlage &l)
{
    QList<netz::HauptrechnerInfo> weitere;
    if (!l.nimmtTeil || l.rolle == netz::Rolle::Konflikt)
        return weitere;
    const QString gefolgt = l.gefolgt.value_or(l.modus == Modus::Arbeitsplatz ? l.ziel.hauptrechner : QString());
    if (l.modus == Modus::Arbeitsplatz && gefolgt.isEmpty())
        return weitere; // Adresse von Hand: noch unbekannt, welcher der eigene ist
    for (const netz::HauptrechnerInfo &h : l.imNetz)
        if (h.nimmtAn && h.rechner != l.eigeneKennung && h.rechner != gefolgt)
            weitere.append(h);
    return weitere;
}

QList<netz::HauptrechnerInfo> abgeloesteHauptrechner(const Netzlage &l)
{
    QList<netz::HauptrechnerInfo> alte;
    if (l.modus != Modus::Hauptrechner || !l.nimmtTeil || l.rolle != netz::Rolle::Hauptrechner || !l.automat)
        return alte;
    for (const netz::HauptrechnerInfo &h : l.imNetz)
        if (!h.nimmtAn && h.rechner != l.eigeneKennung && h.amtszeit < l.eigeneAmtszeit)
            alte.append(h);
    return alte;
}

netz::Ampelfarbe ampelVon(const Netzlage &l)
{
    if (l.modus == Modus::Aus)
        return netz::Ampelfarbe::Rot;
    // Es wird weitergearbeitet, aber an zwei Stellen: nicht grün.
    return l.ampel == netz::Ampelfarbe::Gruen && (!weitereHauptrechner(l).isEmpty() || !abgeloesteHauptrechner(l).isEmpty()) ? netz::Ampelfarbe::Gelb
                                                                                                                         : l.ampel;
}

static QString mitAdresse(const netz::HauptrechnerInfo &h) { return QStringLiteral("„%1“ (%2)").arg(h.name, h.adresse); }

static QString namen(const QList<netz::HauptrechnerInfo> &l)
{
    QStringList n;
    for (const netz::HauptrechnerInfo &h : l)
        n << h.name;
    return n.join(QStringLiteral("“, „"));
}

QString abloesungText(const Netzlage &l)
{
    QStringList andere;
    for (const netz::HauptrechnerInfo &h : abgeloesteHauptrechner(l))
        andere << mitAdresse(h);
    if (andere.isEmpty())
        return {};
    return Netzbetrieb::tr("Dieser Rechner hat %1 als Hauptrechner für „%2“ abgelöst, weil die Veranstaltung hier später bereitgestellt wurde. Die Arbeitsplätze "
              "folgen jetzt diesem Rechner.\n\nWurde hier eine ältere Kopie geöffnet, fehlen die neueren Eingaben: Dann hier die Bereitstellung beenden "
              "und am anderen Rechner neu bereitstellen. Ist der Stand hier der richtige, am anderen Rechner die Bereitstellung beenden.")
        .arg(andere.join(QStringLiteral(", ")), l.veranstaltung);
}

static QString statusHauptrechner(const Netzlage &l)
{
    if (l.rolle == netz::Rolle::Konflikt)
        return Netzbetrieb::tr("Hauptrechner · %1 · KONFLIKT: zweiter Hauptrechner").arg(l.veranstaltung);
    if (const auto weitere = weitereHauptrechner(l); !weitere.isEmpty())
        return Netzbetrieb::tr("Hauptrechner · %1 · KONFLIKT: auch „%2“ ist Hauptrechner").arg(l.veranstaltung, namen(weitere));
    if (const auto alte = abgeloesteHauptrechner(l); !alte.isEmpty())
        return Netzbetrieb::tr("Hauptrechner · %1 · ACHTUNG: hat „%2“ abgelöst, Stand prüfen").arg(l.veranstaltung, namen(alte));
    int fremd = 0, fremdKopf = 0;
    for (const netz::Sperre &sp : l.sperren)
        if (sp.inhaber != l.eigeneKennung)
            ++(sp.turnier > 0 ? fremd : fremdKopf);
    const int plaetze = l.arbeitsplaetze ? static_cast<int>(l.arbeitsplaetze->size()) : 0;
    QString t = Netzbetrieb::tr("Hauptrechner · %1 · %n Arbeitsplatz/-plätze", nullptr, plaetze).arg(l.veranstaltung);
    if (fremd > 0)
        t += Netzbetrieb::tr(" · %n Turnier(e) an Arbeitsplätzen in Bearbeitung", nullptr, fremd);
    if (fremdKopf > 0)
        t += Netzbetrieb::tr(" · %n Stammdatenbereich(e) an Arbeitsplätzen in Bearbeitung", nullptr, fremdKopf);
    return t;
}

static QString statusArbeitsplatz(const Netzlage &l)
{
    const QString rest = l.nichtUebertragen > 0 ? Netzbetrieb::tr(" · %n Eingabe(n) nicht übertragen", nullptr, l.nichtUebertragen) : QString();
    if (l.rolle == netz::Rolle::Konflikt)
        return Netzbetrieb::tr("Arbeitsplatz · %1 · KONFLIKT: zwei Hauptrechner").arg(l.veranstaltung) + rest;
    if (ampelVon(l) == netz::Ampelfarbe::Rot)
        return Netzbetrieb::tr("Arbeitsplatz · %1 · warten auf Verbindung …").arg(l.veranstaltung) + rest;
    if (const auto weitere = weitereHauptrechner(l); !weitere.isEmpty())
        return Netzbetrieb::tr("Arbeitsplatz · %1 · Hauptrechner „%2“ · KONFLIKT: auch „%3“ ist Hauptrechner")
                   .arg(l.veranstaltung, l.hauptrechnerName, namen(weitere))
               + rest;
    return Netzbetrieb::tr("Arbeitsplatz · %1 · Hauptrechner „%2“").arg(l.veranstaltung, l.hauptrechnerName) + rest;
}

QString statusText(const Netzlage &l)
{
    switch (l.modus) {
    case Modus::Aus:
        return Netzbetrieb::tr("Netz: aus");
    case Modus::Hauptrechner:
        return statusHauptrechner(l);
    case Modus::Arbeitsplatz:
        return statusArbeitsplatz(l);
    }
    return {};
}

// Das Netzmodul sieht selbst einen Konflikt: Niemand oder nur der andere nimmt Änderungen an.
static QString rollenkonfliktText(const Netzlage &l)
{
    QStringList andere;
    for (const netz::HauptrechnerInfo &h : l.andere)
        andere << mitAdresse(h);
    // Später bereitgestellt gewinnt: Der andere arbeitet weiter, nur dieser Rechner ist überholt.
    if (l.modus == Modus::Hauptrechner && l.hoechsteAmtszeit > l.eigeneAmtszeit)
        return Netzbetrieb::tr("„%1“ wurde inzwischen an einem anderen Rechner bereitgestellt: %2. Dort geht es weiter, dieser Rechner nimmt keine Änderungen mehr an.\n\n"
                  "Hier die Bereitstellung beenden. Soll doch dieser Rechner Hauptrechner sein: dort beenden, dann hier neu bereitstellen.")
            .arg(l.veranstaltung, andere.isEmpty() ? Netzbetrieb::tr("ein weiterer Rechner") : andere.join(QStringLiteral(", ")));
    return Netzbetrieb::tr("Für „%1“ sind zwei Hauptrechner aktiv: %2%3. Solange das so ist, nimmt niemand Änderungen an.\n\n"
              "Auflösen von Hand: an einem der beiden Rechner die Bereitstellung beenden.")
        .arg(l.veranstaltung, andere.isEmpty() ? Netzbetrieb::tr("ein weiterer Rechner") : andere.join(QStringLiteral(", ")),
             l.modus == Modus::Hauptrechner ? Netzbetrieb::tr(" und dieser Rechner") : QString());
}

QString konfliktText(const Netzlage &l)
{
    if (!l.nimmtTeil)
        return {};
    if (l.rolle == netz::Rolle::Konflikt && l.automat)
        return rollenkonfliktText(l);
    if (const QString text = abloesungText(l); !text.isEmpty())
        return text;
    QStringList andere;
    for (const netz::HauptrechnerInfo &h : l.imNetz)
        if (h.rechner != l.eigeneKennung && h.rechner != l.gefolgt.value_or(QString()) && !(l.modus == Modus::Arbeitsplatz && h.rechner == l.ziel.hauptrechner))
            andere << mitAdresse(h);
    if (andere.isEmpty())
        return {};
    return Netzbetrieb::tr("Auch %1 kündigt „%2“ als Hauptrechner an. Vermutlich wurde die "
              "Veranstaltungsdatei kopiert und dort ebenfalls bereitgestellt. Zwei Hauptrechner derselben "
              "Veranstaltung dürfen nicht nebeneinander laufen: an dem Rechner die Bereitstellung beenden, der nicht mehr gebraucht wird.")
        .arg(andere.join(QStringLiteral(", ")), l.veranstaltung);
}

static QString sperrtitel(const Veranstaltung *v, const netz::Sperre &s)
{
    if (s.turnier <= 0) // Kopf-Ausschnitt (2026-12-21)
        return v ? sperrbereichName(*v, s.bereich) : s.bereich;
    if (v)
        for (const Turnier &t : v->turniere)
            if (t.id == s.turnier)
                return QString::fromStdString(t.titel);
    return QStringLiteral("Turnier %1").arg(s.turnier);
}

// Zeilen der Arbeitsplätze am Hauptrechner; ergänzt `ich` um das, was hier selbst bearbeitet wird.
static QList<Rechnerzeile> arbeitsplatzZeilen(const Netzlage &l, const Veranstaltung *v, Rechnerzeile &ich)
{
    QList<Rechnerzeile> zeilen;
    QStringList eigene;
    for (const netz::Sperre &s : l.sperren)
        if (s.inhaber == l.eigeneKennung)
            eigene << sperrtitel(v, s);
    if (!eigene.isEmpty())
        ich.zustand += Netzbetrieb::tr(" · bearbeitet: %1").arg(eigene.join(QStringLiteral(", ")));
    QSet<QString> verbunden;
    for (const Netzlage::Platz &p : *l.arbeitsplaetze) {
        verbunden.insert(p.kennung);
        QStringList h;
        for (const netz::Sperre &s : l.sperren)
            if (s.inhaber == p.kennung)
                h << sperrtitel(v, s) + (s.haengend ? Netzbetrieb::tr(" (hängt)") : QString());
        // Stand je Arbeitsplatz gibt das Netzmodul nicht heraus.
        zeilen.append({p.name, Netzbetrieb::tr("Arbeitsplatz"),
                       h.isEmpty() ? Netzbetrieb::tr("verbunden") : Netzbetrieb::tr("verbunden · bearbeitet: %1").arg(h.join(QStringLiteral(", "))),
                       Netzbetrieb::tr("–"), false, p.programm, !p.programm.isEmpty() && p.programm != l.eigenesProgramm});
    }
    for (const netz::Sperre &s : l.sperren) // Sperre eines getrennten Arbeitsplatzes
        if (s.inhaber != l.eigeneKennung && !verbunden.contains(s.inhaber))
            zeilen.append({s.inhaberName, Netzbetrieb::tr("Arbeitsplatz"),
                           s.turnier > 0 ? Netzbetrieb::tr("nicht verbunden · führt weiter: %1").arg(sperrtitel(v, s))
                                         : Netzbetrieb::tr("nicht verbunden · hält: %1 (verfällt nach %2 s)")
                                               .arg(sperrtitel(v, s))
                                               .arg(l.sperreVerfaelltAbMs / 1000),
                           Netzbetrieb::tr("–"), false});
    return zeilen;
}

QList<Rechnerzeile> rechnerliste(const Netzlage &l, const Veranstaltung *v)
{
    QList<Rechnerzeile> zeilen;
    if (l.modus == Modus::Aus)
        return zeilen;
    const QList<netz::HauptrechnerInfo> weitere = weitereHauptrechner(l);
    const bool konflikt = l.rolle == netz::Rolle::Konflikt || !weitere.isEmpty();
    Rechnerzeile ich{l.eigenerName + Netzbetrieb::tr(" (dieser Rechner)"),
                     l.modus == Modus::Hauptrechner ? Netzbetrieb::tr("Hauptrechner") : Netzbetrieb::tr("Arbeitsplatz"),
                     weitere.isEmpty() ? netz::ampelText(ampelVon(l)) : Netzbetrieb::tr("zweiter Hauptrechner im Netz"), QString::number(l.eigenerStand), konflikt,
                     l.eigenesProgramm, l.modus == Modus::Arbeitsplatz && !l.programmHauptrechner.isEmpty() && l.programmHauptrechner != l.eigenesProgramm};
    if (l.modus == Modus::Hauptrechner && l.arbeitsplaetze)
        zeilen = arbeitsplatzZeilen(l, v, ich);
    zeilen.prepend(ich);
    if (l.modus == Modus::Arbeitsplatz)
        zeilen.append({l.hauptrechnerName.isEmpty() ? l.ziel.adresse : l.hauptrechnerName, Netzbetrieb::tr("Hauptrechner"),
                       l.angemeldet ? Netzbetrieb::tr("verbunden") : Netzbetrieb::tr("nicht verbunden"),
                       l.standHauptrechner ? QString::number(*l.standHauptrechner) : Netzbetrieb::tr("–"), konflikt, l.programmHauptrechner});
    for (const netz::HauptrechnerInfo &h : l.andere)
        zeilen.append({h.name, Netzbetrieb::tr("weiterer Hauptrechner"), h.adresse, QString::number(h.stand), true});
    for (const netz::HauptrechnerInfo &h : weitere)
        if (std::none_of(zeilen.cbegin(), zeilen.cend(), [&](const Rechnerzeile &z) { return z.name == h.name && z.zustand == h.adresse; }))
            zeilen.append({h.name, Netzbetrieb::tr("weiterer Hauptrechner"), h.adresse, QString::number(h.stand), true});
    return zeilen;
}

} // namespace tz
