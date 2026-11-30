#pragma once

#include <juce_core/juce_core.h>
#include <vector>

// Spanish phonetics for rap: syllables, stress and rhyme keys, by spelling rules (Spanish
// spelling is close to phonetic, so this works offline and without a dictionary).
namespace rhymes
{
    struct WordInfo
    {
        int syllables = 0;
        int stressed = -1;        // index of the stressed syllable (0-based), -1 if no vowel
        juce::String asonante;    // vowels from the stressed one to the end: "siento" -> "eo"
        juce::String consonante;  // sounds from the stressed vowel to the end (seseo, b=v, ll=y): "siento" -> "ento"
    };

    WordInfo analyze (const juce::String& word);

    // Syllables of a whole line (words separated by spaces/punctuation). No sinalefa.
    int countSyllables (const juce::String& line);

    // A word as it would be compared: lowercase letters only (keeps accents and ñ).
    juce::String cleanWord (const juce::String& word);

    //==============================================================================
    // Rhyme families of a block of lyrics: every word that rhymes with some line ending.
    struct Mark
    {
        int line, wordStart, wordEnd;   // character range of the word in its line
        int family;                     // 0, 1, 2... (same number = same rhyme)
        bool lineEnd;                   // the last word of the line
        bool consonant;                 // consonant rhyme with another word of the family (stronger)
    };

    // `lines` are the lyric lines; empty lines separate blocks (rhymes do not cross them).
    // Internal rhymes: words with the same 2+ vowel ending as a line ending within `reach` lines.
    std::vector<Mark> findRhymes (const juce::StringArray& lines, int reach = 2);
}
