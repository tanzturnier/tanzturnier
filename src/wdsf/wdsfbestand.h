// Bestand der WDSF für den Betrieb ohne Internet: alle aktiven Personen mit
// ihren Lizenzen und alle aktiven Paare, in einem Zug heruntergeladen
// (person/export, couple/export) und auf dem Rechner abgelegt. Dazu die
// Lizenzprüfung der Starter und Offiziellen einer Veranstaltung gegen diesen
// Bestand oder gegen Einzelabrufe (docs/schnittstelle-wdsf.md Abschnitt 7).
// Nur lesend.
#pragma once

#include "wdsfclient.h"

#include "kern/modell.h"

#include <QDateTime>
#include <QHash>
#include <QObject>

namespace tz {

struct WdsfBestand {
    // Wie lange ein heruntergeladener Bestand gilt. Danach ist er neu zu holen.
    static constexpr int gueltigTage = 7;

    QDateTime stand; // Zeitpunkt des Abrufs
    // true = alle aktiven Personen und Paare (Export): Wer fehlt, ist nicht
    // aktiv. false = nur einzeln abgefragte Einträge mit Status, Ablauf und
    // Sperren (Onlineprüfung).
    bool vollstaendig = true;
    QList<WdsfPerson> personen;
    QList<WdsfPaar> paare;

    bool leer() const { return personen.isEmpty() && paare.isEmpty(); }
    QDate gueltigBis() const { return stand.isValid() ? stand.date().addDays(gueltigTage) : QDate(); }
    bool abgelaufen(const QDate &heute = QDate::currentDate()) const { return !stand.isValid() || heute > gueltigBis(); }

    void indiziere(); // nach jedem Ändern der Listen
    const WdsfPerson *person(int min) const;
    const WdsfPaar *paar(const QString &id) const;
    const WdsfPaar *paar(int minHerr, int minDame) const; // Reihenfolge egal
    // Paare, deren beide Namen passen (Vor- und Nachname, Schreibweise und Reihenfolge egal).
    QList<const WdsfPaar *> paareMitNamen(const QString &vornameA, const QString &nachnameA, const QString &vornameB,
                                          const QString &nachnameB) const;
    // Suche über Name, MIN oder Paarkennung; alle Wörter müssen vorkommen.
    QList<const WdsfPerson *> suchePersonen(const QString &text, int hoechstens = 200) const;
    QList<const WdsfPaar *> suchePaare(const QString &text, int hoechstens = 200) const;

private:
    QHash<int, int> m_personNachMin;
    QHash<QString, int> m_paarNachId;
    QHash<quint64, int> m_paarNachMin;
};

// Ablage auf dem Rechner (eine Datei für alle Veranstaltungen, gepackt).
QString wdsfBestandDatei();
bool speichereWdsfBestand(const WdsfBestand &b, const QString &datei, QString *fehler = nullptr);
bool ladeWdsfBestand(WdsfBestand &b, const QString &datei, QString *fehler = nullptr);

// Lädt den ganzen Bestand: zwei Abrufe.
class WdsfBestandLader : public QObject {
    Q_OBJECT
public:
    explicit WdsfBestandLader(WdsfClient *client, QObject *eltern = nullptr);
    void lade();
    const WdsfBestand &bestand() const { return m_bestand; }
signals:
    void fortschritt(const QString &text);
    void fertig(bool ok, const QString &fehler);

private:
    WdsfClient *m_client;
    WdsfBestand m_bestand;
    int m_lauf = 0;
};

// --- Lizenzprüfung -----------------------------------------------------------

enum class WdsfBefundstufe { InOrdnung, Hinweis, Fehler };
struct WdsfLizenzbefund {
    int turnierId = 0;
    int starterId = 0, startnummer = 0; // Starter
    int wertungsrichterId = 0, funktionaerId = 0; // Offizielle
    QString wer, rolle;
    WdsfBefundstufe stufe = WdsfBefundstufe::InOrdnung;
    QStringList texte;
    // Im Bestand gefunden und bei uns noch leer: Vorschlag zum Eintragen.
    QString paarId;
    int minHerr = 0, minDame = 0;
    bool hatVorschlag() const { return !paarId.isEmpty() || minHerr > 0 || minDame > 0; }
};
struct WdsfLizenzpruefung {
    QList<WdsfLizenzbefund> befunde;
    int geprueft = 0, fehler = 0, hinweise = 0, vorschlaege = 0;
    int teams = 0; // Formationen: nicht prüfbar, der Bestand führt keine Teams
};
// Die WDSF-Turniere der Veranstaltung (alle, oder nur `turnierIds`).
QList<int> wdsfTurniereZurPruefung(const Veranstaltung &v, const QList<int> &turnierIds = {});
// Prüft Paare, Solisten, Wertungsrichter, Chairperson und DJs dieser Turniere.
WdsfLizenzpruefung pruefeWdsfLizenzen(const Veranstaltung &v, const QList<int> &turnierIds, const WdsfBestand &b);
// Gehört der Name zur Person der WDSF? Verglichen wird der Nachname ohne Akzente und
// Groß-/Kleinschreibung; ist einer der Namen leer, gibt es nichts zu beanstanden.
bool wdsfNamePasst(const WdsfPerson &p, const QString &name);
// Trägt die Vorschläge ein, nur in leere Felder. Rückgabe: geänderte Starter.
int ergaenzeWdsfKennungen(Veranstaltung &v, const WdsfLizenzpruefung &p);

// Onlineprüfung: fragt jede Person und jedes Paar der Turniere einzeln ab und
// liefert sie als Bestand mit `vollstaendig == false`.
class WdsfLizenzabruf : public QObject {
    Q_OBJECT
public:
    explicit WdsfLizenzabruf(WdsfClient *client, QObject *eltern = nullptr);
    void lade(const Veranstaltung &v, const QList<int> &turnierIds);
    const WdsfBestand &bestand() const { return m_bestand; }
signals:
    void fortschritt(int erledigt, int gesamt);
    void fertig(bool ok, const QString &fehler);

private:
    void einer(bool ok, const WdsfFehler &f, int lauf);
    WdsfClient *m_client;
    WdsfBestand m_bestand;
    int m_lauf = 0, m_offen = 0, m_gesamt = 0;
    QString m_fehler;
};

} // namespace tz
