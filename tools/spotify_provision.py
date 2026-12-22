import json
import secrets
import time
import serial

from spotipy.oauth2 import SpotifyPKCE
from spotipy.cache_handler import MemoryCacheHandler


# Führt die Spotify-Anmeldung durch und liest den Refresh Token aus.
def get_refresh_token(client_id):
    cache = MemoryCacheHandler()

    auth = SpotifyPKCE(
        client_id=client_id,
        redirect_uri="http://127.0.0.1:8888/callback",
        scope="user-read-currently-playing",
        state=secrets.token_urlsafe(32),
        cache_handler=cache,
        open_browser=True,
        requests_timeout=15
    )

    # Startet die Anmeldung über den Browser.
    auth.get_access_token()

    # Liest die Tokens ausschließlich aus dem Arbeitsspeicher.
    tokens = cache.get_cached_token() or {}

    return tokens.get("refresh_token")


# Wartet auf eine bestimmte Bestätigung des ESP32.
def wait_for_response(device, expected, timeout=10):
    deadline = time.monotonic() + timeout

    while time.monotonic() < deadline:
        response = device.readline().strip()

        if response == expected:
            return True

    return False


# Überträgt die Zugangsdaten über USB an den ESP32.
def send_configuration(port, client_id, refresh_token):
    # Erstellt die JSON-Nachricht.
    payload = json.dumps({
        "client_id": client_id,
        "refresh_token": refresh_token
    }).encode("utf-8")

    # Prüft die maximale Nachrichtengröße.
    if len(payload) > 4096:
        print("Konfigurationsdaten sind zu gross.")
        return False

    # Öffnet den seriellen USB-Anschluss.
    with serial.Serial(
        port, 115200, timeout=0.5, write_timeout=5
    ) as device:

        time.sleep(2)
        device.reset_input_buffer()

        # Fordert den sicheren Empfangsmodus an.
        device.write(b"spotify provision\n")
        device.flush()

        # Überträgt keine Tokens ohne Empfangsbestätigung.
        if not wait_for_response(
            device, b"SPOTIFY_PROVISION_READY"
        ):
            print("ESP32 nicht empfangsbereit.")
            return False

        # Überträgt die JSON-Daten ohne Konsolenausgabe.
        device.write(payload + b"\n")
        device.flush()

        # Wartet auf die Bestätigung der Verarbeitung.
        return wait_for_response(
            device, b"SPOTIFY_PROVISION_OK"
        )


# Hauptprogramm für Anmeldung und Übertragung.
def main():
    client_id = input("Spotify Client ID: ").strip()

    if not client_id:
        print("Keine Client ID eingegeben.")
        return

    port = input(
        "COM-Port (leer = nur Anmeldung testen): "
    ).strip()

    try:
        # Ruft den Refresh Token nach der Anmeldung ab.
        refresh_token = get_refresh_token(client_id)

        if not refresh_token:
            print("Kein Refresh Token erhalten.")
            return

        print("Spotify-Anmeldung erfolgreich.")

        # Ermöglicht einen PC-Test ohne angeschlossenen ESP32.
        if not port:
            print("PC-Test erfolgreich. Keine Daten uebertragen.")
            return

        if send_configuration(port, client_id, refresh_token):
            print("Zugangsdaten erfolgreich uebertragen.")
        else:
            print("Uebertragung nicht bestaetigt.")

    except Exception as error:
        # Gibt keine möglicherweise vertraulichen Fehlerdetails aus.
        print("Fehler:", type(error).__name__)


if __name__ == "__main__":
    main()