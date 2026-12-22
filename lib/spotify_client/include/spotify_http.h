#pragma once

#include <stdint.h>
#include "spotify_client.h"
#include "spotify_auth.h"  // Zugriff auf die Token-Datenstruktur

// Mögliche Ergebnisse einer Spotify-API-Abfrage.
enum class SpotifyHttpStatus
{
    Success,
    NoContent,
    InvalidArgument,
    NoWifi,
    Unauthorized,
    Forbidden,
    RateLimited,
    NetworkError,
    HttpError,
    ParseError,
    ReauthorizationRequired,  // Spotify-Anmeldung erneut erforderlich
};

// Enthält das Ergebnis der HTTPS-Anfrage.
struct SpotifyHttpResult
{
    SpotifyHttpStatus status;
    int http_code;
    uint32_t retry_after_seconds;
};

// Ruft aktuelle Wiedergabedaten über HTTPS ab.
SpotifyHttpResult spotify_metadata_fetch(
    const char *access_token,
    const char *ca_certificate,
    SpotifyMetadata &metadata
);

// Fordert mithilfe des Refresh Tokens einen neuen Access Token an.
SpotifyHttpResult spotify_auth_refresh(
    const char *client_id,
    const char *ca_certificate,
    SpotifyTokens &tokens
);