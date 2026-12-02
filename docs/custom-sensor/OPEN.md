# Offene Punkte und Ideen

## Wiederaufnahme (Stand 2026-12-02)
- **Windboard ist vorerst außer Betrieb.** Darauf ist noch `67c19b50a` (Weg A Schritt 2, 5-s-Grenze, ohne 2b–2d). **Vor der
  nächsten Inbetriebnahme den aktuellen Stand flashen** (Seriennummer `EF0620E908252CC0` prüfen, vorher fragen).

1. **Weg A (PLAN.md, letzter Abschnitt):** Schritt 2 ist bestanden (DEVLOG).
   Schritt 2b–2d (Slot-Gedächtnis, 30 s, Leeren bei Korrektur über 3 h) läuft auf der Falle, noch nicht auf dem Windboard. Schritt 3 (Falle) und 4 (Abschluss) sind erledigt (DEVLOG 2026-12-02). Offen: Windboard nachziehen (oben). Keine App, API oder CLI.
2. Wenn das Windboard wieder läuft: `d≈0` (Spitze auf Delle) und `d=ERR` testen (noch offen).
3. Ebenso HA für den Wind einrichten (`homeassistant-wind-example.yaml`) und testen.

## Uhrzeit
- Weg A ist fertig (DEVLOG 2026-12-02): Die Zeit kommt aus der Gateway-Telemetrie, die App ist nicht mehr nötig.
- Am Gerät noch nie gesehen: `CORRECT`, `OUTLIER`, `OVERRIDE`, `PHONE_RECENT`, Leeren des Slot-Gedächtnisses (nur PC-Tests).
  Bei Gelegenheit im Log darauf achten, besonders nach WLAN- oder NTP-Ausfall am Gateway.
- Nach einem Neustart gilt bis zum ersten Telemetrie-Paket (bis ca. 1 h, bei Verlust länger) der 6-h-Takt. Eine dabei
  verpasste 06/18-Meldung wird nicht nachgeholt, der 13-h-Lebenszeichen-Alarm in HA kann fälschlich auslösen.
- Telemetrie verrät die Zeitqualität nicht. Hat das Gateway eine falsche Zeit, ist die erste Übernahme falsch. Korrektur:
  Abweichung bis 3 h sofort, darüber nach 3 konsistenten Paketen in Folge (ca. 2–3 h).
- Slot-Gedächtnis: Nach einem Neustart oder einer Korrektur über 3 h ist es leer, dann ist eine doppelte Statusmeldung
  möglich. Mehrere kleine Korrekturen (je bis 3 h) leeren es nicht.
- Rückweg: `CUSTOM_SENSOR_TIME_SYNC` im Fallen-Env auf 0 (gilt auch für Wind), neu flashen.

## Batterie / USB
- **Test mit echtem Akku zurückgestellt (kein Akku verfügbar).** Alles läuft im USB-Betrieb. Der Akkuwert im Text
  ist dabei Rauschen und nicht aussagekräftig. In HA ist der Fallen-Knoten deshalb von der Akku-Regel
  ausgeschlossen (mit echtem Akku die Ausschluss-Bedingung entfernen).
- **Ohne Akku wird ein Akku gemeldet.** Nur am USB zeigt die Firmware `battery hardware detected`, `usbPower=0`
  und Zufallswerte (49–94 %, 3,71–4,11 V). Darum steht in der Meldung `Akku ..%` statt `USB`. Vermutlich misst
  der ADC am offenen VBAT-Teiler (P0.31) nur Rauschen, und USB wird auf dem Kit nicht sicher erkannt.
  Mit echtem Akku gegenprüfen, ggf. Ursache in `Power.cpp` ansehen (nur lesen). Eine Änderung am Akku-Text
  (abschalten/plausibilisieren) ist vorerst verworfen, siehe DECISIONS.md "Verworfene Ideen".
- Kanal-Sperre (öffentlicher Standardkanal) am Board noch nicht ausprobiert. Zurückgestellt: Der Standardkanal
  müsste dafür erst eingerichtet werden, bei den eigenen Geräten ist er nicht vorgesehen.

## HomeAssistant
- **Windsensor in HA einrichten** (offen): Beispiel `homeassistant-wind-example.yaml`, in HA noch nicht getestet.
- Erledigt: Die Fallen-Automatisierung ist umgestellt, ntfy liefert 🚨 bei `ZU (gefangen oder Kabelbruch)` und ✅ bei
  `Falle jetzt OFFEN`. Beispiel mit Platzhaltern: `homeassistant-example.yaml`.
- **Lebenszeichen-Alarm:** Beispiel erstellt (`homeassistant-heartbeat-example.yaml`, >13 h ohne `Falle `-Meldung,
  Zeitpunkt in `input_datetime`, Wiederholung frühestens nach 6 h, "wieder da"-Meldung). In der echten HA-Instanz
  eingerichtet (Helfer in `configuration.yaml`, Automationen in `automations.yaml`). **Getestet
  2026-11-25:** Alarm kam, Wiederholung nach 6 h kam, Rückmeldung mit der 06:00-Statusmeldung.
- **Mehrere Fallen (erst ab der zweiten Falle umbauen):** Unterscheidung über `from` (Knotennummer).
  - Fallen-Meldung: *eine* Automation mit Liste `traps: {<Knotennummer>: "<Name>"}` in `variables`,
    Bedingung `from in traps`, Name per `traps[from]` in den ntfy-Text.
  - Lebenszeichen: braucht pro Falle zwei eigene `input_datetime`-Helfer. Als HA-**Blueprint** schreiben
    und pro Falle eine Instanz anlegen (Eingaben: Knotennummer, Name, die zwei Helfer).
  - Mit zwei echten Knoten testen.

## Messaufbau
- **Logikanalyzer an D6 kann das Ergebnis verfälschen.** Der Pull-up hat nur 1 MOhm. Hat der Analyzer-Eingang
  einen Widerstand nach Masse (oft 100 kOhm–1 MOhm), liegt der Pin bei offenem Kontakt unter der HIGH-Schwelle
  und wird als LOW gelesen, also als `OFFEN` (scharf) statt `ZU (gefangen oder Kabelbruch)`. Ein Fang würde
  dann übersehen. Vor dem Messen prüfen, ob "Magnet weg" weiter als ZU erkannt wird.
  **Am Board bestätigt** (DEVLOG, Test Fix + 6/18): Mit angeschlossenem Analyzer wurde "Magnet weg" gar nicht
  erkannt. Abhilfe für Messungen: Analyzer mit hochohmigem Eingang (≥10 MOhm) oder Pull-up zum Messen
  vorübergehend kleiner wählen.

## Energie
- **Strommessung der Gesamtschaltung**, bevor Batterie und Gehäuse gewählt werden. Der Funk bleibt im Leerlauf auf
  Empfang (mehrere mA). Das dominiert, nicht der Reed-Kontakt (~3 µA).
- **Akkulaufzeit messen** und danach Energiesparen neu bewerten.
- **Rolle SENSOR + `is_power_saving` im Dauerbetrieb?** Auf dem nRF52 heißt "Deep Sleep" in v2.7.26
  `delay(sds_secs)` + `NVIC_SystemReset()` (main-nrf52.cpp:466). Folgen: kein Interrupt-Handling währenddessen,
  Uhrzeit nach dem Reset weg. So ist es für den Fallenmelder ungeeignet. Alternativen prüfen.
- **Beim Energiesparen den Empfang der Gateway-Telemetrie prüfen** (Weg A): Ein schlafendes Board verpasst sie, und nach
  dem Reset aus dem Deep Sleep ist die Uhrzeit weg.
- **Sprungerkennung nutzt `millis()`** (`StatusSlots::largeJump()`): Bei Schlafmodi prüfen, ob `millis()` weiterläuft,
  sonst Fehlauslösung nach dem Aufwachen (Slot-Gedächtnis wird geleert, doppelte Statusmeldung möglich).
- **CLIENT_MUTE** als Rolle prüfen: Fremde Pakete werden nicht weitergeleitet, das spart Sendezeit.

## Zustellsicherheit
- **`want_ack=true` umgesetzt und am Board bestätigt** (DEVLOG 2026-11-25, eine echte Wiederholung beobachtet).
  Log-Zeilen zum Nachsehen: `Generate implicit ack`, `Sending retransmission ... tries left=`, am Ende ohne Erfolg
  `Reliable send failed` (alles DEBUG).
- Echte Ende-zu-Ende-Bestätigung nur per Direktnachricht an den Zuhause-Knoten. Offen: Kommt eine
  Direktnachricht über MQTT bei HA an? Erst prüfen, falls nötig.

## Gerätekonfiguration
- **Zeitzone im Gerät falsch:** `config.device.tzdef` = `CET-1CEST,M3.4.0/2:00:00,M10.4.0/3:00:00` (aus dem Boot-Log).
  `M3.4.0` heißt 4. Sonntag, die EU-Regel ist aber der **letzte** Sonntag. Richtig wäre `CET-1CEST,M3.5.0,M10.5.0/3`.
  In Jahren mit fünf Sonntagen im März oder Oktober springt die Uhr sonst eine Woche zu früh um, z. B. 2026 und 2030.
  Unser Modul ist nicht betroffen (eigene Berlin-Rechnung), nur Anzeigen. → In der App korrigieren. Andere Knoten
  prüfen?
  **Laut Nutzer in der App korrigiert (2026-11-25).** Beim nächsten Boot-Log gegenprüfen.

## Windsensor
- **R2 auf dem Wio-SX1262-Board auslöten? (Entscheidung Nutzer, Schritt 6).** An D0 (EN des Step-ups) hängen
  R2 = 10 kΩ Pull-up nach 3V3 und Taster K1 nach GND. Folgen, wenn R2 bleibt:
  - Solange der Sensor aus ist (D0 LOW), fließen dauernd **~330 µA** durch R2 (~8 mAh/Tag).
  - Beim Boot/Reset ist D0 noch Eingang, R2 zieht EN hoch und der Step-up läuft kurz an.
  - Taster K1 drücken, während D0 HIGH ist (Messfenster), schließt den Ausgang gegen GND kurz.
  Vorschlag: R2 (0402) auslöten, 100 kΩ Pull-down an EN, ggf. 1 kΩ in Reihe zwischen D0 und EN.
- **Ruhestrom des RS485-Moduls** messen (es hängt dauernd an 3V3). Eine Power-LED ggf. auslöten.
- Step-up 3,7 → 5 V mit EN aussuchen und aufbauen (Schritt 6). Vorher klären, ob EN einen eigenen Pull-down hat.

## Funktionen später
- Zeitstempel "letztes Auslösen" (nicht in v1).
- Windsensor: in Arbeit, siehe WINDSENSOR.md und PLAN.md.
- Weidezaun (2 Schwellen über Fototransistoren), eigenes Board, gleiche Basisklasse.
