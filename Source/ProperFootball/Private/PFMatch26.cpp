// Proper Football v0.26 - faults of the match engine found by reading it through (switch match26; -pfnomatch26: as v0.25.1).
//
// 1. A touch that was not a kick (a parry, a block, a slide, a spill) left the man's last pass standing: the side's next loose ball was taken for
//    that pass still on its way, and the man it had been meant for ran to it by himself, his stick ignored.
// 2. B pressed for a first-time shot outlived the whistle: after the throw-in the ball was shot at goal with no button down.
// 3. After a foul the rest of that step was still played: the placed ball could be taken by a man standing at it.
// 4. A slide at a loose ball and a bad first touch kept the last kick's kind: a "back-pass" for his keeper, a throw-in for the goal.
// 5. A shot that went in off the keeper or a defender's body was an own goal: it is the shooter's.
// 6. Men flagged offside stayed flagged after an onside team-mate had taken the ball.
// 7. With ten men a new formation could give the place of a defender to the man sent off.
// 8. A run off the ball begun before a kick-off went on after it.
#include "PFMatch.h"
#include "PFCore.h"

bool FPFMatch::Fix26() { static const bool b = PF::Ship(TEXT("match26")); return b; }

// the whistle: whatever was pressed or being struck is over
void FPFMatch::DropPresses26()
{
	if (!Fix26()) return;
	bPreShot = bPreShotHeld = false; BufPass = BufLob = BufThrough = BufShoot = 0.f; ShotBy26 = -1;
	for (FPFPlayer& Pl : P)
	{
		if (Pl.Strike == 0) continue;
		Pl.Strike = 0; Pl.CrossPeak = -1.f;
		if (Pl.Act == EPFAct::Clip && Pl.ActN == Pl.StrikeN) { Pl.Act = EPFAct::None; Pl.PendingKick = EPFKick::None; }
	}
}

// the end of a step of open play
void FPFMatch::AfterStep26(int32 KicksBefore)
{
	if (!Fix26()) return;
	if (Ball.Owner >= 0) ShotBy26 = -1;
	if (KickN != KicksBefore || Phase != EPFPhase::Play || !P.IsValidIndex(Ball.LastTouch)) return;
	if (Ball.LastTouch == StepTouch && Ball.LastKind == StepKind) return;
	FPFPlayer& Pl = P[Ball.LastTouch]; if (Pl.PendingKick == EPFKick::None && Pl.Strike == 0) Pl.KickTarget = -1;
}

// a new formation with men sent off: they get the places furthest up the pitch, the keeper's place aside
void FPFMatch::SentOffLast26(int32 Team, const FVector2D* Slots, int32 Who[11]) const
{
	if (!Fix26()) return;
	bool bHeld[11] = {};
	for (int32 n = 0; n < 11; ++n)
	{
		int32 Gone = -1; for (int32 i = 1; i < 11; ++i) if (!bHeld[i] && P[Team * 11 + Who[i]].bSentOff) { Gone = i; break; }
		if (Gone < 0) return;
		int32 Far = Gone; for (int32 i = 1; i < 11; ++i) if (!bHeld[i] && Slots[i].X > Slots[Far].X) Far = i;
		Swap(Who[Gone], Who[Far]); bHeld[Far] = true;
	}
}
