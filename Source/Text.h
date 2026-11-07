#pragma once

#include <juce_core/juce_core.h>

// juce::String asserts on non-ASCII `const char*` literals. Every string with accents
// goes through this helper (sources are UTF-8 and MSVC builds with /utf-8).
inline juce::String tr (const char* utf8) { return juce::String::fromUTF8 (utf8); }
