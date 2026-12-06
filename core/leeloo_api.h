// Leeloo: opaque C++ API around the Elements DSP (MIT, Emilie Gillet).
// Hosts (JUCE plugin, WebAssembly glue) only see this header.
#ifndef LEELOO_API_H_
#define LEELOO_API_H_

#include <cstddef>

namespace leeloo {

enum Param {
  kContour = 0, kBow, kBlow, kStrike,       // exciter
  kCoarse, kFine, kFmAmount,                // pitch (coarse 0..1 = 5 octaves, fine -1..1)
  kFlow, kMallet,                           // blow meta, strike meta
  kBowTimbre, kBlowTimbre, kStrikeTimbre,
  kGeometry, kBrightness, kDamping, kPosition, kSpace,
  kModel,        // 0 modal, 1 string, 2 strings
  kEaster,       // 1 = "ominous" voice
  kFm,           // pitch modulation in semitones (LFO, bend)
  kNoteMode,     // 1 = played notes set the pitch
  kParamCount
};

struct Handle;
Handle* Create();
void Destroy(Handle* h);
void Init(Handle* h, double host_rate);
void Set(Handle* h, int param, float value);
void NoteOn(Handle* h, float midi_note, float velocity);
void Gate(Handle* h, bool on);
// Two exciter inputs (blow, strike; may be null), stereo output at host rate.
void Process(Handle* h, const float* blow_in, const float* strike_in,
             float* out_l, float* out_r, size_t frames);
float ExciterLevel(Handle* h);
float ResonatorLevel(Handle* h);

}  // namespace leeloo

#endif  // LEELOO_API_H_
