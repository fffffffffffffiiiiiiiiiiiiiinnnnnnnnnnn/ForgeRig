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

    add("GAIN", "Drive", 0.0f, 10.0f, 5.5f);
    add("BASS", "Bass", 0.0f, 10.0f, 5.0f);
    add("MID", "Mid", 0.0f, 10.0f, 5.0f);
    add("TREBLE", "Treble", 0.0f, 10.0f, 5.5f);
    add("LEVEL", "Level", 0.0f, 1.0f, 0.78f);

    add("GATE", "Gate", 0.0f, 1.0f, 0.05f);
    add("CHORUS", "Chorus", 0.0f, 1.0f, 0.0f);
    add("CHORUS_RATE", "Chorus Rate", 0.1f, 5.0f, 0.75f);
    add("DELAY", "Delay", 0.0f, 1.0f, 0.0f);
    add("DELAY_TIME", "Delay Time", 60.0f, 1200.0f, 360.0f);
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
    const size_t maxDelaySamples = (size_t) (currentSampleRate * 2.5);
    for (int ch = 0; ch < 2; ++ch) {
        delayBuf[ch].assign(maxDelaySamples, 0.0f);
        preHpState[ch] = 0.0f;
        interStageHp[ch] = 0.0f;
        dcBlockPrevIn[ch] = 0.0f;
        dcBlockPrevOut[ch] = 0.0f;
        lowBand[ch] = 0.0f;
        highBand[ch] = 0.0f;
        cabLp1[ch] = 0.0f;
        cabLp2[ch] = 0.0f;
        cabLp3[ch] = 0.0f;
        cabLp4[ch] = 0.0f;
        cabResBp[ch] = 0.0f;
        cabResLp[ch] = 0.0f;
        delayFeedbackLp[ch] = 0.0f;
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
    const float chorusRate = read("CHORUS_RATE");
    const float delayAmt = read("DELAY");
    const float delayTimeMs = read("DELAY_TIME");
    const float reverbAmt = read("REVERB");
    const float wet = read("MIX");

    // Amp circuit & matching speaker cabinet parameters
    float stage1Scale = 2.0f;
    float stage2Scale = 0.0f;
    float asymPos = 1.0f;
    float asymNeg = 1.0f;
    float preTightHz = 80.0f;
    float cabCutoffHz = 4800.0f;
    float cabResFreqHz = 110.0f;
    float cabResGain = 0.35f;
    float modelBassBias = 1.0f;
    float modelMidBias = 1.0f;
    float modelTrebleBias = 1.0f;
    float outputTrim = 1.0f;
    float extraSpringReverb = 0.0f;

    switch (ampModel) {
        case 0: // Fender Blackface / Twin Clean + 1x12 Open Back Cab
            stage1Scale = 0.75f;
            stage2Scale = 0.0f;
            asymPos = 1.08f;
            asymNeg = 0.94f;
            preTightHz = 55.0f;
            cabCutoffHz = 6200.0f;
            cabResFreqHz = 98.0f;
            cabResGain = 0.25f;
            modelBassBias = 1.15f;
            modelMidBias = 0.68f;
            modelTrebleBias = 1.32f;
            outputTrim = 1.15f;
            extraSpringReverb = 0.24f;
            break;

        case 1: // Marshall JCM800 (2203/2204) + 4x12 Greenback Cab
            stage1Scale = 2.6f;
            stage2Scale = 1.45f;
            asymPos = 1.28f;
            asymNeg = 0.85f;
            preTightHz = 115.0f;
            cabCutoffHz = 4900.0f;
            cabResFreqHz = 115.0f;
            cabResGain = 0.42f;
            modelBassBias = 0.90f;
            modelMidBias = 1.42f;
            modelTrebleBias = 1.22f;
            outputTrim = 0.95f;
            break;

        case 2: // Soldano SLO-100 + 4x12 Eminence/V30 Cab
            stage1Scale = 3.8f;
            stage2Scale = 2.6f;
            asymPos = 1.22f;
            asymNeg = 0.90f;
            preTightHz = 100.0f;
            cabCutoffHz = 4600.0f;
            cabResFreqHz = 110.0f;
            cabResGain = 0.40f;
            modelBassBias = 1.05f;
            modelMidBias = 1.24f;
            modelTrebleBias = 1.18f;
            outputTrim = 0.88f;
            break;

        case 3: // Orange Rockerverb + 4x12 Thick British Cab
            stage1Scale = 3.2f;
            stage2Scale = 2.1f;
            asymPos = 1.35f;
            asymNeg = 0.82f;
            preTightHz = 78.0f;
            cabCutoffHz = 4100.0f;
            cabResFreqHz = 125.0f;
            cabResGain = 0.50f;
            modelBassBias = 1.28f;
            modelMidBias = 1.26f;
            modelTrebleBias = 0.88f;
            outputTrim = 0.92f;
            break;

        case 4: // Mesa Boogie Dual Rectifier + 4x12 Oversized V30 Cab
            stage1Scale = 4.2f;
            stage2Scale = 3.1f;
            asymPos = 1.15f;
            asymNeg = 0.92f;
            preTightHz = 130.0f; // Tight pre-gain bass cut eliminates Recto mud
            cabCutoffHz = 4750.0f;
            cabResFreqHz = 105.0f;
            cabResGain = 0.55f;
            modelBassBias = 1.35f;
            modelMidBias = 0.62f; // Classic Recto mid-scoop
            modelTrebleBias = 1.28f;
            outputTrim = 0.85f;
            break;

        default:
            break;
    }

    if (boostOn) {
        stage1Scale *= 1.45f;
        stage2Scale = juce::jmax(1.35f, stage2Scale * 1.35f);
        modelTrebleBias *= 1.14f;
    }

    const float sr = (float) currentSampleRate;
    const float gateThreshold = gate * 0.03f;

    const float g1 = 1.0f + drive * stage1Scale;
    const float g1Norm = std::tanh(g1);
    const float g2 = 1.0f + drive * stage2Scale;
    const float g2Norm = std::tanh(g2);

    const float bassMult = juce::Decibels::decibelsToGain((bass - 5.0f) * 2.2f) * modelBassBias;
    const float midMult = juce::Decibels::decibelsToGain((mid - 5.0f) * 1.8f) * modelMidBias;
    const float trebleMult = juce::Decibels::decibelsToGain((treble - 5.0f) * 2.2f) * modelTrebleBias;

    const float preHpAlpha = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * preTightHz) / sr);
    const float interHpAlpha = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 110.0f) / sr);
    const float lowSplit = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 240.0f) / sr);
    const float highSplit = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 2200.0f) / sr);

    // 4-pole speaker cabinet low-pass & resonance coefficients
    const float cabLpAlpha = juce::jlimit(0.01f, 0.85f, (2.0f * 3.14159265f * cabCutoffHz) / sr);
    const float cabF = juce::jlimit(0.005f, 0.4f, 2.0f * std::sin(3.14159265f * cabResFreqHz / sr));
    const float cabQ = 0.35f; // Warm speaker thump damping

    const int delayLen = (int) delayBuf.size();
    const int delaySamples = (int) ((delayTimeMs * 0.001f) * sr);
    const int delayOffset = juce::jlimit(1, juce::jmax(1, delayLen - 1), delaySamples);
    const float lfoInc = (2.0f * 3.14159265f * chorusRate) / sr;
    const float dlyDampAlpha = juce::jlimit(0.05f, 0.8f, (2.0f * 3.14159265f * 3200.0f) / sr);

    for (int n = 0; n < samples; ++n) {
        float peak = 0.0f;
        for (int ch = 0; ch < channels; ++ch)
            peak = juce::jmax(peak, std::abs(buffer.getSample(ch, n)));

        envelope = 0.995f * envelope + 0.005f * peak;
        const float gateGain = (gateThreshold > 0.0001f && envelope < gateThreshold) ? 0.03f : 1.0f;

        chorusPhase += lfoInc;
        if (chorusPhase > 6.2831853f)
            chorusPhase -= 6.2831853f;
        const int chorusOffset = (int) (sr * (0.014f + 0.006f * std::sin(chorusPhase)));

        for (int ch = 0; ch < channels; ++ch) {
            const float dry = buffer.getSample(ch, n);
            float x = dry * gateGain;

            // 1. Pre-gain tight filter (removes sub-bass flub before distortion)
            preHpState[ch] += preHpAlpha * (x - preHpState[ch]);
            x = x - preHpState[ch];

Use code with caution.
// 2. First tube preamp stage (asymmetric triode clipping)
const float shaped1 = (x >= 0.0f) ? (x * asymPos) : (x * asymNeg);
x = (g1Norm > 0.0001f) ? (std::tanh(shaped1 * g1) / g1Norm) : shaped1;
// 3. Second cascading preamp stage (for JCM800, Soldano, Orange, Mesa, or Boost)
if (stage2Scale > 0.01f) {
interStageHp[ch] += interHpAlpha * (x - interStageHp[ch]);
x = x - interStageHp[ch];
x = (g2Norm > 0.0001f) ? (std::tanh(x * g2) / g2Norm) : x;
}
// 4. DC blocker (prevents asymmetric clipping offset)
const float dcOut = x - dcBlockPrevIn[ch] + 0.995f * dcBlockPrevOut[ch];
dcBlockPrevIn[ch] = x;
dcBlockPrevOut[ch] = dcOut;
x = dcOut;
// 5. 3-Band Tone Stack
lowBand[ch] += lowSplit * (x - lowBand[ch]);
highBand[ch] += highSplit * (x - highBand[ch]);
const float lows = lowBand[ch];
const float highs = x - highBand[ch];
const float mids = x - lows - highs;
x = lows * bassMult + mids * midMult + highs * trebleMult;
// 6. Speaker Cabinet Resonance (Thump) + 4-Pole (24 dB/oct) Fizz Filter
const float cabHp = x - cabResLp[ch] - cabQ * cabResBp[ch];
cabResBp[ch] += cabF * cabHp;
cabResLp[ch] += cabF * cabResBp[ch];
x += cabResBp[ch] * cabResGain;
cabLp1[ch] += cabLpAlpha * (x - cabLp1[ch]);
cabLp2[ch] += cabLpAlpha * (cabLp1[ch] - cabLp2[ch]);
cabLp3[ch] += cabLpAlpha * (cabLp2[ch] - cabLp3[ch]);
cabLp4[ch] += cabLpAlpha * (cabLp3[ch] - cabLp4[ch]);
x = cabLp4[ch];
// 7. Tempo-controlled Chorus & Analog-damped Delay
if (delayLen > 0) {
int cRead = delayWritePos - juce::jlimit(1, delayLen - 1, chorusOffset);
if (cRead < 0) cRead += delayLen;
const float chorusTap = delayBuf[ch][(size_t) cRead];
x = x * (1.0f - chorusAmt * 0.35f) + chorusTap * (chorusAmt * 0.55f);
int dRead = delayWritePos - delayOffset;
if (dRead < 0) dRead += delayLen;
const float rawEcho = delayBuf[ch][(size_t) dRead];
delayFeedbackLp[ch] += dlyDampAlpha * (rawEcho - delayFeedbackLp[ch]);
delayBuf[ch][(size_t) delayWritePos] = x + delayFeedbackLp[ch] * 0.38f;
x += delayFeedbackLp[ch] * delayAmt * 0.55f;
}
x = juce::jlimit(-1.0f, 1.0f, x * outputTrim) * level;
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
rp.roomSize = ampModel == 0 ? (0.34f + totalReverb * 0.36f) : (0.4f + totalReverb * 0.5f);
rp.damping = ampModel == 0 ? 0.22f : 0.45f;
rp.wetLevel = totalReverb * 0.5f * wet;
rp.dryLevel = 1.0f - totalReverb * 0.2f * wet;
rp.width = 1.0f;
rp.freezeMode = 0.0f;
reverb.setParameters(rp);
if (channels == 2)
reverb.processStereo(buffer.getWritePointer(0), buffer.getWritePointer(1), samples);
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

#### 3. Replace `Source/PluginEditor.h`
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

    std::array<juce::Slider, 12> knobs;
    std::array<juce::Label, 12> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 12> attachments;

    const std::array<const char*, 5> ampShortNames { "FENDER", "JCM800", "SOLDANO", "ORANGE", "MESA" };
    const std::array<const char*, 12> ids {
        "GAIN", "BASS", "MID", "TREBLE", "LEVEL",
        "GATE", "CHORUS", "CHORUS_RATE", "DELAY", "DELAY_TIME", "REVERB", "MIX"
    };
    const std::array<const char*, 12> names {
        "DRIVE", "BASS", "MIDS", "TREBLE", "MASTER",
        "GATE", "CHORUS", "CH. RATE", "DELAY", "DLY MS", "REVERB", "WET"
    };

    void drawRackScrew(juce::Graphics& g, float cx, float cy) const;
    void drawAmpHeadFaceplate(juce::Graphics& g, juce::Rectangle<float> bounds, const AmpTheme& theme) const;
    void drawFxRackModule(juce::Graphics& g, juce::Rectangle<float> bounds, const AmpTheme& theme) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ForgeRigAudioProcessorEditor)
};#include "PluginProcessor.h"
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

    add("GAIN", "Drive", 0.0f, 10.0f, 5.5f);
    add("BASS", "Bass", 0.0f, 10.0f, 5.0f);
    add("MID", "Mid", 0.0f, 10.0f, 5.0f);
    add("TREBLE", "Treble", 0.0f, 10.0f, 5.5f);
    add("LEVEL", "Level", 0.0f, 1.0f, 0.78f);

    add("GATE", "Gate", 0.0f, 1.0f, 0.05f);
    add("CHORUS", "Chorus", 0.0f, 1.0f, 0.0f);
    add("CHORUS_RATE", "Chorus Rate", 0.1f, 5.0f, 0.75f);
    add("DELAY", "Delay", 0.0f, 1.0f, 0.0f);
    add("DELAY_TIME", "Delay Time", 60.0f, 1200.0f, 360.0f);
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
    const size_t maxDelaySamples = (size_t) (currentSampleRate * 2.5);
    for (int ch = 0; ch < 2; ++ch) {
        delayBuf[ch].assign(maxDelaySamples, 0.0f);
        preHpState[ch] = 0.0f;
        interStageHp[ch] = 0.0f;
        dcBlockPrevIn[ch] = 0.0f;
        dcBlockPrevOut[ch] = 0.0f;
        lowBand[ch] = 0.0f;
        highBand[ch] = 0.0f;
        cabLp1[ch] = 0.0f;
        cabLp2[ch] = 0.0f;
        cabLp3[ch] = 0.0f;
        cabLp4[ch] = 0.0f;
        cabResBp[ch] = 0.0f;
        cabResLp[ch] = 0.0f;
        delayFeedbackLp[ch] = 0.0f;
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
    const float chorusRate = read("CHORUS_RATE");
    const float delayAmt = read("DELAY");
    const float delayTimeMs = read("DELAY_TIME");
    const float reverbAmt = read("REVERB");
    const float wet = read("MIX");

    // Amp circuit & matching speaker cabinet parameters
    float stage1Scale = 2.0f;
    float stage2Scale = 0.0f;
    float asymPos = 1.0f;
    float asymNeg = 1.0f;
    float preTightHz = 80.0f;
    float cabCutoffHz = 4800.0f;
    float cabResFreqHz = 110.0f;
    float cabResGain = 0.35f;
    float modelBassBias = 1.0f;
    float modelMidBias = 1.0f;
    float modelTrebleBias = 1.0f;
    float outputTrim = 1.0f;
    float extraSpringReverb = 0.0f;

    switch (ampModel) {
        case 0: // Fender Blackface / Twin Clean + 1x12 Open Back Cab
            stage1Scale = 0.75f;
            stage2Scale = 0.0f;
            asymPos = 1.08f;
            asymNeg = 0.94f;
            preTightHz = 55.0f;
            cabCutoffHz = 6200.0f;
            cabResFreqHz = 98.0f;
            cabResGain = 0.25f;
            modelBassBias = 1.15f;
            modelMidBias = 0.68f;
            modelTrebleBias = 1.32f;
            outputTrim = 1.15f;
            extraSpringReverb = 0.24f;
            break;

        case 1: // Marshall JCM800 (2203/2204) + 4x12 Greenback Cab
            stage1Scale = 2.6f;
            stage2Scale = 1.45f;
            asymPos = 1.28f;
            asymNeg = 0.85f;
            preTightHz = 115.0f;
            cabCutoffHz = 4900.0f;
            cabResFreqHz = 115.0f;
            cabResGain = 0.42f;
            modelBassBias = 0.90f;
            modelMidBias = 1.42f;
            modelTrebleBias = 1.22f;
            outputTrim = 0.95f;
            break;

        case 2: // Soldano SLO-100 + 4x12 Eminence/V30 Cab
            stage1Scale = 3.8f;
            stage2Scale = 2.6f;
            asymPos = 1.22f;
            asymNeg = 0.90f;
            preTightHz = 100.0f;
            cabCutoffHz = 4600.0f;
            cabResFreqHz = 110.0f;
            cabResGain = 0.40f;
            modelBassBias = 1.05f;
            modelMidBias = 1.24f;
            modelTrebleBias = 1.18f;
            outputTrim = 0.88f;
            break;

        case 3: // Orange Rockerverb + 4x12 Thick British Cab
            stage1Scale = 3.2f;
            stage2Scale = 2.1f;
            asymPos = 1.35f;
            asymNeg = 0.82f;
            preTightHz = 78.0f;
            cabCutoffHz = 4100.0f;
            cabResFreqHz = 125.0f;
            cabResGain = 0.50f;
            modelBassBias = 1.28f;
            modelMidBias = 1.26f;
            modelTrebleBias = 0.88f;
            outputTrim = 0.92f;
            break;

        case 4: // Mesa Boogie Dual Rectifier + 4x12 Oversized V30 Cab
            stage1Scale = 4.2f;
            stage2Scale = 3.1f;
            asymPos = 1.15f;
            asymNeg = 0.92f;
            preTightHz = 130.0f; // Tight pre-gain bass cut eliminates Recto mud
            cabCutoffHz = 4750.0f;
            cabResFreqHz = 105.0f;
            cabResGain = 0.55f;
            modelBassBias = 1.35f;
            modelMidBias = 0.62f; // Classic Recto mid-scoop
            modelTrebleBias = 1.28f;
            outputTrim = 0.85f;
            break;

        default:
            break;
    }

    if (boostOn) {
        stage1Scale *= 1.45f;
        stage2Scale = juce::jmax(1.35f, stage2Scale * 1.35f);
        modelTrebleBias *= 1.14f;
    }

    const float sr = (float) currentSampleRate;
    const float gateThreshold = gate * 0.03f;

    const float g1 = 1.0f + drive * stage1Scale;
    const float g1Norm = std::tanh(g1);
    const float g2 = 1.0f + drive * stage2Scale;
    const float g2Norm = std::tanh(g2);

    const float bassMult = juce::Decibels::decibelsToGain((bass - 5.0f) * 2.2f) * modelBassBias;
    const float midMult = juce::Decibels::decibelsToGain((mid - 5.0f) * 1.8f) * modelMidBias;
    const float trebleMult = juce::Decibels::decibelsToGain((treble - 5.0f) * 2.2f) * modelTrebleBias;

    const float preHpAlpha = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * preTightHz) / sr);
    const float interHpAlpha = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 110.0f) / sr);
    const float lowSplit = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 240.0f) / sr);
    const float highSplit = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 2200.0f) / sr);

    // 4-pole speaker cabinet low-pass & resonance coefficients
    const float cabLpAlpha = juce::jlimit(0.01f, 0.85f, (2.0f * 3.14159265f * cabCutoffHz) / sr);
    const float cabF = juce::jlimit(0.005f, 0.4f, 2.0f * std::sin(3.14159265f * cabResFreqHz / sr));
    const float cabQ = 0.35f; // Warm speaker thump damping

    const int delayLen = (int) delayBuf.size();
    const int delaySamples = (int) ((delayTimeMs * 0.001f) * sr);
    const int delayOffset = juce::jlimit(1, juce::jmax(1, delayLen - 1), delaySamples);
    const float lfoInc = (2.0f * 3.14159265f * chorusRate) / sr;
    const float dlyDampAlpha = juce::jlimit(0.05f, 0.8f, (2.0f * 3.14159265f * 3200.0f) / sr);

    for (int n = 0; n < samples; ++n) {
        float peak = 0.0f;
        for (int ch = 0; ch < channels; ++ch)
            peak = juce::jmax(peak, std::abs(buffer.getSample(ch, n)));

        envelope = 0.995f * envelope + 0.005f * peak;
        const float gateGain = (gateThreshold > 0.0001f && envelope < gateThreshold) ? 0.03f : 1.0f;

        chorusPhase += lfoInc;
        if (chorusPhase > 6.2831853f)
            chorusPhase -= 6.2831853f;
        const int chorusOffset = (int) (sr * (0.014f + 0.006f * std::sin(chorusPhase)));

        for (int ch = 0; ch < channels; ++ch) {
            const float dry = buffer.getSample(ch, n);
            float x = dry * gateGain;

            // 1. Pre-gain tight filter (removes sub-bass flub before distortion)
            preHpState[ch] += preHpAlpha * (x - preHpState[ch]);
            x = x - preHpState[ch];

Use code with caution.
// 2. First tube preamp stage (asymmetric triode clipping)
const float shaped1 = (x >= 0.0f) ? (x * asymPos) : (x * asymNeg);
x = (g1Norm > 0.0001f) ? (std::tanh(shaped1 * g1) / g1Norm) : shaped1;
// 3. Second cascading preamp stage (for JCM800, Soldano, Orange, Mesa, or Boost)
if (stage2Scale > 0.01f) {
interStageHp[ch] += interHpAlpha * (x - interStageHp[ch]);
x = x - interStageHp[ch];
x = (g2Norm > 0.0001f) ? (std::tanh(x * g2) / g2Norm) : x;
}
// 4. DC blocker (prevents asymmetric clipping offset)
const float dcOut = x - dcBlockPrevIn[ch] + 0.995f * dcBlockPrevOut[ch];
dcBlockPrevIn[ch] = x;
dcBlockPrevOut[ch] = dcOut;
x = dcOut;
// 5. 3-Band Tone Stack
lowBand[ch] += lowSplit * (x - lowBand[ch]);
highBand[ch] += highSplit * (x - highBand[ch]);
const float lows = lowBand[ch];
const float highs = x - highBand[ch];
const float mids = x - lows - highs;
x = lows * bassMult + mids * midMult + highs * trebleMult;
// 6. Speaker Cabinet Resonance (Thump) + 4-Pole (24 dB/oct) Fizz Filter
const float cabHp = x - cabResLp[ch] - cabQ * cabResBp[ch];
cabResBp[ch] += cabF * cabHp;
cabResLp[ch] += cabF * cabResBp[ch];
x += cabResBp[ch] * cabResGain;
cabLp1[ch] += cabLpAlpha * (x - cabLp1[ch]);
cabLp2[ch] += cabLpAlpha * (cabLp1[ch] - cabLp2[ch]);
cabLp3[ch] += cabLpAlpha * (cabLp2[ch] - cabLp3[ch]);
cabLp4[ch] += cabLpAlpha * (cabLp3[ch] - cabLp4[ch]);
x = cabLp4[ch];
// 7. Tempo-controlled Chorus & Analog-damped Delay
if (delayLen > 0) {
int cRead = delayWritePos - juce::jlimit(1, delayLen - 1, chorusOffset);
if (cRead < 0) cRead += delayLen;
const float chorusTap = delayBuf[ch][(size_t) cRead];
x = x * (1.0f - chorusAmt * 0.35f) + chorusTap * (chorusAmt * 0.55f);
int dRead = delayWritePos - delayOffset;
if (dRead < 0) dRead += delayLen;
const float rawEcho = delayBuf[ch][(size_t) dRead];
delayFeedbackLp[ch] += dlyDampAlpha * (rawEcho - delayFeedbackLp[ch]);
delayBuf[ch][(size_t) delayWritePos] = x + delayFeedbackLp[ch] * 0.38f;
x += delayFeedbackLp[ch] * delayAmt * 0.55f;
}
x = juce::jlimit(-1.0f, 1.0f, x * outputTrim) * level;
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
rp.roomSize = ampModel == 0 ? (0.34f + totalReverb * 0.36f) : (0.4f + totalReverb * 0.5f);
rp.damping = ampModel == 0 ? 0.22f : 0.45f;
rp.wetLevel = totalReverb * 0.5f * wet;
rp.dryLevel = 1.0f - totalReverb * 0.2f * wet;
rp.width = 1.0f;
rp.freezeMode = 0.0f;
reverb.setParameters(rp);
if (channels == 2)
reverb.processStereo(buffer.getWritePointer(0), buffer.getWritePointer(1), samples);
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

#### 3. Replace `Source/PluginEditor.h`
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

    std::array<juce::Slider, 12> knobs;
    std::array<juce::Label, 12> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 12> attachments;

    const std::array<const char*, 5> ampShortNames { "FENDER", "JCM800", "SOLDANO", "ORANGE", "MESA" };
    const std::array<const char*, 12> ids {
        "GAIN", "BASS", "MID", "TREBLE", "LEVEL",
        "GATE", "CHORUS", "CHORUS_RATE", "DELAY", "DELAY_TIME", "REVERB", "MIX"
    };
    const std::array<const char*, 12> names {
        "DRIVE", "BASS", "MIDS", "TREBLE", "MASTER",
        "GATE", "CHORUS", "CH. RATE", "DELAY", "DLY MS", "REVERB", "WET"
    };

    void drawRackScrew(juce::Graphics& g, float cx, float cy) const;
    void drawAmpHeadFaceplate(juce::Graphics& g, juce::Rectangle<float> bounds, const AmpTheme& theme) const;
    void drawFxRackModule(juce::Graphics& g, juce::Rectangle<float> bounds, const AmpTheme& theme) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ForgeRigAudioProcessorEditor)
};#include "PluginProcessor.h"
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

    add("GAIN", "Drive", 0.0f, 10.0f, 5.5f);
    add("BASS", "Bass", 0.0f, 10.0f, 5.0f);
    add("MID", "Mid", 0.0f, 10.0f, 5.0f);
    add("TREBLE", "Treble", 0.0f, 10.0f, 5.5f);
    add("LEVEL", "Level", 0.0f, 1.0f, 0.78f);

    add("GATE", "Gate", 0.0f, 1.0f, 0.05f);
    add("CHORUS", "Chorus", 0.0f, 1.0f, 0.0f);
    add("CHORUS_RATE", "Chorus Rate", 0.1f, 5.0f, 0.75f);
    add("DELAY", "Delay", 0.0f, 1.0f, 0.0f);
    add("DELAY_TIME", "Delay Time", 60.0f, 1200.0f, 360.0f);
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
    const size_t maxDelaySamples = (size_t) (currentSampleRate * 2.5);
    for (int ch = 0; ch < 2; ++ch) {
        delayBuf[ch].assign(maxDelaySamples, 0.0f);
        preHpState[ch] = 0.0f;
        interStageHp[ch] = 0.0f;
        dcBlockPrevIn[ch] = 0.0f;
        dcBlockPrevOut[ch] = 0.0f;
        lowBand[ch] = 0.0f;
        highBand[ch] = 0.0f;
        cabLp1[ch] = 0.0f;
        cabLp2[ch] = 0.0f;
        cabLp3[ch] = 0.0f;
        cabLp4[ch] = 0.0f;
        cabResBp[ch] = 0.0f;
        cabResLp[ch] = 0.0f;
        delayFeedbackLp[ch] = 0.0f;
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
    const float chorusRate = read("CHORUS_RATE");
    const float delayAmt = read("DELAY");
    const float delayTimeMs = read("DELAY_TIME");
    const float reverbAmt = read("REVERB");
    const float wet = read("MIX");

    // Amp circuit & matching speaker cabinet parameters
    float stage1Scale = 2.0f;
    float stage2Scale = 0.0f;
    float asymPos = 1.0f;
    float asymNeg = 1.0f;
    float preTightHz = 80.0f;
    float cabCutoffHz = 4800.0f;
    float cabResFreqHz = 110.0f;
    float cabResGain = 0.35f;
    float modelBassBias = 1.0f;
    float modelMidBias = 1.0f;
    float modelTrebleBias = 1.0f;
    float outputTrim = 1.0f;
    float extraSpringReverb = 0.0f;

    switch (ampModel) {
        case 0: // Fender Blackface / Twin Clean + 1x12 Open Back Cab
            stage1Scale = 0.75f;
            stage2Scale = 0.0f;
            asymPos = 1.08f;
            asymNeg = 0.94f;
            preTightHz = 55.0f;
            cabCutoffHz = 6200.0f;
            cabResFreqHz = 98.0f;
            cabResGain = 0.25f;
            modelBassBias = 1.15f;
            modelMidBias = 0.68f;
            modelTrebleBias = 1.32f;
            outputTrim = 1.15f;
            extraSpringReverb = 0.24f;
            break;

        case 1: // Marshall JCM800 (2203/2204) + 4x12 Greenback Cab
            stage1Scale = 2.6f;
            stage2Scale = 1.45f;
            asymPos = 1.28f;
            asymNeg = 0.85f;
            preTightHz = 115.0f;
            cabCutoffHz = 4900.0f;
            cabResFreqHz = 115.0f;
            cabResGain = 0.42f;
            modelBassBias = 0.90f;
            modelMidBias = 1.42f;
            modelTrebleBias = 1.22f;
            outputTrim = 0.95f;
            break;

        case 2: // Soldano SLO-100 + 4x12 Eminence/V30 Cab
            stage1Scale = 3.8f;
            stage2Scale = 2.6f;
            asymPos = 1.22f;
            asymNeg = 0.90f;
            preTightHz = 100.0f;
            cabCutoffHz = 4600.0f;
            cabResFreqHz = 110.0f;
            cabResGain = 0.40f;
            modelBassBias = 1.05f;
            modelMidBias = 1.24f;
            modelTrebleBias = 1.18f;
            outputTrim = 0.88f;
            break;

        case 3: // Orange Rockerverb + 4x12 Thick British Cab
            stage1Scale = 3.2f;
            stage2Scale = 2.1f;
            asymPos = 1.35f;
            asymNeg = 0.82f;
            preTightHz = 78.0f;
            cabCutoffHz = 4100.0f;
            cabResFreqHz = 125.0f;
            cabResGain = 0.50f;
            modelBassBias = 1.28f;
            modelMidBias = 1.26f;
            modelTrebleBias = 0.88f;
            outputTrim = 0.92f;
            break;

        case 4: // Mesa Boogie Dual Rectifier + 4x12 Oversized V30 Cab
            stage1Scale = 4.2f;
            stage2Scale = 3.1f;
            asymPos = 1.15f;
            asymNeg = 0.92f;
            preTightHz = 130.0f; // Tight pre-gain bass cut eliminates Recto mud
            cabCutoffHz = 4750.0f;
            cabResFreqHz = 105.0f;
            cabResGain = 0.55f;
            modelBassBias = 1.35f;
            modelMidBias = 0.62f; // Classic Recto mid-scoop
            modelTrebleBias = 1.28f;
            outputTrim = 0.85f;
            break;

        default:
            break;
    }

    if (boostOn) {
        stage1Scale *= 1.45f;
        stage2Scale = juce::jmax(1.35f, stage2Scale * 1.35f);
        modelTrebleBias *= 1.14f;
    }

    const float sr = (float) currentSampleRate;
    const float gateThreshold = gate * 0.03f;

    const float g1 = 1.0f + drive * stage1Scale;
    const float g1Norm = std::tanh(g1);
    const float g2 = 1.0f + drive * stage2Scale;
    const float g2Norm = std::tanh(g2);

    const float bassMult = juce::Decibels::decibelsToGain((bass - 5.0f) * 2.2f) * modelBassBias;
    const float midMult = juce::Decibels::decibelsToGain((mid - 5.0f) * 1.8f) * modelMidBias;
    const float trebleMult = juce::Decibels::decibelsToGain((treble - 5.0f) * 2.2f) * modelTrebleBias;

    const float preHpAlpha = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * preTightHz) / sr);
    const float interHpAlpha = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 110.0f) / sr);
    const float lowSplit = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 240.0f) / sr);
    const float highSplit = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 2200.0f) / sr);

    // 4-pole speaker cabinet low-pass & resonance coefficients
    const float cabLpAlpha = juce::jlimit(0.01f, 0.85f, (2.0f * 3.14159265f * cabCutoffHz) / sr);
    const float cabF = juce::jlimit(0.005f, 0.4f, 2.0f * std::sin(3.14159265f * cabResFreqHz / sr));
    const float cabQ = 0.35f; // Warm speaker thump damping

    const int delayLen = (int) delayBuf.size();
    const int delaySamples = (int) ((delayTimeMs * 0.001f) * sr);
    const int delayOffset = juce::jlimit(1, juce::jmax(1, delayLen - 1), delaySamples);
    const float lfoInc = (2.0f * 3.14159265f * chorusRate) / sr;
    const float dlyDampAlpha = juce::jlimit(0.05f, 0.8f, (2.0f * 3.14159265f * 3200.0f) / sr);

    for (int n = 0; n < samples; ++n) {
        float peak = 0.0f;
        for (int ch = 0; ch < channels; ++ch)
            peak = juce::jmax(peak, std::abs(buffer.getSample(ch, n)));

        envelope = 0.995f * envelope + 0.005f * peak;
        const float gateGain = (gateThreshold > 0.0001f && envelope < gateThreshold) ? 0.03f : 1.0f;

        chorusPhase += lfoInc;
        if (chorusPhase > 6.2831853f)
            chorusPhase -= 6.2831853f;
        const int chorusOffset = (int) (sr * (0.014f + 0.006f * std::sin(chorusPhase)));

        for (int ch = 0; ch < channels; ++ch) {
            const float dry = buffer.getSample(ch, n);
            float x = dry * gateGain;

            // 1. Pre-gain tight filter (removes sub-bass flub before distortion)
            preHpState[ch] += preHpAlpha * (x - preHpState[ch]);
            x = x - preHpState[ch];

Use code with caution.
// 2. First tube preamp stage (asymmetric triode clipping)
const float shaped1 = (x >= 0.0f) ? (x * asymPos) : (x * asymNeg);
x = (g1Norm > 0.0001f) ? (std::tanh(shaped1 * g1) / g1Norm) : shaped1;
// 3. Second cascading preamp stage (for JCM800, Soldano, Orange, Mesa, or Boost)
if (stage2Scale > 0.01f) {
interStageHp[ch] += interHpAlpha * (x - interStageHp[ch]);
x = x - interStageHp[ch];
x = (g2Norm > 0.0001f) ? (std::tanh(x * g2) / g2Norm) : x;
}
// 4. DC blocker (prevents asymmetric clipping offset)
const float dcOut = x - dcBlockPrevIn[ch] + 0.995f * dcBlockPrevOut[ch];
dcBlockPrevIn[ch] = x;
dcBlockPrevOut[ch] = dcOut;
x = dcOut;
// 5. 3-Band Tone Stack
lowBand[ch] += lowSplit * (x - lowBand[ch]);
highBand[ch] += highSplit * (x - highBand[ch]);
const float lows = lowBand[ch];
const float highs = x - highBand[ch];
const float mids = x - lows - highs;
x = lows * bassMult + mids * midMult + highs * trebleMult;
// 6. Speaker Cabinet Resonance (Thump) + 4-Pole (24 dB/oct) Fizz Filter
const float cabHp = x - cabResLp[ch] - cabQ * cabResBp[ch];
cabResBp[ch] += cabF * cabHp;
cabResLp[ch] += cabF * cabResBp[ch];
x += cabResBp[ch] * cabResGain;
cabLp1[ch] += cabLpAlpha * (x - cabLp1[ch]);
cabLp2[ch] += cabLpAlpha * (cabLp1[ch] - cabLp2[ch]);
cabLp3[ch] += cabLpAlpha * (cabLp2[ch] - cabLp3[ch]);
cabLp4[ch] += cabLpAlpha * (cabLp3[ch] - cabLp4[ch]);
x = cabLp4[ch];
// 7. Tempo-controlled Chorus & Analog-damped Delay
if (delayLen > 0) {
int cRead = delayWritePos - juce::jlimit(1, delayLen - 1, chorusOffset);
if (cRead < 0) cRead += delayLen;
const float chorusTap = delayBuf[ch][(size_t) cRead];
x = x * (1.0f - chorusAmt * 0.35f) + chorusTap * (chorusAmt * 0.55f);
int dRead = delayWritePos - delayOffset;
if (dRead < 0) dRead += delayLen;
const float rawEcho = delayBuf[ch][(size_t) dRead];
delayFeedbackLp[ch] += dlyDampAlpha * (rawEcho - delayFeedbackLp[ch]);
delayBuf[ch][(size_t) delayWritePos] = x + delayFeedbackLp[ch] * 0.38f;
x += delayFeedbackLp[ch] * delayAmt * 0.55f;
}
x = juce::jlimit(-1.0f, 1.0f, x * outputTrim) * level;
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
rp.roomSize = ampModel == 0 ? (0.34f + totalReverb * 0.36f) : (0.4f + totalReverb * 0.5f);
rp.damping = ampModel == 0 ? 0.22f : 0.45f;
rp.wetLevel = totalReverb * 0.5f * wet;
rp.dryLevel = 1.0f - totalReverb * 0.2f * wet;
rp.width = 1.0f;
rp.freezeMode = 0.0f;
reverb.setParameters(rp);
if (channels == 2)
reverb.processStereo(buffer.getWritePointer(0), buffer.getWritePointer(1), samples);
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

#### 3. Replace `Source/PluginEditor.h`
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

    std::array<juce::Slider, 12> knobs;
    std::array<juce::Label, 12> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 12> attachments;

    const std::array<const char*, 5> ampShortNames { "FENDER", "JCM800", "SOLDANO", "ORANGE", "MESA" };
    const std::array<const char*, 12> ids {
        "GAIN", "BASS", "MID", "TREBLE", "LEVEL",
        "GATE", "CHORUS", "CHORUS_RATE", "DELAY", "DELAY_TIME", "REVERB", "MIX"
    };
    const std::array<const char*, 12> names {
        "DRIVE", "BASS", "MIDS", "TREBLE", "MASTER",
        "GATE", "CHORUS", "CH. RATE", "DELAY", "DLY MS", "REVERB", "WET"
    };

    void drawRackScrew(juce::Graphics& g, float cx, float cy) const;
    void drawAmpHeadFaceplate(juce::Graphics& g, juce::Rectangle<float> bounds, const AmpTheme& theme) const;
    void drawFxRackModule(juce::Graphics& g, juce::Rectangle<float> bounds, const AmpTheme& theme) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ForgeRigAudioProcessorEditor)
};#include "PluginProcessor.h"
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

    add("GAIN", "Drive", 0.0f, 10.0f, 5.5f);
    add("BASS", "Bass", 0.0f, 10.0f, 5.0f);
    add("MID", "Mid", 0.0f, 10.0f, 5.0f);
    add("TREBLE", "Treble", 0.0f, 10.0f, 5.5f);
    add("LEVEL", "Level", 0.0f, 1.0f, 0.78f);

    add("GATE", "Gate", 0.0f, 1.0f, 0.05f);
    add("CHORUS", "Chorus", 0.0f, 1.0f, 0.0f);
    add("CHORUS_RATE", "Chorus Rate", 0.1f, 5.0f, 0.75f);
    add("DELAY", "Delay", 0.0f, 1.0f, 0.0f);
    add("DELAY_TIME", "Delay Time", 60.0f, 1200.0f, 360.0f);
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
    const size_t maxDelaySamples = (size_t) (currentSampleRate * 2.5);
    for (int ch = 0; ch < 2; ++ch) {
        delayBuf[ch].assign(maxDelaySamples, 0.0f);
        preHpState[ch] = 0.0f;
        interStageHp[ch] = 0.0f;
        dcBlockPrevIn[ch] = 0.0f;
        dcBlockPrevOut[ch] = 0.0f;
        lowBand[ch] = 0.0f;
        highBand[ch] = 0.0f;
        cabLp1[ch] = 0.0f;
        cabLp2[ch] = 0.0f;
        cabLp3[ch] = 0.0f;
        cabLp4[ch] = 0.0f;
        cabResBp[ch] = 0.0f;
        cabResLp[ch] = 0.0f;
        delayFeedbackLp[ch] = 0.0f;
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
    const float chorusRate = read("CHORUS_RATE");
    const float delayAmt = read("DELAY");
    const float delayTimeMs = read("DELAY_TIME");
    const float reverbAmt = read("REVERB");
    const float wet = read("MIX");

    // Amp circuit & matching speaker cabinet parameters
    float stage1Scale = 2.0f;
    float stage2Scale = 0.0f;
    float asymPos = 1.0f;
    float asymNeg = 1.0f;
    float preTightHz = 80.0f;
    float cabCutoffHz = 4800.0f;
    float cabResFreqHz = 110.0f;
    float cabResGain = 0.35f;
    float modelBassBias = 1.0f;
    float modelMidBias = 1.0f;
    float modelTrebleBias = 1.0f;
    float outputTrim = 1.0f;
    float extraSpringReverb = 0.0f;

    switch (ampModel) {
        case 0: // Fender Blackface / Twin Clean + 1x12 Open Back Cab
            stage1Scale = 0.75f;
            stage2Scale = 0.0f;
            asymPos = 1.08f;
            asymNeg = 0.94f;
            preTightHz = 55.0f;
            cabCutoffHz = 6200.0f;
            cabResFreqHz = 98.0f;
            cabResGain = 0.25f;
            modelBassBias = 1.15f;
            modelMidBias = 0.68f;
            modelTrebleBias = 1.32f;
            outputTrim = 1.15f;
            extraSpringReverb = 0.24f;
            break;

        case 1: // Marshall JCM800 (2203/2204) + 4x12 Greenback Cab
            stage1Scale = 2.6f;
            stage2Scale = 1.45f;
            asymPos = 1.28f;
            asymNeg = 0.85f;
            preTightHz = 115.0f;
            cabCutoffHz = 4900.0f;
            cabResFreqHz = 115.0f;
            cabResGain = 0.42f;
            modelBassBias = 0.90f;
            modelMidBias = 1.42f;
            modelTrebleBias = 1.22f;
            outputTrim = 0.95f;
            break;

        case 2: // Soldano SLO-100 + 4x12 Eminence/V30 Cab
            stage1Scale = 3.8f;
            stage2Scale = 2.6f;
            asymPos = 1.22f;
            asymNeg = 0.90f;
            preTightHz = 100.0f;
            cabCutoffHz = 4600.0f;
            cabResFreqHz = 110.0f;
            cabResGain = 0.40f;
            modelBassBias = 1.05f;
            modelMidBias = 1.24f;
            modelTrebleBias = 1.18f;
            outputTrim = 0.88f;
            break;

        case 3: // Orange Rockerverb + 4x12 Thick British Cab
            stage1Scale = 3.2f;
            stage2Scale = 2.1f;
            asymPos = 1.35f;
            asymNeg = 0.82f;
            preTightHz = 78.0f;
            cabCutoffHz = 4100.0f;
            cabResFreqHz = 125.0f;
            cabResGain = 0.50f;
            modelBassBias = 1.28f;
            modelMidBias = 1.26f;
            modelTrebleBias = 0.88f;
            outputTrim = 0.92f;
            break;

        case 4: // Mesa Boogie Dual Rectifier + 4x12 Oversized V30 Cab
            stage1Scale = 4.2f;
            stage2Scale = 3.1f;
            asymPos = 1.15f;
            asymNeg = 0.92f;
            preTightHz = 130.0f; // Tight pre-gain bass cut eliminates Recto mud
            cabCutoffHz = 4750.0f;
            cabResFreqHz = 105.0f;
            cabResGain = 0.55f;
            modelBassBias = 1.35f;
            modelMidBias = 0.62f; // Classic Recto mid-scoop
            modelTrebleBias = 1.28f;
            outputTrim = 0.85f;
            break;

        default:
            break;
    }

    if (boostOn) {
        stage1Scale *= 1.45f;
        stage2Scale = juce::jmax(1.35f, stage2Scale * 1.35f);
        modelTrebleBias *= 1.14f;
    }

    const float sr = (float) currentSampleRate;
    const float gateThreshold = gate * 0.03f;

    const float g1 = 1.0f + drive * stage1Scale;
    const float g1Norm = std::tanh(g1);
    const float g2 = 1.0f + drive * stage2Scale;
    const float g2Norm = std::tanh(g2);

    const float bassMult = juce::Decibels::decibelsToGain((bass - 5.0f) * 2.2f) * modelBassBias;
    const float midMult = juce::Decibels::decibelsToGain((mid - 5.0f) * 1.8f) * modelMidBias;
    const float trebleMult = juce::Decibels::decibelsToGain((treble - 5.0f) * 2.2f) * modelTrebleBias;

    const float preHpAlpha = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * preTightHz) / sr);
    const float interHpAlpha = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 110.0f) / sr);
    const float lowSplit = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 240.0f) / sr);
    const float highSplit = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 2200.0f) / sr);

    // 4-pole speaker cabinet low-pass & resonance coefficients
    const float cabLpAlpha = juce::jlimit(0.01f, 0.85f, (2.0f * 3.14159265f * cabCutoffHz) / sr);
    const float cabF = juce::jlimit(0.005f, 0.4f, 2.0f * std::sin(3.14159265f * cabResFreqHz / sr));
    const float cabQ = 0.35f; // Warm speaker thump damping

    const int delayLen = (int) delayBuf.size();
    const int delaySamples = (int) ((delayTimeMs * 0.001f) * sr);
    const int delayOffset = juce::jlimit(1, juce::jmax(1, delayLen - 1), delaySamples);
    const float lfoInc = (2.0f * 3.14159265f * chorusRate) / sr;
    const float dlyDampAlpha = juce::jlimit(0.05f, 0.8f, (2.0f * 3.14159265f * 3200.0f) / sr);

    for (int n = 0; n < samples; ++n) {
        float peak = 0.0f;
        for (int ch = 0; ch < channels; ++ch)
            peak = juce::jmax(peak, std::abs(buffer.getSample(ch, n)));

        envelope = 0.995f * envelope + 0.005f * peak;
        const float gateGain = (gateThreshold > 0.0001f && envelope < gateThreshold) ? 0.03f : 1.0f;

        chorusPhase += lfoInc;
        if (chorusPhase > 6.2831853f)
            chorusPhase -= 6.2831853f;
        const int chorusOffset = (int) (sr * (0.014f + 0.006f * std::sin(chorusPhase)));

        for (int ch = 0; ch < channels; ++ch) {
            const float dry = buffer.getSample(ch, n);
            float x = dry * gateGain;

            // 1. Pre-gain tight filter (removes sub-bass flub before distortion)
            preHpState[ch] += preHpAlpha * (x - preHpState[ch]);
            x = x - preHpState[ch];

Use code with caution.
// 2. First tube preamp stage (asymmetric triode clipping)
const float shaped1 = (x >= 0.0f) ? (x * asymPos) : (x * asymNeg);
x = (g1Norm > 0.0001f) ? (std::tanh(shaped1 * g1) / g1Norm) : shaped1;
// 3. Second cascading preamp stage (for JCM800, Soldano, Orange, Mesa, or Boost)
if (stage2Scale > 0.01f) {
interStageHp[ch] += interHpAlpha * (x - interStageHp[ch]);
x = x - interStageHp[ch];
x = (g2Norm > 0.0001f) ? (std::tanh(x * g2) / g2Norm) : x;
}
// 4. DC blocker (prevents asymmetric clipping offset)
const float dcOut = x - dcBlockPrevIn[ch] + 0.995f * dcBlockPrevOut[ch];
dcBlockPrevIn[ch] = x;
dcBlockPrevOut[ch] = dcOut;
x = dcOut;
// 5. 3-Band Tone Stack
lowBand[ch] += lowSplit * (x - lowBand[ch]);
highBand[ch] += highSplit * (x - highBand[ch]);
const float lows = lowBand[ch];
const float highs = x - highBand[ch];
const float mids = x - lows - highs;
x = lows * bassMult + mids * midMult + highs * trebleMult;
// 6. Speaker Cabinet Resonance (Thump) + 4-Pole (24 dB/oct) Fizz Filter
const float cabHp = x - cabResLp[ch] - cabQ * cabResBp[ch];
cabResBp[ch] += cabF * cabHp;
cabResLp[ch] += cabF * cabResBp[ch];
x += cabResBp[ch] * cabResGain;
cabLp1[ch] += cabLpAlpha * (x - cabLp1[ch]);
cabLp2[ch] += cabLpAlpha * (cabLp1[ch] - cabLp2[ch]);
cabLp3[ch] += cabLpAlpha * (cabLp2[ch] - cabLp3[ch]);
cabLp4[ch] += cabLpAlpha * (cabLp3[ch] - cabLp4[ch]);
x = cabLp4[ch];
// 7. Tempo-controlled Chorus & Analog-damped Delay
if (delayLen > 0) {
int cRead = delayWritePos - juce::jlimit(1, delayLen - 1, chorusOffset);
if (cRead < 0) cRead += delayLen;
const float chorusTap = delayBuf[ch][(size_t) cRead];
x = x * (1.0f - chorusAmt * 0.35f) + chorusTap * (chorusAmt * 0.55f);
int dRead = delayWritePos - delayOffset;
if (dRead < 0) dRead += delayLen;
const float rawEcho = delayBuf[ch][(size_t) dRead];
delayFeedbackLp[ch] += dlyDampAlpha * (rawEcho - delayFeedbackLp[ch]);
delayBuf[ch][(size_t) delayWritePos] = x + delayFeedbackLp[ch] * 0.38f;
x += delayFeedbackLp[ch] * delayAmt * 0.55f;
}
x = juce::jlimit(-1.0f, 1.0f, x * outputTrim) * level;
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
rp.roomSize = ampModel == 0 ? (0.34f + totalReverb * 0.36f) : (0.4f + totalReverb * 0.5f);
rp.damping = ampModel == 0 ? 0.22f : 0.45f;
rp.wetLevel = totalReverb * 0.5f * wet;
rp.dryLevel = 1.0f - totalReverb * 0.2f * wet;
rp.width = 1.0f;
rp.freezeMode = 0.0f;
reverb.setParameters(rp);
if (channels == 2)
reverb.processStereo(buffer.getWritePointer(0), buffer.getWritePointer(1), samples);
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

#### 3. Replace `Source/PluginEditor.h`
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

    std::array<juce::Slider, 12> knobs;
    std::array<juce::Label, 12> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 12> attachments;

    const std::array<const char*, 5> ampShortNames { "FENDER", "JCM800", "SOLDANO", "ORANGE", "MESA" };
    const std::array<const char*, 12> ids {
        "GAIN", "BASS", "MID", "TREBLE", "LEVEL",
        "GATE", "CHORUS", "CHORUS_RATE", "DELAY", "DELAY_TIME", "REVERB", "MIX"
    };
    const std::array<const char*, 12> names {
        "DRIVE", "BASS", "MIDS", "TREBLE", "MASTER",
        "GATE", "CHORUS", "CH. RATE", "DELAY", "DLY MS", "REVERB", "WET"
    };

    void drawRackScrew(juce::Graphics& g, float cx, float cy) const;
    void drawAmpHeadFaceplate(juce::Graphics& g, juce::Rectangle<float> bounds, const AmpTheme& theme) const;
    void drawFxRackModule(juce::Graphics& g, juce::Rectangle<float> bounds, const AmpTheme& theme) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ForgeRigAudioProcessorEditor)
};
