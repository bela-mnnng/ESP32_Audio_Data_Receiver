#include <unity.h>
#include "spotify_provisioning.h"

// Vorbereitung und Nachbereitung der Tests.
void setUp() {}
void tearDown() {}

// Testet gültige Spotify-Zugangsdaten.
void test_valid_provisioning()
{
    const char *json = R"({
        "client_id": "test_client",
        "refresh_token": "test_refresh"
    })";

    SpotifyProvisioning config;

    TEST_ASSERT_TRUE(
        spotify_provisioning_parse(json, config)
    );

    TEST_ASSERT_EQUAL_STRING("test_client",
                             config.client_id.c_str());
    TEST_ASSERT_EQUAL_STRING("test_refresh",
                             config.refresh_token.c_str());
}

// Testet fehlende Zugangsdaten.
void test_missing_token()
{
    SpotifyProvisioning config;

    const char *json = R"({"client_id": "test_client"})";

    TEST_ASSERT_FALSE(
        spotify_provisioning_parse(json, config)
    );
}

// Testet einen zu langen Refresh Token.
void test_token_too_long()
{
    SpotifyProvisioning config;

    std::string json = "{\"client_id\":\"test_client\","
                       "\"refresh_token\":\"";

    json += std::string(2049, 'x');
    json += "\"}";

    TEST_ASSERT_FALSE(
        spotify_provisioning_parse(json.c_str(), config)
    );
}

// Testet, ob vorhandene Zugangsdaten bei Fehlern erhalten bleiben.
void test_invalid_json()
{
    SpotifyProvisioning config;
    config.refresh_token = "previous_token";

    TEST_ASSERT_FALSE(
        spotify_provisioning_parse("invalid", config)
    );

    TEST_ASSERT_EQUAL_STRING("previous_token",
                             config.refresh_token.c_str());
}
// Testet den vollständigen Empfang einer JSON-Nachricht.
void test_receive_configuration()
{

    const char *json = R"({"client_id":"test_client","refresh_token":"test_refresh"})";

    spotify_provisioning_begin();

    // Simuliert eine zeichenweise USB-Übertragung.
    for (const char *p = json; *p != '\0'; ++p)
    {
        TEST_ASSERT_TRUE(
            spotify_provisioning_receive(*p) ==
            SpotifyProvisioningResult::Receiving
        );
    }

    // Beendet die Nachricht mit einem Zeilenumbruch.
    TEST_ASSERT_TRUE(
        spotify_provisioning_receive('\n') ==
        SpotifyProvisioningResult::Accepted
    );

    SpotifyProvisioning config;

    // Prüft die empfangenen Zugangsdaten.
    TEST_ASSERT_TRUE(spotify_provisioning_take(config));
    TEST_ASSERT_EQUAL_STRING("test_client",
                             config.client_id.c_str());
    TEST_ASSERT_EQUAL_STRING("test_refresh",
                             config.refresh_token.c_str());

    // Die Daten dürfen nur einmal übergeben werden.
    TEST_ASSERT_FALSE(spotify_provisioning_take(config));
}

// Testet einen Überlauf des Empfangspuffers.
void test_receive_overflow()
{
    spotify_provisioning_begin();

    // Sendet mehr Zeichen als der Puffer aufnehmen kann.
    for (int i = 0; i < 4097; ++i)
    {
        TEST_ASSERT_TRUE(
            spotify_provisioning_receive('x') ==
            SpotifyProvisioningResult::Receiving
        );
    }

    // Die zu lange Nachricht muss abgelehnt werden.
    TEST_ASSERT_TRUE(
        spotify_provisioning_receive('\n') ==
        SpotifyProvisioningResult::Rejected
    );

    SpotifyProvisioning config;
    TEST_ASSERT_FALSE(spotify_provisioning_take(config));
}

// Prüft, ob außerhalb des Empfangsmodus Daten ignoriert werden.
void test_receive_inactive()
{
    TEST_ASSERT_TRUE(
        spotify_provisioning_receive('x') ==
        SpotifyProvisioningResult::NotReceiving
    );
}
// Führt alle definierten Tests aus.
int main()
{
    UNITY_BEGIN();

    RUN_TEST(test_valid_provisioning);
    RUN_TEST(test_missing_token);
    RUN_TEST(test_token_too_long);
    RUN_TEST(test_invalid_json);
    RUN_TEST(test_receive_configuration);
    RUN_TEST(test_receive_overflow);
    RUN_TEST(test_receive_inactive);
    return UNITY_END();
}