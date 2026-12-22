#include <Arduino.h>
#include <stdarg.h>
#include "serial_console.h"
#include "wifi_manager.h"
#include "mode_controller.h"
#include "mode_fsm.h"
#include "bt_sink.h"
#include "spotify_provisioning.h"  // Empfang der Spotify-Zugangsdaten
#include "spotify_metadata_service.h"

#define LINE_MAX_LEN 100

static SemaphoreHandle_t s_lock = nullptr;   // eine Ausgabe gleichzeitig (mehrere Tasks loggen)

static char   s_line[LINE_MAX_LEN + 1];      // angefangene Eingabe
static size_t s_line_len = 0;
static char   s_pending_ssid[WIFI_SSID_MAX_LEN + 1] = "";   // aus "wifi", wartet auf "pass"

static void print_help(void) {
    console_printf("Befehle:\n");
    console_printf("  wifi <Name>      WLAN-Name merken\n");
    console_printf("  pass <Passwort>  Passwort setzen und speichern (leer = offenes WLAN)\n");
    console_printf("  status           Zustand von FSM, WLAN und Bluetooth anzeigen\n");
    console_printf("  wlan aus         WLAN trennen, keine neuen Versuche (-> IDLE)\n");
    console_printf("  wlan an          WLAN wieder verbinden\n");
    console_printf("  wlan sparen max  WLAN schlaeft laenger, mehr Funkzeit fuer Bluetooth\n");
    console_printf("  wlan sparen min  Standard\n");
    console_printf("  bt pairing       wie Taster KEY1: WLAN %u s aus, Handy kann koppeln\n",
                   (unsigned)(MODE_FSM_BT_PAIRING_MS / 1000));
    console_printf("  bt trennen       verbundenes Smartphone trennen\n");
    console_printf("  bt sichtbar      Bluetooth wieder sichtbar machen\n");
    console_printf("  evt <name>       Ereignis ausloesen, z. B. evt bt_connected\n");
    console_printf("  restart          Neustart\n");
    console_printf("  spotify status     Spotify-Status und Songdaten anzeigen\n");
    console_printf("  spotify provision  Spotify-Zugangsdaten empfangen\n");
}

// "BT_CONNECTED" passt auf "bt_connected" (Groß-/Kleinschreibung egal).
static bool find_event(const char *name, app_event_t *out) {
    for (int i = 0; i < EVT_COUNT; i++) {
        if (strcasecmp(name, mode_fsm_event_name((app_event_t)i)) == 0) {
            *out = (app_event_t)i;
            return true;
        }
    }
    return false;
}

// Wandelt den Spotify-Betriebszustand in lesbaren Text um.
static const char *spotify_status_name(
    SpotifyMetadataServiceStatus status)
{
    switch (status)
    {
        case SpotifyMetadataServiceStatus::WaitingForCredentials:
            return "Warte auf Zugangsdaten";

        case SpotifyMetadataServiceStatus::WaitingForWifi:
            return "Warte auf WLAN";

        case SpotifyMetadataServiceStatus::WaitingForTime:
            return "Warte auf Uhrzeit";

        case SpotifyMetadataServiceStatus::RefreshingToken:
            return "Erneuere Access Token";

        case SpotifyMetadataServiceStatus::FetchingMetadata:
            return "Rufe Metadaten ab";

        case SpotifyMetadataServiceStatus::Ready:
            return "Bereit";

        case SpotifyMetadataServiceStatus::NoPlayback:
            return "Keine Wiedergabe";

        case SpotifyMetadataServiceStatus::RateLimited:
            return "API-Limit erreicht";

        case SpotifyMetadataServiceStatus::ReauthorizationRequired:
            return "Erneute Anmeldung erforderlich";

        case SpotifyMetadataServiceStatus::Error:
            return "Kommunikationsfehler";

        default:
            return "Unbekannt";
    }
}

// Gibt den Spotify-Status und die aktuellen Songdaten aus.
static void print_spotify_status()
{
    SpotifyMetadata metadata;
    SpotifyMetadataServiceStatus status;

    if (!spotify_metadata_service_get_snapshot(metadata, status))
    {
        console_printf("Spotify Service nicht initialisiert.\n");
        return;
    }

    console_printf("Spotify: %s\n", spotify_status_name(status));

    if (metadata.has_track)
    {
        console_printf("Titel: %.120s\n", metadata.title.c_str());
        console_printf("Interpret: %.120s\n", metadata.artist.c_str());
        console_printf("Album: %.120s\n", metadata.album.c_str());

        console_printf("Wiedergabe: %s\n",
                       metadata.is_playing ? "Aktiv" : "Pausiert");
    }
}

static void handle_line(char *line) {
    char *arg = strchr(line, ' ');      // alles nach dem ersten Leerzeichen
    if (arg != nullptr) {
        *arg++ = '\0';
    } else {
        arg = line + strlen(line);      // kein Argument: leerer String
    }

    if (strcmp(line, "wifi") == 0) {
        if (strlen(arg) == 0 || strlen(arg) > WIFI_SSID_MAX_LEN) {
            console_printf("WLAN-Name fehlt oder ist laenger als %d Zeichen.\n", WIFI_SSID_MAX_LEN);
            return;
        }
        strcpy(s_pending_ssid, arg);
        console_printf("WLAN-Name: \"%s\". Jetzt: pass <Passwort>\n", s_pending_ssid);

    } else if (strcmp(line, "pass") == 0) {
        if (s_pending_ssid[0] == '\0') {
            console_printf("Zuerst: wifi <Name>\n");
            return;
        }
        if (!wifi_manager_set_credentials(s_pending_ssid, arg)) {
            console_printf("Passwort ist laenger als %d Zeichen.\n", WIFI_PASSWORD_MAX_LEN);
            return;
        }
        console_printf("Gespeichert. Gilt ab dem naechsten Verbindungsversuch (spaetestens in %u s).\n",
                      (unsigned)((WIFI_CONNECT_TIMEOUT_MS + MODE_FSM_WIFI_RETRY_MS) / 1000));
        s_pending_ssid[0] = '\0';

    } else if (strcmp(line, "status") == 0) {
        const char *ssid = wifi_manager_get_ssid();
        console_printf("FSM: %s | WLAN \"%s\": %s%s | BT: %s | freier Heap: %u Bytes\n",
                      mode_fsm_mode_name(mode_controller_get_mode()),
                      ssid[0] ? ssid : "(keins gespeichert)",
                      wifi_manager_state_name(wifi_manager_get_state()),
                      mode_fsm_wifi_disabled() ? " (von Hand aus)" : "",
                      bt_sink_state_name(),
                      (unsigned)ESP.getFreeHeap());

    } else if (strcmp(line, "wlan") == 0 && strcmp(arg, "aus") == 0) {
        mode_controller_post(EVT_WIFI_DISABLE);

    } else if (strcmp(line, "wlan") == 0 && strcmp(arg, "an") == 0) {
        mode_controller_post(EVT_WIFI_ENABLE);

    } else if (strcmp(line, "wlan") == 0 && strcmp(arg, "sparen max") == 0) {
        wifi_manager_set_power_save_max(true);

    } else if (strcmp(line, "wlan") == 0 && strcmp(arg, "sparen min") == 0) {
        wifi_manager_set_power_save_max(false);

    } else if (strcmp(line, "bt") == 0 && strcmp(arg, "pairing") == 0) {
        mode_controller_post(EVT_BT_PAIRING);    // wie Taster KEY1

    } else if (strcmp(line, "bt") == 0 && strcmp(arg, "trennen") == 0) {
        bt_sink_disconnect();            // FSM reagiert auf das folgende EVT_BT_DISCONNECTED

    } else if (strcmp(line, "bt") == 0 && strcmp(arg, "sichtbar") == 0) {
        bt_sink_make_discoverable();

    } else if (strcmp(line, "evt") == 0) {
        app_event_t event;
        if (!find_event(arg, &event)) {
            char list[160] = "";
            for (int i = 0; i < EVT_COUNT; i++) {
                strlcat(list, " ", sizeof(list));
                strlcat(list, mode_fsm_event_name((app_event_t)i), sizeof(list));
            }
            console_printf("Unbekannt. Moeglich:%s\n", list);
            return;
        }
        mode_controller_post(event);    // derselbe Weg wie echte Ereignisse

        } else if (strcmp(line, "spotify") == 0 &&
               strcmp(arg, "status") == 0) {

        // Gibt den aktuellen Spotify-Status aus.
        print_spotify_status();

    } else if (strcmp(line, "spotify") == 0 &&
           strcmp(arg, "provision") == 0) {

    // Aktiviert den Empfangsmodus für Spotify-Zugangsdaten.
    spotify_provisioning_begin();

    // Bestätigt dem PC die Empfangsbereitschaft.
    console_printf("SPOTIFY_PROVISION_READY\n");

    } else if (strcmp(line, "restart") == 0) {
        ESP.restart();

    } else if (line[0] != '\0') {
        print_help();
    }
}

/* ------------------------------------------------------------------ */
/* Ausgabe und Eingabe                                                 */
/* ------------------------------------------------------------------ */

#define PROMPT "> "

void serial_console_init(void) {
    if (s_lock == nullptr) {
        s_lock = xSemaphoreCreateMutex();
    }
}

static void lock(void)   { if (s_lock) xSemaphoreTake(s_lock, portMAX_DELAY); }
static void unlock(void) { if (s_lock) xSemaphoreGive(s_lock); }

void console_printf(const char *fmt, ...) {
    char text[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);

    lock();
    if (s_line_len > 0) {
        Serial.print("\r\033[2K");       // angefangene Eingabe löschen (Zeilenanfang + Zeile leeren)
    }
    Serial.print(text);
    if (s_line_len > 0) {               // und darunter wieder hinschreiben
        Serial.print(PROMPT);
        Serial.write((const uint8_t *)s_line, s_line_len);
    }
    unlock();
}

void serial_console_update(void) {
    while (Serial.available() > 0) {
        char c = (char)Serial.read();
        // Leitet Zeichen im Empfangsmodus direkt an das Provisioning weiter.
        SpotifyProvisioningResult result =
            spotify_provisioning_receive(c);

        if (result != SpotifyProvisioningResult::NotReceiving)
        {
            // Bestätigt die erfolgreiche Übertragung.
            if (result == SpotifyProvisioningResult::Accepted)
            {
                console_printf("SPOTIFY_PROVISION_OK\n");
            }
            else if (result == SpotifyProvisioningResult::Rejected)
            {
                console_printf("SPOTIFY_PROVISION_ERROR\n");
            }

            // Verhindert die normale Konsolenausgabe der Zugangsdaten.
            continue;
        }
        bool line_done = false;

        lock();
        if (c == '\r' || c == '\n') {
            if (s_line_len > 0) {
                Serial.print("\r\n");
                s_line[s_line_len] = '\0';
                s_line_len = 0;
                line_done = true;
            }
        } else if (c == '\b' || c == 0x7F) {          // Backspace
            if (s_line_len > 0) {
                s_line_len--;
                Serial.print("\b \b");
            }
        } else if (c >= ' ' && s_line_len < LINE_MAX_LEN) {
            if (s_line_len == 0) {
                Serial.print(PROMPT);
            }
            s_line[s_line_len++] = c;
            Serial.write((uint8_t)c);                // Echo kommt vom ESP32, nicht vom Monitor
        }
        unlock();

        if (line_done) {
            handle_line(s_line);         // außerhalb der Sperre: gibt selbst über console_printf aus
        }
    }
}
