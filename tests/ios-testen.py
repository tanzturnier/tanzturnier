#!/usr/bin/env python3
"""mobil/ios/testen.py mit nachgebautem xcodebuild und simctl: Auf GitHub startete der Simulator nicht, der Job hing (2027-01-02)."""
import os
import pathlib
import subprocess
import sys
import tempfile
import unittest

SKRIPT = pathlib.Path(__file__).resolve().parent.parent / "mobil/ios/testen.py"
FALSCH = r'''#!/bin/bash
echo "$(basename "$0") $*" >> "$ORT/aufrufe"
case "$*" in
build-for-testing*) exit "${BAU:-0}" ;;
"simctl list"*) echo '{"devices": {"com.apple.iOS-27": [{"name": "iPhone 17 Pro", "deviceTypeIdentifier": "typ"}]}}' ;;
"simctl create"*) n=$(($(cat "$ORT/n" 2>/dev/null || echo 0) + 1)); echo $n > "$ORT/n"; echo "SIM-$n" ;;
"simctl bootstatus"*) [ "$FALL" != boot ] || sleep 60 ;;
test-without-building*)
    [ "$FALL" = nie ] && sleep 60
    [ "$FALL" = langsam ] && sleep 7
    [ "$FALL" = einmal ] && [ "$(cat "$ORT/n")" = 1 ] && sleep 60
    [ "$FALL" = abbruch ] && exit 70
    echo "Test Suite 'All tests' started at jetzt"
    [ "$FALL" = haengt ] && sleep 60
    [ "$FALL" != rot ] || exit 65 ;;
esac
'''


class Testen(unittest.TestCase):
    def fahre(self, fall, **mehr):
        with tempfile.TemporaryDirectory() as ort:
            for name in ("xcrun", "xcodebuild"):
                datei = pathlib.Path(ort, name)
                datei.write_text(FALSCH)
                datei.chmod(0o755)
            umgebung = dict(os.environ, PATH=f"{ort}:{os.environ['PATH']}", ORT=ort, FALL=fall, DIGI_TEST_MINUTE="1", **mehr)
            r = subprocess.run([sys.executable, str(SKRIPT)], env=umgebung, capture_output=True, text=True, timeout=50)
            aufrufe = pathlib.Path(ort, "aufrufe").read_text().splitlines()
        # Jeder angelegte Simulator ist wieder weg, ein fremder wird nie angefasst.
        weg = [a.split()[-1] for a in aufrufe if a.startswith("xcrun simctl delete")]
        self.assertEqual(weg, [f"SIM-{i + 1}" for i in range(sum("simctl create" in a for a in aufrufe))])
        return r.returncode, sum("test-without-building" in a for a in aufrufe), len(weg), r.stdout

    def test_gruen(self):
        self.assertEqual(self.fahre("gut")[:3], (0, 1, 1))

    def test_langsamer_beginn_ist_kein_haenger(self):
        # Auf GitHub vergingen in einem grünen Lauf 4,4 Minuten bis zum ersten Test.
        self.assertEqual(self.fahre("langsam")[:3], (0, 1, 1))

    def test_zweiter_versuch_hilft(self):
        self.assertEqual(self.fahre("einmal")[:3], (0, 2, 2))

    def test_simulator_startet_nie(self):
        for fall, tests in (("nie", 2), ("abbruch", 2), ("boot", 0)):
            with self.subTest(fall):
                code, laeufe, simulatoren, aus = self.fahre(fall)
                self.assertEqual((code, laeufe, simulatoren), (75, tests, 2))
                self.assertIn("::error::Der Simulator startet", aus)

    def test_fehler_der_app_wird_nicht_wiederholt(self):
        for fall in ("rot", "haengt"):
            with self.subTest(fall):
                code, laeufe, simulatoren, aus = self.fahre(fall)
                self.assertEqual((code, laeufe, simulatoren), (1, 1, 1))
                # Nur beim Hänger: Das Protokoll muss zeigen, woran es lag.
                self.assertEqual("Zustand des Rechners" in aus, fall == "haengt")

    def test_bau_gescheitert(self):
        self.assertEqual(self.fahre("gut", BAU="65")[:3], (1, 0, 0))


if __name__ == "__main__":
    unittest.main()
