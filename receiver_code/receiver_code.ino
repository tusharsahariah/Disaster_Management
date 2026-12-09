#include <SPI.h>
#include <RF24.h>
#include <nRF24L01.h>

#define CE_PIN 4
#define CSN_PIN 5
#define SCK_PIN 18
#define MISO_PIN 19
#define MOSI_PIN 23

RF24 radio(CE_PIN, CSN_PIN);
const byte waterAddress[6] = "WL001";
const byte earthquakeAddress[6] = "EQ001";

//water level 
struct WaterData {
    float distance;
    float rateOfRise;
    uint8_t nodeID;
    uint8_t trend;
    uint8_t threatLevel;
    uint8_t sensorStatus;
};

WaterData waterData;

static_assert(sizeof(WaterData) == 12,"Payload size mismatch");

//earthquake
struct EarthquakeData {
    float vibration;
    float peakVibration;
    float frequency;
    uint32_t duration;
    uint16_t crossings;
    uint8_t nodeID;
    uint8_t eventType;
};

EarthquakeData earthquakeData;

static_assert(sizeof(EarthquakeData) == 20,"Payload size mismatch");

#include "oled_ui.h"
#include "cloud_upload.h"

void setup() {
  beginScreen();
  SPI.begin(SCK_PIN, MISO_PIN, MOSI_PIN, CSN_PIN);
  if(!radio.begin()){
    refreshScreen(0, true);
    while(1){
      delay(1000);
    }
  }
  radio.setPALevel(RF24_PA_LOW);
  radio.setDataRate(RF24_250KBPS);
  radio.setChannel(76);
  radio.setAutoAck(true);
  radio.enableDynamicPayloads();
  radio.openReadingPipe(0, waterAddress);
  radio.openReadingPipe(1, earthquakeAddress);
  radio.startListening();
  radioState = "Ready";
  startCloudUpload();
}

void loop() {
  uint8_t pipe;

  while (radio.available(&pipe)) {

      uint8_t size = radio.getDynamicPayloadSize();
      if (size == 0 || size > 32) {
            radio.flush_rx();
            ++invalidCount;
            break;
        }

      if (pipe == 0 && size == sizeof(WaterData)) {
          radio.read(&waterData, sizeof(waterData));
          enqueueReading(true);
          ++waterCount;
          waterAt = millis();
      }

      else if (pipe == 1 && size == sizeof(EarthquakeData)) {
          radio.read(&earthquakeData, sizeof(earthquakeData));
          enqueueReading(false);
          ++quakeCount;
          quakeAt = millis();
      }
       else {
            uint8_t discard[32];
            radio.read(discard, size);
            ++invalidCount;
        }
  }

  refreshScreen(dropped);
}
