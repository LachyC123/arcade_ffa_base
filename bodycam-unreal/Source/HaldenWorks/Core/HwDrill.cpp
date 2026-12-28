// What people who have been trained do without thinking about it. Part of Life, so only in a match with `alive`; none of it is a scene,
// every one of these waits for a moment that asks for it and may just as well not happen.
#include "HwLife.h"
namespace hw {
static double toward(const V3& a, const V3& b) { return std::atan2(b.x - a.x, b.z - a.z); }
static V3 out(const V3& p, double yaw) { return {p.x + std::sin(yaw) * 6, 1.35, p.z + std::cos(yaw) * 6}; }

/** The one in front of the gun has just gone down. Stay on them for a moment, then left, right, and only then the magazine. */
void Life::dropped(Person& x) {
	if (m.phase != Match::LIVE || m.hot(me) || !chance(0.5 + me.mind->care * 0.4)) return; scan = Scan(); scan.t = 0; scan.dur = rand(2.0, 3.4); scan.side = chance(0.5) ? 1 : -1; scan.at = x.pos; m.count("scan");
}
/** Two people who stand together do not both look at the same thing. */
double Life::sector(double base, double to) {
	auto apart1 = [&](double y) { double k = 9; for (Person* f : m.mates(me)) if (flat(f->pos, me.pos) < 6.5) k = std::min(k, std::abs(angDiff(f->facing(), y))); return k; };
	if (apart1(base + to) > 0.55) return to; double best = to, bs = -1; for (double a : {0.8, -0.8, 1.6, -1.6, 2.4, -2.4}) { const double y = base + a; if (room(y) < 2.5) continue; const double s = std::min(apart1(y), 1.2) - std::abs(a) * 0.15; if (s > bs) { bs = s; best = a; } } if (best != to) m.count("sector"); return best;
}
/** Too close, and something is wrong: backwards, gun up, still shooting. Nobody turns their back on somebody three metres away. */
void Life::ground() {
	if (giveW > 0 || !me.seen || me.nest || me.goal || !(me.dist > 0) || me.dist > 7.5) return; giveW = rand(0.5, 0.9); const Mind& M1 = *me.mind; const bool pressed = me.rl > 0 || me.health < 60 || me.fear > 0.35 || me.dist < 3.2; if (!pressed || !chance(0.35 + M1.care * 0.5 - M1.push * 0.25 + (me.rl > 0 ? 0.3 : 0))) return;
	const double y0 = toward(me.target->pos, me.pos); for (double a : {0.0, 0.5, -0.5, 0.95, -0.95}) { const double y = y0 + a, d = rand(1.6, 3.4); const V3 p(me.pos.x + std::sin(y) * d, 0, me.pos.z + std::cos(y) * d); if (!g.world.walkable(p.x, p.z) || !g.world.clear({me.pos.x, 1, me.pos.z}, {p.x, 1, p.z})) continue; me.go(p); if (me.goal) { me.running = me.creep = false; giveW = rand(2.5, 5); m.count("gives ground"); } return; }
}
void Life::drill(double dt, Will& w) {
	if (pied) { me.way.reset(); pied = false; } rearW -= dt; giveW -= dt; pieW -= dt; if (m.phase != Match::LIVE || me.haul || me.shut || me.scram || me.phys || cov.who || me.working()) { scan.t = -1; rearT = pieT = 0; return; } if (me.target) { scan.t = -1; rearT = pieT = 0; ground(); return; }
	if (scan.t >= 0) {
		scan.t += dt; const double u = scan.t / scan.dur; if (u < 1) {
			const double y0 = toward(me.pos, scan.at); double y = y0 + (u < 0.30 ? 0 : u < 0.58 ? scan.side * 0.95 : u < 0.86 ? scan.side * -1.0 : 0); if (room(y) < 1.3) y = y0; w.want = 0; w.aim = w.looks = true; w.look = out(me.pos, y); me.low = damp(me.low, 0.35, 4, dt); if (u > 0.86 && !scan.did) { scan.did = true; if (me.left() < (me.arm == SHOTGUN ? pump::TUBE + 1 : me.arm ? 3 : 7) && me.rl <= 0) me.reload(); } return; }
		scan.t = -1;
	}
	const auto& L = me.path; if (!me.goal || L.empty() || w.want < 0.2 || w.want > 2.2) { rearT = pieT = 0; return; } const size_t i = std::min(me.pi, L.size() - 1); const V3 n = L[i]; const double d = flat(n, me.pos); V3 dir = (n - me.pos).setY(0); if (dir.len2() < 1e-4) return; dir.norm();
	bool front = false, behind = false; for (Person* f : m.mates(me)) { const V3 q = (f->pos - me.pos).setY(0); const double l = q.len(), along = q.dot(dir); if (l < 9 && along > 1) front = true; if (l < 7 && along < -0.8) behind = true; if (l < 1.6 && along > l * 0.6 && f->speed > 0.4) w.want *= 0.66; } // not in each other's pockets
	// Slicing a corner: wide of it and slowly round, a little more of the next room with every step.
	{ size_t k = i + 1; while (k + 1 < L.size() && flat(L[k], n) < 1.4) k++; bool on = false; if (pieW < 0 && k < L.size() && d < 2.3 && d > 0.35 && (me.alertT > 0 || w.aim) && !g.world.clear(me.eye, {L[k].x, 1.45, L[k].z})) {
		V3 on1 = (L[k] - n).setY(0); if (on1.len2() > 1e-4) { on1.norm(); const double c = dir.dot(on1); V3 side = dir * c - on1; if (side.len() > 0.35) { side.norm(); const V3 q(me.pos.x + side.x * 0.45, 0, me.pos.z + side.z * 0.45); on = true; if (pieT <= 0) m.count("pie"); if ((pieT += dt) > 2.8) { pieT = 0; pieW = 3; on = false; } else { if (g.world.walkable(q.x, q.z)) { me.way = normV(dir * 0.5 + side * 0.9); pied = true; } w.want = std::min(w.want, 0.95); w.aim = w.looks = true; w.look = {L[k].x, 1.35, L[k].z}; rearT = 0; } } } } if (!on && pieT > 0) { pieT = 0; pieW = std::max(pieW, 0.4); } if (on) return; }
	// The last one of a file walks backwards for a few steps, every now and then.
	if (rearT > 0) { if ((rearT -= dt) > 0 && d > 0.8) { w.look = {me.pos.x - dir.x * 7, 1.35, me.pos.z - dir.z * 7}; w.looks = w.aim = true; w.want = std::min(w.want, 1.25); } else rearT = 0; }
	else if (rearW < 0 && me.speed > 0.6 && me.rl <= 0 && !me.gest) { rearW = rand(1.5, 3); if (front && !behind && d > 1.9 && chance(0.4 + me.mind->care * 0.4 + (me.alertT > 0 ? 0.15 : 0))) { rearT = std::min(rand(1.3, 2.6), d / 1.3); rearW = rand(5, 11); m.count("rear"); } }
}
/** One runs, another keeps their heads down for it. */
void Company::moving(Person& x) {
	if (m.phase != Match::LIVE) return; Soldier* q = spare(x, 15, false); if (!q || !q->life || !chance(0.8)) return; if (q->target) { q->sup = std::max(q->sup, (int)rand(2, 5)); q->supT = std::min(q->supT, 0.15); if (q->seen) q->shotT = std::min(q->shotT, 0.1); } else q->life->cover(x, rand(2, 3.2), trouble(x));
	if (Soldier* s = soldier(&x)) s->pauseT = std::max(s->pauseT, rand(0.12, 0.4)); SayO o; o.rank = 3; if (chance(0.45)) tell(*q, "cover", 14, o); m.count("bound");
}
} // namespace hw
