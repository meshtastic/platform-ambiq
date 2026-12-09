// Endurance test for SPI. Connect MOSI (pad 7) and MISO (pad 6) on the WisBlock connector of a RAK11722.
// Prints the number of transfers and of errors, which must stay 0.
#include <Arduino.h>
#include <SPI.h>

static uint8_t tx[70], rx[70];
static uint32_t transfers, errors;

void setup()
{
    Serial.begin(115200);
    Serial.println("SPI loopback");
    SPI1.begin();
}

void loop()
{
    static const uint32_t clocks[] = {1000000, 4000000, 8000000, 16000000, 24000000};
    for (uint32_t clock : clocks) {
        for (size_t size = 1; size <= sizeof(tx); size++) {
            for (size_t i = 0; i < size; i++)
                tx[i] = random(256);
            memset(rx, 0, sizeof(rx));
            SPI1.beginTransaction(SPISettings(clock, MSBFIRST, transfers & 3));
            SPI1.transfer(tx, rx, size);
            SPI1.endTransaction();
            transfers++;
            if (memcmp(tx, rx, size)) {
                errors++;
                Serial.printf("error at %lu Hz, %u bytes\r\n", clock, size);
            }
        }
    }
    static uint32_t last;
    if (millis() - last >= 1000) {
        last = millis();
        Serial.printf("%lu transfers, %lu errors\r\n", transfers, errors);
    }
    delay(1); // sleeps, so that the power switching is part of the test
}
