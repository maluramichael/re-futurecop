#pragma once
#include "core/settings.h"

namespace fcop {

// How loud the settings make each kind of sound: factors on its samples.
struct Volumes {
    float effects = 1, music = 1, voice = 1, films = 1;
};

// From a control of the settings, 0 to 100, on the scale of the program: it turns its level, 0 to 127, into
// attenuation in a straight line (0x4318e0). boost: on the level, for the radio.
// The lowest level of the program is -16.7 dB. It leaves radio, music and films out there, but the effects go on that
// loud. Here 0 is silent for all of them.
float volume_factor(int percent, float boost = 1);
Volumes volumes_of(const Settings& settings);
// The same for DirectShow, in hundredths of a decibel: 0 is full, -10000 silent.
long hundredth_decibels(float factor);

}  // namespace fcop
