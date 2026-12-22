#pragma once  // Verhindert mehrfaches Einbinden der Header-Datei

#include <Wire.h>  // Bibliothek für die I2C-Kommunikation

// Initialisiert das OLED-Display und gibt den Erfolgsstatus zurück.
bool display_manager_init(TwoWire &bus);

// Zeigt den übergebenen Text auf dem OLED-Display an.
void display_manager_show_text(const char *text);