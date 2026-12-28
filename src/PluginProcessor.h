#pragma once
#include "../libs/PluginKit/diagnostics/Trace.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "MirrorEngine.h"
#include <array>

class DistMirrorProcessor final : public juce::AudioProcessor
{
public:
    DistMirrorProcessor();
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "DistMirror"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    juce::AudioProcessorValueTreeState parameters;

private:
    KIT_TRACE_MEMBER("DistMirror mode")
    static juce::AudioProcessorValueTreeState::ParameterLayout makeParameters();
    enum Control { inputGain, threshold, strength, outputGain, mix, numControls };
    std::array<std::atomic<float>*, numControls> values {};
    std::array<juce::SmoothedValue<float>, numControls> ramps;
    std::atomic<float>* mode = nullptr;
    float target(size_t index) const noexcept;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DistMirrorProcessor)
};
