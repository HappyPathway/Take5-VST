"""
Take 5 USB MIDI Prototype
=========================
Use this before building the VST3 plugin to:
  1. Confirm the Take 5 appears as a USB MIDI device
  2. Send NRPNs and verify they affect the hardware
  3. Send a SysEx identity request and decode the response
  4. Dump a preset and inspect the raw bytes (map mod matrix / sequencer offsets)

Run:
  python proto/take5_midi.py --list
  python proto/take5_midi.py --connect
  python proto/take5_midi.py --dump-preset
  python proto/take5_midi.py --nrpn-test
"""

from __future__ import annotations

import argparse
import os
import queue
import threading
import time
import sys
import mido

# ──────────────────────────────────────────────────────────────────────────────
# Constants
# ──────────────────────────────────────────────────────────────────────────────

TAKE5_NAME_FRAGMENT = "Take5"           # USB device appears as "Take5" (no space)
DEFAULT_MIDI_CHANNEL = 0                # 0-indexed (channel 1)
SEQUENTIAL_MANUFACTURER_ID = 0x01      # Sequential LLC SysEx manufacturer ID

# SysEx commands (Sequential standard — confirm against actual device)
SYSEX_DUMP_REQUEST_PRESET  = 0x06      # Request current preset dump
SYSEX_DUMP_REQUEST_BANK    = 0x09      # Request current bank dump
SYSEX_IDENTITY_REQUEST     = [0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7]


# ──────────────────────────────────────────────────────────────────────────────
# Device discovery
# ──────────────────────────────────────────────────────────────────────────────

def list_devices():
    print("\nMIDI Outputs:")
    for name in mido.get_output_names():
        marker = " ◄ TAKE 5" if TAKE5_NAME_FRAGMENT.lower() in name.lower() else ""
        print(f"  {name}{marker}")

    print("\nMIDI Inputs:")
    for name in mido.get_input_names():
        marker = " ◄ TAKE 5" if TAKE5_NAME_FRAGMENT.lower() in name.lower() else ""
        print(f"  {name}{marker}")


def find_take5_output() -> str | None:
    for name in mido.get_output_names():
        if TAKE5_NAME_FRAGMENT.lower() in name.lower():
            return name
    return None


def find_take5_input() -> str | None:
    for name in mido.get_input_names():
        if TAKE5_NAME_FRAGMENT.lower() in name.lower():
            return name
    return None


# ──────────────────────────────────────────────────────────────────────────────
# NRPN helpers
# ──────────────────────────────────────────────────────────────────────────────

def make_nrpn(channel: int, param_msb: int, param_lsb: int, value: int) -> list[mido.Message]:
    """
    Build 4 CC messages for a 14-bit NRPN write.
    channel: 0-indexed
    value:   0–16383 (14-bit) or 0–127 for simple params
    """
    return [
        mido.Message("control_change", channel=channel, control=99, value=param_msb),
        mido.Message("control_change", channel=channel, control=98, value=param_lsb),
        mido.Message("control_change", channel=channel, control=6,  value=(value >> 7) & 0x7F),
        mido.Message("control_change", channel=channel, control=38, value=value & 0x7F),
    ]


def send_nrpn(port: mido.ports.BaseOutput, param_msb: int, param_lsb: int,
              value: int, channel: int = DEFAULT_MIDI_CHANNEL, delay_ms: float = 5.0):
    msgs = make_nrpn(channel, param_msb, param_lsb, value)
    for msg in msgs:
        port.send(msg)
        time.sleep(delay_ms / 1000.0)
    print(f"  NRPN [{param_msb:3d},{param_lsb:3d}] = {value}")


# ──────────────────────────────────────────────────────────────────────────────
# Known NRPN parameter numbers (CONFIRM against Sequential MIDI spec)
# Confirmed NRPN numbers captured directly from Take 5 hardware via nrpn_learn.py.
# Format: "name": (msb, lsb, min_val, max_val)
# ──────────────────────────────────────────────────────────────────────────────
NRPN_MAP = {
    # Oscillator 1
    "osc1_octave":       (0,   8,   0,    4),
    "osc1_pitch":        (0,   9,   0, 1400),
    "osc1_shape":        (0,  10,   0,  254),
    # Oscillator 2
    "osc2_octave":       (0,  13,   0,    4),
    "osc2_pitch":        (0,  14,   0, 1400),
    "osc2_shape":        (0,  15,   0,  254),
    "osc_sync":          (0,   6,   0,    1),
    # Mixer
    "osc1_level":        (0,  36,   0,  127),
    "osc1_sub_level":    (0,  38,   0,  127),
    "osc2_level":        (0,  37,   0,  127),   # same NRPN as osc_fm (shared knob)
    "osc_fm":            (0,  37,   0,  127),   # active when FM 1→2 button engaged
    "noise_level":       (0,  39,   0,  127),
    # Filter
    "cutoff":            (0,  29,   0, 1023),   # 14-bit via NRPN
    "resonance":         (0,  31,   0,  255),
    "drive":             (0,  32,   0,  127),
    "env1_to_filter":    (0,  46,   0,  254),   # bipolar; 127 = zero
    "filter_key_track":  (0,  33,   0,  127),
    # Envelope 1
    "env1_attack":       (0,  42,   0,  127),
    "env1_decay":        (0,  43,   0,  127),
    "env1_sustain":      (0,  44,   0,  127),
    "env1_release":      (0,  45,   0,  127),
    # Envelope 2
    "env2_attack":       (0,  49,   0,  127),
    "env2_decay":        (0,  50,   0,  127),
    "env2_sustain":      (0,  51,   0,  127),
    "env2_release":      (0,  52,   0,  127),
    "env2_amount":       (0,  53,   0,  127),
    # LFO 1
    "lfo1_rate":         (0,  61,   0,  255),
    "lfo1_amount":       (0,  62,   0,  254),
    "lfo1_shape":        (0,  63,   0,    4),
    # LFO 2
    "lfo2_rate":         (0,  68,   0,  255),
    "lfo2_amount":       (0,  69,   0,  254),
    "lfo2_shape":        (0,  70,   0,    4),
    # Effects
    "fx_time":           (0,  18,   0,  255),
    "fx_mix":            (0,  19,   0,  127),
    "reverb_mix":        (0,  24,   0,  127),
    "reverb_decay":      (0,  27,   0,  255),
    # Performance
    "overdrive":         (0,  35,   0,  127),
    "vintage":           (0,  34,   0,  127),
    "glide_rate":        (0,   2,   0,  127),
    # Mod matrix slot 1 (pattern: source=77+slot*32, dest=109+slot*32, amount=93+slot*32)
    "mod1_source":       (0,  77,   0,   19),
    "mod1_dest":         (0, 109,   0,   55),
    "mod1_amount":       (0,  93,   0,  254),   # bipolar; 127 = zero
}

# Mod matrix slots: these addresses are almost certainly wrong until confirmed.
# Sequential often uses param numbers 100+ for mod matrix.
# Slot n: source = 100 + n*3, amount = 101 + n*3, dest = 102 + n*3
def mod_slot_nrpn(slot: int) -> dict:
    """Return NRPN (msb, lsb) for a mod slot's source/amount/dest."""
    base = 100 + slot * 3
    return {
        "source": (0, base),
        "amount": (0, base + 1),
        "dest":   (0, base + 2),
    }


# ──────────────────────────────────────────────────────────────────────────────
# SysEx helpers
# ──────────────────────────────────────────────────────────────────────────────

def send_identity_request(port: mido.ports.BaseOutput):
    """Send Universal SysEx Identity Request. Take 5 should respond with model info."""
    msg = mido.Message("sysex", data=[0x7E, 0x7F, 0x06, 0x01])
    port.send(msg)
    print("  Sent Identity Request (F0 7E 7F 06 01 F7)")


def request_preset_dump(port: mido.ports.BaseOutput, channel: int = DEFAULT_MIDI_CHANNEL):
    """Ask Take 5 to dump the current preset as SysEx."""
    # Sequential dump request format (verify against spec):
    # F0 01 [device_id] 06 F7  →  request current program
    msg = mido.Message("sysex", data=[SEQUENTIAL_MANUFACTURER_ID, channel, 0x06])
    port.send(msg)
    print("  Sent preset dump request")


def decode_sysex(data: list[int]) -> dict:
    """
    Attempt to decode a Take 5 SysEx preset dump.
    Returns a dict of field offsets. Actual offsets need confirmation.
    """
    result = {"raw_length": len(data), "raw_hex": data[:32]}

    if len(data) < 4:
        result["error"] = "Too short"
        return result

    if data[0] == SEQUENTIAL_MANUFACTURER_ID:
        result["manufacturer"] = "Sequential LLC"
        result["device_id"] = data[1]
        result["command"] = hex(data[2])

    # Attempt to locate mod matrix region heuristically:
    # On most Sequential synths, mod matrix starts after main params.
    # We look for repeated patterns of (source, amount, dest) triplets.
    result["note"] = (
        "Offset map not yet confirmed. Capture a dump and use "
        "decode_sysex() to inspect raw bytes."
    )
    return result


# ──────────────────────────────────────────────────────────────────────────────
# NRPN stress test: sweep a parameter to confirm it responds
# ──────────────────────────────────────────────────────────────────────────────

def nrpn_test(port: mido.ports.BaseOutput):
    """
    Slowly sweep filter cutoff via NRPN to confirm the Take 5 responds.
    Watch the hardware display while this runs.
    """
    msb, lsb, min_v, max_v = NRPN_MAP["cutoff"]
    print(f"\nSweeping filter cutoff (NRPN 0,{lsb}) 0→1023→0 ...")
    print("Watch the Take 5 CUTOFF knob position on screen.\n")

    for v in range(0, 1024, 32):
        send_nrpn(port, msb, lsb, v)
        time.sleep(0.05)
    for v in range(1023, -1, -32):
        send_nrpn(port, msb, lsb, v)
        time.sleep(0.05)

    print("\nSweep complete. If the filter moved, NRPNs are working.")
    print("If nothing happened, the NRPN numbers need adjustment.")


# ──────────────────────────────────────────────────────────────────────────────
# Mod matrix test: write one slot
# ──────────────────────────────────────────────────────────────────────────────

def mod_matrix_test(port: mido.ports.BaseOutput):
    """
    Write mod slot 0: Mod Wheel (source=9) → Cutoff (dest=15), amount=+64
    Then clear it.
    """
    print("\nWriting mod slot 0: ModWheel → Cutoff, amount=64 ...")
    slot = mod_slot_nrpn(0)

    send_nrpn(port, *slot["source"], value=9)    # Mod Wheel
    send_nrpn(port, *slot["dest"],   value=15)   # Cutoff
    send_nrpn(port, *slot["amount"], value=191)  # +64 in bipolar (127+64)

    print("Check mod matrix slot 1 on the Take 5 display.")
    time.sleep(3)

    print("\nClearing slot 0 ...")
    send_nrpn(port, *slot["source"], value=0)    # No Source
    send_nrpn(port, *slot["dest"],   value=0)    # No Dest
    send_nrpn(port, *slot["amount"], value=127)  # 0 amount (center)


# ──────────────────────────────────────────────────────────────────────────────
# SysEx capture: callback-based, saves raw bytes to disk
# ──────────────────────────────────────────────────────────────────────────────

def capture_sysex(
    input_name: str,
    timeout_s: float = 30.0,
    out_dir: str = "proto/sysex_dumps",
    trigger_fn=None,
) -> list[list[int]]:
    """
    Open the MIDI input port FIRST, then optionally call trigger_fn() to send
    the dump request. Uses a callback + queue so no messages are missed.
    Saves every received SysEx blob as a .bin file for offline analysis.
    Returns list of captured SysEx payloads (without F0/F7 framing).
    """
    os.makedirs(out_dir, exist_ok=True)
    captured: list[list[int]] = []
    q: queue.Queue = queue.Queue()

    def _callback(msg):
        # mido calls this from the port's background thread
        if msg.type == "sysex":
            q.put(list(msg.data))
        else:
            # Print non-SysEx to show the port is alive
            print(f"  [non-sysex] {msg}", flush=True)

    print(f"\nOpening MIDI input '{input_name}' ...")
    with mido.open_input(input_name, callback=_callback):
        # Port is open and callback is armed — NOW send the trigger
        if trigger_fn is not None:
            trigger_fn()
        else:
            print("Waiting for SysEx (trigger manually on hardware) ...")
            print("  On Take 5: press GLOBAL → scroll to 'Dump Preset' → press WRITE\n")

        deadline = time.time() + timeout_s
        print(f"Listening for up to {timeout_s}s ...\n")

        while time.time() < deadline:
            try:
                data = q.get(timeout=0.1)
            except queue.Empty:
                continue

            idx = len(captured)
            captured.append(data)

            # Save raw bytes (mido strips F0/F7, add them back)
            raw = bytes([0xF0] + data + [0xF7])
            fname = os.path.join(out_dir, f"dump_{idx:02d}.bin")
            with open(fname, "wb") as f:
                f.write(raw)

            print(f"  ✓ SysEx #{idx}: {len(data)+2} bytes (saved to {fname})")
            print(f"    Header bytes: {[hex(b) for b in data[:16]]}")
            decoded = decode_sysex(data)
            for k, v in decoded.items():
                print(f"    {k}: {v}")
            print()

            # After receiving at least one dump, extend deadline a bit in case
            # more chunks follow (bank dumps arrive as multiple messages)
            deadline = max(deadline, time.time() + 3.0)

    if not captured:
        print("  ✗ No SysEx received.")
        print("  Checklist:")
        print("    1. Take 5 Global > MIDI Sysex On  = On")
        print("    2. Take 5 Global > MIDI Sysex Cable = USB")
        print("    3. Take 5 Global > MIDI Out Select = USB (or All)")
        print("    4. MIDI channel in Global menu matches --channel arg")
        print("    5. No other app (DAW, etc.) has exclusive hold on the port")
    else:
        print(f"  Captured {len(captured)} SysEx message(s). Files in {out_dir}/")

    return captured


# ──────────────────────────────────────────────────────────────────────────────
# Main
# ──────────────────────────────────────────────────────────────────────────────

# ──────────────────────────────────────────────────────────────────────────────
# Raw MIDI monitor: print every message to confirm port is alive
# ──────────────────────────────────────────────────────────────────────────────

def monitor_all(input_name: str, timeout_s: float = 30.0):
    """
    Print every MIDI message received (including SysEx) for `timeout_s` seconds.
    Use this to confirm the port is accessible and the Take 5 is sending.
    Play a key on the Take 5 keyboard — you should see note_on messages.
    Then do Global → Dump Preset → Write and look for sysex messages.
    """
    count = 0
    sysex_count = 0
    q: queue.Queue = queue.Queue()

    SUPPRESS = {"clock", "active_sensing"}   # suppress these noisy message types

    def _cb(msg):
        q.put(msg)

    print(f"\nMonitoring ALL MIDI from '{input_name}' for {timeout_s}s ...")
    print("Play a note on the Take 5 keyboard to confirm port is alive.")
    print("Then: GLOBAL → Dump Preset → WRITE\n")
    print("(clock and active_sensing messages are suppressed)\n")

    os.makedirs("proto/sysex_dumps", exist_ok=True)
    clock_count = 0

    with mido.open_input(input_name, callback=_cb):
        deadline = time.time() + timeout_s
        while time.time() < deadline:
            try:
                msg = q.get(timeout=0.1)
            except queue.Empty:
                continue

            count += 1

            if msg.type in SUPPRESS:
                if msg.type == "clock":
                    clock_count += 1
                    if clock_count % 96 == 0:   # print once per beat (24 ppqn × 4)
                        print(f"  [clock] {clock_count} ticks received (port alive)", flush=True)
                continue

            ts = time.time()

            if msg.type == "sysex":
                sysex_count += 1
                data = list(msg.data)
                raw = bytes([0xF0] + data + [0xF7])
                fname = f"proto/sysex_dumps/monitor_{sysex_count:02d}.bin"
                with open(fname, "wb") as f:
                    f.write(raw)
                print(f"  [{ts:.3f}] SYSEX  {len(raw)} bytes → {fname}")
                print(f"           header: {[hex(b) for b in data[:16]]}")
                # Extend timeout so we catch multi-packet bank dumps
                deadline = max(deadline, time.time() + 3.0)
            else:
                print(f"  [{ts:.3f}] {msg.type:<16} {msg}", flush=True)

    print(f"\nDone. {count} messages total, {sysex_count} SysEx blobs.")
    if count == 0:
        print("\n  ✗ ZERO messages received. Port is likely held by another app.")
        print("  → Close Ableton (or disable Take5 in Ableton MIDI prefs) and retry.")
        print("  → macOS: System Settings > Privacy > MIDI — ensure terminal is allowed.")
    elif sysex_count == 0:
        print("\n  ✗ Notes received but no SysEx. Hardware settings to check:")
        print("    Take 5 GLOBAL menu:")
        print("      #21  MIDI Sysex On    → On")
        print("      #22  MIDI Sysex Cable → USB")
        print("      #23  MIDI Out Select  → USB  (or All)")


def main():
    parser = argparse.ArgumentParser(description="Take 5 USB MIDI Prototype")
    parser.add_argument("--list",        action="store_true", help="List MIDI devices")
    parser.add_argument("--monitor",     action="store_true",
                        help="Print ALL incoming MIDI (notes, CC, SysEx) — use this first to diagnose")
    parser.add_argument("--connect",     action="store_true", help="Send identity request, listen for response")
    parser.add_argument("--nrpn-test",   action="store_true", help="Sweep filter cutoff via NRPN")
    parser.add_argument("--mod-test",    action="store_true", help="Write/clear one mod matrix slot")
    parser.add_argument("--dump-preset", action="store_true",
                        help="Listen for SysEx only; trigger on hardware (Global → Dump Preset → Write)")
    parser.add_argument("--timeout",     type=float, default=30.0, help="Listen timeout in seconds (default 30)")
    parser.add_argument("--channel",     type=int,   default=1,    help="MIDI channel 1-16 (default 1)")
    args = parser.parse_args()

    active = [args.monitor, args.connect, args.nrpn_test, args.mod_test, args.dump_preset]
    if args.list or not any(active):
        list_devices()
        if not any(active):
            return

    channel = args.channel - 1  # convert to 0-indexed

    in_name = find_take5_input()
    out_name = find_take5_output()

    if in_name is None or out_name is None:
        print(f"\nERROR: Take 5 not found. Connect via USB and power on.")
        sys.exit(1)

    print(f"\nOutput : {out_name}")
    print(f"Input  : {in_name}")

    # --monitor: input only, no output port needed (avoids any exclusive-access issues)
    if args.monitor:
        monitor_all(in_name, timeout_s=args.timeout)
        return

    with mido.open_output(out_name) as out_port:
        if args.connect:
            capture_sysex(
                in_name,
                timeout_s=5.0,
                trigger_fn=lambda: send_identity_request(out_port),
            )

        if args.nrpn_test:
            nrpn_test(out_port)

        if args.mod_test:
            mod_matrix_test(out_port)

        if args.dump_preset:
            # Listen passively — trigger from hardware.
            # Output port is still open here but not used.
            capture_sysex(in_name, timeout_s=args.timeout)


if __name__ == "__main__":
    main()
