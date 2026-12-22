// Copyright 2016 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// 
// See http://creativecommons.org/licenses/MIT/ for more information.
//
// -----------------------------------------------------------------------------
//
// 8x8x3 wave terrain.

#include "plaits/dsp/engine/wavetable_engine.h"

#include <algorithm>

#include "plaits/resources.h"

namespace plaits {

using namespace std;
using namespace stmlib;

const int kNumBanks = 4;
const int kNumWavesPerBank = 64;
const int kNumWaves = 192;
const int kNumCustomWaves = 15;

// One extra bank mirrors the top Z endpoint; one extra row extends the last
// Y endpoint. Ordinary flat indices retain the original map ordering.
const int kMapPrefix = kNumWavesPerBank;
const int kMapTail = 9;

const size_t kTableSize = 128;
const float kTableSizeF = float(kTableSize);

#if PLAITS_SIGNE_WAVES
// Each voice owns a private working set inside its original allocator.
// Bits 0, 3 and 6 of the unwrapped index distinguish all eight corners
// (the offsets are 1, 8 and +/-64), even at the map's folded ends.
struct WavetableEngine::LocalWaves {
  int16_t wave[16][132];
  uint8_t tag[16];
  int key;
  const uint8_t* user;
  const int16_t* corner[8];

  const int16_t* Resolve(int i) {
    unsigned slot = (i & 1) | ((i >> 2) & 2) | ((i >> 4) & 12);
    if (i < 0) i += 64;
    if (i >= 256) i = min(i - 8, 255);
    int w = i < kNumWaves ? i :
        user ? user[i - kNumWaves] : i * 101 % kNumWaves;
    if (w >= kNumWaves)
      return reinterpret_cast<const int16_t*>(user + 64) +
             min(w - kNumWaves, kNumCustomWaves) * 132;
    if (tag[slot] != w) {
      // Each compressed wave and its extent have already passed boot CRC.
      UnpackWave(w, wave[slot]);
      tag[slot] = w;
    }
    return wave[slot];
  }

  __attribute__((noinline)) void Move(int next, int lo, int hi) {
    for (int i = 0; i < 8; ++i)
      corner[i] = Resolve((i < 4 ? lo : hi) + ((i & 2) << 2) + (i & 1));
    key = next;
  }
};
#endif

PLAITS_COLD_INIT_ATTR void WavetableEngine::Init(BufferAllocator* allocator) {
  phase_ = 0.0f;

  x_lp_ = 0.0f;
  y_lp_ = 0.0f;
  z_lp_ = 0.0f;
  
  x_pre_lp_ = 0.0f;
  y_pre_lp_ = 0.0f;
  z_pre_lp_ = 0.0f;

  previous_x_ = 0.0f;
  previous_y_ = 0.0f;
  previous_z_ = 0.0f;
  previous_f0_ = a0;

  diff_out_.Init();
  
#if PLAITS_SIGNE_WAVES
  static_assert(sizeof(LocalWaves) <= 8192, "compact Plaits voice");
  cache_ = allocator->Allocate<LocalWaves>();
#else
  const int map_size = kMapPrefix + kNumBanks * kNumWavesPerBank + kMapTail;
  wave_map_ = allocator->Allocate<const int16_t*>(map_size) + kMapPrefix;
#endif
}

PLAITS_COLD_INIT_ATTR void WavetableEngine::Reset() {
  
}

void WavetableEngine::LoadUserData(const uint8_t* user_data) {
#if PLAITS_SIGNE_WAVES
  cache_->user = user_data;
  cache_->key = -1;
  std::fill(cache_->tag, cache_->tag + 16, 255);
#else
  for (int bank = 0; bank < kNumBanks; ++bank) {
    for (int wave = 0; wave < kNumWavesPerBank; ++wave) {
      int i = bank * kNumWavesPerBank + wave;

      int w = i;
      if (bank == kNumBanks - 1) {
        w = user_data ? user_data[wave] : (w * 101 % kNumWaves);
      }

      const int16_t* base = wav_integrated_waves;
      if (w >= kNumWaves) {
        base = (const int16_t*)(user_data + 64);
        w = min(w - kNumWaves, kNumCustomWaves);
      }
      wave_map_[i] = base + size_t(w) * (kTableSize + 4);
    }
  }
  // The rounded modulation ramps can reach or slightly exceed the final
  // coordinate. A folded neighbor at bank -1 uses bank zero at the same X/Y.
  std::copy(wave_map_, wave_map_ + kMapPrefix, wave_map_ - kMapPrefix);
  const int end = kNumBanks * kNumWavesPerBank;
  std::copy(wave_map_ + end - 8, wave_map_ + end, wave_map_ + end);
  wave_map_[end + 8] = wave_map_[end - 1];
#endif
}

inline float Clamp(float x, float amount) {
  x = x - 0.5f;
  x *= amount;
  CONSTRAIN(x, -0.5f, 0.5f);
  x += 0.5f;
  return x;
}

// The four int16 samples yield exactly representable doubled coefficients.
// Carry that factor of two through Horner's first two rounded stages, then
// remove it in the third product. This also holds for full-range user waves.
static inline float ReadCubic(const int16_t* wave, int p, float f) {
  const int xm1 = wave[p];
  const int x0 = wave[p + 1];
  const int x1 = wave[p + 2];
  const int x2 = wave[p + 3];
  const int v = x0 - x1;
  const int c2 = x1 - xm1;
  const int a2 = 3 * v + x2 - xm1;
  const int b2 = c2 + 2 * v + a2;
  return ((a2 * f - b2) * f + c2) * (f * 0.5f) + x0;
}

void WavetableEngine::Render(
    const EngineParameters& parameters,
    float* out,
    float* aux,
    size_t size,
    bool* already_enveloped) {
  const float f0 = NoteToFrequency(parameters.note);
  
  ONE_POLE(x_pre_lp_, parameters.timbre * 6.9999f, 0.2f);
  ONE_POLE(y_pre_lp_, parameters.morph * 6.9999f, 0.2f);
  ONE_POLE(z_pre_lp_, parameters.harmonics * 6.9999f, 0.05f);
  
  const float x = x_pre_lp_;
  const float y = y_pre_lp_;
  const float z = z_pre_lp_;
  
  const float quantization = min(max(z - 3.0f, 0.0f), 1.0f);
  const float lp_coefficient = min(
      max(2.0f * f0 * (4.0f - 3.0f * quantization), 0.01f), 0.1f);
  
  MAKE_INTEGRAL_FRACTIONAL(x);
  MAKE_INTEGRAL_FRACTIONAL(y);
  MAKE_INTEGRAL_FRACTIONAL(z);
  
  x_fractional += quantization * (Clamp(x_fractional, 16.0f) - x_fractional);
  y_fractional += quantization * (Clamp(y_fractional, 16.0f) - y_fractional);
  z_fractional += quantization * (Clamp(z_fractional, 16.0f) - z_fractional);
  
  ParameterInterpolator x_modulation(
      &previous_x_, static_cast<float>(x_integral) + x_fractional, size);
  ParameterInterpolator y_modulation(
      &previous_y_, static_cast<float>(y_integral) + y_fractional, size);
  ParameterInterpolator z_modulation(
      &previous_z_, static_cast<float>(z_integral) + z_fractional, size);

  ParameterInterpolator f0_modulation(&previous_f0_, f0, size);
  
  while (size--) {
    const float f0 = f0_modulation.Next();
    
    const float gain = (1.0f / (f0 * 131072.0f)) * (0.95f - f0);
    const float cutoff = min(kTableSizeF * f0, 1.0f);
    
    ONE_POLE(x_lp_, x_modulation.Next(), lp_coefficient);
    ONE_POLE(y_lp_, y_modulation.Next(), lp_coefficient);
    ONE_POLE(z_lp_, z_modulation.Next(), lp_coefficient);
    
    const float x = x_lp_;
    const float y = y_lp_;
    const float z = z_lp_;

    MAKE_INTEGRAL_FRACTIONAL(x);
    MAKE_INTEGRAL_FRACTIONAL(y);
    MAKE_INTEGRAL_FRACTIONAL(z);

    phase_ += f0;
    if (phase_ >= 1.0f) {
      phase_ -= 1.0f;
    }
    
    const float p = phase_ * kTableSizeF;
    MAKE_INTEGRAL_FRACTIONAL(p);
    
    {
      int x0 = x_integral;
      int y0 = y_integral;
      int z0 = z_integral;
      int z1 = z_integral + 1;
      
      if (z0 >= 4) {
        z0 = 7 - z0;
      }
      if (z1 >= 4) {
        z1 = 7 - z1;
      }
      
#if PLAITS_SIGNE_WAVES
      int xy = y0 * 8 + x0;
      int key = z_integral * 64 + xy;
      if (key != cache_->key) cache_->Move(key, z0*64 + xy, z1*64 + xy);
      const int16_t* const* lo = cache_->corner;
      const int16_t* const* hi = cache_->corner + 4;
      const int row = 2;
#else
      const int16_t* const* lo = wave_map_ + z0 * 64 + y0 * 8 + x0;
      const int16_t* const* hi = wave_map_ + z1 * 64 + y0 * 8 + x0;
      const int row = 8;
#endif
      float x0y0z0 = ReadCubic(lo[0], p_integral, p_fractional);
      float x1y0z0 = ReadCubic(lo[1], p_integral, p_fractional);
      float xy0z0 = x0y0z0 + (x1y0z0 - x0y0z0) * x_fractional;

      float x0y1z0 = ReadCubic(lo[row], p_integral, p_fractional);
      float x1y1z0 = ReadCubic(lo[row+1], p_integral, p_fractional);
      float xy1z0 = x0y1z0 + (x1y1z0 - x0y1z0) * x_fractional;

      float xyz0 = xy0z0 + (xy1z0 - xy0z0) * y_fractional;

      float x0y0z1 = ReadCubic(hi[0], p_integral, p_fractional);
      float x1y0z1 = ReadCubic(hi[1], p_integral, p_fractional);
      float xy0z1 = x0y0z1 + (x1y0z1 - x0y0z1) * x_fractional;

      float x0y1z1 = ReadCubic(hi[row], p_integral, p_fractional);
      float x1y1z1 = ReadCubic(hi[row+1], p_integral, p_fractional);
      float xy1z1 = x0y1z1 + (x1y1z1 - x0y1z1) * x_fractional;
      
      float xyz1 = xy0z1 + (xy1z1 - xy0z1) * y_fractional;

      float mix = xyz0 + (xyz1 - xyz0) * z_fractional;
      mix = diff_out_.Process(cutoff, mix) * gain;
      *out++ = mix;
      *aux++ = static_cast<float>(static_cast<int>(mix * 32.0f)) / 32.0f;
    }
  }
}

}  // namespace plaits
