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

volatile int show = 1;   // 1 = RoboEyes, 2 = Clock, 3 = API

/*=================== Time ==================*/
const char* ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 6 * 3600;
const int daylightOffset_sec = 0;

int curHour, curMinute, curDay, curMonth, curYear;

/*=================== API ==================*/
String receivedText = "";
String lastText = "";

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

  while (1) {
    int state = digitalRead(TOUCH_PIN);

    if (state == HIGH && !touched) {
      touched = true;

      show++;
      if (show > 3) show = 1;

      digitalWrite(LED_PIN, show == 2);
      redraw = true;

      vTaskDelay(300 / portTICK_PERIOD_MS);
    }

    if (state == LOW) touched = false;

    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}

void timeTask(void*) {
  while (1) {
    if (timeReady && show == 2) {
      updateTime();
      redraw = true;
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

/*=================== Setup ==================*/

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);

  pinMode(TOUCH_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);

  display.begin(I2C_ADDRESS, true);
  display.setTextColor(SH110X_WHITE);
  animatedPrint("Hello Mahabub!");

  // Define eye shapes, all values in pixels
  roboEyes.setWidth(30, 30); // byte leftEye, byte rightEye
  roboEyes.setHeight(46, 46); // byte leftEye, byte rightEye
  roboEyes.setBorderradius(100, 100); // byte leftEye, byte rightEye
  roboEyes.setSpacebetween(12); // int space -> can also be negative
  roboEyes.begin(SCREEN_WIDTH, SCREEN_HEIGHT, 100);
  roboEyes.setAutoblinker(ON, 3, 2);
  roboEyes.setIdleMode(ON, 2, 2);

  xTaskCreatePinnedToCore(systemTask,   "System",   4096, NULL, 2, NULL, 0);
  xTaskCreatePinnedToCore(touchTask,    "Touch",    2048, NULL, 2, NULL, 0);
  xTaskCreatePinnedToCore(timeTask,     "Time",     2048, NULL, 1, NULL, 1);
  xTaskCreatePinnedToCore(apiTask,      "API",      4096, NULL, 1, NULL, 1);
  xTaskCreatePinnedToCore(displayTask,  "Display",  4096, NULL, 1, NULL, 1);
  xTaskCreatePinnedToCore(roboEyesTask, "RoboEyes", 4096, NULL, 1, NULL, 1);
}

/*=================== Loop ==================*/

void loop() {
  vTaskDelay(portMAX_DELAY);
}

