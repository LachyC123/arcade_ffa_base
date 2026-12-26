// See loose.mjs.
#include "stage.h"
#include "../../Source/HaldenWorks/Core/HwLoose.h"
#include "../../Source/HaldenWorks/Core/HwPlayer.h"
using namespace hw;
struct BoxHost : Host { World* w = nullptr; Hit ray(const V3& o, const V3& d, double far1) override { return w->boxRay(o, d, far1); } };
int main(int n, char** a1) {
	ToldAudio audio; BoxHost host; ToldFx fx; Json layout = Json::parse(words("../../Import/data/layout.json")); ToldGame g(host, audio, fx); g.people.load(file("../../Import/data/people.hwb")); g.world.load(layout); host.w = &g.world; Doors hung(g, layout); for (auto& l : hung.all) g.world.unbox(l->box); { std::vector<Box*> frames; for (Box* b : g.world.boxes) { bool in = false; for (auto& c : g.world.grid) for (Box* o : c.second) in = in || o == b; if (!in) frames.push_back(b); } for (Box* b : frames) g.world.unbox(b); } // the test's web side has neither leaves nor their frames
	noted = 0; Loose T(g, Json::parse(words("../../Import/data/loose.json"))); T.panes.tips = false; for (auto& x : T.all) Put("box") << (x->box ? 1 : 0); dice.s = 3; Papers papers(g, 8); for (size_t i = 0; i < 8; i++) { papers.list[i].q = Q4::yxz(0, (double)i * 0.7, 0); papers.list[i].k = (double)i * 0.9; } papers.t = 12;
	struct Runner : Person { using Person::Person; }; Ragdoll* rag = nullptr; Body who(g, "Soldier1", {-6, 0, -12}, 0, false, false); { const uint32_t s = dice.s; who.rag = std::make_unique<Ragdoll>(who.rig, g.world, V3(), Blow(), audio); dice.s = s; rag = who.rag.get(); for (auto& p : rag->p) p = V3(); for (auto& p : rag->o) p = V3(); rag->done = false; } noted = 0; dice.s = 5; double dt = 1.0 / 60; std::vector<Person*> crowd{&who}; g.crowd = crowd;
	const int N = n > 1 ? std::atoi(a1[1]) : 1500; for (int i = 0; i < N; i++) {
		dt = i % 5 == 2 ? 1.0 / 40 : 1.0 / 60; const int k = (i / 12) % 83; Thing& x = *T.all[(size_t)k]; const double a = i * 0.37;
		if (i % 4 == 0) { const V3 v(std::cos(a * 0.1) * 3.4, 0, std::sin(a * 0.1) * 3.4), p = V3(x.p.x, 0, x.p.z).with(v, -0.05); const double r = T.walk(p, v, dt); Put("drag" + std::to_string(i)) << r; }
		if (i % 12 == 5) { const V3 o = x.p + V3(std::cos(a) * 2, 0.7, std::sin(a) * 2), d = normV(x.p + V3(0, x.h.y * 0.2, 0) - o); const Hit h = T.shot(o, d, 20); Put("shot" + std::to_string(i)) << (h.yes ? h.t : -1) << (h.yes ? h.n : V3()); if (h.yes) T.strike(h, d); }
		if (i % 50 == 9) T.drop(M4::comp({4 + (i % 700) * 0.02, 1.2, -12 - (i % 900) * 0.015}, Q4::xyz(a, a * 2, 0.3)), {std::cos(a), 0.5, std::sin(a)}, i % 100 == 9);
		if (i % 90 > 60) { const Thing& y = *T.all[(size_t)((k + 20) % 83)]; for (int j = 0; j < 15; j++) { rag->o[j] = rag->p[j]; rag->p[j] = {y.p.x + std::cos(j) * 0.2, 1.2 - ((i % 30) / 30.0) * 1.1 + j * 0.02, y.p.z + std::sin(j) * 0.2}; } T.fall(*rag); }
		if (i % 40 == 11) { Leaf L; L.x = x.p.x - 0.4; L.y = -x.p.z; L.w = 0.9; L.vc = 0; L.c = 1; L.s = 0; L.om = i % 80 == 11 ? 4 : -4; L.S = 1; T.sweep(L); Put("leaf" + std::to_string(i)) << L.om; }
		if (i % 9 == 3) { auto& p = T.panes.list[(size_t)(i * 7) % T.panes.list.size()]; const V3 at = (p.lo + p.hi) * 0.5, m = normV({p.alongX ? 1 : 0.2, 0.05, p.alongX ? 0.2 : 1}) * (i % 2 ? 1 : -1); T.panes.cross(at.with(m, -3), m, 3.5); }
		if (i == 400 || i == 1300) { const V3 p = i == 400 ? V3(12, 0.4, -22) : V3(5, 0.4, -14); papers.push(p, 9, 6); T.blast(p); } if (i == 900) T.reset(); if (i % 60 == 20) papers.push({6.4, 0.6, -12.2}, 1.1, 1.2);
		T.update(dt); const V3 s = papers.list[(size_t)(i % 8)].p; who.pos = i % 100 < 10 ? V3(s.x + 0.2, 0, s.z) : V3(-50, 0, 0); who.vel = {3, 0, 1}; papers.update(dt);
		if (i % 12 == 0) { const std::string I = std::to_string(i); int moving = 0; for (size_t j = 0; j < T.all.size(); j++) { Thing& o = *T.all[j]; moving += o.on; if (o.moved) Put("thing" + I + "." + std::to_string(j)) << o.p << o.q; } Put("awake" + I) << moving << (double)T.all.size(); for (size_t j = 0; j < 8; j++) Put("paper" + I + "." + std::to_string(j)) << papers.list[j].p << papers.list[j].q; int gone = 0; for (auto& p : T.panes.list) gone += p.gone; Put("glass" + I) << gone << (double)T.panes.stay.size(); for (size_t j = 0; j < T.panes.bits.size(); j++) { auto& o = T.panes.bits[j]; if (o.on) Put("shard" + I + "." + std::to_string(j)) << o.p << o.q; } }
	}
}
