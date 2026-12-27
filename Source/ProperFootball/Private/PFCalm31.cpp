// COUPE 98 v0.31 - calm31 (-pfnocalm31). The owner: the match is not yet as fun as it should be. Counted on v0.30.0: the ball was loose or on its
// way 63% of open play, it changed sides every 5.8 s, three passes in ten were cut out. So: a defender has to see a pass leave the boot and be in
// its way to cut it out, a man who has just taken it gets a moment to settle, a ball nicked off a toe is taken rather than knocked loose, and the
// computer's men value keeping it. Nothing here kicks, heads or takes a ball for the player. Each number: -pfc31<name>=
#include "PFMatch.h"
#include "PFCore.h"
#include "PFView28.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"

bool FPFMatch::Calm31() { static const bool b = PF::Ship(TEXT("calm31")); return b; }

float FPFMatch::CalmK(ECalm K)
{
	struct FKs
	{
		float V[CK_N] = { 0.70f, 0.40f, 0.030f, 1.80f, 0.70f, 0.35f, 0.60f, 0.022f, 1.28f, 1.7f, 1.6f, 0.35f, 1.0f };   // share of his reactions; metres off the line; worth of keeping it; weight of losing it; s to settle; the odds in that time; share of nicks taken cleanly; worth of holding it while nobody is on him; pace of a pass; for how many seconds he looks; how readily the computer shoots; what a long ball in the air is really worth of what he thinks (counted: he gave them 65 in 100, 31 arrived, and each lay loose for 4 s: two thirds of all the loose time); how readily it shoots against a player, on top (it gets there more often now)
		FKs() { static const TCHAR* N[CK_N] = { TEXT("pfc31react="), TEXT("pfc31reach="), TEXT("pfc31keep="), TEXT("pfc31risk="), TEXT("pfc31fresh="), TEXT("pfc31freshk="), TEXT("pfc31take="), TEXT("pfc31hold="), TEXT("pfc31zip="), TEXT("pfc31look="), TEXT("pfc31shot="), TEXT("pfc31air="), TEXT("pfc31vspad=") }; for (int32 i = 0; i < CK_N; ++i) FParse::Value(FCommandLine::Get(), N[i], V[i]); }
	};
	static const FKs Ks; return Ks.V[K];
}

// v0.31 props31 (-pfnoprops31): FROM THE CORNER and STRAIGHT DOWN looked on to bare concrete. Kiosks, dugouts and lamps out of the owner's 3D kit,
// one picture a camera (Tools/coupe/props31.py), laid on the ground so it moves and grows with it
void FPFMatch::DrawProps31(UCanvas* C)
{
	static const bool bOn = PF::Ship(TEXT("props31")); const int32 Cam = V28.N - PFView28::Mouse; if (!bOn || (Cam != 3 && Cam != 4) || Scr28.Persp > 0.f) return;
	if (PropsN31 != Cam)
	{
		PropsN31 = Cam; Props31 = nullptr; FString T; TArray<FString> W; const FString Nm = FString::Printf(TEXT("GameData/UI/ph29/props31_%d"), Cam);
		if (PF::LoadText(Nm + TEXT(".txt"), T) && T.ParseIntoArrayWS(W) >= 2) { PropsO31 = FVector2D(FCString::Atof(*W[0]), FCString::Atof(*W[1])); Props31 = PF::LoadTexture(Nm + TEXT(".png")); }
	}
	if (!Props31 || !Props31->GetResource()) return;
	const float K = Scr28.Zoom / 1.5f; const FVector2D At = ScreenOf28(FVector2D::ZeroVector) - PropsO31 * K; const bool bN = Setup.Stage.StartsWith(TEXT("Floodlit")), bS = Setup.Stage == TEXT("Sunset");
	FCanvasTileItem I(At, Props31->GetResource(), FVector2D(Props31->GetSizeX(), Props31->GetSizeY()) * K, bN ? FLinearColor(0.20f, 0.23f, 0.34f) : bS ? FLinearColor(0.80f, 0.55f, 0.40f) : Setup.Weather ? FLinearColor(0.62f, 0.66f, 0.72f) : FLinearColor(0.86f, 0.86f, 0.86f));
	I.BlendMode = SE_BLEND_Translucent; C->DrawItem(I);
}
