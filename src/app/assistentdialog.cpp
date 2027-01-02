#include "assistentdialog.h"

#include "assistentanbindung.h"
#include "anzeigenamen.h"
#include "assistenteinrichtung.h"
#include "assistentschutz.h"
#include "gestaltung.h"
#include "hauptfenster.h"
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "videoausgabe.h"
#include "vorlagenprobe.h"
#include "kern/begriffe.h"
#include "assistent/bruecke.h"

#include <QCheckBox>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QJsonArray>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScreen>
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

QString claudeEnde()
{
#if defined(Q_OS_WIN)
    return AssistentDialog::tr("Beenden Sie Claude ganz: unten rechts neben der Uhr mit der rechten Maustaste auf das Symbol von Claude klicken und dort beenden.");
#elif defined(Q_OS_MACOS)
    return AssistentDialog::tr("Beenden Sie Claude ganz: in Claude die Tasten Befehl und Q drücken.");
#else
    return AssistentDialog::tr("Beenden Sie Claude ganz, über das Menü von Claude. Nur das Fenster zu schließen genügt oft nicht.");
#endif
}

// Tasten und „ganz beenden“ laut learn.chatgpt.com/docs/reference/commands und …/enterprise/manage-app-updates.
QString chatgptEnde()
{
#if defined(Q_OS_MACOS)
    return AssistentDialog::tr("Beenden Sie die ChatGPT-App ganz: dort die Tasten Befehl und Q drücken.");
#else
    return AssistentDialog::tr("Beenden Sie die ChatGPT-App ganz: dort die Tasten Strg und Q drücken.");
#endif
}

} // namespace

// --- Einrichtung ------------------------------------------------------------------

// Ob ein KI-Programm Tanzturnier kennt, über alle seine Einstellungsdateien.
struct AssistentDialog::Programmstand {
    bool vorhanden = false, drin = false, anders = false, unlesbar = false, fremd = false, irgendwo = false;
};

AssistentDialog::AssistentDialog(AssistentAnbindung &a, QWidget *eltern) : QDialog(eltern), m_a(a)
{
    setObjectName(QStringLiteral("assistentdialog"));
    setWindowTitle(tr("KI-Assistent"));
    setMinimumWidth(560);
    resize(660, 560);
    // Rollbar, damit alles auch auf einen Bildschirm mit 768 Zeilen passt; „Schließen“ bleibt stehen.
    auto *aussen = new QVBoxLayout(this);
    aussen->setContentsMargins(0, 0, 0, 0);
    auto *rolle = new QScrollArea;
    rolle->setFrameShape(QFrame::NoFrame);
    rolle->setWidgetResizable(true);
    rolle->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *inhalt = new QWidget;
    rolle->setWidget(inhalt);
    m_rolle = rolle;
    m_inhalt = inhalt;
    aussen->addWidget(rolle, 1);
    auto *l = new QVBoxLayout(inhalt);
    baueEinleitung(l);
    l->addWidget(baueBereiche());
    l->addWidget(baueEinrichtung());
    l->addWidget(baueLoslegen());
    l->addStretch(1);

    auto *zu = new QDialogButtonBox(QDialogButtonBox::Close);
    zu->button(QDialogButtonBox::Close)->setText(tr("Schließen"));
    connect(zu, &QDialogButtonBox::rejected, this, &QDialog::reject);
    m_unten = zu;
    auto *unten = new QHBoxLayout;
    unten->setContentsMargins(abstand::kMittel, 0, abstand::kMittel, abstand::kMittel);
    unten->addWidget(zu);
    aussen->addLayout(unten);

    connect(m_an, &QCheckBox::toggled, this, &AssistentDialog::uebernimm);
    connect(m_bilder, &QCheckBox::toggled, this, &AssistentDialog::uebernimm);
    connect(m_hilfe, &QCheckBox::toggled, this, &AssistentDialog::uebernimm);
    connect(m_vorbereitung, &QCheckBox::toggled, this, &AssistentDialog::uebernimm);
    connect(m_video, &QCheckBox::toggled, this, &AssistentDialog::uebernimm);
    connect(m_verbinden, &QPushButton::clicked, this, &AssistentDialog::verbindeClaude);
    connect(m_entfernen, &QPushButton::clicked, this, &AssistentDialog::entferneClaude);
    connect(m_verbindenChatgpt, &QPushButton::clicked, this, &AssistentDialog::verbindeChatgpt);
    connect(m_entfernenChatgpt, &QPushButton::clicked, this, &AssistentDialog::entferneChatgpt);
    connect(m_wieder, &QPushButton::clicked, this, [this] { m_a.zugang().erlaubeWieder(); aktualisiere(); });
    connect(&m_a, &AssistentAnbindung::geaendert, this, &AssistentDialog::aktualisiere);
    aktualisiere();
}

void AssistentDialog::baueEinleitung(QVBoxLayout *l)
{
    l->addWidget(absatz(tr("Claude oder ChatGPT auf diesem Rechner kann Ihnen bei Tanzturnier helfen. Sie schreiben dort, was Sie möchten. Der Assistent macht nur Vorschläge: Übernehmen können nur Sie, hier im Programm.")));
    m_an = new QCheckBox(tr("KI-Assistent erlauben"));
    m_an->setObjectName(QStringLiteral("assistentAn"));
    l->addWidget(m_an);
    l->addWidget(absatz(tr("Was Sie dort schreiben und was der Assistent hier nachsieht, geht über das Internet an den Anbieter des KI-Programms. Namen, Startnummern, Wertungen und Plätze gibt Tanzturnier nicht heraus. "
                           "Schreiben Sie dort auch selbst keine Namen hinein.")));
    auto *mehr = new QToolButton;
    mehr->setObjectName(QStringLiteral("assistentMehr"));
    mehr->setText(tr("Mehr zu Datenschutz und Kosten"));
    mehr->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    mehr->setArrowType(Qt::RightArrow);
    mehr->setAutoRaise(true);
    mehr->setCheckable(true);
    l->addWidget(mehr, 0, Qt::AlignLeft);
    auto *genauer = new QWidget;
    genauer->setObjectName(QStringLiteral("assistentGenauer"));
    auto *g = new QVBoxLayout(genauer);
    g->setContentsMargins(abstand::kWeit, 0, 0, 0);
    g->addWidget(absatz(tr("Der Anbieter ist bei Claude Anthropic, bei ChatGPT OpenAI. Der Assistent liest zum Beispiel Startgruppe, Klasse, Regelwerk, Beginn und Runde der Turniere, den Zeitplan, die Größe der Flächen, "
                           "die Zahl der Paare und Zettel, Meldungen des Programms ohne Namen und die Farben einer Vorlage. Vereinsnamen sieht er nur, wenn sie in einem Logo stehen und Sie ihm die Logos zeigen. "
                           "Vorschaubilder zeigen erfundene Namen.")));
    g->addWidget(absatz(tr("Was Sie selbst in das KI-Programm tippen, kann Tanzturnier nicht schützen. Löschen Sie Namen, Telefonnummern und E-Mail-Adressen aus einer Ausschreibung, bevor Sie sie dort einfügen.")));
    g->addWidget(absatz(tr("Wertungen, Auslosung und Ergebnisse kann der Assistent nie ändern. Tanzturnier berechnet nichts dafür; ob das KI-Programm etwas kostet, hängt von Ihrem Konto dort ab.")));
    genauer->hide();
    l->addWidget(genauer);
    connect(mehr, &QToolButton::toggled, this, [this, mehr, genauer](bool auf) {
        mehr->setArrowType(auf ? Qt::DownArrow : Qt::RightArrow);
        genauer->setVisible(auf);
        passeHoeheAn();
    });
}

QWidget *AssistentDialog::baueBereiche()
{
    auto *bereiche = new QGroupBox(tr("1. Was soll er für Sie tun?"));
    m_bereiche = bereiche;
    auto *f = new QVBoxLayout(bereiche);
    const auto aufgabe = [f](const QString &titel, const char *name, const QString &erklaerung) {
        auto *c = new QCheckBox(titel);
        c->setObjectName(QLatin1String(name));
        c->setAccessibleDescription(erklaerung);
        f->addWidget(c);
        auto *t = absatz(erklaerung, Farbrolle::Gedaempft);
        t->setContentsMargins(abstand::kWeit, 0, 0, abstand::kKlein);
        f->addWidget(t);
        return c;
    };
    m_hilfe = aufgabe(tr("Fragen beantworten"), "assistentHilfe", tr("Zum Beispiel: „Warum kann ich die Runde nicht starten?“ Er liest dafür die Anleitung und den Stand der Turniere."));
    m_vorbereitung = aufgabe(tr("Turniere und Zeitplan vorschlagen"), "assistentVorbereitung",
                             tr("Sie kopieren den Text der Ausschreibung ohne Namen in das KI-Programm. Turniere, die schon in der ESV des DTV stehen, laden Sie bitte von dort; dann hilft er nur beim Zeitplan."));
    m_video = aufgabe(tr("Videoeinblendungen gestalten"), "assistentVideo",
                      tr("Er entwirft neue Vorlagen mit Farben, Schriften und Anordnung. Zum Beispiel: „Mach mir eine Vorlage in Rot und Weiß, Logo rechts.“"));
    m_bilder = new QCheckBox(tr("Er darf dabei unsere Logos und Bilder sehen (sie gehen dann ins Internet)"));
    m_bilder->setObjectName(QStringLiteral("assistentBilder"));
    m_bilder->setToolTip(tr("Damit kann er die Farben auf Ihr Logo abstimmen."));
    auto *b = new QHBoxLayout;
    b->setContentsMargins(abstand::kWeit, 0, 0, 0);
    b->addWidget(m_bilder);
    f->addLayout(b);
    auto *ohne = absatz(tr("Nicht nötig: Er kann das Logo auch so anordnen, sieht dann aber nur ein graues Feld."), Farbrolle::Gedaempft);
    ohne->setContentsMargins(2 * abstand::kWeit, 0, 0, 0);
    f->addWidget(ohne);
    return bereiche;
}

QPushButton *AssistentDialog::baueAngabenKnopf()
{
    auto *andere = new QPushButton(tr("Angaben kopieren"));
    auto *menue = new QMenu(andere);
    const QString programm = einrichtung::programmort().pfad;
    menue->addAction(tr("Befehl für Claude Code kopieren"), this, [this, programm] {
        QGuiApplication::clipboard()->setText(einrichtung::claudeCodeBefehl(programm));
        m_andere->setText(tr("Der Befehl für Claude Code liegt in der Zwischenablage. Fügen Sie ihn im Terminal ein."));
    });
    menue->addAction(tr("Angaben für andere Programme kopieren"), this, [this, programm] {
        QGuiApplication::clipboard()->setText(einrichtung::eintragstext(programm));
        m_andere->setText(tr("Die Angaben liegen in der Zwischenablage. Fügen Sie sie in Ihrem KI-Programm dort ein, wo es nach einem lokalen „MCP-Server“ fragt."));
    });
    andere->setMenu(menue);
    return andere;
}

QWidget *AssistentDialog::baueEinrichtung()
{
    auto *einrichten = new QGroupBox(tr("2. KI-Programm verbinden (einmalig)"));
    m_einrichtung = einrichten;
    auto *e = new QVBoxLayout(einrichten);
    m_ort = absatz(QString(), Farbrolle::Wartet);
    e->addWidget(m_ort);
    m_claude = absatz(QString());
    m_verbinden = new QPushButton(tr("Mit Claude Desktop verbinden …"));
    m_verbinden->setObjectName(QStringLiteral("assistentVerbinden"));
    m_entfernen = new QPushButton(tr("Aus Claude Desktop entfernen"));
    auto *andere = baueAngabenKnopf();
    // Je Programm eine Zeile: links der Stand, rechts der Knopf.
    const auto zeile = [e](QLabel *text, std::initializer_list<QPushButton *> knoepfe) {
        auto *z = new QHBoxLayout;
        z->addWidget(text, 1);
        for (QPushButton *k : knoepfe)
            z->addWidget(k);
        e->addLayout(z);
    };
    zeile(m_claude, {m_verbinden, m_entfernen});
    m_chatgpt = absatz(QString());
    m_chatgpt->setObjectName(QStringLiteral("assistentChatgptText"));
    m_chatgpt->setTextInteractionFlags(Qt::TextSelectableByMouse); // darin kann der Befehl zum Abschreiben stehen
    m_verbindenChatgpt = new QPushButton(tr("Mit ChatGPT verbinden …"));
    m_verbindenChatgpt->setObjectName(QStringLiteral("assistentVerbindenChatgpt"));
    m_entfernenChatgpt = new QPushButton(tr("Aus ChatGPT entfernen"));
    m_entfernenChatgpt->setObjectName(QStringLiteral("assistentEntfernenChatgpt"));
    zeile(m_chatgpt, {m_verbindenChatgpt, m_entfernenChatgpt});
    m_andere = absatz(tr("Ein anderes KI-Programm, etwa Claude Code"));
    zeile(m_andere, {andere});
    return einrichten;
}

QWidget *AssistentDialog::baueLoslegen()
{
    auto *stand = new QGroupBox(tr("3. Loslegen"));
    m_loslegen = stand;
    auto *s = new QVBoxLayout(stand);
    m_stand = absatz(QString());
    m_stand->setObjectName(QStringLiteral("assistentStand"));
    s->addWidget(m_stand);
    m_wieder = new QPushButton(tr("Verbindungen wieder erlauben"));
    s->addWidget(m_wieder, 0, Qt::AlignLeft);
    m_trennen = new QPushButton(tr("Verbindung trennen"));
    connect(m_trennen, &QPushButton::clicked, this, [this] { m_a.zugang().trenneAlle(); });
    s->addWidget(m_trennen, 0, Qt::AlignLeft);
    return stand;
}

template <class Lesen> AssistentDialog::Programmstand AssistentDialog::programmstand(const QStringList &dateien, Lesen lies)
{
    using E = einrichtung::Eintrag;
    Programmstand s;
    s.vorhanden = s.drin = !dateien.isEmpty();
    for (const QString &d : dateien) {
        const E x = lies(d);
        s.drin &= x == E::Vorhanden;
        s.anders |= x == E::AndererOrt;
        s.irgendwo |= x == E::Vorhanden || x == E::AndererOrt;
        s.unlesbar |= x == E::Unlesbar;
        s.fremd |= x == E::Fremdform;
    }
    return s;
}

void AssistentDialog::aktualisiere()
{
    m_fuellt = true;
    const Assistentrechte r = m_a.rechte();
    m_an->setChecked(r.an);
    m_bilder->setChecked(r.bilder);
    m_hilfe->setChecked(r.hilfe >= Assistentstufe::Lesen);
    m_vorbereitung->setChecked(r.vorbereitung >= Assistentstufe::Vorschlagen);
    m_video->setChecked(r.video >= Assistentstufe::Vorschlagen);
    m_bereiche->setVisible(r.an);
    m_einrichtung->setVisible(r.an);
    m_loslegen->setVisible(r.an);
    m_bilder->setEnabled(r.video != Assistentstufe::Aus);

    const auto ort = einrichtung::programmort();
    m_ort->setText(ort.hinweis);
    m_ort->setVisible(!ort.hinweis.isEmpty());
    const Programmstand claude = programmstand(einrichtung::claudeDateien(), [&](const QString &d) { return einrichtung::eintrag(d, ort.pfad); });
    const Programmstand chatgpt = programmstand(einrichtung::chatgptDateien(), [&](const QString &d) { return einrichtung::chatgptEintrag(d, ort.pfad); });
    zeigeClaude(claude, ort);
    zeigeChatgpt(chatgpt, ort);
    const auto [t, rolle] = naechsterSchritt(claude, chatgpt);
    m_stand->setText(t);
    setzeTextrolle(m_stand, rolle);
    m_wieder->setVisible(r.an && m_a.zugang().gesperrt());
    m_trennen->setVisible(r.an && !m_a.zugang().verbundene().isEmpty());
    m_fuellt = false;
    passeHoeheAn();
}

void AssistentDialog::zeigeClaude(const Programmstand &x, const einrichtung::Programmort &ort)
{
    m_claude->setText(!x.vorhanden      ? tr("Claude Desktop ist auf diesem Rechner nicht eingerichtet. Installieren Sie es von claude.ai/download, starten Sie es einmal und öffnen Sie dann dieses Fenster neu.")
                      : x.unlesbar      ? tr("Die Einstellungsdatei von Claude Desktop ist nicht lesbar. Tanzturnier ändert sie deshalb nicht.")
                      : x.drin          ? tr("Claude Desktop ist eingerichtet.")
                      : x.anders        ? tr("Claude Desktop kennt Tanzturnier noch von einem anderen Ort. Verbinden Sie es neu.")
                                        : tr("Claude Desktop ist noch nicht verbunden."));
    m_verbinden->setEnabled(x.vorhanden && !x.unlesbar && !x.drin && ort.hinweis.isEmpty());
    m_verbinden->setVisible(!x.drin);
    m_entfernen->setVisible(x.irgendwo);
}

void AssistentDialog::zeigeChatgpt(const Programmstand &x, const einrichtung::Programmort &ort)
{
    const QString nurApp = tr("Es muss die App auf diesem Rechner sein, nicht ChatGPT im Browser oder auf dem Handy.");
    m_chatgpt->setText(!x.vorhanden      ? tr("ChatGPT ist auf diesem Rechner nicht eingerichtet. Installieren Sie die App von chatgpt.com/download, melden Sie sich dort an und öffnen Sie dann dieses Fenster neu.") + QLatin1Char(' ') + nurApp
                       : x.unlesbar      ? tr("Die Einstellungsdatei von ChatGPT ist nicht lesbar oder enthält einen Schreibfehler. Tanzturnier ändert sie deshalb nicht.")
                       : x.fremd         ? tr("Die Einstellungsdatei von ChatGPT ist so geschrieben, dass Tanzturnier sie nicht sicher ändern kann. Tragen Sie es in der ChatGPT-App selbst ein, dort unter „Settings“, „MCP servers“, „Add server“: "
                                              "Name „tanzturnier“, Art „STDIO“, Argument „%1“, Befehl:\n%2").arg(QLatin1String(assistent::kSchalter), QDir::toNativeSeparators(ort.pfad))
                       : x.drin          ? tr("ChatGPT ist eingerichtet.")
                       : x.anders        ? tr("ChatGPT kennt Tanzturnier, aber der Eintrag ist abgeschaltet oder gehört zu einem anderen Ort. Verbinden Sie es neu.")
                                         : tr("ChatGPT ist noch nicht verbunden.") + QLatin1Char(' ') + nurApp);
    m_verbindenChatgpt->setEnabled(x.vorhanden && !x.unlesbar && !x.fremd && !x.drin && ort.hinweis.isEmpty());
    m_verbindenChatgpt->setVisible(!x.drin);
    m_entfernenChatgpt->setVisible(x.irgendwo);
}

// Was unter „Loslegen“ steht: der nächste Schritt für den Anwender.
std::pair<QString, Farbrolle> AssistentDialog::naechsterSchritt(const Programmstand &claude, const Programmstand &chatgpt) const
{
    const assistent::Zugang &zugang = m_a.zugang();
    if (m_a.rechte().an && zugang.gesperrt())
        return {tr("Sie haben eine Verbindung abgelehnt oder getrennt. Bis Sie es wieder erlauben, kommt keine neue Rückfrage."), Farbrolle::Wartet};
    if (!zugang.anfragen().isEmpty())
        return {tr("Ein KI-Programm wartet auf Ihre Antwort. Die Rückfrage steht in einem eigenen Fenster."), Farbrolle::Wartet};
    if (const QStringList da = zugang.verbundene(); !da.isEmpty())
        return {verbundenText(da), Farbrolle::Erfolg};
    if (!claude.drin && !chatgpt.drin && (claude.vorhanden || chatgpt.vorhanden))
        return {tr("Noch nicht verbunden. Zuerst Schritt 2: das KI-Programm verbinden."), Farbrolle::Keine};
    return {neustartText(claude, chatgpt), Farbrolle::Keine};
}

QString AssistentDialog::verbundenText(const QStringList &da) const
{
    QString t = tr("Verbunden: %1").arg(da.join(QStringLiteral(", "))) + QLatin1Char('\n');
    if (!m_a.veranstaltungOffen())
        t += tr("Öffnen Sie jetzt die Veranstaltung, um die es geht.");
    else if (!m_hilfe->isChecked() && !m_vorbereitung->isChecked() && !m_video->isChecked())
        t += tr("Setzen Sie oben bei 1. mindestens einen Haken, sonst kann der Assistent nichts für Sie tun.");
    else
        t += tr("Schreiben Sie jetzt im KI-Programm, was Sie möchten, und nennen Sie dabei „Tanzturnier“.");
    if (m_a.veranstaltungOffen() && m_vorbereitung->isChecked())
        t += QLatin1Char('\n') + tr("Zur Ausschreibung schreiben Sie dazu, mit wie vielen Paaren Sie je Turnier rechnen; eine Schätzung genügt. Löschen Sie vorher Namen und Telefonnummern.");
    if (m_a.veranstaltungOffen() && (m_vorbereitung->isChecked() || m_video->isChecked()))
        t += QLatin1Char('\n') + tr("Seine Vorschläge finden Sie hier in Tanzturnier unter „Hilfe → Vorschläge des Assistenten …“.");
    return t;
}

QString AssistentDialog::neustartText(const Programmstand &claude, const Programmstand &chatgpt)
{
    const QString ende = claude.drin == chatgpt.drin ? tr("Beenden Sie das KI-Programm ganz. Nur das Fenster zu schließen genügt oft nicht.") : claude.drin ? claudeEnde() : chatgptEnde();
    return tr("Fast fertig. So geht es weiter:") + QStringLiteral("\n1. ") + ende + QStringLiteral("\n2. ") + tr("Öffnen Sie es wieder.") + QStringLiteral("\n3. ")
        + tr("Tanzturnier fragt, ob es sich verbinden darf. Klicken Sie auf „Zulassen“. Kommt keine Frage, schreiben Sie im KI-Programm etwas zu Tanzturnier.");
}

void AssistentDialog::passeHoeheAn()
{
    for (QWidget *w : findChildren<QWidget *>()) // auch in den Feldern, sonst zählt der alte Text
        w->updateGeometry();
    if (const int h = wunschhoehe(); height() < h)
        resize(width(), h);
}

// So hoch wie der Inhalt, aber nicht höher als der Bildschirm; der Rest lässt sich rollen.
int AssistentDialog::wunschhoehe() const
{
    m_inhalt->layout()->activate();
    layout()->activate();
    const int h = m_inhalt->layout()->totalHeightForWidth(width()) + m_unten->sizeHint().height() + 11 + layout()->spacing();
    const int platz = screen() ? screen()->availableGeometry().height() - 60 : h; // Titelleiste
    return std::min(h, std::max(400, platz));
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
        resize(width(), wunschhoehe());
}

void AssistentDialog::uebernimm()
{
    if (m_fuellt)
        return;
    Assistentrechte r = m_a.rechte();
    r.an = m_an->isChecked();
    r.bilder = m_bilder->isChecked();
    // Nur was der Anwender umgestellt hat: Kein anderer Haken darf eine Stufe nebenbei anheben.
    const auto stufe = [](Assistentstufe &x, const QCheckBox *c, Assistentstufe an) {
        if (c->isChecked() != (x >= an))
            x = c->isChecked() ? an : Assistentstufe::Aus;
    };
    stufe(r.hilfe, m_hilfe, Assistentstufe::Lesen);
    stufe(r.vorbereitung, m_vorbereitung, Assistentstufe::Vorschlagen);
    stufe(r.video, m_video, Assistentstufe::Vorschlagen);
    if (QString f; !m_a.setzeRechte(r, true, &f))
        Systemmeldung::warning(this, tr("KI-Assistent"), f);
}

// Auf kleinen Bildschirmen läge der nächste Schritt sonst unter dem Rand.
void AssistentDialog::zeigeSchritt3()
{
    QTimer::singleShot(0, this, [this] { m_rolle->ensureWidgetVisible(m_loslegen); });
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
    zeigeSchritt3();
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
    zeigeSchritt3();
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

static QStringList stilunterschiede(const Vorlagenstil &a, const Vorlagenstil &b)
{
    QStringList u;
    const auto farbe = [&](const QString &was, const QColor &a, const QColor &b) {
        if (a != b)
            u << VorschlagDialog::tr("%1: %2 statt %3").arg(was, farbtext(b), farbtext(a));
    };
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
    return u;
}

// Texte, die es schon gibt: mitgelieferte und die der Grundlage.
static QSet<QString> bekannteTexte(const Videovorlage &vorher)
{
    QSet<QString> alteTexte;
    for (const Videobild x : vorlagenEinblendungen())
        for (const Vorlagenelement &e : elementlayout(x).elemente)
            alteTexte << e.text;
    for (const Vorlagenlayout &l : vorher.layouts)
        for (const Vorlagenelement &e : l.elemente)
            alteTexte << e.text;
    return alteTexte;
}

// `texte` sammelt, was neu zu lesen ist.
static QString layoutunterschied(Videobild x, const Vorlagenlayout &alt, const Vorlagenlayout &n, const QSet<QString> &alteTexte, QStringList &texte)
{
    QList<Vorlagenelement> rest = alt.elemente;
    qsizetype neu = 0;
    for (const Vorlagenelement &e : n.elemente) {
        neu += rest.removeOne(e) ? 0 : 1;
        if (!e.text.isEmpty() && !alteTexte.contains(e.text) && !texte.contains(e.text))
            texte << e.text;
    }
    return neu || !rest.isEmpty() ? VorschlagDialog::tr("%1: %2 von %3 Elementen neu oder geändert").arg(einblendungsname(x)).arg(neu).arg(n.elemente.size())
                                 : VorschlagDialog::tr("%1: andere Anordnung").arg(einblendungsname(x));
}

QStringList vorschlagsunterschiede(const Videovorlage &vorher, const Videovorlage &nachher)
{
    QStringList u = stilunterschiede(vorher.stil, nachher.stil);
    const QSet<QString> alteTexte = bekannteTexte(vorher);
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
        if (*n != alt)
            u << layoutunterschied(x, alt, *n, alteTexte, texte);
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

// --- Vorbereitung ----------------------------------------------------------------

static QString sicher(const QString &t) { return t.toHtmlEscaped(); }
static QString kopf(const QString &t) { return QStringLiteral("<h3>%1</h3>").arg(sicher(t)); }
static QString tagtext(const QString &iso) { return QLocale(anzeigeLocale()).toString(QDate::fromString(iso, Qt::ISODate), QStringLiteral("ddd dd.MM.yyyy")); }
static QString oderStrich(const QString &t) { return t.isEmpty() ? QStringLiteral("–") : t; }

static QString tabellenzeile(const QStringList &felder, const char *art = "td")
{
    QString s = QStringLiteral("<tr>");
    for (const QString &f : felder)
        s += QStringLiteral("<%1 align=\"left\" valign=\"top\" style=\"padding:2px 14px 2px 0\">%2</%1>").arg(QLatin1String(art), sicher(f));
    return s + QStringLiteral("</tr>");
}

// Spalten, in denen nirgends etwas steht, fallen weg.
static QString tabelle(QStringList spalten, QList<QStringList> zeilen)
{
    for (qsizetype i = spalten.size() - 1; i >= 0; --i)
        if (std::all_of(zeilen.cbegin(), zeilen.cend(), [i](const QStringList &z) { return z.at(i).isEmpty() || z.at(i) == QStringLiteral("–"); })) {
            spalten.removeAt(i);
            for (QStringList &z : zeilen)
                z.removeAt(i);
        }
    QString s = QStringLiteral("<table cellspacing=\"0\">") + tabellenzeile(spalten, "th");
    for (const QStringList &z : std::as_const(zeilen))
        s += tabellenzeile(z);
    return s + QStringLiteral("</table>");
}

static QString punkteliste(const QString &titel, const QStringList &l, Farbrolle rolle)
{
    if (l.isEmpty())
        return {};
    QString s = QStringLiteral("<h3 style=\"color:%1\">%2</h3><ul>").arg(farbe(rolle).name(), sicher(titel));
    for (const QString &t : l)
        s += QStringLiteral("<li>%1</li>").arg(sicher(t));
    return s + QStringLiteral("</ul>");
}

static QStringList befunde(const Vorbereitungsprobe &p, Vorbereitungsbefund::Art a)
{
    QStringList l;
    for (const Vorbereitungsbefund &b : p.befunde)
        if (b.art == a)
            l << (b.wer.isEmpty() ? QString() : b.wer + QStringLiteral(": ")) + b.text + (b.fundstelle.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(b.fundstelle));
    return l;
}

// Solange der Vorschlag offen ist: was die Prüfung ergab.
static QString pruefungsteil(const Vorbereitungsvorschlag &x, const Vorbereitungsprobe &p)
{
    using Art = Vorbereitungsbefund::Art;
    QString s;
    if (p.fehler.isEmpty())
        s += QStringLiteral("<p>%1</p>").arg(sicher(VorschlagDialog::tr("Vergleichen Sie alles mit der Ausschreibung. Ob der Assistent eine Klasse oder eine Uhrzeit verwechselt hat, kann Tanzturnier nicht erkennen. "
                                                                         "„Übernehmen“ legt alles auf einmal an; was schon da ist, bleibt unverändert.")));
    s += punkteliste(VorschlagDialog::tr("So nicht zu übernehmen"), p.fehler, Farbrolle::Fehler);
    s += punkteliste(VorschlagDialog::tr("Verstößt gegen das Regelwerk"), befunde(p, Art::Verstoss), Farbrolle::Fehler);
    QStringList fragen;
    for (const QJsonValue &f : x.inhalt["offene_fragen"].toArray())
        fragen << saubererText(f.toString(), 300);
    s += punkteliste(VorschlagDialog::tr("Offene Fragen des Assistenten"), fragen, Farbrolle::Wartet);
    s += punkteliste(VorschlagDialog::tr("Fehlt oder ist unklar"), befunde(p, Art::Unklar), Farbrolle::Wartet);
    s += punkteliste(VorschlagDialog::tr("Hinweise"), befunde(p, Art::Hinweis), Farbrolle::Gedaempft);
    return s;
}

// Was die Kürzel heißen, jedes einmal. Bewusst keine Struktur und kein anonymer Namensraum mitten in der Datei: Damit
// meldete lupdate aus Qt 6.8 für die Klassen danach „unknown namespace“ (Test uebersetzungskontexte).
static void merke(QStringList &legende, const QString &kurz, const QString &lang)
{
    if (const QString x = kurz + QStringLiteral(" = ") + lang; !kurz.isEmpty() && !lang.isEmpty() && kurz != lang && !legende.contains(x))
        legende << x;
}

static void merkeTurnierform(QStringList &legende, const Veranstaltung &stand, const QJsonValue &t)
{
    const auto it = std::find_if(stand.turniere.begin(), stand.turniere.end(), [id = t["id"].toInt()](const Turnier &y) { return y.id == id; });
    const Wettbewerbsart *wa = it == stand.turniere.end() ? nullptr : regelnDesTurniers(stand, *it).wettbewerbsart(it->wettbewerbsart);
    if (wa)
        for (const Turnierform &form : wa->turnierformen)
            if (form.kuerzel == it->turnierform)
                merke(legende, t["turnierform"].toString(), kernText(form.name));
}

static QString tanzliste(QStringList &legende, const QJsonArray &l)
{
    QStringList taenze;
    for (const QJsonValue &tanz : l) {
        const QString lang = kernText(tanz.toString()), kurz = QString::fromStdString(tanzkuerzel(tanz.toString().toStdString()));
        taenze << (kurz.isEmpty() ? lang : kurz);
        merke(legende, kurz, lang);
    }
    return taenze.join(QStringLiteral(", "));
}

static QString flaechenkuerzel(const Veranstaltung &stand, int id)
{
    const auto it = std::find_if(stand.flaechen.begin(), stand.flaechen.end(), [id](const Flaeche &f) { return f.id == id; });
    return it == stand.flaechen.end() ? QStringLiteral("–") : QString::fromStdString(it->kuerzel);
}

static QString turnierteil(const Veranstaltung &stand, const QJsonArray &l)
{
    QList<QStringList> z;
    QStringList legende;
    for (const QJsonValue &t : l) {
        merkeTurnierform(legende, stand, t);
        const QString taenze = tanzliste(legende, t["taenze"].toArray());
        QStringList was{t["startgruppe"].toString(), t["startklasse"].toString(), t["turnierart"].toString()};
        was.removeAll(QString());
        z << QStringList{tagtext(t["datum"].toString()), oderStrich(t["uhrzeit"].toString()), was.join(QLatin1Char(' ')), oderStrich(t["titel"].toString()), t["turnierform"].toString(), taenze,
                    flaechenkuerzel(stand, t["flaeche"].toInt()), t["erwartetePaare"].toInt() ? QString::number(t["erwartetePaare"].toInt()) : QStringLiteral("–"), oderStrich(t["zulassung"].toString())};
    }
    QString s = kopf(VorschlagDialog::tr("Neue Turniere (%1)").arg(l.size()))
        + tabelle({VorschlagDialog::tr("Tag"), VorschlagDialog::tr("Beginn"), VorschlagDialog::tr("Turnier"), VorschlagDialog::tr("Eigener Titel"), VorschlagDialog::tr("Form"), VorschlagDialog::tr("Tänze"),
                   VorschlagDialog::tr("Fläche"), VorschlagDialog::tr("Erwartete Paare"), VorschlagDialog::tr("Zulassung")}, z);
    if (!legende.isEmpty())
        s += QStringLiteral("<p style=\"color:%1\">%2</p>").arg(farbe(Farbrolle::Gedaempft).name(), sicher(legende.join(QStringLiteral(", "))));
    return s;
}

static QString flaechenteil(const QJsonArray &l)
{
    QList<QStringList> z;
    const QLocale o = anzeigeLocale();
    for (const QJsonValue &t : l)
        z << QStringList{t["kuerzel"].toString(), oderStrich(t["belag"].toString()), t["laenge"].toDouble() > 0 ? QStringLiteral("%1 × %2 m").arg(o.toString(t["laenge"].toDouble()), o.toString(t["breite"].toDouble())) : QStringLiteral("–"),
                    t["maxPaare"].toInt() ? QString::number(t["maxPaare"].toInt()) : QStringLiteral("–")};
    return kopf(VorschlagDialog::tr("Neue Flächen (%1)").arg(l.size()))
        + tabelle({VorschlagDialog::tr("Kürzel"), VorschlagDialog::tr("Belag"), VorschlagDialog::tr("Größe"), VorschlagDialog::tr("Höchstens Paare zugleich")}, z);
}

static QString zeitplanteil(const Vorbereitungstag &t)
{
    QList<QStringList> z;
    const auto uhr = [](const std::string &iso) { return iso.size() >= 16 ? QString::fromStdString(iso.substr(11, 5)) : QStringLiteral("–"); };
    for (const Vorbereitungszeile &y : t.zeilen)
        z << QStringList{uhr(y.beginn), uhr(y.ende), y.titel, y.paare ? (y.erwartet ? VorschlagDialog::tr("etwa %1") : QStringLiteral("%1")).arg(y.paare) : QString(), y.runden};
    return kopf((t.ergaenzt ? VorschlagDialog::tr("Zeitplan %1, Fläche %2, hinter dem vorhandenen Plan") : VorschlagDialog::tr("Zeitplan %1, Fläche %2")).arg(tagtext(t.tag), t.flaeche))
        + tabelle({VorschlagDialog::tr("Von"), VorschlagDialog::tr("Bis"), VorschlagDialog::tr("Was"), VorschlagDialog::tr("Paare"), VorschlagDialog::tr("Runden")}, z);
}

QString vorbereitungsseite(const Veranstaltung &v, const Vorbereitungsvorschlag &x, const Vorbereitungsprobe &p)
{
    const bool offen = x.stand == Vorbereitungsvorschlag::Stand::Offen;
    QString s = offen ? pruefungsteil(x, p) : QString();
    const QJsonObject neu = offen ? (p.fehler.isEmpty() ? zugangAus(p) : QJsonObject()) : x.zugang;
    if (const QJsonArray l = neu["turniere"].toArray(); !l.isEmpty())
        s += turnierteil(offen ? p.danach : v, l);
    if (const QJsonArray l = neu["flaechen"].toArray(); !l.isEmpty())
        s += flaechenteil(l);
    if (offen)
        for (const Vorbereitungstag &t : p.tage)
            s += zeitplanteil(t);
    return s;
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

    QVBoxLayout *r = baueAngaben();
    r->addLayout(baueKnoepfe());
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
    connect(m_logo, &QPushButton::clicked, this, &VorschlagDialog::waehleLogo);
    connect(m_verwerfen, &QPushButton::clicked, this, &VorschlagDialog::verwirf);
}

QVBoxLayout *VorschlagDialog::baueAngaben()
{
    auto *r = new QVBoxLayout;
    m_name = absatz(QString());
    m_name->setFont(schrift(m_name->font(), Schriftstufe::Titel, true));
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
    return r;
}

QHBoxLayout *VorschlagDialog::baueKnoepfe()
{
    auto *k = new QHBoxLayout;
    m_uebernehmen = new QPushButton(tr("Übernehmen"));
    m_uebernehmen->setObjectName(QStringLiteral("vorschlagUebernehmen"));
    m_uebernehmen->setProperty("hauptaktion", true);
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
    connect(zu, &QPushButton::clicked, this, &QDialog::reject);
    return k;
}

void VorschlagDialog::waehleLogo()
{
    const QString pfad = QFileDialog::getOpenFileName(this, tr("Logo wählen"), QString(), tr("Bilder (*.png *.jpg *.jpeg *.bmp *.webp)"));
    QString f;
    if (!pfad.isEmpty() && !m_a.setzeLogo(gewaehlt(), pfad, &f))
        Systemmeldung::warning(this, tr("Logo wählen"), f);
}

void VorschlagDialog::verwirf()
{
    if (const Vorbereitungsvorschlag *x = m_a.vorschlaege().findeVorbereitung(gewaehlt())) {
        const QString k = x->kennung;
        if (x->stand == Vorbereitungsvorschlag::Stand::Uebernommen
                ? Systemmeldung::bestaetige(this, tr("Aus der Liste nehmen"), tr("Die übernommenen Turniere, Flächen und der Zeitplan bleiben. „Rückgängig“ geht danach nicht mehr."), tr("Aus der Liste nehmen"))
                : Systemmeldung::bestaetige(this, tr("Vorschlag verwerfen"), tr("Der Vorschlag „%1“ wird gelöscht.").arg(x->name), tr("Verwerfen")))
            m_a.verwirf(k);
        return;
    }
    const Videovorschlag *v = m_a.vorschlaege().finde(gewaehlt());
    if (!v)
        return;
    const QString k = v->kennung; // der Assistent kann den Vorschlag während der Rückfrage ersetzen
    if (v->stand == Videovorschlag::Stand::Uebernommen
            ? Systemmeldung::bestaetige(this, tr("Aus der Liste nehmen"), tr("Die übernommene Vorlage bleibt. „Rückgängig“ geht danach nicht mehr."), tr("Aus der Liste nehmen"))
            : Systemmeldung::bestaetige(this, tr("Vorschlag verwerfen"), tr("Der Vorschlag „%1“ wird gelöscht.").arg(v->name), tr("Verwerfen")))
        m_a.verwirf(k);
}

QString VorschlagDialog::gewaehlt() const
{
    const QListWidgetItem *i = m_liste->currentItem();
    return i ? i->data(Qt::UserRole).toString() : QString();
}

void VorschlagDialog::aktualisiere(const QString &kennung)
{
    const QString wahl = !kennung.isEmpty() && (gewaehlt().isEmpty() || kennung == gewaehlt() || !isVisible()) ? kennung : gewaehlt();
    fuelleListe(wahl);
    zeigeProtokoll();
    zeige();
}

void VorschlagDialog::fuelleListe(const QString &wahl)
{
    const QSignalBlocker sperre(m_liste);
    m_liste->clear();
    struct Eintrag {
        QString kennung, text;
    };
    QList<Eintrag> alle;
    const auto dazu = [&alle](const auto &v, const QString &art, bool uebernommen) {
        alle << Eintrag{v.kennung, v.name + QLatin1Char('\n') + art + QStringLiteral(" · ") + (uebernommen ? tr("übernommen") : tr("offen, %1").arg(v.zeit.toString(QStringLiteral("HH:mm"))))};
    };
    for (const Videovorschlag &v : m_a.vorschlaege().alle())
        dazu(v, tr("Video"), v.stand == Videovorschlag::Stand::Uebernommen);
    for (const Vorbereitungsvorschlag &v : m_a.vorschlaege().vorbereitungen())
        dazu(v, tr("Vorbereitung"), v.stand == Vorbereitungsvorschlag::Stand::Uebernommen);
    // Neueste oben; die Nummern zählen über beide Arten.
    std::stable_sort(alle.begin(), alle.end(), [](const Eintrag &a, const Eintrag &b) { return std::pair(a.kennung.size(), a.kennung) > std::pair(b.kennung.size(), b.kennung); });
    for (const Eintrag &e : std::as_const(alle)) {
        auto *z = new QListWidgetItem(e.text);
        z->setData(Qt::UserRole, e.kennung);
        m_liste->addItem(z);
        if (e.kennung == wahl)
            m_liste->setCurrentItem(z);
    }
    if (!m_liste->currentItem() && m_liste->count())
        m_liste->setCurrentRow(0);
}

void VorschlagDialog::zeigeProtokoll()
{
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
}

void VorschlagDialog::zeige()
{
    merkeGezeigtes();
    m_zeichner.stop();
    m_paare.clear();
    delete m_bilder->layout();
    qDeleteAll(m_bilder->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly));
    if (const Vorbereitungsvorschlag *x = m_a.vorschlaege().findeVorbereitung(gewaehlt()))
        return zeigeVorbereitung(*x);
    m_uebernehmen->setToolTip(tr("Nimmt den Vorschlag als neue Videovorlage auf. Vorhandene Vorlagen und die Videoausgabe bleiben, wie sie sind."));
    const Videovorschlag *v = m_a.vorschlaege().finde(gewaehlt());
    zeigeBedienung(v);
    if (!v) {
        m_name->setText(tr("Noch keine Vorschläge"));
        m_notiz->setVisible(true);
        m_notiz->setText(tr("Sobald der KI-Assistent einen Vorschlag anlegt, erscheint er hier."));
        return;
    }
    const bool offen = v->stand == Videovorschlag::Stand::Offen;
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

    baueBildpaare();
    if (!m_paare.isEmpty())
        m_zeichner.start();
}

void VorschlagDialog::merkeGezeigtes()
{
    const QString k = gewaehlt();
    const auto *a = m_a.vorschlaege().finde(k);
    const auto *b = m_a.vorschlaege().findeVorbereitung(k);
    const QDateTime zeit = a ? a->zeit : b ? b->zeit : QDateTime();
    // Unter der Hand getauscht, nicht vom Menschen gewählt: Ein Klick darf nicht den Falschen treffen.
    if (isVisible() && !m_gezeigt.isEmpty() && (k == m_gezeigt ? zeit != m_gezeigtZeit : !m_a.vorschlaege().finde(m_gezeigt) && !m_a.vorschlaege().findeVorbereitung(m_gezeigt)))
        m_getauscht.start();
    m_gezeigt = k;
    m_gezeigtZeit = zeit;
}

// Was zu einem Videovorschlag zu sehen und zu bedienen ist; nullptr = keiner gewählt.
void VorschlagDialog::zeigeBedienung(const Videovorschlag *v)
{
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
}

void VorschlagDialog::baueBildpaare()
{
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
}

void VorschlagDialog::zeigeVorbereitung(const Vorbereitungsvorschlag &v)
{
    auto *fenster = qobject_cast<Hauptfenster *>(parentWidget());
    const bool offen = v.stand == Vorbereitungsvorschlag::Stand::Offen, frei = !m_a.nurAnsicht();
    const Vorbereitungsprobe p = offen ? pruefeVorbereitung(fenster->veranstaltung(), v.inhalt, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString()) : Vorbereitungsprobe{};
    for (QWidget *w : std::initializer_list<QWidget *>{m_editor, m_logo, m_video, m_lang, m_angaben})
        w->setVisible(false);
    m_uebernehmen->setVisible(offen);
    m_uebernehmen->setEnabled(offen && frei && p.fehler.isEmpty());
    m_uebernehmen->setToolTip(tr("Legt alles aus diesem Vorschlag an. Vorhandene Turniere, Flächen und der bisherige Zeitplan bleiben, wie sie sind."));
    m_rueckgaengig->setVisible(!offen);
    m_rueckgaengig->setEnabled(frei);
    m_verwerfen->setText(offen ? tr("Verwerfen") : tr("Aus der Liste nehmen"));
    m_verwerfen->setEnabled(frei);
    m_name->setText(v.name);
    m_notiz->setVisible(!v.notiz.isEmpty());
    m_notiz->setText(tr("Der Assistent schreibt: %1").arg(v.notiz));
    const int verstoesse = p.zahl(Vorbereitungsbefund::Art::Verstoss), unklar = p.zahl(Vorbereitungsbefund::Art::Unklar) + static_cast<int>(v.inhalt["offene_fragen"].toArray().size());
    m_ergebnis->setVisible(true);
    m_ergebnis->setText(!offen                 ? tr("Übernommen. Sie finden alles unter „Turniere“ und „Zeitplan“. „Rückgängig“ nimmt es wieder heraus, solange niemand etwas daran geändert hat.")
                        : !p.fehler.isEmpty()  ? tr("Der Vorschlag passt nicht mehr zum Stand der Veranstaltung. Bitten Sie den Assistenten um einen neuen.")
                        : verstoesse           ? tr("Der Vorschlag verstößt gegen das Regelwerk (siehe unten). Schreiben Sie dem Assistenten in Ihrem KI-Programm, was er ändern soll; er ersetzt diesen Vorschlag dann.")
                        : unklar               ? tr("Etwas ist noch offen (siehe unten). Antworten Sie dem Assistenten in Ihrem KI-Programm, dann ersetzt er diesen Vorschlag. Sie können auch jetzt übernehmen und es danach selbst ändern.")
                                               : tr("Bei der Prüfung gegen das Regelwerk ist nichts aufgefallen."));
    setzeTextrolle(m_ergebnis, !offen ? Farbrolle::Erfolg : !p.fehler.isEmpty() || verstoesse ? Farbrolle::Fehler : unklar ? Farbrolle::Wartet : Farbrolle::Hinweis);
    auto *l = new QVBoxLayout(m_bilder);
    auto *seite = new QLabel(vorbereitungsseite(fenster->veranstaltung(), v, p));
    seite->setObjectName(QStringLiteral("vorbereitungsseite"));
    seite->setTextFormat(Qt::RichText);
    seite->setWordWrap(true);
    seite->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    seite->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    l->addWidget(seite);
    l->addStretch(1);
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
    // Gemerkt wird, was zu sehen war: Während der Rückfrage kann der Assistent den Vorschlag ersetzen oder verwerfen.
    const QString kennung = m_gezeigt;
    const QDateTime gesehen = m_gezeigtZeit;
    if (m_getauscht.isValid() && m_getauscht.elapsed() < 1000) {
        Systemmeldung::warning(this, tr("Übernehmen"), tr("Der Assistent hat diesen Vorschlag gerade geändert. Übernommen wurde nichts. Sehen Sie ihn sich noch einmal an."));
        return;
    }
    if (const Vorbereitungsvorschlag *x = m_a.vorschlaege().findeVorbereitung(kennung)) {
        const auto p = pruefeVorbereitung(qobject_cast<Hauptfenster *>(parentWidget())->veranstaltung(), x->inhalt, {});
        QStringList fragen = p.rueckfragen;
        if (const int n = p.zahl(Vorbereitungsbefund::Art::Verstoss))
            fragen.prepend(tr("Verstöße gegen das Regelwerk: %1.").arg(n));
        if (!fragen.isEmpty() && p.fehler.isEmpty()
            && !Systemmeldung::bestaetige(this, tr("Übernehmen"),
                                          fragen.join(QStringLiteral("\n\n")) + QStringLiteral("\n\n") + tr("Trotzdem übernehmen? „Rückgängig“ geht nur, solange niemand etwas daran geändert hat."), tr("Übernehmen")))
            return;
    }
    if (QString f; !m_a.uebernimm(kennung, imEditor, &f, gesehen))
        Systemmeldung::warning(this, tr("Übernehmen"), f);
}

} // namespace tz
