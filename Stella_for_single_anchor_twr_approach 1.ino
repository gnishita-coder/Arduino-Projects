#include "StellaUWB.h"

// ---- Tag Configuration ----
uint8_t tagAddr[]    = {0x11, 0x11};  // This tag
uint8_t anchorAddr[] = {0x22, 0x22};  // Portenta anchor

UWBMacAddress srcAddr(UWBMacAddress::Size::SHORT, tagAddr);
UWBMacAddress dstAddr(UWBMacAddress::Size::SHORT, anchorAddr);

const uint32_t SESSION_ID = 0x111111; // Must match anchor

UWBTracker* tracker = nullptr;

void rangingHandler(UWBRangingData &rangingData) {
  if (rangingData.measureType() ==
      (uint8_t)uwb::MeasurementType::TWO_WAY) {
    RangingMeasures twr = rangingData.twoWayRangingMeasure();
    for (int j = 0; j < rangingData.available(); j++) {
      if (twr[j].status == 0 && twr[j].distance != 0xFFFF) {
        Serial.print("Distance: ");
        Serial.print(twr[j].distance);
        Serial.println(" cm");
      }
    }
  }
}

void setup() {
    Serial.begin(115200);
  while (!Serial && millis() < 5000); // wait up to 5s

  delay(5000);  // Stella needs longer boot
  Serial.println("=== Stella Tag Start ===");

  UWB.registerRangingCallback(rangingHandler);
  UWB.begin();  // No arguments
  while (UWB.state() != 0) delay(10);

  tracker = new UWBTracker(SESSION_ID, srcAddr, dstAddr);
  UWBSessionManager.addSession(*tracker);
  tracker->init();
  tracker->start();

  Serial.println("Tag started, ranging...");
}

void loop() {
  delay(1000);
}
