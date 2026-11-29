#include "Morph.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace swtd::sl1d3
{
    const char* kindName (Kind k)
    {
        switch (k)
        {
            case Kind::cc:   return "CC";
            case Kind::cc14: return "CC 14-bit";
            case Kind::nrpn: return "NRPN";
        }
        return "CC";
    }

    const char* curveName (Curve c)
    {
        switch (c)
        {
            case Curve::linear: return "Linear";
            case Curve::smooth: return "Smooth";
            case Curve::early:  return "Early";
            case Curve::late:   return "Late";
            case Curve::jump:   return "Jump";
        }
        return "Linear";
    }

    int maxValue (Kind k) noexcept { return k == Kind::cc ? 127 : 16383; }

    double shape (Curve c, double t) noexcept
    {
        t = std::clamp (t, 0.0, 1.0);
        switch (c)
        {
            case Curve::linear: return t;
            case Curve::smooth: return t * t * (3.0 - 2.0 * t);
            case Curve::early:  return 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t);
            case Curve::late:   return t * t * t;
            case Curve::jump:   return t >= 0.5 ? 1.0 : 0.0;
        }
        return t;
    }

    double localPosition (const Param& p, double x) noexcept
    {
        x = std::clamp (x, 0.0, 1.0);
        double lo = std::clamp ((double) p.from, 0.0, 1.0), hi = std::clamp ((double) p.to, 0.0, 1.0);
        if (hi < lo) std::swap (lo, hi);
        if (hi - lo < 1.0e-6) return x >= lo ? 1.0 : 0.0;   // zero-width window: a switch at that point
        return std::clamp ((x - lo) / (hi - lo), 0.0, 1.0);
    }

    int valueAt (const Param& p, double x) noexcept
    {
        const int top = maxValue (p.kind);
        const int a = std::clamp (p.a, 0, top), b = std::clamp (p.b, 0, top);
        const double s = shape (p.curve, localPosition (p, x));
        return std::clamp ((int) std::lround (a + (b - a) * s), 0, top);
    }

    int encode (const Param& p, int value, uint8_t* out) noexcept
    {
        const uint8_t status = (uint8_t) (0xB0 | ((std::clamp (p.channel, 1, 16) - 1) & 0x0F));
        auto cc = [&] (int i, int num, int val)
        {
            out[i] = status;
            out[i + 1] = (uint8_t) (num & 0x7F);
            out[i + 2] = (uint8_t) (val & 0x7F);
        };

        switch (p.kind)
        {
            case Kind::cc:
                cc (0, std::clamp (p.number, 0, 127), std::clamp (value, 0, 127));
                return 3;

            case Kind::cc14:
            {
                const int n = std::clamp (p.number, 0, 31), v = std::clamp (value, 0, 16383);
                cc (0, n, v >> 7);
                cc (3, n + 32, v & 0x7F);
                return 6;
            }

            case Kind::nrpn:
            {
                const int n = std::clamp (p.number, 0, 16383), v = std::clamp (value, 0, 16383);
                cc (0, 99, n >> 7);
                cc (3, 98, n & 0x7F);
                cc (6, 6, v >> 7);
                cc (9, 38, v & 0x7F);
                return 12;
            }
        }
        return 0;
    }

    const char* ccName (int cc) noexcept
    {
        switch (cc)
        {
            case 1:  return "Mod wheel";
            case 2:  return "Breath";
            case 4:  return "Foot";
            case 5:  return "Glide time";
            case 7:  return "Volume";
            case 8:  return "Balance";
            case 10: return "Pan";
            case 11: return "Expression";
            case 12: return "Effect 1";
            case 13: return "Effect 2";
            case 71: return "Resonance";
            case 72: return "Release";
            case 73: return "Attack";
            case 74: return "Cutoff";
            case 75: return "Decay";
            case 76: return "Vibrato rate";
            case 77: return "Vibrato depth";
            case 78: return "Vibrato delay";
            case 91: return "Reverb";
            case 92: return "Tremolo";
            case 93: return "Chorus";
            case 94: return "Detune";
            case 95: return "Phaser";
            default: return "";
        }
    }

    std::string displayName (const Param& p)
    {
        if (! p.name.empty()) return p.name;
        if (p.kind == Kind::nrpn) return "NRPN " + std::to_string (p.number);
        const char* n = ccName (p.number);
        if (*n != 0) return n;
        return "CC " + std::to_string (p.number);
    }

    std::string normalisePortName (const std::string& s)
    {
        std::vector<std::string> words;
        std::string w;
        auto flush = [&]
        {
            if (w.empty()) return;
            const bool midiInOut = (w.rfind ("midiin", 0) == 0 || w.rfind ("midiout", 0) == 0)
                                   && std::all_of (w.begin() + (w[4] == 'i' ? 6 : 7), w.end(), [] (char c) { return std::isdigit ((unsigned char) c) != 0; });
            static const char* drop[] = { "midi", "in", "out", "input", "output", "port", "inp", "outp" };
            bool skip = midiInOut;
            for (auto* d : drop) skip = skip || w == d;
            if (! skip) words.push_back (w);
            w.clear();
        };
        for (unsigned char c : s)
        {
            if (std::isalnum (c)) w += (char) std::tolower (c);
            else flush();
        }
        flush();

        std::string out;
        for (auto& x : words) { if (! out.empty()) out += ' '; out += x; }
        return out;
    }

    int matchOutputForInput (const std::string& input, const std::vector<std::string>& outputs)
    {
        for (size_t i = 0; i < outputs.size(); ++i)
            if (outputs[i] == input) return (int) i;

        const auto in = normalisePortName (input);
        if (in.empty()) return -1;

        for (size_t i = 0; i < outputs.size(); ++i)
            if (normalisePortName (outputs[i]) == in) return (int) i;

        // Longest shared start of the cleaned names, at least 6 characters
        // ("minilogue xd kbd knob" / "minilogue xd sound").
        int best = -1;
        size_t bestLen = 5;
        bool tie = false;
        for (size_t i = 0; i < outputs.size(); ++i)
        {
            const auto o = normalisePortName (outputs[i]);
            size_t n = 0;
            while (n < o.size() && n < in.size() && o[n] == in[n]) ++n;
            if (n > bestLen) { best = (int) i; bestLen = n; tie = false; }
            else if (n == bestLen && best >= 0) tie = true;
        }
        return tie ? -1 : best;
    }
}
