// Proper Football v0.23.1 - a loose ball has one man (switch loose24, -pfnoloose24: as v0.23.0).
//
// Owner (2026-12-13): the moment a ball comes loose, on the ground or in the air, the best placed man is already the controlled one.
// Nothing switches by itself until somebody has the ball; LB by hand still does. A press of A, B, X or Y then challenges for it: a
// volley, an overhead kick, a header, or chest it and volley. Nothing on the player's side strikes a ball without a press.
//
//   LooseControl24  each touch that leaves the ball loose (a kick, a save, a block, a tackle, the post) is looked at once, at that moment:
//                   our man who can be at it first has control, and keeps it until somebody has the ball or touches it again
//                 (switch loosenear24, v0.23.2: of the men who can all be there, the nearest to where it comes down)
//   GoFor24         (switch gofor24, v0.23.2) with a button down for the ball the stick aims and he goes to it (PFMatch.cpp, PFBallPlay.cpp)
//   LooseReach24    the pad's man can get to it, or can challenge for it in the air: a press now waits for the ball
//   LooseReach24    (switch chase24, v0.23.3) a press for a ball on the grass too far off for a slide sends him after it
//   ChestPlan24     (switch chest24, v0.23.3) B with room round him and goal 11 to 26 m off: he meets it where it is at his chest, not his head
//   ChestSet24      B with the ball coming at his chest and room round him: he takes it on his chest and volleys it as it drops
#include "PFMatch.h"
#include "PFCore.h"
#include "PFMoves.h"
#include "Misc/CommandLine.h"

bool FPFMatch::Near24() { static const bool b = PF::Ship(TEXT("loosenear24")); return b; }
bool FPFMatch::GoFor24() { static const bool b = PF::Ship(TEXT("gofor24")); return b; }
bool FPFMatch::Loose24() { static const bool b = PF::Ship(TEXT("loose24")); return b; }

void FPFMatch::LooseControl24()
{
	if (Human < 0 || Setup.bWatchOnly || Phase != EPFPhase::Play) { LooseEv = -1; return; }
	const int64 Ev = BallEvent24();
	if (Ball.Owner >= 0) { LooseEv = -1; return; }
	if (Ev == LooseEv || PathPos.Num() < 2) return;
	const bool bAgain = LooseEv != -1 && LooseEv != -2; LooseEv = Ev;   // looked at once; bAgain: touched again before anybody had it
	const bool bKicked = KickN != LooseKick; LooseKick = KickN;
	const FPFPlayer& H = P[Human]; const int32 Team = H.Team;
	const FPFTeamSetup& TS = Team == 0 ? Setup.Home : Setup.Away; if (!TS.bHuman) return;
	const bool bReb = Ball.LastKind == 16 || Ball.LastKind == 17 || Ball.LastKind == 18;   // off a tackle, a body, a keeper
	const EPFKick Kd = bReb ? EPFKick::None : EPFKick(FMath::Clamp(Ball.LastKind, 0, 15));
	const bool bOwn = Ball.LastTeam == Team && !bReb;
	if (bOwn && Kd != EPFKick::None && Kd != EPFKick::Shot && Kd != EPFKick::Chip && P.IsValidIndex(Ball.LastTouch) && P.IsValidIndex(P[Ball.LastTouch].KickTarget)
		&& P[P[Ball.LastTouch].KickTarget].Team == Team) return;   // a pass: its man has control already
	if (bOwn && !bKicked && Ball.LastTouch == Human) return;   // his own touch (on his chest, a heavy one): it is still his
	if (Kd == EPFKick::Shot || Kd == EPFKick::Chip) return;   // a shot on its way: what comes off the keeper, the post or a body is the next touch
	if (Near24() && bOwn && (Kd == EPFKick::Header || Kd == EPFKick::Volley))   // our header or volley on its way at goal: as a shot
	{
		const FVector2D Gc = GoalCentre(Team, true); const float Dx = Gc.X - Ball.Pos.X, T = Dx / (FMath::Abs(Ball.Vel.X) > 1. ? (float)Ball.Vel.X : 1.f);
		if (T > 0.f && T < 1.6f && FMath::Abs(Ball.Pos.Y + Ball.Vel.Y * T) < 5.f) return;
	}
	float Best = 99.f, To = 99.f; int32 Who = -1; FVector2D At;
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("pflooselog")); FString Lg;
	for (const FPFPlayer& Q : P)
	{
		if (Q.bSentOff || Q.Act == EPFAct::Fall) continue;
		float T = 99.f;
		if (Q.Team != Team) { if (!Q.bKeeper) { InterceptFor(Q, At, T, Q.A.ReactSec * 0.5f, 2.2f); To = FMath::Min(To, T); } continue; }
		if (Q.bKeeper || (Q.Index == Ball.LastTouch && !bReb)) continue;
		if (!InterceptFor(Q, At, T, 0.1f, 2.2f)) continue;
		// a man busy with something (a slide, a follow-through) is on his way later
		if (Q.Act != EPFAct::None) T = FMath::Max(T, Q.ActLen - Q.ActT) + 0.1f;
		T = FMath::Max(T, Q.NoTouch);
		// v0.23.2 (Fable's first review): under a high ball five men are all there in time, and the first on the list got it. Now the one
		// nearest to where it comes down; and once he has control another touch moves it only to a man clearly better placed
		if (Near24()) T += 0.055f * FVector2D::Distance(Q.Pos + Q.Vel * 0.2f, At);
		if (Q.Index == Human) T -= Near24() && bAgain ? 0.35f : 0.12f;   // level: the one the player has
		if (bLog) Lg += FString::Printf(TEXT(" %d:%.2f%s"), Q.Index, T, Q.Index == Human ? TEXT("*") : TEXT(""));
		if (T < Best) { Best = T; Who = Q.Index; }
	}
	if (bLog) UE_LOG(LogPF, Display, TEXT("PFLOOSE %.2f touch %d kind %d, theirs %.2f, best %d %.2f |%s"), MatchClock, Ball.LastTouch, Ball.LastKind, To, Who, Best, *Lg);
	// their pass along the ground is theirs unless one of ours cuts it out
	if (!bReb && Ball.LastTeam != Team && (Kd == EPFKick::Pass || Kd == EPFKick::Through || Kd == EPFKick::Throw) && Ball.Vel.Z < 3.f && Best > To - 0.05f) return;
	if (Who < 0 || Who == Human || Best > 4.f) return;
	const float Ch = H.Charge; const bool bCh = bPassCharging && ChargeOwner == Human;
	SwitchHuman(Who); ++LooseSwN; ++HandsOffN[2]; D24[20]++;
	if (bPreShot) P[Who].Charge = Ch;          // what was pressed is pressed for the ball
	if (bCh) ChargeOwner = Who;
}

// the pad's man and a ball nobody has: where and when he can play it, if he is first to it or can go up for it with the others
bool FPFMatch::LooseReach24(const FPFPlayer& H, FVector2D& OutAt, float& OutT) const
{
	OutT = 99.f;
	if (bChestOn && H.Index == Human) { OutAt = ChestAt; OutT = ChestT; return true; }   // v0.23.3: he goes to where it is at his chest
	const bool bAsk = PadAsks() || bPassCharging;
	if (!InterceptFor(H, OutAt, OutT, 0.06f, FMath::Max(AntMaxZ(H), bAsk ? 2.25f : 0.f)) || OutT > 2.4f) return false;
	if (Ball.LastTeam == H.Team && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].KickTarget == H.Index) return true;
	const int32 k = FMath::Clamp(FMath::RoundToInt(OutT / PathDt), 0, PathPos.Num() - 1);
	const bool bAir = PathPos[k].Z > 0.5f || Ball.Pos.Z > 1.2f;
	const float Slack = bAir ? 0.5f : 0.12f;   // in the air he goes up with them; on the ground a man who is there first has it (B slides)
	for (const FPFPlayer& O : P)
	{
		if (O.Team == H.Team || O.bSentOff || O.Act == EPFAct::Fall || O.Act == EPFAct::Dive) continue;
		FVector2D A; float T = 99.f;
		InterceptFor(O, A, T, O.A.ReactSec * 0.5f, O.bKeeper ? 2.3f : bAir ? 2.2f : 1.4f);
		if (T < OutT - Slack)
		{
			// v0.23.3 (Fable's second review: B with a loose ball 5 m off slid him on the spot): one of theirs is there first. The slide is
			// for a ball it reaches; further off the press sends him after it, and is played if he gets there
			static const bool bChase = PF::Ship(TEXT("chase24"));
			if (!bChase || bAir || !(bAsk || bPress24)) return false;
			if (!bAsk && FVector2D::Distance(H.Pos, FVector2D(Ball.Pos.X + Ball.Vel.X * 0.3f, Ball.Pos.Y + Ball.Vel.Y * 0.3f)) < 2.8f) return false;
			return true;
		}
	}
	return true;
}

// v0.23.3: B down for a ball dropping to him 11 to 26 m out with room round the place: not a header from there (he went up for every
// one of them) but where it comes down to his chest, and the volley off it. Nearer goal, or with a man on him, he heads it as before
bool FPFMatch::ChestPlan24(const FPFPlayer& H, FVector2D& OutAt, float& OutT) const
{
	static const bool b = PF::Ship(TEXT("chest24"));
	if (!b || !Loose24() || !bPreShot || H.Index != Human || Ball.Owner >= 0 || PathPos.Num() < 3 || Phase != EPFPhase::Play || H.NoTouch > 0.f || H.Strike != 0) return false;
	if (!(H.Act == EPFAct::None || (H.Act == EPFAct::Clip && H.PendingKick == EPFKick::None)) || (Ball.LastTouch == H.Index && Ball.LastKind == 16)) return false;
	const FVector2D Goal = GoalCentre(H.Team, true); static const bool bLow = PF::Ship(TEXT("chestlow24")); const float Zc = bLow ? 1.20f : 1.36f;
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("pfchestlog")); float On = 99.f;
	if (bLog) for (const FPFPlayer& O : P) if (O.Team != H.Team && !O.bSentOff) On = FMath::Min(On, (float)FVector2D::Distance(O.Pos, H.Pos));
	for (int32 k = 1; k < PathPos.Num() && k * PathDt < 2.2f; ++k)
	{
		const FVector& A = PathPos[k - 1]; const FVector& B = PathPos[k];
		if (!(A.Z >= Zc && B.Z < Zc)) continue;                       // on its way down through chest height
		const float U = float((A.Z - Zc) / FMath::Max(0.001, A.Z - B.Z)), T = (k - 1 + U) * PathDt; const FVector2D At(FMath::Lerp(A.X, B.X, U), FMath::Lerp(A.Y, B.Y, U));
		const float Dg = FVector2D::Distance(At, Goal), D = FMath::Max(0.f, (float)FVector2D::Distance(At, H.Pos) - 0.3f), V = FMath::Max(1.f, RunnerSpeed(H, false));
		if (bLog) UE_LOG(LogPF, Display, TEXT("PFCHEST T %.2f, %.1f m off, %.1f from goal, ball %.1f m/s at %.1f high, nearest opponent %.1f, on %d"), T, FVector2D::Distance(At, H.Pos), Dg, (B - A).Size() / PathDt, Ball.Pos.Z, On, bChestOn);
		if (Dg < 11.f || Dg > 26.f || (B - A).Size() / PathDt > 21.f || D / V + (D > 0.3f ? 0.14f : 0.f) > T + (bChestOn ? 0.1f : 0.f)) return false;
		for (const FPFPlayer& O : P)
			if (O.Team != H.Team && !O.bSentOff && O.Act != EPFAct::Fall && FVector2D::Distance(O.Pos + O.Vel * FMath::Min(T, 0.5f), At) < (O.bKeeper ? 3.5f : 1.5f) - (bChestOn ? 0.5f : 0.f)) return false;
		if (bLow && !bChestOn && T > 0.2f && Dg < 17.f && FVector2D::DotProduct(H.Facing, (Goal - H.Pos).GetSafeNormal()) < -0.55f) return false;   // his back to goal: the overhead kick
		OutAt = At; OutT = T; return true;
	}
	return false;
}

// it came off his own chest a moment ago: the volley is next, not his head
bool FPFMatch::ChestOwn24(const FPFPlayer& Pl) const { static const bool b = PF::Ship(TEXT("chest24")); return b && Ball.Owner < 0 && Ball.LastTouch == Pl.Index && Ball.LastKind == 16; }

// v0.24 quick24: B at a slow ball: he runs onto it at full pace and swings as he gets there, no false start and no standing over it
bool FPFMatch::Quick24() { static const bool b = PF::Ship(TEXT("quick24")); return b; }
bool FPFMatch::ChestLow24() { static const bool b = PF::Ship(TEXT("chestlow24")); return b; }

// his chest to where the ball comes from before it is on it; then he turns to the goal as it drops
void FPFMatch::ChestFace24(float Dt)
{
	if (!ChestLow24() || Setup.bWatchOnly || !P.IsValidIndex(Human) || Ball.Owner >= 0) return;
	FPFPlayer& H = P[Human];
	const bool bOwn = (bPreShot || H.Strike != 0) && ChestOwn24(H) && ChestAge < 0.7f; if (!bOwn && !(bChestOn && ChestT < 0.40f)) { ChestDir = FVector2D::ZeroVector; return; }
	if (!ChestDir.IsNearlyZero()) H.Facing = ChestDir;   // (his small steps do not turn him back)
	const FVector2D Gd = (GoalCentre(H.Team, true) - H.Pos).GetSafeNormal(), In = (-FVector2D(Ball.Vel.X, Ball.Vel.Y)).GetSafeNormal();
	const FVector2D To = bOwn && ChestAge > 0.10f ? Gd : bOwn ? H.Facing : In; if (To.IsNearlyZero()) return;
	const float A = FMath::RadiansToDegrees(FMath::Atan2((float)FVector2D::CrossProduct(H.Facing, To), (float)FVector2D::DotProduct(H.Facing, To)));
	H.Facing = H.Facing.GetRotated(FMath::Clamp(A, -640.f * Dt, 640.f * Dt)).GetSafeNormal(); ChestDir = H.Facing;
}

// v0.24 chestlow24: the drawing for it: he leans back under it, his chest out as it comes, and up again as it drops (chest_04)
FName FPFMatch::ChestPose24(const FPFPlayer& Pl, const FPFSpriteSet& S) const
{
	static const bool bLow = PF::Ship(TEXT("chestlow24")); static const FName Tk(TEXT("chest_04"));
	if (!bLow || Pl.Index != Human || Setup.bWatchOnly || Pl.bKeeper || Pl.Strike != 0 || !(Pl.Act == EPFAct::None || (Pl.Act == EPFAct::Clip && Pl.Clip == TEXT("chest"))) || !S.Anims.Contains(Tk)) return NAME_None;
	if (ChestOwn24(Pl) && bPreShot && ChestAge < 0.6f) return FPFSpriteSet::AnimFrame(Tk, ChestAge < 0.07f ? 4 : ChestAge < 0.13f ? 5 : ChestAge < 0.19f ? 6 : ChestAge < 0.26f ? 7 : ChestAge < 0.33f ? 8 : 9);
	if (bChestOn && ChestT < 0.22f && FVector2D::Distance(Pl.Pos, ChestAt) < 1.1f) return FPFSpriteSet::AnimFrame(Tk, ChestT > 0.15f ? 1 : ChestT > 0.08f ? 2 : 3);
	return NAME_None;
}

// B, the ball coming at his chest, nobody on him and goal in range: down on the chest first, then the volley
bool FPFMatch::ChestSet24(const FPFPlayer& Pl) const
{
	if (!Loose24() || !bPreShot || Pl.Index != Human || (Ball.LastTouch == Pl.Index && Ball.LastKind == 16)) return false;
	if (bChestOn) return true;
	if (FVector2D::Distance(Pl.Pos, GoalCentre(Pl.Team, true)) > 24.f || Ball.Vel.Size() > 22.f) return false;
	for (const FPFPlayer& O : P) if (O.Team != Pl.Team && !O.bSentOff && FVector2D::Distance(O.Pos + O.Vel * 0.3f, Pl.Pos) < (O.bKeeper ? 3.f : 1.9f)) return false;
	return true;
}

// v0.24 apart24 (the third and fourth reviews: two team-mates went to the same ball and stood in each other): whose ball it is: 0 the pad's
// man and the man on it, 1 the man it was played to, 2 the first to it, 9 the rest. A man keeps clear of a team-mate who goes before him
int32 FPFMatch::Rank24(const FPFPlayer& Pl) const
{
	if (Ball.Owner == Pl.Index || (Pl.Index == Human && !Setup.bWatchOnly)) return 0;
	if (Ball.Owner < 0 && Ball.LastTeam == Pl.Team && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].KickTarget == Pl.Index) return 1;
	return Ball.Owner < 0 && Job24[Pl.Team & 1][2] == Pl.Index ? 2 : 9;
}

FVector2D FPFMatch::Apart24(const FPFPlayer& Pl, FVector2D Wish) const
{
	static const bool b = PF::Ship(TEXT("apart24"));
	if (!b || Phase != EPFPhase::Play || Pl.bKeeper || Pl.Strike != 0 || Pl.Act == EPFAct::Slide || Wish.IsNearlyZero()) return Wish;
	const int32 Rk = Rank24(Pl); if (Rk == 0) return Wish;
	const FVector2D W0 = Wish;
	for (const FPFPlayer& M : P)
	{
		if (M.Team != Pl.Team || M.Index == Pl.Index || M.bKeeper || M.bSentOff || M.Act == EPFAct::Fall || Rank24(M) >= Rk) continue;
		const FVector2D R = M.Pos + M.Vel * 0.2f - Pl.Pos; const float D = R.Size(); if (D > 2.8f || D < 0.01f) continue;
		const FVector2D N = R / D; const float In = FVector2D::DotProduct(Wish, N);
		if (In > 0.f) Wish -= N * In * FMath::Clamp((2.8f - D) / 0.9f, 0.f, 1.f);
		if (D < 1.7f) Wish -= N * 0.55f * (1.7f - D) / 1.7f;
	}
	if (Wish.SizeSquared() < 0.03f) return FVector2D::ZeroVector;
	return Wish.Size() > W0.Size() + 0.3f ? Wish * ((W0.Size() + 0.3f) / Wish.Size()) : Wish;
}

// two of a side upright and in play never stand in the same place: eased apart, the one who goes second gives way
void FPFMatch::ApartPush24(float Dt)
{
	static const bool b = PF::Ship(TEXT("apart24"));
	if (!b || Phase != EPFPhase::Play) return;
	auto Up = [](const FPFPlayer& Q) { return !Q.bSentOff && !Q.bKeeper && Q.Act != EPFAct::Slide && Q.Act != EPFAct::Fall && Q.Act != EPFAct::Dive && Q.Strike == 0; };
	for (int32 i = 0; i < P.Num(); ++i) for (int32 j = i + 1; j < P.Num(); ++j)
	{
		if (P[i].Team != P[j].Team || !Up(P[i]) || !Up(P[j])) continue;
		const FVector2D D = P[j].Pos - P[i].Pos; const float L = D.Size(); if (L > 1.05f || L < 1e-3f) continue;
		const int32 Ri = Rank24(P[i]), Rj = Rank24(P[j]); const FVector2D Ps = D / L * FMath::Min(1.05f - L, 2.4f * Dt);
		if (Ri <= Rj) P[j].Pos += Ri == Rj ? Ps * 0.5f : Ps;
		if (Rj <= Ri) P[i].Pos -= Ri == Rj ? Ps * 0.5f : Ps;
	}
}

// test only (-pfsimtest): how often two of a side stand in each other by a loose ball, and dives at a ball a team-mate has
void FPFMatch::Audit24()
{
	static const bool b = FString(FCommandLine::Get()).Contains(TEXT("pfsimtest")); if (!b || Phase != EPFPhase::Play) return;
	if (Ball.LastTouch != StepTouch && P.IsValidIndex(Ball.LastTouch) && !P[Ball.LastTouch].bKeeper)
		for (const FPFPlayer& K : P) if (K.bKeeper && K.Team == P[Ball.LastTouch].Team && K.Act == EPFAct::Dive && !K.DiveDir.IsNearlyZero() && K.ActT < 0.7f)
		{
			if (P.IsValidIndex(StepTouch) && P[StepTouch].bKeeper) { D24[28]++; continue; }   // (he had saved it: the second ball)
			D24[24]++; const FPFPlayer& Q = P[Ball.LastTouch];
			UE_LOG(LogPF, Display, TEXT("PFDIVE %.2f s into %s a team-mate has it (kind %d, owner %d, clip %s %.2f); before him: %s, kind %d, saved %d; ball %.1f m from goal, %.1f high, %.1f m from the keeper; keeper %.1f m out"), K.ActT, *K.Clip.ToString(), Ball.LastKind, Ball.Owner, *Q.Clip.ToString(), Q.ActT,
				!P.IsValidIndex(StepTouch) ? TEXT("nobody") : P[StepTouch].Team == K.Team ? TEXT("a team-mate") : TEXT("an opponent"), StepKind, Ball.bSaved, FMath::Abs(GoalCentre(K.Team, false).X - Ball.Pos.X), Ball.Pos.Z, FVector2D::Distance(K.Pos, FVector2D(Ball.Pos.X, Ball.Pos.Y)), FMath::Abs(GoalCentre(K.Team, false).X - K.Pos.X));
		}
	if (Ball.Owner >= 0) return;
	for (int32 T = 0; T < 2; ++T)
	{
		D24[25]++; bool bHit = false, bNear = false;
		for (int32 i = 0; i < P.Num(); ++i) for (int32 j = i + 1; j < P.Num(); ++j)
		{
			const FPFPlayer &A = P[i], &B = P[j];
			if (A.Team != T || B.Team != T || A.bKeeper || B.bKeeper || A.bSentOff || B.bSentOff || A.Act == EPFAct::Fall || B.Act == EPFAct::Fall) continue;
			if (FVector2D::Distance(A.Pos, FVector2D(Ball.Pos.X, Ball.Pos.Y)) > 9.f) continue;
			const float D = FVector2D::Distance(A.Pos, B.Pos); bHit |= D < 0.95f; bNear |= D < 2.f;
		}
		D24[26] += bHit; D24[27] += bNear;
	}
}
