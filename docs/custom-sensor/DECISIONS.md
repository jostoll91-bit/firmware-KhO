# Entscheidungen – Custom Sensor-Modul (Fallenmelder v1, Windsensor)

Kurz und mit Begründung. Basis: Firmware v2.7.26, Board `seeed_xiao_nrf52840_kit`.

## Grundsätzliches
- **Eigenes Modul statt Detection Sensor Module patchen.** Das eingebaute Modul hat offene Bugs
  (#7541, #8977, Discussion #10924) und pollt alle 100 ms. Unser Modul liegt getrennt in `src/modules/CustomSensor/`
  und lässt Upstream-Dateien in Ruhe (einfacher Rebase).
- **Keine Protobuf- oder Wire-Änderung.** Das bestehende Netz soll unverändert weiterlaufen.
- **Konfiguration per Build-Flags**, keine neue Config-Struktur. Eingeschaltet wird mit `-DCUSTOM_SENSOR_TRAP=1`
  im Env `seeed_xiao_nrf52840_kit`.
- **Trennung:** `CustomSensorModule` (gemeinsam: Thread, Senden, Zeitplan, Batterie) und `TrapSensorModule`
  (nur Erfassung des Reed-Kontakts). Wind- und Weidezaunsensor sollen später dieselbe Basis nutzen.
- **Reiner `OSThread` statt `SinglePortModule`.** Wir senden nur. Mit Port TEXT_MESSAGE_APP würde ein
  SinglePortModule jede eingehende Textnachricht "wollen".

## Hardware / Pin
- **D6 statt "43".** `g_ADigitalPinMap[6] = 43` = P1.11. An `pinMode`/`attachInterrupt` gehört die
  Arduino-Nummer (D6). `pinMode(43)` macht nichts, weil 43 >= `PINS_COUNT` (33) ist.
- **GPS muss `NOT_PRESENT` sein.** D6 ist in der Default-Variante `GPS_TX_PIN`. Bei NOT_PRESENT wird kein GPS
  angelegt (main.cpp:890). Sonst schaltet sich das Modul mit einer Fehlermeldung ab.
- **Externer 1-MOhm-Pull-up nach 3V3, `pinMode(INPUT)`.** Der interne Pull-up (~13 kOhm) würde bei geschlossenem
  Kontakt ~250 µA ziehen. Mit 1 MOhm: Falle scharf (Kontakt zu, Pin LOW) ≈ 3 µA, gefangen (Pin HIGH) = 0.
- **Logik (korrigiert, `TRAP_CLOSED_MEANS_OPEN=1` ist Standard): Magnet am Reed = Kontakt geschlossen = Pin LOW =
  Falle OFFEN (scharf). Magnet weg = Kontakt offen = Pin HIGH = Falle ZU (gefangen) oder Kabelbruch.**
  Texte: `OFFEN` bzw. `ZU (gefangen oder Kabelbruch)`. Ein Kabelbruch löst also denselben Alarm aus wie ein Fang
  und fällt sicher auf. Umkehren mit `-DTRAP_CLOSED_MEANS_OPEN=0`. Bis Schritt 3 war die Zuordnung vertauscht
  (Standard 0), siehe DEVLOG.
- **Interrupt (CHANGE) + 200 ms Debounce** statt Polling. Ein Zustand zählt erst, wenn er 200 ms stabil war.
  Eine Meldung gibt es nur, wenn er sich vom zuletzt gemeldeten Zustand unterscheidet.
- **Flankenzähler `edgeCount` statt `bool edgePending`** zwischen ISR und Thread. Bei einem bool müsste der Thread
  das Flag zurücksetzen, und eine Flanke genau in diesem Moment ginge verloren. Beim Zähler schreibt nur der ISR.
  Der Thread merkt sich `handledEdgeCount`. `edgeCount` und `lastEdgeMs` sind `volatile`.
- **Restrisiko, bewusst akzeptiert:** `OSThread::run()` setzt nach `runOnce()` das Intervall (OSThread.cpp:96).
  Ein ISR in den paar Takten zwischen `sensorWakeMs()` und diesem Setzen würde erst beim nächsten Weckzeitpunkt
  bearbeitet (≤60 s). Der Zustand geht nicht verloren, die Meldung kommt nur verspätet.

## Senden
- **Textnachricht (TEXT_MESSAGE_APP), Broadcast, Primary-Channel**, damit der Zuhause-Knoten ohne Anpassung
  weiterleitet.
- **Mindestabstand 10 s** zwischen Ereignis-Meldungen. Danach wird nur der Endzustand gemeldet, damit ein
  flatternder Kontakt das Mesh nicht flutet. Verglichen wird mit dem **zuletzt gesendeten** Zustandstext
  (`lastSentState`, beim Boot = Boot-Zustand). Endet das Flattern im schon gemeldeten Zustand, wird nichts
  gesendet und die Pause startet nicht neu.
- **Kanal-Sperre:** Ist der Primary-Channel der öffentliche Standardkanal (Standard-PSK + Preset-Name, z. B.
  "LongFast"), wird nicht gesendet. Es gibt eine deutliche Warnung im Log.
- **`want_ack=true` für alle Meldungen (seit 2026-11-25, Flag `CUSTOM_SENSOR_WANT_ACK`, Standard 1).** Bei
  Broadcasts wiederholt der Router bis zu 3-mal, bis ein Nachbar das Paket per LoRa weitersendet (implicit ACK,
  ReliableRouter.cpp:42–62). Bestätigt ist nur der erste Hop, nicht die Ankunft beim Zuhause-Knoten. Gilt auch für
  Start- und Statusmeldungen, weil die ebenfalls `ZU` (Alarm) enthalten können. Kostet im Normalfall keine
  Sendezeit, nur wenn kein Nachbar weitersendet. Mit `-DCUSTOM_SENSOR_WANT_ACK=0` wieder wie v1. Am Board bestätigt (DEVLOG 2026-11-25).
- **Pause startet nur bei einem Sendeversuch.** Bestätigt am Board (Test 2a): Endet die Pause mit dem schon
  gesendeten Zustand, geht der nächste echte Wechsel sofort raus statt bis zu 10 s später.
- **Kanal-Sperre zählt als Sendeversuch** für den Mindestabstand, damit die Warnung das Log nicht flutet.
- **Batterie** aus `powerStatus` (wird alle 20 s aktualisiert). Ohne erkannten Akku steht "USB" im Text.
  Prozent nur, wenn das Board `BATTERY_PIN` oder `HAS_PMU` hat (sonst gibt es `getBatteryChargePercent()` nicht);
  das Kit hat `BATTERY_PIN`.

## Zeit
- **Zeit nur aus dem Mesh:** v2.7.26 übernimmt Mesh-Zeit nur aus Positions-Paketen mit echtem GPS
  (`location_source >= LOC_INTERNAL`). Der Solarknoten hat GPS.
- **Europe/Berlin wird im Code aus UTC berechnet** (EU-Sommerzeitregel). So hängt es nicht von `config.device.tzdef`
  ab und ändert keine globalen Einstellungen. Bestätigt durch den Board-Test: Im Gerät steht
  `CET-1CEST,M3.4.0/2,M10.4.0/3` (4. statt letzter Sonntag). Das wäre in manchen Jahren eine Woche falsch.
- **Berlin-Rechnung in eigener Header-Datei (`BerlinTime.h`)**, ohne `gmtime`/`mktime` und ohne Firmware-Abhängigkeit.
  So lässt sie sich auf dem PC gegen die Zeitzonen-Datenbank prüfen (2024–2040 fehlerfrei).
- **Statusmeldung 06:00 und 18:00.** Verpasste Termine werden nicht nachgeholt. Erkennung über "zuletzt vergangener
  Termin" (Slot), geprüft bei jedem Lauf (≤60 s), kein eigener Wecker.
- **Zeit gilt auch aus der App** (beim Verbinden gesetzt). Wir nehmen alles ab `RTCQualityFromNet`.
- **Startmeldung 60 s nach dem Boot**, danach zählt der 6-h-Fallback ab dort.
- **Fallback ohne gültige Zeit:** Statusmeldung alle 6 h ab Boot.

## Betrieb
- **Zielrolle SENSOR, zum Testen `is_power_saving=false`.** Die Rolle beeinflusst das Senden von Textnachrichten
  nicht. Mit power_saving macht der nRF52 "Deep Sleep" als `delay()` + Reset. Dann laufen keine Module, und die
  Uhrzeit ist danach weg.

## Windsensor (Plan freigegeben 2026-11-25, Details in WINDSENSOR.md und PLAN.md)
- **Taktmodus in der Basis statt eigener Basisklasse.** Der neue Hook `reportIntervalMs()` liefert standardmäßig 0,
  dann läuft der Fallenmodus wie bisher (Start, 06/18, Fallback). Ein Wert > 0 schaltet auf "alle N ms messen und
  melden". Die Messung selbst steckt im Sensormodul (`startMeasurement`/`runMeasurement`), ebenso der Text
  (`formatReport`). Zeitplan und Senden bleiben in der Basis. Der Fallenmelder überschreibt die neuen Hooks nicht.
  Die Auswahl passiert zur Laufzeit. Die Falle trägt dafür +448 B Flash mit, ohne `#if`-Weichen im Ablauf
  (einfacher zu lesen, Flash reicht).
- **Kein Startbericht, keine 06/18-Meldung beim Windsensor.** Das erste Messfenster beginnt 60 s nach dem Boot,
  danach alle 30 min, gezählt ab Fensterbeginn (der Takt verschiebt sich nicht).
- **Modbus selbst implementiert** (eine Anfrage, eine Antwort, CRC16), keine Bibliothek. Das spart Flash, und es wird
  nur ein Register gelesen.
- **Serial1 nur im Messfenster offen** (`begin`/`end`). Ein offener UART zieht auf dem nRF52 ~900 µA.
- **Vektor-Mittel** (sin/cos) statt arithmetischem Mittel, damit 350° und 10° → 0° ergibt.
- **Auswahl per eigenem Environment `seeed_xiao_nrf52840_kit_wind`** (`extends` auf das Kit-Env, nur Modul-Flags:
  `-UCUSTOM_SENSOR_TRAP -DCUSTOM_SENSOR_WIND=1`). Gleiche Hardware-Variante, keine Pin-Änderungen. Das Fallen-Env
  bleibt unverändert. Beide Module zusammen verhindert ein `#error`. Geprüft: `-U` wirkt (keine TrapSensor-Symbole
  in der Wind-ELF).
- **Namensschema der Environments:** ein Environment pro Sensor, per `extends` von `seeed_xiao_nrf52840_kit`,
  Suffix = Sensor: `_wind`, später `_fence`. Nur Modul-Flags, keine Pin-Änderungen. Der Fallenmelder bleibt vorerst
  im Basis-Environment `seeed_xiao_nrf52840_kit`. Beim Weidezaun prüfen, ob die Falle ebenfalls nach `_trap`
  umzieht (dann wäre das Basis-Env ohne Sensormodul).
- **EN des Step-ups an D0.** Am Header ist nur D0 frei (D1–D5, D8–D10 LoRa/SPI, D6/D7 UART). Prüfung, ob die
  Firmware D0 als Taster benutzt: **nein.** In der Standard-Kit-Variante ist `BUTTON_PIN` nicht definiert
  (variant.h:112 auskommentiert, nur `_i2c`/`_btb` setzen ihn), also gibt es keinen `UserButtonThread`
  (InputBroker.cpp:148/172). `config.device.button_gpio` wirkt nur innerhalb von `#ifdef BUTTON_PIN`. D0 ist sonst
  nur `PIN_GPS_STANDBY`, das nur das GPS-Objekt benutzt (bei NOT_PRESENT nicht vorhanden). Abschalten ist also nicht
  nötig. Als Absicherung gibt es im Wind-Build ein `#error`, falls `BUTTON_PIN == WIND_EN_PIN`.
  Hardware-Folgen von R2 (10 kΩ Pull-up) und Taster K1 auf dem Wio-Board: siehe OPEN.md.
- **Erster Hardwaretest nur mit Log** (`CUSTOM_SENSOR_LOG_ONLY=1`): N/O/S/W-Rohwerte klären Skalierung (Datenblatt
  widersprüchlich: 0,1° vs. 1°), Drehsinn und Nullpunkt, bevor etwas ins Mesh geht.

## Verworfene Ideen
- **Akku-Teil im Meldungstext abschaltbar oder plausibilisiert** (z. B. Build-Flag `SHOW_BATTERY`, oder springende
  Werte als "Akku ?" ausgeben): **nicht umgesetzt.** Grund: Es ist kein Akku verfügbar, alles läuft im USB-Betrieb.
  Der Akkuwert ist dort Rauschen, wird aber nirgends ausgewertet (HA wertet nur den Teil vor `|` aus, der
  Fallen-Knoten ist von der Akku-Regel ausgeschlossen). Das Rauschen stört nicht. **Bei echtem Akku neu bewerten.**

## Windsensor: Skalierung und Nullpunkt (2026-11-29)
- **Skalierung 0,1°** (`WIND_RAW_PER_DEGREE 10`): am Sensor gemessen, das Datenblatt-Beispiel (1°) ist falsch.
- **Nullpunkt per `WIND_OFFSET_DEG` im Code** statt mechanisch: An der Fahne ist keine Schraube
  zu sehen, zum Verstellen müsste man sie zerlegen. **Offset 214°**, bezogen auf die
  **Delle am Sockel**. Die Delle ist identisch mit dem Nord-Pfeil aus dem Datenblatt und muss bei der Montage nach
  **geografisch Nord** zeigen. Der Wert gilt nur für diese Fahne (Standard im Header: 0).

## Windsensor in HomeAssistant (2026-11-30)
- **8 Sektoren mit Hysterese:** Der alte Sektor gilt, bis die Richtung mehr als 30° von seiner Mitte weg ist
  (Grenze 22,5°). Sonst gäbe es an der Grenze ständig Pushes.
- **Ausfall-Alarm nach 100 min** (drei verpasste Meldungen bei 30-min-Takt). `ERR` zählt als Lebenszeichen und wird
  eigens gemeldet.
- **Richtungs-Push zusätzlich mit Bestätigung (zwei Meldungen in Folge, `ERR` setzt zurück) und 1 h Sperrzeit.** Verglichen
  wird mit der zuletzt gemeldeten Richtung, nach der Sperre kommt also nur der Endstand. Beides einzeln abschaltbar.
- **Batterie in HA aufgenommen** (Sensor und Akku-Regel), obwohl im USB-Betrieb Rauschen. Wunsch des Nutzers.
- **Uhrzeit: erst Diagnose, dann entscheiden.** Keine Korrektur ohne neue Freigabe.

## Uhrzeit aus Gateway-Telemetrie (2026-12-01)
- **Weg A statt GPS oder HA-Nachricht:** Die Telemetrie kommt ohnehin stündlich und enthält die Zeit. Keine Änderung an
  bestehenden Knoten, kein zusätzlicher Funkverkehr. Eine Textnachricht aus HA bräuchte am Gateway Downlink und einen
  Kanal `mqtt`. `sendposition` scheitert an der fehlenden Quelle (`LOC_UNSET`).
- **Nur ein festgelegter Knoten**, nur Primary-Channel, nur Broadcast, nicht über MQTT. Schützt nicht vor jemandem mit
  Kanalschlüssel.
- **Knotennummer in lokaler Header-Datei** (`TimeSyncNode.local.h`, nicht im Git), damit sie mit diesem Feature nicht
  veröffentlicht wird. Fehlt sie, bricht der Build ab.
- **3-h-Grenze mit Ausnahme:** Einzelne Ausreißer werden verworfen. Drei aufeinanderfolgende, untereinander konsistente
  (±60 s, verglichen mit dem ersten und dem vorherigen) werden übernommen. Sonst bliebe eine falsche erste Zeit bis zum
  Neustart bestehen.
- **Unter 30 s kein Nachstellen** (Nutzer, vorher 5 s): Weitergeleitete Pakete kommen mehrere Sekunden später an, und
  für 06/18 reicht minutengenau.
- **Gesendete 06/18-Slots werden einzeln gemerkt** (32 Stück, 16 Tage, im RAM), damit kein Uhrsprung eine Meldung
  wiederholt. Kein „höchster Slot“: Nach einer falschen Zeit in der Zukunft blieben sonst die echten Meldungen aus.
  Als gesendet zählt nur, was wirklich abgesetzt wurde.
- **Bei jeder Uhrkorrektur über 3 h wird das Slot-Gedächtnis geleert** (Nutzer), egal ob durch App oder Regel 6: lieber
  einmal eine doppelte Statusmeldung als bis zu 16 Tage stumme Termine. Erkannt über `millis()` in der Basisklasse statt
  in den Zeitquellen, damit keine Quelle vergessen wird. Bis 3 h bleibt es, sonst käme die Dopplung zurück.
- **`SinglePortModule` statt `ProtobufModule`**, weil Letzteres nicht lesbare Pakete für alle anderen Module stoppt.
- **Board vor dem Flashen per USB-Seriennummer bestimmen** (DEVLOG), weil Falle und Windboard am Port gleich aussehen.
- **Ergebnis (2026-12-02):** Weg A ist im Fallen- und im Wind-Build eingeschaltet (`CUSTOM_SENSOR_TIME_SYNC=2` im
  Fallen-Env, Wind erbt). Die App bleibt eine zusätzliche Zeitquelle.
