#include "webstand.h"

#include <QCoreApplication>
#include <QDir>
#include <QLocale>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

QString zeitpunkt(const QDateTime &wann, const QDate &heute)
{
    if (!wann.isValid())
        return {};
    return wann.date() == heute ? QLocale().toString(wann.time(), QLocale::ShortFormat) : QLocale().toString(wann, QLocale::ShortFormat);
}

QString text(const Weblage &l, bool fehler, bool angehalten, const QString &zeit)
{
    if (l.laeuft)
        return Texte::tr("Webseiten: werden aktualisiert …");
    if (angehalten)
        return Texte::tr("Webseiten: angehalten (andere Datei)");
    if (fehler && !l.hochladen)
        return Texte::tr("Webseiten: nicht aktualisiert!");
    if (fehler)
        return zeit.isEmpty() ? Texte::tr("Webseiten: nicht im Netz!") : Texte::tr("Webseiten: im Netz noch Stand %1!").arg(zeit);
    if (zeit.isEmpty())
        return l.hochladen ? Texte::tr("Webseiten: noch nicht im Netz") : Texte::tr("Webseiten: noch kein Export");
    return l.hochladen ? Texte::tr("Im Netz: Stand %1").arg(zeit) : Texte::tr("Webseiten: Stand %1").arg(zeit);
}

} // namespace

std::optional<Webanzeige> webanzeige(const Weblage &l, const QDate &heute)
{
    if (!l.live && (!l.hochladen || l.ergebnis.isEmpty()))
        return {};
    const bool fehler = !l.ok && !l.laeuft;
    const bool angehalten = l.live && l.andereDatei;
    return Webanzeige{.text = text(l, fehler, angehalten, zeitpunkt(l.hochladen ? l.imNetz : l.zuletztOk, heute)),
                      .hinweis = angehalten ? Texte::tr("Bisher kamen die Webseiten aus %1. Aus dieser Datei gehen sie erst nach „Jetzt "
                                                        "aktualisieren“ ins Netz.")
                                                  .arg(QDir::toNativeSeparators(l.bisherigeDatei))
                                            : l.ergebnis,
                      .fehler = fehler};
}

} // namespace tz
