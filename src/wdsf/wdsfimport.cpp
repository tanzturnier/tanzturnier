#include "wdsfimport.h"

#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

#include <QHash>

#include <algorithm>

namespace tz {

namespace {

std::string ss(const QString &s) { return s.toStdString(); }

// „JUNIOR II“ → „Junior II“, „UNDER 21“ → „Under 21“: Wörter mit großem
// Anfang, römische Zahlen bleiben groß.
QString wortweise(const QString &gross)
{
    QStringList teile = gross.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (QString &t : teile) {
        static const QStringList roemisch{QStringLiteral("I"), QStringLiteral("II"), QStringLiteral("III"), QStringLiteral("IV"),
                                          QStringLiteral("V"), QStringLiteral("NS")};
        if (!roemisch.contains(t.toUpper()))
            t = t.left(1).toUpper() + t.mid(1).toLower();
        else
            t = t.toUpper();
    }
    return teile.join(QLatin1Char(' '));
}

const std::vector<std::string> kStandard{"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
const std::vector<std::string> kLatein{"Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble", "Jive"};

std::vector<std::string> taenze(const QString &turnierart)
{
    if (turnierart == QLatin1String("Standard"))
        return kStandard;
    if (turnierart == QLatin1String("Latein"))
        return kLatein;
    std::vector<std::string> alle = kStandard;
    alle.insert(alle.end(), kLatein.begin(), kLatein.end());
    return alle;
}

} // namespace

QString wdsfTurnierart(const QString &disziplin)
{
    const QString d = disziplin.simplified().toUpper();
    return d == QLatin1String("STANDARD") ? QStringLiteral("Standard")
           : d == QLatin1String("LATIN") ? QStringLiteral("Latein")
           : d == QLatin1String("TEN DANCE") ? QStringLiteral("Kombination")
                                             : QString();
}

QString wdsfStartgruppe(const QString &altersgruppe)
{
    return wortweise(altersgruppe);
}

QString wdsfTurnierform(const QString &art)
{
    const QString a = art.simplified().toUpper();
    static const QList<std::pair<const char *, const char *>> fest{
        {"OPEN", "WDSF Open"},
        {"INTERNATIONAL OPEN", "WDSF International Open"},
        {"WORLD OPEN", "WDSF World Open"},
        {"WORLD OPEN NS", "WDSF World Open"},
        {"GRAND SLAM", "WDSF Grand Slam"},
        {"SUPER GRAND PRIX", "WDSF Super Grand Prix"},
        {"WORLD CHAMPIONSHIP", "WDSF WM"},
        {"WORLD CUP", "WDSF World Cup"},
        {"INTERNATIONAL INVITATIONAL", "WDSF International Invitational"},
    };
    for (const auto &[wdsf, form] : fest)
        if (a == QLatin1String(wdsf))
            return QString::fromLatin1(form);
    // Kontinente und Regionen stehen vorn: „EUROPE CHAMPIONSHIP“, „ASIA CUP“, „BALK CHAMPIONSHIP“.
    static const QStringList kontinente{QStringLiteral("EUROPE"), QStringLiteral("EUROPEAN"), QStringLiteral("ASIA"),
                                        QStringLiteral("ASIAN"),  QStringLiteral("AFRICA"),   QStringLiteral("AMERICA"),
                                        QStringLiteral("PAN AMERICAN"), QStringLiteral("OCEANIA"), QStringLiteral("CONTINENTAL")};
    const bool kontinent = std::any_of(kontinente.begin(), kontinente.end(), [&](const QString &k) { return a.startsWith(k + QLatin1Char(' ')); });
    if (a.endsWith(QLatin1String(" CHAMPIONSHIP")))
        return kontinent ? QStringLiteral("WDSF KM") : QStringLiteral("WDSF SubKM");
    if (a.endsWith(QLatin1String(" CUP")) && kontinent)
        return QStringLiteral("WDSF Continental Cup");
    // Unbekanntes bleibt erkennbar und gilt über den Anfang „WDSF“ als WDSF-Turnier.
    return a.isEmpty() ? QStringLiteral("WDSF Open") : QStringLiteral("WDSF ") + wortweise(a);
}

bool wdsfWettbewerbUebernehmbar(const WdsfWettbewerb &w, QString *grund)
{
    const auto nein = [&](const QString &g) {
        if (grund)
            *grund = g;
        return false;
    };
    if (wdsfTurnierart(w.disziplin).isEmpty())
        return nein(WdsfVeranstaltungslader::tr("Disziplin „%1“ führt das Programm nicht.").arg(w.disziplin));
    if (w.status.compare(QLatin1String("Canceled"), Qt::CaseInsensitive) == 0)
        return nein(WdsfVeranstaltungslader::tr("Der Wettbewerb ist abgesagt."));
    return true;
}

Veranstaltung veranstaltungAusWdsf(const WdsfVeranstaltungsdaten &daten, const QString &titel, WdsfImportbericht *bericht,
                                   const std::function<QString(const QString &)> &nation)
{
    WdsfImportbericht b;
    Veranstaltung v;
    v.titel = ss(titel.trimmed());
    QDate von = daten.gruppe.von, bis = daten.gruppe.bis;
    for (const auto &w : daten.wettbewerbe) { // die Gruppe nennt nicht immer beide Tage
        if (w.wettbewerb.datum.isValid() && (!von.isValid() || w.wettbewerb.datum < von))
            von = w.wettbewerb.datum;
        if (w.wettbewerb.datum.isValid() && (!bis.isValid() || w.wettbewerb.datum > bis))
            bis = w.wettbewerb.datum;
    }
    v.datumVon = ss(von.toString(Qt::ISODate));
    v.datumBis = ss(bis.toString(Qt::ISODate));
    v.turnierstaette.ort = ss(daten.gruppe.ort);
    // Die WDSF vergibt Startnummern je Wettbewerb; dieselbe Nummer kann in zwei
    // Wettbewerben verschiedene Paare meinen.
    v.startnummernModus = StartnummernModus::JeTurnier;
    belegeRegelwerkVor(v);

    const auto herkunft = [&](const QString &land) {
        const QString k = nation ? nation(land) : QString();
        return Verein{ss(land), {}, ss(k.isEmpty() ? land : k)};
    };

    QHash<int, int> richterNachMin, funktionaerNachMin; // MIN → id
    QHash<QString, int> starterNachSchluessel;
    QList<WdsfWettbewerbsdaten> sortiert = daten.wettbewerbe;
    std::stable_sort(sortiert.begin(), sortiert.end(),
                     [](const auto &a, const auto &b) { return a.wettbewerb.datum < b.wettbewerb.datum; });

    for (const WdsfWettbewerbsdaten &d : sortiert) {
        const WdsfWettbewerb &w = d.wettbewerb;
        QString grund;
        if (!wdsfWettbewerbUebernehmbar(w, &grund)) {
            b.hinweise << WdsfVeranstaltungslader::tr("%1 nicht übernommen: %2").arg(w.name, grund);
            continue;
        }
        Turnier t;
        t.id = naechsteId(v.turniere);
        t.wettbewerbsart = "Einzel";
        t.turnierform = ss(wdsfTurnierform(w.art));
        t.startgruppe = ss(wdsfStartgruppe(w.altersgruppe));
        t.turnierart = ss(wdsfTurnierart(w.disziplin));
        t.taenze = taenze(QString::fromStdString(t.turnierart));
        t.datum = ss(w.datum.toString(Qt::ISODate));
        t.turnierNummer = std::to_string(w.id); // Nummer des Wettbewerbs bei der WDSF
        t.zulassung = "WDSF";
        const QString kurz = QStringLiteral("%1 %2").arg(QString::fromStdString(t.startgruppe), QString::fromStdString(t.turnierart));

        // Offizielle: Wertungsrichter nach Buchstabe, Chairperson als Rolle.
        QList<WdsfOffizieller> richter;
        for (const WdsfOffizieller &o : d.offizielle) {
            const QString aufgabe = o.aufgabe.simplified().toLower();
            if (aufgabe == QLatin1String("adjudicator")) {
                richter << o;
                continue;
            }
            int &id = funktionaerNachMin[o.min ? o.min : -o.id];
            if (!id) {
                Funktionaer f;
                f.id = id = naechsteId(v.funktionaere);
                f.funktion = ss(aufgabe.startsWith(QLatin1String("chair")) ? QStringLiteral("Chairperson") : o.aufgabe);
                f.name = ss(o.name);
                f.verein = herkunft(o.land);
                f.verbandsId = o.min ? std::to_string(o.min) : std::string();
                v.funktionaere.push_back(f);
            }
            if (aufgabe.startsWith(QLatin1String("chair")) && !t.rollen.chairmanId)
                t.rollen.chairmanId = id;
        }
        std::stable_sort(richter.begin(), richter.end(), [](const WdsfOffizieller &a, const WdsfOffizieller &b) {
            return a.kennung.size() != b.kennung.size() ? a.kennung.size() < b.kennung.size() : a.kennung < b.kennung;
        });
        for (const WdsfOffizieller &o : richter) {
            int &id = richterNachMin[o.min ? o.min : -o.id];
            if (!id) {
                Wertungsrichter r;
                r.id = id = naechsteId(v.wertungsrichter);
                r.kennung = ss(o.kennung.toUpper());
                r.name = ss(o.name);
                r.verein = herkunft(o.land);
                r.verbandsId = o.min ? std::to_string(o.min) : std::string();
                v.wertungsrichter.push_back(r);
            } else if (const Wertungsrichter *r = findeWertungsrichter(v, id);
                       r && !o.kennung.isEmpty() && QString::fromStdString(r->kennung) != o.kennung.toUpper()) {
                // Das Programm führt einen Buchstaben je Person für die ganze Veranstaltung.
                b.hinweise << WdsfVeranstaltungslader::tr("%1: %2 hat bei der WDSF den Buchstaben %3, im Programm %4.")
                                  .arg(kurz, o.name, o.kennung.toUpper(), QString::fromStdString(r->kennung));
            }
            t.wertungsrichterIds.push_back(id);
        }

        v.turniere.push_back(std::move(t));
        Turnier &turnier = v.turniere.back();
        // Erst alle mit freier Nummer der WDSF, dann die übrigen: Eine vom Programm
        // vergebene Nummer darf keinem späteren Paar die seine nehmen.
        const auto uebernimm = [&](const WdsfTeilnehmer &p, bool zweiterLauf) {
            // Dasselbe Paar in mehreren Wettbewerben ist ein Starter.
            QString schluessel = p.paarId;
            if (schluessel.isEmpty() && !p.athleten.isEmpty())
                schluessel = QStringLiteral("min-%1-%2").arg(p.athleten.first().min).arg(p.athleten.size() > 1 ? p.athleten.at(1).min : 0);
            if (schluessel.isEmpty())
                schluessel = QStringLiteral("name-") + p.name + QLatin1Char('|') + p.land;
            const int bekannt = starterNachSchluessel.value(schluessel);
            if (bekannt && meldungVon(turnier, bekannt))
                return true; // doppelt in der Liste
            const bool nummerFrei = p.startnummer > 0 && findeMeldung(turnier, p.startnummer) == nullptr;
            if (!zweiterLauf && !nummerFrei)
                return false;
            int &id = starterNachSchluessel[schluessel];
            if (!id) {
                Starter s;
                s.id = id = naechsteId(v.starter);
                s.art = p.art == WdsfTeilnehmerart::Einzel || p.athleten.size() == 1 ? StarterArt::Einzel : StarterArt::Paar;
                const auto person = [](const WdsfAthlet &a) {
                    return Person{ss(a.vorname), ss(a.nachname), {}, a.min ? std::to_string(a.min) : std::string()};
                };
                if (!p.athleten.isEmpty())
                    s.partner = person(p.athleten.first());
                else
                    s.partner.nachname = ss(p.name); // ohne Einzelabruf nur der ganze Name
                if (p.athleten.size() > 1)
                    s.partnerin = person(p.athleten.at(1));
                s.verein = herkunft(p.land);
                s.paarId = ss(p.paarId);
                v.starter.push_back(s);
                ++b.paare;
            }
            Meldung &m = melde(v, turnier, id);
            if (nummerFrei)
                setzeStartnummer(v, turnier, id, p.startnummer);
            else if (p.startnummer > 0)
                b.hinweise << WdsfVeranstaltungslader::tr("%1: Startnummer %2 von %3 ist schon vergeben; das Paar hat die Nummer %4.")
                                  .arg(kurz).arg(p.startnummer).arg(p.name).arg(m.startnummer);
            const QString status = p.status.simplified().toLower();
            if (status == QLatin1String("excused"))
                m.anwesenheit = Anwesenheit::FehltEntschuldigt;
            else if (status == QLatin1String("noshow"))
                m.anwesenheit = Anwesenheit::FehltUnentschuldigt;
            else if (status == QLatin1String("withdrawn"))
                m.status = Meldestatus::Abgemeldet;
            ++b.meldungen;
            return true;
        };
        QList<const WdsfTeilnehmer *> spaeter;
        for (const WdsfTeilnehmer &p : d.teilnehmer) {
            if (p.art == WdsfTeilnehmerart::Team)
                b.hinweise << WdsfVeranstaltungslader::tr("%1: Team „%2“ nicht übernommen.").arg(kurz, p.name);
            else if (!uebernimm(p, false))
                spaeter << &p;
        }
        for (const WdsfTeilnehmer *p : spaeter)
            uebernimm(*p, true);
        ++b.turniere;
    }
    b.wertungsrichter = static_cast<int>(v.wertungsrichter.size());
    normalisiere(v);
    if (bericht)
        *bericht = b;
    return v;
}

// --- Lader ------------------------------------------------------------------

WdsfVeranstaltungslader::WdsfVeranstaltungslader(WdsfClient &client, QObject *eltern) : QObject(eltern), m_client(client) {}

void WdsfVeranstaltungslader::abbrechen()
{
    ++m_lauf;
    m_client.abbrechen();
}

void WdsfVeranstaltungslader::fehler(const WdsfFehler &f)
{
    if (m_gescheitert)
        return;
    m_gescheitert = true;
    ++m_lauf;
    m_client.abbrechen(); // der Rest wäre umsonst
    emit fehlgeschlagen(f.text);
}

void WdsfVeranstaltungslader::ladeWettbewerbe(const WdsfGruppe &gruppe)
{
    const int lauf = ++m_lauf;
    m_gescheitert = false;
    WdsfWettbewerbFilter f;
    f.gruppe = gruppe.id;
    m_client.wettbewerbe(f, [this, lauf](const WdsfErgebnis<QList<WdsfWettbewerb>> &e) {
        if (lauf != m_lauf)
            return;
        if (!e.ok())
            return fehler(e.fehler);
        QList<WdsfWettbewerb> l = e.wert;
        std::stable_sort(l.begin(), l.end(), [](const WdsfWettbewerb &a, const WdsfWettbewerb &b) { return a.datum < b.datum; });
        emit wettbewerbeGeladen(l);
    });
}

void WdsfVeranstaltungslader::schritt()
{
    emit fortschritt(m_gesamt - m_offen, m_gesamt);
    if (m_offen == 0)
        emit datenGeladen(m_daten);
}

void WdsfVeranstaltungslader::ladeDaten(const WdsfGruppe &gruppe, const QList<WdsfWettbewerb> &wettbewerbe)
{
    const int lauf = ++m_lauf;
    m_gescheitert = false;
    m_daten = {};
    m_daten.gruppe = gruppe;
    for (const WdsfWettbewerb &w : wettbewerbe)
        m_daten.wettbewerbe << WdsfWettbewerbsdaten{w, {}, {}};
    // Je Wettbewerb zwei Listen; die Teilnehmer kommen dazu, sobald ihre Zahl feststeht.
    m_offen = m_gesamt = 2 * static_cast<int>(wettbewerbe.size());
    if (m_gesamt == 0) {
        QMetaObject::invokeMethod(this, [this, lauf] {
            if (lauf == m_lauf)
                schritt();
        }, Qt::QueuedConnection);
        return;
    }
    for (qsizetype i = 0; i < wettbewerbe.size(); ++i) {
        const int id = wettbewerbe.at(i).id;
        m_client.offizielleGanz(id, [this, lauf, i](const WdsfErgebnis<QList<WdsfOffizieller>> &e) {
            if (lauf != m_lauf)
                return;
            if (!e.ok())
                return fehler(e.fehler);
            m_daten.wettbewerbe[i].offizielle = e.wert;
            --m_offen;
            schritt();
        });
        m_client.teilnehmerliste(id, [this, lauf, i](const WdsfErgebnis<QList<WdsfTeilnehmer>> &e) {
            if (lauf != m_lauf)
                return;
            if (!e.ok())
                return fehler(e.fehler);
            m_daten.wettbewerbe[i].teilnehmer = e.wert;
            m_offen += static_cast<int>(e.wert.size()) - 1;
            m_gesamt += static_cast<int>(e.wert.size());
            for (qsizetype k = 0; k < e.wert.size(); ++k)
                m_client.teilnehmer(e.wert.at(k).id, [this, lauf, i, k](const WdsfErgebnis<WdsfTeilnehmer> &t) {
                    if (lauf != m_lauf)
                        return;
                    if (!t.ok())
                        return fehler(t.fehler);
                    // Startnummer und Status stehen verlässlich in der Liste.
                    WdsfTeilnehmer ganz = t.wert;
                    const WdsfTeilnehmer &kurz = m_daten.wettbewerbe[i].teilnehmer[k];
                    ganz.art = kurz.art;
                    if (ganz.startnummer == 0)
                        ganz.startnummer = kurz.startnummer;
                    if (ganz.status.isEmpty())
                        ganz.status = kurz.status;
                    ganz.runden.clear(); // Wertungen werden nicht übernommen
                    m_daten.wettbewerbe[i].teilnehmer[k] = ganz;
                    --m_offen;
                    schritt();
                });
            schritt();
        });
    }
}

} // namespace tz
