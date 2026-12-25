// The same stand-in for the core: see stage.mjs.
#pragma once
#include "lib.h"
#include "../../Source/HaldenWorks/Core/HwBody.h"
namespace hw {
inline int noted = 0; inline Put note(const std::string& k) { return Put(k + "." + std::to_string(++noted)); } inline V3 where(const V3& p) { return p.x < 1e8 ? p : V3(); }
struct ToldAudio : Audio {
	void play(const std::string& k, const Snd& s) override { note("snd_" + k) << s.gain << where(s.pos) << s.wet << s.delay << s.rate << s.lp << s.carry << s.body; } void ownShot(double r) override { note("ownshot") << r; } void farShot(const V3& p) override { note("farshot") << p; } void whiz(const V3& a, const V3& b, double k) override { note("whiz") << a << b << k; } void bang(const V3& p, double d) override { note("bang") << p << d; } void duck(double k, double t) override { note("duck") << k << t; } void ring(double k) override { note("ring") << k; }
	void knock(const char* k, double g, double r, double d) override { note(std::string("knock_") + k) << g << r << d; } void jolt(double k, double l) override { note("jolt") << k << l; }
};
struct ToldFx : Fx {
	double muzzle(const V3& p, const Q4& q, bool own) override { note("muzzle") << p << q.w * q.w << own; return 0.8; } Puff& puff(const V3& p, const V3& v, const PuffO& o) override { note("puff") << p << v << o.size << o.grow << o.life << o.a << o.drag << o.lift; return nobody; } void bit(const V3& p, const V3& v, double a, double s) override { note("bit") << p << v << a << s; } void casing(const V3& p, const V3& d, const V3&) override { note("casing") << p << d; } void impact(const Hit& h, const V3& d, const V3*) override { note("impact") << h.p << h.n << d; } void scuff(const V3& p) override { note("scuff") << p; } void hitPuff(const V3& p, const V3& d) override { note("hitpuff") << p << d; } void ripple(double x, double z, double k) override { note("ripple") << x << z << k; } void wisp(const V3& p, double k) override { note("wisp") << p << k; }
	void bloodHit(const V3& p, const V3& d, const Splat& s) override { note("bloodhit") << p << d << s.head; } void fling(const V3& p, const V3& v, double r) override { note("fling") << p << v << r; } void wipe() override { note("wipe"); } void tidy() override { note("wipe"); } void wound(Person&, const V3& p, const V3& d, const Splat&) override { note("wound") << p << d; }
};
struct ToldHost : Host { int drop(const char*, const M4& m, const V3& v) override { note("drop") << m.pos() << v; return 0; } };
struct ToldGame : Game {
	using Game::Game; void tick(double dt) { time += dt; ring(); } void noise(const V3& p, double r, const char* k, Person*) override { note(std::string("noise_") + k) << p << r; } void bullet(const V3& o, const V3& d, Person&) override { note("bullet") << o << d; }
	double say(Person* who, const std::vector<std::string>& ks, const SayO& o) override { std::string n = "say"; for (auto& k : ks) n += "_" + k; note(n) << (who ? 0 : 1) << o.loud << o.delay << o.rank; return 1.1; } using Game::say;
	void cryOut(Person&, bool leg) override { note("hurt") << leg; } void lastBreath(Person&, bool head) override { note("last") << head; } void caption(const std::string&, const std::string& t, double d) override { note("caption") << (double)t.size() << d; } void cuffed() override { note("cuffed"); } void playerDown(Person*, bool head) override { note("down") << head; }
	void onStep(Body& who) override; void onDown(Body& who, const Blow& hit) override; void dazzle(const V3& p, double k) override { note("dazzle") << p << k; }
};
inline void ToldGame::onStep(Body& who) { note("tread") << who.pos; } inline void ToldGame::onDown(Body& who, const Blow& hit) { note("fell") << who.pos << hit.dir; }
struct Stage { ToldAudio audio; ToldFx fx; ToldHost host; Json layout = Json::parse(words("../../Import/data/layout.json")); ToldGame g{host, audio, fx}; std::unique_ptr<Doors> doors; Stage() { g.people.load(file("../../Import/data/people.hwb")); g.world.load(layout); } void hang() { doors = std::make_unique<Doors>(g, layout); g.doors = doors.get(); } };
} // namespace hw
