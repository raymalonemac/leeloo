// Leeloo engine: wraps the Elements Part (32 kHz, 16-sample blocks).
#include "leeloo_api.h"

#include <cmath>
#include <cstring>

#include "elements/dsp/part.h"
#include "rate_adapter.h"

using namespace elements;

namespace leeloo {

struct Handle {
  uint16_t reverb_buffer[32768];
  Part part;
  RateAdapter<kMaxBlockSize> adapter;
  float p[kParamCount];
  float note = 60.0f, strength = 0.8f;
  bool gate = false, note_mode = false;
  float blow_level = 0.0f, strike_level = 0.0f;
};

namespace {
float Clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

void ApplyPatch(Handle* h) {
  Patch* patch = h->part.mutable_patch();
  const float* p = h->p;
  patch->exciter_envelope_shape = Clamp(p[kContour], 0.0f, 1.0f);
  patch->exciter_bow_level = Clamp(p[kBow], 0.0f, 1.0f);
  patch->exciter_blow_level = Clamp(p[kBlow], 0.0f, 1.0f);
  patch->exciter_strike_level = Clamp(p[kStrike], 0.0f, 1.0f);
  patch->exciter_bow_timbre = Clamp(p[kBowTimbre], 0.0f, 0.9995f);
  patch->exciter_blow_meta = Clamp(p[kFlow], 0.0f, 0.9995f);
  patch->exciter_blow_timbre = Clamp(p[kBlowTimbre], 0.0f, 0.9995f);
  patch->exciter_strike_meta = Clamp(p[kMallet], 0.0f, 0.9995f);
  patch->exciter_strike_timbre = Clamp(p[kStrikeTimbre], 0.0f, 0.995f);
  patch->resonator_geometry = Clamp(p[kGeometry], 0.0f, 0.9995f);
  patch->resonator_brightness = Clamp(p[kBrightness], 0.0f, 0.9995f);
  patch->resonator_damping = Clamp(p[kDamping], 0.0f, 0.9995f);
  patch->resonator_position = Clamp(p[kPosition], 0.0f, 0.9995f);
  patch->space = Clamp(p[kSpace], 0.0f, 2.0f);
}

float NoteValue(const Handle* h) {
  const float* p = h->p;
  float coarse = std::floor(Clamp(p[kCoarse], 0.0f, 1.0f) * 60.0f + 0.5f);
  float x = Clamp(p[kFine], -1.0f, 1.0f);
  float fine = x * std::fabs(x) * 2.0f;  // +/- 2 semitones, finer near the centre
  return h->note_mode ? h->note + (coarse - 30.0f) + fine : coarse + 30.0f + fine;
}

void NoiseGate(float* x, float* level, size_t n) {
  const float kThreshold = 0.00003f;
  for (size_t i = 0; i < n; ++i) {
    float error = x[i] * x[i] - *level;
    *level += error * (error > 0.0f ? 0.1f : 0.0001f);
    float gain = *level <= kThreshold ? (1.0f / kThreshold) * *level : 1.0f;
    x[i] *= gain;
  }
}
}  // namespace

Handle* Create() { return new Handle(); }
void Destroy(Handle* h) { delete h; }

void Init(Handle* h, double host_rate) {
  std::memset(h->reverb_buffer, 0, sizeof(h->reverb_buffer));
  h->part.Init(h->reverb_buffer);
  uint32_t seed[3] = { 0x4c45454cu, 0x4f4f2121u, 0x5f454c45u };
  h->part.Seed(seed, 3);
  const float defaults[kParamCount] = {
    0.5f, 0.0f, 0.0f, 0.8f,      // contour, bow, blow, strike
    0.5f, 0.0f, 0.0f,            // coarse, fine, fm amount
    0.5f, 0.5f,                  // flow, mallet
    0.5f, 0.5f, 0.5f,            // timbres
    0.4f, 0.5f, 0.6f, 0.3f, 0.4f,// geometry, brightness, damping, position, space
    0.0f, 0.0f, 0.0f, 0.0f };    // model, easter, fm, note mode
  std::memcpy(h->p, defaults, sizeof(defaults));
  h->note_mode = false; h->gate = false;
  h->blow_level = h->strike_level = 0.0f;
  h->adapter.Init(kSampleRate, host_rate);
  ApplyPatch(h);
}

void Set(Handle* h, int param, float value) {
  if (param < 0 || param >= kParamCount) return;
  h->p[param] = value;
  if (param == kModel) {
    int m = static_cast<int>(value + 0.5f);
    h->part.set_resonator_model(static_cast<ResonatorModel>(m < 0 ? 0 : m > 2 ? 2 : m));
  } else if (param == kEaster) {
    h->part.set_easter_egg(value > 0.5f);
  } else if (param == kNoteMode) {
    h->note_mode = value > 0.5f;
  }
}

void NoteOn(Handle* h, float midi_note, float velocity) {
  h->note = midi_note;
  h->strength = Clamp(velocity, 0.0f, 1.0f);
  h->note_mode = true;
  h->gate = true;
}

void Gate(Handle* h, bool on) { h->gate = on; }

void Process(Handle* h, const float* blow_in, const float* strike_in,
             float* out_l, float* out_r, size_t frames) {
  ApplyPatch(h);
  PerformanceState s;
  s.gate = h->gate;
  s.note = NoteValue(h);
  s.modulation = Clamp(h->p[kFm], -60.0f, 60.0f);
  s.strength = h->strength;
  h->adapter.Process(blow_in, strike_in, out_l, out_r, frames,
      [h, &s](const float* a, const float* b, float* l, float* r) {
        float blow[kMaxBlockSize], strike[kMaxBlockSize];
        float main[kMaxBlockSize], aux[kMaxBlockSize];
        std::memcpy(blow, a, sizeof(blow));
        std::memcpy(strike, b, sizeof(strike));
        NoiseGate(blow, &h->blow_level, kMaxBlockSize);
        NoiseGate(strike, &h->strike_level, kMaxBlockSize);
        h->part.Process(s, blow, strike, main, aux, kMaxBlockSize);
        // The module's left output carries aux, the right one the main signal.
        for (size_t i = 0; i < kMaxBlockSize; ++i) { l[i] = aux[i]; r[i] = main[i]; }
      });
}

float ExciterLevel(Handle* h) { return h->part.exciter_level(); }
float ResonatorLevel(Handle* h) { return h->part.resonator_level(); }

}  // namespace leeloo
