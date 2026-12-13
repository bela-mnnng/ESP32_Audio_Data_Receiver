#include <Arduino.h>
#include "bt_pairing.h"
#include "board_pins.h"
#include "serial_console.h"

// Taster muss so lange stabil gedrückt sein, bevor er zählt. Entprellt den
// Kontakt und filtert die kurzen Störimpulse, die GPIO 36 laut ESP32-Errata
// haben kann. Deshalb auch Abfragen statt Interrupt.
#define DEBOUNCE_MS 50

static app_event_cb_t s_event_cb = nullptr;
static bool     s_stable_pressed = false;   // entprellter Zustand
static bool     s_raw_pressed    = false;   // zuletzt gelesener Rohwert
static uint32_t s_raw_since_ms   = 0;       // seit wann der Rohwert gleich ist
static bool     s_armed          = false;   // erst nach einmal "losgelassen" auslösen

void bt_pairing_init(app_event_cb_t cb) {
    s_event_cb = cb;
    pinMode(PIN_KEY_BT_PAIRING, INPUT);     // kein INPUT_PULLUP: GPIO 36 hat keinen
    pinMode(PIN_LED_STATUS, OUTPUT);
    bt_pairing_set_led(false);
    s_raw_pressed    = (digitalRead(PIN_KEY_BT_PAIRING) == LOW);
    s_stable_pressed = s_raw_pressed;
    s_raw_since_ms   = millis();
    s_armed          = !s_raw_pressed;
    if (s_raw_pressed) {
        // Gedrückt beim Start oder Pin hängt auf LOW (fehlender Pull-up?)
        console_printf("[BT] KEY1 liest beim Start LOW, Taster erst nach dem Loslassen aktiv\n");
    }
}

void bt_pairing_update(void) {
    bool pressed = (digitalRead(PIN_KEY_BT_PAIRING) == LOW);   // aktiv-low
    uint32_t now = millis();

    if (pressed != s_raw_pressed) {          // Pegel hat sich geändert: Entprellzeit neu starten
        s_raw_pressed  = pressed;
        s_raw_since_ms = now;
        return;
    }
    if (pressed == s_stable_pressed || now - s_raw_since_ms < DEBOUNCE_MS) {
        return;                              // keine Änderung oder noch nicht stabil
    }

    s_stable_pressed = pressed;
    if (!pressed) {
        s_armed = true;                      // losgelassen: nächster Druck zählt
    } else if (s_armed) {
        console_printf("[BT] KEY1 gedrueckt: Pairing\n");
        if (s_event_cb != nullptr) {
            s_event_cb(EVT_BT_PAIRING);
        }
    }
}

void bt_pairing_set_led(bool on) {
    digitalWrite(PIN_LED_STATUS, (on != (LED_ACTIVE_LOW != 0)) ? HIGH : LOW);
}
