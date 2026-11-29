#include "Engine.h"

#include "Lang.h"

#include <cstring>

namespace swtd::sl1d3
{
    static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

    struct RawIn { uint8_t size = 0; uint8_t bytes[3] {}; double ms = 0.0; };

    struct Engine::InputHandler : public juce::MidiInputCallback
    {
        explicit InputHandler (Port& p) : port (p) {}
        void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override;
        Port& port;
    };

    struct Engine::Port
    {
        juce::String name, identifier;
        bool isInput = true;
        bool online = false, open = false;
        juce::String error;
        std::atomic<double> lastActivity { 0.0 };

        SpscFifo<RawIn> fifo { 2048 };   // inputs: OS thread -> engine
        std::unique_ptr<InputHandler> handler;
        std::unique_ptr<juce::MidiInput> in;

        juce::SpinLock outLock;          // outputs: message thread opens/closes, engine sends
        std::unique_ptr<juce::MidiOutput> out;
    };

    void Engine::InputHandler::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
    {
        const auto n = m.getRawDataSize();
        if (n < 1 || n > 3) return;   // SysEx is not ours
        RawIn r;
        r.size = (uint8_t) n;
        std::memcpy (r.bytes, m.getRawData(), (size_t) n);
        r.ms = nowMs();
        port.fifo.push (r);
        port.lastActivity.store (r.ms);
    }

    class Engine::Timer : public juce::HighResolutionTimer
    {
    public:
        explicit Timer (Engine& e) : engine (e) {}
        ~Timer() override { stopTimer(); }
        void hiResTimerCallback() override { engine.tick(); }
    private:
        Engine& engine;
    };

    // ---------------------------------------------------------------------------------------

    Engine::Engine()
        : deviceListConnection (juce::MidiDeviceListConnection::make ([this]
          {
              refreshPorts();
              if (onPortsChanged) onPortsChanged();
          }))
    {
        for (auto& v : values) v.store (-1);
        for (auto& t : sentAt) t.store (0.0);
        snapshot = std::make_unique<Snapshot>();
        sink = [this] (int port, const uint8_t* b, int n) { return sendBytes (port, b, n); };
        refreshPorts();
        timer = std::make_unique<Timer> (*this);
        timer->startTimer (1);
    }

    Engine::~Engine()
    {
        timer = nullptr;   // stops the engine thread first
        for (int i = 0; i < numPorts.load(); ++i) closePort (*ports[(size_t) i]);
    }

    // ---- Ports ------------------------------------------------------------------------------

    Engine::Port* Engine::findPort (const juce::String& identifier, bool isInput) const
    {
        for (int i = 0; i < numPorts.load(); ++i)
            if (auto& p = ports[(size_t) i]; p->isInput == isInput && p->identifier == identifier) return p.get();
        return nullptr;
    }

    int Engine::findPortByName (const juce::String& name, bool isInput) const
    {
        int offline = -1;
        for (int i = 0; i < numPorts.load(); ++i)
        {
            auto& p = ports[(size_t) i];
            if (p->isInput != isInput || p->name != name) continue;
            if (p->online) return i;
            if (offline < 0) offline = i;
        }
        return offline;
    }

    void Engine::openPort (Port& p)
    {
        if (p.open || ! p.online) return;
        p.error.clear();
        if (p.isInput)
        {
            p.handler = std::make_unique<InputHandler> (p);
            p.in = juce::MidiInput::openDevice (p.identifier, p.handler.get());
            if (p.in == nullptr) { p.error = TR ("busy or unavailable (another app may be using it)"); p.handler = nullptr; return; }
            p.in->start();
            p.open = true;
        }
        else
        {
            auto out = juce::MidiOutput::openDevice (p.identifier);
            if (out == nullptr) { p.error = TR ("busy or unavailable (another app may be using it)"); return; }
            const juce::SpinLock::ScopedLockType l (p.outLock);
            p.out = std::move (out);
            p.open = true;
        }
    }

    void Engine::closePort (Port& p)
    {
        if (p.isInput)
        {
            if (p.in != nullptr) p.in->stop();
            p.in = nullptr;
            p.handler = nullptr;
        }
        else
        {
            std::unique_ptr<juce::MidiOutput> old;
            {
                const juce::SpinLock::ScopedLockType l (p.outLock);
                old = std::move (p.out);
            }
            old = nullptr;
        }
        p.open = false;
    }

    void Engine::refreshPorts()
    {
        auto scan = [this] (const juce::Array<juce::MidiDeviceInfo>& list, bool isInput)
        {
            for (int i = 0; i < numPorts.load(); ++i)
                if (ports[(size_t) i]->isInput == isInput) ports[(size_t) i]->online = false;

            for (auto& d : list)
            {
                auto* p = findPort (d.identifier, isInput);
                if (p == nullptr)
                {
                    const int n = numPorts.load();
                    if (n >= maxPorts) continue;
                    ports[(size_t) n] = std::make_unique<Port>();
                    p = ports[(size_t) n].get();
                    p->identifier = d.identifier;
                    p->isInput = isInput;
                    numPorts.store (n + 1);
                }
                p->name = d.name;
                p->online = true;
            }
        };

        scan (juce::MidiInput::getAvailableDevices(), true);
        scan (juce::MidiOutput::getAvailableDevices(), false);

        for (int i = 0; i < numPorts.load(); ++i)
        {
            auto& p = *ports[(size_t) i];
            const bool want = p.online && (p.isInput || usedOutputs.contains (p.name));
            if (! want && p.open) closePort (p);
            if (want && ! p.open && p.error.isEmpty()) openPort (p);
            if (! p.online) p.error.clear();   // try again when it comes back
        }
    }

    void Engine::setUsedOutputs (const juce::StringArray& names)
    {
        if (names == usedOutputs) return;
        usedOutputs = names;
        for (int i = 0; i < numPorts.load(); ++i)
            if (! ports[(size_t) i]->isInput && usedOutputs.contains (ports[(size_t) i]->name)) ports[(size_t) i]->error.clear();
        refreshPorts();
    }

    std::vector<Engine::PortView> Engine::getPorts() const
    {
        std::vector<PortView> v;
        for (int i = 0; i < numPorts.load(); ++i)
        {
            auto& p = *ports[(size_t) i];
            v.push_back ({ i, p.name, p.identifier, p.isInput, p.online, p.open, p.error, p.lastActivity.load() });
        }
        return v;
    }

    juce::StringArray Engine::outputNames (bool onlineOnly) const
    {
        juce::StringArray s;
        for (auto& p : getPorts()) if (! p.isInput && (p.online || ! onlineOnly)) s.addIfNotAlreadyThere (p.name);
        return s;
    }

    juce::StringArray Engine::inputNames (bool onlineOnly) const
    {
        juce::StringArray s;
        for (auto& p : getPorts()) if (p.isInput && (p.online || ! onlineOnly)) s.addIfNotAlreadyThere (p.name);
        return s;
    }

    juce::String Engine::outputForInput (int inputPort) const
    {
        if (inputPort < 0 || inputPort >= numPorts.load()) return {};
        const auto& name = ports[(size_t) inputPort]->name;
        for (auto& [in, out] : captureMap) if (in == name) return out;
        return {};
    }

    // ---- Setup and commands -----------------------------------------------------------------

    void Engine::setSetup (const Setup& s, double jumpTo)
    {
        auto snap = std::make_unique<Snapshot>();
        snap->setup = s;
        snap->jumpTo = jumpTo;
        for (auto& p : s.params) snap->paramPort.push_back (findPortByName (juce::String::fromUTF8 (p.port.c_str()), false));
       #if SL1D3_SELFTEST
        if (film.on.load())   // the film's rig is made up: give every device a port of its own that "sends"
        {
            juce::StringArray names;
            snap->paramPort.clear();
            for (auto& p : s.params) { names.addIfNotAlreadyThere (p.port); snap->paramPort.push_back (maxPorts + names.indexOf (p.port)); }
        }
       #endif
        for (auto& c : s.controls)
            snap->controls.push_back ({ c.srcPort.isEmpty() ? -1 : findPortByName (c.srcPort, true), c.isNote, c.channel, c.number, c.action });
        for (auto& f : s.fastPorts)
            if (int i = findPortByName (f, false); i >= 0) snap->fastPortIndex.push_back (i);
        manualBpm.store (s.manualBpm);

        std::unique_ptr<Snapshot> old;
        {
            const juce::SpinLock::ScopedLockType l (snapshotLock);
            old = std::move (outgoing);
            if (incoming != nullptr && jumpTo < 0.0 && incoming->jumpTo >= 0.0)
                snap->jumpTo = incoming->jumpTo;   // a pending transition change must not get lost
            incoming = std::move (snap);
        }
    }

    void Engine::moveTo (double x)      { post ({ Command::move, juce::jlimit (0.0, 1.0, x) }); }
    void Engine::glide (double t)       { post ({ Command::glide, juce::jlimit (0.0, 1.0, t) }); }
    void Engine::glideOther()           { post ({ Command::glideOther, 0.0 }); }
    void Engine::throwOn()              { post ({ Command::throwOn, 0.0 }); }
    void Engine::throwOff()             { post ({ Command::throwOff, 0.0 }); }
    void Engine::resendAll()            { post ({ Command::resend, 0.0 }); }

    double Engine::effectiveBpm() const
    {
        const double b = bpmIn.load();
        return b > 0.0 ? b : manualBpm.load();
    }

    void Engine::drain (std::vector<InEvent>& out)
    {
        InEvent e;
        while (events.pop (e)) out.push_back (e);
        std::unique_ptr<Snapshot> old;
        {
            const juce::SpinLock::ScopedTryLockType l (snapshotLock);
            if (l.isLocked()) old = std::move (outgoing);
        }
    }

    // ---- Engine thread ----------------------------------------------------------------------

    bool Engine::sendBytes (int port, const uint8_t* b, int n)
    {
       #if SL1D3_SELFTEST
        if (film.on.load() && port >= maxPorts) return true;
       #endif
        if (port < 0 || port >= numPorts.load()) return false;
        auto& p = *ports[(size_t) port];
        const juce::SpinLock::ScopedTryLockType l (p.outLock);
        if (! l.isLocked() || p.out == nullptr) return false;
        for (int i = 0; i + 2 < n; i += 3)
            p.out->sendMessageNow (juce::MidiMessage (b[i], b[i + 1], b[i + 2]));
        p.lastActivity.store (nowMs());
        return true;
    }

    void Engine::doGlide (double to, double ms)
    {
        const auto& s = snapshot->setup;
        // Pressing the same pad again while it glides there: go there now.
        if (motion.isGliding() && std::abs (motion.target() - to) < 1.0e-6 && ! motion.isWaiting (ms))
        {
            motion.set (to);
            pickup.release();
            return;
        }
        const double bpm = clock.isPresent (ms) ? clock.bpm() : s.manualBpm;
        const double duration = s.glideBeats * 60000.0 / juce::jmax (20.0, bpm);
        const int q = s.quantise == Quantise::beat ? 1 : (s.quantise == Quantise::bar ? 4 : 0);
        const double start = q > 0 ? clock.nextBoundary (ms, q) : ms;
        motion.delayedGlide (to, duration, start);
        motion.tick (ms);
        pickup.release();
    }

    void Engine::handleInput (int port, const uint8_t* b, int n, double ms)
    {
        const uint8_t st = b[0];
        switch (st)
        {
            case 0xF8: clock.tick (ms); return;
            case 0xFA: clock.start (ms); return;
            case 0xFB: clock.cont(); return;
            case 0xFC: clock.stop(); return;
            default: break;
        }
        if (st >= 0xF0) return;

        const int type = st & 0xF0, ch = (st & 0x0F) + 1;
        const int d1 = n > 1 ? b[1] : 0, d2 = n > 2 ? b[2] : 0;
        const bool isCc = type == 0xB0 && n == 3;
        const bool isNoteOn = type == 0x90 && n == 3 && d2 > 0;
        const bool isNoteOff = (type == 0x80 && n == 3) || (type == 0x90 && n == 3 && d2 == 0);

        // Learned controls are handled here, at once, and do not reach anything else.
        for (auto& c : snapshot->controls)
        {
            if (c.port >= 0 && c.port != port) continue;
            if (c.channel != 0 && c.channel != ch) continue;
            if (c.number != d1) continue;
            if (c.isNote ? ! (isNoteOn || isNoteOff) : ! isCc) continue;

            const bool down = c.isNote ? isNoteOn : d2 >= 64;
            switch (c.action)
            {
                case Action::fader:
                {
                    if (c.isNote) break;
                    const double x = d2 / 127.0;
                    const double got = pickup.feed (x, motion.position());
                    hwPos.store (x);
                    if (got >= 0.0) { motion.set (got); throwActive = false; }
                    break;
                }
                case Action::glideA:     if (down) doGlide (0.0, ms); break;
                case Action::glideB:     if (down) doGlide (1.0, ms); break;
                case Action::glideOther: if (down) doGlide (motion.target() < 0.5 ? 1.0 : 0.0, ms); break;
                case Action::throwHold:
                    if (down && ! throwActive)
                    {
                        throwActive = true;
                        throwReturn = motion.target();
                        motion.glideTo (throwReturn <= 0.5 ? 1.0 : 0.0, snapshot->setup.throwMs, ms);
                        pickup.release();
                    }
                    else if (! down && throwActive)
                    {
                        throwActive = false;
                        motion.glideTo (throwReturn, snapshot->setup.throwMs, ms);
                        pickup.release();
                    }
                    break;
                case Action::nextMorph:     if (down) { InEvent e; e.type = InEvent::nextMorph; events.push (e); } break;
                case Action::previousMorph: if (down) { InEvent e; e.type = InEvent::previousMorph; events.push (e); } break;
            }
            InEvent used; used.type = InEvent::controlUsed; used.value = (int) c.action; used.port = (int16_t) port; used.ms = ms;
            events.push (used);
            return;
        }

        // Program change on the follow channel picks the transition.
        if (type == 0xC0 && snapshot->setup.followChannel == ch)
        {
            InEvent e; e.type = InEvent::selectMorph; e.value = d1; e.port = (int16_t) port; e.ms = ms;
            events.push (e);
            return;
        }

        InEvent e;
        e.type = InEvent::midi;
        e.port = (int16_t) port;
        e.size = (uint8_t) n;
        std::memcpy (e.bytes, b, (size_t) n);
        e.ms = ms;
        events.push (e);
    }

    void Engine::tick()
    {
        const double ms = nowMs();

        // New transition or edited parameters.
        {
            std::unique_ptr<Snapshot> next;
            {
                const juce::SpinLock::ScopedTryLockType l (snapshotLock);
                if (l.isLocked() && incoming != nullptr)
                {
                    next = std::move (incoming);
                    if (outgoing == nullptr) outgoing = std::move (snapshot);
                }
            }
            if (next != nullptr)
            {
                snapshot = std::move (next);
                sender.setParams (snapshot->setup.params, snapshot->paramPort);
                for (int i = 0; i < numPorts.load(); ++i) sender.setPortSpeed (i, false);
                for (int f : snapshot->fastPortIndex) sender.setPortSpeed (f, true);
                if (snapshot->jumpTo >= 0.0)
                {
                    motion.set (snapshot->jumpTo);
                    throwActive = false;
                    pickup.release();
                    sender.update (motion.position(), ms);
                    sender.assumeSent();
                }
            }
        }

        // Screen commands.
        Command c;
        while (commands.pop (c))
        {
            switch (c.type)
            {
                case Command::move:       motion.set (c.value); throwActive = false; pickup.release(); break;
                case Command::glide:      doGlide (c.value, ms); break;
                case Command::glideOther: doGlide (motion.target() < 0.5 ? 1.0 : 0.0, ms); break;
                case Command::throwOn:
                    if (! throwActive)
                    {
                        throwActive = true;
                        throwReturn = motion.target();
                        motion.glideTo (throwReturn <= 0.5 ? 1.0 : 0.0, snapshot->setup.throwMs, ms);
                        pickup.release();
                    }
                    break;
                case Command::throwOff:
                    if (throwActive) { throwActive = false; motion.glideTo (throwReturn, snapshot->setup.throwMs, ms); pickup.release(); }
                    break;
                case Command::resend: sender.resendAll(); break;
            }
        }

        // Incoming MIDI, every input.
        for (int i = 0; i < numPorts.load(); ++i)
        {
            auto& p = *ports[(size_t) i];
            if (! p.isInput) continue;
            RawIn r;
            while (p.fifo.pop (r)) handleInput (i, r.bytes, r.size, r.ms);
        }

        motion.tick (ms);
        sender.update (motion.position(), ms);
        sender.tick (ms, sink);

        // Publish for the screen.
        pos.store (motion.position());
        target.store (motion.target());
        gliding.store (motion.isGliding());
        waiting.store (motion.isWaiting (ms));
        progress.store (motion.progress());
        caught.store (pickup.isCaught());
        throwing.store (throwActive);
        bpmIn.store (clock.isPresent (ms) ? clock.bpm() : 0.0);
        clockRunning.store (clock.isRunning (ms));
        pendingCount.store (sender.pending());
        const auto& slots = sender.slots();
        for (size_t i = 0; i < (size_t) maxParams; ++i)
        {
            if (i < slots.size())
            {
                values[i].store (slots[i].target);
                if (slots[i].sent != lastSent[i]) { lastSent[i] = slots[i].sent; if (slots[i].sent >= 0) sentAt[i].store (ms); }
            }
            else values[i].store (-1);
        }
    }
}
