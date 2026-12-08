// Prints the time once per second and echoes what it receives.
// The three clocks must agree with each other and with the clock of the PC.
#include <Arduino.h>

void setup()
{
    pinMode(LED_BUILTIN, OUTPUT);
    Serial.begin(115200);
    Serial.println("hello");
}

void loop()
{
    static TickType_t wake = xTaskGetTickCount();
    static bool on;
    digitalWrite(LED_BUILTIN, (on = !on) ? LED_STATE_ON : !LED_STATE_ON);

    Serial.printf("tick %lu millis %lu micros %lu\r\n", xTaskGetTickCount(), millis(), micros());
    while (Serial.available())
        Serial.write(Serial.read());

    xTaskDelayUntil(&wake, configTICK_RATE_HZ);
}
