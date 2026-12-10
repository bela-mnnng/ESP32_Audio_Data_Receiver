#include <Arduino.h>
#include <WiFi.h>

#include "wifi_manager.h"
#include "secrets.h"

static app_event_cb_t s_event_callback = nullptr;


void wifi_manager_init(app_event_cb_t cb)
    { s_event_callback = cb; 
    }

void wifi_manager_start(void) {

    // Ohne Netzwerknahmen kann kein Verbindungsaufbau erfolgen.

    if (WIFI_SSID[0] == '\0') {
        Serial.println ("[WLAN] Kein WLAN-Name eingetragen.");

        if (s_event_callback != nullptr) {
                s_event_callback(EVT_WIFI_CONNECT_FAILED);
            }

        return;
    }
    
    // ESP32 als Teilnehmer eines vohrhandenen WLANs starten.

    if (!WiFi.mode(WIFI_STA)) {
        Serial.println ("[WLAN] WLAN konnte nicht gestartet werden.");

        if (s_event_callback != nullptr) {
                s_event_callback(EVT_WIFI_CONNECT_FAILED);
            }
        return;
    }

    //Neuer Verbindungsversuch steuert unseren Zustandsautomatne.

    WiFi.setAutoReconnect(false);

    Serial.printf("[WLAN] Verbinde mit SSID: %s\n", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

}

void wifi_manager_stop(void) {

    //Verbindung trennen, gepeicherte Zugangsdaten behalten.

    WiFi.disconnect(false, false);

    //WLAN vollständig abschalten.
    if (WiFi.mode(WIFI_OFF)) {
        Serial.println ("[WLAN] WLAN wurde abgeschaltet.");

    } else {
        Serial.println ("[WLAN] WLAN konnte nicht abgeschaltet werden.");
    }
}

bool wifi_manager_is_connected(void) {

    return WiFi.status() == WL_CONNECTED;
}
