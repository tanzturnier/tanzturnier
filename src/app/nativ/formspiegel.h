// Zeigt ein Qt-Formular in Systemelementen (NativFormular). Die Qt-Felder
// bleiben unsichtbar das Modell: Eingaben laufen durch sie und lösen dieselben
// Signale aus wie ein Mensch am Qt-Feld, damit Prüfungen, Rückfragen und
// Netzsperren nur einmal bestehen.
#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

class QJsonArray;
class QDateEdit;
class QLabel;
class QListWidget;
class QWidget;

namespace tz {

class NativFormular;

class FormSpiegel final : public QObject {
public:
    // `gesperrt` fordert einen Sperrbereich an und sagt, ob die Eingabe verworfen wird.
    FormSpiegel(NativFormular *formular, std::function<bool()> gesperrt, QObject *eltern);
    // nullptr, wenn das System keine nativen Formulare hat: Dann gelten die Qt-Felder.
    static FormSpiegel *erzeuge(QWidget *seite, std::function<bool()> gesperrt);

    QWidget *ansicht() const;

    // Seitenüberschrift ins Formular übernehmen, wo es das System verlangt (macOS).
    void ueberschrift(QLabel *kopf);
    void gruppe(const QString &titel, std::function<QString()> fuss = {});
    // QLineEdit, QDateEdit, QTimeEdit, QComboBox, QCheckBox oder QPushButton.
    // `texte` ersetzt die Beschriftung der Auswahleinträge bzw. des Knopfes.
    void feld(const QString &titel, QWidget *w, const QStringList &texte = {}, const QDateEdit *ab = nullptr);
    void ankreuzliste(QListWidget *liste); // ein Schalter je Eintrag
    void hinweis(const QLabel *text);      // Eigenschaft „warnung“ färbt; leer = keine Zeile

    void spiegele(); // Stand der Qt-Felder in die Anzeige

private:
    struct Feld {
        QString titel;
        QWidget *w;
        QStringList texte;
        const QDateEdit *ab;
    };
    struct Gruppe {
        QString titel;
        std::function<QString()> fuss;
        QList<int> felder;
    };
    void spiegleFeld(int i, QJsonArray &felder) const;
    void geaendert(const QString &id, const QString &wert);
    void verlassen(const QString &id);
    void gedrueckt(const QString &id);
    QWidget *widget(const QString &id) const;

    NativFormular *m_formular;
    std::function<bool()> m_gesperrt;
    QString m_ueberschrift;
    QString m_bearbeitet; // Feld mit Eingabe, noch nicht verlassen
    QList<Feld> m_felder;
    QList<Gruppe> m_gruppen;
};

} // namespace tz
