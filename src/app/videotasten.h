#pragma once

// Tastenkürzel der Einblendungen im Steuerfenster der Videoausgabe: Vorgaben,
// eigene Belegung je Rechner und der Dialog dafür (docs/videoausgabe.md).

#include "videoausgabe.h"

#include <QDialog>
#include <QHash>
#include <QKeySequence>
#include <QList>
#include <QString>

class QKeySequenceEdit;
class QLabel;
class QPushButton;

namespace tz {

// Thematische Gruppen der Knöpfe. Steuerfenster, Tastendialog, Bedienseite und
// Adressliste der Fernsteuerung zeigen alle diese Ordnung.
struct Videoknopfgruppe {
    QString name;
    QList<Videobild> bilder;
};
QList<Videoknopfgruppe> videoknopfgruppen();
QLabel *videogruppentitel(const QString &name); // kleine Überschrift über einer Gruppe

// Alle Einblendungen in der Reihenfolge der Knöpfe.
QList<Videobild> videoknopfbilder();

using Videotasten = QHash<Videobild, QKeySequence>; // leer = keine Taste

// Buchstaben aus dem Namen der Einblendung, je Sprache der Oberfläche.
Videotasten vorgegebeneVideotasten();
Videotasten ladeVideotasten();
void speichereVideotasten(const Videotasten &t); // die Vorgabe wird nicht gespeichert, sie folgt der Sprache

// Kurz für den Knopf: „T“, „⇧P“.
QString kurztaste(const QKeySequence &k);
// Warum die Belegung nicht geht (doppelt oder vom Fenster selbst gebraucht); leer = in Ordnung.
QString videotastenfehler(const Videotasten &t);

class Videotastendialog : public QDialog {
    Q_OBJECT
public:
    explicit Videotastendialog(const Videotasten &t, QWidget *eltern = nullptr);
    Videotasten tasten() const;

private:
    void setze(const Videotasten &t);
    void pruefe();
    QHash<Videobild, QKeySequenceEdit *> m_felder;
    QLabel *m_fehler;
    QPushButton *m_ok;
};

} // namespace tz
