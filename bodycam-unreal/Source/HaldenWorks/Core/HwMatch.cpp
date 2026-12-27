#include "HwLife.h"
namespace hw {
static V3 at(double x, double y) { return {x, 0, -y}; }
static const char* const NAMES[2][5] = {{"Marek", "Orlov", "Danko", "Levin", "Levin"}, {"Sergei", "Petrov", "Sokol", "Varga", "Dragan"}};
/** Where each side starts: south first. */
struct Spawn { Zone rect; V3 mid; bool north; }; static const Spawn SPAWN[2] = {{{"south", -4.2, -6.2, 4.8, -2.2, 3}, at(0.4, -4.2), true}, {{"north", 14, 37.6, 22.5, 42.4, 3}, at(18, 40), false}};
const Site SITES[2] = {{'A', at(20.6, 21.2), "machine hall"}, {'B', at(3.6, 37.2), "washroom"}};
constexpr double LIVE_T[2] = {120, 110}, FUSE = 38, PLANT = 3.4, DEFUSE = 5.2, PREP_T = 4.2, POST_T = 4.8;
template <class T> static void shuffle(std::vector<T>& l) { for (int i = (int)l.size() - 1; i > 0; i--) { const int j = (int)(rnd() * (i + 1)); std::swap(l[(size_t)i], l[(size_t)j]); } }
/** One of them, or nobody when there is nobody. */
template <class T> static T* oneOf(const std::vector<T*>& l) { const double r = rnd(); return l.empty() ? nullptr : l[(size_t)(r * (double)l.size())]; }

Match::Match(Rules& game, const Setup& s) : g(game), w(game.world), o(s), lens(game.world) {
	for (int t1 = 0; t1 < 2; t1++) { std::vector<int> l; for (int k = 0; k < TRAITS; k++) l.push_back(k); shuffle(l); for (int k = 0; k < TRAITS; k++) sorts[t1][k] = l[(size_t)k]; for (int k = 0; k < PLANS; k++) fav[t1][k] = PLAN0[k]; }
	Player& P = *g.me; P.team = "blue"; P.name = "You"; stat(P); for (int i = 1; i < o.size; i++) stat(NAMES[0][i - 1], 0); for (int i = 0; i < o.size; i++) stat(NAMES[1][i], 1); if (o.alive) co = std::make_shared<Company>(*this);
}
void Match::begin() { start(); }
Stat& Match::stat(const std::string& n, int team) { for (Stat& s : stats) if (s.name == n) return s; Stat s; s.name = n; s.team = team; stats.push_back(s); return stats.back(); }
std::vector<Person*> Match::everyone() { std::vector<Person*> L{g.me}; for (auto& b : bots) L.push_back(b.get()); return L; }
V3 Match::home(int team) const { return SPAWN[south(team) ? 0 : 1].mid; }
void Match::refresh() { up[0].clear(); up[1].clear(); for (Person* x : everyone()) if (!x->dead) up[side(*x)].push_back(x); }

// ------------------------------------------------------------------ rounds
void Match::start() {
	round++; phase = PREP; t = 0; left = PREP_T; watch.reset(); winner = -1; g.clearTimers(); g.tidy(); for (int s = 0; s < 2; s++) { intel[s].clear(); talk[s] = 0; }
	std::vector<std::unique_ptr<Soldier>> old = std::move(bots); bots.clear(); std::vector<V3> taken; w.reachable(SPAWN[0].mid); forget();
	auto spot = [&](const Spawn& S) { for (int k = 0; k < 80; k++) { const V3 p = w.randomPoint(S.rect); bool ok = true; for (const V3& q : taken) if (!(q.dist(p) > (k < 50 ? 1.35 : 0.8))) { ok = false; break; } if (ok) { taken.push_back(p); return p; } } const V3 p = w.randomPoint(S.rect); taken.push_back(p); return p; };
	for (int s = 0; s < 2; s++) {
		const Spawn& S = SPAWN[south(s) ? 0 : 1]; const int n = s == 0 ? o.size - 1 : o.size; plan[s] = agree(s);
		if (s == 0) { V3 p = S.mid; if (!w.walkable(p.x, p.z)) p = w.randomPoint(S.rect); taken.push_back(p); g.me->reset(p, S.north ? 0 : PI); g.me->mags = 4; }
		for (int i = 0; i < n; i++) {
			const auto& K = g.kits[s][(size_t)i % g.kits[s].size()]; const V3 p = spot(S); const double yaw = (S.north ? PI : 0) + rand(-0.3, 0.3); auto b = std::make_unique<Soldier>(g, *this, K.model, p, yaw, K.helmet, K.goggles, s == 0 ? "blue" : "red", NAMES[s][i], o.level, i); Soldier& x = *b;
			if (!who.count(x.name)) who[x.name] = Nature::make(sorts[s][i % 5]); const auto f = fate.find(x.name); x.settleIn(std::make_unique<Mind>(x, who[x.name], *this, f == fate.end() ? nullptr : &f->second)); x.step = 0; bots.push_back(std::move(b));
		}
	}
	// The calmest of a side carries the rifle, most of the time, keeps further back with it and takes their time.
	if (o.rifles) for (int s = 0; s < 2; s++) { Soldier* best = nullptr; double bk = 1e9; for (auto& b : bots) if (side(*b) == s) { const double k = b->mind->push - b->mind->care * 0.4 + rand(0, 0.35); if (k < bk) { bk = k; best = b.get(); } } if (best && chance(0.88)) { best->issue(); Mind& M = *best->mind; M.push *= 0.45; M.care = std::min(1.0, M.care + 0.2); M.trig *= 0.7; best->skill = std::min(1.15, best->skill + 0.12); }
		/* and whoever would rather be the first through the door has the shotgun */ Soldier* bold = nullptr; double bp = -1e9; for (auto& b : bots) if (side(*b) == s && !b->arm) { const double k = b->mind->push - b->mind->care * 0.3 + rand(0, 0.30); if (k > bp) { bp = k; bold = b.get(); } } if (bold && chance(0.85)) { bold->issue(SHOTGUN); Mind& M = *bold->mind; M.push = std::min(1.0, M.push * 1.2 + 0.12); M.trig = std::min(1.0, M.trig + 0.1); } }
	if (co) { co->clear(); for (auto& b : bots) { b->life = std::make_shared<Life>(*b, *this); b->life->place(home(1 - side(*b))); } }
	// The last one lines up behind a friend, a hand's reach away, and goes with them.
	for (int s = 0; s < 2; s++) {
		std::vector<Person*> L; for (auto& b : bots) if (side(*b) == s) L.push_back(b.get()); Person* m1 = oneOf(L); Soldier* me = soldier(m1); const Spawn& S = SPAWN[south(s) ? 0 : 1]; Person* f = nullptr; if (s == 0 && (L.size() < 2 || chance(0.45))) f = g.me; else { std::vector<Person*> Q; for (Person* x : L) if (x != m1) Q.push_back(x); f = oneOf(Q); } if (!me || !f) continue;
		const double fy = co ? (f->player ? f->facing() : soldier(f)->yaw) : 0; const V3 back(-std::sin(fy), 0, -std::cos(fy)); // behind them, whichever way they face
		for (double k : {0.10, -0.12, 0.3, -0.3}) {
			const V3 a = co ? V3(f->pos.x + back.x * 0.8 - back.z * k, 0, f->pos.z + back.z * 0.8 + back.x * k) : V3(f->pos.x + k, 0, f->pos.z + (S.north ? 0.80 : -0.80)); if (!w.walkable(a.x, a.z)) continue; bool full = false; for (auto& x : bots) if (x.get() != me && x.get() != f && x->pos.dist(a) < 0.75) { full = true; break; } if (full || (!f->player && s == 0 && g.me->pos.dist(a) < 0.8)) continue;
			me->pos = a; me->home = a; me->yaw = me->aimYaw = me->lookYaw = me->seek = co ? fy : S.north ? PI : 0; me->tapFor = f; me->tapAt = rand(0.75, 1.3); if (chance(0.35 + me->mind->pack * 0.6)) me->mind->pal = f; break;
		}
	}
	fate.clear(); g.crowd.clear(); for (auto& b : bots) g.crowd.push_back(b.get()); guest.reset(); refresh(); for (auto& b : old) { b->retired = true; if (g.doors) g.doors->forget(b.get()); } gone = std::move(old);
	if (o.bomb) { // the device
		site = rnd() * (sites[0] + sites[1]) < sites[0] ? 0 : 1; const int att = attack(); std::vector<Person*> A, D; for (auto& b : bots) (side(*b) == att ? A : D).push_back(b.get()); dev = Device(); dev.by = att == 0 ? g.me : oneOf(A); shuffle(D); const int odd = chance(0.5) ? 1 : 0; const bool all = chance(0.16); const int one = all ? (int)(rnd() * 2) : 0; for (size_t i = 0; i < D.size(); i++) soldier(D[i])->site = all ? one : (int)(i + (size_t)odd) % 2;
	}
	const bool att = attack() == 0; g.hud.card = {"Round " + std::to_string(round), o.bomb ? (att ? "Attack" : "Defend") : "Eliminate", o.bomb ? (att ? "You carry the bomb. Plant it at A or B." : "Keep them off both sites.") : "Last side standing takes the round.", "", g.time + 3}; if (o.turns && round > 1) { g.hud.card.kicker += ", " + std::to_string(score[0]) + " to " + std::to_string(score[1]); g.hud.card.text = "Sides swapped. " + g.hud.card.text; } g.hud.watching.clear(); g.hud.feed.clear(); g.audio.play("beep", {.gain = 0.7, .wet = 0, .delay = 0.1}); g.reboot();
	if (g.talk) g.talk->clear(); if (round == 1) g.later(0.9, [this] { if (Person* v = voice()) g.say(v, "tape"); }); else if (o.turns ? round == 2 || chance(0.35) : round == o.target) g.later(0.9, [this] { if (Person* v = voice()) g.say(v, "swap"); });
}
void Match::end(int team, const std::string& why) {
	settle(team);
	if (phase != LIVE) return; phase = POST; left = POST_T; winner = team; if (team >= 0) score[team]++; const bool mine = team == 0; g.hud.work.clear();
	g.hud.card = {why, team < 0 ? "Round drawn" : mine ? "Round won" : "Round lost", std::to_string(score[0]) + " to " + std::to_string(score[1]), team < 0 ? "none" : mine ? "blue" : "red", g.time + POST_T};
	if (mine) g.later(rand(1.2, 2), [this] { SayO h; h.radio = 1; if (Person* v = voice()) g.say(v, "clean", h); }); else g.later(rand(0.8, 1.6), [this] { const char* k = pick({"killed", "angry"}); if (!up[1].empty()) g.say(up[1][0], k); });
	g.later(0.25, [this, mine] { g.audio.play("sting", {.gain = mine ? 0.55 : 0.45, .wet = 0.2, .rate = mine ? 1 : 0.72}); }); if (std::max(score[0], score[1]) >= o.target || round >= o.target * 2 + 2) over = true;
}
void Match::update(double dt, const Input& in) {
	Player& P = *g.me; t += dt; left -= dt; input = in; refresh(); if (co) co->update(dt);
	if (phase == PREP) {
		if (left <= 0) { phase = LIVE; t = 0; left = LIVE_T[o.bomb]; for (int s = 0; s < 2; s++) { std::vector<Person*> L; for (auto& b : bots) if (side(*b) == s && !b->dead) L.push_back(b.get()); if (Soldier* h = soldier(oneOf(L))) g.later(rand(0.05, 0.35), [h] { if (!h->down) h->touch(Ge::GO, 0.55); }); } g.audio.play("blip", {.gain = 0.5, .wet = 0}); if (round == 1) g.later(1.5, [this] { if (g.tips) g.tips(); }); }
	} else if (phase == LIVE) {
		if (o.bomb) device(dt, in); if (phase == LIVE) { const bool b = !up[0].empty(), r = !up[1].empty(), set1 = o.bomb && dev.state == Device::SET;
			if (!b || !r) { const int win = b ? 0 : r ? 1 : -1; if (!(set1 && win != attack())) end(win, win < 0 ? "Nobody is left" : win == 0 ? "Red team is down" : "Your team is down"); } // otherwise the device still has to be dealt with
			else if (left <= 0 && !set1) { if (o.bomb) end(1 - attack(), "Out of time"); else end(up[0].size() == up[1].size() ? -1 : up[0].size() > up[1].size() ? 0 : 1, "Out of time"); } }
	} else if (left <= 0 && !done && !(left > -8 && guest && guest->state == Guest::NEAR)) { if (over) { done = true; if (g.matchOver) g.matchOver(*this); } else { g.cut(); left = 9; } }
	tag();
	if (P.dead) { // first the fall and a while of whatever the camera ended up looking at, then the others
		const double rest = P.shell->cam.still; const int S = visit(*this, dt); Body* B = P.flesh(); if (watch || S == Guest::DARK || (S == Guest::NEAR ? P.deadT > 16 : B && B->helper ? P.deadT > 13 : rest > 2.4 || P.deadT > 7) || (P.deadT > 0.9 && in.next)) spectate(dt, in); else if (rest > 0.5 && phase == LIVE && !up[0].empty()) { g.hud.watching.clear(); g.hud.hint = "Click to follow " + up[0][0]->name; }
	}
}

// ------------------------------------------------------------------ who knows what
void Match::report(Person& x, Person& e) { auto& I = intel[side(x)]; const double now = g.time; for (Seen& r : I) if (r.e == &e) { if (now - r.t < 6 && r.sure) { r.p = e.pos; r.t = now; } else r = {&e, e.pos, now, now, &x, true}; return; } I.push_back({&e, e.pos, now, now, &x, true}); }
void Match::heard(Person& x, Person& e, const V3& p, int kind) { auto& I = intel[side(x)]; const double now = g.time; const bool step = kind == 2; const Seen n{&e, p, now - (step ? 2 : 0), now, &x, false}; for (Seen& r : I) if (r.e == &e) { if (r.sure && now - r.t < 2.5) return; if (step && now - r.t < 2) return; r = n; return; } I.push_back(n); }
/** Freshest thing this one could act on. News from the others takes a moment to arrive. */
std::optional<Hot> Match::hot(Soldier& me) { std::optional<Hot> best; double bs = 1e9; const double now = g.time; for (const Seen& r : intel[side(me)]) { if (r.e->dead || now - r.t > 7 || (r.by != &me && now - r.first < 0.8)) continue; const double d = r.p.dist(me.pos), s = d + (now - r.t) * 2; if (s < bs) { bs = s; best = Hot{r.p, r.t, r.first, d, r.e}; } } return best; }
/** Team-mates (not the player) already busy with this one. */
std::vector<Soldier*> Match::others(Soldier& me, Person& e) { std::vector<Soldier*> L; for (Person* x : up[side(me)]) if (Soldier* s = soldier(x); s && s != &me && (s->target == &e || (s->job && s->job->flank == &e) || (s->hold && s->lost < 8))) L.push_back(s); return L; }
/** One goes round while the rest keep them looking the wrong way. Never two at once on the same side. */
bool Match::flank(Soldier& me, Person& e, const V3& p0) {
	const V3 p = p0; const double now = g.time; const int s = side(me); if (now < flankT[s] || me.working()) return false; for (Person* x : up[s]) if (Soldier* q = soldier(x); q && q->job && q->job->flank) return false; flankT[s] = now + 1.2; const auto L = others(me, e); auto W1 = wayRound(w, me.pos, p, L.empty() ? me.pos : L[0]->pos); if (!W1) return false;
	flankT[s] = now + rand(4, 8); Job J; J.p = W1->p; J.see(p); J.hold = rand(1.5, 3.5); J.near1 = 0.8; J.flank = &e; me.job = std::make_shared<Job>(J); me.arrived = false; me.chase.reset(); me.hold.reset(); me.nest.reset(); me.goal = W1->p; me.path = W1->path; me.pi = 1; me.running = false; count("flank"); me.call("flank"); return true;
}
// ------------------------------------------------------------------ what they take along from one round to the next
/** Something worth remembering happened here. */
void Match::learn(int team, const V3& p, bool foe, double k, const std::string& by) { team = den(team); for (Past& m : past) if (m.side == team && m.foe == foe && hypot2(m.p.x - p.x, m.p.z - p.z) < 2.6) { m.w = std::min(2.0, m.w + k * 0.6); m.by = by; return; } Past m; m.side = team; m.p = {p.x, 0, p.z}; m.foe = foe; m.died = !foe; m.w = k; m.by = by; past.push_back(m); if (past.size() > 40) past.erase(past.begin()); }
/** It fades, and most of it is worth nothing once the ends are swapped. */
void Match::forget() { const double k = o.turns ? 0.78 : round == o.target ? 0.25 : 0.62; for (Past& m : past) m.w *= k; past.erase(std::remove_if(past.begin(), past.end(), [](const Past& m) { return !(m.w > 0.12); }), past.end()); }
/** What this side wants to do this time, and the places it has in mind for it. */
Agreed Match::agree(int s) {
	double sum = 0; for (double v : fav[s]) sum += v; double r = rnd() * sum; int k = P_FREE; for (int i = 0; i < PLANS; i++) if ((r -= fav[s][i]) < 0) { k = i; break; } const V3 from = home(s), to = home(1 - s); std::vector<V3> L;
	for (int i = 0; i < 12; i++) { const char* z = pick({"hall", "corr", "offB", "offC", "hall", "offA", "offD"}); const V3 p = w.randomPoint(*w.zone(z)); const double u = p.dist(from) / (p.dist(from) + p.dist(to)); if (u > 0.28 && u < 0.66) L.push_back(p); }
	std::stable_sort(L.begin(), L.end(), [](const V3& p, const V3& q) { return p.x < q.x; }); Agreed A; A.k = L.size() > 1 ? k : (int)P_FREE; if (k == P_RUSH) { const double q = rnd(); if (!L.empty()) A.at = {L[(size_t)(q * (double)L.size())]}; } else if (!L.empty()) A.at = {L.front(), L.back()}; return A;
}
/** How it went, for next time. */
void Match::settle(int win) {
	for (int s = 0; s < 2; s++) { for (int n = 0; n < PLANS; n++) fav[s][n] += (PLAN0[n] - fav[s][n]) * 0.3; fav[s][plan[s].k] *= win == s ? 1.35 : win >= 0 ? 0.45 : 0.8; } if (o.bomb) sites[site] *= win == attack() ? 1.3 : 0.6; for (double& x : sites) x = clamp(x, 0.3, 2);
	for (auto& x : bots) { Fate& F = fate[x->name]; if (x->down && !F.died) { F.died = true; F.at = t; } }
}
void Match::contact(Soldier& x, Person& e) {
	const int s = side(x); learn(s, e.pos, true, 0.8, x.name); const double now = g.time; int n = 1; for (Person* q : foes(s)) if (q != &e && q->pos.dist(e.pos) < 5) n++; if (now < talk[s]) return; talk[s] = now + rand(4.5, 7); if (s != 0) { if (chance(0.8)) { const char* k = pick({"contact", "contact", "contact", "angry"}); g.say(&x, k); } return; }
	const std::string z = w.zoneAt(e.pos)->name; const bool near1 = x.pos.dist(e.pos) < 6; SayO h; h.rank = 2; if (near1) { const char* k = pick({"contact", "one"}); g.say(&x, k, h); } else { const char* const N[3] = {"one", "two", "three"}; const std::string k = chance(0.45) ? "contact" : N[std::min(3, n) - 1]; g.say(&x, std::vector<std::string>{k, z}, h); x.touch(Ge::RADIO, 1.7); } if (chance(0.4)) g.later(2, [this] { g.me->copy(); });
}

// ------------------------------------------------------------------ jobs
/** What to do when nobody is in sight. */
Job Match::job(Soldier& me) {
	Mind& M1 = *me.mind; if (!o.bomb) return M1.next(); auto near1 = [&](const V3& p, double a, double b, bool see = true) { return around(w, p, a, b, 24, see).value_or(p); }; auto stand = [&](const V3& p, double a, double b, const V3& e) { auto q = post(w, p, a, b, &e); return q ? *q : near1(p, a, b); };
	Device& D = dev; const int s = side(me); const bool att = s == attack(); const V3 enemy = home(1 - s); Job J;
	if (D.state == Device::SET) {
		if (att) { J.p = stand(D.p, 3, 8.5, enemy); J.see(lerpV(D.p, enemy, 0.3)); J.hold = rand(4, 10); J.run = J.stay = true; J.crouch = chance(0.5); return J; }
		Person* n = nullptr; for (Person* x : up[s]) if (Soldier* q = soldier(x); q && !q->target && (!n || q->pos.dist(D.p) < n->pos.dist(D.p))) n = q; if (n == &me && (!D.who || D.who == &me)) { J.p = D.p; J.see(D.p); J.near1 = 1.1; J.run = true; J.work = Work::DEFUSE; return J; } J.p = near1(D.p, 2, 6); J.hold = rand(2, 5); J.run = true; return J;
	}
	if (att) {
		if (D.state == Device::DROPPED) { Person* n = nullptr; for (Person* x : up[s]) if (!x->player && (!n || x->pos.dist(D.p) < n->pos.dist(D.p))) n = x; if (n == &me) { J.p = D.p; J.near1 = 0.8; J.run = true; J.work = Work::PICK; return J; } }
		if (D.by == &me) {
			if (me.step++ < M1.legs) { J = M1.next(&SITES[site].p, 1.2); J.tail = nullptr; return J; } int crowd = 0; for (const Seen& r : intel[s]) if (!r.e->dead && g.time - r.t < 8 && r.p.dist(SITES[site].p) < 10) crowd++; if (crowd > 1 && !me.swapped && chance(0.6)) { me.swapped = true; site = 1 - site; count("swap"); return M1.next(&SITES[site].p, 1.4); }
			J.p = near1(SITES[site].p, 0, 1.3, false); J.near1 = 0.8; J.slow = true; J.work = Work::PLANT; J.see(enemy); return J;
		}
		if (me.step++ < M1.legs || (M1.sly > 0.78 && t < 60)) return M1.next(&SITES[site].p, M1.sly > 0.78 ? 0.35 : 1); J.p = stand(SITES[site].p, 2.5, 8, enemy); J.see(lerpV(SITES[site].p, enemy, 0.35)); J.hold = rand(4, 9); J.slow = J.stay = true; J.crouch = chance(0.4); return J;
	}
	// Defending: near the thing, in the way to it, or out looking. News from the other end pulls some of them over.
	int S = me.site; const int F = 1 - S; for (const Seen& r : intel[s]) if (!r.e->dead && g.time - r.t < 6 && r.p.dist(SITES[F].p) < 12 && chance(0.22 + M1.push * 0.3)) { S = me.site = F; me.step = 0; count("rotate"); break; } const V3 P = SITES[S].p;
	const double r = rnd(); if (r < 0.10 + M1.push * 0.38) { const V3 to = lerpV(P, enemy, 0.3); J = M1.next(&to, 0.9); if (!J.tail) return J; J = Job(); } if (r > 0.82 - M1.care * 0.2) { const V3 c = lerpV(P, enemy, rand(0.15, 0.4)); if (auto q = around(w, c, 0, 5)) { J = M1.settle(*q, 1.3); J.run = me.step++ == 0; return J; } }
	J.p = stand(P, 2, 9, enemy); J.see(lerpV(P, enemy, 0.25)); J.hold = rand(5, 11); J.run = me.step++ == 0; J.slow = me.step > 1; J.stay = true; J.crouch = chance(0.45); return J;
}
/** Hands busy with the device. Returns false when finished or no longer possible. */
bool Match::working(Soldier& me, Work what, double dt) {
	Device& D = dev; if (!o.bomb || phase != LIVE) return false; const double d = hypot2(D.p.x - me.pos.x, D.p.z - me.pos.z);
	if (what == Work::PICK) { if (D.state == Device::DROPPED && d < 1.3) { D.state = Device::CARRIED; D.by = &me; D.seen = false; me.step = 1; } return false; }
	if (what == Work::PLANT) { if (D.state != Device::CARRIED || D.by != &me) return false; if ((me.work += dt) > PLANT) { me.work = 0; set(me); return false; } return true; }
	if (D.state != Device::SET || d > 1.8 || (D.who && D.who != &me)) { me.work = 0; return false; } D.who = &me; if ((me.work += dt) > DEFUSE) { me.work = 0; defused(me); return false; } return true;
}
void Match::set(Person& me) {
	Device& D = dev; const double f = me.player ? me.yaw : me.yaw + PI; D.state = Device::SET; D.by = nullptr; D.p = me.pos + V3(-std::sin(f) * 0.55, 0, -std::cos(f) * 0.55); w.resolve(D.p, 0.2, 0.05, 0.5); D.p.y = 0; D.fuse = FUSE; place(rand(6.28)); stat(me).o++; for (auto& x : bots) if (!x->working()) x->job.reset();
	const Site& S = SITES[1].p.dist(D.p) < SITES[0].p.dist(D.p) ? SITES[1] : SITES[0]; SayO h; h.rank = 3; if (side(me) == 0) { Person* v = me.player ? voice() : &me; if (v) g.say(v, "bombset", h); } else { g.say(&me, "bombset", h); const std::string k = std::string("bomb") + S.k; g.later(rand(0.8, 1.6), [this, k] { SayO q; q.rank = 3; q.radio = 1; if (Person* v = voice()) g.say(v, std::vector<std::string>{k}, q); }); }
	g.hud.card = {std::string("Site ") + S.k, "Bomb planted", side(me) == 0 ? "Keep them away from it." : "Hold T next to it to defuse it.", "", g.time + 2.6};
}
void Match::defused(Person& me) { dev.state = Device::SAFE; dev.who = nullptr; stat(me).o++; dev.blink = 0; g.audio.play("click", {.gain = 1, .pos = dev.p}); end(side(me), me.player ? "You defused the bomb" : me.name + " defused the bomb"); }
/** Beeping, dropping, picking up, and the player's own hands. */
void Match::device(double dt, const Input& in) {
	Device& D = dev; Player& P = *g.me; const int att = attack();
	if (D.state == Device::CARRIED) { if (D.by->dead) { D.p = V3(D.by->pos).setY(0); D.state = Device::DROPPED; D.by = nullptr; place(rand(6.28)); if (att == 0) g.later(rand(0.9, 1.6), [this] { SayO h; h.rank = 3; if (dev.state == Device::DROPPED) if (Person* v = voice()) g.say(v, "bombdrop", h); }); for (auto& x : bots) if (!x->working()) x->job.reset(); } else D.p = D.by->pos; }
	if (D.who && D.who->dead) D.who = nullptr; if (D.who && !D.who->player && !soldier(D.who)->working()) D.who = nullptr;
	if (D.state == Device::DROPPED && side(P) == att && !P.dead && P.pos.dist(D.p) < 1.1) { D.state = Device::CARRIED; D.by = &P; D.seen = false; g.audio.play("cloth", {.gain = 0.8}); g.caption("", "You picked up the bomb", 1.8); }
	if (D.by == &P && !bots.empty()) { int n = -1; for (int i = 0; i < 2 && n < 0; i++) if (SITES[i].p.dist(P.pos) < 13) n = i; if (n >= 0 && n != site) { site = n; for (auto& x : bots) if (side(*x) == 0 && !x->target) { x->job.reset(); x->step = std::max(2, x->step); } } } // the others follow whoever carries it
	if (D.state == Device::SET) { D.fuse -= dt; left = D.fuse; if ((D.beep -= dt) < 0) { D.beep = std::pow(clamp(D.fuse / FUSE, 0.05, 1), 0.8) * 1.05 + 0.07; g.audio.play("blip", {.gain = 0.9, .pos = D.p, .wet = 0.7}); D.blink = 0.07; } D.blink -= dt; if (D.fuse <= 0) { boom(); return; } }
	// --- player
	int what = 0; if (!P.dead) { if (D.by == &P) { for (const Site& s : SITES) if (s.p.dist(P.pos) < 3) what = 1; } else if (D.state == Device::SET && side(P) != att && P.pos.dist(D.p) < 1.9) what = 2; } const double need = what == 1 ? PLANT : DEFUSE;
	if (what && in.use && P.speed < 0.6 && P.sinceShot > 0.4 && !(D.who && D.who != &P)) {
		if (!busy) { busy = cuffAct(); busy->name = "device"; busy->events.clear(); P.wantCrouch = true; } if (what == 2) D.who = &P; if (!P.doing("device")) P.begin(*busy); if (P.actT > 1.6) P.actT = 0.95; if (chance(dt * 2.2)) { const char* k = pick({"click", "cloth"}); g.audio.play(k, {.gain = 0.6}); } work += dt; g.hud.work = what == 1 ? "Plant the bomb" : "Defuse the bomb"; g.hud.workK = work / need;
		if (work >= need) { work = 0; g.hud.work.clear(); P.wantCrouch = false; busy.reset(); if (P.doing("device")) P.abort(); if (what == 1) set(P); else defused(P); }
	} else { if (busy) { busy.reset(); P.wantCrouch = false; if (P.doing("device")) P.abort(); if (D.who == &P) D.who = nullptr; } work = 0; g.hud.work = what == 1 ? "Hold T: plant the bomb" : what == 2 ? "Hold T: defuse the bomb" : ""; g.hud.workK = 0; }
}
void Match::boom() {
	Device& D = dev; const V3 p = V3(D.p).setY(0.4); D.state = Device::GONE; D.seen = false; D.blink = 0; g.fx.blast(p); const double d0 = g.cam.p.dist(p); g.audio.bang(p, d0); g.pipe.flash = std::max(g.pipe.flash, clamp(26 / (d0 * d0 + 1), 0, 6)); g.pipe.glitch = clamp(1.4 - d0 / 30, 0.2, 1); g.pipe.smudge = std::min(1.0, g.pipe.smudge + clamp(6 / (d0 + 1), 0, 0.8)); g.me->quake(clamp(9 / (d0 + 1), 0.12, 2.2));
	for (Person* x : everyone()) if (!x->dead) {
		const double d = x->pos.dist(D.p), k = clamp(1.3 - d / 40, 0.3, 1); if (x->player) g.me->startle(k); else soldier(x)->startle(k);
		if (d < 5 || (d < 10 && w.clear(p, x->eye))) { const V3 a = (x->pos - D.p).setY(0).norm(); if (x->player) { DamageO q; q.blast = true; g.me->damage(999, D.p, q); } else { Soldier* s = soldier(x); s->killer = nullptr; Blow b; b.i = 1; b.dir = V3(a.x, 0.25, a.z); b.power = 5.5; b.head = false; b.point = V3(x->pos).setY(1.1); s->fallDown(b); } } }
	refresh(); end(attack(), "The bomb went off");
}

// ------------------------------------------------------------------ kills
void Match::down(Person& x, Person* by, bool head) {
	const int s = side(x); const bool foe = by && side(*by) != s; { Body* b = x.flesh(); if (b) { b->open = foe; if (foe) b->openTo = by->eye; b->openBy = by; b->helper = nullptr; } } refresh(); stat(x).d++; if (by && by != &x) { Stat& k = stat(*by); if (!foe) k.k--; else { k.k++; if (head) k.hs++; } }
	{ Hud::Line L; if (by && by != &x) { L.by = by->name; L.byTeam = side(*by); L.what = head ? "headshot" : "shot"; } else L.what = by ? "own shot" : "blast"; L.who = x.name; L.whoTeam = s; g.hud.feed.push_back(L); if (g.hud.feed.size() > 5) g.hud.feed.erase(g.hud.feed.begin()); } if (phase == LIVE) word(x, by);
	if (foe) { learn(s, by->pos, true, 1.3, x.name); learn(s, x.pos, false, 1, x.name); fate[by->name].kills++; } { Fate& F = fate[x.name]; F.died = true; F.at = t; }
	if (foe && phase == LIVE) for (Person* q : mates(x)) if (Soldier* m = soldier(q); m && !m->target && m->pos.dist(x.pos) < 16 && w.clear(m->eye, x.eye)) { m->alertT = 10; const double dx = rand(-1.5, 1.5), dz = rand(-1.5, 1.5); heard(*m, *by, {by->pos.x + dx, 0, by->pos.z + dz}, 0); }
	if (phase == LIVE) for (Person* q : mates(x)) if (Soldier* m = soldier(q); m && (m->pos.dist(x.pos) < 5 || (m->pos.dist(x.pos) < 16 && w.clear(m->eye, x.eye)))) m->lost1(x);
	if (co) { bool seen = false; for (Person* q : mates(x)) if (!q->player && (q->pos.dist(x.pos) < 5 || (q->pos.dist(x.pos) < 16 && w.clear(q->eye, x.eye)))) seen = true; co->fell(x, seen); }
	if (watch && watch->who == &x) watch->t = 3.4;
}
/** Somebody always says something when a person drops: the ones who saw it, and the one who did it. */
void Match::word(Person& x, Person* by) {
	std::vector<Person*> seen; for (Person* y : mates(x)) if (!y->player && (y->pos.dist(x.pos) < 14 || w.clear(y->eye, x.eye))) seen.push_back(y); std::stable_sort(seen.begin(), seen.end(), [&](Person* p, Person* q) { return p->pos.dist(x.pos) < q->pos.dist(x.pos); }); Person* m = seen.empty() ? nullptr : seen[0]; const int s = side(x); if (!m && s == 0 && !co) for (Person* y : mates(x)) if (!y->player) { m = y; break; }
	if (m && chance(0.8)) { talk[s] = std::max(talk[s], g.time + 1.8); const bool boss = x.name == "Sergei"; g.later(rand(0.45, 1.1), [this, m, boss] { if (m->dead) return; SayO h; h.rank = 2; if (boss && chance(0.7)) g.say(m, "sergei", h); else { const char* k = pick({"lost", "lost", "curse"}); g.say(m, k, h); } }); if (s == 1 && chance(0.35)) g.later(rand(2.2, 4), [this, m] { if (!m->dead && phase == LIVE) g.say(m, "angry"); }); }
	if (by && side(*by) != s && !by->dead && chance(0.55)) g.later(rand(0.4, 1.1), [this, by] { if (!by->dead) g.say(by, by->player ? "down" : "killed"); });
}
// ------------------------------------------------------------------ after you are out
void Match::spectate(double dt, const Input& in) {
	std::vector<Person*> L; for (Person* x : up[0]) if (!x->player) L.push_back(x); if (!watch && phase != LIVE) return; // the round is over: the body's own camera has the last word
	if (!watch || (watch->who->dead && (watch->t -= dt) < 0 && phase == LIVE) || (in.next && L.size() > 1)) {
		Person* n = L.empty() ? nullptr : L[0]; if (watch) { const auto i = std::find(L.begin(), L.end(), watch->who); const size_t k = i == L.end() ? 0 : (size_t)(i - L.begin()) + 1; n = L.empty() ? watch->who : L[k % L.size()]; }
		if (n && (!watch || n != watch->who)) { watch = Watch{n, 3.4}; lens.cut(); g.reboot(0.6); g.hud.watching = n->name; g.hud.hint = L.size() > 1 ? "Click for the next camera" : ""; } else if (!watch) return;
	}
	Soldier* s = soldier(watch->who); lens.ahead = g.fluid; lens.follow(s->rig, s->dead, dt, g.cam);
}
/** Names a team-mate you are looking at, so nobody has to guess in the dark. */
void Match::tag() {
	Player& P = *g.me; Person* best = nullptr; double bd = 0.075; g.hud.tag.clear(); if (P.dead) return; for (Person* m : up[0]) { if (m == &P) continue; V3 a = V3(m->pos).setY(1.25) - P.eye; const double d = a.len(); if (d > 24) continue; const double an = std::acos(clamp(a.div(d).dot(P.aimDir), -1, 1)); if (an < bd + 0.25 / d && w.clear(P.eye, m->eye)) { bd = an; best = m; } }
	if (best) { g.hud.tag = best->name; g.hud.tagAt = V3(best->eye).setY(best->eye.y + 0.24); }
}
} // namespace hw
