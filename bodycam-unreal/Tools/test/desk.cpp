// Plays a few sounds through the desk and writes down what comes out, to lay beside what a browser makes of the same (see desk.py). usage: desk <folder>
#include <fstream>
#include <mutex>
#include <atomic>
#include <optional>
#include <set>
#include <complex>
#include <iostream>
#include <iterator>
#define private public
#include "../../Source/HaldenWorks/Core/HwMixer.h"
using namespace hw;
static std::vector<uint8_t> file(const std::string& p) { std::ifstream f(p, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
static void save(const std::string& p, const std::vector<float>& x) { for (int c = 0; c < 2; c++) { std::ofstream f(p + (c ? "_R.f32" : "_L.f32"), std::ios::binary); for (size_t i = (size_t)c; i < x.size(); i += 2) f.write((const char*)&x[i], 4); } }
int main(int, char** v) {
	const std::string O = v[1]; Bank b; if (!b.load(file("../../Import/data/bank.bin"))) return 1; auto T = [&](const char* n) { return b.clip(b.s[n][0]); };
	auto fixed = [](Desk& d) { d.noise = 0; d.ticks = -1000000000; d.kVol.to(1, 0); Desk::Dials q; q.volume = 1; d.d = q; d.muffle.tune(Filter::LOW, 23000, d.sr, -3); };
	auto shot = [](TapeP t, double at, double g, Desk::Shot::Way w = Desk::Shot::AIR) { Desk::Shot s; s.clip = t; s.start = at; s.gain = g; s.way = w; return s; };
	{ Desk d; fixed(d); d.play(shot(T("shot"), 0.1, 1.7)); d.play(shot(T("step"), 1.2, 0.5)); d.play(shot(T("bump"), 1.8, 0.8, Desk::Shot::CASE)); d.play(shot(T("shot"), 2.0, 0.3)); std::vector<float> x(48000 * 6); d.render(x.data(), 48000 * 3); save(O + "/core_mic", x); }
	{ Desk d; fixed(d); d.play(shot(T("shot"), 0.1, 0.5, Desk::Shot::RADIO)); d.play(shot(T("step"), 0.8, 1, Desk::Shot::RADIO)); d.play(shot(T("key"), 1.5, 0.8, Desk::Shot::SPEAKER)); std::vector<float> x(48000 * 6); d.render(x.data(), 48000 * 3); save(O + "/core_radio", x); }
	for (int a : {0, 30, 60, 90, 120, 150, 180, -45, -90}) { std::vector<float> x(24000 * 2), in(24000), L(24000), R(24000); uint32_t s = 5; for (auto& y : in) { s = s * 1664525u + 1013904223u; y = (float)(s / 4294967296.0 * 2 - 1); } Ears e; const double r = a * PI / 180; for (int i = 0; i + 128 <= 24000; i += 128) e.run(&in[(size_t)i], &L[(size_t)i], &R[(size_t)i], 128, 48000, V3(std::sin(r), 0, -std::cos(r)), V3(1, 0, 0)); for (size_t i = 0; i < 24000; i++) { x[2 * i] = L[i]; x[2 * i + 1] = R[i]; } save(O + "/core_ear" + std::to_string(a), x); }
}
