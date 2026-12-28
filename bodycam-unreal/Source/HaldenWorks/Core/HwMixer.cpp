#include "HwMixer.h"
namespace hw {
static double sat(double x) { return clamp(x, 0, 1); }
bool Bank::load(std::vector<uint8_t> f) {
	if (f.size() < 8) return false; const size_t n = f[0] | f[1] << 8 | f[2] << 16 | (size_t)f[3] << 24; if (n + 4 > f.size()) return false; const Json h = Json::parse(std::string((const char*)f.data() + 4, n)); rate = h["rate"].n(); if (rate <= 0) return false;
	auto lines = [](const Json& j, Lines& out) { for (auto& e : j.map) for (auto& t : e.second.list) out[e.first].push_back({(size_t)t[0].n(), (size_t)t[1].n(), t[2].n(), (int)t[3].n()}); }; lines(h["s"], s); for (auto& e : h["v"].map) lines(e.second, v[e.first]); for (auto& t : h["en"].list) en.push_back(t.str); bytes.assign(f.begin() + 4 + (std::ptrdiff_t)n, f.end()); return true;
}
bool Bank::more(std::vector<uint8_t> f) {
	Bank b; b.wide = wide; if (!b.load(std::move(f)) || b.rate != rate) return false; const size_t base = wide ? bytes.size() / 2 : bytes.size(); const int said = (int)en.size(); auto add = [&](const Lines& from, Lines& to) { for (auto& e : from) for (Take t : e.second) { t.at += base; if (t.text >= 0) t.text += said; to[e.first].push_back(t); } };
	add(b.s, s); for (auto& e : b.v) add(e.second, v[e.first]); en.insert(en.end(), b.en.begin(), b.en.end()); bytes.insert(bytes.end(), b.bytes.begin(), b.bytes.end()); return true;
}
TapeP Bank::clip(const Take& t) const {
	static const int IDX[8] = {-1, -1, -1, -1, 2, 4, 6, 8}, STEP[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
	auto c = std::make_shared<Tape>(); c->rate = rate; c->x.resize(t.n); const double g = t.gain / 32000; if (wide) { for (size_t k = 0; k < t.n && (t.at + k) * 2 + 1 < bytes.size(); k++) c->x[k] = (float)((int16_t)(bytes[(t.at + k) * 2] | bytes[(t.at + k) * 2 + 1] << 8) * g); return c; }
	int p = 0, i = 0; for (size_t k = 0; k < t.n && t.at + (k >> 1) < bytes.size(); k++) { const int q = (bytes[t.at + (k >> 1)] >> ((k & 1) << 2)) & 15, st = STEP[i]; int d = st >> 3; if (q & 4) d += st; if (q & 2) d += st >> 1; if (q & 1) d += st >> 2; p = std::max(-32768, std::min(32767, q & 8 ? p - d : p + d)); i = std::max(0, std::min(88, i + IDX[q & 7])); c->x[k] = (float)(p * g); } return c;
}

// ------------------------------------------------------------ the sounds of the building
void Sound::open(const std::vector<const Bank*>& banks) {
	for (const Bank* b : banks) for (auto& e : b->s) { std::vector<TapeP> L; for (auto& t : e.second) L.push_back(b->clip(t)); s[e.first] = std::move(L); }
	auto all = [this](const char* n) { auto i = s.find(n); return i == s.end() ? std::vector<TapeP>() : i->second; }; auto one = [&](const char* n) { auto L = all(n); return L.empty() ? TapeP() : L[0]; };
	desk.loops(all("rub"), one("wind"), all("air"), one("hiss"), one("empty")); const char* N[4] = {"echo_hall", "echo_bay", "echo_corr", "echo_room"}; const double P[4] = {1.1, 1.25, 1.6, 1.3}; for (int i = 0; i < 4; i++) desk.room(i, all(N[i]), P[i]);
}
TapeP Sound::take(const std::string& n) { auto i = s.find(n); if (i == s.end() || i->second.empty()) { if (missing.find(n + " ") == std::string::npos) missing += n + " "; return nullptr; } return i->second[(size_t)(luck.next() * (double)i->second.size())]; }
Heard Sound::hear(const V3& pos) {
	const V3 e = ear; const double dx = pos.x - e.x, dy = pos.y - e.y, dz = pos.z - e.z, l3 = std::sqrt(dx * dx + dy * dy + dz * dz), d = l3 > 0 ? l3 : 0.01; const Heard open{pos, d, 1, 0, true}; if (!world || d < 1.2 || world->clear(e, pos)) return open;
	auto n = [](double x) { return (int)std::floor(x * 1.25 + 0.5); }; const std::array<int, 4> key{n(pos.x), n(pos.z), n(e.x), n(e.z)}; if (auto i = known.find(key); i != known.end()) return i->second; Heard out{pos, d, 0.16, 380, false}; World::Path P; if (d < 60) P = world->path(e, pos);
	if (P.size() > 1) {
		size_t c = 1; for (size_t i = P.size() - 1; i > 0; i--) if (world->clear(e, V3(P[i].x, 1.45, P[i].z))) { c = i; break; }
		double L = hypot2(P[c].x - e.x, P[c].z - e.z), turn = 0, ax = P[c].x - e.x, az = P[c].z - e.z; for (size_t i = c + 1; i < P.size(); i++) { const double bx = P[i].x - P[i - 1].x, bz = P[i].z - P[i - 1].z, q = hypot2(bx, bz); L += q; if (q > 0.4) { turn += std::abs(std::atan2(ax * bz - az * bx, ax * bx + az * bz)); ax = bx; az = bz; } }
		const double D = std::max(d, L), k = std::exp(-turn * 0.42), q = hypot2(P[c].x - e.x, P[c].z - e.z), l = q > 0 ? q : 1; if (k * d / D > out.g) out = {V3(e.x + (P[c].x - e.x) / l * D, e.y, e.z + (P[c].z - e.z) / l * D), D, k, 5200 * std::exp(-turn * 0.75) + 420, false};
	}
	if (known.size() > 160) known.clear(); known[key] = out; return out;
}
/** How loud and how dull something is from there, and on which side. The wearer's own body stands between the microphone and whatever is behind. */
Sound::Seen Sound::spot(const Heard& h, double carry, double lp) const {
	const double x = h.p.x - ear.x, z = h.p.z - ear.z, q = hypot2(x, z), l = q > 0 ? q : 1, near_ = h.g * 1.6 / (1.6 + std::max(0.0, h.d - 1.6) * 1.1 / carry), back = h.d < 0.7 ? 0 : sat(-(x * fwd.x + z * fwd.z) / l * 1.25 + 0.05);
	return {near_, back, std::min({lp > 0 ? lp : 2e4, h.lp > 0 ? h.lp : 2e4, (1300 + 13500 * std::exp(-h.d / 13)) * std::pow(0.2, back)}), clamp((x * right.x + z * right.z) / l * 0.62, -0.62, 0.62)};
}
void Sound::play(const std::string& n, const Snd& o) { put(n, o, nullptr, nullptr); }
void Sound::put(const std::string& n, const Snd& o, const Heard* at_, const V3* to) {
	if (!desk.running()) return; Desk::Shot q; q.clip = take(n); if (!q.clip) return; q.rate = o.rate * r(0.965, 1.035); q.gain = o.gain; const double now = desk.time(); q.start = now + o.delay; if (o.body) { q.way = Desk::Shot::CASE; desk.play(std::move(q)); return; }
	if (o.placed()) {
		const Heard h = at_ ? *at_ : hear(o.pos); const Seen c = spot(h, o.carry, o.lp); if (c.near_ * o.gain < 0.003) return; q.way = Desk::Shot::PLACED; q.seat = {h.p, c.near_ * (1 - 0.32 * c.back), c.top, h.d > 0.7 ? c.pan : 0, 0}; q.panTo = q.seat.pan;
		if (h.d > 4) q.start += h.d / 343; q.wet = o.wet * std::pow(c.near_, 0.8) * (h.vis ? 1 : 0.7); if (to) { q.moves = true; q.to = *to; q.panTo = clamp(((to->x - ear.x) * right.x + (to->z - ear.z) * right.z) / 3 * 0.62, -0.62, 0.62); }
	} else { q.lp = o.lp; q.wet = o.wet; }
	if (q.wet <= 0.01) q.wet = 0; desk.play(std::move(q));
}
static Snd snd(double gain, double wet, double rate = 1, double delay = 0, double lp = 0) { Snd o; o.gain = gain; o.wet = wet; o.rate = rate; o.delay = delay; o.lp = lp; return o; }
void Sound::ownShot(double big) {
	play("shot", snd(1.7, 1.05)); play("action", snd(0.5, 0.2, 1, 0.031)); knock("thump", 1.15, r(0.92, 1.06)); knock("bump", 0.6, r(0.8, 0.95), 0.03); knock("tick", 0.6, 1, 0.045); if (luck.next() < 0.6) knock("cloth", 0.6, r(1, 1.2), 0.05);
	if (big > 0) { play("shotFar", snd(0.34, 0.9, r(0.94, 1.02), 0.10 + big * 0.05, 1900)); play("shotFar", snd(0.17, 1.1, r(0.88, 0.96), 0.23 + big * 0.08, 1100)); } desk.duck(0.42, 0.10); // in a big hall the far wall answers
}
/** Somebody else's shot, either side's: loud and torn close by, a flat crack across the hall, a thud through a wall. */
void Sound::farShot(const V3& p) { const Heard h = hear(p); const double near_ = sat(1 - h.d / 22); Snd o = snd(0.72 + near_ * 0.1, 1.1, r(0.97, 1.03)); o.pos = p; o.carry = 1.45; put(h.vis && h.d < 4.5 ? "shot" : h.d < 20 ? "shotMid" : "shotFar", o, &h, nullptr); desk.duck(1 - (0.12 + 0.5 * near_ * near_) * h.g, 0.05 + h.d / 343); if (shotNear) shotNear(p); }
/** The rifle. The microphone shuts down for longer, the stock hits the shoulder the camera hangs from, and the building goes on ringing. */
void Sound::ownRifle(double big) {
	if (!s.count("rshot")) return ownShot(big); play("rshot", snd(1.8, 1.25)); knock("thump", 1.75, r(0.72, 0.84)); knock("bump", 1.05, r(0.68, 0.82), 0.012); knock("tick", 0.95, r(0.85, 1), 0.034); knock("cloth", 0.8, r(0.85, 1.05), 0.05);
	play("rshotFar", snd(0.26 + big * 0.18, 1.0, r(0.93, 1.0), 0.07 + big * 0.07, 2100)); play("rshotFar", snd(0.12 + big * 0.14, 1.3, r(0.84, 0.92), 0.21 + big * 0.12, 1000)); if (big > 0) play("rshotFar", snd(0.13, 1.5, r(0.78, 0.86), 0.52, 700)); desk.duck(0.27, 0.17);
}
void Sound::farRifle(const V3& p) {
	if (!s.count("rshot")) return farShot(p); const Heard h = hear(p); const double near_ = sat(1 - h.d / 28); Snd o = snd(0.92 + near_ * 0.14, 1.35, r(0.97, 1.03)); o.pos = p; o.carry = 2.0; put(h.vis && h.d < 5 ? "rshot" : h.d < 22 ? "rshotMid" : "rshotFar", o, &h, nullptr);
	if (h.d > 9) { Snd e = snd(0.4, 1.5, r(0.84, 0.94), 0.16 + h.d / 200, 1300); e.pos = p; e.carry = 2.0; put("rshotFar", e, &h, nullptr); } desk.duck(1 - (0.18 + 0.56 * near_ * near_) * h.g, 0.08 + h.d / 343); if (h.d < 6) ring(0.25 * near_); if (shotNear) shotNear(p);
}
/** The shotgun: less of a crack and more of a door slammed inside your chest. The microphone needs a third of a second before it hears anything else, and the hall gives it back twice. */
void Sound::ownShotgun(double big) {
	if (!s.count("sshot")) return ownRifle(big); play("sshot", snd(1.95, 1.30, r(0.97, 1.02))); knock("thump", 2.0, r(0.60, 0.72)); knock("bump", 1.25, r(0.60, 0.74), 0.010); knock("thud", 0.8, r(0.8, 0.95), 0.022); knock("tick", 1.0, r(0.8, 0.95), 0.036); knock("cloth", 0.95, r(0.8, 1.0), 0.05); knock("creak", 0.6, r(0.85, 1.05), 0.07);
	play("sshotFar", snd(0.26 + big * 0.20, 1.1, r(0.90, 0.97), 0.08 + big * 0.07, 1700)); play("sshotFar", snd(0.13 + big * 0.15, 1.4, r(0.80, 0.88), 0.23 + big * 0.12, 850)); if (big > 0) play("sshotFar", snd(0.14, 1.5, r(0.74, 0.82), 0.55, 600)); desk.duck(0.24, 0.20);
}
void Sound::farShotgun(const V3& p) {
	if (!s.count("sshot")) return farRifle(p); const Heard h = hear(p); const double near_ = sat(1 - h.d / 28); Snd o = snd(1.0 + near_ * 0.14, 1.4, r(0.96, 1.02)); o.pos = p; o.carry = 2.1; put(h.vis && h.d < 5 ? "sshot" : h.d < 22 ? "sshotMid" : "sshotFar", o, &h, nullptr);
	if (h.d > 8) { Snd e = snd(0.45, 1.5, r(0.80, 0.90), 0.17 + h.d / 200, 1000); e.pos = p; e.carry = 2.1; put("sshotFar", e, &h, nullptr); } desk.duck(1 - (0.20 + 0.56 * near_ * near_) * h.g, 0.09 + h.d / 343); if (h.d < 6) ring(0.28 * near_); if (h.d < 4) jolt(0.7 * near_, 0.2); if (shotNear) shotNear(p);
}
/** A bullet going by: the small crack of something just faster than sound, and the tear of the air behind it. */
void Sound::whiz(const V3& from, const V3& to, double k) { const Heard h{from, 1.4, 1, 0, true}; Snd o = snd(0.9 + k * 1.7, 0.7); o.pos = from; put("crack", o, &h, nullptr); o.gain = 1.5 + k * 1.6; o.wet = 0.25; put("whiz", o, &h, &to); if (k > 0.45) { knock("tick", 0.5 * k, r(0.8, 1.1)); desk.duck(1 - 0.35 * k, 0.05); } }
void Sound::bang(const V3& p, double d) { Snd o = snd(3.4, 2); o.pos = p; o.carry = 3; play("boom", o); desk.duck(0.12, 0.05); if (d < 26) ring(1.5 - d / 26); jolt(clamp(1.6 - d / 24, 0.2, 1.4), 1); }
/** A blow that reaches the case through the body: a boot, a landing, the kick of the gun. */
void Sound::jolt(double k, double loose) { knock("bump", k, r(0.75, 1.0)); if (luck.next() < loose) knock("tick", k * r(0.5, 1.1), r(0.8, 1.25), r(0.01, 0.04)); }
/** What the case does to the sound when the camera moves: webbing rubs the shell, the clip creaks, and the case knocks against the plate when the movement stops. */
void Sound::move(double dt, const M4& M, Desk::Dials& D) {
	if (dt <= 0) return; const double* m = M.e; const bool fresh = first; first = false; const V3 p(m[12], m[13], m[14]); if (fresh) at = p; const V3 dp = p - at; at = p;
	double x = 0, y = 0, z = 0; for (int i = 0; i < 3; i++) { x += R[3 + i] * m[8 + i] - R[6 + i] * m[4 + i]; y += R[6 + i] * m[i] - R[i] * m[8 + i]; z += R[i] * m[4 + i] - R[3 + i] * m[i]; } for (int i = 0; i < 3; i++) { R[i] = m[i]; R[3 + i] = m[4 + i]; R[6 + i] = m[8 + i]; }
	if (fresh || dp.len() > 1.5) { for (int i = 0; i < 3; i++) w[i] = v[i] = 0; peak = 0; return; } // cut to another camera
	const double k = 1 - std::exp(-dt / 0.035), sc = -0.5 / dt; w[0] = lerp(w[0], x * sc, k); w[1] = lerp(w[1], y * sc, k); w[2] = lerp(w[2], z * sc, k); const double kv = 1 - std::exp(-dt / 0.06), dd[3] = {dp.x, dp.y, dp.z}; double acc = 0; for (int i = 0; i < 3; i++) { const double n = lerp(v[i], dd[i] / dt, kv); acc += (n - v[i]) / dt * ((n - v[i]) / dt); v[i] = n; } acc = std::sqrt(acc);
	const double Wn = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]), sp = hypot2(v[0], v[2]), was = W; W = Wn; hush -= dt; const double turn = std::pow(sat((std::abs(w[1]) + std::abs(w[2]) * 0.8 - 0.10) / 3.4), 0.75), bend = std::pow(sat((std::abs(w[0]) - 0.10) / 2.6), 0.75), haul = sat((acc - 2.5) / 30) * 0.45 + D.rubTop * 0.4, quick = sat(W / 5);
	D.rub[0] = turn * 1.15 + haul * 0.6; D.rub[1] = bend + haul; D.rubRate = lerp(0.72, 1.35, quick); D.rubTop = lerp(900, 4200, quick); D.wind = sat((sp - 2.2) / 4) * 0.45 + sat((W - 5) / 12) * 0.6;
	peak = std::max(W, peak * std::exp(-dt * 3.2)); if (W < 0.5) calm += dt; if (hush >= 0) return; // it starts late, and it knocks when the turn stops
	if (peak > 1.9 && W < peak * 0.42) { const double g = sat(peak / 9); knock("bump", 0.30 + g * 0.9, r(0.85, 1.15)); if (luck.next() < 0.35 + g * 0.5) { const double a = r(0.8, 1.2); knock("tick", 0.35 + g * 0.6, a, r(0.008, 0.03)); } peak = W; hush = r(0.22, 0.34); }
	else if (calm > 0.25 && was < 1.4 && W >= 1.4) { if (luck.next() < 0.45) knock("creak", r(0.5, 1.0), r(0.85, 1.2)); knock("cloth", r(0.45, 0.8), r(0.9, 1.15)); calm = 0; hush = 0.12; }
}
void Sound::update(double dt, const Cam& cam, const std::string& zone, const V3* lamp, double cover, double arm) {
	const double* m = cam.m.e; ear = V3(m[12], m[13], m[14]); { const double q = hypot2(m[8], m[10]), l = q > 0 ? q : 1; fwd = V3(-m[8] / l, 0, -m[10] / l); right = V3(-fwd.z, 0, fwd.x); } if (!desk.running()) return;
	Desk::Dials d; d.rubTop = arm; move(dt, cam.m, d); if (d.rubTop < 100) d.rubTop = 1500; d.cover = cover; d.ear = ear; d.right = V3(m[0], m[1], m[2]); const int at = zone == "hall" ? 0 : zone == "bay" ? 1 : zone == "corr" ? 2 : 3; for (int i = 0; i < 4; i++) d.echo[i] = i == at; d.echo[0] = at == 0 ? 1 : at == 1 ? 0.3 : at == 2 ? 0.22 : 0.08; // the hall is heard through every door
	deaf *= std::exp(-dt * 0.42); d.deaf = clamp(deaf, 0, 1); d.volume = 0.9 * volume;
	if (lamp) { const V3 q = *lamp - ear; const double l = std::max(0.01, q.len()); d.buzz = 0.05 * 0.8 / (0.8 + 1.8 * (std::max(l, 0.8) - 0.8)); d.buzzPan = clamp(std::asin(clamp(q.dot(d.right) / l, -1, 1)) / (PI / 2), -1, 1); } desk.set(d);
	if ((nextDrip -= dt) < 0) { nextDrip = r(1.2, 5.5); if (luck.next() < 0.4) { Snd o = snd(0.3, 1.4); const double x = r(-9, 9); o.pos = V3(cam.p.x + x, 0.3, cam.p.z + r(-9, 9)); play("drip", o); } }
}

// ------------------------------------------------------------ people who talk
Voices::How Voices::how(const std::string& k) {
	static const How YELL{2.3, 1.15, 1.7, 2, 'y'}, TALK{0.85, 0.6, 1, 1, 't'}, HUSH{0.5, 0.5, 0.7, 1, 'h'}, PAIN{2.0, 1.1, 1.5, 4, 'p'}, WEAK{0.6, 0.6, 1, 3, 'w'}, AIR{0.30, 0.25, 0.7, 0, 'a'};
	static const std::map<std::string, How> M = {{"copy", TALK}, {"hold", TALK}, {"tape", TALK}, {"swap", TALK}, {"clean", TALK}, {"ready", HUSH}, {"go", HUSH}, {"wake", TALK}, {"gone", HUSH}, {"hear", HUSH}, {"set", TALK}, {"holding", TALK}, {"down", TALK}, {"clear", TALK}, {"cuff", TALK}, {"start", TALK}, {"fired", TALK}, {"close", TALK}, {"empty", TALK}, {"chat", TALK}, {"comeon", TALK}, {"noreply", {0.62, 0.5, 0.8, 1, 't'}}, {"okay", TALK}, {"fine", TALK}, {"graze", TALK}, {"dark", {0.62, 0.5, 0.8, 1, 't'}}, {"quiet", HUSH}, {"easy", HUSH}, {"god", HUSH}, {"pass", {0.6, 0.5, 0.8, 1, 'h'}}, {"muzzle", {1.3, 0.8, 1.2, 2, 't'}}, {"scream", PAIN}, {"ouch", PAIN}, {"cry", PAIN}, {"leg", PAIN}, {"hurt", YELL}, {"groan", WEAK}, {"gasp", WEAK}, {"moan", WEAK}, {"help", WEAK}, {"wheeze", AIR}, {"pant", AIR}, {"phew", AIR}, {"cough", {0.75, 0.6, 1, 1}}, {"throat", {0.4, 0.4, 0.8, 0}}, {"effort", {0.6, 0.5, 1, 1}}, {"pull", {1.3, 0.9, 1.3, 1}}, {"haul", {0.75, 0.6, 1, 0}}, {"lens", {0.8, 0.5, 1, 3}}};
	auto i = M.find(k); return i != M.end() ? i->second : k.compare(0, 2, "c_") == 0 ? How{1.05, 0.7, 1.1, 2, 't'} : YELL;
}
/** Which recorded person stands behind whom, and how much higher or lower they speak. */
std::pair<std::string, double> Voices::of(const Person* x) {
	static const std::map<std::string, std::pair<std::string, double>> CAST = {{"Marek", {"anton", 1}}, {"Orlov", {"vital", 1.01}}, {"Danko", {"alex", 1}}, {"Levin", {"andrii", 0.985}}, {"Sergei", {"red1", 1}}, {"Petrov", {"red2", 1}}, {"Sokol", {"red3", 1}}, {"Varga", {"red4", 1}}, {"Dragan", {"red1", 0.925}}};
	if (!x) return {"disp", 1}; if (x->player) return {"you", 1}; if (auto i = CAST.find(x->name); i != CAST.end()) return i->second; static const double P[3] = {1, 0.93, 1.05}; return {"red" + std::to_string(1 + x->id % 4), P[(x->id / 4) % 3]};
}
/** What is left of a voice after a radio that small. */
static TapeP tinny(const TapeP& c) { auto o = std::make_shared<Tape>(); o->rate = c->rate; o->x.resize(c->x.size()); Filter hp, lp, pk; hp.tune(Filter::HIGH, 520, c->rate, 2); lp.tune(Filter::LOW, 3000, c->rate, 2); pk.tune(Filter::PEAK, 1500, c->rate, 0.9, 6); for (size_t i = 0; i < c->x.size(); i++) o->x[i] = lp.run(0.42f * std::tanh(4.5f * pk.run(hp.run(c->x[i])))); return o; }
/** The next take of a line, never the same one twice running. */
std::pair<TapeP, std::string> Voices::clip(const std::string& v, const std::string& key) {
	auto V = people.v.find(v); if (V == people.v.end()) return {}; auto L = V->second.find(key); if (L == V->second.end() || L->second.empty()) return {}; const std::string id = v + "." + key; Clips& B = bags[id];
	if (B.bag.empty()) { for (size_t i = 0; i < L->second.size(); i++) B.bag.push_back((int)i); for (size_t i = B.bag.size() - 1; i > 0; i--) std::swap(B.bag[i], B.bag[(size_t)(a.luck.next() * (double)(i + 1))]); if (B.bag.size() > 1 && B.bag.back() == B.last) std::swap(B.bag.front(), B.bag.back()); }
	const int i = B.bag.back(); B.bag.pop_back(); B.last = i; const Bank::Take& t = L->second[(size_t)i]; const std::string k = id + std::to_string(i); TapeP c; for (size_t n = 0; n < cache.size(); n++) if (cache[n].first == k) { c = cache[n].second; cache.erase(cache.begin() + (std::ptrdiff_t)n); break; } if (!c) c = people.clip(t); cache.push_back({k, c}); if (cache.size() > 90) cache.erase(cache.begin());
	return {c, t.text >= 0 && (size_t)t.text < people.en.size() ? people.en[(size_t)t.text] : std::string()};
}
bool Voices::there(Person* x) const { if (!x || x == (Person*)g.me) return true; for (Person* p : g.crowd) if (p == x) return true; return false; }
bool Voices::busy(Person* x, int rank) { auto m = mouths.find(x); return m != mouths.end() && m->second.end > a.desk.time() && m->second.rank >= rank; }
double Voices::say(Person* x, const std::vector<std::string>& L, const SayO& o) {
	if (L.empty() || people.v.empty() || !a.desk.running()) return 0; const bool me = x && x == (Person*)g.me, disp = !x, ours = x && x->team == "blue"; const bool sub = o.sub >= 0 ? o.sub > 0 : me || disp || ours; const std::string name = me ? "You" : disp ? "Dispatch" : x->name; const double now = a.desk.time(); const How H = how(L[0]); const int rank = o.rank >= 0 ? o.rank : H.rank; if (busy(x, rank)) return 0;
	static const std::vector<std::string> ONCE = {"hear", "near", "curse", "contact", "angry", "back", "police", "ready", "lost", "load"}; if (std::find(ONCE.begin(), ONCE.end(), L[0]) != ONCE.end()) { const std::string e = (x ? x->team : "x") + L[0]; auto i = said.find(e); if (i != said.end() && now - i->second < 2.6) return 0; said[e] = now; } // nobody says what somebody next to them has just said
	const auto [v, pitch] = of(x); std::vector<std::pair<TapeP, std::string>> C; for (auto& k : L) { auto c = clip(v, k); if (c.first) C.push_back(std::move(c)); } if (C.empty()) return 0; quiet(x); std::string text; for (auto& c : C) if (!c.second.empty()) text += (text.empty() ? "" : " ") + c.second;
	const bool mine = me || (x && g.match && g.match->watch && g.match->watch->who == x && g.me->dead); Heard h; if (!mine && !disp) h = a.hear(x->mouth()); const bool loud = H.kind == 'y' || H.kind == 'p', talks = H.kind == 'y' || H.kind == 't' || H.kind == 'o';
	bool radio = disp || (o.radio < 0 ? !mine && ours && !(h.vis ? h.d < 13 : h.d < 5.5) && talks : o.radio > 0 && !mine); if (radio && now < airT) { if (disp) return 0; radio = false; } // somebody is on the channel already
	Mouth M; M.rank = rank; M.radio = radio; M.how = H; M.loud = o.loud; M.natural = !mine && !disp; const double rate = pitch * r(0.985, 1.015); double t = now + o.delay + (radio ? 0.16 : 0.01); Desk::Speech S; S.radio = radio; S.own = mine; S.other = M.natural; S.loud = mine ? loud : H.kind == 'y'; S.k = H.loud * o.loud; S.room = H.room;
	for (size_t i = 0; i < C.size(); i++) { Desk::Shot q; q.clip = C[i].first; q.start = t; q.rate = rate; S.takes.push_back(q); t += C[i].first->len() / rate + (i + 1 < C.size() ? r(-0.04, 0.10) : 0); } M.end = t; if (M.natural) place(M, *x, h, &S); M.id = a.desk.speak(std::move(S)); mouths[x] = M;
	if (radio) key(now + o.delay, t, disp ? 0 : sat(h.d / 60)); if (mine && me && H.kind == 'y' && ch(0.7)) a.play("inhale", snd(0.32, 0.02, 1.3, t - now + 0.06)); if (!me && x && H.kind == 'y' && g.match && g.match->phase == Match::LIVE) g.noise(x->pos, 14, "step", x); // the others have ears too
	if (o.set && o.set != x && !o.set->player && o.set->flesh()) { // the same words again, out of a speaker the size of a coin, from the floor
		const V3 at = o.set->flesh()->mid; const Heard b = a.hear(at); const Sound::Seen w = a.spot(b, 0.9, 3800); if (b.d < 20 && w.near_ > 0.01) { a.play("key", {.gain = 0.5, .pos = at, .wet = 0.5, .delay = o.delay}); double u = now + o.delay + 0.20; for (auto& c : C) { Desk::Shot q; q.clip = tinny(c.first); q.way = Desk::Shot::PLACED; q.start = u; q.rate = rate; q.gain = 1.25; q.seat = {b.p, w.near_ * (1 - 0.32 * w.back), w.top, b.d > 0.7 ? w.pan : 0, 0}; q.panTo = q.seat.pan; q.wet = 0.35 * w.near_; a.desk.play(std::move(q)); u += c.first->len() / rate; } a.play("tail", {.gain = 0.45, .pos = at, .wet = 0.5, .delay = u - now + 0.05}); } }
	if (sub && !text.empty()) g.caption(name, text, std::max(1.5, t - now + 0.5)); return t - now;
}
/** Where they are now, which way they face, and what stands in between. */
void Voices::place(Mouth& M, Person& x, const Heard& h, Desk::Speech* fresh) {
	const auto S = a.spot(h, M.how.carry); const V3 e = a.ear; const double away = h.vis ? sat(0.5 - 0.5 * ((e.x - x.eye.x) * std::sin(x.lookYaw) + (e.z - x.eye.z) * std::cos(x.lookYaw)) / (h.d > 0 ? h.d : 1)) : 0.45, k = M.how.loud * M.loud;
	const Seat s{h.p, k * S.near_ * (1 - 0.32 * S.back) * (1 - 0.45 * away), S.top, S.pan, k * M.how.room * 0.4 * std::pow(S.near_, 0.3) * (h.vis ? 1 : 0.8)}; const double face = lerp(6800, 1900, std::pow(away, 1.3)); if (fresh) { fresh->seat = s; fresh->face = face; } else a.desk.move(M.id, s, face);
}
void Voices::squelch(const char* n, double t, double gain) { Desk::Shot q; q.clip = a.take(n); if (!q.clip) return; q.way = Desk::Shot::SPEAKER; q.start = std::max(t, a.desk.time()); q.gain = gain; q.rate = r(0.94, 1.06); a.desk.play(std::move(q)); }
/** Key down, a voice that comes in a moment too late, key up. It breaks up now and then. */
void Voices::key(double t, double end, double far_) {
	airT = end + 0.35; squelch("key", t, 0.8); squelch("tail", end + 0.10, 0.7); std::vector<Steps::At> B{{t, 0}, {t + (ch(0.3) ? 0.24 : 0.12), 1}}; for (double u = t + 0.4; u < end; u += r(0.25, 1.1)) if (ch(0.12 + far_ * 0.5)) { B.push_back({u, r(0.05, 0.4)}); B.push_back({u + r(0.02, 0.07), 1}); } a.desk.key(t, lerp(0.10, 0.30, far_), end, std::move(B));
}
/** Stops them in the middle of a word. On the radio, the open channel goes on for a moment. */
void Voices::quiet(Person* x, double fade) { auto i = mouths.find(x); if (i == mouths.end()) return; const Mouth M = i->second; mouths.erase(i); const double t = a.desk.time(); if (M.end <= t) return; a.desk.hush(M.id, fade); if (M.radio) { const double end = t + r(0.25, 0.6); a.desk.unkey(t, end); squelch("tail", end, 0.7); airT = end + 0.3; } }
/** A shot next to whoever is transmitting goes out over the air as well. */
void Voices::shot(const V3& pos) { const double t = a.desk.time(); if (t > airT) return; for (auto& [x, M] : mouths) if (M.radio && x && M.end > t && there(x)) { const double d = hypot2(x->pos.x - pos.x, x->pos.z - pos.z); if (d < 26) { Desk::Shot q; q.clip = a.take("shotFar"); q.way = Desk::Shot::RADIO; q.gain = clamp(1.7 - d / 18, 0.2, 1.5); q.start = t + d / 343; a.desk.play(std::move(q)); } return; } }
void Voices::clear() { std::vector<Person*> L; for (auto& m : mouths) L.push_back(m.first); for (Person* x : L) quiet(x); chatT = r(20, 45); }
/** After a hit that did not kill: the noise first, the words a moment later. */
void Voices::hit(Person& x, bool leg) { say(&x, {"ouch"}, SayO{4}); if (ch(0.6)) { Person* p = &x; g.later(r(0.7, 1.4), [this, p, leg] { if (!there(p) || p->dead || p->down) return; const auto v = people.v.find(of(p).first); say(p, {leg && ch(0.6) && v != people.v.end() && v->second.count("leg") ? "leg" : "hurt"}, SayO{3}); }); } }
/** Somebody goes down. A head shot is only silence. */
void Voices::fall(Person& x, bool head) {
	quiet(&x, 0.012); if (head) return; const bool me = &x == (Person*)g.me; say(&x, {me ? any({"ouch", "gasp"}) : any({"ouch", "gasp", "scream", "cry", "ouch"})}, SayO{5}); if (!me && ch(0.5)) return; // and for some it is not over at once
	std::vector<std::string> L = {"groan", "wheeze"}; if (!me) switch ((int)(a.luck.next() * 5)) { case 1: L = {"moan", "help"}; break; case 2: L = {"moan", "moan"}; break; case 3: L = {"groan"}; break; case 4: L = {"wheeze", "moan"}; break; default: break; }
	double t = r(1.3, 2.4), k = 0.8; const int round = g.round(); Person* p = &x; for (auto& key_ : L) { g.later(t, [this, p, key_, k, round] { if (!there(p) || p->retired || g.round() != round) return; SayO o; o.rank = 5; o.loud = k; o.radio = 0; say(p, {key_}, o); }); t += r(1.7, 3.2); k *= 0.62; }
}
void Voices::update(double dt) {
	if (title || !a.desk.running()) return; const double t = a.desk.time(); for (auto i = mouths.begin(); i != mouths.end();) {
		Mouth& M = i->second; Person* x = i->first; if (M.end < t) { i = mouths.erase(i); continue; } if (!there(x)) { a.desk.hush(M.id, 0.025); i = mouths.erase(i); continue; } // every step goes through the voice of someone who runs
		if (x) { const double sp = x->speed; if (sp > 1.6) { M.phase += dt * (1.5 + sp * 0.45) * 6.283; a.desk.jog(M.id, 1 - clamp((sp - 1.4) * 0.17, 0, 0.32) * (0.5 + 0.5 * std::sin(M.phase))); } if (M.natural && (M.wait -= dt) < 0) { M.wait = 0.05; place(M, *x, a.hear(x->mouth()), nullptr); } } ++i; }
	if ((checkT -= dt) > 0) return; checkT = 0.5; const V3 e = a.ear; for (Person* x : g.crowd) {
		if (x->down || x->dead || x->waiting || busy(x, 0) || hypot2(x->pos.x - e.x, x->pos.z - e.z) > 9) continue; const double hurt = x->hurts.most(); SayO o; o.rank = 0; if (x->exert > 0.62 && ch(0.5)) say(x, {"pant"}, o); else if (hurt > 0.4 && ch(0.16)) { o.loud = 0.7; say(x, {any({"wheeze", "wheeze", "groan"})}, o); } else if (ch(0.008)) { o.loud = 0.8; say(x, {any({"cough", "throat", "phew"})}, o); } }
	if ((chatT -= 0.5) < 0) { chatT = r(45, 95); SayO o; o.sub = 0; if (g.me && g.me->sinceDanger > 7 && t > airT && !(g.match && g.match->watch)) say(nullptr, {"chat"}, o); } // other people's business on the same channel, when it is quiet
}
} // namespace hw
