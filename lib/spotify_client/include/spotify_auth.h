#pragma once

#include <string>
#include <stdint.h>

// Speichert die Spotify-Zugriffsdaten und deren Gültigkeit.
struct SpotifyTokens
{
    std::string access_token;
    std::string refresh_token;

    uint32_t expires_in_seconds = 0;
    uint32_t issued_at_ms = 0;
};

// Verarbeitet die JSON-Antwort mit den Spotify-Tokens.
bool spotify_auth_parse_token_response(
    const char *json,
    SpotifyTokens &tokens,
    uint32_t now_ms
);

// Prüft, ob der Access Token erneuert werden muss.
bool spotify_auth_needs_refresh(
    const SpotifyTokens &tokens,
    uint32_t now_ms
);