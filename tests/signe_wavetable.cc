/* SPDX-License-Identifier: GPL-3.0-only */
/* Compare exact banks and interpolation, including the wrap and folded Z endpoints. */
#include <cassert>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "plaits/dsp/engine/wavetable_engine.h"
#include "plaits/resources.h"

int main() {
  uint32_t crc=0;
#if PLAITS_SIGNE_WAVES
  assert(fm1_plaits_waves_init(&crc) && crc==0x281ea4d3);
#else
  assert(fm1_plaits_waves_init(&crc) && crc==0x8e3e64cb);
#endif
  /* Mirror the original Local first bank during a new voice's glide
   * from zero. Keep both neighbours of every x,y below 5 and all four
   * banks, including the fourth bank's permutation of the other three. */
  bool original[192]={},kept[256]={};
  for(unsigned i=0;i<64;i++) original[i*101%192]=true;
  for(unsigned y=0;y<6;y++) for(unsigned x=0;x<6;x++) {
    unsigned i=y*8+x;
    kept[original[i]?i:i+64]=true;
    kept[i+64]=kept[i+128]=kept[i*101%192]=true;
  }
  unsigned count=0;
  for(unsigned i=0;i<192;i++) {
    count+=kept[i];
#if PLAITS_SIGNE_WAVES
    int16_t wave[132];
    assert(plaits::UnpackWave(i,wave));
#else
    /* Reference RAM holds the stock, decoded bank. The old low bank
     * aliases map forward, so their source is still untouched here.
     * Match the safe default also at out-of-profile coordinates. */
    int16_t* wave=plaits::wav_integrated_waves+132*i;
    unsigned source=i<64 && !original[i]?i+64:i;
    if(!kept[source]) source=0;
    if(source!=i) memcpy(wave,plaits::wav_integrated_waves+132*source,264);
#endif
    fwrite(wave,2,132,stdout);
  }
  assert(count==97);
  uint32_t seed = 1983;
  auto unit = [&seed](){ seed=seed*1664525u+1013904223u; return float(seed >> 16)/65535.f; };
  alignas(8) uint8_t arena[8192], userdata[64+16*264];
  for(auto &x:userdata) x=int(256*unit());
  for(int variant=0;variant<2;variant++) {
    stmlib::BufferAllocator allocator(arena,sizeof arena);
    plaits::WavetableEngine e;
    e.Init(&allocator);
    e.LoadUserData(variant?userdata:nullptr);
    e.Reset();
    plaits::EngineParameters p={};
    for(int i=0;i<60000;i++) {
      bool env=false;
      p.note=17+unit()*105;
      if(i%100==0) {
        p.timbre=unit(); p.morph=unit(); p.harmonics=.17f+.25f*unit();
        if(i%500==0)p.timbre=p.morph=p.harmonics=((i/500)&1)?1.f:0.f;
        /* Above three banks the positions snap, up to the fold back to the first. */
        if(i%500==0)p.harmonics=(i/500)&1?.42f:.17f;
      }
      if(i%100==53){p.morph=1.0f;p.timbre=1.0f;}
      /* First 10000 blocks cover live controls. Then exercise the
       * rest of the grid, including user waves and folded endpoints. */
      if(i<10000) {
        p.timbre=fminf(p.timbre,90.f/127);
        p.morph=fminf(p.morph,90.f/127);
      } else if(i%500==0) {
        p.harmonics=((i/500)&1)?1.f:0.f;
      }
      float b[48]={};
      e.Render(p,b,b+24,24,&env);
      fwrite(b,sizeof b,1,stdout);
    }
  }
}
