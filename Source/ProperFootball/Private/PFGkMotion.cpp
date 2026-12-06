// Proper Football v0.17 anim-moves - the keeper's motion, measured (owner: "make sure that he's not sliding ... he doesn't dive
// into the net ... not sliding everywhere or teleporting").
//
// The probe: every frame of a set's takes is read from its atlas once (alpha > 96): the lowest drawn row and the columns
// that touch it (his planted foot, or the body lying on the grass), and the body's centre. Each step the keeper is drawn
// the way Draw draws him (PoseFor, the dive mirror, the facing), placed on the screen from his feet, so a planted foot's
// screen position is known in sprite texels (1 texel = 0.92 screen pixels at the match camera, 1080p):
//   slide     how far a planted foot moved on the screen between two drawn frames (or across 0.1 s of one frame held):
//             the game moving him faster or slower than the drawing steps, or moving him while the drawing stands still
//   jump      how far the body's centre moved on the screen when one take handed over to another (a snap / teleport)
//   net       steps with his feet behind his own goal line during play
// FPFMatch::GkMotionTest (-pfanimtest) plays the keeper's moments through the real game (Step, KeeperAI, MovePlayers,
// PresentTick) for the keeper of each goal (front set and back set): every dive take with each outcome, the standing
// saves, real shots read by the keeper, walking back to his place, rolling balls across the box, and carrying the ball
// with each -pfgkhold set, then fails when a slide or a snap is over the limits below.
#include "PFMatch.h"
#include "PFSprites.h"
#include "PFCore.h"
#include "PFMoves.h"
#include "PFWorld.h"
#include "Engine/Texture2D.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"

namespace PFGkMotion
{
	constexpr float GHalfLen = 52.5f, GHalfWid = 34.f;   // as PFMatch.cpp

	struct FFoot
	{
		bool bOk = false, bAir = false;
		float Bottom = 0.f;                         // texels below the feet point of the lowest drawn row (as shown, before a mirror)
		TArray<float, TInlineAllocator<6>> Cx;      // texels right of the feet point of each run of columns touching that row
		FVector2D Cen = FVector2D::ZeroVector;      // the body's centre (texels from the feet point)
	};

	// the atlas's alpha, once per texture (the CPU copy the headless run keeps: -nullrhi)
	static const TArray<uint8>* AlphaOf(const FPFSpriteSet& S)
	{
		static TMap<const UTexture2D*, TArray<uint8>> Cache;
		if (!S.Atlas) return nullptr;
		if (const TArray<uint8>* Hit = Cache.Find(S.Atlas)) return Hit->Num() ? Hit : nullptr;
		TArray<uint8>& A = Cache.Add(S.Atlas);
		FTexturePlatformData* PD = S.Atlas->GetPlatformData();
		if (!PD || !PD->Mips.Num()) return nullptr;
		FTexture2DMipMap& M = PD->Mips[0];
		const uint8* Px = static_cast<const uint8*>(M.BulkData.LockReadOnly());
		const int32 W = int32(S.AtlasPx.X), H = int32(S.AtlasPx.Y);
		if (Px && M.SizeX == W && M.SizeY == H)
		{
			A.SetNumUninitialized(W * H);
			for (int32 i = 0; i < W * H; ++i) A[i] = Px[i * 4 + 3];
		}
		M.BulkData.Unlock();
		if (!A.Num()) UE_LOG(LogPF, Display, TEXT("PFGKMOTION %s: the atlas pixels are not on the CPU (no probe)"), *S.Id);
		return A.Num() ? &A : nullptr;
	}

	const FFoot& FootOf(const FPFSpriteSet& S, const FPFFrame& F)
	{
		static TMap<const FPFFrame*, FFoot> Cache;
		if (const FFoot* Hit = Cache.Find(&F)) return *Hit;
		FFoot& R = Cache.Add(&F);
		const TArray<uint8>* A = AlphaOf(S);
		if (!A || !F.bRect) return R;
		const int32 AW = int32(S.AtlasPx.X), AH = int32(S.AtlasPx.Y);
		const int32 X0 = FMath::RoundToInt(F.UV0.X * AW), Y0 = FMath::RoundToInt(F.UV0.Y * AH), W = int32(F.Px.X), H = int32(F.Px.Y);
		auto Al = [&](int32 c, int32 r) -> uint8
		{
			const int32 X = X0 + (F.bFlip ? W - 1 - c : c), Y = Y0 + r;
			return (X >= 0 && X < AW && Y >= 0 && Y < AH) ? (*A)[Y * AW + X] : 0;
		};
		int32 Rb = -1; double Sx = 0, Sy = 0, N = 0;
		for (int32 r = 0; r < H; ++r)
			for (int32 c = 0; c < W; ++c)
				if (Al(c, r) > 96) { Rb = FMath::Max(Rb, r); Sx += c + 0.5; Sy += r + 0.5; N += 1; }
		if (Rb < 0) return R;
		R.bOk = true;
		R.Cen = FVector2D(F.Off.X + Sx / N, F.Off.Y + Sy / N);
		R.Bottom = F.Off.Y + Rb + 1;
		// the columns drawn within 3 rows of the lowest: runs split by gaps of 3 columns or more
		int32 Start = -1, Gap = 0;
		for (int32 c = 0; c <= W; ++c)
		{
			bool bOn = false;
			if (c < W) for (int32 r = FMath::Max(0, Rb - 3); r <= Rb && !bOn; ++r) bOn = Al(c, r) > 96;
			if (bOn) { if (Start < 0) Start = c; Gap = 0; }
			else if (Start >= 0 && (++Gap >= 3 || c == W)) { const int32 End = c - Gap; R.Cx.Add(F.Off.X + (Start + End) * 0.5f + 0.5f); Start = -1; Gap = 0; }
		}
		// in the air: his lowest pixel more than 8 texels (9 cm) above the grass
		R.bAir = R.Bottom < -8.f;
		return R;
	}

	FString TakeOf(FName Pose)
	{
		FString S = Pose.ToString(), L, Rt;
		if (S.Split(TEXT("_f"), &L, &Rt, ESearchCase::CaseSensitive, ESearchDir::FromEnd) && Rt.Len() == 2 && FChar::IsDigit(Rt[0])) S = L;
		return S;
	}
	FString FamilyOf(FName Pose)
	{
		const FString T = TakeOf(Pose);
		const int32 L = T.Len();
		if (L > 3 && T[L - 3] == TCHAR('_') && FChar::IsDigit(T[L - 2]) && FChar::IsDigit(T[L - 1])) return T.Left(L - 3);
		return T;
	}
}

// texels of the sprite set per pixel of the pitch atlas (Draw: SpriteScale = Zoom |Az| HeightScale PlayerHeightM / 64)
static float TexelsPerAtlasPx(const FPFProjection& Proj, const FPFSpriteSet& S, float HScale)
{
	return S.Texels * 64.f / FMath::Max(1e-3f, float(Proj.Az.Size()) * HScale * FPFMatch::PlayerHeightM);
}

// ------------------------------------------------------------------------------------------------ the fix
// (the atlas pixels stay on the CPU in the game too: PF::MakeTexture fills a transient texture, whose bulk data can not be
// reloaded from disk, so FBulkData::CanDiscardInternalData keeps it after the upload)
namespace PFGkMotion
{
	// screen texels -> metres on the grass (the camera's ground plane is affine: GroundToAtlas)
	static FVector2D TexToGround(const FPFProjection& Proj, const FVector2D& From, const FVector2D& Tex, float TexPerPx)
	{
		const FVector2D A0 = Proj.GroundToAtlas(From);
		return Proj.AtlasToGround(A0 + Tex / FMath::Max(1e-3f, TexPerPx)) - From;
	}
	// on his feet: grounded and drawn at least 72 texels tall (a crouched set stance is 73; kneeling and lying are lower)
	static bool Standing(const FPFFrame& F, const FFoot& Ft) { return Ft.bOk && !Ft.bAir && Ft.Cx.Num() && F.Px.Y >= 72.f; }
	// a take drawn in place: his planted foot should hold while the drawing changes (the art's own drift between frames is
	// taken out); the dive itself is not here (its travel, takeoff to get-up, is the heads-keepers helper's)
	static bool InPlaceTake(const FString& Fam)
	{
		static const TCHAR* const Fams[] = { TEXT("gk_getup"), TEXT("gk_parry"), TEXT("gk_tip"), TEXT("gk_high"), TEXT("gk_punch"), TEXT("gk_catch"),
			TEXT("gk_set"), TEXT("gk_ready"), TEXT("gk_smother"), TEXT("gk_conceded"), TEXT("gk_hold_ball"), TEXT("gk_scoop"), TEXT("gk_throw"),
			TEXT("gk_roll"), TEXT("gk_punt"), TEXT("gk_punt2"), TEXT("gk_pickup") };
		for (const TCHAR* F : Fams) if (Fam == F) return true;
		return Fam.StartsWith(TEXT("gkm_"));
	}
	// a hand-over the game owes a seamless start: out of a save, a get-up or an in-place take (never into the dive: the takeoff)
	// (his ready and set stances into a walk are not: those come and go with every shuffle, and the game's position, which
	// the AI keeps on his line, wins there)
	static bool Handover(const FString& From, const FString& To)
	{
		if (To.StartsWith(TEXT("gk_dive_"))) return false;
		if ((From == TEXT("gk_ready") || From == TEXT("gk_set")) && (To == TEXT("walk") || To == TEXT("run") || To == TEXT("gk_walkback") || To == TEXT("idle"))) return false;
		return InPlaceTake(From) || From.StartsWith(TEXT("gk_dive_"));
	}
	// where a frame is, as drawn from the feet point (mirrored or not): its planted contacts and its centre
	static float Mx(bool bM, float X) { return bM ? -X : X; }
}
// -pfoldgkmotion: the keeper moves as before v0.17 anim-moves (no hand-over fix, no pin, the old get-up pick, the looping
// ready stance, his position free in his standing saves) - for the before/after numbers and an A/B
bool GkOldMotion() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("pfoldgkmotion")); return b; }
namespace PFGkMotion
{
}

// the measures of one run (per category: the family drawn, or "A>B" for a hand-over between two)
struct FGkProbe
{
	struct FS { double T = 0; FVector2D FeetT = FVector2D::ZeroVector, Pos = FVector2D::ZeroVector; const FPFFrame* F = nullptr; bool bMir = false; FString Fam, Take; };
	bool bHave = false; FS Last, Seg;
	TMap<FString, TArray<float>> Slide;
	TMap<FString, float> Jump; TMap<FString, FString> JumpAt;
	int32 NetN = 0; float NetDepth = 0.f, PosJump = 0.f; FString PosJumpAt, Scene, View;
	void Reset() { bHave = false; }
};

const FPFFrame* FPFMatch::GkDrawnFrame(const FPFPlayer& Pl, bool& bMir, FName& Pose) const
{
	bMir = false;
	if (!Sets.IsValidIndex(Pl.SpriteSet)) return nullptr;
	const FPFSpriteSet& Set = Sets[Pl.SpriteSet];
	Pose = PoseFor(Pl);
	if (!Set.Has(Pose))
	{
		const FString PS = Pose.ToString();
		Pose = (PS.StartsWith(TEXT("run")) || PS.StartsWith(TEXT("sprint")) || PS.StartsWith(TEXT("dribble"))) ? (Set.Has(TEXT("run_contactR")) ? FName(TEXT("run_contactR")) : FName(TEXT("jog_contactR"))) : FName(TEXT("idle"));
	}
	const FString PS = Pose.ToString();
	if (Pl.Act == EPFAct::Dive && !Pl.DiveDir.IsNearlyZero() && (PS.StartsWith(TEXT("gk_dive_")) || PS.StartsWith(TEXT("gk_getup")) || PS.StartsWith(TEXT("gk_smother"))) && PS.Contains(TEXT("_f")))
	{
		const FPFFrame& DF = Set.Get(EPFDir::S, Pose);
		if (DF.bValid) { bMir = Proj.DirToScreen(Pl.DiveDir).X >= 0; return &DF; }
	}
	// the view Draw holds (DrawDir, kept until the facing is 12 degrees past the boundary; Draw keeps it up to date)
	EPFDir D = ScreenDir(Pl.Facing);
	if (Pl.DrawDir < 24)
	{
		const FVector2D Sd = Proj.DirToScreen(Pl.Facing);
		const float A = FMath::RadiansToDegrees(FMath::Atan2(Sd.X, Sd.Y));
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(Pl.DrawDir * 15.f, A)) < Set.DirStep * 0.5f + 12.f) D = EPFDir(Pl.DrawDir);
	}
	const FPFFrame& F = Set.Get(D, Pose);
	return F.bValid ? &F : nullptr;
}

// the get-up take whose first frame lies the way the dive's last lying frame does (the takes are the same man rolling
// over two ways, and their mirrors): the best overlap of the two silhouettes, centres together. With From, any frame of
// the get-ups may start it (a save drawn ending on one knee rises from the get-up's kneeling frame): *From = that frame
FName FPFMatch::GkGetupFor(const FPFSpriteSet& S, const FPFFrame& Lie, int32* From) const
{
	using namespace PFGkMotion;
	struct FHit { FName T; int32 F = 0; };
	static TMap<TTuple<const FPFFrame*, const FPFSpriteSet*, bool>, FHit> Cache;
	if (const FHit* Hit = Cache.Find(MakeTuple(&Lie, &S, From != nullptr))) { if (From) *From = Hit->F; return Hit->T; }
	FHit Best;
	const TArray<FName>* Takes = S.AnimTakes.Find(TEXT("gk_getup"));
	const TArray<uint8>* Al = AlphaOf(S);
	if (Takes && Takes->Num() && Al && Lie.bRect)
	{
		const int32 AW = int32(S.AtlasPx.X);
		auto At = [&](const FPFFrame& F, int32 c, int32 r) -> bool
		{
			if (c < 0 || r < 0 || c >= int32(F.Px.X) || r >= int32(F.Px.Y)) return false;
			const int32 X = FMath::RoundToInt(F.UV0.X * AW) + (F.bFlip ? int32(F.Px.X) - 1 - c : c), Y = FMath::RoundToInt(F.UV0.Y * S.AtlasPx.Y) + r;
			return (*Al)[Y * AW + X] > 96;
		};
		const FFoot& L = FootOf(S, Lie);
		double BestIoU = -1.0;
		for (const FName& T : *Takes)
		{
			const FPFAnim* GA = S.Anims.Find(T);
			const int32 KMax = From && GA ? FMath::Max(0, GA->N - 4) : 0;
			for (int32 k = 0; k <= KMax; ++k)
			{
				const FPFFrame& G = S.Get(EPFDir::S, FPFSpriteSet::AnimFrame(T, k));
				if (!G.bValid || !G.bRect) continue;
				const FFoot& Gf = FootOf(S, G);
				if (!Gf.bOk || !L.bOk) continue;
				// G's pixel (c, r) sits at Off + (c, r) from its feet point; with the centres together that is Lie's (c, r) + D
				const int32 Dx = FMath::RoundToInt((G.Off.X - Gf.Cen.X) - (Lie.Off.X - L.Cen.X)), Dy = FMath::RoundToInt((G.Off.Y - Gf.Cen.Y) - (Lie.Off.Y - L.Cen.Y));
				int32 Both = 0, Any = 0;
				for (int32 r = 0; r < int32(G.Px.Y); ++r)
					for (int32 c = 0; c < int32(G.Px.X); ++c) { const bool a = At(G, c, r), b = At(Lie, c + Dx, r + Dy); Both += a && b; Any += a || b; }
				for (int32 r = 0; r < int32(Lie.Px.Y); ++r)
					for (int32 c = 0; c < int32(Lie.Px.X); ++c) if (At(Lie, c, r) && !At(G, c - Dx, r - Dy)) ++Any;
				const double IoU = Any ? double(Both) / Any : 0.0;
				if (IoU > BestIoU + 1e-9) { BestIoU = IoU; Best.T = T; Best.F = k; }
			}
		}
	}
	Cache.Add(MakeTuple(&Lie, &S, From != nullptr), Best);
	if (From) *From = Best.F;
	return Best.T;
}

// a standing tip-over or parry whose take ends with him on the grass (the back set's parries all end lying; some front ones
// on a knee): the get-up he needs after it, from the get-up frame that matches how it ends (0.15 s + 0.45 s for a whole one)
float FPFMatch::GkRiseTime(const FPFPlayer& Pl) const
{
	if (GkOldMotion() || !Pl.bKeeper || !(Pl.Clip == TEXT("gk_tip") || Pl.Clip == TEXT("gk_parry")) || !Sets.IsValidIndex(Pl.SpriteSet)) return 0.f;
	const FPFSpriteSet& S = Sets[Pl.SpriteSet];
	FName Tk;
	const FPFAnim* A = S.FindAnim(Pl.Clip, Pl.Index + Pl.ActN, &Tk);
	if (!A || A->N < 2) return 0.f;
	const FPFFrame& L = S.Get(EPFDir::S, FPFSpriteSet::AnimFrame(Tk, A->N - 1));
	if (!L.bValid || !L.bRect || L.Px.Y >= 72.f) return 0.f;
	int32 F0 = 0;
	const FName G = GkGetupFor(S, L, &F0);
	const FPFAnim* GA = G.IsNone() ? nullptr : S.Anims.Find(G);
	if (!GA || GA->N < 2) return 0.f;
	return 0.15f + 0.45f * float(GA->N - 1 - F0) / float(GA->N - 1);
}

FVector2D FPFMatch::GkDrawPos(const FPFPlayer& K) const
{
	if (K.GkPin.IsZero() || !Sets.IsValidIndex(K.SpriteSet)) return K.Pos;
	return K.Pos + PFGkMotion::TexToGround(Proj, K.Pos, K.GkPin, TexelsPerAtlasPx(Proj, Sets[K.SpriteSet], HeightScale));
}

// the shadow: in an in-place take the drawing itself moves him (a punt steps into the kick, a smother stretches him along the
// grass, a get-up rolls him), so his shadow follows his body's centre from where the take began; elsewhere it is at his feet
FVector2D FPFMatch::GkShadowPos(const FPFPlayer& K) const
{
	using namespace PFGkMotion;
	const FVector2D At = GkDrawPos(K);
	if (GkOldMotion() || !K.GkLastF || K.GkLastSet != K.SpriteSet || !Sets.IsValidIndex(K.SpriteSet) || !InPlaceTake(FamilyOf(K.GkLastPose))) return At;
	const FPFSpriteSet& S = Sets[K.SpriteSet];
	const FFoot& A = FootOf(S, *K.GkLastF);
	if (!A.bOk) return At;
	const FVector2D Tex(Mx(K.bGkLastMir, A.Cen.X) - K.GkRef.X, A.bAir ? 0.f : A.Bottom - K.GkRef.Y);
	return At + TexToGround(Proj, At, Tex, TexelsPerAtlasPx(Proj, S, HeightScale));
}

// PresentTick, each keeper: the frame he is drawn in now against last tick's
//   a hand-over (one take to the next, out of a save, a get-up or an in-place take): his position moves so the new take
//     starts where the last one left him on the screen: on his feet, his planted foot; lying or in the air, his body's
//     centre (the art of a get-up rolls him a third of a metre, a parry steps him across: the game now goes with it)
//   within an in-place take: a planted foot that the art moved by up to 14 texels between two frames is held (GkPin, drawing
//     only; folded into his position when the take ends). A bigger change is a step the art means, and is kept.
// Never inside the dive's flight (takeoff to get-up start), and never behind his goal line.
void FPFMatch::GkSettle(FPFPlayer& K)
{
	using namespace PFGkMotion;
	if (!K.bKeeper || !Sets.IsValidIndex(K.SpriteSet) || GkOldMotion()) return;
	bool bMir = false; FName Pose;
	const FPFFrame* F = GkDrawnFrame(K, bMir, Pose);
	const FPFSpriteSet& S = Sets[K.SpriteSet];
	auto Remember = [&]()
	{
		if (F && (F != K.GkLastF || K.GkLastSet != K.SpriteSet) && (K.GkLastSet != K.SpriteSet || TakeOf(Pose) != TakeOf(K.GkLastPose)))
		{
			const FFoot& R = FootOf(S, *F);
			K.GkRef = R.bOk ? FVector2D(Mx(bMir, R.Cen.X), R.bAir ? 0.f : R.Bottom) : FVector2D::ZeroVector;
		}
		K.GkLastF = F; K.GkLastSet = K.SpriteSet; K.GkLastPose = Pose; K.bGkLastMir = bMir;
	};
	auto Move = [&](const FVector2D& Tex)
	{
		if (Tex.IsNearlyZero(0.01f)) return;
		FVector2D D = TexToGround(Proj, K.Pos, Tex, TexelsPerAtlasPx(Proj, S, HeightScale));
		if (D.Size() > 1.5f) D = D.GetSafeNormal() * 1.5f;   // never more than a body length (a bad frame can not throw him)
		K.Pos += D;
		const float Line = GHalfLen - 0.03f;   // never past his own goal line (the probe counts 2 cm behind it as in the net)
		K.Pos.X = FMath::Clamp(K.Pos.X, -Line, Line);
		K.Pos.Y = FMath::Clamp(K.Pos.Y, -GHalfWid, GHalfWid);
	};
	if (!F || !K.GkLastF || K.GkLastSet != K.SpriteSet) { if (!K.GkPin.IsZero()) { Move(K.GkPin); K.GkPin = FVector2D::ZeroVector; } Remember(); return; }
	if (F == K.GkLastF && bMir == K.bGkLastMir) return;
	const FString Fam = FamilyOf(Pose), LastFam = FamilyOf(K.GkLastPose), Take = TakeOf(Pose), LastTake = TakeOf(K.GkLastPose);
	const FFoot& A = FootOf(S, *F);
	const FFoot& B = FootOf(S, *K.GkLastF);
	if (A.bOk && B.bOk)
	{
		const bool bSA = Standing(*F, A), bSB = Standing(*K.GkLastF, B);
		// B's anchor less A's, on the screen (texels, both from the same feet point)
		FVector2D D = FVector2D::ZeroVector; float Best = 1e9f;
		if (bSA && bSB)
			for (float Xa : A.Cx) for (float Xb : B.Cx)
			{
				const FVector2D Dd(Mx(K.bGkLastMir, Xb) - Mx(bMir, Xa), B.Bottom - A.Bottom);
				if (Dd.Size() < Best) { Best = Dd.Size(); D = Dd; }
			}
		if (Take == LastTake && InPlaceTake(Fam))
		{
			if (bSA && bSB && Best <= 14.f) K.GkPin += D;
		}
		else if (Take != LastTake && Handover(LastFam, Fam))
		{
			if (!(bSA && bSB)) D = FVector2D(Mx(K.bGkLastMir, B.Cen.X) - Mx(bMir, A.Cen.X), B.Cen.Y - A.Cen.Y);
			// the new take's frame sits where the old one was drawn (pin included); the pin is spent
			const FVector2D Tot = K.GkPin + D;
			K.GkPin = FVector2D::ZeroVector;
			Move(Tot);
		}
		else if (Take != LastTake && !K.GkPin.IsZero()) { Move(K.GkPin); K.GkPin = FVector2D::ZeroVector; }
	}
	Remember();
}

void FPFMatch::GkProbeSample(const FPFPlayer& K, double T, FGkProbe& Pr) const
{
	using namespace PFGkMotion;
	bool bMir = false; FName Pose;
	const FPFFrame* F = GkDrawnFrame(K, bMir, Pose);
	if (!F) return;
	const FPFSpriteSet& S = Sets[K.SpriteSet];
	FGkProbe::FS Cur;
	Cur.T = T; Cur.Pos = K.Pos; Cur.F = F; Cur.bMir = bMir; Cur.Fam = FamilyOf(Pose); Cur.Take = TakeOf(Pose);
	Cur.FeetT = Proj.GroundToAtlas(K.Pos) * TexelsPerAtlasPx(Proj, S, HeightScale) + K.GkPin;   // as Draw places him (the pin included)
	if (Phase == EPFPhase::Play && FMath::Abs(K.Pos.X) > GHalfLen + 0.02f) { ++Pr.NetN; Pr.NetDepth = FMath::Max(Pr.NetDepth, float(FMath::Abs(K.Pos.X) - GHalfLen)); }
	if (!Pr.bHave) { Pr.Last = Pr.Seg = Cur; Pr.bHave = true; return; }
	auto Mx = [](const FFoot&, bool bM, float X) { return bM ? -X : X; };
	const FFoot& A = FootOf(S, *Cur.F);
	// a jump of his position in one step (faster than any man runs)
	const float Dp = FVector2D::Distance(K.Pos, Pr.Last.Pos);
	if (Dp > 0.35f && Dp > Pr.PosJump) { Pr.PosJump = Dp; Pr.PosJumpAt = Pr.Scene + TEXT(" ") + Pr.Last.Take + TEXT(">") + Cur.Take; }
	// a hand-over between two takes: on his feet in both, his planted foot should not jump on the screen; lying or in the air
	// in either, his body's centre
	if ((Cur.F != Pr.Last.F || Cur.bMir != Pr.Last.bMir) && Cur.Fam != Pr.Last.Fam)
	{
		const FFoot& B = FootOf(S, *Pr.Last.F);
		if (A.bOk && B.bOk)
		{
			float J = 1e9f;
			if (Standing(*Cur.F, A) && Standing(*Pr.Last.F, B))
			{
				for (float Xa : A.Cx) for (float Xb : B.Cx)
					J = FMath::Min(J, float(FVector2D::Distance(Cur.FeetT + FVector2D(Mx(A, Cur.bMir, Xa), A.Bottom), Pr.Last.FeetT + FVector2D(Mx(B, Pr.Last.bMir, Xb), B.Bottom))));
			}
			else
			{
				const FVector2D Ca = Cur.FeetT + FVector2D(Mx(A, Cur.bMir, A.Cen.X), A.Cen.Y), Cb = Pr.Last.FeetT + FVector2D(Mx(B, Pr.Last.bMir, B.Cen.X), B.Cen.Y);
				J = FVector2D::Distance(Ca, Cb);
			}
			const FString Key = Pr.View + Pr.Last.Fam + TEXT(">") + Cur.Fam;
			if (J >= Pr.Jump.FindRef(Key)) { Pr.Jump.Add(Key, J); Pr.JumpAt.Add(Key, Pr.Scene + TEXT(" ") + Pr.Last.Take + TEXT(">") + Cur.Take); }
		}
	}
	// a planted foot between two drawn frames (or across 0.1 s of one frame)
	if (Cur.F != Pr.Seg.F || Cur.bMir != Pr.Seg.bMir || T - Pr.Seg.T >= 0.0999)
	{
		const FFoot& B = FootOf(S, *Pr.Seg.F);
		const bool bLow = A.bOk && B.bOk && !A.bAir && !B.bAir && (!Standing(*Cur.F, A) || !Standing(*Pr.Seg.F, B)) && Cur.Fam == Pr.Seg.Fam;
		if (bLow)
		{
			// lying, kneeling or crouched low within one take: the drawing rolls him itself, so the slide is what the game moved
			// his feet point by on the screen meanwhile
			const float Best = float(FVector2D::Distance(Cur.FeetT, Pr.Seg.FeetT));
			const FString Key = Pr.View + Cur.Fam;
			Pr.Slide.FindOrAdd(Key).Add(Best);
			const FString WKey = TEXT("@") + Key;
			if (Best >= Pr.Jump.FindRef(WKey)) { Pr.Jump.Add(WKey, Best); Pr.JumpAt.Add(WKey, Pr.Scene + TEXT(" ") + Pr.Seg.Take + TEXT(">") + Cur.Take); }
		}
		else if (A.bOk && B.bOk && !A.bAir && !B.bAir && A.Cx.Num() && B.Cx.Num() && (Cur.Fam == Pr.Seg.Fam || (Standing(*Cur.F, A) && Standing(*Pr.Seg.F, B))))
		{
			float Best = 1e9f;
			for (float Xa : A.Cx) for (float Xb : B.Cx)
			{
				const FVector2D Wa = Cur.FeetT + FVector2D(Mx(A, Cur.bMir, Xa), A.Bottom), Wb = Pr.Seg.FeetT + FVector2D(Mx(B, Pr.Seg.bMir, Xb), B.Bottom);
				Best = FMath::Min(Best, float(FVector2D::Distance(Wa, Wb)));
			}
			const FString Key = Pr.View + (Cur.Fam == Pr.Seg.Fam ? Cur.Fam : Pr.Seg.Fam + TEXT(">") + Cur.Fam);
			Pr.Slide.FindOrAdd(Key).Add(Best);
			// the worst of each category, where it was
			const FString WKey = TEXT("@") + Key;
			if (Best >= Pr.Jump.FindRef(WKey)) { Pr.Jump.Add(WKey, Best); Pr.JumpAt.Add(WKey, Pr.Scene + TEXT(" ") + Pr.Seg.Take + TEXT(">") + Cur.Take); }
		}
		Pr.Seg = Cur;
	}
	Pr.Last = Cur;
}

namespace
{
	float Pctl(TArray<float> V, float Q) { if (!V.Num()) return 0.f; V.Sort(); return V[FMath::Clamp(int32(Q * (V.Num() - 1) + 0.5f), 0, V.Num() - 1)]; }
}

// -pfanimtest: the keeper's moments through the real game; the number of failed checks
int32 FPFMatch::GkMotionTest()
{
	using namespace PFGkMotion;
	constexpr float Dt = 1.f / 60.f;
	int32 Fails = 0;
	auto Check = [&](bool bOk, const FString& What) { if (!bOk) { ++Fails; UE_LOG(LogPF, Display, TEXT("PFGKMOTION FAILED: %s"), *What); } };
	int32 GK0 = -1, GK1 = -1;
	for (const FPFPlayer& Q : P) if (Q.bKeeper) (Q.Team == 0 ? GK0 : GK1) = Q.Index;
	if (GK0 < 0 || GK1 < 0) { Check(false, TEXT("two keepers")); return Fails; }
	if (!PFGkMotion::AlphaOf(Sets[P[GK1].SpriteSet])) { Check(false, TEXT("the keeper atlas can be read")); return Fails; }
	// the -pfgkhold sets (carrying the ball) and the -pfgkmoves sets, loaded as they are (France colours) for the carry scenes
	TArray<TPair<FString, int32>> Extra;
	for (const TCHAR* R : { TEXT("keeper_gkhold_a"), TEXT("keeper_gkhold_c"), TEXT("keeper_back_gkhold_a"), TEXT("keeper_back_gkhold_c") })
		if (FPaths::FileExists(PF::DataPath(FString::Printf(TEXT("GameData/Sprites/W98A/%s.json"), R)))) { const FString Id = FString::Printf(TEXT("W98A/%s"), R); const int32 I = SpriteFor(Id); if (SetIndex.Contains(Id)) Extra.Add({ FString(R), I }); }
	PF::FRng TR(1717);
	FGkProbe Pr;
	int32 Steps = 0;
	auto Clear = [&]()
	{
		for (FPFPlayer& Q : P)
		{
			Q.bSentOff = !Q.bKeeper;
			Q.Pos = FVector2D(-40.f + Q.Index * 3.f, -33.f); Q.Vel = FVector2D::ZeroVector; Q.Facing = FVector2D(1, 0); Q.Wish = FVector2D::ZeroVector;
			Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0.f; Q.ReactWait = 0.f; Q.AIThink = 0.3f; Q.SetT = 0.f; Q.KickTarget = -1;
		}
		P[GK0].Pos = FVector2D(-GHalfLen + 0.5f, 0.f); P[GK0].Facing = FVector2D(1, 0);
		P[GK1].Pos = FVector2D(GHalfLen - 0.5f, 0.f); P[GK1].Facing = FVector2D(-1, 0);
		// one team-mate of each keeper free, 14-24 m out, for his throws and rolls (the rest stand off the pitch)
		for (int32 t = 0; t < 2; ++t) for (FPFPlayer& Q : P) if (!Q.bKeeper && Q.Team == t)
		{
			const float Gk = t == 0 ? -GHalfLen : GHalfLen, Ik = Gk > 0.f ? -1.f : 1.f;
			Q.bSentOff = false; Q.Pos = FVector2D(Gk + Ik * TR.Range(14.f, 24.f), TR.Range(-14.f, 14.f)); break;
		}
		Ball = FPFBall(); Ball.Pos = FVector(0, 0, 0.11f);
		Phase = EPFPhase::Play; PhaseT = 0.f; HalfT = 10.f; Half = 1; bKeeperHands = false; HoldT = 0.f; Human = -1; PenShotT = -1.f; PathPos.Reset();
	};
	// run the game; the keeper K is measured every step (his set forced to the view)
	auto Run = [&](int32 K, int32 Set, float Sec, TFunctionRef<void(float)> Each, TFunctionRef<bool(float)> Stop, TFunctionRef<FPFPadInput(float)> Pad)
	{
		Pr.Reset();
		for (float T = 0.f; T < Sec; T += Dt)
		{
			Each(T);
			Step(Dt, Pad(T)); P[K].SpriteSet = Set; PresentTick(Dt);
			P[K].SpriteSet = Set; ++Steps;
			GkProbeSample(P[K], T, Pr);
			if (Stop(T)) break;
		}
	};
	auto NoPad = [](float) { return FPFPadInput(); };
	auto Never = [](float) { return false; };
	auto Nothing = [](float) {};
	auto Launch = [&](const FVector& From, const FVector& To, float Tt, int32 Team)
	{
		Ball.Owner = -1; bKeeperHands = false; Ball.Pos = From;
		FVector V = (To - From) / Tt; V.Z = (To.Z - From.Z) / Tt + 0.5f * 13.f * Tt;
		Ball.Vel = V; Ball.LastKind = int32(EPFKick::Shot); Ball.LastTeam = Team; Ball.LastTouch = -1; Ball.bBeatsKeeper = false; Ball.Spin = 0.f; Ball.Curl = 0.f;
	};
	for (int32 View = 0; View < 2; ++View)
	{
		// the front set's keeper defends the north goal (GK1 here), the back set's the south one (GK0)
		const int32 K = View == 0 ? GK1 : GK0;
		const int32 Set = View == 0 ? P[K].SetFront : P[K].SetBack;
		if (Set < 0) continue;
		const float Gx = View == 0 ? GHalfLen : -GHalfLen, In = Gx > 0.f ? -1.f : 1.f;
		const FString VN = View == 0 ? TEXT("front") : TEXT("back");
		const FPFSpriteSet& S = Sets[Set];
		Pr.View = VN + TEXT(":");
		// 1. every dive take: missed (his own get-up take after), parried, held; then he walks back to his place
		int32 Dn = 0;
		for (const TCHAR* Fam : { TEXT("gk_dive_low"), TEXT("gk_dive_high") })
			if (const TArray<FName>* Pool = S.AnimTakes.Find(Fam))
				for (int32 i = 0; i < Pool->Num(); ++i)
				{
					const FName Take = (*Pool)[i];
					const int32 Out = Dn % 3;   // 0 missed, 1 parried, 2 held
					const float Side = (Dn / 3) % 2 ? 1.f : -1.f;
					Clear(); ++Dn;
					FPFPlayer& Kp = P[K]; Kp.SpriteSet = Set;
					Ball.Pos = FVector(Gx + In * TR.Range(16.f, 26.f), TR.Range(-14.f, 14.f), 0.11f); Ball.Owner = -1; Ball.Vel = FVector::ZeroVector;
					const bool bHigh = FString(Fam).Contains(TEXT("high"));
					const bool bRight = (Side * (Gx > 0 ? -1 : 1)) > 0;
					StartClip(Kp, bHigh ? (bRight ? TEXT("gk_dive_high_R") : TEXT("gk_dive_high_L")) : (bRight ? TEXT("gk_dive_low_R") : TEXT("gk_dive_low_L")));
					Kp.Act = EPFAct::Dive; Kp.DiveDir = FVector2D(0.f, Side * TR.Range(0.55f, 1.f)); Kp.KickAnim = Take; Kp.Facing = FVector2D(In, 0.f); Kp.bOneHand = false;
					Pr.Scene = FString::Printf(TEXT("%s dive %s %s"), *VN, *Take.ToString(), Out == 0 ? TEXT("missed") : Out == 1 ? TEXT("parried") : TEXT("held"));
					bool bTouched = false;
					Run(K, Set, 4.5f, [&](float T)
					{
						if (!bTouched && Out > 0 && P[K].ActT >= (P[K].Clip.ToString().Contains(TEXT("high")) ? 0.45f : 0.29f) * 0.8f)
						{
							bTouched = true;
							if (Out == 2) { Ball.Pos = FVector(P[K].Pos, 0.3f); Ball.Vel = FVector::ZeroVector; GiveKeeperHands(P[K]); P[K].AIThink = 2.5f; }
							OnDiveTouch(P[K], Out == 2);
						}
					}, Never, NoPad);
				}
		// 2. the standing saves: a low ball and a high ball caught, the punch, the tip over, the standing parry (each take in turn)
		struct FStand { const TCHAR* Clip; const TCHAR* Anim; bool bDive; int32 Out; };
		const FStand Stands[] = { { TEXT("gk_catch"), TEXT("gk_catch"), true, 2 }, { TEXT("gk_catch_high"), TEXT("gk_high"), true, 2 }, { TEXT("gk_punch"), TEXT("gk_punch"), false, 0 },
			{ TEXT("gk_tip"), TEXT("gk_tip"), true, 0 }, { TEXT("gk_parry"), TEXT("gk_parry"), true, 0 } };
		for (const FStand& St : Stands)
		{
			const TArray<FName>* Pool = S.AnimTakes.Find(St.Anim);
			const int32 N = FMath::Max(1, Pool ? Pool->Num() : 1);
			for (int32 i = 0; i < N; ++i)
			{
				Clear();
				FPFPlayer& Kp = P[K]; Kp.SpriteSet = Set;
				Ball.Pos = FVector(Gx + In * TR.Range(16.f, 26.f), TR.Range(-10.f, 10.f), 0.11f);
				Kp.ActN = i - 1 - Kp.Index;   // StartClip adds one: the take seeded by Index + ActN is take i
				StartClip(Kp, St.Clip); if (St.bDive) { Kp.Act = EPFAct::Dive; Kp.DiveDir = FVector2D::ZeroVector; } Kp.Facing = FVector2D(In, 0.f);
				Pr.Scene = FString::Printf(TEXT("%s %s %d"), *VN, St.Clip, i);
				bool bTouched = false;
				Run(K, Set, 3.f, [&](float T)
				{
					if (!bTouched && St.Out == 2 && T >= 0.18f) { bTouched = true; Ball.Pos = FVector(P[K].Pos, 1.f); Ball.Vel = FVector::ZeroVector; GiveKeeperHands(P[K]); P[K].AIThink = 1.6f; }
				}, Never, NoPad);
			}
		}
		// 3. real shots, read by the keeper: low and high, at him and wide, from 14 to 22 m
		for (int32 n = 0; n < 24; ++n)
		{
			Clear();
			P[K].SpriteSet = Set;
			const FVector From(Gx + In * TR.Range(14.f, 22.f), TR.Range(-9.f, 9.f), 0.15f);
			const float Ty = (n % 4 == 0) ? TR.Range(-0.4f, 0.4f) : TR.Range(-3.3f, 3.3f), Tz = n % 2 ? TR.Range(0.2f, 0.6f) : TR.Range(1.2f, 2.1f);
			const float Tt = TR.Range(0.75f, 1.1f);
			Pr.Scene = FString::Printf(TEXT("%s shot %d"), *VN, n);
			bool bGo = false;
			Run(K, Set, 5.5f, [&](float T) { if (!bGo && T >= 0.8f) { bGo = true; Launch(From, FVector(Gx + (Gx > 0 ? 0.3f : -0.3f), Ty, Tz), Tt, 1 - P[K].Team); } }, [&](float T) { return Phase != EPFPhase::Play; }, NoPad);
		}
		// 4. back to his place and across his goal: the ball rolled slowly across the edge of the box, then left still out wide
		for (int32 n = 0; n < 4; ++n)
		{
			Clear();
			P[K].SpriteSet = Set;
			P[K].Pos = FVector2D(Gx + In * TR.Range(1.f, 4.f), TR.Range(-3.f, 3.f));
			const float Y0 = n % 2 ? -20.f : 20.f;
			Ball.Pos = FVector(Gx + In * TR.Range(17.f, 24.f), Y0, 0.11f); Ball.Vel = FVector(0.f, -FMath::Sign(Y0) * TR.Range(3.f, 6.f), 0.f); Ball.LastKind = 0;
			Pr.Scene = FString::Printf(TEXT("%s across %d"), *VN, n);
			Run(K, Set, 6.f, Nothing, Never, NoPad);
		}
		// 4b. a ground ball rolled to him from 10-14 m: gathered
		for (int32 n = 0; n < 4; ++n)
		{
			Clear();
			P[K].SpriteSet = Set;
			const FVector From(Gx + In * TR.Range(10.f, 14.f), TR.Range(-4.f, 4.f), 0.11f);
			Ball.Pos = From; Ball.Vel = FVector((P[K].Pos - FVector2D(From.X, From.Y)).GetSafeNormal() * TR.Range(4.f, 7.f), 0.f); Ball.LastKind = 0; Ball.LastTeam = 1 - P[K].Team;
			Pr.Scene = FString::Printf(TEXT("%s ground ball %d"), *VN, n);
			Run(K, Set, 6.f, Nothing, Never, NoPad);
		}
		// 5. carrying the ball (the pad's keeper walks it about his area) with each -pfgkhold set of this view
		for (const TPair<FString, int32>& E : Extra)
		{
			if (E.Key.Contains(TEXT("back")) != (View == 1)) continue;
			Clear();
			P[K].SpriteSet = E.Value; P[K].Pos = FVector2D(Gx + In * 6.f, 0.f);
			Ball.Pos = FVector(P[K].Pos, 1.f); GiveKeeperHands(P[K]); Human = K; P[K].AIThink = 99.f;
			Pr.Scene = FString::Printf(TEXT("%s carry %s"), *VN, *E.Key);
			Run(K, E.Value, 8.f, [&](float T) { HoldT = 2.f; }, Never, [&](float T)
			{
				FPFPadInput Pd; const int32 Leg = int32(T / 1.f) % 8; const float A = Leg * 45.f;
				Pd.Move = FVector2D(FMath::Sin(FMath::DegreesToRadians(A)), FMath::Cos(FMath::DegreesToRadians(A))) * (Leg % 2 ? 0.6f : 1.f);
				return Pd;
			});
		}
		// 6. -pfgkmoves: the seven new moves (the low catch is scene 2's gk_catch, the gather scene 4b's): throw, roll and punt
		// from his hands to a team-mate, the dive at a forward's feet (with the ball and without), beaten
		if (PFGkMoves::On())
		{
			struct FMv { const TCHAR* Clip; EPFKick Kick; float Dist; };
			const FMv Mvs[] = { { TEXT("gk_throw"), EPFKick::Throw, 26.f }, { TEXT("gk_throw"), EPFKick::Throw, 12.f }, { TEXT("gk_punt"), EPFKick::Punt, 45.f } };
			for (int32 Side = 0; Side < 2; ++Side)
				for (const FMv& Mv : Mvs)
				{
					Clear();
					FPFPlayer& Kp = P[K]; Kp.SpriteSet = Set; Kp.Pos = FVector2D(Gx + In * 8.f, 0.f);
					Ball.Pos = FVector(Kp.Pos, 1.f); GiveKeeperHands(Kp); HoldT = 2.f;
					StartClip(Kp, Mv.Clip, Mv.Kick); Kp.KickAim = FVector2D(Gx + In * (8.f + Mv.Dist * 0.8f), (Side ? -1.f : 1.f) * Mv.Dist * 0.5f); Kp.KickPower = 0.6f; Kp.KickTarget = -1;
					Pr.Scene = FString::Printf(TEXT("%s %s %.0f m %s"), *VN, Mv.Clip, Mv.Dist, Side ? TEXT("right") : TEXT("left"));
					Run(K, Set, 2.5f, Nothing, Never, NoPad);
				}
			for (int32 n = 0; n < 4; ++n)
			{
				Clear();
				FPFPlayer& Kp = P[K]; Kp.SpriteSet = Set; Kp.Pos = FVector2D(Gx + In * 5.f, 0.f);
				const FVector2D BallAt = Kp.Pos + FVector2D(In * 1.1f, (n % 2 ? -0.6f : 0.6f));
				Ball.Pos = FVector(BallAt, 0.11f);
				StartClip(Kp, TEXT("gk_smother")); Kp.Act = EPFAct::Dive; Kp.DiveDir = (BallAt - Kp.Pos).GetSafeNormal() * 0.3f;
				if (n < 2) { GiveKeeperHands(Kp); Kp.ActLen = 0.95f; }
				Pr.Scene = FString::Printf(TEXT("%s smother %d %s"), *VN, n, n < 2 ? TEXT("held") : TEXT("blocked"));
				Run(K, Set, 2.5f, Nothing, Never, NoPad);
			}
			Clear();
			P[K].SpriteSet = Set; P[K].Act = EPFAct::Celebrate; P[K].Clip = TEXT("dejected"); P[K].ActT = 0.f; P[K].ActLen = 99.f;
			Pr.Scene = FString::Printf(TEXT("%s conceded"), *VN);
			Run(K, Set, 2.5f, Nothing, Never, NoPad);
		}
	}
	// ---- the numbers (sprite texels; 1 texel = 0.92 screen pixels at the match camera)
	TArray<FString> Keys; Pr.Slide.GetKeys(Keys); Keys.Sort();
	float WorstLoco = 0.f, WorstHand = 0.f, WorstJump = 0.f; FString WLoco, WHand, WJump;
	// the dive's travel from take-off to the start of its get-up is the heads-keepers branch's (gkdive2): reported, not checked here
	auto Owned = [](const FString& K) { return K.EndsWith(TEXT(":gk_dive_low")) || K.EndsWith(TEXT(":gk_dive_high")); };
	for (const FString& Ky : Keys)
	{
		const TArray<float>& V = Pr.Slide[Ky];
		const float P50 = Pctl(V, 0.5f), P95 = Pctl(V, 0.95f), Mx = Pctl(V, 1.f);
		UE_LOG(LogPF, Display, TEXT("PFGKMOTION slide %-34s n %5d  median %5.1f  p95 %5.1f  max %5.1f  (worst: %s)%s"), *Ky, V.Num(), P50, P95, Mx, *Pr.JumpAt.FindRef(TEXT("@") + Ky), Owned(Ky) ? TEXT(" [dive travel: heads-keepers]") : TEXT(""));
		if (Owned(Ky)) continue;
		if (Ky.Contains(TEXT(">"))) { if (P95 > WorstHand) { WorstHand = P95; WHand = Ky; } }
		else if (P95 > WorstLoco) { WorstLoco = P95; WLoco = Ky; }
	}
	TArray<FString> JK; Pr.Jump.GetKeys(JK); JK.Sort();
	for (const FString& Ky : JK)
	{
		if (Ky.StartsWith(TEXT("@"))) continue;
		UE_LOG(LogPF, Display, TEXT("PFGKMOTION jump  %-34s max %5.1f  (%s)"), *Ky, Pr.Jump[Ky], *Pr.JumpAt.FindRef(Ky));
		if (Pr.Jump[Ky] > WorstJump && !Ky.Contains(TEXT(">gk_dive"))) { WorstJump = Pr.Jump[Ky]; WJump = Ky; }
	}
	UE_LOG(LogPF, Display, TEXT("PFGKMOTION %d steps; worst slide p95 %.1f (%s), worst hand-over slide p95 %.1f (%s), worst snap %.1f (%s), position jump %.2f m (%s), into the net %d steps (%.2f m)"),
		Steps, WorstLoco, *WLoco, WorstHand, *WHand, WorstJump, *WJump, Pr.PosJump, *Pr.PosJumpAt, Pr.NetN, Pr.NetDepth);
	// ---- the limits (texels; 1 texel = 0.92 screen pixels at 1080p, the keeper is ~92 texels tall, a boot ~14 long)
	//  in-place takes (get-ups, saves, the set and ready stances, the new moves): p95 slide <= 16. The game holds a planted
	//    foot through any change of up to 14 texels between two frames (GkSettle); a bigger one is a step the drawing
	//    means. 16 = a boot's length: under it, between two frames 70 ms apart, it reads as the step it is drawn as.
	//  his walk, run and the walk with the ball: p95 slide <= 34. Their drawings step 0.45 m (walk) and 0.96 m (run) a cycle
	//    and his legs now keep up to 2.2 / 2.6 cycles a second; above that a keeper going at 3-6 m/s slides, as every
	//    player does (the run is the outfield run: v0.8's cadence). 34 = the run's worst before this round: no worse.
	//  hand-overs (out of a save, a get-up or an in-place take; not into the dive, the takeoff is the heads-keepers
	//    branch's): snap <= 40 (body centre when lying, planted foot when standing). A lying body's centre moves ~25-35
	//    texels between two frames of a roll as drawn; 40 is that plus the room the goal line leaves him.
	//  position: never more than 1.6 m in one step (a hand-over moves him at most 1.5 m); never behind his goal line.
	static const TCHAR* const InPlace[] = { TEXT(":gk_getup"), TEXT(":gk_parry"), TEXT(":gk_tip"), TEXT(":gk_high"), TEXT(":gk_punch"), TEXT(":gk_set"), TEXT(":gk_ready"),
		TEXT(":gk_catch"), TEXT(":gk_smother"), TEXT(":gk_conceded"), TEXT(":gkm_catch"), TEXT(":gkm_conceded"), TEXT(":gkm_pickup"), TEXT(":gkm_punt"), TEXT(":gkm_roll"),
		TEXT(":gkm_smother"), TEXT(":gkm_throw") };
	for (const FString& Ky : Keys)
	{
		if (Owned(Ky) || Ky.Contains(TEXT(">"))) continue;
		const float P95 = Pctl(Pr.Slide[Ky], 0.95f);
		bool bIn = false; for (const TCHAR* I : InPlace) bIn |= Ky.EndsWith(I);
		if (bIn) Check(P95 <= 16.f, FString::Printf(TEXT("in-place take %s slides p95 %.1f texels (limit 16)"), *Ky, P95));
		else if (Ky.EndsWith(TEXT(":walk")) || Ky.EndsWith(TEXT(":run")) || Ky.EndsWith(TEXT(":gk_hold_walk"))) Check(P95 <= 34.f, FString::Printf(TEXT("%s slides p95 %.1f texels (limit 34)"), *Ky, P95));
	}
	for (const FString& Ky : JK)
	{
		if (Ky.StartsWith(TEXT("@")) || Ky.Contains(TEXT(">gk_dive"))) continue;
		FString From, To; Ky.Split(TEXT(">"), &From, &To); From.Split(TEXT(":"), nullptr, &From);
		if (!PFGkMotion::Handover(From, To)) continue;
		Check(Pr.Jump[Ky] <= 40.f, FString::Printf(TEXT("hand-over %s snaps %.1f texels (limit 40) at %s"), *Ky, Pr.Jump[Ky], *Pr.JumpAt.FindRef(Ky)));
	}
	Check(Pr.PosJump <= 1.6f, FString::Printf(TEXT("his position jumped %.2f m in one step (%s)"), Pr.PosJump, *Pr.PosJumpAt));
	Check(Pr.NetN == 0, FString::Printf(TEXT("behind his goal line in play for %d steps (%.2f m)"), Pr.NetN, Pr.NetDepth));
	return Fails;
}
