#include "PFSquad3D.h"
#include "PFWorld.h"
#include "PFCore.h"
#include "PFWorld.h"
#include "Dom/JsonObject.h"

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
			if (TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/UI/Squad3D/camera.json")))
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
		if (!PF::LoadPngRaw(TEXT("GameData/UI/Squad3D/stadium_base.png"), Base, Bw, Bh)) return false;
		if (!PF::LoadPngRaw(TEXT("GameData/UI/Squad3D/stadium_tint.png"), Tint, Tw, Th) || Tw != Bw || Th != Bh) Tint.Reset();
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
		if (TSharedPtr<FJsonObject> Fr = PF::LoadJson(TEXT("GameData/UI/Squad3D/stadium_flag_rect.json")))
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

	FVector SlotWorld(const FVector2D& S) { return FVector(-46.5f + S.X * 90.f, -S.Y * 27.f, 0.f); }

	FString KeyOf(const FPFClub& N)
	{
		const FPFKit& K = N.Kits.Home;
		return FString::Printf(TEXT("squad3d/%s/%s%s%s"), *N.Id, *KitC(K.Shirt).ToHex(), *KitC(K.Trim).ToHex(), *KitC(K.Shorts).ToHex());
	}
}
