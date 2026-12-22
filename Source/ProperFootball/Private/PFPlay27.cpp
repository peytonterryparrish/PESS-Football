// v0.27 play27 (owner: "Continue getting creative with more sprites and more actions on the field to make things a little less predictable").
//
// The computer's man on the ball had three things to do: pass by the brain's sums, cross from the byline, shoot when he saw the goal. He never used
// the skill moves a player has on the right stick, and every side attacked the same way from the first minute to the last. Now:
//   an idea    each side has one for 45 to 95 seconds, then another: AS THEY PLAY (as before), the wings,
//              through the middle, a shot on sight, the long ball. It only leans on how often the things below are tried
//   take on    a man in front of him, two to four metres off, nobody covering: a step-over, a feint or a flip-flap (the drawings a player's right
//              stick has used since v0.11.4) and past him, by how well he dribbles. The defender may buy it, by how well he reads it
//   cut-back   at the byline: along the grass to the man arriving at the edge of the six-yard box or the spot, not only the high cross
//   early ball from out wide, 25 to 40 m out, bent in behind the line for a man running at it
//   switch     the side with the ball crowded: the long diagonal to the free man on the far touchline
//   drive      20 to 31 m out with a clear sight of goal: a shot from distance
// and a scorer who does not always run and stand there: now and then he slides on the grass by the corner flag, or dives on it (the tackle23
// drawings: down on his hip, and headlong), and gets up into his celebration.
// Only the computer's side: nothing here ever acts for the side with a player on it, and a player's own man is never sent the wrong way.
// -pfnoplay27: as v0.26.1 (nothing here asks the match's dice then, so the same seed gives the same match).
#include "PFMatch.h"
#include "PFMoves.h"
#include "PFSprites.h"
#include "PFTactics.h"
#include "PFCore.h"
#include "Misc/CommandLine.h"

namespace PFPlay27
{
	constexpr float HL = 52.5f, HW = 34.f, GH = 3.66f;
	bool On() { static const bool b = PF::Ship(TEXT("play27")); return b; }
	FVector2D N(FVector2D V, FVector2D D = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : D; }
	float U(uint8 S) { return FMath::Clamp((float(S) - 40.f) / 55.f, 0.f, 1.f); }
	float Tune(const TCHAR* Name, float Def) { float V = Def; FParse::Value(FCommandLine::Get(), Name, V); return V; }
	enum : uint8 { Own, Wings, Middle, Sight, Long, NumIdeas };
}
using namespace PFPlay27;
int64 FPFMatch::Play27N[8] = {};

bool FPFMatch::Play27(FPFPlayer& Pl, float Near, float DG)
{
	if (!On() || Pl.bKeeper || Phase != EPFPhase::Play) return false;
	if (!Setup.bWatchOnly && (Pl.Team == 0 ? Setup.Home.bHuman : Setup.Away.bHuman)) return false;   // a player's side does nothing by itself
	const int32 Tm = Pl.Team, D = AttackDir(Tm); const float X = Pl.Pos.X * D, Y = Pl.Pos.Y, Sd = FMath::Sign(Y);
	static const float K = Tune(TEXT("pfb27="), 1.f);

	if (AtmosTime > IdeaEnd27[Tm] || IdeaEnd27[Tm] > AtmosTime + 200.0)
	{
		const float R = Rng.Unit(); Idea27[Tm] = R < 0.30f ? Own : R < 0.52f ? Wings : R < 0.74f ? Middle : R < 0.88f ? Sight : Long;
		IdeaEnd27[Tm] = AtmosTime + Rng.Range(45.f, 95.f);
	}
	const uint8 Id = Idea27[Tm];

	// ---- a shot from distance: nobody within reach, nobody in the way
	if (DG > 19.f && DG < 32.f && FMath::Abs(Y) < 20.f && Near > 1.6f)
	{
		const FVector2D G(HL * D, 0); bool bClear = true;
		for (const FPFPlayer& O : P) if (O.Team != Tm && !O.bKeeper && !O.bSentOff)
		{
			const FVector2D L = N(G - Pl.Pos), R = O.Pos - Pl.Pos; const float Al = FVector2D::DotProduct(R, L);
			if (Al > 0.3f && Al < 9.f && FMath::Abs(FVector2D::CrossProduct(L, R)) < 0.7f + 0.03f * Al) { bClear = false; break; }
		}
		if (bClear && Rng.Unit() < K * (Id == Sight ? 0.9f : 0.45f) * (0.35f + 1.1f * U(Pl.Setup.Stats.Shooting)))
		{
			StartClip(Pl, TEXT("shot"), EPFKick::Shot); ++Play27N[4];
			Pl.KickAim = G + FVector2D(0, (Rng.Unit() < 0.5f ? -1.f : 1.f) * Rng.Range(0.8f, GH - 0.3f)); Pl.KickPower = Rng.Range(0.8f, 1.f); Pl.KickTarget = -1;
			return true;
		}
	}
	// ---- the cut-back from the byline
	if (X > HL - 17.f && FMath::Abs(Y) > 7.f && FMath::Abs(Y) < 31.f && Rng.Unit() < K * (Id == Middle || Id == Wings ? 0.8f : 0.6f))
	{
		int32 R = -1; float Bs = 0.27f; FVector2D At = FVector2D::ZeroVector;
		for (const FPFPlayer& Q : P)
		{
			if (Q.Team != Tm || Q.Index == Pl.Index || Q.bKeeper || Q.bSentOff) continue;
			const FVector2D A = Q.Pos + Q.Vel * 0.55f; const float Ax = A.X * D;
			if (Ax > X - 1.5f || Ax < HL - 23.f || FMath::Abs(A.Y) > 12.f || FVector2D::Distance(A, Pl.Pos) < 5.f) continue;
			float Room = 0.f; const float Pr = GroundPassP(Pl, Q, A, Room), S = Pr * (0.7f + 0.06f * FMath::Min(Room, 5.f)) + (Q.Vel.X * D > 2.f ? 0.06f : 0.f);
			if (S > Bs) { Bs = S; R = Q.Index; At = A; }
		}
		if (R >= 0)
		{
			StartClip(Pl, TEXT("pass"), EPFKick::Pass); ++Play27N[1];
			Pl.KickTarget = R; Pl.KickAim = At; Pl.KickPower = 0.7f; return true;
		}
	}
	// ---- the early ball in behind, from out wide
	if (X > HL - 42.f && X < HL - 24.f && FMath::Abs(Y) > 17.f && Near > 1.8f && Rng.Unit() < K * (Id == Wings ? 0.16f : Id == Long ? 0.22f : 0.05f))
	{
		int32 R = -1; float Bs = 2.2f;
		for (const FPFPlayer& Q : P)
		{
			if (Q.Team != Tm || Q.Index == Pl.Index || Q.bKeeper || Q.bSentOff || Q.Vel.X * D < 2.5f || FMath::Abs(Q.Pos.Y) > 15.f || Q.Pos.X * D < X - 4.f || (Q.Pos.X + Q.Vel.X * 0.25f) * D > SecondLastX(1 - Tm, D) - 0.1f)   /* on side when it is struck, a quarter of a second from now */ continue;
			float Room = 9.f; const FVector2D A = Q.Pos + Q.Vel * 1.1f; for (const FPFPlayer& O : P) if (O.Team != Tm && !O.bSentOff) Room = FMath::Min(Room, (float)FVector2D::Distance(O.Pos + O.Vel * 0.7f, A));
			if (Room > Bs) { Bs = Room; R = Q.Index; }
		}
		if (R >= 0)
		{
			FVector2D A = P[R].Pos + P[R].Vel * 1.1f; A.X = D * FMath::Clamp((float)A.X * D, HL - 26.f, HL - 9.f);
			StartClip(Pl, TEXT("lob"), EPFKick::Lob); ++Play27N[2];
			Pl.KickTarget = R; Pl.KickPower = 0.85f; SetCross(Pl, A, FMath::Clamp((float(FVector2D::Distance(A, Pl.Pos)) - 12.f) / 26.f, 0.2f, 1.f), false); return true;
		}
	}
	// ---- the switch: this side is crowded, the far one is not
	if (X > -26.f && X < HL - 22.f && Near > 2.f && FMath::Abs(Y) > 9.f && Rng.Unit() < K * (Id == Long ? 0.20f : Id == Wings ? 0.13f : 0.05f))
	{
		int32 Crowd = 0; for (const FPFPlayer& O : P) if (O.Team != Tm && !O.bSentOff && FVector2D::Distance(O.Pos, Pl.Pos) < 13.f) ++Crowd;
		int32 R = -1; float Bs = 6.f;
		if (Crowd >= 3)
			for (const FPFPlayer& Q : P)
			{
				if (Q.Team != Tm || Q.bKeeper || Q.bSentOff || Q.Pos.Y * Sd > -10.f || Q.Pos.X * D < X - 10.f || (Q.Pos.X + Q.Vel.X * 0.25f) * D > SecondLastX(1 - Tm, D) - 0.1f) continue;
				const float L = FVector2D::Distance(Q.Pos, Pl.Pos); if (L < 26.f || L > 54.f) continue;
				float Room = 14.f; for (const FPFPlayer& O : P) if (O.Team != Tm && !O.bSentOff) Room = FMath::Min(Room, (float)FVector2D::Distance(O.Pos + O.Vel * 0.6f, Q.Pos + Q.Vel * 0.8f));
				if (Room > Bs) { Bs = Room; R = Q.Index; }
			}
		if (R >= 0)
		{
			StartClip(Pl, TEXT("lob"), EPFKick::Lob); ++Play27N[3];
			Pl.KickTarget = R; Pl.KickAim = P[R].Pos + P[R].Vel * 0.8f; Pl.KickPower = 0.75f; return true;
		}
	}
	// ---- he takes his man on
	if (X > -14.f && Near < 4.2f && AtmosTime >= Pl.Skill27)
	{
		const FVector2D F = N(Pl.Facing); int32 Man = -1, Cover = 0; float Md = 4.2f;
		for (const FPFPlayer& O : P)
		{
			if (O.Team == Tm || O.bKeeper || O.bSentOff) continue;
			const FVector2D R = O.Pos - Pl.Pos; const float L = R.Size(), Al = FVector2D::DotProduct(R, F);
			if (Al > 0.5f * L && L < 7.f) { ++Cover; if (L < Md) { Md = L; Man = O.Index; } }
		}
		const float Dr = DribbleSkill(Pl.Setup.Stats);
		if (Man >= 0 && Md > 1.5f && Cover <= 2 && Rng.Unit() < K * (Id == Middle ? 0.44f : Id == Wings && FMath::Abs(Y) > 14.f ? 0.48f : 0.26f) * (0.25f + 1.2f * Dr))
		{
			FPFPlayer& O = P[Man]; const FVector2D Rt(F.Y, -F.X);
			// past him on the side with the grass: away from the man, and from the touchline
			float Go = FVector2D::DotProduct(O.Pos - Pl.Pos, Rt) > 0.f ? -1.f : 1.f;
			if (FMath::Abs((Pl.Pos + Rt * Go * 4.f).Y) > HW - 2.f) Go = -Go;
			const bool bOut = Rng.Unit() < 0.5f;
			StartClip(Pl, TEXT("feint")); ++Play27N[0];
			Pl.SkillAnim = Pl.ActN % 3 == 0 ? TEXT("skill_flipflap") : bOut ? TEXT("skill_stepover") : TEXT("skill_feint");
			Pl.SkillLen = Pl.SkillT = 0.6f; Pl.bSkillTurn = false; Pl.FeintT = 0.42f; Pl.FeintDir = N(F + Rt * Go * (bOut ? 1.1f : 0.8f), F); Pl.Skill27 = AtmosTime + Rng.Range(4.f, 9.f);
			if (Man != Human || Setup.bWatchOnly)
				if (Rng.Unit() < 0.32f + 0.55f * (Dr - U(O.Setup.Stats.Reactions) * 0.75f)) { ++Play27N[5]; O.FooledT = 0.45f; O.NoTouch = FMath::Max(O.NoTouch, 0.4f); O.Vel = Rt * -Go * FMath::Max(2.6f, (float)O.Vel.Size() * 0.8f); }
			return true;
		}
	}
	return false;
}

// while the move lasts he goes where it takes him
bool FPFMatch::Play27Move(FPFPlayer& Pl, float Dt)
{
	if (Pl.FeintT <= 0.f || Pl.Index == Human || !On()) return false;
	if (Pl.SkillT <= 0.f || Pl.bSkillTurn) { Pl.FeintT = 0.f; return false; }   // the drawing is over (he lost the ball): nothing is left for later
	Pl.FeintT -= Dt;
	// the clip is over after a fifth of a second, the drawing goes on: he keeps going while he has the ball and does nothing else
	if (Pl.Act == EPFAct::None ? Ball.Owner != Pl.Index : Pl.Act != EPFAct::Clip || Pl.Clip != TEXT("feint")) { Pl.FeintT = 0.f; return false; }
	Pl.Wish = Pl.FeintDir; Pl.bSprint = true; Pl.AIDir = Pl.FeintDir; Pl.Facing = N(FMath::Lerp(Pl.Facing, Pl.FeintDir, FMath::Min(1.f, Dt * 15.f)), Pl.FeintDir);
	return true;
}

// ------------------------------------------------------------------------------------------------ the scorer on the grass
// 0 he stands and celebrates (as before), 1 a slide on his hip, 2 a dive
int32 FPFMatch::Celeb27() const
{
	if (!On()) return 0;
	static const int32 F = []() { int32 V = -1; FParse::Value(FCommandLine::Get(), TEXT("pfceleb="), V); return V; }(); if (F >= 0) return F % 3;
	const int32 R = (GoalCeleb * 5 + CelebLead * 3) % 7; return R < 2 ? 1 : R == 2 ? 2 : 0;
}
// v0.27 celeb27 (new drawings, waiting for the owner's yes: -pfceleb27): five more celebrations for the scorer (Tools/wc98/celeb27.py): the
// aeroplane, arms folded and swaying, down on his knees, the corner-flag dance, a hand to his ear. The drawings once, then the swaying
// part of them there and back. 1 in 2 goals; the approved takes the rest of the time
FName FPFMatch::Celeb27Stand(const FPFPlayer& Pl, const FPFSpriteSet& S) const
{
	static const bool bOn = PF::Board(TEXT("celeb27")); if (!bOn || Pl.Index != CelebLead || Pl.bKeeper) return NAME_None;
	static const TCHAR* Nm[5] = { TEXT("ce27_aero_R"), TEXT("ce27_cradle_R"), TEXT("ce27_knees_R"), TEXT("ce27_dance_R"), TEXT("ce27_ear_R") };
	static const int32 F = []() { int32 V = -1; FParse::Value(FCommandLine::Get(), TEXT("pfceleb5="), V); return V; }();
	const int32 R = F >= 0 ? F % 5 : (GoalCeleb * 7 + CelebLead) % 10; if (R > 4) return NAME_None;
	const FName A(Nm[R]); const FPFAnim* An = S.Anims.Find(A); if (!An || An->N < 13) return NAME_None;
	static const int32 From[5] = { 3, 8, 8, 4, 8 };   // where his swaying starts
	const int32 I = int32(FMath::Max(0.f, Pl.ActT) / 0.11f), Sw = 12 - From[R], L = FMath::Max(0, I - 13) % (2 * Sw); return FPFSpriteSet::AnimFrame(A, I < 13 ? I : L < Sw ? 11 - L : From[R] + L - Sw + 1);
}
constexpr float Dn27 = 0.045f, Up27 = 0.055f;
float FPFMatch::Celeb27Len(FName Clip) const { return Clip == TEXT("celeb_slide") ? 0.54f + 0.75f + 12 * Up27 : 0.54f + 0.9f + 12 * Up27; }
float FPFMatch::Celeb27Flat(const FPFPlayer& Pl) const
{
	if (Pl.Act != EPFAct::Celebrate || (Pl.Clip != TEXT("celeb_slide") && Pl.Clip != TEXT("celeb_dive"))) return 0.f;
	return FMath::Clamp(FMath::Min((Pl.ActT - 0.04f) / 0.14f, 1.f - (Pl.ActT - (Celeb27Len(Pl.Clip) - 12 * Up27)) / 0.3f), 0.f, 1.f);
}
FName FPFMatch::Celeb27Pose(const FPFPlayer& Pl, const FPFSpriteSet& S) const
{
	const bool bSl = Pl.Clip == TEXT("celeb_slide"), bL = (Pl.Index & 1) != 0; const TCHAR* Sd = bL ? TEXT("L") : TEXT("R");
	const FName A(*FString::Printf(TEXT("tk23_%s_%s"), bSl ? TEXT("slide") : TEXT("fall"), Sd)), B(*FString::Printf(TEXT("tk23_%s_%s"), bSl ? TEXT("slideup") : TEXT("fallup"), Sd));
	if (!S.Anims.Contains(A) || !S.Anims.Contains(B)) return NAME_None;
	const float Hold = Celeb27Len(Pl.Clip) - 12 * Up27;
	if (Pl.ActT < Hold)
	{
		// down at once; then slowly to rest (the slide: sits up as he slows; the dive: rolls over)
		const int32 I = Pl.ActT < 5 * Dn27 ? int32(Pl.ActT / Dn27) : 5 + int32((Pl.ActT - 5 * Dn27) / FMath::Max(0.01f, Hold - 5 * Dn27) * 7.f);
		return FPFSpriteSet::AnimFrame(A, FMath::Clamp(I, 0, 11));
	}
	return FPFSpriteSet::AnimFrame(B, FMath::Clamp(int32((Pl.ActT - Hold) / Up27), 0, S.Anims[B].N - 1));
}

// test only: -pfgoalfilm=<seconds>: every so often the home side's (then the other's) next striker has just put the ball past the keeper, for films of
// what comes after it (with -pfceleb= and -pfceleb5=)
void FPFMatch::GoalFilm27(float Dt)
{
	static float Every = -1.f, T = 0.f; static int32 N = 0; if (Every < 0.f) { Every = 0.f; FParse::Value(FCommandLine::Get(), TEXT("pfgoalfilm="), Every); T = Every - 3.f; }
	if (Every <= 0.f || P.Num() < 22 || Phase != EPFPhase::Play) return;
	T += Dt; if (T < Every) return; T = 0.f;
	static int32 One = -1; static bool bRead = false; if (!bRead) { bRead = true; FParse::Value(FCommandLine::Get(), TEXT("pfgoalman="), One); }
	const int32 Tm = One >= 0 ? 0 : N % 2, Ad = AttackDir(Tm); TArray<int32> Us; for (FPFPlayer& Q : P) { if (Q.Team == Tm && !Q.bKeeper && !Q.bSentOff && (One < 0 || Q.Setup.Number == One)) Us.Add(Q.Index); if (Q.Team != Tm && Q.bKeeper) Q.Pos = FVector2D(Ad * (HL - 1.f), 3.f); }
	if (Us.Num() == 0) return; FPFPlayer& A = P[Us[Us.Num() - 1 - (N / 2) % Us.Num()]]; ++N;
	A.Pos = FVector2D(Ad * (HL - 9.f), -5.f); A.Act = EPFAct::None; Ball.Owner = -1; Ball.LastTouch = A.Index; Ball.LastTeam = Tm; Ball.Pos = FVector(Ad * (HL - 4.f), -2.6f, 0.5f); Ball.Vel = FVector(Ad * 19.f, 0.f, 1.f);
}
