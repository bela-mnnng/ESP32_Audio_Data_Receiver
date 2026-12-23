#include <Arduino.h>
#include "audio_output.h"
#include "bt_sink.h"
#include "wifi_manager.h"
#include "spotify_connect.h"
#include "mode_controller.h"
#include "mode_fsm.h"
#include "serial_console.h"
#include "bt_pairing.h"
#include "display_manager.h"
#include "spotify_http.h"  
#include "spotify_metadata_service.h"

static void restart(void) {
    ESP.restart();
}

static void log_line(const char *text) {
    Serial.println(text);
}

// Verdrahtung: welche echte Funktion der Zustandsautomat für welche Aufgabe aufruft.
// Was wann passiert, entscheidet mode_fsm.c.
static const mode_fsm_ops_t s_fsm_ops = {
    .audio_init    = audio_output_init,             // A
    .bt_init       = bt_sink_init,                  // A
    .wifi_init     = wifi_manager_init,             // B
    .spotify_init  = spotify_connect_init,          // B
    .pairing_init  = bt_pairing_init,               // A, Taster KEY1

    .bt_start      = bt_sink_start,
    .bt_set_output = bt_sink_set_output_enabled,
    .wifi_start    = wifi_manager_start,
    .wifi_stop     = wifi_manager_stop,
    .spotify_start = spotify_connect_start,
    .spotify_stop  = spotify_connect_stop,
    .audio_stop    = audio_output_stop,
    .restart       = restart,
    .pairing_led   = bt_pairing_set_led,

    .post          = mode_controller_post,          // alle Ereignisse laufen über die Queue
    .log           = log_line,
};

// Wandelt den Spotify-Status in einen Displaytext um.
static const char *spotify_display_status(
    SpotifyMetadataServiceStatus status)
{
    switch (status)
    {
        case SpotifyMetadataServiceStatus::WaitingForCredentials:
            return "SPOTIFY\nAnmeldung erforderlich";

        case SpotifyMetadataServiceStatus::WaitingForWifi:
            return "SPOTIFY\nWarte auf WLAN";

        case SpotifyMetadataServiceStatus::WaitingForTime:
            return "SPOTIFY\nZeitsynchronisation";

        case SpotifyMetadataServiceStatus::RefreshingToken:
            return "SPOTIFY\nErneuere Zugang";

        case SpotifyMetadataServiceStatus::FetchingMetadata:
            return "SPOTIFY\nLade Songdaten";

        case SpotifyMetadataServiceStatus::Ready:
        case SpotifyMetadataServiceStatus::NoPlayback:
            return "SPOTIFY\nKeine Wiedergabe";

        case SpotifyMetadataServiceStatus::RateLimited:
            return "SPOTIFY\nBitte warten";

        case SpotifyMetadataServiceStatus::ReauthorizationRequired:
            return "SPOTIFY\nBitte neu anmelden";

        default:
            return "SPOTIFY\nKommunikationsfehler";
    }
}

// Aktualisiert das OLED bei einer Änderung der angezeigten Daten.
static void update_display()
{
    // Prüft, ob das OLED bereit ist.
    if (!display_manager_is_ready())
    {
        return;
    }

    // Überprüft die Anzeige alle 500 Millisekunden.
    static uint32_t last_check = 0;
    uint32_t now = millis();

    if (now - last_check < 500)
    {
        return;
    }

    last_check = now;

    // Speichert den vorherigen Anzeigezustand.
    static bool first_update = true;
    static app_mode_t last_mode = MODE_BOOT;
    static SpotifyMetadata last_metadata;
    static SpotifyMetadataServiceStatus last_status =
        SpotifyMetadataServiceStatus::Error;

    app_mode_t mode = mode_controller_get_mode();

    SpotifyMetadata metadata;
    SpotifyMetadataServiceStatus status =
        SpotifyMetadataServiceStatus::Error;

    // Ruft Spotify-Daten nur in den WLAN-Betriebsmodi ab.
    bool wlan_mode =
        mode == MODE_WLAN_BEREIT ||
        mode == MODE_WLAN_STREAMING;

    if (wlan_mode)
    {
        spotify_metadata_service_get_snapshot(metadata, status);
    }

    // Verhindert unnötige Aktualisierungen des Displays.
    if (!first_update &&
        mode == last_mode &&
        status == last_status &&
        metadata.has_track == last_metadata.has_track &&
        metadata.is_playing == last_metadata.is_playing &&
        metadata.title == last_metadata.title &&
        metadata.artist == last_metadata.artist)
    {
        return;
    }

    // Zeigt aktuelle Songinformationen an.
    if (wlan_mode &&
        status == SpotifyMetadataServiceStatus::Ready &&
        metadata.has_track)
    {
        display_manager_show_spotify(
            metadata.title.c_str(),
            metadata.artist.c_str(),
            metadata.is_playing);
    }

    // Zeigt den Spotify-Verbindungsstatus an.
    else if (wlan_mode)
    {
        display_manager_show_text(
            spotify_display_status(status));
    }

    // Zeigt andere Betriebsmodi wie Bluetooth an.
    else
    {
        char text[64];

        snprintf(text, sizeof(text),
                 "Audio Receiver\n%s",
                 mode_fsm_mode_name(mode));

        display_manager_show_text(text);
    }

    // Speichert den zuletzt dargestellten Zustand.
    last_mode = mode;
    last_status = status;
    last_metadata = metadata;
    first_update = false;
}

void setup() {
    Serial.begin(115200);
    mode_controller_init();                 // Queue zuerst, ab bt_sink_start() kommen Ereignisse
    mode_fsm_init(&s_fsm_ops, millis());    // initialisiert und startet alle Komponenten

    // Startet den Spotify Metadata Service im Hintergrund.
    if (!spotify_metadata_service_init())
    {
        Serial.println("Spotify Metadata Service konnte nicht gestartet werden.");
    }
}

void loop()
    {
        serial_console_update();           // Verarbeitet serielle Eingaben.
        spotify_metadata_service_update(); // Übernimmt neue Spotify-Zugangsdaten.
        bt_pairing_update();               // Verarbeitet den Taster KEY1.
        mode_controller_update();          // Aktualisiert den Zustandsautomaten.
        update_display();  // Aktualisiert die OLED-Anzeige bei Änderungen.
        delay(5);
    }
