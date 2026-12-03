#include "PluginEditor.h"

namespace
{
    const juce::Colour background (0xff101318);
    const juce::Colour panel (0xff171c24);
    const juce::Colour panelBorder (0xff2c3542);
    const juce::Colour textColour (0xffe7eef8);
    const juce::Colour muted (0xff9aa9bc);
    const juce::Colour blue (0xff35a8ff);
    const juce::Colour lineColour (0xffa9bbd1);
}

StereoPhaseAudioProcessorEditor::LevelMeter::LevelMeter (juce::String name)
    : title (std::move (name))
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
    g.setFont (juce::Font (14.0f, juce::Font::bold));
    g.drawFittedText (title, area.removeFromTop (25), juce::Justification::centred, 1);

    auto bar = area.reduced (5, 4);
    g.setColour (juce::Colour (0xff090d13));
    g.fillRoundedRectangle (bar.toFloat(), 5.0f);
    g.setColour (panelBorder);
    g.drawRoundedRectangle (bar.toFloat(), 5.0f, 1.0f);

    auto inner = bar.reduced (4, 4);
    constexpr int segments = 30;
    const float clamped = juce::jlimit (-30.0f, 0.0f, levelDb);
    const int lit = juce::jlimit (0, segments,
        static_cast<int> (std::round ((clamped + 30.0f) / 30.0f * segments)));
    const float gap = 1.5f;
    const float segmentHeight = (inner.getHeight() - gap * (segments - 1)) / static_cast<float> (segments);

    for (int i = 0; i < segments; ++i)
    {
        const float y = static_cast<float> (inner.getBottom()) - (i + 1) * segmentHeight - i * gap;
        juce::Rectangle<float> r (static_cast<float> (inner.getX()), y,
                                  static_cast<float> (inner.getWidth()), segmentHeight);
        g.setColour (i < lit ? blue : juce::Colour (0xff202a37));
        g.fillRoundedRectangle (r, 1.0f);
    }

    g.setColour (muted);
    g.setFont (juce::Font (10.5f));
    g.drawText (juce::String (clamped, 1) + " dB", area.removeFromBottom (19),
                juce::Justification::centred);
}

StereoPhaseAudioProcessorEditor::StereoPhaseAudioProcessorEditor (StereoPhaseAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setSize (1200, 720);
    setResizable (true, true);
    setResizeLimits (900, 560, 1800, 1080);

    setupKnob (inputGain, inputLabel, "INPUT");
    setupKnob (monoDelay, monoDelayLabel, "MONO DELAY");
    setupKnob (midGain, midGainLabel, "MID GAIN");
    setupKnob (phaseLDelay, phaseLLabel, "PHASE L");
    setupKnob (phaseRDelay, phaseRLabel, "PHASE R");
    setupKnob (sideDelay, sideDelayLabel, "SIDE DELAY");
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

    meterSpeed.setSliderStyle (juce::Slider::LinearHorizontal);
    meterSpeed.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 22);
    meterSpeed.setRange (50.0, 1000.0, 10.0);
    meterSpeed.setSkewFactorFromMidPoint (300.0);
    meterSpeed.setColour (juce::Slider::trackColourId, blue);
    meterSpeed.setColour (juce::Slider::thumbColourId, textColour);
    meterSpeed.setColour (juce::Slider::textBoxTextColourId, textColour);
    meterSpeed.setColour (juce::Slider::textBoxBackgroundColourId, background);
    meterSpeed.setColour (juce::Slider::textBoxOutlineColourId, panelBorder);
    meterSpeed.setTextValueSuffix (" ms");
    addAndMakeVisible (meterSpeed);
    addAndMakeVisible (meterSpeedLabel);
    meterSpeedLabel.setText ("METER SPEED", juce::dontSendNotification);
    meterSpeedLabel.setColour (juce::Label::textColourId, textColour);
    meterSpeedLabel.setFont (juce::Font (13.0f, juce::Font::bold));
    meterSpeedLabel.setJustificationType (juce::Justification::centredLeft);
    meterSpeedAttachment = std::make_unique<SliderAttachment> (state, "meterSpeed", meterSpeed);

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
    label.setFont (juce::Font (12.5f, juce::Font::bold));

    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 20);
    slider.setColour (juce::Slider::rotarySliderFillColourId, blue);
    slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff354354));
    slider.setColour (juce::Slider::thumbColourId, textColour);
    slider.setColour (juce::Slider::textBoxTextColourId, textColour);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, background);
    slider.setColour (juce::Slider::textBoxOutlineColourId, panelBorder);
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
    auto b = getLocalBounds().toFloat();
    const float sx = b.getWidth() / 1200.0f;
    const float sy = b.getHeight() / 720.0f;
    auto rect = [sx, sy] (float x, float y, float w, float h)
    {
        return juce::Rectangle<float> (x * sx, y * sy, w * sx, h * sy);
    };

    g.setColour (panel);
    g.fillRoundedRectangle (rect (12, 12, 1176, 696), 13.0f);
    g.setColour (panelBorder);
    g.drawRoundedRectangle (rect (12, 12, 1176, 696), 13.0f, 1.2f);

    g.setColour (textColour);
    g.setFont (juce::Font (27.0f));
    g.drawText ("〰  Stereo Phase", rect (38, 23, 420, 52).toNearestInt(), juce::Justification::centredLeft);
    g.setColour (panelBorder);
    g.drawLine (24.0f * sx, 88.0f * sy, 1176.0f * sx, 88.0f * sy, 1.0f);
    g.drawLine (24.0f * sx, 624.0f * sy, 1176.0f * sx, 624.0f * sy, 1.0f);

    // Flat, thin signal-flow lines; no textures or animated graphics.
    g.setColour (lineColour);
    auto line = [&] (float x1, float y1, float x2, float y2)
    {
        g.drawLine (x1 * sx, y1 * sy, x2 * sx, y2 * sy, 1.8f);
    };
    line (126, 350, 158, 350);
    line (158, 350, 158, 225); line (158, 350, 158, 475);
    line (158, 225, 188, 225); line (158, 475, 188, 475);
    line (540, 225, 760, 225); line (720, 475, 760, 475);
    line (760, 225, 760, 350); line (760, 475, 760, 350);
    line (760, 350, 820, 350); line (900, 350, 950, 350);

    g.setColour (blue);
    g.fillEllipse (154.0f * sx, 346.0f * sy, 8.0f * sx, 8.0f * sy);
    g.setColour (muted);
    g.setFont (juce::Font (13.0f));
    g.drawText ("IN", rect (58, 310, 50, 24).toNearestInt(), juce::Justification::centred);
    g.drawText ("STEREO", rect (1040, 125, 110, 24).toNearestInt(), juce::Justification::centred);
    g.drawText ("L", rect (1050, 151, 42, 20).toNearestInt(), juce::Justification::centred);
    g.drawText ("R", rect (1100, 151, 42, 20).toNearestInt(), juce::Justification::centred);

    // MID and SIDE processing zones.
    g.setColour (panelBorder);
    g.drawRoundedRectangle (rect (188, 145, 352, 170), 12.0f, 1.1f);
    g.drawRoundedRectangle (rect (188, 365, 532, 220), 12.0f, 1.1f);
    g.setColour (textColour);
    g.setFont (juce::Font (17.0f, juce::Font::bold));
    g.drawText ("MID", rect (205, 151, 310, 24).toNearestInt(), juce::Justification::centred);
    g.drawText ("SIDE", rect (205, 371, 490, 24).toNearestInt(), juce::Justification::centred);

    g.setColour (panelBorder);
    line (365, 185, 365, 295);
    line (330, 410, 330, 565);
    line (465, 410, 465, 565);

    g.setColour (muted);
    g.setFont (juce::Font (11.5f));
    g.drawText ("PARALLEL PHASE / DELAY", rect (205, 590, 510, 20).toNearestInt(),
                juce::Justification::centred);
    g.drawText ("-30", rect (1124, 570, 42, 18).toNearestInt(), juce::Justification::centredRight);
    g.drawText ("-24", rect (1124, 500, 42, 18).toNearestInt(), juce::Justification::centredRight);
    g.drawText ("-18", rect (1124, 430, 42, 18).toNearestInt(), juce::Justification::centredRight);
    g.drawText ("-12", rect (1124, 360, 42, 18).toNearestInt(), juce::Justification::centredRight);
    g.drawText ("-6", rect (1124, 290, 42, 18).toNearestInt(), juce::Justification::centredRight);
    g.drawText ("0", rect (1124, 220, 42, 18).toNearestInt(), juce::Justification::centredRight);
}

void StereoPhaseAudioProcessorEditor::resized()
{
    const float sx = getWidth() / 1200.0f;
    const float sy = getHeight() / 720.0f;
    auto place = [sx, sy] (juce::Component& c, int x, int y, int w, int h)
    {
        c.setBounds (juce::roundToInt (x * sx), juce::roundToInt (y * sy),
                     juce::roundToInt (w * sx), juce::roundToInt (h * sy));
    };

    place (inputLabel, 48, 335, 75, 22);
    place (inputGain, 35, 355, 100, 125);

    place (midGainLabel, 205, 185, 145, 20);
    place (midGain, 215, 205, 125, 100);
    place (monoDelayLabel, 380, 185, 145, 20);
    place (monoDelay, 390, 205, 125, 100);

    // The parallel SIDE controls retain the independent L/R phase-delay and polarity controls.
    place (phaseLLabel, 198, 408, 125, 20);
    place (phaseLDelay, 205, 430, 112, 95);
    place (invertLButton, 218, 530, 88, 24);
    place (phaseRLabel, 335, 408, 125, 20);
    place (phaseRDelay, 342, 430, 112, 95);
    place (invertRButton, 354, 530, 88, 24);
    place (sideDelayLabel, 470, 408, 112, 20);
    place (sideDelay, 470, 430, 112, 95);
    place (sideGainLabel, 590, 408, 112, 20);
    place (sideGain, 590, 430, 112, 95);

    place (linkButton, 610, 650, 105, 30);
    place (outputLabel, 790, 650, 82, 24);
    place (outputGain, 870, 630, 100, 78);

    place (midMeter, 970, 175, 48, 420);
    place (sideMeter, 1020, 175, 48, 420);
    place (leftMeter, 1070, 175, 38, 420);
    place (rightMeter, 1110, 175, 38, 420);

    place (meterSpeedLabel, 55, 652, 115, 25);
    place (meterSpeed, 170, 650, 370, 30);
}

void StereoPhaseAudioProcessorEditor::timerCallback()
{
    midMeter.setLevel (processor.getMidMeter());
    sideMeter.setLevel (processor.getSideMeter());
    leftMeter.setLevel (processor.getLeftMeter());
    rightMeter.setLevel (processor.getRightMeter());
}
