// The bolt-action rifle in the parts it moves in, the same for your own hands, for the others and for one that lies on the floor.
#pragma once
#include "HaldenBridge.h"
#include "Core/HwRifle.h"

namespace Halden
{
	struct FRifle
	{
		enum EPart : int32 { Body, Wrap, Scope, Eye, Front, Bolt, Cock, Trigger, Mag, Round, Case, PARTS, LYING = Round }; // LYING: as many as there are to see of one on the floor
		static const TCHAR* Name(int32 i) { static const TCHAR* const N[PARTS] = { TEXT("Body"), TEXT("Wrap"), TEXT("Scope"), TEXT("Eye"), TEXT("Front"), TEXT("Bolt"), TEXT("Cock"), TEXT("Trigger"), TEXT("Mag"), TEXT("Round"), TEXT("Case") }; return N[i]; }
		static FString Path(int32 i) { return FString::Printf(TEXT("/Game/Halden/Gun/SM_Rifle_%s.SM_Rifle_%s"), Name(i), Name(i)); }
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
		/** The weapon light, modelled for the rail under the pistol, taped to the left of the fore-end instead. */
		static hw::M4 Lamp() { return hw::M4::comp(hw::rifle::LAMP, hw::Q4::axis(hw::V3(1, 0, 0), UE_DOUBLE_HALF_PI)) * hw::M4::comp(hw::V3(-0.168, -0.0245, 0), hw::Q4()); }
	};
}
