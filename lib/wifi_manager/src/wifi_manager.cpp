#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <esp_wifi.h>

#include "wifi_manager.h"
#include "serial_console.h"

static app_event_cb_t s_event_callback = nullptr;

// Zugangsdaten aus dem Flash (NVS), gesetzt über wifi_manager_set_credentials().
static char s_ssid[WIFI_SSID_MAX_LEN + 1]         = "";
static char s_password[WIFI_PASSWORD_MAX_LEN + 1] = "";

// Aktueller Zustand. Wird aus drei Tasks verändert (loop, WLAN-Ereignis-Task,
// Timer-Task), deshalb nur über set_state()/change_state() mit Sperre.
static volatile wifi_state_t s_state = WIFI_STATE_OFF;
static portMUX_TYPE s_state_lock = portMUX_INITIALIZER_UNLOCKED;

static TimerHandle_t s_timeout_timer = nullptr;   // Verbindungs-Timeout

// Stromsparmodus. Bluetooth und WLAN teilen sich den Funk: Je länger das WLAN
// schläft, desto mehr Funkzeit bleibt für Bluetooth (sichtbar sein, verbinden).
static bool s_power_save_max = false;

/* ------------------------------------------------------------------ */
/* Hilfsfunktionen                                                     */
/* ------------------------------------------------------------------ */

static void report(app_event_t event) {
    if (s_event_callback != nullptr) {
        s_event_callback(event);
    }
}

static void log_state(wifi_state_t from, wifi_state_t to) {
    console_printf("[WLAN] Zustand: %s -> %s\n",
                  wifi_manager_state_name(from), wifi_manager_state_name(to));
}

// Zustand nur wechseln, wenn er gerade "from" ist. true = gewechselt.
// So können z. B. Timeout und "IP erhalten" nicht beide gewinnen.
static bool change_state(wifi_state_t from, wifi_state_t to) {
    bool changed = false;
    portENTER_CRITICAL(&s_state_lock);
    if (s_state == from) {
        s_state = to;
        changed = true;
    }
    portEXIT_CRITICAL(&s_state_lock);
    if (changed) {
        log_state(from, to);
    }
    return changed;
}

// Zustand in jedem Fall setzen.
static void set_state(wifi_state_t to) {
    portENTER_CRITICAL(&s_state_lock);
    wifi_state_t from = s_state;
    s_state = to;
    portEXIT_CRITICAL(&s_state_lock);
    if (from != to) {
        log_state(from, to);
    }
}

// Verständlicher Hinweis zu den häufigsten Trennungsgründen.
static const char *reason_hint(uint8_t reason) {
    switch (reason) {
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
        return "Passwort falsch?";
    case WIFI_REASON_NO_AP_FOUND:
        return "WLAN nicht gefunden: Name falsch, ausser Reichweite oder nur 5 GHz?";
    case WIFI_REASON_BEACON_TIMEOUT:
        return "Signal verloren";
    case WIFI_REASON_ASSOC_LEAVE:
        return "selbst getrennt";
    default:
        return "";
    }
}

/* ------------------------------------------------------------------ */
/* Callbacks (laufen NICHT in loop())                                  */
/* ------------------------------------------------------------------ */

// Läuft im Timer-Task: Verbindungsaufbau hat zu lange gedauert.
static void on_connect_timeout(TimerHandle_t) {
    if (change_state(WIFI_STATE_CONNECTING, WIFI_STATE_FAILED)) {
        console_printf("[WLAN] Keine Verbindung nach %u s.\n", WIFI_CONNECT_TIMEOUT_MS / 1000);
        esp_wifi_disconnect();          // laufenden Versuch abbrechen
        report(EVT_WIFI_CONNECT_FAILED);
    }
}

// Läuft im WLAN-Ereignis-Task der Arduino-Bibliothek.
static void on_wifi_event(arduino_event_id_t event, arduino_event_info_t info) {
    switch (event) {
    case ARDUINO_EVENT_WIFI_STA_CONNECTED:
        // Mit dem Router verbunden, aber noch ohne IP-Adresse.
        if (s_state == WIFI_STATE_CONNECTING) {
            console_printf("[WLAN] Mit \"%s\" verbunden (Kanal %u), warte auf IP-Adresse...\n",
                          s_ssid, info.wifi_sta_connected.channel);
        }
        break;

    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
        if (change_state(WIFI_STATE_CONNECTING, WIFI_STATE_CONNECTED)) {
            xTimerStop(s_timeout_timer, 0);
            console_printf("[WLAN] IP-Adresse: %s, Gateway: %s, Signal: %d dBm\n",
                          WiFi.localIP().toString().c_str(),
                          WiFi.gatewayIP().toString().c_str(),
                          WiFi.RSSI());
            report(EVT_WIFI_CONNECTED);
        }
        break;

    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED: {
        uint8_t reason = info.wifi_sta_disconnected.reason;
        if (s_state == WIFI_STATE_OFF) {
            break;                      // Folge von wifi_manager_stop(), nicht melden
        }
        console_printf("[WLAN] Getrennt, Grund %u: %s %s\n", reason,
                      WiFi.disconnectReasonName((wifi_err_reason_t)reason), reason_hint(reason));
        // Während des Verbindungsaufbaus nur loggen: Die Bibliothek versucht es
        // selbst noch einmal, das Ergebnis entscheidet der Timeout.
        if (change_state(WIFI_STATE_CONNECTED, WIFI_STATE_LOST)) {
            report(EVT_WIFI_LOST);
        }
        break;
    }

    case ARDUINO_EVENT_WIFI_STA_LOST_IP:
        if (change_state(WIFI_STATE_CONNECTED, WIFI_STATE_LOST)) {
            console_printf("[WLAN] IP-Adresse verloren.\n");
            report(EVT_WIFI_LOST);
        }
        break;

    default:
        break;
    }
}

/* ------------------------------------------------------------------ */
/* Zugangsdaten                                                        */
/* ------------------------------------------------------------------ */

static void load_credentials(void) {
    Preferences prefs;
    prefs.begin("wifi", false);   // false: legt den Namensraum beim ersten Start an
    prefs.getString("ssid", s_ssid, sizeof(s_ssid));
    prefs.getString("pass", s_password, sizeof(s_password));
    prefs.end();
}

bool wifi_manager_set_credentials(const char *ssid, const char *password) {
    if (ssid == nullptr || password == nullptr ||
        strlen(ssid) == 0 || strlen(ssid) > WIFI_SSID_MAX_LEN ||
        strlen(password) > WIFI_PASSWORD_MAX_LEN) {
        return false;
    }
    Preferences prefs;
    prefs.begin("wifi", false);
    prefs.putString("ssid", ssid);
    prefs.putString("pass", password);
    prefs.end();

    strcpy(s_ssid, ssid);           // Längen oben geprüft
    strcpy(s_password, password);
    return true;
}

const char *wifi_manager_get_ssid(void) {
    return s_ssid;
}

/* ------------------------------------------------------------------ */
/* Öffentliche Funktionen                                              */
/* ------------------------------------------------------------------ */

void wifi_manager_init(app_event_cb_t cb) {
    s_event_callback = cb;
    load_credentials();
    s_timeout_timer = xTimerCreate("wifi_timeout", pdMS_TO_TICKS(WIFI_CONNECT_TIMEOUT_MS),
                                   pdFALSE, nullptr, on_connect_timeout);   // pdFALSE: einmalig
    WiFi.onEvent(on_wifi_event);
}

void wifi_manager_start(void) {

    // Ohne Netzwerknamen kann kein Verbindungsaufbau erfolgen.
    if (s_ssid[0] == '\0') {
        console_printf("[WLAN] Kein WLAN-Name eingetragen. Im seriellen Monitor: wifi <Name>, dann pass <Passwort>\n");
        set_state(WIFI_STATE_FAILED);
        report(EVT_WIFI_CONNECT_FAILED);
        return;
    }

    // ESP32 als Teilnehmer eines vorhandenen WLANs starten.
    if (!WiFi.mode(WIFI_STA)) {
        console_printf("[WLAN] WLAN konnte nicht gestartet werden.\n");
        set_state(WIFI_STATE_FAILED);
        report(EVT_WIFI_CONNECT_FAILED);
        return;
    }

    // Neu verbinden entscheidet unser Zustandsautomat, nicht die Bibliothek.
    WiFi.setAutoReconnect(false);
    WiFi.setSleep(s_power_save_max ? WIFI_PS_MAX_MODEM : WIFI_PS_MIN_MODEM);

    set_state(WIFI_STATE_CONNECTING);
    xTimerStart(s_timeout_timer, 0);    // startet den Timer neu, falls er noch lief
    console_printf("[WLAN] Verbinde mit \"%s\"...\n", s_ssid);
    WiFi.begin(s_ssid, s_password);
}

void wifi_manager_stop(void) {
    // Schon aus (z. B. "wlan aus" und danach Bluetooth verbunden): nichts zu tun.
    if (WiFi.getMode() == WIFI_OFF) {
        set_state(WIFI_STATE_OFF);
        return;
    }

    // Zuerst OFF setzen: Die Trennungs-Ereignisse, die gleich folgen, werden dann nicht gemeldet.
    set_state(WIFI_STATE_OFF);
    xTimerStop(s_timeout_timer, 0);

    // Verbindung trennen, gespeicherte Zugangsdaten behalten.
    WiFi.disconnect(false, false);

    // WLAN vollständig abschalten.
    if (WiFi.mode(WIFI_OFF)) {
        console_printf("[WLAN] WLAN wurde abgeschaltet.\n");
    } else {
        console_printf("[WLAN] WLAN konnte nicht abgeschaltet werden.\n");
    }
}

bool wifi_manager_is_connected(void) {
    return s_state == WIFI_STATE_CONNECTED;
}

wifi_state_t wifi_manager_get_state(void) {
    return s_state;
}

const char *wifi_manager_state_name(wifi_state_t state) {
    switch (state) {
    case WIFI_STATE_OFF:        return "AUS";
    case WIFI_STATE_CONNECTING: return "VERBINDET";
    case WIFI_STATE_CONNECTED:  return "VERBUNDEN";
    case WIFI_STATE_FAILED:     return "FEHLGESCHLAGEN";
    case WIFI_STATE_LOST:       return "VERLOREN";
    default:                    return "?";
    }
}

void wifi_manager_set_power_save_max(bool max) {
    s_power_save_max = max;
    if (WiFi.getMode() != WIFI_OFF) {
        WiFi.setSleep(max ? WIFI_PS_MAX_MODEM : WIFI_PS_MIN_MODEM);   // sofort wirksam
    }
    console_printf("[WLAN] Stromsparen: %s\n", max ? "MAX (mehr Funkzeit fuer Bluetooth)" : "MIN (Standard)");
}
