#include <stdint.h>  // Definition ganzzahliger Datentypen

#pragma once

// I2C-Pinbelegung des OLED-Displays
constexpr int DISPLAY_SDA_PIN = 18;
constexpr int DISPLAY_SCL_PIN = 23;

// Taktfrequenz des Display-I2C-Busses in Hz
constexpr uint32_t DISPLAY_I2C_FREQ = 100000;

/*
 * board_pins.h – Pins des AI-Thinker ESP32 Audio Kit v2.2 (A221, Codec ES8388)
 *
 * Owner: gemeinsam
 * I2S- und I2C-Pins des Codecs stehen nicht hier: die kennt die Bibliothek
 * arduino-audio-driver (AudioKitEs8388V1, siehe audio_output.cpp).
 * Quelle: audio-driver/src/AudioBoards/AudioKitEs8388v1.h
 */

/* KEY1: Bluetooth-Pairing. Aktiv-low. GPIO 36 ist ein reiner Eingang ohne
 * internen Pull-up; der Pull-up sitzt auf der Platine. */
#define PIN_KEY_BT_PAIRING  36

/* LED D5: blinkt im Zustand BT_PAIRING. Leuchtet sie, wenn sie aus sein
 * sollte (und umgekehrt), LED_ACTIVE_LOW auf 1 setzen. */
#define PIN_LED_STATUS      22
#define LED_ACTIVE_LOW      0
