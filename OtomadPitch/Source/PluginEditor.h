#pragma once
#include "PluginProcessor.h"

class OtomadPitchEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit OtomadPitchEditor (OtomadPitchProcessor&);
    ~OtomadPitchEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void addKnob (Knob&, const juce::String& name, const char* paramID);
    void timerCallback() override;

    OtomadPitchProcessor& processor;
    std::array<Knob, 7> knobs;
    juce::ToggleButton gateButton { "Gate (no note = silent)" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> gateAttachment;
    juce::Label status;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OtomadPitchEditor)
};
