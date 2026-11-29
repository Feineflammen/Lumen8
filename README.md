# Lumen 8

Virtuelles Lichtpult mit 3D-Bühne, Lernprogramm und Ausgabe an echtes Licht – dazu ein Puppenbühnen-Rack mit ESP32-S3, das eigene WLAN macht und Lumen gleich mitbringt.

![Die Puppenbühne: Traverse mit drei PARs in Grün, Amber und Rot, rechts das Flightcase-Rack mit den gelben Status-LEDs](docs/bilder/buehne.jpg)

*Alles gedruckt, alles über WLAN gesteuert: drei PARs mit je 3 WS2812, rechts das Rack mit dem ESP32-S3.*

> Dieses Projekt wurde mit einer KI gebaut. Es kann Fehler enthalten. Kein Ersatz für ein Show-Pult.

## Inhalt

| Ordner | Was |
|---|---|
| `app/` | Lumen 8 als einzelne HTML-Datei |
| `firmware/lumen8_rack/` | Firmware für den ESP32-S3 im Rack (WLAN, Webserver mit Lumen, WebSocket, USB, WS2812-Pixel) |
| `tools/` | Hilfsskripte: packt Lumen in die Firmware, simuliertes Rack zum Testen ohne Hardware |
| `docs/` | Anleitungen, z. B. [Updates & Releases](docs/UPDATES.md) |
| `props/` | 3D-Teile zum Drucken: Traverse, Würfel, PAR, Bar, Reparaturhülsen, Flightcase-Rack (Python-Skripte, die die STL-Dateien erzeugen) |
| `.github/workflows/` | Baut Firmware und 3D-Teile bei jeder Änderung automatisch |

## Firmware ohne Arduino-IDE

Ausführlich, auch für Mitmacher und Forks: **[docs/UPDATES.md](docs/UPDATES.md)** (Ablauf, Flashen, Releases, eigener Fork, Fehlersuche).

Jede Änderung an `app/`, `firmware/` oder `tools/` baut GitHub Actions automatisch. Die fertigen Dateien liegen unter **Releases** (rechts auf der Repo-Seite):

- `lumen8_rack_komplett.bin` → mit https://espressif.github.io/esptool-js/ an Adresse **0x0** flashen (Anleitung steht im Release).
- `lumen8_rack_app.bin` → nur die App, Adresse 0x10000.

## Rack benutzen

1. Mit Handy, Tablet oder PC ins WLAN **Lumen8-Rack** (Passwort `lumen8rack`).
2. Im Browser **http://192.168.4.1** öffnen.
3. ⚡ ECHTES LICHT → VERBINDEN → SCHARF.

**Heim-WLAN:** Unter http://192.168.4.1/setup (oder in Lumen: ⚡ ECHTES LICHT → ⚙ RACK-EINSTELLUNGEN) WLAN-Name und Passwort eintragen. Das Rack wählt sich dann beim Start ins Heim-WLAN ein und schaltet sein eigenes WLAN ab. Lumen findest du dann unter http://lumen8.local oder unter der IP, die die Einstellungsseite und dein Router anzeigen. Ist das Heim-WLAN 30 Sekunden weg, geht „Lumen8-Rack“ wieder an.

**Updates:** Hängt das Rack im Heim-WLAN, sucht es beim Start und dann täglich auf GitHub nach neuer Firmware. Lumen zeigt dann „Rack-Update verfügbar“ mit **INSTALLIEREN** und **SPÄTER**. Installiert wird nur auf Knopfdruck. Ohne Internet: auf der Einstellungsseite `lumen8_rack_app.bin` hochladen.

**Pult:** Unter der Bühne lässt sich zwischen drei Pulten umschalten: **PROFI-PULT**, **DMX-192 · EINSTEIGER** (das typische 30-€-Pult mit 12 Scannern, 8 Fadern, Szenen, Bänken und Chases) und **PARTY · GANZ EINFACH** (8 Farben, 6 Effekte, Tap-Tempo mit bis zu 8 Schlägen; Effekte setzen immer auf dem nächsten Schlag ein). Auf dem Handy hochkant liegt das DMX-192 quer, so wie auf dem Tisch. Dazu gibt es die Lernstufe „Kleine Pulte“.

**Puppen-Pixel:** Vom Rack geladen ist der Puppen-Patch voreingestellt: MH 01–08 als Puppen-PARs mit Dimmer + RGB (4 Kanäle) auf den Adressen 1, 17, 33 … Lumen rechnet das für das Rack in die einzelnen LEDs um (Spalte „LEDs am Rack“ im PATCH).

Der Demo-Song passt nicht auf das Rack. Lumen fragt nach und lädt ihn bei Bedarf aus diesem Repo (`app/nightdrive.mp3`).

Pixel: LED 1 = Kanal 1–3 (R, G, B), LED 2 = Kanal 4–6 … bis LED 170. Was angeschlossen ist, legst du im PATCH von Lumen fest.

Pins: GPIO6 → 330 Ω → Din der ersten WS2812 · GPIO7 DATA-LED · GPIO5 WLAN-LED · GPIO48 Status-LED auf dem Board.

## Selbst kompilieren (Arduino-IDE)

Board „ESP32S3 Dev Module“, USB CDC On Boot „Enabled“, Flash Size „4MB“, Partition Scheme „Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)“, Bibliothek „WebSockets“ von Markus Sattler. Vorher `python3 tools/make_page_h.py app/lumen8.html firmware/lumen8_rack/lumen8_page.h --ohne-song` ausführen.

## 3D-Teile

Die fertigen STL-Dateien liegen unter **Releases** als „Lumen8 3D-Teile“ (ZIP mit allem oder einzeln). Sie werden aus den Skripten in `props/` erzeugt, Maße und Passungen stehen oben in den Skripten. Anleitungen: [props/README.md](props/README.md) (Bühne) und [props/README_rack.md](props/README_rack.md) (Rack).

![PAR im Schnitt](props/bilder/par_section.png)
![Zelt aus Traversen und Würfeln](props/bilder/tent_preview.png)
![Flightcase-Rack](props/bilder/rack_preview.png)

## Lizenz

- **Code** (App, Firmware, Skripte): [MIT](LICENSE) · © 2026 Feineflammen. Jeder darf alles damit machen, solange der Copyright-Hinweis erhalten bleibt.
- **3D-Modelle** (STL): [CC BY 4.0](props/LICENSE) · © 2026 Feineflammen. Drucken, teilen, verändern, auch kommerziell, mit Namensnennung.
- **Demo-Musik in Lumen:** KI-generiert (ChatGPT).
- **Fremde Bestandteile der Firmware:** Arduino-Core für ESP32 (Espressif) und die Bibliothek „WebSockets“ (Markus Sattler) stehen unter LGPL-2.1. Der komplette Quellcode und die Build-Anleitung liegen hier im Repo, damit lässt sich die Firmware jederzeit mit geänderten Bibliotheken neu bauen.
- Art-Net™ Designed by and Copyright Artistic Licence Engineering Ltd. Genannte Pult-Hersteller und Marken gehören ihren Inhabern; Lumen 8 steht in keiner Verbindung zu ihnen.
