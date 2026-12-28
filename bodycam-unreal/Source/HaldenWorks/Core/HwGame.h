// What everybody in the building shares: the clock, who is there, and the ways they reach each other. The rules themselves are in HwRules.h.
#pragma once
#include "HwRagdoll.h"
namespace hw {
struct Leaf; struct Person; class Doors; class Player; class Ear; class Body;
/** A hand on a door. */
struct Palm { Leaf* L = nullptr; double u = 0, side = 1, h = 1.2, t = -9, off = -9; bool on = false; };
/** What the camera itself is going through: read by the picture every frame. */
struct Pipe {
	double flash = 0, dazed = 0, glitch = 0, smudge = 0.22, band0 = 0, band1 = 0; bool band = false, fresh = true; V3 cover; struct V4 { double x = 0, y = 0, z = 0, w = 0; }; V4 faces[11], drops[12], occ[30]; int faceN = 0, occN = 0;
	/** A muzzle flash, k how much of it the lens caught. The picture blows out, then the camera stops down too far and has to find its way back. In a sunny hall a flash is not much, in a dark corridor it is everything. */
	void burn(double k, double around = 0.05) { flash = std::max(flash, k); dazed = std::min(0.85, dazed + 0.52 * std::min(1.0, k) * 0.045 / (0.045 + around)); }
};
struct Cam { V3 p; Q4 q; M4 m; void up() { m = M4::comp(p, q); } };
/** Anybody with a body: you, them, and what is left of either. */
struct Person {
	int id = 0; std::string name, team; bool own = false, player = false, dead = false, down = false, retired = false; V3 pos, vel, eye; double yaw = 0, lookYaw = 0, speed = 0; Palm palm; double tuckT = -9; const Leaf* past = nullptr; double pastT = 0, wedged = 0, exert = 0; struct Hurts { double L = 0, R = 0, body = 0, aL = 0, aR = 0; double most() const { return std::max({L, R, body, aL, aR}); } } hurts; bool waiting = false; std::unique_ptr<Ragdoll> rag;
	virtual ~Person() {}
	/** A hand goes on a door ("hand"), a shoulder hits it ("bash"), or it swings into them ("struck"). */
	virtual void atDoor(Leaf& L, const char* what, double k) { (void)L; (void)what; (void)k; }
	virtual V3 mouth() const { return eye; }
	/** How hard what comes out of their gun hits, next to a pistol. */
	virtual double punch() const { return 1; }
	/** Middle of the chest, for anyone aiming at them. */
	virtual V3 aimAt() const { return eye; }
	virtual double crouching() const { return 0; } virtual bool torchOn() const { return false; }
	/** Which way the chest points, as an angle for something that faces +Z. */
	virtual double facing() const { return yaw; }
	/** A pat on the shoulder from behind. */
	virtual void patted(Person& by) { (void)by; }
	/** Somebody's hand on the barrel: point that somewhere else. */
	virtual void nudged(Person& by) { (void)by; }
	/** The body the others see: their own, or the one the officer wears. */
	virtual Body* flesh() { return nullptr; }
};
/** How a line is said. rank and radio at -1: as it usually is. */
struct SayO { int rank = -1, radio = -1, sub = -1; double loud = 1, delay = 0; Person* set = nullptr; }; // set: it also comes out of the radio this one is wearing, and nobody there is listening
struct Input { double moveX = 0, moveY = 0, lean = 0, lookX = 0, lookY = 0; bool sprint = false, walk = false, fire = false, aim = false, reload = false, check_ = false, torch = false, crouch = false, shout = false, use = false, board = false, next = false, other = false; int arm = -1, turn = 0; }; // arm: this gun, please; other: the one you held before; turn: with other, one gun further or one back
class Game {
public:
	Host& host; Audio& audio; Fx& fx; World world; People people; Pipe pipe; Cam cam; double time = 0, distance = 0; int shots = 0; Player* me = nullptr; bool wounds = false, fluid = false; /* fluid: the motion captured steps, and bodies that follow through */ /* not everybody who goes down is dead */ Doors* doors = nullptr; std::vector<Person*> crowd; // everybody but you
	Game(Host& h, Audio& a, Fx& f) : host(h), audio(a), fx(f) {} virtual ~Game() {} Game(const Game&) = delete; Game& operator=(const Game&) = delete;
	struct Timer { double t; std::function<void()> fn; }; std::vector<Timer> timers; void later(double t, std::function<void()> fn) { timers.push_back({time + t, std::move(fn)}); }
	void ring() { for (int i = (int)timers.size() - 1; i >= 0; i--) if (i < (int)timers.size() && timers[(size_t)i].t <= time) { auto f = std::move(timers[(size_t)i].fn); timers.erase(timers.begin() + i); f(); } }
	/** How bright it is where the lens is. */
	double around(const V3& p) { V3 b = fx.lightAt(p); return b.x * 0.3 + b.y * 0.59 + b.z * 0.11; }
	// ---- what the rules do with it
	virtual void noise(const V3& p, double radius, const char* kind, Person* src) { (void)p; (void)radius; (void)kind; (void)src; }
	virtual void bullet(const V3& o, const V3& d, Person& from) { (void)o; (void)d; (void)from; }
	/** A shotgun's: nine at once, each on its own way. */
	virtual void volley(const V3& o, const V3& d, Person& from) { bullet(o, d, from); }
	/** Says a line; nobody at all is the dispatcher. Returns how long it takes, or 0 if nothing was said. */
	virtual double say(Person* who, const std::vector<std::string>& keys, const SayO& o = {}) { (void)who; (void)keys; (void)o; return 0; }
	double say(Person* who, const char* key, const SayO& o = {}) { return say(who, std::vector<std::string>{key}, o); }
	virtual bool talking(Person* who, int rank = 0) { (void)who; (void)rank; return false; }
	virtual void cryOut(Person& who, bool leg) { (void)who; (void)leg; } virtual void lastBreath(Person& who, bool head) { (void)who; (void)head; }
	virtual void caption(const std::string& who, const std::string& text, double dur) { (void)who; (void)text; (void)dur; }
	virtual std::vector<Person*> mates(Person& of) { (void)of; return {}; } virtual bool inMatch() const { return false; } virtual bool prep() const { return false; } virtual bool busy() const { return false; } virtual int round() const { return 0; }
	/** Somebody's flash, seen by our lens. */
	virtual void dazzle(const V3& p, double k) { V3 a = p - cam.p; double d = a.len(); if (d > 20 || d < 0.05 || a.div(d).dot(cam.q * V3(0, 0, -1)) < 0.35 || !world.clear(cam.p, p)) return; pipe.burn(k * 0.75 * (1 - d / 20), around(cam.p)); }
	virtual void onStep(Body& who) { (void)who; } virtual void onDown(Body& who, const Blow& hit) { (void)who; (void)hit; }
	virtual void playerDown(Person* by, bool head) { (void)by; (void)head; } virtual void cuffed() {}
	/** Everybody who is on the floor, you included. */
	virtual std::vector<Person*> lying() { std::vector<Person*> l; for (Person* h : crowd) if (h->down && h->rag) l.push_back(h); return l; }
};
} // namespace hw
