#include <cassert>
#include "goho_core/control/engine_indicator.h"
int main() {
  using namespace goho::control;
  EngineIndicator lamp;
  const EngineLight cases[] = {{{11,22,33},EnginePattern::kSteady},
    {{44,55,66},EnginePattern::kSlow},{{77,88,99},EnginePattern::kFast},
    {{0,0,0},EnginePattern::kOff}};
  assert(lamp.Update(0,100,cases,4).blue==33);
  assert(lamp.Update(1,110,cases,4).red==44);
  assert(lamp.Update(1,609,cases,4).red==44);
  assert(lamp.Update(1,610,cases,4).red==0);
  assert(lamp.Update(1,1110,cases,4).red==44);
  assert(lamp.Update(2,1111,cases,4).green==88);
  assert(lamp.Update(2,1236,cases,4).green==0);
  assert(lamp.Update(3,0xfffffff0U,cases,4).red==48);
  assert(lamp.Update(3,104U,cases,4).red==0);
  assert(lamp.Update(4,104U,cases,4).blue==0);
  assert(lamp.Update(0,105U,cases,4).blue==33);
  assert(lamp.Update(3,106U,cases,4).green==48);
}
