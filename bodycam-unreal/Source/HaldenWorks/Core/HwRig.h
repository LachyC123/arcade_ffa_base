// Skeletons, the filmed clips and how they are mixed, two-bone arm IK and finger posing (ik.js, and the parts of three.js it stood on).
#pragma once
#include "HwJson.h"
namespace hw {
struct Bone {
	std::string name; Bone* parent = nullptr; std::vector<Bone*> kids; V3 p; Q4 q; V3 s{1, 1, 1}; M4 m, w; int id = -1; bool finger = false;
	void local() { m = M4::comp(p, q, s); }
	void world(bool deep = true) { local(); w = parent ? parent->w * m : m; if (deep) for (Bone* k : kids) k->world(); } // updateMatrixWorld
	void up() { if (parent) parent->up(); local(); w = parent ? parent->w * m : m; } // updateWorldMatrix(true, false)
	V3 at() const { return w.pos(); } Q4 worldQ() { up(); return w.quat(); }
};
struct Rest { V3 p; Q4 q, local; };
struct BodyData { struct B { std::string name; int parent; V3 p; Q4 q; V3 s; }; std::vector<B> bones; };
struct Clip { struct T { std::string bone; bool rot; std::vector<float> t, v; }; std::string name; double dur = 0; std::vector<T> tracks; double speed = 0, off = 0, down[2][2] = {}; int strides = 1; }; // the last four only for steps: metres a second, where the stride starts, when each foot is down
/** Where the motion captured soldiers are among the clips: pistol or rifle, walking or jogging, eight ways round from straight ahead over their left. */
struct Film { bool on = false; int step[2][2][8] = {}, crouch[4] = {}, idle[2] = {}, first = 0; static constexpr int STEPS = 24; struct Ride { float at[STEPS][12] = {}; }; std::vector<Ride> ride; void add(int arm, double dir, double low, double t, double k, float* out) const; }; // ride: what the chest (6) and the hand with the gun (6) do in one stride: right, up, on, yaw, pitch, roll
struct People {
	std::map<std::string, BodyData> bodies; std::vector<Clip> clips; // in the order of their names
	bool load(const std::vector<uint8_t>& f) {
		if (f.size() < 8 || std::memcmp(f.data(), "HWB1", 4)) return false; uint32_t n; std::memcpy(&n, f.data() + 4, 4); if (8 + (size_t)n > f.size()) return false; Json h = Json::parse(std::string((const char*)f.data() + 8, n)); const uint8_t* fl = f.data() + 8 + n; size_t count = (f.size() - 8 - n) / 4;
		auto take = [&](const Json& r) { size_t at = (size_t)r[0].n(), c = (size_t)r[1].n(); std::vector<float> o; if (at + c <= count) { o.resize(c); std::memcpy(o.data(), fl + at * 4, c * 4); } return o; };
		for (auto& b : h["bodies"].map) { BodyData d; for (auto& r : b.second.list) d.bones.push_back({r[0].str, (int)r[1].n(), {r[2].n(), r[3].n(), r[4].n()}, {r[5].n(), r[6].n(), r[7].n(), r[8].n()}, {r[9].n(), r[10].n(), r[11].n()}}); bodies[b.first] = d; }
		for (auto& c : h["clips"].map) { Clip k; k.name = c.first; k.dur = c.second["dur"].n(); for (auto& t : c.second["tracks"].list) k.tracks.push_back({t[0].str, t[1].str == "q", take(t[2]), take(t[3])}); clips.push_back(std::move(k)); } return !bodies.empty() && !clips.empty();
	}
	Film film; void learnRide();
	/** The motion captured soldiers (Tools/moves). Without them everything still works, on the older clips. */
	bool more(const std::vector<uint8_t>& f) {
		if (f.size() < 8 || std::memcmp(f.data(), "HWB1", 4) || clips.empty()) return false; uint32_t n; std::memcpy(&n, f.data() + 4, 4); if (8 + (size_t)n > f.size()) return false; Json h = Json::parse(std::string((const char*)f.data() + 8, n)); const uint8_t* fl = f.data() + 8 + n; size_t count = (f.size() - 8 - n) / 4; film.first = (int)clips.size();
		auto take = [&](const Json& r) { size_t at = (size_t)r[0].n(), c = (size_t)r[1].n(); std::vector<float> o; if (at + c <= count) { o.resize(c); std::memcpy(o.data(), fl + at * 4, c * 4); } return o; };
		for (auto& c : h["clips"].map) { Clip k; const Json& J = c.second; k.name = c.first; k.dur = J["dur"].n(); k.speed = J["speed"].n(); k.off = J["off"].n(); k.strides = std::max(1, (int)J["strides"].n()); for (size_t s = 0; s < 2; s++) for (size_t i = 0; i < 2; i++) if (J["down"].list.size() == 2) k.down[s][i] = J["down"][s][i].n(); for (auto& t : J["tracks"].list) { k.tracks.push_back({t[0].str, t[1].str == "q", take(t[2]), take(t[3])}); if (k.tracks.back().t.empty() || k.tracks.back().v.empty()) return false; } clips.push_back(std::move(k)); }
		static const char *const W[2] = {"Pistol_", "Rifle_"}, *const G[2] = {"Walk_", "Jog_"}, *const D[8] = {"Fwd", "Fwd_Left", "Left", "Bwd_Left", "Bwd", "Bwd_Right", "Right", "Fwd_Right"}; bool all = true;
		for (int w = 0; w < 2; w++) { film.idle[w] = clip(std::string(W[w]) + "Idle"); all = all && film.idle[w] >= 0; for (int g = 0; g < 2; g++) for (int d = 0; d < 8; d++) { const int i = clip(std::string(W[w]) + G[g] + D[d]); film.step[w][g][d] = i; all = all && i >= 0 && clips[(size_t)i].down[0][1] > 0; } }
		for (int d = 0; d < 4; d++) { film.crouch[d] = clip(std::string("Crouch_Walk_") + D[d * 2]); all = all && film.crouch[d] >= 0; } film.on = all; if (all) learnRide(); return all;
	}
	int clip(const std::string& n) const { for (size_t i = 0; i < clips.size(); i++) if (clips[i].name == n) return (int)i; return -1; }
};
using Three = double[3]; struct Hand { double curl[4][3]; double thumb[3][3]; };

class Rig {
public:
	Bone root; std::vector<std::unique_ptr<Bone>> list; std::vector<Rest> rest; std::unordered_map<std::string, int> ids;
	struct Arm { int side; Bone *U, *F, *H; double a, b; Q4 iU, iF, handRest, iHand; V3 f, s; } arms[2]; // 0 left, 1 right
	explicit Rig(const BodyData& d) {
		for (auto& b : d.bones) { auto o = std::make_unique<Bone>(); o->name = b.name; o->p = b.p; o->q = b.q; o->s = b.s; o->id = (int)list.size(); o->finger = b.name.find("Finger") != std::string::npos; o->parent = b.parent < 0 ? &root : list[(size_t)b.parent].get(); o->parent->kids.push_back(o.get()); ids[b.name] = o->id; list.push_back(std::move(o)); }
		root.world(); for (auto& b : list) { Rest r; V3 s; b->w.split(r.p, r.q, s); r.local = b->q; rest.push_back(r); }
		for (int i = 0; i < 2; i++) if (has(sd(i, "Hand"))) arm(i); cache();
	}
	Rig(const Rig&) = delete; Rig& operator=(const Rig&) = delete;
	static std::string sd(int side, const char* n) { return std::string(side ? "R_" : "L_") + n; }
	bool has(const std::string& n) const { return ids.count(n) > 0; } Bone* find(const std::string& n) { auto i = ids.find(n); return i == ids.end() ? nullptr : list[(size_t)i->second].get(); }
	Bone& B(const std::string& n) { return *find(n); } const Rest& R(const std::string& n) const { return rest[(size_t)ids.at(n)]; } const Rest& R(const Bone& b) const { return rest[(size_t)b.id]; }
	Bone *pelvis = nullptr, *spine = nullptr, *spine1 = nullptr, *spine2 = nullptr, *neck = nullptr, *head = nullptr, *clav[2] = {}, *upper[2] = {}, *fore[2] = {}, *hand[2] = {}, *thigh[2] = {}, *calf[2] = {}, *foot[2] = {}, *toe[2] = {};

	/** Hand rotation that points the knuckles along f with the index side towards s. */
	Q4 handQuat(int side, const V3& f, const V3& s) const { return basisQ(f, s) * arms[side].iHand; }
	void setWorld(Bone& b, const Q4& q) { b.q = b.parent->w.quat().inv() * q; b.local(); b.w = b.parent->w * b.m; }
	V3 solve(int side, const V3& target, const Q4& handQ, const V3& pole) {
		Arm& A = arms[side]; A.U->parent->up(); A.U->w = A.U->parent->w * A.U->m; V3 S = A.U->at(), D = target - S; double L = std::min(D.len(), (A.a + A.b) * 0.998); V3 d = D.norm();
		double c = clamp((A.a * A.a + L * L - A.b * A.b) / (2 * A.a * L), -1, 1); V3 p = normV(pole.with(d, -pole.dot(d))), E1 = S.with(d, A.a * c).with(p, A.a * std::sqrt(1 - c * c)), T = S.with(d, L), dU = normV(E1 - S), dF = normV(T - E1), n = dU.cross(dF).norm();
		Q4 qU = basisQ(dU, n) * A.iU, qF = basisQ(dF, n) * A.iF, natural = qF * R(*A.F).q.inv() * A.handRest, dl = handQ * natural.inv(); // share the wrist's roll with the forearm so the sleeve does not candy-wrap
		double tw = 2 * std::atan2(dl.x * dF.x + dl.y * dF.y + dl.z * dF.z, dl.w); if (tw > PI) tw -= TAU; if (tw < -PI) tw += TAU; qF = Q4::axis(dF, tw * 0.45) * qF; setWorld(*A.U, qU); setWorld(*A.F, qF); setWorld(*A.H, handQ); return E1;
	}
	/** curls: index, middle, ring, little, each base, mid, tip in degrees towards the palm. thumb: three directions, forward, indexwards, palmwards. splay: degrees the index finger spreads. */
	void fingers(int side, const double curls[4][3], const double thumb[3][3], double splay = 0) {
		const Arm& A = arms[side]; double sg = side ? 1 : -1, rad = PI / 180; V3 axis = A.s * sg, palm = axis.cross(A.f); const Q4 hr = R(*A.H).q;
		for (int i = 0; i < 5; i++) { Q4 parentNew = hr, acc; for (int j = 0; j < 3; j++) { Bone* b = fing[side][i][j]; if (!b) continue;
			if (i == 0) { const V3 &a = R(*fing[side][0][std::min(j, 1)]).p, &c = R(*fing[side][0][std::min(j, 1) + 1]).p; const double* t = thumb[j]; acc = Q4::between(normV(c - a), normV((A.f * t[0]).with(A.s, t[1]).with(palm, t[2]))); }
			else { acc = Q4::axis(axis, curls[i - 1][j] * rad) * acc; if (i == 1 && j == 0 && splay != 0) acc = Q4::axis(A.f.cross(A.s), splay * rad) * acc; }
			Q4 nw = acc * R(*b).q; b->q = parentNew.inv() * nw; parentNew = nw; } }
	}
	void fingers(int side, const Hand& h, double splay = 0) { fingers(side, h.curl, h.thumb, splay); }
private:
	Bone* fing[2][5][3] = {};
	void arm(int i) {
		V3 U = R(sd(i, "UpperArm")).p, F = R(sd(i, "Forearm")).p, H = R(sd(i, "Hand")).p, dU = F - U, dF = H - F, n = dU.cross(dF).norm(), f = normV(R(sd(i, "Finger2")).p - H), s = R(sd(i, "Finger1")).p - R(sd(i, "Finger4")).p; s.addK(f, -s.dot(f)).norm();
		arms[i] = {i, &B(sd(i, "UpperArm")), &B(sd(i, "Forearm")), &B(sd(i, "Hand")), dU.len(), dF.len(), basisQ(dU, n).inv() * R(sd(i, "UpperArm")).q, basisQ(dF, n).inv() * R(sd(i, "Forearm")).q, R(sd(i, "Hand")).q, basisQ(f, s).inv() * R(sd(i, "Hand")).q, f, s};
	}
	void cache() {
		pelvis = find("Pelvis"); spine = find("Spine"); spine1 = find("Spine1"); spine2 = find("Spine2"); neck = find("Neck"); head = find("Head");
		for (int i = 0; i < 2; i++) { clav[i] = find(sd(i, "Clavicle")); upper[i] = find(sd(i, "UpperArm")); fore[i] = find(sd(i, "Forearm")); hand[i] = find(sd(i, "Hand")); thigh[i] = find(sd(i, "Thigh")); calf[i] = find(sd(i, "Calf")); foot[i] = find(sd(i, "Foot")); toe[i] = find(sd(i, "Toe0"));
			for (int f = 0; f < 5; f++) for (int j = 0; j < 3; j++) fing[i][f][j] = find(sd(i, "Finger") + std::to_string(f) + (j ? std::to_string(j) : "")); }
	}
};

/** Plays all the clips at once on one skeleton, each with its own weight, blended the way three.js blends them. */
class Mixer {
public:
	struct Act { const Clip* clip; double time = 0, weight = 0, scale = 1; std::vector<Bone*> to; std::vector<size_t> hint; };
	std::vector<Act> acts;
	Mixer(Rig& r, const People& p) : rig(r) { slots.resize(r.list.size() * 2); for (auto& c : p.clips) { Act a; a.clip = &c; for (auto& t : c.tracks) a.to.push_back(r.find(t.bone)); a.hint.assign(c.tracks.size(), 0); acts.push_back(a); } for (auto& b : r.list) { orig.push_back(*b); orig.back().kids.clear(); } }
	void update(double dt) {
		for (auto& s : slots) s.w = 0;
		for (auto& a : acts) {
			double t = a.time + dt * a.scale; if (t >= a.clip->dur || t < 0) t -= a.clip->dur * std::floor(t / a.clip->dur); a.time = t; if (!(a.weight > 0)) continue;
			for (size_t i = 0; i < a.to.size(); i++) { Bone* b = a.to[i]; if (!b) continue; const Clip::T& tr = a.clip->tracks[i]; Slot& s = slots[(size_t)b->id * 2 + (tr.rot ? 0 : 1)]; Q4 v = sample(tr, t, a.hint[i]); if (s.w == 0) { s.v = v; s.w = a.weight; } else { s.w += a.weight; mix(s.v, v, a.weight / s.w, tr.rot); } }
		}
		for (size_t i = 0; i < rig.list.size(); i++) { Bone& b = *rig.list[i]; Slot &q = slots[i * 2], &p = slots[i * 2 + 1]; if (q.w > 0) { if (q.w < 1) mix(q.v, orig[i].q, 1 - q.w, true); b.q = q.v; } if (p.w > 0) { if (p.w < 1) mix(p.v, {orig[i].p.x, orig[i].p.y, orig[i].p.z, 0}, 1 - p.w, false); b.p = {p.v.x, p.v.y, p.v.z}; } }
	}
private:
	struct Slot { Q4 v; double w = 0; }; Rig& rig; std::vector<Slot> slots; std::vector<Bone> orig;
	static void mix(Q4& a, const Q4& b, double t, bool rot) { if (!rot) { double s = 1 - t; a = {a.x * s + b.x * t, a.y * s + b.y * t, a.z * s + b.z * t, 0}; } else if (a.w != b.w || a.x != b.x || a.y != b.y || a.z != b.z) a.slerp(b, t); }
	static Q4 sample(const Clip::T& tr, double t, size_t& h) {
		const auto &T = tr.t; const float* v = tr.v.data(); size_t n = T.size(), w = tr.rot ? 4 : 3; auto at = [&](size_t i) { const float* f = v + i * w; return Q4(f[0], f[1], f[2], w == 4 ? f[3] : 0); };
		if (!(t >= T[0])) return at(0); if (t >= T[n - 1]) return at(n - 1); if (h + 1 >= n || !(t >= T[h] && t < T[h + 1])) h = (size_t)(std::upper_bound(T.begin(), T.end(), t, [](double x, float y) { return x < y; }) - T.begin()) - 1;
		double k = (t - T[h]) / ((double)T[h + 1] - T[h]); Q4 a = at(h); if (tr.rot) { mix(a, at(h + 1), k, true); return a; } Q4 b = at(h + 1); double s = (T[h + 1] - t) / ((double)T[h + 1] - T[h]); return {b.x * k + a.x * s, b.y * k + a.y * s, b.z * k + a.z * s, 0};
	}
};
} // namespace hw
