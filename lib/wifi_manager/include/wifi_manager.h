#pragma once
/*
 * wifi_manager.h – Verbindung zum Heim-WLAN
 *
 * Owner: Person B
 * Gesteuert von: mode_controller (Person A)
 * Beschreibung: docs/schnittstellen.md
 */
#include <stdbool.h>
#include "app_events.h"

#define WIFI_CONNECT_TIMEOUT_MS 15000
#define WIFI_SSID_MAX_LEN       32      /* laut WLAN-Standard */
#define WIFI_PASSWORD_MAX_LEN   64

/* Zustand der WLAN-Verbindung, nur zur Anzeige. Steuern tut der mode_controller. */
typedef enum {
    WIFI_STATE_OFF = 0,     /* Funk aus (vor start() oder nach stop()) */
    WIFI_STATE_CONNECTING,  /* Verbindungsversuch läuft */
    WIFI_STATE_CONNECTED,   /* IP-Adresse erhalten */
    WIFI_STATE_FAILED,      /* Timeout, keine Zugangsdaten oder Funk-Fehler */
    WIFI_STATE_LOST         /* war verbunden, Verbindung abgerissen */
} wifi_state_t;

/*
 * Einmal in setup(). Über cb kommen:
 *   EVT_WIFI_CONNECTED, EVT_WIFI_CONNECT_FAILED, EVT_WIFI_LOST
 */
void wifi_manager_init(app_event_cb_t cb);

/*
 * Verbindungsversuch mit den gespeicherten Zugangsdaten starten.
 * Ohne gespeicherte Daten sofort EVT_WIFI_CONNECT_FAILED.
 * Kehrt sofort zurück. Ergebnis per Callback: EVT_WIFI_CONNECTED oder
 * spätestens nach WIFI_CONNECT_TIMEOUT_MS EVT_WIFI_CONNECT_FAILED.
 * Verbindet nach einem Verlust NICHT selbst neu; das entscheidet der mode_controller.
 */
void wifi_manager_start(void);

/*
 * WLAN vollständig ausschalten (Funk aus), auch mitten im Verbindungsversuch.
 * Kehrt erst zurück, wenn WLAN aus ist (höchstens 500 ms).
 * Danach meldet wifi_manager keine Ereignisse mehr bis zum nächsten start().
 */
void wifi_manager_stop(void);

bool wifi_manager_is_connected(void);

/*
 * Zugangsdaten dauerhaft im Flash (NVS) speichern. Gelten ab dem nächsten
 * wifi_manager_start(). Leeres Passwort = offenes WLAN.
 * false = SSID leer oder zu lang, Passwort zu lang.
 */
bool wifi_manager_set_credentials(const char *ssid, const char *password);

/* Gespeicherte SSID, "" wenn keine. */
const char *wifi_manager_get_ssid(void);

wifi_state_t wifi_manager_get_state(void);
const char  *wifi_manager_state_name(wifi_state_t state);

/*
 * Stromsparmodus des WLAN. false = WIFI_PS_MIN_MODEM (Standard),
 * true = WIFI_PS_MAX_MODEM: WLAN schläft länger, Bluetooth bekommt mehr
 * Funkzeit, dafür reagiert das WLAN langsamer. Gilt sofort und für spätere start().
 */
void wifi_manager_set_power_save_max(bool max);
