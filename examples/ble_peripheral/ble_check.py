# Checks the ble_peripheral example from the PC with bleak: advertising, pairing with the PIN, the Meshtastic service,
# write, read and notify. Usage: ble_check.py <address> [rounds] [--no-pin] [--pin=123456] [--keep-bond], with the
# address that the sketch prints. Needs Windows, a Bluetooth adapter and `pip install bleak`. Removes an old bond first,
# so that every run pairs again, unless --keep-bond: then it connects with the bond of the last run, which the board
# must still have. Only the given address counts: real Meshtastic nodes advertise the same service and name pattern.
import asyncio
import sys

from bleak import BleakClient, BleakScanner
from winrt.windows.devices.bluetooth import BluetoothLEDevice
from winrt.windows.devices.enumeration import DevicePairingKinds, DevicePairingProtectionLevel

SERVICE = "6ba1b218-15a8-461f-9fa8-5dcae273eafd"
TORADIO = "f75c76d2-129e-4dad-a1dd-7866124401e7"
FROMRADIO = "2c55e69e-4993-11ed-b878-0242ac120002"
FROMNUM = "ed9da18c-a800-4f66-a670-aa7547e34453"
PIN = next((a[6:] for a in sys.argv if a.startswith("--pin=")), "123456")


async def pair(address, with_pin):
    """Pairs through Windows, which bleak cannot do with a PIN. Returns the status name."""
    device = await BluetoothLEDevice.from_bluetooth_address_async(int(address.replace(":", ""), 16))
    pairing = device.device_information.pairing
    if pairing.is_paired:
        await pairing.unpair_async()

    def requested(sender, args):
        print("pairing asks for %s" % args.pairing_kind, flush=True)
        if args.pairing_kind == DevicePairingKinds.PROVIDE_PIN:
            args.accept_with_pin(PIN)
        else:
            args.accept()

    custom = pairing.custom
    token = custom.add_pairing_requested(requested)
    try:
        kinds = DevicePairingKinds.CONFIRM_ONLY | DevicePairingKinds.PROVIDE_PIN
        level = DevicePairingProtectionLevel.ENCRYPTION_AND_AUTHENTICATION if with_pin else DevicePairingProtectionLevel.ENCRYPTION
        result = await custom.pair_with_protection_level_async(kinds, level)
    finally:
        custom.remove_pairing_requested(token)
    device.close()
    return result.status.name


async def main(address, rounds):
    found = {}

    def seen(device, adv):
        if device.address.upper() == address and SERVICE in [u.lower() for u in adv.service_uuids] and not found:
            found[device.address] = (device, adv)
            print("advertising %s %s rssi %d" % (device.address, adv.local_name, adv.rssi), flush=True)

    async with BleakScanner(seen):
        for _ in range(100):
            await asyncio.sleep(0.1)
            if found:
                break
    if not found:
        sys.exit("%s does not advertise the Meshtastic service" % address)
    device, adv = next(iter(found.values()))
    if "--keep-bond" not in sys.argv:
        status = await pair(device.address, "--no-pin" not in sys.argv)
        print("pairing: %s" % status, flush=True)
        if status not in ("PAIRED", "ALREADY_PAIRED"):
            sys.exit("not paired")

    async with BleakClient(device, timeout=20) as client:
        print("connected, mtu %d" % client.mtu_size, flush=True)
        names = [c.uuid for s in client.services if s.uuid == SERVICE for c in s.characteristics]
        print("service has %d characteristics: %s" % (len(names), ", ".join(sorted(names))), flush=True)

        notes = asyncio.Queue()
        await client.start_notify(FROMNUM, lambda _, data: notes.put_nowait(int.from_bytes(data, "little")))
        bad = 0
        for i in range(rounds):
            data = ("round %d " % i).encode() * (i + 1)
            await client.write_gatt_char(TORADIO, data, response=True)
            count = await asyncio.wait_for(notes.get(), 5)
            back = await client.read_gatt_char(FROMRADIO)
            ok = back == data
            bad += not ok
            print("wrote %d bytes, fromNum %d, read back %s" % (len(data), count, "same" if ok else back), flush=True)
        await client.stop_notify(FROMNUM)
    print("done, %d bad" % bad)


args = [a for a in sys.argv[1:] if not a.startswith("--")]
if not args:
    sys.exit("usage: ble_check.py <address> [rounds] [--no-pin] [--pin=123456]")
asyncio.run(main(args[0].upper(), int(args[1]) if len(args) > 1 else 3))
