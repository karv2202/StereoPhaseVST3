#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class StereoPhaseAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                               private juce::Timer
{
public:
    explicit StereoPhaseAudioProcessorEditor (StereoPhaseAudioProcessor&);
    ~StereoPhaseAudioProcessorEditor() override = default;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    class Meter : public juce::Component
    {
    public:
        Meter (juce::String, bool stereoPair = false);
        void setLevels (float a, float b = 0.0f);
        void paint (juce::Graphics&) override;
    private:
        juce::String caption;
        bool pair;
        float levelA = -60.0f, levelB = -60.0f;
    };

    void timerCallback() override;
    void configureKnob (juce::Slider&, juce::Label&, const juce::String&, const juce::String&);
    void configureButton (juce::TextButton&);
    void updateLinkedDelay (bool fromMid);
    void drawKnobValue (juce::Graphics&, juce::Slider&, juce::Rectangle<int>, const juce::String&);

    StereoPhaseAudioProcessor& processor;
    juce::Slider midGain, monoDelay, phase, sideGain, sideDelay, mix, outputGain, meterSpeed;
    juce::Label midGainName, monoDelayName, phaseName, sideGainName, sideDelayName, mixName, outputName;
    juce::TextButton linkButton;
    Meter midMeter { "MID" }, sideMeter { "SIDE" }, stereoMeter { "STEREO", true };

    std::unique_ptr<SliderAttachment> midGainAttachment, monoDelayAttachment, phaseAttachment,
        sideGainAttachment, sideDelayAttachment, mixAttachment, outputAttachment;
    std::unique_ptr<ButtonAttachment> linkAttachment;
    bool syncing = false;
    float smoothMid = 0.0f, smoothSide = 0.0f, smoothL = 0.0f, smoothR = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StereoPhaseAudioProcessorEditor)
};
