// A body going down, or being knocked off balance and catching itself (ragdoll.js). 15 points and their distances carry the whole skeleton.
//   cut      everything lets go at once and the body drops where it stands
//   legs     the legs give way under a torso that is still trying to stay up
//   stagger  a few steps to catch the weight, then the legs go
#pragma once
#include "HwRig.h"
#include "HwWorld.h"
namespace hw {
enum { PEL, CH, HD, SL, SR, EL, ER, WL, WR, HL, HR, KL, KR, AL, AR, PTS };
struct Blow { int i = 1; V3 dir; double power = 0; bool head = false, live = false, gun = false; bool at = false; V3 point; const char* kind = nullptr; };
/** Somebody's hand on the shoulder strap: where it is, where it goes, and which points of the body hang from it. */
struct Tow { V3 at, to; std::vector<std::pair<int, double>> w; double k = 1, off = 0; };
class Ragdoll {
public:
	V3 p[PTS], o[PTS], R[PTS]; double t = 0; bool done = false, live = false, lost = false, quick = false; Tow* held = nullptr; double cap = 11, linger = 0; bool hurt = false, sees = false; double held1 = 0; V3 see; /* held1: a hand lies on the chest, they stay down; hurt: badly wounded and here to stay for a while; see: the eyes, or the hand, of whoever has come to stand over them */ double late() const { return t - T - 0.75; } /** It stops here, or a breath from here. */ void end(double tail) { hurt = false; linger = std::max(0.02, std::min(linger, std::max(0.0, late()) + tail)); } Rig& rig; std::function<void(const V3&, double)> onLand;
	Ragdoll(Rig& r, const World& world, const V3& vel, const Blow& h0, Audio& audio);
	/** A heavy blow to somebody who keeps their feet, or not: k in metres a second at the chest, buckle how far both knees give. */
	void shove(const V3& dir, double k, double buckle1); void fate(const char* kind); void brace(const Blow& hit); bool steady() const; void push(int i, const V3& dir, double k) { o[i].addK(dir, -k); }
	void impulse(const V3& point, const V3& dir, double power); void update(double dt); void pose(); void still0() { still = 0; done = false; }
	/** Let go of: it settles again from where it is. */
	void release() { held = nullptr; wedge = false; cap = t + 5; still = 0; }
	const char* how = "cut"; double T = 0, off = 0, over[2], twist = 0; struct Foot { int i; double x, z, sx = 0, sz = 0, t = 0, T = 1; bool down = true; } foot[2];
	struct Gasp { double br, kt, k0, ht, h0; int leg, side; bool prone, crawl; V3 dir; double ct = 0, late = 0; bool grip = false; V3 at; double turn = 3; }; bool gasping = false; Gasp gasp{};
private:
	const World& w; Audio& audio; double acc = 0; int still = 0; Blow hit; V3 fallDir; double str = 1, dip[2] = {0, 0}, jolted = 0, t0 = 0, splay[2], legK[2] = {1, 1}, sag, fade = 0.1, legT[2] = {0, 0}, hold = 0, dipT = 0, dipL = 1; int steps = 0, tries = 0; bool kneel; int woundHand; V3 wound, at, fwd; double lastFall = 0, gripBlend = 0, Ln[24], Mn[4], pf[2] = {1, 1}; bool wedge = false; int wUp = 0, wHip = 0; double wH = 0;
	struct Limb { int i, j; Q4 inv; }; Q4 rPel, rCh, rHd; Limb limbs[8];
	void step(double h); void settleOn(); void fight(double h, double S, V3* F); void last(double h, V3* F); void tow(Tow& H); void buckle(V3* F); void reach(V3* F, int i, const V3& target, double k, double c); void dist(int i, int j, double L, double s); void apart(int i, int j, double m) { if (p[i].dist2(p[j]) < m * m) dist(i, j, m, 0.7); } void hinges();
	V3 sideOf(int n) const { return normV((p[HL] - p[HR]).setY(0)) * (n ? -1 : 1); }
};
} // namespace hw
