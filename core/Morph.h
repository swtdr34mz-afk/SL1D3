#pragma once
// SL1D3 core: one parameter on one device, and how it moves between scene A and scene B.
// Plain C++, no JUCE, so it can be tested on its own.
//
// The fader position x runs from 0 (scene A) to 1 (scene B). Every parameter has its own
// window on the fader (from..to) and its own curve, so a reverb can open only in the last
// third while the filter moves over the whole throw.

#include <cstdint>
#include <string>
#include <vector>

namespace swtd::sl1d3
{
    enum class Kind : int
    {
        cc = 0,    // 7-bit control change, 0..127
        cc14 = 1,  // 14-bit control change: CC n (MSB) + CC n+32 (LSB), 0..16383
        nrpn = 2   // 14-bit NRPN: CC 99/98 number, CC 6/38 value, 0..16383
    };
    constexpr int numKinds = 3;

    enum class Curve : int
    {
        linear = 0,  // even all the way
        smooth = 1,  // slow start, slow end (S-curve)
        early = 2,   // most of the change in the first part
        late = 3,    // most of the change in the last part
        jump = 4     // stays at A, switches to B in the middle of its window (on/off things)
    };
    constexpr int numCurves = 5;

    const char* kindName (Kind);      // "CC", "CC 14-bit", "NRPN"
    const char* curveName (Curve);    // "Linear", "Smooth", "Early", "Late", "Jump"

    int maxValue (Kind) noexcept;     // 127 or 16383

    struct Param
    {
        std::string port;             // output port name
        int channel = 1;              // 1..16
        Kind kind = Kind::cc;
        int number = 74;              // CC 0..127 (cc14: 0..31), NRPN 0..16383
        std::string name;             // empty = automatic ("Cutoff", "CC 74")
        int a = 0, b = 127;           // values in scene A and scene B
        Curve curve = Curve::linear;
        float from = 0.0f, to = 1.0f; // the part of the fader where this parameter moves
        bool enabled = true;

        bool sameTarget (const Param& o) const noexcept
        {
            return port == o.port && channel == o.channel && kind == o.kind && number == o.number;
        }
    };

    // 0..1 -> 0..1
    double shape (Curve, double t) noexcept;

    // Fader position -> position inside the parameter's window (0..1).
    double localPosition (const Param&, double x) noexcept;

    // Fader position -> the value to send.
    int valueAt (const Param&, double x) noexcept;

    // The MIDI bytes for one value: 3 (cc), 6 (cc14) or 12 (nrpn). `out` must hold 12 bytes.
    // Every message is a complete 3-byte control change (no running status).
    int encode (const Param&, int value, uint8_t* out) noexcept;

    // A readable name for a CC number ("Cutoff" for 74), or empty.
    const char* ccName (int cc) noexcept;
    std::string displayName (const Param&);

    // Lower-case words of a port name without "MIDI", "IN", "OUT", "port" and Windows' MIDIIN2 prefixes.
    std::string normalisePortName (const std::string&);

    // Which output belongs to this input ("minilogue xd" in -> "minilogue xd" out)?
    // Returns the index into `outputs`, or -1.
    int matchOutputForInput (const std::string& input, const std::vector<std::string>& outputs);
}
