// ============================================================
//  Portenta C33 + Portenta UWB Shield — Apple Nearby Interaction
//
//  Uses the Truesense PortentaUWBShield library's built-in
//  NI Accessory Protocol support. The library handles:
//    - BLE advertising and connection (Nordic UART Service)
//    - Generating AccessoryConfigData for iPhone
//    - Receiving iPhone's shareable config
//    - Configuring SR150 UWB chip for NI ranging
//    - Delivering distance measurements via callback
//
//  iPhone side uses NINearbyAccessoryConfiguration to start
//  real UWB ranging with the U1 chip. ~10cm accuracy!
//
//  Based on: examples/NearbyDemo/NearbyDemo.ino
//
//  LIBRARY: PortentaUWBShield by Truesense
//  Install: Arduino IDE → Tools → Manage Libraries → "PortentaUWB"
// ============================================================

#include <ArduinoBLE.h>
#include <PortentaUWBShield.h>

// ----------------------------------------------------------
//  State
// ----------------------------------------------------------
uint16_t numConnected = 0;
volatile float lastDistance = -1.0f;
volatile bool  hasNewDistance = false;

// ----------------------------------------------------------
//  UWB Ranging Callback
//  Called by the library when a distance measurement is ready
//  This fires when the iPhone's U1 chip and our SR150 are
//  actively ranging via Apple Nearby Interaction.
// ----------------------------------------------------------
void rangingHandler(UWBRangingData &rangingData) {
  if (rangingData.measureType() != (uint8_t)uwb::MeasurementType::TWO_WAY) {
    return;
  }

  RangingMeasures twr = rangingData.twoWayRangingMeasure();

  for (int j = 0; j < rangingData.available(); j++) {
    if (twr[j].status == 0 && twr[j].distance != 0xFFFF) {
      lastDistance = twr[j].distance / 100.0f;  // cm → meters
      hasNewDistance = true;

      Serial.print("[NI] Distance: ");
      Serial.print(twr[j].distance);
      Serial.print(" cm (");
      Serial.print(lastDistance, 2);
      Serial.println(" m)");
    }
  }
}

// ----------------------------------------------------------
//  BLE Connection Callbacks
// ----------------------------------------------------------
void clientConnected(BLEDevice dev) {
  Serial.print("[BLE] iPhone connected: ");
  Serial.println(dev.address());

  if (numConnected == 0) {
    // First connection — initialize UWB hardware
    UWB.begin();
    Serial.println("[UWB] Hardware initialized");
  }
  numConnected++;

#if defined(ARDUINO_PORTENTA_C33)
  digitalWrite(LEDB, LOW);   // blue = connected
  digitalWrite(LEDG, HIGH);  // green off
#endif
}

void clientDisconnected(BLEDevice dev) {
  Serial.print("[BLE] iPhone disconnected: ");
  Serial.println(dev.address());

  // Stop this device's NI session
  UWBSession sess = UWBNearbySessionManager.find(dev);
  sess.stop();

  numConnected--;
  if (numConnected == 0) {
    UWB.end();
    Serial.println("[UWB] Hardware stopped (no connections)");
  }

  lastDistance = -1.0f;
  hasNewDistance = false;

#if defined(ARDUINO_PORTENTA_C33)
  digitalWrite(LEDB, HIGH);  // blue off
  digitalWrite(LEDG, LOW);   // green = ready
#endif
}

void sessionStarted(BLEDevice dev) {
  Serial.println("[NI] UWB ranging session STARTED — real-time distance active!");
#if defined(ARDUINO_PORTENTA_C33)
  // Fast green blink to indicate active ranging
  digitalWrite(LEDG, LOW);
#endif
}

void sessionStopped(BLEDevice dev) {
  Serial.println("[NI] UWB ranging session STOPPED");
}

// ----------------------------------------------------------
void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000);
  Serial.println("\n=== Portenta UWB — Apple Nearby Interaction ===");

  // ── LED setup ─────────────────────────────────────────
#if defined(ARDUINO_PORTENTA_C33)
  pinMode(LEDR, OUTPUT);  digitalWrite(LEDR, HIGH);
  pinMode(LEDG, OUTPUT);  digitalWrite(LEDG, HIGH);
  pinMode(LEDB, OUTPUT);  digitalWrite(LEDB, HIGH);
#endif

  // ── Register ranging callback ──────────────────────────
  UWB.registerRangingCallback(rangingHandler);

  // ── Register BLE event callbacks ───────────────────────
  UWBNearbySessionManager.onConnect(clientConnected);
  UWBNearbySessionManager.onDisconnect(clientDisconnected);
  UWBNearbySessionManager.onSessionStart(sessionStarted);
  UWBNearbySessionManager.onSessionStop(sessionStopped);

  // ── Start BLE advertising with NI service ──────────────
  // This sets up:
  //   - Nordic UART Service (6E400001-...)
  //   - NI Accessory Config characteristic
  //   - BLE advertising with device name
  //
  // The library handles the entire NI protocol:
  //   iPhone sends 0x0A → Portenta sends AccessoryConfigData
  //   iPhone sends 0x0B + shareable config → Portenta starts UWB
  UWBNearbySessionManager.begin("Portenta_UWB_NI");

  Serial.println("[BLE] Advertising as 'Portenta_UWB_NI'");
  Serial.println("[NI]  Waiting for iPhone to connect...");
  Serial.println("[NI]  iPhone will use NINearbyAccessoryConfiguration");
  Serial.println("[NI]  for real UWB ranging with U1 chip (~10cm accuracy)");

#if defined(ARDUINO_PORTENTA_C33)
  digitalWrite(LEDG, LOW);   // green = ready
#endif
}

// ----------------------------------------------------------
void loop() {
  // Match NearbyDemo timing: delay before poll
  delay(100);

  // The NearbySessionManager handles all BLE + NI protocol
  // Must call poll() every loop iteration
  UWBNearbySessionManager.poll();

  // Optional: print distance periodically for debugging
  static unsigned long lastPrint = 0;
  if (hasNewDistance && millis() - lastPrint > 1000) {
    lastPrint = millis();
    Serial.print("[NI] Last distance: ");
    Serial.print(lastDistance, 2);
    Serial.println(" m");
    hasNewDistance = false;
  }
}
