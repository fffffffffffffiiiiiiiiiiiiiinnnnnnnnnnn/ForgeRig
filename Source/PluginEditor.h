#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

struct AmpTheme {
    juce::String headName;
    juce::String tagline;
    juce::Colour chassisTop;
    juce::Colour chassisBottom;
    juce::Colour faceplateTop;
    juce::Colour faceplateBottom;
    juce::Colour accent;
    juce::Colour knobCapTop;
    juce::Colour knobCapBottom;
    juce::Colour labelText;
};

class ForgeLookAndFeel : public juce::LookAndFeel_V4 {
public:
    ForgeLookAndFeel();
    void setAccentColour(juce::Colour c, juce::Colour capTop, juce::Colour capBot);

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override;
    juce::Label* createSliderTextBox(juce::Slider& slider) override;
    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

private:
    juce::Colour accentColour { 0xffff6b35 };
    juce::Colour capTopColour { 0xff525b6b };
    juce::Colour capBotColour { 0xff1e232c };
};

class ForgeRigAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit ForgeRigAudioProcessorEditor(ForgeRigAudioProcessor&);
    ~ForgeRigAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectAmpModel(int index);
    void updateTheme(); 
    AmpTheme getThemeForModel(int index) const;

    ForgeRigAudioProcessor& audioprocessor;
    ForgeLookAndFeel forgeLookAndFeel;

    int currentAmpIndex = 1;
    juce::Label title, subtitle;

    std::array<juce::TextButton, 5> ampHeadButtons;
    juce::ToggleButton boostButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> boostAttachment;

    std::array<juce::Slider, 10> knobs;
    std::array<juce::Label, 10> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 10> attachments;

    const std::array<const char*, 5> ampShortNames { "FENDER", "JCM800", "SOLDANO", "ORANGE", "MESA" };
    const std::array<const char*, 10> ids { "GAIN", "BASS", "MID", "TREBLE", "LEVEL", "GATE", "CHORUS", "DELAY", "REVERB", "MIX" };
    const std::array<const char*, 10> names { "DRIVE", "BASS", "MIDS", "TREBLE", "MASTER", "GATE", "CHORUS", "DELAY", "REVERB", "WET" };

    void drawRackScrew(juce::Graphics& g, float cx, float cy) const;
    void drawAmpHeadFaceplate(juce::Graphics& g, juce::Rectangle<float> bounds, const AmpTheme& theme) const;
    void drawFxRackModule(juce::Graphics& g, juce::Rectangle<float> bounds, const AmpTheme& theme) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ForgeRigAudioProcessorEditor)
};
