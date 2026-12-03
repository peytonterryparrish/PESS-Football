// v0.14 -pfballtest: the ball physics against the study's numbers (ball_physics_study.md), no endless roll, and the pass
// error spread for a good and a poor passer through the match's real Kick and BallPhysics.
#include "PFMatch.h"
#include "PFWorld.h"
#include "PFBallPhys.h"
#include "PFSprites.h"
#include "Engine/Texture2D.h"

static int32 GBallFail = 0;
static void Check(bool bOk, const FString& What)
{
	if (!bOk) GBallFail++;
	UE_LOG(LogPF, Display, TEXT("PFBALL %s %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What);
}
static bool Near(float A, float B, float Tol) { return FMath::Abs(A - B) <= Tol * FMath::Max(FMath::Abs(B), 1e-3f); }

void FPFMatch::BallTests()
{
	using namespace PFBallPhys;
	constexpr float Dt = 1.f / 240.f;
	const FSurface Dry = Surface(0), Wet = Surface(1), Heavy = Surface(2);
	// 1. stopping distance and time against the study's table (+-3 %, +-0.15 s)
	struct FRow { float V0, Spin; const FSurface* S; float Dist, T; const TCHAR* Name; };
	const FRow Rows[] = {
		{ 3.2f, 1.f, &Dry, 5.9f, 3.7f, TEXT("pure roll, dry (ramp test)") }, { 10.f, 1.f, &Dry, 29.7f, 7.7f, TEXT("pure roll, dry") }, { 20.f, 1.f, &Dry, 68.5f, 10.4f, TEXT("pure roll, dry") }, { 30.f, 1.f, &Dry, 102.6f, 11.8f, TEXT("pure roll, dry") },
		{ 5.f, 0.f, &Dry, 6.6f, 3.9f, TEXT("struck, dry") }, { 10.f, 0.f, &Dry, 19.3f, 6.3f, TEXT("struck, dry") }, { 15.f, 0.f, &Dry, 33.2f, 7.8f, TEXT("struck, dry") },
		{ 20.f, 0.f, &Dry, 48.5f, 9.0f, TEXT("struck, dry") }, { 25.f, 0.f, &Dry, 63.0f, 9.8f, TEXT("struck, dry") }, { 30.f, 0.f, &Dry, 76.5f, 10.4f, TEXT("struck, dry") },
		{ 10.f, 0.f, &Wet, 23.9f, 8.0f, TEXT("struck, wet") }, { 30.f, 0.f, &Wet, 87.1f, 12.4f, TEXT("struck, wet") },
		{ 10.f, 0.f, &Heavy, 15.0f, 4.6f, TEXT("struck, heavy (snow)") }, { 30.f, 0.f, &Heavy, 66.7f, 8.2f, TEXT("struck, heavy (snow)") },
	};
	for (const FRow& Rw : Rows)
	{
		float T = 0.f; const float X = GroundDist(Rw.V0, StopV, Rw.Spin, *Rw.S, &T, Dt);
		Check(Near(X, Rw.Dist, 0.03f) && FMath::Abs(T - Rw.T) <= 0.15f, FString::Printf(TEXT("%4.1f m/s %s: stops at %.1f m after %.2f s (study %.1f m, %.1f s)"), Rw.V0, Rw.Name, X, T, Rw.Dist, Rw.T));
	}
	// 2. no endless roll: every speed stops, in under 15 s, and a crawling ball stops at once
	{
		float Worst = 0.f; bool bAll = true;
		for (float V0 = 0.11f; V0 <= 40.f; V0 += 0.37f)
			for (const FSurface* S : { &Dry, &Wet, &Heavy })
			{
				FVector2D V(V0, 0.f); float Spin = 0.f, T = 0.f;
				while (!V.IsZero() && T < 60.f) { Ground(V, Spin, *S, 1.f / 60.f); T += 1.f / 60.f; }
				Worst = FMath::Max(Worst, T); bAll &= V.IsZero() && T < 15.f;
			}
		Check(bAll, FString::Printf(TEXT("every ground ball from 0.1 to 40 m/s stops, on every surface (slowest %.1f s)"), Worst));
		FVector2D V(0.09f, 0.f); float Spin = 0.09f; Ground(V, Spin, Dry, 1.f / 60.f);
		Check(V.IsZero(), TEXT("a ball crawling at 0.09 m/s stops on the next step"));
	}
	// 3. the skid: a 10 m/s ball struck without spin rolls after ~0.80 s, at ~5.32 m/s
	{
		FVector2D V(10.f, 0.f); float Spin = 0.f, T = 0.f;
		while (V.X - Spin > 0.02f && T < 5.f) { Ground(V, Spin, Dry, Dt); T += Dt; }
		Check(FMath::Abs(T - 0.80f) < 0.06f && Near(V.X, 5.32f, 0.04f), FString::Printf(TEXT("skid ends after %.2f s at %.2f m/s (study 0.80 s, 5.32 m/s)"), T, V.X));
	}
	// 4. the solver: 20 m arriving at 6 m/s, no spin -> 15.84 m/s; 10 m at 6 -> 12.42
	{
		const float A = LaunchFor(20.f, 6.f, 0.f, Dry), B = LaunchFor(10.f, 6.f, 0.f, Dry);
		Check(Near(A, 15.84f, 0.03f) && Near(B, 12.42f, 0.03f), FString::Printf(TEXT("launch for 20 m at 6 m/s: %.2f (15.84), for 10 m: %.2f (12.42)"), A, B));
	}
	// 5. a drop from 2 m comes back up to 0.78 m (heavy 0.55)
	{
		for (const FSurface* S : { &Dry, &Heavy })
		{
			FVector V(0, 0, -FMath::Sqrt(2.f * GR * 2.f)); float Spin = 0.f; Bounce(V, Spin, *S);
			const float Hh = V.Z * V.Z / (2.f * GR), Want = S == &Dry ? 0.78f : 0.55f;
			Check(Near(Hh, Want, 0.05f), FString::Printf(TEXT("drop from 2 m on %s rebounds %.2f m (study %.2f)"), S->Name, Hh, Want));
		}
		// a steep spinless landing keeps ~60 % of its pace; a backspun one checks harder
		FVector A(15, 0, -10); float Sa = 0.f; Bounce(A, Sa, Dry);
		FVector B(15, 0, -10); float Sb = -5.f; Bounce(B, Sb, Dry);
		Check(Near(A.X, 9.f, 0.05f) && B.X < A.X, FString::Printf(TEXT("first bounce keeps %.0f%% of its pace (study 60%%), with backspin %.0f%%"), A.X / 15.f * 100.f, B.X / 15.f * 100.f));
	}
	// 6. in the match: a free ball struck at 30 m/s along the grass stops (BallPhysics), near the study's 76.5 m
	{
		Ball.Owner = -1; Ball.Guide = -1; Ball.Curl = 0.f; Ball.Pos = FVector(-50.f, 20.f, 0.11f); Ball.Vel = FVector(30.f, 0.f, 0.f); Ball.Spin = 0.f; Ball.LastKind = 0;
		const EPFPhase Ph = Phase; Phase = EPFPhase::Play;
		float T = 0.f; while (Ball.Vel.SizeSquared() > 0.f && T < 30.f) { BallPhysics(1.f / 120.f); T += 1.f / 120.f; }
		Phase = Ph;
		Check(Ball.Vel.IsZero() && Near(Ball.Pos.X + 50.f, 76.5f, 0.04f), FString::Printf(TEXT("match ball at 30 m/s stops after %.1f m in %.1f s (study 76.5 m, 10.4 s)"), Ball.Pos.X + 50.f, T));
	}
	// 7. passes through Kick: the spread of line and pace for a good (95) and a poor (20) passer, at 10, 25 and 45 m,
	// with nobody near and with a man 1 m away and the passer side-on; where it ends up next to the receiver
	int32 Ps = -1, Rc = -1;
	for (int32 i = 0; i < P.Num(); ++i) if (P[i].Team == 0 && !P[i].bKeeper) { if (Ps < 0) Ps = i; else if (Rc < 0) { Rc = i; break; } }
	int32 Opp = -1; for (int32 i = 0; i < P.Num(); ++i) if (P[i].Team == 1 && !P[i].bKeeper) { Opp = i; break; }
	if (Ps < 0 || Rc < 0 || Opp < 0) { Check(false, TEXT("no players for the pass test")); return; }
	const FPFStats Keep = P[Ps].Setup.Stats;
	float Sd[2][3] = {}, Miss[2][3] = {};
	for (int32 Press = 0; Press < 2; ++Press)
		for (int32 g = 0; g < 2; ++g)
		{
			const int32 Rating = g == 0 ? 95 : 20; P[Ps].Setup.Stats.Passing = Rating;
			const float Ls[3] = { 10.f, 25.f, 45.f };
			for (int32 li = 0; li < 3; ++li)
			{
				const float L = Ls[li]; const int32 N = 300;
				double E2 = 0, Pc2 = 0, Lat2 = 0, ArrSum = 0, SD = 0, SP = 0; int32 Short = 0, Moved = 0;
				
				for (int32 n = 0; n < N; ++n)
				{
					for (FPFPlayer& O : P) { O.Pos = FVector2D(-45.f + O.Index * 0.5f, O.Team == 0 ? 30.f : -30.f); O.Vel = FVector2D::ZeroVector; O.bSprint = false; }
					FPFPlayer& A = P[Ps]; FPFPlayer& B = P[Rc];
					A.Pos = FVector2D(-25.f, 0.f); A.Facing = Press ? FVector2D(0, 1) : FVector2D(1, 0); B.Pos = FVector2D(-25.f + L, 0.f); B.Facing = FVector2D(-1, 0);
					if (Press) P[Opp].Pos = FVector2D(-25.f, -1.f);
					Ball.Owner = Ps; Ball.Pos = FVector(A.Pos + FVector2D(0.5f, 0.f), 0.11f); Ball.Vel = FVector::ZeroVector; PendPassCharge = -1.f;
					Kick(A, EPFKick::Pass, B.Pos, 1.f, Rc);
					if (FMath::Abs(MeetPoint(B).Y - B.Pos.Y) > 0.75f) Moved++;   // he has to move his feet sideways for it
					SD += LastPassSigDeg; SP += LastPassSigPace; E2 += LastPassErrDeg * LastPassErrDeg; Pc2 += (LastPassPace - 1.f) * (LastPassPace - 1.f);
					// let it run to the receiver's line (nobody moves): how far off it is, how fast, or how short it stops
					float T = 0.f;
					while (Ball.Pos.X < B.Pos.X && Ball.Vel.SizeSquared() > 0.f && T < 12.f) { BallPhysics(1.f / 120.f); T += 1.f / 120.f; }
					if (Ball.Pos.X < B.Pos.X) Short++; else { Lat2 += FMath::Square(Ball.Pos.Y); ArrSum += FVector2D(Ball.Vel.X, Ball.Vel.Y).Size(); }
				}
				const int32 Got = FMath::Max(1, N - Short);
				const float SigD = SD / N, SigP = SP / N, SdDeg = FMath::Sqrt(E2 / N), SdPace = FMath::Sqrt(Pc2 / N), LatSd = FMath::Sqrt(Lat2 / Got);
				if (!Press) { Sd[g][li] = SdDeg; Miss[g][li] = LatSd; }
				UE_LOG(LogPF, Display, TEXT("PFBALL pass %s rating %d, %2.0f m: line %.2f deg (model %.2f), pace %.1f%% (model %.1f%%); off line at him %.2f m; arrives %.1f m/s; short %d; he must step across %d of %d"),
					Press ? TEXT("under pressure, side-on") : TEXT("free"), Rating, L, SdDeg, SigD * 0.98f, SdPace * 100.f, SigP * 98.f, LatSd, ArrSum / Got, Short, Moved, N);
				Check(Near(SdDeg, SigD * 0.98f, 0.15f) && Near(SdPace, SigP * 0.98f, 0.15f), FString::Printf(TEXT("pass spread matches the model (rating %d, %.0f m%s)"), Rating, L, Press ? TEXT(", pressed") : TEXT("")));
			}
		}
	P[Ps].Setup.Stats = Keep;
	for (int32 li = 0; li < 3; ++li)
		Check(Miss[1][li] > 2.5f * Miss[0][li] && Sd[1][li] > 2.5f * Sd[0][li], FString::Printf(TEXT("a poor passer misses by %.2f m at his man, a good one by %.2f m (%s)"), Miss[1][li], Miss[0][li], li == 0 ? TEXT("10 m") : li == 1 ? TEXT("25 m") : TEXT("45 m")));
	Ball.Owner = -1; Ball.Vel = FVector::ZeroVector;
}

void PFBallTests()
{
	GBallFail = 0;
	const TArray<FPFClub>& C = PFWorld::Clubs();
	if (C.Num() < 2) { UE_LOG(LogPF, Display, TEXT("PFBALL no teams")); return; }
	FPFMatch M; FPFMatchSetup S; S.Seed = 1414;
	S.Home = PFWorld::FriendlyTeam(C[0], false, 11); S.Away = PFWorld::FriendlyTeam(C[1], true, 13); S.HalfSeconds = 150.f; S.bWatchOnly = true;
	M.Init(S);
	M.BallTests();
	UE_LOG(LogPF, Display, TEXT("PFBALL self test: %d failed"), GBallFail);
}

// v0.14.1 -pfanimtest: the owner's approved takes in every nation's sets: each take resolves a frame of its own in every
// direction it is drawn in (no fallback to another direction or the still), kicks have a contact frame, dives know where
// they land, the recolour moved the kit (and only for other nations), and how long a nation's set takes to make
void PFAnimTests()
{
	GBallFail = 0;
	static const TCHAR* Player[] = { TEXT("walk"), TEXT("jog"), TEXT("run"), TEXT("sprint"), TEXT("dribble"), TEXT("idle"), TEXT("jockey"), TEXT("shot"), TEXT("shot_hard"), TEXT("pass"), TEXT("pass_short"),
		TEXT("through_ball"), TEXT("pass_long"), TEXT("cross"), TEXT("corner"), TEXT("volley"), TEXT("header"), TEXT("chest"), TEXT("first_touch"), TEXT("throwin"), TEXT("celebrate"), TEXT("slide"), TEXT("tackle"), TEXT("block") };
	static const TCHAR* Keeper[] = { TEXT("gk_set"), TEXT("gk_ready"), TEXT("gk_getup"), TEXT("gk_high"), TEXT("gk_punch"), TEXT("gk_tip"), TEXT("gk_parry"), TEXT("gk_dive_low"), TEXT("gk_dive_high") };
	static const TCHAR* Kicks[] = { TEXT("shot"), TEXT("shot_hard"), TEXT("pass"), TEXT("pass_short"), TEXT("through_ball"), TEXT("pass_long"), TEXT("cross"), TEXT("corner"), TEXT("volley"), TEXT("header"), TEXT("throwin"), TEXT("slide"), TEXT("tackle") };
	const TArray<FPFClub>& N = PFWorld::Nations();
	double Slowest = 0.; int32 Sets = 0, Takes = 0, Frames = 0;
	uint32 FranceShirt = 0;
	for (const FPFClub& Nt : N)
		for (const TCHAR* Kd : { TEXT("player"), TEXT("away"), TEXT("keeper") })
		{
			FPFSpriteSet S; const double T0 = FPlatformTime::Seconds();
			const bool bOk = S.Load(FString::Printf(TEXT("W98/%s_%s"), *Nt.Id, Kd));
			Slowest = FMath::Max(Slowest, FPlatformTime::Seconds() - T0); ++Sets;
			if (!bOk || !S.bTakes) { Check(false, FString::Printf(TEXT("%s %s loads the approved takes"), *Nt.Id, Kd)); continue; }
			const bool bK = FCString::Strcmp(Kd, TEXT("keeper")) == 0;
			int32 Bad = 0;
			for (const TCHAR* Ac : (bK ? TArrayView<const TCHAR*>(Keeper) : TArrayView<const TCHAR*>(Player)))
			{
				const TArray<FName>* Tk = S.AnimTakes.Find(FName(Ac));
				if (!Tk || !Tk->Num()) { ++Bad; UE_LOG(LogPF, Display, TEXT("PFANIMTEST %s %s: no takes for %s"), *Nt.Id, Kd, Ac); continue; }
				for (const FName& T : *Tk)
				{
					const FPFAnim& A = S.Anims[T]; ++Takes;
					const bool bKick = !bK && TArrayView<const TCHAR*>(Kicks).ContainsByPredicate([Ac](const TCHAR* K) { return FCString::Strcmp(K, Ac) == 0; });
					if (bKick && A.Ev < 0) { ++Bad; UE_LOG(LogPF, Display, TEXT("PFANIMTEST %s: %s has no contact frame"), Kd, *T.ToString()); }
					if (bK && FString(Ac).StartsWith(TEXT("gk_dive")) && A.Ground[1] < 0) { ++Bad; UE_LOG(LogPF, Display, TEXT("PFANIMTEST %s: %s has no landing"), Kd, *T.ToString()); }
					const TArray<int32> Want = bK ? TArray<int32>{ 0 } : TArray<int32>{ 0, 3, 6, 9, 12, 15, 18, 21 };
					for (int32 Sl : Want)
						for (int32 i = 0; i < A.N; ++i)
						{
							uint8 Got = 255; const FPFFrame& F = S.Get(EPFDir(Sl), FPFSpriteSet::AnimFrame(T, i), &Got); ++Frames;
							if (!F.bValid || !F.bRect || Got != Sl) { ++Bad; if (Bad < 6) UE_LOG(LogPF, Display, TEXT("PFANIMTEST %s %s: %s frame %d in %s drew %s"), *Nt.Id, Kd, *T.ToString(), i, FPFSpriteSet::DirName(EPFDir(Sl)), Got < 24 ? FPFSpriteSet::DirName(EPFDir(Got)) : TEXT("nothing")); }
						}
				}
			}
			if (Bad) Check(false, FString::Printf(TEXT("%s %s: %d problems"), *Nt.Id, Kd, Bad));
			// the shirt: the colour at a fixed shirt texel of the first walk frame facing the camera
			if (!bK && S.Atlas)
			{
				const FPFFrame& F = S.Get(EPFDir::S, FPFSpriteSet::AnimFrame(TEXT("walk"), 0));
				FTexture2DMipMap& M = S.Atlas->GetPlatformData()->Mips[0];
				const uint8* Pxl = static_cast<const uint8*>(M.BulkData.LockReadOnly());
				const int32 X = int32((F.UV0.X + F.UV1.X) * 0.5f * S.AtlasPx.X), Y = int32((F.UV0.Y * 0.62f + F.UV1.Y * 0.38f) * S.AtlasPx.Y);
				const uint8* Q = Pxl + (int64(Y) * int64(S.AtlasPx.X) + X) * 4; const uint32 C = (uint32(Q[2]) << 16) | (uint32(Q[1]) << 8) | Q[0];
				M.BulkData.Unlock();
				if (Nt.Id == TEXT("france") && FCString::Strcmp(Kd, TEXT("player")) == 0) FranceShirt = C;
				UE_LOG(LogPF, Display, TEXT("PFANIMTEST %-12s %-6s shirt texel #%06X (kit %s)"), *Nt.Id, Kd, C, *Nt.Kits.Home.Shirt.ToFColor(false).ToHex().Left(6));
			}
		}
	Check(FranceShirt != 0, TEXT("France's shirt texel was read"));
	UE_LOG(LogPF, Display, TEXT("PFANIMTEST %d sets, %d takes checked, %d frames resolved; slowest set %.2f s"), Sets, Takes, Frames, Slowest);
	UE_LOG(LogPF, Display, TEXT("PFANIMTEST self test: %d failed"), GBallFail);
}
