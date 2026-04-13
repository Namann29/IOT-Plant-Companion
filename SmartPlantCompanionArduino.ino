#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>

// ===== OLED SETUP =====
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// ===== DHT SETUP =====
#define DHTPIN 2
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// ===== PINS =====
#define SOIL_PIN A0
#define pumpPin 7   // Transistor base connected here

// ===== MOISTURE CONTROL =====
int dryThreshold = 700;      // Soil dry level
int buffer = 30;             // Prevent flickering (hysteresis)

// ===== STATE VARIABLES =====
bool pumpState = false;
bool lastPumpState = false;

unsigned long lastSwitch = 0;
unsigned long blinkTimer = 0;
unsigned long lastSerialSend = 0;
unsigned long lastSensorRead = 0;

bool showCute = true;
bool blink = false;

// Sensor readings (updated every 2 seconds)
int moisture = 512;
float temp = 25.0;
float hum = 60.0;

// ===== LOADING SCREEN =====
void loadingScreen() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(30, 10);
  display.print("Starting...");

  for (int i = 0; i <= 100; i += 10) {
    display.drawRect(14, 30, 100, 10, SSD1306_WHITE);
    display.fillRect(14, 30, i, 10, SSD1306_WHITE);
    display.display();
    delay(120);
  }

  display.clearDisplay();
  display.drawCircle(64, 32, 12, SSD1306_WHITE);
  display.fillCircle(60, 28, 2, SSD1306_WHITE);
  display.fillCircle(68, 28, 2, SSD1306_WHITE);
  display.drawLine(58, 36, 70, 36, SSD1306_WHITE);

  display.setCursor(40, 50);
  display.print("Ready!");
  display.display();

  delay(1000);
}

void setup() {
  pinMode(pumpPin, OUTPUT);
  digitalWrite(pumpPin, LOW); // Pump OFF initially

  Serial.begin(9600);
  dht.begin();

  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.setTextColor(SSD1306_WHITE);

  loadingScreen();
  
  // Initial sensor read
  readSensors();
}

void readSensors() {
  moisture = analogRead(SOIL_PIN);
  
  float newTemp = dht.readTemperature();
  float newHum = dht.readHumidity();
  
  if (!isnan(newTemp)) temp = newTemp;
  if (!isnan(newHum)) hum = newHum;
}

void updatePumpControl() {
  // Stable pump control with hysteresis
  if (!pumpState && moisture > dryThreshold + buffer) {
    pumpState = true;
  }
  else if (pumpState && moisture < dryThreshold - buffer) {
    pumpState = false;
  }
  
  digitalWrite(pumpPin, pumpState ? HIGH : LOW);
}

void sendSerialData() {
  // Format: M:xxx.xx,T:xxx.xx,H:xxx.xx,P:x
  Serial.print("M:");
  Serial.print(moisture);
  Serial.print(",T:");
  Serial.print(temp, 2);
  Serial.print(",H:");
  Serial.print(hum, 2);
  Serial.print(",P:");
  Serial.println(pumpState ? "1" : "0");
}

void checkSerialCommands() {
  if (Serial.available() > 0) {
    char cmd = Serial.read();
    
    // Clear any pending bytes
    while (Serial.available() > 0) Serial.read();
    
    if (cmd == '1') {
      // Manual pump ON
      pumpState = true;
      digitalWrite(pumpPin, HIGH);
      Serial.print("CMD: Pump ON (manual)");
    }
    else if (cmd == '0') {
      // Manual pump OFF
      pumpState = false;
      digitalWrite(pumpPin, LOW);
      Serial.print("CMD: Pump OFF (manual)");
    }
    
    // Send confirmation
    Serial.print(",P:");
    Serial.println(pumpState ? "1" : "0");
  }
}

void drawTechnicalScreen() {
  display.setTextSize(1);

  display.setCursor(20, 0);
  display.print("SYSTEM DATA");

  display.setCursor(0, 15);
  display.print("Moisture: ");
  display.println(moisture);

  display.setCursor(0, 27);
  display.print("Temp: ");
  display.print(temp, 1);
  display.println(" C");

  display.setCursor(0, 39);
  display.print("Humidity: ");
  display.print(hum, 1);
  display.println(" %");
  
  // Pump status
  display.setCursor(0, 52);
  display.print("Pump: ");
  display.print(pumpState ? "ON " : "OFF");
  
  // Manual override indicator if pump state doesn't match threshold
  bool autoState = (moisture > dryThreshold);
  if (pumpState != autoState) {
    display.setCursor(72, 52);
    display.print("(MANUAL)");
  }
}

void drawCuteScreen() {
  display.setCursor(15, 0);

  if (moisture > dryThreshold) display.print("I need water!");
  else if (temp > 35) display.print("Too hot!");
  else if (temp < 20) display.print("Too cold!");
  else display.print("Feeling great!");

  // FACE
  display.drawCircle(64, 28, 14, SSD1306_WHITE);

  // EYES
  if (blink) {
    display.drawLine(58, 24, 62, 24, SSD1306_WHITE);
    display.drawLine(66, 24, 70, 24, SSD1306_WHITE);
  } else {
    display.fillCircle(60, 24, 2, SSD1306_WHITE);
    display.fillCircle(68, 24, 2, SSD1306_WHITE);
  }

  // MOUTH
  if (moisture < dryThreshold && temp > 20 && temp < 35) {
    display.drawLine(58, 34, 70, 34, SSD1306_WHITE); // happy
  } else {
    display.drawLine(58, 36, 70, 32, SSD1306_WHITE); // sad/tilt
  }

  // BOTTOM TEXT
  display.setCursor(10, 50);

  if (moisture > dryThreshold) display.print("Water me pls...");
  else if (temp > 35) display.print("Its too hot!");
  else if (temp < 20) display.print("So cold!");
  else display.print("All good :)");
  
  // Small pump indicator in corner
  if (pumpState) {
    display.fillRect(118, 0, 4, 4, SSD1306_WHITE);
  }
}

void loop() {
  unsigned long currentMillis = millis();
  
  // ===== CHECK SERIAL COMMANDS =====
  checkSerialCommands();
  
  // ===== READ SENSORS (every 2 seconds) =====
  if (currentMillis - lastSensorRead >= 2000) {
    readSensors();
    updatePumpControl();
    lastSensorRead = currentMillis;
  }
  
  // ===== SEND SERIAL DATA (every 1 second) =====
  if (currentMillis - lastSerialSend >= 1000) {
    sendSerialData();
    lastSerialSend = currentMillis;
  }

  // ===== SCREEN SWITCH =====
  if (currentMillis - lastSwitch > 4000) {
    showCute = !showCute;
    lastSwitch = currentMillis;
  }

  // ===== BLINK ANIMATION =====
  if (currentMillis - blinkTimer > 1000) {
    blink = !blink;
    blinkTimer = currentMillis;
  }

  // ===== UPDATE DISPLAY =====
  display.clearDisplay();
  
  if (!showCute) {
    drawTechnicalScreen();
  } else {
    drawCuteScreen();
  }

  display.display();
  
  // Small delay to prevent display flicker
  delay(50);
}