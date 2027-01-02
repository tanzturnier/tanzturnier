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

#include <functional>
#include <memory>
#include <optional>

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

namespace {

// Was das Fenster von der Netzanbindung braucht; sie überlebt es.
struct Prueflistenzugang {
    Hauptfenster *fenster;
    Netzbetrieb *betrieb;
    bool &wartet; // auf die Sperre eines Bereichs
    std::function<bool(const QString &titel, const QString &text)> frage;
    std::function<void(const QString &titel, const QString &text)> melde;
    std::function<void(const GesicherteEingabe &)> uebernehmeCheckins, uebernehmeZahlungen;
};

// Die Übersetzungen gehören zur Netzanbindung, deshalb überall NetzAnbindung::tr.
class Prueflistenfenster final : public QDialog {
public:
    explicit Prueflistenfenster(const Prueflistenzugang &z);
    // Bereich, dessen Sperre gerade angefragt ist; leer = keiner. Geteilt, weil er das Fenster überlebt.
    std::shared_ptr<QString> anfragebereich() const { return m_anfrage; }
    void fuelle();

private:
    using Modus = Netzbetrieb::Modus;
    void baue();
    void verbinde();
    std::optional<GesicherteEingabe> gewaehlt() const;
    QString hindernis(const GesicherteEingabe &e) const;
    QString zustand(const GesicherteEingabe &e) const;
    QString eintragHtml(const GesicherteEingabe &e, const QString &hindernis, bool unterwegs) const;
    void zeigeVergleich();
    QString signatur() const;
    void fuelleTabelle(const QString &vorher);
    void uebernimm();
    void fordereSperre(const GesicherteEingabe &e);
    void sperreAbgelaufen(const GesicherteEingabe &e);
    void sperreBeantwortet(const GesicherteEingabe &e, Modus modus, bool erteilt, const QString &bei);
    void uebernimmMitSperre(const GesicherteEingabe &e, Modus modus);
    void legeAb(const GesicherteEingabe &e, Modus modus);
    void gibFrei(const QString &bereich);
    void verwirf();

    Prueflistenzugang m_z;
    QTableWidget *m_tab = nullptr;
    QTextBrowser *m_vergleich = nullptr;
    QPushButton *m_uebernehmen = nullptr, *m_verwerfen = nullptr;
    QList<GesicherteEingabe> m_eintraege;
    std::shared_ptr<QString> m_anfrage = std::make_shared<QString>();
    QString m_signatur; // Dateien, laufende Übernahmen und Stand der letzten Anzeige
};

Prueflistenfenster::Prueflistenfenster(const Prueflistenzugang &z) : QDialog(z.fenster), m_z(z)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setObjectName(QStringLiteral("pruefliste"));
    setWindowTitle(NetzAnbindung::tr("Nicht übertragene Eingaben"));
    resize(860, 560);
    baue();
    verbinde();
}

void Prueflistenfenster::baue()
{
    auto *lay = new QVBoxLayout(this);
    auto *intro = new QLabel(NetzAnbindung::tr("Eingaben dieses Rechners, die der Hauptrechner nicht übernommen hat (abgelehnt oder "
                                               "Bearbeitung verloren). „Übernehmen“ holt die Bearbeitung des Bereichs für diesen Rechner "
                                               "und schickt den gesicherten Stand auf dem normalen Weg. „Verwerfen“ legt die Datei "
                                               "beiseite – gelöscht wird nichts."));
    intro->setWordWrap(true);
    lay->addWidget(intro);
    m_tab = new QTableWidget(0, 5);
    m_tab->setObjectName(QStringLiteral("prueflisteTabelle"));
    m_tab->setHorizontalHeaderLabels({NetzAnbindung::tr("Bereich"), NetzAnbindung::tr("Zeit"), NetzAnbindung::tr("Rechner"),
                                      NetzAnbindung::tr("Grund"), NetzAnbindung::tr("Zustand")});
    m_tab->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tab->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tab->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tab->verticalHeader()->hide();
    lay->addWidget(m_tab, 2);
    m_vergleich = new QTextBrowser;
    m_vergleich->setObjectName(QStringLiteral("prueflisteVergleich"));
    lay->addWidget(m_vergleich, 3);
    auto *knoepfe = new QDialogButtonBox;
    m_uebernehmen = knoepfe->addButton(NetzAnbindung::tr("Übernehmen …"), QDialogButtonBox::ActionRole);
    m_uebernehmen->setObjectName(QStringLiteral("prueflisteUebernehmen"));
    m_verwerfen = knoepfe->addButton(NetzAnbindung::tr("Verwerfen …"), QDialogButtonBox::ActionRole);
    m_verwerfen->setObjectName(QStringLiteral("prueflisteVerwerfen"));
    auto *ordner = knoepfe->addButton(NetzAnbindung::tr("Ordner öffnen"), QDialogButtonBox::HelpRole);
    knoepfe->addButton(QDialogButtonBox::Close);
    lay->addWidget(knoepfe);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::close);
    connect(ordner, &QPushButton::clicked, this, [b = m_z.betrieb] {
        QDir().mkpath(b->nichtUebertragenOrdner());
        QDesktopServices::openUrl(QUrl::fromLocalFile(b->nichtUebertragenOrdner()));
    });
}

void Prueflistenfenster::verbinde()
{
    connect(m_tab, &QTableWidget::currentCellChanged, this, [this] { zeigeVergleich(); });
    connect(m_z.betrieb, &Netzbetrieb::uebertragungGeaendert, this, [this] { fuelle(); });
    connect(m_z.betrieb, &Netzbetrieb::pruefeintragErledigt, this, [this] { fuelle(); }, Qt::QueuedConnection);
    connect(m_z.fenster, &Hauptfenster::standGeaendert, this, [this] {
        m_signatur.clear(); // Vergleich und Zustand hängen am Stand
        fuelle();
    });
    connect(m_uebernehmen, &QPushButton::clicked, this, [this] { uebernimm(); });
    connect(m_verwerfen, &QPushButton::clicked, this, [this] { verwirf(); });
}

std::optional<GesicherteEingabe> Prueflistenfenster::gewaehlt() const
{
    const int r = m_tab->currentRow();
    if (r < 0 || r >= m_eintraege.size())
        return std::nullopt;
    return m_eintraege.at(r);
}

// --- Anzeige ---------------------------------------------------------------
QString Prueflistenfenster::hindernis(const GesicherteEingabe &e) const
{
    return m_z.fenster->zeigtAuswahl() ? NetzAnbindung::tr("Keine Veranstaltung geöffnet.")
                                       : prueflisteHindernis(m_z.fenster->veranstaltung(), e);
}

QString Prueflistenfenster::zustand(const GesicherteEingabe &e) const
{
    const Veranstaltung &v = m_z.fenster->veranstaltung();
    if (!e.lesbar())
        return NetzAnbindung::tr("unlesbar");
    if (!m_z.betrieb->pruefeintragUnterwegs(e.pfad).isEmpty())
        return NetzAnbindung::tr("wird übertragen …");
    if (m_z.fenster->zeigtAuswahl() || e.veranstaltung != QString::fromStdString(v.kennung))
        return NetzAnbindung::tr("andere Veranstaltung");
    if (!prueflisteHindernis(v, e).isEmpty())
        return NetzAnbindung::tr("nicht übernehmbar");
    return NetzAnbindung::tr("offen");
}

QString Prueflistenfenster::eintragHtml(const GesicherteEingabe &e, const QString &hindernis, bool unterwegs) const
{
    const Veranstaltung &v = m_z.fenster->veranstaltung();
    QString h = NetzAnbindung::tr("<p><b>%1</b> · gesichert %2 · %3<br>Grund: %4<br><small>%5</small></p>")
                    .arg(bereichText(v, e).toHtmlEscaped(), zeitText(e.zeit), rechnerText(e).toHtmlEscaped(),
                         (e.lesbar() ? e.grund : e.fehler).toHtmlEscaped(),
                         QDir::toNativeSeparators(e.pfad).toHtmlEscaped());
    if (unterwegs)
        h += NetzAnbindung::tr("<p><b>Wird gerade an den Hauptrechner übertragen …</b></p>");
    else if (!hindernis.isEmpty())
        h += NetzAnbindung::tr("<p style='color:%1'><b>Nicht übernehmbar:</b> %2</p>")
                 .arg(htmlFarbe(Farbrolle::Fehler), hindernis.toHtmlEscaped());
    if (!e.lesbar() || m_z.fenster->zeigtAuswahl() || e.veranstaltung != QString::fromStdString(v.kennung))
        return h;
    h += NetzAnbindung::tr("<p>Vergleich mit dem aktuellen Stand:</p>") + vergleichHtml(vergleicheMitStand(v, e));
    if (e.nurTeam)
        h += NetzAnbindung::tr("<p>Übernehmen ändert nur die Aufstellung. Runden und Wertungen bleiben, wie sie sind.</p>");
    else if (netz::turnierAusBereich(e.bereich))
        h += NetzAnbindung::tr("<p>Übernehmen ersetzt den <b>ganzen</b> Turnierstand durch die Sicherung – auch Runden und "
                               "Wertungen, die seitdem eingegeben wurden.</p>");
    if (const QStringList weg = prueflisteVerlust(v, e); !weg.isEmpty())
        h += NetzAnbindung::tr("<p style='color:%1'><b>Achtung, das geht dabei verloren:</b> %2.</p>")
                 .arg(htmlFarbe(Farbrolle::Fehler), weg.join(QStringLiteral(", ")).toHtmlEscaped());
    return h;
}

void Prueflistenfenster::zeigeVergleich()
{
    const auto e = gewaehlt();
    m_verwerfen->setEnabled(e.has_value() && !m_z.wartet);
    if (!e) {
        m_uebernehmen->setEnabled(false);
        m_vergleich->setHtml(NetzAnbindung::tr("<p>Keine nicht übertragenen Eingaben vorhanden.</p>"));
        return;
    }
    const bool unterwegs = !m_z.betrieb->pruefeintragUnterwegs(e->pfad).isEmpty();
    const QString grund = hindernis(*e), h = eintragHtml(*e, grund, unterwegs);
    m_uebernehmen->setEnabled(!m_z.wartet && grund.isEmpty() && !unterwegs);
    if (m_vergleich->property("quelle").toString() == h)
        return;
    const int pos = m_vergleich->verticalScrollBar()->value();
    m_vergleich->setHtml(h);
    m_vergleich->setProperty("quelle", h);
    m_vergleich->verticalScrollBar()->setValue(pos);
}

QString Prueflistenfenster::signatur() const
{
    QString sig = QString::fromStdString(m_z.fenster->veranstaltung().kennung) + QString::number(m_z.wartet)
                  + QString::number(m_z.fenster->zeigtAuswahl());
    for (const QFileInfo &fi : QDir(m_z.betrieb->nichtUebertragenOrdner()).entryInfoList({QStringLiteral("*.json")}, QDir::Files))
        sig += fi.fileName() + QString::number(fi.lastModified().toMSecsSinceEpoch()) + m_z.betrieb->pruefeintragUnterwegs(fi.absoluteFilePath());
    return sig;
}

// Neu aufbauen nur, wenn sich Dateien, laufende Übernahmen oder der Stand
// geändert haben (uebertragungGeaendert kommt auch ohne Änderung).
void Prueflistenfenster::fuelle()
{
    const QString sig = signatur();
    if (sig == m_signatur)
        return;
    m_signatur = sig;
    const int alt = m_tab->currentRow();
    const QString vorher = alt >= 0 && alt < m_eintraege.size() ? m_eintraege.at(alt).pfad : QString();
    m_eintraege = gesicherteEingaben(m_z.betrieb->einstellungen().datenOrdner);
    fuelleTabelle(vorher);
    zeigeVergleich();
}

// `vorher`: Datei, die bisher gewählt war; ohne sie die erste Zeile.
void Prueflistenfenster::fuelleTabelle(const QString &vorher)
{
    const QSignalBlocker sperre(m_tab);
    m_tab->setRowCount(static_cast<int>(m_eintraege.size()));
    int wahl = m_eintraege.isEmpty() ? -1 : 0;
    for (int i = 0; i < m_eintraege.size(); ++i) {
        const GesicherteEingabe &e = m_eintraege.at(i);
        if (e.pfad == vorher)
            wahl = i;
        const QStringList w{bereichText(m_z.fenster->veranstaltung(), e), zeitText(e.zeit), rechnerText(e),
                            e.lesbar() ? e.grund : kernText(e.fehler), zustand(e)};
        for (int s = 0; s < 5; ++s)
            m_tab->setItem(i, s, new QTableWidgetItem(w[s]));
    }
    m_tab->resizeColumnsToContents();
    m_tab->setCurrentCell(wahl, 0);
}

// --- Übernehmen ------------------------------------------------------------
QString uebernahmetitel() { return NetzAnbindung::tr("Eingabe übernehmen"); }

QString uebernahmefrage(const Veranstaltung &v, const GesicherteEingabe &e, const QString &name)
{
    const QList<Pruefunterschied> u = vergleicheMitStand(v, e);
    QString text = e.nurTeam ? NetzAnbindung::tr("%1: Aufstellung aus der Sicherung vom %2 eintragen?").arg(name, zeitText(e.zeit))
                             : NetzAnbindung::tr("%1 durch die Sicherung vom %2 ersetzen?").arg(name, zeitText(e.zeit));
    text += u.isEmpty() ? NetzAnbindung::tr("\n\nKein Unterschied zum aktuellen Stand.")
                        : NetzAnbindung::tr("\n\nUnterschiede (aktuell → gesichert):\n%1").arg(vergleichText(u));
    if (e.nurTeam)
        text += NetzAnbindung::tr("\n\nRunden und Wertungen bleiben, wie sie sind.");
    else if (netz::turnierAusBereich(e.bereich))
        text += NetzAnbindung::tr("\n\nDer ganze Turnierstand wird ersetzt – auch Runden und Wertungen, die seitdem "
                                  "eingegeben wurden.");
    if (const QStringList weg = prueflisteVerlust(v, e); !weg.isEmpty())
        text += NetzAnbindung::tr("\n\nACHTUNG, das geht dabei verloren: %1.").arg(weg.join(QStringLiteral(", ")));
    return text;
}

void Prueflistenfenster::uebernimm()
{
    const auto g = gewaehlt();
    if (!g || m_z.wartet)
        return;
    const GesicherteEingabe e = *g;
    if (m_z.fenster->zeigtAuswahl()) {
        m_z.melde(uebernahmetitel(), NetzAnbindung::tr("Bitte zuerst die Veranstaltung öffnen."));
        return;
    }
    if (const QString h = prueflisteHindernis(m_z.fenster->veranstaltung(), e); !h.isEmpty()) {
        m_z.melde(uebernahmetitel(), h);
        return;
    }
    const Modus modus = m_z.betrieb->modus();
    if (modus == Modus::Arbeitsplatz && !m_z.betrieb->kannBuchen()) {
        m_z.melde(uebernahmetitel(), NetzAnbindung::tr("Warten auf Verbindung zum Hauptrechner – übernehmen geht erst wieder mit Verbindung."));
        return;
    }
    if (e.bereich == kPruefCheckin || e.bereich == kPruefStartgeld) {
        (e.bereich == kPruefCheckin ? m_z.uebernehmeCheckins : m_z.uebernehmeZahlungen)(e);
        fuelle();
    } else if (modus == Modus::Aus) {
        sperreBeantwortet(e, modus, true, {});
    } else {
        fordereSperre(e);
    }
}

// Eigener Halter „pruefliste“: die Seite im Hauptfenster bleibt unberührt.
void Prueflistenfenster::fordereSperre(const GesicherteEingabe &e)
{
    Netzbetrieb *b = m_z.betrieb;
    m_z.wartet = true;
    *m_anfrage = e.bereich;
    auto verbindung = std::make_shared<QMetaObject::Connection>();
    auto beantwortet = std::make_shared<bool>(false);
    *verbindung = connect(b, &Netzbetrieb::bereichErgebnis, this,
                          [this, verbindung, beantwortet, e, modus = b->modus()](const QString &bereich, bool erteilt, const QString &bei) {
                              if (bereich != e.bereich || *beantwortet)
                                  return;
                              *beantwortet = true;
                              QObject::disconnect(*verbindung);
                              sperreBeantwortet(e, modus, erteilt, bei);
                          },
                          Qt::QueuedConnection); // Rückfrage nicht im Nachrichtenhandler des Netzbetriebs
    QTimer::singleShot(15000, this, [this, verbindung, beantwortet, e] {
        if (*beantwortet)
            return;
        *beantwortet = true;
        QObject::disconnect(*verbindung);
        sperreAbgelaufen(e);
    });
    b->bereichAnfordern(e.bereich, kHalterPruefliste);
    if (m_z.wartet)
        fuelle(); // Knöpfe sperren, bis die Antwort da ist
}

void Prueflistenfenster::sperreAbgelaufen(const GesicherteEingabe &e)
{
    m_z.wartet = false;
    m_anfrage->clear();
    gibFrei(e.bereich);
    m_z.melde(uebernahmetitel(), NetzAnbindung::tr("Der Hauptrechner hat nicht geantwortet. Bitte später erneut versuchen."));
    fuelle();
}

// Nur mit Netz gefragt: ohne gibt es keine Sperre, die zurückgehen müsste.
void Prueflistenfenster::gibFrei(const QString &bereich)
{
    m_z.betrieb->bereichFreigeben(bereich, kHalterPruefliste);
}

// Antwort auf die Sperre (am Hauptrechner und ohne Netz sofort).
void Prueflistenfenster::sperreBeantwortet(const GesicherteEingabe &e, Modus modus, bool erteilt, const QString &bei)
{
    m_z.wartet = false;
    m_anfrage->clear();
    if (erteilt) {
        uebernimmMitSperre(e, modus);
    } else {
        const QString name = sperrbereichName(m_z.fenster->veranstaltung(), e.bereich);
        gibFrei(e.bereich);
        m_z.melde(uebernahmetitel(), bei.isEmpty() ? NetzAnbindung::tr("%1 ist für diesen Rechner gerade nicht freigegeben.").arg(name)
                                                   : NetzAnbindung::tr("%1 wird gerade an Rechner „%2“ bearbeitet. Bitte später erneut "
                                                                       "versuchen.")
                                                         .arg(name, bei));
    }
    fuelle();
}

void Prueflistenfenster::uebernimmMitSperre(const GesicherteEingabe &e, Modus modus)
{
    const auto freigeben = [this, modus, &e] {
        if (modus != Modus::Aus)
            gibFrei(e.bereich);
    };
    const QString name = sperrbereichName(m_z.fenster->veranstaltung(), e.bereich);
    const GesicherteEingabe frisch = leseGesicherteEingabe(e.pfad); // Datei kann inzwischen weg sein
    const QString grund = QFileInfo::exists(e.pfad) ? prueflisteHindernis(m_z.fenster->veranstaltung(), frisch)
                                                    : NetzAnbindung::tr("Die Datei gibt es nicht mehr.");
    if (!grund.isEmpty()) {
        freigeben();
        m_z.melde(uebernahmetitel(), grund);
        return;
    }
    if (!m_z.frage(uebernahmetitel(), uebernahmefrage(m_z.fenster->veranstaltung(), frisch, name))) {
        freigeben();
        return;
    }
    if (QString f; !m_z.fenster->uebernehmeGesicherteEingabe(frisch, &f)) {
        freigeben();
        m_z.melde(uebernahmetitel(), NetzAnbindung::tr("Nicht übernommen: %1").arg(f));
        return;
    }
    if (modus != Modus::Arbeitsplatz) {
        legeAb(e, modus);
        return;
    }
    // Ablage erst nach Bestätigung durch den Hauptrechner.
    m_z.betrieb->pruefeintragGestellt(e.bereich, e.pfad);
    freigeben(); // sendet zuerst, gibt danach frei
    m_z.fenster->statusBar()->showMessage(NetzAnbindung::tr("%1: gesicherte Eingabe geht an den Hauptrechner …").arg(name), 8000);
}

void Prueflistenfenster::legeAb(const GesicherteEingabe &e, Modus modus)
{
    Netzbetrieb *b = m_z.betrieb;
    QString ziel, fehler;
    const QString vermerk = modus == Modus::Hauptrechner ? NetzAnbindung::tr("Am Hauptrechner übernommen und verteilt.")
                                                         : NetzAnbindung::tr("Ohne Netz übernommen.");
    const bool ok = legeGesicherteEingabeAb(e.pfad, Pruefablage::Uebernommen, b->einstellungen().rechnerName, vermerk, &ziel, &fehler);
    b->pruefvermerk(ok ? QStringLiteral("%1 übernommen, abgelegt unter %2").arg(e.bereich, QDir::toNativeSeparators(ziel))
                       : QStringLiteral("FEHLER %1 übernommen, Datei nicht abgelegt: %2").arg(e.bereich, fehler));
    if (modus != Modus::Aus)
        gibFrei(e.bereich);
    if (!ok)
        m_z.melde(uebernahmetitel(), NetzAnbindung::tr("Übernommen, aber die Datei konnte nicht abgelegt werden: %1").arg(kernText(fehler)));
}

// --- Verwerfen -------------------------------------------------------------
void Prueflistenfenster::verwirf()
{
    const auto g = gewaehlt();
    if (!g || m_z.wartet)
        return;
    const GesicherteEingabe e = *g;
    Netzbetrieb *b = m_z.betrieb;
    const QString titel = NetzAnbindung::tr("Eingabe verwerfen");
    if (!b->pruefeintragUnterwegs(e.pfad).isEmpty()) {
        m_z.melde(titel, NetzAnbindung::tr("Die Eingabe wird gerade an den Hauptrechner übertragen."));
        return;
    }
    if (!m_z.frage(titel, NetzAnbindung::tr("Die gesicherte Eingabe zu %1 vom %2 nicht übernehmen?\n\nDie Datei wird in den Ordner "
                                            "„verworfen“ verschoben und bleibt dort erhalten.")
                              .arg(bereichText(m_z.fenster->veranstaltung(), e), zeitText(e.zeit))))
        return;
    QString ziel, fehler;
    if (!legeGesicherteEingabeAb(e.pfad, Pruefablage::Verworfen, b->einstellungen().rechnerName,
                                 NetzAnbindung::tr("Von Hand verworfen."), &ziel, &fehler)) {
        m_z.melde(titel, NetzAnbindung::tr("Die Datei konnte nicht beiseitegelegt werden: %1").arg(kernText(fehler)));
        return;
    }
    b->pruefvermerk(QStringLiteral("%1 verworfen, abgelegt unter %2").arg(e.bereich, QDir::toNativeSeparators(ziel)));
    fuelle();
}

} // namespace

void NetzAnbindung::prueflisteDialog()
{
    if (m_pruefDlg) {
        m_pruefDlg->raise();
        m_pruefDlg->activateWindow();
        return;
    }
    m_pruefAnfrage = false;
    auto *dlg = new Prueflistenfenster({m_fenster, betrieb(), m_pruefAnfrage,
                                        [this](const QString &titel, const QString &text) { return frage(titel, text); },
                                        [this](const QString &titel, const QString &text) { melde(titel, text); },
                                        [this](const GesicherteEingabe &e) { uebernehmeCheckins(e); },
                                        [this](const GesicherteEingabe &e) { uebernehmeZahlungen(e); }});
    m_pruefDlg = dlg;
    // Geschlossen, während die Sperre angefragt ist: Anfrage zurückgeben.
    connect(dlg, &QObject::destroyed, this, [this, anfrage = dlg->anfragebereich()] {
        m_pruefAnfrage = false;
        if (!anfrage->isEmpty() && m_betrieb)
            m_betrieb->bereichFreigeben(*anfrage, kHalterPruefliste);
    });
    dlg->fuelle();
    dlg->show();
}

} // namespace tz
