// The third gun: a pump-action 12 gauge with a short barrel and six spare shells on its side. Every pull sends nine lead balls, each of them a bullet of its own (Rules::volley), and then
// the left hand has to work the fore-end: back, and the empty hull jumps out to the right; forward, with the next shell in front of it. It is loaded one shell at a time, from underneath,
// and can be fired at any moment in between. Not in the web game. Gun space as for the other two, the trigger in the same place: +X muzzle, +Y up, +Z right. Tools/export/shotgun.py is the drawing.
#pragma once
#include <string>
#include "HwRifle.h"
namespace hw { namespace pump {
using rifle::Grasp; using rifle::mixG; using rifle::Work;
inline constexpr V3 MUZZLE{0.669, 0.079, 0}, PORT{0.160, 0.082, 0.019}, FACE{0.199, 0.079, 0}, MOUTH{0.199, 0.0502, 0}, HINGE{0.044, 0.048, 0}, BUTT{-0.302, -0.012, 0}; // PORT: where the hulls come out; FACE: the bolt's front when it is shut, and the back end of the chamber; MOUTH: where the tube under the barrel begins; HINGE: what the lifter turns on
inline constexpr V3 EYE{0.030, 0.1135, 0}, POST{0.6475, 0.1135, 0}, LAMP{0.6445, 0.063, -0.0305}; // the ring you look through, the post at the far end, the lamp on the left of the tube
constexpr double TRAVEL = 0.089, LIVE = 0.0585, FIRED = 0.0695; constexpr int TUBE = 5, SADDLE = 6, BELT = 12; // shells under the barrel, on the side of the gun, on the belt
/** Nine balls of 8.4 mm and three and a half grams at 404 m/s. PUNCH: the whole load next to a pistol bullet, for whatever it knocks over. SPREAD: how far each strays from the line, one standard deviation, in radians: a fist at five metres, a dinner plate at fifteen, a chest at twenty-five. */
constexpr int PELLETS = 9; constexpr double PUNCH = 4.4, SPREAD = 0.0046;
/** Right hand round the wrist of the stock, left hand round the ribbed fore-end. First the soldiers' hands, then your own, closed on the real shape finger by finger. */
inline constexpr Hold OWN[2] = {{{0.3498, -0.0092, -0.0424}, {0.626, 0.235, 0.744}, {0.754, -0.425, -0.5}}, {{-0.1017, 0.0319, 0.0599}, {0.940, -0.165, -0.298}, {0.247, 0.933, 0.263}}}, GRIP[2] = {{{0.3458, -0.0132, -0.0384}, {0.626, 0.235, 0.744}, {0.754, -0.425, -0.5}}, {{-0.0943, 0.0391, 0.0542}, {0.940, -0.165, -0.298}, {0.247, 0.933, 0.263}}};
inline const double CURL_L[4][3] = {{32, 46, 32}, {56, 38, 30}, {73, 37, 26}, {75, 27, 19}}, THUMB_L[3][3] = {{0.29, 0.13, 0.95}, {0.70, -0.50, 0.50}, {0.70, -0.50, 0.51}}, CURL_R[4][3] = {{-11, 5, -3}, {60, 83, 44}, {74, 76, 44}, {83, 84, 50}}, THUMB_R[3][3] = {{0.64, 0.69, 0.35}, {0.74, 0.12, 0.66}, {0.67, -0.20, 0.71}}, TRIGGER[3] = {-16, 34, 25}, SPLAY[2] = {23, -1};
/** A hand with a shell in it, seen from the shell: the brass at the origin, the shell along +X, the palm below it. */
inline const Grasp SHELL = {{-0.0236, -0.0784, -0.0668}, {0.571, 0, 0.821}, {0.808, -0.178, -0.562}, {{79, 49, 29}, {73, 69, 40}, {60, 63, 39}, {50, 57, 40}}, {{0.52, -0.26, 0.82}, {0.09, -0.95, 0.31}, {0.06, -0.97, 0.25}}};
/** Where a shell is: its brass, the way it points, and the side the palm is on. */
struct Slug { V3 p, a, palm; Q4 q() const { const V3 x = normV(a); V3 y = -palm; y.addK(x, -y.dot(x)).norm(); return basisQ(x, x.cross(y)); } M4 m() const { return M4::comp(p, q()); } };
/** One of the six in the saddle: brass down, on the left of the receiver, the front one first. */
inline Slug saddle(int i) { return {{0.0535 + 0.0242 * i, 0.0362, -0.0311}, {0, 1, 0}, {0, 0, -1}}; }
/** The hand that holds it there. */
inline Grasp holding(const Slug& s) { const Q4 q = s.q(); Grasp o = SHELL; o.p = s.p + q * SHELL.p; o.f = normV(q * SHELL.f); o.s = normV(q * SHELL.s); return o; }

/** What the picture needs. back: how far the fore-end is drawn; lift: the ramp that brings a shell up, 0 down to 1; side: shells left in the saddle; hull: a fired one is still in there; live: a good one is; riding: one is on its way up. */
struct Shotgun { double back = 0, trig = 0, lift = 0; int side = SADDLE; bool hull = false, live = true, riding = false; M4 w; bool shut() const { return back < 0.02; }
	/** The bolt follows the fore-end after a finger's width of play, in which it unlocks. */
	double drawn() const { return clamp((back - 0.10) / 0.90, 0, 1); } V3 slide() const { return {-TRAVEL * back, 0, 0}; } V3 bolt() const { return {-TRAVEL * drawn(), 0, 0}; }
	/** What the claw on the bolt holds: a hull or a live shell. */
	M4 claw() const { return M4::comp(FACE + bolt(), Q4()); } double ramp() const { return lift * 0.21; }
	/** The next one, from the tube over the ramp into the chamber. */
	M4 coming() const { const double k = 1 - back, up = smooth(clamp(k / 0.42, 0, 1)), x = std::max(0.122, FACE.x + bolt().x + 0.001); return M4::comp({x, lerp(0.047, FACE.y, up), 0}, Q4::axis({0, 0, 1}, 0.16 * std::sin(up * PI))); }
};
/** Working it, in the rifle's words. FULL: after a shot. OPEN: nothing left to push in, so it stays back. SHUT: from there. PEEK: a hand's breadth, to see brass. */
inline double drawn(int kind, double u) {
	struct Beat { double t, b; }; static const std::vector<Beat> B[4] = {{{0, 0}, {0.08, 0}, {0.42, 1}, {0.50, 1}, {0.84, 0}, {1, 0}}, {{0, 0}, {0.16, 0}, {0.70, 1}, {1, 1}}, {{0, 1}, {0.22, 1}, {0.76, 0}, {1, 0}}, {{0, 0}, {0.22, 0}, {0.40, 0.46}, {0.66, 0.46}, {0.80, 0}, {1, 0}}}; const auto& b = B[kind]; size_t i = 0; while (i + 2 < b.size() && b[i + 1].t <= u) i++;
	const double e = clamp((u - b[i].t) / (b[i + 1].t - b[i].t), 0, 1); return lerp(b[i].b, b[i + 1].b, lerp(e * e, smooth(e), 0.55)); // thrown, not placed: it arrives with speed and stops dead
}
/** The hands on it with the fore-end drawn that far. */
inline Hold front(const Hold& h, double back) { Hold o = h; o.p.x -= TRAVEL * back; return o; }
inline Work stock(const Hold& h) { Work o; o.p = h.p; o.f = normV(h.f); o.s = normV(h.s); std::memcpy(o.curl, CURL_R, sizeof o.curl); std::memcpy(o.thumb, THUMB_R, sizeof o.thumb); return o; }
} // namespace pump

// ------------------------------------------------------------------ what differs from gun to gun
/** 0 the pistol, 1 the rifle, 2 the shotgun. Two of them have a stock and go to the shoulder. */
enum Arm { PISTOL, RIFLE, SHOTGUN, ARMS };
/** Everything the rest of the game wants to know about a gun without asking which one it is. `heavy`: what one round does next to the pistol's. `prop`: what it is called when it lies on the floor. */
struct Make { V3 muzzle, lamp, port, fore; const Hold *own, *grip; const double (*curlL)[3], (*thumbL)[3], (*curlR)[3], (*thumbR)[3]; int full, spare; double punch, splay; const char *prop, *mag; };
inline const Make& make(int arm) {
	static const Make M[ARMS] = {{MUZZLE, {0.168, 0.0245, 0}, EJECT, {0.05, -0.03, 0}, OWN_GRIP, GRIP, CURL[0], THUMB[0], CURL_TRIGGER, THUMB[1], 8, 6, 1, 0, "gun", "mag"},
		{rifle::MUZZLE, rifle::LAMP, rifle::PORT, {0.50, 0.02, 0}, rifle::OWN, rifle::GRIP, rifle::CURL_L, rifle::THUMB_L, rifle::CURL_R, rifle::THUMB_R, rifle::MAG, rifle::MAGS, rifle::PUNCH, 10, "rifle", "box"},
		{pump::MUZZLE, pump::LAMP, pump::PORT, {0.44, 0.02, 0}, pump::OWN, pump::GRIP, pump::CURL_L, pump::THUMB_L, pump::CURL_R, pump::THUMB_R, pump::TUBE, pump::SADDLE + pump::BELT, pump::PUNCH, pump::SPLAY[0], "shotgun", "shell"}}; return M[arm];
}
/** What somebody lets go of when they drop this gun; for the shotgun with the number of shells still on its side: "shotgun:4". */
inline std::string dropped(int arm, const pump::Shotgun& s) { return arm == SHOTGUN ? std::string("shotgun:") + std::to_string(s.side) : std::string(make(arm).prop); }
} // namespace hw
