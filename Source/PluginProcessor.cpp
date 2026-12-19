#include "PluginProcessor.h"

using APF = juce::AudioParameterFloat;
using Range = juce::NormalisableRange<float>;

juce::AudioProcessorValueTreeState::ParameterLayout TapeEmuProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back (std::make_unique<APF> (juce::ParameterID { "drive", 1 },   "Drive",   Range (0.0f, 24.0f, 0.01f), 6.0f,  juce::AudioParameterFloatAttributes().withLabel ("dB")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "wow", 1 },     "Wow",     Range (0.0f, 1.0f, 0.001f), 0.25f));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "flutter", 1 }, "Flutter", Range (0.0f, 1.0f, 0.001f), 0.25f));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "tone", 1 },    "Tone",    Range (2000.0f, 20000.0f, 1.0f, 0.4f), 12000.0f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "noise", 1 },   "Noise",   Range (0.0f, 1.0f, 0.001f), 0.1f));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "mix", 1 },     "Mix",     Range (0.0f, 1.0f, 0.001f), 1.0f));
    p.push_back (std::make_unique<APF> (juce::ParameterID { "output", 1 },  "Output",  Range (-12.0f, 12.0f, 0.01f), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    return { p.begin(), p.end() };
}

TapeEmuProcessor::TapeEmuProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool TapeEmuProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

void TapeEmuProcessor::prepareToPlay (double sr, int)
{
    channels[0].prepare (sr, 12345u);
    channels[1].prepare (sr, 987654u);   // different seed/phase => subtle stereo drift
    setLatencySamples (channels[0].latencySamples());
}

void TapeEmuProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    tape::Params p;
    p.driveDb  = *apvts.getRawParameterValue ("drive");
    p.wow      = *apvts.getRawParameterValue ("wow");
    p.flutter  = *apvts.getRawParameterValue ("flutter");
    p.toneHz   = *apvts.getRawParameterValue ("tone");
    p.noise    = *apvts.getRawParameterValue ("noise");
    p.mix      = *apvts.getRawParameterValue ("mix");
    p.outputDb = *apvts.getRawParameterValue ("output");

    const int n = buf.getNumSamples();
    for (int ch = 0; ch < std::min (2, buf.getNumChannels()); ++ch)
    {
        float* d = buf.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
            d[i] = channels[ch].process (d[i], p);
    }
}

juce::AudioProcessorEditor* TapeEmuProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

void TapeEmuProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void TapeEmuProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TapeEmuProcessor(); }
