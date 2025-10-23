// gateway.ino  (ESP32) -- gateway node + mesh node + HTTP server
#include "painlessMesh.h"
#include <ArduinoJson.h>
#include <WiFi.h>
#include <WebServer.h>

#define   MESH_PREFIX     "KRSTI_MESH"
#define   MESH_PASSWORD   "dance123"
#define   MESH_PORT       5555

painlessMesh  mesh;
WebServer server(80);

String nodeName = "Gateway";

unsigned long lastSyncBroadcast = 0;
const unsigned long SYNC_INTERVAL = 1000; // ms

unsigned long currentEpochMs() {
  // For simplicity, use millis() as epoch base on gateway.
  return millis();
}

void handleInject() {
  if (server.method() != HTTP_POST) {
    server.send(405, "text/plain", "Method Not Allowed");
    return;
  }
  String body = server.arg("plain");
  if (body.length() == 0) {
    server.send(400, "text/plain", "Empty body");
    return;
  }
  // Optional: validate JSON
  Serial.println("Inject body:");
  Serial.println(body);
  // Broadcast to mesh
  mesh.sendBroadcast(body);
  server.send(200, "application/json", "{\"status\":\"ok\"}");
}

void handleRoot() {
  server.send(200, "text/plain", "KRSTI Gateway");
}

void receivedCallback(uint32_t from, String &msg) {
  Serial.printf("Mesh msg from %u: %s\n", from, msg.c_str());
}

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_AP_STA); // gateway create hotspot or use router
  // Option 1: create AP (hotspot) so laptop can connect directly
  WiFi.softAP("KRSTI_GW", "gwpassword");
  Serial.println("AP IP: " + WiFi.softAPIP().toString());
  // Option 2: if you want connect to existing WiFi, use WiFi.begin(ssid,pwd)

  mesh.setDebugMsgTypes( ERROR | STARTUP );
  mesh.init(MESH_PREFIX, MESH_PASSWORD, MESH_PORT);
  mesh.onReceive(&receivedCallback);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/inject", HTTP_POST, handleInject);
  server.begin();
  Serial.println("HTTP server started on port 80");
}

void loop() {
  mesh.update();
  server.handleClient();

  // periodic sync broadcast
  if (millis() - lastSyncBroadcast > SYNC_INTERVAL) {
    lastSyncBroadcast = millis();
    StaticJsonDocument<128> doc;
    doc["type"]="sync";
    doc["time"] = currentEpochMs();
    String out; serializeJson(doc, out);
    mesh.sendBroadcast(out);
    Serial.println("Broadcast sync: " + out);
  }
}
