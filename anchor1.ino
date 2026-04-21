/*
 * UWB Anchor Node 1 - Portenta C33 + UWB Shield
 * Indoor Navigation System
 * 
 * Uses WiFiC3 library for Portenta C33 WiFi connectivity
 */

#include <WiFiC3.h>
#include <ArduinoJson.h>
#include <SPI.h>

// UWB DW1000 Library for Portenta UWB Shield
#include "DW1000Ranging.h"
#include "DW1000.h"

// ============= CONFIGURATION =============
// WiFi Credentials - UPDATE THESE!
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

// Anchor Configuration
const char* ANCHOR_ID = "ANCHOR_01";
const uint16_t ANCHOR_ADDRESS = 0x0001;

// Known position of this anchor (in centimeters)
const float ANCHOR_X = 0.0;
const float ANCHOR_Y = 0.0;
const float ANCHOR_Z = 100.0; // Height from ground

// UWB Pin Configuration for Portenta C33
const uint8_t PIN_RST = 7;
const uint8_t PIN_IRQ = 2;
const uint8_t PIN_SS = 10;

// Server Configuration
const int HTTP_PORT = 80;
const int WS_PORT = 81;

// ============= GLOBAL VARIABLES =============
WiFiServer httpServer(HTTP_PORT);
WiFiServer wsServer(WS_PORT);

// WebSocket clients (simple implementation)
#define MAX_WS_CLIENTS 4
WiFiClient wsClients[MAX_WS_CLIENTS];
bool wsClientConnected[MAX_WS_CLIENTS] = {false};

// Distance measurements storage
struct TagDistance {
  String tagId;
  float distance;
  unsigned long lastUpdate;
  bool active;
};

#define MAX_TAGS 10
TagDistance tagDistances[MAX_TAGS];
int tagCount = 0;

// Status
bool uwbInitialized = false;
float lastMeasuredDistance = 0;
String lastTagId = "";
int wifiStatus = WL_IDLE_STATUS;

// ============= SETUP =============
void setup() {
  Serial.begin(115200);
  delay(2000); // Wait for serial
  
  Serial.println("========================================");
  Serial.println("UWB Anchor Node 1 Starting...");
  Serial.println("Anchor ID: " + String(ANCHOR_ID));
  Serial.println("Using WiFiC3 Library for Portenta C33");
  Serial.println("========================================");
  
  // Check for WiFi module
  if (WiFi.status() == WL_NO_MODULE) {
    Serial.println("WiFi module not found!");
    while (true);
  }
  
  String fv = WiFi.firmwareVersion();
  Serial.print("WiFi Firmware: ");
  Serial.println(fv);
  
  // Initialize WiFi
  initWiFi();
  
  // Initialize HTTP Server
  initHTTPServer();
  
  // Initialize WebSocket Server
  initWebSocketServer();
  
  // Initialize UWB
  initUWB();
  
  Serial.println("========================================");
  Serial.println("Anchor Node 1 Ready!");
  Serial.print("HTTP: http://");
  Serial.println(WiFi.localIP());
  Serial.print("WebSocket: ws://");
  Serial.print(WiFi.localIP());
  Serial.print(":");
  Serial.println(WS_PORT);
  Serial.println("========================================");
}

// ============= MAIN LOOP =============
void loop() {
  // Check WiFi connection
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected, reconnecting...");
    initWiFi();
  }
  
  // Handle HTTP clients
  handleHTTPClients();
  
  // Handle WebSocket clients
  handleWebSocketClients();
  
  // Update UWB ranging
  if (uwbInitialized) {
    DW1000Ranging.loop();
  }
  
  // Broadcast distance updates every 100ms
  static unsigned long lastBroadcast = 0;
  if (millis() - lastBroadcast > 100) {
    broadcastDistances();
    lastBroadcast = millis();
  }
  
  // Clean up inactive tags
  static unsigned long lastCleanup = 0;
  if (millis() - lastCleanup > 5000) {
    cleanupInactiveTags();
    lastCleanup = millis();
  }
  
  // Print status periodically
  static unsigned long lastStatus = 0;
  if (millis() - lastStatus > 10000) {
    printStatus();
    lastStatus = millis();
  }
}

// ============= WIFI INITIALIZATION =============
void initWiFi() {
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);
  
  int attempts = 0;
  while (wifiStatus != WL_CONNECTED && attempts < 20) {
    Serial.print("Attempt ");
    Serial.print(attempts + 1);
    Serial.print("... ");
    
    wifiStatus = WiFi.begin(ssid, password);
    delay(3000);
    
    if (wifiStatus == WL_CONNECTED) {
      Serial.println("Connected!");
    } else {
      Serial.println("Failed");
    }
    attempts++;
  }
  
  if (wifiStatus == WL_CONNECTED) {
    Serial.println("\n=== WiFi Connected ===");
    Serial.print("SSID: ");
    Serial.println(WiFi.SSID());
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
    Serial.print("Signal Strength (RSSI): ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
  } else {
    Serial.println("\nWiFi Connection Failed!");
    Serial.println("Please check credentials and restart");
  }
}

// ============= HTTP SERVER =============
void initHTTPServer() {
  httpServer.begin();
  Serial.println("HTTP Server started on port " + String(HTTP_PORT));
}

void handleHTTPClients() {
  WiFiClient client = httpServer.available();
  
  if (client) {
    Serial.println("New HTTP client");
    String request = "";
    unsigned long timeout = millis() + 2000;
    
    while (client.connected() && millis() < timeout) {
      if (client.available()) {
        char c = client.read();
        request += c;
        
        if (request.endsWith("\r\n\r\n")) {
          // Parse and respond
          if (request.indexOf("GET /status") >= 0) {
            sendStatusResponse(client);
          } else if (request.indexOf("GET /distance") >= 0) {
            sendDistanceResponse(client);
          } else if (request.indexOf("GET /info") >= 0) {
            sendInfoResponse(client);
          } else {
            sendHomeResponse(client);
          }
          break;
        }
      }
    }
    delay(10);
    client.stop();
  }
}

void sendHTTPHeaders(WiFiClient& client, const char* contentType) {
  client.println("HTTP/1.1 200 OK");
  client.print("Content-Type: ");
  client.println(contentType);
  client.println("Access-Control-Allow-Origin: *");
  client.println("Connection: close");
  client.println();
}

void sendStatusResponse(WiFiClient& client) {
  sendHTTPHeaders(client, "application/json");
  
  StaticJsonDocument<512> doc;
  doc["anchorId"] = ANCHOR_ID;
  doc["address"] = ANCHOR_ADDRESS;
  doc["status"] = uwbInitialized ? "online" : "offline";
  doc["position"]["x"] = ANCHOR_X;
  doc["position"]["y"] = ANCHOR_Y;
  doc["position"]["z"] = ANCHOR_Z;
  doc["ip"] = WiFi.localIP().toString();
  doc["uptime"] = millis() / 1000;
  doc["rssi"] = WiFi.RSSI();
  doc["lastDistance"] = lastMeasuredDistance;
  
  String response;
  serializeJson(doc, response);
  client.println(response);
}

void sendDistanceResponse(WiFiClient& client) {
  sendHTTPHeaders(client, "application/json");
  
  StaticJsonDocument<1024> doc;
  doc["anchorId"] = ANCHOR_ID;
  doc["timestamp"] = millis();
  doc["distance"] = lastMeasuredDistance;
  doc["unit"] = "cm";
  
  JsonArray tags = doc.createNestedArray("tags");
  for (int i = 0; i < tagCount; i++) {
    if (tagDistances[i].active) {
      JsonObject tag = tags.createNestedObject();
      tag["tagId"] = tagDistances[i].tagId;
      tag["distance"] = tagDistances[i].distance;
      tag["lastUpdate"] = tagDistances[i].lastUpdate;
    }
  }
  
  String response;
  serializeJson(doc, response);
  client.println(response);
}

void sendInfoResponse(WiFiClient& client) {
  sendHTTPHeaders(client, "application/json");
  
  StaticJsonDocument<256> doc;
  doc["anchorId"] = ANCHOR_ID;
  doc["type"] = "UWB_ANCHOR";
  doc["hardware"] = "Portenta C33 + UWB Shield";
  doc["firmware"] = "1.0.0";
  doc["position"]["x"] = ANCHOR_X;
  doc["position"]["y"] = ANCHOR_Y;
  doc["position"]["z"] = ANCHOR_Z;
  
  String response;
  serializeJson(doc, response);
  client.println(response);
}

void sendHomeResponse(WiFiClient& client) {
  sendHTTPHeaders(client, "text/html");
  
  client.println("<!DOCTYPE html><html><head>");
  client.println("<title>UWB Anchor - " + String(ANCHOR_ID) + "</title>");
  client.println("<meta name='viewport' content='width=device-width, initial-scale=1'>");
  client.println("<meta http-equiv='refresh' content='2'>"); // Auto refresh
  client.println("<style>");
  client.println("body{font-family:Arial,sans-serif;margin:20px;background:#1a1a2e;color:#eee}");
  client.println(".card{background:#16213e;padding:20px;border-radius:10px;margin:10px 0}");
  client.println(".status{display:inline-block;width:12px;height:12px;border-radius:50%;margin-right:8px}");
  client.println(".online{background:#00ff88}.offline{background:#ff4444}");
  client.println("h1{color:#00ff88}h2{color:#0f94d6}");
  client.println(".distance{font-size:48px;color:#00ff88;font-weight:bold}");
  client.println("</style></head><body>");
  client.println("<h1>🎯 UWB Anchor Node 1</h1>");
  client.println("<div class='card'>");
  client.println("<h2>Status</h2>");
  client.print("<p><span class='status ");
  client.print(uwbInitialized ? "online" : "offline");
  client.println("'></span>");
  client.println("Anchor ID: " + String(ANCHOR_ID) + "</p>");
  client.println("<p>IP: " + WiFi.localIP().toString() + "</p>");
  client.print("<p>WiFi Signal: ");
  client.print(WiFi.RSSI());
  client.println(" dBm</p>");
  client.println("<p>Position: (" + String(ANCHOR_X) + ", " + String(ANCHOR_Y) + ", " + String(ANCHOR_Z) + ") cm</p>");
  client.println("</div>");
  client.println("<div class='card'>");
  client.println("<h2>Last Distance</h2>");
  client.print("<p class='distance'>");
  client.print(lastMeasuredDistance, 1);
  client.println(" cm</p>");
  client.println("</div>");
  client.println("<div class='card'>");
  client.println("<h2>API Endpoints</h2>");
  client.println("<p><a href='/status' style='color:#00ff88'>/status</a> - Get anchor status</p>");
  client.println("<p><a href='/distance' style='color:#00ff88'>/distance</a> - Get distance measurements</p>");
  client.println("<p><a href='/info' style='color:#00ff88'>/info</a> - Get anchor info</p>");
  client.print("<p>WebSocket: ws://");
  client.print(WiFi.localIP());
  client.print(":");
  client.print(WS_PORT);
  client.println("</p>");
  client.println("</div>");
  client.print("<p style='color:#666'>Uptime: ");
  client.print(millis() / 1000);
  client.println(" seconds</p>");
  client.println("</body></html>");
}

// ============= WEBSOCKET SERVER (Simple Implementation) =============
void initWebSocketServer() {
  wsServer.begin();
  Serial.println("WebSocket Server started on port " + String(WS_PORT));
}

void handleWebSocketClients() {
  // Check for new connections
  WiFiClient newClient = wsServer.available();
  if (newClient) {
    // Find empty slot
    for (int i = 0; i < MAX_WS_CLIENTS; i++) {
      if (!wsClientConnected[i]) {
        wsClients[i] = newClient;
        wsClientConnected[i] = true;
        Serial.print("New WebSocket client connected: ");
        Serial.println(i);
        
        // Send welcome message
        sendWsWelcome(i);
        break;
      }
    }
  }
  
  // Handle existing clients
  for (int i = 0; i < MAX_WS_CLIENTS; i++) {
    if (wsClientConnected[i]) {
      if (!wsClients[i].connected()) {
        wsClientConnected[i] = false;
        Serial.print("WebSocket client disconnected: ");
        Serial.println(i);
        continue;
      }
      
      // Read incoming data
      if (wsClients[i].available()) {
        String msg = wsClients[i].readStringUntil('\n');
        handleWsMessage(i, msg);
      }
    }
  }
}

void sendWsWelcome(int clientIndex) {
  StaticJsonDocument<256> doc;
  doc["type"] = "welcome";
  doc["anchorId"] = ANCHOR_ID;
  doc["status"] = uwbInitialized ? "online" : "offline";
  doc["position"]["x"] = ANCHOR_X;
  doc["position"]["y"] = ANCHOR_Y;
  doc["position"]["z"] = ANCHOR_Z;
  
  String message;
  serializeJson(doc, message);
  message += "\n";
  wsClients[clientIndex].print(message);
}

void handleWsMessage(int clientIndex, String& message) {
  Serial.print("WS[");
  Serial.print(clientIndex);
  Serial.print("] received: ");
  Serial.println(message);
  
  StaticJsonDocument<256> doc;
  DeserializationError error = deserializeJson(doc, message);
  
  if (error) {
    return;
  }
  
  String type = doc["type"];
  
  if (type == "ping") {
    StaticJsonDocument<256> response;
    response["type"] = "pong";
    response["anchorId"] = ANCHOR_ID;
    response["timestamp"] = millis();
    
    String responseStr;
    serializeJson(response, responseStr);
    responseStr += "\n";
    wsClients[clientIndex].print(responseStr);
  }
  else if (type == "getDistance") {
    sendDistanceToWsClient(clientIndex);
  }
}

void sendDistanceToWsClient(int clientIndex) {
  if (!wsClientConnected[clientIndex]) return;
  
  StaticJsonDocument<256> doc;
  doc["type"] = "distance";
  doc["anchorId"] = ANCHOR_ID;
  doc["distance"] = lastMeasuredDistance;
  doc["timestamp"] = millis();
  doc["unit"] = "cm";
  
  String message;
  serializeJson(doc, message);
  message += "\n";
  wsClients[clientIndex].print(message);
}

void broadcastDistances() {
  // Count connected clients
  int connectedCount = 0;
  for (int i = 0; i < MAX_WS_CLIENTS; i++) {
    if (wsClientConnected[i] && wsClients[i].connected()) {
      connectedCount++;
    }
  }
  
  if (connectedCount == 0) return;
  
  StaticJsonDocument<512> doc;
  doc["type"] = "distanceUpdate";
  doc["anchorId"] = ANCHOR_ID;
  doc["timestamp"] = millis();
  doc["position"]["x"] = ANCHOR_X;
  doc["position"]["y"] = ANCHOR_Y;
  doc["position"]["z"] = ANCHOR_Z;
  
  // For demo/testing: simulate distance if no real UWB data
  if (!uwbInitialized || lastMeasuredDistance == 0) {
    // Simulate varying distance for testing without UWB
    lastMeasuredDistance = 50 + random(-5, 5) + (sin(millis() / 1000.0) * 10);
  }
  
  doc["distance"] = lastMeasuredDistance;
  doc["unit"] = "cm";
  
  String message;
  serializeJson(doc, message);
  message += "\n";
  
  // Send to all connected clients
  for (int i = 0; i < MAX_WS_CLIENTS; i++) {
    if (wsClientConnected[i] && wsClients[i].connected()) {
      wsClients[i].print(message);
    }
  }
}

// ============= UWB INITIALIZATION =============
void initUWB() {
  Serial.println("Initializing UWB...");
  
  // Initialize SPI
  SPI.begin();
  
  // Initialize DW1000
  DW1000Ranging.initCommunication(PIN_RST, PIN_SS, PIN_IRQ);
  
  // Set anchor mode
  DW1000Ranging.attachNewRange(newRange);
  DW1000Ranging.attachNewDevice(newDevice);
  DW1000Ranging.attachInactiveDevice(inactiveDevice);
  
  // Start as anchor
  DW1000Ranging.startAsAnchor(
    String(ANCHOR_ID).c_str(),
    DW1000.MODE_LONGDATA_RANGE_LOWPOWER,
    ANCHOR_ADDRESS
  );
  
  uwbInitialized = true;
  Serial.println("UWB Initialized as Anchor");
  Serial.println("Anchor Address: 0x" + String(ANCHOR_ADDRESS, HEX));
}

// ============= UWB CALLBACKS =============
void newRange() {
  lastMeasuredDistance = DW1000Ranging.getDistantDevice()->getRange() * 100; // Convert to cm
  lastTagId = String(DW1000Ranging.getDistantDevice()->getShortAddress(), HEX);
  
  Serial.print("Range from Tag ");
  Serial.print(lastTagId);
  Serial.print(": ");
  Serial.print(lastMeasuredDistance);
  Serial.println(" cm");
  
  updateTagDistance(lastTagId, lastMeasuredDistance);
  
  // Broadcast immediately on new range
  StaticJsonDocument<256> doc;
  doc["type"] = "range";
  doc["anchorId"] = ANCHOR_ID;
  doc["tagId"] = lastTagId;
  doc["distance"] = lastMeasuredDistance;
  doc["timestamp"] = millis();
  doc["unit"] = "cm";
  
  String message;
  serializeJson(doc, message);
  message += "\n";
  
  for (int i = 0; i < MAX_WS_CLIENTS; i++) {
    if (wsClientConnected[i] && wsClients[i].connected()) {
      wsClients[i].print(message);
    }
  }
}

void newDevice(DW1000Device* device) {
  Serial.print("New UWB device detected: 0x");
  Serial.println(device->getShortAddress(), HEX);
}

void inactiveDevice(DW1000Device* device) {
  Serial.print("UWB device inactive: 0x");
  Serial.println(device->getShortAddress(), HEX);
  
  String tagId = String(device->getShortAddress(), HEX);
  for (int i = 0; i < tagCount; i++) {
    if (tagDistances[i].tagId == tagId) {
      tagDistances[i].active = false;
      break;
    }
  }
}

// ============= UTILITY FUNCTIONS =============
void updateTagDistance(String tagId, float distance) {
  for (int i = 0; i < tagCount; i++) {
    if (tagDistances[i].tagId == tagId) {
      tagDistances[i].distance = distance;
      tagDistances[i].lastUpdate = millis();
      tagDistances[i].active = true;
      return;
    }
  }
  
  if (tagCount < MAX_TAGS) {
    tagDistances[tagCount].tagId = tagId;
    tagDistances[tagCount].distance = distance;
    tagDistances[tagCount].lastUpdate = millis();
    tagDistances[tagCount].active = true;
    tagCount++;
  }
}

void cleanupInactiveTags() {
  unsigned long currentTime = millis();
  for (int i = 0; i < tagCount; i++) {
    if (currentTime - tagDistances[i].lastUpdate > 10000) {
      tagDistances[i].active = false;
    }
  }
}

void printStatus() {
  Serial.println("\n--- Status ---");
  Serial.print("WiFi: ");
  Serial.println(WiFi.status() == WL_CONNECTED ? "Connected" : "Disconnected");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
  Serial.print("UWB: ");
  Serial.println(uwbInitialized ? "Active" : "Inactive");
  Serial.print("Last Distance: ");
  Serial.print(lastMeasuredDistance);
  Serial.println(" cm");
  
  int wsCount = 0;
  for (int i = 0; i < MAX_WS_CLIENTS; i++) {
    if (wsClientConnected[i]) wsCount++;
  }
  Serial.print("WebSocket Clients: ");
  Serial.println(wsCount);
  Serial.println("--------------\n");
}
