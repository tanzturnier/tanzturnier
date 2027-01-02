#include "regelstandabgleich.h"

#include "anzeigenamen.h"
#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/qsatz.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

#include <QDateTime>

#include <algorithm>

namespace tz {

bool Regelstandabgleich::pruefe(Veranstaltung &v)
{
    m_hinweise.clear();
    m_geaendert = false;
    m_begonnen = std::ranges::any_of(v.turniere, turnierHatBegonnen);
    QSet<Verband> behandelt; // schon über pruefeRegelstand gemeldet
    for (const Regelstandabweichung &a : pruefeRegelstand(v)) {
        behandelt.insert(a.verband);
        behandle(v, a);
    }
    meldeAuffaelligkeiten(v, behandelt);
    meldeNichtAngetretene(v);
    v.alteZaehlung = false;
    return m_geaendert;
}

bool Regelstandabgleich::frage(const QString &text)
{
    const bool ja = m_haken.frage(text);
    m_hinweise << text;
    return ja;
}

void Regelstandabgleich::melde(const QString &text, bool warnung)
{
    m_haken.melde(text, warnung);
    m_hinweise << text;
}

QString Regelstandabgleich::warnungGewertet() const
{
    if (!m_begonnen)
        return {};
    return tr("\n\nAchtung: Es sind schon Runden gewertet. Nach dem anderen Stand können "
              "Rundenfolge, Kreuzvorgabe und Hinweise anders ausfallen.");
}

void Regelstandabgleich::wechsle(Veranstaltung &v, Verband verband)
{
    const Fassungsfelder &feld = fassungsfelder(verband);
    (v.regelwerk.*feld.pruefsumme).clear();
    (v.regelwerk.*feld.inhalt).clear();
    v.regelwerk.*feld.mitgeliefert = false;
    m_geaendert = true;
}

void Regelstandabgleich::behandle(Veranstaltung &v, const Regelstandabweichung &a)
{
    const QString name = QString::fromStdString(a.name);
    if (a.art == Standabweichung::NurTexte) {
        // Nur Kommentar-/Hinweistexte verschieden (Entscheidung 5): keine Rückfrage.
        m_hinweise << tr("„%1“: Der gespeicherte Stand unterscheidet sich nur in Kommentaren von der installierten "
                          "Fassung; es gilt die installierte.")
                           .arg(name);
        wechsle(v, a.verband);
    } else if (a.art == Standabweichung::GespeicherterStand) {
        frageGespeicherterStand(v, a);
    } else if (!a.einbettungFehler.empty()) {
        frageUnlesbarerStand(v, a);
    } else {
        // Altdatei ohne eingebetteten Inhalt (bis 2026-12-20 bei mitgelieferten Fassungen):
        // wie bisher gilt die installierte Fassung, aber sichtbar statt nur in der Statuszeile.
        const QString text = tr("Die Veranstaltung wurde nach „%1“ in einem anderen Stand bearbeitet, der nicht mehr "
                                "vorliegt (die Datei enthält nur seine Prüfsumme). Es gilt die installierte Fassung; beim "
                                "nächsten Speichern wird sie in die Datei übernommen.")
                                 .arg(name);
        melde(text + warnungGewertet(), m_begonnen);
        wechsle(v, a.verband); // Inhalt fehlt ohnehin
    }
}

void Regelstandabgleich::frageGespeicherterStand(Veranstaltung &v, const Regelstandabweichung &a)
{
    const QString name = QString::fromStdString(a.name);
    const bool alterStandMitgeliefert = a.gespeichert && a.gespeichert->mitgeliefertStand;
    const bool andereRevision = a.gespeichert && a.installiert && a.gespeichert->revision != a.installiert->revision;
    auto mitRevisionen = [&](const QString &muster) {
        return andereRevision ? muster.arg(a.gespeichert->revision).arg(a.installiert->revision) : QString();
    };
    const QString revisionen = mitRevisionen(tr(" (gespeichert: Revision %1, installiert: Revision %2)"));
    // Neue AJS-Fassung: Von der Antwort hängt ab, wie die absolute Wertung rechnet.
    const AjsRegeln leer;
    const AjsRegeln &alt = a.gespeichert ? a.gespeichert->regeln.ajs : leer, &neu = a.installiert ? a.installiert->regeln.ajs : leer;
    const QString ajsHinweis = a.verband == Verband::WDSF && alt.vorhanden && neu.vorhanden && alt.fassung != neu.fassung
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
        + warnungGewertet();
    const bool bleiben = frage(text);
    vermerkeEntscheidung(v, a, bleiben, mitRevisionen(QSATZ(" (gespeichert: Revision %1, installiert: Revision %2)")));
    if (!bleiben)
        wechsle(v, a.verband);
}

void Regelstandabgleich::frageUnlesbarerStand(Veranstaltung &v, const Regelstandabweichung &a)
{
    const QString name = QString::fromStdString(a.name);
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
        + warnungGewertet();
    // Ja = behalten, wie bei der Rückfrage zum gespeicherten Stand oben.
    const bool behalten = frage(text);
    vermerkeEntscheidung(v, a, behalten, QSATZ(" (gespeicherter Stand nicht lesbar; gerechnet wird nach der installierten Fassung)"));
    if (!behalten)
        wechsle(v, a.verband);
}

// Entscheidung der Rückfrage im Turnierbericht festhalten (Regel-Engine
// Schritt 8, Entwurf 4.4): je Turnier dieses Verbands ein Vermerk,
// immer auf Deutsch wie alle gespeicherten Vermerke.
void Regelstandabgleich::vermerkeEntscheidung(Veranstaltung &v, const Regelstandabweichung &a, bool bleiben, const QString &zusatz)
{
    const QString name = QString::fromStdString(a.name);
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
        m_geaendert = true; // Vermerk beim nächsten Speichern übernehmen
    }
}

// Auffälligkeiten des Laders, die pruefeRegelstand nicht zeigt: abgelehnte Einbettung
// ohne installierte Fassung gleicher Kennung, ersetzte Prüfsumme, nicht belegtes
// Kennzeichen „mitgeliefert“.
void Regelstandabgleich::meldeAuffaelligkeiten(const Veranstaltung &v, const QSet<Verband> &behandelt)
{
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
            m_geaendert = true; // berichtigte Prüfsumme bzw. Kennzeichen beim nächsten Speichern übernehmen
        }
    }
}

// Abgeschlossene Turniere aus einem Programmstand, der nicht Angetretene noch mitzählte.
void Regelstandabgleich::meldeNichtAngetretene(const Veranstaltung &v)
{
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
        m_geaendert = true; // beim Speichern als gesehen vermerkt
    }
}

} // namespace tz
