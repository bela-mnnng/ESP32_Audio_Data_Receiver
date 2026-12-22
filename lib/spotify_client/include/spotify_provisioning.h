#pragma once

#include <string>

// Enthält die vom PC übertragenen Spotify-Zugangsdaten.
struct SpotifyProvisioning
{
    std::string client_id;
    std::string refresh_token;
};

// Verarbeitet die vom PC empfangenen Konfigurationsdaten.
bool spotify_provisioning_parse(
    const char *json,
    SpotifyProvisioning &config
);

// Mögliche Zustände beim Empfang der Zugangsdaten.
enum class SpotifyProvisioningResult
{
    NotReceiving,
    Receiving,
    Accepted,
    Rejected
};

// Startet den Empfangsmodus für Spotify-Zugangsdaten.
void spotify_provisioning_begin();

// Verarbeitet ein empfangenes Zeichen.
SpotifyProvisioningResult spotify_provisioning_receive(char c);

// Übergibt erfolgreich empfangene Zugangsdaten.
bool spotify_provisioning_take(SpotifyProvisioning &config);