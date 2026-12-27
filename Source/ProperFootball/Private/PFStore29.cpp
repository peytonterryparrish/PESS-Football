// Proper Football v0.29 - the card store as a photograph (switch shop29, off with -pfnoshop29): the room, the counter, the
// shopkeeper, customers who stand, read and stroll, lamps, the television and the light from the street, all out of the owner's
// own pack by Tools/coupe/shop29.py (GameData/UI/store29/Images; "/Images/" is what draws a picture smooth). Without the files the
// present shop stays. Design units here: 1920 x 1080 a screen, two a shop pixel.
#include "PFFlow.h"
#include "PFNation.h"
#include "PFGame.h"
#include "PFWorld.h"
#include "PFCore.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/Paths.h"

namespace PFStore29
{
	const TCHAR* const Dir29 = TEXT("GameData/UI/store29/Images/");
	FString Pic29(const TCHAR* N) { return FString(Dir29) + N + TEXT(".png"); }
	constexpr float Tpd29 = 4.f / 3.f;   // picture pixels a design unit
	struct FStand { const TCHAR* Tex; float X, Y; float Breath; };
	// those who stay: feet at Y, the middle at X
	const FStand Stand29[] = { { TEXT("p_reader"), 2545, 892, .5f }, { TEXT("p_floor"), 1640, 896, .4f }, { TEXT("p_kids"), 4030, 906, .4f }, { TEXT("p_boy"), 2352, 884, .8f }, { TEXT("p_lady"), 4640, 890, 1.f } };
	// those who stroll: from A to B and back, a rest at each end
	struct FStroll { const TCHAR* Name; float A, B, Y, Speed, Cycle, Rest, Off; };
	const FStroll Stroll29[] = { { TEXT("collector"), 250, 960, 900, 150, 300, 9.f, 3.f }, { TEXT("elderly_woman"), 3740, 4480, 916, 96, 230, 11.f, 14.f }, { TEXT("girl_backpack"), 420, 4560, 908, 172, 270, 16.f, 31.f } };
	struct FFront { const TCHAR* Tex; float X, Y, A; };   // X in the near layer (1.25 of the camera)
	FFront Front29[] = { { TEXT("plant"), 120, 1116, 1 }, { TEXT("bin"), 2700, 1128, 1 }, { TEXT("spin"), 2990, 1150, 1 }, { TEXT("plant"), 4420, 1150, 1 }, { TEXT("bin"), 6560, 1128, 1 } };
}
using namespace PFStore29;

bool UPFNation::Shop29()
{
	static const bool bOn = PF::Ship(TEXT("shop29")) && FPaths::FileExists(PF::DataPath(Pic29(TEXT("room29")))) && FPaths::FileExists(PF::DataPath(Pic29(TEXT("far29")))) && FPaths::FileExists(PF::DataPath(Pic29(TEXT("counter29")))) && FPaths::FileExists(PF::DataPath(Pic29(TEXT("keeper"))));
	return bOn;
}
FString UPFNation::Shop29Tex(const FString& Old)   // the store's own picture, or the new one of the same name
{
	if (!Shop29()) return Old;
	FString N = Old; if (!N.ReplaceInline(TEXT("GameData/UI/store/"), Dir29)) return Old;
	static TMap<FString, bool> Seen; const bool* B = Seen.Find(N); if (!B) B = &Seen.Add(N, FPaths::FileExists(PF::DataPath(N)));
	return *B ? N : Old;
}
// a picture standing at (X, Y) on the screen, its feet at Y; Grow breathes
static void Put29(UPFFlow* Fl, UCanvas* C, const FString& Path, float X, float Y, FLinearColor Tint = FLinearColor::White, float Grow = 1.f, int32 Fr = 0, int32 N = 1, bool bFlip = false, float Shadow = 0.f)
{
	UTexture2D* T = Fl->GetTex(Path); if (!T) return;
	const float Fw = float(T->GetSizeX() / N), W = Fw / Tpd29, H = T->GetSizeY() / Tpd29 * Grow; if (X + W < 0.f || X - W > 1920.f) return;
	if (Shadow > 0.f) if (UTexture2D* G = Fl->GetTex(Pic29(TEXT("glow")))) { const FVector2D S0 = Fl->DP(X - W * .62f, Y - 26.f), S1 = Fl->DP(X + W * .74f, Y + 16.f); Fl->TexUV(C, G, S0.X, S0.Y, S1.X - S0.X, S1.Y - S0.Y, 0, 0, 256, 256, FLinearColor(0, 0, 0, Shadow)); }
	const FVector2D A = Fl->DP(X - W * .5f, Y - H), B = Fl->DP(X + W * .5f, Y); const float U = Fr * Fw;
	Fl->TexUV(C, T, A.X, A.Y, B.X - A.X, B.Y - A.Y, bFlip ? U + Fw : U, 0, bFlip ? U : U + Fw, T->GetSizeY(), Tint);
}
static void Glow29(UPFFlow* Fl, UCanvas* C, float X, float Y, float W, float H, FLinearColor Col, const TCHAR* Tex = TEXT("glow_add"))
{
	if (X + W < 0.f || X - W > 1920.f) return;
	UTexture2D* T = Fl->GetTex(Pic29(Tex)); if (!T) return;
	const FVector2D A = Fl->DP(X - W, Y - H), B = Fl->DP(X + W, Y + H); FCanvasTileItem It(A, T->GetResource(), B - A, FVector2D(0, 0), FVector2D(1, 1), FLinearColor(Col.R * Col.A, Col.G * Col.A, Col.B * Col.A, 1.f)); It.BlendMode = SE_BLEND_Additive; C->DrawItem(It);
}
void UPFNation::Shop29Stand(UCanvas* C, float L, float T, float W, float H)
{
	UPFFlow* Fl = F(); UTexture2D* X = Fl->GetTex(Pic29(TEXT("stand"))); if (!X) return;
	const FVector2D A = Fl->DP(L, T), B = Fl->DP(L + W, T + H); Fl->TexUV(C, X, A.X, A.Y, B.X - A.X, B.Y - A.Y, 0, 0, X->GetSizeX(), X->GetSizeY(), FLinearColor::White);
}
void UPFNation::Shop29Shadow(UCanvas* C, float X, float Y, float W, float A)
{
	UPFFlow* Fl = F(); UTexture2D* G = Fl->GetTex(Pic29(TEXT("glow"))); if (!G) return;
	const FVector2D P = Fl->DP(X - W * .5f, Y - 17.f), Q = Fl->DP(X + W * .5f, Y + 17.f); Fl->TexUV(C, G, P.X, P.Y, Q.X - P.X, Q.Y - P.Y, 0, 0, 256, 256, FLinearColor(0, 0, 0, A));
}
// the light round the pack you stand at, a glint that runs over one now and then: soft here, not in hard pixels
bool UPFNation::Shop29Fx(UCanvas* C, const FString& Name, float X, float Y, float T, float A)
{
	UPFFlow* Fl = F(); const bool bNat = Name.EndsWith(TEXT("nation"));
	if (Name.StartsWith(TEXT("glow_"))) { const float K = (.62f + .16f * FMath::Sin(T * 3.6f)) * A; Glow29(Fl, C, X, Y, bNat ? 110.f : 165.f, bNat ? 130.f : 195.f, FLinearColor(1.f, .74f, .26f, K)); return true; }
	if (Name.StartsWith(TEXT("glint_")))
	{
		if (T < 0.f || T > .9f) return true;
		const float Q = T / .9f, E = FMath::Sin(PI * Q) * A, W = bNat ? 36.f : 58.f, H = bNat ? 50.f : 82.f, Gx = X - W + 2.f * W * Q, Gy = Y - H * .75f + H * .3f * Q;
		Glow29(Fl, C, Gx, Gy, 34.f, 34.f, FLinearColor(1.f, .96f, .86f, .8f * E)); Glow29(Fl, C, Gx, Gy, 64.f, 3.f, FLinearColor(1.f, .97f, .9f, .9f * E)); Glow29(Fl, C, Gx, Gy, 3.f, 48.f, FLinearColor(1.f, .97f, .9f, .9f * E)); return true;
	}
	return Name == TEXT("dust");   // Shop29Front draws its own
}
// the room's life behind the packs: lamps, television, neon, the people, the shopkeeper and his counter
void UPFNation::Shop29Room(UCanvas* C)
{
	UPFFlow* Fl = F(); if (!Fl) return;
	const float Cx = StoreCam * 2.f, T = StoreT; const FLinearColor Wt = FLinearColor::White;
	auto Noise = [T](float K) { return .5f + .5f * FMath::PerlinNoise1D(T * K + K * 31.7f); };
	// the lamps over the five packs, each with a breath of its own; one bulb is on its last legs
	for (int32 i = 0; i < 5; ++i) { float A = .15f + .03f * Noise(1.1f + i * .37f); if (i == 3 && FMath::Fmod(T, 11.f) < .5f) A *= Noise(17.f); Glow29(Fl, C, 1094.f + i * 268.f - Cx, 500.f, 130.f, 120.f, FLinearColor(1.f, .74f, .40f, A)); }
	Glow29(Fl, C, 4840.f - Cx - 14.f, 300.f, 210.f, 170.f, FLinearColor(.42f, .66f, 1.f, .10f + .13f * Noise(6.3f)));   // the television's light on the wall
	{ const float On = FMath::Fmod(T, 7.3f) < .12f ? .35f : 1.f; Put29(Fl, C, Pic29(TEXT("neon")), 414.f - Cx, 440.f, FLinearColor(On, On, On, 1.f)); Glow29(Fl, C, 414.f - Cx, 384.f, 250.f, 160.f, FLinearColor(1.f, .22f, .16f, .11f * On + .015f * Noise(9.f))); }
	// customers
	for (int32 i = 0; i < int32(UE_ARRAY_COUNT(Stand29)); ++i) { const FStand& P = Stand29[i]; Put29(Fl, C, Pic29(P.Tex), P.X - Cx, P.Y, Wt, 1.f + .0042f * P.Breath * FMath::Sin(T * (1.45f + i * .13f) + i * 2.1f), 0, 1, false, .55f); }
	for (const FStroll& P : Stroll29)
	{
		const float Go = (P.B - P.A) / P.Speed, Lap = 2.f * (Go + P.Rest), Q = FMath::Fmod(T + P.Off, Lap); const bool bBack = Q >= Lap * .5f; const float K = bBack ? Q - Lap * .5f : Q, D = FMath::Min(K, Go) * P.Speed, X = (bBack ? P.B - D : P.A + D) - Cx;
		// he who stands before the pack you look at steps out of your sight
		const FBox2D* Bx = StoreNear >= 0 && StoreNear < 5 ? &StorePack[StoreNear] : StoreNear == 7 ? &StorePromo : nullptr; float Al = StoreNear == 5 && X + Cx > 2700.f && X + Cx < 3740.f ? .25f : 1.f;
		if (Bx) Al = FMath::Clamp((FMath::Abs(X + Cx - Bx->GetCenter().X * 2.f) - 90.f) / 90.f, .25f, 1.f);
		if (K < Go) Put29(Fl, C, Pic29(*(FString(TEXT("w_")) + P.Name)), X, P.Y, FLinearColor(1, 1, 1, Al), 1.f, int32(D / P.Cycle * 8.f) % 8, 8, bBack, .5f * Al);
		else Put29(Fl, C, Pic29(*(FString(TEXT("s_")) + P.Name)), X, P.Y, FLinearColor(1, 1, 1, Al), 1.f + .004f * FMath::Sin(T * 1.5f), 0, 1, !bBack, .5f * Al);
	}
	// the shopkeeper: he breathes, nods while he talks, leans over when he hands a pack across
	{
		float Dy = 0.f, Dx = 0.f, Gr = 1.f + .006f * FMath::Sin(T * 1.6f);
		if (ClerkTake == TEXT("talk")) Dy = 2.4f * FMath::Abs(FMath::Sin(ClerkT * 5.2f)); else if (ClerkTake == TEXT("greet")) Dy = 9.f * FMath::Sin(PI * FMath::Clamp(ClerkT / .9f, 0.f, 1.f));
		else if (ClerkTake == TEXT("give")) { const float E = FMath::Sin(PI * FMath::Clamp(ClerkT / 1.4f, 0.f, 1.f)); Dx = -26.f * E; Dy = 7.f * E; } else if (ClerkTake == TEXT("till")) Dx = 60.f * FMath::SmoothStep(0.f, 1.f, FMath::Sin(PI * FMath::Clamp(ClerkT / 2.2f, 0.f, 1.f)));
		Dx += 3.f * FMath::PerlinNoise1D(T * .23f);
		Put29(Fl, C, Pic29(TEXT("keeper")), 5130.f + Dx - Cx, 744.f + Dy, Wt, Gr);
	}
	if (UTexture2D* K = Fl->GetTex(Pic29(TEXT("counter29")))) { const float X = 4700.f - Cx; if (X < 1920.f) { const FVector2D A = Fl->DP(X, 726.f), B = Fl->DP(X + 1060.f, 936.f); Fl->TexUV(C, K, A.X, A.Y, B.X - A.X, B.Y - A.Y, 0, 0, K->GetSizeX(), K->GetSizeY(), Wt); } }
	Put29(Fl, C, Pic29(TEXT("desk")), 4850.f - Cx, 742.f, Wt, 1.f, 0, 1, false, .5f); Put29(Fl, C, Pic29(TEXT("cup")), 4960.f - Cx, 744.f, Wt, 1.f, 0, 1, false, .4f); Put29(Fl, C, Pic29(TEXT("till")), 5360.f - Cx, 746.f, Wt, 1.f, 0, 1, false, .5f);
	Put29(Fl, C, Pic29(TEXT("cat")), 5590.f - Cx, 744.f, Wt, 1.f + .022f * FMath::Sin(T * 1.05f), 0, 1, false, .5f);
	Glow29(Fl, C, 4850.f - Cx, 690.f, 170.f, 110.f, FLinearColor(1.f, .78f, .42f, .16f + .02f * Noise(1.7f)));
}
// over your man: the street's light in the air with its dust, what stands at the front, the dark edges of the picture
void UPFNation::Shop29Front(UCanvas* C)
{
	UPFFlow* Fl = F(); if (!Fl) return;
	const float Cx = StoreCam * 2.f, T = StoreT;
	const float Sun = .085f + .025f * FMath::PerlinNoise1D(T * .19f);
	Glow29(Fl, C, 760.f - Cx, 640.f, 430.f, 400.f, FLinearColor(.86f, .94f, 1.f, Sun), TEXT("ray")); Glow29(Fl, C, 2650.f - Cx, 620.f, 250.f, 380.f, FLinearColor(.86f, .94f, 1.f, Sun * .8f), TEXT("ray"));
	for (int32 i = 0; i < 70; ++i)
	{
		const float H0 = FMath::Frac(i * .6180339f), H1 = FMath::Frac(i * .7548777f + .3f), H2 = FMath::Frac(i * .5698403f + .7f); const bool bBig = i % 4 != 0;
		const float X = (bBig ? 430.f + 760.f * H0 : 2430.f + 420.f * H0) + 34.f * FMath::Sin(T * (.13f + .2f * H2) + H1 * 6.28f), Y = 270.f + FMath::Fmod(H1 * 640.f + T * (5.f + 9.f * H2), 640.f), R = 2.f + 3.2f * H2;
		Glow29(Fl, C, X - Cx, Y, R, R, FLinearColor(1.f, .97f, .88f, FMath::Max(0.f, .35f + .4f * FMath::Sin(T * (.7f + H0) + i)) * FMath::Sin(PI * FMath::Clamp((Y - 270.f) / 640.f, 0.f, 1.f))));
	}
	const float Me = (StoreX - StoreCam) * 2.f, Dt = FMath::Min(.05f, GWorld ? GWorld->GetDeltaSeconds() : .016f);
	for (FFront& P : Front29)
	{
		UTexture2D* X = Fl->GetTex(Pic29(P.Tex)); if (!X) continue;
		const float Sx = P.X - Cx * 1.25f, W = X->GetSizeX() / Tpd29 * .5f; P.A = FMath::FInterpConstantTo(P.A, FMath::Abs(Sx - Me) < W + 90.f ? .14f : 1.f, Dt, 4.f);
		Put29(Fl, C, Pic29(P.Tex), Sx, P.Y, FLinearColor(.62f, .58f, .54f, P.A));
	}
	// the corners fall away
	if (UTexture2D* G = Fl->GetTex(Pic29(TEXT("glow")))) for (int32 i = 0; i < 2; ++i) { const FVector2D A = Fl->DP(i ? 1500.f : -420.f, -200.f), B = Fl->DP(i ? 2340.f : 420.f, 1280.f); Fl->TexUV(C, G, A.X, A.Y, B.X - A.X, B.Y - A.Y, 0, 0, 256, 256, FLinearColor(.02f, .01f, 0, .30f)); }
}

// v0.31 me31 (-pfnome31): you, as real as the people round you: a plain shirt in your kit's colour, jeans. Dir 0 to us, 1 right, 2 to the shelf, 3 left
bool UPFNation::Me31(UCanvas* C, float X, float Y, int32 Dir, bool bWalking, float Walk, float Up)
{
	static const bool bOn = PF::Ship(TEXT("me31")) && FPaths::FileExists(PF::DataPath(Pic29(TEXT("me31_walk")))); if (!bOn || !Shop29()) return false;
	UPFFlow* Fl = F(); FLinearColor Sh(0.05f, 0.12f, 0.45f); float Lu = 0.2f; for (const FPFClub& N : PFWorld::Nations()) if (N.Id == KitNation) { Sh = PFKitCol(N.Kits.Home.Shirt); Lu = N.Kits.Home.Shirt.GetLuminance(); }
	const bool bL = Dir == 3; auto Two = [&](const TCHAR* N, int32 Fr, int32 Num, float Gr, bool bFl) { Put29(Fl, C, Pic29(*(FString(TEXT("me31_")) + N)), X, Y, FLinearColor::White, Gr, Fr, Num, bFl); Put29(Fl, C, Pic29(*(FString(TEXT("me31k_")) + N)), X, Y, Sh, Gr, Fr, Num, bFl); };
	if (bWalking) { Two(TEXT("walk"), int32(FMath::Frac(Walk) * 7.f) % 7, 7, 1.f, bL); return true; }
	const float Br = 1.f + .0035f * FMath::Sin(StoreT * 1.7f);
	if (Dir == 2 && Up > 0.35f) Two(TEXT("2"), 0, 1, 1.f, false); else Two(Dir == 2 ? TEXT("1") : Dir == 0 ? TEXT("0") : TEXT("4"), 0, 1, Br, bL);
	if (Dir == 2) { const float Ty = Y - (Up > 0.35f ? 262.f : 254.f) * Br; Fl->CTxV(C, TEXT("10"), X - (Up > 0.35f ? 4.f : 2.f), Ty + 4.f, 50, 46, Lu > 0.35f ? PFHex(0x101830, 0.80f) : PFHex(0xE4E2DA, 0.80f), EPFAlign::Center, true); }
	return true;
}
