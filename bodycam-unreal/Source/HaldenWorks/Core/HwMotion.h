// How a body moves: the measured gaits (gait.js), what makes one person move differently from the next (manner.js),
// the answer to a bullet that goes past (manner.js) and legs that own their feet (legs.js).
#pragma once
#include "HwRig.h"
namespace hw {
// Measured from the filmed clips: speed m/s, stride seconds, where the stride starts, and the part of the stride each foot is down for.
struct Gait { const char* n; double speed, dur, off; int strides; double down[2][2]; };
inline const Gait GAIT[5] = {{"walk", 1.012, 1.2, 0, 1, {{0.694, 1.333}, {0.25, 0.833}}}, {"walkfast", 1.495, 1.067, 0, 1, {{0.781, 1.312}, {0.219, 0.75}}}, {"run", 2.88, 0.733, 0, 1, {{0.864, 1.182}, {0.409, 0.636}}}, {"sprint", 5.839, 0.6, 0.965, 1, {{0.868, 1.166}, {0.368, 0.682}}}, {"limp", 0.713, 1.267, 0.457, 2, {{0.743, 1.283}, {0.223, 0.753}}}};
enum { G_WALK, G_FAST, G_RUN, G_SPRINT, G_LIMP };
/** Fourier series over a stride that starts when the left heel lands: right, up, forward in metres, then yaw left, pitch up, right side up in radians. Pairs are cosine, sine. */
inline const double CHEST[3][6][8] = {
	{{-0.006, -0.0023, 0.0008, 0.001, -0.0019, 0.001, -0.0001, -0.0003}, {-0.0021, -0.0006, -0.0078, -0.0096, -0.0002, 0.0001, 0.0008, 0.0025}, {0.0225, -0.0135, 0.0085, 0.0021, 0.0019, -0.001, 0.0005, -0.0019}, {0.0432, -0.0096, -0.0058, -0.0132, 0.0017, -0.0007, 0.0016, 0.0024}, {-0.0097, -0.0026, 0.0108, 0.0084, 0.0015, -0.0008, -0.0005, -0.0028}, {-0.0054, 0.0351, 0.005, -0.006, -0.0007, 0.0006, 0.0017, -0.0}},
	{{-0.0274, -0.0002, 0.0011, 0.0029, -0.0001, 0.0015, 0.0006, 0.0007}, {-0.0088, -0.0039, -0.0169, 0.0045, -0.0007, -0.0005, 0.0011, -0.0018}, {0.0032, -0.0031, 0.0105, -0.0089, 0.004, -0.0029, 0.0015, -0.0016}, {0.0819, -0.0173, 0.0051, -0.0109, 0.0011, -0.0053, -0.0024, -0.0008}, {-0.0212, 0.0017, -0.0013, -0.0077, -0.0028, -0.003, -0.0017, -0.0009}, {0.028, 0.0206, -0.0025, 0.0072, 0.0034, 0.0051, 0.0016, 0.0008}},
	{{-0.0372, 0.0243, 0.003, -0.0032, 0.0015, 0.0021, 0.0006, -0.0004}, {0.0024, -0.0029, 0.0048, -0.0418, -0.0022, 0.0014, 0.0033, 0.001}, {0.0042, 0.0088, -0.0239, -0.0146, 0.0022, 0.0012, 0.0021, -0.001}, {0.1497, -0.1047, -0.0123, 0.0122, -0.0065, -0.0094, -0.0023, 0.0019}, {0.0105, -0.0216, -0.0044, -0.0051, -0.0001, -0.0009, 0.0007, 0.0004}, {0.0745, 0.0701, 0.0003, -0.0107, -0.0093, 0.0061, -0.0024, -0.0006}}};
/** The chest at one point of the stride: adds six numbers, scaled by k. */
template <class F> void chest(int row, double t, double k, F* out) { double c1 = std::cos(t * TAU), s1 = std::sin(t * TAU); for (int i = 0; i < 6; i++) { double c = c1, s = s1, v = 0; for (int h = 0; h < 8; h += 2) { v += CHEST[row][i][h] * c + CHEST[row][i][h + 1] * s; double n = c * c1 - s * s1; s = s * c1 + c * s1; c = n; } out[i] += v * k; } }

/** How one person moves. Made once for the whole match, so that you could tell them apart from behind. */
struct Manner {
	double pace = 1, cad = 1, lean = 0, low = 0, roll = 1, twist = 1, bounce = 1, wide = 0, loose = 0, side = 0, head = 0; bool two = false; double hold[4] = {0, 0, 0, 0}, swing = 1, jumpy = 1, hand = 0;
	static Manner make() { Manner m; m.pace = rand(0.93, 1.08); m.cad = rand(0.90, 1.12); m.lean = rand(-0.07, 0.10); m.low = rand(0, 0.05); m.roll = rand(0.5, 1.7); m.twist = rand(0.5, 1.5); m.bounce = rand(0.7, 1.45); m.wide = rand(-0.004, 0.026); m.loose = rand(0.5, 1.4); m.side = rand(-0.035, 0.035); m.head = rand(-0.07, 0.08); m.two = chance(0.5); m.hold[0] = rand(-0.04, 0.07); m.hold[1] = rand(-0.09, 0.05); m.hold[2] = rand(-0.05, 0.03); m.hold[3] = rand(-0.2, 0.35); m.swing = rand(0.72, 1); m.jumpy = rand(0.72, 1.28); m.hand = rand(0.2, 1); return m; }
};

/** The body's own answer to a bullet, before any thinking: away from it, smaller, lower, and never the same twice. */
class Flinch {
public:
	enum { K, CURL, TUCK, ROLL, TWIST, TURN, SINK, SIDE, SHRUG, ONE, FOLD, N }; double heat = 0, used = 0;
	double k = 0, curl = 0, tuck = 0, roll = 0, twist = 0, turn = 0, sink = 0, side = 0, shrug = 0, one = 0, fold = 0;
	/** `kk` how close, `lat` metres to the side it went by (positive: their left), `high` level with the head or over it. Returns how hard it landed. */
	double add(double kk, double lat, bool high, const Manner& man) {
		kk = clamp(kk * man.jumpy * rand(0.8, 1.2) / (1 + used * 0.24), 0, 1); used = std::min(6.0, used + 1); heat = clamp(heat + 0.10 + kk * 0.42, 0, 1); if (kk < 0.07) return 0;
		for (auto& x : L) if (x.t < 0.18) { if (kk > x.k) x.k = kk; return 0; } // two at once are one fright
		double s; if (std::abs(lat) < 0.10) { s = chance(0.5) ? -1 : 1; s *= rand(0.2, 0.7); } else s = clamp(lat / 0.30, -1, 1); double up = high ? 1 : 0.35; if (L.size() > 2) L.erase(L.begin());
		J j; j.k = kk; j.wait = rand(0.05, 0.10); j.rise = rand(0.07, 0.12); j.hold = rand(0.02, 0.10); j.hold += kk * rand(0.04, 0.42); j.fall = rand(0.16, 0.42);
		j.v[K] = 1; j.v[CURL] = rand(0.18, 0.42) * (0.5 + 0.5 * up); j.v[TUCK] = rand(0.22, 0.48) * up; j.v[ROLL] = s * rand(0.18, 0.42); j.v[TWIST] = -s * rand(0.03, 0.18); j.v[TURN] = -s * rand(0.10, 0.50); j.v[SINK] = rand(0.12, 0.27) * up; j.v[SIDE] = -s * rand(0.04, 0.12); j.v[SHRUG] = rand(0.22, 0.48); j.v[ONE] = s * rand(0.05, 0.22); j.v[FOLD] = rand(0.4, 1); L.push_back(j); return kk;
	}
	void step(double dt) {
		heat = std::max(0.0, heat - dt * 0.105); used = std::max(0.0, used - dt * 0.45); double o[N] = {}; double* out[N] = {&k, &curl, &tuck, &roll, &twist, &turn, &sink, &side, &shrug, &one, &fold}; for (double* x : out) *x = 0; if (L.empty()) return;
		for (auto& x : L) { double t = (x.t += dt) - x.wait, e = t < 0 ? 0 : t < x.rise ? smooth(t / x.rise) : t < x.rise + x.hold ? 1 : std::exp(-(t - x.rise - x.hold) / x.fall); x.over = t > x.rise + x.hold + x.fall * 5; for (int n = 0; n < N; n++) o[n] += x.v[n] * x.k * e; }
		for (int n = 0; n < N; n++) *out[n] = o[n]; L.erase(std::remove_if(L.begin(), L.end(), [](const J& x) { return x.over; }), L.end());
		k = std::min(1.0, k); curl = std::min(0.5, curl); tuck = std::min(0.6, tuck); sink = std::min(0.30, sink); shrug = std::min(0.6, shrug); fold = std::min(1.0, fold); roll = clamp(roll, -0.4, 0.4); turn = clamp(turn, -0.6, 0.6);
	}
private:
	struct J { double t = 0, k = 0, wait = 0, rise = 0, hold = 0, fall = 0, v[N]; bool over = false; }; std::vector<J> L;
};

/**
 * Legs that belong to a person rather than to a clip. The stride is filmed; this decides where the feet really go.
 * A foot on the ground stays where it was put, walking sideways moves the feet sideways, turning on the spot takes steps,
 * and the pelvis sinks as far as the legs need it to.
 */
class Legs {
public:
	struct Ask { V3 pos; double yaw = 0, mv = 0, psi = 0, amp = 1, phase = 0; const double (*win)[2] = nullptr; double stance = 0; bool hot = false; double drop = 0; bool shifted = false; V3 shift; double splay = 0; std::function<void()> onFoot; double film = 0, dir = 0; }; // film: how much of the step was filmed going this way already (dir, from where they face over their left)
	struct Foot {
		int s; double g; Bone *T, *C, *F, *toe; double a, b; Q4 tq, cq, fq; V3 d0, d1, bend, ank, ball;
		bool on = false, skip = false, first = false, free = false; V3 P; double yaw = 0; V3 off; double offYaw = 0; V3 D; double dYaw = 0; V3 out; double outYaw = 0, lift = 0; bool stepping = false; double st = 0, sdur = 1, sup = 0, syaw = 0; V3 sfrom; V3 A; Q4 w;
	} feet[2];
	bool fresh = true; double sag = 0, wait = 0; V3 lean;
	explicit Legs(Rig& r) : rig(r) { for (int s = 0; s < 2; s++) { Foot& f = feet[s]; f.s = s; f.g = s ? -1 : 1; f.T = r.thigh[s]; f.C = r.calf[s]; f.F = r.foot[s]; f.toe = r.toe[s]; f.a = r.R(*f.T).p.dist(r.R(*f.C).p); f.b = r.R(*f.C).p.dist(r.R(*f.F).p); } }
	/** Takes the pose out of the clip before anything else bends the spine: the thighs hang from it. */
	void read(const V3& pos, double yaw) {
		Q4 q = Q4::axis(UP, -yaw);
		for (auto& f : feet) { V3 H = f.T->at(), K = f.C->at(), A = f.F->at(), T = f.toe->at(); f.d0 = q * (K - H); f.d1 = q * (A - K); f.ball = q * (T - A); f.ank = q * (A - pos); f.ank.y = A.y; V3 e = normV(A - H), h = K - H; f.bend = q * h.with(e, -h.dot(e)); f.tq = q * f.T->w.quat(); f.cq = q * f.C->w.quat(); f.fq = q * f.F->w.quat(); }
	}
	/** The feet are where a fall or a stumble left them: start from there. */
	void adopt(double yaw) { for (auto& f : feet) { f.out = f.toe->at(); f.outYaw = yaw; f.P = f.out; f.yaw = yaw; f.on = true; f.stepping = false; f.off = V3(); f.offYaw = 0; } fresh = false; }
	void solve(double dt, const Ask& o) {
		const double mv = o.mv, yaw = o.yaw; bool walking = mv > 0.4; double sp = std::sin(o.psi), cp = std::cos(o.psi), score = 1; Foot* worst = nullptr;
		for (auto& f : feet) {
			double x = f.ank.x, z = f.ank.z, still = 1 - mv, ext = o.psi * 0.42 * mv + f.g * (f.g > 0 ? 0.06 : 0.34) * o.stance * still;
			V3 a(lerp(x, x * (1 + 0.25 * std::abs(sp)) + sp * z * o.amp, mv) + f.g * 0.045 * o.stance * still, 0, lerp(z, cp * z * o.amp, mv) + f.g * 0.085 * o.stance * still); if (o.film > 0) { const double tx = std::sin(o.dir), tz = std::cos(o.dir), x0 = f.g * 0.09, d = ((x - x0) * tx + z * tz) * (o.amp - 1) * mv; a = lerpV(a, {x + tx * d + f.g * 0.045 * o.stance * still, 0, z + tz * d + f.g * 0.085 * o.stance * still}, o.film); } V3 b = V3(f.ball).setY(0); turnBy(b, ext); a.add(b); turnBy(a, yaw); f.D = (o.pos + a).setY(0); f.dYaw = yaw + ext; bool raised = f.ank.y > 0.142;
			if (fresh) { f.P = f.D; f.yaw = f.dYaw; f.on = true; f.stepping = false; f.off = V3(); f.offYaw = 0; f.out = f.D; f.outYaw = f.dYaw; }
			if (walking) {
				bool down = inside(o.phase, o.win[f.s]); f.stepping = false;
				if (f.on) { double er = f.P.dist(f.D); bool away = er > (f.first ? 0.46 : 0.26) || std::abs(angDiff(f.dYaw, f.yaw)) > 0.9; if (!down || away) { release(f); f.skip = away && down; f.first = false; } }
				else if (down) { if (!f.skip && f.off.len2() < 0.0036) plant(f, o); } else f.skip = false;
			} else if (!f.stepping) { if (f.on && raised) release(f); else if (!f.on) { if (raised) f.free = true; else if (f.free) { f.free = false; plant(f, o); } else begin(f, o, 0.7); } }
			if (f.stepping) { f.st += dt / f.sdur; double u = clamp(f.st, 0, 1), k = smoother(u); f.out = lerpV(f.sfrom, f.D, k); f.outYaw = f.syaw + angDiff(f.dYaw, f.syaw) * k; f.lift = std::sin(PI * std::pow(u, 0.8)) * f.sup; if (u >= 1) { f.stepping = false; plant(f, o); wait = rand(0.02, 0.09); } }
			else if (f.on) { f.out = f.P; f.outYaw = f.yaw; f.lift = damp(f.lift, 0, 18, dt); }
			else { double k = std::exp(-dt * (walking ? 9 : 6)); f.off.mul(k); f.offYaw *= k; f.out = f.D + f.off; f.outYaw = f.dYaw + f.offYaw; f.lift = damp(f.lift, 0, 12, dt); }
			if (!walking && f.on) { double er = f.P.dist(f.D) / 0.11 + std::abs(angDiff(f.dYaw, f.yaw)) / 0.42; if (er > score) { score = er; worst = &f; } }
		}
		fresh = false; wait = std::max(0.0, wait - dt); if (worst && !feet[0].stepping && !feet[1].stepping && (wait <= 0 || score > 3)) begin(*worst, o, 1); // one foot at a time, the one that is furthest out
		V3 a; if (feet[0].stepping || feet[1].stepping) { Foot &l = feet[0].stepping ? feet[0] : feet[1], &other = feet[0].stepping ? feet[1] : feet[0]; a = (other.out - o.pos).setY(0); double n = a.len(); a.mul(n > 0.16 ? 0.16 / n : 1).mul(0.30 * std::sin(PI * clamp(l.st, 0, 1))); }
		if (o.shifted) a.add(o.shift); lean.x = damp(lean.x, a.x, 11, dt); lean.z = damp(lean.z, a.z, 11, dt); // weight over the leg that stays, off the bad one
		Bone &P = *rig.pelvis, &up = *P.parent; double need = 0;
		for (auto& f : feet) { Q4 q = Q4::axis(UP, f.outYaw); f.w = q * f.fq; V3 b = q * f.ball; f.A = {f.out.x - b.x, f.ank.y + f.lift, f.out.z - b.z}; V3 h = f.T->at() + lean; h.y -= o.drop; double m = (f.a + f.b) * 0.992, dx = h.x - f.A.x, dz = h.z - f.A.z, h2 = m * m - dx * dx - dz * dz, top = f.A.y + std::sqrt(std::max(0.05, h2)); need = std::max(need, h.y - top); }
		need = std::min(need, 0.22); sag = need > sag ? damp(sag, need, 45, dt) : damp(sag, need, 9, dt);
		V3 e, h; Q4 q; up.w.split(e, q, h); V3 g = q.inv() * V3(lean).setY(-o.drop - sag); P.p.add({g.x / h.x, g.y / h.y, g.z / h.z}); P.world(); for (auto& f : feet) leg(f, yaw, o.splay);
	}
private:
	Rig& rig;
	static bool inside(double t, const double* w) { t = std::fmod(std::fmod(t, 1) + 1, 1); return (t >= w[0] && t <= w[1]) || (t + 1 >= w[0] && t + 1 <= w[1]); }
	static void turnBy(V3& v, double yaw) { double s = std::sin(yaw), k = std::cos(yaw), x = v.x * k + v.z * s; v.z = -v.x * s + v.z * k; v.x = x; }
	void plant(Foot& f, const Ask& o) { f.on = true; f.P = f.out; f.yaw = f.outYaw; f.off = V3(); f.offYaw = 0; if (o.onFoot) o.onFoot(); }
	void release(Foot& f) { f.on = false; f.off = f.out - f.D; f.offYaw = angDiff(f.outYaw, f.dYaw); }
	void begin(Foot& f, const Ask& o, double k) { double er = f.out.dist(f.D); f.on = false; f.free = false; f.stepping = true; f.st = 0; f.sdur = (o.hot ? 0.23 : 0.33) * k * rand(0.92, 1.12) * (1 + std::min(0.35, er * 0.5)); f.sup = 0.035 + std::min(0.06, er * 0.16); f.sfrom = f.out; f.syaw = f.outYaw; }
	/** Two bones from the hip to the ankle, keeping the knee and the twist the clip had. */
	void leg(Foot& f, double yaw, double splay) {
		double yl = yaw + angDiff(f.outYaw, yaw) * 0.55; V3 H = f.T->at(), D = f.A - H; double L = clamp(D.len(), 0.25, (f.a + f.b) * 0.9985); D.norm(); Q4 q = Q4::axis(UP, yl);
		double k = clamp((f.a * f.a + L * L - f.b * f.b) / (2 * f.a * L), -1, 1); V3 pole = q * (V3(f.g * splay, 0, 0.05) + f.bend); pole.addK(D, -pole.dot(D)).norm(); V3 K = H.with(D, f.a * k).with(pole, f.a * std::sqrt(std::max(0.0, 1 - k * k)));
		Q4 tq = Q4::between(q * normV(f.d0), normV(K - H)) * q * f.tq, cq = Q4::between(q * normV(f.d1), normV(H.with(D, L) - K)) * q * f.cq; rig.setWorld(*f.T, tq); rig.setWorld(*f.C, cq); rig.setWorld(*f.F, f.w); f.F->world();
	}
};
} // namespace hw
