#include <WiFiC3.h>
#include <DW3000Ng.hpp>
#include <DW3000NgUtils.hpp>
#include <DW3000NgRanging.hpp>

// WiFi credentials
const char* ssid = "Nishita's Mac mini";
const char* password = "Nishi1234";

// UWB pins for Portenta C33 + DW3000 Shield
const uint8_t PIN_SS = 10;  // SPI CS pin
const uint8_t PIN_IRQ = 2;  // Interrupt pin
const uint8_t PIN_RST = 3;  // Reset pin

// Anchor configuration
const uint16_t ANCHOR_ID = 0x0001;  // Unique ID for this anchor
const float ANCHOR_X = 0.0;         // Position in meters
const float ANCHOR_Y = 0.0;
const float ANCHOR_Z = 2.5;         // Height above floor

WiFiServer server(5000);

void setup() {
  Serial.begin(115200);
  while (!Serial);

  Serial.println("=== ANCHOR (Board B) ===");

  // Initialize UWB
  Serial.println("Initializing UWB...");
  DW3000Ng::initializeNoInterrupt(PIN_SS, PIN_RST);
  
  Serial.println("Configuring UWB...");
  DW3000Ng::setDeviceAddress(ANCHOR_ID);
  DW3000Ng::setNetworkId(0xDECA);
  
  DW3000Ng::setAntennaDelay(16436);  // Calibration value
  
  // Set as anchor (responder mode)
  DW3000NgRanging::initRanging(false);  // false = anchor
  
  Serial.println("✅ UWB initialized as ANCHOR");
  Serial.print("Anchor ID: 0x");
  Serial.println(ANCHOR_ID, HEX);
  Serial.print("Position: (");
  Serial.print(ANCHOR_X); Serial.print(", ");
  Serial.print(ANCHOR_Y); Serial.print(", ");
  Serial.print(ANCHOR_Z); Serial.println(")");

  // Initialize WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\n✅ WiFi connected");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());

  server.begin();
  Serial.println("🚀 Ready - Waiting for ranging requests");
}

void loop() {
  // Handle UWB ranging (anchor automatically responds)
  DW3000NgRanging::loop();
  
  // Handle WiFi clients (optional - for debugging)
  WiFiClient client = server.available();
  
  if (client) {
    Serial.println("🔌 WiFi client connected");
    
    while (client.connected()) {
      if (client.available()) {
        String msg = client.readStringUntil('\n');
        Serial.print("📨 Received: ");
        Serial.println(msg);
        
        // Send anchor info
        String response = "ANCHOR:";
        response += String(ANCHOR_X) + "," + String(ANCHOR_Y) + "," + String(ANCHOR_Z);
        client.println(response);
      }
    }
    
    client.stop();
    Serial.println("❌ WiFi client disconnected");
  }
}