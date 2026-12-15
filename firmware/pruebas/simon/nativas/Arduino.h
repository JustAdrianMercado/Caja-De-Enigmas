#pragma once

#include <stdint.h>

constexpr int LOW = 0;
constexpr int HIGH = 1;
constexpr int OUTPUT = 1;
constexpr int INPUT_PULLUP = 2;

unsigned long millis();
void pinMode(uint8_t pin, int modo);
void digitalWrite(uint8_t pin, int nivel);
int digitalRead(uint8_t pin);
