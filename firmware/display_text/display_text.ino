#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define I2C_ADDRESS 0x3C   // Try 0x3D if this doesn't work

Adafruit_SH1106G display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

void setup() {
  Serial.begin(115200);

  // Start I2C
  Wire.begin(21, 22); // SDA, SCL

  // Initialize display
  if (!display.begin(I2C_ADDRESS, true)) {
    Serial.println("SH1106 OLED not found");
    while (1);
  }

  display.clearDisplay();
  display.display();

  // Text settings
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);
  display.setCursor(0, 0);

  // Display text
  display.println("Hello Mahabub!hghjghghkghghgjhghjgjhgjhgjgghjghghjg");
  display.println("ESP32 + SH1106");
  display.println("1.3 inch OLED");
  display.println("Text Display OK");

  display.display();
}

void loop() {
  // Nothing here
}
