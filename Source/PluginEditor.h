#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class ForgeRigAudioProcessorEditor : public juce::AudioProcessorEditor {
public:
    explicit ForgeRigAudioProcessorEditor(ForgeRigAudioProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    ForgeRigAudioProcessor& processor;
    juce::Label title, subtitle;
    std::array<juce::Slider, 10> knobs;
    std::array<juce::Label, 10> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 10> attachments;

    const std::array<const char*, 10> ids { "GAIN", "BASS", "MID", "TREBLE", "LEVEL", "GATE", "CHORUS", "DELAY", "REVERB", "MIX" };
    const std::array<const char*, 10> names { "DRIVE", "BASS", "MIDS", "TREBLE", "MASTER", "GATE", "CHORUS", "DELAY", "REVERB", "WET" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ForgeRigAudioProcessorEditor)
};
