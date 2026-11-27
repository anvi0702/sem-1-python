#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ==========================================
// OLED CONFIGURATION
// ==========================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);

// ==========================================
// PIN CONFIGURATION
// ==========================================

const int SOIL_PIN = A0;
const int WATER_PIN = A1;

const int RELAY_PIN = 7;
const int BUZZER_PIN = 8;

// ==========================================
// SOIL SENSOR CALIBRATION
// CHANGE AFTER TESTING YOUR SENSOR
// ==========================================

int DRY_RAW = 800;
int WET_RAW = 400;

// ==========================================
// MOISTURE THRESHOLDS
// ==========================================

const int DRY_THRESHOLD = 55;
const int TARGET_THRESHOLD = 80;

// ==========================================
// WATER SENSOR CALIBRATION
// Assumes higher reading means water detected
// ==========================================

const int TANK_WET_THRESHOLD = 300;

// ==========================================
// RELAY CONFIGURATION
// Most 5V relay modules are active LOW
// ==========================================

const int RELAY_ON = LOW;
const int RELAY_OFF = HIGH;

// ==========================================
// SYSTEM VARIABLES
// ==========================================

bool pumpRunning = false;
bool wateringRequested = false;
bool wateringCompleted = false;

String systemStatus = "INITIALIZING";

// ==========================================
// READ SOIL SENSOR
// ==========================================

int readSoilRaw() {

  long total = 0;

  for (int i = 0; i < 10; i++) {
    total += analogRead(SOIL_PIN);
    delay(10);
  }

  return total / 10;
}

// ==========================================
// CONVERT RAW VALUE TO PERCENTAGE
// ==========================================

int getMoisturePercentage(int rawValue) {

  int percentage = map(
    rawValue,
    DRY_RAW,
    WET_RAW,
    0,
    100
  );

  return constrain(percentage, 0, 100);
}

// ==========================================
// READ WATER SENSOR
// ==========================================

int readWaterRaw() {

  long total = 0;

  for (int i = 0; i < 10; i++) {
    total += analogRead(WATER_PIN);
    delay(10);
  }

  return total / 10;
}

// ==========================================
// CHECK WATER AVAILABILITY
// ==========================================

bool isTankWaterAvailable(int waterRaw) {

  return waterRaw >= TANK_WET_THRESHOLD;
}

// ==========================================
// PUMP CONTROL
// ==========================================

void pumpON() {

  digitalWrite(RELAY_PIN, RELAY_ON);
  pumpRunning = true;
}

void pumpOFF() {

  digitalWrite(RELAY_PIN, RELAY_OFF);
  pumpRunning = false;
}

// ==========================================
// BUZZER CONTROL - DIRECT CONNECTION
// ==========================================

void buzzerON() {

  digitalWrite(BUZZER_PIN, HIGH);
}

void buzzerOFF() {

  digitalWrite(BUZZER_PIN, LOW);
}

// ==========================================
// OLED DISPLAY
// ==========================================

void updateDisplay(
  int moisture,
  bool tankAvailable
) {

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);

  // Heading
  display.setCursor(0, 0);
  display.println("SMART IRRIGATION");

  display.drawLine(0, 11, 127, 11, SSD1306_WHITE);

  // Soil moisture
  display.setCursor(0, 16);
  display.print("Soil: ");
  display.print(moisture);
  display.println("%");

  // Tank status
  display.setCursor(0, 28);
  display.print("Tank: ");

  if (tankAvailable) {
    display.println("WATER OK");
  } else {
    display.println("EMPTY");
  }

  // Pump status
  display.setCursor(0, 40);
  display.print("Pump: ");
  display.println(pumpRunning ? "ON" : "OFF");

  // System status
  display.setCursor(0, 53);
  display.println(systemStatus);

  display.display();
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Serial.begin(9600);

  // Set safe output levels before enabling outputs
  digitalWrite(RELAY_PIN, RELAY_OFF);
  digitalWrite(BUZZER_PIN, LOW);

  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  pumpOFF();
  buzzerOFF();

  // Initialize OLED
  if (!display.begin(
    SSD1306_SWITCHCAPVCC,
    OLED_ADDRESS
  )) {

    Serial.println("OLED NOT FOUND!");

    pumpOFF();
    buzzerOFF();

    while (true) {
      delay(1000);
    }
  }

  display.clearDisplay();

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 20);
  display.println("SMART IRRIGATION");
  display.println("INITIALIZING...");

  display.display();

  delay(2000);

  systemStatus = "MONITORING";

  Serial.println("SYSTEM STARTED");
}

// ==========================================
// MAIN PROGRAM
// ==========================================

void loop() {

  // STEP 1: Read sensors

  int soilRaw = readSoilRaw();

  int moisture = getMoisturePercentage(soilRaw);

  int waterRaw = readWaterRaw();

  bool tankAvailable = isTankWaterAvailable(waterRaw);

  // STEP 2: Print sensor readings

  Serial.print("Soil Raw: ");
  Serial.print(soilRaw);

  Serial.print(" | Moisture: ");
  Serial.print(moisture);
  Serial.print("%");

  Serial.print(" | Water Raw: ");
  Serial.print(waterRaw);

  Serial.print(" | Tank: ");
  Serial.println(
    tankAvailable ? "AVAILABLE" : "EMPTY"
  );

  // STEP 3: Detect DRY soil

  if (moisture <= DRY_THRESHOLD) {

    wateringCompleted = false;
    wateringRequested = true;
  }

  // STEP 4: Detect target moisture reached

  if (moisture >= TARGET_THRESHOLD) {

    pumpOFF();
    buzzerOFF();

    wateringRequested = false;
    wateringCompleted = true;

    systemStatus = "WATERING DONE";
  }

  // STEP 5: Watering requested

  else if (wateringRequested) {

    // Check tank water availability

    if (!tankAvailable) {

      pumpOFF();
      buzzerON();

      systemStatus = "LOW WATER";
    }

    else {

      buzzerOFF();

      // Continue watering
      pumpON();

      systemStatus = "WATERING";
    }
  }

  // STEP 6: Moderate soil condition

  else if (moisture > DRY_THRESHOLD &&
           moisture < TARGET_THRESHOLD) {

    pumpOFF();
    buzzerOFF();

    systemStatus = "MONITORING";
  }

  // STEP 7: Wet soil condition

  else {

    pumpOFF();
    buzzerOFF();

    systemStatus = "WATERING DONE";
    wateringCompleted = true;
  }

  // STEP 8: Update OLED

  updateDisplay(moisture, tankAvailable);

  // STEP 9: Wait before next monitoring cycle

  delay(500);
}