# Lumen 8

Virtuelles Lichtpult mit 3D-Bühne, Lernprogramm und Ausgabe an echtes Licht – dazu ein Puppenbühnen-Rack mit ESP32-S3, das eigene WLAN macht und Lumen gleich mitbringt.

> Dieses Projekt wurde mit einer KI gebaut. Es kann Fehler enthalten. Kein Ersatz für ein Show-Pult.

## Inhalt

| Ordner | Was |
|---|---|
| `app/` | Lumen 8 als einzelne HTML-Datei |
| `firmware/lumen8_rack/` | Firmware für den ESP32-S3 im Rack (WLAN, Webserver mit Lumen, WebSocket, USB, WS2812-Pixel) |
| `tools/` | Hilfsskripte (packt Lumen in die Firmware) |
| `.github/workflows/` | Baut die Firmware bei jeder Änderung automatisch |

## Firmware ohne Arduino-IDE

Jede Änderung an `app/`, `firmware/` oder `tools/` baut GitHub Actions automatisch. Die fertigen Dateien liegen unter **Releases** (rechts auf der Repo-Seite):

- `lumen8_rack_komplett.bin` → mit https://espressif.github.io/esptool-js/ an Adresse **0x0** flashen (Anleitung steht im Release).
- `lumen8_rack_app.bin` → nur die App, Adresse 0x10000.

## Rack benutzen

1. Mit Handy, Tablet oder PC ins WLAN **Lumen8-Rack** (Passwort `lumen8rack`).
2. Im Browser **http://192.168.4.1** öffnen.
3. ⚡ ECHTES LICHT → VERBINDEN → SCHARF.

Pixel: LED 1 = Kanal 1–3 (R, G, B), LED 2 = Kanal 4–6 … bis LED 170. Was angeschlossen ist, legst du im PATCH von Lumen fest.

Pins: GPIO6 → 330 Ω → Din der ersten WS2812 · GPIO7 DATA-LED · GPIO5 WLAN-LED · GPIO48 Status-LED auf dem Board.

## Selbst kompilieren (Arduino-IDE)

Board „ESP32S3 Dev Module“, USB CDC On Boot „Enabled“, Flash Size „4MB“, Partition Scheme „Huge APP (3MB No OTA/1MB SPIFFS)“, Bibliothek „WebSockets“ von Markus Sattler. Vorher `python3 tools/make_page_h.py app/lumen8.html firmware/lumen8_rack/lumen8_page.h` ausführen.
