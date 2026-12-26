// The mixing desk: takes sounds that somebody has placed in the building and turns them into what the microphone on the chest records (audio.js, mic.js and
// the radio of voices.js, down to the samples). Runs on the sound card's own thread; the game only ever leaves notes for it, see `ask`.
#pragma once
#include "HwMath.h"
#include <atomic>
#include <mutex>
namespace hw {
struct Tape { std::vector<float> x; double rate = 48000; double len() const { return (double)x.size() / rate; } }; using TapeP = std::shared_ptr<const Tape>;
/** A filter with two poles, the way browsers build them: the sharpness of a low or high pass is in decibels, that of a peak is not. */
struct Filter {
	enum Kind { LOW, HIGH, PEAK, SHELF, BAND }; double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, s1[2] = {0, 0}, s2[2] = {0, 0}, was = -1;
	void tune(Kind kind, double f, double sr, double q = 0.707, double gain = 0);
	float run(float x, int c = 0) { const double y = b0 * x + s1[c]; s1[c] = b1 * x - a1 * y + s2[c]; s2[c] = b2 * x - a2 * y; return (float)y; }
};
/** A knob that somebody turns slowly. */
struct Knob { double v = 0, goal = 0, tc = 0.05; bool set = false; void to(double g, double t) { if (!set || t <= 0) v = g; goal = g; tc = t; set = true; } double step(double dt) { v = tc > 0 ? goal + (v - goal) * std::exp(-dt / tc) : goal; return v; } };
/** A knob that jumps at given moments. */
struct Steps { struct At { double t, v; }; std::vector<At> list; double v = 0; void cut(double t) { while (!list.empty() && list.back().t >= t) list.pop_back(); } void at(double t, double x) { size_t i = list.size(); while (i && list[i - 1].t > t) i--; list.insert(list.begin() + (std::ptrdiff_t)i, {t, x}); } double now(double t) { size_t n = 0; while (n < list.size() && list[n].t <= t) v = list[n++].v; if (n) list.erase(list.begin(), list.begin() + (std::ptrdiff_t)n); return v; } };
/** Two ears on a head: the far one hears a sound a little later and duller. */
struct Ears {
	static constexpr int N = 128; float line[N] = {}; int w = 0; double del[2] = {0, 0}, alpha[2] = {1, 1}, x1[2] = {0, 0}, y1[2] = {0, 0}; bool set = false; Filter chest;
	void run(const float* in, float* L, float* R, int n, double sr, const V3& dir, const V3& right);
};
/** The answer of a room, laid over a sound: a quick part for the first walls and a slow one for the rest. */
class Echo {
public:
	void open(const std::vector<float>& L, const std::vector<float>& R); bool ready() const { return !parts.empty(); } double tail() const { return (double)len; }
	/** Adds to L and R. */
	void run(const float* in, float* L, float* R, int n);
private:
	struct Part { int B = 0, N = 0, at = 0, head = 0; size_t fill = 0; std::vector<std::vector<float>> H, X; std::vector<float> in, out, sum; }; std::vector<Part> parts; size_t len = 0, still = 0; void turn(Part& p); std::vector<float> tmp;
};
/** What browsers call a dynamics compressor: a gain that dives when it gets loud and comes back as slowly as `release` says. */
struct Squeeze {
	double thr, ratio, attack, release, knee, k = 5, lin = 0, kneeAt = 0, kneeY = 0, slope = 1, make = 1, det = 0, gain = 1, most = -1; std::vector<float> dl[2]; size_t pos = 0; int left = 0; double env = 1, want = 1, sr = 48000;
	Squeeze(double t, double r, double a, double re, double kn) : thr(t), ratio(r), attack(a), release(re), knee(kn) {} void open(double rate); double curve(double x) const { return x < lin ? x : lin + (1 - std::exp(-k * (x - lin))) / k; } double shape(double x) const; void run(float* a, float* b, int n);
};
/** Where a sound is heard from, and how. Worked out by the game, see HwMixer.h. */
struct Seat { V3 p; double gain = 1, top = 2e4, pan = 0, wet = 0; };
class Desk {
public:
	static constexpr int Q = 128; explicit Desk(double rate = 48000); double sr;
	/** One sound, once. */
	struct Shot { TapeP clip; double start = 0, rate = 1, gain = 1, wet = 0, lp = 0; enum Way { AIR, CASE, PLACED, RADIO, SPEAKER } way = AIR; Seat seat; bool moves = false; V3 to; double panTo = 0; };
	/** Somebody speaking: several takes in a row that can be stopped halfway. */
	struct Speech { std::vector<Shot> takes; bool radio = false, own = false, other = false, loud = false; double k = 1, room = 1; Seat seat; double face = 7000; };
	struct Dials { double cover = 0, rub[2] = {0, 0}, rubRate = 1, rubTop = 1500, wind = 0, echo[4] = {0, 0, 0, 1}, deaf = 0, volume = 0.9, buzz = 0, buzzPan = 0; V3 ear, right{1, 0, 0}; bool cut = false; };
	// ---- from the game
	double time() const { return (double)clock.load() / sr; } bool running() const { return clock.load() > 0 && !paused.load(); }
	void play(Shot s); int speak(Speech s); void move(int id, const Seat& s, double face); void jog(int id, double k); void hush(int id, double fade); void key(double t, double hiss, double end, std::vector<Steps::At> breaks); void unkey(double t, double end); void duck(double k, double wait); void set(const Dials& d); void loops(std::vector<TapeP> rub, TapeP wind, std::vector<TapeP> air, TapeP hiss, TapeP empty);
	/** One of four rooms (hall, loading bay, corridor, small room), brought to `power`. */ void room(int which, std::vector<TapeP> answer, double power); void quiet(); std::atomic<bool> paused{false}, mute{false};
	/** Everything that comes out, kept for listening to later. */
	std::vector<float> tape; std::atomic<bool> taping{false}; std::atomic<int> alive{0}; std::atomic<float> gainNow{1}, loud{0};
	// ---- from the sound card: stereo, n frames
	void render(float* out, int n);
private:
	struct One { Shot s; double at = 0; Filter lp; Ears ears; double t0 = 0; float last = 0; int tail = 0; }; struct Loop { TapeP clip; double at = 0; Knob rate, gain, top; Filter lp; };
	struct Mouth { int id = 0; Speech s; std::vector<double> at; Knob jog, lvl, way, face, send, pan, px, py, pz; Filter hp, mid, fa, wa, low, mid2, low2, hp2, mid3, low3; Ears ears; double stop = 1e18; };
	std::atomic<int64_t> clock{0}; std::mutex gate; std::vector<std::function<void()>> asked, doing; void ask(std::function<void()> f) { std::lock_guard<std::mutex> g(gate); asked.push_back(std::move(f)); }
	std::vector<std::unique_ptr<One>> ones; std::vector<std::unique_ptr<Mouth>> mouths; int ids = 0; Dials d; std::vector<Loop> rub, air; Loop windL, hissL, emptyL; Echo echo[4];
	Knob kCover, kEcho[4], kDeaf, kTone, kVol, kAgc, kBuzz, kPan; Filter aHp, aMid, aRing, aGrille, aTop, bHp, bLow, bTop, dc, recTop, muffle, sHp, sHp2, sTop, cHp, cMid, cTop, buzzF; Squeeze lim{-9, 4, 0.002, 0.28, 8}, sLim{-30, 12, 0.002, 0.09, 4};
	std::vector<float> clipT, driveT, recT, fifo; size_t fifoAt = 0; std::vector<float> frame; size_t frameAt = 0; double agc = 1, hit = 0, tone = 0, saw = 0; int ticks = 0; struct Due { double t, k; }; std::vector<Due> due; Steps hiss, post; uint32_t noise = 77; double hissB = 0;
	bool feed(const Shot& s, double& at, float* o, int n, double t0) const; void block(float* L, float* R); void agcStep(double dt); double rndA() { noise = noise * 1664525u + 1013904223u; return (double)(noise >> 8) / 16777216.0; }
};
} // namespace hw
