// v0.23, from the owner's play test of v0.22.0.
//   speed23     (-pfnospeed23)     the game 5% slower ("make the game speed 5% more slower. It's almost perfect")
//   gkdist23    (-pfnogkdist23)    the computer's keeper kicks it down the field 85 times in 100 and rolls it out to a defender the other 15, if one
//                                  is wide open ("15% of the time he rolls the ball out to a defender if he's wide open"); nobody open: he kicks it
//   headwait23  (-pfnoheadwait23)  a header starts when the ball is due. It started up to a second early, and the man was held in the jump (arms
//                                  out, chest first) while he ran on, 17 m in 4.5 s at the worst: "he just stays in that animation and he floats on
//                                  the field". A first-time kick that waits for the ball is drawn running, and a keeper strolling out of his set stance walks
//   spcam23     (-pfnospcam23)     after a corner or a free kick the camera is back at its own zoom as soon as somebody has touched the ball.
//                                  It stayed wide for 4.5 s of play on average and 12 at most, then crept in through every size between, with
//                                  nothing drawn at a whole size: "the screen gets really blurry and fuzzy and starts to lose its resolution"
//   icept23     (-pfnoicept23)     the computer reads a player's pass sooner and gets a foot to more of them ("intercept passes ... like a touch more")
//   cup23       (-pfnocup23)       the World Cup gets harder round by round: the computer's men read the game sooner, decide and pass quicker and
//                                  close down further out. No rating changes ("not because the players ... are even better ... their logic and
//                                  their speed of play")
#include "PFMatch.h"
#include "PFRun22.h"
#include "PFCore.h"
#include "Misc/CommandLine.h"

namespace PFRun23
{
	bool KeeperOut() { static const bool b = PF::Ship(TEXT("gkdist23")); return b; }
	bool HeadWait() { static const bool b = PF::Ship(TEXT("headwait23")); return b; }
	bool SpCam() { static const bool b = PF::Ship(TEXT("spcam23")); return b; }
	bool Icept() { static const bool b = PF::Ship(TEXT("icept23")); return b; }

	// how far on the computer is, by the round of the cup: 0 = the game as it plays everywhere else
	float CupLevel(int32 Round)
	{
		static const bool b = PF::Ship(TEXT("cup23")); if (!b) return 0.f;
		static const float L[7] = { -0.35f, -0.20f, -0.05f, 0.25f, 0.50f, 0.75f, 1.f };
		return L[FMath::Clamp(Round, 0, 6)];
	}
}

// the computer's side in a match against a player (not the pad's own team-mates, and neither side of a match nobody plays)
bool FPFMatch::VsPad(int32 Team) const { return !Setup.bWatchOnly && (Team == 0 ? Setup.Away.bHuman && !Setup.Home.bHuman : Setup.Home.bHuman && !Setup.Away.bHuman); }
float FPFMatch::LevelOf(int32 Team) const { return VsPad(Team) ? Setup.Level : 0.f; }

// once, as the teams are made: how soon he reads things (a tackle, a loose ball, a through ball, a shot for the keeper)
void FPFMatch::LevelTeams()
{
	FParse::Value(FCommandLine::Get(), TEXT("pfcuplevel="), Setup.Level);   // (sims)
	if (Setup.Level == 0.f) return;
	for (FPFPlayer& Pl : P)
	{
		const float L = LevelOf(Pl.Team); if (L == 0.f) continue;
		Pl.A.ReactSec *= 1.f - 0.40f * L;
		if (Pl.bKeeper) Pl.A.KeeperReact *= 1.f - 0.20f * L;
	}
	UE_LOG(LogPF, Display, TEXT("PFCUP level %.2f"), Setup.Level);
}

// a pass of the pad's side: how soon a man of the computer's goes for it (a share of his reactions), and how far off his line he still gets a foot to it
float FPFMatch::CutReact(int32 Team) const
{
	static const float K = []() { float V = 0.25f; FParse::Value(FCommandLine::Get(), TEXT("pficeptreact="), V); return V; }();
	if (Is35(MD_Score)) return Team == Setup.MouseTeam ? 0.7f : 0.9f;   // v0.35: both sides have their go
	if (Drawn34() && Team == Setup.MouseTeam) return 0.12f;   // v0.34: your side wins the ball back by itself, so you are soon drawing again
	if (VsPad(Team) && FeelOn(F_Sure)) return 0.7f - 0.2f * Setup.Level;   // v0.28 SURE PASSES: he has to see it leave the boot first
	return PFRun23::Icept() && VsPad(Team) ? FMath::Max(0.05f, K - 0.08f * Setup.Level) : Calm31() ? CalmK(CK_React) : 0.4f;
}
float FPFMatch::CutReach(const FPFPlayer& Pl) const
{
	static const float K = []() { float V = 0.62f; FParse::Value(FCommandLine::Get(), TEXT("pficeptreach="), V); return V; }();
	if (Is35(MD_Score)) return Pl.Team == Setup.MouseTeam ? 0.6f : 0.5f;
	if (Drawn34() && Pl.Team == Setup.MouseTeam) return 0.85f;
	if (VsPad(Pl.Team) && FeelOn(F_Sure)) return 0.42f + 0.08f * Setup.Level;
	return PFRun23::Icept() && VsPad(Pl.Team) ? K + 0.08f * Setup.Level : Calm31() ? CalmK(CK_Reach) : 0.5f;
}

// the defender the keeper can roll it to: near enough to roll, nobody within 7 m of him and nobody near the ball's way there
int32 FPFMatch::OpenDefender(const FPFPlayer& K) const
{
	int32 Best = -1; float Bs = 7.f;
	for (const FPFPlayer& Q : P)
	{
		if (Q.Team != K.Team || Q.Index == K.Index || Q.bSentOff || Q.Setup.Role != EPFRole::DEF || Q.Act == EPFAct::Fall || Q.Act == EPFAct::Slide) continue;
		const FVector2D To = Q.Pos - K.Pos; const float D = To.Size(); if (D < 5.f || D > 18.f) continue;   // (18 m and over he would throw it)
		float Open = 30.f; bool bShut = false;
		for (const FPFPlayer& O : P)
		{
			if (O.Team == K.Team || O.bSentOff) continue;
			Open = FMath::Min(Open, (float)FVector2D::Distance(O.Pos + O.Vel * 0.5f, Q.Pos));
			const float T = FMath::Clamp((float)FVector2D::DotProduct(O.Pos - K.Pos, To) / FMath::Max(1.f, D * D), 0.f, 1.f);
			if (FVector2D::Distance(O.Pos, K.Pos + To * T) < 2.5f + 2.f * T) bShut = true;
		}
		if (!bShut && Open > Bs) { Bs = Open; Best = Q.Index; }
	}
	return Best;
}

// the computer's keeper has thought about it: true = he is doing it (or waiting for his man to get free), false = as before v0.23
bool FPFMatch::KeeperOut(FPFPlayer& K, bool bHands)
{
	if (!PFRun23::KeeperOut()) return false;
	if (GkPlan < 0) { GkPlan = Rng.Unit() < 0.15f ? 1 : 0; D23[0]++; D23[1] += GkPlan; }
	const int32 Ad = AttackDir(K.Team);
	if (GkPlan == 1)
	{
		const int32 R = OpenDefender(K);
		if (R >= 0)
		{
			StartClip(K, bHands ? TEXT("gk_throw") : TEXT("pass"), bHands ? EPFKick::Throw : EPFKick::Pass);
			K.KickTarget = R; K.KickAim = P[R].Pos + P[R].Vel * 0.3f; K.KickPower = 0.6f; D23[2]++; return true;
		}
		if (bHands && HoldT < 5.f) { K.AIThink = 0.1f; return true; }   // he looks for him a moment longer, then it goes long
	}
	if (bHands) { StartClip(K, TEXT("gk_punt"), EPFKick::Punt); K.KickAim = FVector2D(Ad * Rng.Range(-5.f, 15.f), Rng.Range(-18.f, 18.f)); }
	else { StartClip(K, TEXT("lob"), EPFKick::Clear); K.KickAim = FVector2D(Ad * Rng.Range(0.f, 20.f), Rng.Range(-22.f, 22.f)); }
	K.KickPower = 1.f; K.KickTarget = -1; D23[3]++;
	return true;
}

void FPFMatch::Report23(int32 N)
{
	const float Fn = FMath::Max(1, N); const double Ps = FMath::Max<int64>(1, D23[8]);
	UE_LOG(LogPF, Display, TEXT("PF23 the computer's keeper: %lld times, meant to roll it %lld, rolled it to a defender %lld (%.0f%%), kicked it long %lld (%.0f%%)"), D23[0], D23[1], D23[2], 100. * D23[2] / FMath::Max<int64>(1, D23[2] + D23[3]), D23[3], 100. * D23[3] / FMath::Max<int64>(1, D23[2] + D23[3]));
	UE_LOG(LogPF, Display, TEXT("PF23 home side's passes %.1f a match: to a team-mate %.1f%%, cut out %.1f%%; away side's %.1f a match: %.1f%%, %.1f%%"), D23[8] / Fn, 100. * D23[9] / Ps, 100. * D23[10] / Ps, D23[12] / Fn, 100. * D23[13] / FMath::Max<int64>(1, D23[12]), 100. * D23[14] / FMath::Max<int64>(1, D23[12]));
	UE_LOG(LogPF, Display, TEXT("PF23 headers held back %lld, called off in the air %lld"), D23[4], D23[5]);
}
