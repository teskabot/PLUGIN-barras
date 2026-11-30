// Checks syllables, stress and rhyme keys of Spanish words, and rhyme families of a verse.
//   barras_rhymetest   (exit code = number of failures)

#include "Rhymes.h"
#include "Text.h"
#include <cstdio>

int main()
{
    struct Case { const char* word; int syl; const char* ason; const char* cons; };
    const Case cases[] = {
        { "siento", 2, "eo", "ento" },        { "presento", 3, "eo", "ento" },   { "ausento", 3, "eo", "ento" },
        { "documento", 4, "eo", "ento" },     { "cita", 2, "ia", "ita" },        { "bendita", 3, "ia", "ita" },
        { "rimas", 2, "ia", "imas" },         { "tarimas", 3, "ia", "imas" },    { "flow", 1, "o", "ou" },
        { "yo", 1, "o", "o" },                { "corazón", 3, "o", "on" },       { "canción", 2, "o", "on" },
        { "árbol", 2, "ao", "arbol" },        { "historia", 3, "oa", "oria" },   { "gloria", 2, "oa", "oria" },
        { "poeta", 3, "ea", "eta" },          { "río", 2, "io", "io" },          { "país", 2, "i", "is" },
        { "ciudad", 2, "a", "ad" },           { "hoy", 1, "o", "oi" },           { "lengua", 2, "ea", "engua" },
        { "quieren", 2, "ee", "eren" },      { "guitarra", 3, "aa", "aRa" },    { "pingüino", 3, "io", "ino" },
        { "estupideces", 5, "ee", "eses" },   { "peces", 2, "ee", "eses" },      { "hierbas", 2, "ea", "erbas" },
        { "niebla", 2, "ea", "ebla" },        { "mierda", 2, "ea", "erda" },     { "calle", 2, "ae", "aye" },
        { "baile", 2, "ae", "aile" },         { "fuiste", 2, "ie", "iste" },     { "construir", 2, "i", "ir" },
        { "micrófono", 4, "ooo", "ofono" },   { "cara", 2, "aa", "ara" },        { "para", 2, "aa", "ara" },
        { "rap", 1, "a", "ap" },              { "beat", 1, "i", "it" },          { "ahora", 3, "oa", "ora" },
    };

    int fails = 0;
    for (auto& c : cases)
    {
        const auto info = rhymes::analyze (tr (c.word));
        const bool ok = info.syllables == c.syl && info.asonante == tr (c.ason) && info.consonante == tr (c.cons);
        if (! ok)
        {
            ++fails;
            std::printf ("FALLA %-12s sil %d (esp %d)  ason '%s' (esp '%s')  cons '%s' (esp '%s')\n", c.word, info.syllables, c.syl,
                         info.asonante.toRawUTF8(), c.ason, info.consonante.toRawUTF8(), c.cons);
        }
    }
    std::printf ("%d/%d palabras bien\n", (int) std::size (cases) - fails, (int) std::size (cases));

    const juce::StringArray verse {
        tr ("Mira cómo siempre te presento"),
        tr ("me dicen la verdad, yo nunca me ausento"),
        tr ("a veces no tengo lo que importa"),
        tr ("pero mira cómo importo cuando importo todo el día el documento"),
        tr (""),
        tr ("espera pa' fumar un par de hierbas"),
        tr ("mirá cómo se desesperan en la mierda"),
    };
    std::printf ("\nsílabas por línea:");
    for (auto& l : verse)
        std::printf (" %d", rhymes::countSyllables (l));
    std::printf ("\n");
    for (auto& m : rhymes::findRhymes (verse))
        std::printf ("  línea %d  %-12s familia %d %s%s\n", m.line,
                     verse[m.line].substring (m.wordStart, m.wordEnd).toRawUTF8(), m.family,
                     m.lineEnd ? "fin" : "interna", m.consonant ? " (consonante)" : "");
    return fails;
}
