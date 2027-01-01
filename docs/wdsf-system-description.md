# Tanzturnier: security functions and electronic judging

Description for the WDSF certification, items 1.5 and 7.13. Status: 26 December 2026. The detailed documentation is in German (`digitale-wertung.md`, `architektur/arc42.md`).

## Security functions (1.5)

Tanzturnier runs on the scrutineer's computer and works without an internet connection. All data of an event is kept in one file. The program writes this file by replacing it as a whole, so a power failure leaves either the old or the new version, never half of one. Backups are made on a timer and at every important step, on request also to a second drive. Files are not locked while the program runs.

At WDSF competitions, marks are locked as soon as the round has ended. A sheet submitted electronically is locked at once. Only the chairperson can open them, with a password that the chairperson sets before the event. The program stores a salted PBKDF2-HMAC-SHA256 value of it, not the password. Unlocking lasts ten minutes for one competition and is recorded in the competition report. Every later change of a mark is recorded with time, round, dance, adjudicator, old value and new value.

If an adjudicator has marked a couple that did not dance, the mark does not count. The chairperson may let the adjudicator name another couple, also after the sheet was submitted. This needs the chairperson's password. The program shows that the Chairperson's Handbook (3.6, 2023) does not provide for a change at this point and leaves the decision to the chairperson. The competition report records who ordered the change, the adjudicator, the dance and both couples. The WDSF checksum list is then calculated from the changed marks and has to be printed again.

Electronic judging keeps its own log. Each entry contains the hash of the entry before it, so a changed, removed or inserted entry is found when the log is checked. The log cannot prevent someone with full access to the computer from rewriting all files. It is not signed by a third party.

Adjudicators sign in with a six-digit PIN that is created at random for each event. After five wrong attempts within a minute the address is blocked for 30 seconds; a correct PIN does not reset the count, but each adjudicator who has signed in from that address allows one more attempt. PINs are kept in readable form in a separate file next to the event file because the PIN list must be printable at any time. The administration pages answer only on the scrutineer's computer itself.

The Android and iOS apps talk to the computer over TLS and remember its certificate. The browser page uses plain HTTP inside the closed network of the event. Anyone who can listen in that network could read it. This way can be switched off, then only the apps are accepted.

## Electronic judging (7.13)

The scrutineer releases the PINs once per competition. Each round then opens by itself when it is due. With the absolute system the first dance opens by itself and the scrutineer releases each following dance. The device of each adjudicator on the panel then shows the competition, the round, the dance, the number of couples and the number of marks required. Couples are listed by heat and by number within the heat. All heats of a dance are on one page. At WDSF competitions, where the number of marks is fixed, each heat has its own page and the adjudicator can go back to an earlier one until the dance is confirmed.

One tap sets or removes a mark. In the final the adjudicator gives each couple a place, and the device refuses to confirm a dance with a missing or duplicate place. At WDSF competitions a dance can be confirmed only with exactly the required number of marks. The computer checks this again and rejects any other sheet. A confirmed dance can no longer be changed on the device.

A tap on the three circles below a number sets up to three remember points. They stay on the device, are never sent and never become marks. If a couple is on the floor but missing on the device, the adjudicator reports its number. The scrutineer accepts it, and the couple appears on all devices. Existing marks are kept.

Every tap is stored on the device and sent to the computer at once. If the connection fails, judging continues and the device sends its data when it is back. If a device breaks, the adjudicator signs in on another one and continues with the last state the computer received.

After the last dance the adjudicator signs with a finger and submits. Device and computer both calculate the WDSF checksum of the round from their own data. The adjudicator sees it on the device, and the scrutineer can print it for each adjudicator and all rounds, in three copies with lines for the signatures of adjudicator, scrutineer and chairperson.

## Not included

There is no qualified electronic signature. The checksums are stored encrypted on the scrutineer's computer (AES-256-GCM, key derived from the PIN of the adjudicator); that computer issues the PINs. The copy on the device itself is not encrypted. Upload to the WDSF interface is available but has been tested against a simulated server only.
