#include "HwRagdoll.h"
namespace hw {
static const char* const NAME[PTS] = {"Pelvis", "Spine2", "Head", "L_UpperArm", "R_UpperArm", "L_Forearm", "R_Forearm", "L_Hand", "R_Hand", "L_Thigh", "R_Thigh", "L_Calf", "R_Calf", "L_Foot", "R_Foot"};
static const double RAD[PTS] = {0.12, 0.13, 0.11, 0.075, 0.075, 0.05, 0.05, 0.045, 0.045, 0.10, 0.10, 0.06, 0.06, 0.075, 0.075}, MASS[PTS] = {3, 3.4, 1.3, 1.2, 1.2, 0.7, 0.7, 0.45, 0.45, 2, 2, 1.2, 1.2, 0.8, 0.8};
struct Rod { int i, j; double k; };
static const Rod BONES[24] = {{PEL, HL, 1}, {PEL, HR, 1}, {HL, HR, 1}, {PEL, CH, 1}, {CH, SL, 1}, {CH, SR, 1}, {SL, SR, 1}, {CH, HL, 0.7}, {CH, HR, 0.7}, {SL, HL, 0.4}, {SR, HR, 0.4}, {SL, HR, 0.4}, {SR, HL, 0.4}, {HD, CH, 1}, {HD, SL, 0.6}, {HD, SR, 0.6}, {SL, EL, 1}, {EL, WL, 1}, {SR, ER, 1}, {ER, WR, 1}, {HL, KL, 1}, {KL, AL, 1}, {HR, KR, 1}, {KR, AR, 1}};
// Muscle and clothing resist a joint folding quickly, which is what makes a body look heavy.
static const Rod SOFT[12] = {{HL, AL, 0.075}, {HR, AR, 0.075}, {SL, WL, 0.09}, {SR, WR, 0.09}, {HD, PEL, 0.10}, {HD, SL, 0.10}, {HD, SR, 0.10}, {KL, CH, 0.05}, {KR, CH, 0.05}, {KL, KR, 0.08}, {EL, HL, 0.06}, {ER, HR, 0.06}};
static const Rod MINS[4] = {{WL, SL, 0.55}, {WR, SR, 0.55}, {AL, HL, 0.42}, {AR, HR, 0.42}};

Ragdoll::Ragdoll(Rig& r, const World& world, const V3& vel, const Blow& h0, Audio& a) : rig(r), w(world), audio(a), hit(h0) {
	for (int i = 0; i < PTS; i++) { p[i] = r.B(NAME[i]).at(); R[i] = r.R(NAME[i]).p; } p[HD].add(r.head->worldQ() * r.R(*r.head).q.inv() * V3(0, 0.10, 0.02)); R[HD].add(V3(0, 0.10, 0.02));
	const double h = 1.0 / 90; for (int i = 0; i < PTS; i++) o[i] = p[i].with(vel, -h); for (int k = 0; k < 24; k++) Ln[k] = R[BONES[k].i].dist(R[BONES[k].j]);
	for (int k = 0; k < 4; k++) { int i = MINS[k].i, j = MINS[k].j, m = i >= AL ? (i == AL ? KL : KR) : (i == WL ? EL : ER); Mn[k] = MINS[k].k * (R[i].dist(R[m]) + R[m].dist(R[j])) * 0.8; }
	double k = hit.power * h; push(hit.i, hit.dir, k * 1.15); push(CH, hit.dir, k * 0.34); push(PEL, hit.dir, k * 0.12); // a bullet does not throw anyone
	fallDir = V3(hit.dir.x, 0, hit.dir.z).norm(); if (fallDir.len2() < 0.5) fallDir = {0, 0, 1};
	// Which way the torso goes over once nothing holds it, and how the knees splay.
	double s = rnd(); if (s < 0.56) { over[0] = 1; over[1] = rand(-0.5, 0.5); } else if (s < 0.88) { over[0] = rand(-0.1, 0.5); over[1] = chance(0.5) ? -1 : 1; } else { over[0] = -1; over[1] = rand(-0.5, 0.5); } splay[0] = rand(-0.35, 0.55); splay[1] = rand(-0.35, 0.55); sag = rand(0.05, 0.16); kneel = chance(0.45);
	if (hit.live) { live = true; T = 1e9; legT[0] = legT[1] = 1e9; fade = 0.4; kneel = false; hold = 0; brace(hit); } else { double q = rnd(); fate(hit.kind ? hit.kind : hit.head || q < 0.36 ? "cut" : q < 0.78 ? "legs" : "stagger"); }
	for (int n = 0; n < 2; n++) { foot[n].i = n ? AR : AL; foot[n].x = p[foot[n].i].x; foot[n].z = p[foot[n].i].z; }
	woundHand = hit.gun ? WL : hit.i == SL || hit.i == EL || chance(0.35) ? WR : WL; wound = (hit.at ? hit.point : p[CH]) - p[CH];
	auto f = [](const V3& x, const V3& z) { return basisQ(x, z).inv(); }; auto mid = [&](int i, int j) { return (R[i] + R[j]) * 0.5; }; rPel = f(mid(SL, SR) - mid(HL, HR), R[HL] - R[HR]); rCh = f(mid(SL, SR) - mid(HL, HR), R[SL] - R[SR]); rHd = f(R[HD] - mid(SL, SR), R[SL] - R[SR]);
	const int LB[8][2] = {{SL, EL}, {EL, WL}, {SR, ER}, {ER, WR}, {HL, KL}, {KL, AL}, {HR, KR}, {KR, AR}}; for (int n = 0; n < 8; n++) limbs[n] = {LB[n][0], LB[n][1], f(R[LB[n][1]] - R[LB[n][0]], R[HL] - R[HR])};
}
/** How this one ends, counted from now. */
void Ragdoll::fate(const char* kind) {
	double n0 = t0 = t, a1, a2; how = kind; std::string K = kind; linger = quick || hit.head ? 0 : K == "cut" ? (chance(0.35) ? rand(0.8, 2) : 0) : rand(2.2, 6.5); gasping = false; live = false; str = 1; kneel = chance(0.45);
	if (K == "cut") { double x = rand(0.02, 0.07); a1 = x + rand(0, 0.06); a2 = x + rand(0, 0.06); T = x + 0.02; fade = 0.10; str = 0.7; steps = 0; }
	else if (K == "legs") { a1 = rand(0.10, 0.38); a2 = a1 + rand(0.05, 0.42); T = a2 + rand(0.35, 1.0); fade = 0.55; steps = chance(0.4) ? 1 : 0; }
	else { T = rand(0.9, 2.0); a1 = T - rand(0.15, 0.45); a2 = T - rand(0, 0.10); fade = 0.45; steps = 2 + (int)(rnd() * 3); }
	if (chance(0.4)) twist = rand(-0.35, 0.35); else { twist = rand(0.55, 1); if (!chance(0.5)) {} else twist = -twist; } T += n0; bool ab = chance(0.5); legT[0] = (ab ? a1 : a2) + n0; legT[1] = (ab ? a2 : a1) + n0; still = 0; done = false;
}
/** Shot but still in it: knocked off balance, half a beat of nothing, then the reflexes arrive. */
void Ragdoll::brace(const Blow& h) {
	tries = 0; at = p[PEL]; jolted = t; steps = std::max(steps, 5); hold = t + rand(0.55, 1.15); push(CH, h.dir, rand(0.9, 1.7) / 90); push(PEL, h.dir, rand(0.35, 0.8) / 90); push(h.i, h.dir, 1.2 / 90);
	int n = h.i == KL || h.i == AL ? 0 : h.i == KR || h.i == AR ? 1 : -1; if (n >= 0) { dip[n] = rand(0.72, 1); dipT = t; dipL = rand(0.30, 0.75); hold += 0.4; }
}
void Ragdoll::shove(const V3& dir, double k, double buckle1) { const V3 d = normV({dir.x, dir.y * 0.3, dir.z}); push(CH, d, k / 90); push(PEL, d, k * 0.45 / 90); push(HD, d, -k * 0.25 / 90); /* the head stays behind for a moment */ steps = std::max(steps, 6); if (buckle1 > 0.15) { for (int i = 0; i < 2; i++) dip[i] = std::max(dip[i], buckle1 * rand(0.65, 1)); dipT = t + rand(0.04, 0.16); dipL = rand(0.5, 1.0); hold += 0.35 + buckle1 * rand(0.4, 1.0); } }
bool Ragdoll::steady() const { return live && t > hold && foot[0].down && foot[1].down && off < 0.13 && p[PEL].y > 0.76 && p[CH].y - p[PEL].y > 0.26; }
/** A body in a plate carrier is not a flat board: an arm or a full pouch is under it, so it stays partly rolled the way it came down. */
void Ragdoll::settleOn() { if (live || wedge || held || p[CH].y > 0.34 || p[PEL].y > 0.36) return; bool l = p[SL].y > p[SR].y; double d = std::abs(p[SL].y - p[SR].y); wedge = true; wUp = l ? SL : SR; wHip = l ? HL : HR; wH = clamp(d * rand(0.94, 1), 0.02, Ln[6] * 0.985); }
void Ragdoll::impulse(const V3& point, const V3& dir, double power) { for (double& x : legT) x = std::min(x, t + rand(0, 0.12)); int bi = 0; double bd = 9; for (int i = 0; i < PTS; i++) { double x = p[i].dist(point); if (x < bd) { bd = x; bi = i; } } push(bi, dir, power / 90 * 1.5); still = 0; done = false; T = std::min(T, t + 0.15); linger *= 0.35; }
void Ragdoll::update(double dt) { if (done) return; acc = std::min(acc + dt, 0.08); const double h = 1.0 / 90; while (acc >= h) { step(h); acc -= h; } pose(); }

void Ragdoll::step(double h) {
	Tow* HE = held; t += h; settleOn(); if (HE) { if (wedge) wH = std::max(0.01, wH - h * 0.3); HE->at.lerp(HE->to, std::min(1.0, h * 26)); if (linger > 0 && t - T > 1.3) T += h * 0.85; }
	const double lv = clamp((T - t) / fade + 1, 0, 1), S = str * smooth(lv); V3 F[PTS]; for (V3& f : F) f = {0, -9.8, 0}; double S2 = S;
	if (live) { str = lerp(0.42, 1, clamp((t - jolted - 0.06) / 0.20, 0, 1)); sag = std::max(0.03, sag - h * 0.16); if (t - jolted > 3.2) { lost = true; fate("legs"); } }
	double du = clamp((t - dipT) / (dipL != 0 ? dipL : 1), 0, 2), buck = live ? smooth(clamp(du * 7, 0, 1)) * (1 - smooth(clamp((du - 0.6) / 0.6, 0, 1))) : 0; for (int k = 0; k < 2; k++) legK[k] = live ? 1 - dip[k] * buck : std::min(lv, clamp(1 - (t - legT[k]) / 0.15, 0, 1)); // a leg does not fade, it goes
	if (S2 > 0.01) fight(h, S2, F); buckle(F); if (linger > 0 && !live) last(h, F);
	// Hardly anyone comes down square: one shoulder leads, and the body turns about its own length on the way.
	if (!live && !wedge && t > T - 0.1 && p[CH].y < 1.12) { double W = Ln[6], cur = (p[SL].y - p[SR].y) / W, vr = ((p[SL].y - o[SL].y) - (p[SR].y - o[SR].y)) / h / W, k = clamp((twist - cur) * 62 - vr * 7, -30, 30) * clamp((1.12 - p[CH].y) * 2.4, 0, 1); F[SL].y += k; F[SR].y -= k; F[HL].y += k * 0.4; F[HR].y -= k * 0.4; }
	const bool limp = std::max(legK[0], legK[1]) < 0.4; double mv = 0; // limp: nothing left that could lift the body again
	for (const Rod& s : SOFT) { V3 a = p[s.j] - p[s.i]; double l = a.len(); if (l == 0) l = 1e-5; a.div(l); double v = ((p[s.j] - o[s.j]).dot(a) - (p[s.i] - o[s.i]).dot(a)) * (limp && s.j >= AL ? 0.13 : s.k) * 0.5; o[s.j].addK(a, v); o[s.i].addK(a, -v); }
	for (int i = 0; i < PTS; i++) { V3 a = p[i] - o[i]; mv = std::max(mv, a.len2()); if (limp && a.y > 0.45 * h && i != EL && i != ER && i != WL && i != WR) a.y = lerp(a.y, 0.45 * h, 0.5); double m = a.len(), top = 7.5 * h; if (m > top) a.mul(top / m); o[i] = p[i]; p[i].addK(a, 0.992).addK(F[i], h * h); }
	for (int it = 0; it < 9; it++) {
		for (const Foot& f : foot) if (f.down && legK[f.i == AL ? 0 : 1] > 0.3) { p[f.i].x = f.x; p[f.i].z = f.z; if (p[f.i].y > 0.10) p[f.i].y = lerp(p[f.i].y, 0.085, 0.5); }
		for (int k = 0; k < 24; k++) dist(BONES[k].i, BONES[k].j, Ln[k], BONES[k].k); for (int k = 0; k < 4; k++) if (p[MINS[k].i].dist2(p[MINS[k].j]) < Mn[k] * Mn[k]) dist(MINS[k].i, MINS[k].j, Mn[k], 0.6);
		apart(KL, KR, 0.13); apart(AL, AR, 0.13); apart(WL, WR, 0.10); apart(EL, CH, 0.17); apart(ER, CH, 0.17); apart(WL, PEL, 0.16); apart(WR, PEL, 0.16); apart(WL, CH, 0.16); apart(WR, CH, 0.16); apart(HD, PEL, 0.50); apart(KL, CH, 0.36); apart(KR, CH, 0.36);
		if (HE) tow(*HE); hinges(); for (int i = 0; i < PTS; i++) { double f = RAD[i] + (wedge ? (wUp == i ? wH : wHip == i ? wH * 0.42 : 0) : 0); if (p[i].y < f) p[i].y = f; }
		if (it % 3 == 2) for (int i = 0; i < PTS; i++) { V3 e = p[i]; w.resolve(p[i], RAD[i] * 0.8, std::max(0.02, p[i].y - RAD[i] * 0.6), p[i].y + RAD[i] * 0.6); e = p[i] - e; o[i].x += e.x * 0.96; o[i].z += e.z * 0.96; } // walls stop a body, they do not throw it
	}
	for (int i = 0; i < PTS; i++) if (p[i].y <= RAD[i] + 0.002) { // ground friction and impact sound
		double vy = (o[i].y - p[i].y) / h; if ((i == PEL || i == CH || i == HD) && vy > 0.9 && t - lastFall > 0.25) { lastFall = t; audio.play(i == HD ? "step" : "fall", {.gain = clamp(vy * 0.42, 0.2, 1.3), .pos = p[i], .wet = 0.6}); if (i != HD) { audio.play("thud", {.gain = clamp(vy * 0.3, 0.15, 0.9), .pos = p[i], .wet = 0.5}); audio.play("gear", {.gain = clamp(vy * 0.3, 0.1, 0.7), .pos = p[i], .wet = 0.5}); } if (onLand) onLand(p[i], vy); }
		const double k = 0.42; o[i].x += (p[i].x - o[i].x) * k; o[i].z += (p[i].z - o[i].z) * k; o[i].y = lerp(o[i].y, p[i].y, 0.7);
	}
	if (t > T + 0.8 + (linger != 0 ? linger + 0.7 : 0) && mv < 3.2e-6) { if (++still > 45) done = true; } else still = 0; if (t > cap) done = true; if (HE) { done = false; still = 0; }
}

/** The part of the body still trying to stay up. Writes accelerations into F. */
void Ragdoll::fight(double h, double S, V3* F) {
	auto v = [&](int i) { return (p[i] - o[i]).div(h); }; const double cx = (p[PEL].x + p[CH].x) / 2, cz = (p[PEL].z + p[CH].z) / 2; V3 a = v(PEL); const double vx = a.x, vz = a.z, vyP = a.y;
	Foot &A = foot[0], &B = foot[1]; const double sx = (A.x + B.x) / 2, sz = (A.z + B.z) / 2, k = 0.27, ex = cx + vx * k - sx, ez = cz + vz * k - sz, err = hypot2(ex, ez); Foot* mo = !A.down ? &A : !B.down ? &B : nullptr;
	if (mo) { mo->t += h / mo->T; int i = mo->i; double u = std::min(1.0, mo->t), s = smooth(u), x = lerp(mo->sx, mo->x, s), z = lerp(mo->sz, mo->z, s), y = 0.085 + std::sin(u * PI) * 0.10; F[i] = {(x - p[i].x) * 900 - (p[i].x - o[i].x) / h * 45, (y - p[i].y) * 900 - (p[i].y - o[i].y) / h * 45, (z - p[i].z) * 900 - (p[i].z - o[i].z) / h * 45}; if (u >= 1) { mo->down = true; mo->x = p[i].x; mo->z = p[i].z; /* it lands where it got to, which may be short of a pillar */ audio.play("step", {.gain = 0.6, .pos = p[i], .wet = 0.5, .rate = 0.85}); } }
	else if (err > 0.15 && steps > 0 && S > 0.4 && legK[0] > 0.6 && legK[1] > 0.6) { // step with whichever foot trails the direction of travel
		double dx = ex / err, dz = ez / err; bool l = (A.x * dx + A.z * dz) < (B.x * dx + B.z * dz); Foot& f = l ? A : B; double sd = l ? 1 : -1; a = normV((p[HL] - p[HR]).setY(0)); double past = live ? 0.14 + std::min(0.18, tries++ * 0.05) : 0.13; // each try plants the foot a little further out to brake
		V3 e; e.x = cx + vx * 0.30 + dx * past + a.x * sd * 0.11 + rand(-0.04, 0.04); e.y = 0.1; e.z = cz + vz * 0.30 + dz * past + a.z * sd * 0.11 + rand(-0.04, 0.04); w.resolve(e, 0.09, 0.05, 0.4); f.sx = p[f.i].x; f.sz = p[f.i].z; double rc = hypot2(e.x - f.sx, e.z - f.sz), kk = std::min(1.0, 0.80 / std::max(rc, 1e-3)); f.x = f.sx + (e.x - f.sx) * kk; f.z = f.sz + (e.z - f.sz) * kk; f.t = 0; f.T = std::max(rand(0.17, 0.27), rc * kk / 2.7); f.down = false; if (live) { steps = std::max(1, steps - 1); sag += rand(0.01, 0.045); } else { steps--; sag += rand(0.03, 0.09); } // whoever is still in it keeps shuffling until it holds
	}
	off = err; if (live && (err > 0.62 || p[PEL].y < 0.42 || hypot2(p[PEL].x - at.x, p[PEL].z - at.z) > 1.9)) { lost = true; fate("legs"); } else if (!live && err > 0.52) { T = std::min(T, t); for (double& x : legT) x = std::min(x, t); } // past saving
	const double tired = live ? 0 : clamp((t - t0) / std::max(0.2, T - t0), 0, 1), hip = 0.895 * (1 - sag - tired * tired * (kneel ? 0.46 : 0.20)), G = (legK[0] + legK[1]) / 2, sup = std::min(1.0, S * 1.2) * G;
	S *= lerp(0.55, 1, G); const double hd = live ? 38 : 26, dm = live ? 5.4 : 3.4; F[PEL] = {(sx - cx) * hd * S * G - vx * dm * S, -9.8 + sup * (9.8 * 1.0 + (hip - p[PEL].y) * 210 - vyP * 17), (sz - cz) * hd * S * G - vz * dm * S * G}; F[HL] = F[HR] = F[PEL]; const double tip = (legK[0] - legK[1]) * 9 * S; F[HL].y += tip; F[HR].y -= tip; // the hip drops on the side that failed
	// Torso upright, folding towards the wound as strength goes.
	V3 c = (p[HL] - p[HR]).cross(UP).setY(0).norm(); fwd = c; const double fold = 0.10 + tired * 0.34, tx = p[PEL].x + c.x * fold * 0.5 - vx * 0.02, tz = p[PEL].z + c.z * fold * 0.5 - vz * 0.02, th = Ln[3] * (1 - fold * 0.28); V3 b = v(CH);
	F[CH] = {(tx - p[CH].x) * 150 * S - b.x * 11 * S, -9.8 + S * (9.8 + (p[PEL].y + th - p[CH].y) * 170 - b.y * 12), (tz - p[CH].z) * 150 * S - b.z * 11 * S}; F[SL].y += S * 9.8 * G; F[SR].y += S * 9.8 * G;
	b = v(HD); F[HD] = {(p[CH].x + c.x * 0.10 - p[HD].x) * 90 * S - b.x * 9 * S, -9.8 + S * (9.8 + (p[CH].y + 0.36 - tired * 0.1 - p[HD].y) * 120 - b.y * 9), (p[CH].z + c.z * 0.10 - p[HD].z) * 90 * S - b.z * 9 * S};
	// Arms: one clutches, one flails out ahead of the fall and then braces.
	const int wh = woundHand, ot = wh == WL ? WR : WL, os = ot == WL ? SL : SR; gripBlend = std::min(1.0, gripBlend + h * 5); a = p[CH].with(fwd, 0.16); a.y += clamp(wound.y, -0.35, 0.05) - 0.04; reach(F, wh, a, 190 * S * gripBlend, 13);
	const double falling = clamp((0.86 - p[PEL].y) * 3 + err * 1.2, 0, 1); V3 d = V3(ex, 0, ez).norm(); a = p[os].with(d, 0.42); a.y = lerp(p[os].y - 0.05 + std::sin(t * 9) * 0.10, 0.05, falling); const double lat = ot == WL ? 1 : -1; b = normV(p[HL] - p[HR]); a.addK(b, lat * 0.24 * (1 - falling)); reach(F, ot, a, 150 * S, 12); F[EL].y += 5 * S; F[ER].y += 5 * S;
	// With no legs on the floor every pull on the torso or an arm has to come out of the hips, never out of the air.
	double rx = 0, ry = 0, rz = 0; for (int i : {CH, HD, SL, SR, EL, ER, WL, WR}) { rx += F[i].x * MASS[i]; ry += (F[i].y + 9.8) * MASS[i]; rz += F[i].z * MASS[i]; } const double back = (1 - G) / (MASS[PEL] + 2 * MASS[HL]); for (int i : {PEL, HL, HR}) { F[i].x -= rx * back; F[i].y -= ry * back; F[i].z -= rz * back; }
}
/** On the ground and not gone yet: breath that gets slower, a hand that finds the wound, a knee drawn up, the head lifted and let go. Some try to pull themselves along. */
void Ragdoll::last(double h, V3* F) {
	const double late = t - T - 0.75; if (late < 0 || late > linger || p[PEL].y > 0.42) return; const double u = late / linger, wk = std::pow(1 - u, hurt ? 0.38 : 0.7) * std::min(1.0, late * 2); Gasp& G = gasp;
	if (!gasping) { gasping = true; V3 c = normV((p[CH] - p[PEL]).setY(0)); bool prone = normV((p[HL] - p[HR]).cross(p[CH] - p[PEL])).y < -0.35; G = Gasp(); G.br = rand(1); G.leg = chance(0.5) ? 0 : 1; G.kt = rand(1.5, 2.6); G.k0 = rand(1); G.ht = rand(1.8, 3.2); G.h0 = rand(1); G.prone = prone; G.dir = c; G.crawl = prone && !held && linger > 2.6 && chance(0.6); G.side = chance(0.5) ? 0 : 1; }
	if (hurt && (G.turn -= h) < 0) { G.turn = rand(3, 7.5) * (1 + u); const bool go = G.prone && !sees && u < 0.8 && chance(0.6); if (go && !G.crawl) { G.ct = G.late = 0; G.grip = false; } G.crawl = go; } if (hurt && sees && G.crawl) G.crawl = false; // a stretch, a rest, another stretch
	if (held) G.crawl = false; auto swell = [](double x) { x = fract(x); if (x >= 0.55) return 0.0; double s = std::sin(x / 0.55 * PI); return s * s; };
	G.br += h * lerp(1.15, 0.42, u); const double br = std::max(0.0, std::sin(G.br * 6.283)) * (0.35 + 0.65 * wk); F[CH].y += br * 13; F[SL].y += br * 9; F[SR].y += br * 9; F[HD].y += swell(late / G.ht + G.h0) * wk * 21; // the chest still works
	const int n = G.leg, H = n ? HR : HL, K = n ? KR : KL, A = n ? AR : AL; const double kn = swell(late / G.kt + G.k0) * wk; V3 a = normV((p[H] - p[A]).setY(0)); F[A].addK(a, kn * 20); F[A].y += kn * 5; F[K].y += kn * (G.prone ? 8 : 25); if (G.prone) F[K].addK(sideOf(n), kn * 14);
	if (G.crawl) { // one arm out, the weight dragged after it, then the other
		const int W = G.side ? WR : WL, E1 = G.side ? ER : EL, sh = G.side ? SR : SL; V3 lat = sideOf(G.side); const double ahead = (p[W] - p[sh]).dot(G.dir); bool wait = false; if (G.ct >= 0.42 && !G.grip && ahead < 0.16) wait = (G.late += h) < 0.7; if (!wait) G.ct += h / lerp(1.3, 2, u);
		if (G.ct >= 1) { G.ct = 0; G.side ^= 1; G.grip = false; G.late = 0; }
		else if (G.ct <= 0.42 && !G.grip) { bool out = ahead < -0.02; a = p[sh].with(G.dir, out ? 0.12 : 0.47).with(lat, out ? 0.44 : 0.10); a.y = 0.09; reach(F, W, a, 210 * std::max(0.35, wk), 10); F[E1].addK(lat, 26 * wk).addK(G.dir, 22 * wk); F[E1].y += 11; F[sh].y += 5; } // round the outside, elbow wide, and flat on the floor ahead
		else { if (!G.grip) { G.grip = true; G.at = V3(p[W]).setY(0.045); } reach(F, W, G.at, 260, 16); const double pull = (ahead > -0.12 ? 1 : 0) * std::sin((G.ct - 0.42) / 0.58 * PI) * 25 * wk; for (int i : {CH, SL, SR, PEL, HL, HR, KL, KR}) F[i].addK(G.dir, pull * (i >= KL ? 0.7 : 1)); }
	} else { a = p[CH].with(UP, G.prone ? -0.02 : RAD[CH] + 0.03); a.lerp(p[PEL], clamp(-wound.y * 1.6, 0.1, 0.8)); reach(F, woundHand, a, 62 * wk, 11);
		if (hurt && sees) { // somebody is standing there: the head comes up, the other hand goes out in front of it, the heels push away
			const int W = woundHand == WL ? WR : WL, sh = W == WL ? SL : SR; const V3 d = normV(see - p[sh]); const double far1 = see.dist(p[sh]), up1 = clamp(late * 0.8, 0, 1) * std::pow(wk, 0.5); a = p[sh].with(d, std::min(0.46, far1)); a.y += std::sin(late * 21) * 0.008; reach(F, W, a, 150 * up1, 12); const double calm = 1 - 0.75 * held1; F[HD].addK(normV(see - p[HD]), 11 * up1 * calm); F[HD].y += 7 * up1 * calm; if (held1 > 0) for (int i : {CH, SL, SR}) F[i].y -= 9 * held1; const V3 away = normV((p[PEL] - see).setY(0)) * (1 - held1); for (int i : {PEL, HL, HR, CH, SL, SR, HD}) F[i].addK(away, kn * 9); } }
}
/** Hanging from somebody's hand by a strap: the place on the vest goes where the hand goes, and the rest comes after it. */
void Ragdoll::tow(Tow& H) { V3 a; double s = 0; for (auto& x : H.w) { a.addK(p[x.first], x.second); s += x.second * x.second / MASS[x.first]; } a = H.at - a; H.off = a.len(); if (H.off > 0.05) a.mul(0.05 / H.off); for (auto& x : H.w) p[x.first].addK(a, x.second / MASS[x.first] / s * 0.55 * H.k); }
/** Legs without strength fold at the knee instead of standing as columns. */
void Ragdoll::buckle(V3* F) {
	const double late = t - T; if (late > 2.2) return; V3 c = p[HL] - p[HR], b = normV(c); c = c.cross(UP).setY(0).norm(); const int LG[2][3] = {{HL, KL, AL}, {HR, KR, AR}};
	for (int n = 0; n < 2; n++) { const int hp = LG[n][0], k = LG[n][1], f = LG[n][2]; const double g = 1 - legK[n]; if (g <= 0) continue; const double L = R[hp].dist(R[k]) + R[k].dist(R[f]), ext = clamp((p[hp].dist(p[f]) / L - 0.62) / 0.34, 0, 1), upright = clamp((p[hp].y - p[f].y) / L * 1.6 - 0.3, 0, 1), m = 34 * g * ext * upright; F[k].addK(c, m).addK(b, m * splay[n] * (n ? -1 : 1)); F[hp].addK(c, -m * 0.22); }
	// Slump: a torso balanced on folded legs always goes over, slowly at first. It turns about the hips, it is not dragged.
	const double down = 1 - std::max(legK[0], legK[1]), high = clamp((p[CH].y - 0.30) / 0.35, 0, 1), m = (1.1 + 2.6 * clamp(late * 1.4, 0, 1)) * down * high; auto tip = [&](int i, double k) { F[i].addK(c, m * k * over[0]).addK(b, m * k * over[1]); }; tip(CH, 1); tip(HD, 1.5); tip(SL, 1); tip(SR, 1); for (int i : {PEL, HL, HR}) tip(i, -(MASS[CH] + MASS[HD] * 1.5 + MASS[SL] * 2) / (MASS[PEL] + 2 * MASS[HL]));
}
void Ragdoll::reach(V3* F, int i, const V3& a, double k, double cc) { V3 e = (p[i] - o[i]) * 90; F[i] = {(a.x - p[i].x) * k - e.x * cc, -9.8 + (a.y - p[i].y) * k - e.y * cc + std::min(9.8, k * 0.06), (a.z - p[i].z) * k - e.z * cc}; }
void Ragdoll::dist(int i, int j, double L, double s) { V3 a = p[j] - p[i]; double l = a.len(); if (l == 0) l = 1e-5; const double m = MASS[i] + MASS[j], f = (l - L) / l * s; p[i].addK(a, f * MASS[j] / m); p[j].addK(a, -f * MASS[i] / m); }
/** Knees only bend back, elbows only bend forward. */
void Ragdoll::hinges() {
	V3 a = p[HL] - p[HR], cT = a.cross(p[CH] - p[PEL]).norm(); const int J[4][3] = {{HL, KL, AL}, {HR, KR, AR}, {SL, EL, WL}, {SR, ER, WR}};
	for (int n = 0; n < 4; n++) { const int h = J[n][0], k = J[n][1], f = J[n][2]; const double s = n < 2 ? 1 : -1; V3 d = p[f] - p[h], c; double l2 = d.len2(); if (l2 == 0) l2 = 1e-5; if (s > 0) { c = d.cross(a); if (c.len2() < l2 * 1e-3) continue; c.norm(); } else c = cT; V3 e = p[k] - p[h]; e.addK(d, -e.dot(d) / l2); const double x = e.dot(c) * s, want = s > 0 ? 0.012 : -0.02; if (x < want) { const double m = (want - x) * 0.5 * s, q = -m * MASS[k] / (MASS[h] + MASS[f]); p[k].addK(c, m); p[h].addK(c, q); p[f].addK(c, q); } } // equal and opposite, or the body crawls
	if (t > T) for (int n = 0; n < 2; n++) { const int k = n ? KR : KL, h = n ? HR : HL; const double lat = n ? -1 : 1; a = p[k] - p[h]; V3 b = normV(p[HL] - p[HR]); const double x = a.dot(b) * lat, m = (x > 0.26 ? -(x - 0.26) : x < -0.12 ? -0.12 - x : 0) * 0.4 * lat; if (m != 0) { p[k].addK(b, m); p[h].addK(b, -m * MASS[k] / MASS[h]); } }
}
/** From the points back to the bones. */
void Ragdoll::pose() {
	auto W = [&](Bone& b, const Q4& dq) { rig.setWorld(b, dq * rig.R(b).q); }; rig.root.world(); const V3 hx = p[HL] - p[HR], sx = p[SL] - p[SR], hm = (p[HL] + p[HR]) * 0.5, sm = (p[SL] + p[SR]) * 0.5, spine = sm - hm; const Q4 dP = basisQ(spine, hx) * rPel, dC = basisQ(spine, sx) * rCh, dH = basisQ(p[HD] - sm, sx) * rHd;
	Bone& pb = *rig.pelvis; V3 po = dP * (rig.R(pb).p - (R[HL] + R[HR]) * 0.5); pb.p = pb.parent->w.inv() * (hm + po); W(pb, dP); // place the pelvis, then rotate down the chain; lengths match so the rest follows
	W(*rig.spine, slerpQ(dP, dC, 0.33)); W(*rig.spine1, slerpQ(dP, dC, 0.66)); W(*rig.spine2, dC); W(*rig.neck, slerpQ(dC, dH, 0.5)); W(*rig.head, slerpQ(dC, dH, 0.9)); W(*rig.clav[0], dC); W(*rig.clav[1], dC);
	auto limb = [&](Bone& b, const Limb& L, const V3& axis) { Q4 m = basisQ(p[L.j] - p[L.i], axis) * L.inv; W(b, m); return m; };
	for (int s = 0; s < 2; s++) {
		const int h = s ? HR : HL, k = s ? KR : KL, f = s ? AR : AL, sh = s ? SR : SL, el = s ? ER : EL, wr = s ? WR : WL; V3 a = p[k] - p[h], b = p[f] - p[k], c = b.cross(a); double bend = c.len(); c.addK(hx, 0.09 - std::min(0.08, bend * 0.8)).norm(); limb(*rig.thigh[s], limbs[4 + s * 2], c); Q4 dl = limb(*rig.calf[s], limbs[5 + s * 2], c); // limb roll comes from the joint's own hinge axis, falling back to the torso
		bool planted = p[f].y < 0.13 && p[k].y > 0.3; V3 e = hx.cross(UP).norm(); if (e.len2() < 0.5) e = {0, 0, 1}; Q4 flat = Q4::axis(UP, std::atan2(e.x, e.z)), slack = dl * Q4::axis({1, 0, 0}, 0.45); pf[s] = lerp(pf[s], planted ? 1 : 0, 0.18); W(*rig.foot[s], slack.slerp(flat, pf[s])); rig.toe[s]->q = rig.R(*rig.toe[s]).local; rig.toe[s]->world(); // feet stay flat while planted, then go slack
		auto least = [&](Bone& bn, const Q4& from, int i, int j) { Q4 r = Q4::between(normV(from * (R[j] - R[i])), normV(p[j] - p[i])) * from; W(bn, r); return r; }; least(*rig.fore[s], least(*rig.upper[s], dC, sh, el), el, wr); rig.hand[s]->q.slerp(rig.R(*rig.hand[s]).local, 0.12); rig.hand[s]->world(); // arms take the least twist that gets them there
	}
	pb.world();
}
} // namespace hw
