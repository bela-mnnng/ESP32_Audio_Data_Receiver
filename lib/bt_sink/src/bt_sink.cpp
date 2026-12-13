#include <Arduino.h>
#include "AudioTools.h"             // vor BluetoothA2DPSink.h, aktiviert die AudioTools-Ausgabe
#include "BluetoothA2DPSink.h"
#include "bt_sink.h"
#include "audio_output.h"
#include "serial_console.h"

// Genau EIN Sink-Objekt für das ganze Programm. "static" heißt: lebt so lange
// wie das Programm, ist aber nur in dieser Datei sichtbar.
static BluetoothA2DPSink a2dp_sink;

static app_event_cb_t s_event_cb = nullptr;      // hierüber Ereignisse an den mode_controller melden
static volatile uint32_t s_last_bt_data_ms = 0;  // Zeitpunkt des letzten Audiopakets
static volatile bool s_output_enabled = true;    // vom mode_controller gesetzt, ob Audioausgabe erlaubt ist

// Läuft im Bluetooth-Task: nur kurz etwas merken, kein Serial.print(), kein delay().
static void on_data(void) {
    s_last_bt_data_ms = millis();
}

// Läuft im Bluetooth-Task: PCM-Daten direkt an die Audioausgabe weiterreichen.
// Signatur genau so, wie die Bibliothek sie erwartet: (const uint8_t*, uint32_t).
// Kommt über set_raw_stream_reader, also OHNE Software-Lautstärke der Bibliothek:
// Die Lautstärke regelt allein der Codec (siehe on_volume_change).
static void bluetooth_audio_stream(const uint8_t *data, uint32_t len) {
    if (!s_output_enabled) return;
    audio_output_write(data, len);
}

// Wird aufgerufen, wenn das Smartphone die Abtastrate festlegt (meist 44100, manchmal 48000).
// Signatur laut Bibliothek: void (uint16_t rate).
static void on_sample_rate(uint16_t rate) {
    if (!audio_output_set_sample_rate(rate)) {
        ESP_LOGW("bt_sink", "Abtastrate %u Hz nicht unterstützt", rate);
    }
}

// Wird aufgerufen, wenn am Smartphone die Lautstärke geändert wird.
// Bluetooth (AVRCP) zählt 0–127, audio_output erwartet 0–100 %.
static void on_volume_change(int volume_0_127) {
    uint8_t percent = (volume_0_127 * 100 + 63) / 127;   // +63: runden statt abschneiden
    audio_output_set_volume(percent);
}

// Läuft im Bluetooth-Task: wird bei jeder Änderung der Verbindung aufgerufen
// (getrennt, verbindet, verbunden, trennt).
static void on_connection_state(esp_a2d_connection_state_t state, void *) {
    console_printf("[BT] Verbindung: %s\n", a2dp_sink.to_str(state));
    if (state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
        a2dp_sink.set_discoverability(ESP_BT_NON_DISCOVERABLE);     // nach dem Verbinden nicht mehr sichtbar sein
        if (s_event_cb) s_event_cb(EVT_BT_CONNECTED);
    } else if (state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
        a2dp_sink.set_discoverability(ESP_BT_GENERAL_DISCOVERABLE); // nach dem Trennen wieder sichtbar sein
        if (s_event_cb) s_event_cb(EVT_BT_DISCONNECTED);
    }
}

// Läuft im Bluetooth-Task: Wiedergabe gestartet / pausiert.
static void on_audio_state(esp_a2d_audio_state_t state, void *) {
    console_printf("[BT] Audio: %s\n", a2dp_sink.to_str(state));
}

void bt_sink_init(app_event_cb_t cb) {
    s_event_cb = cb;
    // Alle set_...-Callbacks müssen VOR a2dp_sink.start() gesetzt werden.
    a2dp_sink.set_on_data_received(on_data);
    // nullptr, false: Bibliothek schreibt NICHT selbst auf I2S; I2S gehört allein audio_output.
    a2dp_sink.set_stream_reader(nullptr, false);
    // Audio VOR der Software-Lautstärke abholen, sonst wird doppelt leiser geregelt.
    a2dp_sink.set_raw_stream_reader(bluetooth_audio_stream);
    a2dp_sink.set_sample_rate_callback(on_sample_rate);
    a2dp_sink.set_avrc_rn_volumechange(on_volume_change);
    a2dp_sink.set_on_connection_state_changed(on_connection_state);
    a2dp_sink.set_on_audio_state_changed(on_audio_state);
}

void bt_sink_start(void) {
    a2dp_sink.start(BT_DEVICE_NAME);
    console_printf("[BT] Sichtbar als \"%s\"\n", BT_DEVICE_NAME);
}

void bt_sink_stop(void) {
    a2dp_sink.end();        
}

void bt_sink_set_output_enabled(bool enabled) {
    s_output_enabled = enabled;
}

void bt_sink_disconnect(void) {
    a2dp_sink.disconnect();
}

void bt_sink_make_discoverable(void) {
    a2dp_sink.set_discoverability(ESP_BT_GENERAL_DISCOVERABLE);
    console_printf("[BT] Sichtbar gemacht\n");
}

const char *bt_sink_state_name(void) {
    return a2dp_sink.to_str(a2dp_sink.get_connection_state());
}
