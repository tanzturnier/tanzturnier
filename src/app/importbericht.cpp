#include "importbericht.h"

#include <QClipboard>
#include <QDialogButtonBox>
#include <QGuiApplication>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

ImportberichtDialog::ImportberichtDialog(const QString &titel, const QString &zusammenfassung, const QList<Importpunkt> &punkte, QWidget *eltern)
    : QDialog(eltern)
{
    setWindowTitle(titel);
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    auto *kopf = new QLabel(zusammenfassung, this);
    kopf->setTextFormat(Qt::PlainText);
    kopf->setWordWrap(true);
    kopf->setMinimumWidth(520);
    layout->addWidget(kopf);

    QString liste;
    QStringList einzeln;
    for (const Importpunkt &p : punkte) {
        // Texte der Verbände sind fremder Inhalt: nie als HTML deuten.
        if (!p.text.isEmpty())
            liste += QStringLiteral("<li style=\"margin-bottom:6px\">%1</li>").arg(p.text.toHtmlEscaped());
        if (!p.einzelheiten.isEmpty())
            einzeln << importText(p);
    }
    m_punkte = new QLabel(QStringLiteral("<ul style=\"margin:0; -qt-list-indent:1\">%1</ul>").arg(liste), this);
    m_punkte->setTextFormat(Qt::RichText);
    m_punkte->setWordWrap(true);
    m_punkte->setVisible(!liste.isEmpty());
    layout->addWidget(m_punkte);

    m_feld = new QPlainTextEdit(einzeln.join(QStringLiteral("\n\n")), this);
    m_feld->setReadOnly(true);
    m_feld->setMinimumHeight(240);
    m_feld->hide();
    layout->addWidget(m_feld, 1);

    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok, this);
    m_knopf = knoepfe->addButton(tr("Einzelheiten"), QDialogButtonBox::ActionRole);
    m_knopf->setCheckable(true);
    m_knopf->setAutoDefault(false);
    m_knopf->setVisible(!einzeln.isEmpty());
    m_kopieren = knoepfe->addButton(tr("Kopieren"), QDialogButtonBox::ActionRole);
    m_kopieren->setToolTip(tr("Legt die Einzelheiten in die Zwischenablage. Nach dem Schließen zeigt das Programm sie nicht noch einmal."));
    m_kopieren->setAutoDefault(false);
    m_kopieren->hide();
    layout->addWidget(knoepfe);
    connect(knoepfe, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(m_knopf, &QPushButton::toggled, this, [this](bool auf) {
        m_feld->setVisible(auf);
        m_kopieren->setVisible(auf);
        this->layout()->activate();
        resize(width(), sizeHint().height());
    });
    connect(m_kopieren, &QPushButton::clicked, this, [this] { QGuiApplication::clipboard()->setText(m_feld->toPlainText()); });
    knoepfe->button(QDialogButtonBox::Ok)->setDefault(true);
    knoepfe->button(QDialogButtonBox::Ok)->setFocus();
}

void zeigeImportbericht(QWidget *eltern, const QString &titel, const QString &zusammenfassung, const QList<Importpunkt> &punkte)
{
    ImportberichtDialog(titel, zusammenfassung, punkte, eltern).exec();
}

QList<Importpunkt> punkteAusHinweisen(QStringList hinweise)
{
    hinweise.removeDuplicates();
    constexpr int kEinzeln = 3, kKurz = 240; // mehr oder länger: erst auf Wunsch
    QList<Importpunkt> l;
    if (hinweise.size() <= kEinzeln && std::all_of(hinweise.cbegin(), hinweise.cend(), [](const QString &h) { return h.size() <= kKurz; })) {
        for (const QString &h : std::as_const(hinweise))
            l << Importpunkt{h, {}};
        return l;
    }
    return {{ImportberichtDialog::tr("Bitte prüfen: %n Hinweis(e), siehe Einzelheiten.", nullptr, static_cast<int>(hinweise.size())), hinweise}};
}

} // namespace tz
