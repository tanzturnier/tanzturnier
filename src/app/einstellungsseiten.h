// Einstellungsseiten der Veranstaltung: Übersicht aller Turniere (anlegen,
// duplizieren, löschen, Reihenfolge), Tanzflächen und WR-Panels.
#pragma once

#include "seiten.h"

class QListWidget;
class QListWidgetItem;

namespace tz {

class TurniereSeite : public Seite {
    Q_OBJECT
public:
    explicit TurniereSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;

    // Ohne Dialoge (auch für den Selbsttest). Liefern den Index des
    // betroffenen Turniers nach der Änderung.
    int neuesTurnier();
    int dupliziere(int index, bool mitMeldungen);
    int verschiebe(int index, int schritte);
    void sortiere();
    void loesche(int index);
    // Sperren im Netz prüfen und mit allen Folgen nachfragen. Auch für „Turnier löschen …“ auf der Turnierseite.
    static bool darfLoeschen(Kontext &k, QWidget *fenster, int index);
    QTableWidget *tabelle() const { return m_tabelle; }
    int gewaehlt() const;
    void waehle(int index);

private:
    void fuelle();
    void nachAenderung(int auswahl);
    void duplizierenDialog();
    void loeschenDialog();
    QTableWidget *m_tabelle;
    QLabel *m_zaehler;
};

class FlaechenSeite : public Seite {
    Q_OBJECT
public:
    explicit FlaechenSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;
    QTableWidget *tabelle() const { return m_tabelle; }
    // Neue Fläche (Kürzel A, B, …); liefert die ID.
    int fuegeHinzu();
    // Entfernt die Fläche und ihre Zuordnung in den Turnieren (ohne Rückfrage).
    void entferne(int id);

private:
    void zelleGeaendert(QTableWidgetItem *item);
    void entfernenDialog();
    QTableWidget *m_tabelle;
    bool m_fuellt = false;
};

class PanelSeite : public Seite {
    Q_OBJECT
public:
    explicit PanelSeite(Kontext &k, QWidget *eltern = nullptr);
    void zeige(int turnier) override;
    QListWidget *liste() const { return m_liste; }
    QTableWidget *mitglieder() const { return m_mitglieder; }
    int neuesPanel(const QString &name);
    void waehlePanel(int id);
    int gewaehltesPanel() const { return m_panel; }
    void loesche(int id);

private:
    void fuelleListe();
    void fuelleMitglieder();
    void nameGeaendert(QListWidgetItem *item);
    void mitgliedAngekreuzt(QTableWidgetItem *item);
    QListWidget *m_liste;
    QTableWidget *m_mitglieder;
    QLabel *m_kopf;
    QLabel *m_zaehler;
    QWidget *m_rechts;
    int m_panel = 0;
    bool m_fuellt = false;
};

} // namespace tz
