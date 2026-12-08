#include <Arduino.h>

void setup()
{
    pinMode(LED_BUILTIN, OUTPUT);
}

void loop()
{
    digitalWrite(LED_BUILTIN, LED_STATE_ON);
    delay(500);
    digitalWrite(LED_BUILTIN, !LED_STATE_ON);
    delay(500);
}
