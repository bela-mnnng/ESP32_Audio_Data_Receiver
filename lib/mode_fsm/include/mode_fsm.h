#pragma once
/*
 * mode_fsm.h – Zustandsautomat für die Betriebsmodi (reines C)
 *
 * Owner: Person A
 * Kein Arduino.h und keine anderen Komponenten einbinden, damit die
 * Unit-Tests am PC laufen (pio test -e native).
 * Zustände: docs/uml/uml.md, Übergänge: docs/interfaces.md Abschnitt 4
 *
 * Der Automat entscheidet, WAS passiert: welche Komponente wann
 * initialisiert, gestartet und gestoppt wird. Die Komponenten selbst kennt
 * er nicht; er ruft sie über die Funktionszeiger in mode_fsm_ops_t auf.
 * main.cpp trägt dort die echten Funktionen ein, ein Unit-Test eigene
 * Testfunktionen, die nur mitzählen.
 *
 * Alle Funktionen hier nur aus loop()/setup() aufrufen (ein Task).
 * Ereignisse aus anderen Tasks laufen über die Queue im mode_controller.
 */
#include <stdbool.h>
#include <stdint.h>
#include "app_events.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Pause zwischen zwei WLAN-Versuchen in IDLE. Nicht 0: Dauerndes Scannen
 * teilt sich die Funkantenne mit Bluetooth und stört das Koppeln. */
#define MODE_FSM_WIFI_RETRY_MS    10000u

/* So lange bleibt WLAN nach EVT_BT_PAIRING aus, damit das Smartphone den
 * Adapter findet. WLAN und Bluetooth teilen sich den Funk; bei aktivem WLAN
 * ist der ESP32 für Smartphones praktisch unsichtbar. */
#define MODE_FSM_BT_PAIRING_MS    60000u

/* Blinktakt der LED in BT_PAIRING: so lange an, dann so lange aus. */
#define MODE_FSM_LED_BLINK_MS       250u

/* Wartezeit in ERROR bis zum Neustart. */
#define MODE_FSM_ERROR_RESTART_MS  5000u

typedef enum {
    MODE_BOOT = 0,
    MODE_ERROR,
    MODE_WLAN_VERBINDEN,
    MODE_WLAN_BEREIT,
    MODE_WLAN_STREAMING,
    MODE_IDLE,
    MODE_BT_STREAMING,
    MODE_BT_PAIRING          /* WLAN aus, Bluetooth sichtbar, wartet auf Smartphone */
} app_mode_t;

/*
 * Die Funktionen, die der Automat aufrufen darf. Alle Einträge außer log
 * müssen gesetzt sein.
 */
typedef struct {
    /* Initialisierung, einmal in mode_fsm_init() */
    bool (*audio_init)(void);                 /* false = Fehler -> MODE_ERROR */
    void (*bt_init)(app_event_cb_t cb);
    void (*wifi_init)(app_event_cb_t cb);
    void (*spotify_init)(app_event_cb_t cb);
    void (*pairing_init)(app_event_cb_t cb);  /* Taster KEY1 */

    /* Steuerung */
    void (*bt_start)(void);
    void (*bt_set_output)(bool enabled);      /* Bluetooth-Audio durchlassen ja/nein */
    void (*wifi_start)(void);
    void (*wifi_stop)(void);
    void (*spotify_start)(void);
    void (*spotify_stop)(void);
    void (*audio_stop)(void);
    void (*restart)(void);                    /* in MODE_ERROR nach MODE_FSM_ERROR_RESTART_MS */
    void (*pairing_led)(bool on);             /* LED an/aus, blinkt in MODE_BT_PAIRING */

    /* Wohin die Komponenten ihre Ereignisse melden (mode_controller_post). */
    app_event_cb_t post;

    /* Optional (darf NULL sein): eine Zeile Text ausgeben, z. B. Übergänge. */
    void (*log)(const char *text);
} mode_fsm_ops_t;

/*
 * Aus setup(): initialisiert alle Komponenten über ops, startet Bluetooth
 * und WLAN. Danach MODE_WLAN_VERBINDEN, oder MODE_ERROR, wenn audio_init
 * fehlschlägt. ops muss bis zum Programmende gültig bleiben (static).
 */
void mode_fsm_init(const mode_fsm_ops_t *ops, uint32_t now_ms);

/* Ein Ereignis verarbeiten. Ereignisse, die im Zustand keinen Sinn ergeben, werden ignoriert. */
void mode_fsm_handle_event(app_event_t event, uint32_t now_ms);

/* Regelmäßig aus loop() aufrufen: Retry-Timer, Pairing-Zeit, LED-Blinken, Neustart in ERROR. */
void mode_fsm_tick(uint32_t now_ms);

app_mode_t  mode_fsm_get_mode(void);
bool        mode_fsm_wifi_disabled(void);   /* true nach EVT_WIFI_DISABLE ("wlan aus") */
const char *mode_fsm_mode_name(app_mode_t mode);
const char *mode_fsm_event_name(app_event_t event);

#ifdef __cplusplus
}
#endif
