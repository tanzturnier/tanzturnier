#include "regelstandabgleich.h"

#include "anzeigenamen.h"
#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/qsatz.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

#include <QDateTime>

namespace tz {

bool Regelstandabgleich::pruefe(Veranstaltung &v)
{
    // Entscheidung im Kern (pruefeRegelstand), hier nur Rückfrage und Hinweis
    // (arc42 8.2a, Regel-Engine-Entwurf 4.4).
    m_hinweise.clear();
    bool gewechselt = false;
    bool begonnen = false;
    for (const Turnier &t : v.turniere)
        begonnen = begonnen || turnierHatBegonnen(t);
    const QString warnungGewertet = tr("\n\nAchtung: Es sind schon Runden gewertet. Nach dem anderen Stand können "
                                       "Rundenfolge, Kreuzvorgabe und Hinweise anders ausfallen.");
    QStringList &hinweise = m_hinweise;
    auto melde = [&](const QString &text, bool warnung) {
        m_haken.melde(text, warnung);
        hinweise << text;
    };
    QSet<Verband> behandelt; // schon über pruefeRegelstand gemeldet
    for (const Regelstandabweichung &a : pruefeRegelstand(v)) {
        const bool wdsf = a.verband == Verband::WDSF;
        behandelt.insert(a.verband);
        const Fassungsfelder &feld = fassungsfelder(a.verband);
        std::string &summe = v.regelwerk.*feld.pruefsumme;
        std::string &inhalt = v.regelwerk.*feld.inhalt;
        bool &mitgeliefert = v.regelwerk.*feld.mitgeliefert;
        const QString name = QString::fromStdString(a.name);
        auto wechseln = [&] {
            summe.clear();
            inhalt.clear();
            mitgeliefert = false;
            gewechselt = true;
        };
        // Entscheidung der Rückfrage im Turnierbericht festhalten (Regel-Engine
        // Schritt 8, Entwurf 4.4): je Turnier dieses Verbands ein Vermerk,
        // immer auf Deutsch wie alle gespeicherten Vermerke.
        auto vermerkeEntscheidung = [&](bool bleiben, const QString &zusatz) {
            const std::string jetzt = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
            const QString text = (bleiben ? QSATZ("Beim Öffnen: beim gespeicherten Regelstand „%1“ geblieben; die "
                                                           "installierte Fassung gleicher Kennung weicht ab%2.")
                                          : QSATZ("Beim Öffnen: vom gespeicherten Regelstand „%1“ auf die installierte "
                                                           "Fassung gleicher Kennung gewechselt%2."))
                                     .arg(name, zusatz);
            for (Turnier &t : v.turniere) {
                if (verbandDesTurniers(t) != a.verband)
                    continue;
                // Abgeschlossene Turniere bleiben unverändert (Entscheidung des
                // Auftraggebers 2026-12-21): Turnierende gesetzt bzw. vollständig
                // gewertet (turnierstand) oder ESV-Ergebnisdatei schon erstellt
                // und hochgeladen. Ihr Bericht ist fertig; ein späterer Vermerk
                // gehörte nicht zum abgeschlossenen Turnier.
                if (turnierstand(t).zustand == Turnierzustand::Abgeschlossen || t.ablauf.esvErstellt)
                    continue;
                // Gleiche Entscheidung beim nächsten Öffnen nicht noch einmal vermerken.
                const Vermerk *letzter = nullptr;
                for (const Vermerk &m : t.ablauf.vermerke)
                    if (m.art == "Regelstand")
                        letzter = &m;
                if (letzter && letzter->text == text.toStdString())
                    continue;
                vermerke(t, jetzt, "Regelstand", text.toStdString());
                gewechselt = true; // Vermerk beim nächsten Speichern übernehmen
            }
        };
        if (a.art == Standabweichung::NurTexte) {
            // Nur Kommentar-/Hinweistexte verschieden (Entscheidung 5): keine Rückfrage.
            hinweise << tr("„%1“: Der gespeicherte Stand unterscheidet sich nur in Kommentaren von der installierten "
                           "Fassung; es gilt die installierte.")
                            .arg(name);
            wechseln();
        } else if (a.art == Standabweichung::GespeicherterStand) {
            const bool alterStandMitgeliefert = a.gespeichert && a.gespeichert->mitgeliefertStand;
            const bool andereRevision = a.gespeichert && a.installiert && a.gespeichert->revision != a.installiert->revision;
            auto mitRevisionen = [&](const QString &muster) {
                return andereRevision ? muster.arg(a.gespeichert->revision).arg(a.installiert->revision) : QString();
            };
            const QString revisionen = mitRevisionen(tr(" (gespeichert: Revision %1, installiert: Revision %2)"));
            // Neue AJS-Fassung: Von der Antwort hängt ab, wie die absolute Wertung rechnet.
            const AjsRegeln leer;
            const AjsRegeln &alt = a.gespeichert ? a.gespeichert->regeln.ajs : leer, &neu = a.installiert ? a.installiert->regeln.ajs : leer;
            const QString ajsHinweis = wdsf && alt.vorhanden && neu.vorhanden && alt.fassung != neu.fassung
                                           ? tr("Absolute Wertung: „Ja“ rechnet weiter nach AJS %1, „Nein“ nimmt für neue Runden AJS %2. "
                                                "Schon angelegte Runden behalten ihre Fassung.\n\n")
                                                 .arg(QString::fromStdString(alt.fassung), QString::fromStdString(neu.fassung))
                                           : QString();
            const QString text =
                (alterStandMitgeliefert
                     ? tr("Die Veranstaltung wurde nach „%1“ in einem früheren Stand der mitgelieferten Fassung bearbeitet%2; "
                          "dieser Stand ist in der Datei gespeichert. Die mit diesem Programm installierte Fassung gleicher "
                          "Kennung weicht davon ab.\n\n")
                           .arg(name, revisionen)
                     : tr("Die Veranstaltung wurde nach „%1“ in einem anderen Stand bearbeitet; dieser Stand ist in der "
                          "Datei gespeichert. Die installierte Fassung gleicher Kennung weicht davon ab.\n\n")
                           .arg(name))
                + ajsHinweis
                + tr("Beim gespeicherten Stand bleiben? (Nein: auf die installierte Fassung wechseln.)")
                + (begonnen ? warnungGewertet : QString());
            const bool bleiben = m_haken.frage(text);
            hinweise << text;
            vermerkeEntscheidung(bleiben, mitRevisionen(QSATZ(" (gespeichert: Revision %1, installiert: Revision %2)")));
            if (!bleiben)
                wechseln();
        } else if (!a.einbettungFehler.empty()) {
            // Eingebetteter Stand liegt vor, ist aber nicht lesbar (z. B. von einem neueren
            // Programmstand): nicht still verwerfen, sondern fragen. Ohne Wechsel bleibt er
            // unverändert in der Datei (fassungInsJson); gerechnet wird in dieser Sitzung
            // nach der installierten Fassung gleicher Kennung (regelnDerVeranstaltung).
            const QString text =
                tr("Die Veranstaltung wurde nach „%1“ in einem anderen Stand bearbeitet, den dieses Programm nicht "
                   "lesen kann:\n%2\n\n")
                    .arg(name, QString::fromStdString(a.einbettungFehler))
                + tr("Den gespeicherten Stand in der Datei behalten? Ja: Er bleibt unverändert in der Datei; gerechnet "
                     "wird trotzdem nach der installierten Fassung, beim nächsten Öffnen wird wieder gefragt. Nein: auf "
                     "die installierte Fassung wechseln; sie ersetzt beim nächsten Speichern den gespeicherten Stand.")
                + (begonnen ? warnungGewertet : QString());
            // Ja = behalten, wie bei der Rückfrage zum gespeicherten Stand oben.
            const bool behalten = m_haken.frage(text);
            hinweise << text;
            vermerkeEntscheidung(behalten, QSATZ(" (gespeicherter Stand nicht lesbar; gerechnet wird nach der installierten Fassung)"));
            if (!behalten)
                wechseln();
        } else {
            // Altdatei ohne eingebetteten Inhalt (bis 2026-12-20 bei mitgelieferten Fassungen):
            // wie bisher gilt die installierte Fassung, aber sichtbar statt nur in der Statuszeile.
            QString text = tr("Die Veranstaltung wurde nach „%1“ in einem anderen Stand bearbeitet, der nicht mehr "
                              "vorliegt (die Datei enthält nur seine Prüfsumme). Es gilt die installierte Fassung; beim "
                              "nächsten Speichern wird sie in die Datei übernommen.")
                               .arg(name);
            if (begonnen)
                text += warnungGewertet;
            melde(text, begonnen);
            wechseln(); // Inhalt fehlt ohnehin
        }
    }
    // Auffälligkeiten des Laders, die pruefeRegelstand nicht zeigt: abgelehnte Einbettung
    // ohne installierte Fassung gleicher Kennung, ersetzte Prüfsumme, nicht belegtes
    // Kennzeichen „mitgeliefert“.
    for (const Verband verband : verbaendeDerVeranstaltung(v)) {
        const Fassungsfelder &feld = fassungsfelder(verband);
        const QString name = QString::fromStdString(fassungsName(verband, fassungDerVeranstaltung(v, verband)));
        const std::string &fehler = v.regelwerk.*feld.einbettungFehler;
        const std::string &hinweis = v.regelwerk.*feld.einbettungHinweis;
        if (!fehler.empty() && !behandelt.contains(verband))
            melde(tr("Der in der Datei gespeicherte Stand von „%1“ kann nicht gelesen werden:\n%2\n\nEr bleibt "
                     "unverändert in der Datei. Ohne geladenes Regelwerk rechnet das Programm für die betroffenen "
                     "Turniere nicht weiter.")
                      .arg(name, kernText(fehler)),
                  true);
        if (!hinweis.empty()) {
            melde(tr("„%1“: %2").arg(name, kernText(hinweis)), false);
            gewechselt = true; // berichtigte Prüfsumme bzw. Kennzeichen beim nächsten Speichern übernehmen
        }
    }
    // Abgeschlossene Turniere aus einem Programmstand, der nicht Angetretene noch mitzählte.
    QStringList anders;
    for (const auto &[id, nummern] : andersGezaehlte(v)) {
        const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [id](const Turnier &x) { return x.id == id; });
        QStringList l;
        for (int nr : nummern)
            l << QString::number(nr);
        anders << tr("%1: Nr. %2").arg(QString::fromStdString(t->titel), l.join(QStringLiteral(", ")));
    }
    if (!anders.isEmpty()) {
        melde(tr("Wer nicht angetreten ist, zählt nicht mehr zum Starterfeld. In diesen abgeschlossenen Turnieren hat sich dadurch die Zahl "
                 "der geschlagenen Paare geändert, die Plätze der übrigen nicht:\n• %1\n\nWurde das Ergebnis schon gemeldet oder ausgedruckt, "
                 "bitte vergleichen, bevor es noch einmal hinausgeht.")
                  .arg(anders.join(QStringLiteral("\n• "))),
              false);
        gewechselt = true; // beim Speichern als gesehen vermerkt
    }
    v.alteZaehlung = false;
    return gewechselt;
}

} // namespace tz
