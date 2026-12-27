#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

namespace MixLens
{
    namespace Palette
    {
        static const juce::Colour bgDark       { 0xFF0C0C12 };
        static const juce::Colour bgPanel      { 0xFF151520 };
        static const juce::Colour bgPanelAlt   { 0xFF1C1C2B };
        static const juce::Colour borderMuted  { 0xFF2D2D44 };
        static const juce::Colour neonPurple   { 0xFF9B4DFF };
        static const juce::Colour neonViolet   { 0xFFC06CFF };
        static const juce::Colour electricBlue { 0xFF3B82F6 };
        static const juce::Colour neonCyan     { 0xFF00D4FF };
        static const juce::Colour alertRed     { 0xFFFF3B5C };
        static const juce::Colour alertYellow  { 0xFFFFB82E };
        static const juce::Colour statusGreen  { 0xFF22E58A };
        static const juce::Colour textPrimary  { 0xFFF2F4F8 };
        static const juce::Colour textMuted    { 0xFF969CB4 };
    }

    class MixLensLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        MixLensLookAndFeel();

        void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                              float sliderPosProportional, float rotaryStartAngle,
                              float rotaryEndAngle, juce::Slider& slider) override;

        void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                              bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

        void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                  const juce::Colour& backgroundColour,
                                  bool shouldDrawButtonAsHighlighted,
                                  bool shouldDrawButtonAsDown) override;

        void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                          int buttonX, int buttonY, int buttonW, int buttonH,
                          juce::ComboBox& box) override;

        static void drawPanel(juce::Graphics& g, juce::Rectangle<int> bounds,
                              juce::Colour borderCol = Palette::borderMuted,
                              float cornerRadius = 8.0f);
    };
}
