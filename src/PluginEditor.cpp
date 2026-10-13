#include "PluginEditor.h"

using namespace vspd;
namespace
{
constexpr int designWidth = 780, designHeight = 330;
constexpr auto defaultHint = "shift-drag fine  .  double-click reset  .  type values";
void setHelp(juce::Component& component, const juce::String& text)
{
    component.getProperties().set("help", text);
}
void caption(juce::Graphics& g, const juce::String& text, float x, float y)
{
    g.setFont(uiFont(9.5f));
    g.setColour(juce::Colour(col::mid));
    g.drawSingleLineText(text, juce::roundToInt(x), juce::roundToInt(y), juce::Justification::horizontallyCentred);
}
}

DistMirrorEditor::DistMirrorEditor(DistMirrorProcessor& p)
    : AudioProcessorEditor(p), effectProcessor(p)
{
    setLookAndFeel(&look);
    addMouseListener(this, true);
    addAndMakeVisible(surface);
    surface.setInterceptsMouseClicks(false, true);
    for (auto* slider : {&inputGain, &threshold, &strength, &outputGain, &mix})
        surface.addAndMakeVisible(slider);
    const auto setupKnob = [](juce::Slider& slider, double initial, const juce::String& help)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setRotaryParameters(kRotaryStart, kRotaryEnd, true);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 112, 26);
        slider.setDoubleClickReturnValue(true, initial);
        setHelp(slider, help);
    };
    setupKnob(inputGain, 2.0, "Drive into the mirror stage. 0-8x. The dry signal stays at its original level.");
    setupKnob(threshold, -6.0, "Reflection threshold after input gain. Below this magnitude, the driven signal is unchanged.");
    setupKnob(strength, 1.0, "0x: hard clip. 1x: reflect at the threshold. 2x: double the reflected excursion.");
    setupKnob(outputGain, 1.0, "Linear output gain after the dry/wet blend. 0-8x.");
    setupKnob(mix, 100.0, "Linear blend of original input and mirror distortion. 100% is fully wet.");
    inputGain.setName("Input Gain");
    threshold.setName("Threshold");
    strength.setName("Mirror Strength");
    outputGain.setName("Output Gain");
    mix.setName("Mix");
    inputAttachment = std::make_unique<SliderAttachment>(p.parameters, "inputGain", inputGain);
    thresholdAttachment = std::make_unique<SliderAttachment>(p.parameters, "threshold", threshold);
    strengthAttachment = std::make_unique<SliderAttachment>(p.parameters, "mirrorStrength", strength);
    outputAttachment = std::make_unique<SliderAttachment>(p.parameters, "outputGain", outputGain);
    mixAttachment = std::make_unique<SliderAttachment>(p.parameters, "mix", mix);
    for (auto* button : {&singleMode, &repeatMode})
    {
        surface.addAndMakeVisible(button);
        button->setClickingTogglesState(true);
        button->setRadioGroupId(1);
    }
    singleMode.setConnectedEdges(juce::Button::ConnectedOnRight);
    repeatMode.setConnectedEdges(juce::Button::ConnectedOnLeft);
    singleMode.setTitle("Mirror mode: Single");
    repeatMode.setTitle("Mirror mode: Repeat");
    setHelp(singleMode, "Reflect once using Strength. Large excursions can remain outside the threshold.");
    setHelp(repeatMode, "Apply Strength once, then reflect at 1x until within +/-threshold, before Mix and Output Gain.");
    modeAttachment = std::make_unique<juce::ParameterAttachment>(
        *p.parameters.getParameter("mode"), [this](float value)
        {
            singleMode.setToggleState(value < 0.5f, juce::dontSendNotification);
            repeatMode.setToggleState(value >= 0.5f, juce::dontSendNotification);
        });
    singleMode.onClick = [this] { modeAttachment->setValueAsCompleteGesture(0.0f); };
    repeatMode.onClick = [this] { modeAttachment->setValueAsCompleteGesture(1.0f); };
    modeAttachment->sendInitialUpdate();
    for (auto* slider : {&inputGain, &strength, &outputGain})
        slider->textFromValueFunction = [](double v) { return juce::String(v, 2) + " x"; };
    mix.textFromValueFunction = [](double v) { return juce::String(v, 1) + " %"; };
    threshold.textFromValueFunction = [](double v) { return juce::String(v, 1) + " dBFS"; };
    for (auto* slider : {&inputGain, &threshold, &strength, &outputGain, &mix})
    {
        slider->valueFromTextFunction = [](const juce::String& text) { return text.getDoubleValue(); };
        slider->updateText();
    }
    helpMark.setText("?", juce::dontSendNotification);
    helpMark.setFont(monoFont(9.0f));
    helpMark.setJustificationType(juce::Justification::centred);
    helpMark.setColour(juce::Label::textColourId, juce::Colour(col::dim));
    setHelp(helpMark, "Hover controls for help");
    surface.addAndMakeVisible(helpMark);
    contextHelpLabel.setBorderSize({});
    contextHelpLabel.setFont(monoFont(8.0f));
    contextHelpLabel.setColour(juce::Label::textColourId, juce::Colour(col::dim).withAlpha(0.8f));
    contextHelpLabel.setJustificationType(juce::Justification::centredLeft);
    contextHelpLabel.setMinimumHorizontalScale(0.8f);
    contextHelpLabel.setInterceptsMouseClicks(false, false);
    contextHelpLabel.setText(defaultHint, juce::dontSendNotification);
    surface.addAndMakeVisible(contextHelpLabel);
    setResizable(true, true);
    setResizeLimits(624, 264, 1560, 660);
    getConstrainer()->setFixedAspectRatio(static_cast<double>(designWidth) / designHeight);
    setSize(designWidth, designHeight);
    updateStatus();
    startTimerHz(15);
}

DistMirrorEditor::~DistMirrorEditor()
{
    stopTimer();
    removeMouseListener(this);
    setLookAndFeel(nullptr);
}

void DistMirrorEditor::resized()
{
    surface.setBounds(0, 0, designWidth, designHeight);
    surface.setTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / designWidth));
    inputGain.setBounds(24, 112, 112, 142);
    threshold.setBounds(180, 112, 112, 142);
    strength.setBounds(336, 112, 112, 142);
    outputGain.setBounds(492, 112, 112, 142);
    mix.setBounds(644, 112, 112, 142);
    singleMode.setBounds(234, 260, 80, 24);
    repeatMode.setBounds(314, 260, 80, 24);
    helpMark.setBounds(748, 306, 16, 18);
    contextHelpLabel.setBounds(20, 306, 718, 18);
}

void DistMirrorEditor::mouseEnter(const juce::MouseEvent& event)
{
    hoveredHelp = nullptr;
    // Text fields and other children inherit their control's description.
    for (auto* component = event.eventComponent; component != nullptr; component = component->getParentComponent())
    {
        if (component->getProperties()["help"].toString().isNotEmpty())
        {
            hoveredHelp = component;
            break;
        }
        if (component == this) break;
    }
    updateStatus();
}

void DistMirrorEditor::mouseExit(const juce::MouseEvent&)
{
    hoveredHelp = nullptr;
    updateStatus();
}

void DistMirrorEditor::updateStatus()
{
    auto text = hoveredHelp != nullptr ? hoveredHelp->getProperties()["help"].toString()
                                       : juce::String(defaultHint);
    if (hoveredHelp == &helpMark)
    {
        const auto sampleRate = effectProcessor.getSampleRate();
        const auto blockSize = effectProcessor.getBlockSize();
        text << "  |  " << juce::String(sampleRate, 0) << " Hz | " << blockSize << " smp";
        if (sampleRate > 0.0) text << " | " << juce::String(blockSize * 1000.0 / sampleRate, 1) << " ms";
        if (audioDeviceName)
        {
            const auto name = audioDeviceName();
            if (name.isNotEmpty()) text << " | " << name;
        }
        text << " | v" << DISTMIRROR_VERSION << " (" << __DATE__ << ")";
    }
    if (contextHelpLabel.getText() != text)
        contextHelpLabel.setText(text, juce::dontSendNotification);
}

void DistMirrorEditor::timerCallback() { updateStatus(); }

void DistMirrorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(col::background));
    g.addTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / designWidth));
    g.setColour(juce::Colour(col::mid));
    drawTracked(g, uiFont(10.0f, true), "DISTORT : MIRROR", 24.0f, 25.0f, 3.0f);
    g.setFont(monoFont(8.0f));
    g.setColour(juce::Colour(col::dim));
    g.drawText("v" DISTMIRROR_VERSION, 670, 11, 86, 20, juce::Justification::centredRight);
    g.setColour(juce::Colour(col::divider).withAlpha(0.6f));
    g.drawHorizontalLine(38, 0.0f, static_cast<float>(designWidth));
    g.drawHorizontalLine(296, 0.0f, static_cast<float>(designWidth));
    g.drawVerticalLine(158, 52.0f, 282.0f);
    g.drawVerticalLine(470, 52.0f, 282.0f);
    g.setColour(juce::Colour(col::heading));
    drawTrackedCentred(g, uiFont(14.0f), "INPUT", 80.0f, 77.0f, 2.6f);
    drawTrackedCentred(g, uiFont(14.0f), "MIRROR", 314.0f, 77.0f, 2.6f);
    drawTrackedCentred(g, uiFont(14.0f), "OUTPUT", 624.0f, 77.0f, 2.6f);
    caption(g, "Gain", 80.0f, 107.0f);
    caption(g, "Threshold", 236.0f, 107.0f);
    caption(g, "Strength", 392.0f, 107.0f);
    caption(g, "Gain", 548.0f, 107.0f);
    caption(g, "Mix", 700.0f, 107.0f);
    g.setFont(monoFont(7.5f));
    g.setColour(juce::Colour(col::dim));
    g.drawText("0 - 8x", 24, 262, 112, 18, juce::Justification::centred);
    g.drawText("0 - 8x", 492, 262, 112, 18, juce::Justification::centred);
    g.drawText("dry / wet", 644, 262, 112, 18, juce::Justification::centred);
}
