#include "PFSquad3D.h"
#include "PFWorld.h"
#include "PFCore.h"
#include "PFFlow.h"
#include "Dom/JsonObject.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "TextureResource.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"

namespace PFSquad3D
{
	// v0.18 (owner: "The camera can be positioned maybe 15% closer ... Make them all the same size and 15 to 20% bigger"): the
	// closer camera's stadium (Tools/coupe/stadium_camera.py with PF_SQUAD3D_SUB=v18) is GameData/UI/Squad3D/v18/;
	// -pfnoteamcam keeps the v0.16 one
	const FString& Dir()
	{
		static FString D; static bool bInit = false;
		if (!bInit)
		{
			bInit = true;
			const bool bV18 = PF::Ship(TEXT("teamcam")) && FPaths::FileExists(PF::DataPath(TEXT("GameData/UI/Squad3D/v18/camera.json")));
			D = bV18 ? TEXT("GameData/UI/Squad3D/v18/") : TEXT("GameData/UI/Squad3D/");
			UE_LOG(LogPF, Display, TEXT("PFSQUAD3D stadium folder %s"), *D);
		}
		return D;
	}
}

namespace PFSquad3D { namespace
{
	constexpr float HL = 52.5f, HW = 34.f;

	struct FCam { FVector E, Fw, Rt, Up; float Foc, Cx, Cy; };
	const FCam& Cam()
	{
		// v0.15 (owner: "you can't even see the right back"): the camera of the painted stadium (GameData/UI/Squad3D/
		// camera.json: eye, target in metres - x up the pitch, y across with + to the screen's right, z up - a horizontal
		// field of view over the 1920 width and the principal point in 1920 x 1080 units) or, without it, one that fits the
		// whole pitch right of the player column (x 560..1890 of 1920)
		static const FCam C = []()
		{
			FCam c; FVector T(-2, 0, 0); float Fov = 50.f, Cx = 0.638f * W, Cy = 0.465f * H; c.E = FVector(-136, 0, 76);
			if (TSharedPtr<FJsonObject> J = PF::LoadJson(Dir() + TEXT("camera.json")))
			{
				auto V3 = [&J](const TCHAR* K, FVector& O) { const TArray<TSharedPtr<FJsonValue>>* A; if (J->TryGetArrayField(K, A) && A->Num() == 3) O = FVector((*A)[0]->AsNumber(), -(*A)[1]->AsNumber(), (*A)[2]->AsNumber()); };
				V3(TEXT("eye"), c.E); V3(TEXT("target"), T);
				double D = 0; if (J->TryGetNumberField(TEXT("hfov_deg"), D) || J->TryGetNumberField(TEXT("fov_h"), D)) Fov = D;
				else if (J->TryGetNumberField(TEXT("vfov_deg"), D) || J->TryGetNumberField(TEXT("fov_v"), D)) Fov = FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(D) * 0.5f) * W / H));
				if (J->TryGetNumberField(TEXT("cx"), D)) Cx = D / 1920.f * W; if (J->TryGetNumberField(TEXT("cy"), D)) Cy = D / 1080.f * H;
			}
			c.Fw = (T - c.E).GetSafeNormal(); c.Rt = FVector::CrossProduct(c.Fw, FVector(0, 0, 1)).GetSafeNormal(); c.Up = FVector::CrossProduct(c.Rt, c.Fw);
			c.Foc = (W / 2.f) / FMath::Tan(FMath::DegreesToRadians(Fov) / 2.f); c.Cx = Cx; c.Cy = Cy;
			return c;
		}();
		return C;
	}
	FVector CamSpace(const FVector& P) { const FCam& C = Cam(); const FVector D = P - C.E; return FVector(D | C.Rt, D | C.Up, D | C.Fw); }
	FVector2D Proj(const FVector& Cs) { const FCam& C = Cam(); return FVector2D(C.Cx + Cs.X / Cs.Z * C.Foc, C.Cy - Cs.Y / Cs.Z * C.Foc); }

	FColor Mix(FColor A, FColor B, float T) { return FColor(uint8(A.R + (B.R - A.R) * T), uint8(A.G + (B.G - A.G) * T), uint8(A.B + (B.B - A.B) * T)); }
	FColor KitC(const FLinearColor& K) { return FColor(uint8(FMath::Clamp(K.R, 0.f, 1.f) * 255.f + 0.5f), uint8(FMath::Clamp(K.G, 0.f, 1.f) * 255.f + 0.5f), uint8(FMath::Clamp(K.B, 0.f, 1.f) * 255.f + 0.5f)); }

	struct FRas
	{
		TArray<FColor> Img; TArray<float> Zb;
		FRas() { Img.SetNumZeroed(W * H); Zb.Init(1e9f, W * H); }

		static TArray<FVector> Clip(TArrayView<const FVector> Pts, float Zn = 0.5f)
		{
			TArray<FVector, TInlineAllocator<8>> Cs; for (const FVector& P : Pts) Cs.Add(CamSpace(P));
			TArray<FVector> Out;
			for (int32 i = 0; i < Cs.Num(); ++i)
			{
				const FVector& A = Cs[i]; const FVector& B = Cs[(i + 1) % Cs.Num()];
				if (A.Z >= Zn) Out.Add(A);
				if ((A.Z >= Zn) != (B.Z >= Zn)) Out.Add(A + (B - A) * ((Zn - A.Z) / (B.Z - A.Z)));
			}
			return Out;
		}
		// a convex polygon, every pixel row it touches (thin ones still draw a line, as the mock-up's fill does)
		template <typename FnT> static void Spans(const TArray<FVector2D>& Q, FnT&& Fn)
		{
			float Y0 = 1e9f, Y1 = -1e9f; for (const FVector2D& P : Q) { Y0 = FMath::Min(Y0, (float)P.Y); Y1 = FMath::Max(Y1, (float)P.Y); }
			const int32 R0 = FMath::Max(0, FMath::FloorToInt(Y0)), R1 = FMath::Min(H - 1, FMath::FloorToInt(Y1));
			for (int32 Row = R0; Row <= R1; ++Row)
			{
				const float S0 = FMath::Max((float)Row, Y0), S1 = FMath::Min(Row + 1.f, Y1);
				float Xl = 1e9f, Xr = -1e9f;
				for (int32 i = 0; i < Q.Num(); ++i)
				{
					const FVector2D A = Q[i], B = Q[(i + 1) % Q.Num()];
					if (FMath::Max(A.Y, B.Y) < S0 || FMath::Min(A.Y, B.Y) > S1) continue;
					if (FMath::IsNearlyEqual(A.Y, B.Y)) { Xl = FMath::Min3(Xl, (float)A.X, (float)B.X); Xr = FMath::Max3(Xr, (float)A.X, (float)B.X); continue; }
					float T0 = (S0 - A.Y) / (B.Y - A.Y), T1 = (S1 - A.Y) / (B.Y - A.Y); if (T0 > T1) Swap(T0, T1);
					T0 = FMath::Clamp(T0, 0.f, 1.f); T1 = FMath::Clamp(T1, 0.f, 1.f);
					const float Xa = A.X + (B.X - A.X) * T0, Xb = A.X + (B.X - A.X) * T1;
					Xl = FMath::Min3(Xl, Xa, Xb); Xr = FMath::Max3(Xr, Xa, Xb);
				}
				if (Xl > Xr) continue;
				int32 A = FMath::FloorToInt(Xl + 0.5f), B = FMath::FloorToInt(Xr - 0.5f); if (B < A) B = A;
				A = FMath::Max(A, 0); B = FMath::Min(B, W - 1);
				for (int32 X = A; X <= B; ++X) Fn(X, Row);
			}
		}
		static TArray<FVector2D> ToScreen(const TArray<FVector>& Cs) { TArray<FVector2D> Q; for (const FVector& C : Cs) Q.Add(Proj(C)); return Q; }

		// on the ground: painted in order under everything standing; K >= 0 darkens what is there instead
		void Ground(TArrayView<const FVector> Pts, FColor Col, float K = -1.f)
		{
			const TArray<FVector> Cs = Clip(Pts); if (Cs.Num() < 3) return;
			Spans(ToScreen(Cs), [&](int32 X, int32 Y) { FColor& D = Img[Y * W + X]; D = K < 0.f ? Col : FColor(uint8(D.R * K), uint8(D.G * K), uint8(D.B * K)); });
		}
		void Line(const FVector& A3, const FVector& B3, FColor Col)
		{
			const FVector P3[2] = { A3, B3 }; const TArray<FVector> Cs = Clip(TArrayView<const FVector>(P3, 2));
			if (Cs.Num() < 2) return;
			const FVector2D A = Proj(Cs[0]), B = Proj(Cs[1]);
			const int32 N = FMath::Max(1, FMath::CeilToInt(FMath::Max(FMath::Abs(B.X - A.X), FMath::Abs(B.Y - A.Y))));
			for (int32 i = 0; i <= N; ++i)
			{
				const int32 X = FMath::RoundToInt(A.X + (B.X - A.X) * i / N), Y = FMath::RoundToInt(A.Y + (B.Y - A.Y) * i / N);
				if (X >= 0 && X < W && Y >= 0 && Y < H) Img[Y * W + X] = Col;
			}
		}
		void Poly(TArrayView<const FVector> Pts, FColor Col, float Bias = 0.f)
		{
			const TArray<FVector> Cs = Clip(Pts); if (Cs.Num() < 3) return;
			float Z = 0.f; for (const FVector& C : Cs) Z += C.Z; Z = Z / Cs.Num() - Bias;
			Spans(ToScreen(Cs), [&](int32 X, int32 Y) { float& D = Zb[Y * W + X]; if (Z < D) { D = Z; Img[Y * W + X] = Col; } });
		}
		void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, FColor Col, float Bias = 0.f) { const FVector P[4] = { A, B, C, D }; Poly(TArrayView<const FVector>(P, 4), Col, Bias); }
		void GQuad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, FColor Col, float K = -1.f) { const FVector P[4] = { A, B, C, D }; Ground(TArrayView<const FVector>(P, 4), Col, K); }
	};

	void Pitch(FRas& R)
	{
		const FColor G1(58, 128, 52), G2(48, 112, 44), Lc(236, 240, 226);
		R.GQuad(FVector(-200, -200, 0), FVector(200, -200, 0), FVector(200, 200, 0), FVector(-200, 200, 0), FColor(40, 92, 40));
		R.GQuad(FVector(-HL - 4, -HW - 4, 0), FVector(HL + 4, -HW - 4, 0), FVector(HL + 4, HW + 4, 0), FVector(-HL - 4, HW + 4, 0), Mix(G2, FColor(0, 0, 0), 0.1f));
		constexpr int32 NX = 14, NY = 10;
		for (int32 i = 0; i < NX; ++i)
			for (int32 j = 0; j < NY; ++j)
			{
				const float X0 = -HL + i * 2 * HL / NX, Y0 = -HW + j * 2 * HW / NY, X1 = X0 + 2 * HL / NX, Y1 = Y0 + 2 * HW / NY;
				FColor C = i % 2 ? G1 : G2;
				if ((Y0 + Y1) * 0.5f < -18.f + (X0 + X1) * 0.5f * 0.06f) C = Mix(C, FColor(10, 20, 30), 0.35f);   // the main stand's shadow
				R.GQuad(FVector(X0, Y0, 0), FVector(X1, Y0, 0), FVector(X1, Y1, 0), FVector(X0, Y1, 0), C);
			}
		auto Ln = [&](float Ax, float Ay, float Bx, float By) { R.Line(FVector(Ax, Ay, 0), FVector(Bx, By, 0), Lc); };
		auto Rect = [&](float X0, float Y0, float X1, float Y1) { Ln(X0, Y0, X1, Y0); Ln(X1, Y0, X1, Y1); Ln(X1, Y1, X0, Y1); Ln(X0, Y1, X0, Y0); };
		auto Arc = [&](float Cx, float Cy, float Rad, float A0, float A1, int32 N)
		{
			for (int32 k = 0; k < N; ++k)
			{
				const float Ta = FMath::DegreesToRadians(A0 + (A1 - A0) * k / N), Tb = FMath::DegreesToRadians(A0 + (A1 - A0) * (k + 1) / N);
				Ln(Cx + Rad * FMath::Cos(Ta), Cy + Rad * FMath::Sin(Ta), Cx + Rad * FMath::Cos(Tb), Cy + Rad * FMath::Sin(Tb));
			}
		};
		Rect(-HL, -HW, HL, HW); Ln(0, -HW, 0, HW); Arc(0, 0, 9.15f, 0, 360, 40);
		for (int32 S = -1; S <= 1; S += 2)
		{
			Rect(S * HL, -20.16f, S * (HL - 16.5f), 20.16f); Rect(S * HL, -9.16f, S * (HL - 5.5f), 9.16f);
			if (S > 0) Arc(S * (HL - 11), 0, 9.15f, 127, 233, 28); else Arc(S * (HL - 11), 0, 9.15f, -53, 53, 28);
			for (int32 T = -1; T <= 1; T += 2) Arc(S * HL, T * HW, 1, 0, 360, 8);
		}
	}

	void Stadium(FRas& R, const FPFClub& N)
	{
		const FPFKit& K = N.Kits.Home;
		const FColor Sh = KitC(K.Shirt), Tr = KitC(K.Trim), So = KitC(K.Shorts), Wh(240, 240, 236);
		TArray<uint8> Fl; int32 Fw = 0, Fh = 0; const bool bFlag = PF::LoadPngRaw(PFWorld::FlagPath(N.Id), Fl, Fw, Fh) && Fw > 0 && Fh > 0;
		FRandomStream Rnd(7);
		const FColor Roof = Mix(So, FColor(40, 40, 50), 0.45f), Wall = Mix(Sh, FColor(30, 30, 40), 0.55f), Conc(88, 86, 92);
		auto Crowd = [&](FColor C)
		{
			if (Rnd.FRand() < 0.16f) { static const FColor Sp[4] = { FColor(240, 236, 226), FColor(220, 180, 140), FColor(150, 100, 70), FColor(60, 50, 50) }; C = Sp[Rnd.RandHelper(4)]; }
			return Mix(C, FColor(0, 0, 0), Rnd.FRandRange(0.f, 0.28f));
		};
		auto Pat = [&](bool bFar, float U, float V) -> FColor
		{
			if (bFar && bFlag)   // the main stand holds up the nation's flag
			{
				const int32 X = FMath::Clamp(int32(U * Fw), 0, Fw - 1), Y = FMath::Clamp(int32(V * Fh), 0, Fh - 1); const uint8* Px = &Fl[(Y * Fw + X) * 4];
				return FColor(Px[2], Px[1], Px[0]);
			}
			const FColor B4[4] = { Sh, Tr, Sh, FColor(230, 230, 230) };
			return Rnd.FRand() < 0.7f ? B4[int32(U * 9) % 4] : Mix(Sh, Tr, Rnd.FRand());
		};
		struct FSide { FVector O, A, Nn; float L, D0; bool bFar, bUpper, bFlip; };
		const FSide Sides[3] = {
			{ FVector(0, HW, 0), FVector(1, 0, 0), FVector(0, 1, 0), 2 * HL + 56, 7, true, true, true },     // the main stand (left of the camera)
			{ FVector(0, -HW, 0), FVector(-1, 0, 0), FVector(0, -1, 0), 2 * HL + 56, 7, false, false, false },
			{ FVector(HL, 0, 0), FVector(0, -1, 0), FVector(1, 0, 0), 2 * HW + 14, 9, false, false, true },  // the far end
		};
		for (const FSide& Sd : Sides)
		{
			auto P = [&](float S, float D, float Z) { return Sd.O + Sd.A * S + Sd.Nn * D + FVector(0, 0, Z); };
			struct FTier { float Da, Za, Db, Zb; };
			TArray<FTier, TInlineAllocator<2>> Tiers; Tiers.Add({ Sd.D0, 1.4f, Sd.D0 + 15, 9.5f });
			if (Sd.bUpper) Tiers.Add({ Sd.D0 + 17, 12.f, Sd.D0 + 29, 21.f });
			const float Back = Tiers.Last().Db + 1.5f, Top = Tiers.Last().Zb + 3.5f, L = Sd.L;
			const int32 Ns = int32(L / 1.6f);
			for (int32 Ti = 0; Ti < Tiers.Num(); ++Ti)
			{
				const FTier& T = Tiers[Ti]; const int32 Rows = int32((T.Db - T.Da) / 1.15f);
				for (int32 i = 0; i < Ns; ++i)
				{
					const float S0 = -L / 2 + i * L / Ns, S1 = S0 + L / Ns;
					for (int32 j = 0; j < Rows; ++j)
					{
						const float D1 = T.Da + j * (T.Db - T.Da) / Rows, D2 = D1 + (T.Db - T.Da) / Rows, Z1 = T.Za + j * (T.Zb - T.Za) / Rows, Z2 = Z1 + (T.Zb - T.Za) / Rows;
						const float U = Sd.bFlip ? 1.f - (i + 0.5f) / Ns : (i + 0.5f) / Ns, V = 1.f - (j + 0.5f) / Rows;
						const FColor C = Crowd(Pat(Sd.bFar, U, V));
						R.Quad(P(S0, D1, Z1), P(S1, D1, Z1), P(S1, D2, Z2), P(S0, D2, Z2), C);
						R.Quad(P(S0, D1, Z1 - 0.01f), P(S1, D1, Z1 - 0.01f), P(S1, D1, Z2), P(S0, D1, Z2), Mix(C, FColor(0, 0, 0), 0.35f), -0.05f);
					}
				}
				R.Quad(P(-L / 2, T.Da - 0.2f, 0), P(L / 2, T.Da - 0.2f, 0), P(L / 2, T.Da - 0.2f, T.Za), P(-L / 2, T.Da - 0.2f, T.Za), Wall);
				if (Ti == 1) R.Quad(P(-L / 2, T.Da - 0.3f, Tiers[0].Zb), P(L / 2, T.Da - 0.3f, Tiers[0].Zb), P(L / 2, T.Da - 0.3f, T.Za), P(-L / 2, T.Da - 0.3f, T.Za), Mix(Tr, FColor(20, 20, 30), 0.3f));
			}
			R.Quad(P(-L / 2, Back, 0), P(L / 2, Back, 0), P(L / 2, Back, Top), P(-L / 2, Back, Top), Conc);
			const float Fr = Sd.D0 + (Tiers.Num() > 1 ? 8.f : 4.f);
			for (int32 i = 0; i < 12; ++i)
			{
				const float S0 = -L / 2 + i * L / 12, S1 = S0 + L / 12;
				R.Quad(P(S0, Fr, Top - 0.6f), P(S1, Fr, Top - 0.6f), P(S1, Back, Top), P(S0, Back, Top), i % 2 ? Roof : Mix(Roof, FColor(0, 0, 0), 0.12f));
			}
			R.Quad(P(-L / 2, Fr, Top - 0.6f), P(L / 2, Fr, Top - 0.6f), P(L / 2, Fr, Top - 1.6f), P(-L / 2, Fr, Top - 1.6f), Tr);
			for (int32 E = -1; E <= 1; E += 2)
			{
				const FVector Pe[5] = { P(E * L / 2, Sd.D0, 0), P(E * L / 2, Back, 0), P(E * L / 2, Back, Top), P(E * L / 2, Fr, Top - 0.6f), P(E * L / 2, Sd.D0, Tiers[0].Za) };
				R.Poly(TArrayView<const FVector>(Pe, 5), Mix(Conc, FColor(0, 0, 0), 0.2f));
			}
		}
		// floodlight towers
		for (int32 Sx = -1; Sx <= 1; Sx += 2)
			for (int32 Sy = -1; Sy <= 1; Sy += 2)
			{
				const float Bx = Sx * (HL + 34), By = Sy * (HW + 38), Hg = 52;
				for (float Dx : { -0.6f, 0.6f }) R.Quad(FVector(Bx + Dx, By, 0), FVector(Bx + Dx + 0.5f, By, 0), FVector(Bx + Dx + 0.5f, By, Hg), FVector(Bx + Dx, By, Hg), FColor(70, 74, 82));
				const float Nx = -Sx, Ny = -Sy, M = FMath::Sqrt(Nx * Nx + Ny * Ny), Px = -Ny / M, Py = Nx / M;
				for (int32 i = 0; i < 6; ++i)
					for (int32 j = 0; j < 3; ++j)
					{
						FColor C(205, 210, 214); if ((i + j) % 2) C = Mix(C, FColor(60, 60, 70), 0.5f);
						const float A0 = -6.f + i * 2, A1 = -4.f + i * 2, Z0 = Hg + j * 2;
						R.Quad(FVector(Bx + Px * A0, By + Py * A0, Z0), FVector(Bx + Px * A1, By + Py * A1, Z0), FVector(Bx + Px * A1, By + Py * A1, Z0 + 2), FVector(Bx + Px * A0, By + Py * A0, Z0 + 2), C);
					}
			}
		// boards round the pitch in the nation's colours, with a white rule
		const float Bd[4][4] = { { -HL - 2, HW + 3.5f, HL + 2, HW + 3.5f }, { HL + 4.5f, -HW, HL + 4.5f, HW }, { -HL - 4.5f, HW, -HL - 4.5f, -HW }, { HL + 2, -HW - 3.5f, -HL - 2, -HW - 3.5f } };
		const FColor B4[4] = { Sh, Tr, Wh, So };
		for (const auto& B : Bd)
			for (int32 i = 0; i < 16; ++i)
			{
				const FVector2D A0(B[0] + (B[2] - B[0]) * i / 16, B[1] + (B[3] - B[1]) * i / 16), A1(B[0] + (B[2] - B[0]) * (i + 1) / 16, B[1] + (B[3] - B[1]) * (i + 1) / 16);
				const FColor C = B4[i % 4];
				R.Quad(FVector(A0, 0.9f), FVector(A1, 0.9f), FVector(A1, 0.f), FVector(A0, 0.f), C);
				R.Quad(FVector(A0, 0.55f), FVector(A1, 0.55f), FVector(A1, 0.4f), FVector(A0, 0.4f), Mix(C, FColor(255, 255, 255), 0.6f), 0.02f);
			}
		// the far goal (ours is behind the camera)
		const float X = HL, Xb = HL + 2;
		for (float Y : { -3.66f, 3.66f })
		{
			R.Quad(FVector(X, Y - 0.06f, 0), FVector(X, Y + 0.06f, 0), FVector(X, Y + 0.06f, 2.44f), FVector(X, Y - 0.06f, 2.44f), FColor(250, 250, 250));
			R.Quad(FVector(X, Y, 2.44f), FVector(Xb, Y, 1.2f), FVector(Xb, Y, 0), FVector(X, Y, 0), FColor(200, 204, 210), -0.5f);
		}
		R.Quad(FVector(X, -3.72f, 2.5f), FVector(X, 3.72f, 2.5f), FVector(X, 3.72f, 2.38f), FVector(X, -3.72f, 2.38f), FColor(250, 250, 250));
		R.Quad(FVector(X, -3.66f, 2.44f), FVector(X, 3.66f, 2.44f), FVector(Xb, 3.66f, 1.2f), FVector(Xb, -3.66f, 1.2f), FColor(190, 194, 200), -0.5f);
		R.Quad(FVector(Xb, -3.66f, 1.2f), FVector(Xb, 3.66f, 1.2f), FVector(Xb, 3.66f, 0), FVector(Xb, -3.66f, 0), FColor(176, 180, 188), -0.5f);
	}
} }

namespace PFSquad3D
{
	// v0.15 the painted stadium (GameData/UI/Squad3D/stadium_base.png + stadium_tint.png, Tools/coupe/stadium_*.py): the
	// stands take the kit's colours where the tint layer says (R shirt, G shorts, B light, A how much)
	static bool Painted(const FPFClub& N, TArray<uint8>& Out, int32& OW, int32& OH)
	{
		TArray<uint8> Base, Tint; int32 Bw = 0, Bh = 0, Tw = 0, Th = 0;
		if (!PF::LoadPngRaw(Dir() + TEXT("stadium_base.png"), Base, Bw, Bh)) return false;
		if (!PF::LoadPngRaw(Dir() + TEXT("stadium_tint.png"), Tint, Tw, Th) || Tw != Bw || Th != Bh) Tint.Reset();
		// the shirt, and the trim unless it is nearly the shirt (then the shorts): Tools/coupe/stadium_paint.py composite()
		const FColor P = KitC(N.Kits.Home.Shirt), Tr = KitC(N.Kits.Home.Trim);
		const FColor Q = FMath::Abs(Tr.R - P.R) + FMath::Abs(Tr.G - P.G) + FMath::Abs(Tr.B - P.B) < 90 ? KitC(N.Kits.Home.Shorts) : Tr;
		Out = Base; OW = Bw; OH = Bh;
		for (int32 i = 0; Tint.Num() && i < Bw * Bh; ++i)
		{
			const uint8* T = &Tint[i * 4]; const float A = T[3] / 255.f; if (A <= 0.f) continue;
			const float R = T[2] / 255.f, G = T[1] / 255.f, Sh = T[0] / 128.f, Tot = FMath::Max(1.f, R + G);
			uint8* O = &Out[i * 4];
			const float Cr = (P.R * R + Q.R * G) / Tot * Sh, Cg = (P.G * R + Q.G * G) / Tot * Sh, Cb = (P.B * R + Q.B * G) / Tot * Sh;
			O[2] = uint8(FMath::Clamp(O[2] + (Cr - O[2]) * A, 0.f, 255.f)); O[1] = uint8(FMath::Clamp(O[1] + (Cg - O[1]) * A, 0.f, 255.f)); O[0] = uint8(FMath::Clamp(O[0] + (Cb - O[0]) * A, 0.f, 255.f)); O[3] = 255;
		}
		// the nation's flag on the main stand
		if (TSharedPtr<FJsonObject> Fr = PF::LoadJson(Dir() + TEXT("stadium_flag_rect.json")))
		{
			TArray<uint8> Fg; int32 Fw = 0, Fh = 0;
			const int32 X0 = Fr->GetIntegerField(TEXT("x")), Y0 = Fr->GetIntegerField(TEXT("y")), Rw = Fr->GetIntegerField(TEXT("w")), Rh = Fr->GetIntegerField(TEXT("h"));
			if (Rw > 0 && Rh > 0 && PF::LoadPngRaw(PFWorld::FlagPath(N.Id), Fg, Fw, Fh))
				for (int32 y = 0; y < Rh; ++y) for (int32 x = 0; x < Rw; ++x)
				{
					const int32 Ox = X0 + x, Oy = Y0 + y; if (Ox < 0 || Oy < 0 || Ox >= OW || Oy >= OH) continue;
					const uint8* Sp = &Fg[(((y * 2 + 1) * Fh / (Rh * 2)) * Fw + (x * 2 + 1) * Fw / (Rw * 2)) * 4];
					const float Sh = 0.86f + 0.14f * FMath::Sin(x * 0.45f);   // a little ripple in the cloth
					uint8* O = &Out[(Oy * OW + Ox) * 4]; O[0] = uint8(Sp[0] * Sh); O[1] = uint8(Sp[1] * Sh); O[2] = uint8(Sp[2] * Sh); O[3] = 255;
				}
		}
		return true;
	}

	void Render(const FPFClub& N, TArray<uint8>& Out, int32& OW, int32& OH)
	{
		if (Painted(N, Out, OW, OH)) return;
		OW = W; OH = H;
		FRas R;
		// a golden afternoon sky with a few pixel clouds
		for (int32 Y = 0; Y < H; ++Y) { const FColor C = Mix(FColor(60, 96, 170), FColor(244, 200, 140), FMath::Min(1.f, Y / (H * 0.55f))); for (int32 X = 0; X < W; ++X) R.Img[Y * W + X] = C; }
		FRandomStream Cl(3);
		for (int32 c = 0; c < 9; ++c)
		{
			const int32 X = Cl.RandRange(0, W), Y = Cl.RandRange(30, 110), Wd = Cl.RandRange(30, 80);
			for (int32 k = 0; k < 4; ++k)
				for (int32 yy = Y + k * 3; yy < Y + k * 3 + 3 && yy < H; ++yy)
				{
					const int32 X0 = X + Cl.RandRange(-6, 6) + k * 2, Ww = Wd - k * 6;
					for (int32 xx = FMath::Max(0, X0); xx < FMath::Min(W, X0 + Ww); ++xx) R.Img[yy * W + xx] = k < 2 ? FColor(240, 244, 250) : FColor(214, 222, 236);
				}
		}
		Pitch(R);
		Stadium(R, N);
		Out.SetNumUninitialized(W * H * 4);
		for (int32 i = 0; i < W * H; ++i) { const FColor C = R.Img[i]; Out[i * 4] = C.B; Out[i * 4 + 1] = C.G; Out[i * 4 + 2] = C.R; Out[i * 4 + 3] = 255; }
	}

	bool Project(const FVector& P, FVector2D& OutXY, float& OutDepth)
	{
		const FVector Cs = CamSpace(P);
		if (Cs.Z < 0.5f) return false;
		OutXY = Proj(Cs) * (1920.f / W); OutDepth = Cs.Z;
		return true;
	}

	FVector Unproject(const FVector2D& XY)
	{
		const FCam& C = Cam(); const float Sx = XY.X * W / 1920.f, Sy = XY.Y * W / 1920.f;
		const FVector D = C.Fw + C.Rt * ((Sx - C.Cx) / C.Foc) - C.Up * ((Sy - C.Cy) / C.Foc);
		if (D.Z > -1e-4f) return FVector(HL, 0.f, 0.f);   // at or above the horizon: the far goal line
		return C.E + D * (-C.E.Z / D.Z);
	}

	FVector SlotWorld(const FVector2D& S) { return FVector(-46.5f + S.X * 90.f, -S.Y * 27.f, 0.f); }

	float StickerHeight()
	{
		static const float Hm = []() { double D = 7.5; if (TSharedPtr<FJsonObject> J = PF::LoadJson(Dir() + TEXT("camera.json"))) J->TryGetNumberField(TEXT("sticker_h_m"), D); return FMath::Clamp(float(D), 3.f, 15.f); }();
		return Hm;
	}

	float CardPx()
	{
		static const float Px = []() { double D = 0.0; if (TSharedPtr<FJsonObject> J = PF::LoadJson(Dir() + TEXT("camera.json"))) J->TryGetNumberField(TEXT("card_h_px"), D); return FMath::Clamp(float(D), 0.f, 400.f); }();
		return Px;
	}

	FString KeyOf(const FPFClub& N)
	{
		const FPFKit& K = N.Kits.Home;
		return FString::Printf(TEXT("squad3d/%s/%s%s%s"), *N.Id, *KitC(K.Shirt).ToHex(), *KitC(K.Trim).ToHex(), *KitC(K.Shorts).ToHex());
	}

	// ------------------------------------------------------------------------------------------------ v0.16 the living stadium
	namespace
	{
		// a fan's column of pixels in the painted stands (stadium_crowd.png): the unit the crowd moves in
		struct FRun { uint16 X, Y0; uint8 Len, Hash, U, Bits; uint8 Col = 0, Wd = 1; };   // Bits: 1 his head on top, 2 upper tier, 4 neutral shirt, 8 flag, 16 scarf; Col of Wd: which of his columns (-pffans2)
		struct FFlash { int32 X, Y; float T0; };
		struct FLiveState
		{
			bool bLoaded = false, bCrowd = false, bLight = false, bBeams = false;
			int32 Iw = 0, Ih = 0;
			TArray<uint8> Light;              // RGB multipliers, 128 = 1 (stadium_light.png)
			TArray<uint8> Beam[3];            // the three banks, 0..255 (stadium_beams.png R G B)
			TArray<FRun> Runs;
			TArray<uint8> Fan;                // 1 where a fan's pixel is
			FString Key;                      // the kit the picture is in
			TArray<uint8> Static, Buf;        // BGRA: the graded picture, and the frame being made
			FColor P = FColor::White, S = FColor::Black;
			TWeakObjectPtr<UTexture2D> Tex;
			float NextT = 0.f, CheerUntil = -1.f, CheerLen = 1.f, LastT = 0.f;
			// v0.18 the eruption (Erupt): when it began on the game's clock (Now), how long, how strong, when it was skipped
			float Now = 0.f, ErT0 = -100.f, ErLen = 2.f, ErK0 = 1.f, ErSkip = -1.f; int32 ErGain = 0; uint32 ErSeed = 1;
			TArray<FFlash> Flashes;
			uint32 Seed = 12345;
			uint32 Rand() { Seed ^= Seed << 13; Seed ^= Seed >> 17; Seed ^= Seed << 5; return Seed; }
		};
		FLiveState& L() { static FLiveState S; return S; }

		// v0.18 the eruption's clock: seconds since it went off (-1 none, or over, or 0.2 s after a skip), and its strength 0..1
		// (full at once - the boom - then down over its last 40%; a skip fades it in 0.2 s)
		float ErAge(const FLiveState& S)
		{
			const float A = S.Now - S.ErT0;
			return A >= 0.f && A < S.ErLen && (S.ErSkip < 0.f || S.Now - S.ErSkip < 0.2f) ? A : -1.f;
		}
		float ErK(const FLiveState& S)
		{
			const float A = ErAge(S); if (A < 0.f) return 0.f;
			float K = S.ErK0 * FMath::Clamp((S.ErLen - A) / (0.4f * S.ErLen), 0.f, 1.f);
			if (S.ErSkip >= 0.f) K *= FMath::Clamp(1.f - (S.Now - S.ErSkip) / 0.2f, 0.f, 1.f);
			return K;
		}

		constexpr float LiveDt = 1.f / 12.f;   // the crowd moves 12 times a second (pixel-art timing)
		const TCHAR* LiveTex = TEXT("squad3d/live");
		const TCHAR* BeamTex[3] = { TEXT("squad3d/beam0"), TEXT("squad3d/beam1"), TEXT("squad3d/beam2") };

		void Upload(UTexture2D* T, const TArray<uint8>& Px, int32 Wd, int32 Ht)
		{
			if (!T || !T->GetResource() || Px.Num() < Wd * Ht * 4) return;
			FUpdateTextureRegion2D* R = new FUpdateTextureRegion2D(0, 0, 0, 0, Wd, Ht);
			uint8* D = (uint8*)FMemory::Malloc(Px.Num()); FMemory::Memcpy(D, Px.GetData(), Px.Num());
			T->UpdateTextureRegions(0, 1, R, Wd * 4, 4, D, [](uint8* Data, const FUpdateTextureRegion2D* Rg) { FMemory::Free(Data); delete Rg; });
		}

		void LoadLayers(UPFFlow* Fl)
		{
			FLiveState& S = L(); if (S.bLoaded) return; S.bLoaded = true;
			TArray<uint8> Raw; int32 Wd = 0, Ht = 0;
			if (PF::LoadPngRaw(Dir() + TEXT("stadium_light.png"), Raw, Wd, Ht))
			{
				S.Iw = Wd; S.Ih = Ht; S.bLight = true; S.Light.SetNumUninitialized(Wd * Ht * 3);
				for (int32 i = 0; i < Wd * Ht; ++i) { S.Light[i * 3] = Raw[i * 4 + 2]; S.Light[i * 3 + 1] = Raw[i * 4 + 1]; S.Light[i * 3 + 2] = Raw[i * 4]; }
			}
			if (PF::LoadPngRaw(Dir() + TEXT("stadium_beams.png"), Raw, Wd, Ht))
			{
				S.bBeams = true;
				for (int32 b = 0; b < 3; ++b)
				{
					S.Beam[b].SetNumUninitialized(Wd * Ht); TArray<uint8> Px; Px.SetNumUninitialized(Wd * Ht * 4);
					const int32 Ch = 2 - b;   // BGRA: R is byte 2
					for (int32 i = 0; i < Wd * Ht; ++i) { const uint8 V = Raw[i * 4 + Ch]; S.Beam[b][i] = V; Px[i * 4] = Px[i * 4 + 1] = Px[i * 4 + 2] = V; Px[i * 4 + 3] = 255; }
					if (Fl) Fl->PutTex(BeamTex[b], PF::MakeTexture(Px, Wd, Ht, true, false, false));   // no flow: the CPU test (-pfchemtest)
				}
			}
			if (PF::LoadPngRaw(Dir() + TEXT("stadium_crowd.png"), Raw, Wd, Ht) &&(!S.bLight || (Wd == S.Iw && Ht == S.Ih)))
			{
				S.Iw = Wd; S.Ih = Ht; S.bCrowd = true; S.Fan.SetNumZeroed(Wd * Ht);
				// BGRA: R = byte 2 (his random byte), G = byte 1 (part), B = byte 0 (round the bowl), A = byte 3
				for (int32 x = 0; x < Wd; ++x)
					for (int32 y = 0; y < Ht;)
					{
						const uint8* Q = &Raw[(y * Wd + x) * 4];
						if (Q[3] < 128) { ++y; continue; }
						const int32 Y0 = y; const uint8 Hh = Q[2];
						while (y < Ht && Raw[(y * Wd + x) * 4 + 3] >= 128 && Raw[(y * Wd + x) * 4 + 2] == Hh && y - Y0 < 12) { S.Fan[y * Wd + x] = 1; ++y; }
						FRun R; R.X = uint16(x); R.Y0 = uint16(Y0); R.Len = uint8(y - Y0); R.Hash = Hh; R.U = Q[0];
						R.Bits = ((Q[1] & 3) == 2 ? 1 : 0) | (Q[1] & 4 ? 2 : 0) | (Q[1] & 8 ? 4 : 0);
						// one fan in ninety holds up a flag in the kit's colours, one in seven a scarf (each from his head's column)
						const uint32 Hx = (uint32(Hh) * 2654435761u) ^ (uint32(x / 3) * 40503u) ^ (uint32(Y0 / 2) * 9176u);
						if ((R.Bits & 1) && Y0 > 6 && (Hx % 90u) == 0u) R.Bits |= 8;
						if ((R.Bits & 1) && (Hx % 7u) == 3u) R.Bits |= 16;
						S.Runs.Add(R);
					}
				// v0.17 candidate (-pffans2): a fan is the neighbouring columns with his random byte; number them left to right
				{
					TArray<int32> At; At.Init(-1, Wd * Ht);
					for (int32 i = 0; i < S.Runs.Num(); ++i) for (int32 y = 0; y < S.Runs[i].Len; ++y) At[(S.Runs[i].Y0 + y) * Wd + S.Runs[i].X] = i;
					auto Nb = [&](const FRun& R, int32 Dx) { const int32 X = R.X + Dx; if (X < 0 || X >= Wd) return -1; for (int32 y = 0; y < R.Len; ++y) { const int32 j = At[(R.Y0 + y) * Wd + X]; if (j >= 0 && S.Runs[j].Hash == R.Hash) return j; } return -1; };
					for (FRun& R : S.Runs) { const int32 j = Nb(R, -1); R.Col = j >= 0 ? uint8(FMath::Min(S.Runs[j].Col + 1, 15)) : 0; }
					for (int32 i = S.Runs.Num() - 1; i >= 0; --i) { FRun& R = S.Runs[i]; const int32 j = Nb(R, 1); R.Wd = j >= 0 ? S.Runs[j].Wd : uint8(R.Col + 1); }
				}
				UE_LOG(LogPF, Display, TEXT("PFSQUAD3D living crowd: %d columns of fans, %d flags (%dx%d), light %d, beams %d"), S.Runs.Num(), S.Runs.FilterByPredicate([](const FRun& R) { return (R.Bits & 8) != 0; }).Num(), Wd, Ht, S.bLight ? 1 : 0, S.bBeams ? 1 : 0);
			}
		}

		float CheerK(float T) { const FLiveState& S = L(); return S.CheerUntil > T ? FMath::Clamp((S.CheerUntil - T) / FMath::Max(0.5f, S.CheerLen) * 1.6f, 0.f, 1.f) : 0.f; }

		// what a fan does now: 0..2 pixels up (a jump), arms 0 down / 1 at his head / 2 up, his scarf held up
		struct FPose { int32 Dy = 0, Arms = 0; bool bScarf = false; };
		FPose PoseOf(const FRun& R, float T, float Ck)
		{
			const float H1 = R.Hash / 255.f, H2 = FMath::Frac(R.Hash * 0.61803f + 0.17f), U = R.U / 255.f;
			FPose P;
			// calm: one fan in three lifts his hands or hops now and then, on his own clock
			{ const float Per = 2.2f + 3.f * H2, Ph = FMath::Frac(T / Per + H1); if (H1 < 0.34f && Ph < 0.14f) P.Arms = 2; else if (H1 > 0.8f && Ph > 0.4f && Ph < 0.5f) P.Arms = 1; if (H2 < 0.12f && Ph > 0.55f && Ph < 0.62f) P.Dy = 1; }
			// the show, 20 s a turn: 0-7 s the hands-up wave sweeps the stands twice, 7-11 s the stands bounce, 11-13.5 s a
			// roar with the scarves up, then calm (the owner: "raising their hands up and then jumping and cheering")
			const float Cy = FMath::Fmod(T, 20.f);
			if (Cy < 7.f)
			{
				// u runs round the bowl: 0.25 the left stand, 0.5 the far end's middle, 0.75 the right
				const float Wv = 0.1f + 0.8f * FMath::Frac(Cy / 3.5f); const float D = FMath::Abs(U - Wv);
				if (D < 0.035f) { P.Arms = 2; if (D < 0.017f) P.Dy = R.Len >= 3 ? 2 : 1; } else if (D < 0.055f && U < Wv) P.Arms = FMath::Max(P.Arms, 1);
			}
			else if (Cy < 11.f)
			{
				const float Ramp = FMath::Clamp((Cy - 7.f) * 2.f, 0.f, 1.f);
				if (H2 < 0.35f + 0.6f * Ramp) { const float B = FMath::Frac((Cy - 7.f) * 2.2f + H1 * 0.2f + (U > 0.5f ? 0.25f : 0.f)); P.Arms = 2; P.Dy = B < 0.42f ? (R.Len >= 3 && B < 0.2f ? 2 : 1) : 0; }
			}
			else if (Cy < 13.5f)
			{
				P.Arms = FMath::Frac(T * 3.6f + H1) < 0.55f ? 2 : 1; P.bScarf = true; P.Dy = H1 < 0.3f && FMath::Frac(T * 2.7f + H2) < 0.35f ? 1 : 0;
			}
			if (Ck > 0.f && H2 < 0.25f + 0.75f * Ck) { P.Arms = FMath::Frac(T * 4.f + H1) < 0.6f ? 2 : 1; P.Dy = FMath::Frac(T * 2.6f + H1 * 0.45f) < 0.45f ? 1 : 0; P.bScarf = true; }
			// v0.18 the eruption: the whole bowl is up, jumping higher and quicker, arms up, scarves up
			const float Ek = ErK(L());
			if (Ek > 0.f && H2 < 0.4f + 0.6f * Ek)
			{
				P.Arms = FMath::Frac(T * 5.f + H1) < 0.75f ? 2 : 1; P.bScarf = true;
				const float B = FMath::Frac(T * 3.f + H1 * 0.6f);
				P.Dy = B < 0.5f ? (R.Len >= 3 && B < 0.3f && Ek > 0.5f ? 2 : 1) : 0;
			}
			return P;
		}

		// v0.17 candidate, behind -pffans2 (off by default): every fan in the painted stands wears the clothes of one of the
		// nation's France 98 supporters (GameData/Fans2/<nation>.png, Tools/coupe/fans2.py). A fan here is 1-3 columns of 1-12
		// pixels, so each seated figure gives three colours: his face and hair (the head's middle), and the two colours of his
		// top (the commonest two on his chest, skin left out). The head column starts with the face; the rest is the top, the
		// second colour in a stripe, each fan a shade lighter or darker.
		void PaintFans2(const FPFClub& N, TArray<uint8>& Px)
		{
			static const bool bFans2 = PF::Ship(TEXT("fans2"));
			if (!bFans2) return;
			FLiveState& S = L();
			TArray<uint8> Sh; int32 Sw = 0, Shh = 0;
			if (!PF::LoadPngRaw(FString::Printf(TEXT("GameData/Fans2/%s.png"), *N.Id), Sh, Sw, Shh) || Sw < 64 * 20 || Shh < 80) return;
			struct FLook { FColor Face, Top1, Top2; bool bOk = false; };
			TArray<FLook> Looks; Looks.SetNum(20);
			auto IsSkin = [](const FColor& C) { return C.R > C.G && C.G > C.B && C.R - C.B > 30 && C.R - C.B < 150 && C.R > 70; };
			for (int32 f = 0; f < 20; ++f)
			{
				// the seated figure's box in its 64 x 80 cell (row 0)
				int32 X0 = 64, X1 = -1, Y0 = 80, Y1 = -1;
				for (int32 y = 0; y < 80; ++y) for (int32 x = 0; x < 64; ++x) if (Sh[(y * Sw + f * 64 + x) * 4 + 3] >= 128) { X0 = FMath::Min(X0, x); X1 = FMath::Max(X1, x); Y0 = FMath::Min(Y0, y); Y1 = FMath::Max(Y1, y); }
				if (X1 < X0) continue;
				const int32 Hh = Y1 + 1 - Y0, Cx = (X0 + X1) / 2;
				auto Px4 = [&](int32 x, int32 y) { const uint8* Q = &Sh[(y * Sw + f * 64 + x) * 4]; return FColor(Q[2], Q[1], Q[0], Q[3]); };
				FLook& Lk = Looks[f];
				{
					int32 Sr = 0, Sg = 0, Sb = 0, Nn = 0;
					for (int32 y = Y0 + Hh * 4 / 48; y < Y0 + Hh * 10 / 48; ++y) for (int32 x = Cx - 2; x <= Cx + 2; ++x) { const FColor C = Px4(x, y); if (C.A >= 128) { Sr += C.R; Sg += C.G; Sb += C.B; ++Nn; } }
					if (!Nn) continue;
					Lk.Face = FColor(uint8(Sr / Nn), uint8(Sg / Nn), uint8(Sb / Nn));
				}
				TMap<uint32, int32> Count; TMap<uint32, FIntVector> Sum;
				for (int32 y = Y0 + Hh * 13 / 48; y < Y0 + Hh * 26 / 48; ++y)
					for (int32 x = X0 + (X1 - X0) / 5; x <= X1 - (X1 - X0) / 5; ++x)
					{
						const FColor C = Px4(x, y); if (C.A < 128 || IsSkin(C)) continue;
						const uint32 K = (C.R >> 5) << 6 | (C.G >> 5) << 3 | (C.B >> 5);
						Count.FindOrAdd(K)++; Sum.FindOrAdd(K) += FIntVector(C.R, C.G, C.B);
					}
				uint32 K1 = 0, K2 = 0; int32 N1 = 0, N2 = 0;
				for (const auto& It : Count) { if (It.Value > N1) { K2 = K1; N2 = N1; K1 = It.Key; N1 = It.Value; } else if (It.Value > N2) { K2 = It.Key; N2 = It.Value; } }
				if (!N1) continue;
				auto Avg = [&](uint32 K, int32 Nk) { const FIntVector V = Sum[K]; return FColor(uint8(V.X / Nk), uint8(V.Y / Nk), uint8(V.Z / Nk)); };
				Lk.Top1 = Avg(K1, N1); Lk.Top2 = N2 * 4 >= N1 ? Avg(K2, N2) : Lk.Top1; Lk.bOk = true;
			}
			for (const FRun& R : S.Runs)
			{
				const FLook& Lk = Looks[(uint32(R.Hash) * 7u + R.U) % 20u];
				if (!Lk.bOk) continue;
				const float Sh8 = 0.86f + 0.2f * ((R.Hash >> 3) & 7) / 7.f;
				const bool bHead = (R.Bits & 1) && R.Len >= 2;
				for (int32 y = 0; y < R.Len; ++y)
				{
					const FColor& Cc = (bHead && y == 0) ? Lk.Face : ((y + R.Col) % 3 == 2 ? Lk.Top2 : Lk.Top1);
					uint8* O = &Px[((R.Y0 + y) * S.Iw + R.X) * 4];
					O[0] = uint8(FMath::Min(255.f, Cc.B * Sh8)); O[1] = uint8(FMath::Min(255.f, Cc.G * Sh8)); O[2] = uint8(FMath::Min(255.f, Cc.R * Sh8));
				}
			}
			UE_LOG(LogPF, Display, TEXT("PFSQUAD3D -pffans2: %d columns of fans in %s's supporters"), S.Runs.Num(), *N.Id);
		}

		void BuildStatic(UPFFlow* Fl, const FPFClub& N)
		{
			FLiveState& S = L();
			TArray<uint8> Px; int32 Rw = 0, Rh = 0; Render(N, Px, Rw, Rh);
			if (S.bCrowd && Rw == S.Iw && Rh == S.Ih) PaintFans2(N, Px);
			const FColor Pc = KitC(N.Kits.Home.Shirt), Tr = KitC(N.Kits.Home.Trim);
			S.P = Pc; S.S = FMath::Abs(Tr.R - Pc.R) + FMath::Abs(Tr.G - Pc.G) + FMath::Abs(Tr.B - Pc.B) < 90 ? KitC(N.Kits.Home.Shorts) : Tr;
			// the floodlit grade (stadium_light.png: RGB multipliers, 128 = 1)
			if (S.bLight && Rw == S.Iw && Rh == S.Ih)
				for (int32 i = 0; i < Rw * Rh; ++i)
				{
					uint8* O = &Px[i * 4]; const uint8* G = &S.Light[i * 3];
					O[2] = uint8(FMath::Min(255, (O[2] * G[0] + 64) >> 7)); O[1] = uint8(FMath::Min(255, (O[1] * G[1] + 64) >> 7)); O[0] = uint8(FMath::Min(255, (O[0] * G[2] + 64) >> 7));
				}
			S.Static = Px; S.Buf = Px;
			if (!S.bCrowd || Rw != S.Iw || Rh != S.Ih) S.Runs.Reset();   // the CPU fallback picture has no fans to move
			UTexture2D* T = S.Tex.Get();
			if (!Fl) {}   // the CPU test: no texture
			else if (!T || T->GetSizeX() != Rw || T->GetSizeY() != Rh) { T = PF::MakeTexture(Px, Rw, Rh, true, false, false); Fl->PutTex(LiveTex, T); S.Tex = T; }
			else Upload(T, Px, Rw, Rh);
			S.Iw = Rw; S.Ih = Rh;
		}

		// one frame of the crowd into Buf
		void Animate(float T)
		{
			FLiveState& S = L(); const int32 Wd = S.Iw, Ht = S.Ih;
			if (S.Static.Num() != Wd * Ht * 4) return;
			FMemory::Memcpy(S.Buf.GetData(), S.Static.GetData(), S.Static.Num());
			uint8* B = S.Buf.GetData(); const uint8* St = S.Static.GetData();
			auto Lit = [&S, Wd](int32 X, int32 Y, FColor C) -> FColor
			{
				if (!S.bLight) return C; const uint8* G = &S.Light[(Y * Wd + X) * 3];
				return FColor(uint8(FMath::Min(255, (C.R * G[0]) >> 7)), uint8(FMath::Min(255, (C.G * G[1]) >> 7)), uint8(FMath::Min(255, (C.B * G[2]) >> 7)));
			};
			auto Put = [&](int32 X, int32 Y, FColor C) { if (X >= 0 && Y >= 0 && X < Wd && Y < Ht) { uint8* O = &B[(Y * Wd + X) * 4]; O[0] = C.B; O[1] = C.G; O[2] = C.R; } };
			auto Get = [&](int32 X, int32 Y) { const uint8* Q = &St[(FMath::Clamp(Y, 0, Ht - 1) * Wd + FMath::Clamp(X, 0, Wd - 1)) * 4]; return FColor(Q[2], Q[1], Q[0]); };
			static const FColor Skin[5] = { FColor(232, 196, 168), FColor(204, 160, 128), FColor(156, 112, 88), FColor(112, 80, 62), FColor(222, 186, 160) };
			const float Ck = CheerK(T), Ek = ErK(S);
			for (const FRun& R : S.Runs)
			{
				const FPose P = PoseOf(R, T, Ck);
				const int32 X = R.X, Top = R.Y0 - P.Dy;
				if (P.Dy > 0)
				{
					// up a pixel or two: the seat (the step behind him) shows where his legs were
					const FColor Gap = R.Y0 > 0 && !S.Fan[(R.Y0 - 1) * Wd + X] ? Get(X, R.Y0 - 1) : FColor(Get(X, R.Y0 + R.Len - 1).R * 2 / 5, Get(X, R.Y0 + R.Len - 1).G * 2 / 5, Get(X, R.Y0 + R.Len - 1).B * 2 / 5);
					for (int32 y = 0; y < R.Len; ++y) Put(X, R.Y0 + y - P.Dy, Get(X, R.Y0 + y));
					for (int32 y = R.Len - P.Dy; y < R.Len; ++y) Put(X, R.Y0 + y, Gap);
				}
				const FColor Sk = Lit(X, FMath::Max(0, Top - 1), Skin[R.Hash % 5]);
				if (P.Arms > 0)
				{
					if (!(R.Bits & 1)) { if (P.Arms == 2) { Put(X, Top - 1, Get(X, R.Y0)); Put(X, Top - 2, Sk); } else Put(X, Top - 1, Sk); }   // his shoulder's column: the arm and the hand
					else if (R.Len <= 2 && P.Arms == 2) Put(X, Top - 1, Sk);                                                                      // a small fan far away: a hand over his head
				}
				if ((R.Bits & 16) && P.bScarf)
				{
					// a scarf held up over his head, the kit's two colours in turn
					const int32 Y = Top - (P.Arms == 2 ? 2 : 1);
					for (int32 d = -2; d <= 2; ++d) Put(X + d, Y, Lit(X + d, FMath::Max(0, Y), ((d + 2 + R.Hash) & 1) ? S.P : S.S));
				}
				// v0.18 in the eruption four times as many flags go up (another set of fans, from their heads' columns)
				const bool bErFlag = Ek > 0.15f && (R.Bits & 1) && R.Y0 > 6 && (((uint32(R.Hash) * 2654435761u) ^ (uint32(R.X / 3) * 40503u) ^ (uint32(R.Y0 / 2) * 9176u)) % 26u) == 7u;
				if ((R.Bits & 8) || bErFlag)
				{
					// a flag on a pole, flying: three frames of a ripple, his own pace and side
					const bool bBig = (R.Hash & 3) == 0; const int32 Fw = bBig ? 6 : 4, Fh = bBig ? 4 : 3, Pole = bBig ? 6 : 5, Side = (R.Hash & 4) ? 1 : -1;
					for (int32 y = 1; y <= Pole; ++y) Put(X, Top - y, Lit(X, FMath::Max(0, Top - y), FColor(206, 206, 212)));
					const int32 Fr = int32(T * (6.f + (R.Hash % 5))) + R.Hash;
					for (int32 c = 1; c <= Fw; ++c)
					{
						const int32 Rip = ((Fr + c) % 4 == 0) ? 1 : ((Fr + c) % 4 == 2 && c > 2) ? -1 : 0;
						for (int32 r = 0; r < Fh; ++r)
						{
							const int32 Yy = Top - Pole + r + Rip, Xx = X + Side * c;
							const FColor C = (R.Hash & 8) ? (c * 3 <= Fw ? S.P : c * 3 <= Fw * 2 ? FColor(240, 240, 236) : S.S) : (r * 2 < Fh ? S.P : S.S);
							Put(Xx, Yy, Lit(FMath::Clamp(Xx, 0, Wd - 1), FMath::Clamp(Yy, 0, Ht - 1), C));
						}
					}
				}
			}
			// camera flashes: a white pixel and a grey cross for one frame
			S.Flashes.RemoveAll([T](const FFlash& F) { return T - F.T0 > 0.16f; });
			if (S.Runs.Num())
			{
				const int32 Nf = 1 + int32(Ck * 7.f) + int32(Ek * 40.f) + (FMath::Fmod(T, 20.f) > 11.f && FMath::Fmod(T, 20.f) < 13.5f ? 4 : 0) + (S.Rand() % 3 == 0 ? 1 : 0);
				for (int32 k = 0; k < Nf; ++k) { const FRun& R = S.Runs[S.Rand() % S.Runs.Num()]; if (R.Y0 * 2 > 104) S.Flashes.Add({ R.X, R.Y0, T }); }
			}
			for (const FFlash& F : S.Flashes) if (T - F.T0 < LiveDt * 0.9f) { Put(F.X, F.Y, FColor(255, 255, 248)); for (int32 d = 0; d < 4; ++d) Put(F.X + (d == 0) - (d == 1), F.Y + (d == 2) - (d == 3), FColor(196, 198, 200)); }
		}

		void AddBox(UCanvas* C, UPFFlow* Fl, float X, float Y, float Bw, float Bh, FLinearColor Col)
		{
			const FVector2D A = Fl->DP(X, Y), B = Fl->DP(X + Bw, Y + Bh);
			FCanvasTileItem It(A, GWhiteTexture, B - A, Glow(Col)); It.BlendMode = SE_BLEND_Additive; C->DrawItem(It);
		}
		// v0.18 the eruption's floodlights: the three banks bang on one after another (a hot flash each, 0.09 s apart), then
		// throb with the roar
		float Flare(int32 b)
		{
			const FLiveState& S = L(); const float A = ErAge(S), Ab = A - b * 0.09f; if (A < 0.f || Ab < 0.f) return 0.f;
			return ErK(S) * (1.7f * FMath::Exp(-Ab * 5.5f) + 0.3f * (0.5f + 0.5f * FMath::Sin(A * 10.f + b * 2.1f)));
		}
		float BankK(int32 b, float T) { return FMath::Clamp(0.62f + 0.22f * FMath::Sin(T * 0.37f + b * 2.3f) + 0.1f * FMath::Sin(T * 1.13f + b * 0.9f) + 0.35f * CheerK(T), 0.f, 1.4f) + Flare(b); }
		const FLinearColor BankCol[3] = { FLinearColor(0.80f, 0.90f, 1.00f), FLinearColor(1.00f, 0.88f, 0.70f), FLinearColor(1.00f, 0.92f, 0.78f) };
	}

	FString Live(UPFFlow* Fl, const FPFClub& N)
	{
		FLiveState& S = L(); if (!Fl) return FString(LiveTex);
		LoadLayers(Fl);
		const FString Key = KeyOf(N);
		if (Key != S.Key || !S.Tex.IsValid()) { S.Key = Key; BuildStatic(Fl, N); S.NextT = 0.f; }
		const float T = Fl->Time; S.Now = T;
		if (S.Runs.Num() && (T >= S.NextT || T < S.LastT))
		{
			S.NextT = T + LiveDt; S.LastT = T;
			Animate(T);
			Upload(S.Tex.Get(), S.Buf, S.Iw, S.Ih);
		}
		return FString(LiveTex);
	}

	FLinearColor Glow(const FLinearColor& K, float A)
	{
		auto P = [A](float V) { return FMath::Pow(FMath::Clamp(V * A, 0.f, 1.f), 2.2f); };
		return FLinearColor(P(K.R), P(K.G), P(K.B), 1.f);
	}

	void Cheer(float Seconds) { FLiveState& S = L(); const float T = S.LastT; S.CheerLen = Seconds; S.CheerUntil = FMath::Max(S.CheerUntil, T + Seconds); }

	// ------------------------------------------------------------------------------------------------ v0.18 the eruption
	void Erupt(int32 Gain)
	{
		FLiveState& S = L(); if (Gain <= 0) return;
		const int32 G = FMath::Clamp(Gain, 1, 8);
		S.ErT0 = S.Now; S.ErGain = Gain; S.ErSkip = -1.f; S.ErSeed = S.Rand() | 1u;
		S.ErLen = 1.6f + 0.2f * G;                               // 1.8 s for a point .. 3.0 s for six or more
		S.ErK0 = FMath::Clamp(0.45f + 0.11f * G, 0.45f, 1.f);    // and that much stronger
		S.CheerLen = S.ErLen; S.CheerUntil = S.LastT + S.ErLen;
		S.NextT = 0.f;                                           // the crowd's next frame now
	}
	void EruptSkip()
	{
		FLiveState& S = L(); if (ErAge(S) < 0.f || S.ErSkip >= 0.f) return;
		S.ErSkip = S.Now; S.CheerUntil = FMath::Min(S.CheerUntil, S.LastT + 0.25f);
	}
	float EruptK() { return ErK(L()); }
	float EruptAge() { return ErAge(L()); }
	int32 EruptGain() { return L().ErGain; }

	void DrawErupt(UCanvas* C, UPFFlow* Fl, int32 Pass)
	{
		FLiveState& S = L(); if (!C || !Fl) return;
		const float A = ErAge(S), K = ErK(S); if (A < 0.f || K <= 0.f) return;
		const int32 G = FMath::Clamp(S.ErGain, 1, 8);
		auto Hs = [](uint32 a) { a ^= a >> 16; a *= 0x7feb352dU; a ^= a >> 15; a *= 0x846ca68bU; a ^= a >> 16; return a; };
		auto U01 = [&Hs](uint32 a) { return (Hs(a) & 0xFFFFFF) / float(0x1000000); };
		auto Lin = [](const FColor& Cc, float Al) { FLinearColor L = FLinearColor::FromSRGBColor(Cc); L.A = Al; return L; };
		if (Pass == 0)
		{
			// flares in the stands (French terraces, 1998): a red-hot core, a glow in stadium pixels, pink smoke going up
			const int32 Nfl = S.Runs.Num() ? 3 + 2 * FMath::Min(G, 5) : 0;
			for (int32 i = 0; i < Nfl; ++i)
			{
				const uint32 Hi = S.ErSeed * 7919u + uint32(i) * 104729u;
				const FRun* Rp = nullptr;
				for (int32 Tr = 0; Tr < 12 && !Rp; ++Tr) { const FRun& R = S.Runs[Hs(Hi + Tr * 31u) % uint32(S.Runs.Num())]; if (R.Y0 * 2 > 120 && R.Y0 * 2 < 560 && R.X * 2 > 610 && R.X * 2 < 1880) Rp = &R; }   // in the stands we see (not behind the panels)
				if (!Rp) continue;
				const float T0 = 0.04f + 0.45f * U01(Hi + 1u), Ag = A - T0; if (Ag < 0.f) continue;
				const float Al = K * FMath::Clamp(Ag / 0.12f, 0.f, 1.f), Fk = 0.72f + 0.28f * FMath::Sin(S.Now * 29.f + i * 7.f) * FMath::Sin(S.Now * 13.f + i);
				const float X0 = Rp->X * 2.f, Y0 = Rp->Y0 * 2.f - 6.f;
				// smoke first, so the fire shows through it
				for (int32 j = 0; j < 6; ++j)
				{
					const float Pj = FMath::Frac(Ag * 0.55f + j / 6.f), Sz = FMath::RoundToFloat((6.f + Pj * 18.f) * 0.5f) * 2.f;
					const float Sx = FMath::RoundToFloat((X0 + FMath::Sin(Pj * 3.f + j) * 7.f + Pj * 24.f - Sz * 0.5f) * 0.5f) * 2.f, Sy = FMath::RoundToFloat((Y0 - 4.f - Pj * 80.f - Sz * 0.5f) * 0.5f) * 2.f;
					Fl->DBox(C, Sx, Sy, Sz, Sz, Lin(FColor(200, 138, 150), 0.38f * (1.f - Pj) * Al * FMath::Clamp(Ag / 0.4f, 0.f, 1.f)));
				}
				const float Rr = 22.f + 2.f * G;
				for (float Dy = -Rr; Dy <= Rr; Dy += 2.f)
					for (float Dx = -Rr; Dx <= Rr; Dx += 2.f)
					{
						const float D = FMath::Sqrt(Dx * Dx + Dy * Dy) / Rr; if (D > 1.f) continue;
						const float In = FMath::Min(1.f, 1.6f * (1.f - D) * (1.f - D) * Al * Fk);
						if (In > 0.02f) AddBox(C, Fl, X0 + Dx, Y0 + Dy, 2, 2, FLinearColor(In * 1.f, In * 0.42f, In * 0.26f, 1.f));
					}
				Fl->DBox(C, X0 - 4, Y0 - 4, 8, 6, Lin(FColor(255, 120, 70), Al));
				AddBox(C, Fl, X0 - 2, Y0 - 4, 4, 4, FLinearColor(Al * Fk, Al * Fk * 0.9f, Al * Fk * 0.8f, 1.f));
			}
			// the boom: the floodlights bang on, the whole picture flashes white
			const float Bm = 0.5f * S.ErK0 * FMath::Exp(-A * 9.f) * (S.ErSkip >= 0.f ? K / S.ErK0 : 1.f);
			if (Bm > 0.01f) AddBox(C, Fl, -40, -40, 2000, 1160, FLinearColor(Bm, Bm, Bm * 0.92f, 1.f));
			return;
		}
		// ticker tape (1998: paper rain from the stands) and paper streamers, in the kit's colours and white; stadium pixels
		const float Fade = FMath::Clamp(K / FMath::Max(0.01f, S.ErK0) * 1.4f, 0.f, 1.f);
		const int32 Np = 420 + 170 * G;
		static const FColor Paper[4] = { FColor(250, 248, 240), FColor(236, 230, 210), FColor(255, 255, 255), FColor(255, 216, 106) };
		for (int32 i = 0; i < Np; ++i)
		{
			const uint32 Hi = S.ErSeed * 2654435761u + uint32(i) * 40503u;
			float X, Y;
			if ((i & 3) == 0)
			{
				// thrown up out of the stands in handfuls, then fluttering down
				const float Ts = 0.02f + 0.3f * U01(Hi), T = A - Ts; if (T < 0.f) continue;
				const float X0 = 560.f + 1340.f * U01(Hi + 1u), Y0 = 130.f + 200.f * U01(Hi + 2u), Vu = 260.f + 260.f * U01(Hi + 3u);
				const float Tu = Vu / 900.f, Up = T < Tu ? Vu * T - 450.f * T * T : Vu * Tu - 450.f * Tu * Tu - 130.f * (T - Tu);
				X = X0 + (U01(Hi + 11u) - 0.5f) * 160.f * FMath::Min(T, 0.6f) + FMath::Sin(T * 3.f + 6.28f * U01(Hi + 5u)) * 10.f; Y = Y0 - Up;
			}
			else
			{
				// raining down over the whole stadium
				const float Ts = 0.45f * U01(Hi), T = A - Ts; if (T < 0.f) continue;
				const float V = 150.f + 180.f * U01(Hi + 3u);
				X = 540.f + 1380.f * U01(Hi + 1u) + FMath::Sin(T * (2.f + 3.f * U01(Hi + 4u)) + 6.28f * U01(Hi + 5u)) * (8.f + 18.f * U01(Hi + 6u)) + 30.f * T;
				Y = 90.f - 260.f * U01(Hi + 2u) + V * T;
			}
			if (Y > 1100.f || Y < -8.f) continue;
			// a piece of paper turning over as it falls: flat, edge on, its back
			const float Ph = FMath::Frac(A * (1.5f + 2.5f * U01(Hi + 7u)) + U01(Hi + 8u));
			const float Wd = Ph < 0.3f ? 8.f : Ph < 0.5f ? 2.f : Ph < 0.8f ? 6.f : 8.f, Ht = Ph < 0.3f ? 4.f : Ph < 0.5f ? 8.f : Ph < 0.8f ? 6.f : 2.f;
			const float Cpk = U01(Hi + 9u);
			FColor Cc = Cpk < 0.45f ? Paper[Hs(Hi + 10u) % 3u] : Cpk < 0.75f ? S.P : Cpk < 0.9f ? S.S : Paper[3];
			if (Ph >= 0.5f && Ph < 0.8f) Cc = FColor(uint8(Cc.R * 0.78f), uint8(Cc.G * 0.78f), uint8(Cc.B * 0.78f));   // its back, turning
			const float Px = FMath::RoundToFloat(X * 0.5f) * 2.f, Py = FMath::RoundToFloat(Y * 0.5f) * 2.f;
			Fl->DBox(C, Px + 2.f, Py + 2.f, Wd, Ht, FLinearColor(0.f, 0.f, 0.02f, 0.4f * Fade));   // its shadow: it reads on the crowd
			Fl->DBox(C, Px, Py, Wd, Ht, Lin(Cc, Fade));
		}
		const int32 Ns = G >= 2 ? 2 + G : 0;
		for (int32 i = 0; i < Ns; ++i)
		{
			const uint32 Hi = S.ErSeed * 97u + uint32(i) * 7919u + 5u;
			const float Ts = 0.1f + 0.4f * U01(Hi), T = A - Ts; if (T < 0.f) continue;
			const float Hy = -60.f - 120.f * U01(Hi + 1u) + (150.f + 90.f * U01(Hi + 2u)) * T, Hx = 600.f + 1300.f * U01(Hi + 3u) + 26.f * T, Len = 80.f + 90.f * U01(Hi + 4u);
			const FColor Cc = (i % 3) == 0 ? S.P : (i % 3) == 1 ? S.S : Paper[0];
			for (float s = 0.f; s < Len; s += 2.f)
			{
				const float Yy = Hy - s, Xx = Hx + FMath::Sin(s * 0.06f + T * 5.f + i) * 14.f;
				if (Yy < -4.f || Yy > 1084.f) continue;
				Fl->DBox(C, FMath::RoundToFloat(Xx * 0.5f) * 2.f, FMath::RoundToFloat(Yy * 0.5f) * 2.f, 2, 2, Lin(Cc, Fade));
			}
		}
	}

	int32 LiveTest(const FPFClub& N, const FString& Dir)
	{
		// the crowd on the CPU alone (no window, no textures: -nullrhi): the layers, then the show at some of its moments -
		// how many fans' columns have their hands up, are off their seats, hold a scarf up, and how many pixels moved
		FLiveState& S = L(); int32 Fails = 0;
		LoadLayers(nullptr); BuildStatic(nullptr, N);
		auto Check = [&Fails](bool bOk, const FString& What) { if (!bOk) Fails++; UE_LOG(LogPF, Display, TEXT("PFSQUAD3D %s %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What); };
		int32 Beam[3] = {}; for (int32 b = 0; b < 3; ++b) for (uint8 V : S.Beam[b]) Beam[b] += V > 24;
		Check(S.bCrowd && S.bLight && S.bBeams && S.Runs.Num() > 5000, FString::Printf(TEXT("layers: crowd %d (%d columns of fans), light %d, beams %d (lit pixels %d %d %d), picture %dx%d"),
			S.bCrowd ? 1 : 0, S.Runs.Num(), S.bLight ? 1 : 0, S.bBeams ? 1 : 0, Beam[0], Beam[1], Beam[2], S.Iw, S.Ih));
		if (!S.Runs.Num()) return Fails;
		struct FAt { float T; const TCHAR* What; };
		static const FAt At[] = { { 1.0f, TEXT("the wave") }, { 2.0f, TEXT("the wave") }, { 2.25f, TEXT("the wave") }, { 2.5f, TEXT("the wave") }, { 8.0f, TEXT("the bounce") },
			{ 8.2f, TEXT("the bounce") }, { 9.5f, TEXT("the bounce") }, { 12.0f, TEXT("the roar") }, { 12.2f, TEXT("the roar") }, { 16.0f, TEXT("calm") } };
		const int32 Nr = S.Runs.Num(); int32 Prev = -1, Changes = 0;
		auto Save = [&Dir, &S](const FString& Name)
		{
			if (Dir.IsEmpty()) return;
			IImageWrapperModule& IWM = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
			TSharedPtr<IImageWrapper> Wr = IWM.CreateImageWrapper(EImageFormat::PNG);
			if (Wr.IsValid() && Wr->SetRaw(S.Buf.GetData(), S.Buf.Num(), S.Iw, S.Ih, ERGBFormat::BGRA, 8)) FFileHelper::SaveArrayToFile(Wr->GetCompressed(), *(Dir / Name));
		};
		auto Frame = [&](float T, const TCHAR* What) -> FIntVector
		{
			const float Ck = CheerK(T); int32 Up = 0, Jump = 0, Scarf = 0;
			for (const FRun& R : S.Runs) { const FPose P = PoseOf(R, T, Ck); Up += P.Arms == 2; Jump += P.Dy > 0; Scarf += P.bScarf && (R.Bits & 16); }
			S.Flashes.Reset(); Animate(T);
			int32 Moved = 0; for (int32 i = 0; i < S.Iw * S.Ih; ++i) Moved += FMemory::Memcmp(&S.Buf[i * 4], &S.Static[i * 4], 3) != 0;
			UE_LOG(LogPF, Display, TEXT("PFSQUAD3D t %5.2f %-10s hands up %5d (%4.1f%%), off their seats %5d (%4.1f%%), scarves up %4d, cheer %.2f, pixels moved %d"),
				T, What, Up, 100.f * Up / Nr, Jump, 100.f * Jump / Nr, Scarf, Ck, Moved);
			Save(FString::Printf(TEXT("live_%05.2f.png"), T));
			return FIntVector(Up, Jump, Moved);
		};
		int32 Bounce = 0, Roar = 0, Calm = 0, WaveMoved = 0;
		for (const FAt& A : At)
		{
			const FIntVector R = Frame(A.T, A.What);
			Changes += Prev >= 0 && R.Z != Prev; Prev = R.Z;
			if (A.T >= 8.f && A.T < 11.f) Bounce = FMath::Max(Bounce, R.Y); else if (A.T >= 11.f && A.T < 13.5f) Roar = FMath::Max(Roar, R.X); else if (A.T >= 13.5f) Calm = R.X; else WaveMoved = FMath::Max(WaveMoved, R.Z);
		}
		Check(WaveMoved > 1500 && Bounce > Nr / 4 && Roar > Nr / 3 && Calm < Nr / 4 && Changes >= 6,
			FString::Printf(TEXT("the show: the wave moves %d pixels, the bounce lifts %d of %d, the roar raises %d hands, calm %d, frames that differ %d"), WaveMoved, Bounce, Nr, Roar, Calm, Changes));
		// a sticker dropped in / the chemistry went up: the stands erupt
		S.CheerUntil = -1.f; S.LastT = 16.f; Cheer(3.f);
		const FIntVector Cr = Frame(16.5f, TEXT("a cheer"));
		Check(Cr.X > Nr / 3 && Cr.X > Calm * 2, FString::Printf(TEXT("a cheer at a calm moment raises %d hands (calm %d)"), Cr.X, Calm));
		S.CheerUntil = -1.f; S.Key.Reset();   // the game builds its own picture (with its texture) when it next draws
		return Fails;
	}

	void DrawLight(UCanvas* C, UPFFlow* Fl, bool bFront)
	{
		FLiveState& S = L(); if (!C || !Fl || !S.bBeams) return;
		const float T = Fl->Time, Front = bFront ? 0.3f : 1.f;
		for (int32 b = 0; b < 3; ++b)
		{
			UTexture2D* Tx = Fl->GetTex(BeamTex[b]); if (!Tx) continue;
			// each bank breathes on its own and sways a few stadium pixels, as if the lamps were swung slowly (through the
			// texture's coordinates: clamped, so a shaft running off the side of the screen never leaves a gap there)
			const float K = BankK(b, T) * 0.42f * Front, Du = FMath::RoundToFloat(5.f * FMath::Sin(T * 0.19f + b * 1.7f)) / float(FMath::Max(1, S.Iw));
			const FVector2D A = Fl->DP(0, 0), B = Fl->DP(1920, 1080);
			FCanvasTileItem It(A, Tx->GetResource(), B - A, FVector2D(-Du, 0.f), FVector2D(1.f - Du, 1.f), Glow(BankCol[b], K)); It.BlendMode = SE_BLEND_Additive; C->DrawItem(It);
		}
		// dust drifting in the light: lit only where a shaft is, one stadium pixel each (two design units)
		const int32 Nd = bFront ? 70 : 120;
		for (int32 i = 0; i < Nd; ++i)
		{
			const uint32 Hd = (uint32(i + (bFront ? 977 : 0)) * 2654435761u) ^ 0x9E3779B9u;
			const float S1 = (Hd & 1023) / 1023.f, S2 = ((Hd >> 10) & 1023) / 1023.f, S3 = ((Hd >> 20) & 1023) / 1023.f;
			const float X = 548.f + FMath::Frac(S1 + T * (0.004f + 0.008f * S2)) * 1372.f, Y = 104.f + FMath::Frac(S3 + T * (0.006f * S2 - 0.002f)) * 910.f + 8.f * FMath::Sin(T * 0.8f + S1 * 6.28f);
			const int32 Ix = FMath::Clamp(int32(X * 0.5f), 0, S.Iw - 1), Iy = FMath::Clamp(int32(Y * 0.5f), 0, S.Ih - 1);
			float Lb = 0.f; for (int32 b = 0; b < 3; ++b) if (S.Beam[b].Num()) Lb += S.Beam[b][Iy * S.Iw + Ix] / 255.f * BankK(b, T);
			const float Tw = 0.55f + 0.45f * FMath::Sin(T * (2.f + 3.f * S2) + S3 * 6.28f), K = FMath::Clamp(Lb, 0.f, 1.f) * Tw * (bFront ? 0.9f : 0.6f);
			if (K < 0.06f) continue;
			const float Sz = (bFront && S2 > 0.7f) ? 4.f : 2.f;
			AddBox(C, Fl, FMath::RoundToFloat(X * 0.5f) * 2.f, FMath::RoundToFloat(Y * 0.5f) * 2.f, Sz, Sz, FLinearColor(K, K * 0.95f, K * 0.82f, 1.f));
		}
	}

	void DrawFlashes(UCanvas* C, UPFFlow* Fl)
	{
		FLiveState& S = L(); if (!C || !Fl) return;
		const float T = Fl->Time;
		for (const FFlash& F : S.Flashes)
		{
			const float A = FMath::Clamp(1.f - (T - F.T0) / 0.16f, 0.f, 1.f); if (A <= 0.f) continue;
			const float X = F.X * 2.f, Y = F.Y * 2.f; if (Y < 104.f) continue;
			// a four-point glint in stadium pixels: the core, then arms of three
			AddBox(C, Fl, X, Y, 2, 2, FLinearColor(A, A, A * 0.95f, 1));
			for (int32 k = 1; k <= 3; ++k)
			{
				const float Ak = A * (0.8f - k * 0.22f);
				AddBox(C, Fl, X + k * 2.f, Y, 2, 2, FLinearColor(Ak, Ak, Ak, 1)); AddBox(C, Fl, X - k * 2.f, Y, 2, 2, FLinearColor(Ak, Ak, Ak, 1));
				AddBox(C, Fl, X, Y + k * 2.f, 2, 2, FLinearColor(Ak, Ak, Ak, 1)); AddBox(C, Fl, X, Y - k * 2.f, 2, 2, FLinearColor(Ak, Ak, Ak, 1));
			}
		}
	}

	void GroundPoly(UCanvas* C, UPFFlow* Fl, TArrayView<const FVector> P, TArrayView<const FLinearColor> Col, bool bAdd)
	{
		if (!C || !Fl || P.Num() < 3) return;
		TArray<FVector2D, TInlineAllocator<16>> Sc;
		for (const FVector& Q : P) { FVector2D Xy; float D; if (!Project(Q, Xy, D)) return; Sc.Add(FVector2D(Fl->OX + Xy.X * Fl->MU, Fl->OY + Xy.Y * Fl->MU)); }
		// the colours are display (sRGB) values: additive ones add about K x A on screen, translucent ones lay K at A
		auto Cv = [&](int32 i) { const FLinearColor& K = Col[FMath::Min(i, Col.Num() - 1)]; if (bAdd) return Glow(K, K.A); FLinearColor L = Glow(K); L.A = K.A; return L; };
		TArray<FCanvasUVTri> Tris;
		for (int32 i = 1; i + 1 < Sc.Num(); ++i)
		{
			FCanvasUVTri Tr; Tr.V0_Pos = Sc[0]; Tr.V1_Pos = Sc[i]; Tr.V2_Pos = Sc[i + 1]; Tr.V0_UV = Tr.V1_UV = Tr.V2_UV = FVector2D(0.5f, 0.5f);
			Tr.V0_Color = Cv(0); Tr.V1_Color = Cv(i); Tr.V2_Color = Cv(i + 1); Tris.Add(Tr);
		}
		FCanvasTriangleItem It(Tris, GWhiteTexture); It.BlendMode = bAdd ? SE_BLEND_Additive : SE_BLEND_Translucent; C->DrawItem(It);
	}

	void GroundRibbon(UCanvas* C, UPFFlow* Fl, const FVector& A, const FVector& B, float Wm, const FLinearColor& Mid, const FLinearColor& Edge, bool bAdd)
	{
		const FVector D = B - A; if (D.SizeSquared2D() < 1e-4f) return;
		const FVector N = FVector(-D.Y, D.X, 0.f).GetSafeNormal() * (Wm * 0.5f), N2 = N * 0.5f;
		// each side from the bright middle to the faded edge in two steps (half way: half as strong), so the fall-off
		// looks even on screen (the canvas mixes the corners' colours before it encodes them)
		const FLinearColor Hm = Mid + (Edge - Mid) * 0.5f;
		for (int32 s = -1; s <= 1; s += 2)
		{
			const FVector Pa[4] = { A + N * s, B + N * s, B + N2 * s, A + N2 * s }; const FLinearColor Ca[4] = { Edge, Edge, Hm, Hm };
			const FVector Pb[4] = { A + N2 * s, B + N2 * s, B, A }; const FLinearColor Cb[4] = { Hm, Hm, Mid, Mid };
			GroundPoly(C, Fl, MakeArrayView(Pa), MakeArrayView(Ca), bAdd); GroundPoly(C, Fl, MakeArrayView(Pb), MakeArrayView(Cb), bAdd);
		}
	}
}
