#!/usr/bin/env python3
"""Repeatedly: start buildx/run, wait 5s, screenshot its window.
If the screenshot is black, report failure and leave the process running
(for investigation); otherwise kill it and restart.

Window ids come from /run/user/<uid>/obs_windows.json (obs-gnome-capture).
"""
import json, os, subprocess, sys, time
import numpy as np
from PIL import Image
from gi.repository import Gio, GLib

SC = "org.gnome.Mutter.ScreenCast"


def find_window(title, wclass, timeout):
    path = "/run/user/%d/obs_windows.json" % os.getuid()
    end = time.time() + timeout
    while True:
        try:
            for w in json.load(open(path)):
                if title and title not in w["title"]:
                    continue
                if wclass and w["class"] != wclass:
                    continue
                return w["id"]
        except (OSError, ValueError):
            pass
        if time.time() >= end:
            return None
        time.sleep(0.5)


def capture(wid, out, timeout):
    bus = Gio.bus_get_sync(Gio.BusType.SESSION)

    def call(path, iface, m, args, sig):
        return bus.call_sync(SC, path, iface, m, args, GLib.VariantType(sig), 0, -1, None)

    s = call("/org/gnome/Mutter/ScreenCast", SC, "CreateSession",
             GLib.Variant("(a{sv})", ({},)), "(o)").unpack()[0]
    sess = SC + ".Session"
    st = call(s, sess, "RecordWindow",
              GLib.Variant("(a{sv})", ({"window-id": GLib.Variant("t", wid)},)), "(o)").unpack()[0]
    loop = GLib.MainLoop()
    ok = [False]

    def on_added(conn, sender, path, iface, name, params, _):
        node = params.unpack()[0]
        r = subprocess.run(["gst-launch-1.0", "-q", "pipewiresrc", "path=%d" % node,
                            "num-buffers=5", "!", "videoconvert", "!", "pngenc",
                            "snapshot=true", "!", "filesink", "location=" + out])
        ok[0] = r.returncode == 0
        loop.quit()

    bus.signal_subscribe(None, SC + ".Stream", "PipeWireStreamAdded", st, None,
                         Gio.DBusSignalFlags.NONE, on_added, None)
    call(s, sess, "Start", None, "()")
    GLib.timeout_add_seconds(timeout, loop.quit)
    loop.run()
    call(s, sess, "Stop", None, "()")
    return ok[0]


def is_black(path, thresh, frac):
    """The stream frame is padded with transparent pixels (alpha 0); only
    alpha > 0 pixels belong to the window. Black if >= frac of them have
    all channels <= thresh."""
    a = np.asarray(Image.open(path).convert("RGBA"), dtype=np.int16)
    px = a[a[..., 3] > 0][:, :3]
    if len(px) == 0:
        return True, 0, 0.0   # no window content at all
    dark = (px.max(axis=1) <= thresh).mean()
    return dark >= frac, len(px), float(dark)


BINARY = "/home/admin/Documents/dows/buildx/run"
CWD = os.path.expanduser("~/.dows")
TITLE = "SD Card Filesystem"
OUT = "/tmp/run_screenshot.png"
THRESH, FRAC = 8, 0.999


def window_ids():
    try:
        return {w["id"] for w in json.load(open("/run/user/%d/obs_windows.json" % os.getuid()))
                if TITLE in w.get("title", "")}
    except (OSError, ValueError):
        return set()


def main():
    for attempt in range(1, 10001):
        print(f"Doing attempt ${attempt}...")
        old = window_ids()
        proc = subprocess.Popen([BINARY], cwd=CWD, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        time.sleep(2)
        try:
            capture(0, OUT, 15)
        except:
            pass
        # obs_windows.json is repopulated lazily: scan until the new window shows up.
        deadline = time.time() + 30
        while True:
            new = window_ids() - old
            if new or proc.poll() is not None or time.time() > deadline:
                break
            time.sleep(0.25)
        if proc.poll() is not None:
            print("#%d: process exited with %s" % (attempt, proc.returncode)); return 2
        if not new:
            print("#%d: window not found after 30s" % attempt); proc.kill(); proc.wait(); return 2
        wid = max(new)
        if not capture(wid, OUT, 15):
            print("#%d: capture failed" % attempt); proc.kill(); proc.wait(); return 2
        black, n, dark = is_black(OUT, THRESH, FRAC)
        print("#%d: %.2f%% dark -> %s" % (attempt, dark * 100, "BLACK" if black else "ok"), flush=True)
        if black:
            print("FAILURE: black screen, pid %d left running, screenshot %s" % (proc.pid, OUT))
            return 1
        proc.terminate()
        try: proc.wait(5)
        except subprocess.TimeoutExpired: proc.kill(); proc.wait()
    return 0


if __name__ == "__main__":
    sys.exit(main())
