# Plan Windsensor (Schritte 1–6)

**Status:** Freigegeben am 2026-11-25. Schritte 1–4 erledigt (Doku, Basis, Windmodul, Hardwaretest), Schritt 5 gebaut, Board-Test offen (OPEN.md).
Der Fallenmelder ist fertig und am Board getestet. Sein Plan (Schritte 1–3) steht in der Git-Historie
(PLAN.md bis Commit `dd608a154`). Was gebaut wurde, steht in DECISIONS.md und DEVLOG.md.

Sensordaten, Verdrahtung und das festgelegte Textformat stehen in `WINDSENSOR.md`. Der Plan ist so geschrieben, dass
man ihn ohne den Chatverlauf umsetzen kann. Alle Fundstellen gelten für v2.7.26. Vor der Benutzung im Quelltext
gegenprüfen.

## Grundlagen (geprüft)
- **Serial1:** Auf nRF52 benutzt nur der GPS-Treiber Serial1 (`src/gps/GPS.cpp:42`). Er wird nur angelegt, wenn
  `gps_mode != NOT_PRESENT` ist (`src/main.cpp:890`). Das Serial-Modul nimmt auf nRF52 `Serial2`
  (`SERIAL_PRINT_PORT` = 2, SerialModule.cpp:66), nicht Serial1.
  Die Pins von Serial1 sind schon D6 (TX) und D7 (RX) (`PIN_SERIAL1_TX/RX` = `GPS_TX/RX_PIN`, variant.h:195).
  → `Serial1.begin(9600)` ist 8N1 (Adafruit-Core `Uart::begin`). Nach jedem Messfenster `Serial1.end()` aufrufen,
  sonst zieht der UART laut Core-Kommentar ~900 µA.
- **D0 als EN:** Am Header ist nur D0 frei. In der Standard-Kit-Variante ist `BUTTON_PIN` **nicht** definiert
  (variant.h:112 auskommentiert, nur `_i2c` und `_btb` setzen ihn). Darum gibt es keinen `UserButtonThread`
  (InputBroker.cpp:148/172). `config.device.button_gpio` wird nur innerhalb von `#ifdef BUTTON_PIN` benutzt.
  D0 ist sonst nur `PIN_GPS_STANDBY`, und das benutzt nur das GPS-Objekt, das es bei NOT_PRESENT nicht gibt.
  Hardware: R2 = 10 kΩ Pull-up nach 3V3 und Taster K1 nach GND auf dem Wio-Board, siehe OPEN.md.

## Schritt 1: Nur Doku ✅
`WINDSENSOR.md`, dieser Plan, CLAUDE.md-Regel zu abgeleiteten Envs, DEVLOG/DECISIONS/OPEN.

## Schritt 2: Basis um Taktmodus erweitern (Fallenmelder bleibt unverändert) ✅
- **Schutz:** In `CustomSensorModule.h/.cpp` wird `#if CUSTOM_SENSOR_TRAP` zu
  `#if CUSTOM_SENSOR_TRAP || CUSTOM_SENSOR_WIND`. Dazu kommt
  `#if CUSTOM_SENSOR_TRAP && CUSTOM_SENSOR_WIND` → `#error`, damit nicht beide gleichzeitig gebaut werden
  (ein `static_assert` geht nicht, weil ein nicht definiertes Flag dort kein gültiger Ausdruck ist).
  `CUSTOM_SENSOR_NAME` ist standardmäßig `"Wind"`, wenn `CUSTOM_SENSOR_WIND` gesetzt ist, sonst `"Falle"`.
- **Neue virtuelle Hooks.** Die Standardwerte lassen den Fallenmelder genau so laufen wie bisher:
  - `virtual uint32_t reportIntervalMs() { return 0; }`: 0 heißt Fallenmodus (Start, 06/18, 6-h-Fallback, wie
    bisher). Ein Wert > 0 heißt Taktmodus: `handleSchedule()` läuft nicht, stattdessen `handlePeriodic()`.
  - `virtual void startMeasurement() {}`: Beginn des Messfensters.
  - `virtual int32_t runMeasurement() { return 0; }`: ms bis zum nächsten Aufruf, **0 = fertig**.
  - `virtual void formatReport(char *buf, size_t len, const char *battery) {}`: der komplette Meldungstext.
- **`handlePeriodic()`** (private):
  - `nextCycleMs` startet bei `Setup + CUSTOM_SENSOR_BOOT_REPORT_DELAY_MS` (60 s).
  - Ist ein Zyklus fällig und läuft gerade keine Messung: `nextCycleMs += reportIntervalMs()`. Liegt das schon in
    der Vergangenheit, stattdessen `millis() + Intervall`. Dann `startMeasurement()` aufrufen und `measuring = true`
    setzen. Danach sofort `runMeasurement()`.
  - Während `measuring`: Ist `measureDueMs` erreicht, `r = runMeasurement()` aufrufen. Ist `r == 0`, dann
    `measuring = false` und die Meldung senden. Sonst `measureDueMs = millis() + r`.
  - Der Takt zählt ab Fensterbeginn, so verschiebt er sich nicht. Die Meldung kommt ~122 s nach Fensterbeginn.
- **Rückgabe `runOnce()`:** Zusätzlich das Minimum mit der Restzeit bis `nextCycleMs` bzw. `measureDueMs` bilden.
  `sensorWakeMs()` bleibt die letzte Abfrage.
- **Batterie:** Neue protected Hilfsfunktion `batteryPercentText(char *buf, size_t len)` liefert `"87%"` oder `"USB"`
  (gleiche Quelle und gleiche `#if`-Bedingung wie in `sendReport`). Der Text des Fallenmelders bleibt unverändert.
- **Nur-Log-Modus:** Neues Flag `CUSTOM_SENSOR_LOG_ONLY`, Standard 0. Bei 1 loggt `sendText()` nur
  `"%s: LOG ONLY, not sent '%s'"` und gibt true zurück. Bei 0 bleibt der Code genau wie bisher (`#if`).
- `sendText()` wird `protected`. Kanal-Sperre und `want_ack` gelten damit auch für den Windsensor.
- Danach den **Fallenmelder bauen** und Flash/RAM vergleichen (vorher 725 896 B / 102 204 B).
  Erwartet: wenige Bytes mehr, keine Änderung im Ablauf. Ergebnis: +448 B, RAM gleich (DEVLOG).

## Schritt 3: `WindSensorModule` (nur Log) + Environment ✅
- **Neues Environment** in `variants/nrf52840/seeed_xiao_nrf52840_kit/platformio.ini`:
  ```
  [env:seeed_xiao_nrf52840_kit_wind]
  extends = env:seeed_xiao_nrf52840_kit
  board_level = extra
  build_flags = ${env:seeed_xiao_nrf52840_kit.build_flags}
    -UCUSTOM_SENSOR_TRAP
    -DCUSTOM_SENSOR_WIND=1
  ```
  Nur Modul-Flags, keine Pin-Änderungen. Das Fallen-Env bleibt unverändert. Prüfen, dass `-U` nach `-D` wirkt:
  In der Wind-ELF dürfen keine TrapSensor-Symbole stehen (`nm`).
- **Registrierung** in `src/modules/Modules.cpp`: `#if CUSTOM_SENSOR_WIND` mit Include und
  `windSensorModule = new WindSensorModule();` direkt beim Fallenmelder.
- **Neue Dateien** `src/modules/CustomSensor/WindSensorModule.{h,cpp}`, Schutz `#if CUSTOM_SENSOR_WIND`.
- **Build-Flags (Standardwert im Header):** `WIND_EN_PIN D0`, `WIND_MODBUS_ADDR 0x04`, `WIND_RAW_PER_DEGREE 10`,
  `WIND_WARMUP_MS 2000`, `WIND_WINDOW_MS 120000`, `WIND_SAMPLE_MS 2000`, `WIND_RESPONSE_TIMEOUT_MS 200`,
  `WIND_REPORT_INTERVAL_MS (30 * 60 * 1000UL)`. Im Wind-Env in Schritt 3 zusätzlich `-DCUSTOM_SENSOR_LOG_ONLY=1`.
- **Sperre beim Kompilieren:** `#if defined(BUTTON_PIN) && (BUTTON_PIN == WIND_EN_PIN)` → `#error`. Dann wäre D0
  ein Taster, siehe Grundlagen.
- **`setupSensor()`:**
  - Ist GPS nicht `NOT_PRESENT`: `LOG_ERROR("Wind: DISABLED - D6/D7 are the GPS UART (Serial1) ...")` und false.
  - Sonst `pinMode(WIND_EN_PIN, OUTPUT); digitalWrite(WIND_EN_PIN, LOW);` (HIGH = Sensor an).
  - Pin-Map loggen wie beim Fallenmelder (EN, TX, RX).
  - `takeChangeEvent()` gibt immer false zurück. `formatState()` liefert den letzten Wert, nur fürs Init-Log.
- **Zustandsmaschine** (`startMeasurement`/`runMeasurement`, nie ein langes `delay`):
  1. `startMeasurement()`: EN HIGH, `Serial1.begin(9600)`, Zähler und Summen auf 0, `windowStartMs` merken,
     Zustand WARMUP. Rückgabe von `runMeasurement()`: `WIND_WARMUP_MS`.
  2. REQUEST: Empfangspuffer leeren (`while (Serial1.available()) Serial1.read();`), dann 8 Bytes
     `04 03 00 00 00 01 CRClo CRChi` senden (CRC im Code berechnet, ergibt `84 5f`). Zustand WAIT, Rückgabe 20.
  3. WAIT: Verfügbare Bytes in einen Puffer (max. 16) lesen. Bei 7 Bytes, oder nach `WIND_RESPONSE_TIMEOUT_MS`,
     die Antwort auswerten. Sonst Rückgabe 20.
  4. Auswerten: Adresse, Funktion 0x03, Bytezahl 2, CRC (0xA001, Low-Byte zuerst), dann
     `raw <= 360 * WIND_RAW_PER_DEGREE`. Ist alles gültig:
     `deg = raw / (float)WIND_RAW_PER_DEGREE`, `sumSin += sinf(rad)`, `sumCos += cosf(rad)`, `valid++`.
  5. Nächste Anfrage im 2-s-Raster ab Fensterbeginn. Sind seit Fensterbeginn `WIND_WARMUP_MS + WIND_WINDOW_MS`
     vergangen: EN LOW, `Serial1.end()`, Ergebnis berechnen, Rückgabe 0.
  - Ergebnis: Bei `valid == 0` ist es `ERR`. Sonst `atan2f(sumSin, sumCos)` in Grad, auf 0..359 bringen,
    ganzzahlig runden, 360 → 0.
- **`formatReport`:** `"WIND d=%d bat=%s"` bzw. `"WIND d=ERR bat=%s"`.
- **Logs:**
  - Pro Antwort: `Wind: raw=%u (0x%04x)`, oder `Wind: timeout, got %u bytes: <hex>`, `Wind: CRC bad: <hex>`,
    `Wind: out of range raw=%u`.
  - Pro Fenster: `Wind: window done, %u/%u valid, d=%d`.
- Danach **beide Envs bauen** und die Größe messen (Falle muss gleich bleiben wie nach Schritt 2).

## Schritt 4: Erster Hardwaretest ✅ (Ergebnis im DEVLOG)
- **Aufbau:** Fahne direkt an 5 V (USB-Pin des XIAO), noch ohne Step-up. RS485-Modul an 3V3. Modul-TX → D6,
  Modul-RX → D7 (im Test so ermittelt), A/B zur Fahne. Vorher die TX-Spannung des Moduls messen (≤ 3,3 V).
- **Gerät:** `gps_mode = NOT_PRESENT`, Primary-Channel privat.
- **Flash:** `pio run -e seeed_xiao_nrf52840_kit_wind -t upload --upload-port /dev/ttyACM0`, im Log-Modus.
  Für schnellere Fenster einmalig mit `PLATFORMIO_BUILD_FLAGS="-DWIND_REPORT_INTERVAL_MS=300000"` (5 min) bauen.
- **Mitschnitt:** `~/.platformio/penv/bin/python -I docs/custom-sensor/tools/serlog.py /dev/ttyACM0 <sek> <datei>`
  im Hintergrund laufen lassen.
- **Ablauf:**
  - Kommt keine Antwort (nur Timeouts mit 0 Bytes): erst TX/RX tauschen, dann A/B.
  - Kommen Bytes, aber der CRC ist falsch: Baudrate oder Adresse prüfen und den Hex-Dump ansehen.
  - **Fahne nacheinander auf N, O, S, W** stellen, jeweils ein paar Werte lang festhalten, Rohwert notieren.
    Erwartet bei 0,1°: N≈0/3600, O≈900, S≈1800, W≈2700. Prüfen:
    - **Skalierung:** 900 oder 90 bei Ost?
    - **Drehsinn:** O vor S im Uhrzeigersinn steigend?
    - **Nullpunkt:** N ≈ 0, wenn der Pfeil am Sockel nach Nord zeigt.
- Ergebnis ins DEVLOG, die Entscheidung zur Skalierung ins DECISIONS.

## Schritt 5: Senden einschalten, Nullpunkt korrigieren (gebaut, Board-Test offen)
- `WIND_RAW_PER_DEGREE` bleibt 10, Drehsinn passt. Nullpunkt passt nicht: eigenes Flag `WIND_OFFSET_DEG`
  (Anzeige an der Nordmarke, wird vom Ergebnis abgezogen). Gemessen: 214.
- Vor dem Einschalten des Sendens: Primary-Channel privat.
- `-DCUSTOM_SENSOR_LOG_ONLY=1` aus dem Wind-Env entfernen.
- Board-Test: `WIND d=… bat=…` erscheint in der App und kommt in HA an. Einmal die Fahne abziehen →
  `WIND d=ERR bat=…`.

## Schritt 6: Versorgung (später)
- Step-up 3,7 → 5 V mit EN an D0. Entscheidung R2 auslöten ja/nein, siehe OPEN.md.
- Ruhestrom des RS485-Moduls und der Gesamtschaltung messen.

## Allgemeines Vorgehen
- Nach jedem Schritt bauen:
  - Falle: `pio run -e seeed_xiao_nrf52840_kit`
  - Wind: `pio run -e seeed_xiao_nrf52840_kit_wind`
  - Flash/RAM (`arm-none-eabi-size`, Flash = text + data) vorher und nachher ins DEVLOG.
- DEVLOG, DECISIONS, OPEN und PLAN aktualisieren, **ein** Commit pro Schritt.
- **Vor dem Flashen fragen**, erst nach „Board ist angeschlossen“.
- Zeitvergleiche immer vorzeichenlos (`(uint32_t)(millis() - t)`), wegen des `millis()`-Überlaufs.

---

# Plan vom 2026-11-30 (A geflasht, B vorbereitet, C abgeschlossen): Windsensor abschließen, HA einrichten, Uhrzeit per Mesh diagnostizieren

## Context
- **Stand:** Windsensor Schritt 5 ist committet (`6266a02b3`). Auf dem Board läuft die sendende Version mit 5-min-Takt.
  Laut Nutzer funktioniert sie. In der Doku noch offen: `d≈0`, `d=ERR`, Ankunft in HA, Endversion.
- **Uhrzeit:** Falle und Wind bekommen sie laut Nutzer nur von der App. Nach einem Neustart ohne App fehlt sie.
  Folge: Falle meldet alle 6 h statt 06/18 Uhr. Der Wind-Takt braucht keine Uhrzeit.
- **Vorgabe des Nutzers:** bei der Uhrzeit erst nur Diagnose, 30-min-Takt, HA mit Sensoren + ERR/Ausfall + Richtungswechsel.
  Der Heltec V4 zu Hause (MQTT-Knoten mit GPS) kommt als zweite Zeitquelle infrage.

## Was über die Uhrzeit feststeht (im Quelltext geprüft)
Ein Empfänger übernimmt die Zeit aus einem Positionspaket nur, wenn alles zutrifft:
1. Das Paket kommt auf dem Primary-Channel (`PositionModule.cpp:93`). Der Sender nutzt den ersten Kanal mit
   Positionsgenauigkeit ≠ 0. Bei Genauigkeit 0 auf allen Kanälen sendet er nichts.
2. `time` ≠ 0: Der Sender hat selbst NTP- oder GPS-Zeit. Mesh-Zeit entfernt er aus dem Paket.
3. `location_source >= LOC_INTERNAL`. Bei „Feste Position“ ist sie `LOC_MANUAL`, die Zeit wird verworfen.
4. Der Empfänger hatte in den letzten 24 h seit Boot **keine** App-Zeit (`hasQualityTimesource`).
5. Zeit ≥ `BUILD_EPOCH` (Mitternacht des Build-Tages).

Standardintervall für Positionen: 1 h, bei Router-Rollen 12 h. In den Logs vom 29.11. ist kein Positionspaket zu sehen, die
Mitschnitte waren aber kurz. Die Ursache ist also **nicht bewiesen**. Der Heltec braucht keine Sonderbehandlung im Code:
Jeder Knoten, der 1–3 erfüllt, dient als Zeitquelle.

## Schritt A: Endversion mit 30 min
- Keine Code-Änderung: `WIND_REPORT_INTERVAL_MS` ist schon 30 min (`WindSensorModule.h`).
- Vorher, noch mit der 5-min-Version (schnellere Tests): `d≈0` und `d=ERR` mit Ansage nachholen, falls noch nicht geschehen.
- `pio run -e seeed_xiao_nrf52840_kit_wind` **ohne** `PLATFORMIO_BUILD_FLAGS`, Größe messen.
- Vor dem Flashen fragen, dann flashen. Doku + Commit.

## Schritt B: HomeAssistant
- **Neue Datei** `docs/custom-sensor/homeassistant-wind-example.yaml`, mit Platzhaltern wie in den vorhandenen Beispielen
  (`homeassistant-example.yaml`, `homeassistant-heartbeat-example.yaml`). Echte Knotennummern nur im Chat:
  - **Sensoren** als trigger-basierte Template-Sensoren (MQTT-Topic wie bisher, Filter `from`, `type == 'text'`, Text beginnt
    mit `WIND `): Grad (0–359), Himmelsrichtung (8 Sektoren: N, NO, O, SO, S, SW, W, NW), letzter Status (`OK`/`ERR`).
    `d=ERR` lässt Grad und Himmelsrichtung unverändert. Dazu ein Sensor für `bat` (Nutzer: Rauschen stört nicht).
  - **Richtungswechsel:** ntfy „Wind dreht von W auf NW (305°)“. Hysterese: neuer Sektor erst, wenn die Richtung mehr als 30°
    von der Mitte des alten entfernt ist (Sektorgrenze 22,5°), sonst gäbe es an der Grenze ständig Pushes.
    Beim ersten Wert keine Meldung. Zusätzlich zwei gleiche Meldungen in Folge und 1 h Sperrzeit.
  - **ERR:** ntfy einmal beim Wechsel OK → ERR, einmal „wieder OK“.
  - **Ausfall:** Muster aus `homeassistant-heartbeat-example.yaml`, Schwelle **100 min** (drei verpasste Meldungen),
    Wiederholung nach 6 h, „wieder da“-Meldung.
- Wind-Knoten in der vorhandenen **Akku-Regel** mit eigenem Namen aufnehmen (Nutzer, 2026-11-30).
- Claude hat keinen Zugriff auf HA: Nutzer trägt ein (Helfer und Templates in `configuration.yaml`, Automationen in
  `automations.yaml`), prüft die Konfiguration, schickt Fehler.
- Kommt nichts an: erst am Heltec prüfen, ob die Textmeldung ankommt. „OK to MQTT“ am **sendenden** Wind-Knoten ist nur nötig,
  wenn der Broker keine private Adresse hat (`MQTT.cpp:784`).

## Schritt C: Uhrzeit-Diagnose (keine Firmware-Änderung)
1. **Nutzer liest in der App ab** (nichts ändern), für Heltec und Solarknoten: GPS-Modus, Feste Position, Positionsintervall,
   Rolle, Genauigkeit je Kanal, welcher Kanal Primary ist, Firmware-Version.
2. **Mitschnitt am Windboard ohne App-Zeit:** Bluetooth am Handy aus bzw. App nicht mit dem Board verbinden, dann Board neu
   starten (kurz stromlos). Sonst überdeckt Bedingung 4 alles. Während des Tests keine App-Verbindung zum Board.
   `serlog.py` im Hintergrund, mindestens 13 h (über Nacht), damit auch ein 12-h-Intervall erfasst wird. Vorher Standby des
   PCs ausschließen.
3. **Auswerten**, nach Absender getrennt:

   | Log | Bedeutung |
   |---|---|
   | kein `POSITION node=` | Sender sendet nicht, anderer Kanal, oder nicht in Reichweite |
   | `POSITION ... time=0` | Sender hat selbst keine NTP-/GPS-Zeit |
   | `unknown or manual source` | Feste Position |
   | `have a GPS, RTC, or Phone/NTP` | App-Zeit noch aktiv, Test ungültig |
   | `before build epoch` | Zeit des Senders falsch |
   | POSITION, aber keine Zeit-Zeile | nicht auf Primary |
   | `Upgrade time to quality Net` | funktioniert, dieser Knoten taugt als Quelle |

4. **Ergebnis vorlegen, Nutzer entscheidet.** Keine Korrektur ohne neue Freigabe. Mögliche Korrekturen:
   - Einstellung am Heltec anpassen (bevorzugt, wenn das genügt), wirkt sofort für alle Varianten.
   - Zeitübernahme in `CustomSensorModule` (hört Position/Telemetrie auf dem Primary-Channel mit).
   - Gilt die Diagnose auch für den Fallenmelder? Dort mit einem kurzen Mitschnitt gegenprüfen.

## Dateien
- Neu: `docs/custom-sensor/homeassistant-wind-example.yaml`
- Geändert: `docs/custom-sensor/{DEVLOG,DECISIONS,OPEN,PLAN}.md` (je Schritt, ein Commit pro Schritt), `homeassistant-example.yaml`
  (Akku-Regel), `WINDSENSOR.md` nur falls nötig
- **Kein** Firmware-Code, keine Upstream-Datei, keine Einstellung an bestehenden Knoten

## Prüfung
- A: Log zeigt zwei `measurement window started` im Abstand von 30 min, je 60/60 gültig, Meldung kommt in App und MQTT an.
- B: YAML-Syntax lokal prüfen; Sektor- und Hysterese-Templates lokal mit Jinja über 0–359° testen (Grenzen 22/23°, 337/338°,
  Sprung über Nord). In HA: Testmeldungen per `mqtt.publish` auf das Topic (Richtung, Wechsel, ERR). Ausfall: Helfer
  „zuletzt gesehen“ 2 h zurückstellen. Danach echte Meldung abwarten.
- C: Tabelle oben ausgefüllt, Ursache mit Log-Zeile belegt.

## Reihenfolge
A → B → C. C läuft über Nacht auf der 30-min-Endversion und misst so zugleich den Dauerbetrieb.

# Plan vom 2026-12-01 (freigegeben): Uhrzeit aus Gateway-Telemetrie (Weg A)

Empfänger in `src/modules/CustomSensor/` (`TimeSync.*`, `TimeSyncRules.h`), gemeinsam für alle Sensoren. Schalter
`CUSTOM_SENSOR_TIME_SYNC`: 0 aus (Standard), 1 nur Log, 2 übernehmen. Keine Upstream-Datei, keine Einstellung an
bestehenden Knoten. **Vor jedem Flashen fragen.**

## Regeln, in dieser Reihenfolge
1. Nur Geräte-Telemetrie vom Gateway, Primary-Channel, Broadcast, nicht über MQTT.
2. Vor `BUILD_EPOCH` oder mehr als 40 Jahre danach: verwerfen (`INVALID`).
3. App-Zeit jünger als 24 h: nur loggen (`PHONE_RECENT`).
4. Noch keine Zeit: übernehmen (`FIRST`).
5. Abweichung bis 3 h: übernehmen (`CORRECT`), unter 30 s nichts tun (`KEEP`).
6. Abweichung über 3 h: nur loggen (`OUTLIER`, WARN). Das dritte von 3 aufeinanderfolgenden, untereinander konsistenten
   (±60 s nach Abzug der verstrichenen Zeit) wird übernommen (`OVERRIDE`, WARN). Jedes andere Ergebnis bricht die Serie ab.

## Schritte (je ein Commit mit Doku)
1. **Nur-Log am Windboard** (bestanden ✅): flashen nach OK, mindestens 3 Pakete (ca. 3 h) ohne App. `serlog.py ... stamp`,
   Abweichung = `t` minus PC-Stempel. Weiter nur, wenn jede Abweichung ≤ 10 s, sonst vorlegen.
2. **Übernahme am Windboard** (bestanden ✅): Schalter 2, fragen, flashen, ohne App. Erwartet: Zeit nach ≤ ca. 1 h, Log zeigt Uhrzeit statt
   `??:??:??`, 30-min-Takt bleibt.
   **2b (freigegeben, gebaut):** Slot-Gedächtnis gegen doppelte 06/18-Meldung, Grenze 5 s → 30 s.
   **2c (freigegeben, gebaut):** Bei `OVERRIDE` Slot-Gedächtnis leeren, WARN.
   **2d (freigegeben, gebaut):** Leeren bei jeder Korrektur über 3 h, auch App-Zeit (`largeJump()`), ersetzt 2c.
3. **Falle** (geflasht, Magnet-Test bestanden, Uhrzeit und 06:00 offen): bis dahin Schalter 0 (Größe nur durch 2b–2d geändert). Dann Schalter 2, bauen, messen, fragen, flashen. Test:
   Start-Meldung, Magnet weg/hin, `schedule active` ohne App, Status um 18:00 oder 06:00.
4. **Abschluss:** Doku. Pushen nur auf Wunsch.

Flash-Kosten je Schritt messen, über 4 kB anhalten und fragen.
