#pragma once
// The parameters of the current transition: one row per knob on a synth, with its value in A,
// in B, where it is right now, its curve and the part of the fader where it moves.
// Below: capture A / capture B, add, send again.

#include "AppCore.h"
#include "Widgets.h"

namespace swtd::sl1d3
{
    // Picks a curve; shows a small drawing of it.
    class CurvePicker : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Curve curve = Curve::linear;
        std::function<void (Curve)> onChange;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        static void drawCurve (juce::Graphics&, juce::Rectangle<float>, Curve, juce::Colour);
    };

    // Two handles on a mini fader: the part of the throw where a parameter moves.
    class WindowBar : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        float from = 0.0f, to = 1.0f;
        double position = 0.0;
        std::function<void (float, float)> onChange;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
    private:
        int grabbed = -1;   // 0 = from, 1 = to, 2 = both
        float grabOffset = 0.0f, grabFrom = 0.0f, grabTo = 1.0f;
        juce::Rectangle<float> lane() const;
    };

    class ParamRow : public juce::Component
    {
    public:
        ParamRow (AppCore&, int index);
        void setIndex (int i) { index = i; }
        void load();               // copy from the session into the controls
        void tick();               // live value
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;

        static constexpr int height = 40;

        enum Column { led, device, channel, kind, number, name, a, live, b, curve, window, remove, numColumns };
        static std::array<juce::Rectangle<int>, numColumns> columns (juce::Rectangle<int> row);

    private:
        Param& param();
        void changed();

        AppCore& core;
        int index;
        juce::ComboBox deviceBox;
        Stepper channelStep { {}, 1, 16, 1 };
        juce::TextButton kindButton;
        Stepper numberStep { {}, 0, 127, 74 };
        juce::Label nameLabel;
        Stepper valueA { {}, 0, 127, 0 }, valueB { {}, 0, 127, 127 };
        CurvePicker curvePick;
        WindowBar windowBar;
        juce::TextButton removeButton { juce::String::fromUTF8 ("×") };

        juce::Rectangle<int> ledArea, liveArea;
        int liveValue = -1;
        double lastSent = 0.0;
        juce::StringArray deviceNames;
    };

    class ParamList : public juce::Component, private juce::Timer
    {
    public:
        explicit ParamList (AppCore&);
        void refresh();   // session changed
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void timerCallback() override;
        void rebuild();
        void layoutRows();

        AppCore& core;
        juce::Viewport viewport;
        juce::Component rowHolder;
        std::vector<std::unique_ptr<ParamRow>> rows;

        juce::TextButton captureA, captureB, add { TR ("+ Add parameter") }, resend { TR ("Send all again") };
        juce::TextButton done { TR ("Done") }, cancel { TR ("Cancel") };
        juce::Rectangle<int> headerArea, footerArea, emptyArea;
        int shownCount = -1;
        juce::String shownMorphKey;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamList)
    };
}
