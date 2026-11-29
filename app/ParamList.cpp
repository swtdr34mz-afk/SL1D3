#include "ParamList.h"

namespace swtd::sl1d3
{
    using namespace swtd::colours;

    static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
    static juce::String j (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    static juce::String curveText (Curve c)
    {
        switch (c)
        {
            case Curve::linear: return TR ("Linear");
            case Curve::smooth: return TR ("Smooth");
            case Curve::early:  return TR ("Early");
            case Curve::late:   return TR ("Late");
            case Curve::jump:   return TR ("Jump");
        }
        return {};
    }

    // ---- Curve picker -----------------------------------------------------------------------

    void CurvePicker::drawCurve (juce::Graphics& g, juce::Rectangle<float> r, Curve c, juce::Colour colour)
    {
        juce::Path p;
        for (int i = 0; i <= 24; ++i)
        {
            const double t = i / 24.0;
            const float x = r.getX() + (float) t * r.getWidth();
            const float y = r.getBottom() - (float) shape (c, t) * r.getHeight();
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        if (c == Curve::jump)
        {
            p.clear();
            p.startNewSubPath (r.getX(), r.getBottom());
            p.lineTo (r.getCentreX(), r.getBottom());
            p.lineTo (r.getCentreX(), r.getY());
            p.lineTo (r.getRight(), r.getY());
        }
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void CurvePicker::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (inset);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (isMouseOver() ? borderHi.brighter (0.2f) : border);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        auto icon = r.removeFromLeft (r.getHeight()).reduced (7.0f, 8.0f);
        drawCurve (g, icon, curve, colours::violet);
        g.setColour (text);
        g.setFont (fonts::ui (12.0f));
        g.drawFittedText (curveText (curve), r.toNearestInt().withTrimmedRight (4), juce::Justification::centredLeft, 1, 0.8f);
    }

    void CurvePicker::mouseDown (const juce::MouseEvent&)
    {
        juce::PopupMenu m;
        static const char* help[numCurves] = { "even all the way", "slow start, slow end", "most of the change early",
                                               "most of the change late", "switches in the middle (on/off)" };
        for (int i = 0; i < numCurves; ++i)
            m.addItem (i + 1, curveText ((Curve) i) + "  -  " + TR (help[i]), true, (int) curve == i);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this] (int r)
        {
            if (r <= 0) return;
            curve = (Curve) (r - 1);
            repaint();
            if (onChange) onChange (curve);
        });
    }

    // ---- Window bar -------------------------------------------------------------------------

    juce::Rectangle<float> WindowBar::lane() const
    {
        return getLocalBounds().toFloat().reduced (7.0f, 0.0f);
    }

    void WindowBar::paint (juce::Graphics& g)
    {
        auto box = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (inset);
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (border);
        g.drawRoundedRectangle (box, 4.0f, 1.0f);

        const auto l = lane();
        const float lo = juce::jmin (from, to), hi = juce::jmax (from, to);
        const float x0 = l.getX() + lo * l.getWidth(), x1 = l.getX() + hi * l.getWidth();
        const float cy = l.getCentreY();
        g.setColour (border.brighter (0.2f));
        g.fillRect (juce::Rectangle<float> (l.getX(), cy - 1.0f, l.getWidth(), 2.0f));
        g.setGradientFill (juce::ColourGradient (scene::mix (lo), x0, 0.0f, scene::mix (hi), juce::jmax (x0 + 1.0f, x1), 0.0f, false));
        g.fillRoundedRectangle (juce::Rectangle<float> (x0, cy - 3.0f, juce::jmax (2.0f, x1 - x0), 6.0f), 3.0f);
        for (float hx : { x0, x1 })
        {
            g.setColour (juce::Colour (0xff3a3f45));
            g.fillRoundedRectangle (juce::Rectangle<float> (5.0f, 16.0f).withCentre ({ hx, cy }), 1.5f);
            g.setColour (juce::Colours::black.withAlpha (0.7f));
            g.drawRoundedRectangle (juce::Rectangle<float> (5.0f, 16.0f).withCentre ({ hx, cy }), 1.5f, 1.0f);
        }
        // Where the main fader is.
        const float px = l.getX() + (float) position * l.getWidth();
        g.setColour (text.withAlpha (0.8f));
        g.fillRect (juce::Rectangle<float> (px - 0.5f, l.getY() + 4.0f, 1.0f, l.getHeight() - 8.0f));
    }

    void WindowBar::mouseDown (const juce::MouseEvent& e)
    {
        const auto l = lane();
        const float x = (float) e.x;
        const float x0 = l.getX() + from * l.getWidth(), x1 = l.getX() + to * l.getWidth();
        const float d0 = std::abs (x - x0), d1 = std::abs (x - x1);
        grabFrom = from; grabTo = to;
        if (juce::jmin (d0, d1) <= 7.0f) grabbed = d0 <= d1 ? 0 : 1;
        else if (x > juce::jmin (x0, x1) && x < juce::jmax (x0, x1)) { grabbed = 2; grabOffset = x; }
        else grabbed = std::abs (x - x0) < std::abs (x - x1) ? 0 : 1;
        mouseDrag (e);
    }

    void WindowBar::mouseDrag (const juce::MouseEvent& e)
    {
        const auto l = lane();
        const float v = juce::jlimit (0.0f, 1.0f, ((float) e.x - l.getX()) / l.getWidth());
        auto snap = [] (float f) { return std::round (f * 40.0f) / 40.0f; };   // 2.5 % steps
        if (grabbed == 0) from = juce::jmin (snap (v), to);
        else if (grabbed == 1) to = juce::jmax (snap (v), from);
        else if (grabbed == 2)
        {
            float d = ((float) e.x - grabOffset) / l.getWidth();
            d = juce::jlimit (-grabFrom, 1.0f - grabTo, d);
            from = snap (grabFrom + d);
            to = snap (grabTo + d);
        }
        repaint();
        if (onChange) onChange (from, to);
    }

    void WindowBar::mouseUp (const juce::MouseEvent&) { grabbed = -1; }

    void WindowBar::mouseDoubleClick (const juce::MouseEvent&)
    {
        from = 0.0f; to = 1.0f;
        repaint();
        if (onChange) onChange (from, to);
    }

    // ---- Row --------------------------------------------------------------------------------

    std::array<juce::Rectangle<int>, ParamRow::numColumns> ParamRow::columns (juce::Rectangle<int> r)
    {
        std::array<juce::Rectangle<int>, numColumns> c;
        r = r.reduced (10, 0);
        auto take = [&r] (int w, int gap) { auto x = r.removeFromLeft (w); r.removeFromLeft (gap); return x; };
        auto takeRight = [&r] (int w, int gap) { auto x = r.removeFromRight (w); r.removeFromRight (gap); return x; };
        const bool narrow = r.getWidth() < 980;
        c[led]     = take (16, 8);
        c[device]  = take (narrow ? 132 : 160, 6);
        c[channel] = take (54, 6);
        c[kind]    = take (44, 2);
        c[number]  = take (66, 8);
        c[name]    = take (narrow ? 104 : 132, 10);
        c[remove]  = takeRight (24, 6);
        c[window]  = takeRight (narrow ? 96 : 116, 8);
        c[curve]   = takeRight (84, 10);
        c[a]       = take (72, 8);
        c[b]       = takeRight (72, 8);
        c[live]    = r;
        return c;
    }

    ParamRow::ParamRow (AppCore& c, int i) : core (c), index (i)
    {
        addAndMakeVisible (deviceBox);
        deviceBox.setTooltip (TR ("The synth (MIDI output) this parameter is sent to"));
        deviceBox.onChange = [this]
        {
            const int id = deviceBox.getSelectedId();
            if (id <= 0 || id > deviceNames.size()) return;
            param().port = deviceNames[id - 1].toStdString();
            changed();
        };

        channelStep.textFromValue = [] (int v) { return juce::String (v); };
        channelStep.onChange = [this] (int v) { param().channel = v; changed(); };
        channelStep.setTooltip (TR ("MIDI channel"));

        kindButton.setTooltip (TR ("CC (0-127), 14-bit CC (fine, 0-16383) or NRPN"));
        kindButton.onClick = [this]
        {
            auto& p = param();
            p.kind = (Kind) (((int) p.kind + 1) % numKinds);
            const int top = maxValue (p.kind);
            if (p.kind == Kind::cc14) p.number = juce::jmin (p.number, 31);
            // Keep the values where they are, in the new resolution.
            if (p.kind == Kind::cc) { p.a = juce::jmin (p.a >> 7, 127); p.b = juce::jmin (p.b >> 7, 127); }
            else if (p.a <= 127 && p.b <= 127) { p.a = juce::jmin (p.a << 7, top); p.b = juce::jmin (p.b << 7 | (p.b == 127 ? 127 : 0), top); }
            changed();
            load();
        };
        kindButton.getProperties().set ("caps", true);

        numberStep.onChange = [this] (int v) { param().number = v; changed(); load(); };
        numberStep.setTooltip (TR ("Control number. Drag up/down or use the mouse wheel"));

        nameLabel.setEditable (false, true, false);
        nameLabel.setFont (fonts::ui (13.0f));
        nameLabel.setColour (juce::Label::textColourId, text);
        nameLabel.setColour (juce::Label::textWhenEditingColourId, text);
        nameLabel.setColour (juce::Label::backgroundWhenEditingColourId, inset);
        nameLabel.setColour (juce::Label::outlineWhenEditingColourId, borderHi);
        nameLabel.setTooltip (TR ("Double-click to name it (Cutoff, Reverb send …)"));
        nameLabel.onTextChange = [this]
        {
            auto t = nameLabel.getText().trim();
            auto& p = param();
            auto copy = p; copy.name.clear();
            p.name = (t == j (displayName (copy))) ? std::string() : t.substring (0, 32).toStdString();
            changed();
            load();
        };

        valueA.onChange = [this] (int v) { param().a = v; changed(); };
        valueB.onChange = [this] (int v) { param().b = v; changed(); };
        valueA.setTooltip (TR ("Value in scene A"));
        valueB.setTooltip (TR ("Value in scene B"));

        curvePick.onChange = [this] (Curve cv) { param().curve = cv; changed(); };
        curvePick.setTooltip (TR ("How it moves between A and B"));
        windowBar.onChange = [this] (float f, float t) { param().from = f; param().to = t; changed(); };
        windowBar.setTooltip (TR ("Where on the fader it moves. Drag the ends, or the middle. Double-click: whole fader"));

        removeButton.setTooltip (TR ("Remove this parameter"));
        removeButton.onClick = [this] { const int i2 = index; juce::MessageManager::callAsync ([&cr = core, i2] { cr.removeParam (i2); }); };

        for (auto* comp : std::initializer_list<juce::Component*> { &channelStep, &kindButton, &numberStep, &nameLabel, &valueA, &valueB, &curvePick, &windowBar, &removeButton })
            addAndMakeVisible (comp);
        load();
    }

    Param& ParamRow::param()
    {
        auto& ps = core.session.morph().params;
        return ps[(size_t) juce::jlimit (0, (int) ps.size() - 1, index)];
    }

    void ParamRow::changed()
    {
        core.sessionChanged();
        repaint();
    }

    void ParamRow::load()
    {
        auto& ps = core.session.morph().params;
        if (index < 0 || index >= (int) ps.size()) return;
        const auto& p = ps[(size_t) index];

        deviceNames = core.outputChoices();
        if (! p.port.empty()) deviceNames.addIfNotAlreadyThere (j (p.port));
       #if SL1D3_SELFTEST
        const auto online = juce::SystemStats::getEnvironmentVariable ("SL1D3_DEMO", {}).isNotEmpty() ? deviceNames : core.engine.outputNames (true);   // screenshots show a connected rig
       #else
        const auto online = core.engine.outputNames (true);
       #endif
        deviceBox.clear (juce::dontSendNotification);
        for (int i = 0; i < deviceNames.size(); ++i)
            deviceBox.addItem (online.contains (deviceNames[i]) ? deviceNames[i] : deviceNames[i] + "  (" + TR ("offline") + ")", i + 1);
        deviceBox.setSelectedId (deviceNames.indexOf (j (p.port)) + 1, juce::dontSendNotification);
        deviceBox.setTextWhenNothingSelected (TR ("Pick a device"));

        channelStep.setValue (p.channel);
        kindButton.setButtonText (p.kind == Kind::cc ? "CC" : (p.kind == Kind::cc14 ? "CC14" : "NRPN"));
        numberStep.setRange (0, p.kind == Kind::nrpn ? 16383 : (p.kind == Kind::cc14 ? 31 : 127));
        numberStep.setValue (p.number);
        const int top = maxValue (p.kind);
        valueA.setRange (0, top);
        valueB.setRange (0, top);
        valueA.step = valueB.step = p.kind == Kind::cc ? 1 : 64;
        valueA.setValue (p.a);
        valueB.setValue (p.b);
        nameLabel.setText (j (displayName (p)), juce::dontSendNotification);
        nameLabel.setColour (juce::Label::textColourId, p.name.empty() ? textMuted : text);
        curvePick.curve = p.curve;
        windowBar.from = p.from;
        windowBar.to = p.to;
        for (auto* comp : std::initializer_list<juce::Component*> { &deviceBox, &channelStep, &kindButton, &numberStep, &valueA, &valueB, &curvePick, &windowBar })
            comp->setAlpha (p.enabled ? 1.0f : 0.45f);
        repaint();
    }

    void ParamRow::tick()
    {
        const int v = core.engine.paramValue (index);
        const double sent = core.engine.paramSentMs (index);
        const double pos = core.engine.position();
        const bool recent = nowMs() - sent < 400.0;
        if (v != liveValue || recent || std::abs (windowBar.position - pos) > 1e-4)
        {
            liveValue = v;
            lastSent = sent;
            windowBar.position = pos;
            windowBar.repaint();
            repaint (liveArea.expanded (2));
            repaint (ledArea.expanded (4));
        }
    }

    void ParamRow::resized()
    {
        const auto c = columns (getLocalBounds());
        auto v = [] (juce::Rectangle<int> r) { return r.withSizeKeepingCentre (r.getWidth(), 28); };
        ledArea = c[led];
        deviceBox.setBounds (v (c[device]));
        channelStep.setBounds (v (c[channel]));
        kindButton.setBounds (v (c[kind]));
        numberStep.setBounds (v (c[number]));
        nameLabel.setBounds (v (c[name]));
        valueA.setBounds (v (c[a]));
        liveArea = v (c[live]);
        valueB.setBounds (v (c[b]));
        curvePick.setBounds (v (c[curve]));
        windowBar.setBounds (v (c[window]));
        removeButton.setBounds (c[remove].withSizeKeepingCentre (24, 24));
    }

    void ParamRow::paint (juce::Graphics& g)
    {
        auto& ps = core.session.morph().params;
        if (index < 0 || index >= (int) ps.size()) return;
        const auto& p = ps[(size_t) index];

        if (index % 2 == 1)
        {
            g.setColour (juce::Colours::white.withAlpha (0.012f));
            g.fillRect (getLocalBounds());
        }
        g.setColour (border.withAlpha (0.6f));
        g.fillRect (getLocalBounds().removeFromBottom (1).reduced (10, 0));

        // On/off LED, flashes when a value goes out.
        const bool flash = nowMs() - lastSent < 120.0;
        drawLed (g, ledArea.toFloat().getCentre(), 8.0f, flash ? juce::Colours::white : colours::good, p.enabled);

        // Live value: where it is now between A and B.
        if (! liveArea.isEmpty())
        {
            auto r = liveArea.toFloat().reduced (0.5f);
            g.setColour (inset);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (border);
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            auto lane = r.reduced (8.0f, 0.0f);
            const int top = maxValue (p.kind);
            auto xOf = [&] (int val) { return lane.getX() + lane.getWidth() * (float) juce::jlimit (0, top, val) / (float) top; };
            const float xa = xOf (p.a), xb = xOf (p.b);
            const float cy = lane.getCentreY();
            g.setColour (border.brighter (0.25f));
            g.fillRect (juce::Rectangle<float> (lane.getX(), cy - 0.5f, lane.getWidth(), 1.0f));
            g.setGradientFill (juce::ColourGradient (scene::a.withAlpha (0.7f), xa, 0.0f, scene::b.withAlpha (0.7f), std::abs (xb - xa) < 1.0f ? xa + 1.0f : xb, 0.0f, false));
            g.fillRect (juce::Rectangle<float> (juce::jmin (xa, xb), cy - 1.5f, juce::jmax (1.0f, std::abs (xb - xa)), 3.0f));
            g.setColour (scene::a);
            g.fillRect (juce::Rectangle<float> (xa - 1.0f, cy - 6.0f, 2.0f, 12.0f));
            g.setColour (scene::b);
            g.fillRect (juce::Rectangle<float> (xb - 1.0f, cy - 6.0f, 2.0f, 12.0f));
            if (liveValue >= 0)
            {
                const float xv = xOf (liveValue);
                const double t = p.a == p.b ? 0.0 : juce::jlimit (0.0, 1.0, (double) (liveValue - p.a) / (double) (p.b - p.a));
                g.setColour (scene::mix (t).withAlpha (0.25f));
                g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ xv, cy }));
                g.setColour (juce::Colours::white);
                g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ xv, cy }));
                if (lane.getWidth() > 90.0f)
                {
                    g.setFont (fonts::mono (10.0f));
                    g.setColour (textMuted);
                    g.drawText (juce::String (liveValue), r.toNearestInt().reduced (5, 1), xv > r.getCentreX() ? juce::Justification::topLeft : juce::Justification::topRight);
                }
            }
        }
    }

    void ParamRow::mouseDown (const juce::MouseEvent& e)
    {
        if (ledArea.expanded (6).contains (e.getPosition()))
        {
            param().enabled = ! param().enabled;
            changed();
            load();
            return;
        }
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            const bool en = param().enabled;
            m.addItem (en ? TR ("Switch off (keep it, send nothing)") : TR ("Switch on"), [this] { param().enabled = ! param().enabled; changed(); load(); });
            m.addItem (TR ("Swap A and B"), [this] { std::swap (param().a, param().b); changed(); load(); });
            m.addItem (TR ("Remove"), [this] { const int i2 = index; juce::MessageManager::callAsync ([&cr = core, i2] { cr.removeParam (i2); }); });
            m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }));
        }
    }

    // ---- List -------------------------------------------------------------------------------

    ParamList::ParamList (AppCore& c) : core (c)
    {
        addAndMakeVisible (viewport);
        viewport.setViewedComponent (&rowHolder, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (10);

        styleTinted (captureA, scene::a, scene::aWell);
        styleTinted (captureB, scene::b, scene::bWell);
        captureA.onClick = [this] { core.beginCapture (Side::a); };
        captureB.onClick = [this] { core.beginCapture (Side::b); };
        captureA.setTooltip (TR ("Set your synths to scene A, press this, turn the knobs that should change. SL1D3 writes down where they end up."));
        captureB.setTooltip (TR ("Same for scene B: press, turn the knobs to where the B sound is, press Done."));
        add.getProperties().set ("caps", true);
        add.onClick = [this] { core.addParam(); };
        resend.getProperties().set ("caps", true);
        resend.setTooltip (TR ("Send every value again, for example after switching a synth on"));
        resend.onClick = [this] { core.engine.resendAll(); core.notify (TR ("All values sent again")); };
        stylePrimary (done);
        done.getProperties().set ("caps", true);
        done.onClick = [this] { core.finishCapture(); };
        styleDanger (cancel);
        cancel.onClick = [this] { core.cancelCapture(); };
        for (auto* b : { &captureA, &captureB, &add, &resend, &done, &cancel }) addAndMakeVisible (b);
        refresh();
        startTimerHz (30);
    }

    void ParamList::refresh()
    {
        const auto& m = core.session.morph();
        captureA.setButtonText (upper (TRF ("Capture {0}", m.nameA)));
        captureB.setButtonText (upper (TRF ("Capture {0}", m.nameB)));
        const bool capturing = core.capture.isActive();
        captureA.setVisible (! capturing);
        captureB.setVisible (! capturing);
        add.setVisible (! capturing);
        resend.setVisible (! capturing);
        done.setVisible (capturing);
        cancel.setVisible (capturing);
        rebuild();
        repaint();
    }

    void ParamList::rebuild()
    {
        const auto& ps = core.session.morph().params;
        const auto key = juce::String (core.session.current) + "/" + juce::String ((int) ps.size());
        if ((int) rows.size() != (int) ps.size())
        {
            while ((int) rows.size() > (int) ps.size()) rows.pop_back();
            while ((int) rows.size() < (int) ps.size())
            {
                rows.push_back (std::make_unique<ParamRow> (core, (int) rows.size()));
                rowHolder.addAndMakeVisible (*rows.back());
            }
            keepKeysForApp (rowHolder);
        }
        for (int i = 0; i < (int) rows.size(); ++i) { rows[(size_t) i]->setIndex (i); rows[(size_t) i]->load(); }
        shownMorphKey = key;
        layoutRows();
    }

    void ParamList::layoutRows()
    {
        const int w = viewport.getWidth() - (rows.size() * (size_t) ParamRow::height > (size_t) viewport.getHeight() ? viewport.getScrollBarThickness() : 0);
        rowHolder.setSize (juce::jmax (0, w), (int) rows.size() * ParamRow::height);
        for (int i = 0; i < (int) rows.size(); ++i)
            rows[(size_t) i]->setBounds (0, i * ParamRow::height, rowHolder.getWidth(), ParamRow::height);
    }

    void ParamList::resized()
    {
        auto r = getLocalBounds();
        r.removeFromTop (30);   // title
        headerArea = r.removeFromTop (24);
        footerArea = r.removeFromBottom (56);
        viewport.setBounds (r);
        emptyArea = r;

        auto f = footerArea.reduced (12, 12);
        captureA.setBounds (f.removeFromLeft (170));
        f.removeFromLeft (8);
        captureB.setBounds (f.removeFromLeft (170));
        f.removeFromLeft (16);
        add.setBounds (f.removeFromLeft (150));
        resend.setBounds (f.removeFromRight (140));
        auto f2 = footerArea.reduced (12, 12);
        cancel.setBounds (f2.removeFromRight (100));
        f2.removeFromRight (8);
        done.setBounds (f2.removeFromRight (120));
        layoutRows();
    }

    void ParamList::paint (juce::Graphics& g)
    {
        swtd::drawPanel (g, getLocalBounds().toFloat());
        const auto& m = core.session.morph();

        // Title.
        {
            auto t = getLocalBounds().removeFromTop (30).withTrimmedTop (10).reduced (14, 0).removeFromTop (16);
            drawLabel (g, TR ("Parameters"), t);
            g.setFont (fonts::ui (12.0f));
            g.setColour (textOff);
            const int n = (int) m.params.size();
            juce::StringArray devs;
            for (auto& p : m.params) devs.addIfNotAlreadyThere (j (p.port));
            const auto info = n == 0 ? juce::String() : TRN (n, "{0} parameter", "{0} parameters") + "  ·  " + TRN (devs.size(), "{0} device", "{0} devices");
            g.drawText (info, t, juce::Justification::centredRight);
        }

        // Column headings.
        {
            const auto c = ParamRow::columns (headerArea.withTrimmedRight (viewport.isVerticalScrollBarShown() ? viewport.getScrollBarThickness() : 0));
            auto h = [&] (int col, const juce::String& s, juce::Justification j = juce::Justification::centredLeft, juce::Colour colour = colours::label)
            { drawLabel (g, s, c[(size_t) col], j, colour); };
            h (ParamRow::device, TR ("Device"));
            h (ParamRow::channel, TR ("Ch"));
            drawLabel (g, TR ("Control"), c[(size_t) ParamRow::kind].getUnion (c[(size_t) ParamRow::number]));
            h (ParamRow::name, TR ("Name"));
            h (ParamRow::a, upper (m.nameA).substring (0, 8), juce::Justification::centred, scene::a);
            h (ParamRow::live, TR ("Now"), juce::Justification::centred);
            h (ParamRow::b, upper (m.nameB).substring (0, 8), juce::Justification::centred, scene::b);
            h (ParamRow::curve, TR ("Curve"));
            h (ParamRow::window, TR ("Where"));
            g.setColour (border);
            g.fillRect (headerArea.withTop (headerArea.getBottom() - 1).reduced (10, 0));
        }

        if (m.params.empty() && ! core.capture.isActive())
        {
            auto r = emptyArea.withSizeKeepingCentre (juce::jmin (620, emptyArea.getWidth() - 40), 110);
            g.setColour (text);
            g.setFont (fonts::ui (17.0f, true));
            g.drawText (TR ("No parameters yet"), r.removeFromTop (30), juce::Justification::centred);
            g.setColour (textMuted);
            g.setFont (fonts::ui (13.5f));
            g.drawFittedText (TRF ("Set your synths to the {0} sound, press CAPTURE {0} and turn the knobs that should change. "
                                   "Then the same for {1}. Or add parameters by hand.", upper (m.nameA), upper (m.nameB)),
                              r, juce::Justification::centredTop, 4);
        }

        // Footer.
        g.setColour (border);
        g.fillRect (footerArea.withHeight (1).reduced (10, 0));
        if (core.capture.isActive())
        {
            const bool a = core.capture.getSide() == Side::a;
            const auto c = a ? scene::a : scene::b;
            auto f = footerArea.reduced (14, 0);
            const float pulse = 0.5f + 0.5f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.008f);
            auto dot = f.removeFromLeft (16).toFloat().withSizeKeepingCentre (10.0f, 10.0f);
            g.setColour (c.withAlpha (0.25f * pulse));
            g.fillEllipse (dot.expanded (5.0f));
            g.setColour (c.withAlpha (0.5f + 0.5f * pulse));
            g.fillEllipse (dot);
            f.removeFromLeft (10);
            const int n = core.capture.numTouched();
            auto lines = f.withSizeKeepingCentre (f.getWidth(), 36);
            g.setColour (c);
            g.setFont (fonts::label (12.0f));
            g.drawText (upper (TRF ("Capturing {0}", a ? m.nameA : m.nameB)), lines.removeFromTop (18), juce::Justification::centredLeft);
            g.setColour (textMuted);
            g.setFont (fonts::ui (13.0f));
            g.drawText (TR ("Turn the knobs on your synths.") + "  " + TRN (n, "{0} control so far", "{0} controls so far"),
                        lines, juce::Justification::centredLeft);
        }
    }

    void ParamList::timerCallback()
    {
        const auto& ps = core.session.morph().params;
        const auto key = juce::String (core.session.current) + "/" + juce::String ((int) ps.size());
        if (key != shownMorphKey) refresh();
        for (auto& r : rows) r->tick();
        if (core.capture.isActive()) repaint (footerArea);
    }
}
