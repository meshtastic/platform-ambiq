// Lists the devices on the I2C bus every 5 s
#include <Arduino.h>
#include <Wire.h>

void setup()
{
    Serial.begin(115200);
    digitalWrite(4, HIGH); // WB_IO2 of the WisBlock connector, turns the supply of the modules on (3V3_S)
    pinMode(4, OUTPUT);
    Wire.begin();
}

void loop()
{
    int found = 0;
    for (uint8_t address = 0x08; address < 0x78; address++) {
        Wire.beginTransmission(address);
        uint8_t error = Wire.endTransmission();
        if (error == 0) {
            Serial.printf("device at 0x%02x\r\n", address);
            found++;
        } else if (error != 2) {
            Serial.printf("bus error %u, check the pull-ups\r\n", error);
            break;
        }
    }
    Serial.printf("%d devices\r\n", found);
    delay(5000);
}
