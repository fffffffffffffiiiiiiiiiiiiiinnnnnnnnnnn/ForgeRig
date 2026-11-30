#pragma once
#include <JuceHeader.h>
#include <array>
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
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    using APVTS = juce::AudioProcessorValueTreeState;
    APVTS parameters;

    static const juce::StringArray& getSyncDivisions();
    static float getDivisionMultiplier(int index);

private:
    double currentSampleRate = 44100.0;
    double lastHostBpm = 120.0;
    float envelope = 0.0f;
    float gateGainSmoothed = 1.0f;

    juce::dsp::Oversampling<float> oversampling { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };

    std::array<float, 2> preHpState { 0.0f, 0.0f };
    std::array<float, 2> interStageHp { 0.0f, 0.0f };
    std::array<float, 2> dcBlockPrevIn { 0.0f, 0.0f };
    std::array<float, 2> dcBlockPrevOut { 0.0f, 0.0f };

    std::array<float, 2> lowBand { 0.0f, 0.0f };
    std::array<float, 2> highBand { 0.0f, 0.0f };

    std::array<float, 2> cabLp1 { 0.0f, 0.0f };
    std::array<float, 2> cabLp2 { 0.0f, 0.0f };
    std::array<float, 2> cabLp3 { 0.0f, 0.0f };
    std::array<float, 2> cabLp4 { 0.0f, 0.0f };
    std::array<float, 2> cabResBp { 0.0f, 0.0f };
    std::array<float, 2> cabResLp { 0.0f, 0.0f };

    std::array<std::vector<float>, 2> chorusBuf;
    int chorusWritePos = 0;
    float chorusPhase = 0.0f;

    std::array<std::vector<float>, 2> delayBuf;
    int delayWritePos = 0;
    std::array<float, 2> delayFeedbackLp { 0.0f, 0.0f };

    juce::SmoothedValue<float> smoothedDelaySamples;
    juce::SmoothedValue<float> smoothedLevel;
    juce::SmoothedValue<float> smoothedWet;

    juce::Reverb reverb;

    static float readInterpolated(const std::vector<float>& buf, int writePos, float delaySamples);
    static APVTS::ParameterLayout createParameterLayout();
    float read(const juce::String& id) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ForgeRigAudioProcessor)
};
