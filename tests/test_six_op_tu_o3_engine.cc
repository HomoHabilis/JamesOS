#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#define private public
#include "plaits/dsp/engine2/six_op_engine.h"
#undef private
#include "plaits/resources.h"
#include "plaits/wavetable_pack.h"

namespace {
plaits::SixOpEngine engine;
alignas(16) uint8_t backing[8192];
float output[24], auxiliary[24];
bool env;
unsigned profile_bits;
unsigned renderer_counts[8];
unsigned lfo_bits[2];
}
#define API extern "C" __attribute__((visibility("default")))
API int boot() { uint32_t crc; return fm1_plaits_waves_init(&crc) && crc==0x8e3e64cb; }
API void load(int bank) { engine.LoadUserData(plaits::fm_patches_table[bank]); }
API void init(int bank) {
  engine.~SixOpEngine(); std::memset(static_cast<void*>(&engine),0,sizeof engine);
  new (&engine) plaits::SixOpEngine;
  std::memset(backing,0,sizeof backing); std::memset(output,0,sizeof output); std::memset(auxiliary,0,sizeof auxiliary);
  stmlib::BufferAllocator alloc(backing+16,sizeof(backing)-32);
  engine.Init(&alloc); engine.Reset(); load(bank);
  stmlib::Random::rng_state_[0]=0x12345678; stmlib::Random::rng_state_[1]=0xabcdef01;
}
API int safe_size(int trig,float harmonics,int size) {
  if (size <= 16) return size;
  auto& next=engine.voice_[1-engine.rendered_voice_];
  const plaits::fm::Patch* patch=next.patch_;
  if (trig&plaits::TRIGGER_RISING_EDGE && engine.rendered_voice_==engine.active_voice_) {
    stmlib::HysteresisQuantizer2 q;
    q.Init(32,0.005f,false);
    q.quantized_value_=engine.patch_index_quantizer_.quantized_value_;
    patch=engine.patches_+q.Process(harmonics*1.02f);
    if (next.patch_!=patch) return size; // Setup then returns before any operator.
  }
  if (!patch || next.voice_.dirty_) return size;
  return patch->algorithm==15 || patch->algorithm==16 ? 16 : size;
}
API unsigned profile() { return profile_bits; }
API unsigned lflags(int i) { return lfo_bits[i]; }
API unsigned kernel(int i) { return renderer_counts[i]; }
API void render(int trig,float note,float timbre,float morph,float harmonics,float accent,int size) {
  plaits::EngineParameters p={};p.trigger=trig;p.note=note;p.timbre=timbre;p.morph=morph;p.harmonics=harmonics;p.accent=accent;
  env=(trig&1)!=0;
  const float old_phase[]={engine.voice_[0].lfo_.phase_,engine.voice_[1].lfo_.phase_};
  const float old_delay[]={engine.voice_[0].lfo_.delay_phase_,engine.voice_[1].lfo_.delay_phase_};
  auto& next=engine.voice_[1-engine.rendered_voice_];
  const auto* old_patch=next.patch_;bool dirty=next.voice_.dirty_;
  assert(safe_size(trig,harmonics,size)==size);
  engine.Render(p,output,auxiliary,size,&env);
  auto& a=engine.voice_[engine.active_voice_];auto& b=engine.voice_[1-engine.active_voice_];
  profile_bits=engine.active_voice_ | ((a.patch_==b.patch_) << 1) | (a.lfo_.reset_phase_ << 2)
      | ((a.lfo_.delay_phase_>=0.5f)<<3) | ((b.lfo_.delay_phase_>=0.5f)<<4);
  for(int slot=0;slot<2;++slot) {
    const auto& lf=engine.voice_[slot].lfo_;
    const bool active=slot==engine.active_voice_;
    const bool retrigger=active && (trig&1);
    const float phase=(retrigger && lf.reset_phase_) ? 0.0f : old_phase[slot];
    const float delay=retrigger ? 0.0f : old_delay[slot];
    const float dnext=delay+size*lf.delay_increment_[delay<0.5f ? 0:1];
    lfo_bits[slot]=lf.waveform_ | ((phase+size*lf.frequency_>=1.0f)<<3) | ((lf.phase_>=0.5f)<<4)
        | ((delay<0.5f)<<5) | ((dnext<1.0f)<<6) | ((active || a.patch_!=b.patch_)<<7);
  }
  for(int i=0;i<size;++i) profile_bits |= ((engine.temp_buffer_[i]*0.25f < -3.0f || engine.temp_buffer_[i]*0.25f > 3.0f) << 5);
  std::memset(renderer_counts,0,sizeof renderer_counts);
  if(!dirty && next.patch_ && next.patch_==old_patch) {
    const int algorithm=next.patch_->algorithm;
    for(int i=0;i<6;) {
      const auto& call=engine.algorithms_.render_call_[algorithm][i];
      int id=0;while(engine.algorithms_.renderers_[id].render_fn!=call.render_fn) ++id;
      assert(id<8);++renderer_counts[id];i+=call.n;
    }
  }
}
// Canonicalize every address field while retaining all other object bytes,
// initialized padding, complete allocator bytes, output/tail words and RNGs.
API size_t state(uint8_t* dst) {
  if (!dst) return sizeof(engine)+sizeof(backing)+sizeof(output)+sizeof(auxiliary)+sizeof(env)+2*sizeof(uint32_t);
  auto* const ep=reinterpret_cast<const uint8_t*>(&engine);
  std::memcpy(dst,ep,sizeof engine);
  auto addr=[&](const void* location,uintptr_t id) { std::memcpy(dst+(reinterpret_cast<const uint8_t*>(location)-ep),&id,sizeof id); };
  addr(ep,1);
  for(int a=0;a<32;++a) for(int o=0;o<6;++o) {
    const auto& call=engine.algorithms_.render_call_[a][o];
    auto specs=engine.algorithms_.renderers_; uintptr_t id=0;
    if(call.render_fn) {for(;specs[id].n && specs[id].render_fn!=call.render_fn;++id) {} assert(specs[id].n); ++id;}
    addr(&call.render_fn,id);
  }
  auto offset=[&](const void* p) { return p ? uintptr_t(p)-uintptr_t(backing) : uintptr_t(0); };
  addr(&engine.temp_buffer_,offset(engine.temp_buffer_)); addr(&engine.acc_buffer_,offset(engine.acc_buffer_)); addr(&engine.patches_,offset(engine.patches_));
  for (auto& v:engine.voice_) {
    addr(&v.patch_,offset(v.patch_));addr(&v.voice_.patch_,offset(v.voice_.patch_));
    assert(v.voice_.algorithms_==&engine.algorithms_);addr(&v.voice_.algorithms_,uintptr_t(v.voice_.algorithms_)-uintptr_t(&engine));
  }
  size_t pos=sizeof engine;
  auto append=[&](const void* p, size_t n){std::memcpy(dst+pos,p,n);pos+=n;};
  append(backing,sizeof backing); append(output,sizeof output); append(auxiliary,sizeof auxiliary);append(&env,sizeof env);append(stmlib::Random::rng_state_,2*sizeof(uint32_t));return pos;
}
API int field(int i) {
  auto& a=engine.voice_[engine.active_voice_];auto& b=engine.voice_[1-engine.active_voice_];
  if(i==0)return a.patch_==b.patch_;
  if(i==1)return engine.patch_index_quantizer_.quantized_value_;
  if(i==2)return a.patch_ ? int(a.patch_-engine.patches_) : -1;
  if(i==3)return b.patch_ ? int(b.patch_-engine.patches_) : -1;
  if(i==4)return a.lfo_.waveform_;
  if(i==5)return b.lfo_.waveform_;
  if(i==6)return a.lfo_.delay_phase_==1.0f;
  if(i==7)return b.lfo_.delay_phase_==1.0f;
  if(i==8)return engine.voice_[engine.rendered_voice_].patch_!=nullptr;
  if(i==9){int n=0;for(float x:output)n+=(x==1.0f || x==-1.0f);return n;}
  return 0;
}

int main() {
  if (!boot()) return 2;
  uint8_t snapshot[20000];
  const size_t bytes = state(nullptr);
  if (bytes > sizeof snapshot) return 3;
  const int sizes[] = {12, 12, 12, 12, 1, 3, 7, 11};
  for (int bank = 0; bank < 3; ++bank) {
    init(bank);
    for (int patch = 0; patch < 32; ++patch) {
      const float h = (patch + 0.5f) / (32.0f * 1.02f);
      for (int block = 0; block < 48; ++block) {
        const int trig = block == 0 || block == 2 ? 5 : block < 20 ? 4 : 0;
        const float note = 36.0f + float((patch * 7 + block / 16) % 60);
        const float timbre = float((patch * 19 + block * 3) % 128) / 127.0f;
        const float morph = float((patch * 7 + block) % 128) / 127.0f;
        const int n = sizes[(block + patch) % 8];
        render(trig, note, timbre, morph, h, 0.8f, n);
        if (state(snapshot) != bytes || std::fwrite(snapshot, 1, bytes, stdout) != bytes) return 4;
      }
    }
  }
  return 0;
}
