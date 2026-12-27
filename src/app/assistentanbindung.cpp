#include "assistentanbindung.h"

#include "assistent/ort.h"
#include "assistentdialog.h"
#include "assistentschutz.h"
#include "diagnose/flugschreiber.h"
#include "diagnoseanbindung.h"
#include "hauptfenster.h"
#include "netzbetrieb.h"
#include "netzdialoge.h"
#include "seiten.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "videoausgabe.h"

#include <QAction>
#include <QDateTime>
#include <QMenu>
#include <QPushButton>
#include <QScopeGuard>
#include <QStatusBar>
#include <QTimer>

#include <algorithm>

namespace tz {

AssistentAnbindung::AssistentAnbindung(Hauptfenster *fenster)
    : QObject(fenster), m_fenster(fenster), m_werkzeuge(
                                                [this] {
                                                    Assistentwerkzeuge::Umgebung u;
                                                    u.veranstaltung = veranstaltungOffen() ? &m_fenster->veranstaltung() : nullptr;
                                                    u.nurAnsicht = nurAnsicht();
                                                    u.sendetGerade = m_fenster->video() && m_fenster->video()->ausgabeAktiv();
                                                    u.lage = lage();
                                                    return u;
                                                },
                                                m_speicher),
      m_zugang(this)
{
    m_status = new QPushButton;
    m_status->setObjectName(QStringLiteral("assistentstatus"));
    m_status->setFlat(true);
    m_status->hide();
    fenster->statusBar()->addPermanentWidget(m_status);
    connect(m_status, &QPushButton::clicked, this, [this] {
        QMenu m;
        const int offen = vorschlaege().offene();
        QAction *a = m.addAction(offen ? tr("Vorschläge ansehen (%1) …").arg(offen) : tr("Vorschläge ansehen …"), this, [this] { zeigeVorschlaege(); });
        a->setEnabled(!vorschlaege().leer());
        QAction *t = m.addAction(tr("Verbindung trennen"), this, [this] { m_zugang.trenneAlle(); });
        t->setEnabled(!m_zugang.verbundene().isEmpty());
        m.addSeparator();
        m.addAction(tr("Einstellungen …"), this, &AssistentAnbindung::zeigeEinrichtung);
        m.exec(m_status->mapToGlobal(QPoint(0, -m.sizeHint().height())));
    });

    m_zugang.werkzeuge = [this] { return m_werkzeuge.liste(m_rechte); };
    m_zugang.rufe = [this](const QString &name, const QJsonObject &eingabe, const assistent::Zugang::Antworte &antworte) {
        const auto tu = [this, name, eingabe, antworte] {
            gleicheAb();
            const Assistentwerkzeuge::Ergebnis e = m_werkzeuge.rufe(m_rechte, name, eingabe);
            if (e.messen) {
                // Danach noch einmal durch dieselbe Prüfung: Der Anwender kann das Recht inzwischen entzogen haben.
                m_fenster->diagnose()->messeVerbindungOhneNamen([ich = QPointer(this), name, eingabe, antworte](const QList<Befund> &b) {
                    if (!ich)
                        return;
                    const Assistentwerkzeuge::Ergebnis x = ich->m_werkzeuge.rufe(ich->m_rechte, name, eingabe, &b);
                    Flugschreiber::vermerke(QStringLiteral("Assistent: %1").arg(name));
                    antworte({x.ergebnis, x.unbekannt});
                });
                return;
            }
            // Nur der Name: Was der Assistent schreibt, gehört nicht in den Bericht.
            Flugschreiber::vermerke(QStringLiteral("Assistent: %1%2").arg(e.unbekannt ? QStringLiteral("unbekanntes Werkzeug") : name,
                                                                         e.ergebnis["isError"].toBool() ? QStringLiteral(" abgelehnt") : QString()));
            if (!e.geaendert.isEmpty())
                meldeAenderung(e.geaendert);
            antworte({e.ergebnis, e.unbekannt});
        };
        const bool sendet = m_fenster->video() && m_fenster->video()->ausgabeAktiv();
        if (!sendet || !Assistentwerkzeuge::zeichnet(name))
            return tu();
        const qint64 jetzt = QDateTime::currentMSecsSinceEpoch();
        const qint64 wann = std::max(jetzt, m_naechstesBild);
        m_naechstesBild = wann + 1000;
        QTimer::singleShot(static_cast<int>(wann - jetzt), this, [this, tu, wann] { zeichneInRuhe(tu, wann + 10000); });
    };
    connect(&m_zugang, &assistent::Zugang::geaendert, this, [this] {
        frage();
        zeigeStatus();
        emit geaendert();
    });
    connect(fenster, &Hauptfenster::standGeaendert, this, [this] {
        if (m_rechte.an || m_fensterVorschlaege)
            gleicheAb();
    });
}

Programmlage AssistentAnbindung::lage() const
{
    Programmlage l;
    if (!veranstaltungOffen())
        return l;
    l.gespeichert = !m_fenster->geaendert();
    l.datei = !m_fenster->pfad().isEmpty();
    l.nurAnsicht = nurAnsicht();
    l.regelwerk = &m_fenster->regelwerk();
    for (const TurnierFenster *t : m_fenster->turnierfenster())
        l.offeneFenster << t->turnierId();
    if (Netzbetrieb *nb = m_fenster->netz() ? m_fenster->netz()->betrieb() : nullptr; nb && nb->modus() != Netzbetrieb::Modus::Aus) {
        l.rolle = nb->modus() == Netzbetrieb::Modus::Arbeitsplatz ? Programmlage::Rolle::Arbeitsplatz : Programmlage::Rolle::Hauptrechner;
        l.verbunden = nb->ampel() != netz::Ampelfarbe::Rot;
        for (const Turnier &t : m_fenster->veranstaltung().turniere)
            if (!nb->sperreBei(t.id).isEmpty())
                l.woandersBearbeitet << t.id;
    }
    return l;
}

// Bilder zeichnet der Oberflächenfaden. Ein stehendes Bild stört das nicht, ein laufender Auftritt
// würde stocken; darauf wartet der Assistent, aber nicht endlos.
void AssistentAnbindung::zeichneInRuhe(const std::function<void()> &tu, qint64 bis)
{
    if (m_fenster->video() && m_fenster->video()->ausgabeBewegt() && QDateTime::currentMSecsSinceEpoch() < bis)
        QTimer::singleShot(100, this, [this, tu, bis] { zeichneInRuhe(tu, bis); });
    else
        tu();
}

void AssistentAnbindung::baueMenue(QMenu *hilfe)
{
    QAction *a = hilfe->addAction(tr("&KI-Assistent …"), this, &AssistentAnbindung::zeigeEinrichtung);
    a->setObjectName(QStringLiteral("assistentmenue"));
    m_menueVorschlaege = hilfe->addAction(tr("Vorschläge des &Assistenten …"), this, [this] { zeigeVorschlaege(); });
    m_menueVorschlaege->setVisible(false);
    // Erst beim Öffnen nachsehen: Auch wer den Assistenten wieder ausschaltet, kommt an seine Vorschläge.
    connect(hilfe, &QMenu::aboutToShow, this, [this] {
        const int offen = vorschlaege().offene();
        m_menueVorschlaege->setVisible(m_rechte.an || !m_speicher.leer());
        m_menueVorschlaege->setEnabled(veranstaltungOffen());
        m_menueVorschlaege->setText(offen ? tr("Vorschläge des &Assistenten (%1) …").arg(offen) : tr("Vorschläge des &Assistenten …"));
    });
}

void AssistentAnbindung::starte()
{
    const Assistentrechte r = Assistentrechte::laden();
    if (!r.an)
        return;
    assistent::gibBrueckenFrei(); // nach einem Update
    if (QString f; !setzeRechte(r, false, &f))
        Flugschreiber::vermerke(QStringLiteral("Assistent: Zugang nicht geöffnet: %1").arg(f));
}

bool AssistentAnbindung::setzeRechte(const Assistentrechte &r, bool merken, QString *fehler)
{
    const Assistentrechte vorher = m_rechte;
    m_rechte = r;
    bool ok = true;
    if (r.an && !m_zugang.laeuft()) {
        assistent::gibBrueckenFrei();
        ok = m_zugang.starte(fehler);
        if (!ok)
            m_rechte.an = false;
    } else if (!r.an && m_zugang.laeuft()) {
        m_zugang.beende();
    }
    if (merken && ok)
        r.speichern();
    if (!(vorher == m_rechte)) {
        gleicheAb();
        m_zugang.werkzeugeGeaendert();
    }
    frage();
    zeigeStatus();
    emit geaendert();
    return ok;
}

AssistentDialog *AssistentAnbindung::einrichtung() const { return m_einrichtung; }
VorschlagDialog *AssistentAnbindung::vorschlagfenster() const { return m_fensterVorschlaege; }
bool AssistentAnbindung::nurAnsicht() const { return m_fenster->nurAnsicht(); }
bool AssistentAnbindung::veranstaltungOffen() const { return !m_fenster->zeigtAuswahl(); }

Vorschlagspeicher &AssistentAnbindung::vorschlaege()
{
    gleicheAb();
    return m_speicher;
}

void AssistentAnbindung::veranstaltungGewechselt()
{
    m_pfad = m_fenster->pfad();
    m_kennung = QString::fromStdString(m_fenster->veranstaltung().kennung);
    m_speicher.oeffne(m_pfad, m_kennung);
    if (m_fensterVorschlaege)
        m_fensterVorschlaege->close();
    zeigeStatus();
    emit geaendert();
}

void AssistentAnbindung::veranstaltungUmgezogen()
{
    m_pfad = m_fenster->pfad();
    m_kennung = QString::fromStdString(m_fenster->veranstaltung().kennung);
    m_speicher.oeffne(m_pfad, m_kennung, true);
}

void AssistentAnbindung::gleicheAb()
{
    if (veranstaltungOffen()) {
        // Eine alte Datei bekommt ihre Kennung erst beim ersten Speichern.
        const QString kennung = QString::fromStdString(m_fenster->veranstaltung().kennung);
        if (m_kennung.isEmpty() && !kennung.isEmpty() && m_fenster->pfad() == m_pfad)
            veranstaltungUmgezogen();
    }
    if (nurAnsicht() != m_nurAnsicht) {
        m_nurAnsicht = !m_nurAnsicht;
        m_zugang.werkzeugeGeaendert();
    }
}

void AssistentAnbindung::frage()
{
    const auto offen = m_zugang.anfragen();
    for (auto it = m_fragen.begin(); it != m_fragen.end();) {
        const bool da = std::any_of(offen.begin(), offen.end(), [&it](const auto &a) { return a.nr == it.key(); });
        if (!da && it.value())
            it.value()->deleteLater(); // Verbindung schon wieder weg
        it = da && it.value() ? std::next(it) : m_fragen.erase(it);
    }
    for (const auto &a : offen) {
        if (m_fragen.contains(a.nr))
            continue;
        // Ein KI-Programm, das ständig neu verbindet, darf den Bildschirm nicht mit Fragen füllen.
        const qint64 jetzt = QDateTime::currentMSecsSinceEpoch();
        m_fragezeiten.removeIf([jetzt](qint64 t) { return jetzt - t > 60000; });
        if (m_fragezeiten.size() >= 5) {
            QTimer::singleShot(15000, this, &AssistentAnbindung::frage);
            break;
        }
        m_fragezeiten << jetzt;
        // Nicht modal und ohne den Fokus zu nehmen: Mitten in der Erfassung darf eine Taste nichts zulassen.
        const QString name = saubererName(a.name, 40);
        auto *box = new QMessageBox(QMessageBox::Question, tr("KI-Assistent"),
                                    name.isEmpty() ? tr("Ein KI-Programm möchte sich mit Tanzturnier verbinden.")
                                                   : tr("Ein KI-Programm möchte sich mit Tanzturnier verbinden. Es nennt sich „%1“.").arg(name),
                                    QMessageBox::NoButton, m_fenster);
        box->setObjectName(QStringLiteral("assistentfrage"));
        box->setTextFormat(Qt::PlainText);
        box->setInformativeText(tr("Haben Sie Ihr KI-Programm gerade gestartet? Dann ist diese Frage richtig: Wählen Sie „Zulassen“. Wenn nicht, wählen Sie „Ablehnen“. Beides können Sie unter "
                                   "„Hilfe → KI-Assistent …“ wieder ändern. Die Freigabe gilt, bis Sie Tanzturnier beenden oder die Verbindung trennen."));
        QPushButton *ja = box->addButton(tr("Zulassen"), QMessageBox::AcceptRole);
        ja->setObjectName(QStringLiteral("assistentZulassen"));
        QPushButton *nein = box->addButton(tr("Ablehnen"), QMessageBox::RejectRole);
        box->setDefaultButton(nein);
        box->setEscapeButton(nein);
        box->setWindowModality(Qt::NonModal);
        box->setAttribute(Qt::WA_ShowWithoutActivating);
        // Auch Esc und das Schließkreuz lehnen ab.
        connect(box, &QDialog::finished, this, [this, box, ja, nr = a.nr] {
            m_fragen.remove(nr);
            box->deleteLater();
            box->clickedButton() == ja ? m_zugang.lasseZu(nr) : m_zugang.lehneAb(nr);
        });
        m_fragen.insert(a.nr, box);
        box->show();
        box->raise();
    }
}

void AssistentAnbindung::zeigeStatus()
{
    const qsizetype n = m_zugang.verbundene().size();
    const int offen = m_rechte.an && veranstaltungOffen() ? m_speicher.offene() : 0;
    QStringList t;
    if (n)
        t << tr("KI-Assistent verbunden");
    if (offen)
        t << (offen == 1 ? tr("1 Vorschlag ansehen") : tr("%1 Vorschläge ansehen").arg(offen));
    m_status->setText(t.join(QStringLiteral(" · ")));
    m_status->setToolTip(n ? tr("Klicken, um Vorschläge anzusehen oder die Verbindung zu trennen") : tr("Vorschläge des KI-Assistenten ansehen"));
    setzeTextrolle(m_status, n ? Farbrolle::Aktiv : Farbrolle::Keine);
    m_status->setVisible(!t.isEmpty());
}

void AssistentAnbindung::meldeAenderung(const QString &kennung)
{
    zeigeStatus();
    if (m_fensterVorschlaege)
        m_fensterVorschlaege->aktualisiere(kennung);
    emit geaendert();
}

void AssistentAnbindung::nachAenderungAnVorlagen()
{
    m_fenster->meldeBearbeitet();
    if (VideoSteuerung *v = m_fenster->video())
        v->aktualisiere(); // die neue Vorlage steht in der Auswahl, gewählt bleibt die alte
}

bool AssistentAnbindung::uebernimm(const QString &kennung, bool imEditor, QString *fehler, const QDateTime &gesehen)
{
    const auto nein = [fehler](const QString &g) {
        if (fehler)
            *fehler = g;
        return false;
    };
    if (nurAnsicht() || !veranstaltungOffen())
        return nein(tr("An diesem Arbeitsplatz lassen sich Vorschläge nicht übernehmen."));
    // Der Assistent arbeitet weiter, während ein Mensch liest oder eine Rückfrage offen ist.
    const auto anders = [&gesehen](const auto *x) { return gesehen.isValid() && x && x->zeit != gesehen; };
    if (anders(vorschlaege().findeVorbereitung(kennung)) || anders(vorschlaege().finde(kennung)))
        return nein(tr("Der Assistent hat diesen Vorschlag gerade geändert. Übernommen wurde nichts. Sehen Sie ihn sich noch einmal an."));
    if (const Vorbereitungsvorschlag *x = vorschlaege().findeVorbereitung(kennung))
        return tueVorbereitung(*x, true, fehler);
    const Videovorschlag *p = vorschlaege().finde(kennung);
    if (!p)
        return nein(tr("Diesen Vorschlag gibt es nicht mehr."));
    Videovorschlag v = *p;
    const QString neu = uebernimmVideovorschlag(m_fenster->bearbeitbareVeranstaltung(), v, fehler);
    if (neu.isEmpty())
        return false;
    v.stand = Videovorschlag::Stand::Uebernommen;
    v.uebernommenAls = neu;
    m_speicher.ersetze(v);
    nachAenderungAnVorlagen();
    meldeAenderung(kennung);
    if (imEditor)
        if (VideoSteuerung *s = m_fenster->oeffneVideo())
            s->oeffneVorlageneditor(neu);
    return true;
}

bool AssistentAnbindung::tueVorbereitung(Vorbereitungsvorschlag x, bool uebernehmen, QString *fehler)
{
    const auto nein = [fehler](const QString &g) {
        if (fehler)
            *fehler = g;
        return false;
    };
    // Ein offenes Turnierfenster zeigte sonst auf ein Turnier, das es nicht mehr gibt.
    if (!uebernehmen)
        for (const TurnierFenster *t : m_fenster->turnierfenster())
            for (const QJsonValue &neu : x.zugang["turniere"].toArray())
                if (neu["id"].toInt() == t->turnierId())
                    return nein(tr("Schließen Sie zuerst die Fenster der übernommenen Turniere."));
    if (!uebernehmen)
        for (const QJsonValue &neu : x.zugang["turniere"].toArray())
            if (const QString bei = m_fenster->turnierBearbeitetVon(neu["id"].toInt()); !bei.isEmpty())
                return nein(tr("Eines der übernommenen Turniere wird gerade an Rechner „%1“ bearbeitet.").arg(bei));
    if (const QString grund = m_fenster->vorbereitungHalten(); !grund.isEmpty())
        return nein(grund);
    const auto loslassen = qScopeGuard([this] { m_fenster->vorbereitungLoslassen(); });
    Veranstaltung &v = m_fenster->bearbeitbareVeranstaltung();
    if (!(uebernehmen ? uebernimmVorbereitung(v, x, fehler) : nimmVorbereitungZurueck(v, x, fehler)))
        return false;
    if (!uebernehmen) {
        x.stand = Vorbereitungsvorschlag::Stand::Offen;
        x.zugang = {};
    }
    m_speicher.ersetze(x);
    m_fenster->meldeTurnierliste();
    m_fenster->speichereJetzt(); // Der Vorschlag gilt auf der Platte schon als übernommen; einen Fehler meldet das Fenster
    meldeAenderung(x.kennung);
    return true;
}

bool AssistentAnbindung::nimmZurueck(const QString &kennung, QString *fehler)
{
    if (const Vorbereitungsvorschlag *x = vorschlaege().findeVorbereitung(kennung); x && !nurAnsicht() && veranstaltungOffen() && x->stand == Vorbereitungsvorschlag::Stand::Uebernommen)
        return tueVorbereitung(*x, false, fehler);
    const Videovorschlag *p = vorschlaege().finde(kennung);
    if (nurAnsicht() || !veranstaltungOffen() || !p || p->stand != Videovorschlag::Stand::Uebernommen) {
        if (fehler)
            *fehler = tr("Hier ist nichts rückgängig zu machen.");
        return false;
    }
    if (m_fenster->video() && m_fenster->video()->editorOffen()) {
        if (fehler)
            *fehler = tr("Schließen Sie zuerst den Vorlageneditor.");
        return false;
    }
    Videovorschlag v = *p;
    if (!nimmVideovorschlagZurueck(m_fenster->bearbeitbareVeranstaltung(), v, fehler))
        return false;
    v.stand = Videovorschlag::Stand::Offen; // lässt sich weiter ändern und erneut übernehmen
    v.uebernommenAls.clear();
    m_speicher.ersetze(v);
    nachAenderungAnVorlagen();
    meldeAenderung(kennung);
    return true;
}

bool AssistentAnbindung::setzeLogo(const QString &kennung, const QString &bilddatei, QString *fehler)
{
    const Videovorschlag *p = vorschlaege().finde(kennung);
    if (!p || p->stand != Videovorschlag::Stand::Offen)
        return false;
    Videovorschlag v = *p;
    const QString bild = nimmBildAuf(v.vorlage, bilddatei, fehler);
    if (bild.isEmpty())
        return false;
    v.vorlage.stil.logo = bild;
    entferneUnbenutzteBilder(v.vorlage);
    m_speicher.ersetze(v);
    meldeAenderung(kennung);
    return true;
}

void AssistentAnbindung::verwirf(const QString &kennung)
{
    vorschlaege().entferne(kennung);
    meldeAenderung({});
}

void AssistentAnbindung::zeigeEinrichtung()
{
    if (!m_einrichtung) {
        m_einrichtung = new AssistentDialog(*this, m_fenster);
        m_einrichtung->setAttribute(Qt::WA_DeleteOnClose);
    }
    m_einrichtung->show();
    m_einrichtung->raise();
    m_einrichtung->activateWindow();
}

void AssistentAnbindung::zeigeVorschlaege(const QString &kennung)
{
    if (!veranstaltungOffen())
        return;
    if (!m_fensterVorschlaege) {
        m_fensterVorschlaege = new VorschlagDialog(*this, m_fenster);
        m_fensterVorschlaege->setAttribute(Qt::WA_DeleteOnClose);
    }
    m_fensterVorschlaege->aktualisiere(kennung);
    m_fensterVorschlaege->show();
    m_fensterVorschlaege->raise();
    m_fensterVorschlaege->activateWindow();
}

} // namespace tz
