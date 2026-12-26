// How still the sights are: standing in the open, with something under the gun and with something beside it, for the pistol and the rifle. Then one shot, and how far the barrel climbs.   sh aim.sh
#include <cstdlib>
#include "stage.h"
#include "../../Source/HaldenWorks/Core/HwRules.h"
#include "../../Source/HaldenWorks/Core/HwPlayer.h"
using namespace hw;
struct BoxHost : ToldHost { World* w = nullptr; Hit ray(const V3& o, const V3& d, double reach) override { return w->boxRay(o, d, reach); } };
int main(int argc, char** argv) {
	if (!std::freopen("/dev/null", "w", stdout)) return 1; const char* moves = argc > 1 ? argv[1] : nullptr;
	for (int arm = 0; arm < 2; arm++) for (int where = 0; where < 4; where++) {
		ToldAudio audio; ToldFx fx; BoxHost host; Rules g{host, audio, fx}; const Json layout = Json::parse(words("../../Import/data/layout.json")); g.people.load(file("../../Import/data/people.hwb")); g.fluid = where < 3; if (g.fluid && moves) g.people.more(file(moves)); g.world.load(layout); host.w = &g.world; Doors doors(g, layout); g.doors = &doors; dice.s = 5;
		g.you = std::make_unique<Player>(g, g.people.bodies["Arms"]); g.me = g.you.get(); g.you->shell = std::make_unique<Fallen>(g, "Officer", true); Player& P = *g.me; P.pose0 = Pose0::vest(); P.both = true; P.pick = arm; P.reset(V3(12, 0, -12), 0);
		Input in; in.aim = true; for (int i = 0; i < 90; i++) { g.step(1.0 / 60, in); P.health = 100; } const V3 f = P.gunM * V3(arm ? 0.50 : 0.05, 0, 0); Box b{}; b.c = 1; b.s = 0; b.x = f.x + (where == 2 ? 0.16 : 0); b.y = -f.z; b.hx = where == 2 ? 0.05 : 0.6; b.hy = where == 2 ? 0.05 : 0.10; b.z0 = 0; b.z1 = where == 2 ? 2.2 : f.y - 0.12; b.r = std::hypot(b.hx, b.hy); if (where == 1 || where == 2) g.world.boxes.push_back(&b);
		auto look = [&](double& y, double& p) { const V3 d = normV(Q4::rot(P.gunM) * V3(1, 0, 0)); y = std::atan2(-d.x, -d.z); p = std::asin(d.y); }; double sy = 0, sp = 0, sy2 = 0, sp2 = 0, held = 0, rested = 0, y, p; int n = 0; for (int i = 0; i < 60 * 14; i++) { g.step(1.0 / 60, in); if (i < 60) continue; look(y, p); sy += y; sp += p; sy2 += y * y; sp2 += p * p; n++; held += P.hush > 0.5; rested += P.prop > 0.5; }
		const double wob = std::sqrt(std::max(0.0, sy2 / n - sy * sy / n / n + sp2 / n - sp * sp / n / n)); look(y, p); const double p0 = p; double up = 0; in.fire = true; g.step(1.0 / 60, in); in.fire = false; for (int i = 0; i < 40; i++) { look(y, p); up = std::max(up, p - p0); g.step(1.0 / 60, in); }
		std::fprintf(stderr, "%-7s %-22s wanders %.3f degrees; rested %3.0f%%, breath held %3.0f%% of the time; one shot lifts it %.1f degrees, %d fired\n", arm ? "rifle" : "pistol", where == 0 ? "in the open" : where == 1 ? "over a ledge" : where == 2 ? "against a post" : "as in the web game", wob * 57.296, 100 * rested / n, 100 * held / n, up * 57.296, g.shots);
	}
}
