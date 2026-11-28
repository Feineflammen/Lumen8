/*
  Lumen 8 · Rack-Firmware · Version 6
  ===================================
  Der ESP32-S3 im Rack hat Lumen 8 an Bord, steuert die WS2812-Pixel der Puppenbühne und spricht WLAN und USB.

  WLAN
    • Ohne Einstellungen: eigenes WLAN „Lumen8-Rack“ (Passwort lumen8rack), Lumen unter http://192.168.4.1
    • Mit Heim-WLAN (einstellen unter http://192.168.4.1/setup oder in Lumen: ⚡ ECHTES LICHT → RACK-EINSTELLUNGEN):
      Das Rack wählt sich beim Start ins Heim-WLAN ein und schaltet das eigene WLAN ab.
      Lumen dann unter http://lumen8.local oder unter der IP, die die Einstellungsseite bzw. dein Router anzeigt.
    • Ist das Heim-WLAN 30 Sekunden weg, geht das eigene WLAN „Lumen8-Rack“ wieder an.
      Alle 2 Minuten (wenn niemand im Rack-WLAN ist) versucht es das Heim-WLAN erneut.
  UPDATES
    • Im Heim-WLAN fragt das Rack beim Start und dann täglich bei GitHub nach einer neuen Firmware.
      Lumen zeigt dann „Update verfügbar“ mit INSTALLIEREN und SPÄTER. Installiert wird nur auf Knopfdruck.
    • Ohne Internet: auf der Einstellungsseite lumen8_rack_app.bin hochladen.
    • Geht beim Update etwas schief, läuft die alte Firmware weiter.
  Der Demo-Song ist nicht auf dem Rack (zu groß). Lumen lädt ihn nach Rückfrage aus dem Internet.

  USB geht weiterhin (am PC „Enttec DMX USB Pro“, am Handy „WebUSB“).

  Pixel: LED 1 = Kanal 1–3 (R, G, B), LED 2 = Kanal 4–6 … bis LED 170. Was dranhängt, legst du im PATCH von Lumen fest.
  Die LED-Signale erzeugt die RMT-Hardware des ESP32, damit das WLAN das Timing nicht stört.

  Fertige Firmware: GitHub-Repo Feineflammen/Lumen8 → Releases (baut GitHub Actions automatisch).
  Selbst bauen (Arduino-IDE, esp32-Core ab 3.x): Board „ESP32S3 Dev Module“, USB CDC On Boot „Enabled“, Flash Size „4MB“,
    Partition Scheme „Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)“, Bibliothek „WebSockets“ von Markus Sattler.
    Vorher: python3 tools/make_page_h.py app/lumen8.html firmware/lumen8_rack/lumen8_page.h --ohne-song

  Verdrahtung:
    GPIO6 → 330 Ohm → Din der ersten WS2812, GND gemeinsam
    GPIO7 → Vorwiderstand → 3-mm-LED „DATA“ → GND
    GPIO5 → Vorwiderstand → 3-mm-LED „WLAN“ → GND

  LEDs vorne im Rack:
    DATA:  flackert schnell = Lichtdaten kommen an (WLAN oder USB), blinkt langsam = keine Daten
    WLAN:  leuchtet = im Heim-WLAN oder ein Gerät im Rack-WLAN · blitzt alle 2 s = Rack-WLAN wartet · blinkt schnell = verbindet gerade
  Status-LED auf dem Board (GPIO48): rot blinkend = keine Daten, gelb = nur Nullen, grün = Daten mit Werten.

  Mit KI erstellt. Ungetestet auf echter Hardware, bis du es ausprobiert hast.
*/

#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <esp_system.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <DNSServer.h>
#include <WebSocketsServer.h>
#include <Update.h>
#include <esp_http_client.h>
#include <esp_https_ota.h>
#include <esp_crt_bundle.h>
#include "soc/gpio_reg.h"
#include "lumen8_page.h"        // Lumen 8, gzip-komprimiert (LUMEN_PAGE_GZ, LUMEN_PAGE_GZ_LEN)

// ---------- Einstellungen ----------
const int      LED_PIN        = 6;
const uint16_t MAX_PIXELS     = 170;    // 170 LEDs × 3 Kanäle = 510 Kanäle = ein Universum
const uint8_t  MAX_BRIGHTNESS = 200;    // 0–255: begrenzt Helligkeit, Strom und Wärme
const bool     HOLD_ON_LOSS   = true;   // true: bei Verbindungsabbruch letzten Stand halten, false: nach 2 s aus
const int      STATUS_PIN     = 48;     // RGB-LED auf dem ESP32-S3 Super Mini, -1 = aus
const char     LED_ORDER[]    = "GRB";  // Byte-Reihenfolge der LEDs (WS2812B: GRB)
const int      DATA_LED_PIN   = 7;      // 3-mm-LED „DATA“ im Rack: flackert, solange Lichtdaten kommen, sonst langsames Blinken. -1 = keine
const int      WLAN_LED_PIN   = 5;      // 3-mm-LED „WLAN“ im Rack: leuchtet, sobald ein Gerät im Rack-WLAN ist, sonst kurzes Aufblitzen. -1 = keine

// WLAN
const char*    AP_SSID        = "Lumen8-Rack";
const char*    AP_PASS        = "lumen8rack";   // mindestens 8 Zeichen
const char*    HOSTNAME       = "lumen8";       // → http://lumen8.local
const bool     WIFI_LOW_POWER = true;           // true: weniger Sendeleistung. Hilft bei Super-Mini-Boards, bei denen das WLAN sonst nicht startet
// -----------------------------------


// ---------- WS2812-Treiber über die RMT-Hardware (800 kHz: 0 = 0,4 µs high, 1 = 0,8 µs high, Bit = 1,2 µs) ----------
#if !defined(ESP_ARDUINO_VERSION_MAJOR) || ESP_ARDUINO_VERSION_MAJOR < 3
#error "Bitte den esp32-Core ab Version 3 installieren (Boardverwalter: esp32 von Espressif)."
#endif
static rmt_data_t rmtBuf[MAX_PIXELS * 24];
static bool       rmtReady[64];

static void ws2812Send(int pin, const uint8_t* p, int n) {
  if (pin < 0 || pin >= 64) return;
  if (!rmtReady[pin]) {                                     // beim ersten Mal den RMT-Kanal an den Pin hängen (10 MHz = 0,1 µs pro Takt)
    rmtReady[pin] = rmtInit(pin, RMT_TX_MODE, pin == LED_PIN ? RMT_MEM_NUM_BLOCKS_2 : RMT_MEM_NUM_BLOCKS_1, 10000000);
    if (!rmtReady[pin]) return;
  }
  int k = 0;
  const int maxSym = sizeof(rmtBuf) / sizeof(rmtBuf[0]);
  for (int i = 0; i < n && k + 8 <= maxSym; i++) {
    for (int b = 7; b >= 0; b--) {
      bool one = (p[i] >> b) & 1;
      rmtBuf[k].level0 = 1; rmtBuf[k].duration0 = one ? 8 : 4;
      rmtBuf[k].level1 = 0; rmtBuf[k].duration1 = one ? 4 : 8;
      k++;
    }
  }
  if (k) rmtWrite(pin, rmtBuf, k, RMT_WAIT_FOR_EVER);
  delayMicroseconds(300);                                   // Reset-Pause: LEDs übernehmen die Farben
}

// Kleiner Ersatz für das, was vorher die NeoPixel-Bibliothek gemacht hat
struct Pixels {
  int pin; uint16_t n = 0; uint8_t* buf = nullptr; const char* order;
  Pixels(int p, const char* o) : pin(p), order(o) {}
  void begin(uint16_t count) { n = count; buf = (uint8_t*)calloc(n * 3, 1); }
  static uint32_t Color(uint8_t r, uint8_t g, uint8_t b) { return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b; }
  void setPixelColor(uint16_t i, uint32_t c) {
    if (i >= n) return;
    uint8_t r = c >> 16, g = c >> 8, b = c;
    for (int k = 0; k < 3; k++) buf[i * 3 + k] = order[k] == 'R' ? r : order[k] == 'G' ? g : b;
  }
  void fill(uint32_t c) { for (uint16_t i = 0; i < n; i++) setPixelColor(i, c); }
  void clear() { memset(buf, 0, n * 3); }
  void show() { ws2812Send(pin, buf, n * 3); }
  void show(uint16_t count) { ws2812Send(pin, buf, (count < n ? count : n) * 3); }
};

// Gamma 2,6: macht kleine Werte feiner, damit Fades gleichmäßig aussehen
static uint8_t gamma8(uint8_t v) { return (uint8_t)(powf(v / 255.0f, 2.6f) * 255.0f + 0.5f); }

Pixels strip(LED_PIN, LED_ORDER);
Pixels status(STATUS_PIN, "GRB");

static uint8_t  dmx[513];
static uint8_t  gammaLut[256];               // [1..512] = Kanäle
static uint32_t lastFrameMs = 0;
static uint32_t lastUsbFrameMs = 0;
static uint32_t wsFrames = 0, usbFrames = 0;
static bool     apOk = false;
static uint16_t usedPixels = 0;         // höchste LED, die seit dem Start einmal Daten bekommen hat
static bool     fresh = false;

// ---------- Enttec-Pro-Protokoll: 0x7E | Label | Länge LSB | Länge MSB | Daten | 0xE7 ----------
enum ParseState { WAIT_SOM, GET_LABEL, GET_LEN_L, GET_LEN_H, GET_DATA, GET_EOM };
static ParseState st = WAIT_SOM;
static uint8_t  label = 0;
static uint16_t len = 0, idx = 0;
static uint8_t  payload[600];

// Ein DMX-Bild übernehmen (Kanal 1 … n), egal ob es per USB oder WLAN kam
static void applyDmx(const uint8_t* data, size_t n) {
  if (n > 512) n = 512;
  memcpy(dmx + 1, data, n);
  memset(dmx + 1 + n, 0, 512 - n);
  // Nur bis zur letzten benutzten LED senden: spart Zeit, ohne dass du die LED-Zahl eintragen musst
  for (int c = 510; c > usedPixels * 3; c--) if (dmx[c]) { usedPixels = (c + 2) / 3; break; }
  lastFrameMs = millis();
  fresh = true;
}

static void handlePacket() {
  if (label == 6 && len >= 1 && payload[0] == 0) {          // DMX-Daten mit Startcode 0
    applyDmx(payload + 1, len - 1);
    lastUsbFrameMs = millis();
    usbFrames++;
  } else if (label == 3) {                                  // "Get Widget Parameters" für Programme, die nachfragen
    const uint8_t reply[] = {0x7E, 3, 5, 0, 0x2C, 0x01, 9, 1, 40, 0xE7};
    Serial.write(reply, sizeof(reply));
  }
}

static void readUsb() {
  while (Serial.available()) {
    uint8_t b = Serial.read();
    switch (st) {
      case WAIT_SOM:  if (b == 0x7E) st = GET_LABEL; break;
      case GET_LABEL: label = b; st = GET_LEN_L; break;
      case GET_LEN_L: len = b; st = GET_LEN_H; break;
      case GET_LEN_H:
        len |= (uint16_t)b << 8; idx = 0;
        if (len > sizeof(payload)) { st = WAIT_SOM; break; }
        st = len ? GET_DATA : GET_EOM;
        break;
      case GET_DATA:  payload[idx++] = b; if (idx >= len) st = GET_EOM; break;
      case GET_EOM:   if (b == 0xE7) handlePacket(); st = WAIT_SOM; break;
    }
  }
}

// ---------- LEDs ----------
static uint8_t scale(uint8_t v) {
  return (uint8_t)((uint32_t)v * MAX_BRIGHTNESS / 255);
}

static void showLeds(bool dark) {
  strip.clear();
  if (!dark) {
    for (uint16_t p = 0; p < usedPixels; p++) {
      int a = 1 + p * 3;                                   // Kanal Rot dieser LED (1-basiert)
      strip.setPixelColor(p, Pixels::Color(gammaLut[scale(dmx[a])],
                                           gammaLut[scale(dmx[a + 1])],
                                           gammaLut[scale(dmx[a + 2])]));
    }
  }
  strip.show(usedPixels);
}

static void selfTest() {
  const uint32_t cols[] = { Pixels::Color(40, 40, 40), Pixels::Color(60, 0, 0), Pixels::Color(0, 60, 0), Pixels::Color(0, 0, 60) };
  for (uint32_t c : cols) {
    strip.fill(c);
    strip.show();
    delay(400);
  }
  strip.clear();
  strip.show();
}

static void showStatus(uint32_t now) {
  if (STATUS_PIN < 0) return;
  static uint32_t last = 0;
  if (now - last < 100) return;
  last = now;
  uint32_t c;
  if (lastFrameMs == 0 || now - lastFrameMs > 1000) {
    c = (now / 500) % 2 ? Pixels::Color(25, 0, 0) : 0;            // rot blinkend: keine Daten
  } else {
    bool any = false;
    for (int c = 1; c <= 512 && !any; c++) any = dmx[c] != 0;
    c = any ? Pixels::Color(0, 25, 0) : Pixels::Color(20, 14, 0);   // grün: Werte, gelb: nur Nullen
  }
  status.setPixelColor(0, c);
  status.show();
}

// ---------- WLAN, Webserver (liefert Lumen aus) und WebSocket (empfängt die DMX-Bilder) ----------
WebServer        http(80);
WebSocketsServer ws(81);
DNSServer        dns;
Preferences      prefs;

static String   homeSsid, homePass;        // Heim-WLAN (leer = keins eingestellt)
static bool     apOn = false;               // eigenes WLAN „Lumen8-Rack“ an?
static uint32_t lastStaOkMs = 0, staSinceMs = 0, lastStaTryMs = 0;

static void onWs(uint8_t client, WStype_t type, uint8_t* data, size_t length) {
  if (type == WStype_BIN && length > 0) { applyDmx(data, length); wsFrames++; }   // 512 Bytes = Kanal 1–512
}

static void sendLumen() {
  http.sendHeader("Content-Encoding", "gzip");
  http.sendHeader("Cache-Control", "no-cache");
  http.send_P(200, "text/html; charset=utf-8", (const char*)LUMEN_PAGE_GZ, LUMEN_PAGE_GZ_LEN);
}

static void logLine(const char* s) { Serial.print("[Lumen8-Rack] "); Serial.println(s); Serial.flush(); }

static const char* resetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "Strom eingeschaltet";
    case ESP_RST_SW:        return "Neustart durch Software";
    case ESP_RST_PANIC:     return "ABSTURZ (Panic)";
    case ESP_RST_INT_WDT:   return "ABSTURZ (Interrupt-Watchdog)";
    case ESP_RST_TASK_WDT:  return "ABSTURZ (Task-Watchdog)";
    case ESP_RST_WDT:       return "ABSTURZ (Watchdog)";
    case ESP_RST_BROWNOUT:  return "SPANNUNG ZU NIEDRIG (Brownout) – Stromversorgung prüfen";
    case ESP_RST_USB:       return "Neustart über USB";
    default:                return "anderer Grund";
  }
}

static bool staUp() { return homeSsid.length() && WiFi.status() == WL_CONNECTED; }

static String htmlEscape(const String& in) {
  String o; o.reserve(in.length() + 8);
  for (char c : in) { if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;"; else if (c == '&') o += "&amp;"; else if (c == '"') o += "&quot;"; else o += c; }
  return o;
}

static void startAp() {
  if (apOn) return;
  WiFi.mode(homeSsid.length() ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  apOk = WiFi.softAP(AP_SSID, AP_PASS, 6, 0, 4);
  if (WIFI_LOW_POWER) WiFi.setTxPower(WIFI_POWER_8_5dBm);
  dns.start(53, "*", WiFi.softAPIP());           // jeder Name führt zum Rack
  WiFi.setAutoReconnect(false);                  // Heim-WLAN nur alle 2 Minuten versuchen, sonst stört die Suche das Rack-WLAN
  apOn = true;
  logLine(apOk ? "WLAN: eigenes WLAN \"Lumen8-Rack\" an, http://192.168.4.1" : "WLAN: FEHLER, eigenes WLAN startet nicht");
}

static void stopAp() {
  if (!apOn) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  if (WIFI_LOW_POWER) WiFi.setTxPower(WIFI_POWER_8_5dBm);
  WiFi.setAutoReconnect(true);
  apOn = false;
  logLine("WLAN: im Heim-WLAN, eigenes WLAN aus");
}

static void tryHome() {
  WiFi.begin(homeSsid.c_str(), homePass.c_str());
  if (WIFI_LOW_POWER) WiFi.setTxPower(WIFI_POWER_8_5dBm);
  lastStaTryMs = millis();
}

// ---------- Updates (GitHub-Releases von Feineflammen/Lumen8) ----------
#ifndef LUMEN8_BUILD
#define LUMEN8_BUILD 0                                // GitHub Actions setzt hier die Release-Nummer ein
#endif
// Woher Updates kommen. GitHub Actions setzt hier das Repo ein, aus dem gebaut wurde (auch bei Forks).
#ifndef LUMEN8_REPO
#define LUMEN8_REPO Feineflammen/Lumen8
#endif
#define LUMEN8_STR2(x) #x
#define LUMEN8_STR(x) LUMEN8_STR2(x)
#define RELEASES_URL "https://github.com/" LUMEN8_STR(LUMEN8_REPO) "/releases"
static int      latestBuild = -1;                     // neueste Firmware auf GitHub (-1 = noch nicht gefragt)
static uint32_t lastCheckMs = 0;
static bool     checkNow = false, otaNow = false, otaRunning = false;
static String   otaMsg, locationHdr;

static esp_err_t onHttpEvent(esp_http_client_event_t* e) {
  if (e->event_id == HTTP_EVENT_ON_HEADER && strcasecmp(e->header_key, "Location") == 0) locationHdr = e->header_value;
  return ESP_OK;
}

// fragt https://github.com/…/releases/latest und liest aus der Weiterleitung die Nummer (…/tag/firmware-N)
static void checkUpdate() {
  lastCheckMs = millis();
  if (!staUp()) { otaMsg = "Kein Internet: Das Rack ist nicht im Heim-WLAN."; return; }
  locationHdr = "";
  esp_http_client_config_t c = {};
  c.url = RELEASES_URL "/latest";
  c.method = HTTP_METHOD_HEAD;
  c.disable_auto_redirect = true;
  c.event_handler = onHttpEvent;
  c.crt_bundle_attach = esp_crt_bundle_attach;      // Zertifikate prüfen (eingebaute Liste der Stammzertifikate)
  c.timeout_ms = 8000;
  c.buffer_size = 4096;
  c.buffer_size_tx = 1024;
  esp_http_client_handle_t h = esp_http_client_init(&c);
  esp_err_t err = esp_http_client_perform(h);
  int code = esp_http_client_get_status_code(h);
  esp_http_client_cleanup(h);
  int p = locationHdr.indexOf("/tag/firmware-");
  if (p >= 0) {
    latestBuild = locationHdr.substring(p + 14).toInt();
    otaMsg = latestBuild > LUMEN8_BUILD ? String("Update verfügbar: firmware-") + latestBuild : String("Firmware ist aktuell.");
  } else {
    otaMsg = String("Suche fehlgeschlagen (") + esp_err_to_name(err) + ", HTTP " + code + ").";
  }
  Serial.printf("[Lumen8-Rack] Update-Suche: %s\n", otaMsg.c_str());
}

static void installUpdate() {
  if (latestBuild <= 0) { otaMsg = "Keine neuere Firmware bekannt."; return; }
  String url = String(RELEASES_URL "/download/firmware-") + latestBuild + "/lumen8_rack_app.bin";
  Serial.printf("[Lumen8-Rack] Update: lade %s\n", url.c_str());
  otaRunning = true;
  if (STATUS_PIN >= 0) { status.setPixelColor(0, Pixels::Color(0, 0, 40)); status.show(); }   // blau = Update läuft
  ws.disconnect();
  esp_http_client_config_t c = {};
  c.url = url.c_str();
  c.crt_bundle_attach = esp_crt_bundle_attach;
  c.timeout_ms = 20000;
  c.buffer_size = 4096;
  c.buffer_size_tx = 4096;                          // GitHub leitet auf eine sehr lange Download-Adresse weiter
  c.keep_alive_enable = true;
  esp_https_ota_config_t oc = {};
  oc.http_config = &c;
  esp_err_t r = esp_https_ota(&oc);
  if (r == ESP_OK) {
    logLine("Update: installiert, starte neu");
    delay(500);
    ESP.restart();
  }
  otaRunning = false;
  otaMsg = String("Update fehlgeschlagen (") + esp_err_to_name(r) + "). Die bisherige Firmware läuft weiter.";
  Serial.printf("[Lumen8-Rack] %s\n", otaMsg.c_str());
}

static void manageUpdates(uint32_t now) {
  if (otaNow) { otaNow = false; installUpdate(); return; }
  bool due = staUp() && ((lastCheckMs == 0 && now > 20000) || (lastCheckMs && now - lastCheckMs > 24UL * 3600UL * 1000UL));
  if (checkNow || due) { checkNow = false; checkUpdate(); }
}

// Einstellungsseite (Heim-WLAN)
static void sendSetup(const char* msg = nullptr) {
  String ip = staUp() ? WiFi.localIP().toString() : String("–");
  String p;
  p.reserve(2600);
  p += F("<!DOCTYPE html><html lang='de'><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
         "<title>Lumen8-Rack · Einstellungen</title><style>body{font-family:system-ui,sans-serif;background:#0b1117;color:#dfe6ec;max-width:520px;margin:24px auto;padding:0 16px}"
         "h1{color:#dcf97b;font-size:1.3em}label{display:block;margin:14px 0 4px}input{width:100%;box-sizing:border-box;padding:10px;border-radius:8px;border:1px solid #33414c;background:#121b22;color:#fff;font-size:1em}"
         "button,a.b{display:inline-block;margin:16px 8px 0 0;padding:10px 16px;border-radius:8px;border:0;background:#dcf97b;color:#0b1117;font-weight:700;text-decoration:none;font-size:1em}"
         ".g{background:#33414c;color:#dfe6ec}.box{background:#121b22;border:1px solid #33414c;border-radius:10px;padding:12px;margin:12px 0}.m{color:#dcf97b}</style></head><body>"
         "<h1>⚙ Lumen8-Rack · Einstellungen</h1>");
  if (msg) { p += F("<div class='box m'>"); p += msg; p += F("</div>"); }
  p += F("<div class='box'>Heim-WLAN: <b>");
  p += homeSsid.length() ? htmlEscape(homeSsid) : String("nicht eingestellt");
  p += F("</b><br>Status: <b>");
  p += staUp() ? String("verbunden · IP ") + ip : (homeSsid.length() ? String("nicht verbunden") : String("–"));
  p += F("</b><br>Eigenes WLAN „Lumen8-Rack“: <b>");
  p += apOn ? F("an") : F("aus");
  p += F("</b><br>Im Heim-WLAN erreichst du Lumen unter <b>http://lumen8.local</b>");
  if (staUp()) { p += F(" oder <b>http://"); p += ip; p += F("</b>"); }
  p += F("</div><div class='box'><b>Firmware</b><br>Installiert: ");
  p += LUMEN8_BUILD ? String("firmware-") + LUMEN8_BUILD : String("selbst gebaut");
  p += F("<br>Update-Quelle: github.com/" LUMEN8_STR(LUMEN8_REPO) "<br>Neueste auf GitHub: ");
  p += latestBuild > 0 ? String("firmware-") + latestBuild : String("noch nicht gefragt");
  if (otaMsg.length()) { p += F("<br><span class='m'>"); p += htmlEscape(otaMsg); p += F("</span>"); }
  p += F("<form method='post' action='/setup'><input type='hidden' name='action' value='check'><button class='g' type='submit'>Nach Update suchen</button></form>");
  if (latestBuild > LUMEN8_BUILD) p += F("<form method='post' action='/setup'><input type='hidden' name='action' value='install'><button type='submit'>Update installieren</button></form>");
  p += F("<form method='post' action='/update' enctype='multipart/form-data' style='margin-top:14px'>Ohne Internet: <b>lumen8_rack_app.bin</b> hochladen"
         "<input type='file' name='fw' accept='.bin' style='margin-top:8px'><button class='g' type='submit'>Hochladen &amp; installieren</button></form>");
  p += F("</div><form method='post' action='/setup'><label>WLAN-Name (SSID)</label><input name='ssid' maxlength='32' value='");
  p += htmlEscape(homeSsid);
  p += F("'><label>Passwort</label><input name='pass' type='password' maxlength='63' placeholder='leer lassen = unverändert'>"
         "<button type='submit'>Speichern &amp; neu starten</button></form>"
         "<form method='post' action='/setup'><input type='hidden' name='forget' value='1'><button class='g' type='submit'>Heim-WLAN vergessen</button></form>"
         "<a class='b g' href='/'>← zurück zu Lumen</a><p style='color:#7e91a0;font-size:.85em;margin-top:24px'>"
         "Nach dem Neustart wählt sich das Rack ins Heim-WLAN ein. Klappt das nicht, ist nach ca. 30 s wieder das WLAN „Lumen8-Rack“ da.</p></body></html>");
  http.send(200, "text/html; charset=utf-8", p);
}

static void handleSetupPost() {
  if (http.hasArg("action")) {
    String a = http.arg("action");
    if (a == "check") { checkUpdate(); sendSetup(otaMsg.c_str()); return; }
    if (a == "install") { otaNow = true; sendSetup("Update wird geladen und installiert. Das dauert etwa eine Minute, danach startet das Rack neu. Diese Seite dann neu laden."); return; }
  }
  if (http.hasArg("forget")) {
    prefs.remove("ssid"); prefs.remove("pass");
    sendSetup("Heim-WLAN gelöscht. Das Rack startet neu und macht wieder sein eigenes WLAN „Lumen8-Rack“ auf.");
  } else {
    String ssid = http.arg("ssid"); ssid.trim();
    if (!ssid.length()) { sendSetup("Bitte einen WLAN-Namen eingeben."); return; }
    prefs.putString("ssid", ssid);
    if (http.arg("pass").length() || ssid != homeSsid) prefs.putString("pass", http.arg("pass"));
    sendSetup("Gespeichert. Das Rack startet neu und wählt sich ins Heim-WLAN ein. Danach: http://lumen8.local oder die IP aus deinem Router.");
  }
  delay(800);
  ESP.restart();
}

static void setupWifi() {
  prefs.begin("lumen8", false);
  homeSsid = prefs.getString("ssid", "");
  homePass = prefs.getString("pass", "");
  WiFi.persistent(false);
  WiFi.setSleep(false);                          // kein Stromsparen: sonst ruckelt das Licht
  WiFi.setHostname(HOSTNAME);

  if (homeSsid.length()) {
    logLine("WLAN: verbinde mit dem Heim-WLAN ...");
    WiFi.mode(WIFI_STA);
    if (WIFI_LOW_POWER) WiFi.setTxPower(WIFI_POWER_8_5dBm);
    tryHome();
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 12000) {
      if (WLAN_LED_PIN >= 0) digitalWrite(WLAN_LED_PIN, (millis() / 100) % 2);
      delay(50);
    }
  }
  if (staUp()) {
    lastStaOkMs = staSinceMs = millis();
    Serial.print("[Lumen8-Rack] WLAN: im Heim-WLAN, IP "); Serial.println(WiFi.localIP());
  } else {
    if (homeSsid.length()) logLine("WLAN: Heim-WLAN nicht erreichbar");
    startAp();
  }
  MDNS.begin(HOSTNAME);
  MDNS.addService("http", "tcp", 80);

  http.on("/", sendLumen);
  http.on("/setup", HTTP_GET, []() { sendSetup(); });
  http.on("/setup", HTTP_POST, handleSetupPost);
  http.on("/api/info", []() {
    String j = String("{\"lumen8rack\":true,\"version\":6,\"build\":") + LUMEN8_BUILD + ",\"latest\":" + latestBuild +
               ",\"update\":" + (latestBuild > LUMEN8_BUILD ? "true" : "false") + ",\"updating\":" + (otaRunning || otaNow ? "true" : "false") +
               ",\"mode\":\"" + (staUp() ? "heim" : "ap") + "\",\"ip\":\"" + (staUp() ? WiFi.localIP().toString() : String("192.168.4.1")) + "\"}";
    http.sendHeader("Cache-Control", "no-store");
    http.send(200, "application/json", j);
  });
  http.on("/api/update/check", HTTP_POST, []() { checkNow = true; http.send(200, "application/json", "{\"ok\":true}"); });
  http.on("/api/update/install", HTTP_POST, []() {
    if (latestBuild > LUMEN8_BUILD) { otaNow = true; http.send(200, "application/json", "{\"ok\":true}"); }
    else http.send(409, "application/json", "{\"ok\":false}");
  });
  // Update von Hand: lumen8_rack_app.bin hochladen
  http.on("/update", HTTP_POST, []() {
    bool ok = !Update.hasError();
    http.send(200, "text/html; charset=utf-8", ok
      ? "<meta charset='utf-8'><body style='font-family:sans-serif;background:#0b1117;color:#dcf97b;padding:24px'>Update installiert. Das Rack startet neu &#8230; <a href='/' style='color:#dcf97b'>zurück zu Lumen</a> (in 20 Sekunden)</body>"
      : "<meta charset='utf-8'><body style='font-family:sans-serif;background:#0b1117;color:#ff8080;padding:24px'>Update fehlgeschlagen. Hast du lumen8_rack_app.bin genommen (nicht die Komplett-Datei)? <a href='/setup' style='color:#dcf97b'>zurück</a></body>");
    if (ok) { delay(800); ESP.restart(); }
  }, []() {
    HTTPUpload& u = http.upload();
    if (u.status == UPLOAD_FILE_START) { ws.disconnect(); otaRunning = true; Update.begin(UPDATE_SIZE_UNKNOWN); }
    else if (u.status == UPLOAD_FILE_WRITE) { Update.write(u.buf, u.currentSize); }
    else if (u.status == UPLOAD_FILE_END) { Update.end(true); otaRunning = false; }
    else if (u.status == UPLOAD_FILE_ABORTED) { Update.abort(); otaRunning = false; }
  });
  http.onNotFound([]() {                          // alles andere (auch Handy-Prüfseiten) → Lumen
    http.sendHeader("Location", apOn && !staUp() ? "http://192.168.4.1/" : "/", true);
    http.send(302, "text/plain", "");
  });
  http.begin();
  ws.begin();
  ws.onEvent(onWs);
  logLine("Webserver (Port 80) und WebSocket (Port 81) laufen. Fertig.");
}

// Heim-WLAN überwachen: eigenes WLAN an, wenn das Heim-WLAN weg ist, und wieder aus, wenn es zurück ist
static void manageWifi(uint32_t now) {
  static uint32_t last = 0;
  if (now - last < 1000) return;
  last = now;
  if (!homeSsid.length()) return;                 // kein Heim-WLAN eingestellt: eigenes WLAN bleibt an
  if (staUp()) {
    if (!lastStaOkMs || now - lastStaOkMs > 2000) staSinceMs = now;
    lastStaOkMs = now;
    if (apOn && WiFi.softAPgetStationNum() == 0 && now - staSinceMs > 10000) stopAp();
  } else {
    if (!apOn && now - lastStaOkMs > 30000) { logLine("WLAN: Heim-WLAN seit 30 s weg"); startAp(); }
    // Heim-WLAN erneut versuchen, aber nur, wenn gerade niemand im Rack-WLAN ist (der Versuch kann es kurz stören)
    if (apOn && WiFi.softAPgetStationNum() == 0 && now - lastStaTryMs > 120000) tryHome();
  }
}

static void report(uint32_t now) {
  static uint32_t last = 0;
  if (now - last < 5000) return;
  last = now;
  if (lastUsbFrameMs && now - lastUsbFrameMs < 5000) return;     // Lumen schickt per USB: nicht dazwischenfunken
  Serial.printf("[Lumen8-Rack] Version 6 (Build %d) · läuft seit %lu s · letzter Neustart: %s\n", LUMEN8_BUILD, (unsigned long)(now / 1000), resetReason());
  if (staUp()) Serial.printf("[Lumen8-Rack] Heim-WLAN \"%s\": verbunden, IP %s, Signal %d dBm\n", homeSsid.c_str(), WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
  else if (homeSsid.length()) Serial.printf("[Lumen8-Rack] Heim-WLAN \"%s\": nicht verbunden\n", homeSsid.c_str());
  Serial.printf("[Lumen8-Rack] Eigenes WLAN \"%s\": %s · Geräte darin: %d\n", AP_SSID, apOn ? (apOk ? "an" : "FEHLER") : "aus", apOn ? (int)WiFi.softAPgetStationNum() : 0);
  Serial.printf("[Lumen8-Rack] Lichtdaten: %lu per WLAN, %lu per USB · benutzte LEDs: %u\n", (unsigned long)wsFrames, (unsigned long)usbFrames, usedPixels);
}

static void showWlanLed(uint32_t now) {
  if (WLAN_LED_PIN < 0) return;
  bool on;
  if (staUp() || (apOn && WiFi.softAPgetStationNum() > 0)) on = true;                 // im Heim-WLAN oder Gerät im Rack-WLAN
  else if (homeSsid.length() && !apOn) on = (now / 100) % 2;                           // verbindet gerade
  else on = (now % 2000) < 80;                                                         // Rack-WLAN wartet
  digitalWrite(WLAN_LED_PIN, on ? HIGH : LOW);
}

static void showDataLed(uint32_t now) {
  if (DATA_LED_PIN < 0) return;
  bool receiving = lastFrameMs != 0 && now - lastFrameMs < 1000;
  bool on = receiving ? ((now / 60) % 2) : ((now / 500) % 2);   // schnell flackern bei Daten, sonst langsam blinken
  digitalWrite(DATA_LED_PIN, on);
}

void setup() {
  Serial.setRxBufferSize(2048);          // Platz für mehrere Frames, falls die LEDs gerade schreiben
#if defined(ARDUINO_USB_MODE) && ARDUINO_USB_MODE == 0
  Serial.enableReboot(false);            // nur im TinyUSB-Modus: nicht neu starten, wenn Chrome den Port öffnet
#endif
  Serial.begin(115200);                  // USB, die Baudrate ist hier egal
  delay(1500);                           // Zeit, damit der Serielle Monitor nach dem Neustart wieder da ist
  logLine("Start · Version 6");
  Serial.print("[Lumen8-Rack] Letzter Neustart: "); Serial.println(resetReason());
  memset(dmx, 0, sizeof(dmx));
  for (int i = 0; i < 256; i++) gammaLut[i] = gamma8(i);
  strip.begin(MAX_PIXELS);
  if (STATUS_PIN >= 0) { status.begin(1); status.setPixelColor(0, Pixels::Color(25, 0, 0)); status.show(); }
  logLine("Selbsttest der LEDs ...");
  selfTest();
  if (DATA_LED_PIN >= 0) pinMode(DATA_LED_PIN, OUTPUT);
  if (WLAN_LED_PIN >= 0) pinMode(WLAN_LED_PIN, OUTPUT);
  setupWifi();
}

void loop() {
  if (apOn) dns.processNextRequest();
  http.handleClient();
  ws.loop();
  readUsb();

  static uint32_t lastShow = 0;
  uint32_t now = millis();
  bool lost = lastFrameMs == 0 || now - lastFrameMs > 2000;
  bool dark = lost && (!HOLD_ON_LOSS || lastFrameMs == 0);

  // Neue Daten sofort zeigen, sonst einmal pro Sekunde auffrischen
  if (fresh || now - lastShow > 1000) {
    fresh = false;
    lastShow = now;
    showLeds(dark);
  }
  showStatus(now);
  showDataLed(now);
  showWlanLed(now);
  manageWifi(now);
  manageUpdates(now);
  report(now);
}
