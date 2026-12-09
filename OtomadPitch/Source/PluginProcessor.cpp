#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout OtomadPitchProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamID::root, 1 }, "Root Note", 0, 127, 60));
    // 既定 ±18半音 = 合計3オクターブ
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamID::range, 1 }, "Range", 1, 36, 18));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::fine, 1 }, "Fine",
                    NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::glide, 1 }, "Glide",
                    NormalisableRange<float> (0.0f, 500.0f, 0.1f, 0.5f), 0.0f));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamID::bend, 1 }, "Bend Range", 0, 24, 2));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::grain, 1 }, "Grain",
                    NormalisableRange<float> (10.0f, 120.0f, 0.1f), 40.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamID::mix, 1 }, "Mix",
                    NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamID::gate, 1 }, "Gate", false));
    return layout;
}

OtomadPitchProcessor::OtomadPitchProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  AudioChannelSet::stereo(), true)
                        .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    heldNotes.reserve (256);
}

bool OtomadPitchProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo())
           && out == l.getMainInputChannelSet();
}

void OtomadPitchProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    const int size = nextPowerOfTwo ((int) (sr * 0.15) + 16);
    for (auto& d : delayLine)
        d.assign ((size_t) size, 0.0f);
    delayMask = size - 1;
    writePos = 0;
    phase = 0.0f;

    const float grainMs = apvts.getRawParameterValue (ParamID::grain)->load();
    windowSamples.reset (sr, 0.05);
    windowSamples.setCurrentAndTargetValue (grainMs * 0.001f * (float) sr);

    curSemitones = 0.0f;
    curRatio = 1.0f;
    gateGain = 0.0f;
    heldNotes.clear();
    targetNote = -1;
    bendNorm = 0.0f;
    reportedLatency = -1;
}

float OtomadPitchProcessor::readCubic (const float* b, int mask, float pos) noexcept
{
    const int i = (int) std::floor (pos);
    const float f = pos - (float) i;
    const float y0 = b[(i - 1) & mask];
    const float y1 = b[i & mask];
    const float y2 = b[(i + 1) & mask];
    const float y3 = b[(i + 2) & mask];
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}

void OtomadPitchProcessor::handleMidi (const MidiMessage& m)
{
    auto removeNote = [this] (int n)
    {
        heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), n), heldNotes.end());
    };

    if (m.isNoteOn())
    {
        removeNote (m.getNoteNumber());
        heldNotes.push_back (m.getNoteNumber());
        targetNote = m.getNoteNumber();
    }
    else if (m.isNoteOff())
    {
        removeNote (m.getNoteNumber());
        if (! heldNotes.empty())
            targetNote = heldNotes.back();     // 後着優先
    }
    else if (m.isPitchWheel())
    {
        bendNorm = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        heldNotes.clear();
    }
}

float OtomadPitchProcessor::computeTargetSemitones (const Params& p) const
{
    float semi = 0.0f;
    if (targetNote >= 0)
        semi = jlimit (-p.range, p.range, (float) targetNote - p.root);
    return semi + p.fine * 0.01f + bendNorm * p.bendRange;
}

void OtomadPitchProcessor::render (AudioBuffer<float>& buffer, int start, int end, const Params& p)
{
    const int numCh = jmin (buffer.getNumChannels(), 2);
    const float target = computeTargetSemitones (p);
    const float glideCoef = p.glideMs <= 0.01f ? 1.0f
                          : 1.0f - std::exp (-1.0f / (p.glideMs * 0.001f * (float) sampleRate));
    const float gateCoef = 1.0f - std::exp (-1.0f / (0.003f * (float) sampleRate));
    const float gateTarget = (! p.gate || ! heldNotes.empty()) ? 1.0f : 0.0f;

    for (int i = start; i < end; ++i)
    {
        // ポルタメント
        if (std::abs (target - curSemitones) > 1.0e-4f)
        {
            curSemitones += (target - curSemitones) * glideCoef;
            curRatio = std::pow (2.0f, curSemitones / 12.0f);
        }
        else if (curSemitones != target)
        {
            curSemitones = target;
            curRatio = std::pow (2.0f, curSemitones / 12.0f);
        }

        gateGain += (gateTarget - gateGain) * gateCoef;

        const float W = windowSamples.getNextValue();
        const float phaseB = phase >= 0.5f ? phase - 0.5f : phase + 0.5f;
        const float sA = std::sin (MathConstants<float>::pi * phase);
        const float sB = std::sin (MathConstants<float>::pi * phaseB);
        const float gA = sA * sA, gB = sB * sB;                 // gA + gB = 1
        const float dA = phase * W + 2.0f, dB = phaseB * W + 2.0f;
        const float dDry = 0.5f * W + 2.0f;                     // レイテンシ補償したドライ

        for (int ch = 0; ch < numCh; ++ch)
        {
            float* data = buffer.getWritePointer (ch);
            float* line = delayLine[(size_t) ch].data();
            line[writePos] = data[i];

            const float fw = (float) writePos;
            const float wet = gA * readCubic (line, delayMask, fw - dA)
                            + gB * readCubic (line, delayMask, fw - dB);
            const float dry = readCubic (line, delayMask, fw - dDry);
            data[i] = (dry * (1.0f - p.mix) + wet * p.mix) * gateGain;
        }

        writePos = (writePos + 1) & delayMask;

        phase += (1.0f - curRatio) / W;
        phase -= std::floor (phase);
    }
}

void OtomadPitchProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    Params p;
    p.root      = apvts.getRawParameterValue (ParamID::root)->load();
    p.range     = apvts.getRawParameterValue (ParamID::range)->load();
    p.fine      = apvts.getRawParameterValue (ParamID::fine)->load();
    p.glideMs   = apvts.getRawParameterValue (ParamID::glide)->load();
    p.bendRange = apvts.getRawParameterValue (ParamID::bend)->load();
    p.mix       = apvts.getRawParameterValue (ParamID::mix)->load();
    p.gate      = apvts.getRawParameterValue (ParamID::gate)->load() > 0.5f;

    const float grainSamples = apvts.getRawParameterValue (ParamID::grain)->load() * 0.001f * (float) sampleRate;
    windowSamples.setTargetValue (grainSamples);

    const int latency = roundToInt (0.5f * grainSamples + 2.0f);
    if (latency != reportedLatency)
    {
        reportedLatency = latency;
        setLatencySamples (latency);   // DAWが自動で遅延補償する
    }

    int pos = 0;
    for (const auto meta : midi)
    {
        const int evPos = jlimit (0, numSamples, meta.samplePosition);
        if (evPos > pos) { render (buffer, pos, evPos, p); pos = evPos; }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples)
        render (buffer, pos, numSamples, p);

    midi.clear();
    uiNote.store (heldNotes.empty() ? -1 : heldNotes.back());
    uiSemitones.store (curSemitones);
}

AudioProcessorEditor* OtomadPitchProcessor::createEditor()
{
    return new OtomadPitchEditor (*this);
}

void OtomadPitchProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void OtomadPitchProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OtomadPitchProcessor();
}
