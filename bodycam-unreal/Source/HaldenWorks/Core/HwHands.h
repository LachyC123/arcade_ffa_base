// Left-hand choreography (hands.js). Every action is a list of hand poses in gun space or body space with timing jitter,
// so no two reloads look the same. Which list is used depends on how stressed the wearer is.
#pragma once
#include "HwShotgun.h"
namespace hw {
struct Palm;
enum Space { GUN, CAM, LENS }; // LENS moves with the picture, so fingers on the camera stay put in it while the world turns
struct Fingers { double c[4][3]; }; struct Thumb { double d[3][3]; };
struct HandPose { Space space = GUN; V3 p, f, s; Hand h{}; double lift = 0; bool hasQ = false; Q4 q; HandPose& curl(const Fingers& c) { std::memcpy(h.curl, c.c, sizeof h.curl); return *this; } HandPose& thumb(const Thumb& t) { std::memcpy(h.thumb, t.d, sizeof h.thumb); return *this; } };
struct HKey { double t; HandPose pose; bool in = false; }; struct Ev { double t; std::string name; };
/** One thing a hand does. gun: how the gun is brought in, [x, y, z, pitch, yaw, roll]. body: what the chest does. cam: what the hand does to the camera. */
struct Act { std::string name, kind, stage; double dur = 0; std::vector<HKey> keys; std::vector<Ev> events; std::vector<Key> gun, body, cam; bool reload = false, stay = false; Palm* palm = nullptr; bool on = false; int k = 0; double aim = 1; int stroke = -1, to = -1; std::vector<Key> slug; }; // aim: how much of raised sights it leaves; stroke: which way it works the bolt; to: the gun it changes to; slug: the way of a shell into the shotgun once the gun guides it, brass and direction
/** Where a hand is right now, and how much of it is taken away from the gun. */
struct HandAt { V3 p; Q4 q; double k = 0, lift = 0; Hand h{}; };

inline const Fingers F_OPEN{{{14, 16, 8}, {12, 16, 8}, {14, 18, 10}, {18, 22, 12}}}, F_LOOSE{{{26, 34, 18}, {30, 38, 20}, {34, 42, 22}, {38, 46, 24}}}, F_MAG{{{20, 26, 12}, {52, 62, 30}, {58, 68, 34}, {60, 70, 36}}}, F_FIST{{{70, 90, 50}, {72, 92, 50}, {74, 92, 50}, {76, 92, 50}}}, F_FLAT{{{5, 9, 6}, {3, 8, 5}, {4, 9, 6}, {7, 12, 8}}};
inline const Thumb TH_OPEN{{{0.55, 0.75, 0.25}, {0.7, 0.68, 0.1}, {0.8, 0.58, 0.05}}}, TH_MAG{{{0.45, 0.55, 0.7}, {0.72, 0.3, 0.62}, {0.85, 0.1, 0.5}}};
/** From wrist position, knuckle direction and palm direction, left hand. */
inline HandPose handPose(Space sp, const V3& p, const V3& f, V3 palm, const Fingers& c, const Thumb& t) { HandPose o; o.space = sp; o.p = p; o.f = normV(f); palm.addK(o.f, -palm.dot(o.f)).norm(); o.s = palm.cross(o.f).norm(); o.curl(c).thumb(t); return o; }
struct Poses { HandPose grip, in, belt, slide, radio, clip, reach, flex, point, low; };
/** Which gun you hold: 0 the pistol, 1 the rifle, 2 the shotgun, and how far that one's fore-end is drawn. The left hand starts from it and comes back to it. */
inline int inHands = 0; inline double foreBack = 0;
inline const Poses& POSE() {
	static const Poses P = [] { Poses o; o.grip.p = OWN_GRIP[0].p; o.grip.f = normV(OWN_GRIP[0].f); o.grip.s = normV(OWN_GRIP[0].s); std::memcpy(o.grip.h.curl, CURL[0], sizeof o.grip.h.curl); std::memcpy(o.grip.h.thumb, THUMB[0], sizeof o.grip.h.thumb);
		o.in = handPose(GUN, {-0.052, -0.150, -0.048}, {0.16, 0.92, 0.34}, {-0.55, 0.25, 0.79}, F_MAG, TH_MAG); // where the hand is when the magazine is seated
		o.belt = handPose(CAM, {-0.205, -0.50, -0.06}, {0.05, -0.92, -0.35}, {0.95, 0, 0.25}, F_LOOSE, TH_OPEN);
		o.slide = handPose(GUN, {-0.098, 0.100, -0.066}, {0.66, -0.04, 0.75}, {0.03, -1, 0.10}, {{{40, 56, 30}, {44, 58, 30}, {48, 60, 32}, {50, 62, 32}}}, TH_OPEN); o.slide.lift = 1; // over the top, elbow up and out
		o.radio = handPose(CAM, {-0.215, -0.105, -0.045}, {-0.15, 0.93, 0.32}, {0.35, 0.2, 0.9}, {{{8, 10, 6}, {62, 70, 38}, {66, 74, 40}, {70, 78, 42}}}, TH_MAG);
		o.clip = handPose(LENS, {-0.143, -0.114, -0.060}, {0.65, 0.66, -0.37}, {0.68, -0.38, 0.62}, {{{20, 26, 14}, {24, 30, 16}, {28, 34, 18}, {34, 40, 20}}}, TH_OPEN);
		o.reach = handPose(CAM, {-0.185, -0.165, -0.165}, {0.50, 0.70, -0.50}, {0.70, -0.42, 0.58}, F_LOOSE, TH_OPEN); o.flex = handPose(CAM, {-0.135, -0.150, -0.285}, {0.10, 0.55, -0.83}, {0.55, -0.70, -0.25}, F_LOOSE, TH_OPEN);
		o.point = handPose(CAM, {-0.150, -0.060, -0.390}, {0.12, 0.10, -0.98}, {0.75, -0.62, 0}, F_OPEN, TH_OPEN); o.low = handPose(CAM, {-0.23, -0.46, -0.20}, {0.1, -0.75, -0.65}, {0.95, 0, 0.1}, F_LOOSE, TH_OPEN); return o; }();
	static const Poses R = [] { Poses o = P; o.grip.p = rifle::OWN[0].p; o.grip.f = normV(rifle::OWN[0].f); o.grip.s = normV(rifle::OWN[0].s); std::memcpy(o.grip.h.curl, rifle::CURL_L, sizeof o.grip.h.curl); std::memcpy(o.grip.h.thumb, rifle::THUMB_L, sizeof o.grip.h.thumb);
		o.in.space = GUN; o.in.p = rifle::BOX.p; o.in.f = normV(rifle::BOX.f); o.in.s = normV(rifle::BOX.s); std::memcpy(o.in.h.curl, rifle::BOX.curl, sizeof o.in.h.curl); std::memcpy(o.in.h.thumb, rifle::BOX.thumb, sizeof o.in.h.thumb); return o; }(); // the box magazine lies in the palm, fingers up its far side
	static Poses G = [] { Poses o = P; o.grip.p = pump::OWN[0].p; o.grip.f = normV(pump::OWN[0].f); o.grip.s = normV(pump::OWN[0].s); std::memcpy(o.grip.h.curl, pump::CURL_L, sizeof o.grip.h.curl); std::memcpy(o.grip.h.thumb, pump::THUMB_L, sizeof o.grip.h.thumb); return o; }(); if (inHands == SHOTGUN) { G.grip.p.x = pump::OWN[0].p.x - pump::TRAVEL * foreBack; return G; } // the hand stays on the fore-end, wherever that is
	return inHands ? R : P;
}
inline HandPose off(HandPose b, double dx = 0, double dy = 0, double dz = 0) { b.p.add({dx, dy, dz}); return b; }
inline HandPose off(HandPose b, double dx, double dy, double dz, const Fingers& c) { return off(b, dx, dy, dz).curl(c); }
inline const V3 MAG_AXIS = normV({0.262, 0.965, 0});
inline HandPose along(double d, double dx = 0, double dz = 0) { if (inHands) return off(POSE().in, -0.12 * d + dx, -0.99 * d, dz); return off(POSE().in, -MAG_AXIS.x * d + dx, -MAG_AXIS.y * d, dz); }
using D6 = std::vector<double>; inline const D6 ZERO6{0, 0, 0, 0, 0, 0}, ZERO3{0, 0, 0};

/** Builds one reload. stress 0..1, empty = slide locked, noMag = resuming after an interrupted reload. */
inline Act makeReload(double stress, bool empty, bool noMag) {
	Act A; A.name = "reload"; A.reload = true; const Poses& P = POSE(); double T = 1.12 - 0.46 * clamp(stress * 1.25, 0, 1), t = 0; auto j = [] { return rand(0.92, 1.1); };
	const bool steady = stress < 0.32, quick = !steady && stress < 0.68, frantic = !steady && !quick; A.kind = steady ? "steady" : quick ? "quick" : "frantic";
	auto key = [&](double dt, const HandPose& p, bool in = false) { t += dt * T * j(); A.keys.push_back({t, p, in}); return t; }; auto e = [&](double at, const char* n) { A.events.push_back({at, n}); }; auto g = [&](double at, const D6& v) { A.gun.push_back({at, v}); };
	// Nobody frames a reload for a chest camera. It is done by feel, eyes on the threat: usually half
	// out of the bottom of the picture, often jammed up against the lens, now and then in plain view.
	double f = rnd() + stress * 0.12; const bool clear = f < 0.24, low = !clear && f < 0.70; A.stage = clear ? "clear" : low ? "low" : "close"; D6 tilt;
	if (clear) tilt = {rand(-0.05, -0.022), rand(0.070, 0.115), rand(-0.095, -0.055), rand(0.26, 0.42), rand(0.12, 0.28), rand(0.36, 0.74)};
	else if (low) tilt = {rand(-0.055, 0.035), rand(-0.045, 0.030), rand(0.01, 0.075), rand(0.08, 0.34), rand(0.08, 0.38), rand(0.25, 0.75)};
	else tilt = {rand(-0.045, 0.030), rand(0.045, 0.105), rand(0.065, 0.115), rand(0.18, 0.46), rand(0.05, 0.40), rand(0.25, 0.80)};
	D6 bt{rand(-0.055, 0.02), rand(0.02, 0.085), rand(-0.075, 0.03)}; for (double& v : bt) v *= 0.75 + stress * 0.7; A.body = {{0, ZERO3}, {0.32 * T, bt}}; // the chest turns towards the pouch and rocks with the work, and the picture goes with it
	D6 hold = tilt; for (size_t i = 0; i < 6; i++) hold[i] += rand(-0.02, 0.02) * (i > 2 ? 2 : 0.4);
	g(0, ZERO6); key(0, P.grip); key(0.07, off(P.grip, -0.01, -0.03, -0.035, F_LOOSE)); if (!noMag) e(0.10 * T, "release"); g(0.24 * T, tilt);
	key(steady ? 0.40 : 0.30, P.belt); e(t - 0.02, "grab"); key(steady ? 0.13 : 0.06, off(P.belt, 0.01, -0.02, 0.01, F_MAG));
	const bool dropIt = frantic && chance(0.28);
	if (dropIt) { key(0.22, off(P.belt, 0.08, 0.20, -0.13, F_MAG)); e(t, "slip"); key(0.10, off(P.belt, 0.07, 0.15, -0.12, F_OPEN)); key(0.20, P.belt); e(t, "grab"); key(0.06, off(P.belt, 0, 0, 0, F_MAG)); } // the magazine slips on the way up
	{ double a = rand(-0.012, 0.012), b = rand(-0.012, 0.006); key(steady ? 0.40 : 0.29, along(0.125, a, b)); }
	const bool fumble = !dropIt && ((frantic && chance(0.6)) || (quick && chance(0.14)));
	if (fumble) for (int n = chance(0.3) ? 2 : 1; n--;) { // misses the well, clacks off the lip
		double a = rand(0.014, 0.024) * (rnd() < 0.5 ? -1 : 1), b = rand(-0.012, 0.012); key(0.09, along(0.088, a, b)); e(t, "clack"); D6 v = hold; for (size_t i = 0; i < 6; i++) v[i] += rand(-1, 1) * (i > 2 ? 0.10 : 0.008); g(t, v);
		a = rand(-0.01, 0.01); b = rand(-0.01, 0.01); key(0.12, along(0.128, a, b)); key(0.05, along(0.118));
	}
	key(0.09, along(0.085)); g(t, hold); { D6 v = bt; for (double& x : v) x *= rand(-0.35, 0.5); A.body.push_back({t, v}); }
	if (frantic || chance(0.35)) { key(0.09, along(0.012)); key(0.06, along(0.034)); key(0.05, P.in); } else key(0.13, P.in, true);
	e(t, "seat"); { D6 v = hold; v[1] += 0.016; v[3] += 0.05; g(t + 0.03, v); } key(steady ? 0.10 : 0.05, off(P.in, 0, 0.002, 0));
	if (empty) {
		if (!steady && chance(0.5)) { e(t + 0.07, "drop"); key(0.10, along(0.02, 0, -0.03)); } // thumb on the slide stop
		else { g(t + 0.16 * T, {hold[0] * 0.6, hold[1] - 0.060, hold[2] - 0.035, rand(0.06, 0.16), rand(0.04, 0.14), rand(0.12, 0.26)}); key(0.24, off(P.slide, 0, 0.012, 0)); key(0.05, P.slide); key(0.07, off(P.slide, -0.036, 0.004, 0)); e(t, "drop"); key(0.07, off(P.slide, -0.075, 0.03, -0.02, F_OPEN)); }
	}
	g(t + 0.05 * T, D6(A.gun.back().v)); key(0.21, off(P.grip, 0.004, -0.012, -0.02, F_LOOSE)); key(0.08, P.grip); if (frantic) { key(0.07, off(P.grip, 0, -0.006, -0.008)); key(0.07, P.grip); }
	g(t, ZERO6); A.body.push_back({t, ZERO3}); A.dur = t; return A;
}
/** Pulls the magazine out far enough to see the rounds, looks, and seats it again. */
inline Act magCheck() {
	const HandPose &G = POSE().grip, &I = POSE().in; Act A; A.name = "check"; A.dur = 1.95; A.gun = {{0, ZERO6}, {0.32, {-0.035, 0.055, 0.10, 0.30, 0.34, 0.74}}, {1.55, {-0.030, 0.050, 0.10, 0.26, 0.30, 0.70}}, {2.0, ZERO6}};
	A.keys = {{0, G}, {0.30, along(0.004, 0, -0.012)}, {0.40, I}, {0.62, along(0.052)}, {1.22, along(0.050, 0.002, 0.002)}, {1.40, I}, {1.52, I}, {1.90, G}}; A.events = {{0.40, "unseat"}, {0.85, "read"}, {1.40, "seatcheck"}}; return A;
}
inline Act simpleAct(const char* name, double dur, std::vector<HKey> keys, std::vector<Ev> events = {}, std::vector<Key> gun = {}) { Act A; A.name = name; A.dur = dur; A.keys = std::move(keys); A.events = std::move(events); if (gun.empty()) A.gun = {{0, ZERO6}, {dur, ZERO6}}; else A.gun = std::move(gun); return A; }
/** Re-seats the support hand after a string of fire. */
inline Act regrip() { const HandPose& G = POSE().grip; double a = rand(0.8, 1.3); return simpleAct("regrip", 0.5, {{0, G}, {0.13, off(G, -0.012 * a, -0.020 * a, -0.036 * a, F_OPEN).thumb(TH_OPEN)}, {0.24, off(G, 0.012, -0.008, -0.026, F_LOOSE)}, {0.40, off(G, 0.002, 0.002, 0.001)}, {0.5, G}}, {{0.08, "cloth"}}, {{0, ZERO6}, {0.2, {0.004, -0.008, 0.012, -0.03, 0.01, -0.05}}, {0.5, ZERO6}}); }
/** Takes hold of the camera and works it round on its clip. The picture goes with the hand and never comes back quite where it was. */
inline Act adjustCamera(double slipP = 0, double slipR = 0) {
	const Poses& P = POSE(); double s = sign(-slipR); if (s == 0) s = rnd() < 0.5 ? 1 : -1; int n = std::abs(slipR) + std::abs(slipP) > 0.06 || chance(0.35) ? 2 : 1; auto hold = [&](double x, double y, double z) { return off(P.clip, x, y, z); };
	std::vector<HKey> k{{0, P.grip}, {0.12, off(P.grip, -0.014, -0.034, 0.010, F_LOOSE)}, {0.46, P.reach}, {0.64, hold(0, 0, 0)}}; std::vector<Key> cam{{0, ZERO6}, {0.62, ZERO6}, {0.70, {0.028, 0.018, 0.010 * s, 0, 0, 0.004}}}; std::vector<Ev> ev{{0.62, "lensGrab"}}; double t = 0.72;
	for (int i = 0; i < n; i++) { double a = rand(0.10, 0.16) * (i ? 0.45 : 1), up = rand(-0.05, 0.045); ev.push_back({t + 0.03, "lensCreak"}); t += rand(0.22, 0.30); k.push_back({t, hold(0.003 * s, 0.003, 0)}); cam.push_back({t, {up, 0.022 * s, a * s, 0.003, 0.004, 0}}); t += rand(0.24, 0.36); k.push_back({t, hold(-0.002 * s, 0, 0)}); cam.push_back({t, {up * -0.4, -0.014 * s, -a * 0.4 * s, -0.002, 0, 0}}); }
	t += 0.18; k.push_back({t, hold(0, 0, 0)}); cam.push_back({t, {0.008, 0, 0, 0, -0.003, 0.005}}); ev.push_back({t, "lensPress"}); cam.push_back({t + 0.16, ZERO6}); k.push_back({t + 0.24, P.reach}); k.push_back({t + 0.60, off(P.grip, -0.010, -0.022, 0.004, F_LOOSE)}); k.push_back({t + 0.72, P.grip});
	Act A = simpleAct("adjust", t + 0.72, k, ev, {{0, ZERO6}, {0.45, {0.022, -0.045, 0.035, -0.26, -0.12, -0.10}}, {t, {0.018, -0.042, 0.035, -0.22, -0.08, -0.07}}, {t + 0.65, ZERO6}}); A.cam = cam; return A;
}
/** The rifle's bolt, worked by the right hand. While it is at it the rifle comes down from the eye and leans over to the left, where the hand can get at it. */
inline Act workBolt(int kind, double T, double ads) {
	Act A; A.name = "bolt"; A.stroke = kind; A.dur = T; A.stay = true; const HandPose& G = POSE().grip; A.keys = {{0, G}, {T, G}}; A.aim = kind == rifle::PEEK ? 0 : 0.18; auto e = [&](double u, const char* n) { A.events.push_back({u * T, n}); }; const double k = rand(0.85, 1.15), a = lerp(1, 0.75, ads);
	if (kind == rifle::FULL) { e(0.29, "boltUp"); e(0.41, "boltBack"); e(0.55, "boltFeed"); e(0.635, "boltHome"); e(0.75, "boltDown"); } else if (kind == rifle::OPEN) { e(0.47, "boltUp"); e(0.67, "boltBack"); } else if (kind == rifle::SHUT) { e(0.42, "boltFeed"); e(0.545, "boltHome"); e(0.71, "boltDown"); } else { e(0.26, "boltUp"); e(0.35, "boltPeek"); e(0.72, "boltSlip"); e(0.81, "boltDown"); }
	const D6 low{rand(-0.030, -0.012) * a, rand(-0.040, -0.018) * a, rand(-0.055, -0.030) * a, rand(0.02, 0.10) * k, rand(0.10, 0.20) * k, rand(-0.34, -0.20) * k}; auto by = [&](double z, double p, double y, double r) { D6 v = low; v[2] += z; v[3] += p; v[4] += y; v[5] += r; return v; };
	if (kind == rifle::SHUT) A.gun = {{0, ZERO6}, {0.26 * T, low}, {0.54 * T, by(-0.012, -0.03, 0.02, 0)}, {0.72 * T, by(0, 0.01, -0.02, 0.10)}, {T, ZERO6}}; else if (kind == rifle::OPEN) A.gun = {{0, ZERO6}, {0.28 * T, low}, {0.50 * T, by(0, 0.05, -0.03, -0.12)}, {0.68 * T, by(0.022, 0.06, -0.04, -0.06)}, {T, ZERO6}};
	else A.gun = {{0, ZERO6}, {0.17 * T, low}, {0.30 * T, by(0, 0.05, -0.03, -0.12)}, {0.42 * T, by(0.022, 0.06, -0.04, -0.06)}, {0.64 * T, by(-0.014, -0.03, 0.02, -0.02)}, {0.77 * T, by(0, 0.01, -0.02, 0.09)}, {T, ZERO6}};
	A.body = {{0, ZERO3}, {0.30 * T, {rand(-0.02, 0.01), -0.025 * k, 0.030 * k}}, {0.45 * T, {0.012, -0.040 * k, 0.018 * k}}, {0.68 * T, {-0.010, 0.012, -0.010}}, {T, ZERO3}}; return A;
}
/** The left hand with a shell in it, wherever that shell is in gun space. */
inline HandPose onShell(const pump::Slug& s) { const rifle::Grasp g = pump::holding(s); HandPose o; o.p = g.p; o.f = g.f; o.s = g.s; std::memcpy(o.h.curl, g.curl, sizeof o.h.curl); std::memcpy(o.h.thumb, g.thumb, sizeof o.h.thumb); return o; }
/** The shotgun's fore-end, worked by the left hand that is on it anyway. The butt stays in the shoulder; the whole gun jerks back with the hand, dips, and is thrown forward again. */
inline Act workPump(int kind, double T, double ads) {
	Act A; A.name = "bolt"; A.stroke = kind; A.dur = T; A.stay = true; const HandPose& G = POSE().grip; A.keys = {{0, G}, {T, G}}; A.aim = kind == rifle::PEEK ? 0 : kind == rifle::FULL ? 0.86 : 0.55; auto e = [&](double u, const char* n) { A.events.push_back({u * T, n}); }; const double a = lerp(1, 0.55, ads), k = rand(0.8, 1.2) * a, s = rand(-0.4, 1);
	if (kind == rifle::FULL) { e(0.08, "pumpBack"); e(0.41, "pumpOut"); e(0.53, "pumpHome"); e(0.83, "pumpShut"); } else if (kind == rifle::OPEN) { e(0.17, "pumpBack"); e(0.69, "pumpOut"); } else if (kind == rifle::SHUT) { e(0.22, "pumpHome"); e(0.75, "pumpShut"); } else { e(0.22, "pumpEase"); e(0.42, "pumpPeek"); e(0.66, "pumpHome"); e(0.79, "pumpShut"); }
	const D6 back{-0.006 * k, -0.012 * k, 0.026 * a, -0.050 * k, 0.026 * k * s, 0.060 * k}, fwd{0.004 * k, 0.004 * k, -0.020 * a, 0.026 * k, -0.018 * k * s, -0.030 * k};
	if (kind == rifle::FULL) A.gun = {{0, ZERO6}, {0.10 * T, {0, 0.002, -0.004, 0.006, 0, 0}}, {0.40 * T, back}, {0.52 * T, back}, {0.83 * T, fwd}, {T, ZERO6}};
	else if (kind == rifle::OPEN) { D6 look = back; look[1] += 0.030; look[3] += 0.12; look[4] += 0.05; look[5] += 0.22; A.gun = {{0, ZERO6}, {0.66 * T, back}, {T, look}}; } else if (kind == rifle::SHUT) A.gun = {{0, back}, {0.20 * T, back}, {0.75 * T, fwd}, {T, ZERO6}};
	else { const double r = rand(-0.33, -0.17), y = rand(-0.40, -0.29), u = rand(0.055, 0.080); A.gun = {{0, ZERO6}, {0.24 * T, {-0.050, u, 0.010, 0.40, y, r}}, {0.40 * T, {-0.053, u + 0.004, 0.024, 0.38, y - 0.02, r}}, {0.66 * T, {-0.051, u + 0.002, 0.022, 0.36, y - 0.01, r}}, {0.80 * T, {-0.040, 0.030, 0.0, 0.10, y * 0.4, r * 0.4}}, {T, ZERO6}}; } // the port is on the right: the muzzle swings that way and the gun rolls until it looks up at whoever holds it
	A.body = {{0, ZERO3}, {0.40 * T, {-0.016 * k, 0.020 * k, 0.016 * k}}, {0.83 * T, {0.012 * k, -0.014 * k, -0.010 * k}}, {T, ZERO3}}; return A;
}
/** How the shotgun is held while somebody feeds it: turned so that its belly and the shells on its side come to the left hand, muzzle a little up, eyes on the threat. */
inline D6 feedTilt(double stress) { const double r = rnd(); return r < 0.45 - stress * 0.2 ? D6{rand(-0.045, -0.02), rand(0.050, 0.085), rand(-0.060, -0.020), rand(0.16, 0.30), rand(0.10, 0.22), rand(0.62, 0.86)} : r < 0.75 ? D6{rand(-0.03, 0.02), rand(0.0, 0.040), rand(-0.02, 0.035), rand(0.10, 0.26), rand(0.05, 0.18), rand(0.48, 0.74)} : D6{rand(-0.035, 0.01), rand(0.035, 0.075), rand(0.015, 0.060), rand(0.14, 0.30), rand(0.05, 0.20), rand(0.52, 0.80)}; }
/** One shell after another into the tube: off the side of the gun while there are any, then from the belt. `n` of them, `side` left in the saddle. It can stop after any one of them. */
inline Act loadTube(double stress, int n, int side) {
	using pump::Slug; Act A; A.name = "reload"; A.reload = true; const Poses& P = POSE(); const double T = 1.10 - 0.42 * clamp(stress * 1.25, 0, 1); double t = 0; const bool steady = stress < 0.32, frantic = stress > 0.68; A.kind = steady ? "steady" : frantic ? "frantic" : "quick"; A.stage = "low"; auto j = [] { return rand(0.90, 1.12); };
	auto key = [&](double dt, const HandPose& p) { t += dt * T * j(); A.keys.push_back({t, p, false}); return t; }; auto e = [&](double at, const char* s) { A.events.push_back({at, s}); }; auto way = [&](double at, const V3& p, const V3& a) { A.slug.push_back({at, {p.x, p.y, p.z, a.x, a.y, a.z}}); };
	const D6 tilt = feedTilt(stress); A.gun = {{0, ZERO6}, {0.26 * T, tilt}}; A.body = {{0, ZERO3}, {0.26 * T, {rand(-0.05, -0.01), rand(0.02, 0.06), rand(-0.05, 0.01)}}}; key(0, P.grip); key(0.06, off(P.grip, -0.012, -0.030, -0.030, F_LOOSE));
	for (int i = 0; i < n; i++) {
		const bool near1 = side > 0; Slug s; HandPose got; // where it comes from
		if (near1) { s = pump::saddle(--side); HandPose open = onShell(s); open.p.add({-0.004, 0.006, -0.026}); open.curl(F_LOOSE); key(i ? 0.17 : 0.20, open); key(0.07, onShell(s)); e(t, "shellOff"); s.p.add({-0.004, 0.058, -0.014}); key(0.11, onShell(s)); got = onShell(s); }
		else { key(i ? 0.30 : 0.34, off(P.belt, 0, 0, 0, F_OPEN)); key(0.09, off(P.belt, 0.012, -0.018, 0.008, F_MAG)); e(t, "shellTake"); got = off(P.belt, 0.02, 0.03, -0.02); std::memcpy(got.h.curl, pump::SHELL.curl, sizeof got.h.curl); std::memcpy(got.h.thumb, pump::SHELL.thumb, sizeof got.h.thumb); key(0.08, got); }
		if (frantic && chance(0.09)) { key(0.10, off(got, 0.02, -0.05, -0.01, F_OPEN)); e(t, "shellSlip"); continue; } // it was in the fingers a moment ago
		const double u = rand(-0.008, 0.008), v = rand(-0.006, 0.006); Slug a{{0.108 + u, -0.030 + v, -0.010}, normV({0.93, 0.37, 0.03}), {0, -1, -0.30}}, b{{0.127, 0.016, -0.001}, normV({0.955, 0.295, 0}), {0, -1, -0.16}}; key(near1 ? 0.24 : 0.33, onShell(a));
		if (chance(frantic ? 0.30 : 0.07)) { Slug c = b; c.p.add({rand(-0.010, 0.014), -0.006, rand(0.006, 0.013) * (chance(0.5) ? 1 : -1)}); key(0.08, onShell(c)); e(t, "shellMiss"); key(0.07, onShell(a)); }
		key(0.12, onShell(b)); e(t, "shellGuide"); way(t, b.p, b.a); // nose against the ramp; from here the gun leads it, and only the thumb goes in with it
		{ Slug c{{0.136, 0.044, 0}, normV({1, 0.05, 0}), {0, -1, -0.16}}; HandPose h = onShell(c); h.p.add({0.002, -0.014, -0.004}); key(0.12, h); way(t, c.p, c.a); } { HandPose h = onShell({{0.168, 0.0502, 0}, {1, 0, 0}, {0, -1, -0.16}}); h.p.add({0, -0.026, -0.006}); h.curl(F_LOOSE); key(0.20, h); way(t, {0.1995, 0.0502, 0}, {1, 0, 0}); e(t, "shellHome"); h.p.add({-0.022, -0.018, -0.010}); key(0.06, h); }
		{ D6 v2 = tilt; for (size_t q = 0; q < 6; q++) v2[q] += rand(-1, 1) * (q > 2 ? 0.035 : 0.005); A.gun.push_back({t - 0.10 * T, v2}); }
	}
	A.gun.push_back({t + 0.04 * T, D6(A.gun.back().v)}); key(0.20, off(P.grip, -0.012, -0.024, -0.020, F_LOOSE)); key(0.09, P.grip); A.gun.push_back({t, ZERO6}); A.body.push_back({t, ZERO3}); A.dur = t; return A;
}
/** There is nothing in it at all: the first one goes straight in through the side, under the receiver and round to the right, and then the fore-end shuts behind it. */
inline Act loadPort(double stress, int side) {
	using pump::Slug; Act A; A.name = "reload"; A.reload = true; const Poses& P = POSE(); const double T = 1.06 - 0.40 * clamp(stress * 1.25, 0, 1); double t = 0; A.kind = stress > 0.68 ? "frantic" : "quick"; A.stage = "port"; auto j = [] { return rand(0.90, 1.12); };
	auto key = [&](double dt, const HandPose& p) { t += dt * T * j(); A.keys.push_back({t, p, false}); return t; }; auto e = [&](double at, const char* s) { A.events.push_back({at, s}); }; auto way = [&](double at, const V3& p, const V3& a) { A.slug.push_back({at, {p.x, p.y, p.z, a.x, a.y, a.z}}); };
	const D6 one{rand(-0.03, 0.01), rand(0.02, 0.06), rand(-0.03, 0.02), rand(0.08, 0.20), rand(0.05, 0.15), rand(0.20, 0.36)}; D6 two = one; two[0] = rand(-0.080, -0.055); two[1] = rand(0.060, 0.085); two[4] = rand(-0.28, -0.18); two[5] = rand(-0.48, -0.34); A.gun = {{0, ZERO6}, {0.24 * T, one}}; A.body = {{0, ZERO3}, {0.3 * T, {rand(-0.04, -0.01), rand(0.01, 0.05), 0.01}}}; key(0, P.grip); key(0.05, off(P.grip, -0.010, -0.030, -0.030, F_LOOSE)); HandPose got;
	if (side > 0) { Slug s = pump::saddle(side - 1); HandPose open = onShell(s); open.p.add({-0.004, 0.006, -0.026}); open.curl(F_LOOSE); key(0.17, open); key(0.07, onShell(s)); e(t, "shellOff"); s.p.add({-0.004, 0.056, -0.016}); key(0.11, onShell(s)); } else { key(0.32, off(P.belt, 0, 0, 0, F_OPEN)); key(0.09, off(P.belt, 0.012, -0.018, 0.008, F_MAG)); e(t, "shellTake"); got = off(P.belt, 0.02, 0.03, -0.02); std::memcpy(got.h.curl, pump::SHELL.curl, sizeof got.h.curl); std::memcpy(got.h.thumb, pump::SHELL.thumb, sizeof got.h.thumb); key(0.08, got); }
	key(side > 0 ? 0.20 : 0.30, onShell({{0.100, -0.060, 0.006}, normV({0.97, 0.22, 0}), {0, -1, 0.05}})); A.gun.push_back({t, two}); key(0.15, onShell({{0.112, 0.052, 0.050}, {1, 0, 0}, {0, -0.72, 0.69}})); key(0.10, onShell({{0.126, 0.080, 0.030}, {1, 0, 0}, {0, -0.55, 0.83}})); e(t, "shellGuide"); way(t, {0.126, 0.080, 0.030}, {1, 0, 0});
	{ HandPose h = onShell({{0.127, 0.074, 0.016}, {1, 0, 0}, {0, -0.55, 0.83}}); h.curl(F_LOOSE); key(0.09, h); way(t, {0.1225, 0.050, 0.001}, normV({1, -0.02, 0})); e(t, "shellPort"); h.p.add({0.012, -0.060, 0.004}); key(0.09, h); } A.gun.push_back({t, two}); key(0.17, off(P.grip, -0.010, -0.034, 0.004, F_LOOSE)); key(0.08, P.grip); A.gun.push_back({t, ZERO6}); A.body.push_back({t, ZERO3}); A.dur = t; return A;
}
/** One gun goes, the other comes: the pistol into the holster on the right hip, a long one back over the shoulder on its sling. */
inline Act putAway(int from, int to) {
	Act A; A.name = "away"; A.to = to; A.aim = 0; A.dur = from ? 0.62 : 0.50; const double T = A.dur; const HandPose &G = POSE().grip, &L = POSE().low; A.keys = {{0, G}, {0.10, off(G, -0.01, -0.02, -0.03, F_LOOSE)}, {T, L}}; A.events = {{0.05, "strap"}, {T - 0.10, from ? "slung" : "holster"}, {T - 0.001, "change"}};
	if (from) A.gun = {{0, ZERO6}, {0.24, {0.040, -0.045, 0.030, -0.22, 0.24, 0.20}}, {T, {0.190, -0.500, 0.130, -0.95, 0.42, 0.45}}}; else A.gun = {{0, ZERO6}, {0.20, {0.035, -0.055, 0.075, -0.38, -0.20, -0.14}}, {T, {0.130, -0.430, 0.210, -1.30, -0.32, -0.30}}};
	A.body = {{0, ZERO3}, {0.30, {-0.045, from ? 0.030 : -0.055, from ? 0.020 : -0.040}}, {T, {-0.030, -0.030, -0.020}}}; return A;
}
/** Built once the other gun is the one in hand, so the left hand reaches for the right place on it. */
inline Act bringUp(int gun) {
	Act A; A.name = "draw"; A.aim = 0; const double T = A.dur = gun ? rand(0.86, 1.02) : rand(0.56, 0.68); const HandPose &G = POSE().grip, &L = POSE().low; A.events = {{0.04, gun ? "unsling" : "drawn"}, {T * 0.72, "grip"}};
	if (gun) { A.keys = {{0, L}, {T * 0.30, off(L, 0.05, 0.12, -0.10, F_OPEN)}, {T * 0.58, off(G, 0.030, -0.050, -0.030, F_OPEN)}, {T * 0.72, G}, {T, G}}; A.gun = {{0, {0.200, -0.500, 0.130, -0.95, 0.42, 0.45}}, {T * 0.36, {0.070, -0.170, 0.030, -0.30, 0.30, 0.38}}, {T * 0.66, {0.006, -0.030, 0.014, 0.05, 0.05, 0.10}}, {T * 0.82, {0, -0.006, -0.006, -0.015, 0, -0.01}}, {T, ZERO6}}; }
	else { A.keys = {{0, L}, {T * 0.46, off(G, 0.010, -0.050, -0.050, F_OPEN)}, {T * 0.72, G}, {T, G}}; A.gun = {{0, {0.130, -0.430, 0.210, -1.30, -0.32, -0.30}}, {T * 0.40, {0.030, -0.110, 0.085, -0.36, -0.12, -0.10}}, {T * 0.72, {0, 0.004, -0.004, 0.05, 0, 0}}, {T, ZERO6}}; }
	A.body = {{0, {-0.030, -0.030, -0.020}}, {T * 0.5, {0.010, 0.016, 0.012}}, {T, ZERO3}}; return A;
}
/** A fresh box of five for the rifle. The butt stays in the shoulder and the right hand where it is; the left does it all, by feel. */
inline Act loadRifle(double stress, bool noMag) {
	Act A; A.name = "reload"; A.reload = true; const Poses& P = POSE(); const double T = 1.30 - 0.42 * clamp(stress * 1.25, 0, 1); double t = 0; auto j = [] { return rand(0.92, 1.1); }; const bool steady = stress < 0.32, frantic = stress > 0.68; A.kind = steady ? "steady" : frantic ? "frantic" : "quick"; A.stage = "low";
	auto key = [&](double dt, const HandPose& p, bool in = false) { t += dt * T * j(); A.keys.push_back({t, p, in}); return t; }; auto e = [&](double at, const char* n) { A.events.push_back({at, n}); }; auto g = [&](double at, const D6& v) { A.gun.push_back({at, v}); };
	const D6 tilt{rand(-0.04, 0.005), rand(-0.015, 0.045), rand(-0.02, 0.03), rand(0.10, 0.26), rand(0.02, 0.16), rand(0.26, 0.58)}; D6 bt{rand(-0.055, 0.0), rand(0.03, 0.09), rand(-0.07, 0.01)}; A.body = {{0, ZERO3}, {0.30 * T, bt}}; g(0, ZERO6); key(0, P.grip);
	if (!noMag) { key(0.24, along(0.030, -0.01, -0.02)); g(t, tilt); key(0.10, P.in); e(t, "unlatch"); key(0.05, P.in); e(t, "release"); key(0.13, along(0.10, -0.03, -0.02)); } else { key(0.10, off(P.grip, -0.02, -0.04, -0.03, F_LOOSE)); g(0.24 * T, tilt); }
	key(steady ? 0.40 : 0.30, off(P.belt, 0, 0, 0, F_OPEN)); e(t - 0.02, "grab"); key(steady ? 0.14 : 0.07, off(P.belt, 0.01, -0.02, 0.01, F_MAG));
	if (frantic && chance(0.22)) { key(0.22, off(P.belt, 0.08, 0.20, -0.13, F_MAG)); e(t, "slip"); key(0.10, off(P.belt, 0.07, 0.15, -0.12, F_OPEN)); key(0.20, P.belt); e(t, "grab"); key(0.06, off(P.belt, 0, 0, 0, F_MAG)); }
	{ const double a = rand(-0.012, 0.012), b = rand(-0.012, 0.006); key(steady ? 0.44 : 0.33, along(0.115, a, b)); } D6 hold = tilt; for (size_t i = 0; i < 6; i++) hold[i] += rand(-0.02, 0.02) * (i > 2 ? 2 : 0.4);
	if (frantic ? chance(0.5) : chance(0.12)) { const double a = rand(0.012, 0.022) * (rnd() < 0.5 ? -1 : 1), b = rand(-0.01, 0.01); key(0.09, along(0.070, a, b)); e(t, "clack"); D6 v = hold; for (size_t i = 0; i < 6; i++) v[i] += rand(-1, 1) * (i > 2 ? 0.08 : 0.007); g(t, v); key(0.12, along(0.105)); }
	key(0.12, along(0.060)); g(t, hold); { D6 v = bt; for (double& x : v) x *= rand(-0.35, 0.5); A.body.push_back({t, v}); } key(0.10, along(0.010)); key(0.05, P.in); e(t, "seat"); { D6 v = hold; v[1] += 0.014; v[3] += 0.035; g(t + 0.03, v); } key(0.09, along(0.030)); key(0.06, along(-0.002)); e(t, "slap"); { D6 v = hold; v[1] += 0.010; v[3] += 0.03; g(t + 0.02, v); }
	g(t + 0.08 * T, hold); key(0.24, off(P.grip, -0.008, -0.020, -0.020, F_LOOSE)); key(0.09, P.grip); g(t, ZERO6); A.body.push_back({t, ZERO3}); A.dur = t; return A;
}
/** Slide back a finger's width: is there one in the chamber? */
inline Act chamberCheck() { const HandPose& G = POSE().grip; return simpleAct("chamber", 1.75, {{0, G}, {0.34, off(G, 0.066, 0.030, -0.014, F_LOOSE)}, {0.44, off(G, 0.066, 0.036, -0.004)}, {0.60, off(G, 0.054, 0.036, -0.004)}, {1.10, off(G, 0.054, 0.036, -0.004)}, {1.20, off(G, 0.066, 0.036, -0.004)}, {1.32, off(G, 0.050, 0.010, -0.022, F_OPEN)}, {1.75, G}}, {{0.48, "slideBack"}, {1.14, "slideHome"}}, {{0, ZERO6}, {0.34, {-0.030, 0.036, 0.050, 0.10, 0.26, 0.50}}, {1.10, {-0.034, 0.044, 0.058, 0.06, 0.24, 0.58}}, {1.75, ZERO6}}); }
/** Pats the spare magazines without looking down. */
inline Act patPouch() { const HandPose &G = POSE().grip, &B = POSE().belt; Act A = simpleAct("pat", 1.45, {{0, G}, {0.36, off(B, 0.02, 0.04, -0.03, F_OPEN)}, {0.46, off(B, 0, 0, 0, F_OPEN)}, {0.60, off(B, 0.03, 0.035, -0.02, F_OPEN)}, {0.72, off(B, 0.035, -0.005, 0, F_LOOSE)}, {0.92, off(B, 0.03, 0, 0, F_LOOSE)}, {1.45, G}}, {{0.45, "pat"}, {0.71, "pat"}}, {{0, ZERO6}, {0.4, {0.006, -0.022, 0.02, -0.12, -0.04, -0.05}}, {0.92, {0.006, -0.02, 0.02, -0.10, -0.04, -0.05}}, {1.45, ZERO6}}); A.body = {{0, ZERO3}, {0.45, {-0.05, 0.045, -0.03}}, {0.95, {-0.035, 0.035, -0.02}}, {1.45, ZERO3}}; return A; }
/** Lets go, opens and closes the cold hand, takes hold again. */
inline Act flexHand() { const HandPose& G = POSE().grip; auto p = [](const Fingers& c, double dx = 0, double dy = 0) { return off(POSE().flex, dx, dy, 0, c).thumb(TH_OPEN); }; return simpleAct("flex", 1.6, {{0, G}, {0.30, p(F_LOOSE)}, {0.48, p(F_OPEN, -0.01, 0.01)}, {0.66, p(F_FIST, 0, -0.006)}, {0.84, p(F_OPEN, -0.012, 0.012)}, {1.02, p(F_FIST)}, {1.16, p(F_LOOSE)}, {1.45, off(G, -0.008, -0.014, -0.02, F_LOOSE)}, {1.6, G}}, {{0.25, "cloth"}, {0.66, "glove"}, {1.02, "glove"}}); }
/** Shoulders under a heavy vest: hitch it up, let it settle. */
inline Act hitchVest() { const HandPose& G = POSE().grip; Act A = simpleAct("hitch", 1.35, {{0, G}, {1.35, G}}, {{0.12, "cloth"}, {0.62, "pat"}, {0.75, "sigh"}}, {{0, ZERO6}, {0.35, {0, 0.018, 0.012, 0.03, 0.02, 0.03}}, {0.7, {0, -0.012, 0.004, -0.03, -0.01, -0.02}}, {1.35, ZERO6}}); A.stay = true; A.body = {{0, ZERO3}, {0.30, {0.035, 0.02, 0.055}}, {0.52, {0.045, -0.02, -0.050}}, {0.74, {-0.030, 0, 0.008}}, {1.35, ZERO3}}; A.cam = {{0, ZERO6}, {0.42, {0, 0, 0, 0, 0.022, 0}}, {0.74, {0, 0, 0, 0, -0.010, 0}}, {1.35, ZERO6}}; return A; }
/** Two fingers forward: that way. */
inline Act signalHand() { static const Fingers TWO{{{8, 8, 4}, {8, 8, 4}, {72, 88, 48}, {74, 88, 48}}}; const HandPose& G = POSE().grip; auto F = [](double x, double y, double z, const Fingers& c) { return off(POSE().point, x, y, z, c); }; return simpleAct("signal", 1.35, {{0, G}, {0.30, F(-0.02, 0.03, 0.09, F_LOOSE)}, {0.46, F(0, 0, 0, TWO)}, {0.62, F(-0.006, 0.012, 0.05, TWO)}, {0.76, F(0.004, 0, -0.01, TWO)}, {0.92, F(0, 0.004, 0.02, TWO)}, {1.35, G}}, {{0.28, "cloth"}}); }
inline Act radioCall(double len = 1.7) { const HandPose &G = POSE().grip, &R = POSE().radio; return simpleAct("radio", len + 0.75, {{0, G}, {0.42, R}, {0.42 + len, off(R, 0.006, -0.004, 0)}, {0.75 + len, G}}, {{0.40, "radioKey"}, {0.42 + len, "radioEnd"}}, {{0, ZERO6}, {0.4, {0.01, -0.03, 0.03, -0.12, -0.06, -0.08}}, {0.42 + len, {0.01, -0.03, 0.03, -0.10, -0.05, -0.06}}, {0.75 + len, ZERO6}}); }
/** A stoppage: slap the magazine home, tip the gun over, rip the slide back and let it go. */
inline Act clearJam(double stress = 0) {
	const HandPose &G = POSE().grip, &S = POSE().slide; double f = 1 - stress * 0.12; auto k = [f](double t) { return t * f; }; D6 tip{-0.040, 0.030, 0.045, 0.16, 0.20, 0.62}; bool two = chance(0.25 + stress * 0.25); double t = 0.59;
	std::vector<HKey> K{{0, G}, {k(0.15), along(0.085, 0, -0.01).curl(F_OPEN)}, {k(0.23), along(0.006, 0, 0).curl(F_OPEN)}, {k(0.28), along(0.012, 0, 0).curl(F_OPEN)}, {k(0.52), off(S, 0.006, 0.018, 0)}, {k(0.59), S}}; std::vector<Ev> ev{{k(0.22), "tap"}};
	for (int i = 0; i < (two ? 2 : 1); i++) { ev.push_back({k(t + 0.03), "rack"}); K.push_back({k(t + 0.09), off(S, -0.046, 0.004, 0)}); K.push_back({k(t + 0.12), off(S, -0.066, 0.016, -0.010, F_OPEN)}); ev.push_back({k(t + 0.10), i == 0 && two ? "rackShort" : "rackHome"}); t += 0.12; if (i == 0 && two) { K.push_back({k(t + 0.16), S}); t += 0.16; } }
	K.push_back({k(t + 0.12), off(S, -0.070, 0.004, -0.03, F_OPEN)}); K.push_back({k(t + 0.36), off(G, -0.004, -0.010, -0.018, F_LOOSE)}); K.push_back({k(t + 0.46), G}); return simpleAct("jam", k(t + 0.46), K, ev, {{0, ZERO6}, {k(0.14), {-0.02, 0.014, 0.012, 0.10, 0.04, 0.14}}, {k(0.42), tip}, {k(t), tip}, {k(t + 0.40), ZERO6}});
}
/** One-handed work: reaching out to cuff someone. */
inline Act cuffAct() { const HandPose& G = POSE().grip; return simpleAct("cuff", 2.3, {{0, G}, {0.4, POSE().low}, {0.8, handPose(CAM, {-0.06, -0.24, -0.36}, {0.2, -0.35, -0.9}, {0.5, -0.8, 0}, F_LOOSE, TH_OPEN)}, {1.2, handPose(CAM, {-0.02, -0.26, -0.42}, {0.3, -0.3, -0.9}, {0.6, -0.8, 0}, F_FIST, TH_MAG)}, {1.75, handPose(CAM, {-0.05, -0.24, -0.38}, {0.1, -0.35, -0.9}, {0.5, -0.8, 0}, F_FIST, TH_MAG)}, {2.3, G}}, {{0.75, "cloth"}, {1.2, "zip"}}, {{0, ZERO6}, {0.4, {0.05, -0.04, 0.10, 0.25, -0.35, 0.1}}, {1.8, {0.05, -0.04, 0.10, 0.25, -0.35, 0.1}}, {2.3, ZERO6}}); }

/** What hand poses are measured from: the gun, the body, and the camera as it really hangs, shake and all. */
struct Frames { M4 gunM, camM, lensM; Q4 gunQ, camQ, lensQ; };
/** Turns a named-space pose into a world wrist position and hand rotation. */
inline void resolveHand(const Rig& rig, const HandPose& P, const Frames& S, V3& p, Q4& q) { const M4& m = P.space == GUN ? S.gunM : P.space == LENS ? S.lensM : S.camM; const Q4& r = P.space == GUN ? S.gunQ : P.space == LENS ? S.lensQ : S.camQ; p = m * P.p; q = P.hasQ ? r * P.q : rig.handQuat(0, r * P.f, r * P.s); }
/** Samples an action at time t. Writes the wrist target to `out` and the finger pose to the rig. */
inline void sampleAct(Rig& rig, const Act& act, double t, const Frames& S, HandAt& out) {
	const auto& K = act.keys; size_t i = 0; while (i < K.size() - 1 && K[i + 1].t <= t) i++; const HKey &a = K[i], &b = K[std::min(i + 1, K.size() - 1)]; double span = std::max(1e-4, b.t - a.t), u = &a == &b ? 0 : clamp((t - a.t) / span, 0, 1), e = b.in ? u * u : span > 0.16 ? smoother(u) : smooth(u);
	V3 pa, pb; Q4 qa, qb; resolveHand(rig, a.pose, S, pa, qa); resolveHand(rig, b.pose, S, pb, qb); out.p = lerpV(pa, pb, e); out.q = slerpQ(qa, qb, e);
	double d = pa.dist(pb); if (d > 0.12) out.p.addK(S.camQ * V3(-0.35, 0.1, -0.5), std::sin(e * PI) * d * 0.16); // long reaches travel in an arc rather than a straight line
	for (int r = 0; r < 4; r++) for (int m = 0; m < 3; m++) { double x = a.pose.h.curl[r][m]; out.h.curl[r][m] = x + (b.pose.h.curl[r][m] - x) * e; } for (int r = 0; r < 3; r++) for (int m = 0; m < 3; m++) { double x = a.pose.h.thumb[r][m]; out.h.thumb[r][m] = x + (b.pose.h.thumb[r][m] - x) * e; }
	out.lift = a.pose.lift + (b.pose.lift - a.pose.lift) * e; rig.fingers(0, out.h);
}
/** The hand exactly as it is now, seen from the gun: where a movement that is cut short starts its way back. */
inline HandPose handNow(const HandAt& h, const Frames& S) { HandPose o; o.p = S.gunM.inv() * h.p; o.hasQ = true; o.q = S.gunQ.inv() * h.q; o.f = {0, 0, -1}; o.s = {1, 0, 0}; o.h = h.h; o.lift = h.lift; return o; }
} // namespace hw
