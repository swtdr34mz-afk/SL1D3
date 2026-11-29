#pragma once
// Capture: you turn the knobs on your synths, SL1D3 writes down where they ended up.
//
// While capturing scene A (or B), every control change that comes back from a device is noted:
// the first value (where the knob was before you touched it) and the last one (where you left it).
// apply() then writes the last value into the scene you captured. A parameter that did not
// exist yet gets the first value for the other scene, because that is where the knob was.

#include "Morph.h"

#include <map>
#include <tuple>

namespace swtd::sl1d3
{
    enum class Side { a, b };

    class Capture
    {
    public:
        struct Touched
        {
            std::string port;
            int channel = 1;
            Kind kind = Kind::cc;
            int number = 0;
            int first = 0, last = 0;
            int count = 0;
        };

        void begin (Side s) { side = s; active = true; touched.clear(); nrpn.clear(); order = 0; }
        void cancel() { active = false; touched.clear(); nrpn.clear(); }
        bool isActive() const { return active; }
        Side getSide() const { return side; }

        // One incoming MIDI message, already assigned to the output port of the device it came from.
        void feed (const std::string& port, const uint8_t* bytes, int size);

        int numTouched() const { return (int) touched.size(); }
        std::vector<Touched> result() const;   // in the order they were first touched

        // Writes the result into `params` and ends the capture. Returns the number of new parameters.
        int apply (std::vector<Param>& params, size_t maxParams = 128);

        // Controls that are never captured: bank select, data entry and (N)RPN numbers,
        // sustain/sostenuto/soft pedals, all-notes-off and friends.
        static bool isCapturable (int cc) noexcept;

    private:
        struct Key
        {
            std::string port; int channel; int kind; int number;
            bool operator< (const Key& o) const { return std::tie (port, channel, kind, number) < std::tie (o.port, o.channel, o.kind, o.number); }
        };
        struct Entry { Touched t; int order = 0; };
        struct NrpnState { int msb = -1, lsb = -1, valueMsb = -1; bool isNrpn = false; };

        void note (const std::string& port, int channel, Kind kind, int number, int value);

        Side side = Side::a;
        bool active = false;
        int order = 0;
        std::map<Key, Entry> touched;
        std::map<std::pair<std::string, int>, NrpnState> nrpn;
    };
}
