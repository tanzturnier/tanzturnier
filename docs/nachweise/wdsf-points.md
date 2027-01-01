# WDSF certification: requirements and implementation (English)

Source for the English test report (`werkzeuge/pruefprotokoll.py`). Status and tests of each item come from `docs/anforderungen-wdsf.md`; only the English wording is kept here.

| No. | Requirement | Implementation and remarks |
|---|---|---|
| 1.1 | The scrutineer must not be able to change marks | At WDSF competitions marks are locked when the round has ended, electronic sheets as soon as they are submitted. Until then typing errors from paper sheets can be corrected. Please confirm this reading |
| 1.2 | Only the chairperson can unlock marks with a PIN or password | Password dialog on every way to change locked marks. Unlocking lasts ten minutes for one competition and is recorded in the competition report |
| 1.3 | The chairperson sets the password before the event; not stored as plain text | Menu "Turnier". Stored as salted PBKDF2-HMAC-SHA256. A notice appears before the start if no password is set |
| 1.4 | Backup of all data during the competition without locking files | Timed backups and backups at important steps, on request to a second drive. That files stay unlocked is not covered by a test |
| 1.5 | Describe further security functions | See `docs/wdsf-system-description.md` |
| 2.1 | Prove correct Skating calculation with the WDSF test cases | Examples and exercises of the WDSF textbook "The Skating System" are automated tests, and the calculation was compared with an independent program. We believe one printed solution is a misprint and have asked the WDSF. We have not received official test cases for certification |
| 2.2 | Skating rules 1 to 11 | Implemented |
| 2.3 | WDSF rules including redance, star couples, disqualification | Star couples and disqualification are implemented. A redance cannot be created, see 5.6 |
| 2.4 | Calculation of places according to WDSF rules | Implemented |
| 2.5 | Input after each dance with every single mark | Implemented |
| 2.6 | At WDSF competitions allow only this input of single marks | Input of totals is not offered at WDSF competitions |
| 3.1 | List of dancing couples | Start list, corrected start list, qualified couples |
| 3.2 | Round drawing by heat, then by number | Implemented |
| 3.3 | Round drawing by couple with heat and dance | Implemented |
| 3.4 | Marks of a round | Implemented, also for the absolute judging system |
| 3.5 | List of eliminated couples with names and places | Available when the next round has been created |
| 3.6 | Blank judging sheets with the numbers of the dancing couples | Implemented |
| 3.7 | Couple numbers in ascending order | Implemented |
| 3.8 | Numbers optionally by heat, then by number | Option in the print dialog |
| 3.9 | All printouts in English in Latin script | All lists are available in English. The language is a setting of the computer. Names entered in another script are not checked |
| 3.10 | List of officials | "Officials of the Competition": function, letter, name, country |
| 3.11 | Results of the qualifying rounds | Implemented |
| 3.12 | Final result with calculation and Skating table | Implemented |
| 3.13 | List of missing or excused couples | Section of the corrected start list. Couples who withdraw later are not in this section |
| 3.14 | Scoring checksum report in three copies with signature lines | "Scoring Checksum Agreement": one per adjudicator with all rounds, three copies, signature lines for adjudicator, scrutineer and chairperson. The WDSF gives no layout, please confirm |
| 4.1 | Submit results through the WDSF API | Implemented, available in the menu "Turnier". Tested against a simulated server only, never against the real API. Missing officials can be reported from the same menu. Reporting participants and the competition status has no user interface yet |
| 4.2 | Export results as HTML | Implemented |
| 4.3 | Report missing couples through the API | Part of the upload, see 4.1; tested against a simulated server only |
| 5.1 | Random drawing for each dance | Implemented |
| 5.2 | Random drawing, same heats for all dances | Implemented |
| 5.3 | Fixed heats by number | Implemented |
| 5.4 | Order of dances can be changed | Possible for every round until something has been entered |
| 5.5 | Support the rules of all relevant WDSF competitions | Rules 2025 to 2027. Solo, synchro, choreographic and finals with solo dances are built for the 2027 rules, with a few assumptions that need confirmation. Above 192 couples (Open) and 280 couples the program only proposes rounds, up to 384 couples. The duel final of the last GrandSlam leg is built from rule E.8.2.3, the WDSF description of 2019 and published results; please confirm. No published rule text: onScaleSkating |
| 5.6 | Redance | Not built. "Competition Management 2025 V2a" does not contain a redance any more, while this requirement does. Existing redance rounds are imported and calculated |
| 5.7 | Disqualification according to WDSF rules | Implemented. The handbook is ambiguous about the place after a disqualification in the final, please confirm |
| 5.8 | Star couples | Implemented |
| 5.9 | Number of marks for the next round can be set and is printed on the sheet | Implemented. Number of marks and number of qualifying couples are one field |
| 5.10 | User interface in English | Implemented. Messages about faulty rule files are in German |
| 5.11 | Mark absent couples as missing or excused | Implemented |
| 5.12 | Change the order of dances in the final | See 5.4 |
| 5.13 | Electronic judging devices | Browser page, Android app, iOS app. Not yet tested at a real event |
| 5.14 | Adjudicator letters must match those sent to the WDSF | One letter per person for the whole event. Letters are taken over from the WDSF; a deviation is shown as a notice |
| 6.1 | Judging System 2.1 | Not built. The program supports the Absolute Judging System 3.0 |
| 6.2 | Write data in the format of the WDSF media team | Not built |
| 6.3 | Read results back from the official WDSF software | Not built. The program calculates AJS 3.0 itself and compares with imported WDSF places |
| 6.4 | One component per adjudicator | Only according to AJS 3.0 |
| 6.5 | All components per adjudicator | Not built |
| 6.6 | Variable number of components | The rule file contains the components; no rule set with fewer components exists |
| 7.1 | Data recovery after a crash of the device | Implemented |
| 7.2 | At least English | English and German |
| 7.3 | The adjudicator signs after every round | Signature with a finger. The device enforces it, the computer accepts a sheet without signature |
| 7.4 | Signature on the printed sheets | Implemented |
| 7.5 | Digital signature | Not built |
| 7.6 | Help marks | Covered by the remember points (7.17) |
| 7.7 | Help marks never become marks by themselves | Remember points are stored separately and never sent. If marks are missing, the device asks and names the couples; only the adjudicator's confirmation marks them |
| 7.8 | Couples by heat, then by number | Implemented |
| 7.9 | Heats on separate pages | Implemented |
| 7.10 | The adjudicator confirms each dance | Implemented |
| 7.11 | No return to a confirmed dance | Implemented, also checked by the computer |
| 7.12 | Changes are free until the dance is confirmed | Implemented |
| 7.13 | Describe how the marks get to the computer | See `docs/wdsf-system-description.md` |
| 7.14 | The adjudicator is identified by name, the competition is shown | Implemented |
| 7.15 | Return to earlier heats of the same dance | Implemented. With the absolute judging system only the current heat is shown |
| 7.16 | Show number of couples and number of qualifying couples | Implemented |
| 7.17 | Remember points | Tap on the three circles below a number, up to three points for each dance |
| 7.18 | Next dance only with the correct number of couples | Device and computer reject a different number at WDSF competitions |
| 7.19 | Duplicate places in the final are shown as an error or blocked | Blocked |
| 7.20 | Several couples in last place if two or more stop dancing | The adjudicator can give the last place to several couples on the device, after a confirmation. The result is calculated when the scrutineer has marked these couples |
| 7.21 | Add a missing couple on the device | The adjudicator enters the number, the scrutineer accepts it, and the couple appears on all devices. Qualifying rounds only |
| 7.22 | Calculate and show the checksum on the device from local data | Implemented with the examples of the WDSF as tests |
| 7.23 | Checksums of all rounds available at any time, encrypted on a server | Printable at the computer at any time. The adjudicator sees the checksums of all own rounds on any device after signing in. Stored on the server with AES-256-GCM, one block per adjudicator, key derived from the PIN (PBKDF2). The scrutineer computer issues the PINs, so this does not protect against its operator. Please confirm that the PIN is acceptable as the password |
