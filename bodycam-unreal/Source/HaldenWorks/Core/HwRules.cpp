#include "HwRules.h"
#include <map>
#include <set>
namespace hw {
Rules::~Rules() { match.reset(); }
void Rules::open(const Match::Setup& s) { match.reset(); crowd.clear(); clearTimers(); tidy(); hud = Hud(); shots = 0; distance = 0; cutting.reset(); reboot(0); pipe.dazed = 0; me->contact = false; me->team = "blue"; me->calledIn = true; wounds = s.alive; match = std::make_unique<Match>(*this, s); match->begin(); }
void Rules::tidy() { host.tidy(); if (doors) doors->reset(); fx.tidy(); }
/** Black for a moment, then the next clip. */
void Rules::cut() { cutting = Cut{0.24, true}; audio.play("click", {.gain = 0.5, .wet = 0}); }
void Rules::noise(const V3& p, double radius, const char* kind, Person* src) { const bool shot = !std::strcmp(kind, "shot"); for (Person* x : crowd) { if (x == src || x->down) continue; Soldier* h = soldier(x); const double d = h->pos.dist(p); if (d < radius * (shot || world.clear({p.x, 1.5, p.z}, h->eye) ? 1 : 0.55)) h->hear(p, kind, d, src); } }
/** One bullet, from anyone, into anyone. A head is a head, whoever it belongs to. */
void Rules::bullet(const V3& o, const V3& d, Person& from) {
	Hit W = host.ray(o, d, 90); double far1 = W.yes ? W.t : 90; const Hit L = host.things(o, d, far1); if (L.yes && !L.thin) { far1 = L.t; W.yes = false; } Player& P = *me; const bool mine = &from == &P; if (mine) noise(P.pos, 45, "shot", &P); Mark best; Person* who = nullptr;
	for (Person* x : crowd) { if (x == &from) continue; const Mark m = soldier(x)->hitTest(o, d, far1); if (m.yes && (!who || m.t < best.t)) { best = m; who = x; } }
	double pass = 1e9; V3 by; const char* part = "body"; if (!mine && !P.dead) { const Struck x = P.hitTest(o, d, far1); if (x.k == Struck::HIT) { if (!who || x.t < best.t) { best = Mark(); best.yes = true; best.t = x.t; best.dmg = x.dmg; best.head = x.head; part = x.part; who = &P; } } else if (x.k == Struck::MISS) { pass = x.miss; if (pass < 1.7) by = o.with(d, x.t); } }
	std::vector<Person*> near1; for (Person* h : crowd) if (h != who && h != &from && !h->down) { const Pass q = raySeg(o, d, {h->pos.x, 0.4, h->pos.z}, {h->pos.x, 1.7, h->pos.z}); if (q.d < 2.2 && q.t < (who ? best.t : far1) + 0.6) { near1.push_back(h); Close c; c.p = o.with(d, q.t); c.from = from.pos; soldier(h)->suppress(q.d, &from, &c); } }
	const double punch = from.punch(), end = who ? best.t : far1; const bool heavy = punch > 1; if (heavy && who && !best.head) best.dmg *= punch; if (doors) for (const auto& s : doors->shot(o, d, end)) { doors->strike(s, d, cam.p); if (!mine && !P.dead && from.team != P.team) { const double l = o.with(d, s.t).dist(cam.p); if (l < 1.8) P.closeStrike(l); } if (who && !best.head) best.dmg *= heavy ? 0.9 : 0.72; } // two sheets of steel take some of it
	if (L.yes && L.t <= end + 0.01) { host.strike(L, d); Hit h = L; h.loose = true; fx.impact(h, d); if (heavy) fx.crush(h, d); } host.panes(o, d, end);
	if (!who) if (W.yes || (L.yes && L.t <= end + 0.01)) { const V3 s = W.yes ? W.p : L.p; for (Person* h : crowd) if (h != &from && !h->down && std::find(near1.begin(), near1.end(), h) == near1.end()) { const double l = std::hypot(s.x - h->pos.x, s.y - 1.25, s.z - h->pos.z); if (l < 1.7) { Close c; c.p = s; c.from = from.pos; c.wall = true; soldier(h)->suppress(l, &from, &c); } } } // splinters and dust in the face
	if (who == &P) { DamageO q; q.by = &from; q.head = best.head; q.part = part; P.damage(best.dmg, o, q); return; } if (pass < 1.7) { const V3 a = by.with(d, -1.6), b = by.with(d, 3.5); P.nearMiss(pass, &a, &b); }
	if (who) { soldier(who)->hit(best, o, d, &from); return; } if (W.yes) { const double l = W.p.dist(cam.p); host.struck(W, d); fx.impact(W, d, &cam.p); if (heavy) fx.crush(W, d); if (l < 1.8) pipe.smudge = std::min(1.0, pipe.smudge + 0.09); if (!mine && !P.dead && from.team != P.team) P.closeStrike(l); }
}
/** Nine lead balls the size of a pea, a little over four hundred metres a second. They leave together and drift apart by themselves: one ragged hole across a room, a spread hand at ten metres, some past the shoulders at twenty-five.
 * Every one is a bullet by itself: it can stop in the plate, go in beside it, take a hand or miss. What they do to one body adds up and lands in the same moment. */
void Rules::volley(const V3& o, const V3& d, Person& from) {
	Player& P = *me; const bool mine = &from == &P, foe = !mine && !P.dead && from.team != P.team; if (mine) noise(P.pos, 55, "shot", &P); struct Load { Person* who; std::vector<Pellet> in; }; std::vector<Load> loads; std::map<Person*, std::pair<double, Close>> close; std::vector<Hit> walls, bits; std::set<int> leaves, things;
	double pass = 1e9, own = 0, slap = 9; V3 pa, pb; int mineIn = 0, plates = 0; bool head = false; const char* part = "body"; const V3 s = normV(std::abs(d.y) < 0.95 ? V3(-d.z, 0, d.x) : V3(1, 0, 0)), u = s.cross(d);
	for (int i = 0; i < pump::PELLETS; i++) {
		const double r = pump::SPREAD * std::sqrt(-2 * std::log(1 - rnd() * 0.9995)), an = rand(6.2832); V3 v = d; v.addK(s, r * std::cos(an)).addK(u, r * std::sin(an)).norm();
		Hit W = host.ray(o, v, 70); double far1 = W.yes ? W.t : 70; const Hit L = host.things(o, v, far1); if (L.yes && !L.thin) { far1 = L.t; W.yes = false; } Mark best; Person* who = nullptr;
		for (Person* x : crowd) { if (x == &from) continue; const Mark m = soldier(x)->pellet(o, v, far1); if (m.yes && (!who || m.t < best.t)) { best = m; who = x; } }
		if (!mine && !P.dead) { const Struck x = P.hitTest(o, v, far1); if (x.k == Struck::HIT) { if (!who || x.t < best.t) { best = Mark(); best.yes = true; best.t = x.t; best.head = x.head; best.hard = !std::strcmp(x.part, "plate"); best.dmg = x.head ? 999 : x.dmg * (best.hard ? 0.17 : 0.48); if (x.head || !mineIn) part = x.part; who = &P; } } else if (x.k == Struck::MISS && x.miss < pass) { pass = x.miss; const V3 by = o.with(v, x.t); pa = by.with(v, -1.6); pb = by.with(v, 3.5); } }
		const double end = who ? best.t : far1; for (Person* h : crowd) if (h != who && h != &from && !h->down) { const Pass q = raySeg(o, v, {h->pos.x, 0.4, h->pos.z}, {h->pos.x, 1.7, h->pos.z}); if (q.d < 2.4 && q.t < end + 0.6) { auto& c = close[h]; if (!c.second.from.len2() || q.d < c.first) { c.first = q.d; c.second.p = o.with(v, q.t); c.second.from = from.pos; c.second.wall = false; } } }
		double left = std::exp(-0.0165 * end); if (doors) for (const auto& q : doors->shot(o, v, end)) { doors->pepper(q, v, cam.p, 0.49, !leaves.insert(q.L->id).second); left *= 0.52; if (foe) slap = std::min(slap, o.with(v, q.t).dist(cam.p)); } // two sheets of steel take half of what a pellet has
		if (L.yes && L.t <= end + 0.01) { host.strike(L, v, 0.49); Hit h = L; h.loose = true; if (things.insert(L.thing).second) fx.impact(h, v); else bits.push_back(h); } host.panes(o, v, end);
		if (who == &P) { own += best.dmg * left; mineIn++; plates += best.hard; head = head || best.head; continue; }
		if (who) { best.dmg *= best.head ? 1 : left; Load* l = nullptr; for (Load& x : loads) if (x.who == who) l = &x; if (!l) { loads.push_back({who, {}}); l = &loads.back(); } l->in.push_back({best, o.with(v, best.t), v}); continue; }
		if (W.yes) { host.struck(W, v); walls.push_back(W); if (foe) slap = std::min(slap, W.p.dist(cam.p)); for (Person* h : crowd) if (h != &from && !h->down) { const double l = std::hypot(W.p.x - h->pos.x, W.p.y - 1.25, W.p.z - h->pos.z); if (l < 1.7 && !close.count(h)) { Close c; c.p = W.p; c.from = from.pos; c.wall = true; close[h] = {l, c}; } } }
	}
	if (!walls.empty()) fx.pepper(walls, d, &cam.p); if (!bits.empty()) fx.pepper(bits, d); for (const Load& l : loads) close.erase(l.who); for (auto& c : close) soldier(c.first)->suppress(c.second.first, &from, &c.second.second);
	if (mineIn) { DamageO q; q.by = &from; q.head = head; q.part = head ? "body" : plates * 2 > mineIn ? "plate" : part; q.push = 1 + 0.085 * mineIn; P.damage(own, o, q); } else if (pass < 1.9) { P.nearMiss(pass, &pa, &pb); if (pass < 0.9) audio.whiz(pa, pb, 0.5); }
	if (slap < 1.8) { pipe.smudge = std::min(1.0, pipe.smudge + 0.12); P.closeStrike(slap * 0.8); } for (const Load& l : loads) soldier(l.who)->hit(l.in, &from);
}
void Rules::shout() { if (!me->dead && shoutT <= time && match) callout(); }
/** The voice key: call out what you are looking at, or bring the others up. */
void Rules::callout() {
	Player& P = *me; Match& M = *match; if (M.phase != Match::LIVE || M.busy) return; Person* e = nullptr; double bd = 0.14; for (Person* x : M.up[1]) { const V3 a = normV(V3(x->pos).setY(1.2) - P.eye); const double an = std::acos(clamp(a.dot(P.aimDir), -1, 1)); if (an < bd && world.clear(P.eye, x->eye)) { bd = an; e = x; } } shoutT = time + 1.5; noise(P.pos, 13, "step", &P); SayO h; h.rank = 3;
	if (e) { M.report(P, *e); say(&P, "contact", h); return; } say(&P, "push", h); for (Person* x : M.mates(P)) if (Soldier* m = soldier(x); m && !m->target && m->pos.dist(P.pos) < 22 && !m->working()) { const V3 a = P.eye.with(P.aimDir, 5).setY(0); m->chase.reset(); m->goal.reset(); Job J; J.p = world.walkable(a.x, a.z) ? a : P.pos; J.hold = 7; J.run = true; J.near1 = 1.4; m->job = std::make_shared<Job>(J); m->arrived = false; }
}
void Rules::glance(double dt, bool key) { Hud& H = hud; if (key && !H.was) H.t = 4.5; H.was = key; H.held = key ? H.held + dt : 0; H.t = std::max(0.0, H.t - dt); H.on = H.always || key || H.t > 0; H.board = H.held > 0.3; }
void Rules::step(double dt, Input in) {
	time += dt; ring(); hud.captions.erase(std::remove_if(hud.captions.begin(), hud.captions.end(), [this](const Hud::Caption& c) { return c.until <= time; }), hud.captions.end()); Player& P = *me; Match* M = match.get(); if (M && M->phase == Match::PREP) { in.moveX = in.moveY = 0; in.fire = false; } if (in.shout && wounds && P.beside()) in.shout = in.use = false; if (in.shout) shout(); hud.hint.clear(); P.update(dt, in); for (size_t i = 0; i < crowd.size(); i++) soldier(crowd[i])->update(dt);
	if (M) { M->update(dt, in); glance(dt, in.board); if (cutting && (cutting->t -= dt) < 0) { if (cutting->swap) { cutting = Cut{0.16, false}; M->start(); } else cutting.reset(); } hud.black = cutting ? 1 : 0; }
	if (doors) doors->update(dt); ChestCam* eye1 = P.dead ? (M && M->watch ? &M->lens : &P.shell->cam) : nullptr; if (eye1) pipe.cover = {eye1->edge[0], eye1->edge[1], eye1->cover}; else pipe.cover.z = 0; if (talk) talk->update(dt); pipe.glitch = damp(pipe.glitch, 0, 5, dt); pipe.flash = damp(pipe.flash, 0, 26, dt); pipe.dazed = damp(pipe.dazed, 0, 4.6, dt);
}
} // namespace hw
