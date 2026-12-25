#pragma once

#include <juce_core/juce_core.h>

inline juce::String operator""_t (const char* texto, size_t largo)
{
    return juce::String::fromUTF8 (texto, (int) largo);
}
