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
        delay(5);
    }
