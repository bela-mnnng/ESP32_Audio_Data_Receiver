#include <Arduino.h>
#include "mode_controller.h"
#include "serial_console.h"

#define MODE_QUEUE_LENGTH 16

static QueueHandle_t s_queue = nullptr;
static volatile uint32_t s_dropped = 0;    // Ereignisse, die nicht in die Queue passten
static uint32_t s_dropped_reported = 0;

void mode_controller_init(void) {
    if (s_queue == nullptr) {
        s_queue = xQueueCreate(MODE_QUEUE_LENGTH, sizeof(app_event_t));
    }
}

// Läuft im Task der meldenden Komponente (z. B. Bluetooth-Task): nur einreihen, nie warten.
void mode_controller_post(app_event_t event) {
    if (s_queue == nullptr || xQueueSend(s_queue, &event, 0) != pdTRUE) {
        s_dropped = s_dropped + 1;   // "++" auf volatile ist in C++20 veraltet
    }
}

void mode_controller_update(void) {
    app_event_t event;
    while (s_queue != nullptr && xQueueReceive(s_queue, &event, 0) == pdTRUE) {
        mode_fsm_handle_event(event, millis());
    }
    mode_fsm_tick(millis());

    if (s_dropped != s_dropped_reported) {
        s_dropped_reported = s_dropped;
        console_printf("mode_controller: %u Ereignisse verworfen (Queue voll)\n",
                      (unsigned)s_dropped_reported);
    }
}

app_mode_t mode_controller_get_mode(void) {
    return mode_fsm_get_mode();
}
