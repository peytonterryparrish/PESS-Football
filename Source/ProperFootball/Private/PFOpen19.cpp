// Proper Football v0.19.4 - the opening shot (candidate, off: -pfopening19). Owner: "a city ... just outside the parameters of
// the stadium, where it really feels like the game is alive".
//
// Before the first kick-off: two seconds over the town and the ground, two along the stand, then the match. Any button goes
// straight to the kick-off. The clock does not run and nobody moves; the first frames come up out of black.
#include "PFMatch.h"
#include "PFFlow.h"
#include "PFGame.h"
#include "PFCore.h"
#include "PFWorld.h"
#include "PFNation.h"
#include "PFStadium3D.h"
#include "Engine/Canvas.h"
#include "Misc/CommandLine.h"

namespace
{
	const float ShotA = 2.4f, ShotB = 1.9f;   // over the town; along the stand
	bool OpenOn()
	{
		static const bool b = PF::NewLook(TEXT("opening19")) && !FString(FCommandLine::Get()).Contains(TEXT("pfsimtest")) && !FParse::Param(FCommandLine::Get(), TEXT("pfcamsweep")) && !FParse::Param(FCommandLine::Get(), TEXT("pfgkreel")) && !FParse::Param(FCommandLine::Get(), TEXT("pfreel")) && !FString(FCommandLine::Get()).Contains(TEXT("pfstad"));
		return b;
	}
}

bool FPFMatch::OpeningNow() const { return OpenT >= 0.f && OpenT < ShotA + ShotB; }

void FPFMatch::OpeningStart() { OpenT = OpenOn() && bStadium3D && !bOldAtmos ? 0.f : -1.f; }

bool FPFMatch::OpeningStep(float Dt, const FPFPadInput& Pad)
{
	if (!OpeningNow()) return false;
	OpenT += FMath::Min(Dt, 0.05f);
	if (OpenT > 0.3f && (Pad.bPass || Pad.bLob || Pad.bThrough || Pad.bShootPressed || Pad.bShootReleased)) OpenT = ShotA + ShotB;
	PhaseT = 0.f;
	return true;
}

bool FPFMatch::OpeningCam(FVector2D& Cam, float& Zoom, float ScreenH) const
{
	if (!OpeningNow()) return false;
	const float K = ScreenH / 1080.f; const bool bA = OpenT < ShotA;
	const float T = bA ? OpenT / ShotA : (OpenT - ShotA) / ShotB, E = T * T * (3.f - 2.f * T);
	// whole steps of the stadium's own pixels (a half, then one and a half), so nothing shimmers on the way
	// (v0.19.5 play test: from that far out the town's last street and the bare plain behind it were in the picture: now from the
	// roofs over the far stand down to the centre circle, at whole pixels)
	Zoom = (bA ? 1.f : 1.5f) * K;
	const FVector2D G = bA ? FMath::Lerp(FVector2D(-10.f, 41.f), FVector2D(4.f, 6.f), E) : FMath::Lerp(FVector2D(26.f, 27.f), FVector2D(6.f, 20.f), T);
	Cam = Proj.ToAtlas(FVector(G.X, G.Y, 0.f));
	return true;
}

// the caption and the fade, over the picture, in place of the match display
void UPFFlow::DrawOpening(UCanvas* C, const FPFMatch& M)
{
	const float T = M.OpenT, In = FMath::Clamp(1.f - (T - 0.35f) / 0.35f, 0.f, 1.f), Cut = FMath::Clamp(1.f - FMath::Abs(T - ShotA) / 0.12f, 0.f, 1.f), Out = FMath::Clamp(1.f - (ShotA + ShotB - T) / 0.15f, 0.f, 1.f);
	const float A = FMath::Clamp((T - 0.6f) / 0.25f, 0.f, 1.f) * FMath::Clamp((ShotA + ShotB - 0.15f - T) / 0.2f, 0.f, 1.f);
	if (A > 0.f)
	{
		const int32 Vi = Venues().IndexOfByPredicate([&M](const FPFVenue& V) { return V.Id == M.Setup.Venue; });
		const FString Town = Vi >= 0 ? Venues()[Vi].Town : FString(TEXT("MATCH DAY"));
		const float Y = 856;
		CNine(C, TEXT("slot"), 560, Y, 800, 128, A);
		CPx(C, Town.ToUpper(), 960, Y + 18, 2.f, EPFAlign::Center, true, 740, A);
		const FString Hn = M.Setup.Home.Name.ToUpper(), An = M.Setup.Away.Name.ToUpper();
		const FVector2D F0 = DP(600, Y + 74), F1 = DP(1262, Y + 74);
		BadgeFit(C, M.Setup.Home.BadgePath, F0.X, F0.Y, 58 * MU, 36 * MU, FLinearColor(1, 1, 1, A)); BadgeFit(C, M.Setup.Away.BadgePath, F1.X, F1.Y, 58 * MU, 36 * MU, FLinearColor(1, 1, 1, A));
		CTxV(C, Hn, 926, Y + 74, 36, 28, PFHex(0xF4F1E6, A), EPFAlign::Right, true, 246, 2);
		CTxV(C, TEXT("V"), 960, Y + 74, 36, 24, PFHex(0xFFD23C, A), EPFAlign::Center, true);
		CTxV(C, An, 994, Y + 74, 36, 28, PFHex(0xF4F1E6, A), EPFAlign::Left, true, 246, 2);
	}
	const float D = FMath::Max3(In, Cut, Out);
	if (D > 0.f) { FCanvasTileItem B(FVector2D(0, 0), GWhiteTexture, FVector2D(C->ClipX, C->ClipY), FLinearColor(0.f, 0.f, 0.01f, D)); B.BlendMode = SE_BLEND_Translucent; C->DrawItem(B); }
}
