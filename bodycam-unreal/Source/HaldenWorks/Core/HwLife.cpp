#include "HwLife.h"
namespace hw {
static double toward(const V3& a, const V3& b) { return std::atan2(b.x - a.x, b.z - a.z); }
constexpr double DARK = 0.026, LIT = 0.042; // what a gun light is switched on in, and what it is switched off in

// ------------------------------------------------------------------ one of them
Life::Life(Soldier& who, Match& match) : me(who), m(match), g(match.g) { fond = clamp(rand(0.45, 1.05) - me.mind->sly * 0.45, 0.12, 1); aloneT = rand(6, 20); wipeT = rand(8, 24); gunT = rand(6, 16); outT = rand(1, 6); wrapWait = rand(2, 5); lookT = rand(0.3); }

void Life::step(double dt, Will& w) {
	if (me.down) return; if (pity && spare(dt, w)) { cov.who = nullptr; lamps(dt); return; } me.downAim = 0; light = (lookT -= dt) < 0 ? (lookT = rand(0.2, 0.35), g.around({me.pos.x, 1.4, me.pos.z})) : light; if (me.chkT > 0) { me.chkT -= dt; me.glance.t = 0.1; me.glance.yaw = 0; me.glance.pitch = 0.42; if (me.target || me.alertT > 6) me.chkT = 0; } me.chk = damp(me.chk, me.chkT > 0 ? 1 : 0, me.target ? 14 : 7, dt);
	lamps(dt); guns(dt); if (m.phase == Match::POST) { if (calm() && (wipeT -= dt) < 0) { wipeT = rand(3, 9); idle(); } return; } glare(dt, w); warn(dt);
	if (cov.who) { // somebody next to them is busy with a magazine: this one stands between them and whatever is out there
		cov.t -= dt; if (cov.t < 0 || cov.who->dead || me.haul || me.shut) cov.who = nullptr; else if (!me.target) { w.want = std::min(w.want, flat(cov.at, me.pos) > 9 ? 0.9 : 0.0); w.look = cov.at; w.looks = true; w.aim = true; me.low = damp(me.low, 0.45, 5, dt); } else if (me.sup < 2 && me.seen) me.sup = 2; }
	if (!wounds(dt, w)) officer(dt, w); nerves(dt); drill(dt, w);
}
/** Before the door opens: is the light working, is there one in the chamber. */
void Life::ready(double dt) {
	light = 0.05; if (me.chkT > 0) { me.chkT -= dt; me.glance.pitch = 0.42; me.glance.yaw = 0; } me.chk = damp(me.chk, me.chkT > 0 ? 1 : 0, 7, dt);
	if (!tested && m.t > 0.5 && !me.gest && me.fid.n < 0) { if (lampT <= 0) lampT = chance(0.65) ? rand(0.2, 2.6) : 99; else if (lampT < 90 && (lampT -= dt) < 0.02) { lamp = !lamp; g.audio.play("click", {.gain = 0.6, .pos = me.lampAt(), .wet = 0.4}); if (lamp) lampT = rand(0.25, 0.7); else { tested = true; lampT = 0; } } }
	if (m.left < 0.4 && lamp) { lamp = false; tested = true; lampT = 0; }
}

/** Light on where it is dark and they have to see something, off when they would rather not be seen. Some hardly ever use it. */
void Life::lamps(double dt) {
	lampT += dt; offT -= dt; const bool dark = light < (lamp ? LIT : DARK); if (!dark) inDark = 0; else if (!inDark) inDark = chance(0.30 + 0.62 * fond) ? 1 : 2;
	const bool hiding = (me.nest && me.nest->ph == Soldier::Nest::HIDE) || me.hold || me.ears > 0 || me.scram || me.shut || (me.job && ((me.job->sneak && me.mind->sly > 0.4) || (me.job->flank && me.creep) || me.job->flee)) || (me.arrived && !me.goal && me.mind->care > 0.55 && !me.target); const bool far1 = me.target && me.seen && me.dist > 11 && me.mind->care > 0.35;
	const bool on = dark && inDark == 1 && offT <= 0 && !hiding && !far1 && !me.down; if (on != wants) { wants = on; wantT = on ? rand(0.15, 0.7) : dark ? rand(0.1, 0.5) : rand(0.5, 2.2); } if (wants == lamp || (wantT -= dt) > 0 || lampT < 0.8) return;
	lamp = wants; lampT = 0; g.audio.play("click", {.gain = 0.7, .pos = me.lampAt(), .wet = 0.5, .rate = lamp ? 1.0 : 0.94}); m.count(lamp ? "lamp" : "dark"); if (lamp && !me.target && chance(0.5) && !m.mates(me).empty()) m.co->tell(me, "dark", 70);
}
/** The rifle is no good in a doorway. Out with the pistol while there is no time to load, and back to the rifle when it is quiet. */
void Life::guns(double dt) {
	(void)dt; if (me.swapT >= 0 || !(me.arm || me.slung) || me.haul || me.shut) return;
	if (me.arm == SHOTGUN) { /* close is where it belongs. Empty, with somebody there, or too far for buckshot: the pistol */ if (me.target && me.seen && me.kept > 0 && ((me.dist < 14 && me.rl > 0 && me.mag <= 0) || (me.dist > 24 && !me.working() && me.rl <= 0 && chance(dt * 0.5)))) { if (me.rl > 0 ? me.ditch() : me.change(0)) m.count("pistol"); } }
	else if (me.arm) { if (me.target && me.seen && me.kept > 0 && ((me.dist < 3.6 && !me.working() && g.time - me.shotAt > 0.2 && chance(dt * 2.2)) || (me.dist < 13 && me.rl > 0))) { if (me.rl > 0 ? me.ditch() : me.change(0)) m.count("pistol"); } }
	else if (!me.target && me.lost > 4.5 && me.alertT < 5 && !me.gest && !me.working() && me.speed < 2 && me.change(me.big)) m.count("rifle");
	else if (me.mag <= 0 && !me.target && me.rl <= 0) me.reload();
}
/** Someone who has a lamp shone in the face puts a hand up, or shoots a good deal worse. */
void Life::glare(double dt, Will& w) {
	Player& P = *g.me; glareW -= dt; const V3 a = me.eye - P.torch.pos; const double d = a.len(); const bool in = !P.dead && P.torch.on && light < 0.06 && d < 9 && d > 0.4 && a.dot(P.torch.dir) > d * 0.990 && std::abs(angDiff(toward(me.pos, P.pos), me.lookYaw)) < 0.9 && g.world.clear(me.eye, P.torch.pos); glareT = in ? glareT + dt : std::max(0.0, glareT - dt * 2); if (glareT < 0.22) return;
	if (me.team != P.team) { me.fireErr = std::max(me.fireErr, 0.040); if (glareW <= 0) { glareW = rand(2.5, 5); me.react = std::max(me.react, rand(0.15, 0.35)); me.sp.p.kick(-rand(0.8, 1.6)); m.count("blind"); } return; }
	if (me.target) return; me.glance.yaw = clamp(-angDiff(toward(me.pos, P.pos), me.aimYaw) - sign(angDiff(toward(me.pos, P.pos), me.aimYaw)) * 0.5, -1.1, 1.1); me.glance.pitch = 0.25; me.glance.t = 0.15; w.aim = false; if (glareW <= 0) { glareW = rand(5, 11); Gest o; o.side = sign(angDiff(toward(me.pos, P.pos), me.aimYaw)); if (me.touch(Ge::GUARD, rand(0.7, 1.3), o)) m.count("shade"); }
}
/** They see somebody the officer does not. */
void Life::warn(double dt) {
	Player& P = *g.me; if ((warnT -= dt) > 0 || P.dead || me.team != P.team) return; warnT = 0.2; if (!me.target || !me.seen) return; Person& e = *me.target; const double d = e.pos.dist(P.pos); if (d > 17 || !g.world.clear(e.eye, P.eye)) return;
	const double off = angDiff(toward(P.pos, e.pos), P.facing()), at = std::abs(angDiff(toward(e.pos, P.pos), e.facing())); if (std::abs(off) < 1.0 || at > 0.75) return; SayO o; o.rank = 3; const char* k = std::abs(off) > 2.2 ? "behind" : off > 0 ? "left" : "right"; if (m.co->tell(me, k, 9, o) > 0) m.count("warn");
}
/** One step out of the way, if there is room. */
bool Life::aside(double by, const V3& from) {
	const double y = toward(from, me.pos); const V3 s(std::cos(y), 0, -std::sin(y)); const double first = chance(0.5) ? 1 : -1; for (double k : {first, -first}) { const V3 p = me.pos + s * (k * by); if (g.world.walkable(p.x, p.z) && g.world.clear(me.eye, {p.x, 1.4, p.z})) { me.go(p); if (me.goal) return true; } } return false;
}
/** The officer with the camera is a colleague: people look back at them, let them past, and mind where they point that thing. */
bool Life::officer(double dt, Will& w) {
	Player& P = *g.me; muzWait -= dt; starWait -= dt; if (nodAt > 0) { nodAt -= dt; const double u = 1 - nodAt / 0.8; me.nod = std::sin(u * PI * 3) * 0.13 * std::sin(u * PI); me.glance.yaw = clamp(angDiff(toward(me.pos, P.pos), me.aimYaw), -1.2, 1.2); me.glance.pitch = 0; me.glance.t = 0.1; }
	if (P.dead || me.team != P.team || me.haul || me.shut) return false; const double d = P.pos.dist(me.pos); if (d > 5 || me.seen) { muzT = starT = 0; return false; } const V3 chest = me.aimAt(), o = P.eye; const double l = chest.dist(o); const V3 dir = normV(chest - o); const bool sees = l < 0.6 || g.world.clear(o, chest);
	const bool onMe = sees && l < 4.5 && P.rest < 0.45 && P.sprint < 0.3 && !P.act && (chest - o).cross(P.aimDir).len() < 0.27 && P.aimDir.dot(dir) > 0; muzT = onMe ? muzT + dt : std::max(0.0, muzT - dt * 1.5);
	if (muzT > (P.sinceDanger < 4 ? 1.5 : 0.75) && muzWait <= 0) { // who is he pointing that at
		muzWait = rand(9, 16); muzT = 0; m.count("muzzle"); me.eyeOn = &P; SayO h; h.rank = 2; h.radio = 0; m.co->tell(me, "muzzle", 6, h); Gest G; G.who = &P; if (std::abs(angDiff(toward(me.pos, P.pos), me.aimYaw)) < 1.4) me.touch(Ge::PUSH, l < 1.2 ? 0.75 : 0.5, G); if (calm()) { if (me.goal) me.pauseT = 0.5; else g.later(rand(0.6, 0.9), [this, &P] { if (!me.down && !me.goal && !me.target) aside(rand(0.6, 1.0), P.pos); }); } nodAt = 0; me.peer.on = true; me.peer.t = 0.05; me.peer.dur = 1.3; me.peer.p = P.eye;
	}
	if (!calm()) return false; const V3 look(-std::sin(P.yaw) * std::cos(P.pitch), std::sin(P.pitch), -std::cos(P.yaw) * std::cos(P.pitch)); const V3 face = me.face(), f1 = normV(face - o); starT = sees && l < 3.2 && !onMe && P.speed < 0.6 && look.dot(f1) > 0.975 ? starT + dt : 0;
	if (starT > 0.7 && starWait <= 0) { starWait = rand(12, 26); starT = 0; nodAt = 0.8; if (me.speed < 0.3 && chance(0.5)) me.pauseT = std::max(me.pauseT, 1.0); m.count("nod"); }
	const V3 to = (me.pos - P.pos).setY(0); if (d < 0.95 && P.speed > 0.35 && me.speed < 0.35 && !me.goal && P.vel.dot(to) > 0.25 * d) { passT += dt; if (passT > 0.18) { passT = -3; if (aside(rand(0.55, 0.85), P.pos)) { m.count("pass"); SayO h; h.radio = 0; if (chance(0.7)) m.co->tell(me, "pass", 16, h); me.peer.on = true; me.peer.t = 0.05; me.peer.dur = 0.8; me.peer.p = P.eye; } } } else if (passT > 0) passT = 0; else if (passT < 0) passT = std::min(0.0, passT + dt);
	(void)w; return true;
}
/** A bandage, behind something solid, when it has been quiet for a moment. True while they are at it. */
bool Life::wounds(double dt, Will& w) {
	auto J = me.job; if (J && J->wrap) {
		if (me.target || me.alertT > 6 || !me.sore.b) { me.job.reset(); if (me.gest && me.gest->what == Ge::WRAP) me.gest->dur = std::min(me.gest->dur, me.gest->t); return false; }
		if (!me.arrived) return false; w.want = 0; w.aim = false; me.low = damp(me.low, 1, 6, dt); me.kneel = damp(me.kneel, 0.4, 5, dt); if (!J->did) { if (me.gest || me.speed > 0.2) return true; J->did = true; const double t = rand(3.6, 5.6); me.touch(Ge::WRAP, t); me.holdT = t + 1.4; const double said = m.co->tell(me, "wrap", 14); m.count("wrap"); if (said > 0) m.co->loading(me, t); }
		if (me.gest && me.gest->what == Ge::WRAP) { me.glance.yaw = me.sore.s == 1 ? -0.5 : 0; me.glance.pitch = 0.62; me.glance.t = 0.1; if (me.gest->t > me.gest->dur && !J->said) { J->said = true; Person::Hurts& H = me.hurts; for (double* h : {&H.L, &H.R, &H.body, &H.aR}) *h *= 0.42; me.health = std::max(me.health, std::min(88.0, me.health + 16)); me.sore.t = rand(20, 40); } } else if (J->did && !me.gest) { me.kneel = 0; me.job.reset(); }
		return true; }
	if ((wrapWait -= dt) > 0) return false; wrapWait = rand(1.5, 4); if (!me.sore.b || me.sore.s == 0 || me.hurts.aL > 0.4 || std::max({me.hurts.L, me.hurts.R, me.hurts.body, me.hurts.aR}) < 0.42 || !calm() || me.lost < 5 || g.time - hurtT < 5 || me.working() || m.phase != Match::LIVE || (m.dev.state == Device::SET && m.side(me) != m.attack()) || !chance(0.75)) return false;
	const V3 bad = m.co->trouble(me); auto n = coverSpot(g.world, me.pos, {{bad.x, 1.5, bad.z}}, 8, m.mates(me), nullptr); Job K; K.p = n ? n->p : me.pos; K.see(bad); K.near1 = 0.5; K.hold = 9; K.crouch = K.safe = K.wrap = true; me.drop(); me.job = std::make_shared<Job>(K); return false;
}
/** Things people say when they think nobody can hear them. */
void Life::nerves(double dt) {
	if (me.target || me.haul || m.phase != Match::LIVE) return; if ((outT -= dt) < 0) { // shouting at somebody who is not coming out
		outT = rand(1.2, 3); const V3* p = me.hold ? &me.hold->p : me.chase ? &me.chase->p : nullptr; if (p && me.lost > 1.6 && me.lost < 14 && p->dist(me.pos) < 15 && me.team == "red" && chance(0.35 + me.mind->push * 0.3)) { if (m.co->tell(me, "out", 17) > 0) m.count("out"); outT = rand(8, 18); } }
	if ((aloneT -= dt) < 0) { aloneT = rand(3, 7); if (me.fear < 0.42 || me.speed > 1.8) return; for (Person* f : m.mates(me)) if (f->pos.dist(me.pos) < 9) return; if (m.co->tell(me, chance(0.6) ? "easy" : "god", 25) > 0) { aloneT = rand(22, 45); m.count("alone"); } }
}

// ---- where the eyes go
/** How far they can see that way before there is something in front of it. */
double Life::room(double yaw) const { return g.world.boxRay({me.pos.x, 1.42, me.pos.z}, {std::sin(yaw), 0, std::cos(yaw)}, 12).t; }
V3 Life::through(const V3& p) {
	const V3 e(me.pos.x, 1.5, me.pos.z), q(p.x, 1.35, p.z); if (g.world.clear(e, q)) return q; const World::Path L = g.world.path(me.pos, p); V3 seen = e, gone = e; bool any = false; // the way somebody would have to come from there
	for (size_t i = 0; i + 1 < L.size() && !any; i++) { const double l = flat(L[i], L[i + 1]); const int n = std::max(1, (int)std::ceil(l / 0.25)); for (int k = 0; k <= n; k++) { V3 s = lerpV(L[i], L[i + 1], (double)k / n); s.y = 1.35; if (g.world.clear(e, s)) seen = s; else { gone = s; any = true; break; } } }
	if (!any) return L.empty() ? e : seen; return lerpV(seen, gone, 0.5);
}
/** The nearest thing to that way which is not a wall. */
double Life::open(double yaw) { double best = yaw, bs = -1e9; for (int i = 0; i < 24; i++) { const double y = yaw + (i % 2 ? -1 : 1) * ((i + 1) / 2) * (PI / 12), s = std::min(room(y), 7.5) - 1.7 * std::abs(angDiff(y, yaw)); if (s > bs + 1e-6) { bs = s; best = y; } } return best; }
void Life::place(const V3& to) { const V3 a = through(to); double y = toward(me.pos, a); if (flat(a, me.pos) < 0.3 || room(y) < 1.6) y = open(y); y += rand(-0.3, 0.3); me.yaw = me.aimYaw = me.lookYaw = me.seek = y; }
void Life::sights(double dt, Will& w) {
	edge.t -= dt; openT -= dt; if ((wallT -= dt) < 0) { wallT = 0.1; tight = room(me.aimYaw) < 1.25; } if (pity || (me.target && me.seen)) return; const bool out = me.nest && me.nest->ph == Soldier::Nest::OUT;
	if (w.looks) {
		const V3* of = me.target ? &me.last : me.hold ? &me.hold->p : me.chase ? &me.chase->p : me.job && !me.goal && me.job->looks ? &me.job->look : nullptr; if (me.goal && me.speed > 0.35 && !me.target) of = &w.look; const double y0 = toward(me.pos, w.look); double y = y0;
		if (of) { const bool moved = flat(edge.of, *of) > 0.7 || flat(edge.from, me.pos) > 0.45; if (!edge.on || edge.t < -0.6 || (edge.t < 0 && moved)) { edge = {*of, through(*of), me.pos, rand(0.12, 0.2), true}; } y = toward(me.pos, edge.at) + clamp(angDiff(y0, toward(me.pos, *of)), -1.1, 1.1) * 0.8; if (flat(edge.at, me.pos) < 0.35) y = y0; }
		const double r = room(y); if (r < 2.4 && !(of && flat(edge.at, me.pos) < r + 0.3)) { if (openT < 0 || std::abs(angDiff(y, openFor)) > 0.5) { openT = rand(0.5, 0.9); openFor = y; openYaw = open(y); } y = openYaw; }
		if (y != y0) { const double d = std::max(2.0, flat(w.look, me.pos)); w.look = {me.pos.x + std::sin(y) * d, w.look.y, me.pos.z + std::cos(y) * d}; }
	}
	if (tight && !out) w.aim = false; if (!me.peer.on && me.glance.t > 0.2 && std::abs(me.glance.yaw) > 0.35 && openT < 0 && room(me.aimYaw + me.glance.yaw) < 1.9) { me.glance.yaw *= 0.2; me.glance.t = std::min(me.glance.t, 0.4); }
}

// ---- the ones on the floor
void Life::mercy(Body& x) { if (pity || me.arm > 1 || me.left() < 1 || me.rl > 0 || me.swapT >= 0) return; pity = &x; pityT = -rand(0.5, 1.3); }
bool Life::spare(double dt, Will& w) {
	Body* x = pity; const V3 c = x->rag->p[CH]; const double d = flat(c, me.pos); if (!x->wounded || me.target || d > 6 || me.haul || me.rl > 0 || m.phase != Match::LIVE) { if (!x->wounded && !me.target && pityT > -9) pityT = -99; if (x->wounded || me.target || (pityT += dt) > -98.4) { pity = nullptr; me.downAim = 0; } else { w.want = 0; w.aim = true; } return pity != nullptr; }
	w.want = 0; w.look = c; w.looks = w.aim = true; me.pauseT = std::max(me.pauseT, 0.1); me.downAim = std::max(-0.8, std::atan2(c.y + 0.05 - 1.45, std::max(0.8, d))); if (std::abs(angDiff(toward(me.pos, c), me.aimYaw)) < 0.10 && me.raise > 0.9) pityT += dt;
	if (pityT > 0 && me.shotT <= 0) { V3 at = c; at.y += 0.05; pityT = -rand(0.35, 0.8); me.shoot(&at); m.count("mercy"); } return true;
}

bool Life::idle() {
	if (me.gest || me.rl > 0 || me.swapT >= 0 || me.chkT > 0) return false; const double r = rnd(); if (r < 0.34) { me.chkT = rand(1.1, 1.8); g.audio.play("metal", {.gain = 0.35, .pos = me.gunM.pos(), .wet = 0.5, .delay = 0.45, .rate = rand(1.1, 1.3)}); g.audio.play("click", {.gain = 0.5, .pos = me.gunM.pos(), .wet = 0.5, .delay = 0.95}); m.count("look"); return true; }
	if (!me.touch(r < 0.62 ? Ge::WIPE : Ge::LID, r < 0.62 ? rand(0.7, 1.1) : rand(0.55, 0.9))) return false; if (r >= 0.62) me.glance = {1.2, 0, -0.06}; m.count(r < 0.62 ? "wipe" : "lid"); return true;
}
void Life::halt(double t) {
	if (haltT > g.time) return; std::vector<Soldier*> L; for (Person* f : m.mates(me)) if (Soldier* q = soldier(f); q && q->pos.dist(me.pos) < 10 && !q->target && !q->haul && !(q->job && q->job->work != Work::NONE) && g.world.clear(q->eye, me.eye)) L.push_back(q); const bool boss = !g.me->dead && g.me->team == me.team && g.me->pos.dist(me.pos) < 10 && g.world.clear(g.me->eye, me.eye); if (L.empty() && !boss) return;
	haltT = g.time + rand(8, 16); if (!me.touch(Ge::HALT, std::min(t, 1.7))) return; m.count("halt"); SayO o; o.radio = 0; if (chance(0.7)) m.co->tell(me, "quiet", 15, o); double k = 1.8; for (Soldier* q : L) { const double w = rand(0.25, 0.6); g.later(w, [q, t, w, this] { if (q->down || q->target || q->haul) return; q->ears = std::max(q->ears, t - w + rand(0, 0.5)); q->peer.on = true; q->peer.t = 0.05; q->peer.dur = 0.5; q->peer.p = me.eye; if (q->life) q->life->haltT = g.time + 6; q->glance.yaw = rand(-1.1, 1.1); }); k = 0; }
	if (chance(0.7)) g.later(t + 0.15 + k * 0.1, [this] { if (!me.down && !me.target && me.goal) { me.touch(Ge::GO, 0.5); m.count("wave"); } });
}
/** Steps, round there. */
void Life::heard(const V3& p) {
	Gest G; G.p = {p.x, 1.35, p.z}; if (std::abs(angDiff(toward(me.pos, p), me.aimYaw)) < 1.7 && me.touch(Ge::POINT, rand(0.7, 1.1), G)) m.count("point"); for (Person* f : m.mates(me)) if (Soldier* q = soldier(f); q && !q->target && q->pos.dist(me.pos) < 8 && g.world.clear(q->eye, me.eye)) { q->peer.on = true; q->peer.t = rand(0.3, 0.7); q->peer.dur = rand(0.6, 1.3); q->peer.p = p; }
}
/** That came from our own side. */
void Life::friendly(Person& by) { if (me.down || by.dead) return; Person* p = &by; g.later(rand(0.25, 0.5), [this, p] { if (me.down) return; SayO o; o.rank = 3; if (m.co->tell(me, "friend", 7, o) > 0) m.count("friend"); me.peer.on = true; me.peer.t = 0; me.peer.dur = 1.2; me.peer.p = p->eye; }); }
void Life::shotAt() { if (lamp && chance(0.35 + me.mind->care * 0.5 + me.mind->sly * 0.3)) { offT = rand(2.5, 7); wantT = 0; wants = lamp; } }
void Life::hit(Person* by) { hurtT = g.time; offT = std::max(offT, rand(1, 4)); if (by && by->team == me.team) friendly(*by); else if (me.health > 38 && chance(0.55)) g.later(rand(2.0, 3.6), [this] { if (!me.down) m.co->tell(me, "graze", 12); }); m.co->ask(me); }
void Life::lostSight(const V3& p) { (void)p; if (m.mates(me).empty() || !chance(0.34)) return; g.later(rand(0.9, 1.8), [this] { if (!me.down && !me.target) m.co->tell(me, "whosees", 16); }); }
void Life::cover(Person& who, double t, const V3& at) { cov = {&who, t, at}; }

// ------------------------------------------------------------------ all of them
Company::Company(Match& match) : m(match), g(match.g) {}
double Company::tell(Person& who, const char* key, double every, SayO o) {
	if (who.dead || who.down) return 0; const int s = m.side(who); const double now = g.time; double& at = last.try_emplace((s ? "r" : "b") + std::string(key), -99.0).first->second; if (now < at || (now < m.talk[s] && o.rank < 3)) return 0; const double d = g.say(&who, key, o); if (d <= 0) return 0; at = now + every; m.talk[s] = std::max(m.talk[s], now + d + 0.4); return d;
}
Soldier* Company::spare(Person& to, double r, bool sees) const {
	Soldier* best = nullptr; double bs = 1e9; for (Person* f : m.mates(to)) { Soldier* q = soldier(f); if (!q || q->down || q->rl > 0 || q->swapT >= 0 || q->haul || q->shut || q->phys) continue; const double d = q->pos.dist(to.pos); if (d > r || (sees && d > 4 && !g.world.clear(q->eye, to.eye))) continue; const double s = d + (q->target ? 4 : 0); if (s < bs) { bs = s; best = q; } } return best;
}
V3 Company::trouble(Person& x) const {
	const Match::Seen* best = nullptr; double bs = 1e9; for (const Match::Seen& r : m.intel[m.side(x)]) if (!r.e->dead && g.time - r.t < 14) { const double s = r.p.dist(x.pos) + (g.time - r.t) * 1.5; if (s < bs) { bs = s; best = &r; } } if (best) return {best->p.x, 1.3, best->p.z}; if (Soldier* q = soldier(&x)) if (q->last.len2() > 0.01) return {q->last.x, 1.3, q->last.z}; const double y = x.facing(); return {x.pos.x + std::sin(y) * 6, 1.3, x.pos.z + std::cos(y) * 6};
}
/** Somebody is loading, or busy with a bandage: the nearest one says so and stands guard. */
void Company::loading(Person& x, double len) {
	if (m.phase != Match::LIVE) return; Soldier* q = spare(x, 11); if (!q || !q->life || !chance(0.85)) return; Person* p = &x; const V3 at = trouble(x); g.later(rand(0.6, 1.15), [this, q, p, len, at] { if (q->down || p->dead || q->rl > 0) return; SayO o; o.rank = 3; const double said = tell(*q, "cover", 9, o); q->life->cover(*p, len - 0.6, at); if (said > 0) m.count("cover me"); });
}
void Company::ask(Person& x) { for (Worry& w : worry) if (w.x == &x) { w.t = rand(2.5, 4.5); return; } worry.push_back({&x, rand(2.5, 4.5)}); }
/** Gone, and nobody saw it. Sooner or later somebody notices how quiet it is. */
void Company::fell(Person& x, bool witnessed) { gone.erase(std::remove_if(gone.begin(), gone.end(), [&](const Gone& q) { return q.x == &x; }), gone.end()); if (m.phase == Match::LIVE && (!witnessed || chance(0.2))) gone.push_back({&x, witnessed ? rand(5, 9) : rand(3, 8), 0, nullptr}); }
/** Those who are down and not dead: what is heard from them, whom they see, who stops beside them, and when it is over. */
void Company::bleeding(double dt) {
	Player& P = *g.me; for (auto& b : m.bots) {
		Soldier& x = *b; if (!x.down || !x.rag) continue; auto it = bled.find(&x); if (!x.wounded) { if (it != bled.end()) { m.count("finished"); bled.erase(it); } continue; } if (it == bled.end()) { it = bled.emplace(&x, Bled()).first; it->second.moan = rand(3, 5); m.count("wounded"); }
		Bled& B = it->second; Ragdoll& R = *x.rag; const double late = R.late(), u = clamp(late / std::max(0.1, R.linger), 0, 1); if (late >= R.linger) { x.wounded = R.hurt = false; m.count("bled out"); bled.erase(it); if (chance(0.7)) { SayO o; o.rank = 5; o.radio = 0; o.loud = 0.35; g.say(&x, "wheeze", o); } continue; }
		const V3 c(R.p[CH].x, 0.45, R.p[CH].z); Person* near1 = nullptr; double nd = 3.0; auto look = [&](Person* q) { const double d = flat(q->pos, c); if (d < nd && g.world.clear(c, q->eye)) { nd = d; near1 = q; } }; if (!P.dead) look(&P); for (Person* q : g.crowd) if (q != &x && !q->down) look(q);
		R.held1 = P.beside1 == &x && P.act && P.act->on && P.actT > 0.4 ? 1 : 0; R.sees = near1 && late > 0.4; if (near1) R.see = P.beside1 == &x ? P.rig.hand[0]->at() : near1->eye; const bool foe = near1 && near1->team != x.team;
		if (late > 0.3 && (B.moan -= dt) < 0) { B.moan = rand(2.2, 5.2) * (1 + u); SayO o; o.rank = 5; o.radio = 0; o.loud = lerp(0.9, 0.34, u); const double r = rnd(); const char* k = near1 && u < 0.75 && r < 0.45 ? (foe && x.team == "red" ? "yield" : "help") : u < 0.45 ? (r < 0.35 ? "groan" : r < 0.6 ? "moan" : r < 0.75 ? "cough" : r < 0.88 ? "cry" : "help") : r < 0.45 ? "moan" : r < 0.8 ? "wheeze" : "cough"; g.say(&x, k, o); }
		if (late < 0.8 || m.phase == Match::PREP) continue; if (foe && near1->player && nd < 2.6 && !B.warned && P.rest < 0.5 && !P.act && (B.stood += dt) > 0.9) { B.warned = true; if (x.team == "red" && chance(0.5)) { SayO o; o.radio = 0; o.rank = 2; g.say(&P, "cuff", o); } }
		if ((B.look -= dt) > 0) continue; B.look = 0.25; for (Person* f : g.crowd) { Soldier* q = soldier(f); if (!q || q->down || q->team == x.team || q->target || q->haul || q->lost < 1.2 || std::find(B.met.begin(), B.met.end(), f) != B.met.end()) continue; const double d = flat(q->pos, c); if (d > 4.6 || !g.world.clear(q->eye, c)) continue; B.met.push_back(f);
			const Mind& M1 = *q->mind; const double k = (q->team == "red" ? 0.32 : 0.12) + M1.push * 0.25 + M1.trig * 0.15 - M1.care * 0.15; if (m.phase == Match::LIVE && q->life && chance(k)) q->life->mercy(x); else { q->shock.who = &x; q->shock.t = rand(0.5, 1.2); } } // most of them only look
	}
}
void Company::update(double dt) {
	bleeding(dt);
	Player& P = *g.me; const bool loads = !P.dead && P.act && P.act->reload; if (loads && !wasLoading && (P.sinceDanger < 9 || !m.intel[0].empty())) loading(P, 2.8); wasLoading = loads; { const bool runs = !P.dead && P.sprint > 0.5 && P.sinceDanger < 6 && !m.intel[0].empty(); if (runs && !wasRunning) moving(P); wasRunning = runs; } if (!P.dead && P.health < was - 5) ask(P); was = P.health; if (m.phase != Match::LIVE) return;
	for (size_t i = 0; i < worry.size();) { // are you all right
		Worry& W = worry[i]; Person* x = W.x; if (x->dead) { worry.erase(worry.begin() + (std::ptrdiff_t)i); continue; } Soldier* s = soldier(x); if (s && (s->target || s->phys)) W.t = std::max(W.t, 1.2); if ((W.t -= dt) > 0) { i++; continue; } Soldier* q = spare(*x, 11); if (!q || q->target || g.time < m.talk[m.side(*x)]) { W.t = rand(0.7, 1.5); if (++W.n > 12) worry.erase(worry.begin() + (std::ptrdiff_t)i); else i++; continue; } worry.erase(worry.begin() + (std::ptrdiff_t)i);
		SayO o; o.rank = 2; o.radio = 0; const double d = tell(*q, "okay", 8, o); if (d <= 0) continue; m.count("okay"); q->peer.on = true; q->peer.t = 0; q->peer.dur = 1.6; q->peer.p = x->eye; if (x->player) { g.later(d + rand(0.4, 0.8), [this] { g.me->copy(); }); continue; } g.later(d + rand(0.25, 0.6), [this, s, q] { if (!s || s->down) return; m.talk[m.side(*s)] = 0; SayO a; a.rank = 2; a.radio = 0; tell(*s, "fine", 4, a); s->peer.on = true; s->peer.t = 0; s->peer.dur = 0.8; s->peer.p = q->eye; });
	}
	for (size_t i = 0; i < gone.size();) { // answer me
		Gone& G = gone[i]; if ((G.t -= dt) > 0) { i++; continue; } Person& x = *G.x; Soldier* q = G.by && !G.by->down ? G.by : nullptr; if (!q) { double bd = 1e9; for (Person* f : m.mates(x)) if (Soldier* s = soldier(f); s && !s->down && s->pos.dist(x.pos) < bd) { bd = s->pos.dist(x.pos); q = s; } } if (!q) { gone.erase(gone.begin() + (std::ptrdiff_t)i); continue; } const int s = m.side(x);
		if (q->target || q->haul || q->phys || q->rl > 0 || g.time < m.talk[s]) { G.t = rand(0.8, 1.8); if (++G.n > 40) gone.erase(gone.begin() + (std::ptrdiff_t)i); else i++; continue; } const bool calling = !G.by || (G.n < 100 && chance(0.4));
		if (calling) { std::string k = "c_"; if (x.player) k += "twelve"; else for (char c : x.name) k += (char)std::tolower((unsigned char)c); SayO o; o.rank = 2; o.set = &x; if (s == 0 && g.me->dead) o.radio = 1; q->touch(Ge::RADIO, 2.3); const double d = g.say(q, k.c_str(), o); if (d <= 0 && G.by) { gone.erase(gone.begin() + (std::ptrdiff_t)i); continue; } m.count("calls"); m.talk[s] = g.time + std::max(d, 1.0) + 1.6; G.n = G.by ? 100 : 0; G.by = q; G.t = std::max(d, 1.0) + rand(1.8, 3.2); if (d <= 0) G.n = 100; i++; continue; }
		SayO o; o.rank = 2; m.talk[s] = 0; tell(*q, "noreply", 3, o); m.count("no answer"); q->fear = clamp(q->fear + 0.18 * (1.2 - q->nerve * 0.6), 0, 1); // and somebody may go and look for them
		Body* b = x.flesh(); if (b && b->down && !q->chase && !q->hold && !q->working() && chance(0.35 + q->mind->pack * 0.55) && !(m.dev.state == Device::SET)) { V3 a = (q->pos - b->mid).setY(0).norm().mul(0.62).add(b->mid).setY(0); if (g.world.walkable(a.x, a.z)) { q->drop(); Job K; K.p = a; K.at = b; K.near1 = 0.35; K.hold = rand(2.8, 4); K.slow = true; K.check = b; q->job = std::make_shared<Job>(K); m.count("looks for"); } } gone.erase(gone.begin() + (std::ptrdiff_t)i);
	}
}
} // namespace hw
