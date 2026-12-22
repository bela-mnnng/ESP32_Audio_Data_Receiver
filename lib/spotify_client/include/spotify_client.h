/*Bündelt die Spotify-Metadaten: Titel, Interpret, Album und Cover-URL.
    has_track kennzeichnet vorhandene Titelinformationen,
    is_playing unterscheidet laufende Wiedergabe und Pause.
    Der JSON-Parser füllt diese Struktur, damit die Daten später
    gesammelt an die Displayanzeige übergeben werden können.
*/

#pragma once

#include <string>

// Informationen über den aktuellen Spotify-Musiktitel.
struct SpotifyMetadata {
    bool has_track = false;
    bool is_playing = false;

    std::string title;
    std::string artist;
    std::string album;
    std::string cover_url;
};

// Wandelt Spotify-JSON-Daten in die Metadatenstruktur um.
bool spotify_metadata_parse(const char *json,
                            SpotifyMetadata &metadata);

