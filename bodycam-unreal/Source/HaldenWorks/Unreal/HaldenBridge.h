// Between the core and Unreal. The core counts in metres with y up, Unreal in centimetres with z up, and each is the other's mirror image.
#pragma once
#include "CoreMinimal.h"
// Both sides use some of the same short names for different things.
#pragma push_macro("check")
#pragma push_macro("verify")
#pragma push_macro("near")
#pragma push_macro("far")
#pragma push_macro("small")
#pragma push_macro("min")
#pragma push_macro("max")
#pragma push_macro("PI")
#pragma push_macro("TEXT")
#pragma push_macro("interface")
#pragma push_macro("E")
#include "Core/HwRules.h"
#include "Core/HwMixer.h"
#include "Core/HwLoose.h"
#pragma pop_macro("E")
#pragma pop_macro("interface")
#pragma pop_macro("TEXT")
#pragma pop_macro("PI")
#pragma pop_macro("max")
#pragma pop_macro("min")
#pragma pop_macro("small")
#pragma pop_macro("far")
#pragma pop_macro("near")
#pragma pop_macro("verify")
#pragma pop_macro("check")

namespace Halden
{
	inline FVector Way(const hw::V3& V) { return FVector(V.x, V.z, V.y); }          // a direction
	inline FVector Spot(const hw::V3& V) { return Way(V) * 100.0; }                 // a place
	inline FQuat Turn(const hw::Q4& Q) { return FQuat(-Q.x, -Q.z, -Q.y, Q.w).GetNormalized(); }
	inline FTransform Set(const hw::M4& M) { return FTransform(Turn(hw::Q4::rot(M)), Spot(M.pos())); }
	inline hw::V3 Way(const FVector& V) { return hw::V3(V.X, V.Z, V.Y); }
	inline hw::V3 Spot(const FVector& V) { return Way(V) * 0.01; }
	/** The lens looks along -z there and along +x here. */
	inline FQuat View(const hw::Q4& Q) { return FRotationMatrix::MakeFromXZ(Way(Q * hw::V3(0, 0, -1)), Way(Q * hw::V3(0, 1, 0))).ToQuat(); }
}
