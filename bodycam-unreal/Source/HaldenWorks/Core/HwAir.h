// Everything short-lived (fx.js, blood.js): muzzle flash, smoke, dust, sparks, chips, brass, bullet holes, drops from the roof, and blood.
// This decides where all of it is and how it moves; the engine only draws what stands in these lists.
#pragma once
#include "HwBody.h"
namespace hw {
class Air final : public Fx {
public:
	enum { PUFFS = 140, HOLES = 72, INDOOR = 60, BITS = 90, SHELLS = 28, PEAS = 160, STAINS = 260, DROPS = 120, SPECKS = 12, RINGS = 8, BLASTS = 4 };
	enum Case { BRASS, LARGE, HULL, WAD }; // what lies on the floor afterwards: a small case, a case as long as a finger, a hull of plastic, the opened cup that held the pellets
	struct Bit { bool on = false, used = false, shell = false; int big = BRASS; V3 p, v, w; Q4 q; int rest = 0, hits = 0; double s = 1; };
	struct Flash { struct Part { bool on = false, axial = false; V3 p, d; double sx = 0.2, sy = 0.1, seed = 0, heat = 1; } m[3]; double t = 0; int k = 0; bool fresh = false; };
	/** A mark that stays. Its picture lies along x and y, z is off the surface. kind: 0 drawn, 1 pool, 2 run, 3 wiped. */
	struct Stain { bool on = false; V3 p, x, y, z; double w = 0, h = 0; int kind = 0; double cx = 0, cy = 0, cs = 0.25, seed = 0, birth = 0, rate = 0, amount = 1; };
	struct Drop { double t = 0, r = 0; V3 p, v, c; };
	struct Speck { double x = 0, y = 0, r = 0, k = 0; };
	struct Ring { double x = 0, north = 0, t = -1, k = 0; };
	struct Shove { V3 p, d{1, 0, 0}; double t = 99, k = 0; }; // the gas of a shot, which stirs the dust that hangs in the air
	struct Hole { bool on = false; V3 p; Q4 q; double s = 0; int door = -1, in = 0; }; // in: 0 plaster and concrete, 1 metal, 2 wood, 3 brick
	struct Leak { double x, z, top, every, t, tone; bool fall = false; };

	Puff puffs[PUFFS]; Hole holes[HOLES], indoor[INDOOR], peas[PEAS]; /* peas: the small ones a load of buckshot leaves, on doors too */ Bit bits[BITS], shells[SHELLS]; Flash flashes[3]; Stain stains[STAINS]; Drop drops[DROPS]; Speck specks[SPECKS]; Ring rings[RINGS]; Shove shoves[BLASTS]; std::vector<Leak> leaks;
	V3 lamp; double lampK = 0; V3 burst; double burstK = 0; double now = 0; bool soft = false; int stainsN = 0, holesN = 0, indoorN = 0, peasN = 0; // how many have been made: tells the picture when there is something new
	/** Light arriving at a place, for smoke and drops. */
	std::function<V3(const V3&)> bright;
	/** Blood in somebody's clothes has spread: which of six places, where at rest, how wide, and which way is down for it. Width 0 takes it away. */
	std::function<void(Body&, int, const V3&, double, const V3&)> soak;

	Air(); void open(Game& game) { g = &game; } void update(double dt);
	V3 lightAt(const V3& p) override { return bright ? bright(p) : V3(0.05, 0.05, 0.05); }
	double muzzle(const V3& p, const Q4& q, bool own) override; double blaze(const V3& p, const Q4& q, bool own) override; double boom(const V3& p, const Q4& q, bool own) override; void shell(const V3& p, const V3& go, const V3& vel, const Q4& q) override; void hull(const V3& p, const V3& go, const V3& vel, const Q4& q) override; void wad(const V3& p, const V3& dir, const V3& vel) override; void pepper(const std::vector<Hit>& hits, const V3& dir, const V3* cam = nullptr) override; void crush(const Hit& h, const V3& dir) override; Puff& puff(const V3& p, const V3& v, const PuffO& o) override; void bit(const V3& p, const V3& v, double spin, double s) override { spawn(bits, BITS, bi, p, v, spin, s); } void casing(const V3& p, const V3& dir, const V3& vel) override;
	void impact(const Hit& h, const V3& dir, const V3* cam = nullptr) override; void scuff(const V3& p) override; void hitPuff(const V3& p, const V3& d) override; void ripple(double x, double z, double k) override; void wisp(const V3& p, double k) override; void blast(const V3& p) override; void doorHole(int door, double u, double h, int side, double size, double roll, bool small) override; void tidy() override;
	void bloodHit(const V3& p, const V3& d, const Splat& s) override; void fling(const V3& p, const V3& v, double r) override; void wipe() override; void wound(Person& who, const V3& p, const V3& d, const Splat& s) override; void heal(Person& who) override; void tend(Person& who, double dt) override; void smear(Person& who) override;
	void clearBlood(); void speckNow() { speck(); } void put(const V3& p, V3 x, const V3& n, double w, double h, int kind, double amount, double rate, double birth); void put(const V3& p, const V3& x, const V3& n, double w, double h, int kind, double amount = 1, double rate = 0) { put(p, x, n, w, h, kind, amount, rate, now); }

private:
	struct New { V3 p, v; PuffO o; }; Puff& puff(const New& n) { return puff(n.p, n.v, n.o); } struct Chip { V3 p, v; double spin, s; }; void bit(const Chip& c) { spawn(bits, BITS, bi, c.p, c.v, c.spin, c.s); } // braces keep the dice in order
	struct Wound { Bone* b; V3 at; double r, to; bool head, limb; double k, drip; V3 bind, fall; };
	struct Bleed { std::vector<Wound> L; bool trail = false, pooled = false; double x = 0, z = 0, s = 0, fell = 0, bled = 0, poolAt = 0, dressT = 0; };
	struct Swept { V3 p; double k; }; struct Later { double t; std::function<void()> f; };
	Game* g = nullptr; int pi = 0, bi = 0, si = 0, bl = -1, dn = 0, sn = 0; double lt = 0; bool lit = false; std::vector<Swept> swept; std::vector<Later> later; std::unordered_map<const Person*, Bleed> bleeds;
	Hit ray(const V3& o, const V3& d, double reach) const { return g ? g->host.ray(o, d, reach) : Hit(); } Bit& spawn(Bit* pool, int n, int& i, const V3& p, const V3& v, double spin, double s); struct Powder; double burn(const V3& p, const Q4& q, bool own, const Powder& w); void kickUp(const V3& p, const V3& dir, double far1); void shaken(const V3& p); void water(double dt); void fly(Bit* pool, int n, double dt); void ring(const Bit& o, double hard, double k); void bleed(double dt);
	void mark(const V3& p, const V3& n, const V3& v, double r); void cell(int i, int cx = 0, int cy = 0); double fit(const V3& p, const V3& n, const V3& x, double r) const; void splash(const Hit& h, const V3& d, double r, bool heavy); void pool(double x, double z, double r, double rate); void mist(const V3& p, const V3& v, int n, double big, double a); static V3 cone(const V3& d, double s); void onLens(const V3& p, const V3& d, double tight, double far1); void speck(); void count(); void dress(Body& h, const Bleed& B);
};
} // namespace hw
