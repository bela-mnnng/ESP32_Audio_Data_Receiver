#include <unity.h>
#include "spotify_auth.h"

// Vorbereitung und Nachbereitung der Tests.
void setUp() {}
void tearDown() {}

// Testet das Auslesen einer gültigen Token-Antwort.
void test_valid_token()
{
    const char *json = R"({
        "access_token": "test_access",
        "refresh_token": "test_refresh",
        "expires_in": 3600
    })";

    SpotifyTokens tokens;

    TEST_ASSERT_TRUE(
        spotify_auth_parse_token_response(json, tokens, 1000)
    );

    TEST_ASSERT_EQUAL_STRING("test_access",
                             tokens.access_token.c_str());
    TEST_ASSERT_EQUAL_STRING("test_refresh",
                             tokens.refresh_token.c_str());
    TEST_ASSERT_EQUAL_UINT32(3600, tokens.expires_in_seconds);
    TEST_ASSERT_EQUAL_UINT32(1000, tokens.issued_at_ms);
}

// Testet die Beibehaltung des bisherigen Refresh Tokens.
void test_refresh_token_preserved()
{
    SpotifyTokens tokens;
    tokens.refresh_token = "old_refresh";

    const char *json = R"({
        "access_token": "new_access",
        "expires_in": 3600
    })";

    TEST_ASSERT_TRUE(
        spotify_auth_parse_token_response(json, tokens, 1000)
    );

    TEST_ASSERT_EQUAL_STRING("old_refresh",
                             tokens.refresh_token.c_str());
}

// Testet die Erkennung einer ungültigen Antwort.
void test_invalid_token()
{
    SpotifyTokens tokens;

    TEST_ASSERT_FALSE(
        spotify_auth_parse_token_response("{}", tokens, 0)
    );
}

// Testet den Zeitpunkt der benötigten Token-Erneuerung.
void test_token_expiration()
{
    SpotifyTokens tokens;

    tokens.access_token = "test_access";
    tokens.expires_in_seconds = 3600;
    tokens.issued_at_ms = 0;

    // Nach 58 Minuten ist der Token noch ausreichend gültig.
    TEST_ASSERT_FALSE(
        spotify_auth_needs_refresh(tokens, 3480000U)
    );

    // Nach 59 Minuten soll der Token erneuert werden.
    TEST_ASSERT_TRUE(
        spotify_auth_needs_refresh(tokens, 3540000U)
    );
}

// Führt alle definierten Tests aus.
int main()
{
    UNITY_BEGIN();

    RUN_TEST(test_valid_token);
    RUN_TEST(test_refresh_token_preserved);
    RUN_TEST(test_invalid_token);
    RUN_TEST(test_token_expiration);

    return UNITY_END();
}
