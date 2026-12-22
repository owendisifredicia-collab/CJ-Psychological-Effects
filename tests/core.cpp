#include "../src/effects.hpp"
#include <cassert>
#include <limits>
int main() {
    cjfx::Engine e;
    assert(e.level() == 0 && e.effect() == cjfx::Effect::None);
    e.event(99); assert(e.level() == 4);
    e.event(std::numeric_limits<float>::quiet_NaN()); assert(e.level() == 4);
    for (int i = 0; i < 200; ++i) e.tick(0.25f);
    assert(e.level() < 4);
    e.event(-99); assert(e.level() == 0);
}
