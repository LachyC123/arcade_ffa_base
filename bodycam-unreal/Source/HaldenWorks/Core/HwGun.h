// The pistol: slide, hammer and trigger, and how hands hold it (weapon.js). Gun space: +X muzzle, +Y up, +Z right-hand side.
#pragma once
#include "HwRig.h"
namespace hw {
inline constexpr V3 MUZZLE{0.172, 0.0665, 0}, EJECT{0.020, 0.078, -0.006}; // out of the open top and, unlike almost every other pistol, to the left
constexpr double SLIDE_OPEN = 0.011, SLIDE_SHUT = 0.031, SLIDE_TRAVEL = 0.041, CAUGHT = 0.40;
struct Hold { V3 p, f, s; }; // wrist position, knuckle direction, index-side direction
inline constexpr Hold GRIP[2] = {{{-0.047, -0.025, -0.050}, {0.84, -0.16, 0.36}, {0.24, 0.95, -0.14}}, {{-0.067, 0.024, 0.027}, {0.93, -0.26, -0.13}, {0.27, 0.96, 0.05}}};
inline const double CURL[2][4][3] = {{{52, 74, 38}, {56, 78, 42}, {60, 80, 44}, {62, 82, 46}}, {{-7, 6, 5}, {60, 88, 52}, {64, 90, 54}, {66, 92, 56}}}; // first of the right hand: the finger lying straight along the frame
inline const double CURL_TRIGGER[4][3] = {{14, 62, 30}, {60, 88, 52}, {64, 90, 54}, {66, 92, 56}}, GUN_SPLAY[2] = {20, 15};
inline const double THUMB[2][3][3] = {{{0.74, 0.62, 0.10}, {0.96, 0.26, 0.02}, {0.99, 0.10, 0.08}}, {{0.62, 0.30, 0.72}, {0.93, 0.10, 0.36}, {0.99, -0.06, 0.12}}};
// Your own hands have their own bones, so their own hold.
inline constexpr Hold OWN_GRIP[2] = {{{-0.043, -0.021, -0.054}, {0.964, -0.077, 0.256}, {0.121, 0.98, -0.159}}, {{-0.0744, 0.0168, 0.0327}, {0.995, -0.096, 0.006}, {0.096, 0.994, -0.045}}};
inline const double OWN_CURL_R[4][3] = {{-4, 10, 8}, {60, 88, 52}, {64, 90, 54}, {66, 92, 56}}, OWN_TRIGGER[3] = {0, 95, 50}, OWN_SPLAY[2] = {12, 5};

struct Pistol {
	double slide = 0, trig = 0, held = 0, cyc = -1; bool locked = false, jammed = false, seen = true, mag = true, round = false; M4 w; V3 magAt; Q4 magQ; // what the picture needs: where the gun is, how far the slide is back, where the magazine sits
	void fire(bool last, bool jam = false) { cyc = 0; locked = last; trig = 1; jammed = jam; }
	void release() { locked = false; }
	void update(double dt) {
		// A locked-breech 9 mm throws its slide back in about 11 ms and the spring takes about 20 ms to shut it.
		if (cyc >= 0) { cyc += dt; double t = cyc; if (t < SLIDE_OPEN) slide = 1 - std::pow(1 - t / SLIDE_OPEN, 1.5); else if (locked) { slide = 0.92; cyc = -1; } else if (t < SLIDE_SHUT) { slide = 1 - std::pow((t - SLIDE_OPEN) / (SLIDE_SHUT - SLIDE_OPEN), 1.3); if (jammed && slide < CAUGHT) { slide = CAUGHT; cyc = -1; } } else if (t < SLIDE_SHUT + 0.012) slide = 0.045 * std::sin((t - SLIDE_SHUT) / 0.012 * PI); else { slide = 0; cyc = -1; } }
		else { double goal = locked ? 0.92 : held != 0 ? held : jammed ? CAUGHT : 0; slide += (goal - slide) * (1 - std::exp(-dt * 90)); }
		trig = std::max(0.0, trig - dt * 9);
	}
	double back() const { return SLIDE_TRAVEL * slide; } double hammer() const { return 0.9 * std::min(1.0, slide * 2); } double trigger() const { return -0.35 * trig; }
};
struct Reach { V3 p; Q4 q; double k = 0; bool poled = false; V3 pole; };
/** Pull one hand onto the gun. `over` lets reloads and gestures move it away. */
inline V3 holdGun(Rig& rig, int side, const M4& gun, const V3& pole, const Reach* over = nullptr, const Hold* grips = GRIP) {
	const Hold& g = grips[side]; Q4 gq = Q4::rot(gun); V3 hp = gun * g.p; Q4 hq = rig.handQuat(side, gq * g.f, gq * g.s); if (over && over->k > 0) { hp.lerp(over->p, over->k); hq.slerp(over->q, over->k); } return rig.solve(side, hp, hq, pole);
}
} // namespace hw
