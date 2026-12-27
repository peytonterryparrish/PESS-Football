// COUPE 98 v0.19 - the weather in the ground (see PFWeather19.h).
#include "PFWeather19.h"
#include "PFStadiumKit.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Misc/CommandLine.h"

using namespace PFArt;

namespace
{
	const FColor Clear(0, 0, 0, 0);
	FLinearColor Hx(uint32 Rgb, float A) { FLinearColor L = FLinearColor::FromSRGBColor(FColor(uint8(Rgb >> 16), uint8(Rgb >> 8), uint8(Rgb))); L.A = A; return L; }

	UTexture2D* Make(int32 W, int32 H, const TArray<FColor>& Px)
	{
		UTexture2D* T = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
		if (!T) return nullptr;
		T->Filter = TF_Nearest; T->SRGB = true; T->NeverStream = true; T->LODGroup = TEXTUREGROUP_Pixels2D; T->AddressX = TA_Wrap; T->AddressY = TA_Wrap;
		FMemory::Memcpy(T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE), Px.GetData(), Px.Num() * 4);
		T->GetPlatformData()->Mips[0].BulkData.Unlock(); T->UpdateResource(); T->AddToRoot();
		return T;
	}

	// ---------------------------------------------------------------- the pictures, painted once when first wanted
	constexpr int32 RN = 512;
	UTexture2D* RainTex(int32 Layer)
	{
		static UTexture2D* T[3] = {};
		if (T[Layer]) return T[Layer];
		TArray<FColor> P; P.Init(Clear, RN * RN);
		static const int32 Count[3] = { 1500, 720, 210 }, Len[3] = { 5, 10, 19 };
		for (int32 i = 0; i < Count[Layer]; ++i)
		{
			const uint32 H = Hash(i, Layer, 2101); const int32 X = H % RN, Y = (H >> 10) % RN, L = Len[Layer] - 2 + int32((H >> 22) % 5u);
			for (int32 k = 0; k < L; ++k)
			{
				// one pixel of wind for every five of fall; the tail fades, the head is brightest
				const float F = float(k) / L; const uint8 A = uint8(FMath::Lerp(50.f, 255.f, F * F));
				P[((Y + k) % RN) * RN + (X + k / 5) % RN] = FColor(208, 224, 244, A);
			}
		}
		return T[Layer] = Make(RN, RN, P);
	}
	UTexture2D* SnowTex(int32 Layer)
	{
		static UTexture2D* T[3] = {};
		if (T[Layer]) return T[Layer];
		TArray<FColor> P; P.Init(Clear, RN * RN);
		static const int32 Count[3] = { 1300, 420, 90 };
		for (int32 i = 0; i < Count[Layer]; ++i)
		{
			const uint32 H = Hash(i, Layer, 2111); const int32 X = H % RN, Y = (H >> 10) % RN, Kd = int32((H >> 22) % 3u);
			auto Dot = [&](int32 dx, int32 dy, uint8 A) { P[((Y + dy + RN) % RN) * RN + (X + dx + RN) % RN] = FColor(248, 251, 255, A); };
			if (Layer == 0) Dot(0, 0, Kd ? 200 : 255);
			else if (Layer == 1) { Dot(0, 0, 255); Dot(1, 0, 255); if (Kd) { Dot(0, 1, 255); Dot(1, 1, 190); } }
			else { for (int32 y = 0; y < 3; ++y) for (int32 x = 0; x < 3; ++x) Dot(x, y, (x != 1 && y != 1) ? 120 : 255); if (Kd == 2) { Dot(-1, 1, 160); Dot(3, 1, 160); Dot(1, -1, 160); Dot(1, 3, 160); } }
		}
		return T[Layer] = Make(RN, RN, P);
	}
	// banks of fog: soft in the large, hard dithered steps in the small
	UTexture2D* FogTex()
	{
		static UTexture2D* T = nullptr; if (T) return T;
		const int32 W = 1024, H = 256; TArray<FColor> P; P.SetNum(W * H);
		for (int32 y = 0; y < H; ++y) for (int32 x = 0; x < W; ++x)
		{
			const float V = 0.55f * Value(x, y * 2.2f, 128, W, 512, 2121) + 0.3f * Value(x, y * 2.2f, 64, W, 512, 2122) + 0.15f * Value(x, y * 2.2f, 16, W, 512, 2123);
			const float Edge = FMath::Min(1.f, FMath::Min(y, H - 1 - y) / 56.f);
			const float F = FMath::Clamp((V - 0.34f) * 2.6f, 0.f, 1.f) * Edge * 6.f; int32 I = FMath::FloorToInt(F); if (F - I > Bayer(x, y)) ++I;
			P[y * W + x] = FColor(214, 222, 232, uint8(FMath::Min(I, 6) * 255 / 6));
		}
		return T = Make(W, H, P);
	}
	// a cloud's shadow on the grass: a ragged patch with a dithered rim
	UTexture2D* CloudTex()
	{
		static UTexture2D* T = nullptr; if (T) return T;
		const int32 W = 512, H = 256; TArray<FColor> P; P.SetNum(W * H);
		for (int32 y = 0; y < H; ++y) for (int32 x = 0; x < W; ++x)
		{
			const float dx = (x - W * 0.5f) / (W * 0.46f), dy = (y - H * 0.5f) / (H * 0.44f);
			const float V = 1.15f - dx * dx - dy * dy + 0.9f * (Value(x, y, 64, W, H, 2131) - 0.5f) + 0.4f * (Value(x, y, 16, W, H, 2132) - 0.5f);
			const float F = FMath::Clamp(V * 1.6f, 0.f, 1.f) * 4.f; int32 I = FMath::FloorToInt(F); if (F - I > Bayer(x, y)) ++I;
			P[y * W + x] = FColor(12, 22, 50, uint8(FMath::Min(I, 4) * 255 / 4));
		}
		return T = Make(W, H, P);
	}
	// snow on the grass: 32 x 16 m at 32 and 24 texels a metre. Kind 0: thin, the grass through it; 1: deep, round the pitch
	UTexture2D* LieTex(int32 Kind)
	{
		static UTexture2D* T[2] = {}; if (T[Kind]) return T[Kind];
		const int32 W = 1024, H = 384; TArray<FColor> P; P.Init(Clear, W * H);
		const FColor S[4] = { FColor(176, 192, 212), FColor(206, 217, 231), FColor(230, 237, 245), FColor(248, 251, 255) };
		for (int32 y = 0; y < H; ++y) for (int32 x = 0; x < W; ++x)
		{
			// fine and even: a dusting the mown stripes show through, thin in drifts a few metres long
			// (on the pitch: drifts with clean edges, hardly any loose flecks, or a white shirt is lost in it)
			const float V = Kind ? 0.20f * Value(x * 0.5f, y, 64, W, H, 2141) + 0.26f * Value(x, y, 12, W, H, 2142) + 0.30f * Value(x, y, 4, W, H, 2144) + 0.24f * N(x, y, 2143)
				: 0.44f * Value(x * 0.5f, y, 64, W, H, 2141) + 0.34f * Value(x * 0.5f, y, 24, W, H, 2142) + 0.16f * Value(x, y, 6, W, H, 2144) + 0.06f * N(x, y, 2143);
			const float Cut = Kind ? 0.36f : 0.575f;   // v0.19.5: fewer, and thicker (they read as grey mould)
			if (V + 0.05f * (Bayer(x, y) - 0.5f) < Cut) continue;
			const float L = (V - Cut) * (Kind ? 4.f : 6.f) + 0.25f; P[y * W + x] = S[FMath::Clamp(int32(L * (Kind ? 3.f : 4.f) + Bayer(x, y)), 0, Kind ? 3 : 2)];   // (v0.19.5: white in the middle, blue at the edge; the ball is orange)
		}
		return T[Kind] = Make(W, H, P);
	}
	// v0.20 the snow left on the pitch, the whole of it in one picture (106 x 69 m, 16 x 12 texels a metre): a few broad drifts,
	// deep along the touchlines and in the corners, hardly any in the middle (small patches all over read as camouflage)
	UTexture2D* DriftTex()
	{
		static UTexture2D* T = nullptr; if (T) return T;
		const int32 W = 1696, H = 828; TArray<FColor> P; P.Init(Clear, W * H);
		const FColor S[4] = { FColor(184, 200, 220), FColor(214, 225, 238), FColor(236, 242, 249), FColor(250, 252, 255) };
		for (int32 y = 0; y < H; ++y) for (int32 x = 0; x < W; ++x)
		{
			const float Nx = FMath::Abs(x * 2.f / W - 1.f), Ny = FMath::Abs(y * 2.f / H - 1.f), Ex = FMath::Max(0.f, (Nx - 0.62f) / 0.38f), Ey = FMath::Max(0.f, (Ny - 0.42f) / 0.58f);
			const float V = 0.52f * Value(x * 0.5f, y, 92, W, H, 2151) + 0.33f * Value(x * 0.5f, y, 46, W, H, 2152) + 0.12f * Value(x * 0.7f, y, 14, W, H, 2153) + 0.03f * Value(x, y, 4, W, H, 2154) + 0.34f * FMath::Min(1.f, Ey * Ey + Ex * Ex * 0.8f);
			const float D = V - 0.70f;
			static const bool bSoft = FParse::Param(FCommandLine::Get(), TEXT("pfsnow32"));   // v0.32: it thins out into the grass over a metre or two (a hard edge read as spilled paint), and is never so white that a shirt goes in it
			if (bSoft)
			{
				const float E = D + 0.035f + 0.085f * (Value(x, y, 5, W, H, 2155) - 0.5f) + 0.05f * (N(x, y, 2156) - 0.5f); if (E <= 0.f) continue; const float U = FMath::Min(1.f, 0.35f + E / 0.10f)   /* flecks of it in the grass, then a cover: not a cloud */, Al = U * U * (3.f - 2.f * U);
				P[y * W + x] = FColor(uint8(FMath::Lerp(196.f, 236.f, Al)), uint8(FMath::Lerp(212.f, 243.f, Al)), uint8(FMath::Lerp(222.f, 250.f, Al)), uint8(12.f + 208.f * Al)); continue;
			}
			if (D < -0.012f) continue;
			// the edge: a hand's breadth of thin, bluish snow the grass comes through, then white and solid
			if (D < 0.012f) { if (Bayer(x, y) > 0.5f + D * 40.f) continue; FColor C = S[0]; C.A = 170; P[y * W + x] = C; continue; }
			const float L = 0.9f + (D - 0.012f) * 22.f; P[y * W + x] = S[FMath::Clamp(int32(L + Bayer(x, y)), 0, 3)];
		}
		return T = Make(W, H, P);
	}
	// standing water: the sky in it, a lighter far rim, a dark near edge. Three shapes side by side, 160 x 72 each
	UTexture2D* PuddleTex()
	{
		static UTexture2D* T = nullptr; if (T) return T;
		const int32 W = 960, H = 72; TArray<FColor> P; P.Init(Clear, W * H);
		// (v0.19.5: six outlines instead of three, each with its own length, width and bite out of the side; the edge soaks into the grass)
		static const float Sh[6][5] = { { 74, 31, 0, 0, 0 }, { 60, 33, 46, -20, 30 }, { 76, 22, -40, 16, 24 }, { 52, 34, 10, 30, 22 }, { 72, 28, 30, 22, 26 }, { 64, 25, -52, -14, 28 } };
		auto In = [](int32 s, int32 x, int32 y) { const float dx = (x - 79.5f) / Sh[s][0], dy = (y - 35.5f) / Sh[s][1]; if (Sh[s][4] > 0.f && FMath::Square((x - 79.5f - Sh[s][2]) / Sh[s][4]) + FMath::Square((y - 35.5f - Sh[s][3]) / (Sh[s][4] * 0.55f)) < 1.f) return false; return dx * dx + dy * dy + 0.75f * (Value(x, y, 24, 160, 72, 2160 + s) - 0.5f) + 0.2f * (Value(x, y, 8, 160, 72, 2170 + s) - 0.5f) < 0.78f; };
		for (int32 s = 0; s < 6; ++s) for (int32 y = 0; y < H; ++y) for (int32 x = 0; x < 160; ++x)
		{
			if (!In(s, x, y)) continue;
			const float V = 0.30f + 0.75f * (Value(x * 0.8f, y * 1.8f, 20, 160, 160, 2180 + s) - 0.5f) + 0.22f * (Value(x * 1.f, y * 2.f, 8, 160, 160, 2280 + s) - 0.5f) + 0.28f * (1.f - y / 72.f);   // broad soft clouds (fine streaks read as brush strokes)
			FColor C = Ramp({ FColor(34, 50, 66), FColor(52, 74, 94), FColor(82, 108, 130), FColor(134, 160, 184), FColor(196, 214, 230) }, V, x, y);
			if (!In(s, x, y - 1) || !In(s, x, y - 2)) C = FColor(34, 40, 26); else if (!In(s, x, y + 1) || !In(s, x, y + 2)) C = FColor(168, 190, 202);
			C.A = 165; if (!In(s, x - 4, y) || !In(s, x + 4, y) || !In(s, x, y - 3) || !In(s, x, y + 3)) C.A = Bayer(x, y) > 0.35f ? 120 : 46;
			P[y * W + s * 160 + x] = C;   // the pitch's lines show through: they are part of the play
		}
		return T = Make(W, H, P);
	}

	// ---------------------------------------------------------------- drawing helpers
	struct FPen
	{
		const PFWeather19::FView& V; float SW, SH, Q;   // Q: the weather's pixel, half a sprite pixel
		explicit FPen(const PFWeather19::FView& In) : V(In), SW(In.C->ClipX), SH(In.C->ClipY), Q(FMath::Max(1.f, FMath::RoundToFloat(In.SpriteScale * 0.5f))) {}
		FVector2D S(const FVector2D& G) const { FVector2D A = (V.Pv->GroundToAtlas(G) - V.TL) * V.Zoom; if (V.Persp > 0.f) A = V.VC + (A - V.VC) / FMath::Max(0.06f, 1.f - V.Persp * float(A.Y - V.VC.Y)); return A; }
		void Box(float X, float Y, float W, float H, const FLinearColor& Col) const { FCanvasTileItem T(FVector2D(X, Y), GWhiteTexture, FVector2D(W, H), Col); T.BlendMode = SE_BLEND_Translucent; V.C->DrawItem(T); }
		// a texture over the whole view, moved by whole pixels; Dx, Dy in weather pixels
		void Sheet(UTexture2D* T, float Dx, float Dy, float Pix, const FLinearColor& Col, float Y0 = 0.f, float Y1 = 1.f) const
		{
			if (!T || !T->GetResource()) return;
			const float Tw = T->GetSizeX() * Pix, Th = T->GetSizeY() * Pix, Ox = FMath::RoundToFloat(Dx) * Pix, Oy = FMath::RoundToFloat(Dy) * Pix;
			const float A = FMath::RoundToFloat(SH * Y0), B = FMath::RoundToFloat(SH * Y1);
			FCanvasTileItem I(FVector2D(0, A), T->GetResource(), FVector2D(SW, B - A), FVector2D(Ox / Tw, (A + Oy) / Th), FVector2D((SW + Ox) / Tw, (B + Oy) / Th), Col);
			I.BlendMode = SE_BLEND_Translucent; V.C->DrawItem(I);
		}
		// a piece of the ground with a texture on it: corners in metres, the texture locked to the world
		void Ground(TArray<FCanvasUVTri>& Out, float X0, float Y0, float X1, float Y1, const FVector2D& U0, const FVector2D& U1, const FLinearColor& Col) const
		{
			if (const int32 Nx = V.Persp > 0.f ? FMath::CeilToInt((X1 - X0) / 5.5f) : 1, Ny = V.Persp > 0.f ? FMath::CeilToInt((Y1 - Y0) / 5.5f) : 1; Nx > 1 || Ny > 1)   // v0.31: with depth a big piece is laid in small ones, or its picture bends
			{
				for (int32 j = 0; j < Ny; ++j) for (int32 i = 0; i < Nx; ++i)
				{
					const float Xa = FMath::Lerp(X0, X1, float(i) / Nx), Xb = FMath::Lerp(X0, X1, float(i + 1) / Nx), Ya = FMath::Lerp(Y0, Y1, float(j) / Ny), Yb = FMath::Lerp(Y0, Y1, float(j + 1) / Ny);
					Ground(Out, Xa, Ya, Xb, Yb, FVector2D(FMath::Lerp(U0.X, U1.X, double(i) / Nx), FMath::Lerp(U1.Y, U0.Y, double(j + 1) / Ny)), FVector2D(FMath::Lerp(U0.X, U1.X, double(i + 1) / Nx), FMath::Lerp(U1.Y, U0.Y, double(j) / Ny)), Col);
				}
				return;
			}
			const FVector2D A = S(FVector2D(X0, Y1)), B = S(FVector2D(X1, Y1)), Cc = S(FVector2D(X1, Y0)), D = S(FVector2D(X0, Y0));
			if (FMath::Max3(A.X, B.X, FMath::Max(Cc.X, D.X)) < 0 || FMath::Min3(A.X, B.X, FMath::Min(Cc.X, D.X)) > SW || FMath::Max3(A.Y, B.Y, FMath::Max(Cc.Y, D.Y)) < 0 || FMath::Min3(A.Y, B.Y, FMath::Min(Cc.Y, D.Y)) > SH) return;
			FCanvasUVTri T; T.V0_Pos = A; T.V1_Pos = B; T.V2_Pos = Cc; T.V0_UV = U0; T.V1_UV = FVector2D(U1.X, U0.Y); T.V2_UV = U1; T.V0_Color = T.V1_Color = T.V2_Color = Col; Out.Add(T);
			T.V1_Pos = Cc; T.V2_Pos = D; T.V1_UV = U1; T.V2_UV = FVector2D(U0.X, U1.Y); Out.Add(T);
		}
		// the rectangle filled with a wrapping texture of Mx x My metres
		void Lay(TArray<FCanvasUVTri>& Out, float X0, float Y0, float X1, float Y1, float Mx, float My, const FLinearColor& Col) const
		{ Ground(Out, X0, Y0, X1, Y1, FVector2D(X0 / Mx, -Y1 / My), FVector2D(X1 / Mx, -Y0 / My), Col); }
		void Flush(TArray<FCanvasUVTri>& Tris, UTexture2D* T) const
		{
			if (!Tris.Num()) return;
			const FTexture* R = T ? static_cast<const FTexture*>(T->GetResource()) : static_cast<const FTexture*>(GWhiteTexture);
			if (R) { FCanvasTriangleItem I(Tris, R); I.BlendMode = SE_BLEND_Translucent; V.C->DrawItem(I); }
			Tris.Reset();
		}
		void Px(TArray<FCanvasUVTri>& Out, float X, float Y, float W, float H, const FLinearColor& Col) const
		{
			FCanvasUVTri T; T.V0_Pos = FVector2D(X, Y); T.V1_Pos = FVector2D(X + W, Y); T.V2_Pos = FVector2D(X + W, Y + H); T.V0_UV = T.V1_UV = T.V2_UV = FVector2D(0.5, 0.5); T.V0_Color = T.V1_Color = T.V2_Color = Col; Out.Add(T);
			T.V1_Pos = T.V2_Pos; T.V2_Pos = FVector2D(X, Y + H); Out.Add(T);
		}
	};
	// the puddles: where a pitch wears: both goalmouths, the middle, the touchlines, the corners
	struct FPuddle { float X, Y, Sc; int32 Shape; };
	const FPuddle Puddles[] = { { -43.6f, 6.4f, 0.9f, 0 }, { -44.2f, -12.2f, 0.75f, 1 }, { 43.4f, -5.6f, 0.95f, 2 }, { 44.f, 13.f, 0.7f, 3 }, { -2.6f, 4.4f, 0.8f, 4 }, { 5.f, -5.2f, 1.05f, 5 }, { -24.f, 24.f, 1.2f, 0 },
		{ 18.f, 28.5f, 0.85f, 1 }, { 34.f, 18.f, 0.6f, 5 }, { -35.f, -22.f, 1.1f, 2 }, { 27.f, -26.f, 1.f, 3 }, { -14.f, -30.f, 0.7f, 4 }, { 14.f, 12.f, 0.5f, 1 }, { -28.f, 3.f, 0.6f, 5 }, { 50.f, -31.f, 0.7f, 4 }, { -50.5f, 31.f, 0.75f, 3 } };   // v0.19.5: none in a six-yard box, sizes further apart
	constexpr float PudW = 5.f, PudH = 3.f;
	const FPuddle* InPuddle(const FVector2D& G) { for (const FPuddle& P : Puddles) if (FMath::Square((G.X - P.X) / (PudW * 0.40f * P.Sc)) + FMath::Square((G.Y - P.Y) / (PudH * 0.36f * P.Sc)) < 1.f) return &P; return nullptr; }

	struct FPrint { FVector2D G; float T; };
	TArray<FPrint> Prints; int32 PrintAt = 0; TArray<FVector2D> LastFeet;

	void Rings(const FPen& P, TArray<FCanvasUVTri>& Out, const FVector2D& S, float Age, float Big, const FLinearColor& Col)
	{
		// a ring of hard pixels, flat on the ground: three sizes
		const float Rx = FMath::RoundToFloat((2.f + 7.f * Age) * Big), Ry = FMath::RoundToFloat((1.f + 3.2f * Age) * Big), Q = P.Q;
		const FVector2D O(FMath::RoundToFloat(S.X), FMath::RoundToFloat(S.Y));
		P.Px(Out, O.X - FMath::RoundToFloat(Rx * 0.5f) * Q, O.Y - Ry * Q, Rx * Q, Q, Col); P.Px(Out, O.X - FMath::RoundToFloat(Rx * 0.5f) * Q, O.Y + Ry * Q, Rx * Q, Q, Col);
		P.Px(Out, O.X - Rx * Q, O.Y - FMath::RoundToFloat(Ry * 0.4f) * Q, Q, FMath::Max(1.f, FMath::RoundToFloat(Ry * 0.9f)) * Q, Col); P.Px(Out, O.X + Rx * Q, O.Y - FMath::RoundToFloat(Ry * 0.4f) * Q, Q, FMath::Max(1.f, FMath::RoundToFloat(Ry * 0.9f)) * Q, Col);
	}
	// distant lightning: every half minute or so, two weak pulses (never more than two in a second)
	float Flash(float T)
	{
		const int32 I = FMath::FloorToInt(T / 13.f); if (Hash(I, 0, 2201) % 5u > 1u) return 0.f;
		const float A = T - I * 13.f - 2.f - (Hash(I, 1, 2201) % 80u) * 0.1f;
		return A < 0.f || A > 0.9f ? 0.f : A < 0.10f ? 1.f : A < 0.5f ? 0.f : A < 0.6f ? 0.6f : 0.6f * (0.9f - A) / 0.3f;
	}
	// ---------------------------------------------------------------- v0.26 weather26: air with something in it
	// The owner (21 Dec 2026): "you can definitely use the volumetric lighting, rain and fog and environment assets". The sheets are made
	// from them (Tools/ue/make_weather26.py > PakData/fx26, inside the pak only): banks of fog that roll over the pitch, the
	// floodlights' and the low sun's beams with the haze drifting through them, curtains of rain, blown snow, leaves. Without the
	// sheets, or with -pfnoweather26, the weather is v0.25's.
	enum { TBanks, THaze, TWisps, TLeaves, TGlow, TNum };
	UTexture2D* Tex26(int32 i)
	{
		static UTexture2D* T[TNum] = {}; static bool bTried = false;
		if (!bTried)
		{
			bTried = true; static const TCHAR* Nm[TNum] = { TEXT("banks"), TEXT("haze"), TEXT("wisps"), TEXT("leaves"), TEXT("glow") };
			for (int32 k = 0; k < TNum; ++k)
			{
				const FString Rel = FString::Printf(TEXT("PakData/fx26/%s.png"), Nm[k]); int32 W = 0, H = 0; if (!PF::ImageSize(Rel, W, H)) continue;
				if ((T[k] = PF::LoadTexture(Rel)) != nullptr) { T[k]->AddressX = T[k]->AddressY = TA_Wrap; T[k]->UpdateResource(); T[k]->AddToRoot(); }
			}
			UE_LOG(LogPF, Display, TEXT("PF weather26: sheets %d%d%d%d"), T[0] ? 1 : 0, T[1] ? 1 : 0, T[2] ? 1 : 0, T[3] ? 1 : 0);
		}
		return T[i];
	}
	bool On26() { static const bool b = PF::Ship(TEXT("weather26")) && Tex26(TBanks) && Tex26(THaze) && Tex26(TWisps) && Tex26(TLeaves) && Tex26(TGlow); return b; }

	struct FAir
	{
		const FPen& P; const FVector2D Cam; const float T; TArray<FCanvasUVTri> Tr;
		FAir(const FPen& In, float Time) : P(In), Cam(In.V.TL * In.V.Zoom), T(Time) {}
		FVector2D At(float X, float Y, float Z) const { return (P.V.Pv->ToAtlas(FVector(X, Y, Z)) - P.V.TL) * P.V.Zoom; }
		void Flush(UTexture2D* Tx, ESimpleElementBlendMode Bm) { if (Tr.Num() && Tx && Tx->GetResource()) { FCanvasTriangleItem I(Tr, Tx->GetResource()); I.BlendMode = Bm; P.V.C->DrawItem(I); } Tr.Reset(); }
		void Quad(const FVector2D (&S)[4], const FVector2D (&U)[4], const FLinearColor (&C)[4])
		{
			FCanvasUVTri A; A.V0_Pos = S[0]; A.V1_Pos = S[1]; A.V2_Pos = S[2]; A.V0_UV = U[0]; A.V1_UV = U[1]; A.V2_UV = U[2]; A.V0_Color = C[0]; A.V1_Color = C[1]; A.V2_Color = C[2]; Tr.Add(A);
			A.V1_Pos = S[2]; A.V2_Pos = S[3]; A.V1_UV = U[2]; A.V2_UV = U[3]; A.V1_Color = C[2]; A.V2_Color = C[3]; Tr.Add(A);
		}
		// a wrapping sheet over the view, thick at the top (far) and thin at the foot (near)
		void Sheet(UTexture2D* Tx, float Dx, float Dy, float Pix, float Tall, const FLinearColor& Col, float ATop, float ABot, float Y0 = 0.f, float Y1 = 1.f, float Par = 1.f)
		{
			const float Tw = Tx->GetSizeX() * Pix, Th = Tx->GetSizeY() * Pix * Tall, Ox = FMath::RoundToFloat((Cam.X * Par + Dx) / Pix) * Pix, Oy = FMath::RoundToFloat((Cam.Y * Par + Dy) / Pix) * Pix, A = P.SH * Y0, B = P.SH * Y1;
			const FVector2D S[4] = { { 0, A }, { P.SW, A }, { P.SW, B }, { 0, B } }; FVector2D U[4]; for (int32 i = 0; i < 4; ++i) U[i] = FVector2D((S[i].X + Ox) / Tw, (S[i].Y + Oy) / Th);
			FLinearColor C0 = Col, C1 = Col; C0.A *= ATop; C1.A *= ABot; const FLinearColor C[4] = { C0, C0, C1, C1 }; Quad(S, U, C);
		}
		// a bank of fog standing at a place on the grass, W metres wide
		void Bank(int32 Kind, float X, float Y, float W, const FLinearColor& Col)
		{
			const float Pix = FMath::Max(P.Q, FMath::RoundToFloat(W * 21.9f * P.V.Zoom / 304.f)), Pw = 320 * Pix, Ph = 160 * Pix; const FVector2D S0 = P.S(FVector2D(X, Y));
			const float L = FMath::RoundToFloat(S0.X - Pw * 0.5f), Tp = FMath::RoundToFloat(S0.Y - Ph * 0.85f); if (L > P.SW || L + Pw < 0 || Tp > P.SH || Tp + Ph < 0) return;
			const FVector2D S[4] = { { L, Tp }, { L + Pw, Tp }, { L + Pw, Tp + Ph }, { L, Tp + Ph } }; const float U0 = (Kind & 1) * 0.5f, V0 = (Kind >> 1 & 3) * 0.25f; const bool bF = (Kind & 8) != 0;
			const float Ua = bF ? U0 + 0.5f : U0, Ub = bF ? U0 : U0 + 0.5f; const FVector2D U[4] = { { Ua, V0 }, { Ub, V0 }, { Ub, V0 + 0.25f }, { Ua, V0 + 0.25f } }; const FLinearColor C[4] = { Col, Col, Col, Col }; Quad(S, U, C);
		}
		// a beam from A to B (screen), Wa and Wb wide: bright in its middle, gone at its edges, and the haze moves through it
		void Beam(const FVector2D& A, const FVector2D& B, float Wa, float Wb, const FLinearColor& Col, float A0, float A1, float Drift)
		{
			const FVector2D D = (B - A).GetSafeNormal(), N(-D.Y, D.X); const float Pix = P.Q * 3.f, Tw = 512 * Pix; constexpr int32 Nu = 6, Nt = 4; static const float Pr[Nu + 1] = { 0.f, 0.36f, 0.82f, 1.f, 0.82f, 0.36f, 0.f };
			FVector2D S[Nt + 1][Nu + 1]; FLinearColor C[Nt + 1][Nu + 1];
			for (int32 t = 0; t <= Nt; ++t) for (int32 u = 0; u <= Nu; ++u)
			{
				const float F = float(t) / Nt; S[t][u] = FMath::Lerp(A, B, F) + N * (FMath::Lerp(Wa, Wb, F) * (float(u) / Nu - 0.5f)); const float K = Col.A * Pr[u] * FMath::Lerp(A0, A1, F) * (t == Nt ? 0.f : 1.f); C[t][u] = FLinearColor(Col.R * K, Col.G * K, Col.B * K, 1.f);   // (added light: the alpha does not count)
			}
			auto Uv = [&](const FVector2D& X) { return FVector2D((X.X + Cam.X + Drift) / Tw, (X.Y + Cam.Y - Drift * 0.4f) / Tw); };
			for (int32 t = 0; t < Nt; ++t) for (int32 u = 0; u < Nu; ++u) { const FVector2D Sq[4] = { S[t][u], S[t][u + 1], S[t + 1][u + 1], S[t + 1][u] }, U[4] = { Uv(Sq[0]), Uv(Sq[1]), Uv(Sq[2]), Uv(Sq[3]) }; const FLinearColor Cq[4] = { C[t][u], C[t][u + 1], C[t + 1][u + 1], C[t + 1][u] }; Quad(Sq, U, Cq); }
		}
	};
	// the lamps over the far side and what each lights: apex, then a spot on the grass
	void Beams26(FAir& A, int32 Weather, bool bNight, bool bSunset)
	{
		const float M = A.P.V.Zoom * 21.9f, T = A.T;   // screen pixels a metre
		if (bNight)
		{
			static const float Lm[8][5] = { { -70, 56, 34, -34, 6 }, { -70, 56, 34, -14, -14 }, { -26, 54, 31, -22, -4 }, { -26, 54, 31, 6, -20 }, { 26, 54, 31, 20, -2 }, { 26, 54, 31, -6, -18 }, { 70, 56, 34, 36, 4 }, { 70, 56, 34, 16, -16 } };
			const float K = Weather == 3 ? 0.15f : Weather == 1 ? 0.10f : Weather == 2 ? 0.08f : 0.055f;
			for (int32 i = 0; i < 8; ++i) A.Beam(A.At(Lm[i][0], Lm[i][1], Lm[i][2]), A.At(Lm[i][3], Lm[i][4], 0.f), 3.f * M, 17.f * M, Hx(Weather == 1 ? 0xC8DCFF : 0xE6EEFF, K * (0.9f + 0.1f * FMath::Sin(T * 0.23f + i * 1.9f))), 1.f, 0.42f, T * (18.f + 3.f * (i & 1)));
			A.Flush(Tex26(TGlow), SE_BLEND_Additive);
		}
		else if (bSunset && Weather != 1 && Weather != 4)
		{
			// the low sun between the roofs: long shafts from the upper left, each coming and going in its own time
			for (int32 i = 0; i < 7; ++i)
			{
				const float X = -64.f + i * 19.f + 5.f * FMath::Sin(i * 2.3f), Al = 0.5f + 0.5f * FMath::Sin(T * 0.11f + i * 2.1f); if (Al < 0.08f) continue;
				A.Beam(A.At(X - 26.f, 46.f, 22.f), A.At(X + 24.f, -30.f, 0.f), 4.f * M, (7.f + (i % 3) * 3.f) * M, Hx(0xFFC27A, (Weather == 3 ? 0.22f : 0.15f) * Al), 1.f, 0.5f, T * 14.f);
			}
			A.Flush(Tex26(TGlow), SE_BLEND_Additive);
		}
	}
	void Leaves26(FAir& A, int32 Num, bool bNight)
	{
		UTexture2D* Tx = Tex26(TLeaves); const float Q = A.P.Q; TArray<FCanvasUVTri> Sh; const FLinearColor Lc = bNight ? FLinearColor(0.7f, 0.75f, 0.9f, 1.f) : FLinearColor::White;
		for (int32 i = 0; i < Num; ++i)
		{
			const uint32 H = Hash(i, 0, 2601); const float Sp = 2.6f + (H & 255) / 255.f * 2.2f, L = 150.f, U = A.T * Sp + (H >> 8) % 1500 * 0.1f; const int32 Lap = FMath::FloorToInt(U / L); const uint32 H2 = Hash(i, Lap, 2602);
			const float X = U - Lap * L - 75.f, Y = -34.f + (H2 % 700) * 0.1f + 1.4f * FMath::Sin(A.T * 0.7f + i), Z = 0.25f + 1.7f * FMath::Square(FMath::Sin(A.T * (0.5f + (i % 5) * 0.07f) + i * 1.7f)); const FVector2D G = A.At(X, Y, 0.f), S0 = A.At(X, Y, Z);
			if (S0.X < -40 || S0.X > A.P.SW + 40 || G.Y < -40 || S0.Y > A.P.SH + 40) continue;
			const int32 Fr = int32(A.T * (5.f + i % 3) + i) & 7, Cc = H % 3; const float Wq = 16 * Q, X0 = FMath::RoundToFloat(S0.X - Wq * 0.5f), Y0 = FMath::RoundToFloat(S0.Y - Wq * 0.5f);
			A.P.Px(Sh, FMath::RoundToFloat(G.X) - 3 * Q, FMath::RoundToFloat(G.Y), 6 * Q, 2 * Q, Hx(0x04120A, 0.28f));
			const FVector2D S[4] = { { X0, Y0 }, { X0 + Wq, Y0 }, { X0 + Wq, Y0 + Wq }, { X0, Y0 + Wq } }, Uv[4] = { { Fr / 8.f, Cc / 3.f }, { (Fr + 1) / 8.f, Cc / 3.f }, { (Fr + 1) / 8.f, (Cc + 1) / 3.f }, { Fr / 8.f, (Cc + 1) / 3.f } }; const FLinearColor C[4] = { Lc, Lc, Lc, Lc }; A.Quad(S, Uv, C);
		}
		A.P.Flush(Sh, nullptr); A.Flush(Tx, SE_BLEND_Translucent);
	}
	// what hangs in the air over everybody (after the near side, before the marks and the HUD)
	void Air26(const FPen& P, int32 Weather, const FString& Stage, float T)
	{
		const bool bNight = Stage.StartsWith(TEXT("Floodlit")), bSunset = Stage == TEXT("Sunset"); FAir A(P, T); const FLinearColor Fog = bNight ? Hx(0xAEBBD6, 1.f) : bSunset ? Hx(0xE8D8C8, 1.f) : Hx(0xE2E9F0, 1.f);
		if (Weather == 3)
		{
			// the haze in two depths, then banks that roll across, thick on the far side, thin where the play is nearest the camera
			A.Sheet(Tex26(THaze), T * 16.f, 0.f, P.Q * 3.f, 0.62f, Fog, 0.62f, 0.16f); A.Sheet(Tex26(THaze), -T * 25.f + 700.f, 300.f, P.Q * 4.f, 0.5f, Fog, 0.38f, 0.10f, 0.f, 1.f, 1.15f); A.Flush(Tex26(THaze), SE_BLEND_Translucent);
			for (int32 i = 0; i < 16; ++i)
			{
				const uint32 H = Hash(i, 3, 2611); const float Y = 35.f - i * 4.4f, Sp = 0.8f + (H & 127) / 127.f * 0.9f, X = FMath::Fmod(i * 47.f + T * Sp, 170.f) - 85.f, Sy = P.S(FVector2D(X, Y)).Y / P.SH;
				FLinearColor C = Fog; C.A = FMath::GetMappedRangeValueClamped(FVector2f(0.f, 1.f), FVector2f(0.62f, 0.20f), Sy) * (0.8f + 0.2f * FMath::Sin(T * 0.3f + i)) * FMath::Clamp((85.f - FMath::Abs(X)) / 12.f, 0.f, 1.f); A.Bank(int32(H >> 9) & 15, X, Y, 24.f + (H >> 14) % 14, C);
			}
			A.Flush(Tex26(TBanks), SE_BLEND_Translucent);
		}
		else if (Weather == 1)
		{
			// the rain comes in curtains, and stands as a mist over the grass
			A.Sheet(Tex26(THaze), T * 150.f, -T * 620.f, P.Q * 3.f, 2.6f, Hx(0xC2D2E6, 1.f), bNight ? 0.20f : 0.17f, bNight ? 0.15f : 0.12f); A.Flush(Tex26(THaze), SE_BLEND_Translucent);
			A.Sheet(Tex26(TWisps), T * 46.f, 0.f, P.Q * 3.f, 0.55f, Hx(0xB6C6DA, 1.f), 0.24f, 0.07f); A.Flush(Tex26(TWisps), SE_BLEND_Translucent);
		}
		else if (Weather == 2) { A.Sheet(Tex26(TWisps), -T * 110.f, 0.f, P.Q * 3.f, 0.45f, Hx(0xF2F7FF, 1.f), 0.22f, 0.12f); A.Flush(Tex26(TWisps), SE_BLEND_Translucent); }
		else if (!(P.V.bBoard && PF::Ship(TEXT("sharp33")))) Leaves26(A, Weather == 4 ? 26 : bSunset ? 22 : 9, bNight);
		if (!(P.V.bBoard && PF::Ship(TEXT("sharp33")))) Beams26(A, Weather, bNight, bSunset);   // v0.33: from far up they were leaves as big as heads, and a haze over the men
	}
}

namespace PFWeather19
{
	bool On() { static const bool b = PF::Ship(TEXT("weather19")); return b; }

	// its cost on the game thread, both passes together, logged every 600 frames like the stadium's layers
	struct FCost
	{
		const double T0 = FPlatformTime::Seconds(); const bool bLast;
		explicit FCost(bool bIn) : bLast(bIn) {}
		~FCost()
		{
			static double Acc = 0.0; static int32 Frames = 0;
			Acc += FPlatformTime::Seconds() - T0;
			if (bLast && ++Frames == 600) { UE_LOG(LogPF, Log, TEXT("PF weather19: %.3f ms a frame"), Acc * 1000.0 / Frames); Acc = 0.0; Frames = 0; }
		}
	};

	void Under(const FView& V)
	{
		const FCost Cost(false);
		if (!V.C || !V.Pv) return;
		const FPen P(V); const float T = V.Time; const bool bNight = V.Stage.StartsWith(TEXT("Floodlit")), bSunset = V.Stage == TEXT("Sunset");
		TArray<FCanvasUVTri> Tr;
		if (V.Weather == 0 || V.Weather == 4)
		{
			if (V.bBoard) return;   // v0.29: that ground has its own
			// clouds crossing: two shadows on a clear day, a wide dull one when it is overcast. None under the floodlights
			if (!bNight)
			{
				const float Sp = V.Weather == 4 ? 1.6f : 2.2f;
				for (int32 k = 0; k < 2; ++k)
				{
					const float Cx = FMath::Fmod(T * Sp + k * 118.f + 60.f, 236.f) - 118.f, Cy = (k ? -13.f : 15.f) + 6.f * FMath::Sin(k * 2.f + FMath::FloorToFloat((T * Sp + k * 118.f + 60.f) / 236.f) * 1.7f);
					// 16 texels a metre, moved by whole texels so its dither holds still on the grass
					const float Sx = FMath::RoundToFloat(Cx * 16.f) / 16.f, Sy = FMath::RoundToFloat(Cy * 12.f) / 12.f;
					P.Ground(Tr, Sx - 32.f, Sy - 13.f, Sx + 32.f, Sy + 13.f, FVector2D(0, 0), FVector2D(1, 1), FLinearColor(1, 1, 1, V.Weather == 4 ? 0.2f : bSunset ? 0.22f : 0.30f));
				}
				P.Flush(Tr, CloudTex());
			}
			return;
		}
		if (V.Weather == 3) { P.Box(0, 0, P.SW, P.SH, Hx(0x9FB0C0, 0.10f)); return; }
		if (V.Weather == 2)
		{
			P.Box(0, 0, P.SW, P.SH, Hx(0xBCD0E4, 0.12f));
			const FLinearColor A(1, 1, 1, bNight ? 0.62f : 0.78f), Ap(1, 1, 1, bNight ? 0.66f : 0.80f);   // (v0.19.5: thick enough to be snow; was 0.44)
			// deep round the pitch, thin on it
			for (const FVector4f& R : { FVector4f(-60.f, 34.5f, 60.f, 37.f), FVector4f(-60.f, -39.f, 60.f, -34.5f), FVector4f(-60.f, -34.5f, -53.f, 34.5f), FVector4f(53.f, -34.5f, 60.f, 34.5f) }) P.Lay(Tr, R.X, R.Y, R.Z, R.W, 32.f, 16.f, A);
			P.Flush(Tr, LieTex(1));
			if (FParse::Param(FCommandLine::Get(), TEXT("pfsnow32")))   // v0.32: a second fall of another size over it, so the same patch does not come round every 32 m
			{ for (const FVector4f& R : { FVector4f(-60.f, 34.5f, 60.f, 37.f), FVector4f(-60.f, -39.f, 60.f, -34.5f), FVector4f(-60.f, -34.5f, -53.f, 34.5f), FVector4f(53.f, -34.5f, 60.f, 34.5f) }) P.Lay(Tr, R.X, R.Y, R.Z, R.W, 53.f, 23.f, FLinearColor(1, 1, 1, A.A * 0.6f)); P.Flush(Tr, LieTex(1)); }
			static const bool bDrift = PF::Ship(TEXT("drift20"));
			if (bDrift) { P.Ground(Tr, -53.f, -34.5f, 53.f, 34.5f, FVector2D(0, 0), FVector2D(1, 1), FLinearColor(1, 1, 1, bNight ? 0.82f : 0.94f)); P.Flush(Tr, DriftTex()); }
			else { P.Lay(Tr, -53.f, -34.5f, 53.f, 34.5f, 32.f, 16.f, Ap); P.Flush(Tr, LieTex(0)); }
			// v0.19.5: the ground staff have swept the lines (they were lost under the drifts): a strip of grass, the line on it
			for (int32 Ps = 0; Ps < 2; ++Ps)
			{
				const float Hw = Ps ? 0.07f : FParse::Param(FCommandLine::Get(), TEXT("pfsnow32")) ? 0.20f : 0.34f; const FLinearColor Lc = Ps ? Hx(0xF2F6FA, bNight ? 0.75f : 0.92f) : Hx(0x2E6B24, bNight ? 0.5f : 0.62f);
				auto Ln = [&](float X0, float Y0, float X1, float Y1) { P.Ground(Tr, FMath::Min(X0, X1) - Hw, FMath::Min(Y0, Y1) - Hw, FMath::Max(X0, X1) + Hw, FMath::Max(Y0, Y1) + Hw, FVector2D(0.5, 0.5), FVector2D(0.5, 0.5), Lc); };
				// (in pieces of 5 m: a piece off the screen is left out)
				auto Run = [&](float X0, float Y0, float X1, float Y1) { const int32 N = FMath::Max(1, FMath::CeilToInt(FMath::Max(FMath::Abs(X1 - X0), FMath::Abs(Y1 - Y0)) / 5.f)); for (int32 k = 0; k < N; ++k) { const float A0 = float(k) / N, A1 = float(k + 1) / N; const bool bX = FMath::Abs(X1 - X0) > FMath::Abs(Y1 - Y0); const float T0 = k ? Hw : 0.f; Ln(FMath::Lerp(X0, X1, A0) + (bX ? 2 * T0 : 0.f), FMath::Lerp(Y0, Y1, A0) + (bX ? 0.f : 2 * T0), FMath::Lerp(X0, X1, A1), FMath::Lerp(Y0, Y1, A1)); } };
				Run(-52.5f, 34.f, 52.5f, 34.f); Run(-52.5f, -34.f, 52.5f, -34.f); Run(-52.5f, -34.f, -52.5f, 34.f); Run(52.5f, -34.f, 52.5f, 34.f); Run(0.f, -34.f, 0.f, 34.f);
				for (const float Sd : { -1.f, 1.f })
				{
					Run(FMath::Min(Sd * 36.f, Sd * 52.5f), 20.16f, FMath::Max(Sd * 36.f, Sd * 52.5f), 20.16f); Run(FMath::Min(Sd * 36.f, Sd * 52.5f), -20.16f, FMath::Max(Sd * 36.f, Sd * 52.5f), -20.16f); Run(Sd * 36.f, -20.16f, Sd * 36.f, 20.16f);
					Run(FMath::Min(Sd * 47.f, Sd * 52.5f), 9.16f, FMath::Max(Sd * 47.f, Sd * 52.5f), 9.16f); Run(FMath::Min(Sd * 47.f, Sd * 52.5f), -9.16f, FMath::Max(Sd * 47.f, Sd * 52.5f), -9.16f); Run(Sd * 47.f, -9.16f, Sd * 47.f, 9.16f);
				}
				auto Arc = [&](float Cx, float A0, float A1, int32 N)
				{
					for (int32 k = 0; k < N; ++k)
					{
						const float a = FMath::Lerp(A0, A1, float(k) / N), b = FMath::Lerp(A0, A1, float(k + 1) / N), Ri = 9.15f - Hw, Ro = 9.15f + Hw;
						auto Pt = [&](float An, float R) { return P.S(FVector2D(Cx + R * FMath::Cos(An), R * FMath::Sin(An))); };
						FCanvasUVTri T3; T3.V0_UV = T3.V1_UV = T3.V2_UV = FVector2D(0.5, 0.5); T3.V0_Color = T3.V1_Color = T3.V2_Color = Lc;
						T3.V0_Pos = Pt(a, Ri); T3.V1_Pos = Pt(a, Ro); T3.V2_Pos = Pt(b, Ro); Tr.Add(T3); T3.V1_Pos = Pt(b, Ro); T3.V2_Pos = Pt(b, Ri); Tr.Add(T3);
					}
				};
				Arc(0.f, 0.f, 2.f * PI, 48); { const float Ha = FMath::Acos(5.5f / 9.15f); Arc(41.5f, PI - Ha, PI + Ha, 14); Arc(-41.5f, -Ha, Ha, 14); }
				P.Flush(Tr, nullptr);
			}
			// the prints of everybody on it
			if (Prints.Num() < 900) Prints.SetNumZeroed(900);
			if (LastFeet.Num() != V.Feet.Num()) LastFeet = V.Feet;
			for (int32 i = 0; i < V.Feet.Num(); ++i)
			{
				const FVector2D D = V.Feet[i] - LastFeet[i]; const float L = D.Size();
				if (L > 8.f) { LastFeet[i] = V.Feet[i]; continue; }
				if (L < 0.85f) continue;
				const FVector2D Sd = FVector2D(-D.Y, D.X) / L * ((PrintAt & 1) ? 0.14f : -0.14f);
				Prints[PrintAt % Prints.Num()] = { V.Feet[i] + Sd, T }; ++PrintAt; LastFeet[i] = V.Feet[i];
			}
			for (const FPrint& Pr : Prints)
			{
				if (Pr.T <= 0.f || Pr.T > T) continue;
				const FVector2D S = P.S(Pr.G); if (S.X < 0 || S.Y < 0 || S.X > P.SW || S.Y > P.SH) continue;
				const float X = FMath::RoundToFloat(S.X), Y = FMath::RoundToFloat(S.Y);
				P.Px(Tr, X - 2 * P.Q, Y - P.Q, 4 * P.Q, 2 * P.Q, Hx(0x2C5A2A, 0.6f)); P.Px(Tr, X - 2 * P.Q, Y + P.Q, 4 * P.Q, P.Q, Hx(0xF4F8FF, 0.6f));
			}
			P.Flush(Tr, nullptr);
			// the ball rolls the snow off where it lies: dark grass round it, so it always shows
			{
				const FVector2D S = P.S(FVector2D(V.Ball.X, V.Ball.Y)); const float X = FMath::RoundToFloat(S.X), Y = FMath::RoundToFloat(S.Y), Q = P.Q; static const int32 Hw[9] = { 6, 10, 12, 13, 13, 13, 12, 10, 6 };
				for (int32 k = 0; k < 9; ++k) P.Px(Tr, X - Hw[k] * Q, Y + (k - 6) * 2 * Q, 2 * Hw[k] * Q, 2 * Q, Hx(0x1E4A1C, 0.5f));
				P.Flush(Tr, nullptr);
			}
			return;
		}
		// ---- rain: the light goes, the far-off lightning comes through under everybody, so they stand out against it
		P.Box(0, 0, P.SW, P.SH, Hx(0x0C1A30, 0.20f));
		if (const float F = Flash(T)) P.Box(0, 0, P.SW, P.SH, Hx(0xB4C8F0, 0.16f * F));
		for (const FPuddle& D : Puddles)
			P.Ground(Tr, D.X - PudW * 0.5f * D.Sc, D.Y - PudH * 0.5f * D.Sc, D.X + PudW * 0.5f * D.Sc, D.Y + PudH * 0.5f * D.Sc, FVector2D(D.Shape / 6.f, 0), FVector2D((D.Shape + 1) / 6.f, 1), bNight ? FLinearColor(0.72f, 0.8f, 1.f, 0.8f) : FLinearColor(1, 1, 1, 0.78f));
		P.Flush(Tr, PuddleTex());
		// the water goes dark under a man in it, and rings run out from his boots
		for (int32 i = 0; i < V.Feet.Num(); ++i)
		{
			if (!InPuddle(V.Feet[i])) continue;
			const FVector2D S = P.S(V.Feet[i]); const float X = FMath::RoundToFloat(S.X), Y = FMath::RoundToFloat(S.Y), Q = P.Q;
			static const int32 Hw[12] = { 5, 6, 6, 7, 7, 8, 8, 8, 7, 6, 4, 3 };
			for (int32 k = 0; k < 12; ++k) { if (!InPuddle(V.Feet[i] - FVector2D(0, k * 0.09f))) break; const float Wb = ((k + int32(T * 7.f)) % 3 == 0) ? 1.f : 0.f; P.Px(Tr, X - (Hw[k] - Wb) * Q, Y + k * 2 * Q, 2 * Hw[k] * Q, 2 * Q, Hx(0x16262C, 0.62f)); }
			for (int32 r = 0; r < 2; ++r) { const float A = FMath::Frac(T * 1.6f + r * 0.5f + i * 0.13f); Rings(P, Tr, S, A * 1.6f, 1.3f, Hx(0xDCEAF4, 0.7f * (1.f - A))); }
		}
		// the wet sheen: short bright dashes lying along the grass, coming and going as the light moves over them
		{
			static UTexture2D* Wet = nullptr;
			if (!Wet)
			{
				const int32 W = 512, H = 256; TArray<FColor> Pw; Pw.Init(Clear, W * H);
				for (int32 i = 0; i < 2600; ++i) { const uint32 Hh = Hash(i, 0, 2191); const int32 X = Hh % W, Y = (Hh >> 9) % H, L = 3 + int32((Hh >> 20) % 7u); if (Value(X, Y, 64, W, H, 2192) < 0.45f) continue; for (int32 k = 0; k < L; ++k) Pw[Y * W + (X + k) % W] = FColor(198, 216, 232, uint8(k == 0 || k == L - 1 ? 110 : 220)); }
				Wet = Make(W, H, Pw);
			}
			for (int32 k = 0; k < 2; ++k) { P.Lay(Tr, -59.f, -38.f, 59.f, 36.8f, k ? 13.f : 16.f, k ? -9.f : 10.f, FLinearColor(1, 1, 1, (bNight ? 0.26f : 0.18f) * (0.6f + 0.4f * FMath::Sin(T * 0.9f + k * PI)))); P.Flush(Tr, Wet); }
		}
		// drops landing: one to a square of grass at a time, each with its own clock; in a puddle a ring, on grass a little crown
		const FVector2D G0 = V.Pv->AtlasToGround(V.TL), G1 = V.Pv->AtlasToGround(V.TL + FVector2D(P.SW, 0) / V.Zoom), G2 = V.Pv->AtlasToGround(V.TL + FVector2D(0, P.SH) / V.Zoom), G3 = V.Pv->AtlasToGround(V.TL + FVector2D(P.SW, P.SH) / V.Zoom);
		const float Cell = FMath::Max(1.1f, 1.1f * 3.f / FMath::Max(0.8f, V.Zoom));
		const int32 X0 = FMath::FloorToInt(FMath::Max(-59.5, FMath::Min(FMath::Min(G0.X, G1.X), FMath::Min(G2.X, G3.X))) / Cell), X1 = FMath::CeilToInt(FMath::Min(59.5, FMath::Max(FMath::Max(G0.X, G1.X), FMath::Max(G2.X, G3.X))) / Cell);
		const int32 Y0 = FMath::FloorToInt(FMath::Max(-38.5, FMath::Min(FMath::Min(G0.Y, G1.Y), FMath::Min(G2.Y, G3.Y))) / Cell), Y1 = FMath::CeilToInt(FMath::Min(37.0, FMath::Max(FMath::Max(G0.Y, G1.Y), FMath::Max(G2.Y, G3.Y))) / Cell);
		const FLinearColor Cr = Hx(0xE4EEF8, 0.62f), Cd = Hx(0xB8CCDC, 0.45f);
		for (int32 j = Y0; j < Y1; ++j) for (int32 i = X0; i < X1; ++i)
		{
			const uint32 H = Hash(i, j, 2211); const float Ph = T * 1.7f + (H & 255) / 255.f; const int32 Cy = FMath::FloorToInt(Ph); const float A = Ph - Cy;
			if (A > 0.36f) continue;
			const uint32 H2 = Hash(i, j, Cy); const FVector2D G((i + (H2 & 255) / 255.f) * Cell, (j + ((H2 >> 8) & 255) / 255.f) * Cell); const FVector2D S = P.S(G);
			if (S.X < -8 || S.Y < -8 || S.X > P.SW + 8 || S.Y > P.SH + 8) continue;
			const float X = FMath::RoundToFloat(S.X), Y = FMath::RoundToFloat(S.Y), Q = P.Q;
			if (InPuddle(G)) { Rings(P, Tr, S, A / 0.36f, 0.9f, Cr); continue; }
			if (A < 0.12f) P.Px(Tr, X, Y - 2 * Q, Q, 2 * Q, Cr);
			else if (A < 0.24f) { P.Px(Tr, X - 2 * Q, Y - 3 * Q, Q, Q, Cr); P.Px(Tr, X + 2 * Q, Y - 3 * Q, Q, Q, Cr); P.Px(Tr, X - Q, Y, 3 * Q, Q, Cd); }
			else { P.Px(Tr, X - 3 * Q, Y - 2 * Q, Q, Q, Cd); P.Px(Tr, X + 3 * Q, Y - 2 * Q, Q, Q, Cd); P.Px(Tr, X - 2 * Q, Y + Q, 5 * Q, Q, Cd); }
		}
		P.Flush(Tr, nullptr);
	}

	void Over(const FView& V)
	{
		const FCost Cost(true);
		if (!V.C || !V.Pv) return;
		const FPen P(V); const float T = V.Time; const bool bNight = V.Stage.StartsWith(TEXT("Floodlit"));
		const FVector2D Cam = V.TL * V.Zoom / P.Q;   // the view's place in weather pixels: near layers move a little faster than the grass
		if (V.Weather == 1)
		{
			static const float Fall[3] = { 300.f, 470.f, 700.f }, Par[3] = { 0.9f, 1.f, 1.2f }, Al[3] = { 0.34f, 0.46f, 0.56f };
			for (int32 k = 0; k < 3; ++k) { const float Y = FMath::Fmod(T * Fall[k], float(RN) * 5.f); P.Sheet(RainTex(k), FMath::Fmod(Cam.X * Par[k], double(RN)) - Y / 5.f, FMath::Fmod(Cam.Y * Par[k], double(RN)) - Y, P.Q, FLinearColor(1, 1, 1, Al[k] * (bNight ? 1.15f : 1.f))); }
		}
		else if (V.Weather == 2)
		{
			static const float Fall[3] = { 34.f, 58.f, 92.f }, Par[3] = { 0.9f, 1.f, 1.25f }, Al[3] = { 0.75f, 0.9f, 0.85f };
			for (int32 k = 0; k < 3; ++k) P.Sheet(SnowTex(k), FMath::Fmod(Cam.X * Par[k], double(RN)) - T * (9.f + 5.f * k) + (3.f + 2.f * k) * FMath::Sin(T * (0.9f + 0.2f * k) + k), FMath::Fmod(Cam.Y * Par[k], double(RN)) - T * Fall[k], P.Q, FLinearColor(1, 1, 1, Al[k]));
		}
		else if (V.Weather == 3 && !On26())
		{
			// two banks going different ways, thicker up the screen (farther off); the lower third keeps only the thin one
			UTexture2D* F = FogTex(); const float Pix = P.Q * 2.f; const FLinearColor Cc = bNight ? FLinearColor(0.62f, 0.68f, 0.82f, 1.f) : FLinearColor::White;
			static const float Dn[6] = { 0.62f, 0.5f, 0.38f, 0.28f, 0.2f, 0.16f };
			for (int32 b = 0; b < 6; ++b)
			{
				FLinearColor A = Cc; A.A = Dn[b]; P.Sheet(F, Cam.X * 0.5f * 0.9f + T * 9.f, Cam.Y * 0.5f, Pix, A, b / 6.f, (b + 1) / 6.f);
				A.A = Dn[b] * 0.55f; P.Sheet(F, Cam.X * 0.5f * 1.15f - T * 14.f + 377.f, Cam.Y * 0.5f + 128.f, Pix, A, b / 6.f, (b + 1) / 6.f);
			}
		}
		else if (V.Weather == 4) P.Box(0, 0, P.SW, P.SH, Hx(0x16243C, 0.16f));   // the dull light the old overcast had, under the HUD now
		if (On26()) Air26(P, V.Weather, V.Stage, T);
	}
}
