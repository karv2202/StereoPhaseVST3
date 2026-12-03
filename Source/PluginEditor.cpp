#include "PluginEditor.h"

namespace
{
    const juce::Colour background (0xff17191d);
    const juce::Colour panel (0xff202329);
    const juce::Colour textColour (0xffe4e7ec);
    const juce::Colour muted (0xff9ba3ad);
    const juce::Colour blue (0xff35a8f4);
}

StereoPhaseAudioProcessorEditor::LevelMeter::LevelMeter (juce::String name, juce::Colour colour)
    : title (std::move (name)), meterColour (colour)
{
}

void StereoPhaseAudioProcessorEditor::LevelMeter::setLevel (float linearLevel)
{
    levelDb = juce::Decibels::gainToDecibels (linearLevel, -60.0f);
    repaint();
}

void StereoPhaseAudioProcessorEditor::LevelMeter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    g.setColour (textColour);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawFittedText (title, area.removeFromTop (22), juce::Justification::centred, 1);

    auto bar = area.reduced (7, 5);
    g.setColour (juce::Colour (0xff090b0e));
    g.fillRoundedRectangle (bar.toFloat(), 4.0f);

    auto inner = bar.reduced (4, 4);
    constexpr int segments = 24;
    const float clamped = juce::jlimit (-30.0f, 0.0f, levelDb);
    const int lit = juce::jlimit (0, segments, static_cast<int> (std::round ((clamped + 30.0f) / 30.0f * segments)));

    const float gap = 2.0f;
    const float segmentHeight = (inner.getHeight() - gap * (segments - 1)) / static_cast<float> (segments);
    for (int i = 0; i < segments; ++i)
    {
        const int y = inner.getBottom() - static_cast<int> ((i + 1) * segmentHeight + i * gap);
        juce::Rectangle<float> r ((float) inner.getX(), (float) y, (float) inner.getWidth(), segmentHeight);
        g.setColour (i < lit ? meterColour : juce::Colour (0xff252a30));
        g.fillRoundedRectangle (r, 1.5f);
    }

    g.setColour (muted);
    g.setFont (juce::Font (10.0f));
    g.drawText (juce::String (clamped, 1) + " dB", area.removeFromBottom (17), juce::Justification::centred);
}

StereoPhaseAudioProcessorEditor::StereoPhaseAudioProcessorEditor (StereoPhaseAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setSize (1080, 570);
    setResizable (false, false);

    setupKnob (inputGain, inputLabel, "INPUT");
    setupKnob (monoDelay, monoDelayLabel, "MONO DELAY");
    setupKnob (sideDelay, sideDelayLabel, "SIDE DELAY");
    setupKnob (phaseLDelay, phaseLLabel, "PHASE L");
    setupKnob (phaseRDelay, phaseRLabel, "PHASE R");
    setupKnob (midGain, midGainLabel, "MID GAIN");
    setupKnob (sideGain, sideGainLabel, "SIDE GAIN");
    setupKnob (outputGain, outputLabel, "OUTPUT");

    auto& state = processor.parameters;
    inputAttachment = std::make_unique<SliderAttachment> (state, "inputGain", inputGain);
    monoDelayAttachment = std::make_unique<SliderAttachment> (state, "midDelay", monoDelay);
    sideDelayAttachment = std::make_unique<SliderAttachment> (state, "sideDelay", sideDelay);
    phaseLAttachment = std::make_unique<SliderAttachment> (state, "phaseLDelay", phaseLDelay);
    phaseRAttachment = std::make_unique<SliderAttachment> (state, "phaseRDelay", phaseRDelay);
    midGainAttachment = std::make_unique<SliderAttachment> (state, "midGain", midGain);
    sideGainAttachment = std::make_unique<SliderAttachment> (state, "sideGain", sideGain);
    outputAttachment = std::make_unique<SliderAttachment> (state, "outputGain", outputGain);

    setupToggle (linkButton, "LINK");
    setupToggle (invertLButton, "INV L");
    setupToggle (invertRButton, "INV R");

    linkAttachment = std::make_unique<ButtonAttachment> (state, "link", linkButton);
    invertLAttachment = std::make_unique<ButtonAttachment> (state, "phaseLInvert", invertLButton);
    invertRAttachment = std::make_unique<ButtonAttachment> (state, "phaseRInvert", invertRButton);

    monoDelay.onValueChange = [this] { if (! syncingLink) syncLinkedDelays (true); };
    sideDelay.onValueChange = [this] { if (! syncingLink) syncLinkedDelays (false); };
    linkButton.onStateChange = [this]
    {
        if (linkButton.getToggleState())
        {
            syncingLink = true;
            sideDelay.setValue (monoDelay.getValue(), juce::sendNotificationSync);
            syncingLink = false;
        }
    };

    addAndMakeVisible (midMeter);
    addAndMakeVisible (sideMeter);
    addAndMakeVisible (leftMeter);
    addAndMakeVisible (rightMeter);
    startTimerHz (30);
}

void StereoPhaseAudioProcessorEditor::setupKnob (juce::Slider& slider, juce::Label& label, const juce::String& name)
{
    addAndMakeVisible (slider);
    addAndMakeVisible (label);
    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, textColour);
    label.setFont (juce::Font (14.0f, juce::Font::bold));

    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 92, 24);
    slider.setColour (juce::Slider::rotarySliderFillColourId, blue);
    slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff414852));
    slider.setColour (juce::Slider::thumbColourId, textColour);
    slider.setColour (juce::Slider::textBoxTextColourId, textColour);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0d0f12));
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff303640));
}

void StereoPhaseAudioProcessorEditor::setupToggle (juce::ToggleButton& button, const juce::String& name)
{
    addAndMakeVisible (button);
    button.setButtonText (name);
    button.setColour (juce::ToggleButton::textColourId, textColour);
    button.setColour (juce::ToggleButton::tickColourId, blue);
    button.setColour (juce::ToggleButton::tickDisabledColourId, muted);
}

void StereoPhaseAudioProcessorEditor::syncLinkedDelays (bool sourceIsMid)
{
    if (! linkButton.getToggleState())
        return;

    syncingLink = true;
    if (sourceIsMid)
        sideDelay.setValue (monoDelay.getValue(), juce::sendNotificationSync);
    else
        monoDelay.setValue (sideDelay.getValue(), juce::sendNotificationSync);
    syncingLink = false;
}

void StereoPhaseAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    auto bounds = getLocalBounds().toFloat();

    g.setColour (panel);
    g.fillRoundedRectangle (bounds.reduced (7.0f), 12.0f);
    g.setColour (juce::Colour (0xff414852));
    g.drawRoundedRectangle (bounds.reduced (7.0f), 12.0f, 1.2f);

    g.setColour (textColour);
    g.setFont (juce::Font (27.0f, juce::Font::bold));
    g.drawText ("STEREO PHASE", 30, 16, 340, 42, juce::Justification::centredLeft);
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText ("STEREO  L / R", 1000, 112, 78, 22, juce::Justification::centred);

    g.setColour (juce::Colour (0xff424a54));
    g.drawLine (25.0f, 67.0f, 1055.0f, 67.0f, 1.0f);

    // Signal-flow lines: input branches into the untouched Mid path and parallel Side path.
    g.setColour (juce::Colour (0xffaeb8c5));
    g.drawLine (190.0f, 285.0f, 218.0f, 285.0f, 2.0f);
    g.drawLine (218.0f, 285.0f, 218.0f, 175.0f, 2.0f);
    g.drawLine (218.0f, 285.0f, 218.0f, 420.0f, 2.0f);
    g.drawLine (218.0f, 175.0f, 255.0f, 175.0f, 2.0f);
    g.drawLine (218.0f, 420.0f, 255.0f, 420.0f, 2.0f);
    g.drawLine (370.0f, 175.0f, 475.0f, 175.0f, 2.0f);
    g.drawLine (610.0f, 175.0f, 750.0f, 175.0f, 2.0f);
    g.drawLine (370.0f, 420.0f, 425.0f, 420.0f, 2.0f);
    g.drawLine (560.0f, 420.0f, 630.0f, 420.0f, 2.0f);
    g.drawLine (770.0f, 420.0f, 820.0f, 420.0f, 2.0f);
    g.drawLine (750.0f, 175.0f, 750.0f, 255.0f, 2.0f);
    g.drawLine (820.0f, 420.0f, 820.0f, 315.0f, 2.0f);
    g.drawLine (750.0f, 255.0f, 820.0f, 255.0f, 2.0f);
    g.drawLine (820.0f, 315.0f, 850.0f, 315.0f, 2.0f);
    g.drawLine (820.0f, 255.0f, 850.0f, 255.0f, 2.0f);

    g.setColour (muted);
    g.setFont (juce::Font (12.0f));
    g.drawText ("MONO  \u2192  STEREO", 390, 525, 300, 24, juce::Justification::centred);
    g.drawText ("-30", 870, 488, 35, 18, juce::Justification::centredRight);
    g.drawText ("-24", 870, 423, 35, 18, juce::Justification::centredRight);
    g.drawText ("-18", 870, 358, 35, 18, juce::Justification::centredRight);
    g.drawText ("-12", 870, 293, 35, 18, juce::Justification::centredRight);
    g.drawText ("-6", 870, 228, 35, 18, juce::Justification::centredRight);
    g.drawText ("0", 870, 163, 35, 18, juce::Justification::centredRight);
}

void StereoPhaseAudioProcessorEditor::resized()
{
    inputLabel.setBounds (65, 220, 130, 24);
    inputGain.setBounds (65, 245, 130, 125);

    monoDelayLabel.setBounds (260, 105, 145, 24);
    monoDelay.setBounds (265, 125, 135, 115);

    // LINK sits visually between the two delay controls (Mono Delay above, Side Delay below).
    linkButton.setBounds (430, 270, 82, 46);

    midGainLabel.setBounds (485, 105, 145, 24);
    midGain.setBounds (490, 125, 135, 115);

    phaseLLabel.setBounds (250, 365, 85, 22);
    phaseLDelay.setBounds (245, 385, 95, 100);
    invertLButton.setBounds (250, 480, 85, 24);

    phaseRLabel.setBounds (345, 365, 85, 22);
    phaseRDelay.setBounds (340, 385, 95, 100);
    invertRButton.setBounds (345, 480, 85, 24);

    sideDelayLabel.setBounds (450, 365, 145, 24);
    sideDelay.setBounds (455, 385, 135, 115);

    sideGainLabel.setBounds (625, 365, 145, 24);
    sideGain.setBounds (630, 385, 135, 115);

    outputLabel.setBounds (750, 250, 125, 24);
    outputGain.setBounds (750, 275, 125, 125);

    midMeter.setBounds (915, 145, 48, 375);
    sideMeter.setBounds (970, 145, 48, 375);
    leftMeter.setBounds (1020, 145, 28, 375);
    rightMeter.setBounds (1050, 145, 28, 375);
}

void StereoPhaseAudioProcessorEditor::timerCallback()
{
    midMeter.setLevel (processor.getMidMeter());
    sideMeter.setLevel (processor.getSideMeter());
    leftMeter.setLevel (processor.getLeftMeter());
    rightMeter.setLevel (processor.getRightMeter());
}
