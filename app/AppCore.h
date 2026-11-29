#pragma once
// The app without its screen: session, engine, capture, MIDI learn, saving.

#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>

#include "Capture.h"
#include "Engine.h"
#include "Session.h"

#include <optional>

namespace swtd::sl1d3
{
    class AppCore : public juce::ChangeBroadcaster, private juce::Timer
    {
    public:
        explicit AppCore (juce::PropertiesFile& settings);
        ~AppCore() override;

        juce::PropertiesFile& settings;
        Session session;
        Engine engine;
        Capture capture;

        // Call after changing session: sends the new setup to the engine and saves a moment later.
        void sessionChanged();

        // ---- Transitions ---------------------------------------------------------------
        void selectMorph (int index);
        void addMorph();
        void duplicateMorph (int index);
        void removeMorph (int index);
        void moveMorph (int index, int delta);

        // ---- Parameters ----------------------------------------------------------------
        void addParam();
        void removeParam (int index);
        juce::StringArray outputChoices() const;   // online outputs, plus offline ones still used

        // ---- Capture -------------------------------------------------------------------
        void beginCapture (Side);
        int finishCapture();   // returns the number of new parameters
        void cancelCapture();

        // ---- MIDI learn ----------------------------------------------------------------
        bool learnMode = false;                 // the screen outlines everything you can learn
        std::optional<Action> learning;         // waiting for MIDI for this one
        void armLearn (Action);
        void forget (Action);
        const Control* controlFor (Action) const;
        juce::String controlText (Action) const;   // "CC 1 · nanoKONTROL2" or ""

        // ---- Files ---------------------------------------------------------------------
        juce::File sessionFile() const;
        bool exportTo (const juce::File&);
        bool importFrom (const juce::File&, juce::String& error);
        int importBr41nrod (const juce::File&, juce::String& error);

        std::function<void (const juce::String&)> onNotice;
        void notify (const juce::String& s) { if (onNotice) onNotice (s); }

        // Activity of the outputs/inputs for the device list.
        struct DeviceStatus { juce::String name; bool online = false, open = false; juce::String error; double lastMs = 0.0; int params = 0; };
        std::vector<DeviceStatus> deviceStatus() const;

        double controlUsedMs (Action a) const { return controlUsed[(size_t) a]; }
       #if SL1D3_SELFTEST
        void setSetupAgain() { pushSetup (-1.0); }
        void flashControl (Action a) { controlUsed[(size_t) a] = juce::Time::getMillisecondCounterHiRes(); }
       #endif

    private:
        void timerCallback() override;
        void pushSetup (double jumpTo);
        void updateCaptureMap();
        void save();

        bool dirty = false;
        double dirtySince = 0.0;
        std::vector<Engine::InEvent> scratch;
        std::array<double, numActions> controlUsed {};
        int lastCaptureCount = 0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppCore)
    };
}
