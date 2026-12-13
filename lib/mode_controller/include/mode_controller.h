#pragma once
/*
 * mode_controller.h – Ereignis-Queue zwischen den Tasks und dem Zustandsautomaten
 *
 * Owner: Person A (Review durch Person B)
 * Die Komponenten von Person B binden diesen Header NICHT ein.
 * Sie melden Ereignisse über den app_event_cb_t, den main.cpp verdrahtet.
 * Beschreibung: docs/interfaces.md, Zustände: docs/uml/uml.md
 *
 * Die Entscheidungen trifft mode_fsm. Der mode_controller sorgt nur dafür,
 * dass Ereignisse aus beliebigen Tasks sicher in loop() ankommen.
 */
#include "app_events.h"
#include "mode_fsm.h"       // app_mode_t

/* In setup() VOR mode_fsm_init(): legt die Queue an. */
void mode_controller_init(void);

/*
 * Ereignis in die Queue legen. Passt auf app_event_cb_t.
 * Thread-sicher, blockiert nicht, aus jedem Task aufrufbar.
 */
void mode_controller_post(app_event_t event);

/* Aus loop() aufrufen. Gibt alle Ereignisse an mode_fsm weiter und ruft mode_fsm_tick(). */
void mode_controller_update(void);

app_mode_t mode_controller_get_mode(void);
