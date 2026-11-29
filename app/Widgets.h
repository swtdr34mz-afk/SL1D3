#pragma once
// Small hardware-style controls shared by the pages.

#include <juce_gui_basics/juce_gui_basics.h>

#include "SwtdTheme.h"
#include "Lang.h"

namespace swtd::sl1d3
{
    // The two scenes: A is cool blue, B is warm pink; the fader blends between them.
    namespace scene
    {
        inline const juce::Colour a     { 0xff6fb2ff };
        inline const juce::Colour b     { 0xffff7aa6 };
        inline const juce::Colour aWell { 0xff0f1a28 };
        inline const juce::Colour bWell { 0xff2a1019 };
        inline juce::Colour mix (double x) { return a.interpolatedWith (b, (float) juce::jlimit (0.0, 1.0, x)); }
    }

    inline void styleTinted (juce::TextButton& bt, juce::Colour c, juce::Colour well)
    {
        bt.getProperties().set ("caps", true);
        bt.getProperties().set ("edge", c.withAlpha (0.55f).toString());
        bt.setColour (juce::TextButton::buttonColourId, well);
        bt.setColour (juce::TextButton::buttonOnColourId, c.withAlpha (0.35f).overlaidWith (well.withAlpha (0.4f)));
        bt.setColour (juce::TextButton::textColourOffId, c.brighter (0.15f));
        bt.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    }

    // A value display with a caps label, − / + click zones, vertical drag, mouse wheel,
    // double-click to reset. Looks like a small LCD on a device.
    class Stepper : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Stepper (juce::String labelText, int minValue, int maxValue, int defaultValue)
            : label (std::move (labelText)), lo (minValue), hi (maxValue), def (defaultValue), value (defaultValue) {}

        std::function<juce::String (int)> textFromValue = [] (int v) { return juce::String (v); };
        std::function<void (int)> onChange;
        int step = 1;

        int getValue() const { return value; }
        void setValue (int v, bool notify = false)
        {
            v = juce::jlimit (lo, hi, v);
            if (v == value) return;
            value = v;
            repaint();
            if (notify && onChange) onChange (value);
        }
        void setRange (int newLo, int newHi) { lo = newLo; hi = newHi; setValue (value); }

        void paint (juce::Graphics& g) override
        {
            using namespace colours;
            auto r = getLocalBounds();
            if (label.isNotEmpty()) drawLabel (g, label, r.removeFromTop (14), juce::Justification::centredLeft);
            auto box = r.toFloat().reduced (0.5f);
            g.setColour (isEnabled() ? inset : inset.withAlpha (0.5f));
            g.fillRoundedRectangle (box, 4.0f);
            g.setColour (isMouseOverOrDragging() ? borderHi.brighter (0.2f) : border);
            g.drawRoundedRectangle (box, 4.0f, 1.0f);

            auto inner = r.reduced (2);
            const int zone = juce::jmin (22, inner.getWidth() / 4);
            g.setFont (fonts::ui (14.0f, true));
            g.setColour (value > lo ? textMuted : textOff);
            g.drawText (juce::String::fromUTF8 ("−"), inner.removeFromLeft (zone), juce::Justification::centred);
            g.setColour (value < hi ? textMuted : textOff);
            g.drawText ("+", inner.removeFromRight (zone), juce::Justification::centred);
            g.setColour (isEnabled() ? text : textOff);
            g.setFont (fonts::mono (13.5f));
            g.drawFittedText (textFromValue (value), inner, juce::Justification::centred, 1, 0.65f);
        }

        void mouseDown (const juce::MouseEvent& e) override { dragStart = value; dragged = false; downX = e.x; }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            const int dy = -e.getDistanceFromDragStartY();
            if (std::abs (dy) < 3 && ! dragged) return;
            dragged = true;
            const int range = hi - lo;
            const double perPixel = range > 64 ? 0.5 : 0.15;
            setValue (dragStart + (int) std::round (dy * perPixel) * step, true);
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (dragged || e.mouseWasDraggedSinceMouseDown()) return;
            const int zone = juce::jmin (22, getWidth() / 4);
            if (downX < zone + 2) setValue (value - step, true);
            else if (downX > getWidth() - zone - 2) setValue (value + step, true);
        }

        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const int zone = juce::jmin (22, getWidth() / 4);
            if (e.x >= zone && e.x <= getWidth() - zone) setValue (def, true);
        }

        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
        {
            if (std::abs (w.deltaY) > 0.0001f) setValue (value + (w.deltaY > 0 ? step : -step), true);
        }

        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    private:
        juce::String label;
        int lo, hi, def, value;
        int dragStart = 0, downX = 0;
        bool dragged = false;
    };

    // A labelled combo box.
    class LabelledCombo : public juce::Component
    {
    public:
        explicit LabelledCombo (juce::String labelText) : label (std::move (labelText)) { addAndMakeVisible (box); }
        juce::ComboBox box;
        void paint (juce::Graphics& g) override { drawLabel (g, label, getLocalBounds().removeFromTop (14)); }
        void resized() override { box.setBounds (getLocalBounds().withTrimmedTop (14)); }
    private:
        juce::String label;
    };

    inline void styleToggle (juce::TextButton& b, const juce::String& text, bool caps = false)
    {
        b.setButtonText (text);
        b.setClickingTogglesState (true);
        if (caps) b.getProperties().set ("caps", true);
    }

    inline void styleDanger (juce::TextButton& b)
    {
        b.getProperties().set ("caps", true);
        b.getProperties().set ("edge", colours::danger.toString());
        b.setColour (juce::TextButton::buttonColourId, colours::dangerWell);
        b.setColour (juce::TextButton::textColourOffId, colours::dangerSoft);
    }

    inline void stylePrimary (juce::TextButton& b)
    {
        b.getProperties().set ("edge", colours::goodEdge.toString());
        b.setColour (juce::TextButton::buttonColourId, colours::goodWell);
        b.setColour (juce::TextButton::textColourOffId, colours::goodSoft);
    }

    // Live use: Space and the arrow keys must always reach the app (glides, transitions),
    // never a button or combo box that happened to be clicked last.
    inline void keepKeysForApp (juce::Component& root)
    {
        for (auto* c : root.getChildren())
        {
            if (dynamic_cast<juce::Button*> (c) != nullptr || dynamic_cast<juce::ComboBox*> (c) != nullptr
                || dynamic_cast<juce::ListBox*> (c) != nullptr)
            {
                c->setWantsKeyboardFocus (false);
                c->setMouseClickGrabsKeyboardFocus (false);
            }
            keepKeysForApp (*c);
        }
    }
}
