// Proper Football v0.18 match-keepers - the ball in the keeper's hands.
//
// Owner: "When the goalkeepers make a catching save, the ball ends up in the actual hands and stays there." Until v0.17 a
// frame with no glove anchor (every dive frame, every get-up, the old smother) drew the held ball against his body: its
// centre, a quarter up from his lowest row (GkHeldBody) - beside his gloves, often on his belly while his arms were out.
// Now Tools/coupe/gk_gloves.py measures where the gloves are drawn in every frame he can hold the ball in (light grey /
// white texels that are not kit in the set's part map, the two largest blobs) and writes <role>_gloves.json; the game
// draws the held ball there (a frame's own hand anchor first where it is on his gloves; before GkHeldBody):
//   both gloves within 20 texels of each other: their middle (the ball between his hands)
//   apart: the glove nearer where the ball was (the hand it is in stays the hand it is in, frame to frame, take to take)
// The moment he catches it, the ball goes on from where it was drawn into his gloves at its own pace (GkCatchBlend)
// instead of jumping there; from one take to the next it is in the new frame's gloves at once (v0.17 carried it over at 9
// texels a frame, off his hands for up to 19 frames). Ship state on; -pfnogkgloves: as v0.17.
// -pfgkgetball (candidate, off): after a diving catch he gets up holding it with anim-new's gk_getball takes (PFPresent).
//
// -pfanimtest (GkCatchTest): every frame of every catch at both ends (real shots read by the keeper, each dive take held to
// each side, the standing catches, the smother) through the get-up and the hold to the release (throw, roll, punt, drop
// kick): the drawn ball's centre against the drawn gloves of the frame drawn, and the ball never leaving his hands but by
// a release.
#include "PFMatch.h"
#include "PFSprites.h"
#include "PFCore.h"
#include "PFMoves.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"

bool PFGkCatch::On()
{
	static const bool b = PF::Ship(TEXT("gkgloves"));
	return b;
}

bool PFGkGetBall::On()
{
	static const bool b = FParse::Param(FCommandLine::Get(), TEXT("pfgkgetball"));
	return b;
}

// a held dive's get-up: Def (0.42 s), or with -pfgkgetball and gk_getball takes in his set, the longest of them at its own
// frame times (the take plays whole, then the 0.10 s hold)
float FPFMatch::GkGetUpLen(const FPFPlayer& K, float Def) const
{
	if (!PFGkGetBall::On() || GkOldMotion() || !Sets.IsValidIndex(K.SpriteSet)) return Def;
	const FPFSpriteSet& S = Sets[K.SpriteSet];
	const TArray<FName>* Takes = S.AnimTakes.Find(TEXT("gk_getball"));
	float L = Def;
	if (Takes) for (const FName& T : *Takes) if (const FPFAnim* A = S.Anims.Find(T)) L = FMath::Max(L, A->N * A->Dt / FMath::Max(0.3f, K.A.AnimRate));
	return L;
}

void PFGkCatch::Load(const FString& Role, TMap<FName, FVector2D>& Gloves, TMap<FName, TArray<FVector3f>>& Blobs)
{
	// (read with the switch off too: -pfanimtest measures v0.17's held ball against the same gloves)
	if (!Role.StartsWith(TEXT("keeper"))) return;
	struct FG { TMap<FName, FVector2D> G; TMap<FName, TArray<FVector3f>> B; };
	static TMap<FString, FG> Cache;
	if (const FG* Hit = Cache.Find(Role)) { Gloves.Append(Hit->G); Blobs.Append(Hit->B); return; }
	FG& N = Cache.Add(Role);
	const FString Rel = FString::Printf(TEXT("GameData/Sprites/W98A/%s_gloves.json"), *Role);
	if (!FPaths::FileExists(PF::DataPath(Rel))) { UE_LOG(LogPF, Warning, TEXT("PF gkgloves: no %s (Tools/coupe/gk_gloves.py makes it): the held ball goes where it did"), *Rel); return; }
	TSharedPtr<FJsonObject> J = PF::LoadJson(Rel);
	const TSharedPtr<FJsonObject>* Fr = nullptr;
	if (!J.IsValid() || !J->TryGetObjectField(TEXT("frames"), Fr)) return;
	for (const auto& KV : (*Fr)->Values)
	{
		const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
		if (A.Num() < 3) continue;
		const FName K(*KV.Key);
		N.G.Add(K, FVector2D(A[0]->AsNumber(), A[1]->AsNumber()));
		TArray<FVector3f>& B = N.B.Add(K);
		for (const TSharedPtr<FJsonValue>& V : A[2]->AsArray())
		{
			const TArray<TSharedPtr<FJsonValue>>& C = V->AsArray();
			if (C.Num() >= 3) B.Add(FVector3f(float(C[0]->AsNumber()), float(C[1]->AsNumber()), float(C[2]->AsNumber())));
		}
	}
	UE_LOG(LogPF, Log, TEXT("PF gkgloves: %s (%d frames with his gloves drawn)"), *Role, N.G.Num());
	Gloves.Append(N.G); Blobs.Append(N.B);
}

namespace PFGkCatchN
{
	inline float Tpp(const FPFProjection& Proj, const FPFSpriteSet& S, float HScale) { return S.Texels * 64.f / FMath::Max(1e-3f, float(Proj.Az.Size()) * HScale * FPFMatch::PlayerHeightM); }
}

// the glove point Draw and GkHoldAt use for a frame with no hand anchor: the glove the ball is in this tick (GkGlovePre),
// else the frame's measured glove point; none with -pfnogkgloves
const FVector2D* FPFMatch::GkGloveFor(const FPFSpriteSet& S, EPFDir Dir, FName Pose, const FPFPlayer* K) const
{
	if (!PFGkCatch::On()) return nullptr;
	if (K && K->bGkHand && K->GkHandPose == Pose) return &K->GkHand;
	return S.GloveAt(Dir, Pose);
}

// PresentTick, before GkDrawSettle: which drawn glove holds the ball. Both gloves together (within 20 texels): between them,
// as measured. Apart: the glove nearer where the ball was last tick (its hold point; the tick he catches it, the free ball),
// so it stays in the hand it is in from frame to frame and from take to take (a dive into its get-up) and goes into the hand
// nearer it as he catches it; a glove over 40 texels from it (a new drawing) leaves the measured point
void FPFMatch::GkGlovePre(FPFPlayer& K)
{
	K.bGkHand = false;
	if (K.bKeeper && K.Team >= 0 && K.Team <= 1) { bGkPrev[K.Team] = K.bGkBallHad; GkPrevScr[K.Team] = K.GkBallScr; GkPrevPose[K.Team] = K.GkBallPose; }   // last tick's drawn ball (GkCatchBlend)
	if (!K.bKeeper || !PFGkCatch::On() || GkOldMotion() || !Sets.IsValidIndex(K.SpriteSet) || K.Team < 0 || K.Team > 1) return;
	const bool bHeld = Ball.Owner == K.Index && (bKeeperHands || (K.Act == EPFAct::Clip && (K.PendingKick == EPFKick::Throw || K.PendingKick == EPFKick::Punt)));
	if (!bHeld) return;
	bool bMir = false; FName Pose; uint8 Slot = 0;
	if (!GkDrawnFrame(K, bMir, Pose, &Slot)) return;
	const FPFSpriteSet& S = Sets[K.SpriteSet];
	const EPFDir D = EPFDir(Slot);
	const FVector2D* G = S.GloveAt(D, Pose);
	const TArray<FVector3f>* B = S.GloveBlobsAt(D, Pose);
	if (!G) return;
	FVector2D Out = *G;
	// the frame's own anchor (gkhold, moves2) where it is on his gloves: the ball's edge within 2 texels of a glove's; one
	// drawn beside them (gkm_catch_00_f02: 4.7 texels off) gives way to the gloves as drawn
	if (const FVector2D* Ha = S.HandAt(D, Pose))
	{
		const FVector2D Hr = *Ha - S.Pivot;
		float Gap = 1e9f;
		if (B) for (const FVector3f& Gb : *B) Gap = FMath::Min(Gap, float(FVector2D::Distance(Hr, FVector2D(Gb.X, Gb.Y))) - Gb.Z - 6.f);
		if (B && B->Num() >= 2)
		{
			const FVector2D A((*B)[0].X, (*B)[0].Y), C((*B)[1].X, (*B)[1].Y), Ab = C - A;
			if (Ab.Size() <= 30.f) Gap = FMath::Min(Gap, float(FVector2D::Distance(Hr, A + Ab * FMath::Clamp(float(FVector2D::DotProduct(Hr - A, Ab) / FMath::Max(1e-3, Ab.SizeSquared())), 0.f, 1.f))) - 6.f);
		}
		if (!B || !B->Num() || Gap <= 2.f) return;
		// off his gloves: the glove (or the pair's middle) nearest the anchor
		if (B->Num() >= 2 && FVector2D::Distance(FVector2D((*B)[0].X, (*B)[0].Y), FVector2D((*B)[1].X, (*B)[1].Y)) > 20.f)
		{
			const FVector2D A((*B)[0].X, (*B)[0].Y), C((*B)[1].X, (*B)[1].Y);
			Out = FVector2D::Distance(A, Hr) <= FVector2D::Distance(C, Hr) ? A : C;
		}
		K.GkHand = Out; K.GkHandPose = Pose; K.bGkHand = true;
		return;
	}
	const FVector2D Feet = Proj.GroundToAtlas(GkDrawPos(K)) * PFGkCatchN::Tpp(Proj, S, HeightScale);
	bool bPrev = false; FVector2D Prev = FVector2D::ZeroVector;
	if (K.bGkBallHad) { Prev = K.GkBallScr - K.GkBallBlend - Feet; bPrev = true; }
	else if (bGkFreeLast[K.Team]) { Prev = GkFreeScr[K.Team] - Feet; bPrev = true; }
	if (bPrev && B && B->Num() >= 2)
	{
		if (bMir) Prev.X = -Prev.X;
		const FVector2D A((*B)[0].X, (*B)[0].Y), C((*B)[1].X, (*B)[1].Y);
		if (FVector2D::Distance(A, C) > 20.f)
		{
			const FVector2D Nr = FVector2D::Distance(A, Prev) <= FVector2D::Distance(C, Prev) ? A : C;
			if (FVector2D::Distance(Nr, Prev) < 40.f) Out = Nr;
		}
	}
	K.GkHand = Out; K.GkHandPose = Pose; K.bGkHand = true;
}

// PresentTick, after GkDrawSettle: the free ball's drawn place each tick; the tick he takes it in his hands, the ball goes on
// from there into his gloves at its own pace (at least GkDrawSettle's 9 texels a frame) instead of jumping there (up to 60
// texels: GkDrawSettle's limit). GkCatchFrom: how far it was (tests; measured with the switch off too)
void FPFMatch::GkCatchBlend(FPFPlayer& K)
{
	if (!K.bKeeper || !Sets.IsValidIndex(K.SpriteSet) || K.Team < 0 || K.Team > 1) return;
	const int32 Tm = K.Team;
	const FPFSpriteSet& S = Sets[K.SpriteSet];
	const bool bHeld = Ball.Owner == K.Index && bKeeperHands;
	if (!bHeld)
	{
		const bool bFree = Ball.Owner < 0;
		FPFProjection Pv = Proj; Pv.Az *= HeightScale;
		const FVector2D Now = Pv.ToAtlas(Ball.Pos) * PFGkCatchN::Tpp(Proj, S, HeightScale);
		GkFreeStep[Tm] = bGkFreeLast[Tm] && bFree ? Now - GkFreeScr[Tm] : FVector2D::ZeroVector;
		GkFreeScr[Tm] = Now; bGkFreeLast[Tm] = bFree; bGkCatchIn[Tm] = false; bGkCarry[Tm] = false;
		return;
	}
	const bool bApply = PFGkCatch::On() && !GkOldMotion();
	if (bGkFreeLast[Tm])
	{
		bGkFreeLast[Tm] = false;
		if (!K.bGkBallHad) return;   // (GkDrawSettle found no frame)
		const FVector2D Scr = K.GkBallScr - K.GkBallBlend;   // his glove this tick
		FVector2D Dv = GkFreeScr[Tm] - Scr;
		const float L = Dv.Size(), Step = FMath::Max(9.f, float(GkFreeStep[Tm].Size()));
		GkCatchFrom[Tm] = L;
		if (!bApply) return;
		Dv = (L <= Step || L - Step > 60.f) ? FVector2D::ZeroVector : Dv * ((L - Step) / L);
		K.GkBallBlend = Dv; K.GkBallScr = Scr + Dv; bGkCatchIn[Tm] = !Dv.IsZero();
		return;
	}
	if (bApply && bGkCatchIn[Tm] && !K.GkBallBlend.IsZero())
	{
		// going in: GkDrawSettle carried it on 9 texels; the rest at the ball's own pace
		const float Extra = FMath::Max(0.f, float(GkFreeStep[Tm].Size()) - 9.f), L = K.GkBallBlend.Size();
		const FVector2D Scr = K.GkBallScr - K.GkBallBlend;
		K.GkBallBlend = L <= Extra ? FVector2D::ZeroVector : K.GkBallBlend * ((L - Extra) / L);
		K.GkBallScr = Scr + K.GkBallBlend;
	}
	else
	{
		bGkCatchIn[Tm] = false;
		// from one take to the next (a dive into its get-up, the get-up into the hold): where the new frame draws his gloves
		// the ball is in them at once - the hands jump with the drawing and the ball with them (GkDrawSettle carried it over
		// at 9 texels a frame, off his gloves for up to 19 frames); where it draws none it still goes over as before. Into a
		// get-up the ball still never steps over 10 texels a frame (v0.17's rule: the smother's outstretched gloves are 33-64
		// texels from any get-up's, past GkDrawSettle's 60; gk_getball, -pfgkgetball, is the drawing that ends that): it is
		// carried over from where it was drawn, 9 texels a frame, until 10 are left
		if (!bApply || !K.bGkBallHad) { bGkCarry[Tm] = false; return; }
		bool bMir = false; FName Pose; uint8 Slot = 0;
		const bool bF = GkDrawnFrame(K, bMir, Pose, &Slot) != nullptr;
		const FVector2D Target = K.GkBallScr - K.GkBallBlend;   // his hold point this frame
		const bool bIntoUp = bF && Pose.ToString().StartsWith(TEXT("gk_getup")) && bGkPrev[Tm] && !GkPrevPose[Tm].ToString().StartsWith(TEXT("gk_getup"));
		if (bIntoUp && FVector2D::Distance(GkPrevScr[Tm], Target) > 10.f && FVector2D::Distance(GkPrevScr[Tm], Target) < 120.f) { bGkCarry[Tm] = true; GkCarryScr[Tm] = GkPrevScr[Tm]; }
		if (bGkCarry[Tm])
		{
			const FVector2D Want = Target - GkCarryScr[Tm];
			const float L = Want.Size();
			if (L <= 10.f || !bF || !Pose.ToString().StartsWith(TEXT("gk_get"))) bGkCarry[Tm] = false;
			else
			{
				GkCarryScr[Tm] += Want * (FMath::Min(9.f, L) / L);
				if (FVector2D::Distance(GkCarryScr[Tm], Target) <= 10.f) bGkCarry[Tm] = false;
				else { K.GkBallBlend = GkCarryScr[Tm] - Target; K.GkBallScr = GkCarryScr[Tm]; return; }
			}
		}
		if (!K.GkBallBlend.IsZero() && bF && ((K.bGkHand && K.GkHandPose == Pose) || S.HandAt(EPFDir(Slot), Pose) || S.GloveAt(EPFDir(Slot), Pose)))
		{
			K.GkBallScr = Target; K.GkBallBlend = FVector2D::ZeroVector;
		}
	}
}

namespace PFGkCatchT
{
	float Pctl(TArray<float> V, float Q) { if (!V.Num()) return 0.f; V.Sort(); return V[FMath::Clamp(int32(Q * (V.Num() - 1) + 0.5f), 0, V.Num() - 1)]; }
	// "gk_dive_low_03_f07_dr" -> "gk_dive_low"; "gkm_catch_01_f02" -> "gkm_catch"; "gk_hold_walk_f03" -> "gk_hold_walk"
	FString Family(FString P)
	{
		if (P.EndsWith(TEXT("_dl")) || P.EndsWith(TEXT("_dr"))) P.LeftChopInline(3);
		int32 I = P.Find(TEXT("_f"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		if (I > 0 && I + 2 < P.Len() && FChar::IsDigit(P[I + 2])) P.LeftInline(I);
		const int32 L = P.Len();
		if (L > 3 && P[L - 3] == TCHAR('_') && FChar::IsDigit(P[L - 2]) && FChar::IsDigit(P[L - 1])) P.LeftChopInline(3);
		return P;
	}
	struct FStat { TArray<float> D; int32 Hidden = 0, Off = 0; float Worst = 0.f; FString WorstAt; };
}

// -pfanimtest: the ball in his gloves through every frame of his catches, both ends; the number of failed checks
int32 FPFMatch::GkCatchTest()
{
	using namespace PFGkCatchT;
	constexpr float Dt = 1.f / 60.f, GHalfLen = 52.5f;
	// the ball (12 texels across: BallR round) touching a drawn glove: no more than Lim texels of grass between its edge and
	// the glove's (a glove drawn 4-10 texels across; the pixel art's own outline)
	constexpr float Lim = 2.f, BallR = 6.f;
	int32 BlendRun = 0, MaxBlendRun = 0, CarryRun = 0, MaxCarryRun = 0;
	int32 Fails = 0;
	auto Check = [&](bool bOk, const FString& What) { if (!bOk) { ++Fails; UE_LOG(LogPF, Display, TEXT("PFGKCATCH FAILED: %s"), *What); } };
	int32 GK0 = -1, GK1 = -1;
	for (const FPFPlayer& Q : P) if (Q.bKeeper) (Q.Team == 0 ? GK0 : GK1) = Q.Index;
	if (GK0 < 0 || GK1 < 0) { Check(false, TEXT("two keepers")); return Fails; }
	const bool bOn = PFGkCatch::On();
	PF::FRng TR(1818);
	TMap<FString, FStat> St;            // view:family -> the ball's distance from his nearest drawn glove, frame by frame
	TArray<float> CatchIn;              // texels the ball went into his gloves from, the tick he caught it (real shots)
	int32 NShots = 0, Catches = 0, DiveCatches = 0, Drops = 0, Releases = 0, Frames = 0; FString DropAt;
	FString Scene, View;
	auto Clear = [&]()
	{
		for (FPFPlayer& Q : P)
		{
			Q.bSentOff = !Q.bKeeper;
			Q.Pos = FVector2D(-40.f + Q.Index * 3.f, -33.f); Q.Vel = FVector2D::ZeroVector; Q.Facing = FVector2D(1, 0); Q.Wish = FVector2D::ZeroVector;
			Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0.f; Q.ReactWait = 0.f; Q.AIThink = 0.3f; Q.SetT = 0.f; Q.KickTarget = -1;
			Q.GkPin = Q.GkLinePin = Q.GkBallBlend = FVector2D::ZeroVector; Q.GkLastF = nullptr; Q.bGkBallHad = false; Q.GkLineHold = 0.f; Q.DrawDir = 255; Q.LocoBand = 255;
		}
		P[GK0].Pos = FVector2D(-GHalfLen + 0.5f, 0.f); P[GK0].Facing = FVector2D(1, 0);
		P[GK1].Pos = FVector2D(GHalfLen - 0.5f, 0.f); P[GK1].Facing = FVector2D(-1, 0);
		for (int32 t = 0; t < 2; ++t) for (FPFPlayer& Q : P) if (!Q.bKeeper && Q.Team == t)
		{
			const float Gk = t == 0 ? -GHalfLen : GHalfLen, Ik = Gk > 0.f ? -1.f : 1.f;
			Q.bSentOff = false; Q.Pos = FVector2D(Gk + Ik * TR.Range(14.f, 24.f), TR.Range(-14.f, 14.f)); break;
		}
		Ball = FPFBall(); Ball.Pos = FVector(0, 0, 0.11f);
		Phase = EPFPhase::Play; PhaseT = 0.f; HalfT = 10.f; Half = 1; bKeeperHands = false; HoldT = 0.f; Human = -1; PenShotT = -1.f; PathPos.Reset();
		bGkFreeLast[0] = bGkFreeLast[1] = bGkCatchIn[0] = bGkCatchIn[1] = false; GkCatchFrom[0] = GkCatchFrom[1] = -1.f;
		for (FPFPlayer& Q : P) Q.bGkHand = false;
	};
	auto HeldNow = [&](const FPFPlayer& K) { return Ball.Owner == K.Index && (bKeeperHands || (K.Act == EPFAct::Clip && (K.PendingKick == EPFKick::Throw || K.PendingKick == EPFKick::Punt))); };
	// one drawn frame: the ball (where Draw's HeldBall puts it) against the gloves drawn in that frame
	auto Sample = [&](const FPFPlayer& K)
	{
		if (!HeldNow(K)) return;
		bool bMir = false; FName Pose; uint8 Slot = 0;
		const FPFFrame* F = GkDrawnFrame(K, bMir, Pose, &Slot);
		if (!F) return;
		const FPFSpriteSet& S = Sets[K.SpriteSet];
		const FString PS = Pose.ToString();
		const bool bDiveF = K.Act == EPFAct::Dive && !K.DiveDir.IsNearlyZero() && (PS.StartsWith(TEXT("gk_dive_")) || PS.StartsWith(TEXT("gk_get")) /* v0.18: gk_getup, gk_getball */ || PS.StartsWith(TEXT("gk_smother"))) && PS.Contains(TEXT("_f"));
		const EPFDir HD = bDiveF ? EPFDir::S : EPFDir(Slot);
		const FVector2D H = GkHoldAt(S, Pose, HD, bMir, &K) + K.GkBallBlend;
		// the frames the ball is on its way: into his gloves as he catches it, and from one take's hold point to the next's
		// (GkDrawSettle, at 9+ texels a frame): measured apart, and how many frames each such way lasts
		const bool bBlend = !K.GkBallBlend.IsZero();
		const bool bGoingIn = bGkCatchIn[K.Team] && bBlend;
		const bool bCarry = bGkCarry[K.Team] && bBlend && !bGoingIn;   // carried over into a get-up (10 texels a frame at most: v0.17)
		if (bBlend && !bGoingIn && !bCarry) ++BlendRun; else { MaxBlendRun = FMath::Max(MaxBlendRun, BlendRun); BlendRun = 0; }
		if (bCarry) ++CarryRun; else { MaxCarryRun = FMath::Max(MaxCarryRun, CarryRun); CarryRun = 0; }
		FStat& Sx = St.FindOrAdd(View + (bGoingIn ? TEXT("(going in)") : bCarry ? TEXT("(into a get-up)") : bBlend ? TEXT("(take to take)") : *Family(PS)));
		++Frames;
		const TArray<FVector3f>* B = S.GloveBlobsAt(HD, Pose);
		// (the gloves' measure is read whether or not the game draws the ball by it: -pfnogkgloves measures v0.17)
		if (!B || !B->Num()) { ++Sx.Hidden; return; }
		// the gap between the ball (6 texels round) and his nearest glove's edge (a disc of its drawn area); held between two
		// gloves up to 30 texels apart, the gap to the line between them
		float D = 1e9f;
		for (const FVector3f& G : *B) D = FMath::Min(D, float(FVector2D::Distance(H, FVector2D(bMir ? -G.X : G.X, G.Y))) - G.Z - BallR);
		if (B->Num() >= 2)
		{
			const FVector2D A(bMir ? -(*B)[0].X : (*B)[0].X, (*B)[0].Y), C(bMir ? -(*B)[1].X : (*B)[1].X, (*B)[1].Y);
			if (FVector2D::Distance(A, C) <= 30.f)
			{
				const FVector2D Ab = C - A; const float T01 = FMath::Clamp(float(FVector2D::DotProduct(H - A, Ab) / FMath::Max(1e-3, Ab.SizeSquared())), 0.f, 1.f);
				D = FMath::Min(D, float(FVector2D::Distance(H, A + Ab * T01)) - BallR);
			}
		}
		D = FMath::Max(0.f, D);
		Sx.D.Add(D);
		if (D > Lim) ++Sx.Off;
		if (D >= Sx.Worst) { Sx.Worst = D; Sx.WorstAt = Scene + TEXT(" ") + PS; }
	};
	// run the game for Sec; K measured every tick from the moment he holds it to his release; stops a little after it
	auto Run = [&](int32 K, int32 Set, float Sec, TFunctionRef<void(float)> Each, bool bShot)
	{
		bool bHad = false; float RelT = -1.f;
		for (float T = 0.f; T < Sec; T += Dt)
		{
			Each(T);
			const bool bWasFree = Ball.Owner < 0;
			Step(Dt, FPFPadInput()); P[K].SpriteSet = Set; PresentTick(Dt); P[K].SpriteSet = Set;
			const bool bHeld = HeldNow(P[K]);
			if (bHeld && !bHad && bShot)
			{
				++Catches; if (P[K].Act == EPFAct::Dive && !P[K].DiveDir.IsNearlyZero()) ++DiveCatches;
				if (bWasFree && GkCatchFrom[P[K].Team] >= 0.f) CatchIn.Add(GkCatchFrom[P[K].Team]);
				GkCatchFrom[P[K].Team] = -1.f;
			}
			if (bHeld) { bHad = true; Sample(P[K]); }
			else if (bHad && RelT < 0.f)
			{
				// out of his hands: a release is a kick of his (throw, roll, punt, goal kick from his hands); anything else is a drop
				RelT = T;
				const bool bRel = Ball.LastTouch == K && Ball.LastKind != int32(EPFKick::None);
				if (bRel) ++Releases;
				else if (Phase == EPFPhase::Play) { ++Drops; DropAt = Scene; }
			}
			if (RelT >= 0.f && T - RelT > 0.3f) break;
			if (Phase != EPFPhase::Play && !bHad) break;
		}
	};
	auto Launch = [&](const FVector& From, const FVector& To, float Tt, int32 Team)
	{
		Ball.Owner = -1; bKeeperHands = false; Ball.Pos = From;
		FVector V = (To - From) / Tt; V.Z = (To.Z - From.Z) / Tt + 0.5f * 13.f * Tt;
		Ball.Vel = V; Ball.LastKind = int32(EPFKick::Shot); Ball.LastTeam = Team; Ball.LastTouch = -1; Ball.bBeatsKeeper = false; Ball.Spin = 0.f; Ball.Curl = 0.f;
	};
	for (int32 Vw = 0; Vw < 2; ++Vw)
	{
		const int32 K = Vw == 0 ? GK1 : GK0;
		const int32 Set = Vw == 0 ? P[K].SetFront : P[K].SetBack;
		if (Set < 0) continue;
		const float Gx = Vw == 0 ? GHalfLen : -GHalfLen, In = Gx > 0.f ? -1.f : 1.f;
		View = Vw == 0 ? TEXT("front:") : TEXT("back:");
		const FPFSpriteSet& S = Sets[Set];
		Check(!bOn || S.Gloves.Num() > 0, FString::Printf(TEXT("%s set %s has its gloves measured"), *View, *S.Id));
		// 1. real shots read by the keeper (KeeperAI, MovePlayers' save): low and high, at him and wide, 11-24 m, soft to firm
		for (int32 n = 0; n < 40; ++n)
		{
			Clear(); P[K].SpriteSet = Set;
			const FVector From(Gx + In * TR.Range(11.f, 24.f), TR.Range(-10.f, 10.f), 0.15f);
			const float Ty = (n % 3 == 0) ? TR.Range(-0.5f, 0.5f) : TR.Range(-3.2f, 3.2f), Tz = n % 2 ? TR.Range(0.2f, 0.7f) : TR.Range(1.1f, 2.1f);
			const float Tt = TR.Range(0.8f, 1.5f);
			Scene = FString::Printf(TEXT("%s shot %d"), *View, n); ++NShots;
			bool bGo = false;
			Run(K, Set, 8.f, [&](float T) { if (!bGo && T >= 0.6f) { bGo = true; Launch(From, FVector(Gx + (Gx > 0 ? 0.3f : -0.3f), Ty, Tz), Tt, 1 - P[K].Team); } }, true);
		}
		// 2. each dive take held, to each side (the catch forced 80% of the way to the take's contact), then his get-up and release
		int32 Dn = 0;
		for (const TCHAR* Fam : { TEXT("gk_dive_low"), TEXT("gk_dive_high") })
			if (const TArray<FName>* Pool = S.AnimTakes.Find(Fam))
				for (int32 i = 0; i < Pool->Num(); ++i)
					for (int32 Sd = 0; Sd < 2; ++Sd)
					{
						const FName Take = (*Pool)[i];
						const float Side = Sd ? 1.f : -1.f;
						Clear(); ++Dn;
						FPFPlayer& Kp = P[K]; Kp.SpriteSet = Set;
						Ball.Pos = FVector(Gx + In * TR.Range(16.f, 26.f), TR.Range(-14.f, 14.f), 0.11f); Ball.Owner = -1; Ball.Vel = FVector::ZeroVector;
						const bool bHigh = FString(Fam).Contains(TEXT("high"));
						const bool bRight = (Side * (Gx > 0 ? -1 : 1)) > 0;
						StartClip(Kp, bHigh ? (bRight ? TEXT("gk_dive_high_R") : TEXT("gk_dive_high_L")) : (bRight ? TEXT("gk_dive_low_R") : TEXT("gk_dive_low_L")));
						Kp.Act = EPFAct::Dive; Kp.DiveDir = FVector2D(0.f, Side * TR.Range(0.55f, 1.f)); Kp.KickAnim = Take; Kp.Facing = FVector2D(In, 0.f); Kp.bOneHand = false;
						Scene = FString::Printf(TEXT("%s dive %s %s"), *View, *Take.ToString(), Sd ? TEXT("+y") : TEXT("-y"));
						bool bTouched = false;
						Run(K, Set, 7.f, [&](float T)
						{
							if (!bTouched && P[K].ActT >= (P[K].Clip.ToString().Contains(TEXT("high")) ? 0.45f : 0.29f) * 0.8f)
							{
								bTouched = true;
								Ball.Pos = FVector(P[K].Pos, 0.3f); Ball.Vel = FVector::ZeroVector; GiveKeeperHands(P[K]); P[K].AIThink = 1.2f;
								OnDiveTouch(P[K], true);
							}
						}, false);
					}
		// 3. the standing catches (each take): a low ball and a high one
		struct FStand { const TCHAR* Clip; const TCHAR* Anim; };
		const FStand Stands[] = { { TEXT("gk_catch"), TEXT("gk_catch") }, { TEXT("gk_catch_high"), TEXT("gk_high") } };
		for (const FStand& Sx : Stands)
		{
			const TArray<FName>* Pool = S.AnimTakes.Find(Sx.Anim);
			const int32 N = FMath::Max(1, Pool ? Pool->Num() : 1);
			for (int32 i = 0; i < N; ++i)
			{
				Clear();
				FPFPlayer& Kp = P[K]; Kp.SpriteSet = Set;
				Ball.Pos = FVector(Gx + In * TR.Range(16.f, 26.f), TR.Range(-10.f, 10.f), 0.11f);
				Kp.ActN = i - 1 - Kp.Index;
				StartClip(Kp, Sx.Clip); Kp.Act = EPFAct::Dive; Kp.DiveDir = FVector2D::ZeroVector; Kp.Facing = FVector2D(In, 0.f);
				Scene = FString::Printf(TEXT("%s %s %d"), *View, Sx.Clip, i);
				bool bTouched = false;
				Run(K, Set, 6.f, [&](float T)
				{
					if (!bTouched && T >= 0.18f) { bTouched = true; Ball.Pos = FVector(P[K].Pos, 1.f); Ball.Vel = FVector::ZeroVector; GiveKeeperHands(P[K]); P[K].AIThink = 1.2f; }
				}, false);
			}
		}
		// 4. the dive at a forward's feet, the ball held, each side
		for (int32 n = 0; n < 2; ++n)
		{
			Clear();
			FPFPlayer& Kp = P[K]; Kp.SpriteSet = Set; Kp.Pos = FVector2D(Gx + In * 5.f, 0.f);
			const FVector2D BallAt = Kp.Pos + FVector2D(In * 1.1f, (n % 2 ? -0.6f : 0.6f));
			Ball.Pos = FVector(BallAt, 0.11f);
			StartClip(Kp, TEXT("gk_smother")); Kp.Act = EPFAct::Dive; Kp.DiveDir = (BallAt - Kp.Pos).GetSafeNormal() * 0.3f;
			GiveKeeperHands(Kp); Kp.ActLen = 0.95f; Kp.AIThink = 1.2f;
			Scene = FString::Printf(TEXT("%s smother %d"), *View, n);
			Run(K, Set, 6.f, [](float) {}, false);
		}
		// 5. his releases from his hands: the throw (long and short) and the punt, each side
		struct FMv { const TCHAR* Clip; EPFKick Kick; float Dist; };
		const FMv Mvs[] = { { TEXT("gk_throw"), EPFKick::Throw, 26.f }, { TEXT("gk_throw"), EPFKick::Throw, 12.f }, { TEXT("gk_punt"), EPFKick::Punt, 45.f } };
		for (int32 Sd = 0; Sd < 2; ++Sd)
			for (const FMv& Mv : Mvs)
			{
				Clear();
				FPFPlayer& Kp = P[K]; Kp.SpriteSet = Set; Kp.Pos = FVector2D(Gx + In * 8.f, 0.f);
				Ball.Pos = FVector(Kp.Pos, 1.f); GiveKeeperHands(Kp); HoldT = 2.f;
				StartClip(Kp, Mv.Clip, Mv.Kick); Kp.KickAim = FVector2D(Gx + In * (8.f + Mv.Dist * 0.8f), (Sd ? -1.f : 1.f) * Mv.Dist * 0.5f); Kp.KickPower = 0.6f; Kp.KickTarget = -1;
				Scene = FString::Printf(TEXT("%s %s %.0f m %s"), *View, Mv.Clip, Mv.Dist, Sd ? TEXT("right") : TEXT("left"));
				Run(K, Set, 3.f, [](float) {}, false);
			}
	}
	// ---- the numbers (atlas texels; the keeper is ~92 tall, the held ball 12 across, a glove 6-9)
	TArray<FString> Keys; St.GetKeys(Keys); Keys.Sort();
	int32 AllN = 0, AllOff = 0, AllHidden = 0;
	// the punt and the roll let go of it in their own drawing (dropped onto his boot, bowled along the grass: their v0.17 hand
	// anchors follow the ball out of his hands), so those two are reported, not held to the gloves
	auto Releasing = [](const FString& Ky) { return Ky.EndsWith(TEXT(":gkm_punt")) || Ky.EndsWith(TEXT(":gkm_roll")); };
	for (const FString& Ky : Keys)
	{
		const FStat& Sx = St[Ky];
		const bool bIn = Ky.StartsWith(TEXT("(")) || Ky.Contains(TEXT(":(")) || Releasing(Ky);
		UE_LOG(LogPF, Display, TEXT("PFGKCATCH %-26s frames %5d  gloves hidden %4d  gap ball to glove median %5.1f  p95 %5.1f  max %5.1f  over %2.0f: %4d  (worst: %s)%s"),
			*Ky, Sx.D.Num() + Sx.Hidden, Sx.Hidden, Pctl(Sx.D, 0.5f), Pctl(Sx.D, 0.95f), Pctl(Sx.D, 1.f), Lim, Sx.Off, *Sx.WorstAt, Releasing(Ky) ? TEXT(" [lets go of it: not checked]") : TEXT(""));
		if (bIn) continue;
		AllN += Sx.D.Num(); AllOff += Sx.Off; AllHidden += Sx.Hidden;
	}
	const float OffPct = AllN ? 100.f * AllOff / AllN : 0.f;
	MaxCarryRun = FMath::Max(MaxCarryRun, CarryRun);
	UE_LOG(LogPF, Display, TEXT("PFGKCATCH %s: %d frames held, gloves drawn in %d: the ball off his gloves (a gap over %.0f texels) in %d (%.1f%%); from one take to the next at most %d frames (into a get-up, 10 texels a frame at most: %d); %d shots, %d caught (%d diving); into his gloves from median %.1f p95 %.1f max %.1f texels; %d releases, %d drops%s%s"),
		bOn ? TEXT("gloves on") : TEXT("gloves OFF (-pfnogkgloves: v0.17)"), Frames, AllN, Lim, AllOff, OffPct, MaxBlendRun, MaxCarryRun, NShots, Catches, DiveCatches, Pctl(CatchIn, 0.5f), Pctl(CatchIn, 0.95f), Pctl(CatchIn, 1.f), Releases, Drops,
		Drops ? TEXT(" (first: ") : TEXT(""), Drops ? *(DropAt + TEXT(")")) : TEXT(""));
	// ---- the limits: with the gloves on, the ball in his gloves (within Lim) in 98% of the frames held with a glove drawn
	// and in 95% of each family's; never dropped; the real shots caught some (a keeper who catches nothing is not tested)
	Check(Drops == 0, FString::Printf(TEXT("the ball left his hands %d times without a release (first: %s)"), Drops, *DropAt));
	Check(Catches >= 8, FString::Printf(TEXT("only %d of %d real shots caught"), Catches, NShots));
	if (bOn)
	{
		Check(AllN > 0 && OffPct <= 2.f, FString::Printf(TEXT("the ball off his gloves in %.1f%% of the frames held (limit 2%%)"), OffPct));
		Check(MaxBlendRun <= 8, FString::Printf(TEXT("the ball took %d frames from one take's hold point to the next's (limit 8)"), MaxBlendRun));
		Check(MaxCarryRun <= 16, FString::Printf(TEXT("the ball took %d frames into a get-up's gloves (limit 16)"), MaxCarryRun));
		for (const FString& Ky : Keys)
		{
			const FStat& Sx = St[Ky];
			if (Ky.Contains(TEXT(":(")) || Releasing(Ky) || Sx.D.Num() < 10) continue;
			Check(Sx.Off <= Sx.D.Num() / 20, FString::Printf(TEXT("%s: the ball off his gloves in %d of %d frames (worst %.1f texels at %s)"), *Ky, Sx.Off, Sx.D.Num(), Sx.Worst, *Sx.WorstAt));
		}
	}
	return Fails;
}
