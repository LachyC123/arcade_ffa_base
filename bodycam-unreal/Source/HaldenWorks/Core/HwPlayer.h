// You: the officer behind the camera (player.js), and the camera on the chest when nobody is standing any more (chestcam.js).
// The gun leads and the camera follows it. Everything the body does reaches the picture through the vest.
#pragma once
#include "HwDoors.h"
#include "HwHands.h"
#include "HwMotion.h"
namespace hw {
/** Clipped to a vest: it goes wherever the chest goes, and the clip has a little play in it. */
class ChestCam {
public:
	V3 p, at, v, off, p0; Q4 q, oq, q0, rel; double k = 0, still = 0, cover = 0, palm = 0, hand = 0, edge[2] = {0, 1}, set = 0; bool fresh = true, ahead = false; /* ahead: whoever wears it has clipped it on so that it looks where they are going, however far they lean */ Spring sp{330, 13}, sr{290, 12}, sy{330, 15};
	explicit ChestCam(const World& world) : w(world) {}
	/** Start fresh on somebody's chest. */
	void cut() { fresh = true; k = still = cover = palm = hand = 0; for (Spring* s : {&sp, &sr, &sy}) s->x = s->v = 0; }
	/** Start from where the picture is now, so the change of owner cannot be seen. */
	void from(const Cam& c) { cut(); k = 1; p0 = c.p; q0 = c.q; }
	/** Where the clip is on this body, and which way the lens faces. */
	static void mount(Rig& r, V3& pos, Q4& rot) { rot = r.spine2->worldQ() * r.R(*r.spine2).q.inv(); pos = r.spine2->at() + rot * V3(0.045, 0.015, 0.192); rot = rot * Q4::axis(UP, PI); } // left of the zip, on the front of the vest
	void follow(Rig& r, bool dead, double dt, Cam& cam);
private:
	const World& w;
};
/** What your own body has to do when you are not looking at it: HwCrowd.h builds it from the same people as everybody else. */
struct Shell { ChestCam cam; explicit Shell(const World& w) : cam(w) {} virtual ~Shell() {} virtual void hide() = 0; virtual void live(Player& P, double dt) = 0; virtual void drop(Player& P, const Blow& hit) = 0; virtual void update(double dt) = 0; virtual Rig& body() = 0; virtual bool isDown() const = 0; virtual Body* flesh() = 0; };
/** What a bullet along a line would do to somebody. miss: how far it went by, when it did not hit. */
struct Struck { enum { NONE, HIT, MISS } k = NONE; double t = 0, dmg = 0, miss = 0; bool head = false; const char* part = "body"; };
struct DamageO { Person* by = nullptr; bool head = false, blast = false; const char* part = "body"; double push = 1; }; // push: the blow, next to a pistol bullet's

/** Where the pistol rests relative to the lens, and where the shoulders are behind it. */
struct Pose0 {
	V3 hip{0.03, -0.158, -0.42}, ads{0, -0.105, -0.465}, chest{0, -0.10, 0.066}, elbow{0.5, -1, 0};
	/** Where the lens sits, seen from between the eyes of whoever wears it, and which way its clip lets it face: up, left, tilted. Nought in the web game, where the picture is taken at the height of the chin. */
	V3 lens, clip;
	/** How far the gun may wander from the middle of the picture before the chest has to follow: sideways at the hip and with raised sights, then the same up and down. */
	double roam[4] = {0.17, 0.045, 0.10, 0.03};
	/** How loose the clip is: it trembles for a moment after every step and every shot. */
	double loose = 0;
	/** A camera clipped to the front of a vest: lower than the shoulders, so the arms come past it from both sides, a little left of the zip, never quite level. */
	static Pose0 vest() { Pose0 o; o.hip = {0.034, -0.140, -0.415}; o.ads = {0.006, -0.098, -0.455}; o.elbow = {0.42, -1, 0.12}; o.lens = {-0.035, -0.085, -0.060}; o.clip = {0.045, 0, 0.018}; o.roam[0] = 0.20; o.roam[1] = 0.095; o.roam[2] = 0.12; o.roam[3] = 0.060; o.loose = 1; return o; }
};
/** Everything about carrying the rifle that differs from the pistol, in the same terms as Pose0. The lens and its clip are the same: it is the same camera. */
struct Carry {
	V3 hip{0.058, -0.140, -0.225}, ads{0, -0.1274, 0.0055}, chest{0, -0.165, 0.070}, elbow{0.95, -0.80, 0.25}, under{-0.25, -1, 0.05}; // aiming, the eyepiece stands a good five centimetres in front of the lens
	double blade = 0.46, run[6] = {0.050, -0.250, -0.270, 0.08, 0.95, 0.12}, wall[6] = {0.040, -0.235, -0.195, 0.98, 0.10, 0.12}, low[6] = {0.006, -0.040, 0.006, -0.23, 0.06, 0.05}, feel[3] = {1.10, 0.88, 0.62};
	/** The shotgun: a hand shorter, a lower line of sight, and a ring to look through instead of a telescope, which can stand further off. */
	static Carry pump() { Carry o; o.hip = {0.066, -0.168, -0.262}; o.ads = {0, -0.1135, -0.100}; o.chest = {0, -0.160, 0.072}; o.elbow = {0.90, -0.85, 0.22}; o.under = {-0.12, -1, 0.10}; o.blade = 0.36; o.feel[0] = 0.92; o.feel[1] = 0.72; o.feel[2] = 0.50; return o; } // blade: how far the body stands turned behind it, left shoulder in front; then where it goes at a run, in front of a wall, when nothing is happening, and how far ahead it meets a wall
};
constexpr int MAG = 8;
class Player : public Person {
public:
	Game& g; World& world; Rig rig; Pistol gun; Pose0 pose0; rifle::Rifle rfl; pump::Shotgun sg; Carry carry, carry2 = Carry::pump(); const Carry& bearing() const { return arm == SHOTGUN ? carry2 : carry; } std::unique_ptr<Shell> shell;
	// ---- what the picture shows
	M4 gunM, heldM; Q4 gunQ; bool showArms = true, held = false, brass = false; int lostGun = -1; struct Torch { bool on = false; V3 pos, dir{0, 0, -1}; } torch;
	// ---- state, under the names the web game uses
	/** Which gun is in hand: 0 the pistol, 1 the rifle, 2 the shotgun. `both`: you own all of them, which nobody does in the web game. `pick`: the one a round starts with. `last`: the one before this. For the shotgun `ammo` counts the shells under the barrel and `mags` every loose one. */
	bool both = false, opened = false, bLoad = false; int arm = 0, pick = 0, wish = -1, lostArm = 0, last = -1; double boltT = 0, still = 0; struct Kept { int ammo = 0, mags = 0; bool chambered = true, magIn = true, opened = false; } kept[ARMS];
	int full() const { return make(arm).full; } const V3& sightAt() const { return arm == SHOTGUN ? pump::EYE : rifle::EYE; } bool working() const { return act && act->stroke >= 0 && act->stroke != rifle::PEEK; }
	double pitch = 0, aimYaw = 0, aimPitch = 0, ads = 0, crouch = 0, lean = 0, sprint = 0, ready = 0, health = 100, deadT = 0, stress = 0.12, stride = 0, breath = 0, sinceShot = 99, sinceDanger = 99, actT = 0, idleT = 0, trig = 0, lensBusy = 0, regripWait = 0.5, one = 0, settle = 0, turned = 0, lastYaw = 0, fright = 0, used = 0, numb = 0, limp = 0, buckle = 0, wind = 0, pinned = 0, gasp = 0, rest = 1, sinceFix = 0, string = 0, heat = 0, cool = 0, dry = 0, climb = 0, curseT = 0, jamAt = -99, habitT = 0.8, wiping = 0, contactT = 0;
	bool headshot = false, chambered = true, magIn = true, wantCrouch = false, aiming = false, going = false, pull = false, jam = false, jamNext = false, nojam = false, contact = false, calledIn = false, back = false, onCase = false, lensFix = false, habitDone = false, gripped = false, fireHeld = false; int ammo = MAG, mags = 6; const Zone* zone = nullptr; std::string lastHabit, kindLast; Blow lastHit;
	double prop = 0, propW = 0, propT = 0, hush = 0, air = 1, ledge = 0, ledgeT = 0, ledgeN = 0, sinkV = 0; bool spent = false; /* ledge: how high the thing right in front ends, when it is one to shoot over */ double perch(const Input& in, double low, double dt); /* prop: the gun lies on something or against it. hush: the breath stops by itself before a careful shot, as long as there is air */ 
	double hips = 0, side8 = 0, rear8 = 0, stepLen = 0.6, nod = 0, sway = 1; V3 aimDir; std::shared_ptr<Act> act; size_t actE = 0; HandAt hold; struct Slip { double p = 0, y = 0, r = 0; } slip;
	struct Six { Spring x, y, z, p, yw, r; } sp, gs; struct Kick { Spring p, z, y, yw, r, push; } rc; struct { Spring p, r, z; } shk; Spring ln, hu, kn; struct { double x = 0, z = 0, vx = 0, vz = 0, t = 9, last = 0; int n = 0; } bal;

	Player(Game& game, const BodyData& arms);
	void reset(const V3& at = V3(0, 0, 6), double yaw0 = 0);
	double armsBusy() const { return busyArms; } double punch() const override { return make(arm).punch; }
	void shock(double k) { stress = clamp(stress + k, 0, 1); sinceDanger = 0; }
	V3 aimAt() const override { return {eye.x, eye.y - 0.10, eye.z}; } double crouching() const override { return crouch; } bool torchOn() const override { return torch.on; } double facing() const override { return yaw + PI; } void patted(Person&) override { tapped(); } void nudged(Person&) override { if (dead) return; gs.p.kick(-3.4); gs.r.kick(1.6); gs.y.kick(-0.7); aimPitch -= 0.05; sp.p.kick(-0.25); g.audio.knock("cloth", 1.0, 0.95); g.audio.knock("tick", 0.8, 0.9); } Body* flesh() override { return shell ? shell->flesh() : nullptr; }
	Struck hitTest(const V3& o, const V3& d, double reach) const;
	void quake(double k); void heardShot(Person* src); void nearMiss(double d, const V3* from = nullptr, const V3* to = nullptr); void curse(double k); void closeStrike(double d); void startle(double k, double from = 0); void tapped(); void atDoor(Leaf& L, const char* what, double k) override;
	void damage(double n, const V3& from, const DamageO& o = {}); void setTorch(bool on, bool quiet = false); void begin(Act a); void abort(); void reload(); void check_(); void fire(); void habit(bool first = false); void copy(); void change(int to);
	/** Down on one knee beside whoever lies there and is not dead: false when there is nobody. For one of ours a hand on the chest; for one of theirs that, and a shot. */
	bool beside(); Body* beside1 = nullptr; double stoop = 0; bool wasLow = false; double wasPitch = 0; void besideHand(double dt);
	void update(double dt, const Input& in); double trkAt(int i) const { return trk[i]; } bool doing(const char* n) const { return act && act->name == n; }
private:
	float ch[6] = {}, cg[6] = {}, trk[6] = {}, camOff[6] = {}, bod[3] = {}, hd[6] = {}; double feet = 0; /* feet: which way they go, seen from the chest */ double camVY = 0, camVP = 0, sprintT = 0, busyArms = 0, stepT = 0, tilt = 0, dripT = 0.3, lastAY = 0, lastAP = 0, pulse = 0, finger = 0; int sideStep = 0; bool hadAim = false, hasHold = false, hasMag = false, guided = false, wasAim = false; M4 magHome, magLocal, camM, lensM; V3 lensP, hang; Spring clipP{3200, 22}, clipR{2700, 19}; Q4 camQ; std::vector<std::array<double, 7>> knocks; std::vector<std::array<double, 9>> blows;
	Frames frames() const { return {gunM, camM, g.cam.m, gunQ, camQ, g.cam.q}; }
	HandPose handNow0() const { return act && !gripped && hasHold ? handNow(hold, frames()) : POSE().grip; }
	void rearm(int to); void feed(double dt); void bolt(int kind); void shoot(); bool boltEvent(const std::string& n); void boom(); bool pumpEvent(const std::string& n); void fill(); void die(); void event(const std::string& n); void dropMag(bool fromHand); void recoil(double dt); void thump(double dt); void footfall(double s, double F, bool run, bool quiet); void actions(double dt, const Input& in, double load); void doorHand(); void poseGun(double dt, double T, double load, double breathe, double ph); double reach(int side, const V3& p) { Rig::Arm& A = rig.arms[side]; A.U->up(); return std::max(0.0, A.U->at().dist(p) - (A.a + A.b) * 0.965); } void deathCam(double dt);
};
} // namespace hw
