#include "videofreigaben.h"

#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/gesamtergebnis.h"
#include "kern/kombiniert.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QLatin1Char>
#include <QStringList>

#include <cstddef>
#include <vector>

namespace tz {

namespace {

QStringList rundenstand(const Turnier &t, const Runde &r)
{
    QStringList aus;
    if (istAjsRunde(r) && istPlatzierungsrunde(r))
        for (const AjsPaarergebnis &p : werteAjsRunde(t, r).paare)
            for (const AjsTanzergebnis &tanz : p.taenze)
                aus << QString::number(tanz.summe) + QLatin1Char('/') + QString::number(tanz.tanzplatz);
    if (erfassungsart(r) != Erfassungsart::Plaetze)
        return aus;
    const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
    for (const std::vector<double> &tanz : e.ergebnis.tanzplaetze)
        for (double platz : tanz)
            aus << QString::number(platz);
    return aus;
}

// Alles, was Ergebnis, Wertung und Siegerehrung an Entscheidungen zeigen, als
// Text zum Vergleichen; leer, solange das Ergebnis nicht steht. Namen gehören
// nicht dazu: Eine Schreibkorrektur braucht keine neue Freigabe.
QString ergebnisstand(const Veranstaltung &v, const Turnier &eigenes)
{
    if (!videoErgebnisSteht(v, eigenes))
        return QString();
    const Turnierendstand stand = endstandDesTurniers(v, eigenes);
    const Turnier &t = *stand.getanzt; // gemeinsam getanzt: Runden und Meldungen des führenden
    QStringList aus;
    for (const Ergebniszeile &z : stand.ergebnis.zeilen) {
        int starter = 0;
        for (const Meldung &m : t.meldungen)
            if (m.startnummer == z.startnummer)
                starter = m.starterId;
        aus << QStringLiteral("%1/%2:%3-%4,%5,%6").arg(z.startnummer).arg(starter).arg(z.platz.von).arg(z.platz.bis)
                   .arg(static_cast<int>(z.status)).arg(z.letzteRunde);
    }
    for (const Runde &r : t.runden)
        aus << rundenstand(t, r);
    return aus.join(QLatin1Char(' '));
}

} // namespace

const Turnier *VideoFreigaben::turnier(int i) const
{
    return i >= 0 && static_cast<std::size_t>(i) < m_v.turniere.size() ? &m_v.turniere[static_cast<std::size_t>(i)] : nullptr;
}

const Runde *VideoFreigaben::runde(const Videowahl &w) const
{
    const Turnier *t = turnier(w.turnier);
    return t && w.runde >= 0 && static_cast<std::size_t>(w.runde) < t->runden.size() ? &t->runden[static_cast<std::size_t>(w.runde)] : nullptr;
}

int VideoFreigaben::schluessel(int i) const
{
    const Turnier *t = turnier(i);
    return t && t->id != 0 ? t->id : -1 - i; // ohne Kennung der Index
}

VideoFreigaben::Stufe VideoFreigaben::stufe(int i) const
{
    const Turnier *t = turnier(i);
    const auto it = m_freigaben.constFind(schluessel(i));
    return t && it != m_freigaben.constEnd() && it->stand == ergebnisstand(m_v, *t) ? it->stufe : Stufe::Gesperrt;
}

void VideoFreigaben::setze(int i, Stufe s)
{
    const Turnier *t = turnier(i);
    const int k = schluessel(i);
    if (s != Stufe::Gesperrt && t && videoErgebnisSteht(m_v, *t)) {
        m_freigaben.insert(k, {ergebnisstand(m_v, *t), s});
        m_erloschen.remove(k);
    } else {
        m_freigaben.remove(k);
    }
}

void VideoFreigaben::siegerGezeigt(int i)
{
    if (stufe(i) == Stufe::Siegerehrung)
        m_freigaben[schluessel(i)].stufe = Stufe::Alles;
}

bool VideoFreigaben::freigegeben(Videobild bild, const Videowahl &wahl, const Videoszene &szene) const
{
    // Nach dem letzten Auftritt zeigt der Zwischenstand die Wertung.
    Videowahl w = wahl;
    w.bild = bild;
    if (videoIstEndstand(m_v, w))
        return freigegeben(Videobild::Wertung, wahl, szene);
    const int k = schluessel(w.turnier);
    if (nurNachrangig(bild, w))
        if (const QString jetzt = listenstand(Videobild::Wertung, w); !jetzt.isEmpty() && m_finale.value(k) == jetzt)
            return true;
    // Die Wertung wird im Saal offen gezeigt und braucht keine Freigabe, erst der Platz.
    if (offenePlaetze(bild, w))
        return szene.form != Videoform::Punkte || szene.zeilen.last().rechts.isEmpty() || platzFrei(w);
    if (bild == Videobild::Zwischenstand) {
        const QString jetzt = listenstand(Videobild::Zwischenstand, w);
        return !jetzt.isEmpty() && m_zwischenstand.value(k) == jetzt;
    }
    // Nach dem letzten Tanz ist die Punktetafel aller Paare das Endergebnis.
    if (nurDieserTanz(bild, w))
        return stufe(w.turnier) == Stufe::Alles || m_taenze.contains(tanzstand(w));
    if (bild == Videobild::Tanzpunkte) {
        const Runde *r = runde(w);
        return !r || w.tanz + 1 < static_cast<int>(effektiveTaenze(*turnier(w.turnier), *r).size()) || stufe(w.turnier) == Stufe::Alles;
    }
    if (!verraetErgebnis(bild))
        return true;
    const Stufe s = stufe(w.turnier);
    return s == Stufe::Alles || (bild == Videobild::Siegerehrung && s == Stufe::Siegerehrung);
}

bool VideoFreigaben::platzFrei(const Videowahl &w) const
{
    const Turnier *t = turnier(w.turnier);
    if (!t)
        return false;
    const int k = schluessel(w.turnier);
    if (videoNachrangig(*t, w.runde))
        if (const QString jetzt = listenstand(Videobild::Wertung, w); !jetzt.isEmpty() && m_finale.value(k) == jetzt)
            return true;
    return stufe(w.turnier) != Stufe::Gesperrt;
}

bool VideoFreigaben::offenePlaetze(Videobild bild, const Videowahl &w) const
{
    const Runde *r = runde(w);
    return bild == Videobild::KissAndCry && r && videoOffenePlaetze(*r);
}

bool VideoFreigaben::nurDieserTanz(Videobild bild, const Videowahl &w) const
{
    const Runde *r = runde(w);
    return bild == Videobild::Tanzpunkte && r && !istAjsRunde(*r);
}

bool VideoFreigaben::nurNachrangig(Videobild bild, const Videowahl &w) const
{
    const Turnier *t = turnier(w.turnier);
    return t && videoNachrangig(*t, w.runde) && (bild == Videobild::Wertung || offenePlaetze(bild, w));
}

QString VideoFreigaben::tanzstand(const Videowahl &w) const
{
    return QStringLiteral("%1/%2/%3 ").arg(schluessel(w.turnier)).arg(w.runde).arg(w.tanz) + listenstand(Videobild::Tanzpunkte, w);
}

QString VideoFreigaben::listenstand(Videobild bild, Videowahl w) const
{
    w.bild = bild;
    w.seite = 0;
    QStringList aus;
    for (int seiten = 1; w.seite < seiten; ++w.seite) {
        const Videoszene s = baueVideoszene(m_v, w);
        seiten = s.seiten;
        for (const Videozeile &z : s.zeilen)
            aus << z.nummer + QLatin1Char('/') + z.links + QLatin1Char(':') + z.werte.join(QLatin1Char(','));
    }
    return aus.join(QLatin1Char(' '));
}

VideoFreigaben::Umfang VideoFreigaben::umfang(Videobild bild, const Videowahl &w) const
{
    return nurDieserTanz(bild, w) ? Umfang::Tanz
        : nurNachrangig(bild, w) ? Umfang::Finale
        : bild == Videobild::Zwischenstand ? Umfang::Zwischenstand
        : bild == Videobild::Siegerehrung || offenePlaetze(bild, w) ? Umfang::Siegerehrung
                                                                    : Umfang::Alles;
}

QString VideoFreigaben::stand(Videobild bild, const Videowahl &w) const
{
    switch (umfang(bild, w)) {
    case Umfang::Tanz: return tanzstand(w);
    case Umfang::Finale: return listenstand(Videobild::Wertung, w);
    case Umfang::Zwischenstand: return listenstand(Videobild::Zwischenstand, w);
    default: break;
    }
    const Turnier *t = turnier(w.turnier);
    return t ? ergebnisstand(m_v, *t) : QString();
}

void VideoFreigaben::gibFrei(Videobild bild, const Videowahl &w)
{
    const int k = schluessel(w.turnier);
    switch (umfang(bild, w)) {
    case Umfang::Tanz: m_taenze.insert(stand(bild, w)); break;
    case Umfang::Finale: m_finale.insert(k, stand(bild, w)); break;
    case Umfang::Zwischenstand: m_zwischenstand.insert(k, stand(bild, w)); break;
    case Umfang::Siegerehrung: setze(w.turnier, Stufe::Siegerehrung); break;
    case Umfang::Alles: setze(w.turnier, Stufe::Alles); break;
    }
}

// Alle Turniere, nicht nur das gewählte: Eine Korrektur hebt die Freigabe auf.
void VideoFreigaben::pruefe(const std::function<QString(const Turnier &)> &hinweis)
{
    QHash<int, Freigabe> gueltig;
    for (std::size_t i = 0; i < m_v.turniere.size(); ++i) {
        const Turnier &t = m_v.turniere[i];
        const int k = schluessel(static_cast<int>(i));
        const auto it = m_freigaben.constFind(k);
        if (it == m_freigaben.constEnd())
            continue;
        if (it->stand == ergebnisstand(m_v, t))
            gueltig.insert(k, it.value());
        else
            m_erloschen.insert(k, hinweis(t));
    }
    m_freigaben = gueltig;
}

} // namespace tz
