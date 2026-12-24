// „Hilfe → Lizenzen Dritter …“: Lizenztexte der mitgelieferten fremden
// Bestandteile (eingebettet aus lizenzen/, Übersicht lizenzen/inhalt.tsv).
#pragma once

#include <QDialog>

class QListWidget;
class QPlainTextEdit;

namespace tz {

struct Drittlizenz {
    QString datei; // in :/lizenzen/
    QString bestandteil;
    QString lizenz;
    QString plattformen;
};
// Einträge für diese Plattform, deren Text eingebettet ist.
QList<Drittlizenz> drittlizenzen();
QString drittlizenzText(const QString &datei);

class LizenzenDialog : public QDialog {
    Q_OBJECT
public:
    explicit LizenzenDialog(QWidget *eltern = nullptr);

    QListWidget *liste() const { return m_liste; } // für den Selbsttest
    QPlainTextEdit *text() const { return m_text; }

private:
    QListWidget *m_liste;
    QPlainTextEdit *m_text;
};

} // namespace tz
