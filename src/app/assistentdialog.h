// Fenster des KI-Assistenten (ADR-37): Einrichtung und Freigaben, Vorschläge ansehen und übernehmen.
#pragma once

#include "assistenteinrichtung.h"
#include "assistentvorschlag.h"
#include "systemfarben.h"

#include <QDateTime>
#include <QDialog>
#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>

class QCheckBox;
class QHBoxLayout;
class QLabel;
class QListWidget;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace tz {

class AssistentAnbindung;

class AssistentDialog final : public QDialog {
    Q_OBJECT
public:
    AssistentDialog(AssistentAnbindung &a, QWidget *eltern);

private:
    struct Programmstand;
    template <typename Lesen> static Programmstand programmstand(const QStringList &dateien, Lesen lies);
    void baueEinleitung(QVBoxLayout *l);
    QWidget *baueBereiche();
    QPushButton *baueAngabenKnopf();
    QWidget *baueEinrichtung();
    QWidget *baueLoslegen();
    void aktualisiere();
    void zeigeClaude(const Programmstand &x, const einrichtung::Programmort &ort);
    void zeigeChatgpt(const Programmstand &x, const einrichtung::Programmort &ort);
    std::pair<QString, Farbrolle> naechsterSchritt(const Programmstand &claude, const Programmstand &chatgpt) const;
    QString verbundenText(const QStringList &da) const;
    static QString neustartText(const Programmstand &claude, const Programmstand &chatgpt);
    void uebernimm(); // Schalter → Rechte
    void verbindeClaude();
    void entferneClaude();
    void verbindeChatgpt();
    void entferneChatgpt();
    void zeigeSchritt3();
    void passeHoeheAn(); // Umbruchtexte brauchen je nach Breite mehr Zeilen
    void resizeEvent(QResizeEvent *e) override;
    void showEvent(QShowEvent *e) override;
    int wunschhoehe() const;
    QWidget *m_inhalt = nullptr, *m_unten = nullptr;
    QScrollArea *m_rolle = nullptr;

    AssistentAnbindung &m_a;
    QCheckBox *m_an, *m_bilder, *m_video, *m_hilfe, *m_vorbereitung;
    QWidget *m_bereiche, *m_einrichtung, *m_loslegen;
    QLabel *m_claude, *m_chatgpt, *m_andere, *m_stand, *m_ort;
    QPushButton *m_verbinden, *m_entfernen, *m_verbindenChatgpt, *m_entfernenChatgpt, *m_wieder, *m_trennen;
    bool m_fuellt = false;
};

class VorschlagDialog final : public QDialog {
    Q_OBJECT
public:
    VorschlagDialog(AssistentAnbindung &a, QWidget *eltern);
    // Liste neu; `kennung` gewählt zeigen, leer = Wahl behalten.
    void aktualisiere(const QString &kennung = {});
    QString gewaehlt() const;

private:
    QVBoxLayout *baueAngaben();
    QHBoxLayout *baueKnoepfe();
    void waehleLogo();
    void verwirf();
    void fuelleListe(const QString &wahl);
    void zeigeProtokoll();
    void merkeGezeigtes();
    void zeigeBedienung(const Videovorschlag *v);
    void baueBildpaare();
    void zeige();
    void zeigeVorbereitung(const Vorbereitungsvorschlag &v);
    void zeichneNaechstes();
    void resizeEvent(QResizeEvent *e) override;
    void tue(bool (AssistentAnbindung::*was)(const QString &, QString *), const QString &titel);
    void uebernimm(bool imEditor);

    struct Bildpaar {
        Videobild einblendung;
        QLabel *vorher, *nachher;
    };

    AssistentAnbindung &m_a;
    QString m_gezeigt;        // Kennung und Zeit des Vorschlags, der zu sehen ist
    QDateTime m_gezeigtZeit;
    QElapsedTimer m_getauscht; // läuft, seit der Assistent ihn unter der Hand ausgetauscht hat
    QListWidget *m_liste;
    QLabel *m_name, *m_notiz, *m_angaben, *m_ergebnis, *m_protokoll;
    QWidget *m_bilder;
    QScrollArea *m_rolle;
    QCheckBox *m_lang;
    QPushButton *m_uebernehmen, *m_editor, *m_logo, *m_verwerfen, *m_rueckgaengig, *m_video;
    QList<Bildpaar> m_paare; // noch zu zeichnen
    QTimer m_zeichner, m_neuBreit;
    int m_bildbreite = 0;
    std::shared_ptr<const Videovorlage> m_vorher, m_nachher;
};

// Der ganze Vorschlag als Seite: Prüfung, neue Turniere, Flächen, Zeitplan (HTML, Eingaben maskiert).
QString vorbereitungsseite(const Veranstaltung &v, const Vorbereitungsvorschlag &x, const Vorbereitungsprobe &p);

// Was sich zwischen Grundlage und Vorschlag unterscheidet, in Sätzen für den Anwender.
QStringList vorschlagsunterschiede(const Videovorlage &vorher, const Videovorlage &nachher);
// Einblendungen, die dadurch anders aussehen; bei einem neuen Stil stehen die wichtigsten für alle.
QList<Videobild> betroffeneEinblendungen(const Videovorlage &vorher, const Videovorlage &nachher);

} // namespace tz
