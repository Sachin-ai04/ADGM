#include <Arduino.h>

// Pins
const int PIN_TRIG   = 0;
const int PIN_ECHO   = 1;
const int PIN_BTN    = 8;

const int PIN_GREEN  = 4;
const int PIN_YELLOW = 3;
const int PIN_RED    = 2;

// Detection settings
const float DETECT_CM = 20.0;
const float CLEAR_CM = 25.0;
const int CONFIRM_READS = 3;

// Timing
const unsigned long DETECT_HOLD_MS = 1000;
const int FLASH_COUNT = 5;
const unsigned long FLASH_MS = 150;
const unsigned long AFTER_EVENT_MS = 1500;

// State
int hits = 0;
int clearReads = 0;
bool needClear = false;

//distance
unsigned long lastDistancePrint = 0;
const unsigned long DISTANCE_PRINT_MS = 250;


void setLeds(bool green, bool yellow, bool red) {
    digitalWrite(PIN_GREEN, green ? HIGH : LOW);
    digitalWrite(PIN_YELLOW, yellow ? HIGH : LOW);
    digitalWrite(PIN_RED, red ? HIGH : LOW);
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


bool inZone(float cm) {
    return cm > 0 && cm <= DETECT_CM;
}


bool isClear(float cm) {
    return cm < 0 || cm >= CLEAR_CM;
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
    Serial.println("SEARCHING");
}


void runDemo() {
    setLeds(false, true, false);
    Serial.println("TARGET DETECTED");

    if (waitMs(DETECT_HOLD_MS)) {
        goSearching();
        return;
    }

    Serial.println("SIMULATED EVENT");

    for (int i = 0; i < FLASH_COUNT; i++) {
        setLeds(false, true, true);

        if (waitMs(FLASH_MS)) {
            goSearching();
            return;
        }

        setLeds(false, true, false);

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
    pinMode(PIN_YELLOW, OUTPUT);
    pinMode(PIN_RED, OUTPUT);

    Serial.begin(115200);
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

    if (millis() - lastDistancePrint >= DISTANCE_PRINT_MS) {
    lastDistancePrint = millis();

    if (cm < 0) {
        Serial.println("Distance: --");
    } else {
        Serial.print("Distance: ");
        Serial.print(cm, 1);
        Serial.println(" cm");
    }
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