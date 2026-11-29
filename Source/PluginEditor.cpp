#include "PluginEditor.h"
#include <cmath>

ForgeLookAndFeel::ForgeLookAndFeel() {
    setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xfff2f4f8));
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff0b0e13));
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff2c333f));
}

void ForgeLookAndFeel::setAccentColour(juce::Colour c, juce::Colour capTop, juce::Colour capBot) {
    accentColour = c;
    capTopColour = capTop;
    capBotColour = capBot;
}

juce::Label* ForgeLookAndFeel::createSliderTextBox(juce::Slider& slider) {
    auto* l = juce::LookAndFeel_V4::createSliderTextBox(slider);
    l->setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    l->setJustificationType(juce::Justification::centred);
    return l;
}

void ForgeLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                                        bool, bool) {
    const auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
    const bool on = button.getToggleState();

    g.setColour(juce::Colour(0xff0b0e13));
    g.fillRoundedRectangle(bounds, 5.0f);
    g.setColour(on ? accentColour : juce::Colour(0xff384152));
    g.drawRoundedRectangle(bounds, 5.0f, 1.3f);

    // Mini LED indicator inside toggle switch
    const float ledR = 4.5f;
    const float ledX = bounds.getX() + 14.0f;
    const float ledY = bounds.getCentreY();
    if (on) {
        g.setColour(accentColour.withAlpha(0.35f));
        g.fillEllipse(ledX - 8.0f, ledY - 8.0f, 16.0f, 16.0f);
    }
    g.setColour(on ? accentColour.brighter(0.3f) : juce::Colour(0xff262c36));
    g.fillEllipse(ledX - ledR, ledY - ledR, ledR * 2.0f, ledR * 2.0f);

    g.setColour(on ? juce::Colours::white : juce::Colour(0xff9aa3b2));
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText(button.getButtonText(), bounds.withTrimmedLeft(24.0f), juce::Justification::centredLeft);
}

void ForgeLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float rotaryStartAngle,
                                        float rotaryEndAngle, juce::Slider&) {
    const auto bounds = juce::Rectangle<float>((float) x, (float) y, (float) width, (float) height).reduced(6.0f);
    const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    const float trackRadius = radius + 2.5f;
    juce::Path bgArc;
    bgArc.addCentredArc(cx, cy, trackRadius, trackRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(juce::Colour(0xff0b0e13));
    g.strokePath(bgArc, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (sliderPos > 0.001f) {
        juce::Path valArc;
        valArc.addCentredArc(cx, cy, trackRadius, trackRadius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(accentColour.withAlpha(0.28f));
        g.strokePath(valArc, juce::PathStrokeType(6.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(accentColour);
        g.strokePath(valArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setColour(juce::Colours::black.withAlpha(0.68f));
    g.fillEllipse(cx - radius + 1.0f, cy - radius + 5.0f, radius * 2.0f, radius * 2.0f);

    const float skirtR = radius * 0.90f;
    juce::ColourGradient skirtGrad(juce::Colour(0xff383f4d), cx, cy - skirtR,
                                   juce::Colour(0xff101318), cx, cy + skirtR, false);
    g.setGradientFill(skirtGrad);
    g.fillEllipse(cx - skirtR, cy - skirtR, skirtR * 2.0f, skirtR * 2.0f);

    g.setColour(juce::Colour(0xff080a0d));
    g.drawEllipse(cx - skirtR, cy - skirtR, skirtR * 2.0f, skirtR * 2.0f, 1.2f);

    const float capR = radius * 0.72f;
    juce::ColourGradient capGrad(capTopColour, cx - capR * 0.4f, cy - capR * 0.8f,
                                 capBotColour, cx + capR * 0.4f, cy + capR * 0.9f, false);
    g.setGradientFill(capGrad);
    g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

    juce::ColourGradient rimGrad(juce::Colours::white.withAlpha(0.35f), cx, cy - capR,
                                 juce::Colours::black.withAlpha(0.45f), cx, cy + capR, false);
    g.setGradientFill(rimGrad);
    g.drawEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 1.3f);

    juce::Path pointer;
    const float pLen = capR * 0.78f;
    const float pStart = capR * 0.18f;
    pointer.addRoundedRectangle(-1.6f, -pLen, 3.2f, pLen - pStart, 1.5f);
    pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));

    g.setColour(accentColour.brighter(0.35f));
    g.fillPath(pointer);
}

AmpTheme ForgeRigAudioProcessorEditor::getThemeForModel(int index) const {
    switch (index) {
        case 0: // Fender Blackface / Spring
            return {
                "TWEED / BLACKFACE 65",
                "AMERICAN TUBE CLEAN & SPRING REVERB",
                juce::Colour(0xff1a1d24), juce::Colour(0xff0f1116),
                juce::Colour(0xff141923), juce::Colour(0xff0c1017),
                juce::Colour(0xff38bdf8), // Fender blue jewel
                juce::Colour(0xff4a5568), juce::Colour(0xff1a202c),
                juce::Colour(0xffe2e8f0)
            };
        case 2: // Soldano SLO-100
            return {
                "SLO-100 SUPER LEAD",
                "BOUTIQUE CASCADING HIGH-GAIN OVERDRIVE",
                juce::Colour(0xff2c313c), juce::Colour(0xff181b22),
                juce::Colour(0xff3b4252), juce::Colour(0xff20242e),
                juce::Colour(0xffc084fc), // Soldano violet
                juce::Colour(0xff718096), juce::Colour(0xff2d3748),
                juce::Colour(0xfff8fafc)
            };
        case 3: // Orange Rockerverb
            return {
                "ROCKERVERB MK-III",
                "BRITISH CLASS-A THICK CRUNCH HEAD",
                juce::Colour(0xffc2410c), juce::Colour(0xff7c2d12), // Orange Tolex
                juce::Colour(0xfff5f0e6), juce::Colour(0xffe2d9c8), // Cream faceplate
                juce::Colour(0xffea580c),
                juce::Colour(0xff292524), juce::Colour(0xff0c0a09),
                juce::Colour(0xff1c1917) // Dark text on cream faceplate
            };
        case 4: // Mesa Boogie Dual Rectifier
            return {
                "DUAL RECTIFIER SOLO",
                "MODERN HIGH-GAIN TREADPLATE HEAD",
                juce::Colour(0xff18181b), juce::Colour(0xff09090b),
                juce::Colour(0xff27272a), juce::Colour(0xff121214),
                juce::Colour(0xffef4444), // Crimson red
                juce::Colour(0xff52525b), juce::Colour(0xff18181b),
                juce::Colour(0xfff4f4f5)
            };
        case 1: // Marshall JCM800 (2203 / 2204)
        default:
            return {
                "BRIT JCM800 2203",
                "CLASSIC BRITISH MASTER VOLUME HEAD",
                juce::Colour(0xff23201c), juce::Colour(0xff141210),
                juce::Colour(0xffb58938), juce::Colour(0xff78561c), // Gold brass panel
                juce::Colour(0xfffbbf24),
                juce::Colour(0xff292524), juce::Colour(0xff0c0a09),
                juce::Colour(0xff14110e) // Dark text on gold faceplate
            };
    }
}

ForgeRigAudioProcessorEditor::ForgeRigAudioProcessorEditor(ForgeRigAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p) {
    setLookAndFeel(&forgeLookAndFeel);
    setSize(840, 495);

    title.setText("FORGERIG", juce::dontSendNotification);
    title.setFont(juce::Font(juce::FontOptions(30.0f, juce::Font::bold)));
    title.setColour(juce::Label::textColourId, juce::Colour(0xfff4f6fa));
    addAndMakeVisible(title);

    subtitle.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    addAndMakeVisible(subtitle);

    for (size_t i = 0; i < ampHeadButtons.size(); ++i) {
        auto& btn = ampHeadButtons[i];
        btn.setButtonText(ampShortNames[i]);
        btn.setClickingTogglesState(false);
        btn.onClick = [this, i] { selectAmpModel((int) i); };
        addAndMakeVisible(btn);
    }

    boostButton.setButtonText("HI-GAIN BOOST");
    addAndMakeVisible(boostButton);
    boostAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor.parameters, "BOOST", boostButton);

    for (size_t i = 0; i < knobs.size(); ++i) {
        auto& s = knobs[i];
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 19);
        addAndMakeVisible(s);

        labels[i].setText(names[i], juce::dontSendNotification);
        labels[i].setJustificationType(juce::Justification::centred);
        labels[i].setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        addAndMakeVisible(labels[i]);

        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processor.parameters, ids[i], s);
    }

    currentAmpIndex = (int) std::round(processor.parameters.getRawParameterValue("AMP_MODEL")->load());
    startTimerHz(15);
}

ForgeRigAudioProcessorEditor::~ForgeRigAudioProcessorEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void ForgeRigAudioProcessorEditor::selectAmpModel(int index) {
    if (auto* param = processor.parameters.getParameter("AMP_MODEL")) {
        param->beginChangeGesture();
        param->setValueNotifyingHost(param->convertTo0to1((float) index));
        param->endChangeGesture();
    }
    currentAmpIndex = index;
    repaint();
}

void ForgeRigAudioProcessorEditor::timerCallback() {
    const int hostModel = (int) std::round(processor.parameters.getRawParameterValue("AMP_MODEL")->load());
Use code with caution.
if (hostModel != currentAmpIndex) {
currentAmpIndex = hostModel;
repaint();
}
}
void ForgeRigAudioProcessorEditor::drawRackScrew(juce::Graphics& g, float cx, float cy) const {
const float r = 6.5f;
g.setColour(juce::Colours::black.withAlpha(0.7f));
g.fillEllipse(cx - r, cy - r + 1.0f, r * 2.0f, r * 2.0f);
juce::ColourGradient screwGrad(juce::Colour(0xff64748b), cx - r, cy - r,
juce::Colour(0xff1e293b), cx + r, cy + r, false);
g.setGradientFill(screwGrad);
g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
g.setColour(juce::Colour(0xff0f172a));
g.drawLine(cx - 3.5f, cy - 3.5f, cx + 3.5f, cy + 3.5f, 1.4f);
g.drawLine(cx + 3.5f, cy - 3.5f, cx - 3.5f, cy + 3.5f, 1.4f);
}
void ForgeRigAudioProcessorEditor::drawAmpHeadFaceplate(juce::Graphics& g, juce::Rectangle bounds,
const AmpTheme& theme) const {
// 3D drop shadow under interchangeable amp head
g.setColour(juce::Colours::black.withAlpha(0.55f));
g.fillRoundedRectangle(bounds.translated(0.0f, 3.0f), 10.0f);
// Metallic/Tolex faceplate fill
juce::ColourGradient faceGrad(theme.faceplateTop, bounds.getX(), bounds.getY(),
theme.faceplateBottom, bounds.getX(), bounds.getBottom(), false);
g.setGradientFill(faceGrad);
g.fillRoundedRectangle(bounds, 10.0f);
// Brushed horizontal texture lines
g.setColour(juce::Colours::white.withAlpha(0.03f));
for (float y = bounds.getY() + 2.0f; y < bounds.getBottom(); y += 3.0f)
g.fillRect(bounds.getX() + 2.0f, y, bounds.getWidth() - 4.0f, 1.0f);
// Mesa Diamond-Plate tread pattern if Mesa model is active
if (currentAmpIndex == 4) {
g.setColour(juce::Colours::white.withAlpha(0.05f));
for (float y = bounds.getY() + 12.0f; y < bounds.getBottom() - 8.0f; y += 18.0f) {
for (float x = bounds.getX() + 16.0f; x < bounds.getRight() - 16.0f; x += 24.0f) {
g.drawLine(x - 4.0f, y - 3.0f, x + 4.0f, y + 3.0f, 1.6f);
g.drawLine(x + 8.0f, y + 3.0f, x + 16.0f, y - 3.0f, 1.6f);
}
}
}
// 3D bevel highlight & dark outer frame
g.setColour(juce::Colours::white.withAlpha(0.22f));
g.drawRoundedRectangle(bounds.reduced(1.0f), 9.0f, 1.0f);
g.setColour(juce::Colour(0xff090b0f));
g.drawRoundedRectangle(bounds, 10.0f, 1.8f);
// Amp Model Nameplate Badge
auto badge = juce::Rectangle(bounds.getX() + 16.0f, bounds.getY() + 10.0f, 230.0f, 22.0f);
g.setColour(juce::Colour(0xff0d1015));
g.fillRoundedRectangle(badge, 4.0f);
g.setColour(theme.accent);
g.fillRoundedRectangle(badge.getX(), badge.getY(), 4.0f, badge.getHeight(), 1.5f);
g.setColour(juce::Colours::white);
g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
g.drawText(theme.headName, badge.withTrimmedLeft(10.0f), juce::Justification::centredLeft);
}
void ForgeRigAudioProcessorEditor::drawFxRackModule(juce::Graphics& g, juce::Rectangle bounds,
const AmpTheme& theme) const {
g.setColour(juce::Colours::white.withAlpha(0.06f));
g.fillRoundedRectangle(bounds.translated(0.0f, 1.5f), 10.0f);
juce::ColourGradient panelGrad(juce::Colour(0xff13171e), bounds.getX(), bounds.getY(),
juce::Colour(0xff191e27), bounds.getX(), bounds.getBottom(), false);
g.setGradientFill(panelGrad);
g.fillRoundedRectangle(bounds, 10.0f);
g.setColour(juce::Colour(0xff090b0f));
g.drawRoundedRectangle(bounds, 10.0f, 1.5f);
auto badge = juce::Rectangle(bounds.getX() + 16.0f, bounds.getY() + 10.0f, 150.0f, 20.0f);
g.setColour(juce::Colour(0xff222834));
g.fillRoundedRectangle(badge, 4.0f);
g.setColour(theme.accent);
g.fillRoundedRectangle(badge.getX(), badge.getY(), 4.0f, badge.getHeight(), 1.5f);
g.setColour(juce::Colour(0xffe2e8f0));
g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
g.drawText("STUDIO FX RACK", badge.withTrimmedLeft(10.0f), juce::Justification::centredLeft);
}
void ForgeRigAudioProcessorEditor::paint(juce::Graphics& g) {
const auto full = getLocalBounds().toFloat();
const auto theme = getThemeForModel(currentAmpIndex);
forgeLookAndFeel.setAccentColour(theme.accent, theme.knobCapTop, theme.knobCapBottom);
subtitle.setText(theme.tagline, juce::dontSendNotification);
subtitle.setColour(juce::Label::textColourId, theme.accent);
for (size_t i = 0; i < 5; ++i)
labels[i].setColour(juce::Label::textColourId, theme.labelText);
for (size_t i = 5; i < 10; ++i)
labels[i].setColour(juce::Label::textColourId, juce::Colour(0xffcdd4df));
// Update style of the 5 interchangeable amp head selector buttons
for (size_t i = 0; i < ampHeadButtons.size(); ++i) {
const bool active = ((int) i == currentAmpIndex);
ampHeadButtons[i].setColour(juce::TextButton::buttonColourId,
active ? theme.accent : juce::Colour(0xff1c212b));
ampHeadButtons[i].setColour(juce::TextButton::textColourOffId,
active ? juce::Colour(0xff090b0f) : juce::Colour(0xffcbd5e1));
}
// 1. Dynamic Chassis Tolex/Metal background
juce::ColourGradient chassisGrad(theme.chassisTop, 0.0f, 0.0f,
theme.chassisBottom, 0.0f, full.getBottom(), false);
g.setGradientFill(chassisGrad);
g.fillAll();
g.setColour(juce::Colours::white.withAlpha(0.10f));
g.drawRect(full.reduced(0.5f), 1.0f);
g.setColour(juce::Colours::black.withAlpha(0.85f));
g.drawRect(full.reduced(1.5f), 1.0f);
// 2. Top Header Bar & Pilot Jewel Light
g.setColour(juce::Colour(0xff0e1116));
g.fillRect(0.0f, 0.0f, full.getWidth(), 80.0f);
g.setColour(theme.accent);
g.fillRect(0.0f, 79.0f, full.getWidth(), 2.0f);
const float ledX = full.getWidth() - 40.0f;
const float ledY = 40.0f;
g.setColour(theme.accent.withAlpha(0.25f));
g.fillEllipse(ledX - 15.0f, ledY - 15.0f, 30.0f, 30.0f);
g.setColour(theme.accent.withAlpha(0.50f));
g.fillEllipse(ledX - 9.0f, ledY - 9.0f, 18.0f, 18.0f);
juce::ColourGradient jewelGrad(juce::Colours::white, ledX - 2.0f, ledY - 2.0f,
theme.accent, ledX + 5.0f, ledY + 5.0f, true);
g.setGradientFill(jewelGrad);
g.fillEllipse(ledX - 6.0f, ledY - 6.0f, 12.0f, 12.0f);
// 3. Interchangeable Amp Head Faceplate & FX Rack
drawAmpHeadFaceplate(g, juce::Rectangle(22.0f, 94.0f, full.getWidth() - 44.0f, 184.0f), theme);
drawFxRackModule(g, juce::Rectangle(22.0f, 294.0f, full.getWidth() - 44.0f, 178.0f), theme);
// 4. Corner Rackmount Screws
drawRackScrew(g, 13.0f, 13.0f);
drawRackScrew(g, full.getWidth() - 13.0f, 13.0f);
drawRackScrew(g, 13.0f, full.getHeight() - 13.0f);
drawRackScrew(g, full.getWidth() - 13.0f, full.getHeight() - 13.0f);
}
void ForgeRigAudioProcessorEditor::resized() {
title.setBounds(28, 12, 220, 36);
subtitle.setBounds(30, 48, 300, 18);
// 5 clickable Amp Head buttons across the header bar
const int btnStartX = 335;
const int btnW = 84;
const int btnGap = 6;
for (int i = 0; i < 5; ++i)
ampHeadButtons[(size_t) i].setBounds(btnStartX + i * (btnW + btnGap), 24, btnW, 30);
// Hi-Gain Boost switch inside top-right of the interchangeable Amp Head
boostButton.setBounds(getWidth() - 164, 104, 126, 24);
const int x0 = 52, colWidth = 152, knobW = 92, knobH = 104;
for (int i = 0; i < 5; ++i) {
const int x = x0 + i * colWidth;
labels[(size_t) i].setBounds(x, 138, knobW, 18);
knobs[(size_t) i].setBounds(x, 156, knobW, knobH);
}
for (int i = 5; i < 10; ++i) {
const int x = x0 + (i - 5) * colWidth;
labels[(size_t) i].setBounds(x, 326, knobW, 18);
knobs[(size_t) i].setBounds(x, 344, knobW, knobH);
}
}

---

### After Building & Downloading
1. Commit all three updated files (`Source/PluginProcessor.cpp`, `Source/PluginEditor.h`, and `Source/PluginEditor.cpp`) on GitHub.
2. Once the **Actions** build finishes, download the new zip and copy `ForgeRig.component` and `ForgeRig.vst3` into your plugin folders.
3. Run your Terminal command to sign and refresh:
   ```bash
   xattr -cr ~/Library/Audio/Plug-Ins/Components/ForgeRig.component ~/Library/Audio/Plug-Ins/VST3/ForgeRig.vst3 && codesign --force --deep --sign - ~/Library/Audio/Plug-Ins/Components/ForgeRig.component ~/Library/Audio/Plug-Ins/VST3/ForgeRig.vst3 && killall -9 AudioComponentRegistrar
