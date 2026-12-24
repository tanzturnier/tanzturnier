// Zeitplan-Display: laufender Block, folgende Blöcke mit voraussichtlicher
// Zeit, Verspätung, Uhr. Läuft ohne Bedienung. Alle Texte kommen fertig (auch
// englisch) von /api/zeitplan und werden nur per textContent eingesetzt.
"use strict";

(function () {
  const wurzel = document.getElementById("wurzel");
  const status = document.getElementById("status");
  let daten = null;
  let versatz = 0;        // Uhr des Turnierrechners minus Uhr dieses Geräts (ms)
  let stand = "";         // Uhrzeit des letzten geladenen Stands
  let port = 0;

  const el = (tag, klasse, text) => {
    const e = document.createElement(tag);
    if (klasse) e.className = klasse;
    if (text !== undefined && text !== null) e.textContent = String(text);
    return e;
  };
  const uhrzeit = () => {
    const d = new Date(Date.now() + versatz);
    return String(d.getHours()).padStart(2, "0") + ":" + String(d.getMinutes()).padStart(2, "0");
  };

  const block = (b, t) => {
    const z = el("div", "block " + b.stand);
    const zeit = el("div", "zeit");
    zeit.appendChild(el("span", "voraus", b.stand === "laeuft" ? "▶ " + t.jetzt : b.zeit));
    if (b.stand !== "laeuft" && b.geplant) zeit.appendChild(el("span", "geplant", t.geplant + " " + b.geplant));
    z.appendChild(zeit);
    const was = el("div", "was");
    was.appendChild(el("div", "turnier", b.turnier || b.text));
    if (b.turnier) was.appendChild(el("div", "runde", b.text));
    z.appendChild(was);
    return z;
  };

  // Was nicht mehr ganz auf den Bildschirm passt, wird gezählt statt abgeschnitten.
  const kuerze = (liste, t) => {
    const bloecke = Array.from(liste.children);
    if (liste.scrollHeight <= liste.clientHeight + 1) return;
    const rest = el("div", "rest", "");
    liste.appendChild(rest);
    let weg = 0;
    while (bloecke.length > 1 && liste.scrollHeight > liste.clientHeight + 1) {
      liste.removeChild(bloecke.pop());
      weg += 1;
      rest.textContent = t.weitere.replace("%1", weg);
    }
  };

  const zeichne = () => {
    if (!daten) return;
    const t = daten.texte;
    document.documentElement.lang = daten.sprache;
    wurzel.replaceChildren();
    const kopf = el("div", "kopf");
    if (daten.logo) { const l = el("img", "logo"); l.src = daten.logo; l.alt = ""; kopf.appendChild(l); }
    const titel = el("div", "titel");
    titel.appendChild(el("h1", "", daten.titel || t.zeitplan));
    titel.appendChild(el("div", "tag", [t.zeitplan, daten.tag].filter(Boolean).join(" · ")));
    kopf.appendChild(titel);
    if (daten.uhr) kopf.appendChild(el("div", "uhr", uhrzeit()));
    wurzel.appendChild(kopf);
    if (daten.hinweise.length) {
      const h = el("div", "hinweise");
      daten.hinweise.forEach((x) => h.appendChild(el("div", "", x)));
      wurzel.appendChild(h);
    }
    const spalten = el("div", "spalten");
    if (!daten.flaechen.length) spalten.appendChild(el("p", "leer", t.leer));
    daten.flaechen.forEach((f) => {
      const s = el("section", "spalte");
      if (f.name || f.verspaetung) {
        const k = el("div", "spaltenkopf");
        k.appendChild(el("h2", "", f.name));
        if (f.verspaetung) k.appendChild(el("div", "verspaetung" + (f.spaet ? " spaet" : ""), f.verspaetung));
        s.appendChild(k);
      }
      const liste = el("div", "liste");
      if (!f.punkte.length) liste.appendChild(el("p", "leer", t.ende));
      f.punkte.forEach((b) => liste.appendChild(block(b, t)));
      s.appendChild(liste);
      spalten.appendChild(s);
    });
    wurzel.appendChild(spalten);
    if (daten.sponsoren.length) {
      const band = el("div", "sponsoren");
      daten.sponsoren.forEach((pfad) => { const b = el("img"); b.src = pfad; b.alt = ""; band.appendChild(b); });
      wurzel.appendChild(band);
    }
    document.querySelectorAll(".liste").forEach((l) => kuerze(l, t));
  };

  const veraltet = (an) => {
    status.hidden = !an;
    if (an) status.textContent = daten ? daten.texte.veraltet.replace("%1", stand) : "Keine Verbindung – verbinde neu …";
  };

  const lade = async () => {
    try {
      const steuerung = new AbortController();
      const frist = setTimeout(() => steuerung.abort(), 8000);
      const antwort = await fetch("/api/zeitplan" + location.search, { cache: "no-store", signal: steuerung.signal });
      const neu = antwort.ok ? await antwort.json() : null;
      clearTimeout(frist);
      if (!neu) throw new Error(String(antwort.status));
      versatz = new Date(neu.serverzeit).getTime() - Date.now();
      const anders = !daten || neu.version !== daten.version;
      daten = neu;
      stand = uhrzeit();
      if (anders) zeichne();
      veraltet(false);
    } catch (e) {
      veraltet(true); // letzter Stand bleibt stehen und ist als veraltet gekennzeichnet
    }
  };

  // Änderungen kommen sofort über den WebSocket; die Abfrage alle 15 s hält die
  // Prognose aktuell und findet nach einem Ausfall von selbst zurück.
  const verbinde = async () => {
    try {
      if (!port) port = (await (await fetch("/api/info", { cache: "no-store" })).json()).websocketPort;
      const ws = new WebSocket("ws://" + location.hostname + ":" + port);
      ws.onopen = lade;
      ws.onmessage = (m) => { try { if (JSON.parse(m.data).ereignis === "geaendert") lade(); } catch (e) { /* ignorieren */ } };
      ws.onclose = () => { port = 0; setTimeout(verbinde, 3000); };
      ws.onerror = () => ws.close();
    } catch (e) {
      setTimeout(verbinde, 3000);
    }
  };

  setInterval(() => { const u = document.querySelector(".uhr"); if (u) u.textContent = uhrzeit(); }, 1000);
  setInterval(lade, 15000);
  window.addEventListener("resize", zeichne);
  lade();
  verbinde();
})();
