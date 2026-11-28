/*
  Lumen 8 · Rack mit WLAN · Version 4
  ===================================
  Neu in Version 4: Die LED-Signale erzeugt jetzt die RMT-Hardware im ESP32, nicht mehr die Software.
  Grund: Sobald das WLAN funkt, stört es das Software-Timing, und die LEDs bekommen falsche Bits.
  Die RMT-Hardware erzeugt das Timing selbst, das WLAN kommt nicht mehr dazwischen.
  Braucht den esp32-Core ab Version 3 (Werkzeuge → Board → Boardverwalter → esp32 von Espressif).
  Neu in Version 3: Der Bericht kommt alle 5 Sekunden im Seriellen Monitor, ohne RESET-Knopf.
  (Solange Lumen per USB Lichtdaten schickt, schweigt er, damit nichts ruckelt.)
  Neu: schreibt beim Start in den Seriellen Monitor (115200), was er gerade tut, und warum er zuletzt neu gestartet ist.
  Neu: WLAN-Sendeleistung reduziert (bekanntes Problem bei Super-Mini-Boards mit kleiner Antenne).
  Der ESP32-S3 im Rack macht sein eigenes WLAN auf und hat Lumen 8 an Bord:
    1. Mit dem Handy, Tablet oder PC ins WLAN "Lumen8-Rack" gehen (Passwort: lumen8rack)
    2. Im Browser http://192.168.4.1 öffnen (oft geht auch http://lumen8.local)
    3. Lumen ist gleich auf "WLAN · Lumen8-Rack" eingestellt: ⚡ ECHTES LICHT → VERBINDEN → SCHARF
  USB geht weiterhin wie bisher (am PC "Enttec DMX USB Pro", am Handy "WebUSB").

  Pixel-Controller wie gehabt: LED 1 = Kanal 1–3 (R, G, B), LED 2 = Kanal 4–6 … bis LED 170.
  Was dranhängt, legst du nur im PATCH von Lumen fest.

  Arduino-IDE (Werkzeuge):
    Board:             "ESP32S3 Dev Module"
    USB CDC On Boot:   "Enabled"
    Flash Size:        "4MB (32Mb)"
    Partition Scheme:  "Huge APP (3MB No OTA/1MB SPIFFS)"   ← NEU und wichtig, sonst passt Lumen nicht rein
  Bibliothek (Bibliotheksverwalter): "WebSockets" von Markus Sattler
  lumen8_page.h (Lumen 8, komprimiert) wird automatisch erzeugt: python3 tools/make_page_h.py app/lumen8.html firmware/lumen8_rack/lumen8_page.h
  Fertige Firmware ohne Arduino-IDE: siehe Releases im GitHub-Repo (baut GitHub Actions bei jeder Änderung).

  Verdrahtung:
    GPIO6 → 330 Ohm → Din der ersten LED (WS2812-Datenbus), GND gemeinsam.
    GPIO7 → 330 Ohm → 3-mm-LED „DATA“ (langes Bein) → kurzes Bein an GND
    GPIO5 → 330 Ohm → 3-mm-LED „WLAN“ (langes Bein) → kurzes Bein an GND

  LEDs vorne im Rack:
    DATA (GPIO7):  flackert schnell = Lichtdaten kommen an (WLAN oder USB), blinkt langsam = keine Daten
    WLAN (GPIO5):  leuchtet = mindestens ein Gerät ist im Rack-WLAN, blitzt alle 2 s kurz = WLAN wartet

  Status-LED auf dem Board (GPIO48):
    ROT blinkt  = keine Daten (weder WLAN noch USB)
    GELB        = Daten kommen an, aber alles 0 (Ausgang in Lumen gesichert?)
    GRÜN        = Daten mit Werten kommen an

  Ungetestet auf echter Hardware. LED-Teil und USB-Empfang sind unverändert aus lumen8_pixel_controller.
*/

#include <Arduino.h>
#include <WiFi.h>
#include <esp_system.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <DNSServer.h>
#include <WebSocketsServer.h>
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

static void setupWifi() {
  logLine("WLAN: starte Access Point ...");
  WiFi.mode(WIFI_AP);
  if (WIFI_LOW_POWER) WiFi.setTxPower(WIFI_POWER_8_5dBm);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  bool ok = WiFi.softAP(AP_SSID, AP_PASS, 6, 0, 4);   // Kanal 6, sichtbar, max. 4 Geräte
  apOk = ok;
  if (WIFI_LOW_POWER) WiFi.setTxPower(WIFI_POWER_8_5dBm);
  logLine(ok ? "WLAN: Access Point \"Lumen8-Rack\" läuft, Adresse http://192.168.4.1" : "WLAN: FEHLER, Access Point konnte nicht starten");
  WiFi.setSleep(false);                          // kein Stromsparen: sonst ruckelt das Licht
  dns.start(53, "*", WiFi.softAPIP());           // jeder Name führt zum Rack
  MDNS.begin(HOSTNAME);
  MDNS.addService("http", "tcp", 80);

  http.on("/", sendLumen);
  http.on("/api/info", []() { http.send(200, "application/json", "{\"lumen8rack\":true,\"version\":1}"); });
  http.onNotFound([]() {                          // alles andere (auch Handy-Prüfseiten) → Lumen
    http.sendHeader("Location", "http://192.168.4.1/", true);
    http.send(302, "text/plain", "");
  });
  http.begin();
  ws.begin();
  ws.onEvent(onWs);
  logLine("Webserver (Port 80) und WebSocket (Port 81) laufen. Fertig.");
}

static void report(uint32_t now) {
  static uint32_t last = 0;
  if (now - last < 5000) return;
  last = now;
  if (lastUsbFrameMs && now - lastUsbFrameMs < 5000) return;     // Lumen schickt per USB: nicht dazwischenfunken
  Serial.printf("[Lumen8-Rack] Version 4 · läuft seit %lu s · letzter Neustart: %s\n", (unsigned long)(now / 1000), resetReason());
  Serial.printf("[Lumen8-Rack] WLAN \"%s\": %s · Sendeleistung %d (x0,25 dBm) · Kanal %d · Geräte im WLAN: %d\n",
                AP_SSID, apOk ? "läuft" : "FEHLER", (int)WiFi.getTxPower(), (int)WiFi.channel(), (int)WiFi.softAPgetStationNum());
  Serial.printf("[Lumen8-Rack] Lichtdaten: %lu per WLAN, %lu per USB · benutzte LEDs: %u\n", (unsigned long)wsFrames, (unsigned long)usbFrames, usedPixels);
}

static void showWlanLed(uint32_t now) {
  if (WLAN_LED_PIN < 0) return;
  static uint32_t last = 0;
  static bool someone = false;
  if (now - last > 500) { last = now; someone = WiFi.softAPgetStationNum() > 0; }
  digitalWrite(WLAN_LED_PIN, someone ? HIGH : ((now % 2000) < 80 ? HIGH : LOW));   // an = Gerät verbunden, Aufblitzen = WLAN wartet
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
  logLine("Start · Version 4");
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
  dns.processNextRequest();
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
  report(now);
}
