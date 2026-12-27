// Der KI-Assistent in der Oberfläche (ADR-37, docs/assistent.md): Menü, Rückfrage bei jeder
// neuen Verbindung, Anzeige in der Statuszeile, Vorschläge übernehmen und zurücknehmen.
//
// Aus ab Werk. Solange er aus ist, gibt es weder Sockel noch Zeitgeber noch Datei.
#pragma once

#include "assistentrechte.h"
#include "assistentvorschlag.h"
#include "assistentwerkzeuge.h"

#include "assistent/zugang.h"

#include <QHash>
#include <QObject>
#include <QPointer>

class QAction;
class QMenu;
class QMessageBox;
class QPushButton;

#include <functional>

namespace tz {

class AssistentDialog;
class Hauptfenster;
class VorschlagDialog;

class AssistentAnbindung final : public QObject {
    Q_OBJECT
public:
    explicit AssistentAnbindung(Hauptfenster *fenster);

    void baueMenue(QMenu *hilfe);
    void starte();                 // beim Programmstart: lauscht, wenn der Assistent eingeschaltet ist
    void veranstaltungGewechselt();
    // Erstes Speichern oder „Speichern unter“: Die Vorschläge ziehen mit.
    void veranstaltungUmgezogen(); // aus setzeVeranstaltung

    const Assistentrechte &rechte() const { return m_rechte; }
    // Wirkt sofort. `merken`: in den Rechnereinstellungen ablegen. false = der Zugang ließ sich nicht öffnen.
    bool setzeRechte(const Assistentrechte &r, bool merken = true, QString *fehler = nullptr);
    assistent::Zugang &zugang() { return m_zugang; }
    Vorschlagspeicher &vorschlaege();
    Assistentwerkzeuge &werkzeuge() { return m_werkzeuge; }
    bool nurAnsicht() const;
    bool veranstaltungOffen() const;

    void zeigeEinrichtung();
    void zeigeVorschlaege(const QString &kennung = {});
    AssistentDialog *einrichtung() const;
    VorschlagDialog *vorschlagfenster() const;

    // --- Handlungen des Menschen ------------------------------------------------
    // `gesehen`: Zeit des Vorschlags, den der Mensch vor sich hatte; weicht sie ab, wird nichts übernommen.
    bool uebernimm(const QString &kennung, bool imEditor, QString *fehler, const QDateTime &gesehen = {});
    bool nimmZurueck(const QString &kennung, QString *fehler);
    bool setzeLogo(const QString &kennung, const QString &bilddatei, QString *fehler);
    void verwirf(const QString &kennung);

signals:
    void geaendert(); // Rechte, Verbindungen oder Vorschläge

private:
    Programmlage lage() const;
    void gleicheAb(); // Datei umgezogen, Arbeitsplatz geworden?
    void zeichneInRuhe(const std::function<void()> &tu, qint64 bis);
    void frage();
    void zeigeStatus();
    void meldeAenderung(const QString &kennung);
    void nachAenderungAnVorlagen();
    bool tueVorbereitung(Vorbereitungsvorschlag x, bool uebernehmen, QString *fehler);

    Hauptfenster *m_fenster;
    Assistentrechte m_rechte;
    Vorschlagspeicher m_speicher;
    Assistentwerkzeuge m_werkzeuge;
    assistent::Zugang m_zugang;
    QPushButton *m_status;
    QAction *m_menueVorschlaege = nullptr;
    QHash<int, QPointer<QMessageBox>> m_fragen;
    QPointer<AssistentDialog> m_einrichtung;
    QPointer<VorschlagDialog> m_fensterVorschlaege;
    QString m_pfad, m_kennung; // Stand, zu dem der Speicher gehört
    bool m_nurAnsicht = false;
    qint64 m_naechstesBild = 0; // während einer Videoausgabe höchstens ein Bild je Sekunde
    QList<qint64> m_fragezeiten;
};

} // namespace tz
