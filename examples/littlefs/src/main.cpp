// Counts the starts in a file. The number must grow with each reset and power cycle.
//
// The first start formats the file system area. It covers pages where RAK's firmware keeps factory data, so back up the
// flash of a new module before.
#include <Arduino.h>
#include <InternalFileSystem.h>

using namespace Adafruit_LittleFS_Namespace;

void setup()
{
    Serial.begin(115200);
    if (!InternalFS.begin()) {
        Serial.println("no file system");
        return;
    }

    uint32_t starts = 0;
    File file = InternalFS.open("/starts", FILE_O_READ);
    if (file) {
        file.read(&starts, sizeof(starts));
        file.close();
    }
    starts++;

    // Write a new file and put it in place of the old one. If the power fails, one of the two is complete.
    uint32_t begin = micros();
    InternalFS.remove("/starts.tmp");
    file = InternalFS.open("/starts.tmp", FILE_O_WRITE);
    file.write((const uint8_t *)&starts, sizeof(starts));
    file.close();
    bool ok = InternalFS.rename("/starts.tmp", "/starts");

    Serial.printf("start %lu, saved %s in %lu us, %u of %u bytes used\r\n", starts, ok ? "ok" : "NOT", micros() - begin,
                  InternalFS.usedBytes(), InternalFS.totalBytes());
}

void loop()
{
    delay(1000);
}
