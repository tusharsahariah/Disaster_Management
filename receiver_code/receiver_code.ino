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

void displayWaterData() {
    Serial.println("\n----- WATER LEVEL -----");

    Serial.print("Node ID: ");
    Serial.println(waterData.nodeID);

    Serial.print("Distance: ");
    Serial.print(waterData.distance, 2);
    Serial.println(" cm");

    Serial.print("Rate of Rise: ");
    Serial.println(waterData.rateOfRise, 3);

    Serial.print("Trend: ");

    switch (waterData.trend) {
        case 0: Serial.println("STABLE"); break;
        case 1: Serial.println("RISING"); break;
        case 2: Serial.println("FALLING"); break;
        case 3: Serial.println("WAIT"); break;
        default: Serial.println("UNKNOWN");
    }

    Serial.print("Threat Level: ");

    switch (waterData.threatLevel) {
        case 0: Serial.println("NORMAL"); break;
        case 1: Serial.println("LEVEL 1 THREAT"); break;
        case 2: Serial.println("LEVEL 2 THREAT"); break;
        case 3: Serial.println("LEVEL 3 THREAT"); break;
        case 255: Serial.println("SENSOR ERROR"); break;
        default: Serial.println("UNKNOWN");
    }

    Serial.print("Sensor Status: ");

    if (waterData.sensorStatus == 1) {
        Serial.println("WORKING");
    }
    else if (waterData.sensorStatus == 0) {
        Serial.println("SENSOR ERROR");
    }
    else {
        Serial.println("UNKNOWN");
    }
}
void displayEarthquakeData() {
    Serial.println("\n----- EARTHQUAKE -----");

    Serial.print("Node ID: ");
    Serial.println(earthquakeData.nodeID);

    Serial.print("Vibration: ");
    Serial.print(earthquakeData.vibration, 3);
    Serial.println(" g");

    Serial.print("Peak Vibration: ");
    Serial.print(earthquakeData.peakVibration, 3);
    Serial.println(" g");

    Serial.print("Frequency: ");
    Serial.print(earthquakeData.frequency, 2);
    Serial.println(" Hz");

    Serial.print("Duration: ");
    Serial.print(earthquakeData.duration);
    Serial.println(" ms");

    Serial.print("Zero Crossings: ");
    Serial.println(earthquakeData.crossings);

    Serial.print("Event Type: ");

    switch (earthquakeData.eventType) {
        case 0: Serial.println("NORMAL"); break;
        case 1: Serial.println("IMPACT"); break;
        case 2: Serial.println("EARTHQUAKE"); break;
        default: Serial.println("UNKNOWN");
    }
}

void setup() {
  Serial.begin(115200);
  SPI.begin(SCK_PIN, MISO_PIN, MOSI_PIN, CSN_PIN);
  if(!radio.begin()){
    Serial.println("NRF Initialisation Failed");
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
  Serial.println("NRF Receiver Ready");
}

void loop() {
  uint8_t pipe;

  while (radio.available(&pipe)) {

      uint8_t size = radio.getDynamicPayloadSize();
      if (size == 0 || size > 32) {
            radio.flush_rx();
            return;
        }

      if (pipe == 0 && size == sizeof(WaterData)) {
          radio.read(&waterData, sizeof(waterData));
          displayWaterData();
      }

      else if (pipe == 1 && size == sizeof(EarthquakeData)) {
          radio.read(&earthquakeData, sizeof(earthquakeData));
          displayEarthquakeData();
      }
       else {
            uint8_t discard[32];
            radio.read(discard, size);
            Serial.println("Invalid Payload Received");
        }
  }

}
