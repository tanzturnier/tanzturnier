#include "vorschau.h"

#include "zettelausdrucke.h"

#include "diagnose/flugschreiber.h"
#include "diagnoseanbindung.h"
#include "anzeigenamen.h"
#include "druckoptionen.h"
#include "ordner.h"

#include "systemmeldung.h"

#include <QAction>
#include <QActionGroup>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMessageBox>
#include <QPrintDialog>
#include <QPrintPreviewWidget>
#include <QPrinter>
#include <QShortcut>
#include <QToolBar>
#include <QVBoxLayout>

namespace tz {

std::function<void(const QList<Dokument> &)> &vorschauAbfangen()
{
    static std::function<void(const QList<Dokument> &)> f;
    return f;
}

QString pdfVorschlag(const QList<Dokument> &dokumente)
{
    if (dokumente.isEmpty())
        return QStringLiteral("Liste.pdf");
    const Dokument &d = dokumente.front();
    QString name = dokumente.size() == 1 ? d.liste : QStringLiteral("Listen");
    if (!d.turnier.isEmpty())
        name += QStringLiteral(" – ") + d.turnier;
    if (dokumente.size() == 1 && !d.runde.isEmpty())
        name += QStringLiteral(" – ") + d.runde;
    name.replace(QLatin1Char('/'), QLatin1Char('-'));
    return name + QStringLiteral(".pdf");
}

void zeigeVorschau(const QList<Dokument> &dokumente, QWidget *eltern, const QString &vorschlag, const QString &ordner, bool geheim, Vorschauweg weg)
{
    if (vorschauAbfangen()) {
        vorschauAbfangen()(dokumente);
        Zettelausdrucke::hier().merke(dokumente);
        return;
    }
    Vorschau v(dokumente, vorschlag.isEmpty() ? pdfVorschlag(dokumente) : vorschlag, ordner, eltern, weg);
    if (geheim)
        schwaerzeImBericht(&v);
    v.exec();
}

Vorschau::Vorschau(const QList<Dokument> &dokumente, const QString &vorschlag, const QString &ordner, QWidget *eltern, Vorschauweg weg)
    : QDialog(eltern)
    , m_dok(dokumente)
    , m_vorschlag(vorschlag)
    , m_ordner(ordner)
{
    m_quer = !m_dok.isEmpty() && m_dok.front().querformat;
    setWindowTitle(tr("Vorschau – %1").arg(QFileInfo(vorschlag).completeBaseName()));
    m_drucker = new QPrinter(QPrinter::HighResolution);
    stelleDruckerEin(*m_drucker);
    m_drucker->setDocName(QFileInfo(vorschlag).completeBaseName());
    stelleBlattEin();

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *leiste = new QToolBar(this);
    leiste->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_widget = new QPrintPreviewWidget(m_drucker, this);
    connect(m_widget, &QPrintPreviewWidget::paintRequested, this, [this](QPrinter *p) { drucke(m_dok, *p); });
    connect(m_widget, &QPrintPreviewWidget::previewChanged, this, &Vorschau::aktualisiereSeite);

    baueLeiste(leiste, weg);
    layout->addWidget(leiste);
    zeigeWarnungen(layout);
    layout->addWidget(m_widget, 1);
    resize(m_quer ? 1150 : 900, 960);
    m_widget->fitToWidth();
}

void Vorschau::stelleBlattEin()
{
    // Layout mit eigener Blattgröße (Designer): das Blatt muss vor der Vorschau stehen, während des
    // Zeichnens nimmt der Vorschaudrucker kein neues Seitenlayout mehr an.
    if (!m_dok.isEmpty() && m_dok.front().seiteBreiteMm > 0 && m_dok.front().seiteHoeheMm > 0) {
        const QSizeF mass(m_dok.front().seiteBreiteMm, m_dok.front().seiteHoeheMm);
        const bool quer = mass.width() > mass.height();
        // Ohne Vollseite lehnt QPrinter Ränder 0 ab (Mindestränder des Druckers), das Blatt bliebe A4.
        // setPageLayout scheitert am echten Drucker auch dann; Größe, Lage und Ränder einzeln gehen.
        m_drucker->setFullPage(true);
        m_drucker->setPageSize(QPageSize(quer ? mass.transposed() : mass, QPageSize::Millimeter));
        m_drucker->setPageOrientation(quer ? QPageLayout::Landscape : QPageLayout::Portrait);
        m_drucker->setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
    }
}

void Vorschau::baueLeiste(QToolBar *leiste, Vorschauweg weg)
{
    leiste->addAction(tr("◀"), this, [this] {
        m_widget->setCurrentPage(m_widget->currentPage() - 1);
        aktualisiereSeite();
    })->setToolTip(tr("Vorige Seite"));
    m_seite = new QLabel(leiste);
    m_seite->setMinimumWidth(90);
    m_seite->setAlignment(Qt::AlignCenter);
    leiste->addWidget(m_seite);
    leiste->addAction(tr("▶"), this, [this] {
        m_widget->setCurrentPage(m_widget->currentPage() + 1);
        aktualisiereSeite();
    })->setToolTip(tr("Nächste Seite"));
    leiste->addSeparator();
    leiste->addAction(tr("−"), m_widget, &QPrintPreviewWidget::zoomOut)->setToolTip(tr("Verkleinern"));
    leiste->addAction(tr("+"), m_widget, &QPrintPreviewWidget::zoomIn)->setToolTip(tr("Vergrößern"));
    leiste->addAction(tr("Ganze Seite"), m_widget, &QPrintPreviewWidget::fitInView);
    leiste->addAction(tr("Seitenbreite"), m_widget, &QPrintPreviewWidget::fitToWidth);
    leiste->addSeparator();
    baueLage(leiste);
    leiste->addSeparator();
    QAction *druck = leiste->addAction(tr("Drucken …"), QKeySequence(QKeySequence::Print), this, &Vorschau::drucken);
    if (weg == Vorschauweg::Drucken) {
        QWidget *knopf = leiste->widgetForAction(druck);
        QFont fett = knopf->font();
        fett.setBold(true);
        knopf->setFont(fett);
        knopf->setFocus();
        m_eingabe = new QShortcut(this);
        m_eingabe->setKeys({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter)});
        connect(m_eingabe, &QShortcut::activated, druck, &QAction::trigger);
    }
    leiste->addAction(tr("Als PDF speichern …"), this, &Vorschau::alsPdf);
    auto *abstand = new QWidget(leiste);
    abstand->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    leiste->addWidget(abstand);
    leiste->addAction(tr("Schließen"), this, &QDialog::reject);
}

// Hoch oder quer.
void Vorschau::baueLage(QToolBar *leiste)
{
    auto *gruppe = new QActionGroup(this);
    m_hoch = leiste->addAction(tr("A4 hoch"), this, [this] { setzeQuer(false); });
    m_querAktion = leiste->addAction(tr("A4 quer"), this, [this] { setzeQuer(true); });
    for (QAction *a : {m_hoch, m_querAktion}) {
        a->setCheckable(true);
        gruppe->addAction(a);
    }
    (m_quer ? m_querAktion : m_hoch)->setChecked(true);
    // Layouts mit eigener Blattgröße (Designer): Größe und Lage kommen aus dem Layout.
    const bool eigeneGroesse = !m_dok.isEmpty() && std::all_of(m_dok.cbegin(), m_dok.cend(), [](const Dokument &d) {
        return d.seiteBreiteMm > 0 && d.seiteHoeheMm > 0;
    });
    if (eigeneGroesse)
        for (QAction *a : {m_hoch, m_querAktion}) {
            a->setEnabled(false);
            a->setToolTip(tr("Blattgröße und Lage stehen im Layout"));
        }
}

void Vorschau::zeigeWarnungen(QVBoxLayout *layout)
{
    QStringList warnungen;
    for (const Dokument &d : m_dok)
        if (!d.warnung.isEmpty() && !warnungen.contains(kernText(d.warnung)))
            warnungen << kernText(d.warnung);
    if (!warnungen.isEmpty()) { // nur am Bildschirm, nie auf dem Blatt
        auto *warnung = new QLabel(warnungen.join(u'\n'), this);
        warnung->setObjectName(QStringLiteral("warnung"));
        warnung->setTextFormat(Qt::PlainText);
        warnung->setWordWrap(true);
        warnung->setContentsMargins(12, 8, 12, 8);
        layout->addWidget(warnung);
    }
}

Vorschau::~Vorschau()
{
    delete m_widget; // vor dem Drucker, auf den es zeigt
    delete m_drucker;
}

QPageLayout Vorschau::seitenlayout() const { return m_drucker->pageLayout(); }

bool Vorschau::druckenVorgewaehlt() const { return m_eingabe && m_eingabe->isEnabled(); }

int Vorschau::seiten() const
{
    return m_widget->pageCount();
}

void Vorschau::aktualisiereSeite()
{
    m_seite->setText(tr("Seite %1 von %2").arg(m_widget->currentPage()).arg(m_widget->pageCount()));
}

void Vorschau::setzeQuer(bool quer)
{
    m_quer = quer;
    for (Dokument &d : m_dok)
        d.querformat = quer;
    (quer ? m_querAktion : m_hoch)->setChecked(true);
    m_widget->updatePreview();
}

int Vorschau::speichereAls(const QString &pfad, QString *fehler) const
{
    const int seiten = speicherePdf(m_dok, pfad, fehler);
    if (seiten >= 0)
        Zettelausdrucke::hier().merke(m_dok);
    return seiten;
}

bool Vorschau::druckeAuf(QPrinter &drucker) const
{
    if (drucke(m_dok, drucker) < 0)
        return false;
    Zettelausdrucke::hier().merke(m_dok);
    return true;
}

void Vorschau::drucken()
{
    QPrintDialog dialog(m_drucker, this);
    dialog.setWindowTitle(tr("Drucken"));
    if (dialog.exec() != QDialog::Accepted)
        return;
    const bool gedruckt = druckeAuf(*m_drucker);
    Flugschreiber::vermerke(QStringLiteral("Drucken „%1“ auf „%2“: %3").arg(m_drucker->docName(), m_drucker->printerName(), gedruckt ? QStringLiteral("übergeben") : QStringLiteral("FEHLER")));
    if (!gedruckt)
        Systemmeldung::warning(this, tr("Drucken fehlgeschlagen"), tr("Die Liste konnte nicht gedruckt werden."));
    m_widget->updatePreview();
}

QString Vorschau::pdfStart() const { return ordner::speichervorgabe(m_vorschlag, m_ordner); }

void Vorschau::alsPdf()
{
    QString pfad = QFileDialog::getSaveFileName(this, tr("Als PDF speichern"), pdfStart(), tr("PDF (*.pdf)"));
    if (pfad.isEmpty())
        return;
    if (QFileInfo(pfad).suffix().isEmpty())
        pfad += QStringLiteral(".pdf");
    QString fehler;
    const int seiten = speichereAls(pfad, &fehler);
    if (seiten < 0)
        Systemmeldung::warning(this, tr("PDF nicht gespeichert"), kernText(fehler));
    else
        setWindowTitle(tr("Vorschau – gespeichert: %1 (%2 Seite(n))").arg(QFileInfo(pfad).fileName()).arg(seiten));
}

} // namespace tz
