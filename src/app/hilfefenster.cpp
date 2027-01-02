#include "hilfefenster.h"

#include "anzeigenamen.h"
#include "app/expertenmodus.h"
#include "gestaltung.h"
#include "lizenzdialog.h"
#include "seiten.h"
#include "systemfarben.h"

#include <QAction>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QTextBrowser>
#include <QVBoxLayout>

#include <functional>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

// Ruft nach dem siebten Klick auf das Objekt einmal „dann“ auf (Versionsnummer im Über-Fenster).
class Siebenmal : public QObject {
public:
    Siebenmal(QObject *eltern, std::function<void()> dann) : QObject(eltern), m_dann(std::move(dann)) {}
    bool eventFilter(QObject *o, QEvent *e) override
    {
        // Schnelle Klicks meldet Qt als Doppelklick.
        if ((e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonDblClick) && ++m_klicks == 7)
            QMetaObject::invokeMethod(this, m_dann, Qt::QueuedConnection);
        return QObject::eventFilter(o, e);
    }

private:
    std::function<void()> m_dann;
    int m_klicks = 0;
};

QDialog *hilfeDialog(QWidget *eltern, const QString &titel, const QString &html, QSize groesse)
{
    auto *dlg = new QDialog(eltern);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(titel);
    dlg->resize(groesse);
    auto *lay = new QVBoxLayout(dlg);
    auto *text = new QTextBrowser(dlg);
    text->setOpenExternalLinks(false);
    text->setHtml(mitMenuenamen(html));
    lay->addWidget(text, 1);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Close, dlg);
    QObject::connect(knoepfe, &QDialogButtonBox::rejected, dlg, &QDialog::close);
    lay->addWidget(knoepfe);
    return dlg;
}

void sammleKuerzel(const QMenu *menue, const QString &pfad, QStringList &zeilen)
{
    for (QAction *a : menue->actions()) {
        if (a->isSeparator())
            continue;
        QString name = a->text();
        name.remove(QLatin1Char('&'));
        if (a->menu()) {
            sammleKuerzel(a->menu(), pfad + QStringLiteral(" → ") + name, zeilen);
            continue;
        }
        const QString taste = a->shortcut().toString(QKeySequence::NativeText);
        if (!taste.isEmpty())
            zeilen << QStringLiteral("<tr><td style='padding-right:16px'><b>%1</b></td><td>%2 → %3</td></tr>")
                          .arg(taste.toHtmlEscaped(), pfad.toHtmlEscaped(), name.toHtmlEscaped());
    }
}

} // namespace

void zeigeKurzanleitung(QWidget *eltern)
{
    const QString html = Texte::tr(
        "<h3>Ablauf eines Turniers</h3>"
        "<p><b>Vorbereitung</b></p><ul>"
        "<li>Veranstaltung anlegen oder wählen (Datei → Veranstaltung wechseln). Gespeichert wird automatisch.</li>"
        "<li>Seite <i>Veranstaltung</i>: Titel, Datum, Turnierstätte. Die Regelwerksfassung ergibt sich aus dem Datum.</li>"
        "<li>Turniere anlegen (Turnier → Neues Turnier oder Seite <i>Turniere</i>) und auf den Seiten darunter Flächen, Wertungsrichter, Turnierleitung und "
        "Wertungspanels erfassen.</li>"
        "<li>Startgeld für mehrere Turniere auf einmal: Turnier → Startgelder festlegen.</li>"
        "<li>Starter melden: Seite <i>Starter</i> oder im Turnier auf dem Reiter <i>Startliste</i>.</li></ul>"
        "<p><b>Am Turniertag</b></p><ul>"
        "<li>Check-in (Turnier → Check-in): Paare als anwesend vermerken.</li>"
        "<li>Turnier öffnen: Doppelklick auf das Turnier in der Liste links (ein einfacher Klick zeigt die "
        "Turnierdaten). Das Zeichen vor dem Namen zeigt den Stand: ○ nicht begonnen, ● läuft, ✓ abgeschlossen, "
        "⊘ ausgefallen.</li>"
        "<li>Im Turnierfenster führt der Kasten <i>Nächster Schritt</i> durch die Runden: Auslosung, Wertungszettel "
        "erfassen (oder digitale Wertung), Runde auswerten, nächste Runde.</li>"
        "<li>Fehlt etwas, nennt der Kasten, was fehlt und wie es sich beheben lässt.</li></ul>"
        "<p><b>Abschluss</b></p><ul>"
        "<li>Ergebnis prüfen (Reiter <i>Ergebnis</i>) und Listen drucken – jeder Druck zeigt zuerst eine Vorschau.</li>"
        "<li>Beschlussaufsteiger einer Landesmeisterschaft: nach der Endrunde im Turnierfenster unten <i>Aufstieg durch "
        "Beschluss …</i>, vor der ESV-Ergebnisdatei.</li>"
        "<li>ESV-Ergebnisdatei speichern (Menü Turnier) und bei Bedarf Ergebnisse als Webseiten exportieren.</li>"
        "<li>Sicherungen entstehen von selbst; Datei → Sicherungen zeigt sie.</li></ul>"
        "<p><b>Mehrere Rechner</b>: Menü Netzwerk. Weitere Rechner verbinden sich als Arbeitsplatz und zeigen den "
        "Stand des Hauptrechners.</p>");
    hilfeDialog(eltern, Texte::tr("Kurzanleitung"), html, QSize(620, 560))->show();
}

QString tastenkuerzelText(const QMenuBar *menueleiste)
{
    QStringList zeilen;
    for (QAction *a : menueleiste->actions())
        if (a->menu()) {
            QString name = a->text();
            name.remove(QLatin1Char('&'));
            sammleKuerzel(a->menu(), name, zeilen);
        }
    auto zeile = [](const QString &taste, const QString &was) {
        return QStringLiteral("<tr><td style='padding-right:16px'><b>%1</b></td><td>%2</td></tr>").arg(taste, was);
    };
    QString html = Texte::tr("<h3>Menüs</h3>") + QStringLiteral("<table>") + zeilen.join(QString()) + QStringLiteral("</table>");
    html += Texte::tr("<h3>Wertungszettel erfassen</h3>") + QStringLiteral("<table>")
            + zeile(Texte::tr("X, 1, +, Leertaste"), Texte::tr("Kreuz setzen, weiter zum nächsten Feld (im Reiter der Runde nimmt erneutes Drücken es weg)"))
            + zeile(Texte::tr("-, 0, /, Entf"), Texte::tr("kein Kreuz bzw. Eintrag löschen, weiter zum nächsten Feld"))
            + zeile(Texte::tr("Alt+Buchstabe"), Texte::tr("Ablauf: Zettel dieses Wertungsrichters öffnen"))
            + zeile(Texte::tr("Rücktaste"), Texte::tr("Ablauf: letzte Eingabe zurücknehmen und dorthin zurück"))
            + zeile(Texte::tr("Eingabe"), Texte::tr("weiter zum nächsten Feld; am letzten Feld: Zettel übernehmen, wenn Kreuzzahl "
                                      "bzw. Plätze stimmen, und zum nächsten Wertungsrichter"))
            + zeile(Texte::tr("Ziffern"), Texte::tr("Endrunde: Platz eintragen (ab 10 Paaren zweistellig)"))
            + zeile(Texte::tr("L"), Texte::tr("Endrunde, Zettel eines Wertungsrichters: Liftwertung eintragen"))
            + zeile(strgPlus() + Texte::tr("Eingabe"), Texte::tr("Ablauf: Zettel als vollständig vermerken, weiter zum nächsten "
                                                   "offenen Wertungsrichter"))
            + zeile(Texte::tr("Bild ab, Bild auf"), Texte::tr("Ablauf: nächster bzw. voriger Wertungsrichter"))
            + QStringLiteral("</table>");
    html += Texte::tr("<h3>Geführter Ablauf (Turnierfenster)</h3>") + QStringLiteral("<table>")
            + zeile(strgPlus() + QStringLiteral("→"), Texte::tr("Weiter: nächsten Schritt ausführen (wenn nicht gesperrt)"))
            + QStringLiteral("</table>");
    html += Texte::tr("<h3>Weitere</h3>") + QStringLiteral("<table>")
            + zeile(Texte::tr("Eingabe"), Texte::tr("Veranstaltungsliste: gewählte Veranstaltung öffnen"))
            + zeile(Texte::tr("Pfeil nach unten"), Texte::tr("Check-in: vom Suchfeld in die Trefferliste"))
            + zeile(Texte::tr("Buchstabe auf dem Knopf"), Texte::tr("Videoausgabe: Einblendung ein- und wieder ausblenden; ändern unter „Tastenkürzel …“"))
            + zeile(Texte::tr("Esc"), Texte::tr("Videoausgabe: Vollbild-Ausgabe schließen"))
#ifndef Q_OS_MACOS
            + zeile(strgPlus() + QStringLiteral("F1"), Texte::tr("Problem melden, auch wenn gerade ein Dialog offen ist"))
#endif
            + zeile(Texte::tr("Doppelklick"), Texte::tr("Turnier in der Liste links: Turnierfenster öffnen"))
            + QStringLiteral("</table>");
    return html;
}

void zeigeTastenkuerzel(QWidget *eltern, const QMenuBar *menueleiste)
{
    hilfeDialog(eltern, Texte::tr("Tastenkürzel"), tastenkuerzelText(menueleiste), QSize(560, 520))->show();
}

void zeigeUeber(QWidget *eltern)
{
    const QString lizenz = lizenzzeile(eingetrageneLizenz());
    const QString text = Texte::tr("<h3>Tanzturnier %1</h3><p>Programm zur Durchführung von Tanzturnieren nach DTV-TSO und "
                          "WDSF-Regeln: Turniere vorbereiten, Wertungen erfassen und auswerten, Listen drucken.</p>")
                               .arg(QCoreApplication::applicationVersion().toHtmlEscaped())
                         + (lizenz.isEmpty() ? QString() : QStringLiteral("<p>%1</p>").arg(lizenz.toHtmlEscaped()))
                         + Texte::tr("<p>Kontakt, Lizenzen und Unterstützung:<br/>%1</p>")
                                 .arg(QStringLiteral("Johannes Rudolph, "
                                                     "<a href=\"mailto:johannes.rudolph@gmx.com\">johannes.rudolph@gmx.com</a>"));
    // Die Überschrift mit der Versionsnummer steht für sich: Siebenmal darauf klicken schaltet den Expertenmodus
    // frei (app/expertenmodus.h). Bewusst ohne jeden sichtbaren Hinweis.
    const qsizetype ende = text.indexOf(QStringLiteral("</h3>")) + 5;
    QDialog dialog(eltern);
    dialog.setObjectName(QStringLiteral("ueberFenster"));
    dialog.setWindowTitle(Texte::tr("Über Tanzturnier"));
    auto *lage = new QVBoxLayout(&dialog);
    auto *version = new QLabel(text.left(ende), &dialog);
    version->setObjectName(QStringLiteral("versionsnummer"));
    version->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    lage->addWidget(version);
    auto *rest = new QLabel(text.mid(ende), &dialog);
    rest->setWordWrap(true);
    rest->setOpenExternalLinks(true);
    rest->setTextInteractionFlags(Qt::TextBrowserInteraction);
    rest->setMinimumWidth(420);
    lage->addWidget(rest);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok, &dialog);
    QObject::connect(knoepfe, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    lage->addWidget(knoepfe);
    version->installEventFilter(new Siebenmal(&dialog, [&dialog] {
        if (expertenmodus())
            return;
        const QString frage = Texte::tr("Expertenmodus einschalten? Dann ist „Vorläufig sperren …“ sichtbar: Ein gesperrtes Paar verschwindet aus "
                                 "allen öffentlichen Ausgaben und tritt nicht an. Ausschalten lässt sich der Modus im Menü „%1“.")
                                  
#ifdef Q_OS_MACOS
                                  .arg(Texte::tr("Ablage"));
#else
                                  .arg(Texte::tr("&Datei").remove(u'&'));
#endif
        const bool ja = expertenfrageErsatz() ? expertenfrageErsatz()(frage)
                                              : QMessageBox::question(&dialog, Texte::tr("Expertenmodus"), frage) == QMessageBox::Yes;
        if (ja)
            setzeExpertenmodus(true);
    }));
    dialog.exec();
}

} // namespace tz
