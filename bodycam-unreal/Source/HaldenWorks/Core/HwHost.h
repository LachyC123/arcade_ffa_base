// Everything the rules ask of whoever draws the picture and plays the sound. In Unreal that is HwBridge.cpp, in the tests it is nobody.
#pragma once
#include "HwMath.h"
namespace hw {
/** One sound. `pos` left alone means it is on the body that wears the camera. */
struct Snd { double gain = 1; V3 pos{1e9, 0, 0}; double wet = 0.35, delay = 0, rate = 1, lp = 0, carry = 1; bool body = false; bool placed() const { return pos.x < 1e8; } };
/** What a bullet met. `surface` is the name of the material in the level (floor_hall, steel, glass, ...). */
struct Hit { bool yes = false; double t = 1e9; V3 p, n; std::string surface; int thing = -1; bool thin = false; };
struct Splat { bool head = false, limb = false, down = false, own = false; };
struct Host {
	virtual ~Host() {}
	// ---- sound
	virtual void play(const char* name, const Snd& s) { (void)name; (void)s; }
	virtual void ownShot(double room) { (void)room; } virtual void farShot(const V3& p) { (void)p; } virtual void whiz(const V3& from, const V3& to, double close) { (void)from; (void)to; (void)close; }
	virtual void bang(const V3& p, double d) { (void)p; (void)d; } virtual void duck(double k, double wait) { (void)k; (void)wait; } virtual void ring(double k) { (void)k; } virtual void knock(const char* name, double gain, double rate, double delay) { (void)name; (void)gain; (void)rate; (void)delay; } virtual void jolt(double k, bool hit) { (void)k; (void)hit; }
	/** Says one recorded line. Returns how long it lasts in seconds. */
	virtual double speak(const std::string& file, int who, const V3& p, double gain, int via) { (void)file; (void)who; (void)p; (void)gain; (void)via; return 1.5; } virtual void hush(int who) { (void)who; }
	virtual void subtitle(const std::string& who, const std::string& text, double dur) { (void)who; (void)text; (void)dur; }
	// ---- picture
	virtual double muzzle(const V3& p, const Q4& q, bool own) { (void)p; (void)q; (void)own; return 1; } virtual void casing(const V3& p, const V3& dir, const V3& vel) { (void)p; (void)dir; (void)vel; } virtual void impact(const Hit& h, const V3& dir) { (void)h; (void)dir; }
	virtual void scuff(const V3& p) { (void)p; } virtual void hitPuff(const V3& p, const V3& d) { (void)p; (void)d; } virtual void ripple(double x, double z, double k) { (void)x; (void)z; (void)k; } virtual void wisp(const V3& p, double k) { (void)p; (void)k; } virtual void stuckCase() {} virtual void blast(const V3& p) { (void)p; } virtual void dust(const V3& p, double k) { (void)p; (void)k; }
	virtual void blood(const V3& p, const V3& d, const Splat& s) { (void)p; (void)d; (void)s; } virtual void wound(int who, const V3& p, const V3& d, const Splat& s) { (void)who; (void)p; (void)d; (void)s; } virtual void smear(int who) { (void)who; }
	/** A gun or a magazine falls to the floor and lies there. `what`: "gun" or "mag". */
	virtual int drop(const char* what, const V3& p, const Q4& q, const V3& vel) { (void)what; (void)p; (void)q; (void)vel; return -1; } virtual void lift(int id) { (void)id; }
	virtual double lightAt(const V3& p) { (void)p; return 0.3; } virtual bool sunlit(const V3& p) { (void)p; return false; }
	// ---- the building and what lies about in it
	virtual Hit ray(const V3& o, const V3& d, double reach) { (void)o; (void)d; (void)reach; return Hit(); } virtual void shove(int thing, const V3& p, const V3& d, double k) { (void)thing; (void)p; (void)d; (void)k; }
};
} // namespace hw
