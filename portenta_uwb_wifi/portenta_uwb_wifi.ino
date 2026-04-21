// ============================================================
//  Portenta C33 + UWB Shield — WiFi + BLE Hybrid
//
//  FIX: WiFi deferred until AFTER UWB session starts!
//  WiFiC3 conflicts with UWB Shield GPIO pin 6 (IRQ).
//  Starting WiFi before NI handshake blocks UWB communication.
//
//  NEW FLOW:
//  1. UWB hardware initializes
//  2. BLE starts advertising
//  3. iPhone connects via BLE → NI handshake → UWB starts
//  4. ONLY THEN WiFi starts (no more IRQ conflict!)
//  5. WiFi streams distance as backup
//
//  *** CHANGE ssid[] and pass[] BELOW ***
// ============================================================

#include <WiFiC3.h>       // Portenta C33 WiFi (Renesas)
#include <ArduinoBLE.h>
#include <PortentaUWBShield.h>

// ──────────────────────────────────────────
//  WiFi Settings — CHANGE THESE!
// ──────────────────────────────────────────
char ssid[] = "Nishita_A35";       // <-- Your WiFi name
char pass[] = "12345678";          // <-- Your WiFi password

const int TCP_PORT = 12345;

// ──────────────────────────────────────────
//  State
// ──────────────────────────────────────────
WiFiServer wifiServer(TCP_PORT);
WiFiClient wifiClients[3];           // Up to 3 WiFi clients
int numWifiClients = 0;

uint16_t numBLEConnected = 0;
volatile float lastDistance = -1.0f;
volatile bool  hasNewDistance = false;
bool uwbSessionActive = false;
bool uwbHardwareOn = false;
bool wifiStarted = false;
bool wifiRequested = false;          // Flag: rangingHandler requests WiFi start
String savedIP = "";                 // Store IP from initial WiFi connect

// ──────────────────────────────────────────
//  WiFi: Start (called AFTER UWB session starts)
// ──────────────────────────────────────────
void startWiFi() {
  if (wifiStarted) return;  // Already started

  Serial.println("\n[WiFi] UWB is active — restarting WiFi now!");
  Serial.print("[WiFi] Reconnecting to ");
  Serial.print(ssid);
  Serial.print("...");

  WiFi.begin(ssid, pass);

  // Wait up to 15 seconds (don't block too long — UWB is running)
  int wifiAttempts = 0;
  while (WiFi.status() != WL_CONNECTED && wifiAttempts < 30) {
    delay(500);
    Serial.print(".");
    wifiAttempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println(" Connected!");
    Serial.print("[WiFi] IP: ");
    Serial.println(WiFi.localIP());

    wifiServer.begin();
    wifiStarted = true;

    Serial.println("[WiFi] TCP Server on port " + String(TCP_PORT));
    Serial.println("[WiFi] Ready for iPhone WiFi connection!");

#if defined(ARDUINO_PORTENTA_C33)
    for (int i = 0; i < 3; i++) {
      digitalWrite(LEDG, LOW);
      delay(100);
      digitalWrite(LEDG, HIGH);
      delay(100);
    }
#endif
  } else {
    Serial.println(" FAILED! Will retry in 10 seconds...");
  }
}

// ──────────────────────────────────────────
//  UWB Ranging Callback
//  Called when SR150 measures distance to iPhone's U1 chip
// ──────────────────────────────────────────
void rangingHandler(UWBRangingData &rangingData) {
  if (rangingData.measureType() != (uint8_t)uwb::MeasurementType::TWO_WAY) {
    return;
  }

  RangingMeasures twr = rangingData.twoWayRangingMeasure();

  for (int j = 0; j < rangingData.available(); j++) {
    if (twr[j].status == 0 && twr[j].distance != 0xFFFF) {
      lastDistance = twr[j].distance / 100.0f;  // cm -> meters
      hasNewDistance = true;

      // Mark UWB as active (sessionStarted callback may not fire)
      if (!uwbSessionActive) {
        uwbSessionActive = true;
        Serial.println("[NI] *** UWB ranging is ACTIVE! ***");
        // Signal main loop to start WiFi (don't call startWiFi here — it blocks!)
        wifiRequested = true;
      }

      Serial.print("[NI] Distance: ");
      Serial.print(twr[j].distance);
      Serial.print(" cm (");
      Serial.print(lastDistance, 2);
      Serial.println(" m)");
    }
  }
}

// ──────────────────────────────────────────
//  BLE Connection Callbacks
// ──────────────────────────────────────────
void clientConnected(BLEDevice dev) {
  Serial.print("[BLE] iPhone connected: ");
  Serial.println(dev.address());
  numBLEConnected++;

#if defined(ARDUINO_PORTENTA_C33)
  digitalWrite(LEDB, LOW);    // blue = BLE connected
  digitalWrite(LEDG, HIGH);
#endif
}

void clientDisconnected(BLEDevice dev) {
  Serial.print("[BLE] iPhone disconnected: ");
  Serial.println(dev.address());

  // KEY: Do NOT stop UWB session!
  numBLEConnected--;

  if (numBLEConnected == 0) {
    Serial.println("[BLE] No BLE clients, keeping UWB alive");

    // IMPORTANT: Stop WiFi so next BLE reconnection + NI handshake
    // can use GPIO pin 6 without WiFi interference!
    if (wifiStarted) {
      Serial.println("[WiFi] Stopping WiFi (free GPIO 6 for next NI handshake)...");
      WiFi.disconnect();
      wifiStarted = false;
      delay(200);
      Serial.println("[WiFi] Stopped. Will restart after next UWB measurement.");
    }
  }

#if defined(ARDUINO_PORTENTA_C33)
  if (numBLEConnected == 0) {
    digitalWrite(LEDB, HIGH);   // blue off
    digitalWrite(LEDG, LOW);    // green = ready
  }
#endif
}

void sessionStarted(BLEDevice dev) {
  uwbSessionActive = true;
  Serial.println("\n[NI] *** UWB ranging session STARTED! ***");

#if defined(ARDUINO_PORTENTA_C33)
  digitalWrite(LEDR, LOW);  // red flash = UWB active
  delay(100);
  digitalWrite(LEDR, HIGH);
#endif

  // ── NOW start WiFi (UWB is safely running) ──
  // UWB ranging runs independently over radio.
  // WiFi can now use GPIO without blocking UWB IRQ.
  if (!wifiStarted) {
    delay(500);  // Let UWB session stabilize
    startWiFi();
  }
}

void sessionStopped(BLEDevice dev) {
  uwbSessionActive = false;
  Serial.println("[NI] UWB ranging session STOPPED");
}

// ──────────────────────────────────────────
//  WiFi: Check & manage clients
// ──────────────────────────────────────────
void handleWiFiClients() {
  // Accept new clients
  WiFiClient newClient = wifiServer.available();
  if (newClient) {
    for (int i = 0; i < 3; i++) {
      if (!wifiClients[i] || !wifiClients[i].connected()) {
        wifiClients[i] = newClient;
        Serial.print("[WiFi] Client connected (slot ");
        Serial.print(i);
        Serial.println(")");

        String welcome = "{\"event\":\"connected\",\"ip\":\"" +
                          WiFi.localIP().toString() +
                          "\",\"name\":\"Portenta_UWB_NI\",\"tcpPort\":" +
                          String(TCP_PORT) + "}\n";
        wifiClients[i].print(welcome);
        break;
      }
    }
  }

  // Read commands from WiFi clients
  for (int i = 0; i < 3; i++) {
    if (wifiClients[i] && wifiClients[i].connected() && wifiClients[i].available()) {
      String cmd = wifiClients[i].readStringUntil('\n');
      cmd.trim();
      Serial.print("[WiFi] Received command: ");
      Serial.println(cmd);

      if (cmd == "status") {
        String status = "{\"event\":\"status\",\"uwbActive\":" +
                         String(uwbSessionActive ? "true" : "false") +
                         ",\"bleClients\":" + String(numBLEConnected) +
                         ",\"lastDistance\":" + String(lastDistance, 3) +
                         ",\"uptime\":" + String(millis() / 1000) + "}\n";
        wifiClients[i].print(status);
      }
    }
  }
}

// ──────────────────────────────────────────
//  WiFi: Stream distance to all clients
// ──────────────────────────────────────────
void streamDistanceToWiFi() {
  static unsigned long lastStream = 0;

  // Stream at 5Hz (every 200ms)
  if (millis() - lastStream < 200) return;
  lastStream = millis();

  String json = "{\"event\":\"distance\","
                "\"d\":" + String(lastDistance, 3) + ","
                "\"cm\":" + String((int)(lastDistance * 100)) + ","
                "\"uwb\":" + (uwbSessionActive ? "true" : "false") + ","
                "\"ble\":" + String(numBLEConnected) + ","
                "\"ts\":" + String(millis()) + "}\n";

  for (int i = 0; i < 3; i++) {
    if (wifiClients[i] && wifiClients[i].connected()) {
      wifiClients[i].print(json);
    }
  }
}

// ──────────────────────────────────────────
//  Setup
// ──────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000);
  Serial.println("\n=== Portenta UWB — WiFi + BLE Hybrid ===");

  // ── LED setup ──
#if defined(ARDUINO_PORTENTA_C33)
  pinMode(LEDR, OUTPUT);  digitalWrite(LEDR, HIGH);
  pinMode(LEDG, OUTPUT);  digitalWrite(LEDG, HIGH);
  pinMode(LEDB, OUTPUT);  digitalWrite(LEDB, HIGH);
#endif

  // ══════════════════════════════════════════════════════════
  //  Step 1: Connect WiFi FIRST just to get IP address
  //  Then disconnect WiFi so it doesn't block UWB IRQ (GPIO 6)
  // ══════════════════════════════════════════════════════════
  Serial.print("[WiFi] Connecting to ");
  Serial.print(ssid);
  Serial.print(" to get IP...");

  WiFi.begin(ssid, pass);

  int wifiAttempts = 0;
  while (WiFi.status() != WL_CONNECTED && wifiAttempts < 30) {
    delay(500);
    Serial.print(".");
    wifiAttempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    savedIP = WiFi.localIP().toString();
    Serial.println(" Connected!");
    Serial.println("");
    Serial.println("╔══════════════════════════════════════════╗");
    Serial.println("║  WiFi IP Address: " + savedIP);
    Serial.println("║  Enter this IP in Ploos app!             ");
    Serial.println("╚══════════════════════════════════════════╝");
    Serial.println("");
  } else {
    Serial.println(" FAILED! Will retry after UWB starts.");
  }

  // ── STOP WiFi to free GPIO pin 6 for UWB ──
  Serial.println("[WiFi] Stopping WiFi temporarily (GPIO 6 conflict with UWB)...");
  WiFi.disconnect();
  delay(1000);  // Let WiFi radio fully release

  // ══════════════════════════════════════════════════════════
  //  Step 2: Initialize UWB hardware
  // ══════════════════════════════════════════════════════════
  Serial.println("[UWB] Initializing hardware...");
  UWB.begin();
  uwbHardwareOn = true;
  Serial.println("[UWB] Hardware initialized");
  delay(2000);  // Give UWB firmware time to fully settle

  // ══════════════════════════════════════════════════════════
  //  Step 3: Setup BLE + NI (WiFi is OFF now — no IRQ conflict!)
  // ══════════════════════════════════════════════════════════
  UWB.registerRangingCallback(rangingHandler);

  UWBNearbySessionManager.onConnect(clientConnected);
  UWBNearbySessionManager.onDisconnect(clientDisconnected);
  UWBNearbySessionManager.onSessionStart(sessionStarted);
  UWBNearbySessionManager.onSessionStop(sessionStopped);

  UWBNearbySessionManager.begin("Portenta_UWB_NI");

  Serial.println("[BLE] Advertising as 'Portenta_UWB_NI'");
  Serial.println("");
  Serial.println("=== READY ===");
  Serial.println("1. Open Ploos app → UWB Test tab");
  Serial.println("2. Enter IP: " + savedIP);
  Serial.println("3. Tap 'Option 2: WiFi + BLE Hybrid'");
  Serial.println("4. WiFi will auto-restart when UWB starts measuring");
  Serial.println("");
  Serial.println("[WiFi] OFF (will restart after UWB starts)");

#if defined(ARDUINO_PORTENTA_C33)
  digitalWrite(LEDG, LOW);  // green = ready for BLE
#endif
}

// ──────────────────────────────────────────
//  Main Loop
// ──────────────────────────────────────────
void loop() {
  delay(100);

  // Poll BLE + NI protocol
  UWBNearbySessionManager.poll();

  // ── Start WiFi from main loop (requested by rangingHandler) ──
  // We do this here (not in the callback) to avoid blocking UWB ranging
  if (wifiRequested && !wifiStarted) {
    wifiRequested = false;
    Serial.println("[WiFi] UWB is measuring — starting WiFi from main loop...");
    startWiFi();
  }

  // Handle WiFi clients (only if WiFi is running)
  if (wifiStarted && WiFi.status() == WL_CONNECTED) {
    handleWiFiClients();
    streamDistanceToWiFi();
  }

  // Retry WiFi if it failed or dropped
  if (!wifiStarted && uwbSessionActive) {
    static unsigned long lastWifiRetry = 0;
    if (millis() - lastWifiRetry > 15000) {  // Retry every 15 seconds
      lastWifiRetry = millis();
      Serial.println("[WiFi] Retrying WiFi connection...");
      startWiFi();
    }
  } else if (wifiStarted && WiFi.status() != WL_CONNECTED) {
    static unsigned long lastWifiReconnect = 0;
    if (millis() - lastWifiReconnect > 10000) {
      lastWifiReconnect = millis();
      Serial.println("[WiFi] Connection lost, reconnecting...");
      WiFi.begin(ssid, pass);
    }
  }

  // Debug print to serial
  static unsigned long lastPrint = 0;
  if (hasNewDistance && millis() - lastPrint > 2000) {
    lastPrint = millis();
    Serial.print("[Status] Distance: ");
    Serial.print(lastDistance, 2);
    Serial.print("m | UWB: ");
    Serial.print(uwbSessionActive ? "ON" : "OFF");
    Serial.print(" | BLE: ");
    Serial.print(numBLEConnected);
    Serial.print(" | WiFi: ");
    Serial.println(wifiStarted && WiFi.status() == WL_CONNECTED ? "ON" : "OFF");
    hasNewDistance = false;
  }
}
