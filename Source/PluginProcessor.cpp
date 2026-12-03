#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::AudioParameterFloatAttributes unitAttrs (const juce::String& unit, int decimals)
{
    return juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([unit, decimals] (float v, int)
                                      { return juce::String (v, decimals) + " " + unit; });
}

static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "input", 1 }, "Input",
        NormalisableRange<float> (0.0f, 40.0f, 0.1f), 12.0f, unitAttrs ("dB", 1)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "output", 1 }, "Output",
        NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, unitAttrs ("dB", 1)));

    // Attack en microsegundos (como el 1176: 20 - 800 us)
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "attack", 1 }, "Attack",
        NormalisableRange<float> (20.0f, 800.0f, 1.0f, 0.5f), 100.0f, unitAttrs ("us", 0)));

    // Release en milisegundos (como el 1176: 50 - 1100 ms)
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "release", 1 }, "Release",
        NormalisableRange<float> (50.0f, 1100.0f, 1.0f, 0.5f), 150.0f, unitAttrs ("ms", 0)));

    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { "ratio", 1 }, "Ratio",
        StringArray { "4:1", "8:1", "12:1", "20:1", "All" }, 0));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "mix", 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, unitAttrs ("%", 0)));

    return layout;
}

KenZoProcessor::KenZoProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    inputParam   = apvts.getRawParameterValue ("input");
    outputParam  = apvts.getRawParameterValue ("output");
    attackParam  = apvts.getRawParameterValue ("attack");
    releaseParam = apvts.getRawParameterValue ("release");
    ratioParam   = apvts.getRawParameterValue ("ratio");
    mixParam     = apvts.getRawParameterValue ("mix");
}

void KenZoProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    grState = 0.0f;
}

bool KenZoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void KenZoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn      = getTotalNumInputChannels();
    const int numOut     = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    const int numCh = juce::jmin (numIn, buffer.getNumChannels());
    if (numCh == 0)
        return;

    // --- Parametros ---
    const float inGain  = juce::Decibels::decibelsToGain (inputParam->load());
    const float outGain = juce::Decibels::decibelsToGain (outputParam->load());
    const float mix     = mixParam->load() * 0.01f;
    const int   rIdx    = juce::jlimit (0, 4, (int) ratioParam->load());

    static const float ratios[5] = { 4.0f, 8.0f, 12.0f, 20.0f, 30.0f };
    const float ratio = ratios[rIdx];
    const float slope = 1.0f - 1.0f / ratio;

    // "All" (todos los botones): mas agresivo, rodilla casi dura y release mas rapido
    const bool  allButtons = (rIdx == 4);
    const float knee       = allButtons ? 2.0f : 6.0f;

    // Umbral fijo como en el 1176: el mando Input empuja la senal contra el umbral
    const float thresholdDb = -10.0f;

    const float sr      = (float) currentSampleRate;
    const float atkSec  = attackParam->load() * 1.0e-6f;
    const float relSec  = releaseParam->load() * 1.0e-3f * (allButtons ? 0.5f : 1.0f);
    const float atkCoef = std::exp (-1.0f / (atkSec * sr));
    const float relCoef = std::exp (-1.0f / (relSec * sr));

    for (int i = 0; i < numSamples; ++i)
    {
        // Detector de picos enlazado (stereo link)
        float peak = 0.0f;
        for (int ch = 0; ch < numCh; ++ch)
            peak = std::max (peak, std::abs (buffer.getReadPointer (ch)[i] * inGain));

        const float levelDb = juce::Decibels::gainToDecibels (peak, -100.0f);
        const float over    = levelDb - thresholdDb;

        // Calculo de reduccion de ganancia con rodilla suave
        float targetGr = 0.0f;
        if (over > knee * 0.5f)
        {
            targetGr = over * slope;
        }
        else if (over > -knee * 0.5f)
        {
            const float x = over + knee * 0.5f;
            targetGr = slope * x * x / (2.0f * knee);
        }

        // Suavizado attack / release
        const float coef = (targetGr > grState) ? atkCoef : relCoef;
        grState = coef * grState + (1.0f - coef) * targetGr;

        const float compGain = juce::Decibels::decibelsToGain (-grState);

        for (int ch = 0; ch < numCh; ++ch)
        {
            float* data = buffer.getWritePointer (ch);
            const float driven = data[i] * inGain;

            float wet = driven * compGain;
            wet = wet / (1.0f + 0.12f * std::abs (wet)); // saturacion suave tipo FET

            data[i] = (driven * (1.0f - mix) + wet * mix) * outGain;
        }
    }

    grMeterDb.store (grState);
}

juce::AudioProcessorEditor* KenZoProcessor::createEditor()
{
    return new KenZoEditor (*this);
}

void KenZoProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void KenZoProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KenZoProcessor();
}
