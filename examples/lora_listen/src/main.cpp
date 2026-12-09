// Receiver for a stock Meshtastic node on the default channel of its region, so that a known-good node can stay as it is.
// Prints the 16 byte Meshtastic header of each packet. Never transmits.
//
// EU_868 LongFast at 869.525 MHz by default. -DREGION_US: US LongFast at 906.875 MHz. -DREGION_EU_866: EU_866 LiteFast
// at 866.3 MHz, slot 2 of 4 from the hash of "LiteFast", away from the busy LongFast channel.
#include <Arduino.h>
#include <RadioLib.h>

#if defined(REGION_US)
#define FREQUENCY 906.875
#define BANDWIDTH 250.0
#define SF 11
#elif defined(REGION_EU_866)
#define FREQUENCY 866.3
#define BANDWIDTH 125.0
#define SF 9
#else
#define FREQUENCY 869.525
#define BANDWIDTH 250.0
#define SF 11
#endif

static Module module(PIN_LORA_NSS, PIN_LORA_DIO1, PIN_LORA_RESET, PIN_LORA_BUSY, SPI,
                     SPISettings(4000000, MSBFIRST, SPI_MODE0));
static SX1262 radio(&module);
static TaskHandle_t loopTask;

// Only wakes the loop task, so that the chip sleeps between packets
static void onDio1()
{
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(loopTask, &woken);
    portYIELD_FROM_ISR(woken);
}

// Right after begin(): calibration errors mean that the TCXO needs more than the 5 ms that begin() gives it. RadioLib
// does not check, and the next setTCXO() clears them.
static void reportErrors()
{
    uint8_t e[2];
    if (module.SPIreadStream(RADIOLIB_SX126X_CMD_GET_DEVICE_ERRORS, e, 2) == RADIOLIB_ERR_NONE && (e[0] | e[1]))
        Serial.printf("radio errors 0x%02x%02x\r\n", e[0], e[1]);
}

// The same calls as Meshtastic on a RAK4631
static int16_t initRadio()
{
    pinMode(PIN_LORA_ANT_POWER, OUTPUT);
    digitalWrite(PIN_LORA_ANT_POWER, HIGH);
    SPI.begin();
    // 22 dBm as Meshtastic, unused here
    int16_t err = radio.begin(FREQUENCY, BANDWIDTH, SF, 5, 0x2B, 22, 16, LORA_TCXO_VOLTAGE, false);
    if (err == RADIOLIB_ERR_NONE)
        reportErrors();
    if (err == RADIOLIB_ERR_NONE)
        err = radio.setTCXO(LORA_TCXO_VOLTAGE, LORA_TCXO_STARTUP_US);
    if (err == RADIOLIB_ERR_NONE)
        err = radio.setCurrentLimit(140);
    if (err == RADIOLIB_ERR_NONE)
        err = radio.setDio2AsRfSwitch(true);
    if (err == RADIOLIB_ERR_NONE)
        err = radio.setStandbyXOSC(true);
    if (err == RADIOLIB_ERR_NONE)
        err = radio.setRxBoostedGainMode(true);
    if (err == RADIOLIB_ERR_NONE)
        err = module.SPIsetRegValue(0x08B5, 0x01, 0, 0); // undocumented, Meshtastic sets it for sensitivity
    if (err == RADIOLIB_ERR_NONE)
        err = radio.setCRC(1);
    if (err != RADIOLIB_ERR_NONE)
        return err;

    // Before the receiver starts, so that no edge is lost
    radio.setDio1Action(onDio1);
    // Continuous, it keeps running after each packet
    return radio.startReceive(RADIOLIB_SX126X_RX_TIMEOUT_INF,
                              RADIOLIB_IRQ_RX_DEFAULT_FLAGS | (1UL << RADIOLIB_IRQ_PREAMBLE_DETECTED));
}

void setup()
{
    Serial.begin(115200);
    Serial.println("lora_listen");
    loopTask = xTaskGetCurrentTaskHandle();
    int16_t err = initRadio();
    if (err != RADIOLIB_ERR_NONE) {
        Serial.printf("radio failed %d\r\n", err);
        vTaskSuspend(nullptr);
    }
    Serial.println("radio ready");
}

void loop()
{
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    static uint8_t buf[256];
    size_t len = radio.getPacketLength();
    int16_t err = radio.readData(buf, len);
    if (err == RADIOLIB_ERR_CRC_MISMATCH) {
        Serial.println("crc error");
        return;
    }
    if (err != RADIOLIB_ERR_NONE) {
        Serial.printf("read failed %d\r\n", err);
        return;
    }
    if (len < 16) {
        Serial.printf("short packet len %u\r\n", len);
        return;
    }

    // Header: to, from, id, flags, channel hash. Little endian, as on every MCU that runs Meshtastic.
    uint32_t to, from, id;
    memcpy(&to, buf, 4);
    memcpy(&from, buf + 4, 4);
    memcpy(&id, buf + 8, 4);
    uint8_t flags = buf[12];
    Serial.printf("packet from !%08lx to !%08lx id 0x%08lx hops %u/%u channel 0x%02x len %u rssi %.1f snr %.2f\r\n",
                  (unsigned long)from, (unsigned long)to, (unsigned long)id, flags & 0x07, flags >> 5, buf[13], len,
                  radio.getRSSI(), radio.getSNR());
}
