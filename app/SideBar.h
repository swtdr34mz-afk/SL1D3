#pragma once
// Left column: the list of transitions (one per song or per change in a song) and the devices.

#include "AppCore.h"
#include "Widgets.h"

namespace swtd::sl1d3
{
    class SideBar : public juce::Component, private juce::Timer
    {
    public:
        explicit SideBar (AppCore&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void refresh() { repaint(); }

        void renameMorph (int index);

    private:
        void timerCallback() override { repaint (devicesArea); repaint (listArea); }
        int rowAt (juce::Point<int>) const;
        juce::Rectangle<int> rowBounds (int i) const;

        AppCore& core;
        juce::TextButton addButton { "+" };
        juce::Rectangle<int> titleArea, listArea, devicesArea;
        int scroll = 0;
        static constexpr int rowHeight = 56;
    };
}
