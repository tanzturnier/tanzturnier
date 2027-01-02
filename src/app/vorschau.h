// Druckvorschau: der einzige Weg zum Drucker und zur PDF-Datei.
//
// Jeder Druckweg im Programm (Dialog „Listen drucken“, Menü „Drucken“,
// Knöpfe auf den Seiten, Turnierfenster) baut die Dokumente und ruft
// `zeigeVorschau`. Erst in der Vorschau wird gedruckt oder als PDF
// gespeichert: Blättern, Zoom, Format hoch/quer, Drucken …, Als PDF speichern ….
#pragma once

#include "druck/druck.h"

#include <QDialog>
#include <QList>
#include <QPageLayout>

#include <functional>

class QPrinter;
class QPrintPreviewWidget;
class QLabel;
class QAction;
class QShortcut;
class QToolBar;
class QVBoxLayout;

namespace tz {

// Wie jemand zur Vorschau kommt: nur ansehen, oder drucken. Auch beim Drucken steht die Vorschau davor;
// „Drucken …“ ist dann vorgewählt, und die Eingabetaste öffnet den Druckdialog.
enum class Vorschauweg { Ansehen, Drucken };

class Vorschau : public QDialog {
    Q_OBJECT
public:
    // `vorschlag`: Dateiname (ohne Ordner) für „Als PDF speichern“, `ordner`: Startordner.
    Vorschau(const QList<Dokument> &dokumente, const QString &vorschlag, const QString &ordner,
             QWidget *eltern = nullptr, Vorschauweg weg = Vorschauweg::Ansehen);
    ~Vorschau() override;

    // Ohne Dialoge (Selbsttest): Ausrichtung umstellen, als PDF schreiben.
    void setzeQuer(bool quer);
    bool quer() const { return m_quer; }
    QString pdfStart() const; // Vorgabe für „Als PDF speichern“, immer mit Ordner
    int speichereAls(const QString &pfad, QString *fehler = nullptr) const;
    bool druckeAuf(QPrinter &drucker) const; // „Drucken“ nach dem Druckdialog
    const QList<Dokument> &dokumente() const { return m_dok; }
    QPageLayout seitenlayout() const;   // Blatt des Druckers (Selbsttest: eigene Blattgröße)
    int seiten() const;
    bool druckenVorgewaehlt() const; // die Eingabetaste druckt

private:
    void stelleBlattEin();
    void baueLeiste(QToolBar *leiste, Vorschauweg weg);
    void baueLage(QToolBar *leiste);
    void zeigeWarnungen(QVBoxLayout *layout);
    void drucken();
    void alsPdf();
    void aktualisiereSeite();

    QList<Dokument> m_dok;
    QString m_vorschlag, m_ordner;
    bool m_quer = false;
    QPrinter *m_drucker;
    QPrintPreviewWidget *m_widget;
    QLabel *m_seite;
    QAction *m_hoch, *m_querAktion;
    QShortcut *m_eingabe = nullptr;
};

// Einziger Einstieg aller Druckwege. Ist `vorschauAbfangen` gesetzt
// (Selbsttest), wird statt des Fensters diese Funktion gerufen. `geheim`: zeigt PINs, im
// Bild eines Fehlerberichts bleibt das Fenster schwarz.
void zeigeVorschau(const QList<Dokument> &dokumente, QWidget *eltern, const QString &vorschlag = QString(),
                   const QString &ordner = QString(), bool geheim = false, Vorschauweg weg = Vorschauweg::Ansehen);
std::function<void(const QList<Dokument> &)> &vorschauAbfangen();

// Dateiname für eine PDF aus den Dokumenten ("Startliste – Hgr. C Standard.pdf").
QString pdfVorschlag(const QList<Dokument> &dokumente);

} // namespace tz
