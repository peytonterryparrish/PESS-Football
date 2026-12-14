// COUPE 98 v0.19 - the host towns' own grounds (switch grounds19) and the moving things outside them.
//
// Off: every town has the v0.10 ground of PFStadium3D.cpp. On, by town:
//   saint-denis, toulouse      BOWL      a closed modern bowl: two tiers all round with mitred corners under a white ring roof
//   marseille, lyon            CONCRETE  an old concrete bowl, one long rake, its east end left open: a low standing terrace
//                                        and the town over the wall
//   lens, saint-etienne        ENGLISH   four separate stands close to the line, standing ends, a gabled main stand, open
//                                        corners with the floodlights in them and the houses right behind
//   nantes, montpellier        SEASIDE   the far side is five steps, a little pavilion and the water behind it
//   paris, bordeaux            CITY      a low iron-roofed stand along the street, the tall houses looking over it
// The same rules as before: the projection of the pitch, texels locked to the world, painter's order, and nothing on the
// near or west side tall enough to cover the grass.
#include "PFStadiumKit.h"
#include "PFFans19.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Misc/CommandLine.h"

namespace
{
	bool Grounds19() { static const bool b = PF::Ship(TEXT("grounds19")); return b; }
	bool City19() { static const bool b = PF::Ship(TEXT("city19")); return b; }
	// v0.25 stone25 (owner: "in the corners of the stadiums some of the sponsorship banners were getting cut off ... by the stone"): no run of boards goes
	// in behind a corner's wall (a board of its own stands in front of each slanted one), and the wall round the pitch has no holes left in it
	bool Stone25() { static const bool b = PF::Ship(TEXT("stone25")); return b; }
	bool Weather19On() { static const bool b = PF::Ship(TEXT("weather19")); return b; }
}

void FPFStadium3D::SetPlace(const FString& InVenue, int32 InWeather)
{
	Venue = InVenue; Weather = InWeather; Ground = GClassic;
	bCity = City19() && !Venue.IsEmpty();
	if (!Grounds19() || Venue.IsEmpty()) return;
	static const TMap<FString, EGround> By = {
		{ TEXT("saint-denis"), GBowl }, { TEXT("toulouse"), GBowl }, { TEXT("marseille"), GConcrete }, { TEXT("lyon"), GConcrete },
		{ TEXT("lens"), GEnglish }, { TEXT("saint-etienne"), GEnglish }, { TEXT("nantes"), GSeaside }, { TEXT("montpellier"), GSeaside },
		{ TEXT("paris"), GCityGround }, { TEXT("bordeaux"), GCityGround } };
	if (const EGround* G = By.Find(Venue)) Ground = *G;
	int32 Force = -1; if (FParse::Value(FCommandLine::Get(), TEXT("pfground="), Force)) Ground = EGround(FMath::Clamp(Force, 0, 5));   // test: 1 bowl .. 5 city, 0 the old one
}

bool FPFStadium3D::AnyNew() const { return Grounds19() || City19() || Weather19On() || PFFans19::On(); }

void FPFStadium3D::MakeChunks()
{
	for (int32 L = 0; L < LNum; ++L)
	{
		Chunks[L].Reset();
		for (int32 i = 0; i < Ops[L].Num(); i += 32)
		{
			FChunk C{ FVector2f(1e9f, 1e9f), FVector2f(-1e9f, -1e9f) };
			for (int32 k = i; k < FMath::Min(i + 32, Ops[L].Num()); ++k) { const FOp& O = Ops[L][k]; C.Lo = FVector2f(FMath::Min(C.Lo.X, O.Lo.X), FMath::Min(C.Lo.Y, O.Lo.Y)); C.Hi = FVector2f(FMath::Max(C.Hi.X, O.Hi.X), FMath::Max(C.Hi.Y, O.Hi.Y)); }
			Chunks[L].Add(C);
		}
	}
}

int32 FPFStadium3D::AddProto(FPFStadKit& K, const TFunctionRef<void()>& Make)
{
	const int32 Was = K.Layer; K.Layer = LProto; Ops[LProto].Reset();
	Make();
	const FVector2f O = FVector2f(K.Pv.ToAtlas(FVector::ZeroVector));
	for (FOp& Op : Ops[LProto]) { for (FVector2f& P : Op.P) P -= O; Op.Lo -= O; Op.Hi -= O; }
	K.Layer = Was;
	Protos.Add(MoveTemp(Ops[LProto])); Ops[LProto].Reset();
	return Protos.Num() - 1;
}

void FPFStadium3D::AddLive(int32 InLayer, const FLive& L, float PadL, float PadT, float PadR, float PadB)
{
	FOp Op; Op.Kind = KLive; Op.Idx = Live.Add(L);
	FLive& N = Live.Last(); N.Len = FMath::Max(1.f, FVector2f::Distance(N.A, N.B));
	Op.Lo = FVector2f(FMath::Min(L.A.X, L.B.X) - PadL, FMath::Min(L.A.Y, L.B.Y) - PadT);
	Op.Hi = FVector2f(FMath::Max(L.A.X, L.B.X) + PadR, FMath::Max(L.A.Y, L.B.Y) + PadB);
	Op.Col = FLinearColor::White;
	Ops[InLayer].Add(Op);
}

// ------------------------------------------------------------------------------------------------ drawing what moves
void FPFStadium3D::DrawLive(const FLive& L, const FVector2f& T0, float Zoom, float FanScale, const FPFCrowdView& Crowd, float Now, TArray<FCanvasUVTri>& Tris) const
{
	const float Ps = AtlasPerSpritePx * Zoom;   // a sprite pixel on the screen here
	auto Quad = [&](const FVector2D& P0, const FVector2D& P1, int32 Tile, float x0, float y0, float x1, float y1, const FLinearColor& Col)
	{
		const FTile& T = Tiles[Tile];
		const FVector2D U0((T.X + x0) / SheetW, (T.Y + y0) / SheetH), U1((T.X + x1) / SheetW, (T.Y + y1) / SheetH);
		FCanvasUVTri A, B;
		A.V0_Pos = P0; A.V1_Pos = FVector2D(P1.X, P0.Y); A.V2_Pos = P1; A.V0_UV = U0; A.V1_UV = FVector2D(U1.X, U0.Y); A.V2_UV = U1;
		B.V0_Pos = P0; B.V1_Pos = P1; B.V2_Pos = FVector2D(P0.X, P1.Y); B.V0_UV = U0; B.V1_UV = U1; B.V2_UV = FVector2D(U0.X, U1.Y);
		A.V0_Color = A.V1_Color = A.V2_Color = B.V0_Color = B.V1_Color = B.V2_Color = Col;
		Tris.Add(A); Tris.Add(B);
	};
	float T = FMath::Frac(Now * L.Speed / L.Len + L.Phase);
	bool bBackWay = false;
	if (L.bPingPong) { const float Q = T * 2.f; bBackWay = Q > 1.f; T = Q > 1.f ? 2.f - Q : Q; T = T * T * (3.f - 2.f * T); }
	const FVector2f At = FMath::Lerp(L.A, L.B, T);
	const FVector2D S0 = FVector2D((At - T0) * Zoom);
	const FVector2D S(FMath::RoundToFloat(S0.X), FMath::RoundToFloat(S0.Y));
	switch (L.Type)
	{
	case 0: case 5: case 7:
	{
		if (!Protos.IsValidIndex(L.Proto)) return;
		FVector2D O = S;
		if (L.Type == 5) O.Y += FMath::RoundToFloat(FMath::Sin(Now * 1.1f + L.Phase * 20.f) * 0.9f * Ps);
		for (const FOp& Op : Protos[L.Proto])
		{
			const FLinearColor Col = Op.Idx == 1 ? Op.Col * L.Col : Op.Col;
			FCanvasUVTri A; A.V0_Pos = O + FVector2D(Op.P[0] * Zoom); A.V1_Pos = O + FVector2D(Op.P[1] * Zoom); A.V2_Pos = O + FVector2D(Op.P[2] * Zoom);
			A.V0_UV = FVector2D(Op.UV[0]); A.V1_UV = FVector2D(Op.UV[1]); A.V2_UV = FVector2D(Op.UV[2]); A.V0_Color = A.V1_Color = A.V2_Color = Col; Tris.Add(A);
			if (Op.N == 4) { FCanvasUVTri B = A; B.V1_Pos = A.V2_Pos; B.V1_UV = A.V2_UV; B.V2_Pos = O + FVector2D(Op.P[3] * Zoom); B.V2_UV = FVector2D(Op.UV[3]); Tris.Add(B); }
		}
		return;
	}
	case 1:
	{
		// a walker: four steps, from the front when he comes down the screen, from behind when he goes up it
		const FVector2f D = (L.B - L.A) * (bBackWay ? -1.f : 1.f);
		const bool bUp = D.Y < -FMath::Abs(D.X) * 0.12f, bRight = D.X > 0.f;
		const int32 Who = int32(L.Hash % 8u), Fr = int32(Now * 5.2f + (L.Hash >> 8 & 7) * 0.13f) & 3;
		const int32 Row = (Who / 4) * 2 + (bUp ? 1 : 0), Col = (Who % 4) * 4 + Fr;
		const bool bFlip = bUp ? !bRight : bRight;
		const float Sc = Ps * L.Scale;
		const FVector2D P0(S.X - FMath::RoundToFloat(32.f * Sc), S.Y - FMath::RoundToFloat(79.f * Sc)), P1(P0.X + FMath::RoundToFloat(64.f * Sc), P0.Y + FMath::RoundToFloat(80.f * Sc));
		Quad(P0, P1, MWalkers, (Col + (bFlip ? 1 : 0)) * 64.f, Row * 80.f, (Col + (bFlip ? 0 : 1)) * 64.f, (Row + 1) * 80.f, L.Col);
		return;
	}
	case 6:
		if (!(Crowd.bGoal && Crowd.GoalX != 0.f && FMath::Sign(Crowd.GoalX) == FMath::Sign(L.Col.A))) return;   // a flare behind the goal that was scored in
	case 2:
	{
		const bool bFlare = L.Type == 6;
		const int32 N = bFlare ? 11 : 8;
		for (int32 i = 0; i < N; ++i)
		{
			const float Age = FMath::Frac(Now * (bFlare ? 0.42f : 0.085f * L.Speed) + float(i) / N + L.Phase);
			const float Rise = (bFlare ? 46.f : 64.f) * L.Scale, Wind = (bFlare ? 14.f : 34.f) * L.Scale;
			const float X = S.X + (Wind * Age * Age + FMath::Sin(Age * 9.f + i * 2.1f) * 2.5f * (0.3f + Age)) * Ps, Y = S.Y - Rise * FMath::Pow(Age, 0.8f) * Ps;
			const float R = FMath::Max(3.f, FMath::RoundToFloat((4.f + 11.f * Age) * L.Scale)) * Ps;
			const int32 Fr = FMath::Clamp(int32(Age * 4.f), 0, 3);
			FLinearColor Col = bFlare ? FMath::Lerp(FLinearColor(1.f, 0.16f, 0.06f), FLinearColor(0.62f, 0.2f, 0.2f), Age) : L.Col;
			Col.A = 1.f;
			const FVector2D P0(FMath::RoundToFloat(X - R), FMath::RoundToFloat(Y - R));
			Quad(P0, P0 + FVector2D(FMath::RoundToFloat(2.f * R), FMath::RoundToFloat(2.f * R)), MSmokeA, Fr * 24.f, 0, Fr * 24.f + 24.f, 24.f, Col);
		}
		if (bFlare)
		{
			const float R = FMath::RoundToFloat((3.f + (int32(Now * 14.f + L.Hash) & 1)) * Ps);
			Quad(S - FVector2D(R, R), S + FVector2D(R, R), MSmokeA, 0, 0, 24.f, 24.f, FLinearColor(2.4f, 1.7f, 1.1f));
		}
		return;
	}
	case 3:
	{
		const int32 Fr = int32(Now * 7.f + (L.Hash & 3)) & 3;
		const float Sc = Ps * L.Scale;
		Quad(S, S + FVector2D(FMath::RoundToFloat(40.f * Sc), FMath::RoundToFloat(26.f * Sc)), L.Tile >= 0 ? L.Tile : MTricolore, Fr * 40.f, 0, Fr * 40.f + 40.f, 26.f, L.Col);
		return;
	}
	case 4:
	{
		for (int32 i = 0; i < 7; ++i)
		{
			const int32 Sd = (i & 1) ? 1 : -1, Rk = (i + 1) / 2;
			const FVector2D P(S.X + (-Rk * 13.f + FMath::Sin(Now * 0.7f + i) * 2.f) * Ps * FMath::Sign(L.B.X - L.A.X), S.Y + (Sd * Rk * 7.f + FMath::Sin(Now * 1.3f + i * 2.f) * 2.f) * Ps);
			const int32 Fr = int32(Now * 8.f + i * 1.7f) & 3;
			const FVector2D P0(FMath::RoundToFloat(P.X), FMath::RoundToFloat(P.Y));
			const bool bL = L.B.X < L.A.X;
			Quad(P0, P0 + FVector2D(FMath::RoundToFloat(14.f * Ps), FMath::RoundToFloat(10.f * Ps)), MBird, Fr * 14.f + (bL ? 14.f : 0.f), 0, Fr * 14.f + (bL ? 0.f : 14.f), 10.f, L.Col);
		}
		return;
	}
	default: return;
	}
}

void FPFStadium3D::DrawGlow(UCanvas* C, const FGlow& G, const FVector2f& T0, float Zoom) const
{
	if (!GlowTex || !GlowTex->GetResource()) return;
	const FVector2D S = FVector2D((G.At - T0) * Zoom);
	const float R = FMath::RoundToFloat(G.R * Zoom);
	FCanvasTileItem T(FVector2D(FMath::RoundToFloat(S.X - R), FMath::RoundToFloat(S.Y - R)), GlowTex->GetResource(), FVector2D(2.f * R, 2.f * R), G.Col);
	T.BlendMode = SE_BLEND_Additive;
	C->DrawItem(T);
}

// ------------------------------------------------------------------------------------------------ the grounds
struct FPFGrounds19
{
	using S3 = FPFStadium3D;
	FPFStadKit& K; FPFStadium3D& S;
	enum { FitS = 1, FitT = 2, FlipS = 4, Unlit = 8 };
	const FLinearColor One = FLinearColor::White;
	const FVector NP = FPFStadKit::NToPitch, NO = FPFStadKit::NOut, NU = FPFStadKit::NUNeg;
	uint8 Home() { uint8 F; do F = uint8(K.Rng.Int(20)); while (Away(F)); return F; }
	bool Away(int32 F) const { return F == 5 || F == 8 || (S.AwaySlots == 6 && (F == 11 || F == 14 || F == 2 || F == 17)); }
	uint8 AwayPick() { static const uint8 A6[] = { 5, 8, 11, 14, 2, 17 }, A2[] = { 5, 8, 5, 8, 5, 8, 11, 14 }; return S.AwaySlots == 6 ? A6[K.Rng.Int(6)] : A2[K.Rng.Int(8)]; }

	void PitchWall(const FPFFr& F, float U0, float U1, float W, int32 M = S3::MWallGreen)
	{
		K.VT(F, W, U0, U1, 0.f, 1.1f, NP, M);
		K.HT(F, 1.1f, U0, U1, W, W + 0.15f, S3::MCoping, FitT);
	}
	// the same wall on the west and the near side: there the camera sees the outside of it
	void BackWall(const FPFFr& F, float U0, float U1, float W, int32 M)
	{
		K.HT(F, 1.1f, U0, U1, W, W + 0.15f, S3::MCoping, FitT);
		K.VT(F, W + 0.15f, U0, U1, 0.f, 1.1f, NO, M);
	}
	void Banners(const FPFFr& F, float W, std::initializer_list<float> Us) { for (float U : Us) K.VT(F, W - 0.02f, U - 1.3f, U + 1.3f, 0.15f, 1.1f, NP, S3::MBanner, FitS | FitT); }
	// a roof whose front and back edges run different lengths (the mitred ring); its fascia; lamps under its front
	void RoofTrap(const FPFFr& F, float Wf, float Wb, float Zf, float Zb, float U0f, float U1f, float U0b, float U1b, int32 M, bool bLamps)
	{
		const FVector Td = FVector(0, Wb - Wf, Zb - Zf).GetSafeNormal(); const float Len = FVector(0, Wb - Wf, Zb - Zf).Size();
		FVector N = FVector::CrossProduct(FVector(1, 0, 0), Td).GetSafeNormal(); if (N.Z < 0) N = -N;
		K.TPoly(F, FVector(0, Wf, Zf), FVector(1, 0, 0), Td, { FVector2D(U0f, 0), FVector2D(U1f, 0), FVector2D(U1b, Len), FVector2D(U0b, Len) }, N, M, One, 1.f, 0);
		if (FMath::Abs(U0f - U0b) < 0.1f) K.ET(F, U0f, Wf, Wb, FMath::Min(Zb, Zf) - 0.9f, Zf, NU, S3::MFascia, FitS | FitT, One, 0.85f);
		K.VT(F, Wf, U0f, U1f, Zf - 1.0f, Zf, NP, S3::MFascia, FitT);
		if (bLamps) K.RoofLamps(F, U0f + 0.5f, U1f - 0.5f, Wf - 0.4f, Zf - 1.0f);
	}
	// the outside of a stand seen from behind: a wall with ribs or brick, gates, windows, the club band
	void Facade(const FPFFr& F, float W, float U0, float U1, float TopZ, int32 M, float Step, bool bRibs)
	{
		K.HT(F, TopZ, U0, U1, W - 0.3f, W, S3::MCoping, FitT);
		K.VT(F, W, U0, U1, 0.f, TopZ, NO, M, 0, One, 1.f, true);
		for (float U = U0 + Step * 0.5f; U < U1 - 3.f; U += Step) K.VT(F, W + 0.02f, U, U + 2.1f, 0.f, 2.7f, NO, S3::MGate, FitS | FitT);
		for (float U = U0 + Step; U < U1 - 3.f; U += Step) for (float Z = 4.f; Z + 1.4f < TopZ - 0.8f; Z += 3.2f) K.VT(F, W + 0.02f, U, U + 1.4f, Z, Z + 1.1f, NO, S3::MWindow, FitS | FitT);
		K.VT(F, W + 0.01f, U0, U1, TopZ - 0.7f, TopZ - 0.1f, NO, S3::MFascia, FitT);
		if (bRibs) for (float U = U0 + 2.f; U < U1 - 1.f; U += Step * 0.5f) { K.Box(F, U - 0.3f, U + 0.3f, W, W + 0.9f, 0.f, TopZ - 0.75f, S3::MRibs, S3::MRibs, S3::MCoping, FitS, FitS, FitS | FitT); K.VT(F, W + 0.9f, U - 0.3f, U + 0.3f, 0.f, TopZ - 0.75f, NO, S3::MRibs, FitS); }
	}
	void Photographers(bool bEast)
	{
		const bool b19 = PFFans19::On() && K.S.Tiles[S3::MCrew0].H == 80;
		auto Guards = [&](float Side) { if (b19) for (int32 k = 0; k < 2; ++k) K.AddSprite(FVector(bEast ? 57.2f : -57.2f, Side > 0.f ? 29.f - k * 9.f : -20.f - k * 9.f, 0.f), S3::MCrew0 + 6 + ((k + (Side > 0.f)) % 3) * 2 + (bEast ? 1 : 0), false); };
		Guards(1.f);
		for (int32 i = 6; i >= 0; --i)
		{
			const float Y = bEast ? (i < 3 ? -11.f : 5.f) + (i % 4) * 2.1f + K.Rng.Range(-0.3f, 0.3f) : (i < 3 ? 11.f : -5.f) - (i % 4) * 2.1f + K.Rng.Range(-0.3f, 0.3f);
			if (FMath::Abs(Y) < 4.5f) continue;
			K.AddSprite(FVector((bEast ? 57.f : -57.f) + K.Rng.Range(-0.2f, 0.3f), Y, 0.f), b19 ? S3::MCrew0 + K.Rng.Int(3) * 2 + (bEast ? 0 : 1) : S3::MPhoto0 + K.Rng.Int(S3::NPhoto), bEast);
		}
		Guards(-1.f);
	}
	void Tunnel(const FPFFr& F, float W, float U)
	{
		K.Box(F, U - 2.4f, U + 2.4f, W - 0.15f, W + 2.4f, 0.f, 2.45f, S3::MFascia, S3::MFascia, S3::MRoof, FitT, FitT, 0);
		K.VT(F, W - 0.16f, U - 1.7f, U + 1.7f, 0.f, 2.05f, NP, S3::MTunnel, FitS | FitT);
	}
	void Columns(const FPFFr& F, float U0, float U1, float Step, float W, float Z)
	{ for (float U = U0; U <= U1 + 0.01f; U += Step) K.Box(F, U - 0.18f, U + 0.18f, W - 0.36f, W, 0.f, Z, S3::MSteel, S3::MSteel, S3::MSteel, FitS, FitS, FitS | FitT); }

	// ---------------------------------------------------------------- the closed modern bowl
	void Bowl()
	{
		const float Q = 0.41421f;
		static const FPFFr NE{ FVector(-0.70711, 0.70711, 0), FVector(0.70711, 0.70711, 0) }, NW{ FVector(0.70711, 0.70711, 0), FVector(-0.70711, 0.70711, 0) };
		auto Rows = [&](TArray<FPFRow>& R, float W0)
		{
			FPFStadKit::RowsFrom(R, W0, 1.1f, 18, 0.8f, 0.45f, 1.1f);
			FPFStadKit::RowsFrom(R, W0 + 14.4f, R.Last().Z + 2.6f, 13, 0.8f, 0.56f, 2.6f);
			R[18].bFascia = true;
			for (int32 k = 0; k < R.Num(); ++k) if (k >= 24) R[k].Shade = 0.74f; else if (k >= 14 && k < 18) R[k].Shade = 0.82f;
		};
		const float RoofAt = 18.6f;   // the ring's inner edge, metres behind the front row
		auto Ring = [&](const FPFStand& St, float W0, TFunctionRef<FVector2f(float)> Ext)
		{
			const float Zr = St.Rows.Last().Z + 3.4f, Back = 14.4f + 13 * 0.8f + 1.2f;
			const FVector2f A = Ext(RoofAt), B = Ext(Back);
			RoofTrap(*St.F, W0 + RoofAt, W0 + Back, Zr, Zr + 1.6f, A.X, A.Y, B.X, B.Y, S3::MRoofWhite, true);
		};
		auto Vom = [](int32 k, float U) { if (k < 8 || k > 10) return false; return FMath::Abs(FMath::Frac((U + 300.f) / 23.f) - 0.5f) < 0.052f; };
		// the far stand
		{
			FPFStand St; St.F = K.Far; St.U0 = -66.f; St.U1 = 66.f; St.FlagRate = 0.014f; Rows(St.Rows, 37.6f);
			auto Ext = [&](float D) { return FVector2f(-54.f - Q * D, 54.f + Q * D); };
			St.RowU = [&](int32 k) { return Ext(St.Rows[k].W - 37.6f); };
			St.NoSeat = [](int32 k, float U) { return k <= 2 && FMath::Abs(U) < 2.7f; };
			St.DarkAt = Vom; St.Pick = [&](int32, float) { return Home(); };
			St.After = [&](int32 k) { if (k == 0) Tunnel(*K.Far, 37.45f, 0.f); };
			const float Bw = St.Rows.Last().W + 0.8f; K.VT(*K.Far, Bw, -64.f, 64.f, St.Rows.Last().Z, St.Rows.Last().Z + 2.6f, NP, S3::MGlass, 0, One, 0.8f, true);
			K.BuildStand(St); Ring(St, 37.6f, Ext);
			PitchWall(*K.Far, -54.f, 54.f, 37.45f, S3::MPanel); Banners(*K.Far, 37.45f, { -44.f, -30.f, -16.f, 18.f, 32.f, 46.f });
			K.Boards(*K.Far, Stone25() ? -54.f : -57.f, Stone25() ? 54.f : 57.f, 36.05f);
		}
		// the two corners on the far side (their rows meet the neighbours' on the mitre)
		auto Corner = [&](const FPFFr& F, int32 Ix)
		{
			FPFStand St; St.F = &F; St.U0 = -34.f; St.U1 = 3.f; St.Ix = Ix; Rows(St.Rows, 64.77f);
			auto Ext = [&](float D) { return FVector2f((-27.2f - 0.5858f * D) * 0.70711f, (-16.4f + 0.5858f * D) * 0.70711f); };
			St.RowU = [&](int32 k) { return Ext(St.Rows[k].W - 64.77f); };
			St.Pick = [&](int32, float) { return Home(); };
			K.BuildStand(St); Ring(St, 64.77f, Ext);
			const FVector2f A = Ext(0.f); PitchWall(F, A.X, A.Y, 64.62f, S3::MPanel);
			if (Stone25()) K.Boards(F, -18.6f, -12.5f, 63.2f);
		};
		Corner(NE, 0);
		Corner(NW, 0);
		// the east end, the away fans in its north half
		{
			FPFStand St; St.F = K.East; St.U0 = -39.f; St.U1 = 44.f; St.FlagRate = 0.016f; Rows(St.Rows, 59.4f);
			auto Ext = [&](float D) { return FVector2f(-39.f, 32.2f + Q * D); };
			St.RowU = [&](int32 k) { return Ext(St.Rows[k].W - 59.4f); };
			St.DarkAt = Vom; St.Pick = [&](int32, float U) { return U > 8.f ? AwayPick() : Home(); };
			St.NoSeat = [&](int32 k, float U) { return S.AwaySlots == 6 && k < 18 && U > 7.f && U < 9.6f; };
			const float Bw = St.Rows.Last().W + 0.8f; K.VT(*K.East, Bw, -39.f, 42.f, St.Rows.Last().Z, St.Rows.Last().Z + 2.6f, NP, S3::MGlass, 0, One, 0.8f, true);
			K.BuildStand(St); Ring(St, 59.4f, Ext);
			const float Zr = St.Rows.Last().Z + 3.4f;
			K.Gable(St, 59.4f + RoofAt, Zr, Zr + 1.6f, 59.4f + 26.f, NU);
			K.BigScreen(*K.East, 0.f, 59.4f + RoofAt + 1.f, Zr);
			PitchWall(*K.East, -39.f, 32.2f, 59.25f, S3::MPanel); Banners(*K.East, 59.25f, { -30.f, -14.f, 14.f, 26.f });
			K.Boards(*K.East, Stone25() ? -38.f : -37.f, Stone25() ? 31.f : 35.f, 58.05f);
			Photographers(true);
		}
		// the west end, the same from behind: its outside is ribs and glass
		{
			Photographers(false);
			K.Boards(*K.West, Stone25() ? -38.f : -37.f, Stone25() ? 31.f : 35.f, 58.05f);
			FPFStand St; St.F = K.West; St.U0 = -39.f; St.U1 = 44.f; St.bBack = true; Rows(St.Rows, 59.4f);
			auto Ext = [&](float D) { return FVector2f(-39.f, 32.2f + Q * D); };
			St.RowU = [&](int32 k) { return Ext(St.Rows[k].W - 59.4f); };
			St.DarkAt = Vom; St.Pick = [&](int32, float) { return Home(); };
			K.BuildStand(St); Ring(St, 59.4f, Ext);
			const float Zr = St.Rows.Last().Z + 3.4f, Bw = St.Rows.Last().W + 2.f;
			K.Gable(St, 59.4f + RoofAt, Zr, Zr + 1.6f, Bw, NU);
			Facade(*K.West, Bw, -39.f, 43.f, St.Rows.Last().Z + 2.4f, S3::MGlass, 12.f, true);
		}
	}

	// ---------------------------------------------------------------- the old concrete bowl with an open end
	void Concrete()
	{
		const float Q = 0.41421f;
		static const FPFFr NW{ FVector(0.70711, 0.70711, 0), FVector(-0.70711, 0.70711, 0) };
		auto Rows = [&](TArray<FPFRow>& R, float W0) { FPFStadKit::RowsFrom(R, W0, 1.3f, 24, 0.82f, 0.43f, 1.3f); };
		{
			FPFStand St; St.F = K.Far; St.U0 = -66.f; St.U1 = 64.f; St.FlagRate = 0.02f; Rows(St.Rows, 37.6f);
			St.RowU = [&](int32 k) { return FVector2f(-54.f - Q * (St.Rows[k].W - 37.6f), 64.f); };
			const float RoofW = St.Rows[14].W, RoofZ = St.Rows.Last().Z + 3.6f, Bw = St.Rows.Last().W + 0.82f;
			K.VT(*K.Far, Bw, -64.f, 64.f, St.Rows.Last().Z, St.Rows.Last().Z + 1.2f, NP, S3::MPanel, 0, One, 0.8f, true);
			K.VT(*K.Far, Bw, -31.f, 31.f, St.Rows.Last().Z, RoofZ - 0.6f, NP, S3::MPanel, 0, One, 0.6f, true);
			St.NoSeat = [](int32 k, float U) { return (k <= 2 && FMath::Abs(U) < 2.7f) || (k >= 10 && k <= 13 && FMath::Abs(U) < 4.5f); };
			St.DarkAt = [](int32 k, float U) { if (k < 9 || k > 11) return false; for (float C : { -46.f, -25.f, 25.f, 46.f }) if (FMath::Abs(U - C) < 1.4f) return true; return false; };
			St.Pick = [&](int32, float) { return Home(); };
			St.After = [&, RoofW, RoofZ](int32 k)
			{
				if (k == 0) Tunnel(*K.Far, 37.45f, 0.f);
				if (k == 10) K.Box(*K.Far, -4.2f, 4.2f, St.Rows[10].W + 0.1f, St.Rows[13].W, St.Rows[10].Z, St.Rows[13].Z + 2.2f, S3::MGlass, S3::MPanel, S3::MCoping, FitT, 0, FitS | FitT);   // the box of honour
				if (k == 14) Columns(*K.Far, -28.f, 28.f, 14.f, RoofW, RoofZ - 0.5f);
			};
			K.BuildStand(St);
			// a short concrete roof over the middle
			RoofTrap(*K.Far, RoofW - 0.5f, Bw + 0.6f, RoofZ, RoofZ - 0.5f, -31.f, 31.f, -31.f, 31.f, S3::MPanel, true);
			PitchWall(*K.Far, -54.f, 64.f, 37.45f, S3::MPanel); Banners(*K.Far, 37.45f, { -48.f, -37.f, -20.f, -9.f, 12.f, 24.f, 41.f, 53.f });
			K.Boards(*K.Far, Stone25() ? -54.f : -57.f, 57.f, 36.05f);
		}
		{
			FPFStand St; St.F = &NW; St.U0 = -34.f; St.U1 = 3.f; St.Ix = 0; Rows(St.Rows, 64.77f);
			St.RowU = [&](int32 k) { const float D = St.Rows[k].W - 64.77f; return FVector2f((-27.2f - 0.5858f * D) * 0.70711f, (-16.4f + 0.5858f * D) * 0.70711f); };
			St.Pick = [&](int32, float) { return Home(); };
			K.BuildStand(St); PitchWall(NW, -19.2f, -11.6f, 64.62f, S3::MPanel);
			if (Stone25()) K.Boards(NW, -18.6f, -12.5f, 63.2f);
		}
		// the open end: six steps of terrace, the away fans on the north side of it, a railing and the town
		{
			FPFStand St; St.F = K.East; St.U0 = -39.f; St.U1 = 36.5f; St.bTerrace = true; St.FlagRate = 0.05f; St.Fill = 0.92f;
			FPFStadKit::RowsFrom(St.Rows, 59.4f, 0.9f, 6, 0.75f, 0.32f, 0.9f);
			St.Pick = [&](int32, float U) { return U > 8.f ? AwayPick() : Home(); };
			St.NoSeat = [&](int32, float U) { return U > 7.f && U < 9.6f; };
			const float Bw = St.Rows.Last().W + 0.75f, Zt = St.Rows.Last().Z;
			K.VT(*K.East, Bw + 0.1f, -39.f, 36.5f, Zt, Zt + 1.1f, NP, S3::MRailing, FitT);
			K.BuildStand(St);
			PitchWall(*K.East, -39.f, 36.5f, 59.25f, S3::MPanel); Banners(*K.East, 59.25f, { -30.f, -18.f, -8.f, 15.f, 27.f });
			K.Boards(*K.East, -37.f, 35.f, 58.05f);
			Photographers(true);
		}
		{
			Photographers(false);
			K.Boards(*K.West, Stone25() ? -38.f : -37.f, Stone25() ? 31.f : 35.f, 58.05f);
			FPFStand St; St.F = K.West; St.U0 = -39.f; St.U1 = 42.f; St.bBack = true; Rows(St.Rows, 59.4f);
			St.RowU = [&](int32 k) { return FVector2f(-39.f, 32.2f + Q * (St.Rows[k].W - 59.4f)); };
			St.DarkAt = [](int32 k, float U) { return k >= 8 && k <= 10 && (FMath::Abs(U + 18.f) < 1.2f || FMath::Abs(U - 4.f) < 1.2f); };
			St.Pick = [&](int32, float) { return Home(); };
			K.BuildStand(St); K.Gable(St, -1.f, 0.f, 0.f, 0.f, NU);
			Facade(*K.West, St.Rows.Last().W + 0.82f, -39.3f, 40.3f, St.Rows.Last().Z + 1.2f, S3::MPanel, 9.f, true);
		}
	}

	// ---------------------------------------------------------------- four stands and open corners
	void English()
	{
		// the far corners' floodlights stand in the corners themselves
		K.Tint = K.ConcourseTint; K.Pylon(63.5f, 47.f); K.Tint = K.StandTint;
		{
			FPFStand St; St.F = K.Far; St.U0 = -47.f; St.U1 = 47.f; St.FlagRate = 0.015f;
			FPFStadKit::RowsFrom(St.Rows, 37.6f, 1.0f, 18, 0.78f, 0.46f, 1.0f);
			const float RoofW = St.Rows[6].W, RoofZ = St.Rows.Last().Z + 3.0f, Bw = St.Rows.Last().W + 0.78f;
			for (int32 k = 6; k < St.Rows.Num(); ++k) St.Rows[k].Shade = 0.76f;
			K.VT(*K.Far, Bw, -47.f, 47.f, St.Rows.Last().Z, RoofZ - 0.5f, NP, S3::MBrick, 0, One, 0.6f, true);
			St.NoSeat = [](int32 k, float U) { return k <= 2 && FMath::Abs(U) < 2.7f; };
			St.DarkAt = [](int32 k, float U) { if (k < 7 || k > 9) return false; for (float C : { -33.f, -15.f, 15.f, 33.f }) if (FMath::Abs(U - C) < 1.2f) return true; return false; };
			St.Pick = [&](int32, float) { return Home(); };
			St.After = [&, RoofW, RoofZ](int32 k) { if (k == 0) Tunnel(*K.Far, 37.45f, 0.f); if (k == 6) Columns(*K.Far, -42.f, 42.f, 12.f, RoofW, RoofZ - 0.5f); };
			K.BuildStand(St); K.Gable(St, RoofW - 0.5f, RoofZ, RoofZ + 1.4f, Bw + 0.6f, NU);
			RoofTrap(*K.Far, RoofW - 0.5f, Bw + 0.6f, RoofZ, RoofZ + 1.4f, -47.6f, 47.6f, -47.6f, 47.6f, S3::MRoof, false);
			// the gable on the roof's front edge, with the club's board in it
			const float Wg = RoofW - 0.6f;
			if (Stone25()) K.TPoly(*K.Far, FVector(-9.2f, Wg, RoofZ), FVector(0, 1, 0), FVector(9.2f, 0, 3.8f).GetSafeNormal(), FPFStadKit::RectP(0, 7.f, 0, FVector(9.2f, 0, 3.8f).Size()), FVector(-0.36f, 0, 0.93f).GetSafeNormal(), S3::MRoof, One, 1.f, 0);   // (slated like the roof it stands on: it was one flat grey shape)
			else K.Solid(*K.Far, FVector(-9.2f, Wg, RoofZ), FVector(0, Wg, RoofZ + 3.8f), FVector(0, Wg + 7.f, RoofZ + 3.8f), FVector(-9.2f, Wg + 7.f, RoofZ), FVector(-0.36f, 0, 0.93f).GetSafeNormal(), FPFStadKit::Lin(120, 128, 136));
			K.TPoly(*K.Far, FVector(0, Wg, RoofZ), FVector(1, 0, 0), FVector(0, 0, -1), { FVector2D(-9.f, 0), FVector2D(0, -3.6f), FVector2D(9.f, 0) }, NP, S3::MBrickPale, One, 1.f, 0);
			K.VT(*K.Far, Wg - 0.02f, -4.2f, 4.2f, RoofZ + 0.35f, RoofZ + 1.6f, NP, S3::MBoard0 + 1, FitS | FitT);
			PitchWall(*K.Far, -47.f, 47.f, 37.45f, S3::MBrick); Banners(*K.Far, 37.45f, { -38.f, -22.f, 11.f, 24.f, 39.f });
		}
		CornerBits(1.f);
		CornerBits(-1.f);
		K.Boards(*K.Far, -57.f, 57.f, 36.05f);
		K.Tint = K.ConcourseTint; K.Pylon(-64.5f, 47.f); K.Tint = K.StandTint;
		{
			FPFStand St; St.F = K.East; St.U0 = -27.f; St.U1 = 27.f; St.bTerrace = true; St.FlagRate = 0.05f;
			FPFStadKit::RowsFrom(St.Rows, 59.4f, 0.9f, 16, 0.7f, 0.4f, 0.9f);
			const float RoofW = St.Rows[8].W, RoofZ = St.Rows.Last().Z + 3.2f, Bw = St.Rows.Last().W + 0.7f;
			for (int32 k = 8; k < St.Rows.Num(); ++k) St.Rows[k].Shade = 0.74f;
			K.VT(*K.East, Bw, -27.f, 27.f, St.Rows.Last().Z, RoofZ - 0.5f, NP, S3::MBrick, 0, One, 0.6f, true);
			St.Pick = [&](int32, float U) { return U > 8.f ? AwayPick() : Home(); };
			St.NoSeat = [&](int32, float U) { return U > 7.f && U < 9.2f; };
			St.After = [&, RoofW, RoofZ](int32 k) { if (k == 8) Columns(*K.East, -24.f, 24.f, 12.f, RoofW, RoofZ - 0.5f); };
			K.BuildStand(St); K.Gable(St, RoofW - 0.5f, RoofZ, RoofZ - 0.8f, Bw + 0.6f, NU);
			RoofTrap(*K.East, RoofW - 0.5f, Bw + 0.6f, RoofZ, RoofZ - 0.8f, -27.6f, 27.6f, -27.6f, 27.6f, S3::MRoof, true);
			K.BigScreen(*K.East, 0.f, RoofW + 1.2f, RoofZ);
			PitchWall(*K.East, Stone25() ? -39.35f : -37.f, Stone25() ? 37.6f : 37.f, 59.25f, S3::MBrick); Banners(*K.East, 59.25f, { -20.f, -9.f, 13.f, 22.f });
			K.Boards(*K.East, -37.f, 35.f, 58.05f);
			Photographers(true);
		}
		{
			Photographers(false);
			K.Boards(*K.West, -37.f, 35.f, 58.05f);
			if (Stone25()) BackWall(*K.West, 28.f, 37.6f, 59.25f, S3::MBrick);
			FPFStand St; St.F = K.West; St.U0 = -28.f; St.U1 = 28.f; St.bBack = true; St.bTerrace = true;
			FPFStadKit::RowsFrom(St.Rows, 59.4f, 0.9f, 16, 0.7f, 0.4f, 0.9f);
			St.Pick = [&](int32, float) { return Home(); };
			K.BuildStand(St); K.Gable(St, -1.f, 0.f, 0.f, 0.f, NU);
			Facade(*K.West, St.Rows.Last().W + 0.7f, -28.3f, 28.f, St.Rows.Last().Z + 1.2f, S3::MBrick, 11.f, false);
			if (Stone25()) BackWall(*K.West, -39.35f, -28.3f, 59.25f, S3::MBrick);
		}
	}
	// an open corner: a low wall, a grass bank with people standing on it, a railing
	void CornerBits(float Sx)
	{
		const float X0 = Sx > 0 ? 48.2f : -59.4f, X1 = Sx > 0 ? 59.4f : -48.2f;
		K.VT(*K.Far, 42.2f, X0, X1, 1.8f, 3.2f, NP, S3::MRailing, FitT);
		K.TPoly(*K.Far, FVector(0, 37.6f, 1.0f), FVector(1, 0, 0), FVector(0, 0.98f, 0.18f), FPFStadKit::RectP(X0, X1, 0, 4.7f), FVector(0, -0.18f, 0.98f), S3::MTurf, One, 1.f, 0);
		FPFStand St; St.F = K.Far; St.U0 = X0; St.U1 = X1; St.bTerrace = true; St.Ix = 0; St.Fill = 0.8f;
		FPFStadKit::RowsFrom(St.Rows, 38.0f, 1.12f, 3, 0.9f, 0.16f, 0.02f);
		for (FPFRow& R : St.Rows) { R.D = 0.02f; R.Rise = 0.02f; }   // they stand on the grass: no step is drawn
		St.Pick = [&](int32, float) { return Home(); };
		K.BuildStand(St);
		K.VT(*K.Far, 37.45f, X0, X1, 0.f, 1.1f, NP, S3::MBrick); K.HT(*K.Far, 1.1f, X0, X1, 37.45f, 37.6f, S3::MCoping, FitT);
	}

	// ---------------------------------------------------------------- the seaside ground
	void Seaside()
	{
		{
			for (float Sg : { 1.f, -1.f })
			{
				FPFStand St; St.F = K.Far; St.U0 = Sg > 0 ? 9.5f : -58.f; St.U1 = Sg > 0 ? 58.f : -9.5f; St.FlagRate = 0.03f; St.Fill = 0.95f;
				FPFStadKit::RowsFrom(St.Rows, 37.6f, 0.9f, 5, 0.78f, 0.32f, 0.9f);
				St.Pick = [&](int32, float) { return Home(); };
				const float Bw = St.Rows.Last().W + 0.78f, Zt = St.Rows.Last().Z;
				K.VT(*K.Far, Bw + 0.05f, St.U0, St.U1, Zt, Zt + 1.1f, NP, S3::MRailing, FitT);
				K.BuildStand(St);
				if (Sg > 0) Pavilion(); else K.Gable(St, -1.f, 0.f, 0.f, 0.f, NU);
			}
			{ const float Uw = Stone25() ? 59.4f : 58.f; PitchWall(*K.Far, -Uw, Uw, 37.45f, S3::MPanel); } Banners(*K.Far, 37.45f, { -50.f, -38.f, -24.f, 18.f, 33.f, 48.f });
			K.Boards(*K.Far, -57.f, 57.f, 36.05f);
		}
		{
			FPFStand St; St.F = K.East; St.U0 = -39.f; St.U1 = 33.f; St.FlagRate = 0.02f;
			FPFStadKit::RowsFrom(St.Rows, 59.4f, 1.1f, 15, 0.8f, 0.45f, 1.1f);
			const float RoofW = St.Rows[8].W, RoofZ = St.Rows.Last().Z + 2.9f, Bw = St.Rows.Last().W + 0.8f;
			for (int32 k = 8; k < St.Rows.Num(); ++k) St.Rows[k].Shade = 0.78f;
			K.VT(*K.East, Bw, -39.f, 33.f, St.Rows.Last().Z, RoofZ - 0.6f, NP, S3::MPanel, 0, One, 0.65f, true);
			St.Pick = [&](int32, float U) { return U > 8.f ? AwayPick() : Home(); };
			St.NoSeat = [&](int32, float U) { return S.AwaySlots == 6 && U > 7.f && U < 9.6f; };
			St.After = [&, RoofW, RoofZ](int32 k) { if (k == 8) Columns(*K.East, -33.f, 30.f, 15.f, RoofW, RoofZ - 0.5f); };
			K.BuildStand(St); K.Gable(St, RoofW - 0.5f, RoofZ, RoofZ + 1.2f, Bw + 0.6f, NU);
			RoofTrap(*K.East, RoofW - 0.5f, Bw + 0.6f, RoofZ, RoofZ + 1.2f, -39.5f, 33.5f, -39.5f, 33.5f, S3::MRoofWhite, true);
			K.BigScreen(*K.East, 0.f, RoofW + 1.2f, RoofZ);
			PitchWall(*K.East, -39.f, Stone25() ? 37.6f : 33.f, 59.25f, S3::MPanel); Banners(*K.East, 59.25f, { -30.f, -12.f, 15.f, 25.f });
			K.Boards(*K.East, -37.f, 35.f, 58.05f);
			Photographers(true);
		}
		{
			Photographers(false);
			K.Boards(*K.West, -37.f, 35.f, 58.05f);
			if (Stone25()) BackWall(*K.West, 30.f, 37.6f, 59.25f, S3::MPanel);
			FPFStand St; St.F = K.West; St.U0 = -39.f; St.U1 = 30.f; St.bBack = true;
			FPFStadKit::RowsFrom(St.Rows, 59.4f, 1.1f, 12, 0.8f, 0.42f, 1.1f);
			St.Pick = [&](int32, float) { return Home(); };
			K.BuildStand(St); K.Gable(St, -1.f, 0.f, 0.f, 0.f, NU);
			Facade(*K.West, St.Rows.Last().W + 0.8f, -39.3f, 30.f, St.Rows.Last().Z + 1.2f, S3::MPanel, 13.f, false);
		}
	}
	void Pavilion()
	{
		// white boards, a blue slate roof, a clock and a flag: the players come out from under its balcony
		const FLinearColor Wh(1.12f, 1.1f, 1.05f);
		K.Box(*K.Far, -1.5f, 1.5f, 38.9f, 40.9f, 6.2f, 10.2f, S3::MPanel, S3::MPanel, S3::MCoping, 0, 0, FitS | FitT, Wh);
		K.VT(*K.Far, 38.88f, -1.1f, 1.1f, 7.6f, 9.8f, NP, S3::MClock, FitS | FitT);
		const FVector Td = FVector(0, -2.6f, -1.7f).GetSafeNormal(); FVector N = FVector::CrossProduct(FVector(1, 0, 0), Td).GetSafeNormal(); if (N.Z < 0) N = -N;
		for (int32 Half = 0; Half < 2; ++Half) K.TPoly(*K.Far, FVector(0, 41.2f, 8.1f), FVector(1, 0, 0), Td, FPFStadKit::RectP(Half ? 1.5f : -9.8f, Half ? 9.8f : -1.5f, 0, 3.4f), N, S3::MSlate, FLinearColor(0.8f, 1.1f, 1.5f), 1.f, 0);
		K.TPoly(*K.Far, FVector(0, 41.2f, 8.1f), FVector(1, 0, 0), Td, FPFStadKit::RectP(-1.5f, 1.5f, 2.9f, 3.4f), N, S3::MSlate, FLinearColor(0.8f, 1.1f, 1.5f), 1.f, 0);
		K.TPoly(*K.Far, FVector(-9.5f, 0, 0), FVector(0, 1, 0), FVector(0, 0, -1), { FVector2D(38.4f, -6.2f), FVector2D(41.2f, -8.1f), FVector2D(44.f, -6.2f) }, NU, S3::MPanel, Wh, 0.9f, 0);
		K.VT(*K.Far, 39.0f, -9.4f, 9.4f, 3.2f, 6.2f, NP, S3::MGlass, FitT, Wh); K.ET(*K.Far, -9.4f, 39.f, 43.5f, 3.2f, 6.2f, NU, S3::MPanel, 0, Wh);
		K.ET(*K.Far, -9.4f, 37.5f, 43.5f, 0.f, 3.2f, NU, S3::MPanel, 0, Wh); K.VT(*K.Far, 37.5f, -9.4f, 9.4f, 0.f, 3.2f, NP, S3::MPanel, 0, Wh);
		K.HT(*K.Far, 3.2f, -9.4f, 9.4f, 37.5f, 39.f, S3::MCoping, FitT);
		// people on the balcony
		{
			FPFStand St; St.F = K.Far; St.U0 = -9.2f; St.U1 = 9.2f; St.bTerrace = true; St.Ix = 0; FPFStadKit::RowsFrom(St.Rows, 37.65f, 3.2f, 1, 0.02f, 0.02f, 0.02f);
			St.Pick = [&](int32, float) { return Home(); }; K.BuildStand(St);
		}
		K.VT(*K.Far, 37.48f, -9.4f, 9.4f, 3.2f, 4.2f, NP, S3::MRailing, FitT);
		K.Box(*K.Far, -0.07f, 0.07f, 39.8f, 39.94f, 10.2f, 15.5f, S3::MWhite, S3::MWhite, S3::MWhite, FitS | FitT, FitS | FitT, FitS | FitT);
		FPFStadium3D::FLive L; L.Type = 3; L.A = L.B = FVector2f(K.Pv.ToAtlas(FVector(0.1f, 39.9f, 15.4f))); S.AddLive(K.Layer, L, 4.f, 4.f, 40.f, 30.f);
		Tunnel(*K.Far, 37.45f, 0.f);
	}

	// ---------------------------------------------------------------- the ground in the street
	void CityGround()
	{
		{
			FPFStand St; St.F = K.Far; St.U0 = -56.f; St.U1 = 56.f; St.FlagRate = 0.02f;
			FPFStadKit::RowsFrom(St.Rows, 37.6f, 1.0f, 7, 0.78f, 0.36f, 1.0f);
			const float RoofW = St.Rows[4].W, RoofZ = St.Rows.Last().Z + 2.6f, Bw = St.Rows.Last().W + 0.78f;
			for (int32 k = 4; k < St.Rows.Num(); ++k) St.Rows[k].Shade = 0.8f;
			K.VT(*K.Far, Bw, -56.f, 56.f, St.Rows.Last().Z, RoofZ - 0.4f, NP, S3::MBrickPale, 0, One, 0.65f, true);
			St.NoSeat = [](int32 k, float U) { return k <= 2 && FMath::Abs(U) < 2.7f; };
			St.Pick = [&](int32, float) { return Home(); };
			St.After = [&, RoofW, RoofZ](int32 k) { if (k == 0) Tunnel(*K.Far, 37.45f, 0.f); if (k == 4) Columns(*K.Far, -50.f, 50.f, 10.f, RoofW, RoofZ - 0.4f); };
			K.BuildStand(St); K.Gable(St, RoofW - 0.4f, RoofZ, RoofZ + 0.5f, Bw + 0.4f, NU);
			RoofTrap(*K.Far, RoofW - 0.4f, Bw + 0.4f, RoofZ, RoofZ + 0.5f, -56.6f, 56.6f, -56.6f, 56.6f, S3::MZinc, false);
			{ const float Uw = Stone25() ? 59.4f : 58.f; PitchWall(*K.Far, -Uw, Uw, 37.45f); } Banners(*K.Far, 37.45f, { -48.f, -35.f, -18.f, 14.f, 30.f, 46.f });
			K.Boards(*K.Far, -57.f, 57.f, 36.05f);
		}
		{
			FPFStand St; St.F = K.East; St.U0 = -39.f; St.U1 = 31.f; St.FlagRate = 0.018f;
			FPFStadKit::RowsFrom(St.Rows, 59.4f, 1.1f, 18, 0.8f, 0.46f, 1.1f);
			const float RoofW = St.Rows[10].W, RoofZ = St.Rows.Last().Z + 2.9f, Bw = St.Rows.Last().W + 0.8f;
			for (int32 k = 10; k < St.Rows.Num(); ++k) St.Rows[k].Shade = 0.76f;
			K.VT(*K.East, Bw, -39.f, 31.f, St.Rows.Last().Z, RoofZ - 0.6f, NP, S3::MBrickPale, 0, One, 0.65f, true);
			St.DarkAt = [](int32 k, float U) { return k >= 6 && k <= 8 && (FMath::Abs(U + 18.f) < 1.2f || FMath::Abs(U - 2.f) < 1.2f); };
			St.Pick = [&](int32, float U) { return U > 8.f ? AwayPick() : Home(); };
			St.NoSeat = [&](int32, float U) { return S.AwaySlots == 6 && U > 7.f && U < 9.6f; };
			St.After = [&, RoofW, RoofZ](int32 k) { if (k == 10) Columns(*K.East, -33.f, 27.f, 15.f, RoofW, RoofZ - 0.5f); };
			K.BuildStand(St); K.Gable(St, RoofW - 0.5f, RoofZ, RoofZ - 1.0f, Bw + 0.6f, NU);
			RoofTrap(*K.East, RoofW - 0.5f, Bw + 0.6f, RoofZ, RoofZ - 1.0f, -39.5f, 31.5f, -39.5f, 31.5f, S3::MZinc, true);
			K.BigScreen(*K.East, 0.f, RoofW + 1.2f, RoofZ);
			PitchWall(*K.East, -39.f, Stone25() ? 37.6f : 31.f, 59.25f); Banners(*K.East, 59.25f, { -30.f, -12.f, 14.f, 24.f });
			K.Boards(*K.East, -37.f, 35.f, 58.05f);
			Photographers(true);
		}
		{
			Photographers(false);
			K.Boards(*K.West, -37.f, 35.f, 58.05f);
			if (Stone25()) BackWall(*K.West, 31.f, 37.6f, 59.25f, S3::MWallGreen);
			FPFStand St; St.F = K.West; St.U0 = -39.f; St.U1 = 31.f; St.bBack = true;
			FPFStadKit::RowsFrom(St.Rows, 59.4f, 1.1f, 15, 0.8f, 0.45f, 1.1f);
			St.DarkAt = [](int32 k, float U) { return k >= 6 && k <= 8 && (FMath::Abs(U + 18.f) < 1.2f || FMath::Abs(U - 4.f) < 1.2f); };
			St.Pick = [&](int32, float) { return Home(); };
			K.BuildStand(St); K.Gable(St, -1.f, 0.f, 0.f, 0.f, NU);
			Facade(*K.West, St.Rows.Last().W + 0.8f, -39.3f, 31.f, St.Rows.Last().Z + 1.2f, S3::MBrickPale, 10.f, false);
		}
	}

	// ---------------------------------------------------------------- the near side (after the players): low, seen from behind
	void Near(float Un, int32 NRows, int32 Wall, bool bRibs)
	{
		K.Boards(*K.Near, -57.f, 57.f, 38.05f);
		if (Stone25() && Un < 59.f) { BackWall(*K.Near, Un, 59.4f, 39.2f, Wall); BackWall(*K.Near, -59.4f, -Un - 0.3f, 39.2f, Wall); }
		FPFStand St; St.F = K.Near; St.U0 = -Un; St.U1 = Un; St.bBack = true;
		FPFStadKit::RowsFrom(St.Rows, 39.2f, 1.0f, NRows, 0.85f, 0.28f, 1.0f);
		auto InDugout = [](float U) { const float A = FMath::Abs(U); return A > 4.2f && A < 13.8f; };
		St.NoSeat = [InDugout](int32 k, float U) { return k <= 1 && InDugout(U); };
		St.Pick = [&](int32, float) { return Home(); };
		St.After = [&](int32 k)
		{
			if (k != 1) return;
			for (float Sg : { -1.f, 1.f }) { const float A = Sg < 0 ? -13.8f : 4.2f, B = Sg < 0 ? -4.2f : 13.8f; K.Box(*K.Near, A, B, 38.6f, 40.95f, 0.f, 1.75f, S3::MWallGreen, S3::MWallGreen, S3::MPerspex, FitT, FitT, FitS | FitT); }
		};
		K.BuildStand(St); K.Gable(St, -1.f, 0.f, 0.f, 0.f, NU);
		const float Bw = St.Rows.Last().W + 0.85f, Tz = St.Rows.Last().Z + 1.1f;
		Facade(*K.Near, Bw, -Un - 0.3f, Un, Tz, Wall, 16.f, bRibs);
	}
};

void FPFStadium3D::BuildGround19(FPFStadKit& K, bool bNearSide)
{
	FPFGrounds19 G{ K, *this };
	if (bNearSide)
	{
		if (Ground == GBowl) G.Near(66.f, 8, MGlass, true);
		else if (Ground == GEnglish) G.Near(46.f, 8, MBrick, false);
		else G.Near(60.f, 7, MPanel, false);
		return;
	}
	switch (Ground)
	{
	case GBowl: G.Bowl(); break;
	case GConcrete: G.Concrete(); break;
	case GEnglish: G.English(); break;
	case GSeaside: G.Seaside(); break;
	default: G.CityGround(); break;
	}
}

// behind each goal: flares when one goes in there (switch fans19; every ground)
void FPFStadium3D::AddFlares(FPFStadKit& K)
{
	if (!PFFans19::On()) return;
	for (int32 e = 0; e < 2; ++e)
		for (float Y : { -22.f, -7.5f, 12.f, 24.f })
		{
			FLive L; L.Type = 6; L.Col = FLinearColor(1, 1, 1, e ? 1.f : -1.f); L.Hash = K.Rng.Next(); L.Phase = K.Rng.Unit();
			const float X = (e ? 1.f : -1.f) * (61.f + K.Rng.Range(0.f, 2.f));
			L.A = L.B = FVector2f(K.Pv.ToAtlas(FVector(X, Y + K.Rng.Range(-2.f, 2.f), 3.9f)));
			AddLive(K.Layer, L, 30.f, 60.f, 30.f, 10.f);
		}
}
