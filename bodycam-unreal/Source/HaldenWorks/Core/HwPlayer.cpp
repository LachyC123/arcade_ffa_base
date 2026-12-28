#include "HwBody.h"
#include "HwPlayer.h"
namespace hw {
void ChestCam::follow(Rig& r, bool dead, double dt, Cam& cam) {
	Q4& T = oq; mount(r, p, T); if (ahead) { const V3 f = T * V3(0, 0, -1); const double to = dead ? 0 : clamp((std::asin(clamp(-f.y, -1, 1)) - 0.07) * 0.78, 0, 0.75), l = hypot2(f.x, f.z); set = fresh ? to : damp(set, to, 9, dt); if (l > 0.05) T = Q4::axis(V3(-f.z / l, 0, f.x / l), set) * T; }
	if (fresh) { fresh = false; q = T; at = p; v = V3(); if (k > 0) { off = p0 - p; rel = T.inv() * q0; } }
	// Knocks: any sudden change of the chest's speed throws the clip about.
	V3 c = (p - at) * (1 / std::max(dt, 1e-3)); at = p; V3 a = c - v; v = c; double hit = a.len(); if (hit > 0.05 && hit < 30) { a.mul(std::min(1.0, 6 / hit)).app(T.inv()); double g = dead ? 1.5 : 0.32; sp.kick(a.y * g + a.z * g * 0.5); sr.kick(-a.x * g * 1.2); sy.kick(a.x * g * 0.6); }
	for (Spring* s : {&sp, &sr, &sy}) s->step(dt); q.slerp(T, 1 - std::exp(-dt * (dead ? 38 : 19)));
	cam.p = p; cam.q = q * Q4::yxz(clamp(sp.x, -0.5, 0.5), clamp(sy.x, -0.4, 0.4), clamp(sr.x, -0.6, 0.6));
	if (k > 0) { k = std::max(0.0, k - dt / 0.26); double e = smooth(k); cam.p.addK(off, e); cam.q = cam.q * slerpQ(Q4(), rel, e); }
	cam.p.y = std::max(cam.p.y, 0.05); if (dead) w.resolve(cam.p, 0.055, cam.p.y - 0.05, cam.p.y + 0.05); cam.up();
	// Lying on the lens: the floor shuts out the light except along the edge that is lifted.
	const double* e = cam.m.e; double down = e[9], low = cam.p.y; cover = dead ? smooth(clamp((down - 0.45) / 0.4, 0, 1)) * smooth(clamp((0.30 - low) / 0.17, 0, 1)) : 0; double l = hypot2(e[1], e[5]); if (l == 0) l = 1; edge[0] = e[1] / l; edge[1] = e[5] / l;
	palm = damp(palm, hand, hand > palm ? 26 : 9, dt); hand = 0; if (palm > 0.002) { cover = std::max(cover, palm); double o = 1 - smooth(clamp(palm * 1.25 - 0.25, 0, 1)); edge[0] *= o; edge[1] *= o; } still = v.len() < 0.06 ? still + dt : 0;
}

static const Snd CLOSE(double gain, double rate = 1) { return {.gain = gain, .wet = 0.25, .rate = rate}; } // in your own hands
Player::Player(Game& game, const BodyData& arms) : g(game), world(game.world), rig(arms) { own = player = true; game.me = this; reset(); }
/** Behind something low, whoever takes aim comes up just far enough to lay the gun on it, and is gone again as soon as the gun comes down. Standing at it, they sink onto it a little when they take their time. */
double Player::perch(const Input& in, double low, double dt) {
	const bool on = in.aim && !dead && !act && sprint < 0.2 && std::abs(lean) < 0.35 && speed < (low > 0 ? 1.1 : 0.35);
	if ((ledgeT -= dt) <= 0) {
		ledgeT = 0.10; const double was = ledge; ledge = 0;
		if (on) { const V3 d(-std::sin(aimYaw), 0, -std::cos(aimYaw)); for (double h = 1.26; h > 0.58; h -= 0.04) { const V3 o(pos.x, h, pos.z); if (world.clear(o, o + d * 0.80)) continue; if (h < 1.24) ledge = h + 0.02; break; } if (ledge > 0) { const V3 o(pos.x, std::min(1.47, ledge + 0.26), pos.z); if (!world.clear(o, o + d * 1.5)) ledge = 0; } }
		if (ledge > 0 && was <= 0 && low > 0) { g.audio.play("cloth", {.gain = 0.42, .wet = 0.1, .rate = 1.08}); gs.y.kick(0.10); }
	}
	ledgeN = ledge > 0 ? ledgeN + dt : 0; if (!on || ledge <= 0) return low; const double at = clamp((1.47 - ledge - 0.28) / 0.57, 0, 1); return low > 0 ? std::min(low, at) : ledgeN > 0.45 ? std::min(at, 0.36) : 0;
}
void Player::reset(const V3& at, double yaw0) {
	beside1 = nullptr; stoop = 0; yaw = aimYaw = lastYaw = yaw0; pitch = aimPitch = ads = crouch = lean = sprint = ready = deadT = exert = stride = breath = string = actT = speed = idleT = trig = lensBusy = one = settle = turned = fright = used = numb = limp = buckle = wind = pinned = gasp = sinceFix = sinkV = ledge = ledgeN = 0; health = 100; stress = 0.12; sinceShot = sinceDanger = 99; rest = 1; dead = headshot = wantCrouch = aiming = going = pull = false; act = nullptr; ammo = MAG; mags = 6; chambered = magIn = true; regripWait = rand(0.35, 0.7); zone = nullptr;
	std::fill(ch, ch + 6, 0.f); std::fill(cg, cg + 6, 0.f); ln = {70, 10}; hu = {190, 19}; kn = {120, 13}; if (shell) shell->hide(); lostGun = -1; pos = at; vel = V3(); slip = {}; eye = V3(); hang = pose0.clip; clipP.x = clipP.v = clipR.x = clipR.v = 0; if (pose0.loose > 0) { const double u = rand(-0.018, 0.018), l = rand(-0.020, 0.020), t = rand(-0.022, 0.022); hang = hang + V3(u, l, t); } // put on by hand, every time a little differently
	sp = {{260, 15}, {300, 16}, {300, 20}, {420, 19}, {420, 21}, {300, 16}}; // camera shake
	gs = {{170, 17}, {170, 17}, {330, 19}, {230, 15}, {210, 17}, {190, 15}}; // gun on the arms
	// Recoil gets its own, much stiffer set: peak muzzle rise at ~50 ms, home by ~220 ms with a small dip below the target.
	rc = {{330, 28}, {520, 36}, {380, 31}, {330, 28}, {330, 28}, {210, 24}}; knocks.clear(); blows.clear(); shk.p = {2600, 42}; shk.r = {2200, 38}; shk.z = {1500, 40}; heat = 0;
	std::fill(trk, trk + 6, 0.f); std::fill(camOff, camOff + 6, 0.f); habitT = rand(0.5, 1.1); habitDone = false; std::fill(bod, bod + 3, 0.f); bal = {}; bal.t = 9; gun.locked = gun.jammed = jam = brass = false; gun.held = gun.slide = 0; gun.mag = true; held = false; showArms = true; setTorch(false, true);
	arm = 0; wish = last = -1; for (int i = 0; i < ARMS; i++) { kept[i] = Kept(); kept[i].ammo = make(i).full; kept[i].mags = make(i).spare; } rfl = rifle::Rifle(); sg = pump::Shotgun(); opened = bLoad = guided = wasAim = false; boltT = still = 0; inHands = 0; foreBack = 0; hasMag = false; if (both && pick) rearm(pick);
}
/** What a bullet along this line would do: the head sits just above the camera. */
Struck Player::hitTest(const V3& o, const V3& d, double reach) const {
	double up = lerp(0.215, 0.17, crouch); Pass h = raySeg(o, d, {eye.x, eye.y + up - 0.03, eye.z}, {eye.x, eye.y + up + 0.05, eye.z}); if (h.d < 0.125 && h.t < reach) return {Struck::HIT, h.t, 999, 0, true}; double knee = 0.72 * lerp(1, 0.6, crouch);
	Pass m = raySeg(o, d, {pos.x, knee, pos.z}, {eye.x, eye.y + 0.02, eye.z}); if (m.t < reach && m.d < 0.20) { if (m.d > 0.145) return {Struck::HIT, m.t, rand(24, 34), 0, false, "arm"}; double n = rand(30, 44); return {Struck::HIT, m.t, n, 0, false, chance(0.6) ? "plate" : "body"}; }
	Pass l = raySeg(o, d, {pos.x, 0.1, pos.z}, {pos.x, knee, pos.z}); if (l.t < reach && l.d < 0.15) return {Struck::HIT, l.t, rand(16, 26), 0, false, "leg"}; if (m.t < reach) return {Struck::MISS, m.t, 0, m.d}; return {};
}
/** The ground jumps. */
void Player::quake(double k) { shock(0.5 * std::min(1.0, k)); startle(std::min(1.0, k)); for (Spring* s : {&sp.p, &sp.r, &sp.yw}) s->kick(rand(-6, 6) * k); sp.y.kick(rand(-2, 2) * k); gs.p.kick(rand(-5, 5) * k); bal.vx += rand(-0.6, 0.6) * k; bal.vz += rand(-0.6, 0.6) * k; bal.t = 0; g.audio.ring(0.55 * std::min(1.6, k)); }
void Player::heardShot(Person* src) { if (src && !src->team.empty() && src->team == team) { shock(0.05); return; } shock(0.16); if (!contact) { contact = true; contactT = 0; startle(0.65); } }
/** A round going past: the crack comes first, and the body ducks away from it before anyone has decided to. */
void Player::nearMiss(double d, const V3* from, const V3* to) {
	double close = clamp(1.15 - d * 0.7, 0.2, 1), s = 0; shock(0.17); pinned = std::min(1.0, pinned + 0.30 * close + 0.08);
	if (from) { g.audio.whiz(*from, to ? *to : *from, close); s = sign(-(from->x - eye.x) * std::cos(yaw) + (from->z - eye.z) * std::sin(yaw)); } startle(close, s);
	if (d < 0.7) { shk.r.kick(s * rand(0.8, 1.8) * close); shk.p.kick(rand(-1, 1) * close); } curse(0.22 * close); // the air it drags along slaps the case
}
/** Now and then it slips out. */
void Player::curse(double k) { double t = g.time; if (t < curseT || rnd() > k) return; curseT = t + rand(9, 22); g.later(rand(0.12, 0.4), [this] { if (!dead) g.say(this, chance(0.8) ? "near" : "close"); }); }
/** It hit the wall next to you, or the thing you are hiding behind. */
void Player::closeStrike(double d) { double k = clamp(1.05 - d * 0.42, 0, 0.9); if (k < 0.1 || dead) return; shock(0.10); pinned = std::min(1.0, pinned + 0.2 * k); startle(k); if (d < 0.8) g.audio.knock("bump", 0.8 * k, rand(0.9, 1.1)); }
/** A shot too close: shoulders up, chin down, knees give, the breath stops. The next few matter less, as they do. */
void Player::startle(double k, double from) {
	k *= lerp(1, 0.3, used); used = std::min(1.0, used + 0.38); if (k < 0.08 || dead) return; double s = from != 0 ? -from : chance(0.5) ? -1 : 1; if (from != 0) { sp.x.kick(from * 0.55 * k); bal.vx += from * 0.16 * k; bal.t = 0; }
	fright = std::max(fright, k); sp.p.kick(-1.3 * k); sp.r.kick(s * rand(0.5, 1.2) * k); sp.yw.kick(s * rand(0.4, 1.0) * k); gs.p.kick(-1.6 * k); gs.r.kick(-s * 1.4 * k); gs.z.kick(0.35 * k);
	if (k > 0.75 && !g.talking(this) && chance(0.3)) g.say(this, "gasp", {.loud = 0.8});
	if (k > 0.3) { gasp = rand(0.35, 0.6) * (0.6 + k); g.audio.play("sniff", {.gain = 0.55 * k, .wet = 0.03, .rate = rand(1.2, 1.35)}); g.audio.knock("cloth", 1.1 * k, 1.1); g.audio.knock("creak", 0.7 * k); if (act && !act->reload && act->name != "cuff" && act->name != "regrip" && act->name != "beside" && !working()) abort(); }
}
/** A hand lands on the shoulder: the vest takes it, and the camera on the vest feels it. */
void Player::tapped() { double s = chance(0.5) ? 1 : -1; for (double w : {0.0, 0.23}) g.later(w, [this, s] { if (dead) return; sp.y.kick(-0.42); sp.p.kick(-0.5); sp.r.kick(0.55 * s); sp.x.kick(0.10 * s); g.audio.knock("cloth", 0.9, 0.9); g.audio.knock("bump", 0.35, 1.1); }); }
/** A door in the way: the left hand comes off the gun and pushes it, or at a run the shoulder does. */
void Player::atDoor(Leaf&, const char* what0, double k) {
	if (dead) return; Audio& u = g.audio; std::string what = what0; double s = chance(0.7) ? 1 : -1; // mostly the left shoulder
	if (what == "hand") {
		sp.p.kick(-0.22 * k); sp.z.kick(0.10 * k); if (act && (act->reload || act->name == "cuff" || act->name == "jam" || act->name == "door" || act->name == "beside" || act->stroke >= 0 || act->to >= 0 || act->name == "draw")) return; if (sinceShot < 1.1 || ads > 0.5) return; // nobody lets go of the gun in a fight: the arm and the shoulder do it
		HandPose from = handNow0(), P = POSE().grip; ads *= 0.6; P.space = CAM; D6 v{rand(0.02, 0.05), rand(-0.05, -0.03), rand(0.04, 0.07), rand(-0.12, 0), rand(0.04, 0.16), rand(0.05, 0.16)};
		Act a; a.name = "door"; a.dur = 30; a.palm = &palm; a.on = true; a.keys = {{0, from}, {0.17, P}, {30, P}}; a.gun = {{0, D6(trk, trk + 6)}, {0.2, v}, {30, v}}; begin(std::move(a)); u.knock("cloth", 0.7 * k, rand(0.9, 1.1)); return;
	}
	if (what == "bash") { sp.r.kick(s * rand(3.2, 5) * k); sp.yw.kick(s * rand(1.2, 2.4) * k); sp.z.kick(1.9 * k); sp.p.kick(rand(1.4, 2.8) * k); sp.x.kick(-s * 0.9 * k); shk.p.kick(rand(-3, 3)); shk.r.kick(rand(-3, 3)); gs.p.kick(rand(-3, 0)); gs.x.kick(-s * 0.8); gs.r.kick(rand(-3, 3)); slip.r = clamp(slip.r + s * rand(0, 0.03), -0.16, 0.16); u.jolt(1.5 * k, 1); u.knock("cloth", 1.6 * k, 0.8); u.knock("creak", 1.1 * k, rand(0.8, 1.1), 0.05); gasp = std::max(gasp, 0.25); if (act && !act->reload && act->name != "cuff" && act->name != "beside" && act->stroke < 0 && act->to < 0 && act->name != "draw") abort(); return; }
	sp.z.kick(0.8 * k); sp.p.kick(0.7 * k); u.jolt(0.8 * k, 0.5); // it swings back into you
}
/** Keeps the glove flat on the leaf, and takes it back when the door has gone or the arm would have to follow too far. */
void Player::doorHand() {
	Act& A = *act; Palm& d = *A.palm; if (!A.on) return; V3 n, at = g.doors->point(*d.L, d.u, d.h = lerp(1.37, 1.03, crouch) + clamp(pitch * 0.25, -0.12, 0.1), d.side, &n), t = (at - eye).setY(0); double reach_ = t.len(), cross = t.x * camM.e[0] + t.z * camM.e[2], facing = -n.dot(t) / std::max(reach_, 1e-3); A.k += d.on ? 0 : 1;
	if ((A.k > 5 && actT > 0.26) || reach_ > 0.86 || (reach_ > 0.3 && facing < 0.42) || cross > 0.11 || sprint > 0.6 || (ads > 0.35 && actT > 0.2)) { A.on = false; HandPose was = A.keys[1].pose; A.gun = {{actT, D6(trk, trk + 6)}, {actT + 0.3, ZERO6}}; A.keys = {{actT, was}, {actT + 0.27, POSE().grip}}; A.dur = actT + 0.3; return; }
	Q4 iq = camQ.inv(); t = V3(-d.L->c * d.side, 0, d.L->s * d.side) * 0.30 + UP; t.addK(n, -t.dot(n)).norm(); // fingers up and a little inwards
	HandPose P = A.keys[1].pose; P.p = camM.inv() * at.with(n, 0.036).with(t, -0.088); P.f = iq * t; P.s = (iq * -n).cross(P.f).norm(); P.curl(F_FLAT).thumb(TH_OPEN); P.lift = 0.1; A.keys[1].pose = A.keys[2].pose = P;
}
bool Player::beside() {
	if (dead || beside1 || sprint > 0.4 || (act && (act->reload || act->name == "cuff" || act->name == "jam" || act->name == "door" || act->stroke >= 0 || act->to >= 0 || act->name == "draw"))) return false; Body* best = nullptr; double bs = 1.75; for (Person* h : g.crowd) { Body* b = h->flesh(); if (!b || !b->wounded || !b->rag || b->rag->late() < 0.2 || b->rag->held) continue; const V3 c = b->rag->p[CH]; const double d = hypot2(c.x - pos.x, c.z - pos.z), off1 = std::abs(angDiff(std::atan2(-(c.x - pos.x), -(c.z - pos.z)), yaw)); if (d < bs && (off1 < 1.0 || d < 0.5) && world.clear(eye, {c.x, 0.5, c.z})) { bs = d; best = b; } } if (!best) return false;
	if (act) abort(); const bool ours = best->team == team, tall = arm && !ours; // the rifle is too long to kneel with: that one is done standing
	 HandPose from = handNow0(), P = POSE().grip; P.space = CAM; const double D = ours ? 2.9 : 1.75; const D6 v = tall ? D6{0, 0.02, 0.03, 0, 0, 0} : D6{0.045, 0.030, 0.235, -0.02, 0.05, 0.10}, low{0.10, -0.10, 0.10, -0.5, 0.25, 0.3};
	Act a; a.name = "beside"; a.dur = D; a.aim = 0; a.on = !tall; a.stay = tall; if (tall) a.keys = {{0, from}, {0.3, POSE().grip}, {D, POSE().grip}}; else a.keys = {{0, from}, {0.50, P}, {D - 0.42, P}, {D, POSE().grip}}; a.gun = {{0, D6(trk, trk + 6)}, {0.4, ours ? low : v}, {D - 0.42, ours ? low : v}, {D, ZERO6}}; if (tall) a.events = {{1.02, "end"}}; else a.events = {{0.10, "kneel"}, {0.48, "press"}, {ours ? 0.75 : 1.02, ours ? "comfort" : "end"}, {D - 0.45, "rise"}}; beside1 = best; wasLow = wantCrouch; wasPitch = clamp(aimPitch, -0.25, 0.1); wantCrouch = !tall; begin(std::move(a)); return true;
}
/** The glove stays on the chest while it moves under it. */
void Player::besideHand(double dt) {
	Act& A = *act; const Ragdoll& R = *beside1->rag; if (!A.on || actT > A.dur - 0.45) return; const V3 c = R.p[CH]; V3 f = V3(c.x - eye.x, 0, c.z - eye.z).norm(); const V3 at = c + V3(0, 0.245, 0) - f * 0.03; f.y = -0.20; /* on the vest, not in it */ const Q4 iq = camQ.inv(); HandPose P = handPose(CAM, camM.inv() * at.with(normV(f), -0.07), iq * f, iq * V3(0, -1, 0), F_OPEN, TH_OPEN); P.lift = 0; A.keys[1].pose = A.keys[2].pose = P; (void)dt;
}
void Player::damage(double n, const V3& from, const DamageO& o) {
	if (dead) return; Audio& a = g.audio; Fx& fx = g.fx; std::string part = o.part; bool head = o.head; health = head ? 0 : health - n; headshot = head || o.blast; shock(0.4); pinned = 1; g.pipe.glitch = head ? 1 : 0.8;
	V3 t = from - eye; lastHit = Blow(); lastHit.i = head ? 2 : part == "leg" ? 11 : chance(0.7) ? 1 : 0; lastHit.dir = normV({t.x, t.y * 0.4, t.z}) * -1; lastHit.power = o.blast ? 5.5 : (head ? 2.1 : rand(1.8, 2.8)) * (1 + (o.push - 1) * 1.3); lastHit.head = head; lastHit.at = true; lastHit.point = {eye.x, eye.y + (head ? 0.2 : part == "leg" ? -0.75 : -0.12), eye.z}; if (!o.blast) fx.bloodHit(lastHit.point, lastHit.dir, {.head = head, .own = true});
	// Nothing is painted on the screen. The case takes the blow with the body: a thud through the shell, a torn
	// moment of sound, the picture thrown away from where the shot came from, and dust off the vest.
	bool plate = part == "plate"; a.play("flesh", {.gain = 1.2, .body = true}); a.knock(plate ? "plate" : "bump", 1.9, rand(0.85, 1)); a.knock("thump", 1.1, 0.9); a.knock("tick", 1.2, 1, 0.02); a.knock("creak", 1, rand(0.8, 1.1), 0.05); a.duck(0.18, 0.03); a.ring(plate || o.blast ? 0.75 : 0.55);
	if (doing("beside")) abort(); if (!head) { if (health > 0) g.cryOut(*this, part == "leg"); wind = plate ? 1 : 0.6; gasp = plate ? rand(0.8, 1.2) : 0.45; }
	for (int i = 0; i < 5; i++) { V3 at = eye.with(lastHit.dir, -0.32).setY(lastHit.point.y), v = lastHit.dir * -rand(0.3, 1.6); v.add(V3{rand(-0.4, 0.4), rand(0, 0.7), rand(-0.4, 0.4)}); fx.puff(at, v, {.size = rand(0.03, 0.07), .grow = rand(0.3, 0.6), .life = rand(0.35, 0.9), .a = rand(0.14, 0.3), .c = {0.42, 0.41, 0.38}, .drag = 5}); }
	t = from - pos; double an = angDiff(std::atan2(-t.x, -t.z), yaw), side = std::sin(an), front = std::cos(an), hard = (plate ? 1.25 : 1) * (1 + (o.push - 1) * 0.8); // side: + when it came from the left
	sp.r.kick(-side * 10 * hard + rand(-2, 2)); sp.yw.kick(-side * 5 * hard); sp.p.kick((front > 0 ? rand(3, 6) : rand(-7, -4)) * hard); sp.z.kick(front * 2.6 * hard); sp.x.kick(side * 2.4 * hard); shk.p.kick(rand(-6, 6)); shk.r.kick(rand(-6, 6)); gs.p.kick(rand(-6, 1)); gs.x.kick(side * 1.6); gs.r.kick(rand(-7, 7)); gs.y.kick(-0.9); { double r1 = rand(0.02, 0.09), r2 = rand(-0.03, 0.03); slip.r = clamp(slip.r - side * r1 + r2, -0.16, 0.16); } slip.p += rand(-0.05, 0.02); slip.y += rand(-0.05, 0.05);
	if (part == "arm") { numb = 1; gs.p.kick(rand(-9, -5)); gs.yw.kick(side * rand(3, 6)); aimYaw -= side * rand(0.05, 0.14); aimPitch -= rand(0.02, 0.10); } else { numb = std::max(numb, 0.45); aimYaw -= side * rand(0.02, 0.07); aimPitch += rand(-0.05, 0.05); }
	if (part == "leg") { limp = std::min(1.0, limp + 0.7); buckle = 1; kn.kick(1.5); } else if (plate) kn.kick(0.6);
	vel.addK(t.setY(0).norm(), (part == "leg" ? -0.9 : -1.7) * o.push); if (o.push > 1.3) { kn.kick(1.6 * o.push); wind = 1; gasp = std::max(gasp, 1.1); a.knock("thud", 1.3, 0.8); } if (act && act->reload && chance(0.6)) abort();
	// Knocked off balance: the torso goes first, the feet have to catch up with it.
	double k = rand(1.0, 1.7) * (1 + crouch * -0.35); bal.vx += side * k * 0.9 + rand(-0.4, 0.4); bal.vz += front * k; bal.t = 0; bal.n = 1 + (int)(rnd() * 3); ads *= 0.3;
	if (health <= 0) { g.lastBreath(*this, head); die(); g.playerDown(o.by, head); }
}
void Player::die() { dead = true; deadT = 0; if (headshot) { g.pipe.glitch = 1.6; g.audio.ring(1.4); } act = nullptr; held = false; V3 v{rand(-0.6, 0.6), 0.6, rand(-0.6, 0.6)}; lostArm = arm; lostGun = g.host.drop(dropped(arm, sg).c_str(), gunM, v); showArms = false; if (shell) shell->drop(*this, lastHit); }

// -------------------------------------------------------------- actions
void Player::begin(Act a) { if (arm == SHOTGUN) { if (!a.gun.empty() && a.gun[0].t <= 0) a.gun[0].v = D6(trk, trk + 6); if (!a.body.empty() && a.body[0].t <= 0) a.body[0].v = {bod[0], bod[1], bod[2]}; } /* one movement runs into the next */ guided = false; act = std::make_shared<Act>(std::move(a)); actT = 0; actE = 0; if (act->reload && magIn) kindLast = act->kind; }
/** Interrupted: whatever state the magazine is in stays that way. */
void Player::abort() {
	if (act && act->reload) g.audio.play("cloth", {.gain = 0.5}); gun.held = 0; lensFix = onCase = held = rfl.riding = false; if (magIn && arm != SHOTGUN) (arm ? rfl.mag : gun.mag) = true; // a check that was cut short puts the magazine back
	HandPose from = handNow0(); double T = clamp(0.16 + from.p.dist(POSE().grip.p) * 0.5, 0.18, 0.34); // the further away, the longer it takes
	Act a = regrip(); a.dur = T; a.keys = {{0, from}, {T, POSE().grip}}; a.events.clear(); a.gun = {{0, D6(trk, trk + 6)}, {T, ZERO6}}; begin(std::move(a));
}
void Player::reload() {
	if (jam && !arm && !dead) { if (!act || (act->name != "jam" && act->name != "cuff")) { begin(clearJam(stress)); if (chance(0.75)) g.say(this, "jam", {.loud = sinceDanger < 6 ? 1 : 0.5}); } return; }
	if (dead || (act && (act->reload || act->name == "cuff"))) return; if (act && (act->stroke >= 0 || act->to >= 0 || act->name == "draw")) { bLoad = arm || act->to > 0; return; } if (arm == SHOTGUN) return fill(); if (magIn && ammo >= full() && chambered) return check_();
	if (arm && !opened && !chambered && magIn && ammo > 0) return bolt(rifle::FULL);
	if (mags <= 0) { g.say(this, "empty"); return; } begin(arm ? loadRifle(stress, !magIn) : makeReload(stress, gun.locked || !chambered, !magIn)); if (g.inMatch() && sinceDanger < 5 && chance(0.6)) for (Person* m : g.mates(*this)) if (m->pos.dist(pos) < 20) { g.say(this, "load", {.delay = 0.15}); break; }
}
void Player::check_() { if (jam && !arm) return reload(); if (act || dead) return; if (!arm) begin(magCheck()); else if (!opened) bolt(chambered ? rifle::PEEK : ammo > 0 && magIn ? rifle::FULL : rifle::OPEN); else if (arm == SHOTGUN) fill(); }
void Player::event(const std::string& n) {
	Audio& a = g.audio; if (boltEvent(n)) return;
	if (n == "release") { a.play("magOut", CLOSE(0.75)); dropMag(false); magIn = false; ammo = 0; gun.mag = false; gs.y.kick(0.12); }
	else if (n == "grab") { a.play("cloth", CLOSE(0.75)); held = true; }
	else if (n == "slip") { dropMag(true); held = false; mags = std::max(1, mags - 1); g.say(this, "near", {.sub = 0, .loud = 0.4}); shock(0.05); }
	else if (n == "kneel") { a.play("cloth", CLOSE(0.8, 0.9)); a.play("gear", {.gain = 0.5, .wet = 0.1}); a.knock("creak", 0.6, 0.9); }
	else if (n == "press") { if (beside1) { beside1->rag->push(CH, {0, -1, 0}, 0.5 / 90); a.play("cloth", {.gain = 0.8, .pos = beside1->rag->p[CH], .wet = 0.3, .rate = 0.85}); } sp.y.kick(-0.35); sp.p.kick(-0.3); }
	else if (n == "end") { const int was = g.shots; pull = false; rest = 0; fire(); if (beside1 && g.shots != was) { Body* b = beside1; g.later(0.02, [b] { b->finish(0.35); }); } }
	else if (n == "comfort") { g.say(this, "comeon", {.rank = 2}); if (beside1 && beside1->wounded) { const double more = rand(10, 20); beside1->rag->linger += more; beside1->rag->cap += more; } }
	else if (n == "rise") { wantCrouch = wasLow; a.play("cloth", CLOSE(0.7, 1.05)); a.play("gear", {.gain = 0.45, .wet = 0.1}); }
	else if (n == "clack") { a.play("click", CLOSE(1)); a.play("metal", CLOSE(0.10, 1.9)); gs.y.kick(0.35); gs.r.kick(rand(-1.4, 1.4)); sp.p.kick(rand(-0.2, 0.2)); }
	else if (n == "seat") { a.play("magIn", CLOSE(0.52)); a.knock("bump", 0.3, 1.1); magIn = true; mags--; ammo = MAG; gun.mag = true; held = false; gs.y.kick(0.55); gs.p.kick(0.9); sp.y.kick(0.1); }
	else if (n == "drop") { a.play("slide", CLOSE(0.62)); a.knock("bump", 0.35, 1.2); gun.release(); gs.p.kick(-1.3); gs.z.kick(-0.35); if (ammo > 0) { ammo--; chambered = true; } }
	else if (n == "unseat") { a.play("magOut", CLOSE(0.45)); gun.mag = false; held = true; }
	else if (n == "read") g.caption("", ammo > 6 ? "Magazine full" : ammo > 4 ? "More than half" : ammo > 2 ? "Less than half" : ammo > 0 ? "Almost empty" : "Empty", 1.2);
	else if (n == "seatcheck") { a.play("magIn", CLOSE(0.75)); gun.mag = true; held = false; gs.y.kick(0.35); }
	else if (n == "cloth") a.play("cloth", CLOSE(0.5)); else if (n == "zip") { a.play("zip", CLOSE(0.9)); g.cuffed(); }
	else if (n == "lensGrab") { onCase = true; a.knock("bump", 1.3, 0.9); a.knock("cloth", 1.6, 0.8); a.knock("tick", 1.0, 1, 0.03); a.knock("creak", 0.8, 0.9, 0.05); sp.p.kick(0.6); sp.r.kick(rand(-0.9, 0.9)); lensBusy = 0.7; sinceFix = 0; }
	else if (n == "lensCreak") { a.knock("creak", 1.7, rand(0.8, 1.1)); { double r = rand(1.0, 1.3), d = rand(0.10, 0.2); a.knock("creak", 1.2, r, d); } a.knock("cloth", 1.3, rand(0.75, 1)); { double r = rand(0.8, 1.1), d = rand(0.05, 0.25); a.knock("tick", 0.9, r, d); } lensBusy = 0.5; lensFix = true; if (g.pipe.smudge > 0.12 || g.fx.dirty > 0.1) { wiping = 0.3; g.fx.wipe(); } } // a thumb across the glass while it is there
	else if (n == "lensPress") { onCase = false; a.knock("bump", 1.4, 1.1); a.knock("tick", 1.6, 0.9); a.knock("cloth", 0.9, 1.1, 0.04); sp.z.kick(0.35); sp.p.kick(-0.9); lensFix = false; }
	else if (n == "slideBack") { a.play("rack", CLOSE(0.5, 0.9)); gun.held = 0.34; } else if (n == "slideHome") { a.play("slide", CLOSE(0.45, 1.15)); gun.held = 0; gs.z.kick(-0.12); }
	else if (n == "pat") { a.knock("cloth", 1.0, rand(0.8, 0.95)); a.knock("bump", 0.6, 1.1); a.play("gear", {.gain = 0.6, .wet = 0.08}); } else if (n == "glove") a.play("cloth", {.gain = 0.45, .wet = 0.05, .rate = 1.35}); else if (n == "sigh") a.play("sniff", {.gain = 0.5, .wet = 0.05, .rate = 0.62});
	else if (n == "tap") { a.play("magIn", CLOSE(0.55, 0.9)); a.knock("bump", 0.6, 1.2); gs.y.kick(0.7); gs.p.kick(1.5); sp.y.kick(0.12); }
	else if (n == "rack") { a.play("rack", CLOSE(0.75)); gun.jammed = false; gun.held = 1; gs.z.kick(0.5); gs.p.kick(1.2); if (brass) { brass = false; g.fx.casing(gunM * EJECT, gunQ * normV({-0.25, 0.3, -1}) * 0.45, vel); } }
	else if (n == "rackShort" || n == "rackHome") { a.play("slide", CLOSE(0.68)); a.knock("bump", 0.35, 1.2); gun.held = 0; gs.p.kick(-1.4); gs.z.kick(-0.4); if (n == "rackHome") { jam = false; if (ammo > 0) { ammo--; chambered = true; } } }
	else if (n == "radioKey") a.play("key", {.gain = 0.5, .wet = 0.04, .rate = rand(0.94, 1.04)}); else if (n == "radioEnd") a.play("key", {.gain = 0.3, .wet = 0.03, .rate = 0.88});
}
void Player::dropMag(bool fromHand) { V3 v = vel * 0.6; v.add(V3{rand(-0.15, 0.15), -0.7, rand(-0.15, 0.15)}); g.host.drop(make(arm).mag, fromHand ? heldM : gunM * (arm ? M4::comp(rifle::MAG_AT, Q4()) : magHome), v); }
void Player::setTorch(bool on, bool quiet) { torch.on = on; if (!quiet) g.audio.play("click", {.gain = 0.8, .wet = 0.2}); }

/** Steps the gun's own springs finely enough to land each blow of the slide where it belongs. */
void Player::recoil(double dt) {
	int n = std::max(1, (int)std::ceil(dt / 0.003)); double h = dt / n;
	for (int i = 0; i < n; i++) { for (int j = (int)knocks.size() - 1; j >= 0; j--) { auto& K = knocks[(size_t)j]; if ((K[0] -= h) <= 0) { rc.p.kick(K[1] * (1 - prop * 0.30)); rc.z.kick(K[2]); rc.y.kick(K[3] * (1 + prop * 0.55)); rc.yw.kick(K[4]); rc.r.kick(K[5]); rc.push.kick(K[6]); knocks.erase(knocks.begin() + j); } } for (Spring* s : {&rc.p, &rc.z, &rc.y, &rc.yw, &rc.r, &rc.push}) s->step(h); }
}
/** The blows that reach the camera through the chest, each in its own time: {when, sp.p, sp.yw, sp.r, sp.z, sp.y, shk.p, shk.r, shk.z}. Only the rifle needs them; a pistol's are too short to tell apart. */
void Player::thump(double dt) {
	Spring* const S[8] = {&sp.p, &sp.yw, &sp.r, &sp.z, &sp.y, &shk.p, &shk.r, &shk.z};
	for (size_t j = 0; j < blows.size();) { auto& B = blows[j]; if ((B[0] -= dt) > 0) { j++; continue; } for (size_t i = 0; i < 8; i++) S[i]->kick(B[i + 1]); blows.erase(blows.begin() + (std::ptrdiff_t)j); }
}
void Player::fire() {
	if (dead) return;
	if (act) { if (act->reload && magIn && actT > act->dur - 0.32) return; if (act->name == "cuff" || act->to >= 0 || working() || (act->name == "draw" && actT < act->dur * 0.7)) return; if (act->name == "beside") {} else if (act->reload && chambered && !(arm ? opened : gun.locked)) abort(); else if (act->reload) return; else if (act->name != "regrip") abort(); }
	if (ready > 0.75 || sprint > 0.5 || cool > 0) return; if (rest > 0.15) { pull = true; return; } // a lowered gun has to come up first
	if (arm) return arm == SHOTGUN ? boom() : shoot();
	if (jam) { if (act) return; trig = 1; cool = 0.25; g.audio.play("click", {.gain = 0.8, .wet = 0.2}); gs.p.kick(-1.1); dry = rand(0.16, 0.34); return; } // the trigger goes dead, the hand still flinches
	if (!chambered) { if (cool <= 0) { g.audio.play("dry", {.gain = 1, .wet = 0.2}); trig = 1; cool = 0.22; gs.p.kick(-0.7); } if (mags > 0 && !act) dry = 0.22; return; }
	const bool last = !magIn || ammo == 0, stuck = !last && ammo > 0 && !nojam && (jamNext || (g.time - jamAt > 90 && rnd() < 0.003 + 0.008 * heat)); jamNext = false; if (last) chambered = false; else ammo--; gun.fire(last && magIn, stuck); if (stuck) { jam = true; chambered = false; ammo++; jamAt = g.time; brass = true; } if (last && !magIn) gun.locked = false;
	cool = 0.115; trig = 1; sinceShot = 0; string++; g.shots++; shock(0.055); contact = true;
	V3 o = gunM * MUZZLE; Q4 q = Q4::rot(gunM); V3 d = normV(q * V3(1, 0, 0));
	d.x += rand(-0.0035, 0.0035); d.y += rand(-0.0035, 0.0035); d.z += rand(-0.0035, 0.0035); d.norm(); // the barrel itself is good to about a hand's width at 25 m
	double lit = g.fx.muzzle(o, q, true); bool big = zone && (zone->name == "hall" || zone->name == "bay"); g.audio.ownShot(big ? 1 : 0); g.audio.ring(0.05); g.pipe.burn(lit, g.around(eye));
	V3 ej = gunM * EJECT, out = q * normV({-0.22, 0.75, -1}); if (!stuck) g.fx.casing(ej, out, vel); { V3 v = out * rand(0.7, 1.5); g.fx.puff(ej, v, {.size = 0.02, .grow = rand(0.12, 0.24), .life = rand(0.25, 0.5), .a = rand(0.10, 0.2), .c = {0.7, 0.69, 0.68}, .drag = 5, .lift = 0.2, .glow = 0.004}); }
	// Two locked arms soak up more than one; a tired, frightened grip soaks up less, and every shot in a hurry loosens it a little more.
	const double loose = 1.22 * (1 + std::min(0.42, std::max(0.0, string - 1) * 0.07)) * (1 + numb * 0.5) * (1 + stress * 0.45) * lerp(1.12, 0.92, ads) * lerp(1, 0.88, crouch) * lerp(1, 1.55, one) * rand(0.9, 1.12), side = rand(-1, 1), F = loose;
	// Three blows, not one: the bullet leaves and the slide drags on the frame; the slide slams into its stop and
	// the muzzle climbs; the slide slams shut and tips it forward again. Then the arms bring it back down.
	knocks.push_back({0, 2.3 * F, 0.95 * F, 0.15 * F, side * 0.4 * F, side * 0.5 * F, 0.36 * F}); knocks.push_back({SLIDE_OPEN, 5.1 * F, 0.70 * F, 0.55 * F, (side * 1.2 - 0.4) * F, (side * 1.5 - 1.2) * F, 0.34 * F}); if (!last) { double j = stuck ? 0.35 : 1; knocks.push_back({SLIDE_SHUT, -1.25 * F * j, -0.30 * F * j, -0.12 * F * j, 0, side * -0.4 * F * j, 0}); }
	// The chest takes a sharp knock a few milliseconds long, then the body rocks back.
	{ double r = rand(0.6, 1), s = chance(0.5) ? -1 : 1; shk.p.kick(r * s * 1.75 * loose); } { double r = rand(0.4, 1), s = chance(0.5) ? -1 : 1; shk.r.kick(r * s * 1.9 * loose); } shk.z.kick(0.75 * loose); sp.p.kick(0.80 * loose); sp.r.kick(rand(-0.75, 0.75) * loose); sp.yw.kick(rand(-0.55, 0.55) * loose); sp.y.kick(-0.16 * loose); sp.z.kick(0.24 * loose); clipP.kick(0.55 * loose * pose0.loose); clipR.kick((side > 0 ? 0.40 : -0.40) * loose * pose0.loose);
	climb += 0.022 * loose; aimPitch += 0.022 * loose; aimYaw += (rand(-0.010, 0.010) - 0.002) * loose; heat = std::min(1.0, heat + 0.16); g.bullet(o, d, *this);
}
// -------------------------------------------------------------- the rifle
/** The other gun is in hand from here on, with whatever is left in it. */
void Player::rearm(int to) {
	if (to != arm) { Kept& a = kept[arm]; a.ammo = ammo; a.mags = mags; a.chambered = chambered; a.magIn = magIn; a.opened = opened; const Kept& b = kept[to]; ammo = b.ammo; mags = b.mags; chambered = b.chambered; magIn = b.magIn; opened = b.opened; last = arm; } arm = inHands = to; foreBack = to == SHOTGUN ? sg.back : 0; pick = to; if (wish == to) wish = -1; hasMag = held = gripped = false; cool = dry = 0; boltT = 0.15; still = 0;
	// A long gun with the butt in the shoulder comes back slower and carries the whole upper body with it.
	if (arm == SHOTGUN) rc = {{104, 13.6}, {780, 43}, {235, 19}, {140, 13.4}, {155, 13.2}, {70, 11}}; else if (arm) rc = {{112, 14.5}, {900, 48}, {260, 20}, {150, 14}, {170, 14}, {80, 12}}; else rc = {{330, 28}, {520, 36}, {380, 31}, {330, 28}, {330, 28}, {210, 24}};
}
void Player::change(int to) { if (!both || dead || to < 0 || to >= ARMS) return; wish = to == arm && !(act && act->to >= 0) ? -1 : to; bLoad = false; if (wish >= 0 && act && act->to < 0 && !working() && act->name != "cuff" && act->name != "draw" && act->name != "regrip") abort(); }
void Player::bolt(int kind) {
	if (arm == SHOTGUN) { const double calm = lerp(1.15, 0.78, clamp(stress * 1.2, 0, 1)), T = (kind == rifle::OPEN ? 0.34 : kind == rifle::SHUT ? 0.34 : kind == rifle::PEEK ? 1.30 : 0.50) * calm * (1 + numb * 0.45) * rand(0.92, 1.10); return begin(workPump(kind, T, ads)); }
	const double calm = lerp(1.12, 0.80, clamp(stress * 1.2, 0, 1)), T = (kind == rifle::OPEN ? 0.72 : kind == rifle::SHUT ? 0.74 : kind == rifle::PEEK ? 1.55 : 1) * calm * (1 + numb * 0.35) * rand(0.93, 1.09); begin(workBolt(kind, T, ads)); }
/** Its moving parts, one frame further. */
void Player::feed(double dt) {
	if (arm == SHOTGUN) {
		pump::Shotgun& S = sg; S.trig = std::max(0.0, S.trig - dt * 7); if (act && act->stroke >= 0) S.back = pump::drawn(act->stroke, actT / act->dur); else S.back = damp(S.back, opened ? 1 : 0, 30, dt); S.live = chambered; S.w = gunM; foreBack = S.back;
		const double up = S.riding ? smooth(clamp((1 - S.back) / 0.42, 0, 1)) * (1 - smooth(clamp((0.12 - S.back) / 0.12, 0, 1))) : held && guided && act && act->stage != "port" ? 1 : 0; S.lift = S.riding ? up : damp(S.lift, up, 22, dt); return; // the ramp: a shell pushes it up from below on its way into the tube, and rides up on it into the barrel
	}
	rifle::Rifle& R = rfl; R.trig = std::max(0.0, R.trig - dt * 7); if (act && act->stroke >= 0) { const auto W = rifle::work(act->stroke, actT / act->dur, rifle::OWN[1]); R.lift = W.lift; R.back = W.back; } else { const double to = opened ? 1 : 0; R.back = damp(R.back, to, 26, dt); R.lift = damp(R.lift, to, R.back > 0.03 && !opened ? 0 : 26, dt); }
	R.cock = std::max(R.cock, R.lift); R.round = magIn && ammo > 0 && (R.riding || R.back > 0.35);
}
void Player::shoot() {
	Audio& u = g.audio; if (!chambered) { if (opened || (!rfl.brass && (ammo == 0 || !magIn))) { u.play("dry", {.gain = 0.9, .wet = 0.2}); trig = 1; cool = 0.3; gs.p.kick(-0.5); if (mags > 0 && !act) dry = 0.2; } else boltT = 0; return; } if (!rfl.shut()) return;
	chambered = false; rfl.brass = true; rfl.cock = 0; rfl.trig = 1; cool = 0.35; trig = 1; sinceShot = 0; string++; g.shots++; shock(0.07); contact = true; boltT = rand(0.30, 0.46) * lerp(1.1, 0.72, stress);
	const Q4 q = Q4::rot(gunM); const V3 o = gunM * rifle::MUZZLE; V3 d = normV(q * V3(1, 0, 0)); { const double a = rand(-0.0009, 0.0009), b = rand(-0.0009, 0.0009), c = rand(-0.0009, 0.0009); d = normV(d + V3(a, b, c)); }
	const double lit = g.fx.blaze(o, q, true); const bool big = zone && (zone->name == "hall" || zone->name == "bay"); u.ownRifle(big ? 1 : 0); u.ring(0.16); g.pipe.burn(lit, g.around(eye));
	// Four kilos come back at close to three metres a second, eighteen joules of it. First the butt drives into the shoulder and nothing else moves. Then the shoulder gives: it goes back, the trunk
	// turns after it, and the barrel climbs over the place it is held at. The camera hangs from that chest, so it gets the blow a moment later than the gun. Nobody holds this one still; it is brought back down.
	const double F = (1 + numb * 0.4) * (1 + stress * 0.22) * lerp(1.20, 0.96, ads) * lerp(1, 0.85, crouch) * lerp(1, 1.5, one) * rand(0.92, 1.10), side = rand(-0.35, 1); // it always goes a little to the right, away from the cheek
	knocks.push_back({0, 0.45 * F, lerp(3.7, 2.7, ads) * F, 0.05 * F, 0, side * 0.3 * F, 0.55 * F}); knocks.push_back({0.018, 2.50 * F, lerp(1.1, 0.7, ads) * F, 0.50 * F, -(0.30 + side * 0.65) * F, (0.5 + side * 0.8) * F, 0.50 * F}); knocks.push_back({0.17, -0.40 * F, -0.45 * F, -0.12 * F, side * 0.2 * F, -side * 0.4 * F, -0.20 * F});
	{ const double r = rand(0.75, 1), s1 = chance(0.5) ? -1 : 1, r2 = rand(0.6, 1), s2 = chance(0.5) ? -1 : 1; blows.push_back({0.010, 0.4 * F, 0, 0, 0, 0, r * s1 * 4.4 * F, r2 * s2 * 4.6 * F, 0.55 * F}); }
	blows.push_back({0.026, 2.0 * F, (-1.7 + rand(-0.4, 0.4)) * F, (0.9 + rand(-0.8, 0.8)) * F, 0.75 * F, -0.42 * F, rand(-1.8, 1.8) * F, rand(-1.8, 1.8) * F, 0.35 * F}); blows.push_back({0.21, -0.75 * F, 0.55 * F, -0.35 * F, -0.35 * F, 0.12 * F, 0, 0, 0});
	clipP.kick(1.7 * F * pose0.loose); clipR.kick((side > 0 ? 1.2 : -1.2) * F * pose0.loose);
	bal.vz += 0.30 * F; bal.vx += 0.07 * F; bal.t = std::min(bal.t, 0.04); climb += 0.052 * F; aimPitch += 0.052 * F; aimYaw -= side * 0.016 * F; heat = std::min(1.0, heat + 0.30); g.bullet(o, d, *this);
}
/** The shotgun goes off. Thirty-two grams of lead and as much again of powder, wad and gas leave at four hundred metres a second, and three and a half kilos of gun come back at almost five: thirty-eight joules, twice the
 * rifle's. First the butt sinks into the shoulder. Then the shoulder goes with it, the trunk after the shoulder, and the barrel climbs past the ceiling lamps; the weight goes onto the back foot. The left hand does not wait until all that is over: it
 * pulls the fore-end back while the gun is still coming down. */
void Player::boom() {
	Audio& u = g.audio; if (!chambered || opened) { if (opened || (!sg.hull && ammo == 0)) { u.play("sdry", {.gain = 0.9, .wet = 0.2}); trig = 1; cool = 0.3; gs.p.kick(-0.6); if (mags > 0 && !act) dry = 0.16; } else boltT = 0; return; } if (!sg.shut()) return;
	chambered = false; sg.hull = true; sg.trig = 1; cool = 0.30; trig = 1; sinceShot = 0; string++; g.shots++; shock(0.08); contact = true; boltT = rand(0.17, 0.27) * lerp(1.2, 0.70, stress);
	const Q4 q = Q4::rot(gunM); const V3 o = gunM * pump::MUZZLE; V3 d = normV(q * V3(1, 0, 0)); { const double a = rand(-0.0022, 0.0022), b = rand(-0.0022, 0.0022), c = rand(-0.0022, 0.0022); d = normV(d + V3(a, b, c)); }
	const double lit = g.fx.boom(o, q, true); g.fx.wad(o, d, vel); const bool big = zone && (zone->name == "hall" || zone->name == "bay"); u.ownShotgun(big ? 1 : 0); u.ring(0.18); g.pipe.burn(lit, g.around(eye));
	const double F = (1 + numb * 0.45) * (1 + stress * 0.20) * lerp(1.18, 0.95, ads) * lerp(1, 0.86, crouch) * lerp(1, 1.5, one) * rand(0.92, 1.10), side = rand(-0.45, 1);
	knocks.push_back({0, 0.70 * F, lerp(5.3, 3.9, ads) * F, 0.05 * F, 0, side * 0.4 * F, 0.90 * F}); knocks.push_back({0.020, 3.05 * F, lerp(1.9, 1.2, ads) * F, 0.72 * F, -(0.35 + side * 0.80) * F, (0.6 + side * 1.0) * F, 0.95 * F}); knocks.push_back({0.19, -0.60 * F, -0.70 * F, -0.18 * F, side * 0.25 * F, -side * 0.5 * F, -0.32 * F});
	{ const double r = rand(0.75, 1), s1 = chance(0.5) ? -1 : 1, r2 = rand(0.6, 1), s2 = chance(0.5) ? -1 : 1; blows.push_back({0.009, 0.5 * F, 0, 0, 0, 0, r * s1 * 5.6 * F, r2 * s2 * 5.8 * F, 0.80 * F}); }
	blows.push_back({0.028, 3.1 * F, (-2.4 + rand(-0.5, 0.5)) * F, (1.2 + rand(-1.0, 1.0)) * F, 1.25 * F, -0.60 * F, rand(-2.2, 2.2) * F, rand(-2.2, 2.2) * F, 0.45 * F}); blows.push_back({0.23, -1.15 * F, 0.80 * F, -0.45 * F, -0.60 * F, 0.18 * F, 0, 0, 0});
	clipP.kick(2.3 * F * pose0.loose); clipR.kick((side > 0 ? 1.6 : -1.6) * F * pose0.loose); bal.vz += 0.50 * F; bal.vx += 0.11 * F; bal.t = std::min(bal.t, 0.04); climb += 0.070 * F; aimPitch += 0.070 * F; aimYaw -= side * 0.022 * F; heat = std::min(1.0, heat + 0.34); g.volley(o, d, *this);
}
/** Loading it, in whatever state it is: one through the side when it stands open, and then one after the other from below. */
void Player::fill() {
	const int room = pump::TUBE - ammo; if (!chambered && !opened) { bLoad = mags > 0 && (room > 0 || ammo == 0); return bolt(ammo > 0 ? rifle::FULL : rifle::OPEN); } if (opened && sg.riding) { bLoad = room > 0; return bolt(rifle::SHUT); }
	if (chambered && room <= 0) return check_(); if (mags <= 0) { g.say(this, "empty"); return; } const bool first = opened; bLoad = first && mags > 1; begin(first ? loadPort(stress, sg.side) : loadTube(stress, std::min(room, mags), sg.side));
	if (g.inMatch() && sinceDanger < 5 && chance(0.4)) for (Person* m : g.mates(*this)) if (m->pos.dist(pos) < 20) { g.say(this, "load", {.delay = 0.15}); break; }
}
/** The same for the shotgun's movements. */
bool Player::pumpEvent(const std::string& n) {
	Audio& a = g.audio; const bool peek = act && act->stroke == rifle::PEEK; auto felt = [&](double p, double z, double r, double cam1) { gs.p.kick(p); gs.z.kick(z); gs.r.kick(r); sp.p.kick(cam1); sp.r.kick(-cam1 * 0.5); };
	if (n == "pumpBack") { a.play("pumpBack", CLOSE(0.85)); a.knock("cloth", 0.4, 1.1); if (act && act->stroke == rifle::OPEN) opened = true; }
	else if (n == "pumpOut") { // it stops dead against the end of its way, and what was in the chamber flies
		a.knock("bump", 0.55, 0.9); felt(-1.1, 0.55, 0.7, 0.30); if (sg.hull) { sg.hull = false; const V3 out = gunQ * normV({-0.30, 0.42, 1}); g.fx.hull(gunM * pump::PORT, out * rand(1.7, 2.6), vel, gunQ); for (int i = 0; i < 4; i++) { const V3 v = out * rand(0.25, 0.9); g.fx.puff(gunM * pump::PORT, v, {.size = 0.022, .grow = rand(0.14, 0.32), .life = rand(0.6, 1.4), .a = rand(0.10, 0.20), .c = {0.74, 0.73, 0.71}, .drag = 4, .lift = 0.25, .glow = 0.004}); } }
		if (ammo > 0 && act && act->stroke == rifle::FULL) sg.riding = true;
	}
	else if (n == "pumpHome") a.play("pumpHome", CLOSE(peek ? 0.5 : 0.9));
	else if (n == "pumpShut") { a.knock("bump", peek ? 0.25 : 0.5, 1.1); if (!peek) felt(1.0, -0.50, -0.6, -0.26); opened = false; if (sg.riding) { sg.riding = false; if (act && act->stroke == rifle::FULL) ammo--; chambered = true; } }
	else if (n == "pumpEase") a.play("pumpBack", CLOSE(0.40, 0.80));
	else if (n == "pumpPeek") g.caption("", ammo >= pump::TUBE ? "One in the chamber, tube full" : ammo > 2 ? "One in the chamber, more than half left" : ammo > 0 ? "One in the chamber, almost empty" : "Last shell", 1.4);
	else if (n == "shellOff") { a.play("loop", CLOSE(0.75)); held = true; hasMag = false; if (sg.side > 0) sg.side--; gs.x.kick(-0.10); gs.r.kick(0.35); }
	else if (n == "shellTake") { a.play("cloth", CLOSE(0.55)); a.play("loop", CLOSE(0.35, 0.8)); held = true; hasMag = false; }
	else if (n == "shellSlip") { const V3 v = vel * 0.6 + V3(rand(-0.3, 0.3), 0.2, rand(-0.3, 0.3)); g.host.drop("shell", heldM, v); held = guided = false; mags = std::max(0, mags - 1); g.say(this, "near", {.sub = 0, .loud = 0.4}); shock(0.03); }
	else if (n == "shellMiss") { a.play("metal", CLOSE(0.08, 2.1)); a.play("shellPort", CLOSE(0.35, 1.15)); gs.y.kick(0.22); gs.r.kick(rand(-0.9, 0.9)); }
	else if (n == "shellGuide") { guided = true; if (act && act->stage != "port") { a.play("shellIn", CLOSE(0.80)); gs.y.kick(0.20); gs.p.kick(0.30); } }
	else if (n == "shellHome") { held = guided = false; ammo++; mags--; gs.x.kick(0.03); gs.z.kick(-0.16); gs.p.kick(0.45); a.knock("tick", 0.35, 1); }
	else if (n == "shellPort") { a.play("shellPort", CLOSE(0.80)); held = guided = false; sg.riding = true; mags--; gs.y.kick(-0.14); }
	else return false;
	return true;
}
/** What the rifle's own movements do. False when it was not one of them. */
bool Player::boltEvent(const std::string& n) {
	if (arm == SHOTGUN && pumpEvent(n)) return true;
	Audio& a = g.audio; const double k = act && act->stroke == rifle::PEEK ? 0.55 : 1; auto felt = [&](double p, double z, double r, double cam1) { gs.p.kick(p); gs.z.kick(z); gs.r.kick(r); sp.p.kick(cam1); sp.r.kick(-cam1 * 0.6); };
	if (n == "boltUp") { a.play("boltUp", CLOSE(0.75 * k)); rfl.cock = 1; felt(0.5, 0, -0.9, 0.12); }
	else if (n == "boltBack") {
		a.play("boltBack", CLOSE(0.85)); a.knock("bump", 0.35, 0.9); felt(0.9, 0.32, 0.4, 0.35); if (act && act->stroke == rifle::OPEN) opened = true;
		if (rfl.brass) { rfl.brass = false; const V3 out = gunQ * normV({-0.18, 0.62, 1}); g.fx.shell(gunM * rifle::PORT, out * rand(0.85, 1.25), vel, gunQ); for (int i = 0; i < 2; i++) { const V3 v = out * rand(0.25, 0.7); g.fx.puff(gunM * rifle::PORT, v, {.size = 0.02, .grow = rand(0.10, 0.22), .life = rand(0.5, 1.1), .a = rand(0.10, 0.18), .c = {0.72, 0.71, 0.70}, .drag = 4, .lift = 0.25, .glow = 0.004}); } }
	}
	else if (n == "boltFeed") { rfl.riding = magIn && ammo > 0; a.play("boltFeed", CLOSE(0.6)); }
	else if (n == "boltHome") { a.play("boltHome", CLOSE(0.85)); a.knock("bump", 0.4, 1.1); felt(-0.9, -0.30, 0, -0.25); opened = false; if (rfl.riding) { rfl.riding = false; ammo--; chambered = true; } }
	else if (n == "boltDown") { a.play("boltDown", CLOSE(0.8 * k)); a.knock("tick", 0.4, 1); felt(-0.4, 0, 0.9, -0.10); }
	else if (n == "boltPeek") { a.play("boltFeed", CLOSE(0.45)); g.caption("", ammo >= rifle::MAG ? "One in the chamber, magazine full" : ammo > 2 ? "One in the chamber, more than half left" : ammo > 0 ? "One in the chamber, almost empty" : "Last round", 1.4); }
	else if (n == "boltSlip") a.play("boltHome", CLOSE(0.4, 0.95));
	else if (n == "change") { const int to = act ? act->to : arm; rearm(to); begin(bringUp(to)); }
	else if (n == "strap" || n == "slung" || n == "unsling") { a.play("strap", CLOSE(n == "strap" ? 0.5 : 0.8, rand(0.93, 1.07))); a.knock("cloth", 0.7, rand(0.85, 1.05)); if (n != "strap") { sp.r.kick(rand(0.3, 0.7)); a.knock("creak", 0.5, 1); } }
	else if (n == "holster" || n == "drawn") { a.play("holster", CLOSE(0.7, n == "drawn" ? 1.12 : 0.95)); a.knock("cloth", 0.5, 1); sp.r.kick(rand(-0.5, -0.2)); }
	else if (n == "grip") { a.play("cloth", CLOSE(0.5)); a.play("gear", {.gain = 0.3, .wet = 0.08}); gs.y.kick(0.15); }
	else if (!arm) return false;
	else if (n == "unlatch") { a.play("click", CLOSE(0.7, 0.8)); gs.y.kick(-0.1); }
	else if (n == "release") { a.play("boxOut", CLOSE(0.75)); dropMag(false); magIn = false; ammo = 0; rfl.mag = false; gs.y.kick(0.18); }
	else if (n == "seat") { a.play("boxIn", CLOSE(0.75)); a.knock("bump", 0.4, 1.0); magIn = true; mags--; ammo = rifle::MAG; rfl.mag = true; held = false; gs.y.kick(0.5); gs.p.kick(0.6); sp.y.kick(0.12); }
	else if (n == "slap") { a.play("metal", CLOSE(0.12, 1.3)); a.knock("bump", 0.7, 1.1); gs.y.kick(0.55); gs.p.kick(0.5); sp.y.kick(0.10); }
	else return false;
	return true;
}
/** A boot comes down: s which side, F how hard. */
void Player::footfall(double s, double F, bool run, bool quiet) {
	Audio& a = g.audio; if (limp > 0.05 && s > 0) F *= 1 + limp * 0.7; const double hard = F * F; if (limp > 0.05) { sp.r.kick(s * 0.5 * limp); if (s > 0) kn.kick(0.42 * limp); } // the good leg takes the weight, and the other one gives
	sp.y.kick(-0.26 * hard - 0.05); sp.p.kick(-0.30 * hard + rand(-0.12, 0.12) * F); sp.r.kick(s * 0.26 * F + rand(-0.2, 0.2) * F); sp.x.kick(s * 0.09 * F); sp.yw.kick(s * 0.14 * F); gs.y.kick(-0.24 * hard); gs.r.kick(s * 0.35 * F); gs.x.kick(s * 0.09 * F);
	a.play("step", {.gain = 0.42 * std::pow(F, 0.8), .wet = 0.35, .rate = lerp(1, 0.9, sprint) * rand(0.96, 1.04)}); a.jolt(0.2 * hard, run ? 0.4 : 0.12); if (speed > 1.6) { a.knock("cloth", 0.45 * F, 1.2); if (chance(0.55)) { double r = rand(0.9, 1.15), d = rand(0.01, 0.06); a.play("gear", {.gain = 0.38 * F, .wet = 0.08, .delay = d, .rate = r}); } } if (chance(0.09)) a.play("glass", {.gain = 0.35 * F});
	if (world.wetAt(pos) > 0.3) { double x = rand(-0.12, 0.12), z = rand(-0.12, 0.12); g.fx.ripple(pos.x + x, pos.z + z, clamp(0.55 * F, 0.25, 1.1)); a.play("splash", {.gain = 0.34 * F, .wet = 0.4, .rate = rand(0.85, 1.15)}); } g.noise(pos, run ? 10 : crouch > 0.5 ? 1.6 : quiet ? 2.4 : 4.2, "step", this); if (run) { slip.r += rand(-0.010, 0.010) - s * 0.001; slip.p -= rand(0, 0.006); slip.y += rand(-0.006, 0.006); g.fx.scuff(pos); }
	slip.r = clamp(slip.r, -0.16, 0.16); slip.p = clamp(slip.p, -0.11, 0.05); clipP.kick(-0.30 * F * pose0.loose); clipR.kick(s * 0.26 * F * pose0.loose);
}

// -------------------------------------------------------------- per frame
void Player::update(double dt, const Input& in0) {
	Input in = in0;
	inHands = arm; foreBack = arm == SHOTGUN ? sg.back : 0; Audio& a = g.audio; cool = std::max(0.0, cool - dt); sinceShot += dt; sinceDanger += dt; if (sinceShot > 1.4) string = std::max(0.0, string - dt * 3);
	if (dead) return deathCam(dt); if (health < 99 && g.fx.on && (dripT -= dt) < 0) { dripT = rand(0.7, 2.6); double x = rand(-0.1, 0.1), z = rand(-0.1, 0.1); g.fx.fling({pos.x + x, 0.95, pos.z + z}, vel * 0.7, rand(0.0016, 0.003)); }
	if (beside1) { // the view goes down to them, and the feet find the right distance by themselves
		if (!doing("beside") || !beside1->rag) { beside1 = nullptr; wantCrouch = wasLow; } else { const V3 c = beside1->rag->p[CH]; const double k = actT < act->dur - 0.45 ? 1 - std::exp(-dt * (7 + 13 * stoop)) : 0, dx = c.x - eye.x, dz = c.z - eye.z, d = hypot2(c.x - pos.x, c.z - pos.z); if (d > 0.2) aimYaw += angDiff(std::atan2(-dx, -dz), aimYaw) * k; aimPitch += (std::atan2(c.y + 0.03 - eye.y, std::max(0.3, hypot2(dx, dz))) - aimPitch) * k; const V3 hd = beside1->rag->p[HD]; V3 ax = V3(hd.x - c.x, 0, hd.z - c.z).norm(), out(ax.z, 0, -ax.x); if (out.x * (pos.x - c.x) + out.z * (pos.z - c.z) < 0) out = out * -1;
			const double off1 = act->on ? 0.50 : 1.15, along = (pos.x - c.x) * ax.x + (pos.z - c.z) * ax.z; V3 to = c + out * off1 - ax * 0.06; if (along < 0.1 || !act->on) { V3 str = V3(pos.x - c.x, 0, pos.z - c.z).norm(); to = c + str * off1; } if (!world.walkable(to.x, to.z)) to = c + V3(pos.x - c.x, 0, pos.z - c.z).norm() * off1; // beside them, never over the face
			const double mx = to.x - pos.x, mz = to.z - pos.z; in.moveY = clamp((-std::sin(yaw) * mx - std::cos(yaw) * mz) * 3.2, -0.8, 1); in.moveX = clamp((std::cos(yaw) * mx - std::sin(yaw) * mz) * 3.2, -1, 1); in.sprint = false; if (actT > act->dur - 0.45) { in.moveY = 0; aimPitch += (wasPitch - aimPitch) * (1 - std::exp(-dt * 7)); } }
	}
	stoop = beside1 && act->on && actT < act->dur - 0.45 ? damp(stoop, 1, 7, dt) : damp(stoop, 0, 6, dt); if (stoop < 1e-6) stoop = 0;
	// --- look: gun first, camera second
	const double adsK = lerp(1, 0.62, ads); aimYaw -= in.lookX * adsK; aimPitch = clamp(aimPitch - in.lookY * adsK, -1.25, 1.2); if (climb > 0) { double r = std::min(climb, climb * dt * 5 + dt * 0.012); climb -= r; aimPitch -= r * 0.72; }
	const double* W4 = pose0.roam; const double dzY = lerp(W4[0], W4[1], ads), dzP = lerp(W4[2], W4[3], ads), eY = angDiff(aimYaw, yaw), eP = aimPitch - pitch, wantY = eY - clamp(eY, -dzY, dzY) + eY * 0.05, wantP = eP - clamp(eP, -dzP, dzP) + eP * 0.10;
	// A heavy critically-damped chase; the residue is what makes the gun lead the frame.
	camVY = damp(camVY, wantY * 13.5, 24, dt); camVP = damp(camVP, wantP * 12.5, 24, dt); yaw += camVY * dt; pitch = clamp(pitch + camVP * dt, -1.15, 1.1);
	{ double over = angDiff(aimYaw, yaw); if (std::abs(over) > 0.46) yaw += over - sign(over) * 0.46; double overP = aimPitch - pitch; if (std::abs(overP) > 0.32) pitch += overP - sign(overP) * 0.32; }
	if (beside1 && stoop > 0) { const double k = 1 - std::exp(-dt * 16 * stoop); yaw += angDiff(aimYaw - 0.20 * stoop, yaw) * k; pitch += (aimPitch + 0.22 * stoop - pitch) * k; } // over somebody the chest turns all the way to them and a little past, or your own arm crosses the lens
	lookYaw = yaw;

	// --- stance and movement
	const double mv = std::min(1.0, hypot2(in.moveX, in.moveY)); const bool canRun = in.sprint && limp < 0.75 && buckle <= 0 && in.moveY > 0.4 && !wantCrouch && !doing("cuff"); const V3 fwd{-std::sin(yaw), 0, -std::cos(yaw)}, right{-fwd.z, 0, fwd.x};
	if (in.sprint && wantCrouch && in.moveY > 0.4) wantCrouch = false;
	if (canRun && act && act->reload && actT < act->dur * 0.8 && sprintT > 0.25) abort(); sprintT = canRun ? sprintT + dt : 0;
	sprint = damp(sprint, canRun && speed > 1.4 ? 1 : 0, 7, dt); if (g.fluid) { const double to = perch(in, wantCrouch ? 1 : 0, dt); for (double left = dt; left > 1e-9; left -= 1.0 / 120) { const double h = std::min(left, 1.0 / 120); sinkV += ((to - crouch) * 132 - sinkV * 19.4) * h; crouch += sinkV * h; } crouch = clamp(crouch, -0.02, 1.03); } else crouch = damp(crouch, wantCrouch ? 1 : 0, 6.5, dt); /* a body has weight: it takes a moment to get going and settles a little too far */
	const double ads0 = ads; ads = damp(ads, in.aim && !(act && act->reload) && sprint < 0.4 && ready < 0.6 ? act ? act->aim : 1 : 0, arm ? 6.8 : 9.5, dt); busyArms = damp(busyArms, clamp(std::abs(ads - ads0) / dt * 0.3 + (act ? 0.3 : 0), 0, 1), 12, dt);
	const double md = mv != 0 ? mv : 1, vmax = (canRun ? 4.35 : lerp(in.walk ? 1.25 : 2.15, 1.25, ads)) * lerp(1, 0.55, crouch) * (1 - 0.14 * (in.moveX / md) * (in.moveX / md) - (in.moveY < 0 ? 0.26 * (in.moveY / md) * (in.moveY / md) : 0)) * (health < 45 ? 0.82 : 1) * lerp(1, 0.72, limp) * lerp(1, 0.55, buckle);
	V3 go = fwd * in.moveY + right * in.moveX; if (go.len2() > 1) go.norm(); go.mul(vmax);
	const double px = vel.x, pz = vel.z, weight = g.fluid ? lerp(0.80, 0.68, arm ? 1 : 0) * (vel.x * go.x + vel.z * go.z < -0.05 ? 0.8 : 1) : 1, rate = (mv > 0.05 ? (canRun ? 4.2 : 6.5) : 7.5) * weight; vel.x = damp(vel.x, go.x, rate, dt); vel.z = damp(vel.z, go.z, rate, dt);
	const double ax = (vel.x - px) / std::max(dt, 1e-3), az = (vel.z - pz) / std::max(dt, 1e-3), aF = ax * fwd.x + az * fwd.z, aR = ax * right.x + az * right.z;
	const V3 old = pos; const int n = std::max(1, (int)std::ceil(vel.len() * dt / 0.09)); for (int i = 0; i < n; i++) { pos.x += vel.x * dt / n; pos.z += vel.z * dt / n; world.resolve(pos, 0.27, 0.32, lerp(1.7, 1.05, crouch)); }
	{ double h1 = g.host.walk(pos, vel, dt), h2 = g.doors ? g.doors->walk(*this, dt, 0.25) : 0, stop = std::max(h1, h2); if (stop > 0) vel.mul(std::exp(-dt * stop * 9)); }
	for (Person* h : g.crowd) if (!h->down) { double dx = pos.x - h->pos.x, dz = pos.z - h->pos.z, d = hypot2(dx, dz); if (d < 0.55 && d > 1e-4) { pos.x += dx / d * (0.55 - d); pos.z += dz / d * (0.55 - d); } }
	const double real = hypot2(pos.x - old.x, pos.z - old.z) / std::max(dt, 1e-3); if (real < vel.len() * 0.5) vel.mul(std::exp(-dt * 10));
	speed = damp(speed, real, 14, dt); g.distance += real * dt;
	// Which way the feet are going, seen from the chest: to the side, backwards, and anything between. Past about a hundred
	// degrees people walk backwards rather than twist, so the hips never have to turn further than the spine allows.
	const double vR = vel.x * right.x + vel.z * right.z, vF = vel.x * fwd.x + vel.z * fwd.z, vL = hypot2(vR, vF), W = clamp(vL / 0.6, 0, 1); if (vL > 0.2) back = vF < -vL * (back ? 0.14 : 0.3);
	const double side = side8 = damp(side8, vL > 0.1 ? vR / vL * W : 0, 9, dt), rear = rear8 = damp(rear8, vL > 0.1 ? std::max(0.0, -vF / vL) * W : 0, 9, dt), across = std::abs(side);
	hips = damp(hips, -std::atan2(back ? -vR : vR, std::max(0.05, std::abs(vF))) * W * (1 - sprint), 7, dt); // turned towards where we go, left is positive

	// --- lean: only as far as the wall allows
	{ double lt = in.lean; if (lt != 0) { V3 t = pos.with(right, lt * 0.42), b = t; world.resolve(b, 0.17, 1.0, 1.6); if (b.dist(t) > 0.12) lt *= 0.35; } lean = damp(lean, lt, 7, dt); }

	// --- footfalls
	// One per step, whole numbers are heel strikes, even ones the left foot. Going sideways the leading foot reaches out and the other one closes up quickly behind it.
	auto odd = [](double x) { return std::fmod(x, 2) != 0; }; stepLen = (0.40 + 0.22 * std::max(0.6, speed)) * lerp(1, 0.70, crouch) * (1 - 0.24 * across - 0.18 * rear) * (1 - 0.12 * across * crouch); const double before = stride, leads = (odd(std::floor(stride)) ? -1 : 1) * side; if (speed > 0.25) stride += speed * dt / stepLen / (1 + leads * 0.30);
	if (mv > 0.05 && speed > 0.3) { if (!going) { going = true; stride = std::floor(stride) + 0.55; } } else if (going && mv <= 0.05 && speed < 0.5) { going = false; settle = 0.11; } // the foot that was in the air still has to come down
	if (std::floor(stride) != std::floor(before) && going) { double s = odd(std::floor(stride)) ? 1 : -1, lead = s * side; footfall(s, clamp(speed / 2.2, 0.3, 2) * lerp(1, 0.55, crouch) * (1 + lead * 0.22) * (1 - rear * 0.18), canRun, in.walk || rear > 0.6); if (lead < -0.4 && speed > 0.7) a.play("step", {.gain = 0.10 * -lead, .wet = 0.2, .rate = rand(1.5, 1.8)}); if (crouch > 0.5) { sp.r.kick(s * 0.16); sp.y.kick(-0.05); if (chance(0.5)) a.knock("cloth", 0.30, rand(0.85, 1.05)); } } // the closing foot brushes the floor
	if (settle > 0 && (settle -= dt) <= 0) { stride = std::ceil(stride); footfall(odd(stride) ? 1 : -1, 0.36, false, true); }
	// Turning on the spot takes steps too.
	stepT = std::max(0.0, stepT - dt); if (speed > 0.35) turned = 0; else { turned = clamp(turned + angDiff(yaw, lastYaw), -1.3, 1.3); if (std::abs(turned) > 0.6 && stepT <= 0) { int s = turned > 0 ? -1 : 1; turned -= -s * 0.6; stepT = 0.25; sideStep = -(sideStep ? sideStep : s); footfall(sideStep, 0.34, false, true); sp.x.kick(sideStep * 0.10); sp.r.kick(sideStep * 0.22); } } lastYaw = yaw;
	const double ph = stride * PI;

	// --- body state
	exert = clamp(exert + (sprint > 0.5 ? dt * 0.13 : -dt * 0.055), 0, 1);
	{ double calm = sinceDanger > 5 ? 0.045 : 0.008; stress = clamp(stress - calm * lerp(1, 1.7, crouch) * dt, 0.06 + (100 - health) * 0.003, 1); } numb = std::max(0.0, numb - dt * 0.16); limp = std::max(health < 45 ? 0.4 : 0.0, limp - dt * 0.03); wind = std::max(0.0, wind - dt * 0.22); buckle = std::max(0.0, buckle - dt * 1.7); pinned = std::max(0.0, pinned - dt * 0.30);
	const double load = clamp(std::max({exert, stress * 0.75, wind * 0.95, pinned * 0.6}), 0, 1), bRate = lerp(0.24, 0.82, load), bPrev = breath; if (gasp > 0) { if ((gasp -= dt) <= 0) a.play("exhale", {.gain = 0.6, .wet = 0.02, .rate = 1.15}); } else breath += bRate * dt * (1 - hush); const double breathe = std::sin(fract(breath) * PI * 2) * lerp(0.35, 1.25, load) * (1 - hush * 0.7);
	if (g.fluid) { const bool want = !spent && still > 0.45 && ads > 0.8 && !act; hush = damp(hush, want ? 1 : 0, want ? 2.2 : 7, dt); air = clamp(air + (hush > 0.4 ? -dt / lerp(6.5, 2.6, load) : dt / 2.2), 0, 1); if (!spent && air <= 0) { spent = true; if (!g.talking(this)) a.play("exhale", {.gain = 0.34, .wet = 0.02, .rate = 1.05}); } else if (spent && air > 0.7) spent = false; }
	{ double k = std::floor((breath + 0.25) * 2); if (k != std::floor((bPrev + 0.25) * 2) && load > 0.14 && !g.talking(this)) { bool out = odd(k); a.play(load > 0.5 ? (out ? "pantOut" : "pantIn") : out ? "exhale" : "inhale", {.gain = clamp((load - 0.08) * 1.15, 0.05, 0.85) * (out ? 1 : 0.8), .wet = 0.02, .rate = load > 0.5 ? lerp(0.8, 1.12, (load - 0.5) * 2) : lerp(0.92, 1.25, load * 2)}); } }

	// --- balance: x to the right, z backwards, metres the chest has drifted off the feet
	bal.t += dt; { double late = clamp((bal.t - 0.13) / 0.2, 0, 1); auto drift = [&](double& x, double& v) { v += (x * lerp(8, -26, late) - v * lerp(0.6, 5.2, late)) * dt; x = clamp(x + v * dt, -0.34, 0.34); }; drift(bal.x, bal.vx); drift(bal.z, bal.vz);
		if (bal.n > 0 && bal.t > 0.16 + bal.last && hypot2(bal.x, bal.z) > 0.05) { bal.n--; bal.last = bal.t + rand(0.02, 0.10); vel.addK(right, bal.x * 5.5).addK(fwd, -bal.z * 5.5); sp.y.kick(-0.55); sp.p.kick(rand(-0.7, 0.2)); sp.r.kick(rand(-0.9, 0.9)); gs.y.kick(-0.5); a.play("step", {.gain = 0.9, .wet = 0.3, .rate = rand(0.8, 1)}); a.jolt(0.9, 0.6); a.play("gear", {.gain = 0.6, .wet = 0.1}); } if (bal.t > 1.6) bal.last = 0; }
	actions(dt, in, load); { bool calm = sinceDanger > 6 && sinceShot > 4 && !in.aim && !in.fire && !pull && !(act && act->reload) && fright < 0.05; rest = damp(rest, calm ? 1 : 0, calm ? 1.5 : 15, dt); }
	// --- camera frame, before and after mount shake
	const double T = g.time; for (Spring* s : {&sp.x, &sp.y, &sp.z, &sp.p, &sp.yw, &sp.r, &shk.p, &shk.r, &shk.z}) s->step(dt); recoil(dt); if (!blows.empty()) thump(dt); sway = lerp(1, 0.55, ads);
	const double height = lerp(1.47, 0.90, crouch) - std::abs(lean) * 0.06 - sprint * 0.04; std::fill(ch, ch + 6, 0.f); std::fill(cg, cg + 6, 0.f);
	{ // the chest of a real walker, measured; the gun is held by arms and follows a moment later
		const double v = speed, A = clamp((v - 0.15) / 0.7, 0, 1) * lerp(1, 0.6, ads) * lerp(1, 0.75, crouch), t = stride / 2 * (back ? -1 : 1), f = clamp((v - 1) / 0.5, 0, 1), r = clamp((v - 2.1) / 1.5, 0, 1), c8 = 1 - across * 0.9, fm = g.fluid && g.people.film.on ? 1 - r : 0, lo = crouch * A * (1 - fm); std::fill(hd, hd + 6, 0.f);
		if (A > 0) { const double ks[3] = {(1 - f) * (1 - fm), fm > 0 ? 0 : f * (1 - r), r}, A8 = A * (1 - fm); for (int i = 0; i < 3; i++) if (ks[i] > 0) { chest(i, t, ks[i] * A, ch); chest(i, t - 0.055, ks[i] * A, cg); }
			// The film is of somebody walking ahead. Turn it to the way we go: the surge runs along the path, the rocking across it. Low down it
			// rolls from one bent knee to the other and hardly bobs.
			auto bend = [&](float* o, double l) { double x = o[0], z = o[2], q8 = side * (back ? -1 : 1), s8 = std::sin((stride - l) * PI); o[0] = (float)(x * c8 + z * side + s8 * side * 0.013 * A8); o[2] = (float)(z * c8 - x * q8); o[3] = (float)(o[3] * (1 - across * 0.55)); o[4] = (float)(o[4] * (1 - across * 0.35 - lo * 0.2)); o[5] = (float)(o[5] * (1 - across * 0.4) + s8 * (side * 0.010 * A8 + lo * 0.016)); o[1] = (float)(o[1] * (1 - lo * 0.45) - lo * 0.006 * (1 - std::cos((stride - l) * PI * 2))); o[0] = (float)(o[0] + lo * s8 * 0.012); }; bend(ch, 0); bend(cg, 0.17);
			if (fm > 0) { if (vL > 0.2) feet += angDiff(std::atan2(-vR, vF), feet) * (1 - std::exp(-dt * 9)); const double k = A * fm * lerp(0.50, 1, clamp(v / 2.6, 0, 1)); float o[12] = {}, l[12] = {}; const Film& F = g.people.film; F.add(arm ? 1 : 0, feet, crouch, stride / 2, k, o); F.add(arm ? 1 : 0, feet, crouch, stride / 2 - 0.055, k, l); for (int i = 0; i < 6; i++) { const double e = i < 3 ? 0.9 : i == 3 ? 0.75 : i == 4 ? 0.45 : 0.62; ch[i] += (float)(o[i] * e); cg[i] += (float)(l[i] * e); hd[i] = l[6 + i]; } } // filmed, for this direction and this gun
		}
	}
	// Going: the body leans in before the feet do. Stopping: it carries on for a moment and rocks back.
	nod = ln.step(dt, clamp(aF > 0 ? -aF * 0.0042 : aF * 0.0022, -0.06, 0)); fright = std::max(0.0, fright - dt * (0.5 + fright * 2.2)); used = std::max(0.0, used - dt * 0.09); const double hx = hu.step(dt, std::max(fright, pinned * 0.34)), kx = std::max(0.0, kn.step(dt, buckle * 0.9)); sinceFix += dt;
	eye = pos; eye.y = height - stoop * 0.24 + ch[1] + breathe * 0.0035 - hx * 0.060 - kx * 0.20 - std::abs(nod) * 0.08; eye.addK(right, lean * 0.36 + ch[0]).addK(fwd, 0.06 + stoop * 0.10 + sprint * 0.05 - bal.z * 0.75 + ch[2] - nod * 0.45).addK(right, bal.x * 0.75); eye.y -= hypot2(bal.x, bal.z) * 0.30;
	camQ = Q4::yxz(pitch, yaw, -lean * 0.16); camM = M4::comp(eye, camQ); lensP = eye + camQ * pose0.lens; lensM = M4::comp(lensP, camQ); tilt = damp(tilt, clamp(-vR * 0.011 - aR * 0.0022, -0.05, 0.05), 6, dt);
	if (lensFix) { slip.r = damp(slip.r, 0, 5, dt); slip.p = damp(slip.p, 0, 5, dt); slip.y = damp(slip.y, 0, 5, dt); } lensBusy = std::max(0.0, lensBusy - dt * 2);
	if (act && !act->body.empty()) track(act->body, actT, bod); else for (float& b : bod) b = (float)damp(b, 0, 7, dt); if (act && !act->cam.empty()) track(act->cam, actT, camOff); else for (float& c : camOff) c = (float)damp(c, 0, 9, dt); if (wiping > 0) { wiping -= dt; g.pipe.smudge = damp(g.pipe.smudge, 0.04, 9, dt); }
	const double hurt = (100 - health) / 100, tr = stress * 0.0026 + pinned * 0.0022 + 0.0006, wob = lensBusy * 0.02;
	if (pose0.loose > 0) { clipP.step(dt); clipR.step(dt); }
	g.cam.q = Q4::yxz(pitch + hang.x + clipP.x + sp.p.x * 0.9 + shk.p.x + nod + breathe * 0.0036 + slip.p + noise1(T * 0.5, 1) * 0.006 + noise1(T * 9, 2) * tr + noise1(T * 14, 8) * wob - sprint * 0.05 + bod[0] + camOff[0] + bal.z * 0.62 + ch[4] * 1.15 - hx * 0.055 - kx * 0.16 - hurt * 0.035 + breathe * hurt * 0.010 - rear * 0.022 - crouch * W * 0.018,
		yaw + hang.y + ch[3] * 0.55 + hips * lerp(0.085, 0.05, ads) + bod[1] + camOff[1] - bal.x * 0.35 + sp.yw.x * 0.9 + slip.y + noise1(T * 0.42, 3) * 0.007 + noise1(T * 8, 4) * tr,
		-lean * 0.21 + hang.z + clipR.x + sp.r.x * 0.9 + shk.r.x + tilt + slip.r + noise1(T * 0.37, 5) * 0.010 + ch[5] * 0.85 + noise1(T * 12, 9) * wob + bod[2] + camOff[2] - bal.x * 0.85);
	g.cam.p = lensP + camQ * V3(sp.x.x * 0.8 + camOff[3], sp.y.x * 0.8 + camOff[4], sp.z.x * 0.5 + shk.z.x + camOff[5]); g.cam.up();
	poseGun(dt, T, load, breathe, ph); if (shell) shell->live(*this, dt);
}
void Player::actions(double dt, const Input& in, double) {
	if (in.fire) { if (!fireHeld) fire(); fireHeld = true; } else fireHeld = false;
	if (pull && rest <= 0.15) { pull = false; fire(); }
	if (dry > 0 && (dry -= dt) <= 0) reload();
	if (both && (in.arm >= 0 || in.other)) { const int now = wish >= 0 ? wish : arm; change(!in.other ? in.arm : in.turn ? (now + in.turn + ARMS) % ARMS : last >= 0 && last != now ? last : now ? 0 : 1); } /* there and back again, or one further round */
	if (arm == SHOTGUN && act && act->reload && chambered && !opened && in.aim && !wasAim && !held) abort(); wasAim = in.aim; // five are enough when somebody comes round the corner
	if (in.reload) reload(); if (in.check_) check_(); if (in.torch) setTorch(!torch.on); if (in.crouch) { wantCrouch = !wantCrouch; g.audio.play("cloth", {.gain = 0.5, .wet = 0.1}); }
	if (act) {
		actT += dt; auto now = act; while (actE < now->events.size() && now->events[actE].t <= actT) event(now->events[actE++].name);
		if (act && actT >= act->dur) { act = nullptr; idleT = 0; }
	} else if (wish >= 0 && wish != arm) begin(putAway(arm, wish));
	else if (arm && !opened && !chambered && ((arm == SHOTGUN ? sg.hull : rfl.brass) || (magIn && ammo > 0)) && sprint < 0.5) { if ((boltT -= dt) <= 0) bolt(magIn && ammo > 0 ? rifle::FULL : rifle::OPEN); } // nobody has to be told to work it
	else if (arm && opened && (arm == SHOTGUN ? sg.riding : magIn && ammo > 0)) bolt(rifle::SHUT);
	else if (bLoad) { bLoad = false; reload(); }
	else if (!in.fire) { // things a body does by itself
		idleT += dt; bool prep = g.inMatch() && g.prep();
		if (string >= 5 && sinceShot > regripWait) { string = 0; regripWait = rand(0.3, 0.8); begin(regrip()); }
		else if (prep && !habitDone) { if ((habitT -= dt) < 0) { habitDone = true; habit(true); } }
		else if ((habitT -= dt) < 0) { if (sinceDanger > 5 && idleT > 1.5 && ads < 0.1 && sprint < 0.1 && speed < 1.9 && ready < 0.3 && !g.busy()) habit(); else habitT = 1.2; }
		else if (std::abs(slip.r) + std::abs(slip.p) > 0.075 && sinceFix > 14 && sprint < 0.1 && speed < 1.9 && sinceDanger > 3.5 && idleT > 1.2 && ads < 0.2) begin(adjustCamera(slip.p, slip.r));
		else if (contact && sinceDanger > 4 && !calledIn) { calledIn = true; begin(radioCall(1.9)); g.later(0.45, [this] { double t = g.say(this, "fired", {.rank = 2}); g.later(t + 0.9, [this] { g.say(nullptr, "fired"); }); }); }
	}
}
/** Small things people do with their hands when nothing is happening. Pulling the trigger ends any of them at once. */
void Player::habit(bool first) {
	habitT = rand(8, 17); bool close = false; for (Person* m : g.mates(*this)) if (m->pos.dist(pos) < 9 && world.clear(eye, m->eye)) { close = true; break; }
	std::vector<std::pair<std::string, double>> L{{"adjustCamera", first ? (g.round() > 1 ? 0.4 : 9) : sinceFix > 45 ? 0.5 + (std::abs(slip.r) + std::abs(slip.p)) * 20 + g.pipe.smudge * 5 + g.fx.dirty * 3 : 0}, {"chamberCheck", chambered && magIn && !(arm ? opened : gun.locked) ? 1.5 : 0}, {"patPouch", 1.4}, {"flexHand", 1.2}, {"hitchVest", 1.6}, {"signal", close ? 1.7 : 0}}; L.erase(std::remove_if(L.begin(), L.end(), [&](auto& x) { return x.first == lastHabit; }), L.end());
	double sum = 0; for (auto& x : L) sum += x.second; double r = rnd() * sum; std::string n = L[0].first; for (auto& x : L) if ((r -= x.second) < 0) { n = x.first; break; } lastHabit = n; begin(n == "adjustCamera" ? adjustCamera(slip.p, slip.r) : n == "chamberCheck" ? arm == SHOTGUN ? workPump(rifle::PEEK, rand(1.4, 1.8), 0) : arm ? workBolt(rifle::PEEK, 1.9, 0) : chamberCheck() : n == "patPouch" ? patPouch() : n == "flexHand" ? flexHand() : n == "hitchVest" ? hitchVest() : signalHand()); if (chance(0.3)) g.later(rand(0.2, 1.2), [this] { if (!dead) g.audio.play("sniff", {.gain = 0.45, .wet = 0.05, .rate = rand(0.9, 1.1)}); });
}
/** A short answer on the radio when a team-mate has said something and there is time for it. */
void Player::copy() { if (act || dead || sinceDanger < 2 || ads > 0.1 || sprint > 0.1) return; begin(radioCall(0.7)); g.later(0.45, [this] { if (!dead) g.say(this, "copy"); }); }

/** How far the stock can come back: the shoulder gives easily at first and then not at all. In the aim there are five centimetres between the eyepiece and the lens, and it must never use them up. */
static double shove(double z, double a) { const double most = lerp(0.105, 0.036, a), free = most * 0.55; return z <= free ? z : free + (most - free) * (1 - std::exp(-(z - free) / (most - free))); }
void Player::poseGun(double dt, double T, double load, double breathe, double ph) {
	const double a = ads, s = sprint; Pose0 held0 = pose0; const Carry& carry = bearing(); const Make& kit = make(arm); if (arm) { held0.hip = carry.hip; held0.ads = carry.ads; held0.chest = carry.chest; held0.elbow = carry.elbow; } const Pose0& P0 = held0; const double near0[3] = {arm ? carry.feel[0] : 0.72, arm ? carry.feel[1] : 0.55, arm ? carry.feel[2] : 0.38};
	// Wall proximity pulls the gun into a compressed ready.
	aimDir = {-std::sin(aimYaw) * std::cos(aimPitch), std::sin(aimPitch), -std::cos(aimYaw) * std::cos(aimPitch)}; double block = 0; for (double d : near0) if (!world.clear(eye, eye.with(aimDir, d), 0.03)) block += 1.0 / 3; ready = damp(ready, block, 10, dt);
	// Inertia: the gun trails a turn, then catches up.
	if (!hadAim) { hadAim = true; lastAY = aimYaw; lastAP = aimPitch; } const double rY = angDiff(aimYaw, lastAY) / std::max(dt, 1e-3), rP = (aimPitch - lastAP) / std::max(dt, 1e-3); lastAY = aimYaw; lastAP = aimPitch;
	const double k = lerp(1, 0.45, a); gs.yw.step(dt, clamp(-rY * 0.013, -0.11, 0.11) * k); gs.p.step(dt, clamp(-rP * 0.012, -0.08, 0.08) * k); gs.r.step(dt, clamp(rY * 0.016, -0.13, 0.13) * k - lean * 0.05); gs.x.step(dt, clamp(rY * 0.0035, -0.02, 0.02) * k); gs.y.step(dt, clamp(-rP * 0.003, -0.015, 0.015) * k); gs.z.step(dt);
	if (act) track(act->gun, actT, trk); else for (float& t : trk) t = (float)damp(t, 0, 12, dt); const float* R = trk; one = damp(one, act && act->name != "regrip" && !act->stay ? 1 : 0, 10, dt);
	still = damp(still, a > 0.8 && speed < 0.3 && sinceShot > 0.6 ? 1 : 0, a > 0.8 ? 0.9 : 6, dt); if (g.fluid) { /* anything solid under the fore-end or beside it takes the weight of the gun */ if ((propT -= dt) <= 0) { propT = 0.09; propW = 0; if (a > 0.6 && speed < 0.35 && !act) { const V3 f = gunM * kit.fore, rt(std::cos(yaw), 0, -std::sin(yaw)); if (world.clear(eye, f)) { if (!world.clear(f, f + V3(0, arm ? -0.22 : -0.19, 0))) propW = 1; else if (!world.clear(f, f.with(rt, 0.17)) || !world.clear(f, f.with(rt, -0.17))) propW = 0.7; } } } const bool was = prop > 0.4; prop = damp(prop, propW, propW > prop ? 5 : 10, dt); if (!was && prop > 0.4) { g.audio.knock("cloth", 0.5, 0.85); g.audio.knock("bump", 0.16, 1.3); gs.y.kick(-0.22); gs.r.kick(0.25); } } else prop = 0;
	const double steady = (arm ? lerp(0.62, 0.40, a) * lerp(1, 0.55, still) : 1) * (1 - prop * 0.55) * (1 - hush * 0.25); // three points of contact instead of two, and it settles when you give it time
	const double w = clamp(speed / 2.1, 0, 1.7), sw = lerp(1.25, 0.72, a) * lerp(0.7, 1.7, load) * lerp(1, 0.75, crouch) * (1 + one * 0.9 + numb * 1.3 + wind * 0.6) * steady, trem = (0.0007 + 0.0026 * stress + 0.0030 * pinned + 0.0040 * numb) * lerp(1, 0.8, a) * (1 + one) * steady;
	// Heartbeat shows in the sights as a small double tick.
	pulse = std::fmod(pulse + dt * lerp(1.15, 2.5, load), 1); auto bump = [](double x) { return std::exp(-(x * x)); }; const double beat = (bump((pulse - 0.10) / 0.045) + 0.55 * bump((pulse - 0.32) / 0.055)) * lerp(0.0007, 0.0034, load) * (1 + hush * 0.4) * (1 - prop * 0.35);
	double x = lerp(P0.hip.x, P0.ads.x, a), y = lerp(P0.hip.y, P0.ads.y, a), z = lerp(P0.hip.z, P0.ads.z, a), pi = 0, yw = lerp(0.02, 0, a), ro = lerp(0.05, 0, a);
	// sprint: gun comes in and down across the chest
	if (arm) { double* o[6] = {&x, &y, &z, &pi, &yw, &ro}; const double r = smooth(clamp((rest - 0.15) / 0.85, 0, 1)) * (1 - s); for (int i = 0; i < 6; i++) *o[i] = lerp(*o[i], carry.run[i] - (i == 1 ? P0.lens.y * 0.6 : 0), s) + carry.low[i] * r; } else {
	x = lerp(x, -0.02, s); y = lerp(y, -0.215 - P0.lens.y * 0.6, s); z = lerp(z, -0.30, s); pi = lerp(pi, -0.62, s); yw = lerp(yw, 0.62, s); ro = lerp(ro, 0.22, s); }
	{ double r = arm ? 0 : smooth(clamp((rest - 0.15) / 0.85, 0, 1)); x += 0.002 * r; y -= 0.022 * r; z += 0.018 * r; pi -= 0.13 * r; yw += 0.08 * r; ro += 0.06 * r; double h = hu.x; y -= 0.020 * h; z += 0.038 * h; pi -= 0.05 * h; double nb = smooth(clamp(numb * 1.25 - 0.25, 0, 1)); y -= 0.045 * nb; pi -= 0.16 * nb; ro += 0.16 * nb; } // tired arms let it hang; a fright pulls it in
	if (arm) { double* o[6] = {&x, &y, &z, &pi, &yw, &ro}; const double c = smooth(ready); for (int i = 0; i < 6; i++) *o[i] = lerp(*o[i], carry.wall[i] - (i == 1 ? P0.lens.y * 0.6 : 0), c); } else { double c = smooth(ready); x = lerp(x, 0.03, c); y = lerp(y, -0.20 - P0.lens.y * 0.6, c); z = lerp(z, -0.235, c); pi = lerp(pi, 0.86, c); yw = lerp(yw, 0.12, c); ro = lerp(ro, 0.1, c); }
	x += gs.x.x + R[0] + (cg[0] * 0.75 - ch[0] + noise1(T * 0.7, 11) * 0.0035 * sw) * lerp(1, 0.55, a) + std::sin(ph) * 0.02 * s; y += gs.y.x * 0.6 + rc.y.x + R[1] + (cg[1] * 0.75 - ch[1] + breathe * 0.0022) * lerp(1, 0.55, a) + std::abs(std::sin(ph)) * 0.03 * s; z += gs.z.x + (arm ? shove(rc.z.x, a) : rc.z.x) + R[2] - nod * 0.3;
	{ double l = lerp(1, 0.6, a), S8 = side8, R8 = rear8; x -= S8 * 0.011 * l; ro += -S8 * 0.045 * l; yw += S8 * 0.014 * l + std::sin(ph) * 0.007 * S8 * sw; z += R8 * 0.010 * l; pi += R8 * 0.012 * l + std::cos(ph * 2) * 0.004 * R8 * sw; y -= crouch * w * 0.006; } // carried along: it trails a step to the side and is pulled in going back
	const double slow = T * 0.62, fig = 0.0102 * sw; // a lazy, never-repeating figure of eight
	x -= bal.x * 0.35; z -= bal.z * 0.20; ro += bal.x * 1.1; pi += bal.z * 0.5; yw += bal.x * 0.5; // the arms lag behind a body that is going over
	pi += gs.p.x + rc.p.x + R[3] + (std::sin(slow * 2.1 + noise1(T * 0.21, 17) * 2) * 0.6 + noise1(T * 0.83, 12)) * fig + breathe * 0.0036 * sw + beat + noise1(T * 10.5, 13) * trem + noise1(T * 17, 18) * trem * 0.5 + std::cos(ph * 2) * 0.007 * w * sw;
	yw += gs.yw.x + rc.yw.x + R[4] + (std::sin(slow * 1.05 + noise1(T * 0.17, 19) * 2) * 0.8 + noise1(T * 0.71, 14)) * fig + noise1(T * 9.3, 15) * trem + std::sin(ph) * 0.009 * w * sw;
	ro += gs.r.x + rc.r.x + R[5] + noise1(T * 0.45, 16) * 0.014 * sw + std::sin(ph) * 0.016 * w; { const double h = lerp(0.85, 0.30, a) * (1 - s); x += hd[0] * h; y += hd[1] * h; z += hd[2] * h; yw += hd[3] * h * 0.5; pi += hd[4] * h * 0.5; ro -= hd[5] * h * 0.5; } // and so do the hands
	// A muzzle that jumps tips the scope back towards the face. The head goes with the blow, so the eyepiece may come close but never reaches the lens.
	if (arm && a > 0.4 && sinceShot < 0.4) { const V3& E = sightAt(); const double ez = z - E.x * std::cos(pi) + E.y * std::sin(pi), over = ez + 0.033; if (over > 0) z -= (over - 0.011 * (1 - std::exp(-over / 0.011))) * clamp((0.4 - sinceShot) / 0.12, 0, 1); }
	// The gun swings about the shoulders with the free aim, a little less than it rotates. The bore converges on what the eye is looking at, then the disturbance is added.
	const double fY = angDiff(aimYaw, yaw), fP = aimPitch - pitch, sg = lerp(0.72, 1, a); const V3 at = lensM * (Q4::yxz(fP * sg, fY * sg, 0) * V3(x, y, z)), dir = normV(lensP.with(aimDir, 14) - at);
	gunQ = Q4::yxz(std::asin(clamp(dir.y, -1, 1)), std::atan2(-dir.x, -dir.z), -lean * 0.13) * Q4::yxz(pi, yw, -ro) * Q4::axis(UP, PI / 2); gunM = M4::comp(at, gunQ); trig = std::max(0.0, trig - dt * 8); if (arm) feed(dt); else { gun.update(dt); gun.round = brass; } gun.w = rfl.w = gunM;
	// --- arms: shoulders sit behind and below the lens and follow the reach
	const M4& M = gunM; const double by = yaw + fY * 0.45 - (arm ? carry.blade * (1 - s * 0.6) : 0); Bone& root = rig.root; root.q = Q4::yxz(-(pitch * 0.55 + fP * 0.3), by + PI, lean * 0.1);
	root.p = eye + Q4::yxz(pitch * 0.55, by, 0) * (P0.chest + V3(0, rc.push.x * 0.25 + hu.x * 0.030, rc.push.x)) - root.q * V3(0, 1.428, 0); if (stoop > 0) root.p.addK(camQ * V3(-0.03, -0.10, 0.06), stoop); root.world();
	if (doing("door")) doorHand(); else if (beside1 && doing("beside")) besideHand(dt); HandAt* hand = nullptr; if (arm == SHOTGUN && act && act->stroke >= 0) { rig.fingers(0, POSE().grip.h); gripped = false; hasHold = false; } else if (act) { sampleAct(rig, *act, actT, frames(), hold); hasHold = true; hold.k = 1; hand = &hold; } else if (!gripped) rig.fingers(0, POSE().grip.h); gripped = !act;
	// Bring the shoulders forward if either hand would overreach.
	const Hold own[2] = {arm == SHOTGUN ? hw::pump::front(kit.own[0], this->sg.back) : kit.own[0], kit.own[1]}; const double* const TRIG = arm == SHOTGUN ? hw::pump::TRIGGER : rifle::TRIGGER; rifle::Work right1; Reach busy; if (arm) { right1 = arm == SHOTGUN ? hw::pump::stock(own[1]) : rifle::work(act && act->stroke >= 0 ? act->stroke : 0, act && act->stroke >= 0 ? actT / act->dur : 0, own[1]); busy.p = M * right1.p; busy.q = rig.handQuat(1, gunQ * right1.f, gunQ * right1.s); busy.k = 1; }
	{ double r = reach(1, arm ? busy.p : M * OWN_GRIP[1].p), l = hand ? reach(0, hand->p) * 0.8 : reach(0, M * own[0].p), need = std::max(r, l); if (need > 0) { root.p.addK(aimDir, need); root.world(); } }
	finger = damp(finger, a > 0.4 || sinceShot < 1.2 ? 1 : 0, 12, dt); if (arm) { const double k1 = act && act->stroke >= 0 && (arm != SHOTGUN || act->stroke == rifle::PEEK) ? 0 : finger; for (int j = 0; j < 3; j++) right1.curl[0][j] = lerp(right1.curl[0][j], TRIG[j] + trig * 9, k1); rig.fingers(1, right1.curl, right1.thumb, lerp(kit.splay, arm == SHOTGUN ? hw::pump::SPLAY[1] : 0, k1)); } else { double cur[4][3]; std::memcpy(cur, OWN_CURL_R, sizeof cur); for (int j = 0; j < 3; j++) cur[0][j] = lerp(OWN_CURL_R[0][j], OWN_TRIGGER[j] + trig * 9, finger); rig.fingers(1, cur, THUMB[1], lerp(OWN_SPLAY[0], OWN_SPLAY[1], finger)); }
	holdGun(rig, 1, M, camQ * P0.elbow, arm ? &busy : nullptr, own); if (arm) easeWrist(rig, 1, camQ * P0.elbow, 1.0); { Reach r; if (hand) { r.p = hand->p; r.q = hand->q; r.k = 1; } holdGun(rig, 0, M, camQ * lerpV(arm ? carry.under : V3(-P0.elbow.x, P0.elbow.y, P0.elbow.z), {-1, 0.25, 0.35}, hand ? hand->lift : 0), hand ? &r : nullptr, own); } root.world();
	if (held && arm == SHOTGUN) { // one shell: it lies in the fingers, until the gun takes it from them
		if (guided && act && !act->slug.empty()) { double v[6]; track(act->slug, actT, v); heldM = gunM * M4::comp({v[0], v[1], v[2]}, Q4::between({1, 0, 0}, normV({v[3], v[4], v[5]}))); }
		else { static const M4 IN = M4::comp(hw::pump::SHELL.p, rig.handQuat(0, normV(hw::pump::SHELL.f), normV(hw::pump::SHELL.s))).inv(); heldM = M4::comp(hand ? hand->p : rig.hand[0]->at(), hand ? hand->q : rig.hand[0]->worldQ()) * IN; }
	} else if (held) { // the magazine is seated exactly when the hand reaches its `in` pose
		if (!hasMag) { hasMag = true; V3 p; Q4 q; resolveHand(rig, POSE().in, Frames(), p, q); magLocal = M4::comp(p, q).inv() * (arm ? M4::comp(rifle::MAG_AT, Q4()) : magHome); } heldM = M4::comp(rig.hand[0]->at(), hand ? hand->q : rig.hand[0]->worldQ()) * magLocal;
	}
	if ((heat = std::max(0.0, heat - dt * 0.09)) > 0.12 && sinceShot > 0.12 && rnd() < dt * 16 * heat) g.fx.wisp(M * kit.muzzle, heat);
	torch.pos = M * kit.lamp; torch.dir = gunQ * V3(1, 0, 0); zone = world.zoneAt(pos, zone); // the torch rides the gun
}
/** Nobody is holding the camera any more. It stays clipped to the body and ends up however the body does. */
void Player::deathCam(double dt) {
	deadT += dt; if (shell) { shell->update(dt); shell->cam.follow(shell->body(), shell->isDown(), dt, g.cam); } sinceShot += dt; M4 M;
	if (torch.on && lostGun >= 0 && g.host.where(lostGun, M)) { torch.pos = M * make(lostArm).lamp; torch.dir = Q4::rot(M) * V3(1, 0, 0); } // the light on the dropped pistol keeps burning
}
} // namespace hw
