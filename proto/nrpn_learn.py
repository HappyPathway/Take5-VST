"""
Take 5 NRPN Map Builder
========================
Interactive tool to capture confirmed NRPN numbers directly from the hardware.

Workflow:
  1. On the Take 5: Global → MIDI Param Send → NRPN
  2. Run this script in --map mode
  3. When prompted, move the named knob/control fully (min→max or max→min)
  4. The script captures the NRPN number and records it
  5. Repeat for all parameters
  6. At the end, the confirmed map is written to nrpn_map.json and printed
     as a Python dict ready to paste into take5_midi.py

Modes:
  python3 proto/nrpn_learn.py --monitor          # raw NRPN stream, Ctrl-C to stop
  python3 proto/nrpn_learn.py --map              # interactive guided mapping
  python3 proto/nrpn_learn.py --map --resume     # resume a partial session
  python3 proto/nrpn_learn.py --dump             # print current nrpn_map.json

Prerequisites:
  pip install mido python-rtmidi
"""

from __future__ import annotations

import argparse
import json
import os
import sys
import time
import threading
from collections import deque
from pathlib import Path

import mido

# ── Config ──────────────────────────────────────────────────────────────────

TAKE5_NAME_FRAGMENT = "Take5"
MAP_FILE = Path(__file__).parent / "nrpn_map.json"

# Ordered list of parameters to learn.
# Groups: (group_name, [(param_key, human_label), ...])
PARAM_GROUPS: list[tuple[str, list[tuple[str, str]]]] = [
    ("OSC 1", [
        ("osc1_octave",     "OSC 1 Octave knob (turn fully left then right)"),
        ("osc1_pitch",      "OSC 1 Pitch / Fine knob"),
        ("osc1_shape",      "OSC 1 Shape knob (fully left to right)"),
    ]),
    ("OSC 2", [
        ("osc2_octave",     "OSC 2 Octave knob"),
        ("osc2_pitch",      "OSC 2 Pitch / Fine knob"),
        ("osc2_shape",      "OSC 2 Shape knob"),
        ("osc_sync",        "Sync button (press ON then OFF)"),
    ]),
    ("Mixer", [
        ("osc1_level",      "OSC 1 Level knob"),
        ("osc1_sub_level",  "Sub Osc Level knob"),
        ("osc2_level",      "OSC 2 Level knob"),
        ("noise_level",     "Noise Level knob"),
        ("osc_fm",          "FM (OSC 2 → 1) knob"),
    ]),
    ("Filter", [
        ("cutoff",          "Filter Cutoff knob (all the way left then right)"),
        ("resonance",       "Filter Resonance knob"),
        ("drive",           "Drive knob"),
        ("env1_to_filter",  "Env 1 Amount knob (filter env depth)"),
        ("filter_key_track","Filter Key Track — Program menu: Key→Filter"),
    ]),
    ("Envelope 1", [
        ("env1_attack",     "ENV 1 Attack knob"),
        ("env1_decay",      "ENV 1 Decay knob"),
        ("env1_sustain",    "ENV 1 Sustain knob"),
        ("env1_release",    "ENV 1 Release knob"),
    ]),
    ("Envelope 2 (Amp)", [
        ("env2_attack",     "ENV 2 Attack knob"),
        ("env2_decay",      "ENV 2 Decay knob"),
        ("env2_sustain",    "ENV 2 Sustain knob"),
        ("env2_release",    "ENV 2 Release knob"),
        ("env2_amount",     "ENV 2 Amount knob"),
    ]),
    ("LFO 1", [
        ("lfo1_rate",       "LFO 1 Rate knob"),
        ("lfo1_amount",     "LFO 1 Amount knob"),
        ("lfo1_shape",      "LFO 1 Shape button (cycle through shapes)"),
    ]),
    ("LFO 2", [
        ("lfo2_rate",       "LFO 2 Rate knob"),
        ("lfo2_amount",     "LFO 2 Amount knob"),
        ("lfo2_shape",      "LFO 2 Shape button (cycle through shapes)"),
    ]),
    ("Effects", [
        ("fx_mix",          "FX Mix knob (delay/chorus blend)"),
        ("fx_time",         "FX Time knob"),
        ("reverb_mix",      "Reverb Mix knob"),
        ("reverb_decay",    "Reverb Decay — Program menu"),
    ]),
    ("Performance", [
        ("overdrive",       "Overdrive knob"),
        ("vintage",         "Vintage knob"),
        ("glide_rate",      "Glide Rate knob"),
        ("master_volume",   "Master Volume knob"),
    ]),
    ("Mod Matrix slot 1 (sample)", [
        ("mod1_source",     "Mod slot 1: cycle SOURCE selector"),
        ("mod1_dest",       "Mod slot 1: cycle DEST selector"),
        ("mod1_amount",     "Mod slot 1: AMOUNT knob"),
    ]),
]


# ── NRPN decoder ─────────────────────────────────────────────────────────────

class NRPNDecoder:
    """
    Stateful NRPN decoder. Feed it CC messages one at a time.
    Calls on_nrpn(channel, msb, lsb, value) when a complete NRPN is received.
    """

    def __init__(self, on_nrpn):
        self._on_nrpn = on_nrpn
        self._state: dict[int, dict] = {}  # per channel

    def feed(self, msg: mido.Message):
        if msg.type != "control_change":
            return
        ch = msg.channel
        s = self._state.setdefault(ch, {"msb": None, "lsb": None, "data_msb": None})

        if msg.control == 99:    # NRPN param MSB
            s["msb"] = msg.value
            s["lsb"] = None
        elif msg.control == 98:  # NRPN param LSB
            s["lsb"] = msg.value
        elif msg.control == 6:   # Data entry MSB
            s["data_msb"] = msg.value
        elif msg.control == 38:  # Data entry LSB (completes the message)
            if s["msb"] is not None and s["lsb"] is not None and s["data_msb"] is not None:
                value = (s["data_msb"] << 7) | msg.value
                self._on_nrpn(ch, s["msb"], s["lsb"], value)
                s["msb"] = s["lsb"] = s["data_msb"] = None
        elif msg.control == 6 and s.get("data_msb") is not None:
            # Some synths send CC6 only (7-bit param). Fire immediately.
            if s["msb"] is not None and s["lsb"] is not None:
                self._on_nrpn(ch, s["msb"], s["lsb"], s["data_msb"])
                s["msb"] = s["lsb"] = s["data_msb"] = None


# ── Port helpers ──────────────────────────────────────────────────────────────

def find_port(names: list[str], fragment: str) -> str | None:
    for name in names:
        if fragment.lower() in name.lower():
            return name
    return None


def require_take5_input() -> str:
    port = find_port(mido.get_input_names(), TAKE5_NAME_FRAGMENT)
    if not port:
        print(f"ERROR: No MIDI input containing '{TAKE5_NAME_FRAGMENT}' found.")
        print("Available inputs:", mido.get_input_names())
        sys.exit(1)
    return port


# ── Monitor mode ─────────────────────────────────────────────────────────────

def cmd_monitor():
    port_name = require_take5_input()
    print(f"Monitoring NRPNs on '{port_name}'. Move knobs on the Take 5. Ctrl-C to stop.\n")
    print(f"{'Time':>10}  {'Ch':>2}  {'MSB':>4}  {'LSB':>4}  {'Value':>6}  {'14-bit range':>14}")
    print("-" * 60)

    recent: deque = deque(maxlen=100)
    last_seen: dict[tuple, int] = {}  # (msb, lsb) → last value

    def on_nrpn(ch, msb, lsb, value):
        key = (ch, msb, lsb)
        prev = last_seen.get(key)
        last_seen[key] = value
        delta = f"  Δ{value-prev:+d}" if prev is not None else ""
        ts = time.strftime("%H:%M:%S")
        print(f"{ts:>10}  {ch:>2}  {msb:>4}  {lsb:>4}  {value:>6}{delta}")
        recent.append((ch, msb, lsb, value))

    decoder = NRPNDecoder(on_nrpn)
    with mido.open_input(port_name) as port:
        try:
            while True:
                msg = port.receive(block=True)
                if msg.type in ("clock", "active_sensing"):
                    continue
                decoder.feed(msg)
        except KeyboardInterrupt:
            pass

    if recent:
        print(f"\nSaw {len(last_seen)} distinct NRPN parameters.")
        unique = sorted(last_seen.keys())
        print("Parameters seen (ch, msb, lsb):")
        for ch, msb, lsb in unique:
            print(f"  ch={ch} msb={msb} lsb={lsb}  last_value={last_seen[(ch,msb,lsb)]}")


# ── Map mode ──────────────────────────────────────────────────────────────────

def cmd_map(resume: bool):
    from collections import Counter

    port_name = require_take5_input()

    # Load existing map if resuming
    nrpn_map: dict[str, dict] = {}
    if resume and MAP_FILE.exists():
        with open(MAP_FILE) as f:
            nrpn_map = json.load(f)
        print(f"Resumed: {len(nrpn_map)} parameters already mapped.")

    print(f"\nConnected to '{port_name}'")
    print("Make sure: Global → MIDI Param Send → NRPN\n")
    print("Move the control when prompted. As you move it, captured NRPNs print live.")
    print("Press Enter when done. Then confirm (y), redo (r), or skip (s).\n")

    captured: list[tuple[int, int, int, int]] = []
    lock = threading.Lock()
    # live_enabled gates whether background thread should print to terminal
    live_enabled = threading.Event()

    def on_nrpn_live(ch, msb, lsb, value):
        if live_enabled.is_set():
            with lock:
                captured.append((ch, msb, lsb, value))
            # Print on its own line, preceded by CR to not clobber the prompt line
            print(f"\r    → NRPN ({msb:3d}, {lsb:3d})  val={value:<5d}          ", flush=True)

    decoder = NRPNDecoder(on_nrpn_live)

    def listener(port):
        for msg in port:
            if msg.type in ("clock", "active_sensing"):
                continue
            decoder.feed(msg)

    total = sum(len(params) for _, params in PARAM_GROUPS)
    done = 0

    try:
        with mido.open_input(port_name) as port:
            t = threading.Thread(target=listener, args=(port,), daemon=True)
            t.start()

            for group_name, params in PARAM_GROUPS:
                print(f"\n{'━'*60}")
                print(f"  {group_name}")
                print(f"{'━'*60}")

                for key, label in params:
                    done += 1
                    if key in nrpn_map and resume:
                        e = nrpn_map[key]
                        print(f"  [{done:>2}/{total}] {key} — already mapped:"
                              f" NRPN ({e['msb']}, {e['lsb']})  range {e['min']}–{e['max']}, skipping")
                        continue

                    while True:  # redo loop
                        print(f"\n  [{done:>2}/{total}] {label}")
                        print(f"         Move the control — NRPNs will print live below.")
                        print(f"         Press Enter when done: ", end="", flush=True)

                        # Arm capture
                        with lock:
                            captured.clear()
                        live_enabled.set()

                        try:
                            input()  # blocks until Enter; listener prints NRPNs concurrently
                        except EOFError:
                            live_enabled.clear()
                            raise KeyboardInterrupt

                        live_enabled.clear()

                        with lock:
                            seen = list(captured)

                        if not seen:
                            print(f"         ↳ Nothing captured.")
                            ans = _ask("         Skip this parameter? [s=skip / r=redo]: ",
                                       valid=("s", "r"), default="s")
                            if ans == "r":
                                continue
                            else:
                                print(f"         ↳ Skipped '{key}'")
                                break

                        # Summarise what was captured
                        counts = Counter((ch, msb, lsb) for ch, msb, lsb, _ in seen)
                        (ch, msb, lsb), freq = counts.most_common(1)[0]
                        values = [val for c, m, l, val in seen if (c, m, l) == (ch, msb, lsb)]
                        min_val, max_val = min(values), max(values)

                        if len(counts) > 1:
                            others = ", ".join(
                                f"({m},{l})×{n}" for (c, m, l), n in counts.most_common()[1:]
                            )
                            print(f"         ↳ Multiple NRPNs received. Using most frequent: ({msb}, {lsb})×{freq}")
                            print(f"            Others seen: {others}")
                        else:
                            print(f"         ↳ NRPN ({msb}, {lsb})  range {min_val}–{max_val}  ({len(seen)} messages)")

                        ans = _ask("         Accept? [y=yes / r=redo / s=skip]: ",
                                   valid=("y", "r", "s"), default="y")
                        if ans == "r":
                            continue
                        elif ans == "s":
                            print(f"         ↳ Skipped.")
                            break
                        else:
                            nrpn_map[key] = {
                                "msb": msb,
                                "lsb": lsb,
                                "min": min_val,
                                "max": max_val,
                                "channel": ch,
                                "label": label,
                            }
                            print(f"         ✓ Saved: NRPN ({msb}, {lsb})  range {min_val}–{max_val}")
                            _save_map(nrpn_map)
                            break

    except KeyboardInterrupt:
        print("\n\nInterrupted — saving partial map.")

    _save_map(nrpn_map)
    _print_python_dict(nrpn_map)


def _ask(prompt: str, valid: tuple, default: str) -> str:
    """Prompt user for one of the valid single-character answers."""
    while True:
        try:
            ans = input(prompt).strip().lower()
        except EOFError:
            return default
        if ans == "":
            return default
        if ans in valid:
            return ans
        print(f"         Please enter one of: {'/'.join(valid)}")


def _capture(buf, lock, ch, msb, lsb, val):
    with lock:
        buf.append((ch, msb, lsb, val))


def _save_map(nrpn_map: dict):
    with open(MAP_FILE, "w") as f:
        json.dump(nrpn_map, f, indent=2)


def _print_python_dict(nrpn_map: dict):
    print("\n" + "═" * 60)
    print("# Confirmed NRPN_MAP — paste into take5_midi.py")
    print("# Format: 'key': (msb, lsb, min_val, max_val)")
    print("═" * 60)
    print("NRPN_MAP = {")
    for key, e in nrpn_map.items():
        print(f"    {key!r:30s}: ({e['msb']:3d}, {e['lsb']:3d}, {e['min']:5d}, {e['max']:5d}),")
    print("}")


# ── Fix mode ─────────────────────────────────────────────────────────────────

def cmd_fix(key: str):
    """Re-capture a single parameter by key name."""
    from collections import Counter

    label = None
    for _, params in PARAM_GROUPS:
        for k, lbl in params:
            if k == key:
                label = lbl
                break
        if label:
            break
    if label is None:
        label = key
        print(f"Note: '{key}' not in standard PARAM_GROUPS — proceeding anyway.")

    nrpn_map: dict[str, dict] = {}
    if MAP_FILE.exists():
        with open(MAP_FILE) as f:
            nrpn_map = json.load(f)

    if key in nrpn_map:
        e = nrpn_map[key]
        print(f"Current value for '{key}': NRPN ({e['msb']}, {e['lsb']})  range {e['min']}--{e['max']}")

    port_name = require_take5_input()
    captured: list = []
    lock = threading.Lock()
    live_enabled = threading.Event()

    def on_nrpn(ch, msb, lsb, value):
        if live_enabled.is_set():
            with lock:
                captured.append((ch, msb, lsb, value))
            print(f"\r    -> NRPN ({msb:3d}, {lsb:3d})  val={value:<5d}          ", flush=True)

    decoder = NRPNDecoder(on_nrpn)

    def listener(port):
        for msg in port:
            if msg.type in ("clock", "active_sensing"):
                continue
            decoder.feed(msg)

    with mido.open_input(port_name) as port:
        t = threading.Thread(target=listener, args=(port,), daemon=True)
        t.start()

        while True:
            print(f"\nFixing: {label}")
            print(f"Move the control -- NRPNs print live. Press Enter when done: ", end="", flush=True)

            with lock:
                captured.clear()
            live_enabled.set()
            try:
                input()
            except EOFError:
                break
            live_enabled.clear()

            with lock:
                seen = list(captured)

            if not seen:
                print("  Nothing captured.")
                ans = _ask("  [r=redo / q=quit]: ", valid=("r", "q"), default="q")
                if ans == "r":
                    continue
                break

            counts = Counter((ch, msb, lsb) for ch, msb, lsb, _ in seen)
            (ch, msb, lsb), freq = counts.most_common(1)[0]
            values = [val for c, m, l, val in seen if (c, m, l) == (ch, msb, lsb)]
            min_val, max_val = min(values), max(values)

            if len(counts) > 1:
                others = ", ".join(
                    f"({m},{l})x{n}" for (c, m, l), n in counts.most_common()[1:]
                )
                print(f"  Multiple NRPNs. Most frequent: ({msb}, {lsb})x{freq}  Others: {others}")
            else:
                print(f"  NRPN ({msb}, {lsb})  range {min_val}--{max_val}  ({len(seen)} messages)")

            ans = _ask("  [y=save / r=redo / q=quit without saving]: ",
                       valid=("y", "r", "q"), default="y")
            if ans == "r":
                continue
            elif ans == "q":
                print("  Aborted -- no changes saved.")
                break
            else:
                nrpn_map[key] = {
                    "msb": msb, "lsb": lsb,
                    "min": min_val, "max": max_val,
                    "channel": ch, "label": label,
                }
                _save_map(nrpn_map)
                print(f"  Saved '{key}': NRPN ({msb}, {lsb})  range {min_val}--{max_val}")
                break


# ── Dump mode ─────────────────────────────────────────────────────────────────

def cmd_dump():
    if not MAP_FILE.exists():
        print(f"No map file found at {MAP_FILE}")
        print("Run --map first to capture NRPN numbers from the hardware.")
        return
    with open(MAP_FILE) as f:
        nrpn_map = json.load(f)
    print(f"Loaded {len(nrpn_map)} parameters from {MAP_FILE}\n")
    _print_python_dict(nrpn_map)


# ── Main ──────────────────────────────────────────────────────────────────────

def main():
    p = argparse.ArgumentParser(description="Take 5 NRPN Map Builder")
    group = p.add_mutually_exclusive_group(required=True)
    group.add_argument("--monitor", action="store_true",
                       help="Monitor raw NRPN stream (move knobs to see numbers)")
    group.add_argument("--map", action="store_true",
                       help="Interactive guided mapping session")
    group.add_argument("--fix", metavar="KEY",
                       help="Re-capture one parameter by key, e.g. --fix osc1_sub_level")
    group.add_argument("--dump", action="store_true",
                       help="Print current nrpn_map.json as Python dict")
    p.add_argument("--resume", action="store_true",
                   help="With --map: skip already-captured parameters")
    args = p.parse_args()

    if args.monitor:
        cmd_monitor()
    elif args.map:
        cmd_map(resume=args.resume)
    elif args.fix:
        cmd_fix(args.fix)
    elif args.dump:
        cmd_dump()


if __name__ == "__main__":
    main()
