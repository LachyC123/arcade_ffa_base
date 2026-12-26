// What people do around the fighting. The web game has none of this, so nothing in here happens unless a match is opened with `alive`.
// Nobody plays a scene: every one of these is something a person may do when the moment is right for it, and may just as well leave out.
#pragma once
#include "HwRules.h"
namespace hw {
/** One soldier: the lamp on the gun, the hands, the second gun, wounds, nerves, and an eye for the officer they work with. */
class Life {
public:
	Soldier& me; Match& m; Rules& g; bool lamp = false; double hurtT = -99, light = 0.05; // hurtT: when they were last hit
	Life(Soldier& who, Match& match);
	/** Every frame once they have decided what to do. May change where they look, whether they aim and how fast they go. */
	void step(double dt, Will& w); void ready(double dt);
	/** Nobody sees through a wall. If there is one in the way, they watch the edge of it, where somebody would have to come out. */
	void sights(double dt, Will& w); /** At the start of a round: turned to the way out, more or less. */ void place(const V3& to); /** There is one on the floor who is not dead. Not everybody walks past. */ void mercy(Body& x);
	/** One of the small things people do with an empty minute. */
	bool idle();
	/** Stop and listen: a fist goes up, and whoever is close by stops as well. */
	void halt(double t); void heard(const V3& p); void friendly(Person& by); void shotAt(); void hit(Person* by); void lostSight(const V3& p); void cover(Person& who, double t, const V3& at);
	// ---- what they were taught (HwDrill.cpp)
	void drill(double dt, Will& w); void dropped(Person& x); double sector(double base, double to);
private:
	struct Scan { double t = -1, dur = 0, side = 1; V3 at; bool did = false; } scan; double rearT = 0, rearW = 2, pieT = 0, pieW = 0, giveW = 0; bool pied = false; void ground();
	struct Cover1 { Person* who = nullptr; double t = 0; V3 at; } cov; double lampT = 0, wantT = 0, offT = 0, lookT = 0, fond, muzT = 0, muzWait = 0, nodAt = 0, starT = 0, starWait = 0, passT = 0, glareT = 0, glareW = 0, warnT = 0, aloneT = 0, wrapWait = 0, wipeT = 0, gunT = 0, outT = 0, haltT = 0; bool wants = false, tested = false; int inDark = 0; struct Edge { V3 of, at, from; double t = 0; bool on = false; } edge; double openT = 0, openYaw = 0, openFor = 9, wallT = 0; bool tight = false; Body* pity = nullptr; double pityT = 0; double room(double yaw) const; V3 through(const V3& p); double open(double yaw); bool spare(double dt, Will& w);
	bool calm() const { return !me.target && me.alertT <= 0 && !me.haul && !me.shut && !me.scram && me.rl <= 0; } void lamps(double dt); void guns(double dt); bool officer(double dt, Will& w); void glare(double dt, Will& w); void warn(double dt); void nerves(double dt); bool wounds(double dt, Will& w); bool aside(double by, const V3& from);
};
/** Both sides of a match: who said what when, who has gone quiet, who is loading, who should be asked whether they are all right. */
class Company {
public:
	Match& m; Rules& g; explicit Company(Match& match); void update(double dt);
	/** Says it unless this side has just said it, or is talking about something else. How long it takes, or 0. */
	double tell(Person& who, const char* key, double every, SayO o = {});
	void fell(Person& x, bool witnessed); void loading(Person& x, double len); void moving(Person& x); void ask(Person& x); void clear() { gone.clear(); worry.clear(); last.clear(); bled.clear(); }
	/** The nearest of the others who could lend a hand to this one: not the officer, and nobody who has somebody in their sights. */
	Soldier* spare(Person& to, double r, bool sees = true) const; /** Where the trouble is, as far as this side knows. */ V3 trouble(Person& x) const;
private:
	struct Gone { Person* x; double t; int n; Soldier* by; }; std::vector<Gone> gone; struct Worry { Person* x; double t; int n = 0; }; struct Bled { double moan = 3, look = 0, stood = 0; bool warned = false; std::vector<Person*> met; }; std::map<Body*, Bled> bled; void bleeding(double dt); std::vector<Worry> worry; std::map<std::string, double> last; double was = 100; bool wasLoading = false, wasRunning = false;
};
} // namespace hw
