"""Das Hallennetz zum Stören: eine TCP-Weiterleitung zwischen zwei Rechnern auf diesem Gerät.

Alles läuft über 127.0.0.1. Verzögert wird je Richtung, die Reihenfolge bleibt wie bei TCP erhalten.
"""
import asyncio
import random
import threading


class Strecke:
    def __init__(self, zielport, startwert=1):
        self.zielport = zielport
        self.verzoegerung = 0.0  # Sekunden je Richtung
        self.schwankung = 0.0    # bis zu so viel obendrauf, zufällig
        self.haengt = False      # Verbindungen bleiben offen, aber nichts kommt mehr an
        self.getrennt = False    # Kabel gezogen: bestehende Verbindungen weg, neue abgewiesen
        self.bytes = 0
        self.verbindungen = 0
        self._zufall = random.Random(startwert)
        self._schreiber = set()
        self._schleife = asyncio.new_event_loop()
        bereit = threading.Event()
        self._faden = threading.Thread(target=self._laufe, args=(bereit,), daemon=True)
        self._faden.start()
        bereit.wait(10)

    def _laufe(self, bereit):
        asyncio.set_event_loop(self._schleife)

        async def beginne():
            self._dienst = await asyncio.start_server(self._annehmen, "127.0.0.1", 0)
            self.port = self._dienst.sockets[0].getsockname()[1]
            bereit.set()
        self._schleife.create_task(beginne())
        self._schleife.run_forever()

    async def _annehmen(self, lesen, schreiben):
        if self.getrennt:
            schreiben.close()
            return
        try:
            hin_lesen, hin_schreiben = await asyncio.open_connection("127.0.0.1", self.zielport)
        except OSError:  # der Rechner dahinter ist aus
            schreiben.close()
            return
        self.verbindungen += 1
        self._schreiber |= {schreiben, hin_schreiben}
        await asyncio.gather(self._leite(lesen, hin_schreiben), self._leite(hin_lesen, schreiben))
        self._schreiber -= {schreiben, hin_schreiben}

    async def _leite(self, lesen, schreiben):
        """Liest sofort und stellt verspätet zu; so begrenzt die Verzögerung nicht den Durchsatz."""
        schlange = asyncio.Queue()

        async def stelle_zu():
            faellig = 0.0
            while True:
                ankunft, daten = await schlange.get()
                faellig = max(faellig, ankunft + self.verzoegerung + self._zufall.uniform(0, self.schwankung))
                await asyncio.sleep(max(0.0, faellig - self._schleife.time()))
                while self.haengt:
                    await asyncio.sleep(0.05)
                if not daten:
                    break
                schreiben.write(daten)
                await schreiben.drain()
            schreiben.close()
        zusteller = self._schleife.create_task(stelle_zu())
        try:
            while daten := await lesen.read(65536):
                self.bytes += len(daten)
                schlange.put_nowait((self._schleife.time(), daten))
        except OSError:
            pass
        schlange.put_nowait((self._schleife.time(), b""))
        try:
            await zusteller
        except OSError:
            pass

    def stoere(self, verzoegerung=0.0, schwankung=0.0):
        self.verzoegerung, self.schwankung = verzoegerung, schwankung

    def ziehe_kabel(self):
        self.getrennt = True
        self._schleife.call_soon_threadsafe(lambda: [s.transport.abort() for s in list(self._schreiber)])

    def stecke_kabel(self, zielport=None):
        if zielport:
            self.zielport = zielport
        self.getrennt = False

    def beende(self):
        self.ziehe_kabel()
        self._schleife.call_soon_threadsafe(self._schleife.stop)
        self._faden.join(5)
