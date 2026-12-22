#include "spotify_http.h"


// Netzwerkcode wird nur für den ESP32 kompiliert.
#ifdef ARDUINO_ARCH_ESP32
#include <ArduinoJson.h>  // Verarbeitung von Spotify-Fehlermeldungen
#include <cstring>       // Vergleich von Zeichenketten

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

// Spotify-Endpunkt für aktuelle Wiedergabedaten.
static constexpr const char *SPOTIFY_URL =
    "https://api.spotify.com/v1/me/player/currently-playing";

// Ruft die aktuellen Spotify-Metadaten ab.
SpotifyHttpResult spotify_metadata_fetch(
    const char *access_token,
    const char *ca_certificate,
    SpotifyMetadata &metadata)
{
    // Überprüft die übergebenen Zugangsdaten.
    if (!access_token || !access_token[0] ||
        !ca_certificate || !ca_certificate[0])
    {
        return {SpotifyHttpStatus::InvalidArgument, 0, 0};
    }

    // Prüft, ob eine WLAN-Verbindung besteht.
    if (WiFi.status() != WL_CONNECTED)
    {
        return {SpotifyHttpStatus::NoWifi, 0, 0};
    }

    // Erstellt eine verschlüsselte Verbindung.
    WiFiClientSecure client;
    client.setCACert(ca_certificate);

    // Bereitet die HTTPS-Anfrage vor.
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(5000);

    if (!http.begin(client, SPOTIFY_URL))
    {
        return {SpotifyHttpStatus::NetworkError, 0, 0};
    }

    // Fügt den Access Token zur Autorisierung hinzu.
    http.addHeader("Authorization",
                   String("Bearer ") + access_token);

    // Bereitet das Auslesen der Wartezeit bei API-Limits vor.
    const char *headers[] = {"Retry-After"};
    http.collectHeaders(headers, 1);

    // Sendet die GET-Anfrage an Spotify.
    int code = http.GET();

    SpotifyHttpResult result = {
        SpotifyHttpStatus::HttpError, code, 0
    };

    // Wertet die Antwort des Servers aus.
    if (code == 200)
    {
        String json = http.getString();
        SpotifyMetadata received;

        if (spotify_metadata_parse(json.c_str(), received))
        {
            metadata = received;
            result.status = SpotifyHttpStatus::Success;
        }
        else
        {
            result.status = SpotifyHttpStatus::ParseError;
        }
    }
    else if (code == 204)
    {
        // Es sind keine Wiedergabedaten vorhanden.
        metadata = SpotifyMetadata{};
        result.status = SpotifyHttpStatus::NoContent;
    }
    else if (code == 401)
    {
        result.status = SpotifyHttpStatus::Unauthorized;
    }
    else if (code == 403)
    {
        result.status = SpotifyHttpStatus::Forbidden;
    }
    else if (code == 429)
    {
        // Liest die empfohlene Wartezeit aus.
        long retry = http.header("Retry-After").toInt();

        result.retry_after_seconds = retry > 0 ? retry : 0;
        result.status = SpotifyHttpStatus::RateLimited;
    }
    else if (code < 0)
    {
        result.status = SpotifyHttpStatus::NetworkError;
    }

    // Beendet die HTTPS-Verbindung.
    http.end();

    return result;
}

// Codiert Sonderzeichen für HTTP-Formulardaten.
static String spotify_form_encode(const char *text)
{
    String encoded;
    const char hex[] = "0123456789ABCDEF";

    while (*text)
    {
        uint8_t c = static_cast<uint8_t>(*text++);

        // Buchstaben, Zahlen und erlaubte Zeichen bleiben unverändert.
        if ((c >= 'A' && c <= 'Z') ||
            (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~')
        {
            encoded += static_cast<char>(c);
        }
        else
        {
            // Wandelt Sonderzeichen in Prozentcodierung um.
            encoded += '%';
            encoded += hex[c >> 4];
            encoded += hex[c & 0x0F];
        }
    }

    return encoded;
}
#endif