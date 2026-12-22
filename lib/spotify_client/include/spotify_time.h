#pragma once

// Startet die Zeitsynchronisation über NTP.
void spotify_time_sync_start();

// Prüft, ob die Systemzeit plausibel ist.
bool spotify_time_is_valid();