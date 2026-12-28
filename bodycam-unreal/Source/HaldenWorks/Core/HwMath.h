// The maths the web game runs on, with the same names, the same conventions (metres, y up, right handed,
// quaternions x y z w) and the same results, so that its code could be carried over line by line and be compared number for number.
// Nothing in Core knows about Unreal. Unreal position in cm = (x, z, y) * 100; see HwBridge.h for rotations.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#undef check
#undef verify
#undef near
#undef far
#undef small
#undef min
#undef max
#undef PI
#undef TEXT
#undef interface
#undef E

namespace hw {
constexpr double PI = 3.14159265358979323846, TAU = PI * 2, INF = 1e300;

// ------------------------------------------------------------ chance: the same generator the comparison tests put into the web game
struct Dice { uint32_t s = 1; double next() { s += 0x6D2B79F5u; uint32_t t = (s ^ (s >> 15)) * (1u | s); t = (t + ((t ^ (t >> 7)) * (61u | t))) ^ t; return (double)(t ^ (t >> 14)) / 4294967296.0; } };
extern Dice dice;
inline double rnd() { return dice.next(); }
inline double rand(double a = 1) { return rnd() * a; }
inline double rand(double a, double b) { return a + rnd() * (b - a); }
inline bool chance(double p) { return rnd() < p; }
template <class T> const T& pick(const std::vector<T>& a) { return a[(size_t)(rnd() * (double)a.size())]; }
inline const char* pick(std::initializer_list<const char*> a) { return a.begin()[(size_t)(rnd() * (double)a.size())]; }
inline double gauss() { double s = 0; for (int i = 0; i < 6; i++) s += rnd(); return (s - 3) / 0.7071; }

// ------------------------------------------------------------ small helpers (util.js)
inline double clamp(double x, double a, double b) { return std::max(a, std::min(b, x)); }
inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
inline double damp(double a, double b, double rate, double dt) { return a + (b - a) * (1 - std::exp(-rate * dt)); }
inline double smooth(double t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }
inline double smoother(double t) { t = clamp(t, 0, 1); return t * t * t * (t * (t * 6 - 15) + 10); }
inline double angDiff(double a, double b) { double d = std::fmod(a - b, TAU); if (d > PI) d -= TAU; if (d < -PI) d += TAU; return d; }
inline double sign(double x) { return x > 0 ? 1 : x < 0 ? -1 : 0; }
inline double hypot2(double x, double y) { return std::sqrt(x * x + y * y); }
inline double hash1(double n) { double s = std::sin(n * 127.1) * 43758.5453; return s - std::floor(s); }
inline double noise1(double t, double seed = 0) { double i = std::floor(t), f = t - i, u = f * f * (3 - 2 * f); return lerp(hash1(i + seed * 57.3), hash1(i + 1 + seed * 57.3), u) * 2 - 1; }
inline double fract(double x) { return x - std::floor(x); }

struct Spring {
	double k = 0, c = 0, x = 0, v = 0; Spring() {} Spring(double k_, double c_) : k(k_), c(c_) {}
	double step(double dt, double goal = 0) { int n = std::max(1, (int)std::ceil(dt * 240)); double h = dt / n; for (int i = 0; i < n; i++) { v += ((goal - x) * k - v * c) * h; x += v * h; } return x; }
	void kick(double w) { v += w; }
};
struct Key { double t = 0; std::vector<double> v; };
/** Piecewise track, eased between keys. */
template <class F> void track(const std::vector<Key>& K, double t, F* out) {
	size_t i = 0; while (i < K.size() - 1 && K[i + 1].t <= t) i++;
	const Key &a = K[i], &b = K[std::min(i + 1, K.size() - 1)]; double k = &a == &b ? 0 : smooth((t - a.t) / (b.t - a.t)); for (size_t j = 0; j < a.v.size(); j++) out[j] = (F)lerp(a.v[j], b.v[j], k);
}
/** Chases an angle the way a joint does: it has to get moving, and it has to stop again. */
struct Swing { double v = 0; };
inline double swing(Swing& S, double x, double goal, double w, double z, double top, double dt) { int n = std::max(1, (int)std::ceil(dt * 120)); double h = dt / n; for (int i = 0; i < n; i++) { S.v = clamp(S.v + (angDiff(goal, x) * w * w - 2 * z * w * S.v) * h, -top, top); x += S.v * h; } return x; }

struct Q4; struct M4;
struct V3 {
	double x = 0, y = 0, z = 0; constexpr V3() {} constexpr V3(double a, double b, double c) : x(a), y(b), z(c) {}
	V3& set(double a, double b, double c) { x = a; y = b; z = c; return *this; } V3& copy(const V3& o) { return *this = o; }
	V3& add(const V3& o) { x += o.x; y += o.y; z += o.z; return *this; } V3& sub(const V3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
	V3& mul(double k) { x *= k; y *= k; z *= k; return *this; } V3& div(double k) { return mul(1 / k); } V3& neg() { x = -x; y = -y; z = -z; return *this; }
	V3& addK(const V3& o, double k) { x += o.x * k; y += o.y * k; z += o.z * k; return *this; }
	V3& setX(double a) { x = a; return *this; } V3& setY(double a) { y = a; return *this; } V3& setZ(double a) { z = a; return *this; }
	double dot(const V3& o) const { return x * o.x + y * o.y + z * o.z; } double len2() const { return dot(*this); } double len() const { return std::sqrt(len2()); }
	double dist2(const V3& o) const { double a = x - o.x, b = y - o.y, c = z - o.z; return a * a + b * b + c * c; } double dist(const V3& o) const { return std::sqrt(dist2(o)); }
	V3& norm() { double l = len(); return mul(1 / (l != 0 ? l : 1)); }
	V3& lerp(const V3& o, double t) { x += (o.x - x) * t; y += (o.y - y) * t; z += (o.z - z) * t; return *this; }
	V3 cross(const V3& b) const { return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x}; }
	V3 with(const V3& o, double k) const { return {x + o.x * k, y + o.y * k, z + o.z * k}; }
	V3& app(const Q4& q); V3& app(const M4& m); // apply a rotation, apply a matrix
	V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; } V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; } V3 operator*(double k) const { return {x * k, y * k, z * k}; } V3 operator-() const { return {-x, -y, -z}; }
};
inline V3 lerpV(const V3& a, const V3& b, double t) { return V3(a).lerp(b, t); }
inline V3 normV(V3 v) { return v.norm(); }
inline constexpr V3 UP{0, 1, 0}; // constant from the very start: other files build their own constants from it

struct Q4 {
	double x = 0, y = 0, z = 0, w = 1; constexpr Q4() {} constexpr Q4(double a, double b, double c, double d) : x(a), y(b), z(c), w(d) {}
	double dot(const Q4& o) const { return x * o.x + y * o.y + z * o.z + w * o.w; }
	Q4& norm() { double l = std::sqrt(dot(*this)); if (l == 0) { x = y = z = 0; w = 1; } else { l = 1 / l; x *= l; y *= l; z *= l; w *= l; } return *this; }
	Q4 inv() const { return {-x, -y, -z, w}; }
	Q4 operator*(const Q4& b) const { return {x * b.w + w * b.x + y * b.z - z * b.y, y * b.w + w * b.y + z * b.x - x * b.z, z * b.w + w * b.z + x * b.y - y * b.x, w * b.w - x * b.x - y * b.y - z * b.z}; }
	Q4& slerp(const Q4& q, double t) {
		double X = q.x, Y = q.y, Z = q.z, W = q.w, d = dot(q); if (d < 0) { X = -X; Y = -Y; Z = -Z; W = -W; d = -d; } double s = 1 - t;
		if (d < 0.9995) { double th = std::acos(d), sn = std::sin(th); s = std::sin(s * th) / sn; t = std::sin(t * th) / sn; x = x * s + X * t; y = y * s + Y * t; z = z * s + Z * t; w = w * s + W * t; }
		else { x = x * s + X * t; y = y * s + Y * t; z = z * s + Z * t; w = w * s + W * t; norm(); } return *this;
	}
	double angleTo(const Q4& q) const { return 2 * std::acos(std::abs(clamp(dot(q), -1, 1))); }
	static Q4 axis(const V3& a, double an) { double h = an / 2, s = std::sin(h); return {a.x * s, a.y * s, a.z * s, std::cos(h)}; }
	static Q4 yxz(double x, double y, double z) { double c1 = std::cos(x / 2), c2 = std::cos(y / 2), c3 = std::cos(z / 2), s1 = std::sin(x / 2), s2 = std::sin(y / 2), s3 = std::sin(z / 2); return {s1 * c2 * c3 + c1 * s2 * s3, c1 * s2 * c3 - s1 * c2 * s3, c1 * c2 * s3 - s1 * s2 * c3, c1 * c2 * c3 + s1 * s2 * s3}; }
	static Q4 xyz(double x, double y, double z) { double c1 = std::cos(x / 2), c2 = std::cos(y / 2), c3 = std::cos(z / 2), s1 = std::sin(x / 2), s2 = std::sin(y / 2), s3 = std::sin(z / 2); return {s1 * c2 * c3 + c1 * s2 * s3, c1 * s2 * c3 - s1 * c2 * s3, c1 * c2 * s3 + s1 * s2 * c3, c1 * c2 * c3 - s1 * s2 * s3}; }
	static Q4 between(const V3& a, const V3& b) { double r = a.dot(b) + 1; Q4 q; if (r < 1e-8) { if (std::abs(a.x) > std::abs(a.z)) q = {-a.y, a.x, 0, 0}; else q = {0, -a.z, a.y, 0}; } else q = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x, r}; return q.norm(); }
	static Q4 rot(const M4& m); // from a matrix without scale
};
inline Q4 slerpQ(const Q4& a, const Q4& b, double t) { return Q4(a).slerp(b, t); }

/** Column major like three.js: e[12..14] is the position. */
struct M4 {
	double e[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
	V3 pos() const { return {e[12], e[13], e[14]}; }
	static M4 comp(const V3& p, const Q4& q, const V3& s = V3(1, 1, 1)) {
		M4 m; double x2 = q.x + q.x, y2 = q.y + q.y, z2 = q.z + q.z, xx = q.x * x2, xy = q.x * y2, xz = q.x * z2, yy = q.y * y2, yz = q.y * z2, zz = q.z * z2, wx = q.w * x2, wy = q.w * y2, wz = q.w * z2;
		m.e[0] = (1 - (yy + zz)) * s.x; m.e[1] = (xy + wz) * s.x; m.e[2] = (xz - wy) * s.x; m.e[4] = (xy - wz) * s.y; m.e[5] = (1 - (xx + zz)) * s.y; m.e[6] = (yz + wx) * s.y; m.e[8] = (xz + wy) * s.z; m.e[9] = (yz - wx) * s.z; m.e[10] = (1 - (xx + yy)) * s.z; m.e[12] = p.x; m.e[13] = p.y; m.e[14] = p.z; return m;
	}
	static M4 basis(const V3& x, const V3& y, const V3& z) { M4 m; m.e[0] = x.x; m.e[1] = x.y; m.e[2] = x.z; m.e[4] = y.x; m.e[5] = y.y; m.e[6] = y.z; m.e[8] = z.x; m.e[9] = z.y; m.e[10] = z.z; return m; }
	static M4 lookAt(const V3& eye, const V3& at, const V3& up) { V3 z = eye - at; if (z.len2() == 0) z.z = 1; z.norm(); V3 x = up.cross(z); if (x.len2() == 0) { if (std::abs(up.z) == 1) z.x += 0.0001; else z.z += 0.0001; z.norm(); x = up.cross(z); } x.norm(); return basis(x, z.cross(x), z); }
	M4 operator*(const M4& b) const { M4 r; for (int c = 0; c < 4; c++) for (int i = 0; i < 4; i++) r.e[c * 4 + i] = e[i] * b.e[c * 4] + e[4 + i] * b.e[c * 4 + 1] + e[8 + i] * b.e[c * 4 + 2] + e[12 + i] * b.e[c * 4 + 3]; return r; }
	double det3() const { return e[0] * (e[5] * e[10] - e[6] * e[9]) - e[4] * (e[1] * e[10] - e[2] * e[9]) + e[8] * (e[1] * e[6] - e[2] * e[5]); }
	M4 inv() const { // affine only, which is all there is here
		M4 r; double d = det3(); if (d == 0) { std::memset(r.e, 0, sizeof r.e); return r; } d = 1 / d;
		r.e[0] = (e[5] * e[10] - e[9] * e[6]) * d; r.e[4] = (e[8] * e[6] - e[4] * e[10]) * d; r.e[8] = (e[4] * e[9] - e[8] * e[5]) * d;
		r.e[1] = (e[9] * e[2] - e[1] * e[10]) * d; r.e[5] = (e[0] * e[10] - e[8] * e[2]) * d; r.e[9] = (e[8] * e[1] - e[0] * e[9]) * d;
		r.e[2] = (e[1] * e[6] - e[5] * e[2]) * d; r.e[6] = (e[4] * e[2] - e[0] * e[6]) * d; r.e[10] = (e[0] * e[5] - e[4] * e[1]) * d;
		for (int i = 0; i < 3; i++) r.e[12 + i] = -(r.e[i] * e[12] + r.e[4 + i] * e[13] + r.e[8 + i] * e[14]); return r;
	}
	void split(V3& p, Q4& q, V3& s) const {
		p = pos(); double d = det3(); if (d == 0) { s = {1, 1, 1}; q = Q4(); return; }
		s = {std::sqrt(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]), std::sqrt(e[4] * e[4] + e[5] * e[5] + e[6] * e[6]), std::sqrt(e[8] * e[8] + e[9] * e[9] + e[10] * e[10])}; if (d < 0) s.x = -s.x;
		M4 m = *this; for (int i = 0; i < 3; i++) { m.e[i] /= s.x; m.e[4 + i] /= s.y; m.e[8 + i] /= s.z; } q = Q4::rot(m);
	}
	Q4 quat() const { V3 p, s; Q4 q; split(p, q, s); return q; }
};
inline Q4 Q4::rot(const M4& M) {
	const double *t = M.e, a = t[0], b = t[4], c = t[8], d = t[1], e = t[5], f = t[9], g = t[2], h = t[6], i = t[10], tr = a + e + i; Q4 q;
	if (tr > 0) { double s = 0.5 / std::sqrt(tr + 1); q = {(h - f) * s, (c - g) * s, (d - b) * s, 0.25 / s}; }
	else if (a > e && a > i) { double s = 2 * std::sqrt(1 + a - e - i); q = {0.25 * s, (b + d) / s, (c + g) / s, (h - f) / s}; }
	else if (e > i) { double s = 2 * std::sqrt(1 + e - a - i); q = {(b + d) / s, 0.25 * s, (f + h) / s, (c - g) / s}; }
	else { double s = 2 * std::sqrt(1 + i - a - e); q = {(c + g) / s, (f + h) / s, 0.25 * s, (d - b) / s}; } return q;
}
inline V3& V3::app(const Q4& q) { double tx = 2 * (q.y * z - q.z * y), ty = 2 * (q.z * x - q.x * z), tz = 2 * (q.x * y - q.y * x), X = x + q.w * tx + q.y * tz - q.z * ty, Y = y + q.w * ty + q.z * tx - q.x * tz, Z = z + q.w * tz + q.x * ty - q.y * tx; return set(X, Y, Z); }
inline V3& V3::app(const M4& m) { const double* e = m.e; return set(e[0] * x + e[4] * y + e[8] * z + e[12], e[1] * x + e[5] * y + e[9] * z + e[13], e[2] * x + e[6] * y + e[10] * z + e[14]); }
inline V3 operator*(const Q4& q, const V3& v) { return V3(v).app(q); }
inline V3 operator*(const M4& m, const V3& v) { return V3(v).app(m); }
/** Pitch, yaw and roll of a rotation in the order YXZ. */
inline V3 eulerYXZ(const Q4& q) { M4 m = M4::comp(V3(), q); const double* e = m.e; V3 r; r.x = std::asin(-clamp(e[9], -1, 1)); if (std::abs(e[9]) < 0.9999999) { r.y = std::atan2(e[8], e[10]); r.z = std::atan2(e[1], e[5]); } else { r.y = std::atan2(-e[2], e[0]); r.z = 0; } return r; }
/** Rotation whose X axis is `x` and whose Z axis is `z` made perpendicular to it. */
inline Q4 basisQ(const V3& x, const V3& z) { V3 X = normV(x), Z = normV(z.with(X, -z.dot(X))); return Q4::rot(M4::basis(X, Z.cross(X), Z)); }
/** Closest approach of a ray to a segment: distance, and how far along the ray. */
struct Pass { double d, t; };
inline Pass raySeg(const V3& o, const V3& d, const V3& p, const V3& s) {
	V3 u = s - p, w = o - p; double B = d.dot(u), C = u.dot(u), D = d.dot(w), G = u.dot(w), den = C - B * B, k = den > 1e-6 ? clamp((G - B * D) / den, 0, 1) : 0.5, t = std::max(0.0, B * k - D);
	return {(w.with(d, t).with(u, -k)).len(), t};
}
} // namespace hw
