#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr float maxDelayMs = 50.0f;
    constexpr float meterDecay = 0.82f;

    float dbToGain (float db) noexcept
    {
        return juce::Decibels::decibelsToGain (db, -100.0f);
    }

    void updatePeak (std::atomic<float>& meter, float peak) noexcept
    {
        const float oldValue = meter.load (std::memory_order_relaxed) * meterDecay;
        meter.store (juce::jmax (oldValue, peak), std::memory_order_relaxed);
    }
}

StereoPhaseAudioProcessor::StereoPhaseAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Mono Input", juce::AudioChannelSet::mono(), true)
        .withOutput ("Stereo Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout StereoPhaseAudioProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto gain = [] (const String& id, const String& name, float min, float max)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
            NormalisableRange<float> (min, max, 0.01f), 0.0f, "dB");
    };
    auto delay = [] (const String& id, const String& name)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
            NormalisableRange<float> (0.0f, maxDelayMs, 0.01f), 0.0f, "ms");
    };

    p.push_back (gain ("inputGain", "Input", -24.0f, 24.0f));
    p.push_back (delay ("midDelay", "Mono Delay"));
    p.push_back (delay ("phaseLDelay", "Phase L Delay"));
    p.push_back (delay ("phaseRDelay", "Phase R Delay"));
    p.push_back (delay ("sideDelay", "Side Delay"));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "phase", 1 }, "Phase", NormalisableRange<float> (0.0f, 180.0f, 0.1f), 0.0f, "°"));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%"));
    p.push_back (gain ("midGain", "Mid Gain", -60.0f, 12.0f));
    p.push_back (gain ("sideGain", "Side Gain", -60.0f, 12.0f));
    p.push_back (gain ("outputGain", "Output", -24.0f, 24.0f));

    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "link", 1 }, "Link Delays", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "phaseLInvert", 1 }, "Invert L", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "phaseRInvert", 1 }, "Invert R", false));

    return { p.begin(), p.end() };
}

void StereoPhaseAudioProcessor::FractionalDelay::prepare (int maximumSamples)
{
    data.assign (static_cast<size_t> (juce::jmax (maximumSamples + 4, 8)), 0.0f);
    writePosition = 0;
}

void StereoPhaseAudioProcessor::FractionalDelay::reset()
{
    std::fill (data.begin(), data.end(), 0.0f);
    writePosition = 0;
}

float StereoPhaseAudioProcessor::FractionalDelay::process (float input, float delayInSamples) noexcept
{
    if (data.empty())
        return input;

    data[static_cast<size_t> (writePosition)] = input;

    const float maxDelay = static_cast<float> (data.size() - 3);
    const float delay = juce::jlimit (0.0f, maxDelay, delayInSamples);

    float readPosition = static_cast<float> (writePosition) - delay;
    const float size = static_cast<float> (data.size());
    while (readPosition < 0.0f)
        readPosition += size;

    const int indexA = static_cast<int> (std::floor (readPosition)) % static_cast<int> (data.size());
    const int indexB = (indexA + 1) % static_cast<int> (data.size());
    const float fraction = readPosition - std::floor (readPosition);

    const float a = data[static_cast<size_t> (indexA)];
    const float b = data[static_cast<size_t> (indexB)];
    const float result = a + fraction * (b - a);

    writePosition = (writePosition + 1) % static_cast<int> (data.size());
    return result;
}

void StereoPhaseAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    const int maxSamples = static_cast<int> (std::ceil (sampleRate * maxDelayMs / 1000.0)) + 8;

    midDelayLine.prepare (maxSamples);
    phaseLeftDelayLine.prepare (maxSamples);
    phaseRightDelayLine.prepare (maxSamples);
    sideDelayLine.prepare (maxSamples);

    const double rampSeconds = 0.02;
    inputGainSmoothed.reset (sampleRate, rampSeconds);
    midGainSmoothed.reset (sampleRate, rampSeconds);
    sideGainSmoothed.reset (sampleRate, rampSeconds);
    outputGainSmoothed.reset (sampleRate, rampSeconds);
    midDelaySmoothed.reset (sampleRate, rampSeconds);
    phaseLeftSmoothed.reset (sampleRate, rampSeconds);
    phaseRightSmoothed.reset (sampleRate, rampSeconds);
    sideDelaySmoothed.reset (sampleRate, rampSeconds);

    inputGainSmoothed.setCurrentAndTargetValue (dbToGain (*parameters.getRawParameterValue ("inputGain")));
    midGainSmoothed.setCurrentAndTargetValue (dbToGain (*parameters.getRawParameterValue ("midGain")));
    sideGainSmoothed.setCurrentAndTargetValue (dbToGain (*parameters.getRawParameterValue ("sideGain")));
    outputGainSmoothed.setCurrentAndTargetValue (dbToGain (*parameters.getRawParameterValue ("outputGain")));

    midDelaySmoothed.setCurrentAndTargetValue (0.0f);
    phaseLeftSmoothed.setCurrentAndTargetValue (0.0f);
    phaseRightSmoothed.setCurrentAndTargetValue (0.0f);
    sideDelaySmoothed.setCurrentAndTargetValue (0.0f);

    midMeter.store (0.0f);
    sideMeter.store (0.0f);
    leftMeter.store (0.0f);
    rightMeter.store (0.0f);
}

void StereoPhaseAudioProcessor::releaseResources()
{
    midDelayLine.reset();
    phaseLeftDelayLine.reset();
    phaseRightDelayLine.reset();
    sideDelayLine.reset();
}

bool StereoPhaseAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void StereoPhaseAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2 || buffer.getNumSamples() == 0)
        return;

    const float inputDb  = parameters.getRawParameterValue ("inputGain")->load();
    const float midDb    = parameters.getRawParameterValue ("midGain")->load();
    const float sideDb   = parameters.getRawParameterValue ("sideGain")->load();
    const float outputDb = parameters.getRawParameterValue ("outputGain")->load();

    const bool link = parameters.getRawParameterValue ("link")->load() >= 0.5f;
    const float midDelayMsValue = parameters.getRawParameterValue ("midDelay")->load();
    const float sideDelayMsValue = parameters.getRawParameterValue ("sideDelay")->load();
    const float phaseLDelayMs = parameters.getRawParameterValue ("phaseLDelay")->load();
    const float phaseRDelayMs = parameters.getRawParameterValue ("phaseRDelay")->load();
    const float phaseDegrees = parameters.getRawParameterValue ("phase")->load();
    const float mixAmount = parameters.getRawParameterValue ("mix")->load() * 0.01f;

    const bool invertL = parameters.getRawParameterValue ("phaseLInvert")->load() >= 0.5f;
    const bool invertR = parameters.getRawParameterValue ("phaseRInvert")->load() >= 0.5f;

    inputGainSmoothed.setTargetValue (dbToGain (inputDb));
    midGainSmoothed.setTargetValue (dbToGain (midDb));
    sideGainSmoothed.setTargetValue (dbToGain (sideDb));
    outputGainSmoothed.setTargetValue (dbToGain (outputDb));

    const float effectiveMidDelay = link ? midDelayMsValue : midDelayMsValue;
    const float effectiveSideDelay = link ? midDelayMsValue : sideDelayMsValue;

    midDelaySmoothed.setTargetValue (effectiveMidDelay * static_cast<float> (currentSampleRate / 1000.0));
    // Single visible Phase control: maps 0..180 degrees to a relative inter-channel
    // delay referenced to 1 kHz (0..0.5 ms). This is a practical broadband
    // time-offset control, not a frequency-independent phase rotator.
    const float phaseDelayMs = phaseDegrees / 360.0f;
    phaseLeftSmoothed.setTargetValue (0.0f);
    phaseRightSmoothed.setTargetValue (phaseDelayMs * static_cast<float> (currentSampleRate / 1000.0));
    sideDelaySmoothed.setTargetValue (effectiveSideDelay * static_cast<float> (currentSampleRate / 1000.0));

    const float* input = buffer.getReadPointer (0);
    float* outputL = buffer.getWritePointer (0);
    float* outputR = buffer.getWritePointer (1);

    float peakMid = 0.0f, peakSide = 0.0f, peakL = 0.0f, peakR = 0.0f;

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const float source = input[i] * inputGainSmoothed.getNextValue();

        // Dry/Mid branch: original mono signal, with only its own intentional delay and gain.
        const float mid = midDelayLine.process (source, midDelaySmoothed.getNextValue())
                        * midGainSmoothed.getNextValue();

        // Parallel branch: duplicate mono first, independently delay/invert L and R,
        // then extract Side. Mid is discarded only after the M/S conversion.
        const float phaseL = phaseLeftDelayLine.process (source, phaseLeftSmoothed.getNextValue())
                           * (invertL ? -1.0f : 1.0f);
        const float phaseR = phaseRightDelayLine.process (source, phaseRightSmoothed.getNextValue())
                           * (invertR ? -1.0f : 1.0f);

        const float sideOnly = 0.5f * (phaseL - phaseR);
        const float side = sideDelayLine.process (sideOnly, sideDelaySmoothed.getNextValue())
                         * sideGainSmoothed.getNextValue() * mixAmount;

        // Standard M/S decode: L = M + S, R = M - S.
        const float finalGain = outputGainSmoothed.getNextValue();
        const float left = (mid + side) * finalGain;
        const float right = (mid - side) * finalGain;

        outputL[i] = left;
        outputR[i] = right;

        peakMid = juce::jmax (peakMid, std::abs (mid));
        peakSide = juce::jmax (peakSide, std::abs (side));
        peakL = juce::jmax (peakL, std::abs (left));
        peakR = juce::jmax (peakR, std::abs (right));
    }

    updatePeak (midMeter, peakMid);
    updatePeak (sideMeter, peakSide);
    updatePeak (leftMeter, peakL);
    updatePeak (rightMeter, peakR);
}

juce::AudioProcessorEditor* StereoPhaseAudioProcessor::createEditor()
{
    return new StereoPhaseAudioProcessorEditor (*this);
}

void StereoPhaseAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void StereoPhaseAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (parameters.state.getType()))
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StereoPhaseAudioProcessor();
}
