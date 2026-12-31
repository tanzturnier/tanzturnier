#include "systemmeldung.h"

#include "gestaltung.h"

#include "diagnose/flugschreiber.h"

#include <QApplication>
#include <QPushButton>
#include <QLabel>
#include <QLayout>

#include <algorithm>

namespace tz {

namespace {

bool g_nativ = false;

Systemmeldung::Knopf stelle(QMessageBox::Icon art, QWidget *eltern, const QString &titel, const QString &text,
                      Systemmeldung::Knoepfe knoepfe, Systemmeldung::Knopf vorgabe)
{
    QMessageBox box(art, titel, text, knoepfe, eltern);
    if (vorgabe != QMessageBox::NoButton)
        box.setDefaultButton(vorgabe);
    return static_cast<Systemmeldung::Knopf>(Systemmeldung::zeige(box, titel));
}

} // namespace

void Systemmeldung::setzeNativ(bool an)
{
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
    g_nativ = an;
#else
    Q_UNUSED(an)
#endif
}

Systemmeldung::Knopf Systemmeldung::question(QWidget *e, const QString &titel, const QString &text, Knoepfe k, Knopf v)
{
    return stelle(QMessageBox::Question, e, titel, text, k, v);
}
Systemmeldung::Knopf Systemmeldung::information(QWidget *e, const QString &titel, const QString &text, Knoepfe k, Knopf v)
{
    return stelle(QMessageBox::Information, e, titel, text, k, v);
}
Systemmeldung::Knopf Systemmeldung::warning(QWidget *e, const QString &titel, const QString &text, Knoepfe k, Knopf v)
{
    return stelle(QMessageBox::Warning, e, titel, text, k, v);
}
Systemmeldung::Knopf Systemmeldung::critical(QWidget *e, const QString &titel, const QString &text, Knoepfe k, Knopf v)
{
    return stelle(QMessageBox::Critical, e, titel, text, k, v);
}

bool Systemmeldung::bestaetige(QWidget *e, const QString &titel, const QString &text, const QString &verb, QMessageBox::Icon symbol)
{
    QMessageBox box(symbol, titel, text, QMessageBox::Yes | QMessageBox::Cancel, e);
    box.button(QMessageBox::Yes)->setText(QLatin1Char('&') + verb);
    box.button(QMessageBox::Cancel)->setText(QCoreApplication::translate("tz::Systemmeldung", "Abbrechen"));
    box.setDefaultButton(QMessageBox::Cancel);
    box.setEscapeButton(QMessageBox::Cancel);
    return zeige(box, titel) == QMessageBox::Yes;
}

int Systemmeldung::zeige(QMessageBox &box, const QString &titel)
{
    Flugschreiber::vermerke(QStringLiteral("Meldung „%1“: %2 %3").arg(titel, box.text(), box.informativeText()));
    box.setProperty("tzVermerkt", true); // die Bedienspur schreibt den Text sonst noch einmal
    // Rückfragen: Ein versehentliches Enter bestätigt nichts.
    if (!box.defaultButton() && box.button(QMessageBox::Yes) && box.button(QMessageBox::No))
        box.setDefaultButton(QMessageBox::No);
    if (!g_nativ)
        return box.exec();
    // Der Titel gehört auf beiden Systemen als Überschrift in den Dialog.
    if (box.informativeText().isEmpty() && !titel.isEmpty()) {
        box.setInformativeText(box.text());
        box.setText(titel);
        box.setWindowTitle(QApplication::applicationDisplayName());
    }
#ifdef Q_OS_MACOS
    // Qt nimmt NSAlert nur ohne Stylesheet (hier gilt eins programmweit) und auf
    // macOS 26 nur anwendungsweit modal, nicht als Sheet.
    box.setWindowFlag(Qt::Sheet, false);
    box.setWindowFlag(Qt::Dialog, true);
    box.setWindowModality(Qt::ApplicationModal);
    box.setAttribute(Qt::WA_StyleSheet, false);
#else
    if (box.icon() == QMessageBox::Question || box.icon() == QMessageBox::Information)
        box.setIcon(QMessageBox::NoIcon);
    const QFont text = QApplication::font();
    box.setFont(text);
    if (auto *l = box.findChild<QLabel *>(QStringLiteral("qt_msgbox_informativelabel")))
        l->setFont(text);
    // Als Stylesheet: Eine mit setFont() gesetzte Schrift überschreibt Qt beim Anzeigen wieder.
    if (auto *l = box.findChild<QLabel *>(QStringLiteral("qt_msgbox_label")))
        l->setStyleSheet(QStringLiteral("font-size: %1; font-weight: 600;").arg(schriftmass(Schriftstufe::Titel)));
    if (box.layout())
        box.layout()->setContentsMargins(abstand::kEng, abstand::kMittel, abstand::kWeit, abstand::kGruppe); // links kommt die leere Symbolspalte dazu
#endif
    return box.exec();
}

void Systemmeldung::beendeOhneFenster()
{
    if (!QGuiApplication::quitOnLastWindowClosed())
        return;
    const QWidgetList fenster = QApplication::topLevelWidgets();
    if (std::none_of(fenster.begin(), fenster.end(), [](const QWidget *w) { return w->isVisible(); }))
        QCoreApplication::quit();
}

} // namespace tz
