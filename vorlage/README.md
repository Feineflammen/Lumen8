# Vorlage: ESP32-Firmware mit GitHub bauen und per Knopfdruck updaten

Das ist derselbe Ablauf wie beim Lumen8-Rack, zum Mitnehmen für eigene Projekte:

1. Du schiebst Code ins Repo.
2. GitHub baut die Firmware und legt ein Release **firmware-N** an.
3. Deine Geräte im WLAN sehen „Update verfügbar“ und installieren es auf Knopfdruck.

Dafür brauchst du keinen PC mit Arduino-IDE, keinen API-Schlüssel und keinen eigenen Server.

## Inhalt

| Datei | Wofür |
|---|---|
| `.github/workflows/firmware.yml` | baut die Firmware und veröffentlicht das Release |
| `firmware/MeinGeraet/GitHubOTA.h` | Update-Funktionen fürs Gerät, einfach mit in den Sketch-Ordner legen |
| `firmware/MeinGeraet/MeinGeraet.ino` | Beispiel: Webseite mit „Nach Update suchen“ und „Update installieren“ |

## Einrichten (einmal)

1. Ein neues Repo auf GitHub anlegen, **öffentlich** (das Gerät lädt die Releases ohne Anmeldung).
2. Den **Inhalt** dieses Ordners `vorlage/` in das Repo kopieren, sodass `.github/` und `firmware/` direkt oben liegen.
3. Optional den Sketch umbenennen, z. B. `firmware/Blinker/Blinker.ino` (Ordner und Datei gleich). `GitHubOTA.h` kommt mit in den Ordner.
4. In `.github/workflows/firmware.yml` den Block `env:` anpassen:
   - `SKETCH`: Name des Sketch-Ordners
   - `CHIP` und `FQBN`: das Board. Den FQBN zeigt die Arduino-IDE, wenn du in den Einstellungen „Ausführliche Ausgabe beim Kompilieren“ einschaltest.
   - `LIBS`: Bibliotheken, die du im Bibliotheksverwalter installiert hast
5. Im Sketch WLAN-Name und Passwort eintragen.
6. Pushen. Unter **Actions** läuft „Firmware bauen“, unter **Releases** liegt danach `firmware-1`.
7. Das erste Mal per USB flashen: die `_komplett.bin` mit https://espressif.github.io/esptool-js/ auf Adresse **0x0**.

Ab dann gilt: pushen, kurz warten, auf der Geräteseite **Nach Update suchen → Update installieren**.

## In ein bestehendes Programm einbauen

```cpp
#include "GitHubOTA.h"

int neu = GitHubOTA::latest();          // neueste Release-Nummer, -1 bei Fehler
if (neu > GitHubOTA::build())           // build() = Nummer der laufenden Firmware
  GitHubOTA::install(neu);              // lädt, prüft, installiert, startet neu

GitHubOTA::addUploadRoute(server);      // optional: /update zum Hochladen ohne Internet
Serial.println(GitHubOTA::lastMessage());
```

`install()` blockiert ein paar Sekunden. Rufe es aus `loop()` auf, nachdem der Browser seine Antwort bekommen hat (so wie im Beispiel), nicht direkt im Web-Handler.

## Gut zu wissen

- **Partition Scheme mit OTA** ist Pflicht (z. B. „Minimal SPIFFS … with OTA“). Ohne zwei App-Bereiche schlägt jedes Update fehl.
- **Selbst in der IDE gebaut** heißt Build 0. Dann gilt jedes Release als neuer. Das ist praktisch: ein in der IDE geflashtes Gerät holt sich die offizielle Version.
- **Update bricht ab**: die alte Firmware läuft weiter.
- **Neue Firmware stürzt beim Start ab**: dann hilft nur USB. Teste größere Änderungen erst an einem Gerät.
- **Nur Releases namens `firmware-N` zählen.** Andere Releases (z. B. für 3D-Teile) mit `make_latest: false` veröffentlichen, sonst findet das Gerät nichts.
- **Fork**: Wer das Repo forkt, bekommt automatisch Firmware, die bei *seinem* Fork nach Updates sucht. Actions muss im Fork einmal im Reiter Actions eingeschaltet werden.
- Die Suche liest nur, wohin `github.com/<repo>/releases/latest` weiterleitet. Deshalb gibt es kein API-Limit und es ist kein Schlüssel nötig.

## Lizenz

MIT, © 2026 Feineflammen. Benutzen, ändern, weitergeben, auch kommerziell. Der Copyright-Hinweis muss drinbleiben.
