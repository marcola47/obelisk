#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace Theme
{
    inline const juce::Colour chassis   { 0xff0d0d0e };
    inline const juce::Colour panel     { 0xff131315 };
    inline const juce::Colour edge      { 0xff38383c };
    inline const juce::Colour cream     { 0xffe9e0c9 };
    inline const juce::Colour creamDim  { 0xff9a937d };
    inline const juce::Colour orange    { 0xffff7b1c };
    inline const juce::Colour orangeDim { 0xff4a2308 };
    inline const juce::Colour metalHi   { 0xfff2f2f4 };
    inline const juce::Colour metalLo   { 0xff55565b };
}

inline juce::Font makeFont (float height, bool bold = false, float kerning = 0.0f)
{
   #if JUCE_MAJOR_VERSION >= 8
    juce::Font f (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
   #else
    juce::Font f (height, bold ? juce::Font::bold : juce::Font::plain);
   #endif
    return kerning != 0.0f ? f.withExtraKerningFactor (kerning) : f;
}

class ObeliskLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ObeliskLookAndFeel()
    {
        using namespace Theme;
        setColour (juce::ResizableWindow::backgroundColourId, chassis);
        setColour (juce::Label::textColourId, cream);
        setColour (juce::Slider::textBoxTextColourId, cream);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1a1a1c));
        setColour (juce::ComboBox::outlineColourId, edge);
        setColour (juce::ComboBox::textColourId, cream);
        setColour (juce::ComboBox::arrowColourId, orange);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff151517));
        setColour (juce::PopupMenu::textColourId, cream);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, orangeDim);
        setColour (juce::PopupMenu::highlightedTextColourId, cream);
        setColour (juce::TextButton::textColourOffId, cream);
        setColour (juce::TextButton::textColourOnId, cream);
        setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff161618));
        setColour (juce::AlertWindow::textColourId, cream);
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0b0b0c));
        setColour (juce::TextEditor::textColourId, cream);
        setColour (juce::TextEditor::outlineColourId, edge);
    }

    static void drawLed (juce::Graphics& g, juce::Point<float> c, float r, float amount)
    {
        using namespace Theme;
        if (amount > 0.01f)
        {
            juce::ColourGradient glow (orange.withAlpha (0.45f * amount), c.x, c.y, orange.withAlpha (0.0f), c.x + r * 3.2f, c.y, true);
            g.setGradientFill (glow);
            g.fillEllipse (c.x - r * 3.2f, c.y - r * 3.2f, r * 6.4f, r * 6.4f);
        }
        g.setColour (juce::Colours::black);
        g.fillEllipse (c.x - r - 1.5f, c.y - r - 1.5f, 2 * r + 3.0f, 2 * r + 3.0f);
        g.setColour (orangeDim.interpolatedWith (juce::Colour (0xffffb15c), amount));
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        g.setColour (juce::Colours::white.withAlpha (0.25f * amount + 0.05f));
        g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.7f, r * 0.8f, r * 0.6f);
    }

    //==========================================================================
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        using namespace Theme;
        const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
        const float size = juce::jmin (b.getWidth(), b.getHeight());
        const auto c = b.getCentre();
        const float r = size * 0.5f * 0.68f;

        // printed scale
        for (int i = 0; i <= 10; ++i)
        {
            const float a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
            const float sn = std::sin (a), cs = -std::cos (a);
            const bool major = (i % 5) == 0;
            const float r0 = r + 5.0f, r1 = r + (major ? 12.0f : 8.5f);
            g.setColour (major ? cream : creamDim);
            g.drawLine (c.x + r0 * sn, c.y + r0 * cs, c.x + r1 * sn, c.y + r1 * cs, major ? 1.6f : 1.0f);
        }

        // shadow + body
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (c.x - r - 1.0f, c.y - r + 3.0f, 2 * r + 2.0f, 2 * r + 2.0f);
        g.setGradientFill (juce::ColourGradient (metalHi, c.x - r * 0.5f, c.y - r * 0.7f, metalLo, c.x + r * 0.7f, c.y + r * 0.9f, false));
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);

        // knurled edge
        g.setColour (juce::Colours::black.withAlpha (0.30f));
        for (int i = 0; i < 56; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / 56.0f;
            const float sn = std::sin (a), cs = std::cos (a);
            g.drawLine (c.x + r * 0.86f * sn, c.y + r * 0.86f * cs, c.x + r * sn, c.y + r * cs, 1.0f);
        }

        // brushed top cap
        const float rc = r * 0.80f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe6e6e9), c.x - rc * 0.4f, c.y - rc * 0.6f,
                                                 juce::Colour (0xff7d7e84), c.x + rc * 0.6f, c.y + rc * 0.8f, false));
        g.fillEllipse (c.x - rc, c.y - rc, 2 * rc, 2 * rc);
        g.setColour (juce::Colours::black.withAlpha (0.07f));
        for (float rr = rc * 0.15f; rr < rc; rr += 2.2f)
            g.drawEllipse (c.x - rr, c.y - rr, 2 * rr, 2 * rr, 0.6f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (c.x - rc, c.y - rc, 2 * rc, 2 * rc, 1.0f);

        // pointer
        const float a = startAngle + pos * (endAngle - startAngle);
        const float sn = std::sin (a), cs = -std::cos (a);
        g.setColour (juce::Colour (0xff0c0c0d));
        g.drawLine (c.x + rc * 0.22f * sn, c.y + rc * 0.22f * cs, c.x + rc * 0.92f * sn, c.y + rc * 0.92f * cs, 3.2f);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float minSliderPos, float maxSliderPos, const juce::Slider::SliderStyle style,
                           juce::Slider& s) override
    {
        using namespace Theme;
        if (style != juce::Slider::LinearVertical)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, s);
            return;
        }
        const float cx = (float) x + (float) width * 0.5f;
        const float top = (float) y + 6.0f, bottom = (float) (y + height) - 6.0f;

        g.setColour (cream.withAlpha (0.35f));
        for (int i = 0; i <= 4; ++i)
        {
            const float ty = top + (bottom - top) * (float) i / 4.0f;
            g.drawHorizontalLine ((int) ty, cx - 17.0f, cx - 10.0f);
            g.drawHorizontalLine ((int) ty, cx + 10.0f, cx + 17.0f);
        }
        g.setColour (juce::Colours::black);
        g.fillRoundedRectangle (cx - 3.0f, top, 6.0f, bottom - top, 3.0f);
        g.setColour (edge);
        g.drawRoundedRectangle (cx - 3.0f, top, 6.0f, bottom - top, 3.0f, 1.0f);

        const juce::Rectangle<float> cap (cx - 15.0f, sliderPos - 8.0f, 30.0f, 16.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (cap.translated (0.0f, 2.0f), 3.0f);
        g.setGradientFill (juce::ColourGradient (metalHi, 0.0f, cap.getY(), metalLo, 0.0f, cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 3.0f);
        g.setColour (juce::Colour (0xff0c0c0d));
        g.fillRect (cap.getX() + 4.0f, cap.getCentreY() - 1.0f, cap.getWidth() - 8.0f, 2.0f);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool) override
    {
        using namespace Theme;
        const auto r = b.getLocalBounds().toFloat();
        const bool on = b.getToggleState();

        if (b.getProperties().contains ("plate"))   // VINTAGE / MODERN mode switches
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (on ? 0xff2d2218 : 0xff1d1d1f), 0.0f, r.getY(),
                                                     juce::Colour (0xff0d0d0e), 0.0f, r.getBottom(), false));
            g.fillRoundedRectangle (r.reduced (1.0f), 5.0f);
            g.setColour (on ? orange.withAlpha (0.85f) : (highlighted ? creamDim : edge));
            g.drawRoundedRectangle (r.reduced (1.0f), 5.0f, on ? 1.6f : 1.0f);
            drawLed (g, { r.getX() + 22.0f, r.getCentreY() }, 5.0f, on ? 1.0f : 0.0f);
            g.setColour (on ? cream : creamDim);
            g.setFont (makeFont (15.0f, true, 0.18f));
            g.drawText (b.getButtonText(), r.withTrimmedLeft (40.0f), juce::Justification::centredLeft);
            return;
        }

        drawLed (g, { r.getX() + 10.0f, r.getCentreY() }, 4.5f, on ? 1.0f : 0.0f);
        g.setColour (on ? cream : creamDim);
        g.setFont (makeFont (12.0f, true, 0.1f));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (24.0f), juce::Justification::centredLeft);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down) override
    {
        using namespace Theme;
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (down ? 0xff0e0e10 : 0xff2b2b2e), 0.0f, r.getY(),
                                                 juce::Colour (0xff131315), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (highlighted ? orange.withAlpha (0.7f) : edge);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }
};
