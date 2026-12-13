# ESP32 Audio Data Receiver

Ein kleiner Audio-Adapter auf Basis des ESP32, der analoge Kopfhörer und Lautsprecher kabellos macht. Musik kommt entweder über das Heim-WLAN direkt von Spotify oder per Bluetooth vom Smartphone.

Software-Engineering-Projekt im Bachelor Elektrotechnik (Semester 6).

> **Status:** in Entwicklung

---

## Funktionen

- **WLAN-Betrieb (Standard):** Nach dem Einschalten verbindet sich der Adapter mit dem Heim-WLAN und erscheint in der Spotify-App als Wiedergabegerät (Spotify Connect). Der ESP32 lädt die Audiodaten selbst; das Smartphone dient nur als Fernbedienung.
- **Bluetooth-Betrieb:** Der Adapter arbeitet als Bluetooth-Lautsprecher (A2DP). Zum Koppeln **Taste KEY1** drücken: WLAN geht für 60 s aus, die LED blinkt, und das Smartphone findet den Adapter. Verbindet es sich, hat Bluetooth Vorrang, bis die Verbindung getrennt wird. Danach verbindet sich der Adapter wieder mit dem WLAN.
- **Ohne WLAN nutzbar:** Findet der Adapter kein WLAN, wartet er im Leerlauf und versucht es alle 10 s erneut. Bluetooth ist in dieser Zeit auch ohne Taste sichtbar.

| Modus | Audioquelle | WLAN | Bluetooth sichtbar | LED |
|-------|-------------|------|--------------------|-----|
| WLAN-Betrieb | Spotify (Spotify Connect) | an | praktisch nein (siehe unten) | aus |
| Leerlauf (IDLE) | keine | Verbindungsversuch alle 10 s | ja | aus |
| Pairing (nach KEY1) | keine | aus, 60 s lang | ja | blinkt |
| Bluetooth-Betrieb | Smartphone (A2DP) | aus | nein, verbunden | aus |

> **Warum eine Taste?** WLAN und Bluetooth teilen sich beim ESP32 eine Funkeinheit. Solange das WLAN verbunden ist, findet ein Smartphone den Adapter nicht. Das hat der Test auf dem Board gezeigt (Details in [`docs/uml/uml.md`](docs/uml/uml.md), Abschnitt 3). Deshalb schaltet KEY1 das WLAN für die Kopplung kurz ab.

Details zu Use Cases, Zustandsautomat und Arbeitsteilung stehen in [`docs/uml/uml.md`](docs/uml/uml.md).

## Hardware

- AI-Thinker ESP32 Audio Kit (Modul ESP32-A1S, Codec ES8388)
- Kopfhörer oder Lautsprecher mit Verstärker am Audioausgang
- USB-Kabel zum Flashen und für die Stromversorgung

## Voraussetzungen

- [VS Code](https://code.visualstudio.com/) mit der Erweiterung [PlatformIO IDE](https://platformio.org/install/ide?install=vscode)
- Git
- Für den WLAN-Betrieb: ein Spotify-Premium-Konto (Spotify Connect funktioniert nur mit Premium)

## Schnellstart

```bash
git clone https://github.com/bela-mnnng/ESP32_Audio_Data_Receiver.git
cd ESP32_Audio_Data_Receiver
```

1. Den Ordner in VS Code öffnen. PlatformIO erkennt das Projekt an der `platformio.ini`.
2. WLAN-Zugangsdaten werden nach dem Flashen im seriellen Monitor eingegeben (siehe Schritt 4): `wifi <Name>`, Enter, dann `pass <Passwort>`, Enter. Sie werden im Flash gespeichert und bleiben nach einem Neustart erhalten. `help` zeigt alle Befehle.
3. Das Audio Kit per USB anschließen.
4. Bauen, flashen und seriellen Monitor öffnen:

```bash
pio run                      # bauen
pio run --target upload      # flashen
pio device monitor           # serielle Ausgabe (115200 Baud)
```

In VS Code geht das auch über die PlatformIO-Leiste unten: Häkchen = Build, Pfeil = Upload, Stecker = Monitor.

## Bedienung

| Was | Wie |
|-----|-----|
| Smartphone per Bluetooth verbinden | **KEY1** drücken, LED blinkt, innerhalb von 60 s am Smartphone „Bluetooth Audio Adapter“ wählen. Nochmal drücken verlängert die Zeit. |
| Bluetooth beenden | Am Smartphone trennen. Der Adapter verbindet sich danach wieder mit dem WLAN. |
| WLAN einrichten | Im seriellen Monitor `wifi <Name>`, dann `pass <Passwort>` (siehe Schnellstart). |

### Befehle im seriellen Monitor

Mit Enter abschicken. Meldungen des Adapters überschreiben eine angefangene Eingabe nicht, sie wird darunter neu angezeigt.

| Befehl | Wirkung |
|--------|---------|
| `help` | alle Befehle anzeigen |
| `status` | Zustand von Zustandsautomat, WLAN und Bluetooth, freier Speicher |
| `wifi <Name>` / `pass <Passwort>` | WLAN-Zugangsdaten setzen; werden im Flash gespeichert |
| `wlan aus` / `wlan an` | WLAN von Hand trennen (Adapter bleibt in IDLE, keine neuen Versuche) bzw. wieder verbinden |
| `wlan sparen max` / `min` | Stromsparmodus des WLAN (Test für die Funk-Aufteilung mit Bluetooth) |
| `bt pairing` | wie Taste KEY1 |
| `bt trennen` | verbundenes Smartphone trennen |
| `bt sichtbar` | Bluetooth wieder sichtbar machen (Fehlersuche) |
| `evt <name>` | Ereignis von Hand auslösen, z. B. `evt wifi_lost` |
| `restart` | Neustart |

## Projektstruktur

```
ESP32_Audio_Data_Receiver/
├── docs/               Anforderungen und UML
├── include/            (leer)
├── lib/                eine Bibliothek pro Komponente
│   ├── config/         Pins (board_pins.h) und gemeinsame Ereignisse (app_events.h)
│   ├── audio_output/   I2S und Codec, Lautstärke
│   ├── bt_sink/        Bluetooth-A2DP-Empfänger
│   ├── bt_pairing/     Taste KEY1 und Pairing-LED
│   ├── mode_fsm/       Zustandsautomat in reinem C: entscheidet, was wann gestartet wird (am PC testbar)
│   ├── mode_controller/ Ereignis-Queue zwischen den Tasks und dem Zustandsautomaten
│   ├── serial_console/ Befehle und Meldungen im seriellen Monitor
│   ├── wifi_manager/   WLAN verbinden, Timeout, Zugangsdaten im Flash
│   └── spotify_connect/ Spotify-Connect-Empfänger
├── src/main.cpp        setup() und loop(): trägt in einer Tabelle ein, welche Funktion der Zustandsautomat für welche Aufgabe aufruft
├── test/               Unit-Tests (Unity)
└── platformio.ini
```

Jede Komponente in `lib/` hat einen öffentlichen Header in `include/` und ihren Code in `src/`. Andere Komponenten binden nur den Header ein.

## Tests

```bash
pio test -e native
```

Die Unit-Tests laufen am PC und prüfen die Logik ohne Hardware, vor allem den Zustandsautomaten. Unter Windows braucht `native` einen installierten GCC-Compiler (z. B. über MSYS2); in GitHub Actions laufen die Tests automatisch.

## Zusammenarbeit

- Für jede Aufgabe ein GitHub-Issue.
- Gearbeitet wird auf Branches `feature/<komponente>-<thema>`, gemergt nur per Pull Request mit Review durch die andere Person.
- Zuständigkeiten pro Ordner stehen in `.github/CODEOWNERS`.
- Änderungen an Headern der anderen Person nur nach Absprache im Issue.

## Team

| Name | Schwerpunkt |
|------|-------------|
|bela-mnnng | Audioausgabe, Bluetooth, Zustandsautomat |
| timaxion | WLAN, Spotify Connect |

## Verwendete Bibliotheken

- [ESP32-A2DP](https://github.com/pschatzmann/ESP32-A2DP) – Bluetooth-A2DP-Sink
- [arduino-audio-tools](https://github.com/pschatzmann/arduino-audio-tools) und [arduino-audio-driver](https://github.com/pschatzmann/arduino-audio-driver) – Audioausgabe und Codec-Treiber
- [cspot](https://github.com/feelfreelinux/cspot) – Spotify Connect (Einbindung wird im Machbarkeitstest geprüft)
