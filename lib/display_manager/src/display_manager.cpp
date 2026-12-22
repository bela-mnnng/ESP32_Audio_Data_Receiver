#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "display_manager.h"

// Eigenschaften des OLED-Displays
static constexpr uint8_t DISPLAY_WIDTH = 128;
static constexpr uint8_t DISPLAY_HEIGHT = 64;
static constexpr uint8_t DISPLAY_ADDRESS = 0x3C;

// Zeiger auf das initialisierte Display
static Adafruit_SSD1306 *s_display = nullptr;

// Initialisiert das OLED-Display.
bool display_manager_init(TwoWire &bus)
{
    // Erstellt das Display-Objekt ohne separaten Reset-Pin.
    static Adafruit_SSD1306 oled(
        DISPLAY_WIDTH, DISPLAY_HEIGHT, &bus, -1
    );

    // Prüft, ob das Display über I2C erreichbar ist.
    bus.beginTransmission(DISPLAY_ADDRESS);

    if (bus.endTransmission() != 0)
    {
        Serial.println("OLED-Display nicht gefunden.");
        return false;
    }

    // Initialisiert das Display, ohne den I2C-Bus neu zu starten.
    if (!oled.begin(SSD1306_SWITCHCAPVCC,
                    DISPLAY_ADDRESS, false, false))
    {
        Serial.println("Display-Initialisierung fehlgeschlagen.");
        return false;
    }

    // Speichert das initialisierte Display.
    s_display = &oled;

    // Löscht den Displayinhalt.
    s_display->clearDisplay();
    s_display->display();

    Serial.println("OLED-Display initialisiert.");
    return true;
}

// Gibt einen Text auf dem OLED-Display aus.
void display_manager_show_text(const char *text)
{
    // Prüft, ob das Display initialisiert wurde.
    if (s_display == nullptr || text == nullptr)
    {
        return;
    }

    // Löscht den bisherigen Displayinhalt.
    s_display->clearDisplay();

    // Legt Schriftgröße und Schriftfarbe fest.
    s_display->setTextSize(1);
    s_display->setTextColor(SSD1306_WHITE);

    // Setzt die Textposition auf die linke obere Ecke.
    s_display->setCursor(0, 0);

    // Schreibt den Text in den Bildspeicher.
    s_display->println(text);

    // Überträgt den Bildspeicher auf das Display.
    s_display->display();
}