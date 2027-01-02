// Dialog „Displays …“ auf der Seite „Zeitplan“ (docs/zeitplan.md, Schritt 4):
// Adressen der Zeitplan-Displays, Hinweistexte, Logo und Sponsoren.
//
// Hinweistexte stehen in der Veranstaltung. Die Bilder bleiben auf diesem
// Rechner: gemerkt werden nur ihre Pfade (QSettings, je Veranstaltung), wie
// beim Logo des Webseiten-Exports.
#pragma once

#include "kern/modell.h"

#include <QByteArray>
#include <QDialog>
#include <QStringList>

#include <vector>

class QCheckBox;
class QDateTimeEdit;
class QLabel;
class QLineEdit;
class QListWidget;
class QVBoxLayout;

namespace tz {

struct Anzeigebilder {
    QString logo;           // Dateipfad, leer = keins
    QStringList sponsoren;  // höchstens kMaxSponsoren
    bool operator==(const Anzeigebilder &) const = default;
};
inline constexpr int kMaxSponsoren = 8;

// Ohne Kennung (noch nie gespeicherte Veranstaltung) leer bzw. ohne Wirkung.
Anzeigebilder ladeAnzeigebilder(const Veranstaltung &v);
void speichereAnzeigebilder(const Veranstaltung &v, const Anzeigebilder &b);
// Inhalt der Bilddatei; leer mit Grund, wenn sie fehlt, kein PNG, JPEG, GIF
// oder WebP ist oder größer als 5 MB.
QByteArray leseAnzeigebild(const QString &pfad, QString *grund = nullptr);

class DisplaysDialog : public QDialog {
    Q_OBJECT
public:
    // `adresse`: „http://192.168.1.10:8090“, leer = Webserver läuft nicht.
    DisplaysDialog(const Veranstaltung &v, const QString &adresse, const Anzeigebilder &bilder, QWidget *eltern = nullptr);
    std::vector<Zeitplanhinweis> hinweise() const;
    Anzeigebilder bilder() const;

    // Für den Selbsttest
    QLineEdit *text(int zeile) const { return m_zeilen[static_cast<std::size_t>(zeile)].text; }

private:
    struct Zeile {
        QLineEdit *text, *en;
        QCheckBox *endet;
        QDateTimeEdit *bis;
    };
    void baueAdressen(const Veranstaltung &v, const QString &adresse, QVBoxLayout *layout);
    static Zeile baueZeile(int z, const Zeitplanhinweis &h, const Veranstaltung &v, QWidget *texte);
    void baueHinweise(const Veranstaltung &v, QVBoxLayout *layout);
    void baueBilder(const Veranstaltung &v, const Anzeigebilder &bilder, QVBoxLayout *layout);
    QStringList waehleBilder(bool mehrere);
    void pruefe();

    std::vector<Zeile> m_zeilen;
    QLineEdit *m_logo;
    QListWidget *m_sponsoren;
    QLabel *m_fehler;
};

} // namespace tz
