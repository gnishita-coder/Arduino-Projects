/*
 * ============================================================
 *  ANCHOR 1 - Portenta C33 + UWB Shield  (v6 - Auto-Reconnect)
 * ============================================================
 *
 *  WiFi:  WiFiC3 library (built-in to Arduino Renesas Core)
 *  UWB:   PortentaUWBShield library by Truesense
 *
 *  BOARD: Tools > Board > Arduino Renesas Portenta Boards
 *                        > Arduino Portenta C33
 *
 *  v6 CHANGES:
 *    - Robust WiFi auto-reconnect (checks every 30s)
 *    - WiFi.disconnect() before reconnect to clear stale state
 *    - HTTP server restart after reconnect
 *    - Watchdog: full WiFi.end()/begin() if 3 reconnects fail
 *    - LED status: Red blink=disconnected, Green blink=connected
 *
 *  IMPORTANT: Connect W.FL WiFi antenna to Portenta C33!
 *
 *  API ENDPOINTS:
 *    GET /          → anchor status JSON
 *    GET /distance  → last UWB distance JSON
 *    GET /ping      → alive check
 * ============================================================
 */

#include "WiFiC3.h"
#include "WiFiClient.h"
#include <PortentaUWBShield.h>

// ==================== CONFIGURATION ==========================
char ssid[] = "Nishita_A35";
char pass[] = "12345678";

const int    ANCHOR_ID   = 1;
const char*  ANCHOR_NAME = "Anchor 1";
const char*  ROOM_NAME   = "Room 1";
const int    SERVER_PORT  = 80;

// WiFi reconnect settings
const unsigned long WIFI_CHECK_INTERVAL   = 30000;  // Check WiFi every 30s
const unsigned long WIFI_CONNECT_TIMEOUT  = 15000;  // 15s timeout per attempt
const int           WIFI_MAX_SOFT_RETRIES = 3;      // Soft retries before hard reset
const unsigned long WIFI_RETRY_DELAY      = 5000;   // 5s between retries

// UWB session parameters
const uint32_t SESSION_ID = 0x100101;
uint8_t myAddr[]          = {0x21, 0x01};
uint8_t tagAddr[]         = {0x10, 0x01};

// ==================== GLOBALS ================================
WiFiServer server(SERVER_PORT);

UWBMacAddress srcAddr(UWBMacAddress::Size::SHORT, myAddr);
UWBMacAddress dstAddr(UWBMacAddress::Size::SHORT, tagAddr);
UWBRangingControlee* mySession = nullptr;

volatile float    lastDistance_m  = -1.0;
volatile uint16_t lastDistance_cm = 0;
volatile bool     rangingActive  = false;
volatile unsigned long lastRangeTime = 0;

bool          wifiConnected      = false;
unsigned long lastWiFiCheck      = 0;
unsigned long lastStatusPrint    = 0;
int           reconnectFailCount = 0;
unsigned long totalReconnects    = 0;
unsigned long lastConnectedTime  = 0;

// ==================== UWB CALLBACK ===========================
void rangingHandler(UWBRangingData &rangingData) {
  if (rangingData.measureType() == (uint8_t)uwb::MeasurementType::TWO_WAY) {
    RangingMeasures twr = rangingData.twoWayRangingMeasure();

    for (int j = 0; j < rangingData.available(); j++) {
      if (twr[j].status == 0 && twr[j].distance != 0xFFFF) {
        lastDistance_cm = twr[j].distance;
        lastDistance_m  = twr[j].distance / 100.0;
        lastRangeTime   = millis();
        rangingActive   = true;

        Serial.print("[UWB] Dist: ");
        Serial.print(lastDistance_cm);
        Serial.print(" cm (");
        Serial.print(lastDistance_m, 2);
        Serial.println(" m)");
      }
    }
  }
}

// ==================== SETUP ==================================
void setup() {
  Serial.begin(115200);
  delay(3000);

  Serial.println("==========================================");
  Serial.println("  UWB Anchor 1 – Portenta C33  (v6)");
  Serial.println("  WiFi Auto-Reconnect Enabled");
  Serial.println("==========================================");

#if defined(ARDUINO_PORTENTA_C33)
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  digitalWrite(LEDR, LOW);   // Red = starting
  digitalWrite(LEDG, HIGH);  // Green off
  digitalWrite(LEDB, HIGH);  // Blue off
#endif

  // --- Check WiFi module ---
  if (WiFi.status() == WL_NO_MODULE) {
    Serial.println("[WiFi] ERROR: WiFi module not found!");
    Serial.println("[WiFi] → Is W.FL antenna connected?");
    while (true) {
      digitalWrite(LEDR, !digitalRead(LEDR));
      delay(500);
    }
  }

  String fv = WiFi.firmwareVersion();
  Serial.print("[WiFi] Firmware: ");
  Serial.println(fv);

  // --- Connect WiFi ---
  connectWiFi();

  // --- Start HTTP server ---
  startHTTPServer();

  // --- Init UWB ---
  initUWB();

  Serial.println("[READY] Anchor 1 operational.");
  Serial.println("==========================================");
}

// ==================== LOOP ===================================
void loop() {
  // --- WiFi health check ---
  if (millis() - lastWiFiCheck > WIFI_CHECK_INTERVAL) {
    lastWiFiCheck = millis();
    checkAndReconnectWiFi();
  }

  // Handle HTTP requests (only if connected)
  if (wifiConnected) {
    handleHTTPClients();
  }

  // LED status
#if defined(ARDUINO_PORTENTA_C33)
  static unsigned long lastLedToggle = 0;
  if (wifiConnected) {
    digitalWrite(LEDR, HIGH);  // Red off
    if (millis() - lastLedToggle > 2000) {
      digitalWrite(LEDG, !digitalRead(LEDG));  // Slow green blink
      lastLedToggle = millis();
    }
  } else {
    digitalWrite(LEDG, HIGH);  // Green off
    if (millis() - lastLedToggle > 300) {
      digitalWrite(LEDR, !digitalRead(LEDR));  // Fast red blink
      lastLedToggle = millis();
    }
  }
#endif

  // Periodic status print
  if (millis() - lastStatusPrint > 10000) {
    printStatus();
    lastStatusPrint = millis();
  }
}

// ==================== WiFi AUTO-RECONNECT ====================

void checkAndReconnectWiFi() {
  int status = WiFi.status();

  if (status == WL_CONNECTED) {
    if (!wifiConnected) {
      Serial.println("[WiFi] Connection restored.");
      wifiConnected = true;
      lastConnectedTime = millis();
      reconnectFailCount = 0;
    }
    return;  // All good
  }

  // WiFi is NOT connected
  if (wifiConnected) {
    Serial.println("[WiFi] *** CONNECTION LOST ***");
    Serial.print("[WiFi] Status code: ");
    Serial.println(status);
    wifiConnected = false;
  }

  // Attempt reconnect
  if (reconnectFailCount >= WIFI_MAX_SOFT_RETRIES) {
    Serial.println("[WiFi] Soft retries exhausted → HARD RESET...");
    hardResetWiFi();
    reconnectFailCount = 0;
  } else {
    softReconnectWiFi();
  }
}

void softReconnectWiFi() {
  Serial.print("[WiFi] Soft reconnect ");
  Serial.print(reconnectFailCount + 1);
  Serial.print("/");
  Serial.println(WIFI_MAX_SOFT_RETRIES);

  // Disconnect cleanly first to clear stale state
  WiFi.disconnect();
  delay(1000);

  // Try to connect
  int status = WiFi.begin(ssid, pass);
  unsigned long startTime = millis();

  while (status != WL_CONNECTED && (millis() - startTime) < WIFI_CONNECT_TIMEOUT) {
    delay(500);
    status = WiFi.status();
  }

  if (status == WL_CONNECTED) {
    wifiConnected = true;
    reconnectFailCount = 0;
    totalReconnects++;
    lastConnectedTime = millis();

    Serial.println("[WiFi] Reconnected!");
    Serial.print("[WiFi] IP: ");
    Serial.println(WiFi.localIP());
    Serial.print("[WiFi] RSSI: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");

    // Restart HTTP server
    startHTTPServer();
  } else {
    reconnectFailCount++;
    Serial.print("[WiFi] Failed (status ");
    Serial.print(status);
    Serial.print("). Retry in ");
    Serial.print(WIFI_CHECK_INTERVAL / 1000);
    Serial.println("s");
  }
}

void hardResetWiFi() {
  Serial.println("[WiFi] === HARD RESET ===");

  WiFi.disconnect();
  delay(500);
  WiFi.end();
  delay(3000);  // Let module fully reset

  for (int attempt = 0; attempt < 3; attempt++) {
    Serial.print("[WiFi] Hard attempt ");
    Serial.print(attempt + 1);
    Serial.println("/3...");

    int status = WiFi.begin(ssid, pass);
    unsigned long startTime = millis();

    while (status != WL_CONNECTED && (millis() - startTime) < WIFI_CONNECT_TIMEOUT) {
      delay(500);
      status = WiFi.status();
    }

    if (status == WL_CONNECTED) {
      wifiConnected = true;
      totalReconnects++;
      lastConnectedTime = millis();

      Serial.println("[WiFi] Hard reconnect SUCCESS!");
      Serial.print("[WiFi] IP: ");
      Serial.println(WiFi.localIP());

      startHTTPServer();
      return;
    }

    Serial.println("[WiFi] Hard attempt failed.");
    WiFi.disconnect();
    delay(2000);
  }

  Serial.println("[WiFi] HARD RESET FAILED. Will retry next cycle.");
}

// Initial WiFi connect (called once in setup)
void connectWiFi() {
  Serial.print("[WiFi] Connecting to ");
  Serial.println(ssid);

  int attempts = 0;
  int status = WL_IDLE_STATUS;

  while (status != WL_CONNECTED && attempts < 10) {
    Serial.print("  Attempt ");
    Serial.print(attempts + 1);
    Serial.print("...");

    status = WiFi.begin(ssid, pass);
    unsigned long startTime = millis();

    while (status != WL_CONNECTED && (millis() - startTime) < WIFI_CONNECT_TIMEOUT) {
      delay(500);
      status = WiFi.status();
    }

    if (status == WL_CONNECTED) {
      Serial.println(" Connected!");
    } else {
      Serial.println(" Failed.");
    }
    attempts++;
  }

  if (status == WL_CONNECTED) {
    wifiConnected = true;
    lastConnectedTime = millis();
    Serial.print("[WiFi] IP Address: ");
    Serial.println(WiFi.localIP());
    Serial.print("[WiFi] Signal (RSSI): ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
  } else {
    Serial.println("[WiFi] Initial connect failed. Auto-retry enabled.");
  }
}

void startHTTPServer() {
  server = WiFiServer(SERVER_PORT);
  server.begin();
  Serial.print("[WiFi] HTTP server started on port ");
  Serial.println(SERVER_PORT);
}

// ==================== UWB INIT ===============================
void initUWB() {
  Serial.println("[UWB] Initializing...");

  UWB.registerRangingCallback(rangingHandler);
  UWB.begin();
  Serial.println("[UWB] begin() called, waiting for ready...");

  uint32_t startWait = millis();
  while (UWB.state() != 0) {
    delay(10);
    if (millis() - startWait > 10000) {
      Serial.println("[UWB] ERROR: Timeout waiting for ready!");
      return;
    }
  }
  Serial.println("[UWB] Module ready.");

  mySession = new UWBRangingControlee(SESSION_ID, srcAddr, dstAddr);
  UWBSessionManager.addSession(*mySession);
  mySession->init();
  mySession->start();

  rangingActive = true;
  Serial.print("[UWB] Session 0x");
  Serial.print(SESSION_ID, HEX);
  Serial.println(" started – waiting for tag...");
}

// ==================== HTTP SERVER ============================
void handleHTTPClients() {
  WiFiClient client = server.available();
  if (!client) return;

  unsigned long timeout = millis() + 3000;
  while (!client.available() && millis() < timeout) delay(1);
  if (!client.available()) { client.stop(); return; }

  String req = client.readStringUntil('\r');
  client.readStringUntil('\n');

  while (client.available()) {
    String headerLine = client.readStringUntil('\r');
    client.readStringUntil('\n');
    if (headerLine.length() <= 1) break;
  }

  String body;
  if      (req.indexOf("GET /distance") >= 0) body = jsonDistance();
  else if (req.indexOf("GET /ping")     >= 0) body = jsonPing();
  else                                        body = jsonStatus();

  client.println("HTTP/1.1 200 OK");
  client.println("Content-Type: application/json");
  client.println("Access-Control-Allow-Origin: *");
  client.println("Connection: close");
  client.print("Content-Length: ");
  client.println(body.length());
  client.println();
  client.print(body);

  delay(5);
  client.stop();
}

// ==================== JSON BUILDERS ==========================
String jsonStatus() {
  String j = "{";
  j += "\"anchor_id\":"  + String(ANCHOR_ID) + ",";
  j += "\"name\":\""     + String(ANCHOR_NAME) + "\",";
  j += "\"room\":\""     + String(ROOM_NAME) + "\",";
  j += "\"ip\":\""       + WiFi.localIP().toString() + "\",";
  j += "\"port\":"       + String(SERVER_PORT) + ",";
  j += "\"wifi_rssi\":"  + String(WiFi.RSSI()) + ",";
  j += "\"uwb_active\":" + String(rangingActive ? "true" : "false") + ",";
  j += "\"session_id\":\"0x" + String(SESSION_ID, HEX) + "\",";
  j += "\"uptime_sec\":" + String(millis() / 1000) + ",";
  j += "\"reconnects\":" + String(totalReconnects) + ",";
  j += "\"online\":true}";
  return j;
}

String jsonDistance() {
  bool valid = (lastDistance_m >= 0) && ((millis() - lastRangeTime) < 5000);
  String j = "{";
  j += "\"anchor_id\":"    + String(ANCHOR_ID) + ",";
  j += "\"name\":\""       + String(ANCHOR_NAME) + "\",";
  j += "\"room\":\""       + String(ROOM_NAME) + "\",";
  j += "\"distance_cm\":"  + (valid ? String(lastDistance_cm) : "null") + ",";
  j += "\"distance_m\":"   + (valid ? String(lastDistance_m, 2) : "null") + ",";
  j += "\"distance_ft\":"  + (valid ? String(lastDistance_m * 3.28084, 2) : "null") + ",";
  j += "\"valid\":"        + String(valid ? "true" : "false") + ",";
  j += "\"age_ms\":"       + String(millis() - lastRangeTime) + "}";
  return j;
}

String jsonPing() {
  return "{\"alive\":true,\"anchor_id\":" + String(ANCHOR_ID) + "}";
}

// ==================== STATUS =================================
void printStatus() {
  Serial.println("--- Anchor 1 Status ---");
  Serial.print("  WiFi : ");
  if (wifiConnected) {
    Serial.print(WiFi.localIP().toString());
    Serial.print(" (RSSI: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm)");
  } else {
    Serial.println("DISCONNECTED - auto-reconnecting...");
  }
  Serial.print("  UWB  : ");
  Serial.println(rangingActive ? "Active" : "Inactive");
  Serial.print("  Dist : ");
  if (lastDistance_m >= 0 && (millis() - lastRangeTime) < 5000) {
    Serial.print(lastDistance_cm);
    Serial.print(" cm (");
    Serial.print(lastDistance_m, 2);
    Serial.println(" m)");
  } else {
    Serial.println("-- (no tag detected)");
  }
  Serial.print("  Up   : ");
  Serial.print(millis() / 1000);
  Serial.println(" sec");
  if (totalReconnects > 0) {
    Serial.print("  Reconn: ");
    Serial.println(totalReconnects);
  }
  Serial.println("-----------------------");
}
