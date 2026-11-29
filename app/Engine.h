#pragma once
// Owns the MIDI ports and moves the parameters.
//
// Threads:
//  - MIDI input threads (from the OS): copy each message into the port's own FIFO. Nothing else.
//  - Engine thread (1 ms high-resolution timer): reads the FIFOs, follows the clock, handles the
//    learned fader and pads directly (no detour through the screen), moves the glide, sends.
//  - Message thread: ports, settings, screen. Talks to the engine through a command FIFO and a
//    new "snapshot" of the transition; reads back atomics for display.

#include <juce_audio_devices/juce_audio_devices.h>

#include "Motion.h"
#include "Sender.h"
#include "Session.h"
#include "SpscFifo.h"

#include <array>
#include <atomic>
#include <memory>

namespace swtd::sl1d3
{
   #if SL1D3_SELFTEST
    #define FILM_OR(x) if (film.on.load()) return film.x.load()
   #else
    #define FILM_OR(x)
   #endif

    class Engine
    {
    public:
        static constexpr int maxPorts = 64;

        struct PortView
        {
            int index = -1;
            juce::String name, identifier;
            bool isInput = true, online = false, open = false;
            juce::String error;
            double lastActivityMs = 0.0;
        };

        // A message from an input that is not one of the learned controls: for capture, learn and the activity LEDs.
        struct InEvent
        {
            enum Type : uint8_t { midi, selectMorph, nextMorph, previousMorph, controlUsed };
            Type type = midi;
            int16_t port = -1;
            uint8_t size = 0;
            uint8_t bytes[3] {};
            int value = 0;
            double ms = 0.0;
        };

        // What the engine needs to know about the current transition and the setup.
        struct Setup
        {
            std::vector<Param> params;
            std::vector<Control> controls;
            juce::StringArray fastPorts;
            double glideBeats = 4.0;
            Quantise quantise = Quantise::now;
            double manualBpm = 120.0;
            double throwMs = 60.0;
            int followChannel = 0;
        };

        Engine();
        ~Engine();

        // ---- Ports (message thread) -----------------------------------------------------
        void refreshPorts();
        std::vector<PortView> getPorts() const;
        juce::StringArray outputNames (bool onlineOnly) const;
        juce::StringArray inputNames (bool onlineOnly) const;
        void setUsedOutputs (const juce::StringArray& names);   // only these outputs are opened
        void setCaptureMap (const std::vector<std::pair<juce::String, juce::String>>& inputToOutput) { captureMap = inputToOutput; }
        juce::String outputForInput (int inputPort) const;     // "" = not a device we send to
        std::function<void()> onPortsChanged;

        // ---- Transition (message thread) ------------------------------------------------
        // `jumpTo` >= 0: the fader is set there without sending anything (a new transition was picked:
        // the synths are where the last one left them). < 0: only the parameters changed.
        void setSetup (const Setup&, double jumpTo = -1.0);

        // ---- Commands (message thread) --------------------------------------------------
        void moveTo (double x);          // the on-screen fader
        void glide (double target);      // the pads: 0 = A, 1 = B, timed by the glide setting
        void glideOther();
        void throwOn();
        void throwOff();
        void resendAll();

        // ---- State for the screen (any thread) ------------------------------------------
        double position() const { return pos.load(); }
        double glideTarget() const { FILM_OR (target); return target.load(); }
        bool isGliding() const { FILM_OR (gliding); return gliding.load(); }
        bool isWaitingForQuantise() const { FILM_OR (waiting); return waiting.load(); }
        double glideProgress() const { FILM_OR (progress); return progress.load(); }
        double hardwareFader() const { FILM_OR (hw); return hwPos.load(); }   // -1 = never moved
        bool isPickedUp() const { FILM_OR (caught); return caught.load(); }
        bool isThrowing() const { FILM_OR (throwing); return throwing.load(); }
        double clockBpm() const { FILM_OR (bpm); return bpmIn.load(); }         // 0 = no clock
        bool isClockRunning() const { FILM_OR (running); return clockRunning.load(); }
        double effectiveBpm() const;
        int paramValue (int i) const { return i >= 0 && i < maxParams ? values[(size_t) i].load() : -1; }
        double paramSentMs (int i) const { return i >= 0 && i < maxParams ? sentAt[(size_t) i].load() : 0.0; }
        int pendingMessages() const { return pendingCount.load(); }

        void drain (std::vector<InEvent>& out);   // message thread

       #if SL1D3_SELFTEST
        // Test builds only: the demo film sets what the screen shows (glide, clock, pickup) frame by frame.
        struct Film
        {
            std::atomic<bool> on { false }, gliding { false }, waiting { false }, throwing { false }, caught { true }, running { false };
            std::atomic<double> target { 0.0 }, progress { 0.0 }, hw { -1.0 }, bpm { 0.0 };
        };
        Film film;
       #endif

    private:
        struct Port;
        struct InputHandler;
        class Timer;

        struct Command { enum Type : uint8_t { move, glide, glideOther, throwOn, throwOff, resend } type; double value = 0.0; };
        struct Snapshot
        {
            Setup setup;
            std::vector<int> paramPort;
            struct Ctl { int port; bool isNote; int channel; int number; Action action; };
            std::vector<Ctl> controls;
            std::vector<int> fastPortIndex;
            double jumpTo = -1.0;
        };

        Port* findPort (const juce::String& identifier, bool isInput) const;
        int findPortByName (const juce::String& name, bool isInput) const;
        void openPort (Port&);
        void closePort (Port&);
        void post (Command c) { commands.push (c); }

        // Engine thread
        void tick();
        void handleInput (int port, const uint8_t* b, int n, double ms);
        void doGlide (double to, double ms);
        bool sendBytes (int port, const uint8_t* b, int n);

        std::array<std::unique_ptr<Port>, maxPorts> ports;   // never moves: other threads index into it
        std::atomic<int> numPorts { 0 };
        juce::StringArray usedOutputs;
        std::vector<std::pair<juce::String, juce::String>> captureMap;

        SpscFifo<Command> commands { 256 };
        SpscFifo<InEvent> events { 4096 };

        juce::SpinLock snapshotLock;
        std::unique_ptr<Snapshot> incoming;   // set by the message thread, taken by the engine
        std::unique_ptr<Snapshot> outgoing;   // handed back by the engine, freed on the message thread
        std::unique_ptr<Snapshot> snapshot;   // engine thread only

        // Engine thread state
        Motion motion;
        Pickup pickup;
        ClockFollower clock;
        Sender sender;
        Sender::Sink sink;
        double throwReturn = 0.0;
        bool throwActive = false;

        std::atomic<double> pos { 0.0 }, target { 0.0 }, progress { 0.0 }, hwPos { -1.0 }, bpmIn { 0.0 }, manualBpm { 120.0 };
        std::atomic<bool> gliding { false }, waiting { false }, caught { false }, throwing { false }, clockRunning { false };
        std::atomic<int> pendingCount { 0 };
        std::array<std::atomic<int>, maxParams> values;
        std::array<std::atomic<double>, maxParams> sentAt;
        std::array<int, maxParams> lastSent {};   // engine thread: spots each send for the activity LEDs

        std::unique_ptr<Timer> timer;
        juce::MidiDeviceListConnection deviceListConnection;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Engine)
    };
}
