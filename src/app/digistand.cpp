#include "digistand.h"

#include "anzeigenamen.h"
#include "diagnose/verbindungsbefund.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QCoreApplication>
#include <QDateTime>

#include <algorithm>

namespace tz {

namespace {

struct Digitext { // Übersetzungen stehen weiter unter der Seite
    Q_DECLARE_TR_FUNCTIONS(tz::DigiSeite)
};

const Runde *rundeZu(const Turnier &t, int ri)
{
    return ri >= 0 && ri < static_cast<int>(t.runden.size()) ? &t.runden[static_cast<std::size_t>(ri)] : nullptr;
}

} // namespace

Digistand::Digistand(const Veranstaltung &v, const Turnier &t, const QJsonObject &status)
    : m_v(v), m_t(t), m_status(status), m_ri(t.ablauf.runde), m_r(rundeZu(t, m_ri)), m_ajs(m_r && istAjsRunde(*m_r)),
      m_bereit(m_r && t.ablauf.schritt == Ablaufschritt::Wertung && turnierstand(t).zustand == Turnierzustand::Laeuft)
{
    if (m_r)
        m_taenze = effektiveTaenze(t, *m_r);
    m_ids = m_r ? effektiveWertungsrichter(t, *m_r) : t.wertungsrichterIds;
    for (const auto &eintrag : status["freigaben"].toArray()) {
        const QJsonObject o = eintrag.toObject();
        if (o["turnierId"].toInt() == t.id && o["runde"].toInt() == m_ri)
            m_jeTanz.insert(o["tanz"].toInt(-1), o);
    }
    for (int i = 0; m_ajs && i < tanzzahl(); ++i) {
        const bool passt = m_jeTanz.value(i)["passt"].toBool();
        m_freieTaenze += passt;
        if (passt)
            m_letzterFreier = i;
        else if (m_naechster < 0)
            m_naechster = i;
    }
    waehle(-1);
}

void Digistand::waehle(int tanz)
{
    m_tanz = tanz;
    m_aktiv = m_jeTanz.value(tanz);
    m_frei = m_aktiv["passt"].toBool();
    m_geraete = (m_frei ? m_aktiv : m_status)["wertungsrichter"].toArray();
}

QString Digistand::tanzname(int tanz) const
{
    return tanz >= 0 && tanz < tanzzahl() ? anzeigeTanz(m_taenze[static_cast<std::size_t>(tanz)]) : QString();
}

QString Digistand::tanzeintrag(int tanz) const
{
    const QJsonObject f = m_jeTanz.value(tanz);
    return Digitext::tr("%1. %2 – %3").arg(tanz + 1).arg(tanzname(tanz), f.isEmpty() ? Digitext::tr("noch nicht freigegeben")
                                                                         : f["passt"].toBool() ? Digitext::tr("freigegeben")
                                                                                               : Digitext::tr("Runde geändert"));
}

QString Digistand::freigabeknopf() const
{
    return m_naechster < 0 ? Digitext::tr("Alle Tänze freigegeben") : Digitext::tr("Tanz freigeben: %1").arg(tanzname(m_naechster));
}

int Digistand::vorauswahl() const
{
    for (const auto &eintrag : m_geraete) {
        const QJsonObject w = eintrag.toObject();
        const auto it = std::ranges::find(m_ids, w["id"].toInt());
        if (w["verbunden"].toBool() && it != m_ids.end())
            return static_cast<int>(it - m_ids.begin());
    }
    return 0;
}

QJsonObject Digistand::geraet(int id) const
{
    QJsonObject w;
    for (const auto &x : m_geraete)
        if (x.toObject()["id"].toInt() == id)
            w = x.toObject();
    return w;
}

QString Digistand::akkutext(const QJsonObject &w) const
{
    if (!w["akku"].isDouble())
        return w["angemeldet"].toBool() ? Digitext::tr("unbekannt") : Digitext::tr("–");
    const int akku = w["akku"].toInt();
    if (akkuFastLeer(akku, w["laedt"].toBool()))
        return Digitext::tr("⚠ %1 % – bald leer").arg(akku);
    return w["laedt"].toBool() ? Digitext::tr("%1 %, lädt").arg(akku) : Digitext::tr("%1 %").arg(akku);
}

// Absolute Wertung: offene Werte des gewählten Tanzes statt fertiger Tänze.
QString Digistand::taenzetext(const QJsonObject &w) const
{
    if (!m_frei)
        return Digitext::tr("–");
    if (m_ajs)
        return w["fertig"].toBool() ? Digitext::tr("vollständig") : Digitext::tr("%1 offen").arg(w["fehlend"].toInt());
    return Digitext::tr("%1 / %2").arg(w["fertig"].toInt()).arg(w["taenze"].toInt());
}

QString Digistand::bogenstandtext(const Digizeile &z, bool warnungBestaetigt) const
{
    if (z.erfasst)
        return warnungBestaetigt ? Digitext::tr("Abweichung bestätigt") : Digitext::tr("Erfasst");
    if (z.bogen && !z.bogen->abgesendet)
        return Digitext::tr("Entwurf");
    return m_ajs && z.bogen ? Digitext::tr("Abgesendet") : Digitext::tr("Offen");
}

Digizeile Digistand::zeile(int id, const Bogensuche &bogen) const
{
    const QJsonObject w = geraet(id);
    const bool online = w["verbunden"].toBool(), angemeldet = w["angemeldet"].toBool();
    Digizeile z;
    z.id = id;
    z.ausgefallen = m_ajs && ajsAusgefallen(m_r->ajs, id);
    const Wertungsrichter *wr = findeWertungsrichter(m_v, id);
    const QString name = w.isEmpty() && wr ? QString::fromStdString(wr->kennung + "  " + wr->name) : w["kennung"].toString() + "  " + w["name"].toString();
    z.name = z.ausgefallen ? Digitext::tr("%1 (ausgefallen)").arg(name) : name;
    z.verbindung = online ? Digitext::tr("● Verbunden") : angemeldet ? Digitext::tr("● Getrennt") : Digitext::tr("Nicht angemeldet");
    z.verbindungston = online ? Digiton::Gut : angemeldet ? Digiton::Schlecht : Digiton::Neutral;
    // Fast leer: Text und Farbe, damit rechtzeitig getauscht oder geladen wird (DTV-Zertifizierung 2014, 4.2).
    z.akku = akkutext(w);
    z.akkuton = w["akku"].isDouble() && akkuFastLeer(w["akku"].toInt(), w["laedt"].toBool()) ? Digiton::Schlecht : Digiton::Neutral;
    if (z.ausgefallen)
        return z;
    z.kontakt = angemeldet ? Digitext::tr("vor %1 s").arg(w["sekundenSeitKontakt"].toInt()) : Digitext::tr("–");
    z.taenze = taenzetext(w);
    const DigiBogen *b = bogen(id, m_tanz);
    if (m_r && b && b->startnummern == m_r->startnummern && b->taenze == m_taenze)
        z.bogen = b;
    b = z.bogen;
    // AJS kennt keinen Zettel je Runde: erfasst ist der Tanz, wenn sein Bogen übernommen wurde.
    z.erfasst = m_ajs ? b && b->abgesendet && b->uebernommen : m_r && zettelzustand(m_t, *m_r, id) != Zettelzustand::Offen;
    z.bogenstand = bogenstandtext(z, w["warnungBestaetigt"].toBool());
    z.abgesendet = w["abgesendet"].toBool();
    return z;
}

QString Digistand::zelle(const DigiBogen &b, int paar, int spalte) const
{
    const auto p = static_cast<std::size_t>(paar);
    if (m_ajs) { // Hundertstel, -1 = offen
        const auto &reihen = spalte == 0 ? b.werte : b.werte2;
        const std::size_t k = spalte == 0 ? 0 : static_cast<std::size_t>(spalte - 1);
        const int wert = k < reihen.size() && p < reihen[k].size() ? reihen[k][p] : -1;
        return wert < 0 ? QString() : QString::fromStdString(ajsWertText(wert, m_r->ajs.regeln));
    }
    const int wert = b.werte[static_cast<std::size_t>(spalte)][p];
    return !wert ? QString() : istPlatzierungsrunde(*m_r) ? QString::number(wert) : Digitext::tr("×");
}

Digitabelle Digistand::tabelle(const DigiBogen &b) const
{
    Digitabelle t;
    if (!m_ajs) {
        t.breite = tanzzahl();
        for (const std::string &name : m_taenze)
            t.spalten << QString::fromStdString(name);
    } else {
        // Ein Bogen je Tanz mit einem bis vier Werten je Paar.
        t.breite = static_cast<int>(ajsSpalten(m_r->ajs, m_tanz, std::max(0, ajsGruppeVon(m_r->ajs, b.wertungsrichterId))).size());
        if (ajsMitSkating(m_r->ajs.regeln))
            for (const AjsSpalte &x : ajsSpalten(m_r->ajs, m_tanz))
                t.spalten << QString::fromStdString(x.kuerzel);
        else
            t.spalten = t.breite > 1 ? QStringList{Digitext::tr("Wert 1"), Digitext::tr("Wert 2")} : QStringList{Digitext::tr("Wert")};
    }
    for (std::size_t z = 0; z < b.startnummern.size(); ++z) {
        t.paare << QString::number(b.startnummern[z]);
        QStringList l;
        for (int sp = 0; sp < t.breite; ++sp)
            l << zelle(b, static_cast<int>(z), sp);
        t.zellen << l;
    }
    return t;
}

// Je Tanz eine Freigabe: der erste öffnet sich von selbst, der Knopf gibt den nächsten frei, solange einer fehlt.
Digihinweis Digistand::tanzhinweis(int erfasst) const
{
    Digihinweis h{Digitext::tr("%1 von %2 Tänzen freigegeben").arg(m_freieTaenze).arg(tanzzahl()), m_naechster >= 0};
    if (m_frei)
        h.text += Digitext::tr(" · %1: %2 von %3 Bögen erfasst")
                      .arg(tanzname(m_tanz)).arg(erfasst)
                      .arg(std::count_if(m_ids.begin(), m_ids.end(), [&](int id) { return !ajsAusgefallen(m_r->ajs, id); }));
    else if (!m_aktiv.isEmpty())
        h.text += Digitext::tr(" · Runde geändert – Tanz erneut freigeben");
    return h;
}

Digihinweis Digistand::hinweis(bool serverLaeuft, bool pinsFrei, int erfasst, const std::function<QString()> &hindernis) const
{
    const Turnierzustand zustand = turnierstand(m_t).zustand;
    if (!serverLaeuft)
        return {Digitext::tr("Webserver nicht gestartet.")};
    if (zustand == Turnierzustand::Abgeschlossen)
        return {Digitext::tr("Turnier abgeschlossen. Keine Freigabe möglich.")};
    if (zustand == Turnierzustand::Ausgefallen)
        return {Digitext::tr("Turnier ausgefallen. Keine Freigabe möglich.")};
    if (!m_bereit)
        return {pinsFrei ? Digitext::tr("PINs freigegeben. Die Runde öffnet sich auf den Digis, sobald sie bei „Wertungen erfassen“ steht.")
                         : Digitext::tr("PINs nicht freigegeben.")};
    if (m_r->eingabeart == Eingabeart::Kreuzsumme)
        return {Digitext::tr("Für Digis in der Rundenermittlung Einzelkreuze auswählen.")};
    if (!pinsFrei)
        return {Digitext::tr("PINs nicht freigegeben. Mit der Freigabe öffnet sich die Runde auf den Digis.")};
    if (m_ajs)
        return tanzhinweis(erfasst);
    const QString grund = m_frei ? QString() : hindernis();
    const QString text = m_frei ? Digitext::tr("Runde offen") : grund.isEmpty() ? Digitext::tr("Runde wird geöffnet …") : kernText(grund);
    return {text + Digitext::tr(" · %1 von %2 Bögen erfasst").arg(erfasst).arg(m_ids.size())};
}

QString digiBogenzeile(const DigiBogen *b)
{
    if (!b)
        return Digitext::tr("\nNoch keine Digi-Eingabe");
    const QString zeit = QDateTime::fromMSecsSinceEpoch(b->zeitpunkt).toString(QStringLiteral("HH:mm:ss"));
    QString text = QStringLiteral("\n") + (b->abgesendet ? Digitext::tr("Digi-Abgabe · %1") : Digitext::tr("Entwurf am Rechner · %1")).arg(zeit);
    if (b->abgesendet && b->wdsfPruefsumme >= 0)
        text += Digitext::tr(" · WDSF-Prüfsumme %1").arg(b->wdsfPruefsumme, 4, 10, QLatin1Char('0'));
    if (b->abgesendet && !b->unterschrift.empty())
        text += Digitext::tr(" · unterschrieben");
    return text;
}

QString digiRestzeit(const std::optional<qint64> &ms)
{
    if (!ms)
        return {};
    const int s = static_cast<int>(std::max<qint64>(0, (*ms + 999) / 1000));
    return QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
}

QStringList digiDruckwerte(const DigiBogen &b, std::size_t zeile, const Runde &r)
{
    const bool ajs = istAjsRunde(r);
    const auto absolut = [&r](int wert) { return wert < 0 ? QString() : QString::fromStdString(ajsWertText(wert, r.ajs.regeln)); };
    QStringList l;
    for (std::size_t s = 0; s < b.werte[zeile].size(); ++s) {
        const int wert = b.werte[zeile][s];
        if (!ajs) {
            l << (wert ? QString::number(wert) : QString());
            continue;
        }
        QString text = absolut(wert);
        for (const auto &weitere : b.werte2)
            if (s < weitere.size() && weitere[s] >= 0)
                text += QStringLiteral(" / ") + absolut(weitere[s]);
        l << text;
    }
    return l;
}

} // namespace tz
