"""
Take 5 SysEx Program Dump — Byte Map
=====================================
Derived from analysis of dump_20260510_145444.syx ("Tom-a-phone")
Date: 2026-05-10

RAW FORMAT
----------
[0]        F0          SysEx start
[1]        01          Sequential manufacturer ID
[2]        35          Device ID: 0x35 = Take 5  (Rev2 = 0x2F)
[3]        02          Command: program dump
[4..1095]  <packed>    7-bit packed payload (1092 bytes packed → 955 bytes unpacked)
[1096]     F7          SysEx end

7-BIT PACKING (Sequential standard)
--------------------------------------
Every 8 bytes in the packed stream = 7 unpacked parameter bytes:
  packed[i+0] = MSB container: bit N = MSB of packed[i+N+1], for N in 0..6
  packed[i+1..i+7] = 7 data bytes (each max 7 bits in stream; MSB stored above)

UNPACKED PARAMETER MAP (955 bytes total)
-----------------------------------------
Offsets are into the UNPACKED byte array.

[0..195]    Synth parameters
              Exact sub-offsets TBD; contains:
              - OSC 1 & 2 (octave, shape, pitch, sync, FM, sub-osc)
              - Mixer levels
              - Filter (cutoff, resonance, drive, env amount, key track)
              - Envelope 1 & 2 (A/D/S/R, amount, velocity, routing)
              - LFO 1 & 2 (rate, shape, depth, dest, sync)
              - Mod matrix (up to 16 slots: source, dest, amount)
              - Global: unison, voice count, glide, key mode

[196..215]  Preset name (20 characters)
              Stored as 7-bit ASCII within the packed stream.
              CAUTION: character 'p' (0x70) in "Tom-a-phone" falls on a packed
              group MSB-byte boundary — after unpacking the name has distortion.
              Read the name from the RAW packed stream directly (not unpacked):
                raw_file[229..248]  (file offsets, including the F0 header)
              Better: read from unpacked offset 196, take every 2nd byte
              (parameters appear to be 16-bit values: [char_byte, 0x00_high]).

[216..278]  Synth parameters continued + padding
              Includes: arpeggiator, sequencer clock, key split, etc.
              Zero region at [280..314] (35 bytes) = unused slots / padding.

[315..954]  Step sequencer data  (640 bytes = 64 steps × 10 bytes/step)
              Layout per step (10 bytes):
                bytes 0..4  = MIDI note numbers, voice 1..5  (0x3C=C3 default)
                bytes 5..9  = velocity values,   voice 1..5  (0x64=100 default)
              OR interleaved (needs hardware verification):
                bytes 0,1 = (note1, vel1), 2,3 = (note2, vel2), etc.
              NOTE: After unpacking, high bits may be set on some bytes. Mask
              with 0x7F to recover 7-bit MIDI values.

              Default/unused step: note=0x3C (60=C3), vel=0x64 (100)

KNOWN DEVICE IDs (Sequential, from empirical capture)
-------------------------------------------------------
  0x2F = Prophet Rev2
  0x35 = Take 5     ← confirmed this session

NAME EXTRACTION (recommended approach)
----------------------------------------
Read the name from the raw packed stream at file offsets 229..248:
  raw_bytes = file[229:249]
  name = ''.join(chr(raw_bytes[i]) for i in range(0, 20, 2) if 0x20 <= raw_bytes[i] <= 0x7e)
  # Every other byte is 0x00 (high byte of 16-bit param storage)
  # EXCEPT when a char byte (0x70='p') falls on a group-boundary — handle separately.

OPEN QUESTIONS (need Take 5 MIDI Implementation doc)
------------------------------------------------------
  - Exact sub-offsets for each synth parameter within [0..215]
  - Mod matrix layout (source, dest, amount encoding)
  - Whether sequencer is note-block/velocity-block or interleaved
  - Meaning of offset [3] in header (could be program number, not just "02")
  - Device ID range across Take 5 units (is 0x35 the default for all?)
"""
