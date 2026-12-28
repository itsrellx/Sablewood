#pragma once
#include "Engine.h"
#include <utility>
namespace sable
{
struct Preset { const char* category; const char* name; Model model; std::vector<std::pair<Param, float>> set; };

// Anything not listed takes its default from paramInfo.
inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list = {
    // ---- Acoustic
    {"Acoustic","Main Hall Grand",   ConcertGrand,{{ReverbMix,.26f},{ReverbSize,.62f}}},
    {"Acoustic","Close Studio Grand",ConcertGrand,{{ReverbMix,.08f},{ReverbSize,.2f},{Width,.85f},{Mechanics,.5f}}},
    {"Acoustic","Bright Pop Grand",  ConcertGrand,{{Tone,.72f},{High,.6f},{Low,.42f},{Dynamics,.35f},{ReverbMix,.14f}}},
    {"Acoustic","Lamplight Grand",   WarmGrand,   {{Tone,.45f},{ReverbMix,.24f},{ReverbTone,.35f}}},
    {"Acoustic","Ballad Grand",      WarmGrand,   {{Tone,.6f},{Decay,.6f},{ReverbMix,.34f},{ReverbSize,.68f},{Resonance,.6f}}},
    {"Acoustic","Parlour Upright",   Upright,     {{ReverbMix,.13f},{ReverbSize,.25f}}},
    {"Acoustic","Rehearsal Room",    Upright,     {{Detune,.6f},{Mechanics,.65f},{ReverbMix,.22f},{ReverbSize,.3f},{ReverbTone,.7f},{High,.45f}}},
    {"Acoustic","Saloon Tack",       TackPiano,   {{Detune,.45f},{ReverbMix,.15f},{ReverbSize,.25f}}},
    {"Acoustic","Dusty 78",          Upright,     {{Low,.2f},{High,.22f},{Drive,.42f},{Width,.1f},{Detune,.55f},{ReverbMix,.12f},{Tone,.6f}}},
    // ---- Felt & intimate
    {"Felt","Midnight Felt",         FeltPiano,   {{ReverbMix,.24f},{ReverbSize,.5f},{ReverbTone,.35f}}},
    {"Felt","Close Enough to Breathe",FeltPiano,  {{Mechanics,.85f},{ReverbMix,.1f},{ReverbSize,.2f},{Low,.58f}}},
    {"Felt","Snowed In",             FeltPiano,   {{Tone,.4f},{ReverbMix,.55f},{ReverbSize,.8f},{ReverbTone,.4f},{Pad,.18f},{PadTone,.2f}}},
    {"Felt","Worn Tape Felt",        FeltPiano,   {{Tone,.58f},{Chorus,.3f},{Drive,.24f},{High,.36f},{ReverbMix,.2f},{Detune,.6f}}},
    // ---- Electric
    {"Electric","Suitcase Tines",    TineEP,      {{TremDepth,.45f},{TremRate,.62f},{Width,1.f},{ReverbMix,.12f}}},
    {"Electric","Clean Tines",       TineEP,      {{Tone,.42f},{ReverbMix,.16f}}},
    {"Electric","Barking Tines",     TineEP,      {{Tone,.72f},{Drive,.38f},{Low,.55f},{ReverbMix,.1f}}},
    {"Electric","Phased Tines",      TineEP,      {{Phaser,.7f},{Tone,.5f},{ReverbMix,.16f},{Drive,.12f}}},
    {"Electric","Sunday Chorus Tines",TineEP,     {{Chorus,.6f},{Tone,.48f},{ReverbMix,.28f},{ReverbSize,.6f}}},
    {"Electric","Roadhouse Reed",    ReedEP,      {{TremDepth,.4f},{TremRate,.8f},{Width,.15f},{Drive,.22f},{ReverbMix,.1f}}},
    {"Electric","Soft Reed",         ReedEP,      {{Tone,.32f},{ReverbMix,.2f}}},
    {"Electric","Growling Reed",     ReedEP,      {{Tone,.7f},{Drive,.55f},{High,.42f},{ReverbMix,.12f},{ReverbSize,.25f}}},
    {"Electric","Stage Electric Grand",ElectricGrand,{{Chorus,.35f},{ReverbMix,.16f},{Tone,.6f}}},
    // ---- Digital
    {"Digital","Glass Ballad EP",    DigitalEP,   {{Chorus,.45f},{ReverbMix,.34f},{ReverbSize,.62f}}},
    {"Digital","Crystal Layer",      DigitalEP,   {{Tone,.62f},{Pad,.45f},{PadTone,.45f},{ReverbMix,.38f},{ReverbSize,.65f},{Chorus,.35f}}},
    {"Digital","Neon Keys",          DigitalEP,   {{Tone,.75f},{Phaser,.35f},{DelayMix,.25f},{DelayTime,.62f},{ReverbMix,.2f}}},
    // ---- Plucked
    {"Plucked","Funk Clavi",         Clavi,       {{ReverbMix,.05f},{Drive,.18f},{Width,.2f}}},
    {"Plucked","Swept Clavi",        Clavi,       {{Phaser,.8f},{Drive,.32f},{ReverbMix,.08f},{Tone,.6f}}},
    {"Plucked","Muted Clavi",        Clavi,       {{Tone,.2f},{Decay,.2f},{High,.4f},{ReverbMix,.08f}}},
    {"Plucked","Double Manual",      Harpsichord, {{ReverbMix,.28f},{ReverbSize,.55f}}},
    {"Plucked","Kalimba Porch",      Kalimba,     {{Mechanics,.6f},{ReverbMix,.2f},{ReverbSize,.35f}}},
    // ---- Bells & toys
    {"Bells","Blue Vibes",           Vibraphone,  {{TremDepth,.5f},{TremRate,.62f},{Width,.3f},{ReverbMix,.24f},{ReverbSize,.5f}}},
    {"Bells","Still Vibes",          Vibraphone,  {{ReverbMix,.32f},{ReverbSize,.65f},{Tone,.4f}}},
    {"Bells","Celesta Night",        Celesta,     {{ReverbMix,.36f},{ReverbSize,.62f}}},
    {"Bells","Wound-Up Music Box",   MusicBox,    {{Mechanics,.7f},{Detune,.6f},{ReverbMix,.24f}}},
    {"Bells","Playroom Piano",       ToyPiano,    {{ReverbMix,.14f},{ReverbSize,.25f}}},
    // ---- Hybrid & cinematic
    {"Cinematic","Grand and Strings",ConcertGrand,{{Pad,.5f},{PadTone,.45f},{ReverbMix,.36f},{ReverbSize,.68f},{Release,.45f}}},
    {"Cinematic","Distant Lighthouse",WarmGrand,  {{Tone,.35f},{ReverbMix,.8f},{ReverbSize,.92f},{ReverbTone,.35f},{DelayMix,.3f},{DelayTime,.7f},{Resonance,.8f}}},
    {"Cinematic","Frozen Tines",     TineEP,      {{Pad,.35f},{PadTone,.3f},{DelayMix,.35f},{DelayTime,.68f},{DelayFeedback,.55f},{ReverbMix,.5f},{ReverbSize,.82f}}},
    {"Cinematic","Echo Box",         MusicBox,    {{DelayMix,.5f},{DelayTime,.58f},{DelayFeedback,.6f},{ReverbMix,.45f},{ReverbSize,.75f},{High,.4f}}},
    {"Cinematic","Submerged",        FeltPiano,   {{High,.2f},{Low,.6f},{Chorus,.55f},{ReverbMix,.6f},{ReverbSize,.85f},{ReverbTone,.25f},{Pad,.3f},{PadTone,.12f}}},
    };
    return list;
}
inline std::array<float, numParams> presetValues(const Preset& pr)
{ std::array<float, numParams> v{}; for (int i = 0; i < numParams; ++i) v[(size_t) i] = paramInfo[i].def; for (auto& s : pr.set) v[(size_t) s.first] = s.second; return v; }
}
