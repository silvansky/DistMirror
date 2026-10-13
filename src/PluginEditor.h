#pragma once
#include "PluginProcessor.h"
#include "LookAndFeel.h"

class FineSlider final : public juce::Slider
{
public:
    void mouseDown(const juce::MouseEvent& e) override
    {
        setMouseDragSensitivity(e.mods.isShiftDown() ? 1800 : 250);
        juce::Slider::mouseDown(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        setMouseDragSensitivity(e.mods.isShiftDown() ? 1800 : 250);
        juce::Slider::mouseDrag(e);
    }
};

class DistMirrorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DistMirrorEditor(DistMirrorProcessor&);
    ~DistMirrorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseEnter(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    std::function<juce::String()> audioDeviceName;
private:
    void timerCallback() override;
    void updateStatus();
    DistMirrorProcessor& effectProcessor;
    VarispeedLookAndFeel look;
    juce::Component surface;
    FineSlider inputGain, threshold, strength, outputGain, mix;
    juce::TextButton singleMode {"Single"}, repeatMode {"Repeat"};
    juce::Label helpMark, contextHelpLabel;
    juce::Component::SafePointer<juce::Component> hoveredHelp;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SliderAttachment> inputAttachment, thresholdAttachment, strengthAttachment,
                                      outputAttachment, mixAttachment;
    std::unique_ptr<juce::ParameterAttachment> modeAttachment;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DistMirrorEditor)
};
