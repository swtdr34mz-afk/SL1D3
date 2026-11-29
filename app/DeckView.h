#pragma once
// The deck: scene names, the big crossfader, the pads and the glide settings.

#include "AppCore.h"
#include "Widgets.h"

namespace swtd::sl1d3
{
    // A row of small buttons where exactly one is lit ("CUT | 1 BEAT | 2 BEATS | 1 BAR ...").
    class Segmented : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Segmented (juce::String labelText, juce::StringArray options) : label (std::move (labelText)), items (std::move (options)) {}
        std::function<void (int)> onChange;
        void setSelected (int i) { if (i != selected) { selected = i; repaint(); } }
        int getSelected() const { return selected; }
        juce::Colour accent = colours::violet;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent& e) override { const int h = indexAt (e.x); if (h != hover) { hover = h; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

    private:
        int indexAt (int x) const;
        juce::String label;
        juce::StringArray items;
        int selected = 0, hover = -1;
    };

    // A big pad. Glide pads react on press; the throw pad on press and release.
    class Pad : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Pad (juce::String title, juce::String sub, juce::Colour c, Action a) : action (a), text (std::move (title)), subText (std::move (sub)), colour (c) {}

        std::function<void()> onPress, onRelease;
        std::function<void (Action)> onLearnClick, onForget;
        Action action;
        bool learnMode = false, armed = false, lit = false;
        juce::String assignment;
        double flashMs = 0.0;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        juce::String text, subText;
        juce::Colour colour;
        bool down = false;
    };

    class DeckView : public juce::Component, private juce::Timer
    {
    public:
        explicit DeckView (AppCore&);
        ~DeckView() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

        void refresh();   // session changed

    private:
        void timerCallback() override;
        double xToPos (float x) const;
        float posToX (double p) const;
        void renameScene (bool b);
        void paintFader (juce::Graphics&);
        void updatePads();

        AppCore& core;
        Pad padA { TR ("A"), {}, scene::a, Action::glideA };
        Pad padThrow { TR ("THROW"), TR ("hold"), colours::violet, Action::throwHold };
        Pad padB { TR ("B"), {}, scene::b, Action::glideB };
        Segmented glideSel, startSel;
        Stepper throwTime { TR ("Throw time"), 0, 2000, 60 };
        juce::TextButton learnButton { TR ("MIDI LEARN") };

        juce::Rectangle<int> sceneAArea, sceneBArea, statusArea, trackArea, faderArea;
        double shown = 0.0;
        bool dragging = false;
        float dragOffset = 0.0f;
        double dragPos = 0.0;
        double lastFlash = 0.0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeckView)
    };
}
