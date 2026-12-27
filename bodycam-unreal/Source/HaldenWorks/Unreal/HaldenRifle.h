// The bolt-action rifle and the pump-action shotgun in the parts they move in, the same for your own hands, for the others and for one that lies on the floor.
#pragma once
#include "HaldenBridge.h"
#include "Core/HwRifle.h"
#include "Core/HwShotgun.h"

namespace Halden
{
	struct FRifle
	{
		enum EPart : int32 { Body, Wrap, Scope, Eye, Front, Bolt, Cock, Trigger, Mag, Round, Case, Light, PARTS, LYING = Round }; // Light: taped on. LYING: as many as there are to see of one on the floor
		static const TCHAR* Name(int32 i) { static const TCHAR* const N[PARTS] = { TEXT("Body"), TEXT("Wrap"), TEXT("Scope"), TEXT("Eye"), TEXT("Front"), TEXT("Bolt"), TEXT("Cock"), TEXT("Trigger"), TEXT("Mag"), TEXT("Round"), TEXT("Case"), TEXT("Light") }; return N[i]; }
		static FString Path(int32 i) { return FString::Printf(TEXT("/Game/Halden/Gun/SM_Rifle_%s.SM_Rifle_%s"), Name(i), Name(i)); }
		static constexpr double GLASS = 0.01128; // half of the glass you look into, eye_r_cm in rifle.json
		hw::V3 Home[PARTS];
		/** From Import/gun/rifle.json: where each part sits when the bolt is shut. */
		void Read(const hw::Json& J) { for (int32 i = 0; i < PARTS; i++) { const hw::Json& H = J["parts"][TCHAR_TO_UTF8(Name(i))]["home_cm"]; Home[i] = hw::V3(H[0].n(), H[2].n(), H[1].n()) * 0.01; } }
		/** Where a part is, seen from the gun, and whether it is there at all. */
		bool At(int32 i, const hw::rifle::Rifle& R, hw::M4& To) const
		{
			const hw::V3 Across(0, 0, 1); switch (i)
			{
			case Bolt: To = R.bolt(); return true;
			case Cock: To = R.tail(); return true;
			case Trigger: To = hw::M4::comp(Home[i], hw::Q4::axis(Across, -0.3 * R.trig)); return true;
			case Round: To = hw::M4::comp(R.riding ? R.coming() : hw::rifle::TOP, hw::Q4::axis(Across, R.riding ? R.nose() : 0.0)); return R.round;
			case Case: To = hw::M4::comp(R.spent(), hw::Q4()); return R.brass && R.back > 0.05;
			case Mag: To = hw::M4::comp(Home[i], hw::Q4()); return R.mag;
			default: To = hw::M4::comp(Home[i], hw::Q4()); return true;
			}
		}
	};

	struct FShotgun
	{
		enum EPart : int32 { Body, Pump, Bolt, Lifter, Trigger, Side, Round = Side + hw::pump::SADDLE, Hull, Light, PARTS, LYING = Round }; // Side: the shells in the saddle, the front one first; Round: the one that is being chambered. LYING: as many as there are to see of one on the floor
		static const TCHAR* Name(int32 i) { static const TCHAR* const N[Side] = { TEXT("Body"), TEXT("Pump"), TEXT("Bolt"), TEXT("Lifter"), TEXT("Trigger") }; return i < Side ? N[i] : i <= Round ? TEXT("Shell") : i == Hull ? TEXT("Hull") : TEXT("Light"); }
		static FString Path(int32 i) { return FString::Printf(TEXT("/Game/Halden/Gun/SM_Shotgun_%s.SM_Shotgun_%s"), Name(i), Name(i)); }
		hw::V3 Home[PARTS];
		/** From Import/gun/shotgun.json: where each part sits when the action is shut. */
		void Read(const hw::Json& J) { for (int32 i = 0; i < Side; i++) { const hw::Json& H = J["parts"][TCHAR_TO_UTF8(Name(i))]["home_cm"]; Home[i] = hw::V3(H[0].n(), H[2].n(), H[1].n()) * 0.01; } }
		/** Where a part is, seen from the gun, and whether it is there at all. */
		bool At(int32 i, const hw::pump::Shotgun& S, hw::M4& To) const
		{
			const hw::V3 Across(0, 0, 1); if (i >= Side && i < Round) { To = hw::pump::saddle(i - Side).m(); return i - Side < S.side; } switch (i)
			{
			case Pump: To = hw::M4::comp(Home[i] + S.slide(), hw::Q4()); return true;
			case Bolt: To = hw::M4::comp(Home[i] + S.bolt(), hw::Q4()); return true;
			case Lifter: To = hw::M4::comp(Home[i], hw::Q4::axis(Across, S.ramp())); return true;
			case Trigger: To = hw::M4::comp(Home[i], hw::Q4::axis(Across, -0.3 * S.trig)); return true;
			case Round: To = S.riding ? S.coming() : S.claw(); return S.riding || S.live;
			case Hull: To = S.claw(); return S.hull;
			default: To = hw::M4::comp(Home[i], hw::Q4()); return true;
			}
		}
	};
}
