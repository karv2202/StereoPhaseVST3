#pragma once
#include <JuceHeader.h>
#include <array>

class StereoPhaseAudioProcessor final : public juce::AudioProcessor
{
public:
    StereoPhaseAudioProcessor();
    ~StereoPhaseAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Stereo Phase"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.11; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState parameters;

    float getMidMeter() const noexcept   { return midMeter.load(); }
    float getSideMeter() const noexcept  { return sideMeter.load(); }
    float getLeftMeter() const noexcept  { return leftMeter.load(); }
    float getRightMeter() const noexcept { return rightMeter.load(); }

private:
    class FractionalDelay
    {
    public:
        void prepare (int maximumSamples);
        void reset();
        float process (float input, float delayInSamples) noexcept;

    private:
        std::vector<float> data;
        int writePosition = 0;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    double currentSampleRate = 44100.0;
    FractionalDelay midDelayLine, phaseLeftDelayLine, phaseRightDelayLine, sideDelayLine;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> inputGainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> midGainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> sideGainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> midDelaySmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> phaseLeftSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> phaseRightSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> sideDelaySmoothed;

    std::atomic<float> midMeter { 0.0f }, sideMeter { 0.0f }, leftMeter { 0.0f }, rightMeter { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StereoPhaseAudioProcessor)
};
