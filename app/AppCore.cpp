#include "AppCore.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include "Lang.h"
#include "Platform.h"

namespace swtd::sl1d3
{
    static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
    static juce::String j (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    AppCore::AppCore (juce::PropertiesFile& s) : settings (s)
    {
        juce::String error;
        const auto file = sessionFile();
        if (file.existsAsFile() && ! Session::load (file, session, error))
        {
            file.copyFileTo (file.withFileExtension (".broken.json"));
            session = {};
            juce::MessageManager::callAsync ([error]
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, TR ("Transitions could not be read"),
                    TR ("SL1D3 started with an empty setup. A copy of the old file was kept next to it.") + "\n\n" + error);
            });
        }

        engine.onPortsChanged = [this]
        {
            updateCaptureMap();
            pushSetup (-1.0);   // port numbers may have changed
            sendChangeMessage();
        };
        updateCaptureMap();
        pushSetup (session.morph().position);
        platform::setKeepAwake (session.keepAwake);
        startTimerHz (30);
    }

    AppCore::~AppCore()
    {
        stopTimer();
        session.morph().position = engine.position();
        save();
        platform::setKeepAwake (false);
    }

    juce::File AppCore::sessionFile() const
    {
        return settings.getFile().getSiblingFile ("SL1D3 Transitions.json");
    }

    void AppCore::save()
    {
        if (! session.save (sessionFile())) notify (TR ("Could not save the transitions"));
        dirty = false;
    }

    void AppCore::pushSetup (double jumpTo)
    {
        Engine::Setup s;
        s.params = session.morph().params;
        s.controls = session.controls;
        for (auto& d : session.devices) if (d.fast) s.fastPorts.add (d.outPort);
        s.glideBeats = glideBeats (session.glide);
        s.quantise = session.quantise;
        s.manualBpm = session.manualBpm;
        s.throwMs = session.throwMs;
        s.followChannel = session.followChannel;
        engine.setUsedOutputs (session.usedOutputs());
        engine.setSetup (s, jumpTo);
    }

    void AppCore::sessionChanged()
    {
        pushSetup (-1.0);
        platform::setKeepAwake (session.keepAwake);
        if (! dirty) dirtySince = nowMs();
        dirty = true;
        sendChangeMessage();
    }

    void AppCore::updateCaptureMap()
    {
        const auto outs = engine.outputNames (false);
        std::vector<std::string> outList;
        for (auto& o : outs) outList.push_back (o.toStdString());

        std::vector<std::pair<juce::String, juce::String>> map;
        for (auto& in : engine.inputNames (false))
        {
            juce::String out;
            // A device set by hand wins.
            for (auto& d : session.devices) if (d.captureFrom == in) out = d.outPort;
            if (out.isEmpty())
            {
                const int m = matchOutputForInput (in.toStdString(), outList);
                if (m >= 0)
                {
                    const auto* d = session.findDevice (outs[m]);
                    if (d == nullptr || d->captureFrom.isEmpty()) out = outs[m];   // "-" = never
                }
            }
            if (out.isNotEmpty()) map.push_back ({ in, out });
        }
        engine.setCaptureMap (map);
    }

    // ---- Transitions ----------------------------------------------------------------------

    void AppCore::selectMorph (int index)
    {
        index = juce::jlimit (0, (int) session.morphs.size() - 1, index);
        if (capture.isActive()) cancelCapture();
        session.morph().position = engine.position();
        session.current = index;
        pushSetup (session.morph().position);
        if (! dirty) dirtySince = nowMs();
        dirty = true;
        sendChangeMessage();
    }

    void AppCore::addMorph()
    {
        session.morph().position = engine.position();
        Morph m;
        m.name = TRF ("Transition {0}", (int) session.morphs.size() + 1);
        // Same devices and controls as the current one, values to be captured.
        session.morphs.push_back (m);
        selectMorph ((int) session.morphs.size() - 1);
    }

    void AppCore::duplicateMorph (int index)
    {
        if (index < 0 || index >= (int) session.morphs.size()) return;
        session.morph().position = engine.position();
        auto copy = session.morphs[(size_t) index];
        copy.name = TRF ("{0} copy", copy.name);
        session.morphs.insert (session.morphs.begin() + index + 1, copy);
        selectMorph (index + 1);
    }

    void AppCore::removeMorph (int index)
    {
        if (index < 0 || index >= (int) session.morphs.size()) return;
        session.morphs.erase (session.morphs.begin() + index);
        if (session.morphs.empty()) session.morphs.push_back ({});
        session.current = juce::jlimit (0, (int) session.morphs.size() - 1, session.current > index ? session.current - 1 : session.current);
        pushSetup (session.morph().position);
        sessionChanged();
    }

    void AppCore::moveMorph (int index, int delta)
    {
        const int to = index + delta;
        if (index < 0 || to < 0 || index >= (int) session.morphs.size() || to >= (int) session.morphs.size()) return;
        std::swap (session.morphs[(size_t) index], session.morphs[(size_t) to]);
        if (session.current == index) session.current = to;
        else if (session.current == to) session.current = index;
        sessionChanged();
    }

    // ---- Parameters -----------------------------------------------------------------------

    juce::StringArray AppCore::outputChoices() const
    {
        auto s = engine.outputNames (true);
        for (auto& u : session.usedOutputs()) s.addIfNotAlreadyThere (u);
        return s;
    }

    void AppCore::addParam()
    {
        auto& m = session.morph();
        if ((int) m.params.size() >= maxParams) { notify (TRF ("A transition can hold up to {0} parameters", maxParams)); return; }
        Param p;
        if (! m.params.empty())
        {
            p.port = m.params.back().port;
            p.channel = m.params.back().channel;
            p.number = juce::jlimit (0, 127, m.params.back().number + 1);
        }
        else if (auto outs = outputChoices(); ! outs.isEmpty())
            p.port = outs[0].toStdString();
        if (auto* d = session.findDevice (j (p.port)); d != nullptr && m.params.empty()) p.channel = d->channel;
        // Start where the fader is: no jump when the row appears.
        p.a = 0; p.b = 127;
        m.params.push_back (p);
        sessionChanged();
    }

    void AppCore::removeParam (int index)
    {
        auto& ps = session.morph().params;
        if (index < 0 || index >= (int) ps.size()) return;
        ps.erase (ps.begin() + index);
        sessionChanged();
    }

    // ---- Capture --------------------------------------------------------------------------

    void AppCore::beginCapture (Side s)
    {
        learning.reset();
        learnMode = false;
        capture.begin (s);
        lastCaptureCount = 0;
        sendChangeMessage();
    }

    int AppCore::finishCapture()
    {
        if (! capture.isActive()) return 0;
        const Side side = capture.getSide();
        const int touched = capture.numTouched();
        const int added = capture.apply (session.morph().params, (size_t) maxParams);
        // The synths are now at the captured scene: put the fader there without sending.
        session.morph().position = side == Side::a ? 0.0 : 1.0;
        pushSetup (session.morph().position);
        if (! dirty) dirtySince = nowMs();
        dirty = true;
        const auto& m = session.morph();
        if (touched == 0) notify (TR ("Nothing captured: no knob moves came in from your synths"));
        else notify (TRF ("{0}: {1} captured, {2} new", side == Side::a ? m.nameA : m.nameB, touched, added));
        sendChangeMessage();
        return added;
    }

    void AppCore::cancelCapture()
    {
        capture.cancel();
        sendChangeMessage();
    }

    // ---- MIDI learn -----------------------------------------------------------------------

    void AppCore::armLearn (Action a)
    {
        learning = a;
        sendChangeMessage();
    }

    void AppCore::forget (Action a)
    {
        auto& c = session.controls;
        c.erase (std::remove_if (c.begin(), c.end(), [a] (const Control& x) { return x.action == a; }), c.end());
        sessionChanged();
    }

    const Control* AppCore::controlFor (Action a) const
    {
        for (auto& c : session.controls) if (c.action == a) return &c;
        return nullptr;
    }

    juce::String AppCore::controlText (Action a) const
    {
        auto* c = controlFor (a);
        if (c == nullptr) return {};
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        juce::String t = c->isNote ? juce::String (names[c->number % 12]) + juce::String (c->number / 12 - 2)
                                   : "CC " + juce::String (c->number);
        if (c->channel > 0) t << " / " << TR ("Ch") << " " << c->channel;
        return t;
    }

    // ---- Files ----------------------------------------------------------------------------

    bool AppCore::exportTo (const juce::File& f)
    {
        session.morph().position = engine.position();
        return session.save (f);
    }

    bool AppCore::importFrom (const juce::File& f, juce::String& error)
    {
        Session s;
        if (! Session::load (f, s, error)) return false;
        if (capture.isActive()) capture.cancel();
        session = std::move (s);
        updateCaptureMap();
        pushSetup (session.morph().position);
        sessionChanged();
        return true;
    }

    int AppCore::importBr41nrod (const juce::File& f, juce::String& error)
    {
        const int n = session.importBr41nrod (f, error);
        if (n >= 0)
        {
            pushSetup (session.morph().position);
            sessionChanged();
        }
        return n;
    }

    std::vector<AppCore::DeviceStatus> AppCore::deviceStatus() const
    {
        std::vector<DeviceStatus> out;
        const auto ports = engine.getPorts();
        for (auto& name : session.usedOutputs())
        {
            DeviceStatus d;
            d.name = name;
            for (auto& p : ports)
                if (! p.isInput && p.name == name)
                {
                    d.online = d.online || p.online;
                    d.open = d.open || p.open;
                    if (p.error.isNotEmpty()) d.error = p.error;
                    d.lastMs = juce::jmax (d.lastMs, p.lastActivityMs);
                }
            for (auto& p : session.morph().params) d.params += j (p.port) == name ? 1 : 0;
           #if SL1D3_SELFTEST
            if (juce::SystemStats::getEnvironmentVariable ("SL1D3_DEMO", {}).isNotEmpty())   // screenshots and the film
            {
                d.online = d.open = true;
                d.error.clear();
                const auto& ps = session.morph().params;
                for (int i = 0; i < (int) ps.size(); ++i) if (j (ps[(size_t) i].port) == name) d.lastMs = juce::jmax (d.lastMs, engine.paramSentMs (i));
            }
           #endif
            out.push_back (d);
        }
        return out;
    }

    // ---- Message thread tick --------------------------------------------------------------

    void AppCore::timerCallback()
    {
        scratch.clear();
        engine.drain (scratch);
        bool changed = false;

        for (auto& e : scratch)
        {
            switch (e.type)
            {
                case Engine::InEvent::selectMorph:
                    if (e.value < (int) session.morphs.size()) selectMorph (e.value);
                    break;
                case Engine::InEvent::nextMorph:
                    if (session.current + 1 < (int) session.morphs.size()) selectMorph (session.current + 1);
                    break;
                case Engine::InEvent::previousMorph:
                    if (session.current > 0) selectMorph (session.current - 1);
                    break;
                case Engine::InEvent::controlUsed:
                    controlUsed[(size_t) juce::jlimit (0, numActions - 1, e.value)] = e.ms;
                    break;
                case Engine::InEvent::midi:
                {
                    const int type = e.bytes[0] & 0xF0;
                    if (learning.has_value() && e.size == 3)
                    {
                        const bool note = type == 0x90 && e.bytes[2] > 0;
                        const bool cc = type == 0xB0;
                        const bool faderNeedsCc = *learning == Action::fader;
                        if (cc || (note && ! faderNeedsCc))
                        {
                            Control c;
                            c.action = *learning;
                            c.isNote = note;
                            c.channel = (e.bytes[0] & 0x0F) + 1;
                            c.number = e.bytes[1];
                            const auto ports = engine.getPorts();
                            if (e.port >= 0 && e.port < (int) ports.size()) c.srcPort = ports[(size_t) e.port].name;
                            auto& list = session.controls;
                            // One MIDI control does one job; one job has one control.
                            list.erase (std::remove_if (list.begin(), list.end(), [&] (const Control& x)
                            {
                                return x.action == c.action
                                    || (x.isNote == c.isNote && x.number == c.number && x.channel == c.channel && x.srcPort == c.srcPort);
                            }), list.end());
                            list.push_back (c);
                            notify (TRF ("{0} now listens to {1}", actionName (c.action), controlText (c.action)));
                            learning.reset();
                            learnMode = false;
                            sessionChanged();
                        }
                        break;
                    }
                    if (capture.isActive())
                    {
                        const auto out = engine.outputForInput (e.port);
                        if (out.isNotEmpty()) capture.feed (out.toStdString(), e.bytes, e.size);
                    }
                    break;
                }
            }
        }

        if (capture.isActive() && capture.numTouched() != lastCaptureCount)
        {
            lastCaptureCount = capture.numTouched();
            changed = true;
        }

        if (dirty && nowMs() - dirtySince > 1500.0)
        {
            session.morph().position = engine.position();
            save();
        }
        if (changed) sendChangeMessage();
    }
}
