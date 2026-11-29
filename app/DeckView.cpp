#include "DeckView.h"

namespace swtd::sl1d3
{
    using namespace swtd::colours;

    static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

    // ---- Segmented --------------------------------------------------------------------------

    int Segmented::indexAt (int x) const
    {
        if (items.isEmpty()) return -1;
        const int w = getWidth() / items.size();
        return juce::jlimit (0, items.size() - 1, x / juce::jmax (1, w));
    }

    void Segmented::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds();
        if (label.isNotEmpty()) drawLabel (g, label, r.removeFromTop (16));
        auto box = r.toFloat().reduced (0.5f);
        g.setColour (inset);
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (border);
        g.drawRoundedRectangle (box, 4.0f, 1.0f);

        const float w = box.getWidth() / (float) juce::jmax (1, items.size());
        for (int i = 0; i < items.size(); ++i)
        {
            auto cell = juce::Rectangle<float> (box.getX() + w * (float) i, box.getY(), w, box.getHeight());
            if (i == selected)
            {
                g.setColour (accent.withAlpha (0.16f));
                g.fillRoundedRectangle (cell.reduced (2.0f), 3.0f);
                g.setColour (accent.withAlpha (0.6f));
                g.drawRoundedRectangle (cell.reduced (2.0f), 3.0f, 1.0f);
            }
            else if (i == hover)
            {
                g.setColour (juce::Colours::white.withAlpha (0.04f));
                g.fillRoundedRectangle (cell.reduced (2.0f), 3.0f);
            }
            if (i > 0 && i != selected && i - 1 != selected)
            {
                g.setColour (border);
                g.fillRect (juce::Rectangle<float> (cell.getX(), cell.getY() + 7.0f, 1.0f, cell.getHeight() - 14.0f));
            }
            g.setColour (i == selected ? text : textMuted);
            g.setFont (fonts::label (10.5f));
            g.drawFittedText (upper (items[i]), cell.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.6f);
        }
    }

    void Segmented::mouseDown (const juce::MouseEvent& e)
    {
        const int top = label.isNotEmpty() ? 16 : 0;
        if (e.y < top) return;
        const int i = indexAt (e.x);
        if (i >= 0 && i != selected)
        {
            selected = i;
            repaint();
            if (onChange) onChange (i);
        }
    }

    // ---- Pad --------------------------------------------------------------------------------

    void Pad::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const double since = nowMs() - flashMs;
        const float flash = since < 250.0 ? (float) (1.0 - since / 250.0) : 0.0f;
        const float glow = juce::jmax (lit ? 0.55f : 0.0f, down ? 0.8f : 0.0f, flash * 0.8f);

        // Body: a soft rubber pad with a faint top light.
        g.setGradientFill (juce::ColourGradient (key.brighter (0.06f), r.getX(), r.getY(), key.darker (0.25f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 7.0f);
        if (glow > 0.0f)
        {
            g.setColour (colour.withAlpha (0.10f + 0.22f * glow));
            g.fillRoundedRectangle (r, 7.0f);
        }
        g.setColour (glow > 0.0f ? colour.withAlpha (0.45f + 0.5f * glow) : borderHi);
        g.drawRoundedRectangle (r, 7.0f, 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 7.0f, r.getRight() - 7.0f);

        // Colour strip at the bottom, like the light under a hardware pad.
        auto strip = r.removeFromBottom (4.0f).reduced (10.0f, 0.0f).translated (0.0f, -5.0f);
        g.setColour (colour.withAlpha (0.25f + 0.75f * glow));
        g.fillRoundedRectangle (strip, 2.0f);

        auto content = getLocalBounds().reduced (10, 6).withTrimmedBottom (8);
        g.setColour (glow > 0.3f ? juce::Colours::white : colour.brighter (0.2f));
        g.setFont (fonts::ui (subText.isEmpty() ? 22.0f : 17.0f, true).withExtraKerningFactor (0.08f));
        g.drawText (text, content.withTrimmedBottom (subText.isEmpty() ? 0 : 14), juce::Justification::centred);
        if (subText.isNotEmpty())
            drawLabel (g, subText, content.removeFromBottom (14), juce::Justification::centred, textMuted);

        if (assignment.isNotEmpty())
        {
            g.setFont (fonts::mono (9.5f));
            g.setColour (textOff);
            g.drawText (assignment, getLocalBounds().reduced (8, 5), juce::Justification::topRight);
        }

        if (learnMode)
        {
            const bool blink = armed && (juce::Time::getMillisecondCounter() / 300) % 2 == 0;
            g.setColour (armed ? (blink ? warn : warn.withAlpha (0.4f)) : warn.withAlpha (0.55f));
            juce::Path p;
            p.addRoundedRectangle (getLocalBounds().toFloat().reduced (2.5f), 6.0f);
            const float dashes[] = { 5.0f, 4.0f };
            juce::PathStrokeType (1.5f).createDashedStroke (p, p, dashes, 2);
            g.fillPath (p);
        }
    }

    void Pad::mouseDown (const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            m.addItem (TR ("Learn MIDI…"), [this] { if (onLearnClick) onLearnClick (action); });
            m.addItem (TR ("Forget MIDI"), assignment.isNotEmpty(), false, [this] { if (onForget) onForget (action); });
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
            return;
        }
        if (learnMode) { if (onLearnClick) onLearnClick (action); return; }
        down = true;
        repaint();
        if (onPress) onPress();
    }

    void Pad::mouseUp (const juce::MouseEvent&)
    {
        if (! down) return;
        down = false;
        repaint();
        if (onRelease) onRelease();
    }

    // ---- Deck -------------------------------------------------------------------------------

    DeckView::DeckView (AppCore& c)
        : core (c),
          glideSel (TR ("Glide"), [] { juce::StringArray s; for (int i = 0; i < numGlides; ++i) s.add (glideName (i)); return s; }()),
          startSel (TR ("Start"), { TR ("Now"), TR ("Next beat"), TR ("Next bar") })
    {
        for (auto* p : { &padA, &padThrow, &padB })
        {
            addAndMakeVisible (p);
            p->onLearnClick = [this] (Action a) { core.learnMode = true; core.armLearn (a); updatePads(); };
            p->onForget = [this] (Action a) { core.forget (a); updatePads(); };
        }
        padA.onPress = [this] { core.engine.glide (0.0); };
        padB.onPress = [this] { core.engine.glide (1.0); };
        padThrow.onPress = [this] { core.engine.throwOn(); };
        padThrow.onRelease = [this] { core.engine.throwOff(); };
        padA.setTooltip (TR ("Glide to scene A over the glide time. Press again to land at once. Keyboard: Left"));
        padB.setTooltip (TR ("Glide to scene B over the glide time. Press again to land at once. Keyboard: Right"));
        padThrow.setTooltip (TR ("Hold: jump to the other scene. Let go: back. For short fills. Keyboard: hold Down"));

        glideSel.onChange = [this] (int i) { core.session.glide = i; core.sessionChanged(); };
        glideSel.setTooltip (TR ("How long a pad takes to glide from one scene to the other. Follows incoming MIDI clock, otherwise the tempo in the header."));
        startSel.onChange = [this] (int i) { core.session.quantise = (Quantise) i; core.sessionChanged(); };
        startSel.setTooltip (TR ("With a running MIDI clock, a glide can wait for the next beat or bar"));
        throwTime.textFromValue = [] (int v) { return v == 0 ? TR ("instant") : juce::String (v) + " ms"; };
        throwTime.step = 10;
        throwTime.onChange = [this] (int v) { core.session.throwMs = v; core.sessionChanged(); };
        throwTime.setTooltip (TR ("How fast the throw pad gets there and back"));

        learnButton.setClickingTogglesState (true);
        learnButton.getProperties().set ("caps", true);
        learnButton.getProperties().set ("edge", warn.withAlpha (0.5f).toString());
        learnButton.setColour (juce::TextButton::buttonColourId, warnWell);
        learnButton.setColour (juce::TextButton::buttonOnColourId, warn.withAlpha (0.25f).overlaidWith (warnWell.withAlpha (0.5f)));
        learnButton.setColour (juce::TextButton::textColourOffId, warn);
        learnButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        learnButton.setTooltip (TR ("Click, then click the fader or a pad, then move a fader or hit a pad on your controller"));
        learnButton.onClick = [this]
        {
            core.learnMode = learnButton.getToggleState();
            if (! core.learnMode) core.learning.reset();
            updatePads();
            repaint();
        };

        for (auto* comp : std::initializer_list<juce::Component*> { &glideSel, &startSel, &throwTime, &learnButton }) addAndMakeVisible (comp);
        refresh();
        startTimerHz (60);
    }

    DeckView::~DeckView() = default;

    void DeckView::refresh()
    {
        glideSel.setSelected (core.session.glide);
        startSel.setSelected ((int) core.session.quantise);
        throwTime.setValue (core.session.throwMs);
        learnButton.setToggleState (core.learnMode, juce::dontSendNotification);
        updatePads();
        repaint();
    }

    void DeckView::updatePads()
    {
        for (auto* p : { &padA, &padThrow, &padB })
        {
            p->learnMode = core.learnMode;
            p->armed = core.learning.has_value() && *core.learning == p->action;
            p->assignment = core.controlText (p->action);
            p->repaint();
        }
        learnButton.setToggleState (core.learnMode, juce::dontSendNotification);
    }

    void DeckView::resized()
    {
        auto r = getLocalBounds().reduced (22, 16);
        auto top = r.removeFromTop (70);
        sceneAArea = top.removeFromLeft (top.getWidth() / 3);
        sceneBArea = top.removeFromRight (sceneAArea.getWidth());
        statusArea = top;

        faderArea = r.removeFromTop (118);
        trackArea = faderArea.withSizeKeepingCentre (faderArea.getWidth() - 70, 12).translated (0, -6);

        r.removeFromTop (10);
        auto bottom = r.removeFromTop (88);
        auto pads = bottom.removeFromLeft (juce::jmin (420, bottom.getWidth() / 2));
        const int pw = (pads.getWidth() - 16) / 3;
        padA.setBounds (pads.removeFromLeft (pw));
        pads.removeFromLeft (8);
        padThrow.setBounds (pads.removeFromLeft (pw));
        pads.removeFromLeft (8);
        padB.setBounds (pads.removeFromLeft (pw));

        bottom.removeFromLeft (28);
        auto row1 = bottom.removeFromTop (42);
        learnButton.setBounds (row1.removeFromRight (112).withTrimmedTop (16));
        row1.removeFromRight (12);
        glideSel.setBounds (row1);
        bottom.removeFromTop (4);
        auto row2 = bottom.removeFromTop (42);
        throwTime.setBounds (row2.removeFromRight (112));
        row2.removeFromRight (12);
        startSel.setBounds (row2.removeFromLeft (juce::jmin (row2.getWidth(), 300)));
    }

    double DeckView::xToPos (float x) const
    {
        return juce::jlimit (0.0, 1.0, (double) (x - (float) trackArea.getX()) / (double) juce::jmax (1, trackArea.getWidth()));
    }

    float DeckView::posToX (double p) const
    {
        return (float) trackArea.getX() + (float) (juce::jlimit (0.0, 1.0, p) * trackArea.getWidth());
    }

    void DeckView::paint (juce::Graphics& g)
    {
        swtd::drawPanel (g, getLocalBounds().toFloat());
        const auto& m = core.session.morph();

        // Scene names.
        auto paintScene = [&] (juce::Rectangle<int> r, const juce::String& caption, const juce::String& name, juce::Colour c, juce::Justification j, double weight)
        {
            drawLabel (g, caption, r.removeFromTop (16), j);
            g.setColour (c.withAlpha ((float) (0.45 + 0.55 * weight)));
            g.setFont (fonts::ui (30.0f, true).withExtraKerningFactor (0.06f));
            g.drawFittedText (upper (name), r.removeFromTop (38), j, 1, 0.7f);
        };
        paintScene (sceneAArea, TR ("Scene A"), m.nameA, scene::a, juce::Justification::centredLeft, 1.0 - shown);
        paintScene (sceneBArea, TR ("Scene B"), m.nameB, scene::b, juce::Justification::centredRight, shown);

        // Centre: position and what is going on.
        {
            auto r = statusArea;
            const int pct = (int) std::round (shown * 100.0);
            g.setColour (text);
            g.setFont (fonts::mono (32.0f, true));
            g.drawText (juce::String (pct), r.removeFromTop (40), juce::Justification::centred);

            juce::String status;
            juce::Colour sc = textMuted;
            if (core.engine.isWaitingForQuantise())
            {
                status = core.session.quantise == Quantise::bar ? TR ("Waits for the next bar") : TR ("Waits for the next beat");
                sc = warn;
            }
            else if (core.engine.isThrowing()) { status = TR ("Throw"); sc = colours::violet; }
            else if (core.engine.isGliding())
            {
                const bool toB = core.engine.glideTarget() > 0.5;
                status = TRF ("Gliding to {0} · {1}", upper (toB ? m.nameB : m.nameA), glideName (core.session.glide));
                sc = scene::mix (core.engine.glideTarget());
            }
            else if (! core.engine.isPickedUp() && core.engine.hardwareFader() >= 0.0)
            {
                status = TR ("Move your fader to the marker to take over");
                sc = warn;
            }
            else status = TR ("Percent towards B");
            g.setColour (sc);
            g.setFont (fonts::label (10.5f));
            g.drawFittedText (upper (status), r.removeFromTop (16), juce::Justification::centred, 1, 0.8f);
        }

        paintFader (g);

        if (core.learnMode)
        {
            const bool armed = core.learning.has_value() && *core.learning == Action::fader;
            const bool blink = armed && (juce::Time::getMillisecondCounter() / 300) % 2 == 0;
            juce::Path p;
            p.addRoundedRectangle (faderArea.toFloat().reduced (4.0f, 8.0f), 8.0f);
            const float dashes[] = { 5.0f, 4.0f };
            juce::PathStrokeType (1.5f).createDashedStroke (p, p, dashes, 2);
            g.setColour (armed ? (blink ? warn : warn.withAlpha (0.4f)) : warn.withAlpha (0.55f));
            g.fillPath (p);
            if (auto t = core.controlText (Action::fader); t.isNotEmpty())
            {
                g.setFont (fonts::mono (10.0f));
                g.drawText (t, faderArea.reduced (14, 12), juce::Justification::topRight);
            }
        }
        else if (auto t = core.controlText (Action::fader); t.isNotEmpty())
        {
            g.setFont (fonts::mono (9.5f));
            g.setColour (textOff);
            g.drawText (t, faderArea.reduced (8, 4), juce::Justification::topRight);
        }
    }

    void DeckView::paintFader (juce::Graphics& g)
    {
        const auto tr = trackArea.toFloat();
        const float x = posToX (shown);

        // Slot: a deep cut in the panel.
        auto slot = tr.expanded (8.0f, 4.0f);
        g.setColour (inset);
        g.fillRoundedRectangle (slot, slot.getHeight() / 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (slot.reduced (0.5f), slot.getHeight() / 2.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawHorizontalLine ((int) slot.getBottom(), slot.getX() + 10.0f, slot.getRight() - 10.0f);

        // The way from A to B, faint, and the part already travelled, lit.
        g.setGradientFill (juce::ColourGradient (scene::a.withAlpha (0.18f), tr.getX(), 0.0f, scene::b.withAlpha (0.18f), tr.getRight(), 0.0f, false));
        g.fillRoundedRectangle (tr.reduced (0.0f, 3.5f), 2.5f);
        g.setGradientFill (juce::ColourGradient (scene::a, tr.getX(), 0.0f, scene::mix (shown), x, 0.0f, false));
        g.fillRoundedRectangle (juce::Rectangle<float> (tr.getX(), tr.getY() + 3.5f, juce::jmax (0.0f, x - tr.getX()), tr.getHeight() - 7.0f), 2.5f);

        // Scale.
        for (int i = 0; i <= 20; ++i)
        {
            const float tx = tr.getX() + tr.getWidth() * (float) i / 20.0f;
            const bool major = i % 5 == 0;
            g.setColour (major ? textOff : border.brighter (0.15f));
            g.fillRect (juce::Rectangle<float> (tx - 0.5f, slot.getBottom() + 8.0f, 1.0f, major ? 9.0f : 5.0f));
            g.fillRect (juce::Rectangle<float> (tx - 0.5f, slot.getY() - (major ? 17.0f : 13.0f), 1.0f, major ? 9.0f : 5.0f));
        }
        g.setFont (fonts::label (11.0f));
        g.setColour (scene::a);
        g.drawText ("A", juce::Rectangle<float> (slot.getX() - 34.0f, slot.getY() - 6.0f, 22.0f, slot.getHeight() + 12.0f), juce::Justification::centredRight);
        g.setColour (scene::b);
        g.drawText ("B", juce::Rectangle<float> (slot.getRight() + 12.0f, slot.getY() - 6.0f, 22.0f, slot.getHeight() + 12.0f), juce::Justification::centredLeft);

        // Where a glide is going.
        if (core.engine.isGliding())
        {
            const double t = core.engine.glideTarget();
            const float gx = posToX (t);
            const auto c = scene::mix (t);
            juce::Path dash;
            dash.startNewSubPath (x, tr.getY() - 26.0f);
            dash.lineTo (gx, tr.getY() - 26.0f);
            const float d[] = { 3.0f, 4.0f };
            juce::PathStrokeType (1.2f).createDashedStroke (dash, dash, d, 2);
            g.setColour (c.withAlpha (0.7f));
            g.fillPath (dash);
            juce::Path tri;
            tri.addTriangle (gx - 6.0f, tr.getY() - 32.0f, gx + 6.0f, tr.getY() - 32.0f, gx, tr.getY() - 22.0f);
            g.fillPath (tri);
        }

        // Hardware fader, while it has not taken over yet.
        if (! core.engine.isPickedUp() && core.engine.hardwareFader() >= 0.0)
        {
            const float hx = posToX (core.engine.hardwareFader());
            auto ghost = juce::Rectangle<float> (26.0f, 58.0f).withCentre ({ hx, tr.getCentreY() });
            const float d[] = { 3.0f, 3.0f };
            juce::Path p;
            p.addRoundedRectangle (ghost, 4.0f);
            juce::PathStrokeType (1.2f).createDashedStroke (p, p, d, 2);
            g.setColour (warn.withAlpha (0.8f));
            g.fillPath (p);
        }

        // The cap: brushed metal, rubber grip ridges, a lit line in the colour of the blend.
        auto cap = juce::Rectangle<float> (34.0f, 74.0f).withCentre ({ x, tr.getCentreY() });
        const auto mix = scene::mix (shown);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (cap.translated (0.0f, 4.0f).expanded (1.5f), 6.0f);
        g.setColour (mix.withAlpha (0.10f));
        g.fillRoundedRectangle (cap.expanded (7.0f), 10.0f);

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a5057), cap.getX(), cap.getY(), juce::Colour (0xff1d2024), cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 5.0f);
        // Slightly brighter flat top face.
        auto face = cap.reduced (3.0f, 4.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3f45), face.getX(), face.getY(), juce::Colour (0xff25292d), face.getRight(), face.getBottom(), false));
        g.fillRoundedRectangle (face, 3.5f);
        for (int i = -3; i <= 3; ++i)
        {
            if (i == 0) continue;
            const float y = cap.getCentreY() + (float) i * 7.5f;
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRect (juce::Rectangle<float> (face.getX() + 3.0f, y, face.getWidth() - 6.0f, 1.0f));
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRect (juce::Rectangle<float> (face.getX() + 3.0f, y + 1.0f, face.getWidth() - 6.0f, 1.0f));
        }
        g.setColour (mix.withAlpha (0.35f));
        g.fillRect (juce::Rectangle<float> (face.getX() + 2.0f, cap.getCentreY() - 2.5f, face.getWidth() - 4.0f, 5.0f));
        g.setColour (mix);
        g.fillRect (juce::Rectangle<float> (face.getX() + 2.0f, cap.getCentreY() - 1.0f, face.getWidth() - 4.0f, 2.0f));
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.drawHorizontalLine ((int) cap.getY() + 1, cap.getX() + 5.0f, cap.getRight() - 5.0f);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawRoundedRectangle (cap, 5.0f, 1.0f);
    }

    void DeckView::timerCallback()
    {
        const double p = dragging ? dragPos : core.engine.position();
        const bool blink = core.learnMode;
        const bool ghost = ! core.engine.isPickedUp() && core.engine.hardwareFader() >= 0.0;
        if (std::abs (p - shown) > 1.0e-5 || core.engine.isGliding() || blink || ghost)
        {
            shown = p;
            repaint();
        }
        // A pad stays lit while its glide runs, and when the fader sits at its scene.
        const bool gl = core.engine.isGliding();
        padA.lit = gl ? core.engine.glideTarget() < 0.5 : shown <= 0.0005;
        padB.lit = gl ? core.engine.glideTarget() >= 0.5 : shown >= 0.9995;
        padThrow.lit = core.engine.isThrowing();
        for (auto* pad : { &padA, &padThrow, &padB })
        {
            const double used = core.controlUsedMs (pad->action);
            if (used > pad->flashMs) pad->flashMs = used;
            pad->repaint();
        }
        if (core.learnMode != learnButton.getToggleState() || (! core.learning.has_value() && padA.armed + padB.armed + padThrow.armed > 0))
            updatePads();
    }

    void DeckView::mouseDown (const juce::MouseEvent& e)
    {
        if (! faderArea.contains (e.getPosition())) return;
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            m.addItem (TR ("Learn MIDI…"), [this] { core.learnMode = true; core.armLearn (Action::fader); updatePads(); });
            m.addItem (TR ("Forget MIDI"), core.controlFor (Action::fader) != nullptr, false, [this] { core.forget (Action::fader); updatePads(); });
            m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }));
            return;
        }
        if (core.learnMode) { core.armLearn (Action::fader); updatePads(); return; }

        const float capX = posToX (shown);
        dragging = true;
        dragOffset = std::abs ((float) e.x - capX) < 20.0f ? (float) e.x - capX : 0.0f;   // grab the cap where you hold it
        dragPos = xToPos ((float) e.x - dragOffset);
        core.engine.moveTo (dragPos);
        repaint();
    }

    void DeckView::mouseDrag (const juce::MouseEvent& e)
    {
        if (! dragging) return;
        const bool fine = e.mods.isShiftDown();
        double p = xToPos ((float) e.x - dragOffset);
        if (fine) p = dragPos + (p - dragPos) * 0.2;
        dragPos = p;
        core.engine.moveTo (dragPos);
    }

    void DeckView::mouseUp (const juce::MouseEvent&)
    {
        dragging = false;
    }

    void DeckView::mouseDoubleClick (const juce::MouseEvent& e)
    {
        if (sceneAArea.contains (e.getPosition())) renameScene (false);
        else if (sceneBArea.contains (e.getPosition())) renameScene (true);
    }

    void DeckView::renameScene (bool b)
    {
        auto& m = core.session.morph();
        auto* aw = new juce::AlertWindow (b ? TR ("Name of scene B") : TR ("Name of scene A"), {}, juce::MessageBoxIconType::NoIcon);
        aw->addTextEditor ("name", b ? m.nameB : m.nameA);
        aw->addButton (TR ("Rename"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        aw->addButton (TR ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw, b] (int r)
        {
            const auto t = aw->getTextEditorContents ("name").trim();
            if (r != 1 || t.isEmpty()) return;
            auto& mm = core.session.morph();
            (b ? mm.nameB : mm.nameA) = t.substring (0, 24);
            core.sessionChanged();
            repaint();
        }), true);
    }
}
