import secrets

import spotipy
from spotipy.cache_handler import MemoryCacheHandler
from spotipy.oauth2 import SpotifyPKCE


def main():
    # 1. Kennung unserer Spotify-Entwickler-App abfragen.
    client_id = input("Spotify Client ID: ").strip()

    if not client_id:
        print("Keine Client ID eingegeben.")
        return

    # 2. Anmeldung und Leseberechtigung vorbereiten.
    anmeldung = SpotifyPKCE(
        client_id=client_id,
        redirect_uri="http://127.0.0.1:8888/callback",
        scope="user-read-currently-playing",
        state=secrets.token_urlsafe(32),
        cache_handler=MemoryCacheHandler(),
        open_browser=True,
        requests_timeout=15,
    )

    spotify = spotipy.Spotify(
        auth_manager=anmeldung,
        requests_timeout=15,
        retries=0,
        status_retries=0,
    )

    # 3. Aktuelle Wiedergabedaten einmalig abrufen.
    daten = spotify.currently_playing()

    if not daten or not daten.get("item"):
        print("Keine Wiedergabedaten vorhanden. Starte einen Song.")
        return

    if daten.get("currently_playing_type") != "track":
        print("Der aktuelle Inhalt ist kein Musiktitel.")
        return

    # 4. Die gewünschten Informationen ausgeben.
    titel = daten["item"]
    album = titel.get("album") or {}
    interpreten = ", ".join(
        artist["name"] for artist in titel.get("artists", [])
    )

    print("Titel:", titel.get("name", "Unbekannt"))
    print("Interpret:", interpreten or "Unbekannt")
    print("Album:", album.get("name", "Unbekannt"))
    print("Status:", "Läuft" if daten.get("is_playing") else "Pausiert")

    bilder = album.get("images") or []
    if bilder:
        print("Cover-URL:", bilder[0]["url"])


if __name__ == "__main__":
    main()