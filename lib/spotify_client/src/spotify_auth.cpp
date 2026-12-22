#include <ArduinoJson.h>   // Verarbeitung der JSON-Antwort
#include "spotify_auth.h"

// Verarbeitet die Token-Antwort von Spotify.
bool spotify_auth_parse_token_response(
    const char *json,
    SpotifyTokens &tokens,
    uint32_t now_ms)
{
    // Prüft, ob JSON-Daten vorhanden sind.
    if (json == nullptr)
    {
        return false;
    }

    // Liest die JSON-Antwort ein.
    JsonDocument doc;

    if (deserializeJson(doc, json) || !doc.is<JsonObject>())
    {
        return false;
    }

    // Liest die Tokens und die Gültigkeitsdauer aus.
    const char *access = doc["access_token"] | "";
    const char *refresh = doc["refresh_token"] | "";
    uint32_t expires = doc["expires_in"] | 0U;

    // Prüft die Gültigkeit der erhaltenen Daten.
    if (access[0] == '\0' ||
        expires == 0 ||
        expires > UINT32_MAX / 1000U)
    {
        return false;
    }

    // Ein Refresh Token muss neu oder bereits vorhanden sein.
    if (refresh[0] == '\0' && tokens.refresh_token.empty())
    {
        return false;
    }

    // Speichert den neuen Access Token.
    tokens.access_token = access;

    // Aktualisiert den Refresh Token, falls ein neuer geliefert wird.
    if (refresh[0] != '\0')
    {
        tokens.refresh_token = refresh;
    }

    // Speichert die Gültigkeitsdauer und den Empfangszeitpunkt.
    tokens.expires_in_seconds = expires;
    tokens.issued_at_ms = now_ms;

    return true;
}

// Prüft, ob ein neuer Access Token benötigt wird.
bool spotify_auth_needs_refresh(
    const SpotifyTokens &tokens,
    uint32_t now_ms)
{
    // Ein fehlender oder ungültiger Token muss erneuert werden.
    if (tokens.access_token.empty() ||
        tokens.expires_in_seconds == 0 ||
        tokens.expires_in_seconds > UINT32_MAX / 1000U)
    {
        return true;
    }

    // Berechnet die Gültigkeitsdauer in Millisekunden.
    uint32_t lifetime_ms = tokens.expires_in_seconds * 1000U;

    // Berechnet die verstrichene Zeit seit dem Empfang.
    uint32_t elapsed_ms = now_ms - tokens.issued_at_ms;

    // Erneuert den Token 60 Sekunden vor dem Ablauf.
    const uint32_t reserve_ms = 60000;

    return lifetime_ms <= reserve_ms ||
           elapsed_ms >= lifetime_ms - reserve_ms;
}