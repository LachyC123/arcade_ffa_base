// See hear.mjs.
#include "stage.h"
#include <atomic>
#include <mutex>
#include <optional>
#include <set>
#define private public
#include "../../Source/HaldenWorks/Core/HwMixer.h"
using namespace hw;
struct Told : Sound { using Sound::Sound; void knock(const char* n, double g, double r, double d) override { note(std::string("knock_") + n) << g << r << d; } };
int main() {
	Stage S; S.hang(); World& w = S.g.world; Told a; a.world = &w; dice.s = 5;
	for (int i = 0; i < 400; i++) { const double ex = -9 + rnd() * 34, ez = 5 - rnd() * 45, px = -9 + rnd() * 34, py = 0.2 + rnd() * 1.6, pz = 5 - rnd() * 45, t = rnd() * 6.28; V3 e(ex, 1.4, ez), p(px, py, pz); if (i % 9 == 0) { p = e; p.x += 0.5; } a.ear = e; a.fwd = V3(-std::sin(t), 0, -std::cos(t)); a.right = V3(-a.fwd.z, 0, a.fwd.x); const Heard h = a.hear(p); const auto s = a.spot(h, 1 + (i % 3) * 0.4, i % 4 ? 0 : 1500); Put("hear" + std::to_string(i)) << h.p << h.d << h.g << h.lp << h.vis; Put("spot" + std::to_string(i)) << s.near_ << s.back << s.top << s.pan; }
	noted = 0; a.luck.s = 9; Desk::Dials d, last; for (int i = 0; i < 1500; i++) { const double t = i / 60.0, dt = i % 7 == 3 ? 1.0 / 40 : 1.0 / 60; V3 p(std::sin(t * 0.9) * 3, 1.4 + std::sin(t * 9) * 0.04, -t * (i > 700 ? 3.4 : 0.8)); if (i == 1100) p.x += 9; const Q4 q = Q4::yxz(std::sin(t * 3.1) * 0.4 * std::max(0.0, std::sin(t * 0.5)), std::sin(t * 2.3) * 1.6 * std::max(0.0, std::sin(t * 0.7)), std::sin(t * 4) * 0.1);
		d = Desk::Dials(); d.rubTop = i % 400 > 300 ? 0.7 : 0; a.move(dt, M4::comp(p, q), d); if (d.rubTop < 100) d = last; last = d; if (i % 3 == 0) Put("dials" + std::to_string(i)) << d.rub[0] << d.rub[1] << d.rubRate << d.rubTop << d.wind << a.W << a.peak; }
}
