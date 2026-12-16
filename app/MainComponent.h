#pragma once
// Main window content: header (brand, transition, tempo, menu), transitions on the left,
// the deck with the crossfader on top, the parameters below.

#include "AppCore.h"
#include "SwtdKofi.h"   /* (a copy of swtd-common's) */
#include "DeckView.h"
#include "ParamList.h"
#include "SideBar.h"
#include "SwtdRemote.h"

namespace swtd::sl1d3
{
    class MainComponent : public juce::Component, private juce::Timer, private juce::ChangeListener
    {
    public:
        explicit MainComponent (juce::PropertiesFile&);
        ~MainComponent() override;
        std::function<void()> onLanguageChanged;

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;
        bool keyStateChanged (bool isKeyDown) override;

    private:
        void timerCallback() override;
        void changeListenerCallback (juce::ChangeBroadcaster*) override;
        void showMenu();
        void showDevicesMenu (juce::PopupMenu&);

        swtd::LookAndFeel lnf { swtd::colours::violet };
        AppCore core;
        SideBar side { core };
        DeckView deck { core };
        ParamList params { core };
        juce::TooltipWindow tooltips { this, 700 };

        juce::TextButton menuButton { TR ("Menu") };
        swtd::KofiButton kofi;

        // Phone remote: the crossfader, the glide pads, THROW and the transitions on a phone over Wi-Fi.
        swtd::remote::Remote remote { "SL1D3", swtd::colours::violet };
        std::unique_ptr<juce::Component> phoneButton;
        void setupRemote();
        Stepper bpm { {}, 40, 240, 120 };
        juce::Rectangle<int> headerArea, brandArea, titleArea, clockArea;
        juce::String notice;
        double noticeUntil = 0.0;
        bool throwKeyDown = false;
        std::unique_ptr<juce::FileChooser> chooser;
       #if SL1D3_SELFTEST
        void runDemo();
        void runCheck (double t);
        void filmStart();
        void filmSetState (int frame);
        void filmTick();
        juce::String snapshotPath;
        double demoStart = 0.0;
        int demoStep = 0;
        struct CallbackTimer : juce::Timer { std::function<void()> callback; void timerCallback() override { if (callback) callback(); } };
        CallbackTimer filmTimer;
        juce::File filmDir;
        std::unique_ptr<juce::FileOutputStream> filmMeters;
        int filmFrame = -1;
        double filmSetAt = 0.0, filmLastBeat = -1.0;
       #endif

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
    };
}
