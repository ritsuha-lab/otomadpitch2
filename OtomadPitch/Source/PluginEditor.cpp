#include "PluginEditor.h"

using namespace juce;

OtomadPitchEditor::OtomadPitchEditor (OtomadPitchProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    addKnob (knobs[0], "Root Note",  ParamID::root);
    addKnob (knobs[1], "Range +/- st", ParamID::range);
    addKnob (knobs[2], "Fine (cent)", ParamID::fine);
    addKnob (knobs[3], "Glide (ms)", ParamID::glide);
    addKnob (knobs[4], "Bend +/- st", ParamID::bend);
    addKnob (knobs[5], "Grain (ms)", ParamID::grain);
    addKnob (knobs[6], "Mix",        ParamID::mix);

    // ルートはノート名で表示 (C4 = 60)
    knobs[0].slider.textFromValueFunction = [] (double v)
    {
        return MidiMessage::getMidiNoteName ((int) v, true, true, 4) + "  (" + String ((int) v) + ")";
    };
    knobs[0].slider.setTextBoxIsEditable (false);
    knobs[0].slider.updateText();

    addAndMakeVisible (gateButton);
    gateAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ParamID::gate, gateButton);

    status.setJustificationType (Justification::centred);
    status.setFont (FontOptions (16.0f, Font::bold));
    addAndMakeVisible (status);

    setSize (640, 330);
    startTimerHz (20);
}

void OtomadPitchEditor::addKnob (Knob& k, const String& name, const char* paramID)
{
    addAndMakeVisible (k.slider);
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 90, 20);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.attachToComponent (&k.slider, false);
    addAndMakeVisible (k.label);
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, paramID, k.slider);
}

void OtomadPitchEditor::paint (Graphics& g)
{
    g.fillAll (Colour (0xff20232b));
    g.setColour (Colours::white);
    g.setFont (FontOptions (22.0f, Font::bold));
    g.drawText ("Otomad Pitch", 16, 8, 300, 30, Justification::left);
    g.setColour (Colours::grey);
    g.setFont (FontOptions (12.0f));
    g.drawText ("MIDI note -> pitch of incoming audio", 16, 34, 400, 16, Justification::left);
}

void OtomadPitchEditor::resized()
{
    auto area = getLocalBounds().reduced (12);
    area.removeFromTop (46);
    status.setBounds (area.removeFromTop (28));
    gateButton.setBounds (area.removeFromBottom (28).withSizeKeepingCentre (260, 28));
    area.removeFromTop (24);   // ラベル分

    const int w = area.getWidth() / 7;
    for (auto& k : knobs)
        k.slider.setBounds (area.removeFromLeft (w).reduced (4));
}

void OtomadPitchEditor::timerCallback()
{
    const int note = processor.uiNote.load();
    const float semi = processor.uiSemitones.load();
    String t = note < 0 ? "Note: -" : "Note: " + MidiMessage::getMidiNoteName (note, true, true, 4);
    t << "     Shift: " << String (semi, 2) << " st";
    status.setText (t, dontSendNotification);
}
