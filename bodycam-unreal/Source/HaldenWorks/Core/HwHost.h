// What the rules ask of the outside. Three doors out of the core, each doing nothing until somebody stands behind it:
//   Audio   every sound of the game. HwMixer.h plays them; the comparison tests leave it silent
//   Fx      smoke, dust, sparks, brass, blood. HwAir.h moves them; the engine only draws what is there
//   Host    the engine: real surfaces under a ray, and the loose things that physics looks after
#pragma once
#include "HwMath.h"
namespace hw {
class Ragdoll; struct Person; struct Leaf;
/** One sound. `pos` left alone means it is on the body that wears the camera. `body` sends it through the case of the camera instead of the air. */
struct Snd { double gain = 1; V3 pos{1e9, 0, 0}; double wet = 0.35, delay = 0, rate = 1, lp = 0, carry = 1; bool body = false; bool placed() const { return pos.x < 1e8; } };
struct Audio {
	virtual ~Audio() {}
	virtual void play(const std::string& name, const Snd& s = {}) { (void)name; (void)s; }
	virtual void ownShot(double room) { (void)room; }
	virtual void farShot(const V3& p) { (void)p; }
	/** The big one: a rifle, inside a building. Your own, or somebody else's. */
	virtual void ownRifle(double room) { ownShot(room); } virtual void farRifle(const V3& p) { farShot(p); }
	/** The shotgun: slower, deeper, and more of it. */
	virtual void ownShotgun(double room) { ownRifle(room); } virtual void farShotgun(const V3& p) { farRifle(p); }
	virtual void whiz(const V3& from, const V3& to, double close) { (void)from; (void)to; (void)close; }
	virtual void bang(const V3& p, double d) { (void)p; (void)d; }
	virtual void duck(double k, double wait) { (void)k; (void)wait; }
	virtual void ring(double k) { (void)k; }
	/** A knock through the case of the camera. */
	virtual void knock(const char* name, double gain = 1, double rate = 1, double delay = 0) { (void)name; (void)gain; (void)rate; (void)delay; }
	/** A blow that reaches the case through the body. */
	virtual void jolt(double k, double loose = 0.3) { (void)k; (void)loose; }
	virtual void forget() {} // doors have moved: what was heard round which corner no longer holds
};
/** What a bullet met. `surface` is the name of the material in the level (floor_hall, steel, glass, ...). */
struct Hit { bool yes = false; double t = 1e9; V3 p, n; std::string surface; int thing = -1; bool thin = false, loose = false; };
/** How a puff of anything starts out. */
struct PuffO { double size = 0.1, grow = 1, life = 1, a = 0.5; V3 c{0.6, 0.57, 0.52}; double drag = 3, lift = 0, glow = 0; };
/** c is what it looks like in the light that was there, tint what it is made of. `hot`: it glows by itself. */
struct Puff { V3 p, v, c, tint; double life = 0, max = 1, size = 0, grow = 0, a = 0, drag = 0, lift = 0, rot = 0, rv = 0, seed = 0; bool hot = false; };
struct Splat { bool head = false, limb = false, down = false, own = false; };
struct Fx {
	virtual ~Fx() {} Puff nobody;
	/** One shot. Returns how much of its light the camera caught, 0 to about 1.3. */
	virtual double muzzle(const V3& p, const Q4& q, bool own) { (void)p; (void)q; (void)own; return 1; }
	virtual Puff& puff(const V3& p, const V3& v, const PuffO& o) { (void)p; (void)v; (void)o; return nobody; }
	virtual void bit(const V3& p, const V3& v, double spin, double s) { (void)p; (void)v; (void)spin; (void)s; }
	virtual void casing(const V3& p, const V3& dir, const V3& vel) { (void)p; (void)dir; (void)vel; }
	/** The same two for the rifle: far more powder, and a case as long as a finger. */
	virtual double blaze(const V3& p, const Q4& q, bool own) { return muzzle(p, q, own); } virtual void shell(const V3& p, const V3& dir, const V3& vel, const Q4& q) { (void)q; casing(p, dir, vel); }
	/** And for the shotgun: a ball of fire and a cloud, a hull of plastic and brass, and the wad that held the pellets together, which opens and falls down a few metres on. */
	virtual double boom(const V3& p, const Q4& q, bool own) { return blaze(p, q, own); } virtual void hull(const V3& p, const V3& dir, const V3& vel, const Q4& q) { shell(p, dir, vel, q); } virtual void wad(const V3& p, const V3& dir, const V3& vel) { (void)p; (void)dir; (void)vel; }
	/** Pellets in a wall: all of one load that met the building, together. `cam` as below. */
	virtual void pepper(const std::vector<Hit>& hits, const V3& dir, const V3* cam = nullptr) { for (const Hit& h : hits) impact(h, dir, cam); }
	/** `cam` is given when it was meant for the wearer: what comes off the wall then reaches the lens. */
	virtual void impact(const Hit& h, const V3& dir, const V3* cam = nullptr) { (void)h; (void)dir; (void)cam; }
	/** Right after it, when it was a rifle. */
	virtual void crush(const Hit& h, const V3& dir) { (void)h; (void)dir; }
	virtual void scuff(const V3& p) { (void)p; } virtual void hitPuff(const V3& p, const V3& d) { (void)p; (void)d; } virtual void ripple(double x, double z, double k) { (void)x; (void)z; (void)k; } virtual void wisp(const V3& p, double k) { (void)p; (void)k; } virtual void blast(const V3& p) { (void)p; }
	/** Between rounds. */
	virtual void tidy() {}
	/** A hole in a door: which one, and where on it. */
	virtual void doorHole(int door, double u, double h, int side, double size, double roll, bool small = false) { (void)door; (void)u; (void)h; (void)side; (void)size; (void)roll; (void)small; }
	// ---- blood
	bool on = true; double dirty = 0; virtual void bloodHit(const V3& p, const V3& d, const Splat& s) { (void)p; (void)d; (void)s; } virtual void fling(const V3& p, const V3& v, double r) { (void)p; (void)v; (void)r; } virtual void wipe() {} virtual void wound(Person& who, const V3& p, const V3& d, const Splat& s) { (void)who; (void)p; (void)d; (void)s; } virtual void heal(Person& who) { (void)who; } virtual void tend(Person& who, double dt) { (void)who; (void)dt; } virtual void smear(Person& who) { (void)who; }
	virtual V3 lightAt(const V3& p) { (void)p; return {0.05, 0.05, 0.05}; }
};
struct Host {
	virtual ~Host() {}
	virtual Hit ray(const V3& o, const V3& d, double reach) { (void)o; (void)d; (void)reach; return Hit(); }
	// ---- what lies about: cans, chairs, boxes, panes of glass, dropped guns and magazines
	virtual Hit things(const V3& o, const V3& d, double far_) { (void)o; (void)d; (void)far_; return Hit(); }
	/** k: how much of a pistol bullet it was. */
	virtual void strike(const Hit& h, const V3& d, double k = 1) { (void)h; (void)d; (void)k; }
	/** A bullet has met the building itself, or something fixed to it. */
	virtual void struck(const Hit& h, const V3& d) { (void)h; (void)d; }
	virtual void panes(const V3& o, const V3& d, double far_) { (void)o; (void)d; (void)far_; }
	/** Boots and shins against furniture. Returns how much it holds the walker up. */
	virtual double walk(const V3& pos, const V3& vel, double dt) { (void)pos; (void)vel; (void)dt; return 0; }
	/** Somebody falls over the furniture. */
	virtual void fall(Ragdoll& r, double dt) { (void)r; (void)dt; }
	virtual void blast(const V3& p) { (void)p; }
	/** A gun or a magazine is let go of, and lies where it ends up. `what`: "gun", "mag", "rifle", "box", "shotgun" or "shell". */
	virtual int drop(const char* what, const M4& at, const V3& vel) { (void)what; (void)at; (void)vel; return -1; }
	virtual bool where(int id, M4& at) { (void)id; (void)at; return false; }
	/** Moving air close to the floor: a shot, a device going off. */
	virtual void gust(const V3& p, double reach, double speed) { (void)p; (void)reach; (void)speed; }
	/** A door sweeps along what lies in its way. */
	virtual void sweep(Leaf& L) { (void)L; }
	/** Between rounds: everything back on its shelf, every pane back in its frame. */
	virtual void tidy() {}
};
} // namespace hw
