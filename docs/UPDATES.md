# Updates & Releases · so arbeitet Lumen 8

Diese Anleitung erklärt, wie aus einer Änderung eine neue Firmware wird, wie sie auf das Rack kommt und wie du mit einem eigenen Fork genauso arbeiten kannst.

> Mit KI erstellt. Alles hier ist im Alltag benutzt, aber nicht unter allen Bedingungen getestet. Bei Problemen: Issue aufmachen.

---

## Der Ablauf auf einen Blick

```
Änderung an app/, firmware/ oder tools/
        │  git push auf main
        ▼
GitHub Actions „Firmware bauen“
        │  packt Lumen (ohne Demo-Song) in die Firmware, kompiliert für den ESP32-S3
        ▼
Release  firmware-N   (N = laufende Nummer, wird als „Latest“ markiert)
        │  lumen8_rack_app.bin  ·  lumen8_rack_komplett.bin
        ▼
Rack im Heim-WLAN fragt beim Start und dann täglich: Gibt es ein neueres firmware-N?
        │  ja
        ▼
Lumen zeigt „Rack-Update verfügbar“  →  INSTALLIEREN  |  SPÄTER
        │  INSTALLIEREN
        ▼
Rack lädt lumen8_rack_app.bin, prüft, installiert, startet neu. Lumen lädt sich selbst neu.
```

Änderungen an `props/` bauen auf dieselbe Art die 3D-Teile (Release `3d-N`). Diese Releases werden nie „Latest“ und stören die Firmware-Updates deshalb nicht.

---

## Firmware aufspielen

### 1. Übers WLAN (Normalfall, ab firmware-5)
1. Lumen vom Rack öffnen: `http://lumen8.local` oder die IP aus deinem Router.
2. Unten erscheint **„Rack-Update verfügbar“** → **INSTALLIEREN** → bestätigen.
3. Etwa eine Minute warten. Das Rack startet neu, Lumen lädt sich neu.

Kommt kein Hinweis: ⚡ ECHTES LICHT → **⚙ RACK-EINSTELLUNGEN** → **Nach Update suchen** → **Update installieren**.

**SPÄTER** blendet den Hinweis für 24 Stunden aus. Installiert wird **nie automatisch**, immer nur auf Knopfdruck (ein Update mitten in einer Vorstellung wäre blöd).

### 2. Ohne Internet
1. Unter [Releases](https://github.com/Feineflammen/Lumen8/releases) (bzw. im eigenen Fork) **`lumen8_rack_app.bin`** herunterladen.
2. Ins WLAN „Lumen8-Rack“ (Passwort `lumen8rack`), `http://192.168.4.1/setup` öffnen.
3. Unter „Ohne Internet“ die Datei wählen → **Hochladen & installieren**.

### 3. Per USB-Kabel (neuer ESP32, sehr alte Firmware, Notfall)
1. Unter [Releases](https://github.com/Feineflammen/Lumen8/releases) (bzw. im eigenen Fork) **`lumen8_rack_komplett.bin`** herunterladen.
2. In Chrome oder Edge https://espressif.github.io/esptool-js/ öffnen.
3. ESP32 anstecken → **Connect** → Port wählen. Klappt das nicht: **BOOT** halten, USB anstecken, BOOT loslassen, nochmal Connect.
4. Flash Address **`0x0`**, die komplett-Datei wählen → **Program**.
5. Danach USB ab- und wieder anstecken.

**Merksatz:** Übers WLAN immer **app.bin**, übers Kabel an 0x0 immer **komplett.bin**. Die WLAN-Einstellungen bleiben in beiden Fällen erhalten.

---

## Mitmachen: eine Änderung veröffentlichen

| Du änderst … | Datei | Was passiert |
|---|---|---|
| Lumen (App) | `app/lumen8.html` | neue Firmware mit dem neuen Lumen an Bord |
| Rack-Firmware | `firmware/lumen8_rack/lumen8_rack.ino` | neue Firmware |
| Packskript | `tools/make_page_h.py` | neue Firmware |
| 3D-Teile | `props/*.py` | neue STL-Dateien (Release `3d-N`) |
| nur Doku | `README.md`, `docs/` | nichts wird gebaut |

**Vor dem Push:**
- Bei Änderungen an Lumen die Versionsnummer erhöhen: im HTML (`Version 1.x.y`, zwei Stellen) und in `app/app.json`.
- Lumen gegen das simulierte Rack testen (siehe unten).
- Bei Firmware-Änderungen: Bricht der Build in Actions ab, gibt es kein Release, und kein Rack bekommt etwas Kaputtes. Die Fehlermeldung steht im Log des Laufs unter **Actions**.

**Neu bauen ohne Änderung:** Actions → „Firmware bauen“ → **Run workflow**.

**Nummern:** `firmware-N` ist die laufende Nummer des Workflows. Sie wird beim Bauen als `LUMEN8_BUILD` in die Firmware geschrieben. Das Rack vergleicht diese Zahl mit dem neuesten Release. Fehlgeschlagene Läufe verbrauchen eine Nummer, deshalb kann es Lücken geben.

### Lumen ohne Hardware testen
```
python3 tools/fake_rack.py app/lumen8.html
```
Dann `http://127.0.0.1:8080` öffnen. Das Skript tut so, als wäre es das Rack: Es liefert Lumen aus, beantwortet `/api/info` und zeigt jede Sekunde, welche Lichtdaten per WebSocket ankommen. Port 81 braucht unter Linux und macOS eventuell `sudo`.

### Was Lumen und Firmware voneinander erwarten
Wer an einer Seite etwas ändert, darf die andere nicht kaputt machen:
- **WebSocket** auf Port **81**: binäre Nachrichten mit **512 Bytes** = Kanal 1–512.
- **`GET /api/info`** liefert JSON mit `lumen8rack:true`, `build`, `latest`, `update`, `updating`, `mode`, `ip`. Daran erkennt Lumen das Rack.
- **`POST /api/update/check`** und **`POST /api/update/install`** stoßen Suche und Installation an.
- **USB** (Enttec-Pro-Format, Label 6) funktioniert parallel weiter.
- Pixel-Zuordnung: LED 1 = Kanal 1–3 (R, G, B), LED 2 = Kanal 4–6 …

---

## Eigener Fork

Ein Fork baut und verteilt seine eigene Firmware, ohne dass du etwas am Code ändern musst:

1. Repo forken.
2. Im Fork unter **Actions** die Workflows einschalten (GitHub schaltet sie bei Forks erst aus).
3. Unter **Settings → Actions → General → Workflow permissions** „Read and write permissions“ wählen, damit Actions Releases anlegen darf.
4. Etwas pushen oder „Run workflow“ starten. Es entsteht `firmware-1` in **deinem** Fork.
5. Diese Firmware **einmal per USB** aufspielen (Weg 3).

Ab dann holt sich das Rack Updates aus **deinem** Fork. Beim Bauen wird das Repo (`LUMEN8_REPO`) automatisch eingesetzt. Auf der Einstellungsseite steht unter „Update-Quelle“, woher ein Rack seine Updates holt.

**Achtung:** Die Nummern im Fork fangen wieder bei 1 an. Ein Rack mit `firmware-9` aus dem Original hält `firmware-1` aus dem Fork für älter und bietet es nicht an. Darum beim Wechsel einmal per USB flashen.

Den Demo-Song lädt Lumen auf dem Rack aus dem Original-Repo (`DEMO_SONG_URL` in `app/lumen8.html`). Im Fork kannst du die Adresse anpassen.

---

## Selbst bauen (Arduino-IDE)

1. `python3 tools/make_page_h.py app/lumen8.html firmware/lumen8_rack/lumen8_page.h --ohne-song`
2. Board „ESP32S3 Dev Module“, USB CDC On Boot „Enabled“, Flash Size „4MB“, Partition Scheme **„Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)“**, Bibliothek „WebSockets“ von Markus Sattler, esp32-Core ab 3.x.
3. Hochladen.

Selbst gebaute Firmware hat die Nummer 0 und zeigt „selbst gebaut“. Das Rack bietet dir deshalb immer das neueste Release an.

**Tipp aus Erfahrung:** Die Arduino-IDE lädt hoch, **was im Editor-Fenster steht**, nicht die Datei auf der Festplatte. Nach dem Ersetzen einer `.ino` die Datei neu öffnen.

---

## Wie das Rack Updates findet (technisch)

- Es fragt `https://github.com/<Repo>/releases/latest` ab und folgt der Weiterleitung **nicht**. Es liest nur das Ziel, `…/releases/tag/firmware-N`. Dafür braucht es keinen API-Schlüssel und läuft in keine API-Begrenzung.
- Ist `N` größer als die eigene Nummer, gilt ein Update als verfügbar.
- Installiert wird `…/releases/download/firmware-N/lumen8_rack_app.bin` mit `esp_https_ota`. Die HTTPS-Zertifikate werden gegen die eingebaute Liste der Stammzertifikate geprüft.
- Der Flash hat zwei App-Bereiche. Die neue Firmware landet im freien Bereich und wird erst nach erfolgreichem Download und Prüfung aktiviert. **Bricht der Download ab, läuft die alte weiter.**
- **Ehrliche Grenze:** Startet eine neue Firmware zwar, stürzt aber sofort wieder ab, gibt es keine automatische Rückkehr zur alten Version. Dann hilft Weg 3 (USB).

---

## Fehlersuche

**Serieller Monitor (115200 Baud):** Das Rack schreibt alle 5 Sekunden einen Bericht. Darin stehen Version und Build, der letzte Neustart-Grund (z. B. Absturz oder Spannung zu niedrig), WLAN-Status, IP und Signal sowie die ankommenden Lichtdaten.

| Meldung | Bedeutung |
|---|---|
| „Kein Internet: Das Rack ist nicht im Heim-WLAN“ | Updates suchen geht nur mit Internet. Heim-WLAN einrichten oder Weg 2 nehmen. |
| „Suche fehlgeschlagen (…)“ | GitHub nicht erreichbar, z. B. wegen DNS, Firewall oder Uhrzeit. Später nochmal versuchen. |
| „Update fehlgeschlagen (…). Die bisherige Firmware läuft weiter.“ | Download abgebrochen. Nochmal installieren, sonst Weg 2 oder 3. |
| Upload: „Hast du lumen8_rack_app.bin genommen?“ | Übers WLAN geht nur die app-Datei, nicht die komplett-Datei. |
| Hinweis kommt nicht, obwohl ein Release da ist | Rack ist selbst gebaut mit einer neueren Nummer, oder SPÄTER wurde gedrückt (24 h). Einstellungsseite → „Nach Update suchen“. |
