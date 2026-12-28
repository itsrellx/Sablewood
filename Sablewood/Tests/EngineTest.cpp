// Offline checks: every model in tune, every preset finite, sensible loudness, falls silent, CPU cost.
#include "../Source/Presets.h"
#include <chrono>
#include <cstdio>
#include <string>
#if defined(__SSE__)
 #include <xmmintrin.h>
#endif
using namespace sable;
static void wav(const std::string& f, const std::vector<float>& L, const std::vector<float>& R, int sr)
{ FILE* o = fopen(f.c_str(), "wb"); if (!o) return; const uint32_t n = (uint32_t) L.size() * 4; uint32_t u; uint16_t h; auto U=[&](uint32_t v){u=v;fwrite(&u,4,1,o);}; auto H=[&](int v){h=(uint16_t)v;fwrite(&h,2,1,o);};
  fwrite("RIFF",1,4,o);U(36+n);fwrite("WAVEfmt ",1,8,o);U(16);H(1);H(2);U((uint32_t)sr);U((uint32_t)sr*4);H(4);H(16);fwrite("data",1,4,o);U(n);
  for (size_t i=0;i<L.size();++i){ H((int16_t)(L[i]*32767)); H((int16_t)(R[i]*32767)); } fclose(o); }
static void load(Engine& e, const Preset& p) { auto v = presetValues(p); for (int i = 0; i < numParams; ++i) e.target[i] = v[(size_t) i]; e.model = p.model; }
struct Ev { float t; int note; float vel; };   // vel 0 = off, note -1 = pedal
static double magAt(const std::vector<float>& x, int from, int n, double f, double sr)
{ double re=0, im=0; for (int i=0;i<n;++i){ double w=.5-.5*cos(2*M_PI*i/n); re+=w*x[(size_t)(from+i)]*cos(2*M_PI*f*i/sr); im+=w*x[(size_t)(from+i)]*sin(2*M_PI*f*i/sr);} return sqrt(re*re+im*im)/n*4; }

int main(int argc, char** argv)
{
#if defined(__SSE__)
    _mm_setcsr(_mm_getcsr() | 0x8040);
#endif
    const std::string out = argc > 1 ? argv[1] : ""; int fails = 0; auto& ps = presets();
    // tuning
    for (int m = 0; m < numModels; ++m) for (int note : { 48, 69 })
    {
        static Engine e; for (int i=0;i<numParams;++i) e.target[i]=paramInfo[i].def; e.target[ReverbMix]=0; e.target[Mechanics]=0; e.target[Detune]=0; e.model=m; e.prepare(48000);
        std::vector<float> L(96000), R(96000); e.noteOn(note,.6f); e.process(L.data(),R.data(),96000);
        const double f = 440*pow(2,(note-69)/12.); double best=0, bc=0; for (double c=-40;c<=40;c+=1){ double a=magAt(L,4800,40000,f*pow(2,c/1200),48000); if(a>best){best=a;bc=c;} }
        if (fabs(bc)>6) { ++fails; printf("TUNING %s note %d off by %+.0f cents\n", modelNames[m], note, bc); }
    }
    printf("%-26s %7s %7s %7s %6s %5s\n","preset","peak","rmsdB","soft dB","tail","cpu%");
    for (size_t k = 0; k < ps.size(); ++k)
    {
        static Engine e; load(e, ps[k]); const int sr = 48000; e.prepare(sr);
        std::vector<Ev> ev = { {0,-1,1},{0,48,.55f},{.02f,60,.45f},{.35f,64,.5f},{.7f,67,.55f},{1.05f,71,.65f},{1.4f,76,.75f},{2.1f,-1,0},{2.12f,-1,1},{2.1f,53,.7f},{2.1f,60,.6f},{2.1f,64,.6f},{2.1f,69,.8f},{2.8f,72,.9f},{3.15f,76,.95f},{3.5f,41,1.f},
          {4.6f,48,0},{4.6f,60,0},{4.6f,64,0},{4.6f,67,0},{4.6f,71,0},{4.6f,76,0},{4.6f,53,0},{4.6f,69,0},{4.6f,72,0},{4.6f,41,0},{5.f,-1,0} };
        std::vector<float> L(sr*7), R(sr*7); size_t q=0; auto t0=std::chrono::steady_clock::now();
        for (int i=0;i<(int)L.size();i+=32){ while(q<ev.size()&&ev[q].t*sr<=i){ auto& x=ev[q++]; if(x.note<0)e.setSustain(x.vel>0); else if(x.vel>0)e.noteOn(x.note,x.vel); else e.noteOff(x.note);} e.process(&L[(size_t)i],&R[(size_t)i],std::min(32,(int)L.size()-i)); }
        const double cpu=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count()/7*100;
        double pk=0,rs=0; bool ok=true; for(size_t i=0;i<L.size();++i){ if(!std::isfinite(L[i])||!std::isfinite(R[i]))ok=false; pk=std::max<double>(pk,std::max(fabs(L[i]),fabs(R[i]))); if(i<(size_t)sr*4)rs+=L[i]*L[i]+R[i]*R[i]; }
        rs=10*log10(rs/(sr*8)+1e-12); if(!out.empty()){ char n[256]; snprintf(n,256,"%s/%02d.wav",out.c_str(),(int)k); wav(n,L,R,sr); }
        std::vector<float> a(sr),b(sr); double tail=0; for(int s=0;s<20;++s){ e.process(a.data(),b.data(),sr);} for(float z:a)tail=std::max<double>(tail,fabs(z));
        e.reset(); e.noteOn(60,.2f); e.process(a.data(),b.data(),sr); double sf=0; for(int i=0;i<sr/2;++i)sf+=a[(size_t)i]*a[(size_t)i]; sf=10*log10(sf/(sr/2)+1e-12);
        const bool bad=!ok||tail>.002||rs<-30||rs>-11||pk<.1; if(bad)++fails;
        printf("%-26s %7.3f %7.1f %7.1f %6.4f %5.1f %s\n",ps[k].name,pk,rs,sf,tail,cpu,bad?"<-- CHECK":"");
    }
    { static Engine e; load(e,ps[0]); e.prepare(48000); e.setSustain(true); std::vector<float> a(48000),b(48000); auto t0=std::chrono::steady_clock::now();
      for(int i=0;i<56;++i){ e.noteOn(28+i,.9f); e.process(a.data(),b.data(),480);} t0=std::chrono::steady_clock::now(); e.process(a.data(),b.data(),48000);
      printf("worst case: %d voices, %.0f%% of one core\n",e.activeVoices(),std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count()*100); }
    // odd sample rates and buffer sizes
    for (int sr : { 44100, 88200, 96000, 192000 }) { static Engine e; for (auto& p : ps) { load(e,p); e.prepare(sr); std::vector<float> a(5000),b(5000); e.noteOn(21,1); e.noteOn(108,1); e.setBend(2); for(int i=0;i<5000;i+=37) e.process(&a[(size_t)i],&b[(size_t)i],std::min(37,5000-i)); for(float z:a) if(!std::isfinite(z)){++fails; printf("UNSTABLE %s at %d\n",p.name,sr);break;} } }
    printf("%d presets, %d problems\n",(int)ps.size(),fails); return fails != 0;
}
