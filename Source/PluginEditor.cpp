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
    l->setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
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
    const auto bounds = juce::Rectangle<float>((float) x, (float) y, (float) width, (float) height).reduced(5.0f);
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
        case 0:
            return {
                "TWEED / BLACKFACE 65",
                "AMERICAN TUBE CLEAN & SPRING REVERB",
                juce::Colour(0xff1a1d24), juce::Colour(0xff0f1116),
                juce::Colour(0xff141923), juce::Colour(0xff0c1017),
                juce::Colour(0xff38bdf8),
                juce::Colour(0xff4a5568), juce::Colour(0xff1a202c),
                juce::Colour(0xffe2e8f0)
            };
        case 2:
            return {
                "SLO-100 SUPER LEAD",
                "BOUTIQUE CASCADING HIGH-GAIN OVERDRIVE",
                juce::Colour(0xff2c313c), juce::Colour(0xff181b22),
                juce::Colour(0xff3b4252), juce::Colour(0xff20242e),
                juce::Colour(0xffc084fc),
                juce::Colour(0xff718096), juce::Colour(0xff2d3748),
                juce::Colour(0xfff8fafc)
            };
        case 3:
            return {
                "ROCKERVERB MK-III",
                "BRITISH CLASS-A THICK CRUNCH HEAD",
                juce::Colour(0xffc2410c), juce::Colour(0xff7c2d12),
                juce::Colour(0xfff5f0e6), juce::Colour(0xffe2d9c8),
                juce::Colour(0xffea580c),
                juce::Colour(0xff292524), juce::Colour(0xff0c0a09),
                juce::Colour(0xff1c1917)
            };
        case 4:
            return {
                "DUAL RECTIFIER SOLO",
                "MODERN HIGH-GAIN TREADPLATE HEAD",
                juce::Colour(0xff18181b), juce::Colour(0xff09090b),
                juce::Colour(0xff27272a), juce::Colour(0xff121214),
                juce::Colour(0xffef4444),
                juce::Colour(0xff52525b), juce::Colour(0xff18181b),
                juce::Colour(0xfff4f4f5)
            };
        case 1:
        default:
            return {
                "BRIT JCM800 2203",
                "CLASSIC BRITISH MASTER VOLUME HEAD",
                juce::Colour(0xff23201c), juce::Colour(0xff141210),
                juce::Colour(0xffb58938), juce::Colour(0xff78561c),
                juce::Colour(0xfffbbf24),
                juce::Colour(0xff292524), juce::Colour(0xff0c0a09),
                juce::Colour(0xff14110e)
            };
    }
}

ForgeRigAudioProcessorEditor::ForgeRigAudioProcessorEditor(ForgeRigAudioProcessor& p)
    : AudioProcessorEditor(&p), audioprocessor(p) {
    setLookAndFeel(&forgeLookAndFeel);
    setSize(860, 612);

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
        audioprocessor.parameters, "BOOST", boostButton);

    syncButton.setButtonText("TEMPO SYNC");
    syncButton.onClick = [this] { updateSyncText(); };
    addAndMakeVisible(syncButton);
    syncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioprocessor.parameters, "FX_SYNC", syncButton);
            pingPongButton.setButtonText("PING PONG");
    addAndMakeVisible(pingPongButton);
    pingPongAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioprocessor.parameters, "DLY_PINGPONG", pingPongButton);


    for (size_t i = 0; i < numKnobs; ++i) {
        auto& s = knobs[i];
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 17);
        addAndMakeVisible(s);

        auto& l = labels[i];
        l.setText(names[i], juce::dontSendNotification);
        l.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
        l.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(l);

        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioprocessor.parameters, ids[i], s);
    }

    knobs.at(7).textFromValueFunction = [this](double val) -> juce::String {
        if (audioprocessor.parameters.getRawParameterValue("FX_SYNC")->load() > 0.5f) {
            const auto& divs = ForgeRigAudioProcessor::getSyncDivisions();
            const float norm = audioprocessor.parameters.getParameter("CHORUS_RATE")->convertTo0to1((float) val);
            const int idx = juce::jlimit(0, divs.size() - 1, (int) std::round(norm * (float) (divs.size() - 1)));
            return divs[idx];
        }
        return juce::String(val, 2) + " Hz";
    };

    knobs.at(9).textFromValueFunction = [this](double val) -> juce::String {
        if (audioprocessor.parameters.getRawParameterValue("FX_SYNC")->load() > 0.5f) {
            const auto& divs = ForgeRigAudioProcessor::getSyncDivisions();
            const float norm = audioprocessor.parameters.getParameter("DELAY_TIME")->convertTo0to1((float) val);
            const int idx = juce::jlimit(0, divs.size() - 1, (int) std::round(norm * (float) (divs.size() - 1)));
            return divs[idx];
        }
        return juce::String((int) std::round(val)) + " ms";
    };

    knobs.at(14).textFromValueFunction = [](double val) -> juce::String {
        return juce::String((int) std::round(val)) + " Hz";
    };
    knobs.at(15).textFromValueFunction = [](double val) -> juce::String {
        return val >= 1000.0 ? juce::String(val / 1000.0, 1) + " kHz" : juce::String((int) std::round(val)) + " Hz";
    };
    knobs.at(16).textFromValueFunction = [](double val) -> juce::String {
        return juce::String((int) std::round(val)) + "%";
    };
    knobs.at(17).textFromValueFunction = [](double val) -> juce::String {
        const int v = (int) std::round(val);
        return (v > 0 ? "+" : "") + juce::String(v) + "%";
    };

currentAmpIndex = (int) std::round(audioprocessor.parameters.getRawParameterValue("AMP_MODEL")->load());
lastSyncState = audioprocessor.parameters.getRawParameterValue("FX_SYNC")->load() > 0.5f;
updateSyncText();
updateTheme();
startTimerHz(15);
}
ForgeRigAudioProcessorEditor::~ForgeRigAudioProcessorEditor() {
stopTimer();
setLookAndFeel(nullptr);
}
void ForgeRigAudioProcessorEditor::updateSyncText() {
const bool syncOn = audioprocessor.parameters.getRawParameterValue("FX_SYNC")->load() > 0.5f;
labels.at(7).setText(syncOn ? "CH DIV" : "CH RATE", juce::dontSendNotification);
labels.at(9).setText(syncOn ? "DLY DIV" : "DLY TIME", juce::dontSendNotification);
knobs.at(7).updateText();
knobs.at(9).updateText();
}
void ForgeRigAudioProcessorEditor::updateTheme() {
const auto theme = getThemeForModel(currentAmpIndex);
forgeLookAndFeel.setAccentColour(theme.accent, theme.knobCapTop, theme.knobCapBottom);
subtitle.setText(theme.tagline, juce::dontSendNotification);
subtitle.setColour(juce::Label::textColourId, theme.accent);
for (size_t i = 0; i < 5; ++i)
labels[i].setColour(juce::Label::textColourId, theme.labelText);
for (size_t i = 5; i < numKnobs; ++i)
labels[i].setColour(juce::Label::textColourId, juce::Colour(0xffe2e8f0));
for (size_t i = 0; i < ampHeadButtons.size(); ++i) {
const bool active = ((int) i == currentAmpIndex);
ampHeadButtons[i].setColour(juce::TextButton::buttonColourId,
active ? theme.accent : juce::Colour(0xff1c212b));
ampHeadButtons[i].setColour(juce::TextButton::textColourOffId,
active ? juce::Colour(0xff090b0f) : juce::Colour(0xffcbd5e1));
}
repaint();
}
void ForgeRigAudioProcessorEditor::selectAmpModel(int index) {
if (auto* param = audioprocessor.parameters.getParameter("AMP_MODEL")) {
param->beginChangeGesture();
param->setValueNotifyingHost(param->convertTo0to1((float) index));
param->endChangeGesture();
}
currentAmpIndex = index;
updateTheme();
}
void ForgeRigAudioProcessorEditor::timerCallback() {
const int hostModel = (int) std::round(audioprocessor.parameters.getRawParameterValue("AMP_MODEL")->load());
if (hostModel != currentAmpIndex) {
currentAmpIndex = hostModel;
updateTheme();
}
const bool syncOn = audioprocessor.parameters.getRawParameterValue("FX_SYNC")->load() > 0.5f;
if (syncOn != lastSyncState) {
lastSyncState = syncOn;
updateSyncText();
}
}
void ForgeRigAudioProcessorEditor::drawRackScrew(juce::Graphics& g, float cx, float cy) const {
g.setColour(juce::Colour(0xff090b0f));
g.fillEllipse(cx - 5.5f, cy - 5.5f, 11.0f, 11.0f);
juce::ColourGradient grad(juce::Colour(0xff64748b), cx - 2.0f, cy - 2.0f,
juce::Colour(0xff1e293b), cx + 3.0f, cy + 3.0f, false);
g.setGradientFill(grad);
g.fillEllipse(cx - 4.2f, cy - 4.2f, 8.4f, 8.4f);
g.setColour(juce::Colour(0xff0f172a));
g.drawLine(cx - 2.5f, cy - 1.5f, cx + 2.5f, cy + 1.5f, 1.2f);
}
void ForgeRigAudioProcessorEditor::drawAmpHeadFaceplate(juce::Graphics& g, juce::Rectangle<int> bounds, const AmpTheme& theme) const {
g.setColour(juce::Colours::black.withAlpha(0.55f));
g.fillRoundedRectangle(bounds.toFloat().translated(0.0f, 4.0f), 10.0f);
juce::ColourGradient plateGrad(theme.faceplateTop, bounds.getX(), bounds.getY(),
theme.faceplateBottom, bounds.getX(), bounds.getBottom(), false);
g.setGradientFill(plateGrad);
g.fillRoundedRectangle(bounds.toFloat(), 10.0f);
g.setColour(juce::Colours::white.withAlpha(0.14f));
g.drawRoundedRectangle(bounds.toFloat(), 10.0f, 1.2f);
g.setColour(theme.labelText);
g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
g.drawText(theme.headName, bounds.reduced(18.0f, 10.0f).removeFromTop(20.0f), juce::Justification::centredLeft);
}
void ForgeRigAudioProcessorEditor::drawFxRackModule(juce::Graphics& g, juce::Rectangle<int> bounds, const AmpTheme& theme) const {
g.setColour(juce::Colours::black.withAlpha(0.55f));
g.fillRoundedRectangle(bounds.toFloat().translated(0.0f, 4.0f), 10.0f);
juce::ColourGradient rackGrad(juce::Colour(0xff181c24), bounds.getX(), bounds.getY(),
juce::Colour(0xff0d1015), bounds.getX(), bounds.getBottom(), false);
g.setGradientFill(rackGrad);
g.fillRoundedRectangle(bounds.toFloat(), 10.0f);
g.setColour(theme.accent.withAlpha(0.35f));
g.drawRoundedRectangle(bounds.toFloat(), 10.0f, 1.2f);
g.setColour(juce::Colour(0xffe2e8f0));
g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
g.drawText("STUDIO FX RACK", bounds.reduced(18.0f, 9.0f).removeFromTop(18.0f), juce::Justification::centredLeft);
}
void ForgeRigAudioProcessorEditor::paint(juce::Graphics& g) {
const auto full = getLocalBounds().toFloat();
const auto theme = getThemeForModel(currentAmpIndex);
juce::ColourGradient chassisGrad(theme.chassisTop, 0.0f, 0.0f,
theme.chassisBottom, 0.0f, full.getBottom(), false);
g.setGradientFill(chassisGrad);
g.fillAll();
const float ledX = 294.0f;
const float ledY = 39.0f;
g.setColour(theme.accent.withAlpha(0.50f));
g.fillEllipse(ledX - 9.0f, ledY - 9.0f, 18.0f, 18.0f);
juce::ColourGradient jewelGrad(juce::Colours::white, ledX - 2.0f, ledY - 2.0f,
theme.accent, ledX + 5.0f, ledY + 5.0f, true);
g.setGradientFill(jewelGrad);
g.fillEllipse(ledX - 6.0f, ledY - 6.0f, 12.0f, 12.0f);
drawAmpHeadFaceplate(g, juce::Rectangle<int>(22, 94, static_cast<int>(full.getWidth()) - 44, 184), theme);
drawFxRackModule(g, juce::Rectangle<int>(22, 294, static_cast<int>(full.getWidth()) - 44, 268), theme);
drawRackScrew(g, 13.0f, 13.0f);
drawRackScrew(g, full.getWidth() - 13.0f, 13.0f);
drawRackScrew(g, 13.0f, full.getHeight() - 13.0f);
drawRackScrew(g, full.getWidth() - 13.0f, full.getHeight() - 13.0f);
}
void ForgeRigAudioProcessorEditor::resized() {
title.setBounds(28, 12, 220, 36);
subtitle.setBounds(30, 48, 280, 18);
const int btnStartX = 314;
const int btnW = 84;
const int btnGap = 6;
for (int i = 0; i < 5; ++i)
ampHeadButtons[(size_t) i].setBounds(btnStartX + i * (btnW + btnGap), 24, btnW, 30);
labels[13].setBounds(774, 8, 66, 14);
knobs[13].setBounds(770, 22, 74, 66);
boostButton.setBounds(getWidth() - 164, 104, 126, 24);
syncButton.setBounds(getWidth() - 164, 300, 126, 24);
const int ampX0 = 56, ampColW = 156, ampKnobW = 92, ampKnobH = 104;
for (int i = 0; i < 5; ++i) {
const int x = ampX0 + i * ampColW;
labels[(size_t) i].setBounds(x, 138, ampKnobW, 18);
knobs[(size_t) i].setBounds(x, 156, ampKnobW, ampKnobH);
}
const int fxX0 = 34, fxColW = 99, fxKnobW = 78, fxKnobH = 96;
for (int i = 5; i < 13; ++i) {
const int x = fxX0 + (i - 5) * fxColW;
labels[(size_t) i].setBounds(x, 328, fxKnobW, 18);
knobs[(size_t) i].setBounds(x, 346, fxKnobW, fxKnobH);
const int row2LabelY = 448;
    const int row2KnobY  = 466;
    const int row2StartX = 44;
    const int row2ColW   = 92;

    for (size_t k = 0; k < 4; ++k) {
        const size_t idx = 14 + k;
        const int x = row2StartX + (int) k * row2ColW;
        labels.at(idx).setBounds(x, row2LabelY, fxKnobW, 18);
        knobs.at(idx).setBounds(x, row2KnobY, fxKnobW, fxKnobH);
    }

    pingPongButton.setBounds(getWidth() - 164, row2KnobY + 34, 126, 24);
}
}
