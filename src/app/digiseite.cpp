#include "digiseite.h"

#include "anzeigenamen.h"
#include "sprache.h"
#include "systemfarben.h"
#include "kern/rundenablauf.h"
#include "kern/ablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "server/webserver.h"
#include "server/qr/qrcode.h"
#include "druck/digilisten.h"
#include "druckoptionen.h"
#include "vorschau.h"
#include "systemmeldung.h"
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
#include <QPushButton>
#include <QTimer>
#include <QDateTime>
#include <QSettings>
#include <QSplitter>
#include <QFont>
#include <QHBoxLayout>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tz {
namespace {

QString artText(const QString &art)
{
    static const QHash<QString, QString> texte{
        {"anmeldung", QObject::tr("Anmeldung")},
        {"anmeldung_fehlgeschlagen", QObject::tr("Fehlversuch")},
        {"anmeldung_gesperrt", QObject::tr("Sperre")},
        {"anmeldung_abgewiesen", QObject::tr("Abgewiesen")},
        {"abmeldung", QObject::tr("Abmeldung")},
        {"verdraengt", QObject::tr("Gerät ersetzt")},
        {"pins_neu", QObject::tr("Neue PINs")},
        {"freigabe", QObject::tr("Freigabe")},
        {"freigabe_ersetzt", QObject::tr("Freigabe ersetzt")},
        {"sperre", QObject::tr("Sperre der Runde")},
        {"entwurf", QObject::tr("Entwurf")},
        {"absendung", QObject::tr("Absendung")},
        {"entsperrt", QObject::tr("Entsperrt")},
        {"korrektur", QObject::tr("Korrektur")},
        {"uebernahme", QObject::tr("Übernahme")},
        {"nachgeholt", QObject::tr("Nachgeholt")},
        {"bogen_verworfen", QObject::tr("Bogen verworfen")},
        {"ablage_angelegt", QObject::tr("Ablage angelegt")},
        {"ablage_geladen", QObject::tr("Ablage geladen")},
        {"ablage_umgezogen", QObject::tr("Ablage umgezogen")},
        {"ablage_defekt", QObject::tr("Ablage defekt")},
        {"protokoll_abgerissen", QObject::tr("Zeile abgerissen")},
    };
    return texte.value(art, art);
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
                                         art == "entsperrt" || art == "korrektur" || art == "nachgeholt"};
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
class LeitungsDialog : public QDialog {
    Q_DECLARE_TR_FUNCTIONS(tz::LeitungsDialog)
public:
    LeitungsDialog(Webserver &server, QWidget *eltern) : QDialog(eltern), m_server(server)
    {
        setObjectName(QStringLiteral("leitungsDialog"));
        setAttribute(Qt::WA_DeleteOnClose);
        setWindowTitle(tr("Tablet der Turnierleitung"));
        resize(720, 460);
        auto *l = new QVBoxLayout(this);
        auto *text = new QLabel(tr("Turnierleiter und Beisitzer sehen auf dem Tablet Auslosung, Wertungen und "
                                   "Ergebnisse vor der Siegerehrung. Tablet mit dem Turnier-WLAN verbinden, die "
                                   "Adresse öffnen und einmal diesen Code eingeben. Die Kopplung gilt bis zum "
                                   "nächsten Morgen (05:00) und nur für diese Veranstaltung."));
        text->setWordWrap(true);
        l->addWidget(text);
        m_adresse = new QLabel;
        m_adresse->setObjectName(QStringLiteral("leitungsAdresse"));
        m_adresse->setTextInteractionFlags(Qt::TextSelectableByMouse);
        l->addWidget(m_adresse);
        m_code = new QLabel;
        m_code->setObjectName(QStringLiteral("leitungsCode"));
        QFont f = m_code->font();
        f.setPointSize(f.pointSize() * 2 + 6);
        f.setBold(true);
        f.setLetterSpacing(QFont::AbsoluteSpacing, 6);
        m_code->setFont(f);
        m_code->setAlignment(Qt::AlignCenter);
        m_code->setTextInteractionFlags(Qt::TextSelectableByMouse);
        l->addWidget(m_code);
        m_liste = new QTableWidget(0, 5);
        m_liste->setObjectName(QStringLiteral("leitungsSitzungen"));
        m_liste->setHorizontalHeaderLabels({tr("Nr."), tr("Gerät"), tr("Adresse"), tr("Gekoppelt"), tr("Letzter Kontakt")});
        m_liste->verticalHeader()->hide();
        m_liste->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_liste->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_liste->horizontalHeader()->setStretchLastSection(true);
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

        auto &z = m_server.leitung();
        connect(einzeln, &QPushButton::clicked, this, [this, &z] {
            const int zeile = m_liste->currentRow();
            if (zeile >= 0 && m_liste->item(zeile, 0))
                z.widerrufe(m_liste->item(zeile, 0)->text());
        });
        connect(alle, &QPushButton::clicked, this, [this, &z] {
            if (Systemmeldung::question(this, windowTitle(), tr("Alle gekoppelten Tablets abmelden?")) == QMessageBox::Yes)
                z.widerrufeAlle();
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
    void fuelle()
    {
        auto &z = m_server.leitung();
        m_code->setText(z.code());
        const QStringList adressen = digiAdressen(m_server.port());
        QString basis = adressen.isEmpty() ? QStringLiteral("http://localhost:%1/digi").arg(m_server.port()) : adressen.first();
        basis.replace(QStringLiteral("/digi"), QStringLiteral("/tablet"));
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
    QLabel *m_adresse, *m_code;
    QTableWidget *m_liste;
};

} // namespace

void zeigeTabletDialog(Webserver &server, QWidget *eltern)
{
    (new LeitungsDialog(server, eltern))->open();
}

DigiSeite::DigiSeite(Kontext &k, int id) : Seite(k), m_id(id)
{
    auto *l = new QVBoxLayout(this);
    m_titel = ueberschrift(tr("Digitale Wertung"));
    l->addWidget(m_titel);
    auto *oben = new QHBoxLayout;
    m_qr = new QLabel;
    oben->addWidget(m_qr);
    auto *info = new QVBoxLayout;
    info->addWidget(new QLabel(tr("Geräte mit dem Turnier-WLAN verbinden, QR-Code scannen und mit PIN anmelden.")));
    m_adresse = new QComboBox;
    info->addWidget(m_adresse);
    m_pins = new QCheckBox(tr("PINs anzeigen"));
    info->addWidget(m_pins);
    m_autoWeiter = new QCheckBox(tr("Nach vollständiger Digi-Abgabe automatisch zur Auswertung weitergehen"));
    m_autoWeiter->setChecked(QSettings().value(QStringLiteral("digi/automatischZurAuswertung"), false).toBool());
    m_autoWeiter->setToolTip(tr("Nur wenn alle erwarteten Bögen übernommen sind, keine Korrektur offen ist und der Ablauf keine Sperre meldet."));
    info->addWidget(m_autoWeiter);
    m_hinweis = new QLabel;
    m_hinweis->setWordWrap(true);
    info->addWidget(m_hinweis);
    auto *aktionen = new QHBoxLayout;
    m_frei = new QPushButton(tr("Runde freigeben"));
    m_sperren = new QPushButton(tr("Runde sperren"));
    aktionen->addWidget(m_frei);
    aktionen->addWidget(m_sperren);
    aktionen->addStretch();
    auto *tablet = new QPushButton(tr("Tablet der Turnierleitung …"));
    aktionen->addWidget(tablet);
    connect(tablet, &QPushButton::clicked, this, [this] {
        if (m_k.server)
            zeigeTabletDialog(*m_k.server, this);
    });
    info->addLayout(aktionen);
    oben->addLayout(info, 1);
    l->addLayout(oben);
    m_liste = new QTableWidget(0, 7);
    m_liste->setHorizontalHeaderLabels({tr("Wertungsrichter"), tr("PIN"), tr("Verbindung"), tr("Kontakt"),
                                       tr("Akku"), tr("Tänze"), tr("Bogen")});
    m_liste->verticalHeader()->hide();
    m_liste->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_liste->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_liste->setSelectionMode(QAbstractItemView::SingleSelection);
    m_liste->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_liste->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    auto *teilung = new QSplitter(Qt::Horizontal);
    teilung->addWidget(m_liste);
    auto *rechts = new QWidget;
    auto *bogen = new QVBoxLayout(rechts);
    bogen->setContentsMargins(6, 0, 0, 0);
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
    teilung->addWidget(rechts);
    teilung->setSizes({620, 420});
    teilung->setChildrenCollapsible(false);
    l->addWidget(teilung, 1);
    auto *unten = new QHBoxLayout;
    m_korrektur = new QPushButton(tr("Ausgewählten Bogen korrigieren …"));
    unten->addWidget(m_korrektur);
    auto *pinListe = new QPushButton(tr("WR-PIN-Liste drucken …"));
    auto *protokoll = new QPushButton(tr("Protokoll …"));
    unten->addWidget(pinListe);
    unten->addWidget(protokoll);
    unten->addStretch();
    auto *zurueck = new QPushButton(tr("Zur Wertung im Ablauf"));
    unten->addWidget(zurueck);
    l->addLayout(unten);
    connect(zurueck, &QPushButton::clicked, this, &DigiSeite::zumAblauf);
    connect(pinListe, &QPushButton::clicked, this, [this] {
        // Persönlicher QR-Code je Wertungsrichter: Adresse mit Einmal-Token.
        auto &d = m_k.server->digi();
        d.setzeVeranstaltung(*m_k.v);
        const QString basis = m_adresse->currentText().isEmpty()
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
        zeigeVorschau({wrPinListe(*m_k.v, liste, basis, druckSprache())}, this);
    });
    connect(protokoll, &QPushButton::clicked, this, [this] {
        const Turnier *t = turnier();
        (new DigiProtokollDialog(m_k, m_id, t ? t->ablauf.runde : -1, this))->show();
    });
    connect(m_adresse, &QComboBox::currentTextChanged, this, [this](const QString &url) {
        QPixmap bild;
        if (!url.isEmpty())
            bild.loadFromData(qr::alsPng(qr::erzeuge(url.toUtf8()), 5));
        m_qr->setPixmap(bild);
    });
    m_takt = new QTimer(this);
    connect(m_takt, &QTimer::timeout, this, &DigiSeite::aktualisiere);
    connect(m_pins, &QCheckBox::toggled, this, &DigiSeite::aktualisiere);
    connect(m_autoWeiter, &QCheckBox::toggled, this, [](bool an) {
        QSettings().setValue(QStringLiteral("digi/automatischZurAuswertung"), an);
    });
    connect(m_liste, &QTableWidget::currentCellChanged, this, &DigiSeite::aktualisiere);
    connect(&k.server->digi(), &DigiDienst::entwurfGeaendert, this, [this](int id, int, int) {
        if (isVisible() && id == m_id)
            aktualisiere();
    }, Qt::QueuedConnection);
    connect(&k.server->digi(), &DigiDienst::statusGeaendert, this, [this] {
        if (isVisible())
            aktualisiere();
        pruefeAutomatischeWeiterleitung();
    }, Qt::QueuedConnection);
    connect(&k.server->digi(), &DigiDienst::bogenAbgesendet, this,
            [this](int id, int ri, int, int) {
                if (id == m_id && ri == (turnier() ? turnier()->ablauf.runde : -1))
                    QTimer::singleShot(0, this, &DigiSeite::pruefeAutomatischeWeiterleitung);
            }, Qt::QueuedConnection);
    connect(m_frei, &QPushButton::clicked, this, [this] {
        aktualisiere();
        if (!m_frei->isEnabled())
            return;
        auto &d = m_k.server->digi();
        d.setzeVeranstaltung(*m_k.v);
        QString fehler;
        if (d.gibFrei(m_id, turnier()->ablauf.runde, &fehler).isEmpty())
            Systemmeldung::information(this, tr("Freigabe"), kernText(fehler));
        aktualisiere();
    });
    connect(m_sperren, &QPushButton::clicked, this, [this] {
        if (auto *t = turnier(); t && t->id == m_id)
            m_k.server->digi().sperre(m_id, t->ablauf.runde);
        aktualisiere();
    });
    connect(m_korrektur, &QPushButton::clicked, this, [this] {
        const auto *i = m_liste->item(m_liste->currentRow(), 0);
        const auto *t = turnier();
        if (!i || !t || t->id != m_id)
            return;
        const int wr = i->data(Qt::UserRole).toInt(), ri = t->ablauf.runde;
        // Wer und warum: beides steht im Protokoll, die Begründung ist Pflicht.
        QDialog frage(this);
        frage.setWindowTitle(tr("Korrektur"));
        auto *form = new QFormLayout(&frage);
        auto *text = new QLabel(tr("Bogen von %1 wieder öffnen? Die bisherige Wertung wird aus der Auswertung "
                                   "entfernt, bis das Gerät erneut absendet.").arg(i->text()));
        text->setWordWrap(true);
        form->addRow(text);
        auto *wer = new QLineEdit(qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME")));
        auto *grund = new QPlainTextEdit;
        grund->setPlaceholderText(tr("Pflichtfeld, steht im Protokoll der digitalen Wertung"));
        form->addRow(tr("Name am Turnierrechner:"), wer);
        form->addRow(tr("Begründung:"), grund);
        auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        knoepfe->button(QDialogButtonBox::Ok)->setText(tr("Zur Korrektur öffnen"));
        knoepfe->button(QDialogButtonBox::Ok)->setEnabled(false);
        connect(grund, &QPlainTextEdit::textChanged, &frage, [grund, knoepfe] {
            knoepfe->button(QDialogButtonBox::Ok)->setEnabled(!grund->toPlainText().trimmed().isEmpty());
        });
        connect(knoepfe, &QDialogButtonBox::accepted, &frage, &QDialog::accept);
        connect(knoepfe, &QDialogButtonBox::rejected, &frage, &QDialog::reject);
        form->addRow(knoepfe);
        if (frage.exec() == QDialog::Accepted
            && !m_k.server->digi().entsperreBogen(m_id, ri, wr, grund->toPlainText(), wer->text()))
            Systemmeldung::information(this, tr("Korrektur"), tr("Runde oder Bogen wurde inzwischen geändert."));
        aktualisiere();
    });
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

void DigiSeite::hideEvent(QHideEvent *e)
{
    m_takt->stop();
    m_pins->setChecked(false);
    Seite::hideEvent(e);
}

void DigiSeite::aktualisiere()
{
    const Turnier *t = turnier();
    m_frei->setEnabled(false);
    m_sperren->setEnabled(false);
    m_korrektur->setEnabled(false);
    if (!t || t->id != m_id)
        return;
    const int ri = t->ablauf.runde;
    const auto *r = ri >= 0 && ri < static_cast<int>(t->runden.size()) ? &t->runden[ri] : nullptr;
    auto &d = m_k.server->digi();
    const auto status = d.status();
    QJsonObject aktiv;
    for (const auto &eintrag : status["freigaben"].toArray()) {
        const auto o = eintrag.toObject();
        if (o["turnierId"].toInt() == m_id && o["runde"].toInt() == ri)
            aktiv = o;
    }
    const bool frei = aktiv["passt"].toBool();
    const bool bereit = r && t->ablauf.schritt == Ablaufschritt::Wertung && turnierstand(*t).zustand == Turnierzustand::Laeuft;
    m_titel->setText(r ? tr("Digitale Wertung · %1").arg(anzeigeRunde(*t, ri)) : tr("Digitale Wertung"));
    const auto &ids = r ? effektiveWertungsrichter(*t, *r) : t->wertungsrichterIds;
    const auto daten = (frei ? aktiv : status)["wertungsrichter"].toArray();
    const QSignalBlocker block(m_liste);
    m_liste->setRowCount(static_cast<int>(ids.size()));
    m_liste->setColumnHidden(1, !m_pins->isChecked());
    if (m_liste->currentRow() < 0 && !ids.empty()) {
        int auswahl = 0;
        for (const auto &eintrag : daten) {
            const auto w = eintrag.toObject();
            const auto it = std::ranges::find(ids, w["id"].toInt());
            if (w["verbunden"].toBool() && it != ids.end()) {
                auswahl = static_cast<int>(it - ids.begin());
                break;
            }
        }
        m_liste->setCurrentCell(auswahl, 0);
    }
    const auto taenze = r ? effektiveTaenze(*t, *r) : std::vector<std::string>{};
    const DigiBogen *auswahl = nullptr;
    QString beschriftung;
    int anzahl = 0;
    for (int z = 0; z < m_liste->rowCount(); ++z) {
        const int id = ids[z];
        QJsonObject w;
        for (const auto &x : daten)
            if (x.toObject()["id"].toInt() == id)
                w = x.toObject();
        auto feld = [&](int sp, const QString &text) {
            auto *i = m_liste->item(z, sp);
            if (!i)
                m_liste->setItem(z, sp, i = new QTableWidgetItem);
            i->setText(text);
            return i;
        };
        feld(0, w["kennung"].toString() + "  " + w["name"].toString())->setData(Qt::UserRole, id);
        feld(1, m_pins->isChecked() ? d.pin(id) : QString());
        const bool online = w["verbunden"].toBool();
        feld(2, online ? tr("● Verbunden") : w["angemeldet"].toBool() ? tr("● Getrennt") : tr("Nicht angemeldet"))
            ->setForeground(online ? farbe(Farbrolle::Erfolg) : w["angemeldet"].toBool() ? farbe(Farbrolle::Fehler) : palette().text().color());
        feld(3, w["angemeldet"].toBool() ? tr("vor %1 s").arg(w["sekundenSeitKontakt"].toInt()) : tr("–"));
        feld(4, w["akku"].isDouble() ? tr("%1 %").arg(w["akku"].toInt()) : tr("–"));
        feld(5, frei ? tr("%1 / %2").arg(w["fertig"].toInt()).arg(w["taenze"].toInt()) : tr("–"));
        const bool fertig = r && std::ranges::count(r->erfassteZettel, id);
        anzahl += fertig;
        const auto *b = d.bogen(m_id, ri, id);
        if (!r || (b && (b->startnummern != r->startnummern || b->taenze != taenze)))
            b = nullptr;
        feld(6, fertig ? (w["warnungBestaetigt"].toBool() ? tr("Abweichung bestätigt") : tr("Erfasst"))
                       : b && !b->abgesendet ? tr("Entwurf") : tr("Offen"));
        if (z == m_liste->currentRow()) {
            auswahl = b;
            beschriftung = m_liste->item(z, 0)->text();
        }
        if (z == m_liste->currentRow() && bereit && w["abgesendet"].toBool())
            m_korrektur->setEnabled(true);
    }
    if (auswahl) {
        const auto zeit = QDateTime::fromMSecsSinceEpoch(auswahl->zeitpunkt).toString("HH:mm:ss");
        beschriftung += "\n" + (auswahl->abgesendet ? tr("Digi-Abgabe · %1") : tr("Entwurf am Rechner · %1")).arg(zeit);
    } else {
        beschriftung += tr("\nNoch keine Digi-Eingabe");
    }
    m_stand->setText(beschriftung);
    m_vorschau->setRowCount(auswahl ? static_cast<int>(auswahl->startnummern.size()) : 0);
    m_vorschau->setColumnCount(auswahl ? static_cast<int>(taenze.size()) : 0);
    if (auswahl) {
        QStringList spalten, nummern;
        for (const auto &tanz : taenze)
            spalten << QString::fromStdString(tanz);
        for (int nr : auswahl->startnummern)
            nummern << QString::number(nr);
        m_vorschau->setHorizontalHeaderLabels(spalten);
        m_vorschau->setVerticalHeaderLabels(nummern);
        for (int z = 0; z < m_vorschau->rowCount(); ++z)
            for (int sp = 0; sp < m_vorschau->columnCount(); ++sp) {
                auto *feld = m_vorschau->item(z, sp);
                if (!feld) {
                    feld = new QTableWidgetItem;
                    feld->setTextAlignment(Qt::AlignCenter);
                    m_vorschau->setItem(z, sp, feld);
                }
                const int wert = auswahl->werte[sp][z];
                feld->setText(!wert ? QString() : istPlatzierungsrunde(*r) ? QString::number(wert) : tr("×"));
            }
    }
    m_sperren->setEnabled(!aktiv.isEmpty());
    QString grund;
    if (!m_k.server->port())
        grund = tr("Webserver nicht gestartet.");
    else if (turnierstand(*t).zustand == Turnierzustand::Abgeschlossen)
        grund = tr("Turnier abgeschlossen. Keine Freigabe möglich.");
    else if (turnierstand(*t).zustand == Turnierzustand::Ausgefallen)
        grund = tr("Turnier ausgefallen. Keine Freigabe möglich.");
    else if (!bereit)
        grund = tr("Im Ablauf bis „Wertungen erfassen“ weitergehen, um die Runde freizugeben.");
    else if (r->eingabeart == Eingabeart::Kreuzsumme)
        grund = tr("Für Digis in der Rundenermittlung Einzelkreuze auswählen.");
    else {
        m_frei->setEnabled(!frei);
        grund = frei ? tr("Freigegeben") : aktiv.isEmpty() ? tr("Gesperrt") : tr("Runde geändert – erneut freigeben");
        grund += tr(" · %1 von %2 Bögen erfasst").arg(anzahl).arg(ids.size());
    }
    if (const QString f = d.ablageFehler(); !f.isEmpty())
        grund += QStringLiteral("\n⚠ ") + f;
    m_hinweis->setText(kernText(grund));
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
    aktualisiere();
}
}
