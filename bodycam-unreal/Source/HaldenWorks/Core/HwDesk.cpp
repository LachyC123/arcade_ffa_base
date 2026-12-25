#include "HwDesk.h"
#include <complex>
namespace hw {
static inline double db(double x) { return std::pow(10.0, 0.05 * x); } static inline double todb(double x) { return 20 * std::log10(std::max(x, 1e-30)); }
void Filter::tune(Kind kind, double f, double sr, double q, double gain) {
	const double key = f + q * 1e6 + gain * 1e8; if (key == was) return; was = key; f = clamp(f, 1, sr * 0.499);
	const double w = TAU * f / sr, c = std::cos(w), s = std::sin(w); double B0, B1, B2, A0, A1, A2;
	if (kind == LOW || kind == HIGH) { const double a = s / (2 * db(q)); if (kind == LOW) { B1 = 1 - c; B0 = B2 = B1 / 2; } else { B1 = -(1 + c); B0 = B2 = -B1 / 2; } A0 = 1 + a; A1 = -2 * c; A2 = 1 - a; }
	else if (kind == BAND) { const double a = s / (2 * q); B0 = a; B1 = 0; B2 = -a; A0 = 1 + a; A1 = -2 * c; A2 = 1 - a; }
	else if (kind == PEAK) { const double a = s / (2 * q), g = std::pow(10.0, gain / 40); B0 = 1 + a * g; B1 = -2 * c; B2 = 1 - a * g; A0 = 1 + a / g; A1 = -2 * c; A2 = 1 - a / g; }
	else { const double g = std::pow(10.0, gain / 40), a = s / 2 * std::sqrt(2.0), k = 2 * a * std::sqrt(g); B0 = g * ((g + 1) - (g - 1) * c + k); B1 = 2 * g * ((g - 1) - (g + 1) * c); B2 = g * ((g + 1) - (g - 1) * c - k); A0 = (g + 1) + (g - 1) * c + k; A1 = -2 * ((g - 1) + (g + 1) * c); A2 = (g + 1) + (g - 1) * c - k; }
	b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
}

// ------------------------------------------------------------ two ears (after Brown and Duda, 1998)
void Ears::run(const float* in, float* L, float* R, int n, double sr, const V3& dir, const V3& right) {
	const double rad = 0.0875, c = 343, beta = 2 * c / rad, K = 2 * sr; float* out[2] = {L, R}; double gd[2], ga[2];
	for (int e = 0; e < 2; e++) { const double co = clamp((e ? 1 : -1) * dir.dot(right), -1, 1), th = std::acos(co); gd[e] = (co > 0 ? -co : th - PI / 2) * rad / c + rad / c; ga[e] = 0.96 + 0.86 * std::cos(std::min(th, 150 * PI / 180) / (150 * PI / 180) * PI); if (!set) { del[e] = gd[e]; alpha[e] = ga[e]; } }
	set = true; chest.tune(Filter::SHELF, 520, sr, 0.7, 6.5); /* shoulders and chest hand the low end on */ const int w0 = w; for (int i = 0; i < n; i++) line[(w0 + i) & (N - 1)] = chest.run(in[i]); w = (w0 + n) & (N - 1);
	for (int e = 0; e < 2; e++) {
		double b0 = 0, b1 = 0, a1 = 0; const double d0 = del[e], dd = (gd[e] - d0) / n, a0 = alpha[e], da = (ga[e] - a0) / n; for (int i = 0; i < n; i++) {
			if (!(i & 15)) { const double a = a0 + da * i; b0 = (a * K + beta) / (K + beta); b1 = (beta - a * K) / (K + beta); a1 = (beta - K) / (K + beta); }
			const double back = (d0 + dd * i) * sr, at = std::floor(back), f = back - at; const int p = w0 + i - (int)at + 4 * N; const double x = line[p & (N - 1)] * (1 - f) + line[(p - 1) & (N - 1)] * f, y = b0 * x + b1 * x1[e] - a1 * y1[e]; x1[e] = x; y1[e] = y; out[e][i] = (float)(y * 0.72);
		} del[e] = gd[e]; alpha[e] = ga[e]; }
}

// ------------------------------------------------------------ rooms
static void fft(std::vector<float>& a, bool back) { // a: re im re im ...
	const size_t n = a.size() / 2; static thread_local std::map<size_t, std::vector<float>> tw; auto& T = tw[n]; if (T.empty()) { T.resize(n); for (size_t i = 0; i < n / 2; i++) { T[2 * i] = (float)std::cos(TAU * (double)i / (double)n); T[2 * i + 1] = (float)-std::sin(TAU * (double)i / (double)n); } }
	for (size_t i = 1, j = 0; i < n; i++) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { std::swap(a[2 * i], a[2 * j]); std::swap(a[2 * i + 1], a[2 * j + 1]); } }
	for (size_t len = 2; len <= n; len <<= 1) { const size_t h = len / 2, st = n / len; for (size_t i = 0; i < n; i += len) for (size_t k = 0; k < h; k++) { const float wr = T[2 * k * st], wi = back ? -T[2 * k * st + 1] : T[2 * k * st + 1]; float *p = &a[2 * (i + k)], *q = &a[2 * (i + k + h)]; const float r = q[0] * wr - q[1] * wi, m = q[0] * wi + q[1] * wr; q[0] = p[0] - r; q[1] = p[1] - m; p[0] += r; p[1] += m; } }
}
void Echo::open(const std::vector<float>& L, const std::vector<float>& R) {
	parts.clear(); len = L.size(); const int FAST = 256, SLOW = 2048; size_t at = FAST; // what comes before the first block is always silence: no wall is that near
	for (int B : {FAST, SLOW}) {
		const size_t end = B == FAST ? std::min(len, (size_t)SLOW) : len; if (at >= end) break; Part p; p.B = B; p.N = (int)((end - at + (size_t)B - 1) / (size_t)B); p.in.assign((size_t)B * 2, 0); p.out.assign((size_t)B * 2, 0);
		for (int i = 0; i < p.N; i++) { std::vector<float> h((size_t)B * 4, 0.f); for (int k = 0; k < B; k++) { const size_t s = at + (size_t)(i * B + k); if (s < end) { h[2 * (size_t)k] = L[s]; h[2 * (size_t)k + 1] = R[s]; } } fft(h, false); p.H.push_back(std::move(h)); p.X.emplace_back((size_t)B * 4, 0.f); }
		parts.push_back(std::move(p)); at = end; }
}
void Echo::turn(Part& p) {
	const size_t M = (size_t)p.B * 4; auto& X = p.X[(size_t)p.head]; for (size_t k = 0; k < (size_t)p.B * 2; k++) { X[2 * k] = p.in[k]; X[2 * k + 1] = 0; } fft(X, false); p.sum.assign(M, 0.f);
	for (int i = 0; i < p.N; i++) { const float *x = p.X[(size_t)((p.head - i + p.N) % p.N)].data(), *h = p.H[(size_t)i].data(); float* s = p.sum.data(); for (size_t k = 0; k < M; k += 2) { const float a = x[k] * h[k] - x[k + 1] * h[k + 1], b = x[k] * h[k + 1] + x[k + 1] * h[k]; s[k] += a; s[k + 1] += b; } }
	fft(p.sum, true); const float g = 1.f / (float)(p.B * 2); for (size_t k = 0; k < (size_t)p.B * 2; k++) p.out[k] = p.sum[(size_t)p.B * 2 + k] * g; // the second half is free of wrap-around
	p.head = (p.head + 1) % p.N; std::copy(p.in.begin() + p.B, p.in.end(), p.in.begin()); p.fill = 0;
}
void Echo::run(const float* in, float* L, float* R, int n) {
	for (Part& p : parts) for (int i = 0; i < n; i++) { L[i] += p.out[2 * p.fill]; R[i] += p.out[2 * p.fill + 1]; p.in[(size_t)p.B + p.fill] = in[i]; if (++p.fill == (size_t)p.B) turn(p); }
}

// ------------------------------------------------------------ the gain that dives
void Squeeze::open(double rate) {
	sr = rate; lin = db(thr); slope = 1 / ratio; const double xd = thr + knee, x = db(xd); double lo = 0.1, hi = 10000; k = 5;
	for (int i = 0; i < 15; i++) { const double s = x < lin ? 1 : (todb(curve(x * 1.001)) - todb(curve(x))) / (todb(x * 1.001) - xd); if (s < slope) hi = k; else lo = k; k = std::sqrt(lo * hi); }
	kneeAt = x; kneeY = todb(curve(x)); make = std::pow(1 / shape(1), 0.6); for (auto& v : dl) v.assign((size_t)(0.006 * sr), 0.f);
}
double Squeeze::shape(double x) const { return x < kneeAt ? curve(x) : db(kneeY + slope * (todb(x) - thr - knee)); }
void Squeeze::run(float* a, float* b, int n) {
	const double rf = release * sr, y1 = rf * 0.09, y2 = rf * 0.16, y3 = rf * 0.42, y4 = rf * 0.98, sat = 0.0025 * sr;
	const double A = 0.9999999999999998 * y1 + 1.8432219684323923e-16 * y2 - 1.9373394351676423e-16 * y3 + 8.824516011816245e-18 * y4, B = -1.5788320352845888 * y1 + 2.3305837032074286 * y2 - 0.9141194204840429 * y3 + 0.1623677525612032 * y4, C = 0.5334142869106424 * y1 - 1.272736789213631 * y2 + 0.9258856042207512 * y3 - 0.18656310191776226 * y4, D = 0.08783463138207234 * y1 - 0.1694162967925622 * y2 + 0.08588057951595272 * y3 - 0.00429891410546283 * y4, E4 = -0.042416883008123074 * y1 + 0.1115693827987602 * y2 - 0.09764676325265872 * y3 + 0.028494263462021576 * y4;
	for (int i = 0; i < n; i++) {
		if (left-- <= 0) {
			left = 31; want = std::asin(clamp(det, 0, 1)) / (PI / 2); const bool free = want > gain; double diff = want == 0 ? (free ? -1 : 1) : todb(gain / want);
			if (free) { most = -1; const double x = 0.25 * (clamp(diff, -12, 0) + 12); env = db(5 / (A + B * x + C * x * x + D * x * x * x + E4 * x * x * x * x)); } else { if (most == -1 || most < diff) most = diff; env = 1 - std::pow(0.25 / std::max(0.5, most), 1 / (std::max(0.001, attack) * sr)); }
		}
		const float ia = a[i], ib = b ? b[i] : 0; const double x = std::max(std::abs(ia), std::abs(ib)), att = x <= 0.0001 ? 1 : shape(x) / x, rate = att > det ? db(std::max(2.0, -todb(att)) / sat) - 1 : 1; det = std::min(1.0, det + (att - det) * rate);
		if (env < 1) gain += (want - gain) * env; else gain = std::min(1.0, gain * env); const float g = (float)(make * std::sin(PI / 2 * gain)); a[i] = dl[0][pos] * g; dl[0][pos] = ia; if (b) { b[i] = dl[1][pos] * g; dl[1][pos] = ib; } pos = (pos + 1) % dl[0].size();
	}
}

// ------------------------------------------------------------ the desk
static inline float bend(const std::vector<float>& t, float x) { const float n = (float)(t.size() - 1), p = std::min(n, std::max(0.f, (x + 1) * 0.5f * n)); const int i = std::min((int)p, (int)n - 1); return t[(size_t)i] + (t[(size_t)i + 1] - t[(size_t)i]) * (p - (float)i); }
Desk::Desk(double rate) : sr(rate) {
	clipT.resize(2049); for (int i = 0; i < 2049; i++) { const double v = (i / 2048.0 * 2 - 1) * 3, y = v / std::pow(1 + std::pow(std::abs(v), 3.2), 1 / 3.2); clipT[(size_t)i] = (float)(y > 0 ? y * 0.92 : y * 0.80); }
	recT.resize(32769); for (int i = 0; i < 32769; i++) { const double v = i / 32768.0 * 2 - 1, a = std::floor(std::log(1 + 255 * std::abs(v)) / std::log(256.0) * 60 + 0.5) / 60; recT[(size_t)i] = (float)(sign(v) * (std::pow(256.0, a) - 1) / 255); }
	driveT.resize(1025); for (int i = 0; i < 1025; i++) { const double v = (i / 1024.0 * 2 - 1) * 5; driveT[(size_t)i] = (float)(std::tanh(v * 1.5 + 0.12) - std::tanh(0.12)); }
	aHp.tune(Filter::HIGH, 130, sr); aMid.tune(Filter::PEAK, 850, sr, 0.8, 2.2); aRing.tune(Filter::PEAK, 2900, sr, 1.15, 6); aTop.tune(Filter::LOW, 7000, sr, 1.0); bHp.tune(Filter::HIGH, 48, sr); bLow.tune(Filter::SHELF, 250, sr, 0.7, 4); bTop.tune(Filter::LOW, 3300, sr, 0.6); dc.tune(Filter::HIGH, 60, sr); recTop.tune(Filter::LOW, 7300, sr, 0.9);
	sHp.tune(Filter::HIGH, 360, sr, 0.8); sHp2.tune(Filter::HIGH, 330, sr, 0.8); sTop.tune(Filter::LOW, 2900, sr, 0.9); cHp.tune(Filter::HIGH, 420, sr, 0.8); cMid.tune(Filter::PEAK, 1350, sr, 1.6, 5); cTop.tune(Filter::LOW, 3400, sr, 1.1); buzzF.tune(Filter::BAND, 1900, sr, 0.8);
	lim.open(sr); sLim.open(sr); frame.assign(1024, 0.f); fifo.assign(Q * 2, 0.f); fifoAt = Q; post.v = 1; kAgc.to(1, 0); kRoom.to(1, 0); kHall.to(0, 0);
}
void Desk::play(Shot s) { if (s.clip) ask([this, s = std::move(s)] { auto o = std::make_unique<One>(); o->s = s; ones.push_back(std::move(o)); }); }
int Desk::speak(Speech s) { const int id = ++ids; ask([this, id, s = std::move(s)] { auto m = std::make_unique<Mouth>(); m->id = id; m->s = s; m->at.assign(s.takes.size(), 0.0); m->jog.to(1, 0); mouths.push_back(std::move(m)); }); return id; }
void Desk::move(int id, const Seat& s, double face) { ask([this, id, s, face] { for (auto& m : mouths) if (m->id == id) { m->s.seat = s; m->s.face = face; } }); }
void Desk::jog(int id, double k) { ask([this, id, k] { for (auto& m : mouths) if (m->id == id && m->stop > 1e17) m->jog.to(k, 0.02); }); }
void Desk::hush(int id, double fade) { ask([this, id, fade] { for (auto& m : mouths) if (m->id == id && m->stop > 1e17) { m->jog.to(0, fade); m->stop = time() + fade * 6; } }); }
void Desk::key(double t, double h, double end, std::vector<Steps::At> breaks) { ask([this, t, h, end, breaks = std::move(breaks)] { hiss.cut(t); hiss.at(t + 0.03, h); hiss.at(end + 0.12, 0); post.cut(t); for (auto& b : breaks) post.at(b.t, b.v); }); }
void Desk::unkey(double t, double end) { ask([this, t, end] { hiss.cut(t); hiss.at(t, 0.2); hiss.at(end, 0); }); }
void Desk::duck(double k, double wait) { ask([this, k, wait] { const double t = time(); if (wait < 0.12) { hit *= 0.35; kAgc.to(agc * (1 - hit), 0.003); } due.push_back({t + wait, 1 - k}); }); }
void Desk::set(const Dials& x) { ask([this, x] { const bool cut = d.cut; d = x; d.cut |= cut; }); }
void Desk::quiet() { ask([this] { ones.clear(); mouths.clear(); hiss.list.clear(); hiss.v = 0; post.list.clear(); post.v = 1; due.clear(); hit = 0; }); }
void Desk::loops(std::vector<TapeP> r, TapeP w, std::vector<TapeP> a, TapeP h, TapeP e) {
	ask([this, r = std::move(r), w = std::move(w), a = std::move(a), h = std::move(h), e = std::move(e)] {
		auto one = [&](const TapeP& c, double rate, double g, double in) { Loop l; l.clip = c; if (c) l.at = rndA() * (double)c->x.size(); l.rate.to(rate, 0); l.gain.to(0, 0); l.gain.to(g, in); return l; }; auto level = [](const Tape& c) { double s = 0; size_t n = 0; for (size_t i = 0; i < c.x.size(); i += 7, n++) s += c.x[i] * c.x[i]; return std::sqrt(s / (double)std::max<size_t>(1, n)); };
		rub.clear(); for (auto& c : r) rub.push_back(one(c, 1, 0, 0)); windL = one(w, 1, 0, 0); windL.lp.tune(Filter::LOW, 700, sr); hissL = one(h, 1, 1, 0); emptyL = one(e, 1, a.empty() ? 0.15 : 0.03, 1.5); air.clear(); for (size_t i = 0; i < a.size(); i++) air.push_back(one(a[i], i ? 0.94 : 1, 0.0085 / std::max(1e-6, level(*a[i])), 1.6)); });
}
void Desk::rooms(std::vector<TapeP> h, std::vector<TapeP> r) {
	// Browsers bring every room to the same loudness first.
	auto lay = [this](Echo& e, const std::vector<TapeP>& c, double g) { if (c.size() < 2) return; std::vector<float> L = c[0]->x, R = c[1]->x; double p = 0; for (float v : L) p += v * v; for (float v : R) p += v * v; p = std::sqrt(p / (2.0 * (double)L.size())); const float k = (float)(g * 0.00125 * 44100 / sr / std::max(p, 0.000125)); for (float& v : L) v *= k; for (float& v : R) v *= k; e.open(L, R); };
	auto H = std::make_shared<Echo>(), R = std::make_shared<Echo>(); lay(*H, h, 1.15); lay(*R, r, 0.9); ask([this, H, R] { std::swap(hall, *H); std::swap(room, *R); });
}
/** The next stretch of a take into o. False when it has come to its end. */
bool Desk::feed(const Shot& s, double& at, float* o, int n, double t0) const {
	const std::vector<float>& x = s.clip->x; const double step = s.rate * s.clip->rate / sr, N = (double)x.size(); int i = 0; if (s.start > t0) i = (int)std::min((double)n, std::ceil((s.start - t0) * sr)); for (int k = 0; k < i; k++) o[k] = 0;
	const float g = (float)s.gain; for (; i < n; i++) { if (at >= N - 1) { for (; i < n; i++) o[i] = 0; return false; } const size_t p = (size_t)at; const float f = (float)(at - (double)p); o[i] = (x[p] + (x[p + 1] - x[p]) * f) * g; at += step; } return true;
}
void Desk::render(float* out, int n) {
	for (int i = 0; i < n; i++) { if (fifoAt >= Q) { if (paused.load()) { for (; i < n; i++) out[2 * i] = out[2 * i + 1] = 0; return; } float L[Q], R[Q]; block(L, R); for (int k = 0; k < Q; k++) { fifo[2 * (size_t)k] = L[k]; fifo[2 * (size_t)k + 1] = R[k]; } fifoAt = 0; } out[2 * i] = fifo[2 * fifoAt]; out[2 * i + 1] = fifo[2 * fifoAt + 1]; fifoAt++; }
	if (taping.load()) tape.insert(tape.end(), out, out + 2 * n); if (mute.load()) std::fill(out, out + 2 * n, 0.f);
}
void Desk::block(float* L, float* R) {
	{ std::lock_guard<std::mutex> g(gate); doing.swap(asked); } for (auto& f : doing) f(); doing.clear();
	const double t = time(), dt = Q / sr; float mono[Q], tmp[Q], tl[Q], tr[Q], aL[Q] = {}, aR[Q] = {}, bo[Q] = {}, wet[Q] = {}, set[Q] = {}, pop[Q] = {};
	// ---- single sounds
	for (size_t i = 0; i < ones.size();) {
		One& o = *ones[i]; const Shot& s = o.s; if (s.start >= t + dt) { i++; continue; } bool on = o.tail ? false : feed(s, o.at, mono, Q, t); if (o.tail) std::fill(mono, mono + Q, 0.f); if (!on) o.tail++; const float w = (float)s.wet;
		if (s.way == Shot::CASE) for (int k = 0; k < Q; k++) bo[k] += mono[k]; else if (s.way == Shot::RADIO) for (int k = 0; k < Q; k++) set[k] += mono[k]; else if (s.way == Shot::SPEAKER) for (int k = 0; k < Q; k++) pop[k] += mono[k];
		else if (s.way == Shot::AIR) { if (s.lp > 0) { o.lp.tune(Filter::LOW, s.lp, sr); for (int k = 0; k < Q; k++) mono[k] = o.lp.run(mono[k]); } for (int k = 0; k < Q; k++) { aL[k] += mono[k]; aR[k] += mono[k]; wet[k] += mono[k] * w; } }
		else {
			const Seat& h = s.seat; o.lp.tune(Filter::LOW, h.top, sr, 0.5); for (int k = 0; k < Q; k++) { mono[k] = o.lp.run(mono[k]); wet[k] += mono[k] * w; tmp[k] = mono[k] * (float)h.gain; }
			const double u = s.moves ? clamp((t + dt - s.start) / 0.1, 0, 1) : 0; const V3 p = s.moves ? lerpV(h.p, s.to, u) : h.p; o.ears.run(tmp, tl, tr, Q, sr, normV(p - d.ear), d.right); const double pan = s.moves ? lerp(h.pan, s.panTo, u) : h.pan, x = pan <= 0 ? pan + 1 : pan; const float gl = (float)std::cos(x * PI / 2), gr = (float)std::sin(x * PI / 2);
			if (pan <= 0) for (int k = 0; k < Q; k++) { aL[k] += tl[k] + tr[k] * gl; aR[k] += tr[k] * gr; } else for (int k = 0; k < Q; k++) { aL[k] += tl[k] * gl; aR[k] += tr[k] + tl[k] * gr; }
		}
		if (o.tail > 2) { ones[i] = std::move(ones.back()); ones.pop_back(); } else i++;
	}
	// ---- people
	for (size_t i = 0; i < mouths.size();) {
		Mouth& m = *mouths[i]; const Speech& s = m.s; std::fill(mono, mono + Q, 0.f); bool on = false; for (size_t c = 0; c < s.takes.size(); c++) { if (s.takes[c].start >= t + dt) { on = true; continue; } if (m.at[c] < 0) continue; if (feed(s.takes[c], m.at[c], tmp, Q, t)) on = true; else m.at[c] = -1; for (int k = 0; k < Q; k++) mono[k] += tmp[k]; }
		{ const float a = (float)m.jog.v, b = (float)m.jog.step(dt); for (int k = 0; k < Q; k++) mono[k] *= a + (b - a) * (float)(k + 1) / Q; } if (s.radio) for (int k = 0; k < Q; k++) set[k] += mono[k];
		if (s.own) { // the camera hangs a hand's width under the chin: bone and vest from inside, the rest from round the jaw
			m.low.tune(Filter::SHELF, 220, sr, 0.7, 5); m.mid.tune(Filter::PEAK, 420, sr, 0.9, 3); m.low2.tune(Filter::LOW, 1500, sr, 0.6); m.hp2.tune(Filter::HIGH, 170, sr); m.mid3.tune(Filter::PEAK, 700, sr, 0.8, 2.5); m.low3.tune(Filter::LOW, s.loud ? 4300 : 3200, sr, 0.6);
			const float in = (float)(s.k * (s.loud ? 0.95 : 1.15)), o = (float)(s.k * (s.loud ? 1.75 : 1.15)), w = (float)(s.k * s.room * (s.loud ? 0.42 : 0.2)); for (int k = 0; k < Q; k++) { const float x = mono[k]; bo[k] += m.low2.run(m.mid.run(m.low.run(x))) * in; const float y = m.low3.run(m.mid3.run(m.hp2.run(x))) * o; aL[k] += y; aR[k] += y; wet[k] += x * w; }
		} else if (s.other) { // studio voices are too full: a mouth across a room has no chest left in it, only the bark
			const Seat& h = s.seat; const double tc = m.lvl.set ? 0.06 : 0; m.lvl.to(h.gain, tc); m.way.to(h.top, tc); m.face.to(s.face, tc); m.send.to(h.wet, tc); m.pan.to(h.pan, tc); m.px.to(h.p.x, tc); m.py.to(h.p.y, tc); m.pz.to(h.p.z, tc);
			m.hp.tune(Filter::HIGH, s.loud ? 240 : 170, sr); m.mid2.tune(Filter::PEAK, 2100, sr, 0.9, s.loud ? 3.5 : 1.5); m.fa.tune(Filter::LOW, m.face.step(dt), sr, 0.5); m.wa.tune(Filter::LOW, m.way.step(dt), sr, 0.5);
			const float g0 = (float)m.lvl.v, g1 = (float)m.lvl.step(dt), w0 = (float)m.send.v, w1 = (float)m.send.step(dt); for (int k = 0; k < Q; k++) { const float u = (float)(k + 1) / Q, x = m.wa.run(m.fa.run(m.mid2.run(m.hp.run(mono[k])))); wet[k] += x * (w0 + (w1 - w0) * u); tmp[k] = x * (g0 + (g1 - g0) * u); }
			m.ears.run(tmp, tl, tr, Q, sr, normV(V3(m.px.step(dt), m.py.step(dt), m.pz.step(dt)) - d.ear), d.right); const double pan = m.pan.step(dt), x = pan <= 0 ? pan + 1 : pan; const float gl = (float)std::cos(x * PI / 2), gr = (float)std::sin(x * PI / 2);
			if (pan <= 0) for (int k = 0; k < Q; k++) { aL[k] += tl[k] + tr[k] * gl; aR[k] += tr[k] * gr; } else for (int k = 0; k < Q; k++) { aL[k] += tl[k] * gl; aR[k] += tr[k] + tl[k] * gr; }
		}
		if (!on || t > m.stop) { mouths[i] = std::move(mouths.back()); mouths.pop_back(); } else i++;
	}
	alive.store((int)(ones.size() + mouths.size()));
	auto roll = [&](Loop& l, float* o) { if (!l.clip || l.clip->x.size() < 2) return false; const double g0 = l.gain.v, g1 = l.gain.step(dt), st = l.rate.step(dt) * l.clip->rate / sr; const std::vector<float>& x = l.clip->x; const double N = (double)x.size(); for (int k = 0; k < Q; k++) { const size_t p = (size_t)l.at, q = p + 1 < x.size() ? p + 1 : 0; const float f = (float)(l.at - (double)p); o[k] = (x[p] + (x[q] - x[p]) * f) * (float)(g0 + (g1 - g0) * (k + 1) / Q); l.at += st; if (l.at >= N) l.at -= N; } return true; };
	// ---- the radio: narrow, crushed, and out of a speaker the size of a coin on the same vest
	{ for (int k = 0; k < Q; k++) set[k] = sTop.run(sHp2.run(sHp.run(set[k]))); sLim.run(set, nullptr, Q); const double h = hiss.now(t), p = post.now(t); const bool hs = h > 0 && roll(hissL, tmp); for (int k = 0; k < Q; k++) { const float y = bend(driveT, set[k] * 0.9f) * (float)p, o = cTop.run(cMid.run(cHp.run((y + (hs ? tmp[k] * (float)h : 0) + pop[k]) * 0.34f))); aL[k] += o; aR[k] += o; bo[k] += o * 0.35f; wet[k] += o * 0.05f; } }
	// ---- the building itself
	if (roll(emptyL, tmp)) for (int k = 0; k < Q; k++) { aL[k] += tmp[k]; aR[k] += tmp[k]; } for (Loop& l : air) if (roll(l, tmp)) for (int k = 0; k < Q; k++) { aL[k] += tmp[k]; aR[k] += tmp[k]; }
	kBuzz.to(d.buzz, 0.05); kPan.to(d.buzzPan, 0.05); { const double b = kBuzz.step(dt), x = (kPan.step(dt) + 1) / 2; if (b > 1e-5) { const float gl = (float)(b * std::cos(x * PI / 2)), gr = (float)(b * std::sin(x * PI / 2)); for (int k = 0; k < Q; k++) { saw += 100 / sr; if (saw >= 1) saw -= 1; const float y = buzzF.run((float)(2 * saw - 1)); aL[k] += y * gl; aR[k] += y * gr; } } }
	{ kHall.to(d.hall, 0.25); kRoom.to(d.room, 0.25); const float h0 = (float)kHall.v, h1 = (float)kHall.step(dt), r0 = (float)kRoom.v, r1 = (float)kRoom.step(dt); if (hall.ready()) { for (int k = 0; k < Q; k++) tmp[k] = wet[k] * (h0 + (h1 - h0) * (k + 1) / Q); hall.run(tmp, aL, aR, Q); } if (room.ready()) { for (int k = 0; k < Q; k++) tmp[k] = wet[k] * (r0 + (r1 - r0) * (k + 1) / Q); room.run(tmp, aL, aR, Q); } }
	// ---- through the case of the camera
	const double rubTc[2] = {d.rub[0] > (rub.size() > 0 ? rub[0].gain.v : 0) ? 0.018 : 0.07, d.rub[1] > (rub.size() > 1 ? rub[1].gain.v : 0) ? 0.018 : 0.07}; for (size_t i = 0; i < rub.size() && i < 2; i++) { Loop& l = rub[i]; l.gain.to(d.rub[i], rubTc[i]); l.rate.to(d.rubRate, 0.05); l.top.to(d.rubTop, 0.04); l.lp.tune(Filter::LOW, l.top.step(dt), sr); if (roll(l, tmp)) for (int k = 0; k < Q; k++) bo[k] += l.lp.run(tmp[k]); }
	windL.gain.to(d.wind, 0.09); if (roll(windL, tmp)) for (int k = 0; k < Q; k++) bo[k] += windL.lp.run(tmp[k]);
	// ---- the microphone: no bottom, a box-like middle, the ring of the pinhole, nothing above 7 kHz; and a preamp that gives up at a fixed level, not evenly on both sides
	kCover.to(d.cover, 0.05); const double cv = kCover.step(dt); aGrille.tune(Filter::LOW, 7000 * std::pow(0.11, cv), sr, 0.6); const float ag = (float)(1 - cv * 0.5); for (int k = 0; k < Q; k++) {
		const float b = bTop.run(bLow.run(bHp.run(bo[k]))); const double w = rndA() * 2 - 1; hissB = hissB * 0.6 + w * 0.4; const float h = (float)((w * 0.6 + hissB) * 0.0011);
		for (int c = 0; c < 2; c++) { float* p = c ? aR : aL; const float y = aTop.run(aGrille.run(aRing.run(aMid.run(aHp.run(p[k] * ag, c), c), c), c), c); p[k] = dc.run(bend(clipT, (y + b) / 3) + h, c); } }
	lim.run(aL, aR, Q); for (int k = 0; k < Q; k++) { aL[k] *= 0.85f; aR[k] *= 0.85f; frame[frameAt] = (aL[k] + aR[k]) * 0.5f; frameAt = (frameAt + 1) & 1023; } agcStep(dt);
	kDeaf.to(d.deaf, 0.05); const double df = clamp(kDeaf.step(dt), 0, 1); muffle.tune(Filter::LOW, lerp(18000, 900, std::sqrt(df)), sr); kTone.to(std::pow(df, 1.5) * 0.05, 0.05); kVol.to(d.volume, 0.03); const double g0 = kAgc.v, g1 = kAgc.step(dt), tn = kTone.step(dt), vol = kVol.step(dt); float peak = 0;
	for (int k = 0; k < Q; k++) { const float g = (float)(g0 + (g1 - g0) * (k + 1) / Q); tone += 4300 / sr; if (tone >= 1) tone -= 1; const float s = tn > 1e-5 ? (float)(std::sin(TAU * tone) * tn) : 0; for (int c = 0; c < 2; c++) { float& x = c ? aR[k] : aL[k]; x = (muffle.run(recTop.run(bend(recT, x * g), c), c) + s) * (float)vol; peak = std::max(peak, std::abs(x)); (c ? R : L)[k] = std::min(1.f, std::max(-1.f, x)); } }
	loud.store(std::max(peak, loud.load() * 0.995f)); clock.store(clock.load() + Q);
}
/** The bang itself gets through and overloads; a moment later the gain collapses, then creeps back up over a second or two. */
void Desk::agcStep(double dt) {
	if (++ticks < 6) return; ticks = 0; dt *= 6; const double t = time(); double e = 0; for (size_t i = 0; i < frame.size(); i += 2) e += frame[i] * frame[i]; const double lv = 10 * std::log10(e * 2 / 1024 + 1e-9), want = clamp(std::pow(10.0, (-26 - lv) / 20), 0.7, 1.9);
	agc = lerp(agc, want, 1 - std::exp(-dt * (want < agc ? 5 : 0.8))); hit *= std::exp(-dt * 1.6); for (size_t i = due.size(); i-- > 0;) if (due[i].t <= t) { hit = std::max(hit, due[i].k); due.erase(due.begin() + (std::ptrdiff_t)i); } kAgc.to(agc * (1 - hit), hit > 0.3 ? 0.012 : 0.09); gainNow.store((float)kAgc.goal);
}
} // namespace hw
