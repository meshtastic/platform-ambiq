// Battery voltage on AIN0 of a RAK11722. Compare it with a multimeter at two voltages and correct FACTOR.
#include <Arduino.h>

// Divider of the base board and the module, calculated. The real factor can be much higher, because the divider has a high
// resistance: RAK's firmware uses about 4.6.
#define FACTOR 3.17f

void setup()
{
    Serial.begin(115200);
    analogReadResolution(14);
    analogReference(AR_INTERNAL_2_0);
}

void loop()
{
    uint32_t sum = 0;
    for (int i = 0; i < 16; i++)
        sum += analogRead(PIN_A0);
    float volts = sum / 16.0f * 2.0f / 16384;
    Serial.printf("pin %.3f V, battery about %.2f V\r\n", volts, volts * FACTOR);
    delay(2000);
}
