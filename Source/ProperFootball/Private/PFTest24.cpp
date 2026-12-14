// Proper Football v0.23.1 - the measurements of run 3 (test only): -pf24test=onevone|cross|aim|loose|all, PF24 lines in the log.
// Run the same part with -pfnogkout24 -pfnogkcross24 -pfnoaim24 -pfnoloose24 for v0.23.0's numbers.
//  onevone  the pad's man through on the keeper from 30 m, two defenders behind him: shot early, slotted late, round him, over him, or
//           simply run at him; by the two men's ratings
//  ai1v1    the computer's man through on the keeper in the same way
//  cross    crosses and corners into a box with men in it: what the keeper does, and who gets there
//  aim      where the ball crosses the goal line against where the stick points (held on after the strike): shot, first time, volley, header
//  loose    balls that come loose: is the best placed man the controlled one, how often does control change, what a press of B makes of it
#include "PFMatch.h"
#include "PFWorld.h"
#include "PFCore.h"
#include "PFMoves.h"
#include "PFBallPhys.h"
#include "PFBallPlay.h"
#include "Misc/CommandLine.h"

extern FPFAbility PFAbility(const FPFStats& S, bool bKeeper);

void PF24Tests(const FString& Which) { FPFMatch::Tests24(Which); }

namespace PFTest24N
{
	constexpr float Dt = 1.f / 120.f, HalfLen = 52.5f, GoalHalf = 3.66f, G = 13.f;
	inline FVector2D SafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	inline FVector2D Rot(FVector2D V, float Deg) { const float R = FMath::DegreesToRadians(Deg), C = FMath::Cos(R), S = FMath::Sin(R); return FVector2D(V.X * C - V.Y * S, V.X * S + V.Y * C); }
	inline FVector2D V2(const FVector& V) { return FVector2D(V.X, V.Y); }
	FPFStats Rated(int32 R, bool bKeeper)
	{
		FPFStats S; const uint8 V = uint8(FMath::Clamp(R, 1, 99));
		S.Pace = S.Accel = S.Agility = S.Control = S.Passing = S.Shooting = S.Heading = S.Tackling = S.Positioning = S.Reactions = S.Stamina = V;
		S.Keeping = bKeeper ? V : 20;
		return S;
	}
	// launched so that it really is at To, Zt high, T seconds on (through the match's own air)
	FVector Launch(FVector From, FVector2D To, float Zt, float T)
	{
		FVector V((To.X - From.X) / T, (To.Y - From.Y) / T, (Zt - From.Z + 0.5f * G * T * T) / T);
		for (int32 k = 0; k < 8; ++k)
		{
			FVector B = From, Vn = V; float Sp = 0.f;
			for (float t = 0.f; t < T; t += Dt) { Vn.Z -= G * Dt; PFBallPhys::Air(Vn, Sp, Dt); B += Vn * Dt; }
			V += (FVector(To.X, To.Y, Zt) - B) / T;
		}
		return V;
	}
}
using namespace PFTest24N;

int32 FPFMatch::Tests24(const FString& Which)
{
	const TArray<FPFClub>& C = PFWorld::Clubs();
	if (C.Num() < 2) { UE_LOG(LogPF, Display, TEXT("PF24 FAIL no teams")); return 1; }
	const bool bAll = Which == TEXT("all"); auto Want = [&](const TCHAR* W) { return bAll || Which.Contains(W); };
	FPFMatch::GameSpeed = FPFMatch::NormalSpeed;
	UE_LOG(LogPF, Display, TEXT("PF24 switches: gkout24 %d, gkcross24 %d, aim24 %d, loose24 %d"), Out24(), Cross24(), Aim24(), Loose24());
	// a few matches are loaded once and put back as they were for every scene (a new one each time took all the PC's memory)
	struct FSlot { TUniquePtr<FPFMatch> M; TArray<FPFPlayer> P0; int32 Human0 = -1; }; TMap<int32, FSlot> Pool;
	auto NewMatch = [&C, &Pool](uint64 Seed, int32 Ci, bool bPad) -> FPFMatch&
	{
		Ci %= 4; FSlot& Sl = Pool.FindOrAdd(Ci * 2 + bPad);
		if (!Sl.M.IsValid())
		{
			Sl.M = MakeUnique<FPFMatch>(); FPFMatch& M = *Sl.M; FPFMatchSetup S; S.Seed = 77 + Ci;
			S.Home = PFWorld::FriendlyTeam(C[(Ci * 5) % C.Num()], false, 11 + Ci); S.Away = PFWorld::FriendlyTeam(C[(Ci * 7 + 3) % C.Num()], true, 13 + Ci);
			S.Home.bHuman = bPad; S.bWatchOnly = !bPad; S.HalfSeconds = 600.f; S.StadiumSlug = C[0].Stadium;
			M.Init(S);
			FPFPadInput In; In.bPass = true; M.Tick(Dt, In); In.bPass = false;
			for (int32 f = 0; f < 120; ++f) M.Tick(Dt, In);
			for (FPFPlayer& Q : M.P) { Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0; Q.RunT = 0; Q.BoostT = 0; Q.Strike = 0; Q.AtkRun = 0; Q.AtkRunCool = 0; Q.bCharging = false; Q.CrossPeak = -1.f; Q.ReactWait = 0.f; Q.KickTarget = -1; Q.Vel = FVector2D::ZeroVector; }
			Sl.P0 = M.P; Sl.Human0 = M.Human;
		}
		FPFMatch& M = *Sl.M; M.P = Sl.P0; M.Human = Sl.Human0; M.Rng = PF::FRng(Seed);
		M.Phase = EPFPhase::Play; M.PhaseT = 5.f; M.Half = 1; M.HalfT = 30.f; M.HoldT = 0.f; M.BufPass = M.BufLob = M.BufThrough = M.BufShoot = 0.f; M.bPassCharging = false; M.bPreShot = M.bPreShotHeld = false; M.bKeeperHands = false;
		M.OffsideMask = 0; M.OffsideTeam = -1; M.Ball = FPFBall(); M.AnyPassFrom = -1; M.Restart = EPFRestart::Kickoff; M.PenShotT = -1.f; M.bIndirectLive = false; M.Score[0] = M.Score[1] = 0; M.PadBeats = -1; M.PadShotQ = -1.f; M.PadShotZ = -1.f; M.PadShotCurl = M.PendShotCurl = 0.f;
		M.CarOwner = -2; M.PathPos.Reset(); M.AntT = 99.f; M.LooseEv = -2; M.HitStop = 0.f; M.AfterT = 9.f; M.BP_PlanCool = 0.f; M.AirSwT = 0.f; M.SetBanner(TEXT(""), 0.f);
		return M;
	};
	auto SetRate = [](FPFMatch& M, int32 I, int32 R) { M.P[I].Setup.Stats = Rated(R, M.P[I].bKeeper); M.P[I].A = PFAbility(M.P[I].Setup.Stats, M.P[I].bKeeper); };
	auto Stick = [](FPFMatch& M, FVector2D W) { return W.IsNearlyZero() ? FVector2D::ZeroVector : SafeN(M.Proj.DirToScreen(SafeN(W))); };
	auto Kinds = [](const FPFMatch& M, int32& Gk) { Gk = -1; for (const FPFPlayer& Q : M.P) if (Q.bKeeper && Q.Team == 1) Gk = Q.Index; };

	// ------------------------------------------------------------------------------------------------ 1v1s
	for (int32 Ai = 0; Ai < 2; ++Ai)
	{
		if (!Want(Ai ? TEXT("ai1v1") : TEXT("onevone"))) continue;
		static const TCHAR* Way[5] = { TEXT("shot from 14 m, a post"), TEXT("slotted late, a post"), TEXT("round him"), TEXT("chipped"), TEXT("run straight at him") };
		struct FPair { int32 S, K; }; const FPair Pairs[3] = { { 75, 75 }, { 92, 60 }, { 60, 92 } };
		for (const FPair& Pr : Pairs)
		{
			int32 AllN = 0, AllG = 0, CutN[5] = { 0 }, CutG[5] = { 0 };
			for (int32 W = 0; W < (Ai ? 1 : 5); ++W)
			{
				static int32 Nx = 0; if (Nx == 0) { Nx = 1; FParse::Value(FCommandLine::Get(), TEXT("pf24times="), Nx); Nx = FMath::Max(1, Nx); } const int32 N = (Ai ? 300 : 120) * Nx; int32 Goal = 0, Held = 0, Away = 0, Wide = 0, Other = 0, Down = 0, Lost = 0, Stood = 0, NGap = 0, Early = 0, Round = 0, Chip = 0; double GapSum = 0, OutSum = 0, VelSum = 0, MaxSum = 0, TSum = 0, BeatSum = 0; float MaxOut = 0.f; int32 SavN = 0, SavG = 0, BtN = 0, BtG = 0; int64 D0[8]; for (int32 d = 0; d < 8; ++d) D0[d] = D24[d];
				for (int32 n = 0; n < N; ++n)
				{
					FPFMatch& M = NewMatch(31000 + n * 7 + W, n % 16, !Ai);
					int32 Gk; Kinds(M, Gk); int32 Att = -1, D1 = -1, D2 = -1;
					for (FPFPlayer& Q : M.P) { if (Q.bKeeper) continue; if (Q.Team == 0 && Att < 0 && Q.Setup.Role == EPFRole::FWD) Att = Q.Index; else if (Q.Team == 1 && D1 < 0) D1 = Q.Index; else if (Q.Team == 1 && D2 < 0) D2 = Q.Index; }
					if (Att < 0 || Gk < 0) continue;
					FRandomStream R(500 + n * 13 + W);
					for (FPFPlayer& Q : M.P) if (!Q.bKeeper && Q.Index != Att && Q.Index != D1 && Q.Index != D2) { Q.Pos = FVector2D(-20.f + (Q.Index % 11) * 2.f, Q.Team ? 25.f : -25.f); Q.bSentOff = true; }
					SetRate(M, Att, Pr.S); SetRate(M, Gk, Pr.K); SetRate(M, D1, 70); SetRate(M, D2, 70);
					const int32 Ad = M.AttackDir(0); const FVector2D Gc = M.GoalCentre(0, true);
					FPFPlayer& A = M.P[Att];
					A.Pos = FVector2D(Gc.X - Ad * 30.f, R.FRandRange(-9.f, 9.f)); A.Facing = SafeN(Gc - A.Pos); A.Vel = A.Facing * 5.f;
					M.P[D1].Pos = A.Pos - FVector2D(Ad * 5.f, 3.f); M.P[D2].Pos = A.Pos - FVector2D(Ad * 6.f, -4.f); M.P[D1].Vel = M.P[D2].Vel = FVector2D(Ad * 5.f, 0.f);
					M.P[Gk].Pos = Gc - FVector2D(Ad * 3.5f, 0.f); M.P[Gk].Facing = FVector2D(-Ad, 0.f);
					M.Ball.Owner = Att; M.Ball.LastTouch = Att; M.Ball.LastTeam = 0; M.Ball.Pos = FVector(A.Pos + A.Facing * 0.5f, 0.11f); M.Human = Ai ? -1 : Att;
					const int32 G0 = M.Score[0]; const float Post = R.FRand() < 0.5f ? -1.f : 1.f, Cut = R.FRand() < 0.5f ? -1.f : 1.f, GapAt = W == 0 ? 0.f : W == 1 ? R.FRandRange(3.4f, 4.6f) : W == 2 ? (FParse::Param(FCommandLine::Get(), TEXT("pf24cut")) ? R.FRandRange(2.2f, 5.2f) : R.FRandRange(2.3f, 3.1f)) : R.FRandRange(4.6f, 6.6f);
					int32 Press = -1, k = 0; float CutT = -1.f, KMax = 0.f, T = 0.f; bool bShot = false, bDown = false, bSav = false, bBt = false, bPass = false; FString Tr; int32 End = 0;   // End: 1 goal 2 held 3 pushed away 4 wide 5 lost 6 time
					for (; T < 7.f && End == 0; T += Dt, ++k)
					{
						FPFPadInput In; const FPFPlayer& K = M.P[Gk]; const FVector2D B = V2(M.Ball.Pos); const float Gap = FVector2D::Distance(K.Pos, B), Dg = FVector2D::Distance(B, Gc);
						KMax = FMath::Max(KMax, (float)FVector2D::Distance(K.Pos, Gc)); bDown |= K.Act == EPFAct::Dive && K.Clip == TEXT("gk_smother");
						if (!Ai)
						{
							FVector2D Dir = SafeN(Gc - A.Pos); In.bSprint = Gap > 6.f;
							bool bGo = false; FVector2D Aim = FVector2D(Ad * 0.55f, Post);
							if (W == 0) bGo = Dg < 14.5f; else if (W == 1) bGo = Gap < GapAt || Dg < 6.5f;
							else if (W == 2)
							{
								if (CutT < 0.f && Gap < GapAt) CutT = T;
								if (CutT >= 0.f) { const FVector2D Kd = SafeN(K.Pos - B); if (T - CutT < 0.45f && Dg > 2.5f) { Dir = Rot(Kd, Cut * 68.f); In.bSprint = true; } bGo = T - CutT > 0.42f || Dg < 3.f; Aim = FVector2D(Ad, (K.Pos.Y > B.Y ? -0.6f : 0.6f)); if (T - CutT > 0.42f) Aim = SafeN(Gc + FVector2D(0, K.Pos.Y > 0 ? -1.5f : 1.5f) - A.Pos); }
							}
							else if (W == 3) { bGo = Gap < GapAt || Dg < 8.f; Aim = FVector2D(Ad, 0.f); }
							In.Move = Stick(M, Dir);
							if (Press < 0 && bGo && M.Ball.Owner == Att) Press = k;
							if (Press >= 0)
							{
								const int32 Hd = W == 2 ? 6 : W == 1 ? 12 : 22;   // frames of B
								In.bShootPressed = k == Press; In.bShootHeld = k - Press < Hd; In.bShootReleased = k - Press == Hd; In.bChipMod = W == 3; In.Move = Stick(M, k - Press >= Hd - 2 ? Aim : Dir);
								if (k - Press > 60) In.Move = FVector2D::ZeroVector;
							}
						}
						M.Tick(Dt, In);
						if (!bShot && M.Ball.Owner < 0 && M.Ball.LastTouch == Att && (M.Ball.LastKind == int32(EPFKick::Shot) || M.Ball.LastKind == int32(EPFKick::Chip)))
						{ bShot = true; bSav = M.Ball.bSaved; bBt = M.Ball.bBeatsKeeper; BeatSum += FMath::Max(0.f, M.LastBeatP); GapSum += FVector2D::Distance(M.P[Gk].Pos, V2(M.Ball.Pos)); OutSum += FVector2D::Distance(M.P[Gk].Pos, Gc); VelSum += M.P[Gk].Vel.Size(); Stood += M.P[Gk].Vel.Size() < 1.2f; ++NGap; if (M.Ball.LastKind == int32(EPFKick::Chip)) ++Chip; else if (FVector2D::Distance(M.P[Gk].Pos, V2(M.Ball.Pos)) > 3.f && FVector2D::Distance(M.P[Gk].Pos, Gc) < FVector2D::Distance(V2(M.Ball.Pos), Gc)) ++Early; else ++Round; }
						if (bSav && !bPass && (M.Ball.Pos.X - M.P[Gk].Pos.X) * Ad > 0.) { bPass = true; const FPFPlayer& K2 = M.P[Gk]; Tr = FString::Printf(TEXT("as it passes him: %.2f across, %.2f high, act %d %s at %.2f, dive %.2f, judged body %.2f off"), M.Ball.Pos.Y - K2.Pos.Y, M.Ball.Pos.Z, int32(K2.Act), *K2.Clip.ToString(), K2.ActT, K2.DiveDir.Y, M.Ball.Pos.Y - K2.DiveVPos.Y); }
						if (M.Score[0] > G0 || M.Phase == EPFPhase::Goal) End = 1;
						else if (M.KeeperHolding()) End = 2;
						else if (M.Phase != EPFPhase::Play) End = M.Ball.LastTeam == 1 ? 3 : 4;
						else if (M.Ball.Owner >= 0 && M.P[M.Ball.Owner].Team == 1) End = M.Ball.Owner == Gk ? 2 : 5;
						else if (M.Ball.Owner < 0 && M.Ball.LastTeam == 1 && M.Ball.LastKind == 18 && FVector2D::Distance(V2(M.Ball.Pos), Gc) > 9.f) End = 3;
					}
					if (bSav && End == 1 && SavG < 8) UE_LOG(LogPF, Display, TEXT("PF24t %s"), *Tr);
					if (End == 0) End = 6;
					if (W == 2 && !Ai) { const int32 b = FMath::Clamp(int32((GapAt - 2.2f) / 0.6f), 0, 4); CutN[b]++; CutG[b] += End == 1; }   // how near the keeper he goes past him
					Goal += End == 1; Held += End == 2; Away += End == 3; Wide += End == 4; Lost += End == 5; Other += End == 6; Down += bDown; MaxOut = FMath::Max(MaxOut, KMax); MaxSum += KMax; TSum += T; SavN += bSav; SavG += bSav && End == 1; BtN += bBt; BtG += bBt && End == 1;
				}
				AllN += N; AllG += Goal;
				UE_LOG(LogPF, Display, TEXT("PF24 1v1 %s %d v keeper %d, %s: %d of %d in (%.0f%%); held %d, pushed away %d, wide or over %d, a defender %d, nothing %d | at the strike: keeper %.1f m from the ball, %.1f m off his line, %.1f m/s, standing %.0f%% | went down %d, furthest out %.1f m (mean %.1f) | his by the contest %d (went in all the same %d), past him %d (in %d), mean chance %.0f%% | at his feet: went %lld, held %lld, knocked away %lld, beaten %lld%s"),
					Ai ? TEXT("computer's") : TEXT("pad's"), Pr.S, Pr.K, Ai ? TEXT("its own way") : Way[W], Goal, N, 100.f * Goal / N, Held, Away, Wide, Lost, Other, NGap ? GapSum / NGap : 0., NGap ? OutSum / NGap : 0., NGap ? VelSum / NGap : 0., NGap ? 100.f * Stood / NGap : 0.f, Down, MaxOut, MaxSum / N, SavN, SavG, BtN, BtG, NGap ? 100. * BeatSum / NGap : 0., D24[1] - D0[1], D24[2] - D0[2], D24[3] - D0[3], D24[4] - D0[4],
					Ai ? *FString::Printf(TEXT("; shots from in front %d, past him %d, chips %d"), Early, Round, Chip) : TEXT(""));
			}
			if (!Ai) UE_LOG(LogPF, Display, TEXT("PF24 1v1 pad's %d v keeper %d, round him from 2.2 to 2.8 m away %d of %d, to 3.4 m %d of %d, to 4.0 m %d of %d, to 4.6 m %d of %d, to 5.2 m %d of %d"), Pr.S, Pr.K, CutG[0], CutN[0], CutG[1], CutN[1], CutG[2], CutN[2], CutG[3], CutN[3], CutG[4], CutN[4]);
			if (!Ai) UE_LOG(LogPF, Display, TEXT("PF24 1v1 pad's %d v keeper %d, all ways: %.0f%% in"), Pr.S, Pr.K, 100.f * AllG / FMath::Max(1, AllN));
		}
	}

	// ------------------------------------------------------------------------------------------------ crosses and corners
	// "cross": at the computer's keeper; "crossown": the computer's men at the keeper of the pad's side, nobody touching the pad
	for (int32 Ow = 0; Ow < 2; ++Ow) if (Ow ? Which.Contains(TEXT("crossown")) : Want(TEXT("cross")) && !Which.Contains(TEXT("crossown")))
	{
		const int32 At = Ow;
		for (int32 Kr = 60; Kr <= 90; Kr += 15) for (int32 Co = 0; Co < 2; ++Co)
		{
			const int32 N = 240; int32 Catch = 0, Punch = 0, Goal = 0, HeadAtt = 0, HeadDef = 0, Six = 0, SixK = 0, SixAtt = 0, Stay = 0, Went = 0, Miss = 0, Out = 0, Far = 0; double OutSum = 0;
			for (int32 n = 0; n < N; ++n)
			{
				FPFMatch& M = NewMatch(41000 + n * 11 + Kr, n % 16, Ow == 1);
				int32 Gk; Kinds(M, Gk); if (Ow) for (const FPFPlayer& Q : M.P) if (Q.bKeeper && Q.Team == 0) Gk = Q.Index; FRandomStream R(900 + n * 17 + Co); const int32 Ad = M.AttackDir(At); const FVector2D Gc = M.GoalCentre(At, true); const float Sd = n & 1 ? 1.f : -1.f;
				SetRate(M, Gk, Kr);
				TArray<int32> Us, Them; for (const FPFPlayer& Q : M.P) if (!Q.bKeeper && !Q.bSentOff) (Q.Team == At ? Us : Them).Add(Q.Index);
				const int32 By = Us[0]; const FVector2D From = Co ? FVector2D(Gc.X - Ad * 0.4f, Sd * 33.5f) : FVector2D(Gc.X - Ad * R.FRandRange(6.f, 16.f), Sd * R.FRandRange(22.f, 30.f));
				const int32 Na = Co ? 5 : 3, Nd = Co ? 6 : 4;
				for (int32 i = 1; i < Us.Num(); ++i) { FPFPlayer& Q = M.P[Us[i]]; Q.Pos = i <= Na ? FVector2D(Gc.X - Ad * R.FRandRange(5.f, 13.f), R.FRandRange(-7.f, 7.f)) : FVector2D(Gc.X - Ad * (30.f + i), (i % 5 - 2) * 8.f); Q.Vel = i <= Na ? FVector2D(Ad * 2.f, 0.f) : FVector2D::ZeroVector; Q.Facing = FVector2D(Ad, 0); }
				for (int32 i = 0; i < Them.Num(); ++i) { FPFPlayer& Q = M.P[Them[i]]; Q.Pos = i < Na && i < Nd ? M.P[Us[i + 1]].Pos + FVector2D(Ad * R.FRandRange(0.7f, 1.6f), R.FRandRange(-1.f, 1.f)) : i < Nd ? FVector2D(Gc.X - Ad * 5.f, R.FRandRange(-4.f, 4.f)) : FVector2D(Gc.X - Ad * (22.f + i), (i % 5 - 2) * 7.f); Q.Facing = FVector2D(-Ad, 0); }
				M.P[By].Pos = From; M.P[Gk].Pos = Gc + FVector2D(-Ad * (Co ? 1.5f : 1.8f), Co ? -Sd * 0.5f : Sd * 1.2f); M.P[Gk].Facing = SafeN(From - M.P[Gk].Pos);
				const FVector2D To(Gc.X - Ad * R.FRandRange(2.f, 12.f), R.FRandRange(-7.f, 7.f)); const float Dc = FVector2D::Distance(From, To);
				M.Ball.Pos = FVector(From.X, From.Y, 0.15f); M.Ball.Vel = Launch(M.Ball.Pos, To, R.FRandRange(1.3f, 2.5f), FMath::Clamp(Dc / R.FRandRange(15.f, 21.f), 0.9f, 2.2f)); M.Ball.LastTouch = By; M.Ball.LastTeam = At; M.Ball.LastKind = int32(EPFKick::Lob); M.P[By].NoTouch = 1.f; ++M.KickN;
				const int32 G0 = M.Score[At]; const FVector2D K0 = M.P[Gk].Pos; float KMax = 0.f; bool bWent = false, bDone = false, bSix = false; int32 First = -1;   // who plays it first
				const int32 Kn = M.KickN; M.CrossNote.Reset();
				for (float T = 0.f; T < 6.f && !bDone; T += Dt)
				{
					FPFPadInput In; const FName C0 = M.P[Gk].Clip; const int32 An0 = M.P[Gk].ActN;
					M.Tick(Dt, In);
					const FVector& B = M.Ball.Pos; const float Dep = (Gc.X - B.X) * Ad;
					if (First < 0)
					{
						if (Dep > 0.f && Dep < 5.5f && FMath::Abs(B.Y) < 9.16f && B.Z < 2.6f && M.Ball.Owner < 0) bSix = true;
						KMax = FMath::Max(KMax, (float)FVector2D::Distance(M.P[Gk].Pos, K0)); bWent |= M.P[Gk].GkCross > 0;
						if (M.KeeperHolding()) { First = 0; Catch++; }
						else if (M.Ball.LastTouch == Gk) { First = 1; Punch++; }
						else if (M.KickN != Kn || M.Ball.Owner >= 0 || M.Ball.LastTouch != By) { const int32 W = M.Ball.Owner >= 0 ? M.Ball.Owner : M.Ball.LastTouch; First = M.P[W].Team == At ? 2 : 3; if (First == 2) HeadAtt++; else HeadDef++; }
						else if (M.Phase != EPFPhase::Play) { First = 4; Out++; }
						if (First >= 0) { if (bSix) { Six++; SixK += First <= 1; SixAtt += First == 2; if (First > 1) UE_LOG(LogPF, Display, TEXT("PF24 six %s k%d n%d: first %d at %.2f s, %.1f deep %.1f across %.1f high, keeper %.1f m away went %d | %s"), Co ? TEXT("corner") : TEXT("cross"), Kr, n, First, T, Dep, B.Y, B.Z, FVector2D::Distance(M.P[Gk].Pos, V2(B)), bWent, *M.CrossNote); } OutSum += KMax; if (bWent) { Went++; if (First > 1) Miss++; } else Stay++; if (KMax > 9.f) Far++; }
					}
					if (M.Score[At] > G0) { Goal++; bDone = true; } else if (M.Phase != EPFPhase::Play || (First >= 0 && T > 4.5f)) bDone = true;
					(void)C0; (void)An0;
				}
			}
			UE_LOG(LogPF, Display, TEXT("PF24 %s%s, keeper %d: %d balls: caught %d, punched or pushed %d, our man first %d, theirs first %d, nobody %d; goals %d (%.0f%%) | through the six-yard box %d: the keeper %d (%.0f%%), their attacker %d | he went for %d and missed %d, stayed for %d; moved %.1f m, over 9 m %d times"),
				Ow ? TEXT("at our own keeper, ") : TEXT(""), Co ? TEXT("corners") : TEXT("crosses"), Kr, N, Catch, Punch, HeadDef, HeadAtt, Out, Goal, 100.f * Goal / N, Six, SixK, 100.f * SixK / FMath::Max(1, Six), SixAtt, Went, Miss, Stay, OutSum / N, Far);
		}
	}

	// ------------------------------------------------------------------------------------------------ aim
	if (Want(TEXT("aim")))
	{
		static const TCHAR* Kn[4] = { TEXT("shot"), TEXT("first time"), TEXT("volley"), TEXT("header") };
		static const float Ang[9] = { -90.f, -60.f, -45.f, -25.f, 0.f, 25.f, 45.f, 60.f, 90.f };
		for (int32 Kd = 0; Kd < 4; ++Kd)
		{
			FString Row; int32 Right = 0, Tot = 0, Wide = 0, In1 = 0, None = 0, Goals = 0, SideN = 0; double Err = 0;
			for (int32 a = 0; a < 10; ++a)   // the last: the stick let go
			{
				double Sum = 0, Sq = 0; int32 N = 0, Off = 0;
				for (int32 n = 0; n < 24; ++n)
				{
					FPFMatch& M = NewMatch(51000 + n * 5 + a * 131 + Kd, n % 16, true);
					int32 Gk; Kinds(M, Gk); int32 Att = -1, Mate = -1; for (FPFPlayer& Q : M.P) { if (Q.bKeeper) continue; if (Q.Team == 0 && Att < 0) Att = Q.Index; else if (Q.Team == 0 && Mate < 0) Mate = Q.Index; }
					for (FPFPlayer& Q : M.P) if (!Q.bKeeper && Q.Index != Att && Q.Index != Mate) { Q.bSentOff = true; Q.Pos = FVector2D(0.f, 30.f); }
					SetRate(M, Att, 82); SetRate(M, Gk, 78); FRandomStream R(700 + n * 3 + a);
					const int32 Ad = M.AttackDir(0); const FVector2D Gc = M.GoalCentre(0, true); FPFPlayer& A = M.P[Att];
					const float Yp = n % 3 == 0 ? 0.f : n % 3 == 1 ? 7.f : -7.f;
					A.Pos = FVector2D(Gc.X - Ad * (Kd == 3 ? R.FRandRange(7.f, 10.f) : R.FRandRange(11.f, 16.f)), Yp * (Kd == 3 ? 0.6f : 1.f) + R.FRandRange(-1.f, 1.f)); A.Facing = SafeN(Gc - A.Pos); M.Human = Att;
					M.P[Gk].Pos = Gc + FVector2D(-Ad * 1.6f, A.Pos.Y * 0.15f); M.P[Gk].Facing = FVector2D(-Ad, 0);
					M.P[Mate].Pos = FVector2D(Gc.X - Ad * 22.f, (n & 1 ? 20.f : -20.f));
					const FVector2D Wd = a < 9 ? FVector2D(Ad * FMath::Cos(FMath::DegreesToRadians(Ang[a])), FMath::Sin(FMath::DegreesToRadians(Ang[a]))) : FVector2D::ZeroVector;
					if (Kd == 0) { M.Ball.Owner = Att; M.Ball.Pos = FVector(A.Pos + A.Facing * 0.5f, 0.11f); M.Ball.LastTouch = Att; M.Ball.LastTeam = 0; }
					else
					{
						const FVector2D F = M.P[Mate].Pos; M.Ball.Pos = FVector(F.X, F.Y, Kd == 1 ? 0.11f : 0.2f); M.Ball.LastTouch = Mate; M.Ball.LastTeam = 0; M.P[Mate].NoTouch = 2.f; M.P[Mate].KickTarget = Att;
						if (Kd == 1) { M.Ball.Vel = FVector(SafeN(A.Pos - F) * 17.f, 0.f); M.Ball.LastKind = int32(EPFKick::Pass); }
						else { M.Ball.Vel = Launch(M.Ball.Pos, A.Pos + A.Facing * (Kd == 2 ? 0.3f : 0.f), Kd == 2 ? 0.75f : 2.0f, 1.3f); M.Ball.LastKind = int32(EPFKick::Lob); }
						++M.KickN;
					}
					int32 Press = -1; float Y = 99.f; bool bSt = false, bEnd = false; const int32 G0 = M.Score[0]; int32 k = 0;
					for (float T = 0.f; T < 4.f && !bEnd; T += Dt, ++k)
					{
						FPFPadInput In; const FVector2D Bp = V2(M.Ball.Pos);
						if (Press < 0 && (Kd == 0 ? T > 0.1f : FVector2D::Distance(Bp, A.Pos) < (Kd == 1 ? 7.f : 9.f))) Press = k;
						if (Press >= 0) { const int32 q = k - Press; In.bShootPressed = q == 0; In.bShootHeld = q < 22; In.bShootReleased = q == 22; In.Move = Stick(M, Wd); }   // and the stick stays where it is
						M.Tick(Dt, In);
						const bool bMine = M.Ball.Owner < 0 && M.Ball.LastTouch == Att && (M.Ball.LastKind == int32(EPFKick::Shot) || M.Ball.LastKind == int32(EPFKick::Header));
						if (bMine && M.PathPos.Num() > 2)
						{
							bSt = true;   // where it is going to cross the line, as it flies now
							if (FMath::Abs(M.Ball.Pos.X) < HalfLen - 0.3f) { M.PredictBall(); for (int32 i = 1; i < M.PathPos.Num(); ++i) if (M.PathPos[i].X * Ad >= HalfLen) { const FVector& P1 = M.PathPos[i - 1]; const FVector& P2 = M.PathPos[i]; const float F = FMath::Clamp(float((HalfLen - P1.X * Ad) / FMath::Max(0.001, (P2.X - P1.X) * Ad)), 0.f, 1.f); Y = FMath::Lerp(P1.Y, P2.Y, F); break; } }
						}
						if (bSt && !bMine) bEnd = true;
						if (M.Score[0] > G0) { Goals++; bEnd = true; } else if (M.Phase != EPFPhase::Play) bEnd = true;
						if (!bSt && M.Ball.Owner >= 0 && M.Ball.Owner != Att) bEnd = true;
					}
					if (Y > 90.f) { None++; continue; }
					N++; Sum += Y; Sq += Y * Y; if (FMath::Abs(Y) > GoalHalf) Off++;
					if (a < 9)
					{
						// where the stick points: straight the middle, more than 40 degrees the post, between them between
						const float L = FMath::Sin(FMath::DegreesToRadians(Ang[a])), Wy = FMath::Abs(L) < 0.1f ? 0.f : FMath::Sign(L) * FMath::Lerp(0.8f, 3.1f, FMath::Clamp((FMath::Abs(L) - 0.14f) / 0.54f, 0.f, 1.f));
						Tot++; Err += FMath::Abs(Y - Wy); In1 += FMath::Abs(Y - Wy) < 1.1f; if (FMath::Abs(L) > 0.2f) { SideN++; Right += Y * L > 0.f; }
					}
				}
				Wide += Off; const double Mn = N ? Sum / N : 0.;
				Row += FString::Printf(TEXT(" | %s %+.1f (+-%.1f)%s"), a < 9 ? *FString::Printf(TEXT("%+.0f"), Ang[a]) : TEXT("let go"), Mn, N ? FMath::Sqrt(FMath::Max(0., Sq / N - Mn * Mn)) : 0., Off ? *FString::Printf(TEXT(" wide %d"), Off) : TEXT(""));
			}
			UE_LOG(LogPF, Display, TEXT("PF24 aim %s: stick's angle off straight at goal, and where it crosses the line (metres from the middle, the posts at 3.7)%s"), Kn[Kd], *Row);
			UE_LOG(LogPF, Display, TEXT("PF24 aim %s: the side the stick points to %d of %d (%.0f%%), within 1.1 m of the place %d of %d (%.0f%%), %.2f m off it on average; wide %d; goals %d; not struck %d"), Kn[Kd], Right, SideN, 100.f * Right / FMath::Max(1, SideN), In1, Tot, 100.f * In1 / FMath::Max(1, Tot), Err / FMath::Max(1, Tot), Wide, Goals, None);
		}
	}

	// ------------------------------------------------------------------------------------------------ is he at home when nobody is through
	if (Want(TEXT("home")))
	{
		static const TCHAR* Hn[6] = { TEXT("stands 20 m out, a defender by him"), TEXT("stands 20 m out, two goal-side"), TEXT("stands 20 m out alone"), TEXT("goes across at 19 m, a defender by him"), TEXT("stands 25 m out alone"), TEXT("runs through from 26 m") };
		for (int32 Sc = 0; Sc < 6; ++Sc)
		{
			double Sum = 0, Mx = 0; int32 Cn = 0, Far = 0;
			for (int32 n = 0; n < 60; ++n)
			{
				FPFMatch& M = NewMatch(81000 + n * 5 + Sc * 17, n % 16, true); int32 Gk; Kinds(M, Gk); TArray<int32> Us, Th; for (const FPFPlayer& Q : M.P) if (!Q.bKeeper) (Q.Team == 0 ? Us : Th).Add(Q.Index);
				FRandomStream R(2100 + n * 7 + Sc); const int32 Ad = M.AttackDir(0), Att = Us.Last(); const FVector2D Gc = M.GoalCentre(0, true); FPFPlayer& A = M.P[Att]; M.Human = Att;
				for (FPFPlayer& Q : M.P) if (!Q.bKeeper && Q.Index != Att && Q.Index != Th[0] && Q.Index != Th[1]) { Q.Pos = FVector2D(-Ad * 20.f + (Q.Index % 11) * 2.f, Q.Team ? 25.f : -25.f); Q.bSentOff = true; }
				const float D0 = Sc == 3 ? 19.f : Sc == 4 ? 25.f : Sc == 5 ? 26.f : 20.f; A.Pos = FVector2D(Gc.X - Ad * D0, R.FRandRange(-8.f, 8.f)); A.Facing = SafeN(Gc - A.Pos); const FVector2D L = A.Facing, Sd(-L.Y, L.X);
				auto Hold = [&] { M.P[Th[0]].Pos = Sc <= 1 || Sc == 3 ? A.Pos + L * 1.2f + Sd * (Sc == 1 ? 0.6f : 1.9f) : A.Pos - L * 12.f + Sd * 6.f; M.P[Th[1]].Pos = Sc == 1 ? A.Pos + L * 4.f - Sd * 0.8f : A.Pos - L * 14.f; for (int32 q = 0; q < 2; ++q) { M.P[Th[q]].Vel = FVector2D::ZeroVector; M.P[Th[q]].NoTouch = 1.f; } };
				Hold(); M.P[Gk].Pos = Gc - FVector2D(Ad * 3.f, 0.f); M.P[Gk].Facing = FVector2D(-Ad, 0.f); M.Ball.Owner = Att; M.Ball.LastTouch = Att; M.Ball.LastTeam = 0; M.Ball.Pos = FVector(A.Pos + A.Facing * 0.5f, 0.11f);
				double S1 = 0; int32 C1 = 0;
				for (float T = 0.f; T < 3.f && M.Phase == EPFPhase::Play && M.Ball.Owner == Att; T += Dt)
				{
					FPFPadInput In; In.Move = Sc == 3 ? Stick(M, Sd * (n % 2 ? 1.f : -1.f)) * 0.5f : Sc == 5 ? Stick(M, L) : FVector2D::ZeroVector; Hold(); M.Tick(Dt, In);
					if (T > (Sc == 5 ? 0.9f : 1.2f) && (Sc != 5 || FVector2D::Distance(V2(M.Ball.Pos), Gc) > 11.f)) { const float O = FVector2D::Distance(M.P[Gk].Pos, Gc); S1 += O; ++C1; Mx = FMath::Max(Mx, (double)O); }
				}
				if (C1) { Sum += S1 / C1; ++Cn; Far += S1 / C1 > 4.5; }
			}
			UE_LOG(LogPF, Display, TEXT("PF24 home: a man %s: the keeper is %.1f m off his line on average (the furthest %.1f), over 4.5 m in %d of %d"), Hn[Sc], Sum / FMath::Max(1, Cn), Mx, Far, Cn);
		}
	}

	// ------------------------------------------------------------------------------------------------ B at a loose ball on the grass
	if (Want(TEXT("ground")))
	{
		static const float Gap[5] = { 1.5f, 2.5f, 4.f, 6.f, 9.f };
		for (int32 Sc = 0; Sc < 5; ++Sc)
		{
			int32 N = 0, Slide = 0, SlideGot = 0, Shot = 0, Ours = 0, Their = 0, None = 0, Rn[3] = {}, Rw[3] = {}; float SlD = 0.f;
			for (int32 n = 0; n < 120; ++n)
			{
				FPFMatch& M = NewMatch(93000 + n * 5 + Sc * 17, n % 16, true); int32 Gk; Kinds(M, Gk); TArray<int32> Us, Th; for (const FPFPlayer& Q : M.P) if (!Q.bKeeper) (Q.Team == 0 ? Us : Th).Add(Q.Index);
				FRandomStream R(4100 + n * 7 + Sc); const int32 Ad = M.AttackDir(0), Att = Us.Last(); const FVector2D Gc = M.GoalCentre(0, true); FPFPlayer& A = M.P[Att]; M.Human = Att;
				for (FPFPlayer& Q : M.P) if (!Q.bKeeper && Q.Index != Att && Q.Index != Th[0]) { Q.Pos = FVector2D(-Ad * 20.f + (Q.Index % 11) * 2.f, Q.Team ? 25.f : -25.f); Q.bSentOff = true; }
				const FVector2D Bp(Gc.X - Ad * R.FRandRange(14.f, 30.f), R.FRandRange(-12.f, 12.f)); const float Aa = R.FRandRange(-PI, PI), Ab = Aa + R.FRandRange(0.8f, 5.4f), Av = R.FRandRange(-PI, PI);
				A.Pos = Bp + FVector2D(FMath::Cos(Aa), FMath::Sin(Aa)) * Gap[Sc]; A.Facing = SafeN(Bp - A.Pos); A.Vel = A.Facing * R.FRandRange(0.f, 4.f);
				M.P[Th[0]].Pos = Bp + FVector2D(FMath::Cos(Ab), FMath::Sin(Ab)) * Gap[Sc] * R.FRandRange(0.4f, 1.4f); M.P[Th[0]].Facing = SafeN(Bp - M.P[Th[0]].Pos);
				M.Ball.Pos = FVector(Bp.X, Bp.Y, 0.11f); const float Bs = R.FRandRange(0.f, 5.f); M.Ball.Vel = FVector(FMath::Cos(Av) * Bs, FMath::Sin(Av) * Bs, 0.f); M.Ball.Owner = -1; M.Ball.LastTouch = Th[1]; M.Ball.LastTeam = 1; M.Ball.LastKind = 17; ++M.KickN;
				const int32 Kn = M.KickN; bool bS = false, bEnd = false, bMine = false; const float D0 = FVector2D::Distance(A.Pos, Bp), D1 = FVector2D::Distance(M.P[Th[0]].Pos, Bp);
				for (int32 k = 0; k < 360 && !bEnd; ++k)
				{
					FPFPadInput In; In.bShootPressed = k == 12; In.bShootHeld = k >= 12 && k < 30; In.bShootReleased = k == 30; M.Tick(Dt, In);
					if (!bS && A.Act == EPFAct::Slide) { bS = true; ++Slide; SlD += FVector2D::Distance(A.Pos, V2(M.Ball.Pos)); }
					if (M.KickN != Kn) { bEnd = true; bMine = M.Ball.LastTouch == Att || (M.Ball.LastKind == 17 && A.Act == EPFAct::Clip); if (bMine) { if (bS) ++SlideGot; else ++Shot; } else ++Their; }
					else if (M.Ball.Owner >= 0 && M.Ball.Owner != Att) { bEnd = true; ++Their; } else if (M.Ball.Owner == Att && k > 60) { bEnd = true; ++Ours; }
				}
				++N; if (!bEnd) ++None; { const int32 q = D0 < D1 - 0.2f ? 0 : D0 > D1 + 0.2f ? 2 : 1; ++Rn[q]; Rw[q] += bMine; }
				if (n < 12) UE_LOG(LogPF, Display, TEXT("PF24 gr sc %d n %d: his start %.1f m, theirs %.1f m | last touch %d kind %d (he %d, they %d) owner %d, his clip %s act %d"), Sc, n, D0, D1, M.Ball.LastTouch, M.Ball.LastKind, Att, Th[0], M.Ball.Owner, *A.Clip.ToString(), int32(A.Act));
			}
			UE_LOG(LogPF, Display, TEXT("PF24 ground, B at a loose ball %.1f m off: %d balls, struck first time %d, his %d, theirs %d, nobody's %d; slides %d (the ball %.1f m off as he went down), got it with the slide %d | he struck it: nearer than theirs %d of %d, level %d of %d, further %d of %d"), Gap[Sc], N, Shot, Ours, Their, None, Slide, Slide ? SlD / Slide : 0.f, SlideGot, Rw[0], Rn[0], Rw[1], Rn[1], Rw[2], Rn[2]);
		}
	}

	// ------------------------------------------------------------------------------------------------ on the chest and volley it
	if (Want(TEXT("chest")))
	{
		for (int32 Sc = 0; Sc < 4; ++Sc)
		{
			static const TCHAR* Cn[4] = { TEXT("room round him, chest high"), TEXT("room, at any height from hip to head"), TEXT("a man on him, chest high"), TEXT("room, chest high, the stick at a post") };
			int32 N = 0, Ch = 0, ChV = 0, Vol = 0, Bic = 0, Head = 0, Shot = 0, No = 0, Goal = 0;
			for (int32 n = 0; n < 120; ++n)
			{
				FPFMatch& M = NewMatch(91000 + n * 5 + Sc * 17, n % 16, true); int32 Gk; Kinds(M, Gk); TArray<int32> Us, Th; for (const FPFPlayer& Q : M.P) if (!Q.bKeeper) (Q.Team == 0 ? Us : Th).Add(Q.Index);
				FRandomStream R(3100 + n * 7 + Sc); const int32 Ad = M.AttackDir(0), Att = Us.Last(); const FVector2D Gc = M.GoalCentre(0, true); FPFPlayer& A = M.P[Att]; M.Human = Att;
				for (FPFPlayer& Q : M.P) if (!Q.bKeeper && Q.Index != Att && Q.Index != Us[0] && Q.Index != Th[0] && Q.Index != Th[1]) { Q.Pos = FVector2D(-Ad * 20.f + (Q.Index % 11) * 2.f, Q.Team ? 25.f : -25.f); Q.bSentOff = true; }
				A.Pos = FVector2D(Gc.X - Ad * R.FRandRange(11.f, 20.f), R.FRandRange(-9.f, 9.f)); A.Facing = SafeN(Gc - A.Pos); M.P[Th[0]].Pos = A.Pos + (Sc == 2 ? FVector2D(Ad * 1.f, 0.4f) : FVector2D(-Ad * 12.f, 9.f)); M.P[Th[1]].Pos = A.Pos + FVector2D(-Ad * 14.f, -8.f);
				const FVector2D From = A.Pos + FVector2D(-Ad * R.FRandRange(-2.f, 22.f), (n & 1 ? 1.f : -1.f) * R.FRandRange(14.f, 24.f)); M.P[Us[0]].Pos = From; M.P[Us[0]].NoTouch = 1.f;
				M.Ball.Pos = FVector(From.X, From.Y, 0.15f); M.Ball.Vel = Launch(M.Ball.Pos, A.Pos, Sc == 1 ? R.FRandRange(0.7f, 2.1f) : R.FRandRange(1.2f, 1.5f), FMath::Clamp((float)FVector2D::Distance(From, A.Pos) / 16.f, 1.f, 1.8f)); M.Ball.LastTouch = Us[0]; M.Ball.LastTeam = 0; M.Ball.LastKind = int32(EPFKick::Lob); M.P[Us[0]].KickTarget = Att; ++M.KickN;
				const int32 C0 = M.HandsOffN[3], Kn = M.KickN, G0 = M.Score[0]; int32 Press = -1, k = 0; bool bCh = false, bDone = false;
				for (float T = 0.f; T < 5.f; T += Dt, ++k)
				{
					FPFPadInput In; if (Press < 0 && FVector2D::Distance(V2(M.Ball.Pos), A.Pos) < 8.f) Press = k;
					if (Press >= 0) { const int32 q = k - Press; In.bShootPressed = q == 0; In.bShootHeld = q < 22; In.bShootReleased = q == 22; if (Sc == 3) In.Move = Stick(M, FVector2D(Ad, n % 3 ? 1.f : -1.f)); }
					M.Tick(Dt, In); bCh |= M.HandsOffN[3] > C0 || A.Clip == TEXT("chest");
					if (bCh && !bDone && k % 6 == 0 && (n == 1 || n == 5 || n == 39) && FParse::Param(FCommandLine::Get(), TEXT("pfchestlog"))) UE_LOG(LogPF, Display, TEXT("PF24 ct sc %d n %d t %.2f: man vel %.1f %.1f act %d clip %s strike %d notouch %.2f pre %d | ball rel %.2f %.2f z %.2f vel %.1f %.1f %.1f owner %d kind %d human %d opp %.1f"), Sc, n, T, A.Vel.X * Ad, A.Vel.Y, int32(A.Act), *A.Clip.ToString(), A.Strike, A.NoTouch, M.bPreShot, (M.Ball.Pos.X - A.Pos.X) * Ad, M.Ball.Pos.Y - A.Pos.Y, M.Ball.Pos.Z, M.Ball.Vel.X * Ad, M.Ball.Vel.Y, M.Ball.Vel.Z, M.Ball.Owner, M.Ball.LastKind, M.Human == Att, FVector2D::Distance(M.P[Th[0]].Pos, A.Pos));
					if (!bDone && M.KickN != Kn) { bDone = true; const FName Cl = A.Clip; if (M.Ball.LastTouch != Att) No++; else if (bCh) { Ch++; UE_LOG(LogPF, Display, TEXT("PF24 chest strike: clip %s, ball %.2f high, kind %d, %.1f m/s, %.1f m from him"), *Cl.ToString(), M.Ball.Pos.Z, M.Ball.LastKind, M.Ball.Vel.Size(), FVector2D::Distance(A.Pos, V2(M.Ball.Pos))); ChV += Cl == TEXT("volley") || Cl == TEXT("bicycle"); } else if (Cl == TEXT("bicycle")) Bic++; else if (Cl == TEXT("volley")) Vol++; else if (M.Ball.LastKind == int32(EPFKick::Header)) Head++; else Shot++; }
					if (M.Score[0] > G0) { Goal++; break; } if (M.Phase != EPFPhase::Play) break;
				}
				++N; if (!bDone) { No++; UE_LOG(LogPF, Display, TEXT("PF24 chest nothing: scene %d, chest %d, owner %d, last touch %d kind %d, his clip %s, %.1f from goal"), n, bCh, M.Ball.Owner, M.Ball.LastTouch, M.Ball.LastKind, *A.Clip.ToString(), FVector2D::Distance(A.Pos, Gc)); }
			}
			UE_LOG(LogPF, Display, TEXT("PF24 chest, %s: %d balls with B: on the chest and struck %d (as a volley %d), overhead %d, volley %d, header %d, shot %d, nothing %d; goals %d"), Cn[Sc], N, Ch, ChV, Bic, Vol, Head, Shot, No, Goal);
		}
	}

	// ------------------------------------------------------------------------------------------------ loose balls
	if (Want(TEXT("loose")))
	{
		static const TCHAR* Sn[6] = { TEXT("off the keeper"), TEXT("a tackle on the ground"), TEXT("a block"), TEXT("a clearance coming down"), TEXT("a cross headed out"), TEXT("off the post") };
		for (int32 Press = 0; Press < 3; ++Press)
		{
			int32 NearN = 0; double DhSum = 0, DnSum = 0; int32 AllN = 0, AllRight = 0, AllSw = 0, AllLate = 0, Strikes = 0, OursAll = 0; FString Row; int32 By[12] = { 0 }, ChestN = 0, GlT = 0, GlN = 0;
			for (int32 Sc = 0; Sc < 6; ++Sc)
			{
				int32 N = 0, RightN = 0, Sw = 0, Late = 0, Ours = 0;
				for (int32 n = 0; n < 60; ++n)
				{
					FPFMatch& M = NewMatch(61000 + n * 3 + Sc * 71, n % 16, true);
					FRandomStream R(1100 + n * 7 + Sc * 3); const int32 Ad = M.AttackDir(0); int32 Gk; Kinds(M, Gk);
					TArray<int32> Us, Them; for (const FPFPlayer& Q : M.P) if (!Q.bKeeper && !Q.bSentOff) (Q.Team == 0 ? Us : Them).Add(Q.Index);
					const bool bBox = Sc == 0 || Sc == 4 || Sc == 5; const FVector2D Mid = bBox ? FVector2D(Ad * (HalfLen - 11.f), 0.f) : FVector2D(R.FRandRange(-25.f, 25.f), R.FRandRange(-18.f, 18.f));
					// a crowd round the place it happens
					for (int32 i = 0; i < 5; ++i) { FPFPlayer& U = M.P[Us[Us.Num() - 1 - i]]; U.Pos = Mid + FVector2D(R.FRandRange(-9.f, 9.f), R.FRandRange(-11.f, 11.f)); U.Pos.X = FMath::Clamp((float)U.Pos.X, -HalfLen + 4.f, HalfLen - 4.f); FPFPlayer& O = M.P[Them[i]]; O.Pos = U.Pos + Rot(FVector2D(R.FRandRange(2.2f, 5.f), 0.f), R.FRandRange(0.f, 360.f)); O.Pos.X = FMath::Clamp((float)O.Pos.X, -HalfLen + 4.f, HalfLen - 4.f); }
					const int32 Opp = Them[0]; M.Human = Us[R.RandRange(0, Us.Num() - 1)];
					const FVector2D Aim = Mid + FVector2D(R.FRandRange(-6.f, 6.f), R.FRandRange(-8.f, 8.f));
					if (Sc == 0) { M.Ball.Pos = FVector(Ad * 51.f, R.FRandRange(-2.5f, 2.5f), 0.8f); M.Ball.Vel = Launch(M.Ball.Pos, Aim, 0.12f, R.FRandRange(0.7f, 1.1f)); M.Ball.LastTouch = Gk; M.Ball.LastTeam = 1; M.Ball.LastKind = 18; M.P[Gk].NoTouch = 1.f; }
					else if (Sc == 1) { M.Ball.Pos = FVector(M.P[Opp].Pos.X, M.P[Opp].Pos.Y, 0.11f); M.Ball.Vel = FVector(Rot(FVector2D(R.FRandRange(4.f, 9.f), 0.f), R.FRandRange(0.f, 360.f)), 0.4f); M.Ball.LastTouch = Opp; M.Ball.LastTeam = 1; M.Ball.LastKind = 16; M.P[Opp].NoTouch = 0.5f; }
					else if (Sc == 2) { M.Ball.Pos = FVector(Mid.X, Mid.Y, 0.6f); M.Ball.Vel = FVector(Rot(FVector2D(R.FRandRange(5.f, 11.f), 0.f), R.FRandRange(0.f, 360.f)), R.FRandRange(1.f, 7.f)); M.Ball.LastTouch = Opp; M.Ball.LastTeam = 1; M.Ball.LastKind = 17; }
					else if (Sc == 3) { const FVector2D F = Aim - FVector2D(Ad * -28.f, 6.f); M.Ball.Pos = FVector(FMath::Clamp((float)F.X, -50.f, 50.f), FMath::Clamp((float)F.Y, -32.f, 32.f), 0.3f); M.Ball.Vel = Launch(M.Ball.Pos, Aim, 1.6f, 2.2f); M.Ball.LastTouch = Opp; M.Ball.LastTeam = 1; M.Ball.LastKind = int32(EPFKick::Clear); }
					else if (Sc == 4) { M.Ball.Pos = FVector(Ad * 45.f, R.FRandRange(-4.f, 4.f), 2.1f); M.Ball.Vel = Launch(M.Ball.Pos, Aim, R.FRandRange(0.6f, 1.6f), 1.2f); M.Ball.LastTouch = Opp; M.Ball.LastTeam = 1; M.Ball.LastKind = int32(EPFKick::Header); M.P[Opp].NoTouch = 1.f; }
					else { const int32 Sh = Us[2]; M.Ball.Pos = FVector(Ad * 52.f, 3.66f, 1.4f); M.Ball.Vel = Launch(M.Ball.Pos, Aim, R.FRandRange(0.15f, 1.3f), 0.8f); M.Ball.LastTouch = Sh; M.Ball.LastTeam = 0; M.Ball.LastKind = 18; }
					++M.KickN; M.Ball.Owner = -1; M.LooseEv = -2;
					FPFPadInput In0; M.Tick(Dt, In0); M.Tick(Dt, In0);
					// the best placed man now, by the match's own reckoning
					float Bt = 99.f, Ht = 99.f; int32 Bi = -1; for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && !Q.bKeeper && !Q.bSentOff && Q.Index != M.Ball.LastTouch) { FVector2D At; float T = 99.f; M.InterceptFor(Q, At, T, 0.1f, 2.2f); if (Q.Index == M.Human) Ht = T; if (T < Bt) { Bt = T; Bi = Q.Index; } }
					if (Bi < 0 || Bt > 4.f) continue;
					// of those who can be there as soon: is ours the nearest to where it comes?
					{ float Dn = 99.f, Dh = 99.f; for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && !Q.bKeeper && !Q.bSentOff && Q.Index != M.Ball.LastTouch) { FVector2D At; float Tq = 99.f; M.InterceptFor(Q, At, Tq, 0.1f, 2.2f); if (Tq > Bt + 0.2f) continue; const float Dq = FVector2D::Distance(Q.Pos, At); Dn = FMath::Min(Dn, Dq); if (Q.Index == M.Human) Dh = Dq; } NearN += Dh <= Dn + 1.5f; DhSum += FMath::Min(Dh, 20.f); DnSum += Dn; }
					++N; RightN += Ht <= Bt + 0.2f;
					int32 H0 = M.Human, Kn0 = M.KickN, Own = -1; bool bArm = false; const int32 Dk = M.HandsOffN[3]; int32 PrK = -1, k = 0;
					for (float T = 0.f; T < 5.f; T += Dt, ++k)
					{
						FPFPadInput In;
						if (Press && M.Ball.Owner < 0)
						{
							FVector2D At; float Tm = 99.f; M.InterceptFor(M.P[M.Human], At, Tm, 0.f, 2.2f);
							if (PrK < 0 && Tm < 0.55f) { PrK = k; bArm = true; }
							if (PrK >= 0) { const int32 q = k - PrK; In.bShootPressed = q == 0; In.bShootHeld = q < 16; In.bShootReleased = q == 16; if (Press == 2) In.Move = Stick(M, FVector2D(Ad, n % 2 ? 1.f : -1.f)); }
						}
						M.Tick(Dt, In);
						if (T > 0.5f && M.Ball.Owner < 0) { const FPFPlayer& Hh = M.P[M.Human]; ++GlT; float Nm = 99.f; for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && Q.Index != M.Human && !Q.bKeeper && !Q.bSentOff) Nm = FMath::Min(Nm, (float)FVector2D::Distance(Q.Pos, Hh.Pos)); GlN += Nm < 1.6f; }
						if (M.Human != H0) { H0 = M.Human; if (M.Ball.Owner < 0) { ++Sw; } else if (M.Ball.Owner != M.Human) ++Late; }
						if (M.KickN != Kn0)
						{
							Kn0 = M.KickN; const int32 Lt = M.Ball.LastTouch;
							if (M.P.IsValidIndex(Lt) && M.P[Lt].Team == 0 && !M.P[Lt].bKeeper) { if (M.Ball.LastKind != 0) ++Strikes;   /* 0: it came off his body */ const FName Cl = M.P[Lt].Clip; if (!Press && M.Ball.LastKind != 0) UE_LOG(LogPF, Display, TEXT("PF24 struck with no button: ball %d of kind %d, what it was %d, clip %s, controlled %d, struck by %d, %.2f s after"), n, Sc, M.Ball.LastKind, *Cl.ToString(), M.Human, Lt, T); By[Cl == TEXT("bicycle") ? 1 : Cl == TEXT("volley") ? 2 : Cl == TEXT("header_dive") ? 4 : M.Ball.LastKind == int32(EPFKick::Header) ? 3 : M.Ball.LastKind == int32(EPFKick::Shot) ? 5 : M.Ball.LastKind == 0 ? 7 : 6]++; if (Own < 0) Own = 0; }
							else if (Own < 0) Own = 1;
							break;
						}
						if (M.Ball.Owner >= 0) { Own = M.P[M.Ball.Owner].Team; break; }
						if (M.Phase != EPFPhase::Play) break;
					}
					(void)bArm; ChestN += M.HandsOffN[3] - Dk; Ours += Own == 0;
				}
				AllN += N; AllRight += RightN; AllSw += Sw; AllLate += Late; OursAll += Ours;
				Row += FString::Printf(TEXT(" | %s: right man %d of %d, %.2f switches, ours %d"), Sn[Sc], RightN, N, float(Sw) / FMath::Max(1, N), Ours);
			}
			UE_LOG(LogPF, Display, TEXT("PF24 loose balls, crowding: a team-mate within 1.6 m of the controlled man %.1f%% of the time the ball was loose"), 100.f * GlN / FMath::Max(1, GlT));
			UE_LOG(LogPF, Display, TEXT("PF24 loose balls, %s: the best placed man had control at once %d of %d (%.0f%%); control changed %.2f times a ball before somebody had it; ours %d; the man who has control stood %.1f m from where it comes (the nearest of those who can be there %.1f), nearest or level %d of %d; struck by our side %d times (overhead %d, volley %d, header %d, diving header %d, shot %d, pass %d), taken on the chest %d%s"),
				Press == 2 ? TEXT("B pressed, the stick at a far corner") : Press ? TEXT("B pressed as it comes") : TEXT("no button"), AllRight, AllN, 100.f * AllRight / FMath::Max(1, AllN), float(AllSw) / FMath::Max(1, AllN), OursAll, DhSum / FMath::Max(1, AllN), DnSum / FMath::Max(1, AllN), NearN, AllN, Strikes, By[1], By[2], By[3], By[4], By[5], By[6], ChestN, *Row);
		}
	}
	return 0;
}
