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
#include <Wire.h>        // I2C-Kommunikation
#include "board_pins.h"  // GPIO-Konfiguration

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

void setup()
{
    Serial.begin(115200);

    // Initialisiert den Zustandsautomaten und die Komponenten.
    mode_controller_init();
    mode_fsm_init(&s_fsm_ops, millis());

    // Initialisiert den separaten I2C-Bus für das Display.
    if (!Wire1.begin(DISPLAY_SDA_PIN,
                     DISPLAY_SCL_PIN,
                     DISPLAY_I2C_FREQ))
    {
        Serial.println("Display-I2C-Bus konnte nicht gestartet werden.");
    }
    // Initialisiert das Display bei erfolgreichem Busstart.
    else if (display_manager_init(Wire1))
    {
        // Gibt eine Startmeldung auf dem Display aus.
        display_manager_show_text("Audio Receiver\nSystemstart...");
    }
}

void loop() {
    serial_console_update();                // Testbefehle, z. B. WLAN-Daten eingeben
    bt_pairing_update();                    // Taster KEY1
    mode_controller_update();
    delay(5);
}
