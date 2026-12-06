/*=================== Hader files ==================*/

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

/*=================== Global Variable ==================*/

/* WiFi Credentials */
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

/* API URL */
const char* apiURL = "https://mdmahabub.com/api/settings";

/* Variables */
String receivedText = "";
String temText = "Hi";


/*=================== Functions ==================*/


void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }

  Serial.println("\n✅ WiFi Connected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
}

void getAPIData() {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(apiURL);

    int httpCode = http.GET();

    if (httpCode == HTTP_CODE_OK) {
      String payload = http.getString();

      // JSON parsing
      StaticJsonDocument<512> doc;
      DeserializationError error = deserializeJson(doc, payload);

      if (!error) {
        receivedText = doc["text_field"].as<String>();
        /*================================ Receive massage =====================*/
        if (receivedText != temText)
        {
          temText = receivedText;
          Serial.print("📩 Received Text: ");
          Serial.println(receivedText);

        }
        else
        {
          int i = 1;
        }
        
        

        
      } else {
        Serial.println("❌ JSON Parse Error");
      }
    } else {
      Serial.print("❌ HTTP Error: ");
      Serial.println(httpCode);
    }

    http.end();
  } else {
    Serial.println("⚠ WiFi Disconnected, reconnecting...");
    connectWiFi();
  }
}





/*=================== Main Functions ==================*/

void setup() {
  Serial.begin(115200);
  delay(1000);

  connectWiFi();
}

void loop() {
  getAPIData();
  delay(3000);  // Call API every 3 seconds
}

