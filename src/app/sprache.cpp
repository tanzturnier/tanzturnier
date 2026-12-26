#include "sprache.h"

#include <QActionGroup>
#include <QCoreApplication>
#include <QFile>
#include <QLibraryInfo>
#include <QMenu>
#include <QMessageBox>
#include <QSettings>
#include <QTranslator>

namespace tz {

namespace {

constexpr auto kSchluessel = "oberflaeche/sprache";
Oberflaechensprache g_aktiv = Oberflaechensprache::Deutsch;

Oberflaechensprache ausKennung(const QString &k)
{
    return k == QLatin1String("en") ? Oberflaechensprache::Englisch : Oberflaechensprache::Deutsch;
}

QString kennung(Oberflaechensprache s)
{
    return s == Oberflaechensprache::Englisch ? QStringLiteral("en") : QStringLiteral("de");
}

} // namespace

Oberflaechensprache gewaehlteSprache()
{
    if (const QString u = qEnvironmentVariable("TANZTURNIER_SPRACHE"); !u.isEmpty())
        return ausKennung(u);
    return ausKennung(QSettings().value(QLatin1String(kSchluessel)).toString());
}

void setzeGewaehlteSprache(Oberflaechensprache s)
{
    QSettings().setValue(QLatin1String(kSchluessel), kennung(s));
}

bool englischVerfuegbar() { return QFile::exists(QStringLiteral(":/i18n/tanzturnier_en.qm")); }

Oberflaechensprache aktiveSprache() { return g_aktiv; }

void richteSpracheEin(Oberflaechensprache s)
{
    static QTranslator programm, qt;
    QCoreApplication::removeTranslator(&programm);
    QCoreApplication::removeTranslator(&qt);
    g_aktiv = s;
    if (s == Oberflaechensprache::Englisch) {
        // Qts eigene Texte sind im Original englisch.
        if (programm.load(QStringLiteral(":/i18n/tanzturnier_en.qm"))) {
            QCoreApplication::installTranslator(&programm);
        } else {
            qWarning("Englische Übersetzung (tanzturnier_en.qm) ist nicht eingebaut; die Oberfläche bleibt deutsch.");
            g_aktiv = Oberflaechensprache::Deutsch;
        }
    }
    if (g_aktiv == Oberflaechensprache::Deutsch) {
        // Auch Qts eigene Texte (Standardknöpfe wie „Schließen“, Kontextmenüs,
        // Dateidialoge) deutsch. Eingebettet über src/app/CMakeLists.txt; sonst
        // aus dem Übersetzungsordner von Qt.
        if (qt.load(QStringLiteral(":/i18n/qtbase_de.qm"))
            || qt.load(QLocale(QLocale::German), QStringLiteral("qtbase"), QStringLiteral("_"),
                       QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
            QCoreApplication::installTranslator(&qt);
        else
            qWarning("Deutsche Qt-Übersetzung (qtbase_de.qm) nicht gefunden; Qt-Standardtexte bleiben englisch.");
    }
    // Formate folgen der Sprache. Passt das System zur Sprache (z. B. de_AT,
    // en_US), gelten dessen Einstellungen.
    const QLocale system = QLocale::system();
    QLocale::setDefault(system.language() == anzeigeLocale().language() ? system : anzeigeLocale());
}

QLocale anzeigeLocale()
{
    return g_aktiv == Oberflaechensprache::Englisch ? QLocale(QLocale::English, QLocale::UnitedKingdom)
                                                    : QLocale(QLocale::German, QLocale::Germany);
}

QString datumsmuster(const QString &deutsch)
{
    if (g_aktiv == Oberflaechensprache::Deutsch)
        return deutsch;
    QString m = deutsch;
    m.replace(QStringLiteral("dd.MM.yyyy"), QStringLiteral("d MMM yyyy"));
    m.replace(QStringLiteral("dd.MM."), QStringLiteral("d MMM"));
    m.replace(QStringLiteral("d."), QStringLiteral("d")); // „d. MMMM“ → „d MMMM“
    return m;
}

void baueSprachmenue(QMenu *menue, QWidget *fenster, const std::function<bool()> &sofort)
{
    // Beide Sprachen im Namen und Sprachnamen in der eigenen Sprache, damit
    // man auch aus einer fremden Oberfläche zurückfindet.
    QMenu *m = menue->addMenu(QStringLiteral("Sprache / Language"));
    m->setObjectName(QStringLiteral("sprachmenue"));
    auto *gruppe = new QActionGroup(m);
    const auto eintrag = [&](const QString &text, Oberflaechensprache s) {
        QAction *a = m->addAction(text);
        a->setCheckable(true);
        a->setChecked(gewaehlteSprache() == s);
        a->setData(kennung(s));
        gruppe->addAction(a);
        QObject::connect(a, &QAction::triggered, fenster, [s, fenster, sofort] {
            if (s == gewaehlteSprache())
                return;
            setzeGewaehlteSprache(s);
            if (s == aktiveSprache() || (sofort && sofort()))
                return;
            QMessageBox::information(fenster, QStringLiteral("Sprache / Language"),
                                     QStringLiteral("Die Sprache wechselt beim nächsten Programmstart.\n\n"
                                                    "The language changes the next time the program starts."));
        });
        return a;
    };
    eintrag(QStringLiteral("Deutsch"), Oberflaechensprache::Deutsch);
    eintrag(QStringLiteral("English"), Oberflaechensprache::Englisch)
        ->setEnabled(englischVerfuegbar());
}

} // namespace tz
