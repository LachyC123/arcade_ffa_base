// Doors (doors.js). Sheet steel leaves on tired hinges, latches long broken, so they swing both ways. Nobody presses a key for them:
// whoever walks at one puts a hand on it, whoever runs at one goes through it shoulder first, and it goes on swinging, creaking and
// banging behind them. What is behind a closed one cannot be seen, is heard dully, and can be shot through.
// Angles are in the map plane (x east, y north), anticlockwise. On the leaf `u` runs from the hinge to the handle and `v` is across it.
#pragma once
#include "HwGame.h"
namespace hw {
struct Leaf {
	std::string zone, mesh; double x = 0, y = 0, w = 1, h = 2, vc = 0, C = 0, was = 0, S = 1, hi = 0, lo = 0, f = 0, om = 0, c = 1, s = 0, creak = 0, voice = 1, pitch = 1, said = -9, wedge = 0, hit = -9, press = 0, free = 0, f0 = 0, turned = 0; bool shut = false; Person* by = nullptr; Box* box = nullptr; int id = 0;
	/** Which way the leaf stands now, for the picture: turn about the upright axis at the hinge. */
	double angle() const { return C + S * f; }
};
class Doors {
public:
	std::vector<std::unique_ptr<Leaf>> all; static constexpr double T = 0.0235, D2R = PI / 180;
	struct Through { Leaf* L; double t; int side; double u, h, u2, h2; };
	Doors(Game& game, const Json& L) : g(game), w(game.world) {
		std::vector<Box*> old; for (auto& d : L["doors"].list) {
			auto o = std::make_unique<Leaf>(); o->id = (int)all.size(); o->zone = d["zone"].str; o->mesh = d["mesh"].str; o->x = d["hinge"][0].n(); o->y = d["hinge"][1].n(); o->w = d["w"].n(); o->h = d["h"].n(); o->vc = d["mid"].n(); o->C = d["shut_deg"].n() * D2R; o->was = d["open_deg"].n() * D2R; o->S = sign(o->was);
			double an = o->C + o->was, mx = o->x + std::cos(an) * o->w / 2, my = o->y + std::sin(an) * o->w / 2; Box* b = nullptr; for (Box* k : w.boxes) if (std::min(k->hx, k->hy) < 0.06 && k->z1 > 1.9 && k->z1 < 2.6 && hypot2(k->x - mx, k->y - my) < 0.16) { b = k; break; } if (b) w.unbox(b); old.push_back(b); all.push_back(std::move(o)); } // the level still counts it as a wall where it stood
		auto& N = w.nav; for (Box* o : old) { if (!o) continue; for (int j = 0; j < N.ny; j++) for (int i = 0; i < N.nx; i++) { size_t k = (size_t)(j * N.nx + i); double x = N.x0 + (i + 0.5) * N.c, y = N.y0 + (j + 0.5) * N.c, dx = x - o->x, dy = y - o->y; if (N.g[k] || std::abs(dx * o->c + dy * o->s) > o->hx + 0.5 || std::abs(-dx * o->s + dy * o->c) > o->hy + 0.5) continue; if (!w.nearSolid({x, 0.9, -y}, 0.31)) N.g[k] = 1; } } w.nearWalls(); // people can walk where a leaf used to stand for good
		for (auto& p : all) { Leaf& o = *p; o.box = w.addFree(0, 0, o.w / 2, T + 0.004, 1, 0, 0.01, o.h); double C = std::cos(o.C), Q = std::sin(o.C); auto post = [&](double u0, double u1, double z0, double z1) { w.addFree(o.x + C * (u0 + u1) / 2, o.y + Q * (u0 + u1) / 2, (u1 - u0) / 2, 0.03, C, Q, z0, z1); }; post(-0.09, 0.004, 0, o.h + 0.1); post(o.w - 0.004, o.w + 0.09, 0, o.h + 0.1); post(-0.09, o.w + 0.09, o.h - 0.01, o.h + 0.17); // nobody sees through the frame either
			o.voice = rand(0.35, 1); o.pitch = rand(0.88, 1.1); o.hi = std::max(std::abs(o.was / D2R), sweep(o, 1, 140)) * D2R; o.lo = -sweep(o, -1, 84) * D2R; }
		reset();
	}
	/** Nobody remembers how they left them: some shut, some ajar, some wide open. */
	void reset() { for (auto& p : all) { Leaf& L = *p; double r = rnd(); L.om = 0; L.by = nullptr; L.wedge = 0; L.shut = r < 0.38; L.f = L.shut ? 0 : r < 0.72 ? rand(9, 42) * D2R : L.hi * rand(0.72, 0.98); place(L, true); } }
	Leaf& set(size_t i, double deg) { Leaf& L = *all[i]; L.f = deg * D2R; L.om = 0; L.shut = std::abs(deg) < 0.5; place(L, true); return L; }
	/** World point and outward normal at (u, height) on one side of the leaf. */
	V3 point(const Leaf& L, double u, double h, double side, V3* n = nullptr) const { double v = L.vc + side * T; if (n) n->set(-L.s * side, 0, -L.c * side); return {L.x + L.c * u - L.s * v, h, -(L.y + L.s * u + L.c * v)}; }
	/**
	 * Somebody moves: hand first, then the body. Changes where they stand, and returns how much the door holds them up.
	 */
	double walk(Person& me, double dt, double r) {
		V3 &p = me.pos, &v = me.vel; double sp = hypot2(v.x, v.z), slow = 0; bool held = false; Palm& pm = me.palm;
		for (auto& q : all) {
			Leaf& L = *q; double dx = p.x - L.x, dy = -p.z - L.y; if (dx * dx + dy * dy > (L.w + 1.1) * (L.w + 1.1)) continue; if (me.past == &L) { if (g.time < me.pastT) continue; me.past = nullptr; }
			double u = dx * L.c + dy * L.s, w0 = -dx * L.s + dy * L.c - L.vc, vu = v.x * L.c - v.z * L.s, vw = -v.x * L.s - v.z * L.c, side = w0 >= 0 ? 1 : -1, gap = std::abs(w0), into = -vw * side;
			// --- the hand: goes on when the way ahead meets the leaf within reach, and keeps the leaf at arm's length
			double uh = u + vu / std::max(into, 0.05) * std::max(0.0, gap - 0.25); bool ahead = into > 0.22 && into > sp * 0.42 && uh > 0.20 && uh < L.w + 0.02 && u > -0.25 && gap < 0.74, rush = sp > 2.55 && into > 2.1, end = stopped(L, side); if (into > 0.3 && gap < 1.05 && uh > 0.05 && uh < L.w + 0.05) me.tuckT = g.time; // arms in, before the muzzle meets it
			if (rush && ahead && !end && gap < r + T + 0.07 && !(L.hit > g.time) && (L.shut || L.om * L.S * -side < 2)) { // no hands: a shoulder, and all the weight behind it
				L.hit = g.time + 0.7; bool was = L.shut || std::abs(L.f) < 0.12; if (L.shut) unlatch(L, true); L.om = -side * L.S * rand(5.6, 7.6) * clamp(into / 3.4, 0.7, 1.25) / std::max(0.75, uh); L.by = &me; double k = clamp(into / 4, 0.55, 1.1); V3 at = point(L, clamp(uh, 0.2, L.w - 0.1), 1.3, side);
				g.audio.play("doorbash", {.gain = 1.5 * k, .pos = at, .wet = 0.9, .carry = 1.3}); dust(L, was ? k : k * 0.4); g.noise(at, 20, "step", &me); me.atDoor(L, "bash", k); v.x *= 0.46; v.z *= 0.46; slow = std::max(slow, 0.5);
			} else if (ahead && !rush && !end && !(L.hit > g.time)) {
				held = true; double want = clamp(uh + 0.13 * side, 0.30, L.w - 0.10); if (pm.L != &L || !pm.on) { if (gap < 0.70) { bool fresh = pm.L != &L || !(g.time - pm.t < 0.6); pm.L = &L; pm.on = true; pm.u = want; pm.side = side; pm.t = g.time; me.atDoor(L, "hand", clamp(into / 2, 0.3, 1)); if (fresh && gap < 0.66) { g.audio.play("doorpush", {.gain = clamp(0.35 + into * 0.35, 0.4, 1), .pos = point(L, want, 1.2, side), .wet = 0.5}); g.noise(p, 4, "step", &me); } } } else { pm.u += (want - pm.u) * (1 - std::exp(-dt * 2.2)); pm.t = g.time; }
				double close = 0.53 - gap; if (close > -0.06) { L.by = &me; double goal = -side * L.S * clamp(into * (1.05 + clamp(close, 0, 0.3) * 4) / std::max(0.42, uh), 0.4, 4.2); if (L.shut) { L.press += dt; if (L.press > 0.10) { L.press = 0; unlatch(L); } } else if (goal > 0 ? L.om < goal : L.om > goal) L.om += clamp(goal - L.om, -26 * dt, 26 * dt); slow = std::max(slow, L.shut ? 0.8 : 0.20 + 0.14 * clamp(close * 5, 0, 1)); }
			}
			// --- the body: a leaf cannot stand inside anybody
			double cu = clamp(u, 0, L.w), eu = u - cu, d = hypot2(eu, w0), pen = r + T - d; if (pen <= 0) continue; double nu = d > 1e-4 ? eu / d : 0, nw = d > 1e-4 ? w0 / d : 1, lever = std::max(cu, 0.05) * std::abs(nw), towards = -(vu * nu + vw * nw), left = pen;
			if (lever > 0.12 && (towards > 0.05 || std::abs(L.om) < 0.3) && !body(L, -sign(nw))) { double d1 = -sign(nw) * std::min(pen / lever, 5 * dt), k = turn(L, d1), done = std::abs(d1) * k * lever; left = pen - done; if (done > 1e-4 && !stopped(L, side)) { L.by = &me; double om = -sign(nw) * L.S * clamp(towards / lever, 0, 3.4); if (std::abs(om) > std::abs(L.om) || om * L.om < 0) L.om = om; slow = std::max(slow, 0.25); } }
			else if (L.om * L.S * nw > 0.4) { me.atDoor(L, "struck", clamp(std::abs(L.om) * cu / 4, 0, 1)); L.om *= -0.22; } // it swings into somebody
			if (left > 1e-4) { p.x += (nu * L.c - nw * L.s) * left; p.z -= (nu * L.s + nw * L.c) * left; }
			if (sp > 0.5 && me.speed < 0.16) { if ((me.wedged += dt) > 0.9) { me.wedged = 0; me.past = &L; me.pastT = g.time + 1.3; } } else me.wedged = 0; // wedged between a door and something else for too long: let them out rather than trap them
		}
		if (pm.on && !held) { pm.on = false; pm.off = g.time; } return slow;
	}
	/** Every leaf a line of fire goes through, nearest first. */
	std::vector<Through> shot(const V3& o, const V3& d, double reach) const {
		std::vector<Through> out; for (auto& q : all) { Leaf& L = *q;
			double x = o.x - L.x, y = -o.z - L.y, u0 = x * L.c + y * L.s, w0 = -x * L.s + y * L.c - L.vc, du = d.x * L.c - d.z * L.s, dw = -d.x * L.s - d.z * L.c; if (std::abs(dw) < 1e-3) continue; int side = dw < 0 ? 1 : -1; double t = (side * T - w0) / dw, t2 = (-side * T - w0) / dw; if (t < 0.02 || t > reach) continue; double u = u0 + du * t, h = o.y + d.y * t; if (u < 0.01 || u > L.w - 0.005 || h < 0.02 || h > L.h) continue; out.push_back({&L, t, side, u, h, u0 + du * t2, o.y + d.y * t2});
		} std::stable_sort(out.begin(), out.end(), [](const Through& a, const Through& b) { return a.t < b.t; }); return out;
	}
	/** In through one sheet, out through the other, and the leaf shivers. */
	void strike(const Through& s, const V3& d, const V3& cam) {
		Leaf& L = *s.L; V3 n, p = point(L, s.u, s.h, s.side, &n), e = point(L, s.u2, s.h2, -s.side); hole(L, s.u, s.h, s.side, rand(0.050, 0.066)); hole(L, s.u2, s.h2, -s.side, rand(0.064, 0.092));
		Hit h; h.yes = h.loose = true; h.p = p; h.n = n; h.surface = "steel"; g.fx.impact(h, d, &cam); g.audio.play("hollow", {.gain = 1.1, .pos = p, .wet = 0.9, .rate = rand(0.55, 0.68), .carry = 1.2}); if (!L.shut) g.audio.play("doorcreak", {.gain = 0.25 * L.voice, .pos = p, .wet = 0.5, .delay = 0.05, .rate = 1.2});
		for (int i = 0; i < 7; i++) { V3 v = d * rand(0.8, 5); v.add(V3{rand(-0.9, 0.9), rand(-0.7, 0.9), rand(-0.9, 0.9)}); g.fx.puff(e.with(n, -0.015), v, {.size = rand(0.02, 0.05), .grow = rand(0.2, 0.6), .life = rand(0.35, 1.1), .a = rand(0.12, 0.3), .c = {0.42, 0.44, 0.40}, .drag = 5}); }
		for (int i = 0; i < 4; i++) { V3 v = d * rand(1, 5); v.add(V3{rand(-1.2, 1.2), rand(-0.4, 1.4), rand(-1.2, 1.2)}); g.fx.bit(e.with(n, -0.02), v, 24, rand(0.25, 0.6)); } if (!L.shut) L.om += -s.side * L.S * rand(0.28, 0.42) * s.u;
	}
	/** One pellet of a load. The first through a leaf is heard and seen; the rest leave their holes and add their push. */
	void pepper(const Through& s, const V3& d, const V3& cam, double share, bool next) {
		Leaf& L = *s.L; V3 n, p = point(L, s.u, s.h, s.side, &n), e = point(L, s.u2, s.h2, -s.side); g.fx.doorHole(L.id, s.u, s.h, s.side, rand(0.034, 0.044), rand(6.28), true); g.fx.doorHole(L.id, s.u2, s.h2, -s.side, rand(0.042, 0.062), rand(6.28), true); if (!L.shut) L.om += -s.side * L.S * rand(0.28, 0.42) * share * s.u;
		for (int i = 0; i < 2; i++) { V3 v = d * rand(1, 6); v.add(V3{rand(-1.0, 1.0), rand(-0.7, 1.0), rand(-1.0, 1.0)}); g.fx.puff(e.with(n, -0.015), v, {.size = rand(0.02, 0.05), .grow = rand(0.2, 0.6), .life = rand(0.35, 1.1), .a = rand(0.12, 0.3), .c = {0.42, 0.44, 0.40}, .drag = 5}); } { V3 v = d * rand(1, 5); v.add(V3{rand(-1.2, 1.2), rand(-0.4, 1.4), rand(-1.2, 1.2)}); g.fx.bit(e.with(n, -0.02), v, 24, rand(0.25, 0.6)); } if (next) return;
		Hit h; h.yes = h.loose = true; h.p = p; h.n = n; h.surface = "steel"; g.fx.impact(h, d, &cam); g.audio.play("hollow", {.gain = 1.5, .pos = p, .wet = 0.9, .rate = rand(0.46, 0.56), .carry = 1.4}); g.audio.play("metalhit", {.gain = 0.9, .pos = p, .wet = 0.9, .delay = 0.006, .rate = 0.82}); if (!L.shut) g.audio.play("doorcreak", {.gain = 0.4 * L.voice, .pos = p, .wet = 0.5, .delay = 0.05, .rate = 1.2});
	}
	/** An explosion throws them open, away from it. */
	void blast(const V3& p) { for (auto& q : all) { Leaf& L = *q; V3 n, a = point(L, L.w / 2, 1.1, 1, &n), b = a - p; double l = b.len(); if (l > 12) continue; if (L.shut) unlatch(L, true); double s = sign(b.dot(n)); L.om += (s != 0 ? s : 1) * L.S * std::min(9.0, 26 / (0.8 + l)); L.by = nullptr; dust(L, 1); } }
	// ------------------------------------------------------------------ on its own
	void update(double dt) {
		auto bodies = g.lying(); int step = std::max(1, (int)std::ceil(dt * 120)); double h = dt / step;
		for (auto& qq : all) { Leaf& L = *qq;
			L.free = std::max(0.0, L.free - dt); if (L.press > 0 && !(L.by && L.by->palm.on)) L.press = 0;
			for (Person* x : bodies) { Ragdoll& R = *x->rag; if (R.done || hypot2(R.p[0].x - L.x, -R.p[0].z - L.y) > L.w + 1.2) continue; for (int i = 0; i < PTS; i++) { V3& P = R.p[i]; double dx = P.x - L.x, dy = -P.z - L.y, u = dx * L.c + dy * L.s, w0 = -dx * L.s + dy * L.c - L.vc, Rr = 0.075 + T, pen = Rr - std::abs(w0); if (pen <= 0 || u < 0.04 || u > L.w || P.y > L.h) continue; double s = w0 >= 0 ? 1 : -1, d = -s * std::min(pen * 0.7 / std::max(u, 0.3), 5 * dt), k = turn(L, d), rest = pen - std::abs(d) * k * u; if (k > 0) L.om = lerp(L.om, d * k * L.S / dt, 0.3); double ex = -L.s * s * rest, ez = -L.c * s * rest; P.x += ex; P.z += ez; R.o[i].x += ex * 0.9; R.o[i].z += ez * 0.9; } } // falling bodies take it with them
			if (std::abs(L.om) < 1e-3) { L.om = 0; continue; } double was = L.f;
			for (int i = 0; i < step && L.om != 0; i++) {
				L.om *= std::exp(-h * 0.95); double grit = 0.85 * h * (0.6 + L.voice); L.om = std::abs(L.om) <= grit ? 0 : L.om - sign(L.om) * grit; double a = L.f; L.f += L.om * h;
				if (L.f > L.hi || L.f < L.lo) { L.f = clamp(L.f, L.lo, L.hi); double v = std::abs(L.om); if (v > 0.5) bang(L, v); L.om *= v > 0.9 ? -0.26 : 0; }
				else if (a * L.f <= 0 && a != 0 && !(L.free > 0)) { if (std::abs(L.om) < 1.15) { double v = std::abs(L.om); L.f = 0; L.om = 0; L.shut = true; g.audio.play("doorshut", {.gain = 0.55 + v * 0.5, .pos = point(L, L.w - 0.05, 1.02, 1), .wet = 0.8}); } else { L.om *= 0.72; g.audio.play("knock", {.gain = 0.5, .pos = point(L, L.w - 0.05, 1.02, 1), .wet = 0.8, .rate = 0.8}); } }
			}
			if (L.f != was) { place(L); g.host.sweep(L); } if (L.shut) place(L, true);
			double v = std::abs(L.f - was) / dt; L.creak -= dt; if (v > 0.22 && L.creak < 0) { L.creak = rand(0.45, 0.8) / clamp(0.6 + v * 0.25, 0.7, 1.5); g.audio.play("doorcreak", {.gain = clamp(0.30 + v * 0.30, 0.3, 1.1) * L.voice, .pos = {L.x, 1.4, -L.y}, .wet = 0.9, .rate = L.pitch * clamp(0.80 + v * 0.13, 0.8, 1.35)}); if (L.by) g.noise({L.x, 1, -L.y}, 5 + v * 1.5, "step", L.by); } // the hinges complain at the speed they are turned, some more than others
		}
	}
	/** Somebody has gone for good. */
	void forget(const Person* x) { for (auto& L : all) if (L->by == x) L->by = nullptr; }
private:
	Game& g; World& w;
	/** How many degrees a leaf can turn before it meets a wall or furniture. */
	double sweep(const Leaf& L, double way, double top) const {
		for (double a = 14; a <= top; a += 2) { double th = L.C + L.S * way * a * D2R, co = std::cos(th), si = std::sin(th); for (double u = 0.40; u < L.w; u += 0.12) { double x = L.x + co * u, y = L.y + si * u; for (const Box* o : w.boxes) { if (o->z0 > 1.9 || o->z1 < 0.06 || o == L.box) continue; double dx = x - o->x, dy = y - o->y; if (std::abs(dx * o->c + dy * o->s) < o->hx + 0.03 && std::abs(-dx * o->s + dy * o->c) < o->hy + 0.03) return a - 3; } } } return top;
	}
	void place(Leaf& L, bool now = false) { double th = L.angle(), co = L.c = std::cos(th), si = L.s = std::sin(th); Box& B = *L.box; B.c = co; B.s = si; B.x = L.x + co * L.w / 2 - si * L.vc; B.y = L.y + si * L.w / 2 + co * L.vc; L.turned += std::abs(L.f - L.f0); L.f0 = L.f; if (now || L.turned > 0.03) { L.turned = 0; g.audio.forget(); } }
	/** Already as far as it goes in the direction somebody on this side would push it. */
	bool stopped(const Leaf& L, double side) const { return -side * L.S > 0 ? L.f > L.hi - 0.02 : L.f < L.lo + 0.02; }
	/** Turns a leaf by d radians in map direction, as far as it goes. Returns how much of it was possible. */
	double turn(Leaf& L, double d) { double f = clamp(L.f + d * L.S, L.lo, L.hi), k = std::abs(d) < 1e-7 ? 1 : (f - L.f) * L.S / d; if (std::abs(f - L.f) > 1e-5 && L.shut) unlatch(L); L.f = f; if (k > 0) place(L); return clamp(k, 0, 1); }
	void unlatch(Leaf& L, bool hard = false) { L.shut = false; L.free = 0.25; g.audio.play("doorshut", {.gain = hard ? 1 : 0.55, .pos = point(L, L.w - 0.08, 1.02, 1), .wet = 0.7, .rate = rand(1.12, 1.28)}); }
	/** Something heavy on the floor behind it: it takes a good shove before the leaf goes past. */
	bool body(Leaf& L, double way) { for (Person* h : g.lying()) for (int i = 0; i < 3; i++) { const V3& x = h->rag->p[i]; double dx = x.x - L.x, dy = -x.z - L.y, u = dx * L.c + dy * L.s, w0 = (-dx * L.s + dy * L.c - L.vc) * way; if (u > 0.1 && u < L.w + 0.05 && w0 > 0 && w0 < 0.17 + T) { L.wedge += 1.0 / 60; if (L.wedge < 0.8) return true; } } if (L.wedge > 0) L.wedge = std::max(0.0, L.wedge - 1.0 / 400); return false; }
	void hole(Leaf& L, double u, double h, int side, double size) { g.fx.doorHole(L.id, u, h, side, size, rand(6.28)); }
	/** What years have left on top of a frame comes down. */
	void dust(Leaf& L, double k) { double co = std::cos(L.C), si = std::sin(L.C); for (int i = 0; i < 10 * k; i++) { double u = rand(0, L.w); V3 v{rand(-0.25, 0.25), rand(-0.5, 0), rand(-0.25, 0.25)}; g.fx.puff({L.x + co * u, L.h + 0.02, -(L.y + si * u)}, v, {.size = rand(0.02, 0.06), .grow = rand(0.2, 0.6), .life = rand(0.9, 2.2), .a = rand(0.10, 0.24), .c = {0.66, 0.62, 0.55}, .drag = 1.6, .lift = -1.1}); } if (k > 0.5) g.audio.play("settle", {.gain = 0.3 * k, .pos = {L.x, 0.1, -L.y}, .wet = 0.5, .delay = rand(0.2, 0.4)}); }
	void bang(Leaf& L, double v) { if (g.time - L.said < 0.25) return; L.said = g.time; V3 p = point(L, L.w * 0.8, 1.1, 1); double k = clamp(v / 5, 0.12, 1.15); g.audio.play(v > 2 ? "doorslam" : "knock", {.gain = v > 2 ? 1.5 * k : 0.6 + k, .pos = p, .wet = 1, .rate = v > 2 ? 1 : 0.75, .carry = v > 2 ? 1.4 : 1}); if (v > 2.6) dust(L, k * 0.7); if (L.by) g.noise(p, 6 + 14 * k, "step", L.by); }
};
} // namespace hw
