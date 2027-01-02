#include "ausgaben.h"

#include "exportdialoge.h"
#include "feedausgabe.h"
#include "feeddialog.h"
#include "heatdrawausgabe.h"
#include "heatdrawdialog.h"
#include "liveexport.h"
#include "onlinedialog.h"
#include "seiten.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "tvliveexport.h"
#include "webstand.h"

#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QDate>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QStatusBar>
#include <QToolButton>
#include <QUrl>

#include <utility>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

Ausgaben::Ausgaben(const Fensterzugang &fenster, std::function<QString()> pfad)
    : QObject(fenster.fenster), m_f(fenster), m_pfad(std::move(pfad)), m_liveExport(new LiveExport(m_f.v, m_f.fenster)), m_tvExport(new TvLiveExport(m_f.v, m_f.fenster)),
      m_feed(new FeedAusgabe(m_f.v, FeedZugang::Oeffentlich, m_f.fenster)), m_feedRegie(new FeedAusgabe(m_f.v, FeedZugang::Regie, m_f.fenster)),
      m_online(new OnlineSender(m_f.v, m_f.fenster)), m_heatdraw(new HeatdrawAusgabe(m_f.v, m_f.fenster))
{
    const auto melde = [this](const QString &text, bool fehler) { m_f.melde(text, fehler ? 20000 : 6000); };
    const auto amHauptrechner = [nurAnsicht = m_f.nurAnsicht] { return !nurAnsicht(); };
    connect(m_liveExport, &LiveExport::meldung, this, melde);
    connect(m_liveExport, &LiveExport::zustandGeaendert, this, &Ausgaben::zeigeWebStand);
    connect(m_tvExport, &TvLiveExport::meldung, this, melde);
    for (FeedAusgabe *f : {m_feed, m_feedRegie}) {
        connect(f, &FeedAusgabe::meldung, this, melde);
        f->sender().setzeErlaubnis(amHauptrechner);
    }
    m_online->setzeErlaubnis(amHauptrechner);
    m_heatdraw->setzeErlaubnis(amHauptrechner);
    connect(m_heatdraw, &HeatdrawAusgabe::geaendert, this, [this] { m_f.kontext.geaendert(); });
    connect(m_heatdraw, &HeatdrawAusgabe::vorgabeGreift, this, [this] {
        m_f.melde(Texte::tr("HeatDraw: Diese Veranstaltung wird jetzt live für die Tänzer gesendet. Abwählen unter „Datei → HeatDraw …“."), 20000);
    });
}

void Ausgaben::standGeaendert(bool geladen)
{
    if (!m_f.nurAnsicht()) {
        const auto folge = [&](auto *ausgabe) {
            ausgabe->setzeDatei(m_pfad());
            // Bloßes Öffnen ist keine Änderung: Wer eine alte oder kopierte Datei nur
            // ansieht, soll damit nicht die Seiten im Netz ersetzen.
            if (!geladen)
                ausgabe->aenderung();
        };
        folge(m_liveExport);
        folge(m_tvExport);
        folge(m_feed);
        folge(m_feedRegie);
    }
    zeigeWebStand();
    m_online->aenderung();
    m_heatdraw->setzeDatei(m_pfad());
    geladen ? m_heatdraw->aenderung() : m_heatdraw->bearbeitet();
}

void Ausgaben::neueVeranstaltung()
{
    m_online->setzeZugang(ladeOnlineZugang(m_f.v));
    for (FeedAusgabe *f : {m_feed, m_feedRegie}) {
        f->setzeDatei(m_pfad());
        f->neueVeranstaltung(m_f.nurAnsicht());
    }
    m_heatdraw->setzeDatei(m_pfad());
    m_heatdraw->aenderung();
    zeigeHeatdrawStand();
}

void Ausgaben::rundeAbgeschlossen(int turnierId)
{
    m_liveExport->ausloesen(turnierId);
    ausloesen();
}

void Ausgaben::ausloesen()
{
    m_tvExport->ausloesen();
    m_feed->ausloesen();
    m_feedRegie->ausloesen();
}

// Nach einer Änderung an Veröffentlichtem; liefert den Hinweis, wenn die Webseiten nicht von selbst folgen.
QString Ausgaben::veroeffentlicheSofort()
{
    ausloesen();
    const auto e = ladeExportEinstellungen(m_f.v);
    if (!e || e->ordner.trimmed().isEmpty())
        return {}; // noch nie exportiert
    if (e->live && !m_liveExport->andereDatei() && m_liveExport->aktualisiere())
        return {};
    return Texte::tr("Der automatische Webseiten-Export ist aus. Schon veröffentlichte Webseiten ändern sich erst, wenn Sie sie "
              "unter „Ergebnisse als Webseiten exportieren“ neu exportieren.");
}

// Vor dem Verlassen der Veranstaltung; false, wenn sie geöffnet bleiben soll.
bool Ausgaben::schliesseAb()
{
    // Webseiten zu Ende bringen, solange die Veranstaltung noch geladen ist.
    while (!m_f.nurAnsicht() && m_liveExport->schliesseAb(m_f.fenster)) {
        QMessageBox box(QMessageBox::Warning, Texte::tr("Webseiten nicht aktuell"),
                        Texte::tr("Das letzte Hochladen ist gescheitert; im Netz steht noch der alte Stand. Von selbst holt das Programm "
                           "das erst nach, wenn diese Veranstaltung wieder geöffnet ist und sich etwas ändert."),
                        QMessageBox::NoButton, m_f.fenster);
        QPushButton *nochmal = box.addButton(Texte::tr("Erneut versuchen"), QMessageBox::AcceptRole);
        QPushButton *schliessen = box.addButton(Texte::tr("Trotzdem schließen"), QMessageBox::DestructiveRole);
        QPushButton *abbrechen = box.addButton(Texte::tr("Abbrechen"), QMessageBox::RejectRole);
        box.setDefaultButton(nochmal);
        box.setEscapeButton(abbrechen);
        Systemmeldung::zeige(box, Texte::tr("Webseiten nicht aktuell"));
        if (box.clickedButton() == schliessen)
            break;
        if (box.clickedButton() != nochmal) {
            m_liveExport->aenderung(); // bleibt geöffnet: bald wieder versuchen
            return false;
        }
        m_liveExport->aktualisiere();
    }
    m_tvExport->schliesseAb();
    m_feed->schliesseAb();
    m_feedRegie->schliesseAb();
    m_heatdraw->schliesseAb();
    return true;
}

bool Ausgaben::schliesseFeedsAb()
{
    m_heatdraw->schliesseAb();
    bool warAn = false;
    for (FeedAusgabe *f : {m_feed, m_feedRegie}) {
        f->schliesseAb();
        const FeedEinstellung e = ladeFeedEinstellung(m_f.v, f == m_feed ? FeedZugang::Oeffentlich : FeedZugang::Regie);
        warAn |= e.an || e.senden;
    }
    return warAn;
}

void Ausgaben::zeigeOnlineDialog() { OnlineDialog(m_f.v, *m_online, m_f.fenster).exec(); }

void Ausgaben::baueOnlinestatus(QStatusBar *zeile)
{
    m_onlineStatus = new QLabel;
    m_onlineStatus->setObjectName(QStringLiteral("onlinestatus"));
    zeile->addPermanentWidget(m_onlineStatus);
    connect(m_online, &OnlineSender::standGeaendert, this, &Ausgaben::zeigeOnlineStand);
    zeigeOnlineStand();
    m_heatdrawStatus = new QLabel;
    m_heatdrawStatus->setObjectName(QStringLiteral("heatdrawstatus"));
    zeile->addPermanentWidget(m_heatdrawStatus);
    connect(m_heatdraw, &HeatdrawAusgabe::standGeaendert, this, &Ausgaben::zeigeHeatdrawStand);
    zeigeHeatdrawStand();
}

void Ausgaben::zeigeHeatdrawStand()
{
    using Stand = HeatdrawSender::Stand;
    const HeatdrawSender &s = m_heatdraw->sender();
    const bool woanders = m_heatdraw->schalter() == HeatdrawAusgabe::Schalter::AndereStelle, fehler = s.stand() == Stand::Fehler;
    m_heatdrawStatus->setVisible((s.stand() != Stand::Aus || woanders) && !m_f.nurAnsicht());
    setzeTextrolle(m_heatdrawStatus, fehler || woanders ? Farbrolle::Fehler : Farbrolle::Keine, fehler || woanders);
    m_heatdrawStatus->setText(woanders                          ? Texte::tr("HeatDraw: nicht von hier")
                              : fehler                          ? Texte::tr("HeatDraw: Fehler!")
                              : s.stand() == Stand::Aktuell     ? Texte::tr("HeatDraw: %1").arg(s.zuletzt().toString(QStringLiteral("HH:mm")))
                              : s.stand() == Stand::Uebertraegt ? Texte::tr("HeatDraw: sendet")
                                                                : Texte::tr("HeatDraw: wartet"));
    if (m_heatdraw->wahl().test && !woanders)
        m_heatdrawStatus->setText(Texte::tr("%1 (Test)").arg(m_heatdrawStatus->text()));
    m_heatdrawStatus->setToolTip(woanders ? Texte::tr("Eingeschaltet wurde an einem anderen Rechner oder in einer anderen Datei. Soll ab jetzt von hier "
                                                      "gesendet werden: „Datei → HeatDraw …“ und einschalten.")
                                          : s.text());
}

// Statuszeile: nur, wenn die Übertragung eingeschaltet ist. Fehler halten nichts an.
void Ausgaben::zeigeOnlineStand()
{
    using Stand = OnlineSender::Stand;
    const Stand s = m_online->stand();
    m_onlineStatus->setVisible(s != Stand::Aus && !m_f.nurAnsicht());
    setzeTextrolle(m_onlineStatus, s == Stand::Fehler ? Farbrolle::Fehler : Farbrolle::Keine, s == Stand::Fehler);
    m_onlineStatus->setText(s == Stand::Fehler        ? Texte::tr("Online-Tool: Fehler!")
                            : s == Stand::Aktuell     ? Texte::tr("Online-Tool: %1").arg(m_online->zuletzt().toString(QStringLiteral("HH:mm")))
                            : s == Stand::Uebertraegt ? Texte::tr("Online-Tool: überträgt")
                                                      : Texte::tr("Online-Tool: wartet"));
    m_onlineStatus->setToolTip(m_online->text());
}

void Ausgaben::baueWebstatus(QStatusBar *zeile)
{
    m_webStatus = new QToolButton;
    m_webStatus->setObjectName(QStringLiteral("webstatus"));
    m_webStatus->setAutoRaise(true);
    m_webStatus->setPopupMode(QToolButton::InstantPopup);
    m_webStatus->hide();
    auto *webMenue = new QMenu(m_webStatus);
    webMenue->addAction(Texte::tr("Jetzt aktualisieren"), this, &Ausgaben::aktualisiereWebseiten);
    QAction *ansehen = webMenue->addAction(Texte::tr("Im Internet ansehen"), this, [this] {
        if (const auto e = ladeExportEinstellungen(m_f.v))
            QDesktopServices::openUrl(QUrl(uploadWebadresse(e->upload, QString::fromStdString(m_f.v.titel))));
    });
    QAction *kopieren = webMenue->addAction(Texte::tr("Link kopieren"), this, [this] {
        if (const auto e = ladeExportEinstellungen(m_f.v))
            QApplication::clipboard()->setText(uploadWebadresse(e->upload, QString::fromStdString(m_f.v.titel)));
    });
    webMenue->addAction(Texte::tr("Einstellungen …"), this, [this] { oeffneHtmlExport(-1); });
    connect(webMenue, &QMenu::aboutToShow, this, [this, ansehen, kopieren] {
        const auto e = ladeExportEinstellungen(m_f.v);
        const bool adresse =
            e && e->hochladen && !uploadWebadresse(e->upload, QString::fromStdString(m_f.v.titel)).isEmpty();
        ansehen->setEnabled(adresse);
        kopieren->setEnabled(adresse);
    });
    m_webStatus->setMenu(webMenue);
    zeile->addPermanentWidget(m_webStatus);
}

void Ausgaben::zeigeWebStand()
{
    if (!m_webStatus)
        return;
    const auto e = m_f.zeigtAuswahl() || m_f.nurAnsicht() ? std::nullopt : ladeExportEinstellungen(m_f.v);
    const Exportstand stand = letzterExport(m_f.v);
    const auto a = e ? webanzeige({.live = e->live,
                                   .hochladen = e->hochladen,
                                   .laeuft = m_liveExport->laeuft(),
                                   .andereDatei = m_liveExport->andereDatei(),
                                   .bisherigeDatei = m_liveExport->bisherigeDatei(),
                                   .ok = stand.ok,
                                   .zuletztOk = stand.zuletztOk,
                                   .imNetz = stand.imNetz,
                                   .ergebnis = stand.text},
                                  QDate::currentDate())
                     : std::nullopt;
    if (!a) {
        m_webStatus->hide();
        return;
    }
    m_webStatus->setText(a->text);
    m_webStatus->setToolTip(a->hinweis);
    setzeTextrolle(m_webStatus, a->fehler ? Farbrolle::Fehler : Farbrolle::Keine, a->fehler);
    m_webStatus->show();
}

void Ausgaben::aktualisiereWebseiten()
{
    if (m_liveExport->andereDatei()) {
        if (!Systemmeldung::bestaetige(m_f.fenster, Texte::tr("Andere Datei"),
                                       Texte::tr("Bisher kamen die Webseiten aus einer anderen Datei:\n%1\n\nGeöffnet ist:\n%2\n\n"
                                          "Die Seiten durch den Stand der geöffneten Datei ersetzen und künftig aus ihr "
                                          "aktualisieren?")
                                           .arg(QDir::toNativeSeparators(m_liveExport->bisherigeDatei()), QDir::toNativeSeparators(m_pfad())),
                                       Texte::tr("Seiten ersetzen")))
            return;
        m_liveExport->uebernimmDatei();
    }
    m_liveExport->aktualisiere();
}

void Ausgaben::oeffneHtmlExport(int turnier)
{
    // Kein gleichzeitiges Schreiben in denselben Ordner: weitere Auslöser bis zum
    // Schließen des Dialogs vormerken, laufenden Export (ggf. Hochladen) bedienbar abwarten.
    m_liveExport->pausiere(true);
    m_liveExport->warteBedienbar(m_f.fenster);
    zeigeHtmlExport(m_f.v, turnier, QApplication::activeWindow() ? QApplication::activeWindow() : m_f.fenster);
    if (const auto e = ladeExportEinstellungen(m_f.v); !e || !e->live)
        m_liveExport->verwirf();
    m_liveExport->pausiere(false);
    m_liveExport->aktualisiere(true); // eben eingeschaltet oder Einstellungen geändert
    zeigeWebStand();
}

void Ausgaben::legeTvExportOrdnerFest()
{
    if (m_f.v.kennung.empty()) {
        m_f.melde(Texte::tr("Bitte die Veranstaltung zuerst speichern."), 6000);
        return;
    }
    const QString o = QFileDialog::getExistingDirectory(m_f.fenster, Texte::tr("Ordner für den TV-Grafik-Export"),
                                                        tvExportOrdner(m_f.v));
    if (o.isEmpty())
        return;
    speichereTvExportOrdner(m_f.v, o, m_pfad());
    m_tvExport->ausloesen();
    m_f.melde(Texte::tr("TV-Grafik-Export-Ordner gesetzt: %1").arg(QDir::toNativeSeparators(o)), 6000);
}

void Ausgaben::zeigeErgebnisdaten()
{
    if (m_f.v.kennung.empty()) {
        m_f.melde(Texte::tr("Bitte die Veranstaltung zuerst speichern."), 6000);
        return;
    }
    FeedDialog dlg(m_f.v, m_pfad(), *m_feed, *m_feedRegie, m_f.fenster);
    dlg.exec();
}

void Ausgaben::zeigeHeatdraw()
{
    if (m_f.v.kennung.empty())
        m_f.melde(Texte::tr("Bitte die Veranstaltung zuerst speichern."), 6000);
    else
        HeatdrawDialog(*m_heatdraw, m_f.fenster).exec();
}

} // namespace tz
