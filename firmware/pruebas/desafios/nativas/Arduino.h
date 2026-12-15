#pragma once

#include <stdint.h>

#define F(texto) texto

constexpr int LOW = 0;
constexpr int HIGH = 1;
constexpr int INPUT = 0;
constexpr int OUTPUT = 1;
constexpr int INPUT_PULLUP = 2;

unsigned long millis();
void pinMode(uint8_t pin, int modo);
void digitalWrite(uint8_t pin, int nivel);
int digitalRead(uint8_t pin);
int analogRead(uint8_t pin);
void delayMicroseconds(unsigned int tiempoUs);
unsigned long pulseIn(uint8_t pin, int nivel, unsigned long limiteUs);

inline int constrain(int valor, int minimo, int maximo) {
    return valor < minimo ? minimo : (valor > maximo ? maximo : valor);
}

class PuertoSerialSimulado {
public:
    void begin(unsigned long baudios);
    int available() const;
    int read();
    void print(const char* texto);
    void println(const char* texto);
    void printf(const char* formato, ...);
};

extern PuertoSerialSimulado Serial;
