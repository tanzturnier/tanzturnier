#!/usr/bin/env python3
"""Prüft werkzeuge/codegroesse.py ohne clang-tidy: Ausgabe lesen, Klassen zählen, Vergleich mit der Liste."""
import importlib.util, os, pathlib, unittest

pfad = pathlib.Path(__file__).resolve().parent.parent / "werkzeuge" / "codegroesse.py"
spec = importlib.util.spec_from_file_location("codegroesse", pfad)
cg = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cg)

A, B = "src/app/a.cpp", "src/app/b.cpp"
K = lambda name="lang", datei=A, mass="zeilen": (mass, datei, name)
W = lambda wert, name="lang", datei=A, mass="zeilen": (mass, datei, name, wert, 7)


def vergleich(werte, liste, gemessen=(A, B), gibt_es=lambda d: True):
    return cg.vergleiche(werte, liste, set(gemessen), gibt_es)


class Ausgabe(unittest.TestCase):
    TEXT = """/x/src/app/a.cpp:107:26: warning: function 'eins' has cognitive complexity of 33 (threshold 25) [x]
/x/src/app/a.cpp:447:6: warning: function 'zwei' exceeds recommended size/complexity thresholds [x]
/x/src/app/a.cpp:447:6: note: 115 lines including whitespace and comments (threshold 80)
/x/src/app/a.cpp:500:6: warning: lambda has cognitive complexity of 40 (threshold 25) [x]
/x/src/app/fremd.h:5:6: warning: function 'fremd' has cognitive complexity of 99 (threshold 25) [x]
"""

    def test_werte(self):
        self.assertEqual(cg.lies_ausgabe(self.TEXT, A), [
            ("komplex", A, "eins", 33, 107), ("zeilen", A, "zwei", 115, 447), ("komplex", A, "(lambda)", 40, 500)])


class Klassen(unittest.TestCase):
    def test_ueber_mehrere_dateien_ohne_aufrufe(self):
        methode = "void Dienst::tu(int a)\n{\n" + "    QString::number(a);\n" * 600 + "}\n"
        frei = "static int frei()\n{\n" + "    QTimer::singleShot(0);\n" * 2000 + "}\n"
        self.assertEqual(cg.miss_klassen([(A, methode + frei), (B, methode)]), [("klasse", "-", "Dienst", 1206, 0)])

    def test_schreibweisen(self):
        for kopf in ("Dienst::Dienst(QObject *p)", "Dienst::~Dienst()", "QList<int> ns::Dienst::werte() const",
                     "const QString &Dienst::name(", "bool Dienst::operator==(const Dienst &a)"):
            with self.subTest(kopf):
                text = kopf + "\n{\n" + "    x();\n" * 1000 + "}\n"
                self.assertEqual([w[2] for w in cg.miss_klassen([(A, text)])], ["Dienst"])


class Vergleich(unittest.TestCase):
    def test_altbestand_darf_bleiben_und_schrumpfen(self):
        self.assertEqual(vergleich([W(100)], {K(): [100]})[0], [])
        verstoesse, neu, _ = vergleich([W(90)], {K(): [100]})
        self.assertEqual((verstoesse, neu), ([], {K(): [90]}))

    def test_wachsen_und_neues_faellt_auf(self):
        self.assertEqual(vergleich([W(101)], {K(): [100]})[0], [(K(), 101, 7, 100)])
        self.assertEqual(vergleich([W(81)], {})[0], [(K(), 81, 7, None)])

    def test_gleicher_name_zweimal_in_einer_datei(self):
        liste = {K(): [300, 100]}
        self.assertEqual(vergleich([W(100), W(300)], liste)[0], [])
        self.assertEqual(len(vergleich([W(300), W(101)], liste)[0]), 1)
        self.assertEqual(len(vergleich([W(300), W(100), W(90)], liste)[0]), 1)

    def test_verkleinertes_verschwindet_aus_der_liste(self):
        self.assertEqual(vergleich([], {K(): [100]})[1], {})

    def test_nicht_gemessenes_bleibt_stehen(self):
        self.assertEqual(vergleich([], {K(): [100]}, gemessen=())[1], {K(): [100]})

    def test_verschieben_ist_kein_neuer_verstoss(self):
        verstoesse, neu, verschoben = vergleich([W(100, datei=B)], {K(): [100]})
        self.assertEqual((verstoesse, neu, len(verschoben)), ([], {K(datei=B): [100]}, 1))

    def test_umbenannte_datei(self):
        self.assertEqual(vergleich([W(100, datei=B)], {K(): [100]}, gemessen=(B,), gibt_es=lambda d: d == B)[0], [])

    def test_kopie_ist_kein_verschieben(self):
        self.assertEqual(len(vergleich([W(100), W(100, datei=B)], {K(): [100]})[0]), 1)
        # Die alte Datei wurde nicht gemessen: Dort steht die Funktion womöglich noch.
        self.assertEqual(len(vergleich([W(100, datei=B)], {K(): [100]}, gemessen=(B,))[0]), 1)

    def test_klasse_hat_wenig_luft(self):
        k, w = ("klasse", "-", "Gross"), lambda n: ("klasse", "-", "Gross", n, 0)
        self.assertEqual(vergleich([w(2040)], {k: [2000]})[0], [])
        self.assertEqual(len(vergleich([w(2041)], {k: [2000]})[0]), 1)
        # Die Luft wandert beim Einfrieren nicht in die Liste, sonst wüchse die Klasse schrittweise.
        self.assertEqual(vergleich([w(2040)], {k: [2000]})[1], {k: [2000]})


class Liste(unittest.TestCase):
    def test_hin_und_zurueck(self):
        liste = {K(): [300, 100], K(mass="komplex"): [30]}
        self.assertEqual(cg.lies_liste(cg.schreibe_liste(liste, "Darwin 22")), (liste, "Darwin 22"))

    def test_anheben_von_hand_faellt_auf(self):
        alt = {K(): [100]}
        self.assertEqual(len(cg.angehoben({K(): [200]}, alt, [W(100)])), 1)
        self.assertEqual(len(cg.angehoben({K(): [100], K("neu"): [90]}, alt, [W(100)])), 1)
        self.assertEqual(cg.angehoben({K(): [90]}, alt, [W(90)]), [])
        self.assertEqual(cg.angehoben({K(datei=B): [100]}, alt, [W(100, datei=B)]), [])

    def test_eingecheckte_liste_ist_lesbar(self):
        eintraege, womit = cg.lies_liste((pfad.parent / "codegroesse.txt").read_text(encoding="utf-8"))
        self.assertTrue(womit)
        self.assertTrue(all(cg.im_umfang(k[1]) for k in eintraege if k[0] != "klasse"))


if __name__ == "__main__":
    unittest.main()
