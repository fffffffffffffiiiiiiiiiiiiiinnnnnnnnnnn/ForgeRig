#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

ForgeRigAudioProcessor::APVTS::ParameterLayout ForgeRigAudioProcessor::createParameterLayout() {
    APVTS::ParameterLayout p;

    p.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "AMP_MODEL", 1 }, "Amp Model",
        juce::StringArray {
            "Fender Clean",
            "Brit JCM800",
            "Soldano SLO",
            "Orange Rocker",
            "Mesa Recto"
        }, 1));

    p.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "BOOST", 1 }, "Bright / Boost", false));

    auto add = [&p](const char* id, const char* name, float min, float max, float def) {
        p.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float>(min, max), def));
    };

    add("GAIN", "Drive", 0.0f, 10.0f, 5.0f);
    add("BASS", "Bass", 0.0f, 10.0f, 5.0f);
    add("MID", "Mid", 0.0f, 10.0f, 5.0f);
    add("TREBLE", "Treble", 0.0f, 10.0f, 5.5f);
    add("LEVEL", "Level", 0.0f, 1.0f, 0.8f);
    add("GATE", "Gate", 0.0f, 1.0f, 0.0f);
    add("CHORUS", "Chorus", 0.0f, 1.0f, 0.0f);
    add("DELAY", "Delay", 0.0f, 1.0f, 0.0f);
    add("REVERB", "Reverb", 0.0f, 1.0f, 0.15f);
    add("MIX", "Wet", 0.0f, 1.0f, 1.0f);
    return p;
}

ForgeRigAudioProcessor::ForgeRigAudioProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "PARAMETERS", createParameterLayout()) {
}

float ForgeRigAudioProcessor::read(const juce::String& id) const {
    return parameters.getRawParameterValue(id)->load();
}

bool ForgeRigAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void ForgeRigAudioProcessor::prepareToPlay(double sampleRate, int) {
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const size_t maxDelaySamples = (size_t) (currentSampleRate * 2.0);
    for (int ch = 0; ch < 2; ++ch) {
        delayBuf[ch].assign(maxDelaySamples, 0.0f);
        hpState[ch] = 0.0f;
        lpState[ch] = 0.0f;
        lowBand[ch] = 0.0f;
        highBand[ch] = 0.0f;
    }
    delayWritePos = 0;
    chorusPhase = 0.0f;
    envelope = 0.0f;

    reverb.setSampleRate(currentSampleRate);
    reverb.reset();
}

void ForgeRigAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin(2, buffer.getNumChannels());
    const int samples = buffer.getNumSamples();

    if (channels <= 0 || samples <= 0)
        return;

    if (channels == 2 && buffer.getMagnitude(1, 0, samples) == 0.0f && buffer.getMagnitude(0, 0, samples) > 0.0f)
        buffer.copyFrom(1, 0, buffer, 0, 0, samples);

    const int ampModel = (int) std::round(read("AMP_MODEL"));
    const bool boostOn = read("BOOST") > 0.5f;
    const float drive = read("GAIN");
    const float bass = read("BASS");
    const float mid = read("MID");
    const float treble = read("TREBLE");
    const float level = read("LEVEL");
    const float gate = read("GATE");
    const float chorusAmt = read("CHORUS");
    const float delayAmt = read("DELAY");
    const float reverbAmt = read("REVERB");
    const float wet = read("MIX");

    float preGainScale = 2.5f;
    float asymBias = 0.0f;
    float modelBassBias = 1.0f;
    float modelMidBias = 1.0f;
    float modelTrebleBias = 1.0f;
    float hpCutoff = 75.0f;
    float lpCutoff = 8500.0f;
    float extraSpringReverb = 0.0f;

    switch (ampModel) {
        case 0: // Fender Clean / Spring
            preGainScale = 0.85f;
            asymBias = 0.04f;
            modelBassBias = 1.12f;
            modelMidBias = 0.78f;
            modelTrebleBias = 1.25f;
            hpCutoff = 65.0f;
            lpCutoff = 10500.0f;
            extraSpringReverb = 0.24f;
            break;
        case 1: // Marshall JCM800 (2203 / 2204)
            preGainScale = 2.9f;
            asymBias = 0.14f;
            modelBassBias = 0.92f;
            modelMidBias = 1.34f;
            modelTrebleBias = 1.18f;
            hpCutoff = 95.0f;
            lpCutoff = 8200.0f;
            break;
        case 2: // Soldano SLO-100 Style
            preGainScale = 4.7f;
            asymBias = 0.18f;
            modelBassBias = 1.05f;
            modelMidBias = 1.18f;
            modelTrebleBias = 1.15f;
            hpCutoff = 85.0f;
            lpCutoff = 7800.0f;
            break;
        case 3: // Orange Rockerverb Style
            preGainScale = 3.7f;
            asymBias = 0.22f;
            modelBassBias = 1.25f;
            modelMidBias = 1.22f;
            modelTrebleBias = 0.92f;
            hpCutoff = 70.0f;
            lpCutoff = 6800.0f;
            break;
        case 4: // Mesa Boogie Rectifier Style
            preGainScale = 5.3f;
            asymBias = 0.12f;
            modelBassBias = 1.28f;
            modelMidBias = 0.68f;
            modelTrebleBias = 1.22f;
            hpCutoff = 90.0f;
            lpCutoff = 7600.0f;
            break;
        default:
            break;
    }

    if (boostOn) {
        preGainScale *= 1.45f;
        modelTrebleBias *= 1.15f;
    }

    const float gateThreshold = gate * 0.03f;
    const float driveGain = 1.0f + drive * preGainScale;
    const float driveNorm = std::tanh(driveGain);

    const float bassMult = juce::Decibels::decibelsToGain((bass - 5.0f) * 2.0f) * modelBassBias;
    const float midMult = juce::Decibels::decibelsToGain((mid - 5.0f) * 1.5f) * modelMidBias;
    const float trebleMult = juce::Decibels::decibelsToGain((treble - 5.0f) * 2.0f) * modelTrebleBias;

    const float hpAlpha = hpCutoff / (float) currentSampleRate;
    const float lpAlpha = lpCutoff / (float) currentSampleRate;
    const float lowSplit = 250.0f / (float) currentSampleRate;
    const float highSplit = 2500.0f / (float) currentSampleRate;

    const int delayLen = (int) delayBuf.size();
    const int delayOffset = juce::jlimit(1, juce::jmax(1, delayLen - 1), (int) (currentSampleRate * 0.32));
    const float lfoInc = (2.0f * 3.14159265f * 0.8f) / (float) currentSampleRate;

    for (int n = 0; n < samples; ++n) {
        float peak = 0.0f;
        for (int ch = 0; ch < channels; ++ch)
            peak = juce::jmax(peak, std::abs(buffer.getSample(ch, n)));

        envelope = 0.995f * envelope + 0.005f * peak;
        const float gateGain = (gateThreshold > 0.0001f && envelope < gateThreshold) ? 0.05f : 1.0f;

        chorusPhase += lfoInc;
        if (chorusPhase > 6.2831853f)
            chorusPhase -= 6.2831853f;
        const int chorusOffset = (int) (currentSampleRate * (0.012f + 0.005f * std::sin(chorusPhase)));

        for (int ch = 0; ch < channels; ++ch) {
            const float dry = buffer.getSample(ch, n);
            float x = dry * gateGain;

            if (ampModel == 1 || ampModel == 4) {
                hpState[ch] += hpAlpha * (x - hpState[ch]);
                x = x - hpState[ch];
            }

            const float biased = x + asymBias * x * x;
            x = (driveNorm > 0.0001f) ? (std::tanh(biased * driveGain) / driveNorm) : biased;

            if (ampModel == 2 || ampModel == 4 || boostOn) {
                const float stage2 = 1.0f + drive * 0.45f;
                x = std::tanh(x * stage2) / std::tanh(stage2);
            }

            lowBand[ch] += lowSplit * (x - lowBand[ch]);
            highBand[ch] += highSplit * (x - highBand[ch]);
            const float lows = lowBand[ch];
            const float highs = x - highBand[ch];
            const float mids = x - lows - highs;
            x = lows * bassMult + mids * midMult + highs * trebleMult;

            if (ampModel != 1 && ampModel != 4) {
                hpState[ch] += hpAlpha * (x - hpState[ch]);
                x = x - hpState[ch];
            }
            lpState[ch] += lpAlpha * (x - lpState[ch]);
            x = lpState[ch];

            if (delayLen > 0) {
                int cRead = delayWritePos - juce::jlimit(1, delayLen - 1, chorusOffset);
                if (cRead < 0) cRead += delayLen;
                const float chorusTap = delayBuf[ch][(size_t) cRead];
                x = x * (1.0f - chorusAmt * 0.4f) + chorusTap * (chorusAmt * 0.5f);

                int dRead = delayWritePos - delayOffset;
                if (dRead < 0) dRead += delayLen;
                const float echo = delayBuf[ch][(size_t) dRead];
                delayBuf[ch][(size_t) delayWritePos] = x + echo * 0.35f;
                x += echo * delayAmt * 0.5f;
            }

            x = juce::jlimit(-1.0f, 1.0f, x) * level;
            float out = dry * (1.0f - wet) + x * wet;
            if (! std::isfinite(out))
                out = dry;
            buffer.setSample(ch, n, out);
        }

        if (delayLen > 0)
            delayWritePos = (delayWritePos + 1) % delayLen;
    }

    const float totalReverb = juce::jlimit(0.0f, 1.0f, reverbAmt + (reverbAmt > 0.01f ? extraSpringReverb : 0.0f));
    if (totalReverb > 0.001f) {
        juce::Reverb::Parameters rp;
        rp.roomSize = ampModel == 0 ? (0.32f + totalReverb * 0.38f) : (0.4f + totalReverb * 0.5f);
        rp.damping = ampModel == 0 ? 0.25f : 0.45f;
        rp.wetLevel = totalReverb * 0.5f * wet;
        rp.dryLevel = 1.0f - totalReverb * 0.2f * wet;
        rp.width = 1.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters(rp);

        if (channels == 2)
            reverb.processStereo(buffer.getWritePointer(0), buffer.getWritePointer(1), samples);
Use code with caution.
else
reverb.processMono(buffer.getWritePointer(0), samples);
}
}
juce::AudioProcessorEditor* ForgeRigAudioProcessor::createEditor() {
return new ForgeRigAudioProcessorEditor(*this);
}
void ForgeRigAudioProcessor::getStateInformation(juce::MemoryBlock& dest) {
auto state = parameters.copyState();
std::unique_ptrjuce::XmlElement xml(state.createXml());
copyXmlToBinary(*xml, dest);
}
void ForgeRigAudioProcessor::setStateInformation(const void* data, int size) {
std::unique_ptrjuce::XmlElement xml(getXmlFromBinary(data, size));
if (xml && xml->hasTagName(parameters.state.getType()))
parameters.replaceState(juce::ValueTree::fromXml(*xml));
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
return new ForgeRigAudioProcessor();
}

---

#### 2. Replace `Source/PluginEditor.h`
Open **`Source/PluginEditor.h`** on GitHub, click the **Pencil icon (Edit)**, select all, and replace it with:

```cpp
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
    AmpTheme getThemeForModel(int index) const;

    ForgeRigAudioProcessor& processor;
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
