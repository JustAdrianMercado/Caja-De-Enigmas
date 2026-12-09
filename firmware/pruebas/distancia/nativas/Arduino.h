#pragma once

#include <stdint.h>

constexpr int LOW = 0;
constexpr int HIGH = 1;
constexpr int INPUT = 0;
constexpr int OUTPUT = 1;

unsigned long millis();
void pinMode(uint8_t pin, int modo);
void digitalWrite(uint8_t pin, int nivel);
void delayMicroseconds(unsigned int tiempoUs);
unsigned long pulseIn(uint8_t pin, int nivel, unsigned long limiteUs);
