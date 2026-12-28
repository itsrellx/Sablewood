#pragma once
#include "Processor.h"

struct SableLook : juce::LookAndFeel_V4
{
    SableLook();
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
};

// The harp: one string per key, moving with the sound the engine is actually making.
struct Harp : juce::Component
{ explicit Harp(SablewoodProcessor& p) : proc(p) { setInterceptsMouseClicks(false, false); } void paint(juce::Graphics&) override; void tick(); SablewoodProcessor& proc; float amp[88]{}, phase = 0; };

struct Keys : juce::Component
{
    explicit Keys(SablewoodProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent& e) override { play(e); }
    void mouseDrag(const juce::MouseEvent& e) override { play(e); }
    void mouseUp(const juce::MouseEvent&) override { stop(); }
    juce::Rectangle<float> keyRect(int note) const; int noteAt(juce::Point<float>) const;
    void play(const juce::MouseEvent&); void stop();
    SablewoodProcessor& proc; int held = -1;
};

class SablewoodEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ListBoxModel
{
public:
    explicit SablewoodEditor(SablewoodProcessor&);
    ~SablewoodEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    struct Row { juce::String text; int preset = -1; bool header = false, user = false; };
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    void timerCallback() override;
    int getNumRows() override { return rows.size(); }
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
    void listBoxItemClicked(int r, const juce::MouseEvent&) override { choose(r); }
    void returnKeyPressed(int r) override { choose(r); }
    void choose(int); void rebuild(); void step(int); void save();

    SablewoodProcessor& proc; SableLook look;
    juce::Component canvas; // everything lives here at a fixed size and is scaled as one
    juce::Array<Row> rows; juce::ListBox list { "Presets", this };
    Harp harp; Keys keys; juce::ComboBox model; juce::TextButton prev { "<" }, next { ">" }, saveBtn { "Save" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modelA;
    std::array<Knob, sable::numParams> knobs;
    std::unique_ptr<juce::FileChooser> chooser; juce::String shown;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SablewoodEditor)
};
