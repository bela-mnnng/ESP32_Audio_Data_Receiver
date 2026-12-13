# ESP32 Audio Adapter – UML-Beschreibung

Software-Engineering-Projekt, Elektrotechnik B.Sc., Semester 6
Hardware: AI-Thinker ESP32 Audio Kit (ESP32-A1S, Codec ES8388) · Framework: PlatformIO

---

## 1. Projektbeschreibung

Der Adapter macht analoge Kopfhörer und Lautsprecher (mit Verstärker) kabellos. Musik kommt auf zwei Wegen:

- **WLAN (Standard):** Der Adapter verbindet sich nach dem Einschalten mit dem Heim-WLAN und erscheint in der Spotify-App als Wiedergabegerät (Spotify Connect). Wählt die Nutzerin ihn dort aus, lädt der ESP32 die Audiodaten selbst aus dem Internet und gibt sie über den Codec aus. Das Smartphone ist dabei nur Fernbedienung.
- **Bluetooth:** Drückt die Nutzerin die Taste KEY1, schaltet der Adapter das WLAN für 60 s ab und ist als Bluetooth-Lautsprecher sichtbar; die LED blinkt. Verbindet sich ein Smartphone, hat Bluetooth Vorrang: Die WLAN-Wiedergabe endet, und der Adapter spielt nur noch das Audio vom Smartphone. Nach dem Trennen verbindet er sich wieder mit dem WLAN.

Die Nutzerin entscheidet also selbst, welchen Weg sie nimmt: Adapter in der Spotify-App auswählen (WLAN) oder KEY1 drücken und das Smartphone per Bluetooth verbinden. Warum es die Taste braucht, steht in Abschnitt 3 unter „Machbarkeit“.

### User Story

> **Als** Musikhörerin **möchte ich** meine vorhandenen Kopfhörer oder Lautsprecher an einen kleinen Adapter anschließen und darauf Musik entweder über mein Heim-WLAN mit Spotify oder direkt per Bluetooth von meinem Smartphone abspielen, **damit** ich meine Audiogeräte kabellos nutzen kann, ohne neue Geräte zu kaufen.

| ID | Teil-Story | Akzeptanzkriterien |
|----|------------|--------------------|
| US-1 | Als Nutzerin möchte ich den Adapter in der Spotify-App als Gerät auswählen, wenn ich im selben WLAN bin, damit die Musik direkt aus dem Internet kommt und mein Handy nicht zuspielen muss. | Nach dem Einschalten verbindet sich der Adapter ohne Zutun mit dem Heim-WLAN. Er erscheint in der Spotify-App als „ESP32 Audio Adapter“. Play, Pause, Skip und Lautstärke aus der App wirken auf den Adapter. |
| US-2 | Als Nutzerin möchte ich mein Smartphone jederzeit per Bluetooth verbinden können, auch wenn der Adapter gerade im WLAN läuft, damit ich auch ohne Spotify Musik hören kann. | Nach einem Druck auf KEY1 ist der Adapter 60 s lang per Bluetooth sichtbar, auch wenn er vorher im WLAN lief; die LED blinkt in dieser Zeit. Erneutes Drücken verlängert die Zeit. Beim Verbinden endet die WLAN-Wiedergabe und das Audio kommt vom Smartphone. Verbindet sich kein Smartphone, kehrt der Adapter ins WLAN zurück. Nach dem Trennen verbindet er sich wieder mit dem WLAN. |
| US-3 | Als Nutzerin möchte ich, dass der Adapter auch ohne WLAN nutzbar bleibt, damit ein Router-Ausfall mich nicht stört. | Ohne WLAN wartet der Adapter in IDLE, Bluetooth ist ohne Taste sichtbar, und er versucht es alle 10 s erneut mit dem WLAN. |

**Rahmenbedingungen:** Spotify Connect auf dem ESP32 funktioniert nur mit Spotify Premium. Die Spotify-Web-API liefert selbst keine Audiodaten; dafür ist Spotify Connect nötig (siehe Abschnitt 3, Machbarkeit).

---

## 2. Use-Case-Diagramm

```mermaid
flowchart LR
    U["«Akteur»<br/>Nutzerin"]
    SP["«System»<br/>Spotify (Cloud)"]
    HP["«Gerät»<br/>Smartphone<br/>(Bluetooth)"]

    subgraph SYS["ESP32 Audio Adapter"]
        direction TB
        UC1(["Heim-WLAN einrichten"])
        UC2(["Musik über WLAN abspielen<br/>(Spotify Connect)"])
        UC3(["Musik über Bluetooth abspielen"])
        UC4(["Wiedergabe und<br/>Lautstärke steuern"])
        UC5(["Audiodaten von<br/>Spotify laden"])
        UC6(["Audio über Kopfhörer /<br/>Lautsprecher ausgeben"])
        UC7(["WLAN-Betrieb<br/>unterbrechen"])
    end

    U --- UC1
    U --- UC2
    U --- UC3
    U --- UC4

    UC2 -.->|«include»| UC5
    UC2 -.->|«include»| UC6
    UC3 -.->|«include»| UC6
    UC3 -.->|«include»| UC7

    UC5 --- SP
    UC3 --- HP

    classDef wlan fill:#dde8f5,stroke:#2c5f9e,color:#1c2630
    classDef bt fill:#fbe9dc,stroke:#c76b2e,color:#1c2630
    classDef shared fill:#d9f0ef,stroke:#0f8b8d,color:#1c2630
    classDef actor fill:#e4e8e7,stroke:#5b6b74,color:#1c2630
    class UC1,UC2,UC5 wlan
    class UC3,UC7 bt
    class UC4,UC6 shared
    class U,SP,HP actor
```

| Use Case | Beschreibung | Story |
|----------|--------------|-------|
| Heim-WLAN einrichten | Zugangsdaten einmalig hinterlegen; danach verbindet sich der Adapter beim Einschalten selbst. | US-1, US-3 |
| Musik über WLAN abspielen | Nutzerin wählt den Adapter in der Spotify-App. Der Adapter lädt die Audiodaten selbst (enthält „Audiodaten von Spotify laden“ und „Audio ausgeben“). | US-1 |
| Musik über Bluetooth abspielen | Nutzerin drückt KEY1, Smartphone verbindet sich per A2DP. Hat Vorrang und unterbricht den WLAN-Betrieb (enthält „WLAN-Betrieb unterbrechen“ und „Audio ausgeben“). | US-2 |
| Wiedergabe und Lautstärke steuern | Im WLAN-Betrieb über die Spotify-App, im Bluetooth-Betrieb über das Smartphone. | US-1, US-2 |

Farben: blau = WLAN-Zweig (Person B), orange = Bluetooth-Zweig (Person A), türkis = gemeinsam.

---

## 3. Betriebsmodi und Zustandsautomat (FSM)

### Betriebsmodi

| Modus | Audioquelle | WLAN | Bluetooth sichtbar | LED |
|-------|-------------|------|--------------------|-----|
| WLAN-Betrieb (Standard) | Spotify über WLAN (Spotify Connect) | an | praktisch nein (Funk belegt) | aus |
| IDLE | keine | Verbindungsversuch alle 10 s | ja | aus |
| Pairing | keine | aus (60 s) | ja | blinkt |
| Bluetooth-Betrieb | Smartphone per A2DP | aus | nein (verbunden) | aus |

### Zustandsautomat

```mermaid
stateDiagram-v2
    [*] --> BOOT
    BOOT --> ERROR : audio_init fehlgeschlagen
    ERROR --> BOOT : nach 5 s / Neustart
    BOOT --> WLAN_BETRIEB : Init ok / BT an, WLAN an

    state WLAN_BETRIEB {
        [*] --> WLAN_VERBINDEN
        WLAN_VERBINDEN --> WLAN_BEREIT : IP erhalten
        WLAN_VERBINDEN --> IDLE : Timeout 15 s
        IDLE --> WLAN_VERBINDEN : Retry-Timer 10 s
        WLAN_BEREIT --> WLAN_STREAMING : in Spotify-App gewählt
        WLAN_STREAMING --> WLAN_BEREIT : anderes Gerät gewählt
        WLAN_BEREIT --> WLAN_VERBINDEN : WLAN verloren
        WLAN_STREAMING --> WLAN_VERBINDEN : WLAN verloren
    }

    WLAN_BETRIEB --> BT_PAIRING : KEY1 / WLAN aus, LED blinkt
    BT_PAIRING --> BT_PAIRING : KEY1 / Zeit neu starten
    BT_PAIRING --> WLAN_BETRIEB : nach 60 s ohne Verbindung / WLAN an
    BT_PAIRING --> BT_STREAMING : BT-Gerät verbunden
    WLAN_BETRIEB --> BT_STREAMING : BT-Gerät verbunden / WLAN aus
    BT_STREAMING --> WLAN_BETRIEB : BT getrennt / WLAN an
```

| Zustand | Was passiert |
|---------|--------------|
| BOOT | Codec, Bluetooth, WLAN und Taste initialisieren (`mode_fsm_init()`). |
| ERROR | Fehler loggen, nach 5 s Neustart. |
| WLAN_BETRIEB | Zusammengesetzter Zustand: der WLAN-Zweig. Bluetooth nimmt Verbindungen an, ist aber bei aktivem WLAN für Smartphones praktisch nicht auffindbar. |
| WLAN_VERBINDEN | Mit dem Heim-WLAN verbinden (max. 15 s). |
| WLAN_BEREIT | Im WLAN, in der Spotify-App als Gerät sichtbar, keine Wiedergabe. |
| WLAN_STREAMING | Audiodaten von Spotify laden und über den Codec ausgeben. |
| IDLE | Kein WLAN. Wartet, Retry-Timer läuft. Bluetooth ist sichtbar. |
| BT_PAIRING | WLAN aus, Bluetooth sichtbar, LED blinkt (250 ms an, 250 ms aus). Wartet höchstens 60 s auf ein Smartphone. |
| BT_STREAMING | WLAN aus, Audio vom Smartphone über den Codec ausgeben. |

Der Übergang vom Rand von `WLAN_BETRIEB` gilt für alle inneren Zustände: KEY1 und eine Bluetooth-Verbindung haben immer Vorrang, auch während WLAN-Wiedergabe. Den direkten Weg `WLAN_BETRIEB → BT_STREAMING` nutzt in der Praxis nur IDLE, weil das Smartphone den Adapter bei aktivem WLAN nicht findet. Nach dem Trennen und nach Ablauf der Pairing-Zeit beginnt der Ablauf wieder bei `WLAN_VERBINDEN`. Zum Testen gibt es im seriellen Monitor zusätzlich `wlan aus` / `wlan an` (WLAN von Hand sperren, siehe README).

### Machbarkeit und Rückfallebene

- **WLAN und Bluetooth gleichzeitig:** Der ESP32 kann beides parallel betreiben. Gestreamt wird aber nie über beide gleichzeitig, weil WLAN beim Bluetooth-Verbinden abgeschaltet wird.
- **Spotify-Audio über WLAN (größtes Risiko):** Dafür muss der ESP32 ein Spotify-Connect-Gerät sein. Die Bibliothek dafür ist [cspot](https://github.com/feelfreelinux/cspot). Sie ist für ESP-IDF gebaut, ihr nutzt Arduino. Mögliche Wege: in PlatformIO `framework = arduino, espidf` (Arduino als ESP-IDF-Komponente) oder das Projekt auf ESP-IDF umstellen. cspot braucht praktisch PSRAM, den das ESP32-A1S-Modul hat; er muss aktiviert werden.
- **Machbarkeitstest zuerst (ca. 2 h, gemeinsam):** cspot auf dem Board zum Laufen bringen, einen Song abspielen, dann zusätzlich den Bluetooth-Sink sichtbar starten und 10 Minuten ohne Neustart oder Aussetzer laufen lassen. Freien Speicher mit `ESP.getFreeHeap()` beobachten.
- **Ergebnis Bluetooth neben WLAN (Test auf dem Board, Dezember 2026):** Bluetooth läuft neben WLAN, aber solange das WLAN verbunden ist, findet ein Smartphone den Adapter nicht (getestet mit iPhone, im Heimnetz und am iPhone-Hotspot). Der ESP32 hat nur eine 2,4-GHz-Funkeinheit; WLAN und Bluetooth wechseln sich ab, und die kurzen Fenster, in denen Bluetooth auf Suchanfragen lauscht, gehen bei aktivem WLAN verloren. Der Stromsparmodus `WIFI_PS_MAX_MODEM` hat nicht geholfen, und die eingesetzten Bibliotheken bieten keine weitere Einstellung dafür. Mit WLAN aus klappt die Kopplung sofort.
- **Umgesetzte Lösung:** die vorgesehene Rückfallebene „Umschalten per Taster“, als Kopplungstaste: KEY1 schaltet das WLAN für 60 s ab (Zustand `BT_PAIRING`), danach kehrt der Adapter von selbst ins WLAN zurück. So kann er nicht dauerhaft im falschen Modus hängen bleiben.
- **Wenn cspot nicht läuft:** WLAN-Audio als Internetradio mit der Bibliothek arduino-audio-tools. Das bleibt im Arduino-Framework; Spotify gibt es dann nur über Bluetooth.

---

## 4. Arbeitsteilung

| Paket | Inhalt | Owner | Std. |
|-------|--------|-------|-----:|
| Requirements und UML | dieses Dokument, GitHub-Issues | Gemeinsam | 3 |
| Architektur und Repo | Ordnerstruktur, `platformio.ini`, CI | Gemeinsam | 4 |
| Machbarkeitstest | cspot und Bluetooth gleichzeitig auf dem Board | Gemeinsam | 2 |
| Audioausgabe | `audio_output`: I2S, ES8388, Lautstärke | Person A | 4 |
| Bluetooth | `bt_sink`: A2DP-Sink, Verbindungs-Callback | Person A | 5 |
| Zustandsautomat | `mode_fsm`, `mode_controller`: FSM aus Abschnitt 3 | Person A | 3 |
| WLAN | `wifi_manager`: verbinden, Timeout, Retry, abschalten | Person B | 3 |
| Spotify Connect | `spotify_connect`: cspot einbinden, Audio an `audio_output` | Person B | 9 |
| Tests und Reviews | Unit-Tests für die FSM, Testprotokoll, Pull-Request-Reviews | Gemeinsam | 4 |
| Doku und Abschluss | README, Präsentation | Gemeinsam | 3 |
| **Summe** | | | **40** |

Je Person ca. 20 h: Person A 12 h eigene Pakete, Person B 12 h, plus je 8 h gemeinsame Pakete.

**Schnittstelle zwischen A und B:** Beide Zweige geben Audio über `audio_output_write()` aus und melden Ereignisse (verbunden, getrennt, Wiedergabe gestartet) per Callback an den `mode_controller`. Diese Header legt ihr zuerst gemeinsam fest, danach arbeitet jede Person in ihren eigenen Ordnern unter `lib/`.
