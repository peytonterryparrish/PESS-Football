// COUPE 98 v0.28 - FEEL (owner: "is it speed? Is it how we move? Is it the overall gameplay? Is it the directional movement?"). What the pad's
// man does with a stick or a button is measured here on its own (-pffeeltest=all), a whole match is counted by Life28 (in -pfsimtest), and the
// parts that could change it are bits of FPFMatch::Feel28 the pause menu's FEEL row puts on, so each can be felt in the same match.
#include "PFFeel28.h"
#include "PFFlow.h"
#include "PFWorld.h"
#include "PFCore.h"

uint32 FPFMatch::Feel28 = 0;

namespace PFFeelPick
{
	const FPFFeelPick& Get(int32 i)
	{
		static const FPFFeelPick P[Num] = {
			{ TEXT("NEW"),           FPFMatch::F_Quick | FPFMatch::F_Snap | FPFMatch::F_Sure, TEXT("AS THIS VERSION PLAYS") },
			{ TEXT("AS IN 0.27"),    0u,                                   TEXT("AS THE LAST VERSION PLAYED") },
			{ TEXT("QUICK FEET"),    FPFMatch::F_Quick,                    TEXT("HE STARTS AND STOPS SOONER") },
			{ TEXT("CURVED RUNS"),   FPFMatch::F_Flow,                     TEXT("HE BENDS INTO A TURN AND KEEPS HIS PACE") },
			{ TEXT("FAST KICKS"),    FPFMatch::F_Snap,                     TEXT("THE BALL LEAVES AS YOU PRESS") },
			{ TEXT("HARD PASSES"),   FPFMatch::F_Zip,                      TEXT("YOUR PASSES ARE HIT HARDER") },
			{ TEXT("MORE ROOM"),     FPFMatch::F_Room,                     TEXT("THEY STAND OFF WHILE YOU TURN") },
			{ TEXT("STRONG DRIBBLE"), FPFMatch::F_Hold,                    TEXT("HARDER TO TAKE THE BALL OFF YOU") },
			{ TEXT("SURE PASSES"),   FPFMatch::F_Sure,                     TEXT("FEWER OF YOUR PASSES ARE CUT OUT") },
			{ TEXT("ALL OF THEM"),   127u,                                 TEXT("EVERY CHANGE AT ONCE") },
		};
		return P[FMath::Clamp(i, 0, Num - 1)];
	}
}

uint32 FPFMatch::FeelBits(const FString& Names)
{
	static const TCHAR* N[7] = { TEXT("quick"), TEXT("flow"), TEXT("snap"), TEXT("zip"), TEXT("room"), TEXT("hold"), TEXT("sure") };
	uint32 B = 0; TArray<FString> L; Names.ParseIntoArray(L, TEXT(","));
	for (const FString& S : L) { if (S == TEXT("all")) B |= 127u; for (int32 i = 0; i < 7; ++i) if (S == N[i]) B |= 1u << i; }
	return B;
}

// ------------------------------------------------------------------------------------------------ a match, counted (once per 1/60 s of real time)
void FPFMatch::Life28(FLife28& L)
{
	constexpr double Dt = 1.0 / 60.0; L.Real += Dt; L.Now += Dt;
	if (OpeningNow()) L.Opening += Dt; else L.Ph[FMath::Clamp(int32(Phase), 0, 7)] += Dt;
	const int32 Me = Setup.Away.bHuman && !Setup.Home.bHuman ? 1 : 0;
	if (bFinished)
	{
		L.Passes += PT_Passes; L.PassOK += PT_PassOK; L.Tackled += PT_PadTackled; L.Nicked += PT_PadNicked; L.Beat += PT_PadBeat;
		L.ShotsMe += Shots[Me]; L.ShotsTh += Shots[1 - Me]; L.GoalsMe += Score[Me]; L.GoalsTh += Score[1 - Me]; L.PrevOwner = L.PrevTeam = L.PrevHuman = -1; L.bIn = false; L.GapT = 0;
		return;
	}
	if (Phase != EPFPhase::Play) { L.PrevOwner = -1; L.bIn = false; L.GapT = 0; return; }
	const int32 O = Ball.Owner, T = P.IsValidIndex(O) ? P[O].Team : -1;
	(T < 0 ? L.Loose : T == Me ? L.Mine : L.Theirs) += Dt;
	if (T >= 0) { if (L.PrevTeam >= 0 && L.PrevTeam != T) L.Turn++; L.PrevTeam = T; }
	{ const float B = Ball.Pos.X * AttackDir(Me); if (T == Me && B > 17.5f) L.Third += Dt; if (T == Me && B > 36.f && FMath::Abs(Ball.Pos.Y) < 20.2f) L.Box += Dt; }
	if (Setup.bWatchOnly || !P.IsValidIndex(Human)) return;
	if (L.PrevHuman >= 0 && L.PrevHuman != Human) L.Switches++;
	L.PrevHuman = Human;
	const bool bMe = O == Human;
	if (bMe)
	{
		if (!L.bIn)
		{
			L.bIn = true; L.Spells++; float Nr = 99.f; for (const FPFPlayer& Q : P) if (Q.Team != Me && !Q.bSentOff) Nr = FMath::Min(Nr, (float)FVector2D::Distance(Q.Pos, P[Human].Pos));
			L.RoomIn += Nr; if (Nr < 3.f) L.Pressed++;
			if (L.GapT > 0) { L.Gaps++; L.GapSum += L.GapT; if (L.GapT > 6.) L.LongGaps++; } L.Now = 0;
		}
		L.OnMe += Dt;
	}
	else if (L.bIn)
	{
		L.bIn = false; L.SpellT += L.Now; if (L.Now < 0.6) L.Short++;
		(Ball.LastTeam == Me && O < 0 ? L.Kicked : T == Me ? L.Kicked : L.Lost)++; L.GapT = 0;
	}
	if (!bMe) L.GapT += Dt;
}

void FPFMatch::LifeReport28(const FLife28& L, int32 N)
{
	const double K = FMath::Max(1, N), Pl = L.Ph[int32(EPFPhase::Play)], Dd = L.Real - Pl;
	UE_LOG(LogPF, Display, TEXT("PF28 a match lasts %.1f real minutes: open play %.1f, the rest %.1f (%.0f%%): walk-out %.0f s, kick-offs %.0f s, goals %.0f s, balls out %.0f s, restarts %.0f s, half time %.0f s, full time %.0f s"),
		L.Real / K / 60., Pl / K / 60., Dd / K / 60., 100. * Dd / FMath::Max(1., L.Real), L.Opening / K, L.Ph[0] / K, L.Ph[2] / K, L.Ph[6] / K, L.Ph[3] / K, L.Ph[4] / K, L.Ph[5] / K);
	UE_LOG(LogPF, Display, TEXT("PF28 open play: the pad's side has it %.0f%%, the others %.0f%%, loose or on its way %.0f%%; it changes sides %.0f times a match (every %.1f s); the pad's side in the last third %.0f s, in the box %.1f s a match"),
		100. * L.Mine / Pl, 100. * L.Theirs / Pl, 100. * L.Loose / Pl, L.Turn / K, Pl / FMath::Max<double>(1., L.Turn), L.Third / K, L.Box / K);
	if (L.Spells) UE_LOG(LogPF, Display, TEXT("PF28 the pad's man: on the ball %.0f%% of open play, %.0f spells a match of %.2f s, %.0f%% under 0.6 s; %.1f m of room as he gets it, an opponent within 3 m %.0f%%; ends in his kick %.0f%%, lost %.0f%%; %.1f s between spells (%.0f%% over 6 s); man changed %.0f times"),
		100. * L.OnMe / Pl, L.Spells / K, L.SpellT / FMath::Max<double>(1., L.Kicked + L.Lost), 100. * L.Short / FMath::Max<double>(1., L.Spells), L.RoomIn / L.Spells, 100. * L.Pressed / L.Spells, 100. * L.Kicked / FMath::Max<double>(1., L.Kicked + L.Lost), 100. * L.Lost / FMath::Max<double>(1., L.Kicked + L.Lost),
		L.GapSum / FMath::Max<double>(1., L.Gaps), 100. * L.LongGaps / FMath::Max<double>(1., L.Gaps), L.Switches / K);
	UE_LOG(LogPF, Display, TEXT("PF28 the pad's side a match: passes %.1f (%.0f%% reach a man), tackled off it %.1f, nicked %.1f, men beaten %.1f; shots %.1f - %.1f, goals %.2f - %.2f; feel %u"),
		L.Passes / K, 100. * L.PassOK / FMath::Max<double>(1., L.Passes), L.Tackled / K, L.Nicked / K, L.Beat / K, L.ShotsMe / K, L.ShotsTh / K, L.GoalsMe / K, L.GoalsTh / K, Feel28);
}

// ------------------------------------------------------------------------------------------------ stick and buttons, timed: real milliseconds at 60 pictures a second
void FPFMatch::FeelTest28(const FString& Which)
{
	const TArray<FPFClub>& C = PFWorld::Nations(); if (C.Num() < 2) return;
	constexpr float Dt = 1.f / 60.f; GameSpeed = NormalSpeed;
	TUniquePtr<FPFMatch> Mp = MakeUnique<FPFMatch>(); FPFMatch& M = *Mp;
	{ FPFMatchSetup S; S.Seed = 77; S.Home = PFWorld::NationTeam(C[0]); S.Away = PFWorld::NationTeam(C[1]); PFWorld::DressTeams(S, C[0].Kits, C[1].Kits); S.Home.bHuman = true; S.bWatchOnly = false; S.HalfSeconds = 900.f; S.StadiumSlug = C[0].Stadium; M.Init(S); }
	FPFPadInput In; for (int32 f = 0; f < 3000 && M.Phase != EPFPhase::Play; ++f) { In = FPFPadInput(); In.bPass = f % 30 == 0; M.Tick(Dt, In); }
	const TArray<FPFPlayer> P0 = M.P;
	int32 Me = -1, Mate = -1; for (const FPFPlayer& Q : P0) if (Q.Team == 0 && !Q.bKeeper) { if (Me < 0 && Q.Setup.Role == EPFRole::MID) Me = Q.Index; else Mate = Q.Index; }
	auto Set = [&](int32 R, bool bBall, FVector2D Vel)
	{
		M.P = P0; M.Phase = EPFPhase::Play; M.PhaseT = 5.f; M.HalfT = 60.f; M.Half = 1; M.HitStop = 0.f; M.Accum = 0.f; M.Ball = FPFBall(); M.BufPass = M.BufLob = M.BufThrough = M.BufShoot = 0.f; M.bPassCharging = false; M.bPreShot = M.bPreShotHeld = false; M.bKeeperHands = false;
		M.BP_PlanActT = -1.f; M.bStrikeDefer = false; M.StrikeDeferBy = -1; M.PadShotQ = -1.f; M.PadBeats = -1; M.PendPassCharge = -1.f; M.AntT = 99.f; M.BP_PlanCool = 0.f; M.PathPos.Reset();
		int32 k = 0;
		for (FPFPlayer& Q : M.P) { Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0; Q.Strike = 0; Q.bCharging = false; Q.Vel = FVector2D::ZeroVector; Q.Pos = Q.bKeeper ? FVector2D(-M.AttackDir(Q.Team) * 50.f, 0.f) : FVector2D(-45.f + (k++) * 4.4f, Q.Team ? 32.f : 29.f); }
		FPFPlayer& H = M.P[Me]; for (int32 i = 0; i < 1; ++i) { FPFStats& S = H.Setup.Stats; S.Pace = S.Accel = S.Agility = S.Control = S.Passing = S.Shooting = S.Reactions = R; } H.A = PFAbility(H.Setup.Stats, false);
		H.Pos = FVector2D(-10.f, 0.f); H.Vel = Vel; H.Facing = Vel.IsNearlyZero() ? FVector2D(1, 0) : Vel.GetSafeNormal(); H.DribbleDir = H.Facing; M.P[Mate].Pos = FVector2D(4.f, 0.f);
		M.Human = Me; M.Ball.Pos = bBall ? FVector(H.Pos + H.Facing * 0.3f, 0.11f) : FVector(-40.f, -30.f, 0.11f); if (bBall) { M.Ball.Owner = Me; M.Ball.LastTouch = Me; M.Ball.LastTeam = 0; }
		else { M.Ball.Owner = -1; M.Ball.LastTeam = 1; M.Ball.LastTouch = 15; }
	};
	auto Stick = [&](FVector2D W) { return M.Proj.DirToScreen(W).GetSafeNormal(); };
	auto Ms = [](int32 F) { return F < 0 ? -1 : FMath::RoundToInt(F * 1000.f / 60.f); };
	for (int32 R : { 62, 76, 92 }) for (int32 B = 0; B < 2; ++B)
	{
		// from standing; let go; a quarter turn; right back
		int32 F1 = -1, F5 = -1, F9 = -1; float Top = 0.f; Set(R, B != 0, FVector2D::ZeroVector); for (int32 f = 0; f < 150; ++f) { In = FPFPadInput(); In.Move = Stick(FVector2D(1, 0)); M.Tick(Dt, In); Top = FMath::Max(Top, (float)M.P[Me].Vel.Size()); }
		Set(R, B != 0, FVector2D::ZeroVector); for (int32 f = 1; f < 150; ++f) { In = FPFPadInput(); In.Move = Stick(FVector2D(1, 0)); M.Tick(Dt, In); const float V = M.P[Me].Vel.Size(); if (F1 < 0 && V > 0.2f) F1 = f; if (F5 < 0 && V > Top * 0.5f) F5 = f; if (F9 < 0 && V > Top * 0.9f) F9 = f; }
		int32 St = -1; float Sd = 0.f; Set(R, B != 0, FVector2D(Top, 0)); { const float X0 = M.P[Me].Pos.X; for (int32 f = 1; f < 90 && St < 0; ++f) { In = FPFPadInput(); M.Tick(Dt, In); if (M.P[Me].Vel.Size() < 0.2f) { St = f; Sd = M.P[Me].Pos.X - X0; } } }
		int32 Q1[2] = { -1, -1 }, Q2[2] = { -1, -1 }; float Lo[2] = { 99.f, 99.f };
		for (int32 w = 0; w < 2; ++w)
		{
			const FVector2D To = w ? FVector2D(-1, 0) : FVector2D(0, -1); Set(R, B != 0, FVector2D(Top, 0)); for (int32 f = 0; f < 6; ++f) { In = FPFPadInput(); In.Move = Stick(FVector2D(1, 0)); M.Tick(Dt, In); }
			for (int32 f = 1; f < 120; ++f) { In = FPFPadInput(); In.Move = Stick(To); M.Tick(Dt, In); const FVector2D V = M.P[Me].Vel; const float Al = FVector2D::DotProduct(V.GetSafeNormal(), To); Lo[w] = FMath::Min(Lo[w], (float)V.Size()); if (Q1[w] < 0 && Al > 0.966f) Q1[w] = f; if (Q2[w] < 0 && Al > 0.966f && V.Size() > Top * 0.9f) Q2[w] = f; }
		}
		UE_LOG(LogPF, Display, TEXT("PF28 feel, rated %d%s: top %.1f m/s (%.1f a real second); moves after %d ms, half speed %d, nine tenths %d; let go: stopped %d ms, %.1f m on; quarter turn: on the new line %d ms, slowest %.0f%%, full pace again %d; right back: %d ms, slowest %.0f%%, full pace %d"),
			R, B ? TEXT(" with the ball") : TEXT(""), Top, Top * GameSpeed, Ms(F1), Ms(F5), Ms(F9), Ms(St), Sd, Ms(Q1[0]), 100.f * Lo[0] / Top, Ms(Q2[0]), Ms(Q1[1]), 100.f * Lo[1] / Top, Ms(Q2[1]));
	}
	// buttons: from the press (a tap: down two pictures) to the ball leaving
	for (int32 K = 0; K < 5; ++K)
	{
		static const TCHAR* Nm[5] = { TEXT("a tapped pass"), TEXT("a pass held 0.2 s"), TEXT("a tapped shot"), TEXT("a shot held 0.25 s"), TEXT("a tapped cross") };
		FString Out; for (int32 Run = 0; Run < 2; ++Run)
		{
			Set(76, true, Run != 0 ? FVector2D(6, 0) : FVector2D::ZeroVector); if (K == 2 || K == 3) { M.P[Me].Pos.X = 34.f * M.AttackDir(0); M.P[Me].Facing = FVector2D(M.AttackDir(0), 0); M.P[Me].Vel = M.P[Me].Facing * (Run ? 6.f : 0.f); M.Ball.Pos = FVector(M.P[Me].Pos + M.P[Me].Facing * 0.3f, 0.11f); }
			const int32 Hold = K == 1 ? 12 : K == 3 ? 15 : 2; int32 Off = -1;
			for (int32 f = 0; f < 90 && Off < 0; ++f)
			{
				In = FPFPadInput(); In.Move = Run ? Stick(M.P[Me].Facing) : FVector2D::ZeroVector; const bool bD = f < Hold;
				if (K < 2) { In.bPass = f == 0; In.bPassHeld = bD; } else if (K < 4) { In.bShootPressed = f == 0; In.bShootHeld = bD; In.bShootReleased = f == Hold; } else { In.bLob = f == 0; In.bLobHeld = bD; }
				M.Tick(Dt, In); if (M.Ball.Owner != Me && M.Ball.Vel.Size() > 4.f) Off = f + 1;
			}
			Out += FString::Printf(TEXT("%s %d ms after the press, %d after the release"), Run ? TEXT("; running") : TEXT("standing"), Ms(Off), Ms(Off - Hold));
		}
		UE_LOG(LogPF, Display, TEXT("PF28 feel, %s: %s"), Nm[K], *Out);
	}
	UE_LOG(LogPF, Display, TEXT("PF28 feel done: game speed %.3f, feel %u"), GameSpeed, Feel28);
}
