// One shot in each kind of room, to hear how long it rings.   clang++ -std=c++20 -O2 ring.cpp ../../Source/HaldenWorks/Core/*.cpp -o ring && ./ring <folder>
#include "stage.h"
#include "../../Source/HaldenWorks/Core/HwMixer.h"
using namespace hw;
int main(int argc, char** argv) {
	const std::string out = argv[1]; Bank real, made, echo; made.wide = echo.wide = true; real.load(file("../../Import/data/bank.bin")); made.load(file("../../Import/data/made.bin")); echo.load(file("../../Import/data/echo.bin")); World w; w.load(Json::parse(words("../../Import/data/layout.json")));
	for (int kind = 0; kind < 5; kind++) { const char* zone[5] = {"hall", "bay", "corr", "offC", "hall"}; const char* name[5] = {"hall", "bay", "corr", "room", "dry"}; dice.s = 5; Sound s; s.luck.s = 9; if (kind == 4) s.open({&made, &real}); else s.open({&made, &real, &echo}); s.world = &w;
		std::vector<float> all, buf(1600); Cam cam; cam.p = V3(11, 1.4, -13); cam.up(); for (int i = 0; i < 330; i++) { if (i == 90) s.ownShot(kind == 0 || kind > 3 ? 1 : 0); s.update(1.0 / 60, cam, zone[kind], nullptr, 0, 0); std::fill(buf.begin(), buf.end(), 0.f); s.desk.render(buf.data(), 800); all.insert(all.end(), buf.begin(), buf.end()); }
		std::ofstream(out + "/ring_" + name[kind] + ".f32", std::ios::binary).write((const char*)all.data(), (std::streamsize)(all.size() * 4)); }
}
