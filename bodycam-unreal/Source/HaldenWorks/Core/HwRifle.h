// The second gun: a 7.62 bolt-action rifle with a small telescope. One shot, and then somebody has to work the bolt: up, back, the empty case jumps out,
// forward with the next round in front of it, down. Not in the web game. Gun space as for the pistol, the trigger in the same place: +X muzzle, +Y up, +Z right.
#pragma once
#include "HwGun.h"
#include <cstring>
namespace hw { namespace rifle {
inline constexpr V3 MUZZLE{0.931, 0.0887, 0}, PORT{0.132, 0.094, 0.013}, AXIS{0.0979, 0.0887, 0}, KNOB{0.012, -0.0292, 0.0337}, MAG_AT{0.1343, 0.023, 0}, TOP{0.1343, 0.0665, 0}, BUTT{-0.300, -0.015, 0}; // KNOB: the ball on the handle, seen from the axis, shut. TOP: the next round in the magazine
inline constexpr V3 EYE{0.0603, 0.12736, 0}, FRONT{0.1958, 0.12736, 0}, LAMP{0.826, 0.0835, -0.0316}; // the glass you look into, the glass at the far end, and the lamp taped to the left of the fore-end, where the wood stops (Tools/export/rifle_light.py)
constexpr double TRAVEL = 0.081, COCK = 0.010; constexpr int MAG = 5, MAGS = 4; constexpr double PUNCH = 2.15; // what a body takes from one of these, next to a pistol's
/** Right hand round the thin part of the stock with the thumb over the top, left hand under the fore-end just ahead of the magazine. First the soldiers' hands, then your own: those were closed on the real shape of the rifle, finger by finger, until each one touched it. */
inline constexpr Hold GRIP[2] = {{{0.1884, -0.0072, -0.0606}, {0.394, 0.269, 0.879}, {0.917, -0.171, -0.359}}, {{-0.095, 0.0541, 0.0529}, {0.93, -0.239, -0.279}, {0.296, 0.938, 0.18}}}, OWN[2] = {{{0.1924, -0.0032, -0.0646}, {0.394, 0.269, 0.879}, {0.917, -0.171, -0.359}}, {{-0.1024, 0.0469, 0.0586}, {0.93, -0.239, -0.279}, {0.296, 0.938, 0.18}}};
inline const double CURL_L[4][3] = {{33, 54, 32}, {47, 51, 30}, {49, 46, 26}, {44, 40, 21}}, THUMB_L[3][3] = {{0.53, 0.29, 0.8}, {0.69, -0.13, 0.71}, {0.72, -0.42, 0.55}}, CURL_R[4][3] = {{-20, 16, 10}, {33, 100, 56}, {67, 114, 61}, {78, 107, 61}}, THUMB_R[3][3] = {{0.84, 0.26, 0.47}, {0.81, 0.04, 0.59}, {0.33, -0.66, 0.68}}, TRIGGER[3] = {-20, 44, 28};
/** Another hand on it: where the wrist is, seen from what it holds, which way the knuckles and the index side point, and how the fingers lie. */
struct Grasp { V3 p, f, s; double curl[4][3]; double thumb[3][3]; };
inline const Grasp BOX = {{0.1102, -0.0454, -0.0555}, {0.39, 0.304, 0.869}, {0.912, -0.255, -0.32}, {{70, 73, 46}, {72, 74, 46}, {73, 74, 45}, {73, 74, 47}}, {{0.63, 0.11, 0.77}, {0.89, -0.42, 0.18}, {0.81, -0.57, -0.14}}}; // on the magazine, from below
inline const Grasp SHUT_ = {{-0.048, -0.0578, 0.0637}, {0.864, -0.064, -0.5}, {0.465, 0.483, 0.742}, {{83, 73, 34}, {71, 70, 35}, {64, 74, 59}, {44, 61, 35}}, {{0.26, -0.02, 0.96}, {0.32, -0.56, 0.77}, {0.31, -0.7, 0.65}}}, LIFTED = {{-0.0361, -0.0475, 0.082}, {0.838, 0.392, -0.379}, {-0.246, 0.893, 0.378}, {{75, 86, 22}, {72, 71, 36}, {82, 73, 50}, {54, 49, 37}}, {{0.59, 0.45, 0.67}, {0.59, -0.51, 0.62}, {0.28, -0.93, 0.25}}}, DRAWN = {{-0.0837, 0.0004, 0.0842}, {0.969, 0.217, -0.123}, {-0.244, 0.925, -0.292}, {{70, 45, 19}, {69, 41, 19}, {82, 55, 39}, {87, 66, 39}}, {{0.38, 0.2, 0.91}, {0.79, -0.25, 0.56}, {0.74, -0.62, -0.27}}}; // on the ball of the bolt handle: down, up, and up with the bolt drawn

/** What the picture needs. lift: the handle, 0 down to 1 up; back: how far the bolt is drawn; cock: the piece at its tail, 1 when it is ready to fall. */
struct Rifle { double lift = 0, back = 0, cock = 1, trig = 0, feed = 0; bool mag = true, brass = false, round = true, riding = false; M4 w; bool open() const { return back > 0.5; } bool shut() const { return back < 0.02 && lift < 0.05; }
	/** How the bolt stands in gun space, and the piece behind it, which turns with nothing. */
	M4 bolt() const { return M4::comp(AXIS + V3(-TRAVEL * back, 0, 0), Q4::axis({1, 0, 0}, -lift * PI / 2)); } M4 tail() const { return M4::comp(AXIS + V3(-TRAVEL * back + COCK * (1 - cock), 0, 0), Q4()); }
	V3 ball() const { return bolt() * KNOB; }
	/** The round that is on its way from the magazine into the barrel. */
	V3 coming() const { const double k = clamp(1 - back, 0, 1), up = smooth(clamp(k / 0.45, 0, 1)); return {TOP.x + 0.040 * k, lerp(TOP.y, AXIS.y, up), 0}; } double nose() const { const double k = clamp(1 - back, 0, 1); return 0.10 * std::sin(clamp(k / 0.6, 0, 1) * PI); }
	/** The empty case in the claw on the bolt's face. */
	V3 spent() const { return {0.173 - TRAVEL * back, AXIS.y, 0}; }
};

/** Working it by hand. FULL: after a shot. OPEN: there was nothing left to push in, so it stays back. SHUT: from there, over a fresh magazine. PEEK: a finger's width, to see whether there is one in it. */
enum Stroke { FULL, OPEN, SHUT, PEEK };
using Working = Grasp;
struct Work : Grasp { double lift = 0, back = 0; };
inline Grasp mixG(const Grasp& a, const Grasp& b, double e) { Grasp o; o.p = lerpV(a.p, b.p, e); o.f = normV(lerpV(a.f, b.f, e)); o.s = lerpV(a.s, b.s, e); o.s = normV(o.s.with(o.f, -o.s.dot(o.f))); for (int n = 0; n < 4; n++) for (int m = 0; m < 3; m++) o.curl[n][m] = lerp(a.curl[n][m], b.curl[n][m], e); for (int n = 0; n < 3; n++) for (int m = 0; m < 3; m++) o.thumb[n][m] = lerp(a.thumb[n][m], b.thumb[n][m], e); return o; }
/** The hand on the handle, whichever way that stands. */
inline Grasp onBolt(double lift, double back) { Rifle r; r.lift = lift; r.back = back; Grasp o = mixG(mixG(SHUT_, LIFTED, lift), DRAWN, back); o.p = o.p + r.ball(); return o; }
namespace detail {
enum How { HOLD, AWAY, ON }; struct Beat { double t, lift, back; How how; };
inline const std::vector<Beat>& beats(int k) {
	static const std::vector<Beat> B[4] = {{{0, 0, 0, HOLD}, {0.10, 0, 0, AWAY}, {0.18, 0, 0, ON}, {0.30, 1, 0, ON}, {0.42, 1, 1, ON}, {0.49, 1, 1, ON}, {0.64, 1, 0, ON}, {0.76, 0, 0, ON}, {0.85, 0, 0, AWAY}, {1, 0, 0, HOLD}}, {{0, 0, 0, HOLD}, {0.17, 0, 0, AWAY}, {0.30, 0, 0, ON}, {0.48, 1, 0, ON}, {0.68, 1, 1, ON}, {0.80, 1, 1, AWAY}, {1, 1, 1, HOLD}},
		{{0, 1, 1, HOLD}, {0.20, 1, 1, AWAY}, {0.32, 1, 1, ON}, {0.55, 1, 0, ON}, {0.72, 0, 0, ON}, {0.83, 0, 0, AWAY}, {1, 0, 0, HOLD}}, {{0, 0, 0, HOLD}, {0.10, 0, 0, AWAY}, {0.18, 0, 0, ON}, {0.27, 1, 0, ON}, {0.36, 1, 0.42, ON}, {0.62, 1, 0.42, ON}, {0.72, 1, 0, ON}, {0.82, 0, 0, ON}, {0.89, 0, 0, AWAY}, {1, 0, 0, HOLD}}}; return B[k];
}
} // namespace detail
/** Where the bolt and the right hand are, u from 0 to 1 through the movement. The hand holds the ball on the handle, wherever that is. */
inline Work work(int kind, double u, const Hold& grip) {
	using namespace detail; const auto& B = beats(kind); size_t i = 0; while (i + 2 < B.size() && B[i + 1].t <= u) i++; const Beat &a = B[i], &b = B[i + 1]; const double e = smooth(clamp((u - a.t) / (b.t - a.t), 0, 1)); Work W; W.lift = lerp(a.lift, b.lift, e); W.back = lerp(a.back, b.back, e);
	auto pose = [&](const Beat& x) { if (x.how == HOLD) { Grasp o; o.p = grip.p; o.f = normV(grip.f); o.s = normV(grip.s); std::memcpy(o.curl, CURL_R, sizeof o.curl); std::memcpy(o.thumb, THUMB_R, sizeof o.thumb); return o; } Grasp o = onBolt(W.lift, W.back); if (x.how == AWAY) { o.p = o.p + V3(-0.022, 0.004, 0.034); for (auto& r : o.curl) for (double& c : r) c *= 0.55; } return o; };
	static_cast<Grasp&>(W) = mixG(pose(a), pose(b), e); return W;
}
} } // namespace hw::rifle
