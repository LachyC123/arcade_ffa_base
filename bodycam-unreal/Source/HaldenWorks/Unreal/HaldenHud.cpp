#include "HaldenHud.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

static FLinearColor Tone(uint32 Rgb, float A = 1.f) { FLinearColor C(FColor((Rgb >> 16) & 255, (Rgb >> 8) & 255, Rgb & 255)); C.A = A; return C; }
static const uint32 INK = 0xf3f4f1, DIM = 0xb9bdb8, BLUE = 0x8cc2ff, RED = 0xff8674, REC = 0xf0281e;
static FString Say(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }

// ------------------------------------------------------------------ the pen
void SHaldenSheet::Construct(const FArguments&)
{
	const TCHAR* Files[4] = { TEXT("Barlow_500Medium.ttf"), TEXT("BarlowSemiCondensed_600SemiBold.ttf"), TEXT("BarlowSemiCondensed_700Bold.ttf"), TEXT("B612Mono_400Regular.ttf") };
	for (int32 i = 0; i < 4; i++) { const FString Made = FPaths::ProjectDir() / TEXT("Import/fonts") / Files[i], Packed = FPaths::ProjectContentDir() / TEXT("HaldenData/fonts") / Files[i]; Fonts[i] = FSlateFontInfo(MakeShared<const FStandaloneCompositeFont>(NAME_None, FPaths::FileExists(Made) ? Made : Packed, EFontHinting::Default, EFontLoadingPolicy::LazyLoad), 12.f); }
	Round = MakeUnique<FSlateRoundedBoxBrush>(FLinearColor::White, FVector2f(16.f, 16.f)); SetVisibility(EVisibility::HitTestInvisible); ForceVolatile(true);
}
int32 SHaldenSheet::OnPaint(const FPaintArgs& Args, const FGeometry& On, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	if (!Draw) return Layer; const FVector2f S(On.GetLocalSize()); if (S.X < 8 || S.Y < 8) return Layer; FHaldenPen P; P.K = FMath::Min(S.Y / 900.f, S.X / 1180.f); P.H = S.Y / P.K; P.W = S.X / P.K; P.Out = &Out; P.On = &On; P.Layer = Layer; P.Fonts = Fonts; P.White = FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox")); P.Round = Round.Get(); Draw(P); return P.Layer + 1;
}
static FPaintGeometry At(const FHaldenPen& P, float X, float Y, float W, float H) { return P.On->ToPaintGeometry(FVector2f(W * P.K, H * P.K), FSlateLayoutTransform(FVector2f(X * P.K, Y * P.K))); }
void FHaldenPen::Box(float X, float Y, float Wide, float High, const FLinearColor& C) { FSlateDrawElement::MakeBox(*Out, ++Layer, At(*this, X, Y, Wide, High), White, ESlateDrawEffect::None, C); }
void FHaldenPen::Dot(float X, float Y, float Radius, const FLinearColor& C) { FSlateDrawElement::MakeBox(*Out, ++Layer, At(*this, X - Radius, Y - Radius, Radius * 2, Radius * 2), Round, ESlateDrawEffect::None, C); }
void FHaldenPen::Fade(float X, float Y, float Wide, float High, const FLinearColor& Left, const FLinearColor& Right)
{
	TArray<FSlateGradientStop> Stops; Stops.Add(FSlateGradientStop(FVector2f(0.f, 0.f), Left)); Stops.Add(FSlateGradientStop(FVector2f(Wide * K, 0.f), Right)); FSlateDrawElement::MakeGradient(*Out, ++Layer, At(*this, X, Y, Wide, High), Stops, Orient_Vertical);
}
static FSlateFontInfo Cut(const FHaldenPen& P, EHaldenInk Font, float Size) { FSlateFontInfo F = P.Fonts[int32(Font)]; F.Size = Size * P.K * 0.75f; return F; } // letters are counted in points, 72 to 96 of these units
float FHaldenPen::Wide(const FString& What, EHaldenInk Font, float Size) const { return float(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(FStringView(What), Cut(*this, Font, Size)).X) / K; }
float FHaldenPen::Text(float X, float Y, const FString& What, EHaldenInk Font, float Size, const FLinearColor& C, float Align, bool bShade)
{
	if (What.IsEmpty()) return 0.f; const float Long = Wide(What, Font, Size); const FSlateFontInfo F = Cut(*this, Font, Size); X -= Long * Align; Y -= Size * 0.1f; // the line of a font stands a little higher than its size says
	if (bShade) { FSlateDrawElement::MakeText(*Out, ++Layer, At(*this, X, Y + 1.4f, Long + 4, Size * 1.4f), What, F, ESlateDrawEffect::None, FLinearColor(0, 0, 0, C.A * 0.8f)); FSlateDrawElement::MakeText(*Out, Layer, At(*this, X + 0.8f, Y + 0.6f, Long + 4, Size * 1.4f), What, F, ESlateDrawEffect::None, FLinearColor(0, 0, 0, C.A * 0.5f)); }
	FSlateDrawElement::MakeText(*Out, ++Layer, At(*this, X, Y, Long + 4, Size * 1.4f), What, F, ESlateDrawEffect::None, C); return Long;
}
bool FHaldenPen::Zone(int32 Id, float X, float Y, float Wide, float High) { const bool bOver = Mouse.X >= X && Mouse.X < X + Wide && Mouse.Y >= Y && Mouse.Y < Y + High; if (bOver) Hot = Id; return bOver; }

// ------------------------------------------------------------------ what somebody chose, kept for next time
static const TCHAR* const SECTION = TEXT("HaldenWorks");
void FHaldenDesk::Load()
{
	const FString& F = GGameUserSettingsIni; GConfig->GetBool(SECTION, TEXT("Bomb"), bBomb, F); GConfig->GetInt(SECTION, TEXT("Size"), Size, F); GConfig->GetInt(SECTION, TEXT("Target"), Target, F); GConfig->GetInt(SECTION, TEXT("Level"), Level, F); GConfig->GetInt(SECTION, TEXT("Gun"), Arm, F); GConfig->GetBool(SECTION, TEXT("ScoreAlways"), bAlways, F); GConfig->GetBool(SECTION, TEXT("Blood"), bBlood, F); GConfig->GetBool(SECTION, TEXT("SoftFlash"), bSoft, F); GConfig->GetBool(SECTION, TEXT("Subtitles"), bSubs, F); GConfig->GetFloat(SECTION, TEXT("Look"), Look, F); GConfig->GetFloat(SECTION, TEXT("Volume"), Loud, F); GConfig->GetBool(SECTION, TEXT("BakedLight"), bBaked, F); GConfig->GetBool(SECTION, TEXT("Video30"), bVideo, F);
	Size = FMath::Clamp(Size, 1, 5); Target = FMath::Clamp(Target, 2, 6); Level = FMath::Clamp(Level, 0, 2); Arm = FMath::Clamp(Arm, 0, 2); Look = FMath::Clamp(Look, 0.4f, 2.2f); Loud = FMath::Clamp(Loud, 0.f, 1.f);
}
void FHaldenDesk::Save() const
{
	const FString& F = GGameUserSettingsIni; GConfig->SetBool(SECTION, TEXT("Bomb"), bBomb, F); GConfig->SetInt(SECTION, TEXT("Size"), Size, F); GConfig->SetInt(SECTION, TEXT("Target"), Target, F); GConfig->SetInt(SECTION, TEXT("Level"), Level, F); GConfig->SetInt(SECTION, TEXT("Gun"), Arm, F); GConfig->SetBool(SECTION, TEXT("ScoreAlways"), bAlways, F); GConfig->SetBool(SECTION, TEXT("Blood"), bBlood, F); GConfig->SetBool(SECTION, TEXT("SoftFlash"), bSoft, F); GConfig->SetBool(SECTION, TEXT("Subtitles"), bSubs, F); GConfig->SetFloat(SECTION, TEXT("Look"), Look, F); GConfig->SetFloat(SECTION, TEXT("Volume"), Loud, F); GConfig->SetBool(SECTION, TEXT("BakedLight"), bBaked, F); GConfig->SetBool(SECTION, TEXT("Video30"), bVideo, F); GConfig->Flush(false, F);
}
static const int32 TARGETS[4] = { 2, 3, 4, 6 };
static const int32 GUNS[] = { hw::PISTOL, hw::SHOTGUN, hw::RIFLE }; // in the order of the menu and of the keys 1 2 3
void FHaldenDesk::Press(int32 B)
{
	const int32 Group = B / 10 * 10, I = B % 10; if (B == Elim || B == Bomb) bBomb = B == Bomb; else if (Group == Teams) Size = I + 1; else if (Group == Rounds) Target = TARGETS[FMath::Clamp(I, 0, 3)]; else if (Group == Bots) Level = I; else if (Group == Score) bAlways = I == 1; else if (Group == Blood) bBlood = I == 0; else if (Group == Flash) bSoft = I == 1; else if (Group == Words) bSubs = I == 0; else if (Group == Speed) Look = FMath::Clamp(Look + (I ? 0.1f : -0.1f), 0.4f, 2.2f); else if (Group == Volume) Loud = FMath::Clamp(Loud + (I ? 0.1f : -0.1f), 0.f, 1.f); else if (Group == Lamps) bBaked = I == 1; else if (Group == Video) bVideo = I == 1; else if (Group == Guns) Arm = GUNS[FMath::Clamp(I, 0, 2)]; else return; Save();
}

// ------------------------------------------------------------------ the pages
void FHaldenDesk::Paint(FHaldenPen& P, const hw::Rules& G) const
{
	P.Mouse = Mouse; Stamp(P, G);
	if (Page == Play && G.match) { Bar(P, G); if (G.hud.black > 0) P.Box(0, 0, P.W, P.H, FLinearColor::Black); } if (Page != Play) Menu(P, G);
}

/** Burned in by the camera itself: the time, its name, its number. */
void FHaldenDesk::Stamp(FHaldenPen& P, const hw::Rules& G) const
{
	FString N = Unit; if (Page == Play && G.match && G.match->watch && G.match->watch->who) { const FString W = Say(G.match->watch->who->name); if (W.Len() > 1) N = FString::Printf(TEXT("%X"), int32(W[0]) * 7919 + int32(W[1]) * 104729).Right(5); }
	const FDateTime T = FDateTime::Now(); const FLinearColor C = Tone(0xffffff, 0.9f); const float X = P.W - 22 - 46, Y = 16; P.Text(X, Y, FString::Printf(TEXT("%04d-%02d-%02d %02d:%02d:%02d"), T.GetYear(), T.GetMonth(), T.GetDay(), T.GetHour(), T.GetMinute(), T.GetSecond()), EHaldenInk::Mono, 17, C, 1, true); P.Text(X, Y + 22, TEXT("VANTA BODY 4 X60") + N, EHaldenInk::Mono, 17, C, 1, true);
	TArray<FVector2f> V; for (const FVector2f& D : { FVector2f(4, 6), FVector2f(17, 35), FVector2f(30, 6) }) V.Add(FVector2f((P.W - 22 - 34 + D.X) * P.K, (Y + D.Y) * P.K)); FSlateDrawElement::MakeLines(*P.Out, ++P.Layer, P.On->ToPaintGeometry(), V, ESlateDrawEffect::None, Tone(0xffffff, 0.92f), true, 7.f * P.K);
}

void FHaldenDesk::Bar(FHaldenPen& P, const hw::Rules& G) const
{
	const hw::Hud& U = G.hud; const hw::Match& M = *G.match; const float Mid = P.W / 2; const double Now = G.time;
	if (U.on && !U.board)
	{
		const int32 Clock = M.clock(); const bool bSet = M.dev.state == hw::Device::SET, bHot = M.phase == hw::Match::LIVE && (Clock <= 10 || bSet); const FString Note = bSet ? FString(TEXT("bomb planted")) : M.phase == hw::Match::PREP ? FString(TEXT("get ready")) : FString::Printf(TEXT("first to %d"), M.o.target);
		P.Text(Mid, 16, Clock < 0 ? FString() : FString::Printf(TEXT("%d:%02d"), Clock / 60, Clock % 60), EHaldenInk::Narrow, 30, Tone(bHot ? 0xff8a72 : INK), 0.5f, true); P.Text(Mid, 50, FString::Printf(TEXT("Round %d, %s"), M.round, *Note), EHaldenInk::Text, 14, Tone(0xe2e4e0), 0.5f, true);
		for (int32 s = 0; s < 2; s++)
		{
			const float D = s ? 1.f : -1.f; const FLinearColor C = Tone(s ? RED : BLUE); P.Text(Mid + D * 82, 16, FString::FromInt(M.score[s]), EHaldenInk::Bold, 30, Tone(INK), 0.5f, true);
			for (int32 i = 0; i < M.o.size; i++) { FLinearColor Q = C; if (i >= int32(M.up[s].size())) Q.A = 0.24f; const float X = Mid + D * (106 + i * 11); P.Box(s ? X : X - 7, 23, 7, 15, Q); }
		}
		float Y = 20; for (const hw::Hud::Line& L : U.feed)
		{
			const FString By = Say(L.by), What = Say(L.what), Who = Say(L.who); float Long = P.Wide(Who, EHaldenInk::Narrow, 16) + P.Wide(What, EHaldenInk::Text, 15) + 23; if (!By.IsEmpty()) Long += P.Wide(By, EHaldenInk::Narrow, 16) + 7; P.Box(22, Y, Long, 25, Tone(0, 0.5f)); float X = 30;
			if (!By.IsEmpty()) X += P.Text(X, Y + 4, By, EHaldenInk::Narrow, 16, Tone(L.byTeam == 1 ? RED : BLUE)) + 7; X += P.Text(X, Y + 4, What, EHaldenInk::Text, 15, Tone(0xd6d8d4)) + 7; P.Text(X, Y + 4, Who, EHaldenInk::Narrow, 16, Tone(L.whoTeam == 1 ? RED : BLUE)); Y += 29;
		}
		if (!U.tag.empty()) { const hw::V3 A = G.cam.m.inv() * U.tagAt; if (A.z < -0.2) P.Text(Mid + float(A.x / -A.z) / (Up * Aspect) * Mid, P.H / 2 - float(A.y / -A.z) / Up * P.H / 2 - 16, Say(U.tag), EHaldenInk::Narrow, 15, Tone(BLUE), 0.5f, true); }
	}
	if (!U.watching.empty()) { const FString N = Say(U.watching), R = TEXT(" is still up") + (U.hint.empty() ? FString() : TEXT(". ") + Say(U.hint)); const float A = P.Wide(N, EHaldenInk::Text, 16), B = P.Wide(R, EHaldenInk::Text, 16); P.Box(Mid - (A + B) / 2 - 10, 80, A + B + 20, 26, Tone(0, 0.55f)); P.Text(Mid - (A + B) / 2, 84, N, EHaldenInk::Text, 16, Tone(BLUE)); P.Text(Mid - (A + B) / 2 + A, 84, R, EHaldenInk::Text, 16, Tone(INK)); }
	else if (!U.hint.empty()) { const FString R = Say(U.hint); const float B = P.Wide(R, EHaldenInk::Text, 16); P.Box(Mid - B / 2 - 10, P.H * 0.62f, B + 20, 27, Tone(0, 0.55f)); P.Text(Mid, P.H * 0.62f + 4, R, EHaldenInk::Text, 16, Tone(INK), 0.5f); }
	if (!U.work.empty()) { const FString R = Say(U.work); const float B = FMath::Max(P.Wide(R, EHaldenInk::Text, 16), 210.f); P.Box(Mid - B / 2 - 12, P.H * 0.72f - 6, B + 24, U.workK > 0 ? 45 : 31, Tone(0, 0.55f)); P.Text(Mid, P.H * 0.72f, R, EHaldenInk::Text, 16, Tone(INK), 0.5f); if (U.workK > 0) { P.Box(Mid - 105, P.H * 0.72f + 28, 210, 5, Tone(0xffffff, 0.22f)); P.Box(Mid - 105, P.H * 0.72f + 28, 210 * FMath::Min(1.f, float(U.workK)), 5, Tone(0xffffff)); } }
	if (U.card.until > Now) { const float Y = P.H * 0.89f - 130; const FLinearColor C = U.card.tone == "blue" ? Tone(BLUE) : U.card.tone == "red" ? Tone(RED) : Tone(INK); P.Text(22, Y, Say(U.card.kicker), EHaldenInk::Text, 19, Tone(INK), 0, true); P.Text(22, Y + 22, Say(U.card.title), EHaldenInk::Bold, 72, C, 0, true); P.Text(22, Y + 104, Say(U.card.text), EHaldenInk::Text, 19, Tone(INK), 0, true); }
	{ int32 N = 0; for (const hw::Hud::Caption& C : U.captions) N += bSubs || C.who.empty(); float Y = P.H * 0.93f - 33 * float(N); for (const hw::Hud::Caption& C : U.captions) { if (!bSubs && !C.who.empty()) continue; const FString R = C.who.empty() ? Say(C.text) : Say(C.who) + TEXT(": ") + Say(C.text); const float B = P.Wide(R, EHaldenInk::Text, 19); P.Box(Mid - B / 2 - 10, Y - 2, B + 20, 29, Tone(0, 0.62f)); P.Text(Mid, Y + 1, R, EHaldenInk::Text, 19, Tone(0xffffff), 0.5f); Y += 33; } }
	if (U.board) { P.Box(0, 0, P.W, P.H, Tone(0x050606, 0.72f)); const float Wide = 940, X = Mid - Wide / 2; float Y = P.H * 0.28f; P.Text(X, Y, TEXT("Scores"), EHaldenInk::Bold, 44, Tone(INK)); P.Text(X, Y + 54, FString::Printf(TEXT("%d to %d, first to %d"), M.score[0], M.score[1], M.o.target), EHaldenInk::Text, 17, Tone(INK)); Table(P, M, X, Y + 92); }
}

float FHaldenDesk::Table(FHaldenPen& P, const hw::Match& M, float X, float Y) const
{
	const TCHAR* Heads[4] = { TEXT("Kills"), TEXT("Headshots"), TEXT("Deaths"), TEXT("Bomb") }; const int32 N = M.o.bomb ? 4 : 3; float Low = Y;
	for (int32 s = 0; s < 2; s++)
	{
		std::vector<hw::Stat> L; for (const hw::Stat& S : M.stats) if (S.team == s) L.push_back(S); std::stable_sort(L.begin(), L.end(), [](const hw::Stat& A, const hw::Stat& B) { return A.k != B.k ? A.k > B.k : A.d < B.d; });
		const float X0 = X + float(s) * 490; float Y0 = Y; P.Text(X0, Y0, s ? TEXT("Red tape") : TEXT("Blue tape"), EHaldenInk::Text, 15, Tone(s ? RED : BLUE)); for (int32 i = 0; i < N; i++) P.Text(X0 + 190 + float(i) * 86, Y0, Heads[i], EHaldenInk::Text, 15, Tone(DIM), 1); P.Box(X0, Y0 + 25, 450, 1, Tone(0xffffff, 0.16f)); Y0 += 32;
		for (const hw::Stat& S : L) { const FLinearColor C = S.name == "You" ? Tone(0xffffff) : Tone(INK, 0.86f); const EHaldenInk F = S.name == "You" ? EHaldenInk::Bold : EHaldenInk::Text; P.Text(X0, Y0, Say(S.name), F, 17, C); const int32 V[4] = { S.k, S.hs, S.d, S.o }; for (int32 i = 0; i < N; i++) P.Text(X0 + 190 + float(i) * 86, Y0, FString::FromInt(V[i]), F, 17, C, 1); P.Box(X0, Y0 + 27, 450, 1, Tone(0xffffff, 0.16f)); Y0 += 34; } Low = FMath::Max(Low, Y0);
	}
	return Low;
}

void FHaldenDesk::Menu(FHaldenPen& P, const hw::Rules& G) const
{
	const float X = 40; P.Fade(0, 0, P.W * 0.52f, P.H, Tone(0x050606, 0.86f), Tone(0x050606, 0.45f)); P.Fade(P.W * 0.52f, 0, P.W * 0.3f, P.H, Tone(0x050606, 0.45f), Tone(0x050606, 0.f)); if (Page == Report) P.Box(0, 0, P.W, P.H, Tone(0x050606, 0.42f));
	auto Pick = [&](int32 Id, float X0, float Y, const FString& What, bool bOn, float Wide = 0) { const float B = Wide > 0 ? Wide : P.Wide(What, EHaldenInk::Text, 16) + 26; const bool bOver = P.Zone(Id, X0, Y, B, 38); P.Box(X0, Y, B, 38, bOn ? Tone(INK) : Tone(bOver ? 0x3a3d3d : 0x141616, bOver ? 0.9f : 0.78f)); P.Text(X0 + B / 2, Y + 10, What, EHaldenInk::Text, 16, Tone(bOn ? 0x0b0c0c : INK), 0.5f); return B + 4; };
	auto Choice = [&](int32 Group, float X0, float Y, const TCHAR* Label, std::initializer_list<const TCHAR*> L, int32 On) { P.Text(X0, Y, Label, EHaldenInk::Text, 14, Tone(DIM)); float A = X0; int32 i = 0; for (const TCHAR* T : L) { A += Pick(Group + i, A, Y + 22, T, i == On); i++; } return FMath::Max(A, X0 + P.Wide(Label, EHaldenInk::Text, 14)) + 26; };
	auto Step = [&](int32 Group, float X0, float Y, const TCHAR* Label, const FString& Now) { P.Text(X0, Y, Label, EHaldenInk::Text, 14, Tone(DIM)); float A = X0; A += Pick(Group, A, Y + 22, TEXT("-"), false, 38); P.Box(A, Y + 22, 62, 38, Tone(0x141616, 0.78f)); P.Text(A + 31, Y + 32, Now, EHaldenInk::Text, 16, Tone(INK), 0.5f); A += 66; A += Pick(Group + 1, A, Y + 22, TEXT("+"), false, 38); return A + 26; };
	auto Start = [&](float Y, const TCHAR* What) { const float B = P.Wide(What, EHaldenInk::Narrow, 21) + 78; const bool bOver = P.Zone(Go, X, Y, B, 56); P.Box(X, Y, B, 56, bOver ? Tone(0xffffff) : Tone(INK)); P.Dot(X + 29, Y + 28, 7, Tone(REC)); P.Text(X + 50, Y + 16, What, EHaldenInk::Narrow, 21, Tone(0x0b0c0c)); return X + B + 12; };
	auto Plain = [&](int32 Id, float X0, float Y, const TCHAR* What) { const float B = P.Wide(What, EHaldenInk::Narrow, 19) + 44; const bool bOver = P.Zone(Id, X0, Y, B, 56); P.Box(X0, Y, B, 56, Tone(bOver ? 0x3a3d3d : 0x141616, 0.8f)); P.Text(X0 + 22, Y + 17, What, EHaldenInk::Narrow, 19, Tone(INK)); return X0 + B + 12; };
	auto Taste = [&](float Y) { float A = X; A = Choice(Score, A, Y, TEXT("Score and names"), { TEXT("When I ask"), TEXT("Always") }, bAlways); A = Choice(Blood, A, Y, TEXT("Blood"), { TEXT("On"), TEXT("Off") }, !bBlood); A = Choice(Flash, A, Y, TEXT("Muzzle flash"), { TEXT("Full"), TEXT("Softer") }, bSoft); Choice(Video, A, Y, TEXT("Recording"), { TEXT("Smooth"), TEXT("30 frames, like real footage") }, bVideo); Y += 76; A = Choice(Words, X, Y, TEXT("Subtitles for your side"), { TEXT("On"), TEXT("Off") }, !bSubs); A = Step(Speed, A, Y, TEXT("Look speed"), FString::Printf(TEXT("%.1f"), Look)); A = Step(Volume, A, Y, TEXT("Volume"), FString::FromInt(FMath::RoundToInt32(Loud * 100))); Choice(Lamps, A, Y, TEXT("Light"), { TEXT("Live"), TEXT("Baked, faster") }, bBaked); };

	if (Page == Report && G.match)
	{
		const hw::Match& M = *G.match; const int32 B = M.score[0], R = M.score[1]; hw::Stat Me; for (const hw::Stat& S : M.stats) if (S.name == "You") Me = S; float Y = P.H * 0.17f; P.Text(X, Y, B == R ? TEXT("Match drawn") : B > R ? TEXT("Match won") : TEXT("Match lost"), EHaldenInk::Bold, 80, Tone(INK)); P.Text(X, Y + 98, FString::Printf(TEXT("%d to %d. You put %d down, %d of them with a shot to the head."), B, R, Me.k, Me.hs), EHaldenInk::Text, 19, Tone(INK));
		Y = Table(P, M, X, Y + 146); Plain(Leave, Start(Y + 26, TEXT("Play again")), Y + 26, TEXT("Leave")); return;
	}
	float Y = P.H - 116; P.Text(X, Y + 74, TEXT("WASD move    Shift run    Mouse aim    Left / right button fire / raise sights    1 2 3 or wheel change gun    R reload    G check magazine    Q E lean    C crouch    F torch    T call out, hold to plant or defuse    Tab score    Esc menu"), EHaldenInk::Text, 14, Tone(DIM));
	if (Page == Pause) { Plain(Leave, Start(Y, TEXT("Resume")), Y, TEXT("Leave")); Taste(Y - 166); P.Text(X, Y - 290, TEXT("Halden Works"), EHaldenInk::Bold, 84, Tone(INK)); return; }
	if (bLoading) { P.Text(X, Y + 16, TEXT("Reading footage"), EHaldenInk::Text, 18, Tone(DIM)); return; }
	Plain(Quit, Start(Y, TEXT("Start recording")), Y, TEXT("Quit")); Taste(Y - 166); Y -= 254;
	float A = Choice(Teams, X, Y, TEXT("Teams"), { TEXT("1 v 1"), TEXT("2 v 2"), TEXT("3 v 3"), TEXT("4 v 4"), TEXT("5 v 5") }, Size - 1); int32 T = 0; while (T < 3 && TARGETS[T] < Target) T++; A = Choice(Rounds, A, Y, TEXT("Rounds to win"), { TEXT("2"), TEXT("3"), TEXT("4"), TEXT("6") }, T); Choice(Bots, A, Y, TEXT("Bots"), { TEXT("Slow to react"), TEXT("Trained"), TEXT("Sharp") }, Level); Y -= 96;
	const TCHAR* Kinds[2][2] = { { TEXT("Elimination"), TEXT("Last side standing takes the round.") }, { TEXT("Bomb"), TEXT("Plant it or stop it. Two sites.") } };
	for (int32 i = 0; i < 2; i++) { const float X0 = X + float(i) * 286; const bool bOn = bBomb == (i == 1), bOver = P.Zone(Elim + i, X0, Y, 276, 74); P.Box(X0, Y, 276, 74, bOn ? Tone(INK) : Tone(bOver ? 0x3a3d3d : 0x141616, 0.8f)); P.Text(X0 + 16, Y + 12, Kinds[i][0], EHaldenInk::Narrow, 22, Tone(bOn ? 0x0b0c0c : INK)); P.Text(X0 + 16, Y + 42, Kinds[i][1], EHaldenInk::Text, 15, Tone(bOn ? 0x2a2d2c : DIM)); }
	if (bGuns) Choice(Guns, X + 598, Y + 14, TEXT("You start with"), { TEXT("Pistol"), TEXT("Shotgun"), TEXT("Bolt-action rifle") }, Arm == GUNS[1] ? 1 : Arm == GUNS[2] ? 2 : 0);
	P.Text(X, Y - 142, TEXT("Halden Works"), EHaldenInk::Bold, 84, Tone(INK)); P.Text(X, Y - 42, TEXT("Two teams, one closed factory. Your camera is recording."), EHaldenInk::Text, 19, Tone(INK));
}
