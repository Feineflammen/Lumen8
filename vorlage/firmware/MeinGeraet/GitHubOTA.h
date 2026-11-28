/*
  GitHubOTA.h · Firmware-Updates für ESP32 direkt aus GitHub-Releases
  ====================================================================
  Aus dem Projekt Lumen 8 (github.com/Feineflammen/Lumen8), MIT-Lizenz, © 2026 Feineflammen.

  Zusammen mit dem Workflow .github/workflows/firmware.yml:
    • Jeder Push baut die Firmware und veröffentlicht sie als Release  firmware-N  (N = laufende Nummer).
    • Der Workflow schreibt N als FW_BUILD und das Repo als FW_REPO in die Firmware.
    • Das Gerät fragt GitHub, ob es ein neueres firmware-N gibt, und installiert es auf Knopfdruck.

  Benutzen (siehe Beispiel MeinGeraet.ino):
    #include "GitHubOTA.h"
    int neu = GitHubOTA::latest();               // neueste Nummer auf GitHub, -1 = Fehler
    if (neu > GitHubOTA::build()) GitHubOTA::install(neu);   // lädt, prüft, installiert, startet neu
    GitHubOTA::addUploadRoute(server);           // optional: .bin per Browser hochladen (ohne Internet)

  Voraussetzungen:
    • esp32-Core ab Version 3 (Arduino-IDE: Boardverwalter → esp32 von Espressif)
    • Partition Scheme mit zwei App-Bereichen (OTA), z. B. „Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)“
      oder die Standard-Aufteilung „Default 4MB with spiffs“, wenn die Firmware unter 1,2 MB bleibt
    • WLAN mit Internet

  Sicherheit: Die HTTPS-Verbindung zu GitHub wird gegen die im ESP32 eingebaute Liste der Stammzertifikate geprüft.
  Bricht der Download ab, läuft die bisherige Firmware weiter. Stürzt eine neue Firmware direkt nach dem Start ab,
  gibt es keine automatische Rückkehr: dann per USB neu flashen.
*/
#pragma once
#include <Arduino.h>
#include <WebServer.h>
#include <Update.h>
#include <esp_http_client.h>
#include <esp_https_ota.h>
#include <esp_crt_bundle.h>

#ifndef FW_BUILD
#define FW_BUILD 0                    // selbst gebaut = 0 → jedes Release gilt als neuer
#endif
#ifndef FW_REPO
#define FW_REPO DEIN-NAME/DEIN-REPO   // setzt der Workflow automatisch; nur fürs Bauen in der IDE anpassen
#endif
#ifndef FW_ASSET
#define FW_ASSET firmware_app.bin     // setzt der Workflow automatisch auf <Sketchname>_app.bin
#endif
#define GHOTA_STR2(x) #x
#define GHOTA_STR(x) GHOTA_STR2(x)

namespace GitHubOTA {

inline const char* repo() { return GHOTA_STR(FW_REPO); }
inline const char* asset() { return GHOTA_STR(FW_ASSET); }
inline int build() { return FW_BUILD; }
inline String& lastMessage() { static String m; return m; }

inline String& _location() { static String s; return s; }
inline esp_err_t _onEvent(esp_http_client_event_t* e) {
  if (e->event_id == HTTP_EVENT_ON_HEADER && strcasecmp(e->header_key, "Location") == 0) _location() = e->header_value;
  return ESP_OK;
}

// Neueste Release-Nummer auf GitHub (firmware-N), -1 bei Fehler.
// Trick: https://github.com/<repo>/releases/latest leitet auf …/releases/tag/firmware-N weiter.
// Wir lesen nur das Ziel der Weiterleitung: kein API-Schlüssel nötig, keine API-Begrenzung.
inline int latest() {
  _location() = "";
  String url = String("https://github.com/") + repo() + "/releases/latest";
  esp_http_client_config_t c = {};
  c.url = url.c_str();
  c.method = HTTP_METHOD_HEAD;
  c.disable_auto_redirect = true;
  c.event_handler = _onEvent;
  c.crt_bundle_attach = esp_crt_bundle_attach;
  c.timeout_ms = 8000;
  c.buffer_size = 4096;
  c.buffer_size_tx = 1024;
  esp_http_client_handle_t h = esp_http_client_init(&c);
  esp_err_t err = esp_http_client_perform(h);
  int code = esp_http_client_get_status_code(h);
  esp_http_client_cleanup(h);
  int p = _location().indexOf("/tag/firmware-");
  if (p < 0) {
    lastMessage() = String("Suche fehlgeschlagen (") + esp_err_to_name(err) + ", HTTP " + code + ")";
    return -1;
  }
  int n = _location().substring(p + 14).toInt();
  lastMessage() = n > FW_BUILD ? String("Update verfügbar: firmware-") + n : String("Firmware ist aktuell");
  return n;
}

// Lädt firmware-N herunter, prüft und installiert es, dann Neustart. Kommt nur bei Fehler zurück.
inline esp_err_t install(int n) {
  String url = String("https://github.com/") + repo() + "/releases/download/firmware-" + n + "/" + asset();
  esp_http_client_config_t c = {};
  c.url = url.c_str();
  c.crt_bundle_attach = esp_crt_bundle_attach;
  c.timeout_ms = 20000;
  c.buffer_size = 4096;
  c.buffer_size_tx = 4096;            // GitHub leitet auf eine sehr lange Download-Adresse weiter
  c.keep_alive_enable = true;
  esp_https_ota_config_t oc = {};
  oc.http_config = &c;
  esp_err_t r = esp_https_ota(&oc);
  if (r == ESP_OK) { delay(300); ESP.restart(); }
  lastMessage() = String("Update fehlgeschlagen (") + esp_err_to_name(r) + "), die bisherige Firmware läuft weiter";
  return r;
}

// Optional: Seite zum Hochladen einer *_app.bin per Browser (für Geräte ohne Internet).
inline void addUploadRoute(WebServer& srv, const char* path = "/update") {
  srv.on(path, HTTP_GET, [&srv, path]() {
    String p = String("<!DOCTYPE html><meta charset='utf-8'><meta name='viewport' content='width=device-width'><body style='font-family:sans-serif;padding:20px'>"
                      "<h3>Firmware hochladen</h3><p>Installiert: ") + (FW_BUILD ? String("firmware-") + FW_BUILD : String("selbst gebaut")) +
               "</p><form method='post' enctype='multipart/form-data' action='" + path + "'><input type='file' name='fw' accept='.bin'> <button>Hochladen &amp; installieren</button></form>"
               "<p style='color:#777'>Nur die <b>_app.bin</b> nehmen, nicht die _komplett.bin.</p></body>";
    srv.send(200, "text/html; charset=utf-8", p);
  });
  srv.on(path, HTTP_POST, [&srv]() {
    bool ok = !Update.hasError();
    srv.send(200, "text/html; charset=utf-8", ok ? "<meta charset='utf-8'>Update installiert, Neustart …" : "<meta charset='utf-8'>Update fehlgeschlagen. Richtige Datei (_app.bin)?");
    if (ok) { delay(500); ESP.restart(); }
  }, [&srv]() {
    HTTPUpload& u = srv.upload();
    if (u.status == UPLOAD_FILE_START) Update.begin(UPDATE_SIZE_UNKNOWN);
    else if (u.status == UPLOAD_FILE_WRITE) Update.write(u.buf, u.currentSize);
    else if (u.status == UPLOAD_FILE_END) Update.end(true);
    else if (u.status == UPLOAD_FILE_ABORTED) Update.abort();
  });
}

}  // namespace GitHubOTA
