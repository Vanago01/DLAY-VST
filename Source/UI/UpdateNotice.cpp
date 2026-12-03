#include "UpdateNotice.h"

namespace dlay::ui
{

/** UPDATE: a key in the accent, like one that is on (INFINITE), with an arrow that points out
    of the plug-in - it opens the website. */
class UpdateNotice::GoKey : public juce::Button
{
public:
    GoKey() : juce::Button ("UPDATE") {}

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.5f, 2.0f);
        const float corner = b.getHeight() * 0.5f;

        g.setColour (col::magenta.withAlpha (highlighted ? 0.42f : 0.30f));
        g.fillRoundedRectangle (b.translated (0.0f, down ? 1.5f : 3.0f), corner);

        g.setGradientFill (accentGradient (b));
        g.fillRoundedRectangle (b, corner);

        if (down || highlighted)
        {
            g.setColour (down ? juce::Colour (0x24100818) : juce::Colours::white.withAlpha (0.13f));
            g.fillRoundedRectangle (b, corner);
        }

        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.drawRoundedRectangle (b.reduced (0.7f), corner - 0.7f, 1.0f);

        const auto f = font (FontKind::semiBold, 12.5f, 0.045f);
        const float arrow = 7.5f, gap = 8.0f, words = textWidth (f, getName());
        float x = b.getCentreX() - (words + gap + arrow) * 0.5f;

        g.setFont (f);
        g.setColour (juce::Colours::white);
        g.drawText (getName(), juce::Rectangle<float> (x, b.getY(), words + 4.0f, b.getHeight()), juce::Justification::centredLeft, false);
        x += words + gap;

        const float cy = b.getCentreY();
        juce::Path p;
        p.startNewSubPath (x, cy + arrow * 0.5f);
        p.lineTo (x + arrow, cy - arrow * 0.5f);
        p.startNewSubPath (x + arrow * 0.2f, cy - arrow * 0.5f);
        p.lineTo (x + arrow, cy - arrow * 0.5f);
        p.lineTo (x + arrow, cy + arrow * 0.3f);
        g.strokePath (p, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};

// =======================================================================================
UpdateNotice::UpdateNotice() : updateKey (std::make_unique<GoKey>())
{
    setTitle ("A new version of DLAY");

    laterKey.setTooltip ("Remind me tomorrow.");
    laterKey.onClick = [this] { if (onLater != nullptr) onLater(); };
    addAndMakeVisible (laterKey);

    updateKey->onClick = [this] { if (onUpdate != nullptr) onUpdate(); };
    addAndMakeVisible (*updateKey);

    // drawn once and kept: the echo display underneath moves all the time
    setBufferedToImage (true);
    setSize (kWidth, kHeight);
}

UpdateNotice::~UpdateNotice() = default;

juce::Rectangle<float> UpdateNotice::card() const
{
    return getLocalBounds().toFloat().reduced ((float) kMargin).translated (0.0f, (float) -kLift);
}

void UpdateNotice::show (const juce::String& newerVersion, const juce::String& runningVersion)
{
    if (newerVersion != newer || runningVersion != running)
    {
        newer = newerVersion;
        running = runningVersion;
        setDescription ("DLAY " + newer + " is out. You have " + running + ".");
        updateKey->setTooltip ("Opens the DLAY page on VBEATS in your browser, at the download of " + newer + ".");
        repaint();
    }

    if (! isVisible())
    {
        appear = 0.0f;
        setAlpha (0.0f);
        setTransform (juce::AffineTransform::translation (0.0f, -10.0f));
        setVisible (true);
        toFront (false);
    }
}

void UpdateNotice::hide()
{
    setVisible (false);
}

void UpdateNotice::tick (float dt)
{
    if (appear >= 1.0f || ! isVisible())
        return;

    appear = juce::jmin (1.0f, appear + dt / 0.3f);
    const float eased = 1.0f - std::pow (1.0f - appear, 3.0f);
    setAlpha (eased);
    setTransform (appear >= 1.0f ? juce::AffineTransform() : juce::AffineTransform::translation (0.0f, (1.0f - eased) * -10.0f));
}

void UpdateNotice::paint (juce::Graphics& g)
{
    const auto b = card();
    drawCard (g, b, 18.0f, true);

    const float x = b.getX() + 24.0f;
    const float textRight = (float) laterKey.getX() - 14.0f;

    drawLed (g, { x + 3.0f, b.getY() + 26.0f }, 3.2f, col::pink, 1.0f);
    drawAccentText (g, "NEW VERSION", juce::Rectangle<float> (x + 13.0f, b.getY() + 19.0f, 200.0f, 14.0f),
                    juce::Justification::centredLeft, capsFont (10.0f));

    g.setColour (col::ink);
    g.setFont (font (FontKind::bold, 18.0f, -0.01f));
    g.drawFittedText ("DLAY " + newer + " is here", juce::Rectangle<float> (x, b.getY() + 37.0f, textRight - x, 26.0f).toNearestInt(),
                      juce::Justification::centredLeft, 1, 0.9f);

    g.setColour (col::inkDim);
    g.setFont (font (FontKind::medium, 12.5f));
    g.drawFittedText ("You have " + running + ". It's free, and your presets stay.",
                      juce::Rectangle<float> (x, b.getY() + 64.0f, textRight - x, 18.0f).toNearestInt(),
                      juce::Justification::centredLeft, 1, 0.9f);
}

void UpdateNotice::resized()
{
    const auto b = card().toNearestInt();
    const int h = 38, y = b.getCentreY() - h / 2;

    updateKey->setBounds (b.getRight() - 20 - 124, y, 124, h);
    laterKey.setBounds (updateKey->getX() - 8 - 82, y, 82, h);
}

bool UpdateNotice::hitTest (int x, int y)
{
    // the room around the card is only for its shadow: clicks there reach what is underneath
    return card().contains ((float) x, (float) y);
}

} // namespace dlay::ui
