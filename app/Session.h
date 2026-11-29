#pragma once
// Everything the user sets up: transitions (each with scene A, scene B and its parameters),
// learned controller buttons and faders, per-device options and the glide settings.
// Stored as JSON. Ports are referenced by name, so a setup survives re-plugging.

#include <juce_core/juce_core.h>

#include "Morph.h"

#include <vector>

namespace swtd::sl1d3
{
    constexpr int maxParams = 128;

    struct Morph
    {
        juce::String name { "Break to Drop" };
        juce::String nameA { "BREAK" }, nameB { "DROP" };
        std::vector<Param> params;
        double position = 0.0;
    };

    enum class Action { fader = 0, glideA, glideB, glideOther, throwHold, nextMorph, previousMorph };
    constexpr int numActions = 7;
    juce::String actionName (Action);

    struct Control
    {
        juce::String srcPort;     // empty = any input
        bool isNote = false;
        int channel = 0;          // 1..16, 0 = any
        int number = 0;
        Action action = Action::fader;
    };

    struct DeviceOptions
    {
        juce::String outPort;
        juce::String captureFrom;  // input that belongs to this output: "" = find it by name, "-" = none
        bool fast = false;         // USB device: no DIN speed limit
        int channel = 1;           // default channel for new parameters
    };

    // Glide lengths in beats (4/4), 0 = cut.
    constexpr int numGlides = 8;
    double glideBeats (int index);
    juce::String glideName (int index);

    enum class Quantise { now = 0, beat, bar };

    struct Session
    {
        std::vector<Morph> morphs { Morph {} };
        int current = 0;
        std::vector<Control> controls;
        std::vector<DeviceOptions> devices;
        int glide = 3;             // 1 bar
        Quantise quantise = Quantise::now;
        double manualBpm = 120.0;
        int throwMs = 60;
        int followChannel = 0;     // Program Change on this channel selects the transition (0 = off)
        bool keepAwake = true;

        Morph& morph() { return morphs[(size_t) juce::jlimit (0, (int) morphs.size() - 1, current)]; }
        const Morph& morph() const { return morphs[(size_t) juce::jlimit (0, (int) morphs.size() - 1, current)]; }

        DeviceOptions& device (const juce::String& outPort);   // creates if missing
        const DeviceOptions* findDevice (const juce::String& outPort) const;
        juce::StringArray usedOutputs() const;                  // every port any transition sends to

        juce::var toVar() const;
        static Session fromVar (const juce::var&);
        bool save (const juce::File&) const;
        static bool load (const juce::File&, Session& out, juce::String& error);

        // BR41NROD setlist: its devices (with channels) and one transition per song.
        // Returns the number of transitions added, or -1 with `error` set.
        int importBr41nrod (const juce::File&, juce::String& error);
    };
}
