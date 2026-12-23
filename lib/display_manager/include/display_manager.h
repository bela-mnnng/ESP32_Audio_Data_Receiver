#pragma once  // Verhindert mehrfaches Einbinden der Header-Datei

#include <Wire.h>  // Bibliothek für die I2C-Kommunikation

// Initialisiert das OLED-Display und gibt den Erfolgsstatus zurück.
bool display_manager_init(TwoWire &bus);

// Zeigt den übergebenen Text auf dem OLED-Display an.
void display_manager_show_text(const char *text);

// Zeigt Songtitel, Interpret und Wiedergabestatus an.
void display_manager_show_spotify(
    const char *title,
    const char *artist,
    bool is_playing
);

// Prüft, ob das OLED erfolgreich initialisiert wurde.
bool display_manager_is_ready();