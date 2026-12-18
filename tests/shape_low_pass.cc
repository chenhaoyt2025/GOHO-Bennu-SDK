#include <cassert>
#include <cmath>
#include "user_dsp.h"

struct Frame { float l; float r; };

int main() {
  constexpr unsigned n = 64;
  Frame x[n]{}, floor[n]{}, ceiling[n]{}, below[n]{};
  x[0].l = 1.0f;
  goho_example::StereoLowPass a, b, c;
  assert(!a.Process(x, x, n, 48000.0f, 0.5f));
  assert(!a.Process(x, floor, n, 0.0f, 0.5f));
  assert(a.Process(x, floor, n, 48000.0f, 0.0f));
  assert(b.Process(x, ceiling, n, 48000.0f, 1.0f));
  assert(c.Process(x, below, n, 48000.0f, -20.0f));
  assert(ceiling[0].l > floor[0].l * 20.0f);
  for (auto i = 0u; i < n; ++i) {
    assert(floor[i].r == 0.0f && ceiling[i].r == 0.0f);
    assert(below[i].l == floor[i].l);
    assert(std::isfinite(ceiling[i].l));
  }
  assert(x[0].l == 1.0f);  // The dry buffer is not touched.
}
