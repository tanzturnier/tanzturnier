// Abgleich der abgegebenen Bögen mit den gültigen Wertungen: hält Änderungen am
// Turnierrechner im Protokoll fest und liefert die Daten für den Ausdruck
// (kern/digivergleich.h). Teil von DigiDienst.
#include "digidienst.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/qsatz.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "kern/satz.h"

#include <QJsonArray>

#include <algorithm>

namespace tz {

namespace {

std::vector<int> zahlenAus(const QJsonValue &v)
{
    std::vector<int> r;
    for (const QJsonValue &x : v.toArray())
        r.push_back(x.toInt());
    return r;
}

std::vector<std::vector<int>> tabelleAus(const QJsonValue &v)
{
    std::vector<std::vector<int>> r;
    for (const QJsonValue &x : v.toArray())
        r.push_back(zahlenAus(x));
    return r;
}

DigiAbgabe abgabeVon(const DigiBogen &b)
{
    return {b.rundenIndex, b.wertungsrichterId, b.tanz, b.zeitpunkt, b.uebernommen, b.startnummern, b.taenze, b.werte, b.werte2, b.lifts};
}

// Vollständiger Bogen eines Eintrags „absendung“ oder „korrektur“.
DigiAbgabe abgabeAus(const QJsonObject &o)
{
    const QJsonObject b = o["bogen"].toObject();
    DigiAbgabe a;
    a.runde = o["runde"].toInt();
    a.wertungsrichterId = o["wertungsrichterId"].toInt();
    a.tanz = b["tanz"].toInt(-1);
    a.ms = o["ms"].toInteger();
    a.startnummern = zahlenAus(b["startnummern"]);
    for (const QJsonValue &x : b["taenze"].toArray())
        a.taenze.push_back(x.toString().toStdString());
    a.werte = tabelleAus(b["werte"]);
    a.werte2 = tabelleAus(b["werte2"]);
    a.lifts = tabelleAus(b["lifts"]);
    return a;
}

bool gleicherInhalt(const DigiAbgabe &a, const DigiAbgabe &b)
{
    return a.startnummern == b.startnummern && a.taenze == b.taenze && a.werte == b.werte && a.werte2 == b.werte2 && a.lifts == b.lifts;
}

QJsonObject wertJson(const DigiWert &w)
{
    QJsonObject o{{"wert", w.wert}};
    if (w.wert2 >= 0)
        o["wert2"] = w.wert2;
    if (w.lift)
        o["lift"] = true;
    return o;
}

DigiWert wertAus(const QJsonValue &v) { return {v["wert"].toInt(), v["wert2"].toInt(-1), v["lift"].toBool()}; }

std::vector<DigiZelle> zellenAus(const QJsonObject &o)
{
    std::vector<DigiZelle> l;
    for (const QJsonValue &z : o["aenderungen"].toArray())
        l.push_back({z["tanz"].toInt(), z["startnummer"].toInt(), wertAus(z["alt"]), wertAus(z["neu"])});
    return l;
}

QString wertText(const Runde &r, const DigiWert &w)
{
    if (istAjsRunde(r)) {
        const auto eins = [](int x) { return QString::fromStdString(x < 0 ? satz("leer") : ajsWertText(x)); };
        return w.wert2 >= 0 ? eins(w.wert) + QStringLiteral(" / ") + eins(w.wert2) : eins(w.wert);
    }
    if (istPlatzierungsrunde(r))
        return QString::fromStdString(platzwertText(w.lift ? -1 : w.wert));
    return QString::fromStdString(kreuzText(w.wert > 0)) + (w.lift ? QStringLiteral(", L") : QString());
}

bool istAbgabe(const QString &art)
{
    return art == QLatin1String("absendung") || art == QLatin1String("korrektur") || art == QLatin1String("ajs_absendung")
           || art == QLatin1String("ajs_korrektur");
}

} // namespace

void DigiDienst::leseHandstand()
{
    m_handstand.clear();
    for (const QJsonObject &o : m_protokoll.eintraege()) {
        const QString art = o["art"].toString();
        const Schluessel k{o["turnierId"].toInt(), o["runde"].toInt(), o["wertungsrichterId"].toInt(), o["tanz"].toInt(-1)};
        if (istAbgabe(art))
            m_handstand.erase(k);
        else if (art == QLatin1String("handaenderung"))
            for (const DigiZelle &z : zellenAus(o))
                m_handstand[k][{z.tanz, z.startnummer}] = z.neu;
    }
}

void DigiDienst::pruefeHandaenderungen(const Veranstaltung &v, const QString &wer, bool beimLaden)
{
    for (const auto &[schluessel, b] : m_boegen) {
        if (!b.abgesendet || !b.uebernommen)
            continue;
        const Turnier *t = nullptr;
        for (const Turnier &x : v.turniere)
            if (x.id == b.turnierId)
                t = &x;
        if (!t || b.rundenIndex < 0 || b.rundenIndex >= static_cast<int>(t->runden.size()))
            continue;
        const Runde &r = t->runden[static_cast<std::size_t>(b.rundenIndex)];
        const DigiAbgabe a = abgabeVon(b);
        // Ganz ohne Wertung: Der Bogen ist noch nicht oder nicht mehr übernommen, keine einzelne Änderung.
        if (r.eingabe != Eingabeweg::Digital || !bogenVergleichbar(*t, r, a) || !wertungVorhanden(*t, r, b.wertungsrichterId, b.tanz))
            continue;
        const auto bekannt = m_handstand.find(schluessel);
        std::vector<DigiZelle> jetzt = bogenGegenRunde(*t, r, a), neu;
        // Zurück auf den abgegebenen Wert: steht nicht unter den Unterschieden.
        if (bekannt != m_handstand.end())
            for (const auto &[feld, wert] : bekannt->second) {
                const auto &[tanz, nr] = feld;
                if (std::any_of(jetzt.begin(), jetzt.end(), [&](const DigiZelle &z) { return z.tanz == tanz && z.startnummer == nr; })
                    || std::find(r.startnummern.begin(), r.startnummern.end(), nr) == r.startnummern.end())
                    continue;
                if (const auto w = bogenwert(a, tanz, nr))
                    jetzt.push_back({tanz, nr, *w, *w});
            }
        for (DigiZelle z : jetzt) {
            if (bekannt != m_handstand.end())
                if (const auto f = bekannt->second.find({z.tanz, z.startnummer}); f != bekannt->second.end())
                    z.alt = f->second;
            if (z.alt != z.neu)
                neu.push_back(z);
        }
        if (neu.empty())
            continue;
        QJsonArray aenderungen;
        QStringList text;
        Handstand &stand = m_handstand[schluessel];
        for (const DigiZelle &z : neu) {
            stand[{z.tanz, z.startnummer}] = z.neu;
            aenderungen.append(QJsonObject{{"tanz", z.tanz}, {"startnummer", z.startnummer}, {"alt", wertJson(z.alt)}, {"neu", wertJson(z.neu)}});
            text << QStringLiteral("%1 Nr. %2: %3 → %4")
                        .arg(QString::fromStdString(b.taenze[static_cast<std::size_t>(z.tanz)]))
                        .arg(z.startnummer)
                        .arg(wertText(r, z.alt), wertText(r, z.neu));
        }
        QJsonObject d = rundenDaten(b.turnierId, b.rundenIndex, b.freigabeId);
        d["wertungsrichterId"] = b.wertungsrichterId;
        if (b.tanz >= 0)
            d["tanz"] = b.tanz;
        d["revision"] = b.revision;
        d["wer"] = wer.trimmed();
        d["beimLaden"] = beimLaden;
        d["aenderungen"] = aenderungen;
        protokolliere(QStringLiteral("handaenderung"),
                      (beimLaden ? QSATZ("%1, %2: Beim Öffnen weicht die Wertung vom abgegebenen Bogen ab – %3")
                                       .arg(rundenText(b.turnierId, b.rundenIndex), wrText(b.wertungsrichterId), text.join(QStringLiteral("; ")))
                                 : QSATZ("%1, %2: abgegebene Wertung am Turnierrechner geändert (%3) – %4")
                                       .arg(rundenText(b.turnierId, b.rundenIndex), wrText(b.wertungsrichterId),
                                            wer.trimmed().isEmpty() ? QSATZ("(ohne Namen)") : wer.trimmed(), text.join(QStringLiteral("; ")))),
                      d);
    }
}

DigiVergleichsdaten DigiDienst::vergleichsdaten(int turnierId) const
{
    DigiVergleichsdaten v;
    for (const QJsonObject &o : m_protokoll.eintraege()) {
        if (o["turnierId"].toInt(-1) != turnierId)
            continue;
        const QString art = o["art"].toString();
        const int runde = o["runde"].toInt(), wr = o["wertungsrichterId"].toInt(), tanz = o["tanz"].toInt(-1);
        if (istAbgabe(art)) {
            v.abgaben.push_back(abgabeAus(o));
        } else if (art == QLatin1String("uebernahme")) {
            const auto a = std::find_if(v.abgaben.rbegin(), v.abgaben.rend(), [&](const DigiAbgabe &x) {
                return x.runde == runde && x.wertungsrichterId == wr && x.tanz == tanz;
            });
            if (a != v.abgaben.rend())
                a->uebernommen = o["uebernommen"].toBool();
        } else if (art == QLatin1String("entsperrt") || art == QLatin1String("handaenderung")) {
            const bool hand = art == QLatin1String("handaenderung");
            v.ereignisse.push_back({hand ? DigiEreignis::Art::Handaenderung : DigiEreignis::Art::Entsperrt, runde, wr, tanz, o["ms"].toInteger(),
                                    o["wer"].toString().toStdString(), o["begruendung"].toString().toStdString(), o["beimLaden"].toBool(),
                                    hand ? zellenAus(o) : std::vector<DigiZelle>{}});
        }
    }
    // Der Digi-Zustand ist beim Absenden zuerst gesichert: Fehlt der Eintrag im Protokoll, gilt der Bogen trotzdem.
    for (const auto &[schluessel, b] : m_boegen) {
        if (b.turnierId != turnierId || !b.abgesendet)
            continue;
        const DigiAbgabe a = abgabeVon(b);
        const auto letzte = std::find_if(v.abgaben.rbegin(), v.abgaben.rend(), [&](const DigiAbgabe &x) {
            return x.runde == a.runde && x.wertungsrichterId == a.wertungsrichterId && x.tanz == a.tanz;
        });
        if (letzte == v.abgaben.rend() || !gleicherInhalt(*letzte, a))
            v.abgaben.push_back(a);
    }
    std::stable_sort(v.abgaben.begin(), v.abgaben.end(), [](const DigiAbgabe &x, const DigiAbgabe &y) { return x.ms < y.ms; });
    const DigiProtokollPruefung p = pruefeProtokoll();
    v.protokollOk = p.ok;
    if (!v.abgaben.empty() || !v.ereignisse.empty() || !p.ok)
        v.pruefung = p.text.toStdString();
    return v;
}

} // namespace tz
