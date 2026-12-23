// Verwaltungsseite der digitalen Wertung am Turnierrechner (nur Loopback):
// Runden freigeben/sperren, Gerätestatus, Adress-QR-Codes, WR-PIN-Liste.
// Platzhalter, bis der Schritt „Digis“ im Turnierfenster gebaut ist.
"use strict";

const $ = (id) => document.getElementById(id);
function el(tag, klasse, text) {
  const e = document.createElement(tag);
  if (klasse) e.className = klasse;
  if (text !== undefined && text !== null) e.textContent = String(text);
  return e;
}
function knopf(text, klasse, beiKlick) {
  const b = el("button", klasse, text);
  b.type = "button";
  b.addEventListener("click", beiKlick);
  return b;
}
function qrBild(text, groesse) {
  const img = el("img", "qr");
  img.alt = "QR-Code: " + text;
  img.width = groesse;
  img.height = groesse;
  img.src = "/api/digi/v1/verwaltung/qr?text=" + encodeURIComponent(text);
  return img;
}

async function api(methode, pfad, koerper) {
  try {
    const a = await fetch(pfad, {
      method: methode, cache: "no-store",
      headers: { "Content-Type": "application/json", "X-Tz-Verwaltung": "1" },
      body: koerper === undefined ? undefined : JSON.stringify(koerper),
    });
    zeigeVerbindung(true);
    let json = {};
    try { json = await a.json(); } catch (e) { /* leer */ }
    return { status: a.status, json };
  } catch (e) {
    zeigeVerbindung(false);
    return { status: 0, json: {} };
  }
}

function zeigeVerbindung(an) {
  const v = $("verbindung");
  v.classList.toggle("an", an);
  v.querySelector(".text").textContent = an ? "Server läuft" : "Server nicht erreichbar";
}

function zeigeDialog(titel, inhalt, knoepfe) {
  $("dialogTitel").textContent = titel;
  $("dialogInhalt").replaceChildren(...inhalt);
  const leiste = $("dialogKnoepfe");
  leiste.replaceChildren();
  for (const [text, klasse, aktion] of knoepfe)
    leiste.appendChild(knopf(text, klasse, () => { $("dialog").hidden = true; aktion(); }));
  $("dialog").hidden = false;
}

let letzteAdressen = "";
function zeichneAdressen(adressen) {
  const schluessel = adressen.join("|");
  if (schluessel === letzteAdressen) return; // Bilder nicht ständig neu laden
  letzteAdressen = schluessel;
  const box = $("adressen");
  box.replaceChildren();
  if (!adressen.length) {
    box.appendChild(el("p", "meldung warn", "Keine Netzwerkadresse gefunden. Ist der Rechner mit dem WLAN verbunden?"));
    return;
  }
  adressen.forEach((url, i) => {
    const karte = el("figure", "adresse-karte" + (i === 0 ? " bevorzugt" : ""));
    karte.appendChild(qrBild(url, i === 0 ? 240 : 140));
    const unter = el("figcaption", "", url);
    if (i === 0 && adressen.length > 1) unter.appendChild(el("small", "", " (bevorzugt)"));
    karte.appendChild(unter);
    box.appendChild(karte);
  });
}

function zeichneRunden(runden) {
  const tb = $("runden");
  tb.replaceChildren();
  for (const r of runden) {
    const zeile = el("tr");
    zeile.appendChild(el("td", "", r.turnier));
    zeile.appendChild(el("td", "", r.rundenName));
    zeile.appendChild(el("td", "", r.art === "plaetze" ? "Plätze" : "Kreuze"));
    // Starterbezeichnung der Wettbewerbsart (nur gesendet, wenn nicht „Paare“):
    // Spaltenkopf bleibt, die Zelle nennt sie („8 Formationen“), über textContent.
    zeile.appendChild(el("td", "zahl", typeof r.starter === "string" && r.starter ? r.paare + " " + r.starter : r.paare));
    const aktion = el("td", "aktion");
    if (r.freigabe) {
      if (!r.passt) aktion.appendChild(el("span", "warn-text", "Runde geändert – neu freigeben "));
      if (!r.passt) aktion.appendChild(knopf("Neu freigeben", "knopf haupt", () => setzeFreigabe(r, true)));
      aktion.appendChild(knopf("Sperren", "knopf", () => setzeFreigabe(r, false)));
      if (r.art === "ajs")
        aktion.appendChild(knopf("Nächsten Tanz freigeben", "knopf", () => aktionRunde(r, "tanz_freigeben")));
    } else {
      aktion.appendChild(knopf("Freigeben", "knopf haupt", () => setzeFreigabe(r, true)));
      if (r.art === "ajs")
        aktion.appendChild(knopf("Tanz freigeben", "knopf haupt", () => aktionRunde(r, "tanz_freigeben")));
    }
    zeile.appendChild(aktion);
    tb.appendChild(zeile);
  }
}

async function aktionRunde(r, aktion) {
  const a = await api("POST", "/api/digi/v1/verwaltung/aktion", {
    aktion, turnierId: r.turnierId, runde: r.runde, tanz: r.tanz === undefined ? -1 : r.tanz,
    wer: (window.prompt("Name der Turnierleitung:") || "Verwaltungsseite (lokal)").trim(),
  });
  if (a.status !== 200) window.alert(a.json.text || a.json.fehler || ("Fehler " + a.status));
  aktualisiere();
}

async function aktionGeraet(w, aktion, extra = {}) {
  let begruendung = "";
  if (aktion === "entwurf_verwerfen") {
    begruendung = (window.prompt("Begründung (Pflicht, steht im Protokoll):") || "").trim();
    if (!begruendung) return;
  }
  const name = aktion === "geraetename" || aktion === "binden"
    ? (window.prompt(aktion === "binden" ? "Name für dieses Gerät (optional):" : "Neuer Gerätename:", w.geraetename || "") || "") : "";
  const a = await api("POST", "/api/digi/v1/verwaltung/aktion", Object.assign({
    aktion, wertungsrichterId: w.id, turnierId: extra.turnierId, runde: extra.runde, tanz: extra.tanz,
    name, begruendung, wer: (window.prompt("Name der Turnierleitung:") || "Verwaltungsseite (lokal)").trim(),
  }, extra));
  if (a.status !== 200) window.alert(a.json.text || a.json.fehler || ("Fehler " + a.status));
  aktualisiere();
}

async function setzeFreigabe(r, frei) {
  const a = await api("POST", "/api/digi/v1/verwaltung/freigabe", { turnierId: r.turnierId, runde: r.runde, frei });
  $("rundenFehler").replaceChildren();
  if (a.status !== 200) $("rundenFehler").appendChild(el("p", "meldung fehler", a.json.text || ("Fehler " + a.status)));
  aktualisiere();
}

function seit(sekunden) {
  if (sekunden === null || sekunden === undefined) return "";
  if (sekunden < 60) return "vor " + sekunden + " s";
  return "vor " + Math.floor(sekunden / 60) + " min";
}

function zeichneGeraete(status) {
  const box = $("geraete");
  box.replaceChildren();
  if (!status.freigaben.length) {
    box.appendChild(el("p", "hinweis", "Keine Runde freigegeben. Angemeldete Geräte: " +
      status.wertungsrichter.filter((w) => w.angemeldet).map((w) => w.kennung).join(", ")));
    return;
  }
  for (const f of status.freigaben) {
    box.appendChild(el("h3", "", (f.turnier || "Turnier " + f.turnierId) + " · " + (f.rundenName || "Runde " + (f.runde + 1))
      + (f.passt ? "" : " (geändert)")));
    const tabelle = el("table", "liste");
    const kopf = el("tr");
    for (const k of ["WR", "Name", "Verbindung", "Letzter Kontakt", "Akku", "Fortschritt", "Abgesendet", ""]) kopf.appendChild(el("th", "", k));
    const thead = el("thead"); thead.appendChild(kopf); tabelle.appendChild(thead);
    const tb = el("tbody");
    for (const w of f.wertungsrichter) {
      const z = el("tr");
      z.appendChild(el("td", "kennung", w.kennung));
      z.appendChild(el("td", "", w.name));
      const verb = el("td");
      const v = el("span", "verbindung" + (w.verbunden ? " an" : ""));
      v.appendChild(el("span", "punkt"));
      v.appendChild(el("span", "text", w.angemeldet ? (w.verbunden ? "verbunden" : "getrennt") : "nicht angemeldet"));
      verb.appendChild(v);
      z.appendChild(verb);
      z.appendChild(el("td", "", w.angemeldet ? seit(w.sekundenSeitKontakt) : ""));
      z.appendChild(el("td", "zahl", w.akku === null || w.akku === undefined ? "–" : w.akku + " %" + (w.laedt ? " ⚡" : "")));
      z.appendChild(el("td", "zahl", w.fertig + " / " + w.taenze));
      z.appendChild(el("td", w.abgesendet ? "gut-text" : "", w.abgesendet ? "✓" + (w.warnungBestaetigt ? " (Kreuzzahl abweichend bestätigt)" : "") : "–"));
      const aktion = el("td");
      if (w.angemeldet) {
        aktion.appendChild(knopf("Sitzung beenden", "knopf", () => aktionGeraet(w, "sitzung_beenden")));
        aktion.appendChild(knopf(w.gebunden ? "Bindung lösen" : "Gerät binden", "knopf", () =>
          aktionGeraet(w, w.gebunden ? "loesen" : "binden")));
      }
      if (w.gebunden)
        aktion.appendChild(knopf("Name ändern", "knopf", () => aktionGeraet(w, "geraetename")));
      aktion.appendChild(knopf("Neue PIN", "knopf", () => aktionGeraet(w, "neue_pin")));
      if (!w.abgesendet && w.fertig > 0)
        aktion.appendChild(knopf("Entwurf verwerfen", "knopf gefahr", () => aktionGeraet(w, "entwurf_verwerfen", {
          turnierId: f.turnierId, runde: f.runde, tanz: f.tanz,
        })));
      if (w.abgesendet)
        aktion.appendChild(knopf("Zur Korrektur freigeben", "knopf", async () => {
          // Begründung und Name sind fürs Protokoll der digitalen Wertung Pflicht bzw. erwünscht.
          const begruendung = (window.prompt("Begründung für die Korrektur (Pflicht, steht im Protokoll):") || "").trim();
          if (!begruendung) return;
          const wer = (window.prompt("Ihr Name (Turnierleitung/Protokoll):") || "").trim();
          await api("POST", "/api/digi/v1/verwaltung/entsperren", { turnierId: f.turnierId, runde: f.runde, wertungsrichterId: w.id, begruendung, wer });
          aktualisiere();
        }));
      z.appendChild(aktion);
      tb.appendChild(z);
    }
    tabelle.appendChild(tb);
    box.appendChild(tabelle);
  }
}

async function zeigePins() {
  const a = await api("GET", "/api/digi/v1/verwaltung/pins");
  if (a.status !== 200) return;
  const tb = $("pins");
  tb.replaceChildren();
  for (const p of a.json.pins) {
    const z = el("tr");
    z.appendChild(el("td", "kennung", p.kennung));
    z.appendChild(el("td", "", p.name));
    z.appendChild(el("td", "pin", p.pin));
    const q = el("td");
    q.appendChild(qrBild(p.anmeldeUrl, 120));
    z.appendChild(q);
    tb.appendChild(z);
  }
  $("pinTabelle").hidden = false;
}

async function aktualisiere() {
  const a = await api("GET", "/api/digi/v1/verwaltung/status");
  if (a.status !== 200) return;
  zeichneAdressen(a.json.adressen || []);
  zeichneRunden(a.json.runden || []);
  zeichneGeraete(a.json.status);
}

$("pinsZeigen").addEventListener("click", zeigePins);
$("pinsNeu").addEventListener("click", () => {
  zeigeDialog("Neue PINs erzeugen?", [el("p", "", "Alle bisherigen PINs und QR-Codes werden ungültig, angemeldete Geräte werden abgemeldet. Eine gedruckte PIN-Liste muss neu gedruckt werden.")], [
    ["Neue PINs erzeugen", "knopf gefahr breit", async () => { await api("POST", "/api/digi/v1/verwaltung/pins/neu", {}); zeigePins(); aktualisiere(); }],
    ["Abbrechen", "knopf breit", () => {}],
  ]);
});
aktualisiere();
setInterval(aktualisiere, 2000);
