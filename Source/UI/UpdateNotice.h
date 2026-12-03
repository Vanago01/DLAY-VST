#pragma once

#include "Widgets.h"

namespace dlay::ui
{

/** "A new DLAY is out": a card that comes down over the top of the echo display when the
    website has a newer version, with two choices: LATER and UPDATE. */
class UpdateNotice : public juce::Component
{
public:
    UpdateNotice();
    ~UpdateNotice() override;

    std::function<void()> onLater, onUpdate;

    /** Shows the notice for a version (it slides in the first time), or keeps showing it. */
    void show (const juce::String& newerVersion, const juce::String& runningVersion);
    void hide();

    const juce::String& version() const         { return newer; }

    /** One step of the editor's clock: the slide in. */
    void tick (float dt);

    /** The card: the component around it leaves room for its shadow. */
    juce::Rectangle<float> card() const;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool hitTest (int x, int y) override;

    static constexpr int kCardWidth = 556, kCardHeight = 104, kMargin = 30;
    static constexpr int kWidth = kCardWidth + 2 * kMargin, kHeight = kCardHeight + 2 * kMargin;

    /** The card sits this much above the middle of the component: its shadow falls downwards. */
    static constexpr int kLift = 6;

private:
    class GoKey;

    juce::String newer, running;
    KeyButton laterKey { "LATER" };
    std::unique_ptr<juce::Button> updateKey;
    float appear = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UpdateNotice)
};

} // namespace dlay::ui
