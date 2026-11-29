#pragma once
#include <JuceHeader.h>
#include <vector>

class ForgeRigAudioProcessor : public juce::AudioProcessor {
public:
    ForgeRigAudioProcessor();
    ~ForgeRigAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ForgeRig"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    using APVTS = juce::AudioProcessorValueTreeState;
    APVTS parameters;

private:
    double currentSampleRate = 44100.0;
    float envelope = 0.0f;

    // Pre-gain & inter-stage coupling filter states (L & R)
    float preHpState = { 0.0f, 0.0f };
    float interStageHp = { 0.0f, 0.0f };
    float dcBlockPrevIn = { 0.0f, 0.0f };
    float dcBlockPrevOut = { 0.0f, 0.0f };

    // 3-band tone stack states
    float lowBand = { 0.0f, 0.0f };
    float highBand = { 0.0f, 0.0f };

    // 4-pole (24 dB/oct) resonant speaker cabinet filter states
    float cabLp1 = { 0.0f, 0.0f };
    float cabLp2 = { 0.0f, 0.0f };
    float cabLp3 = { 0.0f, 0.0f };
    float cabLp4 = { 0.0f, 0.0f };
    float cabResBp = { 0.0f, 0.0f };
    float cabResLp = { 0.0f, 0.0f };

    // Ring-buffer delay & chorus
    std::vector<float> delayBuf;
    int delayWritePos = 0;
    float chorusPhase = 0.0f;
    float delayFeedbackLp = { 0.0f, 0.0f };

    juce::Reverb reverb;

    static APVTS::ParameterLayout createParameterLayout();
    float read(const juce::String& id) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ForgeRigAudioProcessor)
};
