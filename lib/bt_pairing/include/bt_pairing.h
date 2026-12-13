#pragma once
/*
 * bt_pairing.h – Taster KEY1 für das Bluetooth-Pairing
 *
 * Owner: Person A
 * Warum es den Taster gibt: WLAN und Bluetooth teilen sich beim ESP32 den
 * Funk. Solange WLAN verbunden ist, findet ein Smartphone den Adapter nicht.
 * Ein Druck auf KEY1 meldet EVT_BT_PAIRING; mode_fsm schaltet dann WLAN für
 * MODE_FSM_BT_PAIRING_MS ab (Zustand BT_PAIRING).
 */
#include <stdbool.h>
#include "app_events.h"

/* Einmal beim Start (über mode_fsm_init). Über cb kommt: EVT_BT_PAIRING */
void bt_pairing_init(app_event_cb_t cb);

/* Aus loop() aufrufen: fragt den Taster ab und entprellt ihn. Blockiert nie. */
void bt_pairing_update(void);

/* LED D5 schalten. Das Blinken steuert mode_fsm. */
void bt_pairing_set_led(bool on);
