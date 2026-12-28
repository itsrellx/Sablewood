// Sablewood Keys - sound engine. Plain C++17, no dependencies, no samples.
// Every note is computed: strings, bars and rods are banks of decaying modes;
// the electric pianos push those modes through a modelled pickup.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace sable
{
constexpr float kPi = 3.14159265358979f;

enum Model { ConcertGrand, WarmGrand, Upright, FeltPiano, TackPiano, ElectricGrand,
             TineEP, ReedEP, DigitalEP, Clavi, Harpsichord,
             Vibraphone, Celesta, MusicBox, ToyPiano, Kalimba, numModels };

inline const char* const modelNames[numModels] = {
    "Concert Grand", "Warm Grand", "Upright", "Felt Piano", "Tack Piano", "Electric Grand",
    "Tine Electric", "Reed Electric", "Digital Electric", "Clavi", "Harpsichord",
    "Vibraphone", "Celesta", "Music Box", "Toy Piano", "Kalimba" };

enum Param { Tone, Dynamics, Decay, Release, Mechanics, Resonance, Detune, Width,
             Pad, PadTone, Drive, Low, High, TremDepth, TremRate, Chorus,
             Phaser, DelayMix, DelayTime, DelayFeedback, ReverbMix, ReverbSize, ReverbTone, Volume,
             numParams };

struct ParamInfo { const char* id; const char* name; float def; };
inline const ParamInfo paramInfo[numParams] = {
    {"tone","Tone",.5f}, {"dynamics","Dynamics",.5f}, {"decay","Decay",.5f}, {"release","Release",.3f},
    {"mechanics","Mechanics",.35f}, {"resonance","Resonance",.4f}, {"detune","Detune",.3f}, {"width","Width",.7f},
    {"pad","Pad",0.f}, {"padtone","Pad Tone",.4f}, {"drive","Drive",0.f}, {"low","Low",.5f},
    {"high","High",.5f}, {"tremdepth","Tremolo",0.f}, {"tremrate","Trem Rate",.45f}, {"chorus","Chorus",0.f},
    {"phaser","Phaser",0.f}, {"delaymix","Delay",0.f}, {"delaytime","Time",.45f}, {"delayfb","Feedback",.35f},
    {"reverbmix","Reverb",.2f}, {"reverbsize","Size",.45f}, {"reverbtone","Rev Tone",.5f}, {"volume","Volume",.7f} };

inline float tremHz(float v)    { return 0.4f * std::pow(25.f, v); }      // 0.4 .. 10 Hz
inline float delaySecs(float v) { return 0.06f * std::pow(16.6f, v); }    // 60 ms .. 1 s

struct Rng { uint32_t s = 0x9E3779B9u;
    float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.f / 16777216.f); }
    float bi()  { return uni() * 2.f - 1.f; } };

// Repeatable per-note "manufacturing tolerance": the same key always has the same quirks.
inline float quirk(int a, int b)
{ uint32_t h = (uint32_t) a * 374761393u + (uint32_t) b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u;
  return (float) ((h ^ (h >> 16)) & 0xffff) / 32767.5f - 1.f; }

constexpr int kChunk = 64, kLanes = 8, kMaxModes = 136;

struct Voice
{
    // Mode bank: each mode is a decaying rotation. Laid out in lanes of 8 so compilers vectorise it.
    alignas(32) float x[kMaxModes], y[kMaxModes], c[kMaxModes], s[kMaxModes], gl[kMaxModes], gr[kMaxModes];
    float w[kMaxModes], sig[kMaxModes], damp[kMaxModes];   // rad/s, 1/s, extra 1/s when damped
    int nModes = 0, liveGroups = 0;
    int note = -1, model = 0;
    bool active = false, keyDown = false, damped = false, choked = false;
    uint64_t age = 0;
    float level = 0, f0 = 440, vel = 0;
    float att = 0, attC = 0;
    float nEnv = 0, nDec = 0, nLp = 0, nHp = 0, nA = 0, nB = 0;  // hammer noise
    // pickup
    float drive = 0, offs = 0, last = 0, pickGain = 0, panL = 1, panR = 1;
    // fm
    float ph[4]{}, fmE1 = 0, fmE2 = 0, fmI1 = 0, fmI2 = 0, fmD1 = 1, fmD2 = 1, fmDI1 = 1, fmDI2 = 1;
    // pad
    float pp[4]{}, padEnv = 0, padT = 0, padL1 = 0, padL2 = 0, padR1 = 0, padR2 = 0;

    void add(float freq, float t60, float ampL, float ampR, float phase, float dampT60, float fs)
    {
        if (nModes >= kMaxModes || freq > 0.44f * fs || freq > 17000.f || freq < 15.f) return;
        const int i = nModes++;
        w[i] = 2 * kPi * freq; sig[i] = 6.91f / std::max(t60, .01f); damp[i] = 6.91f / std::max(dampT60, .01f);
        x[i] = std::cos(phase); y[i] = std::sin(phase); gl[i] = ampL; gr[i] = ampR;
    }
    void setCoeffs(float fs, float bend, int from = 0)
    {
        for (int i = from; i < nModes; ++i)
        {
            const float r = std::exp(-(sig[i] + (damped ? damp[i] : 0.f) + (choked ? 25.f : 0.f)) / fs);
            const float a = std::min(w[i] * bend / fs, 3.0f);
            c[i] = r * std::cos(a); s[i] = r * std::sin(a);
        }
    }
    void finish(float fs, float bend)
    {
        while (nModes % kLanes) { const int i = nModes++; x[i]=y[i]=gl[i]=gr[i]=0; w[i]=1; sig[i]=100; damp[i]=0; }
        liveGroups = nModes / kLanes; setCoeffs(fs, bend);
    }
};

// ---------------------------------------------------------------- effects
struct DelayLine
{
    std::vector<float> b; int m = 0, wp = 0;
    void init(int n) { int s = 1; while (s < n + 4) s <<= 1; b.assign((size_t) s, 0.f); m = s - 1; wp = 0; }
    void push(float v) { b[(size_t) wp] = v; wp = (wp + 1) & m; }
    float at(int d) const { return b[(size_t) ((wp - d) & m)]; }
    float frac(float d) const { const int i = (int) d; const float f = d - (float) i; return at(i) * (1 - f) + at(i + 1) * f; }
};

struct Shelf   // one-pole split shelving
{ float zl[2]{}, zh[2]{}, kl = 0, kh = 0;
  void init(float fs) { kl = 1 - std::exp(-2*kPi*220.f/fs); kh = 1 - std::exp(-2*kPi*2800.f/fs); zl[0]=zl[1]=zh[0]=zh[1]=0; }
  float run(int ch, float v, float gLow, float gHigh)
  { zl[ch] += kl * (v - zl[ch]); zh[ch] += kh * (v - zh[ch]);
    return v + (gLow - 1) * zl[ch] + (gHigh - 1) * (v - zh[ch]); } };

struct Reverb   // 8-line feedback network with input diffusion
{
    DelayLine d[8], ap[4], pre; float lp[8]{}, len[8]{}, ph = 0, fs = 48000; int apLen[4]{};
    void init(float sr)
    {
        fs = sr; const float ms[8] = {31.7f,37.3f,41.9f,47.1f,53.3f,59.9f,67.1f,73.9f}; const float am[4] = {4.7f,7.9f,11.3f,16.1f};
        for (int i = 0; i < 8; ++i) { d[i].init((int) (ms[i]*.001f*2.2f*sr) + 64); len[i] = ms[i]*.001f*sr; lp[i] = 0; }
        for (int i = 0; i < 4; ++i) { apLen[i] = (int) (am[i]*.001f*sr); ap[i].init(apLen[i] + 4); }
        pre.init((int) (.1f*sr));
    }
    void run(float inL, float inR, float& oL, float& oR, float size, float tone)
    {
        float v = (inL + inR) * .5f;
        pre.push(v); v = pre.frac((.004f + .035f * size) * fs);
        for (int i = 0; i < 4; ++i) { const float z = ap[i].at(apLen[i]); const float t = v - .62f * z; ap[i].push(t); v = z + .62f * t; }
        const float scale = .7f + 1.3f * size, rt = .5f * std::pow(18.f, size);
        const float k = .08f + .85f * tone * tone;
        ph += .55f / fs; if (ph >= 1) ph -= 1;
        float o[8], sum = 0;
        for (int i = 0; i < 8; ++i)
        {
            const float tri = std::fabs(2 * (ph + i * .125f - std::floor(ph + i * .125f)) - 1);
            const float dl = len[i] * scale + tri * 9.f;
            lp[i] += k * (d[i].frac(dl) - lp[i]);
            o[i] = lp[i] * std::exp(-6.91f * dl / (fs * rt)); sum += o[i];
        }
        for (int i = 0; i < 8; ++i) d[i].push(o[i] - .25f * sum + ((i & 1) ? -v : v) * .5f + ((i & 2) ? inL : inR) * .06f);
        oL = (o[0] - o[2] + o[4] - o[6] + .4f * (o[1] + o[5])) * .55f;
        oR = (o[1] - o[3] + o[5] - o[7] + .4f * (o[2] + o[6])) * .55f;
    }
};

// ---------------------------------------------------------------- engine
class Engine
{
public:
    static constexpr int kVoices = 56;
    float target[numParams];
    std::atomic<int> model { 0 };
    std::array<std::atomic<float>, 128> meters {};   // per-note level, read by the interface

    Engine() { for (int i = 0; i < numParams; ++i) target[i] = p[i] = paramInfo[i].def; }

    void prepare(double sr)
    {
        fs = (float) sr;
        for (int i = 0; i < numParams; ++i) p[i] = target[i];
        for (int i = 0; i < 12; ++i) { sym[i].init((int) (fs / 30.f)); symZ[i] = 0; }
        chor.init((int) (.05f * fs)); dl[0].init((int) (1.1f * fs)); dl[1].init((int) (1.1f * fs));
        rev.init(fs); shelf.init(fs);
        dlyT = delaySecs(p[DelayTime]) * fs;
        reset();
    }
    void reset()
    {
        for (auto& v : voices) { v.active = false; v.note = -1; }
        for (auto& m : meters) m.store(0.f, std::memory_order_relaxed);
        for (auto& l : sym) std::fill(l.b.begin(), l.b.end(), 0.f);
        for (auto* l : { &chor, &dl[0], &dl[1], &rev.pre }) std::fill(l->b.begin(), l->b.end(), 0.f);
        for (auto& l : rev.d)  std::fill(l.b.begin(), l.b.end(), 0.f);
        for (auto& l : rev.ap) std::fill(l.b.begin(), l.b.end(), 0.f);
        for (float& z : rev.lp) z = 0;
        std::memset(apz, 0, sizeof apz); std::memset(dc, 0, sizeof dc); std::memset(dlpz, 0, sizeof dlpz);
        sustain = false; symGain = 0; limEnv = 0; bend = 1;
    }

    void noteOn(int note, float vel)
    {
        if (vel <= 0) { noteOff(note); return; }
        note = std::clamp(note, 12, 115);
        for (auto& v : voices)
            if (v.active && v.note == note && !v.choked) { v.choked = true; v.keyDown = false; v.setCoeffs(fs, bend); }
        Voice* t = nullptr;
        for (auto& v : voices) if (!v.active) { t = &v; break; }
        if (!t) { t = &voices[0]; for (auto& v : voices) if (v.level * (v.keyDown ? 4.f : 1.f) < t->level * (t->keyDown ? 4.f : 1.f)) t = &v; }
        start(*t, note, vel);
    }
    void noteOff(int note)
    {
        note = std::clamp(note, 12, 115);
        for (auto& v : voices) if (v.active && v.note == note && v.keyDown) { v.keyDown = false; if (!sustain) dampen(v); }
    }
    void setSustain(bool on)
    { sustain = on; if (!on) for (auto& v : voices) if (v.active && !v.keyDown && !v.damped) dampen(v); }
    void setBend(float semis)
    { bend = std::pow(2.f, semis / 12.f); for (auto& v : voices) if (v.active) v.setCoeffs(fs, bend); }
    void allNotesOff() { sustain = false; for (auto& v : voices) if (v.active) { v.keyDown = false; dampen(v); } }
    int activeVoices() const { int n = 0; for (auto& v : voices) n += v.active; return n; }

    void process(float* L, float* R, int n)
    { while (n > 0) { const int k = std::min(n, kChunk); chunk(L, R, k); L += k; R += k; n -= k; } }

private:
    float fs = 48000, p[numParams], bend = 1;
    std::array<Voice, kVoices> voices;
    bool sustain = false; uint64_t clock = 0; Rng rng;
    DelayLine sym[12], chor, dl[2]; float symZ[12]{}, symGain = 0;
    Reverb rev; Shelf shelf;
    float tremPh = 0, chPh = 0, phPh = 0, apz[2][6]{}, dc[2][2]{}, dlyT = 1000, dlpz[2]{}, limEnv = 0;

    static float hz(float note) { return 440.f * std::pow(2.f, (note - 69.f) / 12.f); }

    void dampen(Voice& v)
    {
        if (v.damped) return;
        const bool acoustic = v.model <= ElectricGrand;
        if ((acoustic && v.note > 90) || v.model == MusicBox || v.model == Kalimba) return;  // these have no dampers
        v.damped = true; v.setCoeffs(fs, bend);
        const float m = p[Mechanics];
        if (m > .02f && (acoustic || v.model == Clavi || v.model == Harpsichord))
        { v.nEnv = std::max(v.nEnv, .012f * m * (v.model == Clavi ? 3.f : 1.5f)); v.nDec = std::exp(-1.f / (.02f * fs)); }
    }

    // Soundboard colouring: a fixed, irregular response shared by all notes. Slightly different per ear.
    static float board(float f, float depthDb, int seed, float ear)
    {
        const float o = std::log2(f / 55.f);
        const float q = std::sin(o * 5.1f + seed + ear * .5f) * .45f + std::sin(o * 11.7f + seed * 2.3f + ear * 1.3f) * .35f
                      + std::sin(o * 23.9f + seed * 1.7f + ear * 2.4f) * .3f;
        return std::pow(10.f, q * depthDb / 20.f);
    }

    struct Strings { float hard, inharm, strike, decay, detune, boardDb; int seed; float lowCut, thump, noise, prompt, gain; };

    void makeStrings(Voice& v, const Strings& S, float vel, float f0, float amp)
    {
        const int k = v.note; const float key = (float) k;
        const float B = S.inharm * (6e-5f * std::exp(.0925f * (key - 30.f)) + 1.6e-4f * std::exp(-.1f * (key - 21.f)));
        const float tone = std::pow(2.f, (p[Tone] - .5f) * 3.f);
        const float fc = 820.f * S.hard * tone * std::pow(2.f, (key - 60.f) / 21.f) * (.55f + 1.8f * std::pow(vel, 1.5f));
        const float dk = S.decay * std::pow(4.f, (p[Decay] - .5f) * 2.f);
        const float t1 = 20.f * std::pow(2.f, -(key - 36.f) / 23.f) * dk;
        amp *= std::pow(2.f, std::clamp((key - 58.f) / 21.f, -.75f, 2.2f));
        const float damperT = (.10f + .22f * std::exp(-(key - 21.f) * .035f)) * std::pow(12.f, p[Release] - .3f);
        const float cents = S.detune * (.3f + 2.4f * p[Detune]);
        const float pan = (key - 62.f) / 60.f * p[Width];
        const float th = (std::clamp(pan, -.8f, .8f) + 1) * kPi * .25f, pl = std::cos(th) * 1.414f, pr = std::sin(th) * 1.414f;
        const float ear = 1.9f * p[Width];
        const float d1 = std::pow(2.f, cents * (1 + .4f * quirk(k, 1)) / 1200.f), d2 = std::pow(2.f, -cents * (1 + .4f * quirk(k, 2)) / 1200.f);

        const int doubles = key < 36 ? 26 : 22;
        for (int n = 1; n <= 72; ++n)
        {
            const float f = n * f0 * std::sqrt((1 + B * n * n) / (1 + B));
            if (f > 15000.f || v.nModes > kMaxModes - 24) break;
            const float r = f / fc;
            const float hammer = 1.f / std::pow(1 + r * r, 1.05f);
            const float comb = std::fabs(std::sin(n * kPi * S.strike)) + .06f;
            const float lc = f * f / (f * f + S.lowCut * S.lowCut);
            const float a = amp * hammer * comb * lc * (1 + .22f * quirk(k * 97 + n, 3)) / std::pow((float) n, .25f);
            if (a < 1.5e-5f && n > 6) { if (r > 6) break; continue; }
            const float aL = a * board(f, S.boardDb, S.seed, 0) * pl, aR = a * board(f, S.boardDb, S.seed, ear) * pr;
            const float sigma = 6.91f / t1 * (1 + .10f * (n - 1)) + 2.4e-7f * f * f / std::max(.3f, dk);
            const float slow = 6.91f / sigma, fast = slow / S.prompt;
            const float ph = 1.5f * quirk(k * 31 + n, 5), dt = damperT * (n < 3 ? 1.f : 1.f / (1 + .08f * n));
            const float bal = .30f + .10f * quirk(k * 13 + n, 7);
            if (n <= doubles)
            { v.add(f * d1, fast, aL * (1 - bal), aR * (1 - bal), ph, dt, fs);
              v.add(f * d2, slow, aL * bal, aR * bal * .85f, ph + .35f, dt, fs); }
            else v.add(f * d1, fast * 1.4f, aL, aR, ph, dt, fs);
        }
        // key bed and soundboard knock: a cluster of short low resonances
        const float th2 = amp * S.thump * p[Mechanics] * .34f;
        if (th2 > 1e-5f)
            for (int i = 0; i < 14; ++i)
            {
                const float f = 72.f * std::pow(1.255f, i + .4f * quirk(S.seed, i)) * (1 + .03f * quirk(k, i + 20));
                const float a = th2 * (.6f + .4f * quirk(k + 7, i)) / (1 + i * .16f), q = quirk(i, S.seed) * .4f * p[Width];
                v.add(f, .20f / (1 + i * .13f) + .04f, a * (1 + q), a * (1 - q), 0, .3f, fs);
            }
        setNoise(v, amp * S.noise * p[Mechanics], .006f + .020f * S.noise, std::min(5500.f, 900.f + fc));
    }
    void setNoise(Voice& v, float amp, float secs, float cutoff)
    { v.nEnv = amp * .28f; v.nDec = std::exp(-1.f / (secs * fs)); v.nA = 1 - std::exp(-2*kPi*cutoff/fs); v.nB = 1 - std::exp(-2*kPi*250.f/fs); v.nLp = v.nHp = 0; }

    void makeBars(Voice& v, std::initializer_list<std::array<float, 3>> modes, float vel, float f0, float amp, float t60, float dampT, float slope)
    {
        const float bright = std::pow(6.f, p[Tone] - .5f) * (.35f + .9f * vel), dk = std::pow(4.f, (p[Decay] - .5f) * 2.f);
        const float pan = (v.note - 66.f) / 60.f * p[Width], dt = p[Detune] * .0011f;
        int i = 0;
        for (auto& m : modes)
        {
            const float f = f0 * m[0] * (1 + (i ? .006f * quirk(v.note, i) : 0.f)), a = amp * m[1] * (i ? bright : 1.f);
            const float t = t60 * m[2] * std::pow(2.f, -(v.note - 60.f) / slope) * dk;
            const float sp = pan + (i ? .25f * quirk(v.note + 3, i) * p[Width] : 0.f);
            v.add(f * (1 + dt), t, a * .6f * (1 - sp), a * .6f * (1 + sp), 0, dampT * std::pow(12.f, p[Release] - .3f), fs);
            v.add(f * (1 - dt), t, a * .4f * (1 - sp), a * .4f * (1 + sp), 0, dampT * std::pow(12.f, p[Release] - .3f), fs);
            ++i;
        }
    }

    void start(Voice& v, int note, float velIn)
    {
        v.active = v.keyDown = true; v.damped = v.choked = false; v.note = note; v.model = std::clamp(model.load(), 0, numModels - 1);
        v.nModes = 0; v.age = ++clock; v.att = 0; v.last = 0; v.pickGain = 0; v.fmE1 = v.fmE2 = 0; v.nEnv = 0; v.level = 1;
        const float key = (float) note;
        // Dynamics: low = even and compressed, high = wide touch range
        const float vel = std::pow(std::clamp(velIn, .01f, 1.f), .45f + 1.1f * p[Dynamics]);
        v.vel = vel;
        float amp = .016f + .5f * std::pow(vel, 1.3f), attack = .0012f;
        const float stretch = v.model <= TackPiano ? .000011f * (key - 60) * (key - 60) * (key - 60) * .24f : 0.f; // cents/100, wide octaves like a real tuning
        const float f0 = hz(key + stretch);
        v.f0 = f0;
        if (v.model > ElectricGrand) amp *= std::pow(2.f, std::clamp((key - 60.f) / 40.f, -.5f, 1.f));
        const float dk = std::pow(4.f, (p[Decay] - .5f) * 2.f), rel = std::pow(12.f, p[Release] - .3f);
        const float pan = (key - 64.f) / 90.f * p[Width]; v.panL = 1 - pan; v.panR = 1 + pan;

        switch (v.model)
        {   //                          hard  inh  strike decay det  board seed low  thump noise prompt gain
            case ConcertGrand:  attack=.0010f; makeStrings(v, {1.25f,1.0f,.122f,1.15f, .55f, 5.f, 1, 48.f, .9f, .50f,3.0f,1}, vel, f0, amp * .78f); break;
            case WarmGrand:     attack=.0018f; makeStrings(v, { .62f,1.0f,.135f,1.00f, .65f, 6.f, 4, 52.f,1.0f, .40f,2.8f,1}, vel, f0, amp * .98f); break;
            case Upright:       attack=.0012f; makeStrings(v, { .95f,2.6f,.115f, .62f,1.50f, 9.f, 7, 88.f,1.6f, .80f,3.4f,1}, vel, f0, amp * .90f); break;
            case FeltPiano:     attack=.0045f; makeStrings(v, { .27f,2.0f,.140f, .58f,1.20f, 8.f, 9, 70.f,2.6f,1.10f,2.4f,1}, vel, f0, amp * 1.45f); break;
            case TackPiano:     attack=.0004f; makeStrings(v, {2.90f,2.6f,.105f, .55f,7.50f, 9.f,11, 95.f,1.4f,1.60f,3.4f,1}, vel, f0, amp * .62f); break;
            case ElectricGrand: attack=.0008f; makeStrings(v, {1.55f,3.4f,.090f, .70f, .90f, 3.f,13,120.f, .5f, .40f,2.2f,1}, vel, f0, amp * .82f); break;

            case TineEP:
            {
                const float t = 9.f * std::pow(2.f, -(key - 48.f) / 26.f) * dk, br = std::pow(5.f, p[Tone] - .5f), rd = .14f * rel;
                const float dt = p[Detune] * .0009f;
                v.add(f0 * (1 + dt), t, .72f, 0, 0, rd, fs); v.add(f0 * (1 - dt), t * 1.6f, .28f, 0, 0, rd, fs);
                const float bell = br * (.05f + .26f * vel * vel);
                const float r1 = 6.27f + .35f * quirk(note, 1), r2 = 17.55f + .7f * quirk(note, 2);
                v.add(f0 * r1, .75f * std::pow(2.f, -(key - 60) / 40.f), bell * .36f, 0, 0, rd * .5f, fs);
                v.add(f0 * r2, .28f, bell * .10f, 0, 0, rd * .5f, fs);
                v.add(190.f, .05f, .10f * p[Mechanics] * vel, 0, 0, .05f, fs);
                v.drive = .16f + 1.25f * std::pow(vel, 1.35f) * (.55f + .9f * p[Tone]); v.drive *= std::pow(2.f, -(key - 60.f) / 50.f);
                v.offs = .34f + .05f * quirk(note, 4); v.pickGain = .30f * std::pow(2.f, (key - 60.f) / 40.f); attack = .0016f;
                setNoise(v, p[Mechanics] * .05f * vel, .006f, 2500.f); break;
            }
            case ReedEP:
            {
                const float t = 4.2f * std::pow(2.f, -(key - 48.f) / 24.f) * dk, br = std::pow(5.f, p[Tone] - .5f), rd = .11f * rel;
                v.add(f0, t, .8f, 0, 0, rd, fs); v.add(f0 * (1 + p[Detune] * .0012f), t * .6f, .2f, 0, 0, rd, fs);
                v.add(f0 * 6.27f, .16f, br * .07f * vel, 0, 0, rd, fs); v.add(f0 * 3.01f, .5f, br * .035f * vel, 0, 0, rd, fs);
                v.add(230.f, .06f, .14f * p[Mechanics] * vel, 0, 0, .05f, fs);
                v.drive = std::min(.80f, (.14f + .66f * std::pow(vel, 1.1f) * (.6f + .8f * p[Tone])) * std::pow(2.f, -(key - 60.f) / 70.f));
                v.offs = 0; v.pickGain = .66f * std::pow(2.f, (key - 60.f) / 40.f); attack = .0013f;
                setNoise(v, p[Mechanics] * .09f * vel, .007f, 3200.f); break;
            }
            case DigitalEP:
            {
                const float ks = std::pow(2.f, -(key - 60) / 26.f), br = std::pow(5.f, p[Tone] - .5f);
                v.fmE1 = amp * .55f; v.fmE2 = amp * .34f; v.fmI1 = br * (.25f + 1.15f * vel) * std::min(1.4f, ks); v.fmI2 = br * (.15f + 1.5f * vel) * std::min(1.f, ks);
                v.fmD1 = std::exp(-6.91f / (7.5f * ks * dk * fs)); v.fmD2 = std::exp(-6.91f / (4.2f * ks * dk * fs));
                v.fmDI1 = std::exp(-6.91f / (5.f * ks * fs)); v.fmDI2 = std::exp(-6.91f / (1.1f * ks * fs));
                for (float& q : v.ph) q = 0;
                break;
            }
            case Clavi:
            case Harpsichord:
            {
                const bool cl = v.model == Clavi; const float br = std::pow(4.f, p[Tone] - .5f);
                const float t1 = (cl ? 5.5f : 6.5f) * std::pow(2.f, -(key - 48.f) / 24.f) * dk, fc = (cl ? 1500.f + 3200.f * vel : 5200.f) * br;
                if (!cl) amp = (.24f + .10f * vel) * std::pow(2.f, std::clamp((key - 60.f) / 24.f, -.5f, 1.5f)); // a plucked jack barely follows touch
                const float g = amp * (cl ? .62f : .30f);
                for (int rank = 0; rank < (cl ? 1 : 2); ++rank)
                {
                    const float base = f0 * (rank ? 2.f : 1.f) * (1 + rank * p[Detune] * .0016f), rg = rank ? .55f : 1.f;
                    for (int n = 1; n <= (cl ? 64 : 48); ++n)
                    {
                        const float f = base * n * std::sqrt(1 + (cl ? 1.6e-4f : 4e-5f) * n * n); if (f > 15000.f) break;
                        const float pick = cl ? std::fabs(std::sin(n * kPi * .083f)) * std::fabs(std::sin(n * kPi * .21f)) * 1.8f + .03f
                                              : std::fabs(std::sin(n * kPi * .13f)) + .05f;
                        const float a = g * rg * pick / std::pow((float) n, cl ? .55f : .45f) / std::pow(1 + (f/fc)*(f/fc), .8f) * (1 + .2f * quirk(note * 71 + n, rank));
                        const float bL = cl ? 1.f : board(f, 6.f, 17, 0), bR = cl ? 1.f : board(f, 6.f, 17, 1.9f * p[Width]);
                        const float sg = 6.91f / t1 * (1 + .12f * (n - 1)) + 2.e-7f * f * f;
                        v.add(f, 6.91f / sg, a * bL * v.panL, a * bR * v.panR, .3f * quirk(note + n, 9), (cl ? .05f : .09f) * rel, fs);
                    }
                }
                setNoise(v, amp * p[Mechanics] * (cl ? .5f : .7f), .004f, 6000.f); attack = .0003f; break;
            }
            case Vibraphone: makeBars(v, {{{1,1,1}},{{3.984f,.16f,.35f}},{{9.92f,.07f,.10f}},{{17.f,.025f,.05f}}}, vel, f0, amp * .75f, 9.f, .28f, 28.f); attack=.0016f; setNoise(v, amp*p[Mechanics]*.25f,.004f,2500.f); break;
            case Celesta:    makeBars(v, {{{1,1,1}},{{2.f,.10f,.7f}},{{4.03f,.22f,.35f}},{{9.4f,.07f,.12f}}}, vel, f0, amp * .72f, 3.6f, .22f, 24.f); attack=.0011f; setNoise(v, amp*p[Mechanics]*.7f,.006f,2800.f); break;
            case MusicBox:   makeBars(v, {{{1,1,1}},{{6.27f,.20f,.30f}},{{2.003f,.06f,.6f}},{{17.55f,.05f,.10f}}}, vel, f0, amp * .72f, 3.8f, .5f, 30.f); attack=.0005f; setNoise(v, amp*p[Mechanics]*.6f,.003f,7000.f); break;
            case ToyPiano:   makeBars(v, {{{1,.8f,1}},{{2.76f,.42f,.7f}},{{5.40f,.30f,.45f}},{{8.93f,.16f,.25f}},{{13.3f,.08f,.15f}}}, vel, f0, amp * .62f, 2.2f, .30f, 30.f); attack=.0004f;
                             v.add(410.f,.06f,.25f*amp*p[Mechanics],.22f*amp*p[Mechanics],0,.05f,fs); setNoise(v, amp*p[Mechanics]*1.3f,.008f,4200.f); break;
            case Kalimba:    makeBars(v, {{{1,1,1}},{{5.95f,.13f,.16f}},{{2.01f,.09f,.45f}},{{14.8f,.04f,.05f}}}, vel, f0, amp * .80f, 1.9f, .5f, 30.f); attack=.0012f;
                             v.add(165.f,.09f,.32f*amp*p[Mechanics],.32f*amp*p[Mechanics],0,.05f,fs); setNoise(v, amp*p[Mechanics]*.8f,.005f,2600.f); break;
            default: break;
        }
        v.attC = 1 - std::exp(-1.f / (attack * fs));
        v.finish(fs, bend);
        v.padEnv = 0; v.padL1 = v.padL2 = v.padR1 = v.padR2 = 0; for (float& q : v.pp) q = rng.uni();
    }

    void renderVoice(Voice& v, float* L, float* R, int n)
    {
        alignas(32) float aL[kChunk][kLanes], aR[kChunk][kLanes];
        std::memset(aL, 0, sizeof(float) * kLanes * (size_t) n); std::memset(aR, 0, sizeof(float) * kLanes * (size_t) n);
        float energy = 0;
        for (int g = 0; g < v.liveGroups; ++g)
        {
            const int o = g * kLanes;
            float* x = v.x + o; float* y = v.y + o; const float* c = v.c + o; const float* s = v.s + o; const float* gl = v.gl + o; const float* gr = v.gr + o;
            float peak = 0; for (int k = 0; k < kLanes; ++k) peak = std::max(peak, (x[k]*x[k] + y[k]*y[k]) * (gl[k]*gl[k] + gr[k]*gr[k]));
            energy += peak; if (peak < 1e-13f) continue;
            for (int i = 0; i < n; ++i)
                for (int k = 0; k < kLanes; ++k)
                {
                    const float nx = c[k]*x[k] - s[k]*y[k], ny = s[k]*x[k] + c[k]*y[k];
                    x[k] = nx; y[k] = ny; aL[i][k] += gl[k] * ny; aR[i][k] += gr[k] * ny;
                }
        }
        const bool pick = v.pickGain > 0, fm = v.model == DigitalEP;
        const float w0 = v.f0 * bend / fs; float peakOut = 0;
        const float fmRel = (v.damped || v.choked) ? std::exp(-6.91f / ((v.choked ? .1f : .16f * std::pow(12.f, p[Release] - .3f)) * fs)) : 1.f;
        for (int i = 0; i < n; ++i)
        {
            float l = 0, r = 0;
            for (int k = 0; k < kLanes; ++k) { l += aL[i][k]; r += aR[i][k]; }
            v.att += v.attC * (1 - v.att);
            if (pick)
            {
                // flux through the pickup changes with tine position; the coil hears its rate of change
                float flux;
                const float u = l * v.att * v.drive;
                if (v.model == TineEP) { const float q = u - v.offs; flux = 1.f / (1.f + 2.2f * q * q); }
                else                   { flux = .62f / (1.12f - std::clamp(u, -1.f, .97f)); }
                if (v.last == 0) v.last = flux;
                const float d = (flux - v.last) / (w0 * 2 * kPi); v.last = flux;
                l = d * v.pickGain * v.panL; r = d * v.pickGain * v.panR;
            }
            else { l *= v.att; r *= v.att; }
            if (fm)
            {
                const float dt = 1 + .0025f * p[Detune];
                const float a = std::sin(2*kPi*v.ph[0] + v.fmI1 * std::sin(2*kPi*v.ph[1])) * v.fmE1;
                const float b = std::sin(2*kPi*v.ph[2] + v.fmI2 * std::sin(2*kPi*v.ph[3])) * v.fmE2;
                const float inc[4] = { w0, w0, w0 * dt, w0 * 14.f };
                for (int q = 0; q < 4; ++q) { v.ph[q] += inc[q]; v.ph[q] -= (float) (int) v.ph[q]; }
                v.fmE1 *= v.fmD1 * fmRel; v.fmE2 *= v.fmD2 * fmRel; v.fmI1 *= v.fmDI1; v.fmI2 *= v.fmDI2;
                const float side = .35f * p[Width];
                l += (a * (1 + side) + b * (1 - side)) * v.panL * v.att; r += (a * (1 - side) + b * (1 + side)) * v.panR * v.att;
            }
            if (v.nEnv > 1e-6f)
            { v.nLp += v.nA * (rng.bi() - v.nLp); v.nHp += v.nB * (v.nLp - v.nHp); const float q = (v.nLp - v.nHp) * v.nEnv; v.nEnv *= v.nDec; l += q * v.panL; r += q * v.panR; }
            peakOut = std::max(peakOut, std::fabs(l) + std::fabs(r));
            L[i] += l; R[i] += r;
        }

        const bool held = v.keyDown || (sustain && !v.choked);
        bool padAlive = false;
        if (p[Pad] > .004f || v.padEnv > 1e-4f)
        {
            const float tgt = held && p[Pad] > .004f ? 1.f : 0.f, k = 1 - std::exp(-1.f / ((held ? .55f : .30f + 1.2f * p[Release]) * fs));
            const float cut = std::min(9000.f, (180.f + 5200.f * p[PadTone] * p[PadTone]) * (.6f + v.f0 / 500.f)), lk = 1 - std::exp(-2*kPi*cut/fs);
            const float det[4] = { -.0052f, .0047f, -.0021f, .0024f }, g = .055f * (.35f + .65f * v.vel) * p[Pad];
            auto saw = [] (float t, float dt) { float q = 2*t - 1; if (t < dt) { const float z = t/dt; q -= z+z-z*z-1; } else if (t > 1-dt) { const float z = (t-1)/dt; q -= z*z+z+z+1; } return q; };
            for (int i = 0; i < n; ++i)
            {
                float o[4];
                for (int q = 0; q < 4; ++q) { const float dt = w0 * (1 + det[q]); v.pp[q] += dt; if (v.pp[q] >= 1) v.pp[q] -= 1; o[q] = saw(v.pp[q], dt); }
                v.padEnv += k * (tgt - v.padEnv);
                v.padL1 += lk * (o[0] + .6f * o[3] - v.padL1); v.padL2 += lk * (v.padL1 - v.padL2);
                v.padR1 += lk * (o[1] + .6f * o[2] - v.padR1); v.padR2 += lk * (v.padR1 - v.padR2);
                L[i] += v.padL2 * v.padEnv * g; R[i] += v.padR2 * v.padEnv * g;
            }
            padAlive = v.padEnv > 1e-3f || tgt > 0; peakOut = std::max(peakOut, v.padEnv * g);
        }
        v.level += .3f * (peakOut - v.level);
        const bool bankDead = energy < 1e-11f && v.fmE1 + v.fmE2 < 1e-5f && v.nEnv < 1e-5f;
        if (bankDead && !padAlive) v.active = false;
    }

    void chunk(float* L, float* R, int n)
    {
        const float sm = 1 - std::exp(-(float) n / (.02f * fs)); float old[numParams];
        for (int i = 0; i < numParams; ++i) { old[i] = p[i]; p[i] += sm * (std::clamp(target[i], 0.f, 1.f) - p[i]); if (std::fabs(target[i] - p[i]) < 1e-5f) p[i] = target[i]; }
        std::memset(L, 0, sizeof(float) * (size_t) n); std::memset(R, 0, sizeof(float) * (size_t) n);
        float lv[128]{};
        for (auto& v : voices) if (v.active) { renderVoice(v, L, R, n); lv[v.note] = std::max(lv[v.note], v.level); }
        for (int i = 0; i < 128; ++i) meters[(size_t) i].store(lv[i], std::memory_order_relaxed);

        // open strings ring along while the pedal is down
        const int md = model.load(); const bool stringy = md <= ElectricGrand || md == Harpsichord;
        const float symT = sustain && stringy ? p[Resonance] * .10f : 0.f;
        const float gLow = std::pow(10.f, (p[Low] - .5f) * 24 / 20), gHigh = std::pow(10.f, (p[High] - .5f) * 24 / 20);
        const float pre = 1 + 14 * p[Drive] * p[Drive], post = 1.f / std::pow(pre, .62f);
        const float tr = tremHz(p[TremRate]) / fs, vol0 = 1.25f * old[Volume] * old[Volume], vol1 = 1.25f * p[Volume] * p[Volume];
        const float relK = std::exp(-1.f / (.09f * fs)), dTarget = delaySecs(p[DelayTime]) * fs, phMix = p[Phaser], chMix = p[Chorus];
        const float phaseCoefLfo = .5f + .5f * std::sin(2 * kPi * phPh); phPh += .35f * n / fs; phPh -= (float) (int) phPh;
        const float pf = 260.f * std::pow(9.f, phaseCoefLfo), tg = std::tan(kPi * pf / fs), apc = (tg - 1) / (tg + 1);

        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R[i];
            symGain += .0008f * (symT - symGain);
            {
                const float in = (l + r) * .5f * std::min(1.f, symGain * 40.f); float sl = 0, sr = 0;
                for (int q = 0; q < 12; ++q)
                {
                    const float d = fs / (65.406f * semis[q]);
                    symZ[q] += .32f * (sym[q].frac(d) - symZ[q]);
                    const float o = symZ[q] * (symGain > 1e-4f ? .986f : .95f); sym[q].push(in * .25f + o + 1e-20f);
                    (q & 1 ? sl : sr) += o; (q & 1 ? sr : sl) += o * .35f;
                }
                l += sl * symGain; r += sr * symGain;
            }
            if (p[Drive] > .001f)
            {   // asymmetric soft clip, like a single-ended valve stage
                auto sat = [&] (float v, float* z) { const float a = std::tanh(v * pre + .18f * p[Drive]) * post; const float o = a - z[0] + .9985f * z[1]; z[0] = a; z[1] = o; return o; };
                const float wet = std::min(1.f, p[Drive] * 12.f);
                l += wet * (sat(l, dc[0]) - l); r += wet * (sat(r, dc[1]) - r);
            }
            l = shelf.run(0, l, gLow, gHigh); r = shelf.run(1, r, gLow, gHigh);

            if (phMix > .001f)
                for (int ch = 0; ch < 2; ++ch)
                { float& v = ch ? r : l; float q = v + .35f * apz[ch][5]; for (int s = 0; s < 5; ++s) { const float o = apc * q + apz[ch][s]; apz[ch][s] = q - apc * o; q = o; } apz[ch][5] = q; v += phMix * .8f * q; v *= 1 - .3f * phMix; }

            chor.push((l + r) * .5f); chPh += .62f / fs; if (chPh >= 1) chPh -= 1;
            if (chMix > .001f)
            { const float a = std::sin(2*kPi*chPh), b = std::sin(2*kPi*chPh + 2.1f);
              l = l * (1 - .25f * chMix) + chMix * .75f * chor.frac((.0095f + .0028f * a) * fs); r = r * (1 - .25f * chMix) + chMix * .75f * chor.frac((.0115f + .0028f * b) * fs); }

            tremPh += tr; if (tremPh >= 1) tremPh -= 1;
            { const float a = std::sin(2*kPi*tremPh) * p[TremDepth], w = p[Width]; l *= 1 - .5f * p[TremDepth] + .5f * a; r *= 1 - .5f * p[TremDepth] + .5f * a * (1 - 2 * w); }

            dlyT += .0003f * (dTarget - dlyT);
            const float eL = dl[0].frac(dlyT), eR = dl[1].frac(dlyT);
            dlpz[0] += .35f * (eL - dlpz[0]); dlpz[1] += .35f * (eR - dlpz[1]);
            const float fb = p[DelayFeedback] * .85f;
            dl[0].push((l + r) * .5f + dlpz[1] * fb); dl[1].push(dlpz[0]);       // ping-pong
            l += p[DelayMix] * dlpz[0] * .9f; r += p[DelayMix] * dlpz[1] * .9f;

            float wl, wr; rev.run(l, r, wl, wr, p[ReverbSize], p[ReverbTone]);
            l += wl * p[ReverbMix] * 1.1f; r += wr * p[ReverbMix] * 1.1f;

            const float vol = vol0 + (vol1 - vol0) * (float) i / (float) n; l *= vol; r *= vol;
            const float pk = std::max(std::fabs(l), std::fabs(r));               // safety limiter
            limEnv = std::max(pk, limEnv * relK);
            const float g = limEnv > .84f ? .84f / limEnv : 1.f; l *= g; r *= g;
            L[i] = std::clamp(l, -.985f, .985f); R[i] = std::clamp(r, -.985f, .985f);
        }
    }
    const float semis[12] = {1.f,1.05946f,1.12246f,1.18921f,1.25992f,1.33484f,1.41421f,1.49831f,1.5874f,1.68179f,1.7818f,1.88775f};
};
} // namespace sable
