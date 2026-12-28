#include <cstdlib>
#include "HwLoose.h"
#include "HwPlayer.h"
namespace hw {
static V3 jitter(double a, double b, double c, double d, double e, double f) { const double x = rand(a, b), y = rand(c, d), z = rand(e, f); return {x, y, z}; } // one after the other, so that the dice fall in a known order
static const std::map<std::string, Stuff>& kinds() {
	static const std::map<std::string, Stuff> K = {
		{"can_rusted", {0.07, "can", 0.42, 0.35, true}}, {"oil_tin", {0.3, "can", 0.3, 0.4, true}}, {"small_oil_can_01", {0.3, "can", 0.3, 0.4, true}}, {"spray_paint_bottles", {0.5, "can", 0.3, 0.4, true}},
		{"cardboard_box_01", {0.7, "card", 0.1, 0.55, true}}, {"plastic_monobloc_chair_01", {2.6, "plastic", 0.25, 0.42, true}}, {"SchoolChair_01", {4.8, "steel", 0.18, 0.45, false}}, {"metal_stool_01", {4.4, "steel", 0.18, 0.45, false}},
		{"plastic_crate_02", {1.3, "plastic", 0.24, 0.42, true}}, {"industrial_pastic_container", {2.2, "plastic", 0.2, 0.45, true}}, {"WetFloorSign_01", {0.9, "plastic", 0.22, 0.4, true}}, {"multi_cleaner_5_litre", {0.5, "plastic", 0.28, 0.4, true}}, {"plastic_jerrycan", {1.1, "plastic", 0.28, 0.42, true}},
		{"metal_jerrycan_green", {4, "steel", 0.2, 0.45, false}}, {"korean_fire_extinguisher_01", {6, "steel", 0.2, 0.4, false}}, {"propane_tank", {7, "steel", 0.2, 0.42, false}}, {"wooden_bucket_02", {1.8, "wood", 0.22, 0.45, false}}, {"metal_toolbox", {5, "steel", 0.14, 0.45, false}}, {"ammo_box", {2, "steel", 0.16, 0.45, false}},
		{"old_tyre", {8, "rubber", 0.38, 0.8, false}}, {"rusted_wheel_rim_01", {6.5, "steel", 0.25, 0.42, false}}, {"trashbag", {3, "bag", 0.03, 0.75, true}}, {"plastic_broom", {0.7, "wood", 0.25, 0.4, false}}, {"pipe_wrench", {1.3, "steel", 0.2, 0.45, false}}, {"binder_notebook", {0.6, "paper", 0.05, 0.55, true}}};
	return K;
}
static const std::map<std::string, Stuff> LET_GO = {{"gun", {0.8, "steel", 0.16, 0.42, false}}, {"mag", {0.12, "mag", 0.18, 0.45, false}}, {"rifle", {4.1, "steel", 0.12, 0.46, false}}, {"box", {0.26, "mag", 0.16, 0.45, false}}, {"shotgun", {3.6, "steel", 0.12, 0.46, false}}, {"shell", {0.048, "hull", 0.24, 0.32, false}}};
struct Noise { const char* s; double gain, rate; };
static Noise noiseOf(const std::string& k) { return k == "can" ? Noise{"can", 0.55, 1} : k == "card" ? Noise{"card", 0.55, 1} : k == "plastic" ? Noise{"hollow", 0.6, 1} : k == "wood" ? Noise{"knock", 0.6, 1} : k == "rubber" ? Noise{"card", 0.7, 0.7} : k == "bag" ? Noise{"cloth", 0.6, 0.7} : k == "paper" ? Noise{"cloth", 0.4, 1.2} : k == "mag" ? Noise{"magIn", 0.5, 0.85} : k == "hull" ? Noise{"hull", 0.5, 0.84} : Noise{"metal", 0.34, 0.9}; }
/** What the marks and dust of a bullet strike should look like. */
static const char* skinOf(const std::string& k) { return k == "card" || k == "paper" ? "cardboard" : k == "plastic" || k == "bag" ? "plastic" : k == "wood" ? "wood" : k == "rubber" ? "rubber" : "steel"; }
static V3 vec(const Json& j) { return {j[0].n(), j[1].n(), j[2].n()}; }
static V3 mulV(const V3& a, const V3& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
static V3 clampV(const V3& a, const V3& h) { return {clamp(a.x, -h.x, h.x), clamp(a.y, -h.y, h.y), clamp(a.z, -h.z, h.z)}; }

void Thing::shape(const Json& J) {
	pts.clear(); for (const Json& x : J["pts"].list) pts.push_back(vec(x)); h = vec(J["h"]); rad = J["rad"].n(); at.assign(pts.size(), V3()); const double k = 3 / m; inv = {k / (h.y * h.y + h.z * h.z + 1e-5), k / (h.x * h.x + h.z * h.z + 1e-5), k / (h.x * h.x + h.y * h.y + 1e-5)};
}

// ------------------------------------------------------------------ things
Loose::Loose(Game& game, const Json& L) : panes(game, L), g(game) {
	for (const auto& k : LET_GO) shapes[k.first] = L[k.first.c_str()];
	for (const Json& J : L["things"].list) {
		const auto K = kinds().find(J["n"].str); if (K == kinds().end()) continue; auto o = std::make_unique<Thing>(); Thing& x = *o; x.name = K->first; x.spec = K->second; x.m = x.spec.m; x.id = next++; x.prop = (int)J["i"].n(); x.p = x.p0 = vec(J["p"]); const Json& Q = J["q"]; x.q = x.q0 = Q4(Q[0].n(), Q[1].n(), Q[2].n(), Q[3].n()).norm(); x.shape(J);
		for (Box* B : g.world.boxes) if (hypot2(B->x - x.p.x, B->y + x.p.z) < 0.09 && B->z1 > x.p.y - x.h.y * 0.5 && B->z0 < x.p.y && B->z1 < x.p.y + x.h.y + x.h.z + 0.1 && std::max(B->hx, B->hy) < x.rad * 1.15) { x.box = B; break; }
		x.mid = x.q.inv() * (x.p - vec(J["at"])); all.push_back(std::move(o));
	}
}
Thing& Loose::drop(const M4& at, const V3& vel, const std::string& all1) {
	const size_t cut = all1.find(':'); const std::string what = all1.substr(0, cut); const int left = cut == std::string::npos ? 0 : std::atoi(all1.c_str() + cut + 1);
	auto o = std::make_unique<Thing>(); Thing& x = *o; const auto K = LET_GO.find(what) == LET_GO.end() ? LET_GO.find("mag") : LET_GO.find(what); const Json& S = shapes[K->first]; x.name = K->first; x.left = left; x.spec = K->second; x.m = x.spec.m; x.id = next++; x.dropped = true; x.mid = vec(S["mid"]); x.q = x.q0 = at.quat(); x.p = x.p0 = x.q * x.mid + at.pos(); x.shape(S); x.v = vel; x.w = jitter(-7, 7, -4, 4, -7, 7); if (what == "rifle" || what == "shotgun") x.w.mul(0.22); all.push_back(std::move(o)); wake(x);
	int n = 0; for (auto& y : all) n += y->dropped; if (n > 26) for (size_t i = 0; i < all.size(); i++) if (all[i]->dropped) { awake.erase(std::remove(awake.begin(), awake.end(), all[i].get()), awake.end()); all.erase(all.begin() + (std::ptrdiff_t)i); break; } return x;
}
void Loose::wake(Thing& o) {
	o.still = o.same = o.held = 0; if (o.on) return; o.on = true; o.age = 0; o.pp = o.p; awake.push_back(&o);
	if (!o.moved) {
		o.moved = true; if (o.box) g.world.unbox(o.box);
		for (auto& q : all) { Thing& x = *q; if (!x.on && &x != &o && x.p.y > o.p.y + 0.02 && hypot2(x.p.x - o.p.x, x.p.z - o.p.z) < o.rad + x.rad * 0.6 && x.p.y - x.h.y < o.p.y + o.rad + 0.06) wake(x); } // whatever stood on it comes too
	}
}
/** Everything back on its shelf, every pane back in its frame. */
void Loose::reset() {
	awake.clear(); all.erase(std::remove_if(all.begin(), all.end(), [](const std::unique_ptr<Thing>& x) { return x->dropped; }), all.end());
	for (auto& q : all) { Thing& o = *q; o.on = false; o.v = o.w = V3(); if (!o.moved) continue; o.moved = false; o.p = o.p0; o.q = o.q0; if (o.box) g.world.rebox(o.box); } panes.reset();
}

// ------------------------------------------------------------------ what touches them
static bool boxHit(const V3& lo, const V3& ld, const V3& h, double& t, V3& n) { // in the box's own frame
	double t0 = -INF, t1 = INF; int a0 = 0, a1 = 0; const double P[3] = {lo.x, lo.y, lo.z}, D[3] = {ld.x, ld.y, ld.z}, H[3] = {h.x, h.y, h.z};
	for (int i = 0; i < 3; i++) { if (std::abs(D[i]) < 1e-12) { if (std::abs(P[i]) > H[i]) return false; continue; } double a = (-H[i] - P[i]) / D[i], b = (H[i] - P[i]) / D[i]; if (a > b) std::swap(a, b); if (a > t0) { t0 = a; a0 = i; } if (b < t1) { t1 = b; a1 = i; } }
	if (t0 > t1 || t1 < 0) return false; const int ax = t0 >= 0 ? a0 : a1; t = t0 >= 0 ? t0 : t1; const double s = D[ax] > 0 ? -1 : 1; n = {ax == 0 ? s : 0, ax == 1 ? s : 0, ax == 2 ? s : 0}; return true;
}
/** Nearest thing along a line of fire. */
Hit Loose::shot(const V3& o, const V3& dir, double far1) {
	Hit best; best.t = far1; for (auto& it : all) {
		Thing& x = *it; const V3 a = x.p - o; const double s = a.dot(dir); if (s < -x.rad || s > far1 + x.rad || a.len2() - s * s > x.rad * x.rad) continue; const Q4 iq = x.q.inv(); const V3 lo = iq * (o - x.p), ld = iq * dir; double t0 = 0, t1 = best.t; const double L[3] = {lo.x, lo.y, lo.z}, D[3] = {ld.x, ld.y, ld.z}, H[3] = {x.h.x, x.h.y, x.h.z};
		for (int k = 0; k < 3; k++) { const double i = 1 / (D[k] != 0 ? D[k] : 1e-9), h = H[k] + 0.003, p = (-h - L[k]) * i, q = (h - L[k]) * i; t0 = std::max(t0, std::min(p, q)); t1 = std::min(t1, std::max(p, q)); } if (t0 > t1) continue;
		double t = 0; V3 n; if (exact && !x.dropped) { if (!exact(x, o, dir, best.t, t, n)) continue; } else { if (!boxHit(lo, ld, x.h, t, n)) continue; n = x.q * n; } if (t >= best.t) continue; if (n.dot(dir) > 0) n.neg(); best.yes = true; best.t = t; best.n = n; best.thing = x.id; best.thin = x.spec.thin; best.surface = skinOf(x.spec.k);
	}
	if (best.yes) best.p = o.with(dir, best.t); best.loose = true; return best;
}
/** A bullet through or into it. A light tin takes little of the bullet with it, a steel bottle takes all. */
void Loose::strike(const Hit& h, const V3& dir, double k) { Thing* q = find(h.thing); if (!q) return; Thing& x = *q; const double j = std::min(x.spec.thin ? 0.16 + x.m * 0.5 : 2.4, x.m * 5.5) * k * rand(0.75, 1.15); wake(x); x.impulse((dir * j).with(h.n, -j * 0.12) + V3(0, j * 0.16, 0), h.p); say(x, 2.4, 1.3); }
void Loose::blast(const V3& p, double k) {
	for (size_t i = 0; i < all.size(); i++) { Thing& x = *all[i]; V3 a = x.p - p; const double l = a.len(); if (l > 11 || (l > 2 && !g.world.clear(p, x.p))) continue; wake(x); a.div(l != 0 ? l : 1); a.y = std::abs(a.y) + 0.35; const double j = k * std::min(x.m * 9, 26 / (0.6 + l * l * 0.25)) * clamp(x.rad * 2.2, 0.3, 1.2); const V3 c = jitter(-1, 1, -1, 0.3, -1, 1); x.impulse(a.norm().mul(j), x.p + mulV(c, x.h)); }
	panes.blast(p);
}
double Loose::walk(const V3& pos, const V3& vel, double dt, double rp) {
	(void)dt; const double sp = hypot2(vel.x, vel.z); if (sp < 0.25) return 0; double drag = 0;
	for (size_t i = 0; i < all.size(); i++) {
		Thing& x = *all[i]; const double dx = x.p.x - pos.x, dz = x.p.z - pos.z, R = x.rad + rp + 0.08; if (dx * dx + dz * dz > R * R || x.p.y - x.rad > 1.1) continue; const double y = clamp(x.p.y, 0.08, 0.42); const V3 b = x.q * clampV(x.q.inv() * (V3(pos.x, y, pos.z) - x.p), x.h) + x.p; if (b.y > 0.9) continue; // the nearest part of it to the shin
		V3 n(b.x - pos.x, 0, b.z - pos.z); const double l = n.len(); if (l > rp + (x.on || !x.box ? 0 : 0.075)) continue; if (l < 0.02) n = normV({vel.x, 0, vel.z}); else n.div(l); const double into = vel.x * n.x + vel.z * n.z; if (into < 0.3) continue; if (!x.on && x.box && x.m > 3 && into < 0.6) continue; wake(x);
		const V3 t = x.speedAt(b); const double need = into * (x.m < 1.5 ? rand(1.05, 1.5) : 1) - t.dot(n); if (need > 0) { const double j = std::min(need / x.give(n, b), x.m * 0.9 + 0.5); V3 u = n * j; if (x.m < 1.5) u.y += j * rand(0.1, 0.45); x.impulse(u, b); if (need > 0.8) say(x, need * 0.8, 1); if (x.m > 2) drag = std::max(drag, clamp(x.m * 0.09, 0, 0.6)); } if (l < rp) { x.p.x += n.x * (rp - l) * 0.35; x.p.z += n.z * (rp - l) * 0.35; }
	} return drag;
}
void Loose::fall(const Ragdoll& r) {
	if (r.done) return; for (size_t k = 0; k < all.size(); k++) { Thing& x = *all[k]; if (std::abs(x.p.x - r.p[0].x) > 1.8 || std::abs(x.p.z - r.p[0].z) > 1.8) continue; for (size_t i = 0; i < std::size(r.p); i++) { const V3 a = (r.p[i] - r.o[i]) * 90; const double v = a.len(); if (v < 0.9) continue; const V3 b = x.q.inv() * (r.p[i] - x.p), c = clampV(b, x.h); if (b.dist(c) > 0.13) continue; const V3 at = x.q * c + x.p; wake(x); const double j = std::min(x.m * 1.6, 1.4) * std::min(1.0, v * 0.5); x.impulse(a * (j / v), at); } }
}
void Loose::sweep(Leaf& L) {
	if (std::abs(L.om) < 0.3) return; for (size_t i = 0; i < all.size(); i++) { Thing& x = *all[i]; const double dx = x.p.x - L.x, dy = -x.p.z - L.y; if (dx * dx + dy * dy > (L.w + x.rad) * (L.w + x.rad) || x.p.y > 2 || x.m > 9) continue; const double u = dx * L.c + dy * L.s, w = -dx * L.s + dy * L.c - L.vc, s = L.om * L.S > 0 ? 1 : -1, R = std::min(x.rad, 0.16) + Doors::T; if (u < 0.05 || u > L.w || w * s < -0.05 || w * s > R) continue; wake(x); const double k = std::abs(L.om) * u * 1.1; const V3 a(-L.s * s, 0, -L.c * s); const double have = x.v.dot(a); if (have < k) x.v.addK(a, k - have); x.p.addK(a, std::min(0.03, R - w * s)); L.om *= 1 - clamp(x.m * 0.02, 0, 0.15); }
}
void Loose::say(Thing& x, double v, double k) { if (now - x.said < 0.07) return; x.said = now; const Noise S = noiseOf(x.spec.k); g.audio.play(S.s, {.gain = clamp(v * 0.42, 0.06, 1.1) * S.gain * k, .pos = x.p, .wet = 0.7, .rate = S.rate * clamp(1.25 - std::log10(1 + x.m) * 0.45, 0.6, 1.3)}); }

// ------------------------------------------------------------------ how they move
void Loose::update(double dt) {
	now += dt; panes.update(dt); if (awake.empty()) return; const int N = (int)clamp(std::ceil(dt * 110), 1, 5); const double h = dt / N; for (Thing* x : awake) { x->felt = 0; x->known = true; }
	for (int k = 0; k < N; k++) for (size_t i = 0; i < awake.size(); i++) { Thing& x = *awake[i]; step(x, h); x.felt += x.touch; }
	for (size_t i = 0; i < awake.size(); i++) {
		Thing& x = *awake[i]; const bool felt = x.known && x.felt; x.age += dt; const double lazy = 1 + std::min(3.0, x.age * 0.6); const bool quiet = x.v.len2() < 0.006 * lazy && x.w.len2() < 0.09 * lazy; x.still = quiet && felt ? x.still + dt : 0;
		// Something flat rattles on its corners without going anywhere. What stays in one place that long has come to rest.
		if (x.rp.dist(x.p) > 0.004 * lazy || x.rq.angleTo(x.q) > 0.07 * lazy) { x.rp = x.p; x.rq = x.q; x.same = x.held = 0; } else { x.same += dt; if (felt) x.held += dt; if (x.same > 0.4 && x.held > 0.1) x.still = 9; }
		if (x.p.y < -3) { x.still = 9; x.p.y = -3; }
		if (x.slip > 0.35 && x.m > 2 && felt && (x.slid -= dt) < 0) { x.slid = 0.16; g.audio.play("scrape", {.gain = clamp(x.slip * 0.22, 0.05, 0.4), .pos = x.p, .wet = 0.7, .rate = rand(0.85, 1.15) * (std::string(x.spec.k) == "steel" ? 1.3 : 0.9)}); }
	}
	awake.erase(std::remove_if(awake.begin(), awake.end(), [](Thing* x) { if (x->still < 0.35) return false; x->on = false; x->v = x->w = V3(); return true; }), awake.end());
}
void Loose::step(Thing& x, double h) {
	x.v.y -= 9.8 * h; x.v.mul(std::exp(-h * (x.m < 0.15 ? 0.5 : 0.12))); x.w.mul(std::exp(-h * 0.7)); const double v = x.v.len(); if (v > 14) x.v.mul(14 / v); x.pp = x.p; x.p.addK(x.v, h); const double w = x.w.len(); if (w > 1e-4) x.q = (Q4::axis(x.w * (1 / w), w * h) * x.q).norm(); x.touch = 0; x.slip = 0;
	// The middle may not pass through anything, then no corner may stick into anything.
	{ V3 a = x.p - x.pp; const double l = a.len(); if (l > 1e-4) { const Hit H = g.host.ray(x.pp, a.div(l), l + 0.01); if (H.yes) { x.p = H.p.with(H.n, 0.012); contact(x, H.p, H.n, 0, nullptr); } } }
	double push = 0; V3 pn; for (size_t i = 0; i < x.pts.size(); i++) {
		const V3 p = x.at[i] = x.q * x.pts[i] + x.p; bool yes = false; V3 N; double deep = 0; if (p.y < 0.001) { yes = true; N = {0, 1, 0}; deep = 0.001 - p.y; }
		if (x.near1) { V3 t = p - x.p; const double L = t.len(); t.div(L); const Hit H = g.host.ray(x.p, t, L); if (H.yes && H.n.dot(t) < -0.05) { const double D = (L - H.t) * -H.n.dot(t); if (D > deep) { deep = D; N = H.n; yes = true; } } }
		if (yes) { contact(x, p, N, deep, nullptr); if (deep > push) { push = deep; pn = N; } }
	}
	if (push > 0) x.p.addK(pn, std::max(0.0, push - 0.001) * 0.5);
	if (x.touch && x.w.len2() < 16 && x.v.len2() < 0.0625) { x.w.mul(std::exp(-h * 14)); x.v.mul(std::exp(-h * 5)); } // the last bit of wobble goes into the floor
	// Only look for walls and tables when there are some within reach. The boxes know, roughly.
	if (!x.looked || x.look.dist2(x.p) > 0.04) { x.looked = true; x.look = x.p; x.near1 = g.world.nearSolid(x.p, x.rad + 0.32); }
	for (size_t i = 0; i < all.size(); i++) { Thing& y = *all[i]; const double R = y.rad + x.rad; if (&y != &x && R > std::abs(y.p.x - x.p.x) && y.p.dist2(x.p) < R * R) meet(x, y); }
}
/** One corner against one surface, `y` when that surface is another loose thing. */
void Loose::contact(Thing& x, const V3& p, const V3& N, double deep, Thing* y) {
	x.touch++; V3 u = x.speedAt(p); if (y) u.sub(y->speedAt(p)); const double vn = u.dot(N), rest = vn < -0.7 ? x.spec.e : 0, bias = std::min(1.2, std::max(0.0, deep - 0.002) * 12); if (vn < -0.45) say(x, -vn); if (vn >= bias) return;
	const double kn = x.give(N, p) + (y && y->on ? y->give(N, p) : 0), jn = std::max(0.0, (-(1 + rest) * vn + bias) / kn / (x.touch > 2 ? 1.5 : 1)); V3 tang = u.with(N, -vn), J = N * jn; const double vt = tang.len(); x.slip = std::max(x.slip, vt);
	if (vt > 1e-4) { tang.div(vt); const double jt = std::min(vt / (x.give(tang, p) + (y && y->on ? y->give(tang, p) : 0)), x.spec.mu * jn); J.addK(tang, -jt); } x.impulse(J, p); if (y) { if (!y->on && jn > y->m * 0.14) wake(*y); if (y->on) y->impulse(-J, p); }
}
void Loose::meet(Thing& x, Thing& y) {
	const Q4 iq = y.q.inv(); for (size_t i = 0; i < x.at.size(); i++) { const V3 P = x.at[i], b = iq * (P - y.p); const double ex = y.h.x - std::abs(b.x), ey = y.h.y - std::abs(b.y), ez = y.h.z - std::abs(b.z); if (ex < 0 || ey < 0 || ez < 0) continue; const double m = std::min({ex, ey, ez}); auto s = [](double a) { return a < 0 ? -1.0 : 1.0; }; const V3 N = y.q * (m == ex ? V3(s(b.x), 0, 0) : m == ey ? V3(0, s(b.y), 0) : V3(0, 0, s(b.z))); contact(x, P, N, std::min(m, 0.05), &y); x.p.addK(N, std::min(m, 0.03) * 0.25); }
}

// ------------------------------------------------------------------ glass
Panes::Panes(Game& game, const Json& L) : g(game) {
	for (const Json& J : L["panes"].list) { Pane p; p.lo = {1e9, 1e9, 1e9}; p.hi = {-1e9, -1e9, -1e9}; const auto& a = J["t"].list; for (size_t i = 0; i + 8 < a.size(); i += 9) { Tri T; for (size_t k = 0; k < 3; k++) { const V3 v(a[i + k * 3].n(), a[i + k * 3 + 1].n(), a[i + k * 3 + 2].n()); T[k] = v; p.lo = {std::min(p.lo.x, v.x), std::min(p.lo.y, v.y), std::min(p.lo.z, v.z)}; p.hi = {std::max(p.hi.x, v.x), std::max(p.hi.y, v.y), std::max(p.hi.z, v.z)}; } p.t.push_back(T); } p.alongX = p.hi.x - p.lo.x < p.hi.z - p.lo.z; p.at = p.alongX ? p.lo.x : p.lo.z; p.whole = p.t.size() == 2; list.push_back(std::move(p)); }
	reset();
}
void Panes::reset() { for (Pane& p : list) { p.gone = false; p.holes = 0; p.mark = -1; } bits.clear(); stay.clear(); bi = 0; live = false; changed++; for (Mark& m : marks) m.on = false; }
static bool inside(const V3& p, const std::array<V3, 3>& T) { const V3 a = T[2] - T[0], b = T[1] - T[0], c = p - T[0]; const double d00 = a.dot(a), d01 = a.dot(b), d02 = a.dot(c), d11 = b.dot(b), d12 = b.dot(c), den = d00 * d11 - d01 * d01; if (den == 0) return false; const double u = (d11 * d02 - d01 * d12) / den, v = (d00 * d12 - d01 * d02) / den; return 1 - u - v >= 0 && v >= 0 && u >= 0; }
/** Panes on the way of a bullet, up to whatever stops it. */
void Panes::cross(const V3& o, const V3& dir, double far1) {
	for (Pane& p : list) {
		const double D = p.alongX ? dir.x : dir.z; if (p.gone || std::abs(D) < 1e-4) continue; const double s = (p.at - (p.alongX ? o.x : o.z)) / D; if (s < 0.02 || s > far1) continue; const double y = o.y + dir.y * s, w = p.alongX ? o.z + dir.z * s : o.x + dir.x * s, w0 = p.alongX ? p.lo.z : p.lo.x, w1 = p.alongX ? p.hi.z : p.hi.x; if (y < p.lo.y || y > p.hi.y || w < w0 || w > w1) continue;
		const V3 at = p.alongX ? V3(p.at, y, w) : V3(w, y, p.at); if (!p.whole) { bool in = false; for (const Tri& T : p.t) in = in || inside(at, T); if (!in) continue; } hit(p, at, dir);
	}
}
void Panes::hit(Pane& p, const V3& at, const V3& dir, bool force) {
	if (p.whole && !force && !p.holes && rnd() < 0.42) { // a clean hole
		p.holes++; Mark& m = marks[wi % MARKS]; for (Pane& q : list) if (q.mark == wi % MARKS) q.mark = -1; p.mark = wi++ % MARKS; m.s = rand(0.34, 0.62); m.roll = rand(6.28); m.on = true; m.alongX = p.alongX; m.p = at; if (p.alongX) m.p.x -= sign(dir.x) * 0.004; else m.p.z -= sign(dir.z) * 0.004; g.audio.play("smash", {.gain = 0.35, .pos = at, .wet = 0.9, .rate = 1.5}); g.audio.play("glass", {.gain = 0.4, .pos = at, .wet = 0.8});
		for (int i = 0; i < 5; i++) { const V3 v = jitter(-1, 1, -0.6, 1, -1, 1).addK(dir, -1.2); const double s = rand(0.006, 0.012), l = rand(0.2, 0.5); g.fx.puff(at, v, {.size = s, .grow = 0, .life = l, .a = 0.8, .drag = 1, .lift = -9}); } return;
	}
	p.gone = true; changed++; if (p.mark >= 0) { marks[p.mark].on = false; p.mark = -1; }
	g.audio.play("smash", {.gain = p.whole ? 1.0 : 0.5, .pos = at, .wet = 1.1, .rate = rand(0.9, 1.15), .carry = 1.6}); if (!p.whole) { for (const Tri& T : p.t) send(T, at, dir); return; }
	// Long cracks run from the hole to the frame, and one ring round it. The middle falls out, some of the rim holds on.
	struct P2 { double x, y; }; const double x0 = p.alongX ? p.lo.z : p.lo.x, x1 = p.alongX ? p.hi.z : p.hi.x, y0 = p.lo.y, y1 = p.hi.y, cx = p.alongX ? at.z : at.x, cy = at.y; constexpr int n0 = 13; P2 rim[n0], ring[n0]; auto pt = [&](const P2& a) { return p.alongX ? V3(p.at, a.y, a.x) : V3(a.x, a.y, p.at); };
	for (int i = 0; i < n0; i++) { const double an = (i + rand(-0.32, 0.32)) / n0 * 6.283, dx = std::cos(an), dy = std::sin(an), k = std::min(dx > 0 ? (x1 - cx) / dx : dx < 0 ? (x0 - cx) / dx : 9, dy > 0 ? (y1 - cy) / dy : dy < 0 ? (y0 - cy) / dy : 9); rim[i] = {cx + dx * k, cy + dy * k}; const double m = rand(0.3, 0.82); ring[i] = {cx + dx * k * m, cy + dy * k * m}; }
	for (int i = 0; i < n0; i++) {
		const int j = (i + 1) % n0; const V3 A = pt(ring[i]), B = pt(ring[j]), C = pt(rim[j]), D = pt(rim[i]); send({pt({cx, cy}), A, B}, at, dir); const bool keep = rnd() < 0.52; auto put = [&](const Tri& T) { if (keep) hang(T); else send(T, at, dir); }; put({A, B, C}); put({A, C, D});
		for (const P2& c : {P2{x0, y0}, P2{x1, y0}, P2{x1, y1}, P2{x0, y1}}) if ((std::abs(rim[i].x - c.x) < 1e-4 && std::abs(rim[j].y - c.y) < 1e-4) || (std::abs(rim[j].x - c.x) < 1e-4 && std::abs(rim[i].y - c.y) < 1e-4)) { put({D, C, pt(c)}); break; }
	}
}
void Panes::send(const Tri& T, const V3& at, const V3& dir) {
	Bit o; o.p = (V3() + T[0] + T[1] + T[2]) * (1.0 / 3); const double k = std::exp(-o.p.dist(at) * 5), side = rnd() < 0.7 ? 1 : -1; o.v = jitter(-0.3, 0.3, -0.4, 0.5, -0.3, 0.3); { const double a = rand(0.2, 1.1), b = rand(0.5, 2.4); o.v.addK(dir, side * a + side * k * b); } o.ax = jitter(-1, 1, -1, 1, -1, 1).norm(); o.w = rand(2, 11); for (size_t i = 0; i < 3; i++) o.t[i] = T[i] - o.p; o.wait = rnd() < 0.35 ? rand(0.02, 0.5) * (1 - k) : 0; o.on = true;
	const size_t i = (size_t)(bi++ % FLY); if (i < bits.size()) bits[i] = o; else bits.push_back(o); live = true;
}
void Panes::blast(const V3& p) { for (Pane& x : list) { if (x.gone) continue; const V3 at = (x.lo + x.hi) * 0.5; const double l = at.dist(p); if (l > 14 || rnd() < l / 18) continue; if (!g.world.clear(p, lerpV(at, p, 0.3 / std::max(l, 0.4)))) continue; hit(x, at, normV(at - p), true); } }
void Panes::update(double dt) {
	if (!live) return; bool any = false; for (Bit& o : bits) {
		if (!o.on) continue; any = true; if (o.wait > 0) { o.wait -= dt; continue; } o.v.y -= 9.8 * dt; o.v.mul(std::exp(-dt * 0.35)); const double l = o.v.len() * dt; Hit H; if (l > 1e-4) H = g.host.ray(o.p, normV(o.v), l + 0.004); if (!H.yes && o.p.y + o.v.y * dt < 0.004) { H.yes = true; H.p = {o.p.x, 0.004, o.p.z}; H.n = {0, 1, 0}; }
		if (H.yes) {
			const V3 N = H.n; const double hard = -o.v.dot(N); o.p = H.p.with(N, 0.004);
			if (tips && N.y > 0.6 && o.p.y > 0.05) { // on a window bar or the edge of a table: with too little under it, it tips over the side
				static const V3 WAY[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}}; bool bare[4]; int n = 0; for (int k = 0; k < 4; k++) n += bare[k] = !g.host.ray(o.p + WAY[k] * 0.055 + V3(0, 0.03, 0), {0, -1, 0}, 0.08).yes;
				if (n >= 2) { int k = (int)(rnd() * 4) % 4; while (!bare[k]) k = (k + 1) % 4; const V3 d = WAY[k]; o.p.addK(d, 0.015); o.v = d * rand(0.4, 0.9) + V3(0, rand(0.1, 0.35), 0); o.ax = V3(0, 1, 0).cross(d); o.w = rand(4, 11); if (rnd() < 0.3) g.audio.play("glass", {.gain = 0.12, .pos = o.p, .wet = 0.8, .rate = rand(1.0, 1.4)}); continue; }
			} if (hard > 1.2 && rnd() < 0.3) g.audio.play("glass", {.gain = clamp(hard * 0.07, 0.05, 0.4), .pos = o.p, .wet = 0.8, .rate = rand(0.85, 1.3)}); o.v.addK(N, hard * 1.18).mul(0.45); o.w *= 0.4; o.n++;
			if (N.y > 0.6) { const V3 f = o.q * normV((o.t[1] - o.t[0]).cross(o.t[2] - o.t[0])); o.q = Q4::between(f, {0, f.y < 0 ? -1.0 : 1.0, 0}) * o.q; if (hard < 0.9 || o.n > 4) o.on = false; }
		} else { o.p.addK(o.v, dt); o.q = Q4::axis(o.ax, o.w * dt) * o.q; }
		if (o.p.y < -4) o.on = false;
	} live = any;
}

// ------------------------------------------------------------------ paper
static const double LIE[8][2] = {{6.4, 12.4}, {6.2, 20.8}, {14.6, 8.8}, {16.9, 21.4}, {20.6, 15.2}, {9.4, 29.4}, {16.8, 30.4}, {17.4, 38.4}}; // east, north: places where nothing else stands
Papers::Papers(Game& game, int count) : g(game) {
	t = rand(100); for (int i = 0; i < count && i < 8; i++) {
		Sheet s; const double a = rand(0.004, 0.02), b = rand(0.003, 0.016), f = rand(6.28), k = rand(-0.4, 0.4); for (int j = 0; j < NX * NZ; j++) { const double u = (j % NX) * 0.042 - 0.105, w = (j / NX) * 0.0495 - 0.1485, at = u * std::cos(k) + w * std::sin(k); s.pt[j] = {u, 0.003 + a * (0.5 + 0.5 * std::sin(at * 26 + f)) + b * (w / 0.148) * (w / 0.148) * (i % 2 ? 1 : w > 0 ? 1.8 : 0.1), w}; }
		s.p = s.home = {LIE[i][0], 0.002, -LIE[i][1]}; s.q = Q4::yxz(0, rand(6.28), 0); s.k = rand(6.28); list.push_back(s);
	}
}
/** Moving air: from a muzzle, or from somebody running past. */
void Papers::push(const V3& from, double reach, double speed) { for (Sheet& s : list) { const V3 d = s.p - from; const double l = d.len(); if (l > reach) continue; const double k = speed * (1 - l / reach); s.v.x += d.x / (l + 0.2) * k; s.v.z += d.z / (l + 0.2) * k; s.v.y += k * rand(0.35, 0.8); lift(s, k); } }
void Papers::lift(Sheet& s, double k) { if (s.down) s.age = 0; s.down = false; s.w = jitter(-1, 1, -0.6, 0.6, -1, 1) * (2 + k * 2.2); }
void Papers::update(double dt) {
	t += dt; const double gust = std::max(0.0, std::sin(t * 0.31) * std::sin(t * 0.127 + 1.3) * 1.5 - 0.72) * (0.7 + 0.3 * std::sin(t * 3.7));
	auto pass = [&](const V3& pos, const V3& v) { const double sp = hypot2(v.x, v.z); if (sp > 2.6) for (Sheet& s : list) if (s.down) { const double dx = s.p.x - pos.x, dz = s.p.z - pos.z; if (dx * dx + dz * dz < 0.36) { const double a = rand(0.25, 0.5), b = rand(0.25, 0.7), c = rand(0.25, 0.5); s.v = {v.x * a, b, v.z * c}; lift(s, sp * 0.3); } } };
	if (g.me) pass(g.me->pos, g.me->vel); for (Person* b : g.crowd) pass(b->pos, b->vel);
	for (Sheet& s : list) {
		if (s.down) {
			if (gust > 0.12 && rnd() < dt * 1.6 * gust) { const double a = std::atan2(s.home.z - s.p.z, s.home.x - s.p.x), far1 = clamp(s.p.dist(s.home) / 2.5, 0, 1), th = far1 > 0.5 ? a + rand(-0.6, 0.6) : rand(6.28); s.v = V3(std::cos(th), 0, std::sin(th)) * rand(0.3, 0.9); s.v.y = rnd() < 0.4 ? rand(0.3, 0.6) : 0.05; lift(s, s.v.y); }
			continue;
		}
		// A sheet falls slowly, slips sideways as it tilts and never lands where you expect.
		s.age += dt; s.v.y = std::max(s.v.y - 9.8 * dt * (s.v.y > 0 ? 0.22 : 0.35), -0.85); const double dr = std::exp(-dt * 2.4); s.v.x *= dr; s.v.z *= dr; const V3 up = s.q * UP; s.v.x += up.x * 2.4 * dt; s.v.z += up.z * 2.4 * dt; s.p.addK(s.v, dt);
		const double a = s.w.len(); if (a > 0.01) s.q = Q4::axis(s.w * (1 / a), a * dt) * s.q; s.w.mul(std::exp(-dt * 1.6)); s.w.x += std::sin(t * 9 + s.k) * 14 * dt; s.w.z += std::cos(t * 7.6 + s.k) * 14 * dt;
		if (s.p.y < 0.03 && s.v.y <= 0) { // flat again: slide to a stop
			s.p.y = std::max(0.002, s.p.y - dt * 0.4); s.v.y = 0; const double fr = std::exp(-dt * 7); s.v.x *= fr; s.v.z *= fr; const Q4 flat = Q4::axis(UP, eulerYXZ(s.q).y); s.q.slerp(flat, 1 - std::exp(-dt * 14)); s.w.mul(fr);
			if (hypot2(s.v.x, s.v.z) < 0.03 && s.q.angleTo(flat) < 0.03) { s.q = flat; s.p.y = 0.002; s.down = true; s.v = V3(); }
		}
		g.world.resolve(s.p, 0.16, 0, 0.3);
	}
}
} // namespace hw
