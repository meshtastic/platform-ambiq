// Deep sleep current of a RAK11722. Awake for 10 s with the LED on, so that a probe can attach, then 30 s asleep.
// The env rak11720_power_off sleeps with soc_power_off() instead, which turns all peripherals off and restarts the chip.
//
// Measure without USB and without the probe, and after a power cycle. A debugger keeps parts of the chip on.
// Prints after each sleep whether the chip reached deep sleep.
#include <Arduino.h>
#include <am_mcu_apollo.h>
#include <soc/soc.h>

// SX1262 of the RAK11720
#define LORA_SCK 8
#define LORA_MISO 9
#define LORA_MOSI 10
#define LORA_NSS 11
#define LORA_DIO1 15
#define LORA_BUSY 16
#define LORA_RESET 17
#define LORA_ANT_SW 18

// Not named in the device header, see PWRCTRL_DEVPWRSTATUS in the datasheet. Writing 1 clears them.
#define CORE_SLEEP (1UL << 29)
#define CORE_DEEP_SLEEP (1UL << 30)
#define SYS_DEEP_SLEEP (1UL << 31)

static void output(uint32_t pin, uint32_t level)
{
    digitalWrite(pin, level); // first, so that the pin starts at the right level
    pinMode(pin, OUTPUT);
}

// After power-up the radio idles at 0.6 mA until it gets the sleep command.
static bool radioSleep()
{
    output(LORA_NSS, HIGH);
    output(LORA_SCK, LOW);
    output(LORA_MOSI, LOW);
    pinMode(LORA_BUSY, INPUT);

    output(LORA_RESET, LOW);
    delay(1);
    digitalWrite(LORA_RESET, HIGH);
    delay(5);
    for (int i = 0; digitalRead(LORA_BUSY); i++) {
        if (i == 100)
            return false;
        delay(1);
    }

    digitalWrite(LORA_NSS, LOW);
    for (int i = 15; i >= 0; i--) { // SetSleep, cold start
        digitalWrite(LORA_MOSI, 0x8400 >> i & 1);
        digitalWrite(LORA_SCK, HIGH);
        digitalWrite(LORA_SCK, LOW);
    }
    digitalWrite(LORA_MOSI, LOW);
    digitalWrite(LORA_NSS, HIGH); // a falling edge would wake it
    delay(2);
    bool asleep = digitalRead(LORA_BUSY);

    for (uint32_t pin : {LORA_MISO, LORA_DIO1, LORA_BUSY, LORA_ANT_SW})
        am_hal_gpio_pinconfig(pin, g_AM_HAL_GPIO_DISABLE);
    return asleep;
}

void setup()
{
    Serial.begin(115200);
    Serial.printf("\r\nchip revision 0x%02lx (B0 is 0x21), reset status 0x%lx\r\n", MCUCTRL->CHIPREV & 0xFF,
                  gAmHalResetStatus & 0x7FF);
    Serial.printf("SIMO buck %s\r\n", PWRCTRL->SUPPLYSTATUS_b.SIMOBUCKON ? "on" : "OFF, expect a high current");
    Serial.printf("radio %s\r\n", radioSleep() ? "asleep" : "DOES NOT ANSWER, expect 0.6 mA");
    output(PIN_LED2, LOW);
}

void loop()
{
    output(LED_BUILTIN, LED_STATE_ON);
    Serial.println("awake for 10 s");
    delay(10000);
    digitalWrite(LED_BUILTIN, !LED_STATE_ON);

    Serial.println("asleep for 30 s");
#ifdef POWER_OFF
    Serial.flush();
    soc_power_off(30000); // setup() then prints the reset status
#endif
    Serial.end(); // an open port keeps its clock running
    PWRCTRL->DEVPWRSTATUS = CORE_SLEEP | CORE_DEEP_SLEEP | SYS_DEEP_SLEEP;
    uint32_t start = millis();
    delay(30000);
    uint32_t ms = millis() - start;
    uint32_t status = PWRCTRL->DEVPWRSTATUS;

    Serial.begin(115200);
    Serial.printf("slept %lu ms, deep sleep: core %s, system %s\r\n", ms, status & CORE_DEEP_SLEEP ? "yes" : "NO",
                  status & SYS_DEEP_SLEEP ? "yes" : "NO");
}
