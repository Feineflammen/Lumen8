/*
  MeinGeraet · Beispiel für Firmware-Updates aus GitHub-Releases
  ==============================================================
  Zeigt auf http://<IP-des-Geräts>/ die installierte und die neueste Firmware an,
  mit Knöpfen „Nach Update suchen“ und „Update installieren“, dazu /update zum Hochladen ohne Internet.
  Dein eigenes Programm kommt einfach dazu (setup/loop unten).

  Einmal eintragen: WLAN-Name und Passwort. Mehr nicht: Repo und Build-Nummer setzt der Workflow.
*/
#include <WiFi.h>
#include <WebServer.h>
#include "GitHubOTA.h"

const char* WLAN_NAME = "DEIN-WLAN";
const char* WLAN_PASS = "DEIN-PASSWORT";

WebServer server(80);
int latestBuild = -1;
bool installNow = false;

void handleRoot() {
  String p = "<!DOCTYPE html><meta charset='utf-8'><meta name='viewport' content='width=device-width'><body style='font-family:sans-serif;padding:20px'>";
  p += "<h3>MeinGeraet</h3><p>Installiert: ";
  p += GitHubOTA::build() ? String("firmware-") + GitHubOTA::build() : String("selbst gebaut");
  p += "<br>Neueste auf GitHub: ";
  p += latestBuild > 0 ? String("firmware-") + latestBuild : String("noch nicht gefragt");
  p += "<br>Quelle: github.com/"; p += GitHubOTA::repo();
  p += "<br><i>" + GitHubOTA::lastMessage() + "</i></p>";
  p += "<form method='post' action='/check'><button>Nach Update suchen</button></form>";
  if (latestBuild > GitHubOTA::build()) p += "<form method='post' action='/install'><button>Update installieren</button></form>";
  p += "<p><a href='/update'>Ohne Internet: .bin hochladen</a></p></body>";
  server.send(200, "text/html; charset=utf-8", p);
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.printf("MeinGeraet · Build %d · Quelle github.com/%s\n", GitHubOTA::build(), GitHubOTA::repo());

  WiFi.mode(WIFI_STA);
  WiFi.begin(WLAN_NAME, WLAN_PASS);
  Serial.print("WLAN");
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) { delay(250); Serial.print("."); }
  Serial.println(WiFi.status() == WL_CONNECTED ? String(" verbunden, IP ") + WiFi.localIP().toString() : String(" nicht verbunden"));

  server.on("/", handleRoot);
  server.on("/check", HTTP_POST, []() { latestBuild = GitHubOTA::latest(); server.sendHeader("Location", "/"); server.send(303); });
  server.on("/install", HTTP_POST, []() { installNow = true; server.send(200, "text/html; charset=utf-8", "<meta charset='utf-8'>Update läuft, das Gerät startet gleich neu …"); });
  GitHubOTA::addUploadRoute(server);
  server.begin();

  if (WiFi.status() == WL_CONNECTED) {
    latestBuild = GitHubOTA::latest();                 // beim Start einmal nachsehen
    Serial.println(GitHubOTA::lastMessage());
  }
}

void loop() {
  server.handleClient();
  if (installNow) {                                    // erst nach der Antwort an den Browser installieren
    installNow = false;
    GitHubOTA::install(latestBuild);                   // kommt nur bei Fehler zurück
    Serial.println(GitHubOTA::lastMessage());
  }
  // … dein eigenes Programm …
}
