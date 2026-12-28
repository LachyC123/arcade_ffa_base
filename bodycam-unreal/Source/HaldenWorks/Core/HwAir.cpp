#include "HwAir.h"
namespace hw {
static const V3 DOWN(0, -1, 0), ZZ(0, 0, 1);
static bool any(const std::string& s, std::initializer_list<const char*> words) { for (const char* w : words) if (s.find(w) != std::string::npos) return true; return false; }
static V3 jitter(double a, double b, double c, double d, double e, double f) { const double x = rand(a, b), y = rand(c, d), z = rand(e, f); return {x, y, z}; }
static int whole(double x) { return (int)x; }

Air::Air() {
	const double L[7][4] = {{1.4, 3.6, 7.6, 2.3}, {15.0, 1.4, 7.6, 1.6}, {5.6, 16.7, 7.6, 3.1}, {12.2, 15.8, 7.6, 1.1}, {17.5, 3.6, 7.6, 4.0}, {17.3, 40.5, 4.6, 2.0}, {7.0, 37.5, 3.0, 1.4}};
	for (auto& l : L) { const double t = rand(0, l[3]), tone = rand(0.8, 1.25); leaks.push_back({l[0], -l[1], l[2], l[3], t, tone}); }
	for (Flash& f : flashes) f.m[0].axial = true; clearBlood();
}

Air::Bit& Air::spawn(Bit* pool, int n, int& i, const V3& p, const V3& v, double spin, double s) {
	Bit& o = pool[i++ % n]; o.on = o.used = true; o.shell = false; o.big = BRASS; o.p = p; o.v = v; { const double a = rand(-1, 1), b = rand(-1, 1), c = rand(-1, 1), d = rand(-1, 1); o.q = Q4(a, b, c, d).norm(); } o.w = jitter(-spin, spin, -spin, spin, -spin, spin); o.rest = o.hits = 0; o.s = s; return o;
}
Puff& Air::puff(const V3& p, const V3& v, const PuffO& o) {
	Puff& f = puffs[pi++ % PUFFS]; f.life = f.max = o.life; f.size = o.size; f.grow = o.grow; f.a = o.a; f.drag = o.drag; f.lift = o.lift; f.rot = rand(6.28); f.rv = rand(-0.7, 0.7); f.seed = rnd(); f.p = p; f.v = v; f.tint = o.c; f.hot = false;
	V3 c = lightAt(p) * 1.15 + V3(o.glow, o.glow, o.glow); f.c = {c.x * o.c.x, c.y * o.c.y, c.z * o.c.z}; return f;
}

/** What a cartridge throws out of the barrel, next to the pistol's. */
struct Air::Powder { double size, light, speed, reach, below; int gas, haze, shakes; double thick = 1, dark = 1; };
double Air::muzzle(const V3& p, const Q4& q, bool own) { return burn(p, q, own, {1, 1, 1, 1, 1.1, 6, 1, 1}); }
/** The rifle burns eight times as much. A long barrel eats most of the flame; what it cannot eat is air: a shove that lifts the dust two metres away, and a cloud that hangs in front of the shooter. */
double Air::blaze(const V3& p, const Q4& q, bool own) { return burn(p, q, own, {1.32, 1.30, 1.55, 1.75, 1.8, 15, 4, 3}); }
/** The shotgun: two grams of slow powder behind a wide open pipe. A round, dirty ball of fire rather than a star, and more smoke than anything else in the building: grey, with bits of burnt plastic in it, and it stays in front of the lens. */
double Air::boom(const V3& p, const Q4& q, bool own) {
	const double k = burn(p, q, own, {1.52, 1.42, 1.30, 1.70, 1.7, 19, 5, 3, 1.25, 0.55}); const V3 dir = q * V3(1, 0, 0); for (int i = whole(rand(5, 12)); i > 0; i--) { V3 v = dir * rand(3, 11); v.add(jitter(-1.8, 1.8, -1.2, 2.2, -1.8, 1.8)); bit({p.with(dir, 0.05), v, 26, rand(0.10, 0.32)}); } return k;
}
double Air::burn(const V3& pos, const Q4& q, bool own, const Powder& w) {
	const V3 dir = q * V3(1, 0, 0); if (g && pos.y < w.below) g->host.gust(pos.with(dir, 0.5 * w.reach), 1.1 * w.reach, 1.2 * w.speed);
	// The burn lasts a millisecond or two, but a small sensor soaks it up for as long as its shutter is open.
	// Mostly it catches a short ragged burst, once in a while the whole ball of gas, and now and then it falls between two pictures.
	const bool seen = rnd() < 0.90; const double gentle = soft ? 0.12 : 1, luck = rnd(), big = luck < 0.6 ? rand(0.30, 0.46) : luck < 0.9 ? rand(0.50, 0.72) : rand(0.95, 1.25), power = (seen ? rand(0.75, 1.1) * (0.72 + 0.42 * big) : rand(0.05, 0.2)) * gentle;
	if (seen) {
		Flash* f = &flashes[0]; for (Flash& x : flashes) if (x.t <= 0) { f = &x; break; } const double size = big * (soft ? 0.6 : 1) * w.size, L = rand(0.46, 0.80) * size, B = rand(0.34, 0.56) * size; const bool again = rnd() < 0.15 + big * 0.55; const double out = L * rand(0.55, 0.95); f->t = 0.031; f->k = 1; f->fresh = true;
		for (int i = 0; i < 3; i++) { Flash::Part& o = f->m[i]; const bool far1 = i == 2; o.on = !far1 || again; o.p = pos.with(dir, far1 ? out : 0.012); o.d = dir; o.sx = far1 ? 0 : L; o.sy = far1 ? B * rand(0.8, 1.5) : i ? B : B * 0.7; o.seed = rnd() * 7; o.heat = power * (far1 ? 0.28 : 0.5); }
		for (int i = whole(rand(4, 12)); i > 0; i--) { V3 v = dir * (rand(5, 19) * w.speed); v.add(jitter(-2.6, 2.6, -1.6, 3, -2.6, 2.6)); Puff& s = puff({pos, v, {.size = rand(0.0025, 0.006), .grow = 0, .life = rand(0.02, 0.075), .a = 0.85 * gentle, .drag = 5, .lift = -4}}); s.c = {9, 3.6, 0.9}; s.hot = true; }
		if (own && !soft && rnd() < 0.3 && g) { const double y = rnd(), h = rand(0.45, 0.8); g->pipe.band0 = y - h / 2; g->pipe.band1 = y + h / 2; g->pipe.band = true; }
	}
	double ahead = own ? 0.75 : 0.55; while (ahead > 0.1 && g && !g->world.clear(pos, pos.with(dir, ahead + 0.15))) ahead -= 0.2; lamp = pos.with(dir, std::max(0.03, ahead)); lampK = (own ? 19 : 15) * power * w.light; lt = 0.031; lit = true; burst = lamp; burstK = 0.32 * power * w.light;
	// Gas: a fast jet, then a slow haze that hangs in the light.
	for (int i = 0; i < w.gas; i++) { V3 v = dir * (rand(1.2, 6.5) * w.speed); v.add(jitter(-0.45, 0.45, -0.1, 0.5, -0.45, 0.45)); puff({pos, v, {.size = rand(0.03, 0.08), .grow = rand(0.34, 0.9), .life = rand(0.5, 1.6), .a = rand(0.05, 0.13) * w.thick, .c = {0.66 * w.dark, 0.65 * w.dark, 0.64 * w.dark}, .drag = 6, .lift = 0.16, .glow = 0.004}}); }
	for (int i = 0; i < w.haze; i++) { const double a = rand(-0.1, 0.1), b = rand(-0.1, 0.1); puff({pos.with(dir, 0.25 + 0.28 * i), {a, 0.1, b}, {.size = 0.12, .grow = rand(0.9, 1.5), .life = rand(2.2, 3.8), .a = rand(0.018, 0.042) * w.thick, .c = {0.7 * w.dark, 0.69 * w.dark, 0.68 * w.dark}, .drag = 1.5, .lift = 0.05, .glow = 0.003}}); }
	bl = (bl + 1) % BLASTS; shoves[bl].p = pos; shoves[bl].t = 0; shoves[bl].d = dir; shoves[bl].k = rand(0.8, 1.15) * w.speed;
	kickUp(pos, dir, w.reach); if (own) for (int i = 0; i < w.shakes; i++) shaken(pos); return power * (0.55 + 0.5 * big);
}
/** Whatever lies within about a metre of the muzzle gives up its loose dust. The next shot over the same spot finds less of it. */
void Air::kickUp(const V3& pos, const V3& dir, double far1) {
	const V3 s = normV({-dir.z, 0, dir.x}), L[5] = {{0, -1, 0}, dir, normV(V3(0, -0.8, 0) + dir), normV(s.with(dir, 0.5)), normV((-s).with(dir, 0.5))};
	for (const V3& v : L) {
		const Hit H = ray(pos, v, 1.1 * far1); if (!H.yes) continue; const V3 n = H.n; const bool floor = n.y > 0.7 && H.p.y < 0.06; const double close = std::pow(1 - H.t / (1.15 * far1), 1.3); if (floor && g->world.wetAt(H.p) > 0.3) { ripple(H.p.x, H.p.z, 0.7 * close); continue; }
		Swept* spot = nullptr; for (Swept& x : swept) if (x.p.dist2(H.p) < 0.2) { spot = &x; break; } const double k = close * (spot ? spot->k : 1); if (spot) spot->k = std::max(0.12, spot->k * 0.72); else { swept.push_back({H.p, 0.72}); if (swept.size() > 40) swept.erase(swept.begin()); } if (k < 0.08) continue;
		const V3 along = dir.with(n, -dir.dot(n)); V3 o(-n.z, 0, n.x); if (o.len2() < 0.01) o.set(1, 0, 0); o.norm(); const V3 o2 = n.cross(o), c = n.y > 0.7 ? V3(0.44, 0.42, 0.38) : V3(0.52, 0.49, 0.44);
		for (int i = whole(2 + k * 6); i > 0; i--) { const double an = rand(6.283); const V3 out = (o * std::cos(an)).addK(o2, std::sin(an)); const V3 at = H.p.with(n, 0.025).addK(out, rand(0.04, 0.2)); V3 w = out * rand(0.8, 3.2); w.addK(along, rand(0.2, 2.4)); w.addK(n, rand(0.03, 0.35)); w.mul(0.45 + k); puff({at, w, {.size = rand(0.025, 0.06), .grow = rand(0.22, 0.6), .life = rand(0.7, 2.1), .a = rand(0.05, 0.13) * (0.35 + k), .c = c, .drag = 3.4, .lift = n.y > 0.7 ? 0.02 : -0.05}}); }
		for (int i = whole(k * 4); i > 0; i--) { V3 w = jitter(-1, 1, 0.1, 0.9, -1, 1); w.mul(0.5 + k).addK(n, 0.3); bit({H.p.with(n, 0.012), w, 14, rand(0.12, 0.35)}); }
	}
}
/** The blast loosens what an empty building has been collecting: dust off the floor, grit from overhead. */
void Air::shaken(const V3& pos) {
	if (rnd() > 0.45) return; const double an = rand(6.283), d = rand(0.4, 2.6); const Hit H = ray({pos.x + std::cos(an) * d, pos.y, pos.z + std::sin(an) * d}, UP, 7); if (!H.yes) return; V3 p = H.p; p.y -= 0.04;
	for (int i = 0; i < 3; i++) { const double a = rand(-0.12, 0.12), b = -rand(0, 0.1), c = rand(-0.12, 0.12); const V3 v = jitter(-0.05, 0.05, -0.7, -0.2, -0.05, 0.05); puff({p + V3(a, b, c), v, {.size = rand(0.03, 0.06), .grow = rand(0.16, 0.34), .life = rand(1.2, 2.4), .a = rand(0.08, 0.17), .drag = 1.1, .lift = -0.8}}); } for (int i = whole(rand(1, 4)); i > 0; i--) { const double a = rand(-0.2, 0.2), b = rand(-0.2, 0.2); bit({p, {a, -0.2, b}, 12, rand(0.2, 0.7)}); }
}
/** Thin smoke curling off a hot barrel. */
void Air::wisp(const V3& p, double k) { const V3 v = jitter(-0.03, 0.03, 0.10, 0.22, -0.03, 0.03); puff({p, v, {.size = 0.012, .grow = rand(0.06, 0.14), .life = rand(0.6, 1.3), .a = 0.10 + 0.12 * k, .c = {0.85, 0.85, 0.88}, .drag = 0.8, .lift = 0.12, .glow = 0.01}}); }
void Air::casing(const V3& p, const V3& dir, const V3& vel) { V3 v = dir * rand(1.7, 2.7); v.y += rand(0.9, 1.7); v.add(vel); spawn(shells, SHELLS, si, p, v, 34, 1).shell = true; }
/** A case as long as a finger, out of the side when the bolt comes back. It turns over once or twice on the way down and rings like a small bell. */
void Air::shell(const V3& p, const V3& go, const V3& vel, const Q4& q) { V3 v = go; v.add(vel); Bit& o = spawn(shells, SHELLS, si, p, v, 5, 1); o.shell = true; o.big = LARGE; o.q = q; o.w.y -= rand(7, 15); }
/** A hull: thirteen grams of plastic with a brass foot. It tumbles end over end, smokes a little, and lands with a hollow tock. */
void Air::hull(const V3& p, const V3& go, const V3& vel, const Q4& q) { V3 v = go; v.add(vel); Bit& o = spawn(shells, SHELLS, si, p, v, 6, 1); o.shell = true; o.big = HULL; o.q = q; o.w.add(q * V3(0, -rand(6, 14), rand(-9, 9))); }
/** The cup the pellets sat in. It opens like a flower as soon as it is out and has no speed left after a dozen metres. */
void Air::wad(const V3& p, const V3& dir, const V3& vel) { V3 v = dir * rand(20, 34); v.add(jitter(-1.2, 1.2, -0.6, 1.4, -1.2, 1.2)); v.add(vel); Bit& o = spawn(shells, SHELLS, si, p.with(dir, 0.3), v, 30, 1); o.shell = true; o.big = WAD; }
/** One load in the building: a cluster of small holes, a cloud, and everything that was loose there on its way back across the room. Close enough together they tear one ragged crater. */
void Air::pepper(const std::vector<Hit>& hits, const V3& dir, const V3* cam) {
	if (hits.empty()) return; V3 mid; for (const Hit& h : hits) mid.add(h.p); mid.mul(1.0 / hits.size()); double wide = 0; for (const Hit& h : hits) wide += h.p.dist(mid); wide /= hits.size(); const bool tight = wide < 0.022 && hits.size() > 4; bool sung[2] = {}; int k = 0;
	for (const Hit& hit : hits) {
		const V3 n = hit.n, p = hit.p; const std::string& kind = hit.surface; const bool metal = any(kind, {"metal", "steel", "pipe", "rust", "beam", "iron", "cable", "prop", "shutter", "mach", "cab", "radi", "sheet", "plate", "frame", "fixture"}), wood = any(kind, {"wood", "skirt"}), red = !metal && any(kind, {"brick"}); const V3 c = metal ? V3(0.5, 0.46, 0.42) : wood ? V3(0.62, 0.50, 0.36) : red ? V3(0.74, 0.56, 0.47) : V3(0.72, 0.68, 0.61);
		if (kind != "prop" && !hit.loose) { Hole& H = peas[peasN++ % PEAS]; H.on = true; H.door = -1; H.q = Q4::between(ZZ, n) * Q4::axis(ZZ, rand(6.28)); H.p = p.with(n, 0.002 + 0.0003 * (k % 4)); H.s = (metal ? rand(0.036, 0.050) : wood ? rand(0.040, 0.058) : rand(0.052, 0.092)) * (tight ? 1.35 : 1); H.in = metal ? 1 : wood ? 2 : red ? 3 : 0; }
		if (metal) for (int i = whole(rand(3, 8)); i > 0; i--) { const double s = rand(1.5, 9); V3 v = (n * (s * 0.7)).addK(dir, -s * 0.15); v.add(jitter(-0.7, 0.7, -0.3, 0.8, -0.7, 0.7).mul(s)); Puff& o = puff({p.with(n, 0.01), v, {.size = rand(0.003, 0.007), .grow = 0, .life = rand(0.06, 0.36), .a = 0.9, .drag = 1.2, .lift = -9.8}}); o.c = {11, 5.2, 1.5}; o.hot = true; }
		for (int i = 0; i < (metal ? 1 : 2); i++) { V3 v = n * rand(0.6, 7.5); v.addK(dir, rand(0, 1.6) * (1 + dir.dot(n))); v.add(jitter(-1, 1, -0.6, 1, -1, 1)); puff({p.with(n, 0.03), v, {.size = rand(0.03, 0.08), .grow = rand(0.22, 0.85), .life = rand(0.5, 2.0), .a = rand(0.09, 0.24), .c = c * 0.86, .drag = 5.5, .lift = -0.16}}); }
		for (int i = 0; i < (metal ? 1 : 4); i++) { V3 v = n * rand(0.8, 5.5); v.add(jitter(-1.9, 1.9, -0.4, 2.6, -1.9, 1.9)); bit({p.with(n, 0.02), v, 26, rand(0.3, tight ? 1.9 : 1.3)}); }
		if (!metal && !wood && p.y > 1.2 && std::abs(n.y) < 0.5 && k % 3 == 0) for (int i = 0; i < 3; i++) { V3 v = jitter(-0.12, 0.12, -0.4, 0, -0.12, 0.12); v.addK(n, 0.1); puff({p.with(n, 0.04), v, {.size = rand(0.02, 0.05), .grow = rand(0.2, 0.5), .life = rand(0.9, 2.1), .a = rand(0.12, 0.28), .c = c, .drag = 1.2, .lift = -1.6}}); }
		Audio& A = g->audio; if (!sung[metal]) { sung[metal] = true; A.play(metal ? "metalhit" : "concrete", {.gain = metal ? 0.9 : 1.15, .pos = p, .wet = 0.9, .rate = rand(0.80, 0.90), .carry = 1.2}); if (!metal && !wood) A.play("settle", {.gain = rand(0.35, 0.55), .pos = V3(p.x, 0.1, p.z), .wet = 0.5, .delay = rand(0.16, 0.34), .rate = rand(0.9, 1.1)}); } else if (k < 6) A.play(metal ? "metalhit" : "concrete", {.gain = rand(0.18, 0.34), .pos = p, .wet = 0.8, .delay = rand(0.002, 0.030), .rate = rand(1.05, 1.35)}); if (metal && chance(0.16)) A.play("rico", {.gain = 0.45, .pos = p, .wet = 0.9, .rate = rand(1.0, 1.25), .carry = 1.3}); k++;
	}
	if (!cam) return; const Hit& H = hits[0]; const double close = clamp(1 - cam->dist(mid) / 4.8, 0, 1); if (close <= 0) return; const V3 n = H.n, to = normV(*cam - mid); if (to.dot(n) < 0) return; // the same slap of dust over the camera that a bullet gives, and more of it
	for (int i = 0; i < 3 + close * 6; i++) { V3 v = n * rand(0.8, 3.2); v.addK(to, rand(0.3, 4)); v.add(jitter(-1.8, 1.8, -0.4, 1, -1.8, 1.8)); puff({mid.with(n, 0.05), v, {.size = rand(0.04, 0.11), .grow = rand(0.35, 1.05), .life = rand(0.7, 2.2), .a = rand(0.05, 0.14), .c = {0.58, 0.55, 0.49}, .drag = 3.2, .lift = -0.12}}); } for (int i = 0; i < 4 + close * 12; i++) { V3 v = to * rand(1.5, 7); v.add(jitter(-1.6, 1.6, -0.2, 2.4, -1.6, 1.6)); bit({mid.with(n, 0.03), v, 26, rand(0.3, 1.4)}); } g->audio.play("chips", {.gain = 0.45 + close * 0.6, .pos = mid, .wet = 0.5, .delay = 0.04});
}

/** What a rifle does to a wall on top of that: a deeper hole, a fist of dust and pieces that fly across the room. */
void Air::crush(const Hit& hit, const V3& dir) {
	const V3 n = hit.n, p = hit.p; const std::string& kind = hit.surface; const bool metal = any(kind, {"metal", "steel", "pipe", "rust", "beam", "iron", "cable", "prop", "shutter", "mach", "cab", "radi", "sheet", "plate", "frame", "fixture"}), wood = any(kind, {"wood", "skirt"}); if (kind != "prop" && !hit.loose && holesN > 0) { Hole& H = holes[(holesN - 1) % HOLES]; H.s *= metal ? 1.15 : 1.75; }
	const V3 c = metal ? V3(0.5, 0.46, 0.42) : wood ? V3(0.62, 0.50, 0.36) : any(kind, {"brick"}) ? V3(0.74, 0.56, 0.47) : V3(0.72, 0.68, 0.61);
	if (metal) { for (int i = whole(rand(8, 20)); i > 0; i--) { const double s = rand(3, 13); V3 v = (n * (s * 0.7)).addK(dir, -s * 0.10); v.add(jitter(-0.6, 0.6, -0.3, 0.8, -0.6, 0.6).mul(s)); Puff& o = puff({p.with(n, 0.01), v, {.size = rand(0.004, 0.009), .grow = 0, .life = rand(0.08, 0.45), .a = 0.95, .drag = 1.1, .lift = -9.8}}); o.c = {13, 6.5, 2}; o.hot = true; } return; }
	for (int i = 0; i < 7; i++) { V3 v = n * rand(1.5, 9); v.add(jitter(-1.3, 1.3, -0.8, 1.3, -1.3, 1.3)); puff({p.with(n, 0.04), v, {.size = rand(0.05, 0.14), .grow = rand(0.7, 1.9), .life = rand(0.9, 3.4), .a = rand(0.22, 0.48), .c = c, .drag = 5, .lift = -0.08}}); }
	for (int i = 0; i < 14; i++) { V3 v = n * rand(1.5, 7.5); v.add(jitter(-2.4, 2.4, -0.6, 3, -2.4, 2.4)); bit({p.with(n, 0.02), v, 30, rand(0.5, 2.3)}); }
}
void Air::impact(const Hit& hit, const V3& dir, const V3* cam) {
	const V3 n = hit.n, p = hit.p; const std::string& kind = hit.surface; const bool soft1 = hit.loose && any(kind, {"card", "plastic", "rubber"}), metal = any(kind, {"metal", "steel", "pipe", "rust", "beam", "iron", "cable", "prop", "shutter", "mach", "cab", "radi", "sheet", "plate", "frame", "fixture"}); // from "shutter" on the web game takes them for concrete
	if (kind != "prop" && !hit.loose) { Hole& H = holes[holesN++ % HOLES]; H.on = true; H.q = Q4::between(ZZ, n) * Q4::axis(ZZ, rand(6.28)); H.p = p.with(n, 0.002); H.s = rand(0.09, 0.15); H.in = metal ? 1 : any(kind, {"wood", "skirt"}) ? 2 : any(kind, {"brick"}) ? 3 : 0; }
	const bool red = !metal && any(kind, {"brick"}), wood = any(kind, {"wood", "skirt"}); const V3 c = metal ? V3(0.5, 0.46, 0.42) : soft1 ? (any(kind, {"card"}) ? V3(0.60, 0.50, 0.38) : V3(0.62, 0.62, 0.62)) : wood ? V3(0.62, 0.50, 0.36) : red ? V3(0.74, 0.56, 0.47) : V3(0.72, 0.68, 0.61);
	if (metal) for (int i = whole(rand(5, 15)); i > 0; i--) { const double s = rand(1.5, 8); V3 v = (n * (s * 0.7)).addK(dir, -s * 0.15); v.add(jitter(-0.6, 0.6, -0.3, 0.8, -0.6, 0.6).mul(s)); Puff& o = puff({p.with(n, 0.01), v, {.size = rand(0.004, 0.008), .grow = 0, .life = rand(0.06, 0.34), .a = 0.9, .drag = 1.2, .lift = -9.8}}); o.c = {11, 5.2, 1.5}; o.hot = true; }
	if (soft1) {
		for (int i = 0; i < 3; i++) { V3 v = n * rand(0.4, 1.6); v.add(jitter(-0.4, 0.4, -0.2, 0.5, -0.4, 0.4)); puff({p.with(n, 0.02), v, {.size = rand(0.02, 0.05), .grow = rand(0.2, 0.5), .life = rand(0.4, 1.1), .a = rand(0.15, 0.35), .c = c, .drag = 4}}); }
		for (int i = 0; i < 4; i++) { V3 v = n * rand(0.5, 2); v.add(jitter(-1, 1, 0, 1.4, -1, 1)); bit({p.with(n, 0.02), v, 24, rand(0.3, 0.8)}); } return;
	}
	if (p.y > 1.2 && !metal && !wood && std::abs(n.y) < 0.5) for (int i = 0; i < 5; i++) { V3 v = jitter(-0.1, 0.1, -0.3, 0, -0.1, 0.1); v.addK(n, 0.1); puff({p.with(n, 0.04), v, {.size = rand(0.02, 0.05), .grow = rand(0.15, 0.4), .life = rand(0.9, 1.9), .a = rand(0.12, 0.28), .c = c, .drag = 1.2, .lift = -1.6}}); } // loosened plaster runs down the wall
	for (int i = 0; i < (metal ? 3 : 8); i++) { V3 v = n * rand(0.5, 6.5); v.addK(dir, rand(0, 1.6) * (1 + dir.dot(n))); v.add(jitter(-1, 1, -0.6, 1, -1, 1)); puff({p.with(n, 0.03), v, {.size = rand(0.03, 0.10), .grow = rand(0.35, 1.3), .life = rand(0.5, 2.4), .a = rand(0.22, 0.52), .c = c, .drag = 6, .lift = -0.10}}); }
	for (int i = 0; i < (metal ? 3 : 9); i++) { V3 v = n * rand(0.8, 4); v.add(jitter(-1.6, 1.6, -0.4, 2.2, -1.6, 1.6)); bit({p.with(n, 0.02), v, 24, rand(0.4, 1.7)}); }
	Audio& A = g->audio; A.play(metal ? "metalhit" : "concrete", {.gain = metal ? 0.62 : 0.78, .pos = p, .wet = 0.8}); if (!metal && !wood && rnd() < 0.5) A.play("settle", {.gain = rand(0.12, 0.3), .pos = V3(p.x, 0.1, p.z), .wet = 0.4, .delay = rand(0.12, 0.3), .rate = rand(0.9, 1.15)}); if (metal && rnd() < 0.3) A.play("rico", {.gain = 0.5, .pos = p, .wet = 0.9, .carry = 1.3});
	if (!cam) return; const double close = clamp(1 - cam->dist(p) / 4.5, 0, 1); if (close <= 0) return;
	// Close by: a slap of dust that rolls over the camera, chips that rattle down, grit on the glass.
	const V3 to = normV(*cam - p); if (to.dot(n) < 0) return;
	for (int i = 0; i < 4 + close * 9; i++) { V3 v = n * rand(0.6, 2.6); v.addK(to, rand(0.3, 3.4)); v.add(jitter(-1.5, 1.5, -0.4, 0.8, -1.5, 1.5)); puff({p.with(n, 0.05), v, {.size = rand(0.04, 0.12), .grow = rand(0.4, 1.4), .life = rand(0.7, 2.4), .a = rand(0.10, 0.27) * (metal ? 0.4 : 1), .c = c, .drag = 3.2, .lift = -0.08}}); }
	for (int i = 0; i < 3 + close * 9; i++) { V3 v = to * rand(1.5, 6); v.add(jitter(-1.4, 1.4, -0.2, 2.2, -1.4, 1.4)); bit({p.with(n, 0.03), v, 26, rand(0.3, 1.3)}); }
	if (!metal) A.play("chips", {.gain = 0.35 + close * 0.5, .pos = p, .wet = 0.5, .delay = 0.05});
}
void Air::doorHole(int door, double u, double h, int side, double size, double roll, bool small) { Hole& H = small ? peas[peasN++ % PEAS] : indoor[indoorN++ % INDOOR]; H.on = true; H.door = door; H.in = 1; H.p = {u, h, (double)side}; H.q = Q4::between(ZZ, {0, 0, (double)-side}) * Q4::axis(ZZ, roll); H.s = size; }

/** A ring runs out over standing water. The oldest of eight makes room for it. */
void Air::ripple(double x, double z, double k) { Ring* o = &rings[0]; for (Ring& r : rings) { if (r.t < 0) { o = &r; break; } if (r.t * 4 - r.k > o->t * 4 - o->k) o = &r; } *o = {x, -z, 0, k}; }
/** Rain is still finding its way through the roof. A drop hangs, falls, and lands in the same puddle every time. */
void Air::water(double dt) {
	const V3& eye = g->cam.p; for (Ring& r : rings) if (r.t >= 0 && (r.t += dt) > 3.2) r.t = -1;
	for (Leak& d : leaks) {
		if ((d.t -= dt) > 0) continue; const double h = d.top, away = hypot2(d.x - eye.x, d.z - eye.z);
		if (!d.fall) { d.fall = true; d.t = std::sqrt(2 * h / 9.8); if (away < 13) { Puff& o = puff({{d.x, h, d.z}, {}, {.size = 0.007, .grow = 0, .life = d.t, .a = 0.85, .c = {1.5, 1.5, 1.5}, .drag = 0, .lift = -9.8}}); o.c.add({0.03, 0.03, 0.03}); } continue; }
		d.fall = false; d.t = d.every * rand(0.75, 1.3); if (away > 18) continue; ripple(d.x, d.z, 0.42);
		if (away < 9) for (int i = 0; i < 4; i++) { const V3 v = jitter(-0.35, 0.35, 0.5, 1.2, -0.35, 0.35); puff({{d.x, 0.02, d.z}, v, {.size = 0.006, .grow = 0, .life = rand(0.10, 0.2), .a = 0.7, .c = {1.4, 1.4, 1.4}, .drag = 0.4, .lift = -9.8}}); }
		g->audio.play("drip", {.gain = 0.42, .pos = {d.x, 0.05, d.z}, .wet = 1.2, .rate = d.tone * rand(0.96, 1.05)});
	}
}
/** Between rounds: smoke and blood go, bullet holes and brass stay. */
void Air::tidy() { for (Puff& p : puffs) p.life = 0; clearBlood(); }
/** A device going off: one white frame, then a room full of dust. */
void Air::blast(const V3& p) {
	if (g) { g->host.gust(p, 9, 6); g->host.blast(p); if (g->doors) g->doors->blast(p); }
	lamp = {p.x, 1.1, p.z}; lampK = 900; lt = 0.05; Flash& f = flashes[0]; f.t = 0.05; f.k = 0; for (int i = 0; i < 3; i++) { Flash::Part& o = f.m[i]; o.on = i == 1; o.p = p; o.d = {0, 1, 0}; o.sx = 1.5; o.sy = 4.5; o.seed = rnd() * 7; o.heat = 1.6; }
	for (int i = 0; i < 46; i++) { const double an = rand(6.283), e = rand(0.05, 1), v = rand(3, 15); const V3 at = p + jitter(-0.2, 0.2, 0, 0.3, -0.2, 0.2); puff({at, {std::cos(an) * v * (1 - e * 0.4), e * v * 0.6, std::sin(an) * v * (1 - e * 0.4)}, {.size = rand(0.4, 1.0), .grow = rand(1.4, 3.4), .life = rand(2.6, 6), .a = rand(0.3, 0.6), .c = i % 3 ? V3(0.62, 0.58, 0.52) : V3(0.16, 0.15, 0.14), .drag = 2.8, .lift = 0.18}}); }
	for (int i = 0; i < 70; i++) { const V3 v = jitter(-9, 9, 1, 10, -9, 9); bit({p, v, 30, rand(0.8, 2.6)}); }
}
void Air::hitPuff(const V3& p, const V3& dir) { for (int i = 0; i < 4; i++) { V3 v = dir * rand(-0.6, 1.4); v.add(jitter(-0.4, 0.4, -0.1, 0.4, -0.4, 0.4)); puff({p, v, {.size = rand(0.03, 0.07), .grow = rand(0.25, 0.6), .life = rand(0.3, 0.8), .a = 0.4, .c = {0.45, 0.4, 0.38}, .drag = 5}}); } }
void Air::scuff(const V3& p) { for (int i = 0; i < 2; i++) { const double a = rand(-0.05, 0.05), b = rand(-0.05, 0.05); const V3 v = jitter(-0.3, 0.3, 0.05, 0.25, -0.3, 0.3); puff({p + V3(a, 0.03, b), v, {.size = 0.08, .grow = 0.5, .life = rand(0.6, 1.3), .a = 0.12, .drag = 3}}); } }

/** Brass rings, a hull knocks, and nobody hears a wad. */
void Air::ring(const Bit& o, double hard, double k) { if (o.big == WAD) return; g->audio.play(o.big == HULL ? "hull" : o.big ? "casingBig" : "casing", {.gain = clamp(hard * k, 0.05, 0.6), .pos = o.p, .wet = 0.5}); }
/** Chips and brass: tiny bodies that bounce and come to rest. */
void Air::fly(Bit* pool, int n, double dt) {
	for (int i = 0; i < n; i++) {
		Bit& o = pool[i]; if (!o.on) continue; o.v.y -= 9.8 * dt; if (o.big == WAD) o.v.mul(std::exp(-dt * 0.22 * o.v.len())); const double sp = o.v.len(), go = sp * dt; const Hit H = go > 0.004 && o.p.y > 0.02 ? ray(o.p, o.v * (1 / sp), go + 0.006) : Hit();
		if (H.yes && H.p.y > 0.02) { // a wall, a table, the side of a machine
			const V3 N = H.n; const double hard = -o.v.dot(N); o.p = H.p.with(N, 0.007); if (o.shell && hard > 0.35 && o.hits++ < 5) ring(o, hard, 0.2); o.v.addK(N, hard * (hard > 0.35 ? rand(1.3, 1.46) : 1)).mul(0.75); o.w.mul(0.6); if (N.y > 0.7 && o.v.len2() < 0.05 && ++o.rest > 3) o.on = false;
		} else o.p.addK(o.v, dt);
		const double a = o.w.len(); if (a > 0.01) o.q = Q4::axis(o.w * (1 / a), a * dt) * o.q;
		if (o.p.y < 0.007) {
			o.p.y = 0.007; const double hard = -o.v.y; if (o.shell && hard > 1.2 && g->world.wetAt(o.p) > 0.3) { ripple(o.p.x, o.p.z, 0.22); o.v = {}; } if (o.shell && hard > 0.35 && o.hits++ < 5) ring(o, hard, 0.22);
			o.v.y = hard > 0.35 ? hard * rand(0.28, 0.45) : 0; o.v.x *= 0.62; o.v.z *= 0.62; o.w.mul(0.55); if (o.v.len2() < 0.01 && ++o.rest > 4) { o.on = false; const V3 x = o.q * V3(1, 0, 0); o.q = Q4::axis(UP, std::atan2(-x.z, x.x)); }
		}
	}
}
void Air::update(double dt) {
	if (!g) return; bleed(dt); water(dt);
	for (Puff& o : puffs) { if (o.life <= 0) continue; o.life -= dt; o.v.mul(std::exp(-o.drag * dt)); o.v.y += o.lift * dt; o.p.addK(o.v, dt); if (o.p.y < 0.03) o.p.y = 0.03; o.rot += o.rv * dt; }
	fly(bits, BITS, dt); fly(shells, SHELLS, dt);
	// The second picture catches the last of it: wider, redder, and mostly gone.
	for (Flash& f : flashes) if (f.fresh) f.fresh = false; else if (f.t > 0) { if ((f.t -= dt) <= 0) for (auto& o : f.m) o.on = false; else if (f.k) { f.k = 0; for (auto& o : f.m) { o.heat *= 0.3; o.sx *= 1.22; o.sy *= 1.22; o.seed += 0.31; } } }
	if (lit) lit = false; else if (lt > 0) { lt -= dt; if (lt <= 0) lampK = burstK = 0; else if (lt < 0.02) { lampK *= 0.28; burstK *= 0.28; } }
	for (Shove& s : shoves) s.t += dt;
}

// ================================================================ blood
/** A clean building: the start of a round. */
void Air::clearBlood() { stainsN = dn = sn = 0; for (Stain& s : stains) s.on = false; for (Drop& d : drops) d.t = 0; for (Speck& s : specks) s = Speck(); later.clear(); bleeds.clear(); count(); }
void Air::count() { int n = 0; for (int i = 0; i < SPECKS; i++) { if (specks[i].k > 0.1) n++; if (g) g->pipe.drops[i] = {specks[i].x, specks[i].y, specks[i].r, specks[i].k}; } dirty = n; }

// ---------------------------------------------------------------- marks that stay
void Air::put(const V3& p, V3 x, const V3& n, double w, double h, int kind, double amount, double rate, double birth) {
	const int i = stainsN++ % STAINS; Stain& s = stains[i]; x.addK(n, -x.dot(n)); if (x.len2() < 1e-6) x = V3(n.y, n.z, n.x).addK(n, -(n.y * n.x + n.z * n.y + n.x * n.z)); s.x = x.norm(); s.z = n; s.y = n.cross(s.x); s.w = w; s.h = h; s.p = p.with(n, 0.0022 + (i % 7) * 0.00012);
	s.on = true; s.kind = kind; s.cx = s.cy = 0; s.cs = 0.25; s.seed = rnd() * 9; s.birth = birth; s.rate = rate; s.amount = amount;
}
/** One drop, where it lands: round from above, a tail when it came in low. */
void Air::mark(const V3& p, const V3& n, const V3& v, double r) { const V3 d = normV(v); const double s = clamp(-d.dot(n), 0.12, 1); const int k = whole(rnd() * 8) + (s < 0.62 ? 8 : 0); const double q = r * 5; put(p, d, n, q * (s < 0.62 ? clamp(0.75 / s, 1, 2.1) : 1), q, 0, rand(0.75, 1)); cell(6, k % 4, k >> 2); }
/** Points the last mark at its part of the drawing. */
void Air::cell(int i, int cx, int cy) { Stain& s = stains[(stainsN - 1) % STAINS]; const bool one = i == 6; s.kind = 0; s.cx = (i % 4) / 4.0 + (one ? cx / 16.0 : 0); s.cy = (i >> 2) / 2.0 + (one ? cy / 8.0 : 0); s.cs = one ? 1.0 / 16 : 0.25; }
/** How far a mark of this size can spread before it runs off an edge. */
double Air::fit(const V3& p, const V3& n, const V3& x, double r) const { const V3 X = x.with(n, -x.dot(n)).norm(), Y = n.cross(X); for (int k = 0; k < 4; k++) { bool ok = true; for (int i = 0; i < 6 && ok; i++) { const double a = i * 1.0472; const Hit h = ray(p.with(n, 0.05).addK(X, std::cos(a) * r * 0.8).addK(Y, std::sin(a) * r * 0.8), -n, 0.075); ok = h.yes && h.t > 0.03; } if (ok) return r; r *= 0.62; } return 0; }
/** The wall behind: spray in the direction the bullet was going, and what is heavy enough runs down. */
void Air::splash(const Hit& h, const V3& d, double r, bool heavy) {
	const V3 n = h.n, side = d.with(n, -d.dot(n)); const bool wall = std::abs(n.y) < 0.4; const double slant = clamp(1 / std::max(0.35, -d.dot(n)), 1, 1.9); const V3 x = side.len2() > 0.02 ? normV(side) : jitter(-1, 1, -1, 1, -1, 1); r = fit(h.p, n, x, r); if (r < 0.05) return;
	put(h.p, x, n, r * 2 * slant, r * 2, 0, heavy ? rand(0.8, 1) : rand(0.55, 0.85)); cell(heavy ? whole(rnd() * 2) : 2 + whole(rnd() * 2)); if (!wall) return;
	const V3 across = normV(UP.cross(n)); for (int i = heavy ? whole(rand(3, 7)) : whole(rand(0, 3)); i > 0; i--) {
		V3 at = h.p.with(across, gauss() * r * 0.24); at.y += rand(-0.12, 0.1) * r; double L = std::min(rand(0.10, heavy ? 0.62 : 0.26), at.y - 0.01); if (L < 0.05) continue; V3 low = at.with(n, 0.04); low.y -= L; if (!ray(low, -n, 0.06).yes) L *= 0.4; at.y -= L / 2; const double amount = rand(0.3, 1), rate = rand(0.10, 0.4), birth = now + rand(0.1, 1.4); put(at, across, n, 0.034, L, 2, amount, rate, birth); }
}
/** Spreads slowly from under a body, away from whatever wall is next to it. */
void Air::pool(double x, double z, double r, double rate) {
	V3 o(x, 0.07, z); for (int k = 0; k < 2; k++) for (int i = 0; i < 8; i++) { const double a = i * 0.7854; const V3 d(std::cos(a), 0, std::sin(a)); const Hit h = ray(o, d, r * 0.8); if (h.yes && h.n.y < 0.5) o.addK(d, -(r * 0.8 - h.t) * 0.5); }
	for (int i = 0; i < 8; i++) { const double a = i * 0.7854; const Hit h = ray(o, {std::cos(a), 0, std::sin(a)}, r); if (h.yes) r = std::min(r, h.t + 0.17); } if (r < 0.1) return; const Hit f = ray(o, DOWN, 0.2); put({o.x, f.yes ? f.p.y : 0.001, o.z}, {1, 0, 0}, UP, r * 2, r * 2, 1, 1, rate);
}

// ---------------------------------------------------------------- in the air
void Air::fling(const V3& p, const V3& v, double r) { Drop& o = drops[dn++ % DROPS]; o.t = 2.2; o.p = p; o.v = v; o.r = r; const V3 c = lightAt(p) * 1.1; o.c = {c.x * 0.19, c.y * 0.011, c.z * 0.009}; }
void Air::mist(const V3& p, const V3& v, int n, double big, double a) { for (int i = 0; i < n; i++) { const double gx = gauss(), gy = gauss(), gz = gauss(); V3 w = v * rand(0.25, 1); const double hx = gauss(), hy = gauss() + 0.15, hz = gauss(); w.addK({hx, hy, hz}, 0.55); puff({p.with({gx, gy, gz}, 0.012), w, {.size = rand(0.03, 0.075) * big, .grow = rand(0.12, 0.34) * big, .life = rand(0.18, 0.62), .a = rand(0.5, 1) * a, .c = {0.24, 0.014, 0.011}, .drag = 8, .lift = -0.35}}); } }
V3 Air::cone(const V3& d, double s) { const double a = gauss(), b = gauss(), c = gauss(); return normV({d.x + a * s, d.y + b * s, d.z + c * s}); }
/** A bullet through somebody: a little comes back out of the hole it made, most leaves on the far side. */
void Air::bloodHit(const V3& p, const V3& d, const Splat& s) {
	if (!on) return; const bool head = s.head, limb = s.limb, down = s.down; const double deep = head ? 0.17 : limb ? 0.10 : 0.25; const bool through = head || limb || rnd() < 0.62; const V3 out = p.with(d, deep), back = -d; const double k = down ? 0.45 : 1;
	if (!s.own) mist(p, back * 1.3, head ? 3 : 2, 0.75, 0.42 * k); for (double i = (head ? 5 : 3) * k; i > 0; i--) { V3 v = cone(back, 0.55); v.mul(rand(0.8, 3.2)); fling(p, v, rand(0.0010, 0.0026)); }
	if (through) {
		mist(out, d * (head ? 4.6 : 3.2), head ? 13 : 6, head ? 1.6 : 1.05, (head ? 0.72 : 0.5) * k); for (double i = (head ? 24 : 11) * k; i > 0; i--) { V3 v = cone(d, head ? 0.42 : 0.30); v.mul(rand(1.2, head ? 7.5 : 5.5)); const double r = rand(0.0010, 0.0022); fling(out, v, r + 0.0028 * std::pow(rnd(), 5)); }
		const Hit h = ray(out, cone(d, 0.06), head ? 3.6 : 2.6); if (h.yes) { const double l = h.t; later.push_back({now + l / 11, [=, this] { const double r = clamp((head ? 0.24 : 0.15) + l * (head ? 0.17 : 0.13), 0.12, 0.62) * rand(0.85, 1.15); splash(h, d, r, (head || l < 0.9) && !down); }}); }
	}
	if (s.own) return; // our own lens faces the other way: none of it is ours
	onLens(p, back, 0.9, head ? 1.3 : 0.9); if (through) onLens(out, d, 0.75, head ? 2.1 : 1.5);
}
/** Close enough, and in the way: it gets on the glass. */
void Air::onLens(const V3& p, const V3& d, double tight, double far1) { V3 a = g->cam.p - p; const double l = a.len(); if (l > far1 || l < 0.02 || a.div(l).dot(d) < tight || (g->cam.q * V3(0, 0, -1)).dot(a) > -0.2) return; for (int i = whole(rand(1, 5 * (1 - l / far1) + 1.6)); i > 0; i--) speck(); }
void Air::speck() { const double r = 0.011 + 0.045 * std::pow(rnd(), 3), x = rand(-0.8, 0.8), y = rand(-0.42, 0.45), k = rand(0.55, 1); specks[sn++ % SPECKS] = {x, y, r, k}; count(); }
/** A thumb across the glass: thins and drags what is there, and the second pass takes the rest. */
void Air::wipe() { for (Speck& s : specks) { if (s.k > 0.45) { s.k *= 0.30; s.r *= 1.9; s.x += 0.05; } else s.k = 0; } count(); }

// ---------------------------------------------------------------- the wounded
/** Remembers where somebody was hit, on the body itself, so it keeps bleeding from there. */
void Air::wound(Person& who, const V3& p, const V3& d, const Splat& s) {
	Body* h = who.flesh(); if (!on || !h) return; Bleed& B = bleeds[h]; for (int n = 0; n < 2; n++) {
		const V3 q = n ? p.with(d, s.limb ? 0.09 : 0.22) : p; const double r = n ? 0.075 : 0.045; Bone* b = nullptr; double bd = 1e9;
		for (auto& o : h->rig.list) { if (any(o->name, {"Finger", "Thumb", "Toe", "Eye", "Jaw", "Nub"})) continue; const double l = o->w.pos().dist2(q); if (l < bd) { bd = l; b = o.get(); } }
		if (!b) return; Wound w{b, b->w.inv() * q, 0.012, 0, s.head, s.limb, 0, 0, {}, {}}; w.to = r * (s.head ? 1.0 : s.limb ? 0.8 : 1.25) * rand(0.75, 1.3); w.k = rand(0.7, 1.3); w.drip = rand(0.05, 0.4);
		const Rest& R = h->rig.R(*b); V3 bp, bs; Q4 bq; b->w.split(bp, bq, bs); const M4 M = (b->w * M4::comp(R.p, R.q, bs).inv()).inv(); w.bind = M * q; w.fall = normV(M * V3(0, -1, 0) - M.pos()); B.L.push_back(w); if (B.L.size() > 6) B.L.erase(B.L.begin());
	} dress(*h, B);
}
/** Pulled along the floor on a back that has a hole in it: thick to begin with, then only threads. */
void Air::smear(Person& who) {
	Body* h = who.flesh(); auto at = h ? bleeds.find(h) : bleeds.end(); if (!on || at == bleeds.end() || at->second.L.empty() || !h->rag) return; Bleed& B = at->second; const Wound* w = &B.L[0]; for (size_t i = 1; i < B.L.size(); i++) { const Wound& b = B.L[i]; if (!b.limb && (w->limb || b.to > w->to)) w = &b; }
	const V3 p = w->b->w * w->at; if (p.y > 0.42) return; if (!B.trail) { B.trail = true; B.x = p.x; B.z = p.z; B.s = 0; } const double dx = p.x - B.x, dz = p.z - B.z, l = hypot2(dx, dz); if (l < 0.17) return; B.x = p.x; B.z = p.z; if (l > 0.6) return; B.s += l;
	const Hit f = ray({p.x, 0.25, p.z}, DOWN, 0.4); if (!f.yes || f.n.y < 0.8) return; put({p.x - dx / 2, f.p.y, p.z - dz / 2}, {dx / l, 0, dz / l}, UP, 0.40, (w->limb ? 0.13 : 0.21) * rand(0.85, 1.15), 3, clamp((B.pooled ? 1 : 0.75) * std::exp(-B.s / 2.6) + 0.10, 0, 1)); stains[(stainsN - 1) % STAINS].seed = B.s - l / 2;
}
/** Somebody new, or patched up: no wounds. */
void Air::heal(Person& who) { Body* h = who.flesh(); if (!h) return; bleeds.erase(h); dress(*h, Bleed()); }
void Air::dress(Body& h, const Bleed& B) { if (!soak) return; for (size_t i = 0; i < 6; i++) { if (i < B.L.size()) soak(h, (int)i, B.L[i].bind, B.L[i].r, B.L[i].fall); else soak(h, (int)i, {}, 0, {0, -1, 0}); } }
/** Cloth soaks, drops follow whoever is still walking, and a pool starts once a body lies still. */
void Air::tend(Person& who, double dt) {
	Body* hp = who.flesh(); auto at = hp ? bleeds.find(hp) : bleeds.end(); if (at == bleeds.end() || at->second.L.empty()) return; Body& h = *hp; Bleed& B = at->second; const Ragdoll* R = h.rag.get(); B.bled += dt; for (Wound& w : B.L) {
		w.r += (w.to * (h.down ? 1.3 : 0.9) - w.r) * (1 - std::exp(-dt * 0.10 * w.k)); if ((w.drip -= dt) > 0) continue; const bool quick = h.down && B.fell < 1.3, drag = h.down && R && R->gasping && R->gasp.crawl && !R->done; w.drip = quick ? rand(0.05, 0.16) : drag ? rand(0.12, 0.4) : h.down ? (R && R->linger > 0 ? 0.5 : 1e9) : rand(0.5, 1.7) * (1 + B.bled * 0.05); if (h.down && !quick && !drag) continue;
		const double a = gauss(), b = rand(-0.4, 0.5), c = gauss(); fling(w.b->w * w.at, (h.vel * (h.down ? 0.2 : 0.7)).addK({a, b, c}, quick ? 0.8 : 0.18), rand(0.0016, 0.0032)); }
	if (h.down) { B.fell += dt; if (!B.pooled) { if (B.poolAt == 0) B.poolAt = rand(2.4, 4.2); if (B.fell > B.poolAt) { B.pooled = true; const Wound* w = &B.L[0]; for (size_t i = 1; i < B.L.size(); i++) if (B.L[i].head || (!w->head && B.L[i].to > w->to)) w = &B.L[i]; const V3 p = w->b->w * w->at; const double x = p.x + rand(-0.05, 0.05), z = p.z + rand(-0.05, 0.05), r = (w->head ? 0.50 : w->limb ? 0.27 : 0.42) * rand(0.8, 1.2); pool(x, z, r, rand(0.022, 0.045)); } } }
	if ((B.dressT -= dt) < 0) { B.dressT = 0.12; dress(h, B); }
}
void Air::bleed(double dt) {
	now += dt; for (int i = (int)later.size() - 1; i >= 0; i--) if (i < (int)later.size() && later[(size_t)i].t <= now) { auto f = std::move(later[(size_t)i].f); later.erase(later.begin() + i); f(); }
	for (Drop& o : drops) { if (o.t <= 0) continue; o.t -= dt; o.v.mul(std::exp(-dt * 0.0022 / o.r)); o.v.y -= 9.8 * dt; const double l = o.v.len() * dt; const Hit h = l > 1e-5 ? ray(o.p, normV(o.v), l + 0.003) : Hit(); if (h.yes) { mark(h.p, h.n, o.v, o.r * rand(1.5, 2.4)); o.t = 0; continue; } o.p.addK(o.v, dt); if (o.p.y < -0.3) o.t = 0; }
	for (Speck& s : specks) if (s.k > 0) { if (s.r > 0.03) s.y -= dt * 0.006 * s.k; s.k -= dt * 0.004; } count();
}
} // namespace hw
