// Selbsttest-Schritt Urkunden- und Startnummerndesigner (2026-12-20): Profil
// aus der festen Ausgabe anlegen, Objekte einfügen, Raster/Einrasten, Ebene,
// Rückgängig, Bild und Hintergrund, Profil kopieren/umbenennen/löschen,
// Vorlage speichern/laden, Testdruck (nur als Dokument für die Vorschau),
// Weg über „Urkunden drucken“ mit zwei Urkunden je Paar bis in die Vorschau,
// Speichern/Laden der Veranstaltung. Mit Bildpfad: Bildschirmfotos der
// Designer und das Testdruck-PDF neben das Bild.
#include "demo.h"
#include "designer.h"
#include "druckoptionen.h"
#include "hauptfenster.h"
#include "vorschau.h"

#include "daten/speicher.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHash>
#include <QImage>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QTemporaryDir>
#include <QUndoStack>

#include <QMouseEvent>

#include <cmath>
#include <functional>

namespace tz {

void designerSelbsttest(Hauptfenster &f, const Veranstaltung &mitErgebnis, const QString &bildPfad,
                        const std::function<void(bool, const QString &)> &pruefe)
{
    QTemporaryDir tmp;
    // Bilder neben das Bildschirmfoto; ohne Bildpfad optional in den Ordner aus
    // TANZTURNIER_DESIGNER_BILDER (nur diese Bilder, ohne die übrigen Fotos).
    const QString ordner = !bildPfad.isEmpty() ? QFileInfo(bildPfad).dir().path()
                                               : qEnvironmentVariable("TANZTURNIER_DESIGNER_BILDER");
    auto foto = [&](QWidget &w, const QString &name) {
        if (ordner.isEmpty())
            return;
        const QString pfad = QDir(ordner).filePath(name);
        pruefe(w.grab().save(pfad), QStringLiteral("Bildschirmfoto %1").arg(pfad));
    };
    auto bild = [&](const QString &name, QColor farbe, int b, int h) {
        QImage img(b, h, QImage::Format_ARGB32);
        img.fill(farbe);
        const QString pfad = tmp.filePath(name);
        img.save(pfad);
        return pfad;
    };
    // Eingescannter „Vordruck“: heller Rahmen mit Kopfband.
    const QString scan = [&] {
        QImage img(1240, 1754, QImage::Format_RGB32);
        img.fill(QColor(0xFB, 0xF7, 0xEC));
        for (int i = 0; i < 40; ++i)
            for (int x = 0; x < img.width(); ++x) {
                img.setPixel(x, 60 + i, qRgb(0xC9, 0xA2, 0x27));
                img.setPixel(x, img.height() - 100 + i, qRgb(0xC9, 0xA2, 0x27));
            }
        const QString pfad = tmp.filePath(QStringLiteral("vordruck.jpg"));
        img.save(pfad);
        return pfad;
    }();

    // Vorlagen nicht in den echten Benutzerordner (wie TANZTURNIER_REGELWERKE in main.cpp).
    const QByteArray vorlagenVorher = qgetenv("TANZTURNIER_LAYOUTVORLAGEN");
    qputenv("TANZTURNIER_LAYOUTVORLAGEN", tmp.filePath(QStringLiteral("vorlagen")).toLocal8Bit());
    f.setzeVeranstaltung(mitErgebnis);
    const Veranstaltung &v = f.veranstaltung();
    {
        LayoutDesigner d(v, LayoutArt::Urkunde, {});
        d.show();
        QApplication::processEvents();
        pruefe(!d.aktuell(), QStringLiteral("Designer: ohne Layout kein Profil (feste Ausgabe)"));
        d.neuesProfil();
        const Layout *l = d.aktuell();
        pruefe(l && l->objekte.size() >= 10 && d.profilliste()->count() == 1,
               QStringLiteral("Designer: neues Layout aus der festen Ausgabe (%1 Objekte)").arg(l ? l->objekte.size() : 0));
        const std::size_t vorher = l ? l->objekte.size() : 0;
        d.fuegeEin(LayoutObjektArt::Text);
        d.setzeText(QStringLiteral("Herzlichen Glückwunsch, {name}!"));
        l = d.aktuell();
        const int neu = static_cast<int>(vorher);
        pruefe(l && l->objekte.size() == vorher + 1 && d.auswahl() == neu
                   && l->objekte.back().text == "Herzlichen Glückwunsch, {name}!" && !l->objekte.back().uebersetzbar,
               QStringLiteral("Designer: Textfeld eingefügt und beschrieben"));
        // Einrasten: ein Objekt der Szene auf 33,2 / 47,9 mm gesetzt landet auf 35 / 50.
        QGraphicsItem *item = nullptr;
        for (QGraphicsItem *i : d.ansicht()->scene()->items())
            if (i->isSelected())
                item = i;
        if (item) {
            item->setPos(33.2, 47.9);
            pruefe(item->pos() == QPointF(35, 50), QStringLiteral("Designer: Raster 5 mm rastet ein (%1, %2)")
                                                       .arg(item->pos().x())
                                                       .arg(item->pos().y()));
            d.setzeRaster(false);
        } else {
            pruefe(false, QStringLiteral("Designer: gewähltes Objekt in der Szene"));
        }
        // Ziehen mit der Maus: Drücken, Bewegen, Loslassen auf der Ansicht; landet auf dem Raster.
        d.setzeRaster(true);
        d.waehle(neu);
        QApplication::processEvents();
        {
            QGraphicsItem *gezogen = nullptr;
            for (QGraphicsItem *i : d.ansicht()->scene()->items())
                if (i->isSelected())
                    gezogen = i;
            if (gezogen) {
                QWidget *vp = d.ansicht()->viewport();
                const QPoint start = d.ansicht()->mapFromScene(gezogen->sceneBoundingRect().center());
                const QPoint ziel = d.ansicht()->mapFromScene(gezogen->sceneBoundingRect().center() + QPointF(23, 31));
                auto maus = [&](QEvent::Type t, QPoint p, Qt::MouseButtons knoepfe) {
                    QMouseEvent e(t, QPointF(p), QPointF(vp->mapToGlobal(p)), Qt::LeftButton, knoepfe, Qt::NoModifier);
                    QApplication::sendEvent(vp, &e);
                };
                const double xVorher = d.aktuell()->objekte[static_cast<std::size_t>(neu)].x;
                maus(QEvent::MouseButtonPress, start, Qt::LeftButton);
                for (int k = 1; k <= 5; ++k)
                    maus(QEvent::MouseMove, start + (ziel - start) * k / 5, Qt::LeftButton);
                maus(QEvent::MouseButtonRelease, ziel, Qt::NoButton);
                QApplication::processEvents();
                QApplication::processEvents();
                const LayoutObjekt &o = d.aktuell()->objekte[static_cast<std::size_t>(neu)];
                pruefe(o.x != xVorher && std::fmod(o.x, 5.0) == 0 && std::fmod(o.y, 5.0) == 0,
                       QStringLiteral("Designer: mit der Maus gezogen, eingerastet (%1, %2)").arg(o.x).arg(o.y));
            } else {
                pruefe(false, QStringLiteral("Designer: Objekt zum Ziehen gefunden"));
            }
        }
        d.verschiebe(neu, 25, 222);
        d.setzeGroesse(neu, 160, 10);
        d.setzeRaster(true);
        l = d.aktuell();
        pruefe(l && l->objekte[static_cast<std::size_t>(neu)].x == 25 && l->objekte[static_cast<std::size_t>(neu)].b == 160,
               QStringLiteral("Designer: verschoben und Größe geändert"));
        d.ebene(-1);
        pruefe(d.auswahl() == neu - 1 && d.aktuell()->objekte[static_cast<std::size_t>(neu - 1)].text
                                             == "Herzlichen Glückwunsch, {name}!",
               QStringLiteral("Designer: eine Ebene nach hinten"));
        d.verlauf()->undo();
        pruefe(d.aktuell()->objekte.back().text == "Herzlichen Glückwunsch, {name}!",
               QStringLiteral("Designer: Rückgängig stellt die Ebene wieder her"));
        d.verlauf()->redo();
        d.verlauf()->undo();
        pruefe(d.fuegeBildEin(bild(QStringLiteral("logo.png"), QColor(0x17, 0x69, 0xAA), 400, 200)),
               QStringLiteral("Designer: Logo eingefügt"));
        d.verschiebe(d.auswahl(), 85, 16);
        pruefe(d.setzeHintergrund(scan) && !d.aktuell()->hintergrund.empty() && !d.aktuell()->hintergrundDrucken,
               QStringLiteral("Designer: Hintergrund (Vordruck, nicht mitgedruckt)"));
        d.vorschauDaten()->setCurrentIndex(2); // echte Daten des ersten Turniers
        d.passeEin();
        QApplication::processEvents();
        foto(d, QStringLiteral("designer-urkunde.png"));
        const Dokument t = d.testdruck();
        pruefe(t.fehler.isEmpty() && t.freieSeiten.size() == 1 && t.freieSeiten.front().bildDaten.isEmpty(),
               QStringLiteral("Designer: Testdruck ohne Vordruck-Hintergrund"));
        if (!ordner.isEmpty())
            pruefe(speicherePdf(t, QDir(ordner).filePath(QStringLiteral("designer-testdruck.pdf"))) == 1,
                   QStringLiteral("Designer: Testdruck als PDF"));
        // Testdruck geht in die Druckvorschau (kein Druck ohne Vorschau).
        int vorschauen = 0;
        const auto alteVorschau = vorschauAbfangen();
        vorschauAbfangen() = [&](const QList<Dokument> &docs) { vorschauen += static_cast<int>(docs.size()); };
        zeigeVorschau({t}, &d);
        vorschauAbfangen() = alteVorschau;
        pruefe(vorschauen == 1, QStringLiteral("Designer: Testdruck über die Vorschau"));
        // Profile
        d.kopiereProfil();
        d.benenneUm(QStringLiteral("Vereinsurkunde"));
        pruefe(d.profilliste()->count() == 2 && d.aktuell()->name == "Vereinsurkunde",
               QStringLiteral("Designer: Profil kopiert und umbenannt"));
        d.loescheProfil();
        pruefe(d.profilliste()->count() == 1, QStringLiteral("Designer: Profil gelöscht"));
        d.verlauf()->undo();
        pruefe(d.profilliste()->count() == 2, QStringLiteral("Designer: Löschen rückgängig"));
        const QString vorlage = tmp.filePath(QStringLiteral("vorlage.json"));
        QString fehler;
        pruefe(d.speichereVorlage(vorlage, &fehler) && d.ladeVorlage(vorlage, &fehler) && d.profilliste()->count() == 3,
               QStringLiteral("Designer: Vorlage gespeichert und geladen %1").arg(fehler));
        qputenv("TANZTURNIER_LAYOUTVORLAGEN", vorlagenVorher);
        if (vorlagenVorher.isEmpty())
            qunsetenv("TANZTURNIER_LAYOUTVORLAGEN");
        pruefe(LayoutDesigner::vorlagenOrdner().endsWith(QStringLiteral("Tanzturnier/Layouts"))
                   || !vorlagenVorher.isEmpty(),
               QStringLiteral("Designer: Vorlagenordner im Benutzerordner (Dokumente/Tanzturnier/Layouts)"));
    }
    // Abbau bei offenem Fenster: Das Farbfeld gibt erst dabei den Fokus ab, seine Änderung darf nicht ins Leere gehen.
    {
        auto *offen = new LayoutDesigner(v, LayoutArt::Urkunde, {});
        offen->show();
        offen->activateWindow();
        offen->neuesProfil();
        offen->fuegeEin(LayoutObjektArt::Text);
        QApplication::processEvents();
        QLineEdit *feld = nullptr;
        for (QLineEdit *x : offen->findChildren<QLineEdit *>())
            if (x->placeholderText() == QLatin1String("#000000"))
                feld = x;
        bool gemeldet = false, zuSpaet = false, fokus = false;
        if (feld) {
            feld->setFocus();
            fokus = feld->hasFocus();
            feld->selectAll();
            for (const QChar c : QStringLiteral("#ff0000")) {
                QKeyEvent taste(QEvent::KeyPress, Qt::Key_unknown, Qt::NoModifier, QString(c));
                QApplication::sendEvent(feld, &taste);
            }
            QObject::connect(feld, &QLineEdit::editingFinished, feld, [&] {
                gemeldet = true;
                zuSpaet = !qobject_cast<LayoutDesigner *>(feld->window());
            });
        }
        delete offen;
        pruefe(fokus && gemeldet && !zuSpaet, QStringLiteral("Designer: Abbau bei offenem Fenster, Farbfeld meldet sich rechtzeitig"));
    }
    {
        LayoutDesigner d(v, LayoutArt::Startnummer, {});
        d.show();
        d.neuesProfil();
        d.fuegeEin(LayoutObjektArt::Rahmen);
        d.fuegeEin(LayoutObjektArt::Text);
        d.setzeText(QStringLiteral("{paar}"));
        d.verschiebe(d.auswahl(), 10, 120);
        d.setzeGroesse(d.auswahl(), 190, 10);
        d.vorschauDaten()->setCurrentIndex(2);
        d.passeEin();
        QApplication::processEvents();
        pruefe(d.aktuell() && d.aktuell()->format == Seitenformat::A5 && d.aktuell()->quer,
               QStringLiteral("Startnummerndesigner: Layout A5 quer"));
        foto(d, QStringLiteral("designer-startnummer.png"));
    }

    // „Startnummern drucken“: feste Vorlagen, WDSF-Hinweis, Speichern der Wahl.
    {
        Veranstaltung w = v;
        w.startnummernLayout.clear();
        {
            Veranstaltung ohne = w; // aus der WDSF-Datenbank kommen Turniere ohne Titel und Kürzel
            ohne.turniere.front().titel.clear();
            ohne.turniere.front().kuerzel.clear();
            const StartnummernDialog o(ohne, 0);
            pruefe(!o.turnierWahl()->currentText().isEmpty() && o.turnierWahl()->currentText() == anzeigeTitel(ohne.turniere.front(), 0),
                   QStringLiteral("Startnummern drucken: Turnier ohne Titel steht mit gebildetem Namen in der Auswahl"));
        }
        StartnummernDialog d(w, 0);
        QComboBox *wahl = d.layoutWahl()->auswahl();
        const bool vorgabe = wahl->currentData().toString() == QLatin1String(kNummerStandard) && !d.uebernimm(w, true)
                             && w.startnummernLayout.empty();
        bool alle = true;
        for (const char *k : {kNummerWdsf, kNummerWdsfKinder, kNummerWdsfWerbung, kNummerWdsfKinderWerbung, kNummerFest}) {
            wahl->setCurrentIndex(wahl->findData(QString::fromLatin1(k)));
            alle = alle && d.uebernimm(w, true) && w.startnummernLayout == k;
        }
        wahl->setCurrentIndex(wahl->findData(QString::fromLatin1(kNummerWdsfKinder)));
        foto(d, QStringLiteral("startnummern-vorlagen.png"));
        // Werbebild: wählen, speichern, bleibt nach Übernahme im Urkundendialog, entfernen.
        wahl->setCurrentIndex(wahl->findData(QString::fromLatin1(kNummerWdsfWerbung)));
        QTemporaryDir ordner;
        QImage logo(900, 200, QImage::Format_RGB32);
        logo.fill(Qt::darkBlue);
        const QString logoPfad = ordner.filePath(QStringLiteral("logo.png"));
        logo.save(logoPfad);
        bool werbung = !d.setzeWerbebild(ordner.filePath(QStringLiteral("fehlt.png"))) && d.setzeWerbebild(logoPfad)
                       && d.uebernimm(w, true) && findeLayoutBild(w.layoutBilder, w.startnummernWerbebild);
        foto(d, QStringLiteral("startnummern-werbeflaeche.png"));
        {
            const auto alt = druckoptionenAbfangen();
            druckoptionenAbfangen() = [](QDialog &) { return true; };
            UrkundenDialog u(w, 0);
            u.layoutWahl()->oeffneDesigner();
            u.uebernimm(w, true);
            druckoptionenAbfangen() = alt;
        }
        werbung = werbung && findeLayoutBild(w.layoutBilder, w.startnummernWerbebild);
        werbung = werbung && d.setzeWerbebild({}) && d.uebernimm(w, true) && w.startnummernWerbebild.empty();
        pruefe(werbung, QStringLiteral("Startnummern drucken: Werbebild wählen, behalten, entfernen"));
        pruefe(vorgabe && alle, QStringLiteral("Startnummern drucken: Standard, WDSF, WDSF Kinder und formatfüllend wählbar"));
    }

    // Weg über „Urkunden drucken“: Designer öffnen, Layout anlegen, 2 je Paar, Vorschau.
    {
        QList<Dokument> gezeigt;
        const auto alteVorschau = vorschauAbfangen();
        const auto alterErsatz = druckoptionenAbfangen();
        vorschauAbfangen() = [&](const QList<Dokument> &docs) { gezeigt = docs; };
        int designer = 0;
        druckoptionenAbfangen() = [&](QDialog &dlg) {
            if (auto *ld = dynamic_cast<LayoutDesigner *>(&dlg)) {
                ++designer;
                ld->neuesProfil();
                ld->fuegeEin(LayoutObjektArt::Text);
                ld->setzeText(QStringLiteral("Gewidmet {name} ({verein})"));
                return true;
            }
            if (auto *u = dynamic_cast<UrkundenDialog *>(&dlg)) {
                u->layoutWahl()->oeffneDesigner();
                foto(*u, QStringLiteral("designer-urkundendialog.png"));
                u->jePaar()->setCurrentIndex(1);
                u->auswahl()->setCurrentIndex(1); // nur Endrunde
                return true;
            }
            return true;
        };
        f.druckeListe(Liste::Urkunden, 0);
        druckoptionenAbfangen() = alterErsatz;
        vorschauAbfangen() = alteVorschau;
        const Veranstaltung &w = f.veranstaltung();
        bool gewidmet = false;
        if (!gezeigt.isEmpty())
            for (const FreiesFeld &x : gezeigt.front().freieSeiten.value(0).felder)
                gewidmet = gewidmet || x.text.startsWith(QStringLiteral("Gewidmet "));
        pruefe(designer == 1 && w.layouts.size() == 1 && !w.urkundenLayout.empty() && gewidmet,
               QStringLiteral("Urkunden drucken: Designer, Layout gewählt und in der Vorschau"));
        Urkundenauftrag eine;
        eine.auswahl = Urkundenauftrag::Auswahl::Endrunde;
        const int paare = static_cast<int>(urkunden(w, eine).freieSeiten.size());
        pruefe(!gezeigt.isEmpty() && gezeigt.front().freieSeiten.size() == 2 * paare,
               QStringLiteral("Urkunden drucken: zwei je Paar (%1 Blätter für %2 Paare)")
                   .arg(gezeigt.isEmpty() ? 0 : gezeigt.front().freieSeiten.size())
                   .arg(paare));
        // Echte Vorschau: Blatt in der Größe des Layouts (hier A5 quer), Hoch/Quer gesperrt.
        {
            Veranstaltung a5 = w;
            Layout klein = standardUrkundenLayout(a5.urkunden);
            klein.kennung = "a5-quer";
            klein.format = Seitenformat::A5;
            klein.quer = true;
            a5.layouts.push_back(klein);
            Urkundenauftrag ua;
            ua.auswahl = Urkundenauftrag::Auswahl::Endrunde;
            ua.layout = QStringLiteral("a5-quer");
            Vorschau vs({urkunden(a5, ua)}, QStringLiteral("a5.pdf"), tmp.path());
            vs.show();
            QApplication::processEvents();
            const QSizeF mass = vs.seitenlayout().fullRect(QPageLayout::Millimeter).size();
            pruefe(vs.seiten() == paare && std::abs(mass.width() - 210) < 1 && std::abs(mass.height() - 148) < 1,
                   QStringLiteral("Vorschau: Layout-Blatt A5 quer (%1 × %2 mm, %3 Seiten)")
                       .arg(mass.width())
                       .arg(mass.height())
                       .arg(vs.seiten()));
        }
        // Speichern und Laden: Layout wandert mit der Veranstaltung.
        const QString datei = tmp.filePath(QStringLiteral("mit-layout.json"));
        Veranstaltung geladen;
        pruefe(speichere(w, datei) && lade(datei, geladen) && geladen.layouts.size() == 1
                   && geladen.urkundenLayout == w.urkundenLayout,
               QStringLiteral("Layout in der Veranstaltungsdatei gespeichert und geladen"));
    }

    // Menü „Drucken“: beide Designer direkt erreichbar. Ein dort angelegtes
    // Layout kommt in die Veranstaltung, das gewählte Layout bleibt.
    {
        QHash<QString, QAction *> punkte;
        for (QAction *m : f.menuBar()->actions())
            if (m->menu() && m->text().contains(QStringLiteral("Drucken")))
                for (QAction *a : m->menu()->actions())
                    if (a->text().contains(QStringLiteral("designer")))
                        punkte.insert(QString(a->text()).remove(QLatin1Char('&')), a);
        QAction *urkunde = punkte.value(QStringLiteral("Urkundendesigner …"));
        QAction *nummer = punkte.value(QStringLiteral("Startnummerndesigner …"));
        pruefe(urkunde && nummer && punkte.size() == 2, QStringLiteral("Menü „Drucken“: Urkunden- und Startnummerndesigner"));
        const auto alterErsatz = druckoptionenAbfangen();
        QStringList titel;
        bool annehmen = true;
        druckoptionenAbfangen() = [&](QDialog &dlg) {
            if (auto *ld = dynamic_cast<LayoutDesigner *>(&dlg)) {
                titel << ld->windowTitle();
                ld->neuesProfil();
            }
            return annehmen;
        };
        const size_t vorher = f.veranstaltung().layouts.size();
        const std::string wahlU = f.veranstaltung().urkundenLayout, wahlS = f.veranstaltung().startnummernLayout;
        if (urkunde)
            urkunde->trigger();
        const size_t nachUrkunde = f.veranstaltung().layouts.size();
        annehmen = false; // Abbrechen verwirft
        if (nummer)
            nummer->trigger();
        const size_t nachAbbruch = f.veranstaltung().layouts.size();
        annehmen = true;
        if (nummer)
            nummer->trigger();
        druckoptionenAbfangen() = alterErsatz;
        const Veranstaltung &m = f.veranstaltung();
        pruefe(titel == QStringList({QStringLiteral("Urkundendesigner"), QStringLiteral("Startnummerndesigner"),
                                     QStringLiteral("Startnummerndesigner")})
                   && nachUrkunde == vorher + 1 && nachAbbruch == nachUrkunde && m.layouts.size() == vorher + 2
                   && m.layouts.back().art == LayoutArt::Startnummer && m.urkundenLayout == wahlU
                   && m.startnummernLayout == wahlS,
               QStringLiteral("Menü-Designer: Übernehmen legt das Layout ab, Abbrechen nicht, Layoutwahl bleibt (%1 → %2)")
                   .arg(vorher)
                   .arg(m.layouts.size()));
    }
}

} // namespace tz
