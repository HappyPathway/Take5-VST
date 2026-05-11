#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <cstdint>
#include <string_view>

// ─────────────────────────────────────────────────────────────────────────────
// Parameter IDs  (match APVTS param IDs exactly)
// ─────────────────────────────────────────────────────────────────────────────
namespace ParamID {
    // Oscillators
    constexpr auto OSC1_OCTAVE       = "osc1_octave";
    constexpr auto OSC1_PITCH        = "osc1_pitch";
    constexpr auto OSC1_SHAPE        = "osc1_shape";
    constexpr auto OSC2_OCTAVE       = "osc2_octave";
    constexpr auto OSC2_PITCH        = "osc2_pitch";
    constexpr auto OSC2_SHAPE        = "osc2_shape";
    constexpr auto OSC_SYNC          = "osc_sync";
    // Mixer
    constexpr auto OSC1_LEVEL        = "osc1_level";
    constexpr auto OSC1_SUB_LEVEL    = "osc1_sub_level";
    constexpr auto OSC2_LEVEL        = "osc2_level";
    constexpr auto OSC_FM            = "osc_fm";
    constexpr auto NOISE_LEVEL       = "noise_level";
    // Filter
    constexpr auto CUTOFF            = "cutoff";
    constexpr auto RESONANCE         = "resonance";
    constexpr auto DRIVE             = "drive";
    constexpr auto ENV1_TO_FILTER    = "env1_to_filter";
    constexpr auto FILTER_KEY_TRACK  = "filter_key_track";
    // Envelope 1
    constexpr auto ENV1_ATTACK       = "env1_attack";
    constexpr auto ENV1_DECAY        = "env1_decay";
    constexpr auto ENV1_SUSTAIN      = "env1_sustain";
    constexpr auto ENV1_RELEASE      = "env1_release";
    // Envelope 2
    constexpr auto ENV2_ATTACK       = "env2_attack";
    constexpr auto ENV2_DECAY        = "env2_decay";
    constexpr auto ENV2_SUSTAIN      = "env2_sustain";
    constexpr auto ENV2_RELEASE      = "env2_release";
    constexpr auto ENV2_AMOUNT       = "env2_amount";
    // LFO 1
    constexpr auto LFO1_RATE         = "lfo1_rate";
    constexpr auto LFO1_AMOUNT       = "lfo1_amount";
    constexpr auto LFO1_SHAPE        = "lfo1_shape";
    // LFO 2
    constexpr auto LFO2_RATE         = "lfo2_rate";
    constexpr auto LFO2_AMOUNT       = "lfo2_amount";
    constexpr auto LFO2_SHAPE        = "lfo2_shape";
    // Effects
    constexpr auto FX_TIME           = "fx_time";
    constexpr auto FX_MIX            = "fx_mix";
    constexpr auto REVERB_MIX        = "reverb_mix";
    constexpr auto REVERB_DECAY      = "reverb_decay";
    // Performance
    constexpr auto OVERDRIVE         = "overdrive";
    constexpr auto VINTAGE           = "vintage";
    constexpr auto GLIDE_RATE        = "glide_rate";
    // Mod matrix slots 1–16 use generated IDs: "mod1_source", "mod1_dest", "mod1_amount", etc.
} // namespace ParamID

// ─────────────────────────────────────────────────────────────────────────────
// NRPN descriptor  (hardware MIDI numbers, confirmed from hardware)
// ─────────────────────────────────────────────────────────────────────────────
struct NrpnDesc {
    const char* paramId;
    uint8_t     msb;
    uint8_t     lsb;
    int         minVal;
    int         maxVal;
};

// Confirmed NRPN numbers captured directly from Take 5 hardware (May 2026).
// osc_fm shares NRPN (0,37) with osc2_level — the FM 1→2 button gates which
// parameter the knob controls; only one is active at a time.
static constexpr std::array<NrpnDesc, 43> kNrpnTable = {{
    // Oscillators
    { ParamID::OSC1_OCTAVE,      0,   8,    0,    4 },
    { ParamID::OSC1_PITCH,       0,   9,    0, 1400 },
    { ParamID::OSC1_SHAPE,       0,  10,    0,  254 },
    { ParamID::OSC2_OCTAVE,      0,  13,    0,    4 },
    { ParamID::OSC2_PITCH,       0,  14,    0, 1400 },
    { ParamID::OSC2_SHAPE,       0,  15,    0,  254 },
    { ParamID::OSC_SYNC,         0,   6,    0,    1 },
    // Mixer
    { ParamID::OSC1_LEVEL,       0,  36,    0,  127 },
    { ParamID::OSC1_SUB_LEVEL,   0,  38,    0,  127 },
    { ParamID::OSC2_LEVEL,       0,  37,    0,  127 },
    { ParamID::OSC_FM,           0,  37,    0,  127 },
    { ParamID::NOISE_LEVEL,      0,  39,    0,  127 },
    // Filter
    { ParamID::CUTOFF,           0,  29,    0, 1023 },
    { ParamID::RESONANCE,        0,  31,    0,  255 },
    { ParamID::DRIVE,            0,  32,    0,  127 },
    { ParamID::ENV1_TO_FILTER,   0,  46,    0,  254 },
    { ParamID::FILTER_KEY_TRACK, 0,  33,    0,  127 },
    // Envelope 1
    { ParamID::ENV1_ATTACK,      0,  42,    0,  127 },
    { ParamID::ENV1_DECAY,       0,  43,    0,  127 },
    { ParamID::ENV1_SUSTAIN,     0,  44,    0,  127 },
    { ParamID::ENV1_RELEASE,     0,  45,    0,  127 },
    // Envelope 2
    { ParamID::ENV2_ATTACK,      0,  49,    0,  127 },
    { ParamID::ENV2_DECAY,       0,  50,    0,  127 },
    { ParamID::ENV2_SUSTAIN,     0,  51,    0,  127 },
    { ParamID::ENV2_RELEASE,     0,  52,    0,  127 },
    { ParamID::ENV2_AMOUNT,      0,  53,    0,  127 },
    // LFO 1
    { ParamID::LFO1_RATE,        0,  61,    0,  255 },
    { ParamID::LFO1_AMOUNT,      0,  62,    0,  254 },
    { ParamID::LFO1_SHAPE,       0,  63,    0,    4 },
    // LFO 2
    { ParamID::LFO2_RATE,        0,  68,    0,  255 },
    { ParamID::LFO2_AMOUNT,      0,  69,    0,  254 },
    { ParamID::LFO2_SHAPE,       0,  70,    0,    4 },
    // Effects
    { ParamID::FX_TIME,          0,  18,    0,  255 },
    { ParamID::FX_MIX,           0,  19,    0,  127 },
    { ParamID::REVERB_MIX,       0,  24,    0,  127 },
    { ParamID::REVERB_DECAY,     0,  27,    0,  255 },
    // Performance
    { ParamID::OVERDRIVE,        0,  35,    0,  127 },
    { ParamID::VINTAGE,          0,  34,    0,  127 },
    { ParamID::GLIDE_RATE,       0,   2,    0,  127 },
    // Mod matrix slot 1 (slots 2–16 extrapolated; confirm remaining slots)
    { "mod1_source",             0,  77,    0,   19 },
    { "mod1_dest",               0, 109,    0,   55 },
    { "mod1_amount",             0,  93,    0,  254 },
    // sentinel
    { nullptr,                   0,   0,    0,    0 },
}};

// Look up NRPN descriptor by JUCE parameter ID string.
// Returns nullptr if not found.
inline const NrpnDesc* nrpnForParam(const char* paramId)
{
    for (const auto& d : kNrpnTable) {
        if (d.paramId == nullptr) break;
        if (std::string_view(d.paramId) == paramId)
            return &d;
    }
    return nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// Mod matrix NRPN addresses
// Pattern observed from hardware capture of slot 1:
//   source = (0, 77),  amount = (0, 93),  dest = (0, 109)
// Stride between slots is 1 in lsb (unconfirmed beyond slot 1 — capture more).
// ─────────────────────────────────────────────────────────────────────────────
struct ModSlotNrpn { uint8_t msb; uint8_t lsb; };

inline ModSlotNrpn modSourceNrpn(int slot)  { return {0, static_cast<uint8_t>(77  + slot)}; }
inline ModSlotNrpn modAmountNrpn(int slot)  { return {0, static_cast<uint8_t>(93  + slot)}; }
inline ModSlotNrpn modDestNrpn  (int slot)  { return {0, static_cast<uint8_t>(109 + slot)}; }

// ─────────────────────────────────────────────────────────────────────────────
// APVTS parameter layout builder
// ─────────────────────────────────────────────────────────────────────────────
inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Helper: add a float param normalised over [minVal, maxVal]
    auto addInt = [&](const char* id, const char* name, int minVal, int maxVal, int defaultVal) {
        params.push_back(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID { id, 1 }, name, minVal, maxVal, defaultVal));
    };

    // Oscillators
    addInt(ParamID::OSC1_OCTAVE,       "OSC1 Octave",         0,    4,   2);
    addInt(ParamID::OSC1_PITCH,        "OSC1 Pitch",          0, 1400, 700);
    addInt(ParamID::OSC1_SHAPE,        "OSC1 Shape",          0,  254,   0);
    addInt(ParamID::OSC2_OCTAVE,       "OSC2 Octave",         0,    4,   2);
    addInt(ParamID::OSC2_PITCH,        "OSC2 Pitch",          0, 1400, 700);
    addInt(ParamID::OSC2_SHAPE,        "OSC2 Shape",          0,  254,   0);
    addInt(ParamID::OSC_SYNC,          "OSC Sync",            0,    1,   0);
    // Mixer
    addInt(ParamID::OSC1_LEVEL,        "OSC1 Level",          0,  127, 127);
    addInt(ParamID::OSC1_SUB_LEVEL,    "OSC1 Sub Level",      0,  127,   0);
    addInt(ParamID::OSC2_LEVEL,        "OSC2 Level",          0,  127,   0);
    addInt(ParamID::OSC_FM,            "OSC FM",              0,  127,   0);
    addInt(ParamID::NOISE_LEVEL,       "Noise Level",         0,  127,   0);
    // Filter
    addInt(ParamID::CUTOFF,            "Cutoff",              0, 1023, 1023);
    addInt(ParamID::RESONANCE,         "Resonance",           0,  255,   0);
    addInt(ParamID::DRIVE,             "Drive",               0,  127,   0);
    addInt(ParamID::ENV1_TO_FILTER,    "Env1→Filter",         0,  254, 127);
    addInt(ParamID::FILTER_KEY_TRACK,  "Filter Key Track",    0,  127,   0);
    // Envelope 1
    addInt(ParamID::ENV1_ATTACK,       "Env1 Attack",         0,  127,   0);
    addInt(ParamID::ENV1_DECAY,        "Env1 Decay",          0,  127,  64);
    addInt(ParamID::ENV1_SUSTAIN,      "Env1 Sustain",        0,  127,  64);
    addInt(ParamID::ENV1_RELEASE,      "Env1 Release",        0,  127,  32);
    // Envelope 2
    addInt(ParamID::ENV2_ATTACK,       "Env2 Attack",         0,  127,   0);
    addInt(ParamID::ENV2_DECAY,        "Env2 Decay",          0,  127,  64);
    addInt(ParamID::ENV2_SUSTAIN,      "Env2 Sustain",        0,  127,  64);
    addInt(ParamID::ENV2_RELEASE,      "Env2 Release",        0,  127,  32);
    addInt(ParamID::ENV2_AMOUNT,       "Env2 Amount",         0,  127,   0);
    // LFO 1
    addInt(ParamID::LFO1_RATE,         "LFO1 Rate",           0,  255,  64);
    addInt(ParamID::LFO1_AMOUNT,       "LFO1 Amount",         0,  254,   0);
    addInt(ParamID::LFO1_SHAPE,        "LFO1 Shape",          0,    4,   0);
    // LFO 2
    addInt(ParamID::LFO2_RATE,         "LFO2 Rate",           0,  255,  64);
    addInt(ParamID::LFO2_AMOUNT,       "LFO2 Amount",         0,  254,   0);
    addInt(ParamID::LFO2_SHAPE,        "LFO2 Shape",          0,    4,   0);
    // Effects
    addInt(ParamID::FX_TIME,           "FX Time",             0,  255,  64);
    addInt(ParamID::FX_MIX,            "FX Mix",              0,  127,   0);
    addInt(ParamID::REVERB_MIX,        "Reverb Mix",          0,  127,   0);
    addInt(ParamID::REVERB_DECAY,      "Reverb Decay",        0,  255,  64);
    // Performance
    addInt(ParamID::OVERDRIVE,         "Overdrive",           0,  127,   0);
    addInt(ParamID::VINTAGE,           "Vintage",             0,  127,   0);
    addInt(ParamID::GLIDE_RATE,        "Glide Rate",          0,  127,   0);

    // Mod matrix slots 1–16
    for (int slot = 1; slot <= 16; ++slot) {
        auto s = juce::String(slot);
        params.push_back(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID { "mod" + s + "_source", 1 },
            "Mod" + s + " Source",  0, 19, 0));
        params.push_back(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID { "mod" + s + "_dest", 1 },
            "Mod" + s + " Dest",    0, 55, 0));
        params.push_back(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID { "mod" + s + "_amount", 1 },
            "Mod" + s + " Amount",  0, 254, 127));
    }

    return { params.begin(), params.end() };
}
