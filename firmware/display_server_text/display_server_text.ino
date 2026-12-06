#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

/*=================== WiFi ==================*/
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

/*=================== API ==================*/
const char* apiURL = "https://mdmahabub.com/api/settings";

/*=================== Display ==================*/
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define I2C_ADDRESS 0x3C

#define FONT_SIZE 1
#define LINE_HEIGHT (8 * FONT_SIZE)
#define MAX_LINES (SCREEN_HEIGHT / LINE_HEIGHT)

#define MAX_MESSAGES 20
#define TYPE_DELAY 20

Adafruit_SH1106G display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

/*=================== Variables ==================*/
String receivedText = "";
String temText = "Hi";

String lines[MAX_LINES];
int messageCount = 0;

/*=================== Functions ==================*/

void animatedPrint(String text) {
  display.clearDisplay();
  display.setCursor(0, 0);

  for (int i = 0; i < text.length(); i++) {
    display.print(text[i]);
    display.display();
    delay(TYPE_DELAY);
  }
}

void addWrappedLine(String text) {
  int maxCharsPerLine = SCREEN_WIDTH / (6 * FONT_SIZE);

  while (text.length() > 0) {
    String line = text.substring(0, maxCharsPerLine);
    text = text.substring(maxCharsPerLine);

    for (int i = 0; i < MAX_LINES - 1; i++) {
      lines[i] = lines[i + 1];
    }
    lines[MAX_LINES - 1] = line;
  }

  display.clearDisplay();
  display.setCursor(0, 0);

  for (int i = 0; i < MAX_LINES; i++) {
    display.println(lines[i]);
  }

  display.display();
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
  }
}

void getAPIData() {
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
    return;
  }

  HTTPClient http;
  http.begin(apiURL);
  int httpCode = http.GET();

  if (httpCode == HTTP_CODE_OK) {
    String payload = http.getString();
    StaticJsonDocument<512> doc;

    if (deserializeJson(doc, payload) == DeserializationError::Ok) {
      receivedText = doc["text_field"].as<String>();

      if (receivedText != temText) {
        temText = receivedText;
        messageCount++;

        if (messageCount >= MAX_MESSAGES) {
          // display.clearDisplay();
          for (int i = 0; i < MAX_LINES; i++) lines[i] = "";
          messageCount = 0;
        }

        animatedPrint(receivedText);
        
        
        delay(300);
        // addWrappedLine(receivedText);
      }
    }
  }

  http.end();
}

/*=================== Setup ==================*/

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);

  if (!display.begin(I2C_ADDRESS, true)) {
    while (1);
  }

  display.setTextSize(FONT_SIZE);
  display.setTextColor(SH110X_WHITE);
  display.clearDisplay();

  animatedPrint("Hello Mahabub!");
  delay(1000);

  connectWiFi();
}

/*=================== Loop ==================*/

void loop() {
  getAPIData();
  delay(300);
}
