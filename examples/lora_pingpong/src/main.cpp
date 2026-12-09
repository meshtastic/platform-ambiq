// Two nodes that answer each other. Shows ping-pong, channel activity detection (CAD) before each transmission, and
// receive in duty cycle, where the radio sleeps between short receive windows.
//
// A node sends "ping <n>" a few seconds after the start and then every 10 to 15 s, and the other answers "pong <n>". A
// node that hears a ping waits 20 to 25 s before it pings itself, so only one of two nodes pings, and their pings do
// not collide. Meshtastic modulation, but with the private sync word 0x12, so that Meshtastic nodes ignore these frames,
// and a preamble of 32 symbols, which leaves room for the radio to sleep.
// EU_868 LongFast at 869.525 MHz by default, below 10 % airtime per node. -DREGION_US: US LongFast at 906.875 MHz.
// -DREGION_EU_866: EU_866 LiteFast at 866.3 MHz, below the 2.5 % of that band, away from the busy LongFast channel.
//
// The same source builds for a RAK4631 on the Adafruit nRF52 core, as a known-good peer. PlatformIO has no board for
// it, so this project has no env for it: use Meshtastic's board file and variant from a checkout of its firmware.
//   [platformio]
//   boards_dir = <meshtastic-firmware>/boards
//   [env:rak4631]
//   platform = platformio/nordicnrf52@11.1.0
//   board = wiscore_rak4631
//   framework = arduino
//   board_build.variants_dir = <meshtastic-firmware>/variants/nrf52840
//   board_build.variant = rak4631
//   lib_deps = https://github.com/jgromes/RadioLib/archive/5878f990bdb4c95c75494a21562c0c5a49659c6f.zip
//   build_flags = -DRADIOLIB_SPI_PARANOID=0
#include <Arduino.h>
#include <RadioLib.h>

#if !defined(ARDUINO_ARCH_AMBIQ)
// RAK4631, values as in Meshtastic. Arduino pin n is GPIO n there.
#define PIN_LORA_NSS 42
#define PIN_LORA_DIO1 47
#define PIN_LORA_BUSY 46
#define PIN_LORA_RESET 38
#define PIN_LORA_ANT_POWER 37
#define LORA_TCXO_VOLTAGE 1.8f
#define LORA_TCXO_STARTUP_US 1000
#endif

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
#define PREAMBLE 32 // Meshtastic's 16 leaves too little time to sleep
#define SYMBOL_US ((1000000UL << SF) / (uint32_t)(BANDWIDTH * 1000)) // 2^SF / bandwidth
#define TX_POWER 10 // dBm, low for the bench

static Module module(PIN_LORA_NSS, PIN_LORA_DIO1, PIN_LORA_RESET, PIN_LORA_BUSY, SPI,
                     SPISettings(4000000, MSBFIRST, SPI_MODE0));
static SX1262 radio(&module);
static TaskHandle_t loopTask;

enum State { LISTEN, SCAN, SEND };
static State state;
static uint32_t stateSince;
static char pending[16]; // waits for a free channel, empty if nothing to send
static uint32_t txAt;    // millis() of the next try to send it
static uint32_t pingAt;  // millis() of our next ping
static uint32_t pings;

// Only wakes the loop task, so that the chip sleeps in between
static void onDio1()
{
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(loopTask, &woken);
    portYIELD_FROM_ISR(woken);
}

static void failed(const char *what, int16_t err)
{
    Serial.printf("%s failed %d\r\n", what, err);
}

static void enter(State next)
{
    state = next;
    stateSince = millis();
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
    int16_t err = radio.begin(FREQUENCY, BANDWIDTH, SF, 5, 0x12, TX_POWER, PREAMBLE, LORA_TCXO_VOLTAGE, false);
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
    return err;
}

// Receive windows of the duty cycle, from the SX1261/2 datasheet (rev 2.2, section 13.1.7):
// - One window has to see 8 symbols of the preamble, RadioLib's minimum for SF7 and above. A preamble that starts just
//   before a window closes is missed there, so the gap is the preamble minus twice that. The gap between two windows
//   is the sleep, the TCXO start-up and about 1 ms, and startReceiveDutyCycle() subtracts the last two from GAP_US.
// - After a detected preamble the radio listens for 2 * rx + sleep. That has to cover the preamble and the header
//   (8 symbols), or the frame is lost. startReceiveDutyCycleAuto() leaves out the header and loses frames.
#define GAP_US ((PREAMBLE - 2 * 8) * SYMBOL_US)
#define SLEEP_US (GAP_US - LORA_TCXO_STARTUP_US - 1000)
#define RX_US ((uint32_t)(((PREAMBLE + 4.25 + 8) * SYMBOL_US - SLEEP_US) / 2 + SYMBOL_US))

// Also after each packet, because the duty cycle ends with it
static int16_t listen()
{
    enter(LISTEN);
    // Header errors on DIO1 too, so that a broken frame cannot leave the radio idle
    int16_t err = radio.startReceiveDutyCycle(RX_US, GAP_US, RADIOLIB_IRQ_RX_DEFAULT_FLAGS,
                                              RADIOLIB_IRQ_RX_DEFAULT_MASK | (1UL << RADIOLIB_IRQ_HEADER_ERR));
    if (err != RADIOLIB_ERR_NONE)
        failed("rx", err);
    return err;
}

static void retryLater()
{
    txAt = millis() + random(500, 2001);
    listen();
}

static void scan()
{
    enter(SCAN);
    int16_t err = radio.startChannelScan();
    if (err != RADIOLIB_ERR_NONE) {
        failed("scan", err);
        retryLater();
    }
}

static void schedulePing(uint32_t earliest, uint32_t latest)
{
    pingAt = millis() + random(earliest, latest + 1);
}

static void onReceive()
{
    uint32_t irq = radio.getIrqFlags();
    if (!(irq & (RADIOLIB_SX126X_IRQ_RX_DONE | RADIOLIB_SX126X_IRQ_HEADER_ERR)))
        return; // a late edge from the mode before

    static char buf[256];
    size_t len = radio.getPacketLength();
    int16_t err = radio.readData((uint8_t *)buf, len);
    float rssi = radio.getRSSI();
    float snr = radio.getSNR();
    if (err == RADIOLIB_ERR_CRC_MISMATCH) {
        Serial.println("crc error");
    } else if (err != RADIOLIB_ERR_NONE) {
        failed("rx", err);
    } else {
        buf[len] = 0;
        bool ping = !strncmp(buf, "ping ", 5);
        if (ping || !strncmp(buf, "pong ", 5)) { // anything else is another network with the same sync word
            unsigned long n = strtoul(buf + 5, nullptr, 10);
            Serial.printf("received %s %lu rssi %.1f snr %.2f\r\n", ping ? "ping" : "pong", n, rssi, snr);
            if (ping) {
                snprintf(pending, sizeof(pending), "pong %lu", n); // replaces a ping of ours, which is not needed now
                schedulePing(20000, 25000);
                scan();
                return;
            }
        }
    }
    listen();
}

static void onScanDone()
{
    int16_t result = radio.getChannelScanResult();
    if (result == RADIOLIB_ERR_UNKNOWN)
        return; // a late edge from the mode before, CAD still runs
    if (result == RADIOLIB_CHANNEL_FREE) {
        enter(SEND);
        int16_t err = radio.startTransmit(pending);
        if (err == RADIOLIB_ERR_NONE)
            return;
        failed("tx", err);
    } else if (result == RADIOLIB_LORA_DETECTED) {
        Serial.println("channel busy");
    } else {
        failed("scan", result);
    }
    retryLater();
}

static void onSent()
{
    if (!(radio.getIrqFlags() & RADIOLIB_SX126X_IRQ_TX_DONE))
        return; // a late edge from the mode before
    int16_t err = radio.finishTransmit();
    if (err != RADIOLIB_ERR_NONE)
        failed("tx", err);
    Serial.printf("sent %s\r\n", pending);
    if (!strncmp(pending, "ping", 4))
        schedulePing(10000, 15000); // from the end of our ping, so that two are at least 10 s apart
    pending[0] = 0;
    listen();
}

void setup()
{
    Serial.begin(115200);
    while (!Serial && millis() < 3000) // USB serial of the RAK4631
        delay(10);
    Serial.println("lora_pingpong");
    loopTask = xTaskGetCurrentTaskHandle();
    int16_t err = initRadio();
    if (err != RADIOLIB_ERR_NONE) {
        Serial.printf("radio failed %d\r\n", err);
        vTaskSuspend(nullptr);
    }
    Serial.println("radio ready");

    // From radio noise, so that two nodes that start together do not ping in step
    uint32_t seed = 0;
    for (int i = 0; i < 4; i++)
        seed = seed << 8 | radio.randomByte();
    randomSeed(seed);

    radio.setDio1Action(onDio1);
    schedulePing(2000, 7000);
    if (listen() == RADIOLIB_ERR_NONE)
        Serial.printf("rx duty cycle, %lu ms on, %lu ms off\r\n", RX_US / 1000, (unsigned long)SLEEP_US / 1000);
}

void loop()
{
    // CAD takes 33 ms and a frame 0.5 s, so 5 s means that DIO1 was missed
    uint32_t until = state != LISTEN ? stateSince + 5000 : pending[0] ? txAt : pingAt;
    int32_t left = until - millis();
    if (ulTaskNotifyTake(pdTRUE, left > 0 ? pdMS_TO_TICKS(left) + 1 : 0)) {
        if (state == LISTEN)
            onReceive();
        else if (state == SCAN)
            onScanDone();
        else
            onSent();
    } else if (state != LISTEN) {
        Serial.printf("%s timeout\r\n", state == SCAN ? "scan" : "tx");
        retryLater();
    } else if (left <= 0) {
        if (!pending[0])
            snprintf(pending, sizeof(pending), "ping %lu", (unsigned long)++pings);
        scan();
    }
}
