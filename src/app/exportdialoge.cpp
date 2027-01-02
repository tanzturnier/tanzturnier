#include "exportdialoge.h"
#include "esvzugang.h"
#include "esv/esvclient.h"
#include "lizenz/lizenzablage.h"
#include "lizenzdialog.h"
#include "anzeigenamen.h"

#include "sprache.h"
#include "systemfarben.h"

#include "kern/regelfassung.h"
#include "kern/testmodus.h"

#include "druckoptionen.h"
#include "liveexport.h"
#include "seiten.h"
#include "systemmeldung.h"

#include <QHash>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSaveFile>
#include <QScrollArea>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QPlainTextEdit>
#include <QTabWidget>
#include <QTextBrowser>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <set>

namespace tz {

namespace {

// Fehlermeldungen im Bericht: Farbe aus der Farbtabelle (Hell/Dunkel).
QString fehlerHtml(const QString &text)
{
    return QStringLiteral("<p style='color:%1'><b>%2</b></p>").arg(htmlFarbe(Farbrolle::Fehler), text);
}
QString fehlerSpan(const QString &text)
{
    return QStringLiteral("<span style='color:%1'><b>%2</b></span>").arg(htmlFarbe(Farbrolle::Fehler), text);
}

QString qs(const std::string &s) { return QString::fromStdString(s); }

bool rueckfrage(QWidget *eltern, const QString &titel, const QString &text, const QString &jaText = {})
{
    if (exportErsatz().rueckfrage)
        return exportErsatz().rueckfrage(titel, text);
    QMessageBox m(QMessageBox::Question, titel, text, QMessageBox::NoButton, eltern);
    alsSheet(&m); // macOS: Sheet am Exportdialog
    QPushButton *ja = m.addButton(jaText.isEmpty() ? QObject::tr("Trotzdem exportieren") : jaText, QMessageBox::AcceptRole);
    m.setDefaultButton(m.addButton(QObject::tr("Abbrechen"), QMessageBox::RejectRole));
    Systemmeldung::zeige(m, titel);
    return m.clickedButton() == ja;
}

QString esc(const QString &s) { return s.toHtmlEscaped(); }

constexpr const char *kHtml = "htmlExport/";
constexpr const char *kEsv = "esvExport/";
QString schluessel(const char *gruppe, const char *name) { return QLatin1String(gruppe) + QLatin1String(name); }

} // namespace

ExportErsatz &exportErsatz()
{
    static ExportErsatz e;
    return e;
}

namespace {
Lizenzpruefung lizenzAm(const QDate &tag)
{
    return exportErsatz().lizenz ? exportErsatz().lizenz(tag) : eingetrageneLizenz(tag);
}
} // namespace

Lizenzpruefung programmlizenzAm(const QDate &tag) { return lizenzAm(tag); }

QDate lizenztag(const Veranstaltung &v, const Turnier &t)
{
    for (const std::string &s : {t.datum, v.datumVon})
        if (const QDate d = QDate::fromString(qs(s).left(10), Qt::ISODate); d.isValid())
            return d;
    return QDate::currentDate();
}

QString esvTestsperre(const Veranstaltung &v)
{
    return istTestveranstaltung(v) ? EsvDialog::tr("Testveranstaltung: Es wird nichts an die ESV gesendet.") : QString();
}

bool esvVersandlizenzFehlt(const Veranstaltung &v)
{
    if (istTestveranstaltung(v))
        return false;
    QHash<QDate, bool> frei; // meist ein bis drei Tage: jeden nur einmal prüfen
    for (const Turnier &t : v.turniere) {
        // Ältere Dateien führen bei WDSF-Turnieren die Nummer der WDSF in diesem Feld.
        if (t.ablauf.esvErstellt || verbandDesTurniers(t) != Verband::DTV || qs(t.turnierNummer).trimmed().toInt() <= 0)
            continue;
        const QDate tag = lizenztag(v, t);
        if (!frei.contains(tag))
            frei.insert(tag, lizenzAm(tag).erlaubt(Lizenzmodul::Dtv));
        if (!frei.value(tag))
            return true;
    }
    return false;
}

QString esvHerunterladenHinweis()
{
    if (lizenzAm(QDate::currentDate()).erlaubt(Lizenzmodul::Dtv))
        return {};
    return EsvDialog::tr("Herunterladen geht ohne Programmlizenz. Um später Ergebnisse an die ESV zu senden, brauchen Sie eine "
                         "(Modul DTV, Hilfe → Programmlizenz …).");
}

// ---------------------------------------------------------------------------
// HTML-Export
// ---------------------------------------------------------------------------

// Aufbau des Fensters; die Felder entstehen in der Reihenfolge, in der die Tabulatortaste sie erreicht.
struct HtmlExportDialog::Aufbau {
    Q_DECLARE_TR_FUNCTIONS(tz::HtmlExportDialog)
public:
    static QFormLayout *formular(HtmlExportDialog *d)
    {
        auto *form = new QFormLayout;
        auto *ordnerZeile = new QHBoxLayout;
        d->m_ordner = new QLineEdit(d);
        d->m_ordner->setObjectName(QStringLiteral("zielordner"));
        auto *waehlen = new QPushButton(tr("Wählen …"), d);
        ordnerZeile->addWidget(d->m_ordner, 1);
        ordnerZeile->addWidget(waehlen);
        form->addRow(tr("Zielordner"), ordnerZeile);
        QObject::connect(waehlen, &QPushButton::clicked, d, &HtmlExportDialog::waehleOrdner);

        auto *umfangZeile = new QHBoxLayout;
        d->m_umfang = new QComboBox(d);
        d->m_umfang->addItem(tr("Ganze Veranstaltung"), static_cast<int>(HtmlUmfang::Veranstaltung));
        d->m_umfang->addItem(tr("Ein Tag"), static_cast<int>(HtmlUmfang::Tag));
        d->m_umfang->addItem(tr("Ein Turnier"), static_cast<int>(HtmlUmfang::Turnier));
        d->m_auswahl = new QComboBox(d);
        umfangZeile->addWidget(d->m_umfang);
        umfangZeile->addWidget(d->m_auswahl, 1);
        form->addRow(tr("Umfang"), umfangZeile);
        d->m_nurGeaenderte = new QCheckBox(tr("Nur geänderte Turniere neu schreiben"), d);
        d->m_nurGeaenderte->setToolTip(tr("Die Übersicht index.html wird immer neu geschrieben."));
        form->addRow(QString(), d->m_nurGeaenderte);

        d->m_titel = new QLineEdit(d);
        d->m_titel->setPlaceholderText(qs(d->m_v.titel).isEmpty() ? tr("Titel der Veranstaltung") : qs(d->m_v.titel));
        d->m_untertitel = new QLineEdit(d);
        d->m_untertitel->setPlaceholderText(tr("Datum und Ort der Veranstaltung"));
        form->addRow(tr("Titel"), d->m_titel);
        form->addRow(tr("Untertitel"), d->m_untertitel);

        auto *farbZeile = new QHBoxLayout;
        d->m_farbschema = new QComboBox(d);
        d->m_farbschema->addItem(tr("Blau"), static_cast<int>(HtmlFarbschema::Blau));
        d->m_farbschema->addItem(tr("Grün"), static_cast<int>(HtmlFarbschema::Gruen));
        d->m_farbschema->addItem(tr("Rot"), static_cast<int>(HtmlFarbschema::Rot));
        d->m_farbschema->addItem(tr("Grau"), static_cast<int>(HtmlFarbschema::Grau));
        d->m_farbschema->addItem(tr("Eigene Farbe"), static_cast<int>(HtmlFarbschema::Eigene));
        d->m_farbe = new QLineEdit(QStringLiteral("#1d4f7a"), d);
        d->m_farbe->setValidator(
            new QRegularExpressionValidator(QRegularExpression(QStringLiteral("#[0-9a-fA-F]{6}")), d->m_farbe));
        d->m_farbe->setMaximumWidth(100);
        d->m_farbe->setToolTip(tr("Farbe als #rrggbb"));
        farbZeile->addWidget(d->m_farbschema);
        farbZeile->addWidget(d->m_farbe);
        farbZeile->addStretch();
        form->addRow(tr("Farbschema"), farbZeile);

        d->m_sprache = new QComboBox(d);
        d->m_sprache->addItem(tr("Deutsch"), static_cast<int>(HtmlSprache::Deutsch));
        d->m_sprache->addItem(tr("Englisch"), static_cast<int>(HtmlSprache::Englisch));
        d->m_sprache->setToolTip(tr("Feste Texte der Seiten; Namen und Tänze bleiben wie erfasst."));
        form->addRow(tr("Sprache"), d->m_sprache);
        auto *formatZeile = new QHBoxLayout;
        d->m_formatHtml = new QCheckBox(tr("Webseiten (.html)"), d);
        d->m_formatText = new QCheckBox(tr("Textdateien (.txt)"), d);
        d->m_formatText->setToolTip(tr("Dieselben Listen als reiner Text (UTF-8, feste Spalten), z. B. für Presse oder "
                                    "Vereinszeitung. Es erscheint nur, was auch auf den Webseiten steht."));
        formatZeile->addWidget(d->m_formatHtml);
        formatZeile->addWidget(d->m_formatText);
        formatZeile->addStretch();
        form->addRow(tr("Formate"), formatZeile);
        return form;
    }

    static QWidget *phasen(HtmlExportDialog *d, QWidget *eltern)
    {
        auto *w = new QWidget(eltern);
        auto *g = new QGridLayout(w);
        g->setContentsMargins(0, 0, 0, 0);
        auto *was = new QLabel(tr("Was je Turnier erscheint, abhängig vom Stand dieses Turniers:"), w);
        was->setWordWrap(true);
        g->addWidget(was, 0, 0, 1, 4);
        const std::array spalten{tr("Vor dem Start"), tr("Nach dem Start"), tr("Nach dem Ende")};
        for (int p = 0; p < 3; ++p)
        {
            auto *kopf = new QLabel(spalten[static_cast<std::size_t>(p)], w);
            if (p == 1)
                kopf->setToolTip(tr("Ab der ersten Runde. Während des Check-ins gilt noch „Vor dem Start“."));
            g->addWidget(kopf, 1, p + 1, Qt::AlignHCenter);
        }
        struct Zeile {
            QString text;
            std::array<bool, 3> moeglich; // ein Ergebnis gibt es nicht vor dem Start, die Wertungstabelle erst am Ende
        };
        const std::array<Zeile, 5> zeilen{{{tr("Turnierleitung und Wertungsrichter"), {true, true, true}},
                                           {tr("Startliste"), {true, true, true}},
                                           {tr("Zwischenstand und Ergebnis"), {false, true, true}},
                                           {tr("Vor- und Zwischenrunden mit Kreuzen"), {false, true, true}},
                                           {tr("Wertungstabelle der Endrunde"), {false, false, true}}}};
        for (std::size_t z = 0; z < zeilen.size(); ++z) {
            const int reihe = static_cast<int>(z) + 2;
            g->addWidget(new QLabel(zeilen[z].text, w), reihe, 0);
            for (std::size_t p = 0; p < 3; ++p) {
                if (!zeilen[z].moeglich[p]) {
                    g->addWidget(new QLabel(QStringLiteral("–"), w), reihe, static_cast<int>(p) + 1, Qt::AlignHCenter);
                    continue;
                }
                auto *c = new QCheckBox(w);
                c->setAccessibleName(QStringLiteral("%1: %2").arg(zeilen[z].text, spalten[p]));
                c->setToolTip(c->accessibleName());
                g->addWidget(c, reihe, static_cast<int>(p) + 1, Qt::AlignHCenter);
                d->m_phasen[z][p] = c;
            }
        }
        d->m_ende = new QComboBox(w);
        d->m_ende->setObjectName(QStringLiteral("turnierendeOnline"));
        d->m_ende->addItem(tr("sobald die Endrunde vollständig gewertet ist"), false);
        d->m_ende->addItem(tr("erst mit „Turnier abschließen“ (nach der Siegerehrung)"), true);
        d->m_ende->setToolTip(tr("Solange das Turnier nicht abgeschlossen ist, steht auf den Seiten nur, dass die Endrunde "
                              "läuft, auch bei einem Export der ganzen Veranstaltung. Bei der ersten Wahl erscheint das Ergebnis, "
                              "sobald die Endrunde ausgewertet ist."));
        auto *endeText = new QLabel(tr("„Nach dem Ende“ beginnt"), w);
        endeText->setBuddy(d->m_ende);
        g->addWidget(endeText, 7, 0);
        g->addWidget(d->m_ende, 7, 1, 1, 3);
        g->setColumnStretch(0, 1);
        return w;
    }

    static QGroupBox *inhalt(HtmlExportDialog *d)
    {
        auto *inhalt = new QGroupBox(tr("Inhalt"), d);
        auto *il = new QVBoxLayout(inhalt);
        il->addWidget(phasen(d, inhalt)); // zuerst erzeugt: Tabulatorfolge wie auf dem Bildschirm
        d->m_suchmaschinen = new QCheckBox(tr("In Suchmaschinen auffindbar"), inhalt);
        d->m_wertungen = new QCheckBox(tr("Wertungen je Wertungsrichter zeigen"), inhalt);
        d->m_gegenRegel = new QCheckBox(tr("auch bei Turnieren, deren Regelwerk das nicht vorsieht (TAF)"), inhalt);
        d->m_gegenRegel->setToolTip(tr("Nach dem TAF-Reglement F.2.7 werden Wertungen nicht veröffentlicht."));
        d->m_vereine = new QCheckBox(tr("Vereine zeigen"), inhalt);
        d->m_nichtDurchgefuehrt = new QCheckBox(tr("Nicht durchgeführte Turniere (ohne Runde) als ausgefallen zeigen"), inhalt);
        d->m_ausgefalleneWeg = new QCheckBox(tr("Ausgefallene Turniere nicht exportieren"), inhalt);
        d->m_suchmaschinen->setToolTip(tr("Ausgeschaltet bitten die Seiten Suchmaschinen, sie nicht aufzunehmen. Namen von "
                                       "Paaren tauchen dann nicht dauerhaft in Suchergebnissen auf. Textdateien (.txt) können diese "
                                       "Bitte nicht enthalten; die Seiten verlinken sie nicht."));
        d->m_paarlisten = new QCheckBox(tr("Verzeichnisse „Alle Paare A–Z“ und „Nach Vereinen“"), inhalt);
        d->m_paarlisten->setToolTip(tr("Zwei Seiten, auf denen Paare und Angehörige ihr Turnier und ihren Platz am schnellsten finden."));
        for (QCheckBox *c : {d->m_suchmaschinen, d->m_wertungen, d->m_gegenRegel, d->m_vereine, d->m_paarlisten, d->m_nichtDurchgefuehrt, d->m_ausgefalleneWeg})
            il->addWidget(c);
        return inhalt;
    }

    static QGroupBox *automatik(HtmlExportDialog *d, QWidget *seite1)
    {
        auto *auto_ = new QGroupBox(tr("Automatisch"), seite1);
        auto *al = new QVBoxLayout(auto_);
        d->m_live = new QCheckBox(tr("Webseiten automatisch aktuell halten"), auto_);
        d->m_live->setObjectName(QStringLiteral("liveExport"));
        d->m_live->setToolTip(tr("Exportiert nach jeder entschiedenen Runde und beim Abschluss, außerdem kurz nach Korrekturen "
                              "und Änderungen an der Startliste. Geschrieben werden nur geänderte Seiten; ist „Nach dem "
                              "Export hochladen“ eingeschaltet, gehen sie gleich ins Netz. Es erscheint nichts, was ein "
                              "Export von Hand nicht auch zeigen würde: Wer weiterkommt, steht im Netz, sobald Sie die nächste "
                              "Runde anlegen, der Sieger, sobald Sie das Turnier abschließen. Gilt für diese Veranstaltung auf diesem Rechner."));
        d->m_liveStand = new QLabel(auto_);
        d->m_liveStand->setWordWrap(true);
        setzeTextrolle(d->m_liveStand, Farbrolle::Gedaempft);
        al->addWidget(d->m_live);
        auto *liveErklaerung = new QLabel(tr("Es gilt die Tabelle oben. Nach jeder entschiedenen Runde wird nur dieses Turnier mit der Übersicht "
                                             "geschrieben, Startlisten, Korrekturen und Änderungen in diesem Dialog kurz danach."),
                                          auto_);
        liveErklaerung->setWordWrap(true);
        al->addWidget(liveErklaerung);
        al->addWidget(d->m_liveStand);
        return auto_;
    }

    static QWidget *vorlage(HtmlExportDialog *d)
    {
        auto *w = new QWidget(d);
        auto *l = new QVBoxLayout(w);
        auto *info = new QLabel(tr("Eigene Kopf- und Fußzeile (HTML) und ein eigenes CSS, z. B. mit Vereinslogo und Link "
                                   "zur Vereinsseite. Die Vorlage wird unverändert eingesetzt; Namen und Ergebnisse "
                                   "bleiben maskiert. Gilt nur für die Webseiten."),
                                w);
        info->setWordWrap(true);
        l->addWidget(info);
        d->m_vorlage = new QGroupBox(tr("Eigenes Layout verwenden"), w);
        d->m_vorlage->setCheckable(true);
        d->m_vorlage->setChecked(false);
        auto *form = new QFormLayout(d->m_vorlage);
        auto wahlZeile = [&](QLineEdit *&feld, const QString &platzhalter, bool ordner) {
            auto *zeile = new QHBoxLayout;
            feld = new QLineEdit(d->m_vorlage);
            feld->setPlaceholderText(platzhalter);
            auto *knopf = new QPushButton(tr("Wählen …"), d->m_vorlage);
            zeile->addWidget(feld, 1);
            zeile->addWidget(knopf);
            QLineEdit *f = feld;
            QObject::connect(knopf, &QPushButton::clicked, d, [d, f, ordner] {
                const QString p = exportErsatz().dateiwahl ? exportErsatz().dateiwahl(f->text())
                                  : ordner ? QFileDialog::getExistingDirectory(d, tr("Vorlagenordner"), f->text())
                                           : QFileDialog::getOpenFileName(d, tr("Eigenes CSS"), f->text(),
                                                                          tr("Stildateien (*.css)"));
                if (!p.isEmpty())
                    f->setText(p);
            });
            return zeile;
        };
        form->addRow(tr("Vorlagenordner"), wahlZeile(d->m_vorlageOrdner, tr("optional: kopf.html, fuss.html, stil.css, Bilder"), true));
        form->addRow(tr("Eigenes CSS"), wahlZeile(d->m_vorlageCss, tr("optional, sonst stil.css aus dem Ordner"), false));
        d->m_stilErsetzen = new QCheckBox(tr("Standardstil ersetzen (nur das eigene CSS einbinden)"), d->m_vorlage);
        form->addRow(QString(), d->m_stilErsetzen);
        d->m_vorlageKopf = new QPlainTextEdit(d->m_vorlage);
        d->m_vorlageKopf->setPlaceholderText(tr("z. B. <a href=\"https://…\"><img src=\"vorlage-logo.png\" alt=\"\"> {{titel}}</a>"));
        d->m_vorlageKopf->setMaximumHeight(80);
        d->m_vorlageFuss = new QPlainTextEdit(d->m_vorlage);
        d->m_vorlageFuss->setPlaceholderText(tr("optional, sonst fuss.html aus dem Ordner"));
        d->m_vorlageFuss->setMaximumHeight(80);
        form->addRow(tr("Kopfzeile (HTML)"), d->m_vorlageKopf);
        form->addRow(tr("Fußzeile (HTML)"), d->m_vorlageFuss);
        l->addWidget(d->m_vorlage);
        QStringList platzhalter;
        for (const auto &[name, bedeutung] : htmlVorlagenPlatzhalter())
            platzhalter << QStringLiteral("<code>%1</code> %2").arg(esc(name), esc(bedeutung));
        auto *hilfe = new QLabel(tr("Platzhalter in Kopf- und Fußzeile:") + QStringLiteral("<br>")
                                     + platzhalter.join(QStringLiteral("<br>"))
                                     + QStringLiteral("<br>")
                                     + tr("Bilder aus dem Vorlagenordner heißen im Export „vorlage-&lt;Dateiname&gt;“."),
                                 w);
        hilfe->setTextFormat(Qt::RichText);
        hilfe->setWordWrap(true);
        l->addWidget(hilfe);
        l->addStretch();
        return w;
    }

    static QDialogButtonBox *knoepfe(HtmlExportDialog *d)
    {
        auto *knoepfe = new QDialogButtonBox(d);
        // Hauptaktion als AcceptRole: der Stil setzt sie an die Plattformstelle (macOS ganz
        // rechts, Windows links von „Schließen“). accepted() ist bewusst nicht verbunden.
        d->m_exportieren = knoepfe->addButton(tr("Exportieren"), QDialogButtonBox::AcceptRole);
        d->m_exportieren->setDefault(true);
        d->m_abbrechen = knoepfe->addButton(tr("Abbrechen"), QDialogButtonBox::ActionRole);
        d->m_abbrechen->setVisible(false);
        QObject::connect(d->m_abbrechen, &QPushButton::clicked, d, [d] {
            d->m_abbruch = true;
            if (d->m_abbrechenAktion)
                d->m_abbrechenAktion();
        });
        d->m_ordnerOeffnen = knoepfe->addButton(tr("Ordner öffnen"), QDialogButtonBox::ActionRole);
        d->m_browser = knoepfe->addButton(tr("Lokale Kopie ansehen"), QDialogButtonBox::ActionRole);
        knoepfe->addButton(tr("Schließen"), QDialogButtonBox::RejectRole);
        d->m_browser->setToolTip(tr("Zeigt die Seiten aus dem Zielordner auf diesem Rechner, nicht die im Internet."));
        d->m_ordnerOeffnen->setEnabled(false);
        d->m_browser->setEnabled(false);
        QObject::connect(d->m_exportieren, &QPushButton::clicked, d, [d] { d->exportiere(); });
        QObject::connect(d->m_ordnerOeffnen, &QPushButton::clicked, d,
                [d] { QDesktopServices::openUrl(QUrl::fromLocalFile(d->zielordner())); });
        QObject::connect(d->m_browser, &QPushButton::clicked, d, [d] {
            QDesktopServices::openUrl(QUrl::fromLocalFile(QDir(d->zielordner()).filePath(QStringLiteral("index.html"))));
        });
        QObject::connect(knoepfe, &QDialogButtonBox::rejected, d, &QDialog::reject);
        return knoepfe;
    }

    static void stelleWertungenEin(HtmlExportDialog *d)
    {
        // Ohne Einzelwertungen gibt es keine Wertungstabelle.
        const auto wertungstabelleSperren = [d](bool an) {
            QCheckBox *c = d->m_phasen[4][2];
            c->setEnabled(an);
            c->setToolTip(an ? c->accessibleName() : tr("Braucht „Wertungen je Wertungsrichter zeigen“."));
        };
        wertungstabelleSperren(d->m_wertungen->isChecked());
        QObject::connect(d->m_wertungen, &QCheckBox::toggled, d, wertungstabelleSperren);
        d->m_gegenRegel->setVisible(std::any_of(d->m_v.turniere.begin(), d->m_v.turniere.end(), [d](const Turnier &t) {
            return !regelnDesTurniers(d->m_v, t).regeln.schalter.einzelwertungenVeroeffentlichen;
        }));
        d->m_gegenRegel->setEnabled(d->m_wertungen->isChecked());
        QObject::connect(d->m_wertungen, &QCheckBox::toggled, d->m_gegenRegel, &QCheckBox::setEnabled);
    }

    static void verbinde(HtmlExportDialog *d)
    {
        // Umschalten wirkt sofort: die aktuellen Einstellungen gelten dann für den
        // automatischen Export dieser Veranstaltung.
        QObject::connect(d->m_live, &QCheckBox::toggled, d, [d](bool an) {
            if (an && d->zielordner().isEmpty()) {
                d->m_live->setChecked(false);
                d->m_bericht->setHtml(fehlerHtml(tr("Für den automatischen Export bitte zuerst einen Zielordner wählen.")));
                return;
            }
            if (an && !d->ordnerErlaubt(d->zielordner())) {
                d->m_live->setChecked(false);
                return;
            }
            d->merkeJeVeranstaltung();
            d->zeigeLiveStand();
        });
        // Einstellungen gelten auch ohne Export von Hand: für den automatischen
        // Export und damit eingerichtete Zugangsdaten nicht verloren gehen.
        QObject::connect(d, &QDialog::finished, d, [d] {
            d->merkeKennwort();
            if (d->m_hochladen->isChecked())
                merkeZugang(d->zugang());
            // Ein neuer Zielordner für den automatischen Export braucht dieselbe
            // Zustimmung wie beim Export von Hand; sonst bleibt der alte.
            if (const auto e = ladeExportEinstellungen(d->m_v);
                d->m_live->isChecked() && e && e->ordner != d->zielordner() && !d->ordnerErlaubt(d->zielordner()))
                d->m_ordner->setText(e->ordner);
            d->merkeJeVeranstaltung();
        });
    }
};

HtmlExportDialog::HtmlExportDialog(const Veranstaltung &v, int turnierIndex, QWidget *eltern)
    : QDialog(eltern), m_v(v), m_turnier(turnierIndex)
{
    setWindowTitle(tr("Ergebnisse als Webseiten exportieren"));
    auto *haupt = new QVBoxLayout(this);
    auto *reiter = new QTabWidget(this);
    haupt->addWidget(reiter);
    auto *seite1 = new QWidget(reiter);
    auto *l = new QVBoxLayout(seite1);
    reiter->addTab(rollbar(seite1), tr("Export"));
    auto *info = new QLabel(tr("Schreibt statische Webseiten (index.html und je Turnier eigene Seiten) in einen "
                               "Ordner. Den Ordner können Sie auf einen Webserver legen oder direkt im Browser "
                               "öffnen. Ein erneuter Export überschreibt nur die eigenen Dateien."),
                            this);
    info->setWordWrap(true);
    l->addWidget(info);

    l->addLayout(Aufbau::formular(this));

    l->addWidget(Aufbau::inhalt(this));

    l->addWidget(Aufbau::automatik(this, seite1));
    l->addStretch();
    reiter->addTab(rollbar(Aufbau::vorlage(this)), tr("Eigenes Layout"));
    reiter->addTab(rollbar(baueHochladen()), tr("Hochladen"));

    m_bericht = new QTextBrowser(this);
    m_bericht->setObjectName(QStringLiteral("exportBericht"));
    m_bericht->setPlaceholderText(tr("Noch nicht exportiert."));
    m_bericht->setMinimumHeight(90);
    haupt->addWidget(m_bericht, 1);

    haupt->addWidget(Aufbau::knoepfe(this));

    connect(m_umfang, &QComboBox::currentIndexChanged, this, &HtmlExportDialog::fuelleAuswahl);
    connect(m_farbschema, &QComboBox::currentIndexChanged, this, [this] {
        m_farbe->setEnabled(m_farbschema->currentData().toInt() == static_cast<int>(HtmlFarbschema::Eigene));
    });

    ladeEinstellungen();
    if (m_turnier >= 0 && m_turnier < static_cast<int>(m_v.turniere.size()))
        m_umfang->setCurrentIndex(m_umfang->findData(static_cast<int>(HtmlUmfang::Turnier)));
    fuelleAuswahl();
    m_farbe->setEnabled(m_farbschema->currentData().toInt() == static_cast<int>(HtmlFarbschema::Eigene));
    Aufbau::stelleWertungenEin(this);
    zeigeLiveStand();
    Aufbau::verbinde(this);
    connect(m_hochladen, &QGroupBox::toggled, this, &HtmlExportDialog::aktualisiereExportKnopf);
    aktualisiereExportKnopf();
    resize(640, 700);
}

void HtmlExportDialog::aktualisiereExportKnopf()
{
    m_exportieren->setText(m_hochladen->isChecked() ? tr("Exportieren und hochladen") : tr("Exportieren"));
    zeigeLiveStand();
}

void HtmlExportDialog::reject()
{
    if (m_laedtHoch
        && !rueckfrage(this, tr("Hochladen läuft"),
                       tr("Die Seiten werden noch hochgeladen. Schließen bricht das ab; im Netz bliebe dann ein "
                          "unvollständiger Stand, bis erneut hochgeladen wird."),
                       tr("Trotzdem schließen")))
        return;
    if (m_entfernt
        && !rueckfrage(this, tr("Entfernen läuft"),
                       tr("Die Seiten werden noch vom Server entfernt. Schließen bricht das ab; der Rest bleibt über alte Links "
                          "erreichbar."),
                       tr("Trotzdem schließen")))
        return;
    if (m_laedtHoch) {
        HtmlExportErgebnis lauf = m_ergebnis;
        lauf.ok = false;
        merkeExport(m_v.kennung, lauf, tr("Hochladen abgebrochen"));
    }
    QDialog::reject();
}

// Fremder, nicht leerer Ordner: nur nach Rückfrage.
bool HtmlExportDialog::ordnerErlaubt(const QString &ordner)
{
    const QDir d(ordner);
    return !d.exists() || d.isEmpty(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System)
           || QFileInfo::exists(d.filePath(QStringLiteral(".tanzturnier-html")))
           || rueckfrage(this, tr("Ordner nicht leer"),
                         tr("Der Ordner „%1“ enthält bereits Dateien, die nicht von einem früheren Export stammen.\n\n"
                            "Fremde Dateien bleiben unberührt, gleichnamige Dateien (z. B. index.html) werden aber "
                            "überschrieben. Trotzdem exportieren?")
                             .arg(QDir::toNativeSeparators(ordner)));
}

void HtmlExportDialog::setzePhasen(const HtmlPhasen &p, bool erstNachAbschluss)
{
    const std::array zeilen{&p.deckblatt, &p.startliste, &p.ergebnis, &p.runden, &p.endrundentabelle};
    for (std::size_t z = 0; z < zeilen.size(); ++z)
        for (std::size_t i = 0; i < 3; ++i)
            if (m_phasen[z][i])
                m_phasen[z][i]->setChecked((*zeilen[z])[i]);
    m_ende->setCurrentIndex(m_ende->findData(erstNachAbschluss));
}

HtmlPhasen HtmlExportDialog::phasen() const
{
    HtmlPhasen p;
    const std::array zeilen{&p.deckblatt, &p.startliste, &p.ergebnis, &p.runden, &p.endrundentabelle};
    for (std::size_t z = 0; z < zeilen.size(); ++z)
        for (std::size_t i = 0; i < 3; ++i)
            (*zeilen[z])[i] = m_phasen[z][i] && m_phasen[z][i]->isChecked();
    return p;
}

void HtmlExportDialog::fuelleAuswahl()
{
    const auto umfang = static_cast<HtmlUmfang>(m_umfang->currentData().toInt());
    m_auswahl->clear();
    m_auswahl->setEnabled(umfang != HtmlUmfang::Veranstaltung);
    if (umfang == HtmlUmfang::Tag) {
        std::set<std::string> tage;
        for (const Turnier &t : m_v.turniere)
            tage.insert(t.datum);
        for (const std::string &tag : tage) {
            const QDate d = QDate::fromString(qs(tag), Qt::ISODate);
            m_auswahl->addItem(d.isValid() ? QLocale().toString(d, QLocale::ShortFormat)
                                           : (tag.empty() ? tr("ohne Datum") : qs(tag)),
                               qs(tag));
        }
        if (m_turnier >= 0 && m_turnier < static_cast<int>(m_v.turniere.size()))
            m_auswahl->setCurrentIndex(m_auswahl->findData(qs(m_v.turniere[static_cast<size_t>(m_turnier)].datum)));
    } else if (umfang == HtmlUmfang::Turnier) {
        for (int i = 0; i < static_cast<int>(m_v.turniere.size()); ++i)
            m_auswahl->addItem(anzeigeTitel(m_v.turniere[static_cast<size_t>(i)], i),
                               m_v.turniere[static_cast<size_t>(i)].id);
        if (m_turnier >= 0)
            m_auswahl->setCurrentIndex(m_turnier);
    }
}

QString HtmlExportDialog::zielordner() const { return m_ordner->text().trimmed(); }
void HtmlExportDialog::setzeZielordner(const QString &pfad) { m_ordner->setText(pfad); }

HtmlExportOptionen HtmlExportDialog::optionen() const
{
    HtmlExportOptionen o;
    o.titel = m_titel->text().trimmed();
    o.untertitel = m_untertitel->text().trimmed();
    o.farbschema = static_cast<HtmlFarbschema>(m_farbschema->currentData().toInt());
    o.farbe = m_farbe->text().trimmed();
    o.wertungenJeWertungsrichter = m_wertungen->isChecked();
    o.phasen = phasen();
    o.ergebnisErstNachAbschluss = m_ende->currentData().toBool();
    o.suchmaschinen = m_suchmaschinen->isChecked();
    o.paarlisten = m_paarlisten->isChecked();
    o.wertungenAuchGegenRegel = m_gegenRegel->isChecked();
    o.vereine = m_vereine->isChecked();
    o.umfang = static_cast<HtmlUmfang>(m_umfang->currentData().toInt());
    if (o.umfang == HtmlUmfang::Tag)
        o.tag = m_auswahl->currentData().toString();
    else if (o.umfang == HtmlUmfang::Turnier)
        o.turnierId = m_auswahl->currentData().toInt();
    o.nurGeaenderte = m_nurGeaenderte->isChecked();
    o.nichtDurchgefuehrteAlsAusgefallen = m_nichtDurchgefuehrt->isChecked();
    o.ausgefalleneNichtExportieren = m_ausgefalleneWeg->isChecked();
    o.sprache = static_cast<HtmlSprache>(m_sprache->currentData().toInt());
    o.html = m_formatHtml->isChecked();
    o.text = m_formatText->isChecked();
    if (m_vorlage->isChecked()) {
        o.vorlage.ordner = m_vorlageOrdner->text().trimmed();
        o.vorlage.cssDatei = m_vorlageCss->text().trimmed();
        o.vorlage.kopfHtml = m_vorlageKopf->toPlainText();
        o.vorlage.fussHtml = m_vorlageFuss->toPlainText();
        o.vorlage.stilErsetzen = m_stilErsetzen->isChecked();
    }
    return o;
}

void HtmlExportDialog::ladeEinstellungen()
{
    // Titel/Untertitel gehören zur Veranstaltung und werden nicht gemerkt.
    QSettings s;
    const auto wert = [&](const char *name, const QVariant &vorgabe) { return s.value(schluessel(kHtml, name), vorgabe); };
    QString ordner = wert("ordner", QString()).toString();
    if (ordner.isEmpty())
        ordner = QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
                     .filePath(tr("Tanzturnier-Webseiten"));
    m_ordner->setText(ordner);
    const auto setze = [](QComboBox *c, int daten) {
        if (const int i = c->findData(daten); i >= 0)
            c->setCurrentIndex(i);
    };
    setze(m_umfang, wert("umfang", static_cast<int>(HtmlUmfang::Veranstaltung)).toInt());
    setze(m_farbschema, wert("farbschema", static_cast<int>(HtmlFarbschema::Blau)).toInt());
    setze(m_sprache, wert("sprache", static_cast<int>(HtmlSprache::Deutsch)).toInt());
    m_farbe->setText(wert("farbe", QStringLiteral("#1d4f7a")).toString());
    m_nurGeaenderte->setChecked(wert("nurGeaenderte", false).toBool());
    m_wertungen->setChecked(wert("wertungen", true).toBool());
    m_vereine->setChecked(wert("vereine", true).toBool());
    setzePhasen(htmlPhasenAusText(wert("phasen", QString()).toString()), true); // sofort zeigen: nur je Veranstaltung
    m_suchmaschinen->setChecked(wert("suchmaschinen", false).toBool());
    m_paarlisten->setChecked(wert("paarlisten", true).toBool());
    m_nichtDurchgefuehrt->setChecked(wert("nichtDurchgefuehrtAusgefallen", false).toBool());
    m_ausgefalleneWeg->setChecked(wert("ausgefalleneWeglassen", false).toBool());
    m_formatHtml->setChecked(wert("formatHtml", true).toBool());
    m_formatText->setChecked(wert("formatText", false).toBool());
    m_vorlage->setChecked(wert("vorlageAn", false).toBool());
    m_vorlageOrdner->setText(wert("vorlageOrdner", QString()).toString());
    m_vorlageCss->setText(wert("vorlageCss", QString()).toString());
    m_vorlageKopf->setPlainText(wert("vorlageKopf", QString()).toString());
    m_vorlageFuss->setPlainText(wert("vorlageFuss", QString()).toString());
    m_stilErsetzen->setChecked(wert("vorlageStilErsetzen", false).toBool());
    ladeHochladen(false, wert("hochladen", false).toBool(), zuletztGenutzterZugang());

    // Je Veranstaltung gemerkt (dieser Rechner): geht den allgemeinen Vorgaben vor,
    // einschließlich Titel/Untertitel und Schalter für den automatischen Export.
    m_live->setEnabled(exportEinstellungenMoeglich(m_v));
    if (!m_live->isEnabled())
        m_live->setToolTip(tr("Erst möglich, wenn die Veranstaltung einmal gespeichert ist."));
    if (const auto e = ladeExportEinstellungen(m_v)) {
        const HtmlExportOptionen &o = e->optionen;
        if (!e->ordner.isEmpty())
            m_ordner->setText(e->ordner);
        m_titel->setText(o.titel);
        m_untertitel->setText(o.untertitel);
        setze(m_farbschema, static_cast<int>(o.farbschema));
        setze(m_sprache, static_cast<int>(o.sprache));
        m_farbe->setText(o.farbe);
        m_wertungen->setChecked(o.wertungenJeWertungsrichter);
        m_gegenRegel->setChecked(o.wertungenAuchGegenRegel);
        m_vereine->setChecked(o.vereine);
        setzePhasen(o.phasen, o.ergebnisErstNachAbschluss);
        m_suchmaschinen->setChecked(o.suchmaschinen);
        m_paarlisten->setChecked(o.paarlisten);
        m_nichtDurchgefuehrt->setChecked(o.nichtDurchgefuehrteAlsAusgefallen);
        m_ausgefalleneWeg->setChecked(o.ausgefalleneNichtExportieren);
        m_formatHtml->setChecked(o.html);
        m_formatText->setChecked(o.text);
        m_vorlage->setChecked(!o.vorlage.leer());
        if (!o.vorlage.leer()) {
            m_vorlageOrdner->setText(o.vorlage.ordner);
            m_vorlageCss->setText(o.vorlage.cssDatei);
            m_vorlageKopf->setPlainText(o.vorlage.kopfHtml);
            m_vorlageFuss->setPlainText(o.vorlage.fussHtml);
            m_stilErsetzen->setChecked(o.vorlage.stilErsetzen);
        }
        m_live->setChecked(e->live);
        if (e->hochladen || !e->upload.server.isEmpty())
            ladeHochladen(true, e->hochladen, e->upload);
    }
    aktualisiereHochladen();
}

void HtmlExportDialog::merkeJeVeranstaltung() const
{
    if (!exportEinstellungenMoeglich(m_v))
        return;
    ExportEinstellungen e;
    e.ordner = zielordner();
    e.optionen = optionen();
    e.live = m_live->isChecked();
    e.hochladen = m_hochladen->isChecked();
    e.upload = zugang();
    speichereExportEinstellungen(m_v, e);
}

void HtmlExportDialog::zeigeLiveStand()
{
    QString text;
    if (!exportEinstellungenMoeglich(m_v))
        text = tr("Erst möglich, wenn die Veranstaltung einmal gespeichert ist.");
    else if (m_live->isChecked())
        text = m_hochladen->isChecked() ? tr("Eingeschaltet für diese Veranstaltung auf diesem Rechner, mit Hochladen.")
                                        : tr("Eingeschaltet für diese Veranstaltung auf diesem Rechner, nur in den Zielordner "
                                             "(Hochladen: siehe Reiter „Hochladen“).");
    const QString letzter = letzterExport(m_v).text;
    if (!letzter.isEmpty())
        text += (text.isEmpty() ? QString() : QStringLiteral("\n")) + tr("Zuletzt: %1").arg(letzter);
    m_liveStand->setText(text);
    m_liveStand->setVisible(!text.isEmpty());
}

void HtmlExportDialog::merkeEinstellungen() const
{
    QSettings s;
    const auto setze = [&](const char *name, const QVariant &w) { s.setValue(schluessel(kHtml, name), w); };
    setze("ordner", zielordner());
    // „Dieses Turnier“ aus dem Ablauf soll die allgemeine Vorauswahl nicht verstellen.
    if (m_turnier < 0)
        setze("umfang", m_umfang->currentData());
    setze("farbschema", m_farbschema->currentData());
    setze("farbe", m_farbe->text());
    setze("sprache", m_sprache->currentData());
    setze("nurGeaenderte", m_nurGeaenderte->isChecked());
    setze("wertungen", m_wertungen->isChecked());
    setze("vereine", m_vereine->isChecked());
    setze("phasen", htmlPhasenText(phasen()));
    setze("suchmaschinen", m_suchmaschinen->isChecked());
    setze("paarlisten", m_paarlisten->isChecked());
    setze("nichtDurchgefuehrtAusgefallen", m_nichtDurchgefuehrt->isChecked());
    setze("ausgefalleneWeglassen", m_ausgefalleneWeg->isChecked());
    setze("formatHtml", m_formatHtml->isChecked());
    setze("formatText", m_formatText->isChecked());
    setze("vorlageAn", m_vorlage->isChecked());
    setze("vorlageOrdner", m_vorlageOrdner->text().trimmed());
    setze("vorlageCss", m_vorlageCss->text().trimmed());
    setze("vorlageKopf", m_vorlageKopf->toPlainText());
    setze("vorlageFuss", m_vorlageFuss->toPlainText());
    setze("vorlageStilErsetzen", m_stilErsetzen->isChecked());
    setze("hochladen", m_hochladen->isChecked());
    merkeZugang(zugang());
    merkeJeVeranstaltung();
}

void HtmlExportDialog::waehleOrdner()
{
    const QString p = exportErsatz().dateiwahl
                          ? exportErsatz().dateiwahl(zielordner())
                          : QFileDialog::getExistingDirectory(this, tr("Zielordner für die Webseiten"), zielordner());
    if (!p.isEmpty())
        m_ordner->setText(p);
}

bool HtmlExportDialog::exportiere()
{
    if (m_beschaeftigt)
        return false;
    const QString ordner = zielordner();
    if (ordner.isEmpty()) {
        m_bericht->setHtml(fehlerHtml(tr("Bitte einen Zielordner wählen.")));
        return false;
    }
    if (!m_formatHtml->isChecked() && !m_formatText->isChecked()) {
        m_bericht->setHtml(fehlerHtml(tr("Bitte mindestens ein Format wählen (Webseiten oder Textdateien).")));
        return false;
    }
    const QDir d(ordner);
    if (!ordnerErlaubt(ordner))
        return false;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    m_ergebnis = exportiereHtml(m_v, ordner, optionen());
    QApplication::restoreOverrideCursor();
    merkeEinstellungen();

    QString html;
    if (m_ergebnis.ok)
        html += QStringLiteral("<p><b>%1</b><br>%2</p>")
                    .arg(m_hochladen->isChecked() ? tr("Seiten geschrieben, noch nicht im Netz.") : tr("Export abgeschlossen."),
                         tr("%1 Dateien geschrieben, %2 unverändert, %3 veraltete eigene Dateien entfernt.")
                             .arg(m_ergebnis.dateien.size())
                             .arg(m_ergebnis.behalten.size())
                             .arg(m_ergebnis.entfernt.size()));
    else
        html += fehlerHtml(tr("Export fehlgeschlagen."));
    for (const QString &f : m_ergebnis.fehler)
        html += QStringLiteral("<p style='color:%1'>%2 %3</p>").arg(htmlFarbe(Farbrolle::Fehler), tr("Fehler:"), esc(f));
    for (const QString &h : m_ergebnis.hinweise)
        html += QStringLiteral("<p style='color:%1'>%2</p>").arg(htmlFarbe(Farbrolle::Gedaempft), esc(h));
    m_bericht->setHtml(html);
    const bool index = QFileInfo::exists(d.filePath(QStringLiteral("index.html")));
    m_ordnerOeffnen->setEnabled(d.exists());
    m_browser->setEnabled(index);
    if (!m_hochladen->isChecked())
        merkeExport(m_v.kennung, m_ergebnis, m_ergebnis.ok ? tr("von Hand exportiert") : tr("Export von Hand fehlgeschlagen"));
    if (m_ergebnis.ok && m_hochladen->isChecked())
        starteHochladen(ordner); // im Hintergrund; Ergebnis erscheint im Bericht
    return m_ergebnis.ok;
}

// ---------------------------------------------------------------------------
// ESV-Datei
// ---------------------------------------------------------------------------

// Weg zur Korrektur: Knöpfe je Ziel (nur, wenn das Hauptfenster die Seite
// öffnen kann), sonst ein Hinweis, wo korrigiert wird.
QHBoxLayout *EsvDialog::baueKorrekturzeile()
{
    auto *korrekturZeile = new QHBoxLayout;
    korrekturZeile->setContentsMargins(0, 0, 0, 0);
    const QStringList knopfTexte{tr("Wertungsrichter bearbeiten …"), tr("Offizielle bearbeiten …"),
                                 tr("Starter bearbeiten …"), tr("Turnierdaten bearbeiten …")};
    for (int i = 0; i < knopfTexte.size(); ++i) {
        auto *k = new QPushButton(knopfTexte[i], this);
        k->setAutoDefault(false);
        k->setVisible(false);
        const auto ziel = static_cast<Korrektur>(i + 1);
        connect(k, &QPushButton::clicked, this, [this, ziel] { korrigiere(ziel); });
        korrekturZeile->addWidget(k);
        m_korrekturKnoepfe << k;
    }
    korrekturZeile->addStretch();
    return korrekturZeile;
}

EsvDialog::EsvDialog(const Veranstaltung &v, int turnierIndex, Art art, QWidget *eltern)
    : QDialog(eltern), m_v(v), m_turnier(turnierIndex), m_art(art)
{
    setWindowTitle(art == Art::Ergebnis ? tr("ESV-Ergebnisdatei speichern") : tr("ESV-Ausfallmeldung speichern"));
    auto *l = new QVBoxLayout(this);
    const bool gueltig = m_turnier >= 0 && m_turnier < static_cast<int>(m_v.turniere.size());
    auto *kopf = new QLabel(gueltig ? QStringLiteral("<b>%1</b>")
                                          .arg(esc(anzeigeTitel(m_v.turniere[static_cast<size_t>(m_turnier)], m_turnier)))
                                    : tr("Kein Turnier gewählt."),
                            this);
    l->addWidget(kopf);
    // ADR „Regelwerk als Daten“: Export nicht sperren, aber deutlich warnen,
    // wenn das Turnier nicht nach einer mitgelieferten DTV-Fassung lief.
    if (gueltig) {
        const Turnier &t = m_v.turniere[static_cast<size_t>(m_turnier)];
        const Regelwerk &rw = regelnDesTurniers(m_v, t);
        if (rw.fehlt || rw.eigen() || rw.verband != "DTV")
            m_regelwerkWarnung = tr("Achtung: Dieses Turnier lief nicht nach einer mitgelieferten DTV-Fassung, sondern %1. "
                                    "Die ESV erwartet Turniere nach der gültigen TSO; bitte vor dem Hochladen klären.")
                                     .arg(kernText(regelwerkVermerk(m_v, t)));
    }
    if (!m_regelwerkWarnung.isEmpty()) {
        auto *w = new QLabel(QStringLiteral("<b>%1</b>").arg(esc(m_regelwerkWarnung)), this);
        w->setObjectName(QStringLiteral("warnung"));
        w->setWordWrap(true);
        l->addWidget(w);
    }
    auto *nichtSenden = new QLabel(
        tr("„Datei speichern“ legt die Datei nur ab, es wird dabei <b>nichts gesendet</b>. „An die ESV senden“ überträgt "
           "dieselben Daten mit dem Zugang aus Turnier → Zugangsdaten DTV/WDSF … an den Verband, nach einer Rückfrage."),
        this);
    nichtSenden->setObjectName(QStringLiteral("hinweis"));
    nichtSenden->setWordWrap(true);
    l->addWidget(nichtSenden);
    if (const QString sperre = esvTestsperre(m_v); !sperre.isEmpty())
        nichtSenden->setText(QStringLiteral("<b>%1</b> %2").arg(esc(sperre), esc(tr("„Datei speichern“ geht wie sonst; bitte auch die Datei nicht im Portal hochladen."))));

    m_zaehlung = new QLabel(this);
    l->addWidget(m_zaehlung);
    // Befunde nach Art gruppiert (UX-Prüfung B8): je Art eine Kopfzeile, die
    // betroffenen Personen/Runden klappen per Klick oder Eingabe auf.
    m_liste = new QListWidget(this);
    m_liste->setWordWrap(true);
    m_liste->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_liste->setAccessibleName(tr("Befunde der Prüfung"));
    l->addWidget(m_liste, 1);
    connect(m_liste, &QListWidget::itemClicked, this, &EsvDialog::klappe);
    connect(m_liste, &QListWidget::itemActivated, this, &EsvDialog::klappe);

    l->addLayout(baueKorrekturzeile());
    m_korrekturHinweis = new QLabel(this);
    m_korrekturHinweis->setObjectName(QStringLiteral("hinweis"));
    m_korrekturHinweis->setWordWrap(true);
    l->addWidget(m_korrekturHinweis);

    m_trotzdem = new QCheckBox(tr("Trotzdem speichern (die Datei würde so voraussichtlich nicht angenommen)"), this);
    l->addWidget(m_trotzdem);

    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    l->addWidget(m_status);

    auto *knoepfe = new QDialogButtonBox(this);
    // Hauptaktion als AcceptRole (Plattformstelle); accepted() ist bewusst nicht verbunden.
    m_speichern = knoepfe->addButton(tr("Datei speichern …"), QDialogButtonBox::AcceptRole);
    m_speichern->setDefault(true);
    m_senden = knoepfe->addButton(tr("An die ESV senden …"), QDialogButtonBox::ActionRole);
    m_senden->setAutoDefault(false);
    knoepfe->addButton(tr("Schließen"), QDialogButtonBox::RejectRole);
    l->addWidget(knoepfe);

    connect(m_senden, &QPushButton::clicked, this, [this] { sende(); });
    connect(m_trotzdem, &QCheckBox::toggled, this, &EsvDialog::aktualisiereKnopf);
    connect(m_speichern, &QPushButton::clicked, this, [this] { speichere(); });
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    pruefe();
    resize(600, 480);
}

bool EsvDialog::hatFehler() const
{
    for (const esv::Befund &b : m_befunde)
        if (b.schwere == esv::Schwere::Fehler)
            return true;
    return false;
}

void EsvDialog::setzeTrotzdem(bool an) { m_trotzdem->setChecked(an); }

void EsvDialog::pruefe()
{
    // Ein früheres Speichern gilt nicht für die neue Prüfung.
    m_gesendet = false;
    m_gespeichert.clear();
    m_status->clear();
    m_befunde.clear();
    if (m_turnier < 0 || m_turnier >= static_cast<int>(m_v.turniere.size())) {
        m_befunde.append({esv::Schwere::Fehler, tr("Kein Turnier gewählt.")});
    } else {
        m_befunde = m_art == Art::Ergebnis ? esv::pruefeErgebnis(m_v, m_turnier) : esv::erzeugeAusfallmeldung(m_v, m_turnier).befunde;
    }
    gruppiere();
    zeigeGruppen();
    const auto fehler = std::count_if(m_befunde.cbegin(), m_befunde.cend(),
                                      [](const esv::Befund &b) { return b.schwere == esv::Schwere::Fehler; });
    const auto fehlerArten = std::count_if(m_gruppen.cbegin(), m_gruppen.cend(),
                                           [](const Gruppe &g) { return g.schwere == esv::Schwere::Fehler; });
    m_zaehlung->setText(fehler > fehlerArten
                            ? tr("<b>Prüfung:</b> %1 Fehler in %2 Arten, %3 Hinweise")
                                  .arg(fehler)
                                  .arg(fehlerArten)
                                  .arg(m_befunde.size() - fehler)
                            : tr("<b>Prüfung:</b> %1 Fehler, %2 Hinweise").arg(fehler).arg(m_befunde.size() - fehler));
    m_trotzdem->setVisible(hatFehler());
    if (!hatFehler())
        m_trotzdem->setChecked(false);
    aktualisiereKnopf();
}

void EsvDialog::aktualisiereKnopf()
{
    const bool gueltig = m_turnier >= 0 && m_turnier < static_cast<int>(m_v.turniere.size());
    m_speichern->setEnabled(gueltig && (!hatFehler() || m_trotzdem->isChecked()));
    m_senden->setEnabled(m_speichern->isEnabled() && !m_sendet && esvTestsperre(m_v).isEmpty());
}

// Zerlegt einen Befundtext in Betroffenen und Art. Die ESV-Prüfung liefert nur
// Text (esv::Befund); die Muster folgen den Texten in src/esv/ergebnis.cpp.
// Unbekannte Texte bleiben Einzelbefunde – es geht nie ein Befund verloren.
namespace {
struct Zerlegung {
    bool ok = false;
    QString gruppe;     // Rolle („Wertungsrichter“), „Startnummer“ oder „Runde“
    QString betroffen;  // Name, Startnummer (Paar), „Runde 2“
    QString art;        // Rest des Textes, ohne den Betroffenen
    EsvDialog::Korrektur ziel = EsvDialog::Korrektur::Keine;
};

Zerlegung zerlege(const QString &text)
{
    Zerlegung z;
    // „Wertungsrichter „Name“: …“, „Turnierleiter „Name“: …“
    static const QRegularExpression person(QStringLiteral("^([^„:]+) „(.+?)“: (.+)$"));
    static const QRegularExpression starter(QStringLiteral("^Startnummer (\\d+)(?: \\((.*?)\\))?: (.+)$"));
    static const QRegularExpression runde(QStringLiteral("^Runde (\\d+): (.+)$"));
    static const QRegularExpression dtvVon(QStringLiteral("^DTV-ID von (.+?) fehlt (.*)$"));
    if (const auto m = person.match(text); m.hasMatch()) {
        z.ok = true;
        z.gruppe = m.captured(1).trimmed();
        z.betroffen = m.captured(2);
        z.art = m.captured(3);
        z.ziel = z.gruppe == QLatin1String("Wertungsrichter") ? EsvDialog::Korrektur::Wertungsrichter
                                                               : EsvDialog::Korrektur::Offizielle;
    } else if (const auto m2 = starter.match(text); m2.hasMatch()) {
        z.ok = true;
        z.gruppe = QStringLiteral("Startnummer");
        z.betroffen = m2.captured(2).isEmpty() ? m2.captured(1)
                                               : QStringLiteral("%1 (%2)").arg(m2.captured(1), m2.captured(2));
        z.art = m2.captured(3);
        // „DTV-ID von Vorname Nachname fehlt (…)“: Person zum Betroffenen.
        if (const auto d = dtvVon.match(z.art); d.hasMatch()) {
            z.betroffen += QStringLiteral(" – ") + d.captured(1);
            z.art = QStringLiteral("DTV-ID fehlt ") + d.captured(2);
        }
        z.ziel = EsvDialog::Korrektur::Starter;
    } else if (const auto m3 = runde.match(text); m3.hasMatch()) {
        z.ok = true;
        z.gruppe = QStringLiteral("Runde");
        z.betroffen = QStringLiteral("Runde %1").arg(m3.captured(1));
        z.art = m3.captured(2);
    }
    return z;
}

// Zuordnung von Einzelbefunden ohne Betroffenen zu einer Korrekturstelle.
EsvDialog::Korrektur zielFuer(const QString &text)
{
    for (const char *w : {"Turniernummer", "Beginnzeit", "Endzeit", "Wettbewerbsart", "ESV-Kürzel"})
        if (text.contains(QLatin1String(w)))
            return EsvDialog::Korrektur::Turnier;
    if (text.startsWith(QLatin1String("Turnierleiter fehlt")) || text.startsWith(QLatin1String("Beisitzer fehlt")))
        return EsvDialog::Korrektur::Turnier;
    if (text.startsWith(QLatin1String("Keine Wertungsrichter")) || text.startsWith(QLatin1String("Wertungsrichter")))
        return EsvDialog::Korrektur::Wertungsrichter;
    return EsvDialog::Korrektur::Keine;
}

// „Wertungsrichter“ → „5 Wertungsrichtern“ (Dativ Plural für die Kopfzeile).
QString mehrzahl(const QString &gruppe, int n)
{
    if (aktiveSprache() == Oberflaechensprache::Englisch) {
        static const QHash<QString, QString> einzahl{{QStringLiteral("Startnummer"), QStringLiteral("couple")},
                                                     {QStringLiteral("Runde"), QStringLiteral("round")},
                                                     {QStringLiteral("Wertungsrichter"), QStringLiteral("adjudicator")},
                                                     {QStringLiteral("Turnierleiter"), QStringLiteral("Tournament Director")},
                                                     {QStringLiteral("Beisitzer"), QStringLiteral("Assessor")}};
        if (const auto it = einzahl.find(gruppe); it != einzahl.end())
            return QStringLiteral("%1 %2%3").arg(n).arg(*it, n == 1 ? QString() : QStringLiteral("s"));
    }
    if (gruppe == QLatin1String("Startnummer"))
        return QStringLiteral("%1 %2").arg(n).arg(n == 1 ? QStringLiteral("Paar") : QStringLiteral("Paaren"));
    if (gruppe == QLatin1String("Runde"))
        return QStringLiteral("%1 %2").arg(n).arg(n == 1 ? QStringLiteral("Runde") : QStringLiteral("Runden"));
    if (n == 1)
        return QStringLiteral("1 ") + gruppe;
    if (gruppe == QLatin1String("Chairman"))
        return QStringLiteral("%1 Chairmen").arg(n);
    return QStringLiteral("%1 %2%3").arg(n).arg(gruppe, gruppe.endsWith(u'n') ? QString() : QStringLiteral("n"));
}

// Befundart ohne Betroffenen in der Sprache der Oberfläche. Die Vorlagen des
// Kerns nennen den Betroffenen; hier steht ein Platzhalter davor.
QString artText(const QString &art)
{
    if (art == QLatin1String("DTV-ID fehlt (Pflicht bei DTV-Paaren)."))
        return EsvDialog::tr("DTV-ID fehlt (Pflicht bei DTV-Paaren).");
    for (const QString &davor : {QString(), QStringLiteral(": "), QStringLiteral("X „X“: "), QStringLiteral("Runde 1: ")}) {
        const QString s = kernText(davor + art);
        if (s != davor + art)
            return davor.isEmpty() ? s : s.section(QStringLiteral(": "), 1);
    }
    return art;
}

QString ohnePunkt(QString s)
{
    s = s.trimmed();
    if (s.endsWith(u'.'))
        s.chop(1);
    return s;
}
} // namespace

// Kopfzeile, wenn es mehrere Betroffene sind; `schluessel` beginnt mit ihrer Art („Startnummer“).
void EsvDialog::betitele(Gruppe &g, const QString &schluessel)
{
    if (g.eintraege.size() <= 1) {
        g.eintraege.clear(); // Einzelbefund: voller Text, nichts aufzuklappen
        return;
    }
    const QString gruppe = schluessel.section(QChar(0x1f), 0, 0);
    const int n = static_cast<int>(g.eintraege.size());
    if (g.erlaeuterung.startsWith(QLatin1String("DTV-ID fehlt")))
        g.titel = gruppe == QLatin1String("Startnummer")
                      ? tr("%1 Personen in Paaren fehlt die DTV-ID").arg(n)
                      : tr("%1 fehlt die DTV-ID").arg(mehrzahl(gruppe, n));
    else
        g.titel = tr("%1 – bei %2").arg(ohnePunkt(artText(g.erlaeuterung)), mehrzahl(gruppe, n));
}

QList<EsvDialog::Gruppe> EsvDialog::gruppenDerSchwere(esv::Schwere s) const
{
    QList<Gruppe> gruppen;
    QStringList schluessel;
    for (const esv::Befund &b : m_befunde) {
        if (b.schwere != s)
            continue;
        const Zerlegung z = zerlege(b.text);
        const QString k = z.ok ? z.gruppe + QChar(0x1f) + z.art : QString();
        const int i = z.ok ? static_cast<int>(schluessel.indexOf(k)) : -1;
        if (i >= 0) {
            gruppen[i].eintraege << z.betroffen;
            continue;
        }
        Gruppe g;
        g.schwere = s;
        g.titel = b.text;
        g.erlaeuterung = z.ok ? z.art : QString();
        g.ziel = z.ok ? z.ziel : zielFuer(b.text);
        if (z.ok)
            g.eintraege << z.betroffen;
        gruppen << g; // Kopfzeile wird unten gesetzt, wenn es mehrere Betroffene sind
        schluessel << k;
    }
    for (int i = 0; i < gruppen.size(); ++i)
        betitele(gruppen[i], schluessel[i]);
    return gruppen;
}

void EsvDialog::gruppiere()
{
    m_gruppen.clear();
    // Fehler zuerst, innerhalb einer Schwere in der Reihenfolge des ersten Auftretens.
    for (esv::Schwere s : {esv::Schwere::Fehler, esv::Schwere::Hinweis})
        m_gruppen << gruppenDerSchwere(s);
}

void EsvDialog::zeigeGruppen()
{
    m_liste->clear();
    const QColor rot = farbe(Farbrolle::Fehler);
    const QColor grau = farbe(Farbrolle::Gedaempft);
    for (int gi = 0; gi < m_gruppen.size(); ++gi) {
        const Gruppe &g = m_gruppen[gi];
        const bool fehler = g.schwere == esv::Schwere::Fehler;
        const bool klappbar = !g.eintraege.isEmpty();
        const QString titel = kernText(g.titel);
        QString text = fehler ? tr("Fehler: %1").arg(titel) : titel;
        if (klappbar)
            text = QStringLiteral("▸ ") + text;
        auto *kopf = new QListWidgetItem(text, m_liste);
        kopf->setData(Qt::UserRole, gi);
        kopf->setData(Qt::UserRole + 1, klappbar);
        kopf->setForeground(fehler ? rot : grau);
        if (fehler) {
            QFont f = kopf->font();
            f.setBold(true);
            kopf->setFont(f);
        }
        if (klappbar) {
            kopf->setToolTip(tr("%1\nKlicken zeigt die Namen.").arg(artText(g.erlaeuterung)));
            for (const QString &e : g.eintraege) {
                auto *i = new QListWidgetItem(QStringLiteral("      ") + e, m_liste);
                i->setData(Qt::UserRole, -1);
                i->setFlags(Qt::ItemIsEnabled);
                i->setHidden(true);
            }
        }
    }
    if (m_gruppen.isEmpty())
        new QListWidgetItem(tr("Keine Befunde."), m_liste);

    // Korrekturknöpfe für die Ziele, die in Fehlern vorkommen.
    QSet<int> ziele;
    for (const Gruppe &g : m_gruppen)
        if (g.schwere == esv::Schwere::Fehler && g.ziel != Korrektur::Keine)
            ziele.insert(static_cast<int>(g.ziel));
    QStringList orte;
    const QStringList ortNamen{tr("„Wertungsrichter“"), tr("„Offizielle“"), tr("„Starter“"), tr("„Turnierdaten“ des Turniers")};
    for (int i = 0; i < m_korrekturKnoepfe.size(); ++i) {
        const bool noetig = ziele.contains(i + 1);
        m_korrekturKnoepfe[i]->setVisible(noetig && m_korrekturMoeglich);
        if (noetig)
            orte << ortNamen[i];
    }
    m_korrekturHinweis->setVisible(!m_korrekturMoeglich && !orte.isEmpty());
    m_korrekturHinweis->setText(tr("Korrigieren im Hauptfenster unter %1; danach diesen Dialog erneut öffnen.")
                                    .arg(orte.join(tr(", "))));
}

void EsvDialog::klappe(QListWidgetItem *kopf)
{
    if (!kopf || !kopf->data(Qt::UserRole + 1).toBool())
        return;
    const int zeile = m_liste->row(kopf);
    const int gi = kopf->data(Qt::UserRole).toInt();
    if (gi < 0 || gi >= m_gruppen.size())
        return;
    const int n = static_cast<int>(m_gruppen[gi].eintraege.size());
    const bool auf = zeile + 1 < m_liste->count() && m_liste->item(zeile + 1)->isHidden();
    for (int i = 1; i <= n && zeile + i < m_liste->count(); ++i)
        m_liste->item(zeile + i)->setHidden(!auf);
    QString t = kopf->text();
    t.replace(0, 1, auf ? QStringLiteral("▾") : QStringLiteral("▸"));
    kopf->setText(t);
}

void EsvDialog::setzeKorrekturMoeglich(bool an)
{
    m_korrekturMoeglich = an;
    zeigeGruppen();
}

void EsvDialog::korrigiere(Korrektur ziel)
{
    m_korrektur = ziel;
    emit korrekturGewuenscht(ziel);
    reject(); // modal: erst schließen, dann öffnet der Aufrufer die Seite
}

QString EsvDialog::dateiname() const
{
    if (m_turnier < 0 || m_turnier >= static_cast<int>(m_v.turniere.size()))
        return {};
    const esv::Ergebnisdatei d = m_art == Art::Ergebnis ? esv::erzeugeErgebnis(m_v, m_turnier) : esv::erzeugeAusfallmeldung(m_v, m_turnier);
    // ESV-Turnier-ID, ersatzweise die interne Turnier-ID.
    const int id = d.turnierId.value_or(m_v.turniere[static_cast<size_t>(m_turnier)].id);
    return (m_art == Art::Ergebnis ? QStringLiteral("ergebnis-%1.json") : QStringLiteral("ausfall-%1.json")).arg(id);
}

bool EsvDialog::speichere(const QString &pfad)
{
    if (!m_speichern->isEnabled())
        return false;
    const esv::Ergebnisdatei d = m_art == Art::Ergebnis ? esv::erzeugeErgebnis(m_v, m_turnier) : esv::erzeugeAusfallmeldung(m_v, m_turnier);
    QString ziel = pfad;
    if (ziel.isEmpty()) {
        QSettings s;
        QString ordner = s.value(schluessel(kEsv, "ordner")).toString();
        if (ordner.isEmpty())
            ordner = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        const QString vorschlag = QDir(ordner).filePath(dateiname());
        ziel = exportErsatz().dateiwahl ? exportErsatz().dateiwahl(vorschlag)
                                        : QFileDialog::getSaveFileName(this, windowTitle(), vorschlag,
                                                                       tr("JSON-Datei (*.json)"));
        if (ziel.isEmpty())
            return false;
        s.setValue(schluessel(kEsv, "ordner"), QFileInfo(ziel).absolutePath());
    }
    // Die Bytes unverändert schreiben, so wie sie auch gesendet werden.
    QSaveFile f(ziel);
    if (!f.open(QIODevice::WriteOnly) || f.write(d.daten) != d.daten.size() || !f.commit()) {
        m_status->setText(fehlerSpan(esc(tr("Speichern fehlgeschlagen: %1").arg(f.errorString()))));
        return false;
    }
    m_gespeichert = ziel;
    m_status->setText(tr("Gespeichert: %1 (%2 Bytes). Nicht gesendet.")
                          .arg(esc(QDir::toNativeSeparators(ziel)))
                          .arg(d.daten.size()));
    return true;
}

QString EsvDialog::statusText() const { return m_status->text(); }

bool lizenzZumSenden(QWidget *eltern, const QDate &tag, Lizenzmodul modul, const std::function<void()> &dateiSpeichern)
{
    const Lizenzpruefung p = lizenzAm(tag);
    if (p.erlaubt(modul))
        return true;
    const QString titel = EsvDialog::tr("Programmlizenz fehlt");
    // Nur wahre Auswege nennen: Ein selbst gebautes Programm nimmt keine Lizenz an.
    const bool eintragbar = p.befund != Lizenzbefund::KeinGeheimnis;
    QString text = (modul == Lizenzmodul::Wdsf
                        ? EsvDialog::tr("Zum Senden an die WDSF brauchen Sie eine Programmlizenz mit dem Modul WDSF, die am Tag des Turniers gilt (%1).")
                        : EsvDialog::tr("Zum Senden an die ESV brauchen Sie eine Programmlizenz mit dem Modul DTV, die am Tag des Turniers gilt (%1)."))
                       .arg(anzeigeLocale().toString(tag, datumsmuster(QStringLiteral("dd.MM.yyyy"))))
                   + QLatin1Char('\n') + lizenzmangel(p, modul) + QStringLiteral("\n\n")
                   + (dateiSpeichern ? EsvDialog::tr("Ihre Daten bleiben erhalten. Die Datei können Sie auch ohne Lizenz speichern.")
                                     : EsvDialog::tr("Ihre Daten bleiben erhalten."));
    if (eintragbar)
        text += QLatin1Char(' ') + EsvDialog::tr("Eine Lizenz lässt sich auch nach dem Turnier noch erwerben, wenn sie den Turniertag einschließt.");

    Lizenzwahl wahl = Lizenzwahl::Abbrechen;
    if (exportErsatz().lizenzwahl) {
        wahl = exportErsatz().lizenzwahl(text);
    } else {
        QMessageBox m(QMessageBox::Information, titel, text, QMessageBox::NoButton, eltern);
        alsSheet(&m);
        QPushButton *eintragen = eintragbar ? m.addButton(EsvDialog::tr("Lizenz eintragen …"), QMessageBox::ActionRole) : nullptr;
        QPushButton *datei = dateiSpeichern ? m.addButton(EsvDialog::tr("Datei speichern …"), QMessageBox::AcceptRole) : nullptr;
        QPushButton *abbrechen = m.addButton(EsvDialog::tr("Abbrechen"), QMessageBox::RejectRole);
        m.setEscapeButton(abbrechen);
        m.setDefaultButton(eintragen ? eintragen : datei ? datei : abbrechen);
        Systemmeldung::zeige(m, titel);
        if (eintragen && m.clickedButton() == eintragen)
            wahl = Lizenzwahl::Eintragen;
        else if (datei && m.clickedButton() == datei)
            wahl = Lizenzwahl::DateiSpeichern;
    }
    if (wahl == Lizenzwahl::DateiSpeichern && dateiSpeichern)
        dateiSpeichern();
    if (wahl != Lizenzwahl::Eintragen)
        return false;
    LizenzDialog d(eltern);
    d.setzeTurniertag(tag);
    fuehreAus(d);
    return lizenzAm(tag).erlaubt(modul);
}

bool EsvDialog::lizenzVorhanden()
{
    bool datei = false;
    if (lizenzZumSenden(this, lizenztag(m_v, m_v.turniere[static_cast<size_t>(m_turnier)]), Lizenzmodul::Dtv, [&] {
            datei = true;
            speichere();
        }))
        return true; // weiter mit der Rückfrage vor dem Senden
    if (!datei) // sonst steht dort, was mit der Datei ist
        m_status->setText(fehlerSpan(esc(tr("Nicht gesendet: Es fehlt eine Programmlizenz mit dem Modul DTV für den Turniertag."))));
    return false;
}

QString EsvDialog::sendehindernis(const esv::Ergebnisdatei &d) const
{
    // Der Titel kann sich bei offenem Dialog ändern (Mehrplatzbetrieb), der Knopf allein genügt nicht.
    if (const QString sperre = esvTestsperre(m_v); !sperre.isEmpty())
        return sperre;
    if (!d.turnierId)
        return tr("Senden nicht möglich: Dem Turnier fehlt die ESV-Turniernummer (Turnierdaten, Feld Turniernummer).");
    if (!m_v.turniere[static_cast<size_t>(m_turnier)].ausEsv) // docs/anforderungen-dtv.md 1.1
        return tr("Senden nicht möglich: Das Turnier ist von Hand angelegt. Die ESV nimmt nur Ergebnisse von Turnieren an, die aus "
                  "der ESV übernommen wurden (Veranstaltungsauswahl, „Aus der ESV …“).");
    if (const QString grund = m_art == Art::Ergebnis ? esv::uploadSperre(m_v, m_turnier, d.endergebnis) : QString(); !grund.isEmpty())
        return tr("Senden nicht möglich: %1").arg(kernText(grund));
    return {};
}

bool EsvDialog::bestaetigeSenden(const esv::Ergebnisdatei &d)
{
    const QString ziel = esvAdresse();
    QString frage;
    if (m_art != Art::Ergebnis)
        frage = tr("Ausfallmeldung für ESV-Turnier %1 an %2 senden?").arg(*d.turnierId).arg(ziel);
    else if (d.endergebnis)
        frage = tr("Endergebnis für ESV-Turnier %1 an %2 senden?\n\nBis vier Stunden nach Turnierende lässt es sich "
                   "korrigieren und noch einmal hochladen, solange es in der ESV nicht bestätigt ist.")
                    .arg(*d.turnierId).arg(ziel);
    else
        frage = tr("Zwischenstand für ESV-Turnier %1 an %2 senden?").arg(*d.turnierId).arg(ziel);
    if (hatFehler())
        frage += QStringLiteral("\n\n") + tr("Die Prüfung meldet Fehler; die ESV nimmt die Daten so voraussichtlich nicht an.");
    if (exportErsatz().rueckfrage)
        return exportErsatz().rueckfrage(windowTitle(), frage);
    return Systemmeldung::question(this, tr("An die ESV senden"), frage, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}

void EsvDialog::zeigeAntwort(const EsvErgebnis<EsvAntwort> &e, qsizetype bytes)
{
    m_sendet = false;
    m_gesendet = e.ok();
    m_angenommen = m_angenommen || e.ok();
    if (e.ok()) {
        m_status->setText(esc(tr("Von der ESV angenommen (%1 Bytes, Code %2).").arg(bytes).arg(e.wert.code)));
    } else {
        // Mit HTTP 2xx, aber ohne Antwortobjekt der ESV ist offen, ob sie angenommen hat; der Text sagt es.
        const bool offen = e.fehler.art == EsvFehler::Art::Antwort && e.fehler.code >= 200 && e.fehler.code < 300;
        QString text = offen ? tr("Keine Bestätigung: %1").arg(e.fehler.text) : tr("Nicht angenommen: %1").arg(e.fehler.text);
        if (!e.fehler.detail.isEmpty())
            text += QLatin1Char(' ') + tr("Angabe der ESV: %1").arg(e.fehler.detail);
        // Bei einem Netzfehler ist offen, ob die Daten ankamen.
        if (e.fehler.art == EsvFehler::Art::Netz)
            text += QLatin1Char(' ') + tr("Ob die Daten ankamen, ist offen; bitte im Portal nachsehen, bevor erneut gesendet wird.");
        m_status->setText(fehlerSpan(esc(text)));
    }
    aktualisiereKnopf();
}

bool EsvDialog::sende()
{
    if (!m_senden->isEnabled() || m_sendet)
        return false;
    const bool ergebnis = m_art == Art::Ergebnis;
    const esv::Ergebnisdatei d = ergebnis ? esv::erzeugeErgebnis(m_v, m_turnier) : esv::erzeugeAusfallmeldung(m_v, m_turnier);
    const auto fehler = [this](const QString &text) {
        m_status->setText(fehlerSpan(esc(text)));
        return false;
    };
    if (const QString text = sendehindernis(d); !text.isEmpty())
        return fehler(text);
    if (!lizenzVorhanden())
        return false;
    if (!m_client)
        m_client = new EsvClient(this);
    QString grund;
    if (!richteEsvEin(*m_client, true, &grund))
        return fehler(tr("Senden nicht möglich: %1").arg(grund));

    if (!bestaetigeSenden(d))
        return false;

    m_sendet = true;
    m_gesendet = false;
    m_status->setText(esc(tr("Sende an die ESV …")));
    aktualisiereKnopf();
    const qsizetype bytes = d.daten.size();
    const auto fertig = [this, bytes](const EsvErgebnis<EsvAntwort> &e) { zeigeAntwort(e, bytes); };
    if (ergebnis)
        m_client->sendeErgebnis(*d.turnierId, d.daten, fertig);
    else
        m_client->sendeAusfall(*d.turnierId, d.daten, fertig);
    return true;
}

// ---------------------------------------------------------------------------

void zeigeHtmlExport(const Veranstaltung &v, int turnierIndex, QWidget *eltern)
{
    HtmlExportDialog d(v, turnierIndex, eltern);
    fuehreAus(d);
}

bool zeigeEsvDatei(const Veranstaltung &v, int turnierIndex, EsvDialog::Art art, QWidget *eltern,
                   std::function<void(EsvDialog::Korrektur)> korrigieren, bool *angenommen)
{
    if (turnierIndex < 0 || turnierIndex >= static_cast<int>(v.turniere.size())) {
        Systemmeldung::information(eltern, QObject::tr("ESV-Datei"),
                                 QObject::tr("Bitte zuerst links ein Turnier auswählen."));
        return false;
    }
    if (verbandDesTurniers(v.turniere[static_cast<size_t>(turnierIndex)]) == Verband::TAF) {
        Systemmeldung::information(eltern, QObject::tr("ESV-Datei"),
                                 QObject::tr("TAF-Turniere laufen nicht über die ESV des DTV. Ergebnisse meldet der Ausrichter im Portal des TAF."));
        return false;
    }
    if (istBreitensportwettbewerb(v.turniere[static_cast<size_t>(turnierIndex)])) {
        Systemmeldung::information(eltern, QObject::tr("ESV-Datei"),
                                 QObject::tr("Breitensportwettbewerbe laufen nicht über die ESV. Es gibt nichts zu melden."));
        return false;
    }
    if (!meldetAnEsv(v.turniere[static_cast<size_t>(turnierIndex)])) { // hier nur noch: WDSF, nicht aus der ESV
        Systemmeldung::information(eltern, QObject::tr("ESV-Datei"),
                                 QObject::tr("Dieses WDSF-Turnier kommt nicht aus der ESV. Es gibt nichts an die ESV zu melden."));
        return false;
    }
    EsvDialog d(v, turnierIndex, art, eltern);
    d.setzeKorrekturMoeglich(static_cast<bool>(korrigieren));
    fuehreAus(d);
    // Gespeichert oder von der ESV angenommen: Beides erledigt den Punkt der Abschlussliste und hält die Endzeit fest.
    const bool abgegeben = !d.gespeichert().isEmpty() || d.angenommen();
    if (angenommen)
        *angenommen = d.angenommen();
    if (korrigieren && d.korrektur() != EsvDialog::Korrektur::Keine)
        korrigieren(d.korrektur());
    return abgegeben;
}

} // namespace tz
