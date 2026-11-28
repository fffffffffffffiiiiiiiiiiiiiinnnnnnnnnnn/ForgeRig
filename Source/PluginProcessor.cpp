#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

ForgeRigAudioProcessor::APVTS::ParameterLayout ForgeRigAudioProcessor::createParameterLayout() {
    APVTS::ParameterLayout p;
    auto add = [&p](const char* id, const char* name, float min, float max, float def) {
        p.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float>(min, max), def));
    };

    add("GAIN", "Drive", 0.0f, 10.0f, 4.0f);
    add("BASS", "Bass", 0.0f, 10.0f, 5.0f);
    add("MID", "Mid", 0.0f, 10.0f, 5.0f);
    add("TREBLE", "Treble", 0.0f, 10.0f, 5.5f);
    add("LEVEL", "Level", 0.0f, 1.0f, 0.75f);
    add("GATE", "Gate", 0.0f, 1.0f, 0.0f);
    add("CHORUS", "Chorus", 0.0f, 1.0f, 0.0f);
    add("DELAY", "Delay", 0.0f, 1.0f, 0.0f);
    add("REVERB", "Reverb", 0.0f, 1.0f, 0.0f);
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

void ForgeRigAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    const double safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const juce::uint32 safeBlock = (juce::uint32) juce::jmax(1, samplesPerBlock);
    const juce::uint32 numCh = (juce::uint32) juce::jmax(1, getTotalNumOutputChannels());

    juce::dsp::ProcessSpec spec { safeRate, safeBlock, numCh };
    lowCut.prepare(spec);
    highCut.prepare(spec);
    lowCut.state = juce::dsp::IIR::Coefficients<float>::makeHighPass(safeRate, 75.0f);
    highCut.state = juce::dsp::IIR::Coefficients<float>::makeLowPass(safeRate, 10500.0f);

    chorus.prepare(spec);
    chorus.setRate(0.25f);
    chorus.setDepth(0.22f);
    chorus.setCentreDelay(7.0f);
    chorus.setFeedback(0.08f);
    chorus.setMix(1.0f);
    chorus.reset();

    delay.prepare(spec);
    delay.setMaximumDelayInSamples((int) (safeRate * 1.5));
    delay.setDelay((float) (safeRate * 0.32));
    delay.reset();

    reverb.prepare(spec);
    reverb.reset();
    dryBuffer.setSize((int) numCh, (int) safeBlock * 4);
    envelope = 0.0f;
}

void ForgeRigAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int channels = getTotalNumOutputChannels();
    const int samples = buffer.getNumSamples();

    if (channels <= 0 || samples <= 0)
        return;

    if (numIn == 1 && channels == 2)
        buffer.copyFrom(1, 0, buffer, 0, 0, samples);
    else
        for (int ch = numIn; ch < channels; ++ch)
            buffer.clear(ch, 0, samples);

    dryBuffer.setSize(channels, samples, false, false, true);
    dryBuffer.makeCopyOf(buffer, true);

    const float drive = read("GAIN");
    const float bass = read("BASS"), mid = read("MID"), treble = read("TREBLE");
    const float level = read("LEVEL"), gate = read("GATE");
    const float chorusAmt = read("CHORUS"), delayAmt = read("DELAY");
    const float reverbAmt = read("REVERB"), wet = read("MIX");

    const float gateThreshold = gate * 0.035f;
    const float driveAmount = 1.0f + drive * 0.55f;
    const float tanhNorm = std::tanh(driveAmount);
    const float bassGain = juce::Decibels::decibelsToGain((bass - 5.0f) * 1.25f);
    const float midGain = juce::Decibels::decibelsToGain((mid - 5.0f) * 0.75f);
    const float trebleGain = juce::Decibels::decibelsToGain((treble - 5.0f) * 1.0f);

    for (int n = 0; n < samples; ++n) {
        float peak = 0.0f;
        for (int ch = 0; ch < channels; ++ch)
            peak = juce::jmax(peak, std::abs(buffer.getSample(ch, n)));

        envelope = 0.995f * envelope + 0.005f * peak;
        const float gateGain = (gateThreshold > 0.0001f && envelope < gateThreshold) ? 0.12f : 1.0f;

        for (int ch = 0; ch < channels; ++ch) {
            float x = buffer.getSample(ch, n) * gateGain;
            x *= 1.0f + drive * 1.25f;
            x = (tanhNorm > 0.0001f) ? (std::tanh(x * driveAmount) / tanhNorm) : x;
            x *= bassGain * midGain * trebleGain;
            buffer.setSample(ch, n, juce::jlimit(-1.0f, 1.0f, x) * level);
        }
    }

    auto block = juce::dsp::AudioBlock<float>(buffer);
    auto context = juce::dsp::ProcessContextReplacing<float>(block);
    lowCut.process(context);
    highCut.process(context);

    if (chorusAmt > 0.001f) {
        chorus.setMix(chorusAmt);
        chorus.process(context);
    }

    if (delayAmt > 0.001f) {
        for (int n = 0; n < samples; ++n) {
            for (int ch = 0; ch < channels; ++ch) {
                const float in = buffer.getSample(ch, n);
                const float echo = delay.popSample(ch);
                const float safeEcho = std::isfinite(echo) ? echo : 0.0f;
                delay.pushSample(ch, in + safeEcho * 0.28f);
                buffer.setSample(ch, n, in + safeEcho * delayAmt * 0.55f);
            }
        }
    }

    if (reverbAmt > 0.001f) {
        juce::dsp::Reverb::Parameters rp;
        rp.roomSize = 0.35f + reverbAmt * 0.55f;
        rp.damping = 0.45f;
        rp.wetLevel = reverbAmt * 0.55f;
        rp.dryLevel = 1.0f - reverbAmt * 0.25f;
        rp.width = 1.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters(rp);
        reverb.process(context);
    }

    for (int ch = 0; ch < channels; ++ch) {
        for (int n = 0; n < samples; ++n) {
            const float dry = dryBuffer.getSample(ch, n);
            const float processed = buffer.getSample(ch, n);
            float out = dry * (1.0f - wet) + processed * wet;
            if (! std::isfinite(out))
                out = dry;
            buffer.setSample(ch, n, juce::jlimit(-1.0f, 1.0f, out));
        }
    }
}

juce::AudioProcessorEditor* ForgeRigAudioProcessor::createEditor() {
    return new ForgeRigAudioProcessorEditor(*this);
}

void ForgeRigAudioProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, dest);
}

void ForgeRigAudioProcessor::setStateInformation(const void* data, int size) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (xml && xml->hasTagName(parameters.state.getType()))
        parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new ForgeRigAudioProcessor();
}
