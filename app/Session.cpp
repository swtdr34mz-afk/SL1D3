#include "Session.h"

#include "Lang.h"

namespace swtd::sl1d3
{
    juce::String actionName (Action a)
    {
        switch (a)
        {
            case Action::fader:         return TR ("Crossfader");
            case Action::glideA:        return TR ("Glide to A");
            case Action::glideB:        return TR ("Glide to B");
            case Action::glideOther:    return TR ("Glide to the other side");
            case Action::throwHold:     return TR ("Throw (hold)");
            case Action::nextMorph:     return TR ("Next transition");
            case Action::previousMorph: return TR ("Previous transition");
        }
        return {};
    }

    double glideBeats (int i)
    {
        // Cut, 1 beat, 2 beats, 1 bar, 2 bars, 4 bars, 8 bars, 16 bars
        static const double beats[numGlides] = { 0, 1, 2, 4, 8, 16, 32, 64 };
        return beats[juce::jlimit (0, numGlides - 1, i)];
    }

    juce::String glideName (int i)
    {
        switch (juce::jlimit (0, numGlides - 1, i))
        {
            case 0: return TR ("Cut");
            case 1: return TR ("1 beat");
            case 2: return TR ("2 beats");
            case 3: return TR ("1 bar");
            case 4: return TR ("2 bars");
            case 5: return TR ("4 bars");
            case 6: return TR ("8 bars");
            default: return TR ("16 bars");
        }
    }

    DeviceOptions& Session::device (const juce::String& outPort)
    {
        for (auto& d : devices) if (d.outPort == outPort) return d;
        devices.push_back ({});
        devices.back().outPort = outPort;
        return devices.back();
    }

    const DeviceOptions* Session::findDevice (const juce::String& outPort) const
    {
        for (auto& d : devices) if (d.outPort == outPort) return &d;
        return nullptr;
    }

    juce::StringArray Session::usedOutputs() const
    {
        juce::StringArray s;
        for (auto& m : morphs)
            for (auto& p : m.params)
                if (! p.port.empty()) s.addIfNotAlreadyThere (juce::String::fromUTF8 (p.port.c_str()));
        return s;
    }

    // ---------------------------------------------------------------------------------------

    namespace
    {
        juce::var obj() { return juce::var (new juce::DynamicObject()); }
        void set (juce::var& o, const char* key, const juce::var& v) { o.getDynamicObject()->setProperty (key, v); }
        juce::var get (const juce::var& o, const char* key) { return o.getProperty (key, {}); }
        int geti (const juce::var& o, const char* key, int def) { auto v = get (o, key); return v.isVoid() ? def : (int) v; }
        double getd (const juce::var& o, const char* key, double def) { auto v = get (o, key); return v.isVoid() ? def : (double) v; }
        bool getb (const juce::var& o, const char* key, bool def) { auto v = get (o, key); return v.isVoid() ? def : (bool) v; }
        juce::String gets (const juce::var& o, const char* key, const juce::String& def = {}) { auto v = get (o, key); return v.isVoid() ? def : v.toString(); }
        std::string std8 (const juce::String& s) { return s.toStdString(); }
        juce::String jstr (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

        template <typename T, typename F> juce::var arr (const std::vector<T>& v, F f) { juce::Array<juce::var> a; for (auto& x : v) a.add (f (x)); return a; }
        template <typename T, typename F> std::vector<T> unarr (const juce::var& v, F f)
        {
            std::vector<T> out;
            if (auto* a = v.getArray()) for (auto& x : *a) out.push_back (f (x));
            return out;
        }

        juce::var paramToVar (const Param& p)
        {
            auto o = obj();
            set (o, "port", jstr (p.port)); set (o, "channel", p.channel); set (o, "kind", (int) p.kind);
            set (o, "number", p.number); set (o, "name", jstr (p.name)); set (o, "a", p.a); set (o, "b", p.b);
            set (o, "curve", (int) p.curve); set (o, "from", (double) p.from); set (o, "to", (double) p.to);
            set (o, "enabled", p.enabled);
            return o;
        }

        Param paramFromVar (const juce::var& o)
        {
            Param p;
            p.port = std8 (gets (o, "port"));
            p.channel = juce::jlimit (1, 16, geti (o, "channel", 1));
            p.kind = (Kind) juce::jlimit (0, numKinds - 1, geti (o, "kind", 0));
            p.number = juce::jlimit (0, p.kind == Kind::nrpn ? 16383 : (p.kind == Kind::cc14 ? 31 : 127), geti (o, "number", 74));
            p.name = std8 (gets (o, "name"));
            p.a = juce::jlimit (0, maxValue (p.kind), geti (o, "a", 0));
            p.b = juce::jlimit (0, maxValue (p.kind), geti (o, "b", maxValue (p.kind)));
            p.curve = (Curve) juce::jlimit (0, numCurves - 1, geti (o, "curve", 0));
            p.from = (float) juce::jlimit (0.0, 1.0, getd (o, "from", 0.0));
            p.to = (float) juce::jlimit (0.0, 1.0, getd (o, "to", 1.0));
            p.enabled = getb (o, "enabled", true);
            return p;
        }
    }

    juce::var Session::toVar() const
    {
        auto root = obj();
        set (root, "format", "swtd.sl1d3.session");
        set (root, "version", 1);
        set (root, "current", current);
        set (root, "glide", glide);
        set (root, "quantise", (int) quantise);
        set (root, "manualBpm", manualBpm);
        set (root, "throwMs", throwMs);
        set (root, "followChannel", followChannel);
        set (root, "keepAwake", keepAwake);

        set (root, "transitions", arr (morphs, [] (const Morph& m)
        {
            auto o = obj();
            set (o, "name", m.name); set (o, "nameA", m.nameA); set (o, "nameB", m.nameB);
            set (o, "position", m.position);
            set (o, "params", arr (m.params, paramToVar));
            return o;
        }));

        set (root, "controls", arr (controls, [] (const Control& c)
        {
            auto o = obj();
            set (o, "src", c.srcPort); set (o, "isNote", c.isNote); set (o, "channel", c.channel);
            set (o, "number", c.number); set (o, "action", (int) c.action);
            return o;
        }));

        set (root, "devices", arr (devices, [] (const DeviceOptions& d)
        {
            auto o = obj();
            set (o, "port", d.outPort); set (o, "captureFrom", d.captureFrom); set (o, "fast", d.fast); set (o, "channel", d.channel);
            return o;
        }));
        return root;
    }

    Session Session::fromVar (const juce::var& v)
    {
        Session s;
        s.morphs = unarr<Morph> (get (v, "transitions"), [] (const juce::var& o)
        {
            Morph m;
            m.name = gets (o, "name", m.name);
            m.nameA = gets (o, "nameA", m.nameA);
            m.nameB = gets (o, "nameB", m.nameB);
            m.position = juce::jlimit (0.0, 1.0, getd (o, "position", 0.0));
            m.params = unarr<Param> (get (o, "params"), paramFromVar);
            if (m.params.size() > (size_t) maxParams) m.params.resize ((size_t) maxParams);
            return m;
        });
        if (s.morphs.empty()) s.morphs.push_back ({});
        s.current = juce::jlimit (0, (int) s.morphs.size() - 1, geti (v, "current", 0));
        s.glide = juce::jlimit (0, numGlides - 1, geti (v, "glide", 3));
        s.quantise = (Quantise) juce::jlimit (0, 2, geti (v, "quantise", 0));
        s.manualBpm = juce::jlimit (30.0, 300.0, getd (v, "manualBpm", 120.0));
        s.throwMs = juce::jlimit (0, 2000, geti (v, "throwMs", 60));
        s.followChannel = juce::jlimit (0, 16, geti (v, "followChannel", 0));
        s.keepAwake = getb (v, "keepAwake", true);

        s.controls = unarr<Control> (get (v, "controls"), [] (const juce::var& o)
        {
            Control c;
            c.srcPort = gets (o, "src");
            c.isNote = getb (o, "isNote", false);
            c.channel = juce::jlimit (0, 16, geti (o, "channel", 0));
            c.number = juce::jlimit (0, 127, geti (o, "number", 0));
            c.action = (Action) juce::jlimit (0, numActions - 1, geti (o, "action", 0));
            return c;
        });

        s.devices = unarr<DeviceOptions> (get (v, "devices"), [] (const juce::var& o)
        {
            DeviceOptions d;
            d.outPort = gets (o, "port");
            d.captureFrom = gets (o, "captureFrom");
            d.fast = getb (o, "fast", false);
            d.channel = juce::jlimit (1, 16, geti (o, "channel", 1));
            return d;
        });
        return s;
    }

    bool Session::save (const juce::File& f) const
    {
        f.getParentDirectory().createDirectory();
        // Write next to it first, then swap: a crash while saving never leaves a half file.
        auto tmp = f.getSiblingFile (f.getFileName() + ".tmp");
        if (! tmp.replaceWithText (juce::JSON::toString (toVar(), false))) return false;
        return tmp.moveFileTo (f);
    }

    bool Session::load (const juce::File& f, Session& out, juce::String& error)
    {
        if (! f.existsAsFile()) { error = TR ("File not found"); return false; }
        juce::var v;
        const auto r = juce::JSON::parse (f.loadFileAsString(), v);
        if (r.failed()) { error = r.getErrorMessage(); return false; }
        if (gets (v, "format") != "swtd.sl1d3.session") { error = TR ("This is not an SL1D3 file."); return false; }
        out = fromVar (v);
        return true;
    }

    int Session::importBr41nrod (const juce::File& f, juce::String& error)
    {
        juce::var v;
        const auto r = juce::JSON::parse (f.loadFileAsString(), v);
        if (r.failed()) { error = r.getErrorMessage(); return -1; }
        if (gets (v, "format") != "swtd.br41nrod.session") { error = TR ("This is not a BR41NROD setlist."); return -1; }

        if (auto* a = get (v, "devices").getArray())
            for (auto& d : *a)
                if (auto port = gets (d, "port"); port.isNotEmpty())
                    device (port).channel = juce::jlimit (1, 16, geti (d, "channel", 1));

        int added = 0;
        if (auto* a = get (v, "songs").getArray())
            for (auto& song : *a)
            {
                const auto name = gets (song, "name").trim();
                if (name.isEmpty()) continue;
                bool exists = false;
                for (auto& m : morphs) exists = exists || m.name == name;
                if (exists) continue;
                Morph m;
                m.name = name;
                // A fresh setup starts with one empty transition: replace it instead of keeping it.
                if (morphs.size() == 1 && morphs[0].params.empty() && morphs[0].name == Morph {}.name && added == 0)
                    morphs.clear();
                morphs.push_back (m);
                ++added;
            }
        if (morphs.empty()) morphs.push_back ({});
        current = juce::jlimit (0, (int) morphs.size() - 1, current);
        return added;
    }
}
