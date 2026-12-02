#pragma once

// Parameter IDs. Knob-style parameters run 0..10 (like the front panel of a real amp).
namespace ParamID
{
    // amplifier
    inline constexpr const char* modern     = "modern";      // false = VINTAGE, true = MODERN
    inline constexpr const char* gain       = "gain";
    inline constexpr const char* master     = "master";
    inline constexpr const char* bass       = "bass";
    inline constexpr const char* middle     = "middle";
    inline constexpr const char* treble     = "treble";
    inline constexpr const char* presence   = "presence";
    inline constexpr const char* depth      = "depth";
    inline constexpr const char* tight      = "tight";
    inline constexpr const char* voice      = "voice";
    // input boost
    inline constexpr const char* boostOn    = "boostOn";
    inline constexpr const char* boostDrive = "boostDrive";
    inline constexpr const char* boostTone  = "boostTone";
    inline constexpr const char* boostLevel = "boostLevel";
    // gate
    inline constexpr const char* gateOn      = "gateOn";
    inline constexpr const char* gateThresh  = "gateThresh";   // dB
    inline constexpr const char* gateRelease = "gateRelease";  // ms
    // cabinet
    inline constexpr const char* cabOn      = "cabOn";
    inline constexpr const char* cabSize    = "cabSize";       // 1x12 / 2x12 / 4x12
    inline constexpr const char* cabSpeaker = "cabSpeaker";    // Vintage / Modern
    inline constexpr const char* cabSource  = "cabSource";     // Built-in / User IR
    // graphic EQ
    inline constexpr const char* eqOn       = "eqOn";
    inline constexpr const char* eq1        = "eq1";           // 90 Hz
    inline constexpr const char* eq2        = "eq2";           // 250 Hz
    inline constexpr const char* eq3        = "eq3";           // 800 Hz
    inline constexpr const char* eq4        = "eq4";           // 2.5 kHz
    inline constexpr const char* eq5        = "eq5";           // 6 kHz
    // I/O
    inline constexpr const char* inputTrim   = "inputTrim";    // dB
    inline constexpr const char* outputLevel = "outputLevel";  // dB
}

// Default MIDI CC assignments (any channel). Values 0..127 span the full parameter range.
// Switches: >= 64 means on / MODERN. Program Change selects factory presets.
struct CcMapping { int cc; const char* id; };
inline constexpr CcMapping kCcMap[] = {
    { 14, ParamID::gain },       { 15, ParamID::master },    { 16, ParamID::bass },       { 17, ParamID::middle },
    { 18, ParamID::treble },     { 19, ParamID::presence },  { 20, ParamID::depth },      { 21, ParamID::tight },
    { 22, ParamID::voice },      { 23, ParamID::boostDrive },{ 24, ParamID::boostTone },  { 25, ParamID::boostLevel },
    { 26, ParamID::gateThresh }, { 27, ParamID::gateRelease },
    { 28, ParamID::eq1 },        { 29, ParamID::eq2 },       { 30, ParamID::eq3 },        { 31, ParamID::eq4 },  { 32, ParamID::eq5 },
    { 33, ParamID::inputTrim },  { 34, ParamID::outputLevel },
    { 35, ParamID::modern },     { 36, ParamID::boostOn },   { 37, ParamID::gateOn },     { 38, ParamID::cabOn },{ 39, ParamID::eqOn },
    { 40, ParamID::cabSize },    { 41, ParamID::cabSpeaker }
};
