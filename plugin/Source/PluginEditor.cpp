#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
// Panel coordinates (1600 x 1192), fitted to the drill layer of the panel file.
const float TRIMX[10] = { 355.1f, 475.7f, 596.2f, 716.8f, 837.4f, 1017.9f, 1138.5f, 1259.0f, 1379.7f, 1500.2f };
const juce::Colour MINT (0xff5ef2c8), PINK (0xffff8fd1), TEAL (0xff2fb8c4), ORANGE (0xfff0993c), GREEN (0xff7ee0a8), RED (0xffdc3b63);
}

LeelooEditor::LeelooEditor (LeelooProcessor& p)
    : PanelEditor (p, p.apvts, BinaryData::panel_jpg, BinaryData::panel_jpgSize, 1600.0f, 1192.0f, 720), proc (p)
{
    // hardware
    for (auto pt : { juce::Point<float> (98.8f, 597.0f), { 210.7f, 597.0f }, { 98.8f, 741.3f }, { 210.7f, 741.3f },
                     { 98.8f, 885.7f }, { 210.7f, 885.7f }, { 98.8f, 1030.0f }, { 210.7f, 1030.0f } })
        jacks.push_back (pt);
    for (float x : TRIMX) jacks.push_back ({ x, 1030.0f });
    jackRadius = 38.0f;
    whiteButtons.emplace_back (154.8f, 405.7f, 40.0f);
    ledDomes.emplace_back (596.2f, 535.2f, 15.0f);
    ledDomes.emplace_back (1259.0f, 535.2f, 15.0f);
    screws = { { 69.1f, 27.4f, 21.0f, 13.0f }, { 1529.7f, 27.4f, 21.0f, -21.0f }, { 69.0f, 1163.5f, 21.0f, 37.0f }, { 1529.8f, 1163.6f, 21.0f, -4.0f } };
    title = "Leeloo"; titleArea = { 112, 14, 600, 100 }; titleSize = 74.0f; titleJust = juce::Justification::centredLeft;
    subtitle = "modal voice"; subtitleArea = { 1000, 26, 470, 70 }; subtitleSize = 30.0f;
    credit = juce::CharPointer_UTF8 ("Panel design & DSP: Elements by \xc3\x89milie Gillet \xc2\xb7 art CC BY-SA 3.0 \xc2\xb7 code MIT");
    creditArea = { 300, 1122, 1000, 30 }; creditSize = 17.0f;

    // knobs
    const float top = 60.0f, big = 92.0f, mid = 60.0f, trim = 40.0f;
    addKnob ("contour", 154.7f, 196.5f, top, false, 0.5);
    addKnob ("bow", 375.3f, 196.5f, top, false, 0.0);
    addKnob ("blow", 596.2f, 196.5f, top, false, 0.0);
    addKnob ("strike", 817.2f, 196.5f, top, false, 0.8);
    addKnob ("coarse", 1038.1f, 196.5f, top, false, 0.5);
    addKnob ("fine", 1259.0f, 196.5f, top, false, 0.0);
    addKnob ("fmAmount", 1480.0f, 196.5f, trim + 6.0f, true, 0.0);
    addKnob ("flow", 443.1f, 448.4f, big, false, 0.5);
    addKnob ("mallet", 749.4f, 448.3f, big, false, 0.5);
    addKnob ("geometry", 1105.9f, 448.4f, big, false, 0.4);
    addKnob ("brightness", 1412.2f, 448.4f, big, false, 0.5);
    addKnob ("bowTimbre", 375.4f, 700.2f, mid, false, 0.5);
    addKnob ("blowTimbre", 596.3f, 700.2f, mid, false, 0.5);
    addKnob ("strikeTimbre", 817.2f, 700.2f, mid, false, 0.5);
    addKnob ("damping", 1038.1f, 700.2f, mid, false, 0.6);
    addKnob ("position", 1259.0f, 700.2f, mid, false, 0.3);
    addKnob ("space", 1480.0f, 700.2f, mid, false, 0.4);
    for (int i = 0; i < LeelooProcessor::kNumTrims; ++i)
        addKnob (LeelooProcessor::kTrimIds[i], TRIMX[i], 885.7f, trim, true, 0.0);

    // PLAY (hold), with a long press cycling the resonator model
    auto* play = addHot (154.8f, 405.7f, 42.0f, nullptr, "Play (hold). Long press: next resonator");
    play->onDown = [this] { proc.playButton.store (true); };
    play->onUp = [this] { proc.playButton.store (false); };
    play->onLongPress = [this] { setParam ("model", (float) (((int) getParam ("model") + 1) % 3)); };

    addHot (98.8f, 597.0f, 34.0f, [this] { proc.knobPitchRequest.store (true); }, "Back to the COARSE knob pitch");
    addHot (98.8f, 885.7f, 34.0f, [this] { setParam ("audioIn", (float) (((int) getParam ("audioIn")) ^ 1)); }, "Audio in excites BLOW");
    addHot (210.7f, 885.7f, 34.0f, [this] { setParam ("audioIn", (float) (((int) getParam ("audioIn")) ^ 2)); }, "Audio in excites STRIKE");
    addHot (98.8f, 1030.0f, 34.0f, [this] { setParam ("outL", getParam ("outL") > 0.5f ? 0.0f : 1.0f); }, "OUT L");
    addHot (210.7f, 1030.0f, 34.0f, [this] { setParam ("outR", getParam ("outR") > 0.5f ? 0.0f : 1.0f); }, "OUT R");
}

void LeelooEditor::paintGlows (juce::Graphics& g)
{
    const float s = (float) getWidth() / PW;
    const bool playing = proc.playButton.load();
    if (playing)
        drawGlow (g, panelCircle (154.8f, 405.7f, 40.0f), MINT, 0.9f, 5.0f * s);
    drawLed (g, panelCircle (596.2f, 535.2f, 16.0f), GREEN, juce::jmin (1.0f, proc.exciterLevel.load() * 1.6f));
    drawLed (g, panelCircle (1259.0f, 535.2f, 16.0f), RED, juce::jmin (1.0f, proc.resonatorLevel.load() * 1.6f));

    const float lfo = proc.lfoValue.load();
    for (int i = 0; i < LeelooProcessor::kNumTrims; ++i)
    {
        const float d = getParam (LeelooProcessor::kTrimIds[i]);
        const float a = std::abs (d) * (0.35f + 0.65f * (lfo * (d >= 0 ? 1.0f : -1.0f) * 0.5f + 0.5f));
        drawGlow (g, panelCircle (TRIMX[i], 1030.0f, 32.0f), d >= 0 ? MINT : PINK, a, 3.5f * s);
    }
    const float fm = getParam ("fmAmount");
    drawGlow (g, panelCircle (210.7f, 597.0f, 32.0f), fm >= 0 ? MINT : PINK, std::abs (fm) * (0.35f + 0.65f * (lfo * 0.5f + 0.5f)), 3.5f * s);
    if (proc.noteMode.load()) drawGlow (g, panelCircle (98.8f, 597.0f, 32.0f), TEAL, 0.9f, 3.5f * s);
    const int route = proc.hasAudioInput() ? (int) getParam ("audioIn") : 0;
    if (route & 1) drawGlow (g, panelCircle (98.8f, 885.7f, 32.0f), ORANGE, 0.9f, 3.5f * s);
    if (route & 2) drawGlow (g, panelCircle (210.7f, 885.7f, 32.0f), ORANGE, 0.9f, 3.5f * s);
    if (getParam ("outL") > 0.5f) drawGlow (g, panelCircle (98.8f, 1030.0f, 32.0f), juce::Colour (0xff16968c), 0.9f, 3.5f * s);
    if (getParam ("outR") > 0.5f) drawGlow (g, panelCircle (210.7f, 1030.0f, 32.0f), juce::Colour (0xff6a4fd6), 0.9f, 3.5f * s);
}
