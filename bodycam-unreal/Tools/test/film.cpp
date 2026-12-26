// Lets one soldier walk every way with the gun up, and writes down where the joints are: film.py draws them. Needs Import/data/moves.hwb (Tools/moves).
#include "stage.h"
#include "draw.h"
#ifdef _WIN32
#define QUIET "NUL"
#else
#define QUIET "/dev/null"
#endif
using namespace hw;
struct Walker : Body { double want = 0, dir = 0, crouch = 0, face0 = 0; bool aims = true; Walker(Game& g, const char* m) : Body(g, m, V3(), 0, true, false) { armour = 0.7; }
	void brain(double dt) override { state = Mood::GUARD; low = damp(low, crouch, 5, dt); way = V3(std::sin(face0 + dir), 0, std::cos(face0 + dir)); const V3 look(pos.x + std::sin(face0) * 9, 1.5, pos.z + std::cos(face0) * 9); orient(dt, aims ? &look : nullptr, aims, false); steer(dt, want); } };
int main(int argc, char** argv) {
	ToldAudio audio; ToldFx fx; ToldHost host; ToldGame g(host, audio, fx); if (!std::freopen(QUIET, "w", stdout)) return 1; g.people.load(file("../../Import/data/people.hwb")); const bool plain = argc > 1 && argv[1][0] == '0'; if (!plain && !g.people.more(file(argc > 2 ? argv[2] : "../../Import/data/moves.hwb"))) { std::fprintf(stderr, "no moves\n"); return 2; } g.fluid = !plain; g.wounds = true;
	Doll doll; const char* model = argc > 3 ? argv[3] : nullptr; const std::string to = argc > 4 ? argv[4] : "."; const bool drawn = model && doll.load(model); std::vector<Doll::Sheet> pages; int made = 0; if (drawn) for (int i = 0; i < 4; i++) pages.emplace_back(8 * 190, 5 * 300);
	struct Case { const char* n; int arm; double want, dir, low; bool aims; double turn; }; const double q = PI / 4;
	const Case L[] = {{"pistol stand", 0, 0, 0, 0, true, 0}, {"pistol fwd", 0, 1.5, 0, 0, true, 0}, {"pistol fwd left", 0, 1.5, q, 0, true, 0}, {"pistol left", 0, 1.5, 2 * q, 0, true, 0}, {"pistol back left", 0, 1.5, 3 * q, 0, true, 0}, {"pistol back", 0, 1.5, 4 * q, 0, true, 0}, {"pistol right", 0, 1.5, -2 * q, 0, true, 0}, {"pistol calm", 0, 1.5, 0, 0, false, 0}, {"pistol run", 0, 2.9, 0, 0, false, 0}, {"pistol crouch", 0, 1.1, 0, 0.95, true, 0},
		{"rifle stand", 1, 0, 0, 0, true, 0}, {"rifle fwd", 1, 1.5, 0, 0, true, 0}, {"rifle left", 1, 1.5, 2 * q, 0, true, 0}, {"rifle back", 1, 1.5, 4 * q, 0, true, 0}, {"rifle right", 1, 1.5, -2 * q, 0, true, 0}, {"rifle calm", 1, 1.5, 0, 0, false, 0}, {"rifle run", 1, 2.9, 0, 0, false, 0}, {"rifle crouch", 1, 1.1, 2 * q, 0.95, true, 0}, {"rifle turn", 1, 0, 0, 0, true, 1.5}, {"pistol turn", 0, 0, 0, 0, true, 1.5}};
	static const char* const J[] = {"Pelvis", "Spine", "Spine1", "Spine2", "Neck", "Head", "L_Clavicle", "L_UpperArm", "L_Forearm", "L_Hand", "R_Clavicle", "R_UpperArm", "R_Forearm", "R_Hand", "L_Thigh", "L_Calf", "L_Foot", "L_Toe0", "R_Thigh", "R_Calf", "R_Foot", "R_Toe0"};
	std::fprintf(stderr, "{\"joints\":["); for (size_t i = 0; i < std::size(J); i++) std::fprintf(stderr, "%s\"%s\"", i ? "," : "", J[i]); std::fprintf(stderr, "],\"ride\":{"); { bool f1 = true; const Film& F = g.people.film; for (size_t i = 0; i < F.ride.size(); i++) if (const Clip& k = g.people.clips[(size_t)F.first + i]; k.speed > 0 && k.name.find("Walk") != std::string::npos) { std::fprintf(stderr, "%s\"%s\":[", f1 ? "" : ",\n", k.name.c_str()); f1 = false; for (int e = 0; e < 12; e++) { float a = 0, b = 0; for (auto& r : F.ride[i].at) { a = std::min(a, r[e]); b = std::max(b, r[e]); } std::fprintf(stderr, "%s%.4f", e ? "," : "", b - a); } std::fprintf(stderr, "]"); } }
	std::fprintf(stderr, "},\"cases\":["); bool first = true;
	for (const Case& c : L) {
		dice.s = 11; g.time = 0; Walker b(g, "Soldier1"); b.want = c.want; b.dir = c.dir; b.crouch = c.low; b.aims = c.aims; b.seed = 3; if (c.arm) b.issue(); g.crowd.clear(); g.crowd.push_back(&b); double slide = 0, planted = 0, kink = 0, off = 0; int n = 0; V3 was[2], ws[22][2]; std::string out;
		for (int i = 0; i < 480; i++) {
			g.tick(1.0 / 60); if (c.turn != 0 && i == 300) b.face0 = c.turn; b.update(1.0 / 60); if (i < 300) { for (int s = 0; s < 2; s++) was[s] = b.rig.toe[s]->at(); for (size_t k = 0; k < std::size(J); k++) { ws[k][1] = ws[k][0]; ws[k][0] = b.rig.B(J[k]).at() - b.pos; } continue; }
			for (int s = 0; s < 2; s++) { const V3 t = b.rig.toe[s]->at(); if (b.legs.feet[s].on) { slide += hypot2(t.x - was[s].x, t.z - was[s].z); planted += 1.0 / 60; } was[s] = t; }
			for (size_t k = 0; k < std::size(J); k++) { const V3 p = b.rig.B(J[k]).at() - b.pos; kink = std::max(kink, (p - ws[k][0] * 2 + ws[k][1]).len() * 3600); ws[k][1] = ws[k][0]; ws[k][0] = p; } for (int s = 0; s < 2; s++) { const Hold& H = (c.arm ? rifle::GRIP : GRIP)[s]; off = std::max(off, (b.gunM * H.p).dist(b.rig.hand[s]->at())); }
			if (drawn && i % 9 == 0 && (i - 300) / 9 < 8) { Doll::Sheet& sh = pages[(size_t)(made / 5)]; const double a = b.yaw + 0.75; const Doll::View v = Doll::view(b.pos, V3(std::sin(a) * 4.2, 1.5, std::cos(a) * 4.2), (i - 300) / 9 * 190, made % 5 * 300, 190, 300); Doll::floor(sh, v, b.pos); doll.draw(sh, v, b.rig); if (c.arm) { Doll::bar(sh, v, b.gunM, V3(-0.30, -0.05, -0.018), V3(0.55, 0.075, 0.018), 95); Doll::bar(sh, v, b.gunM, V3(0.55, 0.075, -0.009), V3(0.93, 0.10, 0.009), 40); Doll::bar(sh, v, b.gunM, V3(0.05, 0.11, -0.016), V3(0.21, 0.145, 0.016), 30); } else Doll::bar(sh, v, b.gunM, V3(-0.03, 0.03, -0.013), V3(0.17, 0.065, 0.013), 35); }
			if (i % 6 == 0 && n < 20) { char t[80]; out += n++ ? ",[" : "["; for (size_t k = 0; k < std::size(J); k++) { const V3 p = b.rig.B(J[k]).at() - b.pos; std::snprintf(t, sizeof t, "%s[%.3f,%.3f,%.3f]", k ? "," : "", p.x, p.y, p.z); out += t; } const V3 a = b.gunM.pos() - b.pos, m = b.gunM * (c.arm ? rifle::MUZZLE : V3(0.17, 0.05, 0)) - b.pos; std::snprintf(t, sizeof t, ",[%.3f,%.3f,%.3f],[%.3f,%.3f,%.3f]]", a.x, a.y, a.z, m.x, m.y, m.z); out += t; }
		}
		std::fprintf(stderr, "%s{\"name\":\"%s\",\"speed\":%.2f,\"slide\":%.3f,\"kink\":%.0f,\"hand\":%.3f,\"film\":%.2f,\"yaw\":%.2f,\"frames\":[%s]}", first ? "" : ",\n", c.n, b.speed, planted > 0 ? slide / planted : 0, kink, off, b.showFilm(), b.yaw, out.c_str()); first = false; made++;
	}
	for (size_t i = 0; i < pages.size(); i++) pages[i].save(to + "/walk" + std::to_string(i) + ".ppm");
	std::fprintf(stderr, "]}\n"); return 0;
}
