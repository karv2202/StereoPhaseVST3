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

    class LevelMeter : public juce::Component
    {
    public:
        LevelMeter (juce::String name, juce::Colour colour);
        void setLevel (float linearLevel);
        void paint (juce::Graphics&) override;
    private:
        juce::String title;
        juce::Colour meterColour;
        float levelDb = -60.0f;
    };

    void timerCallback() override;
    void setupKnob (juce::Slider&, juce::Label&, const juce::String&);
    void setupToggle (juce::ToggleButton&, const juce::String&);
    void syncLinkedDelays (bool sourceIsMid);

    StereoPhaseAudioProcessor& processor;

    juce::Slider inputGain, monoDelay, sideDelay, phaseLDelay, phaseRDelay;
    juce::Slider midGain, sideGain, outputGain;
    juce::Label inputLabel, monoDelayLabel, sideDelayLabel, phaseLLabel, phaseRLabel;
    juce::Label midGainLabel, sideGainLabel, outputLabel;
    juce::ToggleButton linkButton, invertLButton, invertRButton;

    LevelMeter midMeter { "MID", juce::Colour (0xff35c96b) };
    LevelMeter sideMeter { "SIDE", juce::Colour (0xff249de5) };
    LevelMeter leftMeter { "L", juce::Colour (0xffffc928) };
    LevelMeter rightMeter { "R", juce::Colour (0xffffc928) };

    std::unique_ptr<SliderAttachment> inputAttachment, monoDelayAttachment, sideDelayAttachment;
    std::unique_ptr<SliderAttachment> phaseLAttachment, phaseRAttachment, midGainAttachment;
    std::unique_ptr<SliderAttachment> sideGainAttachment, outputAttachment;
    std::unique_ptr<ButtonAttachment> linkAttachment, invertLAttachment, invertRAttachment;

    bool syncingLink = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StereoPhaseAudioProcessorEditor)
};
