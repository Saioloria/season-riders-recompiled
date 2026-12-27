"""Move a real mouse and press real keys inside a hidden KWin, see `tools/play.py --hand`. It never reaches the desktop of the player.

Each line of the file: SECONDS to X Y | by X Y | down BUTTON | up BUTTON | press KEY | release KEY
Places count in the units of the desktop, buttons and keys are the numbers of Linux, such as 0x110 for the left button and 17 for W.
"""
import ctypes
import os
import select
import sys
import time
from pathlib import Path

import dbus

CAPABILITIES = {"pointer": 1, "absolute": 2, "keyboard": 4, "button": 32}
NEEDS = {"to": "absolute", "by": "pointer", "down": "button", "up": "button", "press": "keyboard", "release": "keyboard"}
SEAT_ADDED, DEVICE_RESUMED = 3, 8
KEYBOARD_AND_POINTER = 3


def is_hidden():
    bus = os.environ.get("DBUS_SESSION_BUS_ADDRESS", "")
    return os.environ.get("SEASON_RIDERS_HIDDEN") == "kwin" and bus and f"/run/user/{os.getuid()}/bus" not in bus


def connect():
    for _ in range(50):
        try:
            place = dbus.SessionBus().get_object("org.kde.KWin", "/org/kde/KWin/EIS/RemoteDesktop", introspect=False)
            return dbus.Interface(place, "org.kde.KWin.EIS.RemoteDesktop").connectToEIS(dbus.Int32(KEYBOARD_AND_POINTER))[0].take()
        except dbus.DBusException as problem:
            last = problem
            time.sleep(0.2)
    sys.exit(f"KWin takes no input: {last}")


class Hand:
    def __init__(self, connection):
        self.library = ctypes.CDLL("libei.so.1")
        for name in ("ei_new_sender", "ei_get_event", "ei_event_get_seat", "ei_event_get_device", "ei_device_ref"):
            getattr(self.library, name).restype = ctypes.c_void_p
        self.library.ei_now.restype = ctypes.c_uint64
        self.context = ctypes.c_void_p(self.library.ei_new_sender(None))
        self.devices = {}
        if self.library.ei_setup_backend_fd(self.context, connection):
            sys.exit("libei does not accept the connection")

    def listen(self, seconds):
        select.select([self.library.ei_get_fd(self.context)], [], [], seconds)
        self.library.ei_dispatch(self.context)
        while found := self.library.ei_get_event(self.context):
            event = ctypes.c_void_p(found)
            kind = self.library.ei_event_get_type(event)
            if kind == SEAT_ADDED:
                seat = ctypes.c_void_p(self.library.ei_event_get_seat(event))
                self.library.ei_seat_bind_capabilities(seat, *map(ctypes.c_int, CAPABILITIES.values()), None)
            elif kind == DEVICE_RESUMED:
                self.take(ctypes.c_void_p(self.library.ei_event_get_device(event)))
            self.library.ei_event_unref(event)

    def take(self, device):
        device = ctypes.c_void_p(self.library.ei_device_ref(device))
        self.library.ei_device_start_emulating(device, ctypes.c_uint32(1))
        for name, capability in CAPABILITIES.items():
            if self.library.ei_device_has_capability(device, ctypes.c_int(capability)) & 1:
                self.devices.setdefault(name, device)

    def act(self, action, values):
        device = self.devices.get(NEEDS[action])
        if not device:
            sys.exit(f"KWin gave no device for '{action}'")
        if action == "to":
            self.library.ei_device_pointer_motion_absolute(device, *(ctypes.c_double(float(value)) for value in values))
        elif action == "by":
            self.library.ei_device_pointer_motion(device, *(ctypes.c_double(float(value)) for value in values))
        elif action in ("down", "up"):
            self.library.ei_device_button_button(device, ctypes.c_uint32(int(values[0], 0)), ctypes.c_bool(action == "down"))
        else:
            self.library.ei_device_keyboard_key(device, ctypes.c_uint32(int(values[0], 0)), ctypes.c_bool(action == "press"))
        self.library.ei_device_frame(device, ctypes.c_uint64(self.library.ei_now(self.context)))


def main():
    start = time.monotonic()
    if not is_hidden():
        sys.exit("this moves the mouse only inside a hidden KWin")
    hand = Hand(connect())
    for line in Path(sys.argv[1]).read_text(encoding="utf-8").splitlines():
        if not line.strip():
            continue
        seconds, action, *values = line.split()
        while (left := float(seconds) - (time.monotonic() - start)) > 0:
            hand.listen(min(left, 0.1))
        hand.act(action, values)
    hand.listen(0.5)


if __name__ == "__main__":
    main()
