// #include <WiFiC3.h>
// #include <ArduinoJson.h>
// #include <math.h>
// #include <EEPROM.h>

// // ---------- WiFi ----------
// const char* ssid = "Nishita's Mac mini";
// const char* password = "Nishi1234";
// // const char* ssid = "Nishita's A35";
// // const char* password = "12345678";

// WiFiServer server(80);

// double destLat = 0.0, destLon = 0.0;
// bool destinationSet = false;
// double currentLat = 0.0, currentLon = 0.0;

// const int GREEN_LED = 5;
// const int RED_LED = 6;

// #define VALID_FLAG_ADDR 0
// #define LAT_ADDR 1
// #define LON_ADDR 9

// unsigned long lastDistanceSend = 0;

// // ---------- EEPROM ----------
// void saveToEEPROM(double lat, double lon) {
//   EEPROM.write(VALID_FLAG_ADDR, 0xAA);

//   uint8_t* latBytes = (uint8_t*)&lat;
//   uint8_t* lonBytes = (uint8_t*)&lon;

//   for (int i = 0; i < 8; i++) {
//     EEPROM.write(LAT_ADDR + i, latBytes[i]);
//     EEPROM.write(LON_ADDR + i, lonBytes[i]);
//   }
//   Serial.println("✅ Destination saved to EEPROM");
// }

// void loadFromEEPROM() {
//   byte flag = EEPROM.read(VALID_FLAG_ADDR);
//   if (flag != 0xAA) {
//     Serial.println("ℹ️ No valid destination in EEPROM");
//     return;
//   }

//   double lat = 0.0, lon = 0.0;
//   uint8_t latBytes[8], lonBytes[8];

//   for (int i = 0; i < 8; i++) {
//     latBytes[i] = EEPROM.read(LAT_ADDR + i);
//     lonBytes[i] = EEPROM.read(LON_ADDR + i);
//   }

//   memcpy(&lat, latBytes, 8);
//   memcpy(&lon, lonBytes, 8);

//   if (lat == 0.0 && lon == 0.0) {
//     Serial.println("⚠️ Zero coordinates in EEPROM, ignoring");
//     return;
//   }

//   destLat = lat;
//   destLon = lon;
//   destinationSet = true;

//   digitalWrite(GREEN_LED, HIGH);
//   digitalWrite(RED_LED, LOW);

//   Serial.print("✅ Loaded destination from EEPROM: ");
//   Serial.print(lat, 6);
//   Serial.print(", ");
//   Serial.println(lon, 6);
// }

// // ---------- Distance ----------
// double toRadians(double d) {
//   return d * M_PI / 180.0;
// }

// double calculateDistance(double lat1, double lon1, double lat2, double lon2) {
//   double dLat = toRadians(lat2 - lat1);
//   double dLon = toRadians(lon2 - lon1);
//   lat1 = toRadians(lat1);
//   lat2 = toRadians(lat2);

//   double a = sin(dLat / 2) * sin(dLat / 2) +
//              cos(lat1) * cos(lat2) *
//              sin(dLon / 2) * sin(dLon / 2);

//   return 6371000.0 * 2 * atan2(sqrt(a), sqrt(1 - a));
// }

// // ---------- Destination ----------
// void setDestination(double lat, double lon) {
//   destLat = lat;
//   destLon = lon;
//   destinationSet = true;

//   digitalWrite(GREEN_LED, HIGH);
//   digitalWrite(RED_LED, LOW);

//   saveToEEPROM(lat, lon);
//   Serial.println("✅ Destination set and saved to EEPROM");
// }

// void clearDestination() {
//   destLat = 0;
//   destLon = 0;
//   destinationSet = false;

//   digitalWrite(GREEN_LED, LOW);
//   digitalWrite(RED_LED, LOW);

//   EEPROM.write(VALID_FLAG_ADDR, 0x00);
//   Serial.println("🗑 Destination cleared from EEPROM");
// }

// void updateLocation(double lat, double lon) {
//   currentLat = lat;
//   currentLon = lon;

//   if (destinationSet) {
//     double dist = calculateDistance(currentLat, currentLon, destLat, destLon);
//     if (dist < 2.0) {
//       digitalWrite(GREEN_LED, LOW);
//       digitalWrite(RED_LED, HIGH);
//       Serial.println("🎯 Destination reached!");
//     } else {
//       digitalWrite(GREEN_LED, HIGH);
//       digitalWrite(RED_LED, LOW);
//     }
//   }
// }

// // ---------- WiFi ----------
// bool connectToWiFi() {
//   Serial.println("\n=== WiFi Connection Attempt ===");

//   digitalWrite(GREEN_LED, LOW);
//   digitalWrite(RED_LED, LOW);

//   if (WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
//     Serial.println("Already connected to WiFi");
//     digitalWrite(GREEN_LED, HIGH);
//     return true;
//   }

//   // ❌ DO NOT disconnect — causes drop on adapter
//   // WiFi.disconnect();

//   Serial.print("Connecting to SSID: ");
//   Serial.println(ssid);

//   WiFi.begin(ssid, password);

//   unsigned long startTime = millis();
//   while (WiFi.status() != WL_CONNECTED) {
//     delay(500);
//     Serial.print(".");
//     digitalWrite(RED_LED, !digitalRead(RED_LED));

//     if (millis() - startTime > 15000) {
//       Serial.println("\n❌ WiFi connection timeout!");
//       digitalWrite(RED_LED, HIGH);
//       return false;
//     }
//   }

//   Serial.println("\n✅ WiFi connected!");

//   startTime = millis();
//   while (WiFi.localIP() == IPAddress(0, 0, 0, 0)) {
//     delay(500);
//     if (millis() - startTime > 5000) {
//       Serial.println("\n⚠️ No IP assigned!");
//       digitalWrite(RED_LED, HIGH);
//       return false;
//     }
//   }

//   digitalWrite(GREEN_LED, HIGH);
//   Serial.print("IP Address: ");
//   Serial.println(WiFi.localIP());
//   Serial.print("RSSI: ");
//   Serial.println(WiFi.RSSI());

//   return true;
// }

// String getIPAddressString() {
//   IPAddress ip = WiFi.localIP();
//   return (ip == IPAddress(0, 0, 0, 0)) ? "0.0.0.0" :
//          String(ip[0]) + "." + String(ip[1]) + "." +
//          String(ip[2]) + "." + String(ip[3]);
// }

// // ---------- Helper function to parse parameters ----------
// String getParamValue(String request, String paramName) {
//   int paramStart = request.indexOf(paramName + "=");
//   if (paramStart == -1) return "";
  
//   paramStart += paramName.length() + 1;
//   int paramEnd = request.indexOf("&", paramStart);
//   if (paramEnd == -1) paramEnd = request.indexOf(" ", paramStart);
//   if (paramEnd == -1) paramEnd = request.length();
  
//   return request.substring(paramStart, paramEnd);
// }

// // ---------- Updated HTTP Handler ----------
// void handleHttpRequest(WiFiClient client) {
//   Serial.println("📥 HTTP client connected");

//   String request = "";
//   unsigned long timeout = millis();

//   while (client.connected() && millis() - timeout < 2000) {
//     if (client.available()) {
//       char c = client.read();
//       request += c;
//       if (c == '\n' && request.endsWith("\r\n\r\n")) {
//         break;
//       }
//     }
//   }

//   Serial.print("📋 Request: ");
//   Serial.println(request);

//   client.println("HTTP/1.1 200 OK");
//   client.println("Content-Type: application/json");
//   client.println("Connection: close");
//   client.println();

//   if (request.indexOf("GET /setDestination") >= 0) {
//     String latStr = getParamValue(request, "lat");
//     String lonStr = getParamValue(request, "lon");
    
//     if (latStr.length() > 0 && lonStr.length() > 0) {
//       double lat = latStr.toDouble();
//       double lon = lonStr.toDouble();
      
//       Serial.print("🎯 Received destination: ");
//       Serial.print(lat, 10);
//       Serial.print(", ");
//       Serial.println(lon, 10);
      
//       setDestination(lat, lon);
//       client.println("{\"status\":\"success\",\"message\":\"Destination set\",\"device\":\"Portenta C33\"}");
//       Serial.println("✅ Destination set via HTTP");
//     } else {
//       client.println("{\"status\":\"error\",\"message\":\"Missing lat or lon parameter\",\"device\":\"Portenta C33\"}");
//       Serial.println("❌ Missing lat/lon parameters");
//     }
//   }
//   else if (request.indexOf("GET /clearDestination") >= 0) {
//     clearDestination();
//     client.println("{\"status\":\"success\",\"message\":\"Destination cleared\",\"device\":\"Portenta C33\"}");
//     Serial.println("🗑 Destination cleared via HTTP");
//   }
//   else if (request.indexOf("GET /getDestination") >= 0) {
//     client.print("{\"destinationSet\":");
//     client.print(destinationSet ? "true" : "false");
//     client.print(",\"destLat\":");
//     client.print(destLat, 10);
//     client.print(",\"destLon\":");
//     client.print(destLon, 10);
//     client.println(",\"device\":\"Portenta C33\"}");
//     Serial.println("📤 Sent destination status");
//   }
//   else if (request.indexOf("GET /saveDestination") >= 0) {
//     String latStr = getParamValue(request, "lat");
//     String lonStr = getParamValue(request, "lon");
    
//     if (latStr.length() > 0 && lonStr.length() > 0) {
//       double lat = latStr.toDouble();
//       double lon = lonStr.toDouble();
      
//       Serial.print("💾 Received saveDestination: ");
//       Serial.print(lat, 10);
//       Serial.print(", ");
//       Serial.println(lon, 10);
      
//       setDestination(lat, lon);
//       client.println("{\"status\":\"success\",\"message\":\"Destination saved\",\"device\":\"Portenta C33\"}");
//       Serial.println("✅ Destination saved via HTTP");
//     } else {
//       client.println("{\"status\":\"error\",\"message\":\"Missing lat or lon parameter\",\"device\":\"Portenta C33\"}");
//       Serial.println("❌ Missing lat/lon parameters in saveDestination");
//     }
//   }
//   else if (request.indexOf("GET /") >= 0) {
//     client.println("{\"status\":\"ok\",\"message\":\"Portenta C33 HTTP Server\",\"device\":\"Portenta C33\"}");
//     Serial.println("📤 Default response sent");
//   }
//   else {
//     client.println("{\"status\":\"error\",\"message\":\"Unknown request\",\"device\":\"Portenta C33\"}");
//     Serial.println("❌ Unknown request format");
//   }

//   delay(10);
//   client.stop();
//   Serial.println("📤 HTTP response sent and connection closed");
// }

// // ---------- Setup ----------
// void setup() {
//   Serial.begin(115200);

//   unsigned long serialWaitStart = millis();
//   while (!Serial && millis() - serialWaitStart < 3000) {}

//   pinMode(GREEN_LED, OUTPUT);
//   pinMode(RED_LED, OUTPUT);
//   digitalWrite(GREEN_LED, LOW);
//   digitalWrite(RED_LED, LOW);

//   delay(5000);   // IMPORTANT for adapter power

//   Serial.println("=== Arduino HTTP Server ===");
//   Serial.println("EEPROM support enabled");

//   loadFromEEPROM();

//   if (connectToWiFi()) {
//     server.begin();
//     Serial.println("✅ HTTP server started on port 80");
//   } else {
//     digitalWrite(RED_LED, HIGH);
//     Serial.println("❌ Failed to connect to WiFi");
//   }
// }

// // ---------- Loop ----------
// void loop() {
//   static unsigned long lastWiFiCheck = 0;
//   if (millis() - lastWiFiCheck > 10000) {
//     lastWiFiCheck = millis();
//     if (WiFi.status() != WL_CONNECTED || WiFi.localIP() == IPAddress(0,0,0,0)) {
//       connectToWiFi();
//     }
//   }

//   WiFiClient client = server.available();
//   if (client) {
//     handleHttpRequest(client);
//   }

//   delay(10);
// }




#include <WiFiC3.h>
#include <ArduinoJson.h>
#include <math.h>
#include <EEPROM.h>

// ---------- WiFi ----------
const char* ssid = "Nishita's Mac mini";
const char* password = "Nishi1234";
// const char* ssid = "Nishita's A35";
// const char* password = "12345678";

WiFiServer server(80);

double destLat = 0.0, destLon = 0.0;
bool destinationSet = false;
double currentLat = 0.0, currentLon = 0.0;

const int GREEN_LED = 5;
const int RED_LED = 6;

#define VALID_FLAG_ADDR 0
#define LAT_ADDR 1
#define LON_ADDR 9

unsigned long lastDistanceSend = 0;

// ---------- EEPROM ----------
void saveToEEPROM(double lat, double lon) {
  EEPROM.write(VALID_FLAG_ADDR, 0xAA);

  uint8_t* latBytes = (uint8_t*)&lat;
  uint8_t* lonBytes = (uint8_t*)&lon;

  for (int i = 0; i < 8; i++) {
    EEPROM.write(LAT_ADDR + i, latBytes[i]);
    EEPROM.write(LON_ADDR + i, lonBytes[i]);
  }

  Serial.println("✅ Destination saved to EEPROM");
}

void loadFromEEPROM() {
  byte flag = EEPROM.read(VALID_FLAG_ADDR);
  if (flag != 0xAA) {
    Serial.println("ℹ️ No valid destination in EEPROM");
    return;
  }

  double lat = 0.0, lon = 0.0;
  uint8_t latBytes[8], lonBytes[8];

  for (int i = 0; i < 8; i++) {
    latBytes[i] = EEPROM.read(LAT_ADDR + i);
    lonBytes[i] = EEPROM.read(LON_ADDR + i);
  }

  memcpy(&lat, latBytes, 8);
  memcpy(&lon, lonBytes, 8);

  if (lat == 0.0 && lon == 0.0) {
    Serial.println("⚠️ Zero coordinates in EEPROM, ignoring");
    return;
  }

  destLat = lat;
  destLon = lon;
  destinationSet = true;

  digitalWrite(GREEN_LED, HIGH);
  digitalWrite(RED_LED, LOW);

  Serial.print("✅ Loaded destination from EEPROM: ");
  Serial.print(lat, 6);
  Serial.print(", ");
  Serial.println(lon, 6);
}

// ---------- Distance ----------
double toRadians(double d) {
  return d * M_PI / 180.0;
}

double calculateDistance(double lat1, double lon1, double lat2, double lon2) {
  double dLat = toRadians(lat2 - lat1);
  double dLon = toRadians(lon2 - lon1);
  lat1 = toRadians(lat1);
  lat2 = toRadians(lat2);

  double a = sin(dLat / 2) * sin(dLat / 2) +
             cos(lat1) * cos(lat2) *
             sin(dLon / 2) * sin(dLon / 2);

  return 6371000.0 * 2 * atan2(sqrt(a), sqrt(1 - a));
}

// ---------- Destination ----------
void setDestination(double lat, double lon) {
  destLat = lat;
  destLon = lon;
  destinationSet = true;

  digitalWrite(GREEN_LED, HIGH);
  digitalWrite(RED_LED, LOW);

  saveToEEPROM(lat, lon);
  Serial.println("✅ Destination set and saved to EEPROM");
}

void clearDestination() {
  destLat = 0;
  destLon = 0;
  destinationSet = false;

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, LOW);

  EEPROM.write(VALID_FLAG_ADDR, 0x00);
  Serial.println("🗑 Destination cleared from EEPROM");
}

void updateLocation(double lat, double lon) {
  currentLat = lat;
  currentLon = lon;

  if (destinationSet) {
    double dist = calculateDistance(currentLat, currentLon, destLat, destLon);
    if (dist < 2.0) {
      digitalWrite(GREEN_LED, LOW);
      digitalWrite(RED_LED, HIGH);
      Serial.println("🎯 Destination reached!");
    } else {
      digitalWrite(GREEN_LED, HIGH);
      digitalWrite(RED_LED, LOW);
    }
  }
}

// ---------- WiFi ----------
bool connectToWiFi() {
  Serial.println("\n=== WiFi Connection Attempt ===");

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, LOW);

  if (WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
    Serial.println("Already connected to WiFi");
    digitalWrite(GREEN_LED, HIGH);
    return true;
  }

  WiFi.disconnect();
  delay(1000);

  Serial.print("Connecting to SSID: ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);

  unsigned long startTime = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    digitalWrite(RED_LED, !digitalRead(RED_LED));

    if (millis() - startTime > 15000) {
      Serial.println("\n❌ WiFi connection timeout!");
      digitalWrite(RED_LED, HIGH);
      return false;
    }
  }

  Serial.println("\n✅ WiFi connected!");

  startTime = millis();
  while (WiFi.localIP() == IPAddress(0, 0, 0, 0)) {
    delay(500);
    if (millis() - startTime > 5000) {
      Serial.println("\n⚠️ No IP assigned!");
      digitalWrite(RED_LED, HIGH);
      return false;
    }
  }

  digitalWrite(GREEN_LED, HIGH);
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
  Serial.print("RSSI: ");
  Serial.println(WiFi.RSSI());

  return true;
}

String getIPAddressString() {
  IPAddress ip = WiFi.localIP();
  return (ip == IPAddress(0, 0, 0, 0)) ? "0.0.0.0" :
         String(ip[0]) + "." + String(ip[1]) + "." +
         String(ip[2]) + "." + String(ip[3]);
}

// ---------- Helper function to parse parameters ----------
String getParamValue(String request, String paramName) {
  int paramStart = request.indexOf(paramName + "=");
  if (paramStart == -1) return "";

  paramStart += paramName.length() + 1;
  int paramEnd = request.indexOf("&", paramStart);
  if (paramEnd == -1) paramEnd = request.indexOf(" ", paramStart);
  if (paramEnd == -1) paramEnd = request.length();

  return request.substring(paramStart, paramEnd);
}

// ---------- HTTP Handler ----------
void handleHttpRequest(WiFiClient client) {
  Serial.println("📥 HTTP client connected");

  String request = "";
  unsigned long timeout = millis();

  // ✅ safer read
  while (client.connected() && millis() - timeout < 2000) {
    while (client.available()) {
      char c = client.read();
      request += c;
    }
  }

  Serial.print("📋 Request: ");
  Serial.println(request);

  client.println("HTTP/1.1 200 OK");
  client.println("Content-Type: application/json");
  client.println("Connection: close");
  client.println();

  if (request.indexOf("GET /setDestination") >= 0) {
    String latStr = getParamValue(request, "lat");
    String lonStr = getParamValue(request, "lon");

    if (latStr.length() > 0 && lonStr.length() > 0) {
      double lat = latStr.toDouble();
      double lon = lonStr.toDouble();

      Serial.print("🎯 Received destination: ");
      Serial.print(lat, 10);
      Serial.print(", ");
      Serial.println(lon, 10);

      setDestination(lat, lon);
      client.println("{\"status\":\"success\",\"message\":\"Destination set\",\"device\":\"Portenta C33\"}");
      Serial.println("✅ Destination set via HTTP");
    } else {
      client.println("{\"status\":\"error\",\"message\":\"Missing lat or lon parameter\",\"device\":\"Portenta C33\"}");
      Serial.println("❌ Missing lat/lon parameters");
    }
  }
  else if (request.indexOf("GET /clearDestination") >= 0) {
    clearDestination();
    client.println("{\"status\":\"success\",\"message\":\"Destination cleared\",\"device\":\"Portenta C33\"}");
    Serial.println("🗑 Destination cleared via HTTP");
  }
  else if (request.indexOf("GET /getDestination") >= 0) {
    client.print("{\"destinationSet\":");
    client.print(destinationSet ? "true" : "false");
    client.print(",\"destLat\":");
    client.print(destLat, 10);
    client.print(",\"destLon\":");
    client.print(destLon, 10);
    client.println(",\"device\":\"Portenta C33\"}");
    Serial.println("📤 Sent destination status");
  }
  else if (request.indexOf("GET /saveDestination") >= 0) {
    String latStr = getParamValue(request, "lat");
    String lonStr = getParamValue(request, "lon");

    if (latStr.length() > 0 && lonStr.length() > 0) {
      double lat = latStr.toDouble();
      double lon = lonStr.toDouble();

      Serial.print("💾 Received saveDestination: ");
      Serial.print(lat, 10);
      Serial.print(", ");
      Serial.println(lon, 10);

      setDestination(lat, lon);
      client.println("{\"status\":\"success\",\"message\":\"Destination saved\",\"device\":\"Portenta C33\"}");
      Serial.println("✅ Destination saved via HTTP");
    } else {
      client.println("{\"status\":\"error\",\"message\":\"Missing lat or lon parameter\",\"device\":\"Portenta C33\"}");
      Serial.println("❌ Missing lat/lon parameters in saveDestination");
    }
  }
  else if (request.indexOf("GET /") >= 0) {
    client.println("{\"status\":\"ok\",\"message\":\"Portenta C33 HTTP Server\",\"device\":\"Portenta C33\"}");
    Serial.println("📤 Default response sent");
  }
  else {
    client.println("{\"status\":\"error\",\"message\":\"Unknown request\",\"device\":\"Portenta C33\"}");
    Serial.println("❌ Unknown request format");
  }

  delay(10);
  client.stop();
  Serial.println("📤 HTTP response sent and connection closed");
}

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);

  unsigned long serialWaitStart = millis();
  while (!Serial && millis() - serialWaitStart < 3000) {}

  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, LOW);

  delay(5000);

  Serial.println("=== Arduino HTTP Server ===");
  Serial.println("EEPROM support enabled");

  loadFromEEPROM();

  if (connectToWiFi()) {
    server.begin();
    Serial.println("✅ HTTP server started on port 80");
  } else {
    digitalWrite(RED_LED, HIGH);
    Serial.println("❌ Failed to connect to WiFi");
  }
}

// ---------- Loop ----------
void loop() {
  static unsigned long lastWiFiCheck = 0;
  if (millis() - lastWiFiCheck > 10000) {
    lastWiFiCheck = millis();
    if (WiFi.status() != WL_CONNECTED) {
      connectToWiFi();
    }
  }

  WiFiClient client = server.available();
  if (client) {
    handleHttpRequest(client);
  }

  delay(10);
}
