#include "fenstertitel.h"

#include <QCoreApplication>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

QString auswahltitel() { return Texte::tr("Tanzturnier %1 – Veranstaltung wählen").arg(QCoreApplication::applicationVersion()); }

QString fenstertitel(const QString &titel, bool nurAnsicht)
{
#ifdef Q_OS_MACOS
    // Mac-üblich: nur der Dokumentname, dazu das Dokumentsymbol; Version im Über-Dialog.
    return (titel.isEmpty() ? QStringLiteral("Tanzturnier") : titel) + (nurAnsicht ? Texte::tr(" – nur Ansicht") : QString())
           + QStringLiteral("[*]");
#else
#ifdef Q_OS_WIN
    const QString appTitel = QStringLiteral("Tanzturnier"); // Version im Über-Dialog
#else
    const QString appTitel = QStringLiteral("Tanzturnier %1").arg(QCoreApplication::applicationVersion());
#endif
    QString ganz = titel.isEmpty() ? appTitel + QStringLiteral("[*]")
                                   : appTitel + QStringLiteral(" – %1[*]").arg(titel);
    if (nurAnsicht)
        ganz.replace(QStringLiteral("[*]"), Texte::tr(" – Arbeitsplatz (nur Ansicht)[*]"));
    return ganz;
#endif
}

} // namespace tz
