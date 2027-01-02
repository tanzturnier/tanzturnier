#include "speicherziel.h"

#include "kern/modell.h"
#include "ordner.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

QString waehleSpeicherziel(QWidget *eltern, const Veranstaltung &v, const QString &offen, const std::function<QString()> &ablage)
{
    // Der Dialog zeigt den Ordner aller Veranstaltungen; den eigenen Unterordner legt das Programm an.
    const QString vorschlag = offen.isEmpty()
                                  ? ordner::freierPfad(ablage(), QString::fromStdString(v.titel),
                                                       QString::fromStdString(v.datumVon))
                                  : offen;
    const QString start = QDir(ordner::ordnerVon(vorschlag)).filePath(QFileInfo(vorschlag).fileName());
    QString pfad = QFileDialog::getSaveFileName(eltern, Texte::tr("Veranstaltung speichern"), start,
                                                Texte::tr("Tanzturnier (*.json)"));
    if (pfad.isEmpty())
        return {};
    if (QFileInfo(pfad).suffix().isEmpty())
        pfad += QStringLiteral(".json");
    if (const QFileInfo ziel(pfad); !ziel.exists() && ziel.absoluteDir() == QDir(ablage())) {
        pfad = ordner::freierPfadFuer(ziel.absolutePath(), ziel.completeBaseName());
        QDir().mkpath(QFileInfo(pfad).absolutePath()); // scheitert es, meldet das Speichern den Fehler
    }
    return pfad;
}

} // namespace tz
