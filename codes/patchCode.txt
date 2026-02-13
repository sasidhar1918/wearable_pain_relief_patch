// Libraries
#include <esp_now.h>
#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_MLX90614.h>
#include <Arduino.h>

//Pin declarations
#define motor_switch_PIN  33  
#define motor_PIN         13  
#define aroma_switch_PIN  32  
#define aroma_PIN         12 

bool motorState = LOW;  // Stores motor ON/OFF state
bool aromaState = LOW;  // Stores aroma ON/OFF state

const int sheet_PIN = 25; // DAC pin for heating sheet

// Temperature Sensor initialization 
Adafruit_MLX90614 mlx = Adafruit_MLX90614();

uint8_t receiverMAC[] = {0xF4, 0x65, 0x0B, 0xE8, 0xDB, 0xEC};

//structures for sending and receiving data
typedef struct temp_message {
  float heartRate;
  float spo2;
  float gsrvalue; //Difference
  bool gsrstatus; //False => stressed and True => Relaxed
} temp_message;

temp_message receivedData;

typedef struct struct_message {
  float objectTemp;
}struct_message;

struct_message sensorData;

//Variables
int initialSPO2sum;
int initialHRsum;
bool peerAdded = false;
int set_dac = 0;

int i = 5;//set as high as possible for better understanding of the persons vitals
int Size = 5;

float h_r = 0;
float sp_o2 = 0;

float temp_dac = 0;

// Change the range for heating mapping
float tempoMin = 0;
float tempoMax = 32;
// Change the weights for each of the data
float h_weight = 1433.25;//35%
float o2_weight = 614.25;//15%
float g_weight = 2047.5;//50%

float h_nr = 0;
float o2_nr = 0;
float g_nr = 0;

void stopHeating(){
  set_dac = 0;
  dacWrite(sheet_PIN, set_dac); // Write value to DAC
}

void OnReceive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
    // Serial.println("\nData received!");

    if (len != sizeof(receivedData)) {
        Serial.println("Data size mismatch! Check sender structure.");
        return;
    }

    memcpy(&receivedData, data, sizeof(receivedData));

    // Serial.println("Received from MAC: ");
    // for (int i = 0; i < 6; i++) {
    //     Serial.printf("%02X", info->src_addr[i]);
    //     if (i < 5) Serial.print(":");
    // }
    // Serial.println();

    Serial.print("Received Data: ");
    Serial.print("HR: ");
    Serial.print(receivedData.heartRate);
    Serial.print("  spo2: ");
    Serial.print(receivedData.spo2);
    Serial.print("  gsrstatus: ");
    Serial.print(receivedData.gsrstatus);
    Serial.print("  gsrvalue: ");
    Serial.println(receivedData.gsrvalue);
}

void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
    //Serial.printf("Delivery Status: %s\n", status == ESP_NOW_SEND_SUCCESS ? "Success" : "Fail");
}

void sendData(){
    esp_err_t result = esp_now_send(receiverMAC, (uint8_t *)&sensorData, sizeof(sensorData));
    //Serial.println(result == ESP_OK ? "Data sent successfully" : "Data send failed");
}

float mapFloat(float x, float in_min, float in_max, float out_min, float out_max) {
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

void Heating(){
  float gsrvalue = 0;
    if(((receivedData.heartRate>(initialHRsum/Size)) || receivedData.spo2<(initialSPO2sum/Size)) && (receivedData.gsrstatus)){
      if(receivedData.heartRate>(initialHRsum/Size)){
        h_nr = mapFloat(receivedData.heartRate, (initialHRsum/Size), 220, 0, 1);
      }
      else{
        h_nr = 0;
      }
      if(receivedData.spo2<(initialSPO2sum/Size)){
        o2_nr = mapFloat(100.00 - receivedData.spo2,(100.00-(initialSPO2sum/Size)),30, 0, 1);
      }
      else{
        o2_nr = 0;
      }
      if((receivedData.gsrstatus)){
        if(receivedData.gsrvalue>0.3){
          gsrvalue = 0.3;
        }
        else if(receivedData.gsrvalue<0){
           gsrvalue = 0;
        }
        else{
           gsrvalue = receivedData.gsrvalue;
        }
        g_nr = mapFloat(gsrvalue, 0, 0.3, 0, 1); 
      }
      else{
        g_nr = 0;
      }
      
      set_dac = (h_weight * h_nr) + (o2_weight * o2_nr) + (g_weight * g_nr);
      // Serial.print("DAC Value: ");
      // Serial.println(set_dac);
      dacWrite(sheet_PIN, set_dac); // Write value to DAC
    }
    else{
      set_dac = 0;
      dacWrite(sheet_PIN, set_dac); // Write value to DAC
    }
}

void setup() {
    Serial.begin(115200);
    delay(50);
    if (!mlx.begin()) {
      delay(50);
      Serial.println("Error: Could not find MLX90614 sensor. Check wiring!");
    }
    else{
      delay(50);
      Serial.println("MLX90614 initialized successfully.");
    }

    WiFi.mode(WIFI_STA);

    while (esp_now_init() != ESP_OK) {
        Serial.println("ESP-NOW initialization failed! Retrying...");
        delay(50);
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

    pinMode(motor_switch_PIN, INPUT_PULLUP); // Internal pull-up enabled
    pinMode(motor_PIN, OUTPUT);

    pinMode(aroma_switch_PIN, INPUT_PULLUP);
    pinMode(aroma_PIN, OUTPUT);
}

void loop() {
  Serial.print("DAC Value: ");
  Serial.println(set_dac);
  sensorData.objectTemp = mlx.readAmbientTempC();
  delay(50);
  //Serial.println(sensorData.objectTemp);
  if (sensorData.objectTemp <= 60){
    if(i && receivedData.spo2>=70 && receivedData.spo2<=100 && receivedData.heartRate>=40 && receivedData.heartRate<=220){
      initialSPO2sum += receivedData.spo2;
      initialHRsum += receivedData.heartRate;
      i--;
    }
    if(!i){
        Serial.println("Understood the vitals");
        Heating();
    }
  }
  else{
    set_dac = 0;
    dacWrite(sheet_PIN, set_dac); // Write value to DAC
  }

  //motor and aroma codes
    static bool lastMotorButtonState = HIGH;
    static bool lastAromaButtonState = HIGH;
    static unsigned long lastDebounceTimeMotor = 0;
    static unsigned long lastDebounceTimeAroma = 0;
    const int debounceDelay = 50; // 50ms debounce time

    // Reading the button states
    bool motorButtonState = digitalRead(motor_switch_PIN);
    bool aromaButtonState = digitalRead(aroma_switch_PIN);

    // Motor control using toggling pushbuttons
    if (motorButtonState == LOW && lastMotorButtonState == HIGH && (millis() - lastDebounceTimeMotor) > debounceDelay) {
      motorState = !motorState; // Toggle state
      digitalWrite(motor_PIN, motorState);
      lastDebounceTimeMotor = millis(); // Update debounce time
    }

    // Aroma control using toggling pushbuttons
    if (aromaButtonState == LOW && lastAromaButtonState == HIGH && (millis() - lastDebounceTimeAroma) > debounceDelay) {
      aromaState = !aromaState; // Toggle state
      digitalWrite(aroma_PIN, aromaState);
      lastDebounceTimeAroma = millis(); // Update debounce time
    }

    // Storing last button states
    lastMotorButtonState = motorButtonState;
    lastAromaButtonState = aromaButtonState;

  sendData();
  delay(1149);
}