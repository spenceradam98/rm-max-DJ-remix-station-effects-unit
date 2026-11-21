// Factory settings. Like the unit's DEFAULT / USER settings, a preset sets up the effect choices
// and sub parameters but leaves every effect knob at rest, so loading one never changes the sound
// until you play it.
#pragma once

#include "Params.h"
#include <vector>

namespace ss
{
struct Preset
{
    const char* name;
    const char* category;
    Params p;
};

const std::vector<Preset>& factoryPresets();
} // namespace ss
