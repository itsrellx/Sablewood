#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Presets.h"

class SablewoodProcessor : public juce::AudioProcessor
{
public:
    SablewoodProcessor();
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Sablewood Keys"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return (int) sable::presets().size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int i) override { return juce::isPositiveAndBelow(i, getNumPrograms()) ? sable::presets()[(size_t) i].name : ""; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    static juce::File userFolder();
    juce::StringArray userPresets() const;
    bool saveUser(const juce::File&);
    bool loadUser(const juce::File&);
    juce::String title() const { return presetTitle; }

    juce::AudioProcessorValueTreeState state;
    sable::Engine engine;
    // clicks on the on-screen keyboard, handed to the audio thread
    void screenNote(int note, float velocity);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    std::unique_ptr<juce::XmlElement> toXml();
    void fromXml(const juce::XmlElement&);
    void handle(const juce::MidiMessage&);
    std::array<std::atomic<float>*, sable::numParams> raw {};
    std::atomic<float>* rawModel = nullptr;
    juce::AbstractFifo fifo { 128 }; std::array<std::pair<int, float>, 128> fifoData {};
    int program = 0; juce::String presetTitle;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SablewoodProcessor)
};
