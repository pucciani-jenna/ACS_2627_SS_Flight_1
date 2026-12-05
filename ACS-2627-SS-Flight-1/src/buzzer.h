#ifndef BUZZER_H
#define BUZZER_H

#include <Arduino.h>

#define BUZZER_PIN 23

extern const char *superMarioIntro;
extern const char *footballFanfare;

// Bat 12/5/2026: Starts a random melody here
void setupBuzzer();

#endif
