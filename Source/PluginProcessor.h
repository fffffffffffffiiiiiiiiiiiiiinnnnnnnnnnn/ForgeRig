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

    // Simple per-channel filter states (L & R)
    float hpState[2] = { 0.0f, 0.0f };
    float lpState[2] = { 0.0f, 0.0f };
    float lowBand[2] = { 0.0f, 0.0f };
    float highBand[2] = { 0.0f, 0.0f };

    // Simple rock-solid ring buffer delay & chorus
    std::vector<float> delayBuf[2];
    int delayWritePos = 0;
    float chorusPhase = 0.0f;

    juce::Reverb reverb;

    static APVTS::ParameterLayout createParameterLayout();
    float read(const juce::String& id) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ForgeRigAudioProcessor)
};
