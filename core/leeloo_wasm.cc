// WebAssembly glue: one global instance and shared I/O buffers.
#include "leeloo_api.h"

namespace {
leeloo::Handle* h = nullptr;
const int kMax = 4096;
float in_a[kMax], in_b[kMax], out_l[kMax], out_r[kMax];
}  // namespace

extern "C" {
void ll_init(double rate) { if (!h) h = leeloo::Create(); leeloo::Init(h, rate); }
float* ll_in_a() { return in_a; }
float* ll_in_b() { return in_b; }
float* ll_out_l() { return out_l; }
float* ll_out_r() { return out_r; }
void ll_set(int p, float v) { leeloo::Set(h, p, v); }
void ll_note_on(float n, float vel) { leeloo::NoteOn(h, n, vel); }
void ll_gate(int on) { leeloo::Gate(h, on != 0); }
void ll_process(int n) {
  if (n > kMax) n = kMax;
  leeloo::Process(h, in_a, in_b, out_l, out_r, static_cast<size_t>(n));
}
float ll_exciter_level() { return leeloo::ExciterLevel(h); }
float ll_resonator_level() { return leeloo::ResonatorLevel(h); }
}
