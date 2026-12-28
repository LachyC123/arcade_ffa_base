// Everything in the building that is not nailed down (loose.js, paper.js): cans, chairs, boxes, signs, dropped pistols and magazines,
// the glass in the windows, and the job cards on the floor. A thing lies still, costing nothing, until a bullet, a boot or a falling body
// touches it. Then it is a real rigid body with the weight and the shape of the model, and it stays where it ends up until the next round.
#pragma once
#include "HwDoors.h"
#include "HwRagdoll.h"
namespace hw {
/** Weight in kilos, what it is made of, how much it bounces and grips. `thin`: a bullet goes straight through. */
struct Stuff { double m = 1; const char* k = "steel"; double e = 0.2, mu = 0.4; bool thin = false; };
struct Thing {
	std::string name; Stuff spec; int id = 0, prop = -1, left = 0; /* shells still on the side of a dropped shotgun */ double m = 1; bool on = false, moved = false, dropped = false;
	V3 p, p0, v, w, pp, rp, h, inv, look, mid; Q4 q, q0, rq; std::vector<V3> pts, at; Box* box = nullptr; double still = 0, said = 0, slid = 0, age = 0, same = 0, held = 0, slip = 0, rad = 0; int touch = 0, felt = 0; bool known = false, looked = false, near1 = false;
	/** The corners it can stand on, seen from its own middle; half its size; how far the farthest corner is. */
	void shape(const Json& J);
	V3 spin(const V3& x) const { V3 a = q.inv() * x; a.x *= inv.x; a.y *= inv.y; a.z *= inv.z; return q * a; }
	V3 speedAt(const V3& x) const { return w.cross(x - p) + v; }
	void impulse(const V3& j, const V3& to) { v.addK(j, 1 / m); w.add(spin((to - p).cross(j))); const double l = w.len(); if (l > 34) w.mul(34 / l); }
	/** Impulse needed along x at a point for one metre per second of change. */
	double give(const V3& x, const V3& to) const { const V3 a = to - p; return 1 / m + spin(a.cross(x)).cross(a).dot(x); }
	/** Where the model stands: its own zero, not its middle. */
	M4 model() const { return M4::comp(p - q * mid, q); }
};

/** The windows. A pane takes a clean hole and a web of cracks, or it goes. What is left stays in the frame. */
class Panes {
public:
	enum { FLY = 220, HANG = 260, MARKS = 24 }; typedef std::array<V3, 3> Tri;
	struct Pane { std::vector<Tri> t; V3 lo, hi; bool alongX = false, whole = false, gone = false; double at = 0; int holes = 0, mark = -1; }; // alongX: it faces along x, and `at` is where on x
	struct Bit { V3 p, v, ax; Q4 q; double w = 0, wait = 0; Tri t; int n = 0; bool on = false; };
	struct Mark { V3 p; bool alongX = false, on = false; double roll = 0, s = 0; };
	std::vector<Pane> list; std::vector<Bit> bits; std::vector<Tri> stay; Mark marks[MARKS]; int bi = 0, wi = 0; bool live = false, tips = true; int changed = 1; // `changed` goes up when a pane is gone or back; tips: pieces do not come to rest on a window bar, as they do in the web game
	Panes(Game& game, const Json& L); void reset(); void cross(const V3& o, const V3& dir, double far1); void hit(Pane& p, const V3& at, const V3& dir, bool force = false); void blast(const V3& p); void update(double dt);
private:
	Game& g; void send(const Tri& T, const V3& at, const V3& dir); void hang(const Tri& T) { if ((int)stay.size() < HANG) stay.push_back(T); }
};

class Loose {
public:
	std::vector<std::unique_ptr<Thing>> all; Panes panes; std::vector<Thing*> awake;
	/** Where a line meets the real shape of a thing. Left empty, its box stands in for it; for a dropped pistol it always does. */
	std::function<bool(const Thing&, const V3& o, const V3& dir, double far1, double& t, V3& n)> exact;
	Loose(Game& game, const Json& L); Thing* find(int id) { for (auto& x : all) if (x->id == id) return x.get(); return nullptr; }
	/** A real object let go of: "gun" a pistol, "mag" its magazine, "rifle", "box" the magazine of that. `at` is where its own zero is. */
	Thing& drop(const M4& at, const V3& vel, const std::string& what); Thing& drop(const M4& at, const V3& vel, bool gun) { return drop(at, vel, std::string(gun ? "gun" : "mag")); } void wake(Thing& o); void reset();
	Hit shot(const V3& o, const V3& dir, double far1); void strike(const Hit& h, const V3& dir, double k = 1); void blast(const V3& p, double k = 1);
	/** Boots and shins. Returns how much it holds the walker up. */
	double walk(const V3& pos, const V3& vel, double dt, double rp = 0.23);
	/** A body coming down on furniture. */
	void fall(const Ragdoll& r); /** Things on the floor are swept along by a door. */ void sweep(Leaf& L); void update(double dt);
private:
	Game& g; double now = 0; int next = 0; std::map<std::string, Json> shapes; void say(Thing& x, double v, double k = 1); void step(Thing& x, double h); void contact(Thing& x, const V3& p, const V3& N, double deep, Thing* y); void meet(Thing& x, Thing& y);
};

/** Loose job cards on the floor. A draught through the broken wall shifts them, a sprinting man drags them along, and a shot fired close to the ground makes them jump. */
class Papers {
public:
	enum { NX = 6, NZ = 7 }; struct Sheet { V3 p, home, v, w; Q4 q; bool down = true; double k = 0, age = 0; V3 pt[NX * NZ]; };
	std::vector<Sheet> list; double t = 0; Papers(Game& game, int count = 8); void push(const V3& from, double reach, double speed); void update(double dt);
private:
	Game& g; void lift(Sheet& s, double k);
};
} // namespace hw
