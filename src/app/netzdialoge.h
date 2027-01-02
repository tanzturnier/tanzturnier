// Oberfläche des Netzbetriebs (Stufe 2a): Menü „Netzwerk“, Ampel in der
// Statusleiste, Bereitstellung (von selbst, sobald eine gespeicherte
// Veranstaltung offen ist; Fenster mit Adresse, QR-Code, Fingerabdruck),
// Suchen und Verbinden (ohne Kopplungscode, außer eingeschaltet),
// Netzwerkstatus. Die Logik liegt in netzbetrieb.h; hier nur Dialoge und die
// Anbindung an das Hauptfenster (Arbeitsplatz = nur Ansicht).
//
// Bewusst NICHT in 2a (kommt in 2b): Bearbeiten vom Arbeitsplatz, Turnier
// exklusiv öffnen, Sperren, Offline-Weiterwerten, „Hauptrechner werden …“.
#pragma once

#include "netzbetrieb.h"
#include "selbstbereitstellung.h"

#include <QObject>
#include <QPointer>

#include <functional>

class QAction;
class QDialog;
class QToolButton;

namespace tz {

class Bereitstellungsfenster;
class Hauptfenster;
class Kurztext;
class Netzpruefliste;
class Suchfenster;

class NetzAnbindung final : public QObject {
    Q_OBJECT
public:
    explicit NetzAnbindung(Hauptfenster *fenster);

    // Legt den Netzbetrieb beim ersten Gebrauch an (Einstellungen aus dem
    // AppData-Ordner und den Programmschaltern, --netzprotokoll PFAD).
    Netzbetrieb *betrieb();
    bool hatBetrieb() const { return m_betrieb != nullptr; }
    // Selbsttest: eingespeister Netzbetrieb (In-Speicher-Netz, eigene Ports).
    void setzeBetrieb(Netzbetrieb *b);

    // Ersatz für Dialoge (Selbsttest). Leer = echte Dialoge.
    std::function<bool(const QString &titel, const QString &text)> rueckfrage;
    std::function<QString(const QString &titel, const QString &text)> eingabe;
    std::function<void(const QString &titel, const QString &text)> hinweis;

    // Ohne Dialog: offene, gespeicherte Veranstaltung bereitstellen.
    bool bereitstellen(QString *meldung = nullptr);
    // Ablauf „Verbinden“: Fingerabdruck beim ersten Mal still anheften (nur
    // ein GEÄNDERTER wird bestätigt), ohne Code verbinden; verlangt der
    // Hauptrechner einen Code, wird er erfragt.
    bool verbindeMit(const Netzziel &ziel, const QString &kopplungscode = {});
    // Verbindung trennen bzw. Bereitstellung beenden; Arbeitsplatz verlässt
    // die Nur-Ansicht (zurAuswahl: danach die Auswahl der Veranstaltungen).
    void beenden(bool zurAuswahl = true);
    // Fragt nach, wenn Eingaben dieses Arbeitsplatzes nur im Arbeitsspeicher stehen (R5-NP-2).
    bool darfEnden();

    // Von selbst bereitstellen (Nutzervorgabe 2026-12-20). Im Selbsttest und
    // mit TANZTURNIER_KEIN_NETZ=1 aus, bis setzeAutomatik(true).
    void setzeAutomatik(bool an);
    bool automatik() const;
    void pruefeAutomatik();
    // Startauswahl: Netzsuche von selbst, Funde als Einträge (Nutzervorgabe
    // 2026-12-20). Unabhängig davon, ob eigene Veranstaltungen automatisch
    // bereitgestellt werden.
    void setzeNetzsuche(bool an);
    void pruefeNetzsuche();

    void bereitstellenDialog();
    void suchenDialog();
    void adresseVonHand(); // fragt nach der Adresse und verbindet
    void statusDialog();
    // Prüfliste der nicht übertragenen Eingaben (2026-12-21, prueflistedialog.cpp):
    // je Eintrag Bereich, Zeit, Rechner und Vergleich mit dem aktuellen Stand;
    // „Übernehmen …“ holt die Sperre des Bereichs und geht über den normalen
    // Auftragsweg, „Verwerfen …“ legt die Datei mit Vermerk beiseite.
    void prueflisteDialog();
    QDialog *offenePruefliste() const;
    // Anzahl offener Einträge (für den Netzwerkstatus).
    int prueflisteAnzahl();
    QToolButton *statusAnzeige() const { return m_anzeige; }
    QDialog *offenerSuchdialog() const;
    // Fenster, zu dem Dialoge und Meldungen gehören; Vorgabe ist das Hauptfenster.
    // Das Check-in-Programm hält es verborgen (checkinplatz.h).
    void setzeDialogeltern(QWidget *w) { m_eltern = w; }
    bool fragtOderMeldet() const { return m_meldungOffen; }
    QDialog *offenerBereitstellungsdialog() const;

private:
    friend class Bereitstellungsfenster;
    friend class Netzstatusfenster;
    friend class Suchfenster;

    void baueMenue();
    void baueStatusleiste();
    void verbindeFenster();
    void verknuepfen();
    void verknuepfeStand();
    void verknuepfeFehlendes();
    void verknuepfeUnterbrochenes();
    void verknuepfeSperren();
    void verknuepfeUebernahme();
    void verknuepfeStartgeld();
    void verknuepfeCheckin();
    void verknuepfeVerbindung();
    // `was` nennt, was älter ist oder fehlt, falls dieser Rechner inzwischen selbst Hauptrechner ist.
    void meldeAelter(const QString &text, const QString &was);
    SelbstBereitstellung::Umgebung selbstUmgebung();
    void zustandAnzeigen();
    void meldeAbloesung();
    void zeigeVerwaist();
    void zeigeRuhe();
    void empfangen(const Veranstaltung &v);
    void fehlerMelden(Netzbetrieb::Fehlerart art, const QString &text);
    void sondiert(const Netzziel &z);
    void frageFreigabe(const QString &rechner, const QString &name);
    bool frage(const QString &titel, const QString &text);
    QString frageText(const QString &titel, const QString &text);
    void meldeUngesichert(const QString &grund);
    void melde(const QString &titel, const QString &text, bool modal = true);
    QString sperrenText() const;

    QWidget *eltern() const;

    Hauptfenster *m_fenster;
    QPointer<QWidget> m_eltern;
    QAction *m_nurCheckin = nullptr;
    QPointer<Netzbetrieb> m_betrieb;
    QToolButton *m_anzeige = nullptr;
    QAction *m_bereitstellen = nullptr;
    QAction *m_suchen = nullptr;
    QAction *m_beenden = nullptr;
    QAction *m_status = nullptr;
    QPointer<Suchfenster> m_suche;
    QPointer<Bereitstellungsfenster> m_bereit;
    QPointer<QDialog> m_statusDlg;
    QPointer<Kurztext> m_sperrenStatus;
    SelbstBereitstellung *m_selbst = nullptr;
    Netzpruefliste *m_pruefliste = nullptr;
    Netzziel m_letztesZiel;
    QString m_letzterCode; // nur im Speicher, für „erneut verbinden“
    bool m_meldungOffen = false; // keine gestapelten Fehlerdialoge
    bool m_netzsuche = true;
    bool m_ungesichert = false; // schon gemeldet, dass der Hauptrechner nicht speichert
    bool m_abgeloest = false, m_loesteAb = false; // schon gemeldet
    QAction *m_vonSelbstAktion = nullptr;
    QAction *m_codeAktion = nullptr;
};

} // namespace tz
