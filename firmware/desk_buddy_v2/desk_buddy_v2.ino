#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <FluxGarage_RoboEyes.h>
#include <math.h>

/*=================== WiFi ==================*/
// const char* ssid = "YOUR_WIFI_SSID";
// const char* password = "YOUR_WIFI_PASSWORD";

const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

/*=================== API ==================*/
const char* apiURL = "https://mdmahabub.com/api/settings";

/*=================== Display ==================*/
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define I2C_ADDRESS 0x3C
#define TYPE_DELAY 20

Adafruit_SH1106G display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
RoboEyes<Adafruit_SH1106G> roboEyes(display);

/*=================== Touch & LED ==================*/
#define TOUCH_PIN 4
#define LED_PIN   2

volatile int show = 1;   // 1 = RoboEyes, 2 = Clock, 3 = API, 4 = Motion Sensor

/*=================== Time ==================*/
const char* ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 6 * 3600;
const int daylightOffset_sec = 0;

int curHour, curMinute, curDay, curMonth, curYear;

/*=================== API ==================*/
String receivedText = "";
String lastText = "";

/*=================== BMI160 Motion Sensor ==================*/
#define BMI160_ADDRESS 0x68

// Register addresses
#define BMI160_CHIP_ID_ADDR         0x00
#define BMI160_PMU_STATUS_ADDR      0x03
#define BMI160_CMD_ADDR             0x7E
#define BMI160_ACC_DATA_ADDR        0x12
#define BMI160_GYR_DATA_ADDR        0x0C
#define BMI160_ACC_CONF_ADDR        0x40
#define BMI160_ACC_RANGE_ADDR       0x41
#define BMI160_GYR_CONF_ADDR        0x42
#define BMI160_GYR_RANGE_ADDR       0x43

/*=================== Motion Detection ==================*/
#define ANGLE_THRESHOLD 3.0     // degrees
#define MOTION_LED_ON_TIME 5000 // ms

float currentRoll = 0.0;
float currentPitch = 0.0;
float currentAccX = 0.0;
float currentAccY = 0.0;
float currentAccZ = 0.0;
bool motionDetected = false;
unsigned long lastMotionTime = 0;
bool motionSensorActive = false;
bool motionSensorInitialized = false;

/*=================== Flags ==================*/
volatile bool redraw = true;
volatile bool wifiReady = false;
volatile bool timeReady = false;

/*=================== Functions ==================*/

void updateTime() {
  struct tm t;
  if (!getLocalTime(&t)) return;

  curHour   = t.tm_hour;
  curMinute = t.tm_min;
  curDay    = t.tm_mday;
  curMonth  = t.tm_mon + 1;
  curYear   = t.tm_year + 1900;
}

void drawClock() {
  display.clearDisplay();

  display.setTextSize(3);
  display.setCursor(18, 18);
  display.printf("%02d:%02d", curHour, curMinute);

  display.setTextSize(1);
  display.setCursor(35, 52);
  display.printf("%02d/%02d/%04d", curDay, curMonth, curYear);

  display.display();
}

void animatedPrint(String text) {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.setTextSize(1);

  for (char c : text) {
    display.print(c);
    display.display();
    vTaskDelay(TYPE_DELAY / portTICK_PERIOD_MS);
  }
}

/*=================== NON-BLOCKING WiFi ==================*/

void connectWiFiAsync() {
  static bool started = false;

  if (WiFi.status() == WL_CONNECTED) {
    wifiReady = true;
    return;
  }

  if (!started) {
    WiFi.begin(ssid, password);
    started = true;
  }
}

/*=================== NON-BLOCKING TIME ==================*/

void initTimeAsync() {
  if (timeReady) return;

  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);

  struct tm t;
  if (getLocalTime(&t)) {
    timeReady = true;
  }
}

/*=================== API ==================*/

void fetchAPI() {
  if (!wifiReady) return;

  HTTPClient http;
  http.begin(apiURL);

  if (http.GET() == HTTP_CODE_OK) {
    StaticJsonDocument<512> doc;
    deserializeJson(doc, http.getString());
    receivedText = doc["text_field"].as<String>();
  }

  http.end();
}

/*=================== BMI160 Functions ==================*/

byte readRegister(byte reg) {
  Wire.beginTransmission(BMI160_ADDRESS);
  Wire.write(reg);
  Wire.endTransmission();
  Wire.requestFrom(BMI160_ADDRESS, 1);
  if (Wire.available()) {
    return Wire.read();
  }
  return 0xFF;
}

void writeRegister(byte reg, byte value) {
  Wire.beginTransmission(BMI160_ADDRESS);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission();
}

bool initMotionSensor() {
  if (motionSensorInitialized) return true;
  
  Serial.println("\nInitializing BMI160 Motion Sensor...");
  
  // Check I2C connection
  Wire.beginTransmission(BMI160_ADDRESS);
  byte error = Wire.endTransmission();
  
  if (error != 0) {
    Serial.println("BMI160 NOT found! Check wiring.");
    return false;
  }
  
  Serial.println("BMI160 found at address 0x68!");
  
  // Read Chip ID
  byte chipId = readRegister(BMI160_CHIP_ID_ADDR);
  Serial.print("Chip ID: 0x");
  Serial.println(chipId, HEX);
  
  if (chipId != 0xD1) {
    Serial.println("ERROR: Wrong Chip ID! Expected 0xD1");
    return false;
  }
  
  Serial.println("Chip ID correct!");
  
  // Soft reset
  Serial.println("Performing soft reset...");
  writeRegister(BMI160_CMD_ADDR, 0xB6);
  delay(100);
  
  // Configure accelerometer
  Serial.println("Configuring accelerometer...");
  writeRegister(BMI160_CMD_ADDR, 0x11); // Normal mode
  delay(50);
  writeRegister(BMI160_ACC_RANGE_ADDR, 0x01); // ±4g
  delay(10);
  
  // Configure gyroscope
  Serial.println("Configuring gyroscope...");
  writeRegister(BMI160_CMD_ADDR, 0x15); // Normal mode
  delay(50);
  writeRegister(BMI160_GYR_RANGE_ADDR, 0x00); // ±250°/s
  delay(10);
  
  // Check PMU status
  byte pmu_status = readRegister(BMI160_PMU_STATUS_ADDR);
  Serial.print("PMU Status: 0x");
  Serial.println(pmu_status, HEX);
  
  motionSensorInitialized = true;
  Serial.println("BMI160 Initialization Complete!");
  return true;
}

void readMotionSensor() {
  if (!motionSensorInitialized) return;
  
  // Read accelerometer data
  Wire.beginTransmission(BMI160_ADDRESS);
  Wire.write(BMI160_ACC_DATA_ADDR);
  Wire.endTransmission();
  Wire.requestFrom(BMI160_ADDRESS, 6);
  
  int16_t ax_raw = 0, ay_raw = 0, az_raw = 0;
  if (Wire.available() >= 6) {
    ax_raw = Wire.read() | (Wire.read() << 8);
    ay_raw = Wire.read() | (Wire.read() << 8);
    az_raw = Wire.read() | (Wire.read() << 8);
  }
  
  // Convert to g (±4g = 8192 LSB/g)
  currentAccX = ax_raw / 8192.0;
  currentAccY = ay_raw / 8192.0;
  currentAccZ = az_raw / 8192.0;
  
  // Calculate roll & pitch
  currentRoll = atan2(currentAccY, currentAccZ) * 180.0 / PI;
  currentPitch = atan2(-currentAccX, sqrt(currentAccY * currentAccY + currentAccZ * currentAccZ)) * 180.0 / PI;
  
  // Detect motion
  static float lastRoll = 0.0;
  static float lastPitch = 0.0;
  
  float dRoll = fabs(currentRoll - lastRoll);
  float dPitch = fabs(currentPitch - lastPitch);
  
  if (dRoll > ANGLE_THRESHOLD || dPitch > ANGLE_THRESHOLD) {
    motionDetected = true;
    lastMotionTime = millis();
    if (motionSensorActive) {
      digitalWrite(LED_PIN, HIGH);
    }
  }
  
  lastRoll = currentRoll;
  lastPitch = currentPitch;
  
  // Turn off LED after timeout
  if (motionDetected && (millis() - lastMotionTime >= MOTION_LED_ON_TIME)) {
    digitalWrite(LED_PIN, LOW);
    motionDetected = false;
  }
}

void drawMotionSensor() {
  display.clearDisplay();
  
  display.setTextSize(1);
  
  // Title
  display.setCursor(0, 0);
  display.println("Motion Sensor");
  display.drawLine(0, 10, 128, 10, SH110X_WHITE);
  
  // Accelerometer data
  display.setCursor(0, 15);
  display.print("X:"); display.print(currentAccX, 2);
  display.print(" Y:"); display.print(currentAccY, 2);
  display.print(" Z:"); display.print(currentAccZ, 2);
  
  // Angles
  display.setCursor(0, 27);
  display.print("Roll: "); display.print(currentRoll, 1); display.print(" deg");
  
  display.setCursor(0, 39);
  display.print("Pitch:"); display.print(currentPitch, 1); display.print(" deg");
  
  // Motion status
  display.setCursor(0, 51);
  display.print("Motion: ");
  display.print(motionDetected ? "DETECTED" : "Normal");
  
  display.display();
}

/*=================== Tasks ==================*/

void systemTask(void*) {
  while (1) {
    if (!wifiReady) connectWiFiAsync();
    if (wifiReady && !timeReady) initTimeAsync();

    vTaskDelay(500 / portTICK_PERIOD_MS);
  }
}

void touchTask(void*) {
  bool touched = false;
  unsigned long pressStartTime = 0;
  bool longPressHandled = false;
  const unsigned long DEBOUNCE_TIME = 50;
  const unsigned long LONG_PRESS_TIME = 2000; // 2 seconds

  while (1) {
    int state = digitalRead(TOUCH_PIN);

    if (state == HIGH && !touched) {
      touched = true;
      pressStartTime = millis();
      longPressHandled = false;
    }
    else if (state == HIGH && touched && !longPressHandled) {
      unsigned long pressDuration = millis() - pressStartTime;
      
      if (pressDuration >= LONG_PRESS_TIME) {
        longPressHandled = true;
        
        // Long press - toggle motion sensor mode
        if (show == 4) {
          // Exit motion sensor mode
          show = 1;
          motionSensorActive = false;
          digitalWrite(LED_PIN, LOW);
          Serial.println("Exited motion sensor mode");
        } else {
          // Enter motion sensor mode
          show = 4;
          motionSensorActive = true;
          if (!motionSensorInitialized) {
            if (!initMotionSensor()) {
              show = 1;
              motionSensorActive = false;
            }
          }
          Serial.println("Entered motion sensor mode");
        }
        
        redraw = true;
      }
    }
    else if (state == LOW && touched) {
      unsigned long pressDuration = millis() - pressStartTime;
      
      if (!longPressHandled && pressDuration >= DEBOUNCE_TIME && pressDuration < LONG_PRESS_TIME) {
        // Short press - cycle through normal modes
        show++;
        if (show > 3) show = 1;
        if (show == 4) show = 1; // Skip motion sensor mode for short press
        
        // digitalWrite(LED_PIN, show == 2);
        redraw = true;
        
        // Exit motion sensor mode if active
        if (motionSensorActive) {
          motionSensorActive = false;
          digitalWrite(LED_PIN, LOW);
        }
        
        Serial.print("Short press - Mode: ");
        Serial.println(show);
      }
      
      touched = false;
    }

    vTaskDelay(20 / portTICK_PERIOD_MS);
  }
}

void timeTask(void*) {
  while (1) {
    if (timeReady && (show == 2 || show == 4)) {
      updateTime();
      if (show == 2) {
        redraw = true;
      }
    }
    vTaskDelay(1000 / portTICK_PERIOD_MS);
  }
}

void apiTask(void*) {
  while (1) {
    fetchAPI();

    if (show == 3 && receivedText != lastText) {
      lastText = receivedText;
      redraw = true;
    }

    vTaskDelay(1500 / portTICK_PERIOD_MS);
  }
}

void displayTask(void*) {
  while (1) {
    if (redraw) {
      redraw = false;

      if (show == 1) {
        display.clearDisplay();
        display.display();
      }
      else if (show == 2) {
        drawClock();
      }
      else if (show == 3) {
        animatedPrint(receivedText.length() ? receivedText : "Nothing to say");
      }
      else if (show == 4) {
        if (motionSensorInitialized) {
          drawMotionSensor();
        } else {
          display.clearDisplay();
          display.setTextSize(1);
          display.setCursor(0, 0);
          display.println("Motion Sensor");
          display.setCursor(0, 20);
          display.println("Initializing...");
          display.display();
          
          vTaskDelay(1000 / portTICK_PERIOD_MS);
          
          if (!initMotionSensor()) {
            display.clearDisplay();
            display.setCursor(0, 0);
            display.println("Motion Sensor");
            display.setCursor(0, 20);
            display.println("Init Failed!");
            display.display();
            vTaskDelay(2000 / portTICK_PERIOD_MS);
            show = 1;
            redraw = true;
            motionSensorActive = false;
          } else {
            redraw = true; // Redraw with sensor data
          }
        }
      }
    }

    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}

void roboEyesTask(void*) {
  while (1) {
    if (show == 1) {
      if (receivedText == ".") roboEyes.setMood(TIRED);
      else if (receivedText == "..") roboEyes.setMood(HAPPY);
      else if (receivedText == "...") roboEyes.setMood(ANGRY);
      else roboEyes.setMood(DEFAULT);

      roboEyes.update();
    }

    vTaskDelay(20 / portTICK_PERIOD_MS);
  }
}

void motionSensorTask(void*) {
  while (1) {
    if (motionSensorActive && motionSensorInitialized) {
      readMotionSensor();
      
      // Update display if motion detected and in motion sensor mode
      if (motionDetected && show == 4) {
        redraw = true;
      }
    }
    vTaskDelay(100 / portTICK_PERIOD_MS);
  }
}

/*=================== Setup ==================*/

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);

  pinMode(TOUCH_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  display.begin(I2C_ADDRESS, true);
  display.setTextColor(SH110X_WHITE);
  // animatedPrint("Hello Mahabub!");

  // Define eye shapes, all values in pixels
  roboEyes.setWidth(30, 30); // byte leftEye, byte rightEye
  roboEyes.setHeight(46, 46); // byte leftEye, byte rightEye
  roboEyes.setBorderradius(100, 100); // byte leftEye, byte rightEye
  roboEyes.setSpacebetween(12); // int space -> can also be negative
  roboEyes.begin(SCREEN_WIDTH, SCREEN_HEIGHT, 100);
  roboEyes.setAutoblinker(ON, 3, 2);
  roboEyes.setIdleMode(ON, 2, 2);

  xTaskCreatePinnedToCore(systemTask,       "System",       4096, NULL, 2, NULL, 0);
  xTaskCreatePinnedToCore(touchTask,        "Touch",        2048, NULL, 2, NULL, 0);
  xTaskCreatePinnedToCore(timeTask,         "Time",         2048, NULL, 1, NULL, 1);
  xTaskCreatePinnedToCore(apiTask,          "API",          4096, NULL, 1, NULL, 1);
  xTaskCreatePinnedToCore(displayTask,      "Display",      4096, NULL, 1, NULL, 1);
  xTaskCreatePinnedToCore(roboEyesTask,     "RoboEyes",     4096, NULL, 1, NULL, 1);
  xTaskCreatePinnedToCore(motionSensorTask, "MotionSensor", 4096, NULL, 1, NULL, 1);
}

/*=================== Loop ==================*/

void loop() {
  vTaskDelay(portMAX_DELAY);
}
