#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "Curva.h"

namespace simulador
{

juce::AudioBuffer<float> disenarFaseMinima (const Curva& curva, double sampleRate, int longitud);
}
