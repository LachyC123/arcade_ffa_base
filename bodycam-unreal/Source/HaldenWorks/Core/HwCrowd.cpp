#include "HwLife.h"
namespace hw {
/** How quickly they notice, react and settle their sights, and how much they think (`tac`). */
extern const Level LEVELS[3] = {{0.62, 1.7, 1.75, 0.75, 0.35}, {1, 1.08, 1.12, 0.95, 0.8}, {1.5, 0.7, 0.72, 1.15, 1}};
static double toward(const V3& from, const V3& to) { return std::atan2(to.x - from.x, to.z - from.z); }
static V3 ahead(const V3& p, double yaw) { return {p.x + std::sin(yaw) * 6, 0, p.z + std::cos(yaw) * 6}; }

Soldier::Soldier(Game& game, Match& match, const std::string& model, const V3& at, double yaw0, bool helmet, bool goggles, const std::string& t, const std::string& who, int level, int n) : Body(game, model, at, yaw0, helmet, goggles), m(match), lv(LEVELS[level]) {
	team = t; name = who; id = n; state = Mood::GUARD; senseT = rand(0.12); skill = rand(0.78, 1.12) / lv.aim; nerve = rand(0.25, 1); fear = 0; armour = 0.72; turnK = lv.turn; scanAt = rand(100); blockT = rand(0.2); backT = rand(2, 6); wallT = rand(1, 4); fingerPose();
}
/** What they are like decides how brave they are, how well they shoot and how they go about it. */
void Soldier::settleIn(std::unique_ptr<Mind> in) { mind = std::move(in); man = mind->man; nerve = clamp(0.22 + mind->push * 0.62 + rand(-0.08, 0.16), 0.2, 1); skill *= 1 + mind->hand; }

bool Soldier::torchOn() const { return life && life->lamp; }
/** Everyone who is not on this side and still up. */
void Soldier::sense(double dt) {
	lost += dt; alertT = std::max(0.0, alertT - dt); if ((senseT -= dt) > 0) return; const double step1 = rand(0.09, 0.13); const World& w = world; senseT = step1; Person* best = nullptr; double bs = 1e9, bd = 0;
	for (Person* e : m.foes(m.side(*this))) {
		const V3 a = e->eye - eye; const double d = a.len(), off1 = std::abs(angDiff(std::atan2(a.x, a.z), lookYaw)); bool vis = d < 48 && (off1 < 1.25 || d < 1.5); double& k = aw[e]; if (vis) vis = w.clear(eye, e->eye) || w.clear(eye, {e->eye.x, e->eye.y - 0.35, e->eye.z});
		// Peripheral vision is slow, distance is slow, stillness and darkness hide people.
		if (vis) k += step1 * lv.see * (alertT > 0 ? 2.1 : 1) * lerp(1, 0.28, clamp(off1 / 1.25, 0, 1)) * (e->speed > 1.5 ? 1.35 : e->speed < 0.2 ? 0.8 : 1) * lerp(1, 0.75, e->crouching()) * (e->torchOn() ? 1.7 : 1) / (0.11 + d * 0.028); else k -= step1 * 0.4;
		k = clamp(k, 0, 1); if (!vis || k < 1) continue; m.report(*this, *e); const double s = d + off1 * 4 - (e == target ? 5 : 0) - (e == hurtBy ? 6 : 0); if (s < bs) { bs = s; best = e; bd = d; }
	}
	if (best && breakT > 0 && bd > 6 && best != hurtBy) best = nullptr; // slipping away on purpose
	if (best) { if (best != target || lost > 1.5) engage(*best); seen = true; lost = 0; dist = bd; seenT += step1; last = best->pos; alertT = 9; } else { seen = false; if (lost > 0.6) seenT = 0; }
}
void Soldier::engage(Person& e) {
	const bool fresh = !target; if (&e != target) { if (nest && world.clear({nest->p.x, 1, nest->p.z}, e.eye)) nest.reset(); sup = 0; } hold.reset(); target = &e; state = Mood::ENGAGE; react = rand(0.2, 0.5); react = (react + (alertT > 0 ? 0 : rand(0.12, 0.4))) * lv.react; think = rand(0.3, 1.1); fought = g.time;
	{ const double d = e.pos.dist(pos); // they have not seen me: some shoot at once, some let them come
		if (d > 5 && g.time - (shotAt != 0 ? shotAt : -9) > 4 && std::abs(angDiff(toward(e.pos, pos), e.facing())) > 0.8 && chance(mind->care * 0.5 + mind->sly * 0.25 - mind->trig * 0.3)) { react += rand(0.4, 1.5); m.count("ambush"); } }
	if (!working()) job.reset(); chase.reset(); behind = false; fingerPose(); if (fresh) m.contact(*this, e); if (haul) react = std::max(react, 0.35);
}

// -------------------------------------------------------------- every frame
void Soldier::brain(double dt) {
	// Being shot at makes everybody a little shorter, for a while.
	stateT += dt; fear = clamp(fear - dt * 0.03, 0, 1); if (!goal) creep = false; squat = std::max(0.0, squat - dt); low = damp(low, creep || squat > 0 ? 0.95 : speed < 2 ? fl.heat * 0.42 * (1.15 - nerve * 0.5) : 0, squat > 0 ? 10 : creep ? 7 : 3, dt); hurtSlow = std::max(0.0, hurtSlow - dt * 0.5); shotT -= dt; react -= dt; pauseT = std::max(0.0, pauseT - dt); supT -= dt; breakT -= dt; wantLean = 0;
	waiting = m.phase == Match::PREP; if (waiting) { if (!scanFrom) scanFrom = yaw; getReady(dt); if (life) life->ready(dt); steer(dt, 0); homeYaw = *scanFrom; orient(dt, nullptr, false, false); return; } nod = 0;
	sense(dt); if (target && (target->dead || m.phase == Match::POST)) { Person* gone = target; target = nullptr; if (life && gone->dead) life->dropped(*gone); state = Mood::GUARD; goal.reset(); nest.reset(); pauseT = rand(0.4, 1.0); stateT = 0; }
	Will W1; std::optional<Will> R; if (haul) R = rescue(*this, dt); else if (shut) R = smother(*this, dt); std::optional<Will> C; if (!R && scram) C = dive(dt); if (R) W1 = *R; else if (C) W1 = *C; else if (target) W1 = fight(dt); else if (m.phase == Match::LIVE) W1 = duty(dt); else W1.aim = alertT > 0;
	if (life) life->step(dt, W1); double want = W1.want; bool aim = W1.aim; if (hurtSlow > 0) want *= 1 - hurtSlow * 0.6; if (pauseT > 0) want = 0;
	steer(dt, want); if (!W1.looks && speed < 0.35) { W1.look = sweep(); W1.looks = true; } if (life) { life->sights(dt, W1); aim = aim && W1.aim; }
	nurse(dt, !target && alertT <= 0); aim = manners(dt, aim); orient(dt, W1.looks ? &W1.look : nullptr, aim, !!target);
}
/** What people do around each other: the muzzle goes down when a friend walks through it, eyes go to whoever has just been hit, and back to the one behind. */
bool Soldier::manners(double dt, bool aim) {
	if ((blockT -= dt) < 0) { blockT = 0.09; const double near1 = target ? 2.4 : 5; for (Person* f : m.mates(*this)) { const double d = flat(f->pos, pos); if (d > 0.3 && d < near1 && !(seen && dist < d) && std::abs(angDiff(toward(pos, f->pos), aimYaw)) < 0.10 + 0.34 / d) { block = 0.4; break; } } }
	if ((block -= dt) > 0) aim = false;
	if (shock.who && (shock.t -= dt) > 0) { if (!seen) { glance.yaw = clamp(angDiff(toward(pos, shock.who->mid), aimYaw), -1.25, 1.25); glance.pitch = clamp(1.1 / std::max(1.0, pos.dist(shock.who->pos)), 0.1, 0.6); glance.t = 0.1; } } else shock.who = nullptr;
	if (!target && speed > 0.5 && (backT -= dt) < 0) { // still behind me?
		backT = rand(4, 9); Person* best = nullptr; double bd = 9; for (Person* f : m.mates(*this)) { const double d = f->pos.dist(pos), y = std::abs(angDiff(toward(pos, f->pos), aimYaw)); if (d < bd && y > 0.7) { bd = d; best = f; } } if (best) { glance.yaw = clamp(angDiff(toward(pos, best->pos), aimYaw), -1.25, 1.25); glance.pitch = 0; glance.t = rand(0.45, 0.8); }
	}
	return aim;
}
/** The closer it was, the harder it lands. */
void Soldier::lost1(Person& x) {
	const double d = x.pos.dist(pos), k = clamp(1.25 - d / 8, 0.15, 1); startle(0.3 + 0.55 * k); fear = clamp(fear + 0.32 * k * (1.25 - nerve * 0.6), 0, 1); Body* body = x.flesh(); if (body) { shock.who = body; shock.t = rand(0.5, 1.1) * (0.5 + k * 0.7); } else shock.who = nullptr; react = std::max(react, rand(0.1, 0.4) * k); if (body) { pal = body; friendT = rand(0.7, 1.9); tries = 0; }
	if (d < 3.4 && !goal && !nest) { V3 a = (pos - x.pos).setY(0); if (a.len2() < 0.01) { const double u = rand(-1, 1); a.set(u, 0, rand(-1, 1)); } a.norm().mul(rand(0.7, 1.3)).add(pos); if (world.walkable(a.x, a.z)) { go(a); creep = true; } } // a step away from it, low
}
/** A hand on the shoulder from behind: ready when you are. */
void Soldier::patted(Person& by) { g.later(rand(0.35, 0.7), [this] { if (!dead) g.say(this, "ready"); }); sp.p.kick(0.9); sp.r.kick(rand(-0.8, 0.8)); eyeOn = &by; eyeT = 0.55; nodT = 0.8; fid.n = -1; fuss = 1.6; }
/** The wall within reach on the free side, if there is one. */
std::optional<Soldier::Wall> Soldier::wall() { const V3 o(pos.x, 1.22 - low * 0.42, pos.z); for (double t : {1.2, 0.75, 1.65}) { const Hit H = g.host.ray(o, {std::sin(yaw + t), 0, std::cos(yaw + t)}, 0.68); if (H.yes && std::abs(H.n.y) < 0.3 && H.t > 0.24) return Wall{H.p, normV(V3(H.n.x, 0, H.n.z))}; } return {}; }
/** Eyes that could be on us, as far as anybody on this side knows. The first pair belongs to the one we are fighting. */
Eyes Soldier::eyes() { Eyes L{seen && target ? target->eye : V3(last.x, 1.5, last.z)}; for (auto& i : m.intel[m.side(*this)]) if (i.e != target && !i.e->dead && g.time - i.t < 5 && L.size() < 4) L.push_back({i.p.x, 1.5, i.p.z}); return L; }
/** Get behind something, and fight from there. */
bool Soldier::dig(double r) {
	auto n = coverSpot(world, pos, eyes(), r, m.mates(*this), oldNest ? &*oldNest : nullptr); if (!n) return false; go(n->p); if (!goal) return false;
	const double d = n->p.dist(pos); running = d > 2.6; creep = !running && chance(0.75); nest = std::make_shared<Nest>(); static_cast<Cover&>(*nest) = *n; nest->max = 1 + (int)(rnd() * (1.6 + mind->care * 3)); dropT = 0; m.count("cover"); if (d > 3) { call("move"); if (life) m.co->moving(*this); } return true;
}
/** Hide, come up or lean out for a second or two, shoot, hide again. Never from the same place for long. */
Will Soldier::peek(double dt, std::shared_ptr<Nest> N) {
	Person* T = target; N->t += dt; double want = 0; bool aim = true;
	if (N->ph == Nest::GO) { want = running ? 2.9 : creep ? 1.2 : 1.6; if (running) aim = seen && std::fmod(stateT, 1.4) < 0.8; if (!goal || follow()) { goal.reset(); running = false; N->ph = Nest::HIDE; N->t = 0; N->wait = rand(0.35, 1.2) * (1 + fear); } else if (N->t > 6) nest.reset(); }
	else if (N->ph == Nest::HIDE) {
		low = damp(low, 1, 7, dt); if (goal) { want = 1.5; if (follow()) goal.reset(); } if (rl > 0) N->t = std::min(N->t, N->wait - rand(0.05, 0.3)); else if (left() < 4) reload();
		if (seen && !goal && (N->bad += dt) > 0.5) { leave(); return Will(0, T->pos, true); } // they came round
		if (!seen && !goal && N->wait - N->t > 0.42) { aim = false; if (N->wait - N->t > 0.9 && !gest && !N->touched) { N->touched = true; if (chance(0.75)) if (auto W1 = wall()) { Gest o; o.p = W1->p; o.n = W1->n; touch(Ge::WALL, N->wait - N->t - 0.75, o); } } }
		if (N->t > N->wait) { N->touched = false; if (N->n >= N->max) leave(); else { N->ph = Nest::OUT; N->t = 0; N->n++; N->wait = rand(0.9, 2.1) * (1.15 - fear * 0.5) * lerp(0.75, 1.3, mind->trig); N->down = chance(0.45); react = std::max(react, rand(0.05, 0.22) * lv.react); if (N->out) go(N->q); m.count("peek"); } }
	} else {
		if (N->out) { wantLean = N->side; if (N->down) low = damp(low, 1, 9, dt); if (goal) { want = 1.4; if (follow()) goal.reset(); } } else low = damp(low, 0, 9, dt);
		if (N->t > N->wait || (ducked && N->t > 0.12)) { N->ph = Nest::HIDE; N->t = 0; N->wait = rand(0.6, 1.7) * (1 + fear * 0.8) * (ducked ? 1.3 : 1); if (N->out) go(N->p); }
	}
	ducked = false; return Will(want, seen ? T->pos : last, aim);
}
/** Shot at from somewhere: into the nearest shadow first, low and fast, a breath there, and only then a look. */
bool Soldier::bolt(Person& from1) {
	const double r = rand(4, 7.5); auto n = coverSpot(world, pos, {from1.eye}, r, m.mates(*this), oldNest ? &*oldNest : nullptr); if (!n) return false; go(n->p); if (!goal) return false;
	hold.reset(); chase.reset(); nest.reset(); creep = false; running = n->p.dist(pos) > 1.8; spurt = 1.5; scram = std::make_shared<Scram>(); scram->look = from1.pos; scram->wait = rand(0.5, 2.4) * (1.35 - nerve * 0.6); scram->run = running; m.count("bolt"); return true;
}
std::optional<Will> Soldier::dive(double dt) {
	auto S = scram; S->t += dt; if (target) { scram.reset(); return {}; }
	if (goal) { if (follow() || S->t > 4.5) { goal.reset(); running = false; S->at = S->t; } else return Will(S->run ? 2.9 : 1.7, false); }
	low = damp(low, 1, 9, dt); kneel = damp(kneel, 0, 5, dt); if (S->t - S->at < S->wait) return Will(0, S->look, S->t - S->at > S->wait * 0.4); scram.reset(); chase = Chase{S->look, g.time}; chaseT = 0; return Will(0, S->look, true);
}
void Soldier::leave() { if (nest) oldNest = nest->p; else oldNest.reset(); nest.reset(); goal.reset(); think = 0; }
/** Rounds through the place they were last seen, so that nobody looks out of it. */
void Soldier::pin() {
	if (sup <= 0 || supT > 0 || lost > 4.5 || left() <= 2 || rl > 0 || raise < 0.86) return; const double y = toward(pos, last), d = last.dist(pos); if (std::abs(angDiff(y, aimYaw)) > 0.10 || d < 3) return;
	const V3 at(last.x, rand(0.9, 1.5), last.z), a(eye.x, eye.y - 0.1, eye.z); const double l = std::min(2.4, d * 0.5); if (!world.clear(a, lerpV(a, at, l / d)) || !lane(at)) { sup = 0; return; } sup--; supT = rand(0.28, 0.85); m.count("pin"); shoot(&at);
}
/** Close: as fast as it will go. Across the hall: one, look, another. */
void Soldier::rhythm(const V3* at) {
	const double d = dist != 0 ? dist : 10, f = fear, k = mind->trig; if (arm == SHOTGUN) { shotT = (d < 8 ? rand(0.50, 0.85) : d < 14 ? rand(0.75, 1.5) : d < 20 ? rand(1.5, 3.0) : rand(3.2, 6.0)) * lerp(1.25, 0.85, k); burst = 0; return; } if (arm) { shotT = (d < 7 ? rand(1.3, 1.7) : rand(1.6, 3.0) * lerp(1.25, 0.85, k)); burst = 0; return; } if (at) { shotT = rand(0.3, 0.7); burst = 0; return; } if (burst <= 0) burst = std::max(1, (int)nearest((d < 6 ? rand(3, 7) : d < 14 ? rand(2, 4.4 + f * 2) : rand(1, 2.5 + f * 2)) * lerp(0.55, 1.45, k))); burst--;
	shotT = burst > 0 ? (d < 6 ? rand(0.14, 0.24) : d < 14 ? rand(0.19, 0.36) : rand(0.32, 0.6)) : (d < 6 ? rand(0.3, 0.7) : rand(0.6, 1.6)) * lerp(1.45, 0.65, k);
}
/** A word to the others. Ours is on the radio, theirs is shouted across the building. */
void Soldier::call(const char* what) {
	const double now = g.time; const int s = m.side(*this); if (now < callT || now < m.callT[s] || m.phase != Match::LIVE) return; callT = now + rand(7, 12); m.callT[s] = now + rand(2.6, 4.5);
	if (now < m.talk[s]) return; m.talk[s] = now + 2.2; g.say(this, what);
}
void Soldier::reload() { if (rl > 0) return; Body::reload(); if (target || alertT > 4) call(life && arm == RIFLE ? "rload" : "load"); if (life && (target || alertT > 4) && rl > 0) m.co->loading(*this, arm == SHOTGUN ? rl * toLoad() : rl); }

/** Someone is, or was just, in front of us. */
Will Soldier::fight(double dt) {
	Person* T = target; auto N = nest; const double tac = lv.tac;
	if (seen) {
		const double off1 = std::abs(angDiff(toward(pos, T->pos), aimYaw)); sup = chance(tac * lerp(0.45, 1.3, mind->trig)) ? (int)rand(1, 3 + mind->trig * 5) : 0; supT = rand(0.35, 0.9);
		if (react <= 0 && shotT <= 0 && raise > 0.86 && !(rl > 0) && off1 < 0.10 + 0.5 / std::max(1.0, dist)) { if (lane(T->aimAt())) shoot(); else if (!goal && !N) { strafe(); shotT = 0.2; } }
	} else if (lost > (N ? 7.5 : lerp(4.2, 1.8, nerve))) return lose(); else if (!N || N->ph == Nest::OUT) pin();
	if (N) return peek(dt, N);
	if (rl > 0) { if (!goal && !tried) { tried = true; if (dig(6)) return peek(dt, nest); } low = damp(low, goal ? 0 : 1, 6, dt); } else tried = false;
	if ((think -= dt) < 0) {
		think = rand(0.8, 1.9); running = false; const Mind& M1 = *mind; const double r = rnd(); const bool scared = health < 55 || fear > 0.5, far1 = dist > 5;
		if (far1 && chance(scared ? 0.10 + M1.care * 0.35 : M1.sly * 0.10) && away()) return Will(2.9, false);
		if (r < (scared ? 0.9 : far1 ? 0.12 + tac * (0.18 + M1.care * 0.62) : 0.1) && dig(scared ? 9 : 6.5)) return peek(dt, nest);
		if (far1 && chance((0.12 + M1.sly * 0.5) * tac) && !m.others(*this, *T).empty() && m.flank(*this, *T, last)) { breakT = 1.6; target = nullptr; state = Mood::GUARD; return Will(2.6, false); }
		const double q = rnd(); if (q < 0.45 - M1.push * 0.1) { strafe(); creep = fear > 0.3 && chance(0.6); } else if (q < 0.45 + M1.push * 0.42 && dist > (M1.push > 0.7 ? 4 : 8)) { press(*T); running = M1.push > 0.75 && chance(0.35); } else if (far1) dropT = rand(1.2, 2.6);
	}
	dropT = std::max(0.0, dropT - dt); if (dropT > 0 && !goal) low = damp(low, 0.9, 7, dt);
	double want = 0; bool aim = true; if (goal) { want = running ? 2.9 : creep ? 1.05 : 1.25; if (running) aim = seen && std::fmod(stateT, 1.4) < 0.8; if (follow()) { goal.reset(); running = false; } }
	return Will(want, seen ? T->pos : last, aim);
}
/** Not today: out of sight, well back, and they turn up again from somewhere else. */
bool Soldier::away() {
	Person* T = target; const Eyes E = eyes(); const double d0 = pos.dist(T->pos); std::optional<V3> best; double bs = 1e9; for (int i = 0; i < 14; i++) { const auto p = around(world, pos, 6, 15, 3); if (!p || p->dist(T->pos) < d0 + 2) continue; bool open1 = false; for (const V3& e : E) if (world.clear({p->x, 1.4, p->z}, e)) { open1 = true; break; } if (open1) continue; const double s = p->dist(pos) + rand(0, 5); if (s < bs) { bs = s; best = p; } }
	if (!best) return false; breakT = rand(1.8, 3.2); target = nullptr; state = Mood::GUARD; nest.reset(); chase.reset(); hold.reset(); running = true; Job J; J.p = *best; J.see(T->pos); J.hold = rand(1.5, 6); J.near1 = 0.8; J.run = J.flee = J.crouch = true; job = std::make_shared<Job>(J); arrived = false; mind->been.push_back(pos); go(*best); m.count("away"); return !!goal;
}
/** They are gone from sight. Go round, wait for them to come back out, or go and look. */
Will Soldier::lose() {
	Person* T = target; const V3 p = last; const double tac = lv.tac; const bool busy1 = !m.others(*this, *T).empty(); const double r = rnd(); target = nullptr; state = Mood::GUARD; goal.reset(); if (nest) oldNest = nest->p; nest.reset(); if (life) life->lostSight(p); if (left() < 5) reload();
	const Mind& M1 = *mind; if (r < tac * (busy1 ? 0.2 + M1.sly * 0.65 : 0.06 + M1.sly * 0.5) && m.flank(*this, *T, p)) return Will(0, p, true);
	if (r > 1 - tac * (0.14 + M1.care * 0.55)) { hold = Chase{p, rand(2, 5) * (0.6 + M1.care)}; call("hold"); m.count("hold"); } else { chase = Chase{p, g.time}; chaseT = 0; } return Will(0, p, true);
}
/** Coming up to a bend: the gun looks round it first, and the feet slow down until it has. */
std::optional<Soldier::Bend> Soldier::bend() {
	const auto& L = path; if (L.empty() || !goal) return {}; const size_t i = std::min(pi, L.size() - 1); const V3& n = L[i]; const double d = flat(n, pos); size_t k = i + 1; while (k + 1 < L.size() && flat(L[k], n) < 1.4) k++; if (k >= L.size() || d > 3.4) return {};
	const bool blind = !world.clear(eye, {L[k].x, 1.45, L[k].z}); return Bend{L[k], blind ? (d < 1.5 ? 0.5 : 0.72) : 1};
}

/** Nobody in sight: follow up what we know, otherwise carry on with the job. */
Will Soldier::duty(double dt) {
	Mind& M1 = *mind; if (left() <= 1 + M1.care * 4 && !(rl > 0) && lost > 0.9 + M1.push) reload(); const bool rush = m.dev.state == Device::SET && m.side(*this) != m.attack(); std::optional<Hot> hot; if (!rush) hot = m.hot(*this); auto J = job;
	if (hold) { // the gun stays on the place they have to come out of
		if ((hold->t -= dt) < 0 || rush) { if (rush) chase.reset(); else chase = Chase{hold->p, g.time}; chaseT = 0; hold.reset(); } else { low = damp(low, 0.85, 5, dt); if (lost < 4.5) { last = hold->p; pin(); } return Will(0, hold->p, true); }
	}
	if (rush && chase && chaseT > 2.5) { chase.reset(); goal.reset(); } // no time to hunt with the device ticking
	if (hot && !(J && (J->work != Work::NONE || J->flank)) && (!chase || hot->t > chase->t + 0.5)) {
		const double reach = (J && J->stay ? 7 : 11) + M1.push * 17; const auto say = hot->d < reach + 6 ? M1.answer(*hot) : Mind::S_NO; if (say == Mind::S_ROUND && !chase && m.flank(*this, *hot->e, hot->p)) return Will(2.6, false);
		if (say == Mind::S_WAIT && hot->d < 22 && !chase && lay != hot->first) { lay = hot->first; hold = Chase{hot->p, rand(2, 6) * (0.5 + M1.care)}; goal.reset(); return Will(0, hot->p, true); } if (hot->d < reach && (say == Mind::S_GO || hot->d < 5)) { chase = Chase{hot->p, hot->t}; chaseT = 0; goal.reset(); alertT = 8; }
	}
	if (chase) { // go and look, weapon up
		chaseT += dt; const bool near1 = flat(chase->p, pos) < 1.6; if (chaseT > 11 || (near1 && chaseT > 0.5 && !goal && (wait -= dt) < 0)) { chase.reset(); goal.reset(); return Will(0, true); }
		if (!goal && !near1) { V3 a = chase->p; a.x += rand(-0.8, 0.8); a.z += rand(-0.8, 0.8); go(world.walkable(a.x, a.z) ? a : chase->p); wait = rand(0.8, 2.2); if (!goal) { chase.reset(); return Will(0, true); } }
		if (goal && follow()) goal.reset(); const double d = flat(chase->p, pos); std::optional<Bend> B; if (d < 14) B = bend(); Will o(goal ? (d > 14 ? 2.6 : 1.45 * (B ? B->slow : 1)) : 0, true); if (B) { o.look = B->look; o.looks = true; } else if (d < 9) { o.look = chase->p; o.looks = true; } return o;
	}
	const bool atWork = J && J->work != Work::NONE;
	if (pal && !rush && !atWork && lost > 1.2 && tries < 3 && (friendT -= dt) < 0) { friendT = rand(1.4, 2.6); tries++; Body* f = pal; if (f->down && chance((f->rag && f->rag->linger > 0 ? 1 : 0.62) * lerp(0.7, 1.25, M1.pack) * lerp(0.75, 1.15, nerve)) && consider(*this, *f)) { auto R = rescue(*this, dt); return R ? *R : Will(0, true); } }
	if (pal && alertT <= 0 && lost > 4 && !rush && !atWork && !(J && J->check)) { Body* f = pal; pal = nullptr; if (f->pos.dist(pos) < 9 && f->down && chance(0.55)) { V3 a = (pos - f->mid).setY(0).norm().mul(0.62).add(f->mid).setY(0); if (world.walkable(a.x, a.z)) { Job K; K.p = a; K.at = f; K.near1 = 0.3; K.hold = rand(2.8, 4); K.slow = true; K.check = f; job = std::make_shared<Job>(K); goal.reset(); arrived = false; m.count("check"); return Will(0, false); } } }
	// Second thoughts, for no particular reason.
	if (ears > 0) { ears -= dt; low = damp(low, 0.55, 5, dt); return Will(0, alertT > 0 || M1.care > 0.65); }
	const auto why = J && goal && !rush ? M1.doubt(dt, *J) : Mind::D_NONE; if (why == Mind::D_LISTEN) { ears = rand(0.8, 2.4); m.count("listen"); glance.yaw = rand(-0.9, 0.9); glance.pitch = 0.05; glance.t = ears * 0.8; if (life) life->halt(ears); return Will(0, true); } if (why == Mind::D_BACK) { backT = 0; pauseT = rand(0.2, 0.8); } if (why == Mind::D_OTHER) { job.reset(); m.count("other"); return Will(0, alertT > 0); }
	if (J && J->tail && M1.tailing(dt, *J)) { job = std::make_shared<Job>(m.job(*this)); goal.reset(); arrived = false; return Will(speed > 1 ? 1.7 : 0, false); }
	if (!J) { job = std::make_shared<Job>(m.job(*this)); goal.reset(); gaze.reset(); holdT = 0; arrived = false; return Will(0, alertT > 0); }
	auto held = [&] { return J->hold >= 0 ? J->hold : rand(1, 4); }; auto with = [&](double w1, bool aim) { Will o(w1, aim); if (const V3* e = J->eyes()) { o.look = *e; o.looks = true; } return o; };
	if (!arrived) {
		if (!goal) { if (flat(J->p, pos) < (J->near1 != 0 ? J->near1 : 0.7)) { arrived = true; holdT = held(); return with(0, alertT > 0); } go(J->p, J->work != Work::NONE || J->flee || J->tail || rush ? nullptr : M1.cost); if (!goal) { job.reset(); return Will(0, false); } }
		if (follow()) { goal.reset(); arrived = true; holdT = held(); } if (J->flank) { const double left = flat(J->p, pos); creep = left < 5; std::optional<Bend> B; if (left < 7) B = bend(); Will o(left > 7 ? 2.8 : (creep ? 1.1 : 1.5) * (B ? B->slow : 1), left < 7); if (left <= 7) { o.look = B ? B->look : J->look; o.looks = true; } return o; }
		const bool careful = (alertT > 0 && !J->flee && M1.push < 0.85) || J->slow || J->sneak; std::optional<Bend> B; if (careful && goal) B = bend(); const bool stay = J->wait > m.t; const V3* corner = !J->run && !J->flee ? M1.scan(dt) : nullptr; if (J->sneak && !stay) creep = true; const double pace = J->sneak ? 1.1 : careful ? lerp(1.75, 1.25, M1.care) : J->run ? 2.9 : lerp(1.45, 2.1, M1.push);
		if (B) return Will(stay ? 0 : pace * B->slow, B->look, true); Will o(stay ? 0 : pace, careful || corner); if (corner) { o.look = *corner; o.looks = true; } return o;
	}
	if (J->check) { // down beside him, two fingers on the neck, and up again
		holdT -= dt; const bool up1 = holdT < 0.5; low = damp(low, up1 ? 0 : 1, up1 ? 3 : 14, dt); kneel = damp(kneel, up1 ? 0 : 0.4, 5, dt); if (!J->did && low > 0.6) { J->did = true; g.say(this, "wake"); Gest o; o.who = J->check; touch(Ge::CHECK, 1.5, o); nodT = 0; } if (J->did && !gest && !J->said) { J->said = true; if (J->check->wounded) { m.count("with him"); g.say(this, "pull"); holdT = rand(3, 6); const double more = rand(8, 18); J->check->rag->linger += more; J->check->rag->cap += more; } else { shakeT = 0.9; g.say(this, "gone"); } } if (shakeT > 0) { shakeT -= dt; glance.yaw = std::sin(shakeT / 0.9 * PI * 3) * 0.22; glance.pitch = 0.3; glance.t = 0.1; } if (holdT < 0 || (alertT > 0 && !J->safe)) { kneel = 0; job.reset(); } return with(0, false);
	}
	if (J->work != Work::NONE) { low = damp(low, 1, 7, dt); kneel = damp(kneel, 0.4, 5, dt); if (!m.working(*this, J->work, dt)) { job.reset(); kneel = 0; } return with(0, false); }
	kneel = 0; if ((holdT -= dt) < 0) { job.reset(); goal.reset(); } if (J->crouch && !goal) low = damp(low, 0.8, 4, dt);
	return keepWatch(dt, *J);
}
/** Holding a spot the way a tense person does: looks from one thing to the next, lowers the gun, shuffles, fidgets. */
Will Soldier::keepWatch(double dt, const Job& J) {
	const bool calm = alertT <= 0; if (!gaze) { gaze.emplace(); gaze->step = rand(1.5, 5); gaze->hand = rand(2, 9); } Gaze& G = *gaze;
	bool other = false; if ((G.t -= dt) < 0) { other = true; // most looks are only the head; a long one takes the shoulders and the gun with it
		const double r = rnd(); G.t = r < 0.55 ? rand(0.6, 1.6) : rand(1.6, 3.2); const double to = r < 0.55 ? rand(-0.45, 0.45) : r < 0.88 ? rand(-1.0, 1.0) : rand(-2.1, 2.1); G.to = std::abs(to) > 0.6 ? to * 0.8 : to * 0.25; glance.yaw = to - G.to; glance.pitch = rand(-0.08, 0.12); glance.t = G.t; G.low = calm && chance(0.45);
	}
	if (!calm) G.low = false;
	if (goal) { if (follow()) goal.reset(); } else if ((G.step -= dt) < 0) { G.step = J.crouch ? rand(5, 9) : rand(2.8, 6.5); const double an = rand(6.283), d = rand(0.5, 1.15); const V3 a(pos.x + std::cos(an) * d, 0, pos.z + std::sin(an) * d); if (world.walkable(a.x, a.z) && world.clear(eye, {a.x, 1.4, a.z})) go(a); }
	if (G.low && (wallT -= dt) < 0) { wallT = rand(5, 11); if (auto W1 = wall()) { Gest o; o.p = W1->p; o.n = W1->n; touch(Ge::WALL, rand(1.5, 4), o); } }
	if (G.low && (G.hand -= dt) < 0) { G.hand = rand(6, 14); if (life && chance(0.6) && life->idle()) {} else if (chance(0.55) || J.crouch) { const Ge w = chance(0.5) ? Ge::RADIO : Ge::CAM; touch(w, rand(0.7, 1.4)); } else { const int F[3] = {C_ROLL, C_SCAN, C_LEG}; fidget(F[(int)(rnd() * 3)]); } }
	double base; if (const V3* e = J.eyes()) base = toward(pos, *e); else { if (!G.base) G.base = homeYaw.value_or(yaw); base = *G.base; } if (other && life) G.to = life->sector(base, G.to);
	return Will(goal ? 0.85 : 0, ahead(pos, base + G.to), !G.low);
}
/** The last seconds before it starts: loosen up, check the kit, catch a friend's eye. */
void Soldier::getReady(double dt) {
	if (tapFor && m.left < tapAt) { Person* o = tapFor; tapFor = nullptr; if (!o->dead && o->pos.dist(pos) < 1.15) { fid.n = -1; fuss = 2; eyeOn = o; eyeT = 1; Gest G; G.who = o; if (touch(Ge::TAP, 0.62, G)) { m.count("tap"); g.later(m.left + 0.05, [this] { if (!dead) g.say(this, "go"); }); } } }
	if (!fuss) fuss = rand(0.1, 1.3); fuss = *fuss - dt; if (*fuss < 0 && !gest && fid.n < 0) {
		fuss = rand(0.5, 1.8); if (life && chance(0.35) && life->idle()) fuss = *fuss + 1.6; else { const double r = rnd(); if (r < 0.26) { const Ge w = chance(0.5) ? Ge::CAM : Ge::RADIO; touch(w, rand(0.7, 1.4)); } else if (r < 0.72) { std::vector<int> F; for (int n : {C_ROLL, C_ARMS, C_LEG, C_FRET, C_SCAN}) if (n != lastFid) F.push_back(n); fidget(pick(F)); } else { std::vector<Person*> L; for (Person* x : m.mates(*this)) if (x->pos.dist(pos) < 7) L.push_back(x); if (!L.empty()) { eyeOn = pick(L); eyeT = rand(0.9, 1.7); nodT = chance(0.6) ? 0.8 : 0; } } } if (fid.n >= 0) lastFid = fid.n;
	}
	if (nodT > 0) { nodT -= dt; const double u = 1 - nodT / 0.8; nod = std::sin(u * PI * 3) * 0.13 * std::sin(u * PI); } else nod = 0;
	glance.t = 1; glance.yaw = 0; if ((eyeT -= dt) > 0) glance.yaw = clamp(angDiff(toward(pos, eyeOn->pos), aimYaw), -1.2, 1.2);
}
/** Standing still: eyes and muzzle wander over the likely directions, never frozen. */
V3 Soldier::sweep() { return ahead(pos, homeYaw.value_or(yaw) + noise1(g.time * 0.35 + scanAt, seed) * 0.9); }
bool Soldier::lane(const V3& at) { const V3 o(eye.x, eye.y - 0.2, eye.z); V3 d = at - o; const double l = d.len(); d.div(l); for (Person* f : m.mates(*this)) { const Pass h = raySeg(o, d, {f->pos.x, 0.3, f->pos.z}, {f->pos.x, 1.75, f->pos.z}); if (h.t > 0.1 && h.t < l && h.d < 0.42 + h.t * 0.012) return false; } return true; }

// -------------------------------------------------------------- events
void Soldier::hear(const V3& p, const char* kind, double d, Person* src) {
	const std::string k = kind; const bool shot = k == "shot", ours = src && src->team == team;
	if (shot && !ours && !target) { startle((alertT > 0 ? 0.28 : 0.6) * clamp(1.25 - d / 34, 0.2, 1)); if (!peer.on && !down && d < 34 && chance(0.7)) { peer.on = true; peer.t = rand(0.14, 0.5); peer.dur = rand(0.35, 1.2); peer.p = p; } }
	if (life && shot && ours && !down && d < 3 && !target) startle(0.24 * (1.2 - d / 3)); if (down || !src || ours || src->team.empty() || k == "voice") return; const double err = shot ? 0.07 : 0.14; alertT = std::max(alertT, shot ? 7.0 : 4.0); const V3 b{rand(-1, 1) * d * err, 0, rand(-1, 1) * d * err}; m.heard(*this, *src, p + b, shot ? 0 : 2);
	if (!target && d < 12) homeYaw = toward(pos, p); if (k == "step" && d < 11 && !target && g.time > listenT) { listenT = g.time + rand(9, 20); if (chance(0.35)) for (Person* f : m.mates(*this)) if (f->pos.dist(pos) < 6) { g.say(this, "hear"); if (life) life->heard(p); break; } }
}
/** A bullet close by, or into the wall beside them. The body has ducked before the head knows; what comes next depends on who it is. */
void Soldier::suppress(double d, Person* from1, const Close* at) {
	if (down) return; if (from1 && from1->team == team) { if (d < 0.7) { flinch(0.30 - d * 0.25, at); if (life) life->friendly(*from1); } return; }
	if (life) life->shotAt(); const double n = nerve, k = flinch((at && at->wall ? 1.0 - d * 0.42 : 1.1 - d * 0.5) - n * 0.15, at), now = g.time; alertT = 9; if (d > 1.2) { fear = clamp(fear + 0.05, 0, 1); if (target || goal || scram) return; }
	if (now > swearT && chance(0.16)) { swearT = now + rand(6, 14); g.say(this, pick({"near", "near", "curse"})); }
	fear = clamp(fear + 0.2 * (1.2 - n * 0.6), 0, 1); fireErr = std::min(0.06, fireErr + 0.022); if (!(at && at->wall) || chance(0.35)) ducked = true; react = std::max(react, k * rand(0.05, 0.28) * (1.25 - n * 0.6)); if (haul && chance(0.30 * (1.3 - n))) letGo(*this);
	if (target) { if (!nest) { if (chance(0.4 + 0.4 * lv.tac)) { think = 0; fear = std::max(fear, 0.52); } else if (!goal) dropT = std::max(dropT, rand(0.5, 1.9)); } return; } // cover, or down on one knee and shoot back
	if (!from1 || scram || haul || shut) return; homeYaw = toward(pos, from1->pos); last = from1->pos; if (now - mindedAt < 1.1) return; mindedAt = now;
	if (speed > 2 && goal && chance(0.55 + 0.3 * n)) return; // already running: head down and keep going
	const double cool = n - fear * 0.5 + rand(-0.3, 0.3); const bool rush = m.dev.state == Device::SET && m.side(*this) != m.attack(); kneel = 0; if (cool < 0.42 && !rush && chance(0.35 + 0.6 * lv.tac) && bolt(*from1)) return;
	goal.reset(); chase = Chase{from1->pos, now}; chaseT = 0; if (cool < 0.55) { squat = rand(0.4, 1.5) * (1.3 - n * 0.5); pauseT = std::max(pauseT, squat * rand(0.5, 1)); } else pauseT = std::max(pauseT, rand(0.08, 0.35)); // flat against the floor for a moment, or straight at them
}
void Soldier::fallDown(const Blow& hit1, bool lost2) { letGo(*this); Body::fallDown(hit1, lost2); }
void Soldier::afterHit(const Mark&, const V3&, Person* from1) { letGo(*this); alertT = 10; think = 0; ducked = true; hold.reset(); if (life) life->hit(from1); if (from1 && from1->team != team) { hurtBy = from1; if (!target) { last = from1->pos; chase = Chase{from1->pos, g.time}; chaseT = 0; homeYaw = toward(pos, from1->pos); } } if (working()) job.reset(); }
} // namespace hw
