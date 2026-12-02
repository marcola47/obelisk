#pragma once
#include "Parameters.h"
#include <utility>
#include <vector>

// Values are in parameter units: knobs 0..10, dB, ms, switches 0/1, choices by index.
// cabSize: 0 = 1x12, 1 = 2x12, 2 = 4x12     cabSpeaker: 0 = Vintage, 1 = Modern
// Parameters not listed fall back to their defaults (input trim, output level and cab source are never touched).
struct FactoryPreset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<FactoryPreset>& factoryPresets()
{
    using namespace ParamID;
    static const std::vector<FactoryPreset> presets = {
        { "01 Vintage Model T", {
            { modern, 0.0f }, { gain, 5.5f }, { master, 6.5f }, { bass, 6.5f }, { middle, 4.0f }, { treble, 5.0f },
            { presence, 4.0f }, { depth, 6.5f }, { tight, 2.0f }, { voice, 4.0f },
            { boostOn, 0.0f }, { gateOn, 0.0f }, { cabSize, 2.0f }, { cabSpeaker, 0.0f } } },

        { "02 Sludge Metal", {
            { modern, 0.0f }, { gain, 7.5f }, { master, 6.0f }, { bass, 7.0f }, { middle, 4.5f }, { treble, 4.5f },
            { presence, 3.5f }, { depth, 7.0f }, { tight, 3.5f }, { voice, 5.0f },
            { boostOn, 1.0f }, { boostDrive, 2.5f }, { boostTone, 4.0f }, { boostLevel, 5.5f },
            { gateOn, 1.0f }, { gateThresh, -58.0f }, { gateRelease, 150.0f },
            { eq2, 1.5f }, { eq4, -1.0f }, { cabSize, 2.0f }, { cabSpeaker, 0.0f } } },

        { "03 Doom Metal", {
            { modern, 0.0f }, { gain, 6.5f }, { master, 8.0f }, { bass, 8.0f }, { middle, 3.5f }, { treble, 4.0f },
            { presence, 3.0f }, { depth, 8.5f }, { tight, 1.5f }, { voice, 3.0f },
            { boostOn, 0.0f }, { gateOn, 0.0f }, { eq1, 2.0f }, { eq4, -1.5f }, { cabSize, 2.0f }, { cabSpeaker, 0.0f } } },

        { "04 Modern Post-Metal", {
            { modern, 1.0f }, { gain, 5.0f }, { master, 6.0f }, { bass, 6.5f }, { middle, 5.5f }, { treble, 5.5f },
            { presence, 5.0f }, { depth, 6.5f }, { tight, 3.5f }, { voice, 3.5f },
            { boostOn, 1.0f }, { boostDrive, 1.5f }, { boostTone, 5.0f }, { boostLevel, 5.0f },
            { gateOn, 1.0f }, { gateThresh, -60.0f }, { gateRelease, 200.0f },
            { eq4, 1.5f }, { cabSize, 2.0f }, { cabSpeaker, 1.0f } } },

        { "05 Modern Hardcore", {
            { modern, 1.0f }, { gain, 6.5f }, { master, 5.5f }, { bass, 5.0f }, { middle, 6.5f }, { treble, 6.0f },
            { presence, 6.0f }, { depth, 4.0f }, { tight, 8.0f }, { voice, 6.5f },
            { boostOn, 1.0f }, { boostDrive, 3.0f }, { boostTone, 6.0f }, { boostLevel, 5.5f },
            { gateOn, 1.0f }, { gateThresh, -52.0f }, { gateRelease, 90.0f },
            { eq3, 1.0f }, { cabSize, 2.0f }, { cabSpeaker, 1.0f } } },

        { "06 Modern High-Gain", {
            { modern, 1.0f }, { gain, 8.5f }, { master, 5.0f }, { bass, 5.5f }, { middle, 6.0f }, { treble, 6.0f },
            { presence, 6.0f }, { depth, 4.5f }, { tight, 8.5f }, { voice, 8.0f },
            { boostOn, 1.0f }, { boostDrive, 2.0f }, { boostTone, 5.5f }, { boostLevel, 5.5f },
            { gateOn, 1.0f }, { gateThresh, -54.0f }, { gateRelease, 80.0f },
            { cabSize, 2.0f }, { cabSpeaker, 1.0f } } },

        { "07 Drop A Crusher", {
            { modern, 1.0f }, { gain, 7.0f }, { master, 6.5f }, { bass, 7.0f }, { middle, 5.0f }, { treble, 5.0f },
            { presence, 5.0f }, { depth, 6.5f }, { tight, 4.5f }, { voice, 5.0f },
            { boostOn, 1.0f }, { boostDrive, 1.5f }, { boostTone, 4.5f }, { boostLevel, 5.5f },
            { gateOn, 1.0f }, { gateThresh, -56.0f }, { gateRelease, 130.0f },
            { eq1, 1.5f }, { cabSize, 2.0f }, { cabSpeaker, 1.0f } } },

        { "08 Edge Of Break-Up", {
            { modern, 0.0f }, { gain, 2.5f }, { master, 5.0f }, { bass, 5.0f }, { middle, 5.0f }, { treble, 5.5f },
            { presence, 5.0f }, { depth, 5.0f }, { tight, 3.0f }, { voice, 4.0f },
            { boostOn, 0.0f }, { gateOn, 0.0f }, { cabSize, 1.0f }, { cabSpeaker, 0.0f } } },

        { "09 Init", { } },
    };
    return presets;
}
