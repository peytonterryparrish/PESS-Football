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
			const float V = 0.20f * Value(x * 0.5f, y, 64, W, H, 2141) + 0.26f * Value(x, y, 12, W, H, 2142) + 0.30f * Value(x, y, 4, W, H, 2144) + 0.24f * N(x, y, 2143);
			const float Cut = Kind ? 0.36f : 0.525f;
			if (V + 0.05f * (Bayer(x, y) - 0.5f) < Cut) continue;
			const float L = (V - Cut) * (Kind ? 4.f : 6.f) + 0.25f; P[y * W + x] = S[FMath::Clamp(int32(L * 3.f + Bayer(x, y)), 0, Kind ? 3 : 1)];   // on the pitch blue-grey only: the ball is the whitest thing there
		}
		return T[Kind] = Make(W, H, P);
	}
	// what the brooms left along a line: a ragged ridge, its shadow on the near side
	UTexture2D* RidgeTex()
	{
		static UTexture2D* T = nullptr; if (T) return T;
		const int32 W = 512, H = 24; TArray<FColor> P; P.Init(Clear, W * H);
		for (int32 x = 0; x < W; ++x)
		{
			const int32 Top = 3 + int32(6.f * Value(x, 0, 16, W, 16, 2151) + 4.f * Value(x, 0, 4, W, 16, 2152)), Bot = 13 + int32(6.f * Value(x, 0, 12, W, 16, 2153));
			if (Value(x, 3, 32, W, 64, 2154) < 0.22f) continue;
			for (int32 y = Top; y < Bot; ++y) { const float V = float(y - Top) / (Bot - Top); P[y * W + x] = V < 0.2f ? FColor(252, 254, 255) : V < 0.6f ? (Bayer(x, y) > V ? FColor(246, 249, 254) : FColor(226, 234, 244)) : FColor(196, 208, 226); }
			P[Bot * W + x] = FColor(40, 62, 70, 150);
		}
		return T = Make(W, H, P);
	}
	// standing water: the sky in it, a lighter far rim, a dark near edge. Three shapes side by side, 160 x 72 each
	UTexture2D* PuddleTex()
	{
		static UTexture2D* T = nullptr; if (T) return T;
		const int32 W = 480, H = 72; TArray<FColor> P; P.Init(Clear, W * H);
		auto In = [](int32 s, int32 x, int32 y) { const float dx = (x - 79.5f) / 74.f, dy = (y - 35.5f) / 31.f; return dx * dx + dy * dy + 0.75f * (Value(x, y, 24, 160, 72, 2160 + s) - 0.5f) + 0.2f * (Value(x, y, 8, 160, 72, 2170 + s) - 0.5f) < 0.78f; };
		for (int32 s = 0; s < 3; ++s) for (int32 y = 0; y < H; ++y) for (int32 x = 0; x < 160; ++x)
		{
			if (!In(s, x, y)) continue;
			const float V = 0.30f + 0.9f * (Value(x * 0.5f, y * 3.f, 12, 160, 216, 2180 + s) - 0.5f) + 0.3f * (1.f - y / 72.f);
			FColor C = Ramp({ FColor(34, 50, 66), FColor(52, 74, 94), FColor(82, 108, 130), FColor(134, 160, 184), FColor(196, 214, 230) }, V, x, y);
			if (!In(s, x, y - 1) || !In(s, x, y - 2)) C = FColor(34, 40, 26); else if (!In(s, x, y + 1) || !In(s, x, y + 2)) C = FColor(168, 190, 202);
			C.A = 165; P[y * W + s * 160 + x] = C;   // the pitch's lines show through: they are part of the play
		}
		return T = Make(W, H, P);
	}

	// ---------------------------------------------------------------- drawing helpers
	struct FPen
	{
		const PFWeather19::FView& V; float SW, SH, Q;   // Q: the weather's pixel, half a sprite pixel
		explicit FPen(const PFWeather19::FView& In) : V(In), SW(In.C->ClipX), SH(In.C->ClipY), Q(FMath::Max(1.f, FMath::RoundToFloat(In.SpriteScale * 0.5f))) {}
		FVector2D S(const FVector2D& G) const { return (V.Pv->GroundToAtlas(G) - V.TL) * V.Zoom; }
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
	const FPuddle Puddles[] = { { -46.f, 3.4f, 0.9f, 0 }, { -49.2f, -4.2f, 0.75f, 1 }, { 47.f, -2.6f, 0.95f, 2 }, { 50.f, 5.f, 0.7f, 0 }, { -2.6f, 4.4f, 0.8f, 1 }, { 5.f, -5.2f, 0.9f, 2 }, { -24.f, 24.f, 1.f, 0 },
		{ 18.f, 28.5f, 0.85f, 1 }, { 36.f, 16.f, 0.75f, 2 }, { -35.f, -19.f, 0.95f, 2 }, { 27.f, -26.f, 1.f, 0 }, { -14.f, -30.f, 0.85f, 1 }, { 12.f, 12.f, 0.65f, 1 }, { -30.f, 5.f, 0.65f, 2 }, { 50.f, -31.f, 0.7f, 1 }, { -50.5f, 31.f, 0.75f, 2 } };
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
}

namespace PFWeather19
{
	bool On() { static const bool b = PF::NewLook(TEXT("weather19")); return b; }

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
			const FLinearColor A(1, 1, 1, bNight ? 0.62f : 0.78f), Ap(1, 1, 1, bNight ? 0.5f : 0.58f);
			// deep round the pitch, thin on it
			for (const FVector4f& R : { FVector4f(-60.f, 34.5f, 60.f, 37.f), FVector4f(-60.f, -39.f, 60.f, -34.5f), FVector4f(-60.f, -34.5f, -53.f, 34.5f), FVector4f(53.f, -34.5f, 60.f, 34.5f) }) P.Lay(Tr, R.X, R.Y, R.Z, R.W, 32.f, 16.f, A);
			P.Flush(Tr, LieTex(1));
			P.Lay(Tr, -53.f, -34.5f, 53.f, 34.5f, 32.f, 16.f, Ap);
			P.Flush(Tr, LieTex(0));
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
			// a swept ridge along the far side of every line (the line itself stays clear)
			auto Along = [&](float X0, float X1, float Y) { for (float X = X0; X < X1 - 0.01f; X += 16.f) { const float E = FMath::Min(X + 16.f, X1); P.Ground(Tr, X, Y + 0.06f, E, Y + 0.06f + 0.62f, FVector2D(X / 16.f, 0), FVector2D(E / 16.f, 1), FLinearColor(1, 1, 1, 0.8f)); } };
			auto Across = [&](float X, float Y0, float Y1)
			{
				for (float Y = Y0; Y < Y1 - 0.01f; Y += 12.f)
				{
					const float E = FMath::Min(Y + 12.f, Y1); const float Xa = X + 0.07f, Xb = X + 0.55f;
					const FVector2D A0 = P.S(FVector2D(Xb, Y)), B0 = P.S(FVector2D(Xb, E)), C0 = P.S(FVector2D(Xa, E)), D0 = P.S(FVector2D(Xa, Y));
					if (FMath::Max(A0.X, D0.X) < 0 || FMath::Min(B0.X, C0.X) > P.SW || FMath::Max(A0.Y, D0.Y) < 0 || FMath::Min(B0.Y, C0.Y) > P.SH) continue;
					FCanvasUVTri Q; Q.V0_Color = Q.V1_Color = Q.V2_Color = FLinearColor(1, 1, 1, 0.95f);
					Q.V0_Pos = A0; Q.V1_Pos = B0; Q.V2_Pos = C0; Q.V0_UV = FVector2D(Y / 12.f, 0); Q.V1_UV = FVector2D(E / 12.f, 0); Q.V2_UV = FVector2D(E / 12.f, 1); Tr.Add(Q);
					Q.V1_Pos = C0; Q.V2_Pos = D0; Q.V1_UV = FVector2D(E / 12.f, 1); Q.V2_UV = FVector2D(Y / 12.f, 1); Tr.Add(Q);
				}
			};
			Along(-52.5f, 52.5f, 34.f); Along(-52.5f, 52.5f, -34.f); Across(-52.5f, -34.f, 34.f); Across(52.5f, -34.f, 34.f); Across(0.f, -34.f, 34.f);
			for (float Sg : { -1.f, 1.f })
			{
				Across(Sg * 36.f, -20.16f, 20.16f); Across(Sg * 47.f, -9.16f, 9.16f);
				const float X0 = Sg < 0 ? -52.5f : 36.f, X1 = Sg < 0 ? -36.f : 52.5f, X2 = Sg < 0 ? -52.5f : 47.f, X3 = Sg < 0 ? -47.f : 52.5f;
				Along(X0, X1, 20.16f); Along(X0, X1, -20.16f); Along(X2, X3, 9.16f); Along(X2, X3, -9.16f);
			}
			// and round the centre circle, in short straight pieces on its far half
			for (int32 k = 0; k < 24; ++k)
			{
				const float A0 = k * PI / 24.f - 0.2f, A1 = (k + 1) * PI / 24.f - 0.2f, Ra = 9.2f, Rb = 9.75f;
				const FVector2D a = P.S(FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * Rb), b = P.S(FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * Rb), c = P.S(FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * Ra), d = P.S(FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * Ra);
				FCanvasUVTri Q; Q.V0_Color = Q.V1_Color = Q.V2_Color = FLinearColor(1, 1, 1, 0.95f); const float U0 = k * 0.075f, U1 = (k + 1) * 0.075f;
				Q.V0_Pos = a; Q.V1_Pos = b; Q.V2_Pos = c; Q.V0_UV = FVector2D(U0, 0); Q.V1_UV = FVector2D(U1, 0); Q.V2_UV = FVector2D(U1, 1); Tr.Add(Q);
				Q.V1_Pos = c; Q.V2_Pos = d; Q.V1_UV = FVector2D(U1, 1); Q.V2_UV = FVector2D(U0, 1); Tr.Add(Q);
			}
			P.Flush(Tr, RidgeTex());
			return;
		}
		// ---- rain: the light goes, the far-off lightning comes through under everybody, so they stand out against it
		P.Box(0, 0, P.SW, P.SH, Hx(0x0C1A30, 0.20f));
		if (const float F = Flash(T)) P.Box(0, 0, P.SW, P.SH, Hx(0xB4C8F0, 0.16f * F));
		for (const FPuddle& D : Puddles)
			P.Ground(Tr, D.X - PudW * 0.5f * D.Sc, D.Y - PudH * 0.5f * D.Sc, D.X + PudW * 0.5f * D.Sc, D.Y + PudH * 0.5f * D.Sc, FVector2D(D.Shape / 3.f, 0), FVector2D((D.Shape + 1) / 3.f, 1), bNight ? FLinearColor(0.72f, 0.8f, 1.f, 0.8f) : FLinearColor(1, 1, 1, 0.78f));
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
		else if (V.Weather == 3)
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
	}
}
