// How the building answers a shot: sound followed from wall to wall through the same boxes the rules use, once in each kind of room. rooms.py turns it into something to listen to.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <thread>
#include "../../Source/HaldenWorks/Core/HwWorld.h"
using namespace hw;
static constexpr int B = 7, MS = 3200; static constexpr double C = 343; // 125 Hz up to 8 kHz
using Seven = std::array<double, B>;
// How much of it stays in the wall.
static const Seven WALL{.03, .03, .035, .045, .055, .07, .08}, FLOOR{.012, .012, .016, .02, .025, .03, .04}, ROOF{.24, .16, .11, .09, .08, .08, .09}, CEIL{.10, .06, .05, .05, .06, .07, .08}, GLASS{.32, .22, .14, .10, .08, .08, .08}, THINGS{.12, .10, .10, .12, .14, .17, .20}, AIR{.0001, .0003, .0006, .0011, .0026, .0085, .029}, ROUGH{.10, .12, .16, .22, .30, .38, .45};
struct Shot { double t; float side; Seven e; }; struct Answer { std::vector<Seven> L, R; std::map<uint64_t, Shot> clear; };
struct Rnd { uint64_t s; double operator()() { s = s * 6364136223846793005ull + 1442695040888963407ull; uint64_t x = s; x ^= x >> 33; x *= 0xff51afd7ed558ccdull; x ^= x >> 33; return (double)(x >> 11) / 9007199254740992.0; } };
struct Meet { double t; V3 n; const Seven* a; uint64_t id; };
struct Rooms {
	World w; const Zone* in(const V3& p) const { for (auto& z : w.zones) if (p.x >= z.x0 - 0.01 && p.x <= z.x1 + 0.01 && -p.z >= z.y0 - 0.01 && -p.z <= z.y1 + 0.01) return &z; return nullptr; }
	Meet next(const V3& o, const V3& d) const {
		Meet m{1e9, {}, nullptr, 0}; if (d.y < -1e-9) m = {-o.y / d.y, {0, 1, 0}, &FLOOR, 1}; int k = 1;
		for (const Box* b : w.boxes) { k++; double px = o.x - b->x, py = -o.z - b->y, u = px * b->c + py * b->s, v = -px * b->s + py * b->c, du = d.x * b->c - d.z * b->s, dv = -d.x * b->s - d.z * b->c, t0 = 0, t1 = m.t; int ax = -1; const double P[3] = {u, v, o.y}, D[3] = {du, dv, d.y}, lo[3] = {-b->hx, -b->hy, b->z0}, hi[3] = {b->hx, b->hy, b->z1}; bool out = false;
			for (int i = 0; i < 3 && !out; i++) { if (std::abs(D[i]) < 1e-9) { out = P[i] < lo[i] || P[i] > hi[i]; continue; } double q0 = (lo[i] - P[i]) / D[i], q1 = (hi[i] - P[i]) / D[i]; if (q0 > q1) std::swap(q0, q1); if (q0 > t0) { t0 = q0; ax = i; } t1 = std::min(t1, q1); out = t0 > t1; }
			if (out || ax < 0) continue; const double g = D[ax] > 0 ? -1 : 1, nu = ax == 0 ? g : 0, nv = ax == 1 ? g : 0; const bool wall = b->z1 > 2.6 || std::max(b->hx, b->hy) > 3; m = {t0, {nu * b->c - nv * b->s, ax == 2 ? g : 0, -(nu * b->s + nv * b->c)}, wall ? &WALL : &THINGS, (uint64_t)(k * 8 + ax * 2 + (g > 0))}; }
		// The boxes know neither roofs nor panes: room by room, up to where the ray leaves the one it is in.
		V3 p = o; double gone = 0; for (int step = 0; step < 12 && gone < m.t; step++) {
			const Zone* z = in(p); if (!z) { p = p.with(d, 0.05); gone += 0.05; bool any = false; for (int q = 1; q <= 12 && !any; q++) any = in(p.with(d, q * 0.05)) != nullptr; if (!any) return {std::max(0.0, gone - 0.1), std::abs(d.x) > std::abs(d.z) ? V3(d.x > 0 ? -1 : 1, 0, 0) : V3(0, 0, d.z > 0 ? -1 : 1), &GLASS, 7}; continue; }
			double t = 1e9; if (d.x > 1e-9) t = std::min(t, (z->x1 - p.x) / d.x); if (d.x < -1e-9) t = std::min(t, (z->x0 - p.x) / d.x); if (d.z < -1e-9) t = std::min(t, (-z->y1 - p.z) / d.z); if (d.z > 1e-9) t = std::min(t, (-z->y0 - p.z) / d.z); t = std::max(t, 0.0);
			if (d.y > 1e-9) { const double up = (z->h - p.y) / d.y; if (up <= t && gone + up < m.t) return {gone + std::max(up, 0.0), {0, -1, 0}, z->h > 4 ? &ROOF : &CEIL, 2}; } gone += t; p = p.with(d, t); if (gone >= m.t) break;
			// Is there another room beyond, or the yard? A window lets a quarter of it out: panes are missing.
			const V3 q = p.with(d, 0.02); bool any = false; for (int s = 0; s <= 14 && !any; s++) any = in(q.with(d, s * 0.05)) != nullptr; if (!any) { const Zone& Z = *z; V3 n = std::abs(p.x - Z.x1) < 1e-6 ? V3(-1, 0, 0) : std::abs(p.x - Z.x0) < 1e-6 ? V3(1, 0, 0) : std::abs(-p.z - Z.y1) < 1e-6 ? V3(0, 0, 1) : V3(0, 0, -1); return {gone, n, &GLASS, 3 + (uint64_t)(n.x > 0 ? 0 : n.x < 0 ? 1 : n.z > 0 ? 2 : 3)}; }
			p = q; gone += 0.02; }
		return m;
	}
	void follow(Answer& A, const V3& from, const V3& ear, const V3& right, int rays, uint64_t seed, bool mirrors) const {
		Rnd r{seed}; const double rad = 0.45; const int most = mirrors ? 7 : 700; for (int n = 0; n < rays; n++) {
			V3 o = from, img = from; const double y = r() * 2 - 1, a = r() * TAU, s = std::sqrt(1 - y * y); V3 d(s * std::cos(a), y, s * std::sin(a)); Seven e; e.fill(1.0 / rays); double len = 0; bool mirror = true; uint64_t key = 1469598103934665603ull; Seven keep; keep.fill(1);
			for (int bounce = 0; bounce < most; bounce++) {
				const Meet m = next(o, d); if (m.t > 200) break;
				if (bounce) { const V3 to = ear - o; const double along = to.dot(d), off = to.dot(to) - along * along; if (along > 0 && along < m.t && off < rad * rad) { // it comes by
					if (mirrors) { const V3 v = img - ear; const double D = std::sqrt(v.dot(v)); Shot q{D / C, (float)(v.dot(right) / D), {}}; for (int b = 0; b < B; b++) q.e[b] = keep[b] * std::exp(-AIR[b] * D) / (4 * PI * D * D); A.clear.emplace(key, q); }
					else if (!mirror) add(A, len + along, -d.dot(right), [&](int b) { return e[b] * std::exp(-AIR[b] * (len + along)) / (PI * rad * rad); }); } }
				len += m.t; if (len > C * MS * 0.001) break; o = o.with(d, m.t).with(m.n, 0.002); double top = 0; for (int b = 0; b < B; b++) { const double stay = (1 - (*m.a)[b]) * (m.a == &GLASS ? 0.75 : 1); e[b] *= stay; keep[b] *= stay * (1 - ROUGH[b]); top = std::max(top, e[b]); } if (top * rays < 1e-7) break;
				if (!mirrors) { V3 to = ear - o; const double D = std::sqrt(to.dot(to)); to = to * (1 / D); const double c = to.dot(m.n); if (c > 0 && D > 0.3 && next(o, to).t > D) add(A, len + D, -to.dot(right), [&](int b) { return e[b] * ROUGH[b] * c / (PI * D * D) * std::exp(-AIR[b] * (len + D)); }); } // what the rough part of the wall sends over
				if (!mirrors && r() < 0.25) { mirror = false; const double q = r(), w = r() * TAU, k = std::sqrt(q); V3 t = std::abs(m.n.y) > 0.9 ? V3(1, 0, 0) : V3(0, 1, 0); V3 u = t.cross(m.n); u.norm(); const V3 v = m.n.cross(u); d = u * (k * std::cos(w)) + v * (k * std::sin(w)) + m.n * std::sqrt(1 - q); for (int b = 0; b < B; b++) e[b] *= ROUGH[b] / 0.25; }
				else { d = d - m.n * (2 * d.dot(m.n)); if (mirror) { img = img - m.n * (2 * (img - o).dot(m.n)); key = (key ^ (m.id * 2654435761u + (uint64_t)std::llround((o.dot(m.n) + 500) * 4))) * 1099511628211ull; } for (int b = 0; b < B; b++) e[b] *= (1 - ROUGH[b]) / 0.75; }
			} } }
	template <class F> static void add(Answer& A, double len, double side, F f) { const size_t i = (size_t)(len / C * 1000); if (i >= MS) return; const double l = 0.5 * (1 - 0.75 * side), rr = 0.5 * (1 + 0.75 * side); for (int b = 0; b < B; b++) { const double v = f(b); A.L[i][(size_t)b] += v * l; A.R[i][(size_t)b] += v * rr; } }
};
int main(int argc, char** argv) {
	Rooms R; { std::ifstream f("../../Import/data/layout.json", std::ios::binary); const std::string s{std::istreambuf_iterator<char>(f), {}}; R.w.load(Json::parse(s)); } std::ofstream out(argv[1], std::ios::binary); const int rays = argc > 2 ? std::atoi(argv[2]) : 24000;
	struct At { const char* name; V3 p; double yaw; }; for (const At& a : {At{"hall", {11.5, 1.45, -13.2}, 0.35}, At{"bay", {17.2, 1.45, -38.6}, 0.6}, At{"corr", {-1.35, 1.45, -14.6}, 0.1}, At{"room", {-6.1, 1.45, -20.3}, 0.8}}) {
		const V3 right(std::cos(a.yaw), 0, -std::sin(a.yaw)), from = a.p + V3(-std::sin(a.yaw), 0, -std::cos(a.yaw)) * 0.5; std::vector<Answer> A(4); std::vector<std::thread> T; for (int k = 0; k < 4; k++) { A[(size_t)k].L.assign(MS, {}); A[(size_t)k].R.assign(MS, {}); T.emplace_back([&, k] { R.follow(A[(size_t)k], from, a.p, right, rays / 4, 77 + (uint64_t)k * 1000003, false); R.follow(A[(size_t)k], from, a.p, right, rays * 5, 991 + (uint64_t)k * 1000003, true); }); } for (auto& t : T) t.join();
		for (int k = 1; k < 4; k++) { for (int i = 0; i < MS; i++) for (int b = 0; b < B; b++) { A[0].L[(size_t)i][(size_t)b] += A[(size_t)k].L[(size_t)i][(size_t)b]; A[0].R[(size_t)i][(size_t)b] += A[(size_t)k].R[(size_t)i][(size_t)b]; } for (auto& c : A[(size_t)k].clear) A[0].clear.insert(c); }
		uint32_t h[4] = {0, (uint32_t)MS, (uint32_t)B, (uint32_t)A[0].clear.size()}; std::memcpy(h, a.name, 4); out.write((const char*)h, 16); auto put = [&](double v) { const float f = (float)v; out.write((const char*)&f, 4); }; for (auto* s : {&A[0].L, &A[0].R}) for (auto& row : *s) for (double v : row) put(v / 4); for (auto& c : A[0].clear) { put(c.second.t); put(c.second.side); for (double v : c.second.e) put(v); } std::fprintf(stderr, "%s: %zu clear echoes\n", a.name, A[0].clear.size()); }
}
