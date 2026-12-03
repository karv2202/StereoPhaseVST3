#include "PluginEditor.h"

namespace
{
    const juce::Colour bg (0xff0d1016), panel (0xff11151d), border (0xff29313e);
    const juce::Colour white (0xffdce5f5), muted (0xff9aa8bf), blue (0xff35a5ff), darkBlue (0xff123d70);
    juce::String dbText (float v) { return juce::String (v, 1) + " dB"; }
}

StereoPhaseAudioProcessorEditor::Meter::Meter (juce::String name, bool stereoPair)
    : caption (std::move (name)), pair (stereoPair) {}

void StereoPhaseAudioProcessorEditor::Meter::setLevels (float a, float b)
{
    const float na = juce::Decibels::gainToDecibels (a, -60.0f);
    const float nb = juce::Decibels::gainToDecibels (b, -60.0f);
    if (std::abs (na - levelA) > 0.25f || std::abs (nb - levelB) > 0.25f)
    {
        levelA = na; levelB = nb; repaint();
    }
}

void StereoPhaseAudioProcessorEditor::Meter::paint (juce::Graphics& g)
{
    auto b = getLocalBounds();
    g.setColour (white);
    g.setFont (juce::Font (15.0f, juce::Font::bold));
    g.drawText (caption, b.removeFromTop (27), juce::Justification::centred);
    auto frame = b.reduced (5, 2).toFloat();
    g.setColour (juce::Colour (0xff080b11));
    g.fillRoundedRectangle (frame, 9.0f);
    g.setColour (border);
    g.drawRoundedRectangle (frame, 9.0f, 1.3f);
    auto inner = frame.reduced (9.0f, 9.0f);
    const int bars = pair ? 2 : 1;
    const float gap = pair ? 5.0f : 0.0f;
    const float w = (inner.getWidth() - gap) / bars;
    for (int i=0; i<bars; ++i)
    {
        auto r = juce::Rectangle<float>(inner.getX() + i*(w+gap), inner.getY(), w, inner.getHeight());
        g.setColour (juce::Colour (0xff151d29));
        g.fillRoundedRectangle (r, 3.0f);
        const float db = juce::jlimit (-30.0f, 0.0f, i == 0 ? levelA : levelB);
        const float h = r.getHeight() * (db + 30.0f) / 30.0f;
        auto fill = r.withY (r.getBottom()-h).withHeight (h);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff48b5ff), fill.getX(), fill.getY(),
                                                  juce::Colour (0xff1556a5), fill.getX(), fill.getBottom(), false));
        g.fillRoundedRectangle (fill, 2.5f);
        g.setColour (juce::Colour (0x223d526d));
        for (int k=1;k<6;++k) g.drawHorizontalLine ((int)(r.getY()+r.getHeight()*k/6.0f), r.getX(), r.getRight());
    }
}

StereoPhaseAudioProcessorEditor::StereoPhaseAudioProcessorEditor (StereoPhaseAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setSize (960, 600);
    setResizable (false, false);

    configureKnob (midGain, midGainName, "MID", "dB");
    configureKnob (monoDelay, monoDelayName, "Delay", "ms");
    configureKnob (phase, phaseName, "Phase", "°");
    configureKnob (sideGain, sideGainName, "SIDE", "dB");
    configureKnob (sideDelay, sideDelayName, "Delay", "ms");
    configureKnob (mix, mixName, "Mix", "%");
    configureKnob (outputGain, outputName, "Output", "dB");

    auto& s = processor.parameters;
    midGainAttachment = std::make_unique<SliderAttachment>(s, "midGain", midGain);
    monoDelayAttachment = std::make_unique<SliderAttachment>(s, "midDelay", monoDelay);
    phaseAttachment = std::make_unique<SliderAttachment>(s, "phase", phase);
    sideGainAttachment = std::make_unique<SliderAttachment>(s, "sideGain", sideGain);
    sideDelayAttachment = std::make_unique<SliderAttachment>(s, "sideDelay", sideDelay);
    mixAttachment = std::make_unique<SliderAttachment>(s, "mix", mix);
    outputAttachment = std::make_unique<SliderAttachment>(s, "outputGain", outputGain);

    configureButton (linkButton);
    linkButton.setButtonText ("Link");
    linkButton.setClickingTogglesState (true);
    addAndMakeVisible (linkButton);
    linkAttachment = std::make_unique<ButtonAttachment>(s, "link", linkButton);
    monoDelay.onValueChange = [this] { updateLinkedDelay (true); };
    sideDelay.onValueChange = [this] { updateLinkedDelay (false); };

    meterSpeed.setSliderStyle (juce::Slider::LinearHorizontal);
    meterSpeed.setRange (50.0, 1000.0, 10.0);
    meterSpeed.setValue (300.0);
    meterSpeed.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    meterSpeed.setColour (juce::Slider::trackColourId, blue);
    meterSpeed.setColour (juce::Slider::thumbColourId, white);
    addAndMakeVisible (meterSpeed);

    addAndMakeVisible (midMeter);
    addAndMakeVisible (sideMeter);
    addAndMakeVisible (stereoMeter);
    startTimerHz (24);
}

void StereoPhaseAudioProcessorEditor::configureKnob (juce::Slider& s, juce::Label& l,
                                                       const juce::String& name, const juce::String& suffix)
{
    addAndMakeVisible (s); addAndMakeVisible (l);
    l.setText (name, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setColour (juce::Label::textColourId, white);
    l.setFont (juce::Font (15.0f, juce::Font::bold));
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 78, 22);
    s.setTextValueSuffix (" " + suffix);
    s.setColour (juce::Slider::rotarySliderFillColourId, blue);
    s.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff303b4b));
    s.setColour (juce::Slider::thumbColourId, white);
    s.setColour (juce::Slider::textBoxTextColourId, muted);
    s.setColour (juce::Slider::textBoxBackgroundColourId, bg);
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s.setLookAndFeel (nullptr);
}

void StereoPhaseAudioProcessorEditor::configureButton (juce::TextButton& b)
{
    addAndMakeVisible (b);
    b.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff171e29));
    b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff173f69));
    b.setColour (juce::TextButton::textColourOffId, white);
    b.setColour (juce::TextButton::textColourOnId, blue);
}

void StereoPhaseAudioProcessorEditor::updateLinkedDelay (bool fromMid)
{
    if (! linkButton.getToggleState() || syncing) return;
    syncing = true;
    if (fromMid) sideDelay.setValue (monoDelay.getValue(), juce::sendNotificationSync);
    else monoDelay.setValue (sideDelay.getValue(), juce::sendNotificationSync);
    syncing = false;
}

void StereoPhaseAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    auto b = getLocalBounds().toFloat().reduced (7.0f);
    g.setColour (panel); g.fillRoundedRectangle (b, 15.0f);
    g.setColour (border); g.drawRoundedRectangle (b, 15.0f, 1.4f);

    // Header
    g.setColour (blue);
    juce::Path logo; logo.startNewSubPath (30, 42); logo.cubicTo (50, 10, 65, 10, 83, 42);
    logo.cubicTo (100, 70, 116, 70, 136, 42); g.strokePath (logo, juce::PathStrokeType (3.2f));
    juce::Path logo2; logo2.startNewSubPath (30, 52); logo2.cubicTo (50, 25, 65, 25, 83, 52);
    logo2.cubicTo (100, 78, 116, 78, 136, 52); g.strokePath (logo2, juce::PathStrokeType (2.2f));
    g.setColour (white); g.setFont (juce::Font (29.0f));
    g.drawText ("Stereo Phase", 155, 18, 330, 52, juce::Justification::centredLeft);
    g.setColour (border); g.drawHorizontalLine (88, 8, 952);

    // Signal-flow split and merge.
    g.setColour (juce::Colour (0xffc6d3e6));
    g.drawLine (52, 302, 90, 302, 2.2f);
    g.drawLine (90, 302, 90, 205, 2.2f); g.drawLine (90, 302, 90, 398, 2.2f);
    g.drawLine (90, 205, 142, 205, 2.2f); g.drawLine (90, 398, 142, 398, 2.2f);
    g.drawLine (465, 205, 510, 205, 2.2f); g.drawLine (465, 398, 510, 398, 2.2f);
    g.drawLine (510, 205, 510, 398, 2.2f);
    g.drawLine (510, 302, 565, 302, 2.2f);
    g.drawLine (705, 302, 748, 302, 2.2f);
    g.fillEllipse (503, 295, 14, 14);
    g.drawLine (25, 302, 25, 302, 2.0f);
    g.setColour (white); g.setFont (juce::Font (16.0f));
    g.drawText ("In", 18, 265, 42, 24, juce::Justification::centred);
    g.setColour (juce::Colour (0xffc6d3e6)); g.drawEllipse (18, 291, 25, 25, 2.0f);

    // Meter scale labels.
    g.setColour (muted); g.setFont (juce::Font (13.0f));
    const int ys[] = { 159, 219, 279, 339, 399, 459 };
    const char* labels[] = { "0", "-6", "-12", "-18", "-24", "-30" };
    for (int i=0;i<6;++i) g.drawText (labels[i], 920, ys[i], 32, 18, juce::Justification::centredLeft);

    // Footer separators and meter speed label/value.
    g.setColour (border); g.drawHorizontalLine (520, 8, 952);
    g.setColour (muted); g.setFont (juce::Font (15.0f));
    g.drawText ("Meter Speed", 72, 543, 135, 28, juce::Justification::centredLeft);
    g.drawText (juce::String ((int) meterSpeed.getValue()) + " ms", 350, 543, 85, 28, juce::Justification::centredLeft);
    g.drawText ("Output", 700, 543, 80, 28, juce::Justification::centredRight);
}

void StereoPhaseAudioProcessorEditor::resized()
{
    // Fixed compact canvas; all controls are placed on the approved 16:10 composition.
    midGainName.setBounds (155, 130, 130, 25); midGain.setBounds (155, 155, 130, 112);
    monoDelayName.setBounds (335, 140, 120, 22); monoDelay.setBounds (345, 163, 100, 95);

    phaseName.setBounds (165, 365, 100, 22); phase.setBounds (165, 386, 100, 93);
    sideGainName.setBounds (275, 365, 110, 22); sideGain.setBounds (275, 386, 110, 93);
    sideDelayName.setBounds (390, 365, 100, 22); sideDelay.setBounds (395, 386, 90, 93);

    mixName.setBounds (575, 230, 120, 24); mix.setBounds (570, 254, 130, 125);
    midMeter.setBounds (750, 110, 62, 385);
    sideMeter.setBounds (825, 110, 62, 385);
    stereoMeter.setBounds (900, 110, 62, 385);

    meterSpeed.setBounds (205, 548, 145, 20);
    linkButton.setBounds (490, 540, 110, 38);
    outputName.setBounds (700, 540, 85, 28);
    outputGain.setBounds (790, 530, 105, 65);
}

void StereoPhaseAudioProcessorEditor::timerCallback()
{
    const float speed = (float) meterSpeed.getValue();
    const float coeff = std::exp (-1000.0f / (speed * 24.0f));
    auto smooth = [coeff] (float oldV, float newV) { return newV > oldV ? newV : coeff * oldV + (1.0f-coeff) * newV; };
    smoothMid = smooth (smoothMid, processor.getMidMeter());
    smoothSide = smooth (smoothSide, processor.getSideMeter());
    smoothL = smooth (smoothL, processor.getLeftMeter());
    smoothR = smooth (smoothR, processor.getRightMeter());
    midMeter.setLevels (smoothMid);
    sideMeter.setLevels (smoothSide);
    stereoMeter.setLevels (smoothL, smoothR);
}
