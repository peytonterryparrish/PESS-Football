// COUPE 98 v0.31 - pens31 (-pfnopens31): the shoot-out seen from behind the taker. Two fresh reviewers called the old one unfinished: flat green
// bands, a keeper with his arms out who slid to his side, nobody taking the kick. Now a goalmouth at night, a taker who runs up and strikes it,
// a keeper who crouches, springs and goes high or low, both in their nation's colours, and a ball that ends in the net, in his gloves or in the
// crowd. What decides a kick is as it was (PFCup.cpp, TickPens). Pictures: GameData/UI/pens31, cut by Tools/coupe/pens31.py.
#include "PFCup.h"
#include "PFFlow.h"
#include "PFWorld.h"
#include "PFCore.h"
#include "PFNation.h"
#include "PFSprites.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"

bool UPFCup::Pens31() { static const bool b = PF::Ship(TEXT("pens31")); return b; }

namespace
{
	constexpr float Run31 = 0.55f, Fly31 = 0.50f;   // his run-up, the ball's flight
	const FString Dir31 = TEXT("GameData/UI/pens31/");
	float Ease(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
}

float UPFCup::PenRun31() { return Pens31() ? Run31 : 0.f; }

void UPFCup::DrawPens31(UCanvas* C, bool bYours, bool bOver)
{
	UPFFlow* Fl = F(); const TArray<FPFClub>& N = PFWorld::Nations(); const float T = PenState == 1 ? PenT : PenState == 2 ? PenT + 10.f : 0.f;
	// the picture covers the whole window whatever its shape; every place in it goes through Q
	const float Sc = FMath::Max(C->ClipX / (1920.f * Fl->MU), C->ClipY / (1080.f * Fl->MU)), Shk = PenState == 2 && bScored && PenT < 0.25f ? (0.25f - PenT) * 24.f * FMath::Sin(PenT * 90.f) : 0.f;
	auto Q = [&](float X, float Y) { return FVector2D(960.f + (X - 960.f) * Sc, 540.f + (Y - 540.f) * Sc + Shk); };
	auto Pic = [&](const FString& Nme, float X, float Y, float W, float H, const FLinearColor& Tint, bool bFlip = false)
	{
		UTexture2D* Tx = Fl->GetTex(Dir31 + Nme + TEXT(".png")); if (!Tx || !Tx->GetResource()) return;
		const FVector2D A = Q(X, Y), B = Q(X + W, Y + H), Pa = Fl->DP(A.X, A.Y), Pb = Fl->DP(B.X, B.Y);
		FCanvasTileItem I(Pa, Tx->GetResource(), Pb - Pa, FVector2D(bFlip ? 1 : 0, 0), FVector2D(bFlip ? 0 : 1, 1), Tint); I.BlendMode = SE_BLEND_Translucent; C->DrawItem(I);
	};
	auto Soft = [&](float X, float Y, float W, float H, float Al) { for (int32 k = 0; k < 5; ++k) { const float U = 1.f - k * 0.17f, Hh = H / 5.f; for (int32 s = -1; s <= 1; s += 2) { const float Wk = W * FMath::Sqrt(FMath::Max(0.05f, 1.f - FMath::Square(k / 5.f))); const FVector2D A = Q(X - Wk * 0.5f, Y + s * k * Hh * 0.5f), B = Q(X + Wk * 0.5f, Y + s * k * Hh * 0.5f + Hh * 0.6f); Fl->DBox(C, A.X, A.Y, B.X - A.X, B.Y - A.Y, FLinearColor(0, 0, 0, Al * U)); } } };
	Pic(TEXT("scene"), 0, 0, 1920, 1080, FLinearColor::White);
	// flashes in the stand, more of them as the ball goes
	for (int32 k = 0; k < 14; ++k)
	{
		const float Pz = Fl->Time * (PenState ? 3.1f : 1.3f) + k * 7.31f; const int32 I = FMath::FloorToInt(Pz); const float A = 1.f - FMath::Frac(Pz) * 6.f; if (A <= 0.f) continue; const uint32 H = GetTypeHash(I * 131 + k * 977);
		const float X = float(H % 1920u), Y = (H >> 11) % 2u ? 120.f + (H >> 13) % 110u : 300.f + (H >> 13) % 170u; if (X > 540.f && X < 1380.f && Y > 290.f) continue;
		const float R = 3.f + 9.f * A; const FVector2D S = Q(X, Y); Fl->DBox(C, S.X - R, S.Y - 1.5f, 2 * R, 3, FLinearColor(1, 1, 1, A)); Fl->DBox(C, S.X - 1.5f, S.Y - R, 3, 2 * R, FLinearColor(1, 1, 1, A)); Fl->DBox(C, S.X - 4, S.Y - 4, 8, 8, FLinearColor(1, 1, 1, A));
	}
	// v0.32 pens32 (-pfnopens32): his own hair and skin, a joy and a despair at the end, the ball in the gloves that saved it
	static const bool b32 = PF::Ship(TEXT("pens32")); UPFNation* Na = UPFNation::Get(Fl);
	auto Look = [&](int32 Nat, int32 Number, FLinearColor& Skin, FLinearColor& Hair) -> bool
	{
		if (!b32 || !Na || Na->NumPeople() < (Nat + 1) * 22) return false; int32 I = Number - 1; for (int32 k = 0; k < 22; ++k) if (Na->People[Nat * 22 + k].P.Number == Number) I = k;
		FLinearColor R[10]; const FString& Id = PFWorld::Nations()[Nat].Id; if (!PFLooks::Ramps(FString::Printf(TEXT("%s_%d"), *Id, I + 1), Id, Na->People[Nat * 22 + I].P.Name, R)) return false;
		Skin = R[2] * 1.45f; Hair = R[7] * 1.6f; Skin.A = Hair.A = 1.f; return true;
	};
	const FPFClub& Kn = N[Turn == 0 ? PB : PA]; const FPFClub& Tn = N[Turn == 0 ? PA : PB]; const int32 Done = Kick[Turn].Num() - (PenState == 2 ? 1 : 0);
	auto Side = [&](int32 s) { return 560.f + 800.f * (0.16f + 0.34f * s); };
	const bool bMiss = PenState && !bScored && KeeperSide != ShotSide, bHigh = ((Done * 5 + Turn * 3 + ShotSide) & 1) != 0;
	const float F0 = FMath::Clamp((T - Run31) / Fly31, 0.f, 1.f), After = PenState == 2 ? PenT : 0.f;
	// ---- the keeper: on his toes, a crouch as the man comes, then off to his side (up, when he stays in the middle)
	{
		const FLinearColor Kc = PFKitCol(Kn.Kits.Keeper1.Shirt); int32 Ps = 0; float X = 960.f, Y = 652.f, Off = 0.f; bool bFl = false; const float K = 0.78f; const float Rd = T > 0.f ? FMath::Clamp((T - Run31 + 0.10f) / (b32 ? 0.54f : 0.42f), 0.f, 1.f) : 0.f;
		static const float Wd[6] = { 220, 238, 286, 328, 370, 118 }, Hg[6] = { 254, 210, 230, 178, 106, 358 };
		if (PenState == 0) { X += 16.f * FMath::Sin(Fl->Time * 2.1f); Ps = FMath::Frac(Fl->Time * 0.9f) < 0.18f ? 1 : 0; }
		else if (Rd <= 0.f) Ps = 1;
		else if (KeeperSide == 1) { Ps = bHigh != bScored && ShotSide == 1 ? 5 : 1; if (Ps == 5) Off = 34.f * FMath::Sin(FMath::Min(1.f, Rd * 0.8f + After * 1.6f) * PI); }
		else
		{
			bFl = KeeperSide == 0; const float Dx = Side(KeeperSide) - 960.f, Sg = bFl ? -1.f : 1.f; const bool bUp = ShotSide == KeeperSide ? bHigh != bScored : ((Done + Turn) & 1) != 0;
			// his gloves get to the ball he saves; one he does not save goes in past them
			const float Short = ShotSide == KeeperSide && bScored ? (b32 ? 96.f : 62.f) : 0.f;
			Ps = Rd < 0.30f ? 2 : bUp && After < 0.55f ? 3 : 4; const float Reach = Wd[Ps] * K * 0.44f; X = 960.f + (Dx - Sg * (Reach + Short)) * Ease(Rd);
			if (Ps == 3) Off = 150.f * FMath::Sin(FMath::Min(1.f, 0.25f + 0.55f * Rd + After * 0.9f) * PI) * 0.95f;
			if (After > 0.f) X += Sg * 26.f * (1.f - FMath::Exp(-After * 4.f));   // he slides on
		}
		const float W = Wd[Ps] * K, H = Hg[Ps] * K; Soft(X, 650.f, W * (Off > 20.f ? 0.7f : 0.95f), 15.f, Off > 20.f ? 0.22f : 0.38f);
		Pic(FString::Printf(TEXT("gk_%d"), Ps), X - W * 0.5f, Y - Off - H, W, H, FLinearColor::White, bFl);
		FLinearColor Sk, Hr; if (Look(Turn == 0 ? PB : PA, 1, Sk, Hr)) { Pic(FString::Printf(TEXT("gkskin_%d"), Ps), X - W * 0.5f, Y - Off - H, W, H, Sk, bFl); Pic(FString::Printf(TEXT("gkhair_%d"), Ps), X - W * 0.5f, Y - Off - H, W, H, Hr, bFl); }
		Pic(FString::Printf(TEXT("kit_%d"), Ps), X - W * 0.5f, Y - Off - H, W, H, Kc, bFl);
	}
	// ---- the ball
	{
		const float Tx = Side(ShotSide), Ty = bMiss ? 214.f : bHigh ? (b32 && PenState && !bScored && KeeperSide != 1 ? 464.f : 392.f) : b32 && PenState && !bScored ? 624.f : 598.f; float Bx = FMath::Lerp(966.f, Tx, F0), By = FMath::Lerp(930.f, Ty, F0) - (bHigh || bMiss ? 46.f : 26.f) * FMath::Sin(F0 * PI), Bs = FMath::Lerp(50.f, 25.f, FMath::Sqrt(F0));
		if (After > 0.f && bScored) { const float Up = (b32 ? 608.f : 628.f) - Ty, Fa = FMath::Min(Up, 520.f * After * After); By = Ty + Fa; Bx = Tx + (960.f - Tx) * (b32 && KeeperSide == ShotSide ? -0.05f : 0.10f) * FMath::Min(1.f, After * 2.f); Bs = 23.f; }                 // down the back of the net
		else if (After > 0.f && !bMiss && KeeperSide != 1 && b32)                                                                            // held: it goes where his gloves go
		{
			Bx = Tx + (Tx < 960.f ? -26.f : 26.f) * (1.f - FMath::Exp(-After * 4.f)); Bs = 25.f;
			if (bHigh) By = After < 0.55f ? FMath::Lerp(Ty + 84.f - 142.5f * FMath::Sin(FMath::Min(1.f, 0.8f + After * 0.9f) * PI), 626.f, Ease((After - 0.40f) / 0.15f)) : 626.f;
		}
		else if (After > 0.f && !bMiss && KeeperSide != 1) { const float Sg = Tx < 960.f ? -1.f : 1.f; Bx = Tx + Sg * 330.f * After; By = FMath::Min(640.f, Ty - 170.f * After + 420.f * After * After); Bs = 26.f; }        // turned round the post
		else if (After > 0.f && bMiss) { By = Ty - 60.f * After; Bs = FMath::Max(10.f, 25.f - 18.f * After); }
		if (F0 <= 0.f) Soft(Bx, 952.f, 46.f, 12.f, 0.4f); else if (!bMiss && After <= 0.f) Soft(Bx, FMath::Lerp(952.f, 640.f, F0), Bs, 7.f, 0.25f);
		if (!(bMiss && After > 0.8f))
		{
			for (int32 k = 3; k > 0 && F0 > 0.f && F0 < 1.f; --k) { const float Gu = FMath::Max(0.f, F0 - k * 0.07f), Gx = FMath::Lerp(966.f, Tx, Gu), Gy = FMath::Lerp(930.f, Ty, Gu) - (bHigh || bMiss ? 46.f : 26.f) * FMath::Sin(Gu * PI), Gs = Bs * (0.9f - 0.15f * k); const FVector2D S = Q(Gx - Gs * 0.5f, Gy - Gs * 0.5f); Fl->DTex(C, TEXT("GameData/UI/c98/px/ball.png"), S.X, S.Y, Gs * Sc, Gs * Sc, FLinearColor(1, 1, 1, 0.30f - 0.07f * k)); }
			const FVector2D S = Q(Bx - Bs * 0.5f, By - Bs * 0.5f); if (Fl->UI2()) Fl->CBall2(C, false, S.X, S.Y, Bs * Sc); else Fl->DTex(C, TEXT("GameData/UI/c98/px/ball.png"), S.X, S.Y, Bs * Sc, Bs * Sc);
		}
	}
	// ---- the man taking it
	{
		static const float Wd[7] = { 212, 174, 302, 293, 259, 234, 205 }, Hg[7] = { 462, 422, 409, 411, 426, 515, 466 }, Ft[7] = { 106, 62, 261, 182, 113, 117, 99 };
		const int32 Ps = PenState == 0 ? 0 : T < Run31 * 0.55f ? 1 : T < Run31 - 0.05f ? 2 : T < Run31 + 0.14f ? 3 : b32 && PenState == 2 && After > 0.12f ? (bScored ? 5 : 6) : 4; const float U = PenState ? Ease(T / Run31) : 0.f, K = 0.86f, X = FMath::Lerp(700.f, 900.f, U), Y = FMath::Lerp(1012.f, 968.f, U) - (Ps == 6 ? 0.f : Ps == 5 ? 64.f * FMath::Abs(FMath::Sin((After - 0.12f) * 5.2f)) * FMath::Exp(-(After - 0.12f) * 0.9f) : Ps == 0 ? 0.f : 5.f * FMath::Abs(FMath::Sin(FMath::Min(T, Run31) * 17.f)));
		const float Br = Ps == 0 ? 1.f + 0.006f * FMath::Sin(Fl->Time * 2.6f) : 1.f, W = Wd[Ps] * K, H = Hg[Ps] * K * Br, Lx = X - Ft[Ps] * K; const FPFKit& Kt = Tn.Kits.Home; const FString Sf = FString::Printf(TEXT("_%d"), Ps);
		Soft(X, (Ps == 5 ? 964.f : Y - 4.f), 150.f, 20.f, 0.42f); Pic(TEXT("kk") + Sf, Lx, Y - H, W, H, FLinearColor::White); 
		{ FLinearColor Sk, Hr; static const int32 Num[11] = { 10, 9, 7, 8, 11, 6, 4, 3, 5, 2, 1 }; if (Look(Turn == 0 ? PA : PB, Num[Done % 11], Sk, Hr)) { Pic(TEXT("kkskin") + Sf, Lx, Y - H, W, H, Sk); Pic(TEXT("kkhair") + Sf, Lx, Y - H, W, H, Hr); } }
		Pic(TEXT("kkshirt") + Sf, Lx, Y - H, W, H, PFKitCol(Kt.Shirt)); Pic(TEXT("kkshorts") + Sf, Lx, Y - H, W, H, PFKitCol(Kt.Shorts)); Pic(TEXT("kksocks") + Sf, Lx, Y - H, W, H, PFKitCol(Kt.Socks));
		static const int32 No[11] = { 10, 9, 7, 8, 11, 6, 4, 3, 5, 2, 1 }; static const float Nx[7] = { 0.5f, 0.55f, 0.66f, 0.50f, 0.52f, 0.50f, 0.49f }, Ny[7] = { 0.30f, 0.27f, 0.30f, 0.29f, 0.29f, 0.335f, 0.27f };
		const float Lm = Kt.Shirt.GetLuminance();   // (the codes 0..1)
		 const FVector2D S = Q(Lx + W * Nx[Ps], Y - H + H * Ny[Ps] - 34.f); Fl->CTxV(C, FString::FromInt(No[Done % 11]), S.X, S.Y, 68.f * Sc, 62.f * Sc, Lm > 0.35f ? PFHex(0x101830) : PFHex(0xF6F4EA), EPFAlign::Center, true);
	}
	static const bool bFilm = FParse::Param(FCommandLine::Get(), TEXT("pfpensfilm"));   // test: eight kicks play themselves, every second picture kept
	if (bFilm) { static int32 Fr = 0; if (++Fr % 2 == 0) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("pens_%03d.png"), Fr / 2), false, false); if (Fr > 560) FPlatformMisc::RequestExit(false); }
	if (PenState != 0) return;
	// ---- where he aims, or where you send your keeper
	const int32 Sd = bYours ? Aim : Dive; const float Pu = 0.5f + 0.5f * FMath::Sin(Fl->Time * 7.f);
	for (int32 s = 0; s < 3; ++s)
	{
		const FVector2D S = Q(Side(s), s == 1 ? 548.f : 520.f); const float R = (s == 1 ? (s == Sd ? 122.f + 6.f * Pu : 112.f) : s == Sd ? 44.f + 6.f * Pu : 26.f) * Sc; const FLinearColor Cc = s == Sd ? PFHex(0xFFD23C, 0.95f) : FLinearColor(1, 1, 1, 0.35f);
		for (int32 q = 0; q < 4; ++q) { const float Dx = q & 1 ? 1.f : -1.f, Dy = q & 2 ? 1.f : -1.f, L = FMath::Min(R * 0.55f, 30.f * Sc), W = s == Sd ? 7.f : 4.f; Fl->DBox(C, S.X + Dx * R - (Dx > 0 ? L : 0.f), S.Y + Dy * R - W * 0.5f, L, W, Cc); Fl->DBox(C, S.X + Dx * R - W * 0.5f, S.Y + Dy * R - (Dy > 0 ? L : 0.f), W, L, Cc); }
		Fl->Hot(S.X - 125.f * Sc, S.Y - 200.f * Sc, 250.f * Sc, 320.f * Sc, &(bYours ? Aim : Dive), s);
	}
}
