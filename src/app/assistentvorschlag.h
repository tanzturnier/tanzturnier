// Vorschläge des KI-Assistenten (ADR-37): eigener Typ, nie eine Veranstaltung. Der Assistent
// legt sie an und ändert sie; übernehmen, zurücknehmen und verwerfen kann der Mensch.
//
// Sie liegen in „<name>.assistent“ neben der Veranstaltungsdatei und überstehen einen Neustart.
#pragma once

#include "assistentvorbereitung.h"
#include "videovorlage.h"

#include <QDateTime>
#include <QList>
#include <QString>

namespace tz {

struct Videovorschlag {
    enum class Stand { Offen, Uebernommen };
    QString kennung; // „v3“
    QString name;    // vom Assistenten, gesäubert
    QString notiz;   // was er dem Anwender sagt, gesäubert
    QString grundlage; // Kennung der Vorlage, aus der er entstand; leer = Auslieferungszustand
    QDateTime zeit;    // letzte Änderung
    Stand stand = Stand::Offen;
    Videovorlage vorlage;   // mit Marken statt verdeckter Texte
    Videovorlage vorher;    // die Grundlage beim Anlegen, ebenso
    QStringList originale;  // Texte zu den Marken; gehen nie an den Assistenten
    QString uebernommenAls; // Kennung in der Veranstaltung

    // Mit den Originaltexten, für den Menschen und für die Veranstaltung.
    Videovorlage fertig() const;
    Videovorlage fertigVorher() const;
};

class Vorschlagspeicher {
public:
    static constexpr int kOffenHoechstens = 20, kUebernommenHoechstens = 20;
    static constexpr qsizetype kBytesHoechstens = 100 * 1024 * 1024;

    // Leerer Pfad: nur im Speicher. `mitnehmen`: der bisherige Inhalt zieht an den neuen Ort.
    void oeffne(const QString &veranstaltungspfad, const QString &veranstaltung, bool mitnehmen = false);
    static QString datei(const QString &veranstaltungspfad);

    const QList<Videovorschlag> &alle() const { return m_alle; }
    const Videovorschlag *finde(const QString &kennung) const;
    const QList<Vorbereitungsvorschlag> &vorbereitungen() const { return m_vorbereitungen; }
    const Vorbereitungsvorschlag *findeVorbereitung(const QString &kennung) const;
    // Beide Arten zusammen: Nummern und Obergrenzen gelten gemeinsam.
    bool leer() const { return m_alle.isEmpty() && m_vorbereitungen.isEmpty(); }
    int offene() const;
    bool legeAn(Videovorschlag &v, QString *fehler); // vergibt die Kennung
    bool legeAn(Vorbereitungsvorschlag &v, QString *fehler);
    bool ersetze(const Videovorschlag &v); // speichert
    bool ersetze(const Vorbereitungsvorschlag &v);
    bool entferne(const QString &kennung);
    bool gespeichert() const { return m_gespeichert; } // false: Ordner nicht beschreibbar

private:
    void speichere();
    bool platz(QString *fehler) const;
    void kuerze(); // Übernommenes bleibt für „Rückgängig“, aber nicht ewig

    QString m_pfad, m_veranstaltung;
    QList<Videovorschlag> m_alle;
    QList<Vorbereitungsvorschlag> m_vorbereitungen;
    int m_naechste = 1;
    bool m_gespeichert = true;
};

// --- Nur vom Knopf „Übernehmen“ und „Rückgängig“ aufzurufen ---------------------
// Hängt den Vorschlag als neue Vorlage an, wählt sie nicht aus und trägt es ins Protokoll ein.
// Liefert die Kennung der neuen Vorlage, leer mit Grund in `fehler`.
QString uebernimmVideovorschlag(Veranstaltung &v, const Videovorschlag &vorschlag, QString *fehler);
// Entfernt die übernommene Vorlage, solange sie niemand geändert oder gewählt hat.
bool nimmVideovorschlagZurueck(Veranstaltung &v, const Videovorschlag &vorschlag, QString *fehler);

} // namespace tz
