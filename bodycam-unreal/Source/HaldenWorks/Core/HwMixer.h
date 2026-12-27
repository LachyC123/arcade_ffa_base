// What is heard in the building, and by whom: finds the way a sound takes round the corners to the wearer's chest, knocks and rubs the camera against the
// webbing (audio.js, mic.js), and gives everybody a mouth (voices.js). HwDesk.h does the mixing.
#pragma once
#include "HwDesk.h"
#include "HwRules.h"
namespace hw {
/** A file of recordings as the web game packs them: four bits a sample, or sixteen for the ones a computer made. */
class Bank {
public:
	struct Take { size_t at = 0, n = 0; double gain = 1; int text = 0; }; using Lines = std::map<std::string, std::vector<Take>>;
	double rate = 0; Lines s; std::map<std::string, Lines> v; std::vector<std::string> en; bool load(std::vector<uint8_t> file); /** A second file of the same kind behind the first. */ bool more(std::vector<uint8_t> file); TapeP clip(const Take& t) const; bool wide = false;
private:
	std::vector<uint8_t> bytes;
};
/** Straight to the ear, or round the corner: further to go, no edge left, and it seems to come from the doorway it arrives through. */
struct Heard { V3 p; double d = 0, g = 1, lp = 0; bool vis = true; };
class Sound : public Audio {
public:
	explicit Sound(double rate = 48000) : desk(rate) {} Desk desk; World* world = nullptr; std::function<void(const V3&)> shotNear; std::string missing; Dice luck{77};
	/** Recordings first, then what fills the gaps. */
	void open(const std::vector<const Bank*>& banks); bool ready() const { return !s.empty(); }
	// ---- what the rules ask for
	void play(const std::string& name, const Snd& o = {}) override; void ownShot(double room) override; void farShot(const V3& p) override; void ownRifle(double room) override; void farRifle(const V3& p) override; void ownShotgun(double room) override; void farShotgun(const V3& p) override; void whiz(const V3& from, const V3& to, double close) override; void bang(const V3& p, double d) override; void duck(double k, double wait) override { desk.duck(k, wait); } void ring(double k) override { deaf = std::max(deaf, k); }
	void knock(const char* name, double gain = 1, double rate = 1, double delay = 0) override { Snd o; o.gain = gain; o.rate = rate; o.delay = delay; o.body = true; play(name, o); } void jolt(double k, double loose = 0.3) override; void forget() override { known.clear(); }
	/** Every picture: where the camera is, which room it is in, the lamp that hums nearest, how much covers the lens and how busy the arms are. */
	void update(double dt, const Cam& cam, const std::string& zone, const V3* lamp, double cover, double arm); double volume = 1, deaf = 0; void still() { deaf = 0; first = true; }
	Heard hear(const V3& pos); struct Seen { double near_, back, top, pan; }; Seen spot(const Heard& h, double carry = 1, double lp = 0) const; TapeP take(const std::string& name); double r(double a, double b) { return a + luck.next() * (b - a); } V3 ear{0, 1.4, 0};
private:
	std::map<std::string, std::vector<TapeP>> s; std::map<std::array<int, 4>, Heard> known; V3 fwd{0, 0, -1}, right{1, 0, 0}; double nextDrip = 2; void put(const std::string& name, const Snd& o, const Heard* h, const V3* to);
	// ---- the case of the camera
	void move(double dt, const M4& m, Desk::Dials& d); bool first = true; double R[9] = {}, w[3] = {}, v[3] = {}, W = 0, peak = 0, hush = 0, calm = 1; V3 at;
};
class Voices : public Talk {
public:
	Voices(Rules& game, Sound& a) : g(game), a(a) {} Bank people; bool title = true;
	double say(Person* who, const std::vector<std::string>& keys, const SayO& o) override; bool busy(Person* who, int rank) override; void hit(Person& who, bool leg) override; void fall(Person& who, bool head) override; void clear() override; void update(double dt) override; void shot(const V3& pos);
private:
	struct How { double loud, room, carry; int rank; char kind = 'o'; }; struct Mouth { int id = 0, rank = 0; double end = 0, phase = 0, wait = 0, loud = 1; bool radio = false, natural = false; How how; }; struct Clips { std::vector<int> bag; int last = -1; };
	Rules& g; Sound& a; std::map<Person*, Mouth> mouths; std::map<std::string, Clips> bags; std::vector<std::pair<std::string, TapeP>> cache; double airT = 0, chatT = 40, checkT = 0; std::map<std::string, double> said;
	static How how(const std::string& key); static std::pair<std::string, double> of(const Person* x); std::pair<TapeP, std::string> clip(const std::string& v, const std::string& key); void quiet(Person* x, double fade = 0.025); void place(Mouth& m, Person& x, const Heard& h, Desk::Speech* fresh); void key(double t, double end, double far_); void squelch(const char* name, double t, double gain); double r(double x, double y) { return a.r(x, y); } bool ch(double p) { return a.luck.next() < p; } bool there(Person* x) const; std::string any(std::initializer_list<const char*> l) { return l.begin()[(size_t)(a.luck.next() * (double)l.size())]; }
};
} // namespace hw
