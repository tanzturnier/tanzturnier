#include "digiseite.h"

#include "diagnoseanbindung.h"

#include "anzeigenamen.h"
#include "digistand.h"
#include "digiuebersicht.h"
#include "gestaltung.h"
#include "sprache.h"
#include "systemfarben.h"
#include "kern/rundenablauf.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "server/webserver.h"
#include "server/qr/qrcode.h"
#include "druck/digilisten.h"
#include "druckoptionen.h"
#include "vorschau.h"
#include "chairfreigabe.h"
#include "systemmeldung.h"
#include "diagnose/verbindungsbefund.h"
#include <QCheckBox>
#include <QDialog>
#include <QDir>
#include <QHash>
#include <QJsonObject>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QComboBox>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QUrl>
#include <QPushButton>
#include <QTimer>
#include <QDateTime>
#include <QSettings>
#include <QSplitter>
#include <QSpinBox>
#include <QFont>
#include <QHBoxLayout>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tz {
namespace {

QString artText(const QString &art)
{
    // Unübersetzt ablegen: Die Sprache kann im laufenden Programm wechseln.
    static const QHash<QString, const char *> texte{
        {"anmeldung", QT_TRANSLATE_NOOP("QObject", "Anmeldung")},
        {"anmeldung_fehlgeschlagen", QT_TRANSLATE_NOOP("QObject", "Fehlversuch")},
        {"anmeldung_gesperrt", QT_TRANSLATE_NOOP("QObject", "Sperre")},
        {"anmeldung_abgewiesen", QT_TRANSLATE_NOOP("QObject", "Abgewiesen")},
        {"abmeldung", QT_TRANSLATE_NOOP("QObject", "Abmeldung")},
        {"verdraengt", QT_TRANSLATE_NOOP("QObject", "Gerät ersetzt")},
        {"pins_neu", QT_TRANSLATE_NOOP("QObject", "Neue PINs")},
        {"pins_frei", QT_TRANSLATE_NOOP("QObject", "PINs freigegeben")},
        {"pins_gesperrt", QT_TRANSLATE_NOOP("QObject", "PIN-Freigabe zurückgenommen")},
        {"digi_gebunden", QT_TRANSLATE_NOOP("QObject", "Digi fest gebunden")},
        {"digi_zugeordnet", QT_TRANSLATE_NOOP("QObject", "Digi zugeordnet")},
        {"digi_geloest", QT_TRANSLATE_NOOP("QObject", "Digi gelöst")},
        {"digi_benannt", QT_TRANSLATE_NOOP("QObject", "Digi benannt")},
        {"freigabe", QT_TRANSLATE_NOOP("QObject", "Freigabe")},
        {"freigabe_ersetzt", QT_TRANSLATE_NOOP("QObject", "Freigabe ersetzt")},
        {"sperre", QT_TRANSLATE_NOOP("QObject", "Sperre der Runde")},
        {"entwurf", QT_TRANSLATE_NOOP("QObject", "Entwurf")},
        {"absendung", QT_TRANSLATE_NOOP("QObject", "Absendung")},
        {"entsperrt", QT_TRANSLATE_NOOP("QObject", "Entsperrt")},
        {"korrektur", QT_TRANSLATE_NOOP("QObject", "Korrektur")},
        {"runde_ersetzt", QT_TRANSLATE_NOOP("QObject", "Runde ersetzt")},
        {"handaenderung", QT_TRANSLATE_NOOP("QObject", "Am Turnierrechner geändert")},
        {"uebernahme", QT_TRANSLATE_NOOP("QObject", "Übernahme")},
        {"nachgeholt", QT_TRANSLATE_NOOP("QObject", "Nachgeholt")},
        {"bogen_verworfen", QT_TRANSLATE_NOOP("QObject", "Bogen verworfen")},
        {"ablage_angelegt", QT_TRANSLATE_NOOP("QObject", "Ablage angelegt")},
        {"ablage_geladen", QT_TRANSLATE_NOOP("QObject", "Ablage geladen")},
        {"ablage_umgezogen", QT_TRANSLATE_NOOP("QObject", "Ablage umgezogen")},
        {"ablage_defekt", QT_TRANSLATE_NOOP("QObject", "Ablage defekt")},
        {"protokoll_abgerissen", QT_TRANSLATE_NOOP("QObject", "Zeile abgerissen")},
    };
    const char *t = texte.value(art);
    return t ? QObject::tr(t) : art;
}

// Protokoll der digitalen Wertung mit Filter nach Wertungsrichter und Runde;
// „Drucken …“ öffnet die Vorschau mit der gefilterten Auswahl.
class DigiProtokollDialog : public QDialog {
    Q_DECLARE_TR_FUNCTIONS(tz::DigiProtokollDialog)
public:
    DigiProtokollDialog(Kontext &k, int turnierId, int rundenIndex, QWidget *eltern)
        : QDialog(eltern), m_k(k)
    {
        setObjectName("digiProtokoll");
        setWindowTitle(tr("Protokoll der digitalen Wertung"));
        setAttribute(Qt::WA_DeleteOnClose);
        resize(980, 560);
        auto *l = new QVBoxLayout(this);
        auto *filter = new QHBoxLayout;
        m_wr = new QComboBox;
        m_runde = new QComboBox;
        filter->addWidget(new QLabel(tr("Wertungsrichter:")));
        filter->addWidget(m_wr);
        filter->addWidget(new QLabel(tr("Runde:")));
        filter->addWidget(m_runde, 1);
        l->addLayout(filter);
        m_pruefung = new QLabel;
        m_pruefung->setWordWrap(true);
        l->addWidget(m_pruefung);
        m_tabelle = new QTableWidget(0, 6);
        m_tabelle->setObjectName("digiProtokollTabelle");
        m_tabelle->setHorizontalHeaderLabels(
            {tr("Nr."), tr("Zeit"), tr("Ereignis"), tr("Wertungsrichter"), tr("Runde"), tr("Beschreibung")});
        m_tabelle->verticalHeader()->hide();
        m_tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_tabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        m_tabelle->horizontalHeader()->setStretchLastSection(true);
        l->addWidget(m_tabelle, 1);
        auto *knoepfe = new QHBoxLayout;
        auto *drucken = new QPushButton(tr("Drucken …"));
        setzeDrucksymbol(drucken);
        auto *zu = new QPushButton(tr("Schließen"));
        knoepfe->addStretch();
        knoepfe->addWidget(drucken);
        knoepfe->addWidget(zu);
        l->addLayout(knoepfe);

        m_wr->addItem(tr("Alle"), 0);
        for (const auto &w : m_k.v->wertungsrichter)
            m_wr->addItem(QString::fromStdString(w.kennung + "  " + w.name), w.id);
        m_runde->addItem(tr("Alle Runden"), QString());
        for (const QJsonObject &o : m_k.server->digi().protokoll()) {
            if (!o.contains("turnierId"))
                continue;
            const QString schluessel = QStringLiteral("%1/%2").arg(o["turnierId"].toInt()).arg(o["runde"].toInt());
            if (m_runde->findData(schluessel) < 0)
                m_runde->addItem(kernText(o["rundenText"].toString()), schluessel);
        }
        if (const int i = m_runde->findData(QStringLiteral("%1/%2").arg(turnierId).arg(rundenIndex)); i >= 0)
            m_runde->setCurrentIndex(i);
        connect(m_wr, &QComboBox::currentIndexChanged, this, &DigiProtokollDialog::fuelle);
        connect(m_runde, &QComboBox::currentIndexChanged, this, &DigiProtokollDialog::fuelle);
        connect(&m_k.server->digi(), &DigiDienst::protokollErweitert, this, &DigiProtokollDialog::fuelle,
                Qt::QueuedConnection);
        connect(zu, &QPushButton::clicked, this, &QDialog::close);
        connect(drucken, &QPushButton::clicked, this, &DigiProtokollDialog::drucke);
        pruefeKette();
        fuelle();
    }

private:
    QString wrName(int id) const
    {
        for (const auto &w : m_k.v->wertungsrichter)
            if (w.id == id)
                return QString::fromStdString(w.kennung + " " + w.name);
        return {};
    }

    QList<QJsonObject> auswahl() const
    {
        QList<QJsonObject> a;
        const int wr = m_wr->currentData().toInt();
        const QString runde = m_runde->currentData().toString();
        for (const QJsonObject &o : m_k.server->digi().protokoll()) {
            if (wr && o["wertungsrichterId"].toInt() != wr)
                continue;
            if (!runde.isEmpty()
                && QStringLiteral("%1/%2").arg(o["turnierId"].toInt(-1)).arg(o["runde"].toInt(-1)) != runde)
                continue;
            a << o;
        }
        return a;
    }

    static QString zeit(const QJsonObject &o)
    {
        return QDateTime::fromMSecsSinceEpoch(o["ms"].toInteger()).toString(datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm:ss")));
    }

    // Kettenprüfung liest die ganze Datei: nur beim Öffnen und beim Drucken.
    void pruefeKette()
    {
        const auto p = m_k.server->digi().pruefeProtokoll();
        QString text = (p.ok ? QStringLiteral("✓ ") : QStringLiteral("✗ ")) + kernText(p.text);
        const QString pfad = m_k.server->digi().protokollPfad();
        text += pfad.isEmpty() ? tr("\nNur im Speicher – die Veranstaltung ist noch in keiner Datei gespeichert.")
                               : tr("\nDatei: %1").arg(QDir::toNativeSeparators(pfad));
        m_pruefung->setText(text);
        setzeTextrolle(m_pruefung, p.ok ? Farbrolle::Keine : Farbrolle::Fehler);
    }

    void fuelle()
    {
        const auto liste = auswahl();
        m_tabelle->setRowCount(static_cast<int>(liste.size()));
        for (int z = 0; z < liste.size(); ++z) {
            const QJsonObject &o = liste[z];
            const QStringList zellen{QString::number(o["nr"].toInteger()), zeit(o), artText(o["art"].toString()),
                                     wrName(o["wertungsrichterId"].toInt()), kernText(o["rundenText"].toString()),
                                     kernText(o["text"].toString())};
            for (int sp = 0; sp < zellen.size(); ++sp) {
                auto *i = m_tabelle->item(z, sp);
                if (!i)
                    m_tabelle->setItem(z, sp, i = new QTableWidgetItem);
                i->setText(zellen[sp]);
            }
        }
        m_tabelle->scrollToBottom();
    }

    void drucke()
    {
        QList<DigiProtokollZeile> zeilen;
        for (const QJsonObject &o : auswahl()) {
            const QString art = o["art"].toString();
            zeilen << DigiProtokollZeile{QString::number(o["nr"].toInteger()), zeit(o), artText(art),
                                         wrName(o["wertungsrichterId"].toInt()), o["text"].toString(),
                                         art == "entsperrt" || art == "korrektur" || art == "handaenderung" || art == "nachgeholt"};
        }
        const QString runde = m_runde->currentData().toString().isEmpty() ? QString() : m_runde->currentText();
        pruefeKette();
        const auto p = m_k.server->digi().pruefeProtokoll();
        const QString datei = QFileInfo(m_k.server->digi().protokollPfad()).fileName();
        zeigeVorschau({digiProtokollListe(*m_k.v, QString(), runde, zeilen, p.text, datei, druckSprache())}, this);
    }

    Kontext &m_k;
    QComboBox *m_wr, *m_runde;
    QLabel *m_pruefung;
    QTableWidget *m_tabelle;
};

// Tablet der Turnierleitung: Kopplungscode anzeigen, gekoppelte Geräte
// einzeln oder gesamt widerrufen (server/leitungszugang.h). Der Code wird
// nur hier gezeigt; Kennungen der Sitzungen sieht die App nicht.
// Mit `terminal` dasselbe für die Self-Service-Terminals des Check-ins.
class LeitungsDialog : public QDialog {
    Q_DECLARE_TR_FUNCTIONS(tz::LeitungsDialog)
public:
    LeitungsDialog(Webserver &server, bool terminal, QWidget *eltern)
        : QDialog(eltern), m_server(server), m_zugang(terminal ? server.terminals() : server.leitung()),
          m_seite(terminal ? QStringLiteral("/checkin") : QStringLiteral("/tablet"))
    {
        setObjectName(terminal ? QStringLiteral("terminalDialog") : QStringLiteral("leitungsDialog"));
        setAttribute(Qt::WA_DeleteOnClose);
        setWindowTitle(terminal ? tr("Check-in-Terminal") : tr("Tablet der Turnierleitung"));
        resize(720, 460);
        auto *l = new QVBoxLayout(this);
        auto *text = new QLabel(terminal
                                ? tr("An einem Terminal checken sich die Paare selbst ein. Tablet oder Rechner mit dem Turniernetz "
                                     "verbinden, die Adresse im Browser öffnen und einmal diesen Code eingeben. Die Kopplung gilt "
                                     "bis zum Ende der Veranstaltung, nach einem Neustart dieses Programms den neuen Code eingeben.")
                                : tr("Turnierleiter und Beisitzer sehen auf dem Tablet Auslosung, Wertungen und "
                                   "Ergebnisse vor der Siegerehrung. Tablet mit dem Turnier-WLAN verbinden, die "
                                   "Adresse öffnen und einmal diesen Code eingeben. Die Kopplung gilt bis zum "
                                   "nächsten Morgen (05:00) und nur für diese Veranstaltung."));
        text->setWordWrap(true);
        l->addWidget(text);
        m_adresse = new QLabel;
        m_adresse->setObjectName(QStringLiteral("leitungsAdresse"));
        m_adresse->setTextInteractionFlags(Qt::TextSelectableByMouse);
        l->addWidget(m_adresse);
        baueCode();
        l->addWidget(m_code);
        baueSitzungen();
        l->addWidget(m_liste, 1);
        auto *knoepfe = new QHBoxLayout;
        auto *einzeln = new QPushButton(tr("Ausgewähltes Gerät widerrufen"));
        auto *alle = new QPushButton(tr("Alle widerrufen"));
        auto *neu = new QPushButton(tr("Neuer Code"));
        auto *zu = new QPushButton(tr("Schließen"));
        knoepfe->addWidget(einzeln);
        knoepfe->addWidget(alle);
        knoepfe->addWidget(neu);
        knoepfe->addStretch();
        knoepfe->addWidget(zu);
        l->addLayout(knoepfe);

        if (terminal) {
            baueTerminal(l);
        } else {
            auto *anwesenheit = new QCheckBox(tr("Anwesenheit darf vom Tablet aus gesetzt werden"));
            anwesenheit->setObjectName(QStringLiteral("tabletAnwesenheit"));
            anwesenheit->setToolTip(tr("Gilt für alle gekoppelten Tablets und bleibt bis zum Ausschalten an, auch bei der nächsten Veranstaltung. Gesetzt werden kann je Turnier bis zur ersten Runde. Sonst zeigen die Tablets die Anwesenheit nur an."));
            anwesenheit->setChecked(m_server.tabletAnwesenheit());
            l->insertWidget(l->count() - 1, anwesenheit);
            connect(anwesenheit, &QCheckBox::toggled, this, [this](bool an) {
                m_server.setzeTabletAnwesenheit(an);
                speichereTabletAnwesenheit(an);
            });
        }
        auto &z = m_zugang;
        // Am Terminal wird der Code vor aller Augen eingegeben: Nach dem Abmelden gilt ein neuer.
        connect(einzeln, &QPushButton::clicked, this, [this, &z, terminal] {
            const int zeile = m_liste->currentRow();
            if (zeile >= 0 && m_liste->item(zeile, 0)) {
                z.widerrufe(m_liste->item(zeile, 0)->text());
                if (terminal)
                    z.erneuereCode();
            }
        });
        connect(alle, &QPushButton::clicked, this, [this, &z, terminal] {
            if (Systemmeldung::question(this, windowTitle(), tr("Alle gekoppelten Geräte abmelden?")) != QMessageBox::Yes)
                return;
            z.widerrufeAlle();
            if (terminal)
                z.erneuereCode();
        });
        connect(neu, &QPushButton::clicked, this, [&z] { z.erneuereCode(); }); // Gekoppelte bleiben gekoppelt
        connect(zu, &QPushButton::clicked, this, &QDialog::close);
        connect(&z, &Leitungszugang::geaendert, this, [this] { fuelle(); });
        auto *takt = new QTimer(this);
        connect(takt, &QTimer::timeout, this, [this] { fuelle(); });
        takt->start(5000);
        fuelle();
    }

private:
    void baueCode()
    {
        m_code = new QLabel;
        m_code->setObjectName(QStringLiteral("leitungsCode"));
        QFont f = m_code->font();
        f.setPointSize(f.pointSize() * 2 + 6);
        f.setBold(true);
        f.setLetterSpacing(QFont::AbsoluteSpacing, 6);
        m_code->setFont(f);
        m_code->setAlignment(Qt::AlignCenter);
        m_code->setTextInteractionFlags(Qt::TextSelectableByMouse);
        schwaerzeImBericht(m_code);
    }

    void baueSitzungen()
    {
        m_liste = new QTableWidget(0, 5);
        m_liste->setObjectName(QStringLiteral("leitungsSitzungen"));
        m_liste->setHorizontalHeaderLabels({tr("Nr."), tr("Gerät"), tr("Adresse"), tr("Gekoppelt"), tr("Letzter Kontakt")});
        m_liste->verticalHeader()->hide();
        m_liste->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_liste->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_liste->horizontalHeader()->setStretchLastSection(true);
    }

    // Was Paare am Terminal dürfen; gilt sofort und bleibt am Rechner gespeichert.
    void baueTerminal(QVBoxLayout *l)
    {
        const Terminaleinstellung e = m_server.terminal();
        auto *kennung = new QCheckBox(tr("Nur mit ID-Nummer oder gedrucktem Code suchen, nicht mit Name oder Startnummer"));
        kennung->setObjectName(QStringLiteral("terminalNurKennung"));
        kennung->setToolTip(tr("Wer nur den Namen eines Paars kennt, kann es dann nicht einchecken. Check-in-Listen mit alten Codes (nur Ziffern am Ende) bitte neu drucken."));
        kennung->setChecked(e.nurKennung);
        auto *geld = new QCheckBox(tr("Auch mit offenem Startgeld einchecken lassen"));
        geld->setObjectName(QStringLiteral("terminalStartgeld"));
        geld->setToolTip(tr("Ausgeschaltet schickt das Terminal Paare mit offenem Startgeld an den Check-in-Schalter."));
        geld->setChecked(e.trotzStartgeld);
        auto *hinweis = new QLineEdit(e.hinweis);
        hinweis->setObjectName(QStringLiteral("terminalHinweis"));
        hinweis->setMaxLength(200);
        hinweis->setPlaceholderText(tr("z. B. Startnummern bitte am Schalter abholen"));
        auto *zeile = new QHBoxLayout;
        auto *name = new QLabel(tr("&Hinweis nach dem Check-in:"));
        name->setBuddy(hinweis);
        zeile->addWidget(name);
        zeile->addWidget(hinweis, 1);
        l->insertWidget(l->count() - 1, kennung);
        l->insertWidget(l->count() - 1, geld);
        l->insertLayout(l->count() - 1, zeile);
        const auto merke = [this, kennung, geld, hinweis] {
            const Terminaleinstellung neu{kennung->isChecked(), geld->isChecked(), hinweis->text().trimmed()};
            m_server.setzeTerminal(neu);
            speichereTerminaleinstellung(neu);
        };
        connect(kennung, &QCheckBox::toggled, this, merke);
        connect(geld, &QCheckBox::toggled, this, merke);
        connect(hinweis, &QLineEdit::textChanged, this, merke);
    }

    void fuelle()
    {
        auto &z = m_zugang;
        m_code->setText(z.code());
        const QStringList adressen = digiAdressen(m_server.port());
        QString basis = adressen.isEmpty() ? QStringLiteral("http://localhost:%1/digi").arg(m_server.port()) : adressen.first();
        basis.replace(QStringLiteral("/digi"), m_seite);
        m_adresse->setText(m_server.port() ? tr("Adresse: %1").arg(basis) : tr("Webserver nicht gestartet."));
        const auto liste = z.sitzungen();
        m_liste->setRowCount(static_cast<int>(liste.size()));
        const auto zeit = [](qint64 ms) { return QDateTime::fromMSecsSinceEpoch(ms).toString(QStringLiteral("HH:mm:ss")); };
        for (int i = 0; i < liste.size(); ++i) {
            const auto &s = liste[i];
            const QStringList zellen{s.nummer, s.geraet, s.adresse, zeit(s.gekoppelt), zeit(s.letzterKontakt)};
            for (int sp = 0; sp < zellen.size(); ++sp) {
                auto *item = m_liste->item(i, sp);
                if (!item)
                    m_liste->setItem(i, sp, item = new QTableWidgetItem);
                item->setText(zellen[sp]);
            }
        }
    }

    Webserver &m_server;
    Leitungszugang &m_zugang;
    const QString m_seite;
    QLabel *m_adresse, *m_code;
    QTableWidget *m_liste;
};

} // namespace

void zeigeTabletDialog(Webserver &server, QWidget *eltern)
{
    (new LeitungsDialog(server, false, eltern))->open();
}

void zeigeTerminalDialog(Webserver &server, QWidget *eltern)
{
    (new LeitungsDialog(server, true, eltern))->open();
}

Terminaleinstellung ladeTerminaleinstellung()
{
    const QSettings s;
    return {s.value(QStringLiteral("terminal/nurKennung"), false).toBool(), s.value(QStringLiteral("terminal/trotzStartgeld"), false).toBool(),
            s.value(QStringLiteral("terminal/hinweis")).toString()};
}

void speichereTerminaleinstellung(const Terminaleinstellung &e)
{
    QSettings s;
    s.setValue(QStringLiteral("terminal/nurKennung"), e.nurKennung);
    s.setValue(QStringLiteral("terminal/trotzStartgeld"), e.trotzStartgeld);
    s.setValue(QStringLiteral("terminal/hinweis"), e.hinweis);
}

bool ladeTabletAnwesenheit()
{
    return QSettings().value(QStringLiteral("tablet/anwesenheit"), false).toBool();
}

void speichereTabletAnwesenheit(bool an)
{
    QSettings().setValue(QStringLiteral("tablet/anwesenheit"), an);
}

DigiSeite::DigiSeite(Kontext &k, int id) : Seite(k), m_id(id)
{
    baueEinrichtung();
    auto *l = new QVBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    baueKopf(l);
    baueListe();
    auto *teilung = new QSplitter(Qt::Horizontal);
    teilung->addWidget(m_liste);
    auto *rechts = new QWidget;
    auto *bogen = new QVBoxLayout(rechts);
    bogen->setContentsMargins(abstand::kKlein, 0, 0, 0);
    baueTanzwahl(bogen);
    baueUhr(bogen);
    baueBogen(bogen);
    teilung->addWidget(rechts);
    teilung->setSizes({430, 420});
    teilung->setChildrenCollapsible(false);
    l->addWidget(teilung, 1);
    baueKnoepfe(l);
    m_takt = new QTimer(this);
    connect(m_takt, &QTimer::timeout, this, [this] {
        if (sichtbar())
            aktualisiere();
        else
            m_takt->stop();
    });
    verbindeBedienung();
    verbindeDienst();
}

void DigiSeite::baueKopf(QVBoxLayout *l)
{
    auto *oben = new QHBoxLayout;
    m_hinweis = new QLabel;
    m_hinweis->setWordWrap(true);
    oben->addWidget(m_hinweis, 1);
    m_frei = new QPushButton; // nur absolute Wertung: nächster Tanz
    m_frei->setObjectName(QStringLiteral("digiTanzFrei"));
    oben->addWidget(m_frei);
    l->addLayout(oben);
}

void DigiSeite::baueListe()
{
    m_liste = new QTableWidget(0, 6);
    m_liste->setHorizontalHeaderLabels({tr("Wertungsrichter"), tr("Verbindung"), tr("Kontakt"), tr("Akku"),
                                       tr("Tänze"), tr("Bogen")});
    m_liste->verticalHeader()->hide();
    m_liste->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_liste->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_liste->setSelectionMode(QAbstractItemView::SingleSelection);
    m_liste->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_liste->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
}

void DigiSeite::baueTanzwahl(QVBoxLayout *bogen)
{
    auto *tanzZeile = new QHBoxLayout;
    m_tanzText = new QLabel(tr("Tanz:"));
    m_tanz = new QComboBox;
    m_tanz->setObjectName(QStringLiteral("digiTanz"));
    m_tanz->setAccessibleName(tr("Tanz der absolut gewerteten Runde"));
    m_tanz->setToolTip(tr("Absolut gewertete Runden werden Tanz für Tanz freigegeben. Stand, Bogen und Korrektur "
                          "gelten für den hier gewählten Tanz."));
    m_tanzText->setBuddy(m_tanz);
    tanzZeile->addWidget(m_tanzText);
    tanzZeile->addWidget(m_tanz, 1);
    bogen->addLayout(tanzZeile);
}

// Countdown, nur für absolut gewertete Runden sichtbar.
void DigiSeite::baueUhr(QVBoxLayout *bogen)
{
    m_uhrZeile = new QWidget;
    auto *uhr = new QHBoxLayout(m_uhrZeile);
    uhr->setContentsMargins(0, 0, 0, 0);
    auto *uhrText = new QLabel(tr("Countdown (s):"));
    m_uhrDauer = new QSpinBox;
    m_uhrDauer->setObjectName(QStringLiteral("digiUhrDauer"));
    m_uhrDauer->setRange(5, 600);
    m_uhrDauer->setToolTip(tr("Musikdauer in Sekunden. Vorgabe nach dem Handbuch der WDSF für die Runde."));
    uhrText->setBuddy(m_uhrDauer);
    m_uhrKnopf = new QPushButton;
    m_uhrKnopf->setObjectName(QStringLiteral("digiUhr"));
    m_uhrKnopf->setToolTip(tr("Mit der Musik starten. Alle Geräte zeigen dieselbe Restzeit, die letzten 15 Sekunden rot."));
    m_uhrRest = new QLabel;
    uhr->addWidget(uhrText);
    uhr->addWidget(m_uhrDauer);
    uhr->addWidget(m_uhrKnopf);
    uhr->addWidget(m_uhrRest, 1);
    bogen->addWidget(m_uhrZeile);
}

void DigiSeite::baueBogen(QVBoxLayout *bogen)
{
    m_akkuwarnung = new QLabel;
    m_akkuwarnung->setObjectName(QStringLiteral("digiAkku"));
    m_akkuwarnung->setTextFormat(Qt::PlainText);
    m_akkuwarnung->setWordWrap(true);
    setzeTextrolle(m_akkuwarnung, Farbrolle::Fehler);
    m_akkuwarnung->hide();
    bogen->addWidget(m_akkuwarnung);
    m_stand = new QLabel;
    m_stand->setTextFormat(Qt::PlainText);
    m_stand->setWordWrap(true);
    bogen->addWidget(m_stand);
    m_vorschau = new QTableWidget;
    m_vorschau->setObjectName("digiLive");
    m_vorschau->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_vorschau->setSelectionMode(QAbstractItemView::NoSelection);
    m_vorschau->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_vorschau->horizontalHeader()->setStretchLastSection(true);
    m_vorschau->setAlternatingRowColors(true);
    bogen->addWidget(m_vorschau, 1);
}

void DigiSeite::baueKnoepfe(QVBoxLayout *l)
{
    auto *unten = new QHBoxLayout;
    m_korrektur = new QPushButton(tr("Erneut freigeben …"));
    m_korrektur->setObjectName(QStringLiteral("digiErneutFrei"));
    m_korrektur->setToolTip(tr("Öffnet den abgesendeten Bogen des gewählten Wertungsrichters noch einmal, damit er ihn am Digi ändern kann. "
                               "Geht, solange die Runde bei „Wertungen erfassen“ steht."));
    unten->addWidget(m_korrektur);
    auto *boegen = new QPushButton(tr("Wertungsbögen drucken …"));
    boegen->setObjectName(QStringLiteral("digiBoegen"));
    boegen->setToolTip(tr("Digital abgegebene Bögen der Runde mit WDSF-Prüfsumme und Unterschrift"));
    setzeDrucksymbol(boegen);
    unten->addWidget(boegen);
    connect(boegen, &QPushButton::clicked, this, [this] { druckeBoegen(false); });
    unten->addStretch();
    l->addLayout(unten);
}

void DigiSeite::verbindeBedienung()
{
    connect(m_pins, &QCheckBox::toggled, this, &DigiSeite::aktualisiere);
    connect(m_autoWeiter, &QCheckBox::toggled, this, [](bool an) {
        QSettings().setValue(QStringLiteral("digi/automatischZurAuswertung"), an);
    });
    connect(m_liste, &QTableWidget::currentCellChanged, this, &DigiSeite::aktualisiere);
    connect(m_tanz, &QComboBox::activated, this, [this] {
        m_tanzVonHand = true;
        aktualisiere();
    });
    connect(m_uhrKnopf, &QPushButton::clicked, this, [this] {
        const Turnier *t = turnier();
        if (!t || t->id != m_id)
            return;
        auto &d = m_k.server->digi();
        const int ri = t->ablauf.runde, tanz = gewaehlterTanz();
        if (d.uhrRest(m_id, ri, tanz))
            d.stoppeUhr(m_id, ri, tanz);
        else
            d.starteUhr(m_id, ri, tanz, m_uhrDauer->value());
        aktualisiere();
    });
    connect(m_frei, &QPushButton::clicked, this, [this] {
        aktualisiere();
        if (!m_frei->isEnabled())
            return;
        auto &d = m_k.server->digi();
        d.setzeVeranstaltung(*m_k.v);
        QString fehler;
        if (d.gibFrei(m_id, turnier()->ablauf.runde, &fehler).isEmpty())
            Systemmeldung::information(this, tr("Freigabe"), kernText(fehler));
        m_tanzVonHand = false; // AJS: die Anzeige springt auf den eben freigegebenen Tanz
        aktualisiere();
    });
    connect(m_pinFrei, &QPushButton::clicked, this, [this] {
        auto &d = m_k.server->digi();
        d.setzeVeranstaltung(*m_k.v);
        d.setzePinFreigabe(m_id, !d.pinsFrei(m_id), qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME")));
        aktualisiere();
        emit standGeaendert();
    });
    connect(m_korrektur, &QPushButton::clicked, this, &DigiSeite::gibBogenErneutFrei);
}

void DigiSeite::verbindeDienst()
{
    connect(&m_k.server->digi(), &DigiDienst::entwurfGeaendert, this, [this](int id, int, int) {
        if (sichtbar() && id == m_id)
            aktualisiere();
    }, Qt::QueuedConnection);
    connect(&m_k.server->digi(), &DigiDienst::statusGeaendert, this, [this] {
        if (sichtbar())
            aktualisiere();
        emit standGeaendert();
        pruefeAutomatischeWeiterleitung();
    }, Qt::QueuedConnection);
    connect(&m_k.server->digi(), &DigiDienst::bogenAbgesendet, this,
            [this](int id, int ri, int, int) {
                if (id == m_id && ri == (turnier() ? turnier()->ablauf.runde : -1))
                    QTimer::singleShot(0, this, &DigiSeite::pruefeAutomatischeWeiterleitung);
            }, Qt::QueuedConnection);
}

void DigiSeite::gibBogenErneutFrei()
{
    const auto *i = m_liste->item(m_liste->currentRow(), 0);
    const auto *t = turnier();
    if (!i || !t || t->id != m_id)
        return;
    const int wr = i->data(Qt::UserRole).toInt(), ri = t->ablauf.runde;
    const int tanz = gewaehlterTanz();
    const QString name = i->text(); // die Liste lädt neu, solange ein Fenster offen ist
    if (!chairFreigabe(this, *m_k.v, *turnier()))
        return;
    // Wer und warum: beides steht im Protokoll, die Begründung ist Pflicht.
    QDialog frage(this);
    frage.setWindowTitle(tr("Erneut freigeben"));
    auto *form = new QFormLayout(&frage);
    auto *text = new QLabel((tanz < 0 ? tr("Bogen von %1 wieder öffnen? Die bisherige Wertung wird aus der "
                                           "Auswertung entfernt, bis das Gerät erneut absendet.").arg(name)
                                      : tr("Bogen von %1 für den Tanz „%2“ wieder öffnen? Die bisherige Wertung "
                                           "dieses Tanzes wird aus der Auswertung entfernt, bis das Gerät "
                                           "erneut absendet.").arg(name, m_tanz->currentData(Qt::UserRole + 1).toString())));
    text->setWordWrap(true);
    form->addRow(text);
    auto *pin = new QLabel(tr("Ist das Digi schon wieder auf der Startseite, gibt der Wertungsrichter dort seine PIN noch einmal ein."));
    pin->setWordWrap(true);
    form->addRow(pin);
    auto *wer = new QLineEdit(qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME")));
    auto *grund = new QPlainTextEdit;
    grund->setPlaceholderText(tr("Pflichtfeld, steht im Protokoll der digitalen Wertung"));
    form->addRow(tr("Name am Turnierrechner:"), wer);
    form->addRow(tr("Begründung:"), grund);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    knoepfe->button(QDialogButtonBox::Ok)->setText(tr("Erneut freigeben"));
    knoepfe->button(QDialogButtonBox::Ok)->setEnabled(false);
    connect(grund, &QPlainTextEdit::textChanged, &frage, [grund, knoepfe] {
        knoepfe->button(QDialogButtonBox::Ok)->setEnabled(!grund->toPlainText().trimmed().isEmpty());
    });
    connect(knoepfe, &QDialogButtonBox::accepted, &frage, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, &frage, &QDialog::reject);
    form->addRow(knoepfe);
    if (frage.exec() == QDialog::Accepted
        && !m_k.server->digi().entsperreBogen(m_id, ri, wr, grund->toPlainText(), wer->text(), tanz))
        Systemmeldung::information(this, tr("Korrektur"), tr("Runde oder Bogen wurde inzwischen geändert."));
    aktualisiere();
}

// Gilt für das ganze Turnier und wird schon vor der ersten Runde gebraucht.
void DigiSeite::baueEinrichtung()
{
    m_einrichtung = new QDialog(this);
    m_einrichtung->setObjectName(QStringLiteral("digiEinrichtung"));
    m_einrichtung->setWindowTitle(tr("Digis einrichten"));
    m_einrichtung->resize(820, 560);
    auto *l = new QVBoxLayout(m_einrichtung);
    auto *oben = new QHBoxLayout;
    m_qr = new QLabel;
    oben->addWidget(m_qr);
    auto *info = new QVBoxLayout;
    baueZugangsangaben(info);
    oben->addLayout(info, 1);
    l->addLayout(oben);
    baueZugangsliste();
    l->addWidget(m_zugang, 1);
    baueEinrichtungsknoepfe(l);
    connect(m_adresse, &QComboBox::currentTextChanged, this, [this](const QString &url) {
        QPixmap bild;
        if (!url.isEmpty())
            bild.loadFromData(qr::alsPng(qr::erzeuge(url.toUtf8()), 5));
        m_qr->setPixmap(bild);
    });
}

void DigiSeite::baueZugangsangaben(QVBoxLayout *info)
{
    m_info = new QLabel;
    m_info->setObjectName(QStringLiteral("digiInfo"));
    m_info->setWordWrap(true);
    info->addWidget(m_info);
    m_adresse = new QComboBox;
    info->addWidget(m_adresse);
    m_browser = new QCheckBox(tr("Werten im Browser erlauben (unverschlüsselt)"));
    m_browser->setObjectName(QStringLiteral("digiBrowser"));
    m_browser->setToolTip(tr("Im Browser kann jeder im selben WLAN PINs und Wertungen mitlesen. Ausgeschaltet wertet nur noch die "
                             "Digi-App, sie verschlüsselt. Gilt für alle Turniere an diesem Rechner."));
    connect(m_browser, &QCheckBox::clicked, this, &DigiSeite::stelleBrowserUm);
    info->addWidget(m_browser);
    m_pins = new QCheckBox(tr("PINs anzeigen"));
    info->addWidget(m_pins);
    m_autoWeiter = new QCheckBox(tr("Nach vollständiger Digi-Abgabe automatisch zur Auswertung weitergehen"));
    m_autoWeiter->setChecked(QSettings().value(QStringLiteral("digi/automatischZurAuswertung"), false).toBool());
    m_autoWeiter->setToolTip(tr("Nur wenn alle erwarteten Bögen übernommen sind, keine Korrektur offen ist und der Ablauf keine Sperre meldet."));
    info->addWidget(m_autoWeiter);
    m_zugangStand = new QLabel;
    m_zugangStand->setWordWrap(true);
    info->addWidget(m_zugangStand);
    auto *aktionen = new QHBoxLayout;
    m_pinFrei = new QPushButton(tr("PINs freigeben"));
    m_pinFrei->setObjectName(QStringLiteral("digiPinFrei"));
    m_pinFrei->setToolTip(tr("Zeigt das Turnier auf der Startseite der Digi-App. Die Wertungsrichter können sich schon vor der ersten "
                             "Runde anmelden, jede Runde öffnet sich mit „Wertungen erfassen“ von selbst. Zurückgenommen nimmt "
                             "der Rechner keine Wertungen von Digis mehr an."));
    aktionen->addWidget(m_pinFrei);
    auto *pruefen = new QPushButton(tr("Verbindung prüfen …"));
    pruefen->setObjectName(QStringLiteral("verbindungPruefen"));
    pruefen->setToolTip(tr("Sagt, warum ein Digi keine Verbindung hat und was zu tun ist"));
    aktionen->addWidget(pruefen);
    connect(pruefen, &QPushButton::clicked, this, [this] { zeigeVerbindungspruefung(m_einrichtung->parentWidget()->window()); });
    aktionen->addStretch();
    info->addLayout(aktionen);
}

void DigiSeite::baueZugangsliste()
{
    m_zugang = new QTableWidget(0, 4);
    m_zugang->setObjectName(QStringLiteral("digiZugang"));
    schwaerzeImBericht(m_zugang, 1);
    m_zugang->setHorizontalHeaderLabels({tr("Wertungsrichter"), tr("PIN"), tr("Verbindung"), tr("Akku")});
    m_zugang->verticalHeader()->hide();
    m_zugang->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_zugang->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_zugang->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_zugang->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
}

void DigiSeite::baueEinrichtungsknoepfe(QVBoxLayout *l)
{
    auto *unten = new QHBoxLayout;
    // Auch bei Papierwertung gebraucht. Der Name grenzt es von den Tablets der Wertungsrichter ab.
    auto *tablet = new QPushButton(tr("Tablet der Turnierleitung …"));
    tablet->setObjectName(QStringLiteral("tabletKnopf"));
    tablet->setToolTip(tr("Tablet der Turnierleitung (Turnierleiter, Beisitzer) koppeln: Adresse und Kopplungscode anzeigen, "
                          "gekoppelte Geräte widerrufen"));
    unten->addWidget(tablet);
    connect(tablet, &QPushButton::clicked, this, [this] { zeigeTabletDialog(*m_k.server, m_einrichtung); });
    auto *digis = new QPushButton(tr("Alle Geräte …"));
    digis->setObjectName(QStringLiteral("digisKnopf"));
    digis->setToolTip(tr("Alle Geräte mit der Digi-App im Netz: benennen, fest an diesen Rechner binden, einem Wertungsrichter zuordnen"));
    unten->addWidget(digis);
    connect(digis, &QPushButton::clicked, this, [this] { zeigeDigiUebersicht(*m_k.server, m_einrichtung); });
    auto *pinListe = new QPushButton(tr("WR-PIN-Liste drucken …"));
    setzeDrucksymbol(pinListe);
    auto *protokoll = new QPushButton(tr("Protokoll …"));
    unten->addWidget(pinListe);
    unten->addWidget(protokoll);
    auto *alleBoegen = new QPushButton(tr("Wertungsbögen aller Runden …"));
    alleBoegen->setToolTip(tr("Digital abgegebene Bögen aller Runden mit WDSF-Prüfsumme und Unterschrift"));
    setzeDrucksymbol(alleBoegen);
    unten->addWidget(alleBoegen);
    connect(alleBoegen, &QPushButton::clicked, this, [this] { druckeBoegen(true); });
    unten->addStretch();
    auto *zu = new QPushButton(tr("Schließen"));
    unten->addWidget(zu);
    connect(zu, &QPushButton::clicked, m_einrichtung, &QDialog::close);
    connect(m_einrichtung, &QDialog::finished, this, [this] { m_pins->setChecked(false); });
    l->addLayout(unten);
    connect(pinListe, &QPushButton::clicked, this, &DigiSeite::druckePinListe);
    connect(protokoll, &QPushButton::clicked, this, [this] {
        const Turnier *t = turnier();
        (new DigiProtokollDialog(m_k, m_id, t ? t->ablauf.runde : -1, m_einrichtung))->show();
    });
}

// Persönlicher QR-Code je Wertungsrichter: Adresse mit Einmal-Token.
void DigiSeite::druckePinListe()
{
    auto &d = m_k.server->digi();
    d.setzeVeranstaltung(*m_k.v);
    const bool browser = m_k.server->browserwertung();
    const QString basis = !browser ? QString() : m_adresse->currentText().isEmpty()
                              ? (m_k.server->port() ? QStringLiteral("http://localhost:%1/digi").arg(m_k.server->port())
                                                    : QString())
                              : m_adresse->currentText();
    QList<WrPinEintrag> liste;
    for (const QJsonValue &w : d.pinListe()) {
        const QJsonObject o = w.toObject();
        WrPinEintrag e{o["kennung"].toString(), o["name"].toString(), o["pin"].toString(), {}, {}};
        if (!basis.isEmpty()) {
            e.anmeldeUrl = basis + QStringLiteral("#t=") + d.anmeldeToken(o["id"].toInt());
            if (const auto code = qr::erzeuge(e.anmeldeUrl.toUtf8()); code.gueltig())
                e.qr = code.module;
        }
        liste << e;
    }
    d.speichereAblage(); // Tokens der gedruckten QR-Codes sofort sichern
    const QStringList app = browser ? QStringList() : digiAdressen(m_k.server->appPort());
    const QString adresse = app.isEmpty() ? basis : QUrl(app.first()).authority();
    zeigeVorschau({wrPinListe(*m_k.v, liste, adresse, druckSprache(), !browser)}, m_einrichtung, {}, {}, true);
}

void DigiSeite::zeigeEinrichtung(int turnier)
{
    zeige(turnier);
    m_einrichtung->show();
    m_einrichtung->raise();
    m_einrichtung->activateWindow();
}

bool DigiSeite::sichtbar() const
{
    return isVisible() || m_einrichtung->isVisible();
}

const Turnier *DigiSeite::meinTurnier() const
{
    for (const Turnier &t : m_k.v->turniere)
        if (t.id == m_id)
            return &t;
    return nullptr;
}

bool DigiSeite::imEinsatz() const
{
    const Turnier *t = meinTurnier();
    if (!t || !m_k.server)
        return false;
    const auto &d = m_k.server->digi();
    if (d.pinsFrei(m_id))
        return true;
    const int ri = t->ablauf.runde;
    if (ri < 0 || ri >= static_cast<int>(t->runden.size()))
        return false;
    const Runde &r = t->runden[static_cast<size_t>(ri)];
    const int taenze = istAjsRunde(r) ? static_cast<int>(effektiveTaenze(*t, r).size()) : 0;
    for (const int id : effektiveWertungsrichter(*t, r))
        for (int tanz = taenze ? 0 : -1; tanz < taenze; ++tanz)
            if (d.bogen(m_id, ri, id, tanz))
                return true;
    return false;
}

QString DigiSeite::kurzstand() const
{
    const Turnier *t = meinTurnier();
    if (!t || !m_k.server)
        return {};
    const DigiRundenstand s = m_k.server->digi().rundenstand(m_id, t->ablauf.runde);
    QString text = s.eingeteilt ? tr("%1 von %2 Bögen").arg(s.da).arg(s.eingeteilt) : QString();
    if (const int leer = static_cast<int>(leereAkkus().size()); leer > 0)
        text += (text.isEmpty() ? QString() : QStringLiteral(" · ")) + (leer == 1 ? tr("⚠ 1 Akku fast leer") : tr("⚠ %1 Akkus fast leer").arg(leer));
    return text;
}

QStringList DigiSeite::leereAkkus() const
{
    QStringList namen;
    if (!m_k.server)
        return namen;
    const Turnier *t = meinTurnier();
    const QJsonArray wr = m_k.server->digi().status()["wertungsrichter"].toArray();
    for (const auto &x : wr) {
        const QJsonObject w = x.toObject();
        if (t && w["angemeldet"].toBool() && w["akku"].isDouble() && akkuFastLeer(w["akku"].toInt(), w["laedt"].toBool())
            && std::find(t->wertungsrichterIds.begin(), t->wertungsrichterIds.end(), w["id"].toInt()) != t->wertungsrichterIds.end())
        {
            const int stand = w["akku"].toInt();
            namen << tr("%1 %2 (%3 %)").arg(w["kennung"].toString(), w["name"].toString()).arg(stand);
        }
    }
    return namen;
}

void DigiSeite::zeige(int turnier)
{
    m_turnier = turnier;
    auto &server = *m_k.server;
    server.digi().setzeVeranstaltung(*m_k.v);
    const auto alt = m_adresse->currentText();
    m_adresse->clear();
    if (server.port())
        m_adresse->addItems(digiAdressen(server.port()));
    m_adresse->setCurrentText(alt);
    m_adresse->setPlaceholderText(server.port() ? tr("Keine WLAN-Adresse gefunden") : tr("Server nicht gestartet"));
    aktualisiere();
    m_takt->start(1000);
}

void DigiSeite::showEvent(QShowEvent *e)
{
    Seite::showEvent(e);
    m_takt->start(1000);
}

int DigiSeite::gewaehlterTanz() const
{
    return !m_tanz->isHidden() && m_tanz->currentIndex() >= 0 ? m_tanz->currentIndex() : -1;
}

// Bogen eines Wertungsrichters für den Ausdruck; ohne Uhrzeit, wenn er noch nichts abgegeben hat.
DigiWertungsbogen DigiSeite::druckbogen(const Turnier &t, int ri, int wertungsrichter) const
{
    const Runde &r = t.runden[static_cast<size_t>(ri)];
    const bool ajs = istAjsRunde(r);
    DigiWertungsbogen b;
    b.art = ajs ? DigiWertungsbogen::Art::Absolut
                : istPlatzierungsrunde(r) ? DigiWertungsbogen::Art::Plaetze : DigiWertungsbogen::Art::Kreuze;
    if (const Wertungsrichter *w = findeWertungsrichter(*m_k.v, wertungsrichter))
        b.wertungsrichter = QString::fromStdString(w->kennung + "  " + w->name);
    for (const int nr : r.startnummern)
        b.startnummern << nr;
    qint64 zeit = 0;
    const auto taenze = effektiveTaenze(t, r);
    for (int i = 0; i < static_cast<int>(taenze.size()); ++i) {
        const DigiBogen *bogen = m_k.server->digi().bogen(m_id, ri, wertungsrichter, ajs ? i : -1);
        b.taenze << QString::fromStdString(taenze[static_cast<size_t>(i)]);
        b.werte << QStringList();
        const size_t zeile = ajs ? 0 : static_cast<size_t>(i);
        if (!bogen || !bogen->abgesendet || bogen->startnummern != r.startnummern || zeile >= bogen->werte.size())
            continue;
        b.werte.last() = digiDruckwerte(*bogen, zeile, r);
        if (!bogen->punkte.empty()) {
            for (const std::string &g : bogen->gebiete)
                b.gebiete << QString::fromStdString(g);
            b.punkte = bogen->punkte;
        }
        zeit = std::max(zeit, bogen->zeitpunkt);
        b.pruefsumme = std::max(b.pruefsumme, bogen->wdsfPruefsumme);
        if (!bogen->unterschrift.empty())
            b.unterschrift = bogen->unterschrift;
    }
    if (zeit)
        b.abgegeben = QDateTime::fromMSecsSinceEpoch(zeit).toString(QStringLiteral("HH:mm:ss"));
    return b;
}

QList<DigiWertungsbogen> DigiSeite::boegen(int ri) const
{
    const Turnier *t = meinTurnier();
    if (!t || ri < 0 || ri >= static_cast<int>(t->runden.size()))
        return {};
    QList<DigiWertungsbogen> liste;
    for (const int id : effektiveWertungsrichter(*t, t->runden[static_cast<size_t>(ri)]))
        if (const DigiWertungsbogen b = druckbogen(*t, ri, id); !b.abgegeben.isEmpty())
            liste << b;
    return liste;
}

void DigiSeite::druckeBoegen(bool alleRunden)
{
    const Turnier *t = meinTurnier();
    if (!t)
        return;
    QList<Dokument> blaetter;
    for (int ri = alleRunden ? 0 : t->ablauf.runde; ri < static_cast<int>(t->runden.size()) && (alleRunden || ri == t->ablauf.runde); ++ri)
        if (const auto liste = boegen(ri); !liste.isEmpty())
            blaetter << digiWertungsboegen(*m_k.v, QString::fromStdString(t->titel), QString::fromStdString(rundenName(*t, ri)), liste, druckSprache());
    QWidget *eltern = alleRunden ? static_cast<QWidget *>(m_einrichtung) : this;
    if (blaetter.isEmpty()) {
        Systemmeldung::information(eltern, tr("Wertungsbögen"), alleRunden ? tr("In diesem Turnier ist noch kein Bogen digital abgegeben.")
                                                                          : tr("Für diese Runde ist noch kein Bogen digital abgegeben."));
        return;
    }
    zeigeVorschau(blaetter, eltern);
}

bool browserwertungErlaubt() { return QSettings().value(QStringLiteral("digi/browserwertung"), false).toBool(); }

void DigiSeite::zeigeBrowserweg()
{
    const bool an = m_k.server->browserwertung();
    m_browser->setChecked(an);
    m_qr->setVisible(an);
    m_adresse->setVisible(an);
    // Beides aus: digital wertet niemand mehr, das muss auffallen.
    const bool ohneApp = m_k.server->port() && !m_k.server->appPort(), nichts = !an && ohneApp;
    m_info->setText(nichts ? tr("Die Digi-App ist gerade nicht erreichbar, und Werten im Browser ist ausgeschaltet. Digital werten geht so nicht.")
                    : ohneApp ? tr("Die Digi-App ist gerade nicht erreichbar. Woran es liegt, sagt „Verbindung prüfen …“. Im Browser: Gerät mit dem "
                                   "Turnier-WLAN verbinden, QR-Code scannen und mit PIN anmelden. Achtung: Im Browser kann jeder im selben WLAN "
                                   "PINs und Wertungen mitlesen.")
                    : an   ? tr("Geräte mit dem Turnier-WLAN verbinden. Die Digi-App findet das Turnier von selbst, sobald die PINs "
                                "freigegeben sind. Im Browser: QR-Code scannen und mit PIN anmelden. Achtung: Im Browser kann jeder im selben WLAN "
                                "PINs und Wertungen mitlesen.")
                           : tr("Geräte mit dem Turnier-WLAN verbinden. Die Digi-App findet das Turnier von selbst, sobald die PINs "
                                "freigegeben sind. Für Geräte ohne die App müssen Sie das Werten im Browser erst erlauben."));
    setzeTextrolle(m_info, nichts ? Farbrolle::Fehler : Farbrolle::Keine);
}

void DigiSeite::stelleBrowserUm(bool an)
{
    auto &server = *m_k.server;
    if (const int n = server.browserDigis(); !an && n > 0
        && Systemmeldung::question(this, windowTitle(),
                                   tr("Im Browser angemeldete Geräte: %1. Sie werden abgemeldet, weiter geht es dort nur in der Digi-App. Was ein "
                                      "Gerät noch nicht gesendet hat, bleibt auf ihm liegen, bis Sie das Werten im Browser wieder erlauben und "
                                      "der Wertungsrichter sich dort neu anmeldet.\n\nWerten im Browser jetzt ausschalten?").arg(n))
               != QMessageBox::Yes) {
        zeigeBrowserweg();
        return;
    }
    server.setzeBrowserwertung(an);
    QSettings().setValue(QStringLiteral("digi/browserwertung"), an);
    zeigeBrowserweg();
}

void DigiSeite::aktualisiere()
{
    zeigeBrowserweg();
    const Turnier *t = turnier();
    m_frei->setEnabled(false);
    m_korrektur->setEnabled(false);
    if (!t || t->id != m_id)
        return;
    Digistand stand(*m_k.v, *t, m_k.server->digi().status());
    zeigeTanzwahl(stand);
    stand.waehle(stand.absolut() && m_tanz->currentIndex() >= 0 ? m_tanz->currentIndex() : -1);
    const QSignalBlocker block(m_liste);
    const QList<Digizeile> zeilen = zeigeGeraete(stand);
    const int z = m_liste->currentRow();
    const Digizeile gewaehlt = z >= 0 && z < zeilen.size() ? zeilen[z] : Digizeile{};
    m_korrektur->setEnabled(stand.bereit() && gewaehlt.abgesendet);
    m_stand->setText(gewaehlt.name + digiBogenzeile(gewaehlt.bogen));
    zeigeUhr(stand);
    zeigeBogen(stand, gewaehlt.bogen);
    zeigeFreigabe(stand, static_cast<int>(std::ranges::count(zeilen, true, &Digizeile::erfasst)));
}

// AJS: ohne Wahl von Hand steht die Tanzwahl auf dem zuletzt freigegebenen Tanz.
void DigiSeite::zeigeTanzwahl(const Digistand &stand)
{
    m_tanz->setVisible(stand.absolut());
    m_tanzText->setVisible(stand.absolut());
    if (!stand.absolut()) {
        m_tanzVonHand = false;
        return;
    }
    const QSignalBlocker ruhe(m_tanz);
    const int n = stand.tanzzahl(), wahl = m_tanzVonHand ? m_tanz->currentIndex() : stand.tanzVorschlag();
    if (m_tanz->count() != n) {
        m_tanz->clear();
        for (int i = 0; i < n; ++i)
            m_tanz->addItem(QString(), i);
    }
    for (int i = 0; i < n; ++i) {
        m_tanz->setItemText(i, stand.tanzeintrag(i));
        m_tanz->setItemData(i, stand.tanzname(i), Qt::UserRole + 1);
    }
    m_tanz->setCurrentIndex(std::clamp(wahl, 0, std::max(0, n - 1)));
}

// Je Wertungsrichter eine Zeile, hier und im Dialog „Digis einrichten“.
QList<Digizeile> DigiSeite::zeigeGeraete(const Digistand &stand)
{
    const auto &d = m_k.server->digi();
    const auto &ids = stand.wertungsrichter();
    m_liste->setRowCount(static_cast<int>(ids.size()));
    m_zugang->setRowCount(static_cast<int>(ids.size()));
    m_zugang->setColumnHidden(1, !m_pins->isChecked());
    if (m_liste->currentRow() < 0 && !ids.empty())
        m_liste->setCurrentCell(stand.vorauswahl(), 0);
    const QStringList leer = leereAkkus();
    m_akkuwarnung->setText(tr("⚠ Akku fast leer: %1. Bitte ans Ladegerät oder das Gerät tauschen.").arg(leer.join(QStringLiteral(", "))));
    m_akkuwarnung->setVisible(!leer.isEmpty());
    QList<Digizeile> zeilen;
    for (const int id : ids) {
        const Digizeile w = stand.zeile(id, [&](int wr, int tanz) { return d.bogen(m_id, stand.rundenIndex(), wr, tanz); });
        setzeZeile(static_cast<int>(zeilen.size()), w, m_pins->isChecked() ? d.pin(id) : QString());
        zeilen << w;
    }
    return zeilen;
}

void DigiSeite::setzeZeile(int z, const Digizeile &w, const QString &pin)
{
    const auto setze = [z](QTableWidget *tabelle, int sp, const QString &text) {
        auto *i = tabelle->item(z, sp);
        if (!i)
            tabelle->setItem(z, sp, i = new QTableWidgetItem);
        i->setText(text);
        return i;
    };
    const QColor neutral = palette().text().color();
    const auto tonfarbe = [&neutral](Digiton ton) { return QBrush(ton == Digiton::Gut ? farbe(Farbrolle::Erfolg) : ton == Digiton::Schlecht ? farbe(Farbrolle::Fehler) : neutral); };
    setze(m_liste, 0, w.name)->setData(Qt::UserRole, w.id);
    setze(m_zugang, 0, w.name);
    setze(m_zugang, 1, pin);
    setze(m_zugang, 2, w.verbindung)->setForeground(tonfarbe(w.verbindungston));
    setze(m_zugang, 3, w.akku)->setForeground(tonfarbe(w.akkuton));
    if (w.ausgefallen) {
        for (int sp = 1; sp < m_liste->columnCount(); ++sp)
            setze(m_liste, sp, QStringLiteral("–"))->setForeground(neutral);
        return;
    }
    setze(m_liste, 1, w.verbindung)->setForeground(tonfarbe(w.verbindungston));
    setze(m_liste, 2, w.kontakt);
    setze(m_liste, 3, w.akku)->setForeground(tonfarbe(w.akkuton));
    setze(m_liste, 4, w.taenze);
    setze(m_liste, 5, w.bogenstand);
}

void DigiSeite::zeigeUhr(const Digistand &stand)
{
    m_uhrZeile->setVisible(stand.absolut());
    if (!stand.absolut())
        return;
    const int ri = stand.rundenIndex(), tanz = stand.tanz();
    if (m_uhrFuer != std::pair{ri, tanz}) {
        m_uhrFuer = {ri, tanz};
        m_uhrDauer->setValue(ajsMusikdauer(*stand.runde(), tanz));
    }
    const auto rest = m_k.server->digi().uhrRest(m_id, ri, tanz);
    m_uhrKnopf->setText(rest ? tr("Stoppen") : tr("Starten"));
    m_uhrKnopf->setEnabled(rest || stand.frei());
    m_uhrDauer->setEnabled(!rest);
    m_uhrRest->setText(digiRestzeit(rest));
}

void DigiSeite::zeigeBogen(const Digistand &stand, const DigiBogen *bogen)
{
    const Digitabelle inhalt = bogen ? stand.tabelle(*bogen) : Digitabelle{};
    m_vorschau->setRowCount(static_cast<int>(inhalt.zellen.size()));
    m_vorschau->setColumnCount(inhalt.breite);
    if (!bogen)
        return;
    m_vorschau->setHorizontalHeaderLabels(inhalt.spalten);
    m_vorschau->setVerticalHeaderLabels(inhalt.paare);
    for (int z = 0; z < m_vorschau->rowCount(); ++z)
        for (int sp = 0; sp < m_vorschau->columnCount(); ++sp) {
            auto *feld = m_vorschau->item(z, sp);
            if (!feld) {
                feld = new QTableWidgetItem;
                feld->setTextAlignment(Qt::AlignCenter);
                m_vorschau->setItem(z, sp, feld);
            }
            feld->setText(inhalt.zellen[z][sp]);
        }
}

void DigiSeite::zeigeFreigabe(const Digistand &stand, int erfasst)
{
    const auto &d = m_k.server->digi();
    const bool pins = d.pinsFrei(m_id);
    m_frei->setVisible(stand.absolut());
    m_frei->setText(stand.freigabeknopf());
    m_pinFrei->setText(pins ? tr("PIN-Freigabe zurücknehmen") : tr("PINs freigeben"));
    const Turnierzustand zustand = turnierstand(*turnier()).zustand;
    m_pinFrei->setEnabled(m_k.server->port() && zustand != Turnierzustand::Abgeschlossen && zustand != Turnierzustand::Ausgefallen);
    const Digihinweis h = stand.hinweis(m_k.server->port() != 0, pins, erfasst, [&] { return d.freigabeHindernis(m_id, stand.rundenIndex(), -1); });
    m_frei->setEnabled(h.tanzFreizugeben);
    QString grund = h.text;
    if (const QString f = d.ablageFehler(); !f.isEmpty())
        grund += QStringLiteral("\n⚠ ") + f;
    m_hinweis->setText(kernText(grund));
    m_zugangStand->setText(m_hinweis->text());
}

void DigiSeite::pruefeAutomatischeWeiterleitung()
{
    if (!isVisible() || !m_autoWeiter->isChecked() || !m_k.server || !m_k.v)
        return;
    Turnier *t = turnier();
    if (!t || t->id != m_id || t->ablauf.schritt != Ablaufschritt::Wertung
        || t->ablauf.zustand != Ablaufzustand::Laeuft || t->ablauf.runde < 0
        || t->ablauf.runde >= static_cast<int>(t->runden.size()))
        return;
    Runde &r = t->runden[static_cast<std::size_t>(t->ablauf.runde)];
    if (r.eingabeart == Eingabeart::Kreuzsumme || !r.beendet.empty())
        return;
    const DigiRundenstand stand = m_k.server->digi().rundenstand(m_id, t->ablauf.runde);
    if (!stand.alleDa || !stand.befunde.isEmpty())
        return;
    // The core guard is the final safety boundary: no automatic transition is
    // made when any rule-/workflow-dependent condition still blocks Weiter.
    Ablaufkontext kontext;
    if (!weiterGesperrt(*m_k.v, *t, kontext).empty()) {
        m_k.server->digi().meldeAlleBoegenDa(m_id, t->ablauf.runde, false,
                                             tr("Ablauf ist noch gesperrt."));
        return;
    }
    r.beendet = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
    schrittWeiter(*t);
    m_k.server->digi().meldeAlleBoegenDa(m_id, t->ablauf.runde, true, {});
    if (m_k.geaendert)
        m_k.geaendert();
    emit weitergegangen();
}
}
