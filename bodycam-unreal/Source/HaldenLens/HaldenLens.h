// What the game tells the body camera every frame. Picture coordinates run from the bottom left, 0 to 1, as in the web game.
#pragma once
#include "CoreMinimal.h"

struct HALDENLENS_API FHaldenLens
{
	bool bOn = false, bCut = true;      // bCut: the camera jumped, so nothing of the last frame counts
	float Time = 0.f, Dt = 1.f / 60.f, Fisheye = 0.42f, Dazed = 0.f, Glitch = 0.f, Flash = 0.f, Smudge = 0.22f, Rounding = 0.030f, Rim = 1.f, Dark = 0.87f; // Dark: how far it opens up in dark rooms
	float Real = 1.f;                   // 0 is the picture of the web game, 1 adds what real footage has on top
	float Every = 0.f;                  // seconds between recorded frames, 0 for every rendered one; 1/30 is what real cameras do
	FVector3f Mains = FVector3f::ZeroVector; // pulsing of lamps on mains power: strength, phase, bands in the picture
	bool bGauge = false;                // the light as numbers instead of a picture, see GaugePS
	bool bCompress = true; int32 Height = 1080; // lines the camera records; a larger screen shows them scaled up
	FVector3f Cover = FVector3f::ZeroVector, Band = FVector3f::ZeroVector;
	FVector4f Drops[12]; FVector4f Faces[11]; int32 FaceN = 0;

	/** Game thread. Counts from the next frame on. */
	static void Set(const FHaldenLens& Now);
};
