#include "LookAndFeel.h"

namespace MixLens
{
    MixLensLookAndFeel::MixLensLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, Palette::bgDark);
        setColour(juce::Label::textColourId, Palette::textPrimary);
        setColour(juce::ComboBox::backgroundColourId, Palette::bgPanelAlt);
        setColour(juce::ComboBox::textColourId, Palette::textPrimary);
        setColour(juce::ComboBox::outlineColourId, Palette::neonPurple.withAlpha(0.6f));
        setColour(juce::PopupMenu::backgroundColourId, Palette::bgPanel);
        setColour(juce::PopupMenu::textColourId, Palette::textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::neonPurple.withAlpha(0.4f));
        setColour(juce::TextEditor::backgroundColourId, Palette::bgPanelAlt);
        setColour(juce::TextEditor::textColourId, Palette::textPrimary);
        setColour(juce::TextEditor::outlineColourId, Palette::borderMuted);
        setColour(juce::TextEditor::focusedOutlineColourId, Palette::neonCyan);
    }

    void MixLensLookAndFeel::drawPanel(juce::Graphics& g, juce::Rectangle<int> bounds,
                                       juce::Colour borderCol, float cornerRadius)
    {
        auto r = bounds.toFloat().reduced(0.5f);
        g.setColour(Palette::bgPanel);
        g.fillRoundedRectangle(r, cornerRadius);
        g.setColour(borderCol);
        g.drawRoundedRectangle(r, cornerRadius, 1.2f);
    }

    void MixLensLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                              float sliderPos, float rotaryStartAngle,
                                              float rotaryEndAngle, juce::Slider& /*slider*/)
    {
        const float radius = static_cast<float>(juce::jmin(width / 2, height / 2)) - 5.0f;
        const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        // Background track arc
        juce::Path bgArc;
        bgArc.addCentredArc(cx, cy, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(Palette::borderMuted);
        g.strokePath(bgArc, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Active glowing value arc
        juce::Path valArc;
        valArc.addCentredArc(cx, cy, radius, radius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(Palette::neonPurple.withAlpha(0.35f));
        g.strokePath(valArc, juce::PathStrokeType(7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(Palette::neonViolet);
        g.strokePath(valArc, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Inner metallic dial
        const float innerR = radius * 0.72f;
        juce::ColourGradient grad(juce::Colour(0xFF2B2B3D), cx, cy - innerR,
                                  juce::Colour(0xFF12121B), cx, cy + innerR, false);
        g.setGradientFill(grad);
        g.fillEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f);
        g.setColour(Palette::borderMuted.brighter(0.2f));
        g.drawEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f, 1.0f);

        // Pointer indicator
        juce::Path p;
        const float pLen = innerR * 0.65f;
        p.addRoundedRectangle(-1.6f, -innerR + 3.0f, 3.2f, pLen, 1.5f);
        p.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));
        g.setColour(Palette::neonCyan);
        g.fillPath(p);
    }

    void MixLensLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                                              bool /*highlighted*/, bool /*down*/)
    {
        const auto bounds = button.getLocalBounds().toFloat();
        const bool on = button.getToggleState();

        const float pillW = 36.0f;
        const float pillH = 18.0f;
        const float pillX = bounds.getRight() - pillW - 2.0f;
        const float pillY = bounds.getCentreY() - pillH * 0.5f;
        const juce::Rectangle<float> pill(pillX, pillY, pillW, pillH);

        g.setColour(on ? Palette::neonPurple : Palette::borderMuted);
        g.fillRoundedRectangle(pill, pillH * 0.5f);

        const float knobD = pillH - 4.0f;
        const float knobX = on ? (pill.getRight() - knobD - 2.0f) : (pill.getX() + 2.0f);
        g.setColour(Palette::textPrimary);
        g.fillEllipse(knobX, pillY + 2.0f, knobD, knobD);

        if (button.getButtonText().isNotEmpty())
        {
            g.setColour(Palette::textPrimary);
            g.setFont(juce::Font(juce::FontOptions(12.5f)));
            g.drawText(button.getButtonText(),
                       bounds.withTrimmedRight(pillW + 8.0f).toNearestInt(),
                       juce::Justification::centredLeft, true);
        }
    }

    void MixLensLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                                  const juce::Colour& /*backgroundColour*/,
                                                  bool highlighted, bool down)
    {
        auto r = button.getLocalBounds().toFloat().reduced(0.5f);
        const bool toggled = button.getToggleState();

        juce::Colour fill = toggled ? Palette::neonPurple.withAlpha(0.85f) : Palette::bgPanelAlt;
        if (down) fill = fill.brighter(0.15f);
        else if (highlighted) fill = fill.brighter(0.08f);

        g.setColour(fill);
        g.fillRoundedRectangle(r, 6.0f);

        g.setColour(toggled ? Palette::neonViolet : Palette::borderMuted);
        g.drawRoundedRectangle(r, 6.0f, 1.2f);
    }

    void MixLensLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                                          int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                                          juce::ComboBox& /*box*/)
    {
        auto r = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
        g.setColour(Palette::bgPanelAlt);
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(Palette::neonPurple.withAlpha(0.65f));
        g.drawRoundedRectangle(r, 6.0f, 1.2f);

        juce::Path arrow;
        const float ax = static_cast<float>(width) - 14.0f;
        const float ay = static_cast<float>(height) * 0.5f;
        arrow.addTriangle(ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
        g.setColour(Palette::textMuted);
        g.fillPath(arrow);
    }
}
