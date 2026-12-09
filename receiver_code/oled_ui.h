#pragma once
#include <Wire.h>
#include <WiFi.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

static Adafruit_SSD1306 oled(128, 64, &Wire, -1);
static bool oledReady;
static uint32_t waterCount, quakeCount, invalidCount, waterAt, quakeAt;
static const char* radioState = "Starting";
static portMUX_TYPE statusLock = portMUX_INITIALIZER_UNLOCKED;
struct ScreenStatus {
  char cloud[22] = "Starting";
  char lastFault[22] = "None";
};
static ScreenStatus liveStatus;

// Only the Arduino loop draws to I2C. The uploader publishes short messages.
static void reportStatus(const char* message, bool fault = false) {
  portENTER_CRITICAL(&statusLock);
  strlcpy(liveStatus.cloud, message, sizeof(liveStatus.cloud));
  if (fault) strlcpy(liveStatus.lastFault, message, sizeof(liveStatus.lastFault));
  portEXIT_CRITICAL(&statusLock);
}
static void reportNumber(const char* label, long value, bool fault = false) {
  char message[22];
  snprintf(message, sizeof(message), "%s %ld", label, value);
  reportStatus(message, fault);
}
static void beginScreen() {
  Wire.begin(21, 22);
  oledReady = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C, true, false);
  if (oledReady) {
    oled.setTextColor(SSD1306_WHITE);
    oled.setTextSize(1);
    oled.setTextWrap(false);
    oled.clearDisplay();
    oled.setCursor(0, 0);
    oled.println("ESP32 receiver V2");
    oled.println("Starting radio...");
    oled.display();
  }
}
static void refreshScreen(uint32_t droppedCount, bool radioFailed = false) {
  if (!oledReady) return;
  static uint32_t lastDraw;
  uint32_t now = millis();
  if (!radioFailed && now - lastDraw < 250) return;
  lastDraw = now;
  oled.clearDisplay();
  oled.setCursor(0, 0);
  unsigned page = (now / 4000) % 3;
  if (radioFailed) {
    oled.println("NRF INIT FAILED");
    oled.println("Check radio power");
    oled.println("and SPI wiring.");
    oled.println("Then press EN/reset.");
  } else if (page == 0) {
    ScreenStatus snapshot;
    portENTER_CRITICAL(&statusLock);
    snapshot = liveStatus;
    portEXIT_CRITICAL(&statusLock);
    oled.printf("Radio: %s\n", radioState);
    oled.printf("Wi-Fi: %s\n", WiFi.status() == WL_CONNECTED ? "connected" : "offline");
    oled.println(snapshot.cloud);
    oled.printf("Water RX: %lu\n", (unsigned long)waterCount);
    oled.printf("Quake RX: %lu\n", (unsigned long)quakeCount);
    oled.printf("Bad:%lu Drop:%lu\n", (unsigned long)invalidCount, (unsigned long)droppedCount);
    oled.println("Last cloud fault:");
    oled.println(snapshot.lastFault);
  } else if (page == 1) {
    oled.println("WATER LEVEL");
    if (!waterCount) oled.println("Waiting for Nano...");
    else {
      const char* trends[] = {"STABLE","RISING","FALLING","WAIT"};
      oled.printf("ID:%u  Age:%lus\n", waterData.nodeID, (unsigned long)((now-waterAt)/1000));
      oled.printf("Distance: %.2f cm\n", waterData.distance);
      oled.printf("Rise: %.3f cm/min\n", waterData.rateOfRise);
      oled.printf("Trend: %s\n", waterData.trend < 4 ? trends[waterData.trend] : "UNKNOWN");
      const char* levels[] = {"NORMAL","LEVEL 1","LEVEL 2","LEVEL 3"};
      oled.printf("Threat: %s\n", waterData.threatLevel < 4 ? levels[waterData.threatLevel] :
                                   waterData.threatLevel == 255 ? "SENSOR ERROR" : "UNKNOWN");
      oled.printf("Sensor: %s\n", waterData.sensorStatus == 1 ? "WORKING" :
                                  waterData.sensorStatus == 0 ? "ERROR" : "UNKNOWN");
    }
  } else {
    oled.println("EARTHQUAKE NODE");
    if (!quakeCount) oled.println("Waiting for Uno...");
    else {
      const char* events[] = {"NORMAL","IMPACT","EARTHQUAKE"};
      oled.printf("ID:%u  Age:%lus\n", earthquakeData.nodeID, (unsigned long)((now-quakeAt)/1000));
      oled.printf("Vibration: %.3f g\n", earthquakeData.vibration);
      oled.printf("Peak: %.3f g\n", earthquakeData.peakVibration);
      oled.printf("Freq: %.2f Hz\n", earthquakeData.frequency);
      oled.printf("Duration: %lu ms\n", (unsigned long)earthquakeData.duration);
      oled.printf("Crossings: %u\n", earthquakeData.crossings);
      oled.printf("Event: %s\n", earthquakeData.eventType < 3 ? events[earthquakeData.eventType] : "UNKNOWN");
    }
  }
  oled.display();
}
