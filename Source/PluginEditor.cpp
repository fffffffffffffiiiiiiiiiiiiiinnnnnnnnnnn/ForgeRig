#include "PluginEditor.h"
#include <cmath>

ForgeLookAndFeel::ForgeLookAndFeel() {
    setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xfff2f4f8));
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff0d1015));
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff2c333f));
}

juce::Label* ForgeLookAndFeel::createSliderTextBox(juce::Slider& slider) {
    auto* l = juce::LookAndFeel_V4::createSliderTextBox(slider);
    l->setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    l->setJustificationType(juce::Justification::centred);
    return l;
}

void ForgeLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float rotaryStartAngle,
                                        float rotaryEndAngle, juce::Slider&) {
    const auto bounds = juce::Rectangle<float>((float) x, (float) y, (float) width, (float) height).reduced(6.0f);
    const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    // 1. Outer recessed track ring
    const float trackRadius = radius + 2.5f;
    juce::Path bgArc;
    bgArc.addCentredArc(cx, cy, trackRadius, trackRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(juce::Colour(0xff0b0e13));
    g.strokePath(bgArc, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // 2. Active glowing LED value arc
    if (sliderPos > 0.001f) {
        juce::Path valArc;
        valArc.addCentredArc(cx, cy, trackRadius, trackRadius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(juce::Colour(0xffff6b35).withAlpha(0.28f));
        g.strokePath(valArc, juce::PathStrokeType(6.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(juce::Colour(0xffff7b47));
        g.strokePath(valArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 3. Soft 3D cast drop shadow underneath knob
    g.setColour(juce::Colours::black.withAlpha(0.65f));
    g.fillEllipse(cx - radius + 1.0f, cy - radius + 5.0f, radius * 2.0f, radius * 2.0f);

    // 4. Outer dark anodized skirt with 3D top-to-bottom lighting
    const float skirtR = radius * 0.90f;
    juce::ColourGradient skirtGrad(juce::Colour(0xff3c4452), cx, cy - skirtR,
                                   juce::Colour(0xff12151b), cx, cy + skirtR, false);
    g.setGradientFill(skirtGrad);
    g.fillEllipse(cx - skirtR, cy - skirtR, skirtR * 2.0f, skirtR * 2.0f);

    g.setColour(juce::Colour(0xff090b0e));
    g.drawEllipse(cx - skirtR, cy - skirtR, skirtR * 2.0f, skirtR * 2.0f, 1.2f);

    // 5. Machined metallic inner cap with specular rim highlight
    const float capR = radius * 0.72f;
    juce::ColourGradient capGrad(juce::Colour(0xff525b6b), cx - capR * 0.4f, cy - capR * 0.8f,
                                 juce::Colour(0xff1e232c), cx + capR * 0.4f, cy + capR * 0.9f, false);
    g.setGradientFill(capGrad);
    g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

    // Specular bevel ring on top cap
    juce::ColourGradient rimGrad(juce::Colours::white.withAlpha(0.32f), cx, cy - capR,
                                 juce::Colours::black.withAlpha(0.45f), cx, cy + capR, false);
    g.setGradientFill(rimGrad);
    g.drawEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 1.3f);

    // 6. Glowing pointer line on knob face
    juce::Path pointer;
    const float pLen = capR * 0.78f;
    const float pStart = capR * 0.18f;
    pointer.addRoundedRectangle(-1.6f, -pLen, 3.2f, pLen - pStart, 1.5f);
    pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));

    g.setColour(juce::Colour(0xffff6b35).withAlpha(0.45f));
    g.fillPath(pointer);
    g.setColour(juce::Colour(0xffff9666));
    g.fillPath(pointer);
}

ForgeRigAudioProcessorEditor::ForgeRigAudioProcessorEditor(ForgeRigAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p) {
    setLookAndFeel(&forgeLookAndFeel);
    setSize(820, 470);

    title.setText("FORGERIG", juce::dontSendNotification);
    title.setFont(juce::Font(juce::FontOptions(32.0f, juce::Font::bold)));
    title.setColour(juce::Label::textColourId, juce::Colour(0xfff4f6fa));
    addAndMakeVisible(title);

    subtitle.setText("HIGH-GAIN AMP & STUDIO WORKSTATION", juce::dontSendNotification);
    subtitle.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    subtitle.setColour(juce::Label::textColourId, juce::Colour(0xffff7b47));
    addAndMakeVisible(subtitle);

    brandTag.setText("FORGE AUDIO // MK-I", juce::dontSendNotification);
    brandTag.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    brandTag.setJustificationType(juce::Justification::centredRight);
    brandTag.setColour(juce::Label::textColourId, juce::Colour(0xff8c96a6));
    addAndMakeVisible(brandTag);

    for (size_t i = 0; i < knobs.size(); ++i) {
        auto& s = knobs[i];
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 19);
        addAndMakeVisible(s);

        labels[i].setText(names[i], juce::dontSendNotification);
        labels[i].setJustificationType(juce::Justification::centred);
        labels[i].setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        labels[i].setColour(juce::Label::textColourId, juce::Colour(0xffcdd4df));
        addAndMakeVisible(labels[i]);

        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processor.parameters, ids[i], s);
    }
}

ForgeRigAudioProcessorEditor::~ForgeRigAudioProcessorEditor() {
    setLookAndFeel(nullptr);
}

void ForgeRigAudioProcessorEditor::drawRackScrew(juce::Graphics& g, float cx, float cy) const {
    const float r = 6.5f;
    g.setColour(juce::Colours::black.withAlpha(0.7f));
    g.fillEllipse(cx - r, cy - r + 1.0f, r * 2.0f, r * 2.0f);

    juce::ColourGradient screwGrad(juce::Colour(0xff5b6475), cx - r, cy - r,
                                   juce::Colour(0xff232832), cx + r, cy + r, false);
    g.setGradientFill(screwGrad);
    g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);

    g.setColour(juce::Colour(0xff101318));
    g.drawLine(cx - 3.5f, cy - 3.5f, cx + 3.5f, cy + 3.5f, 1.4f);
    g.drawLine(cx + 3.5f, cy - 3.5f, cx - 3.5f, cy + 3.5f, 1.4f);
}

void ForgeRigAudioProcessorEditor::drawRecessedModule(juce::Graphics& g, juce::Rectangle<float> bounds,
                                                      const juce::String& sectionTitle) const {
    // Bottom highlight lip (gives recessed 3D depth)
    g.setColour(juce::Colours::white.withAlpha(0.06f));
    g.fillRoundedRectangle(bounds.translated(0.0f, 1.5f), 10.0f);

    // Inset dark panel fill
    juce::ColourGradient panelGrad(juce::Colour(0xff13171e), bounds.getX(), bounds.getY(),
                                   juce::Colour(0xff191e27), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(panelGrad);
    g.fillRoundedRectangle(bounds, 10.0f);

    // Inner dark shadow border
    g.setColour(juce::Colour(0xff090b0f));
    g.drawRoundedRectangle(bounds, 10.0f, 1.5f);

    // Section header badge pill
    auto badge = juce::Rectangle<float>(bounds.getX() + 14.0f, bounds.getY() + 10.0f, 132.0f, 18.0f);
    g.setColour(juce::Colour(0xff222834));
    g.fillRoundedRectangle(badge, 4.0f);
    g.setColour(juce::Colour(0xffff7b47));
    g.fillRoundedRectangle(badge.getX(), badge.getY(), 3.5f, badge.getHeight(), 1.5f);

    g.setColour(juce::Colour(0xffdce2ec));
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText(sectionTitle, badge.withTrimmedLeft(9.0f), juce::Justification::centredLeft);
}

void ForgeRigAudioProcessorEditor::paint(juce::Graphics& g) {
    const auto full = getLocalBounds().toFloat();

    // 1. Main metallic chassis gradient
    juce::ColourGradient chassisGrad(juce::Colour(0xff262c37), 0.0f, 0.0f,
                                     juce::Colour(0xff14181f), 0.0f, full.getBottom(), false);
    g.setGradientFill(chassisGrad);
    g.fillAll();

    // Subtle horizontal brushed-metal grain lines
    g.setColour(juce::Colours::white.withAlpha(0.015f));
    for (int y = 0; y < getHeight(); y += 3)
        g.fillRect(0, y, getWidth(), 1);

    // Outer 3D chassis bevel border
    g.setColour(juce::Colours::white.withAlpha(0.10f));
    g.drawRect(full.reduced(0.5f), 1.0f);
    g.setColour(juce::Colours::black.withAlpha(0.8f));
    g.drawRect(full.reduced(1.5f), 1.0f);

    // 2. Top header bar & glowing amp power jewel light
    g.setColour(juce::Colour(0xff11141a));
    g.fillRect(0.0f, 0.0f, full.getWidth(), 78.0f);
    g.setColour(juce::Colour(0xffff6b35));
    g.fillRect(0.0f, 77.0f, full.getWidth(), 2.0f);

    // Glowing vintage pilot jewel light on far right of header
    const float ledX = full.getWidth() - 46.0f;
    const float ledY = 38.0f;
    g.setColour(juce::Colour(0xffff6b35).withAlpha(0.22f));
    g.fillEllipse(ledX - 16.0f, ledY - 16.0f, 32.0f, 32.0f);
    g.setColour(juce::Colour(0xffff6b35).withAlpha(0.45f));
    g.fillEllipse(ledX - 10.0f, ledY - 10.0f, 20.0f, 20.0f);
    juce::ColourGradient jewelGrad(juce::Colour(0xffffd2b8), ledX - 2.0f, ledY - 2.0f,
                                   juce::Colour(0xffff551a), ledX + 5.0f, ledY + 5.0f, true);
    g.setGradientFill(jewelGrad);
    g.fillEllipse(ledX - 6.5f, ledY - 6.5f, 13.0f, 13.0f);

    // 3. Recessed 3D modules for Preamp & Studio FX
    drawRecessedModule(g, juce::Rectangle<float>(22.0f, 94.0f, full.getWidth() - 44.0f, 172.0f), "PREAMP & TONE");
    drawRecessedModule(g, juce::Rectangle<float>(22.0f, 280.0f, full.getWidth() - 44.0f, 172.0f), "STUDIO FX RACK");

// 4. Corner rackmount screws
drawRackScrew(g, 13.0f, 13.0f);
drawRackScrew(g, full.getWidth() - 13.0f, 13.0f);
drawRackScrew(g, 13.0f, full.getHeight() - 13.0f);
drawRackScrew(g, full.getWidth() - 13.0f, full.getHeight() - 13.0f);
}
void ForgeRigAudioProcessorEditor::resized() {
title.setBounds(32, 14, 260, 38);
subtitle.setBounds(34, 49, 320, 18);
brandTag.setBounds(getWidth() - 230, 29, 165, 20);
const int x0 = 48, colWidth = 148, knobW = 92, knobH = 104;
for (int i = 0; i < 5; ++i) {
const int x = x0 + i * colWidth;
labels[(size_t) i].setBounds(x, 126, knobW, 18);
knobs[(size_t) i].setBounds(x, 144, knobW, knobH);
}
for (int i = 5; i < 10; ++i) {
const int x = x0 + (i - 5) * colWidth;
labels[(size_t) i].setBounds(x, 312, knobW, 18);
knobs[(size_t) i].setBounds(x, 330, knobW, knobH);
}
}

---

### Rebuild & Install
1. Commit both updated files (`Source/PluginEditor.h` and `Source/PluginEditor.cpp`) on GitHub.
2. Once the **Actions** build finishes, download the new zip and copy both `ForgeRig.component` and `ForgeRig.vst3` into your plugin folders.
3. Run your Terminal reset command:
   ```bash
   xattr -cr ~/Library/Audio/Plug-Ins/Components/ForgeRig.component ~/Library
