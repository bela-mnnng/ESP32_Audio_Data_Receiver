#pragma once

#include "spotify_client.h"

// Mögliche Betriebszustände des Spotify Metadata Service.
enum class SpotifyMetadataServiceStatus
{
    WaitingForCredentials,
    WaitingForWifi,
    WaitingForTime,
    RefreshingToken,
    FetchingMetadata,
    Ready,
    NoPlayback,
    RateLimited,
    ReauthorizationRequired,
    Error
};

// Initialisiert den Service und startet die Hintergrundaufgabe.
bool spotify_metadata_service_init();

// Übernimmt neu empfangene Spotify-Zugangsdaten.
void spotify_metadata_service_update();

// Übergibt aktuelle Metadaten und den Betriebszustand.
bool spotify_metadata_service_get_snapshot(
    SpotifyMetadata &metadata,
    SpotifyMetadataServiceStatus &status
);