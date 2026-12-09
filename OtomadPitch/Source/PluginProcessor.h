#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <vector>

namespace ParamID
{
    constexpr auto root  = "root";   // 素材の元の音程 (MIDIノート番号)
    constexpr auto range = "range";  // 変化させる最大幅 (半音)
    constexpr auto fine  = "fine";   // ファインチューン (cent)
    constexpr auto glide = "glide";  // ポルタメント (ms)
    constexpr auto bend  = "bend";   // ピッチベンド幅 (半音)
    constexpr auto grain = "grain";  // グレインサイズ (ms)
    constexpr auto mix   = "mix";    // ドライ/ウェット
    constexpr auto gate  = "gate";   // ノートが無い間は無音
}

class OtomadPitchProcessor : public juce::AudioProcessor
{
public:
    OtomadPitchProcessor();
    ~OtomadPitchProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Otomad Pitch"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // GUI表示用
    std::atomic<int>   uiNote { -1 };
    std::atomic<float> uiSemitones { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct Params
    {
        float root = 60, range = 18, fine = 0, glideMs = 0, bendRange = 2, mix = 1;
        bool gate = false;
    };

    void render (juce::AudioBuffer<float>& buffer, int start, int end, const Params& p);
    void handleMidi (const juce::MidiMessage& m);
    float computeTargetSemitones (const Params& p) const;

    static float readCubic (const float* b, int mask, float pos) noexcept;

    double sampleRate = 44100.0;

    // 2タップ・クロスフェード式のピッチシフター
    std::array<std::vector<float>, 2> delayLine;
    int delayMask = 0;
    int writePos = 0;
    float phase = 0.0f;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> windowSamples;
    int reportedLatency = -1;

    // MIDI状態
    std::vector<int> heldNotes;
    int   targetNote = -1;     // 最後に押されたノート (離しても保持)
    float bendNorm = 0.0f;     // -1..1

    float curSemitones = 0.0f;
    float curRatio = 1.0f;
    float gateGain = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OtomadPitchProcessor)
};
