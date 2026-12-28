// Self-Service-Check-in: Suchen, Turniere bestätigen, fertig. Danach und nach
// einer Pause springt die Seite zurück, damit niemand die Daten des Vorgängers
// sieht. Alle Daten kommen per textContent auf die Seite, nie als HTML.
"use strict";

(function () {
  const EN = {
    "Tanzturnier – Check-in": "Tanzturnier – Check-in",
    "Terminal koppeln": "Pair terminal",
    "Bitte den Kopplungscode eingeben. Er steht am Hauptrechner unter „Turnier → Check-in-Terminal …“.": "Please enter the pairing code. It is shown on the main computer under “Competition → Check-in terminal …”.",
    "Kopplungscode": "Pairing code",
    "Koppeln": "Pair",
    "Der Code stimmt nicht.": "The code is not correct.",
    "Zu viele falsche Eingaben. Bitte {0} s warten.": "Too many wrong entries. Please wait {0} s.",
    "Willkommen zum Check-in": "Welcome to check-in",
    "Bitte den Nachnamen oder die Startnummer eingeben oder den Code scannen.": "Please enter your surname or start number, or scan your code.",
    "Bitte den Code scannen oder die ID-Nummer eingeben.": "Please scan your code or enter your ID number.",
    "Nachname, Startnummer oder ID": "Surname, start number or ID",
    "ID-Nummer oder Code": "ID number or code",
    "Suchen": "Search",
    "Dazu haben wir heute keine Meldung gefunden. Bitte die Eingabe prüfen oder zum Check-in-Schalter gehen.": "We found no entry for this today. Please check your input or go to the check-in desk.",
    "Das passt auf zu viele. Bitte den ganzen Nachnamen, auch mit Vornamen, oder die Startnummer eingeben.": "Too many matches. Please enter your full surname, with first name if needed, or your start number.",
    "Wertungsrichter melden sich bitte am Check-in-Schalter.": "Adjudicators, please report to the check-in desk.",
    "Dieser Code gilt hier nicht. Bitte gehen Sie zum Check-in-Schalter.": "This code is not valid here. Please go to the check-in desk.",
    "Wer sind Sie?": "Who are you?",
    "Nicht dabei": "None of these",
    "Zurück": "Back",
    "Das bin ich nicht": "That is not me",
    "Jetzt einchecken": "Check in now",
    "Sie sind schon eingecheckt.": "You are already checked in.",
    "Bitte gehen Sie zum Check-in-Schalter.": "Please go to the check-in desk.",
    "Bitte auswählen, wo Sie starten.": "Please select where you are starting.",
    "eingecheckt": "checked in",
    "eingecheckt um {0} Uhr": "checked in at {0}",
    "hier nicht eingecheckt": "not checked in here",
    "Beginn {0} Uhr": "starts at {0}",
    "Hier ist eine Abwesenheit vermerkt. Bitte zum Schalter.": "You are recorded as absent. Please go to the desk.",
    "Die erste Runde steht schon fest. Bitte sofort zum Schalter.": "The first round has already been set. Please go to the desk immediately.",
    "Das Startgeld ist noch offen. Bitte zum Schalter.": "The entry fee is still due. Please go to the desk.",
    "Startnummer": "Start number",
    "Sie sind eingecheckt": "You are checked in",
    "Für mindestens ein Turnier müssen Sie noch zum Check-in-Schalter.": "For at least one competition you still need to go to the check-in desk.",
    "Das Startgeld ist noch offen. Bitte am Schalter bezahlen.": "The entry fee is still due. Please pay at the desk.",
    "Fertig": "Done",
    "Das hat nicht geklappt. Sie sind noch nicht eingecheckt. Bitte gehen Sie zum Check-in-Schalter.": "That did not work. You are not checked in yet. Please go to the check-in desk.",
    "Keine Antwort vom Hauptrechner. Bitte noch einmal suchen und den Stand prüfen oder zum Check-in-Schalter gehen.": "No answer from the main computer. Please search again and check the status, or go to the check-in desk.",
    "Zurzeit keine Verbindung. Bitte gehen Sie zum Check-in-Schalter.": "No connection at the moment. Please go to the check-in desk.",
  };
  const PAUSE_MS = 40000, FERTIG_MS = 12000, TAKT_MS = 8000, FRIST_MS = 8000;
  const SITZUNG = "tz-terminal-sitzung";
  const kopf = document.getElementById("kopf");
  const wurzel = document.getElementById("wurzel");
  const status = document.getElementById("status");
  let sitzung = "";
  try { sitzung = localStorage.getItem(SITZUNG) || ""; } catch (e) { /* ohne Speicher: je Laden neu koppeln */ }
  let info = null;       // Antwort von /api/terminal/start
  let wahl = "";         // am Terminal gewählte Sprache, bis zur nächsten Rückkehr
  let zeichne = null;    // aktuelle Ansicht neu zeichnen (Sprachwechsel)
  let ansicht = "";
  let ruhe = 0;
  let lauf = 0;          // zählt Ansichten; Antworten einer verlassenen Ansicht zählen nicht mehr

  const sprache = () => wahl || (info && info.sprache === "en" ? "en" : "de");
  const T = (text, ...werte) => (sprache() === "en" && EN[text] || text).replace(/\{(\d)\}/g, (m, i) => werte[i]);
  const el = (tag, klasse, text) => {
    const e = document.createElement(tag);
    if (klasse) e.className = klasse;
    if (text !== undefined && text !== null) e.textContent = String(text);
    return e;
  };
  const knopf = (text, klasse, tun) => {
    const k = el("button", "knopf " + klasse, text);
    k.type = "button";
    k.onclick = tun;
    return k;
  };

  const abmelden = () => {
    sitzung = "";
    info = null;
    try { localStorage.removeItem(SITZUNG); } catch (e) { /* nichts gespeichert */ }
    zeigeKopplung();
  };
  // Antwort { status, daten }; status 0 = keine Verbindung oder keine Antwort.
  const frage = async (pfad, rumpf) => {
    const steuerung = new AbortController();
    const frist = setTimeout(() => steuerung.abort(), FRIST_MS);
    try {
      const a = await fetch(pfad + (sprache() === "en" ? "?sprache=en" : ""), {
        method: rumpf ? "POST" : "GET", cache: "no-store", signal: steuerung.signal,
        headers: Object.assign({ Authorization: "Bearer " + sitzung }, rumpf ? { "Content-Type": "application/json" } : {}),
        body: rumpf ? JSON.stringify(rumpf) : undefined,
      });
      const daten = await a.json().catch(() => null);
      return { status: a.status, daten };
    } catch (e) {
      return { status: 0, daten: null };
    } finally {
      clearTimeout(frist);
    }
  };

  const zeigeKopf = () => {
    document.documentElement.lang = sprache();
    document.title = T("Tanzturnier – Check-in");
    kopf.replaceChildren();
    const t = el("div", "titel", info ? info.veranstaltung : "Check-in");
    const d = info && /^\d{4}-\d{2}-\d{2}$/.test(info.tag) ? new Date(info.tag + "T12:00:00") : null;
    if (d) t.appendChild(el("div", "tag", d.toLocaleDateString(sprache() === "en" ? "en-GB" : "de-DE", { weekday: "long", day: "numeric", month: "long", year: "numeric" })));
    kopf.appendChild(t);
    const andere = sprache() === "en" ? "de" : "en"; // jede Sprache in ihrer eigenen Schreibweise
    const s = el("button", "sprache");
    s.type = "button";
    const f = el("img");
    f.src = "/flaggen/" + (andere === "en" ? "GBR" : "GER") + ".png";
    f.alt = "";
    s.append(f, el("span", "", andere === "en" ? "English" : "Deutsch"));
    s.lang = andere;
    s.onclick = () => { wahl = andere; if (zeichne) zeichne(); };
    kopf.appendChild(s);
    status.textContent = T("Zurzeit keine Verbindung. Bitte gehen Sie zum Check-in-Schalter.");
  };
  // Neue Ansicht: Kopf, leerer Inhalt, Rückkehr nach `ms` ohne Bedienung.
  const beginne = (name, neu, ms, klasse) => {
    ansicht = name;
    zeichne = neu;
    lauf += 1;
    zeigeKopf();
    wurzel.className = klasse || "";
    wurzel.replaceChildren();
    warte(ms);
  };
  let pause = 0;
  const warte = (ms) => {
    clearTimeout(ruhe);
    pause = ms;
    if (ms) ruhe = setTimeout(() => { wahl = ""; zeigeStart(); }, ms);
  };
  const zurueck = () => { wahl = ""; zeigeStart(); };
  ["pointerdown", "keydown"].forEach((art) => document.addEventListener(art, () => warte(pause), true));

  // Suche und Auswahl teilen sich den Weg: Antwort auswerten, sonst Meldung auf der Startseite.
  const auswerten = async (pfad, rumpf) => {
    const meiner = lauf;
    const a = await frage(pfad, rumpf);
    if (meiner !== lauf) return;
    if (a.status === 401) { abmelden(); return; }
    const d = a.daten;
    if (a.status !== 200 || !d) {
      zeigeStart("Keine Antwort vom Hauptrechner. Bitte noch einmal suchen und den Stand prüfen oder zum Check-in-Schalter gehen.");
      return;
    }
    const p = pfad.endsWith("/paar") ? d : d.paar;
    if (p) zeigePaar(p);
    else if (d.art === "auswahl") zeigeAuswahl(d.treffer);
    else if (d.art === "viele") zeigeStart("Das passt auf zu viele. Bitte den ganzen Nachnamen, auch mit Vornamen, oder die Startnummer eingeben.", rumpf.eingabe);
    else if (d.art === "altcode") zeigeStart("Dieser Code gilt hier nicht. Bitte gehen Sie zum Check-in-Schalter.");
    else if (d.art === "wertungsrichter") zeigeStart("Wertungsrichter melden sich bitte am Check-in-Schalter.");
    else zeigeStart("Dazu haben wir heute keine Meldung gefunden. Bitte die Eingabe prüfen oder zum Check-in-Schalter gehen.", rumpf.eingabe);
  };

  function zeigeKopplung(meldung) {
    beginne("kopplung", () => zeigeKopplung(meldung), 0);
    status.hidden = true;
    wurzel.appendChild(el("h1", "", T("Terminal koppeln")));
    wurzel.appendChild(el("p", "", T("Bitte den Kopplungscode eingeben. Er steht am Hauptrechner unter „Turnier → Check-in-Terminal …“.")));
    const form = el("form");
    const feld = el("input");
    feld.type = "text"; feld.autocomplete = "off"; feld.autocapitalize = "characters"; feld.spellcheck = false; feld.maxLength = 16;
    feld.setAttribute("aria-label", T("Kopplungscode"));
    const los = el("button", "knopf haupt", T("Koppeln"));
    form.append(feld, los);
    form.onsubmit = async (e) => {
      e.preventDefault();
      los.disabled = true;
      const a = await frage("/api/kopplung/terminal", { code: feld.value, geraet: "Check-in-Terminal" });
      if (a.status === 200 && a.daten && a.daten.sitzung) {
        sitzung = a.daten.sitzung;
        try { localStorage.setItem(SITZUNG, sitzung); } catch (err) { /* gilt dann bis zum Neuladen */ }
        await pruefe();
        return;
      }
      zeigeKopplung(a.status === 0 ? ["Zurzeit keine Verbindung. Bitte gehen Sie zum Check-in-Schalter."]
        : a.status === 429 ? ["Zu viele falsche Eingaben. Bitte {0} s warten.", a.daten && a.daten.sekunden || 30] : ["Der Code stimmt nicht."]);
    };
    wurzel.appendChild(form);
    if (meldung) wurzel.appendChild(el("div", "meldung", T(...meldung)));
    feld.focus();
  }

  function zeigeStart(meldung, eingabe) {
    if (!info) { zeigeKopplung(); return; }
    beginne("start", () => zeigeStart(meldung, eingabe), meldung || eingabe || wahl ? PAUSE_MS : 0);
    wurzel.appendChild(el("h1", "", T("Willkommen zum Check-in")));
    wurzel.appendChild(el("p", "", T(info.nurKennung ? "Bitte den Code scannen oder die ID-Nummer eingeben."
      : "Bitte den Nachnamen oder die Startnummer eingeben oder den Code scannen.")));
    const form = el("form");
    const feld = el("input");
    feld.type = "text"; feld.autocomplete = "off"; feld.autocapitalize = "off"; feld.spellcheck = false; feld.maxLength = 100;
    feld.value = eingabe || "";
    const name = T(info.nurKennung ? "ID-Nummer oder Code" : "Nachname, Startnummer oder ID");
    feld.placeholder = name;
    feld.setAttribute("aria-label", name);
    const los = el("button", "knopf haupt", T("Suchen"));
    form.append(feld, los);
    form.onsubmit = (e) => {
      e.preventDefault();
      if (!feld.value.trim() || los.disabled) { feld.focus(); return; }
      los.disabled = true;
      auswerten("/api/terminal/suche", { eingabe: feld.value });
    };
    wurzel.appendChild(form);
    if (meldung) {
      const m = el("div", "meldung", T(meldung));
      m.setAttribute("role", "alert");
      wurzel.appendChild(m);
    }
    feld.focus();
    feld.select();
  }

  function zeigeAuswahl(treffer) {
    beginne("auswahl", () => zeigeAuswahl(treffer), PAUSE_MS);
    wurzel.appendChild(el("h1", "", T("Wer sind Sie?")));
    const liste = el("div", "auswahl");
    treffer.forEach((t) => {
      const k = knopf(t.name, "", () => {
        liste.querySelectorAll("button").forEach((b) => { b.disabled = true; });
        auswerten("/api/terminal/paar", { id: t.id });
      });
      k.appendChild(el("span", "verein", t.verein));
      liste.appendChild(k);
    });
    wurzel.appendChild(liste);
    const unten = el("div", "knoepfe");
    unten.appendChild(knopf(T("Nicht dabei"), "", zurueck));
    wurzel.appendChild(unten);
  }

  const WARUM = {
    abwesend: "Hier ist eine Abwesenheit vermerkt. Bitte zum Schalter.",
    begonnen: "Die erste Runde steht schon fest. Bitte sofort zum Schalter.",
    startgeld: "Das Startgeld ist noch offen. Bitte zum Schalter.",
  };
  // Eine Zeile je Turnier; `gewaehlt` (Set) macht offene Turniere antippbar.
  const zeile = (t, gewaehlt, beiWahl) => {
    const antippen = gewaehlt && t.lage === "offen";
    const z = el(antippen ? "button" : "div", "turnier " + t.lage);
    const haken = el("span", "haken", t.lage === "schalter" ? "!" : t.lage === "da" || antippen ? "✓" : "");
    haken.setAttribute("aria-hidden", "true");
    const was = el("span", "was");
    was.appendChild(el("div", "name", t.turnier));
    const lage = t.lage === "da" ? (t.um ? T("eingecheckt um {0} Uhr", t.um) : T("eingecheckt")) : t.lage === "schalter" ? T(WARUM[t.warum])
      : !gewaehlt ? T("hier nicht eingecheckt") : t.uhrzeit ? T("Beginn {0} Uhr", t.uhrzeit) : "";
    was.appendChild(el("div", "lage", lage));
    z.append(haken, was);
    if (t.startnummer > 0) {
      const n = el("span", "nummer");
      n.append(el("small", "", T("Startnummer")), String(t.startnummer));
      z.appendChild(n);
    }
    if (antippen) {
      z.type = "button";
      z.setAttribute("role", "checkbox");
      const stelle = () => z.setAttribute("aria-checked", gewaehlt.has(t.id) ? "true" : "false");
      z.onclick = () => { if (!gewaehlt.delete(t.id)) gewaehlt.add(t.id); stelle(); beiWahl(); };
      stelle();
    }
    return z;
  };

  function zeigePaar(p, gewaehlt) {
    const offen = p.turniere.filter((t) => t.lage === "offen");
    gewaehlt = gewaehlt || new Set(offen.map((t) => t.id));
    beginne("paar", () => zeigePaar(p, gewaehlt), PAUSE_MS);
    wurzel.appendChild(el("h1", "", p.name));
    wurzel.appendChild(el("p", "verein", p.verein));
    if (!offen.length)
      wurzel.appendChild(el("p", "", T(p.turniere.some((t) => t.lage === "schalter") ? "Bitte gehen Sie zum Check-in-Schalter." : "Sie sind schon eingecheckt.")));
    else if (offen.length > 1)
      wurzel.appendChild(el("p", "", T("Bitte auswählen, wo Sie starten.")));
    const los = offen.length ? knopf(T("Jetzt einchecken"), "haupt", () => checkeEin(p, gewaehlt)) : null;
    p.turniere.forEach((t) => wurzel.appendChild(zeile(t, gewaehlt, () => { los.disabled = !gewaehlt.size; })));
    const unten = el("div", "knoepfe");
    unten.appendChild(knopf(T(offen.length ? "Das bin ich nicht" : "Zurück"), "", zurueck));
    if (los) { los.disabled = !gewaehlt.size; unten.appendChild(los); }
    wurzel.appendChild(unten);
    if (los) los.focus();
  }

  const checkeEin = async (p, gewaehlt) => {
    const meiner = lauf;
    wurzel.querySelectorAll("button").forEach((b) => { b.disabled = true; });
    ansicht = "bucht";
    warte(0); // die Antwort entscheidet, nicht die Pause
    const a = await frage("/api/terminal/einchecken", { id: p.id, turniere: Array.from(gewaehlt) });
    if (meiner !== lauf) return;
    if (a.status === 401) abmelden();
    else if (a.status === 200 && a.daten) zeigeFertig(a.daten);
    else if (a.status === 0) zeigeStart("Keine Antwort vom Hauptrechner. Bitte noch einmal suchen und den Stand prüfen oder zum Check-in-Schalter gehen.");
    else zeigeStart("Das hat nicht geklappt. Sie sind noch nicht eingecheckt. Bitte gehen Sie zum Check-in-Schalter.");
  };

  function zeigeFertig(p) {
    beginne("fertig", () => zeigeFertig(p), FERTIG_MS, "fertig");
    const h = el("h1", "", "✓ " + T("Sie sind eingecheckt"));
    h.setAttribute("role", "status");
    wurzel.appendChild(h);
    wurzel.appendChild(el("p", "", p.name));
    p.turniere.forEach((t) => wurzel.appendChild(zeile(t)));
    if (p.hinweis) wurzel.appendChild(el("div", "meldung", p.hinweis));
    if (p.turniere.some((t) => t.lage === "schalter")) wurzel.appendChild(el("div", "meldung", T("Für mindestens ein Turnier müssen Sie noch zum Check-in-Schalter.")));
    else if (p.startgeldOffen) wurzel.appendChild(el("div", "meldung", T("Das Startgeld ist noch offen. Bitte am Schalter bezahlen.")));
    const unten = el("div", "knoepfe");
    unten.appendChild(knopf(T("Fertig"), "haupt", zurueck));
    wurzel.appendChild(unten);
  }

  // Der Handscanner tippt und schließt mit Enter ab. Auf der Startseite landet das
  // immer im Suchfeld. In jeder anderen Ansicht beginnt damit der Nächste, sonst
  // drückte das Enter „Jetzt einchecken“ für das Paar davor.
  document.addEventListener("keydown", (e) => {
    if (e.ctrlKey || e.metaKey || e.altKey || e.key.length !== 1) return;
    if (["auswahl", "paar", "fertig"].includes(ansicht) && e.key !== " ") zurueck();
    const feld = ansicht === "start" ? wurzel.querySelector("input") : null;
    if (feld && document.activeElement !== feld) feld.focus();
  });
  document.addEventListener("contextmenu", (e) => e.preventDefault());

  const pruefe = async () => {
    if (!sitzung) { if (ansicht !== "kopplung") zeigeKopplung(); return; }
    const a = await frage("/api/terminal/start");
    if (a.status === 401) { abmelden(); return; }
    status.hidden = a.status === 200;
    if (a.status !== 200 || !a.daten) { if (!ansicht) zeigeKopf(); return; }
    const alt = JSON.stringify(info);
    info = a.daten;
    const feld = wurzel.querySelector("input");
    // Neu zeichnen nur, wenn sich etwas geändert hat und niemand gerade tippt.
    if (!ansicht || ansicht === "kopplung" || (ansicht === "start" && alt !== JSON.stringify(info) && !(feld && feld.value))) zeigeStart();
  };
  pruefe();
  setInterval(pruefe, TAKT_MS);
})();
