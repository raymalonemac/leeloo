// Runs a fixed-rate, fixed-block DSP engine at any host sample rate and any
// host block size. Inputs are resampled linearly, outputs with 4-point Hermite.
// No allocation: all buffers are fixed arrays.
#ifndef RATE_ADAPTER_H_
#define RATE_ADAPTER_H_

#include <cstddef>
#include <cstring>

template <size_t kBlock, size_t kCap = 16384>
class RateAdapter {
 public:
  void Init(double engine_rate, double host_rate) {
    step_in_ = host_rate / engine_rate;    // host samples per engine sample
    step_out_ = engine_rate / host_rate;   // engine samples per host sample
    in_n_ = 0; in_pos_ = 0.0;
    out_n_ = 0; out_pos_ = 1.0;
  }

  // render(const float* a, const float* b, float* l, float* r) renders kBlock
  // engine samples. in_a / in_b may be null.
  template <typename Render>
  void Process(const float* in_a, const float* in_b, float* out_l, float* out_r,
               size_t n, Render render) {
    while (n > 0) {
      size_t chunk = n > 2048 ? 2048 : n;
      ProcessChunk(in_a, in_b, out_l, out_r, chunk, render);
      if (in_a) in_a += chunk;
      if (in_b) in_b += chunk;
      out_l += chunk; out_r += chunk; n -= chunk;
    }
  }

 private:
  template <typename Render>
  void ProcessChunk(const float* in_a, const float* in_b, float* out_l, float* out_r,
                    size_t n, Render render) {
    for (size_t i = 0; i < n && in_n_ < kCap; ++i) {
      in_a_[in_n_] = in_a ? in_a[i] : 0.0f;
      in_b_[in_n_] = in_b ? in_b[i] : 0.0f;
      ++in_n_;
    }
    for (size_t i = 0; i < n; ++i) {
      while (static_cast<size_t>(out_pos_) + 3 >= out_n_ && out_n_ + kBlock <= kCap) {
        float a[kBlock], b[kBlock];
        for (size_t k = 0; k < kBlock; ++k) {
          size_t j = static_cast<size_t>(in_pos_);
          float f = static_cast<float>(in_pos_ - static_cast<double>(j));
          a[k] = Lerp(in_a_, j, f);
          b[k] = Lerp(in_b_, j, f);
          in_pos_ += step_in_;
        }
        render(a, b, out_l_ + out_n_, out_r_ + out_n_);
        out_n_ += kBlock;
      }
      out_l[i] = Hermite(out_l_, out_pos_);
      out_r[i] = Hermite(out_r_, out_pos_);
      out_pos_ += step_out_;
    }
    // Drop consumed samples (keep one behind the read point for interpolation).
    size_t drop_out = out_pos_ >= 1.0 ? static_cast<size_t>(out_pos_) - 1 : 0;
    if (drop_out > out_n_) drop_out = out_n_;
    if (drop_out) {
      std::memmove(out_l_, out_l_ + drop_out, (out_n_ - drop_out) * sizeof(float));
      std::memmove(out_r_, out_r_ + drop_out, (out_n_ - drop_out) * sizeof(float));
      out_n_ -= drop_out; out_pos_ -= static_cast<double>(drop_out);
    }
    size_t drop_in = static_cast<size_t>(in_pos_);
    if (drop_in > in_n_) drop_in = in_n_;
    if (drop_in) {
      std::memmove(in_a_, in_a_ + drop_in, (in_n_ - drop_in) * sizeof(float));
      std::memmove(in_b_, in_b_ + drop_in, (in_n_ - drop_in) * sizeof(float));
      in_n_ -= drop_in; in_pos_ -= static_cast<double>(drop_in);
    }
  }

  float Lerp(const float* v, size_t j, float f) const {
    float x0 = j < in_n_ ? v[j] : 0.0f;
    float x1 = j + 1 < in_n_ ? v[j + 1] : x0;
    return x0 + (x1 - x0) * f;
  }

  float Hermite(const float* v, double pos) const {
    long i = static_cast<long>(pos);
    float f = static_cast<float>(pos - static_cast<double>(i));
    long n = static_cast<long>(out_n_);
    auto at = [&](long k) { return v[k < 0 ? 0 : k >= n ? n - 1 : k]; };
    float xm1 = at(i - 1), x0 = at(i), x1 = at(i + 1), x2 = at(i + 2);
    float c = (x1 - xm1) * 0.5f;
    float v0 = x0 - x1;
    float w = c + v0;
    float a = w + v0 + (x2 - x0) * 0.5f;
    float b = w + a;
    return (((a * f) - b) * f + c) * f + x0;
  }

  double step_in_ = 1.0, step_out_ = 1.0;
  float in_a_[kCap], in_b_[kCap];
  size_t in_n_ = 0;
  double in_pos_ = 0.0;
  float out_l_[kCap], out_r_[kCap];
  size_t out_n_ = 0;
  double out_pos_ = 1.0;
};

#endif  // RATE_ADAPTER_H_
