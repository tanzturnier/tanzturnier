// Prüfliste der nicht übertragenen Eingaben (Mehrplatz, 2026-12-21).
// Teil von NetzAnbindung (netzdialoge.h), eigene Datei, damit der Dialog
// getrennt von den übrigen Netzdialogen bleibt. Logik: pruefliste.h;
// Auftragsweg und Ablage nach Bestätigung: Netzbetrieb::pruefeintragGestellt.
#include "hauptfenster.h"
#include "anzeigenamen.h"
#include "sprache.h"
#include "netzdialoge.h"
#include "pruefliste.h"
#include "systemfarben.h"

#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <memory>

namespace tz {

namespace {

const QString kHalterPruefliste = QStringLiteral("pruefliste");

QString zeitText(const QDateTime &z)
{
    return QLocale().toString(z, datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm:ss")));
}

QString bereichText(const Veranstaltung &v, const GesicherteEingabe &e)
{
    if (e.bereich.isEmpty())
        return QFileInfo(e.pfad).fileName();
    const bool gleich = !e.veranstaltung.isEmpty() && e.veranstaltung == QString::fromStdString(v.kennung);
    if (netz::turnierAusBereich(e.bereich) && !gleich) {
        const QString titel = e.stand.value(QStringLiteral("titel")).toString();
        if (!titel.isEmpty())
            return NetzAnbindung::tr("Turnier „%1“").arg(titel);
    }
    return sperrbereichName(gleich ? v : Veranstaltung(), e.bereich);
}

QString rechnerText(const GesicherteEingabe &e)
{
    QString r = e.rechner.isEmpty() ? NetzAnbindung::tr("dieser Rechner") : e.rechner;
    if (!e.hauptrechner.isEmpty())
        r += NetzAnbindung::tr(" (Hauptrechner „%1“)").arg(e.hauptrechner);
    return r;
}

QString vergleichHtml(const QList<Pruefunterschied> &l)
{
    if (l.isEmpty())
        return NetzAnbindung::tr("<p>Kein Unterschied zum aktuellen Stand.</p>");
    QString h = NetzAnbindung::tr("<table cellspacing=0 cellpadding=3 border=1><tr><th align=left>Was</th>"
                                  "<th align=left>Aktuell</th><th align=left>Gesichert</th>"
                                  "<th align=left>Beim Übernehmen</th></tr>");
    for (const Pruefunterschied &u : l)
        h += QStringLiteral("<tr><td>%1</td><td>%2</td><td><b>%3</b></td><td>%4</td></tr>")
                 .arg(u.was.toHtmlEscaped(), u.aktuell.isEmpty() ? QStringLiteral("–") : u.aktuell.toHtmlEscaped(),
                      u.gesichert.isEmpty() ? QStringLiteral("–") : u.gesichert.toHtmlEscaped(),
                      u.hinweis.toHtmlEscaped());
    return h + QStringLiteral("</table>");
}

QString vergleichText(const QList<Pruefunterschied> &l)
{
    QStringList z;
    for (const Pruefunterschied &u : l.mid(0, 12))
        z << QStringLiteral("• %1: %2 → %3%4")
                 .arg(u.was, u.aktuell.isEmpty() ? QStringLiteral("–") : u.aktuell,
                      u.gesichert.isEmpty() ? QStringLiteral("–") : u.gesichert,
                      u.hinweis.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(u.hinweis));
    if (l.size() > 12)
        z << NetzAnbindung::tr("… und %1 weitere").arg(l.size() - 12);
    return z.join(QLatin1Char('\n'));
}

} // namespace

int NetzAnbindung::prueflisteAnzahl()
{
    // Nur zählen (der Netzwerkstatus fragt oft), nicht lesen.
    return static_cast<int>(QDir(nichtUebertragenOrdner(betrieb()->einstellungen().datenOrdner))
                                .entryList({QStringLiteral("*.json")}, QDir::Files)
                                .size());
}

// Check-ins brauchen keine Sperre: am Arbeitsplatz als gewöhnliche Buchungen, sonst gleich hier.
void NetzAnbindung::uebernehmeCheckins(const GesicherteEingabe &e)
{
    Netzbetrieb *b = betrieb();
    const QString titel = tr("Eingabe übernehmen");
    const Checkinnachtrag vorher = offeneCheckins(m_fenster->veranstaltung(), e);
    if (vorher.buchungen.isEmpty() && !vorher.hindernisse.isEmpty()) {
        melde(titel, tr("Nicht übernommen: %1").arg(vorher.hindernisse.join(u'\n')));
        return;
    }
    if (!frage(titel, vorher.buchungen.isEmpty()
                          ? tr("Alle Check-ins stehen schon im aktuellen Stand. Eintrag ablegen?")
                          : tr("%n Check-in(s) nachtragen?", nullptr, static_cast<int>(vorher.buchungen.size())) + QStringLiteral("\n\n")
                                + vergleichText(vergleicheMitStand(m_fenster->veranstaltung(), e))))
        return;
    const Checkinnachtrag n = offeneCheckins(m_fenster->veranstaltung(), e); // während der Rückfrage kann sich etwas geändert haben
    QStringList offen = n.hindernisse;
    if (b->modus() == Netzbetrieb::Modus::Arbeitsplatz && !n.buchungen.isEmpty()) {
        QString grund;
        if (!b->checkinsNachtragen(e.pfad, n.buchungen, offen.isEmpty(), &grund))
            offen.prepend(kernText(grund));
        else
            m_fenster->statusBar()->showMessage(tr("%1: gesicherte Eingabe geht an den Hauptrechner …").arg(tr("Check-in")), 8000);
        if (!offen.isEmpty())
            melde(titel, tr("Nicht übernommen: %1").arg(offen.join(u'\n')));
        return;
    }
    for (const Checkinbuchung &x : n.buchungen) {
        QString f;
        // Wie jeder Check-in am Hauptrechner: zuerst einordnen, damit auch ein Rechner, der das Turnier führt, ihn einträgt.
        Veranstaltung probe = m_fenster->veranstaltung();
        if (const QString hindernis = QString::fromStdString(bucheCheckin(probe, x)); !hindernis.isEmpty())
            offen << kernText(hindernis);
        else if (const QStringList bei = b->nachmeldungGesperrtBei(x); !bei.isEmpty())
            offen << bei;
        else if (!b->checkinEinordnen(x))
            offen << tr("Der Check-in konnte im Netz nicht eingeordnet werden.");
        else if (!m_fenster->bucheCheckin(x, &f))
            offen << kernText(f);
    }
    if (!offen.isEmpty()) {
        offen.removeDuplicates();
        melde(titel, tr("Nicht übernommen: %1").arg(offen.join(u'\n')));
        return; // die Datei bleibt, Gebuchtes ist kein Unterschied mehr
    }
    QString ziel, fehler;
    const bool ok = legeGesicherteEingabeAb(e.pfad, Pruefablage::Uebernommen, b->einstellungen().rechnerName,
                                            b->modus() == Netzbetrieb::Modus::Aus ? tr("Ohne Netz übernommen.") : tr("Am Hauptrechner übernommen und verteilt."),
                                            &ziel, &fehler);
    b->pruefvermerk(ok ? QStringLiteral("Check-ins übernommen, abgelegt unter %1").arg(QDir::toNativeSeparators(ziel))
                       : QStringLiteral("FEHLER Check-ins übernommen, Datei nicht abgelegt: %1").arg(fehler));
    if (!ok)
        melde(titel, tr("Übernommen, aber die Datei konnte nicht abgelegt werden: %1").arg(kernText(fehler)));
}

// Startgeld wie die Check-ins: einzelne Buchungen, eine schon vorhandene zählt nicht noch einmal.
void NetzAnbindung::uebernehmeZahlungen(const GesicherteEingabe &e)
{
    Netzbetrieb *b = betrieb();
    const QString titel = tr("Eingabe übernehmen");
    const Zahlungsnachtrag vorher = offeneZahlungen(m_fenster->veranstaltung(), e);
    if (vorher.zahlungen.isEmpty() && !vorher.hindernisse.isEmpty()) {
        melde(titel, tr("Nicht übernommen: %1").arg(vorher.hindernisse.join(u'\n')));
        return;
    }
    if (!frage(titel, vorher.zahlungen.isEmpty()
                          ? tr("Alle Startgeldbuchungen stehen schon im aktuellen Stand. Eintrag ablegen?")
                          : tr("%n Startgeldbuchung(en) nachtragen?", nullptr, static_cast<int>(vorher.zahlungen.size())) + QStringLiteral("\n\n") + vergleichText(vorher.zeilen)))
        return;
    const Zahlungsnachtrag n = offeneZahlungen(m_fenster->veranstaltung(), e);
    QStringList offen = n.hindernisse;
    if (b->modus() == Netzbetrieb::Modus::Arbeitsplatz && !n.zahlungen.isEmpty()) {
        QString grund;
        if (!b->zahlungenNachtragen(e.pfad, n.zahlungen, offen.isEmpty(), &grund))
            offen.prepend(kernText(grund));
        else
            m_fenster->statusBar()->showMessage(tr("%1: gesicherte Eingabe geht an den Hauptrechner …").arg(tr("Startgeld")), 8000);
        if (!offen.isEmpty())
            melde(titel, tr("Nicht übernommen: %1").arg(offen.join(u'\n')));
        return;
    }
    for (const Zahlung &z : n.zahlungen) {
        QString f;
        if (!m_fenster->bucheStartgeld(z, &f))
            offen << kernText(f);
    }
    if (!offen.isEmpty()) {
        offen.removeDuplicates();
        melde(titel, tr("Nicht übernommen: %1").arg(offen.join(u'\n')));
        return; // die Datei bleibt, Gebuchtes ist kein Unterschied mehr
    }
    QString ziel, fehler;
    const bool ok = legeGesicherteEingabeAb(e.pfad, Pruefablage::Uebernommen, b->einstellungen().rechnerName,
                                            b->modus() == Netzbetrieb::Modus::Aus ? tr("Ohne Netz übernommen.") : tr("Am Hauptrechner übernommen und verteilt."),
                                            &ziel, &fehler);
    b->pruefvermerk(ok ? QStringLiteral("Zahlungen übernommen, abgelegt unter %1").arg(QDir::toNativeSeparators(ziel))
                       : QStringLiteral("FEHLER Zahlungen übernommen, Datei nicht abgelegt: %1").arg(fehler));
    if (!ok)
        melde(titel, tr("Übernommen, aber die Datei konnte nicht abgelegt werden: %1").arg(kernText(fehler)));
}

void NetzAnbindung::prueflisteDialog()
{
    Netzbetrieb *b = betrieb();
    if (m_pruefDlg) {
        m_pruefDlg->raise();
        m_pruefDlg->activateWindow();
        return;
    }
    auto *dlg = new QDialog(m_fenster);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setObjectName(QStringLiteral("pruefliste"));
    dlg->setWindowTitle(tr("Nicht übertragene Eingaben"));
    dlg->resize(860, 560);
    m_pruefDlg = dlg;
    m_pruefAnfrage = false;
    auto *lay = new QVBoxLayout(dlg);
    auto *intro = new QLabel(tr("Eingaben dieses Rechners, die der Hauptrechner nicht übernommen hat (abgelehnt oder "
                                "Bearbeitung verloren). „Übernehmen“ holt die Bearbeitung des Bereichs für diesen Rechner "
                                "und schickt den gesicherten Stand auf dem normalen Weg. „Verwerfen“ legt die Datei "
                                "beiseite – gelöscht wird nichts."));
    intro->setWordWrap(true);
    lay->addWidget(intro);
    auto *tab = new QTableWidget(0, 5);
    tab->setObjectName(QStringLiteral("prueflisteTabelle"));
    tab->setHorizontalHeaderLabels({tr("Bereich"), tr("Zeit"), tr("Rechner"), tr("Grund"), tr("Zustand")});
    tab->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tab->setSelectionBehavior(QAbstractItemView::SelectRows);
    tab->setSelectionMode(QAbstractItemView::SingleSelection);
    tab->verticalHeader()->hide();
    lay->addWidget(tab, 2);
    auto *vergleich = new QTextBrowser;
    vergleich->setObjectName(QStringLiteral("prueflisteVergleich"));
    lay->addWidget(vergleich, 3);
    auto *knoepfe = new QDialogButtonBox;
    auto *uebernehmen = knoepfe->addButton(tr("Übernehmen …"), QDialogButtonBox::ActionRole);
    uebernehmen->setObjectName(QStringLiteral("prueflisteUebernehmen"));
    auto *verwerfen = knoepfe->addButton(tr("Verwerfen …"), QDialogButtonBox::ActionRole);
    verwerfen->setObjectName(QStringLiteral("prueflisteVerwerfen"));
    auto *ordner = knoepfe->addButton(tr("Ordner öffnen"), QDialogButtonBox::HelpRole);
    knoepfe->addButton(QDialogButtonBox::Close);
    lay->addWidget(knoepfe);
    connect(knoepfe, &QDialogButtonBox::rejected, dlg, &QDialog::close);
    connect(ordner, &QPushButton::clicked, dlg, [b] {
        QDir().mkpath(b->nichtUebertragenOrdner());
        QDesktopServices::openUrl(QUrl::fromLocalFile(b->nichtUebertragenOrdner()));
    });

    auto eintraege = std::make_shared<QList<GesicherteEingabe>>();
    auto anfrage = std::make_shared<QString>(); // Bereich, dessen Sperre gerade angefragt ist
    auto gewaehlt = [tab, eintraege]() -> std::optional<GesicherteEingabe> {
        const int r = tab->currentRow();
        if (r < 0 || r >= eintraege->size())
            return std::nullopt;
        return eintraege->at(r);
    };
    auto zeigeVergleich = [this, b, gewaehlt, vergleich, uebernehmen, verwerfen] {
        const auto e = gewaehlt();
        verwerfen->setEnabled(e.has_value() && !m_pruefAnfrage);
        if (!e) {
            uebernehmen->setEnabled(false);
            vergleich->setHtml(tr("<p>Keine nicht übertragenen Eingaben vorhanden.</p>"));
            return;
        }
        const Veranstaltung &v = m_fenster->veranstaltung();
        const bool unterwegs = !b->pruefeintragUnterwegs(e->pfad).isEmpty();
        QString h = tr("<p><b>%1</b> · gesichert %2 · %3<br>Grund: %4<br><small>%5</small></p>")
                        .arg(bereichText(v, *e).toHtmlEscaped(), zeitText(e->zeit), rechnerText(*e).toHtmlEscaped(),
                             (e->lesbar() ? e->grund : e->fehler).toHtmlEscaped(),
                             QDir::toNativeSeparators(e->pfad).toHtmlEscaped());
        const QString hindernis = m_fenster->zeigtAuswahl() ? tr("Keine Veranstaltung geöffnet.")
                                                             : prueflisteHindernis(v, *e);
        if (unterwegs)
            h += tr("<p><b>Wird gerade an den Hauptrechner übertragen …</b></p>");
        else if (!hindernis.isEmpty())
            h += tr("<p style='color:%1'><b>Nicht übernehmbar:</b> %2</p>")
                     .arg(htmlFarbe(Farbrolle::Fehler), hindernis.toHtmlEscaped());
        if (e->lesbar() && !m_fenster->zeigtAuswahl() && e->veranstaltung == QString::fromStdString(v.kennung)) {
            h += tr("<p>Vergleich mit dem aktuellen Stand:</p>") + vergleichHtml(vergleicheMitStand(v, *e));
            if (e->nurTeam)
                h += tr("<p>Übernehmen ändert nur die Aufstellung. Runden und Wertungen bleiben, wie sie sind.</p>");
            else if (netz::turnierAusBereich(e->bereich))
                h += tr("<p>Übernehmen ersetzt den <b>ganzen</b> Turnierstand durch die Sicherung – auch Runden und "
                        "Wertungen, die seitdem eingegeben wurden.</p>");
            if (const QStringList weg = prueflisteVerlust(v, *e); !weg.isEmpty())
                h += tr("<p style='color:%1'><b>Achtung, das geht dabei verloren:</b> %2.</p>")
                         .arg(htmlFarbe(Farbrolle::Fehler), weg.join(QStringLiteral(", ")).toHtmlEscaped());
        }
        uebernehmen->setEnabled(!m_pruefAnfrage && hindernis.isEmpty() && !unterwegs);
        if (vergleich->property("quelle").toString() != h) {
            const int pos = vergleich->verticalScrollBar()->value();
            vergleich->setHtml(h);
            vergleich->setProperty("quelle", h);
            vergleich->verticalScrollBar()->setValue(pos);
        }
    };
    // Neu aufbauen nur, wenn sich Dateien, laufende Übernahmen oder der Stand
    // geändert haben (uebertragungGeaendert kommt auch ohne Änderung).
    auto signatur = std::make_shared<QString>();
    auto fuellen = [this, b, tab, eintraege, zeigeVergleich, signatur] {
        QString sig = QString::fromStdString(m_fenster->veranstaltung().kennung) + QString::number(m_pruefAnfrage)
                      + QString::number(m_fenster->zeigtAuswahl());
        for (const QFileInfo &fi : QDir(b->nichtUebertragenOrdner()).entryInfoList({QStringLiteral("*.json")}, QDir::Files))
            sig += fi.fileName() + QString::number(fi.lastModified().toMSecsSinceEpoch()) + b->pruefeintragUnterwegs(fi.absoluteFilePath());
        if (sig == *signatur)
            return;
        *signatur = sig;
        const int alt = tab->currentRow();
        const QString vorher = alt >= 0 && alt < eintraege->size() ? eintraege->at(alt).pfad : QString();
        *eintraege = gesicherteEingaben(b->einstellungen().datenOrdner);
        const Veranstaltung &v = m_fenster->veranstaltung();
        {
            const QSignalBlocker sperre(tab);
            tab->setRowCount(static_cast<int>(eintraege->size()));
            int wahl = eintraege->isEmpty() ? -1 : 0;
            for (int i = 0; i < eintraege->size(); ++i) {
                const GesicherteEingabe &e = eintraege->at(i);
                if (e.pfad == vorher)
                    wahl = i;
                QString zustand;
                if (!e.lesbar())
                    zustand = tr("unlesbar");
                else if (!b->pruefeintragUnterwegs(e.pfad).isEmpty())
                    zustand = tr("wird übertragen …");
                else if (m_fenster->zeigtAuswahl() || e.veranstaltung != QString::fromStdString(v.kennung))
                    zustand = tr("andere Veranstaltung");
                else if (!prueflisteHindernis(v, e).isEmpty())
                    zustand = tr("nicht übernehmbar");
                else
                    zustand = tr("offen");
                const QStringList w{bereichText(v, e), zeitText(e.zeit), rechnerText(e),
                                    e.lesbar() ? e.grund : kernText(e.fehler), zustand};
                for (int s = 0; s < 5; ++s)
                    tab->setItem(i, s, new QTableWidgetItem(w[s]));
            }
            tab->resizeColumnsToContents();
            tab->setCurrentCell(wahl, 0);
        }
        zeigeVergleich();
    };
    connect(tab, &QTableWidget::currentCellChanged, dlg, [zeigeVergleich] { zeigeVergleich(); });
    connect(b, &Netzbetrieb::uebertragungGeaendert, dlg, fuellen);
    connect(b, &Netzbetrieb::pruefeintragErledigt, dlg, fuellen, Qt::QueuedConnection);
    connect(m_fenster, &Hauptfenster::standGeaendert, dlg, [signatur, fuellen] {
        signatur->clear(); // Vergleich und Zustand hängen am Stand
        fuellen();
    });

    // --- Übernehmen ----------------------------------------------------------
    connect(uebernehmen, &QPushButton::clicked, dlg, [this, b, dlg, gewaehlt, fuellen, anfrage] {
        const auto g = gewaehlt();
        if (!g || m_pruefAnfrage)
            return;
        const GesicherteEingabe e = *g;
        const QString titel = tr("Eingabe übernehmen");
        if (m_fenster->zeigtAuswahl()) {
            melde(titel, tr("Bitte zuerst die Veranstaltung öffnen."));
            return;
        }
        if (const QString h = prueflisteHindernis(m_fenster->veranstaltung(), e); !h.isEmpty()) {
            melde(titel, h);
            return;
        }
        const Netzbetrieb::Modus modus = b->modus();
        if (modus == Netzbetrieb::Modus::Arbeitsplatz && !b->kannBuchen()) {
            melde(titel, tr("Warten auf Verbindung zum Hauptrechner – übernehmen geht erst wieder mit Verbindung."));
            return;
        }
        if (e.bereich == kPruefCheckin) {
            uebernehmeCheckins(e);
            fuellen();
            return;
        }
        if (e.bereich == kPruefStartgeld) {
            uebernehmeZahlungen(e);
            fuellen();
            return;
        }
        const bool imNetz = modus != Netzbetrieb::Modus::Aus;
        auto freigeben = [b, imNetz, bereich = e.bereich] {
            if (imNetz)
                b->bereichFreigeben(bereich, kHalterPruefliste);
        };
        // Antwort auf die Sperre (am Hauptrechner und ohne Netz sofort).
        auto weiter = [this, b, e, modus, titel, freigeben, fuellen, anfrage](bool erteilt, const QString &bei) {
            m_pruefAnfrage = false;
            anfrage->clear();
            const QString name = sperrbereichName(m_fenster->veranstaltung(), e.bereich);
            if (!erteilt) {
                freigeben();
                melde(titel, bei.isEmpty() ? tr("%1 ist für diesen Rechner gerade nicht freigegeben.").arg(name)
                                           : tr("%1 wird gerade an Rechner „%2“ bearbeitet. Bitte später erneut "
                                                "versuchen.")
                                                 .arg(name, bei));
                fuellen();
                return;
            }
            const GesicherteEingabe frisch = leseGesicherteEingabe(e.pfad); // Datei kann inzwischen weg sein
            const QString hindernis = QFileInfo::exists(e.pfad)
                                          ? prueflisteHindernis(m_fenster->veranstaltung(), frisch)
                                          : tr("Die Datei gibt es nicht mehr.");
            if (!hindernis.isEmpty()) {
                freigeben();
                melde(titel, hindernis);
                fuellen();
                return;
            }
            const QList<Pruefunterschied> u = vergleicheMitStand(m_fenster->veranstaltung(), frisch);
            QString text = frisch.nurTeam ? tr("%1: Aufstellung aus der Sicherung vom %2 eintragen?").arg(name, zeitText(frisch.zeit))
                                          : tr("%1 durch die Sicherung vom %2 ersetzen?").arg(name, zeitText(frisch.zeit));
            text += u.isEmpty() ? tr("\n\nKein Unterschied zum aktuellen Stand.")
                                : tr("\n\nUnterschiede (aktuell → gesichert):\n%1").arg(vergleichText(u));
            if (frisch.nurTeam)
                text += tr("\n\nRunden und Wertungen bleiben, wie sie sind.");
            else if (netz::turnierAusBereich(e.bereich))
                text += tr("\n\nDer ganze Turnierstand wird ersetzt – auch Runden und Wertungen, die seitdem "
                           "eingegeben wurden.");
            if (const QStringList weg = prueflisteVerlust(m_fenster->veranstaltung(), frisch); !weg.isEmpty())
                text += tr("\n\nACHTUNG, das geht dabei verloren: %1.").arg(weg.join(QStringLiteral(", ")));
            if (!frage(titel, text)) {
                freigeben();
                fuellen();
                return;
            }
            QString f;
            if (!m_fenster->uebernehmeGesicherteEingabe(frisch, &f)) {
                freigeben();
                melde(titel, tr("Nicht übernommen: %1").arg(f));
                fuellen();
                return;
            }
            if (modus == Netzbetrieb::Modus::Arbeitsplatz) {
                // Ablage erst nach Bestätigung durch den Hauptrechner.
                b->pruefeintragGestellt(e.bereich, e.pfad);
                freigeben(); // sendet zuerst, gibt danach frei
                m_fenster->statusBar()->showMessage(tr("%1: gesicherte Eingabe geht an den Hauptrechner …").arg(name),
                                                    8000);
            } else {
                QString ziel, fehler;
                const QString vermerk = modus == Netzbetrieb::Modus::Hauptrechner
                                            ? tr("Am Hauptrechner übernommen und verteilt.")
                                            : tr("Ohne Netz übernommen.");
                const bool ok = legeGesicherteEingabeAb(e.pfad, Pruefablage::Uebernommen,
                                                        b->einstellungen().rechnerName, vermerk, &ziel, &fehler);
                b->pruefvermerk(ok ? QStringLiteral("%1 übernommen, abgelegt unter %2")
                                         .arg(e.bereich, QDir::toNativeSeparators(ziel))
                                   : QStringLiteral("FEHLER %1 übernommen, Datei nicht abgelegt: %2").arg(e.bereich, fehler));
                freigeben();
                if (!ok)
                    melde(titel, tr("Übernommen, aber die Datei konnte nicht abgelegt werden: %1").arg(kernText(fehler)));
            }
            fuellen();
        };
        if (!imNetz) {
            weiter(true, {});
            return;
        }
        // Eigener Halter „pruefliste“: die Seite im Hauptfenster bleibt unberührt.
        m_pruefAnfrage = true;
        *anfrage = e.bereich;
        auto verbindung = std::make_shared<QMetaObject::Connection>();
        auto beantwortet = std::make_shared<bool>(false);
        *verbindung = connect(b, &Netzbetrieb::bereichErgebnis, dlg,
                              [verbindung, beantwortet, weiter, bereich = e.bereich](const QString &bb, bool erteilt,
                                                                                     const QString &bei) {
                                  if (bb != bereich || *beantwortet)
                                      return;
                                  *beantwortet = true;
                                  QObject::disconnect(*verbindung);
                                  weiter(erteilt, bei);
                              },
                              Qt::QueuedConnection); // Rückfrage nicht im Nachrichtenhandler des Netzbetriebs
        QTimer::singleShot(15000, dlg, [this, verbindung, beantwortet, freigeben, titel, fuellen, anfrage] {
            if (*beantwortet)
                return;
            *beantwortet = true;
            QObject::disconnect(*verbindung);
            m_pruefAnfrage = false;
            anfrage->clear();
            freigeben();
            melde(titel, tr("Der Hauptrechner hat nicht geantwortet. Bitte später erneut versuchen."));
            fuellen();
        });
        b->bereichAnfordern(e.bereich, kHalterPruefliste);
        if (m_pruefAnfrage)
            fuellen(); // Knöpfe sperren, bis die Antwort da ist
    });

    // --- Verwerfen -----------------------------------------------------------
    connect(verwerfen, &QPushButton::clicked, dlg, [this, b, gewaehlt, fuellen] {
        const auto g = gewaehlt();
        if (!g || m_pruefAnfrage)
            return;
        const GesicherteEingabe e = *g;
        const QString titel = tr("Eingabe verwerfen");
        if (!b->pruefeintragUnterwegs(e.pfad).isEmpty()) {
            melde(titel, tr("Die Eingabe wird gerade an den Hauptrechner übertragen."));
            return;
        }
        if (!frage(titel, tr("Die gesicherte Eingabe zu %1 vom %2 nicht übernehmen?\n\nDie Datei wird in den Ordner "
                             "„verworfen“ verschoben und bleibt dort erhalten.")
                              .arg(bereichText(m_fenster->veranstaltung(), e), zeitText(e.zeit))))
            return;
        QString ziel, fehler;
        if (!legeGesicherteEingabeAb(e.pfad, Pruefablage::Verworfen, b->einstellungen().rechnerName,
                                     tr("Von Hand verworfen."), &ziel, &fehler)) {
            melde(titel, tr("Die Datei konnte nicht beiseitegelegt werden: %1").arg(kernText(fehler)));
            return;
        }
        b->pruefvermerk(QStringLiteral("%1 verworfen, abgelegt unter %2").arg(e.bereich, QDir::toNativeSeparators(ziel)));
        fuellen();
    });
    // Geschlossen, während die Sperre angefragt ist: Anfrage zurückgeben.
    connect(dlg, &QObject::destroyed, this, [this, anfrage] {
        m_pruefAnfrage = false;
        if (!anfrage->isEmpty() && m_betrieb)
            m_betrieb->bereichFreigeben(*anfrage, kHalterPruefliste);
    });

    fuellen();
    dlg->show();
}

} // namespace tz
