#include <stddef.h>
#include <stdio.h>
#include "mode_fsm.h"

static const mode_fsm_ops_t *s_ops = NULL;
static app_mode_t s_mode = MODE_BOOT;

static bool     s_retry_active   = false;   /* Retry-Timer in IDLE läuft */
static uint32_t s_retry_start_ms = 0;
static uint32_t s_error_start_ms = 0;
static bool     s_wifi_disabled  = false;   /* "wlan aus": keine Verbindungsversuche */
static uint32_t s_pairing_start_ms = 0;     /* Beginn von MODE_BT_PAIRING */
static bool     s_led_on         = false;

/* ------------------------------------------------------------------ */
/* Hilfsfunktionen                                                     */
/* ------------------------------------------------------------------ */

static void log_text(const char *text) {
    if (s_ops != NULL && s_ops->log != NULL) {
        s_ops->log(text);
    }
}

/* Zustand wechseln und den Übergang loggen: "ALT --grund--> NEU" */
static void enter(app_mode_t next, const char *reason) {
    char line[96];
    snprintf(line, sizeof line, "FSM: %s --%s--> %s",
             mode_fsm_mode_name(s_mode), reason, mode_fsm_mode_name(next));
    log_text(line);
    s_mode = next;
}

static void retry_timer_start(uint32_t now_ms) {
    s_retry_active   = true;
    s_retry_start_ms = now_ms;
}

static void retry_timer_stop(void) {
    s_retry_active = false;
}

/* In diesen Zuständen läuft spotify_connect. */
static bool spotify_running(app_mode_t mode) {
    return mode == MODE_WLAN_BEREIT || mode == MODE_WLAN_STREAMING;
}

/* Zustände des WLAN-Zweigs (inklusive IDLE = WLAN-Zweig ohne Verbindung). */
static bool wifi_branch(app_mode_t mode) {
    return mode == MODE_WLAN_VERBINDEN || mode == MODE_WLAN_BEREIT ||
           mode == MODE_WLAN_STREAMING || mode == MODE_IDLE;
}

/* In diesen Zuständen nimmt Bluetooth Verbindungen an (Oberzustand BT_SICHTBAR in uml.md).
 * Hinweis: Bei aktivem WLAN findet das Smartphone den ESP32 in der Praxis nicht,
 * dafür gibt es MODE_BT_PAIRING. */
static bool bt_visible(app_mode_t mode) {
    return wifi_branch(mode) || mode == MODE_BT_PAIRING;
}

/* WLAN-Zweig verlassen: alles anhalten, was dort läuft. */
static void stop_wifi_branch(void) {
    retry_timer_stop();
    if (spotify_running(s_mode)) {
        s_ops->spotify_stop();       /* garantiert: keine audio_output_write() mehr */
    }
    s_ops->audio_stop();
    s_ops->wifi_stop();
}

/* Zurück in den WLAN-Zweig: verbinden, oder nach "wlan aus" in IDLE bleiben. */
static void resume_wifi_branch(const char *reason) {
    if (s_wifi_disabled) {
        enter(MODE_IDLE, reason);    /* ohne Retry-Timer */
    } else {
        s_ops->wifi_start();
        enter(MODE_WLAN_VERBINDEN, reason);
    }
}

/* LED nur bei Änderung schalten. */
static void set_led(bool on) {
    if (on != s_led_on) {
        s_led_on = on;
        s_ops->pairing_led(on);
    }
}

/* WLAN verloren: Spotify anhalten und sofort neu verbinden.
 * Bluetooth bleibt dabei unangetastet, also weiter sichtbar. */
static void reconnect_after_wifi_lost(app_event_t event) {
    s_ops->spotify_stop();
    s_ops->audio_stop();
    s_ops->wifi_start();
    enter(MODE_WLAN_VERBINDEN, mode_fsm_event_name(event));
}

/* ------------------------------------------------------------------ */
/* Öffentliche Funktionen                                              */
/* ------------------------------------------------------------------ */

void mode_fsm_init(const mode_fsm_ops_t *ops, uint32_t now_ms) {
    s_ops  = ops;
    s_mode = MODE_BOOT;
    s_wifi_disabled = false;
    retry_timer_stop();

    if (!s_ops->audio_init()) {
        s_error_start_ms = now_ms;
        enter(MODE_ERROR, "audio_init fehlgeschlagen");
        return;
    }

    s_ops->bt_init(s_ops->post);
    s_ops->wifi_init(s_ops->post);
    s_ops->spotify_init(s_ops->post);
    s_ops->pairing_init(s_ops->post);
    s_led_on = true;
    set_led(false);                  /* definierter Startzustand */

    s_ops->bt_set_output(false);     /* Bluetooth-Audio erst nach EVT_BT_CONNECTED durchlassen */
    s_ops->bt_start();
    s_ops->wifi_start();
    enter(MODE_WLAN_VERBINDEN, "init ok");
}

void mode_fsm_handle_event(app_event_t event, uint32_t now_ms) {
    if (s_ops == NULL) {
        return;                      /* mode_fsm_init() noch nicht aufgerufen */
    }

    /* Bluetooth hat Vorrang: gilt in allen Zuständen, in denen BT sichtbar ist. */
    if (event == EVT_BT_CONNECTED && bt_visible(s_mode)) {
        stop_wifi_branch();          /* in BT_PAIRING ist WLAN schon aus, stop() ist dann harmlos */
        s_ops->bt_set_output(true);  /* erst jetzt darf Bluetooth schreiben */
        enter(MODE_BT_STREAMING, mode_fsm_event_name(event));
        return;
    }

    /* Von Hand: WLAN aus. Bluetooth bleibt sichtbar, es gibt keine neuen Versuche. */
    if (event == EVT_WIFI_DISABLE && !s_wifi_disabled) {
        s_wifi_disabled = true;
        if (wifi_branch(s_mode)) {
            stop_wifi_branch();
            enter(MODE_IDLE, mode_fsm_event_name(event));
        }
        return;                      /* in BT_STREAMING/BT_PAIRING ist WLAN schon aus, nur merken */
    }

    /* Von Hand: WLAN wieder erlauben. */
    if (event == EVT_WIFI_ENABLE && s_wifi_disabled) {
        s_wifi_disabled = false;
        if (s_mode == MODE_IDLE) {
            retry_timer_stop();
            s_ops->wifi_start();
            enter(MODE_WLAN_VERBINDEN, mode_fsm_event_name(event));
        }
        return;                      /* in BT_STREAMING/BT_PAIRING: WLAN startet danach */
    }

    /* Taster KEY1: WLAN für MODE_FSM_BT_PAIRING_MS aus, damit das Smartphone koppeln kann. */
    if (event == EVT_BT_PAIRING) {
        if (wifi_branch(s_mode)) {
            stop_wifi_branch();
            s_pairing_start_ms = now_ms;
            enter(MODE_BT_PAIRING, mode_fsm_event_name(event));
        } else if (s_mode == MODE_BT_PAIRING) {
            s_pairing_start_ms = now_ms;          /* nochmal gedrückt: Zeit verlängern */
            log_text("FSM: Pairing verlaengert");
        }
        return;                      /* in BT_STREAMING schon verbunden: ignorieren */
    }

    switch (s_mode) {
    case MODE_WLAN_VERBINDEN:
        if (event == EVT_WIFI_CONNECTED) {
            s_ops->spotify_start();
            enter(MODE_WLAN_BEREIT, mode_fsm_event_name(event));
        } else if (event == EVT_WIFI_CONNECT_FAILED || event == EVT_WIFI_LOST) {
            retry_timer_start(now_ms);
            enter(MODE_IDLE, mode_fsm_event_name(event));
        }
        break;

    case MODE_IDLE:
        if (event == EVT_RETRY_TIMER) {
            retry_timer_stop();
            s_ops->wifi_start();
            enter(MODE_WLAN_VERBINDEN, mode_fsm_event_name(event));
        }
        break;

    case MODE_WLAN_BEREIT:
        if (event == EVT_SPOTIFY_PLAYBACK_STARTED) {
            enter(MODE_WLAN_STREAMING, mode_fsm_event_name(event));
        } else if (event == EVT_WIFI_LOST) {
            reconnect_after_wifi_lost(event);
        }
        break;

    case MODE_WLAN_STREAMING:
        if (event == EVT_SPOTIFY_PLAYBACK_STOPPED) {
            s_ops->audio_stop();
            enter(MODE_WLAN_BEREIT, mode_fsm_event_name(event));
        } else if (event == EVT_WIFI_LOST) {
            reconnect_after_wifi_lost(event);
        }
        break;

    case MODE_BT_STREAMING:
        if (event == EVT_BT_DISCONNECTED) {
            s_ops->bt_set_output(false);
            s_ops->audio_stop();
            resume_wifi_branch(mode_fsm_event_name(event));
        }
        break;

    case MODE_BOOT:
    case MODE_ERROR:
    default:
        break;                       /* hier werden keine Ereignisse verarbeitet */
    }
}

void mode_fsm_tick(uint32_t now_ms) {
    if (s_ops == NULL) {
        return;
    }
    /* Differenz statt Vergleich mit Endzeit: funktioniert auch beim millis()-Überlauf nach 49 Tagen. */
    if (s_mode == MODE_IDLE && s_retry_active &&
        (uint32_t)(now_ms - s_retry_start_ms) >= MODE_FSM_WIFI_RETRY_MS) {
        mode_fsm_handle_event(EVT_RETRY_TIMER, now_ms);
    }
    if (s_mode == MODE_BT_PAIRING &&
        (uint32_t)(now_ms - s_pairing_start_ms) >= MODE_FSM_BT_PAIRING_MS) {
        resume_wifi_branch("Pairing-Zeit abgelaufen");
    }
    /* LED: blinkt in BT_PAIRING, sonst aus. */
    if (s_mode == MODE_BT_PAIRING) {
        set_led(((now_ms - s_pairing_start_ms) / MODE_FSM_LED_BLINK_MS) % 2u == 0u);
    } else {
        set_led(false);
    }
    if (s_mode == MODE_ERROR &&
        (uint32_t)(now_ms - s_error_start_ms) >= MODE_FSM_ERROR_RESTART_MS) {
        log_text("FSM: Neustart");
        s_ops->restart();
    }
}

app_mode_t mode_fsm_get_mode(void) {
    return s_mode;
}

bool mode_fsm_wifi_disabled(void) {
    return s_wifi_disabled;
}

const char *mode_fsm_mode_name(app_mode_t mode) {
    switch (mode) {
    case MODE_BOOT:           return "BOOT";
    case MODE_ERROR:          return "ERROR";
    case MODE_WLAN_VERBINDEN: return "WLAN_VERBINDEN";
    case MODE_WLAN_BEREIT:    return "WLAN_BEREIT";
    case MODE_WLAN_STREAMING: return "WLAN_STREAMING";
    case MODE_IDLE:           return "IDLE";
    case MODE_BT_STREAMING:   return "BT_STREAMING";
    case MODE_BT_PAIRING:     return "BT_PAIRING";
    default:                  return "?";
    }
}

const char *mode_fsm_event_name(app_event_t event) {
    switch (event) {
    case EVT_BT_CONNECTED:             return "BT_CONNECTED";
    case EVT_BT_DISCONNECTED:          return "BT_DISCONNECTED";
    case EVT_WIFI_CONNECTED:           return "WIFI_CONNECTED";
    case EVT_WIFI_CONNECT_FAILED:      return "WIFI_CONNECT_FAILED";
    case EVT_WIFI_LOST:                return "WIFI_LOST";
    case EVT_SPOTIFY_PLAYBACK_STARTED: return "SPOTIFY_STARTED";
    case EVT_SPOTIFY_PLAYBACK_STOPPED: return "SPOTIFY_STOPPED";
    case EVT_RETRY_TIMER:              return "RETRY_TIMER";
    case EVT_WIFI_DISABLE:             return "WIFI_DISABLE";
    case EVT_WIFI_ENABLE:              return "WIFI_ENABLE";
    case EVT_BT_PAIRING:               return "BT_PAIRING";
    default:                           return "?";
    }
}
