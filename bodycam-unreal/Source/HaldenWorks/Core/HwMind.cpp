#include "HwRules.h"
namespace hw {
static const char* const ROOMS[12] = {"hall", "hall", "hall", "corr", "offA", "offB", "offC", "offD", "lobby", "wash", "bay", "bay"};
static const Zone& someRoom(const World& w) { return *w.zone(ROOMS[(int)(rnd() * 12)]); }

// -------------------------------------------------------------- tactics
World::Cost watched(const World& w, const Eyes& eyes) {
	auto memo = std::make_shared<std::map<long long, double>>();
	return [&w, eyes, memo](double x, double z) {
		const double i = nearest(x / 1.4) * 1.4, j = nearest(z / 1.4) * 1.4; const long long k = (long long)nearest(i * 10) * 8192 + (long long)nearest(j * 10); auto f = memo->find(k); if (f != memo->end()) return f->second;
		double v = 0; const V3 A(i, 1.3, j); for (const V3& e : eyes) { const double d = A.dist(e); if (d < 4) v += 6; if (d < 40 && w.clear(A, e)) v += 3.2; } (*memo)[k] = v; return v;
	};
}
std::pair<double, double> exposure(const World& w, const World::Path& path, const Eyes& eyes) {
	double L = 0; int seen = 0, n = 0;
	for (size_t i = 1; i < path.size(); i++) { const V3 &a = path[i - 1], &b = path[i]; const double l = flat(a, b); const int s = std::max(1, (int)nearest(l / 1.2)); L += l; for (int k = 0; k < s; k++) { n++; V3 A = lerpV(a, b, (k + 0.5) / s).setY(1.4); for (const V3& e : eyes) if (w.clear(A, e)) { seen++; break; } } }
	return {n ? (double)seen / n : 0, L};
}
std::optional<Cover> coverSpot(const World& w, const V3& me, const Eyes& eyes, double r, const std::vector<Person*>& mates, const V3* old) {
	const V3& T = eyes[0]; std::optional<Cover> best; double bs = 1e9;
	for (int i = 0; i < 30; i++) {
		const double an = rand(6.283), d = r * std::sqrt(rnd()); V3 P(me.x + std::cos(an) * d, 1.0, me.z + std::sin(an) * d); if (!w.walkable(P.x, P.z)) continue; bool open = false; for (const V3& e : eyes) if (w.clear(P, e)) { open = true; break; } if (open) continue;
		const double far1 = flat(P, T); double s = d * 0.9 + (far1 < 4.5 ? 8 : 0) + std::max(0.0, far1 - 24) * 0.4; for (Person* m : mates) if (flat(m->pos, P) < 1.6) s += 6; if (old && flat(*old, P) < 1.5) s += 4; if (s > bs) continue;
		P.y = 1.56; Cover c; c.low = w.clear(P, T);
		if (!c.low) { // round the edge: which side opens first?
			const double ux = (T.x - P.x) / far1, uz = (T.z - P.z) / far1; for (double k : {0.45, 0.75, 1.05}) { const double g0 = chance(0.5) ? 1 : -1; for (double g : {g0, -g0}) { V3 A(P.x + uz * k * g, 1.5, P.z - ux * k * g); if (w.walkable(A.x, A.z) && w.clear(A, T)) { c.q = A.setY(0); c.out = true; c.side = g; break; } } if (c.out) break; }
			s += c.out ? 0.5 : 9;
		}
		if (s < bs) { bs = s; c.p = P.setY(0); c.cost = s; best = c; }
	} return best;
}
std::optional<Round> wayRound(World& w, const V3& me, const V3& p, const V3& from) {
	const V3 eye(p.x, 1.5, p.z); const double h = std::atan2(from.x - p.x, from.z - p.z); struct Q { V3 q; double s; }; std::vector<Q> list;
	for (int i = 0; i < 40; i++) {
		const double an = rand(6.283), d = rand(3.5, 10), x = p.x + std::sin(an) * d, z = p.z + std::cos(an) * d; if (!w.walkable(x, z)) continue;
		const double off = std::abs(std::atan2(std::sin(an - h), std::cos(an - h))); if (off < 0.95 || !w.clear({x, 1.5, z}, eye)) continue; list.push_back({{x, 0, z}, hypot2(x - me.x, z - me.z) - off * 3});
	}
	// One route a go: working it out takes a moment, and there is always a next time.
	std::stable_sort(list.begin(), list.end(), [](const Q& a, const Q& b) { return a.s < b.s; }); const double r = rnd(); const size_t i = (size_t)(r * r * (double)list.size()); if (i >= list.size()) return {}; const V3 q = list[i].q;
	Round o; o.p = q; o.path = w.path(me, q, watched(w, {eye})); if (o.path.size() < 2) return {}; auto e = exposure(w, o.path, {eye}); o.seen = e.first; o.L = e.second; if (o.L > 42 || o.seen > 0.55) return {}; return o;
}
std::optional<V3> post(const World& w, const V3& c, double r0, double r1, const V3* see) {
	std::optional<V3> best; double bs = -1e9; for (int i = 0; i < 34; i++) {
		const double an = rand(6.283), d = rand(r0, r1); const V3 p(c.x + std::cos(an) * d, 0, c.z + std::sin(an) * d); if (!w.walkable(p.x, p.z)) continue;
		if (!w.clear({p.x, 1.5, p.z}, {c.x, 0.7, c.z})) continue; int walls = 0; for (int k = 0; k < 8; k++) { const double g = k * 0.7854; if (!w.clear({p.x, 1.0, p.z}, {p.x + std::cos(g) * 1.1, 1.0, p.z + std::sin(g) * 1.1})) walls++; }
		const double s = std::min(walls, 4) + (see && w.clear({p.x, 1.5, p.z}, {see->x, 1.4, see->z}) ? 1.5 : 0) + rand(0.8); if (s > bs) { bs = s; best = p; }
	} return best;
}
static bool ok(const World& w, double x, double z) { if (!w.walkable(x, z)) return false; int i, j; w.cell(x, z, i, j); return w.nav.reach.empty() || w.nav.reach[(size_t)(j * w.nav.nx + i)] == 1; }
std::optional<V3> around(const World& w, const V3& p, double r0, double r1, int tries, bool see) { for (int k = 0; k < tries; k++) { const double an = rand(6.283), d = rand(r0, r1), x = p.x + std::cos(an) * d, z = p.z + std::sin(an) * d; if (ok(w, x, z) && (!see || w.clear({x, 1.5, z}, {p.x, 0.6, p.z}))) return V3(x, 0, z); } return {}; }

// -------------------------------------------------------------- one person, for one match
Nature Nature::make(int known) {
	Nature n; for (double& k : n.k) k = clamp(0.48 + gauss() * 0.2, 0.05, 0.95); n.k[known] = rand(0.82, 1); // there is always something they are known for
	if (known != CARE) n.k[CARE] = clamp(n.k[CARE] - (n.k[PUSH] - 0.5) * 0.5, 0.05, 1); n.hand = clamp(gauss() * 0.09, -0.16, 0.16); n.man = Manner::make(); return n;
}
Mind::Mind(Soldier& s, const Nature& n, Match& match, const Fate* before) : me(s), M(match), w(match.w) {
	legs = (int)(rnd() * 3.2); double* T[TRAITS] = {&push, &care, &sly, &pack, &trig}; for (int k = 0; k < TRAITS; k++) *T[k] = clamp(n.k[k] + rand(-0.2, 0.2), 0, 1); hand = n.hand; man = n.man;
	if (before) { if (before->died) { if (n.k[TRIG] + n.k[PUSH] > 1.25) push = clamp(push + 0.2, 0, 1); else { care = clamp(care + 0.22, 0, 1); push = clamp(push - 0.18, 0, 1); } } else if (before->kills) push = clamp(push + 0.12, 0, 1); }
	const Agreed& p = M.plan[M.side(me)]; plan = chance(0.78) ? p.k : (int)P_FREE;
	if (plan == P_RUSH) { push = clamp(push + 0.4, 0, 1); care *= 0.5; first = p.at[0]; } else if (plan == P_SLOW) { care = clamp(care + 0.28, 0, 1); push *= 0.7; } else if (plan == P_SPLIT) first = p.at[(size_t)(me.id % 2)];
	waitTo = plan == P_BIDE ? rand(12, 42) : 0; hunt = rand(34, 74) * (1.35 - push * 0.6); start = rand(0, 0.5); start += plan == P_RUSH ? 0 : rand(0, 2.6) * care; turn = rand(5, 14); dislikes();
}
V3 Mind::base() const { return M.home(1 - M.side(me)); }
/** A handful of places this one would rather not cross today. Different every round, so the same errand takes another way. */
void Mind::dislikes() {
	struct Spot { double x, z, r, k; }; std::vector<Spot> L; const double n = 0.8 + sly * 0.8; for (int i = 0; i < 9; i++) { const V3 p = w.randomPoint(someRoom(w)); const double r = rand(1.6, 4.6), k = rand(0.7, 2.6) * n; L.push_back({p.x, p.z, r, k}); }
	if (sly > 0.55) L.push_back({13, -17, 9, 1.6}); // the middle of the big hall
	for (const auto& m : M.past) if (m.side == M.den(M.side(me)) && m.died) L.push_back({m.p.x, m.p.z, 3, m.w * (3.2 * care - 1.6 * push)});
	// Laid out on the walking grid once, so that asking costs nothing.
	const auto& N = w.nav; dear = std::make_shared<std::vector<float>>(N.g.size(), 0.f); auto& G = *dear;
	for (const Spot& s : L) { if (s.k <= 0) continue; const double ci = (s.x - N.x0) / N.c, cj = (-s.z - N.y0) / N.c, R = s.r / N.c; for (int j = std::max(0, (int)std::ceil(cj - R)); j <= std::min(N.ny - 1.0, cj + R); j++) { const double h = std::sqrt(std::max(0.0, R * R - (j - cj) * (j - cj))); for (int i = std::max(0, (int)std::ceil(ci - h)); i <= std::min(N.nx - 1.0, ci + h); i++) { float& f = G[(size_t)(j * N.nx + i)]; f = (float)((double)f + s.k); } } }
	const double x0 = N.x0, y0 = N.y0, c = N.c; const int nx = N.nx; auto grid = dear; cost = [grid, x0, y0, c, nx](double x, double z) { const long long k = (long long)std::floor((-z - y0) / c) * nx + (long long)std::floor((x - x0) / c); return k >= 0 && k < (long long)grid->size() ? (double)(*grid)[(size_t)k] : 0.0; };
}
const V3* Mind::recall(const double* ahead) {
	const V3* best = nullptr; double bs = 0.05; for (const auto& m : M.past) { if (m.side != M.den(M.side(me)) || !m.foe) continue; const double d = flat(m.p, me.pos); if (d < 2.5 || d > 19) continue; if (ahead) { const double y = std::atan2(m.p.x - me.pos.x, m.p.z - me.pos.z); if (std::cos(y - *ahead) < 0.25) continue; } const double s = m.w * (m.by == me.name ? 1.7 : 1) / (4 + d); if (s > bs && w.clear(me.eye, {m.p.x, 1.4, m.p.z})) { bs = s; best = &m.p; } } return best;
}
/** While walking: eyes and muzzle go to the bad corners by themselves. */
const V3* Mind::scan(double dt) { if ((eyeT -= dt) < 0) { eyeT = rand(0.5, 1.3); eye.reset(); if (chance(0.35 + care * 0.6)) if (const V3* m = recall(&me.yaw)) eye = *m; } return eye ? &*eye : nullptr; }
/** From here, where would they come from: down the way they have to take. */
V3 Mind::threat(const V3& p) { const V3* m = recall(); if (m && chance(0.7)) return *m; const World::Path L = w.path(p, base()); if (L.empty()) return base(); double l = 0; for (size_t i = 1; i < L.size(); i++) { l += flat(L[i], L[i - 1]); if (l > 5) return L[i]; } return L.back(); }

Job Mind::next(const V3* to, double pull) {
	const double t = M.t; alone--; stops++; Job J; if (Person* f = friend_()) return tail(*f);
	if (t > hunt && !to) { const auto F = M.foes(M.side(me)); const auto h = M.hot(me); Person* x = F.empty() ? nullptr : pick(F); std::optional<V3> p; if (h) p = h->p; else if (x) p = around(w, x->pos, 2, 10); if (p) { J.p = *p; J.hold = rand(0.6, 2.6); J.slow = chance(care * 0.5); J.free_ = true; return J; } } // late: enough of this, go and find them
	if (stops > 1 && chance(t < waitTo ? 0.75 : 0.10 + care * 0.34)) return settle(me.pos, t < waitTo ? 1.6 : 1);
	if (first) { J.p = around(w, *first, 0, 3).value_or(*first); first.reset(); J.hold = rand(0, 1); J.run = plan == P_RUSH || chance(0.6); J.wait = start; J.free_ = true; return J; }
	const V3 home = base(); const double d0 = flat(me.pos, home), bold = t < waitTo ? -0.5 : push * 1.1 + 0.15; const auto L = M.mates(me); std::optional<V3> best; double bs = -1e9;
	for (int k = 0; k < 22; k++) {
		const V3 p = w.randomPoint(someRoom(w)); const double d = flat(p, me.pos); if (d < 4 || d > 13 + push * 14 || !ok(w, p.x, p.z)) continue; double s = rand(0, 5.5) + clamp(d0 - flat(p, home), -9, 11) * 0.42 * bold - std::max(0.0, d - 12) * 0.12;
		if (to) s -= std::max(0.0, flat(p, *to) - 5) * 0.34 * pull;
		for (const V3& q : been) if (flat(p, q) < 5) s -= 2.6; for (Person* x : L) { Soldier* o = soldier(x); if (o && o->job && flat(o->job->p, p) < 4) s -= 1.8; if (flat(x->pos, p) < 7) s += pack * 2.2 - 0.9; }
		for (const auto& m : M.past) if (m.side == M.den(M.side(me)) && flat(m.p, p) < 6) s += m.w * (push * 3.4 - care * 3.2); s -= cost(p.x, p.z) * 0.8; if (sly > 0.5 && w.zoneAt(p)->name != "hall") s += sly * 1.6;
		if (s > bs) { bs = s; best = p; }
	}
	if (!best) { J.p = around(w, me.pos, 2, 9).value_or(me.pos); J.hold = rand(0.4, 2); J.free_ = true; return J; }
	been.push_back(*best); if (been.size() > 5) been.erase(been.begin()); const double r = rnd(); const bool hurry = t < 9 && chance(push);
	if (r < care * 0.42) { J = settle(*best, 1); J.wait = start; return J; }
	J.p = *best; J.hold = r > 0.75 ? rand(1.2, 3.6) * (0.6 + care) : rand(0, 0.7); J.run = hurry || chance(push * 0.3); J.slow = !hurry && chance(care * 0.65); J.sneak = !hurry && chance(sly * 0.45); J.crouch = chance(0.3); J.wait = start; J.free_ = true; return J;
}
/** Find a corner near `p` and sit on whatever they would have to come through. */
Job Mind::settle(const V3& p, double k) { const V3 b = base(); Job J; J.p = post(w, p, 0.5, 6.5, &b).value_or(p); J.see(threat(J.p)); J.hold = rand(2, 8) * (0.5 + care) * k; J.crouch = chance(0.3 + care * 0.3); J.slow = chance(0.5); J.stay = care > 0.55; J.free_ = true; return J; }

Person* Mind::friend_() {
	if (alone > 0) return nullptr; if (pal && pal->dead) pal = nullptr;
	if (!pal && chance((pack - 0.35) * 0.7)) { std::vector<Person*> L; for (Person* x : M.mates(me)) { Soldier* o = soldier(x); if ((!o || !o->mind || o->mind->pal != &me) && !(o && o->working()) && x->pos.dist(me.pos) < 14) L.push_back(x); } std::stable_sort(L.begin(), L.end(), [this](Person* a, Person* b) { return a->pos.dist(me.pos) < b->pos.dist(me.pos); }); pal = L.empty() ? nullptr : L[0]; }
	return pal;
}
/** Close behind a friend, a little to one side, looking where they do not. */
Job Mind::tail(Person& f) {
	const double l = hypot2(f.vel.x, f.vel.z), y = l > 0.4 ? std::atan2(f.vel.x, f.vel.z) : f.yaw + (f.player ? PI : 0), d = rand(1.5, 2.9); if (arm == 0) arm = chance(0.5) ? 1 : -1; const double s = arm * rand(0.2, 1.1), x = f.pos.x - std::sin(y) * d + std::cos(y) * s, z = f.pos.z - std::cos(y) * d - std::sin(y) * s;
	Job J; if (ok(w, x, z)) J.p = {x, 0, z}; else J.p = around(w, f.pos, 1.1, 2.8, 24, true).value_or(f.pos); const double out = y + arm * rand(0.7, 2.6); J.near1 = 0.9; J.run = l > 2.1 || f.pos.dist(me.pos) > 7; J.hold = rand(0.6, 2); J.see({J.p.x + std::sin(out) * 6, 0, J.p.z + std::cos(out) * 6}); J.tail = &f; J.again = 0.6; J.wait = start; return J;
}
/** They walk on: so do we. True when the job has to be drawn up again. */
bool Mind::tailing(double dt, Job& J) { Person* f = J.tail; if (f->dead) { pal = nullptr; return true; } if ((J.again -= dt) > 0) return false; J.again = rand(0.4, 0.8); if (flat(J.p, f->pos) > 3.8) { bored = 0; return true; } if ((bored += 0.6) > 9 + pack * 14) { bored = 0; pal = nullptr; alone = 3; return true; } return false; }

/** Somewhere between two steps: stop and listen, look back, or do something else after all. */
Mind::Doubt Mind::doubt(double dt, const Job& J) { if ((turn -= dt) > 0 || J.work != Work::NONE || J.flank || J.check || J.tail) return D_NONE; turn = rand(4, 13) * (1.3 - care * 0.5); const double r = rnd(); return r < 0.24 + care * 0.26 ? D_LISTEN : r < 0.62 ? D_NONE : J.free_ && r < 0.84 ? D_OTHER : D_BACK; }
/** News of somebody: what this one makes of it. Decided once for each piece of news. */
Mind::Say Mind::answer(const Hot& h) {
	if (news == h.first && h.d > 5) return said; news = h.first; const double L[4] = {0.25 + push * 1.1, 0.1 + sly * 0.9, 0.08 + care * 0.9, h.d < 7 ? 0 : 0.25 + (1 - push) * 0.3}; double r = rnd() * (L[0] + L[1] + L[2] + L[3]); for (int k = 0; k < 4; k++) if ((r -= L[k]) < 0) return said = (Say)(S_GO + k); return said = S_GO;
}
} // namespace hw
