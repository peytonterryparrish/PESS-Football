// Proper Football v0.25 - the measurements of run 4 (test only): -pf24test=kickoff|rebound|reboundai|gkball, PF25 lines in the log. Rules: PFRun25.cpp.
#include "PFMatch.h"
#include "PFWorld.h"
#include "PFCore.h"
#include "PFTactics.h"
#include "Misc/CommandLine.h"

extern FPFAbility PFAbility(const FPFStats& S, bool bKeeper);

namespace PFTest25N
{
	constexpr float Dt = 1.f / 120.f;
	inline FVector2D SafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	inline FVector2D V2(const FVector& V) { return FVector2D(V.X, V.Y); }
	void Level(FPFPlayer& P, int32 R)
	{
		FPFStats& S = P.Setup.Stats; const uint8 V = uint8(R); S.Pace = S.Accel = S.Agility = S.Control = S.Passing = S.Shooting = S.Heading = S.Tackling = S.Positioning = S.Reactions = S.Stamina = V;
		if (P.bKeeper) S.Keeping = V;
		P.A = PFAbility(S, P.bKeeper);
	}
}
using namespace PFTest25N;

int32 FPFMatch::Tests25(const FString& Which)
{
	const TArray<FPFClub>& N = PFWorld::Nations(); if (N.Num() < 2) return 0;
	FPFMatch::GameSpeed = FPFMatch::NormalSpeed; int32 Fail = 0;
	UE_LOG(LogPF, Display, TEXT("PF25 switches: kickoff25 %d, gkreb25 %d, gkangle25 %d, gkdist25 %d"), Kickoff25(), Reb25(), Angle25(), Dist25());

	// ------------------------------------------------------------------------------------------------ every kick-off
	if (Which.Contains(TEXT("kickoff")))
	{
		static const TCHAR* Kn[4] = { TEXT("the first"), TEXT("after a home goal"), TEXT("after an away goal"), TEXT("second half") };
		int32 Cnt[4] = { 0 }, Off[4] = { 0 }, High[4] = { 0 }; double Line[4] = { 0 }; float Worst[4] = { -99.f, -99.f, -99.f, -99.f };
		auto Look = [&](FPFMatch& M, int32 k, const FString& Who)
		{
			FString Bad; const int32 n = M.KickoffLook25(&Bad); Cnt[k]++; Off[k] += n > 0; float H[2] = { -99.f, -99.f };
			for (const FPFPlayer& Q : M.P) if (!Q.bSentOff && Q.Setup.Role == EPFRole::DEF) H[Q.Team] = FMath::Max(H[Q.Team], (float)Q.Pos.X * M.AttackDir(Q.Team));
			const float Hm = FMath::Max(H[0], H[1]); High[k] += Hm > -30.f; Line[k] += 0.5 * (H[0] + H[1]); Worst[k] = FMath::Max(Worst[k], Hm);
			if (n > 0) { Fail++; if (Off[k] <= 6) UE_LOG(LogPF, Display, TEXT("PF25 kick-off %s, %s: lines %.0f and %.0f;%s"), Kn[k], *Who, H[0], H[1], *Bad.Left(260)); }
		};
		auto Until = [&](FPFMatch& M, float Max) { FPFPadInput In; for (float T = 0.f; T < Max && M.Phase != EPFPhase::PreKick; T += Dt) M.Tick(Dt, In); return M.Phase == EPFPhase::PreKick; };
		auto Run = [&](FPFMatch& M, float S) { FPFPadInput In; for (float T = 0.f; T < S; T += Dt) M.Tick(Dt, In); };
		auto Four = [&](FPFMatch& M, const FString& Who, int32 Seed)
		{
			Look(M, 0, Who);
			for (int32 g = 0; g < 2; ++g)
			{
				Run(M, 3.f); if (M.Phase != EPFPhase::Play) Run(M, 8.f);
				// the scorers have been camped at the other end: their line is where the tactics put it
				M.Phase = EPFPhase::Play; for (int32 q = 0; q < 600; ++q) { const FVector2D Gc = M.GoalCentre(g, true); M.Phase = EPFPhase::Play; M.Ball.Owner = -1; M.Ball.Pos = FVector(Gc.X * 0.75f, 4.f, 0.11f); M.Ball.Vel = FVector::ZeroVector; M.Ball.LastTeam = g; FPFPadInput In; M.Tick(Dt, In); }
				M.Phase = EPFPhase::Play; M.Ball.LastTeam = g; for (const FPFPlayer& Q : M.P) if (Q.Team == g && Q.Setup.Role == EPFRole::FWD) M.Ball.LastTouch = Q.Index;
				M.Ball.LastKind = int32(EPFKick::Shot); M.Goal(g);
				if (Until(M, 60.f)) Look(M, 1 + g, Who); else UE_LOG(LogPF, Display, TEXT("PF25 no kick-off after a goal (%s)"), *Who);
			}
			Run(M, 2.f); M.Phase = EPFPhase::Play; M.HalfT = M.HalfLenNow() + 1.f; M.BlowHalf();
			if (Until(M, 60.f)) Look(M, 3, Who); else UE_LOG(LogPF, Display, TEXT("PF25 no second half (%s)"), *Who);
		};
		for (int32 i = 0; i < N.Num(); ++i)
		{
			if (i % 3 == 2) CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
			TUniquePtr<FPFMatch> M = MakeUnique<FPFMatch>(); FPFMatchSetup S; const int32 a = (i + 5) % N.Num(); S.Seed = 300 + i; S.Home = PFWorld::NationTeam(N[i]); S.Away = PFWorld::NationTeam(N[a]); S.bWatchOnly = true; S.HalfSeconds = 600.f; S.StadiumSlug = N[i].Stadium;
			if (i % 2) { S.bWatchOnly = false; S.Home.bHuman = true; }
			M->Init(S); Four(*M, N[i].Name + TEXT(" v ") + N[a].Name, i);
		}
		// every formation with every ready-made style and the dials at both ends, both sides
		{
			TUniquePtr<FPFMatch> M = MakeUnique<FPFMatch>(); FPFMatchSetup S; S.Seed = 9; S.Home = PFWorld::NationTeam(N[0]); S.Away = PFWorld::NationTeam(N[1]); S.bWatchOnly = true; S.HalfSeconds = 600.f; S.StadiumSlug = N[0].Stadium; M->Init(S);
			int32 k = 0; const TArray<PFTactics::FStyle>& St = PFTactics::Styles(); const TArray<PFTactics::FForm>& Fm = PFTactics::Forms();
			for (const PFTactics::FForm& F : Fm) for (int32 s = 0; s < St.Num(); ++s, ++k)
			{
				FPFOrders O[11]; for (int32 t = 0; t < 2; ++t) M->ApplyTactics(t, t ? FString(Fm[(k + 3) % Fm.Num()].Name) : FString(F.Name), St[t ? (s + 4) % St.Num() : s].T, O);
				M->Half = 1; M->Phase = EPFPhase::PreKick; M->ReKickoff(); Four(*M, FString(F.Name) + TEXT(" ") + St[s].Name, k);
			}
		}
		for (int32 k = 0; k < 4; ++k) UE_LOG(LogPF, Display, TEXT("PF25 kick-offs, %s: %d; with somebody out of his place %d; a back line higher than 30 m from halfway %d, on average %.1f m, the highest %.1f m"), Kn[k], Cnt[k], Off[k], High[k], Line[k] / FMath::Max(1, Cnt[k]), Worst[k]);
	}

	// one match, loaded once and put back as it was for every scene
	TUniquePtr<FPFMatch> Pool[2]; TArray<FPFPlayer> P0[2];
	auto NewMatch = [&](uint64 Seed, bool bPad) -> FPFMatch&
	{
		if (!Pool[bPad].IsValid())
		{
			Pool[bPad] = MakeUnique<FPFMatch>(); FPFMatch& M = *Pool[bPad]; FPFMatchSetup S; S.Seed = 77; S.Home = PFWorld::NationTeam(N[3]); S.Away = PFWorld::NationTeam(N[9]); S.Home.bHuman = bPad; S.bWatchOnly = !bPad; S.HalfSeconds = 600.f; S.StadiumSlug = N[3].Stadium;
			M.Init(S); FPFPadInput In; In.bPass = true; M.Tick(Dt, In); In.bPass = false; for (int32 f = 0; f < 120; ++f) M.Tick(Dt, In);
			for (FPFPlayer& Q : M.P) { Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0; Q.RunT = 0; Q.BoostT = 0; Q.Strike = 0; Q.AtkRun = 0; Q.AtkRunCool = 0; Q.bCharging = false; Q.CrossPeak = -1.f; Q.ReactWait = 0.f; Q.KickTarget = -1; Q.Vel = FVector2D::ZeroVector; }
			P0[bPad] = M.P;
		}
		FPFMatch& M = *Pool[bPad]; M.P = P0[bPad]; M.Rng = PF::FRng(Seed); M.Phase = EPFPhase::Play; M.PhaseT = 5.f; M.Half = 1; M.HalfT = 30.f; M.HoldT = 0.f; M.BufPass = M.BufLob = M.BufThrough = M.BufShoot = 0.f; M.bPassCharging = false; M.bPreShot = M.bPreShotHeld = false; M.bKeeperHands = false;
		M.OffsideMask = 0; M.OffsideTeam = -1; M.Ball = FPFBall(); M.AnyPassFrom = -1; M.Restart = EPFRestart::Kickoff; M.PenShotT = -1.f; M.bIndirectLive = false; M.Score[0] = M.Score[1] = 0; M.PadBeats = -1; M.PadShotQ = -1.f; M.PadShotZ = -1.f; M.PadShotCurl = M.PendShotCurl = 0.f;
		M.CarOwner = -2; M.PathPos.Reset(); M.AntT = 99.f; M.LooseEv = -2; M.HitStop = 0.f; M.AfterT = 9.f; M.BP_PlanCool = 0.f; M.AirSwT = 0.f; M.SetBanner(TEXT(""), 0.f); M.Gk25 = FGk25(); M.GkPlan = -1; M.LineX[0] = M.LineX[1] = -20.f; M.Aud25 = FAud25();
		return M;
	};

	// ------------------------------------------------------------------------------------------------ rebounds: a shot he gets to, two more of theirs and three of his own about
	for (int32 Pad = 0; Pad < 2; ++Pad)
	{
		if (!(Pad ? Which.Contains(TEXT("rebound")) && !Which.Contains(TEXT("reboundai")) : Which.Contains(TEXT("reboundai")))) continue;
		for (int32 Kr = 60; Kr <= 90; Kr += 15)
		{
			static const bool bCurl = FParse::Param(FCommandLine::Get(), TEXT("pfrebcurl"));   // struck with a bend, as a placed shot is
			const int32 Nn = 2700; int32 Self = 0, Held = 0, Par = 0, Shot = 0, Goal = 0, Own = 0, Out = 0, Passed = 0, Lying = 0, ShL = 0, GoL = 0; double Where = 0, SideM = 0, TimeS = 0; int32 Ns = 0;
			for (int32 n = 0; n < Nn; ++n)
			{
				FPFMatch& M = NewMatch(81000 + n * 7 + Kr, Pad == 1); FRandomStream R(300 + n * 13); const int32 Ad = M.AttackDir(0); const FVector2D Gc = M.GoalCentre(0, true);
				int32 Gk = -1; TArray<int32> Us, Th; for (FPFPlayer& Q : M.P) { if (Q.bKeeper) { if (Q.Team == 1) Gk = Q.Index; continue; } (Q.Team == 0 ? Us : Th).Add(Q.Index); }
				for (int32 i = 0; i < Us.Num(); ++i) { Level(M.P[Us[i]], 78); M.P[Us[i]].Pos = i < 3 ? FVector2D(Gc.X - Ad * R.FRandRange(6.f, 14.f), R.FRandRange(-9.f, 9.f)) : FVector2D(Gc.X - Ad * (30.f + i), (i % 5 - 2) * 9.f); M.P[Us[i]].Facing = FVector2D(Ad, 0); M.P[Us[i]].Vel = i < 3 ? FVector2D(Ad * 2.5f, 0.f) : FVector2D::ZeroVector; }
				for (int32 i = 0; i < Th.Num(); ++i) { Level(M.P[Th[i]], 78); M.P[Th[i]].Pos = i < 4 ? FVector2D(Gc.X - Ad * R.FRandRange(5.f, 13.f), R.FRandRange(-10.f, 10.f)) : FVector2D(Gc.X - Ad * (24.f + i), (i % 5 - 2) * 8.f); M.P[Th[i]].Facing = FVector2D(-Ad, 0); }
				static const bool bOutS = FParse::Param(FCommandLine::Get(), TEXT("pfrebout"));   // the man alone in front of a keeper who has come out, struck at his body or just beside it
				FPFPlayer& A = M.P[Us[0]]; A.Pos = FVector2D(Gc.X - Ad * (bOutS ? R.FRandRange(14.f, 18.f) : R.FRandRange(11.f, 19.f)), R.FRandRange(-9.f, 9.f)); if (bOutS) { for (int32 i = 1; i < 3; ++i) M.P[Us[i]].Pos = A.Pos - FVector2D(Ad * R.FRandRange(3.f, 9.f), R.FRandRange(-12.f, 12.f)); for (int32 i = 0; i < 4; ++i) M.P[Th[i]].Pos = A.Pos - FVector2D(Ad * R.FRandRange(2.f, 8.f), R.FRandRange(-9.f, 9.f)); } Level(M.P[Gk], Kr);
				M.P[Gk].Pos = M.AngleSpot24(1, A.Pos, bOutS ? FVector2D::Distance(A.Pos, Gc) - R.FRandRange(4.5f, 7.f) : 2.6f); M.P[Gk].Facing = SafeN(A.Pos - M.P[Gk].Pos); M.P[Gk].bSettled = true; if (Pad) M.Human = Us[0]; else M.Human = -1;
				// struck so that it goes a metre to two and a half beside him
				const float Off = (bOutS ? R.FRandRange(0.f, 1.1f) : R.FRandRange(0.9f, 2.6f)) * (R.FRand() < 0.5f ? -1.f : 1.f); const FVector2D At(M.P[Gk].Pos.X, M.P[Gk].Pos.Y + Off), Di = SafeN(At - A.Pos); const float Sp = R.FRandRange(19.f, 27.f);
				M.Ball.Pos = FVector(A.Pos + Di * 0.6f, 0.2f); M.Ball.Vel = FVector(Di * Sp, R.FRandRange(0.5f, 3.f)); M.Ball.LastTouch = Us[0]; M.Ball.LastTeam = 0; M.Ball.LastKind = int32(EPFKick::Shot); M.Ball.bSaved = true; M.Ball.bBeatsKeeper = false; A.NoTouch = 0.5f; ++M.KickN; if (bCurl) M.Ball.Curl = -FMath::Sign(Off) * R.FRandRange(3.f, 7.f);
				const int32 Sh0 = M.Shots[0]; int32 End = 0, Press = -1, k = 0; float Tp = -1.f; bool bSh = false;
				for (float T = 0.f; T < 6.f && !End; T += Dt, ++k)
				{
					FPFPadInput In;
					if (Pad && Tp >= 0.f && M.P.IsValidIndex(M.Human))
					{
						// somebody at the pad: to the ball, B as it comes, the stick at the side of the goal the keeper is not
						const FPFPlayer& H = M.P[M.Human]; FVector2D Mt = V2(M.Ball.Pos); float Tm = 0.f; if (M.Ball.Owner < 0) M.InterceptFor(H, Mt, Tm, 0.f, 1.6f);
						const FVector2D Go = M.Ball.Owner == M.Human ? SafeN(Gc - H.Pos) : SafeN(Mt - H.Pos), Aim = SafeN(FVector2D(Ad * 0.6f, M.P[Gk].Pos.Y > H.Pos.Y * 0.3f ? -0.8f : 0.8f));
						In.Move = SafeN(M.Proj.DirToScreen(Go)); In.bSprint = true;
						if (Press < 0 && (M.Ball.Owner == M.Human || (M.Ball.Owner < 0 && Tm < 0.3f))) Press = k;
						if (Press >= 0) { const int32 q = k - Press; In.bShootPressed = q == 0; In.bShootHeld = q < 12; In.bShootReleased = q == 12; if (q >= 6 && q < 40) In.Move = SafeN(M.Proj.DirToScreen(Aim)); if (q > 70) Press = -1; }
					}
					M.Tick(Dt, In);
					if (Tp < 0.f)
					{
						if (M.KeeperHolding()) { Held++; End = 1; }
						else if (M.Score[0] > 0 || M.Phase != EPFPhase::Play) { Passed++; End = 2; }
						else if (M.Ball.LastTouch == Gk) { Tp = T; Par++; }
						else if (T > 2.f) { Passed++; End = 2; }
					}
					else
					{
						if (!bSh && M.Shots[0] > Sh0) { bSh = true; Shot++; TimeS += T - Tp; Ns++; const FVector2D B = V2(M.Ball.Pos); Where += FVector2D::Distance(B, Gc); SideM += FMath::Abs(B.Y); if (M.P[Gk].Act == EPFAct::Dive) { Lying++; ShL = 1; } else ShL = 0; }
						if (M.Score[0] > 0) { Goal++; Self += !bSh; GoL += bSh && ShL; End = 3; }
						else if (M.Phase != EPFPhase::Play) { Out++; End = 4; }
						else if (M.Ball.Owner >= 0 && M.P[M.Ball.Owner].Team == 1) { Own++; End = 5; }
						else if (T - Tp > 4.f) End = 6;
					}
				}
			}
			UE_LOG(LogPF, Display, TEXT("PF25 rebounds, %s, keeper %d: %d shots within his reach: held %d (%.0f%%), past him %d, kept out %d; of those shot again %d (%.0f%%, after %.2f s, %.1f m from goal, %.1f m from the middle, the keeper on the ground %d), in by itself off the keeper %d, goal %d (%.0f%% of the loose balls, %.0f%% of the shots; keeper on the ground %d), out %d, theirs %d"),
				Pad ? TEXT("at the pad") : TEXT("the computer's men"), Kr, Nn, Held, 100.f * Held / Nn, Passed, Par, Shot, 100.f * Shot / FMath::Max(1, Par), TimeS / FMath::Max(1, Ns), Where / FMath::Max(1, Ns), SideM / FMath::Max(1, Ns), Lying, Self, Goal, 100.f * Goal / FMath::Max(1, Par), 100.f * Goal / FMath::Max(1, Shot), GoL, Out, Own);
		}
	}

	// ------------------------------------------------------------------------------------------------ the computer's keeper with the ball, one side of the pitch open
	if (Which.Contains(TEXT("gkball")))
	{
		for (int32 Feet = 0; Feet < 2; ++Feet) for (int32 Sd = -1; Sd <= 1; Sd += 2)
		{
			const int32 Nn = 200; int32 Kn[4] = { 0 }, Ran = 0, Played = 0, Kept = 0, Lost = 0, Corner = 0, Stole = 0; double Held = 0, Out = 0;
			for (int32 n = 0; n < Nn; ++n)
			{
				FPFMatch& M = NewMatch(91000 + n * 7, true); FRandomStream R(100 + n * 3); const int32 Ad = M.AttackDir(1); const FVector2D Gc = M.GoalCentre(1, false); int32 Gk = -1;
				for (FPFPlayer& Q : M.P)
				{
					if (Q.bKeeper) { if (Q.Team == 1) Gk = Q.Index; continue; }
					const FVector2D S = M.FormationSpot(Q); Q.Pos = S;
					if (Q.Team == 0) Q.Pos = FVector2D(Gc.X + Ad * R.FRandRange(20.f, 50.f), -Sd * R.FRandRange(2.f, 28.f));   // theirs are all on the one side
					else Q.Pos = FVector2D(Gc.X + Ad * (Q.Setup.Role == EPFRole::DEF ? R.FRandRange(16.f, 24.f) : Q.Setup.Role == EPFRole::MID ? R.FRandRange(28.f, 40.f) : R.FRandRange(44.f, 54.f)), FMath::Clamp((float)Q.Setup.Slot.Y * Ad * 26.f, -30.f, 30.f));
				}
				FPFPlayer& K = M.P[Gk]; K.Pos = Gc + FVector2D(Ad * 3.f, R.FRandRange(-3.f, 3.f)); K.Facing = FVector2D(Ad, 0); M.Ball.Pos = FVector(K.Pos, 1.f);
				if (Feet) { M.Ball.Owner = Gk; M.Ball.Pos.Z = 0.11f; M.Ball.LastTouch = Gk; M.Ball.LastTeam = 1; K.AIThink = 0.4f; } else M.GiveKeeperHands(K);
				FVector2D From = K.Pos; bool bGone = false, bEnd = false; float T = 0.f; int32 Kind = 0;
				for (; T < 14.f && !bEnd; T += Dt)
				{
					FPFPadInput In; const int32 Ow = M.Ball.Owner; M.Tick(Dt, In);
					if (!bGone && Ow == Gk && M.Ball.Owner != Gk)
					{
						bGone = true; From = K.Pos; Held += T; Out += FMath::Abs(From.X - Gc.X);
						if (M.Phase != EPFPhase::Play) { Corner++; bEnd = true; break; }
						if (M.Ball.Owner >= 0) { Stole++; bEnd = true; break; }
						Kind = M.Ball.LastKind == int32(EPFKick::Punt) || M.Ball.LastKind == int32(EPFKick::Clear) ? 2 : M.Ball.Vel.Z > 2.f ? 1 : 0; Kn[Kind]++; Ran += From.Y * Sd > 4.f;
						Played += M.Ball.Vel.Y * Sd > 1.f || (From.Y * Sd > 6.f && M.Ball.Vel.Y * Sd > -4.f);
					}
					else if (bGone && M.Ball.Owner >= 0) { (M.P[M.Ball.Owner].Team == 1 ? Kept : Lost)++; bEnd = true; }
					else if (bGone && M.Phase != EPFPhase::Play) { (M.RestartTeam == 1 ? Kept : Lost)++; bEnd = true; }
				}
			}
			UE_LOG(LogPF, Display, TEXT("PF25 keeper's ball %s, the room on the %s: rolled %d, thrown %d, long %d; ran to that side %d of %d, played it to that side %d; let go after %.1f s, %.1f m off his line; a team-mate had it next %d, theirs %d; robbed %d, whistled up %d"),
				Feet ? TEXT("at his feet") : TEXT("in his hands"), Sd > 0 ? TEXT("far side") : TEXT("near side"), Kn[0], Kn[1], Kn[2], Ran, Nn, Played, Held / Nn, Out / Nn, Kept, Lost, Stole, Corner);
		}
	}
	return Fail;
}
