#include "assistentdialog.h"

#include "assistentanbindung.h"
#include "assistenteinrichtung.h"
#include "hauptfenster.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "videoausgabe.h"
#include "vorlagenprobe.h"
#include "assistent/bruecke.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {

QLabel *absatz(const QString &t, Farbrolle rolle = Farbrolle::Keine)
{
    auto *l = new QLabel(t);
    l->setTextFormat(Qt::PlainText); // Namen und Texte können von außen kommen
    l->setWordWrap(true);
    if (rolle != Farbrolle::Keine)
        setzeTextrolle(l, rolle);
    return l;
}

QString farbtext(const QColor &c)
{
    return c.alpha() == 0 ? AssistentDialog::tr("keine") : c.alpha() < 255 ? c.name(QColor::HexArgb) : c.name().toUpper();
}

} // namespace

// --- Einrichtung ------------------------------------------------------------------

AssistentDialog::AssistentDialog(AssistentAnbindung &a, QWidget *eltern) : QDialog(eltern), m_a(a)
{
    setObjectName(QStringLiteral("assistentdialog"));
    setWindowTitle(tr("KI-Assistent"));
    setMinimumWidth(560);
    resize(660, 560);
    auto *l = new QVBoxLayout(this);
    l->addWidget(absatz(tr("Ein KI-Programm auf diesem Rechner, zum Beispiel Claude Desktop oder die ChatGPT-App, kann Ihnen bei Tanzturnier helfen. Sie fragen dort etwa, warum es im Turnier nicht "
                           "weitergeht, oder beschreiben, wie Ihre Einblendungen aussehen sollen. Vorschläge übernehmen können nur Sie, hier im Programm.")));
    m_an = new QCheckBox(tr("KI-Assistent erlauben"));
    m_an->setObjectName(QStringLiteral("assistentAn"));
    l->addWidget(m_an);
    l->addWidget(absatz(tr("An den Anbieter des KI-Programms (bei Claude Anthropic, bei ChatGPT OpenAI) gehen über das Internet: Ihre Fragen und das, was der Assistent hier liest. Das sind zum Beispiel Startgruppe, Klasse, "
                           "Regelwerk, Beginn und Runde der Turniere, die Zahl der Paare und Zettel, Meldungen des Programms ohne Namen und die Farben einer Vorlage.")));
    l->addWidget(absatz(tr("Hier bleiben Namen, Startnummern, Vereine, Wertungen und Plätze. Vorschaubilder zeigen erfundene Namen. Was Sie selbst in das KI-Programm tippen, kann Tanzturnier nicht schützen: "
                           "Schreiben Sie dort keine Namen hinein.")));
    l->addWidget(absatz(tr("Wertungen, Auslosung und Ergebnisse kann der Assistent nie ändern. Tanzturnier berechnet nichts dafür; ob das KI-Programm etwas kostet, hängt von Ihrem Konto dort ab."), Farbrolle::Gedaempft));

    auto *bereiche = new QGroupBox(tr("1. Wobei darf er helfen?"));
    m_bereiche = bereiche;
    auto *f = new QFormLayout(bereiche);
    m_hilfe = new QComboBox;
    m_hilfe->setObjectName(QStringLiteral("assistentHilfe"));
    m_hilfe->addItem(tr("nicht"), static_cast<int>(Assistentstufe::Aus));
    m_hilfe->addItem(tr("nur ansehen und erklären"), static_cast<int>(Assistentstufe::Lesen));
    m_hilfe->setToolTip(tr("Er liest die Anleitung und den Stand der Turniere und erklärt, was zu tun ist. Ändern kann er dabei nichts."));
    f->addRow(tr("Fragen zur Bedienung und zum Stand:"), m_hilfe);
    m_hilfeAus = absatz(tr("So kann er nicht nachsehen, warum es im Turnier nicht weitergeht. Wählen Sie dafür „nur ansehen und erklären“."), Farbrolle::Wartet);
    m_hilfeAus->setObjectName(QStringLiteral("assistentHilfeAus"));
    f->addRow(QString(), m_hilfeAus);
    m_video = new QComboBox;
    m_video->setObjectName(QStringLiteral("assistentVideo"));
    m_video->addItem(tr("nicht"), static_cast<int>(Assistentstufe::Aus));
    m_video->addItem(tr("nur ansehen und erklären"), static_cast<int>(Assistentstufe::Lesen));
    m_video->addItem(tr("ansehen und Vorschläge machen"), static_cast<int>(Assistentstufe::Vorschlagen));
    f->addRow(tr("Videoeinblendungen:"), m_video);
    m_bilder = new QCheckBox(tr("Logos und Bilder der Vorlagen zeigen"));
    m_bilder->setToolTip(tr("Ohne den Haken sieht er graue Felder. Steht im Logo ein Vereinsname, geht er mit dem Haken hinaus."));
    f->addRow(QString(), m_bilder);
    l->addWidget(bereiche);

    auto *einrichten = new QGroupBox(tr("2. KI-Programm verbinden (einmalig)"));
    m_einrichtung = einrichten;
    auto *e = new QVBoxLayout(einrichten);
    m_ort = absatz(QString(), Farbrolle::Wartet);
    e->addWidget(m_ort);
    m_claude = absatz(QString());
    e->addWidget(m_claude);
    auto *knoepfe = new QHBoxLayout;
    m_verbinden = new QPushButton(tr("Mit Claude Desktop verbinden …"));
    m_verbinden->setObjectName(QStringLiteral("assistentVerbinden"));
    m_entfernen = new QPushButton(tr("Aus Claude Desktop entfernen"));
    auto *andere = new QPushButton(tr("Anderes KI-Programm"));
    auto *menue = new QMenu(andere);
    const QString programm = einrichtung::programmort().pfad;
    menue->addAction(tr("Befehl für Claude Code kopieren"), this, [this, programm] {
        QGuiApplication::clipboard()->setText(einrichtung::claudeCodeBefehl(programm));
        m_claude->setText(tr("Der Befehl für Claude Code liegt in der Zwischenablage. Fügen Sie ihn im Terminal ein."));
    });
    menue->addAction(tr("Angaben für andere Programme kopieren"), this, [this, programm] {
        QGuiApplication::clipboard()->setText(einrichtung::eintragstext(programm));
        m_claude->setText(tr("Die Angaben liegen in der Zwischenablage. Fügen Sie sie in Ihrem KI-Programm dort ein, wo es nach einem lokalen „MCP-Server“ fragt."));
    });
    andere->setMenu(menue);
    knoepfe->addWidget(m_verbinden);
    knoepfe->addWidget(m_entfernen);
    knoepfe->addStretch(1);
    e->addLayout(knoepfe);
    m_chatgpt = absatz(QString());
    m_chatgpt->setObjectName(QStringLiteral("assistentChatgptText"));
    m_chatgpt->setTextInteractionFlags(Qt::TextSelectableByMouse); // darin kann der Befehl zum Abschreiben stehen
    e->addWidget(m_chatgpt);
    auto *knoepfe2 = new QHBoxLayout;
    m_verbindenChatgpt = new QPushButton(tr("Mit ChatGPT verbinden …"));
    m_verbindenChatgpt->setObjectName(QStringLiteral("assistentVerbindenChatgpt"));
    m_entfernenChatgpt = new QPushButton(tr("Aus ChatGPT entfernen"));
    m_entfernenChatgpt->setObjectName(QStringLiteral("assistentEntfernenChatgpt"));
    knoepfe2->addWidget(m_verbindenChatgpt);
    knoepfe2->addWidget(m_entfernenChatgpt);
    knoepfe2->addWidget(andere);
    knoepfe2->addStretch(1);
    e->addLayout(knoepfe2);
    l->addWidget(einrichten);

    auto *stand = new QGroupBox(tr("3. Verbindung"));
    auto *s = new QVBoxLayout(stand);
    m_stand = absatz(QString());
    m_stand->setObjectName(QStringLiteral("assistentStand"));
    s->addWidget(m_stand);
    m_wieder = new QPushButton(tr("Verbindungen wieder erlauben"));
    s->addWidget(m_wieder, 0, Qt::AlignLeft);
    m_trennen = new QPushButton(tr("Verbindung trennen"));
    connect(m_trennen, &QPushButton::clicked, this, [this] { m_a.zugang().trenneAlle(); });
    s->addWidget(m_trennen, 0, Qt::AlignLeft);
    l->addWidget(stand);
    l->addStretch(1);

    auto *zu = new QDialogButtonBox(QDialogButtonBox::Close);
    zu->button(QDialogButtonBox::Close)->setText(tr("Schließen"));
    connect(zu, &QDialogButtonBox::rejected, this, &QDialog::reject);
    l->addWidget(zu);

    connect(m_an, &QCheckBox::toggled, this, &AssistentDialog::uebernimm);
    connect(m_bilder, &QCheckBox::toggled, this, &AssistentDialog::uebernimm);
    connect(m_hilfe, &QComboBox::activated, this, &AssistentDialog::uebernimm);
    connect(m_video, &QComboBox::activated, this, &AssistentDialog::uebernimm);
    connect(m_verbinden, &QPushButton::clicked, this, &AssistentDialog::verbindeClaude);
    connect(m_entfernen, &QPushButton::clicked, this, &AssistentDialog::entferneClaude);
    connect(m_verbindenChatgpt, &QPushButton::clicked, this, &AssistentDialog::verbindeChatgpt);
    connect(m_entfernenChatgpt, &QPushButton::clicked, this, &AssistentDialog::entferneChatgpt);
    connect(m_wieder, &QPushButton::clicked, this, [this] { m_a.zugang().erlaubeWieder(); aktualisiere(); });
    connect(&m_a, &AssistentAnbindung::geaendert, this, &AssistentDialog::aktualisiere);
    aktualisiere();
}

void AssistentDialog::aktualisiere()
{
    m_fuellt = true;
    const Assistentrechte r = m_a.rechte();
    m_an->setChecked(r.an);
    m_bilder->setChecked(r.bilder);
    m_video->setCurrentIndex(std::max(0, m_video->findData(static_cast<int>(r.video))));
    m_hilfe->setCurrentIndex(std::max(0, m_hilfe->findData(static_cast<int>(r.hilfe))));
    m_hilfeAus->setVisible(r.an && r.hilfe == Assistentstufe::Aus);
    m_bereiche->setEnabled(r.an);
    m_einrichtung->setEnabled(r.an);
    m_bilder->setEnabled(r.video != Assistentstufe::Aus);

    const auto ort = einrichtung::programmort();
    m_ort->setText(ort.hinweis);
    m_ort->setVisible(!ort.hinweis.isEmpty());
    const QStringList dateien = einrichtung::claudeDateien();
    bool drin = !dateien.isEmpty(), woanders = false, unlesbar = false, irgendwo = false;
    for (const QString &d : dateien) {
        const auto x = einrichtung::eintrag(d, ort.pfad);
        drin &= x == einrichtung::Eintrag::Vorhanden;
        woanders |= x == einrichtung::Eintrag::AndererOrt;
        irgendwo |= x == einrichtung::Eintrag::Vorhanden || x == einrichtung::Eintrag::AndererOrt;
        unlesbar |= x == einrichtung::Eintrag::Unlesbar;
    }
    const QStringList chatgpt = einrichtung::chatgptDateien();
    bool chatgptDrin = !chatgpt.isEmpty(), chatgptAnders = false, chatgptUnlesbar = false, chatgptFremd = false, chatgptIrgendwo = false;
    for (const QString &d : chatgpt) {
        const auto x = einrichtung::chatgptEintrag(d, ort.pfad);
        chatgptDrin &= x == einrichtung::Eintrag::Vorhanden;
        chatgptAnders |= x == einrichtung::Eintrag::AndererOrt;
        chatgptIrgendwo |= x == einrichtung::Eintrag::Vorhanden || x == einrichtung::Eintrag::AndererOrt;
        chatgptUnlesbar |= x == einrichtung::Eintrag::Unlesbar;
        chatgptFremd |= x == einrichtung::Eintrag::Fremdform;
    }
    // Welches der beiden verbunden ist, lässt sich nicht sagen: Dann bleibt der Hinweis zum Neustart.
    const bool verbunden = r.an && !chatgptDrin && !m_a.zugang().verbundene().isEmpty();
#if defined(Q_OS_WIN)
    const QString beenden = tr("Das Schließen des Fensters genügt nicht: Klicken Sie unten rechts neben der Uhr mit der rechten Maustaste auf das Symbol von Claude und beenden Sie es dort.");
#elif defined(Q_OS_MACOS)
    const QString beenden = tr("Das Schließen des Fensters genügt nicht: Drücken Sie in Claude die Tasten Befehl und Q.");
#else
    const QString beenden = tr("Das Schließen des Fensters genügt nicht, wenn Claude im Hintergrund weiterläuft: Beenden Sie es über sein Menü.");
#endif
    m_claude->setText(dateien.isEmpty() ? tr("Claude Desktop ist auf diesem Rechner nicht eingerichtet. Installieren Sie es von claude.ai/download, starten Sie es einmal und öffnen Sie dann dieses Fenster neu.")
                      : unlesbar        ? tr("Die Einstellungsdatei von Claude Desktop ist nicht lesbar. Tanzturnier ändert sie deshalb nicht.")
                      : drin && verbunden ? tr("Claude Desktop ist eingerichtet. Hier ist nichts mehr zu tun.")
                      : drin            ? tr("Claude Desktop kennt Tanzturnier jetzt. Starten Sie es neu, dann fragt Tanzturnier nach, ob Sie die Verbindung zulassen.") + QLatin1Char(' ') + beenden
                      : woanders        ? tr("Claude Desktop kennt Tanzturnier noch von einem anderen Ort. Verbinden Sie es neu.")
                                        : tr("Claude Desktop ist installiert, kennt Tanzturnier aber noch nicht."));
    m_verbinden->setEnabled(!dateien.isEmpty() && !unlesbar && !drin && ort.hinweis.isEmpty());
    m_entfernen->setVisible(irgendwo);
    // Tasten und „ganz beenden“ laut learn.chatgpt.com/docs/reference/commands und …/enterprise/manage-app-updates.
#if defined(Q_OS_MACOS)
    const QString neustart = tr("Beenden Sie die ChatGPT-App nach dem Verbinden einmal ganz, mit den Tasten Befehl und Q, und öffnen Sie sie neu. Nur das Fenster zu schließen genügt oft nicht.");
#else
    const QString neustart = tr("Beenden Sie die ChatGPT-App nach dem Verbinden einmal ganz, mit den Tasten Strg und Q, und öffnen Sie sie neu. Nur das Fenster zu schließen genügt oft nicht.");
#endif
    const QString nurApp = tr("Das geht nur mit der ChatGPT-App auf diesem Rechner, nicht mit ChatGPT im Browser oder auf dem Handy.");
    m_chatgpt->setText(chatgpt.isEmpty() ? tr("ChatGPT ist auf diesem Rechner nicht eingerichtet. Installieren Sie die App von chatgpt.com/download, melden Sie sich dort an und öffnen Sie dann dieses Fenster neu.") + QLatin1Char(' ') + nurApp
                       : chatgptUnlesbar ? tr("Die Einstellungsdatei von ChatGPT ist nicht lesbar oder enthält einen Schreibfehler. Tanzturnier ändert sie deshalb nicht.")
                       : chatgptFremd    ? tr("Die Einstellungsdatei von ChatGPT ist so geschrieben, dass Tanzturnier sie nicht sicher ändern kann. Tragen Sie es in der ChatGPT-App selbst ein, dort unter „Settings“, „MCP servers“, „Add server“: "
                                              "Name „tanzturnier“, Art „STDIO“, Argument „%1“, Befehl:\n%2").arg(QLatin1String(assistent::kSchalter), QDir::toNativeSeparators(ort.pfad))
                       : chatgptDrin     ? tr("ChatGPT kennt Tanzturnier.") + QLatin1Char(' ') + neustart + QLatin1Char(' ') + nurApp
                       : chatgptAnders   ? tr("ChatGPT kennt Tanzturnier, aber der Eintrag ist abgeschaltet oder gehört zu einem anderen Ort. Verbinden Sie es neu.")
                                         : tr("ChatGPT kennt Tanzturnier noch nicht.") + QLatin1Char(' ') + nurApp);
    m_verbindenChatgpt->setEnabled(!chatgpt.isEmpty() && !chatgptUnlesbar && !chatgptFremd && !chatgptDrin && ort.hinweis.isEmpty());
    m_entfernenChatgpt->setVisible(chatgptIrgendwo);

    const QStringList da = m_a.zugang().verbundene();
    const bool gesperrt = r.an && m_a.zugang().gesperrt();
    Farbrolle rolle = Farbrolle::Keine;
    QString t;
    if (!r.an) {
        t = tr("Der KI-Assistent ist aus. Es ist keine Verbindung möglich.");
        rolle = Farbrolle::Gedaempft;
    } else if (gesperrt) {
        t = tr("Sie haben eine Verbindung abgelehnt oder getrennt. Bis Sie es wieder erlauben, kommt keine neue Rückfrage.");
        rolle = Farbrolle::Wartet;
    } else if (!m_a.zugang().anfragen().isEmpty()) {
        t = tr("Ein KI-Programm wartet auf Ihre Antwort. Die Rückfrage steht in einem eigenen Fenster.");
        rolle = Farbrolle::Wartet;
    } else if (!da.isEmpty()) {
        t = tr("Verbunden: %1").arg(da.join(QStringLiteral(", ")));
        if (!m_a.veranstaltungOffen())
            t += QLatin1Char('\n') + tr("Öffnen Sie jetzt die Veranstaltung, um die es geht.");
        if (m_a.veranstaltungOffen() && r.hilfe != Assistentstufe::Aus)
            t += QLatin1Char('\n') + tr("Fragen Sie dort zum Beispiel: „Warum kann ich in Tanzturnier die Runde nicht starten?“");
        if (m_a.veranstaltungOffen() && r.video == Assistentstufe::Vorschlagen)
            t += QLatin1Char('\n') + tr("Eine Videovorlage bestellen Sie zum Beispiel so: „Mach mir eine Videovorlage für Tanzturnier. Unsere Farben sind Rot und Weiß, Logo rechts, Name größer.“ Der fertige Vorschlag erscheint hier in "
                                         "Tanzturnier unter „Hilfe → Vorschläge des Assistenten …“ und in der Leiste unten.");
        rolle = Farbrolle::Erfolg;
    } else if (!drin && !chatgptDrin && !(dateien.isEmpty() && chatgpt.isEmpty())) {
        t = tr("Noch nicht verbunden. Zuerst Schritt 2: das KI-Programm verbinden.");
    } else {
        t = tr("Noch nicht verbunden. Tanzturnier wartet auf das KI-Programm. Tut sich nichts, beenden Sie das KI-Programm ganz und starten Sie es neu.");
    }
    m_stand->setText(t);
    setzeTextrolle(m_stand, rolle);
    m_wieder->setVisible(gesperrt);
    m_trennen->setVisible(r.an && !da.isEmpty());
    m_fuellt = false;
    passeHoeheAn();
}

void AssistentDialog::passeHoeheAn()
{
    for (QWidget *w : findChildren<QWidget *>()) // auch in den Feldern, sonst zählt der alte Text
        w->updateGeometry();
    layout()->activate();
    const int h = layout()->totalHeightForWidth(width());
    setMinimumHeight(h);
    if (height() < h)
        resize(width(), h);
}

void AssistentDialog::resizeEvent(QResizeEvent *e)
{
    QDialog::resizeEvent(e);
    if (e->size().width() != e->oldSize().width())
        passeHoeheAn();
}

void AssistentDialog::showEvent(QShowEvent *e)
{
    QDialog::showEvent(e);
    if (!e->spontaneous())
        resize(width(), layout()->totalHeightForWidth(width()));
}

void AssistentDialog::uebernimm()
{
    if (m_fuellt)
        return;
    Assistentrechte r = m_a.rechte();
    r.an = m_an->isChecked();
    r.bilder = m_bilder->isChecked();
    r.video = static_cast<Assistentstufe>(m_video->currentData().toInt());
    r.hilfe = static_cast<Assistentstufe>(m_hilfe->currentData().toInt());
    if (QString f; !m_a.setzeRechte(r, true, &f))
        Systemmeldung::warning(this, tr("KI-Assistent"), f);
}

void AssistentDialog::verbindeClaude()
{
    const QStringList dateien = einrichtung::claudeDateien();
    const QString programm = einrichtung::programmort().pfad;
    if (dateien.isEmpty()
        || !Systemmeldung::bestaetige(this, tr("Mit Claude Desktop verbinden"),
                                      tr("Soll Claude Desktop Tanzturnier kennenlernen? Ihre Einstellungen in Claude bleiben erhalten, und mit „Aus Claude Desktop entfernen“ nehmen Sie es jederzeit "
                                         "zurück.\n\nFür Fachleute: Tanzturnier ergänzt den Eintrag „tanzturnier“ in %1 und legt vorher eine Kopie der Datei an.")
                                          .arg(QDir::toNativeSeparators(dateien.join(QStringLiteral(", ")))),
                                      tr("Verbinden")))
        return;
    for (const QString &d : dateien)
        if (QString kopie, f; !einrichtung::trageEin(d, programm, &kopie, &f)) {
            Systemmeldung::warning(this, tr("Mit Claude Desktop verbinden"), f);
            break;
        }
    aktualisiere();
}

void AssistentDialog::entferneClaude()
{
    for (const QString &d : einrichtung::claudeDateien())
        if (QString f; !einrichtung::entferne(d, &f)) {
            Systemmeldung::warning(this, tr("Aus Claude Desktop entfernen"), f);
            break;
        }
    aktualisiere();
}

void AssistentDialog::verbindeChatgpt()
{
    const QStringList dateien = einrichtung::chatgptDateien();
    const QString programm = einrichtung::programmort().pfad;
    if (dateien.isEmpty()
        || !Systemmeldung::bestaetige(this, tr("Mit ChatGPT verbinden"),
                                      tr("Soll die ChatGPT-App auf diesem Rechner Tanzturnier kennenlernen? Ihre Einstellungen in ChatGPT bleiben erhalten, und mit „Aus ChatGPT entfernen“ nehmen Sie es jederzeit "
                                         "zurück. ChatGPT im Browser und auf dem Handy kann Tanzturnier nicht erreichen.\n\nBeenden Sie die ChatGPT-App danach ganz und öffnen Sie sie neu.\n\nFür Fachleute: Tanzturnier ergänzt den "
                                         "Eintrag „tanzturnier“ in %1 und legt vorher eine Kopie der Datei an. Codex auf diesem Rechner nutzt dieselbe Datei.")
                                          .arg(QDir::toNativeSeparators(dateien.join(QStringLiteral(", ")))),
                                      tr("Verbinden")))
        return;
    for (const QString &d : dateien)
        if (QString kopie, f; !einrichtung::trageEinChatgpt(d, programm, &kopie, &f)) {
            Systemmeldung::warning(this, tr("Mit ChatGPT verbinden"), f);
            break;
        }
    aktualisiere();
}

void AssistentDialog::entferneChatgpt()
{
    for (const QString &d : einrichtung::chatgptDateien())
        if (QString f; !einrichtung::entferneChatgpt(d, &f)) {
            Systemmeldung::warning(this, tr("Aus ChatGPT entfernen"), f);
            break;
        }
    aktualisiere();
}

// --- Unterschiede ---------------------------------------------------------------

QStringList vorschlagsunterschiede(const Videovorlage &vorher, const Videovorlage &nachher)
{
    QStringList u;
    const auto farbe = [&](const QString &was, const QColor &a, const QColor &b) {
        if (a != b)
            u << VorschlagDialog::tr("%1: %2 statt %3").arg(was, farbtext(b), farbtext(a));
    };
    const Vorlagenstil &a = vorher.stil, &b = nachher.stil;
    farbe(VorschlagDialog::tr("Balken links"), a.balkenVon, b.balkenVon);
    farbe(VorschlagDialog::tr("Balken rechts"), a.balkenBis, b.balkenBis);
    farbe(VorschlagDialog::tr("Akzent und Platz 1"), a.akzent, b.akzent);
    farbe(VorschlagDialog::tr("Schriftfarbe"), a.text, b.text);
    farbe(VorschlagDialog::tr("Platz 2"), a.silber, b.silber);
    farbe(VorschlagDialog::tr("Platz 3"), a.bronze, b.bronze);
    farbe(VorschlagDialog::tr("Platte unter dem Logo"), a.logoplatte, b.logoplatte);
    if (a.schrift != b.schrift)
        u << VorschlagDialog::tr("Schrift: %1 statt %2").arg(b.schrift.isEmpty() ? VorschlagDialog::tr("mitgelieferte") : b.schrift, a.schrift.isEmpty() ? VorschlagDialog::tr("mitgelieferte") : a.schrift);
    if (a.logo != b.logo)
        u << (b.logo.isEmpty() ? VorschlagDialog::tr("Kein Logo") : VorschlagDialog::tr("Neues Logo"));
    QSet<QString> alteTexte;
    for (const Videobild x : vorlagenEinblendungen())
        for (const Vorlagenelement &e : elementlayout(x).elemente)
            alteTexte << e.text;
    for (const Vorlagenlayout &l : vorher.layouts)
        for (const Vorlagenelement &e : l.elemente)
            alteTexte << e.text;
    QStringList texte;
    for (const Videobild x : vorlagenEinblendungen()) {
        const int k = static_cast<int>(x);
        const auto n = nachher.layouts.constFind(k), v = vorher.layouts.constFind(k);
        if (n == nachher.layouts.constEnd()) {
            if (v != vorher.layouts.constEnd())
                u << VorschlagDialog::tr("%1: wieder wie mitgeliefert").arg(einblendungsname(x));
            continue;
        }
        const Vorlagenlayout alt = v == vorher.layouts.constEnd() ? elementlayout(x) : *v;
        if (*n == alt)
            continue;
        QList<Vorlagenelement> rest = alt.elemente;
        qsizetype neu = 0;
        for (const Vorlagenelement &e : n->elemente) {
            neu += rest.removeOne(e) ? 0 : 1;
            if (!e.text.isEmpty() && !alteTexte.contains(e.text) && !texte.contains(e.text))
                texte << e.text;
        }
        u << (neu || !rest.isEmpty() ? VorschlagDialog::tr("%1: %2 von %3 Elementen neu oder geändert").arg(einblendungsname(x)).arg(neu).arg(n->elemente.size())
                                     : VorschlagDialog::tr("%1: andere Anordnung").arg(einblendungsname(x)));
    }
    if (!texte.isEmpty())
        u << VorschlagDialog::tr("Neue Texte: %1").arg(QStringLiteral("„%1“").arg(texte.join(QStringLiteral("“, „"))));
    return u;
}

QList<Videobild> betroffeneEinblendungen(const Videovorlage &vorher, const Videovorlage &nachher)
{
    QList<Videobild> l;
    for (const Videobild b : vorlagenEinblendungen()) {
        const int k = static_cast<int>(b);
        const bool v = vorher.layouts.contains(k), n = nachher.layouts.contains(k);
        if (v != n || (n && !(vorher.layouts.value(k) == nachher.layouts.value(k))))
            l << b;
    }
    if (!(vorher.stil == nachher.stil))
        for (const Videobild b : {Videobild::Paar, Videobild::Ergebnis, Videobild::Podest, Videobild::Pause})
            if (!l.contains(b))
                l << b;
    return l;
}

// --- Vorschläge ---------------------------------------------------------------------

VorschlagDialog::VorschlagDialog(AssistentAnbindung &a, QWidget *eltern) : QDialog(eltern), m_a(a)
{
    setObjectName(QStringLiteral("vorschlagdialog"));
    setWindowTitle(tr("Vorschläge des KI-Assistenten"));
    resize(1120, 760);
    auto *l = new QHBoxLayout(this);
    auto *links = new QVBoxLayout;
    m_liste = new QListWidget;
    m_liste->setObjectName(QStringLiteral("vorschlagliste"));
    m_liste->setFixedWidth(230);
    m_liste->setAccessibleName(tr("Vorschläge"));
    links->addWidget(m_liste, 1);
    m_protokoll = absatz(QString(), Farbrolle::Gedaempft);
    m_protokoll->setFixedWidth(230);
    links->addWidget(m_protokoll);
    l->addLayout(links);

    auto *r = new QVBoxLayout;
    m_name = absatz(QString());
    QFont gross = m_name->font();
    gross.setPointSizeF(gross.pointSizeF() * 1.35);
    gross.setBold(true);
    m_name->setFont(gross);
    r->addWidget(m_name);
    m_ergebnis = absatz(QString(), Farbrolle::Erfolg);
    m_ergebnis->setObjectName(QStringLiteral("vorschlagErgebnis"));
    r->addWidget(m_ergebnis);
    m_notiz = absatz(QString());
    r->addWidget(m_notiz);
    m_angaben = absatz(QString());
    m_angaben->setTextFormat(Qt::RichText); // Farbfelder; alles andere ist maskiert
    m_angaben->setObjectName(QStringLiteral("vorschlagAngaben"));
    r->addWidget(m_angaben);
    m_lang = new QCheckBox(tr("Mit sehr langen Namen zeigen"));
    r->addWidget(m_lang);
    m_rolle = new QScrollArea;
    m_rolle->setWidgetResizable(true);
    m_bilder = new QWidget;
    m_rolle->setWidget(m_bilder);
    r->addWidget(m_rolle, 1);

    auto *k = new QHBoxLayout;
    m_uebernehmen = new QPushButton(tr("Übernehmen"));
    m_uebernehmen->setObjectName(QStringLiteral("vorschlagUebernehmen"));
    m_uebernehmen->setProperty("hauptaktion", true);
    m_uebernehmen->setToolTip(tr("Nimmt den Vorschlag als neue Videovorlage auf. Vorhandene Vorlagen und die Videoausgabe bleiben, wie sie sind."));
    m_editor = new QPushButton(tr("Übernehmen und im Editor öffnen"));
    m_editor->setObjectName(QStringLiteral("vorschlagEditor"));
    m_logo = new QPushButton(tr("Logo wählen …"));
    m_rueckgaengig = new QPushButton(tr("Rückgängig"));
    m_rueckgaengig->setObjectName(QStringLiteral("vorschlagRueckgaengig"));
    m_verwerfen = new QPushButton;
    m_verwerfen->setObjectName(QStringLiteral("vorschlagVerwerfen"));
    auto *zu = new QPushButton(tr("Schließen"));
    for (QPushButton *b : {m_uebernehmen, m_editor, m_logo, m_rueckgaengig, m_verwerfen, zu})
        b->setAutoDefault(false); // Eingabe übernimmt nichts aus Versehen
    k->addWidget(m_uebernehmen);
    k->addWidget(m_editor);
    k->addWidget(m_logo);
    m_video = new QPushButton(tr("Zur Videoausgabe"));
    m_video->setAutoDefault(false);
    connect(m_video, &QPushButton::clicked, this, [this] { qobject_cast<Hauptfenster *>(parentWidget())->oeffneVideo(); });
    k->addWidget(m_video);
    k->addWidget(m_rueckgaengig);
    k->addWidget(m_verwerfen);
    k->addStretch(1);
    k->addWidget(zu);
    r->addLayout(k);
    l->addLayout(r, 1);

    m_zeichner.setInterval(0);
    m_neuBreit.setInterval(200);
    m_neuBreit.setSingleShot(true);
    connect(&m_neuBreit, &QTimer::timeout, this, [this] {
        if (m_bildbreite != std::clamp((m_rolle->width() - 60) / 2, 240, 640))
            zeige();
    });
    connect(&m_zeichner, &QTimer::timeout, this, &VorschlagDialog::zeichneNaechstes);
    connect(m_liste, &QListWidget::currentRowChanged, this, &VorschlagDialog::zeige);
    connect(m_lang, &QCheckBox::toggled, this, &VorschlagDialog::zeige);
    connect(m_uebernehmen, &QPushButton::clicked, this, [this] { uebernimm(false); });
    connect(m_editor, &QPushButton::clicked, this, [this] { uebernimm(true); });
    connect(m_rueckgaengig, &QPushButton::clicked, this, [this] { tue(&AssistentAnbindung::nimmZurueck, tr("Rückgängig")); });
    connect(m_logo, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getOpenFileName(this, tr("Logo wählen"), QString(), tr("Bilder (*.png *.jpg *.jpeg *.bmp *.webp)"));
        QString f;
        if (!pfad.isEmpty() && !m_a.setzeLogo(gewaehlt(), pfad, &f))
            Systemmeldung::warning(this, tr("Logo wählen"), f);
    });
    connect(m_verwerfen, &QPushButton::clicked, this, [this] {
        const Videovorschlag *v = m_a.vorschlaege().finde(gewaehlt());
        if (!v)
            return;
        if (v->stand == Videovorschlag::Stand::Uebernommen
                ? Systemmeldung::bestaetige(this, tr("Aus der Liste nehmen"), tr("Die übernommene Vorlage bleibt. „Rückgängig“ geht danach nicht mehr."), tr("Aus der Liste nehmen"))
                : Systemmeldung::bestaetige(this, tr("Vorschlag verwerfen"), tr("Der Vorschlag „%1“ wird gelöscht.").arg(v->name), tr("Verwerfen")))
            m_a.verwirf(v->kennung);
    });
    connect(zu, &QPushButton::clicked, this, &QDialog::reject);
}

QString VorschlagDialog::gewaehlt() const
{
    const QListWidgetItem *i = m_liste->currentItem();
    return i ? i->data(Qt::UserRole).toString() : QString();
}

void VorschlagDialog::aktualisiere(const QString &kennung)
{
    const QString wahl = !kennung.isEmpty() && (gewaehlt().isEmpty() || kennung == gewaehlt() || !isVisible()) ? kennung : gewaehlt();
    {
        const QSignalBlocker sperre(m_liste);
        m_liste->clear();
        const auto &alle = m_a.vorschlaege().alle();
        for (qsizetype i = alle.size() - 1; i >= 0; --i) { // neueste oben
            const Videovorschlag &v = alle.at(i);
            auto *z = new QListWidgetItem(v.name + QLatin1Char('\n')
                                          + (v.stand == Videovorschlag::Stand::Uebernommen ? tr("übernommen") : tr("offen, %1").arg(v.zeit.toString(QStringLiteral("HH:mm")))));
            z->setData(Qt::UserRole, v.kennung);
            m_liste->addItem(z);
            if (v.kennung == wahl)
                m_liste->setCurrentItem(z);
        }
        if (!m_liste->currentItem() && m_liste->count())
            m_liste->setCurrentRow(0);
    }
    QStringList p;
    if (auto *f = qobject_cast<Hauptfenster *>(parentWidget())) {
        const auto &alle = f->veranstaltung().assistentProtokoll;
        for (std::size_t i = alle.size(); i > 0 && p.size() < 5; --i) {
            const Assistenteintrag &e = alle[i - 1];
            p << tr("%1: %2").arg(QDateTime::fromString(QString::fromStdString(e.zeitpunkt), Qt::ISODate).toString(QStringLiteral("dd.MM. HH:mm")),
                                  e.aktion == "übernommen" ? tr("durch Assistent vorgeschlagen, übernommen") : tr("Übernahme zurückgenommen"));
        }
    }
    m_protokoll->setText(p.isEmpty() ? QString() : tr("Protokoll") + QLatin1Char('\n') + p.join(QLatin1Char('\n')));
    zeige();
}

void VorschlagDialog::zeige()
{
    m_zeichner.stop();
    m_paare.clear();
    delete m_bilder->layout();
    qDeleteAll(m_bilder->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly));
    const Videovorschlag *v = m_a.vorschlaege().finde(gewaehlt());
    const bool offen = v && v->stand == Videovorschlag::Stand::Offen, frei = !m_a.nurAnsicht();
    for (QPushButton *b : {m_uebernehmen, m_editor, m_logo}) {
        b->setVisible(offen || !v);
        b->setEnabled(offen && frei);
    }
    m_rueckgaengig->setVisible(v && !offen);
    m_rueckgaengig->setEnabled(frei);
    m_verwerfen->setText(v && !offen ? tr("Aus der Liste nehmen") : tr("Verwerfen"));
    m_verwerfen->setEnabled(v && frei);
    m_lang->setVisible(v);
    m_ergebnis->setVisible(v && (!offen || v->vorlage.stil.logo.isEmpty()));
    m_video->setVisible(v && !offen);
    m_notiz->setVisible(v && !v->notiz.isEmpty());
    m_angaben->setVisible(v);
    if (!v) {
        m_name->setText(tr("Noch keine Vorschläge"));
        m_notiz->setVisible(true);
        m_notiz->setText(tr("Sobald der KI-Assistent einen Vorschlag anlegt, erscheint er hier."));
        return;
    }
    m_name->setText(v->name);
    m_notiz->setText(tr("Der Assistent schreibt: %1").arg(v->notiz));
    m_ergebnis->setText(offen ? tr("Die Vorlage hat noch kein eigenes Vereinslogo. Mit „Logo wählen …“ setzen Sie es ein, das graue Feld „LOGO“ ist nur ein Platzhalter.")
                              : tr("Übernommen. Die Zuschauer sehen noch das bisherige Aussehen. Zum Umstellen öffnen Sie die Videoausgabe und wählen dort unter „Vorlage“ die neue aus."));
    setzeTextrolle(m_ergebnis, offen ? Farbrolle::Hinweis : Farbrolle::Erfolg);
    m_vorher = std::make_shared<const Videovorlage>(v->fertigVorher());
    m_nachher = std::make_shared<const Videovorlage>(v->fertig());
    const QStringList u = vorschlagsunterschiede(*m_vorher, *m_nachher);
    static const QRegularExpression farbe(QStringLiteral("(#[0-9A-F]{6})\\b"));
    m_angaben->setText(u.isEmpty() ? tr("Noch kein Unterschied zur Grundlage.").toHtmlEscaped()
                                   : u.join(QLatin1Char('\n')).toHtmlEscaped().replace(farbe, QStringLiteral("<span style=\"background-color:\\1\">&nbsp;&nbsp;&nbsp;&nbsp;</span>&nbsp;\\1"))
                                         .replace(QLatin1Char('\n'), QLatin1String("<br>")));

    m_bildbreite = std::clamp((m_rolle->width() - 60) / 2, 240, 640);
    auto *g = new QGridLayout(m_bilder);
    int zeile = 0;
    for (const Videobild b : betroffeneEinblendungen(*m_vorher, *m_nachher)) {
        auto *titel = absatz(einblendungsname(b));
        QFont fett = titel->font();
        fett.setBold(true);
        titel->setFont(fett);
        g->addWidget(titel, zeile, 0, 1, 2);
        g->addWidget(absatz(tr("vorher"), Farbrolle::Gedaempft), zeile + 1, 0);
        g->addWidget(absatz(tr("nachher"), Farbrolle::Gedaempft), zeile + 1, 1);
        Bildpaar p{b, new QLabel, new QLabel};
        for (QLabel *x : {p.vorher, p.nachher})
            x->setFixedSize(m_bildbreite, m_bildbreite * 9 / 16);
        p.vorher->setAccessibleName(tr("%1 vorher").arg(einblendungsname(b)));
        p.nachher->setAccessibleName(tr("%1 nachher").arg(einblendungsname(b)));
        g->addWidget(p.vorher, zeile + 2, 0);
        g->addWidget(p.nachher, zeile + 2, 1);
        zeile += 3;
        m_paare << p;
    }
    g->setRowStretch(zeile, 1);
    g->setColumnStretch(2, 1);
    if (!m_paare.isEmpty())
        m_zeichner.start();
}

void VorschlagDialog::resizeEvent(QResizeEvent *e)
{
    QDialog::resizeEvent(e);
    m_neuBreit.start(); // erst zeichnen, wenn das Ziehen zu Ende ist
}

void VorschlagDialog::zeichneNaechstes()
{
    if (m_paare.isEmpty())
        return m_zeichner.stop();
    const Bildpaar p = m_paare.takeFirst();
    const double f = devicePixelRatioF();
    Vorschauwunsch w;
    w.einblendung = p.einblendung;
    w.langeNamen = m_lang->isChecked();
    const int breite = static_cast<int>(m_bildbreite * f);
    w.breite = std::max(breite, 640); // kleiner zeichnet die Vorschau nicht; verkleinert liest sich die Schrift ohnehin besser
    for (const auto &[ziel, vorlage] : {std::pair{p.vorher, m_vorher}, std::pair{p.nachher, m_nachher}}) {
        QPixmap bild = QPixmap::fromImage(vorlagenvorschau(vorlage, w).scaledToWidth(breite, Qt::SmoothTransformation));
        bild.setDevicePixelRatio(f);
        ziel->setPixmap(bild);
    }
}

void VorschlagDialog::tue(bool (AssistentAnbindung::*was)(const QString &, QString *), const QString &titel)
{
    if (QString f; !(m_a.*was)(gewaehlt(), &f))
        Systemmeldung::warning(this, titel, f);
}

void VorschlagDialog::uebernimm(bool imEditor)
{
    if (QString f; !m_a.uebernimm(gewaehlt(), imEditor, &f))
        Systemmeldung::warning(this, tr("Übernehmen"), f);
}

} // namespace tz
