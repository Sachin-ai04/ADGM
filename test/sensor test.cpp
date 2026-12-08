#include <Arduino.h>

const int PIN_TRIG = 0;
const int PIN_ECHO = 1;
void setup() {
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  Serial.begin(115200);
  delay(1500);
}
void loop() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long us = pulseIn(PIN_ECHO, HIGH, 30000UL);
  if (us == 0) Serial.println("no echo");
  else Serial.println(us * 0.0343f / 2.0f);
  delay(200);
}