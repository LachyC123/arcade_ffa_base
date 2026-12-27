// What may be written over the picture: the stamp of the camera, the words people say, and the score for as long as somebody asks for it. And the menu.
// Laid out by hand on a sheet 900 high, so that it looks the same on every screen.
#pragma once
#include "HaldenBridge.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SLeafWidget.h"

enum class EHaldenInk : uint8 { Text, Narrow, Bold, Mono };
/** Draws on the sheet, and remembers where the buttons are. */
class FHaldenPen
{
public:
	float W = 1600.f, H = 900.f;
	void Box(float X, float Y, float Wide, float High, const FLinearColor& C); void Dot(float X, float Y, float Radius, const FLinearColor& C); void Fade(float X, float Y, float Wide, float High, const FLinearColor& Left, const FLinearColor& Right);
	/** `Size` is the height of the letters' line in the units of the sheet. Align: 0 starts at X, 0.5 is centred on it, 1 ends there. */
	float Text(float X, float Y, const FString& What, EHaldenInk Font, float Size, const FLinearColor& C, float Align = 0.f, bool bShade = false); float Wide(const FString& What, EHaldenInk Font, float Size) const;
	/** A field for the mouse. True when it is over it now. */
	bool Zone(int32 Id, float X, float Y, float Wide, float High);

	FSlateWindowElementList* Out = nullptr; const FGeometry* On = nullptr; int32 Layer = 0; float K = 1.f; const FSlateFontInfo* Fonts = nullptr; const FSlateBrush *White = nullptr, *Round = nullptr; FVector2f Mouse = FVector2f(-1, -1); int32 Hot = 0;
};

struct FHaldenDesk
{
	enum EPage { Title, Play, Pause, Report } Page = Title; bool bBomb = false, bAlways = false, bBlood = true, bSoft = false, bSubs = true, bBaked = false, bVideo = false; int32 Size = 3, Target = 4, Level = 1, Arm = 0; /* the gun you start a round with, hw::Arm */ float Look = 1.f, Loud = 0.9f;
	enum EButton { None, Go, Leave, Quit, Elim = 10, Bomb, Teams = 20, Rounds = 30, Bots = 40, Score = 50, Blood = 60, Flash = 70, Words = 80, Speed = 90, Volume = 100, Lamps = 110, Video = 120, Guns = 130 }; bool bGuns = false; // there is more than the pistol to choose from
	bool bLoading = false; FString Unit; int32 Hot = 0; FVector2f Mouse = FVector2f(-1, -1); float Up = 1.f, Aspect = 1.78f; // of the lens, to put a name over somebody's head
	void Load(); void Save() const; void Press(int32 Button);
	void Paint(FHaldenPen& P, const hw::Rules& G) const;
private:
	void Stamp(FHaldenPen& P, const hw::Rules& G) const; void Bar(FHaldenPen& P, const hw::Rules& G) const; float Table(FHaldenPen& P, const hw::Match& M, float X, float Y) const; void Menu(FHaldenPen& P, const hw::Rules& G) const;
};

class SHaldenSheet : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SHaldenSheet) {} SLATE_END_ARGS()
	void Construct(const FArguments& Args); TFunction<void(FHaldenPen&)> Draw;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& On, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1, 1); }
private:
	FSlateFontInfo Fonts[4]; TUniquePtr<FSlateBrush> Round;
};
