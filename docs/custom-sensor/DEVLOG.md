# Entwicklungs-Log

Ein Eintrag pro Schritt. Den Commit-Hash eines Schritts trägt immer der **nächste** Eintrag nach, weil der Hash
erst nach dem Commit feststeht.

## 2026-11-24 – Analyse und Plan
- Quelltext v2.7.26 analysiert: Detection-Modul, Pin-Map, Batterie, RTC/Zeit, nRF52-Sleep, Sendeweg, Rolle SENSOR,
  want_ack bei Broadcasts. Ergebnisse stehen in DECISIONS.md und OPEN.md.

## 2026-11-24 – Schritt 1: Gerüst
- Docs angelegt (`docs/custom-sensor/`).
- `src/modules/CustomSensor/CustomSensorModule.{h,cpp}`: Basis-Thread (Setup, Ereignis-Abfrage, Wake-Intervall).
- `src/modules/CustomSensor/TrapSensorModule.{h,cpp}`: Reed an D6, `INPUT` (externer Pull-up), Interrupt CHANGE,
  200 ms Debounce, GPS-Prüfung, Pin-Map-Log.
- Registrierung in `Modules.cpp` hinter `CUSTOM_SENSOR_TRAP`, Build-Flag im Env `seeed_xiao_nrf52840_kit`.
- Noch **kein Senden**: Zustandswechsel stehen nur im Log.
- Commit: `e1743618d`.
- Ergebnis: `pio run -e seeed_xiao_nrf52840_kit` SUCCESS, keine Warnungen in den neuen Dateien.
  RAM 41,1 %, Flash 88,9 %. Nicht geflasht.
- Größe im Vergleich zur Baseline (gleicher Code, Build mit `-UCUSTOM_SENSOR_TRAP` in separatem Build-Verzeichnis,
  in der Baseline-ELF keine TrapSensor-Symbole):

  | | Baseline | Schritt 1 | Differenz |
  |---|---|---|---|
  | Flash | 723 048 B (88,7 %) | 724 296 B (88,9 %) | **+1 248 B** |
  | RAM (statisch) | 102 196 B | 102 204 B | **+8 B** |

  Das Modul-Objekt selbst wird zur Laufzeit mit `new` angelegt (Heap). Es taucht in der statischen RAM-Zahl nicht auf.
  Freier Flash: noch ca. 90,8 kB.

## 2026-11-24 – Board-Test Schritt 1 (geflasht, Gerät: gps_mode NOT_PRESENT)
- Flash per `pio run -e seeed_xiao_nrf52840_kit -t upload --upload-port /dev/ttyACM0` OK.
- `pio device monitor` geht ohne interaktives Terminal nicht. Deshalb Log mit `tools/serlog.py` (pyserial).
- Init-Log: `TrapSensor: Arduino pin 6 -> nRF GPIO 43 (P1.11), debounce 200 ms, closed_means_open=0`, also D6 = P1.11
  bestätigt. Die GPS-Prüfung hat nicht abgeschaltet.
- **Test A, zwei Kabel von Hand** (Start auseinander, dann mehrmals zusammen und auseinander, Ende auseinander):
  Init `OFFEN (oder Kabelbruch)`, dann sauber abwechselnd ZU/OFFEN, Ende OFFEN. Trotz Prellen von Hand keine
  Doppelmeldungen.
- **Test B, Reed-Kontakt + Magnet** (Start Magnet am Reed):
  - Init `ZU` ✅.
  - Langsam weg und ran (5–6-s-Takt): genau ein Wechsel pro Bewegung, kein mechanisches Prellen sichtbar ✅.
  - Wedeln: **6 Wechsel in ca. 6 s** (jede Position war >200 ms stabil, also korrekt erkannt). Der Mindestabstand
    von 10 s aus Schritt 2 soll das im Mesh zu höchstens 2 Meldungen zusammenfassen.
  - Bei 76–81 s noch 4 Wechsel, vermutlich Kabel abziehen/anstecken (nicht bestätigt). Ende `ZU`, passt zu
    "Magnet am Ende am Reed" ✅.
- Ergebnis: Schritt 1 am Board abgenommen.

## 2026-11-24 – Docs vor /clear
- PLAN.md (Plan Schritt 2 und 3) und `tools/serlog.py` angelegt, DEVLOG/DECISIONS/OPEN ergänzt.
- Commit: `468262ab4`.

## 2026-11-24 – CLAUDE.md eingecheckt
- CLAUDE.md ergänzt: Einstieg über DEVLOG/PLAN, D6-Zuordnung bestätigt, gps_mode NOT_PRESENT als Pflicht,
  Log über `tools/serlog.py` statt `pio device monitor`, PLAN.md als vierte Doku-Datei. Erstmals versioniert.
- Commit: `0ac6e1bb4`.

## 2026-11-24 – Schritt 2: Senden
- `CustomSensorModule` (Basis) sendet jetzt: `sendText()` (TEXT_MESSAGE_APP, Broadcast, Primary-Channel,
  `want_ack=false`, ccToPhone), `sendReport()` (`"<NAME> <prefix> <state> | <Akku ..% x.xxV | USB>"`),
  Kanal-Sperre bei öffentlichem Standardkanal (LOG_WARN, nichts gesendet).
- Ereignis-Meldung `Falle jetzt ...` sofort, danach 10 s Mindestabstand (`CUSTOM_SENSOR_MIN_EVENT_GAP_MS`).
  Wechsel innerhalb der Pause werden zusammengefasst: Nach der Pause kommt nur der Endzustand, und nur wenn er
  sich vom zuletzt gesendeten unterscheidet.
- `TrapSensorModule` unverändert. Noch keine Start- und Statusmeldung (Schritt 3).
- Commit: `5b29950b4`.
- Ergebnis: `pio run -e seeed_xiao_nrf52840_kit` SUCCESS, keine Warnungen in den neuen Dateien, clang-format
  (`.trunk/configs/.clang-format`) sauber. Nicht geflasht.

  | | Schritt 1 | Schritt 2 | Differenz |
  |---|---|---|---|
  | Flash | 724 296 B (88,9 %) | 725 064 B (89,0 %) | **+768 B** |
  | RAM (statisch) | 102 204 B | 102 204 B | 0 B |

  Freier Flash: noch ca. 90,0 kB.

## 2026-11-24 – Korrektur Doku Schritt 2
- Schritt 2 abgenommen. Falsche Aussage in PLAN.md und im Code-Kommentar korrigiert: Ein Wechsel kurz nach dem
  Boot bleibt **nicht** unbemerkt. Der erste Wechsel geht immer sofort raus, der Boot-Zustand ist nur
  Vergleichswert. Keine Code-Logik geändert (nur Kommentar), daher kein Neubau nötig.
- Commit: `230a83a62`.

## 2026-11-24 – Board-Test Schritt 2 (geflasht, nur USB, kein Akku)
- Erster Flash: Board blieb im Bootloader (USB `2886:0045` + Laufwerk `XIAO-SENSE`, kein Log). Zweiter Flash
  ("Device programmed") OK, danach USB `239a:810b`, Firmware läuft.
- Gerätekonfiguration: Das **eingebaute Detection Sensor Module war aktiv** (alte Testeinstellung,
  `Testfalle2 detected` alle 15 s). In der App ausgeschaltet.
- Kanal: Unser Knoten sendet auf Hash `0xec`, ein Nachbar hat unsere Pakete auf `0xec` weitergesendet. Der Kanal passt.
- **Test 1, Wechsel** (langsam weg/ran): je eine Meldung, sofort ✅.
- **Test 2b, Wedeln, Ende = zuletzt gesendet**: 3 Wechsel, 1 Meldung, danach `equals last sent state, no message` ✅.
- **Test 2a, Wedeln ca. 10 s**: 22 Wechsel, 2 Meldungen (erste sofort, Endzustand ZU). Nach Pausenende war der
  Zustand zufällig gleich dem gesendeten (keine Meldung, keine neue Pause), das abschließende ZU kam deshalb sofort ✅.
- **Test 3, Kabelbruch**: Kabel ab → `OFFEN (oder Kabelbruch)` sofort, Kabel dran → `ZU` sofort ✅.
  10-s-Pause auch hier gesehen (13:02:12 OFFEN, ZU 13:02:20 erkannt, 13:02:22 gesendet).
- **Akku/USB ❌**: Nur am USB ohne Akku steht trotzdem `Akku ..% x.xxV`, der Wert springt zwischen 49 % / 3,71 V
  und 94 % / 4,11 V (`battery hardware detected`, `usbPower=0`). Fehlmessung des offenen VBAT-Teilers, nicht
  unser Code. Siehe OPEN.md.
- Ankunft: Das Gateway (Zuhause-Knoten) hat die Meldungen bekommen ✅. HomeAssistant hat nicht reagiert, die
  Automatisierung muss erst an den neuen Text angepasst werden (Nutzer, außerhalb der Firmware).
- Ergebnis: Schritt 2 am Board bestätigt. Akku/USB bleibt offen bis zum Test mit echtem Akku.
- Commit: `8c7a6d358`.

## 2026-11-24 – Nachtrag Board-Test Schritt 2
- Ankunft am Gateway bestätigt, HomeAssistant-Automatisierung als offenen Punkt aufgenommen.
- Commit: `f776f4485`.

## 2026-11-24 – HomeAssistant-Beispiel
- `homeassistant-example.yaml`: Akkustand-Regel ohne Fallen-Knoten, Fallen-Regel (Typ `text`, Text beginnt mit
  `Falle `, OFFEN-Prüfung nur auf den Teil vor `|`, `mode: queued`). Platzhalter statt Knotennummern und Kanal.
- OPEN.md: Lebenszeichen-Alarm (>13 h ohne Meldung) für nach Schritt 3.
- Commit: `dbcac98f1`.

## 2026-11-24 – Schritt 3: Zeitplan
- `src/modules/CustomSensor/BerlinTime.h` (neu, header-only, ohne Firmware-Abhängigkeiten): Tage-Rechnung nach
  Howard Hinnant, `berlinOffsetSecs(utc)` nach EU-Regel (letzter Sonntag März/Oktober, 01:00 UTC).
  Auf dem PC gegen die Zeitzonen-Datenbank geprüft: 2024–2040 alle 15 min (596 160 Zeitpunkte), 0 Abweichungen,
  Umstellungen 2026 sekundengenau.
- `CustomSensorModule`: Startmeldung `Falle Start: …` 60 s nach dem Setup, Statusmeldung `Falle Status: …`
  06:00/18:00 Berlin (Slot-Logik, nichts nachholen), ohne gültige Zeit alle 6 h ab Startmeldung.
  Logs: `no valid time, fallback every 6 h` / `time valid, schedule active (06:00 and 18:00 Europe/Berlin)`.
- Neue Build-Flags mit Defaults: `CUSTOM_SENSOR_STATUS_HOUR_A/B` (mit `static_assert` A < B),
  `CUSTOM_SENSOR_FALLBACK_INTERVAL_MS`, `CUSTOM_SENSOR_BOOT_REPORT_DELAY_MS`.
- `TrapSensorModule` unverändert.
- Commit: `101ec07d0`.
- Ergebnis: Build SUCCESS, keine Warnungen in den neuen Dateien, clang-format sauber. Nicht geflasht.

  | | Schritt 2 | Schritt 3 | Differenz |
  |---|---|---|---|
  | Flash | 725 064 B (89,0 %) | 725 912 B (89,1 %) | **+848 B** |
  | RAM (statisch) | 102 204 B | 102 204 B | 0 B |

  Freier Flash: noch ca. 89,2 kB.

## 2026-11-24 – Board-Test Schritt 3 (nur USB, App anfangs nicht verbunden)
- **(1) Ohne Zeit:** Startmeldung bei Uptime 65 s (`Falle Start: … `), Log-Zeiten `??:??:??`. Zeile
  `no valid time, fallback every 6 h` im Start-Log nach dem Reset in (2) gesehen ✅.
- **(2) Zeit gültig, dann Reset:** App verbunden → `set_time_only` (Uptime 158 s) → `time valid, schedule active`
  um 13:54:57 (beim nächsten 60-s-Lauf) ✅. Nach einem Reset: `no valid time`, App verbindet neu, Startmeldung,
  `schedule active`, **keine** `Status:`-Meldung, obwohl 06:00 vorbei war ✅ (nichts nachgeholt).
- **(3) Zeitplan mit `HOUR_A=15`, `HOUR_B=16`** (nur per `PLATFORMIO_BUILD_FLAGS`, nicht eingecheckt; 14 war wegen
  Build-/Flash-Dauer zu knapp): `Falle Status:` um 15:00:57 und 16:00:57, je genau eine ✅.
- Rückflash auf 6/18 erfolgreich, Log-Bestätigung entfällt, weil direkt danach der Zustands-Fix kam (siehe unten).
- Ergebnis: Schritt 3 am Board bestätigt.

## 2026-11-24 – Fix: Zustände vertauscht
- **Die Zuordnung war vertauscht.** Richtig: Magnet am Reed = Kontakt zu = Pin LOW = Falle **OFFEN** (scharf,
  Normalzustand). Magnet weg = Kontakt offen = Pin HIGH = Falle **ZU (gefangen oder Kabelbruch)** = Alarm.
- `TRAP_CLOSED_MEANS_OPEN` Standard 0 → **1**. Texte: `OFFEN` bzw. `ZU (gefangen oder Kabelbruch)` (gilt für
  Ereignis-, Start- und Statusmeldung). Verdrahtungs-/Ruhestrom-Kommentar im Header angepasst
  (scharf/LOW ≈ 3 µA, gefangen/HIGH 0).
- HA-Beispiel: Alarm bei `ZU`, `OFFEN` = wieder scharf. CLAUDE.md, PLAN, DECISIONS, OPEN angepasst.
- **Hinweis zu den Board-Tests Schritt 1–3:** Sie liefen mit der **alten** Zuordnung. Wo dort `OFFEN`/`ZU` steht,
  ist der Pegel gemeint (OFFEN = Pin HIGH, ZU = Pin LOW). Erkennung, Entprellung, Mindestabstand und Kabelbruch
  hängen nicht von der Zuordnung ab und gelten weiter. Der Zeitplan-Test (15:00/16:00) ist unabhängig und gilt.
- Stunden geprüft: `CUSTOM_SENSOR_STATUS_HOUR_A/B` = 6/18 im Header, Test-Stunden nirgends eingecheckt.
- Build: SUCCESS, Flash 725 896 B (−16 B ggü. Schritt 3), RAM unverändert, clang-format sauber.
- Commit: `1bdc765d0`.

## 2026-11-24 – Board-Test Fix + 6/18 (ein Flash, nur USB)
- Flash OK. `Falle Start: OFFEN` bei Uptime 65 s (Magnet am Reed = scharf) ✅.
- App verbunden → `time valid, schedule active (06:00 and 18:00 Europe/Berlin)` um 16:24:16 ✅ (Stunden 6/18 bestätigt).
- Erster Magnet-Test: **keine Wechsel erkannt**, Pin blieb LOW. Ursache: Der **Logikanalyzer an D6** zog den
  1-MOhm-Pull-up herunter (genau der Fall aus OPEN.md). Analyzer abgeklemmt, Test wiederholt:
  - 16:26:47 Magnet weg → `Falle jetzt ZU (gefangen oder Kabelbruch)` sofort ✅
  - 16:27:07 Magnet ran → `Falle jetzt OFFEN` sofort ✅
  - 16:27:08/09 kurz ZU/OFFEN (Nachwackeln) in der Pause, 16:27:17 `equals last sent state, no message` ✅
- Ergebnis: Fix der Zuordnung am Board bestätigt.
- Commit: `a0fdfc0a6`.
- Nachtrag: Die Meldungen sind über Gateway → MQTT → HomeAssistant → **ntfy** angekommen ✅ (Ende-zu-Ende).

## 2026-11-24 – HA: Lebenszeichen-Alarm, Akku-Tests zurückgestellt
- ntfy bestätigt: 🚨 bei `ZU`, ✅ bei `OFFEN`. Die echte HA-Automatisierung ist umgestellt (Nutzer).
- Akku-Tests bis auf Weiteres zurückgestellt (kein Akku, nur USB-Betrieb). OPEN.md angepasst.
- `homeassistant-example.yaml`: Kommentare zur Fallen-Regel (ZU vor `|` = Alarm, auch in Status/Start;
  `Falle jetzt OFFEN` = ✅; sonst ℹ️) und zur Akku-Regel (Fallen-Knoten ausgeschlossen, mit echtem Akku Bedingung
  entfernen). Echte Knotennummer im Rechenbeispiel durch eine erfundene ersetzt.
- Neu `homeassistant-heartbeat-example.yaml` (HA-Package): `input_datetime` für letzte Meldung und letzten Alarm
  (übersteht HA-Neustart), Prüfung alle 15 min, Alarm bei >13 h, Wiederholung frühestens nach 6 h,
  "wieder da"-Meldung. YAML-Syntax geprüft, in HA nicht getestet.
- Commit: `a7ad952a1`.

## 2026-11-24 – Akku-Text: Idee verworfen
- Akku-Teil im Text abschaltbar/plausibilisiert machen: verworfen (kein Akku, Wert im USB-Betrieb nicht
  ausgewertet; bei echtem Akku neu bewerten). In DECISIONS.md unter "Verworfene Ideen", OPEN.md verweist darauf.
- Commit: `e988a7499`.

## 2026-11-24 – HA: Lebenszeichen eingerichtet, Idee mehrere Fallen
- Lebenszeichen-Alarm in der echten HA-Instanz eingerichtet (Helfer in `configuration.yaml`, Automationen in
  `automations.yaml`). Dabei zwei Fehler in der HA-Konfiguration behoben (Nutzer): verirrte Topic-Zeilen in der
  Fallen-Automation, Template-Sensor `S001 Akkustand` stand unter `device_tracker:` statt `sensor:`
  (Knotennummer dort auf 409011304 korrigiert). Konfigurationsprüfung grün, vier Automationen sichtbar.
  Alarm selbst noch nicht getestet.
- OPEN.md: Vorgehen für mehrere Fallen notiert (eine Automation mit Liste, Lebenszeichen als Blueprint).
- Commit: `b5458fcb4`.

## 2026-11-25 – Lebenszeichen-Alarm und 06:00-Status im Betrieb bestätigt
- HA-Lebenszeichen-Alarm hat ausgelöst und nach 6 h wie vorgesehen erneut gemeldet ✅.
- Heute 06:00 kam die Statusmeldung des Fallenmelders (Zeitplan im echten Betrieb über Nacht) ✅,
  danach "wieder da" in HA.
- Testauslösungen (ZU/OFFEN) kommen weiter per ntfy an ✅.
- Keine Code-Änderung. Commit: `322732134`.

## 2026-11-25 – Offene Punkte nachgetragen
- `tzdef` laut Nutzer in der App korrigiert (Gegenprüfung im nächsten Boot-Log).
- Test der Kanal-Sperre zurückgestellt (öffentlicher Standardkanal ist auf den eigenen Geräten nicht eingerichtet).
- Commit: `5bfd67139`.

## 2026-11-25 – want_ack für alle Meldungen
- Neues Flag `CUSTOM_SENSOR_WANT_ACK` (Standard 1) in `CustomSensorModule.h`, `sendText()` setzt
  `p->want_ack` daraus. Wirkung bei Broadcast: bis zu 3 Wiederholungen bis zum implicit ACK (erster Hop).
- Geprüft: `router` ist in v2.7.26 ein `ReliableRouter` (main.cpp:734), `NUM_RELIABLE_RETX = 3`.
- Build: SUCCESS, Flash 725 896 B (unverändert), RAM unverändert, clang-format (Projekt-Stil) sauber.
- Am Board noch nicht getestet.
- Commit: `a66368c6c`.

## 2026-11-25 – Board-Test want_ack (nur USB)
- Flash OK (`2.7.26.5d66681`, Build vor dem Umschreiben = Inhalt von `a66368c6c`). Mitschnitt mit `serlog.py`, Uptime in Sekunden:
  - 64 `Falle Start: OFFEN` → 69 `Generate implicit ack`, `Received a ACK ..., stopping retransmissions` ✅
  - 98 `Falle jetzt ZU (gefangen oder Kabelbruch)` → 103 implicit ACK ✅
  - 111 `Falle jetzt OFFEN` → nach 7,35 s kein Weitersenden gehört → 118 `Sending retransmission ... tries left=2`
    → 120 implicit ACK (Nachbar `relay=0x40`) ✅. Die Wiederholung hat also einmal echt gegriffen.
- Ergebnis: want_ack funktioniert wie geplant.
- Commit: `666182cf4`.

## 2026-11-25 – Commit-Adresse auf GitHub-Noreply umgestellt
- Push wurde abgelehnt (GitHub-E-Mail-Schutz). Im Repo `user.email` auf die GitHub-Noreply-Adresse gesetzt und
  die 5 noch nicht gepushten Commits umgeschrieben (Inhalt gleich, neue Hashes). Hashes oben korrigiert.
- Commit: dieser Commit.

## 2026-11-25 – Windsensor Schritt 1: Analyse, Plan, Doku
- Plan für den Windsensor freigegeben (PLAN.md, Schritte 1–6). Sensordaten in neuer Datei `WINDSENSOR.md`, die
  Notiz `windsensor-acovmelst-datenblatt.md` ist darin aufgegangen und gelöscht. `Startprompt_Windsensor.md`
  (Aufgabenstellung) mit eingecheckt.
- Geprüft: Serial1 nutzt auf nRF52 nur der GPS-Treiber (bei NOT_PRESENT nicht angelegt). D0 ist der einzige freie
  Header-Pin, in der Standard-Kit-Variante kein `BUTTON_PIN`, also kein Button-Thread auf D0 (DECISIONS.md).
  Schaltplan Wio-SX1262 for XIAO V1.0: D0 hat R2 = 10 kΩ Pull-up und Taster K1, D6/D7 sind dort frei (OPEN.md).
- CLAUDE.md: Regel präzisiert (abgeleitete Envs per `extends` nur für Modul-Flags).
- Ausgangsgröße (Fallenmelder, Stand `dd608a154`): Flash 725 896 B, RAM (statisch) 102 204 B. Keine Code-Änderung.
- Commit: `3a483f018`.

## 2026-11-25 – Windsensor Schritt 2: Taktmodus in der Basis
- `CustomSensorModule`: neue Hooks `reportIntervalMs()` (Standard 0 = Fallenmodus wie bisher), `startMeasurement()`,
  `runMeasurement()`, `formatReport()`. Neu `handlePeriodic()` (erstes Fenster 60 s nach Setup, dann im festen Takt
  ab Fensterbeginn), `batteryPercentText()` ("87%"/"USB"), Flag `CUSTOM_SENSOR_LOG_ONLY` (Standard 0).
  `sendText()` ist jetzt protected. Schutz `#if CUSTOM_SENSOR_TRAP || CUSTOM_SENSOR_WIND`, `#error` bei beiden,
  Name "Wind" bei `CUSTOM_SENSOR_WIND`.
- `TrapSensorModule` unverändert. Im Fallenmodus laufen Start, 06/18, Fallback und Ereignisse wie bisher.
- Build Falle: SUCCESS, keine Warnungen in den eigenen Dateien, clang-format (Projekt-Stil) sauber.

  | | vorher | nachher | Differenz |
  |---|---|---|---|
  | Flash (text+data) | 725 896 B | 726 344 B | **+448 B** |
  | RAM (data+bss) | 235 520 B | 235 520 B | 0 B |

  Die +448 B sind der Taktmodus-Code, den die Falle mitbringt (Auswahl zur Laufzeit über `reportIntervalMs()`).
  Freier Flash: noch ca. 89,6 kB. Nicht geflasht (der Ablauf der Falle ist unverändert).
- Commit: `dc2d8a137`.

## 2026-11-25 – Windsensor Schritt 3: WindSensorModule (nur Log) + Env
- Neu `src/modules/CustomSensor/WindSensorModule.{h,cpp}`:
  - GPS-Prüfung, EN an D0 (LOW = aus), Pin-Map-Log.
  - Zustandsmaschine Warmup → Request → Wait im 2-s-Raster, Modbus-Anfrage `04 03 00 00 00 01 84 5f`
    (CRC im Code, Python-Gegenprobe: Datenblatt-Beispiel mit 2 Registern ergibt wie gedruckt `c4 5e`).
  - Prüfung von Adresse, Funktion, Bytezahl, CRC und Bereich, Vektor-Mittel, `WIND d=… bat=…`.
  - Nach dem Fenster `Serial1.end()` und EN LOW. `#error`, falls `BUTTON_PIN == WIND_EN_PIN`.
- Registrierung in `Modules.cpp` hinter `CUSTOM_SENSOR_WIND`. Neues Env `seeed_xiao_nrf52840_kit_wind`
  (`extends`, nur `-UCUSTOM_SENSOR_TRAP -DCUSTOM_SENSOR_WIND=1 -DCUSTOM_SENSOR_LOG_ONLY=1`).
- Geprüft: `-U` wirkt, in der Wind-ELF gibt es 0 TrapSensor-Symbole (`nm`).
- Builds: beide SUCCESS, keine Warnungen in den eigenen Dateien, clang-format sauber.

  | | Falle vorher | Falle nachher | Wind |
  |---|---|---|---|
  | Flash (text+data) | 726 344 B | 726 344 B | 727 336 B (+992 B ggü. Falle) |
  | RAM (data+bss) | 235 520 B | 235 520 B | 235 520 B |

  `sinf`/`cosf`/`atan2f` waren offenbar schon gelinkt. Freier Flash (Wind): noch ca. 88,6 kB.
- Nicht geflasht. Als Nächstes kommt der Hardwaretest (Schritt 4) nach „Board ist angeschlossen“.
- Commit: `cb87c8daf`.

## 2026-11-25 – Pause vor Schritt 4, Doku nachgezogen
- PLAN.md: `static_assert` → `#error` korrigiert (so ist es gebaut).
- DECISIONS.md: Namensschema der Environments (ein Env pro Sensor per `extends`, Suffix `_wind`, später `_fence`;
  die Falle bleibt vorerst im Basis-Env, beim Weidezaun Umzug nach `_trap` prüfen).
- OPEN.md: Abschnitt „Wiederaufnahme“ mit dem nächsten Schritt (Hardwaretest), der Vorbereitung und dem Befehl.
- Keine Code-Änderung. Pausiert, weil die Testschaltung erst aufgebaut wird.
- Commit: `c204b92ad`.

## 2026-11-29 – Windsensor Schritt 4: Hardwaretest
- Neues Board, geflasht `seeed_xiao_nrf52840_kit_wind` (`2.7.26.c204b92`, Nur-Log, 5-min-Takt). SX1262 OK, Modul aktiv,
  Pins EN P0.02 / TX P1.11 / RX P1.12. Vorab gemessen (Nutzer): Modul-VCC und Modul-TX je 3,3 V.
- Ohne TX/RX: nur `timeout, got 0 bytes` (Gegenprobe). Modul-TX → D7 / RX → D6: 0/60 gültig.
  **Getauscht (TX → D6, RX → D7): drei Fenster mit je 60/60 gültig, CRC immer richtig** ✅
- N/O/S/W von Hand (Delle = Nord, Uhrzeigersinn, Spitze), Mittelwerte: 218,5° / 314,3° / 38,5° / 134,7°.
  - Skalierung **0,1°** ✅ (Vierteldrehung ≈ 900), Drehsinn **im Uhrzeigersinn steigend** ✅
  - Nullpunkt **passt nicht**: mittlerer Versatz 221,5°. Nachmessung über der Delle: rund 211–214°, gegenüber 30–36°.
- Vektor-Mittel plausibel (`d=213` bei doppelter Zeit über der Delle). Batteriewert im USB-Betrieb weiter Rauschen.
- Commit: `7c00f0012`.

## 2026-11-29 – Windsensor Schritt 5: Offset und Senden (gebaut, Board-Test noch NICHT abgeschlossen)
- **Nullpunkt-Nachmessung:**
  - Fenster 17:48: auf der Delle **213,5–214,3°** (Ende des Fensters). Rund 40 s bei 76,4° und das Drehen davor und
    danach verworfen (vermutlich beim Aufbauen).
  - Fenster 17:53: um 180° gedreht **33,2–33,3°**, 60/60 gültig, entspricht 213,3°.
  - Mittel ≈ 213,7° → **Offset 214°**.
- Neues Flag `WIND_OFFSET_DEG` (Standard 0, im Wind-Env 214), `CUSTOM_SENSOR_LOG_ONLY` aus dem Wind-Env entfernt,
  Verdrahtungskommentar im Header korrigiert.
- Builds: beide SUCCESS. Flash (text+data) Falle 726 344 B (unverändert), Wind 727 592 B (+256 B). RAM unverändert
  (235 520 B).
- Am Board bisher nur ein kurzer Test: geflasht 17:59 mit 5-min-Takt (`2.7.26.7c00f00` + Änderungen dieses Commits).
  Erstes Fenster 60/60, `WIND d=180 bat=72%` um ca. 18:02 gesendet, implicit ACK nach ca. 3 s.
- **Noch nicht getestet:** `d≈0` (Spitze auf Delle), `d=ERR`, Ankunft in App/HA, Endversion mit 30-min-Takt.
- Pausiert bis 2026-11-30.
- Commit: `6266a02b3`.

## 2026-11-30 – Plan für Abschluss Wind, Endversion gebaut, HA-Beispiel
- Plan freigegeben: A Endversion 30 min, B HomeAssistant, C Uhrzeit-Diagnose (PLAN.md). Kein Firmware-Code geändert.
- Wind-Env ohne Zusatz-Flag gebaut (30 min): SUCCESS, Flash (text+data) 727 592 B, unverändert. **Noch nicht geflasht.**
- Neu `homeassistant-wind-example.yaml`: Sensoren (Grad, 8 Sektoren, Status), ntfy bei Richtungswechsel, ERR, Ausfall.
  Lokal geprüft: YAML, alle 360 Grad × alle alten Sektoren (0 Abweichungen), Filter. **In HA noch nicht getestet.**
- Akku-Regel im HA-Beispiel: Wind-Knoten ausgeschlossen.
- Commit: `46e352160`.

## 2026-11-30 – HA Wind: Bestätigung, Sperrzeit, Akku
- Richtungs-Push erst nach zwei gleichen Meldungen und höchstens 1× pro Stunde. Akkusensor ergänzt, Wind-Knoten in der
  Akku-Regel wieder aufgenommen. Lokal simuliert (Bestätigung, ERR, Sperrzeit), **in HA noch nicht getestet**.
- Commit: `17f519947`.

## 2026-11-30 – Wind-Endversion (30 min) geflasht, Uhrzeit-Diagnose gestartet
- Flash OK ohne Zusatz-Flags (ca. 21:39). Erstes Fenster 60/60, `WIND d=303 bat=92%` gesendet. Zweites Fenster
  (Nachweis 30-min-Takt) steht noch aus. `d≈0` und `d=ERR` **nicht** getestet (Nutzer hat direkt flashen lassen).
- Laut Nutzer ist eine Windmeldung in der App angekommen (gefragt war nach `d=308`). MQTT/HA noch nicht bestätigt.
- Laut Nutzer ist am Heimknoten (Heltec V4) GPS aktiviert. Feste Position, Intervall, Kanal noch unbekannt.
- Nacht-Mitschnitt (13,5 h) läuft seit ca. 21:40. Beim Start hatte das Board keine Uhrzeit.
- Commit: `51a704d23`.

## 2026-11-30 – 30-min-Takt bestätigt, Uhrzeit-Diagnose Zwischenstand
- Fensterbeginn bei Uptime 65 s und 1865 s, also genau 30 min. Beide Fenster 60/60, `d=303` und `d=330` gesendet ✅.
- App war mit dem Heltec verbunden, als die Windmeldung dort ankam (Nutzer). Im Log: Heltec sendet unsere Meldung weiter
  (`relay=0x40`). MQTT/HA weiter unbestätigt.
- Heltec (2.7.26, laut Nutzer): Feste Position aus, GPS an, Update 12 h, Broadcast 1 h, `KhO` einziger Kanal, 0 Sats.
  Nutzer hat am 30.11. Telemetrie dort aktiviert, sie kommt am Windboard an (Uptime 1751 s). Zeitwert darin nicht geloggt.
- Solarknoten: sendet laut Nutzer Positionen (39 in 1–2 Tagen), Zeitstempel immer 2026-09-21 04:52, 0 Sats. Am Windboard
  bisher in keinem Mitschnitt gehört. Noch kein `POSITION` im Nacht-Mitschnitt (bis 22:12).
- Commit: `a41ead481`.

## 2026-11-30 – Solarknoten: Feste Position ist an
- Laut Nutzer aktiviert. Empfänger verwerfen seine Zeit damit in jedem Fall. Auswertung des Nacht-Mitschnitts am
  2026-12-01 nach 11:10.
- Commit: `38dc02dba`.

## 2026-12-01 – Uhrzeit-Diagnose abgeschlossen, Weg A Schritt 1 (Nur-Log) gebaut
- **Diagnose:** Der Heltec V4 hat **kein GPS** (Nutzer), er ist im WLAN. Nach dem Eintragen der festen Position am Gateway
  kamen zwei Positionen (Uptime 39260 und 39560 s), `time=1796110407` = 08:33:27, passend zur PC-Uhr (ca. 1 min genau).
  Verworfen mit `unknown or manual source` (feste Position = `LOC_MANUAL`). Vom Solarknoten kam in der Nacht keine
  Position, nur ein Telemetrie-Paket. Ergebnis: Kein Knoten im Netz liefert Positionszeit, die Empfänger übernehmen.
- Gateway-Telemetrie kam ab Uptime 1821 s alle ca. 3600 s ohne Lücke (bis 37830 s). Zeitwert darin noch nicht geprüft.
- Nacht-Mitschnitt auf Wunsch um ca. 09:20 beendet (statt 11:09).
- **Schritt 1:** `TimeSync.{h,cpp}`, `TimeSyncRules.h` (Regeln, PLAN.md), Anlegen im Konstruktor der Basisklasse.
  Windboard: `CUSTOM_SENSOR_TIME_SYNC=1` (nur Log). Falle: nicht gesetzt (aus). `serlog.py` mit Option `stamp` (PC-Zeit).
- PC-Test `tools/test_timesync_rules.cpp`: 78 Prüfungen, 0 Fehler (UBSan/ASan). Build ohne Header-Datei bricht wie
  gewünscht mit `#error` ab.
- Größe (Flash / RAM):

  | | vorher | nachher | Differenz |
  |---|---|---|---|
  | Falle (aus) | 726 344 / 102 204 B | 726 344 / 102 204 B | **0** |
  | Wind, nur Log (1) | 727 592 / 102 196 B | 728 312 / 102 196 B | **+720 B** |
  | Wind, Übernahme (2, nur gebaut) | 727 592 / 102 196 B | 728 360 / 102 196 B | **+768 B** |
- **Nicht geflasht**, wartet auf OK des Nutzers.
- Commit: `5c6568c98`.

## 2026-12-01 – Weg A Schritt 1: Nur-Log-Version am Windboard geflasht
- **USB-Seriennummern** (`/dev/serial/by-id/`): **Windboard `EF0620E908252CC0`**. Falle: trägt der Nutzer nach, wenn sie
  angeschlossen ist. Vor dem Flashen damit prüfen, welches Board am PC hängt. (Nutzer: nur das Windboard war angeschlossen.)
- Flash OK (ca. 09:28), Board startet ohne Uhrzeit, Windmessung läuft. Keine Verbindung per App, API oder CLI, nur Log lesen.
- Mitschnitt mit PC-Zeit seit ca. 09:28, 15 000 s (bis ca. 13:38), Standby gesperrt. Log (temporär):
  `/tmp/claude-1000/-home-johannes-projects-meshtastic-firmware/29bb8571-2efd-4081-8205-a1d14e68d5e6/scratchpad/timesync1.log`
- Ergebnis (Abweichung je Paket) steht noch aus.
- Commit: `b6b9a6291`.

## 2026-12-01 – Weg A Schritt 1: Ergebnis Nur-Log
- Mitschnitt 09:28–13:38, keine App. Abweichung = Telemetrie-Zeit minus PC-Empfangszeit (PC per NTP, < 1 ms):

  | Empfang | Weg | Abweichung |
  |---|---|---|
  | 10:09:41 | direkt | −1,9 s |
  | 11:09:42 | direkt | −2,9 s |
  | 12:09:47 | nur über die Falle weitergeleitet (`relay=0x68`) | **−6,5 s** |
  | 13:09:44 | direkt | −2,5 s |

  Alle ≤ 10 s, Kriterium erfüllt ✅. Alle `FIRST` (Uhr wird im Nur-Log nicht gestellt), keine Pakete verloren.
- Gegenprobe: Zeit in den stündlichen Gateway-Positionen (dort mindestens NTP-/App-Qualität) −2,0 bis −2,4 s (5 Pakete).
- Windtakt: 9 Fenster im 30-min-Abstand, 9 Meldungen gesendet, je 60/60 gültig, kein Neustart.
- `serlog.py`: Die erste Zeile nach einer Pause bekam einen zu frühen Stempel (Farbcode zählte als Zeilenanfang). Korrigiert.
- Commit: `eabfe1e49`.

## 2026-12-01 – Weg A Schritt 2: Übernahme am Windboard gebaut
- Schalter im Wind-Env auf `CUSTOM_SENSOR_TIME_SYNC=2`. Falle weiter ohne Schalter (aus).
- Größe im DEVLOG-Eintrag zu Schritt 1 (Wind 728 360 B, Falle 726 344 B). **Nicht geflasht**, wartet auf OK.
- Commit: `67c19b50a`.

## 2026-12-01 – Weg A Schritt 2: Übernahme am Windboard geflasht
- Seriennummer vorher geprüft (`EF0620E908252CC0`), Flash OK (13:50, Stand `67c19b50a`, noch mit 5-s-Grenze). Keine App.
- Mitschnitt mit PC-Zeit bis ca. 18:01, Log (temporär):
  `/tmp/claude-1000/-home-johannes-projects-meshtastic-firmware/29bb8571-2efd-4081-8205-a1d14e68d5e6/scratchpad/timesync2.log`
- Ergebnis steht noch aus. Commits bis `67c19b50a` sind gepusht.

## 2026-12-01 – Weg A Schritt 2b: Slot nie doppelt, Grenze 30 s (gebaut)
- Befund: `handleSchedule()` merkte sich nur den zuletzt durchlaufenen Slot und folgte Rücksprüngen. Ein Rücksprung über
  06:00 oder 18:00 hätte die Statusmeldung doppelt gesendet.
- Neu: `StatusSlots.h` (Slot-Logik aus `CustomSensorModule.cpp` herausgezogen) merkt sich die letzten 32 gesendeten Slots.
- `MIN_DIFF_SECS` 5 → 30 s (`TimeSyncRules.h`).
- PC-Tests: `test_status_slots.cpp` 297 Prüfungen, 0 Fehler (u. a. Rücksprung 1 s bis 3 h genau über 06:00 und 18:00,
  Sommer/Winter, ein Jahr Normalbetrieb). Gegenprobe ohne Gedächtnis: 57 Fehler, wie erwartet.
  `test_timesync_rules.cpp` 78 Prüfungen, 0 Fehler (Grenze jetzt 29/30 s).
- Größe (Flash, statisches RAM gleich; das Gedächtnis liegt auf dem Heap, 32 x 4 B = 128 B):

  | | vorher | nachher | Differenz |
  |---|---|---|---|
  | Falle (Zeit-Schalter aus) | 726 344 B | 726 472 B | **+128 B** |
  | Wind (Schalter 2) | 728 360 B | 728 472 B | **+112 B** |
- **Nicht geflasht.**
- Commit: `ee2da04ed`.

## 2026-12-01 – Weg A Schritt 2c: Slot-Gedächtnis bei großer Korrektur leeren (gebaut)
- Bei `OVERRIDE` (Regel 6) wird das Slot-Gedächtnis geleert, mit WARN `large clock correction, sent status slots forgotten`.
  `CORRECT` (bis 3 h), einzelne Ausreißer und App-Zeit leeren es nicht.
- PC-Test um eine Simulation mit den echten Zeitregeln erweitert: falsche Zeit (+4 h, ±2 Tage, ±5 Tage) für 1/30/100 h,
  Korrektur mit dem 3. konsistenten Paket, danach 20 Tage lang jeder echte Slot genau einmal. 430 582 Prüfungen
  (minutenweise), 0 Fehler. Gegenprobe ohne Leeren: 23 Fehler, wie erwartet. Zeitregeln: 78 Prüfungen, 0 Fehler.
- Größe: Wind 728 472 → 728 664 B (**+192 B**). Falle (Schalter aus) unverändert 726 472 B. Falle mit
  Schalter 2 (nur zur Messung gebaut): 727 416 B, also +944 B gegenüber aus.
- **Nicht geflasht.**
- Commit: `be4dbaff7`.

## 2026-12-01 – Weg A Schritt 2d: Leeren bei jeder Uhrkorrektur über 3 h (gebaut)
- Auf Wunsch auch für App-Zeit, ohne Upstream-Dateien: `StatusSlots::largeJump()` vergleicht bei jedem Lauf (≤ 60 s) die Uhr
  mit der verstrichenen Zeit (`millis()`). Ersetzt die Verbindung `TimeSync` → Zeitplan aus 2c. Wirkt auch mit Schalter 0.
- PC-Test: App-Zeit ±4 h, ±2, ±5, ±15 Tage, Grenze 3 h in beide Richtungen, `millis()`-Überlauf, lange Pause. 603 432
  Prüfungen (minutenweise), 0 Fehler. Sechs Gegenproben mit absichtlich eingebauten Fehlern, alle erkannt. Die Lücke
  „verstrichene Zeit ignoriert“ fiel dabei zuerst durch, Test ergänzt.
- Größe (Flash): Falle aus 726 472 → 726 680 B (**+208**), Falle Schalter 2 (nur gemessen) 727 416 → 727 464 B (**+48**),
  Wind 728 664 → 728 712 B (**+48**).
- **Nicht geflasht.**
- Commit: `6f4cdcf0b`.

## 2026-12-01 – OPEN: Sprungerkennung und Schlafmodi
- Auf Wunsch in OPEN.md (Energie) ergänzt: `millis()` bei Schlafmodi prüfen. Nur Doku.
- Commit: `0fbccaf27`.

## 2026-12-01 – Weg A Schritt 2: Übernahme am Windboard ausgewertet
- Mitschnitt 13:50 bis 18:01 (Stand `67c19b50a`, 5-s-Grenze), ohne App. 4 von 4 erwarteten Gateway-Paketen empfangen:

  | Empfang (PC) | `t` minus PC | eigene Uhr minus `t` | Ergebnis |
  |---|---|---|---|
  | 14:09:45 | −2,5 s | noch keine Zeit | `FIRST`, Uhr gestellt |
  | 15:09:45 | −1,9 s | −1 s | `KEEP` |
  | 16:09:46 | −1,8 s | −1 s | `KEEP` |
  | 17:09:47 | −2,8 s | 0 s | `KEEP` |
- Zeit 1130 s (knapp 19 min) nach dem Start da, Log danach mit Uhrzeit statt `??:??:??`. Uhr gegen PC durchgehend
  −1,0 bis −3,5 s (Log-Zeile für Zeile, Auflösung 1 s).
- Windtakt: 9 Fenster im 30-min-Abstand, je 60/60 gültig, 9 Meldungen gesendet. Kein Neustart (Laufzeit nie rückwärts).
- **Schritt 2 bestanden ✅.** Nicht am Gerät gesehen: `CORRECT`, `OUTLIER`, `OVERRIDE`, `PHONE_RECENT` und Schritt 2b–2d,
  nur per PC-Test geprüft.
- Commit: `ecd9ea0a4`.

## 2026-12-01 – Weg A Schritt 3: Zeit-Schalter für die Falle (gebaut)
- `CUSTOM_SENSOR_TIME_SYNC=2` steht jetzt im Fallen-Env, das Wind-Env erbt ihn. Kein C++-Code geändert.
- Größe (Flash): Falle 726 680 → 727 464 B (**+784 B**, 89,2 %), Wind unverändert 728 712 B (89,4 %). RAM Falle 102 204 B.
  Beide Builds ohne Fehler. Die lokale Header-Datei ist jetzt auch für den Fallen-Build nötig (CLAUDE.md).
- **Nicht geflasht**, wartet auf OK und die Falle am PC.
- Commit: `9b2e139ca`.

## 2026-12-01 – Weg A Schritt 3: Falle geflasht
- **USB-Seriennummer der Falle: `1E1B4FFADDAB5471`**, direkt vor dem Flashen im Befehl geprüft. Flash OK (18:30, Stand
  `9b2e139ca`, 2.7.26.9b2e139). Keine App, API oder CLI.
- Start 18:30:47: `state=OFFEN`, `no valid time, fallback every 6 h`. Start-Meldung nach 61 s gesendet:
  `Falle Start: OFFEN | Akku 93% 4.10V` (USB-Betrieb, Akkuwert ist Rauschen).
- Mitschnitt mit PC-Zeit und Standby-Sperre bis ca. 06:43 am 2026-12-02, Log (temporär):
  `/tmp/claude-1000/-home-johannes-projects-meshtastic-firmware/29bb8571-2efd-4081-8205-a1d14e68d5e6/scratchpad/trap3.log`
- Commit: `8191a421c`.

## 2026-12-01 – Weg A Schritt 3: Magnet-Test bestanden, Windboard außer Betrieb
- 18:43:29 Magnet weg → `ZU (gefangen oder Kabelbruch)`, 18:43:43 Magnet hin → `OFFEN`, jeweils sofort gesendet und von
  einem anderen Knoten weitergeleitet (implizites ACK nach 2–6 s, auch bei der Start-Meldung). Kein Neustart.
- Nutzer bestätigt: Start-Meldung, `ZU` und `OFFEN` kamen **als ntfy-Push über HA** an. MQTT/HA-Ankunft der Falle damit belegt ✅.
- Windboard ist vorerst außer Betrieb (OPEN.md).
- Commit: `5500acc8a`.

## 2026-12-02 – Weg A Schritt 3: Falle über Nacht ausgewertet, bestanden
- Mitschnitt 2026-12-01 18:30 bis 2026-12-02 06:43 ohne App, kein Neustart (`Reset reason` nur beim Flash).
- 19:09:49 `timesync ... -> FIRST` (`t` minus PC −2,5 s), 34 s später `time valid, schedule active (06:00 and 18:00 ...)`.
  Kein nachgeholter 18:00-Status.
- 12 von 12 erwarteten Gateway-Paketen (19:09 bis 06:09): 1× `FIRST`, 11× `KEEP`. `t` minus PC −2,2 bis −4,9 s,
  eigene Uhr minus `t` 0 bis +2 s. Kein `CORRECT`, `OUTLIER`, `OVERRIDE`, kein `forgotten`.
- **06:00:22 Status genau einmal:** `Falle Status: OFFEN | Akku 76% 3.95V` (Akkuwert im USB-Betrieb Rauschen).
- **Schritt 3 bestanden ✅.** Nutzer bestätigt: um 06:00 genau **ein** ntfy-Push.
- Nebenbei: `serlog.py` gibt beim Start eine Python-`SyntaxWarning` aus (`\[` im Hilfetext), ohne Auswirkung.
- Commit: `effaaa19f`.

## 2026-12-02 – Weg A Schritt 4: Abschluss
- Weg A ist fertig. Die Falle bekommt die Uhrzeit ohne App aus der stündlichen Gateway-Telemetrie: erste Zeit nach
  ≤ ca. 1 h, Abweichung 2–5 s, 06:00-Status genau einmal (Schritt 3). Windboard: Übernahme bestanden (Schritt 2), läuft aber
  noch mit dem älteren Stand und ist außer Betrieb (OPEN.md).
- Am Gerät nur `FIRST` und `KEEP` gesehen. `CORRECT`, `OUTLIER`, `OVERRIDE`, `PHONE_RECENT` und das Leeren des
  Slot-Gedächtnisses sind nur per PC-Test geprüft.
- Commits bis `effaaa19f` gepusht (auf Wunsch).
- `serlog.py`: `SyntaxWarning` behoben (Hilfetext als Raw-String), nur Text, keine Funktionsänderung.
- CLAUDE.md: Zeile „Zeitquelle“ an den Stand angepasst.
- Commit: `75275bebe`.

## 2026-12-02 – Windboard auf aktuellen Stand geflasht
- Seriennummer `EF0620E908252CC0` im Befehl geprüft, Flash OK (18:04, Stand `75275bebe`, 2.7.26.75275be, 728 712 B).
  Keine App, API oder CLI.
- Kurzer Mitschnitt (4 min): Start ohne Fehler im Modul, erstes Fenster nach 61 s, `60/60 valid, d=60`, Meldung
  `WIND d=60 bat=80%` gesendet. Uhrzeit kommt mit dem nächsten Gateway-Paket (gegen xx:09), nicht mitgeschnitten.
- Damit laufen Falle und Windboard auf demselben Stand (Schalter 2, Slot-Gedächtnis, 30-s-Grenze).
- Commit: dieser Commit (Hash im nächsten Eintrag).
