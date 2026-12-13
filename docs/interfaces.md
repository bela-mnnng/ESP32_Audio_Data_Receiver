# Schnittstelle zwischen Bluetooth-Zweig (Person A) und WLAN-Zweig (Person B)

Dieses Dokument legt fest, wie die beiden Zweige miteinander reden. Solange sich beide an diese Regeln halten, kann jede Person ihren Teil unabhängig bauen und testen. Änderungen an diesem Vertrag nur per gemeinsamem Pull Request.

Zustände und Use Cases: [`uml/uml.md`](uml/uml.md)

---

## 1. Überblick

Es gibt genau **drei Berührungspunkte**:

| # | Verbindung | Richtung | Header |
|---|------------|----------|--------|
| 1 | **Audio:** WLAN-Zweig gibt Spotify-Audio über die Audioausgabe von A aus | B → A | `audio_output.h` |
| 2 | **Steuerung:** Der Zustandsautomat von A schaltet WLAN und Spotify Connect ein und aus | A → B | `wifi_manager.h`, `spotify_connect.h` |
| 3 | **Ereignisse:** Der WLAN-Zweig meldet, was passiert ist | B → A | `app_events.h` (Callback) |

```mermaid
flowchart LR
    subgraph A["Person A"]
        BT[bt_sink]
        MC["mode_controller + mode_fsm"]
        AO[audio_output]
    end
    subgraph B["Person B"]
        WM[wifi_manager]
        SC[spotify_connect]
    end

    MC -->|"② start() / stop()"| WM
    MC -->|"② start() / stop()"| SC
    WM -.->|"③ Ereignis per Callback"| MC
    SC -.->|"③ Ereignis per Callback"| MC
    SC -->|"① audio_output_write()"| AO
    BT -->|audio_output_write()| AO
    BT -.->|Ereignis per Callback| MC
```

**Wichtig:** Die Komponenten von Person B binden `mode_controller.h` nicht ein. Sie bekommen in `init()` eine Callback-Funktion übergeben und melden darüber. `main.cpp` verbindet beides. So gibt es keine gegenseitige Abhängigkeit.

---

## 2. Die Header

| Header | Ort | Owner | Inhalt |
|--------|-----|-------|--------|
| `app_events.h` | `lib/config/` | gemeinsam | alle Ereignisse, Callback-Typ `app_event_cb_t` |
| `audio_output.h` | `lib/audio_output/include/` | A | PCM ausgeben, Abtastrate, Lautstärke |
| `wifi_manager.h` | `lib/wifi_manager/include/` | B | WLAN starten, stoppen, Status |
| `spotify_connect.h` | `lib/spotify_connect/include/` | B | Spotify Connect starten, stoppen, Status |
| `mode_controller.h` | `lib/mode_controller/include/` | A | Ereignis-Queue: `post()`, `update()` |
| `mode_fsm.h` | `lib/mode_fsm/include/` | A | Zustandsautomat (reines C): Zustände, Funktionstabelle `mode_fsm_ops_t` |
| `bt_pairing.h` | `lib/bt_pairing/include/` | A | Taste KEY1, Pairing-LED |
| `board_pins.h` | `lib/config/` | gemeinsam | Pins von Taste und LED |

Die genaue Bedeutung jeder Funktion steht als Kommentar im Header.

---

## 3. Regeln

### Audio (①)

- **Format:** 16 Bit signed, little endian, Stereo verschachtelt (L, R, L, R …). Abtastrate 44 100 oder 48 000 Hz.
- Jede Quelle ruft `audio_output_set_sample_rate()` auf, bevor sie die ersten Daten schreibt.
- `audio_output_write()` darf aus dem Audio-Task der Quelle aufgerufen werden und blockiert höchstens ca. 50 ms.
- **Es schreibt immer nur eine Quelle.** Der Zustandsautomat stoppt die alte Quelle, bevor die neue Daten ausgeben darf. `bt_sink` verwirft Audiodaten, bis der Zustandsautomat ihn mit `bt_sink_set_output_enabled(true)` freigibt.
- **Lautstärke** immer in Prozent (0–100) über `audio_output_set_volume()`. Spotify (0–65535) und Bluetooth (0–127) rechnen vorher selbst um.

### Steuerung (②)

- `start()` kehrt sofort zurück; das Ergebnis kommt später als Ereignis.
- `stop()` kehrt erst zurück, wenn die Komponente wirklich still ist:
  - `wifi_manager_stop()`: Funk aus, höchstens 500 ms.
  - `spotify_connect_stop()`: garantiert keine weiteren `audio_output_write()`-Aufrufe, höchstens 1 s.
- Nach `stop()` meldet die Komponente keine Ereignisse mehr bis zum nächsten `start()`.
- `start()` und `stop()` ruft nur der Zustandsautomat `mode_fsm` auf (über `mode_controller_update()`), und zwar aus `loop()`. Welche Funktion er wofür aufruft, trägt `main.cpp` in die Tabelle `mode_fsm_ops_t` ein.
- `stop()` darf auch aufgerufen werden, wenn die Komponente schon aus ist (z. B. `wifi_manager_stop()` nach `wlan aus`), und tut dann nichts.
- `wifi_manager` verbindet sich nach einem Verlust **nicht** selbst neu; das entscheidet der Zustandsautomat.
- `wifi_manager` liest die Zugangsdaten aus dem Flash (`Preferences`, Namensraum `wifi`). Gesetzt werden sie über `wifi_manager_set_credentials()`, im Moment aus der `serial_console`, später aus dem Captive Portal. Ohne Zugangsdaten meldet `start()` sofort `EVT_WIFI_CONNECT_FAILED`.

### Ereignisse (③)

- Der Callback darf aus jedem Task aufgerufen werden und blockiert nicht.
- Im Callback nur das Ereignis melden, keine weitere Arbeit.
- Pause in der Spotify-App erzeugt kein Ereignis. `EVT_SPOTIFY_PLAYBACK_STARTED` heißt „Adapter ist aktives Gerät und spielt“, `EVT_SPOTIFY_PLAYBACK_STOPPED` heißt „anderes Gerät gewählt oder Sitzung beendet“.
- Ereignisse, die im aktuellen Zustand keinen Sinn ergeben (z. B. ein verspätetes WLAN-Ereignis nach `stop()`), ignoriert der Zustandsautomat.

### Zeiten

| Wert | Wo festgelegt | Zuständig |
|------|---------------|-----------|
| WLAN-Verbindungs-Timeout 15 s | `WIFI_CONNECT_TIMEOUT_MS` in `wifi_manager.h` | B |
| Neuer WLAN-Versuch nach 10 s in IDLE | `MODE_FSM_WIFI_RETRY_MS` in `mode_fsm.h` | A |
| WLAN aus für die Kopplung: 60 s nach KEY1 | `MODE_FSM_BT_PAIRING_MS` in `mode_fsm.h` | A |
| LED-Blinktakt 250 ms | `MODE_FSM_LED_BLINK_MS` in `mode_fsm.h` | A |
| Neustart 5 s nach ERROR | `MODE_FSM_ERROR_RESTART_MS` in `mode_fsm.h` | A |

---

## 4. Zustandsübergänge im Detail

Was der Zustandsautomat (`mode_fsm`) bei welchem Ereignis aufruft. Das ist die Vorlage für die Implementierung und für die Unit-Tests von `mode_fsm`.

| Zustand | Ereignis | Aufrufe | Neuer Zustand |
|---------|----------|---------|---------------|
| BOOT | Init erfolgreich | alle `*_init()`, Bluetooth-Ausgabe sperren, `bt_sink_start()`, `wifi_manager_start()` | WLAN_VERBINDEN |
| BOOT | `audio_output_init()` schlägt fehl | – (nach 5 s Neustart) | ERROR |
| WLAN_VERBINDEN | `EVT_WIFI_CONNECTED` | `spotify_connect_start()` | WLAN_BEREIT |
| WLAN_VERBINDEN | `EVT_WIFI_CONNECT_FAILED` oder `EVT_WIFI_LOST` | Retry-Timer 10 s starten | IDLE |
| IDLE | `EVT_RETRY_TIMER` | `wifi_manager_start()` | WLAN_VERBINDEN |
| WLAN_BEREIT | `EVT_SPOTIFY_PLAYBACK_STARTED` | – | WLAN_STREAMING |
| WLAN_STREAMING | `EVT_SPOTIFY_PLAYBACK_STOPPED` | `audio_output_stop()` | WLAN_BEREIT |
| WLAN_BEREIT, WLAN_STREAMING | `EVT_WIFI_LOST` | `spotify_connect_stop()`, `audio_output_stop()`, `wifi_manager_start()` | WLAN_VERBINDEN |
| WLAN_VERBINDEN, WLAN_BEREIT, WLAN_STREAMING, IDLE | `EVT_BT_PAIRING` (KEY1) | Retry-Timer stoppen, `spotify_connect_stop()`¹, `audio_output_stop()`, `wifi_manager_stop()`, Pairing-Zeit starten | BT_PAIRING |
| BT_PAIRING | `EVT_BT_PAIRING` | Pairing-Zeit neu starten | BT_PAIRING |
| BT_PAIRING | Pairing-Zeit (60 s) abgelaufen | `wifi_manager_start()` (nach `wlan aus`: nichts) | WLAN_VERBINDEN (nach `wlan aus`: IDLE) |
| WLAN_VERBINDEN, WLAN_BEREIT, WLAN_STREAMING, IDLE, BT_PAIRING | `EVT_BT_CONNECTED` | Retry-Timer stoppen, `spotify_connect_stop()`¹, `audio_output_stop()`, `wifi_manager_stop()`, Bluetooth-Ausgabe freigeben | BT_STREAMING |
| BT_STREAMING | `EVT_BT_DISCONNECTED` | Bluetooth-Ausgabe sperren, `audio_output_stop()`, `wifi_manager_start()` (nach `wlan aus`: nichts) | WLAN_VERBINDEN (nach `wlan aus`: IDLE) |
| WLAN_VERBINDEN, WLAN_BEREIT, WLAN_STREAMING, IDLE | `EVT_WIFI_DISABLE` (`wlan aus`) | wie bei `EVT_BT_PAIRING`, aber ohne Pairing-Zeit; keine neuen WLAN-Versuche | IDLE |
| IDLE | `EVT_WIFI_ENABLE` (`wlan an`) | `wifi_manager_start()` | WLAN_VERBINDEN |
| alle | alle anderen | ignorieren | unverändert |

¹ nur, wenn Spotify läuft (WLAN_BEREIT, WLAN_STREAMING).

Die LED blinkt in BT_PAIRING und ist sonst aus; das prüft `mode_fsm_tick()` bei jedem Durchlauf von `loop()`. `EVT_WIFI_DISABLE`/`EVT_WIFI_ENABLE` kommen nur aus der `serial_console` und sind zum Testen gedacht.

### Beispiel: Bluetooth übernimmt während Spotify läuft

```mermaid
sequenceDiagram
    actor U as Nutzerin
    participant BP as bt_pairing (A)
    participant HP as Smartphone
    participant BT as bt_sink (A)
    participant MC as mode_fsm (A)
    participant SC as spotify_connect (B)
    participant WM as wifi_manager (B)
    participant AO as audio_output (A)

    Note over MC: WLAN_STREAMING
    SC->>AO: audio_output_write() (laufend)
    U->>BP: KEY1 drücken
    BP-)MC: EVT_BT_PAIRING
    MC->>SC: spotify_connect_stop()
    SC-->>MC: zurück, keine Writes mehr
    MC->>AO: audio_output_stop()
    MC->>WM: wifi_manager_stop()
    Note over MC: BT_PAIRING (LED blinkt, max. 60 s)
    HP->>BT: verbinden (A2DP)
    BT-)MC: EVT_BT_CONNECTED
    MC->>BT: Ausgabe freigeben
    Note over MC: BT_STREAMING
    BT->>AO: audio_output_set_sample_rate(), audio_output_write()
```

---

## 5. Unabhängig entwickeln

| Person | Braucht von der anderen | Bis es fertig ist |
|--------|-------------------------|-------------------|
| B testet Spotify Connect | `audio_output` | A liefert `audio_output` als **ersten Meilenstein**. Bis dahin eine Test-Version, die nur die geschriebenen Bytes zählt und auf der seriellen Konsole ausgibt. |
| A testet den Zustandsautomaten | Ereignisse von `wifi_manager` und `spotify_connect` | Unit-Tests am PC mit erfundenen Ereignissen; auf dem Board Ereignisse per serieller Eingabe auslösen. |
| beide | `main.cpp` | einmal gemeinsam anlegen (siehe unten), danach kaum ändern |

### Verdrahtung in `main.cpp`

`main.cpp` trägt in die Tabelle `mode_fsm_ops_t` ein, welche Funktion der Zustandsautomat für welche Aufgabe aufruft. Was wann passiert, entscheidet `mode_fsm.c`. Gekürzt:

```cpp
static const mode_fsm_ops_t s_fsm_ops = {
    .audio_init    = audio_output_init,             // A
    .bt_init       = bt_sink_init,                  // A
    .wifi_init     = wifi_manager_init,             // B
    .spotify_init  = spotify_connect_init,          // B
    .pairing_init  = bt_pairing_init,               // A, Taste KEY1
    .wifi_start    = wifi_manager_start,
    .wifi_stop     = wifi_manager_stop,
    // ... weitere start()/stop()-Funktionen ...
    .post          = mode_controller_post,          // alle Ereignisse laufen über die Queue
};

void setup() {
    Serial.begin(115200);
    serial_console_init();
    mode_controller_init();                 // Queue zuerst
    mode_fsm_init(&s_fsm_ops, millis());    // initialisiert und startet alle Komponenten
}

void loop() {
    serial_console_update();
    bt_pairing_update();
    mode_controller_update();
    delay(5);
}
```

Im Unit-Test trägt man stattdessen Testfunktionen ein, die nur mitzählen, welche Aufrufe kamen.
