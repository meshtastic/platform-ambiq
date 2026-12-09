// BLE peripheral with the GATT service of Meshtastic, on NimBLE-Arduino. What the phone writes to toRadio comes back on
// fromRadio, and fromNum counts the writes and notifies. Pairing needs the PIN 123456, as on a Meshtastic node with a
// fixed PIN. Build with -DBLE_NO_PIN for pairing without PIN (still encrypted), for tools that cannot enter a PIN.
#include <Arduino.h>
#include <NimBLEDevice.h>

#define MESH_SERVICE_UUID "6ba1b218-15a8-461f-9fa8-5dcae273eafd"
#define TORADIO_UUID "f75c76d2-129e-4dad-a1dd-7866124401e7"
#define FROMRADIO_UUID "2c55e69e-4993-11ed-b878-0242ac120002"
#define FROMNUM_UUID "ed9da18c-a800-4f66-a670-aa7547e34453"
#define PIN 123456

#ifdef BLE_NO_PIN
#define SECURE_READ NIMBLE_PROPERTY::READ_ENC
#define SECURE_WRITE NIMBLE_PROPERTY::WRITE_ENC
#else
#define SECURE_READ (NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::READ_AUTHEN)
#define SECURE_WRITE (NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN)
#endif

static NimBLECharacteristic *fromRadio, *fromNum;
static uint32_t writes;

class ServerEvents : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer *server, NimBLEConnInfo &info) override
    {
        Serial.printf("connected %s\r\n", info.getAddress().toString().c_str());
    }
    void onDisconnect(NimBLEServer *server, NimBLEConnInfo &info, int reason) override
    {
        Serial.printf("disconnected, reason 0x%x\r\n", reason);
        NimBLEDevice::startAdvertising();
    }
    uint32_t onPassKeyDisplay() override
    {
        Serial.printf("PIN %06d\r\n", PIN);
        return PIN;
    }
    void onAuthenticationComplete(NimBLEConnInfo &info) override
    {
        if (!info.isEncrypted()) {
            Serial.println("pairing failed");
            return;
        }
        Serial.printf("paired %s, authenticated %d, bonded %d\r\n", info.getAddress().toString().c_str(),
                      info.isAuthenticated(), info.isBonded());
    }
};

class ToRadioEvents : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &info) override
    {
        NimBLEAttValue value = c->getValue();
        Serial.printf("toRadio %u bytes\r\n", value.length());
        fromRadio->setValue(value);
        fromNum->setValue(++writes);
        fromNum->notify();
    }
};

class FromRadioEvents : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic *c, NimBLEConnInfo &info) override
    {
        Serial.printf("fromRadio read, %u bytes\r\n", c->getValue().length());
    }
};

class FromNumEvents : public NimBLECharacteristicCallbacks {
    void onSubscribe(NimBLECharacteristic *c, NimBLEConnInfo &info, uint16_t value) override
    {
        Serial.printf("fromNum subscribe %u\r\n", value);
    }
};

void setup()
{
    Serial.begin(115200);
    Serial.println("ble_peripheral");

    if (!NimBLEDevice::init("Meshtastic")) {
        Serial.println("ble failed");
        vTaskSuspend(nullptr);
    }
    // The last two bytes of the address, as Meshtastic names its nodes
    NimBLEAddress address = NimBLEDevice::getAddress();
    const uint8_t *addr = address.getVal();
    char name[20];
    snprintf(name, sizeof(name), "Meshtastic_%02x%02x", addr[1], addr[0]);
    NimBLEDevice::setDeviceName(name);
#ifdef BLE_NO_PIN
    NimBLEDevice::setSecurityAuth(true, false, true); // bonding, no MITM, secure connections
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
#else
    NimBLEDevice::setSecurityAuth(true, true, true);
    NimBLEDevice::setSecurityPasskey(PIN);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
#endif

    NimBLEServer *server = NimBLEDevice::createServer();
    server->setCallbacks(new ServerEvents());
    NimBLEService *service = server->createService(MESH_SERVICE_UUID);
    service->createCharacteristic(TORADIO_UUID, NIMBLE_PROPERTY::WRITE | SECURE_WRITE)->setCallbacks(new ToRadioEvents());
    fromRadio = service->createCharacteristic(FROMRADIO_UUID, NIMBLE_PROPERTY::READ | SECURE_READ, 512);
    fromRadio->setCallbacks(new FromRadioEvents());
    fromNum = service->createCharacteristic(FROMNUM_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY | SECURE_READ);
    fromNum->setCallbacks(new FromNumEvents());
    fromNum->setValue(writes);

    NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
    advertising->setName(name);
    advertising->addServiceUUID(MESH_SERVICE_UUID);
    advertising->enableScanResponse(true);
    advertising->start();
    Serial.printf("ble ready, %s, address %s\r\n", name, NimBLEDevice::getAddress().toString().c_str());
}

void loop()
{
    delay(1000);
}
