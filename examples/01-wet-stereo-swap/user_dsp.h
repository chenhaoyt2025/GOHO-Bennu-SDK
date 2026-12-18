#pragma once
#include <cstddef>
// Only the wet output changes. The caller retains the dry input.
template<class Frame>
inline bool SwapWet(const Frame* in, Frame* out, std::size_t n) {
  if (!in || !out || in == out) return false;
  for (std::size_t i=0; i<n; ++i) {
    out[i].l = in[i].r;
    out[i].r = in[i].l;
  }
  return true;
}
#define GOHO_BENNU_CUSTOM_WET_PROCESS(input,output,count,...) SwapWet(input,output,count)
