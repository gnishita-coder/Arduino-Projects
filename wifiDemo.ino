

#include <WiFiC3.h> 
#include <ArduinoJson.h>

// Replace with your Wi-Fi network credentials
// const char* ssid = "Keyut's MAC mini";     
// const char* password = "fury1234";
const char* ssid = "Nishita's Mac mini";     
const char* password = "Nishi1234";  

WiFiServer server(80);

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("🔍 Scanning Wi-Fi networks...");
  int n = WiFi.scanNetworks();
  if (n == 0) {
    Serial.println("❌ No networks found");
  } else {
    Serial.println("✅ Networks found:");
    for (int i = 0; i < n; ++i) {
      Serial.print(i + 1);
      Serial.print(": ");
      Serial.print(WiFi.SSID(i));
      Serial.print(" (");
      Serial.print(WiFi.RSSI(i));
      Serial.println(" dBm)");
    }
  }

  // Start WiFi connection
  Serial.print("🔗 Connecting to WiFi: ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);

  // Wait until connected
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\n✅ Connected to WiFi!");
  Serial.print("📡 IP Address: ");
  Serial.println(WiFi.localIP());

  // Start web server
  server.begin();
}

void loop() {
  WiFiClient client = server.available();
  if (client) {
    Serial.println("📥 New client connected");

    String request = client.readStringUntil('\r');
    Serial.println("Request: " + request);

    // Example JSON data
    DynamicJsonDocument doc(256);
    doc["uwb_distance"] = 2.45;
    doc["status"] = "ok";

    String jsonResponse;
    serializeJson(doc, jsonResponse);

    // Send HTTP response
    client.println("HTTP/1.1 200 OK");
    client.println("Content-Type: application/json");
    client.println("Connection: close");
    client.println();
    client.println(jsonResponse);

    delay(10);
    client.stop();
    Serial.println("❌ Client disconnected");
  }
}



