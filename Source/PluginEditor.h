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
    void updateSyncText();
    AmpTheme getThemeForModel(int index) const;

    ForgeRigAudioProcessor& audioprocessor;
    ForgeLookAndFeel forgeLookAndFeel;

    int currentAmpIndex = 1;
    bool lastSyncState = false;
    juce::Label title, subtitle;

    std::array<juce::TextButton, 5> ampHeadButtons;
    juce::ToggleButton boostButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> boostAttachment;

    juce::ToggleButton syncButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAttachment;
    juce::ToggleButton pingPongButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pingPongAttachment;


    static constexpr size_t numKnobs = 18;
    std::array<juce::Slider, numKnobs> knobs;
    std::array<juce::Label, numKnobs> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;

    const std::array<const char*, 5> ampShortNames { "FENDER", "JCM800", "SOLDANO", "ORANGE", "MESA" };
    const std::array<const char*, numKnobs> ids {
        "GAIN", "BASS", "MID", "TREBLE", "LEVEL",
        "GATE", "CHORUS", "CHORUS_RATE", "DELAY", "DELAY_TIME", "DELAY_FDBK", "REVERB", "REV_SIZE",
        "MIX", "DLY_LOCUT", "DLY_HICUT", "DLY_MOD", "DLY_OFFSET"
    };
    const std::array<const char*, numKnobs> names {
        "DRIVE", "BASS", "MIDS", "TREBLE", "MASTER",
        "GATE", "CHORUS", "CH RATE", "DELAY", "DLY TIME", "DLY FDBK", "REVERB", "REV LEN",
        "WET MIX", "LO CUT", "HI CUT", "MOD", "OFFSET"
    };

    void drawRackScrew(juce::Graphics& g, float cx, float cy) const;
    void drawAmpHeadFaceplate(juce::Graphics& g, juce::Rectangle<int> bounds, const AmpTheme& theme) const;
    void drawFxRackModule(juce::Graphics& g, juce::Rectangle<int> bounds, const AmpTheme& theme) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ForgeRigAudioProcessorEditor)
};
