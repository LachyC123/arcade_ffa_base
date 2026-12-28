// The building as the rules see it: what stands in the way, what can be seen from where, and where feet can go (world.js).
#pragma once
#include "HwHost.h"
#include "HwJson.h"
namespace hw {
struct Box { double x, y, hx, hy, c, s, z0, z1, r; bool off = false; };
struct Zone { std::string name; double x0, y0, x1, y1, h; }; // map space: x east, y north = -z
class World {
public:
	std::vector<std::unique_ptr<Box>> all; std::vector<Box*> boxes; std::map<int, std::vector<Box*>> grid; std::vector<Zone> zones; V3 sunDir;
	struct Nav { double x0 = 0, y0 = 0, c = 0.25; int nx = 0, ny = 0; std::vector<uint8_t> g, close, reach; std::vector<float> cost; std::vector<int> from; std::vector<uint32_t> stamp, closed; uint32_t id = 0; } nav;
	std::vector<uint8_t> wet; int wetW = 0, wetH = 0; double mask[4] = {0, 0, 1, 1}; using Cost = std::function<double(double, double)>; using Path = std::vector<V3>;

	void load(const Json& L) {
		for (auto& r : L["rooms"].map) { const Json& a = r.second; zones.push_back({r.first, a[0].n(), a[1].n(), a[2].n(), a[3].n(), r.first == "hall" ? 8.0 : r.first == "bay" ? 5.0 : 3.2}); }
		{ const Json& s = L["to_sun"]; sunDir = {s[0].n(), s[2].n(), -s[1].n()}; } if (L.has("mask")) for (int i = 0; i < 4; i++) mask[i] = L["mask"][i].n();
		for (auto& b : L["boxes"].list) { double an = b["a"].n(); add(b["c"][0].n(), b["c"][1].n(), b["h"][0].n(), b["h"][1].n(), an == 0 ? 1 : std::cos(an), an == 0 ? 0 : std::sin(an), b["z"][0].n(), b["z"][1].n()); }
		const Json& n = L["nav"]; nav.x0 = n["x0"].n(); nav.y0 = n["y0"].n(); nav.c = n["c"].n(); nav.nx = (int)n["nx"].n(); nav.ny = (int)n["ny"].n(); size_t N = (size_t)(nav.nx * nav.ny); nav.g.assign(N, 0); nav.close.assign(N, 0); nav.cost.assign(N, 0); nav.from.assign(N, -1); nav.stamp.assign(N, 0); nav.closed.assign(N, 0);
		std::vector<uint8_t> raw; { int v = 0, bits = 0; for (char ch : n["b"].str) { int d = ch >= 'A' && ch <= 'Z' ? ch - 'A' : ch >= 'a' && ch <= 'z' ? ch - 'a' + 26 : ch >= '0' && ch <= '9' ? ch - '0' + 52 : ch == '+' ? 62 : ch == '/' ? 63 : -1; if (d < 0) continue; v = (v << 6) | d; bits += 6; if (bits >= 8) { bits -= 8; raw.push_back((uint8_t)((v >> bits) & 255)); v &= (1 << bits) - 1; } } }
		for (size_t i = 0; i < N && (i >> 3) < raw.size(); i++) nav.g[i] = (raw[i >> 3] >> (7 - (i & 7))) & 1;
		nearWalls();
	}
	/** Marks the floor right beside something solid, so that ways through the building keep off it. */
	void nearWalls() { nav.close.assign(nav.g.size(), 0); for (int j = 1; j < nav.ny - 1; j++) for (int i = 1; i < nav.nx - 1; i++) { size_t k = (size_t)(j * nav.nx + i); if (nav.g[k] && !(nav.g[k - 1] && nav.g[k + 1] && nav.g[k - (size_t)nav.nx] && nav.g[k + (size_t)nav.nx])) nav.close[k] = 1; } }
	/** In the way of eyes and bullets, but not of feet: door leaves and their frames, which look after that themselves. */
	Box* addFree(double x, double y, double hx, double hy, double c, double s, double z0, double z1) { all.push_back(std::make_unique<Box>(Box{x, y, hx, hy, c, s, z0, z1, hypot2(hx, hy)})); boxes.push_back(all.back().get()); return boxes.back(); }
	Box* add(double x, double y, double hx, double hy, double c, double s, double z0, double z1) {
		all.push_back(std::make_unique<Box>(Box{x, y, hx, hy, c, s, z0, z1, hypot2(hx, hy)})); Box* b = all.back().get(); boxes.push_back(b); double r = b->r + 0.8, ex = std::min(r, std::abs(c) * hx + std::abs(s) * hy + 0.8), ey = std::min(r, std::abs(s) * hx + std::abs(c) * hy + 0.8);
		for (int i = (int)std::floor((x - ex) / 2); i <= (int)std::floor((x + ex) / 2); i++) for (int j = (int)std::floor((y - ey) / 2); j <= (int)std::floor((y + ey) / 2); j++) grid[i * 1000 + j].push_back(b); return b;
	}
	Box* unbox(Box* b) { if (b && !b->off) { b->off = true; boxes.erase(std::remove(boxes.begin(), boxes.end(), b), boxes.end()); } return b; } // furniture that has moved is no longer in the way where it was
	void rebox(Box* b) { if (b && b->off) { b->off = false; boxes.push_back(b); } }
	const Zone* zone(const std::string& n) const { for (auto& z : zones) if (z.name == n) return &z; return &zones[0]; }
	const Zone* zoneAt(const V3& p, const Zone* last = nullptr) const { double x = p.x, y = -p.z; for (auto& z : zones) if (x >= z.x0 && x <= z.x1 && y >= z.y0 && y <= z.y1) return &z; return last ? last : zone("hall"); }
	bool nearSolid(const V3& p, double r) const { double x = p.x, y = -p.z; for (const Box* b : boxes) { if (b->z0 > p.y + r || b->z1 < p.y - r) continue; double dx = x - b->x, dy = y - b->y, u = std::abs(dx * b->c + dy * b->s) - b->hx, v = std::abs(-dx * b->s + dy * b->c) - b->hy; if (u < r && v < r) return true; } return false; }
	/** Pushes an upright capsule out of the building. */
	bool resolve(V3& pos, double r, double low = 0.3, double high = 1.6) const {
		bool hit = false; for (int it = 0; it < 3; it++) {
			auto L = grid.find((int)std::floor(pos.x / 2) * 1000 + (int)std::floor(-pos.z / 2)); if (L == grid.end()) return hit; bool moved = false;
			for (const Box* b : L->second) {
				if (b->off || b->z1 < low || b->z0 > high) continue; double dx = pos.x - b->x, dy = -pos.z - b->y, u = dx * b->c + dy * b->s, v = -dx * b->s + dy * b->c, cu = std::max(-b->hx, std::min(b->hx, u)), cv = std::max(-b->hy, std::min(b->hy, v)), nu = u - cu, nv = v - cv, d = hypot2(nu, nv), push; if (d >= r) continue;
				if (d > 1e-6) { nu /= d; nv /= d; push = r - d; } else { double px = b->hx - std::abs(u), py = b->hy - std::abs(v); if (px < py) { nu = u < 0 ? -1 : 1; nv = 0; push = px + r; } else { nu = 0; nv = v < 0 ? -1 : 1; push = py + r; } }
				pos.x += (nu * b->c - nv * b->s) * push; pos.z -= (nu * b->s + nv * b->c) * push; moved = hit = true;
			} if (!moved) break; } return hit;
	}
	/** How much water stands on the floor here, 0 to 1. */
	double wetAt(const V3& p) const { int i = (int)std::floor((p.x - mask[0]) / mask[2] * wetW), j = (int)std::floor((1 - (-p.z - mask[1]) / mask[3]) * wetH); return i < 0 || j < 0 || i >= wetW || j >= wetH ? 0 : wet[(size_t)(j * wetW + i)] / 255.0; }
	/** True if nothing solid lies between two points. */
	bool clear(const V3& a, const V3& b, double pad = 0) const {
		const double ax = a.x, ay = -a.z, az = a.y, dx = b.x - a.x, dy = -b.z - ay, dz = b.y - az, l2 = dx * dx + dy * dy, L2 = l2 != 0 ? l2 : 1e-9, lowZ = std::min(az, b.y), topZ = std::max(az, b.y);
		auto slab = [](double p, double d, double lo, double hi, double& t0, double& t1) { if (std::abs(d) < 1e-9) return p >= lo && p <= hi; double q0 = (lo - p) / d, q1 = (hi - p) / d; if (q0 > q1) std::swap(q0, q1); if (q0 > t0) t0 = q0; if (q1 < t1) t1 = q1; return t0 <= t1; };
		for (const Box* o : boxes) {
			if (o->z0 > topZ || o->z1 < lowZ) continue; double px = ax - o->x, py = ay - o->y, k = clamp(-(px * dx + py * dy) / L2, 0, 1), cx = px + dx * k, cy = py + dy * k, r = o->r + pad * 1.5; if (cx * cx + cy * cy > r * r) continue;
			double t0 = 0, t1 = 1, hx = o->hx + pad, hy = o->hy + pad; if (!slab(px * o->c + py * o->s, dx * o->c + dy * o->s, -hx, hx, t0, t1) || !slab(-px * o->s + py * o->c, -dx * o->s + dy * o->c, -hy, hy, t0, t1) || !slab(az, dz, o->z0, o->z1, t0, t1)) continue; return false;
		} return true;
	}
	/** Nearest box or floor along a ray. The engine has the real surfaces; this stands in for them where it cannot be asked. */
	Hit boxRay(const V3& o, const V3& d, double reach) const {
		Hit h; h.t = reach; if (d.y < -1e-9) { double t = -o.y / d.y; if (t < h.t) { h.yes = true; h.t = t; h.n = {0, 1, 0}; h.surface = "floor_hall"; } }
		for (const Box* b : boxes) { double px = o.x - b->x, py = -o.z - b->y, u = px * b->c + py * b->s, v = -px * b->s + py * b->c, du = d.x * b->c - d.z * b->s, dv = -d.x * b->s - d.z * b->c, t0 = 0, t1 = h.t; int ax = -1; const double P[3] = {u, v, o.y}, D[3] = {du, dv, d.y}, lo[3] = {-b->hx, -b->hy, b->z0}, hi[3] = {b->hx, b->hy, b->z1}; bool out = false;
			for (int i = 0; i < 3 && !out; i++) { if (std::abs(D[i]) < 1e-9) { out = P[i] < lo[i] || P[i] > hi[i]; continue; } double q0 = (lo[i] - P[i]) / D[i], q1 = (hi[i] - P[i]) / D[i]; if (q0 > q1) std::swap(q0, q1); if (q0 > t0) { t0 = q0; ax = i; } t1 = std::min(t1, q1); out = t0 > t1; }
			if (out || ax < 0) continue; double g = D[ax] > 0 ? -1 : 1, nu = ax == 0 ? g : 0, nv = ax == 1 ? g : 0; h.yes = true; h.t = t0; h.n = {nu * b->c - nv * b->s, ax == 2 ? g : 0, -(nu * b->s + nv * b->c)}; h.surface = "wall_hall"; } h.p = o.with(d, h.t); return h;
	}

	// ---------------------------------------------------------------- where feet can go
	void cell(double x, double z, int& i, int& j) const { i = (int)std::floor((x - nav.x0) / nav.c); j = (int)std::floor((-z - nav.y0) / nav.c); }
	bool walkable(double x, double z) const { int i, j; cell(x, z, i, j); return i >= 0 && j >= 0 && i < nav.nx && j < nav.ny && nav.g[(size_t)(j * nav.nx + i)] == 1; }
	int nearestCell(double x, double z) const { int ci, cj; cell(x, z, ci, cj); for (int r = 0; r < 14; r++) for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) { if (std::max(std::abs(i), std::abs(j)) != r) continue; int a = ci + i, b = cj + j; if (a >= 0 && b >= 0 && a < nav.nx && b < nav.ny && nav.g[(size_t)(b * nav.nx + a)]) return b * nav.nx + a; } return -1; }
	V3 randomPoint(const Zone& z) const { for (int k = 0; k < 60; k++) { double x = z.x0 + rnd() * (z.x1 - z.x0), y = z.y0 + rnd() * (z.y1 - z.y0); if (walkable(x, -y)) return {x, 0, -y}; } return {(z.x0 + z.x1) / 2, 0, -(z.y0 + z.y1) / 2}; }
	bool lineWalkable(const V3& a, const V3& b) const { double d = hypot2(b.x - a.x, b.z - a.z); int s = (int)std::ceil(d / 0.12); for (int i = 0; i <= s; i++) if (!walkable(a.x + (b.x - a.x) * i / s, a.z + (b.z - a.z) * i / s)) return false; return true; }
	V3 cellAt(int k) const { return {nav.x0 + (k % nav.nx + 0.5) * nav.c, 0, -(nav.y0 + (k / nav.nx + 0.5) * nav.c)}; }
	/** `cost(x, z)` makes some floor less attractive than other floor. Shortcuts then stay off it too. Empty if there is no way. */
	Path path(const V3& from, const V3& to, const Cost& cost = nullptr) {
		Nav& n = nav; Path out; int s = nearestCell(from.x, from.z), e = nearestCell(to.x, to.z); if (s < 0 || e < 0) return out; uint32_t id = ++n.id; int ex = e % n.nx, ey = e / n.nx; std::vector<std::pair<double, int>> heap{{0, s}};
		auto guess = [&](int k) { double dx = std::abs(k % n.nx - ex), dy = std::abs(k / n.nx - ey); return dx + dy - 0.586 * std::min(dx, dy); }; n.cost[(size_t)s] = 0; n.stamp[(size_t)s] = id; n.from[(size_t)s] = -1;
		auto push = [&](double f, int k) { size_t i = heap.size(); heap.push_back({f, k}); while (i) { size_t p = (i - 1) >> 1; if (heap[p].first <= f) break; heap[i] = heap[p]; i = p; } heap[i] = {f, k}; };
		auto pop = [&]() { auto top = heap[0], last = heap.back(); heap.pop_back(); if (!heap.empty()) { size_t i = 0; for (;;) { size_t c = 2 * i + 1; if (c >= heap.size()) break; if (c + 1 < heap.size() && heap[c + 1].first < heap[c].first) c++; if (heap[c].first >= last.first) break; heap[i] = heap[c]; i = c; } heap[i] = last; } return top.second; };
		bool found = false; int guard = 0; while (!heap.empty() && guard++ < 30000) {
			int k = pop(); if (n.closed[(size_t)k] == id) continue; n.closed[(size_t)k] = id; if (k == e) { found = true; break; }
			for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { if (!i && !j) continue; int q = k + j * n.nx + i; if (q < 0 || q >= (int)n.g.size() || !n.g[(size_t)q] || n.closed[(size_t)q] == id) continue; if (i && j && (!n.g[(size_t)(k + i)] || !n.g[(size_t)(k + j * n.nx)])) continue;
				double w = n.close[(size_t)q] ? 1.7 : 1; if (cost) { V3 c = cellAt(q); w += cost(c.x, c.z); } double c = n.cost[(size_t)k] + (i && j ? 1.414 : 1) * w; if (n.stamp[(size_t)q] != id || c < n.cost[(size_t)q]) { n.cost[(size_t)q] = (float)c; n.stamp[(size_t)q] = id; n.from[(size_t)q] = k; push(c + guess(q), q); } }
		}
		if (!found) return out; Path pts; for (int k = e; k >= 0; k = n.from[(size_t)k]) pts.push_back(cellAt(k)); std::reverse(pts.begin(), pts.end());
		auto cheap = [&](size_t a, size_t b) { double top = std::max(cost(pts[a].x, pts[a].z), cost(pts[b].x, pts[b].z)); for (int k = 1; k < 6; k++) { double u = k / 6.0; if (cost(pts[a].x + (pts[b].x - pts[a].x) * u, pts[a].z + (pts[b].z - pts[a].z) * u) > top) return false; } return true; };
		out.push_back(pts[0]); size_t a = 0; while (a < pts.size() - 1) { size_t b = std::min(pts.size() - 1, a + 40); while (b > a + 1 && !(lineWalkable(pts[a], pts[b]) && (!cost || cheap(a, b)))) b--; out.push_back(pts[b]); a = b; } return out;
	}
	/** Floor that hangs together with the rest of the building. */
	const std::vector<uint8_t>& reachable(const V3& from) { Nav& n = nav; if (!n.reach.empty()) return n.reach; n.reach.assign(n.g.size(), 0); int s = nearestCell(from.x, from.z); if (s < 0) return n.reach; std::vector<int> q{s}; n.reach[(size_t)s] = 1; while (!q.empty()) { int k = q.back(); q.pop_back(); for (int d : {1, -1, n.nx, -n.nx}) { int m = k + d; if (m >= 0 && m < (int)n.g.size() && n.g[(size_t)m] && !n.reach[(size_t)m]) { n.reach[(size_t)m] = 1; q.push_back(m); } } } return n.reach; }
};
} // namespace hw
