#include "digilisten.h"
#include "intern.h"
#include "kern/punktzettel.h"

#include <QDateTime>

namespace tz {

using namespace druckintern;

namespace {

// Feste Texte über die Begriffstabelle des Drucks (Sprache aus dem Sprachrahmen);
// Fehlermeldungen bleiben deutsch (Oberfläche).
QString tr(const char *text) { return tx(text); }
QString fehlerText(const char *text) { return QString::fromUtf8(text); }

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
        d.fehler = fehlerText("Keine Wertungsrichter in der Veranstaltung.");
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
        d.fehler = fehlerText("Für diese Runde ist noch kein Bogen digital abgegeben.");
    constexpr int kJeZeile = 16; // angekreuzte Startnummern je Druckzeile
    for (const DigiWertungsbogen &b : boegen) {
        Abschnitt a;
        a.ueberschrift = b.wertungsrichter;
        a.zusammenhalten = true;
        a.kopfzeilen << tr("Abgegeben: %1 · WDSF-Prüfsumme: %2")
                            .arg(b.abgegeben, b.pruefsumme < 0 ? QStringLiteral("–")
                                                               : QStringLiteral("%1").arg(b.pruefsumme, 4, 10, QLatin1Char('0')));
        const auto wert = [&](int t, int i) {
            QString w = t < b.werte.size() ? b.werte[t].value(i) : QString();
            return sprache == DruckSprache::Englisch ? w.replace(QLatin1Char(','), QLatin1Char('.')) : w;
        };
        if (!b.punkte.empty()) { // wie der Papierzettel: Punkte je Gebiet, Summe, Kreuz oder Platz (TSO D 12.2)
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
                z.zellen << zahl(summen[static_cast<std::size_t>(i)])
                         << (!kreuze ? wert(0, i) : wert(0, i).isEmpty() ? QStringLiteral("0") : QStringLiteral("X"));
                a.zeilen << z;
            }
        } else if (b.art == DigiWertungsbogen::Art::Kreuze) {
            a.spalten = {{tr("Tanz"), 2}, {tr("Kreuze"), 0.8, true}, {tr("Startnummern"), 8}};
            for (int t = 0; t < b.taenze.size(); ++t) {
                QStringList nummern;
                for (int i = 0; i < b.startnummern.size(); ++i)
                    if (!wert(t, i).isEmpty())
                        nummern << QString::number(b.startnummern[i]);
                for (int von = 0; von == 0 || von < nummern.size(); von += kJeZeile)
                    a.zeilen << Zeile{{von ? QString() : tanzName(b.taenze[t].toStdString()), von ? QString() : QString::number(nummern.size()),
                                       nummern.mid(von, kJeZeile).join(QStringLiteral("  "))}};
            }
        } else {
            a.spalten << Spalte{tr("Nr."), 0.8, true};
            for (const QString &t : b.taenze)
                a.spalten << Spalte{tanzName(t.toStdString()), 1.5, true};
            for (int i = 0; i < b.startnummern.size(); ++i) {
                Zeile z{{QString::number(b.startnummern[i])}};
                for (int t = 0; t < b.taenze.size(); ++t)
                    z.zellen << wert(t, i);
                a.zeilen << z;
            }
        }
        a.unterschriften << (b.unterschrift.empty() ? tr("Unterschrift: %1") : tr("Am Gerät unterschrieben: %1")).arg(b.wertungsrichter);
        a.unterschriftStriche = b.unterschrift;
        d.abschnitte << a;
    }
    return d;
}

} // namespace tz
