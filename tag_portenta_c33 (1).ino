/*
 * ============================================================
 *  UWB TAG - Portenta C33 + UWB Shield  (v2 - Fixed Init)
 * ============================================================
 *
 *  Upload this to your SECOND Portenta C33 + UWB Shield.
 *
 *  FIXES from v1:
 *    - Longer boot delay (5s) for UWB module power-up
 *    - Retry UWB init if semaphore timeout occurs
 *    - Added UWB.end() before retry to fully reset
 *    - Slower init sequence with delays between steps
 *
 *  BOARD: Tools > Board > Arduino Renesas Portenta Boards
 *                        > Arduino Portenta C33
 *
 *  LIBRARY: PortentaUWBShield by Truesense
 *
 *  IMPORTANT:
 *    - Make sure UWB shield is firmly seated on the Portenta
 *    - Both boards must be powered (USB or battery)
 *    - Keep tag within ~10m of anchor for best results
 * ============================================================
 */

#include <PortentaUWBShield.h>

// ==================== CONFIGURATION ==========================
// These MUST match your anchor code exactly
const uint32_t SESSION_ID = 0x100101;
uint8_t myAddr[]          = {0x10, 0x01};
uint8_t anchorAddr[]      = {0x21, 0x01};

// ==================== GLOBALS ================================
UWBMacAddress srcAddr(UWBMacAddress::Size::SHORT, myAddr);
UWBMacAddress dstAddr(UWBMacAddress::Size::SHORT, anchorAddr);
UWBRangingController* mySession = nullptr;

volatile float    lastDistance_m  = -1.0;
volatile uint16_t lastDistance_cm = 0;
volatile bool     rangingActive  = false;
volatile unsigned long lastRangeTime = 0;
unsigned long     rangeCount     = 0;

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
        rangeCount++;

        Serial.print("[UWB] #");
        Serial.print(rangeCount);
        Serial.print("  Dist: ");
        Serial.print(lastDistance_cm);
        Serial.print(" cm  (");
        Serial.print(lastDistance_m, 2);
        Serial.println(" m)");
      }
    }
  }
}

// ==================== UWB INIT WITH RETRY ====================
bool initUWB() {
  Serial.println("[UWB] Initializing...");

  UWB.registerRangingCallback(rangingHandler);

  Serial.println("[UWB] Calling begin()...");
  UWB.begin();

  Serial.println("[UWB] Waiting for module ready...");
  uint32_t startWait = millis();
  while (UWB.state() != 0) {
    delay(100);
    if (millis() - startWait > 15000) {
      Serial.println("[UWB] ERROR: Timeout waiting for ready!");
      return false;
    }
  }
  Serial.println("[UWB] Module ready.");
  delay(1000);  // Extra settle time

  // Clean up any previous session
  if (mySession != nullptr) {
    delete mySession;
    mySession = nullptr;
  }

  Serial.println("[UWB] Creating Controller session...");
  mySession = new UWBRangingController(SESSION_ID, srcAddr, dstAddr);

  Serial.println("[UWB] Adding session...");
  UWBSessionManager.addSession(*mySession);
  delay(500);

  Serial.println("[UWB] Calling init()...");
  mySession->init();
  delay(500);

  Serial.println("[UWB] Calling start()...");
  mySession->start();
  delay(500);

  Serial.print("[UWB] Session 0x");
  Serial.print(SESSION_ID, HEX);
  Serial.println(" started!");
  Serial.print("[UWB]   Tag MAC    : 0x");
  Serial.print(myAddr[0], HEX);
  Serial.print(" 0x");
  Serial.println(myAddr[1], HEX);
  Serial.print("[UWB]   Anchor MAC : 0x");
  Serial.print(anchorAddr[0], HEX);
  Serial.print(" 0x");
  Serial.println(anchorAddr[1], HEX);

  return true;
}

// ==================== SETUP ==================================
void setup() {
  Serial.begin(115200);

  // Long delay — lets UWB shield fully power up
  // This fixes the semaphore timeout error
  delay(5000);

  Serial.println("==========================================");
  Serial.println("  UWB TAG – Portenta C33  (v2)");
  Serial.println("  Ranges with Anchor 1");
  Serial.println("==========================================");

#if defined(ARDUINO_PORTENTA_C33)
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  digitalWrite(LEDR, HIGH);
  digitalWrite(LEDG, HIGH);
  digitalWrite(LEDB, LOW);   // Blue = tag mode
#endif

  // Try UWB init up to 3 times
  bool uwbOK = false;
  for (int attempt = 1; attempt <= 3; attempt++) {
    Serial.print("\n[UWB] Init attempt ");
    Serial.print(attempt);
    Serial.println("/3...");

    uwbOK = initUWB();
    if (uwbOK) {
      Serial.println("[UWB] ✓ Init SUCCESS!");
      break;
    }

    // If failed, full reset before retry
    Serial.println("[UWB] ✗ Init failed, resetting...");
    if (mySession != nullptr) {
      delete mySession;
      mySession = nullptr;
    }
    UWB.end();
    delay(3000);
  }

  if (!uwbOK) {
    Serial.println("\n[UWB] *** ALL INIT ATTEMPTS FAILED ***");
    Serial.println("[UWB] Try these fixes:");
    Serial.println("  1. Unplug USB, reseat UWB shield firmly");
    Serial.println("  2. Plug USB back in");
    Serial.println("  3. Press RESET button on Portenta");
    Serial.println("  4. Make sure anchor is powered ON first");

    while (true) {
      digitalWrite(LEDR, !digitalRead(LEDR));
      delay(200);
    }
  }

  Serial.println("\n[READY] Tag is ranging. Waiting for anchor...");
  Serial.println("==========================================\n");
}

// ==================== LOOP ===================================
void loop() {
  // LED feedback
#if defined(ARDUINO_PORTENTA_C33)
  static unsigned long lastLedToggle = 0;
  bool recentRange = (lastDistance_m >= 0) && ((millis() - lastRangeTime) < 3000);

  if (recentRange) {
    // Green blink = actively ranging with anchor
    digitalWrite(LEDR, HIGH);
    digitalWrite(LEDB, HIGH);
    if (millis() - lastLedToggle > 500) {
      digitalWrite(LEDG, !digitalRead(LEDG));
      lastLedToggle = millis();
    }
  } else {
    // Blue blink = waiting for anchor
    digitalWrite(LEDG, HIGH);
    digitalWrite(LEDR, HIGH);
    if (millis() - lastLedToggle > 1000) {
      digitalWrite(LEDB, !digitalRead(LEDB));
      lastLedToggle = millis();
    }
  }
#endif

  // Periodic status
  static unsigned long lastStatus = 0;
  if (millis() - lastStatus > 5000) {
    lastStatus = millis();
    Serial.println("--- Tag Status ---");
    Serial.print("  Ranging: ");
    if (lastDistance_m >= 0 && (millis() - lastRangeTime) < 5000) {
      Serial.print(lastDistance_cm);
      Serial.print(" cm (");
      Serial.print(lastDistance_m, 2);
      Serial.print(" m) — ");
      Serial.print(rangeCount);
      Serial.println(" measurements");
    } else {
      Serial.println("Waiting for anchor...");
    }
    Serial.print("  Uptime: ");
    Serial.print(millis() / 1000);
    Serial.println(" sec");
    Serial.println("------------------");
  }
}
