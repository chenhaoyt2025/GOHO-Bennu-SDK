#include <cassert>
#include <cstddef>
#include "user_dsp.h"
struct Frame { float l, r; };
int main() {
  Frame in[2]={{1,10},{-2,20}}, dry[2]={{1,10},{-2,20}}, out[2]={};
  assert(SwapWet(in,out,2));
  for (std::size_t i=0;i<2;++i) {
    assert(out[i].l==dry[i].r && out[i].r==dry[i].l);
    assert(in[i].l==dry[i].l && in[i].r==dry[i].r);
  }
  assert(!SwapWet(in,in,2));
  assert(!SwapWet(static_cast<const Frame*>(nullptr),out,2));
  assert(!SwapWet(in,static_cast<Frame*>(nullptr),2));
  assert(SwapWet(in,out,0));
}
