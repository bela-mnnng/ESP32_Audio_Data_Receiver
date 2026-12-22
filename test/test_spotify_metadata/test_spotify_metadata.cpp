#include <unity.h>          // Framework für Unit-Tests
#include "spotify_client.h"

// Vorbereitung und Nachbereitung der Tests.
void setUp() {}
void tearDown() {}

// Testet einen Musiktitel mit mehreren Interpreten.
void test_valid_track()
{
    const char *json = R"({
        "currently_playing_type": "track",
        "is_playing": true,
        "item": {
            "name": "Test Song",
            "artists": [
                {"name": "Artist A"},
                {"name": "Artist B"}
            ],
            "album": {
                "name": "Test Album",
                "images": [
                    {"url": "https://example.com/cover.jpg"}
                ]
            }
        }
    })";

    SpotifyMetadata metadata;

    // Vergleicht die ausgelesenen mit den erwarteten Daten.
    TEST_ASSERT_TRUE(spotify_metadata_parse(json, metadata));
    TEST_ASSERT_TRUE(metadata.has_track);
    TEST_ASSERT_TRUE(metadata.is_playing);
    TEST_ASSERT_EQUAL_STRING("Test Song", metadata.title.c_str());
    TEST_ASSERT_EQUAL_STRING("Artist A, Artist B", metadata.artist.c_str());
    TEST_ASSERT_EQUAL_STRING("Test Album", metadata.album.c_str());
    TEST_ASSERT_EQUAL_STRING("https://example.com/cover.jpg",
                             metadata.cover_url.c_str());
}

// Testet die Verarbeitung fehlender Titelinformationen.
void test_no_track()
{
    const char *json = R"({"item": null})";

    SpotifyMetadata metadata;

    TEST_ASSERT_TRUE(spotify_metadata_parse(json, metadata));
    TEST_ASSERT_FALSE(metadata.has_track);
}

// Testet die Erkennung fehlerhafter JSON-Daten.
void test_invalid_json()
{
    SpotifyMetadata metadata;

    TEST_ASSERT_FALSE(spotify_metadata_parse("invalid", metadata));
}

// Führt alle definierten Unit-Tests aus.
int main()
{
    UNITY_BEGIN();

    RUN_TEST(test_valid_track);
    RUN_TEST(test_no_track);
    RUN_TEST(test_invalid_json);

    return UNITY_END();
}