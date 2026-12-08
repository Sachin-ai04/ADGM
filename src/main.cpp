#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// OLED Display settings (0.96" I2C SSD1306, 128x64)
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDR 0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
bool oledReady = false;

// Pins for ESP32 DevKit V1
const int PIN_TRIG   = 5;
const int PIN_ECHO   = 18;
const int PIN_BTN    = 19;

const int PIN_GREEN  = 27; // Green leg for searching
const int PIN_BLUE   = 26; // Blue leg for target detected
const int PIN_RED    = 25; // Red leg for missile blast

// Detection settings
// Note: Set DETECT_CM to 50.0 and CLEAR_CM to 55.0 if you want to match the 50 cm zone on the Vercel site
const float DETECT_CM = 25.0;
const float CLEAR_CM  = 30.0;
const int CONFIRM_READS = 3;

// Timing
const unsigned long DETECT_HOLD_MS = 1000;
const int FLASH_COUNT = 5;
const unsigned long FLASH_MS = 150;
const unsigned long AFTER_EVENT_MS = 1500;

// State tracking
int hits = 0;
int clearReads = 0;
bool needClear = false;
int eventCount = 0;

// Laptop & OLED output tracking
unsigned long lastDistancePrint = 0;
const unsigned long DISTANCE_PRINT_MS = 250;
String currentState = "STARTING";
float lastDistance = -1.0;

// Sends formatted JSON to the laptop
void sendDataToLaptop() {
    Serial.print("{\"state\":\"");
    Serial.print(currentState);
    Serial.print("\",\"distance\":");
    Serial.print(lastDistance, 1);
    Serial.println("}");
}

// Common Anode RGB LED (longest leg on 3.3V): LOW turns colour ON
void setLeds(bool green, bool blue, bool red) {
    digitalWrite(PIN_GREEN, green ? LOW : HIGH);
    digitalWrite(PIN_BLUE, blue ? LOW : HIGH);
    digitalWrite(PIN_RED, red ? LOW : HIGH);
}

bool inZone(float cm) {
    return cm > 0 && cm <= DETECT_CM;
}

bool isClear(float cm) {
    return cm < 0 || cm >= CLEAR_CM;
}

void updateOled() {
    if (!oledReady) return;

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    // Top bar: Title + Blast counter
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.print("ADGM MONITOR");
    display.setCursor(86, 0);
    display.print("EVT:");
    display.print(eventCount);
    display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

    // Status line
    if (currentState == "SIMULATED EVENT") {
        display.fillRect(0, 13, 128, 11, SSD1306_WHITE);
        display.setTextColor(SSD1306_BLACK);
        display.setCursor(13, 15);
        display.print("! MISSILE BLAST !");
        display.setTextColor(SSD1306_WHITE);
    } else if (currentState == "TARGET DETECTED") {
        display.setCursor(0, 14);
        display.print("STATE: TARGET LOCK");
    } else if (needClear) {
        display.setCursor(0, 14);
        display.print("STATE: CLEAR ZONE");
    } else {
        display.setCursor(0, 14);
        display.print("STATE: SEARCHING");
    }

    // Large distance readout
    display.setTextSize(2);
    display.setCursor(0, 28);
    if (lastDistance < 0) {
        display.print("NO ECHO");
    } else {
        display.print(lastDistance, 1);
        display.print(" cm");
    }

    // Zone status
    display.setTextSize(1);
    display.setCursor(0, 47);
    display.print("Zone:<=");
    display.print((int)DETECT_CM);
    display.print("cm ");
    display.print(inZone(lastDistance) ? "[LOCK]" : "[SAFE]");

    // Proximity bar (0-100 cm scale with threshold tick)
    display.drawRect(0, 57, 128, 7, SSD1306_WHITE);
    if (lastDistance > 0) {
        float clamped = lastDistance > 100.0f ? 100.0f : lastDistance;
        int fillW = (int)((clamped / 100.0f) * 124.0f);
        if (fillW > 0) {
            display.fillRect(2, 59, fillW, 3, SSD1306_WHITE);
        }
    }
    int zoneX = 2 + (int)((DETECT_CM / 100.0f) * 124.0f);
    display.drawFastVLine(zoneX, 57, 7, SSD1306_INVERSE);

    display.display();
}

float readDistanceCm() {
    digitalWrite(PIN_TRIG, LOW);
    delayMicroseconds(2);

    digitalWrite(PIN_TRIG, HIGH);
    delayMicroseconds(10);

    digitalWrite(PIN_TRIG, LOW);

    unsigned long us = pulseIn(PIN_ECHO, HIGH, 30000UL);

    if (us == 0) {
        return -1;
    }

    return us * 0.0343f / 2.0f;
}

void consumeButton() {
    delay(30);

    while (digitalRead(PIN_BTN) == LOW) {
        delay(10);
    }

    delay(30);
}

bool waitMs(unsigned long ms) {
    unsigned long start = millis();

    while (millis() - start < ms) {
        if (digitalRead(PIN_BTN) == LOW) {
            consumeButton();
            return true;
        }

        delay(10);
    }

    return false;
}

void goSearching() {
    setLeds(true, false, false);
    currentState = "SEARCHING";
    sendDataToLaptop();
    updateOled();
}

void runDemo() {
    setLeds(false, true, false);
    currentState = "TARGET DETECTED";
    sendDataToLaptop();
    updateOled();

    if (waitMs(DETECT_HOLD_MS)) {
        goSearching();
        return;
    }

    eventCount++;
    currentState = "SIMULATED EVENT";
    sendDataToLaptop();
    updateOled();

    for (int i = 0; i < FLASH_COUNT; i++) {
        setLeds(false, false, true);

        if (waitMs(FLASH_MS)) {
            goSearching();
            return;
        }

        setLeds(false, false, false);

        if (waitMs(FLASH_MS)) {
            goSearching();
            return;
        }
    }

    if (waitMs(AFTER_EVENT_MS)) {
        goSearching();
        return;
    }

    needClear = true;
    goSearching();
}

void setup() {
    pinMode(PIN_TRIG, OUTPUT);
    pinMode(PIN_ECHO, INPUT);
    pinMode(PIN_BTN, INPUT_PULLUP);

    pinMode(PIN_GREEN, OUTPUT);
    pinMode(PIN_BLUE, OUTPUT);
    pinMode(PIN_RED, OUTPUT);
    setLeds(false, false, false); // Prevent white flash on boot for Common Anode LED

    Serial.begin(115200);

    // Initialize I2C on D21 (SDA) and D22 (SCL) at 400 kHz for snappy screen updates
    Wire.begin(21, 22);
    Wire.setClock(400000);
    if (display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
        oledReady = true;
        display.clearDisplay();
        display.setTextColor(SSD1306_WHITE);
        display.setTextSize(2);
        display.setCursor(18, 16);
        display.println("ADGM v1");
        display.setTextSize(1);
        display.setCursor(22, 40);
        display.println("System Booting...");
        display.display();
    }

    delay(1500);

    // LED startup test
    setLeds(true, false, false);
    delay(300);

    setLeds(false, true, false);
    delay(300);

    setLeds(false, false, true);
    delay(300);

    goSearching();
}

void loop() {
    // Manual reset
    if (digitalRead(PIN_BTN) == LOW) {
        consumeButton();

        hits = 0;
        clearReads = 0;
        needClear = false;

        goSearching();
        return;
    }

    float cm = readDistanceCm();
    lastDistance = cm;

    // Send data to laptop and refresh OLED every 250 ms
    if (millis() - lastDistancePrint >= DISTANCE_PRINT_MS) {
        lastDistancePrint = millis();
        sendDataToLaptop();
        updateOled();
    }

    if (needClear) {
        if (isClear(cm)) {
            clearReads++;
        } else {
            clearReads = 0;
        }

        if (clearReads >= CONFIRM_READS) {
            needClear = false;
            clearReads = 0;
            updateOled();
        }
    } else {
        if (inZone(cm)) {
            hits++;
        } else {
            hits = 0;
        }

        if (hits >= CONFIRM_READS) {
            hits = 0;
            runDemo();
        }
    }

    delay(60);
}