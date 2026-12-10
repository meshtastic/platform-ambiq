// random() for games and jitter, getentropy() for keys.
//
// Send any character to get raw samples of the ADC noise behind getentropy(), one per line, until the next reset. Record a
// million and run entropy_check.py on them; one RAK11720 gave about 5 bits of min-entropy per sample, getentropy() needs
// 0.08. The NIST SP 800-90B tool gives a full assessment.
#include <Arduino.h>
#include <soc/soc.h>

void setup()
{
    Serial.begin(115200);
    Serial.print("the same after every start:");
    for (int i = 0; i < 5; i++)
        Serial.printf(" %ld", random(100));

    uint8_t key[32];
    uint32_t start = micros();
    int err = getentropy(key, sizeof(key));
    Serial.printf("\r\ngetentropy %s in %lu us: ", err ? "FAILED" : "ok", micros() - start);
    if (!err)
        Serial.printBuffer(key, sizeof(key), ' ');
    Serial.println();
}

void loop()
{
    if (!Serial.available()) {
        delay(10);
        return;
    }
    static uint16_t samples[256];
    for (;;) {
        vTaskSuspendAll();
        bool ok = soc_adc_read(soc_adc_noise_channel(), AR_INTERNAL_1_5, samples, 256);
        xTaskResumeAll();
        for (int i = 0; ok && i < 256; i++)
            Serial.println(samples[i]);
    }
}
