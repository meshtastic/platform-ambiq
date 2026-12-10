#include <Arduino.h>

void setup()
{
    pinMode(LED_BUILTIN, OUTPUT);
    Serial.begin(115200); // the rak upload needs Serial open, see README.md
}

void loop()
{
    digitalWrite(LED_BUILTIN, LED_STATE_ON);
    delay(500);
    digitalWrite(LED_BUILTIN, !LED_STATE_ON);
    delay(500);
}
