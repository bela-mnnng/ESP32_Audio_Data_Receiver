#include <ArduinoJson.h>   // Verarbeitung der JSON-Daten
#include <cstring>         // Bestimmung der Zeichenkettenlänge
#include "spotify_provisioning.h"
#include <utility>  // Übergabe der empfangenen Konfiguration

// Maximale Eingabegrößen zum Schutz des Arbeitsspeichers.
static constexpr size_t MAX_JSON_LEN = 4096;
static constexpr size_t MAX_CLIENT_ID_LEN = 128;
static constexpr size_t MAX_REFRESH_TOKEN_LEN = 2048;

// Verarbeitet die vom PC übertragenen Spotify-Zugangsdaten.
bool spotify_provisioning_parse(
    const char *json,
    SpotifyProvisioning &config)
{
    // Prüft, ob die Eingabedaten vorhanden und nicht zu groß sind.
    if (json == nullptr ||
        std::strlen(json) > MAX_JSON_LEN)
    {
        return false;
    }

    // Liest die empfangenen JSON-Daten ein.
    JsonDocument doc;

    if (deserializeJson(doc, json) || !doc.is<JsonObject>())
    {
        return false;
    }

    // Liest die Client ID und den Refresh Token aus.
    const char *client_id = doc["client_id"] | "";
    const char *refresh_token = doc["refresh_token"] | "";

    // Prüft, ob beide Zugangsdaten vorhanden sind.
    if (client_id[0] == '\0' || refresh_token[0] == '\0')
    {
        return false;
    }

    // Prüft die maximale Länge der Zugangsdaten.
    if (std::strlen(client_id) > MAX_CLIENT_ID_LEN ||
        std::strlen(refresh_token) > MAX_REFRESH_TOKEN_LEN)
    {
        return false;
    }

    // Übernimmt ausschließlich erfolgreich geprüfte Zugangsdaten.
    config.client_id = client_id;
    config.refresh_token = refresh_token;

    return true;
}

// Empfangspuffer und Zustand der seriellen Übertragung.
static char s_rx_buffer[MAX_JSON_LEN + 1] = {};
static size_t s_rx_length = 0;
static bool s_receiving = false;
static bool s_overflow = false;

// Speichert erfolgreich empfangene Zugangsdaten im RAM.
static SpotifyProvisioning s_pending_config;
static bool s_config_available = false;

// Startet den Empfang einer neuen Konfiguration.
void spotify_provisioning_begin()
{
    std::memset(s_rx_buffer, 0, sizeof(s_rx_buffer));
    s_rx_length = 0;
    s_overflow = false;
    s_receiving = true;
}

// Verarbeitet die über USB empfangenen Zeichen.
SpotifyProvisioningResult spotify_provisioning_receive(char c)
{
    // Außerhalb des Empfangsmodus werden keine Zeichen verarbeitet.
    if (!s_receiving)
    {
        return SpotifyProvisioningResult::NotReceiving;
    }

    // Ignoriert das Wagenrücklaufzeichen.
    if (c == '\r')
    {
        return SpotifyProvisioningResult::Receiving;
    }

    // Erkennt das Ende einer JSON-Nachricht.
    if (c == '\n')
    {
        // Ignoriert leere Zeilen vor der Nachricht.
        if (s_rx_length == 0 && !s_overflow)
        {
            return SpotifyProvisioningResult::Receiving;
        }

        s_receiving = false;
        s_rx_buffer[s_rx_length] = '\0';

        SpotifyProvisioning received;

        // Prüft und verarbeitet die vollständige Nachricht.
        bool valid = !s_overflow &&
            spotify_provisioning_parse(s_rx_buffer, received);

        // Löscht die empfangenen Rohdaten aus dem Puffer.
        std::memset(s_rx_buffer, 0, sizeof(s_rx_buffer));
        s_rx_length = 0;

        if (valid)
        {
            s_pending_config = std::move(received);
            s_config_available = true;

            return SpotifyProvisioningResult::Accepted;
        }

        return SpotifyProvisioningResult::Rejected;
    }

    // Verhindert einen Pufferüberlauf.
    if (s_rx_length >= MAX_JSON_LEN || c == '\0')
    {
        s_overflow = true;
    }

    // Speichert das Zeichen nur bei gültiger Eingabegröße.
    if (!s_overflow)
    {
        s_rx_buffer[s_rx_length++] = c;
    }

    return SpotifyProvisioningResult::Receiving;
}

// Übergibt die empfangene Konfiguration an das Hauptprogramm.
bool spotify_provisioning_take(SpotifyProvisioning &config)
{
    // Prüft, ob neue Zugangsdaten vorliegen.
    if (!s_config_available)
    {
        return false;
    }

    // Übergibt die Daten und leert die Zwischenablage.
    config = std::move(s_pending_config);
    s_pending_config = SpotifyProvisioning{};
    s_config_available = false;

    return true;
}