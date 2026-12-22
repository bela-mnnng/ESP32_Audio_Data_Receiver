#include <ArduinoJson.h>    // Verarbeitung von JSON-Daten
#include <cstring>         // Vergleich von Zeichenketten
#include "spotify_client.h"

// Wandelt die Spotify-API-Antwort in Metadaten um.
bool spotify_metadata_parse(const char *json,
                            SpotifyMetadata &metadata)
{
    // Setzt die bisherigen Metadaten zurück.
    metadata = SpotifyMetadata{};

    // Prüft, ob JSON-Daten übergeben wurden.
    if (json == nullptr)
    {
        return false;
    }

    // Liest die JSON-Daten ein.
    JsonDocument doc;

    if (deserializeJson(doc, json) || !doc.is<JsonObject>())
    {
        return false;
    }

    // Prüft, ob der aktuelle Inhalt ein Musiktitel ist.
    const char *type = doc["currently_playing_type"] | "";

    if (std::strcmp(type, "track") != 0)
    {
        return true;
    }

    // Prüft, ob Titelinformationen vorhanden sind.
    JsonObjectConst item = doc["item"].as<JsonObjectConst>();

    if (item.isNull())
    {
        return true;
    }

    // Liest Wiedergabestatus, Titel und Album aus.
    metadata.has_track = true;
    metadata.is_playing = doc["is_playing"] | false;
    metadata.title = item["name"] | "";
    metadata.album = item["album"]["name"] | "";

    // Liest alle beteiligten Interpreten aus.
    for (JsonVariantConst artist :
         item["artists"].as<JsonArrayConst>())
    {
        const char *name = artist["name"] | "";

        if (name[0] == '\0')
        {
            continue;
        }

        if (!metadata.artist.empty())
        {
            metadata.artist += ", ";
        }

        metadata.artist += name;
    }

    // Liest die URL des ersten Albumcovers aus.
    metadata.cover_url = item["album"]["images"][0]["url"] | "";

    return true;
}