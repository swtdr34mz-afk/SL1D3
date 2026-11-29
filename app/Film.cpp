// Test builds only: made-up rigs for screenshots, and the demo film (the app films itself, frame by frame).
//
//   SL1D3_DEMO=gig|ambient|setlist|main|glide|capture|empty  SL1D3_SNAPSHOT=out.png   one screenshot
//   SL1D3_DEMO=film SL1D3_FILM=dir                                                  dir/f00000.jpg ..., dir/meters.csv
//
// The film: one minute, 32 bars at 128 BPM, 30 fps. tools/music.py makes the sound from meters.csv
// (the fader position every frame), tools/edit_film.py cuts the video.

#include "MainComponent.h"

#if SL1D3_SELFTEST

namespace swtd::sl1d3
{
    static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

    namespace
    {
        struct Rig
        {
            Session s;
            Morph& add (const char* name, const char* a, const char* b) { Morph m; m.name = juce::String::fromUTF8 (name); m.nameA = a; m.nameB = b; s.morphs.push_back (m); return s.morphs.back(); }
            static void p (Morph& m, const char* port, int ch, int cc, int a, int b, Curve c = Curve::linear, float from = 0.0f, float to = 1.0f,
                           const char* name = "", Kind k = Kind::cc)
            {
                Param x; x.port = port; x.channel = ch; x.number = cc; x.a = a; x.b = b; x.curve = c; x.from = from; x.to = to; x.name = name; x.kind = k;
                m.params.push_back (x);
            }
            void control (Action a, bool note, int number, int ch, const char* port)
            {
                Control c; c.action = a; c.isNote = note; c.number = number; c.channel = ch; c.srcPort = port; s.controls.push_back (c);
            }
        };

        void breakToDrop (Morph& m)
        {
            Rig::p (m, "Peak", 1, 74, 22, 118, Curve::smooth, 0.0f, 1.0f, "Filter cutoff");
            Rig::p (m, "Peak", 1, 71, 90, 34, Curve::linear, 0.0f, 0.6f, "Resonance");
            Rig::p (m, "Peak", 1, 91, 100, 18, Curve::early, 0.0f, 0.5f, "Reverb send");
            Rig::p (m, "Hydrasynth", 2, 74, 30, 127, Curve::late, 0.0f, 1.0f, "Filter 1");
            Rig::p (m, "Hydrasynth", 2, 1100, 2000, 14000, Curve::smooth, 0.25f, 1.0f, "Wavescan", Kind::nrpn);
            Rig::p (m, "Digitakt", 10, 7, 0, 120, Curve::linear, 0.75f, 1.0f, "Kick level");
            Rig::p (m, "Digitakt", 10, 75, 12, 86, Curve::jump, 0.9f, 0.9f, "Hat decay");
            Rig::p (m, "Digitakt", 9, 23, 0, 127, Curve::linear, 0.5f, 1.0f, "Delay feedback");
        }
    }

    // ---- The rigs ---------------------------------------------------------------------------

    static Session demoRig (const juce::String& scene)
    {
        Rig r;
        r.s.morphs.clear();
        r.s.morphs.reserve (16);

        if (scene == "gig")
        {
            // A techno live set: four boxes, the third track's break going into its drop over 8 bars.
            auto& a = r.add ("Warehouse intro", "INTRO", "GROOVE");
            Rig::p (a, "Analog Rytm MKII", 1, 7, 40, 110, Curve::linear, 0.5f, 1.0f, "Kick level");
            r.add ("Acid line", "SQUELCH", "SCREAM");
            auto& m = r.add ("Tunnel - break to drop", "BREAK", "DROP");
            Rig::p (m, "Peak", 1, 74, 18, 120, Curve::smooth, 0.0f, 1.0f, "Filter cutoff");
            Rig::p (m, "Peak", 1, 91, 110, 22, Curve::early, 0.0f, 0.5f, "Reverb send");
            Rig::p (m, "Peak", 1, 75, 90, 40, Curve::linear, 0.0f, 1.0f, "Amp decay");
            Rig::p (m, "Digitone", 3, 23, 20, 108, Curve::late, 0.0f, 1.0f, "Filter freq");
            Rig::p (m, "Digitone", 3, 84, 120, 30, Curve::linear, 0.0f, 0.7f, "Delay send");
            Rig::p (m, "Analog Rytm MKII", 1, 7, 0, 118, Curve::linear, 0.8f, 1.0f, "Kick level");
            Rig::p (m, "Analog Rytm MKII", 4, 7, 30, 104, Curve::linear, 0.4f, 1.0f, "Clap level");
            Rig::p (m, "Analog Rytm MKII", 1, 520, 2000, 16000, Curve::smooth, 0.0f, 1.0f, "Perf macro", Kind::nrpn);
            Rig::p (m, "TB-03", 2, 74, 35, 96, Curve::smooth, 0.3f, 1.0f, "Cutoff");
            Rig::p (m, "TB-03", 2, 92, 0, 127, Curve::jump, 0.95f, 0.95f, "Distortion on");
            r.add ("Drop to breakdown", "DROP", "BREAKDOWN");
            r.add ("Last tune", "PEAK", "OUTRO");
            r.s.current = 2;
            r.s.glide = 6;
            r.s.quantise = Quantise::bar;
            r.control (Action::fader, false, 1, 16, "Launch Control XL");
            r.control (Action::glideA, true, 41, 16, "Launch Control XL");
            r.control (Action::glideB, true, 42, 16, "Launch Control XL");
            r.control (Action::throwHold, true, 43, 16, "Launch Control XL");
        }
        else if (scene == "ambient")
        {
            // An ambient jam without clock: the dry pads wash into a huge reverb over 16 bars,
            // the hardware fader has to catch up after the glide.
            auto& m = r.add ("Tide - dry to wash", "DRY", "WASH");
            Rig::p (m, "OB-6", 1, 74, 70, 44, Curve::smooth, 0.0f, 1.0f, "Cutoff");
            Rig::p (m, "OB-6", 1, 73, 10, 96, Curve::early, 0.0f, 0.6f, "Attack");
            Rig::p (m, "OB-6", 1, 72, 40, 120, Curve::linear, 0.0f, 1.0f, "Release");
            Rig::p (m, "Juno-X", 2, 93, 0, 127, Curve::linear, 0.0f, 0.5f, "Chorus");
            Rig::p (m, "Juno-X", 2, 7, 110, 70, Curve::smooth, 0.4f, 1.0f, "Volume");
            Rig::p (m, "BigSky", 16, 15, 20, 115, Curve::late, 0.0f, 1.0f, "Reverb mix");
            Rig::p (m, "BigSky", 16, 16, 40, 127, Curve::smooth, 0.2f, 1.0f, "Decay");
            Rig::p (m, "Microcosm", 5, 9, 30, 100, Curve::linear, 0.5f, 1.0f, "Loop level");
            r.add ("Tide - wash to drone", "WASH", "DRONE");
            r.add ("Ember", "SPARSE", "FULL");
            r.s.current = 0;
            r.s.glide = 7;
            r.s.quantise = Quantise::now;
            r.s.manualBpm = 84;
            r.control (Action::fader, false, 14, 16, "nanoKONTROL2");
            r.control (Action::glideA, false, 43, 16, "nanoKONTROL2");
            r.control (Action::glideB, false, 44, 16, "nanoKONTROL2");
        }
        else if (scene == "setlist")
        {
            // A band set from BR41NROD: one transition per song, capturing the chorus of song 5.
            const char* songs[][3] = { { "Nightdrive", "VERSE", "CHORUS" }, { "Glass City", "INTRO", "DROP" }, { "Neon Rain", "VERSE", "CHORUS" },
                                       { "Static Hearts", "VERSE", "CHORUS" }, { "Low Orbit", "VERSE", "CHORUS" }, { "Tidal", "BRIDGE", "OUTRO" },
                                       { "Paper Moons", "VERSE", "CHORUS" }, { "Afterglow", "INTRO", "FULL" }, { "Home", "QUIET", "LOUD" } };
            for (auto& s : songs) r.add (s[0], s[1], s[2]);
            auto& m = r.s.morphs[4];
            Rig::p (m, "Prophet Rev2", 1, 74, 46, 92, Curve::smooth, 0.0f, 1.0f, "Pad cutoff");
            Rig::p (m, "Prophet Rev2", 1, 7, 90, 118, Curve::linear, 0.0f, 1.0f, "Pad level");
            Rig::p (m, "Minilogue XD", 2, 43, 30, 88, Curve::late, 0.0f, 1.0f, "Lead cutoff");
            Rig::p (m, "Minilogue XD", 2, 29, 70, 20, Curve::linear, 0.0f, 0.8f, "Delay time");
            Rig::p (m, "TR-8S", 10, 91, 80, 30, Curve::early, 0.0f, 0.6f, "Reverb level");
            Rig::p (m, "TR-8S", 10, 24, 60, 110, Curve::linear, 0.5f, 1.0f, "Kick level");
            r.s.current = 4;
            r.s.glide = 3;
            r.s.quantise = Quantise::beat;
            r.s.followChannel = 16;
            r.s.device ("Prophet Rev2").channel = 1;
            r.control (Action::glideB, true, 36, 10, "BR41NROD Remote");
        }
        else
        {
            r.add ("Intro to Groove", "INTRO", "GROOVE");
            breakToDrop (r.add ("Break to Drop", "BREAK", "DROP"));
            auto& c = r.add ("Drop to Outro", "DROP", "OUTRO");
            Rig::p (c, "Peak", 1, 74, 118, 40, Curve::smooth, 0.0f, 1.0f, "Filter cutoff");
            Rig::p (c, "Peak", 1, 91, 18, 110, Curve::late, 0.0f, 1.0f, "Reverb send");
            Rig::p (c, "Digitakt", 10, 7, 120, 0, Curve::linear, 0.0f, 0.5f, "Kick level");
            Rig::p (c, "Hydrasynth", 2, 74, 127, 50, Curve::early, 0.0f, 1.0f, "Filter 1");
            auto& d = r.add ("Ambient bridge", "DRY", "WASH");
            Rig::p (d, "Peak", 1, 91, 20, 127, Curve::smooth, 0.0f, 1.0f, "Reverb send");
            Rig::p (d, "Hydrasynth", 2, 93, 10, 100, Curve::linear, 0.0f, 1.0f, "Chorus");
            r.s.current = 1;
            r.s.glide = 5;
            r.s.quantise = Quantise::bar;
            r.control (Action::glideB, true, 36, 1, "nanoKONTROL2");
            r.control (Action::glideA, true, 37, 1, "nanoKONTROL2");
            if (scene != "film") r.control (Action::fader, false, 0, 1, "nanoKONTROL2");
        }
        return r.s;
    }

    void MainComponent::runDemo()
    {
        const auto scene = juce::SystemStats::getEnvironmentVariable ("SL1D3_DEMO", {});
        if (scene.isEmpty()) return;
        if (scene == "film") { if (demoStep == 0) { demoStep = 1; filmStart(); } return; }
        const double t = nowMs() - demoStart;
        auto& e = core.engine;

        if (demoStep == 0)
        {
            demoStep = 1;
            core.session = demoRig (scene);
            core.sessionChanged();
            core.selectMorph (core.session.current);

            if (scene == "gig")
            {
                e.film.on = true; e.film.bpm = 130.0; e.film.running = true;
                e.film.gliding = true; e.film.target = 1.0; e.film.progress = 0.62;
                core.setSetupAgain();
                e.moveTo (0.62);
                core.flashControl (Action::glideB);
            }
            else if (scene == "ambient")
            {
                e.film.on = true; e.film.bpm = 0.0; e.film.caught = false; e.film.hw = 0.17;
                core.setSetupAgain();
                e.moveTo (0.46);
            }
            else if (scene == "setlist")
            {
                e.film.on = true; e.film.bpm = 112.0; e.film.running = false;
                core.setSetupAgain();
                e.moveTo (0.0);
                core.beginCapture (Side::b);
                const uint8_t msgs[][3] = { { 0xB0, 74, 60 }, { 0xB0, 74, 92 }, { 0xB0, 7, 118 }, { 0xB1, 43, 88 }, { 0xB9, 91, 30 }, { 0xB9, 24, 110 }, { 0xB1, 29, 20 } };
                const char* ports[] = { "Prophet Rev2", "Prophet Rev2", "Prophet Rev2", "Minilogue XD", "TR-8S", "TR-8S", "Minilogue XD" };
                for (int i = 0; i < 7; ++i) core.capture.feed (ports[i], msgs[i], 3);
                core.notify (TRN (9, "{0} transition added from the setlist (one per song)", "{0} transitions added from the setlist (one per song)"));
            }
            else
            {
                e.moveTo (scene == "capture" ? 0.0 : 0.38);
                if (scene == "glide") e.glide (1.0);
                if (scene == "capture") core.beginCapture (Side::b);
                if (scene == "empty") { core.session.morph().params.clear(); core.sessionChanged(); }
            }
        }

        if (scene == "check") { runCheck (t); return; }

        if (snapshotPath.isNotEmpty() && t > 1800.0 && demoStep == 1)
        {
            demoStep = 2;
            const float sc = juce::jmax (1.0f, juce::SystemStats::getEnvironmentVariable ("SL1D3_SNAPSHOT_SCALE", "1").getFloatValue());
            auto img = createComponentSnapshot (getLocalBounds(), true, sc);
            juce::File f (snapshotPath);
            f.deleteFile();
            juce::FileOutputStream out (f);
            juce::PNGImageFormat().writeImageToStream (img, out);
            out.flush();
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }
    }

    // ---- The film ---------------------------------------------------------------------------

    namespace film
    {
        constexpr double bpm = 128.0, fps = 30.0;
        constexpr double framesPerBeat = fps * 60.0 / bpm;
        constexpr int frames = (int) (128 * framesPerBeat + 0.5);   // 32 bars
        constexpr float scale = 3.0f;

        double smooth (double t) { t = juce::jlimit (0.0, 1.0, t); return t * t * (3.0 - 2.0 * t); }

        // Hand moves: (beat, target, beats it takes)
        struct Move { double beat, to, len; };
        const Move moves[] = {
            { 0.0, 1.0, 0.25 }, { 2.0, 0.0, 0.25 }, { 3.0, 1.0, 0.25 }, { 4.0, 0.0, 0.5 }, { 6.0, 1.0, 0.25 },   // the cold open: slammed
            { 12.0, 0.0, 0.0 },                                                                               // the break
            { 32.0, 1.0, 16.0 },                                                                              // pad B, 4 bars
            { 64.0, 0.0, 0.06 }, { 66.0, 1.0, 0.06 }, { 70.0, 0.0, 0.06 }, { 71.0, 1.0, 0.06 },              // throws
            { 72.0, 0.55, 1.6 }, { 74.0, 0.85, 1.4 }, { 76.0, 0.35, 1.6 }, { 78.0, 1.0, 1.6 },              // by hand
            { 83.0, 0.62, 0.8 },                                                                              // on screen
            { 86.0, 1.0, 1.8 },                                                                               // the hardware fader took over
            { 96.0, 0.0, 16.0 },                                                                              // pad A, 4 bars
            { 112.0, 1.0, 0.0 },                                                                              // cut
        };

        double position (double beat)
        {
            double pos = 1.0, from = 1.0;
            for (auto& m : moves)
            {
                if (beat < m.beat) break;
                from = pos;
                const double t = m.len <= 0.0 ? 1.0 : (beat - m.beat) / m.len;
                pos = from + (m.to - from) * (m.len >= 8.0 ? juce::jlimit (0.0, 1.0, t) : smooth (t));
                if (t < 1.0) return pos;
                pos = m.to;
            }
            return pos;
        }

        bool inGlide (double beat, double& target, double& progress)
        {
            for (auto& m : moves)
                if (m.len >= 8.0 && beat >= m.beat && beat < m.beat + m.len) { target = m.to; progress = (beat - m.beat) / m.len; return true; }
            return false;
        }
    }

    void MainComponent::filmStart()
    {
        filmDir = juce::File (juce::SystemStats::getEnvironmentVariable ("SL1D3_FILM", "film"));
        filmDir.createDirectory();
        auto& e = core.engine;
        e.film.on = true;
        e.film.bpm = film::bpm;
        e.film.running = true;
        core.session = demoRig ("film");
        core.sessionChanged();
        core.selectMorph (1);
        filmMeters = std::make_unique<juce::FileOutputStream> (filmDir.getChildFile ("meters.csv"));
        filmMeters->setPosition (0);
        filmMeters->truncate();
        *filmMeters << "frame,beat,pos,gliding,progress,throwing\n";
        filmFrame = -1;
        filmTimer.callback = [this] { filmTick(); };
        filmTimer.startTimer (20);
    }

    void MainComponent::filmSetState (int f)
    {
        auto& e = core.engine;
        const double beat = f / film::framesPerBeat;
        auto crossed = [&] (double b) { return beat >= b && filmLastBeat < b; };
        auto& m = core.session.morph();

        // Story events, once each.
        if (crossed (16.0)) { m.params.clear(); core.sessionChanged(); }
        if (crossed (17.0)) core.beginCapture (Side::a);
        if (crossed (24.0)) core.beginCapture (Side::b);
        {
            // Knob moves coming back from the synths while capturing.
            const uint8_t knobs[][2] = { { 0, 74 }, { 0, 71 }, { 0, 91 }, { 1, 74 }, { 9, 7 }, { 9, 75 }, { 8, 23 } };
            const char* ports[] = { "Peak", "Peak", "Peak", "Hydrasynth", "Digitakt", "Digitakt", "Digitakt" };
            for (double start : { 18.0, 25.5 })
                for (int i = 0; i < 7; ++i)
                    if (crossed (start + i * 0.6) && core.capture.isActive())
                    {
                        const uint8_t msg[3] = { (uint8_t) (0xB0 | knobs[i][0]), knobs[i][1], (uint8_t) (20 + i * 9) };
                        core.capture.feed (ports[i], msg, 3);
                    }
        }
        if (crossed (23.0))
        {
            core.finishCapture();
            Morph full;
            breakToDrop (full);
            for (auto& p : full.params) p.b = p.a;   // only scene A is known so far
            core.session.morph().params = full.params;
            core.sessionChanged();
            e.moveTo (0.0);
        }
        if (crossed (31.0))
        {
            core.finishCapture();
            Morph full;
            breakToDrop (full);
            core.session.morph().params = full.params;
            core.sessionChanged();
            e.moveTo (0.0);
        }
        if (crossed (32.0)) core.flashControl (Action::glideB);
        if (crossed (64.0) || crossed (70.0)) core.flashControl (Action::throwHold);
        if (crossed (80.0)) { core.learnMode = true; core.armLearn (Action::fader); deck.refresh(); }
        if (crossed (82.0))
        {
            Control c; c.action = Action::fader; c.number = 1; c.channel = 1; c.srcPort = "nanoKONTROL2";
            core.session.controls.push_back (c);
            core.learnMode = false;
            core.learning.reset();
            core.notify (TRF ("{0} now listens to {1}", actionName (Action::fader), core.controlText (Action::fader)));
            core.sessionChanged();
            deck.refresh();
        }
        if (crossed (92.0)) core.selectMorph (2);
        if (crossed (93.5)) core.selectMorph (3);
        if (crossed (95.0)) { core.selectMorph (1); }
        if (crossed (96.0)) core.flashControl (Action::glideA);
        if (crossed (111.0)) { core.session.glide = 0; core.sessionChanged(); }
        if (crossed (112.0)) core.flashControl (Action::glideB);

        // Every frame: the fader, glide, throw, pickup.
        const double pos = film::position (beat);
        double target = 0.0, progress = 0.0;
        const bool gl = film::inGlide (beat, target, progress);
        e.film.gliding = gl;
        e.film.target = gl ? target : pos;
        e.film.progress = progress;
        e.film.waiting = false;
        const bool throwing = (beat >= 64.0 && beat < 66.0) || (beat >= 70.0 && beat < 71.0);
        e.film.throwing = throwing;
        const bool pickup = beat >= 83.0 && beat < 86.0;
        e.film.caught = ! pickup;
        e.film.hw = pickup ? 0.12 + 0.5 * film::smooth ((beat - 83.6) / 2.4) : -1.0;
        e.moveTo (pos);

        *filmMeters << f << "," << juce::String (beat, 4) << "," << juce::String (pos, 5) << "," << (gl ? 1 : 0) << ","
                    << juce::String (progress, 4) << "," << (throwing ? 1 : 0) << "\n";
        filmLastBeat = beat;
    }

    void MainComponent::filmTick()
    {
        // A frame is set, then drawn on the next tick (after the screen's own timers caught up).
        const double now = nowMs();
        if (filmFrame >= 0)
        {
            if (now - filmSetAt < 60.0) return;
            const int w = (int) std::round (getWidth() * film::scale), h = (int) std::round (getHeight() * film::scale);
            juce::Image img (juce::Image::RGB, w, h, true);
            {
                juce::Graphics g (img);
                g.addTransform (juce::AffineTransform::scale (film::scale));
                paintEntireComponent (g, true);
            }
            auto file = filmDir.getChildFile (juce::String::formatted ("f%05d.jpg", filmFrame));
            file.deleteFile();
            juce::FileOutputStream out (file);
            juce::JPEGImageFormat jpg;
            jpg.setQuality (0.92f);
            jpg.writeImageToStream (img, out);
            if (filmFrame % 100 == 0) { std::printf ("frame %d / %d\n", filmFrame, film::frames); std::fflush (stdout); }
        }
        ++filmFrame;
        if (filmFrame >= film::frames)
        {
            filmTimer.stopTimer();
            filmMeters->flush();
            filmMeters = nullptr;
            std::printf ("film done\n");
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
            return;
        }
        filmSetState (filmFrame);
        filmSetAt = nowMs();
    }
}

#endif
