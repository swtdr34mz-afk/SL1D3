// SWTD AUDIO · SL1D3
// Standalone app entry point: one window, settings stored in the user's app-data folder.

#include <juce_gui_basics/juce_gui_basics.h>

#include "MainComponent.h"

namespace swtd::sl1d3
{
    class MainWindow : public juce::DocumentWindow
    {
    public:
        MainWindow (const juce::String& name, juce::PropertiesFile& s)
            : DocumentWindow (name, colours::background, DocumentWindow::allButtons), settings (s)
        {
            setUsingNativeTitleBar (true);
            buildContent();
            setResizable (true, true);
            setResizeLimits (1200, 760, 10000, 10000);

            const auto saved = settings.getValue ("windowState");
            if (saved.isEmpty() || ! restoreWindowStateFromString (saved))
                centreWithSize (1320, 840);

            setVisible (true);
        }

        ~MainWindow() override
        {
            settings.setValue ("windowState", getWindowStateAsString());
            settings.saveIfNeeded();
        }

        // Remember size and position as soon as they change, so a crash or forced quit keeps them.
        void moved() override   { DocumentWindow::moved();   rememberState(); }
        void resized() override { DocumentWindow::resized(); rememberState(); }

        void closeButtonPressed() override
        {
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }

    private:
        void buildContent()
        {
            auto* content = new MainComponent (settings);
            content->onLanguageChanged = [this]
            {
                const auto bounds = getBounds();
                clearContentComponent();   // closes the old interface (saves, closes the ports) before the new one opens them
                buildContent();
                setBounds (bounds);
            };
            setContentOwned (content, false);
        }

        void rememberState()
        {
            if (isVisible() && ! isMinimised())
                settings.setValue ("windowState", getWindowStateAsString());
        }

        juce::PropertiesFile& settings;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

    class Application : public juce::JUCEApplication
    {
    public:
        const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
        const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
        bool moreThanOneInstanceAllowed() override          { return false; }

        void initialise (const juce::String&) override
        {
            juce::PropertiesFile::Options o;
            o.applicationName = "SL1D3";
           #if SL1D3_SELFTEST
            o.folderName = "SWTD AUDIO Test";   // test builds never touch the real setup
           #else
            o.folderName = "SWTD AUDIO";
           #endif
            o.filenameSuffix = ".settings";
            o.osxLibrarySubFolder = "Application Support";
            o.storageFormat = juce::PropertiesFile::storeAsXML;
            properties.setStorageParameters (o);

            auto* settings = properties.getUserSettings();
            if (settings == nullptr || ! settings->isValidFile())
            {
                // Damaged settings: keep a copy, start fresh, tell the user.
                auto file = o.getDefaultFile();
                if (file.existsAsFile())
                    file.copyFileTo (file.withFileExtension (".broken"));
                file.deleteFile();
                properties.closeFiles();
                properties.setStorageParameters (o);
                settings = properties.getUserSettings();
                lang::set (lang::fromCode ({}));
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, TR ("Settings reset"),
                    TR ("Your SL1D3 settings could not be read, so the defaults are used. A copy was kept next to the settings file."));
            }

            lang::set (lang::fromCode (settings->getValue ("language")));
           #if SL1D3_SELFTEST
            if (auto lng = juce::SystemStats::getEnvironmentVariable ("SL1D3_LANG", {}); lng.isNotEmpty()) lang::set (lang::fromCode (lng));
            if (auto scale = juce::SystemStats::getEnvironmentVariable ("SL1D3_SCALE", {}).getFloatValue(); scale > 0.5f)
                juce::Desktop::getInstance().setGlobalScaleFactor (scale);
           #endif
            window = std::make_unique<MainWindow> (getApplicationName(), *settings);
        }

        void shutdown() override
        {
            window = nullptr;
            properties.saveIfNeeded();
        }

        void systemRequestedQuit() override { quit(); }
        void anotherInstanceStarted (const juce::String&) override
        {
            if (window != nullptr) window->toFront (true);
        }

    private:
        juce::ApplicationProperties properties;
        std::unique_ptr<MainWindow> window;
    };
}

START_JUCE_APPLICATION (swtd::sl1d3::Application)
