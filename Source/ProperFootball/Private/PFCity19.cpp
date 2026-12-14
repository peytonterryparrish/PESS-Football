// COUPE 98 v0.19 - the ten host towns round the ground (switch city19; off: the one set of brick streets of v0.10).
//
// Each town is a small kit of parts put down close behind the ground, because play only ever shows the first 15 metres
// behind the lines: a street with traffic, a row of houses facing the pitch, trees, people on the pavement, and one or two
// things the town is known by farther back. Where a stand is low or a corner open the town shows in normal play; behind the
// bowls it shows in the wide views. What moves is a small model or drawing going along a line (FLive); windows are lit
// from a point of the match on, so a town's lights come on during an evening game.
// Painter's order as everywhere: far (large y, then large x) first.
#include "PFStadiumKit.h"

struct FPFCity19
{
	using S3 = FPFStadium3D; using FL = FPFStadium3D::FLive;
	FPFStadKit& K; FPFStadium3D& S; PF::FRng& R;
	enum { FitS = 1, FitT = 2, FlipS = 4, Unlit = 8 };
	enum ETown { Denis, Marseille, Paris, Lyon, Lens, Nantes, Bordeaux, Toulouse, Montpellier, Etienne };
	int32 Town = 0; float FB = 68, EB = 80, WB = 80, Sc = 1.f;   // where the town starts: behind the far stand, the east end, the west end
	const FLinearColor One = FLinearColor::White;
	const FVector NP = FPFStadKit::NToPitch, NO = FPFStadKit::NOut, NU = FPFStadKit::NUNeg;
	const FPFFr& F;
	static FLinearColor Lin(int32 r, int32 g, int32 b) { return FPFStadKit::Lin(r, g, b); }

	explicit FPFCity19(FPFStadKit& In, FPFStadium3D& St) : K(In), S(St), R(In.Rng), F(*In.Far)
	{
		static const TCHAR* Ids[10] = { TEXT("saint-denis"), TEXT("marseille"), TEXT("paris"), TEXT("lyon"), TEXT("lens"), TEXT("nantes"), TEXT("bordeaux"), TEXT("toulouse"), TEXT("montpellier"), TEXT("saint-etienne") };
		for (int32 i = 0; i < 10; ++i) if (S.Venue == Ids[i]) Town = i;
		switch (S.Ground)
		{
		case S3::GBowl: FB = 66.f; EB = 88.f; WB = 88.f; break;
		case S3::GConcrete: FB = 59.5f; EB = 65.f; WB = 82.f; break;
		case S3::GEnglish: FB = 53.5f; EB = 72.5f; WB = 73.f; break;
		case S3::GSeaside: FB = 42.6f; EB = 73.5f; WB = 71.5f; break;
		case S3::GCityGround: FB = 44.2f; EB = 76.f; WB = 74.f; break;
		default: FB = 66.5f; EB = 82.f; WB = 80.f; break;
		}
		Sc = S.AtlasPerSpritePx;
	}
	FVector2f At(float X, float Y, float Z = 0.f) const { return FVector2f(K.Pv.ToAtlas(FVector(X, Y, Z))); }
	TArray<S3::FOp>& Ops() { return S.Ops[K.Layer]; }
	float Evening() const { return K.bNight ? 1.f : K.bSunset ? 0.5f : 0.f; }

	// ------------------------------------------------------------------------ houses
	struct FStyle { int32 Up; float Fh, Bay; int32 Gf, Gf2; float Gh; int32 Roof; int32 RoofM; float Wx, Ww, Wy, Wh; };   // Roof 0 flat, 1 mansard, 2 gable. W*: a window in a bay, metres
	const FStyle SA{ S3::MFacA, 3.f, 2.f, S3::MFacAShop, S3::MFacAShop2, 4.f, 1, S3::MMansard, 0.708f, 0.583f, 0.56f, 1.94f };
	const FStyle SB{ S3::MFacB, 3.f, 2.f, S3::MFacBShop, S3::MFacBShop, 3.5f, 2, S3::MTileRoof, 0.75f, 0.5f, 0.69f, 1.62f };
	const FStyle SD{ S3::MFacD, 2.75f, 2.5f, S3::MFacDDoor, S3::MFacDDoor, 3.f, 2, S3::MSpireSlate, 0.96f, 0.58f, 0.69f, 1.37f };
	const FStyle SM{ S3::MFacB, 3.f, 2.f, S3::MFacB, S3::MFacB, 3.f, 0, S3::MGravel, 0.75f, 0.5f, 0.69f, 1.62f };

	void Wall(float X0, float X1, float Y, float Zt, float H, int32 M, const FLinearColor& C, int32 Fl = 0) { K.VT(F, Y, X0, X1, Zt - H, Zt, NP, M, Fl, C); }
	void West(float X, float Y0, float Y1, float Zt, float H, int32 M, const FLinearColor& C, int32 Fl = 0) { K.TPoly(F, FVector(X, 0, Zt), FVector(0, 1, 0), FVector(0, 0, -1), FPFStadKit::RectP(Y0, Y1, 0, H), NU, M, C, 0.86f, Fl); }
	// a lit pane laid over a window: from the start at night, at its own minute in the evening
	void LitOp(int32 N0) { for (int32 i = N0; i < Ops().Num(); ++i) Ops()[i].OnAt = K.bNight ? (R.Unit() < 0.8f ? -1.f : R.Unit()) : FMath::Clamp(0.05f + 0.95f * R.Unit(), 0.f, 1.f); }
	FLinearColor Glowing() { static const FLinearColor C[3] = { FLinearColor(1.f, 0.82f, 0.5f), FLinearColor(1.f, 0.92f, 0.66f), FLinearColor(0.86f, 0.7f, 0.42f) }; return C[R.Int(3)]; }
	void House(float X0, float X1, float Y0, float Dp, const FStyle& St, int32 Floors, const FLinearColor& C, bool bShop = true)
	{
		const float H = St.Gh + Floors * St.Fh, Y1 = Y0 + Dp;
		const int32 G = R.Unit() < 0.5f ? St.Gf : St.Gf2;
		// behind everything the roof's far parts, then west wall, front, roof
		West(X0, Y0, Y1, H, Floors * St.Fh, St.Up, C); West(X0, Y0, Y1, St.Gh, St.Gh, G, C);
		Wall(X0, X1, Y0, H, Floors * St.Fh, St.Up, C); Wall(X0, X1, Y0, St.Gh, St.Gh, G, St.Up == S3::MFacB && bShop ? FMath::Lerp(C, One, 0.5f) : C);
		if (Evening() > 0.f)
		{
			const float Pr = K.bNight ? 0.5f : 0.42f;
			for (int32 f = 0; f < Floors; ++f)
			{
				const float Zt = H - f * St.Fh - St.Wy;
				for (float b = FMath::CeilToFloat(X0 / St.Bay - 1e-3f) * St.Bay; b + St.Bay <= X1 + 0.01f; b += St.Bay) if (R.Unit() < Pr) { const int32 N0 = Ops().Num(); K.VT(F, Y0 - 0.02f, b + St.Wx, b + St.Wx + St.Ww, Zt - St.Wh, Zt, NP, S3::MLitWin, FitS | FitT | Unlit, Glowing()); LitOp(N0); }
				const float By = St.Bay * 1.5f;
				for (float b = FMath::CeilToFloat(Y0 / By - 1e-3f) * By; b + By <= Y1 + 0.01f; b += By) if (R.Unit() < Pr) { const int32 N0 = Ops().Num(); K.ET(F, X0 - 0.02f, b + St.Wx * 1.5f, b + (St.Wx + St.Ww) * 1.5f, Zt - St.Wh, Zt, NU, S3::MLitWin, FitS | FitT | Unlit, Glowing()); LitOp(N0); }
			}
			if (bShop && (St.Gf == S3::MFacAShop || St.Gf == S3::MFacBShop))
				for (float b = FMath::CeilToFloat(X0 / 6.f - 1e-3f) * 6.f; b + 3.4f <= X1; b += 6.f) { const int32 N0 = Ops().Num(); K.VT(F, Y0 - 0.02f, b + 0.35f, b + 2.1f, 0.5f, St.Gh - 2.02f, NP, S3::MLitShop, FitS | FitT | Unlit); if (!K.bNight) LitOp(N0); }
		}
		if (St.Roof == 1)
		{
			const FVector Tf = FVector(0, -1.1f, -2.65f).GetSafeNormal(), Tw = FVector(-1.1f, 0, -2.65f).GetSafeNormal(); const float L = 2.87f;
			K.TPoly(F, FVector(X0 + 1.1f, 0, H + 2.65f), FVector(0, 1, 0), Tw, { FVector2D(Y0 + 1.1f, 0), FVector2D(Y1, 0), FVector2D(Y1, L), FVector2D(Y0, L) }, FVector(-0.92f, 0, 0.38f), St.RoofM, One, 0.9f);
			K.TPoly(F, FVector(0, Y0 + 1.1f, H + 2.65f), FVector(1, 0, 0), Tf, { FVector2D(X0 + 1.1f, 0), FVector2D(X1, 0), FVector2D(X1, L), FVector2D(X0, L) }, FVector(0, -0.92f, 0.38f), St.RoofM);
			K.HT(F, H + 2.65f, X0 + 1.1f, X1, Y0 + 1.1f, Y1, S3::MZinc);
			for (float X = X1 - 0.5f; X > X0 + 1.5f; X -= 6.f) Chimney(X, Y0 + Dp * 0.6f, H + 2.65f, 0.5f, 1.4f, 1.6f, S3::MStone);
		}
		else if (St.Roof == 2)
		{
			const float Ym = (Y0 + Y1) * 0.5f, Rs = Dp * (St.RoofM == S3::MTileRoof ? 0.22f : 0.38f), Ov = 0.35f; const FVector Td = FVector(0, -(Dp * 0.5f + Ov), -Rs - Rs * Ov / (Dp * 0.5f)).GetSafeNormal();
			const float L = FMath::Sqrt(FMath::Square(Dp * 0.5f + Ov) + FMath::Square(Rs * (1.f + Ov / (Dp * 0.5f)))); FVector N = FVector::CrossProduct(FVector(1, 0, 0), Td).GetSafeNormal(); if (N.Z < 0) N = -N;
			K.TPoly(F, FVector(0, Ym, H + Rs), FVector(1, 0, 0), FVector(0, -Td.Y, Td.Z), FPFStadKit::RectP(X0 - 0.2f, X1, 0, L), FVector(0, -N.Y, N.Z), St.RoofM, One, 0.8f);
			K.TPoly(F, FVector(X0, 0, 0), FVector(0, 1, 0), FVector(0, 0, -1), { FVector2D(Y0, -H), FVector2D(Ym, -H - Rs), FVector2D(Y1, -H) }, NU, St.Up == S3::MFacD ? S3::MBrick : S3::MStone, St.Up == S3::MFacD ? One : C, 0.86f);
			K.TPoly(F, FVector(0, Ym, H + Rs), FVector(1, 0, 0), Td, FPFStadKit::RectP(X0 - 0.2f, X1, 0, L), N, St.RoofM);
			const float Step = St.Up == S3::MFacD ? 5.f : 7.f; for (float X = X1 - 0.6f; X > X0 + 1.f; X -= Step) Chimney(X, Ym + 0.4f, H + Rs - 0.3f, 0.35f, 0.5f, 1.5f, S3::MBrick);
		}
		else
		{
			K.HT(F, H, X0, X1, Y0, Y1, St.RoofM); K.VT(F, Y0, X0, X1, H, H + 0.6f, NP, S3::MPanel, 0, C); K.ET(F, X0, Y0, Y1, H, H + 0.6f, NU, S3::MPanel, 0, C, 0.86f);
			K.Box(F, X0 + (X1 - X0) * 0.5f, X0 + (X1 - X0) * 0.5f + 2.6f, Y0 + Dp * 0.4f, Y0 + Dp * 0.75f, H, H + 2.1f, S3::MPanel, S3::MPanel, S3::MGravel, 0, 0, 0, C);
		}
	}
	void Chimney(float X, float Y, float Z, float Hx, float Hy, float H, int32 M)
	{
		K.Box(F, X - Hx, X + Hx, Y - Hy * 0.5f, Y + Hy * 0.5f, Z, Z + H, M, M, S3::MCoping, 0, 0, FitS | FitT);
		for (float a = -0.5f; a < 0.6f; a += 0.5f) K.Box(F, X + a * Hx - 0.09f, X + a * Hx + 0.09f, Y - 0.09f, Y + 0.09f, Z + H, Z + H + 0.45f, S3::MWhite, S3::MWhite, S3::MWhite, 0, 0, 0, Lin(170, 92, 62));
	}
	// a row of houses facing the pitch, from x1 back to x0 (the farther ones first); tints from a short list
	void Row(float X0, float X1, float Y, float Dp, const FStyle& St, int32 F0, int32 F1, std::initializer_list<FLinearColor> Tints, float MinW, float MaxW, float Gap = 0.f, float G0 = 1e9f, float G1 = 1e9f)
	{
		const TArray<FLinearColor> T(Tints); int32 Last = -1;
		for (float X = X1; X > X0 + 1.f; )
		{
			float W = FMath::RoundToFloat(R.Range(MinW, MaxW) / St.Bay) * St.Bay; W = FMath::Min(W, X - X0); if (W < St.Bay) break;
			int32 c = R.Int(T.Num()); if (c == Last) c = (c + 1) % T.Num(); Last = c;
			if (X <= G0 || X - W >= G1) House(X - W, X, Y, Dp, St, F0 + R.Int(F1 - F0 + 1), T[c]);   // G0..G1: a gap left for a square
			X -= W + Gap;
		}
	}
	// the same along the east side: houses whose long front looks west, at the pitch
	void Column(float X, float Y0, float Y1, float Dp, const FStyle& St, int32 F0, int32 F1, std::initializer_list<FLinearColor> Tints, float MinW, float MaxW, float G0 = 1e9f, float G1 = 1e9f)
	{
		const TArray<FLinearColor> T(Tints); int32 Last = -1; const float By = St.Bay * 1.5f;
		for (float Y = Y1; Y > Y0 + 1.f; )
		{
			float W = FMath::Max(By, FMath::RoundToFloat(R.Range(MinW, MaxW) / By) * By); int32 c = R.Int(T.Num()); if (c == Last) c = (c + 1) % T.Num(); Last = c;
			if (Y <= G0 || Y - W >= G1) House(X, X + Dp, Y - W, W, St, F0 + R.Int(F1 - F0 + 1), T[c]);
			Y -= W;
		}
	}

	// ------------------------------------------------------------------------ landmarks
	void Pyr(float X, float Y, float Hw, float Z, float H, int32 M, const FLinearColor& C = FLinearColor::White)
	{
		const float L = FMath::Sqrt(Hw * Hw + H * H); const FVector Ts = FVector(0, -Hw, -H).GetSafeNormal(), Tw = FVector(-Hw, 0, -H).GetSafeNormal();
		K.TPoly(F, FVector(X, Y, Z + H), FVector(0, 1, 0), Tw, { FVector2D(0, 0), FVector2D(Hw, L), FVector2D(-Hw, L) }, FVector(-H, 0, Hw).GetSafeNormal(), M, C, 0.85f);
		K.TPoly(F, FVector(X, Y, Z + H), FVector(1, 0, 0), Ts, { FVector2D(0, 0), FVector2D(Hw, L), FVector2D(-Hw, L) }, FVector(0, -H, Hw).GetSafeNormal(), M, C);
	}
	void Tower(float X, float Y, float Hw, float H, int32 M, const FLinearColor& C, float Spire, int32 SpireM, bool bClock)
	{
		K.ET(F, X - Hw, Y - Hw, Y + Hw, 0, H, NU, M, 0, C, 0.86f); K.VT(F, Y - Hw, X - Hw, X + Hw, 0, H, NP, M, 0, C);
		for (float Z = H - 4.2f; Z > 8.f; Z -= 7.f) { K.VT(F, Y - Hw - 0.02f, X - 0.5f, X + 0.5f, Z, Z + 3.4f, NP, S3::MChurchWin, FitS | FitT, C); K.ET(F, X - Hw - 0.02f, Y - 0.5f, Y + 0.5f, Z, Z + 3.4f, NU, S3::MChurchWin, FitS | FitT, C, 0.86f); }
		if (bClock) K.VT(F, Y - Hw - 0.04f, X - 1.1f, X + 1.1f, H - 7.f, H - 4.8f, NP, S3::MClock, FitS | FitT);
		K.HT(F, H, X - Hw, X + Hw, Y - Hw, Y + Hw, S3::MCoping, FitS | FitT);
		if (Spire > 0.f) Pyr(X, Y, Hw * 0.96f, H, Spire, SpireM);
	}
	void Nave(float X0, float X1, float Y0, float Y1, float H, float Rs, int32 M, int32 RoofM, const FLinearColor& C)
	{
		const float Ym = (Y0 + Y1) * 0.5f, Dp = Y1 - Y0; const FVector Td = FVector(0, -Dp * 0.5f, -Rs).GetSafeNormal(); const float L = FMath::Sqrt(Dp * Dp * 0.25f + Rs * Rs);
		K.TPoly(F, FVector(X0, 0, 0), FVector(0, 1, 0), FVector(0, 0, -1), { FVector2D(Y0, -H), FVector2D(Ym, -H - Rs), FVector2D(Y1, -H), FVector2D(Y1, 0), FVector2D(Y0, 0) }, NU, M, C, 0.86f);
		K.ET(F, X0 - 0.02f, Ym - 1.7f, Ym + 1.7f, H - 3.6f, H - 0.2f, NU, S3::MRose, FitS | FitT, C, 0.95f);
		K.VT(F, Y0, X0, X1, 0, H, NP, M, 0, C);
		for (float X = X0 + 1.4f; X < X1 - 1.6f; X += 3.6f) { K.VT(F, Y0 - 0.02f, X, X + 1.2f, H - 6.f, H - 1.f, NP, S3::MChurchWin, FitS | FitT, C); K.Box(F, X + 2.0f, X + 2.6f, Y0 - 0.9f, Y0, 0, H - 1.2f, M, M, S3::MCoping, 0, 0, FitS | FitT, C); }
		K.TPoly(F, FVector(0, Ym, H + Rs), FVector(1, 0, 0), Td, FPFStadKit::RectP(X0 - 0.2f, X1, 0, L), FVector(0, -Rs, Dp * 0.5f).GetSafeNormal(), RoofM);
	}
	void Stack(float X, float Y, float H, float Hw, bool bSmoke)   // a works chimney
	{
		K.Box(F, X - Hw * 2.2f, X + Hw * 2.2f, Y - Hw * 2.2f, Y + Hw * 2.2f, 0, 3.f, S3::MBrick, S3::MBrick, S3::MCoping, 0, 0, FitS | FitT);
		K.ET(F, X - Hw, Y - Hw, Y + Hw, 3.f, H, NU, S3::MBrick, 0, One, 0.8f); K.VT(F, Y - Hw, X - Hw, X + Hw, 3.f, H, NP, S3::MBrick); K.Box(F, X - Hw * 1.25f, X + Hw * 1.25f, Y - Hw * 1.25f, Y + Hw * 1.25f, H - 1.f, H, S3::MCoping, S3::MCoping, S3::MWhite, FitT, FitT, 0, Lin(150, 146, 140));
		if (bSmoke) Smoke(X, Y, H, 1.5f, Lin(206, 206, 212), 0.8f);
	}
	// a hill as a cut-out behind the town: its outline a run of humps, pines along it
	void Hill(float X0, float X1, float Y, float H, int32 M, const FLinearColor& C, int32 Trees, int32 TreeM, float Seed)
	{
		auto Top = [&](float X) { const float t = (X - X0) / (X1 - X0); return H * FMath::Pow(FMath::Sin(PI * t), 0.55f) * (0.78f + 0.14f * FMath::Sin(t * 7.f + Seed) + 0.08f * FMath::Sin(t * 17.f + Seed * 2)); };
		for (int32 i = 0; i < Trees; ++i) { const float X = X0 + (X1 - X0) * (0.06f + 0.88f * (i + R.Unit() * 0.6f) / Trees), Ht = R.Range(3.4f, 5.f); Billboard(X, Y + 0.1f, Top(X) - 0.5f, Ht, TreeM, C); }
		const float St = (X1 - X0) / 16.f;
		for (int32 i = 0; i < 16; ++i) { const float a = X0 + i * St, b = a + St; K.TPoly(F, FVector(0, Y, 0), FVector(1, 0, 0), FVector(0, 0, -1), { FVector2D(a, -FMath::Max(0.1f, Top(a))), FVector2D(b, -FMath::Max(0.1f, Top(b))), FVector2D(b, 0), FVector2D(a, 0) }, FVector(-0.2f, -0.6f, 0.75f).GetSafeNormal(), M, C * (0.86f + 0.14f * FMath::Sin(i * 1.3f + Seed))); }
		for (int32 i = 0; i < Trees; ++i) { const float X = X0 + (X1 - X0) * (0.1f + 0.8f * R.Unit()), Ht = R.Range(3.f, 4.6f); Billboard(X, Y - 0.1f, Top(X) * R.Range(0.15f, 0.75f), Ht, TreeM, C); }
	}
	void Billboard(float X, float Y, float Z, float H, int32 M, const FLinearColor& C = FLinearColor::White)
	{ const S3::FTile& T = S.Tiles[M]; const float Hw = H * 0.5f * (T.W / 48.f) / FMath::Max(0.1f, T.H / 32.f); K.VT(F, Y, X - Hw, X + Hw, Z, Z + H, NP, M, FitS | FitT, C); }
	void Trees(float X0, float X1, float Y, float Step, float H, int32 M) { for (float X = X1; X > X0; X -= Step) Billboard(X + R.Range(-0.6f, 0.6f), Y, 0.f, H * R.Range(0.88f, 1.12f), M); }

	// ------------------------------------------------------------------------ what moves
	int32 PCarE = -1, PCarW = -1, PCarN = -1, PTram = -1, PTramN = -1, PBus = -1, PBoat = -1, PSail = -1, PTrain = -1, PHook = -1;
	void Tinted() { for (S3::FOp& O : S.Ops[S3::LProto]) O.Idx = 1; }
	void MakeModels()
	{
		auto Wheels = [&] {};
		(void)Wheels;
		const FLinearColor Glass = Lin(44, 56, 70);
		auto CarX = [&](bool bFlip) { return [this, bFlip] {
			K.HT(F, 0.02f, -2.f, 2.f, -1.f, 0.9f, S3::MWhite, 0, Lin(26, 28, 32));
			K.HT(F, 0.92f, -2.f, 2.f, -0.85f, 0.85f, S3::MWhite); Tinted(); K.HT(F, 1.40f, bFlip ? -1.1f : -0.7f, bFlip ? 0.7f : 1.1f, -0.8f, 0.8f, S3::MWhite); Tinted();
			K.ET(F, -2.f, -0.85f, 0.85f, 0.f, 1.44f, NU, S3::MCarFront, FitS | FitT); K.VT(F, -0.85f, -2.f, 2.f, 0.f, 1.44f, NP, S3::MCarSide, FitS | FitT | (bFlip ? FlipS : 0)); Tinted(); S.Ops[S3::LProto][0].Idx = -1; }; };
		PCarW = S.AddProto(K, CarX(false)); PCarE = S.AddProto(K, CarX(true));
		PCarN = S.AddProto(K, [this] { K.HT(F, 0.02f, -0.95f, 0.85f, -3.f, 3.f, S3::MWhite, 0, Lin(26, 28, 32)); K.HT(F, 0.92f, -0.85f, 0.85f, -3.f, 3.f, S3::MWhite); K.HT(F, 1.40f, -0.8f, 0.8f, -1.3f, 1.5f, S3::MWhite); K.ET(F, -0.85f, -3.f, 3.f, 0.f, 1.44f, NU, S3::MCarSide, FitS | FitT); K.VT(F, -3.f, -0.58f, 0.58f, 0.f, 1.44f, NP, S3::MCarFront, FitS | FitT); Tinted(); S.Ops[S3::LProto][0].Idx = -1; });
		auto TramX = [this](int32 Cars, float L, int32 Side, int32 Front, float H) { return [this, Cars, L, Side, Front, H] {
			for (int32 c = Cars - 1; c >= 0; --c) { const float X0 = (c - Cars * 0.5f) * (L + 0.5f); K.ET(F, X0, -1.15f, 1.15f, 0.15f, H, NU, c ? Side : Front, FitS | FitT); K.VT(F, -1.15f, X0, X0 + L, 0.15f, H, NP, Side, FitS | FitT); K.HT(F, H, X0, X0 + L, -1.15f, 1.15f, S3::MWhite, 0, Lin(150, 154, 158)); K.Box(F, X0 + L * 0.4f, X0 + L * 0.6f, -0.6f, 0.6f, H, H + 0.35f, S3::MWhite, S3::MWhite, S3::MWhite, 0, 0, 0, Lin(108, 112, 118)); } Tinted(); }; };
		PTram = S.AddProto(K, TramX(2, 8.f, S3::MTramSide, S3::MTramFront, 3.f)); PTrain = S.AddProto(K, TramX(4, 12.f, S3::MTramSide, S3::MTramFront, 3.6f)); PBus = S.AddProto(K, TramX(1, 9.f, S3::MBusSide, S3::MTramFront, 2.9f));
		PTramN = S.AddProto(K, [this] { for (int32 c = 1; c >= 0; --c) { const float Y0 = (c - 1) * 12.5f; K.ET(F, -1.15f, Y0, Y0 + 12.f, 0.15f, 3.f, NU, S3::MTramSide, FitS | FitT); K.VT(F, Y0, -1.15f, 1.15f, 0.15f, 3.f, NP, S3::MTramFront, FitS | FitT); K.HT(F, 3.f, -1.15f, 1.15f, Y0, Y0 + 12.f, S3::MWhite, 0, Lin(150, 154, 158)); } Tinted(); });
		auto Hull = [this](float L, float H) { K.Solid(F, FVector(-L, 0, H * 1.15f), FVector(L * 0.9f, 0, H), FVector(L * 0.72f, 0, 0), FVector(-L * 0.78f, 0, 0), NP, Lin(236, 234, 226)); K.Solid(F, FVector(-L, 0, H * 0.72f), FVector(L * 0.87f, 0, H * 0.6f), FVector(L * 0.84f, 0, H * 0.45f), FVector(-L * 0.95f, 0, H * 0.5f), NP, Lin(40, 84, 140)); K.HT(F, H, -L * 0.9f, L * 0.9f, 0.f, 1.5f, S3::MWhite, 0, Lin(176, 130, 88)); };
		PBoat = S.AddProto(K, [this, Hull] { Hull(2.6f, 0.9f); K.Box(F, -0.4f, 1.3f, 0.2f, 1.2f, 0.9f, 1.8f, S3::MWhite, S3::MWhite, S3::MWhite, 0, 0, 0, Lin(224, 226, 226)); K.VT(F, 0.18f, -0.2f, 1.1f, 1.2f, 1.6f, NP, S3::MWhite, 0, Lin(50, 70, 90)); K.VT(F, 0.6f, -0.65f, -0.53f, 0.9f, 8.2f, NP, S3::MWhite, 0, Lin(216, 216, 210)); K.VT(F, 0.6f, -0.6f, 1.6f, 1.95f, 2.1f, NP, S3::MWhite, 0, Lin(52, 96, 160)); });
		PSail = S.AddProto(K, [this, Hull] { Hull(2.4f, 0.8f); K.Solid(F, FVector(-0.3f, 0.3f, 8.4f), FVector(2.3f, 0.3f, 1.5f), FVector(-0.2f, 0.3f, 1.4f), FVector(-0.3f, 0.3f, 1.4f), NP, Lin(246, 244, 234)); K.Solid(F, FVector(-0.45f, 0.3f, 7.6f), FVector(-0.45f, 0.3f, 1.2f), FVector(-2.2f, 0.3f, 1.2f), FVector(-2.2f, 0.3f, 1.2f), NP, Lin(214, 70, 58)); K.VT(F, 0.25f, -0.42f, -0.3f, 0.8f, 8.6f, NP, S3::MWhite, 0, Lin(140, 120, 100)); });
		PHook = S.AddProto(K, [this] { K.VT(F, 0, -0.06f, 0.06f, 3.f, 9.f, NP, S3::MWhite, 0, Lin(60, 62, 68)); K.Box(F, -3.f, 3.f, -1.2f, 1.2f, 0.f, 2.6f, S3::MContainer, S3::MContainer, S3::MWhite, 0, 0, 0, Lin(200, 90, 60)); });
	}
	FLinearColor Paint() { static const FLinearColor C[9] = { Lin(188, 40, 40), Lin(44, 74, 150), Lin(226, 226, 218), Lin(62, 62, 70), Lin(40, 110, 76), Lin(214, 178, 66), Lin(140, 146, 152), Lin(120, 30, 50), Lin(90, 140, 180) }; return C[R.Int(9)]; }
	void Along(int32 Proto, const FVector& A, const FVector& B, float Mps, float Phase, const FLinearColor& C, float PadW = 60.f, float PadH = 60.f, uint8 Type = 0, bool bPing = false)
	{
		FL L; L.Type = Type; L.Proto = Proto; L.A = At(A.X, A.Y, A.Z); L.B = At(B.X, B.Y, B.Z); L.Speed = Mps * FVector2f::Distance(L.A, L.B) / FMath::Max(1.f, float(FVector::Dist(A, B))); L.Phase = Phase; L.Col = C * K.Tint; L.Col.A = 1; L.bPingPong = bPing; L.Hash = R.Next();
		S.AddLive(K.Layer, L, PadW, PadH, PadW, 30.f);
	}
	// cars both ways along x: the far lane goes left, the near lane right
	void StreetX(float Y, float X0, float X1, int32 N)
	{
		for (int32 i = 0; i < N; ++i) Along(PCarW, FVector(X1, Y + 1.3f, 0), FVector(X0, Y + 1.3f, 0), 8.f, (i + R.Unit() * 0.6f) / N, Paint());
		for (int32 i = 0; i < N; ++i) Along(PCarE, FVector(X0, Y - 1.3f, 0), FVector(X1, Y - 1.3f, 0), 7.f, (i + R.Unit() * 0.6f) / N, Paint());
	}
	void StreetY(float X, float Y0, float Y1, int32 N)
	{
		for (int32 i = 0; i < N; ++i) Along(PCarN, FVector(X + 1.3f, Y1, 0), FVector(X + 1.3f, Y0, 0), 7.f, (i + R.Unit() * 0.6f) / N, Paint());
		for (int32 i = 0; i < N; ++i) Along(PCarN, FVector(X - 1.3f, Y0, 0), FVector(X - 1.3f, Y1, 0), 7.f, (i + R.Unit() * 0.6f) / N, Paint());
	}
	void People(const FVector& A, const FVector& B, int32 N, bool bPing = false)
	{
		for (int32 i = 0; i < N; ++i)
		{
			const bool bRev = !bPing && (R.Next() & 1); const FVector J(R.Range(-0.3f, 0.3f), R.Range(-0.5f, 0.5f), 0);
			FL L; L.Type = 1; L.A = At((bRev ? B : A).X + J.X, (bRev ? B : A).Y + J.Y); L.B = At((bRev ? A : B).X + J.X, (bRev ? A : B).Y + J.Y); L.Speed = R.Range(1.1f, 1.7f) * 22.f * (FMath::Abs(A.X - B.X) > FMath::Abs(A.Y - B.Y) ? 1.f : 0.62f); L.Phase = R.Unit(); L.Hash = R.Next(); L.bPingPong = bPing;
			L.Col = K.Tint * (K.bNight ? 1.5f : 1.f); L.Col.A = 1.f; S.AddLive(K.Layer, L, 34.f * Sc, 84.f * Sc, 34.f * Sc, 4.f);
		}
	}
	void Smoke(float X, float Y, float Z, float Scale, const FLinearColor& C, float Speed)
	{ FL L; L.Type = 2; L.A = L.B = At(X, Y, Z); L.Scale = Scale; L.Speed = Speed; L.Phase = R.Unit(); L.Col = C * K.Tint * 1.1f; S.AddLive(K.Layer, L, 20.f, 90.f * Scale * Sc, 60.f * Scale * Sc, 10.f); }
	void Flag(float X, float Y, float Z, float H) { K.Box(F, X - 0.06f, X + 0.06f, Y - 0.06f, Y + 0.06f, Z, Z + H, S3::MWhite, S3::MWhite, S3::MWhite, 0, 0, 0, Lin(206, 206, 200)); FL L; L.Type = 3; L.A = L.B = At(X + 0.08f, Y, Z + H); L.Col = K.Tint; L.Col.A = 1; L.Hash = R.Next(); S.AddLive(K.Layer, L, 4.f, 4.f, 44.f * Sc, 30.f * Sc); }
	void Birds(const FVector& A, const FVector& B, float Mps, const FLinearColor& C) { FL L; L.Type = 4; L.A = At(A.X, A.Y, A.Z); L.B = At(B.X, B.Y, B.Z); L.Speed = Mps * 22.f; L.Phase = R.Unit(); L.Col = C * K.Tint; L.Col.A = 1; S.AddLive(K.Layer, L, 60.f, 40.f, 60.f, 40.f); }
	void Glow(float X, float Y, float Z, float Rad, const FLinearColor& C)
	{ if (Evening() <= 0.f) return; S3::FGlow G; G.At = At(X, Y, Z); G.R = Rad; G.Col = C * (K.bNight ? 1.f : 0.45f); G.Col.A = 1; S3::FOp O; O.Kind = S3::KGlow; O.Idx = S.Glows.Add(G); O.Lo = G.At - FVector2f(Rad, Rad); O.Hi = G.At + FVector2f(Rad, Rad); O.Col = One; Ops().Add(O); }
	void Lamps(float X0, float X1, float Y, float Step) { for (float X = X1; X > X0; X -= Step) Lamp(X, Y); }
	void Lamp(float X, float Y)
	{
		K.Box(F, X - 0.06f, X + 0.06f, Y - 0.06f, Y + 0.06f, 0, 3.9f, S3::MWhite, S3::MWhite, S3::MWhite, 0, 0, 0, Lin(52, 60, 58));
		const FLinearColor C = Evening() > 0.f ? FLinearColor(1.f, 0.86f, 0.55f) : Lin(220, 224, 220); const int32 Fl = Evening() > 0.f ? int32(Unlit) : 0;
		K.VT(F, Y - 0.16f, X - 0.2f, X + 0.2f, 3.8f, 4.45f, NP, S3::MWhite, Fl, C); K.ET(F, X - 0.2f, Y - 0.16f, Y + 0.16f, 3.8f, 4.45f, NU, S3::MWhite, Fl, C); K.HT(F, 4.45f, X - 0.27f, X + 0.27f, Y - 0.2f, Y + 0.2f, S3::MWhite, 0, Lin(40, 46, 46));
		Glow(X, Y, 4.f, 34.f, FLinearColor(0.34f, 0.22f, 0.08f));
	}

	// ------------------------------------------------------------------------ the flat town
	void Flat(int32 M, float X0, float X1, float Y0, float Y1, const FLinearColor& C = FLinearColor::White) { if (X1 > X0 && Y1 > Y0) K.HT(F, 0.f, X0, X1, Y0, Y1, M, 0, C, 1.f, true); }
	void Sea(float X0, float X1, float Y0, float Y1)
	{ const int32 N0 = Ops().Num(); Flat(S3::MWater, X0, X1, Y0, Y1); for (int32 i = N0; i < Ops().Num(); ++i) { Ops()[i].Frames = 4; Ops()[i].Fps = 4; Ops()[i].OnAt = -68.f / S.SheetH; } }
	bool Waterside() const { return Town == Nantes || Town == Montpellier; }
	bool Harbour() const { return Town == Marseille; }
	void Ground()
	{
		const FLinearColor Paint = Lin(226, 226, 214), Kerb = Lin(176, 174, 166);
		K.Tint = K.TownTint;
		const bool bGreen = Town == Lens || Town == Etienne || Town == Montpellier || Town == Marseille;
		K.HT(F, 0.f, -600.f, 600.f, -500.f, 600.f, S3::MWhite, 0, bGreen ? Lin(72, 88, 56) : Lin(92, 94, 92), 1.f, true);
		const int32 Pv = Town == Paris || Town == Bordeaux || Town == Lyon ? S3::MCobble : S3::MPaving;
		K.Tint = K.ConcourseTint;
		// pavement round the ground and the four streets
		Flat(Pv, -WB - 9.f, EB + 9.f, -64.f, FB + 8.f);
		// v0.25 stone25: the little square between two houses of the street behind the ground (Paris, Bordeaux) is paved like the street: it was bare grey
		static const bool bSq = PF::Ship(TEXT("stone25")); if (bSq && Town == Paris) Flat(Pv, 0.f, 20.f, FB + 8.f, FB + 26.f); if (bSq && Town == Bordeaux) Flat(Pv, -44.f, -22.f, FB + 8.f, FB + 24.f);
		K.Tint = K.TownTint;
		const float Y = FB + 3.2f; const float Xe = EB + 4.f, Xw = -WB - 4.f;
		if (!Waterside()) { Flat(S3::MTarmac, -150.f, 150.f, Y - 2.7f, Y + 2.7f, Lin(168, 170, 176)); K.Strip(-150.f, 150.f, Y - 2.85f, Y - 2.7f, Kerb); K.Strip(-150.f, 150.f, Y + 2.7f, Y + 2.85f, Kerb); for (float X = -148.f; X < 150.f; X += 5.f) K.Strip(X, X + 2.2f, Y - 0.07f, Y + 0.07f, Paint); }
		if (!Harbour()) { Flat(S3::MTarmac, Xe - 2.7f, Xe + 2.7f, -110.f, FB + 0.4f, Lin(168, 170, 176)); for (float V = -108.f; V < FB; V += 6.f) K.Strip(Xe - 0.06f, Xe + 0.06f, V, V + 3.f, Paint); }
		Flat(S3::MTarmac, Xw - 2.7f, Xw + 2.7f, -110.f, FB + 0.4f, Lin(168, 170, 176)); for (float V = -108.f; V < FB; V += 6.f) K.Strip(Xw - 0.06f, Xw + 0.06f, V, V + 3.f, Paint);
		Flat(S3::MTarmac, -150.f, 150.f, -61.f, -55.6f, Lin(168, 170, 176)); for (float X = -148.f; X < 150.f; X += 5.f) K.Strip(X, X + 2.2f, -58.37f, -58.23f, Paint);
		// what lies beyond them
		if (Town == Nantes) { K.Strip(-150.f, 150.f, FB + 7.8f, FB + 8.3f, Kerb); Sea(-150.f, 150.f, FB + 8.3f, FB + 34.f); Flat(S3::MTarmac, -150.f, 150.f, FB + 34.f, FB + 60.f, Lin(190, 190, 186)); }
		if (Town == Montpellier) { Flat(S3::MSand, -150.f, 150.f, FB + 5.f, FB + 12.5f); for (float X = -150.f; X < 150.f; X += 3.f) K.Strip(X, X + 3.f, FB + 11.9f + 0.5f * FMath::Sin(X * 0.4f), FB + 12.6f + 0.5f * FMath::Sin(X * 0.4f), Lin(240, 246, 246)); Sea(-150.f, 150.f, FB + 12.5f, FB + 80.f); }
		if (Harbour()) { Flat(S3::MCobble, EB, EB + 8.f, -100.f, FB + 8.f); K.Strip(EB + 8.f, EB + 8.5f, -100.f, FB + 8.f, Kerb); Sea(EB + 8.5f, EB + 60.f, -100.f, FB + 8.f); }
		if (Town == Toulouse) { Sea(-150.f, 150.f, FB + 20.f, FB + 27.f); }
		if (Town == Denis) Flat(S3::MRails, -150.f, 150.f, FB + 8.f, FB + 11.f);
		if (Town == Lyon || Town == Bordeaux) Flat(S3::MRails, -150.f, 150.f, Y - 1.5f, Y + 1.5f, Lin(200, 200, 200));
		K.Tint = K.StandTint;
		// the run-off between the boards and the stands' walls, as it always was
		K.HT(F, 0.f, -59.6f, 59.6f, 35.9f, 37.8f, S3::MRunoff, 0, One, 1.f, true); K.HT(F, 0.f, -59.6f, 59.6f, -39.4f, -37.9f, S3::MRunoff, 0, One, 1.f, true);
		K.HT(F, 0.f, 57.9f, 59.6f, -37.9f, 35.9f, S3::MRunoff, 0, One, 1.f, true); K.HT(F, 0.f, -59.6f, -57.9f, -37.9f, 35.9f, S3::MRunoff, 0, One, 1.f, true);
	}

	// ------------------------------------------------------------------------ north and east of the ground
	const TArray<FLinearColor>& Palette() const
	{
		static const TArray<FLinearColor> P[10] = {
			{ FLinearColor(0.82f, 0.88f, 0.96f), FLinearColor(0.96f, 0.94f, 0.88f), FLinearColor(0.80f, 0.76f, 0.72f) },                                                    // saint-denis: pale blocks
			{ FLinearColor(1.f, 0.82f, 0.55f), FLinearColor(1.f, 0.66f, 0.48f), FLinearColor(0.98f, 0.92f, 0.78f), FLinearColor(0.94f, 0.72f, 0.62f) },                       // marseille: ochre, coral
			{ FLinearColor(1.f, 1.f, 1.f), FLinearColor(0.94f, 0.93f, 0.92f), FLinearColor(1.04f, 1.0f, 0.94f) },                                                             // paris: the one stone
			{ FLinearColor(1.f, 0.72f, 0.46f), FLinearColor(0.96f, 0.60f, 0.46f), FLinearColor(1.f, 0.86f, 0.60f), FLinearColor(0.86f, 0.62f, 0.50f) },                       // lyon: the old town's reds
			{ FLinearColor(1.f, 1.f, 1.f), FLinearColor(0.88f, 0.84f, 0.84f), FLinearColor(1.08f, 0.98f, 0.92f) },                                                             // lens: brick
			{ FLinearColor(0.94f, 0.96f, 0.98f), FLinearColor(0.86f, 0.90f, 0.94f), FLinearColor(1.f, 0.96f, 0.88f) },                                                        // nantes: white and slate
			{ FLinearColor(1.06f, 0.98f, 0.82f), FLinearColor(1.f, 0.94f, 0.78f), FLinearColor(0.96f, 0.92f, 0.84f) },                                                        // bordeaux: blond stone
			{ FLinearColor(1.f, 0.66f, 0.54f), FLinearColor(0.96f, 0.58f, 0.46f), FLinearColor(1.f, 0.76f, 0.62f) },                                                          // toulouse: pink
			{ FLinearColor(1.f, 0.97f, 0.90f), FLinearColor(1.f, 0.88f, 0.70f), FLinearColor(0.84f, 0.92f, 0.96f) },                                                          // montpellier: seaside white
			{ FLinearColor(0.9f, 0.88f, 0.86f), FLinearColor(0.96f, 0.9f, 0.8f), FLinearColor(0.82f, 0.82f, 0.84f) } };                                                       // saint-etienne: grey render
		return P[Town];
	}
	const FStyle& Style() const { return Town == Paris || Town == Bordeaux ? SA : Town == Lens || Town == Etienne ? SD : Town == Denis ? SM : SB; }
	void RowP(float X0, float X1, float Y, float Dp, const FStyle& St, int32 F0, int32 F1, float MinW, float MaxW, float G0 = 1e9f, float G1 = 1e9f)
	{
		const TArray<FLinearColor>& P = Palette(); const FLinearColor A = P[0], B = P[1 % P.Num()], C = P[2 % P.Num()];
		Row(X0, X1, Y, Dp, St, F0, F1, { A, B, C }, MinW, MaxW, 0.f, G0, G1);
	}
	void ColP(float X, float Y0, float Y1, float Dp, const FStyle& St, int32 F0, int32 F1, float MinW, float MaxW)
	{ const TArray<FLinearColor>& P = Palette(); Column(X, Y0, Y1, Dp, St, F0, F1, { P[0], P[1 % P.Num()], P[2 % P.Num()] }, MinW, MaxW); }

	void FarSide()
	{
		K.Tint = K.TownTint;
		MakeModels();
		const float Yh = FB + 6.6f, Ys = FB + 3.2f;   // the houses' fronts, the middle of the street
		switch (Town)
		{
		case Denis:
			Tower(-18.f, FB + 40.f, 3.2f, 22.f, S3::MStone, One, 13.f, S3::MSpireSlate, false); Nave(-14.8f, 22.f, FB + 35.f, FB + 45.f, 13.f, 6.f, S3::MStone, S3::MSpireSlate, One); Tower(-25.5f, FB + 40.f, 3.2f, 20.f, S3::MStone, One, 0.f, S3::MSpireSlate, true);
			Row(-110.f, 110.f, FB + 16.f, 11.f, SM, 4, 7, { Palette()[0], Palette()[1], Palette()[2] }, 14.f, 22.f, 6.f);
			Along(PTrain, FVector(170.f, FB + 9.5f, 0), FVector(-170.f, FB + 9.5f, 0), 17.f, 0.1f, Lin(214, 220, 236), 620.f, 110.f);
			break;
		case Marseille:
			Hill(-40.f, 70.f, FB + 60.f, 24.f, S3::MTurf, FLinearColor(0.86f, 0.82f, 0.7f), 14, S3::MPine, 1.f); Tower(18.f, FB + 59.f, 2.4f, 38.f, S3::MStone, FLinearColor(1.06f, 1.f, 0.92f), 5.f, S3::MStone, false);
			Hill(-120.f, 0.f, FB + 46.f, 15.f, S3::MTurf, One, 16, S3::MPine, 4.f);
			RowP(-110.f, 64.f, FB + 22.f, 9.f, SB, 3, 5, 8.f, 14.f); RowP(-110.f, 64.f, Yh, 9.f, SB, 2, 4, 6.f, 12.f);
			break;
		case Paris:
		{
			// a domed church over the roofs
			Tower(-34.f, FB + 34.f, 6.f, 21.f, S3::MStone, One, 0.f, S3::MSpireSlate, false); for (int32 k = 0; k < 6; ++k) { const float a0 = k * PI / 12, a1 = (k + 1) * PI / 12; const float r0 = 5.6f * FMath::Cos(a0), r1 = 5.6f * FMath::Cos(a1), z0 = 21.f + 7.f * FMath::Sin(a0), z1 = 21.f + 7.f * FMath::Sin(a1), y = FB + 34.f; K.Solid(F, FVector(-34.f - r1, y - r1 * 0.3f, z1), FVector(-34.f + r1, y - r1, z1), FVector(-34.f + r0, y - r0, z0), FVector(-34.f - r0, y - r0 * 0.3f, z0), FVector(-0.2f, -0.6f, 0.7f).GetSafeNormal(), Lin(84 + k * 8, 112 + k * 8, 116 + k * 8)); } Tower(-34.f, FB + 34.f, 0.8f, 31.f, S3::MStone, One, 3.f, S3::MSpireSlate, false);
			RowP(-120.f, 118.f, FB + 24.f, 11.f, SA, 5, 6, 12.f, 18.f); RowP(-120.f, 118.f, Yh, 11.f, SA, 4, 5, 12.f, 18.f, 12.f, 6.f);
			break;
		}
		case Lyon:
			Hill(-70.f, 60.f, FB + 56.f, 22.f, S3::MTurf, One, 18, S3::MPlaneTree, 2.f); Tower(-6.f, FB + 55.f, 2.2f, 34.f, S3::MStone, FLinearColor(1.1f, 1.08f, 1.04f), 4.f, S3::MStone, false); Nave(-3.8f, 14.f, FB + 52.f, FB + 58.f, 27.f, 4.f, S3::MStone, S3::MSpireSlate, FLinearColor(1.1f, 1.08f, 1.04f)); Tower(16.f, FB + 55.f, 2.2f, 34.f, S3::MStone, FLinearColor(1.1f, 1.08f, 1.04f), 4.f, S3::MStone, false);
			RowP(-110.f, 110.f, FB + 23.f, 9.f, SB, 4, 6, 8.f, 14.f); RowP(-110.f, 110.f, Yh, 9.f, SB, 3, 5, 6.f, 12.f);
			break;
		case Lens:
			Hill(-46.f, 8.f, FB + 64.f, 26.f, S3::MTarmac, FLinearColor(0.72f, 0.7f, 0.74f), 2, S3::MPlaneTree, 0.5f); Hill(4.f, 44.f, FB + 60.f, 20.f, S3::MTarmac, FLinearColor(0.8f, 0.78f, 0.8f), 2, S3::MPlaneTree, 2.5f);
			Stack(58.f, FB + 34.f, 27.f, 1.1f, true); Stack(-62.f, FB + 30.f, 24.f, 1.f, true);
			Row(-115.f, 115.f, FB + 21.f, 8.f, SD, 1, 1, { Palette()[0], Palette()[1], Palette()[2] }, 10.f, 20.f); Row(-115.f, 115.f, Yh, 8.f, SD, 1, 2, { Palette()[0], Palette()[1], Palette()[2] }, 10.f, 20.f);
			for (float X = 100.f; X > -110.f; X -= 17.f) Smoke(X, Yh + 4.4f, 10.5f, 0.55f, Lin(214, 214, 220), 0.9f);
			break;
		case Nantes: RiverPort(); break;
		case Bordeaux:
			Tower(26.f, FB + 38.f, 3.f, 24.f, S3::MStone, Palette()[0], 22.f, S3::MStone, true); Nave(-8.f, 22.f, FB + 33.f, FB + 43.f, 14.f, 5.f, S3::MStone, S3::MSpireSlate, Palette()[0]);
			Row(-120.f, 118.f, FB + 22.f, 10.f, SA, 3, 4, { Palette()[0], Palette()[1], Palette()[2] }, 12.f, 18.f); RowP(-120.f, 118.f, Yh, 10.f, SA, 3, 4, 12.f, 18.f, -30.f, -36.f);
			break;
		case Toulouse:
			Tower(-22.f, FB + 46.f, 3.6f, 14.f, S3::MBrick, FLinearColor(1.15f, 0.95f, 0.9f), 0.f, S3::MSpireSlate, false); for (int32 k = 0; k < 4; ++k) Tower(-22.f, FB + 46.f, 3.f - k * 0.55f, 18.f + k * 4.f, S3::MBrick, FLinearColor(1.15f, 0.95f, 0.9f), k == 3 ? 6.f : 0.f, S3::MTileRoof, false);
			Nave(-18.f, 14.f, FB + 41.f, FB + 51.f, 12.f, 3.4f, S3::MBrick, S3::MTileRoof, FLinearColor(1.15f, 0.95f, 0.9f));
			RowP(-110.f, 110.f, FB + 30.f, 9.f, SB, 2, 4, 8.f, 14.f); Trees(-110.f, 110.f, FB + 28.f, 8.f, 8.f, S3::MPlaneTree); for (int32 i = 0; i < 3; ++i) Along(PBoat, FVector(-120.f, FB + 23.f, 0), FVector(120.f, FB + 23.f, 0), 2.f, i / 3.f + 0.1f, One, 80.f, 130.f, 5); Trees(-110.f, 110.f, FB + 19.f, 8.f, 8.f, S3::MPlaneTree); RowP(-110.f, 110.f, Yh, 9.f, SB, 2, 3, 8.f, 14.f);
			break;
		case Montpellier: Beach(); break;
		case Etienne:
			Hill(-90.f, 20.f, FB + 66.f, 27.f, S3::MTurf, FLinearColor(0.8f, 0.9f, 0.85f), 22, S3::MPine, 3.f); Hill(0.f, 110.f, FB + 60.f, 21.f, S3::MTurf, One, 20, S3::MPine, 5.f);
			Stack(-40.f, FB + 33.f, 28.f, 1.2f, true); Stack(-33.f, FB + 33.f, 24.f, 1.f, true);
			Row(-110.f, 110.f, FB + 20.f, 10.f, SM, 4, 6, { Palette()[0], Palette()[1], Palette()[2] }, 12.f, 18.f, 4.f); Row(-115.f, 115.f, Yh, 8.f, SD, 1, 2, { Palette()[0] * 1.1f, Palette()[1], One }, 10.f, 18.f);
			break;
		}
		// the street itself, behind the ground
		if (!Waterside())
		{
			People(FVector(-100.f, Yh - 0.7f, 0), FVector(100.f, Yh - 0.7f, 0), 22);
			if (Town == Paris || Town == Bordeaux) Trees(-100.f, 100.f, Yh - 1.1f, 11.f, 6.2f, S3::MPlaneTree); else if (Town != Lens) Trees(-100.f, 100.f, Yh - 1.f, 14.f, 6.f, Town == Marseille ? S3::MPalm : S3::MPlaneTree);
			Lamps(-96.f, 100.f, Yh - 1.2f, 15.f);
			if (Town == Lyon || Town == Bordeaux || Town == Etienne) { Along(PTram, FVector(140.f, Ys + 0.9f, 0), FVector(-140.f, Ys + 0.9f, 0), 8.f, 0.3f, One, 200.f, 70.f); StreetX(Ys, -140.f, 140.f, 4); Along(PTram, FVector(-140.f, Ys - 1.2f, 0), FVector(140.f, Ys - 1.2f, 0), 7.f, 0.55f, One, 200.f, 70.f); }
			else { StreetX(Ys, -140.f, 140.f, Town == Lens ? 3 : 6); Along(PBus, FVector(-140.f, Ys - 1.3f, 0), FVector(140.f, Ys - 1.3f, 0), 6.f, 0.45f, One, 140.f, 70.f); }
			People(FVector(-100.f, FB, 0), FVector(100.f, FB, 0), 20);
		}
		EastSide();
		// the floodlights' light, only where there is a mast to give it (PFGrounds19.cpp's and the old ground's own), and birds going home
		if (S.Ground == S3::GEnglish) { Glow(-64.5f, 47.f, 31.f, 95.f, FLinearColor(0.16f, 0.18f, 0.24f)); Glow(63.5f, 47.f, 31.f, 95.f, FLinearColor(0.16f, 0.18f, 0.24f)); }
		else if (S.Ground == S3::GClassic) { Glow(-77.f, 67.f, 31.f, 95.f, FLinearColor(0.16f, 0.18f, 0.24f)); Glow(77.f, 67.f, 31.f, 95.f, FLinearColor(0.16f, 0.18f, 0.24f)); }
		if (!K.bNight) { Birds(FVector(-120.f, FB + 16.f, 22.f), FVector(120.f, FB + 4.f, 24.f), 9.f, Waterside() ? One : Lin(70, 74, 88)); if (Waterside() || Harbour()) Birds(FVector(120.f, FB + 12.f, 12.f), FVector(-120.f, FB + 8.f, 10.f), 7.f, One); }
	}
	// the big port across the river: a ship alongside, cranes loading it
	void RiverPort()
	{
		const float Yq = FB + 34.f;
		Row(-110.f, 110.f, Yq + 22.f, 10.f, SB, 2, 4, { Palette()[0], Palette()[1], Palette()[2] }, 10.f, 16.f, 0.f);
		static const FLinearColor Bx[5] = { Lin(196, 72, 54), Lin(52, 96, 150), Lin(220, 160, 60), Lin(70, 130, 96), Lin(200, 200, 196) };
		for (float X = 92.f; X > -100.f; X -= 6.6f) { const int32 N = 1 + R.Int(3); for (int32 k = 0; k < N; ++k) K.Box(F, X - 3.f, X + 3.f, Yq + 12.f, Yq + 14.4f, k * 2.6f, k * 2.6f + 2.6f, S3::MContainer, S3::MContainer, S3::MWhite, FitS | FitT, FitS | FitT, 0, Bx[R.Int(5)]); }
		// portal cranes on the quay: legs, a cab, a jib of lattice, the hook going up and down
		for (float X : { 52.f, 18.f, -22.f, -60.f })
		{
			const FLinearColor C = One; const float Y = Yq + 4.f;
			for (float a : { 2.6f, -2.6f }) K.Box(F, X + a - 0.35f, X + a + 0.35f, Y - 0.35f, Y + 0.35f, 0, 9.f, S3::MCraneLat, S3::MCraneLat, S3::MWhite, FitS, FitS, 0, C);
			K.Box(F, X - 3.4f, X + 3.4f, Y - 1.4f, Y + 1.4f, 9.f, 11.6f, S3::MContainer, S3::MContainer, S3::MWhite, 0, 0, 0, Lin(230, 170, 60));
			K.VT(F, Y - 1.42f, X - 2.8f, X - 0.6f, 9.8f, 11.2f, NP, S3::MGlass, FitS | FitT);
			const FVector A(X - 2.f, Y - 1.2f, 11.6f), B(X - 13.f, Y - 1.2f, 25.f); const FVector D = (B - A).GetSafeNormal(); const FVector Up = FVector(D.Z, 0, -D.X).GetSafeNormal() * (D.X < 0 ? -1.f : 1.f);
			K.TPoly(F, A, D, -Up.GetSafeNormal(), FPFStadKit::RectP(0, (B - A).Size(), 0, 1.f), NP, S3::MCraneLat, C);
			K.VT(F, Y - 1.2f, B.X - 0.05f, B.X + 0.05f, 12.f, 25.f, NP, S3::MWhite, 0, Lin(50, 52, 58));
			Along(PHook, FVector(B.X, Y - 1.2f, 3.5f), FVector(B.X, Y - 1.2f, 12.f), 1.2f, R.Unit(), One, 80.f, 220.f, 7, true);
			if (K.bNight) Glow(X, Y, 11.f, 40.f, FLinearColor(0.2f, 0.16f, 0.08f));
		}
		Sail(-8.f, 46.f, Yq - 5.f);
		for (int32 i = 0; i < 2; ++i) Along(PBoat, FVector(-130.f, FB + 20.f + i * 4.f, 0), FVector(130.f, FB + 20.f + i * 4.f, 0), 2.6f, i * 0.5f + 0.2f, One, 80.f, 130.f, 5);
		for (float X = 56.f; X > -60.f; X -= 9.f) { FL L; L.Type = 5; L.Proto = PBoat; L.A = L.B = At(X + R.Range(-1.5f, 1.5f), FB + 10.2f); L.Phase = R.Unit(); L.Col = K.Tint; S.AddLive(K.Layer, L, 80.f, 130.f, 80.f, 20.f); }
		Promenade(false);
	}
	// the ship alongside the far quay
	void Sail(float X0, float X1, float Y)
	{
		K.Box(F, X1 - 11.f, X1 - 3.f, Y + 0.6f, Y + 5.f, 6.f, 14.f, S3::MPanel, S3::MPanel, S3::MWhite, 0, 0, 0, Lin(250, 250, 248)); for (float Z : { 8.f, 10.4f, 12.2f }) K.VT(F, Y + 0.58f, X1 - 10.4f, X1 - 3.6f, Z, Z + 0.9f, NP, S3::MGlass, 0); K.Box(F, X1 - 7.f, X1 - 4.6f, Y + 2.f, Y + 4.f, 14.f, 17.5f, S3::MWhite, S3::MWhite, S3::MWhite, 0, 0, 0, Lin(190, 60, 48)); Smoke(X1 - 5.8f, Y + 3.f, 17.5f, 1.2f, Lin(170, 170, 178), 0.8f);
		static const FLinearColor Bx[4] = { Lin(196, 72, 54), Lin(52, 96, 150), Lin(220, 160, 60), Lin(70, 130, 96) };
		for (float X = X1 - 15.f; X > X0 + 6.f; X -= 6.4f) for (int32 k = 0; k < 2; ++k) K.Box(F, X - 3.f, X + 3.f, Y + 1.f, Y + 4.6f, 6.f + k * 2.6f, 8.6f + k * 2.6f, S3::MContainer, S3::MContainer, S3::MWhite, FitS | FitT, FitS | FitT, 0, Bx[R.Int(4)]);
		K.TPoly(F, FVector(0, Y, 6.f), FVector(1, 0, 0), FVector(0, 0, -1), { FVector2D(X0 - 3.f, -1.f), FVector2D(X1, 0), FVector2D(X1 - 1.f, 6.f), FVector2D(X0 + 1.5f, 6.f) }, NP, S3::MHull, Lin(96, 110, 140), 1.f, FitT); K.HT(F, 6.f, X0, X1, Y, Y + 5.5f, S3::MWhite, 0, Lin(150, 90, 70));
	}
	// the walk along the water right behind the low far stand
	void Promenade(bool bBeach)
	{
		const float Yr = FB + (bBeach ? 4.8f : 7.6f);
		if (!bBeach) K.VT(F, Yr, -120.f, 120.f, 0.f, 1.1f, NP, S3::MRailing, FitT);
		People(FVector(-90.f, Yr - 1.f, 0), FVector(90.f, Yr - 1.f, 0), 24);
		Lamps(-92.f, 96.f, Yr - 1.4f, 16.f);
		Trees(-90.f, 92.f, Yr - 1.7f, 16.f, 7.5f, bBeach ? S3::MPalm : S3::MPlaneTree);
		for (float X : { 41.f, 24.f, -17.f, -36.f, -49.f }) Billboard(X, Yr - 2.2f, 0.f, 2.7f, S3::MStall);
		People(FVector(-90.f, Yr - 3.f, 0), FVector(90.f, Yr - 3.f, 0), 24);
	}
	void Beach()
	{
		Hill(-130.f, -40.f, FB + 78.f, 12.f, S3::MTurf, FLinearColor(0.78f, 0.86f, 0.9f), 14, S3::MPine, 2.f);
		for (int32 i = 0; i < 4; ++i) Along(PSail, FVector(130.f, FB + 64.f - i * 12.f, 0), FVector(-130.f, FB + 60.f - i * 12.f, 0), 2.2f + i * 0.5f, i * 0.27f + 0.1f, One, 80.f, 130.f, 5);
		for (int32 i = 0; i < 2; ++i) Along(PSail, FVector(-130.f, FB + 19.f + i * 3.f, 0), FVector(130.f, FB + 19.f + i * 3.f, 0), 3.f, i * 0.5f + 0.3f, One, 80.f, 130.f, 5);
		// parasols and towels on the sand
		static const FLinearColor Pc[4] = { Lin(214, 60, 52), Lin(52, 110, 176), Lin(236, 190, 70), Lin(240, 240, 232) };
		for (float Y : { FB + 10.2f, FB + 7.6f }) for (float X = 84.f; X > -86.f; X -= R.Range(3.2f, 6.f))
		{
			const FLinearColor A = Pc[R.Int(4)]; K.HT(F, 0.02f, X + 0.6f, X + 1.4f, Y - 1.f, Y + 0.8f, S3::MWhite, 0, Pc[R.Int(4)]);
			K.VT(F, Y, X - 0.04f, X + 0.04f, 0.f, 2.1f, NP, S3::MWhite, 0, Lin(230, 230, 226));
			for (int32 k = 0; k < 6; ++k) { const float a0 = -PI + k * PI / 3, a1 = a0 + PI / 3; K.Solid(F, FVector(X, Y, 2.5f), FVector(X + FMath::Cos(a0) * 1.3f, Y + FMath::Sin(a0) * 1.3f, 1.95f), FVector(X + FMath::Cos(a1) * 1.3f, Y + FMath::Sin(a1) * 1.3f, 1.95f), FVector(X, Y, 2.5f), FVector(0, 0, 1), (k & 1) ? Pc[3] : A, k < 3 ? 0.92f : 1.05f); }
		}
		Promenade(true);
	}
	void EastSide()
	{
		const float Xh = EB + 7.4f, Xs = EB + 4.f;
		K.Tint = K.TownTint;
		if (Harbour())
		{
			// the old harbour behind the open end: rows of boats at their moorings, a fort, masts everywhere
			Tower(EB + 44.f, 6.f, 5.f, 13.f, S3::MStone, FLinearColor(1.f, 0.9f, 0.78f), 0.f, S3::MStone, false); Flag(EB + 44.f, 6.f, 13.f, 5.f);
			for (float X = EB + 34.f; X > EB + 9.f; X -= 8.f)
			{
				for (float Y = FB - 2.f; Y > -70.f; Y -= 4.4f) { FL L; L.Type = 5; L.Proto = PBoat; L.A = L.B = At(X + R.Range(-0.6f, 0.6f), Y + R.Range(-0.7f, 0.7f)); L.Phase = R.Unit(); L.Col = K.Tint; S.AddLive(K.Layer, L, 80.f, 130.f, 80.f, 20.f); }
				K.Strip(X - 3.6f, X - 3.f, -72.f, FB, Lin(150, 124, 92));
			}
			for (float Y = FB - 4.f; Y > -60.f; Y -= 10.f) { Billboard(EB + 6.6f, Y, 0, 8.f, S3::MPalm); Lamp(EB + 7.2f, Y - 5.f); }
			People(FVector(EB + 5.4f, -60.f, 0), FVector(EB + 5.4f, FB, 0), 22);
			for (float Y : { 30.f, 14.f, -9.f, -24.f }) Billboard(EB + 3.6f, Y, 0, 2.7f, S3::MStall);
			People(FVector(EB + 2.f, -60.f, 0), FVector(EB + 2.f, FB, 0), 22);
			return;
		}
		ColP(Xh, -90.f, FB - 1.f, 9.f, Style(), Town == Denis ? 4 : Town == Lens ? 1 : Town == Etienne ? 1 : 2, Town == Denis ? 6 : Town == Lens || Town == Etienne ? 2 : 4, 12.f, 20.f);
		if (Town == Lens || Town == Etienne) for (float Y = FB - 8.f; Y > -70.f; Y -= 19.f) Smoke(Xh + 4.f, Y, 9.5f, 0.55f, Lin(214, 214, 220), 0.9f);
		People(FVector(Xh - 0.8f, -80.f, 0), FVector(Xh - 0.8f, FB, 0), 14);
		for (float Y = FB - 6.f; Y > -80.f; Y -= 14.f) { Billboard(Xh - 1.f, Y, 0, 6.f, Town == Montpellier ? S3::MPalm : S3::MPlaneTree); Lamp(Xh - 1.f, Y - 7.f); }
		StreetY(Xs, -100.f, FB + 1.f, 4);
		People(FVector(EB + 0.6f, -80.f, 0), FVector(EB + 0.6f, FB, 0), 14);
	}
	// ------------------------------------------------------------------------ the west and the near side: the backs of the houses, seen over the stands
	void WestSide()
	{
		K.Tint = K.TownTint;
		const float Xs = -WB - 4.f, Xh = -WB - 17.f;
		StreetY(Xs, -100.f, FB + 1.f, 4);
		for (float Y = FB - 8.f; Y > -70.f; Y -= 14.f) { Billboard(-WB - 0.8f, Y, 0, 6.f, Waterside() || Harbour() ? S3::MPine : S3::MPlaneTree); }
		People(FVector(-WB - 0.6f, -70.f, 0), FVector(-WB - 0.6f, FB, 0), 14);
		ColP(Xh, -70.f, FB - 4.f, 9.f, Style(), Town == Denis ? 3 : 1, Town == Denis ? 4 : 2, 12.f, 20.f);
	}
	void NearSide()
	{
		K.Tint = K.TownTint;
		People(FVector(-80.f, -53.5f, 0), FVector(80.f, -53.5f, 0), 24);
		Trees(-84.f, 84.f, -54.6f, 12.f, 5.5f, Waterside() || Harbour() ? S3::MPine : S3::MPlaneTree);
		StreetX(-58.3f, -140.f, 140.f, 6); Along(PBus, FVector(-140.f, -59.6f, 0), FVector(140.f, -59.6f, 0), 6.f, 0.2f, One, 140.f, 70.f);
		Lamps(-90.f, 92.f, -62.f, 16.f);
		RowP(-100.f, 100.f, -78.f, 9.f, Style(), Town == Denis || Town == Paris || Town == Bordeaux ? 2 : 1, 2, 10.f, 18.f);
	}
};

void FPFStadium3D::CityGround(FPFStadKit& K) { FPFCity19(K, *this).Ground(); }
void FPFStadium3D::CityFar(FPFStadKit& K) { FPFCity19 C(K, *this); C.FarSide(); CityProtos[0] = C.PCarE; CityProtos[1] = C.PCarW; CityProtos[2] = C.PCarN; CityProtos[3] = C.PBus; }
void FPFStadium3D::CityWest(FPFStadKit& K) { FPFCity19 C(K, *this); C.PCarE = CityProtos[0]; C.PCarW = CityProtos[1]; C.PCarN = CityProtos[2]; C.PBus = CityProtos[3]; C.WestSide(); }
void FPFStadium3D::CityNear(FPFStadKit& K) { FPFCity19 C(K, *this); C.PCarE = CityProtos[0]; C.PCarW = CityProtos[1]; C.PCarN = CityProtos[2]; C.PBus = CityProtos[3]; C.NearSide(); }
