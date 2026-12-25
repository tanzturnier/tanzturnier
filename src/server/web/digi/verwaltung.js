// Verwaltungsseite der digitalen Wertung am Turnierrechner (nur Loopback):
// Runden freigeben/sperren, Gerätestatus, Adress-QR-Codes, WR-PIN-Liste.
// Platzhalter, bis der Schritt „Digis“ im Turnierfenster gebaut ist.
"use strict";

// Sprache wie die Oberfläche des Programms (kommt mit dem Status). Deutsch
// steht im Code, hier die englischen Texte; Daten übersetzt der Server.
const EN = {
  "Digis – Turnierrechner": "Digital judging – competition computer",
  "Nur an diesem Rechner erreichbar": "Available on this computer only",
  "Adresse für die Geräte": "Address for the devices",
  "Mit der Kamera des Geräts scannen oder die Adresse im Browser eingeben. Gerät und Rechner müssen im selben Netz sein.": "Scan with the camera of the device or enter the address in the browser. Device and computer must be in the same network.",
  "Runden": "Rounds",
  "Turnier": "Competition",
  "Runde": "Round",
  "Wertung": "Judging",
  "Paare": "Couples",
  "Geräte der Wertungsrichter": "Devices of the adjudicators",
  "Wertungsrichter-PIN-Liste": "Adjudicators’ PIN list",
  "Der QR-Code je Wertungsrichter meldet das Gerät ohne PIN an und gilt einmal; danach wird ein neuer erzeugt.": "The QR code of each adjudicator signs the device in without a PIN and is valid once; then a new one is created.",
  "PIN-Liste anzeigen": "Show PIN list",
  "Neue PINs erzeugen": "Create new PINs",
  "WR": "Adj.",
  "Name": "Name",
  "PIN": "PIN",
  "QR-Anmeldung": "QR sign-in",
  "Server läuft": "Server running",
  "Server nicht erreichbar": "Server not reachable",
  "QR-Code: {0}": "QR code: {0}",
  "Werten im Browser ist ausgeschaltet. Die Digi-App findet diesen Rechner selbst.": "Judging in the browser is switched off. The Digi app finds this computer by itself.",
  "Keine Netzwerkadresse gefunden. Ist der Rechner mit dem WLAN verbunden?": "No network address found. Is the computer connected to the Wi-Fi?",
  " (bevorzugt)": " (preferred)",
  "Plätze": "Places",
  "Kreuze": "Marks",
  "Runde geändert – neu freigeben": "Round changed – release again",
  "Neu freigeben": "Release again",
  "Sperren": "Lock",
  "Nächsten Tanz freigeben": "Release next dance",
  "Freigeben": "Release",
  "Countdown starten ({0})": "Start countdown ({0})",
  "Countdown stoppen ({0})": "Stop countdown ({0})",
  "WDSF-Prüfsumme {0}": "WDSF checksum {0}",
  "unterschrieben": "signed",
  "Tanz freigeben": "Release dance",
  "Name der Turnierleitung:": "Name of the official:",
  "Fehler {0}": "Error {0}",
  "Begründung (Pflicht, steht im Protokoll):": "Reason (required, recorded in the log):",
  "Name für dieses Gerät (optional):": "Name for this device (optional):",
  "Neuer Gerätename:": "New device name:",
  "vor {0} s": "{0} s ago",
  "vor {0} min": "{0} min ago",
  "Keine Runde freigegeben. Angemeldete Geräte: {0}": "No round released. Devices signed in: {0}",
  "Turnier {0}": "Competition {0}",
  "Runde {0}": "Round {0}",
  " (geändert)": " (changed)",
  "Verbindung": "Connection",
  "Letzter Kontakt": "Last contact",
  "Akku": "Battery",
  "Fortschritt": "Progress",
  "Abgesendet": "Submitted",
  "verbunden": "connected",
  "getrennt": "disconnected",
  "nicht angemeldet": "not signed in",
  " (Kreuzzahl abweichend bestätigt)": " (different number of marks confirmed)",
  "Sitzung beenden": "End session",
  "Bindung lösen": "Remove binding",
  "Gerät binden": "Bind device",
  "Name ändern": "Change name",
  "Neue PIN": "New PIN",
  "Entwurf verwerfen": "Discard draft",
  "Zur Korrektur freigeben": "Release for correction",
  "Begründung für die Korrektur (Pflicht, steht im Protokoll):": "Reason for the correction (required, recorded in the log):",
  "Ihr Name (Turnierleitung/Protokoll):": "Your name (official/Scrutineer):",
  "Neue PINs erzeugen?": "Create new PINs?",
  "Alle bisherigen PINs und QR-Codes werden ungültig, angemeldete Geräte werden abgemeldet. Eine gedruckte PIN-Liste muss neu gedruckt werden.": "All previous PINs and QR codes become invalid and devices are signed out. A printed PIN list must be printed again.",
  "Abbrechen": "Cancel",
};
let englisch = false, letzteAdressen = "";
function T(deutsch, ...werte) {
  const text = englisch && EN[deutsch] || deutsch;
  return text.replace(/\{(\d)\}/g, (m, i) => werte[i]);
}
// Auch die festen Texte der Seite umstellen; ihr deutscher Text bleibt gemerkt.
const FEST = [];
function setzeSprache(en) {
  if (!FEST.length) {
    const lauf = document.createTreeWalker(document.documentElement, NodeFilter.SHOW_TEXT);
    while (lauf.nextNode()) {
      const text = lauf.currentNode.nodeValue.trim();
      if (EN[text]) FEST.push([lauf.currentNode, text]);
    }
  }
  englisch = en;
  document.documentElement.lang = en ? "en" : "de";
  FEST.forEach(([knoten, text]) => { knoten.nodeValue = T(text); });
  letzteAdressen = "";
}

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
  img.alt = T("QR-Code: {0}", text);
  img.width = groesse;
  img.height = groesse;
  img.src = "/api/digi/v1/verwaltung/qr?text=" + encodeURIComponent(text);
  return img;
}

async function api(methode, pfad, koerper) {
  try {
    const a = await fetch(englisch ? pfad + (pfad.includes("?") ? "&" : "?") + "sprache=en" : pfad, {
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
  v.querySelector(".text").textContent = an ? T("Server läuft") : T("Server nicht erreichbar");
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

function zeichneAdressen(adressen, browser) {
  const schluessel = browser ? adressen.join("|") : "aus";
  if (schluessel === letzteAdressen) return; // Bilder nicht ständig neu laden
  letzteAdressen = schluessel;
  const box = $("adressen");
  box.replaceChildren();
  $("adressHinweis").hidden = !browser;
  $("pinHinweis").hidden = !browser;
  if (!browser) {
    box.appendChild(el("p", "meldung", T("Werten im Browser ist ausgeschaltet. Die Digi-App findet diesen Rechner selbst.")));
    return;
  }
  if (!adressen.length) {
    box.appendChild(el("p", "meldung warn", T("Keine Netzwerkadresse gefunden. Ist der Rechner mit dem WLAN verbunden?")));
    return;
  }
  adressen.forEach((url, i) => {
    const karte = el("figure", "adresse-karte" + (i === 0 ? " bevorzugt" : ""));
    karte.appendChild(qrBild(url, i === 0 ? 240 : 140));
    const unter = el("figcaption", "", url);
    if (i === 0 && adressen.length > 1) unter.appendChild(el("small", "", T(" (bevorzugt)")));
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
    zeile.appendChild(el("td", "", r.art === "ajs" ? "AJS" : r.art === "plaetze" ? T("Plätze") : T("Kreuze")));
    // Starterbezeichnung der Wettbewerbsart (nur gesendet, wenn nicht „Paare“):
    // Spaltenkopf bleibt, die Zelle nennt sie („8 Formationen“), über textContent.
    zeile.appendChild(el("td", "zahl", typeof r.starter === "string" && r.starter ? r.paare + " " + r.starter : r.paare));
    const aktion = el("td", "aktion");
    if (r.freigabe) {
      if (!r.passt) aktion.appendChild(el("span", "warn-text", T("Runde geändert – neu freigeben") + " "));
      if (!r.passt) aktion.appendChild(knopf(T("Neu freigeben"), "knopf haupt", () => setzeFreigabe(r, true)));
      aktion.appendChild(knopf(T("Sperren"), "knopf", () => setzeFreigabe(r, false)));
      if (r.art === "ajs")
        aktion.appendChild(knopf(T("Nächsten Tanz freigeben"), "knopf", () => aktionRunde(r, "tanz_freigeben")));
    } else {
      aktion.appendChild(knopf(T("Freigeben"), "knopf haupt", () => setzeFreigabe(r, true)));
      if (r.art === "ajs")
        aktion.appendChild(knopf(T("Tanz freigeben"), "knopf haupt", () => aktionRunde(r, "tanz_freigeben")));
    }
    zeile.appendChild(aktion);
    tb.appendChild(zeile);
  }
}

async function aktionRunde(r, aktion) {
  const a = await api("POST", "/api/digi/v1/verwaltung/aktion", {
    aktion, turnierId: r.turnierId, runde: r.runde, tanz: r.tanz === undefined ? -1 : r.tanz,
    wer: (window.prompt(T("Name der Turnierleitung:")) || "Verwaltungsseite (lokal)").trim(),
  });
  if (a.status !== 200) window.alert(a.json.text || a.json.fehler || T("Fehler {0}", a.status));
  aktualisiere();
}

const minuten = (s) => Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0");

// Countdown des Tanzes (nur AJS); Vorgabe ist die Musikdauer der WDSF.
async function setzeUhr(f, an) {
  const a = await api("POST", "/api/digi/v1/verwaltung/aktion", {
    aktion: an ? "uhr_starten" : "uhr_stoppen", turnierId: f.turnierId, runde: f.runde, tanz: f.tanz, sekunden: f.dauer,
  });
  if (a.status !== 200) window.alert(a.json.text || a.json.fehler || T("Fehler {0}", a.status));
  aktualisiere();
}

async function aktionGeraet(w, aktion, extra = {}) {
  let begruendung = "";
  if (aktion === "entwurf_verwerfen") {
    begruendung = (window.prompt(T("Begründung (Pflicht, steht im Protokoll):")) || "").trim();
    if (!begruendung) return;
  }
  const name = aktion === "geraetename" || aktion === "binden"
    ? (window.prompt(aktion === "binden" ? T("Name für dieses Gerät (optional):") : T("Neuer Gerätename:"), w.geraetename || "") || "") : "";
  const a = await api("POST", "/api/digi/v1/verwaltung/aktion", Object.assign({
    aktion, wertungsrichterId: w.id, turnierId: extra.turnierId, runde: extra.runde, tanz: extra.tanz,
    name, begruendung, wer: (window.prompt(T("Name der Turnierleitung:")) || "Verwaltungsseite (lokal)").trim(),
  }, extra));
  if (a.status !== 200) window.alert(a.json.text || a.json.fehler || T("Fehler {0}", a.status));
  aktualisiere();
}

async function setzeFreigabe(r, frei) {
  const a = await api("POST", "/api/digi/v1/verwaltung/freigabe", { turnierId: r.turnierId, runde: r.runde, frei });
  $("rundenFehler").replaceChildren();
  if (a.status !== 200) $("rundenFehler").appendChild(el("p", "meldung fehler", a.json.text || T("Fehler {0}", a.status)));
  aktualisiere();
}

function seit(sekunden) {
  if (sekunden === null || sekunden === undefined) return "";
  if (sekunden < 60) return T("vor {0} s", sekunden);
  return T("vor {0} min", Math.floor(sekunden / 60));
}

function zeichneGeraete(status) {
  const box = $("geraete");
  box.replaceChildren();
  if (!status.freigaben.length) {
    box.appendChild(el("p", "hinweis", T("Keine Runde freigegeben. Angemeldete Geräte: {0}",
      status.wertungsrichter.filter((w) => w.angemeldet).map((w) => w.kennung).join(", "))));
    return;
  }
  for (const f of status.freigaben) {
    box.appendChild(el("h3", "", (f.turnier || T("Turnier {0}", f.turnierId)) + " · " + (f.rundenName || T("Runde {0}", f.runde + 1))
      + (f.tanzName ? " · " + f.tanzName : "") + (f.passt ? "" : T(" (geändert)"))));
    if (f.dauer && f.passt) {
      const laeuft = f.uhrRestMs !== null && f.uhrRestMs !== undefined;
      box.appendChild(knopf(laeuft ? T("Countdown stoppen ({0})", minuten(Math.max(0, Math.ceil(f.uhrRestMs / 1000))))
        : T("Countdown starten ({0})", minuten(f.dauer)), "knopf", () => setzeUhr(f, !laeuft)));
    }
    const tabelle = el("table", "liste");
    const kopf = el("tr");
    for (const k of ["WR", "Name", "Verbindung", "Letzter Kontakt", "Akku", "Fortschritt", "Abgesendet", ""]) kopf.appendChild(el("th", "", k && T(k)));
    const thead = el("thead"); thead.appendChild(kopf); tabelle.appendChild(thead);
    const tb = el("tbody");
    for (const w of f.wertungsrichter) {
      const z = el("tr");
      z.appendChild(el("td", "kennung", w.kennung));
      z.appendChild(el("td", "", w.name));
      const verb = el("td");
      const v = el("span", "verbindung" + (w.verbunden ? " an" : ""));
      v.appendChild(el("span", "punkt"));
      v.appendChild(el("span", "text", w.angemeldet ? (w.verbunden ? T("verbunden") : T("getrennt")) : T("nicht angemeldet")));
      verb.appendChild(v);
      z.appendChild(verb);
      z.appendChild(el("td", "", w.angemeldet ? seit(w.sekundenSeitKontakt) : ""));
      z.appendChild(el("td", "zahl", w.akku === null || w.akku === undefined ? "–" : w.akku + " %" + (w.laedt ? " ⚡" : "")));
      z.appendChild(el("td", "zahl", w.fertig + " / " + w.taenze));
      z.appendChild(el("td", w.abgesendet ? "gut-text" : "", w.abgesendet ? "✓" + (w.unterschrieben ? " " + T("unterschrieben") : "")
        + (w.wdsf >= 0 ? " · " + T("WDSF-Prüfsumme {0}", String(w.wdsf).padStart(4, "0")) : "")
        + (w.warnungBestaetigt ? T(" (Kreuzzahl abweichend bestätigt)") : "") : "–"));
      const aktion = el("td");
      if (w.angemeldet) {
        aktion.appendChild(knopf(T("Sitzung beenden"), "knopf", () => aktionGeraet(w, "sitzung_beenden")));
        aktion.appendChild(knopf(w.gebunden ? T("Bindung lösen") : T("Gerät binden"), "knopf", () =>
          aktionGeraet(w, w.gebunden ? "loesen" : "binden")));
      }
      if (w.gebunden)
        aktion.appendChild(knopf(T("Name ändern"), "knopf", () => aktionGeraet(w, "geraetename")));
      aktion.appendChild(knopf(T("Neue PIN"), "knopf", () => aktionGeraet(w, "neue_pin")));
      if (!w.abgesendet && w.fertig > 0)
        aktion.appendChild(knopf(T("Entwurf verwerfen"), "knopf gefahr", () => aktionGeraet(w, "entwurf_verwerfen", {
          turnierId: f.turnierId, runde: f.runde, tanz: f.tanz,
        })));
      if (w.abgesendet)
        aktion.appendChild(knopf(T("Zur Korrektur freigeben"), "knopf", async () => {
          // Begründung und Name sind fürs Protokoll der digitalen Wertung Pflicht bzw. erwünscht.
          const begruendung = (window.prompt(T("Begründung für die Korrektur (Pflicht, steht im Protokoll):")) || "").trim();
          if (!begruendung) return;
          const wer = (window.prompt(T("Ihr Name (Turnierleitung/Protokoll):")) || "").trim();
          await api("POST", "/api/digi/v1/verwaltung/entsperren", { turnierId: f.turnierId, runde: f.runde, tanz: f.tanz, wertungsrichterId: w.id, begruendung, wer });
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
    if (p.anmeldeUrl) q.appendChild(qrBild(p.anmeldeUrl, 120));
    z.appendChild(q);
    tb.appendChild(z);
  }
  $("pinTabelle").hidden = false;
}

async function aktualisiere() {
  const a = await api("GET", "/api/digi/v1/verwaltung/status");
  if (a.status !== 200) return;
  if ((a.json.sprache === "en") !== englisch) { setzeSprache(a.json.sprache === "en"); aktualisiere(); return; }
  zeichneAdressen(a.json.adressen || [], a.json.browser !== false);
  zeichneRunden(a.json.runden || []);
  zeichneGeraete(a.json.status);
}

$("pinsZeigen").addEventListener("click", zeigePins);
$("pinsNeu").addEventListener("click", () => {
  zeigeDialog(T("Neue PINs erzeugen?"), [el("p", "", T("Alle bisherigen PINs und QR-Codes werden ungültig, angemeldete Geräte werden abgemeldet. Eine gedruckte PIN-Liste muss neu gedruckt werden."))], [
    [T("Neue PINs erzeugen"), "knopf gefahr breit", async () => { await api("POST", "/api/digi/v1/verwaltung/pins/neu", {}); zeigePins(); aktualisiere(); }],
    [T("Abbrechen"), "knopf breit", () => {}],
  ]);
});
aktualisiere();
setInterval(aktualisiere, 2000);
