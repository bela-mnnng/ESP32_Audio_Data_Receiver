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

// Gibt einen Text auf maximal zwei Displayzeilen aus.
static void draw_text_two_lines(const char *text, int16_t y)
{
    constexpr size_t chars_per_line = 21;
    constexpr size_t max_chars = 42;

    char buffer[max_chars + 1] = {};
    size_t length = 0;
    bool truncated = false;

    if (text == nullptr || text[0] == '\0')
    {
        text = "-";
    }

    // Bereitet den Text für die OLED-Standardschrift auf.
    for (const unsigned char *p =
             reinterpret_cast<const unsigned char *>(text);
         *p; ++p)
    {
        // Überspringt UTF-8-Folgebytes.
        if ((*p & 0xC0) == 0x80)
        {
            continue;
        }

        if (length >= max_chars)
        {
            truncated = true;
            break;
        }

        // Ersetzt nicht unterstützte Sonderzeichen.
        buffer[length++] =
            (*p >= 32 && *p <= 126) ? *p : '?';
    }

    // Kennzeichnet abgeschnittene Texte mit drei Punkten.
    if (truncated)
    {
        buffer[max_chars - 3] = '.';
        buffer[max_chars - 2] = '.';
        buffer[max_chars - 1] = '.';
    }

    // Verteilt den Text auf maximal zwei Zeilen.
    for (size_t i = 0; i < length; ++i)
    {
        if (i % chars_per_line == 0)
        {
            s_display->setCursor(
                0, y + (i / chars_per_line) * 8);
        }

        s_display->write(static_cast<uint8_t>(buffer[i]));
    }
}

// Zeigt die aktuellen Spotify-Wiedergabeinformationen an.
void display_manager_show_spotify(
    const char *title,
    const char *artist,
    bool is_playing)
{
    // Prüft, ob das Display initialisiert wurde.
    if (s_display == nullptr)
    {
        return;
    }

    // Bereitet den Bildspeicher vor.
    s_display->clearDisplay();
    s_display->setTextSize(1);
    s_display->setTextColor(SSD1306_WHITE);
    s_display->setTextWrap(false);

    // Zeigt Spotify und den Wiedergabestatus an.
    s_display->setCursor(0, 0);
    s_display->print("SPOTIFY");

    s_display->setCursor(92, 0);
    s_display->print(is_playing ? "PLAY" : "PAUSE");

    // Trennt die Kopfzeile von den Songinformationen.
    s_display->drawFastHLine(0, 10, DISPLAY_WIDTH, SSD1306_WHITE);

    // Zeigt den Songtitel auf maximal zwei Zeilen an.
    s_display->setCursor(0, 12);
    s_display->print("Titel:");

    draw_text_two_lines(title, 20);

    // Zeigt den Interpreten auf maximal zwei Zeilen an.
    s_display->setCursor(0, 38);
    s_display->print("Interpret:");

    draw_text_two_lines(artist, 46);

    // Stellt den normalen Zeilenumbruch wieder her.
    s_display->setTextWrap(true);

    // Überträgt den Bildspeicher auf das OLED.
    s_display->display();
}

// Gibt an, ob das OLED für Ausgaben bereit ist.
bool display_manager_is_ready()
{
    return s_display != nullptr;
}