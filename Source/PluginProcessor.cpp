#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

const juce::StringArray& ForgeRigAudioProcessor::getSyncDivisions() {
    static const juce::StringArray divs {
        "2/1", "1/1", "1/2D", "1/1T", "1/2", "1/4D", "1/2T", "1/4",
        "1/8D", "1/4T", "1/8", "1/16D", "1/8T", "1/16", "1/32D", "1/16T",
        "1/32", "1/32T", "1/64"
    };
    return divs;
}

float ForgeRigAudioProcessor::getDivisionMultiplier(int index) {
    // Multiplier relative to 1 quarter note (1.0f = 1/4 note)
    static constexpr std::array<float, 19> mults {
        8.0f,                  // 2/1
        4.0f,                  // 1/1
        3.0f,                  // 1/2D (dotted half)
        4.0f * (2.0f / 3.0f),  // 1/1T (whole triplet)
        2.0f,                  // 1/2
        1.5f,                  // 1/4D (dotted quarter)
        2.0f * (2.0f / 3.0f),  // 1/2T (half triplet)
        1.0f,                  // 1/4
        0.75f,                 // 1/8D (dotted eighth)
        1.0f * (2.0f / 3.0f),  // 1/4T (quarter triplet)
        0.5f,                  // 1/8
        0.375f,                // 1/16D (dotted sixteenth)
        0.5f * (2.0f / 3.0f),  // 1/8T (eighth triplet)
        0.25f,                 // 1/16
        0.1875f,               // 1/32D (dotted 32nd)
        0.25f * (2.0f / 3.0f), // 1/16T (16th triplet)
        0.125f,                // 1/32
        0.125f * (2.0f / 3.0f),// 1/32T (32nd triplet)
        0.0625f                // 1/64
    };
    const int clamped = juce::jlimit(0, static_cast<int>(mults.size()) - 1, index);
    return mults.at(static_cast<size_t>(clamped));
}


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

    p.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "FX_SYNC", 1 }, "Tempo Sync", false));
   
    p.add(std::make_unique<juce::AudioParameterBool>(
    juce::ParameterID { "DLY_PINGPONG", 1 }, "Ping Pong", false));


    auto add = [&p](const char* id, const char* name, float min, float max, float def, float skew = 1.0f) {
        juce::NormalisableRange<float> range(min, max);
        range.skew = skew;
        p.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { id, 1 }, name, range, def));
    };

    add("GAIN", "Drive", 0.0f, 10.0f, 5.5f);
    add("BASS", "Bass", 0.0f, 10.0f, 5.0f);
    add("MID", "Mid", 0.0f, 10.0f, 5.0f);
    add("TREBLE", "Treble", 0.0f, 10.0f, 5.5f);
    add("LEVEL", "Level", 0.0f, 1.0f, 0.78f);

    add("GATE", "Gate", 0.0f, 1.0f, 0.05f);
    add("CHORUS", "Chorus", 0.0f, 1.0f, 0.0f);
    add("DLY_LOCUT", "Delay Low Cut", 20.0f, 1000.0f, 80.0f, 0.4f);
    add("DLY_HICUT", "Delay High Cut", 1000.0f, 18000.0f, 6500.0f, 0.4f);
    add("DLY_MOD", "Delay Mod", 0.0f, 100.0f, 15.0f);
    add("DLY_OFFSET", "Delay Offset", -50.0f, 50.0f, 0.0f);
    add("CHORUS_RATE", "Chorus Rate", 0.1f, 5.0f, 0.75f, 0.6f);
    add("DELAY", "Delay", 0.0f, 1.0f, 0.0f);
    add("DELAY_TIME", "Delay Time", 50.0f, 1500.0f, 360.0f, 0.6f);
    add("DELAY_FDBK", "Delay Feedback", 0.0f, 0.85f, 0.38f);
    add("REVERB", "Reverb", 0.0f, 1.0f, 0.15f);
    add("REVERB_LEN", "Reverb Length", 0.1f, 0.98f, 0.55f);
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

float ForgeRigAudioProcessor::readInterpolated(const std::vector<float>& buf, int writePos, float delaySamples) {
    const int len = (int) buf.size();
    if (len <= 1)
        return 0.0f;

    const float clamped = juce::jlimit(1.0f, (float) (len - 2), delaySamples);
    const int dInt = (int) clamped;
    const float frac = clamped - (float) dInt;

    int idx1 = writePos - dInt;
    if (idx1 < 0) idx1 += len;
    int idx2 = idx1 - 1;
    if (idx2 < 0) idx2 += len;

    return buf[(size_t) idx1] * (1.0f - frac) + buf[(size_t) idx2] * frac;
}

bool ForgeRigAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void ForgeRigAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const size_t maxDelaySamples = (size_t) (currentSampleRate * 4.5);
    const size_t maxChorusSamples = (size_t) (currentSampleRate * 0.1);

    for (size_t ch = 0; ch < 2; ++ch) {
        delayBuf[ch].assign(maxDelaySamples, 0.0f);
        chorusBuf[ch].assign(maxChorusSamples, 0.0f);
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
        delayFeedbackHp[ch] = 0.0f;
        delayModPhase = 0.0f;

    }

    delayWritePos = 0;
    chorusWritePos = 0;
    chorusPhase = 0.0f;
    envelope = 0.0f;
    gateGainSmoothed = 1.0f;

    oversampling.initProcessing((size_t) juce::jmax(1, samplesPerBlock));
    oversampling.reset();

    smoothedDelaySamples.reset(currentSampleRate, 0.05);
    smoothedDelaySamples.setCurrentAndTargetValue((read("DELAY_TIME") * 0.001f) * (float) currentSampleRate);

    smoothedLevel.reset(currentSampleRate, 0.02);
    smoothedLevel.setCurrentAndTargetValue(read("LEVEL"));

    smoothedWet.reset(currentSampleRate, 0.02);
    smoothedWet.setCurrentAndTargetValue(read("MIX"));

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

    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            if (auto bpm = pos->getBpm()) {
                if (*bpm > 10.0 && *bpm < 400.0)
                    lastHostBpm = *bpm;
            }
        }
    }

    juce::AudioBuffer<float> dryBuffer;
    dryBuffer.makeCopyOf(buffer, true);

    const int ampModel = (int) std::round(read("AMP_MODEL"));
    const bool boostOn = read("BOOST") > 0.5f;
    const bool syncOn = read("FX_SYNC") > 0.5f;
    const float drive = read("GAIN");
    const float bass = read("BASS");
    const float mid = read("MID");
    const float treble = read("TREBLE");

    smoothedLevel.setTargetValue(read("LEVEL"));
    smoothedWet.setTargetValue(read("MIX"));

    const float gate = read("GATE");
    const float chorusAmt = read("CHORUS");
    const float chorusRaw = read("CHORUS_RATE");
    const float delayAmt = read("DELAY");
    const float delayRaw = read("DELAY_TIME");
    const float delayFdbk = read("DELAY_FDBK");
    const float delayLoCut  = read("DLY_LOCUT");
    const float delayHiCut  = read("DLY_HICUT");
    const float delayMod    = read("DLY_MOD") * 0.01f;
    const float delayOffset = read("DLY_OFFSET") * 0.01f;
    const bool  delayPingPong = read("DLY_PINGPONG") > 0.5f;

    const float reverbAmt = read("REVERB");
    const float reverbLen = read("REVERB_LEN");

    // Calculate Chorus Hz and Delay ms (either Free or DAW Tempo-Synced)
    float effectiveChorusHz = chorusRaw;
    float effectiveDelayMs = delayRaw;

    if (syncOn) {
        const float quarterSec = 60.0f / (float) lastHostBpm;
        const int numDivs = getSyncDivisions().size();

        const float chorusNorm = parameters.getParameter("CHORUS_RATE")->convertTo0to1(chorusRaw);
        const int chorusDivIdx = juce::jlimit(0, numDivs - 1, (int) std::round(chorusNorm * (float) (numDivs - 1)));
        const float chorusPeriodSec = quarterSec * getDivisionMultiplier(chorusDivIdx);
        effectiveChorusHz = juce::jlimit(0.05f, 12.0f, 1.0f / juce::jmax(0.05f, chorusPeriodSec));

        const float delayNorm = parameters.getParameter("DELAY_TIME")->convertTo0to1(delayRaw);
        const int delayDivIdx = juce::jlimit(0, numDivs - 1, (int) std::round(delayNorm * (float) (numDivs - 1)));
        const float delaySec = quarterSec * getDivisionMultiplier(delayDivIdx);
        effectiveDelayMs = juce::jlimit(20.0f, 4000.0f, delaySec * 1000.0f);
    }

    float stage1Scale = 1.8f;
    float stage2Scale = 0.0f;
    float asymPos = 1.0f;
    float asymNeg = 1.0f;
    float preTightHz = 80.0f;
    float cabCutoffHz = 4800.0f;
    float cabResFreqHz = 110.0f;
    float cabResGain = 0.25f;
    float modelBassBias = 1.0f;
    float modelMidBias = 1.0f;
    float modelTrebleBias = 1.0f;
    float outputTrim = 1.0f;
    float extraSpringReverb = 0.0f;

    switch (ampModel) {
        case 0: // Fender Clean
            stage1Scale = 0.65f;
            stage2Scale = 0.0f;
            asymPos = 1.06f;
            asymNeg = 0.95f;
            preTightHz = 55.0f;
            cabCutoffHz = 5800.0f;
            cabResFreqHz = 98.0f;
            cabResGain = 0.18f;
            modelBassBias = 1.12f;
            modelMidBias = 0.72f;
            modelTrebleBias = 1.25f;
            outputTrim = 1.05f;
            extraSpringReverb = 0.18f;
            break;

        case 1: // Marshall JCM800
            stage1Scale = 2.1f;
            stage2Scale = 1.25f;
            asymPos = 1.24f;
            asymNeg = 0.86f;
            preTightHz = 115.0f;
            cabCutoffHz = 4700.0f;
            cabResFreqHz = 115.0f;
            cabResGain = 0.30f;
            modelBassBias = 0.92f;
            modelMidBias = 1.35f;
            modelTrebleBias = 1.18f;
            outputTrim = 0.85f;
            break;

        case 2: // Soldano SLO-100
            stage1Scale = 2.9f;
            stage2Scale = 2.0f;
            asymPos = 1.20f;
            asymNeg = 0.90f;
            preTightHz = 100.0f;
            cabCutoffHz = 4500.0f;
            cabResFreqHz = 110.0f;

cabResGain = 0.28f;
modelBassBias = 1.04f;
modelMidBias = 1.20f;
modelTrebleBias = 1.14f;
outputTrim = 0.78f;
break;
case 3: // Orange Rockerverb
stage1Scale = 2.5f;
stage2Scale = 1.65f;
asymPos = 1.30f;
asymNeg = 0.84f;
preTightHz = 78.0f;
cabCutoffHz = 4000.0f;
cabResFreqHz = 125.0f;
cabResGain = 0.35f;
modelBassBias = 1.22f;
modelMidBias = 1.22f;
modelTrebleBias = 0.90f;
outputTrim = 0.82f;
break;
case 4: // Mesa Dual Rectifier
stage1Scale = 3.2f;
stage2Scale = 2.3f;
asymPos = 1.14f;
asymNeg = 0.92f;
preTightHz = 130.0f;
cabCutoffHz = 4600.0f;
cabResFreqHz = 105.0f;
cabResGain = 0.38f;
modelBassBias = 1.26f;
modelMidBias = 0.68f;
modelTrebleBias = 1.22f;
outputTrim = 0.75f;
break;
default:
break;
}
if (boostOn) {
stage1Scale *= 1.35f;
stage2Scale = juce::jmax(1.20f, stage2Scale * 1.25f);
modelTrebleBias *= 1.10f;
}
const float sr = (float) currentSampleRate;
const float gateThreshold = gate * 0.025f;
const float preHpAlpha = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * preTightHz) / sr);
for (int n = 0; n < samples; ++n) {
float peak = 0.0f;
for (int ch = 0; ch < channels; ++ch)
peak = juce::jmax(peak, std::abs(buffer.getSample(ch, n)));
envelope = 0.994f * envelope + 0.006f * peak;
const float targetGate = (gateThreshold > 0.0001f && envelope < gateThreshold) ? 0.0f : 1.0f;
gateGainSmoothed += 0.004f * (targetGate - gateGainSmoothed);
for (int ch = 0; ch < channels; ++ch) {
const size_t c = (size_t) ch;
float x = buffer.getSample(ch, n) * gateGainSmoothed;
preHpState[c] += preHpAlpha * (x - preHpState[c]);
x -= preHpState[c];
buffer.setSample(ch, n, x);
}
}
const float osSr = sr * (float) oversampling.getOversamplingFactor();
const float interHpAlpha = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 110.0f) / osSr);
const float g1 = 1.0f + drive * stage1Scale;
const float g1Norm = std::tanh(g1);
const float g2 = 1.0f + drive * stage2Scale;
const float g2Norm = std::tanh(g2);
juce::dsp::AudioBlock<float> block(buffer);
auto osBlock = oversampling.processSamplesUp(block);
const int osSamples = (int) osBlock.getNumSamples();
const int osChannels = juce::jmin(2, (int) osBlock.getNumChannels());
for (int ch = 0; ch < osChannels; ++ch) {
const size_t c = (size_t) ch;
float* data = osBlock.getChannelPointer((size_t) ch);
for (int n = 0; n < osSamples; ++n) {
float x = data[n];
const float shaped1 = (x >= 0.0f) ? (x * asymPos) : (x * asymNeg);
x = (g1Norm > 0.0001f) ? (std::tanh(shaped1 * g1) / g1Norm) : shaped1;
if (stage2Scale > 0.01f) {
interStageHp[c] += interHpAlpha * (x - interStageHp[c]);
x -= interStageHp[c];
x = (g2Norm > 0.0001f) ? (std::tanh(x * g2) / g2Norm) : x;
}
data[n] = x;
}
}
oversampling.processSamplesDown(block);
const float bassMult = juce::Decibels::decibelsToGain((bass - 5.0f) * 2.0f) * modelBassBias;
const float midMult = juce::Decibels::decibelsToGain((mid - 5.0f) * 1.6f) * modelMidBias;
const float trebleMult = juce::Decibels::decibelsToGain((treble - 5.0f) * 2.0f) * modelTrebleBias;
const float lowSplit = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 240.0f) / sr);
const float highSplit = juce::jlimit(0.001f, 0.5f, (2.0f * 3.14159265f * 2200.0f) / sr);
const float cabLpAlpha = juce::jlimit(0.01f, 0.85f, (2.0f * 3.14159265f * cabCutoffHz) / sr);
const float cabF = juce::jlimit(0.005f, 0.4f, 2.0f * std::sin(3.14159265f * cabResFreqHz / sr));
const float cabQ = 0.45f;
const int delayLen = (int) delayBuf.size();
const int chorusLen = (int) chorusBuf.size();
smoothedDelaySamples.setTargetValue((effectiveDelayMs * 0.001f) * sr);
const float lfoInc = (2.0f * 3.14159265f * effectiveChorusHz) / sr;
const int delayBufLen = (int) delayBuf[0].size();
const float dlyLoAlpha = juce::jlimit(0.001f, 0.9f, (2.0f * 3.14159265f * delayLoCut) / sr);
const float dlyHiAlpha = juce::jlimit(0.001f, 0.95f, (2.0f * 3.14159265f * delayHiCut) / sr);
const float dlyModInc  = (2.0f * 3.14159265f * 1.6f) / sr;

for (int n = 0; n < samples; ++n) {
const float curDelaySamples = smoothedDelaySamples.getNextValue();
const float curLevel = smoothedLevel.getNextValue();
const float curWet = smoothedWet.getNextValue();
chorusPhase += lfoInc;
if (chorusPhase > 6.2831853f)
chorusPhase -= 6.2831853f;
const float chorusDelayL = sr * (0.013f + 0.005f * std::sin(chorusPhase));
const float chorusDelayR = sr * (0.013f + 0.005f * std::cos(chorusPhase));
const float dlyLfo = std::sin(delayModPhase);
    delayModPhase += dlyModInc;
    if (delayModPhase >= 6.2831853f)
        delayModPhase -= 6.2831853f;

    const float modSamples = dlyLfo * (delayMod * 0.0035f * sr);
    const float maxSamp = (float) (delayBufLen - 3);
    const float targetSamplesL = juce::jlimit(1.0f, maxSamp, curDelaySamples + modSamples);
    const float targetSamplesR = juce::jlimit(1.0f, maxSamp, curDelaySamples * (1.0f + delayOffset) - modSamples);

    std::array<float, 2> dlyFilteredEcho { 0.0f, 0.0f };
    if (delayBufLen > 2) {
        for (size_t chIdx = 0; chIdx < 2; ++chIdx) {
            const float samp = (chIdx == 0) ? targetSamplesL : targetSamplesR;
            const float raw = readInterpolated(delayBuf.at(chIdx), delayWritePos, samp);
            delayFeedbackHp.at(chIdx) += dlyLoAlpha * (raw - delayFeedbackHp.at(chIdx));
            const float hpOut = raw - delayFeedbackHp.at(chIdx);
            delayFeedbackLp.at(chIdx) += dlyHiAlpha * (hpOut - delayFeedbackLp.at(chIdx));
            dlyFilteredEcho.at(chIdx) = delayFeedbackLp.at(chIdx);
        }
    }

for (int ch = 0; ch < channels; ++ch) {
const size_t c = (size_t) ch;
const float dry = dryBuffer.getSample(ch, n);
float x = buffer.getSample(ch, n);
const float dcOut = x - dcBlockPrevIn[c] + 0.995f * dcBlockPrevOut[c];
dcBlockPrevIn[c] = x;
dcBlockPrevOut[c] = dcOut;
x = dcOut;
lowBand[c] += lowSplit * (x - lowBand[c]);
highBand[c] += highSplit * (x - highBand[c]);
const float lows = lowBand[c];
const float highs = x - highBand[c];
const float mids = x - lows - highs;
x = lows * bassMult + mids * midMult + highs * trebleMult;
const float cabHp = x - cabResLp[c] - cabQ * cabResBp[c];
cabResBp[c] += cabF * cabHp;
cabResLp[c] += cabF * cabResBp[c];
x += cabResBp[c] * cabResGain;
cabLp1[c] += cabLpAlpha * (x - cabLp1[c]);
cabLp2[c] += cabLpAlpha * (cabLp1[c] - cabLp2[c]);
cabLp3[c] += cabLpAlpha * (cabLp2[c] - cabLp3[c]);
cabLp4[c] += cabLpAlpha * (cabLp3[c] - cabLp4[c]);
x = cabLp4[c];
if (chorusLen > 2) {
chorusBuf[c][(size_t) chorusWritePos] = x;
const float cDelay = (ch == 0) ? chorusDelayL : chorusDelayR;
const float chorusTap = readInterpolated(chorusBuf[c], chorusWritePos, cDelay);
x = x * (1.0f - chorusAmt * 0.30f) + chorusTap * (chorusAmt * 0.50f);
}
    if (delayBufLen > 2) {
        const float fbSignal = delayPingPong
            ? dlyFilteredEcho.at(1 - c) * delayFdbk
            : dlyFilteredEcho.at(c) * delayFdbk;

        const float writeIn = (delayPingPong && c == 1) ? 0.0f : x;
        delayBuf.at(c).at((size_t) delayWritePos) = writeIn + fbSignal;
        x += dlyFilteredEcho.at(c) * delayAmt * 0.60f;
    }

x = std::tanh(x * outputTrim) * curLevel;
float out = dry * (1.0f - curWet) + x * curWet;
if (! std::isfinite(out))
out = dry;
buffer.setSample(ch, n, out);
}
if (chorusLen > 0)
chorusWritePos = (chorusWritePos + 1) % chorusLen;
if (delayLen > 0)
delayWritePos = (delayWritePos + 1) % delayLen;
}
const float totalReverb = juce::jlimit(0.0f, 1.0f, reverbAmt + (reverbAmt > 0.01f ? extraSpringReverb : 0.0f));
if (totalReverb > 0.001f) {
juce::Reverb::Parameters rp;
rp.roomSize = juce::jlimit(0.1f, 0.98f, reverbLen);
rp.damping = ampModel == 0 ? 0.25f : 0.45f;
rp.wetLevel = totalReverb * 0.55f * read("MIX");
rp.dryLevel = 1.0f - totalReverb * 0.22f * read("MIX");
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
