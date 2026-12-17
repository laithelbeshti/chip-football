"""Finds the C6 board over Bluetooth and passes on the match it shows.

Uses the Bluetooth service of Linux (BlueZ). No pairing and no Wi-Fi, so your
internet stays as it is. The board's side is firmware/team/bluetooth.h.
"""
import struct

SERVICE = "43463038-6368-6970-2d66-6f6f7462616c"
MOMENT = "43463038-6368-6970-2d66-6f6f74626101"
HEAD = struct.Struct("<IIHH2B25h")  # seed, hash, tick, first event, score, positions
EVENT = struct.Struct("<h3b2Bx")  # tick, type, player, other, score


def lines(data, told):
    """Turns one message into the lines a board sends over USB. Each message
    repeats the last events, so `told` remembers which ones we had."""
    seed, digest, tick, first, a, b, *frame = HEAD.unpack_from(data)
    if told.get("seed") != seed:
        told.clear()
        told.update(seed=seed, events=first, tick=-1)
    out = []
    if tick != told["tick"]:
        out.append(f"T,{seed},{tick},{digest:08x},{a},{b}," + ",".join(map(str, frame)))
    for i in range((len(data) - HEAD.size) // EVENT.size):
        if first + i >= told["events"]:
            out.append("E," + ",".join(map(str, EVENT.unpack_from(data, HEAD.size + i * EVENT.size))))
            told["events"] = first + i + 1
    if tick == 4800 and told["tick"] != 4800:
        out.append(f"F,{a},{b}")
    told["tick"] = tick
    return out


board = None  # the one we're linked to


def stop():
    """Lets go of the board, so it stops sending."""
    if board:
        from gi.repository import Gio, GLib
        try:
            Gio.bus_get_sync(Gio.BusType.SYSTEM).call_sync("org.bluez", board, "org.bluez.Device1", "Disconnect", None, None, 0, 5000, None)
        except GLib.Error:
            pass


def listen(handle, say):
    """Runs for ever: look for the board, listen, and start again if it's lost."""
    from gi.repository import Gio, GLib

    bus = Gio.bus_get_sync(Gio.BusType.SYSTEM)
    loop = GLib.MainLoop()
    told, now = {}, {"part": None, "heard": 0, "said": None, "trying": 0}

    def tell(text):
        if text != now["said"]:
            now["said"] = text
            say(text)

    def call(path, interface, method, args=None, then=None, wait=20000):
        def done(b, result):
            try:
                b.call_finish(result)
            except GLib.Error as e:
                if then:
                    then(e)
                return
            if then:
                then(None)
        bus.call("org.bluez", path, "org.bluez." + interface, method, args, None, 0, wait, None, done)

    def things():
        reply = bus.call_sync("org.bluez", "/", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects", None, None, 0, 5000)
        return reply.unpack()[0]

    def changed(_bus, _who, path, _interface, _signal, args):
        value = args.unpack()[1].get("Value")
        if path == now["part"] and value and len(value) >= HEAD.size:
            now["heard"] = GLib.get_monotonic_time()
            for line in lines(bytes(value), told):
                handle("Bluetooth", line)

    def look():
        global board
        try:
            everything = things()
        except GLib.Error:
            tell("Bluetooth isn't running on this computer")
            return True
        radios = [(p, t["org.bluez.Adapter1"]) for p, t in everything.items() if "org.bluez.Adapter1" in t]
        radio = next((p for p, r in radios if r["Powered"]), None)
        if not radio:
            tell("Bluetooth is off. Switch it on and I'll continue" if radios else "This computer has no Bluetooth")
            return True
        found = next(((p, t["org.bluez.Device1"]) for p, t in everything.items()
                      if SERVICE in t.get("org.bluez.Device1", {}).get("UUIDs", [])), None)
        age = (GLib.get_monotonic_time() - now["trying"]) / 1e6
        if found and found[1]["Connected"]:
            part = next((p for p, t in everything.items() if p.startswith(found[0] + "/")
                         and t.get("org.bluez.GattCharacteristic1", {}).get("UUID") == MOMENT), None)
            if part and part != now["part"]:
                board = found[0]
                now.update(part=part, trying=GLib.get_monotonic_time())
                call(part, "GattCharacteristic1", "StartNotify", then=lambda e: e and now.update(part=None))
                tell("Found the boards")
            elif age > 25 and GLib.get_monotonic_time() - now["heard"] > 25e6:
                now.update(part=None, trying=GLib.get_monotonic_time())  # connected, but silent: start again
                call(found[0], "Device1", "Disconnect")
            return True
        if now["part"]:
            now["part"] = None
            tell("Lost the boards, looking again")
        if found and "RSSI" in found[1] and age > 8:
            now.update(trying=GLib.get_monotonic_time())
            call(radio, "Adapter1", "StopDiscovery", then=lambda e: call(found[0], "Device1", "Connect"))
        elif age > 8 and not dict(radios)[radio]["Discovering"]:
            tell("Looking for the boards over Bluetooth")
            only = {"UUIDs": GLib.Variant("as", [SERVICE]), "Transport": GLib.Variant("s", "le")}
            call(radio, "Adapter1", "SetDiscoveryFilter", GLib.Variant("(a{sv})", (only,)),
                 lambda e: call(radio, "Adapter1", "StartDiscovery"))
        return True

    bus.signal_subscribe("org.bluez", "org.freedesktop.DBus.Properties", "PropertiesChanged", None,
                         "org.bluez.GattCharacteristic1", 0, changed)
    look()
    GLib.timeout_add(700, look)
    loop.run()
