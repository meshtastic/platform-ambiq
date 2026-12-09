// Interrupts on a pin that the sketch drives itself, so that no wire is needed. The LED blinks, and each edge wakes a task.
#include <Arduino.h>

static TaskHandle_t task;
static volatile uint32_t edges;

static void onEdge()
{
    edges = edges + 1;
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(task, &woken);
    portYIELD_FROM_ISR(woken);
}

static void printTask(void *)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        Serial.printf("edge %lu, the pin is %s\r\n", edges, digitalRead(LED_BUILTIN) ? "high" : "low");
    }
}

void setup()
{
    Serial.begin(115200);
    xTaskCreate(printTask, "print", 512, nullptr, 2, &task);
    pinMode(LED_BUILTIN, OUTPUT);
    attachInterrupt(digitalPinToInterrupt(LED_BUILTIN), onEdge, CHANGE);
}

void loop()
{
    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
    delay(1000);
}
