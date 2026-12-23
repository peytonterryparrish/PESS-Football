// COUPE 98 v0.29 photo29 (-pfnophoto29): the owner's photo pack of 22 Dec 2026 in the menus ("create photorealistic backgrounds for each screen ... use the
// new menu UI to improve the screens and identity of our product").
//   every scene name the screens ask for (CBg) stands for one of twenty-five photographs, or the ground of the match's own town
//   each is alive: the camera drifts over it; lamps breathe, cameras flash in the stands, smoke and cloud pass, fireworks go up over Paris, dust turns in
//   the shop's light. MENU MOVEMENT turns it off
//   the frames, buttons and title bars are the pack's own
// Pictures: GameData/UI/ph29, made by Tools/coupe/photo29.py. Without them everything is drawn as before.
#include "PFNation.h"
#include "PFFlow.h"
#include "PFCore.h"
#include "PFFrame25.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Texture2D.h"
#include "Misc/Paths.h"

namespace
{
	const TCHAR* Dir29 = TEXT("GameData/UI/ph29/");
	float H29(int32 i) { return FMath::Frac(FMath::Sin(i * 91.733f + 4.1f) * 43758.5453f); }
	struct FKit29 { const TCHAR* Part; const TCHAR* Tex; float M, Out, Md; };   // M: the frame's corner in the picture, Out: glow outside it (picture pixels), Md: the corner drawn (design units)
	const FKit29 Kit[] = { { TEXT("win"), TEXT("win"), 74.f, 0.f, 34.f }, { TEXT("hero"), TEXT("hero"), 116.f, 0.f, 56.f }, { TEXT("tab"), TEXT("tab"), 0.f, 0.f, 0.f }, { TEXT("btn"), TEXT("btn"), 74.f, 0.f, 26.f },
		{ TEXT("btn_sel"), TEXT("btn_sel"), 92.f, 18.f, 26.f }, { TEXT("btn_dis"), TEXT("btn_dis"), 74.f, 0.f, 26.f } };
}

bool UPFFlow::Photo29() { static const bool b = PF::Ship(TEXT("photo29")) && FPaths::FileExists(PF::DataPath(FString(Dir29) + TEXT("title.jpg"))); return b; }

// a scene name of the screens -> a photograph ("" none)
FString UPFFlow::PhotoOf29(const FString& Sc)
{
	static const TMap<FString, FString> M = {
		{ TEXT("ui2/28_france_globe"), TEXT("title") }, { TEXT("2005"), TEXT("title") }, { TEXT("ui2/01_opening_day"), TEXT("menu") }, { TEXT("ui2/13_cobalt_broadcast"), TEXT("tunnel") }, { TEXT("2003"), TEXT("tunnel") },
		{ TEXT("2026"), TEXT("tunnel") }, { TEXT("ui2/15_tactics_blue"), TEXT("empty") }, { TEXT("ui2/05_tunnel_glow"), TEXT("tunnel") }, { TEXT("ui2/02_floodlight_night"), TEXT("night") }, { TEXT("2008"), TEXT("night") }, { TEXT("2041"), TEXT("night") },
		{ TEXT("ui2/03_marseille_twilight"), TEXT("aerial") }, { TEXT("ui2/18_world_desk"), TEXT("tunnel") }, { TEXT("ui2/25_france_relief"), TEXT("map") }, { TEXT("2039"), TEXT("map") }, { TEXT("ui2/08_tricolor_boulevard"), TEXT("title") },
		{ TEXT("2038"), TEXT("shop") }, { TEXT("2068"), TEXT("shop") }, { TEXT("ui2/20_rouge_locker"), TEXT("cheer") }, { TEXT("ui2/12_bunting_square"), TEXT("shop") }, { TEXT("ui2/26_tricolor_grandstand"), TEXT("wave") }, { TEXT("2069"), TEXT("wave") },
		{ TEXT("ui2/29_training_ground"), TEXT("rain") }, { TEXT("2067"), TEXT("victory") }, { TEXT("1988"), TEXT("despair") }, { TEXT("2040"), TEXT("tunnel") } };
	if (!Photo29()) return FString(); if (Sc.StartsWith(TEXT("ph/"))) return Sc.Mid(3); if (Sc.IsEmpty()) return TEXT("shop"); const FString* P = M.Find(Sc); return P ? *P : FString();
}

void UPFFlow::Glow29(UCanvas* C, const TCHAR* Tex, float X, float Y, float W, float H, FLinearColor Col, bool bAdd)
{
	UTexture2D* T = GetTex(FString(Dir29) + Tex + TEXT(".png")); if (!T) return;
	FCanvasTileItem I(FVector2D(X - W * 0.5f, Y - H * 0.5f), T->GetResource(), FVector2D(W, H), Col); I.BlendMode = bAdd ? SE_BLEND_AlphaBlend : SE_BLEND_Translucent; if (bAdd) I.BlendMode = SE_BLEND_Additive; C->DrawItem(I);
}

// Spec: <picture>[/<light 0 1 2>/<weather>]. Way: 0..1 over a stop of the tour, below 0 a slow drift to and fro
bool UPFFlow::PhotoDraw29(UCanvas* C, const FString& Spec, float Scrim, float Way)
{
	TArray<FString> Pt; Spec.ParseIntoArray(Pt, TEXT("/")); if (!Pt.Num()) return false; const FString Id = Pt[0], P = FString(Dir29) + Id + TEXT(".jpg"); const int32 Light = Pt.Num() > 1 ? FCString::Atoi(*Pt[1]) : 0, Wx = Pt.Num() > 2 ? FCString::Atoi(*Pt[2]) : 0;
	if (BgUse.Num() == 0 || BgUse.Last() != P) { BgUse.Remove(P); BgUse.Add(P); while (BgUse.Num() > 4) { TexCache.Remove(BgUse[0]); BgUse.RemoveAt(0); } }
	UTexture2D* T = GetTex(P); if (!T) return false;
	BeginLayout(C); const float SW = C->ClipX, SH = C->ClipY, Tm = MenuLife ? Time : 0.f; int32 Sd = 0; for (TCHAR Ch : Id) Sd = Sd * 31 + Ch; Sd = FMath::Abs(Sd % 997);
	// the camera: a slow drift with the picture never less than filling the screen
	const float A = Way >= 0.f ? Way : 0.5f + 0.5f * FMath::Sin(Tm * 0.055f + Sd), Zm = MenuLife ? 1.05f + 0.07f * (Sd & 1 ? A : 1.f - A) : 1.f;
	const float K = FMath::Max(SW / T->GetSizeX(), SH / T->GetSizeY()) * Zm, W = T->GetSizeX() * K, H = T->GetSizeY() * K, X = -(W - SW) * (Sd & 2 ? A : 1.f - A), Y = -(H - SH) * (0.5f + 0.4f * FMath::Sin(Tm * 0.041f + Sd * 2.f));
	const FLinearColor Gr = Light == 2 ? FLinearColor(0.30f, 0.38f, 0.60f) : Light == 1 ? FLinearColor(1.f, 0.72f, 0.50f) : Wx ? FLinearColor(0.66f, 0.72f, 0.80f) : FLinearColor::White;
	TexUV(C, T, X, Y, W, H, 0, 0, T->GetSizeX(), T->GetSizeY(), Gr);
	auto At = [&](float Uq, float V) { return FVector2D(X + W * Uq, Y + H * V); };
	auto Lamp = [&](float Uq, float V, float R, FLinearColor Col, float Fl) { const FVector2D Q = At(Uq, V); const float B = 1.f - Fl + Fl * (0.6f * FMath::Sin(Tm * 1.7f + Uq * 40.f) + 0.4f * FMath::Sin(Tm * 5.3f + V * 60.f)); Glow29(C, TEXT("glow"), Q.X, Q.Y, H * R, H * R, Col * FMath::Max(0.f, B), true); };
	auto Flash = [&](int32 N, float U0, float V0, float U1, float V1)   // somebody takes a picture in the stands
	{
		for (int32 i = 0; i < N; ++i) { const float Pd = 2.2f + 3.f * H29(i), Q = Tm / Pd + H29(i + 50); const int32 L = int32(Q); const float F = FMath::Frac(Q) * Pd; if (F > 0.16f) continue; const float B = 1.f - F / 0.16f; const FVector2D Z = At(FMath::Lerp(U0, U1, H29(i * 7 + L)), FMath::Lerp(V0, V1, H29(i * 13 + L + 5))); Glow29(C, TEXT("glow"), Z.X, Z.Y, H * 0.05f, H * 0.05f, FLinearColor(0.9f, 0.95f, 1.f) * B, true); Glow29(C, TEXT("glow"), Z.X, Z.Y, H * 0.014f, H * 0.014f, FLinearColor::White * B, true); }
	};
	auto Smoke = [&](int32 N, float V0, float V1, float Sz, FLinearColor Col) { for (int32 i = 0; i < N; ++i) { const float Q = FMath::Frac(H29(i + 9) + Tm * (0.006f + 0.007f * H29(i))), Al = FMath::Sin(Q * PI); FLinearColor Cc = Col; Cc.A *= Al; const FVector2D Z = At(Q * 1.3f - 0.15f, FMath::Lerp(V0, V1, H29(i + 31)) - 0.05f * Q); const float R = H * Sz * (0.7f + 0.6f * H29(i + 77)); Glow29(C, TEXT("smoke"), Z.X, Z.Y, R * 1.8f, R, Cc, false); } };
	auto Dust = [&](int32 N, FLinearColor Col) { for (int32 i = 0; i < N; ++i) { const float Q = FMath::Frac(H29(i + 3) - Tm * (0.010f + 0.012f * H29(i + 8))), Uq = FMath::Frac(H29(i + 60) + 0.03f * FMath::Sin(Tm * 0.3f + i)); const float R = H * (0.004f + 0.007f * H29(i + 90)); Glow29(C, TEXT("glow"), Uq * SW, Q * SH, R, R, Col * (0.4f + 0.6f * FMath::Abs(FMath::Sin(Tm * 0.8f + i))), true); } };
	const FLinearColor White(0.75f, 0.85f, 1.f), Warm(1.f, 0.62f, 0.25f);
	if (MenuLife)
	{
		if (Id == TEXT("title"))
		{
			for (int32 n = 0; n < 6; ++n)   // fireworks over Paris
			{
				const float Pd = 3.4f + 1.6f * H29(n), Q = Tm / Pd + H29(n + 20); const int32 L = int32(Q); const float F = FMath::Frac(Q) * Pd; const FVector2D O = At(n & 1 ? FMath::Lerp(0.70f, 0.95f, H29(n * 5 + L)) : FMath::Lerp(0.05f, 0.42f, H29(n * 5 + L)), FMath::Lerp(0.06f, 0.30f, H29(n * 3 + L + 9)));
				static const FLinearColor Fc[4] = { FLinearColor(1.f, 0.25f, 0.2f), FLinearColor(0.35f, 0.5f, 1.f), FLinearColor(1.f, 0.9f, 0.75f), FLinearColor(1.f, 0.65f, 0.2f) }; const FLinearColor Cc = Fc[int32(H29(n + L * 3) * 3.99f)];
				if (F < 0.5f) { const float Uq = F / 0.5f; Glow29(C, TEXT("glow"), O.X, FMath::Lerp(At(0, 0.62f).Y, O.Y, 1.f - (1.f - Uq) * (1.f - Uq)), H * 0.010f, H * 0.03f, FLinearColor(1.f, 0.8f, 0.5f) * 0.8f, true); continue; }
				const float Uq = (F - 0.5f) / 1.9f; if (Uq > 1.f) continue; const float R = H * (0.10f + 0.06f * H29(n + L)) * (1.f - FMath::Pow(1.f - Uq, 3.f)), B = FMath::Square(1.f - Uq);
				Glow29(C, TEXT("glow"), O.X, O.Y, H * 0.5f, H * 0.5f, Cc * (0.35f * FMath::Square(FMath::Max(0.f, 1.f - Uq * 3.f))), true);
				for (int32 i = 0; i < 54; ++i) { const float An = i * 2.399f, Rr = R * FMath::Sqrt((i + 0.5f) / 54.f) * (0.9f + 0.2f * H29(i)); const FVector2D Z = O + FVector2D(FMath::Cos(An), FMath::Sin(An)) * Rr + FVector2D(0, H * 0.05f * Uq * Uq); const float Tw = 0.6f + 0.4f * FMath::Sin(Tm * 22.f + i * 3.f), Sp = H * 0.011f; Glow29(C, TEXT("glow"), Z.X, Z.Y, Sp, Sp, FMath::Lerp(FLinearColor::White, Cc, FMath::Min(1.f, Uq * 3.f)) * (B * Tw), true); }
			}
			Lamp(0.42f, 0.55f, 0.35f, White * 0.16f, 0.25f); Lamp(0.66f, 0.42f, 0.30f, Warm * 0.16f, 0.3f); Flash(6, 0.18f, 0.66f, 0.55f, 0.72f); Smoke(5, 0.10f, 0.40f, 0.30f, FLinearColor(0.35f, 0.35f, 0.45f, 0.16f));
		}
		else if (Id == TEXT("menu")) { Lamp(0.67f, 0.16f, 0.55f, White * 0.30f, 0.18f); Lamp(0.28f, 0.03f, 0.5f, White * 0.18f, 0.15f); Lamp(0.93f, 0.32f, 0.25f, White * 0.18f, 0.2f); Flash(9, 0.0f, 0.42f, 0.95f, 0.75f); Smoke(9, 0.25f, 0.65f, 0.42f, FLinearColor(0.55f, 0.62f, 0.75f, 0.13f)); }
		else if (Id == TEXT("tunnel")) { const float Bz = FMath::Frac(Tm * 0.13f) < 0.05f ? 0.6f * FMath::Abs(FMath::Sin(Tm * 47.f)) : 0.f; if (Bz > 0.f) Box(C, 0, 0, SW, SH, FLinearColor(0, 0, 0.01f, 0.22f * Bz)); Lamp(0.50f, 0.05f, 0.55f, White * 0.16f, 0.12f); Lamp(0.50f, 0.23f, 0.3f, White * 0.12f, 0.15f); Lamp(0.52f, 0.52f, 0.5f, FLinearColor(0.8f, 0.9f, 0.8f) * 0.16f, 0.25f); Dust(26, White * 0.35f); Smoke(4, 0.6f, 0.9f, 0.3f, FLinearColor(0.5f, 0.55f, 0.6f, 0.09f)); }
		else if (Id == TEXT("shop")) { Lamp(0.55f, 0.32f, 0.34f, FLinearColor(0.5f, 0.75f, 1.f) * 0.20f, 0.55f); Lamp(0.70f, 0.10f, 0.7f, Warm * 0.16f, 0.12f); Lamp(0.02f, 0.25f, 0.8f, FLinearColor(1.f, 0.9f, 0.7f) * 0.18f, 0.08f); Dust(48, FLinearColor(1.f, 0.8f, 0.5f) * 0.42f); }
		else if (Id == TEXT("aerial")) { Flash(12, 0.12f, 0.42f, 0.9f, 0.85f); Lamp(0.37f, 0.40f, 0.12f, FLinearColor(1.f, 0.2f, 0.1f) * 0.6f, 0.4f); Lamp(0.68f, 0.38f, 0.10f, FLinearColor(1.f, 0.2f, 0.1f) * 0.6f, 0.4f); Lamp(0.77f, 0.80f, 0.12f, FLinearColor(1.f, 0.2f, 0.1f) * 0.6f, 0.4f); Smoke(7, 0.0f, 0.6f, 0.45f, FLinearColor(0.9f, 0.65f, 0.55f, 0.10f)); }
		else if (Id == TEXT("map")) Smoke(9, 0.0f, 1.0f, 0.60f, FLinearColor(0.f, 0.02f, 0.05f, 0.30f));
		else if (Id == TEXT("victory")) { for (int32 i = 0; i < 90; ++i) { const float Q = FMath::Frac(H29(i) + Tm * (0.05f + 0.07f * H29(i + 4))), Uq = FMath::Frac(H29(i + 44) + 0.02f * FMath::Sin(Tm + i)), R = H * (0.006f + 0.012f * H29(i + 17)); Glow29(C, TEXT("glow"), Uq * SW, Q * SH, R, R, FLinearColor(1.f, 0.75f, 0.35f) * (0.5f + 0.5f * FMath::Sin(Tm * 6.f + i * 2.f)), true); } Lamp(0.35f, 0.4f, 0.9f, Warm * 0.25f, 0.35f); Lamp(0.68f, 0.4f, 0.9f, Warm * 0.25f, 0.35f); Smoke(6, 0.2f, 0.8f, 0.5f, FLinearColor(1.f, 0.85f, 0.7f, 0.12f)); }
		else if (Id == TEXT("night")) { Lamp(0.26f, 0.05f, 0.7f, White * 0.28f, 0.15f); Flash(12, 0.05f, 0.3f, 1.f, 0.85f); Smoke(7, 0.05f, 0.5f, 0.4f, FLinearColor(0.5f, 0.6f, 0.75f, 0.12f)); }
		else if (Id == TEXT("rain")) { for (int32 i = 0; i < 120; ++i) { const float Q = FMath::Frac(H29(i) + Tm * (1.1f + 0.7f * H29(i + 2))), Uq = H29(i + 300) * 1.1f, L = SH * (0.03f + 0.04f * H29(i + 9)); FCanvasLineItem I(FVector2D(Uq * SW - Q * SW * 0.05f, Q * SH), FVector2D(Uq * SW - Q * SW * 0.05f - L * 0.05f, Q * SH + L)); I.SetColor(FLinearColor(0.75f, 0.82f, 0.95f, 0.22f)); I.BlendMode = SE_BLEND_Translucent; I.LineThickness = 1.5f * SH / 1080.f; C->DrawItem(I); } }
		else if (Id == TEXT("tifo")) { Smoke(9, 0.0f, 0.5f, 0.4f, FLinearColor(1.f, 0.45f, 0.4f, 0.16f)); for (int32 i = 0; i < 5; ++i) Lamp(0.2f + 0.14f * i, 0.18f + 0.2f * H29(i), 0.16f, FLinearColor(1.f, 0.18f, 0.1f) * 0.6f, 0.45f); }
		else if (Id.StartsWith(TEXT("v_")))
		{
			Flash(Light ? 14 : 5, 0.0f, 0.18f, 1.f, 0.36f);
			if (Light == 2) { for (int32 i = 0; i < 4; ++i) Lamp(0.14f + 0.24f * i, 0.07f + 0.03f * (i & 1), 0.42f, White * 0.55f, 0.08f); const FVector2D Q = At(0.5f, 0.55f); Glow29(C, TEXT("glow"), Q.X, Q.Y, W * 1.0f, H * 0.8f, FLinearColor(0.20f, 0.27f, 0.20f), true); }
			else if (Light == 1) Lamp(0.85f, 0.10f, 1.2f, Warm * 0.40f, 0.05f); else Smoke(5, 0.35f, 0.75f, 0.5f, FLinearColor(0.f, 0.02f, 0.f, 0.14f));
			if (Wx == 3) Smoke(14, 0.1f, 0.9f, 0.7f, FLinearColor(0.75f, 0.8f, 0.85f, 0.35f));
		}
		else { Flash(9, 0.f, 0.05f, 1.f, 0.9f); Smoke(5, 0.f, 0.5f, 0.45f, FLinearColor(0.6f, 0.65f, 0.75f, 0.08f)); }
	}
	// darker at the edges, as through a lens
	{ const FVector2D M(SW * 0.5f, SH * 0.5f); TArray<FCanvasUVTri> Tr; const int32 N = 28; auto R = [&](int32 i, float S) { const float An = i * 2.f * PI / N; return M + FVector2D(FMath::Cos(An) * SW, FMath::Sin(An) * SH) * S; }; const FLinearColor C0(0, 0, 0.01f, 0.f), C1(0, 0, 0.01f, 0.55f);
	  for (int32 i = 0; i < N; ++i) { FCanvasUVTri T1, T2; T1.V0_Pos = R(i, 0.42f); T1.V1_Pos = R(i + 1, 0.42f); T1.V2_Pos = R(i + 1, 0.75f); T1.V0_Color = T1.V1_Color = C0; T1.V2_Color = C1; T2.V0_Pos = R(i, 0.42f); T2.V1_Pos = R(i + 1, 0.75f); T2.V2_Pos = R(i, 0.75f); T2.V0_Color = C0; T2.V1_Color = T2.V2_Color = C1; Tr.Add(T1); Tr.Add(T2); }
	  FCanvasTriangleItem TI(Tr, GWhiteTexture); TI.BlendMode = SE_BLEND_Translucent; C->DrawItem(TI); }
	if (Scrim > 0.f) Box(C, 0, 0, SW, SH, PFHex(0x050A1E, Scrim < 0.75f ? Scrim * 0.65f : Scrim));   // (the panels are solid: the photograph may be seen)
	return true;
}

// the tour of the title and the main menu
bool UPFFlow::PhotoTour29(UCanvas* C, bool bTitle, float Scrim)
{
	if (!Photo29()) return false;
	static const TCHAR* T1[] = { TEXT("title"), TEXT("menu"), TEXT("aerial"), TEXT("tifo"), TEXT("tunnel"), TEXT("night"), TEXT("v_paris"), TEXT("samba"), TEXT("v_marseille/1"), TEXT("map") };
	const int32 N = UE_ARRAY_COUNT(T1); constexpr float Stop = 13.f, Dip = 0.7f; static int32 Base = 0; if (ScreenT < 0.05f) Base = int32(Time / Stop) - (bTitle ? 0 : 1);
	static const int32 Fix = []() { int32 V = -1; FParse::Value(FCommandLine::Get(), TEXT("pfmenustop="), V); return V; }();
	const float T = Time / Stop; const int32 I = Fix >= 0 ? Fix % N : ((int32(T) - Base) % N + N) % N; const float Way = FMath::Frac(T), S = Way * Stop;
	static int32 Asked = -1; if (Way > 0.5f && Asked != I && MenuLife) { Asked = I; FString Nx(T1[(I + 1) % N]); Nx = Nx.Left(Nx.Find(TEXT("/")) < 0 ? 99 : Nx.Find(TEXT("/"))); const FString F = FString(Dir29) + Nx + TEXT(".jpg"); if (!HasTex(F)) PFFrame25::Preload({ F }, false); }
	const float Dk = Fix >= 0 || !MenuLife ? 0.f : FMath::Clamp(1.f - FMath::Min(ScreenT < Dip ? S + 1.f : S, Stop - S) / Dip, 0.f, 1.f);
	return PhotoDraw29(C, T1[MenuLife ? I : bTitle ? 0 : 1], 1.f - (1.f - Scrim) * (1.f - Dk), Way);
}

// a frame, a button or a title bar of the pack, in place of the pixel one of that name
bool UPFFlow::Nine29(UCanvas* C, const TCHAR* Part, float X, float Y, float W, float H, float A)
{
	if (!Photo29()) return false; const FKit29* K = nullptr; for (const FKit29& Q : Kit) if (FCString::Strcmp(Q.Part, Part) == 0) K = &Q; if (!K) return false;
	UTexture2D* T = GetTex(FString(Dir29) + K->Tex + TEXT(".png")); if (!T) return false; const float Tw = T->GetSizeX(), Th = T->GetSizeY(); const FLinearColor Tn(1, 1, 1, A);
	const FVector2D P0 = DP(X, Y), P1 = DP(X + W, Y + H); const float Wd = P1.X - P0.X, Hd = P1.Y - P0.Y;
	if (K->M <= 0.f) { const float E = Tw * 0.17f, Ed = FMath::Min(E * Hd / Th, Wd * 0.45f); TexUV(C, T, P0.X, P0.Y, Ed, Hd, 0, 0, E, Th, Tn); TexUV(C, T, P0.X + Ed, P0.Y, Wd - 2 * Ed, Hd, E, 0, Tw - E, Th, Tn); TexUV(C, T, P1.X - Ed, P0.Y, Ed, Hd, Tw - E, 0, Tw, Th, Tn); return true; }   // a bar: its ends keep their shape
	const float M = K->M, Md = FMath::Min(FMath::Min(K->Md * MU, Hd * 0.42f), Wd * 0.42f), Sc = Md / (M - K->Out), Ou = K->Out * Sc, Q = Md + Ou, X0 = P0.X - Ou, Y0 = P0.Y - Ou, X1 = P1.X + Ou, Y1 = P1.Y + Ou;
	const float Xs[4] = { X0, X0 + Q, X1 - Q, X1 }, Ys[4] = { Y0, Y0 + Q, Y1 - Q, Y1 }, Us[4] = { 0, M, Tw - M, Tw }, Vs[4] = { 0, M, Th - M, Th };
	for (int32 j = 0; j < 3; ++j) for (int32 i = 0; i < 3; ++i) TexUV(C, T, Xs[i], Ys[j], Xs[i + 1] - Xs[i], Ys[j + 1] - Ys[j], Us[i], Vs[j], Us[i + 1], Vs[j + 1], Tn);
	return true;
}
