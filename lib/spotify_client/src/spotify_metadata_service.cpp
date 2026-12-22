#include "spotify_metadata_service.h"

#ifdef ARDUINO_ARCH_ESP32

#include <Arduino.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <utility>

#include "spotify_auth.h"
#include "spotify_http.h"
#include "spotify_provisioning.h"
#include "spotify_time.h"
#include "spotify_tls.h"
#include <esp_timer.h>  // Zeitmessung für Abfrageintervalle

// Schützt den gemeinsamen Speicher vor gleichzeitigem Zugriff.
static SemaphoreHandle_t s_mutex = nullptr;

// Speichert die aktuellen Spotify-Metadaten.
static SpotifyMetadata s_metadata;

// Speichert den aktuellen Betriebszustand.
static SpotifyMetadataServiceStatus s_status =
    SpotifyMetadataServiceStatus::WaitingForCredentials;

// Zwischenspeicher für neu empfangene Zugangsdaten.
static SpotifyProvisioning s_pending_config;
static bool s_config_pending = false;

// Verhindert die Veröffentlichung veralteter Abfrageergebnisse.
static uint32_t s_config_generation = 0;

// Übernimmt die vom PC empfangenen Spotify-Zugangsdaten.
void spotify_metadata_service_update()
{
    if (s_mutex == nullptr)
    {
        return;
    }

    SpotifyProvisioning config;

    if (!spotify_provisioning_take(config))
    {
        return;
    }

    // Übergibt die Zugangsdaten an die Hintergrundaufgabe.
    xSemaphoreTake(s_mutex, portMAX_DELAY);

    s_pending_config = std::move(config);
    s_config_pending = true;
    ++s_config_generation;

    // Entfernt die Metadaten einer vorherigen Anmeldung.
    s_metadata = SpotifyMetadata{};
    s_status = SpotifyMetadataServiceStatus::WaitingForWifi;

    xSemaphoreGive(s_mutex);
}

// Erstellt eine sichere Kopie der aktuellen Metadaten.
bool spotify_metadata_service_get_snapshot(
    SpotifyMetadata &metadata,
    SpotifyMetadataServiceStatus &status)
{
    if (s_mutex == nullptr)
    {
        return false;
    }

    xSemaphoreTake(s_mutex, portMAX_DELAY);

    metadata = s_metadata;
    status = s_status;

    xSemaphoreGive(s_mutex);

    return true;
}

// Übernimmt neu empfangene Zugangsdaten aus dem Zwischenspeicher.
static bool take_pending_config(
    SpotifyProvisioning &config,
    uint32_t &generation)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);

    bool available = s_config_pending;

    if (available)
    {
        config = std::move(s_pending_config);
        generation = s_config_generation;
        s_config_pending = false;
    }

    xSemaphoreGive(s_mutex);

    return available;
}

// Veröffentlicht aktuelle Metadaten und den Betriebszustand.
static void publish_snapshot(
    uint32_t generation,
    SpotifyMetadataServiceStatus status,
    const SpotifyMetadata &metadata = SpotifyMetadata{})
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);

    // Verhindert die Übernahme veralteter Abfrageergebnisse.
    if (generation == s_config_generation)
    {
        s_metadata = metadata;
        s_status = status;
    }

    xSemaphoreGive(s_mutex);
}

// Liefert die vergangene Betriebszeit in Millisekunden.
static uint64_t service_now_ms()
{
    return static_cast<uint64_t>(esp_timer_get_time()) / 1000ULL;
}

// Führt die Spotify-Kommunikation im Hintergrund aus.
static void spotify_metadata_worker(void *parameter)
{
    SpotifyTokens tokens;
    std::string client_id;

    uint32_t generation = 0;
    uint64_t next_request_ms = 0;
    uint64_t rate_limit_until_ms = 0;

    bool time_sync_started = false;
    bool reauthorization_required = false;
    bool retried_unauthorized = false;
    bool have_snapshot = false;

    for (;;)
    {
        // Verhindert eine dauerhafte CPU-Auslastung durch die Task.
        vTaskDelay(pdMS_TO_TICKS(250));

        SpotifyProvisioning config;

        // Übernimmt eine neue Spotify-Anmeldung.
        if (take_pending_config(config, generation))
        {
            client_id = std::move(config.client_id);

            tokens = SpotifyTokens{};
            tokens.refresh_token = std::move(config.refresh_token);

            reauthorization_required = false;
            retried_unauthorized = false;
            have_snapshot = false;
            next_request_ms = 0;
        }

        // Wartet auf die Zugangsdaten vom PC.
        if (client_id.empty() || tokens.refresh_token.empty())
        {
            publish_snapshot(generation,
                SpotifyMetadataServiceStatus::WaitingForCredentials);
            continue;
        }

        // Wartet auf eine erneute Spotify-Anmeldung.
        if (reauthorization_required)
        {
            publish_snapshot(generation,
                SpotifyMetadataServiceStatus::ReauthorizationRequired);
            continue;
        }

        // Wartet auf eine bestehende WLAN-Verbindung.
        if (WiFi.status() != WL_CONNECTED)
        {
            time_sync_started = false;
            have_snapshot = false;
            next_request_ms = 0;

            publish_snapshot(generation,
                SpotifyMetadataServiceStatus::WaitingForWifi);
            continue;
        }

        // Startet die Zeitsynchronisation nach dem WLAN-Aufbau.
        if (!time_sync_started)
        {
            spotify_time_sync_start();
            time_sync_started = true;
        }

        // Wartet auf eine gültige Uhrzeit für HTTPS.
        if (!spotify_time_is_valid())
        {
            have_snapshot = false;

            publish_snapshot(generation,
                SpotifyMetadataServiceStatus::WaitingForTime);
            continue;
        }

        // Beachtet die Wartezeit bei einer API-Begrenzung.
        if (service_now_ms() < rate_limit_until_ms)
        {
            publish_snapshot(generation,
                SpotifyMetadataServiceStatus::RateLimited);
            continue;
        }

        // Prüft, ob die nächste Abfrage fällig ist.
        if (service_now_ms() < next_request_ms)
        {
            continue;
        }

        SpotifyHttpResult result = {
            SpotifyHttpStatus::Success, 0, 0
        };

        // Prüft, ob der Access Token erneuert werden muss.
        bool refreshing =
            spotify_auth_needs_refresh(tokens, millis());

        if (refreshing)
        {
            if (!have_snapshot)
            {
                publish_snapshot(generation,
                    SpotifyMetadataServiceStatus::RefreshingToken);
            }

            result = spotify_auth_refresh(
                client_id.c_str(),
                SPOTIFY_ACCOUNTS_CA_CERT,
                tokens);
        }

        SpotifyMetadata metadata;

        // Ruft die Songdaten mit einem gültigen Access Token ab.
        if (result.status == SpotifyHttpStatus::Success)
        {
            refreshing = false;

            if (!have_snapshot)
            {
                publish_snapshot(generation,
                    SpotifyMetadataServiceStatus::FetchingMetadata);
            }

            result = spotify_metadata_fetch(
                tokens.access_token.c_str(),
                SPOTIFY_API_CA_CERT,
                metadata);
        }

        // Setzt das normale Abfrageintervall auf fünf Sekunden.
        next_request_ms = service_now_ms() + 5000ULL;

        // Veröffentlicht erfolgreich empfangene Songdaten.
        if (result.status == SpotifyHttpStatus::Success ||
            result.status == SpotifyHttpStatus::NoContent)
        {
            retried_unauthorized = false;
            have_snapshot = true;

            publish_snapshot(
                generation,
                metadata.has_track
                    ? SpotifyMetadataServiceStatus::Ready
                    : SpotifyMetadataServiceStatus::NoPlayback,
                metadata);

            continue;
        }

        have_snapshot = false;

        // Beachtet die von Spotify verlangte Wartezeit.
        if (result.status == SpotifyHttpStatus::RateLimited)
        {
            uint32_t seconds = result.retry_after_seconds > 0
                ? result.retry_after_seconds
                : 30;

            rate_limit_until_ms =
                service_now_ms() + seconds * 1000ULL;

            publish_snapshot(generation,
                SpotifyMetadataServiceStatus::RateLimited);
        }

        // Erkennt eine ungültige Spotify-Anmeldung.
        else if (
            result.status == SpotifyHttpStatus::ReauthorizationRequired ||
            (refreshing &&
             result.status == SpotifyHttpStatus::Unauthorized))
        {
            reauthorization_required = true;

            publish_snapshot(generation,
                SpotifyMetadataServiceStatus::ReauthorizationRequired);
        }

        // Versucht bei HTTP 401 einmalig eine Token-Erneuerung.
        else if (result.status == SpotifyHttpStatus::Unauthorized)
        {
            if (retried_unauthorized)
            {
                reauthorization_required = true;

                publish_snapshot(generation,
                    SpotifyMetadataServiceStatus::ReauthorizationRequired);
            }
            else
            {
                tokens.access_token.clear();
                retried_unauthorized = true;

                publish_snapshot(generation,
                    SpotifyMetadataServiceStatus::RefreshingToken);
            }
        }

        // Wartet bei sonstigen Fehlern vor einem erneuten Versuch.
        else
        {
            next_request_ms = service_now_ms() + 10000ULL;

            publish_snapshot(generation,
                SpotifyMetadataServiceStatus::Error);
        }
    }
}

// Initialisiert den Mutex und startet die Hintergrundaufgabe.
bool spotify_metadata_service_init()
{
    if (s_mutex != nullptr)
    {
        return true;
    }

    s_mutex = xSemaphoreCreateMutex();

    if (s_mutex == nullptr)
    {
        return false;
    }

    // Erstellt eine FreeRTOS-Task mit niedriger Priorität.
    if (xTaskCreate(
            spotify_metadata_worker,
            "spotify_metadata",
            12288,
            nullptr,
            1,
            nullptr) != pdPASS)
    {
        vSemaphoreDelete(s_mutex);
        s_mutex = nullptr;
        return false;
    }

    return true;
}

#endif