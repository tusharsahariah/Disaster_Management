#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <SPI.h>
#include <RF24.h>
#include <nRF24L01.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define TRIG_PIN 7
#define ECHO_PIN 8
#define GREEN_LED  6
#define LED_1  3
#define LED_2  4
#define LED_3  5
#define BUZZER  2
#define CE_PIN 9
#define CSN_PIN 10
RF24 radio(CE_PIN, CSN_PIN);

const byte address[6] = "WL001";
bool radioReady = false;
struct WaterData {
  float distance;
  float rateOfRise;
  uint8_t nodeID;
  uint8_t trend;
  uint8_t threatLevel;
  uint8_t sensorStatus;
};

WaterData data;
static_assert(sizeof(WaterData) == 12, "Payload size mismatch");
// const unsigned long interval=500;
// unsigned long previousMillis=0;

// const float EMPTY_DISTANCE = 15.0;
// const float FULL_DISTANCE = 3.0;
const float LEVEL3_THREAT = 3.0;
const float LEVEL2_THREAT = 5.0;
const float LEVEL1_THREAT = 10.0;
float distance;



Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);


// float waterLevelPercent(){
//   float levelPercent = ((EMPTY_DISTANCE-distance)/(EMPTY_DISTANCE-FULL_DISTANCE))*100.0;
//   levelPercent = constrain(levelPercent, 0, 100);
//   return levelPercent;
// }

float getDistance(){
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN,HIGH,30000);
  if (duration == 0) {
      return -1.0;  
  }

  float distance = duration*0.0343/2;
  return distance;
}

float getAverage(){
  float sum = 0;
  int n=10;
  for(int i = 0; i < n;i++){
    sum += getDistance();
    delay(50);
  }
  float average= sum/n;
  return average;
}


//rate of rise of water level
float previousDistance=0;
float rateOfRise = 0;
unsigned long previousTrendTime = 0;
const unsigned long trendInterval = 5000;
const float noiseThreshold = 0.3;
bool firstReading = true;
String waterTrend = "WAIT";

//function for rate of rise

void calculateRate(float currentDistance){
  unsigned long currentTime=millis();
  if (firstReading){
    previousDistance=currentDistance;
    previousTrendTime = currentTime;
    firstReading = false;
    return;
  }
  if (currentTime - previousTrendTime >= trendInterval) {
    float timeDifference =(currentTime - previousTrendTime) / 1000.0;
    float levelChange = previousDistance - currentDistance;
    rateOfRise = (levelChange / timeDifference) * 60.0;
    if (levelChange > noiseThreshold) {
      waterTrend = "RISING";
    }
    else if (levelChange < -noiseThreshold) {
      waterTrend = "FALLING";
    }
    else {
      waterTrend = "STABLE";
      rateOfRise = 0;
    }
    previousDistance = currentDistance;
    previousTrendTime = currentTime;

  }
}
void transmitData(){
  if (!radioReady) return;
  data.nodeID=1;
  data.distance = distance;
  data.rateOfRise = rateOfRise;
  data.sensorStatus = (distance >= 0) ? 1 : 0;

  //water trend
  if (distance < 0)
    data.trend = 3;
  else if (waterTrend == "RISING")
    data.trend = 1;
  else if (waterTrend == "FALLING")
    data.trend = 2;
  else if (waterTrend == "STABLE")
    data.trend = 0;
  else
    data.trend = 3;

  // Threat level
  if (distance < 0)
    data.threatLevel = 255;
  else if (distance <= LEVEL3_THREAT)
    data.threatLevel = 3;
  else if (distance <= LEVEL2_THREAT)
    data.threatLevel = 2;
  else if (distance <= LEVEL1_THREAT)
    data.threatLevel = 1;
  else
    data.threatLevel = 0;

  bool success = radio.write(&data, sizeof(data));
  if (success)
    Serial.println("Data transmitted");
  else
    Serial.println("Transmission failed");

}
void setup() {
  Serial.begin(9600);
  radioReady = radio.begin();
  if(radioReady){
    radio.openWritingPipe(address);
    radio.setPALevel(RF24_PA_LOW);
    radio.setDataRate(RF24_250KBPS);
    radio.setChannel(76);
    radio.setPayloadSize(sizeof(WaterData));
    radio.setAutoAck(true);
    radio.stopListening();
    Serial.println("NRF Transmitter Ready");}
  else {
      Serial.println("NRF Initialization Failed");
    }
  }

  pinMode(GREEN_LED,OUTPUT);
  pinMode(LED_1,OUTPUT);
  pinMode(LED_2,OUTPUT);
  pinMode(LED_3,OUTPUT);
  pinMode(BUZZER,OUTPUT);
  Wire.begin();
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)){
    while(1);
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("WATER LEVEL");
  display.println("DETECTOR");
  display.display();
  delay(2000);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
}

void loop() {
  digitalWrite(GREEN_LED, LOW);
  digitalWrite(LED_1, LOW);
  digitalWrite(LED_2, LOW);
  digitalWrite(LED_3, LOW);
  digitalWrite(BUZZER, LOW);
    
  // unsigned long currentMillis =millis();
  // if(currentMillis-previousMillis>=interval){
  //   previousMillis=currentMillis;
  // }
  distance = getAverage();

  if (distance>=0){
    calculateRate(distance);
  }
  else{
    firstReading = true;
    rateOfRise = 0;
    waterTrend = "WAIT";
  }
  // float levelPercent = waterLevelPercent();
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("DISTANCE:");
  if (distance < 0) {
  display.println("Sensor error!");

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(LED_1, LOW);
  digitalWrite(LED_2, LOW);
  digitalWrite(LED_3, LOW);
  digitalWrite(BUZZER, LOW);
  }
  else {
  display.print(distance);
  display.println(" cm");
  display.print("TREND: ");
  display.println(waterTrend);

  display.print("RATE: ");
  display.print(rateOfRise, 1);
  display.println(" cm/min");
  display.setCursor(0, 32);
  display.println("STATUS:");
  digitalWrite(GREEN_LED, LOW);
  digitalWrite(LED_1, LOW);
  digitalWrite(LED_2, LOW);
  digitalWrite(LED_3, LOW);
  digitalWrite(BUZZER, LOW);


  
  if (distance <= LEVEL3_THREAT){
    display.println();
    display.println("LEVEL 3 THREAT");
    display.println("EVACUATE !!");
    digitalWrite(LED_1, HIGH);
    digitalWrite(LED_2, HIGH);
    digitalWrite(LED_3, HIGH);
    digitalWrite(BUZZER, HIGH);

  }
  else if (distance <= LEVEL2_THREAT){
    display.println();
    display.println("LEVEL 2 THREAT");
    display.println("WATER LEVEL RISING");
    digitalWrite(LED_1, HIGH);
    digitalWrite(LED_2, HIGH);
    
  }
  else if (distance <= LEVEL1_THREAT){
    display.println();
    display.println("LEVEL 1 THREAT");
    digitalWrite(LED_1, HIGH);
  }
  else{
    display.println();
    display.println("NORMAL");
    digitalWrite(GREEN_LED, HIGH);
  }
  // if(levelPercent < 20.0){
  //   display.println();
  //   display.println("EMPTY");
  // }
  // else if(levelPercent <50.0){
  //   display.println();
  //   display.println("LOW");
  // }
  // else if(levelPercent < 75.0){
  //   display.println();
  //   display.println("MEDIUM");
  // }
  // else if(levelPercent <90.0){
  //   display.println();
  //   display.println("HIGH");
  // }
  // else if(levelPercent <95.0){
  //   display.println();
  //   display.println("HIGH WATER LEVEL");
  // }
  // else{
  //   display.println();
  //   display.println("OVERFLOW RISK");
  // }
  display.display();
  transmitData();
  delay(500);

}