// COUPE 98 v0.19 - what PFStadium3D.cpp's Build lends to the other ground files (PFGrounds19.cpp, PFCity19.cpp): a stand's
// frame and rows, the painter of material tiles, and the modelling tools (walls, floors, boxes, stands, roofs, boards).
#pragma once

#include "PFStadium3D.h"

namespace PFArt
{
	const TCHAR* Glyph57(TCHAR Ch);
	uint32 Hash(int32 X, int32 Y, int32 S);
	float N(int32 X, int32 Y, int32 S);
	float Bayer(int32 X, int32 Y);
	float Value(float X, float Y, int32 Cell, int32 PX, int32 PY, int32 S);
	FColor Ramp(const TArray<FColor>& Pal, float V, int32 X, int32 Y);
	FColor Scale(const FColor& C, float K);
	FColor Mix(const FColor& A, const FColor& B, float T);
	TArray<FColor> RampOf(const FColor& C, float Lo, float Hi, int32 Steps);
}

// a material tile being painted into the sheet
struct FPFPaint
{
	TArray<FColor>& Px; int32 SW; int32 X, Y, W, H;
	void Set(int32 x, int32 y, const FColor& C) { if (x < 0 || y < 0 || x >= W || y >= H) return; Px[(Y + y) * SW + X + x] = C; }
	FColor Get(int32 x, int32 y) const { x = ((x % W) + W) % W; y = ((y % H) + H) % H; return Px[(Y + y) * SW + X + x]; }
	void Fill(const FColor& C) { for (int32 y = 0; y < H; ++y) for (int32 x = 0; x < W; ++x) Set(x, y, C); }
	void Rect(int32 x0, int32 y0, int32 x1, int32 y1, const FColor& C) { for (int32 y = y0; y < y1; ++y) for (int32 x = x0; x < x1; ++x) Set(x, y, C); }
	// the 2-texel border: the tile wrapped round, so nearest samples at an edge stay inside the material
	void Pad()
	{
		for (int32 y = -2; y < H + 2; ++y)
			for (int32 x = -2; x < W + 2; ++x)
				if (x < 0 || y < 0 || x >= W || y >= H) Px[(Y + y) * SW + X + x] = Get(x, y);
	}
	// text in the 5x7 font, each font pixel Sx x Sy texels, with a drop shadow
	int32 TextWidth(const FString& S, int32 Sx) const { return S.Len() * 6 * Sx - Sx; }
	void Text(const FString& S, int32 x0, int32 y0, int32 Sx, int32 Sy, const FColor& Fg, const FColor& Sh, bool bShadow)
	{
		for (int32 Pass = bShadow ? 0 : 1; Pass < 2; ++Pass)
			for (int32 c = 0; c < S.Len(); ++c)
			{
				const TCHAR* G = PFArt::Glyph57(S[c]);
				if (!G) continue;
				for (int32 r = 0; r < 7; ++r)
					for (int32 k = 0; k < 5; ++k)
						if (G[r * 5 + k] == '1')
							Rect(x0 + (c * 6 + k) * Sx + (Pass == 0 ? 1 : 0), y0 + r * Sy + (Pass == 0 ? 1 : 0), x0 + (c * 6 + k + 1) * Sx + (Pass == 0 ? 1 : 0), y0 + (r + 1) * Sy + (Pass == 0 ? 1 : 0), Pass == 0 ? Sh : Fg);
			}
	}
};

// a stand's local frame: world = U * u + W * w + Z * z (w grows away from the pitch)
struct FPFFr
{
	FVector U, W;
	FVector At(const FVector& L) const { return U * L.X + W * L.Y + FVector(0, 0, L.Z); }
	FVector Dir(const FVector& L) const { return U * L.X + W * L.Y + FVector(0, 0, L.Z); }
};
struct FPFRow { float W = 0, D = 0.8f, Z = 0, Rise = 0.45f, Shade = 1.f; bool bFascia = false; };
struct FPFStand
{
	const FPFFr* F = nullptr; float U0 = 0, U1 = 0; bool bBack = false; TArray<FPFRow> Rows;
	TFunction<bool(int32, float)> NoSeat, DarkAt; TFunction<void(int32)> After; TFunction<uint8(int32, float)> Pick;
	float FlagRate = 0.f;
	// v0.19: how far row k runs (the mitred corners of a bowl); where the aisles are stays the whole stand's
	TFunction<FVector2f(int32)> RowU;
	int32 Ix = -1;             // 0 far, 1 near, 2 west, 3 east (-1: by its frame): flags, heat and the goal ripple
	bool bTerrace = false;     // standing terrace: steps and crush barriers, no seats, everybody on his feet
	float Fill = 1.f;          // how full (1: as today)
};

struct FPFStadKit
{
	enum { FitS = 1, FitT = 2, FlipS = 4, Unlit = 8, FlipT = 16 };
	FPFStadium3D& S; const FPFProjection& Pv; PF::FRng& Rng;
	bool bNight = false, bSunset = false;
	FVector V;
	FLinearColor &Tint; FLinearColor StandTint, TownTint, ConcourseTint;
	int32& Layer;
	const FPFFr *Far, *Near, *East, *West;

	TFunction<void(const FPFFr&, const FVector&, const FVector&, const FVector&, const TArray<FVector2D>&, const FVector&, int32, const FLinearColor&, float, int32)> TPoly_;
	TFunction<void(const FPFFr&, const FVector&, const FVector&, const FVector&, const FVector&, const FVector&, const FLinearColor&, float, int32)> Solid_;
	TFunction<void(const FVector&, int32, bool)> AddSprite;
	TFunction<void(const FPFFr&, float, float, float)> Boards;
	TFunction<void(const FPFStand&)> BuildStand;
	TFunction<void(const FPFStand&, float, float, float, float, const FVector&)> Gable;
	TFunction<void(float, float)> Pylon;
	TFunction<void(const FPFFr&, float, float, float, float)> RoofLamps;
	TFunction<void(float, float, const FLinearColor&)> Car;
	TFunction<void(const FPFFr&, float, float, float)> BigScreen;   // frame, centre u, w, the z of its foot

	static const FVector NToPitch, NOut, NUp, NUNeg, NUPos;
	static TArray<FVector2D> RectP(double s0, double s1, double t0, double t1) { return { FVector2D(s0, t0), FVector2D(s1, t0), FVector2D(s1, t1), FVector2D(s0, t1) }; }
	static FLinearColor Lin(int32 R, int32 G, int32 B) { return FLinearColor::FromSRGBColor(FColor(uint8(R), uint8(G), uint8(B))); }
	void TPoly(const FPFFr& F, const FVector& Base, const FVector& Sd, const FVector& Td, const TArray<FVector2D>& P, const FVector& N, int32 M, const FLinearColor& Mul = FLinearColor::White, float Shade = 1.f, int32 Fl = 0) { TPoly_(F, Base, Sd, Td, P, N, M, Mul, Shade, Fl); }
	void Solid(const FPFFr& F, const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& N, const FLinearColor& Col, float Shade = 1.f, int32 Fl = 0) { Solid_(F, A, B, C, D, N, Col, Shade, Fl); }
	// the same shapes as PFStadium3D.cpp's: a wall across u at w, a floor at z, an end wall at u, a box
	void VT(const FPFFr& F, float w, float u0, float u1, float z0, float z1, const FVector& N, int32 M, int32 Fl = 0, const FLinearColor& Mul = FLinearColor::White, float Shade = 1.f, bool bGlobalT = false)
	{
		if (bGlobalT) TPoly(F, FVector(0, w, 0), FVector(1, 0, 0), FVector(0, 0, -1), RectP(u0, u1, -z1, -z0), N, M, Mul, Shade, Fl);
		else TPoly(F, FVector(0, w, z1), FVector(1, 0, 0), FVector(0, 0, -1), RectP(u0, u1, 0, z1 - z0), N, M, Mul, Shade, Fl);
	}
	void HT(const FPFFr& F, float z, float u0, float u1, float w0, float w1, int32 M, int32 Fl = 0, const FLinearColor& Mul = FLinearColor::White, float Shade = 1.f, bool bGlobalT = false)
	{
		if (bGlobalT) TPoly(F, FVector(0, 0, z), FVector(1, 0, 0), FVector(0, 1, 0), RectP(u0, u1, w0, w1), NUp, M, Mul, Shade, Fl);
		else TPoly(F, FVector(0, w0, z), FVector(1, 0, 0), FVector(0, 1, 0), RectP(u0, u1, 0, w1 - w0), NUp, M, Mul, Shade, Fl);
	}
	void ET(const FPFFr& F, float u, float w0, float w1, float z0, float z1, const FVector& N, int32 M, int32 Fl = 0, const FLinearColor& Mul = FLinearColor::White, float Shade = 1.f)
	{ TPoly(F, FVector(u, 0, 0), FVector(0, 1, 0), FVector(0, 0, -1), RectP(w0, w1, -z1, -z0), N, M, Mul, Shade, Fl); }
	void Box(const FPFFr& F, float u0, float u1, float w0, float w1, float z0, float z1, int32 MFront, int32 MSide, int32 MTop, int32 FlF = 0, int32 FlS = 0, int32 FlT = 0, const FLinearColor& Mul = FLinearColor::White)
	{
		VT(F, w1, u0, u1, z0, z1, NOut, MSide, FlS, Mul); ET(F, u1, w0, w1, z0, z1, NUPos, MSide, FlS, Mul); ET(F, u0, w0, w1, z0, z1, NUNeg, MSide, FlS, Mul);
		VT(F, w0, u0, u1, z0, z1, NToPitch, MFront, FlF, Mul); HT(F, z1, u0, u1, w0, w1, MTop, FlT, Mul);
	}
	void Strip(float X0, float X1, float Y0, float Y1, const FLinearColor& C) { HT(*Far, 0.f, X0, X1, Y0, Y1, FPFStadium3D::MWhite, 0, C); }
	static void RowsFrom(TArray<FPFRow>& Out, float W0, float Z0, int32 N, float D, float Rise, float FirstRise)
	{ for (int32 k = 0; k < N; ++k) { FPFRow R; R.W = W0 + D * k; R.D = D; R.Z = Z0 + Rise * k; R.Rise = k == 0 ? FirstRise : Rise; Out.Add(R); } }
};
