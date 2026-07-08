#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_BNO08x.h>
#include <WiFi.h>
#include <WiFiUdp.h>

const char* ssid = "Buckminster";
const char* password = "patanhibhai";

const char* targetIP = "10.99.0.48";
const int targetPort = 5000;

WiFiUDP udp;


#define BNO08X_RESET -1
Adafruit_BNO08x bno08x(BNO08X_RESET);


struct ImuData {
  float qx;
  float qy;
  float qz;
  float qw;
};

// Queue Handle for IMU data

QueueHandle_t imuQueue;

sh2_SensorValue_t sensorValue;

void sensorTask(void * pvParameters) {
  ImuData currentData; 

  for(;;) {
    // Check if the sensor has a new event
    if (bno08x.getSensorEvent(&sensorValue)) {
      if (sensorValue.sensorId == SH2_GAME_ROTATION_VECTOR) {
        
        // 1. Package the data into our struct
        currentData.qx = sensorValue.un.gameRotationVector.i;
        currentData.qy = sensorValue.un.gameRotationVector.j;
        currentData.qz = sensorValue.un.gameRotationVector.k;
        currentData.qw = sensorValue.un.gameRotationVector.real;

        xQueueSend(imuQueue, &currentData, 0);
      }
    }
    

    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

void networkTask(void * pvParameters) {
  // connecting to WiFi
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    vTaskDelay(pdMS_TO_TICKS(500));
    Serial.print(".");
  }
  Serial.println("\n WiFi connected");

  udp.begin(8888);

  ImuData recievedData;
  char packetBuffer[64];
  for(;;){
    if (xQueueReceive(imuQueue, &recievedData, pdMS_TO_TICKS(10)) == pdTRUE) {
      
      snprintf(packetBuffer, sizeof(packetBuffer), "%.4f,%.4f,%.4f,%.4f", 
               recievedData.qx, recievedData.qy, recievedData.qz, recievedData.qw);

      udp.beginPacket(targetIP, targetPort);
      udp.print(packetBuffer);
      udp.endPacket();
    }

    vTaskDelay(pdMS_TO_TICKS(1));
  }
}

void setup() {
  Serial.begin(115200);
  while(!Serial) delay(10);
  
  Wire.begin(21, 22);

  if (!bno08x.begin_I2C()) {
    Serial.println("Failed to find BNO08x chip");
    while (1) { delay(10); }
  }

  bno08x.enableReport(SH2_GAME_ROTATION_VECTOR, 10000); // 100Hz

// FreeRTOS queue for IMU data

  imuQueue = xQueueCreate(10, sizeof(ImuData)); 
  
  if(imuQueue == NULL) {
    Serial.println("Failed to create IMU queue");
    while(1) delay(10);
  } 

  xTaskCreatePinnedToCore(
    sensorTask,
    "SensorTask",
    4096,
    NULL, 
    1,
    NULL,
    0 
  );

  xTaskCreatePinnedToCore(
    networkTask,
    "NetworkTask",  
    4096,
    NULL,
    1,
    NULL,
    1
  );
}

void loop() {
}