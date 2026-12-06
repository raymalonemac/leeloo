#include "PanelEditor.h"

/* ---------------- knob drawing (black ribbed skirt, white cap, pointer) ---------------- */
void PanelLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    const bool trim = s.getProperties()["trim"];
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float d = r.getWidth();
    const auto c = r.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    g.setColour (juce::Colours::black.withAlpha (0.38f));
    g.fillEllipse (r.translated (0.0f, d * 0.06f).expanded (d * 0.02f));

    juce::ColourGradient skirt (juce::Colour (0xff2c2d31), c.x, c.y - d * 0.3f, juce::Colour (0xff0d0d0f), c.x, c.y + d * 0.5f, false);
    g.setGradientFill (skirt);
    g.fillEllipse (r);
    if (! trim)
    {
        g.setColour (juce::Colour (0xff5d5f63).withAlpha (0.85f));
        for (int i = 0; i < 8; ++i)
        {
            const float a0 = angle + (float) i * juce::MathConstants<float>::twoPi / 8.0f + 0.14f;
            juce::Path seg;
            seg.addCentredArc (c.x, c.y, d * 0.36f, d * 0.36f, 0.0f, a0, a0 + 0.42f, true);
            g.strokePath (seg, juce::PathStrokeType (d * 0.075f));
        }
    }
    juce::ColourGradient hl (juce::Colours::white.withAlpha (0.26f), c.x - d * 0.16f, c.y - d * 0.28f,
                             juce::Colours::white.withAlpha (0.0f), c.x, c.y, true);
    g.setGradientFill (hl);
    g.fillEllipse (r);

    const auto cap = r.reduced (d * (trim ? 0.12f : 0.205f));
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillEllipse (cap.translated (0.0f, d * 0.02f));
    if (trim)
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff45484e), cap.getX() + cap.getWidth() * 0.4f, cap.getY() + cap.getHeight() * 0.3f,
                                                 juce::Colour (0xff0f1012), cap.getRight(), cap.getBottom(), true));
    else
    {
        juce::ColourGradient cg (juce::Colours::white, cap.getX() + cap.getWidth() * 0.4f, cap.getY() + cap.getHeight() * 0.3f,
                                 juce::Colour (0xffc9cdd3), cap.getRight(), cap.getBottom(), true);
        cg.addColour (0.4, juce::Colour (0xfff7f8fa));
        g.setGradientFill (cg);
    }
    g.fillEllipse (cap);

    const float pw = d * (trim ? 0.09f : 0.15f);
    const float pl = d * (trim ? 0.40f : 0.46f);
    juce::Path ptr;
    ptr.addRoundedRectangle (-pw * 0.5f, -d * 0.5f + d * (trim ? 0.07f : 0.015f), pw, pl, pw * 0.2f);
    ptr.applyTransform (juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillPath (ptr, juce::AffineTransform::translation (0.0f, d * 0.012f));
    g.setColour (s.isMouseOverOrDragging() ? juce::Colour (0xffd8fbf2) : juce::Colour (0xfff4f5f7));
    g.fillPath (ptr);
}

/* ---------------- editor ---------------- */
PanelEditor::PanelEditor (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& state,
                          const void* imageData, int imageSize, float panelW, float panelH, int defaultWidth)
    : AudioProcessorEditor (&p), apvts (state), PW (panelW), PH (panelH)
{
    panelImage = juce::ImageCache::getFromMemory (imageData, imageSize);
    setResizable (true, true);
    const int minW = juce::jmax (220, (int) (defaultWidth * 0.6f));
    setResizeLimits (minW, (int) ((float) minW * PH / PW), defaultWidth * 3, (int) ((float) defaultWidth * 3.0f * PH / PW));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio (PW / PH);
    setSize (defaultWidth, (int) ((float) defaultWidth * PH / PW));
    startTimerHz (30);
}

PanelEditor::~PanelEditor()
{
    for (auto& k : knobs) k->slider.setLookAndFeel (nullptr);
}

juce::Slider& PanelEditor::addKnob (const juce::String& paramId, float x, float y, float r, bool trim, double resetValue)
{
    auto k = std::make_unique<Knob>();
    k->x = x; k->y = y; k->r = r;
    auto& s = k->slider;
    s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (juce::degreesToRadians (-150.0f), juce::degreesToRadians (150.0f), true);
    s.setLookAndFeel (&lnf);
    s.getProperties().set ("trim", trim);
    s.setPopupDisplayEnabled (true, true, this);
    s.setMouseDragSensitivity (220);
    addAndMakeVisible (s);
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, s);
    s.setDoubleClickReturnValue (true, resetValue);
    knobs.push_back (std::move (k));
    resized();
    return knobs.back()->slider;
}

HotSpot* PanelEditor::addHot (float x, float y, float r, std::function<void()> fn, const juce::String& tip)
{
    auto h = std::make_unique<HotSpot>();
    h->onClick = std::move (fn);
    h->setTitle (tip);
    h->setHelpText (tip);
    addAndMakeVisible (*h);
    hotPos.emplace_back (h.get(), x, y, r);
    hots.push_back (std::move (h));
    resized();
    return hots.back().get();
}

juce::Rectangle<float> PanelEditor::panelCircle (float x, float y, float r) const
{
    const float sx = (float) getWidth() / PW, sy = (float) getHeight() / PH;
    return { (x - r) * sx, (y - r) * sy, 2.0f * r * sx, 2.0f * r * sy };
}

void PanelEditor::resized()
{
    for (auto& k : knobs) k->slider.setBounds (panelCircle (k->x, k->y, k->r).toNearestInt());
    for (auto& [h, x, y, r] : hotPos) h->setBounds (panelCircle (x, y, r).toNearestInt());
}

void PanelEditor::setParam (const juce::String& id, float plainValue)
{
    if (auto* prm = apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
        prm->endChangeGesture();
    }
    repaint();
}

float PanelEditor::getParam (const juce::String& id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    return 0.0f;
}

void PanelEditor::drawGlow (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float alpha, float width)
{
    if (alpha <= 0.01f) return;
    for (int k = 4; k >= 1; --k)
    {
        g.setColour (c.withAlpha (alpha * 0.12f));
        g.drawEllipse (r.expanded ((float) k * width * 0.6f), width * 1.2f);
    }
    g.setColour (c.withAlpha (alpha));
    g.drawEllipse (r, width);
}

void PanelEditor::drawLed (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float level)
{
    if (level <= 0.01f) return;
    juce::ColourGradient glow (c.withAlpha (0.55f * level), r.getCentreX(), r.getCentreY(),
                               c.withAlpha (0.0f), r.getCentreX() + r.getWidth() * 1.4f, r.getCentreY(), true);
    g.setGradientFill (glow);
    g.fillEllipse (r.expanded (r.getWidth() * 1.2f));
    juce::ColourGradient dome (juce::Colours::white.withAlpha (level), r.getX() + r.getWidth() * 0.45f, r.getY() + r.getHeight() * 0.4f,
                               c.withAlpha (level), r.getRight(), r.getBottom(), true);
    g.setGradientFill (dome);
    g.fillEllipse (r);
}

void PanelEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.fillAll (juce::Colour (0xffe4e8ee));
    g.drawImage (panelImage, b, juce::RectanglePlacement::stretchToFit);
    const float s = b.getWidth() / PW;

    for (auto pt : jacks)
    {
        const auto r = panelCircle (pt.x, pt.y, jackRadius);
        const auto c = r.getCentre();
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (r.translated (0.0f, 4.0f * s));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f4f7), r.getX() + r.getWidth() * 0.35f, r.getY() + r.getHeight() * 0.28f,
                                                 juce::Colour (0xff9aa1aa), r.getRight(), r.getBottom(), true));
        g.fillEllipse (r);
        g.setColour (juce::Colour (0xff8a9099).withAlpha (0.8f));
        for (int i = 0; i < 40; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 40.0f;
            g.drawLine (c.x + std::cos (a) * r.getWidth() * 0.33f, c.y + std::sin (a) * r.getWidth() * 0.33f,
                        c.x + std::cos (a) * r.getWidth() * 0.5f, c.y + std::sin (a) * r.getWidth() * 0.5f, juce::jmax (0.6f, 1.6f * s));
        }
        g.setColour (juce::Colour (0xffe4e7eb)); g.fillEllipse (r.reduced (r.getWidth() * 0.19f));
        g.setColour (juce::Colour (0xff17181b)); g.fillEllipse (r.reduced (r.getWidth() * 0.29f));
        g.setColour (juce::Colour (0xff030303)); g.fillEllipse (r.reduced (r.getWidth() * 0.31f));
    }
    for (auto& [x, y, rad] : blackButtons)
    {
        const auto r = panelCircle (x, y, rad);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillEllipse (r.translated (0.0f, 4.0f * s));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff55585e), r.getX() + r.getWidth() * 0.4f, r.getY() + r.getHeight() * 0.32f,
                                                 juce::Colour (0xff08090a), r.getRight(), r.getBottom(), true));
        g.fillEllipse (r);
    }
    for (auto& [x, y, rad] : whiteButtons)
    {
        const auto r = panelCircle (x, y, rad);
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.fillEllipse (r.translated (0.0f, 5.0f * s));
        juce::ColourGradient wg (juce::Colours::white, r.getX() + r.getWidth() * 0.42f, r.getY() + r.getHeight() * 0.34f,
                                 juce::Colour (0xffc8ccd1), r.getRight(), r.getBottom(), true);
        g.setGradientFill (wg);
        g.fillEllipse (r);
    }
    for (auto& [x, y, rad] : ledDomes)
    {
        const auto r = panelCircle (x, y, rad);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, r.getX() + r.getWidth() * 0.4f, r.getY() + r.getHeight() * 0.34f,
                                                 juce::Colour (0xffaaa498), r.getRight(), r.getBottom(), true));
        g.fillEllipse (r);
    }
    for (auto& sc : screws)
    {
        const auto r = panelCircle (sc.x, sc.y, sc.r);
        const auto c = r.getCentre();
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillEllipse (r.translated (0.0f, 3.0f * s));
        g.setColour (juce::Colour (0xff2c2e32));
        g.fillEllipse (r);
        g.setColour (juce::Colour (0xff4a4d53));
        for (int k = 0; k < 40; ++k)
        {
            const float a = (float) k * juce::MathConstants<float>::twoPi / 40.0f;
            g.drawLine (c.x + std::cos (a) * r.getWidth() * 0.3f, c.y + std::sin (a) * r.getWidth() * 0.3f,
                        c.x + std::cos (a) * r.getWidth() * 0.5f, c.y + std::sin (a) * r.getWidth() * 0.5f, juce::jmax (0.5f, 1.4f * s));
        }
        const auto head = r.reduced (r.getWidth() * 0.24f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a6d73), head.getX() + head.getWidth() * 0.4f, head.getY() + head.getHeight() * 0.32f,
                                                 juce::Colour (0xff18191c), head.getRight(), head.getBottom(), true));
        g.fillEllipse (head);
        const float a = juce::degreesToRadians (sc.angle * 2.0f);
        g.setColour (juce::Colour (0xff070708));
        for (float rot : { a, a + juce::MathConstants<float>::halfPi })
        {
            juce::Path slot;
            slot.addRoundedRectangle (-head.getWidth() * 0.31f, -head.getWidth() * 0.08f, head.getWidth() * 0.62f, head.getWidth() * 0.16f, 1.0f);
            g.fillPath (slot, juce::AffineTransform::rotation (rot).translated (c.x, c.y));
        }
    }
    auto toScreen = [&] (juce::Rectangle<float> pr) { return juce::Rectangle<float> (pr.getX() * s, pr.getY() * s, pr.getWidth() * s, pr.getHeight() * s).toNearestInt(); };
    g.setColour (juce::Colour (0xff2a2d33));
    g.setFont (juce::Font (juce::FontOptions (titleSize * s)));
    g.drawFittedText (title, toScreen (titleArea), titleJust, 1);
    if (subtitle.isNotEmpty())
    {
        g.setFont (juce::Font (juce::FontOptions (subtitleSize * s)));
        g.drawFittedText (subtitle, toScreen (subtitleArea), juce::Justification::centredRight, 1);
    }
    g.setColour (juce::Colour (0xff6b6f78));
    g.setFont (juce::Font (juce::FontOptions (creditSize * s)));
    g.drawFittedText (credit, toScreen (creditArea), juce::Justification::centred, 2);
}

void PanelEditor::paintOverChildren (juce::Graphics& g) { paintGlows (g); }
