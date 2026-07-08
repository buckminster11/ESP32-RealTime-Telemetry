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

// Defining structure for IMU data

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
  // Create a local instance of our struct to hold data temporarily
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

        // 2. Push the struct to the BACK of the queue
        // (The '0' means if the queue is full, don't wait, just drop the frame and move on)
        xQueueSend(imuQueue, &currentData, 0);
      }
    }
    
    // Crucial: Tell the task to pause for 2 milliseconds.
    // This prevents the task from hogging 100% of Core 0 and crashing the ESP32.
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

  // imudata local variable setup

  ImuData recievedData;
  char packetBuffer[64];
  for(;;){
    if (xQueueReceive(imuQueue, &recievedData, pdMS_TO_TICKS(10)) == pdTRUE) {
      
      // 4. Format data: "qx,qy,qz,qw"
      snprintf(packetBuffer, sizeof(packetBuffer), "%.4f,%.4f,%.4f,%.4f", 
               recievedData.qx, recievedData.qy, recievedData.qz, recievedData.qw);

      // 5. Fire and forget the UDP packet
      udp.beginPacket(targetIP, targetPort);
      udp.print(packetBuffer);
      udp.endPacket();
    }

    // Yield to the watchdog timer to prevent crashes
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

  imuQueue = xQueueCreate(10, sizeof(ImuData)); // defining size of the queue
  
  if(imuQueue == NULL) {
    Serial.println("Failed to create IMU queue");
    while(1) delay(10);
  } 

  // --- NEW CODE: Pin the Sensor Task to Core 0 ---
  xTaskCreatePinnedToCore(
    sensorTask,   // The function we just wrote
    "SensorTask", // A name for debugging
    4096,         // Stack size (4KB is plenty for this)
    NULL,         // Parameters passed to the task (none)
    1,            // Priority level (1 is standard)
    NULL,         // Task handle (we don't need to track it)
    0             // PIN TO CORE 0
  );

  xTaskCreatePinnedToCore(
    networkTask,    // The function we just wrote
    "NetworkTask",  // Name for debugging
    4096,           // Stack size
    NULL,           // Parameters passed to task
    1,              // Priority level
    NULL,           // Task handle
    1               // PIN TO CORE 1
  );
}

void loop() {
}