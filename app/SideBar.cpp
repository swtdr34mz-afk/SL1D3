#include "SideBar.h"

namespace swtd::sl1d3
{
    using namespace swtd::colours;

    static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

    SideBar::SideBar (AppCore& c) : core (c)
    {
        addAndMakeVisible (addButton);
        addButton.setTooltip (TR ("New transition"));
        addButton.onClick = [this] { core.addMorph(); };
        startTimerHz (10);
    }

    void SideBar::resized()
    {
        auto r = getLocalBounds().reduced (12, 12);
        titleArea = r.removeFromTop (28);
        addButton.setBounds (titleArea.removeFromRight (28).reduced (0, 2));
        const int devH = juce::jmin (220, 46 + 22 * juce::jmax (1, (int) core.session.usedOutputs().size()));
        devicesArea = r.removeFromBottom (devH);
        r.removeFromBottom (10);
        listArea = r;
    }

    juce::Rectangle<int> SideBar::rowBounds (int i) const
    {
        return { listArea.getX(), listArea.getY() + i * (rowHeight + 4) - scroll, listArea.getWidth(), rowHeight };
    }

    int SideBar::rowAt (juce::Point<int> p) const
    {
        if (! listArea.contains (p)) return -1;
        for (int i = 0; i < (int) core.session.morphs.size(); ++i)
            if (rowBounds (i).contains (p)) return i;
        return -1;
    }

    void SideBar::paint (juce::Graphics& g)
    {
        g.fillAll (chrome.withAlpha (0.85f));
        g.setColour (brand.withAlpha (0.3f));
        g.fillRect (getLocalBounds().removeFromRight (1));

        drawLabel (g, TR ("Transitions"), titleArea);

        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (listArea);
            for (int i = 0; i < (int) core.session.morphs.size(); ++i)
            {
                auto r = rowBounds (i);
                if (r.getBottom() < listArea.getY() || r.getY() > listArea.getBottom()) continue;
                const auto& m = core.session.morphs[(size_t) i];
                const bool sel = i == core.session.current;
                const double pos = sel ? core.engine.position() : m.position;

                auto rf = r.toFloat();
                if (sel)
                {
                    swtd::drawPanel (g, rf, 6.0f);
                    g.setColour (scene::mix (pos));
                    g.fillRoundedRectangle (rf.removeFromLeft (3.0f).reduced (0.0f, 10.0f), 1.5f);
                }
                auto inner = r.reduced (12, 8);
                auto line1 = inner.removeFromTop (20);
                g.setFont (fonts::mono (11.0f));
                g.setColour (sel ? textMuted : textOff);
                g.drawText (juce::String (i + 1).paddedLeft ('0', 2), line1.removeFromLeft (24), juce::Justification::centredLeft);
                g.setFont (fonts::ui (14.0f, true));
                g.setColour (sel ? text : textMuted);
                g.drawFittedText (m.name, line1, juce::Justification::centredLeft, 1, 0.85f);

                auto line2 = inner.removeFromTop (16).withTrimmedLeft (24);
                g.setFont (fonts::label (9.5f));
                const auto a = upper (m.nameA), b = upper (m.nameB);
                const int aw = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), a);
                g.setColour (scene::a.withAlpha (sel ? 0.9f : 0.55f));
                g.drawText (a, line2, juce::Justification::centredLeft);
                g.setColour (textOff);
                g.drawText (juce::String::fromUTF8 (" → "), line2.withTrimmedLeft (aw), juce::Justification::centredLeft);
                g.setColour (scene::b.withAlpha (sel ? 0.9f : 0.55f));
                g.drawText (b, line2.withTrimmedLeft (aw + 22), juce::Justification::centredLeft);

                // Little position bar.
                auto bar = inner.removeFromBottom (3).withTrimmedLeft (24).toFloat();
                g.setColour (border);
                g.fillRoundedRectangle (bar, 1.5f);
                g.setColour (scene::mix (pos).withAlpha (sel ? 1.0f : 0.5f));
                g.fillRoundedRectangle (bar.withWidth (juce::jmax (3.0f, bar.getWidth() * (float) pos)), 1.5f);
            }
        }

        // Devices this setup sends to.
        auto d = devicesArea;
        g.setColour (border);
        g.fillRect (d.removeFromTop (1));
        d.removeFromTop (10);
        drawLabel (g, TR ("Devices"), d.removeFromTop (18));
        const auto list = core.deviceStatus();
        if (list.empty())
        {
            g.setFont (fonts::ui (12.0f));
            g.setColour (textOff);
            g.drawFittedText (TR ("None yet. Capture or add a parameter."), d.removeFromTop (34), juce::Justification::topLeft, 2);
        }
        for (auto& dev : list)
        {
            if (d.getHeight() < 20) break;
            auto row = d.removeFromTop (22);
            const bool active = nowMs() - dev.lastMs < 150.0;
            const auto c = ! dev.online ? danger : (dev.error.isNotEmpty() ? warn : good);
            drawLed (g, row.removeFromLeft (14).toFloat().getCentre(), 7.0f, active ? juce::Colours::white : c, dev.online);
            row.removeFromLeft (4);
            g.setFont (fonts::ui (12.5f));
            g.setColour (dev.online ? text : textOff);
            auto right = row.removeFromRight (64);
            g.drawFittedText (dev.name, row, juce::Justification::centredLeft, 1, 0.8f);
            g.setFont (fonts::mono (10.5f));
            g.setColour (! dev.online ? danger : (dev.error.isNotEmpty() ? warn : textOff));
            g.drawText (! dev.online ? TR ("offline") : (dev.error.isNotEmpty() ? TR ("busy") : juce::String (dev.params) + " " + TR ("par.")),
                        right, juce::Justification::centredRight);
        }
    }

    void SideBar::mouseDown (const juce::MouseEvent& e)
    {
        const int i = rowAt (e.getPosition());
        if (i < 0) return;
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            m.addItem (TR ("Rename…"), [this, i] { renameMorph (i); });
            m.addItem (TR ("Duplicate"), [this, i] { core.duplicateMorph (i); });
            m.addItem (TR ("Move up"), i > 0, false, [this, i] { core.moveMorph (i, -1); });
            m.addItem (TR ("Move down"), i + 1 < (int) core.session.morphs.size(), false, [this, i] { core.moveMorph (i, 1); });
            m.addSeparator();
            m.addItem (TR ("Delete"), core.session.morphs.size() > 1, false, [this, i]
            {
                juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, TR ("Delete transition"),
                    TRF ("Delete \"{0}\" with all its parameters?", core.session.morphs[(size_t) i].name), TR ("Delete"), TR ("Cancel"), nullptr,
                    juce::ModalCallbackFunction::create ([this, i] (int r) { if (r == 1) core.removeMorph (i); }));
            });
            m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }));
            return;
        }
        if (i != core.session.current) core.selectMorph (i);
    }

    void SideBar::mouseDoubleClick (const juce::MouseEvent& e)
    {
        if (const int i = rowAt (e.getPosition()); i >= 0) renameMorph (i);
    }

    void SideBar::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
    {
        const int total = (int) core.session.morphs.size() * (rowHeight + 4);
        scroll = juce::jlimit (0, juce::jmax (0, total - listArea.getHeight()), scroll - (int) (w.deltaY * 120.0f));
        repaint();
    }

    void SideBar::renameMorph (int index)
    {
        if (index < 0 || index >= (int) core.session.morphs.size()) return;
        auto* aw = new juce::AlertWindow (TR ("Rename transition"), {}, juce::MessageBoxIconType::NoIcon);
        aw->addTextEditor ("name", core.session.morphs[(size_t) index].name);
        aw->addButton (TR ("Rename"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        aw->addButton (TR ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw, index] (int r)
        {
            const auto t = aw->getTextEditorContents ("name").trim();
            if (r != 1 || t.isEmpty() || index >= (int) core.session.morphs.size()) return;
            core.session.morphs[(size_t) index].name = t.substring (0, 40);
            core.sessionChanged();
        }), true);
    }
}
