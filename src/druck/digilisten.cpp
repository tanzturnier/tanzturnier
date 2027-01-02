#include "digilisten.h"
#include "intern.h"
#include "kern/ajs.h"
#include "kern/qsatz.h"
#include "kern/punktzettel.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QRegularExpression>
#include <QDateTime>

#include <algorithm>

namespace tz {

using namespace druckintern;

namespace {

// Feste Texte über die Begriffstabelle des Drucks (Sprache aus dem Sprachrahmen);
// Fehlermeldungen bleiben deutsch (Oberfläche).
QString tr(const char *text) { return tx(text); }
FreiesFeld feld(double x, double y, double b, double h, const QString &text, double punkt, bool fett = false,
                int ausrichtung = 0x0081 /* links, vertikal mittig */)
{
    FreiesFeld f;
    f.x = x;
    f.y = y;
    f.b = b;
    f.h = h;
    f.text = text;
    f.punkt = punkt;
    f.fett = fett;
    f.ausrichtung = ausrichtung;
    return f;
}

QString pinGruppiert(const QString &pin)
{
    return pin.size() == 6 ? pin.left(3) + QLatin1Char(' ') + pin.mid(3) : pin;
}

} // namespace

Dokument wrPinListe(const Veranstaltung &v, const QList<WrPinEintrag> &eintraege, const QString &adresse,
                    DruckSprache sprache, bool nurApp)
{
    const Sprachrahmen sprachrahmen(sprache);
    Dokument d;
    d.sprache = sprache;
    d.liste = tr("WR-PIN-Liste");
    d.kennung = QStringLiteral("wr-pin-liste");
    d.veranstaltung = q(v.titel);
    d.datum = datum(v.datumVon);
    d.druckzeit = zeitpunkt(QDateTime::currentDateTime(), sprache);
    if (eintraege.isEmpty()) {
        d.fehler = QSATZ("Keine Wertungsrichter in der Veranstaltung.");
        return d;
    }
    constexpr int kJeSeite = 8;
    constexpr double kB = 90, kH = 60, kLinks = 12, kOben = 34, kAbstandX = 96, kAbstandY = 62;
    const int seiten = (static_cast<int>(eintraege.size()) + kJeSeite - 1) / kJeSeite;
    for (int s = 0; s < seiten; ++s) {
        FreieSeite seite;
        seite.felder << feld(kLinks, 10, 186, 9, tr("WR-PIN-Liste · %1").arg(d.veranstaltung), 15, true)
                     << feld(kLinks, 19, 186, 5,
                             nurApp ? tr("Vertraulich: Karten ausschneiden, persönlich übergeben, Restliste einsammeln.")
                                    : tr("Vertraulich: Karten ausschneiden, persönlich übergeben, Restliste einsammeln. "
                                         "Der QR-Code meldet einmal an, danach gilt die PIN."),
                             8)
                     << feld(kLinks, 24, 186, 5,
                             nurApp ? (adresse.isEmpty() ? QString() : tr("Findet die Digi-App den Turnierrechner nicht: %1").arg(adresse))
                             : adresse.isEmpty() ? tr("Adresse: siehe Turnierrechner, „Digis einrichten …“")
                                               : tr("Adresse für die Eingabe von Hand: %1").arg(adresse),
                             8)
                     << feld(kLinks, 284, 186, 5,
                             tr("Seite %1 von %2 · gedruckt %3").arg(s + 1).arg(seiten).arg(d.druckzeit), 7, false,
                             0x0082 /* rechts */);
        for (int i = 0; i < kJeSeite; ++i) {
            const int n = s * kJeSeite + i;
            if (n >= eintraege.size())
                break;
            const WrPinEintrag &e = eintraege[n];
            const double x = kLinks + (i % 2) * kAbstandX, y = kOben + (i / 2) * kAbstandY;
            FreiesFeld rahmen = feld(x, y, kB, kH, {}, 0);
            rahmen.rahmen = true;
            seite.felder << rahmen << feld(x + 4, y + 3, 44, 15, e.kuerzel, 0, true)
                         << feld(x + 4, y + 19, 46, 8, e.name, 10) << feld(x + 4, y + 30, 46, 5, tr("PIN"), 8)
                         << feld(x + 4, y + 35, 46, 13, pinGruppiert(e.pin), 0, true);
            if (!nurApp && !e.qr.empty()) {
                FreiesFeld code = feld(x + 52, y + 4, 35, 35, {}, 0);
                code.module = e.qr;
                seite.felder << code << feld(x + 52, y + 40, 35, 5, tr("QR: einmalige Anmeldung"), 6, false, 0x0084);
            }
            seite.felder << feld(x + 4, y + 50, 82, 7,
                                 nurApp ? tr("Gerät mit dem Turnier-WLAN verbinden, in der Digi-App das Turnier wählen und PIN eingeben.")
                                        : tr("Gerät mit dem Turnier-WLAN verbinden, QR-Code scannen oder "
                                             "Adresse öffnen und PIN eingeben."),
                                 6);
        }
        d.freieSeiten << seite;
    }
    return d;
}

Dokument digiProtokollListe(const Veranstaltung &v, const QString &turnierTitel, const QString &runde,
                            const QList<DigiProtokollZeile> &zeilen, const QString &pruefung, const QString &datei,
                            DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    Dokument d;
    d.sprache = sprache;
    d.liste = tr("Protokoll der digitalen Wertung");
    d.kennung = QStringLiteral("digi-protokoll");
    d.veranstaltung = q(v.titel);
    d.datum = datum(v.datumVon);
    d.turnier = turnierTitel;
    d.runde = kernsatz(runde);
    d.querformat = true;
    Abschnitt a;
    a.kopfzeilen << tr("Kettenprüfung: %1").arg(pruefung.isEmpty() ? tr("nicht geprüft") : kernsatz(pruefung));
    if (!datei.isEmpty())
        a.kopfzeilen << tr("Protokolldatei: %1 (vollständige Bögen mit Prüfsumme)").arg(datei);
    a.spalten = {{tr("Nr."), 0.6, true}, {tr("Zeit"), 1.6}, {tr("Ereignis"), 1.5}, {tr("Wertungsrichter"), 1.8},
                 {tr("Beschreibung"), 7}};
    for (const DigiProtokollZeile &z : zeilen)
        a.zeilen << Zeile{{z.nr, z.zeit, z.art, z.wertungsrichter, kernsatz(z.text)}, z.hervorheben};
    if (zeilen.isEmpty())
        a.zeilen << Zeile{{QString(), QString(), QString(), QString(), tr("Keine Einträge für diese Auswahl.")}};
    a.hinweise << tr("Jede Zeile der Protokolldatei trägt den SHA-256-Hash ihrer Vorzeile; nachträgliche "
                     "Änderungen unterbrechen die Kette.");
    a.unterschriften << tr("Turnierleitung") << tr("Protokoll");
    d.abschnitte << a;
    return d;
}

namespace {

// Eingetragener Wert eines Bogens, in der Sprache der Ausgabe.
QString bogenwert(const DigiWertungsbogen &b, DruckSprache sprache, int tanz, int i)
{
    QString w = tanz < b.werte.size() ? b.werte[tanz].value(i) : QString();
    return sprache == DruckSprache::Englisch ? w.replace(QLatin1Char(','), QLatin1Char('.')) : w;
}

// Wie der Papierzettel: Punkte je Gebiet, Summe, Kreuz oder Platz (TSO D 12.2).
void setzePunktebogen(Abschnitt &a, const DigiWertungsbogen &b, DruckSprache sprache)
{
    const std::vector<int> summen = punktsummen(b.punkte, static_cast<int>(b.startnummern.size()));
    a.spalten << Spalte{tr("Nr."), 0.8, true};
    for (const QString &g : b.gebiete)
        a.spalten << Spalte{g, 1.2, true};
    const bool kreuze = b.art == DigiWertungsbogen::Art::Kreuze;
    a.spalten << Spalte{tr("Summe"), 1.2, true} << Spalte{kreuze ? tr("Kreuz") : tr("Platz"), 1.2, true};
    const auto zahl = [](int x) { return x < 0 ? QStringLiteral("–") : QString::number(x); };
    for (int i = 0; i < b.startnummern.size(); ++i) {
        Zeile z{{QString::number(b.startnummern[i])}};
        for (const auto &gebiet : b.punkte)
            z.zellen << zahl(gebiet[static_cast<std::size_t>(i)]);
        const QString wert = bogenwert(b, sprache, 0, i);
        z.zellen << zahl(summen[static_cast<std::size_t>(i)])
                 << (!kreuze ? wert : wert.isEmpty() ? QStringLiteral("0") : QStringLiteral("X"));
        a.zeilen << z;
    }
}

// Je Tanz die angekreuzten Startnummern.
void setzeKreuzbogen(Abschnitt &a, const DigiWertungsbogen &b, DruckSprache sprache)
{
    constexpr int kJeZeile = 16; // angekreuzte Startnummern je Druckzeile
    a.spalten = {{tr("Tanz"), 2}, {tr("Kreuze"), 0.8, true}, {tr("Startnummern"), 8}};
    for (int t = 0; t < b.taenze.size(); ++t) {
        QStringList nummern;
        for (int i = 0; i < b.startnummern.size(); ++i)
            if (!bogenwert(b, sprache, t, i).isEmpty())
                nummern << QString::number(b.startnummern[i]);
        for (int von = 0; von == 0 || von < nummern.size(); von += kJeZeile)
            a.zeilen << Zeile{{von ? QString() : tanzName(b.taenze[t].toStdString()), von ? QString() : QString::number(nummern.size()),
                               nummern.mid(von, kJeZeile).join(QStringLiteral("  "))}};
    }
}

// Je Startnummer der Platz oder die Punkte in jedem Tanz.
void setzeWertebogen(Abschnitt &a, const DigiWertungsbogen &b, DruckSprache sprache)
{
    a.spalten << Spalte{tr("Nr."), 0.8, true};
    for (const QString &t : b.taenze)
        a.spalten << Spalte{tanzName(t.toStdString()), 1.5, true};
    for (int i = 0; i < b.startnummern.size(); ++i) {
        Zeile z{{QString::number(b.startnummern[i])}};
        for (int t = 0; t < b.taenze.size(); ++t)
            z.zellen << bogenwert(b, sprache, t, i);
        a.zeilen << z;
    }
}

} // namespace

Dokument digiWertungsboegen(const Veranstaltung &v, const QString &turnierTitel, const QString &runde,
                            const QList<DigiWertungsbogen> &boegen, DruckSprache sprache)
{
    const Sprachrahmen sprachrahmen(sprache);
    Dokument d;
    d.sprache = sprache;
    d.liste = tr("Wertungsbögen der digitalen Wertung");
    d.kennung = QStringLiteral("digi-boegen");
    d.veranstaltung = q(v.titel);
    d.datum = datum(v.datumVon);
    d.turnier = turnierTitel;
    d.runde = kernsatz(runde);
    if (boegen.isEmpty())
        d.fehler = QSATZ("Für diese Runde ist noch kein Bogen digital abgegeben.");
    for (const DigiWertungsbogen &b : boegen) {
        Abschnitt a;
        a.ueberschrift = b.wertungsrichter;
        a.zusammenhalten = true;
        a.kopfzeilen << tr("Abgegeben: %1 · WDSF-Prüfsumme: %2")
                            .arg(b.abgegeben, b.pruefsumme < 0 ? QStringLiteral("–")
                                                               : QStringLiteral("%1").arg(b.pruefsumme, 4, 10, QLatin1Char('0')));
        if (!b.punkte.empty())
            setzePunktebogen(a, b, sprache);
        else if (b.art == DigiWertungsbogen::Art::Kreuze)
            setzeKreuzbogen(a, b, sprache);
        else
            setzeWertebogen(a, b, sprache);
        a.unterschriften << (b.unterschrift.empty() ? tr("Unterschrift: %1") : tr("Am Gerät unterschrieben: %1")).arg(b.wertungsrichter);
        a.unterschriftStriche = b.unterschrift;
        d.abschnitte << a;
    }
    return d;
}

// --- Abgleich der digitalen Wertung ------------------------------------------

namespace {

QString zeitVon(long long ms) { return zeitpunkt(QDateTime::fromMSecsSinceEpoch(ms), sprache()); }

QString wertText(const Runde &r, const DigiWert &w)
{
    if (istAjsRunde(r)) {
        const auto eins = [&](int x) { return x < 0 ? tr("leer") : dezimal(ajsWertText(x, r.ajs.regeln)); };
        QStringList l{eins(w.wert)};
        for (int x : {w.wert2, w.wert3, w.wert4, w.wert5})
            if (x >= 0)
                l << eins(x);
        return l.join(QStringLiteral(" / "));
    }
    if (istPlatzierungsrunde(r))
        return w.lift ? QStringLiteral("L") : w.wert > 0 ? QString::number(w.wert) : tr("leer");
    const QString kreuz = w.wert > 0 ? tr("Kreuz") : tr("kein Kreuz");
    return w.lift ? kreuz + QStringLiteral(", L") : kreuz;
}

QString richter(const Veranstaltung &v, int id)
{
    const Wertungsrichter *w = findeWertungsrichter(v, id);
    return w ? (q(w->kennung) + QLatin1Char(' ') + q(w->name)).trimmed() : tr("WR %1").arg(id);
}

QString nummern(const std::vector<int> &l)
{
    QStringList t;
    for (int x : l)
        t << QString::number(x);
    return t.join(QStringLiteral(", "));
}

QString oderUnbekannt(const std::string &s) { return s.empty() ? tr("nicht festgehalten") : q(s); }

// Im Mehrplatzbetrieb steht statt des Namens der Rechner im Protokoll.
QString durch(const std::string &wer)
{
    static const QRegularExpression rechner(QStringLiteral("^Rechner „(.*)“$"));
    const auto m = rechner.match(q(wer));
    return m.hasMatch() ? tr("Rechner „%1“").arg(m.captured(1)) : oderUnbekannt(wer);
}

} // namespace

namespace {

// Abgleich aller Runden eines Turniers; die Übersicht entsteht nebenher.
class Abgleichsbericht {
public:
    Abgleichsbericht(const Veranstaltung &v, const Turnier &t) : v_(v), t_(t), regeln_(regelnDesTurniers(v, t)) {}
    void setzeRunde(const DigiRundenvergleich &rv);
    Abschnitt uebersicht(const DigiVergleichsdaten &dd) const;
    const QList<Abschnitt> &runden() const { return runden_; }

private:
    QString tanz(const Runde &r, int i) const;
    QString richterMitTanz(const Runde &r, int id, int tanzIndex) const;
    QString zellenText(const Runde &r, const std::vector<DigiZelle> &zellen) const;
    QStringList nichtVerglichen(const DigiRundenvergleich &rv, const Runde &r) const;
    Zeile abweichung(const Runde &r, int richterId, const DigiAbweichung &x);
    Abschnitt abweichungen(const DigiRundenvergleich &rv, const Runde &r, const QString &name);
    Abschnitt korrekturen(const DigiRundenvergleich &rv, const Runde &r, const QString &name) const;
    Abschnitt zurueckgenommene(const DigiRundenvergleich &rv, const Runde &r, const QString &name);

    const Veranstaltung &v_;
    const Turnier &t_;
    const Regelwerk &regeln_;
    QList<Zeile> zeilen_; // der Übersicht
    QList<Abschnitt> runden_;
    int verglichen_ = 0, mit_ = 0, werte_ = 0, papier_ = 0, sonst_ = 0, verglicheneRunden_ = 0;
    bool unbekannt_ = false, bemerkt_ = false;
};

QString Abgleichsbericht::tanz(const Runde &r, int i) const
{
    const auto &taenze = effektiveTaenze(t_, r);
    return i >= 0 && i < static_cast<int>(taenze.size()) ? tanzName(taenze[static_cast<std::size_t>(i)]) : QString();
}

QString Abgleichsbericht::richterMitTanz(const Runde &r, int id, int tanzIndex) const
{
    return richter(v_, id) + (tanzIndex >= 0 ? QStringLiteral(" (") + tanz(r, tanzIndex) + u')' : QString());
}

QString Abgleichsbericht::zellenText(const Runde &r, const std::vector<DigiZelle> &zellen) const
{
    QStringList l;
    for (const DigiZelle &z : zellen)
        l << tr("%1 Nr. %2: %3 → %4").arg(tanz(r, z.tanz)).arg(z.startnummer).arg(wertText(r, z.alt), wertText(r, z.neu));
    return l.join(QStringLiteral("; "));
}

// Bögen, die nicht oder nur zum Teil verglichen sind, nach Grund.
QStringList Abgleichsbericht::nichtVerglichen(const DigiRundenvergleich &rv, const Runde &r) const
{
    const std::pair<Bogenvergleich, const char *> sonstiges[] = {
        {Bogenvergleich::Papier, "Vom Papier erfasst, nicht verglichen: %1"},
        {Bogenvergleich::KeineDigiDaten, "Digital gewertet, aber die Abgabe liegt auf diesem Rechner nicht vor, nicht verglichen: %1"},
        {Bogenvergleich::Teilweise, "Startnummern der Runde nach der Abgabe geändert, nur zum Teil vergleichbar: %1"},
        {Bogenvergleich::Ausgefallen, "In dieser Runde ausgefallen, nicht verglichen: %1"},
        {Bogenvergleich::NichtUebernommen, "Digital abgegeben, gewertet ist die Eingabe am Turnierrechner, nicht verglichen: %1"},
        {Bogenvergleich::NichtVergleichbar, "Tänze oder Art der Wertung nach der Abgabe geändert, nicht verglichen: %1"},
        {Bogenvergleich::KorrekturOffen, "Zur Korrektur geöffnet, neue Abgabe fehlt noch: %1"},
        {Bogenvergleich::WertungFehlt, "Digital abgegeben, aber ohne Wertung in der Runde: %1"},
        {Bogenvergleich::Offen, "Noch ohne Abgabe und Wertung: %1"},
        {Bogenvergleich::NichtImGericht, "Digital abgegeben, gehört nicht mehr zum Wertungsgericht dieser Runde: %1"},
    };
    QStringList l;
    for (const auto &[stand, text] : sonstiges) {
        QStringList wer;
        for (const DigiBogenstand &b : rv.boegen)
            if (b.stand == stand)
                wer << richterMitTanz(r, b.wertungsrichterId, b.tanz);
        if (!wer.isEmpty())
            l << tr(text).arg(wer.join(QStringLiteral(", ")));
    }
    for (const DigiBogenstand &b : rv.boegen) {
        if (!b.nurAufBogen.empty())
            l << tr("%1: auf dem Bogen, aber nicht mehr in der Runde: Nr. %2").arg(richter(v_, b.wertungsrichterId), nummern(b.nurAufBogen));
        if (!b.nurInRunde.empty())
            l << tr("%1: in der Runde, aber nicht auf dem Bogen: Nr. %2").arg(richter(v_, b.wertungsrichterId), nummern(b.nurInRunde));
    }
    return l;
}

Zeile Abgleichsbericht::abweichung(const Runde &r, int richterId, const DigiAbweichung &x)
{
    unbekannt_ |= x.nachEntsperren || x.wer.empty() || x.grund.empty() || !x.ms;
    bemerkt_ |= x.beimLaden;
    return Zeile{{richter(v_, richterId), tanz(r, x.zelle.tanz), QString::number(x.zelle.startnummer),
                  wertText(r, x.zelle.alt), wertText(r, x.zelle.neu),
                  !x.ms ? tr("nicht festgehalten") : x.nachEntsperren ? tr("nach %1").arg(zeitVon(x.ms)) : x.beimLaden ? tr("bis %1").arg(zeitVon(x.ms)) : zeitVon(x.ms),
                  x.nachEntsperren ? tr("nicht festgehalten") : durch(x.wer),
                  x.nachEntsperren ? tr("am Turnierrechner erfasst, nachdem %1 den Bogen zur Korrektur geöffnet hat: %2")
                                         .arg(durch(x.wer), oderUnbekannt(x.grund))
                                   : kernsatz(oderUnbekannt(x.grund))}};
}

Abschnitt Abgleichsbericht::abweichungen(const DigiRundenvergleich &rv, const Runde &r, const QString &name)
{
    const int n = rv.verglichen(), ab = rv.anzahl(Bogenvergleich::Abweichend);
    Abschnitt a;
    a.ueberschrift = name;
    a.kopfzeilen << (n == 0   ? tr("Kein Bogen verglichen.")
                     : ab == 0 ? tr("Keine Abweichung. Verglichene Bögen: %1.").arg(n)
                               : tr("Abweichende Wertungen: %1, in %2 von %3 verglichenen Bögen.").arg(rv.abweichungen()).arg(ab).arg(n));
    a.kopfzeilen << nichtVerglichen(rv, r);
    if (ab > 0) {
        a.spalten = {{tr("Wertungsrichter"), 2.3}, {tr("Tanz"), 1.7},     {tr("Nr."), 0.6, true}, {tr("Abgegeben"), 1.2, false, true},
                     {tr("Gültig"), 1.2, false, true}, {tr("Geändert"), 1.7}, {tr("Durch"), 1.7},     {tr("Begründung"), 3.6}};
        for (const DigiBogenstand &b : rv.boegen)
            for (const DigiAbweichung &x : b.abweichungen)
                a.zeilen << abweichung(r, b.wertungsrichterId, x);
    }
    return a;
}

Abschnitt Abgleichsbericht::korrekturen(const DigiRundenvergleich &rv, const Runde &r, const QString &name) const
{
    const auto unterschied = [&](const DigiKorrektur &x) {
        if (!x.erneut)
            return QString();
        if (x.zellen.empty())
            return x.punkteGeaendert ? tr("nur Punkte je Wertungsgebiet") : tr("keiner");
        return zellenText(r, x.zellen);
    };
    Abschnitt k;
    k.ueberschrift = tr("%1: Korrekturen am Gerät").arg(name);
    k.spalten = {{tr("Wertungsrichter"), 2.3}, {tr("Geöffnet"), 1.7}, {tr("Durch"), 1.7}, {tr("Begründung"), 3}, {tr("Neu abgegeben"), 1.7},
                 {tr("Unterschied zur vorigen Abgabe"), 3.6}};
    for (const DigiKorrektur &x : rv.korrekturen)
        k.zeilen << Zeile{{richterMitTanz(r, x.wertungsrichterId, x.tanz), zeitVon(x.entsperrt), durch(x.wer), oderUnbekannt(x.grund),
                           x.erneut ? zeitVon(x.erneut) : tr("noch nicht"), unterschied(x)}};
    return k;
}

Abschnitt Abgleichsbericht::zurueckgenommene(const DigiRundenvergleich &rv, const Runde &r, const QString &name)
{
    Abschnitt z;
    z.ueberschrift = tr("%1: Änderungen am Turnierrechner, die nicht mehr gelten").arg(name);
    z.spalten = {{tr("Wertungsrichter"), 2.3}, {tr("Geändert"), 1.7}, {tr("Durch"), 1.7}, {tr("Begründung"), 3}, {tr("Änderung"), 5.3}};
    for (const DigiEreignis &x : rv.zurueckgenommen) {
        unbekannt_ |= x.wer.empty() || x.grund.empty();
        bemerkt_ |= x.beimLaden;
        z.zeilen << Zeile{{richter(v_, x.wertungsrichterId), x.beimLaden ? tr("bis %1").arg(zeitVon(x.ms)) : zeitVon(x.ms), durch(x.wer), kernsatz(oderUnbekannt(x.grund)), zellenText(r, x.zellen)}};
    }
    return z;
}

void Abgleichsbericht::setzeRunde(const DigiRundenvergleich &rv)
{
    const Runde &r = t_.runden[static_cast<std::size_t>(rv.runde)];
    const int n = rv.verglichen(), ab = rv.anzahl(Bogenvergleich::Abweichend), p = rv.anzahl(Bogenvergleich::Papier);
    const int rest = static_cast<int>(rv.boegen.size()) - n - p; // auch noch offene: die Zahlen ergeben zusammen alle Bögen
    if (rv.anzahl(Bogenvergleich::Offen) == static_cast<int>(rv.boegen.size()))
        return; // noch nichts gewertet
    verglichen_ += n;
    verglicheneRunden_ += n > 0;
    mit_ += ab;
    werte_ += rv.abweichungen();
    papier_ += p;
    sonst_ += rest;
    const QString name = rundeText(t_, rv.runde, regeln_);
    zeilen_ << Zeile{{name, QString::number(n), QString::number(n - ab), QString::number(ab), QString::number(rv.abweichungen()),
                      QString::number(p), QString::number(rest), QString::number(rv.korrekturen.size())}};
    runden_ << abweichungen(rv, r, name);
    if (!rv.korrekturen.empty())
        runden_ << korrekturen(rv, r, name);
    if (!rv.zurueckgenommen.empty())
        runden_ << zurueckgenommene(rv, r, name);
}

Abschnitt Abgleichsbericht::uebersicht(const DigiVergleichsdaten &dd) const
{
    Abschnitt gesamt;
    gesamt.ueberschrift = tr("Übersicht");
    gesamt.spalten = {{tr("Runde"), 2.6},
                      {tr("Verglichene Bögen"), 1.3, true},
                      {tr("ohne Abweichung"), 1.3, true},
                      {tr("mit Abweichung"), 1.3, true},
                      {tr("Abweichende Wertungen"), 1.5, true},
                      {tr("Vom Papier erfasst"), 1.3, true},
                      {tr("Sonst nicht verglichen"), 1.5, true},
                      {tr("Korrekturen am Gerät"), 1.4, true}};
    gesamt.zeilen = zeilen_;
    gesamt.kopfzeilen << tr("Vertraulich: nur für Turnierleitung und Chairperson. Nicht aushängen und nicht veröffentlichen.");
    gesamt.kopfzeilen << (verglichen_ == 0 ? tr("Kein Bogen verglichen.")
                          : mit_ == 0      ? tr("Keine Abweichung. Verglichene Bögen: %1, Runden: %2.").arg(verglichen_).arg(verglicheneRunden_)
                                           : tr("Abweichende Wertungen: %1, in %2 von %3 verglichenen Bögen.").arg(werte_).arg(mit_).arg(verglichen_));
    if (papier_ + sonst_ > 0)
        gesamt.kopfzeilen << tr("Nicht verglichen: %1 vom Papier erfasst, %2 aus anderen Gründen (siehe Runde).").arg(papier_).arg(sonst_);
    if (dd.ausErsetztenRunden > 0)
        gesamt.kopfzeilen << tr("Nicht enthalten: %1 digital abgegebene Bögen aus stornierten oder neu angelegten Runden. Sie stehen im Protokoll der digitalen Wertung.")
                                 .arg(dd.ausErsetztenRunden);
    gesamt.kopfzeilen << tr("Protokoll der digitalen Wertung: %1").arg(dd.pruefung.empty() ? tr("liegt auf diesem Rechner nicht vor") : kernsatz(q(dd.pruefung)));
    if (!dd.protokollOk)
        gesamt.kopfzeilen << tr("Das Protokoll ist nicht vollständig nachweisbar. Der Abgleich zeigt nur, was noch vorhanden ist.");
    gesamt.hinweise << tr("Verglichen ist der zuletzt am Gerät abgegebene Bogen jedes Wertungsrichters mit der Wertung, die beim Druck gilt.");
    if (unbekannt_)
        gesamt.hinweise << tr("„nicht festgehalten“: Dazu liegt kein Eintrag vor. Gründe für Änderungen am Turnierrechner werden nicht abgefragt.");
    if (bemerkt_)
        gesamt.hinweise << tr("„bis …“: Die Änderung ist erst beim Öffnen der Veranstaltung aufgefallen, sie kann älter sein.");
    return gesamt;
}

} // namespace

Dokument digiAbgleich(const Veranstaltung &v, int turnierIndex, const DigiVergleichsdaten *daten)
{
    Dokument d = kopf(v, turnierIndex, Liste::DigiAbgleich);
    if (!d.fehler.isEmpty())
        return d;
    const Turnier &t = v.turniere[static_cast<std::size_t>(turnierIndex)];
    const DigiVergleichsdaten leer;
    const DigiVergleichsdaten &dd = daten ? *daten : leer;
    if (dd.abgaben.empty() && dd.ausErsetztenRunden == 0
        && std::none_of(t.runden.begin(), t.runden.end(), [](const Runde &r) { return r.eingabe == Eingabeweg::Digital; })) {
        d.fehler = QSATZ("In diesem Turnier ist kein Wertungsbogen digital abgegeben.");
        return d;
    }
    Abgleichsbericht bericht(v, t);
    for (const DigiRundenvergleich &rv : vergleicheDigital(t, dd))
        bericht.setzeRunde(rv);
    d.abschnitte << bericht.uebersicht(dd) << bericht.runden();
    return d;
}

} // namespace tz
