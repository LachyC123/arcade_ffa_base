// Lamps on their chains. Two metres of chain and a heavy shade make a slow pendulum: the draught through the broken roof never lets it rest, a shot
// nearby gives it a nudge, an explosion throws it about, and a bullet sets it swinging and turning. Not in the web game, so it uses none of its dice.
#pragma once
#include "HwMath.h"
namespace hw {
class Hanging {
public:
	/** top: where the chain is fixed; len: from there to the middle of its weight; tilt: how far it leans, as a small turn about x and z; turn: about itself. */
	struct Lamp { V3 top; double len = 1.7, wide = 0.42, k = 0; double x = 0, z = 0, vx = 0, vz = 0, turn = 0, vt = 0; bool lit = false, broken = false;
		Q4 q() const { const V3 a{x, 0, z}; const double l = a.len(); return (l > 1e-6 ? Q4::axis(a * (1 / l), l) : Q4()) * Q4::axis(V3(0, 1, 0), turn); }
		V3 middle() const { return top + q() * V3(0, -len, 0); } };
	std::vector<Lamp> all; double t = 0;
	void add(const V3& top, double len, double wide) { Lamp L; L.top = top; L.len = len; L.wide = wide; L.k = top.x * 0.7 + top.z * 1.3; all.push_back(L); }
	/** Air on the move from somewhere: speed in metres a second where it starts. */
	void push(const V3& from, double reach, double speed) { for (Lamp& L : all) { V3 a = L.middle() - from; const double d = a.len(); if (d > reach || d < 1e-3) continue; a.mul(1 / d); const double k = speed * (1 - d / reach); kick(L, a * k, (hash(L.k + t) - 0.5) * k); } }
	/** A bullet. Returns which lamp it met, or -1. */
	int hit(const V3& p, const V3& dir) { for (size_t i = 0; i < all.size(); i++) { Lamp& L = all[i]; V3 a = p - L.middle(); if (a.len() > L.wide + 0.5) continue; const double arm = clamp((L.top.y - p.y) / L.len, 0.2, 1.3); kick(L, dir * (0.75 * arm), clamp((a.x * dir.z - a.z * dir.x) * 7, -2.6, 2.6)); return (int)i; } return -1; }
	/** Everything still and whole again. */
	void reset() { for (Lamp& L : all) { L.x = L.z = L.vx = L.vz = L.turn = L.vt = 0; L.broken = false; } }
	void update(double dt) {
		t += dt; for (Lamp& L : all) {
			const double w2 = 9.81 / L.len, g1 = 0.5 + 0.5 * noise1(t * 0.13, 31 + L.k), wx = (noise1(t * 0.55, 32 + L.k) + 0.35) * g1 * 0.17, wz = noise1(t * 0.47, 33 + L.k) * g1 * 0.13; // gusts
			const int n = std::max(1, (int)std::ceil(dt / 0.01)); const double h = dt / n; for (int i = 0; i < n; i++) { L.vx += (-w2 * std::sin(L.x) - 0.085 * L.vx + wz) * h; L.vz += (-w2 * std::sin(L.z) - 0.085 * L.vz + wx) * h; L.x += L.vx * h; L.z += L.vz * h; L.vt += (-1.1 * L.turn - 0.22 * L.vt) * h; L.turn += L.vt * h; }
			const double far1 = std::sqrt(L.x * L.x + L.z * L.z); if (far1 > 0.7) { const double k = 0.7 / far1; L.x *= k; L.z *= k; L.vx *= 0.5; L.vz *= 0.5; }
		}
	}
private:
	static double hash(double x) { return hash1(std::floor(x * 91.7) + 5); }
	static void kick(Lamp& L, const V3& v, double spin) { L.vz += v.x / L.len; L.vx -= v.z / L.len; L.vt += spin; } // v: how fast its middle is sent off
};
} // namespace hw
