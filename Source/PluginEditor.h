#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class ForgeLookAndFeel : public juce::LookAndFeel_V4 {
public:
    ForgeLookAndFeel();
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override;
    juce::Label* createSliderTextBox(juce::Slider& slider) override;
};

class ForgeRigAudioProcessorEditor : public juce::AudioProcessorEditor {
public:
    explicit ForgeRigAudioProcessorEditor(ForgeRigAudioProcessor&);
    ~ForgeRigAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    ForgeRigAudioProcessor& processor;
    ForgeLookAndFeel forgeLookAndFeel;

    juce::Label title, subtitle, brandTag;
    std::array<juce::Slider, 10> knobs;
    std::array<juce::Label, 10> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 10> attachments;

    const std::array<const char*, 10> ids { "GAIN", "BASS", "MID", "TREBLE", "LEVEL", "GATE", "CHORUS", "DELAY", "REVERB", "MIX" };
    const std::array<const char*, 10> names { "DRIVE", "BASS", "MIDS", "TREBLE", "MASTER", "GATE", "CHORUS", "DELAY", "REVERB", "WET" };

    void drawRackScrew(juce::Graphics& g, float cx, float cy) const;
    void drawRecessedModule(juce::Graphics& g, juce::Rectangle<float> bounds, const juce::String& sectionTitle) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ForgeRigAudioProcessorEditor)
};
