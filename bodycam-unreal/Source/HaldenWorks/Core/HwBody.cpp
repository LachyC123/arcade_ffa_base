#include "HwBody.h"
namespace hw {
static constexpr Q4 X2FWD{0, -0.70710678118654752, 0, 0.70710678118654752}; // a quarter turn: gun +X onto a body's +Z
static const double RELAXED[4][3] = {{18, 24, 14}, {24, 30, 16}, {28, 34, 18}, {32, 38, 20}}, TH_R[3][3] = {{0.6, 0.45, 0.55}, {0.85, 0.3, 0.4}, {0.95, 0.15, 0.25}}, FLAT[4][3] = {{4, 6, 4}, {4, 6, 4}, {5, 7, 4}, {7, 9, 5}}, LIMP[4][3] = {{16, 24, 14}, {22, 30, 16}, {26, 34, 18}, {30, 38, 20}}, FINGER[4][3] = {{2, 5, 3}, {66, 92, 54}, {72, 94, 56}, {76, 92, 58}};
extern const double FIST[4][3] = {{64, 92, 54}, {68, 94, 56}, {72, 94, 58}, {76, 92, 58}}, TH_FIST[3][3] = {{0.50, 0.42, 0.76}, {0.74, -0.10, 0.66}, {0.40, -0.62, 0.68}}, HOOK[4][3] = {{26, 40, 24}, {28, 42, 24}, {30, 44, 26}, {32, 44, 28}}, TH_FLAT[3][3] = {{0.55, 0.62, 0.45}, {0.85, 0.30, 0.35}, {0.95, 0.10, 0.25}}, PALM_OPEN[4][3] = {{8, 14, 8}, {6, 12, 8}, {8, 14, 8}, {13, 18, 10}}, CUP[4][3] = {{20, 26, 14}, {18, 24, 14}, {20, 26, 14}, {24, 30, 16}};
// The head is tested first, it wins over the neck and shoulders, and it always kills.
static constexpr V3 HEAD0{0, 0.045, 0.026}, HEAD1{0, 0.132, 0.016};
struct Vol { const char *a, *b; double r, dmg; int i; }; // bone to bone, radius, damage, point of the falling body
static const Vol VOL[11] = {{"Spine2", "Neck", 0.155, 74, 1}, {"Spine", "Spine2", 0.165, 62, 1}, {"Pelvis", "Spine", 0.155, 54, 0}, {"L_UpperArm", "L_Forearm", 0.062, 30, 5}, {"R_UpperArm", "R_Forearm", 0.062, 34, 6}, {"L_Forearm", "L_Hand", 0.05, 26, 7}, {"R_Forearm", "R_Hand", 0.05, 30, 8}, {"L_Thigh", "L_Calf", 0.088, 40, 11}, {"R_Thigh", "R_Calf", 0.088, 40, 12}, {"L_Calf", "L_Foot", 0.062, 32, 13}, {"R_Calf", "R_Foot", 0.062, 32, 14}};
static const int GCLIP[5] = {Body::C_WALK, Body::C_FAST, Body::C_RUN, Body::C_SPRINT, Body::C_LIMP};
/** Things a body does by itself: how far each lets go of the gun with the left hand and lets the arms hang. */
static double freeOf(int n) { return n == Body::C_FRET || n == Body::C_LEG ? 0.9 : n == Body::C_ARMS ? 1 : 0; }
static bool busyHand(const Gest* g) { return g && !g->off && (g->what == Ge::HAUL || g->what == Ge::SHUT); }

Body::Body(Game& game, const std::string& model, const V3& at, double yaw0, bool helmet, bool goggles) : g(game), world(game.world), rig(game.people.bodies.at(model)), mixer(rig, game.people), legs(rig), nick(model) {
	headR = helmet ? 0.134 : 0.110; visor = goggles; for (auto& a : mixer.acts) { a.weight = 0; a.time = rand(a.clip->dur); } W[C_IDLE] = 1; pos = home = at; yaw = aimYaw = lookYaw = seek = yaw0;
	for (int c : GCLIP) mixer.acts[(size_t)c].scale = 0; ph = rand(1); glance.t = rand(1, 3); br = rand(1); fear = rand(0.05, 0.35); nerve = rand(0.2, 1); skill = rand(0.55, 1); think = rand(1); wait = rand(1, 6); { const int k[3] = {C_IDLE, C_LOOK, C_NERVOUS}; idleClip = k[(int)(rnd() * 3)]; } seed = rand(100); man = Manner::make(); magHome = M4::comp(gun.magAt, gun.magQ); fingerPose(); animate(0.016);
}
Person* Body::foe() { return g.me; }
void Body::fingerPose() {
	if (busyHand(gest.get())) return; const bool up = state != Mood::IDLE; if (armed && arm) { const Make& K = make(arm); rig.fingers(1, K.curlR, K.thumbR, K.splay); rig.fingers(0, K.curlL, K.thumbL, 12); return; }
	if (armed) { rig.fingers(1, CURL_TRIGGER, THUMB[1], GUN_SPLAY[1]); rig.fingers(0, raise > 0.3 || up ? CURL[0] : RELAXED, up ? THUMB[0] : TH_R); } else for (int s = 0; s < 2; s++) rig.fingers(s, FLAT, TH_R);
}
void Body::dropGun(const V3& v) { if (!armed) return; armed = false; gunSeen = false; g.host.drop(dropped(arm, sg).c_str(), gunM, v); if (shell) { shell = false; g.host.drop("shell", shellM, v * 0.5); } fingerPose(); }

// -------------------------------------------------------------- which way everything points
void Body::orient(double dt, const V3* look, bool aim, bool hot) {
	Person* P = foe(); const double k = turnK != 0 ? turnK : 1; const bool moving = speed > 0.35; const double mvYaw = std::atan2(vel.x, vel.z); double tgt = look ? std::atan2(look->x - pos.x, look->z - pos.z) : moving ? mvYaw : state == Mood::IDLE ? homeYaw.value_or(yaw) : aimYaw;
	if (!look && !moving) tgt += noise1(g.time * 0.23, seed) * 0.75; if (moving) homeYaw = mvYaw;
	Glance& G = glance; if ((G.t -= dt) < 0) {
		const double w = hot ? 0.35 : moving ? 0.8 : 0.95; if (hot && seen) { G.yaw = G.pitch = 0; G.t = 0.3; } else if (chance(0.5)) { G.yaw = 0; G.pitch = rand(-0.05, 0.05); G.t = rand(0.5, hot || aim ? 1.5 : 2.6); }
		else { G.yaw = rand(-w, w); G.pitch = rand(-0.10, 0.16); G.t = rand(0.35, 1.2); if (fl.heat > 0.15 && !look && moving && chance(0.6)) G.yaw = clamp(angDiff(std::atan2(last.x - pos.x, last.z - pos.z), tgt), -1.15, 1.15); }
	}
	if (peer.on) { if ((peer.t -= dt) < -peer.dur) peer.on = false; else if (peer.t < 0 && !(hot && seen)) { G.yaw = clamp(angDiff(std::atan2(peer.p.x - pos.x, peer.p.z - pos.z), tgt), -1.2, 1.2); G.pitch = 0; G.t = 0.1; } } if (hot && seen) G.yaw = G.pitch = 0;
	lookYaw = swing(head, lookYaw, tgt + G.yaw, hot ? 22 : 13, 0.95, 9, dt); lookPitch = damp(lookPitch, G.pitch, 9, dt);
	seek += angDiff(tgt, seek) * (1 - std::exp(-dt * (hot ? 18 : 8))); aimYaw = swing(trunk, aimYaw, seek, (hot ? 11.5 : 5.6) * k, 0.84, (hot ? 7.6 : 3.4) * k, dt);
	aimPitch = damp(aimPitch, look && seen && P ? std::atan2(P->aimAt().y - 1.45, std::max(1.0, dist)) : downAim, 7, dt);
	if (moving) { // hips halfway between where we look and where we go; past a quarter turn it is easier to walk backwards
		const double go1 = angDiff(mvYaw, aimYaw), A = std::abs(go1); const bool ahead = speed > (fm.k > 0.5 ? 2.75 : 2.15) || !(aim || look); if (back ? A < 1.4 || ahead : A > 1.9 && !ahead) back = !back; if (ahead && A > 1.5) aim = false;
		yaw = swing(hip, yaw, ahead ? mvYaw : aimYaw + (back ? angDiff(go1, PI) : go1) * lerp(0.5, 0.14, fm.k), 8.5, 0.95, 6, dt);
	} else {
		const double stand = arm ? aimYaw - 0.38 * raise * (1 - fm.k) : aimYaw; back = false; const double A = std::abs(angDiff(stand, yaw)); square = A > 0.24 ? square + dt : 0; if (A > 0.62 || square > 1.3) turning = true; else if (A < 0.07) turning = false;
		yaw = swing(hip, yaw, turning ? stand : yaw, hot ? 8.5 : 5, 1, 3.8, dt);
	}
	const double w = (hot ? 11 : 6.5) * (1 - hurts.aR * 0.35); rv += ((aim && armed ? 1 : 0) - raise) * w * w * dt - 1.6 * w * rv * dt; raise = clamp(raise + rv * dt, 0, 1.04);
}
/** Something bangs or cracks past: shoulders up, head down, knees give. Mostly over in half a second. */
void Body::startle(double k) { if (k < 0.08 || (jolt.t < 0.4 && k <= jolt.k)) return; jolt.t = 0; jolt.k = std::min(1.0, k); fid.n = -1; sp.gy.kick(rand(-1.6, 1.6) * k); }
/**
 * A bullet has gone by, or into the wall beside them. The body gets out of the way by itself: away from that side, down, arms in,
 * and a hand up in front of the face if there is one to spare. Then they look where it came from.
 */
double Body::flinch(double k, const Close* at) {
	const double rx = std::cos(aimYaw), rz = -std::sin(aimYaw); double lat = 0; bool high = true; if (at) { V3 h = rig.head->at(); lat = (at->p.x - h.x) * rx + (at->p.z - h.z) * rz; high = at->p.y > h.y - 0.55; }
	const double n = fl.add(k, lat, high, man); if (n == 0 || phys) return 0; double s = sign(lat); if (s == 0) s = chance(0.5) ? -1 : 1; fid.n = -1; sp.gy.kick(rand(-1.8, 1.8) * n);
	if (speed > 1.9) { spurt = rand(0.7, 1.9); sp.p.kick(rand(1, 4.5) * n); sp.r.kick(s * rand(0.5, 3) * n); vel.mul(1 - 0.16 * n * rnd()); const double j = -s * rand(0.2, 1.1) * n; vel.x += rx * j; vel.z += rz * j; }
	else if (!(hk > 0.1)) { const double j = rand(0.35, 1.05) * n; vel.x -= rx * s * j; vel.z -= rz * s * j; }
	if (n > 0.45 && chance(man.hand * (at && at->wall ? 0.8 : 0.4))) { Gest o; o.side = s; touch(Ge::GUARD, rand(0.05, 0.38), o); }
	if (at && !peer.on) { peer.on = true; peer.t = rand(0.28, 0.75); peer.dur = rand(0.35, 1.1); peer.p = at->from; } return n;
}
/** Plays one of the little things from the clips once. */
void Body::fidget(int n) { if (fid.n >= 0) return; mixer.acts[(size_t)n].time = 0; fid = {n, 0, std::min(8.0, mixer.acts[(size_t)n].clip->dur)}; }
void Body::strafe() { const double s = chance(0.5) ? 1 : -1, d = rand(1, 2.6); V3 p{pos.x + std::cos(aimYaw) * s * d, 0, pos.z - std::sin(aimYaw) * s * d}; if (world.walkable(p.x, p.z)) go(p); }
void Body::press(Person& P) { V3 p = lerpV(pos, P.pos, rand(0.2, 0.45)); if (world.walkable(p.x, p.z)) go(p); }

void Body::steer(double dt, double want) {
	const bool run = want > 2.2, near1 = goal && !path.empty(); spurt = std::max(0.0, spurt - dt); if (want > 0) want *= man.pace * (run ? 1.12 + 0.20 * fl.heat + (spurt > 0 ? 0.10 : 0) - exert * 0.10 : 1);
	if (run && near1 && !way) { // nobody takes a corner at full speed, or stops on a coin
		const auto& L = path; const size_t i = std::min(pi, L.size() - 1); const V3& p = L[i]; double left = hypot2(p.x - pos.x, p.z - pos.z); if (i + 1 < L.size() && left < 1.3) { const V3& n = L[i + 1]; const double an = std::abs(angDiff(std::atan2(n.x - p.x, n.z - p.z), std::atan2(p.x - pos.x, p.z - pos.z))); want *= 1 - 0.42 * clamp((an - 0.45) / 1.3, 0, 1) * (1 - left / 1.3); }
		for (size_t k = i + 1; k < L.size() && left < 2.2; k++) left += hypot2(L[k].x - L[k - 1].x, L[k].z - L[k - 1].z); want = std::min(want, std::sqrt(11 * left) + 0.7);
	}
	const double bad = std::max(hurts.L, hurts.R); if (bad > 0.1) want = std::min(want, lerp(2.6, 1.15, bad));
	V3 a; if (way && want > 0) a = *way * want; else if (near1 && want > 0) { const V3& p = path[std::min(pi, path.size() - 1)]; a.set(p.x - pos.x, 0, p.z - pos.z); if (a.len2() > 1e-4) a.norm().mul(want); }
	for (Person* h : g.crowd) if (h != this && !h->down) { V3 b = (pos - h->pos).setY(0); const double d = b.len(); if (d < 0.7 && d > 1e-3) a.addK(b, (0.7 - d) * 2 / d); }
	{ const bool up = a.len2() > vel.len2(); const double k = 1 - std::exp(-dt * (up ? 4.6 : 6.5)), dx = (a.x - vel.x) * k, dz = (a.z - vel.z) * k, l = hypot2(dx, dz), top = (up ? 7 : 10) * dt, s = l > top ? top / l : 1; vel.x += dx * s; vel.z += dz * s; }
	const double ox = pos.x, oz = pos.z; pos.x += vel.x * dt; pos.z += vel.z * dt; world.resolve(pos, 0.24, 0.3, 1.6); g.host.walk(pos, vel, dt); if (g.doors) { const double held = g.doors->walk(*this, dt, 0.24); if (held != 0) vel.mul(std::exp(-dt * held * 7)); } speed = damp(speed, hypot2(pos.x - ox, pos.z - oz) / std::max(dt, 1e-3), 10, dt);
	if (goal && speed < 0.15) { if ((stuck += dt) > 1.2) { stuck = 0; goal.reset(); running = false; } } else stuck = 0;
}

// -------------------------------------------------------------- the gun
/** `at`: a place to keep somebody's head down, instead of somebody. */
void Body::shoot(const V3* at) {
	if (arm) return arm == SHOTGUN ? blast(at) : snipe(at);
	Person* P = foe(); shotAt = g.time; const M4 M = gunM; const V3 o = M * MUZZLE; V3 t = at ? *at : P->aimAt(); t.y += rand(-0.17, 0.17); const double one = std::max({hurts.aL, hurts.aR * 0.8, hk * 0.9}), s = (0.052 / skill) * (1 + fear * 0.8) * (1 + one * 0.55) * (speed > 0.6 ? 1.5 : 1) * (seenT < 1.2 ? 1.65 : 1) * (P && P->speed > 2 ? 1.35 : 1) + fireErr; V3 d = t.sub(o).norm();
	d.x += gauss() * s * 0.5; d.y += gauss() * s * 0.38; d.z += gauss() * s * 0.5; d.norm(); fired++; gun.fire(false); sp.g.kick(5.5 * (1 + one * 0.6)); sp.p.kick(-rand(0.9, 1.6)); sp.gy.kick(rand(-0.4, 0.4)); fireErr = std::min(0.045, fireErr + 0.012);
	const Q4 q = Q4::rot(M); g.dazzle(o, g.fx.muzzle(o, q, false)); g.fx.casing(M * EJECT, normV(q * V3(0, 0.4, 1)), vel); g.audio.farShot(o); g.noise(pos, 40, "shot", this); if (g.me) g.me->heardShot(this); g.bullet(o, d, *this); rhythm(at); if (--mag <= 0) reload();
}
void Body::issue(int which) { arm = big = which; mag = which == SHOTGUN ? pump::TUBE + 1 : rifle::MAG; rfl = {}; sg = {}; magHome = M4::comp(rifle::MAG_AT, Q4()); fingerPose(); }
/** One load of buckshot, into the middle of whoever it is, because at this distance there is no need for more. Then the left hand throws the fore-end while the barrel is still on its way down. */
void Body::blast(const V3* at) {
	Person* P = foe(); const M4 M = gunM; const Q4 q = Q4::rot(M); const V3 o = M * pump::MUZZLE; if (working() || !sg.shut() || !sg.live || dk > 0.3 || !world.clear({eye.x, eye.y - 0.06, eye.z}, o)) { shotT = 0.15; return; }
	V3 t = at ? *at : P->aimAt(); t.y += rand(-0.15, 0.13); const double s = (0.034 / skill) * (1 + fear * 0.9) * (1 + std::max({hurts.aL, hurts.aR, hk}) * 0.8) * (speed > 0.6 ? 1.5 : 1) * (seenT < 0.9 ? 1.6 : 1) * (P && P->speed > 2 ? 1.35 : 1); V3 d = t.sub(o).norm(); d.x += gauss() * s * 0.5; d.y += gauss() * s * 0.4; d.z += gauss() * s * 0.5; d.norm();
	shotAt = g.time; fired++; mag--; sg.trig = 1; sg.hull = true; sg.live = false; sp.g.kick(rand(9, 12)); sp.p.kick(-rand(4.4, 6.2)); sp.y.kick(-rand(1.3, 2.9)); sp.r.kick(rand(0.6, 2.0)); sp.s.kick(rand(1.0, 1.9)); vel.addK({std::sin(aimYaw), 0, std::cos(aimYaw)}, -rand(0.20, 0.44) * (1 - low * 0.5)); sp.gy.kick(rand(-0.8, 0.3));
	g.dazzle(o, g.fx.boom(o, q, false)); g.fx.wad(o, d, vel); g.audio.farShotgun(o); g.noise(pos, 55, "shot", this); if (g.me) g.me->heardShot(this); stroke = mag > 0 ? rifle::FULL : rifle::OPEN; boltLen = rand(0.40, 0.58) * (1 + std::max(hurts.aL, fear * 0.25)) / lerp(0.9, 1.1, skill); boltAt = -rand(0.09, 0.24);
	g.volley(o, d, *this); rhythm(at); shotT = std::max(shotT, boltLen - boltAt + 0.06); if (mag <= 0 && !down) reload();
}
/** The fore-end. The empty hull goes out at the back of the stroke, and with nothing left in the tube it stays there. */
void Body::pumping(double dt) {
	sg.trig = std::max(0.0, sg.trig - dt * 7); sg.w = gunM; const double up = shell && feedU > 0.62 && sg.shut() ? 1 : 0; if (!working()) { sg.lift = damp(sg.lift, up, 22, dt); return; }
	const double was = boltAt / boltLen; boltAt += dt; const double u = boltAt / boltLen; if (u <= 0) return; const Q4 q = Q4::rot(gunM); auto at = [&](double t) { return was < t && u >= t; }; auto heard = [&](const char* n, double k) { g.audio.play(n, {.gain = k * rand(0.85, 1.1), .pos = gunM * V3(0.30, 0.03, 0), .wet = 0.7, .rate = rand(0.96, 1.04)}); };
	const double back1 = stroke == rifle::FULL ? 0.42 : 0.70; if (stroke != rifle::SHUT) { if (at(back1 * 0.25)) heard("pumpBack", 0.9); if (at(back1)) { sp.g.kick(-0.7); if (sg.hull) { sg.hull = false; g.fx.hull(gunM * pump::PORT, q * normV({-0.28, 0.44, 1}) * rand(1.6, 2.5), vel, q); } sg.riding = mag > 0 && stroke == rifle::FULL; } }
	if (stroke != rifle::OPEN) { if (at(stroke == rifle::FULL ? 0.55 : 0.30)) heard("pumpHome", 0.9); if (at(stroke == rifle::FULL ? 0.83 : 0.75)) { sp.g.kick(0.6); sg.live = mag > 0; } }
	sg.back = pump::drawn(stroke, u); sg.lift = sg.riding ? smooth(clamp((1 - sg.back) / 0.42, 0, 1)) * (1 - smooth(clamp((0.12 - sg.back) / 0.12, 0, 1))) : 0; if (u >= 1) { boltLen = 0; sg.back = stroke == rifle::OPEN ? 1 : 0; sg.riding = false; }
}
/** The next one. Fresh: the hand comes from the fore-end; otherwise it is already down there. */
void Body::nextShell(bool fresh) { first = fresh; rlen = rl = rand(0.60, 0.84) * (fresh ? 1.22 : 1) * (sg.side > 0 ? 1 : 1.25) * (1 + std::max(hurts.aL, hurts.aR * 0.5) * 0.7 + fear * 0.12) / lerp(0.88, 1.12, skill); shell = false; feedU = 0; }
/** Shell by shell, and between any two of them there is time to think better of it. With somebody in front of them they stop and use what they have. */
bool Body::filling(double dt, Load& o) {
	fillK = damp(fillK, rl > 0 ? 1 : 0, 8, dt); o.dip = fillK; if (!(rl > 0) || working()) return false; const double was = feedU; rl -= dt; const double u = feedU = clamp(1 - rl / rlen, 0, 1); const bool port = sg.back > 0.5, danger = seen && foe() && dist < 18; auto at = [&](double t) { return was < t && u >= t; }; auto heard = [&](const char* n, double k) { g.audio.play(n, {.gain = k, .pos = gunM * pump::MOUTH, .wet = 0.75, .rate = rand(0.95, 1.06)}); };
	if (was <= 0) rig.fingers(0, pump::SHELL.curl, pump::SHELL.thumb, 6); if (danger && mag > 0 && !port && u < 0.55 && dist < 11) { if (shell) g.host.drop("shell", shellM, vel * 0.6 + V3(0, 0.2, 0)); shell = false; rl = 0; shotT = std::min(shotT, rand(0.10, 0.22)); fingerPose(); return false; } // no time: let it fall
	if (at(0.24)) { if (sg.side > 0) { sg.side--; heard("loop", 0.6); } else heard("cloth", 0.5); shell = true; } if (at(port ? 0.62 : 0.50)) heard(port ? "shellPort" : "shellIn", 0.8); if (at(0.82)) { shell = false; mag++; sp.g.kick(0.25); if (port) { sg.riding = true; rig.fingers(0, pump::CURL_L, pump::THUMB_L, 12); } }
	if (rl <= 0) { rl = 0; if (port) { stroke = rifle::SHUT; boltLen = rand(0.26, 0.36); boltAt = -0.12; } if (mag < fillTo && !danger) nextShell(port); else { fingerPose(); shotT = (port ? boltLen + 0.12 : 0) + rand(0.12, 0.30); } }
	o.k = rl > 0 ? first ? smooth(u / 0.14) : 1 : 0; return true;
}
/** Where the left hand is while it does that: at the saddle on the side of the gun or at the belt, then underneath, nose of the shell against the ramp, and in with the thumb. */
Reach Body::feeding(double k, const V3& right, const V3& fw, const M4& M) {
	using pump::Slug; const Q4 q = Q4::rot(M); const bool port = sg.back > 0.5; struct At { double t; V3 p; Q4 q; }; std::vector<At> way; auto put = [&](double t, const Slug& s, const V3& off1 = V3()) { const rifle::Grasp h = pump::holding(s); way.push_back({t, M * (h.p + off1), rig.handQuat(0, q * h.f, q * h.s)}); };
	const Slug below{{0.108, -0.030, -0.010}, normV({0.93, 0.37, 0.03}), {0, -1, -0.30}}, mouth{{0.127, 0.016, -0.001}, normV({0.955, 0.295, 0}), {0, -1, -0.16}}, home1{{0.168, 0.0502, 0}, {1, 0, 0}, {0, -1, -0.16}}; if (!first) put(0, home1, {-0.022, -0.050, -0.010});
	const int from1 = sg.side - (shell || feedU > 0.24 ? 0 : 1); if (from1 >= 0) { Slug s = pump::saddle(from1); put(first ? 0 : 0.16, s, {-0.004, 0.004, -0.030}); put(0.22, s); s.p.add({-0.004, 0.058, -0.014}); put(0.32, s); }
	else { const V3 belt = rig.pelvis->at().with(right, 0.15).with(fw, 0.17) + V3(0, 0.12, 0); const Q4 bq = rig.handQuat(0, normV((right * -0.35).addK(fw, 0.4).add({0, -1, 0})), fw); way.push_back({first ? 0.0 : 0.16, belt, bq}); way.push_back({0.28, belt, bq}); }
	if (port) { put(0.44, {{0.100, -0.060, 0.006}, normV({0.97, 0.22, 0}), {0, -1, 0.05}}); put(0.58, {{0.112, 0.052, 0.050}, {1, 0, 0}, {0, -0.72, 0.69}}); put(0.68, {{0.126, 0.080, 0.030}, {1, 0, 0}, {0, -0.55, 0.83}}); put(0.82, {{0.127, 0.074, 0.016}, {1, 0, 0}, {0, -0.55, 0.83}}); put(1, {{0.139, 0.014, 0.020}, {1, 0, 0}, {0, -0.55, 0.83}}); }
	else { put(0.50, below); put(0.64, mouth); put(0.82, home1, {0, -0.026, -0.006}); put(1, home1, {-0.022, -0.050, -0.010}); }
	size_t i = 0; while (i + 2 < way.size() && way[i + 1].t <= feedU) i++; const At &a = way[i], &b = way[i + 1]; const double e = smooth(clamp((feedU - a.t) / std::max(1e-6, b.t - a.t), 0, 1)); Reach o; o.p = lerpV(a.p, b.p, e); o.q = slerpQ(a.q, b.q, e); o.k = k; return o;
}
/** One round from the rifle. After it the hand goes to the bolt, and for more than a second there is no other. */
void Body::snipe(const V3* at) {
	Person* P = foe(); const M4 M = gunM; const Q4 q = Q4::rot(M); const V3 o = M * rifle::MUZZLE; if (working() || dk > 0.3 || !world.clear({eye.x, eye.y - 0.06, eye.z}, o)) { shotT = 0.15; return; } // the barrel is on the wrong side of a corner
	V3 t = at ? *at : P->aimAt(); t.y += rand(-0.12, 0.20); const double s = (0.024 / skill) * (1 + fear * 0.9) * (1 + std::max({hurts.aL, hurts.aR, hk}) * 0.8) * (speed > 0.6 ? 2.2 : 1) * (seenT < 1.0 ? 1.7 : 1) * (P && P->speed > 2 ? 1.6 : 1); V3 d = t.sub(o).norm(); d.x += gauss() * s * 0.5; d.y += gauss() * s * 0.4; d.z += gauss() * s * 0.5; d.norm();
	shotAt = g.time; fired++; rfl.trig = 1; rfl.cock = 0; rfl.brass = true; sp.g.kick(rand(7.5, 10)); sp.p.kick(-rand(3.6, 5.2)); sp.y.kick(-rand(1.1, 2.5)); sp.r.kick(rand(0.5, 1.7)); sp.s.kick(rand(0.8, 1.6)); vel.addK({std::sin(aimYaw), 0, std::cos(aimYaw)}, -rand(0.12, 0.30) * (1 - low * 0.5)); sp.gy.kick(rand(-0.6, 0.2));
	g.dazzle(o, g.fx.blaze(o, q, false)); g.audio.farRifle(o); g.noise(pos, 55, "shot", this); if (g.me) g.me->heardShot(this); boltLen = rand(0.98, 1.30) * (1 + std::max(hurts.aR, fear * 0.2)) / lerp(0.9, 1.1, skill); boltAt = -rand(0.24, 0.42); g.bullet(o, d, *this); rhythm(at); shotT = std::max(shotT, boltLen - boltAt + 0.08); if (--mag <= 0) reload();
}
/** The bolt, from shut to shut. The hand rides on its handle, the empty case comes out when it is all the way back. False when there is nothing to do. */
bool Body::cycle(double dt, Reach& to) {
	if (arm == SHOTGUN) return pumping(dt), false; if (!working()) return false; const double was = boltAt / boltLen; boltAt += dt; const double u = boltAt / boltLen; if (u <= 0) return false; const Q4 q = Q4::rot(gunM); auto at = [&](double t) { return was < t && u >= t; }; auto heard = [&](const char* n, double k) { g.audio.play(n, {.gain = k * rand(0.85, 1.1), .pos = gunM * rifle::AXIS, .wet = 0.7}); };
	if (at(0.20)) { heard("boltUp", 0.7); rfl.cock = 1; } if (at(0.38)) { heard("boltBack", 0.8); sp.g.kick(-0.6); if (rfl.brass) { rfl.brass = false; g.fx.shell(gunM * rifle::PORT, q * normV({-0.18, 0.62, 1}) * rand(0.9, 1.3), vel, q); } } if (at(0.50)) heard("boltFeed", 0.5); if (at(0.62)) { heard("boltHome", 0.8); sp.g.kick(0.5); } if (at(0.73)) heard("boltDown", 0.7);
	if (u >= 1) { boltLen = 0; rfl.lift = rfl.back = 0; fingerPose(); return false; }
	const rifle::Work W = rifle::work(rifle::FULL, u, rifle::GRIP[1]); rfl.lift = W.lift; rfl.back = W.back; rig.fingers(1, W.curl, W.thumb, 10); to.p = gunM * W.p; to.q = rig.handQuat(1, q * W.f, q * W.s); to.k = 1; return true;
}
/** Out with the pistol while the rifle swings round on its sling, or the other way about. */
bool Body::change(int to) { if (!armed || to == arm || (to && !slung) || swapT >= 0 || rl > 0 || working() || gest || phys || down || hurts.aR > 0.7) return false; swapT = 0; swapTo = to; swapLen = to ? rand(1.2, 1.6) : rand(0.74, 0.98); fid.n = -1; burst = 0; chkT = 0; shotT = std::max(shotT, swapLen * 0.96); g.audio.play("cloth", {.gain = 0.8, .pos = pos, .wet = 0.6, .rate = rand(0.8, 1)}); return true; }
/** Never mind the empty rifle: no time for that. */
bool Body::ditch() { if (arm == SHOTGUN) { if (mag > 0 || rl <= 0 || kept <= 0 || gest || phys || down || hurts.aR > 0.7) return false; if (shell) g.host.drop("shell", shellM, vel * 0.6); shell = sg.hull = sg.riding = false; rl = boltLen = 0; sg.back = 1; shotT = 0; return change(0); }
	if (!arm || rl < rlen * 0.72 || kept <= 0 || gest || phys || down || hurts.aR > 0.7) return false; rl = 0; mag = 0; boltLen = 0; rfl.brass = false; rfl.mag = true; rfl.lift = rfl.back = 0; shotT = 0; return change(0); }
void Body::changing(double dt) {
	const double was = swapT / swapLen; swapT += dt; const double u = swapT / swapLen;
	if (was < 0.5 && u >= 0.5) { // one has just gone and the other is in the hand: the arms get there from wherever they were
		from.clear(); for (auto& x : rig.list) { From f; f.r = x->q; f.p = x->p; from.push_back(f); } auto leave = [&](Bone* b) { from[(size_t)b->id].skip = true; }; leave(rig.pelvis); for (int s = 0; s < 2; s++) for (Bone* b : {rig.thigh[s], rig.calf[s], rig.foot[s], rig.toe[s]}) if (b) leave(b); ease = 1; relearn = true;
		if (arm) slingFrom = longM; slung = !slung; std::swap(mag, kept); arm = swapTo; magHome = arm ? M4::comp(rifle::MAG_AT, Q4()) : M4::comp(gun.magAt, gun.magQ); fingerPose(); g.audio.play(arm ? "gear" : "metal", {.gain = 0.55, .pos = pos, .wet = 0.6, .rate = rand(0.95, 1.15)}); }
	if (u >= 1) swapT = -1;
}
/** Where the rifle is drawn: in the hands, across the back, or on its way from one to the other. */
void Body::sling(double dt) {
	slingK = clamp(slingK + (slung ? dt : -dt) / 0.42, 0, 1); if (slung || slingK > 0) { const Q4 q = rig.spine2->worldQ() * rig.R(*rig.spine2).q.inv(); const V3 X = q * normV(V3(0.40, 0.92, 0.02)), Z = q * V3(0, 0, -1); const Q4 r = basisQ(X, Z); slingM = M4::comp(rig.spine2->at() + q * V3(0.015, -0.03, -0.185) - r * V3(0.18, 0.02, 0), r); }
	if (slingK <= 0) { longM = gunM; return; } V3 a, b, s; Q4 qa, qb; (slung ? slingFrom : gunM).split(a, qa, s); slingM.split(b, qb, s); const double k = smooth(slingK); longM = M4::comp(lerpV(a, b, k), slerpQ(qa, qb, k));
}
/** Old magazine out, left hand to the pouch, new one in. The animation follows `rl`. */
void Body::reload() {
	if (rl > 0 || swapT >= 0) return; if (arm == SHOTGUN) { const int full1 = pump::TUBE + 1; if (mag >= full1) return; const bool hot = seen || lost < 6 || fear > 0.35; fillTo = hot ? std::min(full1, mag + 2 + (int)rand(0.0, 4.0)) : full1; nextShell(true); shotT = rl + (working() ? boltLen - boltAt : 0) + 0.1; burst = 0; low = std::max(low, hot ? 0.4 : 0.0); behind = hot; return; }
	rlen = rl = rand(2.1, 2.9) * (1 + std::max(hurts.aL, hurts.aR) * 0.55); rlDone = false; mag = 7; if (arm) { rl = rlen *= 1.25; mag = rifle::MAG; if (rfl.brass) { boltLen = rand(0.95, 1.2); boltAt = -rl * 0.84; } } shotT = rl + rand(0.1, 0.4); if (working()) shotT += boltLen; burst = 0; low = std::max(low, 0.4); behind = true;
	if (arm) { g.audio.play("boxOut", {.gain = 0.8, .pos = pos, .wet = 0.8, .delay = 0.2}); g.audio.play("boxIn", {.gain = 0.8, .pos = pos, .wet = 0.8, .delay = rl * 0.76}); return; }
	g.audio.play("magOut", {.gain = 0.7, .pos = pos, .wet = 0.8, .delay = 0.12}); g.audio.play("magIn", {.gain = 0.7, .pos = pos, .wet = 0.8, .delay = rl * 0.76}); g.audio.play("slide", {.gain = 0.7, .pos = pos, .wet = 0.8, .delay = rl * 0.9});
}
Body::Load Body::reloading(double dt) {
	Load o; if (arm == SHOTGUN || fillK > 1e-3) { if (arm == SHOTGUN) { filling(dt, o); return o; } fillK = damp(fillK, 0, 8, dt); o.dip = fillK; } if (!(rl > 0)) return o; rl -= dt; const double u = clamp(1 - rl / rlen, 0, 1); auto up = [u](double x, double y) { return smooth((u - x) / (y - x)); };
	bool& in = arm ? rfl.mag : gun.mag; if (u > 0.08 && in && !rlDone) { rlDone = true; g.host.drop(arm ? "box" : "mag", gunM * magHome, V3(vel.x * 0.6, -0.5, vel.z * 0.6)); in = false; } if (u > 0.78 && rlDone) in = true;
	o.dip = up(0, 0.16) * (1 - up(0.86, 1)); o.k = up(0.06, 0.16) * (1 - up(0.9, 1)); o.well = up(0.5, 0.72); o.seat = up(0.72, 0.80); return o;
}

// -------------------------------------------------------------- being shot
/** Closest thing a bullet meets on this body. Anything through the head or helmet counts as the head. */
Mark Body::hitTest(const V3& o, const V3& d, double reach) const {
	Mark best; if (mid.dist2(o) > (reach + 2) * (reach + 2)) return best; if (raySeg(o, d, {mid.x, mid.y - 0.8, mid.z}, {mid.x, mid.y + 0.9, mid.z}).d > 1.3) return best; const V3 c = rig.head->at(); const Q4 hq = rig.head->worldQ() * rig.R(*rig.head).q.inv();
	auto headAt = [&](double t) { best.yes = true; best.t = std::max(0.0, t); best.dmg = 999; best.i = 2; best.head = true; return best; };
	const Pass h = raySeg(o, d, hq * HEAD0 + c, hq * HEAD1 + c); if (h.d < headR && h.t < reach + 0.1) return headAt(h.t - headR * 0.7);
	if (visor) { const Pass v = raySeg(o, d, hq * V3(0, 0.10, 0.09) + c, hq * V3(0, 0.10, 0.185) + c); if (v.d < 0.062 && v.t < reach + 0.1) return headAt(v.t - 0.05); } // goggles flipped down in front of the helmet
	for (const Vol& v : VOL) { const Pass p = raySeg(o, d, rig.list[(size_t)rig.ids.at(v.a)]->at(), rig.list[(size_t)rig.ids.at(v.b)]->at()); if (p.d < v.r && p.t < reach && (!best.yes || p.t < best.t)) { best.yes = true; best.t = std::max(0.0, p.t - v.r * 0.7); best.dmg = v.dmg; best.i = v.i; best.limb = v.i >= 5; } } return best;
}
void Body::hit(const Mark& h, const V3& o, const V3& d, Person* from1) {
	const V3 point = o.with(d, h.t); Splat s; s.head = h.head; s.limb = h.limb; s.down = down; g.fx.hitPuff(point, d); g.fx.bloodHit(point, d, s); g.fx.wound(*this, point, d, s); g.audio.play(h.head ? "helmet" : h.limb || armour == 0 ? "flesh" : "plate", {.gain = 1.3, .pos = point, .wet = 0.5, .carry = 1.4}); if (down) { const double L = rag->linger, was = std::max(0.0, rag->late()); rag->impulse(point, d, 2.2); if (wounded) { killer = from1; if (h.limb && chance(0.7)) { rag->linger = was + std::max(1.5, (L - was) * 0.4); g.cryOut(*this, h.i >= 11); } else finish(h.head ? 0 : rand(0.15, 0.8)); } return; }
	health = h.head ? 0 : health - h.dmg * rand(0.85, 1.2) * (armour != 0 ? armour : 1); killer = from1; fear = clamp(fear + 0.4, 0, 1); aware = 1; lost = 0; if (from1) last = from1->pos; const double side = std::sin(angDiff(std::atan2(d.x, d.z), yaw));
	if (health <= 0) { Blow b; b.i = h.i; b.dir = d; b.power = h.head ? 2.0 : rand(1.7, 2.9); b.head = h.head; b.at = true; b.point = point; fallDown(b); return; }
	// Alive: balance physics take over the body until it is steady again, or is not.
	stumble(h, d, point); sp.p.kick(rand(3, 6)); sp.y.kick(-side * rand(4, 8)); sp.r.kick(side * rand(3, 6)); vel.addK({d.x, 0, d.z}, rand(0.7, 1.4)); hurtSlow = 1; react = rand(0.35, 0.8); raise *= 0.35; fireErr = 0.05; g.cryOut(*this, h.i >= 11); injure(h, point); afterHit(h, d, from1);
}
/** One pellet: the same body, looked at more closely. A plate covers a book's width of the chest and the back and nothing else: beside it are the armpits and the shoulders, above it the throat, below it the belly. */
Mark Body::pellet(const V3& o, const V3& d, double reach) const {
	Mark m = hitTest(o, d, reach); if (!m.yes || m.head) return m; const V3 S0 = rig.upper[0]->at(), S1 = rig.upper[1]->at(), hip = rig.pelvis->at(), top = (S0 + S1) * 0.5, up = normV(top - hip); V3 right = S1 - S0; right.addK(up, -right.dot(up)).norm(); const V3 fwd = right.cross(up); const V3 p = o.with(d, m.t) - hip; const double across = std::abs(p.dot(right)), h = p.dot(up) / std::max(0.2, top.dist(hip)), square = std::abs(d.dot(fwd));
	switch (m.i) { case 5: case 6: m.dmg = 17; break; case 7: case 8: m.dmg = 13; break; case 11: case 12: m.dmg = 26; break; case 13: case 14: m.dmg = 16; break; default: m.dmg = h > 1.02 && across < 0.075 ? 78 : h > 0.42 ? (across > 0.135 ? 19 : square > 0.45 ? 9.5 : 42) : h > 0.05 ? 31 : 29; m.hard = h <= 1.02 && h > 0.42 && across <= 0.135 && square > 0.45; } if (armour == 0 && m.hard) { m.hard = false; m.dmg = 46; } return m;
}
/** A load of buckshot, or as much of it as arrived. Ceramic stops lead of this kind every time, but it does not stop the push: two and a half thousand joules in one place break ribs and take the breath and the legs away. What goes past the edge of the plate opens everything it meets. */
void Body::hit(const std::vector<Pellet>& in, Person* from1) {
	if (in.empty()) return; double core = 0, blunt = 0, arms1 = 0, thighs = 0; int soft1 = 0, legs1 = 0, plates = 0; const Pellet* worst = &in[0]; bool head = false; V3 dir, at; for (const Pellet& p : in) { dir.add(p.d); at.add(p.at); head = head || p.m.head; plates += p.m.hard; (p.m.hard ? blunt : p.m.i >= 9 ? thighs : p.m.i >= 5 ? arms1 : core) += p.m.head ? 0 : p.m.dmg * rand(0.8, 1.2); soft1 += !p.m.hard && !p.m.limb; legs1 += p.m.i >= 9; if ((p.m.head && !worst->m.head) || (p.m.head == worst->m.head && !p.m.hard && (worst->m.hard || p.m.dmg > worst->m.dmg))) worst = &p; }
	const double sum = core + std::min(arms1, 84.0) + std::min(thighs, 135.0); // an arm or a leg can only be ruined once
	const int n = (int)in.size(); dir.mul(1.0 / n).norm(); at.mul(1.0 / n); int red = 0, spray = 0, dust = 0; for (const Pellet& p : in) { Splat s; s.head = p.m.head; s.limb = p.m.limb; s.down = down; if (p.m.hard) { if (dust++ < 4) g.fx.hitPuff(p.at, p.d); continue; } if (dust++ < 5) g.fx.hitPuff(p.at, p.d); if (spray++ < 4) g.fx.bloodHit(p.at, p.d, s); if (red++ < 6) g.fx.wound(*this, p.at, p.d, s); }
	if (plates) g.audio.play("plate", {.gain = 0.9 + 0.09 * plates, .pos = at, .wet = 0.5, .rate = rand(0.80, 0.92), .carry = 1.6}); if (red) g.audio.play("flesh", {.gain = 1.1 + 0.08 * red, .pos = at, .wet = 0.5, .rate = rand(0.84, 0.96), .carry = 1.4}); if (head) g.audio.play("helmet", {.gain = 1.3, .pos = at, .wet = 0.5, .carry = 1.4}); g.audio.play("thud", {.gain = 0.10 * n, .pos = at, .wet = 0.5, .rate = 1.15});
	if (down) { const double L = rag->linger, was = std::max(0.0, rag->late()); rag->impulse(at, dir, 1.2 + 0.75 * n); if (wounded) { killer = from1; if (!head && sum < 30) { rag->linger = was + std::max(1.0, (L - was) * 0.3); g.cryOut(*this, legs1 > 0); } else finish(head || sum > 70 ? 0 : rand(0.1, 0.5)); } return; }
	const double had = health; health = head ? 0 : health - sum - blunt * (armour != 0 ? 1 : 1.6); killer = from1; fear = clamp(fear + 0.5, 0, 1); aware = 1; lost = 0; if (from1) last = from1->pos; const double side = std::sin(angDiff(std::atan2(dir.x, dir.z), yaw));
	if (health <= 0) { // How much of it went in decides how it ends: a whole load drops them where they stand, a few pellets leave time to feel it.
		Blow b; b.i = worst->m.i; b.dir = dir; b.head = head; b.at = true; b.point = at; b.power = head ? 1.8 + 0.22 * n : std::min(core > 110 ? 5.2 : 3.7, 1.8 + 0.34 * n); if (!head) b.kind = core > 110 && soft1 > 2 ? (chance(0.72) ? "cut" : "legs") : legs1 * 2 > n || plates * 2 > n ? "legs" : chance(0.6) ? "legs" : "stagger"; const bool gone = head || core > had + 105; if (gone && b.power < 4) b.power = 4.05; fallDown(b); return; }
	const Mark m = worst->m; stumble(m, dir, at); if (phys) phys->shove(dir, 0.55 * n, clamp(0.10 * n + (plates > 4 ? 0.15 : 0), 0, 1)); sp.p.kick(rand(3, 6) * (1 + 0.1 * n)); sp.y.kick(-side * rand(4, 8)); sp.r.kick(side * rand(3, 6)); vel.addK({dir.x, 0, dir.z}, 0.35 + 0.16 * n); hurtSlow = 1; react = rand(0.4, 0.8) + 0.09 * n; raise *= 0.2; fireErr = 0.05 + 0.006 * n; g.cryOut(*this, m.i >= 9); for (const Pellet& p : in) if (!p.m.hard && (&p == worst || p.m.limb)) injure(p.m, p.at); if (worst->m.hard) injure(m, at); afterHit(m, dir, from1);
}
/** What a hit leaves behind: a bad leg, an arm that will not hold, a place to press a hand on. */
void Body::injure(const Mark& h, const V3& point) {
	int s = 4; switch (h.i) { case 5: case 7: s = 0; break; case 6: case 8: s = 1; break; case 11: case 13: s = 2; break; case 12: case 14: s = 3; break; default: break; } double* H[5] = {&hurts.aL, &hurts.aR, &hurts.L, &hurts.R, &hurts.body}; *H[s] = clamp(*H[s] + rand(0.55, 0.95), 0, 1);
	sore.b = s < 2 ? rig.upper[s] : s < 4 ? rig.thigh[s - 2] : h.i == 0 ? rig.pelvis : rig.spine1; sore.s = s; sore.p = sore.b->w.inv() * point; sore.t = rand(4, 9);
}
/** A hand goes back to the wound, now and then, whenever there is a moment for it. */
void Body::nurse(double dt, bool calm) { if (!sore.b || sore.s == 0 || hurts.aL > 0.4 || gest || rl > 0 || (sore.t -= dt * (calm ? 1 : 0.35)) > 0) return; sore.t = rand(3.5, 9); touch(Ge::HURT, calm ? rand(1.2, 3) : rand(0.5, 1.1)); }
/** Hands the skeleton to the balance simulation while the hit is being absorbed. */
void Body::stumble(const Mark& h, const V3& d, const V3& point) {
	Blow b; b.i = h.i; b.dir = normV({d.x, d.y * 0.3, d.z}); b.power = 0.8; b.live = true; b.at = true; b.point = point; b.gun = armed; if (phys) { phys->brace(b); return; }
	pre.clear(); for (auto& x : rig.list) pre.push_back({x->q, x->p}); if (armed) { gunRel = rig.hand[1]->w.inv() * gunM; hasRel = true; } phys = std::make_unique<Ragdoll>(rig, world, vel, b, g.audio); ease = 0;
}
/** Runs the stumble; gives the body back to the animation from wherever it ended up. */
void Body::balance(double dt) {
	Ragdoll& R = *phys; R.update(dt); stateT += dt; fear = clamp(fear + dt * 0.05, 0, 1); pos.set(R.p[PEL].x, 0, R.p[PEL].z); eye = rig.head->at(); eye.y += 0.08; carry();
	if (R.lost) { Blow b; b.i = 1; fallDown(b, true); return; } if (!R.steady()) return;
	const V3 a = R.p[HL] - R.p[HR]; const double y = std::atan2(-a.z, a.x); Bone& P = *rig.pelvis; const V3 wp = P.at(); const Q4 wq = P.worldQ(); yaw = y; vel = V3(); speed = 0; rig.root.p = {pos.x, 0, pos.z}; rig.root.q = Q4::axis(UP, y); rig.root.world();
	P.p = P.parent->w.inv() * wp; P.q = P.parent->worldQ().inv() * wq; legs.adopt(y); from.clear(); for (auto& x : rig.list) { From f; f.r = x->q; f.p = x->p; from.push_back(f); } for (size_t i = 0; i < pre.size(); i++) { rig.list[i]->q = pre[i].q; rig.list[i]->p = pre[i].p; }
	phys.reset(); ease = 1; raise = 0; fingerPose(); animate(1e-4); settle(1e-4); if (sore.b && sore.s != 0 && hurts.aL < 0.4 && !gest) touch(Ge::HURT, rand(0.7, 2.2));
}
void Body::settle(double dt) {
	ease = std::max(0.0, ease - dt / 0.42); const double e = ease * ease * (3 - 2 * ease); auto neg = [](Q4& q) { q = {-q.x, -q.y, -q.z, -q.w}; };
	for (size_t i = 0; i < from.size(); i++) { From& o = from[i]; if (o.skip) continue; Bone& b = *rig.list[i]; Q4& t = b.q; if (!o.has) { o.has = true; o.last = t; if (t.dot(o.r) < 0) neg(o.r); } else if (t.dot(o.last) < 0) neg(t); o.last = t; t = Q4(t.x + (o.r.x - t.x) * e, t.y + (o.r.y - t.y) * e, t.z + (o.r.z - t.z) * e, t.w + (o.r.w - t.w) * e).norm(); if (&b == rig.pelvis) b.p.lerp(o.p, e); } // always the same way round, never flipping to the shorter side midway
	rig.root.world(); carry();
}
void Body::fallDown(const Blow& hit, bool lost1) {
	down = dead = true; state = Mood::DOWN; rl = 0; downT = g.time; dropGun(V3{hit.dir.x * 0.9 + rand(-0.5, 0.5), rand(0.3, 1.1), hit.dir.z * 0.9 + rand(-0.5, 0.5)}); const V3 v = vel; for (int s = 0; s < 2; s++) rig.fingers(s, LIMP, THUMB[s]); ease = 0;
	if (phys) { if (!lost1) { phys->quick = hit.head; phys->fate(hit.head || chance(0.4) ? "cut" : "legs"); phys->push(hit.i, hit.dir, hit.power * 1.15 / 90); } rag = std::move(phys); } else rag = std::make_unique<Ragdoll>(rig, world, v, hit, g.audio);
	rag->onLand = [this](const V3& p, double) { g.fx.scuff(p); g.fx.scuff(p); }; if (g.wounds && !own && !hit.head && hit.power < 4 && chance(hit.i >= 5 ? 0.85 : 0.6)) { wounded = true; if (std::strcmp(rag->how, "legs")) rag->fate("legs"); rag->hurt = true; rag->linger = 7 + 38 * std::pow(rnd(), 1.6); rag->cap = rag->t + rag->linger + 16; } // some of them are not dead yet, and may be found like that
	if (!own) g.lastBreath(*this, hit.head); g.onDown(*this, hit);
}
void Body::finish(double tail) { if (!wounded) return; wounded = false; rag->end(tail); rag->still0(); g.lastBreath(*this, true); }

// -------------------------------------------------------------- every frame
void Body::update(double dt) {
	g.fx.tend(*this, dt); if (down) { if (!rag->held) rag->update(dt); g.host.fall(*rag, dt); } else if (phys) { balance(dt); if (phys) g.host.fall(*phys, dt); else if (down) g.host.fall(*rag, dt); } else { brain(dt); if (swapT >= 0) changing(dt); animate(dt); if (relearn) { relearn = false; gunRel = rig.hand[1]->w.inv() * gunM; hasRel = true; } if (ease > 0) settle(dt); }
	if (arm || slung) sling(dt);
	mid = rig.spine1->at(); mid.y -= 0.1;
}
/** Yaw, pitch and roll in the room, added to one bone and everything above it. */
void Body::turn(Bone& b, double yaw1, const V3& right, double pitch, const V3& fw, double roll) { const Q4 dq = Q4::axis(UP, yaw1) * Q4::axis(right, pitch) * Q4::axis(fw, roll), pw = b.parent->worldQ(); b.q = pw.inv() * (dq * pw * b.q); b.world(); }
/** People who run side by side do not keep step. Whoever happens to land at the same moment as a friend drifts off the beat. */
double Body::apart(double dt) {
	double push = 0; if (speed > 0.8) for (Person* q : g.crowd) { Body* o = q->flesh(); if (!o || o == this || o->down || !(o->speed > 0.8) || !(std::abs(o->pos.x - pos.x) < 7) || !(std::abs(o->pos.z - pos.z) < 7)) continue; double d = ph - o->ph; d -= std::floor(d + 0.5); if (std::abs(d) < 0.17) push += (d != 0 ? d : seed > o->seed ? 1e-3 : -1e-3) > 0 ? 1 - d / 0.17 : -1 - d / 0.17; }
	return off = damp(off, clamp(push, -1, 1) * 0.10, 4, dt);
}
void Body::footfall() {
	const double s = speed, d = pos.dist(g.cam.p), t = g.time; if (down || t - stepAt < 0.14) return; stepAt = t; sp.s.kick(-0.35 - s * 0.35); if (s > 0.5) g.onStep(*this); const V3 a{pos.x, 0.1, pos.z};
	if (d < 16 && world.wetAt(pos) > 0.3) { const double x = pos.x + rand(-0.15, 0.15), z = pos.z + rand(-0.15, 0.15); g.fx.ripple(x, z, clamp(0.3 + s * 0.22, 0.3, 1)); g.audio.play("splash", {.gain = 0.3, .pos = a, .wet = 0.9, .rate = rand(0.85, 1.15)}); }
	if (d < 26) g.audio.play("step", {.gain = s > 0.5 ? clamp(0.34 * s, 0.2, 0.9) : 0.10, .pos = a, .wet = 0.8}); if (s > 1.6 && d < 14 && chance(0.6)) g.audio.play("gear", {.gain = 0.5, .pos = eye, .wet = 0.6, .rate = rand(0.9, 1.15)});
}

void Body::animate(double dt) {
	const Manner& N = man; const Flinch& F = fl; const bool own1 = own; fl.step(dt); const double sp1 = speed, T = g.time; double tgt[CLIPS] = {}; fireErr = std::max(0.0, fireErr - dt * 0.05); jolt.t += dt;
	lean = damp(lean, wantLean, 7, dt); hk = damp(hk, busyHand(gest.get()) ? 1 : 0, 5.5, dt); const double e = jump(), mv = clamp((sp1 - 0.12) / 0.45, 0, 1), cr = std::max(low, kneel) * (1 - mv); const Hurts& HU = hurts; const double bad = std::max(HU.L, HU.R), hurtK = sp1 < 1.7 ? std::max(bad * 0.85, clamp((45 - health) / 45, 0, 0.45)) : 0;
	if (mv > 0) {
		if (sp1 < 1.0) tgt[C_WALK] = mv; else if (sp1 < 1.5) { const double k = (sp1 - 1) / 0.5; tgt[C_WALK] = mv * (1 - k); tgt[C_FAST] = mv * k; } else { const double k = clamp((sp1 - 1.5) / 1.1, 0, 1), k2 = own1 ? 0 : clamp((sp1 - 2.2) / 1.5, 0, 0.85) * k; tgt[C_FAST] = mv * (1 - k); tgt[C_RUN] = mv * k * (1 - k2); tgt[C_SPRINT] = mv * k * k2; }
		tgt[C_LIMP] = (tgt[C_WALK] + tgt[C_FAST]) * hurtK; tgt[C_WALK] *= 1 - hurtK; tgt[C_FAST] *= 1 - hurtK;
	}
	if (fid.n >= 0) { fid.t += dt; if (fid.t > fid.dur || mv > 0.2 || cr > 0.4 || raise > 0.6 || down) fid.n = -1; } tgt[fid.n >= 0 ? fid.n : state == Mood::IDLE || waiting ? idleClip : (int)C_IDLE] += (1 - mv) * (1 - cr); tgt[C_CROUCH] = cr;
	const bool filmOn = filmed(); const Film& FC = g.people.film; const size_t F0 = (size_t)FC.first; if (filmOn) { film(dt, mv, cr, hurtK, sp1 > 2.3 && raise < 0.5 && !arm ? 1 : 0); for (int n : GCLIP) tgt[n] *= 1 - fm.step; tgt[C_IDLE] *= 1 - fm.still; }
	double sum = 0; for (int n = 0; n < CLIPS; n++) { W[n] = damp(W[n], tgt[n], fid.n >= 0 ? 5 : 9, dt); sum += W[n]; } if (filmOn) for (double w : fm.w) sum += w; for (int n = 0; n < CLIPS; n++) mixer.acts[(size_t)n].weight = W[n] / sum; if (filmOn) for (size_t i = 0; i < fm.w.size(); i++) mixer.acts[F0 + i].weight = fm.w[i] / sum;
	// One stride for all the gaits, so blends between them do not trip. Its speed and length come from how fast the body really moves.
	double gw = 0, rate = 0, pace = 0, longer = 0, win[2][2] = {}; for (int n = 0; n < 5; n++) { const Gait& G = GAIT[n]; const double w = W[GCLIP[n]] + 1e-6, ts = clamp(sp1 / G.speed, 0.55, 1.65); gw += w; rate += w * ts / G.dur; pace += w * ts * G.speed; longer += w * G.speed * G.dur; for (int s = 0; s < 2; s++) { win[s][0] += w * G.down[s][0]; win[s][1] += w * G.down[s][1]; } } if (filmOn) for (size_t i = 0; i < fm.w.size(); i++) if (const Clip& G = g.people.clips[F0 + i]; fm.w[i] > 0 && G.speed > 0) { const double w = fm.w[i], ts = std::sqrt(clamp(sp1 / G.speed, 0.10, 1.8)), d = G.dur / G.strides; gw += w; rate += w * ts / d; pace += w * ts * G.speed; longer += w * G.speed * d; for (int s = 0; s < 2; s++) { win[s][0] += w * G.down[s][0]; win[s][1] += w * G.down[s][1]; } } for (auto& s : win) { s[0] /= gw; s[1] /= gw; }
	if (mv > 0.03 && !going) { going = true; Legs::Foot &L = legs.feet[0], &R = legs.feet[1]; const bool first = (L.out.x - R.out.x) * vel.x + (L.out.z - R.out.z) * vel.z <= 0; ph = (first ? 0.46 : 0.96) + (back ? 0.08 : 0) + (own1 ? 0 : rand(-0.01, 0.06)); L.first = R.first = true; } else if (mv <= 0) going = false; // the foot that is behind goes first
	const double fs = fm.step; const bool rev = back && fs < 0.5; const double shorter = (1 - low * mv * 0.32 * (1 - fs)) * (1 - mv * (0.30 * std::abs(std::sin(psi)) + (back ? 0.16 : 0)) * (1 - fs * 0.75)) / lerp(1, N.cad * (1 + F.k * 0.18), mv), beat = own1 ? 1 : 1 + mv * (N.loose * 0.045 * noise1(T * 1.9, seed + 9) + apart(dt)); // side steps and steps back are shorter and quicker
	ph += dt * rate / gw / shorter * beat * (rev ? -1 : 1); if (ph >= 1) { ph -= 1; lap ^= 1; fm.lap = (fm.lap + 1) % 12; } else if (ph < 0) { ph += 1; lap ^= 1; fm.lap = (fm.lap + 11) % 12; } if (gaitOf) { const double t = gaitOf->back ? win[0][1] - gaitOf->at / 2 : win[0][0] + gaitOf->at / 2; ph = t - std::floor(t); lap = (int)std::floor(t) & 1; }
	for (int n = 0; n < 5; n++) { const Gait& G = GAIT[n]; mixer.acts[(size_t)GCLIP[n]].time = std::fmod(lap + ph + G.off, (double)G.strides) * G.dur; }
	if (filmOn) for (size_t i = 0; i < fm.w.size(); i++) if (const Clip& G = g.people.clips[F0 + i]; G.speed > 0) { Mixer::Act& A = mixer.acts[F0 + i]; A.scale = 0; A.time = std::fmod(fm.lap + ph + G.off, (double)G.strides) * G.dur / G.strides; }
	mixer.update(dt); rig.root.p = {pos.x, 0, pos.z}; rig.root.q = Q4::axis(UP, yaw); rig.root.world(); legs.read(rig.root.p, yaw);
	if (filmOn) { // where the filmed hand goes from one moment to the next, apart from where it usually is: the gun rides along with that
		Filmed& M = fm; const Q4 un = Q4::axis(UP, -yaw); const V3 h = un * (rig.hand[1]->at() - rig.spine2->at()); const Q4 hq = un * rig.hand[1]->w.quat(); if (!M.has || h.dist(M.slow) > 0.30) { M.has = true; M.slow = h; M.slowQ = hq; } const double k = 1 - std::exp(-dt * 2.4); M.slow = lerpV(M.slow, h, k); M.slowQ = slerpQ(M.slowQ, hq, k); V3 d = h - M.slow; const double l = d.len(), on1 = std::max(fm.step * mv * (1 - fm.bent), fm.still * (1 - mv)); if (l > 0.055) d.mul(0.055 / l); M.bob = d * on1; M.turn = slerpQ(Q4(), hq * M.slowQ.inv(), 0.45 * on1); }
	// --- spine: twist to the aim, lean into it, soak up hits, lean into a start and back out of a stop
	const double tw = (g.wounds ? swung(swingT, angDiff(aimYaw, yaw), 1.35, 5.5, dt) : clamp(angDiff(aimYaw, yaw), -1.35, 1.35)) * lerp(0.55, 1, raise) - hk * 0.26 - (arm ? 0.60 * raise * (1 - fm.k) : 0), face1 = yaw + tw; const V3 right{std::cos(face1), 0, -std::sin(face1)}, fw{std::sin(face1), 0, std::cos(face1)};
	if (dt > 0.004) { const V3 a = (vel - pv) * (1 / dt); pv = vel; const double r1 = own1 ? 0 : clamp((sp1 - 1.5) / 1.2, 0, 1); af = clamp(a.dot(fw) * lerp(0.022, 0.030, r1), -lerp(0.13, 0.20, r1), lerp(0.13, 0.22, r1)); as = clamp(a.dot(right) * lerp(0.020, 0.034, r1), -lerp(0.10, 0.24, r1), lerp(0.10, 0.24, r1)); }
	Six& S = sp; S.p.step(dt); S.y.step(dt); S.r.step(dt); S.g.step(dt); S.gy.step(dt, clamp(-trunk.v * 0.017, -0.12, 0.12)); S.s.step(dt); S.lf.step(dt, af); S.ls.step(dt, as);
	exert = clamp(exert + (sp1 > 2 ? dt * 0.16 : -dt * 0.05), 0, 1); const double puff = std::max({exert, fear * 0.55, hurtK * 0.7}); br += dt * lerp(0.25, 0.8, puff); const double air = std::sin(br * PI * 2) * lerp(0.009, 0.036, puff); // hurt people breathe quick and shallow
	auto on = [&](int s) { const double L = win[s][1] - win[s][0], u = std::fmod(std::fmod(ph - win[s][0], 1) + 1, 1); return u < L ? std::sin(u / L * PI) : 0; }; const double bl = HU.L * on(0) * mv, bR = HU.R * on(1) * mv, limp = bl + bR; // over the bad leg the whole trunk leans, and the step is a quick drop
	// Running: the whole body tips forward from the hips, the knees stay bent, and it all gets lower with every bullet that comes near.
	const double run = own1 ? 0 : mv * clamp((sp1 - 1.6) / 1.1, 0, 1) * (1 - fs * 0.55), hot = F.heat, uneven = run != 0 ? 1 + 0.25 * N.loose * noise1(T * 1.3, seed + 12) : 1, stoop = run * clamp((0.215 + N.lean + hot * 0.18 + fear * 0.06) * uneven, 0.03, 0.52) * (1 - raise * 0.25), bank = run * S.ls.x; double CH_[6] = {}; if (run > 0) chest(2, ph - win[0][0], run, CH_);
	if (run > 0) turn(*rig.pelvis, 0, right, stoop * 0.40, fw, -bank * 0.45);
	bow = damp(bow, gest && gest->what == Ge::SHUT ? lerp(0.42, 0.86, clamp((0.27 - gest->gap) / 0.20, 0, 1)) : 1, 9, dt); const double fa = std::max(fs * mv, fm.still * (1 - mv)), hunch = raise * 0.13 * (1 - fa * 0.8) + fear * 0.08 + low * (0.05 + mv * lerp(0.33, -0.30, fs * fm.bent)) + e * 0.26 + S.lf.x + hurtK * 0.10 + HU.body * 0.10 + limp * 0.05 + (own1 ? mv * clamp(sp1 - 1.6, 0, 1.4) * 0.05 : stoop * 0.60 + F.curl) + hk * bow * (0.74 + (1 - mv) * 0.10) + (arm ? raise * 0.05 * (1 - fa) : 0) + (filmOn ? fm.still * (1 - mv) * (1 - cr) * (arm ? 0.095 : 0.045) : 0);
	tip = damp(tip, mv * clamp(vel.x * right.x + vel.z * right.z, -1.6, 1.6) * 0.030, 6, dt); // into a side step a little, and low down from one bent leg to the other
	const double tilt = -tip - hk * 0.30 + std::sin(ph * PI * 2) * mv * (0.008 + low * 0.040) - (bl - bR) * 0.13 - (1 - mv) * (HU.R - HU.L) * 0.035; ph += dt * limp * 0.55 * (back ? -1 : 1);
	Bone* const spine[3] = {rig.spine, rig.spine1, rig.spine2}; const double share[3] = {0.28, 0.34, 0.38}; double late = 0, list = 0; if (filmOn) { const V3 u = rig.neck->at() - rig.pelvis->at(); list = fs * mv * 0.70 * std::atan2(u.dot(right), std::max(0.1, u.y)); } if (filmOn) { // a back is not one piece: the chest goes first, the loins come after, and it swings through a little before it is still
		const double Y = tw + CH_[3] * (N.twist - 1) * 0.8 + F.twist + S.y.x * 0.55, P1 = hunch - aimPitch * raise * 0.8 + S.p.x * 0.5 + noise1(T * 0.5, seed) * 0.03, R1 = S.r.x * 0.5 - S.ls.x + hurtK * 0.05 - lean * 0.30 + tilt + F.roll - CH_[5] * (N.roll - 1) * 0.6 + N.side * run + list; const double sp3[3] = {9.5, 14, 21};
		for (int i = 0; i < 3; i++) { const double k = share[i], y = chain(i, 0, Y, sp3[i], dt); late += (Y - y) * k; turn(*spine[i], y * k, right, chain(i, 1, P1, sp3[i] * 1.15, dt) * k - (i == 2 ? air : 0), fw, chain(i, 2, R1, sp3[i], dt) * k); }
	} else for (int i = 0; i < 3; i++) { const double k = share[i]; turn(*spine[i], (tw + CH_[3] * (N.twist - 1) * 0.8 + F.twist) * k + S.y.x * 0.55 * k, right, (hunch - aimPitch * raise * 0.8 + S.p.x * 0.5 + noise1(T * 0.5, seed) * 0.03) * k - (i == 2 ? air : 0), fw, (S.r.x * 0.5 - S.ls.x + hurtK * 0.05 - lean * 0.30 + tilt + F.roll - CH_[5] * (N.roll - 1) * 0.6 + N.side * run) * k); }
	const double shrug = F.shrug + run * (0.05 + hot * 0.12) + e * 0.34 + raise * 0.07 + fear * 0.06 + air * 0.9; turn(*rig.clav[0], 0, right, 0, fw, shrug + F.one); turn(*rig.clav[1], 0, right, 0, fw, -shrug + F.one);
	const double nodK = kneel > 0.5 ? 0.35 : 0, hy = (g.wounds ? swung(swingH, angDiff(lookYaw, face1), 1.25, 8.5, dt) : clamp(angDiff(lookYaw, face1), -1.25, 1.25)) * (fid.n >= 0 ? 0.35 : 0.95); turn(*rig.head, hy + late + noise1(T * 0.6, seed + 5) * 0.08 * (1 - raise) + F.turn, right, -std::min(0.62, (hunch - F.curl) * 0.72 + stoop * 0.34 * (1 - hot * 0.35)) + F.tuck + N.head * mv * 0.6 - aimPitch * 0.3 + nodK + e * 0.34 + lookPitch * (1 - raise * 0.5) + rlk * (seen ? 0.16 : 0.36) + nod + (arm ? raise * 0.13 * (1 - fa) : 0), fw, raise * (arm ? 0.24 : 0.07) * (1 - fa) - hy * 0.07);
	if (sp1 > 0.15) { const double p = angDiff(std::atan2(vel.x, vel.z), yaw); psi += angDiff(clamp(back ? angDiff(p, PI) : p, -1.4, 1.4), psi) * (1 - std::exp(-dt * 12)); }
	{ Legs::Ask o; o.pos = rig.root.p; o.yaw = yaw; o.mv = mv; o.psi = psi * (1 - fs); o.film = fs; o.dir = fm.dir; o.amp = gaitOf ? clamp(gaitOf->len * gw / longer, 0.3, 1.4) : clamp(sp1 * gw / pace, 0.3, 1.35) * shorter; o.phase = ph; o.win = win; o.stance = clamp(raise, 0, 1) * (1 - cr) * (1 - fm.still); o.hot = state == Mood::ENGAGE || jolt.t < 0.6 || F.k > 0.1;
		o.drop = F.sink * (1 - cr * 0.65) * (1 - run * 0.28) + run * (0.012 + N.low + hot * 0.085 - CH_[1] * (N.bounce - 1) * 0.55) + (mv - run) * hot * 0.05 * (1 - low) + clamp(raise, 0, 1) * (0.028 + mv * 0.034) * (1 - cr) * (1 - fa) + low * mv * 0.245 * (1 - fs * 0.85) + e * 0.085 * (1 - cr) + limp * 0.035 + hk * mv * 0.11 + (filmOn ? fm.still * (1 - mv) * (1 - cr) * ((arm ? 0.066 : 0.030) + N.low * 0.6 + hot * 0.016) : 0); /* ready to go: they stand the way they walk */
		const double idle1 = filmOn && !gaitOf ? (1 - mv) * (1 - cr * 0.6) : 0; /* nobody stands still: the weight wanders from one leg to the other */
		if (bad > 0.1 || run > 0 || F.k > 0.01 || idle1 > 0) { o.shifted = true; o.shift = (right * ((bad > 0.1 ? (HU.R - HU.L) * 0.055 * (1 - mv) : 0) + F.side + bank * 0.42 + (idle1 > 0 ? noise1(T * 0.33, seed + 21) * 0.030 * idle1 : 0))).addK(fw, -stoop * 0.17 - F.curl * 0.12 + (idle1 > 0 ? noise1(T * 0.24, seed + 22) * 0.018 * idle1 : 0)); } o.splay = N.wide * mv + mv * (0.012 + low * 0.020 + 0.02 * std::abs(std::sin(psi))); o.onFoot = [this] { footfall(); }; legs.solve(dt, o); }
	eye = rig.head->at(); eye.y += 0.08; if (down || !armed) return;
	const V3 sh = (rig.upper[0]->at() + rig.upper[1]->at()) * 0.5; gun.update(dt); Load L = reloading(dt); double hand0 = 0, hip0 = 0; if (swapT >= 0) { const double u = swapT / swapLen; L.dip = std::max(L.dip, u < 0.5 ? smooth(u / 0.36) : 1 - smooth((u - 0.5) / 0.46)); if (u < 0.5) (arm ? hand0 : hip0) = smooth(u / 0.44); } if (arm) { rfl.trig = std::max(0.0, rfl.trig - dt * 7); if (raise > 0.2 && !world.clear(sh, sh.with({std::sin(aimYaw), 0, std::cos(aimYaw)}, 1.1))) tuckT = g.time; } dk = damp(dk, g.time - tuckT < 0.12 ? 1 : 0, 11, dt);
	const double r = raise * (1 - L.dip * 0.35) * (1 - dk * 0.62), two = run * (1 - r), sway = std::sin((ph - win[0][0]) * PI * 2); const bool idle = state == Mood::IDLE; tuck = damp(tuck, HU.aL > 0.4 && !arm ? 1 : 0, 5, dt); const double one = tuck, wob = (0.012 + fear * 0.03) * (1 + std::max({one, HU.aR, hk}) * 1.1), ya = aimYaw + S.gy.x + F.twist * 0.8 + run * CH_[3] * lerp(0.7, 0.12, raise) + noise1(T * 1.1, seed + 1) * wob * 2;
	const double pi1 = lerp(idle ? -1.15 : -0.72, aimPitch, r) + chk * 0.62 + L.dip * 0.42 + S.g.x * 0.62 + S.s.x * 0.25 - e * 0.16 - F.fold * 0.30 + two * N.hold[3] * 0.6 + run * lerp(0.08, 0.02, r) * std::cos((ph - win[0][0]) * PI * 4) + noise1(T * 1.3, seed + 2) * wob, ow = lerp(idle ? face1 - 0.12 : ya + 0.25, ya, r); rlk = L.k;
	Q4 q = Q4::yxz(-pi1, ow, lerp(-0.15, -0.05, r) - L.dip * 0.45 - S.gy.x * 0.5 - chk * 0.80) * X2FWD; const V3 a{std::sin(ow), 0, std::cos(ow)}, c{-a.z, 0, a.x}; const double reach = -F.fold * 0.19 + two * (N.hold[2] - 0.05) + lerp(idle ? 0.16 : filmOn ? 0.36 + N.hold[2] * 0.6 : 0.31, 0.45 + std::max(one, hk) * 0.045, r) - e * 0.06, yOff = lerp(idle ? -0.46 : filmOn ? -0.33 + N.hold[1] * 0.4 : -0.25, 0.085 + std::sin(aimPitch) * 0.45, r) + S.s.x * 0.12 - F.fold * 0.05 * (1 - r * 0.5) + two * (N.hold[1] + 0.05) + run * CH_[1] * 0.5 + chk * 0.17;
	V3 gp = sh.with(a, reach).with(c, lerp(idle ? 0.16 : 0.04, 0.015, r) + two * N.hold[0] - run * sway * lerp(0.045, 0.014, r) * N.twist); gp.y += yOff; gp.addK(a, -S.g.x * 0.14);
	if (arm) { // the butt in the hollow of the shoulder, the barrel where the eyes go. Otherwise across the chest, muzzle low, and at a run up past the ear or down beside the knee
		const bool pumped = arm == SHOTGUN; port = lax < 0 ? N.two : damp(port, N.two ? 1 : 0, 3.5, dt); lax = lax < 0 ? idle : damp(lax, idle ? 1 : 0, 4, dt); auto way1 = [&](double up, double low1, double rest) { return lerp(lerp(low1, up, port), rest, lax); }; const double jog = run * (1 - r), high = N.two ? 1 : 0, bolt1 = working() && boltAt > 0 ? std::sin(clamp(boltAt / boltLen, 0, 1) * PI) : 0, w = pumped ? ya + (angDiff(face1, ya) + way1(0.64, 1.14, 1.36)) * (1 - r) : lerp(ya + 0.55 + lax * 0.30, ya, r) + (pumped ? 0 : jog * lerp(0.05, 0.35, high)) + run * CH_[3] * 0.3;
		const double p = lerp(pumped ? way1(0.72, -0.92, -0.18) : lerp(-0.58, -0.90, lax), aimPitch, r) + chk * 0.42 + S.g.x * 0.30 + S.s.x * 0.20 - e * 0.12 - F.fold * 0.24 - L.dip * 0.10 + jog * (pumped ? port * 0.12 : lerp(-0.02, 1.15, high)) + run * 0.05 * std::cos((ph - win[0][0]) * PI * 4) + noise1(T * 1.3, seed + 2) * wob * 0.6 - bolt1 * 0.035;
		q = Q4::yxz(-p, w, lerp(-0.22, -0.03, r) - L.dip * 0.30 + bolt1 * 0.09 - chk * 0.55) * X2FWD; gp = rig.upper[1]->at().with(a, lerp(0.05, 0.075, r)).with(c, lerp(0.02, -0.050, r) - run * sway * 0.02); gp.y += lerp(lerp(-0.13, -0.20, lax), 0.095, r) + (pumped ? 0 : jog * high * -0.19) + run * CH_[1] * 0.4; gp = gp - q * (pumped ? pump::BUTT : rifle::BUTT); if (pumped && r < 1) { V3 low1 = sh.with(fw, way1(0.22, 0.26 - run * 0.05, 0.285)).with(right, way1(0.12, 0.035, 0.12) - run * sway * 0.02); low1.y += way1(-0.38, -0.235, -0.34) + jog * 0.03 + run * CH_[1] * 0.4; gp = lerpV(low1, gp, r); } gp.addK(a, -S.g.x * 0.11); // muzzle up and the stock beside the hip, or the butt high and the muzzle at the other knee: every one has a way that suits them
	}
	if (filmOn) { const Q4 qy = Q4::axis(UP, yaw); gp.add(qy * fm.bob); q = qy * fm.turn * qy.inv() * q; }
	// Running, or shaking the arms out: the gun goes wherever the filmed hand goes.
	free_ = damp(free_, arm || L.k > 0 || gest ? 0 : fid.n >= 0 ? freeOf(fid.n) : idle ? 0.92 : sp1 > 2.1 ? (own1 ? 0.9 : N.two ? 0.10 : 0.9 * N.swing) : 0, 5.5, dt); const double fr = free_ * (1 - smooth(raise * 2.2)); V3 rp = (c * (filmOn ? lerp(0.20, 0.42, r) : 0.55)).add({0, -1, 0}); Reach lh; bool hasL = false;
	if (fr > 0.01) {
		static const M4 HELD = M4::comp(GRIP[1].p, rig.handQuat(1, GRIP[1].f, GRIP[1].s)).inv(); V3 fp, fs; Q4 fq; rig.hand[1]->w.split(fp, fq, fs); (M4::comp(fp, fq) * HELD).split(fp, fq, fs); gp.lerp(fp, fr); q.slerp(fq, fr * (sp1 > 1 ? 0.5 : 0.85)); rp.lerp(elbow(1), fr);
		lh.pole = elbow(0); lh.poled = true; rig.hand[0]->w.split(lh.p, lh.q, fs); lh.k = fr; hasL = true;
	}
	const V3 belt = rig.pelvis->at().with(right, -0.215).with(fw, 0.015) + V3(0, 0.075, 0); if (hip0 > 0) { gp.lerp(belt, hip0); q.slerp(Q4::rot(M4::basis(V3(0, -1, 0), fw, V3(0, -1, 0).cross(fw))), hip0); } // the pistol goes down into its holster
	if (arm == SHOTGUN) { const V3 to = rig.upper[0]->at() - (gp + q * pump::front(pump::GRIP[0], sg.back).p); const double far1 = to.len() - (rig.arms[0].a + rig.arms[0].b) * 0.965, pull = far1 > 0.03 ? far1 : far1 > -0.03 ? (far1 + 0.03) * (far1 + 0.03) / 0.12 : 0; gp.addK(normV(to), pull); } // the pump lies far out: the gun comes in as far as the left arm is short of it
	gunM = M4::comp(gp, q); const Hold* H = make(arm).grip; Reach on1; bool own2 = arm && cycle(dt, on1); Hold drawn1[2]; if (arm == SHOTGUN) { drawn1[0] = pump::front(H[0], sg.back); drawn1[1] = H[1]; H = drawn1; } /* the left hand rides on the fore-end */ if (hand0 > 0) { on1.p = belt + V3(0, 0.05, 0); on1.q = rig.handQuat(1, normV(V3(0, -1, 0).addK(fw, 0.12)), fw); on1.k = hand0; own2 = true; } holdGun(rig, 1, gunM, rp, own2 ? &on1 : nullptr, H);
	const double out1 = filmOn ? lerp(0.16, 0.40, r) : 0.55; V3 pole{a.z * out1, -1, -a.x * out1}; if (arm || !idle || r > 0.25 || (gest && gest->what == Ge::DOOR)) { if (hasL) pole.lerp(lh.pole, fr); Reach to; bool has = false; if (L.k > 0) { to = pouch(L, right, fw, gunM); has = true; } else if (gest) { has = gesture(dt, right, fw, to); if (has && to.poled) pole.lerp(to.pole, to.k); } else if (one > 0.02) { to = cradle(one, right, fw, hasL ? &lh : nullptr); has = true; } else if (hasL) { to = lh; has = true; } holdGun(rig, 0, gunM, pole, has ? &to : nullptr, H); }
	if (g.wounds) follow(dt, pole, H); if (shell) { static const M4 HELD1 = M4::comp(pump::SHELL.p, rig.handQuat(0, pump::SHELL.f, pump::SHELL.s)).inv(); V3 p1, s1; Q4 q1; rig.hand[0]->w.split(p1, q1, s1); shellM = M4::comp(p1, q1) * HELD1; }
}
/** One bone of the back after the pose it is told: quick for the chest, slower further down, with a little too much before it settles. */
double Body::chain(int i, int k, double to, double w, double dt) { double &x = fm.x[i][k], &v = fm.v[i][k]; if (dt < 0.002) return x = to, v = 0, to; for (double left = dt; left > 1e-9; left -= 1.0 / 60) { const double h = std::min(left, 1.0 / 60); v += ((to - x) * w * w - 1.36 * w * v) * h; x += v * h; } return x; }
/** Which of the motion captured steps, and how much of each. The two nearest directions are mixed, walking into jogging, upright into crouched. */
void Body::film(double dt, double mv, double cr, double hurtK, double run) {
	const Film& C = g.people.film; Filmed& M = fm; if (M.w.empty()) { M.w.assign(g.people.clips.size() - (size_t)C.first, 0.0); M.dir = 0; } const double up = smooth(raise * 1.6), sp1 = speed; if (sp1 > 0.15) M.dir += angDiff(angDiff(std::atan2(vel.x, vel.z), yaw), M.dir) * (1 - std::exp(-dt * 11)); M.dir = angDiff(M.dir, 0);
	M.k = damp(M.k, armed && !down && state != Mood::IDLE ? 1 : 0, 4, dt); const double off1 = std::abs(M.dir); M.step = damp(M.step, M.k * (1 - run) * clamp(std::max({up, smooth(off1 / 0.6), low, 0.45}), 0, 1) * (1 - hurtK * 0.65), 6, dt); if (M.step < 1e-4) M.step = 0; M.still = damp(M.still, fid.n >= 0 ? 0 : M.k * up, 6, dt); if (M.still < 1e-4) M.still = 0;
	std::vector<double> to(M.w.size(), 0.0); auto put = [&](int clip1, double k) { to[(size_t)(clip1 - C.first)] += k; }; const int a = arm ? 1 : 0; put(C.idle[a], (1 - mv) * (1 - cr) * M.still);
	if (mv > 0) { double d = M.dir / (PI / 4); d -= std::floor(d / 8) * 8; const int i = (int)d % 8, j = (i + 1) % 8; const double f = smooth(d - std::floor(d)), all = mv * M.step, jog = smooth((sp1 - 2.9) / 1.9), bent = M.bent = damp(M.bent, smooth((low - 0.30) / 0.45), 8, dt); const double k = all * (1 - bent); put(C.step[a][0][i], k * (1 - jog) * (1 - f)); put(C.step[a][0][j], k * (1 - jog) * f); put(C.step[a][1][i], k * jog * (1 - f)); put(C.step[a][1][j], k * jog * f);
		if (bent > 0) { const double q = d / 2; const int c = (int)q % 4; const double e = smooth(q - std::floor(q)); put(C.crouch[c], all * bent * (1 - e)); put(C.crouch[(c + 1) % 4], all * bent * e); } }
	const double r = 1 - std::exp(-dt * 9); for (size_t i = 0; i < to.size(); i++) { double& w = M.w[i]; w += (to[i] - w) * r; if (w < 1e-4 && to[i] <= 0) w = 0; }
}
double Body::swung(Leant& s, double a, double most, double rate, double dt) const {
	if (g.time - s.at > 0.12) s.has = false; s.at = g.time; if (std::abs(a) > 2.3 && s.has && s.side * a < 0) a = s.side * most; else s.side = a < 0 ? -1 : 1;
	const double to = clamp(a, -most, most); s.v = s.has ? s.v + clamp(to - s.v, -rate * dt, rate * dt) : to; s.has = true; return s.v;
}
void Body::follow(double dt, const V3& pole, const Hold* H) {
	Lag& L = lag; const Q4 sq = rig.spine2->worldQ(); const V3 s0 = rig.spine2->at(); V3 p, s; Q4 q; rig.hand[0]->w.split(p, q, s); p = sq.inv() * (p - s0); q = sq.inv() * q; if (g.time - L.at > 0.12) L.has = false; L.at = g.time;
	if (L.has && p.dist(L.raw) > 0.05 + 4.5 * dt) { L.off = L.shown - p; L.from = L.q; L.t = 0; L.len = 0.16 + 0.32 * std::min(1.0, L.off.len()); } L.raw = p; L.t += dt; const double e = L.has && L.t < L.len ? 1 - smooth(L.t / L.len) : 0;
	if (e > 0) { p.addK(L.off, e); q = slerpQ(q, L.from, e); Reach to; to.p = s0 + sq * p; to.q = sq * q; to.k = 1; holdGun(rig, 0, gunM, pole, &to, H); } L.shown = p; L.q = q; L.has = true;
}

// -------------------------------------------------------------- the left hand
/** Where it is while it fetches a magazine. */
Reach Body::pouch(const Load& L, const V3& right, const V3& fw, const M4& M) {
	if (arm == SHOTGUN) return feeding(L.k, right, fw, M);
	if (arm) { const Q4 q = Q4::rot(M); const V3 belt = rig.pelvis->at().with(right, 0.15).with(fw, 0.17) + V3(0, 0.14, 0), well = M * (rifle::BOX.p + V3(-0.01, lerp(-0.13, 0, L.seat), 0)); Reach o; o.p = lerpV(belt, well, L.well); o.q = slerpQ(rig.handQuat(0, normV((right * -0.35).addK(fw, 0.4).add({0, -1, 0})), fw), rig.handQuat(0, q * rifle::BOX.f, q * rifle::BOX.s), L.well); o.k = L.k; return o; }
	V3 belt = rig.pelvis->at().with(right, 0.17).with(fw, 0.15); belt.y += 0.10; const V3 well = M * V3(-0.055, lerp(-0.24, -0.135, L.seat), -0.045); const Q4 gq = Q4::rot(M); const V3 f0 = normV((right * -0.35).addK(fw, 0.4).add({0, -1, 0})), f1 = gq * V3(0.16, 0.92, 0.34), s1 = gq * V3(0.8, -0.1, -0.1);
	Reach o; o.p = belt.lerp(well, L.well); o.q = slerpQ(rig.handQuat(0, f0, fw), rig.handQuat(0, f1, s1), L.well); o.k = L.k; return o;
}
/** An arm that has been hit is held against the body. The other one does the work. */
Reach Body::cradle(double k, const V3& left, const V3& fw, const Reach* lh) { Reach o; o.p = rig.spine1->at().with(fw, 0.255).with(left, 0.06); o.p.y += -0.05 + std::sin(br * 6.283) * 0.006; o.q = rig.handQuat(0, normV((left * -0.86).add({0, -0.34, 0}).addK(fw, 0.1)), V3(UP).addK(fw, 0.25)); o.k = std::max(k, lh ? lh->k : 0); return o; }
bool Body::touch(Ge what, double dur, const Gest& o) {
	if (rl > 0 || gest || (hurts.aL > 0.4 && what != Ge::HURT)) return false; gest = std::make_unique<Gest>(o); gest->what = what; gest->t = 0; gest->dur = dur; fid.n = -1; if (what != Ge::RADIO && what != Ge::CAM) { if (what == Ge::HALT) rig.fingers(0, FIST, TH_FIST); else if (what == Ge::POINT) rig.fingers(0, FINGER, TH_FIST); else rig.fingers(0, what == Ge::HURT ? RELAXED : what == Ge::WRAP || what == Ge::LID ? CUP : FLAT, TH_R); } return true;
}
/** A door in the way: a hand on it, or a shoulder into it at a run. */
void Body::atDoor(Leaf&, const char* what, double k) {
	const std::string w = what; if (w == "hand") { if (gest && gest->what != Ge::HAUL && gest->what != Ge::SHUT && gest->what != Ge::HURT) gest.reset(); if (!(seen && raise > 0.85)) { Gest o; o.palm = &palm; touch(Ge::DOOR, 9, o); } }
	else if (w == "bash") { const double s = chance(0.7) ? 1 : -1; sp.p.kick(rand(1.5, 3) * k); sp.r.kick(s * rand(2, 4) * k); sp.y.kick(s * rand(2, 4) * k); sp.gy.kick(rand(-1, 1)); fid.n = -1; } else { sp.p.kick(-2 * k); startle(0.35 * k); }
}
/** Where the left hand is and how it is turned while it is busy. False when it is not, any more. */
bool Body::gesture(double dt, const V3& right, const V3& fw, Reach& out) {
	Gest& G = *gest; const V3& left = right; auto done = [this] { gest.reset(); fingerPose(); return false; }; G.t += dt;
	if (G.what == Ge::HAUL || G.what == Ge::SHUT) { if (G.off) { if (G.t > G.dur + 0.32) return done(); G.shut = std::max(0.0, G.shut - dt * 6); } const double k = smooth(G.t / 0.42) * (G.off ? 1 - smooth((G.t - G.dur) / 0.32) : 1); out = G.what == Ge::HAUL ? gripStrap(*this, G, k) : coverLens(*this, G, k); return true; }
	if (G.t > G.dur + 0.75 || rl > 0) return done(); const double k = smooth(G.t / 0.38) * smooth((G.dur + 0.75 - G.t) / 0.42), wig = G.what == Ge::CAM ? std::sin(G.t * 9) * 0.012 : 0; const V3 chest1 = rig.spine2->at(), sh = rig.upper[0]->at(); out.k = k;
	switch (G.what) {
	case Ge::GO: { const double chop = std::sin(clamp((G.t - 0.3) / 0.6, 0, 1) * PI * 4) * 0.05; out.p = sh.with(fw, 0.44 + chop).with(left, 0.03); out.p.y += 0.03 + chop * 0.5; out.q = rig.handQuat(0, normV(fw + V3(0, 0.10, 0)), V3(UP).addK(left, 0.25)); return true; } // a flat hand: that way, go
	case Ge::GUARD: { // forearm up beside the helmet, the way people keep off stones and splinters
		const double o = G.side > 0 ? 0 : 0.05; out.p = rig.head->at().with(left, 0.17 - o).with(fw, 0.07 + o); out.p.y += 0.11; out.q = rig.handQuat(0, normV(V3(0, 0.55, 0).addK(left, -0.75).addK(fw, -0.1)), V3(-fw).add({0, 0.2, 0})); out.k = smooth(G.t / 0.17) * smooth((G.dur + 0.55 - G.t) / 0.34) * 0.96; return true; }
	case Ge::HURT: { // palm on the place, pressed in, elbow in
		const bool leg = sore.s == 2 || sore.s == 3; const V3 w0 = sore.b->w * sore.p; V3 m = (leg ? sore.b : rig.spine1)->at(); const V3 rel = w0 - m; const double fx = clamp(rel.dot(fw), leg ? 0.125 : 0.215, leg ? 0.15 : 0.235), lx = clamp(rel.dot(left), -0.10, leg ? 0.10 : 0.12), y = clamp(w0.y, m.y - 0.30, m.y + 0.16) + std::sin(br * 6.283) * 0.006;
		out.p = m.with(fw, fx + 0.035).with(left, lx + (leg ? 0.02 : 0.07)); out.p.y = y; out.q = rig.handQuat(0, normV((left * -0.9).add({0, leg ? -0.5 : -0.12, 0}).addK(fw, 0.12)), V3(UP).addK(fw, 0.2)); out.k = k * 0.98; return true; }
	case Ge::DOOR: { // palm on the leaf, for as long as it takes
		const Palm& d = *G.palm; if (!d.L || !g.doors) return done(); V3 pn; const V3 p = g.doors->point(*d.L, d.u, 1.26 - low * 0.32, d.side, &pn); if (G.t < G.dur && ((!d.on && G.t > 0.22) || p.dist(sh) > 0.74 || speed > 2.5)) G.dur = G.t; V3 f{d.L->c * -d.side * 0.25, 1, d.L->s * d.side * 0.25}; f.addK(pn, -f.dot(pn)).norm();
		if (G.t > G.dur + 0.3) return done(); out.p = p.with(pn, 0.036).with(f, -0.075); out.q = rig.handQuat(0, f, (-pn).cross(f)); out.k = smooth(G.t / 0.18) * smooth((G.dur + 0.3 - G.t) / 0.28); return true; }
	case Ge::WALL: { const V3 pn = -G.n; V3 f = V3(0, 0.95, 0).addK(fw, 0.25); f.addK(pn, -f.dot(pn)).norm(); if (G.t < G.dur && (G.p.dist(sh) > 0.62 || raise > 0.7)) G.t = G.dur; out.p = G.p.with(G.n, 0.035); out.q = rig.handQuat(0, f, pn.cross(f)); return true; } // flat hand on the plaster beside him
	case Ge::TAP: case Ge::CHECK: { // two pats on a friend's shoulder; or fingers on a neck
		V3 tp; Rig& R = G.who->player ? g.me->rig : G.who->flesh()->rig; if (G.what == Ge::CHECK) tp = R.neck->at() + V3(0, 0.09, 0); else { const V3 l = R.upper[0]->at(), r = R.upper[1]->at(); tp = (l.dist2(pos) < r.dist2(pos) ? l : r) + V3(0, 0.075, 0); }
		if (G.what == Ge::TAP) { tp.y += (G.t > 0.38 && G.t < 0.86 ? std::max(0.0, std::sin((G.t - 0.38) / 0.24 * PI)) : 0) * 0.055; if (!G.hit && G.t > 0.4) { G.hit = true; G.who->patted(*this); g.audio.play("cloth", {.gain = 0.6, .pos = tp, .wet = 0.4, .rate = rand(0.8, 1)}); } }
		const V3 to = normV((tp - sh).setY(0)); out.p = tp.with(to, -0.10); out.q = rig.handQuat(0, normV(to + V3(0, G.what == Ge::CHECK ? -0.7 : -0.12, 0)), -to.cross({0, -1, 0})); return true; }
	case Ge::HALT: { const double up = 1 + std::sin(G.t * 7) * 0.02 * (G.t < 0.8); out.p = sh.with(left, 0.15).with(fw, 0.15 * up); out.p.y += 0.20 * up; const V3 f = normV(V3(0, 1, 0).addK(fw, 0.10)); out.q = rig.handQuat(0, f, fw.cross(f)); return true; } // a fist beside the head: nobody moves
	case Ge::POINT: { V3 d = normV(G.p - sh); if (d.dot(fw) < 0.15) d = normV(d.addK(fw, 0.6)); out.p = sh.with(d, 0.52 + 0.03 * std::sin(clamp((G.t - 0.35) / 0.4, 0, 1) * PI * 2)); const V3 pa(0, -1, 0); out.q = rig.handQuat(0, d, pa.cross(d)); return true; }
	case Ge::PUSH: { // on top of the barrel, and down with it. Too far away it is only the gesture
		const V3 top = g.me->gunM * V3(g.me->arm ? 0.55 : 0.11, g.me->arm == RIFLE ? 0.115 : 0.085, 0), d = normV(top - sh); const double l = top.dist(sh), down1 = smooth((G.t - 0.30) / 0.35) * 0.10; const bool near1 = l < 0.70; if (near1 && !G.hit && G.t > 0.34) { G.hit = true; if (G.who) G.who->nudged(*this); g.audio.play("cloth", {.gain = 0.7, .pos = top, .wet = 0.4, .rate = 0.9}); }
		const V3 f = normV(V3(d.x, d.y * 0.4, d.z)); out.p = near1 ? top.with(f, -0.085) : sh.with(d, 0.50); out.p.y += 0.02 - down1; const V3 pa(0, -1, 0); out.q = rig.handQuat(0, f, pa.cross(f)); return true; }
	case Ge::WRAP: { // round and round the bad place, pressed down at the front of it, with a tug at the end
		if (!sore.b) return done(); const V3 c = sore.b->w * sore.p, axis = normV((sore.b->kids.empty() ? sore.b->at() + V3(0, -1, 0) : sore.b->kids[0]->at()) - sore.b->at()); const double a = std::sin(G.t * 3.6) * 1.25, tug = G.t > G.dur - 0.5 ? 0.05 : 0; V3 n = V3(fw * std::cos(a)).addK(left, std::sin(a)); n.addK(axis, -n.dot(axis)).norm();
		V3 f = axis.cross(n); if (f.dot(left) > 0) f = -f; out.p = c.with(n, 0.055 + tug).with(f, -0.075); out.q = rig.handQuat(0, f, (-n).cross(f)); out.k = k * 0.98; const int beat = (int)(G.t * 3.6 / PI); if (beat != (int)G.gap) { G.gap = beat; g.audio.play("cloth", {.gain = 0.55, .pos = out.p, .wet = 0.5, .rate = rand(1.0, 1.35)}); } return true; }
	case Ge::WIPE: case Ge::LID: { // the back of a glove across the eyes; or two fingers that push the rim of the helmet back up
		const V3 h = rig.head->at(); const Q4 hq = rig.head->worldQ() * rig.R(*rig.head).q.inv(); const V3 F = hq * V3(0, 0, 1), U = hq * V3(0, 1, 0), L1 = hq * V3(1, 0, 0); const double u = smooth((G.t - 0.35) / std::max(0.3, G.dur - 0.1));
		if (G.what == Ge::WIPE) { const V3 f = normV(L1 * -0.92 + U * 0.30); out.p = h.with(F, 0.125).with(U, 0.075).with(L1, lerp(0.05, 0.155, u)); out.q = rig.handQuat(0, f, F.cross(f)); } else { const V3 f = normV(U * 0.95 + L1 * -0.25); out.p = h.with(F, 0.150).with(U, 0.045 + std::sin(clamp((G.t - 0.35) / 0.5, 0, 1) * PI) * 0.018).with(L1, 0.045); out.q = rig.handQuat(0, f, (-F).cross(f)); } return true; }
	default: { const bool radio = G.what == Ge::RADIO; out.p = radio ? chest1.with(left, 0.10).with(fw, 0.17) : chest1.with(left, 0.06 + wig).with(fw, 0.26); out.p.y += radio ? 0.02 : -0.08 + wig * 0.6; out.q = rig.handQuat(0, normV(V3(0, 0.92, 0).addK(left, -0.30).addK(fw, -0.12)), (left * -0.9).addK(UP, -0.25)); return true; } // up to the radio on the shoulder, or to the camera on the chest
	}
}

// -------------------------------------------------------------- the strap of a vest, and the palm over a lens (deeds.js)
static constexpr V3 STRAP{0.112, 1.532, 0.012}; // middle of a shoulder strap on the standing model: how far out, how high, how far forward
V3 strapOf(Body& o, double side, V3* run, V3* headUp) { Bone& S = *o.rig.spine2; const Rest& r = o.rig.R(S); const Q4 q = S.worldQ() * r.q.inv(); if (run) *run = q * V3(0, 0, 1); if (headUp) *headUp = q * UP; return q * (V3(STRAP.x * side, STRAP.y, STRAP.z) - r.p) + S.at(); }
void hangBy(Ragdoll& rag, double side, const V3& from, Tow& tow) { const V3* p = rag.p; const double x = STRAP.x * side / std::max(0.2, p[SL].dist(p[SR])), s = (p[SL] + p[SR] - p[HL] - p[HR]).len() / 2, y = 0.104 / std::max(0.3, s); tow = Tow(); tow.w = {{SL, 0.5 * (1 + y) + x}, {SR, 0.5 * (1 + y) - x}, {HL, -0.5 * y}, {HR, -0.5 * y}}; tow.at = tow.to = from; tow.k = 0; rag.held = &tow; rag.still0(); }
/** The left hand on the strap: thumb up, fingers through underneath, wrist in line with the pull. */
Reach gripStrap(Body& me, Gest& G, double k) {
	V3 run, up; const V3 sh = me.rig.upper[0]->at(), p = strapOf(*G.who->flesh(), G.side, &run, &up), f = normV(normV(p - sh).lerp(-up, 0.34)); V3 s = (run * (run.y < -0.05 ? -1 : 1)).add({0, 0.55, 0}); s.addK(f, -s.dot(f)).norm(); const V3 palm = f.cross(s); const double open = 1 - G.shut;
	Reach o; o.p = p.with(f, -0.080 - open * 0.07).with(palm, -0.026 - open * 0.03).with(s, open * 0.05); o.q = me.rig.handQuat(0, f, s); o.k = k; o.poled = true; o.pole = normV(UP.cross(f)) * 0.9 + V3(0, 0.25, 0); return o;
}
/** The left hand over the lens: palm to the glass, fingers across it. */
Reach coverLens(Body& me, Gest& G, double k) {
	const ChestCam& C = me.g.me->shell->cam; const V3 F = C.q * V3(0, 0, -1); V3 f = C.p - me.rig.upper[0]->at(); f.addK(F, -f.dot(F)); const double y = me.yaw; if (f.len2() < 0.004) { f = {-std::sin(y), 0, -std::cos(y)}; f.addK(F, -f.dot(F)); } f.norm();
	Reach o; o.p = C.p.with(F, G.gap).with(f, -0.088 - (G.gap - 0.034) * 0.35); o.q = me.rig.handQuat(0, f, f.cross(F)); o.k = k; o.poled = true; o.pole = UP.cross({std::sin(y), 0, std::cos(y)}) * 0.8 + V3(0, 0.45, 0); return o;
}

// -------------------------------------------------------------- the officer's own body (chestcam.js)
Fallen::Fallen(Game& game, const std::string& model, bool helmet) : Shell(game.world), Body(game, model, V3(), 0, helmet, false) { own = true; man = Manner(); gaitOf = &gait; hide(); }
void Fallen::hide() { visible = veiled = false; down = dead = false; rag.reset(); g.fx.heal(*this); }
/** One step of the living body: hips and feet follow the officer, the chest stays behind the camera. */
void Fallen::live(Player& P, double dt) {
	const double y = P.yaw + PI; const bool fresh = !visible; veiled = true;
	if (fresh) { visible = true; down = dead = false; state = Mood::ENGAGE; armed = gunSeen = true; kneel = fear = ease = free_ = rl = 0; phys.reset(); fid.n = -1; gest.reset(); yaw = y; health = 100; shift = V3(); legs.fresh = true; hip.v = 0; turning = false; }
	speed = P.speed; vel = {P.vel.x, 0, P.vel.z}; low = P.crouch; back = P.back && P.sprint < 0.3; health = 100 - P.limp * 60; hurts.R = P.limp * 0.8; aimYaw = y + clamp(angDiff(P.aimYaw, P.yaw), -0.5, 0.5) * 0.6; lookYaw = y; aimPitch = clamp(P.aimPitch, -0.9, 0.9) * 0.18; raise = lerp(lerp(0.75, 1, P.ads), 0.1, P.sprint) * (1 - P.rest * 0.55); wantLean = P.lean * 0.7; gait.at = P.stride; gait.len = P.stepLen * 2; gait.back = back;
	if (P.speed > 0.35) { const double go1 = angDiff(std::atan2(P.vel.x, P.vel.z), y); yaw = swing(hip, yaw, y + (P.sprint > 0.5 ? go1 : (back ? angDiff(go1, PI) : go1) * 0.5), 8.5, 0.95, 7, dt); turning = false; }
	else { const double o = std::abs(angDiff(y, yaw)); if (o > 0.5) turning = true; else if (o < 0.07) turning = false; yaw = swing(hip, yaw, turning ? y : yaw, 8.5, 1, 5, dt); }
	pos = (P.pos + shift).setY(0); animate(dt); V3 a; Q4 q; ChestCam::mount(rig, a, q); a.sub(P.eye).setY(0); const double w = fresh ? 1e3 : 22; shift.x = damp(shift.x, shift.x - a.x, w, dt); shift.z = damp(shift.z, shift.z - a.z, w, dt); if (shift.len() > 0.5) shift.norm().mul(0.5); mid = rig.spine1->at(); mid.y -= 0.1;
}
/** Takes over from the living player, in the same pose, at the moment the bullet lands. */
void Fallen::drop(Player& P, const Blow& hit) {
	const double cr = P.crouch; veiled = false; down = dead = false; state = Mood::ENGAGE; armed = true; raise = 1; low = cr; kneel = speed = fear = rl = ease = 0; yaw = lookYaw = P.yaw + PI; aimYaw = P.aimYaw + PI; aimPitch = clamp(P.aimPitch, -0.9, 0.9); phys.reset(); pos = {P.pos.x, 0, P.pos.z}; vel = {P.vel.x, 0, P.vel.z}; for (double& x : W) x = 0; W[C_IDLE] = 1 - cr; W[C_CROUCH] = cr; fid.n = -1; gest.reset(); free_ = psi = lookPitch = 0; jolt.t = 9; head.v = trunk.v = hip.v = 0; legs.fresh = true; fingerPose(); animate(1e-4);
	V3 a; Q4 q; ChestCam::mount(rig, a, q); a.sub(g.cam.p).setY(0); if (a.len() > 0.3) a.norm().mul(0.3); pos.sub(a); world.resolve(pos, 0.24, 0.2, 1.4); legs.fresh = true; animate(1e-4); visible = true; gunSeen = false; armed = false; fallDown(hit); { Splat s; s.head = hit.head; g.fx.wound(*this, hit.point, hit.dir, s); }
	// Which way the torso goes: mostly the way the bullet was travelling, now and then not.
	const double f = std::sin(yaw) * hit.dir.x + std::cos(yaw) * hit.dir.z, s = std::cos(yaw) * hit.dir.x - std::sin(yaw) * hit.dir.z, r = rnd(); double* O = rag->over; if (r < 0.62) { O[0] = f * 1.25 + rand(-0.25, 0.25); O[1] = s * 1.25 + rand(-0.35, 0.35); } else if (r < 0.82) { O[0] = rand(-0.4, 0.3); O[1] = chance(0.5) ? -1 : 1; } else if (r < 0.92) { O[0] = 1; O[1] = rand(-0.5, 0.5); } else { O[0] = -1; O[1] = rand(-0.5, 0.5); }
	if (std::abs(O[1]) > 0.55 || chance(0.3)) { const double w = sign(O[1]); rag->twist = rand(0.7, 1) * -(w != 0 ? w : 1); } else rag->twist = rand(-0.5, 0.5);
	rag->onLand = [this](const V3& p, double vy) { g.fx.scuff(p); g.fx.scuff(p); g.pipe.glitch = std::max(g.pipe.glitch, clamp(vy * 0.32, 0.2, 1)); Audio& A = g.audio; const double k = clamp(vy * 0.6, 0.4, 1.8); A.play("thud", {.gain = k, .wet = 0.15, .rate = rand(0.7, 0.9)}); A.knock("bump", k * 1.1, rand(0.6, 0.8)); A.knock("tick", k, 1, 0.02); A.knock("cloth", 1.4, 0.8); A.play("gear", {.gain = k, .wet = 0.2}); g.pipe.smudge = std::min(1.0, g.pipe.smudge + 0.12); }; cam.from(g.cam);
}
} // namespace hw
