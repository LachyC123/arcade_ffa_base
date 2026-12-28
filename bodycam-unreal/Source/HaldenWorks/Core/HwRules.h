// The rules (match.js, and the part of main.js that holds everything together).
//   elim   last side standing takes the round
//   bomb   one side carries a device to a painted site and sets it, the other stops them
// First to N rounds. Sides swap once, half way. Side 0 is blue tape, yours; side 1 is red.
#pragma once
#include "HwCrowd.h"
namespace hw {
class Rules; class Company;
/** Everybody's voice. HwMixer.h answers this with the recordings; the comparison tests only write down who said what. */
struct Talk {
	virtual ~Talk() {}
	/** Nobody at all is the dispatcher. */
	virtual double say(Person* who, const std::vector<std::string>& keys, const SayO& o) { (void)who; (void)keys; (void)o; return 0; }
	virtual bool busy(Person* who, int rank) { (void)who; (void)rank; return false; }
	virtual void hit(Person& who, bool leg) { (void)who; (void)leg; } virtual void fall(Person& who, bool head) { (void)who; (void)head; } virtual void clear() {} virtual void update(double dt) { (void)dt; }
};
/** What may be written over the picture. The engine draws it, and only while somebody asks for it. */
struct Hud {
	struct Card { std::string kicker, title, text, tone; double until = -1; } card; struct Line { std::string by, what, who; int byTeam = -1, whoTeam = 0; }; std::vector<Line> feed; struct Caption { std::string who, text; double until = 0; }; std::vector<Caption> captions;
	std::string work, watching, hint, tag; double workK = 0; V3 tagAt; bool on = false, board = false, always = false; double t = 0, held = 0; bool was = false; double black = 0; // black: between two clips
};
struct Stat { std::string name; int team = 0, k = 0, hs = 0, d = 0, o = 0; };
struct Device { enum { CARRIED, DROPPED, SET, SAFE, GONE } state = CARRIED; Person *by = nullptr, *who = nullptr; V3 p; double fuse = 0, beep = 0, yaw = 0, blink = 0; bool seen = false; };
struct Site { char k; V3 p; const char* place; };
extern const Site SITES[2];
class Match {
public:
	enum Phase { PREP, LIVE, POST }; struct Setup { bool bomb = false; int size = 3, target = 4, level = 1; bool rifles = false, alive = false, turns = false; }; // turns: the two sides change ends after every round, not only half way
	Rules& g; World& w; Setup o; Phase phase = PREP; double t = 0, left = 0; int round = 0, score[2] = {0, 0}, winner = -1; bool over = false, done = false; std::vector<Stat> stats; std::vector<std::unique_ptr<Soldier>> bots, gone; std::vector<Person*> up[2];
	struct Seen { Person* e; V3 p; double t = 0, first = 0; Person* by = nullptr; bool sure = false; }; std::vector<Seen> intel[2]; double talk[2] = {0, 0}, callT[2] = {0, 0}, flankT[2] = {0, 0};
	struct Past { int side = 0; V3 p; bool foe = false, died = false; double w = 1; std::string by; }; std::vector<Past> past; std::map<std::string, Fate> fate; std::map<std::string, Nature> who; Agreed plan[2]; double fav[2][PLANS], sites[2] = {1, 1}; int sorts[2][TRAITS], site = 0; Device dev; std::shared_ptr<Guest> guest; bool shutOnce = false; std::map<std::string, int> did; ChestCam lens; std::shared_ptr<Company> co; struct Watch { Person* who = nullptr; double t = 0; }; std::optional<Watch> watch;
	Match(Rules& game, const Setup& s); void begin(); // the first round starts here, once the rules know there is a match
	static int side(const Person& x) { return x.team == "red" ? 1 : 0; } Stat& stat(const Person& x) { return stat(x.name, side(x)); } Stat& stat(const std::string& name, int team);
	std::vector<Person*> everyone(); std::vector<Person*> foes(int s) const { return up[1 - s]; } std::vector<Person*> mates(const Person& me) const { std::vector<Person*> L; for (Person* x : up[side(me)]) if (x != &me) L.push_back(x); return L; }
	/** Whoever is still up to speak on the radio. */
	Person* voice() const { for (Person* x : up[0]) if (!x->player) return x; return nullptr; }
	bool south(int team) const { const bool swapped = o.turns ? round % 2 == 0 : round > o.target - 1; return (team == 0) != swapped; } int attack() const { return south(0) ? 0 : 1; } V3 home(int team) const; int den(int team) const { return o.turns && !south(team) ? team + 2 : team; } /* what they remember belongs to the end they started from */
	void start(); void refresh(); void end(int team, const std::string& why); void update(double dt, const Input& in);
	// ---- who knows what
	void report(Person& who, Person& e); void heard(Person& who, Person& e, const V3& p, int kind); std::optional<Hot> hot(Soldier& me); std::vector<Soldier*> others(Soldier& me, Person& e); bool flank(Soldier& me, Person& e, const V3& p); void contact(Soldier& who, Person& e); void count(const char* k) { did[k]++; }
	// ---- what they do about it
	Job job(Soldier& me); bool working(Soldier& me, Work what, double dt); void down(Person& x, Person* by, bool head);
	/** Seconds on the clock, or -1 when it has stopped. */
	int clock() const { return phase == POST ? -1 : std::max(0, (int)std::ceil(left)); }
	bool lampOn() const { return dev.state == Device::SET && dev.blink > 0; }
private:
	double work = 0; std::optional<Act> busy; Input input;
	void learn(int team, const V3& p, bool foe, double k, const std::string& by); void forget(); Agreed agree(int team); void settle(int win); void set(Person& me); void defused(Person& me); void device(double dt, const Input& in); void boom(); void word(Person& x, Person* by); void spectate(double dt, const Input& in); void tag(); void place(double yaw) { dev.yaw = yaw; dev.seen = true; }
	friend class Rules;
};
/** Everything that runs a job, one frame after the other. The engine makes one of these and asks it what to draw. */
class Rules : public Game {
public:
	struct Kit { std::string model; bool helmet = true, goggles = false; int cloth = 0; }; std::vector<Kit> kits[2]; Talk* talk = nullptr; Hud hud; std::unique_ptr<Match> match; std::unique_ptr<Player> you; double shoutT = 0; struct Cut { double t = 0; bool swap = false; }; std::optional<Cut> cutting; std::function<void(const Match&)> matchOver; std::function<void()> tips;
	using Game::Game; using Game::say; ~Rules() override;
	void open(const Match::Setup& s); void step(double dt, Input in);
	void clearTimers() { timers.clear(); hud.captions.clear(); } void tidy(); void reboot(double k = 1) { pipe.fresh = true; pipe.glitch = k; if (k > 0) pipe.flash = std::max(pipe.flash, 0.5 * k); } void cut();
	void noise(const V3& p, double radius, const char* kind, Person* src) override; void bullet(const V3& o, const V3& d, Person& from) override; void volley(const V3& o, const V3& d, Person& from) override; void shout(); void callout();
	double say(Person* who, const std::vector<std::string>& keys, const SayO& o = {}) override { return talk ? talk->say(who, keys, o) : 0; } bool talking(Person* who, int rank = 0) override { return talk && talk->busy(who, rank); } void cryOut(Person& who, bool leg) override { if (talk) talk->hit(who, leg); } void lastBreath(Person& who, bool head) override { if (talk) talk->fall(who, head); }
	void caption(const std::string& who, const std::string& text, double dur) override { if (text.empty()) return; while (hud.captions.size() > 1) hud.captions.erase(hud.captions.begin()); hud.captions.push_back({who, text, time + dur}); }
	std::vector<Person*> mates(Person& of) override { return match ? match->mates(of) : std::vector<Person*>(); } bool inMatch() const override { return !!match; } bool prep() const override { return match && match->phase == Match::PREP; } bool busy() const override { return match && match->busy.has_value(); } int round() const override { return match ? match->round : 0; }
	void onStep(Body& h) override { if (match) noise(h.pos, h.speed > 2.2 ? 11 : h.speed > 1.2 ? 5 : 2.5, "step", &h); } void onDown(Body& h, const Blow& hit) override { if (!h.own && match) match->down(h, h.killer, hit.head); } void playerDown(Person* by, bool head) override { if (match) match->down(*me, by, head); }
	std::vector<Person*> lying() override { auto l = Game::lying(); if (me && me->shell && me->shell->isDown()) l.push_back(me->flesh()); return l; }
private:
	void glance(double dt, bool key);
};
} // namespace hw
