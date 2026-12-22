#include "spotify_time.h"

#ifdef ARDUINO_ARCH_ESP32

#include <Arduino.h>
#include <time.h>

// Startet die Synchronisation der Systemzeit über NTP.
void spotify_time_sync_start()
{
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
}

// Prüft, ob die Systemzeit einen plausiblen Wert erreicht hat.
bool spotify_time_is_valid()
{
    const time_t minimum_time = 1704067200;
    time_t now = time(nullptr);

    return now >= minimum_time;
}

#endif