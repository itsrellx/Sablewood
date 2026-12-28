#include "Processor.h"
#include "Editor.h"
using namespace juce;

static String describe(int i, float v)
{
    switch (i)
    {
        case sable::TremRate:  return String(sable::tremHz(v), 1) + " Hz";
        case sable::DelayTime: return String(roundToInt(sable::delaySecs(v) * 1000)) + " ms";
        case sable::Low: case sable::High: { const float d = (v - .5f) * 24; return (d > .05f ? "+" : "") + String(d, 1) + " dB"; }
        default: return String(roundToInt(v * 100)) + "%";
    }
}

AudioProcessorValueTreeState::ParameterLayout SablewoodProcessor::layout()
{
    AudioProcessorValueTreeState::ParameterLayout l; StringArray models;
    for (auto* n : sable::modelNames) models.add(n);
    l.add(std::make_unique<AudioParameterChoice>(ParameterID { "model", 1 }, "Instrument", models, 0));
    for (int i = 0; i < sable::numParams; ++i)
        l.add(std::make_unique<AudioParameterFloat>(ParameterID { sable::paramInfo[i].id, 1 }, sable::paramInfo[i].name,
              NormalisableRange<float>(0.f, 1.f), sable::paramInfo[i].def,
              AudioParameterFloatAttributes().withStringFromValueFunction([i](float v, int) { return describe(i, v); })));
    return l;
}

SablewoodProcessor::SablewoodProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "SablewoodKeys", layout())
{
    for (int i = 0; i < sable::numParams; ++i) raw[(size_t) i] = state.getRawParameterValue(sable::paramInfo[i].id);
    rawModel = state.getRawParameterValue("model");
    setCurrentProgram(0);
}

void SablewoodProcessor::prepareToPlay(double sr, int)
{
    for (int i = 0; i < sable::numParams; ++i) engine.target[i] = raw[(size_t) i]->load();
    engine.model = (int) rawModel->load();
    engine.prepare(sr);
}

void SablewoodProcessor::handle(const MidiMessage& m)
{
    if (m.isNoteOn())                 engine.noteOn(m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())           engine.noteOff(m.getNoteNumber());
    else if (m.isSustainPedalOn())    engine.setSustain(true);
    else if (m.isSustainPedalOff())   engine.setSustain(false);
    else if (m.isPitchWheel())        engine.setBend((float) (m.getPitchWheelValue() - 8192) / 8192.f * 2.f);
    else if (m.isAllSoundOff())       engine.reset();
    else if (m.isAllNotesOff())       engine.allNotesOff();
}

void SablewoodProcessor::processBlock(AudioBuffer<float>& buf, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    for (int i = 0; i < sable::numParams; ++i) engine.target[i] = raw[(size_t) i]->load(std::memory_order_relaxed);
    engine.model.store((int) rawModel->load(std::memory_order_relaxed));
    if (buf.getNumChannels() < 2) { buf.clear(); return; }

    { const auto s = fifo.read(fifo.getNumReady());
      s.forEach([this](int i) { auto& e = fifoData[(size_t) i]; if (e.second > 0) engine.noteOn(e.first, e.second); else engine.noteOff(e.first); }); }

    int pos = 0; const int n = buf.getNumSamples();
    auto* L = buf.getWritePointer(0); auto* R = buf.getWritePointer(1);
    for (const auto meta : midi)
    {
        const int at = jlimit(pos, n, meta.samplePosition);
        if (at > pos) { engine.process(L + pos, R + pos, at - pos); pos = at; }
        handle(meta.getMessage());
    }
    if (pos < n) engine.process(L + pos, R + pos, n - pos);
}

void SablewoodProcessor::screenNote(int note, float velocity)
{ const auto s = fifo.write(1); s.forEach([&](int i) { fifoData[(size_t) i] = { note, velocity }; }); }

void SablewoodProcessor::setCurrentProgram(int i)
{
    if (!isPositiveAndBelow(i, getNumPrograms())) return;
    program = i; const auto& p = sable::presets()[(size_t) i]; const auto v = sable::presetValues(p); presetTitle = p.name;
    auto* m = state.getParameter("model"); m->setValueNotifyingHost(m->convertTo0to1((float) p.model));
    for (int k = 0; k < sable::numParams; ++k) state.getParameter(sable::paramInfo[k].id)->setValueNotifyingHost(v[(size_t) k]);
}

std::unique_ptr<XmlElement> SablewoodProcessor::toXml()
{ auto x = state.copyState().createXml(); x->setAttribute("title", presetTitle); x->setAttribute("program", program); return x; }
void SablewoodProcessor::fromXml(const XmlElement& x)
{ if (!x.hasTagName(state.state.getType())) return; state.replaceState(ValueTree::fromXml(x));
  presetTitle = x.getStringAttribute("title", "Untitled"); program = jlimit(0, getNumPrograms() - 1, x.getIntAttribute("program")); }
void SablewoodProcessor::getStateInformation(MemoryBlock& d) { copyXmlToBinary(*toXml(), d); }
void SablewoodProcessor::setStateInformation(const void* d, int n) { if (auto x = getXmlFromBinary(d, n)) fromXml(*x); }

File SablewoodProcessor::userFolder()
{ return File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("Sablewood Keys").getChildFile("Presets"); }
StringArray SablewoodProcessor::userPresets() const
{ StringArray a; for (auto& f : userFolder().findChildFiles(File::findFiles, false, "*.sablewood")) a.add(f.getFileNameWithoutExtension()); a.sortNatural(); return a; }
bool SablewoodProcessor::saveUser(const File& f) { presetTitle = f.getFileNameWithoutExtension(); f.getParentDirectory().createDirectory(); return toXml()->writeTo(f); }
bool SablewoodProcessor::loadUser(const File& f) { auto x = parseXML(f); if (!x) return false; fromXml(*x); presetTitle = f.getFileNameWithoutExtension(); return true; }

AudioProcessorEditor* SablewoodProcessor::createEditor() { return new SablewoodEditor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SablewoodProcessor(); }
