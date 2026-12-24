#include "lizenzendialog.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QUrl>
#include <QVBoxLayout>

namespace tz {

namespace {

QString dieserRechner()
{
#if defined(Q_OS_WIN)
    return QStringLiteral("Windows");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("macOS");
#else
    return QStringLiteral("Linux");
#endif
}

QString ordnerNebenDemProgramm()
{
#ifdef Q_OS_MACOS
    const QString pfad = QCoreApplication::applicationDirPath() + QStringLiteral("/../Resources/Lizenzen");
#else
    const QString pfad = QCoreApplication::applicationDirPath() + QStringLiteral("/Lizenzen");
#endif
    return QDir(pfad).exists() ? QDir(pfad).absolutePath() : QString();
}

} // namespace

QString drittlizenzText(const QString &datei)
{
    QFile f(QStringLiteral(":/lizenzen/") + datei);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

QList<Drittlizenz> drittlizenzen()
{
    QList<Drittlizenz> l;
    const QString hier = dieserRechner();
    const QStringList zeilen = drittlizenzText(QStringLiteral("inhalt.tsv")).split(QLatin1Char('\n'));
    for (const QString &z : zeilen) {
        const QStringList f = z.split(QLatin1Char('\t'));
        if (z.startsWith(QLatin1Char('#')) || f.size() < 4 || !f[3].contains(hier))
            continue;
        if (QFile::exists(QStringLiteral(":/lizenzen/") + f[0]))
            l.append({f[0], f[1], f[2], f[3]});
    }
    return l;
}

LizenzenDialog::LizenzenDialog(QWidget *eltern) : QDialog(eltern)
{
    setWindowTitle(tr("Lizenzen Dritter"));
    resize(900, 580);
    auto *l = new QVBoxLayout(this);
    auto *was = new QLabel(tr("Tanzturnier steht unter der EUPL 1.2 und enthält Bestandteile anderer Projekte. Ihre Lizenzen "
                              "stehen hier und im Ordner „Lizenzen“ des Programms."),
                           this);
    was->setWordWrap(true);
    l->addWidget(was);

    auto *teiler = new QSplitter(this);
    m_liste = new QListWidget(teiler);
    m_liste->setSpacing(2);
    auto *rechts = new QWidget(teiler);
    auto *rl = new QVBoxLayout(rechts);
    rl->setContentsMargins(0, 0, 0, 0);
    auto *kopf = new QLabel(rechts);
    kopf->setTextFormat(Qt::PlainText);
    kopf->setWordWrap(true);
    m_text = new QPlainTextEdit(rechts);
    rl->addWidget(kopf);
    rl->addWidget(m_text, 1);
    m_text->setReadOnly(true);
    m_text->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    for (const Drittlizenz &d : drittlizenzen()) {
        auto *e = new QListWidgetItem(d.bestandteil, m_liste);
        e->setData(Qt::UserRole, d.datei);
        e->setData(Qt::UserRole + 1, tr("%1 · %2 · Datei %3").arg(d.lizenz, d.plattformen, d.datei));
        e->setToolTip(d.lizenz);
    }
    teiler->setStretchFactor(1, 3);
    teiler->setSizes({300, 600});
    l->addWidget(teiler, 1);
    connect(m_liste, &QListWidget::currentItemChanged, this, [this, kopf](QListWidgetItem *e) {
        kopf->setText(e ? e->data(Qt::UserRole + 1).toString() : QString());
        m_text->setPlainText(e ? drittlizenzText(e->data(Qt::UserRole).toString()) : QString());
    });
    m_liste->setCurrentRow(0);

    auto *k = new QDialogButtonBox(QDialogButtonBox::Close, this);
    auto *qt = k->addButton(tr("Über Qt …"), QDialogButtonBox::ActionRole);
    connect(qt, &QPushButton::clicked, this, [this] { QMessageBox::aboutQt(this); });
    if (const QString ordner = ordnerNebenDemProgramm(); !ordner.isEmpty()) {
        auto *zeige = k->addButton(tr("Ordner öffnen"), QDialogButtonBox::ActionRole);
        connect(zeige, &QPushButton::clicked, this, [ordner] { QDesktopServices::openUrl(QUrl::fromLocalFile(ordner)); });
    }
    connect(k, &QDialogButtonBox::rejected, this, &QDialog::reject);
    l->addWidget(k);
}

} // namespace tz
