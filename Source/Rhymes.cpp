#include "Rhymes.h"
#include <map>
#include <numeric>

namespace rhymes
{
namespace
{
    using wc = juce::juce_wchar;

    wc baseVowel (wc c)
    {
        switch (c)
        {
            case U'á': return 'a';
            case U'é': return 'e';
            case U'í': return 'i';
            case U'ó': return 'o';
            case U'ú': case U'ü': return 'u';
            default:   return c;
        }
    }

    bool isAccented (wc c)   { return c == U'á' || c == U'é' || c == U'í' || c == U'ó' || c == U'ú'; }
    bool isVowelChar (wc c)  { return juce::String ("aeiou").containsChar (baseVowel (c)); }
    bool isLetter (wc c)     { return (c >= 'a' && c <= 'z') || isVowelChar (c) || c == U'ñ'; }

    // One sound-ish unit of the word: a vowel, or a consonant (digraphs like ch, ll, rr,
    // qu and gu before e/i count as one).
    struct Unit
    {
        bool vowel = false;
        wc v = 0;              // vowel: base vowel
        bool accented = false;
        juce::String sound;    // phonetic spelling used for consonant rhyme
        bool strong() const    { return vowel && (v == 'a' || v == 'e' || v == 'o' || accented); }
    };

    std::vector<Unit> unitsOf (const juce::String& w)
    {
        std::vector<Unit> u;
        const int n = w.length();
        auto at = [&] (int i) -> wc { return i >= 0 && i < n ? w[i] : 0; };
        auto frontVowel = [&] (int i) { const auto b = baseVowel (at (i)); return b == 'e' || b == 'i'; };

        for (int i = 0; i < n; ++i)
        {
            const wc c = at (i);
            Unit x;
            if (isVowelChar (c))
            {
                x.vowel = true;
                x.v = baseVowel (c);
                x.accented = isAccented (c);
                x.sound = juce::String::charToString (x.v);
            }
            else if (c == 'y' && (i == n - 1 || (i > 0 && ! isVowelChar (at (i + 1)) && ! isVowelChar (at (i - 1)))) )
            {
                // "hoy", "rey", "y": works as the vowel i
                x.vowel = true;
                x.v = 'i';
                x.sound = "i";
            }
            else if (c == 'c' && at (i + 1) == 'h') { x.sound = "C"; ++i; }
            else if (c == 'l' && at (i + 1) == 'l') { x.sound = "y"; ++i; }
            else if (c == 'r' && at (i + 1) == 'r') { x.sound = "R"; ++i; }
            else if (c == 'q' && at (i + 1) == 'u' && frontVowel (i + 2)) { x.sound = "k"; ++i; }
            else if (c == 'g' && at (i + 1) == 'u' && frontVowel (i + 2)) { x.sound = "g"; ++i; }
            else
            {
                switch (c)
                {
                    case 'b': case 'v': x.sound = "b"; break;
                    case 'c':           x.sound = frontVowel (i + 1) ? "s" : "k"; break;
                    case 'z': case 's': x.sound = "s"; break;
                    case 'g':           x.sound = frontVowel (i + 1) ? "j" : "g"; break;
                    case 'j':           x.sound = "j"; break;
                    case 'k': case 'q': x.sound = "k"; break;
                    case 'y':           x.sound = "y"; break;
                    case 'h':           x.sound = ""; break;
                    case 'x':           x.sound = "ks"; break;
                    case 'w':           x.sound = "u"; break;
                    default:            x.sound = juce::String::charToString (c); break;
                }
            }
            u.push_back (x);
        }
        return u;
    }

    const juce::StringArray& stopWords()
    {
        // Function words that "rhyme" by accident; never marked as internal rhymes.
        static const juce::StringArray s { "pero", "para", "como", "cuando", "donde", "porque", "esta", "este", "esto",
                                           "eso", "esa", "todo", "toda", "todos", "todas", "nada", "algo", "cada",
                                           "una", "uno", "unos", "unas", "sobre", "entre", "hasta", "desde", "ella",
                                           "ellos", "ellas", "nosotros", "tengo", "tiene", "estoy", "esto", "sino",
                                           "mismo", "misma", "otro", "otra", "aca", "alla", "aqui" };
        return s;
    }
}

juce::String cleanWord (const juce::String& word)
{
    juce::String out;
    for (auto c : word.toLowerCase())
        if (isLetter (c))
            out += juce::String::charToString (c);
    return out;
}

WordInfo analyze (const juce::String& word)
{
    WordInfo info;
    auto w = cleanWord (word);
    if (w.isEmpty())
        return info;

    // English words common in rap, respelled as they are said in Spanish.
    static const std::map<juce::String, juce::String> loans {
        { "beat", "bit" }, { "beats", "bits" }, { "flow", "flou" }, { "money", "mani" }, { "hood", "jud" },
        { "street", "strit" }, { "feel", "fil" }, { "team", "tim" }, { "queen", "kuin" }, { "style", "stail" },
        { "freestyle", "fristáil" }, { "hype", "jaip" }, { "nice", "nais" }, { "real", "ril" }, { "baby", "beibi" },
        { "crew", "cru" }, { "cash", "cash" }, { "trap", "trap" }, { "flex", "flex" }, { "drip", "drip" },
        { "fake", "feik" }, { "game", "geim" }, { "life", "laif" }, { "night", "nait" }, { "light", "lait" },
        { "check", "chek" }, { "yeah", "ié" }, { "bitch", "bich" }, { "shit", "shit" }, { "boy", "bói" },
        { "girl", "guerl" }, { "party", "pari" }, { "lean", "lin" }, { "weed", "uid" }, { "ice", "ais" },
    };
    if (auto it = loans.find (w); it != loans.end())
        w = it->second;

    const auto u = unitsOf (w);

    // Nuclei: runs of vowels, split where two strong vowels meet (hiatus: "po-e-ta", "rí-o").
    std::vector<std::pair<int, int>> nuclei;   // [first, last] unit index
    for (int i = 0; i < (int) u.size(); ++i)
    {
        if (! u[(size_t) i].vowel)
            continue;
        if (! nuclei.empty() && nuclei.back().second == i - 1
            && ! (u[(size_t) i - 1].strong() && u[(size_t) i].strong()))
            nuclei.back().second = i;
        else
            nuclei.push_back ({ i, i });
    }
    info.syllables = (int) nuclei.size();
    if (nuclei.empty())
        return info;

    // Stress: written accent, else the general rule (vowel, n or s at the end -> second to last).
    int stressed = -1;
    for (int k = 0; k < (int) nuclei.size() && stressed < 0; ++k)
        for (int i = nuclei[(size_t) k].first; i <= nuclei[(size_t) k].second; ++i)
            if (u[(size_t) i].accented)
                stressed = k;
    if (stressed < 0)
    {
        const wc last = w.getLastCharacter();
        const bool llana = (isVowelChar (last) || last == 'n' || last == 's');
        stressed = juce::jmax (0, (int) nuclei.size() - (llana && nuclei.size() > 1 ? 2 : 1));
    }
    info.stressed = stressed;

    // Main vowel of a nucleus: the accented one, else the strong one, else the last ("fui").
    auto mainVowel = [&] (int k)
    {
        const auto [a, b] = nuclei[(size_t) k];
        for (int i = a; i <= b; ++i) if (u[(size_t) i].accented) return i;
        for (int i = a; i <= b; ++i) if (u[(size_t) i].strong()) return i;
        return b;
    };

    for (int k = stressed; k < (int) nuclei.size(); ++k)
        info.asonante += juce::String::charToString (u[(size_t) mainVowel (k)].v);

    for (int i = mainVowel (stressed); i < (int) u.size(); ++i)
        info.consonante += u[(size_t) i].sound;

    return info;
}

int countSyllables (const juce::String& line)
{
    int n = 0;
    for (auto& w : juce::StringArray::fromTokens (line, " \t,.;:!?¡¿\"'()-", ""))
        n += analyze (w).syllables;
    return n;
}

//==============================================================================
std::vector<Mark> findRhymes (const juce::StringArray& lines, int reach)
{
    struct Word { int line, start, end; WordInfo info; juce::String clean; };
    std::vector<std::vector<Word>> words ((size_t) lines.size());
    std::vector<int> block ((size_t) lines.size(), 0);

    int b = 0;
    for (int li = 0; li < lines.size(); ++li)
    {
        const auto& l = lines[li];
        if (l.trim().isEmpty())
            ++b;
        block[(size_t) li] = b;

        int i = 0;
        const int n = l.length();
        while (i < n)
        {
            while (i < n && ! isLetter (juce::CharacterFunctions::toLowerCase (l[i]))) ++i;
            const int s = i;
            while (i < n && isLetter (juce::CharacterFunctions::toLowerCase (l[i]))) ++i;
            if (i > s)
            {
                const auto raw = l.substring (s, i);
                auto info = analyze (raw);
                if (info.syllables > 0)
                    words[(size_t) li].push_back ({ li, s, i, info, cleanWord (raw) });
            }
        }
    }

    // Line endings that share the vowel ending, close enough in the same block -> one family.
    std::vector<int> parent ((size_t) lines.size());
    std::iota (parent.begin(), parent.end(), 0);
    std::function<int (int)> find = [&] (int x) { return parent[(size_t) x] == x ? x : parent[(size_t) x] = find (parent[(size_t) x]); };

    auto endOf = [&] (int li) -> const Word* { return words[(size_t) li].empty() ? nullptr : &words[(size_t) li].back(); };

    for (int i = 0; i < lines.size(); ++i)
        for (int j = i + 1; j < lines.size() && j <= i + reach + 1; ++j)
        {
            auto* a = endOf (i);
            auto* c = endOf (j);
            if (a != nullptr && c != nullptr && block[(size_t) i] == block[(size_t) j]
                && a->info.asonante.isNotEmpty() && a->info.asonante == c->info.asonante && a->clean != c->clean)
                parent[(size_t) find (i)] = find (j);
        }

    std::map<int, std::vector<int>> groups;
    for (int i = 0; i < lines.size(); ++i)
        if (endOf (i) != nullptr)
            groups[find (i)].push_back (i);

    std::vector<Mark> marks;
    std::map<int, int> familyOfLine;   // line -> family id
    int nextFamily = 0;

    // Families numbered in order of appearance.
    std::vector<std::vector<int>> fam;
    for (auto& [root, members] : groups)
        if (members.size() >= 2)
            fam.push_back (members);
    std::sort (fam.begin(), fam.end(), [] (auto& x, auto& y) { return x.front() < y.front(); });

    for (auto& members : fam)
    {
        const int id = nextFamily++;
        for (int li : members)
        {
            familyOfLine[li] = id;
            auto* e = endOf (li);
            bool cons = false;
            for (int o : members)
                if (o != li && endOf (o)->info.consonante == e->info.consonante)
                    cons = true;
            marks.push_back ({ li, e->start, e->end, id, true, cons });
        }
    }

    // Internal rhymes: 2+ vowel endings that match a family ending nearby.
    for (int li = 0; li < lines.size(); ++li)
    {
        const auto& ws = words[(size_t) li];
        for (int k = 0; k + 1 < (int) ws.size(); ++k)
        {
            const auto& w = ws[(size_t) k];
            if (w.info.asonante.length() < 2 || stopWords().contains (w.clean))
                continue;
            for (int o = juce::jmax (0, li - reach); o <= juce::jmin (lines.size() - 1, li + reach); ++o)
            {
                auto it = familyOfLine.find (o);
                if (it == familyOfLine.end() || block[(size_t) o] != block[(size_t) li])
                    continue;
                auto* e = endOf (o);
                if (e->info.asonante == w.info.asonante && e->clean != w.clean)
                {
                    marks.push_back ({ li, w.start, w.end, it->second, false, e->info.consonante == w.info.consonante });
                    break;
                }
            }
        }
    }

    std::sort (marks.begin(), marks.end(), [] (const Mark& x, const Mark& y)
               { return x.line != y.line ? x.line < y.line : x.wordStart < y.wordStart; });
    return marks;
}
}
