// The two teams (soldier.js, mind.js, tactics.js, deeds.js): who they are, what they notice, how they fight, and what they do for each other.
// Nobody has a route. Everybody picks the next thing to do from what they like, know and fear, and now and then changes their mind.
#pragma once
#include "HwBody.h"
namespace hw {
class Match; class Soldier; class Life;
// ------------------------------------------------------------ what they do with a building (tactics.js)
inline double flat(const V3& a, const V3& b) { return hypot2(a.x - b.x, a.z - b.z); }
/** Rounds the way the web game does: halves go up. */
inline double nearest(double x) { return std::floor(x + 0.5); }
using Eyes = std::vector<V3>;
/** Extra cost of a square metre of floor when `eyes` might be watching it. */
World::Cost watched(const World& w, const Eyes& eyes);
/** How much of a path those eyes can see, 0..1, and how long it is. */
std::pair<double, double> exposure(const World& w, const World::Path& path, const Eyes& eyes);
struct Cover { V3 p, q; bool out = false, low = false; double side = 0, cost = 0; }; // out: there is a `q` to step out to
/** Somewhere to fight from. Crouched there nobody in `eyes` sees you, and there is a way to shoot back. */
std::optional<Cover> coverSpot(const World& w, const V3& me, const Eyes& eyes, double r, const std::vector<Person*>& mates, const V3* old);
struct Round { V3 p; World::Path path; double seen = 0, L = 0; };
/** A place to come at `p` from the side: open to it, well away from the line `from` is holding. */
std::optional<Round> wayRound(World& w, const V3& me, const V3& p, const V3& from);
/** A spot with something solid at its back or side, but a view of what matters. */
std::optional<V3> post(const World& w, const V3& c, double near1, double far1, const V3* see);
/** Somewhere within a ring round `p`. */
std::optional<V3> around(const World& w, const V3& p, double near1, double far1, int tries = 24, bool see = false);

// ------------------------------------------------------------ who they are (mind.js)
enum Trait { PUSH, CARE, SLY, PACK, TRIG, TRAITS };
enum Plan { P_FREE, P_SPLIT, P_RUSH, P_SLOW, P_BIDE, PLANS };
constexpr double PLAN0[PLANS] = {3, 1.6, 1.1, 1.4, 1};
struct Nature { double k[TRAITS] = {}, hand = 0; Manner man; static Nature make(int known); };
/** How the last round went for somebody. */
struct Fate { bool died = false; double at = 0; int kills = 0; };
/** What a side feels like doing. */
struct Agreed { int k = P_FREE; std::vector<V3> at; };
enum class Work { NONE, PICK, PLANT, DEFUSE };
/** Something to do when nobody is in sight. */
struct Job {
	V3 p, look; bool looks = false; Body* at = nullptr; double hold = -1, near1 = 0, wait = -1, again = 0; bool run = false, slow = false, sneak = false, crouch = false, stay = false, free_ = false, flee = false, safe = false, did = false, said = false, wrap = false; Work work = Work::NONE; Person *flank = nullptr, *tail = nullptr; Body* check = nullptr;
	const V3* eyes() const { return at ? &at->mid : looks ? &look : nullptr; } void see(const V3& v) { look = v; looks = true; }
};
/** Freshest thing somebody could act on. */
struct Hot { V3 p; double t = 0, first = 0, d = 0; Person* e = nullptr; };
class Mind {
public:
	enum Say { S_NONE, S_GO, S_ROUND, S_WAIT, S_NO }; enum Doubt { D_NONE, D_LISTEN, D_OTHER, D_BACK };
	double push, care, sly, pack, trig, hand = 0, waitTo = 0, hunt = 0, start = 0, turn = 0, eyeT = 0, bored = 0, news = 0, arm = 0; int legs = 0, stops = 0, alone = 0, plan = P_FREE; Manner man; Person* pal = nullptr; std::vector<V3> been; std::optional<V3> first, eye; Say said = S_NONE; World::Cost cost;
	Mind(Soldier& me, const Nature& n, Match& M, const Fate* last);
	/** The nearest thing worth a look from here: a corner somebody came round before. */
	const V3* recall(const double* ahead = nullptr); const V3* scan(double dt); V3 threat(const V3& p);
	/** The next thing to do. `to`: something everybody wants to get to. */
	Job next(const V3* to = nullptr, double pull = 1); Job settle(const V3& p, double k); bool tailing(double dt, Job& J); Doubt doubt(double dt, const Job& J); Say answer(const Hot& h);
private:
	Soldier& me; Match& M; World& w; std::shared_ptr<std::vector<float>> dear; V3 base() const; void dislikes(); Person* friend_(); Job tail(Person& f);
};

// ------------------------------------------------------------ what they do for somebody who is down (deeds.js)
struct Haul { enum Ph { GO, GRAB, PULL, DROP } ph = GO; Body* who = nullptr; double t = 0, side = 1, beat = 0, gone = 0, slow = 0, pull = 0; V3 to, last; bool hasWay = false, hasLast = false; double way = 0; int again = 0, n = 0; Eyes eyes; Tow tow; };
/** Somebody comes over to look at the one who is down, and at the little light on the vest. */
struct Guest { Ragdoll* of = nullptr; bool will = false; Soldier* who = nullptr; double t = 0; enum { NONE, NEAR, DARK } state = NONE; };
struct Shut { std::shared_ptr<Guest> g; V3 S, L; enum { GO, BEND, REACH, HOLD } ph = GO; double t = 0, low = 0, k = 0, n = 0; bool hasLow = false, said = false; };

/** Where the eyes wander while somebody holds a spot. */
struct Gaze { double t = 0, to = 0, step = 0, hand = 0; bool low = false; std::optional<double> base; };
struct Level { double see, react, aim, turn, tac; };
extern const Level LEVELS[3]; // easy, normal, hard
class Soldier final : public Body {
public:
	Match& m; const Level& lv; std::unique_ptr<Mind> mind; Person *target = nullptr, *hurtBy = nullptr, *eyeOn = nullptr, *tapFor = nullptr; std::map<Person*, double> aw; std::shared_ptr<Job> job; int step = 0, site = 0; bool swapped = false; // site: the one they keep an eye on
	struct Chase { V3 p; double t = 0; }; std::optional<Chase> chase, hold; struct Nest : Cover { enum { GO, HIDE, OUT } ph = GO; double t = 0, wait = 0, bad = 0; int n = 0, max = 1; bool touched = false, down = false; }; std::shared_ptr<Nest> nest; std::optional<V3> oldNest; struct Scram { V3 look; double t = 0, at = 0, wait = 0; bool run = false; }; std::shared_ptr<Scram> scram; struct Shock { Body* who = nullptr; double t = 0; } shock; Body* pal = nullptr; std::shared_ptr<Haul> haul; std::shared_ptr<Shut> shut;
	std::optional<Gaze> gaze; std::optional<double> scanFrom, fuss;
	double senseT = 0, holdT = 0, chaseT = 0, scanAt = 0, work = 0, alertT = 0, pauseT = 0, block = 0, blockT = 0, backT = 0, wallT = 0, supT = 0, breakT = 0, callT = 0, squat = 0, dropT = 0, ears = 0, shakeT = 0, nodT = 0, eyeT = 0, tapAt = 0, listenT = 0, swearT = 0, mindedAt = -9, friendT = 0, fought = 0, lay = -1; int sup = 0, tries = 0, lastFid = -1; bool creep = false, arrived = false, tried = false, ducked = false;
	Soldier(Game& g, Match& m, const std::string& model, const V3& at, double yaw, bool helmet, bool goggles, const std::string& team, const std::string& name, int level, int n);
	/** What they do besides fighting (HwLife.h). Only in a match with `alive`. */
	std::shared_ptr<Life> life; bool torchOn() const override;
	/** The person inside. */
	void settleIn(std::unique_ptr<Mind> mind);
	Person* foe() override { return target ? target : Body::foe(); }
	void brain(double dt) override; void rhythm(const V3* at) override; void reload() override; void fallDown(const Blow& hit, bool lost = false) override; void afterHit(const Mark& h, const V3& d, Person* from) override; void patted(Person& by) override;
	/** Someone on this side has just gone down. */
	void lost1(Person& x); void hear(const V3& p, const char* kind, double dist, Person* src); void suppress(double d, Person* from, const Close* at = nullptr); void call(const char* what); void drop() { job.reset(); chase.reset(); hold.reset(); nest.reset(); pal = nullptr; creep = false; arrived = false; kneel = 0; }
	bool working() const { return job && job->work != Work::NONE; } bool lane(const V3& at); // no friend between the muzzle and there
private:
	struct Wall { V3 p, n; }; std::optional<Wall> wall(); Eyes eyes(); void sense(double dt); void engage(Person& e); bool manners(double dt, bool aim); bool dig(double r); Will peek(double dt, std::shared_ptr<Nest> N); bool bolt(Person& from); std::optional<Will> dive(double dt); void leave(); void pin(); Will fight(double dt); bool away(); Will lose(); struct Bend { V3 look; double slow = 1; }; std::optional<Bend> bend(); Will duty(double dt); Will keepWatch(double dt, const Job& J); void getReady(double dt); V3 sweep();
};
inline Soldier* soldier(Person* p) { return p && !p->player ? static_cast<Soldier*>(p) : nullptr; }
/** Is there anything to be done for this one, and is it worth it? */
bool consider(Soldier& me, Body& o);
/** Hands off, for whatever reason. */
void letGo(Soldier& me);
/** Every frame of it. What the legs, the eyes and the gun should do, or nothing when it is over. */
std::optional<Will> rescue(Soldier& me, double dt);
/** After the player has gone down and the picture lies still: does anybody come over to look? */
int visit(Match& M, double dt);
std::optional<Will> smother(Soldier& me, double dt);
} // namespace hw
