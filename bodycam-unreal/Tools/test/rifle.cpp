// Runs the rifle through its movements and writes down where everything is, one line of JSON per picture. Tools/test/rifle.py draws them, so holds and movements can be judged without the engine.
#include "stage.h"
using namespace hw;
static void mat(const char* n, const M4& m) { std::printf(",\"%s\":[", n); for (int i = 0; i < 16; i++) std::printf("%s%.6g", i ? "," : "", m.e[i]); std::printf("]"); }
int main(int argc, char** argv) {
	const std::string what = argc > 1 ? argv[1] : "hold"; const double from = argc > 2 ? atof(argv[2]) : 0, to = argc > 3 ? atof(argv[3]) : 0, every = argc > 4 ? atof(argv[4]) : 0; dice.s = argc > 5 ? atoi(argv[5]) : 5; 
	Stage S; ToldGame& g = S.g; S.hang(); Player P(g, g.people.bodies["Arms"]); P.both = true; P.pick = what == "pistol" ? 0 : 1; P.pose0 = Pose0::vest(); P.team = "us"; P.nojam = true; g.me = &P; V3 spot; double far1 = 0; for (double x = -14; x < 24; x += 1.5) for (double z = -44; z < 6; z += 1.5) { const V3 p(x, 1.4, z); if (!g.world.walkable(x, z)) continue; double d = 0; while (d < 16 && g.world.clear(p, p.with({0, 0, -1}, d + 1), 0.4)) d += 1; if (d > far1) { far1 = d; spot = {x, 0, z}; } }
	std::fprintf(stderr, "%g %g free %g\n", spot.x, spot.z, far1); P.reset(spot, 0); double T = 0;
	auto show = [&](const std::string& n) {
		std::printf("@{\"name\":\"%s\",\"t\":%.3f,\"arm\":%d,\"ammo\":%d,\"mags\":%d,\"in\":%d,\"ads\":%.3f,\"act\":\"%s\"", n.c_str(), T, P.arm, P.ammo, P.mags, P.chambered, P.ads, P.act ? P.act->name.c_str() : ""); mat("cam", g.cam.m); mat("gun", P.gunM); const rifle::Rifle& R = P.rfl; mat("bolt", R.bolt()); mat("tail", R.tail());
		std::printf(",\"trig\":%.4g,\"slide\":%.4g,\"mag\":%d,\"held\":%d,\"brass\":%d,\"round\":%d", R.trig, P.gun.slide, P.arm ? R.mag : P.gun.mag, P.held, R.brass, R.round); mat("heldM", P.heldM); const V3 c = R.riding ? R.coming() : rifle::TOP, e = R.spent(); std::printf(",\"coming\":[%.5g,%.5g,%.5g,%.5g],\"spent\":[%.5g,%.5g,%.5g],\"back\":%.4g", c.x, c.y, c.z, R.riding ? R.nose() : 0, e.x, e.y, e.z, R.back);
		std::printf(",\"bones\":{"); bool first = true; for (auto& b : P.rig.list) { std::printf("%s\"%s\":[", first ? "" : ",", b->name.c_str()); first = false; for (int i = 0; i < 16; i++) std::printf("%s%.6g", i ? "," : "", b->w.e[i]); std::printf("]"); } std::printf("}}\n");
	};
	Input I; bool roll = false; double next = from; auto run = [&](double sec, const std::string& n = "") { for (double e = T + sec; T < e - 1e-6;) { const double dt = 1.0 / 60; g.tick(dt); P.update(dt, I); I.fire = I.reload = I.check_ = I.other = false; I.arm = -1; T += dt; if (roll && every > 0 && T >= next - 1e-6 && T <= to + 1e-6) { show(what); next += every; } } if (!n.empty()) show(n); };
	if (what == "hold") { run(2, "rest"); P.shock(0.3); run(0.9, "hip"); I.aim = true; run(1.6, "aim"); I.aim = false; run(0.7); I.moveY = 1; run(0.8, "walk"); I.sprint = true; run(1.3, "run1"); run(0.18, "run2"); I = Input(); P.aimPitch = -0.6; run(0.9, "down"); P.wantCrouch = true; run(0.9, "low"); }
	else if (what == "shot") { P.shock(0.4); I.aim = argc <= 6; run(1.5); T = 0; next = from; roll = true; I.fire = true; run(2.4); }
	else if (what == "last") { P.shock(0.4); P.ammo = 0; run(1.5); T = 0; next = from; roll = true; I.fire = true; run(1.4); }
	else if (what == "load") { P.shock(0.4); run(1.0); P.ammo = 0; I.fire = true; run(1.5); T = 0; next = from; roll = true; I.reload = true; run(6); }
	else if (what == "peek") { run(1.0); T = 0; next = from; roll = true; I.check_ = true; run(2.5); }
	else if (what == "swap") { P.shock(0.3); run(1.0); T = 0; next = from; roll = true; I.other = true; run(1.6); I.other = true; run(2.2); }
	else if (what == "kick") { P.shock(0.4); I.aim = argc <= 6; run(1.5); I.fire = true; const double p0 = std::asin((P.gunQ * V3(1, 0, 0)).y), y0 = std::atan2(-(P.gunQ * V3(1, 0, 0)).x, -(P.gunQ * V3(1, 0, 0)).z), z0 = (g.cam.m.inv() * P.gunM.pos()).z, c0 = P.pitch; for (int i = 0; i < 60; i++) { run(1.0 / 60); const V3 d = P.gunQ * V3(1, 0, 0), f = g.cam.q * V3(0, 0, -1); std::fprintf(stderr, "%3.0f ms  muzzle up %5.2f  left %5.2f  back %4.1f cm  picture up %5.2f %s\n", (i + 1) * 1000 / 60.0, (std::asin(d.y) - p0) * 180 / PI, angDiff(std::atan2(-d.x, -d.z), y0) * 180 / PI, ((g.cam.m.inv() * P.gunM.pos()).z - z0) * 100, (std::asin(f.y) - c0) * 180 / PI, P.act ? P.act->name.c_str() : ""); } }
	else if (what == "pistol") { P.shock(0.3); run(1.0, "pistol"); }
}
