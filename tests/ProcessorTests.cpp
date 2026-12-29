#include "PluginProcessor.h"
#include <cmath>
#include <cstdlib>
#include <iostream>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition) { std::cerr << message << '\n'; std::exit(1); }
}
void near(float actual, float expected, const char* message)
{
    require(std::abs(actual - expected) < 2.0e-5f, message);
}
void set(DistMirrorProcessor& p, const char* id, float value)
{
    auto* parameter = p.parameters.getParameter(id);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}
void layout(DistMirrorProcessor& p, int in, int out)
{
    auto buses = p.getBusesLayout();
    buses.inputBuses.set(0, juce::AudioChannelSet::canonicalChannelSet(in));
    buses.outputBuses.set(0, juce::AudioChannelSet::canonicalChannelSet(out));
    require(p.setBusesLayout(buses), "Mono/stereo layouts supported");
}
void checkMixRamp(int rate, int mode)
{
    DistMirrorProcessor p;
    set(p, "mode", static_cast<float>(mode));
    set(p, "inputGain", 4);
    set(p, "threshold", 0);
    set(p, "mix", 0);
    p.prepareToPlay(rate, 1024);
    juce::MidiBuffer midi;
    const int ramp = rate / 100;
    for (bool toWet : {true, false})
    {
        set(p, "mix", toWet ? 100.0f : 0.0f);
        int start = 0;
        // Put the last ramp sample alone between two host blocks.
        for (int count : {1, 64, 127, 192, ramp - 385, 1, 11})
        {
            juce::AudioBuffer<float> block(2, count);
            for (int i = 0; i < count; ++i)
            {
                block.setSample(0, i, 1.0f);
                block.setSample(1, i, -0.125f);
            }
            p.processBlock(block, midi);
            for (int i = 0; i < count; ++i)
            {
                const float progress = static_cast<float>(std::min(start + i + 1, ramp)) / static_cast<float>(ramp);
                const float mix = toWet ? progress : 1 - progress;
                const float wetLeft = mode == 0 ? -2.0f : 0.0f;
                const float left = (1 - mix) + mix * wetLeft;
                const float right = -0.125f * (1 - mix) - 0.5f * mix;
                // Allow float accumulation during the ramp, but require exact endpoints.
                const float tolerance = start + i + 1 < ramp ? 3.0e-5f : 0.0f;
                if (!(std::abs(block.getSample(0, i) - left) <= tolerance
                      && std::abs(block.getSample(1, i) - right) <= tolerance))
                {
                    std::cerr << "Mix ramp rate=" << rate << " mode=" << mode << " toWet=" << toWet
                              << " block=" << start << "+" << count << " sample=" << start + i << '\n';
                    std::exit(1);
                }
            }
            start += count;
        }
    }
}

void checkSignal(int in, int out, float mix, float outputGain, int mode)
{
    DistMirrorProcessor p;
    layout(p, in, out);
    set(p, "mode", static_cast<float>(mode));
    set(p, "inputGain", 2);
    set(p, "threshold", -6);
    set(p, "mirrorStrength", 1);
    set(p, "outputGain", outputGain);
    set(p, "mix", mix);
    p.prepareToPlay(48000, 16);
    juce::AudioBuffer<float> block(std::max(in, out), 16);
    block.clear();
    for (int i = 0; i < 16; ++i)
    {
        block.setSample(0, i, 1.25f);
        if (in == 2) block.setSample(1, i, -0.1f);
    }
    juce::MidiBuffer midi;
    p.processBlock(block, midi);
    const float t = std::pow(10.0f, -6.0f / 20.0f);
    const float wetLeft = mode == 0 ? 2 * t - 2.5f : 2.5f - 4 * t;
    const float left = (1.25f * (1 - mix / 100) + wetLeft * mix / 100) * outputGain;
    const float right = in == 1 ? left : (-0.1f * (1 - mix / 100) - 0.2f * mix / 100) * outputGain;
    for (int i = 0; i < 16; ++i)
    {
        near(block.getSample(0, i), out == 1 ? (left + right) / 2 : left, "Gain/mix/routing left");
        if (out == 2) near(block.getSample(1, i), right, "Gain/mix/routing right");
    }
}
std::vector<float> render(int blockSize, int in, int out, int mode)
{
    DistMirrorProcessor p;
    layout(p, in, out);
    set(p, "mode", static_cast<float>(mode));
    p.prepareToPlay(48000, blockSize);
    std::vector<float> result;
    juce::MidiBuffer midi;
    for (int segment = 0; segment < 2; ++segment)
    {
        if (segment == 1)
        {
            set(p, "mode", static_cast<float>(1 - mode));
            set(p, "inputGain", 7); set(p, "threshold", -20);
            set(p, "mirrorStrength", 2); set(p, "outputGain", 0.7f); set(p, "mix", 37);
        }
        for (int start = 0; start < 1024; start += blockSize)
        {
            const int count = std::min(blockSize, 1024 - start);
            juce::AudioBuffer<float> block(std::max(in, out), count);
            block.clear();
            for (int c = 0; c < in; ++c)
                for (int i = 0; i < count; ++i)
                    block.setSample(c, i, static_cast<float>(std::sin((segment * 1024 + start + i) * 0.07 * (c + 1))));
            p.processBlock(block, midi);
            for (int i = 0; i < count; ++i)
                for (int c = 0; c < out; ++c)
                    result.push_back(block.getSample(c, i));
        }
    }
    return result;
}
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    for (int rate : {44100, 48000, 96000})
        for (int mode : {0, 1}) checkMixRamp(rate, mode);
    for (int in : {1, 2})
        for (int out : {1, 2})
        {
            for (float mix : {0.0f, 37.0f, 100.0f})
                for (float gain : {0.0f, 1.5f, 8.0f})
                    for (int mode : {0, 1}) checkSignal(in, out, mix, gain, mode);
            for (int mode : {0, 1})
                require(render(1, in, out, mode) == render(127, in, out, mode), "Automation independent of block size");
        }
    DistMirrorProcessor p;
    require(p.getBusCount(true) == 1 && p.getBusCount(false) == 1, "No sidechain bus");
    auto buses = p.getBusesLayout();
    buses.inputBuses.add(juce::AudioChannelSet::mono());
    require(!p.isBusesLayoutSupported(buses), "Reject sidechain layout");
    buses = p.getBusesLayout();
    buses.inputBuses.set(0, juce::AudioChannelSet::disabled());
    require(!p.isBusesLayoutSupported(buses), "Reject disabled main input");
    buses.inputBuses.set(0, juce::AudioChannelSet::create5point1());
    require(!p.isBusesLayoutSupported(buses), "Reject surround");
    constexpr std::array<const char*, 6> ids {"inputGain", "threshold", "mirrorStrength", "outputGain", "mix", "mode"};
    constexpr std::array<float, 6> defaults {2, -6, 1, 1, 100, 0};
    require(p.getParameters().size() == 6, "Exactly six parameters");
    for (size_t i = 0; i < ids.size(); ++i)
        near(p.parameters.getRawParameterValue(ids[i])->load(), defaults[i], "Parameter default");
    require(std::abs(p.getTailLengthSeconds()) < 1.0e-9 && p.getLatencySamples() == 0, "No tail or latency");
    // An output gain automation step ramps over precisely 10 ms.
    set(p, "mix", 0);
    p.prepareToPlay(48000, 512);
    set(p, "outputGain", 0);
    juce::AudioBuffer<float> block(2, 512);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < 512; ++i) block.setSample(c, i, 1);
    juce::MidiBuffer midi;
    p.processBlock(block, midi);
    near(block.getSample(0, 0), 479.0f / 480, "Smoothing first sample");
    near(block.getSample(0, 479), 0, "Smoothing endpoint");
    for (int i = 1; i < 512; ++i)
        require(block.getSample(0, i) <= block.getSample(0, i - 1), "Smooth monotonic gain");
    set(p, "inputGain", 8); set(p, "threshold", -32.5f);
    set(p, "mirrorStrength", 0); set(p, "outputGain", 8); set(p, "mix", 37);
    set(p, "mode", 1);
    juce::MemoryBlock state;
    p.getStateInformation(state);
    DistMirrorProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    for (const auto* id : ids)
        near(restored.parameters.getRawParameterValue(id)->load(), p.parameters.getRawParameterValue(id)->load(), "State round trip");
    const char invalid[] = "invalid state";
    restored.setStateInformation(invalid, sizeof(invalid));
    near(restored.parameters.getRawParameterValue("inputGain")->load(), 8, "Ignore malformed state");
    juce::XmlElement foreign("DistInterleaveState");
    juce::AudioProcessor::copyXmlToBinary(foreign, state);
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    near(restored.parameters.getRawParameterValue("inputGain")->load(), 8, "Ignore foreign state");
    auto legacy = p.parameters.copyState();
    legacy.removeChild(legacy.getChildWithProperty("id", "mode"), nullptr);
    juce::AudioProcessor::copyXmlToBinary(*legacy.createXml(), state);
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    near(restored.parameters.getRawParameterValue("mode")->load(), 0, "Old state must restore Single even over Repeat");
    near(restored.parameters.getRawParameterValue("outputGain")->load(), 8, "Old state preserves other controls");
    std::cout << "Processor tests passed\n";
}
