// v0.23 tackle23 (-pfnotackle23): tackling and being tackled, drawn by Tools/wc98/tackle23.py in all eight facings and both sides, in rows of
// their own below those of player_run22: the sheet player_tk23 (Tools/coupe/tackle23_atlas.py). Takes tk23_<take>_<R|L>:
//   poke, block   the standing tackle: a toe poke at full reach, or low and strong when the ball is near (drawing 4 is the contact)
//   slide, slideup, fall, fallup   down on his hip and along the grass; brought down, landing and rolling; and up again into the push-off (go22)
//   hop, jolt     over the leg of the man who slid the ball off him; knocked out of his stride as a tackle takes it
// Drawing only. Everything here watches what the match has decided (Tackle23Tick, per drawn frame) and picks the drawing for it
// (Tackle23Pose); nothing here moves a man, ends an action or touches the ball, and the stride counter (Gait, which also times the dribbler's
// touches and so when his ball can be nicked) is left alone: the drawn stride gets an offset of its own (TkGo) that fades.
#include "PFTackle23.h"
#include "PFRun22.h"
#include "PFMatch.h"
#include "PFMoves.h"
#include "PFSprites.h"
#include "PFCore.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"

namespace PFTackle23
{
	bool On() { static const bool b = PF::Ship(TEXT("tackle23")); return b; }
	bool Drawn(FName Pose) { return Pose.ToString().StartsWith(TEXT("tk23_")); }
	enum : uint8 { None, Stand, Slide, Fall, Hop, Jolt };
	constexpr float SlideUp = 0.35f, UpLen = 0.42f, FallUp = 0.50f, GoStep = 0.033f, Step = 0.045f, DiveT0 = 0.06f;
	// how far he is down on the grass, 0 on his feet .. 1 lying: his shadow is as long as he is (a standing man's spot under him made him hover)
	float Flat(const FPFPlayer& Pl)
	{
		if (Pl.bKeeper || (Pl.TkM != Slide && Pl.TkM != Fall) || Pl.TkEnd > 0.f) return 0.f;
		const float Dn = Pl.TkM == Slide ? Pl.TkT / 0.10f : (Pl.TkT - 0.08f) / 0.14f, U = (Pl.TkT - Pl.TkUp) / (Pl.TkM == Slide ? 0.20f : 0.30f);
		return FMath::Clamp(FMath::Min(Dn, 1.f - U), 0.f, 1.f);
	}
	FVector2D V2(const FVector& V) { return FVector2D(V.X, V.Y); }
	FVector2D Nrm(FVector2D V, FVector2D Or) { return V.SizeSquared() > 1e-6f ? V.GetSafeNormal() : Or; }
	// which side of him a point lies on (+ his right); nearly straight ahead or behind: neither
	int32 SideOf(const FPFPlayer& Pl, FVector2D Face, FVector2D At) { const FVector2D R(Face.Y, -Face.X); const float D = FVector2D::DotProduct(At - Pl.Pos, R); return FMath::Abs(D) < 0.12f ? 0 : D > 0.f ? 1 : -1; }
	FName F(const TCHAR* Take, bool bLeft, int32 I) { return FPFSpriteSet::AnimFrame(FName(*FString::Printf(TEXT("tk23_%s_%s"), Take, bLeft ? TEXT("L") : TEXT("R"))), I); }
}
using namespace PFTackle23;

// the whistle stops every action in the same tick, so the man who was brought down for it used to stand there untouched: he falls after it
void FPFMatch::Tackle23Foul(FPFPlayer& Vic, const FPFPlayer& Off)
{
	if (!PFTackle23::On() || Vic.bKeeper || Vic.bSentOff) return;
	const int32 Sd = SideOf(Vic, Vic.Facing, Off.Pos);
	Vic.TkM = PFTackle23::Fall; Vic.bTkFoul = true; Vic.bTkL = Sd ? Sd < 0 : (Vic.Index & 1) != 0; Vic.TkT = 0.f; Vic.TkUp = 0.80f; Vic.TkFace = Vic.Facing; Vic.TkPos = FVector2D(1e6f, 0.f); Vic.bTkStand = false; Vic.TkEnd = 0.f;
}

void FPFMatch::Tackle23Tick(FPFPlayer& Pl, float Ds)
{
	if (!PFTackle23::On() || Pl.bKeeper) return;
	if (Pl.bSentOff || !Sets.IsValidIndex(Pl.SpriteSet) || !Sets[Pl.SpriteSet].Anims.Contains(TEXT("tk23_poke_R"))) { Pl.TkM = None; Pl.TkGo = 0.f; return; }
	const float S = Pl.Vel.Size(), Rate = FMath::Max(0.2f, Pl.A.AnimRate);
	const bool bFree = Pl.Act == EPFAct::None, bClip = Pl.Act == EPFAct::Clip && (Pl.Clip == TEXT("tackle") || Pl.Clip == TEXT("block"));
	// the drawn stride's own offset fades (or goes at once when something else sets the stride)
	// The run's push-off and stop keep their clocks (they set Gait, and that is a rule: the dribbler's touches); one that falls into a move of
	// these is only not drawn, and where it holds Gait still the offset walks on in its place
	if (Pl.TkM == None && Pl.GoT <= 0.f && Pl.StopT <= 0.f) Pl.bTkMute = false;
	if (Pl.TkM == None && Pl.bTkMute && bFree && Pl.GoT > 0.f) Pl.TkGo = FMath::Frac(Pl.TkGo + (S < 2.2f ? 1.2f : 1.7f) * Ds + 1.5f) - 0.5f;
	else Pl.TkGo = !bFree || ((Pl.GoT > 0.f || Pl.StopT > 0.f) && !Pl.bTkMute) || S < 0.3f ? 0.f : Pl.TkGo > 0.f ? FMath::Max(0.f, Pl.TkGo - 0.3f * Ds) : FMath::Min(0.f, Pl.TkGo + 0.3f * Ds);
	if (Phase != EPFPhase::Play && Phase != EPFPhase::Restart && Phase != EPFPhase::Out) { Pl.TkM = None; return; }

	// ---- a move begins
	auto Begin = [&](uint8 M, bool bLeft, float T0) { Pl.TkM = M; Pl.bTkL = bLeft; Pl.TkT = T0; Pl.TkN = Pl.ActN; Pl.bTkStand = Pl.bTkFoul = false; Pl.TkF = 0.f; Pl.TkUp = 9.f; Pl.TkEnd = 0.f; Pl.TkPos = Pl.Pos; Pl.TkGo = 0.f; };
	auto Foot = [&](FVector2D At) { const int32 Sd = SideOf(Pl, Pl.Facing, At); return Sd ? Sd < 0 : ((Pl.Index + Pl.ActN) & 1) != 0; };
	// a diving header: the flight, the landing and the getting up of the fall (it was one upright drawing that slid along the grass)
	const bool bDive = Pl.Act == EPFAct::Clip && Pl.Clip == TEXT("header_dive");
	if (bDive && (Pl.TkM != Fall || Pl.TkN != Pl.ActN)) Begin(Fall, ((Pl.Index + Pl.ActN) & 1) != 0, DiveT0 + Pl.ActT);
	else if (bClip && (Pl.TkM != Stand || Pl.TkN != Pl.ActN))
	{
		Begin(Stand, Foot(V2(Ball.Pos)), Pl.ActT * Rate);
		Pl.bTkLong = Pl.Clip == TEXT("block"); Pl.bTkNear = Pl.bTkLong || FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) < 0.95f;
	}
	else if (Pl.Act == EPFAct::Slide && (Pl.TkM != Slide || Pl.ActT * Rate < Pl.TkT - 0.05f)) Begin(Slide, Foot(V2(Ball.Pos)), Pl.ActT * Rate);
	else if (Pl.Act == EPFAct::Fall && Pl.Clip == TEXT("fall") && (Pl.TkM != Fall || Pl.bTkFoul || Pl.ActT < Pl.TkT - 0.05f))
	{
		// the man who brought him down: which foot he caught
		const FPFPlayer* By = nullptr; float Bd = 3.f;
		for (const FPFPlayer& O : P) if (O.Team != Pl.Team && !O.bSentOff && (O.TkM == Slide || O.TkM == Stand || O.Act == EPFAct::Slide)) { const float D = FVector2D::Distance(O.Pos, Pl.Pos); if (D < Bd) { Bd = D; By = &O; } }
		Begin(Fall, Foot(By ? By->Pos : Pl.Pos), Pl.ActT);
	}
	else if (bFree && Pl.HopT > 0.f && Pl.TkM != Hop) Begin(Hop, false, 0.36f - Pl.HopT);
	else if (bFree && Pl.TkM == None && TkOwner == Pl.Index && P.IsValidIndex(Ball.Owner) && Ball.Owner != Pl.Index && P[Ball.Owner].Team != Pl.Team && Phase == EPFPhase::Play)
	{
		const FPFPlayer& O = P[Ball.Owner];
		if (O.Act == EPFAct::Clip && O.Clip == TEXT("tackle") && O.ActT < 0.12f && S > 1.2f && FVector2D::DistSquared(O.Pos, Pl.Pos) < 9.f) Begin(Jolt, false, 0.f);
	}
	if (Pl.TkM == None) return;

	// ---- it goes on: with the action's own clock while that lasts, then by itself
	const bool bMine = (Pl.TkM == Stand && bClip) || (Pl.TkM == Slide && Pl.Act == EPFAct::Slide) || (Pl.TkM == Fall && (Pl.Act == EPFAct::Fall || bDive));
	const float Dc = Ds * (Pl.TkM == Stand || Pl.TkM == Slide ? Rate : 1.f);
	if (bMine) Pl.TkT = bDive ? DiveT0 + Pl.ActT : Pl.TkM == Fall ? Pl.ActT : Pl.ActT * Rate; else Pl.TkT += Dc;
	if ((!bFree && !bMine) || (!bMine && Pl.TkPos.X < 1e5f && FVector2D::DistSquared(Pl.Pos, Pl.TkPos) > 1.4f)) { Pl.TkM = None; return; }   // he does something else, or was put somewhere else
	Pl.TkPos = Pl.Pos;
	Pl.PlantT = Pl.TurnT = 0.f; Pl.bTkMute = true;   // none of the run's own steps in the middle of it
	if (Pl.TkM == Slide)
	{
		if (bMine) Pl.TkUp = Pl.bRestAdded ? Pl.ActLen * Rate - SlideUp : Pl.bWonBallThisSlide ? 0.44f : 0.69f;   // (won or not, he is up as the action ends)
		else Pl.TkUp = FMath::Min(Pl.TkUp, Pl.TkT);
		if (Pl.TkT < 0.09f) Pl.TkF = Pl.TkT / 0.03f;
		else if (Pl.TkT < Pl.TkUp) Pl.TkF = FMath::Min(11.f, Pl.TkF + Dc * (11.9f - Pl.TkF) / FMath::Max(Dc, Pl.TkUp - Pl.TkT));
	}
	else if (Pl.TkM == Fall)
	{
		if (bMine) Pl.TkUp = bDive ? FMath::Max(0.45f, DiveT0 + Pl.ActLen - 0.6f * FallUp) : FMath::Max(0.6f, Pl.ActLen - FallUp);   // (after a dive he is as good as up when the action ends)
		else if (!Pl.bTkFoul || S > 1.5f) Pl.TkUp = FMath::Min(Pl.TkUp, Pl.TkT);
	}
	// ---- and ends: on his feet he runs on, or stands
	const bool bRun = S > 1.f || Pl.Wish.SizeSquared() > 0.1f;
	if (Pl.TkM == Slide || Pl.TkM == Fall)
	{
		const float U = Pl.TkT - Pl.TkUp - (Pl.TkM == Slide ? UpLen : FallUp);
		if (U >= 0.f && Pl.TkEnd <= 0.f) { Pl.bTkStand = !bRun; Pl.TkEnd = 1e-4f; } else if (Pl.TkEnd > 0.f) { if (Pl.bTkStand && bRun) { Pl.bTkStand = false; Pl.TkEnd = 1e-4f; } else Pl.TkEnd += Ds; }
		if (Pl.TkEnd > (Pl.bTkStand ? 0.24f : 11.f * GoStep)) { if (!Pl.bTkStand) Pl.TkGo = FMath::Frac(0.95f - FMath::Frac(Pl.Gait) + 1.5f) - 0.5f; Pl.TkM = None; }
		return;
	}
	const int32 D = Tackle23Drawing(Pl);
	if (!Pl.bTkStand && D >= 8 && D <= 10 && !bRun) Pl.bTkStand = true;
	if (Pl.bTkStand ? D > (Pl.bTkL ? 15 : 18) : D > 12) { if (!Pl.bTkStand) Pl.TkGo = FMath::Frac((Pl.bTkL ? 0.95f : 0.45f) - FMath::Frac(Pl.Gait) + 1.5f) - 0.5f; Pl.TkM = None; }
}

// which drawing of a take he is at (a man who stands at its end counts on past the last: those are the stop's)
int32 FPFMatch::Tackle23Drawing(const FPFPlayer& Pl) const
{
	const float T = Pl.TkT;
	if (Pl.TkM == Stand)
	{
		const float Hold = Pl.bTkLong ? 0.34f : 0.16f;   // (a shot blocked: the leg stays in its way)
		return T < 0.025f ? 1 : T < 0.055f ? 2 : T < 0.085f ? 3 : T < Hold ? 4 : 5 + int32((T - Hold) / PFTackle23::Step);
	}
	if (Pl.TkM == Hop) return T < 0.36f ? 1 + int32(T / 0.06f) : 7 + int32((T - 0.36f) / PFTackle23::Step);
	return 1 + int32(T / 0.04f);   // the jolt
}

FName FPFMatch::Tackle23Pose(const FPFPlayer& Pl, const FPFSpriteSet& S) const
{
	if (Pl.TkM == None || Pl.bKeeper || !S.Anims.Contains(TEXT("tk23_poke_R"))) return NAME_None;
	auto Up = [&](const TCHAR* Take, float Len) -> FName
	{
		if (Pl.TkEnd <= 0.f) return F(Take, Pl.bTkL, FMath::Clamp(int32((Pl.TkT - Pl.TkUp) / Len * 12.f), 0, 11));
		if (Pl.bTkStand && S.Anims.Contains(TEXT("stop22"))) return FPFSpriteSet::AnimFrame(TEXT("stop22"), FMath::Min(12, 9 + int32(Pl.TkEnd / 0.06f)));
		return S.Anims.Contains(TEXT("go22")) ? FPFSpriteSet::AnimFrame(TEXT("go22"), FMath::Min(12, 2 + int32(Pl.TkEnd / GoStep))) : NAME_None;
	};
	if (Pl.TkM == Slide) return Pl.TkT < Pl.TkUp ? F(TEXT("slide"), Pl.bTkL, FMath::Clamp(int32(Pl.TkF), 0, 11)) : Up(TEXT("slideup"), UpLen);
	if (Pl.TkM == Fall) return Pl.TkT < Pl.TkUp ? F(TEXT("fall"), Pl.bTkL, Pl.TkT < 0.25f ? int32(Pl.TkT / 0.05f) : FMath::Min(11, 5 + int32((Pl.TkT - 0.25f) / 0.06f))) : Up(TEXT("fallup"), FallUp);
	const int32 D = Tackle23Drawing(Pl);
	if (Pl.bTkStand && D > (Pl.bTkL ? 8 : 9) && S.Anims.Contains(TEXT("stop22"))) return FPFSpriteSet::AnimFrame(TEXT("stop22"), FMath::Clamp(Pl.bTkL ? D - 3 : D - 6, 0, 12));   // the steps of the stop, from the foot he is on
	return F(Pl.TkM == Hop ? TEXT("hop") : Pl.TkM == Jolt ? TEXT("jolt") : Pl.bTkNear ? TEXT("block") : TEXT("poke"), Pl.bTkL, FMath::Clamp(D, 0, 12));
}

// -pftacklefilm (test only; with -pfmatch -pfwatch, off screen, as -pfrunfilm): the pad's man tackles a man who crosses in front of him. Scene =
// 16 x kind + 8 x side + direction on the screen (0 down, then anticlockwise by 45 degrees). Kinds: 0 a poke that wins it, 1 a block that wins it,
// 2 a slide that takes the ball, 3 a slide that takes the man, 4 a tackle and 5 a slide from standing with nobody there, 6 tripped for a free kick, 7 a diving header.
// Side: the man crosses from his left or his right, and (1) the tackler lets go of the stick afterwards. -pftacklescenes=0,9,34 or from/count
bool FPFMatch::TackleFilm(float Dt)
{
	static int32 On = -1; if (On < 0) On = FParse::Param(FCommandLine::Get(), TEXT("pftacklefilm")) ? 1 : 0;
	if (!On || P.Num() < 22) return false;
	static TArray<int32> List; static int32 Li = -1, Fr = 0, Who = -1, Vi = -1; static float T = 0.f, Wait = 5.f, Z0 = 1.f, Zb = 2.2f, Fd = 1.f / 30.f; static bool bStarted = false, bShot = false, bWhole = false; static TArray<FVector2D> Hold; static FVector2D Dir(1, 0), Lat(0, 1), Hit, Cam;
	if (Wait > 0.f) { Wait -= Dt; Phase = EPFPhase::Play; PresentTick(Dt); return true; }
	if (!bStarted)
	{
		bStarted = true; Z0 = CamZoom; FString L; int32 A = 0, N = 112; FParse::Value(FCommandLine::Get(), TEXT("pftacklefrom="), A); FParse::Value(FCommandLine::Get(), TEXT("pftacklecount="), N);
		if (FParse::Value(FCommandLine::Get(), TEXT("pftacklescenes="), L, false)) { TArray<FString> Q; L.ParseIntoArray(Q, TEXT(",")); for (const FString& X : Q) List.Add(FCString::Atoi(*X)); } else for (int32 i = A; i < FMath::Min(112, A + N); ++i) List.Add(i);
		FParse::Value(FCommandLine::Get(), TEXT("pftacklezoom="), Zb); float R = 30.f; FParse::Value(FCommandLine::Get(), TEXT("pffilmfps="), R); Fd = 1.f / R; bWhole = FParse::Param(FCommandLine::Get(), TEXT("pftacklewide")); T = 1e3f;
		UE_LOG(LogPF, Display, TEXT("PFHOLD %d scenes, variant %s"), List.Num(), PFTackle23::On() ? TEXT("tackle23") : TEXT("old"));
	}
	const FVector2D Mid(-4.f, 0.f); const int32 Sc = List.IsValidIndex(Li) ? List[Li] : 0, K = Sc / 16, Sd = (Sc / 8) % 2; const float Press = 0.7f, Pace = 4.6f, Sign = Sd ? -1.f : 1.f;
	if (T > (K == 6 ? 2.6f : K == 3 ? 2.9f : 2.2f))
	{
		if (Li >= 0) UE_LOG(LogPF, Display, TEXT("PFHOLD scene %d frames %d"), Sc, Fr);
		if (++Li >= List.Num()) { static float Q = 0.f; --Li; T = 1e3f; Q += Dt; Li = List.Num(); if (Q > 1.5f) FPlatformMisc::RequestExit(false); return true; }
		T = 0.f; Fr = 0; bShot = false; const int32 N = List[Li]; const float A = (N % 8) * PI / 4.f; const FVector2D Want(FMath::Sin(A), FMath::Cos(A)); float Best = -2.f;
		for (int32 d = 0; d < 72; ++d) { const FVector2D W(FMath::Cos(d * PI / 36.f), FMath::Sin(d * PI / 36.f)); const float C0 = FVector2D::DotProduct(Proj.DirToScreen(W).GetSafeNormal(), Want); if (C0 > Best) { Best = C0; Dir = W; } }
		Lat = FVector2D(Dir.Y, -Dir.X) * ((N / 8) % 2 ? -1.f : 1.f);   // the way the other man crosses: from his left to his right, or back
		Who = Vi = -1; for (const FPFPlayer& Q : P) if (!Q.bKeeper) { if (Q.Team == 0 && Who < 0) Who = Q.Index; if (Q.Team == 1 && Vi < 0) Vi = Q.Index; }
		for (FPFPlayer& Q : P) { Q.Act = EPFAct::None; Q.Vel = Q.Wish = FVector2D::ZeroVector; Q.PresClip = NAME_None; Q.DrawDir = Q.LookDir = 255; Q.PendingKick = EPFKick::None; Q.bCharging = false; Q.NoTouch = 0.f; Q.KickAnim = NAME_None; Q.Strike = 0; Q.HopT = 0.f; Q.TkM = 0; Q.TkGo = 0.f; Q.GoT = Q.StopT = Q.StillT = Q.TopT = Q.PlantT = Q.TurnT = Q.TouchT = Q.SkillT = 0.f; Q.bSentOff = false; }
		if (Hold.Num() == 0) { Hold.SetNum(P.Num()); for (FPFPlayer& Q : P) { if (FVector2D::Distance(Q.Pos, Mid) < 22.f) Q.Pos.Y = Q.Pos.Y < 0.f ? -27.f - Q.Index % 5 : 27.f + Q.Index % 5; Hold[Q.Index] = Q.Pos; } }
		Setup.bWatchOnly = false; Setup.Home.bHuman = true; Phase = EPFPhase::Play; PhaseT = 5.f; SetBanner(TEXT(""), 0); GoalT = -1.f; Highlight = 0.f; FoulX = 0; MatchClock = 10.f; HalfT = 10.f; Human = Who; Dust.Reset(); bPreShot = bPreShotHeld = false; BufPass = BufLob = BufThrough = BufShoot = 0.f;
		const int32 Kd = N / 16; FPFPlayer& H = P[Who]; FPFPlayer& V = P[Vi]; H.Facing = Dir; H.Pos = Kd == 4 || Kd == 5 ? Mid : Mid - Dir * 4.f; H.Vel = Kd == 4 || Kd == 5 ? FVector2D::ZeroVector : Dir * Pace;
		V.Facing = Lat; V.Vel = Lat * 3.6f; V.Pos = Mid - Lat * 8.f; if (Kd == 4 || Kd == 5 || Kd == 7) V.Pos = Hold[Vi];
		Ball = FPFBall(); Ball.LastTeam = 1; Ball.LastTouch = Vi; Ball.Pos = FVector(-40.f, 30.f, 0.11f); if (Kd < 3 || Kd == 6) Ball.Owner = Vi;
		Hit = Mid; Cam = Proj.ToAtlas(FVector(Mid.X, Mid.Y, 0.8f));
		UE_LOG(LogPF, Display, TEXT("PFHOLD scene %d | kind %d | side %d | dir %d"), N, Kd, (N / 8) % 2, N % 8);
		return true;
	}
	FPFPlayer& H = P[Who]; FPFPlayer& V = P[Vi];
	const int32 NS = 8; const float Hs = Fd / NS; const bool bAlone = K == 4 || K == 5 || K == 7;
	for (int32 s = 0; s < NS; ++s)
	{
		T += Hs; FPFPadInput In; const bool bOn = T < Press + 0.05f || Sd == 0; if (bOn && (!bAlone || K == 7 || T > Press + 0.3f)) In.Move = Proj.DirToScreen(Dir).GetSafeNormal();
		const float Gap = K == 0 ? 1.15f : K == 1 ? 0.72f : K == 2 ? 2.0f : K == 3 ? 1.7f : 1.0f, Tv = K == 2 || K == 3 ? 0.14f : 0.f;   // how far off the ball is as he goes in; when the slide gets there
		if (!bShot && T >= Press)
		{
			bShot = true; Hit = H.Pos + Dir * Gap;
			if (K == 2 || K == 3 || K == 5) In.bShootPressed = In.bShootHeld = true; else if (K == 7) { StartClip(H, TEXT("header_dive")); H.NoTouch = 0.9f; Ball.Pos = FVector(H.Pos + Dir * 0.7f, 1.55f); Ball.Vel = FVector(Dir * 13.f, 1.f); }
			else if (K != 6) In.bLob = In.bLobHeld = true;
		}
		const FVector2D HP = H.Pos;
		Step(Hs, In); Phase = K == 6 && bShot ? Phase : EPFPhase::Play; Human = Who; Ball.bSaved = false;
		if (!bAlone && !(K == 6 && bShot))
		{
			// he runs across on a line of his own (the match moves him only while he falls)
			if (V.Act == EPFAct::Clip) V.Act = EPFAct::None; V.PendingKick = EPFKick::None; V.AIThink = 5.f; V.Strike = 0;
			if (!bShot) Hit = HP + Dir * (Gap + FMath::Max(0.f, Press - T) * Pace);
			if (V.Act == EPFAct::None) { V.Pos = V.TkM == PFTackle23::Fall || T > Press + 1.2f ? V.Pos : Hit + Lat * (3.6f * (T - Press - Tv) - 0.3f); V.Vel = Lat * 3.6f; V.Wish = V.Vel; V.Facing = Lat; }
			if (!bShot && K != 3) { Ball.Owner = Vi; Ball.Pos = FVector(V.Pos + V.Facing * 0.3f, 0.11f); }
			if (K == 3) { Ball.Owner = -1; Ball.Pos = FVector(-40.f, 30.f, 0.11f); Ball.Vel = FVector::ZeroVector; }
		}
		if (bShot && T < Press + Hs * 1.5f && K < 2 && Ball.Owner != Who) { Ball.Owner = Who; Ball.Vel = FVector::ZeroVector; V.NoTouch = 0.5f; Ball.LastTouch = Who; Ball.LastTeam = 0; BufLob = BufThrough = 0.f; }   // (the film's tackle always wins it, as a tackle in a match that does)
		if (K == 6 && bShot && T < Press + Hs * 1.5f) { StartClip(H, TEXT("tackle")); V.Act = EPFAct::Fall; V.Clip = TEXT("fall"); V.ActT = 0.f; V.ActLen = PFClips::Get(V.Clip).Length(); V.Vel *= 0.4f; bSoftFoul = true; Foul(H, V); bSoftFoul = false; Human = Who; }
		for (FPFPlayer& Q : P) if (Q.Index != Who && (Q.Index != Vi || bAlone)) { Q.Pos = Hold[Q.Index]; Q.Vel = Q.Wish = FVector2D::ZeroVector; Q.Act = EPFAct::None; Q.TkM = 0; }
		MatchClock += Hs / 60.f;
	}
	if (bAlone && K != 7 && (Fr == 22 || Fr == 30 || Fr == 45)) UE_LOG(LogPF, Display, TEXT("PFHOLD %d at %d: act %d %s %.2f, wish %.2f, v %.2f, preshot %d, charge %.2f, ant %.2f, owner %d, phase %d, ball %.1f %.1f, human %d of %d, tk %d"), Sc, Fr, int32(H.Act), *H.Clip.ToString(), H.ActT, H.Wish.Size(), H.Vel.Size(), bPreShot ? 1 : 0, H.Charge, AntT, Ball.Owner, int32(Phase), Ball.Pos.X, Ball.Pos.Y, Human, Who, H.TkM);
	PresentTick(Fd / GameSpeed); AtmosTime += Fd;
	const FVector2D Two = (H.Pos + V.Pos) * 0.5f, At = K == 6 && bShot ? V.Pos : (K == 2 || K == 3) && FVector2D::Distance(H.Pos, V.Pos) < 4.f ? Two : H.Pos, Cw = Proj.ToAtlas(FVector(At.X, At.Y, 0.8f));
	Cam = Fr == 0 ? Cw : FMath::Lerp(Cam, Cw, 0.35f);
	CamZoom = Z0 * (bWhole ? 1.f : Zb); CamCenter = CamFocusS = Cam; CamVel = FVector2D::ZeroVector; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ghold_%02d_B_%03d.png"), Sc, Fr++), false, false);
	return true;
}
