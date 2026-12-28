#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr std::array<const char*, 5> ids {"inputGain", "threshold", "mirrorStrength", "outputGain", "mix"};
}

DistMirrorProcessor::DistMirrorProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "DistMirrorState", makeParameters())
{
    for (size_t i = 0; i < values.size(); ++i)
        values[i] = parameters.getRawParameterValue(ids[i]);
    mode = parameters.getRawParameterValue("mode");
}

juce::AudioProcessorValueTreeState::ParameterLayout DistMirrorProcessor::makeParameters()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto add = [&](const char* id, const char* name, float maximum, float initial)
    {
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id, 1}, name,
            juce::NormalisableRange<float>{0.0f, maximum, 0.001f}, initial,
            juce::AudioParameterFloatAttributes().withLabel("x")));
    };
    add("inputGain", "Input Gain", 8.0f, 2.0f);
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"threshold", 1}, "Threshold",
        juce::NormalisableRange<float>{-60.0f, 0.0f, 0.1f}, -6.0f,
        juce::AudioParameterFloatAttributes().withLabel("dBFS")));
    add("mirrorStrength", "Mirror Strength", 2.0f, 1.0f);
    add("outputGain", "Output Gain", 8.0f, 1.0f);
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"mix", 1}, "Mix",
        juce::NormalisableRange<float>{0.0f, 100.0f, 0.01f}, 100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"mode", 2}, "Mode",
        juce::StringArray{"Single", "Repeat"}, 0));
    return layout;
}

bool DistMirrorProcessor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    const auto supported = [](const juce::AudioChannelSet& set)
    { return set == juce::AudioChannelSet::mono() || set == juce::AudioChannelSet::stereo(); };
    return layout.inputBuses.size() == 1 && layout.outputBuses.size() == 1
        && supported(layout.getMainInputChannelSet()) && supported(layout.getMainOutputChannelSet());
}

float DistMirrorProcessor::target(size_t index) const noexcept
{
    const auto value = values[index]->load();
    if (index == threshold) return juce::Decibels::decibelsToGain(value);
    if (index == mix) return value * 0.01f;
    return value;
}

void DistMirrorProcessor::prepareToPlay(double rate, int)
{
    for (auto& ramp : ramps) ramp.reset(rate, 0.01);
    reset();
    setLatencySamples(0);
}

void DistMirrorProcessor::reset()
{
    for (size_t i = 0; i < ramps.size(); ++i)
        ramps[i].setCurrentAndTargetValue(target(i));
}

void DistMirrorProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    KIT_TRACE_BLOCK(buffer.getNumSamples(), mode->load(std::memory_order_relaxed));
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    auto input = getBusBuffer(buffer, true, 0);
    auto output = getBusBuffer(buffer, false, 0);
    for (size_t i = 0; i < ramps.size(); ++i) ramps[i].setTargetValue(target(i));
    const bool repeat = mode->load() >= 0.5f;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        std::array<float, numControls> controls;
        for (size_t i = 0; i < ramps.size(); ++i) controls[i] = ramps[i].getNextValue();
        // Read both aliased inputs before writing either output.
        const float left = input.getSample(0, sample);
        const float right = input.getSample(input.getNumChannels() == 1 ? 0 : 1, sample);
        const auto apply = [&](float dry)
        {
            const float driven = dry * controls[inputGain];
            const float wet = repeat ? mirror::processRepeated(driven, controls[threshold], controls[strength])
                                     : mirror::process(driven, controls[threshold], controls[strength]);
            return (dry * (1.0f - controls[mix]) + wet * controls[mix]) * controls[outputGain];
        };
        const float outLeft = apply(left), outRight = apply(right);
        output.setSample(0, sample, output.getNumChannels() == 1 ? (outLeft + outRight) * 0.5f : outLeft);
        if (output.getNumChannels() == 2) output.setSample(1, sample, outRight);
    }
}

juce::AudioProcessorEditor* DistMirrorProcessor::createEditor() { return new DistMirrorEditor(*this); }
void DistMirrorProcessor::getStateInformation(juce::MemoryBlock& data)
{
    if (auto xml = parameters.copyState().createXml()) copyXmlToBinary(*xml, data);
}
void DistMirrorProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(parameters.state.getType()))
        {
            auto state = juce::ValueTree::fromXml(*xml);
            if (!state.getChildWithProperty("id", "mode").isValid())
            {
                juce::ValueTree legacyMode("PARAM");
                legacyMode.setProperty("id", "mode", nullptr);
                legacyMode.setProperty("value", 0.0f, nullptr);
                state.addChild(legacyMode, -1, nullptr);
            }
            parameters.replaceState(state);
        }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DistMirrorProcessor(); }
