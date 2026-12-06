#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>

/*=================== WiFi ==================*/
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

/*=================== Touch & LED ==================*/
#define TOUCH_PIN 4
#define LED_PIN   2

volatile int show = 1;   // 1 = Clock, 2 = API
int touchThreshold = 30;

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

/*=================== Functions ==================*/

void initTime() {
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  struct tm t;
  while (!getLocalTime(&t)) delay(500);
}

void updateTime() {
  struct tm t;
  if (!getLocalTime(&t)) return;
  curHour = t.tm_hour;
  curMinute = t.tm_min;
  curDay = t.tm_mday;
  curMonth = t.tm_mon + 1;
  curYear = t.tm_year + 1900;
}

void drawClock() {
  display.clearDisplay();
  display.setTextSize(3);
  display.setCursor(18, 18);

  if (curHour < 10) display.print("0");
  display.print(curHour);
  display.print(":");
  if (curMinute < 10) display.print("0");
  display.print(curMinute);

  display.setTextSize(1);
  display.setCursor(35, 52);
  display.printf("%02d/%02d/%04d", curDay, curMonth, curYear);
  display.display();
}

void animatedPrint(String text) {
  display.clearDisplay();
  display.setCursor(0, 0);
  for (char c : text) {
    display.print(c);
    display.display();
    vTaskDelay(TYPE_DELAY / portTICK_PERIOD_MS);
  }
}

void connectWiFi() {
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) delay(300);
}

void fetchAPI() {
  if (WiFi.status() != WL_CONNECTED) connectWiFi();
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

void touchTask(void*) {
  while (1) {
    if (touchRead(TOUCH_PIN) < touchThreshold) {
      show = (show == 1) ? 2 : 1;
      digitalWrite(LED_PIN, show == 2);
      redraw = true;

      while (touchRead(TOUCH_PIN) < touchThreshold)
        vTaskDelay(50 / portTICK_PERIOD_MS);
    }
    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}

void timeTask(void*) {
  while (1) {
    if (show == 1) {
      updateTime();
      redraw = true;
    }
    vTaskDelay(1000 / portTICK_PERIOD_MS);
  }
}

void apiTask(void*) {
  while (1) {
    if (show == 2) {
      fetchAPI();
      if (receivedText != lastText) {
        lastText = receivedText;
        redraw = true;
      }
    }
    vTaskDelay(1500 / portTICK_PERIOD_MS);
  }
}

void displayTask(void*) {
  while (1) {
    if (redraw) {
      redraw = false;
      if (show == 1) drawClock();
      else animatedPrint(receivedText.length() ? receivedText : "No API Data");
    }
    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}

/*=================== Setup ==================*/

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  display.begin(I2C_ADDRESS, true);
  display.setTextColor(SH110X_WHITE);
  animatedPrint("Hello Mahabub!");

  connectWiFi();
  initTime();

  xTaskCreatePinnedToCore(touchTask, "Touch", 2048, NULL, 2, NULL, 0);
  xTaskCreatePinnedToCore(timeTask, "Time", 2048, NULL, 1, NULL, 1);
  xTaskCreatePinnedToCore(apiTask, "API", 4096, NULL, 1, NULL, 1);
  xTaskCreatePinnedToCore(displayTask, "Display", 4096, NULL, 1, NULL, 1);
}

/*=================== Loop ==================*/

void loop() {
  vTaskDelay(portMAX_DELAY);
}
