#include <Arduino.h>
#include "AudioTools.h"             // vor BluetoothA2DPSink.h, aktiviert die AudioTools-Ausgabe
#include "BluetoothA2DPSink.h"
#include "bt_sink.h"
#include "audio_output.h"

// Genau EIN Sink-Objekt für das ganze Programm. "static" heißt: lebt so lange
// wie das Programm, ist aber nur in dieser Datei sichtbar.
static BluetoothA2DPSink a2dp_sink;

static app_event_cb_t s_event_cb = nullptr;      // hierüber Ereignisse an den mode_controller melden
static volatile uint32_t s_last_bt_data_ms = 0;  // Zeitpunkt des letzten Audiopakets

// Läuft im Bluetooth-Task: nur kurz etwas merken, kein Serial.print(), kein delay().
static void on_data(void) {
    s_last_bt_data_ms = millis();
}

// Läuft im Bluetooth-Task: PCM-Daten direkt an die Audioausgabe weiterreichen.
// Signatur genau so, wie die Bibliothek sie erwartet: (const uint8_t*, uint32_t).
// Kommt über set_raw_stream_reader, also OHNE Software-Lautstärke der Bibliothek:
// Die Lautstärke regelt allein der Codec (siehe on_volume_change).
static void bluetooth_audio_stream(const uint8_t *data, uint32_t len) {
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
}

void bt_sink_start(void) {
    a2dp_sink.start(BT_DEVICE_NAME);
}

void bt_sink_stop(void) {
    a2dp_sink.end();        
}



