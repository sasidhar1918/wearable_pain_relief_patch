// Libraries
#include <esp_now.h>
#include <WiFi.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include "MAX30105.h"
#include "spo2_algorithm.h"

// OLED Specs
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

// OLED initialization
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// Spo2 sensor initialization
MAX30105 particleSensor;

//spo2 variables
int32_t bufferLength = 100; //data length
uint32_t irBuffer[100];    //infrared LED sensor data
uint32_t redBuffer[100];  //red LED sensor data
int32_t spo2; //SPO2 value
int8_t validSPO2;   //indicator to show if the SPO2 calculation is valid
int32_t heartRate; //heart rate value
int8_t validHeartRate; //indicator to show if the heart rate calculation is valid

//Spo2 values optimization variables
#define AVERAGE_SAMPLE_COUNT 5 
float spo2AvgBuffer[AVERAGE_SAMPLE_COUNT];
float hrAvgBuffer[AVERAGE_SAMPLE_COUNT];
byte avgIndex = 0;
float spo2Avg;
float hrAvg; 

//GSR pins and optimization variables
#define gsr_pin 2  // Analog pin to read data from
#define SAMPLE_RATE 25 // Samples per second
#define DURATION 4  // Maximum duration in seconds (3 minutes)
#define TOTAL_SAMPLES (SAMPLE_RATE * DURATION)
#define ADC_MAX 4095    // 12-bit ADC max value
#define REF_VOLTAGE 3.3
float *values;  // Stores voltage values instead of raw ADC readings
float maxima[900];  // Stores first 20% maxima
float minima[900];  // Stores first 20% minima
float avgMax=0, avgMin=0, difference = 0;

// Receiver MAC
uint8_t receiverMAC[] = {0xF4, 0x65, 0x0B, 0xE8, 0xDB, 0xEC};//f4:65:0b:e8:db:ec

//OLED heart shape Bit map
const unsigned char heart_bitmap[] PROGMEM = {
    0b00001100, 0b00110000,
    0b00011110, 0b01111000,
    0b00111111, 0b11111100,
    0b01111111, 0b11111110,
    0b01111111, 0b11111110,
    0b01111111, 0b11111110,
    0b00111111, 0b11111100,
    0b00011111, 0b11111000,
    0b00001111, 0b11110000,
    0b00000111, 0b11100000,
    0b00000011, 0b11000000,
    0b00000001, 0b10000000
};

//structures for sending and receiving data
typedef struct temp_message {
    float objectTemp;
} temp_message;

temp_message receivedData;

typedef struct struct_message {
    float heartRate;
    float spo2;
    float gsrvalue;
    bool gsrstatus;
}struct_message;

struct_message sensorData;

//Variables
float gsr_value;
int spo2andhrcount = 0;
bool peerAdded = false;
int present_spo2 = 0;
int present_hr = 0;
int sumhr = 0;
int sumspo2 = 0;
int maxCount = 0, minCount = 0;
int sampleCount = 0;
int maxRequired, minRequired;

void OnReceive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
    Serial.println("\nData received!");

    if (len != sizeof(receivedData)) {
        Serial.println("Data size mismatch! Check sender structure.");
        return;
    }

    memcpy(&receivedData, data, sizeof(receivedData));

    Serial.print("Received from MAC: ");
    for (int i = 0; i < 6; i++) {
        Serial.printf("%02X", info->src_addr[i]);
        if (i < 5) Serial.print(":");
    }
    Serial.println();

    Serial.print("Temperature: ");
    Serial.println(receivedData.objectTemp);
}

void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
    Serial.printf("Delivery Status: %s\n", status == ESP_NOW_SEND_SUCCESS ? "Success" : "Fail");
}

void sendData(){
    esp_err_t result = esp_now_send(receiverMAC, (uint8_t *)&sensorData, sizeof(sensorData));
    Serial.println(result == ESP_OK ? "Data sent successfully" : "Data send failed");
}

void initialspo2DATA(){
  // Step 1: Fill - Read samples
  for (byte i = 0; i < bufferLength; i++)
  {
    while (!particleSensor.available()){
      particleSensor.check(); // Wait for new data
    }
    redBuffer[i] = particleSensor.getRed();
    irBuffer[i] = particleSensor.getIR();
    particleSensor.nextSample(); // Move to next sample
  }

  // Step 2: Calculate HR and SpO2 from samples
  maxim_heart_rate_and_oxygen_saturation( irBuffer, bufferLength, redBuffer,&spo2, &validSPO2, &heartRate, &validHeartRate);
}

void calcMAX30102data() {
      //Serial.println("entered spo2");
      if(spo2andhrcount < 2){
        initialspo2DATA();
        if(validSPO2 && validHeartRate)
        {
          Serial.println("valid spo2 and hr");
          sumspo2 += spo2;
          sumhr +=heartRate;
          spo2andhrcount++;
        }
        else{
          Serial.println("Invalid spo2 and hr");
        }
      }
      else{
          present_spo2 = sumspo2/2;
          present_hr = sumhr/2;
          sensorData.heartRate =  present_hr;
          sensorData.spo2 =  present_spo2;
          sumspo2 = 0;
          sumhr = 0;
          spo2andhrcount =0;
      }
}

void intializeMAX30102(){
    // Initializing sensor MAX30102
    if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) //Use default I2C port, 400kHz speed
    {
      Serial.println(F("MAX30105 was not found. Please check wiring/power."));
    }
    else{
      Serial.println("Successfully connected to the sensor");
    }

    byte ledBrightness = 60; //Options: 0=Off to 255=50mA
    byte sampleAverage = 4; //Options: 1, 2, 4, 8, 16, 32
    byte ledMode = 2; //Options: 1 = Red only, 2 = Red + IR, 3 = Red + IR + Green
    byte sampleRate = 100; //Options: 50, 100, 200, 400, 800, 1000, 1600, 3200
    int pulseWidth = 411; //Options: 69, 118, 215, 411
    int adcRange = 4096; //Options: 2048, 4096, 8192, 16384

    particleSensor.setup(ledBrightness, sampleAverage, ledMode, sampleRate, pulseWidth, adcRange); //Configure sensor with these settings
}

void setup() {
    Serial.begin(115200);
     Wire.begin(4, 5);

    if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
        Serial.println(F("Address error"));
    }
    WiFi.mode(WIFI_STA);
    
    while (esp_now_init() != ESP_OK) {
        Serial.println("ESP-NOW initialization failed! Retrying...");
        delay(1000);
    }
    Serial.println("ESP-NOW initialized!");

    esp_now_register_recv_cb(OnReceive);
    esp_now_register_send_cb(OnDataSent);

    esp_now_peer_info_t peerInfo = {};
    memcpy(peerInfo.peer_addr, receiverMAC, 6);
    peerInfo.channel = 0;
    peerInfo.encrypt = false;

    if (esp_now_add_peer(&peerInfo) == ESP_OK) {
        Serial.println("Peer added successfully!");
        peerAdded = true;
    } else {
        Serial.println("Failed to add peer!");
    }

    intializeMAX30102();

    // Allocate memory dynamically for gsr value calculation
    values = (float*)malloc(TOTAL_SAMPLES * sizeof(float));
    if (!values) {
        Serial.println("Memory allocation failed!");
    }
    else{
      Serial.println("Memory allocation successful!");
    }
}

void loop() {
      updateDisplay();  
      delay(1000);
      gsr();
      delay(500);
      calcMAX30102data();
      sensorData.gsrvalue = gsr_value;
      delay(500);
      sendData();
      delay(500);
}

void updateDisplay() {
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(WHITE, BLACK);
  
    display.setCursor(0, 0);
    display.print("Spo2: ");
    if((int)sensorData.spo2>85 && (int)sensorData.spo2<=100)
    display.print((int)sensorData.spo2);
    else if((int)sensorData.spo2<=85)
    display.print("85");
    else
    display.print("100");
    display.print("%");
    
    display.setCursor(72, 0);
    display.print("Temp: ");
    display.print((int)receivedData.objectTemp);
    
    display.drawBitmap(0, 40, heart_bitmap, 16, 12, WHITE);
    display.print("                       GSR: ");
    display.print(difference);
    
    display.setCursor(30, 40);
    display.print("HR: ");
    display.print((int)sensorData.heartRate);
    
    display.display();
    delay(500);
}

void gsr() {
  if (difference <= 0.1){
    sensorData.gsrstatus = true; //No stress
    Serial.println("No Stress");
    if(sampleCount < TOTAL_SAMPLES) {
      unsigned long monitoringStart = millis();
      //Serial.println(sampleCount);
      while ((millis() - monitoringStart) <   1000) { // 1 SECOND
          float voltage = (analogRead(gsr_pin) * REF_VOLTAGE) / ADC_MAX; // Convert ADC to Voltage
          values[sampleCount++] = voltage;
          delay(1000 / SAMPLE_RATE);
      }
    }
    else {
        Serial.println("Data Collection Complete. Sorting values...");
        // Sort the collected data (Descending order)
        std::sort(values, values + sampleCount, std::greater<float>());

        // Calculate required number of maxima and minima
        maxRequired = sampleCount * 0.2;
        minRequired = sampleCount * 0.2;

        Serial.print("Total Samples Collected: "); Serial.println(sampleCount);
        Serial.print("Maxima Count: "); Serial.println(maxRequired);
        Serial.print("Minima Count: "); Serial.println(minRequired);

        // Store first 20% maximas
        for (int i = 0; i < maxRequired && i < 900; i++) {
            maxima[maxCount++] = values[i];
        }
        
        // Store first 20% minimas
        for (int i = 0; i < minRequired && i < 900; i++) {
            minima[minCount++] = values[sampleCount - 1 - i];
        }

        Serial.println("Maxima and Minima Computed.");

        // Calculate averages
        float sumMax = 0, sumMin = 0;
        for (int i = 0; i < maxCount; i++){
          sumMax += maxima[i];
        }
        for (int i = 0; i < minCount; i++){
          sumMin += minima[i];
        }
        avgMax = sumMax / maxCount;
        avgMin = sumMin / minCount;
        
        gsr_value = ((float)(avgMax+avgMin))/2.00;
        Serial.println("Finally gsr should update");
        Serial.println(gsr_value);
        delay(500);
        
        // Compute the difference
        difference = avgMax - avgMin;

        // Debugging prints
        //Serial.print("Average Max Voltage: "); Serial.println(avgMax, 4);
        //Serial.print("Average Min Voltage: "); Serial.println(avgMin, 4);
        Serial.print("Voltage Difference(when No stress): "); 
        Serial.println(difference, 4);
        sampleCount = 0;
    }
  }
  else{
    sensorData.gsrstatus = false;
    Serial.println("GSR detects stress!!!!");
      unsigned long startTime = millis();
      float sumValues =  0;
      while ((millis() - startTime) <   1000) { // 1 SECOND
          float voltage = (analogRead(gsr_pin) * REF_VOLTAGE) / ADC_MAX; // Convert ADC to Voltage
          sumValues += voltage;
          Serial.print("Analog Voltage: ");
          Serial.print(voltage, 4);  // Print with 4 decimal places
          Serial.println(" V");
          delay(1000 / SAMPLE_RATE);
      } 
      float value = (sumValues)/(SAMPLE_RATE);
      difference = value - avgMin;
      Serial.print("Voltage Difference(when in stress): "); 
      Serial.println(difference, 4);
  }  
}