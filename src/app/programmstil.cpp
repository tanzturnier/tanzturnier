#include "programmstil.h"

#include "gestaltung.h"
#include "systemfarben.h"

#include <QApplication>
#include <QPalette>

namespace tz {

namespace {

// Farbnamen fürs Stylesheet, aus dem Farbschema von jetzt.
struct Stilfarben {
    QPalette p = QApplication::palette();
    QString schrift = p.color(QPalette::Text).name();
    QString neutral = flaechenfarbe(Farbrolle::Keine).name(); // Fläche ohne Rolle
    QString linie = randfarbe(Farbrolle::Keine).name();
    QString akzent = akzentfarbe().name();
    // Schriftgrößen relativ zur Systemschrift (macOS 13 pt, Windows 9 pt Segoe UI),
    // damit Systemeinstellungen und Plattformgewohnheit greifen (ADR-23).
    QString klein = schriftmass(Schriftstufe::Klein);
    QString titel = schriftmass(Schriftstufe::Titel);

    static QString text(Farbrolle r) { return farbe(r).name(); }
    static QString flaeche(Farbrolle r) { return flaechenfarbe(r).name(); }
    static QString rand(Farbrolle r) { return randfarbe(r).name(); }
};

QString stilGrundstil(const Stilfarben &m)
{
    QString s;
    // Navigationsbäume und die Liste der offenen Fenster bekommen bewusst kein
    // Stylesheet: Sonst zeichnet Qt sie selbst statt mit dem Systemstil (G2).
    // Rahmen und Zeilenabstand setzt die Navigation im Code.
    s += QStringLiteral("QWidget#navigationsleiste { background: palette(base); }\n"
                        "QLabel#hinweis { color: palette(placeholder-text); }\n"
                        "QLineEdit#filter { margin: 4px 8px 4px 8px; }\n");
    s += QStringLiteral("QLabel#ueberschrift { font-size: %1; font-weight: 600; padding: 0 0 8px 0; }\n").arg(m.titel);
    s += QStringLiteral("QLabel#version { font-weight: 600; padding: 0 0 8px 0; }\n");
    s += QStringLiteral("QLabel#marke { font-weight: 600; padding: 12px 8px 8px 8px; }\n");
    s += QStringLiteral("QLabel#warnung { color: %1; }\nQLabel#erfolg { color: %2; }\n").arg(m.text(Farbrolle::Fehler), m.text(Farbrolle::Erfolg));
    s += QStringLiteral("QLabel#abschnitt { font-size: %1; font-weight: 700; letter-spacing: 0.4px; color: %2; "
                        "background: %3; border-top: 1px solid %4; "
                        "padding: 8px 8px 4px 8px; margin-top: 8px; }\n")
             .arg(m.klein, m.text(Farbrolle::Gedaempft), m.neutral, m.linie);
    s += QStringLiteral("QLabel#speicherfehler { color: %1; font-weight: 600; }\n").arg(m.text(Farbrolle::Fehler));
    return s;
}

QString stilStatuskaesten(const Stilfarben &m)
{
    QString s;
    // Statuskästen: Fläche, Rand und Text immer aus demselben Schema.
    s += QStringLiteral("QLabel#ablaufstatus { background: %1; border: 1px solid %2; "
                        "border-left: 4px solid %3; border-radius: 4px; color: %4; padding: 8px 12px; margin: 4px 0 8px 0; }\n"
                        "QLabel#ablaufstatus[leiste=\"true\"] { padding: 4px 8px; margin: 0; }\n"
                        "QLabel#ablaufstatus[leiste=\"true\"][zustand=\"bereit\"] { background: transparent; border: none; }\n")
             .arg(m.neutral, m.linie, m.akzent, m.schrift);
    s += QStringLiteral("QSplitter#arbeitsteiler::handle { background: %1; }\n").arg(m.linie);
    auto kasten = [&](const QString &waehler, Farbrolle r) {
        s += QStringLiteral("%1 { background: %2; border-color: %3; border-left-color: %4; }\n")
                 .arg(waehler, m.flaeche(r), m.rand(r), m.text(r));
    };
    kasten(QStringLiteral("QLabel#ablaufstatus[zustand=\"blockiert\"]"),
           Farbrolle::Fehler);
    kasten(QStringLiteral("QLabel#ablaufstatus[zustand=\"erledigt\"]"),
           Farbrolle::Erfolg);
    kasten(QStringLiteral("QLabel#ablaufstatus[zustand=\"wartet\"]"), Farbrolle::Wartet);
    kasten(QStringLiteral("QLabel#ablaufstatus[zustand=\"hinweis\"]"),
           Farbrolle::Hinweis);
    // Startwarnung: volle Fläche statt getöntem Kasten; im Puls kurz getönt.
    kasten(QStringLiteral("QLabel#ablaufstatus[zustand=\"alarm\"]"), Farbrolle::Fehler);
    s += QStringLiteral("QLabel#ablaufstatus[zustand=\"alarm\"] { background: %1; color: %2; }\n"
                        "QLabel#ablaufstatus[zustand=\"alarm\"][puls=\"true\"] { background: %2; color: %1; }\n")
             .arg(m.text(Farbrolle::Fehler), m.flaeche(Farbrolle::Fehler));
    s += QStringLiteral("QLabel#turnierstand { font-weight: 600; border: 1px solid %1; border-radius: 4px; "
                        "padding: 4px 8px; margin-right: 8px; background: %2; color: %3; }\n")
             .arg(m.linie, m.neutral, m.schrift);
    return s;
}

QString stilZettelwahl(const Stilfarben &m)
{
    QString s;
    // Zettel je Wertungsrichter (zettelleiste.h): gewählt = fett mit kräftigem Rahmen.
    s += QStringLiteral("QPushButton#zettelwahl { background: %1; border: 1px solid %2; border-radius: 4px; padding: 0; color: %3; }\n")
             .arg(m.neutral, m.linie, m.schrift);
    s += QStringLiteral("QPushButton#zettelwahl[zustand=\"fertig\"] { background: %1; border-color: %2; color: %3; }\n")
             .arg(m.flaeche(Farbrolle::Erfolg), m.rand(Farbrolle::Erfolg), m.text(Farbrolle::Erfolg));
    s += QStringLiteral("QPushButton#zettelwahl[zustand=\"abweichend\"] { background: %1; border-color: %2; color: %3; }\n") // sperrt nichts
             .arg(m.flaeche(Farbrolle::Wartet), m.rand(Farbrolle::Wartet), m.text(Farbrolle::Wartet));
    s += QStringLiteral("QPushButton#zettelwahl[zustand=\"fehlerhaft\"] { background: %1; border-color: %2; color: %3; }\n")
             .arg(m.flaeche(Farbrolle::Fehler), m.rand(Farbrolle::Fehler), m.text(Farbrolle::Fehler));
    s += QStringLiteral("QPushButton#zettelwahl:hover, QPushButton#zettelwahl:focus { border-color: %1; }\n"
                        "QPushButton#zettelwahl:checked { border: 2px solid %1; font-weight: 700; }\n"
                        "QLabel#zettelname { font-weight: 700; font-size: %2; }\n")
             .arg(m.akzent, m.titel);
    return s;
}

QString stilHauptaktion(const Stilfarben &m)
{
    QString s;
    // Hauptaktion: gefüllt und größer; gesperrt ohne Füllung. Der Tastaturfokus ist ein Rahmen in Textfarbe.
    const QString haupt = QStringLiteral("QPushButton[hauptaktion=\"true\"]");
    const Knopffarben kn = hauptaktionsfarben(akzentfarbe());
    s += QStringLiteral("%1 { background: %2; color: %3; border: 2px solid %2; border-radius: 6px; "
                        "padding: 8px 16px; font-weight: 600; }\n")
             .arg(haupt, kn.flaeche.name(), kn.schrift.name());
    s += QStringLiteral("%1:hover { background: %2; }\n%1:pressed { background: %3; }\n%1:focus { border-color: %4; }\n")
             .arg(haupt, kn.flaeche.darker(110).name(), kn.flaeche.darker(125).name(), m.schrift);
    s += QStringLiteral("%1:disabled { background: %2; border: 2px solid %3; color: %4; }\n")
             .arg(haupt, m.neutral, m.linie, m.p.color(QPalette::Disabled, QPalette::ButtonText).name());
    return s;
}

QString stilTurnierstand(const Stilfarben &m)
{
    QString s;
    auto stand = [&](const char *zustand, Farbrolle flaechenrolle, Farbrolle textrolle) {
        s += QStringLiteral("QLabel#turnierstand[zustand=\"%1\"] { background: %2; border-color: %3; color: %4; }\n")
                 .arg(QLatin1String(zustand), m.flaeche(flaechenrolle), m.rand(flaechenrolle), m.text(textrolle));
    };
    stand("bereit", Farbrolle::Hinweis, Farbrolle::Aktiv);
    stand("laeuft", Farbrolle::Aktiv, Farbrolle::Aktiv);
    stand("erledigt", Farbrolle::Erfolg, Farbrolle::Erfolg);
    stand("ausgefallen", Farbrolle::Wartet, Farbrolle::Wartet);
#ifdef Q_OS_WIN
    // Gruppen wie die Karten von WinUI: Titel darüber, Fläche mit feinem Rand.
    s += QStringLiteral("QGroupBox { background: %1; border: 1px solid %2; border-radius: 4px; margin-top: 28px; padding: 4px; }\n"
                        "QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; padding: 4px 0 4px 0; }\n")
             .arg(m.neutral, m.linie);
#endif
    return s;
}

} // namespace

QString programmstil()
{
    const Stilfarben m;
    return stilGrundstil(m) + stilStatuskaesten(m) + stilZettelwahl(m) + stilHauptaktion(m) + stilTurnierstand(m);
}

} // namespace tz
