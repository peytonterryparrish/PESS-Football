// Proper Football v0.21.1 - full control (switch fullcontrol21, off with -pfnofullcontrol21).
//
// Owner (2026-12-12): "anytime the ball is loose in the air, the game is not making decisions for us. We have to click buttons
// to engage. So the game should allow us to engage more than the game trying to engage itself. I've noticed sometimes the game
// auto headers balls in the air and auto kicks the ball. That should not be happening. We should always have full control."
//
// - Nobody on the pad's side heads, volleys, overhead-kicks or hits a ball first time unless a button asks for it (HandsOff):
//   PlanHeaders, PlanFirstTime (StrikeStep) and the header, volley and overhead blocks of Possession.
// - Kick-offs, throw-ins, corners, free kicks and goal kicks of the pad's side wait for a button (they went by themselves after 5-6 s).
// - So that there is something to press: with the ball in the air and nobody on it, control goes early to the man who gets to it
//   first (AirControl).
// - With no button down a ball at chest height is taken on the chest and drops to his feet (ChestDown); one over his head goes on.
// The computer's side and the AI v AI matches play as before. -pfhandsofftest proves it: no buttons, balls in the air, 0 strikes.
#include "PFMatch.h"
#include "PFWorld.h"
#include "PFBallPhys.h"
#include "Misc/CommandLine.h"

bool FPFMatch::HandsOff(const FPFPlayer& Pl) const
{
	static const bool bOn = PF::Ship(TEXT("fullcontrol21"));
	if (Is35(MD_Pro)) return Pl.Index == Human;   // v0.35: the others play for themselves
	return bOn && !Setup.bWatchOnly && (Pl.Team == 0 ? Setup.Home.bHuman : Setup.Away.bHuman);
}

bool FPFMatch::PadAsks() const { return bPreShot || BufPass > 0.f || BufThrough > 0.f || BufLob > 0.f || BufShoot > 0.f; }

// a header the pad asked for that was not planned in time (Possession): B at goal (from far out: clear, where the stick points),
// the others to the man the stick picks
void FPFMatch::PadHeadAim(FPFPlayer& H)
{
	const FVector2D Goal = GoalCentre(H.Team, true); const bool bShoot = bPreShot || BufShoot > 0.f;
	H.KickTarget = -1;
	if (bShoot && FVector2D::Distance(H.Pos, Goal) > 24.f) H.KickAim = H.Pos + (PadRaw.IsZero() ? FVector2D(AttackDir(H.Team), 0.f) : PadRaw) * 20.f;
	else if (bShoot)
	{
		float KY = Goal.Y; for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != H.Team && !K.bSentOff) KY = K.Pos.Y;
		const float Side = (!PadRaw.IsZero() && FMath::Abs(PadRaw.Y) > 0.42f) ? FMath::Sign(PadRaw.Y) : FMath::Abs(H.Pos.Y - Goal.Y) > 1.5f ? -FMath::Sign(H.Pos.Y - Goal.Y) : (KY > Goal.Y ? -1.f : 1.f);
		H.KickAim = Goal + FVector2D(0.f, Side * 2.36f); if (Aim24()) { int32 Zn; float Sd; H.KickAim.Y = Goal.Y + AimY24(H, PadRaw, 0.9f, Zn, Sd); }   // v0.23.1
		Shots[H.Team]++; LastShotTeam = H.Team;
	}
	else
	{
		FVector2D Sp; const int32 R = PadPassTarget(H, PadAim, PendHoldT, Sp);
		H.KickTarget = R; H.KickAim = R >= 0 ? P[R].Pos + P[R].Vel * 0.4f : H.Pos + PadAim * 4.f;
	}
	++PT_FirstTime; ++HandsOffN[1];
	bPreShot = bPreShotHeld = false; BufPass = BufLob = BufThrough = BufShoot = 0.f; PassPick = -1; bPassCharging = false;
}

// the ball in the air and loose: the pad's side's man who gets to it first (at head height or lower) has control, early enough to
// press something. Not while a button is down or a pass is on its way to the man already chosen; at most every 0.6 s.
void FPFMatch::AirControl(float Dt)
{
	AirSwT = FMath::Max(0.f, AirSwT - Dt);
	if (Human < 0 || Setup.bWatchOnly || Phase != EPFPhase::Play || Ball.Owner >= 0 || AirSwT > 0.f || (Ball.Pos.Z < 0.9f && Ball.Vel.Z < 3.f) || PathPos.Num() < 2) return;
	const FPFPlayer& H = P[Human];
	if (!HandsOff(H) || bPassCharging || PadAsks() || H.Strike != 0 || H.Act == EPFAct::Slide) return;
	if (Ball.LastTeam == H.Team && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].KickTarget == Human && Ball.LastTouch != Human) return;
	float Th = 99.f, Tb = 99.f; int32 Best = -1; FVector2D At;
	if (H.bKeeper || !InterceptFor(H, At, Th, 0.1f, 2.3f)) Th = 99.f;
	for (const FPFPlayer& Q : P)
	{
		if (Q.Team != H.Team || Q.bKeeper || Q.bSentOff || Q.NoTouch > 0.3f || Q.Index == Ball.LastTouch || (Q.Act != EPFAct::None && Q.Act != EPFAct::Clip)) continue;
		float T = 99.f; if (InterceptFor(Q, At, T, 0.1f, 2.3f) && T < Tb) { Tb = T; Best = Q.Index; }
	}
	if (Best < 0 || Best == Human || Tb > 2.2f || Tb > Th - 0.35f) return;
	SwitchHuman(Best); AirSwT = 0.6f; ++HandsOffN[2];
}

// no button down and the ball at his chest: he takes the pace off it and it drops in front of him (then it is his, Possession)
bool FPFMatch::ChestDown(float Dt)
{
	static const bool bLow = PF::Ship(TEXT("chestlow24"));   // v0.24 (Fable's third review: the ball hung at his head): met where his chest is drawn
	if (Ball.Owner >= 0 || Ball.Pos.Z <= (bLow ? 0.95f : 1.15f) || Ball.Pos.Z > (bLow ? 1.45f : 1.62f) || Ball.Vel.Z > 1.f || Ball.Vel.Size() > 24.f) return false;
	for (FPFPlayer& Pl : P)
	{
		if (!HandsOff(Pl) || Pl.bKeeper || Pl.bSentOff || Pl.NoTouch > 0.f || Pl.Act != EPFAct::None || Pl.Strike != 0 || Pl.Index == Ball.LastTouch) continue;
		const bool bSet = Pl.Index == Human && ChestSet24(Pl);   // v0.23.1 loose24: B is down: on the chest, up a little, and the volley as it drops
		if (Pl.Index == Human && PadAsks() && !bSet) continue;
		if (bLow && bSet && Ball.Pos.Z > 1.29f) continue;   // (not yet)
		if (FVector2D::Distance(Pl.Pos, FVector2D(Ball.Pos.X, Ball.Pos.Y)) > 0.55f) continue;
		if (Pl.Team == OffsideTeam && Pl.Index < 32 && (OffsideMask & (1u << Pl.Index))) return false;   // (given as the ball comes to his feet)
		const FVector2D In(Ball.Vel.X, Ball.Vel.Y); if (In.SizeSquared() > 4.f && !(bSet && bLow && bChestOn)) Pl.Facing = (-In).GetSafeNormal();
		const FVector2D Run = Pl.Vel.Size() > 2.f ? Pl.Vel * 0.9f : Pl.Facing * 0.8f;
		StartClip(Pl, TEXT("chest"));
		if (bSet) { const FVector2D Gd = (GoalCentre(Pl.Team, true) - Pl.Pos).GetSafeNormal(); if (!bLow) Pl.Facing = Gd; ChestAge = 0.f; Ball.Vel = FVector(Gd.X * 1.3f + Pl.Vel.X * 0.6f, Gd.Y * 1.3f + Pl.Vel.Y * 0.6f, bLow ? 1.25f : 1.9f); Ball.LastKind = 16; Ball.LastTouch = Pl.Index; Ball.LastTeam = Pl.Team; Ball.Guide = -1; Ball.Curl = 0.f; Pl.NoTouch = 0.16f; for (FPFPlayer& Q : P) if (Q.Team == Pl.Team && Q.Index != Pl.Index) Q.NoTouch = FMath::Max(Q.NoTouch, 0.4f); LooseEv = BallEvent24(); Sfx.Add(TEXT("ball_bounce")); ++HandsOffN[3]; D24[21]++; return true; }
		Ball.Vel = FVector(Run.X, Run.Y, -0.4f); Ball.LastKind = 0; Ball.LastTouch = Pl.Index; Ball.LastTeam = Pl.Team; Ball.Guide = -1;
		Pl.NoTouch = 0.22f; if (Pl.Index != Human) SwitchHuman(Pl.Index);
		for (FPFPlayer& Q : P) if (Q.Team == Pl.Team && Q.Index != Pl.Index) Q.NoTouch = FMath::Max(Q.NoTouch, 0.25f);
		Sfx.Add(TEXT("ball_bounce")); ++HandsOffN[3];
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// -pfhandsofftest
//  1. 240 scenes in full teams: a cross, a lofted ball, a ball bouncing at hip height, a rebound or a high clearance comes down near
//     the pad's men; the stick moves (or not) and no button is ever pressed. The pad's side must strike it 0 times.
//  2. one button (B, A, X, Y) pressed 0.35 s before the ball gets to him at his feet, hip, chest or head: he strikes it, when it is there.
// ---------------------------------------------------------------------------------------------------------------------------------
void PFHandsOffTests() { FPFMatch::HandsOffTests(); }
int32 FPFMatch::HandsOffTests()
{
	const TArray<FPFClub>& C = PFWorld::Clubs();
	if (C.Num() < 2) { UE_LOG(LogPF, Display, TEXT("PFHANDS FAIL no teams")); return 1; }
	constexpr float Dt = 1.f / 120.f; constexpr float G = 13.f;   // (the match ball's gravity, PFMatch.cpp)
	FPFMatch::GameSpeed = FPFMatch::NormalSpeed;
	int32 Fails = 0;
	auto Check = [&](bool bOk, const FString& What) { Fails += !bOk; UE_LOG(LogPF, Display, TEXT("PFHANDS %s %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What); };
	auto NewMatch = [&C](FPFMatch& M, uint64 Seed, int32 Ci)
	{
		FPFMatchSetup S; S.Seed = Seed;
		S.Home = PFWorld::FriendlyTeam(C[(Ci * 5) % C.Num()], false, 11 + Ci); S.Away = PFWorld::FriendlyTeam(C[(Ci * 7 + 3) % C.Num()], true, 13 + Ci);
		S.Home.bHuman = true; S.bWatchOnly = false; S.HalfSeconds = 600.f; S.StadiumSlug = C[0].Stadium;
		M.Init(S);
		{ FPFPadInput In; In.bPass = true; M.Tick(Dt, In); }
		FPFPadInput In; for (int32 f = 0; f < 180; ++f) M.Tick(Dt, In);
		for (FPFPlayer& Q : M.P) { Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0; Q.RunT = 0; Q.BoostT = 0; Q.Strike = 0; Q.AtkRun = 0; Q.AtkRunCool = 0; Q.bCharging = false; Q.CrossPeak = -1.f; }
		M.Phase = EPFPhase::Play; M.PhaseT = 5.f; M.BufPass = M.BufLob = M.BufThrough = M.BufShoot = 0.f; M.bPassCharging = false; M.bPreShot = M.bPreShotHeld = false;
		M.OffsideMask = 0; M.OffsideTeam = -1; M.SetBanner(TEXT(""), 0.f);
	};
	static const TCHAR* KindName[] = { TEXT("none"), TEXT("pass"), TEXT("lob"), TEXT("through"), TEXT("shot"), TEXT("clear"), TEXT("volley"), TEXT("header"), TEXT("punt"), TEXT("throw"), TEXT("chip") };
	auto Launch = [](FPFMatch& M, FVector From, FVector2D To, float Zt, float T)
	{
		M.Ball = FPFBall(); M.Ball.Pos = From; M.Ball.Owner = -1;
		FVector V((To.X - From.X) / T, (To.Y - From.Y) / T, (Zt - From.Z + 0.5f * G * T * T) / T);
		for (int32 k = 0; k < 8; ++k)   // through the match's own air: launched so that it really is there, at that height, then
		{
			FVector B = From, Vn = V; float Sp = 0.f;
			for (float t = 0.f; t < T; t += 1.f / 120.f) { Vn.Z -= G / 120.f; PFBallPhys::Air(Vn, Sp, 1.f / 120.f); B += Vn / 120.f; }
			V += (FVector(To.X, To.Y, Zt) - B) / T;
		}
		M.Ball.Vel = V;
	};
	// 1. nothing pressed
	FRandomStream R(98);
	int32 ByKind[11] = { 0 }, Strikes = 0, Scenes = 0, Switches = 0, Chests = 0, Took = 0, Theirs = 0, Dead = 0;
	static const TCHAR* SceneName[5] = { TEXT("cross from a team-mate"), TEXT("lofted ball from them"), TEXT("bouncing ball"), TEXT("rebound near their goal"), TEXT("high clearance") };
	int32 ByScene[5] = { 0 };
	for (int32 k = 0; k < 240; ++k)
	{
		TUniquePtr<FPFMatch> Mp = MakeUnique<FPFMatch>(); FPFMatch& M = *Mp;
		NewMatch(M, 21000 + k, k % 16);
		const int32 Ad = M.AttackDir(0), Sc = k % 5;
		TArray<int32> Us, Them; for (const FPFPlayer& Q : M.P) if (!Q.bKeeper && !Q.bSentOff) (Q.Team == 0 ? Us : Them).Add(Q.Index);
		const int32 At = Us[R.RandRange(0, Us.Num() - 1)]; int32 By = At; while (By == At) By = Us[R.RandRange(0, Us.Num() - 1)];
		const int32 Opp = Them[R.RandRange(0, Them.Num() - 1)];
		FPFPlayer& A = M.P[At];
		const FVector2D Box(Ad * (52.5f - R.FRandRange(5.f, 14.f)), R.FRandRange(-8.f, 8.f));
		if (Sc == 0 || Sc == 3) { A.Pos = Box; A.Vel = FVector2D::ZeroVector; M.P[Them[(k / 5) % Them.Num()]].Pos = Box + FVector2D(R.FRandRange(-4.f, 4.f), R.FRandRange(2.f, 4.f)); }
		const FVector2D To = A.Pos + FVector2D(R.FRandRange(-0.8f, 0.8f), R.FRandRange(-0.8f, 0.8f));
		if (Sc == 0) { const FVector2D F(Ad * 42.f, (k & 1) ? 29.f : -29.f); M.P[By].Pos = F; Launch(M, FVector(F.X, F.Y, 0.2f), To, R.FRandRange(0.5f, 2.2f), 1.5f); M.Ball.LastTouch = By; M.Ball.LastTeam = 0; M.Ball.LastKind = int32(EPFKick::Lob); }
		else if (Sc == 1) { Launch(M, FVector(M.P[Opp].Pos.X, M.P[Opp].Pos.Y, 0.2f), To, R.FRandRange(0.3f, 2.2f), FMath::Clamp((float)FVector2D::Distance(M.P[Opp].Pos, To) / 16.f, 0.9f, 2.6f)); M.Ball.LastTouch = Opp; M.Ball.LastTeam = 1; M.Ball.LastKind = int32(EPFKick::Lob); }
		else if (Sc == 2) { const FVector2D F = To + FVector2D(R.FRandRange(-1.f, 1.f), R.FRandRange(-1.f, 1.f)).GetSafeNormal() * 12.f; Launch(M, FVector(F.X, F.Y, 0.6f), To, R.FRandRange(0.5f, 1.1f), 0.8f); M.Ball.LastTouch = Opp; M.Ball.LastTeam = 1; }
		else if (Sc == 3) { const FVector2D F(Ad * 51.f, R.FRandRange(-3.f, 3.f)); Launch(M, FVector(F.X, F.Y, 1.2f), To, R.FRandRange(0.15f, 1.4f), 0.6f); for (const FPFPlayer& Q : M.P) if (Q.bKeeper && Q.Team == 1) M.Ball.LastTouch = Q.Index; M.Ball.LastTeam = 1; M.Ball.LastKind = 18; }
		else { Launch(M, FVector(M.P[Opp].Pos.X, M.P[Opp].Pos.Y, 0.3f), To, 1.9f, 2.6f); M.Ball.LastTouch = Opp; M.Ball.LastTeam = 1; M.Ball.LastKind = int32(EPFKick::Clear); }
		FVector2D Stick = FVector2D::ZeroVector; int32 KickN0 = M.KickN, Own0 = -1; const int32 Hf = M.HandsOffN[2], Hc = M.HandsOffN[3]; bool bEnd = false;
		for (float T = 0.f; T < 6.f && !bEnd; T += Dt)
		{
			FPFPadInput In; if ((k & 1) && FMath::Fmod(T, 0.5f) < Dt) { const float An = R.FRandRange(0.f, 2.f * PI); Stick = FVector2D(FMath::Cos(An), FMath::Sin(An)); }
			In.Move = Stick; M.Tick(Dt, In);
			if (M.KickN != KickN0)
			{
				KickN0 = M.KickN; const int32 Lt = M.Ball.LastTouch;
				if (M.P.IsValidIndex(Lt) && M.P[Lt].Team == 0 && !M.P[Lt].bKeeper)
				{
					const int32 Kd = FMath::Clamp(M.Ball.LastKind, 0, 10); ++Strikes; ++ByKind[Kd]; ++ByScene[Sc];
					if (Strikes <= 12) UE_LOG(LogPF, Display, TEXT("PFHANDS   scene %d (%s) at %.2f s: man %d (%s) %s, ball at %.2f m"), k, SceneName[Sc], T, Lt, Lt == M.Human ? TEXT("the pad's") : TEXT("a team-mate"), KindName[Kd], M.Ball.Pos.Z);
				}
			}
			if (M.Ball.Owner >= 0 && Own0 < 0) Own0 = M.P[M.Ball.Owner].Team;
			if (M.Phase != EPFPhase::Play) { bEnd = true; ++Dead; }
		}
		++Scenes; Switches += M.HandsOffN[2] - Hf; Chests += M.HandsOffN[3] - Hc; Took += Own0 == 0; Theirs += Own0 == 1;
	}
	FString Ks; for (int32 i = 1; i < 11; ++i) if (ByKind[i]) Ks += FString::Printf(TEXT(" %s %d"), KindName[i], ByKind[i]);
	Check(Strikes == 0, FString::Printf(TEXT("%d scenes with a ball in the air and no button pressed: the pad's side struck it %d times%s"), Scenes, Strikes, *Ks));
	UE_LOG(LogPF, Display, TEXT("PFHANDS   first to have it: us %d, them %d; out or dead %d; control went early to the man under it %d times; taken on the chest %d times"), Took, Theirs, Dead, Switches, Chests);

	// 2. one press before it gets there
	static const float Hs[4] = { 0.12f, 0.8f, 1.35f, 2.0f }; static const TCHAR* Hn[4] = { TEXT("feet"), TEXT("hip"), TEXT("chest"), TEXT("head") };
	static const TCHAR* Bn[4] = { TEXT("B"), TEXT("A"), TEXT("Y"), TEXT("X") };
	int32 AllN = 0, AllHit = 0;
	for (int32 b = 0; b < 4; ++b) for (int32 h = 0; h < 4; ++h)
	{
		int32 N = 0, Hit = 0, Kept = 0, Late = 0, Lost = 0, Stop = 0; float TSum = 0.f, ZSum = 0.f; FString Kinds; int32 Kk[11] = { 0 };
		for (int32 k = 0; k < 24; ++k)
		{
			TUniquePtr<FPFMatch> Mp = MakeUnique<FPFMatch>(); FPFMatch& M = *Mp;
			NewMatch(M, 23000 + k * 16 + b * 4 + h, k % 16);
			const int32 Ad = M.AttackDir(0);
			TArray<int32> Us; for (const FPFPlayer& Q : M.P) if (!Q.bKeeper && Q.Team == 0) Us.Add(Q.Index);
			const int32 Me = Us[(k * 3 + 5) % Us.Num()], By = Us[(k * 3 + 8) % Us.Num()]; if (Me == By) continue;
			FPFPlayer& A = M.P[Me];
			const FVector2D Spot = b == 0 ? FVector2D(Ad * (40.f - (k % 5) * 2.f), (k % 7 - 3) * 2.5f) : FVector2D(Ad * (10.f + (k % 5) * 4.f), (k % 7 - 3) * 5.f);
			A.Pos = Spot; A.Vel = FVector2D::ZeroVector; A.Act = EPFAct::None;
			for (FPFPlayer& Q : M.P) if (Q.Team == 1 && !Q.bKeeper && FVector2D::Distance(Q.Pos, Spot) < 9.f) Q.Pos = Spot + (Q.Pos - Spot).GetSafeNormal() * 9.f + FVector2D(0.f, 0.5f);
			for (FPFPlayer& Q : M.P) if (Q.Team == 0 && !Q.bKeeper && Q.Index != Me && FVector2D::Distance(Q.Pos, Spot) < 5.f) Q.Pos = Spot + FVector2D(-Ad * 8.f, (Q.Index - 5) * 2.f);
			const float Tf = h == 0 ? 0.9f : 1.3f;
			const FVector2D F = Spot + FVector2D((k & 1) ? Ad * 3.f : -Ad * 5.f, (k & 2) ? 16.f : -16.f);
			M.P[By].Pos = F; A.Facing = (F - Spot).GetSafeNormal();
			Launch(M, FVector(F.X, F.Y, h == 0 ? 0.11f : 0.2f), Spot, Hs[h], Tf); if (h == 0) { M.Ball.Vel.Z = 0.f; M.Ball.Pos.Z = 0.11f; M.Ball.Vel *= 1.25f; }
			M.Ball.LastTouch = By; M.Ball.LastTeam = 0; M.Ball.LastKind = int32(h == 0 ? EPFKick::Pass : EPFKick::Lob); M.P[By].KickTarget = Me; M.P[By].NoTouch = 0.5f; M.Ball.Guide = -1;
			M.SwitchHuman(Me);
			const float Ta = Tf / FPFMatch::GameSpeed, Tp = Ta - 0.35f; const int32 K0 = M.KickN; bool bHit = false; float Th = 0.f, Zc = 0.f, Zb = 0.f; ++N;
			for (float T = 0.f; T < Ta + 1.2f; T += Dt)
			{
				FPFPadInput In; const float S = T - Tp; const bool bF = S >= 0.f && S < Dt, bHe = S >= 0.f && S < 0.12f, bL = S >= 0.12f && S < 0.12f + Dt;
				if (b == 0) { In.bShootPressed = bF; In.bShootHeld = bHe; In.bShootReleased = bL; } else if (b == 1) { In.bPass = bF; In.bPassHeld = bHe; } else if (b == 2) { In.bThrough = bF; In.bThroughHeld = bHe; } else { In.bLob = bF; In.bLobHeld = bHe; }
				Zb = M.Ball.Pos.Z; M.Tick(Dt, In);
				if (M.KickN != K0) { bHit = M.Ball.LastTouch == Me; Th = T - Ta; Zc = Zb; if (bHit) Kk[FMath::Clamp(M.Ball.LastKind, 0, 10)]++; break; }
				if (M.Phase != EPFPhase::Play) break;
			}
			Hit += bHit; if (bHit) { TSum += Th; ZSum += Zc; Late += Th > 0.3f; } else { Kept += M.Ball.Owner == Me; Lost += M.Ball.Owner >= 0 && M.P[M.Ball.Owner].Team != 0; Stop += M.Phase != EPFPhase::Play; }
		}
		for (int32 i = 1; i < 11; ++i) if (Kk[i]) Kinds += FString::Printf(TEXT(" %s %d"), KindName[i], Kk[i]);
		AllN += N; AllHit += Hit;
		UE_LOG(LogPF, Display, TEXT("PFHANDS   %s at his %s: struck %d of %d (%s), at %.2f m, %.2f s after it got there on average, late %d; taken down %d, theirs %d, stopped %d"), Bn[b], Hn[h], Hit, N, *Kinds, Hit ? ZSum / Hit : 0.f, Hit ? TSum / Hit : 0.f, Late, Kept, Lost, Stop);
	}
	Check(AllHit >= AllN * 0.8f, FString::Printf(TEXT("pressed before it got there: struck %d of %d"), AllHit, AllN));
	UE_LOG(LogPF, Display, TEXT("PFHANDS self test: %d failed"), Fails);
	return Fails;
}
