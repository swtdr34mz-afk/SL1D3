#include "MainComponent.h"

namespace swtd::sl1d3
{
    using namespace swtd::colours;

    static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

    MainComponent::MainComponent (juce::PropertiesFile& settings) : core (settings)
    {
        setLookAndFeel (&lnf);
        setWantsKeyboardFocus (true);
        core.onNotice = [this] (const juce::String& n) { notice = n; noticeUntil = nowMs() + 4500.0; repaint (headerArea); };
        core.addChangeListener (this);

        addAndMakeVisible (side);
        addAndMakeVisible (deck);
        addAndMakeVisible (params);
        addAndMakeVisible (menuButton);
        addAndMakeVisible (bpm);
        menuButton.onClick = [this] { showMenu(); };
        bpm.textFromValue = [] (int v) { return juce::String (v); };
        bpm.setValue ((int) std::round (core.session.manualBpm));
        bpm.onChange = [this] (int v) { core.session.manualBpm = v; core.sessionChanged(); };
        bpm.setTooltip (TR ("Tempo for glides when no MIDI clock comes in"));

        keepKeysForApp (*this);
       #if SL1D3_SELFTEST
        snapshotPath = juce::SystemStats::getEnvironmentVariable ("SL1D3_SNAPSHOT", {});
        demoStart = nowMs();
        runDemo();
       #endif
        setSize (1320, 840);
        startTimerHz (15);
    }

    MainComponent::~MainComponent()
    {
        core.removeChangeListener (this);
        setLookAndFeel (nullptr);
    }

    void MainComponent::changeListenerCallback (juce::ChangeBroadcaster*)
    {
        side.refresh();
        deck.refresh();
        params.refresh();
        bpm.setValue ((int) std::round (core.session.manualBpm));
        resized();   // the device list in the side bar may have grown
        repaint (headerArea);
    }

    void MainComponent::resized()
    {
        auto r = getLocalBounds();
        headerArea = r.removeFromTop (64);
        {
            auto h = headerArea.reduced (18, 12);
            brandArea = h.removeFromLeft (230);
            menuButton.setBounds (h.removeFromRight (84).reduced (0, 4));
            h.removeFromRight (16);
            clockArea = h.removeFromRight (210);
            bpm.setBounds (clockArea.removeFromRight (92).reduced (0, 6));
            titleArea = h.reduced (16, 0);
        }
        side.setBounds (r.removeFromLeft (250));
        auto main = r.reduced (14, 12);
        deck.setBounds (main.removeFromTop (310));
        main.removeFromTop (12);
        params.setBounds (main);
    }

    void MainComponent::paint (juce::Graphics& g)
    {
        g.fillAll (background);
        g.setColour (chrome);
        g.fillRect (headerArea);
        g.setColour (border);
        g.fillRect (headerArea.removeFromBottom (1));

        // Brand: SL1D3 with a tiny crossfader mark.
        {
            auto b = brandArea;
            auto mark = b.removeFromLeft (34).toFloat().withSizeKeepingCentre (30.0f, 30.0f);
            g.setColour (inset);
            g.fillRoundedRectangle (mark, 6.0f);
            g.setColour (borderHi);
            g.drawRoundedRectangle (mark.reduced (0.5f), 6.0f, 1.0f);
            auto lane = mark.withSizeKeepingCentre (20.0f, 3.0f);
            g.setGradientFill (juce::ColourGradient (scene::a, lane.getX(), 0.0f, scene::b, lane.getRight(), 0.0f, false));
            g.fillRoundedRectangle (lane, 1.5f);
            const float cx = lane.getX() + lane.getWidth() * (float) core.engine.position();
            g.setColour (text);
            g.fillRoundedRectangle (juce::Rectangle<float> (5.0f, 14.0f).withCentre ({ cx, lane.getCentreY() }), 1.5f);

            b.removeFromLeft (10);
            g.setColour (text);
            g.setFont (fonts::mono (22.0f, true).withExtraKerningFactor (0.12f));
            g.drawText ("SL1D3", b.removeFromTop (24), juce::Justification::centredLeft);
            drawLabel (g, "SWTD AUDIO", b.removeFromTop (14), juce::Justification::centredLeft, textOff);
        }

        // Current transition, or a notice.
        {
            auto t = titleArea;
            if (nowMs() < noticeUntil && notice.isNotEmpty())
            {
                g.setColour (goodSoft);
                g.setFont (fonts::ui (14.0f, true));
                g.drawFittedText (notice, t, juce::Justification::centred, 2);
            }
            else
            {
                const auto& m = core.session.morph();
                drawLabel (g, TRF ("Transition {0} of {1}", core.session.current + 1, (int) core.session.morphs.size()), t.removeFromTop (16), juce::Justification::centred);
                g.setColour (text);
                g.setFont (fonts::ui (19.0f, true));
                g.drawFittedText (m.name, t, juce::Justification::centred, 1, 0.8f);
            }
        }

        // Tempo: from the MIDI clock, or set by hand.
        {
            auto c = clockArea;
            const double ext = core.engine.clockBpm();
            const bool running = core.engine.isClockRunning();
            auto info = c.withTrimmedRight (12);
            drawLabel (g, ext > 0.0 ? TR ("MIDI clock") : TR ("No MIDI clock"), info.removeFromTop (20).withTrimmedTop (2), juce::Justification::centredRight,
                       ext > 0.0 ? colours::good : textOff);
            if (ext > 0.0)
            {
                g.setFont (fonts::mono (14.0f, true));
                g.setColour (text);
                g.drawText (juce::String (ext, 1) + " BPM" + (running ? juce::String::fromUTF8 ("  ▶") : juce::String()), info, juce::Justification::centredRight);
            }
            else drawLabel (g, TR ("Tempo by hand"), info.withTrimmedBottom (4), juce::Justification::centredRight, textMuted);
            bpm.setEnabled (ext <= 0.0);
            bpm.setAlpha (ext > 0.0 ? 0.3f : 1.0f);
        }
    }

    void MainComponent::timerCallback()
    {
        repaint (headerArea);
       #if SL1D3_SELFTEST
        runDemo();
       #endif
    }

    bool MainComponent::keyPressed (const juce::KeyPress& k)
    {
        const auto code = k.getKeyCode();
        if (code == juce::KeyPress::leftKey)  { core.engine.glide (0.0); return true; }
        if (code == juce::KeyPress::rightKey) { core.engine.glide (1.0); return true; }
        if (code == juce::KeyPress::spaceKey) { core.engine.glideOther(); return true; }
        if (code == juce::KeyPress::upKey)    { if (core.session.current > 0) core.selectMorph (core.session.current - 1); return true; }
        if (code == juce::KeyPress::pageUpKey) { if (core.session.current > 0) core.selectMorph (core.session.current - 1); return true; }
        if (code == juce::KeyPress::pageDownKey) { if (core.session.current + 1 < (int) core.session.morphs.size()) core.selectMorph (core.session.current + 1); return true; }
        if (code == juce::KeyPress::downKey)  return true;   // throw: see keyStateChanged
        if (code == juce::KeyPress::escapeKey)
        {
            if (core.capture.isActive()) { core.cancelCapture(); return true; }
            if (core.learnMode) { core.learnMode = false; core.learning.reset(); deck.refresh(); return true; }
        }
        if (code == juce::KeyPress::returnKey && core.capture.isActive()) { core.finishCapture(); return true; }
        if (! k.getModifiers().isAnyModifierKeyDown() && code >= '1' && code <= '9')
        {
            const int i = code - '1';
            if (i < (int) core.session.morphs.size()) core.selectMorph (i);
            return true;
        }
        return false;
    }

    bool MainComponent::keyStateChanged (bool)
    {
        const bool down = juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::downKey);
        if (down != throwKeyDown)
        {
            throwKeyDown = down;
            if (down) core.engine.throwOn(); else core.engine.throwOff();
            return true;
        }
        return false;
    }

    void MainComponent::showDevicesMenu (juce::PopupMenu& menu)
    {
        auto outs = core.outputChoices();
        const auto ins = core.engine.inputNames (true);
        if (outs.isEmpty()) { menu.addItem (TR ("No MIDI outputs found"), false, false, [] {}); return; }
        for (auto& o : outs)
        {
            juce::PopupMenu d;
            const auto* opt = core.session.findDevice (o);
            const bool fast = opt != nullptr && opt->fast;
            d.addItem (TR ("Fast (USB, no DIN speed limit)"), true, fast, [this, o] { auto& x = core.session.device (o); x.fast = ! x.fast; core.sessionChanged(); });
            d.addSeparator();
            d.addSectionHeader (TR ("Capture knob moves from"));
            const juce::String from = opt != nullptr ? opt->captureFrom : juce::String();
            d.addItem (TR ("Automatic (same name)"), true, from.isEmpty(), [this, o] { core.session.device (o).captureFrom = {}; core.sessionChanged(); });
            d.addItem (TR ("Nothing"), true, from == "-", [this, o] { core.session.device (o).captureFrom = "-"; core.sessionChanged(); });
            for (auto& in : ins)
                d.addItem (in, true, from == in, [this, o, in] { core.session.device (o).captureFrom = in; core.sessionChanged(); });
            menu.addSubMenu (o, d);
        }
    }

    void MainComponent::showMenu()
    {
        juce::PopupMenu m;
        m.addSectionHeader (TR ("Transitions"));
        m.addItem (TR ("New transition"), [this] { core.addMorph(); });
        m.addItem (TR ("Rename transition…"), [this] { side.renameMorph (core.session.current); });
        m.addItem (TR ("Save transitions as…"), [this]
        {
            chooser = std::make_unique<juce::FileChooser> (TR ("Save transitions"), juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                           .getChildFile ("My set.sl1d3.json"), "*.json");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& fc)
            {
                if (fc.getResult() != juce::File() && ! core.exportTo (fc.getResult()))
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, TR ("Save failed"), TRF ("Could not write {0}", fc.getResult().getFullPathName()));
            });
        });
        m.addItem (TR ("Open transitions…"), [this]
        {
            chooser = std::make_unique<juce::FileChooser> (TR ("Open transitions"), juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.json");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
            {
                juce::String error;
                if (fc.getResult() != juce::File() && ! core.importFrom (fc.getResult(), error))
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, TR ("Could not open the file"), error);
            });
        });
        m.addItem (TR ("Import BR41NROD setlist…"), [this]
        {
            chooser = std::make_unique<juce::FileChooser> (TR ("BR41NROD setlist"), juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.json");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
            {
                if (fc.getResult() == juce::File()) return;
                juce::String error;
                const int n = core.importBr41nrod (fc.getResult(), error);
                if (n < 0) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, TR ("Could not open the file"), error);
                else core.notify (TRN (n, "{0} transition added from the setlist (one per song)", "{0} transitions added from the setlist (one per song)"));
            });
        });

        m.addSeparator();
        m.addSectionHeader (TR ("Live"));
        {
            juce::PopupMenu devices;
            showDevicesMenu (devices);
            m.addSubMenu (TR ("Devices"), devices);
        }
        {
            juce::PopupMenu follow;
            follow.addItem (TR ("Off"), true, core.session.followChannel == 0, [this] { core.session.followChannel = 0; core.sessionChanged(); });
            for (int ch = 1; ch <= 16; ++ch)
                follow.addItem (TRF ("Channel {0}", ch), true, core.session.followChannel == ch, [this, ch] { core.session.followChannel = ch; core.sessionChanged(); });
            m.addSubMenu (TR ("Program Change picks the transition"), follow);
        }
        m.addItem (TR ("MIDI learn"), true, core.learnMode, [this] { core.learnMode = ! core.learnMode; if (! core.learnMode) core.learning.reset(); deck.refresh(); });
        {
            juce::PopupMenu learnt;
            for (int i = 0; i < numActions; ++i)
            {
                const auto a = (Action) i;
                const auto t = core.controlText (a);
                juce::PopupMenu one;
                one.addItem (TR ("Learn MIDI…"), [this, a] { core.learnMode = true; core.armLearn (a); deck.refresh(); });
                one.addItem (TR ("Forget MIDI"), t.isNotEmpty(), false, [this, a] { core.forget (a); deck.refresh(); });
                learnt.addSubMenu (actionName (a) + (t.isNotEmpty() ? "   [" + t + "]" : juce::String()), one);
            }
            m.addSubMenu (TR ("Controller assignments"), learnt);
        }
        m.addItem (TR ("Keep the computer awake"), true, core.session.keepAwake, [this] { core.session.keepAwake = ! core.session.keepAwake; core.sessionChanged(); });
        m.addItem (TR ("Send all values again"), [this] { core.engine.resendAll(); });

        m.addSeparator();
        {
            juce::PopupMenu langMenu;
            for (auto l : { lang::Language::english, lang::Language::russian })
                langMenu.addItem (lang::nativeName (l), true, lang::get() == l, [this, l]
                {
                    core.settings.setValue ("language", l == lang::Language::russian ? "ru" : "en");
                    if (l == lang::get()) return;
                    lang::set (l);
                    juce::MessageManager::callAsync ([cb = onLanguageChanged] { if (cb) cb(); });
                });
            m.addSubMenu (juce::String::fromUTF8 ("Language / Язык"), langMenu);
        }
        m.addSeparator();
        m.addSectionHeader (TR ("Help & community"));
        m.addItem (TR ("Keys: Left/Right = glide to A/B, Space = to the other side, hold Down = throw, 1-9 / PgUp / PgDn = transition"), false, false, [] {});
        m.addItem (TR ("Bugs & ideas: Discord"), [] { juce::URL ("https://discord.gg/38wPnGZb7").launchInDefaultBrowser(); });
        m.addItem (TR ("Updates & manual"), [] { juce::URL ("https://github.com/swtdr34mz-afk/SL1D3").launchInDefaultBrowser(); });
        m.addItem (juce::String::fromUTF8 ("♥  ") + TR ("Support SL1D3 on Ko-fi"), [] { juce::URL ("https://ko-fi.com/swtdr34mz").launchInDefaultBrowser(); });
        m.addItem ("SL1D3 " + juce::JUCEApplication::getInstance()->getApplicationVersion() + "  ·  SWTD AUDIO", false, false, [] {});
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton));
    }

   #if SL1D3_SELFTEST
    // Test builds only: a made-up rig, for screenshots and UI checks.
    void MainComponent::runDemo()
    {
        const auto scene = juce::SystemStats::getEnvironmentVariable ("SL1D3_DEMO", {});
        if (scene.isEmpty()) return;
        const double t = nowMs() - demoStart;
        if (demoStep == 0)
        {
            demoStep = 1;
            Session s;
            s.morphs.clear();
            s.morphs.reserve (8);   // `main` below must stay valid
            auto add = [&] (const char* name, const char* a, const char* b) { Morph m; m.name = name; m.nameA = a; m.nameB = b; s.morphs.push_back (m); return &s.morphs.back(); };
            add ("Intro to Groove", "INTRO", "GROOVE");
            auto* main = add ("Break to Drop", "BREAK", "DROP");
            add ("Drop to Outro", "DROP", "OUTRO");
            add ("Ambient bridge", "DRY", "WASH");
            auto p = [&] (const char* port, int ch, int cc, int a, int b, Curve c = Curve::linear, float from = 0.0f, float to = 1.0f, const char* name = "", Kind k = Kind::cc)
            {
                Param x; x.port = port; x.channel = ch; x.number = cc; x.a = a; x.b = b; x.curve = c; x.from = from; x.to = to; x.name = name; x.kind = k;
                main->params.push_back (x);
            };
            p ("Peak", 1, 74, 22, 118, Curve::smooth);
            p ("Peak", 1, 71, 90, 34, Curve::linear, 0.0f, 0.6f);
            p ("Peak", 1, 91, 100, 18, Curve::early, 0.0f, 0.5f, "Reverb send");
            p ("Hydrasynth", 2, 74, 30, 127, Curve::late);
            p ("Hydrasynth", 2, 1100, 2000, 14000, Curve::smooth, 0.25f, 1.0f, "Wavescan", Kind::nrpn);
            p ("Digitakt", 10, 7, 70, 120, Curve::linear, 0.75f, 1.0f, "Kick level");
            p ("Digitakt", 10, 75, 12, 86, Curve::jump, 0.9f, 0.9f, "Hat decay");
            p ("Digitakt", 9, 23, 0, 127, Curve::linear, 0.5f, 1.0f, "Delay feedback");
            s.current = 1;
            s.glide = 5;
            s.quantise = Quantise::bar;
            Control c; c.action = Action::fader; c.number = 0; c.channel = 1; c.srcPort = "nanoKONTROL2"; s.controls.push_back (c);
            c.action = Action::glideB; c.isNote = true; c.number = 36; s.controls.push_back (c);
            c.action = Action::glideA; c.number = 37; s.controls.push_back (c);
            core.session = s;
            core.sessionChanged();
            core.selectMorph (1);
            core.engine.moveTo (scene == "capture" ? 0.0 : 0.38);
            if (scene == "glide") core.engine.glide (1.0);
            if (scene == "capture") core.beginCapture (Side::b);
            if (scene == "empty") { core.session.morphs[1].params.clear(); core.sessionChanged(); }
        }
        // "check": drives the app like a user would and prints what happened (for test runs).
        if (scene == "check")
        {
            auto& e = core.engine;
            auto ok = [] (bool c, const char* what) { std::printf ("%s  %s\n", c ? "ok  " : "FAIL", what); std::fflush (stdout); };
            switch (demoStep)
            {
                case 1: if (t > 300) { keyPressed (juce::KeyPress (juce::KeyPress::rightKey)); demoStep = 2; } break;
                case 2: if (t > 400) { ok (e.isGliding() || e.isWaitingForQuantise(), "Right key starts a glide to B"); ok (e.glideTarget() > 0.99, "glide target is B");
                                       core.session.quantise = Quantise::now; core.session.glide = 1; core.sessionChanged(); demoStep = 3; } break;
                case 3: if (t > 500) { core.engine.glide (1.0); demoStep = 4; } break;
                case 4: if (t > 600) { ok (e.position() > 0.999, "second press lands at once"); e.moveTo (0.5); demoStep = 5; } break;
                case 5: if (t > 700) { ok (std::abs (e.position() - 0.5) < 1e-6 && ! e.isGliding(), "on-screen fader moves and stops the glide");
                                       e.throwOn(); demoStep = 6; } break;
                case 6: if (t > 900) { ok (e.isThrowing() && e.position() > 0.999, "throw jumps to the other side"); e.throwOff(); demoStep = 7; } break;
                case 7: if (t > 1100) { ok (! e.isThrowing() && std::abs (e.position() - 0.5) < 1e-6, "throw comes back"); demoStep = 8; } break;
                case 8:
                {
                    const auto before = core.session.morph().params.size();
                    core.beginCapture (Side::a);
                    const uint8_t m1[3] = { 0xB0, 74, 50 }, m2[3] = { 0xB0, 74, 20 }, m3[3] = { 0xB2, 19, 99 };
                    core.capture.feed ("Peak", m1, 3); core.capture.feed ("Peak", m2, 3); core.capture.feed ("Peak", m3, 3);
                    core.finishCapture();
                    const auto& ps = core.session.morph().params;
                    ok (ps.size() == before + 1, "capture adds only new controls");
                    ok (ps[0].a == 20, "capture writes the last value into A");
                    demoStep = 9;
                    break;
                }
                case 9: if (t > 1300) { ok (e.position() < 1e-6, "after capturing A the fader is at A"); ok (e.paramValue (0) == 20, "live value follows"); demoStep = 10; } break;
                case 10:
                {
                    const auto n = core.session.morph().params.size();
                    core.addParam();
                    ok (core.session.morph().params.size() == n + 1, "add parameter");
                    core.removeParam ((int) n);
                    ok (core.session.morph().params.size() == n, "remove parameter");
                    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sl1d3-check.json");
                    ok (core.exportTo (f), "save as");
                    juce::String err;
                    core.session.morphs.resize (1);
                    ok (core.importFrom (f, err) && core.session.morphs.size() == 4 && core.session.morph().params.size() == n, "open restores everything");
                    juce::File br = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("br.json");
                    br.replaceWithText (R"({"format":"swtd.br41nrod.session","devices":[{"port":"Peak","channel":3}],"songs":[{"name":"Opener"},{"name":"Break to Drop"},{"name":"Closer"}]})");
                    ok (core.importBr41nrod (br, err) == 2 && core.session.findDevice ("Peak")->channel == 3, "BR41NROD import: new songs and channels");
                    core.selectMorph (0);
                    ok (core.session.current == 0, "select transition");
                    keyPressed (juce::KeyPress (juce::KeyPress::pageDownKey));
                    ok (core.session.current == 1, "PgDn: next transition");
                    demoStep = 11;
                    break;
                }
                case 11: if (t > 1500) { std::printf ("check done\n"); juce::JUCEApplication::getInstance()->systemRequestedQuit(); demoStep = 12; } break;
                default: break;
            }
            return;
        }

        if (snapshotPath.isNotEmpty() && t > 1800.0 && demoStep == 1)
        {
            demoStep = 2;
            auto img = createComponentSnapshot (getLocalBounds(), true, 1.0f);
            juce::File f (snapshotPath);
            f.deleteFile();
            juce::FileOutputStream out (f);
            juce::PNGImageFormat().writeImageToStream (img, out);
            out.flush();
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }
    }
   #endif
}
