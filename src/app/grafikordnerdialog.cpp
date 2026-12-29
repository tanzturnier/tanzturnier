#include "grafikordnerdialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tz {

namespace {
// Werte der Auswahl „Einblendung“ unterhalb der Kennungen von Videobild.
constexpr int kKeins = -1, kAlleListen = -2, kAlleBauchbinden = -3;
} // namespace

Grafikordnerdialog::Grafikordnerdialog(const QString &ordner, QWidget *eltern)
    : QDialog(eltern)
    , m_dateien(grafikenIn(ordner))
{
    setWindowTitle(tr("Grafiken aus Ordner"));
    auto *l = new QVBoxLayout(this);
    auto *text = new QLabel(tr("Aus den Bildern entsteht eine neue Vorlage. Durchsichtige Ränder schneidet das Programm ab. "
                               "Bilder im Format 16:9 kommen genau an ihre Stelle, einzelne Teile rücken Sie danach im Editor zurecht."));
    text->setWordWrap(true);
    l->addWidget(text);
    m_aufbau = new QComboBox;
    const QStringList saetze = saetzeMitDateinamen(m_dateien);
    for (const Videosatz &s : videosaetze())
        if (saetze.contains(s.kennung))
            m_aufbau->addItem(tr("Aufbau und Schriftfarben von %1").arg(s.name), s.kennung);
    m_aufbau->addItem(tr("Eigene Zuordnung nach der Tabelle"), QString());
    m_aufbau->setAccessibleName(tr("Aufbau"));
    auto *hinweis = new QLabel(tr("Die Dateinamen passen zu einem mitgelieferten Satz. Dessen Aufbau lässt sich übernehmen, die Bilder kommen aus dem Ordner."));
    hinweis->setWordWrap(true);
    l->addWidget(hinweis);
    l->addWidget(m_aufbau);
    hinweis->setVisible(!saetze.isEmpty());
    m_aufbau->setVisible(!saetze.isEmpty());

    m_tabelle = new QTableWidget(static_cast<int>(m_dateien.size()), 4);
    m_tabelle->setHorizontalHeaderLabels({tr("Datei"), tr("Größe"), tr("Einblendung"), tr("Je Zeile")});
    m_tabelle->verticalHeader()->hide();
    for (int i = 0; i < m_dateien.size(); ++i) {
        const Grafikdatei &d = m_dateien.at(i);
        for (const auto &[spalte, wert] : {std::pair(0, QFileInfo(d.pfad).fileName()),
                                           std::pair(1, QStringLiteral("%1 × %2").arg(d.groesse.width()).arg(d.groesse.height()))}) {
            auto *e = new QTableWidgetItem(wert);
            e->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            m_tabelle->setItem(i, spalte, e);
        }
        auto *wahl = new QComboBox;
        wahl->addItem(tr("nicht verwenden"), kKeins);
        wahl->addItem(tr("Alle Bauchbinden"), kAlleBauchbinden);
        wahl->addItem(tr("Alle Listen"), kAlleListen);
        for (const Videobild b : vorlagenEinblendungen())
            wahl->addItem(einblendungsname(b), static_cast<int>(b));
        wahl->setCurrentIndex(std::max(0, wahl->findData(d.ziel == Grafikziel::AlleListen          ? kAlleListen
                                                         : d.ziel == Grafikziel::AlleBauchbinden ? kAlleBauchbinden
                                                         : d.ziel == Grafikziel::Einblendung     ? static_cast<int>(d.einblendung)
                                                                                                 : kKeins)));
        wahl->setAccessibleName(tr("Einblendung für %1").arg(QFileInfo(d.pfad).fileName()));
        m_tabelle->setCellWidget(i, 2, wahl);
        auto *zeile = new QCheckBox;
        zeile->setChecked(d.jeZeile);
        zeile->setAccessibleName(tr("%1 in jeder Zeile wiederholen").arg(QFileInfo(d.pfad).fileName()));
        zeile->setToolTip(tr("Balken einer Liste: Das Bild wiederholt sich in jeder Zeile."));
        m_tabelle->setCellWidget(i, 3, zeile);
    }
    m_tabelle->resizeColumnsToContents();
    m_tabelle->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    l->addWidget(m_tabelle, 1);
    const auto umschalten = [this] { m_tabelle->setEnabled(m_aufbau->currentData().toString().isEmpty()); };
    connect(m_aufbau, &QComboBox::currentIndexChanged, this, umschalten);
    umschalten();
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    knoepfe->button(QDialogButtonBox::Ok)->setText(tr("Vorlage anlegen"));
    knoepfe->button(QDialogButtonBox::Cancel)->setText(tr("Abbrechen"));
    connect(knoepfe, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    l->addWidget(knoepfe);
    resize(860, 560);
}

bool Grafikordnerdialog::baue(Videovorlage &v, QStringList *uebernommen, QString *fehler) const
{
    if (const QString satz = m_aufbau->currentData().toString(); !satz.isEmpty())
        return vorlageWieSatz(satz, m_dateien, v, uebernommen, fehler);
    QList<Grafikdatei> dateien = m_dateien;
    for (int i = 0; i < dateien.size(); ++i) {
        Grafikdatei &d = dateien[i];
        const int wahl = qobject_cast<QComboBox *>(m_tabelle->cellWidget(i, 2))->currentData().toInt();
        d.ziel = wahl == kKeins              ? Grafikziel::Keins
                 : wahl == kAlleListen       ? Grafikziel::AlleListen
                 : wahl == kAlleBauchbinden ? Grafikziel::AlleBauchbinden
                                             : Grafikziel::Einblendung;
        if (d.ziel == Grafikziel::Einblendung)
            d.einblendung = static_cast<Videobild>(wahl);
        d.jeZeile = qobject_cast<QCheckBox *>(m_tabelle->cellWidget(i, 3))->isChecked();
    }
    return vorlageAusGrafiken(dateien, v, fehler);
}

} // namespace tz
