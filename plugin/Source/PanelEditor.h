#pragma once
// Shared panel editor for the Leeloo / Tresses plugins: draws the panel art,
// jacks, buttons, LEDs and screws from a layout table, with 3D knobs on top.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <tuple>
#include <vector>

class PanelLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

// Invisible round click area over a panel button or jack.
class HotSpot : public juce::Component
{
public:
    std::function<void()> onClick, onLongPress, onDown, onUp;
    HotSpot() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void mouseDown (const juce::MouseEvent&) override { downAt = juce::Time::getMillisecondCounter(); if (onDown) onDown(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (onUp) onUp();
        if (e.getDistanceFromDragStart() > 6) return;
        const bool longPress = juce::Time::getMillisecondCounter() - downAt > 600;
        if (longPress && onLongPress) onLongPress();
        else if (onClick) onClick();
    }
    bool hitTest (int x, int y) override
    {
        return getLocalBounds().toFloat().getCentre().getDistanceFrom ({ (float) x, (float) y }) <= (float) getWidth() * 0.5f;
    }
private:
    juce::uint32 downAt = 0;
};

class PanelEditor : public juce::AudioProcessorEditor, protected juce::Timer
{
public:
    PanelEditor (juce::AudioProcessor&, juce::AudioProcessorValueTreeState&,
                 const void* imageData, int imageSize, float panelW, float panelH, int defaultWidth);
    ~PanelEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

protected:
    struct Screw { float x, y, r, angle; };
    juce::Slider& addKnob (const juce::String& paramId, float x, float y, float r, bool trim, double resetValue);
    HotSpot* addHot (float x, float y, float r, std::function<void()> fn, const juce::String& tip);
    juce::Rectangle<float> panelCircle (float x, float y, float r) const;
    void setParam (const juce::String& id, float plainValue);
    float getParam (const juce::String& id) const;
    static void drawGlow (juce::Graphics&, juce::Rectangle<float>, juce::Colour, float alpha, float width);
    static void drawLed (juce::Graphics&, juce::Rectangle<float>, juce::Colour, float level);

    // Overlays drawn above the knobs (LED colours, jack rings).
    virtual void paintGlows (juce::Graphics&) {}
    void timerCallback() override { repaint(); }

    // Layout filled in by the subclass constructor.
    std::vector<juce::Point<float>> jacks;          // drawn with jackRadius
    float jackRadius = 50.0f;
    std::vector<std::tuple<float, float, float>> blackButtons, whiteButtons, ledDomes;
    std::vector<Screw> screws;
    juce::String title, subtitle, credit;
    juce::Rectangle<float> titleArea, subtitleArea, creditArea;   // panel coordinates
    float titleSize = 70.0f, subtitleSize = 30.0f, creditSize = 15.0f;
    juce::Justification titleJust = juce::Justification::centred;

    juce::AudioProcessorValueTreeState& apvts;
    float PW, PH;

private:
    PanelLookAndFeel lnf;
    juce::Image panelImage;
    struct Knob { juce::Slider slider; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; float x, y, r; };
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<HotSpot>> hots;
    std::vector<std::tuple<HotSpot*, float, float, float>> hotPos;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PanelEditor)
};
