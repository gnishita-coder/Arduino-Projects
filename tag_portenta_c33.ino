/*
 * ============================================================
 *  UWB TAG - Portenta C33 + UWB Shield
 * ============================================================
 *
 *  This is the TAG (initiator) that ranges with the ANCHOR.
 *  Upload this to your SECOND Portenta C33 + UWB Shield.
 *
 *  HOW IT WORKS:
 *    Tag (Controller/Initiator) ←─UWB TWR─→ Anchor (Controlee/Responder)
 *                                                  │
 *                                               WiFi HTTP
 *                                                  │
 *                                            Phone App (reads distance)
 *
 *  The tag initiates TWR (Two-Way Ranging) with the anchor.
 *  Both devices measure the distance. The anchor serves it
 *  over WiFi HTTP so the phone app can display it.
 *
 *  MATCHING PARAMETERS (must match anchor):
 *    SESSION_ID = 0x100101  (same as anchor)
 *    Tag MAC    = {0x10, 0x01}  (anchor expects this)
 *    Anchor MAC = {0x21, 0x01}  (anchor's address)
 *
 *  BOARD: Tools > Board > Arduino Renesas Portenta Boards
 *                        > Arduino Portenta C33
 *
 *  LIBRARY: PortentaUWBShield by Truesense
 *
 *  NOTE: Tag does NOT need WiFi. It only does UWB ranging.
 *        The anchor handles WiFi + HTTP serving.
 * ============================================================
 */

#include <PortentaUWBShield.h>

// ==================== CONFIGURATION ==========================
// These MUST match your anchor code exactly
const uint32_t SESSION_ID = 0x100101;          // Same session as anchor
uint8_t myAddr[]          = {0x10, 0x01};      // Tag MAC (anchor has this as tagAddr)
uint8_t anchorAddr[]      = {0x21, 0x01};      // Anchor MAC (anchor has this as myAddr)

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

// ==================== SETUP ==================================
void setup() {
  Serial.begin(115200);
  delay(3000);

  Serial.println("==========================================");
  Serial.println("  UWB TAG – Portenta C33");
  Serial.println("  Ranges with Anchor 1");
  Serial.println("==========================================");

#if defined(ARDUINO_PORTENTA_C33)
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  digitalWrite(LEDR, HIGH);  // Off
  digitalWrite(LEDG, HIGH);  // Off
  digitalWrite(LEDB, LOW);   // Blue = tag mode
#endif

  // --- Init UWB ---
  Serial.println("[UWB] Initializing tag...");

  UWB.registerRangingCallback(rangingHandler);
  UWB.begin();
  Serial.println("[UWB] begin() called, waiting for ready...");

  uint32_t startWait = millis();
  while (UWB.state() != 0) {
    delay(10);
    if (millis() - startWait > 10000) {
      Serial.println("[UWB] ERROR: Timeout waiting for ready!");
      Serial.println("[UWB] → Check UWB shield is seated properly");
      while (true) {
        digitalWrite(LEDR, !digitalRead(LEDR));
        delay(200);
      }
    }
  }
  Serial.println("[UWB] Module ready.");

  // Create Controller session (tag = initiator in TWR)
  // Controller initiates ranging, Controlee (anchor) responds
  mySession = new UWBRangingController(SESSION_ID, srcAddr, dstAddr);
  UWBSessionManager.addSession(*mySession);
  mySession->init();
  mySession->start();

  Serial.println("[UWB] Tag session started!");
  Serial.print("[UWB]   Session ID : 0x");
  Serial.println(SESSION_ID, HEX);
  Serial.print("[UWB]   Tag MAC    : 0x");
  Serial.print(myAddr[0], HEX);
  Serial.print(" 0x");
  Serial.println(myAddr[1], HEX);
  Serial.print("[UWB]   Anchor MAC : 0x");
  Serial.print(anchorAddr[0], HEX);
  Serial.print(" 0x");
  Serial.println(anchorAddr[1], HEX);
  Serial.println("[UWB] Waiting for anchor...");
  Serial.println("==========================================");
}

// ==================== LOOP ===================================
void loop() {
  // LED feedback
#if defined(ARDUINO_PORTENTA_C33)
  static unsigned long lastLedToggle = 0;
  bool recentRange = (lastDistance_m >= 0) && ((millis() - lastRangeTime) < 3000);

  if (recentRange) {
    // Green blink = actively ranging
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
      Serial.println(" total measurements");
    } else {
      Serial.println("Waiting for anchor...");
    }
    Serial.print("  Uptime: ");
    Serial.print(millis() / 1000);
    Serial.println(" sec");
    Serial.println("------------------");
  }
}
