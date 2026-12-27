// The people in the building (hostile.js): filmed legs, an upper body that is worked out as it goes, and nerves.
// Everybody has one of these. What they do with it is decided in HwCrowd.h, and the officer behind the camera wears one too (Fallen).
#pragma once
#include "HwPlayer.h"
#include <optional>
namespace hw {
enum class Mood { IDLE, GUARD, ENGAGE, DOWN };
/** What a left hand can be busy with. */
enum class Ge { DOOR, GUARD, HURT, WALL, TAP, CHECK, GO, RADIO, CAM, HAUL, SHUT, HALT, POINT, PUSH, WRAP, WIPE, LID }; // the last six only in a match with `alive`: a raised fist, a finger, a hand on somebody's barrel, a bandage, a sleeve across the brow, a helmet pushed back up
struct Gest { Ge what = Ge::GO; double t = 0, dur = 0, side = 0, shut = 0, gap = 0; const Palm* palm = nullptr; V3 p, n; Person* who = nullptr; bool off = false, hit = false, fist = false; };
/** Where a bullet met a body: how far along, what it does, and which part. */
struct Mark { bool yes = false; double t = 0, dmg = 0; int i = 1; bool head = false, limb = false, hard = false; }; // hard: the plate stopped it
/** One ball of a shotgun's load in somebody: what it met, where, and which way it flew. */
struct Pellet { Mark m; V3 at, d; };
/** A bullet that has gone by: where, and where it came from. */
struct Close { V3 p, from; bool wall = false; };
/** What the legs, the eyes and the gun should do next. */
struct Will { double want = 0; bool looks = false; V3 look; bool aim = false; bool over = false; Will() {} Will(double w, bool a) : want(w), aim(a) {} Will(double w, const V3& l, bool a) : want(w), looks(true), look(l), aim(a) {} };

class Body : public Person {
public:
	Game& g; World& world; Rig rig; Mixer mixer; Legs legs; Pistol gun; int arm = 0; rifle::Rifle rfl; pump::Shotgun sg; int big = RIFLE; bool shell = false; M4 shellM, gunM; /* big: which of the two long guns is theirs; shell: one for the shotgun in the left hand, and where */ std::string nick; // which of the models this is
	enum { C_CROUCH, C_FRET, C_IDLE, C_LIMP, C_LOOK, C_NERVOUS, C_ROLL, C_RUN, C_SCAN, C_ARMS, C_LEG, C_SPRINT, C_WALK, C_FAST, CLIPS };
	// ---- state, under the names the web game uses
	V3 mid{0, 1, 0}, home, last; double headR = 0.110, health = 100, aimYaw = 0, aimPitch = 0, lookPitch = 0, stateT = 0, aware = 0, raise = 0, low = 0, fear = 0, nerve = 0.5, skill = 1, think = 0, seenT = 99, lost = 99, shotT = 0, react = 0, wait = 0, kneel = 0, seed = 0, hurtSlow = 0, armour = 0, turnK = 1, exert = 0, br = 0, ph = 0, psi = 0, free_ = 0, seek = 0, dist = 99, fireErr = 0, rl = 0, rlen = 1, spurt = 0, wantLean = 0, nod = 0, shotAt = -9, downT = 0, hk = 0;
	bool visor = false, armed = true, seen = false, running = false, behind = false, back = false, turning = false, gunSeen = true; int burst = 0, fired = 0, mag = 7, lap = 0, idleClip = C_IDLE; Mood state = Mood::IDLE; Person* killer = nullptr; Body* helper = nullptr; bool wounded = false; double downAim = 0; /** That was the last of it: at once, or after `tail` seconds. */ void finish(double tail); /* wounded: out of the fight but not gone; downAim: how far below level they point at something on the floor */ bool open = false; V3 openTo; Person* openBy = nullptr; int kept = 7; bool slung = false; double slingK = 0, chk = 0, chkT = 0, swapT = -1, swapLen = 1; int swapTo = 0; M4 slingM, longM; /* two guns: rounds in the one that is not in hand, where the rifle hangs on the back and where it is drawn; chk: the gun tilted towards the eyes for a look at it */ // for somebody lying: who sees to them, and who could see them fall
	struct Six { Spring p{120, 11}, y{120, 11}, r{120, 11}, g{240, 15}, gy{150, 14}, s{210, 15}, lf{70, 11}, ls{70, 11}; } sp; Manner man; Flinch fl; Swing head, trunk, hip; struct Jolt { double t = 9, k = 0; } jolt; struct Glance { double t = 0, yaw = 0, pitch = 0; } glance; struct Peer { bool on = false; double t = 0, dur = 0; V3 p; } peer; struct Fidget { int n = -1; double t = 0, dur = 0; } fid;
	std::unique_ptr<Gest> gest; std::unique_ptr<Ragdoll> phys; double ease = 0; std::optional<V3> goal, way; World::Path path; size_t pi = 1; std::optional<double> homeYaw; struct Sore { Bone* b = nullptr; int s = 0; V3 p; double t = 0; } sore; // s: 0 left arm, 1 right arm, 2 left leg, 3 right leg, 4 body
	struct GaitOf { double at = 0, len = 1.4; bool back = false; }; const GaitOf* gaitOf = nullptr; // somebody whose steps are counted elsewhere

	Body(Game& game, const std::string& model, const V3& at, double yaw0, bool helmet, bool goggles);
	Body* flesh() override { return this; } V3 aimAt() const override { return rig.spine2->at(); } double crouching() const override { return low; } double facing() const override { return aimYaw; }
	virtual Person* foe(); virtual void brain(double dt) { (void)dt; } virtual void afterHit(const Mark& h, const V3& d, Person* from) { (void)h; (void)d; (void)from; } virtual void rhythm(const V3* at) { (void)at; }
	virtual void update(double dt); virtual void fallDown(const Blow& hit, bool lost = false); virtual void reload(); virtual void footfall();
	void fingerPose(); void dropGun(const V3& v); void shout(const char* key) { g.say(this, key); }
	/** Turns the body the way people turn: eyes and head first, then the shoulders and the gun, then the hips, and the feet last. */
	void orient(double dt, const V3* look, bool aim, bool hot); void steer(double dt, double want); void animate(double dt);
	void go(const V3& p, const World::Cost& cost = nullptr) { goal = p; path = world.path(pos, p, cost); pi = 1; if (path.empty()) goal.reset(); } bool follow() { if (path.empty() || pi >= path.size()) return true; const V3& p = path[pi]; if (hypot2(p.x - pos.x, p.z - pos.z) < 0.28) pi++; return pi >= path.size(); }
	void strafe(); void press(Person& P);
	void startle(double k); double jump() const { double t = jolt.t, k = jolt.k; return t > 4 ? 0 : k * (t < 0.05 ? 0 : t < 0.15 ? smooth((t - 0.05) / 0.10) : 0.8 * std::exp(-(t - 0.15) * 3.6) + 0.2 * std::exp(-(t - 0.15) * 0.8)); } double flinch(double k, const Close* at = nullptr);
	void fidget(int n); bool touch(Ge what, double dur, const Gest& o = Gest()); void atDoor(Leaf& L, const char* what, double k) override;
	/** The other gun, please: 1 the rifle, 0 the pistol. False when there is no hand free for it. */
	struct Leant { bool has = false; double at = 0, v = 0, side = 0; } swingT, swingH; /** How far they are turned to one side, -most to most. Something straight behind them does not throw them from one shoulder to the other: they stay with the side they are on, and swing through when it has really changed. */ double swung(Leant& s, double a, double most, double rate, double dt) const;
	struct Lag { bool has = false; double at = 0, t = 9, len = 0.3; V3 raw, shown, off; Q4 q, from; } lag; /** The left hand never vanishes from one place and turns up in another: it travels. */ void follow(double dt, const V3& pole, const Hold* H);
	bool change(int to); bool ditch(); V3 lampAt() const { return gunM * make(arm).lamp; }
	/** This one carries the rifle today, or the shotgun. Of the shotgun `mag` counts every shell that is in it. */
	void issue(int which = RIFLE); double punch() const override { return make(arm).punch; } int left() const { return arm == RIFLE ? (int)std::lround(mag * 1.4) : mag; } bool working() const { return boltLen > 0; } void snipe(const V3* at); void blast(const V3* at); int toLoad() const { return std::max(1, fillTo - mag); }
	void shoot(const V3* at = nullptr); Mark hitTest(const V3& o, const V3& d, double reach) const; void hit(const Mark& h, const V3& o, const V3& d, Person* from); Mark pellet(const V3& o, const V3& d, double reach) const; void hit(const std::vector<Pellet>& in, Person* from); void nurse(double dt, bool calm);
	/** Middle of the face, for the mosaic that keeps it private. */
	V3 face() { V3 c = rig.head->at(); return rig.head->worldQ() * rig.R(*rig.head).q.inv() * V3(0, 0.075, 0.03) + c; }
	bool busy(Ge a) const { return gest && !gest->off && gest->what == a; }
protected:
	void turn(Bone& b, double yaw, const V3& right, double pitch, const V3& fw, double roll); void injure(const Mark& h, const V3& point); void stumble(const Mark& h, const V3& d, const V3& point); void balance(double dt); void settle(double dt); void carry() { if (armed && hasRel) gunM = rig.hand[1]->w * gunRel; } double apart(double dt); V3 elbow(int s) { V3 S = rig.upper[s]->at(), H = rig.hand[s]->at(); return (rig.fore[s]->at() - S.lerp(H, 0.5)).norm(); }
	struct Load { double dip = 0, k = 0, well = 0, seat = 0; }; Load reloading(double dt); double boltAt = 0, boltLen = 0, fillK = 0, feedU = 0; int stroke = 0, fillTo = 0; bool first = false; void pumping(double dt); void nextShell(bool fresh); bool filling(double dt, Load& o); Reach feeding(double k, const V3& right, const V3& fw, const M4& M); bool cycle(double dt, Reach& to); void changing(double dt); void sling(double dt); bool relearn = false; M4 slingFrom; Reach pouch(const Load& L, const V3& right, const V3& fw, const M4& M); Reach cradle(double k, const V3& left, const V3& fw, const Reach* lh); bool gesture(double dt, const V3& right, const V3& fw, Reach& out);
	double W[CLIPS] = {}, rv = 0, square = 0, lean = 0, bow = 1, off = 0, tip = 0, rlk = 0, dk = 0, tuck = 0, lax = -1, port = 0, stuck = 0, af = 0, as = 0, stepAt = -1; bool going = false, rlDone = false, hasRel = false; /** The motion captured part: how much of it (k), standing (still) and walking (step), which way the feet go, and how the gun rides along. */ struct Filmed { double k = 0, still = 0, step = 0, dir = 0, bent = 0; std::vector<double> w; int lap = 0; bool has = false; V3 slow, bob; Q4 slowQ, turn; double x[3][3] = {}, v[3][3] = {}; } fm; bool filmed() const { return g.fluid && g.people.film.on && !own; } void film(double dt, double mv, double cr, double hurtK, double run); double chain(int i, int k, double to, double w, double dt); public: double showFilm() const { return std::max(fm.step, fm.still); } protected: V3 pv; M4 gunRel, magHome; struct Was { Q4 q; V3 p; }; std::vector<Was> pre; struct From { Q4 r; V3 p; Q4 last; bool has = false, skip = false; }; std::vector<From> from;
};
/** The shoulder strap of a vest is a real place on it: where it is now, which way it runs and which way the head is (deeds.js). */
V3 strapOf(Body& o, double side, V3* run = nullptr, V3* head = nullptr);
/** The same place as a mix of the points a falling body is made of. */
void hangBy(Ragdoll& rag, double side, const V3& from, Tow& tow);
Reach gripStrap(Body& me, Gest& G, double k); Reach coverLens(Body& me, Gest& G, double k);
extern const double FIST[4][3], TH_FIST[3][3], HOOK[4][3], TH_FLAT[3][3], PALM_OPEN[4][3], CUP[4][3];
/**
 * The officer's own body. While its owner is up it walks under the lens: vest, legs and boots for anyone who looks down, and a whole
 * person for the sun to throw a shadow of. Head and arms are left out of the picture then, the arms in view are drawn separately.
 */
class Fallen final : public Shell, public Body {
public:
	V3 shift; bool visible = false, veiled = false; GaitOf gait;
	Fallen(Game& game, const std::string& model, bool helmet); Rig& body() override { return rig; } bool isDown() const override { return down; } Body* flesh() override { return this; }
	void hide() override; void live(Player& P, double dt) override; void drop(Player& P, const Blow& hit) override; void update(double dt) override { Body::update(dt); } void footfall() override {} // your own boots are heard elsewhere
};
} // namespace hw
