// What people do for somebody who is down, and what they do to a camera that is still running (deeds.js).
#include "HwRules.h"
namespace hw {
static constexpr double REACH = 0.585; static double soft(double x) { const double k = clamp(x, 0, 1); return k * k * (3 - 2 * k); } static double bearing(const V3& a, const V3& b) { return std::atan2(b.x - a.x, b.z - a.z); }
struct Shelter { V3 to; double l; };
/** Somewhere near that none of `eyes` can see, for the one who pulls and for the one who is pulled. */
static std::optional<Shelter> shelter(World& w, const V3& body, double head, const Eyes& eyes, const V3& tail) {
	struct O { double x, z, s; }; std::vector<O> L; for (int i = 0; i < 34; i++) {
		const double an = rand(6.283), d = rand(1.7, 6.4), x = body.x + std::sin(an) * d, z = body.z + std::cos(an) * d; if (!w.walkable(x, z)) continue; bool open = false; for (const V3& e : eyes) if (w.clear({x, 0.45, z}, e) || w.clear({x, 1.15, z}, e)) { open = true; break; } if (open) continue;
		L.push_back({x, z, d + std::abs(angDiff(an, head)) * 1.1 + rand(0.6)});
	} std::stable_sort(L.begin(), L.end(), [](const O& a, const O& b) { return a.s < b.s; }); if (L.size() > 4) L.resize(4);
	for (const O& o : L) { const V3 to(o.x, 0, o.z); const auto P = w.path(body, to); if (P.size() < 2) continue; double l = 0; for (size_t i = 1; i < P.size(); i++) l += flat(P[i], P[i - 1]); if (l > 8 || l > o.s * 1.7 + 1 || l < 1.5) continue;
		double tx = tail.x, tz = tail.z, x = P[0].x, z = P[0].z; for (size_t i = 1; i < P.size(); i++) { const int n = std::max(1, (int)std::ceil(flat(P[i], P[i - 1]) / 0.2)); for (int k = 1; k <= n; k++) { x = lerp(P[i - 1].x, P[i].x, (double)k / n); z = lerp(P[i - 1].z, P[i].z, (double)k / n); double q = hypot2(tx - x, tz - z); if (q == 0) q = 1; if (q > 1.1) { tx = x + (tx - x) / q * 1.1; tz = z + (tz - z) / q * 1.1; } } } // where the one who is pulled ends up, trailing behind
		bool open = false; for (const V3& e : eyes) if (w.clear({tx, 0.35, tz}, e) || w.clear({(tx + x) / 2, 0.4, (tz + z) / 2}, e)) { open = true; break; } if (open) continue; return Shelter{to, l}; }
	return {};
}
struct Stand { V3 p; double h; };
/** Where to stand to take hold: at the head, or a little round to one side of it when there is a wall. */
static std::optional<Stand> stand(const World& w, Body& o) { const V3* p = o.rag->p; const V3 q = (p[SL] + p[SR]) * 0.5; const double h = std::atan2(q.x - (p[HL].x + p[HR].x) / 2, q.z - (p[HL].z + p[HR].z) / 2); for (double t : {0.0, 0.5, -0.5, 0.95, -0.95}) { const double x = q.x + std::sin(h + t) * 0.60, z = q.z + std::cos(h + t) * 0.60; if (w.walkable(x, z)) return Stand{{x, 0, z}, h}; } return {}; }

// -------------------------------------------------------------- a friend lies in the open
bool consider(Soldier& me, Body& o) {
	Match& M = me.m; World& w = me.world; const double now = me.g.time; if (!o.rag || o.helper || me.hurts.aL > 0.4 || std::max(me.hurts.L, me.hurts.R) > 0.75 || me.rl > 0) return false; for (Person* x : M.mates(me)) if (soldier(x) && soldier(x)->haul) return false; const double d = flat(me.pos, o.mid); if (d > 12 || o.mid.y > 0.6) return false;
	Eyes E; if (o.open) E.push_back(o.openTo); for (auto& i : M.intel[M.side(me)]) if (!i.e->dead && now - i.t < 6 && E.size() < 4) { if (flat(i.p, o.mid) < 5.5) return false; E.push_back({i.p.x, 1.5, i.p.z}); }
	bool open = false; for (const V3& e : E) if (w.clear({o.mid.x, 0.5, o.mid.z}, e)) { open = true; break; } if (!open) return false; // out of sight already, or nobody to be out of sight of
	auto S = stand(w, o); if (!S) return false; const V3* p = o.rag->p; auto C = shelter(w, S->p, S->h, E, {(p[HL].x + p[HR].x) / 2, 0, (p[HL].z + p[HR].z) / 2}); if (!C) return false; me.go(S->p); if (!me.goal) return false;
	auto H = std::make_shared<Haul>(); H->who = &o; H->to = C->to; H->eyes = E; me.haul = H; o.helper = &me; me.drop(); me.running = true; me.ears = 0; M.count("haul"); SayO how; how.rank = 2; me.g.say(&me, "drag", how); return true;
}
static void unhand(Soldier& me) { auto U = me.shut; me.shut.reset(); me.goal.reset(); if (me.gest && me.gest->what == Ge::SHUT) { me.gest->dur = me.gest->t; me.gest->off = true; } if (U->g->state == Guest::NEAR) U->g->state = Guest::NONE; }
void letGo(Soldier& me) {
	if (me.shut) unhand(me); auto H = me.haul; if (!H) return; me.haul.reset(); me.goal.reset(); me.way.reset(); Body* o = H->who; if (o->helper == &me) o->helper = nullptr; if (o->rag && o->rag->held) o->rag->release(); if (me.gest && me.gest->what == Ge::HAUL) { Gest& G = *me.gest; G.dur = G.t; G.off = true; me.rig.fingers(0, HOOK, TH_FLAT); }
}
/** One heave: breath, cloth, grit under the back. */
static void heave(Soldier& me, Haul& H) {
	Body& o = *H.who; Audio& A = me.g.audio; const double k = rand(0.8, 1.1); Snd s; s.gain = 0.85 * k; s.pos = o.mid; s.wet = 0.6; s.rate = rand(0.92, 1.08); A.play("drag", s); if (chance(0.5)) { Snd q; q.gain = 0.4; q.pos = o.mid; q.wet = 0.5; q.rate = rand(0.8, 1); A.play("gear", q); } H.n++;
	SayO how; how.rank = 1; if (H.n == 2 && chance(0.6)) me.g.say(&me, "pull", how); else if (chance(0.45)) me.g.say(&me, "haul"); me.sp.p.kick(-0.9); me.sp.s.kick(-0.5);
}
std::optional<Will> rescue(Soldier& me, double dt) {
	auto keep = me.haul; Haul& H = *keep; Body& o = *H.who; Ragdoll* R = o.rag.get(); World& w = me.world; Person* T = me.target; H.t += dt; if (!R || !o.down || me.hurts.aL > 0.4) { letGo(me); return {}; }
	const double face = bearing(me.pos, o.mid); V3 look(o.mid.x, 0, o.mid.z); const bool aim = true; auto stop = [&]() -> std::optional<Will> { letGo(me); return {}; };
	if (T && me.seen) { // they are here. Close, or somewhere the gun cannot be while the other hand is busy: let go and fight
		const double y = angDiff(bearing(me.pos, T->pos), face); if (me.dist < 6 || (H.ph == Haul::GO && me.dist < 14) || std::abs(y) > 1.0 || me.left() < 2) return stop(); if (H.ph != Haul::GRAB) look = T->pos;
		if (me.react <= 0 && me.shotT <= 0 && me.raise > 0.86 && std::abs(angDiff(bearing(me.pos, T->pos), me.aimYaw)) < 0.10 + 0.5 / std::max(1.0, me.dist) && me.lane(T->aimAt())) me.shoot();
	} else { const double y = angDiff(bearing(me.pos, H.eyes[0]), face); if (H.ph != Haul::GRAB && std::abs(y) < 1.0) { const double h = face + clamp(y, -0.62, 0.62); look = {me.pos.x + std::sin(h) * 6, 0, me.pos.z + std::cos(h) * 6}; } }
	if (H.ph == Haul::GO) {
		me.running = true; me.way.reset(); me.low = damp(me.low, 0.55, 3, dt); auto S = stand(w, o); if (!S || H.t > 7) return stop(); if (!me.goal || flat(*me.goal, S->p) > 0.35) me.go(S->p); if (!me.goal && flat(me.pos, S->p) > 0.4) return stop();
		if (flat(me.pos, S->p) < 0.24 || me.follow()) { me.goal.reset(); H.ph = Haul::GRAB; H.t = 0; me.running = false; return Will(0, look, false); } const double d = flat(me.pos, S->p); Will W(d > 1.6 ? 2.9 : lerp(1.1, 2.2, clamp(d / 1.6, 0, 1)), false); if (d < 1.4) { W.look = look; W.looks = true; } return W;
	}
	me.low = damp(me.low, 1, 9, dt); auto shoulder = [&] { return me.rig.upper[0]->at(); };
	if (H.ph == Haul::GRAB) {
		Gest* G = me.gest.get(); if (H.t > 3.2 || (G && G->what != Ge::HAUL && H.t > 1.2)) return stop();
		if (!G && me.low > 0.55 && std::abs(angDiff(face, me.yaw)) < 0.7) { double best = 0, bs = 1e9; for (double s : {1.0, -1.0}) { const V3 a = strapOf(o, s); const double d = a.dist(shoulder()) - a.y * 0.6; if (d < bs) { bs = d; best = s; } } H.side = best; me.gest = std::make_unique<Gest>(); me.gest->what = Ge::HAUL; me.gest->dur = 1e9; me.gest->who = &o; me.gest->side = best; me.fid.n = -1; me.rig.fingers(0, HOOK, TH_FLAT); }
		// The rest looks at the hand as it was before this frame, the way the web game does.
		const bool mine = G && G->what == Ge::HAUL; me.way.reset(); if (mine) { const V3 a = strapOf(o, H.side), b = shoulder(); if (a.dist(b) > 0.60 + std::min(0.08, me.speed * 0.25) && G->t > 0.3 && !G->fist && H.t < 2.0) { me.way = normV(V3(a.x - b.x, 0, a.z - b.z)); return Will(0.75, look, aim); } } // half a step closer, until the arm is long enough
		if (mine && G->t > 0.34) { G->shut = std::min(1.0, G->shut + dt * 7); if (!G->fist && G->shut > 0.3) { G->fist = true; me.rig.fingers(0, FIST, TH_FIST); Snd s; s.gain = 0.9; s.pos = o.mid; s.wet = 0.5; s.rate = 0.8; me.g.audio.play("cloth", s); s.gain = 0.5; s.rate = 1; me.g.audio.play("gear", s); } if (G->shut >= 1 && G->t > 0.6) { hangBy(*R, H.side, strapOf(o, H.side), H.tow); H.ph = Haul::PULL; H.t = 0; me.go(H.to); if (!me.goal) return stop(); } }
		return Will(0, look, aim);
	}
	Tow* h = R->held; if (!h) return stop(); const V3* p = R->p;
	if (H.ph == Haul::PULL) {
		// A trailer: the weight can only follow the way it is lying, so the one in front goes round in a curve.
		if (!me.goal && flat(me.pos, H.to) > 0.6 && ++H.again < 6) me.go(H.to); // something else made them forget the way
		if (!me.goal || me.follow()) { me.goal.reset(); H.ph = Haul::DROP; H.t = 0; } else {
			const V3 P = me.path[std::min(me.pi, me.path.size() - 1)]; const double out = std::atan2(me.pos.x - (p[HL].x + p[HR].x) / 2, me.pos.z - (p[HL].z + p[HR].z) / 2), want = bearing(me.pos, P), go1 = out + clamp(angDiff(want, out), -1.05, 1.05); H.way = !H.hasWay ? out : H.way + clamp(angDiff(go1, H.way), -dt * 2.2, dt * 2.2); H.hasWay = true; me.way = V3(std::sin(H.way), 0, std::cos(H.way));
			// Not a steady tow: set the feet, heave, set the feet again.
			H.beat += dt * lerp(1.0, 1.35, me.nerve) * (R->linger > 0 ? 1 : 0.94); if (H.beat >= 1) { H.beat -= 1; heave(me, H); } const double e = std::max(0.0, std::sin(H.beat * PI * 1.55)); H.pull = damp(H.pull, H.beat < 0.645 ? e : 0, 14, dt);
		}
		if (!H.hasLast) { H.last = me.pos; H.hasLast = true; } const double s = flat(me.pos, H.last); H.gone += s; H.last = me.pos; H.slow = s < dt * 0.10 ? H.slow + dt : 0; if (H.slow > 1.6 || H.t > 14 || h->off > 0.62) return stop();
	} else H.pull = damp(H.pull, 0, 8, dt);
	const double f = std::atan2(p[HL].x + p[HR].x - 2 * me.pos.x, p[HL].z + p[HR].z - 2 * me.pos.z), low1 = H.ph == Haul::DROP ? soft(H.t / 0.55) : 0;
	h->to = {me.pos.x + std::sin(f) * (0.57 - H.pull * 0.05) + std::cos(f) * 0.07, lerp(0.36 + H.pull * 0.06, 0.14, low1), me.pos.z + std::cos(f) * (0.57 - H.pull * 0.05) - std::sin(f) * 0.07}; { const V3 b = shoulder().with(me.vel, dt); V3 a = h->to - b; if (a.len() > REACH) h->to = b + normV(a) * REACH; } h->k = std::min(1.0, h->k + dt * 3.5);
	R->update(dt); o.g.host.fall(*R, dt); o.pos = {p[0].x, 0, p[0].z}; me.g.fx.smear(o);
	if (H.ph == Haul::DROP) { if (H.t > 0.6) { letGo(me); me.m.count("hauled"); Job J; J.p = me.pos; J.at = &o; J.near1 = 9; J.hold = rand(2.6, 3.6); J.check = &o; J.safe = true; me.job = std::make_shared<Job>(J); me.arrived = true; me.holdT = J.hold; me.kneel = 0; } return Will(0, look, aim); }
	return Will((0.34 + H.pull * 0.95) * clamp(1.35 - h->off * 5, 0.15, 1), look, aim);
}

// -------------------------------------------------------------- a camera that is still running
static const V3 AHEAD{0, 0, -1};
/** Somewhere to crouch beside the lens, in front of it if it can be done, and not on top of whoever wears it. */
static std::optional<V3> beside(const World& w, const ChestCam& C, const Ragdoll& R, const V3& from) {
	const V3 &L = C.p, F = C.q * AHEAD; const double h = std::atan2(from.x - L.x, from.z - L.z); std::optional<V3> best; double bs = 0.05;
	for (int i = 0; i < 20; i++) {
		const double an = i / 20.0 * 6.283, sx = std::sin(an), sz = std::cos(an), x = L.x + sx * 0.56, z = L.z + sz * 0.56, see = sx * F.x + sz * F.z; if ((F.y < 0.45 && see < 0.25) || !w.walkable(x, z)) continue; double d = 9; for (const V3& o : R.p) d = std::min(d, hypot2(o.x - x, o.z - z)); if (d < 0.20 || !w.clear({x, 0.8, z}, {L.x, L.y + 0.14, L.z})) continue;
		const double s = 1 + see * 1.1 + std::cos(angDiff(an, h)) * 0.3 + std::min(d, 0.4) * 1.2; if (s > bs) { bs = s; best = V3(x, 0, z); }
	} return best;
}
/** Asked every frame. Nothing, NEAR while somebody is on their way, DARK once there is nothing left to see. */
int visit(Match& M, double dt) {
	Player& P = *M.g.me; Body* B = P.flesh(); if (!P.dead || !B || !B->rag) { M.guest.reset(); return Guest::NONE; } ChestCam& C = P.shell->cam; auto G = M.guest; if (!G || G->of != B->rag.get()) { G = M.guest = std::make_shared<Guest>(); G->of = B->rag.get(); G->will = !M.shutOnce || chance(0.6); }
	if (G->who) { if (G->state == Guest::NEAR && !(G->who->shut && G->who->shut->g == G)) { G->state = Guest::NONE; G->will = false; G->who = nullptr; } return G->state; }
	if (!G->will || G->state != Guest::NONE || M.watch || B->helper || P.deadT < 0.9 || (C.still < 0.12 && P.deadT < 1.8) || (G->t -= dt) > 0) return Guest::NONE; G->t = 0.3; if ((C.q * AHEAD).y < -0.12 || C.cover > 0.3 || C.p.y > 0.7) return Guest::NONE;
	Person* by = B->openBy; std::vector<Soldier*> L; for (Person* x : M.up[1 - M.side(P)]) { Soldier* h = soldier(x); if (h && !h->down && h->armed && !h->haul && !h->target && !h->phys && h->hurts.aL < 0.4 && std::max(h->hurts.L, h->hurts.R) < 0.6 && !h->working() && flat(h->pos, C.p) < (M.phase == Match::POST ? 12 : 16)) L.push_back(h); }
	auto far1 = [&](Soldier* x) { return flat(x->pos, C.p) - (x == by ? 4 : 0); }; std::stable_sort(L.begin(), L.end(), [&](Soldier* a, Soldier* b) { return far1(a) < far1(b); }); if (L.size() > 3) L.resize(3);
	for (Soldier* h : L) { auto S = beside(M.w, C, *B->rag, h->pos); if (!S) return Guest::NONE; h->go(*S); if (!h->goal) continue; double l = 0; for (size_t i = 1; i < h->path.size(); i++) l += flat(h->path[i], h->path[i - 1]); if (l > 18) { h->goal.reset(); continue; }
		auto U = std::make_shared<Shut>(); U->g = G; U->S = *S; U->L = C.p; h->shut = U; h->drop(); h->running = false; G->who = h; G->state = Guest::NEAR; M.shutOnce = true; M.count("visit"); return Guest::NEAR; }
	return Guest::NONE;
}
/** The one who comes. Same answer as `rescue`: legs, eyes, gun. */
std::optional<Will> smother(Soldier& me, double dt) {
	auto keep = me.shut; Shut& U = *keep; Game& g = me.g; Match& M = me.m; Player& P = *g.me; Body* B = P.flesh(); ChestCam& C = P.shell->cam; World& w = me.world; U.t += dt; auto stop = [&]() -> std::optional<Will> { unhand(me); return {}; }; if (!P.dead || !B || !B->rag || B->rag.get() != U.g->of || (me.target && me.seen) || me.hurts.aL > 0.4 || B->helper || (M.watch && U.ph != Shut::HOLD)) return stop();
	const V3 look(C.p.x, 0, C.p.z); const double d = flat(me.pos, U.S);
	if (U.ph == Shut::GO) {
		if (U.L.dist2(C.p) > 0.012 && (C.still > 0.1 || d < 1)) { U.L = C.p; std::optional<V3> S; if ((C.q * AHEAD).y > -0.15 && C.cover < 0.4) S = beside(w, C, *B->rag, me.pos); if (!S) return stop(); U.S = *S; me.go(*S); }
		if (U.t > 13) return stop(); if (d < 0.16 || (!me.goal && d < 0.45) || (me.goal && me.follow())) { me.goal.reset(); U.ph = Shut::BEND; U.t = 0; return Will(0, look, false); } if (!me.goal) { me.go(U.S); if (!me.goal) return stop(); }
		me.running = d > 7; Will W(d > 7 ? 2.9 : d > 4.5 ? 2.0 : lerp(0.7, 1.55, clamp(d / 3, 0, 1)), d < 7 || me.alertT > 0); if (d < 4.5) { W.look = look; W.looks = true; } return W; // gun on the one who is down, all the way in
	}
	if (!U.hasLow) { U.low = me.low; U.hasLow = true; } me.low = U.low = damp(U.low, 1, 3.6, dt); Gest* G = me.gest.get();
	if (U.ph == Shut::BEND) { // down on the haunches, a look at the little light
		if (!U.said && U.t > 0.35) { U.said = true; SayO how; how.rank = 3; how.sub = 1; g.say(&me, "lens", how); } if (U.t > 0.55 && !G && me.low > 0.8 && !(me.rl > 0)) { me.gest = std::make_unique<Gest>(); me.gest->what = Ge::SHUT; me.gest->dur = 1e9; me.gest->gap = 0.27; me.fid.n = -1; me.rig.fingers(0, PALM_OPEN, TH_FLAT); U.ph = Shut::REACH; U.t = 0; } if (U.t > 3) return stop(); return Will(0, look, false);
	}
	if (!G || G->what != Ge::SHUT) return stop();
	G->gap = lerp(0.27, 0.034, soft((U.t - 0.30) / 0.72)); C.hand = clamp((0.135 - G->gap) / 0.085, 0, 1);
	if (U.ph == Shut::REACH && G->gap < 0.062) { U.ph = Shut::HOLD; U.k = 0; me.rig.fingers(0, CUP, TH_FLAT); g.audio.knock("palm", 1.5, rand(0.9, 1.05)); g.audio.knock("cloth", 0.9, 0.8, 0.12); C.sp.kick(rand(-2.2, -1.2)); C.sy.kick(rand(-1.2, 1.2)); C.sr.kick(rand(-1.4, 1.4)); }
	if (U.ph == Shut::HOLD) { U.k += dt; C.hand = 1; if ((U.n -= dt) < 0) { U.n = rand(0.14, 0.4); C.sr.kick(rand(-0.7, 0.7)); const char* s = chance(0.6) ? "cloth" : "tick"; const double a = rand(0.3, 0.7); g.audio.knock(s, a, rand(0.7, 1)); } if (U.k > 1.25) U.g->state = Guest::DARK; if (U.k > 1.6 && M.phase == Match::LIVE) return stop(); }
	return Will(0, look, false);
}
} // namespace hw
