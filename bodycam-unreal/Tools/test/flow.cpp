// The way through the game as HaldenMode.cpp goes it: menu, match, pause, left halfway, the menu again, a whole match to the end, "play again". Built with the sanitizers, so anything used after it is gone stops it.   sh flow.sh
#include "stage.h"
#include "../../Source/HaldenWorks/Core/HwRules.h"
#include "../../Source/HaldenWorks/Core/HwPlayer.h"
using namespace hw;
struct BoxHost : ToldHost { World* w = nullptr; Hit ray(const V3& o, const V3& d, double reach) override { return w->boxRay(o, d, reach); } };
int main(int argc, char** argv) {
	if (!std::freopen("/dev/null", "w", stdout)) return 1; ToldAudio audio; ToldFx fx; BoxHost host; Rules g{host, audio, fx}; const Json layout = Json::parse(words("../../Import/data/layout.json")); g.people.load(file("../../Import/data/people.hwb")); g.world.load(layout); host.w = &g.world; Doors doors(g, layout); g.doors = &doors; dice.s = argc > 1 ? (uint32_t)std::atoi(argv[1]) : 5; const int part = argc > 2 ? std::atoi(argv[2]) : 0;
	g.you = std::make_unique<Player>(g, g.people.bodies["Arms"]); g.me = g.you.get(); g.you->shell = std::make_unique<Fallen>(g, "Officer", true); g.kits[0] = {{"Officer", true, false, 0}, {"Soldier3", true, true, 0}, {"Soldier1", true, false, 0}, {"Soldier2", true, false, 0}}; g.kits[1] = {{"Soldier3", true, true, 1}, {"Soldier1", true, false, 1}, {"Soldier2", true, false, 1}, {"Soldier3", true, true, 1}, {"Soldier1", true, false, 1}};
	std::vector<std::unique_ptr<Body>> waiting; bool over = false; g.matchOver = [&](const Match&) { over = true; }; g.tips = [&] { g.caption("", "tips", 6); };
	auto title = [&] { g.match.reset(); g.crowd.clear(); g.clearTimers(); g.tidy(); g.hud = Hud(); g.cutting.reset(); g.reboot(0); g.you->reset(V3(-8, 0, 5), 0); g.you->setTorch(false, true); g.you->shell->hide(); waiting.clear();
		for (auto [k, x, y, yaw] : {std::tuple{0, 7.6, 9.6, 2.7}, {1, 9.6, 12.4, 2.2}, {3, 6.9, 13.6, 3.4}}) { const Rules::Kit& K = g.kits[0][(size_t)k]; auto b = std::make_unique<Body>(g, K.model, V3(x, 0, -y), yaw, K.helmet, K.goggles); b->team = "blue"; b->home = b->pos; b->wait = rand(6, 30); waiting.push_back(std::move(b)); }
		for (int i = 0; i < 400; i++) { g.time += 1.0 / 60; for (auto& b : waiting) b->update(1.0 / 60); doors.update(1.0 / 60); } for (auto& b : waiting) { const V3 f = b->face(); std::fprintf(stderr, "waiting: face at %.2f %.2f %.2f\n", f.x, f.y, f.z); } };
	int seen = 0; auto play = [&](const Match::Setup& s, int most) { waiting.clear(); over = false; g.open(s); int i = 0; for (; i < most && !over; i++) { Input in; in.moveY = i % 400 < 200; in.lookX = i % 90 < 30 ? 0.03 : 0; in.fire = i % 50 == 0; in.next = i % 300 == 0; in.board = i % 500 < 60; g.step(1.0 / 60, in); for (Person* x : g.crowd) if (Body* b = x->flesh(); b && !x->retired) seen += b->face().y > 0; }
		std::fprintf(stderr, "%s %dv%d: %d frames, %s, %d:%d after %d rounds, %d in the crowd\n", s.bomb ? "bomb" : "elimination", s.size, s.size, i, over ? "over" : "left halfway", g.match->score[0], g.match->score[1], g.match->round, (int)g.crowd.size()); };
	title(); if (part != 2) { play({false, 5, 1, 1}, 900); title(); play({true, 4, 1, 2}, 60 * 200); } if (part != 1) { play({false, 3, 1, 1}, 60 * 200); play({true, 5, 2, 1}, 1500); title(); } std::fprintf(stderr, "fine\n");
}
