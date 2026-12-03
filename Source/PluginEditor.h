#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

class KenZoEditor : public juce::AudioProcessorEditor,
                    private juce::Timer
{
public:
    explicit KenZoEditor (KenZoProcessor&);
    ~KenZoEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void setupKnob (Knob& knob, const juce::String& name, const juce::String& paramId);
    void updateRatioButtons (int index);
    void timerCallback() override;

    KenZoProcessor& proc;

    Knob inputKnob, outputKnob, attackKnob, releaseKnob, mixKnob;
    juce::TextButton ratioButtons[5];
    std::unique_ptr<juce::ParameterAttachment> ratioAttachment;

    juce::Rectangle<int> meterArea, meterLabelArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KenZoEditor)
};
