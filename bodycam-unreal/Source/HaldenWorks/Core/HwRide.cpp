// How the chest and the gun of the filmed soldiers travel while they walk: the camera on the player's chest rides along with it.
#include "HwRig.h"
namespace hw {
void People::learnRide() {
	film.ride.assign(clips.size() - (size_t)film.first, Film::Ride()); const auto b = bodies.find("Soldier1"); if (b == bodies.end()) return; Rig r(b->second); Mixer x(r, *this); for (auto& a : x.acts) { a.weight = 0; a.scale = 0; } const Bone &chest = r.B("Spine2"), &hand = r.B("R_Hand"); constexpr int N = Film::STEPS;
	for (size_t i = (size_t)film.first; i < clips.size(); i++) {
		const Clip& c = clips[i]; if (!(c.speed > 0)) continue; const int all = N * c.strides; std::vector<V3> P((size_t)all), H((size_t)all); std::vector<Q4> Q((size_t)all), G((size_t)all); V3 pm, hm; Q4 qm(0, 0, 0, 0), gm(0, 0, 0, 0); x.acts[i].weight = 1;
		auto sum = [](Q4& a, const Q4& q) { const double s = a.dot(q) < 0 ? -1 : 1; a = Q4(a.x + q.x * s, a.y + q.y * s, a.z + q.z * s, a.w + q.w * s); };
		for (int n = 0; n < all; n++) { const size_t k = (size_t)n; x.acts[i].time = std::fmod((double)n / N + c.down[0][0] + c.off, (double)c.strides) * c.dur / c.strides; x.update(0); r.root.world(); P[k] = chest.at(); H[k] = hand.at() - P[k]; Q[k] = chest.w.quat(); G[k] = hand.w.quat(); pm = pm + P[k]; hm = hm + H[k]; sum(qm, Q[k]); sum(gm, G[k]); }
		x.acts[i].weight = 0; pm = pm * (1.0 / all); hm = hm * (1.0 / all); qm.norm(); gm.norm(); double t[N][12] = {}; auto spin = [](const Q4& q, const Q4& m) { const Q4 d = q * m.inv(); const double s = d.w < 0 ? -2 : 2; return V3(d.x * s, d.y * s, d.z * s); };
		for (int n = 0; n < all; n++) { const size_t k = (size_t)n; const V3 d = P[k] - pm, h = H[k] - hm, w = spin(Q[k], qm), v = spin(G[k], gm); const double o[12] = {-d.x, d.y, d.z, w.y, -w.x, -w.z, -h.x, h.y, -h.z, v.y, -v.x, -v.z}; for (int e = 0; e < 12; e++) t[n % N][e] += o[e] / c.strides; }
		Film::Ride& R = film.ride[i - (size_t)film.first]; for (int n = 0; n < N; n++) for (int e = 0; e < 12; e++) R.at[n][e] = (float)(t[n][e] * 0.5 + (t[(n + 1) % N][e] + t[(n + N - 1) % N][e]) * 0.25);
	}
}
/** `t` in strides from the left heel, `dir` where the feet go (over the left is positive, seen from the chest), `low` how crouched. Adds to `out`. */
void Film::add(int arm, double dir, double low, double t, double k, float* out) const {
	if (ride.empty() || k <= 0) return; double d = dir / (PI / 4); d -= std::floor(d / 8) * 8; const double u = (t - std::floor(t)) * STEPS; const int a = (int)u % STEPS, b = (a + 1) % STEPS; const double f = u - std::floor(u);
	auto one = [&](int clip, double w, int n = 12) { if (w <= 0) return; const Ride& R = ride[(size_t)(clip - first)]; for (int e = 0; e < n; e++) out[e] += (float)(((double)R.at[a][e] * (1 - f) + (double)R.at[b][e] * f) * w * k); };
	const int i = (int)d % 8; const double g = d - std::floor(d); one(step[arm][0][i], (1 - low) * (1 - g)); one(step[arm][0][(i + 1) % 8], (1 - low) * g); const double q = d / 2; const int c = (int)q % 4; const double h = q - std::floor(q); one(crouch[c], low * (1 - h), 6); one(crouch[(c + 1) % 4], low * h, 6); // the crouched ones were filmed with empty hands
}
} // namespace hw
