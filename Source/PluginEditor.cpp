#include "PluginEditor.h"

KenZoEditor::KenZoEditor (KenZoProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setupKnob (inputKnob,   "INPUT",   "input");
    setupKnob (outputKnob,  "OUTPUT",  "output");
    setupKnob (attackKnob,  "ATTACK",  "attack");
    setupKnob (releaseKnob, "RELEASE", "release");
    setupKnob (mixKnob,     "MIX",     "mix");

    const char* names[5] = { "4:1", "8:1", "12:1", "20:1", "ALL" };

    for (int i = 0; i < 5; ++i)
    {
        auto& b = ratioButtons[i];
        b.setButtonText (names[i]);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (1001);
        b.setColour (juce::TextButton::buttonColourId,   juce::Colour (0xff2a2a2a));
        b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffd8322b));
        b.setColour (juce::TextButton::textColourOffId,  juce::Colours::lightgrey);
        b.setColour (juce::TextButton::textColourOnId,   juce::Colours::white);
        b.onClick = [this, i]
        {
            if (ratioButtons[i].getToggleState() && ratioAttachment != nullptr)
                ratioAttachment->setValueAsCompleteGesture ((float) i);
        };
        addAndMakeVisible (b);
    }

    ratioAttachment = std::make_unique<juce::ParameterAttachment> (
        *proc.apvts.getParameter ("ratio"),
        [this] (float v) { updateRatioButtons ((int) std::round (v)); });
    ratioAttachment->sendInitialUpdate();

    setSize (560, 360);
    startTimerHz (30);
}

KenZoEditor::~KenZoEditor()
{
    stopTimer();
}

void KenZoEditor::setupKnob (Knob& k, const juce::String& name, const juce::String& paramId)
{
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xffd8322b));
    k.slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff3a3a3a));
    k.slider.setColour (juce::Slider::thumbColourId, juce::Colours::white);
    k.slider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
    addAndMakeVisible (k.slider);

    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible (k.label);

    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, paramId, k.slider);
}

void KenZoEditor::updateRatioButtons (int index)
{
    for (int i = 0; i < 5; ++i)
        ratioButtons[i].setToggleState (i == index, juce::dontSendNotification);
}

void KenZoEditor::timerCallback()
{
    repaint (meterArea);
}

void KenZoEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff141414));

    auto top = getLocalBounds().removeFromTop (60).reduced (20, 0);

    g.setColour (juce::Colour (0xffd8322b));
    g.setFont (30.0f);
    g.drawText ("KEN-ZO", top, juce::Justification::centredLeft);

    g.setColour (juce::Colours::lightgrey);
    g.setFont (14.0f);
    g.drawText ("COMPRESSOR", top, juce::Justification::centredRight);

    // Medidor de reduccion de ganancia
    g.setColour (juce::Colours::lightgrey);
    g.setFont (12.0f);
    g.drawText ("GR", meterLabelArea, juce::Justification::centredLeft);

    const float gr = juce::jlimit (0.0f, 30.0f, proc.grMeterDb.load());
    auto m = meterArea.toFloat();

    g.setColour (juce::Colour (0xff262626));
    g.fillRoundedRectangle (m, 4.0f);

    g.setColour (juce::Colour (0xffd8322b));
    g.fillRoundedRectangle (m.withWidth (m.getWidth() * gr / 30.0f), 4.0f);
}

void KenZoEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    area.removeFromTop (50);

    auto meterRow = area.removeFromBottom (24);
    meterLabelArea = meterRow.removeFromLeft (40);
    meterArea = meterRow;
    area.removeFromBottom (10);

    auto ratioRow = area.removeFromBottom (44);
    area.removeFromBottom (10);

    auto layoutKnob = [] (Knob& k, juce::Rectangle<int> r)
    {
        k.label.setBounds (r.removeFromTop (20));
        k.slider.setBounds (r);
    };

    const int w = area.getWidth() / 5;
    layoutKnob (inputKnob,   area.removeFromLeft (w));
    layoutKnob (outputKnob,  area.removeFromLeft (w));
    layoutKnob (attackKnob,  area.removeFromLeft (w));
    layoutKnob (releaseKnob, area.removeFromLeft (w));
    layoutKnob (mixKnob,     area);

    const int bw = ratioRow.getWidth() / 5;
    for (auto& b : ratioButtons)
        b.setBounds (ratioRow.removeFromLeft (bw).reduced (6, 0));
}
