#include "PFMatch.h"
#include "PFFrame25.h"
#include "Async/ParallelFor.h"
#include "PFTactics.h"
#include "PFWeather19.h"
#include "PFFans19.h"
#include "PFMoves.h"
#include "PFAnim18.h"
#include "PFRun22.h"
#include "PFTackle23.h"
#include "UnrealClient.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "CanvasItem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PFWorld.h"
#include "PFFlow.h"
#include "PFBallPlay.h"   // v0.18 match-ball

namespace
{
	// GoalH: the owner's goal art is drawn at the players' half height (Tools/pipeline/goals.py), like the ball, so the
	// real 2.44 m bar is where it's drawn (owner v0.7: goals at realistic size)
	constexpr float HalfLen = 52.5f, HalfWid = 34.f, GoalHalf = 3.66f, GoalH = 2.44f;
	constexpr float G = 13.0f;   // v0.9.5 (ISS study: its ball falls at ~16 m/s2, 1.6x real, so it flies and lands with weight): between the two
	// v0.11.4 (owner: "a 60 overall player is way better than a 50 overall, and a 70 way better than a 60"): every rating
	// counts 1.35 times as far from 62 (50 plays as 46, 70 as 73, 80 as 86); -pfoldratings is the plain scale, for A/B
	inline float RateK(float S, float K) { static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("pfoldratings")); return FMath::Clamp(((bOld ? S : 62.f + (S - 62.f) * K) - 1.f) / 98.f, 0.f, 1.f); }
	inline float T01(uint8 S) { return RateK(float(S), 1.35f); }
	inline FVector2D V2(const FVector& V) { return FVector2D(V.X, V.Y); }
	inline FVector2D SafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	inline FVector2D Rot(FVector2D V, float Deg) { const float R = FMath::DegreesToRadians(Deg); const float C = FMath::Cos(R), S = FMath::Sin(R); return FVector2D(V.X * C - V.Y * S, V.X * S + V.Y * C); }
	FLinearColor SRGBf(const FLinearColor& C) { return C; } // kit colours are passed as sRGB code values; the material linearises
}

// ------------------------------------------------------------------------------------------------ ability curves
int32 FPFStats::Overall(bool bKeeper) const
{
	if (bKeeper) return FMath::RoundToInt(Keeping * 0.6f + Reactions * 0.2f + Positioning * 0.1f + Passing * 0.1f);
	return FMath::RoundToInt((Pace + Accel + Agility + Control + Passing + Shooting + Tackling + Positioning + Reactions + Heading) / 10.f);
}

// v0.17 candidate, behind -pffans2 (off by default): the owner's France 98 supporters, pixelized into our 64 x 80 sheet
// layout (GameData/Fans2/<nation>.png, Tools/coupe/fans2.py). The away nation's own fans take the away end's two slots.
FString PFFanSheet(const FString& HomeSlug, const FString& AwaySlug, FPFStadium3D& St)
{
	static const bool bFans2 = PF::Ship(TEXT("fans2"));   // v0.17 ship state: on (-pfnofans2: the old crowd)
	const FString Old = FString::Printf(TEXT("GameData/Fans/%s.png"), *HomeSlug);
	if (!bFans2) return Old;
	const FString F2 = FString::Printf(TEXT("GameData/Fans2/%s.png"), *HomeSlug), A2 = FString::Printf(TEXT("GameData/Fans2/%s.png"), *AwaySlug);
	if (!FPaths::FileExists(PF::DataPath(F2))) return Old;
	St.SetAwaySheet(!AwaySlug.IsEmpty() && FPaths::FileExists(PF::DataPath(A2)) ? A2 : FString());
	return F2;
}

float FPFMatch::CamZoom = 3.588f;   // v0.9.6: 15% closer than v0.9.5;   // NEAR: 2 * 64 / (22.533 * 0.5 * 1.82), so a sprite pixel is exactly 2x2 screen pixels at 1080p (ISS framing)
float FPFMatch::CamLead = 0.f;
float FPFMatch::CamBiasY = 0.f;
float FPFMatch::CamSpeed = 1.f;
bool FPFMatch::bCamLock = false;
float FPFMatch::CamDead = 0.06f;
float FPFMatch::HeightScale = 0.6f;   // v0.9.6: back to the v0.9.1 size (UPFFlow::ApplyCamera); -pfscale=X overrides
float FPFMatch::NormalSpeed = 0.656f;
float FPFMatch::GameSpeed = 0.656f;   // v0.10 (owner: "a touch too fast, probably 15% too fast ... so the animations can really play themselves out"); 1.05 at v0.9.2, 0.95 at v0.9.1, 0.85 before
int64 FPFMatch::Diag[72] = {};
int64 FPFMatch::AtkDiag[24] = {};

int32 FPFMatch::TeamOverall(int32 Team) const
{
	int32 Sum = 0, N = 0;
	for (const FPFPlayer& Pl : P) if (Pl.Team == Team && !Pl.bSentOff) { Sum += Pl.Setup.Stats.Overall(Pl.bKeeper); ++N; }   // v0.9.4: the men still on the pitch
	return N ? FMath::RoundToInt(float(Sum) / N) : 0;
}

FPFAbility PFAbility(const FPFStats& S, bool bKeeper)
{
	// Wide, non-linear spreads on purpose (docs/DESIGN.md, "Talent you can see").
	FPFAbility A;
	const float Pace = RateK(S.Pace, 1.2f) /* pace a little less, or a 90 is uncatchable */, Acc = T01(S.Accel), Agi = T01(S.Agility), Ctl = T01(S.Control), Pas = T01(S.Passing),
		Sho = T01(S.Shooting), Tac = T01(S.Tackling), Rea = T01(S.Reactions), Hea = T01(S.Heading), Kee = T01(S.Keeping);
	// v0.9.2 (owner: "a crazy difference ... bad players play really bad and great players play really well"): every
	// spread is wider again, and bites hardest at the bottom
	// v0.10.5 (owner: "the other team is way faster ... sprinting really hard ... really hard to play"): the pace spread
	// made an elite forward (pace ~80) sprint 10.3 m/s against a lower club's defender (pace ~50) at 6.9 m/s - 50% quicker,
	// uncatchable. Now 5.6 .. 8.3 m/s with a gentler sprint, so the same pair is 8.5 vs 7.8 (pace still tells, by ~10%).
	// -pfoldpace brings back the v0.9.2 spread for A/B.
	static const bool bOldPace = FParse::Param(FCommandLine::Get(), TEXT("pfoldpace"));
	A.MaxSpeed = bOldPace ? 3.0f + 6.9f * FMath::Pow(Pace, 1.45f) : 5.0f + 3.6f * FMath::Pow(Pace, 1.3f);   // old 3.0 .. 9.9 m/s; v0.11.3: 5.0 .. 8.6 (owner: "great players and bad players on different levels")
	A.SprintMul = bOldPace ? 1.08f + 0.22f * Pace : 1.12f + 0.12f * Pace;   // v0.11.3: sprint 7.4 m/s (45) .. 10.0 (90) (Fable review: 10.5 was v0.9.2's 'uncatchable' gap)
	A.Accel = 7.f + 36.f * FMath::Pow(Acc, 1.5f);                // 0 -> 7 m/s in ~1 s (sluggish) .. ~0.16 s (explosive)
	A.TurnRate = 1100.f + 1700.f * FMath::Pow(Agi, 1.3f);        // deg/s: a full about-turn in 0.16 s .. 0.06 s (arcade)
	A.TurnKeep = 0.35f + 0.5f * FMath::Pow(Agi, 1.1f);           // speed kept through a sharp cut (AI; the pad's player keeps more, see MovePlayers)
	A.TouchDist = 3.5f - 3.0f * FMath::Pow(Ctl, 0.8f);           // 3.5 m heavy touch .. 0.5 m glued
	A.FirstTouchErr = 1.25f * FMath::Pow(1.f - Ctl, 1.3f);
	A.PassErrDeg = 22.f - 21.5f * FMath::Pow(Pas, 0.8f);
	A.PassPower = 0.8f + 0.4f * Pas;
	A.ShotErrDeg = 26.f - 23.f * FMath::Pow(Sho, 0.8f);
	A.ShotPower = 18.f + 22.f * Sho;   // v0.9.2: 18 .. 40 m/s at full power (v0.9: 23 .. 38)
	A.ReactSec = 0.85f - 0.77f * Rea;
	A.AnimRate = 0.95f + 0.4f * (Pace * 0.5f + Agi * 0.5f);
	A.TackleReach = 0.9f + 0.9f * Tac;
	A.TackleWin = 0.05f + 0.88f * Tac;
	A.HeadReach = 1.6f + 1.2f * Hea;
	A.KeeperReach = bKeeper ? 1.9f + 2.1f * FMath::Pow(Kee, 1.1f) : 0.8f;   // v0.7: a touch less (keepers no longer lose caught balls to attackers)
	A.KeeperReact = bKeeper ? 0.28f - 0.22f * Kee : 0.6f;
	// v0.16 (owner: "a 95 overall player should burn past a 62 overall player. Add more velocity, where better players are
	// significantly better"; "a 95 overall player is having a hard time scoring on a 60 overall goalkeeper"): the pace,
	// burst and turn spreads widen at the top, and a keeper's reach and reading of a shot follow his rating much more
	// (reach 2.4 m at 45 .. 3.0 at 60 .. 4.2 at 90; reading 0.22 .. 0.16 .. 0.05 s). -pfoldratings2: the v0.15 curves.
	static const bool bOld16 = FParse::Param(FCommandLine::Get(), TEXT("pfoldratings2"));
	if (!bOld16 && !bOldPace)
	{
		A.MaxSpeed = 4.8f + 4.0f * FMath::Pow(Pace, 1.35f);          // 6.9 m/s (62) .. 8.8 (95)
		A.SprintMul = 1.10f + 0.16f * Pace;                           // sprint 8.3 (62) .. 11.1 m/s (95)
		A.Accel = 6.f + 40.f * FMath::Pow(Acc, 1.6f);                 // a plodder takes a second to get going, a flyer a fifth
		A.TurnKeep = 0.30f + 0.6f * FMath::Pow(Agi, 1.2f);
		A.KeeperReach = bKeeper ? 1.6f + 2.6f * FMath::Pow(Kee, 1.25f) : 0.8f;
		A.KeeperReact = bKeeper ? 0.32f - 0.27f * Kee : 0.6f;
	}
	return A;
}

// ------------------------------------------------------------------------------------------------ setup
int32 FPFMatch::SpriteFor(const FString& Id)
{
	if (const int32* I = SetIndex.Find(Id)) return *I;
	FPFSpriteSet S;
	if (!S.Load(Id))
	{
		UE_LOG(LogPF, Warning, TEXT("PF sprite set %s missing"), *Id);
		return Sets.Num() ? 0 : -1;
	}
	const int32 I = Sets.Add(MoveTemp(S));
	SetIndex.Add(Id, I);
	return I;
}

// v0.23.2 kitpick24: another kit chosen on the kick-off screen: the men put on the shirts Setup now says
void FPFMatch::Dress24()
{
	for (FPFPlayer& Pl : P)
	{
		const FPFTeamSetup& TS = Pl.Team == 0 ? Setup.Home : Setup.Away; if (TS.Figure.IsEmpty()) continue;
		const FString Fig = Pl.bKeeper && !TS.KeeperFigure.IsEmpty() ? TS.KeeperFigure : TS.Figure;
		Pl.SpriteSet = SpriteFor(FString::Printf(TEXT("W98/%s_%s"), *Fig, Pl.bKeeper ? TEXT("keeper") : TS.bAwayKit ? TEXT("away") : TEXT("player")));
		if (!Pl.bKeeper) continue;
		const bool bFrontNow = Pl.SetFront >= 0; if (bFrontNow) Pl.SetFront = Pl.SpriteSet;
		if (Pl.SetBack >= 0) { const FString Bid = FString::Printf(TEXT("W98/%s_keeperback"), *Fig); const int32 B = SpriteFor(Bid); if (SetIndex.Contains(Bid)) Pl.SetBack = B; }
	}
}

// ------------------------------------------------------------------------------------------------ laws of the game
static constexpr float DiveMoveT = 0.35f;     // keeper dive: seconds to cover his reach (v0.7 balance; he lands and slides the rest)
static constexpr float DiveFlightT = 0.22f;   // keeper dive: seconds in the air (ISS: a short lunge, then he lies flat; docs/ISS_STUDY.md)
// v0.9.5 (ISS Deluxe frame-by-frame study, docs/ISS_STUDY.md 8): one long-held stretched pose in the air - a flat
// low/penalty dive 0.28 s, a top-corner dive 0.47 s on a 35-45 degree diagonal - covering about 2-2.8 m, then down
static float DiveFlightFor(const FPFPlayer& Pl) { return Pl.Clip.ToString().Contains(TEXT("high")) ? 0.45f : 0.29f; }
static float DiveMoveFor(const FPFPlayer& Pl) { return DiveFlightFor(Pl) + 0.08f; }
static float PFCadA = 1.f, PFCadB = 0.44f;   // run cadence scale and stride growth (s), see MovePlayers; -pfcada= / -pfcadb= to tune
static bool PFAB(int32 N) { static int32 V = -1; if (V < 0) { V = 0; FParse::Value(FCommandLine::Get(), TEXT("pfab="), V); } return V == N; }   // A/B test switches (simtest only)
// v0.25.1 fast25: the through ball's sums end as soon as their answer is known, and its passes are tried side by side (PadThroughPick, ThroughSpace)
static bool Fast25() { static const bool b = PF::Ship(TEXT("fast25")); return b; }

bool FPFMatch::InOwnBox(int32 Team, FVector2D Pos) const
{
	if (PFAB(2)) return true;
	// penalty area: 16.5 m from the goal line, 40.32 m wide
	const float OwnX = -AttackDir(Team) * HalfLen;
	return FMath::Abs(Pos.X - OwnX) < 16.5f && FMath::Abs(Pos.X) <= HalfLen + 0.5f && FMath::Abs(Pos.Y) < 20.16f;
}

bool FPFMatch::CanHandle(const FPFPlayer& K) const
{
	if (!K.bKeeper || !InOwnBox(K.Team, K.Pos) || !InOwnBox(K.Team, V2(Ball.Pos))) return false;
	if (PFAB(4)) return true;
	// back-pass (Law 12): a ball deliberately kicked to him by a team-mate, or thrown in by one, is for his feet.
	// Headers, chests, deflections and blocks (LastKind Header / 17 / 18) are fine. His own release can't be re-handled.
	if (Ball.LastTeam == K.Team)
	{
		const EPFKick Kd = EPFKick(FMath::Clamp(Ball.LastKind, 0, 15));
		const bool bFootOrThrow = Ball.LastKind < 16 && (Kd == EPFKick::Pass || Kd == EPFKick::Lob || Kd == EPFKick::Through || Kd == EPFKick::Clear
			|| Kd == EPFKick::Shot || Kd == EPFKick::Volley || Kd == EPFKick::Throw || Kd == EPFKick::Punt);
		if (bFootOrThrow) return false;
	}
	return true;
}

void FPFMatch::GiveKeeperHands(FPFPlayer& K)
{
	Ball.Owner = K.Index; Ball.Vel = FVector::ZeroVector; Ball.LastTouch = K.Index; Ball.LastTeam = K.Team;
	bKeeperHands = true; HoldT = 0; Diag[34]++;
	// holds it a moment while his team spreads (never near the 8 s limit); v0.10.3 (fable_iss_advice_v3 P3.19, ISS: about
	// 4 s): 2.5-4 s, a breathing space between the crowd's swells (was 1.4-2.6)
	K.AIThink = bOldAtmos ? Rng.Range(1.4f, 2.6f) : Rng.Range(1.6f, 2.8f);   // v0.11.4 (owner: he "waits forever"): was 2.5-4
	{ const FPFTeamSetup& TS = K.Team == 0 ? Setup.Home : Setup.Away; if (TS.bHuman && !Setup.bWatchOnly) SwitchHuman(K.Index); }
}

float FPFMatch::SecondLastX(int32 DefTeam, int32 AttackD) const
{
	// the two defenders nearest their own goal line (keeper included); the second of them sets the offside line
	float A = -1e9f, B = -1e9f;
	for (const FPFPlayer& O : P)
	{
		if (O.Team != DefTeam || O.bSentOff) continue;
		const float X = O.Pos.X * AttackD;
		if (X > A) { B = A; A = X; } else if (X > B) B = X;
	}
	return B;
}

void FPFMatch::MarkOffside(const FPFPlayer& Kicker)
{
	if (Setup.Mode35) { OffsideMask = 0; return; }   // v0.35
	// Law 11: judged when a team-mate plays the ball. Offside position = in the opponents' half, nearer their goal
	// line than both the ball and the second-last opponent (level is onside). Being there is no offence on its own:
	// it becomes one when he plays the ball before an opponent does.
	OffsideMask = 0; OffsideTeam = Kicker.Team; Diag[36]++;
	if (bNoOffsideKick) { bNoOffsideKick = false; return; }
	const int32 D = AttackDir(Kicker.Team);
	const float Line = FMath::Max(SecondLastX(1 - Kicker.Team, D), Ball.Pos.X * D);
	for (const FPFPlayer& Q : P)
		if (Q.Team == Kicker.Team && Q.Index != Kicker.Index && !Q.bSentOff && !Q.bKeeper && Q.Pos.X * D > 0.f && Q.Pos.X * D > Line + 0.25f && Q.Index < 32)
			{ OffsideMask |= 1u << Q.Index; Diag[35]++; }
}

void FPFMatch::IndirectFreeKick(int32 Team, FVector2D Spot, const TCHAR* Msg)
{
	Sfx.Add(TEXT("whistle_short"));
	Restart = EPFRestart::FreeKick; RestartTeam = Team; bIndirectFK = true;
	RestartSpot = FVector2D(FMath::Clamp(Spot.X, -HalfLen + 2.f, HalfLen - 2.f), FMath::Clamp(Spot.Y, -HalfWid + 1.f, HalfWid - 1.f));
	// an indirect free kick inside the goal area is taken from its line (Law 13)
	if (FMath::Abs(RestartSpot.X) > HalfLen - 5.5f && FMath::Abs(RestartSpot.Y) < 9.16f) RestartSpot.X = FMath::Sign(RestartSpot.X) * (HalfLen - 5.5f);
	SetBanner(Msg, 1.8f);
	PlaceForRestart();
}

void FPFMatch::Offside(FPFPlayer& Pl)
{
	Diag[32]++;
	// the assistant on that half raises his flag
	const int32 L = Pl.Pos.X < 0 ? 1 : 2;
	if (Officials.IsValidIndex(L)) { Officials[L].Act = EPFAct::Clip; Officials[L].Clip = TEXT("lino_flag"); Officials[L].ActT = 0; Officials[L].ActLen = 1.6f; }
	OffsideMask = 0;
	IndirectFreeKick(1 - Pl.Team, Pl.Pos, TEXT("OFFSIDE"));
}

void FPFMatch::EnforceRestartDistances()
{
	if (PFAB(5)) return;
	// Law 13 / 15 / 16 / 17: opponents 9.15 m from a free kick or corner, 2 m from a throw-in, out of the penalty
	// area at a goal kick; at a penalty everyone but the taker and the keeper is outside the area and the arc.
	if (Phase != EPFPhase::Restart) return;
	const float Min = Restart == EPFRestart::ThrowIn ? 2.f : (Restart == EPFRestart::FreeKick || Restart == EPFRestart::Corner) ? 9.15f : 0.f;
	for (FPFPlayer& Pl : P)
	{
		if (Pl.Index == RestartTaker || Pl.bSentOff) continue;
		if (Restart == EPFRestart::Penalty)
		{
			const int32 D = FMath::Sign(RestartSpot.X);
			if (Pl.bKeeper && Pl.Team != RestartTeam) continue;
			if (Pl.Pos.X * D > HalfLen - 20.3f) Pl.Pos.X = D * (HalfLen - 20.3f);
			continue;
		}
		if (Pl.Team == RestartTeam) continue;
		if (Restart == EPFRestart::GoalKick)
		{
			if (InOwnBox(RestartTeam, Pl.Pos)) Pl.Pos.X = -AttackDir(RestartTeam) * (HalfLen - 16.8f);
			continue;
		}
		if (Min > 0)
		{
			const FVector2D Off = Pl.Pos - RestartSpot;
			const float Dd = Off.Size();
			if (Dd < Min) Pl.Pos = RestartSpot + SafeN(Off, SafeN(GoalCentre(RestartTeam, false) - RestartSpot)) * Min;
		}
	}
}

int32 FPFMatch::ClubSpriteFor(const FString& Id)
{
	if (const int32* I = SetIndex.Find(Id)) return *I;
	FPFSpriteSet S;
	if (!S.Load(Id)) { SetIndex.Add(Id, -1); return -1; }
	const int32 I = Sets.Add(MoveTemp(S));
	SetIndex.Add(Id, I);
	return I;
}

static UTexture2D* MakeEllipse(int32 W, int32 H, bool bRing)
{
	UTexture2D* T = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
	T->Filter = TF_Nearest; T->SRGB = true; T->NeverStream = true;
	FColor* D = static_cast<FColor*>(T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
	for (int32 y = 0; y < H; ++y)
		for (int32 x = 0; x < W; ++x)
		{
			const float nx = (x + 0.5f - W * 0.5f) / (W * 0.5f), ny = (y + 0.5f - H * 0.5f) / (H * 0.5f);
			const float r = FMath::Sqrt(nx * nx + ny * ny);
			FColor C(0, 0, 0, 0);
			if (bRing) { if (r <= 1.f && r > 0.72f) C = FColor(255, 255, 255, 255); }
			else if (r <= 1.f) C = FColor(0, 0, 0, 165);
			D[y * W + x] = C;
		}
	T->GetPlatformData()->Mips[0].BulkData.Unlock();
	T->UpdateResource();
	return T;
}

void PFGkMotionNewMatch();   // PFGkMotion.cpp
void FPFMatch::Init(const FPFMatchSetup& InSetup)
{
	PFGkMotionNewMatch();
	Setup = InSetup;
	Surf = PFBallPhys::Surface(Setup.Weather);
	// v0.10.3 (play test E03: "T./O. Hartigan in 08, J./L. Illingworth in 05"): no surname twice in a match - a generated
	// name that repeats one already used (either side) is drawn again from that club's own name stream
	{
		auto Sur = [](const FString& N) { FString L, R; return N.Split(TEXT(" "), &L, &R, ESearchCase::IgnoreCase, ESearchDir::FromEnd) ? R : N; };
		TSet<FString> Used;
		for (FPFTeamSetup* T : { &Setup.Home, &Setup.Away })
		{
			PF::FRng NR(uint64(GetTypeHash(T->ClubSlug + T->Name)) * 40503ull + 7);
			for (FPFPlayerSetup& PS : T->XI)
			{
				for (int32 k = 0; k < 60 && T->bGenNames && Used.Contains(Sur(PS.Name)); ++k) PS.Name = PFWorld::RandomName(NR);
				Used.Add(Sur(PS.Name));
			}
		}
	}
	Rng = PF::FRng(Setup.Seed);
	FParse::Value(FCommandLine::Get(), TEXT("pfcada="), PFCadA); FParse::Value(FCommandLine::Get(), TEXT("pfcadb="), PFCadB);
	{ float Hs = HeightScale; if (FParse::Value(FCommandLine::Get(), TEXT("pfscale="), Hs)) HeightScale = FMath::Clamp(Hs, 0.25f, 2.f); }
	bOldAnims = FParse::Param(FCommandLine::Get(), TEXT("pfoldanims"));
	bOldAtmos = FParse::Param(FCommandLine::Get(), TEXT("pfoldatmos"));   // v0.10.3: the v0.10.2 crowd, HUD and whistle (A/B)
	AtmosRng = PF::FRng(Setup.Seed * 7919 + 17);   // v0.10.3: its own dice, so the match's random stream is unchanged
	AddedT = 0.f; AddedRoll = AtmosRng.Range(0.f, 6.f);
	FParse::Value(FCommandLine::Get(), TEXT("pfbeatset="), CloseBeatSet); FParse::Value(FCommandLine::Get(), TEXT("pfbeatunset="), CloseBeatUnset);   // v0.10.3 sim tuning
	FParse::Value(FCommandLine::Get(), TEXT("pfaibeat="), AIBeatK); FParse::Value(FCommandLine::Get(), TEXT("pfairatew="), AIRateW);   // v0.16 sim tuning
	FParse::Value(FCommandLine::Get(), TEXT("pfaiduel="), AIDuelK); FParse::Value(FCommandLine::Get(), TEXT("pfreaddead="), ReadDead); FParse::Value(FCommandLine::Get(), TEXT("pfreadlag="), ReadLagK); FParse::Value(FCommandLine::Get(), TEXT("pfreadtackle="), ReadTackleK);
	Proj.Load();
	bStadium3D = !FParse::Param(FCommandLine::Get(), TEXT("pfoldstadium"));   // v0.9.8: one 3D ground for every match; -pfoldstadium = the painted plate
	if (!bStadium3D) Stadium = PF::LoadTexture(FString::Printf(TEXT("ArtSource/Packs/R08_Final_93_Club_Stadiums_4K/Clubs/%s/%s_Stadium_4K.png"), *Setup.StadiumSlug, *Setup.Stage));   // full size, point-sampled (M_PFStadium blends the edges)
	// owner v0.7: the stadium art exactly as provided (crisp, nearest pixels); M_PFStadium is kept but off
	if (UMaterialInterface* SMat = FParse::Param(FCommandLine::Get(), TEXT("pfsharpstadium")) ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PF/M_PFStadium.M_PFStadium")) : nullptr)
	{
		StadiumMid = UMaterialInstanceDynamic::Create(SMat, GetTransientPackage());
		StadiumMid->SetTextureParameterValue(TEXT("Tex"), Stadium);
	}
	UE_LOG(LogPF, Log, TEXT("PF stadium %s %s: %s"), *Setup.StadiumSlug, *Setup.Stage, StadiumMid ? TEXT("sharp painted plate") : TEXT("3D ground (painted plate off)"));   // v0.10.5: "material missing" read as a fault
	BallTex = PF::LoadTexture(TEXT("GameData/Ball/ball_sheet.png"), true, true);
	ShadowTex = MakeEllipse(26, 9, false);
	RingTex = MakeEllipse(30, 12, true);
	CursorTex = PF::LoadTexture(TEXT("GameData/UI/ico_cursor_south.png"));

	// HD pitch (the plate's own grass is 1280x720 art upscaled; goals are drawn in code at the same resolution)
	if (UMaterialInterface* PM = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PF/M_PFPitch.M_PFPitch")))
		PitchMid = UMaterialInstanceDynamic::Create(PM, GetTransientPackage());
	if (UMaterialInterface* PV = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PF/M_PFPitch28.M_PFPitch28"))) PitchMidV = UMaterialInstanceDynamic::Create(PV, GetTransientPackage());
	if (UMaterialInterface* PB = LoadObject<UMaterialInterface>(nullptr, PF::Ship(TEXT("sharp33")) ? TEXT("/Game/PF/M_PFBoard33.M_PFBoard33") : TEXT("/Game/PF/M_PFBoard29.M_PFBoard29"))) PitchMidB = UMaterialInstanceDynamic::Create(PB, GetTransientPackage());   // v0.29: the mouse game's ground
	//   // v0.28: the same grass with depth (views)
	// the crowd: the owner's supporter sprites in this stadium's own seats
	// the home club's supporters wear its colours (Tools/pipeline/fans.py); the plain set if this ground has none
	FanTex = PF::LoadTexture(FString::Printf(TEXT("GameData/Fans/%s.png"), *Setup.StadiumSlug));
	if (!FanTex) FanTex = PF::LoadTexture(TEXT("GameData/Fans/fans.png"));
	Fans.Reset();
	const FString SeatFile = FString::Printf(TEXT("GameData/Fans/%s.json"), *Setup.StadiumSlug);   // only the old painted grounds have seats
	if (TSharedPtr<FJsonObject> FJ = FPaths::FileExists(PF::DataPath(SeatFile)) ? PF::LoadJson(SeatFile) : nullptr)
		for (const TSharedPtr<FJsonValue>& V : FJ->GetArrayField(TEXT("fans")))
		{
			const TArray<TSharedPtr<FJsonValue>>& A = V->AsArray();
			Fans.Add(FIntVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()));
		}
	// goals: the owner's goal art (R08 stadium pack, 6 px per atlas texel), shadow + rear net behind, front frame depth-sorted
	if (TSharedPtr<FJsonObject> GL = PF::LoadJson(TEXT("ArtSource/Packs/R08_Final_93_Club_Stadiums_4K/Goals/Goal_Layout.json")))
	{
		const TSharedPtr<FJsonObject>* Stages; const TSharedPtr<FJsonObject>* St;
		if (GL->TryGetObjectField(TEXT("stages"), Stages) && (*Stages)->TryGetObjectField(Setup.Stage, St))
			for (int32 g = 0; g < 2; ++g)
			{
				const TSharedPtr<FJsonObject>* Gg;
				if (!(*St)->TryGetObjectField(g == 0 ? TEXT("South_Goal") : TEXT("North_Goal"), Gg)) continue;
				const TSharedPtr<FJsonObject>& At = (*Gg)->GetObjectField(TEXT("Close_6x"));
				auto LoadLayer = [&](const TCHAR* Key, FGoalLayer& L)
				{
					const TSharedPtr<FJsonObject>* O;
					if (!At->TryGetObjectField(Key, O)) return;
					// the owner's goal art squashed to the players' half height (Tools/pipeline/goals.py), same placement
					L.Tex = PF::LoadTexture(FString::Printf(TEXT("GameData/Goals/%s/%s_%s.png"), *Setup.Stage, g == 0 ? TEXT("South_Goal") : TEXT("North_Goal"), Key), true, true);
					const TArray<TSharedPtr<FJsonValue>>& R = (*O)->GetArrayField(TEXT("xywh_4k_px"));
					L.XY = FVector2D(R[0]->AsNumber(), R[1]->AsNumber()); L.WH = FVector2D(R[2]->AsNumber(), R[3]->AsNumber());
				};
				LoadLayer(TEXT("Shadow"), GoalShadow[g]); LoadLayer(TEXT("Rear_Net"), GoalRear[g]); LoadLayer(TEXT("Front_Frame"), GoalFront[g]);
			}
	}
	if (TSharedPtr<FJsonObject> PJ = PF::LoadJson(TEXT("GameData/Pitch/pitch.json")))
	{
		PitchX0 = PJ->GetNumberField(TEXT("x0")); PitchY0 = PJ->GetNumberField(TEXT("y0"));
		const TSharedPtr<FJsonObject>* Tn;
		const TArray<TSharedPtr<FJsonValue>>* Tv;
		if (PJ->TryGetObjectField(TEXT("tint"), Tn) && (*Tn)->TryGetArrayField(Setup.Stage, Tv) && Tv->Num() == 3)
			PitchTint = FLinearColor((*Tv)[0]->AsNumber(), (*Tv)[1]->AsNumber(), (*Tv)[2]->AsNumber(), 1.f);
	}
	if (bStadium3D)
	{
		FPFProjection Pv = Proj; Pv.Az *= HeightScale;
		Stadium3D.SetPlace(Setup.Venue, Setup.Weather);   // v0.19: the town's own ground and city (switches grounds19, city19)
		Stadium3D.Build(Pv, PFFanSheet(Setup.Home.ClubSlug.IsEmpty() ? Setup.StadiumSlug : Setup.Home.ClubSlug, Setup.Away.ClubSlug, Stadium3D), Setup.Home.Kit.Shirt, Setup.Home.Kit.Trim, Setup.Stage, GetTypeHash(Setup.Venue.IsEmpty() ? Setup.StadiumSlug : Setup.Venue));
		ViewReady30();   // v0.30: the mouse game's five as well
	}

	P.Reset();
	for (int32 t = 0; t < 2; ++t)
	{
		const FPFTeamSetup& TS = t == 0 ? Setup.Home : Setup.Away;
		for (const FPFPlayerSetup& PS : TS.XI)
		{
			FPFPlayer Pl;
			Pl.Setup = PS; Pl.Team = t; Pl.Index = P.Num();
			Pl.bKeeper = PS.Role == EPFRole::GK;
			Pl.A = PFAbility(PS.Stats, Pl.bKeeper);
			// v0.12 (owner: "remove the pixel players from the game because now we are using these sprites ... no animations go
			// into the match engine unless I approve it"): every player is the owner's WC98 man in his nation's kit, a still
			// figure until a take is approved. The old bodies (O, K, B, N, P01, PK1, Clubs) are gone from the game; git has them.
			const FString Own = TS.Figure.IsEmpty() ? FString(t == 0 ? TEXT("france") : TEXT("brazil")) : TS.Figure, Fig = Pl.bKeeper && !TS.KeeperFigure.IsEmpty() ? TS.KeeperFigure : Own;   // v0.20: a borrowed keeper's shirt
			Pl.SpriteSet = SpriteFor(FString::Printf(TEXT("W98/%s_%s"), *Fig, Pl.bKeeper ? TEXT("keeper") : TS.bAwayKit ? TEXT("away") : TEXT("player")));
			// v0.15 (owner: "all the animations we're using for the south goal are the north goal animations"): a keeper also
			// gets the takes drawn from behind (keeper_back, once approved); KeeperViews() picks by the goal he defends
			if (Pl.bKeeper)
			{
				Pl.SetFront = Pl.SpriteSet;
				if (FPaths::FileExists(PF::DataPath(TEXT("GameData/Sprites/W98A/keeper_back.json"))) && !FParse::Param(FCommandLine::Get(), TEXT("pfnoback")))
				{ const FString Bid = FString::Printf(TEXT("W98/%s_keeperback"), *Fig); const int32 B = SpriteFor(Bid); if (SetIndex.Contains(Bid)) Pl.SetBack = B; }
			}
			Pl.AIThink = Rng.Range(0, 0.3f);
			P.Add(Pl);
		}
	}
	LevelTeams();   // v0.23 cup23
	Officials.Reset();
	for (int32 o = 0; o < 3; ++o)
	{
		FPFPlayer Of;
		Of.Setup.Name = o == 0 ? TEXT("Referee") : TEXT("Assistant");
		Of.Setup.Stats.Pace = 60; Of.Setup.Stats.Accel = 60; Of.Setup.Stats.Agility = 60;
		Of.A = PFAbility(Of.Setup.Stats, false);
		Of.SpriteSet = SpriteFor(o == 0 ? TEXT("R01") : TEXT("R02"));
		Of.Team = 2; Of.Index = o;
		Of.Pos = o == 0 ? FVector2D(-8, -6) : FVector2D(0, o == 1 ? -(HalfWid + 0.9f) : HalfWid - 0.35f);
		Of.Facing = o == 1 ? FVector2D(0, 1) : FVector2D(0, -1);
		Officials.Add(Of);
	}
	RefereeChangeKit();   // v0.10.3 (play test E01): a dark side (Sunderland in black) puts the officials in yellow (or green)
	Managers.Reset();
	for (int32 t = 0; t < 2; ++t)
	{
		FPFPlayer Mg;
		Mg.Setup.Name = TEXT("Manager");
		Mg.Setup.Stats.Pace = 30; Mg.A = PFAbility(Mg.Setup.Stats, false);
		Mg.SpriteSet = SpriteFor(FString::Printf(TEXT("C%02d"), 1 + int32((Setup.Seed + t * 7) % 3)));
		Mg.Team = 3; Mg.Index = t;
		Mg.Pos = FVector2D(t == 0 ? -9.f : 9.f, -(HalfWid + 2.6f));   // v0.10.5 (play test B4: at 1.2 m his body was drawn over the line) technical areas on the near track (the far touchline backs onto the stand)
		Mg.Home = Mg.Pos;
		Mg.Facing = FVector2D(0, 1);
		Managers.Add(Mg);
	}
	Crew.Reset();
	{
		static const TCHAR* Cam[] = { TEXT("sid_camera_operator_001"), TEXT("sid_camera_operator_004"), TEXT("sid_camera_operator_007") };
		static const TCHAR* Boy[] = { TEXT("sid_ball_boy_002"), TEXT("sid_ball_boy_005"), TEXT("sid_ball_boy_008"), TEXT("sid_ball_boy_003") };
		const FVector2D CamPos[] = { FVector2D(-HalfLen - 3.4f, GoalHalf + 4.f), FVector2D(24.f, -(HalfWid + 1.4f)), FVector2D(HalfLen + 3.4f, -GoalHalf - 4.f) };   // behind each goal, one on the near track
		const FVector2D BoyPos[] = { FVector2D(-HalfLen - 3.f, HalfWid - 4.f), FVector2D(HalfLen + 3.f, HalfWid - 4.f), FVector2D(-HalfLen - 3.f, -HalfWid + 6.f), FVector2D(HalfLen + 3.f, -HalfWid + 6.f) };
		for (int32 i = 0; i < 3; ++i) Crew.Add({ PF::LoadTexture(FString::Printf(TEXT("GameData/UI/%s.png"), Cam[i]), true, true), CamPos[i] });
		for (int32 i = 0; i < 4; ++i) Crew.Add({ PF::LoadTexture(FString::Printf(TEXT("GameData/UI/%s.png"), Boy[i]), true, true), BoyPos[i] });
		if (PFFans19::On()) for (int32 i = 0; i < Crew.Num(); ++i) if (UTexture2D* T = PFFans19::CrewFor(i)) Crew[i].Tex = T;   // v0.19 (switch fans19)
	}
	Score[0] = Score[1] = 0;
	Half = 1; HalfT = 0; MatchClock = 0;
	KickoffTeam = Rng.Int(2);
	FirstKickoffTeam = KickoffTeam;
	PlaceForKickoff(KickoffTeam); if (!Setup.Mode35) OpeningStart(); ModeInit35();
	CamCenter = Proj.GroundToAtlas(FVector2D::ZeroVector);
}

void FPFMatch::AddReferencedObjects(FReferenceCollector& Collector)
{
	Collector.AddReferencedObject(Stadium);
	Collector.AddReferencedObject(BallTex);
	Collector.AddReferencedObject(ShadowTex);
	Collector.AddReferencedObject(RingTex); Collector.AddReferencedObject(Props31);
	Collector.AddReferencedObject(CursorTex);
	Collector.AddReferencedObject(PitchMid); Collector.AddReferencedObject(PitchMidV); Collector.AddReferencedObject(PitchMidB); if (StadiumV) StadiumV->AddReferencedObjects(Collector); for (auto& R : Slice30.Rt) Collector.AddReferencedObject(R); for (auto& KV : StadiumVs) if (KV.Value) KV.Value->AddReferencedObjects(Collector);
	Collector.AddReferencedObject(FanTex);
	Collector.AddReferencedObject(StadiumMid);
	Stadium3D.AddReferencedObjects(Collector);
	for (int32 g = 0; g < 2; ++g) { Collector.AddReferencedObject(GoalShadow[g].Tex); Collector.AddReferencedObject(GoalRear[g].Tex); Collector.AddReferencedObject(GoalFront[g].Tex); }
	for (FPFSpriteSet& S : Sets) Collector.AddReferencedObject(S.Atlas);
	for (auto& KV : Mids) Collector.AddReferencedObject(KV.Value);
	for (FCrew& Cr : Crew) Collector.AddReferencedObject(Cr.Tex);
}

// v0.10.3 (play test E01: "Sunderland wear all black and so does the referee"): the officials' art is black with red trim and
// is not kit-keyed, so when either side's outfield shirt is dark the shirt pixels of the officials' atlases are recoloured
// once here: yellow, or green when a side wears yellow, or red when both are taken. Only near-black neutral pixels in the
// torso band (10..31 px under the top of the head) change, so the hair (dark red-brown), skin, shorts and socks stay.
void FPFMatch::RefereeChangeKit()
{
	RefKit = 0;
	auto Code = [](const FLinearColor& L) { return FColor(uint8(FMath::Clamp(L.R, 0.f, 1.f) * 255.f), uint8(FMath::Clamp(L.G, 0.f, 1.f) * 255.f), uint8(FMath::Clamp(L.B, 0.f, 1.f) * 255.f)); };   // kit colours are sRGB codes 0..1
	auto Dark = [&](const FLinearColor& L) { const FColor C = Code(L); return 0.299f * C.R + 0.587f * C.G + 0.114f * C.B < 70.f && FMath::Max3(C.R, C.G, C.B) < 105; };
	auto Yellowish = [&](const FLinearColor& L) { const FColor C = Code(L); return C.R > 170 && C.G > 140 && C.B < 120; };
	auto Greenish = [&](const FLinearColor& L) { const FColor C = Code(L); return C.G > 100 && C.G > C.R + 30 && C.G > C.B + 20; };
	// v0.10.5 (play test B2: the black referee against a navy keeper): the keepers count too
	const FPFKit* Kits[4] = { &Setup.Home.Kit, &Setup.Away.Kit, bOldAtmos ? &Setup.Home.Kit : &Setup.Home.KeeperKit, bOldAtmos ? &Setup.Away.Kit : &Setup.Away.KeeperKit };
	bool bClash = false, bYellow = false, bGreen = false;
	for (const FPFKit* K : Kits)
	{
		bClash |= Dark(K->Shirt);
		bYellow |= Yellowish(K->Shirt); bGreen |= Greenish(K->Shirt);
	}
	{ int32 Force = -1; if (FParse::Value(FCommandLine::Get(), TEXT("pfrefkit="), Force)) { bClash = Force > 0; bYellow = Force >= 2; bGreen = Force >= 3; } }   // test hook: 1 yellow, 2 green, 3 red
	if (!bClash || bOldAtmos) return;
	RefKit = !bYellow ? 1 : !bGreen ? 2 : 3;
	const FColor Lo = RefKit == 1 ? FColor(176, 132, 8) : RefKit == 2 ? FColor(18, 104, 44) : FColor(140, 18, 24);
	const FColor Hi = RefKit == 1 ? FColor(255, 226, 64) : RefKit == 2 ? FColor(70, 196, 96) : FColor(232, 64, 60);
	TMap<int32, int32> Done;   // source set -> its recoloured copy
	for (FPFPlayer& Of : Officials)
	{
		if (const int32* D = Done.Find(Of.SpriteSet)) { Of.SpriteSet = *D; continue; }
		if (!Sets.IsValidIndex(Of.SpriteSet) || Sets[Of.SpriteSet].Raw.Num() == 0) continue;
		const int32 SrcI = Of.SpriteSet;
		TArray<uint8> Px = Sets[SrcI].Raw;
		const int32 W = Sets[SrcI].RawW, H = Sets[SrcI].RawH, Cell = Sets[SrcI].Cell;
		for (int32 cy = 0; cy + Cell <= H; cy += Cell)
			for (int32 cx = 0; cx + Cell <= W; cx += Cell)
			{
				int32 Top = -1;
				for (int32 y = 0; y < Cell && Top < 0; ++y)
					for (int32 x = 0; x < Cell; ++x) if (Px[(int64(cy + y) * W + cx + x) * 4 + 3] > 96) { Top = y; break; }
				if (Top < 0) continue;
				for (int32 y = Top + 10; y <= FMath::Min(Cell - 1, Top + 31); ++y)
					for (int32 x = 0; x < Cell; ++x)
					{
						uint8* Q = &Px[(int64(cy + y) * W + cx + x) * 4];   // BGRA
						if (Q[3] <= 96) continue;
						const int32 Bb = Q[0], Gg = Q[1], Rr = Q[2];
						const int32 Mx = FMath::Max3(Rr, Gg, Bb), Mn = FMath::Min3(Rr, Gg, Bb);
						// v0.10.5 (play test B1: a maroon streak down the yellow shirt, maroon collar and cuffs): the black kit's
						// red trim (red well above green and blue, unlike skin's orange) goes to the new kit's dark shade
						if (!bOldAtmos && Rr > 70 && Gg < Rr * 0.45f && Bb < Rr * 0.55f)
						{
							Q[2] = uint8(Lo.R * 0.72f); Q[1] = uint8(Lo.G * 0.72f); Q[0] = uint8(Lo.B * 0.72f);
							continue;
						}
						if (Mx >= 82 || Mx - Mn > 24) continue;   // not the shirt's near-black
						const float T = FMath::Clamp((Mx - 12) / 52.f, 0.f, 1.f);
						Q[2] = uint8(FMath::Lerp(float(Lo.R), float(Hi.R), T)); Q[1] = uint8(FMath::Lerp(float(Lo.G), float(Hi.G), T)); Q[0] = uint8(FMath::Lerp(float(Lo.B), float(Hi.B), T));
					}
			}
		FPFSpriteSet Copy = Sets[SrcI];
		Copy.Raw.Empty();
		Copy.Atlas = PF::MakeTexture(Px, W, H, !Copy.bKitKeyed);
		if (!Copy.Atlas) continue;
		const int32 NI = Sets.Add(MoveTemp(Copy));
		Done.Add(SrcI, NI);
		Of.SpriteSet = NI;
	}
	UE_LOG(LogPF, Log, TEXT("PF referee change kit: %s"), RefKit == 1 ? TEXT("yellow") : RefKit == 2 ? TEXT("green") : TEXT("red"));
}

// v0.15: the keeper whose goal is at the bottom of the screen faces up the pitch, away from us: he plays the takes drawn
// from behind when the body has them (keeper_back), the one at the top the ones drawn from the front. Ends change at half time.
void FPFMatch::KeeperViews()
{
	for (FPFPlayer& Pl : P)
	{
		if (!Pl.bKeeper || Pl.SetFront < 0) continue;
		const FVector2D Own29 = Proj.DirToScreen(FVector2D(-AttackDir(Pl.Team), 0.f)); const bool bSouth = V28.N ? Own29.Y > 0.35f * Own29.Size() : Own29.Y > 0.f;   // v0.29: seen from the side, both from the front
		const int32 Want = bSouth && Pl.SetBack >= 0 ? Pl.SetBack : Pl.SetFront;
		if (Want != Pl.SpriteSet && (Pl.Act == EPFAct::None || Phase != EPFPhase::Play)) Pl.SpriteSet = Want;
	}
}

int32 FPFMatch::AttackDir(int32 Team) const
{
	const int32 D = Team == 0 ? 1 : -1;
	return Half == 1 ? D : -D;
}

FVector2D FPFMatch::GoalCentre(int32 Team, bool bOpponents) const
{
	const int32 D = AttackDir(Team);
	return FVector2D((bOpponents ? D : -D) * HalfLen, 0);
}

FVector2D FPFMatch::FormationSpot(const FPFPlayer& Pl) const
{
	const int32 D = AttackDir(Pl.Team);
	const bool bInPoss = Ball.Owner >= 0 && P[Ball.Owner].Team == Pl.Team;
	const float BallRel = Ball.Pos.X * D;   // ball position along our attack (+ = near their goal)
	// v0.10.3 (E09): at a throw-in, goal kick or free kick the side taking it takes its shape on the ball (it stood in its
	// defending shape round the dead ball)
	const bool bInPossS = bInPoss || (!bOldAtmos && Phase == EPFPhase::Restart && Pl.Team == RestartTeam && Restart != EPFRestart::Kickoff && Restart != EPFRestart::Penalty);
	if (BrainOn() && !bInPossS && !Pl.bKeeper && Phase != EPFPhase::PreKick) return DefenceSpot(Pl);   // v0.19: the side without the ball (PFTeamBrain.cpp)
	float Depth = -46.f + Pl.Setup.Slot.X * 78.f;
	if (Pl.bKeeper) Depth = -50.f;
	else
	{
		Depth += FMath::Clamp(BallRel * 0.55f, -16.f, 24.f) + (bInPossS ? 7.f : -3.f);
		if (LastMinuteChase(Pl.Team)) Depth += 5.f;   // v0.10.3 (P3.21): one down in the last 30 s - everyone pushes up
		Depth = FMath::Clamp(Depth, -48.f, 47.f);
		// back line never past the ball by much when defending
		if (!bInPossS && Pl.Setup.Role == EPFRole::DEF) Depth = FMath::Min(Depth, BallRel - 4.f);
	}
	const float Width = bInPossS ? 27.f : 20.f;
	float Y = Pl.Setup.Slot.Y * Width * D + Ball.Pos.Y * (Pl.bKeeper ? 0.f : 0.3f);
	return FVector2D(Depth * D, FMath::Clamp(Y, -HalfWid + 2.f, HalfWid - 2.f));
}

void FPFMatch::PlaceForKickoff(int32 KickTeam)
{
	Ball = FPFBall();
	Ball.Pos = FVector(0, 0, 0.11f);
	for (FPFPlayer& Pl : P)
	{
		if (Pl.bSentOff) { Pl.Pos = FVector2D(Pl.Pos.X, -HalfWid - 6.f); Pl.Vel = FVector2D::ZeroVector; Pl.Act = EPFAct::None; continue; }
		const int32 D = AttackDir(Pl.Team);
		FVector2D S = Kickoff25() ? KickoffSpot25(Pl) : FormationSpot(Pl);   // v0.25 kickoff25: the same shape at every kick-off, whatever the phase of play was
		if (!Kickoff25()) S.X = FMath::Clamp(S.X * D, -50.f, -1.5f) * D;   // own half
		if (!Kickoff25() && Pl.Team != KickTeam && FMath::Abs(S.X) < 10.f && FMath::Abs(S.Y) < 10.f) S.X = -10.5f * D;
		Pl.Pos = S; Pl.Vel = FVector2D::ZeroVector; Pl.Facing = FVector2D(D, 0);
		Pl.Act = EPFAct::None; Pl.PendingKick = EPFKick::None; Pl.bCharging = false; Pl.NoTouch = 0; Pl.BoostT = 0; Pl.RunT = 0; Pl.CarryT = 0; bPassCharging = false;
		if (Fix26()) { Pl.AtkRun = 0; Pl.AtkRunT = Pl.AtkRunCool = 0.f; }
	}
	DropPresses26();
	// two strikers on the spot for the kicking team
	int32 Taker = -1, Mate = -1;
	for (FPFPlayer& Pl : P)
		if (Pl.Team == KickTeam && !Pl.bKeeper && !Pl.bSentOff)
		{
			if (Taker < 0 || Pl.Setup.Slot.X > P[Taker].Setup.Slot.X) { Mate = Taker; Taker = Pl.Index; }
			else if (Mate < 0 || Pl.Setup.Slot.X > P[Mate].Setup.Slot.X) Mate = Pl.Index;
		}
	if (Taker >= 0) { P[Taker].Pos = FVector2D(-0.6f * AttackDir(KickTeam), 0.f); Ball.Owner = -1; }
	if (Mate >= 0) P[Mate].Pos = FVector2D(-1.f * AttackDir(KickTeam), 6.f);
	if (Kickoff25()) PlaceKickoff25(KickTeam);
	Restart = EPFRestart::Kickoff; RestartTeam = KickTeam; RestartTaker = Taker; PenShotT = -1.f;
	OffsideMask = 0; bKeeperHands = false; HoldT = 0; bIndirectFK = bIndirectLive = false; 					Wall.Reset(); ThrowCands.Reset(); ThrowPick = 0;
Phase = EPFPhase::PreKick; PhaseT = 0;
	// human = the taker if the human team kicks off, else its nearest to the ball
	for (int32 t = 0; t < 2; ++t)
	{
		const FPFTeamSetup& TS = t == 0 ? Setup.Home : Setup.Away;
		if (TS.bHuman && !Setup.bWatchOnly) SwitchHuman(t == KickTeam ? Taker : NearestToBall(t, true));
	}
}

void FPFMatch::PlaceForRestart()
{
	DropPresses26();
	Ball = FPFBall();
	Ball.Pos = FVector(RestartSpot.X, RestartSpot.Y, 0.11f);
	Ball.LastTeam = 1 - RestartTeam;
	int32 Taker = Restart == EPFRestart::ThrowIn && P.IsValidIndex(OutForced) && !P[OutForced].bSentOff && P[OutForced].Team == RestartTeam ? OutForced : -1;   // v0.11.4: the man who fetched it throws it
	OutForced = -1; OutTaker = -1; bOutCarry = false;
	if (Restart == EPFRestart::GoalKick)
	{
		for (FPFPlayer& Pl : P) if (Pl.Team == RestartTeam && Pl.bKeeper && !Pl.bSentOff) Taker = Pl.Index;
	}
	if (Taker < 0)
	{
		float Best = 1e9;
		for (FPFPlayer& Pl : P)
			if (Pl.Team == RestartTeam && !Pl.bKeeper && !Pl.bSentOff)
			{
				const float Dd = FVector2D::DistSquared(Pl.Pos, RestartSpot);
				if (Dd < Best) { Best = Dd; Taker = Pl.Index; }
			}
	}
	for (FPFPlayer& Pl : P)
	{
		Pl.Act = EPFAct::None; Pl.PendingKick = EPFKick::None; Pl.bCharging = false; Pl.BoostT = 0; Pl.RunT = 0; Pl.CarryT = 0; bPassCharging = false;
		if (Restart == EPFRestart::Corner && !Pl.bKeeper && !Pl.bSentOff)
		{
			// crowd the box
			const FVector2D GoalC = FVector2D(FMath::Sign(RestartSpot.X) * HalfLen, 0);
			if (Pl.Setup.Role != EPFRole::DEF || Pl.Team != RestartTeam)
				Pl.Pos = GoalC + FVector2D(-FMath::Sign(RestartSpot.X) * Rng.Range(4.f, 14.f), Rng.Range(-9.f, 9.f));
		}
	}
	if (Taker >= 0)
	{
		FPFPlayer& T = P[Taker];
		const FVector2D In = (Restart == EPFRestart::Penalty || Restart == EPFRestart::FreeKick) ? SafeN(GoalCentre(RestartTeam, true) - RestartSpot) : SafeN(FVector2D(-RestartSpot.X * 0.3f, -RestartSpot.Y));
		T.Pos = RestartSpot - In * 0.6f;
		T.Facing = In; T.Vel = FVector2D::ZeroVector;
	}
	RestartTaker = Taker; PenShotT = -1.f;
	bSPAim = false;   // v0.10: the pad's set piece starts afresh (PFSetPiece.cpp)
	// v0.9.8 goal kick routine: the keeper steps back four paces, then runs up and strikes it
	GKT = (Restart == EPFRestart::GoalKick && Taker >= 0 && P[Taker].bKeeper) ? 0.f : -1.f; GKRunT = -1.f; bGKQueued = false; GKAim = FVector2D::ZeroVector;
	if (GKT >= 0.f) GKLine = P[Taker].Facing;
	Phase = EPFPhase::Restart; PhaseT = 0;
	OffsideMask = 0; bKeeperHands = false; HoldT = 0;
	if (Restart != EPFRestart::FreeKick) bIndirectFK = false;
	// a wall for a direct free kick within shooting range: up to 4 defenders 9.15 m out, on the line to goal
	Wall.Reset();
	if (Restart == EPFRestart::FreeKick)
	{
		const FVector2D Goal = GoalCentre(RestartTeam, true);
		const float Dg = FVector2D::Distance(RestartSpot, Goal);
		if (Dg < 32.f)
		{
			const int32 N = Dg < 20.f ? 4 : Dg < 26.f ? 3 : 2;
			const FVector2D Dir = SafeN(Goal - RestartSpot), Lat(-Dir.Y, Dir.X);
			TArray<int32> Cand;
			for (const FPFPlayer& Pl : P) if (Pl.Team != RestartTeam && !Pl.bKeeper && !Pl.bSentOff) Cand.Add(Pl.Index);
			Cand.Sort([&](int32 A, int32 B) { return FVector2D::DistSquared(P[A].Pos, RestartSpot) < FVector2D::DistSquared(P[B].Pos, RestartSpot); });
			for (int32 i = 0; i < N && i < Cand.Num(); ++i)
			{
				FPFPlayer& W = P[Cand[i]];
				// v0.10.4 (play test N02: the wall drew as a single-file "totem", heads stacked): spread wider across the line
				// to goal and stagger every other man half a step deeper, so each body reads on its own on screen
				W.Pos = RestartSpot + Dir * (9.2f + (i & 1) * 0.45f) + Lat * ((i - (N - 1) * 0.5f) * 0.95f);
				W.Facing = SafeN(-Dir + Lat * ((i - (N - 1) * 0.5f) * 0.12f), -Dir); W.Vel = FVector2D::ZeroVector; W.Wish = FVector2D::ZeroVector;
				Wall.Add(W.Index);
			}
		}
	}
	if (Cross24() && Restart == EPFRestart::Corner)
		for (FPFPlayer& K : P)
			if (K.bKeeper && K.Team != RestartTeam && !K.bSentOff)   // v0.23.1 gkcross24: in the middle of his goal, a little to the far side, a step off his line
			{ K.Pos = GoalCentre(K.Team, false) + FVector2D(AttackDir(K.Team) * 1.5f, -FMath::Sign((float)RestartSpot.Y) * 0.5f); K.Vel = FVector2D::ZeroVector; K.bSettled = true; K.Facing = SafeN(RestartSpot - K.Pos); K.GkThru = 0.f; }
	EnforceRestartDistances();
	const FPFTeamSetup& TS = RestartTeam == 0 ? Setup.Home : Setup.Away;
	if (TS.bHuman && !Setup.bWatchOnly && Taker >= 0) SwitchHuman(Taker);
}

void FPFMatch::SwitchHuman(int32 NewIdx)
{
	if (NewIdx < 0) return;
	if (ProIdx35() >= 0) NewIdx = ProIdx35();   // v0.35: you are one man
	if (Human >= 0 && Human < P.Num()) { P[Human].bCharging = false; }
	Human = NewIdx;
}

int32 FPFMatch::NearestToBall(int32 Team, bool bOutfieldOnly) const
{
	int32 Best = -1; float BD = 1e9;
	for (const FPFPlayer& Pl : P)
	{
		if (Pl.Team != Team || Pl.bSentOff || (bOutfieldOnly && Pl.bKeeper)) continue;
		const float D = FVector2D::DistSquared(Pl.Pos, V2(Ball.Pos));
		if (D < BD) { BD = D; Best = Pl.Index; }
	}
	return Best;
}

void FPFMatch::Log(int32 Team, const FString& S)
{
	Events.Add({ MatchClock, Team, S });
}

// ------------------------------------------------------------------------------------------------ tick
FPFPadInput FPFMatch::AutoPad(float Dt)
{
	FPFPadInput In;
	if (!P.IsValidIndex(Human) || Setup.bWatchOnly) return In;
	FPFPlayer& H = P[Human];
	AutoT += Dt;
	auto ToScr = [&](FVector2D W) { return SafeN(Proj.DirToScreen(SafeN(W)), FVector2D(1, 0)); };
	auto Every = [&](float Period, float Phase) { return FMath::Fmod(AutoT + Phase, Period) < Dt; };
	const FVector2D Goal = GoalCentre(H.Team, true);
	// restarts: throw-ins pick one of the three, then throw
	if (SetPieceAutoPad(Dt, In)) return In;   // v0.10: the bot lines up the pad's set pieces with the arrow and bar
	if (Phase == EPFPhase::Restart && RestartTaker == Human)
	{
		if (Restart == EPFRestart::ThrowIn && ThrowCands.Num())
		{
			const int32 Pick = int32(AutoT * 0.7f) % ThrowCands.Num();
			In.Move = ToScr(P[ThrowCands[Pick]].Pos - H.Pos);
		}
		if (PhaseT > 1.6f) In.bPass = true;
		return In;
	}
	if (Phase == EPFPhase::PreKick) { if (RestartTaker == Human && PhaseT > 1.f) In.bPass = true; return In; }
	if (Phase != EPFPhase::Play) return In;
	if (Ball.Owner == Human && AutoPassHold > 0.f)
	{
		// v0.9.8: still holding A / Y for the power bar
		AutoPassHold -= Dt; In.Move = ToScr(Goal - H.Pos);
		if (AutoPassHold > 0.f) { if (bAutoPassX) In.bLobHeld = true; else if (bAutoPassY) In.bThroughHeld = true; else In.bPassHeld = true; }
		return In;
	}
	if (Ball.Owner == Human)
	{
		const float DG = FVector2D::Distance(H.Pos, Goal);
		if (H.bKeeper && bKeeperHands) { In.Move = ToScr(FVector2D(AttackDir(H.Team), 0.3f)); if (HoldT > 1.2f) { if (Every(3.f, 0.f)) In.bShootPressed = true; else In.bPass = true; } return In; }
		FVector2D Dir = Goal - H.Pos;
		float Near = 99; for (const FPFPlayer& O : P) if (O.Team != H.Team && !O.bSentOff) Near = FMath::Min(Near, (float)FVector2D::Distance(O.Pos, H.Pos));
		In.Move = ToScr(Dir); In.bSprint = Near > 4.f && DG > 25.f;
		if (AutoHold > 0)
		{
			// v0.16: the bot varies its shots - a finesse (RB), the bar held full (power), high (right stick up), and the
			// spot it picks with the stick at release (a post either way, or the middle)
			static int32 ShotN = 0;
			AutoHold -= Dt; In.bShootHeld = true; In.bChipMod = bAutoChip; In.bFinesseMod = !bAutoChip && ShotN % 4 == 1;
			if (ShotN % 5 == 3) In.Look = FVector2D(0, -1);
			static const bool bB24 = FParse::Param(FCommandLine::Get(), TEXT("pfbot24"));   // test: the bot as a player uses the pad since v0.23.1: the place held on the stick while the bar fills, a chip only near the keeper
			if (bB24) In.Move = ToScr(FVector2D(AttackDir(H.Team) * 0.5f, ShotN % 2 ? 1.f : -1.f));
			if (AutoHold <= 0)
			{
				In.bShootHeld = false; In.bShootReleased = true;
				const int32 Z = ShotN % 3;
				In.Move = Z == 0 ? ToScr(FVector2D(0, 1)) : Z == 1 ? ToScr(FVector2D(0, -1)) : ToScr(Dir);
				if (bB24) In.Move = ToScr(FVector2D(AttackDir(H.Team) * 0.5f, ShotN % 2 ? 1.f : -1.f));
				++ShotN;
			}
			return In;
		}
		if (Near < 2.6f && Every(1.3f, 0.2f)) { In.bFeintL = (int32(AutoT) % 2) == 0; In.bFeintR = !In.bFeintL; PT_Feints++; return In; }
		if (DG < 25.f && Every(0.5f, 0.1f))   // v0.9.4: the bot shoots when it gets a sight of goal (it rarely did)
		{
			float KD = 99; for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != H.Team) KD = FVector2D::Distance(K.Pos, GoalCentre(H.Team, true));
			bAutoChip = KD > 6.f && DG < 20.f;
			static const bool bB24 = FParse::Param(FCommandLine::Get(), TEXT("pfbot24"));
			if (bB24) { float Gap = 99.f; for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != H.Team) Gap = FVector2D::Distance(K.Pos, H.Pos); bAutoChip = KD > 6.f && Gap < 7.f && FMath::Frac(AutoT * 2.1f) < 0.35f; if (DG > 18.f && Gap > 9.f && Near > 3.f && FMath::Frac(AutoT * 1.9f) < 0.7f) return In; }
			AutoHold = 0.18f + 0.3f * FMath::Frac(AutoT * 3.7f);
			if (FMath::Frac(AutoT * 1.3f) < 0.2f) AutoHold = 0.7f;   // v0.16: now and then the full bar (a power shot)
			In.bShootPressed = true; In.bShootHeld = true; In.bChipMod = bAutoChip;
			if (bAutoChip) PT_Chips++; else PT_Shots++;
			return In;
		}
		if (DG < 36.f && FMath::Abs(H.Pos.Y) > 18.f && Every(1.7f, 0.4f)) { In.bLob = true; In.bLobHeld = true; bAutoPassX = true; bAutoPassY = false; AutoPassHold = 0.03f + 0.45f * FMath::Frac(AutoT * 2.3f); PT_Crosses++; return In; }   // v0.10: a tap to a full cross bar
		if ((Near < 3.5f && Every(0.7f, 0.f)) || (DG > 30.f && Every(2.2f, 0.5f))) { In.bPass = true; In.bPassHeld = true; bAutoPassY = false; bAutoPassX = false; AutoPassHold = 0.03f + 0.32f * FMath::Frac(AutoT * 2.9f); return In; }   // v0.9: carries it in when free (exercises shots)
		// v0.9.4: LB calls a run, Y plays him in 0.6 s later (exercises the through balls)
		if (DG > 28.f && DG < 70.f && Every(3.1f, 0.7f)) { In.bSwitch = true; return In; }
		if (DG > 28.f && Every(3.1f, 0.1f)) { In.bThrough = true; In.bThroughHeld = true; bAutoPassY = true; bAutoPassX = false; AutoPassHold = 0.03f + 0.3f * FMath::Frac(AutoT * 1.7f); return In; }
		if (Every(4.1f, 0.9f)) { In.bThrough = true; return In; }
		return In;
	}
	// without it: chase, switch, tackle
	const FVector2D BallG = V2(Ball.Pos) + V2(Ball.Vel) * 0.3f;
	In.Move = ToScr(BallG - H.Pos); In.bSprint = FVector2D::Distance(H.Pos, BallG) > 5.f;
	const bool bTheirs = Ball.Owner >= 0 && P[Ball.Owner].Team != H.Team;
	const int32 N = NearestToBall(H.Team, true);
	if (N >= 0 && N != Human && FVector2D::Distance(H.Pos, BallG) > FVector2D::Distance(P[N].Pos, BallG) + 6.f && Every(1.0f, 0.f)) In.bSwitch = true;
	if (bTheirs && FVector2D::Distance(H.Pos, V2(Ball.Pos)) < 1.6f && Every(0.8f, 0.3f)) { if (Every(2.4f, 0.3f)) In.bShootPressed = true; else In.bThrough = true; }
	// a pass coming his way: leave the stick alone (the receiving assist runs him onto it)
	if (Ball.Owner < 0 && Ball.LastTeam == H.Team && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].KickTarget == Human) In.Move = FVector2D::ZeroVector;
	// v0.16: a ball on its way to him near their goal (a pass, a rebound, a loose ball he is first to): the stick let go (he is
	// run onto it), B pressed and held a moment before it arrives - a first-time shot
	{
		static float PreHold = 0.f;
		const float DGo = FVector2D::Distance(H.Pos, Goal);
		if (AntT < 90.f) In.Move = FVector2D::ZeroVector;
		static const bool bB24 = FParse::Param(FCommandLine::Get(), TEXT("pfbot24")); if (bB24 && PreHold > 0.f) In.Move = ToScr(FVector2D(AttackDir(H.Team) * 0.5f, FMath::Frac(AutoT * 1.7f) < 0.5f ? 1.f : -1.f));
		if (PreHold > 0.f) { PreHold -= Dt; In.bShootHeld = PreHold > 0.f; In.bShootReleased = PreHold <= 0.f; }
		else if (AntT < 1.2f && AntT > 0.25f && DGo < 24.f && !bPreShot && Ball.Owner < 0) { In.bShootPressed = true; In.bShootHeld = true; PreHold = FMath::Min(AntT - 0.1f, 0.35f); PT_Shots++; }
	}
	return In;
}

void FPFMatch::Tick(float Dt, const FPFPadInput& PadIn)
{
	Dt = FMath::Min(Dt, 0.1f);
	static const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("pfautopad"));
	FPFPadInput Pad = bAuto || bAutoPad ? AutoPad(Dt) : PadIn;
	KeeperViews();
	SetPieceDemo(Dt, Pad);   // v0.10 -pfrestart=<kind>: set-piece captures (PFSetPiece.cpp)
	{ static const bool bRl = (FParse::Param(FCommandLine::Get(), TEXT("pfgkreel")) || FParse::Param(FCommandLine::Get(), TEXT("pftacklefilm")) || FCString::Stristr(FCommandLine::Get(), TEXT("-pffilm24=")) || FCString::Stristr(FCommandLine::Get(), TEXT("-pfgoalfilm="))) && FParse::Param(FCommandLine::Get(), TEXT("pfmouse")); if (bRl) { ViewTick(Dt); if (V28.N) CamCenter = Proj.GroundToAtlas(FVector2D::ZeroVector); BoardTick29(Dt); } }   // v0.29 test: the dives as the mouse game shows them
	if (AnimDrill(Dt)) return;   // v0.10.1 -pfanimdrill: the scripted sprite drill (PFPresent.cpp; it runs PresentTick itself)
	if (GKReel(Dt)) return;      // v0.17 -pfgkreel / -pfreel: the take reels (PFGkReel.cpp; test only)
	if (BallFilm(Dt, Pad)) return;   // v0.18 -pfballfilm: the match-ball films (PFBallPlay.cpp; test only)
	// v0.10.1 test hook: -pfquitat=S quits after S real seconds (match recordings)
	{
		static float QuitAt = -1.f, QT = 0.f;
		if (QuitAt < 0.f) { QuitAt = 0.f; FParse::Value(FCommandLine::Get(), TEXT("pfquitat="), QuitAt); }
		QT += Dt; if (QuitAt > 0.f && QT > QuitAt) FPlatformMisc::RequestExit(false);
	}
	if (bAuto)
	{
		// playtest log: how long a loose ball keeps rolling (owner: "it should not keep rolling forever")
		const float BS = V2(Ball.Vel).Size();
		if (Ball.Owner < 0 && Phase == EPFPhase::Play && Ball.Pos.Z < 0.2f && BS > 0.3f) { PT_RollT += Dt; PT_MaxRoll = FMath::Max(PT_MaxRoll, PT_RollT); }
		else { if (PT_RollT > 6.f) PT_LongRolls++; PT_RollT = 0; }
		// keeper crowded: an opponent inside the area of a keeper holding the ball, a second after he took it
		if (KeeperHolding() && HoldT > 1.f)
			for (const FPFPlayer& O : P) if (O.Team != P[Ball.Owner].Team && !O.bSentOff && InOwnBox(P[Ball.Owner].Team, O.Pos) && FVector2D::Distance(O.Pos, P[Ball.Owner].Pos) < 6.f) { PT_KeeperCrowded++; break; }
		// passes by the pad's side: completed if a team-mate has it before an opponent does
		if (PT_PassFrom >= 0)
		{
			PT_PassT += Dt;
			if (Ball.Owner >= 0)
			{
				const bool bOK = P[Ball.Owner].Team == P[PT_PassFrom].Team && Ball.Owner != PT_PassFrom;
				if (bOK) PT_PassOK++;
				if (PT_PassKind == int32(EPFKick::Through)) { PT_ThroughN++; if (bOK) { PT_ThroughOK++; PT_ThroughLen += FVector2D::Distance(PT_PassFromPos, V2(Ball.Pos)); } }
				if (PT_PassKind == int32(EPFKick::Pass)) { if (bOK) PT_ShortOK++; if (bOK && Ball.Owner == PT_PassTarget) PT_ShortToTarget++; if (!bOK) { PT_ShortLost++; UE_LOG(LogPF, Display, TEXT("PFPASSLOST len %.1f launched %.1f kind %d travelled %.1f t %.2f to %d won by %d (%s) guide %d dist-to-target %.1f"), PT_PassLen, Ball.GuideV, Ball.LastKind, (float)FVector2D::Distance(PT_PassFromPos, V2(Ball.Pos)), PT_PassT, PT_PassTarget, Ball.Owner, P[Ball.Owner].bKeeper ? TEXT("keeper") : TEXT("outfield"), Ball.Guide, PT_PassTarget >= 0 ? (float)FVector2D::Distance(P[PT_PassTarget].Pos, V2(Ball.Pos)) : -1.f); } }
				PT_PassFrom = -1;
			}
			else if (PT_PassT > 6.f || Phase != EPFPhase::Play) PT_PassFrom = -1;
		}
		// v0.10.5 speed diagnostic: each side's outfielders - mean speed while moving, share of moving time sprinting, top speed
		{
			static double SpdSum[2] = {}, SprT[2] = {}, MovT[2] = {}, Top[2] = {};
			for (const FPFPlayer& Pl : P) if (!Pl.bKeeper && !Pl.bSentOff)
			{
				const float V = Pl.Vel.Size(); if (V < 1.5f) continue;
				SpdSum[Pl.Team] += V * Dt; MovT[Pl.Team] += Dt; if (Pl.bSprint && V > Pl.A.MaxSpeed * 0.95f) SprT[Pl.Team] += Dt; Top[Pl.Team] = FMath::Max(Top[Pl.Team], double(V));
			}
			static float SpdLogT = 0; SpdLogT += Dt;
			if (SpdLogT > 60.f)
			{
				SpdLogT = 0;
				UE_LOG(LogPF, Display, TEXT("PFSPEED %5.1f' home: mean %.2f m/s, sprinting %.0f%%, top %.1f | away: mean %.2f m/s, sprinting %.0f%%, top %.1f | pad %d"), MatchClock,
					MovT[0] > 0 ? SpdSum[0] / MovT[0] : 0., MovT[0] > 0 ? 100. * SprT[0] / MovT[0] : 0., Top[0], MovT[1] > 0 ? SpdSum[1] / MovT[1] : 0., MovT[1] > 0 ? 100. * SprT[1] / MovT[1] : 0., Top[1], Human);
			}
		}
		static float LogT = 0; LogT += Dt;
		if (LogT > 60.f)
		{
			LogT = 0;
			UE_LOG(LogPF, Display, TEXT("PFPLAY %5.1f' score %d-%d | passes %d done %d (%.0f%%) shots %d chips %d crosses %d feints %d keeper throws %d throw-ins %d | longest roll %.1fs, rolls over 6s %d | keeper crowded ticks %d | short passes %d done %d (to the man %d) lost %d | through balls %d done %d (avg %.0f m) | pad lost it: tackled %d nicked %d, tackles beaten %d | first-time strikes %d (shots %d)"),
				MatchClock, Score[0], Score[1], PT_Passes, PT_PassOK, PT_Passes ? 100.f * PT_PassOK / PT_Passes : 0.f, PT_Shots, PT_Chips, PT_Crosses, PT_Feints, PT_KeeperThrows, PT_ThrowIns, PT_MaxRoll, PT_LongRolls, PT_KeeperCrowded, PT_ShortN, PT_ShortOK, PT_ShortToTarget, PT_ShortLost, PT_ThroughN, PT_ThroughOK, PT_ThroughOK ? PT_ThroughLen / PT_ThroughOK : 0.f, PT_PadTackled, PT_PadNicked, PT_PadBeat, PT_FirstTime, PT_FirstTimeShots);
		}
	}
	BannerT = FMath::Max(0.f, BannerT - Dt);
	GoalFilm27(Dt); BannerAge += Dt; AtmosTime += Dt; SaveTagT = FMath::Max(0.f, SaveTagT - Dt);   // v0.10.3
	CrowdT = FMath::Max(0.f, CrowdT - Dt); if (CrowdT <= 0.f) CrowdMood = 0;
	UpdateHeat(Dt);   // v0.10.3: the crowd's three-level heat (PFAtmos.cpp)
	NetHitT[0] += Dt; NetHitT[1] += Dt;
	// fixed 120 Hz steps; pressed-this-frame buttons go to the first step only
	// v0.19.3: as a keeper takes off for the top corner the match holds its breath (a third of a second at half speed), saved or not
	TopSlowT = FMath::Max(0.f, TopSlowT - Dt); TopSlowCool = FMath::Max(0.f, TopSlowCool - Dt);
	const float Bd28 = BoardStep28(Dt);   // v0.28 test: the board of the views
	if (HitStop > 0.f) HitStop -= Dt; else Accum += Dt * GameSpeed * Pace33() * (TopSlowT > 0.f ? 0.5f : 1.f) * Bd28 * (Ms28.bSlow ? 0.25f : 1.f) * (Drawn34() ? Dr34.K : 1.f) * ModeK35(); ModeFrame35(Dt);
	ShakeT += Dt;
	// above 120 fps many frames run no step: a press on such a frame used to be dropped (v0.5 "passing is unresponsive")
	PendPad.bPass |= Pad.bPass; PendPad.bLob |= Pad.bLob; PendPad.bThrough |= Pad.bThrough; PendPad.bSwitch |= Pad.bSwitch;
	PendPad.bShootPressed |= Pad.bShootPressed; PendPad.bShootReleased |= Pad.bShootReleased; PendPad.bFeintL |= Pad.bFeintL; PendPad.bFeintR |= Pad.bFeintR;
	FPFPadInput In = Pad;
	In.bPass = PendPad.bPass; In.bLob = PendPad.bLob; In.bThrough = PendPad.bThrough; In.bSwitch = PendPad.bSwitch;
	In.bShootPressed = PendPad.bShootPressed; In.bShootReleased = PendPad.bShootReleased; In.bFeintL = PendPad.bFeintL; In.bFeintR = PendPad.bFeintR;
	const double Sim0 = FPlatformTime::Seconds();
	while (Accum >= 1.f / 120.f)
	{
		SmoothKeep();   // v0.25.1
		Step(1.f / 120.f, In);
		In.bPass = In.bLob = In.bThrough = In.bSwitch = In.bShootPressed = In.bShootReleased = In.bFeintL = In.bFeintR = false;
		PendPad = FPFPadInput();
		Accum -= 1.f / 120.f;
	}
	PFFrame25::Add(PFFrame25::Sim, FPlatformTime::Seconds() - Sim0);
	// test hook: -pfdiveshots=N screenshots N keeper dives in mid-flight (checks the flat ISS dive)
	{
		static int32 DiveShots = -1; static float Cool = 0;
		if (DiveShots < 0) { DiveShots = 0; FParse::Value(FCommandLine::Get(), TEXT("pfdiveshots="), DiveShots); }
		Cool -= Dt;
		if (DiveShots > 0 && Cool <= 0)
			for (const FPFPlayer& K : P)
				if (K.bKeeper && K.Act == EPFAct::Dive && !K.DiveDir.IsNearlyZero() && K.ActT > 0.1f && K.ActT < 0.2f)
				{
					FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("dive_%02d.png"), DiveShots), false, false);
					--DiveShots; Cool = 2.f; break;
				}
	}
	// test hook (v0.8): -pfactshots=N screenshots N each of a keeper holding the ball, a keeper lying after a dive and a
	// slide tackle mid-slide (before/after checks for the owner's notes)
	{
		static int32 Want = -1, NH = 0, NL = 0, NS = 0, NC = 0; static float CoolH = 0, CoolL = 0, CoolS = 0, CoolC = 0;
		CoolC -= Dt;
		if (Want > 0 && NC < Want && CoolC <= 0 && CrowdMood != 0 && CrowdT > 0.6f && CrowdT < 1.6f)
		{ FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("crowd_%02d.png"), NC++), false, false); CoolC = 4.f; }
		if (Want < 0) { Want = 0; FParse::Value(FCommandLine::Get(), TEXT("pfactshots="), Want); }
		CoolH -= Dt; CoolL -= Dt; CoolS -= Dt;
		if (Want > 0 && Phase == EPFPhase::Play)
			for (const FPFPlayer& K : P)
			{
				if (NH < Want && CoolH <= 0 && K.bKeeper && Ball.Owner == K.Index && bKeeperHands && K.Act == EPFAct::None)
				{ FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("hold_%02d.png"), NH++), false, false); CoolH = 6.f; break; }
				if (NL < Want && CoolL <= 0 && K.bKeeper && K.Act == EPFAct::Dive && !K.DiveDir.IsNearlyZero() && K.ActT > 0.3f && K.ActT < 0.4f)
				{ FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("land_%02d.png"), NL++), false, false); CoolL = 3.f; break; }
				if (NS < Want && CoolS <= 0 && K.Act == EPFAct::Slide && K.ActT > 0.32f && K.ActT < 0.45f)   // v0.10.3: in the skid (the new take runs in first)
				{ FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("slide_%02d.png"), NS++), false, false); CoolS = 3.f; break; }
			}
	}
	// test hook (v0.9.2): -pfrecord=S records the match - every S real seconds a 2-second burst of frames at ~12 fps
	// (rec_<burst>_<frame>.png; Tools/pipeline/rec_gifs.py turns them into clips)
	{
		static float RecEvery = -1.f, RecT = 0.f, FrameT = 0.f; static int32 Burst = 0, Fr = -1;
		if (RecEvery < 0.f) { RecEvery = 0.f; FParse::Value(FCommandLine::Get(), TEXT("pfrecord="), RecEvery); }
		if (RecEvery > 0.f)
		{
			RecT += Dt;
			if (Fr < 0 && RecT >= RecEvery) { RecT = 0.f; Fr = 0; FrameT = 0.f; }
			if (Fr >= 0)
			{
				FrameT -= Dt;
				if (FrameT <= 0.f) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("rec_%03d_%02d.png"), Burst, Fr), false, false); FrameT = 1.f / 12.f; if (++Fr >= 24) { Fr = -1; ++Burst; } }
			}
		}
	}
	// test hook (v0.11.3): -pfcamsweep shows each of the twelve camera presets for 1.5 s in open play and screenshots it
	// (cam_<nn>.png), so the presets can be compared on one match
	{
		static int32 Sw = -2; static float Hold = 0.f;
		if (Sw == -2) Sw = FParse::Param(FCommandLine::Get(), TEXT("pfcamsweep")) ? -1 : -3;
		if (Sw == -1 && Phase == EPFPhase::Play && HalfT > 20.f) { Sw = 0; Hold = 0.f; }
		if (Sw >= 0 && Sw < NumCameras)
		{
			const FPFCamPreset& Cp = CamPresets()[Sw];
			CamZoom = Cp.Zoom; CamLead = Cp.Lead; CamBiasY = Cp.BiasY; CamSpeed = Cp.Speed; bCamLock = Cp.bLock; CamDead = Cp.Dead;
			Hold += Dt;
			if (Hold >= 1.5f) { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("cam_%02d.png"), Sw), false, false); Hold = 0.f; ++Sw; }
		}
	}
	ViewTick(Dt); BoardTick29(Dt);   // v0.28: the view asked for (PFView28.cpp)
	// camera: follow the ball with a little lead, in atlas pixels
	FVector2D Target = Proj.ToAtlas(FVector(Ball.Pos.X + Ball.Vel.X * 0.25f, Ball.Pos.Y + Ball.Vel.Y * 0.25f, 0));
	// v0.10.3 (play test E08: "it moves about 2,000 px/s to chase long balls"): lead the ball's travel - a ball in the air
	// is framed between where it is and where it comes down (the receiver is in view before it arrives), a rolling one
	// 0.45 s ahead (at most 9 m)
	if (!bOldAtmos && Ball.Owner < 0 && Phase == EPFPhase::Play)
	{
		const FVector2D Bp = V2(Ball.Pos), Bv = V2(Ball.Vel);
		const float Vz = Ball.Vel.Z, H0 = FMath::Max(0.f, Ball.Pos.Z - 0.11f);
		const float Tl = (H0 > 0.2f || Vz > 1.f) ? (Vz + FMath::Sqrt(Vz * Vz + 2.f * G * H0)) / G : 0.f;
		FVector2D Aim;
		if (Tl > 0.25f) Aim = FMath::Lerp(Bp, Bp + Bv * FMath::Min(Tl, 2.5f), 0.55f);
		else { FVector2D L = Bv * 0.30f; if (L.Size() > 6.f) L = L.GetSafeNormal() * 6.f; Aim = Bp + L; }   // v0.11.3: 0.3 s / 6 m (was 0.45 / 9: the target lurched at every pass)
		Target = Proj.ToAtlas(FVector(Aim.X, Aim.Y, 0));
	}
	// v0.11.1 camera presets: look ahead toward the goal the side on the ball attacks, and sit the ball higher or lower
	if (!bOldAtmos && (Phase == EPFPhase::Play || Phase == EPFPhase::Restart || Phase == EPFPhase::Out))
	{
		const float Zp0 = FMath::Max(0.5f, CamZoom);
		if (CamLead != 0.f)
		{
			const int32 Tm = Ball.Owner >= 0 && P.IsValidIndex(Ball.Owner) ? P[Ball.Owner].Team : (Ball.LastTeam == 0 || Ball.LastTeam == 1) ? Ball.LastTeam : (P.IsValidIndex(Human) ? P[Human].Team : -1);   // v0.11.3: a loose ball keeps the side that played it (the lead no longer flips)
			if (Tm >= 0) { const FVector2D A = Proj.ToAtlas(FVector(CamLead * AttackDir(Tm), 0, 0)) - Proj.ToAtlas(FVector::ZeroVector); Target += A; }
		}
		Target.Y -= CamBiasY * 540.f / Zp0;
	}
	// v0.19.4 (play test: a corner was aimed at a box that was off the screen): between the flag and the penalty spot, the taker
	// still in the picture; a free kick in range leans a third of the way to the goal
	static const bool bSpCam = PF::Ship(TEXT("spcam194")), bSp195 = PF::Ship(TEXT("spcam195"));
	{
		// in again only once the ball has come down (or somebody has it). v0.23 spcam23: or somebody has touched it (headed away it went up again
		// and the view stayed wide for seconds), and then quickly: in between nothing is drawn at a whole size
		const bool b23 = PFRun23::SpCam();
		if (Phase == EPFPhase::Restart) { bSpLive = true; SpBy = -1; }
		else if (b23 && bSpLive && Phase == EPFPhase::Play) { if (SpBy < 0) { if (Ball.Vel.SizeSquared() > 9.f) SpBy = Ball.LastTouch; } else if (Ball.LastTouch != SpBy || Ball.Owner >= 0) bSpLive = false; }
		const bool bWide = bSpCam && !bOldAtmos && !bCamLock && CamZoom > 1.4f && Restart == EPFRestart::Corner && (Phase == EPFPhase::Restart || (Phase == EPFPhase::Play && SpZoom < 0.99f && Ball.Owner < 0 && Ball.Pos.Z > 0.4f && bSpLive));
		// v0.19.5: a corner on the far side is further out still: the taker at the top, the box clear of the radar; a free kick near the box, the goal in it
		const bool bFar = bSp195 && bWide && AttackDir(0) != 0 && Proj.ToAtlas(FVector(0, RestartSpot.Y, 0)).Y < Proj.ToAtlas(FVector::ZeroVector).Y;
		const bool bNearFk = bSp195 && bSpCam && !bOldAtmos && !bCamLock && CamZoom > 1.4f && Restart == EPFRestart::FreeKick && (RestartTeam == 0 || RestartTeam == 1) && (Phase == EPFPhase::Restart || (Phase == EPFPhase::Play && SpZoom < 0.99f && Ball.Owner < 0 && Ball.Pos.Z > 0.4f && bSpLive)) && FVector2D::Distance(RestartSpot, FVector2D(AttackDir(RestartTeam) * HalfLen, 0.f)) < 32.f;
		const float Wz = bFar ? 0.70f : bWide ? (bSp195 ? 0.74f : 0.8f) : bNearFk ? 0.82f : 1.f; SpZoom = Phase == EPFPhase::Restart && PhaseT < 0.05f ? Wz : FMath::FInterpConstantTo(SpZoom, Wz, Dt, bWide || bNearFk ? 1.f : b23 ? 0.9f : 0.22f);
	}
	if (bSpCam && !bOldAtmos && !bCamLock && Phase == EPFPhase::Restart && (Restart == EPFRestart::Corner || Restart == EPFRestart::FreeKick) && (RestartTeam == 0 || RestartTeam == 1))
	{
		const FVector2D B2 = V2(Ball.Pos), Spot(AttackDir(RestartTeam) * (HalfLen - 9.f), 0.f); const bool bCk = Restart == EPFRestart::Corner;
		if (bCk || FVector2D::Distance(B2, Spot) < 24.f)
		{
			const FVector2D Ta = Proj.ToAtlas(FVector(B2.X, B2.Y, 0)); const float Zq = FMath::Max(0.5f, CamZoom * SpZoom), Hx = 960.f / Zq, Hy = 540.f / Zq;
			const FVector2D G2 = FMath::Lerp(B2, Spot, bCk ? 0.62f : bSp195 ? 0.62f : 0.34f); Target = Proj.ToAtlas(FVector(G2.X, G2.Y, 0));
			Target.X = FMath::Clamp(Target.X, Ta.X - 0.78f * Hx, Ta.X + 0.78f * Hx); Target.Y = FMath::Clamp(Target.Y, Ta.Y - 0.62f * Hy, Ta.Y + (bSp195 ? 0.62f : 0.70f) * Hy);
		}
	}
	if (bSPAim && Phase == EPFPhase::Restart && Restart == EPFRestart::ThrowIn) Target =Proj.ToAtlas(FVector(FMath::Lerp(V2(Ball.Pos), SPLand, 0.4f), 0));   // v0.10: the throw-in's line and its man in view
	{
		// test hook: -pfcamx=X -pfcamy=Y holds the camera on a ground point (screenshots of the stands)
		static float CX = 1e9f, CY = 1e9f; static bool bRead = false;
		if (!bRead) { bRead = true; FParse::Value(FCommandLine::Get(), TEXT("pfcamx="), CX); FParse::Value(FCommandLine::Get(), TEXT("pfcamy="), CY); }
		if (CX < 1e8f && CY < 1e8f) { Target = Proj.ToAtlas(FVector(CX, CY, 0)); CamCenter = Target; CamFocusS = Target; CamVel = FVector2D::ZeroVector; }
	}
	// v0.10 goal show: the camera follows the scorer, and cuts to the replayed ball
	if (Phase == EPFPhase::Goal && GoalT >= 0.f)
	{
		// v0.16 (owner: "when we score a goal it cuts away way too fast. I want to see the ball in the net for at least 2
		// seconds before cutting away to our goal celebration"): the camera stays on the ball in the net for GoalNetHold
		// seconds, then goes to the scorer. -pfoldgoalcut: straight to him.
		static const bool bOldCut = FParse::Param(FCommandLine::Get(), TEXT("pfoldgoalcut"));
		const bool bNetHold = !bOldCut && !InReplay() && GoalT < GoalNetHold;
		const FVector2D Net(FMath::Clamp((float)Ball.Pos.X, -HalfLen - 1.f, HalfLen + 1.f), FMath::Clamp((float)Ball.Pos.Y, -GoalHalf, GoalHalf));
		const FVector2D Gc = InReplay() ? V2(Replay[ReplayIdx].Ball.Pos) : bNetHold ? Net : P.IsValidIndex(CelebLead) ? P[CelebLead].Pos : V2(Ball.Pos);
		if (!bNetHold && GoalHoldLogged < 0.f && !InReplay()) { GoalHoldLogged = GoalT; UE_LOG(LogPF, Display, TEXT("PFGOALHOLD the camera held the ball in the net for %.2f s (sim) before going to the scorer"), GoalT); }
		Target = Proj.ToAtlas(FVector(Gc.X, Gc.Y, 0));
		// v0.10.3 (E08): the replay cuts to its first frame, then pans with the same cap as live play
		if (InReplay() && (bOldAtmos || !bCamInReplay)) { CamCenter = Target; CamFocusS = Target; CamVel = FVector2D::ZeroVector; }
	}
	// v0.10.3 full time (P1.7): the camera eases to the winners' nearest group as they celebrate
	if (Phase == EPFPhase::FullTime && !bOldAtmos && Score[0] != Score[1])
	{
		const int32 Wn = Score[0] > Score[1] ? 0 : 1;
		int32 Bi = -1; float Bd = 1e9f;
		for (const FPFPlayer& Q : P) if (Q.Team == Wn && !Q.bSentOff && !Q.bKeeper) { const float D = FVector2D::DistSquared(Q.Pos, V2(Ball.Pos)); if (D < Bd) { Bd = D; Bi = Q.Index; } }
		if (Bi >= 0)
		{
			FVector2D Sum = FVector2D::ZeroVector; int32 N = 0;
			for (const FPFPlayer& Q : P) if (Q.Team == Wn && !Q.bSentOff && FVector2D::Distance(Q.Pos, P[Bi].Pos) < 12.f) { Sum += Q.Pos; ++N; }
			const FVector2D Gc = Sum / FMath::Max(1, N);
			Target = Proj.ToAtlas(FVector(Gc.X, Gc.Y, 0));
		}
	}
	bCamInReplay = InReplay();
	// v0.11.3 (owner: "the camera is moving really weird. It's not staying centered. It's moving way too much. It's
	// causing a lot of motion sickness ... and it's not keeping up"): the v0.11.1 follow chased a target that jumped
	// with every dribble touch (the ball's own velocity as lead) and then hard-clamped the ball into view, so it both
	// lurched and lagged. Now, in open play the camera frames the man on the ball (his position and running direction,
	// not the ball bouncing off his boot); the target is smoothed (0.15 s), sits inside a small dead zone (no
	// creeping for a touch or a feint), and the camera follows on a critically damped spring - no overshoot, no whip -
	// fast enough that a long ball is never lost (the lead offsets the spring's lag).
	if (!bOldAtmos && Phase == EPFPhase::Play && Ball.Owner >= 0 && P.IsValidIndex(Ball.Owner) && !(Phase == EPFPhase::Goal))
	{
		const FPFPlayer& Ow = P[Ball.Owner];
		FVector2D L = Ow.Vel * 0.35f; if (L.Size() > 3.5f) L = L.GetSafeNormal() * 3.5f;
		FVector2D T = Proj.ToAtlas(FVector(Ow.Pos.X + L.X, Ow.Pos.Y + L.Y, 0));
		if (CamLead != 0.f) T += Proj.ToAtlas(FVector(CamLead * AttackDir(Ow.Team), 0, 0)) - Proj.ToAtlas(FVector::ZeroVector);
		T.Y -= CamBiasY * 540.f / FMath::Max(0.5f, CamZoom);
		Target = T;
	}
	if (Setup.Mode35) ModeCam35(Target);   // v0.35
	ViewClamp(Target);
	// LOCKED ON BALL: the ball itself, no lead (a lead flips at every turn and pass, at the stiffest spring)
	if (!bOldAtmos && bCamLock && Phase == EPFPhase::Play) Target = Proj.ToAtlas(FVector(Ball.Pos.X, Ball.Pos.Y, Ball.Pos.Z * 0.5f));
	if (bOldAtmos)
	{
		const float K = 1.f - FMath::Exp(-Dt * 4.5f);
		CamCenter += (Target - CamCenter) * K;
		CamVel = FVector2D::ZeroVector;
		CamFocusS = CamCenter;
	}
	else
	{
		const float Zp = FMath::Max(0.5f, CamZoom);   // screen px per atlas px at 1080p
		const float HX = 960.f / Zp, HY = 540.f / Zp;
		// v0.11.3 play test block 2: a long kick's lead aimed up to 30 m ahead of the ball, so the cut below jumped to the
		// landing area and left the ball off screen for a second. The aim now stays within about half a screen of the ball.
		if (Phase == EPFPhase::Play && !Is35(MD_Pro))
		{
			const FVector2D Bf = Proj.ToAtlas(FVector(Ball.Pos.X, Ball.Pos.Y, Ball.Pos.Z * 0.5f));
			if (V28.N != 14 && !PFView28::Board(V28.N)) Target.X = FMath::Clamp(Target.X, Bf.X - 0.55f * HX, Bf.X + 0.55f * HX);
			if (V28.N != 14 && !PFView28::Board(V28.N))
			Target.Y = FMath::Clamp(Target.Y, Bf.Y - 0.50f * HY, Bf.Y + 0.50f * HY);
			// v0.19.3 (play test: the wide cameras at the far touchline showed half a screen of stand and a third of empty
			// grass): the wider the picture, the higher up the screen the far touchline is kept. Not for LOCKED ON BALL
			const float Up = !V28.N && BallOn() && !bCamLock ? FMath::Clamp((3.1f - Zp) / 1.6f, 0.f, 1.f) * 0.45f : 0.f;
			if (Up > 0.f)
			{
				const FVector2D A0 = Proj.ToAtlas(FVector(-HalfLen, HalfWid, 0)), A1 = Proj.ToAtlas(FVector(HalfLen, HalfWid, 0)), B0 = Proj.ToAtlas(FVector(-HalfLen, -HalfWid, 0)), B1 = Proj.ToAtlas(FVector(HalfLen, -HalfWid, 0));
				auto LineY = [&](const FVector2D& P0, const FVector2D& P1) { return P0.Y + (P1.Y - P0.Y) * (Target.X - P0.X) / FMath::Max(1.f, float(P1.X - P0.X)); };
				Target.Y = FMath::Max(Target.Y, FMath::Min(LineY(A0, A1), LineY(B0, B1)) + Up * HY);
			}
		}
		// v0.11.3 play test: after a restart the ball could sit 3-4 half screens away and the camera whip-panned there
		// at full speed (the worst of the motion sickness). Anything clearly off screen is now a cut, as on TV.
		const bool bOff = FMath::Abs(Target.X - CamCenter.X) > 1.5f * HX || FMath::Abs(Target.Y - CamCenter.Y) > 1.5f * HY;
		if (bOff || (CamFocusS - Target).Size() * Zp > 3000.f)
		{   // a cut (kick-off, restart, replay start): no pan across the pitch
			CamCenter = Target; CamFocusS = Target; CamVel = FVector2D::ZeroVector;
		}
		else
		{
			const float Tau = bCamLock ? 0.06f : 0.15f;
			CamFocusS += (Target - CamFocusS) * (1.f - FMath::Exp(-Dt / Tau));
			// dead zone (a fraction of the half screen) around the centre: inside it the camera eases to a stop
			const float DZ = bCamLock ? 0.f : CamDead;
			const FVector2D Gf = CamFocusS - CamCenter;
			FVector2D Want = CamCenter;
			if (Gf.X > DZ * HX) Want.X = CamFocusS.X - DZ * HX; else if (Gf.X < -DZ * HX) Want.X = CamFocusS.X + DZ * HX;
			if (Gf.Y > DZ * HY) Want.Y = CamFocusS.Y - DZ * HY; else if (Gf.Y < -DZ * HY) Want.Y = CamFocusS.Y + DZ * HY;
			const float W = (bCamLock ? 11.f : 6.f) * CamSpeed;   // spring rate (critically damped)
			const int32 Sub = FMath::Clamp(FMath::CeilToInt(Dt / 0.008f), 1, 8);
			const float H = Dt / Sub;
			for (int32 i = 0; i < Sub; ++i)
			{
				CamVel += ((Want - CamCenter) * W * W - CamVel * 2.f * W) * H;
				const float VMax = 4200.f / Zp;
				if (CamVel.Size() > VMax) CamVel = CamVel.GetSafeNormal() * VMax;
				CamCenter += CamVel * H;
			}
		}
		// safety only (after a cut too): the ball itself never leaves the middle 90% x 86% of the screen
		if (Phase == EPFPhase::Play && V28.N != 14 && !Is35(MD_Pro) && !PFView28::Board(V28.N))
		{
			const FVector2D Bf = Proj.ToAtlas(FVector(Ball.Pos.X, Ball.Pos.Y, Ball.Pos.Z * 0.5f));
			const float MX = HX * 0.90f, MY = HY * 0.86f;
			if (Bf.X - CamCenter.X > MX) CamCenter.X = Bf.X - MX; else if (CamCenter.X - Bf.X > MX) CamCenter.X = Bf.X + MX;
			if (Bf.Y - CamCenter.Y > MY) CamCenter.Y = Bf.Y - MY; else if (CamCenter.Y - Bf.Y > MY) CamCenter.Y = Bf.Y + MY;
		}
	}
	// test hook: -pfcamlog writes the camera's motion each second (ball offset from centre in screen %, pan speed)
	{
		static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("pfcamlog"));
		static float Acc = 0.f, MaxOff = 0.f, SumOff = 0.f, MaxV = 0.f, SumJerk = 0.f; static int32 N = 0; static FVector2D LastV = FVector2D::ZeroVector;
		if (bLog && Phase == EPFPhase::Play && Dt > 0.f)
		{
			const float Zp = FMath::Max(0.5f, CamZoom);
			const FVector2D Bf = Proj.ToAtlas(FVector(Ball.Pos.X, Ball.Pos.Y, Ball.Pos.Z * 0.5f)) - CamCenter;
			const float Off = FMath::Max(FMath::Abs(Bf.X) * Zp / 960.f, FMath::Abs(Bf.Y) * Zp / 540.f);
			if (Off > 1.2f) { UE_LOG(LogTemp, Log, TEXT("PFCAMFAR off=%.2f ball=(%.1f,%.1f,%.1f) v=(%.1f,%.1f,%.1f) owner=%d tgt-cam=(%.0f,%.0f) phaseT=%.2f kind=%d"), Off, Ball.Pos.X, Ball.Pos.Y, Ball.Pos.Z, Ball.Vel.X, Ball.Vel.Y, Ball.Vel.Z, Ball.Owner, Target.X - CamCenter.X, Target.Y - CamCenter.Y, PhaseT, Ball.LastKind); }
			MaxOff = FMath::Max(MaxOff, Off); SumOff += Off; MaxV = FMath::Max(MaxV, CamVel.Size() * Zp);
			SumJerk += ((CamVel - LastV) * Zp / Dt).Size(); LastV = CamVel; ++N; Acc += Dt;
			if (Acc >= 1.f)
			{
				UE_LOG(LogTemp, Log, TEXT("PFCAM z=%.2f offavg=%.2f offmax=%.2f vmax=%.0f acc=%.0f"), Zp, SumOff / N, MaxOff, MaxV, SumJerk / N);
				Acc = 0.f; MaxOff = SumOff = MaxV = SumJerk = 0.f; N = 0;
			}
		}
	}
	PresentTick(Dt);   // v0.10: transitions and the replay recorder (PFPresent.cpp)
}

void FPFMatch::Step(float Dt, const FPFPadInput& Pad)
{
	PhaseT += Dt;
	SaveOff25(); Audit25(Dt); Audit24(); DiveStop24(); DriftT += Dt; ChestAge += Dt; StepTouch = Ball.LastTouch; StepKind = Ball.LastKind;   // v0.24
	BallPlayStep(Dt);   // v0.18 match-ball: the net, kick-timing and cross watches (PFBallPlay.cpp)
	switch (Phase)
	{
	case EPFPhase::PreKick:
		if (OpeningStep(Dt, Pad)) return;   // v0.19.4: the opening shot
		// kickoff: the taker plays it back after a beat (the human can play it immediately)
		if (RestartTaker >= 0)
		{
			FPFPlayer& T = P[RestartTaker];
			Ball.Owner = -1;
			const bool bHumanTaker = RestartTaker == Human;
			if ((bHumanTaker && (Pad.bPass || Pad.bLob || Pad.bShootReleased || (PhaseT > 5.f && !HandsOff(P[RestartTaker])) || (Quick35() && PhaseT > 1.5f) || (Is35(MD_Pro) && PhaseT > 3.f))) || (!bHumanTaker && PhaseT > 1.2f))
			{
				Phase = EPFPhase::Play; PhaseT = 0;
				Sfx.Add(TEXT("whistle_short"));
				Ball.Owner = RestartTaker; Ball.LastTouch = RestartTaker; Ball.LastTeam = T.Team;
				int32 R = BestPassTarget(T, FVector2D(-AttackDir(T.Team), 0.3f), false);
				if (R >= 0) KickoffKick(T, R);   // v0.18 strikesync: played with the pass take, on its contact frame (PFBallPlay.cpp)
				SetBanner(TEXT(""), 0);
			}
		}
		else { Phase = EPFPhase::Play; }
		return;
	case EPFPhase::Goal:
		// v0.10 goal show (PFPresent.cpp): letters, the scorer's run and celebration, the replay, the cut to the kick-off
		GoalScene(Dt, Pad);
		return;
	case EPFPhase::HalfTime:
		if (bOldAtmos) { if (PhaseT > 3.f) { Half = 2; HalfT = 0; PlaceForKickoff(1 - FirstKickoffTeam); } return; }
		HalfTimeScene(Dt, Pad);   // v0.10.3 (P1.7): the band, the walk off with the HUD hidden, the stats (PFAtmos.cpp)
		return;
	case EPFPhase::FullTime:
		if (bOldAtmos) { bFinished = PhaseT > 3.f; return; }
		FullTimeScene(Dt);        // v0.10.3: FULL TIME, the score, WIN / DRAW; winners celebrate, losers drop their heads
		return;
	case EPFPhase::Out:
		OutStep(Dt, Pad);
		return;
	case EPFPhase::Restart:
	{
		// players drift to shape while the taker waits
		// v0.10.3 (play test E09: "at goal kicks and restarts the players stand like statues"): they jog there (up to 0.75 of
		// their pace, was 0.6), the side taking it spreads into its shape on the ball, and in place they keep shuffling
		for (FPFPlayer& Pl : P) if (Pl.Index != RestartTaker && Pl.Index != Human && !Pl.bSentOff && !Wall.Contains(Pl.Index))
		{
			FVector2D S = FormationSpot(Pl);
			if (!bOldAtmos) S += ShapeDrift(Pl);
			Pl.bSprint = false;
			Pl.Wish = SafeN(S - Pl.Pos, FVector2D::ZeroVector) * FMath::Clamp(FVector2D::Distance(S, Pl.Pos) / 3.f, 0.f, bOldAtmos ? 0.6f : 0.75f);
		}
		// v0.10 bug pass: the pad's man (when he isn't the taker) kept the Wish and sprint of his last open-play step - HumanControl
		// does not run here - so he ran on in a straight line for the whole restart, off the pitch to the clamp. The stick walks
		// him now; let go, he drifts to his spot like the others.
		if (P.IsValidIndex(Human) && Human != RestartTaker && !Setup.bWatchOnly && !Wall.Contains(Human))
		{
			FPFPlayer& Hm = P[Human];
			Hm.bSprint = false;
			if (Pad.Move.SizeSquared() > 0.03f) Hm.Wish = SafeN(Proj.ScreenDirToWorld(Pad.Move)) * FMath::Clamp((float)Pad.Move.Size(), 0.f, 1.f) * 0.7f;
			else { const FVector2D S = FormationSpot(Hm); Hm.Wish = SafeN(S - Hm.Pos, FVector2D::ZeroVector) * FMath::Clamp(FVector2D::Distance(S, Hm.Pos) / 3.f, 0.f, 0.6f); }
		}
		// v0.10 bug pass: the drift undid two placements. At a corner the box PlaceForRestart crowds emptied while the pad's
		// taker lined it up with the arrow (everyone walked back to his formation spot, 10 m in 3 s); at a penalty it walked
		// the keeper 2.5 m off his line (Law 14: on it until it is kicked). They hold their places now.
		if ((Restart == EPFRestart::Corner || Restart == EPFRestart::Penalty) && !PFAB(43))
			for (FPFPlayer& Pl : P)
			{
				if (Pl.Index == RestartTaker || Pl.bSentOff || (Pl.Index == Human && !Setup.bWatchOnly)) continue;
				if (Restart == EPFRestart::Corner && !Pl.bKeeper) Pl.Wish = FVector2D::ZeroVector;
				if (Restart == EPFRestart::Penalty && Pl.bKeeper && Pl.Team != RestartTeam)
				{
					Pl.Wish = FVector2D::ZeroVector; Pl.Vel = FVector2D::ZeroVector;
					Pl.Pos = FVector2D(FMath::Sign(RestartSpot.X) * (HalfLen - 0.3f), FMath::Clamp((float)Pl.Pos.Y, -GoalHalf + 0.5f, GoalHalf - 0.5f));
					Pl.Facing = FVector2D(-FMath::Sign(RestartSpot.X), 0.f);
				}
			}
		SetPieceMates(Dt);   // v0.10: throw-ins - team-mates come short to offer (PFSetPiece.cpp)
		const float GaitWas = RestartTaker >= 0 ? P[RestartTaker].Gait : 0.f;
		MovePlayers(Dt);
		if (!bOldAtmos) MoveOfficials(Dt);   // v0.10.3: the assistant steps off the throw-in taker's spot (they used to freeze at restarts)
		EnforceRestartDistances();
		if (RestartTaker >= 0)
		{
			FPFPlayer& T = P[RestartTaker];
			bool bGKGo = false;
			if (GKT >= 0.f)
			{
				// v0.9.8 (owner: "the keeper steps back about four steps, then runs up and kicks when the button is pressed";
				// ISS study timing): stands 0.4 s; four back-steps facing the ball, 0.28 s each, 3 m on a line 20 deg off the
				// kick; settles 0.25 s; then, once a button is in (the AI goes at once), a three-stride run-up of 0.55 s and
				// the strike. A plays it short at any time. Poses: the walk cycle run backwards, the run, then the
				// "goal_kick" clip (PFSprites: plant / back-swing / strike / follow-through).
				GKT += Dt;
				const bool bPadGK = RestartTaker == Human && !Setup.bWatchOnly;
				const FVector2D KickPos = RestartSpot - GKLine * 0.6f;
				const FVector2D BackDir = -SafeN(Rot(GKLine, RestartSpot.Y >= 0.f ? -20.f : 20.f));
				const FVector2D BackPos = KickPos + BackDir * 3.f;
				constexpr float TStand = 0.4f, TBack = 1.12f, TSettle = 0.25f, TRun = 0.55f;
				if (bPadGK && Pad.Move.SizeSquared() > 0.04f) GKAim = SafeN(Proj.ScreenDirToWorld(Pad.Move));
				const bool bDraw34 = Drawn34() && T.Team == Setup.MouseTeam && !Dr34.bAuto; if (!bPadGK && (!bDraw34 || Ms28.Kind)) bGKQueued = true;   // v0.10: the pad's run-up starts when its bar is let go (SetPieceHuman)
				T.Gait = GaitWas;
				if (GKT < TStand) { T.Pos = KickPos; T.Vel = FVector2D::ZeroVector; }
				else if (GKT < TStand + TBack) { T.Pos = KickPos + BackDir * 3.f * ((GKT - TStand) / TBack); T.Vel = BackDir * 1.9f; T.Gait -= 1.8f * Dt; }
				else if (GKRunT < 0.f) { T.Pos = BackPos; T.Vel = FVector2D::ZeroVector; if (bGKQueued && GKT >= TStand + TBack + TSettle) GKRunT = 0.f; }
				else
				{
					GKRunT += Dt;
					const float U = FMath::Clamp(GKRunT / TRun, 0.f, 1.f);
					T.Pos = FMath::Lerp(BackPos, KickPos, 0.6f * U + 0.4f * U * U);   // accelerating, 3 to 6 m/s
					T.Vel = SafeN(KickPos - BackPos) * FMath::Lerp(3.f, 6.f, U); T.Gait += 2.2f * Dt;
					bGKGo = U >= 1.f;
				}
				T.Facing = SafeN(RestartSpot - T.Pos, GKLine);
			}
			else { T.Pos = RestartSpot - SafeN(T.Facing) * 0.6f; T.Vel = FVector2D::ZeroVector; }
			if (Restart == EPFRestart::ThrowIn) T.Pos.Y = FMath::Sign(RestartSpot.Y) * (HalfWid + 0.4f);
			Ball.Pos = FVector(Restart == EPFRestart::ThrowIn ? T.Pos.X : RestartSpot.X, Restart == EPFRestart::ThrowIn ? FMath::Sign(RestartSpot.Y) * (HalfWid - 0.25f) : RestartSpot.Y, Restart == EPFRestart::ThrowIn ? 1.9f : 0.11f); Ball.Vel = FVector::ZeroVector; Ball.Owner = -1;
			if (RestartTaker == Human && !Setup.bWatchOnly && SetPieceHuman(T, Pad, Dt, bGKGo)) return;   // v0.10: the pad's arrow, height and bar (PFSetPiece.cpp)
				const bool bHumanTaker = RestartTaker == Human;
				if (bHumanTaker && Pad.Move.SizeSquared() > 0.04f && GKT < 0.f) T.Facing = SafeN(Proj.ScreenDirToWorld(Pad.Move));
				ThrowCands.Reset();
				if (Restart == EPFRestart::ThrowIn && bHumanTaker)
				{
					// owner v0.7: rings over the three nearest team-mates; the stick picks one, A / X / Y throws to him
					TArray<int32> All;
					for (const FPFPlayer& Q : P) if (Q.Team == T.Team && Q.Index != T.Index && !Q.bKeeper && !Q.bSentOff) All.Add(Q.Index);
					All.Sort([&](int32 A, int32 B) { return FVector2D::DistSquared(P[A].Pos, T.Pos) < FVector2D::DistSquared(P[B].Pos, T.Pos); });
					for (int32 i = 0; i < 3 && i < All.Num(); ++i) ThrowCands.Add(All[i]);
					if (Pad.Move.SizeSquared() > 0.25f && ThrowCands.Num())
					{
						const FVector2D WD = SafeN(Proj.ScreenDirToWorld(Pad.Move));
						float BestC = -2;
						for (int32 i = 0; i < ThrowCands.Num(); ++i)
						{
							const float Cc = FVector2D::DotProduct(SafeN(P[ThrowCands[i]].Pos - T.Pos), WD);
							if (Cc > BestC) { BestC = Cc; ThrowPick = i; }
						}
					}
					ThrowPick = ThrowCands.Num() ? FMath::Clamp(ThrowPick, 0, ThrowCands.Num() - 1) : 0;
					if (ThrowCands.IsValidIndex(ThrowPick)) T.Facing = SafeN(P[ThrowCands[ThrowPick]].Pos - T.Pos, T.Facing);
				}
			const bool bDraw34 = Drawn34() && T.Team == Setup.MouseTeam && !Dr34.bAuto;   // v0.34: a dead ball of yours waits for your line
			const bool bGo = bDraw34 ? Ms28.Kind && (GKT < 0.f || bGKGo) : GKT >= 0.f ? (bGKGo || (bHumanTaker && Pad.bPass)) : bHumanTaker ? (Pad.bPass || Pad.bLob || Pad.bThrough || Pad.bShootReleased || Pad.bShootPressed || (PhaseT > 6.f && !HandsOff(P[RestartTaker]))) : PhaseT > 1.4f;
			const FVector2D PadDir = bHumanTaker && Pad.Move.SizeSquared() > 0.04f ? SafeN(Proj.ScreenDirToWorld(Pad.Move)) : FVector2D::ZeroVector;
			if (bGo)
			{
				Phase = EPFPhase::Play; PhaseT = 0;
				Wall.Reset();
				const bool bGKRoutine = GKT >= 0.f; GKT = -1.f; GKRunT = -1.f;
				if (bGKRoutine) { T.Facing = GKLine; T.Pos = RestartSpot - GKLine * 0.6f; }
				bNoOffsideKick = Restart == EPFRestart::ThrowIn || Restart == EPFRestart::Corner || Restart == EPFRestart::GoalKick;
				if (Restart == EPFRestart::FreeKick && bIndirectFK) { bIndirectLive = true; IndirectTaker = T.Index; }
				Ball.Owner = RestartTaker; Ball.LastTouch = RestartTaker; Ball.LastTeam = T.Team;
				const int32 D = AttackDir(T.Team);
				if (bDraw34 && DrawRestart34(T, bGKRoutine)) return;
				if (Restart == EPFRestart::ThrowIn)
				{
						int32 R = BestPassTarget(T, bHumanTaker && Pad.Move.SizeSquared() > 0.04f ? T.Facing : FVector2D(D, -FMath::Sign(RestartSpot.Y) * 0.5f), false);
						if (bHumanTaker && ThrowCands.IsValidIndex(ThrowPick)) R = ThrowCands[ThrowPick];
					StartClip(T, TEXT("throwin"), EPFKick::Throw);
					T.KickTarget = R; T.KickAim = R >= 0 ? P[R].Pos : T.Pos + T.Facing * 15.f; T.KickPower = 0.5f;
				}
				else if (Restart == EPFRestart::Corner)
				{
					FVector2D Box = FVector2D(FMath::Sign(RestartSpot.X) * (HalfLen - 8.f), Rng.Range(-5.f, 5.f));
					// v0.9.4: the pad's corner goes where the stick points: straight across the box = far post, any other way = near post,
					// no stick = the penalty spot; X / Y swing it in, A plays it short to the edge of the box
					if (bHumanTaker)
					{
						const float Sy = FMath::Sign(RestartSpot.Y);
						if (Pad.bPass) Box = FVector2D(FMath::Sign(RestartSpot.X) * (HalfLen - 12.f), Sy * (HalfWid - 10.f));
						else if (!PadDir.IsZero()) Box = FVector2D(FMath::Sign(RestartSpot.X) * (HalfLen - 7.f), Sy * (FVector2D::DotProduct(PadDir, FVector2D(0, -Sy)) > 0.5f ? -3.5f : 2.5f));
						else Box.Y = 0.f;
					}
					int32 R = -1; float BD = 1e9;
					for (FPFPlayer& Pl : P) if (Pl.Team == T.Team && Pl.Index != T.Index) { float Dd = FVector2D::DistSquared(Pl.Pos, Box); if (Dd < BD) { BD = Dd; R = Pl.Index; } }
					StartClip(T, TEXT("lob"), EPFKick::Lob); T.KickTarget = R; T.KickAim = R >= 0 ? P[R].Pos : Box; T.KickPower = 0.7f;
				}
				else if (Restart == EPFRestart::Penalty)
				{
					const FVector2D Goal = GoalCentre(T.Team, true);
					StartClip(T, TEXT("shot"), EPFKick::Shot);
					float Aim = Rng.Range(-GoalHalf + 0.4f, GoalHalf - 0.4f);
					if (bHumanTaker && Pad.Move.SizeSquared() > 0.04f) Aim = FMath::Clamp(FVector2D::CrossProduct(SafeN(Goal - T.Pos), SafeN(Proj.ScreenDirToWorld(Pad.Move))) * -6.f * (AttackDir(T.Team) > 0 ? 1 : -1), -GoalHalf + 0.4f, GoalHalf - 0.4f);
					T.KickAim = Goal + FVector2D(0, Aim); T.KickPower = 0.85f; T.KickTarget = -1;
				}
				else if (Restart == EPFRestart::FreeKick && !bIndirectFK && FVector2D::Distance(T.Pos, GoalCentre(T.Team, true)) < 30.f
					&& (!bHumanTaker || Pad.bShootReleased || Pad.bShootPressed))   // v0.9.4: the pad's man shoots with B only (A passes, X crosses)
				{
					StartClip(T, TEXT("shot"), EPFKick::Shot);
					T.KickAim = GoalCentre(T.Team, true) + FVector2D(0, Rng.Range(-GoalHalf + 0.5f, GoalHalf - 0.5f)); T.KickPower = 0.8f; T.KickTarget = -1;
					if (bHumanTaker && !PadDir.IsZero())
					{
						// aimed where the stick's line meets the goal line, as in open play
						const FVector2D Gc = GoalCentre(T.Team, true);
						if (FMath::Abs(PadDir.X) > 0.12f) T.KickAim = FVector2D(Gc.X, FMath::Clamp(T.Pos.Y + PadDir.Y * (Gc.X - T.Pos.X) / PadDir.X, -GoalHalf + 0.4f, GoalHalf - 0.4f));
					}
				}
				else if (Restart == EPFRestart::FreeKick && bHumanTaker && Pad.bLob)
				{
					// v0.9.4: X from a free kick: a cross into the box (or a long ball where the stick points)
					const FVector2D Gc = GoalCentre(T.Team, true);
					const FVector2D Spot = FVector2D::Distance(T.Pos, Gc) < 40.f ? Gc - FVector2D(D * 9.f, 0) : T.Pos + (PadDir.IsZero() ? T.Facing : PadDir) * 30.f;
					int32 R = -1; float BD = 1e9;
					for (const FPFPlayer& Pl : P) if (Pl.Team == T.Team && Pl.Index != T.Index && !Pl.bKeeper && !Pl.bSentOff) { const float Dd = FVector2D::DistSquared(Pl.Pos, Spot); if (Dd < BD) { BD = Dd; R = Pl.Index; } }
					StartClip(T, TEXT("lob"), EPFKick::Lob); T.KickTarget = R; T.KickAim = R >= 0 ? P[R].Pos : Spot; T.KickPower = 0.8f;
				}
				else if (Restart == EPFRestart::GoalKick)
				{
					StartClip(T, bGKRoutine ? TEXT("goal_kick") : TEXT("lob"), EPFKick::Clear);    // a goal kick is kicked off the ground, never punted from the hands
					T.KickAim = FVector2D(D * Rng.Range(0.f, 20.f), Rng.Range(-20.f, 20.f)); T.KickPower = 1.f; T.KickTarget = -1;
					if (Dist25() && ComputersTeam(T.Team)) { Gk25 = FGk25(); T.KickTarget = GkLong25(T, T.Pos, 0.f, T.KickAim); Gk25.bKick = T.KickTarget >= 0; }   // v0.25 gkdist25
					if (bHumanTaker)
					{
						// v0.9.4: the pad's goal kick: A plays it short to the man the stick picks, X / Y / B launch it where it points
						const int32 R = BestPassTarget(T, PadDir.IsZero() ? FVector2D(D, 0) : PadDir, false);
						if (Pad.bPass && R >= 0 && FVector2D::Distance(P[R].Pos, T.Pos) < 35.f) { StartClip(T, TEXT("pass"), EPFKick::Pass); T.KickTarget = R; T.KickAim = P[R].Pos; T.KickPower = 0.6f; }
						else if (!PadDir.IsZero() || !GKAim.IsZero()) T.KickAim = T.Pos + (PadDir.IsZero() ? GKAim : PadDir) * 45.f;
					}
				}
				else
				{
					int32 R = BestPassTarget(T, T.Facing, false);
					StartClip(T, TEXT("pass"), EPFKick::Pass); T.KickTarget = R; T.KickAim = R >= 0 ? P[R].Pos : T.Pos + T.Facing * 15.f; T.KickPower = 0.6f;
				}
			}
		}
		else { Phase = EPFPhase::Play; PhaseT = 0; }
		return;
	}
	default: break;
	}

	// ---- open play
	HalfT += Dt / (GameSpeed * Pace33());      // halves keep their real-time length
	MatchClock = (Half - 1) * 45.f + FMath::Min(45.f, HalfT / Setup.HalfSeconds * 45.f);
	// v0.9.4: the whistle waits for an attack to finish (it used to go with a shot in the air whenever the ball was loose)
	const bool bAttackOn = FMath::Abs(Ball.Pos.X) > 30.f && (Ball.Owner >= 0 || Ball.Vel.Size() > 2.f);
	// v0.10.3 (fable_iss_advice_v3 P1.3): hidden added time - the clock sits at 0:00 and nobody knows when the whistle comes
	const float HalfEnd = HalfLenNow();
	if (Setup.Mode35 && ModeEnd35()) return;
	if (HalfT >= HalfEnd && !Quick35() && (!bAttackOn || HalfT > HalfEnd + 8.f)) { BlowHalf(); return; }

	for (FPFPlayer& Pl : P)
	{
		Pl.NoTouch = FMath::Max(0.f, Pl.NoTouch - Dt); Pl.Wish = FVector2D::ZeroVector; Pl.bSprint = false;
		// v0.10 bug pass: the AI carrier's committed line (CarrierAI) outlived his carry: the next time he got the ball he set
		// off along a line from minutes before (after half-time, toward his own goal); it starts from where he faces now
		if (Ball.Owner != Pl.Index && !PFAB(41)) Pl.AIDir = FVector2D::ZeroVector;
		Pl.CarryT = Ball.Owner == Pl.Index ? FMath::Max(0.f, Pl.CarryT - Dt) : 0.f;
		if (Pl.BoostT > 0.f) Pl.BoostT = Ball.Owner >= 0 ? 0.f : Pl.BoostT - Dt;   // the burst lasts until somebody has the ball
	}
	Ball.ThroughT += Dt;
	if (PenShotT >= 0.f) { PenShotT += Dt; if (PenShotT > 1.5f || Ball.Owner >= 0) PenShotT = -1.f; }   // v0.10 bug pass: the penalty keeper's guess lasts while the kick is on its way
	// hands: only while a keeper owns it; the 8-second limit gives the opponents a corner (Law 12, 2025/26)
	if (Ball.Owner < 0 || !P[Ball.Owner].bKeeper) { bKeeperHands = false; HoldT = 0; GkPlan = -1; GkReset25(); }
	else if (bKeeperHands)
	{
		HoldT += Dt;
		{
			// he may carry it anywhere in his own area, no further
			FPFPlayer& K = P[Ball.Owner];
			const float Gx = -AttackDir(K.Team) * HalfLen, In = AttackDir(K.Team);
			const float Rel = FMath::Clamp((K.Pos.X - Gx) * In, 0.3f, 16.2f);
			K.Pos = FVector2D(Gx + Rel * In, FMath::Clamp(K.Pos.Y, -19.9f, 19.9f));
			if (K.Index == Human && HoldT > 5.f) SetBanner(FString::Printf(TEXT("%d"), FMath::Max(1, 9 - FMath::CeilToInt(HoldT))), 0.2f);
		}
		if (HoldT > 8.f)
		{
			FPFPlayer& K = P[Ball.Owner];
			Diag[33]++;
			Restart = EPFRestart::Corner; RestartTeam = 1 - K.Team; Corners[RestartTeam]++;
			RestartSpot = FVector2D(-AttackDir(K.Team) * (HalfLen - 0.3f), (K.Pos.Y >= 0 ? 1.f : -1.f) * (HalfWid - 0.3f));
			SetBanner(TEXT("8 SECONDS - CORNER"), 2.f); Sfx.Add(TEXT("whistle_short"));
			PlaceForRestart();
			return;
		}
	}
	// offside positions lapse once an opponent has the ball
	if (Ball.Owner >= 0 && P[Ball.Owner].Team != OffsideTeam) OffsideMask = 0;
	if (bIndirectLive && Ball.LastTouch != IndirectTaker) bIndirectLive = false;
	if (AnyPassFrom >= 0)
	{
		AnyPassT += Dt;
		if (P.IsValidIndex(AnyPassTo)) AnyPassMin = FMath::Min(AnyPassMin, (float)FVector2D::Distance(P[AnyPassTo].Pos, V2(Ball.Pos)));
		if (Ball.Owner >= 0) { if (P[Ball.Owner].Team == P[AnyPassFrom].Team && Ball.Owner != AnyPassFrom) { Diag[43]++; D23[9 + 4 * (P[AnyPassFrom].Team & 1)]++; } else if (P[Ball.Owner].Team != P[AnyPassFrom].Team) { Diag[45]++; D23[10 + 4 * (P[AnyPassFrom].Team & 1)]++; if (AnyPassMin > 2.f) Diag[47]++; if (Ball.Pos.Z > 0.6f) Diag[30]++; } AnyPassFrom = -1; }
		else if (AnyPassT > 6.f) { Diag[46]++; AnyPassFrom = -1; }
	}
	Highlight = FMath::Max(0.f, Highlight - Dt);
	FoulXT = FMath::Max(0.f, FoulXT - Dt);
	if (Ball.Owner >= 0 && FVector2D::Distance(P[Ball.Owner].Pos, GoalCentre(P[Ball.Owner].Team, true)) < 26.f) Highlight = FMath::Max(Highlight, 1.2f);
	// v0.16: the carrier's last half second (defenders read him late, SeenBall), and the loose ball's path ahead (PredictBall)
	{
		if (CarHistP.Num() != 64) { CarHistP.Init(V2(Ball.Pos), 64); CarHistV.Init(FVector2D::ZeroVector, 64); CarHead = 0; }
		if (Ball.Owner != CarOwner) { CarOwner = Ball.Owner; for (int32 i = 0; i < 64; ++i) { CarHistP[i] = Ball.Owner >= 0 ? P[Ball.Owner].Pos : V2(Ball.Pos); CarHistV[i] = Ball.Owner >= 0 ? P[Ball.Owner].Vel : V2(Ball.Vel); } }
		CarHistP[CarHead] = Ball.Owner >= 0 ? P[Ball.Owner].Pos : V2(Ball.Pos); CarHistV[CarHead] = Ball.Owner >= 0 ? P[Ball.Owner].Vel : V2(Ball.Vel);
		CarHead = (CarHead + 1) % 64;
		PredictBall();
	}
	const int32 Kicks26 = KickN;
	TeamAI(0, Dt); if (Fix26() && Phase != EPFPhase::Play) return;   // v0.26: a foul was given: this step is over
	TeamAI(1, Dt); if (Fix26() && Phase != EPFPhase::Play) return;
	if (Loose24()) LooseControl24(); else AirControl(Dt);   // v0.21.1: control goes early to the man who can reach a ball in the air; v0.23.1: to the best placed man for any loose ball, once (PFLoose24.cpp)
	if (Human >= 0 && !Setup.bWatchOnly) HumanControl(Dt, Pad);
	if (Ball.Owner >= 0) PossT[P[Ball.Owner].Team] += Dt; else if (Ball.LastTeam >= 0 && Ball.LastTeam < 2) PossT[Ball.LastTeam] += Dt;
	MovePlayers(Dt); if (Fix26() && Phase != EPFPhase::Play) return;
	ChestFace24(Dt);
	MoveOfficials(Dt);
	MoveManagers(Dt);
	KeeperClaim24(Dt);   // v0.23.1 gkcross24: his hands are there before a head (PFKeeper24.cpp)
	StrikeStep(Dt);   // v0.18 strikesync: first-time strikes and headers struck on their contact frame (PFBallPlay.cpp)
	Possession(Dt);
	BallPhysics(Dt);
	if (Setup.Mode35) ModeStep35(Dt);   // v0.35
	CheckOut(); AfterStep26(Kicks26);
}

void FPFMatch::MoveManagers(float Dt)
{
	for (FPFPlayer& Mg : Managers)
	{
		if (Mg.Act != EPFAct::None) { Mg.ActT += Dt; if (Mg.ActT > Mg.ActLen) Mg.Act = EPFAct::None; Mg.Vel = FVector2D::ZeroVector; continue; }
		Mg.AIThink -= Dt;
		if (Mg.AIThink <= 0)
		{
			Mg.AIThink = Rng.Range(2.f, 5.f);
			// pace the technical area, or bark an instruction
			if (Rng.Unit() < 0.3f) { Mg.Act = EPFAct::Clip; Mg.Clip = Rng.Unit() < 0.5f ? FName(TEXT("coach_shout")) : FName(TEXT("coach_point_forward")); Mg.ActT = 0; Mg.ActLen = 1.4f; Mg.Facing = FVector2D(0, -1); }
			else Mg.Wish = FVector2D(Mg.Home.X + Rng.Range(-3.f, 3.f) - Mg.Pos.X, 0);
		}
		const float Dx = Mg.Wish.X;
		Mg.Vel = FVector2D(FMath::Abs(Dx) > 0.2f ? FMath::Sign(Dx) * 1.3f : 0.f, 0);
		Mg.Wish.X -= Mg.Vel.X * Dt;
		Mg.Pos += Mg.Vel * Dt;
		Mg.Stride += FMath::Abs(Mg.Vel.X) * Dt;
		if (FMath::Abs(Mg.Vel.X) > 0.35f) Mg.Gait += 1.2f * Dt;   // v0.10.3: managers' walk cycle advances too
		if (Mg.Vel.SizeSquared() > 0.01f) Mg.Facing = SafeN(Mg.Vel); else Mg.Facing = FVector2D(0, -1);
	}
}

void FPFMatch::MoveOfficials(float Dt)
{
	for (int32 o = 0; o < Officials.Num(); ++o)
	{
		FPFPlayer& Of = Officials[o];
		FVector2D Target;
		if (o == 0) Target = V2(Ball.Pos) + FVector2D(-FMath::Sign(Ball.Pos.X + 0.01f) * 9.f, Ball.Pos.Y > 0 ? -7.f : 7.f);   // diagonal system, goal-side
		else
		{
			// each assistant runs one touchline, level with the second-last defender of the half he covers (approx: the ball, clamped)
			const float Side = o == 1 ? -1.f : 1.f;
			float X = FMath::Clamp(Ball.Pos.X, Side < 0 ? -HalfLen : 0.f, Side < 0 ? 0.f : HalfLen);
			// v0.10.3 (screenshot fix 4): at a throw-in on his line he stands 2.5 m off the taker, not on his spot
			if (Phase == EPFPhase::Restart && Restart == EPFRestart::ThrowIn && FMath::Sign(RestartSpot.Y) == Side && !bOldAtmos)
			{
				const float Off = RestartSpot.X > (Side < 0 ? -HalfLen * 0.5f : HalfLen * 0.5f) ? -2.5f : 2.5f;
				X = FMath::Clamp(RestartSpot.X + Off, -HalfLen, HalfLen);
			}
			Target = FVector2D(X, Side < 0 ? -(HalfWid + 0.9f) : HalfWid - 0.35f);   // far side: no track, the stand starts at the line
		}
		// v0.10.5 (play test: the referee stood 1-2 m off the ball, in the passing lane): when play comes within 4 m of
		// him he steps out of it, away from the ball's line, before taking up his diagonal again
		if (o == 0 && !bOldAtmos)
		{
			const FVector2D B = V2(Ball.Pos), Away = Of.Pos - B;
			if (Away.Size() < 4.f)
			{
				const FVector2D BV = V2(Ball.Vel);
				FVector2D Side = BV.SizeSquared() > 1.f ? FVector2D(-BV.Y, BV.X).GetSafeNormal() : SafeN(Away, FVector2D(0, 1));
				if (FVector2D::DotProduct(Side, Away) < 0.f) Side = -Side;
				Target = B + Side * 6.f;
			}
		}
		const FVector2D To = Target - Of.Pos;
		const float D = To.Size();
		const FVector2D Want = D > 0.8f ? SafeN(To) * FMath::Min(1.f, D / 5.f) : FVector2D::ZeroVector;
		Of.Vel = FMath::Lerp(Of.Vel, Want * 7.f, FMath::Min(1.f, Dt * 3.f));
		Of.Pos += Of.Vel * Dt;
		Of.Stride += Of.Vel.Size() * Dt;
		// v0.10.3 (play test S08): the officials' run cycle never advanced (Gait stayed 0), so every running frame was
		// run_contactR - the referee's east/west one is baked 16 px off the ground. Cadence as the players'.
		{ const float Sp = Of.Vel.Size(); if (Sp > 0.35f) Of.Gait += (Sp < 2.2f ? 1.2f : FMath::Clamp(Sp / HeightScale / (0.8f + 0.44f * Sp / HeightScale), 1.3f, 1.95f)) * Dt; }
		if (Of.Vel.SizeSquared() > 0.5f) Of.Facing = SafeN(Of.Vel);
		else Of.Facing = SafeN(V2(Ball.Pos) - Of.Pos);
		if (Of.Act != EPFAct::None) { Of.ActT += Dt; if (Of.ActT > Of.ActLen) Of.Act = EPFAct::None; }
	}
}

// ------------------------------------------------------------------------------------------------ human
void FPFMatch::HumanControl(float Dt, const FPFPadInput& Pad)
{
	FPFPlayer& H = P[Human];
	// aftertouch (ISS Deluxe's signature): for 0.45 s after a shot, cross or chip, pushing the stick across the ball's
	// flight bends it that way (curl round the wall, a banana cross, a shot hooked inside the post)
	AfterT += Dt;
	if (AfterT < 0.45f && Ball.Owner < 0 && Ball.LastTouch == Human && Pad.Move.SizeSquared() > 0.25f)
	{
		const FVector2D BV = SafeN(V2(Ball.Vel));
		const FVector2D SW = SafeN(Proj.ScreenDirToWorld(Pad.Move));
		const float Across = FVector2D::CrossProduct(BV, SW);          // + = stick to the ball's left
		// v0.23.1 aim24: a stick still held where it aimed the shot bends nothing (it took the ball on past the post); moved since, it does
		const bool bHeldAim = Aim24() && (Ball.LastKind == int32(EPFKick::Shot) || Ball.LastKind == int32(EPFKick::Chip)) && !AftRef.IsZero() && FVector2D::DotProduct(SW, AftRef) > 0.88f;
		if (!bHeldAim) Ball.Curl = FMath::Clamp(Ball.Curl + Across * Dt * 22.f, -7.f, 7.f);
	}
	const FVector2D Stick = Pad.Move.SizeSquared() > 0.03f ? Pad.Move : FVector2D::ZeroVector;
	FVector2D Snapped = Stick;
	// v0.18 match-keepers (owner: "Let's make the movement free form, so you can move in all and any directions"): the stick's
	// own angle (PFStance.cpp); the keys still give their 8 ways, as they only make those. -pfnofreemove: 12-way as v0.17
	if (!Stick.IsZero() && !PFFreeMove::On())
	{
		// v0.11.4 (owner: "8 directional movement. I'd like to make it now 12"): every 30 degrees; two arrow keys or a d-pad
		// corner (exactly 45) keep their true diagonal
		const bool bDiag = FMath::Abs(FMath::Abs(Stick.X) - FMath::Abs(Stick.Y)) < 1e-3f;
		const float Ang = bDiag ? FMath::Atan2(Stick.Y, Stick.X) : FMath::RoundToFloat(FMath::Atan2(Stick.Y, Stick.X) / (PI / 6.f)) * (PI / 6.f);
		Snapped = FVector2D(FMath::Cos(Ang), FMath::Sin(Ang));
	}
	FVector2D WDir = Stick.IsZero() ? FVector2D::ZeroVector : SafeN(Proj.ScreenDirToWorld(Snapped));
	const float Mag = FMath::Clamp(Stick.Size(), 0.f, 1.f);
	// v0.10.5 (owner: the other side "sprinting really hard"): the AI's chasers sprint on their own (a presser more than
	// 6 m off the ball, a marker tracking a run) while the pad's man only ran unless the sprint button was held. Now he
	// sprints the same way off the ball: stick pushed fully and the ball not at his feet (on the ball the button still
	// decides, so close control stays his choice). Not while the ball he just kicked is loose: in the play test he
	// sprinted after his own pass and took it back 2.5 m on (47 of 72 "lost" passes in one match).
	static const bool bOldPadRun = FParse::Param(FCommandLine::Get(), TEXT("pfoldpace"));
	if (H.Act == EPFAct::None || H.Act == EPFAct::Clip) { H.Wish = WDir * Mag; H.bSprint = Pad.bSprint || (!bOldPadRun && Ball.Owner != Human && !(Ball.Owner < 0 && Ball.LastTouch == Human) && Mag > 0.85f); }
	// v0.9.8: a through ball taken in stride - his first touch carries him on while the stick is left alone
	if (Stick.IsZero() && H.CarryT > 0.f && Ball.Owner == Human && (H.Act == EPFAct::None || H.Act == EPFAct::Clip)) { H.Wish = H.CarryDir; H.bSprint = true; }
	// v0.9.3 (owner: "make it true to our controller aim"): movement is 12-way (8 before v0.11.4), but passes and shots aim along the
	// stick's exact angle on screen (not the snapped one)
	const FVector2D RawDir = Stick.IsZero() ? FVector2D::ZeroVector : SafeN(Proj.ScreenDirToWorld(Stick));
	const FVector2D AimDir = RawDir.IsZero() ? H.Facing : RawDir;
	PadRaw = RawDir; PadAim = AimDir;   // v0.21.1 (PadHeadAim)
	const bool bHasBall = Ball.Owner == Human;
	// v0.16 anticipation: the ball is loose and he is first to it (a pass, a rebound, a loose ball): where and when he meets it
	bPress24 = Pad.bShootPressed || Pad.bPass || Pad.bLob || Pad.bThrough;
	{ FVector2D At = FVector2D::ZeroVector; float T = 99.f; bChestOn = !bHasBall && ChestPlan24(H, ChestAt, ChestT); const bool bA = !bHasBall && PadAnticipates(H, At, T); AntT = bA ? T : 99.f; AntAt = At; }
	const bool bAnt = AntT < 90.f;
	ShotKindLive = Pad.bChipMod ? 3 : Pad.bFinesseMod ? 2 : 0;
	// B pressed with the ball on its way to him: the shot charges now and is struck first time as it reaches his foot
	// (released early it waits for the ball; still held it goes the moment the ball is there). -pfoldanticip: the old way.
	if (bPreShot)
	{
		if (bPreShotHeld) { H.Charge = FMath::Min(1.f, H.Charge + Dt / GameSpeed / 0.45f); if (Pad.bShootReleased || !Pad.bShootHeld) bPreShotHeld = false; }
		const bool bGone = (Ball.Owner >= 0 && Ball.Owner != Human) || (!bAnt && !bHasBall && FVector2D::Distance(H.Pos, V2(Ball.Pos)) > 3.f) || Phase != EPFPhase::Play;
		if (bGone) { bPreShot = bPreShotHeld = false; H.Charge = 0.f; }
	}
	if (Pad.bShootPressed && !bHasBall && bAnt && !bPreShot && (H.Act == EPFAct::None || (H.Act == EPFAct::Clip && H.PendingKick == EPFKick::None)))
	{
		bPreShot = true; bPreShotHeld = Pad.bShootHeld || !Pad.bShootReleased; H.Charge = 0.f; Diag[31]++;
	}
	else if (Pad.bShootPressed) BufShoot = 0.22f;
	// v0.10 bug pass: a bar started with a pass on its way to him (allowed below) and let go more than 0.22 s before it
	// arrived was lost - the buffer ran out in flight and he trapped it instead of the first-time ball. While a team-mate's
	// pass is still coming to him the released pass, through ball or cross waits for it (a shot press keeps its 0.22 s).
	// v0.16: so does one pressed with a rebound or a loose ball on its way to him (anticipation)
	const bool bPassComing = (Ball.Owner < 0 && Ball.LastTeam == H.Team && P.IsValidIndex(Ball.LastTouch) && Ball.LastTouch != Human
		&& P[Ball.LastTouch].KickTarget == Human && Ball.Vel.SizeSquared() > 0.5f && Phase == EPFPhase::Play && !PFAB(44)) || bAnt;
	ON_SCOPE_EXIT { const float Dk = bPassComing ? 0.f : Dt; BufPass = FMath::Max(0.f, BufPass - Dk); BufLob = FMath::Max(0.f, BufLob - Dk); BufThrough = FMath::Max(0.f, BufThrough - Dk); BufShoot = FMath::Max(0.f, BufShoot - Dt); };
	// v0.9.8 power bar (owner: "if I tap it, it's a very short pass to the closest player. But the longer I hold it, the
	// further the ball will travel to a different player"): A or Y pressed with the ball at his feet (or one on its way to
	// him) starts the bar; it fills in 0.45 s and the ball goes on release (or when it is full). A press with the button
	// already up is a tap. Holding Y also sends the runner it picks on his run at once (held onside until the pass).
	const float DBall = FVector2D::Distance(H.Pos, V2(Ball.Pos));
	const bool bOurLoose = Ball.Owner < 0 && Ball.LastTeam == H.Team && Phase == EPFPhase::Play;
	const bool bKickable = (bHasBall && !(H.bKeeper && bKeeperHands))
		|| (bOurLoose && (DBall < 4.f || (P.IsValidIndex(Ball.LastTouch) && Ball.LastTouch != Human && P[Ball.LastTouch].KickTarget == Human)))
		|| bAnt;   // v0.16: a rebound or loose ball he is first to: the pass bar may start before it gets to him
	if (ChargeOwner != Human || (Ball.Owner >= 0 && P[Ball.Owner].Team != H.Team)) bPassCharging = false;
	bool bStartedCharge = false;
	// v0.10 the cross bar: X starts a third bar the same way (orange, full in CrossFullT); with the ball wide near their
	// goal the stick only has to point roughly into the box (or not at all): the aim is the box
	auto CrossAim = [&](FVector2D A)
	{
		const FVector2D Goal = GoalCentre(H.Team, true);
		if (FVector2D::Distance(H.Pos, Goal) < 40.f && FMath::Abs(H.Pos.Y) > 14.f)
		{
			const FVector2D Box = SafeN(Goal - FVector2D(AttackDir(H.Team) * 9.f, 0) - H.Pos);
			if (RawDir.IsZero() || FVector2D::DotProduct(SafeN(A), Box) < 0.64f) return Box;
		}
		return A;
	};
	if ((Pad.bPass || Pad.bThrough || Pad.bLob) && !bPassCharging && bKickable)
	{
		bPassCharging = true; bPassChargeThrough = !Pad.bPass && Pad.bThrough; bPassChargeLob = !Pad.bPass && !Pad.bThrough;
		PassHoldT = 0.f; PassCharge = 0.f; ChargeOwner = Human; bStartedCharge = true; PassPickT = 0.f; PassPick = -1;
	}
	else if (Pad.bPass && !bPassCharging) { BufPass = 0.22f; PendHoldT = 0.f; }        // the keeper's throw (and the old buffer)
	else if (Pad.bThrough && !bPassCharging) { BufThrough = 0.22f; PendHoldT = 0.f; }
	if (Pad.bLob && !(bStartedCharge && bPassChargeLob)) { BufLob = 0.22f; PendLobHoldT = 0.25f; }   // keeper, tackle, or over another bar
	if (bPassCharging)
	{
		PassHoldT += Dt / GameSpeed;   // v0.10: the bars fill in real seconds (the slower GameSpeed must not stretch the press)
		PassCharge = FMath::Clamp(PassHoldT / BarFullT(), 0.f, 1.f);
		if (bPassChargeLob) PassPick = PadCrossPick(H, CrossAim(AimDir), PassHoldT, PassPickPt);
		else if (bPassChargeThrough)
		{
			PassPickT -= Dt;
			if (PassPickT <= 0.f)
			{
				PassPickT = 0.1f; float Tt = 0.f;
				PassPick = PadThroughPick(H, AimDir, PassHoldT, Pad.bChipMod, PassPickPt, Tt);
				if (P.IsValidIndex(PassPick)) { FPFPlayer& Q = P[PassPick]; Q.RunT = FMath::Max(Q.RunT, 0.5f); Q.RunTo = PassPickPt; Q.bSettled = false; }
			}
		}
		else PassPick = PadPassTarget(H, AimDir, PassHoldT, PassPickPt);
		const bool bHeld = bPassChargeLob ? Pad.bLobHeld : bPassChargeThrough ? Pad.bThroughHeld : Pad.bPassHeld;
		if (!bHeld || PassHoldT >= BarFullT())
		{
			bPassCharging = false;
			if (bPassChargeLob) { PendLobHoldT = PassHoldT; BufLob = 0.22f; }
			else { PendHoldT = PassHoldT; if (bPassChargeThrough) BufThrough = 0.22f; else BufPass = 0.22f; }
		}
	}

	if (PlanStrike(H, Pad, RawDir, AimDir)) return;   // v0.18 strikesync: B / A / Y / X with the ball on its way, timed to meet it (PFBallPlay.cpp)
	// v0.23.3 chest24: it is up off his own chest and B is down: the stick only aims, he stays with it until it has dropped for the volley
	if (bPreShot && ChestOwn24(H) && Ball.Pos.Z > 0.45f && H.Strike == 0)
	{
		float Tc, Zc; FVector2D Ac; StrikeArrival(H, Tc, Zc, Ac, false); if (Tc > 90.f) Ac = V2(Ball.Pos);
		const FVector2D To = Ac - H.Facing * 0.4f - H.Pos;
		H.bSprint = false; H.Wish = To.Size() > 0.12f ? SafeN(To) * FMath::Clamp(To.Size() / 0.8f, 0.15f, 0.8f) : FVector2D::ZeroVector;
		return;
	}
	if (bHasBall || (Ball.Owner < 0 && Ball.LastTouch == Human && FVector2D::Distance(H.Pos, V2(Ball.Pos)) < 2.f))
	{
		// a kick in progress finishes; anything else (a turn, a trap) is cancelled by a kick press
		if (H.Act != EPFAct::None && (H.Act != EPFAct::Clip || H.PendingKick != EPFKick::None)) return;
		// the ball leaves the boot on the press (ISS): the kick fires now, the clip just plays out
		auto KickNow = [&](FName Clip, EPFKick Kind, int32 R, FVector2D Aim, float Pow)
		{
			StartClip(H, Clip, Kind); H.KickTarget = R; H.KickAim = Aim; H.KickPower = Pow;
			const bool bDefer = PadStrikeDefer(H);   // v0.18 strikesync: the ball leaves on the clip's contact frame (MovePlayers), not on the press
			if (!bDefer) { H.bEventFired = true; FireKick(H); }
			BufPass = BufLob = BufThrough = BufShoot = 0;
			if (!bDefer) { bPendSpace = false; bPadThroughFixed = false; PendPassCharge = -1.f; }
			PassPick = -1; bPassCharging = false;
		};
		// v0.16 the anticipated strike: B was pressed (and charged) before the ball got here - struck first time, now
		if (bPreShot && bHasBall && !(H.bKeeper && bKeeperHands))
		{
			bPreShot = bPreShotHeld = false; H.bCharging = false; ++PT_FirstTime; ++PT_FirstTimeShots; Diag[55]++;
			BufPass = BufLob = BufThrough = BufShoot = 0; bPassCharging = false;
			PadShoot(H, Pad, RawDir, AimDir, true);
			return;
		}
		// the keeper with the ball in his hands (nobody may challenge him): he carries it inside his area; A throws to the
		// team-mate the stick picks, Y rolls it out ahead, X throws it long, B kicks it out of his hands
		if (H.bKeeper && bKeeperHands && bHasBall)
		{
			if (BufPass > 0 || BufThrough > 0 || BufLob > 0)
			{
				const int32 R = BestPassTarget(H, AimDir, BufThrough > 0);
				StartClip(H, TEXT("gk_throw"), EPFKick::Throw); H.KickTarget = R; H.KickAim = R >= 0 ? P[R].Pos : H.Pos + AimDir * 20.f; H.KickPower = BufLob > 0 ? 0.9f : 0.6f;
				BufPass = BufLob = BufThrough = BufShoot = 0;
				return;
			}
			if (BufShoot > 0)
			{
				const int32 R = BestPassTarget(H, AimDir, false);
				StartClip(H, TEXT("gk_punt"), EPFKick::Punt); H.KickTarget = -1; H.KickPower = 1.f;
				H.KickAim = (R >= 0 && FVector2D::Distance(P[R].Pos, H.Pos) > 25.f) ? P[R].Pos : H.Pos + AimDir * 45.f;
				BufPass = BufLob = BufThrough = BufShoot = 0;
				return;
			}
			return;
		}
		// skill moves (right stick, owner v0.7): flick left = body feint to his left; flick right = step-over and knock
		// the ball away to his right. Defenders close by may buy it and commit the wrong way for a moment.
		if (bHasBall && (Pad.bFeintL || Pad.bFeintR) && (H.Act == EPFAct::None || (H.Act == EPFAct::Clip && H.PendingKick == EPFKick::None)))
		{
			const FVector2D F = SafeN(Proj.DirToScreen(H.Facing), FVector2D(1, 0));
			const FVector2D Side = SafeN(Proj.ScreenDirToWorld(Pad.bFeintL ? FVector2D(F.Y, -F.X) : FVector2D(-F.Y, F.X)), FVector2D(0, 1));
			StartClip(H, TEXT("feint"));
			H.FeintT = Pad.bFeintR ? 0.42f : 0.3f;
			// v0.11.4: the approved skill takes (they were in the atlas but nothing drew them)
			H.SkillAnim = H.ActN % 2 ? TEXT("skill_flipflap") : Pad.bFeintR ? TEXT("skill_stepover") : TEXT("skill_feint");
			H.SkillLen = H.SkillT = 0.6f; H.bSkillTurn = false;
			H.FeintDir = Pad.bFeintR ? SafeN(H.Facing + Side * 1.6f) : H.Facing;
			for (FPFPlayer& D : P)
				if (D.Team != H.Team && !D.bKeeper && !D.bSentOff && FVector2D::Distance(D.Pos, H.Pos) < 4.5f)
				{
					const float Bite = 0.8f - 0.5f * T01(D.Setup.Stats.Reactions) + 0.25f * (T01(H.Setup.Stats.Control) - 0.5f) + 0.6f * ClassGap(H.Setup.Stats, D.Setup.Stats);   // v0.16: the gap in class
					if (Rng.Unit() < Bite)
					{
						D.FooledT = 0.55f; D.NoTouch = FMath::Max(D.NoTouch, 0.45f);
						D.Vel = (Pad.bFeintL ? Side : -Side) * FMath::Max(3.f, D.Vel.Size());
					}
				}
			Sfx.Add(TEXT("crowd_ooh"));
			return;
		}
		// v0.9.2 (owner: "tell other players that don't have the ball on our team to make runs by tapping the left
		// bumper"): LB with the ball sends the best-placed team-mate ahead of the ball on a forward run into space for
		// about 3 s; Y then picks him first and plays it into his path
		if (bHasBall && Pad.bSwitch)
		{
			const int32 Ad = AttackDir(H.Team);
			int32 Best = -1; float BS = -1e9;
			for (const FPFPlayer& Q : P)
			{
				if (Q.Team != H.Team || Q.Index == Human || Q.bKeeper || Q.bSentOff || Q.RunT > 0) continue;
				const float Ahead = (Q.Pos.X - H.Pos.X) * Ad, Dd = FVector2D::Distance(Q.Pos, H.Pos);
				if (Dd > 38.f || Ahead < -6.f) continue;
				const float Sc = Ahead * 1.2f - FMath::Abs(Dd - 16.f) * 0.6f + (Q.Setup.Role == EPFRole::FWD ? 8.f : Q.Setup.Role == EPFRole::MID ? 3.f : -6.f);
				if (Sc > BS) { BS = Sc; Best = Q.Index; }
			}
			if (Best >= 0)
			{
				FPFPlayer& Q = P[Best];
				Q.RunT = 3.f; Q.bSettled = false;
				const float Into = FMath::Clamp(-Q.Pos.Y * 0.25f, -6.f, 6.f);   // bends toward the middle
				Q.RunTo = FVector2D(FMath::Clamp(Q.Pos.X + Ad * 18.f, -HalfLen + 6.f, HalfLen - 6.f), FMath::Clamp(Q.Pos.Y + Into, -HalfWid + 3.f, HalfWid - 3.f));
				Sfx.Add(TEXT("whistle_short"));
			}
		}
		if (H.FeintT > 0)
		{
			H.FeintT -= Dt;
			H.Wish = H.FeintDir; H.bSprint = true;
			if (Pad.bFeintR || H.FeintDir != H.Facing) H.Facing = SafeN(FMath::Lerp(H.Facing, H.FeintDir, 0.25f));
		}
		if (BufPass > 0)
		{
			// v0.9.8 true-direction pass: the man on the stick's line at the bar's distance, else into space along it
			FVector2D Sp; const int32 R = PadPassTarget(H, AimDir, PendHoldT, Sp);
			PendPassCharge = FMath::Clamp(PendHoldT / PassFullT, 0.f, 1.f);
			if (R >= 0) { KickNow(TEXT("pass"), EPFKick::Pass, R, P[R].Pos, 0.6f); return; }
			// nobody near the line: played exactly along the stick, weighted to stop at the bar's distance; the team-mate
			// nearest that spot (within 15 m) chases it and takes control
			int32 Ch = -1; float CD = 15.f;
			for (const FPFPlayer& Q : P) if (Q.Team == H.Team && Q.Index != Human && !Q.bSentOff && !Q.bKeeper) { const float Dd = FVector2D::Distance(Q.Pos, Sp); if (Dd < CD) { CD = Dd; Ch = Q.Index; } }
			bPendSpace = true;
			KickNow(TEXT("pass"), EPFKick::Pass, Ch, Sp, 0.6f); return;
		}
		if (BufThrough > 0)
		{
			// v0.9.8 through ball: along the stick into the space ahead of the runner (the bar: how far ahead)
			FVector2D Pt; float Tt = 0.f;
			const int32 R = PadThroughPick(H, AimDir, PendHoldT, Pad.bChipMod, Pt, Tt);
			bPadThroughFixed = true; PadThroughT = Tt;
			KickNow(TEXT("pass"), EPFKick::Through, R, Pt, 0.75f); return;
		}
		if (BufLob > 0)
		{
			// v0.10 X with the cross bar: a tap is a low ball to the nearest man on the aim line, a held bar goes higher and
			// further to a man further along it (full: the farthest - the far post, or the far winger for a switch)
			FVector2D Pt; int32 R = PadCrossPick(H, CrossAim(AimDir), PendLobHoldT, Pt);
			SetCross(H, Pt, CrossChargeFor(PendLobHoldT), PendLobHoldT < PassTapT);
			if (R < 0) R = CrossReceiver(H, H.KickAim);   // v0.18 crosshead: nobody on the aim line - the team-mate nearest where it drops goes for it
			PendLobHoldT = 0.25f;
			KickNow(TEXT("lob"), EPFKick::Lob, R, H.KickAim, 0.85f);   // (SetCross's aim: Pt, or crossdirect's)
			return;
		}
		if (BufShoot > 0 && !H.bCharging) { H.bCharging = true; H.Charge = 0; BufShoot = 0; }
		if (H.bCharging)
		{
			H.Charge = FMath::Min(1.f, H.Charge + Dt / GameSpeed / 0.45f);   // v0.10: real seconds, as tuned (GameSpeed 1.05 -> 0.89)
			if (Pad.bShootReleased || !Pad.bShootHeld || H.Charge >= 1.f)
			{
				H.bCharging = false;
				PadShoot(H, Pad, RawDir, AimDir, false);   // v0.16 (the v0.15 shot: -pfoldshot)
			}
		}
		return;
	}

	// without the ball
	if (!bPreShot) H.bCharging = false;
	// the other side's keeper has it in his hands: everyone, the pad's player too, walks out of his area
	if (KeeperHolding() && P[Ball.Owner].Team != H.Team && InOwnBox(P[Ball.Owner].Team, H.Pos))
	{
		// v0.9.4 (playtest: "keeper crowded ticks"): out of the area at a run, the shortest way, not a stroll toward halfway
		const float Edge = -AttackDir(P[Ball.Owner].Team) * (HalfLen - 17.5f);
		const bool bSideOut = 20.4f - FMath::Abs(H.Pos.Y) < FMath::Abs(H.Pos.X - Edge);   // nearer the side of the box than its front
		H.Wish = bSideOut ? FVector2D(0, FMath::Sign(H.Pos.Y)) : FVector2D(FMath::Sign(Edge - H.Pos.X), 0); H.bSprint = true;
		return;
	}
	// v0.9 locked pass (owner: "it should be auto-targeted until the player receives the ball ... we shouldn't be able to
	// move the receiving player away ... it should be all automatic"): while a pass meant for him is travelling, the
	// stick does nothing; he runs onto it himself (to his feet, the meeting point, or where a lofted ball comes down).
	// Buttons still buffer, so a pass or shot pressed just before it arrives is played first time.
	if (Ball.Owner < 0 && H.BoostT > 0.f && Ball.LastKind == int32(EPFKick::Through) && Phase == EPFPhase::Play)
	{
		// v0.9.4 through ball: he sprints onto it with his burst, the stick idle (buttons still buffer a first-time shot)
		float Tm = 0.f;
		const FVector2D To = ThroughMeet(H, &Tm) - H.Pos;
		H.bSprint = true;
		H.Wish = SafeN(To, H.Facing) * ThroughPace(H, To.Size(), Tm);   // through the meeting point, timed to arrive with the ball
		if (To.Size() < 1.5f) H.Wish = SafeN(SafeN(V2(Ball.Vel), H.Facing) + SafeN(To, H.Facing) * 0.5f) * FMath::Max(0.4f, H.Wish.Size());   // there: run on with it, not round in circles
		return;
	}
	if (Ball.Owner < 0 && Ball.LastTeam == H.Team && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].KickTarget == Human && Ball.LastTouch != Human
		&& Ball.Vel.SizeSquared() > 0.5f && Phase == EPFPhase::Play)
	{
		const FVector2D BP = V2(Ball.Pos), BV = V2(Ball.Vel);
		FVector2D Goal2 = BP;
		if (Ball.Pos.Z > 0.3f || Ball.Vel.Z > 0.5f)
		{
			// lofted: where it comes down
			const float Vz = Ball.Vel.Z, Z0 = Ball.Pos.Z - 0.11f;
			const float Tl = (Vz + FMath::Sqrt(FMath::Max(0.f, Vz * Vz + 2.f * G * Z0))) / G;
			Goal2 = BP + BV * Tl * 0.92f;
			if (PFBallPlay::CrossHead() && CrossBall()) Goal2 = CrossMeet(H);   // v0.18 crosshead: he attacks it where it comes to head height
		}
		else
		{
			Goal2 = MeetPoint(H);   // v0.14: on its real path, where he can first get to it
		}
		if (bChestOn) Goal2 = ChestAt;   // v0.23.3 chest24: where it is at his chest
		const FVector2D To = Goal2 - H.Pos;
		H.bSprint = To.Size() > 6.f || (bChestOn && To.Size() > 1.2f);
		H.Wish = To.Size() > (bChestOn ? 0.15f : 0.35f) ? SafeN(To) * FMath::Clamp(To.Size() / (bChestOn ? 0.8f : 2.f), 0.3f, 1.f) : FVector2D::ZeroVector;
		if (!H.Wish.IsNearlyZero()) H.Facing = SafeN(FMath::Lerp(H.Facing, SafeN(BP - H.Pos, H.Facing), 0.2f));
		return;
	}
	// v0.16 (owner: "the game knows the ball is going to get to our feet"): a rebound or a loose ball he is first to - with
	// the stick let go he runs onto it, to where its path meets him (shown by a ring), as he does for a pass; pushed, the
	// stick is his. Buttons pressed now are played first time as it reaches him.
	// v0.23.2 (Fable's first review: pressed with the stick pointing where the ball should go, he ran off that way and left it): with a
	// button down for the ball the stick aims and he goes to it. Pointing at the ball the stick still runs him (his full stride)
	const bool bAims = GoFor24() && bAnt && !Stick.IsZero() && (PadAsks() || bPassCharging) && (bChestOn || (bPreShot && ChestOwn24(H)) || FVector2D::Distance(AntAt, H.Pos) < 0.7f || FVector2D::DotProduct(SafeN(AntAt - H.Pos), WDir) < 0.6f);
	if (bAnt && (Stick.IsZero() || bAims) && (H.Act == EPFAct::None || (H.Act == EPFAct::Clip && H.PendingKick == EPFKick::None)))
	{
		const FVector2D To = AntAt - H.Pos;
		H.bSprint = To.Size() > 5.f;
		H.Wish = To.Size() > (bChestOn ? 0.15f : 0.3f) ? SafeN(To) * FMath::Clamp(To.Size() / (bChestOn ? 0.8f : 2.f), 0.35f, 1.f) : FVector2D::ZeroVector;
		H.Facing = SafeN(FMath::Lerp(H.Facing, SafeN(V2(Ball.Pos) - H.Pos, H.Facing), 0.2f), H.Facing);
		if (Pad.bSwitch) { /* LB still switches */ }
		else return;
	}
	// a pass pressed just before a ball arrives is a first-time pass, not a switch
	const bool bIncoming = (Ball.Owner < 0 && Ball.LastTeam == H.Team && Ball.LastTouch != Human && FVector2D::Distance(H.Pos, V2(Ball.Pos)) < 4.f) || bAnt || (Loose24() && Ball.Owner < 0);   // v0.23.1 loose24: A is for the ball
	if (Pad.bSwitch || (Pad.bPass && !bIncoming && !bStartedCharge && !bPassCharging))
	{
		BufPass = BufLob = BufThrough = BufShoot = 0;
		// next-best teammate to the ball (ISS style)
		int32 Best = -1; float BD = 1e9;
		for (const FPFPlayer& Pl : P)
			if (Pl.Team == H.Team && !Pl.bKeeper && !Pl.bSentOff && Pl.Index != Human)
			{
				float D = FVector2D::DistSquared(Pl.Pos, V2(Ball.Pos));
				if (Loose24() && Ball.Owner < 0) { FVector2D A2; InterceptFor(Pl, A2, D, 0.1f, 2.2f); }   // v0.23.1: the next man to a loose ball
				if (D < BD) { BD = D; Best = Pl.Index; }
			}
		SwitchHuman(Best);
		return;
	}
	if (H.Act == EPFAct::None)
	{
		const bool bAirLoose = Loose24() && Ball.Owner < 0 && Ball.Pos.Z > 0.9f;   // v0.23.1: no slide or tackle at a ball over his head
		if (Pad.bShootPressed && !bPreShot && !bAirLoose)   // v0.16: not a press that charged an anticipated strike
		{
			H.Act = EPFAct::Slide; H.Clip = TEXT("slide"); H.ActT = 0; H.ActLen = PFClips::Get(H.Clip).Length() / H.A.AnimRate;
			// v0.8 slide assist: if the ball is within 5 m and roughly where he points (or the stick is idle) he slides at
			// where it will be, so a slide that should win the ball does
			FVector2D SDir = AimDir;
			const FVector2D ToB = V2(Ball.Pos) + V2(Ball.Vel) * 0.3f - H.Pos;
			if (ToB.Size() < 5.f && Ball.Pos.Z < 0.8f && (WDir.IsZero() || FVector2D::DotProduct(SafeN(ToB), AimDir) > 0.3f)) SDir = SafeN(ToB, AimDir);
			H.Facing = SDir; H.Vel = SDir * FMath::Clamp(H.Vel.Size() + 1.5f, 6.5f, 8.f);
			Sfx.Add(TEXT("slide"));
		}
		else if (!bAirLoose && ((Pad.bLob && !(bStartedCharge && bPassChargeLob)) || (Pad.bThrough && !bStartedCharge && !bPassCharging)))
		{
			StartClip(H, TEXT("tackle"));
			if (Ball.Owner >= 0 && !KeeperHolding() && P[Ball.Owner].Team != H.Team && FVector2D::Distance(H.Pos, V2(Ball.Pos)) < H.A.TackleReach)
			{
				FPFPlayer& O = P[Ball.Owner];
				float Win = H.A.TackleWin - O.A.TouchDist * 0.08f + (1.f - O.A.FirstTouchErr) * -0.15f;
				// v0.19.3: from behind a man who is running away it seldom comes off, and the better dribbler rides it (as the
				// computer's own tackles since v0.11.3 and v0.19.2; 43% of the computer's attacks ended on the pad's tackle)
				if (BallOn())
				{
					const FVector2D ToDef = SafeN(H.Pos - O.Pos); const float Away = FVector2D::DotProduct(SafeN(O.Vel, O.Facing), ToDef);
					Win *= (Away < -0.3f && O.Vel.Size() > 3.f ? 0.55f : Away < 0.3f ? 0.85f : 1.f) * FMath::Clamp(1.f - ReadTackleK * ClassGap(O.Setup.Stats, H.Setup.Stats), 0.55f, 1.2f);
				}
				if (Rng.Unit() < FMath::Clamp(Win, 0.1f, 0.9f))
				{
					Ball.Owner = Human; Ball.Vel = FVector::ZeroVector; O.NoTouch = 0.5f; Ball.LastTouch = Human; Ball.LastTeam = H.Team; Ball.LastKind = 0;
					// v0.23 tkkeep23 (-pfnotkkeep23): the press that won the ball is spent. It stayed in the pass buffer, so the moment the ball
					// was his he played it away again, a long ball (X) or a through ball (Y) nobody had asked for
					static const bool bKeep = PF::Ship(TEXT("tkkeep23")); if (bKeep) { BufLob = BufThrough = 0.f; }
				}
			}
		}
	}
}

// v0.16 the pad's shot, struck from the bar (or first time, the bar charged while the ball came to him).
// Owner: "a 95 overall player is having a hard time scoring on a 60 overall goalkeeper"; "make it easier where we can pick
// our spot: left side of the goal, middle, or right side"; "our shots need to be better too: more variety, higher shots,
// power shots, finesse shots". The stick at release picks the spot (pushed up or down the screen: that post; at the goal:
// the middle, just off the keeper; let go: the far post, away from the keeper). B tapped or held is the shot as before; held
// until the bar is full it is a POWER shot (driven, fast and flat, less fine); RB + B a FINESSE shot (placed inside the post,
// curled in, a touch slower); LB + B the chip; the right stick up at release puts it HIGH (the top of the net), down keeps it
// on the grass. How close to the spot it goes is the finisher's own spread; whether the keeper gets a hand to it is the
// contest of the two (ShotBeatP): the shooter's finishing against the keeper's handling and reactions, the placement for his
// reach, the time he has, the strike, the distance.
void FPFMatch::PadShoot(FPFPlayer& H, const FPFPadInput& Pad, FVector2D RawDir, FVector2D AimDir, bool bFirstTime)
{
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("pfoldshot"));
	PadShotType = PS_Basic; PadShotZ = -1.f; PadShotCurl = 0.f; LastBeatP = -1.f; PadBeats = -1; LastShotZone = 2;
	if (bOld)
	{
		const FVector2D Goal = GoalCentre(H.Team, true);
		// stick steers the shot across the goal mouth
		const FVector2D ToGoal = SafeN(Goal - H.Pos);
		const float Side = FVector2D::CrossProduct(ToGoal, AimDir);
		FVector2D Aim = Goal + FVector2D(0, FMath::Clamp(-Side * 6.f, -GoalHalf + 0.4f, GoalHalf - 0.4f) * (AttackDir(H.Team) > 0 ? 1 : -1));
		// v0.9.6 (owner: "everything goes near post ... we need to be able to shoot far post or near post, or the ball
		// goes right at the goalie if the shot's bad ... if the shot's good, it goes to the left or to the right, and
		// the goalie either saves it or misses it ... an amazing shot obviously goes in"). v0.9.3 followed the stick's
		// line to the goal line, so running at goal from the side always found the near post. Now the stick only picks
		// a post: pushed up or down the screen, that post; toward goal or let go, the far post (the one away from the
		// keeper when central). Where the ball goes between the keeper and that corner is the shot's quality.
		const int32 Ad = AttackDir(H.Team);
		float KY = Goal.Y; for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != H.Team && !K.bSentOff) KY = K.Pos.Y;
		float PostSide;
		if (!RawDir.IsZero() && FMath::Abs(RawDir.Y) > 0.3f) PostSide = FMath::Sign(RawDir.Y);
		else if (FMath::Abs(H.Pos.Y - Goal.Y) > 1.5f) PostSide = -FMath::Sign(H.Pos.Y - Goal.Y);   // far post
		else PostSide = KY > Goal.Y ? -1.f : 1.f;
		const float DG = FVector2D::Distance(H.Pos, Goal);
		// quality: the strike's timing (B held about a third of a second is clean; tapped is weak, held to the end
		// is snatched), the shooter, the distance and angle, a defender at him, sprinting, and a little luck
		const float Tq = FMath::Clamp(1.f - FMath::Abs(H.Charge - 0.7f) / 0.45f, 0.f, 1.f);
		const float Sq = T01(H.Setup.Stats.Shooting);
		const float Dq = FMath::Clamp(1.f - (DG - 9.f) / 20.f, 0.f, 1.f);
		const float Aq = FMath::Clamp(1.f - (FMath::Abs(FMath::Atan2(FMath::Abs(H.Pos.Y - Goal.Y), FMath::Abs(Goal.X - H.Pos.X))) - 0.5f) / 0.6f, 0.f, 1.f);
		float Press = 0.f;
		for (const FPFPlayer& O : P)
			if (O.Team != H.Team && !O.bKeeper && !O.bSentOff) Press = FMath::Max(Press, FMath::Clamp(1.f - ((float)FVector2D::Distance(O.Pos, H.Pos) - 0.6f) / 1.6f, 0.f, 1.f));
		const float Q = FMath::Clamp(0.45f * Tq + 0.20f * Sq + 0.15f * Dq + 0.08f * Aq + 0.12f * Rng.Unit()
			- 0.25f * Press - (H.bSprint ? 0.08f : 0.f), 0.f, 1.f);
		const float Corner = Goal.Y + PostSide * (GoalHalf - 0.3f);
		float Y; const TCHAR* Grade;
		if (Q < 0.36f)
		{
			// scuffed: at the keeper, or (one in three) dragged wide of the post
			if (Rng.Unit() < 0.33f) { Y = Goal.Y + PostSide * (GoalHalf + Rng.Range(0.4f, 2.f)); Grade = TEXT("bad, wide"); }
			else { Y = FMath::Lerp(KY, Corner, Q * 0.8f); Grade = TEXT("bad, at the keeper"); }
		}
		else if (Q < 0.8f)
		{
			// good: toward the corner, the better the closer to it - the keeper has to dive and may or may not get there
			const float K = (Q - 0.36f) / 0.44f;
			Y = Goal.Y + PostSide * FMath::Lerp(GoalHalf - 2.1f, GoalHalf - 0.55f, K); Grade = TEXT("good");
		}
		else { Y = Corner; Grade = TEXT("amazing"); }
		const bool bNear = FMath::Abs(H.Pos.Y - Goal.Y) > 1.5f && PostSide == FMath::Sign(H.Pos.Y - Goal.Y);
		LastShotNote = FString::Printf(TEXT("%s post, %s (q %.2f)"), bNear ? TEXT("near") : TEXT("far"), Grade, Q);
		Aim = FVector2D(Goal.X, Y);
		PadShotQ = Q;
		if (Q >= 0.8f) H.Charge = FMath::Max(H.Charge, 0.92f);   // struck clean: full pace
		(void)Ad;
		if (DG > 40.f) { Aim = H.Pos + AimDir * 40.f; PadShotQ = -1.f; }
		const bool bChip = Pad.bChipMod && FVector2D::Distance(H.Pos, Goal) < 40.f;   // LB + B: chip
		if (bChip) Aim = Goal + FVector2D(0, FMath::Clamp(Aim.Y - Goal.Y, -GoalHalf + 0.8f, GoalHalf - 0.8f));
		if (bChip) PadShotQ = -1.f;
		StartClip(H, bChip ? TEXT("lob") : TEXT("shot"), bChip ? EPFKick::Chip : EPFKick::Shot); H.KickAim = Aim; H.KickPower = FMath::Max(0.45f, H.Charge); H.KickTarget = -1;
		if (!PadStrikeDefer(H)) { H.bEventFired = true; FireKick(H); }   // v0.18 strikesync: on the contact frame
		return;
	}
	const FVector2D Goal = GoalCentre(H.Team, true);
	const float DG = FVector2D::Distance(H.Pos, Goal);
	const int32 Ad = AttackDir(H.Team);
	const FPFPlayer* Kp = nullptr; for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != H.Team && !K.bSentOff) Kp = &K;
	const float KY = Kp ? (float)Kp->Pos.Y : (float)Goal.Y;
	const bool bChip = Pad.bChipMod && DG < 40.f;
	const uint8 Type = bChip ? PS_Chip : Pad.bFinesseMod ? PS_Finesse : H.Charge >= 0.98f ? PS_Power : PS_Basic;
	const int32 Hgt = Pad.Look.Y < -0.5f ? 1 : Pad.Look.Y > 0.5f ? -1 : 0;   // right stick up (screen y-): high; down: low
	// the spot (world y runs up the screen, across the goal mouth)
	int32 Zone = 2;
	if (!RawDir.IsZero())
	{
		const float Lat = RawDir.Y, Fwd = RawDir.X * Ad;
		if (FMath::Abs(Lat) >= 0.42f) Zone = Lat > 0.f ? 1 : -1;
		else if (Fwd > 0.6f) Zone = 0;
	}
	float PostSide;
	if (Zone == 1 || Zone == -1) PostSide = float(Zone);
	else if (FMath::Abs(H.Pos.Y - Goal.Y) > 1.5f) PostSide = -FMath::Sign(H.Pos.Y - Goal.Y);   // far post
	else PostSide = KY > Goal.Y ? -1.f : 1.f;
	float AimY = 0.f; if (Aim24()) AimY = AimY24(H, RawDir, Type == PS_Power ? 0.75f : Type == PS_Finesse ? 0.40f : Type == PS_Chip ? 0.9f : 0.5f, Zone, PostSide);   // v0.23.1: the stick's angle is the place on the line (PFAim24.cpp)
	// the strike: the bar's timing (about a third of a second is clean; the full bar is the power shot's own wind-up), the
	// finisher, distance and angle, a man at him, sprinting (not a power shot), a little luck; first time: his technique
	const float Sq = T01(H.Setup.Stats.Shooting);
	float Tq = Type == PS_Power ? 0.8f : FMath::Clamp(1.f - FMath::Abs(H.Charge - 0.7f) / 0.45f, 0.f, 1.f);
	if (bFirstTime) Tq = FMath::Max(Tq, 0.55f) * FMath::Lerp(0.8f, 1.f, T01(H.Setup.Stats.Control));   // timed onto the ball: never a mistimed tap
	const float Dq = FMath::Clamp(1.f - (DG - 9.f) / 20.f, 0.f, 1.f);
	const float Aq = FMath::Clamp(1.f - (FMath::Abs(FMath::Atan2(FMath::Abs(H.Pos.Y - Goal.Y), FMath::Abs(Goal.X - H.Pos.X))) - 0.5f) / 0.6f, 0.f, 1.f);
	float Press = 0.f;
	for (const FPFPlayer& O : P)
		if (O.Team != H.Team && !O.bKeeper && !O.bSentOff) Press = FMath::Max(Press, FMath::Clamp(1.f - ((float)FVector2D::Distance(O.Pos, H.Pos) - 0.6f) / 1.6f, 0.f, 1.f));
	const float Q = FMath::Clamp(0.36f * Tq + 0.32f * Sq + 0.12f * Dq + 0.06f * Aq + 0.12f * Rng.Unit() - 0.25f * Press - (H.bSprint && Type != PS_Power ? 0.06f : 0.f), 0.f, 1.f);
	// where it crosses the line: aimed inside the post (a power shot less fine, a finesse finer), off by his spread
	const float Inset = Type == PS_Power ? 0.75f : Type == PS_Finesse ? 0.40f : Type == PS_Chip ? 0.8f : 0.5f;
	const float Ty = Aim24() ? (float)Goal.Y + AimY : Zone == 0 ? Goal.Y + (KY >= Goal.Y ? -1.f : 1.f) * FMath::Min(1.2f, FMath::Abs(KY - Goal.Y) + 0.75f)
		: Goal.Y + PostSide * (GoalHalf - Inset);
	const float Sig = FMath::Lerp(0.85f, 0.16f, Sq) * (1.3f - 0.6f * Q) * (Type == PS_Power ? 1.5f : Type == PS_Finesse ? 0.75f : 1.f) * (1.f + 0.6f * Press);
	const float Y = Ty + FMath::Clamp(Rng.Gauss(), -2.5f, 2.5f) * Sig;
	// its height there: the bar (a fuller one rises), a power shot flat, a finesse at mid height, high / low from the stick
	float Z;
	if (Type == PS_Power) Z = FMath::Lerp(0.3f, 1.3f, Rng.Unit());
	else if (Type == PS_Finesse) Z = FMath::Lerp(0.5f, 1.4f, Rng.Unit());
	else Z = FMath::Lerp(0.25f, 1.3f, FMath::Clamp(H.Charge, 0.f, 1.f)) + Rng.Range(-0.15f, 0.3f);
	if (Hgt > 0) Z = FMath::Lerp(1.75f, 2.15f, Rng.Unit());
	else if (Hgt < 0) Z = 0.18f;
	Z = FMath::Max(0.12f, Z + FMath::Clamp(Rng.Gauss(), -2.5f, 2.5f) * FMath::Lerp(0.45f, 0.1f, Sq) * (Hgt > 0 ? 1.3f : 1.f) * (Type == PS_Power ? 1.4f : 1.f));
	const float Spd = Type == PS_Power ? FMath::Min(44.f, H.A.ShotPower * 1.12f) : Type == PS_Finesse ? FMath::Lerp(15.f, H.A.ShotPower * 0.82f, FMath::Clamp(H.Charge, 0.f, 1.f))
		: FMath::Lerp(17.f, H.A.ShotPower, FMath::Max(0.45f, H.Charge));
	const bool bOn = FMath::Abs(Y - Goal.Y) < GoalHalf - 0.11f && Z < GoalH - 0.11f;
	// the contest
	const float Kq = KeeperQ(H.Team);
	float Pf = 1.f, Pace = 0.5f;
	if (Kp)
	{
		const float Lat = FMath::Abs(Y - Kp->Pos.Y);
		Pf = FMath::Clamp((Lat - 0.4f) / FMath::Max(1.f, Kp->A.KeeperReach * 0.85f), 0.f, 1.2f) + (Z > 1.6f && Lat > 1.2f ? 0.12f : 0.f);
		const float Tk = FMath::Max(0.5f, (float)FVector2D::Distance(H.Pos, Kp->Pos)) / FMath::Max(8.f, Spd);
		Pace = FMath::Clamp((0.75f - Tk) / 0.55f, 0.f, 1.f);
		if (Type == PS_Chip) Pf = FMath::Clamp((FMath::Abs(Kp->Pos.X - Goal.X) - 2.f) / 5.f, 0.f, 1.2f);   // over a keeper off his line
	}
	float Beat = (PFGkSave::On() ? PFGkSave::BeatP(Sq, Kq, Pf, Pace, Q, DG, FMath::Atan2(FMath::Abs(H.Pos.Y - Goal.Y), FMath::Abs(Goal.X - H.Pos.X))) : ShotBeatP(Sq, Kq, Pf, Pace, Q, DG)) + (Type == PS_Finesse && Pf > 0.8f ? 0.06f : 0.f) + (Type == PS_Power ? 0.05f : 0.f);
	if (Kp && (Kp->Vel.Size() > 1.5f || Kp->Act != EPFAct::None)) Beat += 0.08f;   // caught moving (a cut-back, a rebound)
	Beat = FMath::Clamp(Beat, 0.03f, 0.88f);   // even a 95 against a 60 is saved now and then
	if (Aim24() && Kp) Beat = BeatChance24(H, *Kp, V2(Ball.Pos), SafeN(FVector2D(Goal.X, Y) - V2(Ball.Pos)), Spd, Z, Sq, Q, 0.05f + (Type == PS_Finesse ? 0.2f : 0.f) + (Type == PS_Power ? 0.15f : 0.f) + (Ball.Pos.Z > 0.45f ? 0.5f : bFirstTime ? -0.45f : 0.f));
	LastBeatP = bOn ? Beat : 0.f; LastShotZone = Zone;
	PadBeats = bOn && Rng.Unit() < Beat ? 1 : 0;
	static const TCHAR* TypeName[] = { TEXT("shot"), TEXT("power shot"), TEXT("finesse"), TEXT("chip") };
	const bool bNear = FMath::Abs(H.Pos.Y - Goal.Y) > 1.5f && PostSide == FMath::Sign(H.Pos.Y - Goal.Y);
	LastShotNote = FString::Printf(TEXT("%s%s %s%s, %s (q %.2f, beat %.0f%%)"), bFirstTime ? TEXT("first-time ") : TEXT(""), TypeName[Type],
		Zone == 0 ? TEXT("middle") : bNear ? TEXT("near post") : TEXT("far post"), Hgt > 0 ? TEXT(" high") : Hgt < 0 ? TEXT(" low") : TEXT(""), bOn ? TEXT("on target") : TEXT("off target"), Q, LastBeatP * 100.f);
	// lost the contest: he reads it - the ball goes within his dive (the side the stick picked, nearer him), so the rating
	// gap decides a clean chance, not a 60's short reach against a well-placed shot
	float Yf = Y;
	if (bOn && PadBeats == 0 && Kp && !Aim24()) { const float Rch = BallOn() && PFGkSave::On() ? SaveRoom(*Kp, FMath::Max(0.5f, (float)FVector2D::Distance(H.Pos, Kp->Pos)) / FMath::Max(8.f, Spd)) : (PFGkSave::On() ? PFGkSave::ReadReach() : 0.8f) * Kp->A.KeeperReach;   /* v0.18: nearer him (PFGkSave.cpp) */ if (FMath::Abs(Y - Kp->Pos.Y) > Rch) Yf = Kp->Pos.Y + FMath::Sign(Y - Kp->Pos.Y) * Rch; }
	FVector2D Aim(Goal.X, Yf);
	PadShotQ = Q; PadShotType = Type; PadShotZ = Type == PS_Chip ? -1.f : Z;
	if (Type == PS_Finesse)
	{
		// curled in: struck outside the spot, bending back toward the middle of the goal (it reaches the spot)
		const float Tl = FMath::Max(0.2f, DG / FMath::Max(8.f, Spd));
		const float Bend = 6.f, Off = Bend * Tl * Tl * 0.5f * FMath::Max(0.4f, 1.f - 0.3f * Tl);
		const float In = -PostSide;   // toward the middle
		PadShotCurl = In * Bend * Ad;  // + bends left of the line; left of +x is +y
		Aim.Y -= In * FMath::Min(Off, 2.5f);
	}
	if (DG > 40.f) { Aim = H.Pos + AimDir * 40.f; PadShotQ = -1.f; PadBeats = -1; PadShotZ = -1.f; PadShotCurl = 0.f; }
	if (bChip) { Aim = Goal + FVector2D(0, FMath::Clamp(Yf - Goal.Y, -GoalHalf + 0.8f, GoalHalf - 0.8f)); PadShotQ = -1.f; }
	H.Charge = Type == PS_Power ? 1.f : FMath::Max(0.45f, H.Charge);
	StartClip(H, bChip ? TEXT("lob") : TEXT("shot"), bChip ? EPFKick::Chip : EPFKick::Shot); H.KickAim = Aim; H.KickPower = H.Charge; H.KickTarget = -1;
	if (!PadStrikeDefer(H)) { H.bEventFired = true; FireKick(H); }   // v0.18 strikesync: on the contact frame
	UE_LOG(LogPF, Verbose, TEXT("PFSHOT %s"), *LastShotNote);
}

int32 FPFMatch::BestPassTarget(const FPFPlayer& From, FVector2D Dir, bool bThrough) const
{
	// v0.8 (owner: passing should feel "predetermined, assisted"): A always finds a team-mate. First the stick's cone
	// (about +-70 degrees); if nobody is there, the widest sensible cone (not straight back); then the nearest man.
	// v0.9.2: a through ball goes to the man on a called run (LB) first
	if (bThrough) for (const FPFPlayer& Pl : P) if (Pl.Team == From.Team && Pl.Index != From.Index && Pl.RunT > 0.f && !Pl.bSentOff) return Pl.Index;
	if (From.Index == Human && !Setup.bWatchOnly) { FVector2D Sp; const int32 T = PadPassTarget(From, Dir, 0.25f, Sp); if (T >= 0) return T; }   // v0.9.8: true aim (lobs, throws, restarts: a medium-length pick)
	const int32 B = BestPassTargetCone(From, Dir, bThrough, 0.35f);
	if (B >= 0 || bThrough || From.Index != Human || Setup.bWatchOnly) return B;   // the AI's choice (pass or carry it) is its own
	const int32 W = BestPassTargetCone(From, Dir, false, -0.35f);
	if (W >= 0) return W;
	int32 Near = -1; float ND = 1e9;
	for (const FPFPlayer& Pl : P)
		if (Pl.Team == From.Team && Pl.Index != From.Index && !Pl.bSentOff && !Pl.bKeeper)
		{ const float D = FVector2D::DistSquared(Pl.Pos, From.Pos); if (D > 9.f && D < ND) { ND = D; Near = Pl.Index; } }
	return Near;
}

int32 FPFMatch::PadPassTarget(const FPFPlayer& From, FVector2D Aim, float Held, FVector2D& OutSpace) const
{
	// v0.9.8 true-direction passing (owner: "a lot of times where I'm aiming, it's not going to the guy I want ...
	// wherever I'm aiming is where it actually passes"). v0.9.3's cosine score was flat near the stick, so an open man
	// 25-35 deg off beat the man aimed at. Now: the angle on screen (what the player sees) against the stick's raw angle,
	// linear in degrees: -2 a degree, -1 a metre off the bar's distance, -12 for an opponent in the lane, -25 the keeper.
	// A 22.5 deg cone, then 40 deg; nobody: into space along the stick. A tap wants the nearest man that way.
	Aim = SafeN(Aim, From.Facing);
	const FVector2D ScrAim = SafeN(Proj.DirToScreen(Aim), FVector2D(1, 0));
	const bool bTap = Held < PassTapT;
	if (bTap) { const int32 Tp = TapPassTarget(From, Aim, OutSpace); if (Tp != -2) return Tp; }   // v0.18 tappass: the near man the stick points at (PFBallPlay.cpp)
	const int32 Ad = AttackDir(From.Team);
	const float OffLine = FMath::Max(SecondLastX(1 - From.Team, Ad), (float)Ball.Pos.X * Ad);
	float Dwant = PassDistFor(Held);
	static const float Cones[] = { 30.f, 60.f, 95.f };   // v0.11.3 play test: 63% of lost pad passes went into space with nobody in 60 deg
	for (const float Cone : Cones)
	{
		struct FC { int32 I; float Ang, D; };
		TArray<FC, TInlineAllocator<11>> Cs;
		for (const FPFPlayer& Pl : P)
		{
			if (Pl.Team != From.Team || Pl.Index == From.Index || Pl.bSentOff) continue;
			const FVector2D To = Pl.Pos - From.Pos; const float D = To.Size();
			if (D < 3.f || D > 55.f) continue;
			const float Ang = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((float)FVector2D::DotProduct(SafeN(Proj.DirToScreen(To)), ScrAim), -1.f, 1.f)));
			if (Ang > Cone) continue;
			if (Cone > 90.f && D > 25.f) continue;   // the wide cone only finds a man close by
			if (Pl.Pos.X * Ad > 0.f && Pl.Pos.X * Ad > OffLine + 0.25f) continue;   // offside: the flag would go up
			Cs.Add({ Pl.Index, Ang, D });
		}
		if (!Cs.Num()) continue;
		if (bTap) { Dwant = 1e9f; for (const FC& c : Cs) if (!P[c.I].bKeeper) Dwant = FMath::Min(Dwant, c.D); if (Dwant > 1e8f) Dwant = Cs[0].D; }
		int32 Best = -1; float BS = -1e9f;
		for (const FC& c : Cs)
		{
			const FPFPlayer& Pl = P[c.I];
			const FVector2D To = Pl.Pos - From.Pos;
			bool bShut = false;
			for (const FPFPlayer& O : P)
			{
				if (O.Team == From.Team || O.bSentOff) continue;
				const float Tt = FVector2D::DotProduct(O.Pos - From.Pos, To) / (c.D * c.D);
				if (Tt > 0.08f && Tt < 0.95f && FVector2D::Distance(O.Pos, From.Pos + To * Tt) < 1.0f) { bShut = true; break; }
			}
			const float S = -2.f * c.Ang - FMath::Abs(c.D - Dwant) - (bShut ? 6.f : 0.f) - (Pl.bKeeper ? 25.f : 0.f);
			if (S > BS) { BS = S; Best = c.I; }
		}
		OutSpace = P[Best].Pos;
		return Best;
	}
	FVector2D Sp = V2(Ball.Pos) + Aim * (bTap ? 10.f : Dwant);
	Sp.X = FMath::Clamp(Sp.X, -HalfLen + 1.f, HalfLen - 1.f); Sp.Y = FMath::Clamp(Sp.Y, -HalfWid + 1.f, HalfWid - 1.f);
	OutSpace = Sp;
	return -1;
}

int32 FPFMatch::PadCrossPick(const FPFPlayer& From, FVector2D Aim, float Held, FVector2D& OutPt) const
{
	// v0.10 cross bar: team-mates within 25 deg of the aim line on screen, 6-50 m away, onside. A tap wants the nearest,
	// the bar the man that far along the line (full: the farthest); one with a marker on him counts against. Nobody that
	// way: the ball lands 10-45 m along the line (in the box, not past the far post).
	Aim = SafeN(Aim, From.Facing);
	const FVector2D ScrAim = SafeN(Proj.DirToScreen(Aim), FVector2D(1, 0));
	const int32 Ad = AttackDir(From.Team);
	const float OffLine = FMath::Max(SecondLastX(1 - From.Team, Ad), (float)Ball.Pos.X * Ad);
	const float C = CrossChargeFor(Held);
	const bool bTap = Held < PassTapT;
	struct FC { int32 I; float Ang, D; };
	TArray<FC, TInlineAllocator<11>> Cs;
	float Dmin = 1e9f, Dmax = 0.f;
	for (const FPFPlayer& Q : P)
	{
		if (Q.Team != From.Team || Q.Index == From.Index || Q.bSentOff || Q.bKeeper) continue;
		const FVector2D To = Q.Pos - From.Pos; const float D = To.Size();
		if (D < 6.f || D > 50.f) continue;
		const float Ang = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((float)FVector2D::DotProduct(SafeN(Proj.DirToScreen(To)), ScrAim), -1.f, 1.f)));
		if (Ang > 25.f) continue;
		if (Q.Pos.X * Ad > 0.f && Q.Pos.X * Ad > OffLine + 0.25f) continue;
		Cs.Add({ Q.Index, Ang, D }); Dmin = FMath::Min(Dmin, D); Dmax = FMath::Max(Dmax, D);
	}
	if (!Cs.Num())
	{
		FVector2D Pt = From.Pos + Aim * (bTap ? 12.f : 10.f + 35.f * C);
		const float GoalLine = HalfLen - 5.f;
		if (Pt.X * Ad > GoalLine) Pt = From.Pos + Aim * FMath::Max(4.f, (GoalLine - From.Pos.X * Ad) / FMath::Max(0.2f, (float)(Aim.X * Ad)));
		Pt.X = FMath::Clamp(Pt.X, -HalfLen + 1.f, HalfLen - 1.f); Pt.Y = FMath::Clamp(Pt.Y, -HalfWid + 1.f, HalfWid - 1.f);
		OutPt = Pt;
		return -1;
	}
	const float Dwant = bTap ? Dmin : FMath::Lerp(Dmin, Dmax, C);
	int32 Best = -1; float BS = -1e9f;
	for (const FC& c : Cs)
	{
		float Mk = 9.f;
		for (const FPFPlayer& O : P) if (O.Team != From.Team && !O.bSentOff) Mk = FMath::Min(Mk, (float)FVector2D::Distance(O.Pos, P[c.I].Pos));
		const float S = -FMath::Abs(c.D - Dwant) - 0.12f * c.Ang - (Mk < 1.5f ? 5.f : 0.f);   // (the bar's distance matters most: the cone already holds the aim)
		if (S > BS) { BS = S; Best = c.I; }
	}
	// led: where he will be when it gets there (a tap is quick, a hanging ball takes up to two seconds)
	const FPFPlayer& R = P[Best];
	const float Tf = bTap ? 0.7f : 0.9f + 1.0f * C;
	OutPt = R.Pos + R.Vel * Tf * 0.7f;
	return Best;
}

void FPFMatch::SetCross(FPFPlayer& Pl, FVector2D Target, float C, bool bTap)
{
	Pl.KickAim = Target;
	const float D = FVector2D::Distance(Target, Pl.Pos);
	const bool bBox = FVector2D::Distance(Target, GoalCentre(Pl.Team, true)) < 20.f;
	if (bTap) { Pl.CrossPeak = FMath::Clamp(1.2f + D * 0.02f, 1.3f, 1.9f); Pl.CrossZa = 0.5f; return; }   // low and whipped, to his feet
	Pl.CrossPeak = FMath::Lerp(2.4f, 7.f, C);          // head height for the middle of the bar, high and hanging when full
	Pl.CrossZa = bBox ? 1.75f : 0.9f;                  // a header in the box; a switch comes down to his chest
	{ FVector2D Tg = Target; CrossShape(Pl, Tg, Pl.CrossPeak); Pl.KickAim = Tg; }   // v0.18 crossdirect: lower, quicker, between the six-yard box and the spot
}

int32 FPFMatch::PadThroughPick(const FPFPlayer& From, FVector2D Aim, float Held, bool bLoftOnly, FVector2D& OutPt, float& OutT) const
{
	// v0.9.8 through balls (owner: "study through balls in soccer and exactly how that works in real life"). In real
	// football the pass goes into the space ahead of the runner - through a gap or over a high line - timed with his run
	// (he sets off as the passer shapes to play it, onside) and weighted so it slows into his stride and he meets it
	// before a defender or the keeper. Here: the ball goes along the stick (4-8 deg of help at most, paid for), the bar
	// says how far ahead of the runner (5-24 m), and the runner is whichever team-mate that line serves best (the race
	// below: every defender's read-turn-sprint and the keeper within 22 m of goal against the runner's sprint).
	// Straight run, diagonal pass is worth a little; a ball straight over his shoulder costs a little.
	Aim = SafeN(Aim, From.Facing);
	const FVector2D ScrAim = SafeN(Proj.DirToScreen(Aim), FVector2D(1, 0));
	const FVector2D BallP = V2(Ball.Pos);
	const int32 Ad = AttackDir(From.Team);
	const float Lead = ThroughLeadFor(Held);
	const float OffLine = FMath::Max(SecondLastX(1 - From.Team, Ad), BallP.X * Ad);
	auto ScrAng = [&](FVector2D W) { return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((float)FVector2D::DotProduct(SafeN(Proj.DirToScreen(W)), ScrAim), -1.f, 1.f))); };
	auto Inside = [](FVector2D Q) { Q.X = FMath::Clamp(Q.X, -HalfLen + 3.f, HalfLen - 3.f); Q.Y = FMath::Clamp(Q.Y, -HalfWid + 1.5f, HalfWid - 1.5f); return Q; };
	struct FC { int32 I; float Ang; };
	TArray<FC, TInlineAllocator<11>> Cs;
	for (const FPFPlayer& Q : P)
	{
		if (Q.Team != From.Team || Q.Index == From.Index || Q.bSentOff || Q.bKeeper) continue;
		const FVector2D To = Q.Pos - BallP; const float D = To.Size();
		if (D < 3.f || D > 50.f) continue;
		if (Q.Pos.X * Ad > 0.f && Q.Pos.X * Ad > OffLine + 0.25f) continue;   // offside now
		if (FVector2D::DotProduct(To, Aim) < 1.f) continue;                   // behind the ball's line
		const float Ang = ScrAng(To);
		if (Ang > 45.f) continue;
		Cs.Add({ Q.Index, Ang });
	}
	Cs.Sort([](const FC& A, const FC& B) { return A.Ang < B.Ang; });
	if (Cs.Num() > 4) Cs.SetNum(4);
	int32 Best = -1; float BestS = -1e9f;
	DbgMaxM = -99.f;
	bRaceShape = true; ON_SCOPE_EXIT { bRaceShape = false; };
	int32 BestL = -1; float BestLS = -1e9f, BestLT = 0.f, BestLM = -9.f; FVector2D BestLPt = FVector2D::ZeroVector; bool bGroundOpen = false;
	OutPt = Inside(BallP + Aim * (12.f + Lead)); OutT = 0.f;
	// (ISS study: the space within 30 deg of the stick, -0.5 a degree: on the stick when it's on, the nearest open space when not)
	static const float Angs[] = { 0.f, -4.f, 4.f, -8.f, 8.f, -13.f, 13.f, -19.f, 19.f, -25.f, 25.f };
	// the bar's lead is what he prefers; a lead nearer or further wins when that is what gets him there first, in stride
	static const float Leads[] = { 5.f, 8.f, 11.f, 14.f, 18.f, 22.f, 26.f };
	// v0.25.1 fast25: the races are run side by side first (each only reads the match), and judged below in the order they always were
	struct FRace { FVector2D Pt; float M = 0.f, Tr = 0.f, Tf = 0.f, Wait = 0.f; int32 I = -1; bool bLoft = false, bOk = false; };
	TArray<FRace> Races; const bool bFast = Fast25(); int32 Nr = 0;
	if (bFast)
	{
		const PFFrame25::FLoad Note(TEXT("work"), TEXT("through ball"));
		Races.Reserve(616);
		for (const FC& c : Cs) for (const float Ag : Angs)
		{
			const FVector2D Dir = SafeN(Rot(Aim, Ag)); const float S0 = FVector2D::DotProduct(P[c.I].Pos - BallP, Dir);
			for (const float Ld : Leads)
			{
				const FVector2D Pt = Inside(BallP + Dir * FMath::Max(6.f, S0 + Ld)); if ((Pt - P[c.I].Pos).Size() > 32.f) continue;
				for (int32 Loft = bLoftOnly ? 1 : 0; Loft < 2; ++Loft) { FRace& N = Races.AddDefaulted_GetRef(); N.Pt = Pt; N.I = c.I; N.bLoft = Loft != 0; }
			}
		}
		ParallelFor(TEXT("PFThrough"), Races.Num(), 8, [&](int32 k) { FRace& N = Races[k]; N.bOk = ThroughRace(P[N.I], BallP, N.Pt, N.bLoft, N.M, N.Tr, N.Tf, &N.Wait); });
	}
	for (const FC& c : Cs)
	{
		const FPFPlayer& R = P[c.I];
		for (const float Ag : Angs)
		{
			const FVector2D Dir = SafeN(Rot(Aim, Ag));
			const float S0 = FVector2D::DotProduct(R.Pos - BallP, Dir);
			for (const float Ld : Leads)
			{
				const FVector2D Pt = Inside(BallP + Dir * FMath::Max(6.f, S0 + Ld));
				const FVector2D Run = Pt - R.Pos;
				if (Run.Size() > 32.f) continue;
				for (int32 Loft = bLoftOnly ? 1 : 0; Loft < 2; ++Loft)
				{
					float M = 0.f, Tr = 0.f, Tf = 0.f, Wait = 0.f;
					if (bFast) { const FRace& N = Races[Nr++]; if (!N.bOk) continue; M = N.M; Tr = N.Tr; Tf = N.Tf; Wait = N.Wait; }
					else if (!ThroughRace(R, BallP, Pt, Loft != 0, M, Tr, Tf, &Wait)) continue;
					const float Cut = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((float)FVector2D::DotProduct(SafeN(Run), Dir), -1.f, 1.f)));
					const float Lat = FMath::Abs(FVector2D::CrossProduct(Dir, R.Pos - BallP));   // how far he is off the ball's line
					const float Sc = (M >= 0.3f ? 100.f : M * 25.f) + FMath::Min((float)Run.Size(), 20.f) * 0.3f
						- FMath::Abs(Ag) * 0.5f - FMath::Abs(Ld - Lead) * 0.6f - c.Ang * 0.3f - Lat * 1.5f
						+ (Cut >= 20.f && Cut <= 50.f ? 8.f : Cut < 10.f ? -4.f : 0.f)
						+ (FVector2D::DotProduct(Run, FVector2D(Ad, 0)) > 2.f ? 5.f : 0.f)
						+ (R.RunT > 0.f ? 20.f : (R.AtkRun == AR_Behind || R.AtkRun == AR_Channel) ? 10.f : 0.f) - Wait * 15.f;   // a ball he has to wait for breaks his stride (v0.10: a man already on a run in behind is preferred)
					// lofted over the top only when the ground lane is shut (real football: along the floor when you can)
					if (Loft) { if (Sc > BestLS) { BestLS = Sc; BestL = c.I; BestLPt = Pt; BestLT = -Tf; BestLM = M; } continue; }
					if (M >= 0.3f) bGroundOpen = true;
					DbgMaxM = FMath::Max(DbgMaxM, M);
					if (Sc > BestS) { BestS = Sc; Best = c.I; OutPt = Pt; OutT = Tr; DbgThroughMargin = M; DbgThroughRun = Tr; }
				}
			}
		}
	}
	if (BestL >= 0 && (bLoftOnly || (!bGroundOpen && BestLM >= 0.3f && BestLS > BestS)))
	{
		Best = BestL; OutPt = BestLPt; OutT = BestLT;
	}
	if (Best < 0)
	{
		// nobody that way: into the space along the stick, for whoever gets there first
		float BT = 1e9f;
		for (const FPFPlayer& Q : P)
		{
			if (Q.Team != From.Team || Q.Index == From.Index || Q.bSentOff || Q.bKeeper) continue;
			const float T = FVector2D::Distance(Q.Pos, OutPt) / FMath::Max(1.f, RunnerSpeed(Q, true));
			if (T < BT && T < 4.f) { BT = T; Best = Q.Index; }
		}
		OutT = Best >= 0 ? BT + 0.3f : 0.f;
	}
	return Best;
}

int32 FPFMatch::BestPassTargetCone(const FPFPlayer& From, FVector2D Dir, bool bThrough, float MinCos) const
{
	Dir = SafeN(Dir, From.Facing);
	int32 Best = -1; float BestScore = -1e9;
	for (const FPFPlayer& Pl : P)
	{
		if (Pl.Team != From.Team || Pl.Index == From.Index || Pl.bSentOff) continue;
		const FVector2D To = Pl.Pos - From.Pos;
		const float D = To.Size();
		if (D < 4.f || D > 55.f) continue;
		float Cos = FVector2D::DotProduct(To / D, Dir);
		// v0.9.3 (owner: "when I try to pass forward, he doesn't pass forward ... true to our controller aim"): for the
		// pad's passer the angle is measured on screen, as the stick sees it, and it outweighs everything else
		const bool bPadAim = From.Index == Human && !Setup.bWatchOnly;
		if (bPadAim) Cos = FVector2D::DotProduct(SafeN(Proj.DirToScreen(To)), SafeN(Proj.DirToScreen(Dir)));
		if (Cos < MinCos) continue;
		// open = nearest opponent to the lane
		float Open = 99;
		for (const FPFPlayer& O : P)
			if (O.Team != From.Team)
			{
				const FVector2D R = O.Pos - From.Pos;
				const float Tt = FMath::Clamp(FVector2D::DotProduct(R, To) / (D * D), 0.f, 1.f);
				Open = FMath::Min(Open, (float)FVector2D::Distance(O.Pos, From.Pos + To * Tt));
			}
		const float Forward = To.X * AttackDir(From.Team);
		// a team-mate in an offside position is not an option (the flag would go up)
		const int32 Ad = AttackDir(From.Team);
		const bool bOff = Pl.Pos.X * Ad > 0.f && Pl.Pos.X * Ad > FMath::Max(SecondLastX(1 - From.Team, Ad), Ball.Pos.X * Ad) + 0.25f;
		// v0.9.3 balance: the AI wants a clearer lane (68% of its passes were completed; real football ~80%), the
		// better the passer the clearer he reads it
		// v0.9.4: a longer ball needs a wider lane (the opponent has longer to step across), more so for a poor passer
		const float NeedOpen = bPadAim ? 1.5f : 1.5f + 0.02f * D + 0.4f * (1.f - T01(From.Setup.Stats.Passing));
		const float S = Cos * (bPadAim ? 140.f : 30.f) - D * (bPadAim ? 0.2f : 0.35f) + FMath::Min(Open, 6.f) * 3.f - (Open < NeedOpen ? 35.f : 0.f) + (bThrough ? Forward * 0.4f : Forward * 0.1f) - (Pl.bKeeper ? 25.f : 0.f) - (bOff ? 60.f * (0.35f + 0.6f * T01(From.Setup.Stats.Passing)) : 0.f);
		if (S > BestScore) { BestScore = S; Best = Pl.Index; }
	}
	return Best;
}

// ------------------------------------------------------------------------------------------------ AI
// ------------------------------------------------------------------------------------------------ v0.10 attacking play
// (owner: "Nobody's making runs. Nobody's really moving up the field. My left mid and right mid should be moving up the
// field as my center mids have the ball ... the strikers need to be getting into attacking formations. Players need to be
// making runs, in and behind the defensive lines"). The side on the ball moves up as a block round the ball and their back
// line (AttackSpot), wide men hold the touchlines, the strikers split on the last defender's shoulder, and timed runs
// (PlanRuns) go in behind, into the channels, outside the wide man, past a lay-off, or on after a pass. The carrier
// plays a runner in when he wins the race (CarrierAI), else keeps it or recycles it.
// A/B (simtest): -pfoldattack = all of it off (the v0.9.9 attack); -pfab=N turns one piece off: 11 runner passes, 12 AI
// crosses, 13 recycling, 14 pass and go, 15 third man, 16 the shape (AttackSpot), 18 driving into space, 19 defensive
// jobs during our own pass, 20 runner passes only to runs in behind / overlaps, 21 third man + pass and go, 22 every
// CarrierAI change, 23 the runs (PlanRuns), 25 the v0.10 shot willingness, 26 the "free man ahead" pass rule, 28 the
// v0.9.9 pass frequency, 29 the shut-lane rule, 30 the edge-of-the-box wait, 31 the support men
FPFMatch::EAtkKind FPFMatch::AtkKindOf(const FPFPlayer& Pl) const
{
	if (Pl.bKeeper) return AK_GK;
	static const EAtkKind K[] = { AK_GK, AK_CB, AK_FB, AK_WB, AK_DM, AK_CM, AK_WM, AK_AM, AK_WF, AK_ST };
	return K[PFTactics::PlaceOf(Pl.Setup.Role, Pl.Setup.Slot)];
}

bool FPFMatch::OurPassInFlight(int32 Team) const
{
	return Ball.Owner < 0 && Ball.LastTeam == Team && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].Team == Team && P[Ball.LastTouch].KickTarget >= 0
		&& (Ball.LastKind == int32(EPFKick::Pass) || Ball.LastKind == int32(EPFKick::Through) || Ball.LastKind == int32(EPFKick::Lob)) && Ball.Vel.SizeSquared() > 4.f;
}

FVector2D FPFMatch::AttackSpot(const FPFPlayer& Pl, float& OutUrgency) const
{
	const int32 D = AttackDir(Pl.Team);
	const float BallRel = Ball.Pos.X * D;
	const float Line = FMath::Min(SecondLastX(1 - Pl.Team, D), HalfLen - 4.f);
	const int32 Cr = Ball.Owner >= 0 ? Ball.Owner : Ball.LastTouch;
	const EAtkKind CK = P.IsValidIndex(Cr) ? AtkKindOf(P[Cr]) : AK_CM;
	const EAtkKind K = AtkKindOf(Pl);
	const float S = (Pl.Setup.Slot.Y >= 0.f ? 1.f : -1.f) * D;     // his side (world y)
	const float BY = Ball.Pos.Y;
	const float BS = FMath::Abs(BY) > 3.f ? FMath::Sign(BY) : S;   // the ball's side
	const bool bBallSide = S == BS;
	int32 NST = 0, NCM = 0; bool bDM = false; int32 OtherST = -1;
	for (const FPFPlayer& Q : P)
	{
		if (Q.Team != Pl.Team || Q.bSentOff) continue;
		const EAtkKind QK = AtkKindOf(Q);
		if (QK == AK_ST) { NST++; if (Q.Index != Pl.Index) OtherST = Q.Index; }
		else if (QK == AK_CM) NCM++;
		else if (QK == AK_DM) bDM = true;
	}
	OutUrgency = 0.7f;
	// a cross is on (the ball wide in the last 28 m): the box is attacked - near post, far post, the spot, the back of the box
	const bool bCrossOn = AttackOn() ? BallRel > HalfLen - 32.f && FMath::Abs(BY) > 16.f : BallRel > HalfLen - 28.f && FMath::Abs(BY) > 19.f;
	// v0.19.2 (first advisor: "the attack does not fill the box"): the ball in their last third: the strikers and the far
	// wide man go in, one midfielder stands on the edge, the rest behind him for the second ball
	const bool bThird = AttackOn() && !bCrossOn && BallRel > HalfLen - 33.f;
	float X = 0.f, Y = 0.f;
	switch (K)
	{
	case AK_CB:
	{
		X = BrainOn() ? FMath::Clamp(BallRel - 19.f + 3.f * FPFTactics::K(TacOf(Pl.Team).Line), -38.f, AttackOn() ? 3.f : 6.f) : FMath::Clamp(BallRel - 22.f, -40.f, 8.f);
		// v0.19: three at the back spread when they have it, one told to stay stays, the spare man is behind them, one told to
		// bring it out gives an angle beside the ball
		const bool bMid = FMath::Abs(Pl.Setup.Slot.Y) < 0.1f;
		Y = (bMid ? 0.f : S * (FMath::Abs(Pl.Setup.Slot.Y) > 0.4f ? 14.f : 9.f)) + BY * 0.25f;
		if (Pl.Setup.Orders.Att == 0) X -= 4.f; if (Pl.Setup.Orders.Def == 3) X -= 3.f;
		if (Pl.Setup.Orders.Att == 2 && bBallSide && BallRel > -20.f) X += 9.f;
		break;
	}
	case AK_WB:
	{
		// the whole side is his: level with the ball on its side, not far behind on the other
		const float Go = Pl.Setup.Orders.Att >= 2 ? 5.f : Pl.Setup.Orders.Att == 0 ? -9.f : 0.f;
		X = FMath::Clamp((bBallSide ? (BallRel < 10.f ? BallRel + 7.f : BallRel + 2.f) : BallRel - 2.f) + Go, -28.f, Line - 2.f); Y = S * 30.f;
		if (bCrossOn && !bBallSide && Pl.Setup.Orders.Att != 0) { X = HalfLen - 14.f; Y = -BS * 13.f; OutUrgency = 0.9f; }
		break;
	}
	case AK_AM:
	{
		// between their lines, on the ball's side of the middle, facing goal
		if (bCrossOn) { X = HalfLen - 12.f; Y = BS * 1.f; OutUrgency = 0.9f; break; }
		const int32 Or = Pl.Setup.Orders.Att;
		X = FMath::Min(Line - (Or == 2 ? 4.f : 8.f), Or == 0 ? BallRel + 5.f : FMath::Max(BallRel + 11.f, -14.f)); Y = BY * 0.45f; break;
	}
	case AK_FB:
		if (BrainOn())
		{
			// v0.19: the near one offers outside the ball, the far one tucks in with the centre-backs unless the ball is coming
			// across; a man told to stay is never beyond the ball, one told to go is always past it
			const float Go = Pl.Setup.Role == EPFRole::DEF && Pl.Setup.Orders.Att >= 2 ? 5.f : Pl.Setup.Orders.Att == 0 ? -7.f : 0.f;
			X = bBallSide ? (BallRel < 0.f ? BallRel + 4.f : BallRel < 22.f ? BallRel + 1.f : BallRel - 3.f) : BallRel - 11.f;
			X = FMath::Clamp(X + (bBallSide ? Go : Go * 0.6f) + 2.f * FPFTactics::K(TacOf(Pl.Team).Bodies), -33.f, Line - 2.f);
			Y = S * (bBallSide ? 30.f : 22.f); break;
		}
		X = (bBallSide && BallRel < 0.f) ? BallRel - 2.f : BallRel - 10.f;
		X = FMath::Clamp(X, -36.f, Line - 6.f); Y = S * (bBallSide ? 30.f : 26.f); break;
	case AK_DM:
	{
		const float Pair = FMath::Abs(Pl.Setup.Slot.Y) > 0.15f ? S * 8.f : 0.f;   // v0.19: two of them sit side by side
		X = FMath::Clamp(BallRel - 9.f + (Pl.Setup.Orders.Att == 0 ? -4.f : Pl.Setup.Orders.Att == 2 ? 8.f : 0.f), -32.f, Line - 12.f); Y = Pair + BY * (Pair != 0.f ? 0.4f : 0.5f); break;
	}
	case AK_CM:
	{
		// a 4-4-2's pair: the ball-side one steps up to support, the other holds behind the ball (the way back)
		bool bSupport = bBallSide || NCM < 2 || bDM;
		if (P.IsValidIndex(Cr) && Cr != Pl.Index && P[Cr].Team == Pl.Team && AtkKindOf(P[Cr]) == AK_CM) bSupport = false;
		if (Pl.Setup.Orders.Att == 0) bSupport = false;   // v0.19: told to stay behind the ball / to get in the box
		else if (Pl.Setup.Orders.Att == 2) bSupport = true;
		if (bCrossOn && bSupport) { X = HalfLen - 11.f; Y = 0.f; OutUrgency = 0.9f; break; }
		if (bThird && bSupport) { X = FMath::Max(BallRel + 1.f, HalfLen - 19.f); Y = -BS * 3.f; OutUrgency = 0.9f; break; }   // the edge of the box
		if (AttackOn() && (bCrossOn || bThird)) { X = HalfLen - 25.f; Y = BS * 6.f; OutUrgency = 0.85f; break; }              // the second ball
		X = bSupport ? FMath::Min(FMath::Max(BallRel + 4.f, -24.f), Line - 8.f) : FMath::Max(BallRel - 5.f, -30.f);   // (the keeper or a centre-back has it: they show in front of the box, not in it)
		Y = S * (bSupport ? 10.f : 7.f) + BY * 0.35f; break;
	}
	case AK_WM: case AK_WF:
	{
		// up the touchline as the centre of the side has it; level-ish while the back line builds
		const bool bBuild = CK == AK_CB || CK == AK_FB || CK == AK_GK;
		X = bBuild ? FMath::Max(BallRel + (bBallSide ? 6.f : 2.f), K == AK_WF ? -10.f : -20.f) : FMath::Max(BallRel + 8.f, Line - (K == AK_WF ? 1.5f : 5.f));
		X = FMath::Min(X, Line - 1.f);
		Y = S * (K == AK_WF ? (bBallSide ? 25.f : 27.f) : (bBallSide ? 28.f : 31.f));
		if (bCrossOn && !bBallSide)
		{
			OutUrgency = 0.9f;
			if (K == AK_WF && NST < 2) { X = HalfLen - 6.f; Y = -BS * 6.7f; } else { X = HalfLen - 15.f; Y = -BS * 12.f; }
		}
		// v0.19.2: the ball to one side of the middle in the last third: the far man comes in to the back post
		else if (bThird && !bBallSide && FMath::Abs(BY) > 6.f && Pl.Setup.Orders.Att != 0 && Pl.Setup.Orders.Att != 3) { X = FMath::Min(Line - 0.5f, HalfLen - 10.f); Y = -BS * 11.f; OutUrgency = 0.9f; }
		// v0.19: inside him for the full-back to go round / chalk on his boots / no further than the ball
		else if (Pl.Setup.Orders.Att == 2 && BallRel > -5.f) Y = S * (bBallSide ? 15.f : 12.f);
		else if (Pl.Setup.Orders.Att == 3) Y = S * 32.f;
		else if (Pl.Setup.Orders.Att == 0) X = FMath::Min(X, BallRel + 2.f);
		break;
	}
	case AK_ST:
	{
		// the pair split on the last defender's shoulder: the near one inside the ball-side centre-back, the far one
		// between the far centre-back and full-back, 12 m apart
		const bool bNear = OtherST < 0 || (FMath::Abs(BY) > 3.f ? bBallSide : Pl.Index < OtherST);
		X = FMath::Max(FMath::Clamp(Line - 1.f, BallRel - 5.f, BallRel + 35.f), -6.f);
		// v0.19: COME SHORT drops off the shoulder, GET IN BEHIND never leaves it, HOLD IT UP stands with his back to one man
		const int32 Or = Pl.Setup.Orders.Att;
		if (Or == 0) X = FMath::Max(FMath::Min(X, Line - 8.f), FMath::Min(BallRel + 12.f, Line - 8.f)); else if (Or == 3) X = FMath::Max(FMath::Min(X, Line - 3.5f), -6.f); else if (Or == 2) X = FMath::Max(FMath::Clamp(Line - 0.6f, BallRel - 5.f, BallRel + 42.f), -4.f);
		if (OtherST < 0) Y = BY * 0.3f;
		else if (FMath::Abs(BY) <= 3.f) Y = S * 6.f;
		else Y = (bNear ? BS * 4.f : -BS * 8.f) + BY * 0.2f;
		if (bCrossOn) { OutUrgency = 0.9f; if (bNear) { X = HalfLen - 5.f; Y = BS * 2.f; } else { X = HalfLen - 6.f; Y = -BS * 6.7f; } }
		break;
	}
	default: X = -50.f; Y = 0.f; break;
	}
	// until the ball is wide for a cross they wait on the edge of the box, not in it (a man dribbling at goal needs the
	// room; their markers come in with them) - a run takes them in
	if (!bCrossOn && !PFAB(30) && K != AK_GK) X = FMath::Min(X, FMath::Max(HalfLen - (bThird && (K == AK_ST || K == AK_WF || K == AK_WM) ? 10.f : 17.f), BallRel - 2.f));
	// v0.19 WIDTH: how far apart they stand with the ball (not in front of goal)
	if (BrainOn() && !bCrossOn && K != AK_GK) Y *= 1.f + 0.16f * FPFTactics::K(TacOf(Pl.Team).Width);
	X = FMath::Clamp(X, -46.f, HalfLen - 5.f);
	Y = FMath::Clamp(Y, -HalfWid + 2.f, HalfWid - 2.f);
	return FVector2D(X * D, Y);
}

int32 FPFMatch::AtkRunCount(int32 Team) const
{
	int32 N = 0;
	for (const FPFPlayer& Q : P) if (Q.Team == Team && Q.AtkRun != AR_None && Q.AtkRun != AR_Short) N++;
	return N;
}

void FPFMatch::StartAtkRun(FPFPlayer& Pl, uint8 Kind, FVector2D To, float T)
{
	Pl.AtkRun = Kind; Pl.AtkRunT = T; Pl.AtkRunAge = 0.f; Pl.bSettled = false;
	Pl.AtkRunTo = FVector2D(FMath::Clamp(To.X, -HalfLen + 4.f, HalfLen - 5.f), FMath::Clamp(To.Y, -HalfWid + 2.5f, HalfWid - 2.5f));
	AtkDiag[Kind == AR_Behind ? 10 : Kind == AR_Short ? 11 : Kind == AR_Channel ? 12 : Kind == AR_Overlap ? 13 : Kind == AR_Third ? 14 : 17]++;
}

int32 FPFMatch::BestRunner(const FPFPlayer& From) const
{
	const int32 D = AttackDir(From.Team);
	const float Line = FMath::Max(SecondLastX(1 - From.Team, D), (float)Ball.Pos.X * D);
	int32 Best = -1; float BS = -1e9f;
	for (const FPFPlayer& Q : P)
	{
		if (Q.Team != From.Team || Q.Index == From.Index || Q.bSentOff || Q.bKeeper || Q.AtkRun == AR_None || Q.AtkRun == AR_Short) continue;
		if (PFAB(20) && Q.AtkRun != AR_Behind && Q.AtkRun != AR_Channel && Q.AtkRun != AR_Overlap) continue;
		if (Q.AtkRunAge < ((Q.AtkRun == AR_Third || Q.AtkRun == AR_PassGo) ? 0.2f : 0.3f)) continue;   // he has set off (0.3 s before the ball)
		const float X = Q.Pos.X * D;
		if (X > 0.f && X > Line + 0.2f) continue;                      // offside now
		const float Dd = FVector2D::Distance(Q.Pos, From.Pos);
		if (Dd < 5.f || Dd > 42.f) continue;
		const float Sc = (X - From.Pos.X * D) + (Q.AtkRun == AR_Behind || Q.AtkRun == AR_Channel ? 6.f : 0.f) - Dd * 0.1f;
		if (Sc > BS) { BS = Sc; Best = Q.Index; }
	}
	return Best;
}

void FPFMatch::PlanRuns(int32 Team, float Dt)
{
	const int32 D = AttackDir(Team);
	const FVector2D Fwd(D, 0);
	const bool bInPoss = Ball.Owner >= 0 && P[Ball.Owner].Team == Team;
	const bool bFlight = OurPassInFlight(Team);
	const bool bPadSide = (Team == 0 ? Setup.Home.bHuman : Setup.Away.bHuman) && !Setup.bWatchOnly;
	for (FPFPlayer& Pl : P)
	{
		if (Pl.Team != Team) continue;
		Pl.AtkRunCool = FMath::Max(0.f, Pl.AtkRunCool - Dt);
		if (Pl.AtkRun == AR_None) continue;
		Pl.AtkRunT -= Dt; Pl.AtkRunAge += Dt;
		const bool bEnd = Pl.AtkRunT <= 0.f || (!bInPoss && !bFlight) || (Pl.Index == Ball.Owner && Pl.AtkRunAge > 0.4f) || Pl.bSentOff || (Pl.Index == Human && bPadSide);
		if (bEnd) { Pl.AtkRun = AR_None; Pl.AtkRunCool = Rng.Range(2.5f, 4.f); }
	}
	auto Free = [&](const FPFPlayer& Q, int32 Carrier)
	{
		return Q.Team == Team && !Q.bSentOff && !Q.bKeeper && Q.Index != Carrier && Q.AtkRun == AR_None && Q.AtkRunCool <= 0.f && Q.RunT <= 0.f
			&& Q.BoostT <= 0.f && !(Q.Index == Human && bPadSide) && Q.Act == EPFAct::None;
	};
	const float BallRel = Ball.Pos.X * D;
	const int32 Cap = BallRel > 0.f ? 3 : 2;   // runs live at once (three in their half)
	if (!bInPoss)
	{
		AtkFreeT[Team] = 0.f;
		// third man: a pass is on its way to a man with his back to goal (or a striker): a midfielder behind him goes past
		// him on his open side for the lay-off
		if (PFAB(15) || PFAB(21) || !bFlight || Ball.LastKind != int32(EPFKick::Pass) || AtkRunCount(Team) >= Cap) return;
		const int32 R = P[Ball.LastTouch].KickTarget;
		if (!P.IsValidIndex(R)) return;
		for (const FPFPlayer& Q : P) if (Q.Team == Team && Q.AtkRun == AR_Third) return;
		const FPFPlayer& Rc = P[R];
		const EAtkKind RK = AtkKindOf(Rc);
		const bool bBackToGoal = FVector2D::DotProduct(SafeN(Rc.Facing), Fwd) < 0.2f;
		if (!(RK == AK_ST || RK == AK_WF || bBackToGoal) || Rc.Pos.X * D < -10.f) return;
		int32 Best = -1; float BD = 18.f;
		for (const FPFPlayer& Q : P)
		{
			if (!Free(Q, R) || Q.Index == Ball.LastTouch) continue;
			const EAtkKind QK = AtkKindOf(Q);
			if (QK != AK_CM && QK != AK_WM && QK != AK_DM && QK != AK_AM) continue;
			if (Q.Pos.X * D > Rc.Pos.X * D - 1.f) continue;
			const float Dd = FVector2D::Distance(Q.Pos, Rc.Pos);
			if (Dd < BD) { BD = Dd; Best = Q.Index; }
		}
		if (Best >= 0)
		{
			FPFPlayer& Q = P[Best];
			const float Side = FMath::Abs(Q.Pos.Y - Rc.Pos.Y) > 1.f ? FMath::Sign(Q.Pos.Y - Rc.Pos.Y) : (Rc.Pos.Y > 0.f ? -1.f : 1.f);
			StartAtkRun(Q, AR_Third, Rc.Pos + Fwd * 9.f + FVector2D(0, Side * 5.f), 2.f);
		}
		return;
	}
	const FPFPlayer& C = P[Ball.Owner];
	const float Line = SecondLastX(1 - Team, D);
	float Near = 99.f;
	for (const FPFPlayer& O : P) if (O.Team != Team && !O.bSentOff) Near = FMath::Min(Near, (float)FVector2D::Distance(O.Pos, C.Pos));
	// v0.10.0 (owner: "players need to be making runs ... in and behind the defensive lines"): the pad's carrier gets runs even with a man jockeying him (a defender at 1 m kept the old 2.5 m "time on the ball" from ever starting); the AI keeps the 2.5 m rule
	const float FreeNeed = (C.Index == Human && bPadSide) ? 0.f : 2.5f;
	AtkFreeT[Team] = Near > FreeNeed ? AtkFreeT[Team] + Dt : 0.f;
	AtkPlanT[Team] -= Dt;
	if (AtkPlanT[Team] > 0.f) return;
	AtkPlanT[Team] = 0.15f;
	const int32 Live = AtkRunCount(Team);
	if (Live >= Cap + (BrainOn() ? 1 : 0)) return;
	if (BrainOn() && BrainRuns(Team, C)) return;   // v0.19: full-backs, late midfield runs (PFTeamBrain.cpp)
	const EAtkKind CK = AtkKindOf(C);
	// the pad's A held past a tap: a forward sets off, so a long pass can find a moving man
	const bool bPadHold = C.Index == Human && bPadSide && bPassCharging && !bPassChargeThrough && !bPassChargeLob && PassHoldT > PassTapT;
	const bool bLooking = FVector2D::DotProduct(SafeN(C.Facing), Fwd) > 0.5f;
	// 1. in behind (or into the channel between centre-back and full-back): the carrier in their half, facing up, with
	// time on the ball (head up 0.3 s) - a forward or wide man near their line goes, held onside until the pass
	const bool bBreak = BrainOn() && WonT[Team] < 4.5f;   // v0.19: just won it: they go while the other side is still spread
	if (((BallRel > (bBreak ? -38.f : -20.f)) && (bLooking || bBreak) && AtkFreeT[Team] >= (bBreak ? 0.05f : 0.25f)) || bPadHold)
	{
		int32 Best = -1; float BS = -1e9f; bool bOutside = false;
		// v0.19.2: how wide their back line stands on each side: with grass outside it the wide man goes down the line
		float Wide[2] = { 0.f, 0.f };
		if (AttackOn()) for (const FPFPlayer& O : P) if (O.Team != Team && !O.bSentOff && !O.bKeeper && O.Pos.X * D > Line - 14.f) { float& V = Wide[O.Pos.Y > 0.f]; V = FMath::Max(V, (float)FMath::Abs(O.Pos.Y)); }
		static const float WgR = []() { float V = 7.f; FParse::Value(FCommandLine::Get(), TEXT("pfbwrun="), V); return V; }();
		for (const FPFPlayer& Q : P)
		{
			if (!Free(Q, C.Index)) continue;
			const EAtkKind K = AtkKindOf(Q);
			if (K != AK_ST && K != AK_WF && K != AK_WM && K != AK_CM && K != AK_AM && K != AK_WB) continue;
			if (Q.Setup.Orders.Att == 0 && K != AK_WF) continue;   // v0.19: told to come short, to hold or to stay
			const float X = Q.Pos.X * D, Dd = FVector2D::Distance(Q.Pos, C.Pos);
			if (Dd > (bBreak ? 46.f : 38.f) || X < Line - (bBreak ? 20.f : AttackOn() && K != AK_ST ? 18.f : 12.f) || X > Line + 0.5f || X < BallRel - 4.f) continue;
			const float Sc = (K == AK_ST || K == AK_WF ? 6.f : K == AK_WM || K == AK_AM ? 3.f : -3.f) + (Q.Setup.Orders.Att == 2 ? 5.f : 0.f) - (Line - X) * 0.6f - FMath::Abs(Dd - 18.f) * 0.15f + Rng.Range(0.f, 3.f);
			const bool bOut = AttackOn() && (K == AK_WM || K == AK_WF || K == AK_WB) && FMath::Abs(Q.Pos.Y) > 13.f && Wide[Q.Pos.Y > 0.f] < 24.f && Q.Setup.Orders.Att != 2;
			const float Sw = Sc + (bOut ? WgR * (1.f + 0.6f * FPFTactics::K(TacOf(Team).Width)) : 0.f);
			if (Sw > BS) { BS = Sw; Best = Q.Index; bOutside = bOut; }
		}
		if (Best >= 0)
		{
			FPFPlayer& Q = P[Best];
			// the gap in their back line (the four deepest outfielders) nearest his line
			TArray<TPair<float, float>, TInlineAllocator<11>> Back;
			for (const FPFPlayer& O : P) if (O.Team != Team && !O.bSentOff && !O.bKeeper) Back.Add(TPair<float, float>(O.Pos.X * D, (float)O.Pos.Y));
			Back.Sort([](const TPair<float, float>& A, const TPair<float, float>& B) { return A.Key > B.Key; });
			if (Back.Num() > 4) Back.SetNum(4);
			Back.Sort([](const TPair<float, float>& A, const TPair<float, float>& B) { return A.Value < B.Value; });
			float GapY = Q.Pos.Y, GB = 1e9f;
			for (int32 i = 0; i + 1 < Back.Num(); ++i)
			{
				if (Back[i + 1].Value - Back[i].Value < 4.f) continue;
				const float Mid = (Back[i].Value + Back[i + 1].Value) * 0.5f;
				const float Dd = FMath::Abs(Mid - (float)Q.Pos.Y);
				if (Dd < GB) { GB = Dd; GapY = Mid; }
			}
			GapY = FMath::Lerp(GapY, (float)Q.Pos.Y, 0.25f);
			const float TX = FMath::Min(FMath::Max(Line, BallRel) + 13.f, HalfLen - 7.f);
			if (bOutside) GapY = FMath::Sign((float)Q.Pos.Y) * FMath::Max(FMath::Abs((float)Q.Pos.Y), 25.f);   // outside the full-back, down the line
			const bool bChannel = bOutside || (FMath::Abs(GapY) > 9.f && FMath::Abs(GapY) < 22.f);
			StartAtkRun(Q, bChannel ? AR_Channel : AR_Behind, FVector2D(TX * D, GapY), 2.2f);
			// his strike partner checks short toward the ball (the pair split: one in behind, one to feet)
			if (AtkKindOf(Q) == AK_ST)
				for (FPFPlayer& O : P)
					if (Free(O, C.Index) && O.Index != Q.Index && AtkKindOf(O) == AK_ST)
					{ StartAtkRun(O, AR_Short, FVector2D(FMath::Max(BallRel + 7.f, Line - 9.f) * D, FMath::Lerp((float)O.Pos.Y, (float)Ball.Pos.Y, 0.4f)), 1.2f); break; }
			return;
		}
	}
	// 2. between the lines: a centre-back, full-back or holding mid has it in our half: a striker drops into the pocket
	if ((CK == AK_CB || CK == AK_FB || CK == AK_DM) && BallRel < 5.f && Rng.Unit() < 0.25f)
	{
		int32 Best = -1; float BD = 1e9f;
		for (const FPFPlayer& Q : P)
			if (Free(Q, C.Index) && AtkKindOf(Q) == AK_ST) { const float Dd = FVector2D::DistSquared(Q.Pos, C.Pos); if (Dd < BD) { BD = Dd; Best = Q.Index; } }
		if (Best >= 0)
		{
			FPFPlayer& Q = P[Best];
			StartAtkRun(Q, AR_Short, FVector2D(FMath::Max(Line - 9.f, BallRel + 12.f) * D, FMath::Lerp((float)Q.Pos.Y, (float)Ball.Pos.Y, 0.3f)), 1.4f);
			return;
		}
	}
	// 3. the overlap: the wide man has it near the touchline: his full-back goes round the outside
	if ((CK == AK_WM || CK == AK_WF) && FMath::Abs(Ball.Pos.Y) > HalfWid - 13.f && BallRel > -20.f)
	{
		const float Sd = FMath::Sign(Ball.Pos.Y);
		for (FPFPlayer& Q : P)
			if (Free(Q, C.Index) && AtkKindOf(Q) == AK_FB && FMath::Sign(Q.Pos.Y) == Sd && Q.Pos.X * D < BallRel && FVector2D::Distance(Q.Pos, C.Pos) < 26.f)
			{ StartAtkRun(Q, AR_Overlap, FVector2D(FMath::Min(BallRel + 12.f, HalfLen - 8.f) * D, Sd * (HalfWid - 3.f)), 2.5f); break; }
	}
}

void FPFMatch::AttackStats(int32 Team, float Dt)
{
	// v0.10 (owner: "nobody's making runs, nobody's really moving up the field"): what the side in possession does off the
	// ball, measured the same way before and after (sim, -pfsimtest; feel test PFATTACK)
	const int32 D = AttackDir(Team);
	const float Line = SecondLastX(1 - Team, D);
	for (FPFPlayer& Pl : P) if (Pl.Team == Team) Pl.RunSeenT += Dt;
	// passes: a ball struck by one of ours, settled when someone else touches or owns it
	if (Team == 0)
	{
		bool bResolve = false;
		if (Ball.Owner >= 0)
		{
			if (bAtkFlight && AtkPrevOwner >= 0 && Ball.Owner != AtkPrevOwner) bResolve = true;
			else { bAtkFlight = false; AtkPrevOwner = Ball.Owner; }
		}
		else if (!bAtkFlight && AtkPrevOwner >= 0 && Ball.LastTouch == AtkPrevOwner && Ball.Vel.SizeSquared() > 4.f)
		{
			bAtkFlight = true;
			const FPFPlayer& K = P[AtkPrevOwner]; const int32 Kd = AttackDir(K.Team);
			AtkCrossTeam = -1;
			if (Ball.LastKind == int32(EPFKick::Lob) && FMath::Abs(K.Pos.Y) > 15.f && K.Pos.X * Kd > HalfLen - 32.f) { AtkDiag[7]++; AtkCrossTeam = K.Team; }
		}
		else if (bAtkFlight && Ball.LastTouch != AtkPrevOwner && P.IsValidIndex(Ball.LastTouch)) bResolve = true;
		if (bResolve)
		{
			const int32 R = Ball.Owner >= 0 ? Ball.Owner : Ball.LastTouch;
			const FPFPlayer& K = P[AtkPrevOwner]; const FPFPlayer& Rc = P[R];
			if (AtkCrossTeam >= 0 && Rc.Team == AtkCrossTeam) AtkDiag[8]++;
			if (Rc.Team == K.Team && !Rc.bKeeper)
			{
				AtkDiag[4]++;
				if (Rc.RunSeenT < 1.2f) AtkDiag[5]++;
				const int32 Kd = AttackDir(K.Team);
				if (Rc.Pos.X * Kd > 0.f && Rc.Pos.X * Kd > SecondLastX(1 - K.Team, Kd) - 0.5f) AtkDiag[6]++;
			}
			bAtkFlight = false; AtkCrossTeam = -1; AtkPrevOwner = Ball.Owner;
		}
	}
	if (!(Ball.Owner >= 0 && P[Ball.Owner].Team == Team)) return;
	const float BX = Ball.Pos.X * D;
	float Sum = 0, MinY = 1e9, MaxY = -1e9, MinX = 1e9, MaxX = -1e9; int32 N = 0, Ahead = 0;
	for (FPFPlayer& Pl : P)
	{
		if (Pl.Team != Team || Pl.bKeeper || Pl.bSentOff) continue;
		const float X = Pl.Pos.X * D;
		Sum += X; N++; MinY = FMath::Min(MinY, (float)Pl.Pos.Y); MaxY = FMath::Max(MaxY, (float)Pl.Pos.Y); MinX = FMath::Min(MinX, X); MaxX = FMath::Max(MaxX, X);
		if (Pl.Index == Ball.Owner) continue;
		if (X > BX + 3.f) Ahead++;
		if (Pl.Vel.X * D > 4.2f && X > 0.f && X > Line - 15.f)
		{
			if (Pl.RunSeenT > 1.5f) AtkDiag[3]++;
			Pl.RunSeenT = 0.f;
		}
	}
	if (!N) return;
	// where the ball is while we have it, and how often we get it into the final third
	AtkDiag[18] += int64(BX * 100.f);
	{ static int32 LastIn[2] = { 0, 0 }; const int32 In3 = BX > HalfLen - 35.f ? 1 : 0; if (In3) AtkDiag[19]++; if (In3 && !LastIn[Team]) AtkDiag[20]++; LastIn[Team] = In3; }
	AtkDiag[0]++; AtkDiag[1] += int64(Sum / N * 100.f); AtkDiag[2] += int64((MaxY - MinY) * 100.f); AtkDiag[9] += int64((MaxX - MinX) * 100.f); AtkDiag[16] += Ahead;
}

void FPFMatch::TeamAI(int32 Team, float Dt)
{
	if (Phase == EPFPhase::Play) { AttackStats(Team, Dt); DefenceStats(Team, Dt); } else if (Team == 0) { bAtkFlight = false; AtkPrevOwner = -1; AtkCrossTeam = -1; }
	BrainTick(Team, Dt);   // v0.19: the back line's height, who marks whom (PFTeamBrain.cpp)
	const bool bInPoss = Ball.Owner >= 0 && P[Ball.Owner].Team == Team;
	const FPFTeamSetup& TS = Team == 0 ? Setup.Home : Setup.Away;
	const bool bHumanTeam = TS.bHuman && !Setup.bWatchOnly;
	// v0.10: on the ball (or one of our passes on its way) the side keeps its attacking shape and its runs
	static const bool bOldAttack = FParse::Param(FCommandLine::Get(), TEXT("pfoldattack"));   // A/B: the v0.9.9 attack
	const bool bOurBall = bOldAttack ? bInPoss : Phase == EPFPhase::Play && (bInPoss || OurPassInFlight(Team));
	const bool bOurBallDef = PFAB(19) ? bInPoss : bOurBall;   // the defensive jobs (press, cover, mark) are off while we have it
	if (bOurBall && !bOldAttack && !PFAB(23)) PlanRuns(Team, Dt);
	else for (FPFPlayer& Pl : P) if (Pl.Team == Team && Pl.AtkRun != AR_None) { Pl.AtkRun = AR_None; Pl.AtkRunCool = 1.5f; }
	// presser = nearest outfielder to the ball (the human team's AI presses too, except the controlled player)
	// v0.24 steady24: the jobs were handed out afresh every tick, and two men about as near to the ball had them in turns, many times
	// a second: each ran at it, turned away, ran at it, and stood there twitching. A man keeps his job until another is clearly better placed
	static const bool bSteady = PF::Ship(TEXT("steady24"));
	int32* Job = Job24[Team & 1]; auto Keep = [&](const FPFPlayer& Q, int32 J, float V, float K) { return bSteady && Job[J] == Q.Index ? V * K : V; };
	int32 Press = -1, Cover = -1; float B1 = 1e9, B2 = 1e9;
	const FVector2D BallG = V2(Ball.Pos) + V2(Ball.Vel) * 0.35f;
	for (const FPFPlayer& Pl : P)
	{
		if (Pl.Team != Team || Pl.bKeeper || Pl.bSentOff) continue;
		float D = FVector2D::DistSquared(Pl.Pos, BallG) / FMath::Square(FMath::Max(Pl.A.MaxSpeed, 1.f));
		if (BrainOn() && !bInPoss) D = PressCost(Pl, D);   // v0.19
		D = Keep(Pl, 0, D, 0.64f);
		if (D < B1) { B2 = B1; Cover = Press; B1 = D; Press = Pl.Index; }
		else if (D < B2) { B2 = D; Cover = Pl.Index; }
	}
	// v0.16 (owner: "if we mispass a ball, the ball continues to roll forever ... players must go and claim it"): a loose
	// ball is chased by the man of ours who gets to it first on its real path (PredictBall), to that meeting point - not by
	// the nearest man trotting after where it is now. On the pad's side an AI team-mate always goes too (the pad's man may
	// not), and a pass of ours that has gone astray is chased by whoever is first to it, not only the man it was meant for.
	int32 Loose = -1; FVector2D LooseAt = FVector2D::ZeroVector; float LooseT = 99.f;
	static const bool bOldLoose = FParse::Param(FCommandLine::Get(), TEXT("pfoldloose"));
	if (!bOldLoose && Ball.Owner < 0 && Phase == EPFPhase::Play && PathPos.Num() > 0 && !(Ball.LastKind == int32(EPFKick::Shot) && Ball.LastTeam == Team && V2(Ball.Vel).Size() > 10.f))
	{
		for (const FPFPlayer& Pl : P)
		{
			if (Pl.Team != Team || Pl.bKeeper || Pl.bSentOff || Pl.Act == EPFAct::Fall || Pl.Act == EPFAct::Slide || (Pl.Index == Human && bHumanTeam)) continue;
			if (Pl.Team == OffsideTeam && Pl.Index < 32 && (OffsideMask & (1u << Pl.Index))) continue;   // he may not play it
			FVector2D At; float T = 99.f;
			if (InterceptFor(Pl, At, T, Pl.A.ReactSec * CutReact(Team), 1.2f) && T - (bSteady && Job[2] == Pl.Index ? 0.15f : 0.f) < LooseT) { LooseT = T - (bSteady && Job[2] == Pl.Index ? 0.15f : 0.f); LooseAt = At; Loose = Pl.Index; }
		}
		if (bSteady && Loose >= 0 && Job[2] == Loose) LooseT += 0.15f;
		if (Loose >= 0) MeetHold24(P[Loose], LooseAt, LooseT, P[Loose].A.ReactSec * CutReact(Team), 1.2f);
		// our pass on its way: its man takes it if he is about as quick to it as anyone (else the first man goes as well)
		if (Loose >= 0 && OurPassInFlight(Team) && P.IsValidIndex(P[Ball.LastTouch].KickTarget))
		{
			FVector2D At; float T = 99.f;
			InterceptFor(P[P[Ball.LastTouch].KickTarget], At, T, 0.05f, 1.2f);
			if (T <= LooseT + (bSteady && Job[2] >= 0 ? 0.45f : 0.6f) || P[Ball.LastTouch].KickTarget == Loose) Loose = -1;
		}
		// a through ball's runner and the first defender are left to their own races (TeamAI's through-ball jobs)
		if (Ball.LastKind == int32(EPFKick::Through) && Ball.ThroughT < 1.5f) Loose = -1;
		if (Loose >= 0 && !OurPassInFlight(Team)) Press = Loose;
	}
	if (bSteady)   // the cover: the best placed of the others
	{
		Cover = -1; B2 = 1e9f;
		for (const FPFPlayer& Pl : P)
		{
			if (Pl.Team != Team || Pl.bKeeper || Pl.bSentOff || Pl.Index == Press) continue;
			float D = FVector2D::DistSquared(Pl.Pos, BallG) / FMath::Square(FMath::Max(Pl.A.MaxSpeed, 1.f));
			if (BrainOn() && !bInPoss) D = PressCost(Pl, D);
			D = Keep(Pl, 1, D, 0.64f);
			if (D < B2) { B2 = D; Cover = Pl.Index; }
		}
	}
	if (Setup.MouseTeam == Team && Ms28.HuntT > 0.f && !bInPoss && P.IsValidIndex(Ms28.Hunt) && !P[Ms28.Hunt].bSentOff) { if (Cover == Ms28.Hunt) Cover = Press; Press = Ms28.Hunt; }   // v0.29: the man the mouse sent at the ball
	Job[0] = Press; Job[1] = Cover; Job[2] = Loose;
	// v0.10 support (ISS: "a man always showing"): the two nearest team-mates not on a run show for the carrier - one
	// 9 m away at 45 deg on the open side, one 13 m square and a little behind (the way back); second balls fall to them
	// (sim A/B over 150 matches: 1.90 goals a match without it, 2.15 at 7 / 11 m, 2.20 at 9 / 13 m, 1.85 at 5.5 / 9 m)
	int32 Sup[2] = { -1, -1 }; FVector2D SupAt[2];
	if (bInPoss && !bOldAttack && !PFAB(31) && !P[Ball.Owner].bKeeper)
	{
		const FPFPlayer& C = P[Ball.Owner];
		float S1 = 1e9f, S2 = 1e9f;
		for (const FPFPlayer& Q : P)
		{
			if (Q.Team != Team || Q.Index == C.Index || Q.bKeeper || Q.bSentOff || Q.AtkRun != AR_None || Q.RunT > 0.f || (Q.Index == Human && bHumanTeam)) continue;
			const EAtkKind QK = AtkKindOf(Q);
			if (QK == AK_ST || QK == AK_WF) continue;
			// v0.19.2: a wide man stays wide (the two who show for the ball were pulling him into the middle), and with the ball
			// near their box the midfielder going in goes in
			if (AttackOn() && (QK == AK_WM || QK == AK_WB) && FMath::Abs(C.Pos.Y) < 16.f) continue;
			if (AttackOn() && C.Pos.X * AttackDir(Team) > HalfLen - 28.f && (QK == AK_WM || QK == AK_AM)) continue;
			const float Dd = Keep(Q, 3, Keep(Q, 4, FVector2D::DistSquared(Q.Pos, C.Pos), 0.7f), 0.7f);
			if (Dd < S1) { S2 = S1; Sup[1] = Sup[0]; S1 = Dd; Sup[0] = Q.Index; } else if (Dd < S2) { S2 = Dd; Sup[1] = Q.Index; }
		}
		if (bSteady && Sup[0] >= 0 && Sup[1] >= 0 && (Job[3] == Sup[1] || Job[4] == Sup[0])) Swap(Sup[0], Sup[1]);   // (the same two men: each goes on to the same place)
		const FVector2D Fwd(AttackDir(Team), 0);
		// the open side: the one with fewer of them within 8 m
		int32 L = 0, R = 0; const FVector2D Side(0, 1);
		for (const FPFPlayer& O : P) if (O.Team != Team && !O.bSentOff && FVector2D::Distance(O.Pos, C.Pos) < 8.f) { if (O.Pos.Y > C.Pos.Y) R++; else L++; }
		float Sd = R < L ? 1.f : L < R ? -1.f : (C.Pos.Y > 0.f ? -1.f : 1.f);
		if (FMath::Abs(C.Pos.Y + Sd * 6.f) > HalfWid - 3.f) Sd = -Sd;
		SupAt[0] = C.Pos + SafeN(Fwd + Side * Sd) * 9.f;
		SupAt[1] = C.Pos - Fwd * 3.f - Side * Sd * 13.f;
		for (FVector2D& V : SupAt) { V.X = FMath::Clamp(V.X, -HalfLen + 3.f, HalfLen - 4.f); V.Y = FMath::Clamp(V.Y, -HalfWid + 2.f, HalfWid - 2.f); }
	}
	Job[3] = Sup[0]; Job[4] = Sup[1];
	// v0.10.3 (E09): the third man closing the carrier - the next nearest outfielder within 20 m (not the presser or cover)
	int32 Squeeze = -1; FVector2D SqueezeAt = FVector2D::ZeroVector;
	if (!bOldAtmos && !bOurBallDef && Ball.Owner >= 0 && P[Ball.Owner].Team != Team && !P[Ball.Owner].bKeeper && !KeeperHolding())
	{
		const FPFPlayer& C = P[Ball.Owner];
		const float Pk = BrainOn() ? (TacOf(Team).bCounterPress && LostT[Team] < 4.f ? 1.f : FPFTactics::K(TacOf(Team).Press)) : 0.f;   // v0.19 PRESSING: how far the third man comes
		float Bd = FMath::Square(12.f + 5.f * Pk + 4.f * LevelOf(Team));
		for (const FPFPlayer& Q : P)
		{
			if (Q.Team != Team || Q.bKeeper || Q.bSentOff || Q.Index == Press || Q.Index == Cover || (Q.Index == Human && bHumanTeam)) continue;
			const float Dd = Keep(Q, 5, FVector2D::DistSquared(Q.Pos, C.Pos), 0.7f);
			if (Dd < Bd) { Bd = Dd; Squeeze = Q.Index; }
		}
		if (Squeeze >= 0)
		{
			int32 Mate = -1; float Md = 1e9f;
			for (const FPFPlayer& O : P) if (O.Team == C.Team && O.Index != C.Index && !O.bKeeper && !O.bSentOff) { const float Dd = FVector2D::DistSquared(O.Pos, C.Pos); if (Dd < Md) { Md = Dd; Mate = O.Index; } }
			const FVector2D Lane = Mate >= 0 ? SafeN(P[Mate].Pos - C.Pos) : SafeN(GoalCentre(Team, false) - C.Pos);
			SqueezeAt = C.Pos + Lane * 7.f;
			SqueezeAt.X = FMath::Clamp(SqueezeAt.X, -HalfLen + 1.f, HalfLen - 1.f); SqueezeAt.Y = FMath::Clamp(SqueezeAt.Y, -HalfWid + 1.f, HalfWid - 1.f);
		}
	}
	Job[5] = Squeeze;
	for (FPFPlayer& Pl : P)
	{
		if (Pl.Team != Team || Pl.bSentOff) continue;
		if (Pl.Index == Human && bHumanTeam) continue;
		if (Setup.MouseTeam == Team && Ball.Owner == Pl.Index && MouseCarrier28(Pl, Dt)) continue;   // v0.28: an order from the mouse
		if (Pl.bKeeper) { KeeperAI(Pl, Dt); continue; }
		if (Pl.Act == EPFAct::Slide || Pl.Act == EPFAct::Fall || Pl.Act == EPFAct::Celebrate) continue;
		if (Pl.FooledT > 0) { Pl.FooledT -= Dt; Pl.Wish = SafeN(Pl.Vel) * 0.6f; continue; }   // bought the feint
		if (Ball.Owner == Pl.Index) { CarrierAI(Pl, Dt); continue; }
		if (Setup.MouseTeam == Team && MouseRun28(Pl, Dt)) continue;
		FVector2D Target = FormationSpot(Pl);
		float Urgency = 0.7f, PaceMul = 1.f;
		if (bOurBall && !bOldAttack)
		{
			// v0.10 the shape on the ball: jog there, sprint when the ball has gone well past him
			if (!PFAB(16)) Target = AttackSpot(Pl, Urgency);
			if (Pl.Index == Sup[0] || Pl.Index == Sup[1]) { Target = SupAt[Pl.Index == Sup[0] ? 0 : 1]; Urgency = 0.85f; }
			const FVector2D ToS = Target - Pl.Pos;
			if ((ToS.X * AttackDir(Team)) > 10.f && ToS.Size() > 12.f) { Urgency = FMath::Max(Urgency, 0.95f); Pl.bSprint = true; }
			// v0.19.2: the wide men go at once when it is won, wherever it is
			else if (AttackOn() && (AtkKindOf(Pl) == AK_WM || AtkKindOf(Pl) == AK_WF || AtkKindOf(Pl) == AK_WB || AtkKindOf(Pl) == AK_AM) && ToS.X * AttackDir(Team) > 4.f) { Urgency = FMath::Max(Urgency, 0.95f); Pl.bSprint = true; }
			// in their half the men who are to be ahead of the ball, or in the box, run there
			else if (AttackOn() && Ball.Pos.X * AttackDir(Team) > -4.f && Pl.Setup.Role != EPFRole::DEF && ToS.X * AttackDir(Team) > 3.f && ToS.Size() > 5.f) { Urgency = FMath::Max(Urgency, 0.95f); Pl.bSprint = true; }
			else if (BrainOn() && WonT[Team] < 4.f && Pl.Setup.Role != EPFRole::DEF && ToS.X * AttackDir(Team) > 4.f) { Urgency = FMath::Max(Urgency, 0.95f); Pl.bSprint = true; }   // v0.19: the break
		}
		if (Pl.RunT > 0.f) Pl.RunT = bInPoss ? Pl.RunT - Dt : 0.f;
		const bool bCalledRun = Pl.RunT > 0.f;
		if (bCalledRun) { Target = Pl.RunTo; Urgency = 1.f; Pl.bSprint = true; }
		// a pass is coming to me: go and meet it
		if (Ball.Owner < 0 && Pl.BoostT > 0.f && Ball.LastKind == int32(EPFKick::Through))
		{
			// v0.9.4 the through ball's runner: flat out onto it where it has slowed into his stride
			float Tm = 0.f;
			Target = ThroughMeet(Pl, &Tm); Urgency = 1.f; Pl.bSprint = true;
			PaceMul = ThroughPace(Pl, (float)FVector2D::Distance(Target, Pl.Pos), Tm);
			Target += SafeN(Target - Pl.Pos, FVector2D(AttackDir(Team), 0)) * 1.5f;   // he runs through the meeting point, not up to it
			if (FVector2D::Distance(Target, Pl.Pos) < 2.5f) Target = Pl.Pos + SafeN(V2(Ball.Vel), FVector2D(AttackDir(Team), 0)) * 2.f;   // there: on with the ball's line
		}
		else if (Ball.Owner < 0 && Ball.LastTeam == Team && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].KickTarget == Pl.Index && Ball.Vel.SizeSquared() > 1.f)
		{
			// v0.14: meet it where its real path first reaches him (slowing, off line if misplaced): he moves his feet for it
			Target = ReceiveAt(Pl); { float Tm = 99.f; for (int32 k = 0; k < PathPos.Num(); ++k) if (FVector2D::Distance(V2(PathPos[k]), Target) < 0.5f) { Tm = k * PathDt; break; } MeetHold24(Pl, Target, Tm, -0.2f, 2.4f); }
			Urgency = FVector2D::Distance(Target, Pl.Pos) > 1.2f ? 1.f : 0.35f;   // v0.18 crosshead: a cross is attacked at head height (ReceiveAt; else MeetPoint)
			if (PFAB(61) && Ball.Guide == Pl.Index) { Target = Pl.Pos + SafeN(V2(Ball.Pos) - Pl.Pos) * 0.8f; Urgency = 0.35f; }
		}
		else if (!bInPoss && Ball.Owner < 0 && Ball.LastKind == int32(EPFKick::Through) && Ball.LastTeam != Team && Ball.ThroughT < Pl.A.ReactSec * 0.7f + 0.25f && (Pl.Index == Press || Pl.Index == Cover))
		{
			// v0.9.4: a through ball takes the back line a moment to read (their reactions); they hold their line meanwhile
		}
		else if (Pl.Index == Loose)
		{
			// v0.16: the loose ball's first man runs to where he meets it on its path (through it, if it is still rolling)
			Target = LooseAt; Urgency = 1.f;
			// v0.23.3 room24 (Fable's second review: a team-mate ran shoulder to shoulder with the pad's man to the same ball): the pad's man
			// is on his way and there as soon: the mate holds the place behind him, nearer our own goal, for the second ball
			static const bool bRoom = PF::Ship(TEXT("room24"));
			bool bHold = false;
			if (bRoom && bHumanTeam && !Setup.bWatchOnly && P.IsValidIndex(Human) && P[Human].Team == Team && Pl.Index != Human && !P[Human].bKeeper && P[Human].Act != EPFAct::Fall)
			{
				const FPFPlayer& Hm = P[Human]; FVector2D At; float T = 99.f; const bool bIn = InterceptFor(Hm, At, T, 0.05f, 2.2f); const FVector2D Go = At - Hm.Pos;
				bHold = bIn && T < LooseT + 0.15f && (Go.Size() < 1.5f || FVector2D::DotProduct(Hm.Vel, SafeN(Go)) > (Pl.Vel.Size() > 1.f ? 0.5f : -0.5f));
				// (one of theirs anywhere near as soon: he is right behind him, for what comes out of it)
				static const float Near = []() { float V = PF::Ship(TEXT("apart24")) ? 2.6f : 1.3f; FParse::Value(FCommandLine::Get(), TEXT("pfroom="), V); return V; }();
				float Off = 4.5f;
				if (bHold) for (const FPFPlayer& O : P) { FVector2D A2; float T2 = 99.f; if (O.Team != Team && !O.bSentOff && O.Act != EPFAct::Fall && InterceptFor(O, A2, T2, 0.05f, 2.2f) && T2 < T + 0.35f) { Off = Near; break; } }
				if (bHold) { const FVector2D Own(-AttackDir(Team) * HalfLen, 0.f); Target = LooseAt + SafeN(Own - LooseAt) * Off; Urgency = 1.f; D24[21]++; }
			}
			const FVector2D To = Target - Pl.Pos;
			Pl.bSprint = !bHold && (To.Size() > 3.f || LooseT > 0.6f);
			if (!bHold && To.Size() < 1.2f && V2(Ball.Vel).Size() > 1.f && (!bSteady || FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) < 2.5f || LooseT < 0.3f)) Target = V2(Ball.Pos) + V2(Ball.Vel) * 0.15f;   // there: onto the ball itself
			Diag[63]++;   // (sim: ticks a loose ball was chased to its meeting point)
		}
		else if (!bOurBallDef && Pl.Index == Press && KeeperHolding())
		{
			// the keeper has it in his hands: he may not be challenged, so drop off out of his area and take shape
			Target = FormationSpot(Pl);
			if (InOwnBox(1 - Team, Target)) Target.X = AttackDir(Team) * (HalfLen - 18.f);
			Urgency = 0.7f;
		}
		else if (!bOurBallDef && Pl.Index == Press)
		{
			// v0.16: he goes for the ball where he reads it to be (late on a cut, by how much better the man on it is)
			const FVector2D SeenG = SeenBall(Pl, 0.35f);
			Target = SeenG; Urgency = 1.f; Pl.bSprint = FVector2D::Distance(Pl.Pos, SeenG) > 6.f;
			// v0.19 PRESSING: where he starts to close him. STAND OFF waits on halfway, OWN HALF lets their defenders have it;
			// beyond that he only stands in the way. Straight after losing it a side told to win it back goes at once
			if (BrainOn() && Ball.Owner >= 0 && !(TacOf(Team).bCounterPress && LostT[Team] < 4.f) && Pl.Setup.Orders.Def != 2)
			{
				const int32 Pd = TacOf(Team).Press; const float Bx = Ball.Pos.X * AttackDir(Team), From = (Pd == 0 ? -4.f : Pd == 1 ? 14.f : Pd == 2 ? 34.f : 99.f) + 14.f * LevelOf(Team);   // v0.23 cup23: later in the cup they close him down further out
			
				if (Bx > From) { const float Off = FMath::Clamp((Bx - From) * 0.45f, 0.f, 8.f) + 3.f; Target = SeenG + SafeN(GoalCentre(Team, false) - SeenG) * Off; Urgency = 0.8f; Pl.bSprint = false; }
			}
			// v0.9: against the pad's dribbler he stays goal-side at a jockeying distance, then steps in (ISS defenders
			// show the man the way, they don't glue to him)
			if (Ball.Owner == Human && !Setup.bWatchOnly && FVector2D::Distance(Pl.Pos, SeenG) < 5.f)
			{
				const FVector2D OwnGoal = GoalCentre(Team, false);
				Target = SeenG + SafeN(OwnGoal - SeenG) * (FeelOn(F_Room) && BP_Clock - BP_OwnT < 1.6f ? 2.6f : 1.4f); Pl.bSprint = false;   // v0.28 ROOM: he lets the man turn first   // v0.11.3: 1.8 m left him out of tackling reach (Fable review)
			}
			// tackle attempts (reaction-gated so poor players are late)
			Pl.AIThink -= Dt;
			const float DB = FVector2D::Distance(Pl.Pos, V2(Ball.Pos));
			// in reach: go in once his reactions allow (time spent in reach), then a reaction-long recovery after each try
			if (Ball.Owner >= 0 && DB < Pl.A.TackleReach) Pl.ReactWait += Dt; else Pl.ReactWait = 0;
			if (Ball.Owner >= 0) { Diag[12]++; Diag[13] += int64(DB * 100); if (DB < Pl.A.TackleReach) Diag[14]++; Diag[15] += int64(Pl.Vel.Size() * 100); }
			if (Ball.Owner >= 0 && !KeeperHolding() && Pl.AIThink <= 0 && Pl.Act == EPFAct::None && (DB >= Pl.A.TackleReach ? DB < 3.2f : Pl.ReactWait > Pl.A.ReactSec))
			{
				Pl.AIThink = (Pl.A.ReactSec * 2.5f + Rng.Range(0.6f, 1.2f)) * (1.f - 0.30f * LevelOf(Team));   // v0.23 cup23
				const float D = DB;
				if (D < Pl.A.TackleReach)
				{
					FPFPlayer& O = P[Ball.Owner];
					StartClip(Pl, TEXT("tackle")); Diag[3]++;
					float Win = FMath::Clamp(Pl.A.TackleWin * 0.6f + O.A.TouchDist * 0.12f, 0.08f, 0.85f);
					// v0.9 (owner: "I can't beat anybody or get past anybody"): against the pad's dribbler a tackle from behind or
					// from the side he is running away from rarely wins it, a man shielding it (slow, back to the tackler) keeps it
					// more often, and a missed tackle leaves the defender beaten for a moment, so taking a man on can work
					const bool bVsPad = O.Index == Human && !Setup.bWatchOnly;
					if (bVsPad)
					{
						const FVector2D ToDef = SafeN(Pl.Pos - O.Pos);
						const float Away = FVector2D::DotProduct(SafeN(O.Vel, O.Facing), ToDef);   // -1 running straight away from him
						if (Away < -0.3f && O.Vel.Size() > 3.f) Win *= 0.35f;
						else if (O.Vel.Size() < 2.f && FVector2D::DotProduct(O.Facing, ToDef) < -0.2f) Win *= 0.5f;
						else Win *= 0.6f;
						Win *= 1.f + 0.3f * LevelOf(Team);   // v0.23 cup23
					}
					else if (AttackOn())
					{
						// v0.19.2: computer men too (the ball changed sides seventy times a match, half of it straight off a foot, so no
						// attack lasted long enough for anybody to join it): from behind or the side he is leaving it rarely comes off
						static const float TkK = []() { float V = 0.62f; FParse::Value(FCommandLine::Get(), TEXT("pfbtackle="), V); return V; }();
						const FVector2D ToDef = SafeN(Pl.Pos - O.Pos); const float Away = FVector2D::DotProduct(SafeN(O.Vel, O.Facing), ToDef);
						Win *= (Away < -0.3f && O.Vel.Size() > 3.f ? 0.6f : 1.f) * TkK;
					}
					// v0.16: a better dribbler rides the tackle (95 against 62: under half the chance), a worse one loses it more
					static const bool bOldRead = FParse::Param(FCommandLine::Get(), TEXT("pfoldread"));
					if (!bOldRead) Win *= FMath::Clamp(1.f - ReadTackleK * ClassGap(O.Setup.Stats, Pl.Setup.Stats) * DuelK(O), 0.4f, 1.4f);
					if (bVsPad && FeelOn(F_Hold)) Win *= 0.7f;   // v0.28
					if (Fresh31()) Win *= CalmK(CK_FreshK);   // v0.31: he has only just taken it
					if (Drawn34()) { const bool bSc = Is35(MD_Score); Win = Team == Setup.MouseTeam ? FMath::Min(0.8f, Win * (bSc ? 1.15f : 2.2f)) : Win * (bSc ? 0.7f : 0.5f); }   // v0.34
					if (Rng.Unit() < Win)
					{
						Ball.Owner = Pl.Index; Ball.Vel = FVector::ZeroVector; O.NoTouch = 0.45f; Ball.LastTouch = Pl.Index; Ball.LastTeam = Team; Ball.LastKind = 0; Diag[4]++;
						if (bVsPad) ++PT_PadTackled;
					}
					else if (TripFoul(Pl, O)) return;   // v0.19.3: late, and he has the man
					else if (bVsPad) { ++PT_PadBeat; Pl.Vel *= 0.25f; Pl.NoTouch = FMath::Max(Pl.NoTouch, 0.5f); Pl.FooledT = 0.6f; Pl.AIThink += 0.4f; }
					else if (AttackOn()) { Pl.Vel *= 0.45f; Pl.NoTouch = FMath::Max(Pl.NoTouch, 0.4f); Pl.FooledT = 0.35f; Pl.AIThink += 0.3f; }   // beaten for a moment
				}
				else if (D < 3.2f && Rng.Unit() < 0.18f)
				{
					Pl.Act = EPFAct::Slide; Pl.Clip = TEXT("slide"); Pl.ActT = 0; Pl.ActLen = PFClips::Get(Pl.Clip).Length() / Pl.A.AnimRate; Diag[5]++;
					Pl.Facing = SafeN(V2(Ball.Pos) - Pl.Pos); Pl.Vel = Pl.Facing * FMath::Clamp(Pl.Vel.Size() + 1.5f, 6.5f, 8.f);
					Sfx.Add(TEXT("slide"));
				}
			}
		}
		else if (!bOurBallDef && Pl.Index == Cover)
		{
			// goal-side of the ball (v0.10.3 E09: 5.5 m, closer in behind the presser; was 7)
			const FVector2D OwnGoal = GoalCentre(Team, false);
			const FVector2D SeenG = SeenBall(Pl, 0.35f);   // v0.16
			const float Pk = BrainOn() ? (TacOf(Team).bCounterPress && LostT[Team] < 4.f ? 1.f : FPFTactics::K(TacOf(Team).Press)) : 0.f;   // v0.19 PRESSING
			Target = SeenG + SafeN(OwnGoal - SeenG) * (7.f - 2.2f * Pk); Urgency = bOldAtmos ? 0.85f : 0.9f;
		}
		else if (!bOldAtmos && !bOurBallDef && Pl.Index == Squeeze)
		{
			// v0.10.3 (play test E09: "little pressing ... 2-3 players closing the ball carrier"): a third man closes the
			// carrier from the side of his nearest team-mate, in the passing lane 4 m off him
			Target = SqueezeAt; Urgency = 0.9f;
		}
		else if (!bOurBallDef && BrainOn()) BrainMark(Pl, Target, Urgency);   // v0.19: the line, his man, or his place (PFTeamBrain.cpp)
		else if (!bOurBallDef && Pl.Setup.Role != EPFRole::FWD && V2(Ball.Pos).X * AttackDir(Team) < 8.f)
		{
			// marking: pick up the nearest attacker in my zone and stay goal-side of him
			const FVector2D OwnGoal = GoalCentre(Team, false);
			int32 Mk = -1; float MB = 14.f * 14.f;
			for (const FPFPlayer& O : P)
				if (O.Team != Team && !O.bSentOff && !O.bKeeper && O.Index != Ball.Owner)
				{
					const float Dd = FVector2D::DistSquared(O.Pos, Target);
					if (Dd < MB) { MB = Dd; Mk = O.Index; }
				}
			if (Mk >= 0) { Target = P[Mk].Pos + SafeN(OwnGoal - P[Mk].Pos) * 1.6f; Urgency = 0.95f; }
			// v0.10.3 (E09): a man on a run is tracked flat out, not jogged after
			if (Mk >= 0 && !bOldAtmos && P[Mk].AtkRun != AR_None && P[Mk].Vel.Size() > 4.f) { Urgency = 1.f; Pl.bSprint = true; Target += P[Mk].Vel * 0.3f; }
		}
		else if (bCalledRun) {}
		else if (bOurBall && !bOldAttack && Pl.AtkRun != AR_None)
		{
			// v0.10 a run: flat out (a check short is a sharp jog), bent along their line until the ball is played
			Target = Pl.AtkRunTo;
			if (Pl.AtkRun == AR_Short) { Urgency = 0.95f; Pl.bSprint = false; } else { Urgency = 1.f; Pl.bSprint = true; }
		}
		else if (bInPoss && bOldAttack && Pl.Setup.Role == EPFRole::FWD)
		{
			// forwards make runs beyond
			Target.X += AttackDir(Team) * 4.f;
			Urgency = 0.75f;
		}
		// the other side's keeper holds the ball: out of his area, all of us (Law 12: he may not be challenged)
		if (KeeperHolding() && P[Ball.Owner].Team != Team)
		{
			const int32 KT = P[Ball.Owner].Team;
			if (InOwnBox(KT, Target)) Target.X = -AttackDir(KT) * (HalfLen - 17.5f);
			if (InOwnBox(KT, Pl.Pos)) { Target.X = -AttackDir(KT) * (HalfLen - 18.5f); Urgency = 1.f; }   // out at once, not a stroll
		}
		// v0.10.3 (play test E09: "most of them are jogging or standing"): a man in his place keeps adjusting it - a slow
		// shuffle of a couple of metres round the spot, so nobody stands still for long while the ball is live
		if (Urgency < 1.f && !bCalledRun) { Target += ShapeDrift(Pl); Urgency = FMath::Min(0.98f, Urgency * (1.f + 0.15f * LevelOf(Team))); }   // (v0.23 cup23: back in shape quicker)
		// runs are timed to stay onside: level with the second-last defender (or the ball) at most, until the pass
		static const bool bNoOnside = FParse::Param(FCommandLine::Get(), TEXT("pfab1"));
		// v0.9.4: an LB-called run is timed too: he bends along the line until the ball is played, then goes (the through
		// ball is played into the space behind it)
		const bool bAtkRunning = bOurBall && Pl.AtkRun != AR_None && Pl.AtkRun != AR_Short;
		if (!bNoOnside && bInPoss && Pl.Index != Ball.Owner && (Urgency < 1.f || bCalledRun || bAtkRunning))
		{
			const int32 Dd = AttackDir(Team);
			const float Line = FMath::Max(SecondLastX(1 - Team, Dd), Ball.Pos.X * Dd);
			const float Gamble = (bCalledRun || bAtkRunning) ? -0.2f : Pl.Setup.Role == EPFRole::FWD ? (bOldAttack ? 1.0f : 0.4f) * FMath::Sin(MatchClock * 2.3f + Pl.Index * 1.7f) : 0.f;
			if (Target.X * Dd > Line - 0.4f + Gamble && Target.X * Dd > 0.f) Target.X = FMath::Max(0.f, Line - 0.4f + Gamble) * Dd;
		}
		// v0.9.4: a through ball played behind them: the defenders have to turn first (no sprint until they have read it and
		// turned, their reactions plus 0.3 s), so a well-timed run gets goal-side of them
		if (!bInPoss && Ball.Owner < 0 && Ball.LastKind == int32(EPFKick::Through) && Ball.LastTeam != Team && Ball.ThroughT < Pl.A.ReactSec + 0.3f) Pl.bSprint = false;
		const FVector2D To = Target - Pl.Pos;
		const float D = To.Size();
		// chasers (presser, pass receiver) stay at full speed right onto the ball; everyone else eases into position
		const bool bChase = Urgency >= 1.f;
		// v0.9.2: once at his spot he stays put until it is 1.5 m away (no stepping back and forth around it)
		// v0.24 steady24: to a place where he waits (a meeting point the ball has not come to yet, the end of a run) he slows down as he gets there;
		// flat out to the last step he ran past it and turned round for it, again and again
		const bool bArrive = bSteady && bChase && (Pl.AtkRun != AR_None || (Pl.Index == Loose && LooseT > 0.35f && FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) > 2.5f));
		if (bArrive)
		{
			Pl.bSettled = Pl.bSettled ? D < 0.5f : D < 0.15f;
			Pl.Wish = Pl.bSettled ? FVector2D::ZeroVector : SafeN(To) * PaceMul * FMath::Min(1.f, FMath::Sqrt(50.f * D) / FMath::Max(1.f, Pl.A.MaxSpeed * (Pl.bSprint ? Pl.A.SprintMul : 1.f)));
			continue;
		}
		if (bChase) Pl.bSettled = false;
		else if (Pl.bSettled && D > 1.5f) Pl.bSettled = false;
		else if (!Pl.bSettled && D < 0.5f) Pl.bSettled = true;
		Pl.Wish = bChase ? (D > 0.25f ? SafeN(To) * PaceMul : FVector2D::ZeroVector) : (Pl.bSettled ? FVector2D::ZeroVector : SafeN(To) * FMath::Clamp(D / 3.f, 0.35f, 1.f) * Urgency);
		if (Pl.bSettled && Ball.Owner != Pl.Index) Pl.Facing = SafeN(FMath::Lerp(Pl.Facing, SafeN(V2(Ball.Pos) - Pl.Pos), 0.03f));
	}
}

// v0.21.2 (balance22): at the slower speed a half holds a fifth less play; the computer shoots sooner, crosses from a little deeper and plays the ball behind a line more readily (2.05 -> 2.55 goals, 9.7 -> 12.0 shots a match)
static bool Bal22() { static const bool b = PF::Ship(TEXT("balance22")); return b; }

void FPFMatch::CarrierAI(FPFPlayer& Pl, float Dt)
{
	if (Play27Move(Pl, Dt)) return;   // v0.27: in the middle of a step-over
	const FVector2D Goal = GoalCentre(Pl.Team, true);
	const float DG = FVector2D::Distance(Pl.Pos, Goal);
	// nearest opponent pressure
	float Near = 99; FVector2D NearPos;
	for (const FPFPlayer& O : P) if (O.Team != Pl.Team) { const float D = FVector2D::Distance(O.Pos, Pl.Pos); if (D < Near) { Near = D; NearPos = O.Pos; } }
	FVector2D Dir = SafeN(Goal - Pl.Pos);
	if (BrainOn())
	{
		// v0.19: a wide man with the touchline in front of him runs at it, not across the pitch into the middle (CUT INSIDE: he
		// comes in from 25 m out); at the corner of the box he turns in on goal
		const EAtkKind Kd = AtkKindOf(Pl); const int32 Aw = AttackDir(Pl.Team); const float Xw = Pl.Pos.X * Aw, Ys = FMath::Sign((float)Pl.Pos.Y);
		const bool bWide = Kd == AK_WM || Kd == AK_WF || Kd == AK_FB || Kd == AK_WB;
		if (bWide && FMath::Abs(Pl.Pos.Y) > 13.f && Xw < HalfLen - (Pl.Setup.Orders.Att == 2 && (Kd == AK_WM || Kd == AK_WF) ? 27.f : 13.f)) Dir = SafeN(FVector2D(Aw * (HalfLen - 9.f), Ys * 26.f) - Pl.Pos, Dir);
	}
	if (Near < 5.f) Dir = SafeN(Dir * 1.f + SafeN(Pl.Pos - NearPos) * 0.6f);
	if (CarrierOneV24(Pl, Dt)) return;   // v0.23.1: through on the keeper: a shot early, round him or over him (PFKeeper24.cpp)
	// commit to a line and change it at a human rate (reactions), not instantly every tick
	if (Pl.AIDir.IsNearlyZero()) Pl.AIDir = Pl.Facing;
	const float Rea = T01(Pl.Setup.Stats.Reactions);
	if (PFAB(41)) Pl.AIDir = SafeN(FMath::Lerp(Pl.AIDir, Dir, FMath::Min(1.f, Dt * (1.5f + 3.5f * Rea))), Dir);   // A/B: the old turn
	else
	{
		// v0.10 bug pass: the line used to be lerped and renormalised, which barely turns a line pointing the opposite way
		// (a lerp of opposite vectors stays on them): a man who took the ball facing his own goal ran on toward it for a second
		// or more, and defenders carried it over their own line (2 own goals and a run of corners in 20 matches). Same pace
		// for small changes, but never slower than 200 deg/s.
		const float Ang = FMath::RadiansToDegrees(FMath::Atan2(FVector2D::CrossProduct(Pl.AIDir, Dir), FVector2D::DotProduct(Pl.AIDir, Dir)));
		const float Turn = FMath::Min(FMath::Abs(Ang), FMath::Max(FMath::Abs(Ang) * FMath::Min(1.f, Dt * (1.5f + 3.5f * Rea)), 200.f * Dt));
		Pl.AIDir = SafeN(Rot(Pl.AIDir, FMath::Sign(Ang) * Turn), Dir);
		// and within 6 m of his own goal line he never runs at it (shielding away from a man used to take him over it)
		const int32 Ad = AttackDir(Pl.Team);
		const float FromLine = (Pl.Pos.X + Ad * HalfLen) * Ad;
		if (FromLine < 6.f && Pl.AIDir.X * Ad < 0.35f) Pl.AIDir = SafeN(FVector2D(Ad * 0.35f, Pl.AIDir.Y + (FMath::Abs(Pl.AIDir.Y) < 0.2f ? -FMath::Sign(Pl.Pos.Y + 0.01f) * 0.6f : 0.f)), Dir);
	}
	Pl.Wish = Pl.AIDir; Pl.bSprint = Near > 3.f && DG > 25.f;
	if (AttackOn() && Pl.bSprint)
	{
		// v0.19.2: he does not run away from his own side: flat out on the break, down the line, or with grass in front of him
		// and men up with him; otherwise at a run he lets them come (QUICK sooner, PATIENT later)
		const int32 Aw = AttackDir(Pl.Team); int32 Up = 0; for (const FPFPlayer& Q : P) if (Q.Team == Pl.Team && Q.Index != Pl.Index && !Q.bSentOff && Q.Pos.X * Aw > Pl.Pos.X * Aw + 2.f) Up++;
		const bool bBreak = WonT[Pl.Team] < 4.f + 1.5f * FPFTactics::K(TacOf(Pl.Team).Tempo), bLine = FMath::Abs(Pl.Pos.Y) > 18.f && Pl.Pos.X * Aw > -5.f;
		static const int32 NeedUp = []() { int32 V = 4; FParse::Value(FCommandLine::Get(), TEXT("pfbup="), V); return V; }();
		const bool bVsP = Bal22() && !Setup.bWatchOnly && (Pl.Team == 0 ? Setup.Away.bHuman : Setup.Home.bHuman);
		if (!bBreak && !bLine && Up < NeedUp - (bVsP ? 2 : 0) - FMath::RoundToInt(FPFTactics::K(TacOf(Pl.Team).Tempo) * 1.5f)) Pl.bSprint = false;
	}
	Pl.AIThink -= Dt;
	if (Pl.Act != EPFAct::None) return;
	if (Pl.AIThink > 0 && DG > 8.5f) return;   // in close he shoots at once, never walks it in
	Pl.AIThink = (Pl.A.ReactSec * 0.6f + Rng.Range(0.05f, 0.25f)) * (1.f - 0.35f * LevelOf(Pl.Team));   // v0.23 cup23
	const float Angle = FMath::Abs(FMath::Atan2(FMath::Abs(Pl.Pos.Y), FMath::Abs(Goal.X - Pl.Pos.X)));
	// a decent sight of goal, not a reflex: closer and better shooters pull the trigger sooner
	// v0.10: with the side's shape and runs the ball reaches the edge of the box more and the carrier is dribbling at a
	// packed box less, so the 11-26 m sight of goal is taken a little more often (real shots average ~16 m; ours were 11)
	static const bool bOldShot = FParse::Param(FCommandLine::Get(), TEXT("pfoldattack")) || PFAB(25);
	const float Mid = bOldShot ? 0.34f : 0.44f, Far = bOldShot ? 0.1f : 0.15f;
	static const float ShK = []() { float V = Bal22() ? 4.2f : BallOn() ? 2.8f : 2.2f; FParse::Value(FCommandLine::Get(), TEXT("pfbshot="), V); return V; }();   // v0.19: the side keeps the ball better and gets to the edge of the box in shape: he shoots when he sees it
	// v0.21.2: against a player the computer got three shots a match to his thirteen: it goes for goal sooner against him, and runs at him with fewer men up
	const bool bVsPad = Bal22() && !Setup.bWatchOnly && (Pl.Team == 0 ? Setup.Away.bHuman : Setup.Home.bHuman);
	static const float VsK = []() { float V = 1.5f; FParse::Value(FCommandLine::Get(), TEXT("pfbvspad="), V); return V; }();
	const float ShM = (BrainOn() ? ShK : 1.f) * (bVsPad ? VsK * (Calm31() ? CalmK(CK_VsPad) : 1.f) : Calm31() && Setup.bWatchOnly ? CalmK(CK_Shot) : 1.f) * (Setup.Mode35 ? Tune35(1, Pl.Team) : 1.f);   // v0.35: they have a go
	const float ShootWill = DG < 7.f ? 1.f : DG < 11.f ? FMath::Min(1.f, 0.6f * ShM) : DG < 18.f ? FMath::Min(0.95f, ShM * Mid * (0.6f + T01(Pl.Setup.Stats.Shooting))) : DG < 26.f ? ShM * ShM * Far * (0.4f + T01(Pl.Setup.Stats.Shooting)) : 0.f;
	// a body in the shooting lane puts most players off (they look for a pass or keep going)
	int32 InLane = 0;
	for (const FPFPlayer& O : P)
		if (O.Team != Pl.Team && !O.bKeeper && !O.bSentOff)
		{
			const FVector2D Rel = O.Pos - Pl.Pos; const FVector2D L = SafeN(Goal - Pl.Pos);
			const float Along = FVector2D::DotProduct(Rel, L);
			if (Along > 0.5f && Along < DG && FMath::Abs(FVector2D::CrossProduct(L, Rel)) < 1.3f) InLane++;
		}
	// bodies in the lane put him off (v0.7): he works an angle or passes; point-blank he shoots anyway
	const float Will = DG < 6.f ? ShootWill : ShootWill * (InLane == 0 ? 1.f : InLane == 1 ? (BrainOn() ? 0.45f : 0.3f) : (BrainOn() ? 0.2f : 0.1f));
	if (Angle < (BrainOn() && DG < 9.f ? 1.25f : 0.85f) && Rng.Unit() < Will)
	{
		StartClip(Pl, TEXT("shot"), EPFKick::Shot);
		// he picks the corner away from the keeper (better finishers more often, and tighter to the post)
		float KY = 0; for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != Pl.Team && !K.bSentOff) KY = K.Pos.Y;
		const float Side = Rng.Unit() < 0.45f + 0.4f * T01(Pl.Setup.Stats.Shooting) ? (KY > 0 ? -1.f : 1.f) : (Rng.Unit() < 0.5f ? -1.f : 1.f);
		Pl.KickAim = Goal + FVector2D(0, Side * Rng.Range(1.2f, GoalHalf - 0.45f)); Pl.KickPower = Rng.Range(0.55f, 1.f); Pl.KickTarget = -1;
		return;
	}
	if (Play27(Pl, Near, DG)) return;   // v0.27: a take-on, a cut-back, an early ball, a switch, a drive (PFPlay27.cpp)
	const bool bPressured = Near < 4.5f;
	static const bool bOldAttack = FParse::Param(FCommandLine::Get(), TEXT("pfoldattack")) || PFAB(22);
	const int32 Ad0 = AttackDir(Pl.Team);
	if (!bOldAttack)
	{
		// v0.10 the cross: wide in the last 30 m with men in the box: the most open of them (far post first), the ball's
		// height and length by the distance (CrossCharge: low and driven near, high and hanging far)
		const float Xa = Pl.Pos.X * Ad0;
		static const float XsX = []() { float V = Bal22() ? 28.f : 24.f; FParse::Value(FCommandLine::Get(), TEXT("pfbcross="), V); return V; }();   // v0.19: crossed from level with the box too, not only from the byline
		if (!PFAB(12) && (Xa > HalfLen - (BrainOn() ? XsX : 17.f) || (bPressured && Xa > HalfLen - 30.f)) && FMath::Abs(Pl.Pos.Y) > 17.f && Rng.Unit() < 0.6f)
		{
			int32 R = -1; float BS = -1e9f;
			for (const FPFPlayer& Q : P)
			{
				if (Q.Team != Pl.Team || Q.Index == Pl.Index || Q.bKeeper || Q.bSentOff) continue;
				if (Q.Pos.X * Ad0 < HalfLen - 20.f || FMath::Abs(Q.Pos.Y) > 18.f) continue;
				float Open = 6.f; for (const FPFPlayer& O : P) if (O.Team != Pl.Team && !O.bSentOff) Open = FMath::Min(Open, (float)FVector2D::Distance(O.Pos + O.Vel * 0.5f, Q.Pos + Q.Vel * 0.8f));
				const float Sc = Open * 2.f + (FMath::Sign(Q.Pos.Y) != FMath::Sign(Pl.Pos.Y) ? 1.5f : 0.f) + Rng.Range(0.f, 2.f);
				if (Sc > BS) { BS = Sc; R = Q.Index; }
			}
			if (R >= 0 && BS > 3.f)
			{
				const FVector2D Aim = P[R].Pos + P[R].Vel * 0.8f;
				const float Dc = FVector2D::Distance(Aim, Pl.Pos);
				StartClip(Pl, TEXT("lob"), EPFKick::Lob);
				Pl.KickTarget = R; Pl.KickPower = 0.8f;
				SetCross(Pl, Aim, FMath::Clamp((Dc - 12.f) / 26.f, 0.15f, 1.f), false);
				return;
			}
		}
		// v0.19.2 the winger (a wide man or a full-back out wide in their half): grass down the line or one man to beat, and he
		// goes; two men on him or nowhere to go and he looks inside. Near the byline with nobody to find yet he keeps it alive
		if (AttackOn() && FMath::Abs(Pl.Pos.Y) > 15.f && Xa > -6.f && Xa < HalfLen - 9.f)
		{
			const EAtkKind Kd = AtkKindOf(Pl); const FPFTactics& Tc = TacOf(Pl.Team);
			if ((Kd == AK_WM || Kd == AK_WF || Kd == AK_FB || Kd == AK_WB) && Tc.Width > 0)
			{
				int32 Men = 0; float Lane = 14.f;
				for (const FPFPlayer& O : P) if (O.Team != Pl.Team && !O.bSentOff)
				{
					const float Al = (O.Pos.X - Pl.Pos.X) * Ad0, La = FMath::Abs(O.Pos.Y - Pl.Pos.Y);
					if (Al > -1.f && Al < 12.f && La < 4.f + 0.25f * Al) { Men++; Lane = FMath::Min(Lane, Al); }
				}
				static const float WgGo = []() { float V = 0.45f; FParse::Value(FCommandLine::Get(), TEXT("pfbwgo="), V); return V; }();
				const float Drib = DribbleSkill(Pl.Setup.Stats) + 0.35f * FMath::Max(0.f, FPFTactics::K(Tc.Width)), Stay = 2.6f + 0.8f * FPFTactics::K(Tc.Width) - 0.6f * FPFTactics::K(Tc.Tempo);
				const bool bGo = Men == 0 || (Men == 1 && CarryAge < Stay && Rng.Unit() < WgGo + 0.45f * Drib);
				if (bGo && !(Near < 1.3f && CarryAge > 1.6f)) { Pl.bSprint = Near > 1.2f; AttDiag[42]++; return; }
			}
		}
		// v0.10 a team-mate on a run: played in (into the space ahead of his run) when he wins the race to it
		// (in the last 30 m only a man clearly nearer goal than him: there he drives at goal himself)
		const int32 Rn = PFAB(11) ? -1 : BestRunner(Pl);
		const bool bRnBetter = Rn >= 0 && (DG > 30.f || FVector2D::Distance(P[Rn].Pos, Goal) < DG - 6.f);
		if (Rn >= 0) DefDiag[27]++;
		if (bRnBetter && Rng.Unit() < 0.55f + 0.4f * T01(Pl.Setup.Stats.Passing))
		{
			float Tt = 0.f; DbgThroughMargin = -9.f;
			ThroughSpace(Pl, P[Rn], Tt);
			static const float ThNeed = []() { float V = Bal22() ? 0.f : 0.05f; FParse::Value(FCommandLine::Get(), TEXT("pfbthru="), V); return V; }();   // v0.19: a higher line leaves room behind it: he plays it when the runner is level in the race
			DefDiag[23]++; if (DbgThroughMargin >= 0.2f) DefDiag[24]++; if (DbgThroughMargin >= 0.f) DefDiag[25]++; if (DbgThroughMargin >= -0.2f) DefDiag[26]++;
			if (DbgThroughMargin >= (BrainOn() ? ThNeed : 0.2f))
			{
				StartClip(Pl, TEXT("pass"), EPFKick::Through);
				Pl.KickTarget = Rn; Pl.KickAim = P[Rn].Pos; Pl.KickPower = 0.75f;
				return;
			}
		}
	}
	// v0.10: with grass ahead of him and nobody on him he drives into it (the side ahead of him keeps; the pass comes when
	// a man closes him down, a runner goes, or he gets near goal)
	bool bSpaceAhead = !bOldAttack && !bPressured && !PFAB(18);
	if (bSpaceAhead)
		for (const FPFPlayer& O : P)
			if (O.Team != Pl.Team && !O.bSentOff)
			{
				const FVector2D Rel = O.Pos - Pl.Pos, Lg = SafeN(Goal - Pl.Pos);
				const float Along = FVector2D::DotProduct(Rel, Lg);
				if (Along > -1.f && Along < 10.f && FMath::Abs(FVector2D::CrossProduct(Lg, Rel)) < 5.f) { bSpaceAhead = false; break; }
			}
	if (BrainOn()) { BrainCarry(Pl, Near); return; }   // v0.19: every man weighed against carrying it (PFTeamBrain.cpp)
	if (bSpaceAhead && Rng.Unit() < 0.65f) return;
	// (v0.10: with men ahead of him there is always someone to give it to; unpressed he plays it half as often as v0.9.9
	// did, so he still carries it - every pass is a chance to lose it)
	const float PassLook = (bOldAttack || PFAB(28)) ? 0.4f : 0.2f;
	if (bPressured || (DG > 30.f && Rng.Unit() < PassLook) || (DG > 18.f && Rng.Unit() < 0.15f))
	{
		const bool bThruLook = Rng.Unit() < 0.3f;
		const int32 R = BestPassTarget(Pl, SafeN(Goal - Pl.Pos) * 0.6f + Pl.Facing * 0.4f, bThruLook);
		if (R >= 0)
		{
			const float D = FVector2D::Distance(P[R].Pos, Pl.Pos);
			// v0.9.4: the AI plays real through balls too: to a forward or midfielder ahead of the ball, with room behind
			// the defence, better passers more often
			const int32 Ad = AttackDir(Pl.Team);
			if (bThruLook && P[R].Setup.Role != EPFRole::DEF && !P[R].bKeeper && (P[R].Pos.X - Pl.Pos.X) * Ad > 3.f && P[R].Pos.X * Ad < HalfLen - 22.f && D < 40.f
				&& Rng.Unit() < 0.35f + 0.5f * T01(Pl.Setup.Stats.Passing))
			{
				StartClip(Pl, TEXT("pass"), EPFKick::Through);
				Pl.KickTarget = R; Pl.KickAim = P[R].Pos; Pl.KickPower = 0.75f;
				return;
			}
			// v0.9.4 (AI pass completion 68%, real ~80%): a ground pass into a shut lane is not played unless he must
			// (a man on him); he carries on and looks again. Long or shut lanes go in the air.
			float Open = 99.f;
			for (const FPFPlayer& O : P)
				if (O.Team != Pl.Team && !O.bSentOff)
				{
					const FVector2D Tl = P[R].Pos - Pl.Pos;
					const float Tt = FMath::Clamp(FVector2D::DotProduct(O.Pos - Pl.Pos, Tl) / FMath::Max(1.f, (float)Tl.SizeSquared()), 0.f, 1.f);
					Open = FMath::Min(Open, (float)FVector2D::Distance(O.Pos, Pl.Pos + Tl * Tt));
				}
			if (Open < 1.2f && Near > 2.2f && D < 30.f) return;
			// v0.10: a ground ball into a lane with a man in it is not played at all (he holds it up or takes his man on);
			// with men ahead of him every press used to find a pass, and a quarter of them were cut out
			if (!bOldAttack && !PFAB(29) && Open < 1.6f && D < 30.f) return;
			// v0.10: unpressed, he only gives it to a man who is free and not behind him (else he keeps driving forward)
			if (!bOldAttack && !PFAB(26) && !bPressured)
			{
				float Mk = 9.f; for (const FPFPlayer& O : P) if (O.Team != Pl.Team && !O.bSentOff) Mk = FMath::Min(Mk, (float)FVector2D::Distance(O.Pos, P[R].Pos));
				if (Mk < 3.f || (P[R].Pos.X - Pl.Pos.X) * Ad < -3.f) return;
			}
			const bool bLob = D > 30.f || (Rng.Unit() < 0.15f);
			StartClip(Pl, bLob ? TEXT("lob") : TEXT("pass"), bLob ? EPFKick::Lob : EPFKick::Pass);
			Pl.KickTarget = R; Pl.KickAim = P[R].Pos + P[R].Vel * 0.6f; Pl.KickPower = 0.6f;
			// v0.10 pass and go: a short forward ball, and he runs on for the return (the one-two)
			if (!bOldAttack && !PFAB(14) && !PFAB(21) && !bLob && D < 22.f && (P[R].Pos.X - Pl.Pos.X) * Ad0 > 2.f && Pl.AtkRunCool <= 0.f && AtkRunCount(Pl.Team) < 2 && Rng.Unit() < 0.45f)
			{
				const float Sd = FMath::Abs(P[R].Pos.Y - Pl.Pos.Y) > 1.f ? -FMath::Sign(P[R].Pos.Y - Pl.Pos.Y) : 1.f;
				StartAtkRun(Pl, AR_PassGo, Pl.Pos + SafeN(FVector2D(Ad0, Sd * 0.8f)) * 13.f, 1.8f);
			}
		}
		else if (!bOldAttack && !PFAB(13) && Near < 3.f && Pl.Pos.X * Ad0 > -15.f && Pl.Pos.X * Ad0 < HalfLen - 30.f && Rng.Unit() < 0.4f)
		{
			// v0.10 recycle: in midfield with nothing on ahead and a man on him - back to a team-mate behind the ball, and
			// go again (never in the last 30 m: there he takes his man on or shoots)
			const int32 B = BestPassTargetCone(Pl, FVector2D(-Ad0, 0), false, 0.2f);
			if (B >= 0)
			{
				StartClip(Pl, TEXT("pass"), EPFKick::Pass);
				Pl.KickTarget = B; Pl.KickAim = P[B].Pos + P[B].Vel * 0.6f; Pl.KickPower = 0.6f;
				AtkDiag[15]++;
			}
		}
	}
}

// v0.16 (owner: "more dramatic saves. I always see the same keeper dive animation. Add the dramatic goalkeeper dives
// more"): the take a dive draws, by the move drawn (W98A "src"): a ball close to him and low is the short step-and-fall,
// further the low dive; at mid height the mid dives; high the high ones; at the edge of his reach the long flat dives; in
// the top corner, at full stretch, or past him the dramatic flights (and the long ones now and then). Never the take he drew
// last time; the dive's own timing is the clip's (gk_dive_low / gk_dive_high), so the match plays out the same.
FName FPFMatch::PickDiveTake(const FPFPlayer& K, bool bHigh, float Z, float Frac, float Speed, bool bOneHand)
{
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("pfolddives"));
	if (bOld || !Sets.IsValidIndex(K.SpriteSet)) return NAME_None;
	const FPFSpriteSet& S = Sets[K.SpriteSet];
	const uint32 H = uint32(K.Index * 7919 + K.ActN * 104729 + int32(MatchClock * 997.f));
	TArray<FName, TInlineAllocator<4>> Cats;
	if (!bHigh)
	{
		// the step-and-fall only for a soft ball close to him; at waist height or further out a real low dive
		if (Frac < 0.35f && Speed < 22.f && Z < 0.7f) Cats = { TEXT("gk_short") };
		else if (Frac < 0.6f && Z < 0.7f) Cats = { TEXT("gk_low"), TEXT("gk_short") };
		else Cats = { TEXT("gk_low") };
	}
	else
	{
		const bool bCorner = Z > 1.65f && Frac > 0.5f;
		if (bOneHand || bCorner || (Frac > 0.8f && Speed > 18.f)) Cats = (H % 4 == 3) ? TArray<FName, TInlineAllocator<4>>{ TEXT("gk_long"), TEXT("gk_dramatic") } : TArray<FName, TInlineAllocator<4>>{ TEXT("gk_dramatic") };
		else if (Frac > 0.75f) Cats = { TEXT("gk_long"), TEXT("gk_dramatic") };
		else if (Z > 1.6f) Cats = { TEXT("gk_high"), TEXT("gk_dramatic") };
		else Cats = { TEXT("gk_mid"), TEXT("gk_high") };
	}
	const FName Family = bHigh ? FName(TEXT("gk_dive_high")) : FName(TEXT("gk_dive_low"));
	const TArray<FName>* Takes = S.AnimTakes.Find(Family);
	if (!Takes || !Takes->Num()) return NAME_None;
	TArray<FName, TInlineAllocator<64>> Pool;
	for (const FName& Tk : *Takes) if (const FPFAnim* A = S.Anims.Find(Tk)) if (Cats.Contains(A->Cat) && A->Ground[1] >= 0) Pool.Add(Tk);
	if (Pool.Num() == 0) for (const FName& Tk : *Takes) Pool.Add(Tk);
	const FName Last = LastDiveTake[K.Team & 1];
	FName Pick = Pool[H % Pool.Num()];
	if (Pick == Last && Pool.Num() > 1) Pick = Pool[(H + 1 + (H >> 8) % (Pool.Num() - 1)) % Pool.Num()];
	LastDiveTake[K.Team & 1] = Pick;
	{ static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("pfdivelog")); if (bLog) { const FPFAnim* A = S.Anims.Find(Pick); UE_LOG(LogPF, Display, TEXT("PFDIVE %s z %.2f reach %.2f speed %.1f%s -> %s (%s)"), bHigh ? TEXT("high") : TEXT("low"), Z, Frac, Speed, bOneHand ? TEXT(" full stretch") : TEXT(""), *Pick.ToString(), A ? *A->Cat.ToString() : TEXT("?")); } }
	return Pick;
}

// v0.17 -pfgkdive2 (owner, 2026-12-05, on the redrawn dives: a dive to screen-right is "literally" the mirror of the one to
// screen-left; "show shadows on the ground", he lands on them, "moved out a little bit more so he lands on the actual
// ground"; "not sliding everywhere or teleporting"). Each take's drawings are anchored on the ground point under his body
// (Tools/coupe/gkdive2.py anchor_pass), so the game moves him along it: Pos, and with it his shadow, the turf he throws up
// and the place he gets up, follows his body. The picture is where it was (the anchor moved, and he moved with it). The save
// is still judged where the old dive had him (DiveVPos), so no save changes. Only in the dive window: he moves from the
// take-off to the landing and is left where he landed (no slide after it; the get-up starts there).
const FPFAnim* FPFMatch::Dive2Take(const FPFPlayer& Pl, FName* OutTake) const
{
	if (!PFGkDive2::On() || Pl.Act != EPFAct::Dive || Pl.DiveDir.IsNearlyZero() || !Sets.IsValidIndex(Pl.SpriteSet)) return nullptr;
	const FString Cl = Pl.Clip.ToString();
	if (!Cl.StartsWith(TEXT("gk_dive_"))) return nullptr;
	const FPFSpriteSet& S = Sets[Pl.SpriteSet];
	const bool bHigh = Cl.Contains(TEXT("high"));
	// = PFPresent's take: one-handed, else the one KeeperAI picked, else by the dive
	FName Take;
	const FPFAnim* A = Pl.bOneHand ? S.FindAnim(bHigh ? TEXT("gk_dive_one_high") : TEXT("gk_dive_one_low"), Pl.Index + Pl.ActN, &Take) : nullptr;
	if (!A && !Pl.KickAnim.IsNone()) { A = S.Anims.Find(Pl.KickAnim); Take = Pl.KickAnim; }
	if (!A) A = S.FindAnim(bHigh ? TEXT("gk_dive_high") : TEXT("gk_dive_low"), int32(FMath::Abs(Pl.DiveDir.X * 977.f + Pl.DiveDir.Y * 613.f)) + Pl.Index, &Take);
	if (OutTake) *OutTake = Take;
	return A && A->Ground[1] > A->Ground[0] && A->D2Path.Num() == A->Ground[1] - A->Ground[0] + 1 ? A : nullptr;
}

// set -> take-off (coordinator, 2026-12-05: "the hand-over from the set/ready stance into the dive takeoff jumps"): called
// where a dive starts, before StartClip, so PoseFor still draws the stance he is in (his set stance or the ready one)
void FPFMatch::Dive2Stance(FPFPlayer& K) const
{
	if (!PFGkDive2::On()) return;
	K.DiveStance = PoseFor(K); K.DiveStanceN = K.ActN + 1;   // StartClip counts the dive in
}

FVector2D FPFMatch::Dive2Ground(const FPFPlayer& Pl, const FVector2D& Tex) const
{
	FPFProjection Pv = SimProj(); Pv.Az *= HeightScale;
	const float T = Pv.Az.Size() * PlayerHeightM / 64.f / FMath::Max(0.25f, Sets.IsValidIndex(Pl.SpriteSet) ? Sets[Pl.SpriteSet].Texels : 1.f);   // atlas units per texel
	return SimProj().ScreenDirToWorld(Tex * T);
}

FVector2D FPFMatch::Dive2Pos(const FPFPlayer& Pl, const FPFAnim& A, bool bRaw) const
{
	const float Fl = DiveFlightFor(Pl), MoveT = DiveMoveFor(Pl);
	const bool bRight = SimProj().DirToScreen(Pl.DiveDir).X >= 0.f;
	auto At = [&](float T0) -> FVector2D
	{
		const float T = FMath::Clamp(T0, 0.f, Fl);
		if (A.Off22 >= 0 && A.Sx.Num() > A.Ground[1])
		{
			// v0.21 gkdive22: drawn for this side of the screen, anchored under his pelvis. He goes as his legs push him in the
			// drawings (his feet stay where they are until they leave the grass), then as much further or less far as the dive needs
			const int32 N = A.Ground[1] - A.Ground[0] + 1; const float X = T / Fl * N, Q = FMath::Clamp(X - 0.5f, 0.f, float(N - 1));
			const int32 Q0 = FMath::FloorToInt(Q), Q1 = FMath::Min(Q0 + 1, N - 1);
			const float Up = FMath::Clamp((X - A.Off22) / FMath::Max(1.f, float(N - A.Off22)), 0.f, 1.f), Toff = Fl * A.Off22 / N;
			const float Tot = Pl.A.KeeperReach * Fl / MoveT - A.Sx[A.Ground[1]];
			FVector2D W = Pl.DivePos0 + Pl.DiveDir * (FMath::Lerp(A.Sx[A.Ground[0] + Q0], A.Sx[A.Ground[0] + Q1], Q - Q0) + Tot * Up);
			if (Pl.DiveMeetT > 0.f) W += Pl.DiveMeet * (Pl.DiveMeetT > Toff + 0.04f ? FMath::Clamp((T - Toff) / (Pl.DiveMeetT - Toff), 0.f, 1.f) : FMath::Min(1.f, T / Pl.DiveMeetT));
			const float Bt = FMath::Clamp(T / (0.5f * Fl), 0.f, 1.f);
			return W + Pl.DivePush * (T / Fl) + Pl.DiveBlend * (1.f - Bt * Bt * (3.f - 2.f * Bt));
		}
		// the old travel, at its pace, stopped where he lands (it used to slide on for 0.08 s)
		FVector2D W = Pl.DivePos0 + Pl.DiveDir * Pl.A.KeeperReach * (T / MoveT);
		// the take's ground point between the frame centres as PFPresent shows them (Spread: frame Ground[0] + k for k/n .. (k+1)/n
		// of the flight), mirrored for screen-right
		const int32 N = A.D2Path.Num();
		const float Q = FMath::Clamp(T / Fl * N - 0.5f, 0.f, float(N - 1));
		const int32 Q0 = FMath::FloorToInt(Q), Q1 = FMath::Min(Q0 + 1, N - 1);
		FVector2D Gp = FMath::Lerp(A.D2Path[Q0], A.D2Path[Q1], Q - Q0);
		if (bRight) Gp.X = -Gp.X;
		W += Dive2Ground(Pl, Gp);
		if (bRight)
		{
			// the mirror keeps the glove's height on the screen, the goal line does not: toward screen-right the ball he reaches
			// (half a metre ahead of him times the dive's progress, the save's own lead, DiveZ high) is this much lower and to the
			// right of where the mirrored glove is, so he goes that much further (mostly along the line, a little out)
			FPFProjection Pv = SimProj(); Pv.Az *= HeightScale;
			const float Pg = T / MoveT;
			W += SimProj().ScreenDirToWorld(FVector2D(2.f * Pl.DiveZ * Pv.Az.X * FMath::Min(1.f, Pg / 0.7f), -2.f * 0.5f * Pg * SimProj().Ay.Y));
			// and where the ball is met (gkdive2.py --meet): on the takes whose mirrored glove would be further from the ball than
			// today's screen-right, he goes that much nearer it over the flight (the push below still keeps him out of the net)
			W += Dive2Ground(Pl, A.D2MeetR) * (T / Fl);
		}
		// set -> take-off (Dive2Begin): from the stance's place onto the take's own, eased (smoothstep) over the first half of the flight
		const float Bt = FMath::Clamp(T / (0.5f * Fl), 0.f, 1.f);
		if (Pl.DiveMeetT > 0.f) W += Pl.DiveMeet * FMath::Min(1.f, T / Pl.DiveMeetT);   // v0.19.5: the gloves on the ball
		return W + Pl.DivePush * (T / Fl) + Pl.DiveBlend * (1.f - Bt * Bt * (3.f - 2.f * Bt));
	};
	const FVector2D W = At(Pl.ActT);
	if (bRaw || !Pl.bKeeper) return W;
	// v0.17 integration (v017-anim-moves' keeper test dives every take from 0.5 m off his line): some takes' ground point (his
	// shadow, where he stands) swings toward the net in the flight (back gk_dive_low_09: 0.86 m, to 0.33 m behind the line),
	// which DivePush (his lying body at the landing) does not see. He is held 3 cm short of the line (GkSettle's clamp): what
	// the path has gone past it by so far in the flight is taken off, so he goes along the line instead, and lands that much
	// further out. A path that never reaches it (every approved film: 0.9 m off his line) is not touched.
	const float Gx = GoalCentre(Pl.Team, false).X, Sg = Gx >= 0.f ? 1.f : -1.f, Lim = FMath::Abs(Gx) - 0.03f;
	const float Te = FMath::Clamp(Pl.ActT, 0.f, Fl);
	float Ov = Sg * float(W.X) - Lim;
	for (int32 k = 0; k < 24; ++k) Ov = FMath::Max(Ov, Sg * float(At(Te * k / 24.f).X) - Lim);
	return Ov > 0.f ? W - FVector2D(Sg * Ov, 0.f) : W;
}

// v0.19.5 (play test: "the ball goes past his legs while the gloves reach the other way"; measured over the matches: his gloves
// were drawn 40 to 97 texels from the ball as he saved it, and a man is 90 tall). The save is judged where it always was; what
// changes is the path he is drawn on: where the ball will be as it crosses him is known all through the flight, and so is the
// drawing he will be in then, so he goes that much less or more along his line, and that much higher off the grass, and his
// gloves are there when the ball is. One that beats him passes just beyond his fingers.
void FPFMatch::DiveMeetBall(FPFPlayer& K, const FPFAnim& A) const
{
	static const bool bOn = PF::Ship(TEXT("meet195"));
	if (!bOn || bOldAtmos || Ball.Owner >= 0 || Ball.LastTeam == K.Team || !Sets.IsValidIndex(K.SpriteSet)) return;
	const float Vx = Ball.Vel.X, Fl = DiveFlightFor(K), MoveT = DiveMoveFor(K);
	const bool bPast = Ball.bBeatsKeeper && Ball.LastKind == int32(EPFKick::Shot);
	// when: the save's own rule (TickPlayers) run ahead on the ball's flight and his judged dive; a ball that beats him: as it crosses him
	float Tr = -1.f;
	if (!bPast)
	{
		const FVector2D Lead = K.DiveDir.X == 0.f ? SafeN(K.DiveDir) : K.DiveDir;
		const float R = Ball.bSaved ? 0.95f : 0.66f, Rz = K.Clip.ToString().Contains(TEXT("high")) ? 2.6f : 1.4f, Sp = V2(Ball.Vel).Size();
		FVector2D Vp = K.DiveVPos;
		for (float T = 0.f; T < 0.9f; T += 1.f / 120.f)
		{
			const float Pg = FMath::Clamp((K.ActT + T) / MoveT, 0.f, 1.f);
			const FVector2D Bo = Vp + Lead * 0.5f * Pg, Bp(Ball.Pos.X + Ball.Vel.X * T, Ball.Pos.Y + Ball.Vel.Y * T);
			const float Z = Ball.Pos.Z + Ball.Vel.Z * T - 0.5f * G * T * T, D = FVector2D::Distance(Bo, Bp);
			if (D < R && Z < Rz && (D < 0.28f || FVector2D::DotProduct(V2(Ball.Vel), Bo - Bp) <= Sp * 0.12f)) { Tr = T; break; }
			if (Pg < 1.f) Vp += K.DiveDir * K.A.KeeperReach / MoveT / 120.f;
		}
	}
	if (Tr < 0.f)
	{
		const float Dx = K.DiveVPos.X - Ball.Pos.X;
		if (FMath::Abs(Vx) < 3.f || Dx * Vx <= 0.f) return;   // past him, or not coming: what was worked out stands
		Tr = Dx / Vx;
	}
	const float Tc = K.ActT + Tr;
	if (Tr > 0.8f || Tc > Fl + 0.30f || Tc < 0.05f) return;
	const float Cap = Tc > Fl + 0.10f ? 0.f : 120.f;   // how high: to the top corner; not at all for one that comes when he is down
	const FVector Bc(Ball.Pos.X + Vx * Tr, Ball.Pos.Y + Ball.Vel.Y * Tr, FMath::Max(0.11f, float(Ball.Pos.Z + Ball.Vel.Z * Tr) - 0.5f * G * Tr * Tr));
	FName Take; if (!Dive2Take(K, &Take)) return;
	const FPFSpriteSet& S = Sets[K.SpriteSet]; const bool bRight = SimProj().DirToScreen(K.DiveDir).X >= 0.f;
	const int32 N = A.D2Path.Num(), Fk = FMath::Clamp(int32(Tc / Fl * N), 0, N - 1);
	const FName Ps(*(FPFSpriteSet::AnimFrame(Take, A.Ground[0] + Fk).ToString() + (bRight ? TEXT("_dr") : TEXT("_dl"))));
	if (!S.Has(Ps)) return;
	FPFPlayer Q = K; Q.ActT = FMath::Min(Tc, Fl); Q.DiveMeet = FVector2D::ZeroVector; Q.DiveMeetT = 0.f;
	const FVector2D Wq = Dive2Pos(Q, A);
	FPFProjection Pv = SimProj(); Pv.Az *= HeightScale; const float Tex = Pv.Az.Size() * PlayerHeightM / 64.f / FMath::Max(0.25f, S.Texels);
	FVector2D E = (Pv.ToAtlas(Bc) - SimProj().GroundToAtlas(Wq)) / Tex - GkHoldAt(S, Ps, EPFDir::S, false);
	if (bPast) E.X -= bRight ? 20.f : -20.f;   // a glove short
	if (E.Size() > 130.f) E *= 130.f / E.Size();
	// along his goal line as far as puts the gloves under the ball, and the rest of it up off the grass; if that would put him
	// in the ground, he goes there over the grass instead
	const FVector2D Ln = (SimProj().GroundToAtlas(FVector2D(Wq.X, Wq.Y + 1.f)) - SimProj().GroundToAtlas(Wq)) / Tex;
	const float Al = FMath::Abs(Ln.X) > 1e-3f ? E.X / Ln.X : 0.f, Rest = E.Y - Ln.Y * Al;
	K.DiveMeetT = FMath::Min(Tc, Fl);
	if (Rest <= 0.f && -Rest <= Cap) { K.DiveLift = -Rest; K.DiveMeet = FVector2D(0.f, Al); }
	else if (Rest <= 0.f) { K.DiveLift = Cap; K.DiveMeet = Dive2Ground(K, E + FVector2D(0.f, Cap)); }
	else { K.DiveLift = 0.f; K.DiveMeet = Dive2Ground(K, E); }
	// once more with it on: the goal line holds his path (Dive2Pos), so some of it may have gone
	Q.DiveMeet = K.DiveMeet; Q.DiveMeetT = K.DiveMeetT;
	const FVector2D E2 = E - (SimProj().GroundToAtlas(Dive2Pos(Q, A)) - SimProj().GroundToAtlas(Wq)) / Tex + FVector2D(0.f, K.DiveLift);
	if (E2.Size() > 2.f && FMath::Abs(Ln.X) > 1e-3f) { const float A2 = FMath::Clamp(E2.X / Ln.X, -1.5f, 1.5f); K.DiveMeet.Y += A2; K.DiveLift = FMath::Clamp(K.DiveLift - (E2.Y - Ln.Y * A2), 0.f, Cap); }
}

// how high off his path he is drawn now: up to the ball as it comes, then down under his own weight
float FPFMatch::DiveLiftNow(const FPFPlayer& K) const
{
	if (K.Act != EPFAct::Dive || K.DiveLift <= 0.f || K.DiveMeetT <= 0.f || K.DiveP0N != K.ActN) return 0.f;
	float T0 = 0.f;   // v0.21 gkdive22: not before his feet have left the grass
	if (const FPFAnim* A = Dive2Take(K)) if (A->Off22 >= 0) { T0 = DiveFlightFor(K) * A->Off22 / (A->Ground[1] - A->Ground[0] + 1); if (K.DiveMeetT < T0 + 0.04f) T0 = 0.f; }
	if (K.ActT <= K.DiveMeetT) return K.DiveLift * FMath::Sin(0.5f * PI * FMath::Max(0.f, K.ActT - T0) / (K.DiveMeetT - T0));
	const float Fall = FMath::Clamp(FMath::Sqrt(K.DiveLift * 0.0027f), 0.14f, 0.30f);   // (a texel is some 2 cm of him)
	return K.DiveLift * FMath::Max(0.f, 1.f - FMath::Square((K.ActT - K.DiveMeetT) / Fall));
}

const FPFAnim* FPFMatch::Dive2Begin(FPFPlayer& Pl)
{
	const FPFAnim* A = Dive2Take(Pl);
	if (!A || Pl.DiveP0N == Pl.ActN) return A;
	Pl.DiveP0N = Pl.ActN; Pl.DivePos0 = Pl.DiveVPos = Pl.Pos; Pl.DivePush = FVector2D::ZeroVector; Pl.DiveMeet = FVector2D::ZeroVector; Pl.DiveMeetT = Pl.DiveLift = 0.f;
	// where he will lie, and the end of him nearest the net (its ground point, the take's D2Ext): kept 0.1 m out of the goal
	FPFPlayer Q = Pl; Q.ActT = DiveFlightFor(Pl);
	const FVector2D Land = Dive2Pos(Q, *A, true);   // (the line's hold, Dive2Pos, only moves him further out)
	const bool bRight = SimProj().DirToScreen(Pl.DiveDir).X >= 0.f;
	const float Gx = GoalCentre(Pl.Team, false).X, Sg = Gx >= 0.f ? 1.f : -1.f;
	const float Xn = Land.X + Dive2Ground(Pl, A->D2Ext[(bRight ? 2 : 0) + (Sg > 0.f ? 0 : 1)]).X;
	const float Over = Sg * Xn - (FMath::Abs(Gx) - 0.1f);
	if (Over > 0.f) Pl.DivePush = FVector2D(-Sg * Over, 0.f);
	// set -> take-off: the take-off frame starts where the stance he was drawn in left him on the screen (his planted foot when
	// both drawings stand, else his body's centre: the hand-over v017-anim-moves measures), then eases onto the take's own place
	// over the first half of the flight (Dive2Pos), before the ball is met. At most 1.5 m, never behind his goal line.
	// v0.17 merge (with v017-anim-moves): the stance was drawn off his position by that branch's pins (GkPin: his planted foot
	// held; GkLinePin and GkLineHold: his drawing kept short of his goal line, GkDrawPos), so the take-off starts where the stance
	// was drawn, pins included (Tex less the pin), and the pins are spent: in the dive window nothing pins him (GkSettle leaves a
	// dive with a ground path to Dive2Pos)
	Pl.DiveBlend = FVector2D::ZeroVector;
	FName Take; Dive2Take(Pl, &Take);
	const FName TakeOff(*(FPFSpriteSet::AnimFrame(Take, A->Ground[0]).ToString() + (bRight ? TEXT("_dr") : TEXT("_dl"))));
	FVector2D Tex = FVector2D::ZeroVector;
	if (!(Pl.DiveStanceN == Pl.ActN && Sets[Pl.SpriteSet].D2Handover(Pl.DiveStance, TakeOff, Tex))) Tex = FVector2D::ZeroVector;
	Tex -= Pl.GkPin + Pl.GkLinePin;
	FVector2D B = Dive2Ground(Pl, -Tex);
	if (Pl.bKeeper && FMath::Abs(Pl.Pos.X) <= HalfLen) B.X -= (Pl.Pos.X >= 0.f ? 1.f : -1.f) * Pl.GkLineHold;
	FVector2D Draw0 = Pl.DivePos0 + Dive2Ground(Pl, Pl.GkPin + Pl.GkLinePin);   // (the reel's test line: where the stance was drawn)
	if (Pl.bKeeper && FMath::Abs(Pl.Pos.X) <= HalfLen) Draw0.X -= (Pl.Pos.X >= 0.f ? 1.f : -1.f) * Pl.GkLineHold;
	Pl.GkPin = Pl.GkLinePin = FVector2D::ZeroVector; Pl.GkLineHold = 0.f;
	if (!B.IsNearlyZero(1e-4f))
	{
		if (B.Size() > 1.5f) B = B.GetSafeNormal() * 1.5f;
		const float Lim = FMath::Abs(Gx) - 0.03f;
		B.X = FMath::Clamp(B.X, -Lim - Pl.DivePos0.X, Lim - Pl.DivePos0.X);
		Pl.DiveBlend = B;
	}
	if (Pl.Index == GKReelWho)
		UE_LOG(LogPF, Display, TEXT("PFGKD2B stance %s takeoff %s blend %.3f %.3f pos0 %.3f %.3f draw0 %.3f %.3f"), Pl.DiveStanceN == Pl.ActN ? *Pl.DiveStance.ToString() : TEXT("-"), *TakeOff.ToString(), Pl.DiveBlend.X, Pl.DiveBlend.Y, Pl.DivePos0.X, Pl.DivePos0.Y, Draw0.X, Draw0.Y);
	return A;
}

void FPFMatch::KeeperAI(FPFPlayer& K, float Dt)
{
	if (K.Act == EPFAct::Dive) return;
	const FVector2D Goal = GoalCentre(K.Team, false);
	const FVector2D BallG = V2(Ball.Pos);
	if (Ball.Owner == K.Index && GkPlay25(K, Dt)) return;   // v0.25 gkdist25 (PFRun25.cpp)
	if (Ball.Owner == K.Index && !bKeeperHands && !PFAB(6))
	{
		// at his feet (outside the area, or a back-pass): play it like an outfielder, quickly and safely
		K.Wish = FVector2D::ZeroVector;
		K.AIThink -= Dt;
		if (K.AIThink <= 0 && K.Act == EPFAct::None && !KeeperOut(K, false))   // v0.23 gkdist23
		{
			const int32 R = BestPassTarget(K, FVector2D(AttackDir(K.Team), 0), false);
			float Near = 99; for (const FPFPlayer& O : P) if (O.Team != K.Team && !O.bSentOff) Near = FMath::Min(Near, (float)FVector2D::Distance(O.Pos, K.Pos));
			if (R >= 0 && Near > 6.f && FVector2D::Distance(P[R].Pos, K.Pos) < 30.f) { StartClip(K, TEXT("pass"), EPFKick::Pass); K.KickTarget = R; K.KickAim = P[R].Pos; K.KickPower = 0.6f; }
			else { StartClip(K, TEXT("lob"), EPFKick::Clear); K.KickAim = FVector2D(AttackDir(K.Team) * Rng.Range(0.f, 20.f), Rng.Range(-22.f, 22.f)); K.KickPower = 1.f; K.KickTarget = -1; }
		}
		return;
	}
	if (Ball.Owner == K.Index)
	{
		// in his hands: hold a moment (opponents may not challenge him), then throw or kick it out of his hands
		K.Wish = FVector2D::ZeroVector;
		K.AIThink -= Dt;
		if (K.AIThink <= 0 && K.Act == EPFAct::None && !KeeperOut(K, true))   // v0.23 gkdist23
		{
			const int32 R = BestPassTarget(K, FVector2D(AttackDir(K.Team), 0), false);
			if (R >= 0 && FVector2D::Distance(P[R].Pos, K.Pos) < 30.f) { StartClip(K, TEXT("gk_throw"), EPFKick::Throw); K.KickTarget = R; K.KickAim = P[R].Pos; K.KickPower = 0.6f; }
			else { StartClip(K, TEXT("gk_punt"), EPFKick::Punt); K.KickAim = FVector2D(AttackDir(K.Team) * Rng.Range(-5.f, 15.f), Rng.Range(-18.f, 18.f)); K.KickPower = 1.f; K.KickTarget = -1; }
		}
		return;
	}
	// v0.23.1 gkcross24: a ball in the air near his goal (not a strike at it): catch it, punch it or stay (PFKeeper24.cpp)
	if (Cross24() && K.Act == EPFAct::None && Phase == EPFPhase::Play)
	{
		const bool bAtGoal = Ball.LastTeam != K.Team && (Ball.LastKind == int32(EPFKick::Shot) || Ball.LastKind == int32(EPFKick::Chip) || Ball.LastKind == int32(EPFKick::Volley) || (Ball.LastKind == int32(EPFKick::Header) && Ball.Vel.X * FMath::Sign(Goal.X) > 5.f && FVector2D::Distance(BallG, Goal) < 20.f));
		if (!bAtGoal && KeeperCross24(K, Dt)) return;
	}
	// shot coming? predict where it crosses the line
	const float VX = Ball.Vel.X;
	const bool bToward = (Goal.X > 0 && VX > 4.f) || (Goal.X < 0 && VX < -4.f);
	if (Ball.Owner < 0 && bToward && FMath::Abs(Ball.Pos.X - Goal.X) < 35.f && K.Act == EPFAct::None)
	{
		float TimeTo = (K.Pos.X - Ball.Pos.X) / VX;
		float Y = Ball.Pos.Y + Ball.Vel.Y * TimeTo;
		float Z = Ball.Pos.Z + Ball.Vel.Z * TimeTo - 0.5f * G * TimeTo * TimeTo;
		// v0.16: the grass now slows a rolling ball hard (PFBallPhys::Surface), so the straight-line guess had him dive before a
		// low shot got there: he reads it off the ball's real path (PredictBall: drag, the grass, bounces) when it reaches him.
		// One that dies before it reaches his line is not a shot to dive at. -pfoldroll: the straight line.
		static const bool bOldRollK = FParse::Param(FCommandLine::Get(), TEXT("pfoldroll")) || FParse::Param(FCommandLine::Get(), TEXT("pfoldkeepread"));
		if (!bOldRollK && PathPos.Num() > 1)
		{
			const float S0 = FMath::Sign((float)(PathPos[0].X - K.Pos.X));
			TimeTo = 99.f;
			for (int32 k = 1; k < PathPos.Num(); ++k)
				if (FMath::Sign((float)(PathPos[k].X - K.Pos.X)) != S0)
				{
					const float Da = (float)(PathPos[k - 1].X - K.Pos.X), Db = (float)(PathPos[k].X - K.Pos.X);
					const float Fr = FMath::Abs(Da - Db) > 1e-4f ? Da / (Da - Db) : 0.f;
					const FVector Xp = FMath::Lerp(PathPos[k - 1], PathPos[k], Fr);
					TimeTo = (k - 1 + Fr) * PathDt; Y = Xp.Y; Z = Xp.Z;
					break;
				}
		}
		if (TimeTo > 0 && TimeTo < 1.8f)
		{
			float Off = Y - K.Pos.Y;
			// v0.10 bug pass: a penalty's keeper picks his side as it is struck (SetPieceLaunch / Kick roll PenGuess and decide
			// bBeatsKeeper from it); he used to read the ball and dive the right way even when the roll said he went the wrong
			// way and was beaten. Now he goes where he guessed, at once (no reading time from 11 m).
			const bool bPenDive = PenShotT >= 0.f && K.Team != Ball.LastTeam && Ball.LastKind == int32(EPFKick::Shot);
			if (bPenDive)
			{
				if (PenGuess != PenWent) Off = PenGuess == 0 ? 0.f : float(PenGuess) * 2.2f - (K.Pos.Y - GoalCentre(K.Team, false).Y);
				if (K.ReactWait >= 0.f) K.ReactWait = -1.f;
			}
			// v0.9.2 (owner: "the goalkeepers are diving way too soon"): only at a real goal-bound shot, and timed: he
			// reads it (KeeperReact), shuffles across while it travels, and leaves the ground just in time to get there
			// as the ball does (the dive covers his reach in DiveMoveT), not the moment he has read it
			const bool bShotKind = Ball.LastKind == int32(EPFKick::Shot) || Ball.LastKind == int32(EPFKick::Volley) || Ball.LastKind == int32(EPFKick::Header)
				|| Ball.LastKind == int32(EPFKick::Chip) || FMath::Abs(VX) > 14.f;
			bool bOnTarget = FMath::Abs(Y) < GoalHalf + 1.f && InOwnBox(K.Team, K.Pos) && bShotKind;
			// v0.23.1 gkout24: out in his area he judges it where it crosses the goal line, not where it passes him; one over his reach he runs back for
			if (Out24() && bShotKind && !bPenDive && PathPos.Num() > 1)
			{
				const float Sg = FMath::Sign((float)Goal.X); bool bIn = false; float Yl = 0.f;
				for (int32 k = 1; k < PathPos.Num(); ++k) if (PathPos[k].X * Sg >= HalfLen - 0.1f) { Yl = PathPos[k].Y; bIn = FMath::Abs(Yl) < GoalHalf + 0.45f && PathPos[k].Z < GoalH + 0.4f; break; }
				if (!bIn && PathPos.Last().X * Sg < HalfLen - 0.1f && PathPos.Last().X * Sg > HalfLen - 2.2f)   // (the path stops short of the line when its next step lies beyond it)
				{
					const FVector& L1 = PathPos.Last(); const FVector& L0 = PathPos[PathPos.Num() - 2]; const float St = float((L1.X - L0.X) * Sg), F = St > 0.05f ? float(HalfLen - L1.X * Sg) / St : 99.f;
					if (F < 1.6f) { Yl = float(L1.Y + (L1.Y - L0.Y) * F); bIn = FMath::Abs(Yl) < GoalHalf + 0.45f && L1.Z + (L1.Z - L0.Z) * F < GoalH + 0.4f; }
				}
				bOnTarget = bIn && InOwnBox(K.Team, K.Pos) && FMath::Abs(Y - K.Pos.Y) < K.A.KeeperReach + 1.6f;
				if (bIn && Z > 2.75f && TimeTo > 0.15f && FMath::Abs(K.Pos.X - Goal.X) > 1.2f)
				{
					const FVector2D Bk = FVector2D(Goal.X - Sg * 0.7f, FMath::Clamp(Yl, -GoalHalf, GoalHalf)) - K.Pos;
					K.GkWindT = FMath::Min(K.GkWindT, 0.f) - Dt;   // (counts down from the strike: he has to see that it is going over him, and turn)
					if (K.GkWindT > -(0.24f + K.A.KeeperReact)) return;
					K.bSprint = false; K.Wish = SafeN(Bk); K.ReactWait = 0.f; K.bSettled = false;
					return;
				}
			}
			if (bOnTarget && !bPenDive && MateFirst24(K, TimeTo)) { bOnTarget = false; K.ReactWait = 0.f; }   // v0.24 mateball24
			if (bOnTarget && bShotKind && !bPenDive && K.ReactWait >= 0.f && KeeperFling24(K, Off, Z, TimeTo)) return;   // v0.24
			if (bOnTarget && K.ReactWait == 0 && TimeTo < 1.6f) K.ReactWait = Aim24() && Ball.bSaved ? FMath::Max(0.01f, FMath::Min(K.A.KeeperReact * 0.5f, TimeTo * 0.25f)) : K.A.KeeperReact * (Ball.bSaved ? 0.5f : 1.f);   // > 0: reading it
			if (K.ReactWait > 0) { K.ReactWait -= Dt; if (K.ReactWait <= 0) K.ReactWait = -1.f; }  // -1: read, waiting for the moment
			// v0.9.5 (ISS: the CPU keeper leaves the ground 0.23-0.35 s before the ball arrives, a high dive a little sooner)
			const float MoveT = Z > 1.3f ? 0.53f : 0.37f;
			const float Need = FMath::Abs(Off) < 0.45f ? 0.12f : FMath::Min(0.45f, MoveT * FMath::Clamp(FMath::Abs(Off) / FMath::Max(K.A.KeeperReach, 0.5f), 0.45f, 1.f) + 0.04f);
			if (K.ReactWait < 0 && bOnTarget && TimeTo > Need)
			{
				K.Wish = FVector2D(0, FMath::Sign(Off)) * FMath::Clamp(FMath::Abs(Off) / 4.f, 0.f, 0.45f);   // set feet, a short shuffle (he dives for the rest)
				return;
			}
			if (K.ReactWait < 0)
			{
				K.ReactWait = 0;
				if (bOnTarget)
				{
					const bool bRight = (Off * (Goal.X > 0 ? -1 : 1)) > 0;  // keeper's right while facing the pitch
					const bool bHigh = Z > 1.3f;
					// v0.9.3 (owner: "a lot of the saves are just him standing straight up"): only a ball straight at him is
					// caught standing; anything else is a dive
					if (FMath::Abs(Off) < (Z > 1.5f && !bOldAtmos ? 0.9f : 0.45f)) { StartClip(K, bHigh ? TEXT("gk_catch_high") : TEXT("gk_catch")); K.Act = EPFAct::Dive; K.DiveDir = FVector2D::ZeroVector; }
					else
					{
						const FName C = bHigh ? (bRight ? TEXT("gk_dive_high_R") : TEXT("gk_dive_high_L")) : (bRight ? TEXT("gk_dive_low_R") : TEXT("gk_dive_low_L"));
						Dive2Stance(K);   // v0.17 -pfgkdive2: the stance he dives from (the take-off carries on from it)
						StartClip(K, C); K.Act = EPFAct::Dive; Diag[8]++; UE_LOG(LogPF, Verbose, TEXT("PF dive %s at %.1f"), *C.ToString(), MatchClock);
						// v0.9.5: he dives to where the ball will be (a little past it), not always his full reach: a full-length
						// dive at a ball 2.6 m away carried his hands a metre beyond it (ISS: 2.0-2.8 m dives, hands at the ball)
						K.DiveDir = FVector2D(0, FMath::Sign(Off)) * FMath::Clamp((FMath::Abs(Off) + 0.3f) / FMath::Max(K.A.KeeperReach, 0.5f), 0.25f, 1.f);
						K.DiveZ = Z;   // v0.17 -pfgkdive2: the height he dives for (Dive2Pos)
						if (Dive30() && FMath::Abs(Off) > 0.3f * K.A.KeeperReach && TopSlowCool <= 0.f) { TopSlowT = 0.55f; TopSlowCool = 5.f; }   // v0.30: from up there a dive is over before it is seen
						{ static const bool bSlow = PF::Ship(TEXT("topslow")); if (bSlow && BallOn() && Z > 1.5f && FMath::Abs(Off) > 0.55f * K.A.KeeperReach && TopSlowCool <= 0.f) { TopSlowT = 0.34f; TopSlowCool = 10.f; } }
						if (Ball.bSaved) { BallDiag[9]++; if (Z > 1.5f && FMath::Abs(Off) > 0.55f * K.A.KeeperReach) BallDiag[10]++; }
						// v0.11.4: at full stretch, or already beaten, he goes with one hand
						K.bOneHand = !bOldAtmos && (FMath::Abs(K.DiveDir.Y) >= 0.9f || (Ball.bBeatsKeeper && Ball.LastKind == int32(EPFKick::Shot)));
						// v0.16: the take drawn, by the shot's height, how far he has to go and its pace (drawing only)
						K.KickAnim = PickDiveTake(K, bHigh, Z, FMath::Abs(Off) / FMath::Max(K.A.KeeperReach, 0.5f), Ball.Vel.Size(), K.bOneHand || (Ball.bBeatsKeeper && Ball.LastKind == int32(EPFKick::Shot)));
					}
					K.Facing = FVector2D(-FMath::Sign(Goal.X), 0);
				}
			}
			if (bOnTarget || bPenDive || !Out24()) return;   // v0.23.1: a through ball or a loose ball rolling his way is not a shot to wait for
		}
	}
	K.ReactWait = 0;
	if (Out24() && KeeperOut24(K, Dt)) return;   // v0.23.1 (PFKeeper24.cpp)
	// positioning: on the line between ball and goal centre, coming out a little
	const float Dist = FVector2D::Distance(BallG, Goal);
	FVector2D Spot = Goal + SafeN(BallG - Goal) * (BrainOn() && Dist > 50.f ? FMath::Min(6.f + (Dist - 50.f) * (AttackOn() ? 0.27f : 0.15f), AttackOn() ? 17.f : 11.f) : FMath::Clamp(Dist * 0.12f, 1.f, 6.f));   // v0.19: the line plays higher, so he stands higher behind it
	Spot.Y = FMath::Clamp(Spot.Y, -GoalHalf, GoalHalf);
	// rush a loose ball in the box
	if (Ball.Owner < 0 && Dist < 15.f && FMath::Abs(BallG.Y) < 18.f && Ball.Pos.Z < 1.f)
	{
		// v0.16: a ball rolling loose (it slows and stops now, and their men go for it on its path): he races them to where
		// he meets it on its path, and goes only if he gets there first and it is still in his area - the old rule (nearer to
		// where it is now than they are) sent him out for balls their runners reached first, and they scored past him
		static const bool bOldLooseK = FParse::Param(FCommandLine::Get(), TEXT("pfoldloose"));
		if (bOldLooseK || PathPos.Num() == 0)
		{
			float Opp = 1e9;
			for (const FPFPlayer& O : P) if (O.Team != K.Team && !O.bSentOff) Opp = FMath::Min(Opp, (float)FVector2D::Distance(O.Pos, BallG));
			if (FVector2D::Distance(K.Pos, BallG) < Opp * 0.8f) Spot = BallG;
		}
		else
		{
			FVector2D At; float Tk = 99.f;
			if (InterceptFor(K, At, Tk, K.A.KeeperReact + 0.05f, 2.2f) && InOwnBox(K.Team, At))
			{
				float To = 99.f;
				for (const FPFPlayer& O : P)
				{
					if (O.Team == K.Team || O.bSentOff || O.Act == EPFAct::Fall) continue;
					FVector2D A2; float T2 = 99.f;
					InterceptFor(O, A2, T2, O.A.ReactSec * 0.5f, 1.4f); To = FMath::Min(To, T2);
				}
				if (Tk < To - 0.1f) Spot = At;
			}
		}
	}
	// an opponent running at goal with the ball: come off the line to narrow the angle, and smother at his feet
	bool bCharge = false;
	if (Ball.Owner >= 0 && P[Ball.Owner].Team != K.Team && Dist < 16.f)
	{
		Spot = Goal + SafeN(BallG - Goal) * FMath::Clamp(Dist - 1.2f, 1.f, Dist < 9.f ? 7.f : 4.f);
		bCharge = Dist < 9.f;
		K.AIThink -= Dt;
		if (FVector2D::Distance(K.Pos, BallG) < 1.4f && K.AIThink <= 0 && K.Act == EPFAct::None)
		{
			K.AIThink = 0.45f;
			const float Kee = T01(K.Setup.Stats.Keeping);
			FPFPlayer& O = P[Ball.Owner];
			StartClip(K, bOldAtmos ? TEXT("gk_catch") : TEXT("gk_smother")); K.Act = EPFAct::Dive; K.DiveDir = SafeN(BallG - K.Pos) * 0.3f;
			if (InOwnBox(K.Team, BallG) && Rng.Unit() < 0.3f + 0.5f * Kee - O.A.TouchDist * 0.04f)
			{
				GiveKeeperHands(K); O.NoTouch = 0.6f;
				if (!bOldAtmos) K.ActLen = 0.95f;   // v0.11.4: down on the ball, then up with it
				SetBanner(TEXT("SAVE!"), 0.8f); Sfx.Add(TEXT("catch")); Diag[2]++;
			}
			return;
		}
	}
	// v0.9.8 (real football: the keeper is the last defender): a through ball into the space in front of him, within 22 m
	// of goal - if he gets there 0.2 s before the runner he sprints out and claims it; else he sets a few metres off his line
	if (Ball.Owner < 0 && Ball.LastKind == int32(EPFKick::Through) && Ball.LastTeam != K.Team && P.IsValidIndex(Ball.LastTouch)
		&& P.IsValidIndex(P[Ball.LastTouch].KickTarget) && FVector2D::Distance(Ball.ThroughAim, Goal) < 26.f)
	{
		const FPFPlayer& Rn = P[P[Ball.LastTouch].KickTarget];
		const FVector2D Meet = ThroughMeet(Rn);
		const float Tk = FVector2D::Distance(K.Pos, Meet) / FMath::Max(1.f, K.A.MaxSpeed * 0.85f) + K.A.ReactSec * 0.5f;
		const float Trn = FVector2D::Distance(Rn.Pos, Meet) / FMath::Max(1.f, RunnerSpeed(Rn, Rn.BoostT > 0.f));
		// v0.10.5 (play test B13: a keeper caught 20 m out, outside his box, with his goal empty): he sweeps only inside
		// his box and only when clearly first (0.35 s); outside it he leaves the ball to his defenders
		const bool bOldSweep = bOldAtmos;
		if (bOldSweep ? (Tk + 0.2f < Trn && FVector2D::Distance(Meet, Goal) < 22.f) : (Tk + 0.35f < Trn && InOwnBox(K.Team, Meet))) { Spot = Meet; bCharge = true; }
		else if (!bCharge) Spot = Goal + SafeN(BallG - Goal) * FMath::Clamp(Dist - 1.f, 1.f, 5.f);
	}
	const FVector2D To = Spot - K.Pos;
	if (BallOn())
	{
		// v0.19.3: on his spot he stands, and goes again once it is a step away (he took it up in half-steps: stand, walk,
		// stand, walk, several times a second)
		const float Td = To.Size(), Go = Dist < 26.f ? 0.6f : 1.1f;
		if (bCharge) K.bSettled = false; else if (K.bSettled) K.bSettled = Td < Go; else if (Td < 0.2f) K.bSettled = true;
		K.Wish = K.bSettled || Td < 0.05f ? FVector2D::ZeroVector : SafeN(To) * (bCharge ? 1.f : FMath::Clamp(Td / 3.f, 0.2f, 1.f));
		if (K.bSettled) { const FVector2D Fb = SafeN(BallG - K.Pos); const float An = FMath::RadiansToDegrees(FMath::Atan2(FVector2D::CrossProduct(K.Facing, Fb), FVector2D::DotProduct(K.Facing, Fb))); K.Facing = SafeN(Rot(K.Facing, FMath::Clamp(An, -720.f * Dt, 720.f * Dt)), Fb); }
		return;
	}
	K.Wish = To.Size() > 0.3f ? SafeN(To) * (bCharge ? 1.f : FMath::Clamp(To.Size() / 3.f, 0.f, 1.f)) : FVector2D::ZeroVector;
	if (To.Size() < 0.5f) K.Facing = SafeN(BallG - K.Pos);
}

// ------------------------------------------------------------------------------------------------ movement
void FPFMatch::StartClip(FPFPlayer& Pl, FName Clip, EPFKick Kick)
{
	const FPFClip& C = PFClips::Get(Clip);
	Pl.Act = EPFAct::Clip; Pl.Clip = Clip; Pl.ActT = 0; Pl.ActLen = C.Length() / Pl.A.AnimRate;
	Pl.PendingKick = Kick; Pl.bEventFired = false;
	Pl.KickKind = Kick; Pl.KickAnim = NAME_None; Pl.TurnT = 0.f;
	// v0.10 bug pass: a parried dive cut short by a restart (PlaceForRestart clears Act without OnActEnd) left bRestAdded set,
	// and his next dive was timed and drawn as a parry (PresentPose: the short get-up) even when he missed it
	Pl.bRestAdded = false;
	Pl.bOneHand = false; ++Pl.ActN;
	Pl.ActLen += GkRiseTime(Pl);   // v0.17 anim-moves: a keeper's tip or parry drawn ending on the grass gets up after it
	// v0.11.4 sim count (PFSIM acts): how often the newer actions come up
	Diag[56] += Clip == TEXT("gk_punch"); Diag[57] += Clip == TEXT("gk_smother"); Diag[58] += Clip == TEXT("volley"); Diag[59] += Clip == TEXT("bicycle"); Diag[60] += Clip == TEXT("header_dive");
}

void FPFMatch::MovePlayers(float Dt)
{
	for (FPFPlayer& Pl : P)
	{
		if (Pl.bSentOff) continue;
		Pl.HopT = FMath::Max(0.f, Pl.HopT - Dt);
		// actions
		if (Pl.Act != EPFAct::None)
		{
			if (Pl.Act == EPFAct::Clip && Pl.KickAnim.IsNone()) Pl.KickAnim = ChooseKickAnim(Pl);   // its aim and target are set by now
			Pl.ActT += Dt;
			const FPFClip& C = PFClips::Get(Pl.Clip);
			if (!Pl.bEventFired && C.EventIndex >= 0)
			{
				int32 Idx = 0; C.At(Pl.ActT * Pl.A.AnimRate, &Idx);
				if (Idx >= C.EventIndex)
				{
					Pl.bEventFired = true;
					if (Pl.PendingKick != EPFKick::None) FireKick(Pl);
				}
			}
			if (Pl.Act == EPFAct::Slide)
			{
				// v0.8: the pad's slide reaches further and catches the man less (owner: "slides don't work"); AI slides keep
				// v0.7's contact rules (A/B: the generous version halved the AI's goals)
				const bool bPadSlide = Pl.Index == Human && !Setup.bWatchOnly;
				Pl.Vel *= FMath::Exp(-Dt * 3.4f);   // ~2 m: a short, sharp ISS slide (0.3 s), then on the ground
				if (Pl.ActT < 0.4f && Pl.Vel.Size() > 2.f && FMath::FRand() < 0.55f) SpawnDust(Pl.Pos + Pl.Facing * 0.3f, -Pl.Facing, 1, Pl.Vel.Size() * 0.35f);
				// slide hits the ball
				if (Pl.ActT < 0.02f) { Pl.bWonBallThisSlide = false; Pl.bRestAdded = false; }
				// v0.10 (owner: "after an action ends, they need to rest"): a slide that won nothing lies flat 0.25 s longer
				if (!Pl.bRestAdded && !Pl.bWonBallThisSlide && Pl.ActT * Pl.A.AnimRate >= 0.44f) { Pl.bRestAdded = true; Pl.ActLen += 0.25f / Pl.A.AnimRate; }
				if (Pl.ActT < 0.42f && Ball.Pos.Z < 0.6f && !KeeperHolding() && FVector2D::Distance(Pl.Pos + Pl.Facing * (bPadSlide ? 0.8f : 0.7f), V2(Ball.Pos)) < (bPadSlide ? 1.1f : 0.95f) && Ball.Owner != Pl.Index)
				{
					// v0.11.4: with three red crosses even a slide that gets the ball off him is a foul
					if (bPadSlide && !bOldAtmos && FoulX >= 3 && Phase == EPFPhase::Play && P.IsValidIndex(Ball.Owner) && P[Ball.Owner].Team != Pl.Team)
					{
						FPFPlayer& O = P[Ball.Owner];
						O.Act = EPFAct::Fall; O.Clip = TEXT("fall"); O.ActT = 0; O.ActLen = PFClips::Get(O.Clip).Length();
						FoulX = 0; FoulXT = 0.f; Foul(Pl, O); return;
					}
					Pl.bWonBallThisSlide = true;
					if (Ball.Owner >= 0) { FPFPlayer& Bo = P[Ball.Owner]; Bo.NoTouch = 0.6f; if (!Bo.bKeeper && Bo.Vel.Size() > 1.5f) Bo.HopT = 0.36f; }   // v0.19.4: he hops the tackler's leg (he stood bolt upright)
					Ball.Owner = -1; Ball.Vel = FVector(SafeN(Pl.Facing + FVector2D(Rng.Range(-0.4f, 0.4f), Rng.Range(-0.4f, 0.4f))) * Rng.Range(5.f, 9.f), 0.5f);
					Ball.LastTouch = Pl.Index; Ball.LastTeam = Pl.Team; Pl.NoTouch = 0.4f; if (Fix26()) Ball.LastKind = 16;   // v0.26: off a tackle
				}
				// or the man (foul-free arcade fall for now)
				for (FPFPlayer& O : P)
					if (O.Team != Pl.Team && !O.bSentOff && O.Act == EPFAct::None && FVector2D::Distance(O.Pos, Pl.Pos + Pl.Facing * 0.6f) < 0.75f && Pl.ActT < 0.38f)
					{
						// sliding into a keeper who holds the ball is always a foul (he may not be challenged)
						if (O.bKeeper && KeeperHolding() && Ball.Owner == O.Index && Phase == EPFPhase::Play) { O.Act = EPFAct::Fall; O.Clip = TEXT("fall"); O.ActT = 0; O.ActLen = PFClips::Get(O.Clip).Length(); Foul(Pl, O); return; }
						O.Act = EPFAct::Fall; O.Clip = TEXT("fall"); O.ActT = 0; O.ActLen = PFClips::Get(O.Clip).Length(); O.Vel *= 0.3f;
						const bool bHadBall = Ball.Owner == O.Index || FVector2D::Distance(O.Pos, V2(Ball.Pos)) < 2.5f;
						if (Ball.Owner == O.Index) { Ball.Owner = -1; }
						// man before ball (or from behind) is a foul; a clean ball-first slide is not
						const bool bBehind = FVector2D::DotProduct(O.Facing, Pl.Facing) > 0.5f;
						const bool bFoul = !Pl.bWonBallThisSlide && bHadBall && Phase == EPFPhase::Play && Rng.Unit() < (bBehind ? (bPadSlide ? 0.85f : 0.9f) : (bPadSlide ? 0.35f : 0.6f));
						// v0.11.4 (owner: "it'll come up with a red X. And once you get 3 red X's, then it becomes an actual guarantee
						// foul on the next slide tackle"): the pad side's bad slides are let go three times
						if (bPadSlide && !bOldAtmos)
						{
							if (FoulX >= 3 && Phase == EPFPhase::Play) { FoulX = 0; FoulXT = 0.f; Foul(Pl, O); return; }
							if (bFoul) { ++FoulX; FoulXT = 1.5f; SetBanner(FoulX >= 3 ? FString(TEXT("LAST WARNING")) : FString::Printf(TEXT("WARNING %d OF 3"), FoulX), 1.f); Sfx.Add(TEXT("crowd_ooh")); }
						}
						else if (bFoul) { Foul(Pl, O); return; }
					}
			}
			if (Pl.Act == EPFAct::Dive && Out24() && Pl.Clip == TEXT("gk_smother")) GkSmother24(Pl, Dt);   // v0.23.1: at the man's feet
			else if (Pl.Act == EPFAct::Dive)
			{
				const float MoveT = Pl.DiveDir.IsNearlyZero() ? DiveMoveT : DiveMoveFor(Pl);
				const float Prog = FMath::Clamp(Pl.ActT / MoveT, 0.f, 1.f);
				// v0.9.4 (save test: balls 0.3-0.5 m from a diving keeper went in): he already travels along the dive (below),
				// so the hands lead the body by half a metre, not by his whole reach a second time
				const FVector2D Lead = (Pl.DiveDir.X == 0.f && !Pl.DiveDir.IsZero()) ? SafeN(Pl.DiveDir) : Pl.DiveDir;   // v0.9.5: a side dive's length is in DiveDir; the hands still lead by half a metre
				// v0.17 -pfgkdive2: he is drawn (and stands) on his take's ground path (Dive2Pos); the save is judged where the old dive has him
				const FPFAnim* D2 = Dive2Begin(Pl);
				FVector2D& VP = D2 ? Pl.DiveVPos : Pl.Pos; if (D2) DiveMeetBall(Pl, *D2);
				const FVector2D Body = VP + Lead * 0.5f * Prog;
				(void)Prog;
				const float ReachZ = (Pl.Clip.ToString().Contains(TEXT("high")) || Pl.Clip == TEXT("gk_catch_high")) ? 2.6f : 1.4f;
				const bool bBeaten = Ball.bBeatsKeeper && Ball.LastKind == int32(EPFKick::Shot) && Ball.LastTeam != Pl.Team;   // v0.9.6: fingertips short
				// v0.19.3: a fast ball is met where it passes his hands, not from the moment it is within a metre of them (it turned in the air in front of him)
				const bool bAtHands = !BallOn() || Pl.DiveDir.IsNearlyZero() || FVector2D::Distance(Body, V2(Ball.Pos)) < 0.28f || FVector2D::DotProduct(V2(Ball.Vel), Body - V2(Ball.Pos)) <= V2(Ball.Vel).Size() * 0.12f;
				if (!bBeaten && bAtHands && Ball.Owner < 0 && Pl.NoTouch <= 0 && FVector2D::Distance(Body, V2(Ball.Pos)) < (Pl.DiveDir.IsZero() ? 1.3f : Ball.bSaved && Ball.LastTeam != Pl.Team ? 0.95f : 0.66f) && Ball.Pos.Z < ReachZ)
				{
					const float Speed = Ball.Vel.Size();
					// v0.9.5 (ISS: 6 of 6 balls a keeper got to were held, and after a catch he goes down on it): a ball he
					// reaches is mostly held; a fierce one or a weak keeper still spills it
					const bool bTipIt = !bOldAtmos && Pl.DiveDir.IsNearlyZero() && Ball.Pos.Z > 1.5f && Speed > 14.f;   // v0.11.4: a hard one rising at him goes over the bar
					const bool bCatch = !Pl.bOneHand && !bTipIt && InOwnBox(Pl.Team, Body) && Speed < 18.f + 12.f * T01(Pl.Setup.Stats.Keeping) && Rng.Unit() < (0.6f + 0.35f * T01(Pl.Setup.Stats.Keeping)) * (BallOn() && !Pl.DiveDir.IsNearlyZero() ? FMath::Clamp(1.35f - 0.95f * FMath::Abs((float)Pl.DiveDir.Y), 0.35f, 1.f) : 1.f);   // v0.19.3: the further he has to fly, the less he holds it
						if (bCatch) { GiveKeeperHands(Pl); SetBanner(TEXT("SAVE!"), 1.0f); Sfx.Add(TEXT("catch")); Diag[10]++; }
						else
						{
							Ball.LastKind = 18;
							const bool bStand = Pl.DiveDir.IsNearlyZero() && !bOldAtmos;
							const float Gx = GoalCentre(Pl.Team, false).X, Dg = FMath::Abs(Gx - Ball.Pos.X);
							if (SaveBehind(Pl) || PalmWide25(Pl)) {}   // v0.19.3: over the bar or round the post (PFOnBall.cpp); v0.25 gkreb25: past the post from further out
							else if (Pl.bOneHand)   // v0.11.4: one hand pushes it wide of the post
								Ball.Vel = FVector(-Ball.Vel.X * 0.15f, FMath::Sign(Pl.DiveDir.Y) * FMath::Max(7.f, FMath::Abs(Ball.Vel.Y) * 0.5f), 2.5f);
							else if (bStand && Ball.Pos.Z > 1.5f && Dg > 0.3f && Dg < 4.f && Ball.Pos.X * FMath::Sign(Gx) < FMath::Abs(Gx))
							{
								// v0.11.4: tipped over the bar (clears it by half a metre): a corner
								const float Vx = FMath::Min(7.f, Dg / 0.16f), Tb = Dg / Vx;
								Ball.Vel = FVector(FMath::Sign(Gx) * Vx, 0.f, (2.95f - Ball.Pos.Z) / Tb + 0.5f * G * Tb);
								Pl.Clip = TEXT("gk_tip"); Pl.ActT = 0.f; Diag[61]++; Pl.ActLen = PFClips::Get(Pl.Clip).Length() + GkRiseTime(Pl);
							}
							else
							{
								// v0.16: the grass stops a parried ball now, and their men chase it: a diving keeper palms it out wide on
								// his side, toward the post he dived to, not back into the six-yard box (-pfoldbounce: back out at 35%)
								static const bool bOldParry = FParse::Param(FCommandLine::Get(), TEXT("pfoldbounce"));
								const float PSide = !Pl.DiveDir.IsNearlyZero() ? FMath::Sign(Pl.DiveDir.Y) : (FMath::Abs(Ball.Pos.Y - GoalCentre(Pl.Team, false).Y) > 0.2f ? FMath::Sign(Ball.Pos.Y - GoalCentre(Pl.Team, false).Y) : 1.f);
								if (bOldParry) Ball.Vel = FVector(-Ball.Vel.X * 0.35f, Ball.Vel.Y * 0.4f + Pl.DiveDir.Y * 5.f, 3.f);
								else Ball.Vel = FVector(-Ball.Vel.X * (0.22f - 0.05f * Reb25K()), PSide * FMath::Max(6.5f + 1.5f * Reb25K(), FMath::Abs(Ball.Vel.Y) * 0.5f + 3.f + 1.2f * Reb25K()), 3.f);   // v0.25 gkreb25: wider, and less of it back in front of the goal
								if (bStand) SpillAway25(Pl, Ball.Vel);   // v0.25 spill25
								if (bStand) { Pl.Clip = TEXT("gk_parry"); Pl.ActT = 0.f; Diag[62]++; Pl.ActLen = PFClips::Get(Pl.Clip).Length() + GkRiseTime(Pl); }
							}
						SetBanner(TEXT("SAVE!"), 1.0f); Sfx.Add(TEXT("crowd_ooh")); Diag[10]++;
					}
					if (Ball.bSaved) BallDiag[bCatch ? 11 : 14]++; Ball.bSaved = false;
					Ball.LastTouch = Pl.Index; Ball.LastTeam = Pl.Team; Pl.NoTouch = 0.4f;
					if (!Pl.DiveDir.IsNearlyZero()) OnDiveTouch(Pl, bCatch);   // v0.10: his time down depends on the outcome (PFPresent.cpp)
				}
				if (Prog < 1.f) VP += Pl.DiveDir * Pl.A.KeeperReach / MoveT * Dt;
				const float FlT = DiveFlightFor(Pl);
				if (D2 && Pl.ActT - Dt <= FlT) Pl.Pos = Dive2Pos(Pl, *D2);   // moved to the landing, then left there (the get-up is not touched)
				if (Pl.ActT - Dt < FlT && Pl.ActT >= FlT && !Pl.DiveDir.IsNearlyZero()) SpawnDust(Pl.Pos, Pl.DiveDir, Dive30() ? 24 : 10, Dive30() ? 3.4f : 2.5f);   // he lands
				if (Dive30() && Pl.ActT >= FlT && Pl.ActT < FlT + 0.36f && FMath::Abs(Pl.DiveDir.Y) > 0.1f)   // v0.30: and slides on over the grass
				{
					Pl.Pos.Y = FMath::Clamp(Pl.Pos.Y + FMath::Sign(Pl.DiveDir.Y) * 2.6f * (1.f - (Pl.ActT - FlT) / 0.36f) * Dt, -HalfWid, HalfWid); if (FMath::FRand() < Dt * 40.f) SpawnDust(Pl.Pos, Pl.DiveDir, 1, 1.6f);
				}
				Pl.Vel = FVector2D::ZeroVector;
			}
			if (Pl.ActT >= Pl.ActLen)
			{
				OnActEnd(Pl);   // v0.10: follow-through and rest bookkeeping (PFPresent.cpp)
				Pl.Act = EPFAct::None; Pl.PendingKick = EPFKick::None;
			}
		}
		if (Pl.Act == EPFAct::Slide || Pl.Act == EPFAct::Fall || Pl.Act == EPFAct::Dive || Pl.Act == EPFAct::Celebrate)
		{
			if (Pl.Act == EPFAct::Fall) Pl.Vel *= FMath::Exp(-Dt * 5.f);
			if (Pl.Act == EPFAct::Celebrate) { Pl.Vel *= FMath::Exp(-Dt * 1.2f); }
			Pl.Pos += Pl.Vel * Dt;
			continue;
		}
		const bool bKicking = Pl.Act == EPFAct::Clip && !Pl.bEventFired && Pl.PendingKick != EPFKick::None;
		float MaxV = Pl.A.MaxSpeed * (Pl.bSprint ? Pl.A.SprintMul : 1.f) * (Pl.bKeeper ? 0.85f : 1.f);
		const bool bOnBall = Ball.Owner == Pl.Index;
		static const bool bOldDrib = FParse::Param(FCommandLine::Get(), TEXT("pfoldread"));
		// v0.16: an elite dribbler (control and agility) runs with it at his full pace; a poor one at 0.86 of it (AI 0.79 .. 0.84)
		if (bOnBall) MaxV *= bOldDrib ? ((Pl.Index == Human && !Setup.bWatchOnly) ? 0.86f + 0.1f * (1.f - FMath::Clamp(Pl.A.TouchDist / 3.5f, 0.f, 1.f)) : 0.8f)
			: ((Pl.Index == Human && !Setup.bWatchOnly) ? 0.84f + 0.16f * DribbleSkill(Pl.Setup.Stats) : 0.76f + 0.08f * DribbleSkill(Pl.Setup.Stats));   // v0.11.3: a glued dribbler keeps more pace; v0.9: ISS dribbles at ~0.97x the run; the pad's man at 0.93x
		if (bKicking) MaxV *= (Pl.PendingKick == EPFKick::Shot ? 0.55f : 0.8f);
		// v0.9.4 through-ball burst: top speed and (twice the gain) acceleration while the ball he is chasing travels
		const bool bBoost = Pl.BoostT > 0.f && !bOnBall;
		float AccelNow = Pl.A.Accel;
		if (bBoost)
		{
			// (capped at 13.5 m/s: a flyer's burst is electric, not cartoon)
		static const bool bOldBurst = FParse::Param(FCommandLine::Get(), TEXT("pfoldpace"));   // v0.10.5: the burst capped at 10.8 m/s (play test: 12 m/s runs)
		MaxV = FMath::Max(Pl.A.MaxSpeed * Pl.A.SprintMul, FMath::Min(Pl.A.MaxSpeed * Pl.A.SprintMul * Pl.BoostMul, bOldBurst ? 13.5f : 11.8f)); AccelNow *= 1.f + 2.f * (Pl.BoostMul - 1.f);
			if (Pl.Vel.Size() > Pl.A.MaxSpeed && FMath::FRand() < Dt * 7.f) SpawnDust(Pl.Pos, -SafeN(Pl.Vel), 1, 1.2f);   // cosmetic (own random numbers)
		}
		FVector2D Wish = Pl.Wish;
		if (Wish.SizeSquared() > 1.f) Wish = SafeN(Wish);
		// v0.24 boxedge24: their keeper has it in his hands and the stick points into his area: the pad's man stops at the line (he was put
		// out and walked in again, turning round every tick)
		static const bool bEdge = PF::Ship(TEXT("boxedge24"));
		if (bEdge && !Pl.bKeeper && KeeperHolding() && P[Ball.Owner].Team != Pl.Team && !Wish.IsNearlyZero() && !InOwnBox(P[Ball.Owner].Team, Pl.Pos))
		{
			const int32 Kt = P[Ball.Owner].Team; const float Ax = Wish.X > 0.f ? 0.6f : -0.6f, Ay = Wish.Y > 0.f ? 0.6f : -0.6f;
			if (FMath::Abs(Wish.X) > 0.01f && InOwnBox(Kt, Pl.Pos + FVector2D(Ax, 0.f))) Wish.X = 0.f;
			if (FMath::Abs(Wish.Y) > 0.01f && InOwnBox(Kt, Pl.Pos + FVector2D(0.f, Ay))) Wish.Y = 0.f;
			if (Wish.SizeSquared() < 0.04f) Wish = FVector2D::ZeroVector;
		}
		Wish = KeepOff25(Pl, Apart24(Pl, Wish));   // v0.24, v0.25
		{ static const bool bAud = FParse::Param(FCommandLine::Get(), TEXT("pfposeaudit")); if (bAud) SteerAudit(Pl, Wish, Dt); }
		if (Pl.Act == EPFAct::Clip && (Pl.Clip == TEXT("bicycle") || (Pl.Clip == TEXT("header_dive") && Pl.ActT > 0.25f))) Wish = FVector2D::ZeroVector;   // v0.11.4: he is on the grass
		// v0.17 anim-moves: a keeper's punch, catch, gather and kick or throw from his hands are drawn in place (their steps are
		// in the drawing, and the next take starts where it leaves him: GkSettle), so the game holds him still meanwhile
		if (Pl.bKeeper && Pl.Act == EPFAct::Clip && !GkOldMotion() && (Pl.Clip == TEXT("gk_punch") || Pl.Clip == TEXT("gk_catch") || Pl.Clip == TEXT("gk_catch_high")
			|| Pl.Clip == TEXT("gk_pickup") || Pl.Clip == TEXT("gk_throw") || Pl.Clip == TEXT("gk_punt"))) { Wish = FVector2D::ZeroVector; Pl.Vel = FVector2D::ZeroVector; }
		// v0.17: the overhead kick meets the ball BikeLead after he went up for it (his feet over his head: volley_01's contact)
		if (Pl.Act == EPFAct::Clip && Pl.Clip == TEXT("bicycle") && !Pl.bEventFired && Pl.ActT >= BikeLead && Pl.PendingKick == EPFKick::None)
		{
			Pl.bEventFired = true; Pl.NoTouch = 1.f;
			if (Phase == EPFPhase::Play && Ball.Owner < 0 && Ball.Pos.Z > 0.9f && Ball.Pos.Z < 2.8f && FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) < 1.4f)
			{
				Shots[Pl.Team]++; LastShotTeam = Pl.Team;
				Kick(Pl, EPFKick::Shot, Pl.KickAim, 0.5f, -1);
			}
		}
		// v0.11.4: the punch lands 0.25 s after he went for it: away from goal and out to the side
		if (Pl.Act == EPFAct::Clip && Pl.Clip == TEXT("gk_punch") && !Pl.bEventFired && Pl.ActT >= 0.25f)
		{
			Pl.bEventFired = true;
			if (Phase == EPFPhase::Play && Ball.Owner < 0 && Ball.Pos.Z > 0.9f && Ball.Pos.Z < 3.f && FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) < 1.7f)
			{
				const float Side = FMath::Abs(Ball.Pos.Y) > 1.f ? FMath::Sign(Ball.Pos.Y) : (Rng.Unit() < 0.5f ? -1.f : 1.f);
				const FVector2D Out = SafeN(FVector2D(AttackDir(Pl.Team), Side * Rng.Range(0.4f, 1.1f))) * Rng.Range(12.f, 16.f);
				Ball.Vel = FVector(Out, Rng.Range(4.f, 6.f));
				if (Cross24()) { const FVector Pv = PunchWay24(Pl); if (!Pv.IsNearlyZero()) Ball.Vel = Pv; }   // v0.24 punch24
				Ball.LastTouch = Pl.Index; Ball.LastTeam = Pl.Team; Ball.LastKind = 18; Ball.bBeatsKeeper = false; Ball.Curl = 0.f; Pl.NoTouch = 0.5f;
				Sfx.Add(TEXT("kick_pass")); Sfx.Add(TEXT("crowd_ooh"));
			}
		}
		// Arcade movement: the body goes where the stick points straight away (no drifting sideways). Talent shows in how
		// much speed survives a sharp cut, how fast the top speed comes, and how fast the body turns to face the new way.
		const bool bQk28 = FeelOn(F_Quick) && PadMan(Pl); if (bQk28) AccelNow = AccelNow * 1.25f + 5.f;   // v0.28: off the mark sooner
		const bool bFlow28 = FeelOn(F_Flow) && PadMan(Pl);
		float Speed = Pl.Vel.Size();
		const float WantSpeed = Wish.IsNearlyZero() ? 0.f : MaxV * Wish.Size();
		if (!Wish.IsNearlyZero())
		{
			FVector2D Want = SafeN(Wish); const FVector2D Asked = Want;
			// v0.28 FLOW: at a run he bends round to the new way over a tenth of a second or two and keeps his pace, instead of snapping to it; a
			// turn right back is still planted
			const bool bBend = bFlow28 && Speed > 2.5f && FVector2D::DotProduct(Pl.Vel / Speed, Want) > -0.35f;
			if (bBend)
			{
				const FVector2D Dn = Pl.Vel / Speed; const float Off = FMath::RadiansToDegrees(FMath::Atan2(FVector2D::CrossProduct(Dn, Want), FVector2D::DotProduct(Dn, Want)));
				const float Mx = Pl.A.TurnRate * 0.42f * FMath::Clamp(1.3f - Speed * 0.05f, 0.7f, 1.2f) * Dt, Go = FMath::Clamp(Off, -Mx, Mx);
				Want = Rot(Dn, Go); Speed *= 1.f - FMath::Abs(Go) / 90.f * (0.22f - 0.14f * Pl.A.TurnKeep);
			}
			else if (Speed > 0.05f)
			{
				const float Cos = FVector2D::DotProduct(Pl.Vel / Speed, Want);
				const float K = FMath::Clamp((Cos + 1.f) * 0.5f, 0.f, 1.f);
				const bool bPad = Pl.Index == Human && !Setup.bWatchOnly;   // arcade cuts for the controlled player: most of the speed survives
				float Keep = bPad ? FMath::Max(Pl.A.TurnKeep, 0.72f + 0.25f * Pl.A.TurnKeep) * (bOnBall ? 0.92f : 1.f) : Pl.A.TurnKeep * (bOnBall ? 0.75f : 1.f);
				// v0.16: the pad's dribbler cuts by his agility and control (0.72 of his pace kept by a poor one .. 0.95 by the best)
				if (bPad && bOnBall && !bOldDrib) Keep = 0.72f + 0.23f * DribbleSkill(Pl.Setup.Stats);
				// v0.9 (owner: movement "doesn't feel good"): an about-turn is no longer free; the pad's man plants and
				// goes back from about a third of his speed (agile players keep more)
				if (bPad && Cos < -0.3f) Keep = FMath::Min(Keep, 0.25f + 0.25f * Pl.A.TurnKeep);
				if (Cos < 0.92f) Speed *= FMath::Lerp(Keep, 1.f, K * K);
			}
			if (!bKicking)
			{
				const float Ang = FMath::RadiansToDegrees(FMath::Atan2(FVector2D::CrossProduct(Pl.Facing, Want), FVector2D::DotProduct(Pl.Facing, Want)));
				const float MaxTurn = Pl.Index == Human && !Setup.bWatchOnly ? 360.f : Pl.A.TurnRate * Dt;   // v0.9.3: the pad's man faces the stick's direction at once (true 8-way)
				Pl.Facing = SafeN(Rot(Pl.Facing, FMath::Clamp(Ang, -MaxTurn, MaxTurn))); (void)Asked;
			}
			Speed = Speed < WantSpeed ? FMath::Min(WantSpeed, Speed + AccelNow * Dt) : FMath::Max(WantSpeed, Speed - 32.f * Dt);
			// the pad's man runs where he faces once he has turned most of the way (no moonwalking through a turn)
			const bool bPadMove = Pl.Index == Human && !Setup.bWatchOnly && !bKicking;
			const FVector2D MoveDir = Want;   // v0.9.3: straight along the chosen direction (no curve through a turn); a reversal still costs speed
			(void)bPadMove;
			Pl.Vel = (bKicking ? SafeN(Pl.Vel, Want) : MoveDir) * Speed;
		}
		else
		{
			Speed = FMath::Max(0.f, Speed - (bQk28 ? 46.f : 30.f) * Dt);   // stop in about a quarter of a second
			Pl.Vel = SafeN(Pl.Vel, Pl.Facing) * Speed;
		}
		Pl.Pos += Pl.Vel * Dt;
		Pl.Stride += Speed * Dt;
		// keepers shuffle facing the ball (they never turn their back on play), and face up the pitch with it in their hands
		if (Pl.bKeeper && Pl.Act == EPFAct::None)
		{
			FVector2D Face = Ball.Owner == Pl.Index ? FVector2D(AttackDir(Pl.Team), 0) : SafeN(V2(Ball.Pos) - Pl.Pos, Pl.Facing);
			// v0.17 anim-moves (owner: "not sliding everywhere"): his walk and run are drawn going forward, so a keeper walking
			// with the ball faces the way he walks, and one crossing his area at pace (over 1.2 m/s, 50 to 107 degrees off the
			// ball) turns and goes; a slower shuffle, or backing off, still faces the ball
			if (!GkOldMotion() && Speed > 0.35f)
			{
				const FVector2D Mv = Pl.Vel / Speed;
				const float C = FVector2D::DotProduct(Mv, Face);
				// (v0.19.3: turned once he is well under way, back to the ball once he slows: at 1.2 m/s he swung to and fro)
				const float Vt = BallOn() ? (FVector2D::DotProduct(Pl.Facing, Mv) > 0.9f ? 0.9f : 1.9f) : 1.2f;
				if (Ball.Owner == Pl.Index || (Speed > Vt && C < 0.64f && C > -0.3f)) Face = Mv;
				// (v0.19.3: and one who runs nearly at the ball runs the way he looks, or his planted foot slides)
				else if (BallOn() && C > 0.3f && Speed > (FVector2D::DotProduct(Pl.Facing, Mv) > 0.97f ? 1.5f : 2.2f)) Face = Mv;
			}
			if (BallOn())
			{
				const float An = FMath::RadiansToDegrees(FMath::Atan2(FVector2D::CrossProduct(Pl.Facing, Face), FVector2D::DotProduct(Pl.Facing, Face)));
				Face = SafeN(Rot(Pl.Facing, FMath::Clamp(An, -1080.f * Dt, 1080.f * Dt)), Face);
			}
			Pl.Facing = Face;
		}
		// run cycle: cadence from a realistic stride length (longer strides when faster), so feet never blur
		if (Speed > 0.35f)
		{
			// v0.8 (owner: "the legs move far faster than the body travels"): cadence in cycles (two steps) per second
			// rises gently with speed; a jog ~1.8/s, a full run ~2.3/s, a sprint ~2.6/s, a dribble a touch slower
			// ISS Deluxe (measured, docs/ISS_STUDY.md): speed comes from longer strides, not faster legs. Stride per cycle
			// = 0.8 m + 0.44 s x speed in full-size metres; our bodies are drawn half size, so a world metre is two real ones.
			const float Vr = Speed / HeightScale;
			float Cad = Speed < 2.2f ? 1.2f : PFCadA * FMath::Clamp(Vr / (0.8f + PFCadB * Vr), 1.3f, 1.95f);
			// v0.17 anim-moves: a keeper's legs keep up with the ground his drawings cover (the keeper walk steps about 0.45 m a
			// cycle, the run 0.96 m: measured from the planted foot in the atlas), up to 2.2 and 2.6 cycles a second
			// v0.17 fix2: at the pace his drawn stance covers the ground, backward when he backs off (GkCadence; that pace otherwise)
			if (Pl.bKeeper && !GkOldMotion()) Cad = GkCadence(Pl, Speed < 2.2f ? FMath::Clamp(Speed / 0.45f, 1.2f, 2.2f) : FMath::Clamp(Speed / 0.96f, Cad, 2.6f));
			if (OnBoard29() && !Pl.bKeeper && Speed >= 2.2f)   // v0.29: drawn bigger on the ground than in the game's own picture, so each stride covers more of it: fewer of them, or the feet slip
			{
				const float Own = float(ProjStd.Az.Size() / FMath::Max(1.0, ProjStd.Ax.Size())), Here = float(Proj.Az.Size() / FMath::Max(1.0, Proj.Ax.Size()));
				Cad *= FMath::Clamp(Own / FMath::Max(0.01f, Here), 0.72f, 1.f);
			}
			Pl.Gait += Cad * Dt;
		}
		Pl.Pos.X = FMath::Clamp(Pl.Pos.X, -HalfLen - 4.f, HalfLen + 4.f);
		Pl.Pos.Y = FMath::Clamp(Pl.Pos.Y, -HalfWid - 3.f, HalfWid + 3.f);
	}
	for (int32 i = Dust.Num() - 1; i >= 0; --i)
	{
		FDust& D = Dust[i]; D.T += Dt;
		if (D.T > D.Life) { Dust.RemoveAtSwap(i); continue; }
		D.Vel.Z -= G * 0.6f * Dt; D.Vel.X *= FMath::Exp(-Dt * 2.f); D.Vel.Y *= FMath::Exp(-Dt * 2.f);
		D.Pos += D.Vel * Dt; if (D.Pos.Z < 0) { D.Pos.Z = 0; D.Vel = FVector::ZeroVector; }
	}
	ApartPush24(Dt);
	// light separation so bodies do not stack
	for (int32 i = 0; i < P.Num(); ++i)
		for (int32 j = i + 1; j < P.Num(); ++j)
		{
			if (P[i].bSentOff || P[j].bSentOff) continue;
			FVector2D D = P[j].Pos - P[i].Pos;
			const float L = D.Size();
			if (L < 0.55f && L > 1e-3f) { const FVector2D Push = D / L * (0.55f - L) * 0.5f; P[i].Pos -= Push; P[j].Pos += Push; }
		}
}

void FPFMatch::SpawnDust(FVector2D At, FVector2D Dir, int32 N, float Speed)
{
	// cosmetic: its own random numbers, so the match (and -pfsimtest) plays out the same with or without it
	for (int32 k = 0; k < N && Dust.Num() < 160; ++k)
	{
		FDust D;
		const FVector2D Dd = SafeN(Rot(SafeN(Dir, FVector2D(1, 0)), FMath::FRandRange(-55.f, 55.f)));
		D.Pos = FVector(At + FVector2D(FMath::FRandRange(-0.2f, 0.2f), FMath::FRandRange(-0.2f, 0.2f)), 0.05f);
		D.Vel = FVector(Dd * Speed * FMath::FRandRange(0.5f, 1.3f), FMath::FRandRange(1.2f, 3.2f));
		D.Life = FMath::FRandRange(0.35f, 0.7f); D.Kind = FMath::FRand() < 0.6f ? 0 : 1;
		Dust.Add(D);
	}
}

// ------------------------------------------------------------------------------------------------ ball
void FPFMatch::FireKick(FPFPlayer& Pl)
{
	const bool bInReach = Ball.Owner == Pl.Index || (Ball.Owner < 0 && FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) < 1.6f && Ball.Pos.Z < 1.2f)
		|| (Pl.PendingKick == EPFKick::Throw) || (Pl.PendingKick == EPFKick::Punt && Ball.Owner == Pl.Index);
	// v0.10 bug pass: a cross set up (SetCross) but never struck - the ball nicked off him in the wind-up - left CrossPeak set,
	// so his next ordinary lob flew as that cross (its peak and drop); the clip's one chance to kick is now, so it goes either way
	ON_SCOPE_EXIT { Pl.CrossPeak = -1.f; PadKickDone(Pl); };   // v0.18: (PadKickDone) a pad kick held for its contact frame is done
	if (!bInReach) return;
	FVector2D Aim = Pl.KickAim;
	if (Pl.KickTarget >= 0 && Pl.PendingKick != EPFKick::Shot && !bPendSpace && !(Gk25.bKick && Pl.bKeeper))   // (v0.25 gkdist25: the keeper's long ball goes where he aimed it)
	{
		const FPFPlayer& R = P[Pl.KickTarget];
		const float D = FVector2D::Distance(R.Pos, Pl.Pos);
		// to his feet with a small lead (he moves onto it); a through ball into the space ahead of his run
		(void)D;
		Aim = R.Pos + R.Vel * 0.45f;
		// v0.9.4 (owner: "those through balls are broken ... the balls need to go much further"): played 14-30 m into
		// the space ahead of his run, the longest lead he still wins against every defender, weighted to arrive as he does
		PendThroughT = 0.f;   // 0 = none, > 0 ground (runner time), < 0 lofted (flight time)
		if (Pl.PendingKick == EPFKick::Through)
		{
			if (bPadThroughFixed) { Aim = Pl.KickAim; PendThroughT = PadThroughT; }   // v0.9.8: the pad's stick and bar chose it
			else Aim = ThroughSpace(Pl, R, PendThroughT);
		}
	}
	else if (Pl.PendingKick == EPFKick::Through && bPadThroughFixed) PendThroughT = PadThroughT;
	if (Pl.CrossPeak >= 0.f && Pl.PendingKick == EPFKick::Lob) Aim = Pl.KickAim;   // v0.10: a cross goes where it was aimed (the man's run is led already)
	Kick(Pl, Pl.PendingKick, Aim, Pl.KickPower, Pl.KickTarget);
	if (Setup.Mode35) { if (Pl.PendingKick == EPFKick::Shot) Shot35(Pl); else Pass35(Pl); }   // v0.35
	if (Drawn34()) Bend34(Pl);   // v0.34
	if (Pl.PendingKick == EPFKick::Shot) BlockReact(Pl, Aim);
	if (Setup.MouseTeam >= 0) bPadThroughFixed = false;   // v0.28: that ball is on its way
	if (bSPLaunch) SetPieceLaunch(Pl);   // v0.10: the pad's set piece flies as its arrow, height and bar asked
	Pl.PendingKick = EPFKick::None;
}

// v0.14 (owner: "when the ball rolls, it eventually stops rolling"): ground balls follow PFBallPhys - a skid, then a roll
// slowed by the grass and the air, and a stop. A side-foot pass leaves the boot already half rolling; a drive skids.
static constexpr float PassSpin = 0.5f;
// launch speed for a ground ball to cover D metres and still be moving at Arrive m/s when it gets there
static float RollSpeedFor(float D, float Arrive, const PFBallPhys::FSurface& Sf, float SpinFrac = PassSpin) { return PFBallPhys::LaunchFor(D, Arrive, SpinFrac, Sf); }

float FPFMatch::PassArrive(float D, bool bPad) const
{
	// crisp to the feet, as the owner's ISS passes were: 10 m/s over 5 m .. 14 at 40 m (launched ~16 m/s over 10 m, ~22 over
	// 25 m), the pad's bar up to 30% more; v0.14's first 7.5 .. 12 let pressers cut out 4 in 10 short passes in the playtest
	const float A = FMath::Clamp(9.5f + 0.12f * D, 10.f, 14.f);
	const float Z28 = (bPad && FeelOn(F_Zip) ? 1.18f : 1.f) * (Calm31() && !(P.IsValidIndex(Ball.Owner) ? VsPad(P[Ball.Owner].Team) : P.IsValidIndex(Ball.LastTouch) && VsPad(P[Ball.LastTouch].Team)) ? CalmK(CK_Zip) : 1.f);   // v0.28
	return (bPad && PendPassCharge >= 0.f ? A * (0.9f + 0.4f * PendPassCharge) : A) * Z28;
}

// v0.14: where a team-mate meets a pass: the first point on its real path (drag, skid, roll, bounces; off line if it
// was misplaced) he can get to in time and low enough to take; else where it stops. He has to move his feet for it.
FVector2D FPFMatch::MeetPoint(const FPFPlayer& R, float* OutT) const
{
	FVector Bp = Ball.Pos, Bv = Ball.Vel; float Spn = Ball.Spin;
	const float Vr = FMath::Max(1.f, RunnerSpeed(R, false));
	for (float T = 0.f; T < 6.f; T += 0.05f)
	{
		const FVector2D B2 = V2(Bp);
		if (Bp.Z < 1.f && FVector2D::Distance(R.Pos, B2) - 0.6f <= Vr * FMath::Max(0.f, T - 0.15f)) { if (OutT) *OutT = T; return B2; }
		if (Bp.Z > 0.12f || Bv.Z > 0.1f)
		{
			Bv.Z -= G * 0.05f; PFBallPhys::Air(Bv, Spn, 0.05f); Bp += Bv * 0.05f;
			if (Bp.Z < 0.11f) { Bp.Z = 0.11f; if (Bv.Z < -0.3f) PFBallPhys::Bounce(Bv, Spn, Surf); else Bv.Z = 0.f; }
		}
		else
		{
			FVector2D H = V2(Bv); PFBallPhys::Ground(H, Spn, Surf, 0.05f);
			if (H.IsZero()) { if (OutT) *OutT = T; return B2; }
			Bv = FVector(H, 0.f); Bp += Bv * 0.05f;
		}
	}
	if (OutT) *OutT = 6.f;
	return V2(Bp);
}

// v0.16: the loose ball's path for the next 4 s, by BallPhysics' own free flight (gravity, drag, the bounce, the grass, the
// curl) - so the meeting points the AI runs to and the pad's man is shown are where the ball really goes
void FPFMatch::PredictBall()
{
	PathPos.Reset();
	if (Ball.Owner >= 0) return;
	FVector Bp = Ball.Pos, Bv = Ball.Vel; float Spn = Ball.Spin, Cu = Ball.Curl;
	constexpr int32 N = 120;
	PathPos.Reserve(N + 1);
	PathPos.Add(Bp);
	for (int32 k = 0; k < N; ++k)
	{
		if (Bp.Z > 0.12f || Bv.Z > 0.1f) { Bv.Z -= G * PathDt; PFBallPhys::Air(Bv, Spn, PathDt); }
		else { FVector2D H = V2(Bv); PFBallPhys::Ground(H, Spn, Surf, PathDt); Bv = FVector(H, 0.f); }
		if (FMath::Abs(Cu) > 0.01f)
		{
			const FVector2D H2 = V2(Bv); const float Sp = H2.Size();
			if (Sp > 2.f) { const FVector2D L(-H2.Y / Sp, H2.X / Sp); Bv.X += L.X * Cu * PathDt; Bv.Y += L.Y * Cu * PathDt; }
			Cu *= FMath::Exp(-PathDt * 0.9f);
		}
		Bp += Bv * PathDt;
		if (Bp.Z < 0.11f) { Bp.Z = 0.11f; if (Bv.Z < -0.3f) PFBallPhys::Bounce(Bv, Spn, Surf); else Bv.Z = 0.f; }
		// off the pitch: the path ends at the line (nobody plays it there)
		if (FMath::Abs(Bp.X) > HalfLen + 0.5f || FMath::Abs(Bp.Y) > HalfWid + 0.5f) break;
		PathPos.Add(Bp);
		if (Bv.IsNearlyZero(0.01f)) break;
	}
}

bool FPFMatch::InterceptFor(const FPFPlayer& Pl, FVector2D& OutAt, float& OutT, float React, float MaxZ) const
{
	OutT = 99.f; OutAt = V2(Ball.Pos);
	if (Ball.Owner >= 0 || PathPos.Num() == 0) return false;
	const float Vr = FMath::Max(1.f, RunnerSpeed(Pl, false)), Acc = FMath::Max(4.f, Pl.A.Accel);
	const float Reach = 0.75f;
	for (int32 k = 0; k < PathPos.Num(); ++k)
	{
		const FVector& B = PathPos[k];
		if (B.Z > MaxZ) continue;
		const FVector2D B2 = V2(B);
		const float T = k * PathDt;
		const FVector2D To = B2 - Pl.Pos; const float D = FMath::Max(0.f, (float)To.Size() - Reach);
		// he reacts, gets up to speed (what he carries that way counts), and runs
		const float V0 = FMath::Max(0.f, (float)FVector2D::DotProduct(Pl.Vel, SafeN(To, Pl.Facing)));
		const float Tacc = FMath::Max(0.f, Vr - V0) / Acc;
		const float Need = React + (D < 0.5f * (Vr + V0) * Tacc ? 2.f * D / FMath::Max(1.f, Vr + V0) : Tacc + (D - 0.5f * (Vr + V0) * Tacc) / Vr);
		if (Need <= T) { OutAt = B2; OutT = T; return true; }
	}
	// it stops (or leaves the pitch) first: where it ends up, and when he gets there
	const FVector2D End = V2(PathPos.Last());
	OutAt = End; OutT = FMath::Max((PathPos.Num() - 1) * PathDt, React + FMath::Max(0.f, (float)FVector2D::Distance(Pl.Pos, End) - Reach) / Vr);
	return true;
}

// v0.24 steady24: the place he goes to meet a ball was worked out afresh every tick: one he could only just reach before the bounce, then the
// one after it, then the first again, and he turned to and fro on the spot and reached neither. He keeps the place he has chosen while he can
// still be there (0.1 s late is made up), and changes it for one that is clearly sooner and that he makes with time to spare
void FPFMatch::MeetHold24(const FPFPlayer& Pl, FVector2D& At, float& T, float React, float MaxZ)
{
	static const bool bOn = PF::Ship(TEXT("steady24"));
	if (!bOn || Pl.Index < 0 || Pl.Index >= 64 || Ball.Owner >= 0 || PathPos.Num() == 0) return;
	FMeet24& M = Meet24[Pl.Index]; const int32 Key = (Ball.LastTouch + 2) * 100 + Ball.LastKind;
	auto Need = [&](FVector2D B2)
	{
		const float Vr = FMath::Max(1.f, RunnerSpeed(Pl, false)), Acc = FMath::Max(4.f, Pl.A.Accel); const FVector2D To = B2 - Pl.Pos; const float D = FMath::Max(0.f, (float)To.Size() - 0.75f);
		const float V0 = FMath::Max(0.f, (float)FVector2D::DotProduct(Pl.Vel, SafeN(To, Pl.Facing))), Ta = FMath::Max(0.f, Vr - V0) / Acc;
		return React + (D < 0.5f * (Vr + V0) * Ta ? 2.f * D / FMath::Max(1.f, Vr + V0) : Ta + (D - 0.5f * (Vr + V0) * Ta) / Vr);
	};
	if (M.Key == Key && FVector2D::Distance(M.At, At) > 0.8f)
	{
		int32 Best = -1; float Bd = 0.7f;
		for (int32 k = 0; k < PathPos.Num(); ++k) if (PathPos[k].Z <= MaxZ + 0.15f) { const float D = FVector2D::Distance(V2(PathPos[k]), M.At); if (D < Bd) { Bd = D; Best = k; } }
		if (Best >= 0)
		{
			const float Tk = Best * PathDt; const bool bStill = Best == PathPos.Num() - 1 || Need(V2(PathPos[Best])) <= Tk + 0.1f;
			if (bStill && !(T < Tk - 0.15f && Need(At) + 0.1f <= T)) { At = M.At = V2(PathPos[Best]); T = Tk; return; }
		}
	}
	M.Key = Key; M.At = At;
}

// the pad's man gets to a loose ball first (or level), within 2.2 s: a pass to him, a rebound, a ball running loose
bool FPFMatch::PadAnticipates(const FPFPlayer& H, FVector2D& OutAt, float& OutT) const
{
	OutT = 99.f;
	static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("pfoldanticip"));
	if (bOff || Ball.Owner >= 0 || Phase != EPFPhase::Play || H.bKeeper || H.NoTouch > 0.f || H.bSentOff || PathPos.Num() == 0) return false;
	if (Ball.LastTouch == H.Index && Ball.LastKind != 17 && Ball.LastKind != 18 && Ball.LastKind != 16) return false;   // his own kick (a block, save or poke off him is a rebound)
	if (Loose24()) return LooseReach24(H, OutAt, OutT);   // v0.23.1: in the air he may go up for it with the others
	const bool bMeant = Ball.LastTeam == H.Team && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].KickTarget == H.Index;
	if (!InterceptFor(H, OutAt, OutT, 0.08f, AntMaxZ(H)) || OutT > 2.2f) return false;   // v0.18 crosshead: a team-mate's cross at head height (AntMaxZ)
	if (bMeant) return true;
	// first to it: nobody on the other side gets there sooner (a keeper who can handle it counts)
	for (const FPFPlayer& O : P)
	{
		if (O.Team == H.Team || O.bSentOff || O.Act == EPFAct::Fall || O.Act == EPFAct::Dive) continue;
		FVector2D A; float T = 99.f;
		InterceptFor(O, A, T, O.A.ReactSec * 0.5f, O.bKeeper ? 2.3f : 1.4f);
		if (T < OutT - 0.1f) return false;
	}
	return true;
}

// v0.16 dribbling: how good a man is on the ball (close control, agility, pace, burst) and at defending one (tackling,
// reading, reactions, agility), 0..1 on the stretched rating scale
float FPFMatch::DribbleSkill(const FPFStats& S) { return 0.40f * T01(S.Control) + 0.25f * T01(S.Agility) + 0.20f * T01(S.Pace) + 0.15f * T01(S.Accel); }
float FPFMatch::DefendSkill(const FPFStats& S) { return 0.35f * T01(S.Tackling) + 0.25f * T01(S.Positioning) + 0.25f * T01(S.Reactions) + 0.15f * T01(S.Agility); }
// the gap in class between the man on the ball and the man at him, with the small gaps left out: two men a few points apart
// play as equals (a whole side a few points better must not run away with a match), a 95 against a 62 is a mismatch
// how much of the class gap a duel on the ball plays out: all of it when the man on the ball is the pad's (the owner's
// elite forward burns the poor defender), a third between two AI men - every man of a stronger side is a little better
// than his opposite number, and at full strength those small edges snowballed into 12-0 AI matches (-pfaiduel=)
float FPFMatch::DuelK(const FPFPlayer& Carrier) const
{
	return (Carrier.Index == Human && !Setup.bWatchOnly) ? 1.f : AIDuelK;
}

float FPFMatch::ClassGap(const FPFStats& Atk, const FPFStats& Def)
{
	const float Gp = DribbleSkill(Atk) - DefendSkill(Def);
	return FMath::Sign(Gp) * FMath::Max(0.f, FMath::Abs(Gp) - ReadDead);
}

// how late a defender reads a change of direction by the man on the ball: 0.04 s at best, a fifth of a second more for
// every 0.25 of class gap past the first 0.12 (95 against 62: ~0.27 s; equal men ~0.07 s). -pfoldread: at once.
float FPFMatch::DefLag(const FPFPlayer& Def, const FPFPlayer& Atk) const
{
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("pfoldread"));
	if (bOld) return 0.f;
	// (between two AI men only a share of it: they read each other almost at once, as before v0.16)
	const float Gap = ClassGap(Atk.Setup.Stats, Def.Setup.Stats);
	return DuelK(Atk) * FMath::Clamp(0.04f + 0.06f * (1.f - T01(Def.Setup.Stats.Reactions)) + ReadLagK * FMath::Max(0.f, Gap), 0.03f, 0.42f);
}

// where a defender believes the ball is (and will be Lead s on): the carrier as he was Lag s ago, run on along the line he
// was taking then. A cut is seen only once the lag has passed; a man running straight is read exactly as before.
FVector2D FPFMatch::SeenBall(const FPFPlayer& Def, float Lead) const
{
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("pfoldread"));
	const FVector2D Now = V2(Ball.Pos) + V2(Ball.Vel) * Lead;   // (TeamAI's BallG: the ball 0.35 s on)
	if (bOld) return Now;
	if (Ball.Owner < 0 || Ball.Owner != CarOwner || CarHistP.Num() == 0 || P[Ball.Owner].Team == Def.Team) return Now;
	const float Lag = DefLag(Def, P[Ball.Owner]);
	const int32 Cap = CarHistP.Num();
	const int32 Back = FMath::Clamp(FMath::RoundToInt(Lag * 120.f), 0, Cap - 1);
	const int32 Idx = ((CarHead - 1 - Back) % Cap + Cap) % Cap;
	// the ball where he would have it had the carrier gone on as he was going Lag s ago: the usual target (the ball, led on)
	// less how far the man has strayed from that line since (nothing at all while he runs straight)
	const FPFPlayer& C = P[Ball.Owner];
	return Now + (CarHistP[Idx] + CarHistV[Idx] * Lag - C.Pos) + (CarHistV[Idx] - C.Vel) * Lead;
}

float FPFMatch::KeeperQ(int32 ShooterTeam) const
{
	for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != ShooterTeam && !K.bSentOff) return 0.65f * T01(K.Setup.Stats.Keeping) + 0.35f * T01(K.Setup.Stats.Reactions);
	return 0.f;
}

// v0.16 the contest: the chance a shot on target beats the keeper outright (he does not get a hand to it). Sq / Kq: the
// shooter's finishing and the keeper's quality (0..1, stretched ratings), Pf: how far from the keeper it is placed for his
// reach (0 at him .. 1 at the edge of his dive), Pace: how little time he has (0 .. 1), Q: the strike's quality, Dist: m
float FPFMatch::ShotBeatP(float Sq, float Kq, float Pf, float Pace, float Q, float Dist, float W)
{
	const float Df = FMath::Clamp(1.f - (Dist - 13.f) / 22.f, 0.28f, 1.f);
	const float B = 0.40f + W * (Sq - Kq) + 0.45f * (Pf - 0.7f) + 0.20f * (Pace - 0.3f) + 0.35f * (Q - 0.6f);
	return FMath::Clamp(B * Df, 0.03f, 0.90f);
}

float FPFMatch::RunnerSpeed(const FPFPlayer& R, bool bWithBoost) const
{
	const float V = R.A.MaxSpeed * R.A.SprintMul * (R.bKeeper ? 0.85f : 1.f);
	return bWithBoost ? FMath::Max(V, FMath::Min(V * ThroughBoostFor(R), 13.5f)) : V;
}

float FPFMatch::ThroughBoostFor(const FPFPlayer& R) const
{
	// v0.9.4 (owner: "the better that player, the faster that speed boost would be"): +10% (a plodder) .. +30% (a flyer)
	const FPFStats& St = R.Setup.Stats;
	const float Q = 0.5f * T01(St.Pace) + 0.25f * T01(St.Accel) + 0.25f * T01(St.Reactions);
	return 1.05f + 0.15f * Q;   // v0.9.8: +5 .. +20% (the pad's runner now has a head start on the pass)
}

// v0.9.4 through balls. Ground: the launch speed that has a ball of D metres get there in Tr seconds, still rolling
// (1.5 .. 7 m/s on arrival). Lofted (over the top): the horizontal speed that lands it D metres away after Tf seconds.
// v0.25.1 fast25 (PFFrame25.cpp): the pad's through ball was looked for among 616 passes ten times a second while Y is held, 70 ms each time: the whole
// game stood still for it. The same sums now end as soon as their answer is known, and the passes are tried side by side (PadThroughPick)
// (Until: no later than this matters to whoever asks)
static float PFThroughTimeFast(float V0, float D, const PFBallPhys::FSurface& Sf, float Until)
{
	double V = V0; float X = 0, T = 0, Spin = PassSpin * V0;
	while (X < D && T < 8.f && V > 0.05f) { PFBallPhys::Ground1(V, Spin, Sf, 0.02f); X += V * 0.02f; T += 0.02f; if (T > Until && X < D) return 99.f; }
	return X >= D ? T : 99.f;
}
static float PFThroughTime(float V0, float D, const PFBallPhys::FSurface& Sf)
{
	FVector2D V(V0, 0.f); float X = 0, T = 0, Spin = PassSpin * V0;
	while (X < D && T < 8.f && V.X > 0.05f) { PFBallPhys::Ground(V, Spin, Sf, 0.02f); X += V.X * 0.02f; T += 0.02f; }
	return X >= D ? T : 99.f;
}
static float PFThroughGroundV0(float D, float Tr, const PFBallPhys::FSurface& Sf, float VMax = 6.5f)
{
	// v0.9.8: arrives with the runner, still rolling 2.5 m/s .. 2 m/s quicker than his sprint (it comes into his stride
	// from behind, closing at under 3 m/s, or he runs onto it; v0.9.4 allowed only 1.5 .. 7, so a ball to a man already
	// well ahead of it reached him late and he had to wait)
	if (Fast25())
	{
		float Lo = PFBallPhys::LaunchFast(D, 2.5f, PassSpin, Sf); if (PFThroughTimeFast(Lo, D, Sf, Tr) <= Tr) return Lo;
		float Hi = FMath::Max(Lo, FMath::Min(30.f, PFBallPhys::LaunchFast(D, FMath::Max(3.f, VMax), PassSpin, Sf)));
		if (PFThroughTimeFast(Hi, D, Sf, Tr) >= Tr) return Hi;
		for (int32 i = 0; i < 18; ++i) { const float Mid = 0.5f * (Lo + Hi); if (PFThroughTimeFast(Mid, D, Sf, Tr) > Tr) Lo = Mid; else Hi = Mid; }
		return 0.5f * (Lo + Hi);
	}
	float Lo = RollSpeedFor(D, 2.5f, Sf), Hi = FMath::Max(Lo, FMath::Min(30.f, RollSpeedFor(D, FMath::Max(3.f, VMax), Sf)));
	if (PFThroughTime(Lo, D, Sf) <= Tr) return Lo;    // he is slow for it: it dies into the space for him
	if (PFThroughTime(Hi, D, Sf) >= Tr) return Hi;    // he is quick: as firm as it may be
	for (int32 i = 0; i < 18; ++i) { const float Mid = 0.5f * (Lo + Hi); if (PFThroughTime(Mid, D, Sf) > Tr) Lo = Mid; else Hi = Mid; }
	return 0.5f * (Lo + Hi);
}
static FVector PFThroughLoftV(FVector2D Dir, float D, float Tf)
{
	// the match's air drag (BallPhysics) shortens it: two corrections of the horizontal speed against a simulated flight
	const float Vz = 0.5f * G * Tf;
	float Vh = D / Tf;
	for (int32 It = 0; It < 3; ++It)
	{
		FVector P(0, 0, 0.11f), V(Vh, 0, Vz);
		while (P.Z >= 0.11f && V.Z > -40.f) { float Sp = 0.f; V.Z -= G * 0.01f; PFBallPhys::Air(V, Sp, 0.01f); P += V * 0.01f; }
		Vh *= D / FMath::Max(1.f, (float)P.X);
	}
	return FVector(Dir * Vh, Vz);
}

bool FPFMatch::ThroughRace(const FPFPlayer& R, FVector2D BallP, FVector2D Pt, bool bLoft, float& OutMargin, float& OutTr, float& OutTf, float* OutWait) const
{
	const float Vr = RunnerSpeed(R, true);
	const float Acc = R.A.Accel * (1.f + 2.f * (ThroughBoostFor(R) - 1.f));
	auto RunnerT = [&](FVector2D Q, float Reach)
	{
		const float Dd = FMath::Max(0.f, (float)FVector2D::Distance(R.Pos, Q) - Reach);
		const float V0 = FMath::Min((float)R.Vel.Size(), Vr);
		const float TAcc = (Vr - V0) / FMath::Max(Acc, 1.f);
		return 0.08f + Dd / Vr + TAcc * 0.5f;
	};
	const FVector2D TheirGoal = GoalCentre(R.Team, true);
	struct FDef { FVector2D Pos; float V, React; bool bKeeper; };
	TArray<FDef, TInlineAllocator<11>> Defs;
	for (const FPFPlayer& O : P)
		if (O.Team != R.Team && !O.bSentOff)
			Defs.Add({ O.Pos, FMath::Max(1.f, O.A.MaxSpeed * (O.bKeeper ? 0.85f : 1.f + 0.6f * (O.A.SprintMul - 1.f))), O.A.ReactSec * 0.7f + 0.25f, O.bKeeper });   // read it, turn, run (TeamAI)
	// v0.9.8: as TeamAI plays it, only the two outfielders nearest the space go for the ball (the presser and his cover);
	// the rest hold their shape and only step across into its path (the pad's read; the AI's choices keep v0.9.4's
	// cautious everyone-chases model, which its through balls are tuned to)
	if (bRaceShape && !PFAB(9))
	{
		int32 N1 = -1, N2 = -1; float D1 = 1e9f, D2 = 1e9f;
		for (int32 i = 0; i < Defs.Num(); ++i)
		{
			if (Defs[i].bKeeper) continue;
			const float Dd = FVector2D::DistSquared(Defs[i].Pos, Pt);
			if (Dd < D1) { D2 = D1; N2 = N1; D1 = Dd; N1 = i; } else if (Dd < D2) { D2 = Dd; N2 = i; }
		}
		for (int32 i = 0; i < Defs.Num(); ++i) if (!Defs[i].bKeeper && i != N1 && i != N2) Defs[i].V *= 0.45f;
	}
	const float Tr = RunnerT(Pt, 0.f);
	const FVector2D Seg = Pt - BallP; const float D = FMath::Max(1.f, (float)Seg.Size()); const FVector2D Dir = Seg / D;
	if (bLoft && D < 16.f) return false;
	if (bLoft)
	{
		// a man right on the passer gets a head or a body to it as it rises
		for (const FDef& Df : Defs) { const float Al = FVector2D::DotProduct(Df.Pos - BallP, Dir); if (!Df.bKeeper && Al > 0.5f && Al < 4.f && FMath::Abs(FVector2D::CrossProduct(Dir, Df.Pos - BallP)) < 1.2f) return false; }
	}
	// follow the ball: the first moment a defender can reach it (reads it, then sprints for the spot), and the first
	// moment the runner can, once it is in the space; v0.9.8: the keeper anywhere within 22 m of his goal (he sweeps)
	float Tdef = 99.f, Trun = 99.f;
	FVector2D Bp = BallP; float Sp = bLoft ? 0.f : PFThroughGroundV0(D, Tr, Surf, Vr + 2.f), T = 0.f; float RSpin = PassSpin * Sp;
	if (OutWait) *OutWait = bLoft ? 0.f : FMath::Max(0.f, PFThroughTime(Sp, D, Surf) - Tr);   // he would be there first and have to wait
	// lands a little before he gets there and sits up for him (never a drilled 30 m/s ball, never a 3 s balloon)
	const float Tf = FMath::Clamp(FMath::Min(Tr - 0.3f, 1.9f), FMath::Max(1.1f, D / 18.f), 2.3f);   // v0.9.8: up and over, not a flat 20 m/s drive
	for (int32 k = 0; k < 120 && (Tdef > 98.f || Trun > 98.f); ++k)
	{
		T += 0.05f;
		bool bLow = true;
		if (bLoft)
		{
			// in the air until Tf (out of everyone's reach), then a bounce and a short roll on
			const float DL = FMath::Max(8.f, D - 2.5f);   // v0.9.8: it drops just short of the space and checks up into it (was 6 m short: behind a short run)
			if (T < Tf) { Bp = BallP + Dir * DL * (T / Tf); bLow = T > Tf - 0.1f; }
			else { Bp = BallP + Dir * (DL + FMath::Min(8.f, (T - Tf) * 6.f)); }
		}
		else
		{
			{ FVector2D Vv(Sp, 0.f); PFBallPhys::Ground(Vv, RSpin, Surf, 0.05f); Sp = Vv.X; }
			Bp += Dir * Sp * 0.05f;
		}
		if (!bLow) continue;
		const float DefReach = (!bLoft && Sp > 9.f) ? 0.5f : 0.6f;
		for (const FDef& Df : Defs)
		{
			if (Df.bKeeper && FVector2D::Distance(Bp, TheirGoal) > 22.f) continue;
			if (FVector2D::Distance(Df.Pos, Bp) - (Df.bKeeper ? 1.1f : DefReach) <= Df.V * FMath::Max(0.f, T - Df.React)) { Tdef = FMath::Min(Tdef, T); break; }
		}
		const bool bThere = FVector2D::Distance(Bp, Pt) < 8.f || FVector2D::DotProduct(Bp - Pt, Dir) > 0.f;
		if (Trun > 98.f && bThere && RunnerT(Bp, 1.2f) <= T) Trun = T;
	}
	OutMargin = Tdef - Trun; OutTr = Tr; OutTf = Tf;
	return true;
}

FVector2D FPFMatch::ThroughSpace(const FPFPlayer& From, const FPFPlayer& R, float& OutRunT) const
{
	const int32 Ad = AttackDir(R.Team);
	const FVector2D Fwd(Ad, 0);
	// his line: a called run's, else up the pitch bent a little by where he is already going
	FVector2D RunDir = R.RunT > 0.f ? SafeN(R.RunTo - R.Pos, Fwd) : (R.AtkRun != AR_None && R.AtkRun != AR_Short) ? SafeN(R.AtkRunTo - R.Pos, Fwd)   // v0.10: an AI run's line
		: SafeN(Fwd * 2.f + SafeN(R.Vel, FVector2D::ZeroVector) * 0.6f, Fwd);
	if (FVector2D::DotProduct(RunDir, Fwd) < 0.2f) RunDir = SafeN(RunDir + Fwd, Fwd);
	const FVector2D BallP = V2(Ball.Pos);
	FVector2D Best = R.Pos + RunDir * 10.f; float BestS = -1e9f, BestT = 1.f;
	// v0.9.8: 6-24 m ahead of the run (real through balls are played 5-25 m ahead; v0.9.4's 14-30 m were all long chases)
	static const float Leads[] = { 6.f, 10.f, 14.f, 18.f, 24.f };
	static const float Angs[] = { 0.f, -12.f, 12.f, -24.f, 24.f };
	struct FRace { float M = 0.f, Tr = 0.f, Tf = 0.f; bool bOk = false; }; FRace Races[50]; const bool bFast = Fast25();   // v0.25.1 fast25, as in PadThroughPick
	if (bFast)
	{
		const PFFrame25::FLoad Note(TEXT("work"), TEXT("through space"));
		ParallelFor(TEXT("PFThroughAI"), 50, 5, [&](int32 k)
		{
			FVector2D Pt = R.Pos + SafeN(Rot(RunDir, Angs[(k / 2) % 5])) * Leads[k / 10];
			Pt.X = FMath::Clamp(Pt.X, -HalfLen + 7.f, HalfLen - 7.f); Pt.Y = FMath::Clamp(Pt.Y, -HalfWid + 2.5f, HalfWid - 2.5f);
			if ((Pt.X - R.Pos.X) * Ad < 4.f) return;
			FRace& N = Races[k]; N.bOk = ThroughRace(R, BallP, Pt, (k & 1) != 0, N.M, N.Tr, N.Tf);
		});
	}
	for (const float& L : Leads)
		for (const float& Ag : Angs)
		{
			FVector2D Pt = R.Pos + SafeN(Rot(RunDir, Ag)) * L;
			Pt.X = FMath::Clamp(Pt.X, -HalfLen + 7.f, HalfLen - 7.f); Pt.Y = FMath::Clamp(Pt.Y, -HalfWid + 2.5f, HalfWid - 2.5f);
			if ((Pt.X - R.Pos.X) * Ad < 4.f) continue;   // never behind him
			for (int32 Loft = 0; Loft < 2; ++Loft)
			{
				float Margin = 0.f, Tr = 0.f, Tf = 0.f;
				if (bFast) { const FRace& N = Races[int32(&L - Leads) * 10 + int32(&Ag - Angs) * 2 + Loft]; if (!N.bOk) continue; Margin = N.M; Tr = N.Tr; Tf = N.Tf; }
				else if (!ThroughRace(R, BallP, Pt, Loft != 0, Margin, Tr, Tf)) continue;
				const float Len = (Pt - R.Pos).Size();
				const float Sc = (Margin >= 0.3f ? 100.f : Margin * 25.f) + Len * (Margin >= 0.3f ? 1.f : 0.15f) - FMath::Abs(Ag) * 0.1f - (Loft ? 6.f : 0.f);
				if (Sc > BestS) { BestS = Sc; Best = Pt; BestT = Loft ? -Tf : Tr; DbgThroughMargin = Margin; DbgThroughRun = Tr; }
			}
		}
	(void)From;
	OutRunT = BestT;   // < 0: lofted over the top, landing after -OutRunT seconds
	return Best;
}

float FPFMatch::ThroughPace(const FPFPlayer& R, float Dist, float T) const
{
	// v0.9.8: he times his run to arrive as the ball does (a little before), so he meets it moving, in stride - not
	// sprinting there and standing waiting for it
	return FMath::Clamp(Dist / (FMath::Max(T, 0.05f) * FMath::Max(RunnerSpeed(R, R.BoostT > 0.f), 1.f)), 0.25f, 1.f);
}

FVector2D FPFMatch::ThroughMeet(const FPFPlayer& R, float* OutT) const
{
	// where on the ball's path he runs to: the first point in the space it was played into (or beyond) that he reaches
	// in time, low enough to play and slowed into his stride (he runs onto it, he doesn't wait for it); else where it stops
	FVector Bp = Ball.Pos, Bv = Ball.Vel; float Spn = Ball.Spin;
	const float Vr = RunnerSpeed(R, R.BoostT > 0.f);
	for (float T = 0.f; T < 5.f; T += 0.05f)
	{
		const FVector2D B2 = V2(Bp), V2d = V2(Bv);
		const float Sp = V2d.Size();
		const float Need = 0.05f + FVector2D::Distance(R.Pos, B2) / FMath::Max(Vr, 1.f);
		const bool bThere = FVector2D::Distance(B2, Ball.ThroughAim) < 8.f || FVector2D::DotProduct(B2 - Ball.ThroughAim, V2d) > 0.f;
		// v0.9.8: never a point the ball reaches behind him - he runs on (or eases up) and lets it come into his stride,
		// he doesn't turn back to meet it
		const bool bAhead = Sp < 0.5f || FVector2D::DotProduct(B2 - R.Pos, V2d / FMath::Max(Sp, 0.01f)) > -0.5f;
		if (OutT) *OutT = T;
		if (Need <= T && Sp < Vr + 1.5f && bThere && bAhead && Bp.Z < 1.f) return B2;   // slowed into his stride (it arrives no quicker than he runs)
		if (Sp < 0.2f && Bp.Z < 0.2f) return B2;
		if (Bp.Z > 0.12f || Bv.Z > 0.1f)
		{
			Bv.Z -= G * 0.05f; PFBallPhys::Air(Bv, Spn, 0.05f); Bp += Bv * 0.05f;
			if (Bp.Z < 0.11f) { Bp.Z = 0.11f; if (Bv.Z < -0.3f) PFBallPhys::Bounce(Bv, Spn, Surf); else Bv.Z = 0.f; }
		}
		else
		{
			FVector2D Nv = V2d; PFBallPhys::Ground(Nv, Spn, Surf, 0.05f);
			Bv = FVector(Nv, 0.f); Bp += Bv * 0.05f;
		}
	}
	return V2(Bp);
}

// v0.16: the upward speed for a shot struck at Spd along Dir to cross the goal line (D metres on) at height Z
float PFShotVz(FVector From, FVector2D Dir, float Spd, float D, float Z, float Curl)
{
	float Lo = -3.f, Hi = 16.f;
	for (int32 It = 0; It < 18; ++It)
	{
		const float Vz = 0.5f * (Lo + Hi);
		FVector P = From, V(Dir * Spd, Vz); float Sp = 0.f, Cu = Curl; float Zx = -1.f;
		for (int32 i = 0; i < 400; ++i)
		{
			V.Z -= G * (1.f / 120.f); PFBallPhys::Air(V, Sp, 1.f / 120.f);
			if (FMath::Abs(Cu) > 0.01f) { const FVector2D H(V.X, V.Y); const float S = H.Size(); if (S > 2.f) { V.X += -H.Y / S * Cu / 120.f; V.Y += H.X / S * Cu / 120.f; } Cu *= FMath::Exp(-0.9f / 120.f); }
			P += V * (1.f / 120.f);
			if (FVector2D::DotProduct(FVector2D(P.X - From.X, P.Y - From.Y), Dir) >= D) { Zx = P.Z; break; }
			if (P.Z < 0.11f) { Zx = 0.f; break; }
		}
		if (Zx < Z) Lo = Vz; else Hi = Vz;
	}
	return 0.5f * (Lo + Hi);
}

void FPFMatch::Kick(FPFPlayer& Pl, EPFKick Type, FVector2D Target, float Power, int32 Receiver)
{
	SyncNote(Pl, Type, Target, Receiver);   // v0.18 match-ball: its contact frame against the ball leaving (a tally; PFBallPlay.cpp)
	Ball.bBeatsKeeper = Ball.bSaved = false; bSaveBig = false; ++KickN;
	MarkOffside(Pl);
	if (Type == EPFKick::Pass || Type == EPFKick::Through || Type == EPFKick::Lob) { D23[8 + 4 * (Pl.Team & 1)]++; AnyPassFrom = Pl.Index; AnyPassT = 0; AnyPassFromPos = Pl.Pos; AnyPassTo = Receiver; AnyPassMin = 99; Diag[42]++; Diag[44] += int64(FVector2D::Distance(Pl.Pos, Target)); }
	if (Pl.Index == Human && (Type == EPFKick::Pass || Type == EPFKick::Through || Type == EPFKick::Lob || Type == EPFKick::Throw)) { PT_Passes++; PT_PassFrom = Pl.Index; PT_PassT = 0; PT_PassKind = (int32)Type; PT_PassTarget = Receiver; PT_PassFromPos = V2(Ball.Pos); PT_PassLen = FVector2D::Distance(V2(Ball.Pos), Target); if (Type == EPFKick::Pass) PT_ShortN++; if (Pl.bKeeper) PT_KeeperThrows++; if (Type == EPFKick::Throw && !Pl.bKeeper) PT_ThrowIns++; }
	const FVector2D From = V2(Ball.Pos);
	Ball.Guide = -1;
	FVector2D To = Target - From;
	const float D = FMath::Max(1.f, (float)To.Size());
	FVector2D Dir = To / D;
	FVector V;
	float Err = 0;
	switch (Type)
	{
	case EPFKick::Shot:
	{
		static const bool bOldShot = FParse::Param(FCommandLine::Get(), TEXT("pfoldshot"));
		const bool bNewPad = !bOldShot && Pl.Index == Human && !Setup.bWatchOnly && PadBeats >= 0;
		if (bNewPad)
		{
			// v0.16: the spot, its height and the keeper contest were decided as it was struck (PadShoot); only the flight here
			const float Spd = PadShotType == PS_Power ? FMath::Min(44.f, Pl.A.ShotPower * 1.12f) : PadShotType == PS_Finesse ? FMath::Lerp(15.f, Pl.A.ShotPower * 0.82f, Power) : FMath::Lerp(17.f, Pl.A.ShotPower, Power);
			HitStop = 0.035f + (PadShotType == PS_Power ? 0.07f : 0.04f * Power); ShakeT = 0; ShakeAmp = PadShotType == PS_Power ? 7.f : 2.f + 4.f * Power;
			const float Zt = PadShotZ >= 0.f ? PadShotZ : 0.8f;
			V = FVector(Dir * Spd, PFShotVz(FVector(From, Ball.Pos.Z), Dir, Spd, D, Zt, PadShotCurl));
			Ball.bBeatsKeeper = PadBeats == 1; Ball.bSaved = BallOn() && PadBeats == 0 && LastBeatP > 0.f;   // v0.19.3: struck where it was struck, and he goes for it
			PendShotCurl = PadShotCurl;
			PadShotQ = -1.f; PadBeats = -1; PadShotZ = -1.f; PadShotCurl = 0.f;
		}
		else
		{
			Err = Pl.A.ShotErrDeg * (0.6f + Power * 0.7f) * (Pl.bSprint ? 1.4f : 1.f) * ((Pl.Index == Human && !Setup.bWatchOnly) ? 0.45f : 1.f);   // v0.9.3: the pad's aim is respected
			// v0.9.6: the pad's placement already carries the shot's quality (ShootAim); only a trace of error on top
			if (Pl.Index == Human && PadShotQ >= 0.f) Err = 1.5f * (1.f - PadShotQ);
			Dir = Rot(Dir, Rng.Gauss() * Err * 0.5f);
			const float Spd = FMath::Lerp(17.f, Pl.A.ShotPower, Power);
			// v0.9 impact (owner: "shooting feels very lackluster"): the pad's shot freezes play for a few frames and kicks the camera
			if (Pl.Index == Human && !Setup.bWatchOnly) { HitStop = 0.035f + 0.04f * Power; ShakeT = 0; ShakeAmp = 2.f + 4.f * Power; }
			V = FVector(Dir * Spd, 1.0f + Power * 4.5f + Rng.Range(-0.5f, 1.5f) + FMath::Max(0.f, (D - 18.f) * 0.08f));
			// v0.9.6: whether the keeper gets a hand to it is the shot's quality: scuffed ones never beat him, a good one
			// beats him 20-60% of the time (less against a good keeper), an amazing one nine times in ten
			if (Pl.Index == Human && PadShotQ >= 0.36f)
			{
				float Kee = 0.5f; for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != Pl.Team && !K.bSentOff) Kee = T01(K.Setup.Stats.Keeping);
				const float Beat = PadShotQ >= 0.8f ? 0.9f : FMath::Lerp(0.2f, 0.6f, (PadShotQ - 0.36f) / 0.44f) * (1.2f - 0.4f * Kee);
				Ball.bBeatsKeeper = Rng.Unit() < Beat;
			}
			if (Pl.Index == Human && PadShotQ >= 0.8f)
			{
				// amazing: into the top of the corner, out of the keeper's reach: rising so it crosses the line at about 1.9 m
				const float Tl = D / FMath::Max(1.f, Spd);
				V.Z = FMath::Clamp((1.9f - 0.11f + 0.5f * G * Tl * Tl) / FMath::Max(0.1f, Tl), 1.f, 9.f);
			}
			PadShotQ = -1.f;
		}
		// v0.10.3 (fable_iss_advice_v3 P2.13, ISS: over half the counted shots score): a close chance should pay off more
		// often - an AI shot struck inside 12 m beats the keeper outright now and then, more often when he is not set
		// (still moving across: a cut-back, a rebound, a one-on-one); long shots are left alone
		if (bOldShot && !bOldAtmos && (Pl.Index != Human || Setup.bWatchOnly) && !PFAB(60))
		{
			const FVector2D Gc = GoalCentre(Pl.Team, true);
			const float Dg = FVector2D::Distance(Pl.Pos, Gc);
			if (Dg < 12.f && FMath::Abs(Target.Y - Gc.Y) < GoalHalf)
			{
				const FPFPlayer* K = nullptr; for (const FPFPlayer& Q : P) if (Q.bKeeper && Q.Team != Pl.Team && !Q.bSentOff) K = &Q;
				const bool bUnset = K && (K->Vel.Size() > 1.2f || K->Act != EPFAct::None || FMath::Abs(FVector2D::CrossProduct(SafeN(Gc - Pl.Pos), K->Pos - Pl.Pos)) > 1.2f);
				if (Rng.Unit() < (bUnset ? CloseBeatUnset : CloseBeatSet)) Ball.bBeatsKeeper = true;
			}
		}
		// v0.16 (owner: ratings must matter much more): an AI shot on target is the same contest as the pad's - the finisher
		// against the keeper, the placement for his reach, the time he has, the distance (the v0.10.3 close-range rolls and the
		// v0.15 pad rolls: -pfoldshot)
		float ACurl = 0.f; FVector2D AOff = FVector2D::ZeroVector;
		const bool bAimed = !bNewPad && !bOldShot && PadShotQ < 0.f && AimShot(Pl, From, Target, Power, V, ACurl, AOff);   // v0.19.3: a spot and a height by his finishing (PFOnBall.cpp)
		if (!bOldShot && (Pl.Index != Human || Setup.bWatchOnly || !bNewPad) && !PFAB(60) && PFGkSave::On()) ShotContest(Pl, V, From, false);   // v0.18: one contest for every shot (PFGkSave.cpp)
		else if (!bOldShot && (Pl.Index != Human || Setup.bWatchOnly || !bNewPad) && !PFAB(60))
		{
			const FVector2D Gc = GoalCentre(Pl.Team, true);
			const float Dg = FVector2D::Distance(Pl.Pos, Gc);
			const float Yc = FMath::Abs(Dir.X) > 0.05f ? (float)(From.Y + Dir.Y * (Gc.X - From.X) / Dir.X) : 99.f;
			const FPFPlayer* K = nullptr; for (const FPFPlayer& Q : P) if (Q.bKeeper && Q.Team != Pl.Team && !Q.bSentOff) K = &Q;
			if (K && Dg < 21.f && FMath::Abs(Yc - Gc.Y) < GoalHalf - 0.1f)
			{
				const float Sq = T01(Pl.Setup.Stats.Shooting), Spd = FVector2D(V.X, V.Y).Size();
				const float Pf = FMath::Clamp((FMath::Abs(Yc - K->Pos.Y) - 0.4f) / FMath::Max(1.f, K->A.KeeperReach * 0.85f), 0.f, 1.2f);
				const float Pace = FMath::Clamp((0.75f - FMath::Max(0.5f, (float)FVector2D::Distance(Pl.Pos, K->Pos)) / FMath::Max(8.f, Spd)) / 0.55f, 0.f, 1.f);
				const bool bUnset = K->Vel.Size() > 1.2f || K->Act != EPFAct::None || FMath::Abs(FVector2D::CrossProduct(SafeN(Gc - Pl.Pos), K->Pos - Pl.Pos)) > 1.2f;
				const float Qa = FMath::Clamp(0.45f + 0.25f * Sq + 0.2f * (Rng.Unit() - 0.5f), 0.f, 1.f);
				// (as v0.10.3's close-range roll: full inside 11 m, none past 21 m - the keeper saves a long one himself or not)
				const float Near = FMath::Clamp(1.f - (Dg - 11.f) / 10.f, 0.f, 1.f);
				const float Beat = FMath::Clamp((ShotBeatP(Sq, KeeperQ(Pl.Team), Pf, Pace, Qa, Dg, AIRateW) + (bUnset ? 0.12f : 0.f)) * Near * AIBeatK, 0.f, 0.9f);
				if (Rng.Unit() < Beat) Ball.bBeatsKeeper = true;
			}
		}
		if (bAimed && ACurl != 0.f)
		{
			// the contest was held over the straight line; the ball starts outside it and bends back onto it
			const float Sp = V2(V).Size(), Gx = GoalCentre(Pl.Team, true).X;
			const FVector2D At(Gx, From.Y + V.Y * (Gx - From.X) / (FMath::Abs(V.X) > 0.1f ? V.X : 0.1f));
			const FVector2D Nd = SafeN(At + AOff - From) * Sp; V.X = Nd.X; V.Y = Nd.Y; PendShotCurl = ACurl;
		}
		// v0.10 bug pass: an AI penalty gets the same keeper guess as the pad's (SetPieceLaunch): he commits to a side as it
		// is struck; the wrong way and he is beaten (he used to simply read every AI penalty)
		if (Restart == EPFRestart::Penalty && Phase == EPFPhase::Play && PhaseT < 0.6f && Pl.Index == RestartTaker && !bSPLaunch && !PFAB(42))
		{
			const float Yt = Target.Y - GoalCentre(Pl.Team, true).Y;
			PenWent = FMath::Abs(Yt) < 0.9f ? 0 : (Yt > 0.f ? 1 : -1);
			PenGuess = Rng.Int(3) - 1; PenShotT = 0.f; Diag[53]++;
			Ball.bBeatsKeeper = PenGuess != PenWent;
		}
		// v0.16 sim: 64 goals the contest gave, 65 shots off a rebound (a save or a block), 66 goals from them, 67 goal
		// distance x10, 68 shots the contest gave
		ShotRebound = Ball.LastKind == 17 || Ball.LastKind == 18; if (ShotRebound) Diag[65]++; if (Ball.bBeatsKeeper) Diag[68]++;
		ShotFromD = FVector2D::Distance(Pl.Pos, GoalCentre(Pl.Team, true));
		Shots[Pl.Team]++;
		LastShotTeam = Pl.Team;
		HeatShotT = 1.5f;   // v0.10.3 (P1.1): a shot keeps the crowd loud a moment
		Diag[0]++; { const float Dg = FVector2D::Distance(Pl.Pos, GoalCentre(Pl.Team, true)); Diag[1] += int64(Dg * 10); if (Dg < 12.f) Diag[9]++; }
		Highlight = FMath::Max(Highlight, 2.5f);
		break;
	}
	case EPFKick::Lob: case EPFKick::Punt: case EPFKick::Clear:
	{
		Err = Pl.A.PassErrDeg * 1.2f;
		Dir = Rot(Dir, Rng.Gauss() * Err * 0.5f);
		const float Dd = D * (1.f + Rng.Gauss() * Err * 0.006f);
		const float Vh = FMath::Clamp(Dd * 0.55f + 5.f, 9.f, Type == EPFKick::Punt ? 30.f : 26.f);
		const float Tflight = Dd / Vh * 1.08f;
		V = FVector(Dir * Vh, FMath::Clamp(0.5f * G * Tflight, 3.f, 16.f));
		if (Type == EPFKick::Lob && Pl.CrossPeak >= 0.f)
		{
			// v0.10 cross: up to its peak, and down to the target at CrossZa (head height in the box, chest height for a
			// switch, at his feet for a tap); the pad's ball is accurate, a poor crosser's AI ball less so
			const bool bPadX = Pl.Index == Human && !Setup.bWatchOnly;
			if (bPadX) { Dir = Rot(SafeN(To, Dir), Rng.Gauss() * Err * 0.12f); }
			const float Dc = FMath::Max(3.f, (float)To.Size() * (1.f + Rng.Gauss() * Err * (bPadX ? 0.0015f : 0.004f)));
			const float Z0 = FMath::Max(0.11f, (float)Ball.Pos.Z), Peak = FMath::Max(Pl.CrossPeak, Z0 + 0.3f), Za = FMath::Min(Pl.CrossZa, Peak - 0.05f);
			const float Vz = FMath::Sqrt(2.f * G * (Peak - Z0));
			const float Tf = (Vz + FMath::Sqrt(FMath::Max(0.f, Vz * Vz - 2.f * G * (Za - Z0)))) / G;
			V = FVector(Dir * FMath::Clamp(Dc / FMath::Max(0.3f, Tf), 8.f, 30.f), Vz);
			Pl.CrossPeak = -1.f;
		}
		else if (Gk25.bKick && Pl.bKeeper) V = GkFlight25(Ball.Pos, From + Dir * Dd, 1.2f, Tflight);   // v0.25 gkdist25: it comes down where he aimed it
		break;
	}
	case EPFKick::Chip:
	{
		// LB + B: a soft, high chip that drops in under the bar (over a keeper who has come off his line)
		Err = Pl.A.ShotErrDeg * 0.8f;
		Dir = Rot(Dir, Rng.Gauss() * Err * 0.5f);
		float T = FMath::Clamp(D / 13.f, 0.8f, 2.3f);
		if (Out24())
			for (const FPFPlayer& K : P)
				if (K.bKeeper && K.Team != Pl.Team && !K.bSentOff)
				{
					// v0.23.1: just high enough to clear his hands where he stands, and down under the bar; on his line there is no room over him
					const float F = FMath::Clamp((float(FVector2D::DotProduct(K.Pos - From, Dir)) - 1.1f) / D, 0.f, 1.f);
					if (F > 0.06f && F < 0.9f) for (T = 0.62f; T < 2.0f; T += 0.06f) { const float Vz = (1.2f + 0.5f * G * T * T) / T, Tf = F * T; if (Vz * Tf - 0.5f * G * Tf * Tf > 2.9f) break; }
				}
		V = FVector(Dir * (D / T) * (1.04f + (Out24() ? FMath::Clamp(Rng.Gauss(), -2.5f, 2.5f) * FMath::Lerp(0.12f, 0.03f, T01(Pl.Setup.Stats.Shooting)) : 0.f)), (1.2f + 0.5f * G * T * T) / T);
		Shots[Pl.Team]++; LastShotTeam = Pl.Team; Diag[0]++;
		Highlight = FMath::Max(Highlight, 2.5f);
		break;
	}
	case EPFKick::Throw:
	{
		const float Vh = FMath::Clamp(D * 0.9f + 3.f, 6.f, 16.f);
		V = FVector(Dir * Vh, Pl.bKeeper ? 1.f : 3.5f);
		if (Gk25.bKick && Pl.bKeeper && D > 19.f) V = GkFlight25(Ball.Pos, From + Dir * (D - 3.5f), 0.11f, FMath::Clamp(D / 17.f, 0.9f, 1.9f));   // v0.25: over an opponent's reach, down in front of his man
		break;
	}
	case EPFKick::Header:
	{
		Err = 12.f * (1.f - T01(Pl.Setup.Stats.Heading)) + 3.f;
		Dir = Rot(Dir, Rng.Gauss() * Err * 0.5f);
		if (!AimHeader(Pl, From, Target, Receiver, V))   // v0.19.3 (PFOnBall.cpp)
		V = FVector(Dir * FMath::Lerp(8.f, 18.f, T01(Pl.Setup.Stats.Heading)), Rng.Range(-1.f, 2.f));
		if (PFGkSave::On()) ShotContest(Pl, V, From, true);   // v0.18: a header at goal is the same contest (PFGkSave.cpp)
		break;
	}
	default:  // ground pass / through ball
	{
		Diag[7]++;
		// v0.8 assisted pass (owner: "predetermined, assisted, snappy, landing at the receiver's feet"): a short pass to a
		// chosen team-mate is aimed where he will be when it arrives, struck firmly and steered onto his feet in flight
		// (Ball.Guide, BallPhysics). The pad's side never misplaces one; AI passers keep a little of their error.
		const bool bAssist = Receiver >= 0 && Type == EPFKick::Pass && P.IsValidIndex(Receiver) && !bPendSpace;   // v0.9.8: a ball into space isn't steered
		const bool bPadSide = (Pl.Team == 0 ? Setup.Home.bHuman : Setup.Away.bHuman) && !Setup.bWatchOnly;
		if (bAssist)
		{
			const FPFPlayer& Rc = P[Receiver];
			FVector2D Meet = Rc.Pos;
			for (int32 It = 0; It < 3; ++It)
			{
				const float Dm = FMath::Max(1.f, (float)FVector2D::Distance(Meet, From));
				float Tf = 0.f; PFBallPhys::GroundDist(RollSpeedFor(Dm, PassArrive(Dm, bPadSide), Surf), PassArrive(Dm, bPadSide), PassSpin, Surf, &Tf, 1.f / 30.f);
				Meet = Rc.Pos + Rc.Vel * FMath::Min(Tf, 1.5f) * 0.5f;   // receivers check their run as it comes (TeamAI)
			}
			To = Meet + Rc.Facing * 0.3f - From; Dir = SafeN(To, Dir);
		}
		const float Dp = FMath::Max(1.f, (float)To.Size());
		// v0.14 (owner: "if the guy's horrible passing, and I go to hit the ball long, it's not going to be super accurate"):
		// the line and the pace are off by the study's spread for his passing, the length, the man on him and his body
		// shape (PFBallPhys::PassSigma); drawn once at the kick, never more than 2.5 sigma. The pad's side gets no pass.
		float PaceMul = 1.f;
		{
			float Opp = 99.f;
			for (const FPFPlayer& O : P) if (O.Team != Pl.Team && !O.bSentOff) Opp = FMath::Min(Opp, (float)FVector2D::Distance(O.Pos, Pl.Pos));
			const float Body = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((float)FVector2D::DotProduct(SafeN(Pl.Facing, Dir), Dir), -1.f, 1.f)));
			float SigDeg = 0.f, SigPace = 0.f; PFBallPhys::PassSigma(T01(Pl.Setup.Stats.Passing), Dp, Opp, Body, SigDeg, SigPace);
			if (Pl.bSprint) { SigDeg *= 1.25f; SigPace *= 1.15f; }
			if (PFAB(60) || PFAB(61)) SigDeg = SigPace = 0.f;   // A/B: no pass error (playtest comparison)
			Err = FMath::Clamp(Rng.Gauss(), -2.5f, 2.5f) * SigDeg; PaceMul = 1.f + FMath::Clamp(Rng.Gauss(), -2.5f, 2.5f) * SigPace;
			Dir = Rot(Dir, Err); LastPassErrDeg = Err; LastPassPace = PaceMul; LastPassSigDeg = SigDeg; LastPassSigPace = SigPace;
		}
		if (bAssist)
		{
			// v0.14 (owner: "when we pass to a player, the ball will automatically make it to that player. But if it's a bad
			// pass..."): weighted to reach his feet at PassArrive m/s, slowing all the way (friction and drag, no held pace);
			// its pace is off by PaceMul and its line by the error above, and the steering bends it no more than 1.5 deg
			Ball.GuideV = RollSpeedFor(Dp, PassArrive(Dp, bPadSide), Surf) * (0.97f + 0.03f * Pl.A.PassPower);
			V = FVector(Dir * FMath::Min(Ball.GuideV * PaceMul, 34.f), 0.f);
			Ball.Owner = -1; Ball.Vel = V; Ball.LastKind = (int32)Type; Ball.Pos.Z = 0.11f; Ball.Guide = Receiver; Ball.Spin = PassSpin * V.Size();
			Ball.GuideDir0 = Dir;
			if (PFAB(61)) { Ball.GuideV = FMath::Clamp(14.f + Dp * 0.25f, 16.f, 22.f); if (PendPassCharge >= 0.f && bPadSide) Ball.GuideV = FMath::Clamp(15.f + Dp * 0.22f + 4.f * PendPassCharge + 3.f * (Pl.A.PassPower - 1.f) * 5.f, 15.f, 27.f); Ball.Vel = V = FVector(Dir * Ball.GuideV, 0.f); Ball.GuideDir0 = bPadSide ? Dir : FVector2D::ZeroVector; }   // A/B: v0.13's guided pass
			Sfx.Add(TEXT("kick_pass")); Ball.LastTouch = Pl.Index; Ball.LastTeam = Pl.Team; Ball.Curl = 0;
			Pl.NoTouch = 0.3f; Pl.KickTarget = Receiver;
			const FPFTeamSetup& TS0 = Pl.Team == 0 ? Setup.Home : Setup.Away;
			if (TS0.bHuman && !Setup.bWatchOnly) SwitchHuman(Receiver);
			return;
		}
		// weighted to arrive at the receiver's feet still rolling, better passers a touch crisper
		const float Arrive = FMath::Clamp(6.f + D * 0.12f, 7.f, 11.f);
		float Spd = FMath::Clamp(RollSpeedFor(D, Arrive, Surf) * (0.92f + 0.08f * Pl.A.PassPower) * PaceMul, 4.f, 32.f);
		V = FVector(Dir * Spd, 0.4f);
		// v0.9.8: the pad's ball into space: weighted to stop where the bar asked (still rolling 1.5 m/s there)
		if (bPendSpace) V = FVector(Dir * FMath::Clamp(RollSpeedFor(D, 1.5f, Surf) * PaceMul, 3.f, 32.f), 0.f);
		if (Type == EPFKick::Through)
		{
			// v0.9.4: weighted so it reaches the space as the runner does, still rolling (1.5 .. 7 m/s), or lofted over the
			// top when the ground lane is shut; a poor passer gets the weight wrong (+-10% at 20, +-1% at 90)
			const float Weight = PaceMul;   // v0.14: the study's pace error
			if (PendThroughT < -0.01f) V = PFThroughLoftV(Dir, FMath::Max(8.f, D - 2.5f), -PendThroughT) * FVector(Weight, Weight, 1.f);
			else V = FVector(Dir * PFThroughGroundV0(D, PendThroughT > 0.f ? PendThroughT : D / 7.f, Surf, P.IsValidIndex(Receiver) ? RunnerSpeed(P[Receiver], true) + 2.f : 6.5f) * Weight, 0.4f);
			PendThroughT = 0.f;
		}
		break;
	}
	}
	ShotBy26 = Type == EPFKick::Shot || Type == EPFKick::Chip || Type == EPFKick::Volley || (Type == EPFKick::Header && Receiver < 0) ? Pl.Index : -1;
	Ball.Owner = -1;
	Ball.Vel = V;
	Ball.LastKind = (int32)Type;
	Ball.Pos.Z = FMath::Max(Ball.Pos.Z, 0.11f);
	Sfx.Add(Type == EPFKick::Shot || Type == EPFKick::Punt || Type == EPFKick::Clear ? FName(TEXT("kick_shot")) : Type == EPFKick::Header ? FName(TEXT("kick_header")) : Type == EPFKick::Throw ? FName() : FName(TEXT("kick_pass")));
	Ball.LastTouch = Pl.Index; Ball.LastTeam = Pl.Team;
	Ball.Curl = 0;
	if (Type == EPFKick::Shot && PendShotCurl != 0.f) { Ball.Curl = PendShotCurl; PendShotCurl = 0.f; }   // v0.16: a finesse shot bends in
	{
		// v0.14: spin off the boot (r*w along its line): a side-foot pass half rolls already, a drive skids, a ball lofted
		// over the top, chipped or crossed carries backspin and checks when it lands
		const float Hs = V2(Ball.Vel).Size();
		Ball.Spin = (Type == EPFKick::Pass || Type == EPFKick::Through) && Ball.Vel.Z < 1.f ? PassSpin * Hs : (Type == EPFKick::Through || Type == EPFKick::Chip || Type == EPFKick::Lob) ? -0.35f * Hs : 0.f;
	}
	// v0.9.4 (owner: "add a speed boost to the player that is supposed to run along with it and retrieve it"): the
	// through ball's runner gets a burst while it travels; any other kick ends everyone's
	for (FPFPlayer& Q : P) Q.BoostT = 0.f;
	Ball.ThroughT = 0.f;
	if (Type == EPFKick::Through && P.IsValidIndex(Receiver))
	{
		FPFPlayer& Rr = P[Receiver];
		Ball.ThroughAim = Target;
		Rr.BoostMul = ThroughBoostFor(Rr); Rr.BoostT = 6.f; Rr.RunT = 0.f; Rr.bSettled = false;
		SpawnDust(Rr.Pos, -SafeN(Target - Rr.Pos), 5, 2.f);   // he digs in and goes
	}
	if (Pl.Index == Human && (Type == EPFKick::Shot || Type == EPFKick::Lob || Type == EPFKick::Chip || Type == EPFKick::Volley)) { AfterT = 0; AftRef = PadRaw; }
	// v0.10.5 (play test: the pad's man ran onto his own soft pass into space, 2.5 m on, again and again): a pass, through
	// ball or lob with no team-mate on the end of it is left alone for half a second, so it travels as a pass
	Pl.NoTouch = (!bOldAtmos && Receiver < 0 && (Type == EPFKick::Pass || Type == EPFKick::Through || Type == EPFKick::Lob)) ? 0.5f : 0.3f;
	Pl.KickTarget = Receiver;
	// control follows the ball to the receiver on the human team (ISS style)
	const FPFTeamSetup& TS = Pl.Team == 0 ? Setup.Home : Setup.Away;
	if (TS.bHuman && !Setup.bWatchOnly && Receiver >= 0 && Type != EPFKick::Shot && Type != EPFKick::Chip) SwitchHuman(Receiver);
	else if (TS.bHuman && !Setup.bWatchOnly && Pl.bKeeper && Pl.Index == Human)
	{
		int32 Best = -1; float BD = 1e9;
		for (const FPFPlayer& Q : P) if (Q.Team == Pl.Team && !Q.bKeeper && !Q.bSentOff) { const float Dd = FVector2D::DistSquared(Q.Pos, Target); if (Dd < BD) { BD = Dd; Best = Q.Index; } }
		SwitchHuman(Best);
	}
}

// v0.16 (owner: ball trajectories should be more deterministic, so a man can read a rebound): a shot off a body glances
// off it like off a post - mirrored about the line from his middle to the ball, a quarter to a half of its pace, a little
// noise - instead of flying off anywhere in a 140 degree fan; a keeper's spill goes back out and away from the middle of
// his goal, not left or right at random. -pfoldbounce: the old scatter.
FVector FPFMatch::BodyDeflect(const FVector& V, FVector2D Body)
{
	const FVector2D In = SafeN(FVector2D(V.X, V.Y));
	const FVector2D N = SafeN(V2(Ball.Pos) - Body, -In);
	FVector2D R = In - 2.f * FVector2D::DotProduct(In, N) * N;
	if (FVector2D::DotProduct(R, -In) < -0.2f) R = SafeN(R - In * 0.6f, -In);   // a glance still loses most of its line
	const float Glance = FMath::Clamp(FVector2D::DotProduct(R, In) * 0.5f + 0.5f, 0.f, 1.f);
	const float Sp = FVector2D(V.X, V.Y).Size() * (0.26f + 0.22f * Glance + Rng.Range(-0.03f, 0.03f));
	return FVector(SafeN(Rot(R, Rng.Range(-12.f, 12.f)), -In) * Sp, 0.8f + 0.8f * Rng.Unit());
}

FVector FPFMatch::KeeperSpill(const FVector& V, const FPFPlayer& K)
{
	const float Gy = GoalCentre(K.Team, false).Y;
	const float Off = (float)Ball.Pos.Y - Gy;
	const float Side = FMath::Abs(Off) > 0.25f ? FMath::Sign(Off) : (FMath::Abs(V.Y) > 0.5f ? FMath::Sign(V.Y) : (FMath::Sign((float)K.Pos.Y - Gy) != 0.f ? FMath::Sign((float)K.Pos.Y - Gy) : 1.f));
	FVector Out(-V.X * (0.22f - 0.04f * Reb25K()), V.Y * 0.35f + Side * (4.5f + 1.3f * Reb25K() + Rng.Range(-0.8f, 0.8f)), 1.8f);
	SpillAway25(K, Out);   // v0.25 spill25: not back to the man who struck it
	return Out;
}

void FPFMatch::BallPhysics(float Dt)
{
	if (NetKeep(Dt)) return;   // v0.18 netkeep: after a goal the net holds the ball (PFBallPlay.cpp)
	if (Ball.Owner >= 0)
	{
		Ball.Spin = FVector2D(Ball.Vel.X, Ball.Vel.Y).Size();   // at his feet it rolls
		FPFPlayer& O = P[Ball.Owner];
		const float BodyK = HeightScale * 2.f;   // v0.9: distances that must read against the drawn body (1 at v0.8's half size)
		const FVector2D Foot = O.Pos + O.Facing * (0.55f + 0.12f * (BodyK - 1.f));   // 0.67 m at true size: at the boot, not a step away
		const FVector2D BP = V2(Ball.Pos);
		const float Spd = O.Vel.Size();
		if (O.bKeeper && bKeeperHands && !(O.Act == EPFAct::Clip && O.PendingKick != EPFKick::None))
		{
			// held in the gloves, never behind his own line
			FVector2D Hold = O.Pos + O.Facing * 0.3f;
			Hold.X = FMath::Clamp(Hold.X, -HalfLen + 0.35f, HalfLen - 0.35f);
			Ball.Pos = FVector(Hold, 1.0f); Ball.Vel = FVector::ZeroVector; return;
		}
		if (O.Act == EPFAct::Clip && (O.PendingKick == EPFKick::Throw || (O.bKeeper && O.PendingKick == EPFKick::Punt)))
		{
			// held in the hands until the release frame (throw-ins are taken from just outside the line)
			FVector2D Hold = O.Pos + O.Facing * 0.3f;
			Hold.Y = FMath::Clamp(Hold.Y, -HalfWid + 0.25f, HalfWid - 0.25f);
			Hold.X = FMath::Clamp(Hold.X, -HalfLen + 0.35f, HalfLen - 0.35f);
			Ball.Pos = FVector(Hold, O.bKeeper ? 1.0f : 1.9f); Ball.Vel = FVector::ZeroVector;
			return;
		}
		if (Spd < 1.2f)
		{
			// standing: ball settles at the feet
			const FVector2D NP = FMath::Lerp(BP, Foot, FMath::Min(1.f, Dt * 10.f));
			Ball.Vel = FVector(O.Vel, 0); Ball.Pos = FVector(NP, 0.11f);
			O.DribbleDir = O.Facing; O.TouchPhase = 0;
		}
		else
		{
			// Dribbling is scripted, not simulated: the ball is touched on the foot-contact frames of the run cycle
			// (every step for good close control, every other step when sprinting or for heavy-touch players), then
			// rolls out ahead and comes back to the next contact. Control sets how far it runs from the boots.
			const FVector2D Mv = SafeN(O.Vel, O.Facing);
			// a sharp cut at speed can lose a poorly controlled ball (the old direction keeps it)
			const bool bCut = FVector2D::DotProduct(Mv, O.DribbleDir) < -0.1f;
			if (bCut && Spd > 6.f && O.Index != Human && Rng.Unit() < O.A.FirstTouchErr * 0.25f)   // AI only, one roll per cut: the ball snaps round if he keeps it
			{
				Ball.Owner = -1; Ball.Vel = FVector(O.DribbleDir * Spd * 1.1f, 0); O.NoTouch = 0.3f; Ball.LastTouch = O.Index; Ball.LastTeam = O.Team; Diag[6]++;
				return;
			}
			O.DribbleDir = Mv;                                        // the ball swings round with the body at once (arcade)
			const float Steps = O.Gait * 2.f;                         // steps taken
			const float U = FMath::Frac(Steps);                       // a touch every step: the ball never leaves the boots (ISS)
			const float Amp = FMath::Clamp(O.A.TouchDist * 0.08f, 0.03f, 0.24f) * (O.bSprint ? 1.6f : 1.f) * BodyK;
			const float Ahead = 0.24f * BodyK + Amp * FMath::Sin(U * PI);     // metres, scaled so it reads as at the feet
			const float Side = 0.04f * BodyK * FMath::Cos(PI * Steps);        // swaps feet smoothly, one step to the next
			const FVector2D Lat(-O.DribbleDir.Y, O.DribbleDir.X);
			const FVector2D NP = O.Pos + O.DribbleDir * Ahead + Lat * Side;
			// the ball's velocity is the carrier's: AI prediction, the camera lead and anyone reading Ball.Vel see a smooth run,
			// not the in-out of the touches
			Ball.Vel = FVector(O.Vel, 0);
			Ball.Pos = FVector(NP, 0.11f);
			// a touch that runs out from the boots can be nicked by an opponent who gets a foot to it
			// v0.9: a rate per second, not 5% per 120 Hz step (that took the ball off the pad's dribbler almost at once:
			// owner "I can't get past anybody")
			const bool bPadCarrier = O.Index == Human && !Setup.bWatchOnly;
			static const float PadNickK = []() { float V = 0.5f; FParse::Value(FCommandLine::Get(), TEXT("pfbpadnick="), V); return V; }();   // v0.19.3
			static const float NickK = []() { float V = 1.2f; FParse::Value(FCommandLine::Get(), TEXT("pfbnick="), V); return V; }();   // v0.19.2
			static const float MateNickK = []() { float V = 0.4f; FParse::Value(FCommandLine::Get(), TEXT("pfbmatenick="), V); return Bal22() ? V : 1.f; }();   // v0.21.5: the player's team-mates taking it off the computer's man by themselves
			const bool bMates = Bal22() && !Setup.bWatchOnly && P.IsValidIndex(Human) && P[Human].Team != O.Team;
			const float NickP = 1.f - FMath::Exp(-Dt * (bPadCarrier && FeelOn(F_Hold) ? 0.55f : 1.f) * (Drawn34() ? (O.Team == Setup.MouseTeam ? 0.35f : Is35(MD_Score) ? 1.f : 2.6f) : Fresh31() ? CalmK(CK_FreshK) : 1.f) * (bPadCarrier ? 0.7f + 2.5f * O.A.FirstTouchErr : AttackOn() ? NickK + 3.f * O.A.FirstTouchErr : 6.f));   // v0.11.3 (owner: "I'm getting stopped everywhere I go"): was 1.2 + 2 x, any defender
			if (Ahead > (bPadCarrier ? 0.26f : 0.30f) * BodyK)
				for (FPFPlayer& D : P)
					if (D.Team != O.Team && !D.bSentOff && !D.bKeeper && D.NoTouch <= 0 && D.Act == EPFAct::None && FVector2D::Distance(D.Pos + D.Facing * 0.3f, NP) < (bPadCarrier ? 0.45f : 0.6f)
						&& Rng.Unit() < NickP * (bPadCarrier ? 0.4f + 0.8f * D.A.TackleWin : D.Index == Human && !Setup.bWatchOnly ? PadNickK : bMates ? MateNickK : 1.f) * (FParse::Param(FCommandLine::Get(), TEXT("pfoldread")) ? 1.f : FMath::Clamp(1.f - ReadTackleK * ClassGap(O.Setup.Stats, D.Setup.Stats) * DuelK(O), 0.4f, 1.4f)))   // v0.16: the gap in class
					{
						Ball.Owner = -1; { const FVector2D Lt(-O.DribbleDir.Y, O.DribbleDir.X); const float Sg = FVector2D::DotProduct(D.Pos - O.Pos, Lt) > 0 ? -1.f : 1.f; Ball.Vel = FVector(SafeN(Lt * Sg - O.DribbleDir * 0.3f) * 3.5f, 0.f); Ball.LastKind = 16; } Ball.LastTouch = D.Index; Ball.LastTeam = D.Team;
						O.NoTouch = 0.4f; Diag[4]++; if (bPadCarrier) ++PT_PadNicked;
						if (Calm31For(D.Team) && !(D.Index == Human && !Setup.bWatchOnly) && Rng.Unit() < CalmK(CK_Take)) { Ball.Owner = D.Index; Ball.Vel = FVector::ZeroVector; Ball.LastKind = 0; O.NoTouch = 0.6f; }   // v0.31: he comes away with it (the player's own man never does it by himself)
						break;
					}
			O.TouchPhase = U;
		}
	}
	// integrate
	FVector& V = Ball.Vel;
	if (Ball.Pos.Z > 0.12f || V.Z > 0.1f)
	{
		V.Z -= G * Dt;
		PFBallPhys::Air(V, Ball.Spin, Dt);   // v0.14: drag through the drag crisis (0.012 v^2 was half too weak below 10 m/s)
	}
	else
	{
		FVector2D H(V.X, V.Y);
		PFBallPhys::Ground(H, Ball.Spin, Surf, Dt);   // v0.14: skid, then roll on this grass; it always stops
		V.X = H.X; V.Y = H.Y; V.Z = 0;
	}
	// v0.8 assisted pass: steered onto the receiver's feet (he may move a little while it travels); it turns loose the
	// moment it is touched, deflected, lifted, or he runs away from it
	if (Ball.Owner < 0 && Ball.Guide >= 0)
	{
		const FPFPlayer& Rc = P[Ball.Guide];
		const FVector2D H2(V.X, V.Y); const float Sp = H2.Size();
		const FVector2D To = Rc.Pos + Rc.Facing * 0.3f - V2(Ball.Pos);
		const float Dd = To.Size();
		if (Ball.LastKind != int32(EPFKick::Pass) || Ball.Pos.Z > 0.6f || Rc.bSentOff || Rc.Act == EPFAct::Fall || Sp < 1.f || Dd < 0.15f
			|| FVector2D::DotProduct(H2 / Sp, To / Dd) < 0.4f)
			Ball.Guide = -1;
		else
		{
			FVector2D Nd = SafeN(FMath::Lerp(H2 / Sp, To / Dd, FMath::Min(1.f, Dt * 7.f)));
			// v0.9.8 (ISS study): it visibly goes where it was struck - the pad's pass is steered no more than 6 deg off its line
			// v0.14: no more than 1.5 deg off the line it was really struck on (a misplaced pass stays misplaced)
			if (!Ball.GuideDir0.IsZero() && !PFAB(8) && FVector2D::DotProduct(Nd, Ball.GuideDir0) < (PFAB(61) ? 0.99452f : 0.99966f))
				Nd = SafeN(Rot(Ball.GuideDir0, FVector2D::CrossProduct(Ball.GuideDir0, Nd) > 0.f ? (PFAB(61) ? 6.f : 1.5f) : (PFAB(61) ? -6.f : -1.5f)));
			// v0.14 (owner: "it rolls forever"): the steering turns it, it never holds its pace - friction and drag slow it
			const float Ns = PFAB(61) ? FMath::Max(Ball.GuideV, 4.f) : Sp;   // A/B 61: v0.13 held its pace while guided
			V.X = Nd.X * Ns; V.Y = Nd.Y * Ns;
		}
	}
	if (Ball.Owner < 0 && FMath::Abs(Ball.Curl) > 0.01f)
	{
		const FVector2D H2(V.X, V.Y); const float Sp = H2.Size();
		if (Sp > 2.f) { const FVector2D Left(-H2.Y / Sp, H2.X / Sp); V.X += Left.X * Ball.Curl * Dt; V.Y += Left.Y * Ball.Curl * Dt; }
		Ball.Curl *= FMath::Exp(-Dt * 0.9f);
	}
	Ball.Pos += V * Dt;
	if (Ball.Pos.Z < 0.11f)
	{
		Ball.Pos.Z = 0.11f;
		// v0.9.2: a livelier, more natural bounce on turf (vertical restitution 0.6; the skid takes a little pace off)
		if (V.Z < -0.3f)
		{
			if (V.Z < -4.f) Sfx.Add(TEXT("ball_bounce"));
			// v0.14: it keeps 45-72% of its fall by how hard it lands; backspin (over the top, chips) checks it, topspin skips on
			PFBallPhys::Bounce(V, Ball.Spin, Surf);
		}
		else V.Z = 0;
	}
	Ball.Roll += FVector2D(V.X, V.Y).Size() * Dt;
	// shots can be blocked by a body in the way
	static const bool bOldBounce = FParse::Param(FCommandLine::Get(), TEXT("pfoldbounce"));
	if (Ball.Owner < 0 && Ball.LastKind == (int32)EPFKick::Shot && Ball.Pos.Z < 1.4f && FVector2D(V.X, V.Y).SizeSquared() > 100.f)
		for (FPFPlayer& B : P)
		{
			if (B.Team == Ball.LastTeam || B.bKeeper || B.bSentOff || B.NoTouch > 0 || B.Act == EPFAct::Fall) continue;
			if (FVector2D::Distance(B.Pos, V2(Ball.Pos)) < 0.36f)
			{
				if (bOldBounce)
				{
					const float Sp = FVector2D(V.X, V.Y).Size() * Rng.Range(0.2f, 0.45f);
					const FVector2D Dir = SafeN(Rot(-FVector2D(V.X, V.Y), Rng.Range(-70.f, 70.f)));
					V = FVector(Dir * Sp, Rng.Range(0.5f, 3.f));
				}
				else V = BodyDeflect(V, B.Pos);
				Ball.LastTouch = B.Index; Ball.LastTeam = B.Team; Ball.LastKind = 17; B.NoTouch = 0.25f;
				Sfx.Add(TEXT("ball_bounce")); Diag[29]++;
				break;
			}
		}
	// keepers block shots that come at them (no dive needed)
	if (Ball.Owner < 0 && FVector2D(V.X, V.Y).SizeSquared() > 64.f)
		for (FPFPlayer& K : P)
		{
			if (!K.bKeeper || K.NoTouch > 0 || K.Act == EPFAct::Dive || Ball.LastTeam == K.Team) continue;
			if (Ball.bBeatsKeeper && Ball.LastKind == int32(EPFKick::Shot)) continue;
			const float Kee = T01(K.Setup.Stats.Keeping);
			// v0.9.3: a passive block only when the ball hits his body; reaching for it is a dive (KeeperAI)
			// v0.23.1 aim24: one he has read and has no time to dive at is stopped with a hand or a foot as it passes him
			const FVector2D Kb = K.Pos - V2(Ball.Pos), Bd = SafeN(FVector2D(V.X, V.Y));
			const bool bReflex = Aim24() && Ball.bSaved && Kb.Size() < 1.25f && FVector2D::DotProduct(Kb, Bd) < 0.2f && FVector2D::DotProduct(Kb, Bd) > -0.35f;
			if ((bReflex || FVector2D::Distance(K.Pos, V2(Ball.Pos)) < 0.32f + Kee * 0.12f) && Ball.Pos.Z < (bReflex ? 2.6f : 2.3f))
			{
				// outside his area he can only block it with his body
				const bool bCatch = InOwnBox(K.Team, V2(Ball.Pos)) && Rng.Unit() < 0.3f + 0.6f * Kee;
				if (bCatch) { GiveKeeperHands(K); StartClip(K, Ball.Pos.Z > 1.4f ? TEXT("gk_catch_high") : TEXT("gk_catch")); }
				else { V = bOldBounce ? FVector(-V.X * 0.3f, V.Y * 0.5f + Rng.Range(-4.f, 4.f), 2.f) : KeeperSpill(V, K); Ball.LastKind = 18; }
				Ball.LastTouch = K.Index; Ball.LastTeam = K.Team; K.NoTouch = 0.3f;
				SetBanner(TEXT("SAVE!"), 0.8f); Diag[2]++;
				Sfx.Add(bCatch ? FName(TEXT("catch")) : FName(TEXT("crowd_ooh")));
				break;
			}
		}
	// in the net after a goal: the back and sides of the net catch it, soak up its speed, and the net bulges back
	if (Phase == EPFPhase::Goal && FMath::Abs(Ball.Pos.X) > HalfLen)
	{
		const float Sx = FMath::Sign(Ball.Pos.X), Back = HalfLen + 1.85f;
		const int32 g = Sx > 0 ? 1 : 0;
		if (FMath::Abs(Ball.Pos.X) > Back)
		{
			Ball.Pos.X = Sx * Back;
			if (V.X * Sx > 0) { NetHitV[g] = FMath::Abs(V.X); NetHitT[g] = 0; V.X = -V.X * 0.1f; Sfx.Add(TEXT("net")); }
			V.Y *= 0.4f; V.Z = FMath::Min(V.Z, 0.f);
		}
		if (FMath::Abs(Ball.Pos.Y) > GoalHalf - 0.15f) { Ball.Pos.Y = FMath::Sign(Ball.Pos.Y) * (GoalHalf - 0.15f); V.Y = -V.Y * 0.15f; }
		if (Ball.Pos.Z > GoalH - 0.12f) { Ball.Pos.Z = GoalH - 0.12f; V.Z = -FMath::Abs(V.Z) * 0.2f; }
		V *= FMath::Exp(-Dt * 2.2f);
	}
	// goal frame: posts and bar
	for (int32 g = -1; g <= 1; g += 2)
	{
		const float GX = g * HalfLen;
		if (FMath::Abs(Ball.Pos.X - GX) < 0.25f)
		{
			for (float PY : { -GoalHalf, GoalHalf })
				if (FMath::Abs(Ball.Pos.Y - PY) < 0.2f && Ball.Pos.Z < GoalH) { V.Y = -V.Y * 0.6f; V.X = -V.X * 0.5f; Ball.Pos.Y = PY + FMath::Sign(Ball.Pos.Y - PY) * 0.21f; if (!PFAB(45)) Ball.bBeatsKeeper = false; SetBanner(TEXT("POST!"), 0.8f); Sfx.Add(TEXT("post")); Sfx.Add(TEXT("crowd_ooh")); Woodwork(); }
			// v0.21.2: off the round of the bar, the way it was hit, and clear of it. It used to be halved and turned round every tick
			// it was near: about one match in a hundred it stopped dead in the air against the bar, and nobody could get it
			const FVector2D Bd(Ball.Pos.X - GX, Ball.Pos.Z - GoalH); const float Bl = Bd.Size(), Bv = Bl > 1e-3f ? (V.X * Bd.X + V.Z * Bd.Y) / Bl : 0.f;
			if (FMath::Abs(Ball.Pos.Y) < GoalHalf && Bl < 0.22f && Bl > 1e-3f && Bv < 0.f) { const FVector2D Bn = Bd / Bl; V.X -= 1.5f * Bv * Bn.X; V.Z -= 1.5f * Bv * Bn.Y; V.X *= 0.8f; Ball.Pos.X = GX + Bn.X * 0.23f; Ball.Pos.Z = GoalH + Bn.Y * 0.23f; if (!PFAB(45)) Ball.bBeatsKeeper = false; SetBanner(TEXT("CROSSBAR!"), 0.8f); Sfx.Add(TEXT("post")); Sfx.Add(TEXT("crowd_ooh")); Woodwork(); }
		}
	}
}

void FPFMatch::Possession(float Dt)
{
	if (Ball.Owner >= 0) return;
	// v0.17 (owner, volley_01: "this is a bicycle kick"): the overhead kick, rare - a team-mate's cross dropping to about head
	// height onto a man near goal with his back to it; he goes up for it a third of a second early (MovePlayers strikes it)
	static const bool bOldBike = FParse::Param(FCommandLine::Get(), TEXT("pfoldbike"));   // v0.16's overhead kick (a waist-high ball, back to goal)
	const bool bPadLoose = Loose24() && !Setup.bWatchOnly && P.IsValidIndex(Human) && bPreShot;   // v0.23.1: B is down for it: any loose ball in the air will do, whoever played it
	if (!bOldAtmos && !bOldBike && Ball.Pos.Z > 1.f && Ball.Vel.Z < 2.f && (bPadLoose || Ball.LastKind == int32(EPFKick::Lob) || Ball.LastKind == int32(EPFKick::Header)))
	{
		const FVector B3 = Ball.Pos + Ball.Vel * BikeLead - FVector(0, 0, 0.5f * G * BikeLead * BikeLead);
		if (B3.Z > 1.45f && B3.Z < 2.4f)
			for (FPFPlayer& Pl : P)
			{
				const bool bHis = bPadLoose && Pl.Index == Human;   // (after his own chest too)
				if (Pl.bKeeper || Pl.bSentOff || Pl.NoTouch > 0 || Pl.Act != EPFAct::None || (!bHis && (Pl.Team != Ball.LastTeam || Pl.Index == Ball.LastTouch || (Ball.LastKind != int32(EPFKick::Lob) && Ball.LastKind != int32(EPFKick::Header))))) continue;
				if (HandsOff(Pl) && Pl.Index != Human) continue;   // v0.21.1
				if (bHis && bChestOn && ChestLow24()) continue;   // v0.24: he has turned his chest to it, not his back on goal
				const FVector2D Goal = GoalCentre(Pl.Team, true);
				if (FVector2D::Distance(Pl.Pos, V2(B3)) > (bHis ? 1.05f : 0.9f) || FVector2D::Distance(Pl.Pos, Goal) > (bHis ? 17.f : 14.f) || FVector2D::DotProduct(Pl.Facing, SafeN(Goal - Pl.Pos)) > -0.55f) continue;
				const bool bPad = Pl.Index == Human && !Setup.bWatchOnly;
				if (bPad ? (BufShoot <= 0.f && !bPreShot) : (!bForceBike && Rng.Unit() > 0.12f + 0.25f * T01(Pl.Setup.Stats.Shooting) * T01(Pl.Setup.Stats.Agility))) { Pl.NoTouch = 0.25f; continue; }
				if (Pl.Team == OffsideTeam && Pl.Index < 32 && (OffsideMask & (1u << Pl.Index))) { Offside(Pl); return; }
				StartClip(Pl, TEXT("bicycle")); Pl.KickAim = Goal + FVector2D(0, Rng.Range(-3.f, 3.f));
				if (bPad && Aim24()) { int32 Zn; float Sd; Pl.KickAim = Goal + FVector2D(0, AimY24(Pl, PadRaw, 1.0f, Zn, Sd)); }   // v0.23.1
				if (bPad) { BufShoot = 0.f; bPreShot = bPreShotHeld = false; }
				return;
			}
	}
	// headers: ball at head height near a player who is not busy
	if (Ball.Pos.Z > 1.3f && Ball.Pos.Z < 2.7f)
	{
		for (FPFPlayer& Pl : P)
		{
			if (Pl.bKeeper || Pl.bSentOff || Pl.NoTouch > 0 || Pl.Act != EPFAct::None) continue;
			if (FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) > 0.5f + Pl.A.HeadReach * 0.25f) continue;
			const bool bAsk = HandsOff(Pl) && Pl.Index == Human && PadAsks();   // v0.21.1: the pad's side heads it only when a button says so
			if (HandsOff(Pl) && !bAsk) continue;
			if (bAsk && (bChestOn || (Ball.Pos.Z < 1.56f && ChestSet24(Pl)) || (ChestOwn24(Pl) && bPreShot))) continue;   // v0.23.1: on the chest first, then the volley
			if (Pl.Team == OffsideTeam && Pl.Index < 32 && (OffsideMask & (1u << Pl.Index))) { Offside(Pl); return; }
			if (!bAsk && Rng.Unit() > HeadWinP(Pl, 0.15f + 0.6f * T01(Pl.Setup.Stats.Heading))) { Pl.NoTouch = 0.3f; continue; }   // v0.18 crosshead: the man a cross is for wins it more
			const FVector2D Goal = GoalCentre(Pl.Team, true);
			// v0.11.4: a low one near goal, met on the run, is a diving header
			const bool bDiveH = !bOldAtmos && Ball.Pos.Z < 1.8f && FVector2D::Distance(Pl.Pos, Goal) < 14.f && Pl.Vel.Size() > 2.5f;
			StartClip(Pl, bDiveH ? TEXT("header_dive") : TEXT("header"));
			StrikeNow(Pl);   // v0.18 strikesync: drawn from its contact frame, the frame the ball leaves on
			if (bAsk)
			{
				if (bDiveH) Pl.Facing = SafeN(Goal - Pl.Pos, Pl.Facing);
				PadHeadAim(Pl); Kick(Pl, EPFKick::Header, Pl.KickAim, 0.7f, Pl.KickTarget); PadKickDone(Pl);
				if (bDiveH) Pl.NoTouch = 0.9f;
				return;
			}
			if (bDiveH) Pl.Facing = SafeN(Goal - Pl.Pos, Pl.Facing);
			FVector2D Aim;
			if (FVector2D::Distance(Pl.Pos, Goal) < 18.f) { Aim = Goal + FVector2D(0, Rng.Range(-3.f, 3.f)); Shots[Pl.Team]++; LastShotTeam = Pl.Team; }
			else { const int32 R = BestPassTarget(Pl, FVector2D(AttackDir(Pl.Team), 0), false); Aim = R >= 0 ? P[R].Pos : Pl.Pos + FVector2D(AttackDir(Pl.Team) * 15.f, 0); }
			if (BallOn()) { HeadTarget(Pl); Aim = Pl.KickAim; if (Pl.KickTarget >= 0 && FVector2D::Distance(Pl.Pos, Goal) < 18.f) Shots[Pl.Team]--; }
			Kick(Pl, EPFKick::Header, Aim, 0.7f, BallOn() ? Pl.KickTarget : -1);
			if (bDiveH) Pl.NoTouch = 0.9f;
			return;
		}
	}
	// v0.11.4: a cross or lob dropping to a man near goal is struck first time: a volley, or an overhead kick when his back is
	// to goal (the AI by its shooting; the pad's man when B was just pressed)
	const bool bOldVol = Ball.LastKind == int32(EPFKick::Lob) || Ball.LastKind == int32(EPFKick::Header) || Ball.LastKind == 18;
	if (!bOldAtmos && Ball.Pos.Z > 0.5f && Ball.Pos.Z <= 1.3f && (bOldVol || bPadLoose))   // 18: a save's rebound
		for (FPFPlayer& Pl : P)
		{
			const bool bHis = bPadLoose && Pl.Index == Human && (Pl.Index != Ball.LastTouch || Ball.LastKind >= 16);   // v0.23.1
			if (Pl.bKeeper || Pl.bSentOff || Pl.NoTouch > 0 || (Pl.Act != EPFAct::None && !(bHis && Pl.Act == EPFAct::Clip && Pl.PendingKick == EPFKick::None && Pl.Strike == 0)) || (!bHis && (!bOldVol || (Pl.Team == Ball.LastTeam) == (Ball.LastKind == 18) || Pl.Index == Ball.LastTouch))) continue;
			if (bHis && ChestLow24() && Ball.Pos.Z > 0.95f && !ChestOwn24(Pl) && (bChestOn || ChestSet24(Pl)) && FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) < 1.1f) continue;   // v0.24: on his chest first
			if (bHis && (Ball.Vel.Z > 1.f || (Ball.Pos.Z > 0.6f && ChestOwn24(Pl)))) continue;   // (still going up off his chest; v0.23.3: PlanStrike winds him up for it)
			const FVector2D Goal = GoalCentre(Pl.Team, true);
			if (FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) > 1.1f || FVector2D::Distance(Pl.Pos, Goal) > 19.f) continue;
			const bool bPad = Pl.Index == Human && !Setup.bWatchOnly;
			if (bPad && BufShoot <= 0.f && !bPreShot) continue;   // v0.16: or charged before it dropped to him
			if (!bPad && HandsOff(Pl)) continue;   // v0.21.1
			if (Pl.Team == OffsideTeam && Pl.Index < 32 && (OffsideMask & (1u << Pl.Index))) { Offside(Pl); return; }
			if (!bPad && Rng.Unit() > 0.25f + 0.5f * T01(Pl.Setup.Stats.Shooting)) { Pl.NoTouch = 0.08f; continue; }
			// v0.17: the overhead kick is only for a ball at head height (above); a waist-high one with his back to goal is not
			// struck first time by the AI (no about-turn volley), the pad's man turns and volleys it
			const float ToGoal = FVector2D::DotProduct(Pl.Facing, SafeN(Goal - Pl.Pos));
			if (!bOldBike && ToGoal < -0.6f && !bPad) continue;
			const bool bBike = bOldBike && ToGoal < -0.2f;
			StartClip(Pl, bBike ? TEXT("bicycle") : TEXT("volley"));
			if (!bBike) Pl.Facing = SafeN(Goal - Pl.Pos, Pl.Facing);
			if (bPad) { BufShoot = 0.f; if (bPreShot) { ++PT_FirstTime; Diag[55]++; } bPreShot = bPreShotHeld = false; }
			FVector2D VAim = Goal + FVector2D(0, Rng.Range(-3.f, 3.f)); if (bPad && Aim24()) { int32 Zn; float Sd; VAim = Goal + FVector2D(0, AimY24(Pl, PadRaw, 0.8f, Zn, Sd)); }   // v0.23.1: where the stick points
			Kick(Pl, EPFKick::Shot, VAim, bBike ? 0.45f : 0.6f, -1);
			if (bBike) Pl.NoTouch = 1.f;
			return;
		}
	if (ChestDown(Dt)) return;   // v0.21.1: no button: he takes it on his chest (PFControl.cpp)
	// v0.11.4: with an opponent on top of him, a keeper going for a cross punches it instead of catching it
	if (!bOldAtmos && !Cross24() && Ball.LastKind != int32(EPFKick::Shot) && V2(Ball.Vel).SizeSquared() > 9.f)
		for (FPFPlayer& K : P)
		{
			if (!K.bKeeper || K.bSentOff || K.NoTouch > 0 || K.Act != EPFAct::None || Ball.LastTouch == K.Index || !CanHandle(K)) continue;
			const FVector B3 = Ball.Pos + Ball.Vel * 0.25f - FVector(0, 0, 0.5f * G * 0.0625f);   // where it will be as his fists get there
			if (B3.Z < 1.5f || B3.Z > 2.8f || FVector2D::Distance(K.Pos, V2(B3)) > 1.6f) continue;
			bool bCrowd = false;
			for (const FPFPlayer& O : P) if (O.Team != K.Team && !O.bSentOff && FVector2D::Distance(O.Pos, K.Pos) < 4.f) { bCrowd = true; break; }
			if (bCrowd) { StartClip(K, TEXT("gk_punch")); return; }
		}
	// keepers claim high balls in their own area with their hands (crosses, lobs)
	if (Ball.Pos.Z > 1.2f && Ball.Pos.Z < 2.9f && !PFAB(3) && !(Out24() && Ball.LastKind == int32(EPFKick::Chip) && Ball.Vel.Z > -1.f))   // v0.23.1: not a chip still on its way up over him
		for (FPFPlayer& K : P)
			// v0.10.3 (play test E04: "the keeper pops out of a dive ... upright holding the ball in one frame"): a diving keeper
			// is not given the standing high catch (its clip replaced the dive mid-air); his dive's own reach takes it (MovePlayers)
			if (K.bKeeper && !K.bSentOff && K.NoTouch <= 0 && K.Act != EPFAct::Fall && (bOldAtmos || (K.Act != EPFAct::Dive && !(K.Act == EPFAct::Clip && K.Clip == TEXT("gk_punch")))) && FVector2D::Distance(K.Pos, V2(Ball.Pos)) < 1.3f && CanHandle(K)
				&& !(Ball.bBeatsKeeper && Ball.LastKind == int32(EPFKick::Shot) && Ball.LastTeam != K.Team)
				&& Rng.Unit() < 0.35f + 0.6f * T01(K.Setup.Stats.Keeping))
			{
				GiveKeeperHands(K); StartClip(K, TEXT("gk_catch_high")); Sfx.Add(TEXT("catch")); return;
			}
	if (Ball.Pos.Z > 1.2f) return;
	// v0.10 bug pass: a pad shot that "beats the keeper" kept the flag after it came back off the woodwork or slowed to a
	// roll, and the keeper - the nearest man - made Possession return for everyone: nobody could ever touch the ball again
	// (it sat at his feet). Once it is slow it is a loose ball; and he is skipped, not a wall, while it flies past him.
	if (!PFAB(45) && Ball.bBeatsKeeper && V2(Ball.Vel).Size() < 8.f) Ball.bBeatsKeeper = false;
	const bool bBeatsK = Ball.bBeatsKeeper && Ball.LastKind == int32(EPFKick::Shot);
	int32 Best = -1; float BD = 1e9; int32 ThruRunner = -1;
	// v0.23.3 firstfoot24: the pad's man has the ball at his foot and his leg is on its way to it: a man of theirs who is further from it
	// does not pick it off his toe (he can still throw himself in front of it). A keeper's hands are another matter
	static const bool bFoot = PF::Ship(TEXT("firstfoot24"));
	const float HisD = bFoot && !Setup.bWatchOnly && P.IsValidIndex(Human) && ((((P[Human].Strike != 0 && P[Human].Strike != uint8(EPFKick::Header)) || (bPreShot && Quick24())) && Ball.Pos.Z < 1.f) || (bPreShot && ChestLow24() && ChestOwn24(P[Human]))) ? (float)FVector2D::Distance(P[Human].Pos + P[Human].Facing * 0.35f, V2(Ball.Pos)) : 99.f;
	for (FPFPlayer& Pl : P)
	{
		static const bool bSnap = PF::Ship(TEXT("snap24"));   // v0.24: his leg is on its way and he is level: the ball is his to strike (theirs only if they are clearly nearer)
		if (HisD < (bSnap ? 1.25f : 1.f) && Pl.Team != P[Human].Team && !(Pl.bKeeper && CanHandle(Pl)) && FVector2D::Distance(Pl.Pos + Pl.Facing * 0.3f, V2(Ball.Pos)) > HisD - (bSnap ? 0.4f : 0.1f)) continue;
		if (Pl.bSentOff || Pl.NoTouch > 0 || Pl.Act == EPFAct::Fall || Pl.Act == EPFAct::Celebrate || Pl.Act == EPFAct::Dive) continue;
		if (Quick24() && bPreShot && Pl.Index == Human && !Setup.bWatchOnly && Ball.Vel.Size() < 8.f && Ball.Pos.Z < 0.5f && Pl.Strike == 0 && FVector2D::Distance(Pl.Pos + Pl.Facing * 0.35f, V2(Ball.Pos)) > 0.5f) continue;   // v0.24: he runs on to strike it, he does not take it in a metre away
		if (bPreShot && Pl.Index == Human && Ball.Pos.Z > 0.45f && ChestOwn24(Pl)) continue;   // v0.23.3: off his own chest with B down: the volley is coming, he does not take it in
		if (bBeatsK && Pl.bKeeper && Pl.Team != Ball.LastTeam && !PFAB(45)) continue;   // v0.9.6: fingertips short
		// v0.10 bug pass: a man on the ground after a slide (and its new rest) could gather a loose ball as he lay there and
		// became a carrier frozen for the rest of the slide (TeamAI skips sliders); the slide's own contact pokes it away
		if (Pl.Act == EPFAct::Slide && !PFAB(40)) { if (FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) < 0.9f) Diag[50]++; continue; }
		// a pass is played past the man closing the passer down: it can't be taken in its first 2.2 m
		if (AnyPassFrom >= 0 && Pl.Team != Ball.LastTeam && FVector2D::Distance(V2(Ball.Pos), AnyPassFromPos) < 3.0f) continue;   // v0.11.3: 3 m (4.5 let passes through a man in the lane)
		// a struck shot is only stopped by a body right in its path (it isn't trapped from 0.85 m away)
		const bool bShotIn = Ball.LastKind == int32(EPFKick::Shot) && Pl.Team != Ball.LastTeam && Ball.Vel.Size() > 12.f;
		// a firm pass is only cut out by a body right in its path (not plucked from 0.85 m away)
		const bool bPassBy = !bShotIn && Pl.Team != Ball.LastTeam && Ball.Pos.Z < 0.6f && V2(Ball.Vel).Size() > 9.f;
		const bool bMeant = Ball.LastTeam == Pl.Team && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].KickTarget == Pl.Index;
		// v0.9.4: a through ball's runner lets it run on into the space while it is still quicker than him (he takes it in
		// his stride further on, not dead at his feet as it goes past)
		if (bMeant && Ball.LastKind == int32(EPFKick::Through) && V2(Ball.Vel).Size() > RunnerSpeed(Pl, false) + 3.f && FVector2D::Distance(V2(Ball.Pos), Ball.ThroughAim) > 6.f) continue;
		// v0.9.3: a shot he has to reach for is a dive (KeeperAI), not a standing grab
		// v0.9.4: a defender turning onto a through ball has to get his body to it (not a stretch from 0.85 m)
		const bool bThruAgainst = Ball.LastKind == int32(EPFKick::Through) && Pl.Team != Ball.LastTeam;
		const float Reach = (Pl.bKeeper && CanHandle(Pl)) ? (bShotIn ? 0.5f : 1.1f) : bShotIn ? 0.32f : bMeant ? (Ball.LastKind == int32(EPFKick::Through) ? 1.5f : 1.2f) : bPassBy ? CutReach(Pl) : bThruAgainst ? 0.6f : 0.85f;
		const float D = FVector2D::Distance(Pl.Pos + Pl.Facing * 0.3f, V2(Ball.Pos));
		if (D < Reach && D < BD) { BD = D; Best = Pl.Index; }
		if (bMeant && Ball.LastKind == int32(EPFKick::Through) && D < Reach) ThruRunner = Pl.Index;
	}
	// v0.9.4: a through ball's runner arriving in stride wins a race he is level in (the defender is still turning)
	if (ThruRunner >= 0 && Best >= 0 && P[Best].Team != P[ThruRunner].Team) Best = ThruRunner;
	if (Best < 0) return;
	FPFPlayer& Pl = P[Best];
	if (Pl.Team == OffsideTeam && Pl.Index < 32 && (OffsideMask & (1u << Pl.Index))) { Offside(Pl); return; }
	const float BallSpeed = Ball.Vel.Size();
	if (Ball.LastKind == int32(EPFKick::Shot) && !Pl.bKeeper) Diag[Pl.Team == Ball.LastTeam ? 41 : 40]++;
	if (!Pl.bKeeper && Ball.LastKind == int32(EPFKick::Shot) && Pl.Team != Ball.LastTeam && BallSpeed > 12.f)
	{
		// blocked: it cannons off him (Law-free, but it's what a fast shot does to a body)
		const FVector2D In = SafeN(FVector2D(Ball.Vel.X, Ball.Vel.Y));
		static const bool bOldBounce = FParse::Param(FCommandLine::Get(), TEXT("pfoldbounce"));
		Ball.Vel = bOldBounce ? FVector(SafeN(Rot(-In, Rng.Range(-75.f, 75.f))) * BallSpeed * Rng.Range(0.2f, 0.45f), Rng.Range(0.5f, 3.f)) : BodyDeflect(Ball.Vel, Pl.Pos);
		Ball.LastTouch = Pl.Index; Ball.LastTeam = Pl.Team; Ball.LastKind = 17; Pl.NoTouch = 0.25f;
		Sfx.Add(TEXT("ball_bounce")); Diag[29]++;
		return;
	}
	if (PFAB(45) && Pl.bKeeper && bBeatsK && Pl.Team != Ball.LastTeam) return;   // A/B: the old give-up
	if (Pl.bKeeper && CanHandle(Pl))
	{
		// in his own area he gathers it into his arms: a scoop for a ball on the ground, a catch for one in the air
		if (Ball.LastKind == int32(EPFKick::Shot)) Diag[38]++;
		// a fast shot straight at him: held or spilled, by his handling
		if (Ball.LastKind == int32(EPFKick::Shot) && Pl.Team != Ball.LastTeam && BallSpeed > 12.f && Rng.Unit() > 0.5f + 0.4f * T01(Pl.Setup.Stats.Keeping))
		{
			static const bool bOldBounce = FParse::Param(FCommandLine::Get(), TEXT("pfoldbounce"));
			Ball.Vel = bOldBounce ? FVector(-Ball.Vel.X * 0.3f, Ball.Vel.Y * 0.5f + Rng.Range(-4.f, 4.f), 1.5f) : KeeperSpill(Ball.Vel, Pl); Ball.LastTouch = Pl.Index; Ball.LastTeam = Pl.Team; Ball.LastKind = 18;
			Pl.NoTouch = 0.35f; SetBanner(TEXT("SAVE!"), 0.8f); Sfx.Add(TEXT("crowd_ooh")); Diag[2]++;
			return;
		}
		GiveKeeperHands(Pl); StartClip(Pl, Ball.Pos.Z > 0.5f ? TEXT("gk_catch") : TEXT("gk_pickup"));
		return;
	}
	// first touch: fast balls and poor control = it bounces off
	const bool bMeantFor = Ball.LastTeam == Pl.Team && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].KickTarget == Pl.Index;
	const bool bPadTeam = (Pl.Team == 0 ? Setup.Home.bHuman : Setup.Away.bHuman) && !Setup.bWatchOnly;
	const bool bAssisted = bMeantFor && Ball.LastKind == int32(EPFKick::Pass);
	const float MisP = (Pl.A.FirstTouchErr * FMath::Clamp((BallSpeed - 6.f) / 18.f, 0.f, 1.f) + 0.03f) * (bAssisted ? (bPadTeam ? 0.f : 0.2f) : bMeantFor ? 0.35f : 1.f);
	if (!(Best == Human && !Setup.bWatchOnly && (bPreShot || BufPass > 0.f || BufThrough > 0.f || BufLob > 0.f)) && Rng.Unit() < MisP)   // v0.16: a first-time strike is his touch
	{
		Ball.Vel = FVector(SafeN(FVector2D(Ball.Vel.X, Ball.Vel.Y)) * BallSpeed * 0.35f + FVector2D(Rng.Gauss(), Rng.Gauss()) * 2.5f, 0.6f);
		static const bool bClear = PF::Ship(TEXT("ownclear24")); const float Adv = AttackDir(Pl.Team);   // v0.24: near his own goal it runs wide or out off him, not at his keeper
		if (bClear && FVector2D::Distance(Pl.Pos, GoalCentre(Pl.Team, false)) < 18.f && Ball.Vel.X * Adv < 0.f) { Ball.Vel.X *= -0.5f; if (FMath::Abs(Ball.Vel.Y) < 2.f) Ball.Vel.Y = (Pl.Pos.Y >= 0.f ? 1.f : -1.f) * Rng.Range(2.f, 4.f); }
		Pl.NoTouch = 0.35f; Ball.LastTouch = Pl.Index; Ball.LastTeam = Pl.Team; if (Fix26()) { Ball.LastKind = 0; Ball.Guide = -1; if (Pl.Team == OffsideTeam) OffsideMask = 0; }
		return;
	}
	const int32 PrevTeam = Ball.LastTeam;
	// v0.9.8: a through ball met in stride - his first touch knocks it on and he keeps going (no stop to control it)
	if (bMeantFor && Ball.LastKind == int32(EPFKick::Through) && Pl.Vel.Size() > 3.f) { Pl.CarryT = 0.45f; Pl.CarryDir = SafeN(Pl.Vel); }
	if (!Pl.bKeeper && BallSpeed > 3.f) Pl.TouchT = 0.8f;   // v0.14.1: the approved first touch plays as he takes it (PFPresent)
	Ball.Owner = Best; Ball.LastTouch = Best; Ball.LastTeam = Pl.Team; Ball.LastKind = 0; Ball.Guide = -1; if (Fix26() && Pl.Team == OffsideTeam) OffsideMask = 0;
	Ball.Vel *= bAssisted ? 0.f : 0.3f;   // an assisted pass is killed dead at his feet
	bKeeperHands = false;
	if (Pl.bKeeper) { Pl.AIThink = Rng.Range(0.3f, 0.7f); }   // outside his area (or a back-pass): it's at his feet
	const FPFTeamSetup& TS = Pl.Team == 0 ? Setup.Home : Setup.Away;
	if (TS.bHuman && !Setup.bWatchOnly) SwitchHuman(Best);   // the human team's keeper too (owner v0.7: we control him)
	// auto-switch the human's defender when the opposition wins it far from him
	for (int32 t = 0; t < 2; ++t)
	{
		const FPFTeamSetup& HT = t == 0 ? Setup.Home : Setup.Away;
		if (!HT.bHuman || Setup.bWatchOnly || t == Pl.Team || Human < 0) continue;
		const int32 N = NearestToBall(t, true);
		if (N >= 0 && FVector2D::Distance(P[Human].Pos, V2(Ball.Pos)) > FVector2D::Distance(P[N].Pos, V2(Ball.Pos)) + 8.f) SwitchHuman(N);
	}
	(void)PrevTeam;
}

void FPFMatch::CheckOut()
{
	const FVector& B = Ball.Pos;
	if (FMath::Abs(B.X) > HalfLen + 0.11f)
	{
		const float Side = FMath::Sign(B.X);
		// (bug pass diag 51: the ball carried over his own goal line by its owner, goal or corner; 52: by an AI carrier)
		if (Ball.Owner >= 0 && AttackDir(P[Ball.Owner].Team) == -int32(Side)) { Diag[51]++; if (Ball.Owner != Human || Setup.bWatchOnly) Diag[52]++; }
		const bool bDirectThrow = Ball.LastKind == int32(EPFKick::Throw) && P.IsValidIndex(Ball.LastTouch) && !P[Ball.LastTouch].bKeeper;
		if (FMath::Abs(B.Y) < GoalHalf && B.Z < GoalH && (bDirectThrow || bIndirectLive)) Diag[37]++;
		if (FMath::Abs(B.Y) < GoalHalf && B.Z < GoalH && !bDirectThrow && !bIndirectLive)
		{
			// which team attacks this goal?
			const int32 Scorer = AttackDir(0) == int32(Side) ? 0 : 1;
			Goal(Scorer);
			return;
		}
		const int32 Defending = AttackDir(0) == int32(Side) ? 1 : 0;
		if (Ball.LastKind == int32(EPFKick::Shot)) Diag[39]++;
		if (Ball.LastTeam == Defending)
		{
			Restart = EPFRestart::Corner; RestartTeam = 1 - Defending;
			Corners[RestartTeam]++;
			RestartSpot = FVector2D(Side * (HalfLen - 0.3f), FMath::Sign(B.Y) * (HalfWid - 0.3f));
			SetBanner(TEXT("CORNER KICK"));
		}
		else
		{
			Restart = EPFRestart::GoalKick; RestartTeam = Defending;
			RestartSpot = FVector2D(Side * (HalfLen - 5.5f), FMath::Sign(B.Y) * 4.f);
			SetBanner(TEXT("GOAL KICK"));
		}
		const bool bMissShot = Ball.LastKind == int32(EPFKick::Shot) && Restart == EPFRestart::GoalKick && !bOldAtmos;
		const FVector OutAt = B; const int32 Shooter = Ball.LastTouch;
		GoOut();
		if (bMissShot) { NearMissBy = Shooter; NearMiss(OutAt); }   // v0.10.3 (P1.4): just wide or just over is an event
		return;
	}
	if (FMath::Abs(B.Y) > HalfWid + 0.11f)
	{
		const int32 L = B.Y < 0 ? 1 : 2;
		if (Officials.IsValidIndex(L)) { Officials[L].Act = EPFAct::Clip; Officials[L].Clip = TEXT("lino_flag"); Officials[L].ActT = 0; Officials[L].ActLen = 1.4f; }
		Restart = EPFRestart::ThrowIn; RestartTeam = 1 - Ball.LastTeam;
		RestartSpot = FVector2D(FMath::Clamp(B.X, -HalfLen + 1.f, HalfLen - 1.f), FMath::Sign(B.Y) * (HalfWid - 0.25f));
		SetBanner(TEXT("THROW IN"));
		GoOut();
	}
}

// v0.11.4 (owner: "when the ball goes out of bounds, wait 2 seconds ... let the game breathe"): the ball rolls on and the
// players ease off for 2 real seconds before a corner or goal kick is set up. At a throw-in there is no cut at all: the
// nearest man of the side taking it fetches the ball, carries it to the line and throws.
void FPFMatch::GoOut()
{
	if (bOldAtmos) { PlaceForRestart(); return; }
	Phase = EPFPhase::Out; PhaseT = 0; OutTaker = -1; OutForced = -1; bOutCarry = false; OutGrabT = 0.f; RestartTaker = -1;
	if (P.IsValidIndex(Ball.Owner)) Ball.Vel = FVector(P[Ball.Owner].Vel * 0.9f, 0.f);
	Ball.Owner = -1; bKeeperHands = false; HoldT = 0; bPassCharging = false; OffsideMask = 0; PenShotT = -1.f;
	BufPass = BufLob = BufThrough = BufShoot = 0; DropPresses26();
	float Best = 1e9f;
	for (FPFPlayer& Pl : P)
	{
		Pl.PendingKick = EPFKick::None; Pl.bCharging = false; Pl.BoostT = 0; Pl.RunT = 0; Pl.CarryT = 0; Pl.FeintT = 0;
		if (Restart != EPFRestart::ThrowIn || Pl.Team != RestartTeam || Pl.bKeeper || Pl.bSentOff) continue;
		const float D = FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) + (Pl.Act == EPFAct::None || Pl.Act == EPFAct::Clip ? 0.f : 6.f);
		if (D < Best) { Best = D; OutTaker = Pl.Index; }
	}
}

void FPFMatch::OutStep(float Dt, const FPFPadInput& Pad)
{
	const float T = PhaseT / GameSpeed;   // real seconds
	for (FPFPlayer& Pl : P)
	{
		Pl.NoTouch = FMath::Max(Pl.NoTouch, 0.1f); Pl.bSprint = false; Pl.Wish = FVector2D::ZeroVector;
		if (Pl.bSentOff || Pl.Index == OutTaker) continue;
		if (Pl.Index == Human && !Setup.bWatchOnly && Pad.Move.SizeSquared() > 0.03f) { Pl.Wish = SafeN(Proj.ScreenDirToWorld(Pad.Move)) * FMath::Clamp((float)Pad.Move.Size(), 0.f, 1.f) * 0.7f; continue; }
		if (T < 0.5f) continue;
		const FVector2D S = FormationSpot(Pl) + ShapeDrift(Pl);
		Pl.Wish = SafeN(S - Pl.Pos, FVector2D::ZeroVector) * FMath::Clamp(FVector2D::Distance(S, Pl.Pos) / 4.f, 0.f, 0.5f);
	}
	bool bReady = T >= (Quick35() ? 0.7f : 2.f);   // v0.35: no fetching in the quick modes
	if (P.IsValidIndex(OutTaker) && !Quick35())
	{
		FPFPlayer& K = P[OutTaker];
		const FVector2D Line(RestartSpot.X, FMath::Sign(RestartSpot.Y) * (HalfWid + 0.4f));
		const FVector2D To = (bOutCarry ? Line : V2(Ball.Pos)) - K.Pos;
		const float D = To.Size();
		if (bOutCarry) { if (D > 0.35f) K.Wish = SafeN(To) * FMath::Clamp(D / 2.f, 0.35f, 0.6f); }
		else if (D < 0.7f && Ball.Pos.Z < 1.f) { Ball.Vel *= FMath::Exp(-Dt * 12.f); OutGrabT += Dt; if (OutGrabT > 0.3f) bOutCarry = true; }   // he picks it up
		else if (T > 0.4f) { K.Wish = SafeN(To) * FMath::Clamp(D / 1.5f, 0.4f, 0.9f); K.bSprint = D > 12.f; }
		bReady = (bReady && bOutCarry && D <= 0.5f) || T > 8.f;
	}
	MovePlayers(Dt); MoveOfficials(Dt); MoveManagers(Dt);
	if (bOutCarry && P.IsValidIndex(OutTaker)) { Ball.Pos = FVector(P[OutTaker].Pos, 1.0f); Ball.Vel = FVector::ZeroVector; }
	else
	{
		BallPhysics(Dt);
		// the boards: it comes back off them a little and stays within reach
		const float Mx = HalfLen + 5.f, My = HalfWid + 2.5f;
		if (FMath::Abs(Ball.Pos.X) > Mx) { Ball.Pos.X = FMath::Sign(Ball.Pos.X) * Mx; Ball.Vel.X *= -0.25f; Ball.Vel.Y *= 0.6f; }
		if (FMath::Abs(Ball.Pos.Y) > My) { Ball.Pos.Y = FMath::Sign(Ball.Pos.Y) * My; Ball.Vel.Y *= -0.25f; Ball.Vel.X *= 0.6f; }
	}
	if (bReady) { OutForced = OutTaker; PlaceForRestart(); }
}

void FPFMatch::Goal(int32 ScoringTeam)
{
	Score[ScoringTeam]++;
	CrowdMood = 1; CrowdTeam = ScoringTeam; CrowdT = 5.f;   // v0.9: the scorers' fans go up, the others' heads go in their hands
	if (!bOldAtmos) { CrowdT = 9.f; AddedT += 3.f; }        // v0.10.3: the party lasts the longer show; a goal adds 3 s to the half
	if (Fix26() && Ball.LastTeam != ScoringTeam && (Ball.LastKind == 17 || Ball.LastKind == 18) && P.IsValidIndex(ShotBy26) && P[ShotBy26].Team == ScoringTeam)
	{ Ball.LastTouch = ShotBy26; Ball.LastTeam = ScoringTeam; Ball.LastKind = int32(EPFKick::Shot); }   // v0.26: in off the keeper or a body: the shooter's goal
	const bool bOwnGoal = Ball.LastTeam != ScoringTeam;
	for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != ScoringTeam) { if (FMath::Abs(K.Pos.X) < HalfLen - 3.f || FMath::Abs(K.Pos.Y) > GoalHalf + 1.f) Diag[11]++; }
	if (bOwnGoal) Diag[48]++;
	if (!bOwnGoal && Ball.LastKind == int32(EPFKick::Shot)) { if (Ball.bBeatsKeeper) Diag[64]++; if (ShotRebound) Diag[66]++; Diag[67] += int64(ShotFromD * 10.f); Diag[69]++;
		if (!Ball.bBeatsKeeper) for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != ScoringTeam) { if (K.Act == EPFAct::Dive) Diag[70]++; if (FVector2D::Distance(K.Pos, GoalCentre(K.Team, false)) > 4.f) Diag[71]++; } }
	if (PenShotT >= 0.f) Diag[54]++;   // (was Diag[6] += 1000: it polluted the per-match "lost on cut" count)
	Diag[16 + (Ball.LastKind <= 9 ? Ball.LastKind : 15)]++;
	Diag[26 + (Ball.Owner < 0 ? 0 : P[Ball.Owner].Team == ScoringTeam ? 1 : 2)]++;   // 26 loose, 27 carried in by scorer, 28 carried in by defender
	if (P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].bKeeper) Diag[49]++;   // (was Diag[7] += 100000: one such goal in 150 matches made "passes" read 725 a match)
	FString Who = P.IsValidIndex(Ball.LastTouch) ? P[Ball.LastTouch].Setup.Name : TEXT("");
	Log(ScoringTeam, FString::Printf(TEXT("%s %s%s"), *MinuteLabel(), *Who, bOwnGoal ? TEXT(" (o.g.)") : TEXT("")));   // v0.10.3 (E10): "90+1'" in added time
	SetBanner(TEXT("GOAL!"), 3.f);
	Highlight = 3.5f;
	Sfx.Add(TEXT("net")); Sfx.Add(TEXT("crowd_goal")); Sfx.Add(TEXT("whistle_short"));
	if (Officials.Num()) { Officials[0].Act = EPFAct::Clip; Officials[0].Clip = TEXT("ref_whistle"); Officials[0].ActT = 0; Officials[0].ActLen = 1.2f; }
	for (int32 t = 0; t < Managers.Num(); ++t)
	{
		FPFPlayer& Mg = Managers[t];
		Mg.Act = EPFAct::Clip; Mg.ActT = 0; Mg.ActLen = 2.5f; Mg.Facing = FVector2D(0, -1);
		Mg.Clip = t == ScoringTeam ? FName(TEXT("coach_celebrate")) : FName(TEXT("coach_frustrated"));
	}
	Phase = EPFPhase::Goal; PhaseT = 0;
	KickoffTeam = 1 - ScoringTeam;
	// v0.10: the scorer runs off and celebrates, team-mates chase him, the beaten side's heads go down (PFPresent.cpp)
	if (P.IsValidIndex(Ball.LastTouch) && !bOwnGoal) (void)Rng.Unit();   // keeps the match's random stream as it was
	GoalStart(ScoringTeam, bOwnGoal);
	Ball.Vel *= FParse::Param(FCommandLine::Get(), TEXT("pfoldgoalcut")) ? 0.2f : 0.6f;   // v0.16: it carries on into the net (the camera holds on it)
}

void FPFMatch::Foul(FPFPlayer& Off, FPFPlayer& Vic, bool bIndirect)
{
	if (Quick35()) return;   // v0.35: play on
	Fouls[Off.Team]++;
	if (Vic.Act == EPFAct::Fall) Tackle23Foul(Vic, Off);   // v0.23, drawing only
	Sfx.Add(TEXT("whistle_short"));
	// cards (Law 12): reckless = caution, excessive force = sending-off, a second caution = sending-off.
	// Denying an obvious goal-scoring opportunity outside the area (through on goal, nobody but the keeper to beat) = red.
	const float R = Rng.Unit();
	FString Card;
	const FVector2D VGoal = GoalCentre(Vic.Team, true);
	bool bClear = FVector2D::Distance(Vic.Pos, VGoal) < 25.f && !InOwnBox(Off.Team, Vic.Pos);
	if (bClear)
		for (const FPFPlayer& D : P)
			if (D.Team == Off.Team && !D.bKeeper && !D.bSentOff && D.Index != Off.Index && FVector2D::Distance(D.Pos, VGoal) < FVector2D::Distance(Vic.Pos, VGoal)) { bClear = false; break; }
	const bool bBehind = FVector2D::DotProduct(Vic.Facing, Off.Facing) > 0.5f;
	const float Book = bSoftFoul ? (bBehind ? 0.22f : 0.08f) : bBehind ? 0.55f : 0.25f;   // v0.19.3: a trip standing up is seldom a card
	if (bSoftFoul) bClear = false;
	if (R < (bSoftFoul ? 0.f : 0.03f) || bClear || (R < Book && Off.bBooked))
	{
		Off.bSentOff = true; Reds[Off.Team]++; Card = (R < Book && Off.bBooked && !bClear && R >= 0.03f) ? TEXT("SECOND YELLOW - RED CARD") : TEXT("RED CARD");
		Off.Pos = FVector2D(Off.Pos.X, -HalfWid - 6.f); Off.Vel = FVector2D::ZeroVector;
		Log(Off.Team, FString::Printf(TEXT("%s %s sent off"), *MinuteLabel(), *Off.Setup.Name));
		if (Off.Index == Human) { const int32 N = NearestToBall(Off.Team, true); if (N >= 0) SwitchHuman(N); }
	}
	else if (R < Book) { Off.bBooked = true; Yellows[Off.Team]++; Card = TEXT("YELLOW CARD"); }
	CardColor = Card == TEXT("RED CARD") ? FLinearColor(0.85f, 0.05f, 0.05f) : FLinearColor(1.f, 0.85f, 0.05f);
	AddedT += Card.IsEmpty() ? 1.5f : 2.f;   // v0.10.3 (P1.3): stoppages add hidden time to the half
	if (Officials.Num())
	{
		FPFPlayer& Ref = Officials[0];
		Ref.Act = EPFAct::Clip; Ref.Clip = Card.IsEmpty() ? TEXT("ref_whistle") : TEXT("ref_card"); Ref.ActT = 0; Ref.ActLen = Card.IsEmpty() ? 0.8f : 1.9f;
		Ref.Facing = SafeN(Off.Pos - Ref.Pos);
	}
	// where: inside the box = penalty
	const FVector2D Spot = Vic.Pos;
	const int32 D = AttackDir(Vic.Team);
	const bool bInBox = !bIndirect && !Vic.bKeeper && (Spot.X * D > HalfLen - 16.5f) && FMath::Abs(Spot.Y) < 20.15f;
	RestartTeam = Vic.Team;
	bIndirectFK = bIndirect || (Vic.bKeeper && InOwnBox(Vic.Team, Vic.Pos));   // impeding / challenging the keeper
	if (bInBox)
	{
		Restart = EPFRestart::Penalty;
		RestartSpot = FVector2D(D * (HalfLen - 11.f), 0);
		SetBanner(Card.IsEmpty() ? TEXT("PENALTY!") : FString::Printf(TEXT("PENALTY!  %s"), *Card), 2.2f);
	}
	else
	{
		Restart = EPFRestart::FreeKick;
		RestartSpot = FVector2D(FMath::Clamp(Spot.X, -HalfLen + 2.f, HalfLen - 2.f), FMath::Clamp(Spot.Y, -HalfWid + 1.f, HalfWid - 1.f));
		SetBanner(Card.IsEmpty() ? TEXT("FOUL!") : Card, 1.8f);
	}
	PlaceForRestart();
	if (Restart == EPFRestart::Penalty)
	{
		// everyone else out of the box, keepers on the line
		for (FPFPlayer& Pl : P)
		{
			if (Pl.Index == RestartTaker || Pl.bSentOff) continue;
			if (Pl.bKeeper && Pl.Team != Vic.Team) { Pl.Pos = FVector2D(D * (HalfLen - 0.3f), 0); Pl.Facing = FVector2D(-D, 0); continue; }
			if (Pl.Pos.X * D > HalfLen - 20.3f) Pl.Pos.X = D * (HalfLen - 20.3f);   // outside the area and the arc (9.15 m from the spot)
		}
	}
}

// ------------------------------------------------------------------------------------------------ rendering
EPFDir FPFMatch::ScreenDir(FVector2D WorldDir) const
{
	const FVector2D S = Proj.DirToScreen(WorldDir);
	// angle from screen-down (south), clockwise toward screen-left?  PixelLab: south-east = down-right.
	float A = FMath::RadiansToDegrees(FMath::Atan2(S.X, S.Y));   // 0 = down, +90 = right
	// v0.9.8: 24 slots of 15 degrees clockwise from S(0): SE 3, E 6, NE 9, N 12, NW 15, W 18, SW 21 (the sprite set
	// resolves the slot to the nearest direction its art is drawn in, 8 or 12 of them)
	const int32 Idx = FMath::RoundToInt(A / 15.f);
	return EPFDir((Idx % 24 + 24) % 24);
}

FName FPFMatch::PoseFor(const FPFPlayer& Pl) const
{
	const FPFSpriteSet* AS = Sets.IsValidIndex(Pl.SpriteSet) ? &Sets[Pl.SpriteSet] : nullptr;
	{ const FName SP = SetPiecePose(Pl); if (!SP.IsNone()) return SP; }   // v0.10: the thrower holds the ball over his head
	if (AS) { const FName Cp = ChestPose24(Pl, *AS); if (!Cp.IsNone()) return Cp; }   // v0.24 chestlow24
	// v0.10: readable kicks, rests and get-ups, transitions and the goal show (PFPresent.cpp)
	if (AS && !bOldAnims) { bool bPres = false; const FName PP = PresentPose(Pl, *AS, bPres); if (bPres) return PP; }
	if (Pl.Act != EPFAct::None)
	{
		const FPFClip& C = PFClips::Get(Pl.Clip);
		// v0.9.9: the owner's approved animation for this clip, if the body has one. The clip keeps its own timing (the
		// ball still leaves on its EventIndex); the animation's frames are spread over it with its contact frame
		// lined up on the clip's event.
		static const TMap<FName, FName> ClipAnim = {
			{ TEXT("shot"), TEXT("shot") }, { TEXT("lob"), TEXT("shot") }, { TEXT("goal_kick"), TEXT("gk_goalkick") }, { TEXT("pass"), TEXT("pass") },
			{ TEXT("volley"), TEXT("volley") }, { TEXT("header"), TEXT("header") }, { TEXT("tackle"), TEXT("tackle") }, { TEXT("fall"), TEXT("fall") },
			{ TEXT("celebrate"), TEXT("celebrate") }, { TEXT("chest"), TEXT("chest") }, { TEXT("throwin"), TEXT("throwin") },
			{ TEXT("gk_dive_low_R"), TEXT("gk_dive_low") }, { TEXT("gk_dive_low_L"), TEXT("gk_dive_low") }, { TEXT("gk_dive_high_R"), TEXT("gk_dive_high") },
			{ TEXT("gk_dive_high_L"), TEXT("gk_dive_high") }, { TEXT("gk_catch"), TEXT("gk_catch") }, { TEXT("gk_catch_high"), TEXT("gk_high") },
			{ TEXT("gk_pickup"), TEXT("gk_scoop") }, { TEXT("gk_throw"), TEXT("gk_throw") }, { TEXT("slide"), TEXT("slide") }, { TEXT("gk_punt"), TEXT("gk_punt") },
			{ TEXT("block"), TEXT("block") }, { TEXT("gk_smother"), TEXT("gk_catch") } };
		// v0.10.2: the round-3 retakes the owner picked replace the first goal kick and punt where the body has them
		static const TMap<FName, FName> Newer = { { TEXT("gk_goalkick"), TEXT("gk_goalkick2") }, { TEXT("gk_punt"), TEXT("gk_punt2") } };
		if (AS && !bOldAnims)
			if (const FName* AN = ClipAnim.Find(Pl.Clip))
			{
				// which take: a dive by its direction, everything else by the player (each man has his own header, his own celebration)
				const int32 Seed = Pl.Act == EPFAct::Dive ? int32(FMath::Abs(Pl.DiveDir.X * 977.f + Pl.DiveDir.Y * 613.f)) + Pl.Index + (Pl.DiveDir.IsNearlyZero() ? Pl.ActN : 0) : Pl.bKeeper ? Pl.Index + Pl.ActN : Pl.Index;   // v0.11.4: a keeper's takes rotate
				FName Take;
				const FPFAnim* A = nullptr;
				bool bGkm = false;   // a gkm_* take: one 3/4 drawing and its mirror, played whichever way he faces
				// v0.17 -pfgkmoves: the low catch, the gather, the kick from his hands, the throw and the roll out drawn at last
				// (gkm_*: the picked candidate, facing the side he plays it to or takes it from)
				if (Pl.bKeeper && PFGkMoves::On() && (Pl.Clip == TEXT("gk_catch") || Pl.Clip == TEXT("gk_pickup") || Pl.Clip == TEXT("gk_punt") || Pl.Clip == TEXT("gk_throw")))
				{
					const bool bShort = Pl.Clip == TEXT("gk_throw") && FVector2D::Distance(Pl.KickAim, Pl.Pos) < 18.f;
					const FVector2D To = (Pl.Clip == TEXT("gk_punt") || Pl.Clip == TEXT("gk_throw")) ? Pl.KickAim - Pl.Pos : V2(Ball.Pos) - Pl.Pos + Pl.Facing * 0.5f;
					const float Sx = Proj.DirToScreen(To).X;
					const bool bSide = AS->Id.Contains(TEXT("back")) ? Sx < 0.f : Sx > 0.f;
					FName GT = PFGkMoves::Out22(*AS, Pl.Clip, bShort);   // v0.21.4 (switch gkout22)
					if (GT.IsNone()) GT = !bShort && Pl.Clip == TEXT("gk_throw") ? PFAnim18::ThrowTake(*AS, bSide) : NAME_None;   // v0.18 -pfgkthrow2 candidate (the overarm throw)
					if (GT.IsNone()) GT = PFGkMoves::Take(*AS, bShort ? FString(TEXT("gk_roll")) : Pl.Clip.ToString(), bSide);
					if (!GT.IsNone()) { A = AS->Anims.Find(GT); Take = GT; bGkm = A != nullptr; }
				}
				if (!A && Pl.Clip == TEXT("gk_throw") && FVector2D::Distance(Pl.KickAim, Pl.Pos) < 18.f) A = AS->FindAnim(TEXT("gk_roll"), Seed, &Take);   // v0.11.4: a short one is rolled out
				if (!A) if (const FName* NW = Newer.Find(*AN)) A = AS->FindAnim(*NW, Seed, &Take);
				if (!A) A = AS->FindAnim(*AN, Seed, &Take);
				// v0.10.1 (fable P4): a take not drawn within 60 degrees of his facing (dirs_ok) is not used: the clip's own
				// v0.9.8 8-direction poses are drawn instead (shot_a_*, pass_*, header, tackle_*)
				if (A && Pl.Act == EPFAct::Clip && !bGkm && AS->DirOff(Take, WantSlot(Pl, *AS)) > 60) A = nullptr;
				if (A)
				{
					if (Pl.Act == EPFAct::Celebrate && Pl.Clip == TEXT("celebrate"))
						return FPFSpriteSet::AnimFrame(Take, A->bHoldLast ? FMath::Min(int32(Pl.ActT / FMath::Max(0.05f, A->Dt)), A->N - 1) : int32(Pl.ActT / FMath::Max(0.05f, A->Dt)) % A->N);
					const float L = FMath::Max(0.01f, C.Length());
					const float T = FMath::Clamp(Pl.ActT * Pl.A.AnimRate / L, 0.f, 1.f);
					float Ce = -1.f;   // the clip's event as a fraction of it
					if (C.EventIndex >= 0) { float Acc = 0; for (int32 i = 0; i < C.EventIndex && i < C.Times.Num(); ++i) Acc += C.Times[i]; Ce = Acc / L; }
					// the goal kick clip is only the strike after the run-up: the last part of the approved routine
					// v0.10.3: the feet-first slide take runs in for three frames; the slide clip starts at the drop (frame 3 of 12)
					const float A0 = Pl.Clip == TEXT("goal_kick") ? 0.55f : Pl.Clip == TEXT("slide") && A->N >= 12 ? 3.f / (A->N - 1) : 0.f;
					const float Ae = A->Ev >= 0 && A->N > 1 ? float(A->Ev) / (A->N - 1) : -1.f;
					float F;
					if (Ce > 0.f && Ce < 1.f && Ae > A0 && Ae < 1.f)
						F = T < Ce ? A0 + (Ae - A0) * T / Ce : Ae + (1.f - Ae) * (T - Ce) / (1.f - Ce);
					else F = A0 + (1.f - A0) * T;
					return FPFSpriteSet::AnimFrame(Take, FMath::Clamp(FMath::RoundToInt(F * (A->N - 1)), 0, A->N - 1));
				}
			}
		if (Pl.Act == EPFAct::Celebrate && Pl.Clip == TEXT("celebrate"))
			return C.At(FMath::Fmod(Pl.ActT, C.Length()));
		return C.At(Pl.ActT * Pl.A.AnimRate);
	}
	if (Pl.bKeeper && Ball.Owner == Pl.Index && bKeeperHands) return TEXT("gk_hold_ball");
	const float S = Pl.Vel.Size();
	if (Pl.MoveSt <= 5 && !Pl.bKeeper ? Pl.MoveSt == 0 : S < 0.35f)   // v0.19.3: the pace he is drawn at (PresentTick)
	{
		const float Tm = MatchClock * 60.f + Pl.Index * 0.37f;
		if (Pl.bKeeper && FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) < 30.f)
		{
			// v0.17 anim-moves: gk_ready is the drop into his set stance (gk_set_02): looped, his planted foot stepped about
			// 18 texels and back every second with the keeper standing still. He stands in its first frame now, breathing
			// into the second (its foot half a texel away) a little every few seconds
			if (AS && !bOldAnims && !GkOldMotion()) if (const FPFAnim* A = AS->Anims.Find(TEXT("gk_ready"))) return FPFSpriteSet::AnimFrame(TEXT("gk_ready"), A->N > 1 && FMath::Fmod(Pl.Index * 0.73f + MatchClock * 60.f, 4.5f) >= 3.6f ? 1 : 0);
			if (AS && !bOldAnims) if (const FPFAnim* A = AS->Anims.Find(TEXT("gk_ready"))) return FPFSpriteSet::AnimFrame(TEXT("gk_ready"), int32(Tm / FMath::Max(0.05f, A->Dt)) % A->N);
			return TEXT("gk_ready");
		}
		if (AS && !bOldAnims && Phase != EPFPhase::Play && PFStance::On()) { const FName Tk = PFStance::Planted(*AS); if (const FPFAnim* A = Tk.IsNone() ? nullptr : AS->Anims.Find(Tk)) return FPFSpriteSet::AnimFrame(Tk, int32(Tm / FMath::Max(0.05f, A->Dt)) % A->N); }   // v0.18: waiting for a restart, both feet planted (PFStance.cpp)
		if (AS && !bOldAnims && !Pl.bKeeper && Phase == EPFPhase::Play) { const FName P22 = PFRun22::Stand(*AS, Pl.Index, Tm, Pl.Index == Human || FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) < 24.f); if (!P22.IsNone()) return P22; }   // v0.21.3
		if (AS && !bOldAnims) { FName Tk; if (const FPFAnim* A = AS->FindAnim(TEXT("idle"), Pl.Index, &Tk)) return FPFSpriteSet::AnimFrame(Tk, int32(Tm / FMath::Max(0.05f, A->Dt)) % A->N); }   // v0.14.1: each man his own idle
		// v0.9.2 (owner: idle players "twerking out ... stuttering ... shaking"): a calm stance - the breathing frame
		// only briefly every few seconds, not every 0.8 s
		return FMath::Fmod(Pl.Index * 0.73f + MatchClock * 60.f, 4.5f) < 3.6f ? FName(TEXT("idle")) : FName(TEXT("idle_breathe"));
	}
	// v0.9.9: while a shot is charged he holds the approved shot's wind-up (just before contact)
	if (Pl.bCharging && PFRun22::Shots() && S >= 1.f) {}   // v0.21.3: he keeps running while the bar fills
	else if (Pl.bCharging && PFRun22::Shots() && AS && !bOldAnims && AS->Anims.Contains(TEXT("shot22_power"))) return FPFSpriteSet::AnimFrame(TEXT("shot22_power"), 2);
	else if (Pl.bCharging)
	{
		// v0.10.1 (fable P3): the top of the back swing, Ev-3 of the direction drawn (v0.10.0 held Ev-2 of south's Ev: a stance)
		if (AS && !bOldAnims) if (const FPFAnim* A = AS->Anims.Find(TEXT("shot"))) if (A->Ev > 0)
		{
			if (AS->bLegacy) return FPFSpriteSet::AnimFrame(TEXT("shot"), FMath::Max(0, A->Ev - 2));
			const int32 Sl = WantSlot(Pl, *AS);
			if (AS->DirOff(TEXT("shot"), Sl) <= 60) return FPFSpriteSet::AnimFrame(TEXT("shot"), FMath::Max(0, AS->EvFor(TEXT("shot"), Sl) - 3));
		}
		return TEXT("shot_a_plant");
	}
	// distance-driven cycles: the feet stay planted because frames advance with ground covered
	const float Ph = FMath::Frac(Pl.Gait + Pl.TkGo + 1.f);   // (TkGo: the stride he came out of a tackle with, v0.23; else 0)
	// v0.9.9: the owner's approved cycles (walk, run, sprint, dribble), one full two-step cycle per Gait unit
	if (AS && !bOldAnims && AS->Anims.Contains(TEXT("run")))
	{
		const TCHAR* Nm;
		if (AS->bLegacy || Pl.LocoBand > 3)
		{
			const bool bSpr = Pl.bSprint && S > Pl.A.MaxSpeed * 0.9f && !Pl.bKeeper;
			Nm = S < 2.2f ? TEXT("walk") : (Ball.Owner == Pl.Index && S < 5.5f) ? TEXT("dribble") : bSpr ? TEXT("sprint") : TEXT("run");
		}
		else
		{
			// v0.10.1 (P8): the band PresentTick chose with hysteresis; a sprint or dribble take with no direction allowed
			// within 15 degrees (dirs_ok: the hands-up sprint from behind) draws the run instead
			static const TCHAR* Band[4] = { TEXT("walk"), TEXT("run"), TEXT("sprint"), TEXT("dribble") };
			Nm = Band[Pl.LocoBand];
			const bool b22 = !Pl.bKeeper && PFRun22::Cycle(*AS, TEXT("sprint")) != TEXT("sprint");   // v0.21.3: drawn in all eight facings, and he pushes off into it (go22)
			if (Pl.LocoBand >= 2 && !b22 && AS->DirOff(Nm, WantSlot(Pl, *AS)) > 15) Nm = TEXT("run");
			// v0.11.4: the approved jog (a steady pace off the ball) and the burst into a sprint
			FName Tk;
			// v0.14.1: the owner's relaxed jog (jog_easy, the first take) for two men in three, the other approved jog for the rest
			if (Pl.LocoBand == 1 && Pl.bJog) if (const FName J2 = PFRun22::Cycle(*AS, TEXT("jog")); J2 != TEXT("jog")) return FPFSpriteSet::AnimFrame(J2, FMath::Min(23, int32(Ph * 24.f))); else if (const FPFAnim* A = AS->FindAnim(TEXT("jog"), AS->bTakes ? (Pl.Index % 3 == 2 ? 1 : 0) : Pl.Index, &Tk)) return FPFSpriteSet::AnimFrame(Tk, FMath::Min(A->N - 1, int32(Ph * A->N)));
			if (!b22 && Pl.LocoBand == 2 && Pl.BandT < 0.45f) if (const FPFAnim* A = AS->FindAnim(TEXT("burst"), Pl.Index, &Tk)) return FPFSpriteSet::AnimFrame(Tk, FMath::Clamp(3 + int32(Pl.BandT / 0.45f * (A->N - 3)), 0, A->N - 1));
		}
		if (!Pl.bKeeper) if (const FName C2 = PFRun22::Cycle(*AS, Nm); C2 != Nm) if (const FPFAnim* A = AS->Anims.Find(C2)) return FPFSpriteSet::AnimFrame(C2, FMath::Min(A->N - 1, int32(Ph * A->N)));   // v0.21.3
		// v0.18 -pfdribble2 candidate: the dribble with his arms across his chest (its legs and 12 frames are today's: in step with the ball)
		if (FCString::Strcmp(Nm, TEXT("dribble")) == 0) { const FName D2 = PFAnim18::DribbleTake(*AS); if (const FPFAnim* A = D2.IsNone() ? nullptr : AS->Anims.Find(D2)) return FPFSpriteSet::AnimFrame(D2, FMath::Min(A->N - 1, int32(Ph * A->N))); }
		{ FName Tk; if (const FPFAnim* A = AS->FindAnim(Nm, Pl.Index, &Tk)) return FPFSpriteSet::AnimFrame(Tk, FMath::Min(A->N - 1, int32(Ph * A->N))); }   // v0.14.1: several takes vary by man
	}
	if (S < 2.2f)
	{
		if (Sets.IsValidIndex(Pl.SpriteSet) && Sets[Pl.SpriteSet].Has(TEXT("walk_passR")))
		{
			static const FName W4[] = { TEXT("walk_contactR"), TEXT("walk_passR"), TEXT("walk_contactL"), TEXT("walk_passL") };
			return W4[FMath::Min(3, int32(Ph * 4.f))];
		}
		static const FName W[] = { TEXT("walk_contactR"), TEXT("idle"), TEXT("walk_contactL"), TEXT("idle") };
		return W[FMath::Min(3, int32(Ph * 4.f))];
	}
	const bool bSprint = Pl.bSprint && S > Pl.A.MaxSpeed * 0.9f && !Pl.bKeeper;
	// v0.8 base bodies carry full cycles (8-frame run, 6-frame sprint and dribble, 4-frame walk), each generated as one
	// animation; the v0.7 club sets keep the 6-frame mixes below
	const FPFSpriteSet* BS = Sets.IsValidIndex(Pl.SpriteSet) ? &Sets[Pl.SpriteSet] : nullptr;
	if (BS && BS->Has(TEXT("run_upR")))
	{
		// v0.9.2 (owner: "photorealism movement ... everything needs more frames"): realistic 12-frame cycles, preferred
		// over the arcade sets; -pfarcade keeps the v0.9.0 arcade ones
		static const bool bArcade = FParse::Param(FCommandLine::Get(), TEXT("pfarcade"));
		auto Cyc = [&](const TCHAR* Nm) -> FName
		{
			static const TCHAR* Sfx[2][6] = { { TEXT("cR"), TEXT("dR"), TEXT("d1R"), TEXT("pR"), TEXT("uR"), TEXT("u1R") }, { TEXT("cL"), TEXT("dL"), TEXT("d1L"), TEXT("pL"), TEXT("uL"), TEXT("u1L") } };
			static const TCHAR* SfxS[2][6] = { { TEXT("cR"), TEXT("c1R"), TEXT("dR"), TEXT("d1R"), TEXT("uR"), TEXT("u1R") }, { TEXT("cL"), TEXT("c1L"), TEXT("dL"), TEXT("d1L"), TEXT("uL"), TEXT("u1L") } };
			static const TCHAR* SfxD[2][6] = { { TEXT("tR"), TEXT("t1R"), TEXT("mR"), TEXT("m1R"), TEXT("pR"), TEXT("p1R") }, { TEXT("tL"), TEXT("t1L"), TEXT("mL"), TEXT("m1L"), TEXT("pL"), TEXT("p1L") } };
			const int32 I = FMath::Min(11, int32(Ph * 12.f));
			const FString N(Nm);
			const TCHAR* (*Tab)[6] = N == TEXT("runr") ? Sfx : N == TEXT("sprintr") ? SfxS : SfxD;
			return FName(*FString::Printf(TEXT("%s_%s"), Nm, Tab[I / 6][I % 6]));
		};
		if (!bArcade)
		{
			if (Ball.Owner == Pl.Index && S < 5.5f && BS->Has(TEXT("dribbler_p1L"))) return Cyc(TEXT("dribbler"));
			if (bSprint && BS->Has(TEXT("sprintr_u1L"))) return Cyc(TEXT("sprintr"));
			if (!(Ball.Owner == Pl.Index && S < 5.5f) && !bSprint && BS->Has(TEXT("runr_u1L"))) return Cyc(TEXT("runr"));
			if (bSprint && !BS->Has(TEXT("sprintr_u1L")) && BS->Has(TEXT("runr_u1L"))) return Cyc(TEXT("runr"));
		}
		if (Ball.Owner == Pl.Index && S < 5.5f && BS->Has(TEXT("dribblea_pushL")))
		{
			static const FName DA[] = { TEXT("dribblea_touchR"), TEXT("dribblea_midR"), TEXT("dribblea_pushR"), TEXT("dribblea_touchL"), TEXT("dribblea_midL"), TEXT("dribblea_pushL") };
			return DA[FMath::Min(5, int32(Ph * 6.f))];   // v0.9: bent over the ball, sharp touches
		}
		if (bSprint && BS->Has(TEXT("sprinta_upL")))
		{
			static const FName SA[] = { TEXT("sprinta_contactR"), TEXT("sprinta_downR"), TEXT("sprinta_upR"), TEXT("sprinta_contactL"), TEXT("sprinta_downL"), TEXT("sprinta_upL") };
			return SA[FMath::Min(5, int32(Ph * 6.f))];
		}
		if (Ball.Owner == Pl.Index && S < 5.5f && BS->Has(TEXT("dribble_midR")))
		{
			static const FName D6[] = { TEXT("dribble_touchR"), TEXT("dribble_midR"), TEXT("dribble_pushR"), TEXT("dribble_touchL"), TEXT("dribble_midL"), TEXT("dribble_pushL") };
			return D6[FMath::Min(5, int32(Ph * 6.f))];
		}
		if (bSprint && BS->Has(TEXT("sprint_upR")))
		{
			static const FName S6[] = { TEXT("sprint_contactR"), TEXT("sprint_downR"), TEXT("sprint_upR"), TEXT("sprint_contactL"), TEXT("sprint_downL"), TEXT("sprint_upL") };
			return S6[FMath::Min(5, int32(Ph * 6.f))];
		}
		static const FName R8[] = { TEXT("run_contactR"), TEXT("run_downR"), TEXT("run_passR"), TEXT("run_upR"), TEXT("run_contactL"), TEXT("run_downL"), TEXT("run_passL"), TEXT("run_upL") };
		static const FName RA[] = { TEXT("runa_contactR"), TEXT("runa_downR"), TEXT("runa_passR"), TEXT("runa_upR"), TEXT("runa_contactL"), TEXT("runa_downL"), TEXT("runa_passL"), TEXT("runa_upL") };
		static const bool bOldRun = FParse::Param(FCommandLine::Get(), TEXT("pfoldrun"));
		static const FName RB[] = { TEXT("runb_contactR"), TEXT("runb_downR"), TEXT("runb_passR"), TEXT("runb_upR"), TEXT("runb_contactL"), TEXT("runb_downL"), TEXT("runb_passL"), TEXT("runb_upL") };
		if (!bOldRun && BS->Has(TEXT("runb_upL"))) return RB[FMath::Min(7, int32(Ph * 8.f))];   // v0.9 round 2: harder still
		if (!bOldRun && BS->Has(TEXT("runa_upL"))) return RA[FMath::Min(7, int32(Ph * 8.f))];   // v0.9 arcade run (-pfoldrun: v0.8's)
		return R8[FMath::Min(7, int32(Ph * 8.f))];
	}
	const int32 F = FMath::Min(5, int32(Ph * 6.f));
	if (Ball.Owner == Pl.Index && S < 5.5f)
	{
		static const FName D[] = { TEXT("dribble_touchR"), TEXT("run_downR"), TEXT("run_passR"), TEXT("dribble_touchL"), TEXT("run_downL"), TEXT("run_passL") };
		return D[F];
	}
	if (bSprint)
	{
		static const FName Sp[] = { TEXT("sprint_contactR"), TEXT("run_downR"), TEXT("sprint_passR"), TEXT("sprint_contactL"), TEXT("run_downL"), TEXT("sprint_passL") };
		return Sp[F];
	}
	static const FName R[] = { TEXT("run_contactR"), TEXT("run_downR"), TEXT("run_passR"), TEXT("run_contactL"), TEXT("run_downL"), TEXT("run_passL") };
	return R[F];
}

UMaterialInstanceDynamic* FPFMatch::MidFor(UMaterialInterface* M, int32 Set, const FPFKit* Kit)
{
	const uint64 Key = (uint64(Set) << 32) | uint64(Kit ? (Kit == &Setup.Home.Kit ? 1 : Kit == &Setup.Away.Kit ? 2 : Kit == &Setup.Home.KeeperKit ? 3 : 4) : 0);
	if (TObjectPtr<UMaterialInstanceDynamic>* F = Mids.Find(Key)) return *F;
	const PFFrame25::FLoad Note(TEXT("mid"), TEXT("MidFor"));
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, GetTransientPackage());
	const FPFSpriteSet& S = Sets[Set];
	D->SetTextureParameterValue(TEXT("Atlas"), S.Atlas);
	D->SetScalarParameterValue(TEXT("KitOn"), (S.bKitKeyed && Kit) ? 1.f : 0.f);
	D->SetVectorParameterValue(TEXT("AtlasCell"), FLinearColor(S.AtlasPx.X, S.AtlasPx.Y, S.Cell, 0));
	if (Kit)
	{
		D->SetVectorParameterValue(TEXT("ShirtA"), Kit->Shirt);
		D->SetVectorParameterValue(TEXT("ShirtB"), Kit->Trim);
		D->SetVectorParameterValue(TEXT("Shorts"), Kit->Shorts);
		D->SetVectorParameterValue(TEXT("Socks"), Kit->Socks);
		D->SetScalarParameterValue(TEXT("Pattern"), Kit->Pattern);
	}
	Mids.Add(Key, D);
	return D;
}

// v0.17 looks (-pflooks; owner approval pending): a match player's own skin tone and hair colour, read off his portrait
// (PFLooks, Tools/coupe/looks.py). The take is sampled from its atlas as the plain texture draw samples it, plus the
// atlas's look map and his ramps (/Game/PF/M_PFSpriteLooks). One instance per man and set (a keeper has front and back).
UMaterialInstanceDynamic* FPFMatch::LookMidFor(const FPFPlayer& Pl)
{
	if (!PFLooks::On() || !Sets.IsValidIndex(Pl.SpriteSet)) return nullptr;
	const FPFSpriteSet& S = Sets[Pl.SpriteSet];
	if (!S.Atlas || !S.Looks) return nullptr;
	const uint64 Key = (uint64(Pl.SpriteSet) << 32) | uint64(0x10000 + Pl.Team * 0x100 + Pl.Index);   // MidFor's keys are 0..4
	if (TObjectPtr<UMaterialInstanceDynamic>* F = Mids.Find(Key)) return *F;
	const PFFrame25::FLoad Note(TEXT("mid"), TEXT("LookMidFor"));
	static UMaterialInterface* LooksMat = nullptr; static bool bTried = false;
	if (!bTried)
	{
		bTried = true;
		LooksMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PF/M_PFSpriteLooks.M_PFSpriteLooks"));
		if (LooksMat) LooksMat->AddToRoot(); else UE_LOG(LogPF, Warning, TEXT("PF looks: no /Game/PF/M_PFSpriteLooks (Tools/ue/make_looks_material.py)"));
	}
	FLinearColor R[10];
	FString Nation, Kind; S.Id.Mid(4).Split(TEXT("_"), &Nation, &Kind, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
	int32 Sk = -1, Hr = -1;
	if (!LooksMat || !PFLooks::Ramps(Pl.Setup.Portrait, Nation, Pl.Setup.Name, R, &Sk, &Hr)) { Mids.Add(Key, nullptr); return nullptr; }
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(LooksMat, GetTransientPackage());
	D->SetTextureParameterValue(TEXT("Atlas"), S.Atlas);
	D->SetTextureParameterValue(TEXT("Look"), S.Looks);
	static const TCHAR* Nm[10] = { TEXT("S0"), TEXT("S1"), TEXT("S2"), TEXT("S3"), TEXT("S4"), TEXT("H0"), TEXT("H1"), TEXT("H2"), TEXT("H3"), TEXT("H4") };
	for (int32 i = 0; i < 10; ++i) D->SetVectorParameterValue(Nm[i], FLinearColor(R[i].R, R[i].G, R[i].B, 0.f));
	UE_LOG(LogPF, Log, TEXT("PF looks: %s (%s, %s) skin %d hair %d"), *Pl.Setup.Name, *Pl.Setup.Portrait, *S.Id, Sk, Hr);
	Mids.Add(Key, D);
	return D;
}

// v0.17 heads (-pfheads; owner approval pending): the head type of his portrait's hairstyle (PFHeads, Tools/coupe/heads.py)
int32 FPFMatch::HeadFor(const FPFPlayer& Pl)
{
	if (!PFHeads::On() || !Sets.IsValidIndex(Pl.SpriteSet)) return -1;
	const uint32 Key = uint32(Pl.Team) * 256u + uint32(Pl.Index);
	if (const int32* H = HeadTypes.Find(Key)) return *H;
	FString Nation, Kind; Sets[Pl.SpriteSet].Id.Mid(4).Split(TEXT("_"), &Nation, &Kind, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
	const int32 H = PFHeads::HeadOf(Pl.Setup.Portrait, Nation, Pl.Setup.Name);
	HeadTypes.Add(Key, H);
	UE_LOG(LogPF, Log, TEXT("PF heads: %s (%s) head %s"), *Pl.Setup.Name, *Pl.Setup.Portrait, *PFHeads::HeadName(H));
	return H;
}

// v0.17 heads with -pflooks: his head through M_PFSpriteLooks (the heads atlas, its look map, his ramps), so the new head
// has his skin tone and, on a basic head, his hair colour
UMaterialInstanceDynamic* FPFMatch::HeadMidFor(const FPFPlayer& Pl)
{
	if (!PFLooks::On() || !PFHeads::On()) return nullptr;
	const uint64 Key = (uint64(0xFFFF) << 32) | uint64(0x20000 + Pl.Team * 0x100 + Pl.Index);
	if (TObjectPtr<UMaterialInstanceDynamic>* F = Mids.Find(Key)) return *F;
	const PFFrame25::FLoad Note(TEXT("mid"), TEXT("HeadMidFor"));
	UTexture2D* HA = PFHeads::Atlas(); UTexture2D* HL = PFHeads::Look();
	UMaterialInterface* LooksMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PF/M_PFSpriteLooks.M_PFSpriteLooks"));
	FLinearColor R[10];
	FString Nation, Kind;
	if (Sets.IsValidIndex(Pl.SpriteSet)) Sets[Pl.SpriteSet].Id.Mid(4).Split(TEXT("_"), &Nation, &Kind, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
	if (!HA || !HL || !LooksMat || !PFLooks::Ramps(Pl.Setup.Portrait, Nation, Pl.Setup.Name, R)) { Mids.Add(Key, nullptr); return nullptr; }
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(LooksMat, GetTransientPackage());
	D->SetTextureParameterValue(TEXT("Atlas"), HA);
	D->SetTextureParameterValue(TEXT("Look"), HL);
	static const TCHAR* Nm[10] = { TEXT("S0"), TEXT("S1"), TEXT("S2"), TEXT("S3"), TEXT("S4"), TEXT("H0"), TEXT("H1"), TEXT("H2"), TEXT("H3"), TEXT("H4") };
	for (int32 i = 0; i < 10; ++i) D->SetVectorParameterValue(Nm[i], FLinearColor(R[i].R, R[i].G, R[i].B, 0.f));
	Mids.Add(Key, D);
	return D;
}

// v0.17 heads_keepers (H12) with -pflooks: the drawn-head overlay of his set through M_PFSpriteLooks (the overlay, its look
// map, his ramps), so the France head he keeps has his skin and hair as the rest of his drawing
UMaterialInstanceDynamic* FPFMatch::OrigMidFor(const FPFPlayer& Pl)
{
	if (!PFLooks::On() || !PFHeads::On() || !Sets.IsValidIndex(Pl.SpriteSet)) return nullptr;
	const FPFSpriteSet& S = Sets[Pl.SpriteSet];
	if (!S.HeadOrig || !S.HeadOrigLook) return nullptr;
	const uint64 Key = (uint64(Pl.SpriteSet) << 32) | uint64(0x30000 + Pl.Team * 0x100 + Pl.Index);
	if (TObjectPtr<UMaterialInstanceDynamic>* F = Mids.Find(Key)) return *F;
	const PFFrame25::FLoad Note(TEXT("mid"), TEXT("OrigMidFor"));
	UMaterialInterface* LooksMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PF/M_PFSpriteLooks.M_PFSpriteLooks"));
	FLinearColor R[10];
	FString Nation, Kind; S.Id.Mid(4).Split(TEXT("_"), &Nation, &Kind, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
	if (!LooksMat || !PFLooks::Ramps(Pl.Setup.Portrait, Nation, Pl.Setup.Name, R)) { Mids.Add(Key, nullptr); return nullptr; }
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(LooksMat, GetTransientPackage());
	D->SetTextureParameterValue(TEXT("Atlas"), S.HeadOrig);
	D->SetTextureParameterValue(TEXT("Look"), S.HeadOrigLook);
	static const TCHAR* Nm[10] = { TEXT("S0"), TEXT("S1"), TEXT("S2"), TEXT("S3"), TEXT("S4"), TEXT("H0"), TEXT("H1"), TEXT("H2"), TEXT("H3"), TEXT("H4") };
	for (int32 i = 0; i < 10; ++i) D->SetVectorParameterValue(Nm[i], FLinearColor(R[i].R, R[i].G, R[i].B, 0.f));
	Mids.Add(Key, D);
	return D;
}

// v0.22.1 number23 (PFNumber23.cpp): what writes the numbers on a kit; one for each kit
UMaterialInstanceDynamic* FPFMatch::NumMidFor(const FPFPlayer& Pl)
{
	const uint64 Key = (uint64(Pl.SpriteSet) << 32) | uint64(0x40000000);
	if (TObjectPtr<UMaterialInstanceDynamic>* F = Mids.Find(Key)) return *F;
	const PFFrame25::FLoad Note(TEXT("mid"), TEXT("NumMidFor"));
	UMaterialInstanceDynamic* D = PFNum23::Make(Sets[Pl.SpriteSet]);
	Mids.Add(Key, D);
	return D;
}

// v0.29 the light in the air over the board: shafts of low sun coming over the roof, or the four floodlights' cones; none in dull weather
void FPFMatch::Light29(UCanvas* C) const
{
	static const bool bOn = PF::Ship(TEXT("air29")), bSharp = PF::Ship(TEXT("sharp33")); if (!bOn || bSharp ||   /* v0.33: no bars of light over the grass */ Setup.Weather == 1 || Setup.Weather == 3 || Setup.Weather == 4) return;
	const float SW = C->ClipX, SH = C->ClipY; const bool bN = Setup.Stage.StartsWith(TEXT("Floodlit")), bS = Setup.Stage == TEXT("Sunset"); TArray<FCanvasUVTri> Tr;
	auto Tri = [&](FVector2D A, FVector2D B, FVector2D D, FLinearColor Ca, FLinearColor Cb, FLinearColor Cd) { FCanvasUVTri T; T.V0_Pos = A; T.V1_Pos = B; T.V2_Pos = D; T.V0_Color = Ca; T.V1_Color = Cb; T.V2_Color = Cd; Tr.Add(T); };
	const FLinearColor No(0, 0, 0, 0);
	if (bN)
		for (int32 k = 0; k < 4; ++k)
		{
			const float Sx = k & 1 ? 1.f : -1.f, Px = SW * (0.5f + Sx * (k < 2 ? 0.50f : 0.30f)), Br = 0.022f + 0.003f * FMath::Sin(float(AtmosTime) * 1.3f + k * 2.1f);
			const FVector2D O(Px, -SH * 0.05f); const FLinearColor Hi(Br, Br * 1.05f, Br * 1.2f, 1.f);
			for (int32 j = -4; j < 4; ++j)   // brighter down its middle
			{
				auto Lit = [&](int32 i) { const float A = 1.f - FMath::Abs(i) / 4.f; return Hi * (A * A); };
				auto End = [&](int32 i) { return O + FVector2D(-Sx * SW * 0.20f + i * SW * 0.045f, SH * 0.95f); };
				Tri(O, End(j), End(j + 1), (Lit(j) + Lit(j + 1)) * 0.5f, No, No);
			}
		}
	else
		for (int32 k = 0; k < 6; ++k)
		{
			const float T = float(AtmosTime) * 0.05f + k * 1.7f, X = SW * (-0.05f + 0.19f * k + 0.02f * FMath::Sin(T)), Wd = SW * (0.045f + 0.025f * FMath::Sin(k * 2.3f)), Br = (bS ? (PF::Ship(TEXT("sun31")) ? (PF::Ship(TEXT("sun32")) ? 0.011f : 0.019f) : 0.034f) : 0.017f) * (0.65f + 0.35f * FMath::Sin(T * 2.1f + k));
			const FLinearColor Hi = bS ? FLinearColor(Br, Br * 0.62f, Br * 0.28f, 1.f) : FLinearColor(Br, Br * 0.96f, Br * 0.78f, 1.f); const FVector2D D(SW * 0.30f, SH * (bS ? 0.95f : 0.78f)), A(X, 0), M(X + Wd * 0.5f, 0), B(X + Wd, 0);
			Tri(A, M, M + D * 1.f, No, Hi, No); Tri(A, M + D, A + D - FVector2D(Wd * 0.4f, 0), No, No, No); Tri(M, B, B + D + FVector2D(Wd * 0.4f, 0), Hi, No, No); Tri(M, B + D + FVector2D(Wd * 0.4f, 0), M + D, Hi, No, No);
		}
	FCanvasTriangleItem TI(Tr, GWhiteTexture); TI.BlendMode = SE_BLEND_Additive; C->DrawItem(TI);
}

void FPFMatch::Draw(UCanvas* C, UMaterialInterface* SpriteMat)
{
	if (!C) return;
	// v0.10 goal replay: draw the recorded moment in place of the live one (PFPresent.cpp)
	if (DrawReplaySwap(true)) { Draw(C, SpriteMat); DrawReplaySwap(false); return; }
	const FSmoothDraw Between(*this);   // v0.25.1 smooth25: everybody between his last two steps
	PFFrame25::NoteDrawn(Ball.Pos, P.IsValidIndex(Human) ? P[Human].Pos : P.Num() ? P[0].Pos : FVector2D::ZeroVector);
	const float SW = C->ClipX, SH = C->ClipY;
	// Camera: CamZoom screen pixels per stadium pixel at 1080p (2.5 = about 35 m of pitch across, close to the owner's
	// kickoff reference framing). Sprites are drawn at true size: the 64 px figure is PlayerHeightM tall in the
	// stadium's own projection (Az = atlas pixels per metre of height), so players and pitch share one scale.
	float Zoom = FPFStadium3D::TourZoom(V28.N > 0 ? FMath::Min(SW / 1920.f, SH / 1080.f) * CamZoom : FMath::Max(1.f, SH / 1080.f * CamZoom), SH);   // (a view was made for 1920 x 1080: all of that is seen on any screen)   // -pfstadzoom / -pfstadzooms test hooks
	const bool bBd = OnBoard29(); if (V28.N > 0) Zoom *= Bd29.Z;   // v0.29
	if (!InReplay()) Zoom *= SpZoom;
	FVector2D OpenCam = FVector2D::ZeroVector; const bool bOpening = OpeningCam(OpenCam, Zoom, SH);   // v0.19.4
	HeadScreen.Init(FVector2D(-1e9f, 0), P.Num());
	FPFProjection Pv = Proj;                 // drawing projection: heights scaled (HeightScale), ground unchanged
	Pv.Az *= HeightScale;
	float SpriteScale = Zoom * Pv.Az.Size() * PlayerHeightM / 64.f;
	if (FMath::Abs(SpriteScale - FMath::RoundToFloat(SpriteScale)) < 0.03f) SpriteScale = FMath::RoundToFloat(SpriteScale);   // crisp 1:1 / 2:1 when close
	if (Drawn34() && SpriteScale > 1.4f) SpriteScale = FMath::RoundToFloat(SpriteScale * 2.f) * 0.5f;   // v0.34: big men stay sharp
	DrawSpriteScale = SpriteScale;
	// v0.28 a view: what stands at a spot is drawn at 1 / q of the size it has at the focus (V28 off: q is 1, nothing changes)
	const bool bV = V28.N > 0; const float VPersp = V28.Persp / FMath::Max(0.01f, Zoom), SS0 = SpriteScale;
	const FVector2D View(SW / Zoom, SH / Zoom);
	FVector2D Cam = PFView28::Board(V28.N) ? CamCenter + Proj.GroundToAtlas(Bd29.At) - Proj.GroundToAtlas(FVector2D::ZeroVector) : CamCenter;
	if (Drawn34() && !InReplay()) Cam += Dr34.Pan;   // v0.34: where the pointer looks
	// test hook (v0.9.8): -pfstadtour=S tours the stadium for -pfshots captures (PFStadium3D.cpp)
	const bool bStadOverview = FPFStadium3D::TourCam(Cam, Proj) || bOpening; if (bOpening) Cam = OpenCam;
	if (!bStadOverview && !bV) Cam.X = FMath::Clamp(Cam.X, View.X * 0.5f, Proj.AtlasSize.X - View.X * 0.5f);
	if (!bStadOverview && !bV) Cam.Y = FMath::Clamp(Cam.Y, View.Y * 0.5f, Proj.AtlasSize.Y - View.Y * 0.5f);
	// v0.9.2 (owner: "the corners, especially south side ... a large lump of cement"): the art has no near-side stand,
	// only bare concrete below the boards, so the view stops a few metres past the near touchline
	// v0.9.8: the 3D ground has a near-side paddock, so the view may go down to the back of it
	{
		const FVector2D Gc = Proj.AtlasToGround(Cam);
		const float MaxBottom = Proj.ToAtlas(FVector(FMath::Clamp(Gc.X, -60.f, 60.f), Drawn34() ? -42.f : bStadium3D ? FPFStadium3D::NearViewLimitY : -40.5f, 0.f)).Y;   // (v0.34: so near, the near stand hid half the picture)
		if (!bStadOverview && !bV && Cam.Y + View.Y * 0.5f > MaxBottom) Cam.Y = FMath::Max(View.Y * 0.5f, MaxBottom - View.Y * 0.5f);
	}
	FVector2D TL = Cam - FVector2D(View.X * 0.5f, View.Y * (bV ? V28.Cy : 0.5f));
	if (ShakeT < 0.25f) { const float A = ShakeAmp * (1.f - ShakeT / 0.25f) / Zoom * (SH / 1080.f); TL += FVector2D(FMath::Sin(ShakeT * 90.f), FMath::Cos(ShakeT * 70.f)) * A; }
	// snap so each stadium pixel lands on whole screen pixels
	TL.X = FMath::RoundToFloat(TL.X * Zoom) / Zoom; TL.Y = FMath::RoundToFloat(TL.Y * Zoom) / Zoom;
	const FVector2D VC(SW * 0.5f, SH * V28.Cy); Scr28.TL = TL; Scr28.VC = VC; Scr28.Zoom = Zoom; Scr28.Persp = VPersp;
	auto VQ = [&](FVector2D Gd) { return VPersp > 0.f ? FMath::Max(0.06f, 1.f - VPersp * float((Proj.GroundToAtlas(Gd).Y - TL.Y) * Zoom - VC.Y)) : 1.f; };   // (a spot behind the camera: far off the screen)
	auto ToScreen = [&](FVector2D A)
	{
		FVector2D S((A.X - TL.X) * Zoom, (A.Y - TL.Y) * Zoom);
		if (VPersp > 0.f) S = VC + (S - VC) / FMath::Max(0.06f, 1.f - VPersp * float(S.Y - VC.Y));
		return FVector2D(FMath::RoundToFloat(S.X), FMath::RoundToFloat(S.Y));
	};
	auto At28 = [&](FVector2D Gd) { if (VPersp > 0.f) SpriteScale = SS0 / VQ(Gd); };          // the sizes from here on are those of this spot
	auto ToG = [&](FVector2D Gd) { At28(Gd); return ToScreen(Proj.GroundToAtlas(Gd)); };
	auto ToW = [&](const FVector& W) { if (VPersp <= 0.f) return ToScreen(Pv.ToAtlas(W)); const FVector2D Gs = ToScreen(Proj.GroundToAtlas(FVector2D(W.X, W.Y))); return FVector2D(Gs.X, FMath::RoundToFloat(Gs.Y + W.Z * Pv.Az.Y * Zoom / VQ(FVector2D(W.X, W.Y)))); };

	if (bStadium3D && bV) { const PFFrame25::FPart Part(PFFrame25::Pitch); ViewStands(C, Pv, TL, Zoom, SS0, 0, FPFCrowdView()); }
	else if (bStadium3D)
	{
		if (!Stadium3D.BuiltFor(Pv)) Stadium3D.Build(Pv, PFFanSheet(Setup.Home.ClubSlug.IsEmpty() ? Setup.StadiumSlug : Setup.Home.ClubSlug, Setup.Away.ClubSlug, Stadium3D), Setup.Home.Kit.Shirt, Setup.Home.Kit.Trim, Setup.Stage, GetTypeHash(Setup.Venue.IsEmpty() ? Setup.StadiumSlug : Setup.Venue));
		{ const PFFrame25::FPart Part(PFFrame25::Pitch); Stadium3D.DrawGround(C, TL, Zoom); }
	}
	if (Stadium && !bStadium3D)
	{
		const FVector2D U0(TL.X / Proj.AtlasSize.X, TL.Y / Proj.AtlasSize.Y), U1((TL.X + View.X) / Proj.AtlasSize.X, (TL.Y + View.Y) / Proj.AtlasSize.Y);
		if (StadiumMid)
		{
			StadiumMid->SetVectorParameterValue(TEXT("Size"), FLinearColor(Proj.AtlasSize.X, Proj.AtlasSize.Y, Zoom, 1));
			FCanvasTileItem T(FVector2D(0, 0), StadiumMid->GetRenderProxy(), FVector2D(SW, SH), U0, U1);
			C->DrawItem(T);
		}
		else
		{
			FCanvasTileItem T(FVector2D(0, 0), Stadium->GetResource(), FVector2D(SW, SH), U0, U1, FLinearColor::White);
			T.BlendMode = SE_BLEND_Opaque;
			C->DrawItem(T);
		}
	}
	// exact (unrounded) world -> screen, for geometry
	auto W2S = [&](float X, float Y, float Z) { if (VPersp > 0.f) return ToW(FVector(X, Y, Z)); const FVector2D A = Pv.ToAtlas(FVector(X, Y, Z)); return FVector2D((A.X - TL.X) * Zoom, (A.Y - TL.Y) * Zoom); };
	TArray<FCanvasUVTri> Tris;
	auto Quad = [&](FVector2D A, FVector2D B, FVector2D Cc, FVector2D Dd, FLinearColor Col)
	{
		FCanvasUVTri T0; T0.V0_Pos = A; T0.V1_Pos = B; T0.V2_Pos = Cc; T0.V0_Color = T0.V1_Color = T0.V2_Color = Col;
		FCanvasUVTri T1; T1.V0_Pos = A; T1.V1_Pos = Cc; T1.V2_Pos = Dd; T1.V0_Color = T1.V1_Color = T1.V2_Color = Col;
		Tris.Add(T0); Tris.Add(T1);
	};
	auto Line = [&](FVector2D A, FVector2D B, float Wd, FLinearColor Col)
	{
		FVector2D N = (B - A).GetSafeNormal(); N = FVector2D(-N.Y, N.X) * Wd * 0.5f;
		Quad(A + N, B + N, B - N, A - N, Col);
	};
	auto Flush = [&]()
	{
		if (!Tris.Num()) return;
		FCanvasTriangleItem TI(Tris, GWhiteTexture);
		TI.BlendMode = SE_BLEND_Translucent;
		C->DrawItem(TI);
		Tris.Reset();
	};
	// HD pitch over the plate's grass (grass runs to the touchlines at the sides, ~4 m past the goal lines at the ends)
	if (FanTex && Fans.Num() && !bStadium3D)
	{
		// supporters at the players' scale (one 64 px model type); back rows first (the list is sorted by atlas y).
		// When a goal goes in, most of the ground is on its feet.
		// v0.9 bug fix: fans keep their size against the stands (seats were laid out for v0.8's half-size players)
		const float FanScale = SpriteScale * 0.5f / HeightScale;
		const float Px = 64.f * FanScale;
		const bool bUp = Phase == EPFPhase::Goal;
		// v0.9 reactions (owner: "when a big moment happens, they cheer or they go no"): the sheet has 8 rows - seated,
		// standing, a 3-frame cheer and a 3-frame "no!" (Tools/pixellab/produce_fans.py). Fans 15 and 16 of the club
		// sheet wear the away colours (Tools/pipeline/fans.py) and react for the away side.
		const int32 CellH = FanTex->GetSizeY() % 80 == 0 && FanTex->GetSizeY() / 80 >= 8 ? 80 : 64;   // v0.9 sheets: 64 x 80 cells (room for raised arms)
		const int32 FanRows = FMath::Max(2, FanTex->GetSizeY() / CellH);
		const float Top = (CellH - 64) * FanScale;
		const float Mx = FMath::Max3(PitchTint.R, PitchTint.G, PitchTint.B);
		const FLinearColor Light = Mx > 0 ? FLinearColor(PitchTint.R / Mx, PitchTint.G / Mx, PitchTint.B / Mx, 1.f) * 0.92f : FLinearColor::White;
		const float Bob = FMath::Sin(MatchClock * 90.f);
		for (int32 i = 0; i < Fans.Num(); ++i)
		{
			const FIntVector& F = Fans[i];
			const FVector2D S = ToScreen(FVector2D(F.X, F.Y));
			if (S.X < -Px || S.X > SW + Px || S.Y < -Px || S.Y > SH + Px * 0.5f) continue;
			const uint32 Hh = uint32(i) * 2654435761u;
			const int32 Fi = F.Z % 20;
			const int32 Side = ((Fi * 7) % 20 == 15 || (Fi * 7) % 20 == 16) ? 1 : 0;   // which team this fan follows (home stadium: home)
			int32 React = 0;   // +1 cheer, -1 no
			if (CrowdMood != 0 && FanRows >= 8 && (Hh >> 28) < 13)
				React = CrowdMood > 0 ? (Side == CrowdTeam ? 1 : -1) : (Side == CrowdTeam ? -1 : 0);
			const bool bStand = React != 0 || (bUp && (Hh >> 28) < 11);
			int32 Row = bStand ? 1 : 0;
			if (React > 0) { static const int32 Seq[] = { 2, 3, 4, 3 }; Row = Seq[(int32((CrowdT + (Hh >> 20 & 7) * 0.05f) * 7.f)) % 4]; }
			if (React < 0) { const float Tn = (CrowdMood > 0 ? 5.f : 2.f) - CrowdT; Row = Tn < 0.25f ? 5 : Tn < 1.2f + ((Hh >> 24) & 3) * 0.2f ? 6 : 7; }
			const float Hop = (bStand && React >= 0) ? FMath::RoundToFloat(FMath::Max(0.f, Bob * ((i % 3) == 0 ? 1.f : -1.f)) * 2.f) * FanScale : 0.f;
			const FVector2D Pos(FMath::RoundToFloat(S.X - 32.f * FanScale), FMath::RoundToFloat(S.Y - (bStand ? 63.f : 47.f) * FanScale - Hop - Top));
			const float Rh = 1.f / FanRows;
			FCanvasTileItem T(Pos, FanTex->GetResource(), FVector2D(Px, Px + Top), FVector2D(Fi / 20.f, Row * Rh), FVector2D((Fi + 1) / 20.f, Row * Rh + Rh), Light);
			T.BlendMode = SE_BLEND_Masked;
			C->DrawItem(T);
		}
	}
	if (UMaterialInstanceDynamic* Grass = (bBd || (bV && PF::Ship(TEXT("grass32")))) && PitchMidB ? PitchMidB : bV && PitchMidV ? PitchMidV : PitchMid)
	{
		if (Grass == PitchMidB) Grass->SetVectorParameterValue(TEXT("Fx"), FLinearColor(AtmosTime, Setup.Weather == 0 ? 0.8f : Setup.Weather == 4 ? 1.f : 0.45f, 0, 0));   // v0.29: the clouds' shade
		if (bV) Grass->SetVectorParameterValue(TEXT("Per"), FLinearColor(VC.X, VC.Y, VPersp, 0));
		const FVector2D G0 = Proj.AtlasToGround(TL);
		const FVector2D GA = Proj.AtlasToGround(TL + FVector2D(1.f / Zoom, 0)) - G0, GB = Proj.AtlasToGround(TL + FVector2D(0, 1.f / Zoom)) - G0;
		Grass->SetVectorParameterValue(TEXT("P1"), FLinearColor(SW, SH, FMath::Max(1.f, FMath::RoundToFloat(SpriteScale)), 0));
		Grass->SetVectorParameterValue(TEXT("G0"), FLinearColor(G0.X, G0.Y, 0, 0));
		Grass->SetVectorParameterValue(TEXT("GA"), FLinearColor(GA.X, GA.Y, 0, 0));
		Grass->SetVectorParameterValue(TEXT("GB"), FLinearColor(GB.X, GB.Y, 0, 0));
		Grass->SetVectorParameterValue(TEXT("Cam"), FLinearColor(FMath::RoundToFloat(TL.X * Zoom), FMath::RoundToFloat(TL.Y * Zoom), 0, 0));
		// v0.9.2 (30-min playtest: sunset turned the whole pitch mustard): the grass takes under half the stadium's tint
		Grass->SetVectorParameterValue(TEXT("Tint"), FMath::Lerp(FLinearColor::White, PitchTint, 0.4f));
		Grass->SetVectorParameterValue(TEXT("Stad"), FLinearColor(TL.X, TL.Y, Zoom, 0));          // v0.9.2: the art underneath (grass test)
		Grass->SetVectorParameterValue(TEXT("Asz"), FLinearColor(Proj.AtlasSize.X, Proj.AtlasSize.Y, 0, 0));
		if (bStadium3D && Stadium3D.GrassMask()) Grass->SetTextureParameterValue(TEXT("Tex"), Stadium3D.GrassMask());   // v0.9.8: turf right up to the boards
		else if (Stadium) Grass->SetTextureParameterValue(TEXT("Tex"), Stadium);
		// v0.10.3: Light.y = 1 keeps the v0.10.2 grass (-pfoldatmos): 1 m stripes, striped run-off, the soft stand shadow
		Grass->SetVectorParameterValue(TEXT("Light"), FLinearColor(Setup.Stage == TEXT("Sunset") ? 1.f : Setup.Stage.StartsWith(TEXT("Floodlit")) ? 2.f : 0.f, bOldAtmos ? 1.f : 0.f, 0, 0));
		FCanvasTileItem T(FVector2D(0, 0), Grass->GetRenderProxy(), FVector2D(SW, SH), FVector2D(0, 0), FVector2D(1, 1));
		C->DrawItem(T);
	}
	// v0.19 (switch weather19): the weather in the ground: what lies on the grass here, what falls after the near side
	PFWeather19::FView Wx19;
	if (PFWeather19::On())
	{
		Wx19 = { C, &Pv, TL, Zoom, SpriteScale, Setup.Weather, Setup.Stage, AtmosTime, {}, Ball.Pos };
		for (const FPFPlayer& Pl : P) Wx19.Feet.Add(Pl.bSentOff ? FVector2D(999, 999) : Pl.Pos);
		for (const FPFPlayer& Pl : Officials) Wx19.Feet.Add(Pl.Pos);
		Wx19.bBoard = bBd; static const bool bLies31 = PF::Ship(TEXT("lies31")); Wx19.Persp = VPersp; Wx19.VC = VC; if (VPersp <= 0.f || bLies31) PFWeather19::Under(Wx19);   // v0.31: snow and puddles in the cameras with depth too
	}
	// v0.9.8: the 3D stands (far side and both ends) over the grass's edge, behind everyone on the pitch
	FPFCrowdView CrowdV;
	if (bStadium3D)
	{
		const float Mx = FMath::Max3(PitchTint.R, PitchTint.G, PitchTint.B);
		CrowdV.Mood = CrowdMood; CrowdV.Team = CrowdTeam; CrowdV.T = CrowdT; CrowdV.bGoal = Phase == EPFPhase::Goal; CrowdV.Clock = MatchClock;
		CrowdV.Light = Mx > 0 ? FLinearColor(PitchTint.R / Mx, PitchTint.G / Mx, PitchTint.B / Mx, 1.f) * 0.92f : FLinearColor::White;
		// v0.10: the big screen on the east end shows the score and the clock (as the HUD: minutes and seconds)
		const bool bScoreWas = GoalT >= 0.f && GoalT < GoalScore0 + 0.3f;   // v0.10 bug fix: in step with the HUD's score card
		CrowdV.Screen1 = FString::Printf(TEXT("%s %d-%d %s"), *Setup.Home.Short.Left(3), bScoreWas ? GoalScoreWas[0] : Score[0], bScoreWas ? GoalScoreWas[1] : Score[1], *Setup.Away.Short.Left(3));
		CrowdV.Screen2 = FString::Printf(TEXT("%02d:%02d"), FMath::FloorToInt(MatchClock), FMath::FloorToInt(FMath::Fmod(MatchClock, 1.f) * 60.f));
		// v0.10.4: the screen shows the same match time as the HUD (one clock, play test N03); the crowd's heat and time for the fans
		CrowdV.Heat = CrowdHeat; CrowdV.Time = AtmosTime; CrowdV.bOld = bOldAtmos;
		CrowdV.MoodLen = CrowdMood > 0 ? (bOldAtmos ? 5.f : 9.f) : 2.f;
		CrowdV.GoalX = (Phase == EPFPhase::Goal && GoalTeam >= 0) ? float(AttackDir(GoalTeam)) : 0.f;
		CrowdV.BallG = V2(Ball.Pos);
		{ const PFFrame25::FPart Part(PFFrame25::Stands); if (bV) ViewStands(C, Pv, TL, Zoom, SS0, 1, CrowdV); else Stadium3D.DrawStands(C, TL, Zoom, SpriteScale, CrowdV); }
	}
	// goals: the owner's art. Shadow and rear net behind everyone; the front frame joins the depth sort below
	auto DrawLayer = [&](const FGoalLayer& L)
	{
		if (!L.Tex) return;
		FCanvasTileItem T(ToScreen(L.XY), L.Tex->GetResource(), L.WH * Zoom, FLinearColor::White);
		T.BlendMode = SE_BLEND_Translucent;
		C->DrawItem(T);
	};
	// v0.8 goals (owner: "goals look ruined"): the squashed photo art put the back of the net in the wrong place, so the
	// goals are now drawn here, pixel-art style, in the same projection as the ball and players: true proportions
	// (2.44 m posts at the players' half height, 7.32 m mouth), white posts with a grey shade and a dark outline, a
	// see-through mesh net 2 m deep that bellies out when a goal goes in. -pfgoalart draws the old art instead.
	static const bool bGoalArt = FParse::Param(FCommandLine::Get(), TEXT("pfgoalart"));
	const float PxM0 = (bV ? PFView28::Get(V28.N).S : Proj.Ax.Size()) * Zoom;                      // screen pixels per ground metre
	const float NetTh = FMath::Max(1.f, FMath::RoundToFloat(SpriteScale * 0.5f)); float PxM = PxM0;
	auto G2S = [&](float X, float Y, float Z) { return ToW(FVector(X, Y, Z)); };
	auto Seg = [&](FVector2D A, FVector2D B, const FLinearColor& Col, float Th)
	{
		FCanvasLineItem L(A, B); L.SetColor(Col); L.LineThickness = Th; L.BlendMode = SE_BLEND_Translucent; C->DrawItem(L);
	};
	// Part: 1 its shadow on the grass, 2 the net, 3 both
	auto GoalBack = [&](int32 g, int32 Part = 3)
	{
		const float S = g == 0 ? -1.f : 1.f, X0 = S * HalfLen, H = GoalH; PxM = PxM0 / VQ(FVector2D(X0, 0)); At28(FVector2D(X0, 0));
		const float Tn = NetHitT[g];
		const float Bulge = Tn < 0.8f ? FMath::Clamp(NetHitV[g] / 18.f, 0.25f, 1.f) * 0.45f * FMath::Exp(-Tn * 5.5f) * FMath::Cos(Tn * 19.f) : 0.f;
		const float X1 = X0 + S * (0.9f + Bulge * 0.6f), Z1 = H * 0.94f;      // back of the roof
		const float X2 = X0 + S * (2.0f + Bulge);                             // foot of the back net
		const FLinearColor Net(1.f, 1.f, 1.f, 0.42f), Shadow(0.f, 0.05f, 0.f, 0.22f), Rail(0.78f, 0.80f, 0.82f, 0.95f);
		// the frame's shadow on the grass, cast to the lower right like the players'
		const FVector2D Sh = FVector2D(0.55f, 0.12f) * PxM * H * HeightScale;   // where the bar's shadow falls
		if (Part & 1)
		{
			for (float Y : { -GoalHalf, GoalHalf }) Seg(G2S(X0, Y, 0), G2S(X0, Y, 0) + Sh, Shadow, FMath::Max(2.f, 0.1f * PxM));
			Seg(G2S(X0, -GoalHalf, 0) + Sh, G2S(X0, GoalHalf, 0) + Sh, Shadow, FMath::Max(2.f, 0.1f * PxM));
		}
		if (!(Part & 2)) return;
		// mesh: roof and back net (lines across the goal, then along it), then the two side nets
		const int32 NY = FMath::RoundToInt(GoalHalf * 2.f / 0.33f);
		for (int32 i = 0; i <= NY; ++i)
		{
			const float Y = -GoalHalf + GoalHalf * 2.f * i / NY;
			Seg(G2S(X0, Y, H), G2S(X1, Y, Z1), Net, NetTh);
			Seg(G2S(X1, Y, Z1), G2S(X2, Y, 0), Net, NetTh);
		}
		for (int32 k = 1; k <= 3; ++k) { const float T = k / 4.f; Seg(G2S(FMath::Lerp(X0, X1, T), -GoalHalf, FMath::Lerp(H, Z1, T)), G2S(FMath::Lerp(X0, X1, T), GoalHalf, FMath::Lerp(H, Z1, T)), Net, NetTh); }
		for (int32 k = 1; k <= 7; ++k) { const float T = k / 8.f; Seg(G2S(FMath::Lerp(X1, X2, T), -GoalHalf, FMath::Lerp(Z1, 0.f, T)), G2S(FMath::Lerp(X1, X2, T), GoalHalf, FMath::Lerp(Z1, 0.f, T)), Net, NetTh); }
		for (float Y : { -GoalHalf, GoalHalf })
		{
			for (int32 k = 1; k <= 6; ++k)
			{
				const float T = k / 7.f;
				const float Xa = FMath::Lerp(X0, X2, T), Za = T <= 0.45f ? FMath::Lerp(H, Z1, T / 0.45f) : FMath::Lerp(Z1, 0.f, (T - 0.45f) / 0.55f);
				Seg(G2S(Xa, Y, 0), G2S(Xa, Y, Za), Net, NetTh);                  // uprights
			}
			for (int32 k = 1; k <= 7; ++k)
			{
				const float Z = H * k / 8.f;
				const float Xb = Z >= Z1 ? X1 : FMath::Lerp(X2, X1, Z / Z1);
				Seg(G2S(X0, Y, Z), G2S(Xb, Y, Z), Net, NetTh);                    // horizontals
			}
			// the back stanchions: thin grey rails along the roof and down the back
			Seg(G2S(X0, Y, H), G2S(X1, Y, Z1), Rail, NetTh + 1.f); Seg(G2S(X1, Y, Z1), G2S(X2, Y, 0), Rail, NetTh + 1.f); Seg(G2S(X2, Y, 0), G2S(X0, Y, 0), Rail, NetTh);
		}
		Seg(G2S(X1, -GoalHalf, Z1), G2S(X1, GoalHalf, Z1), Rail, NetTh + 1.f);
		Seg(G2S(X2, -GoalHalf, 0), G2S(X2, GoalHalf, 0), Rail, NetTh);
	};
	auto GoalFrame = [&](int32 g)
	{
		const float X0 = (g == 0 ? -1.f : 1.f) * HalfLen, H = GoalH; PxM = PxM0 / VQ(FVector2D(X0, 0)); At28(FVector2D(X0, 0));
		const float Th = FMath::Max(3.f, FMath::RoundToFloat(0.12f * PxM));
		const float Ol = FMath::Max(1.f, FMath::RoundToFloat(SpriteScale));
		const FLinearColor Out(0.16f, 0.18f, 0.2f, 1.f), White(0.97f, 0.97f, 0.95f, 1.f), Shade(0.70f, 0.72f, 0.76f, 1.f);
		const FVector2D A = G2S(X0, GoalHalf, 0), B = G2S(X0, GoalHalf, H), Cc = G2S(X0, -GoalHalf, H), Dd = G2S(X0, -GoalHalf, 0);
		const FVector2D Sh(FMath::RoundToFloat(Th * 0.3f), 0), ShB(0, FMath::RoundToFloat(Th * 0.3f));
		// far post and bar first, then the near post over them (they meet at the near top corner)
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			const float T = Pass == 0 ? Th + 2.f * Ol : Pass == 1 ? Th : FMath::Max(1.f, FMath::RoundToFloat(Th * 0.35f));
			const FLinearColor& Col = Pass == 0 ? Out : Pass == 1 ? White : Shade;
			const FVector2D O = Pass == 2 ? Sh : FVector2D::ZeroVector, Ob = Pass == 2 ? ShB : FVector2D::ZeroVector;
			Seg(A + O, B + O, Col, T);
			Seg(B + Ob, Cc + Ob, Col, T);
			Seg(Dd + O, Cc + O, Col, T);
		}
	};
	// v0.22.1 (owner: "on the south side ... you should see the goal and the net and the posts first, then the goalkeeper. On the
	// north side ... you see the goalkeeper art first"): the net joins the depth sort below (GoalOrder); only its shadow lies here
	static const bool bGoalOrder = PF::Ship(TEXT("goalorder23")) && !bGoalArt;
	for (int32 g = 0; g < 2 && !bGoalArt; ++g) GoalBack(g, bGoalOrder ? 1 : 3);
	for (int32 g = 0; g < 2 && bGoalArt; ++g)
	{
		DrawLayer(GoalShadow[g]);
		// the back of the net bellies out when the ball hits it, then springs back (a damped wobble, ~0.5 s)
		const float Tn = NetHitT[g];
		if (GoalRear[g].Tex && Tn < 0.8f)
		{
			const float Amp = FMath::Clamp(NetHitV[g] / 18.f, 0.25f, 1.f) * 0.45f * FMath::Exp(-Tn * 5.5f) * FMath::Cos(Tn * 19.f);
			const FVector2D Off = Proj.Ax * (g == 0 ? -1.f : 1.f) * Amp * Zoom;
			FCanvasTileItem T(ToScreen(GoalRear[g].XY) + FVector2D(FMath::RoundToFloat(Off.X), FMath::RoundToFloat(Off.Y)), GoalRear[g].Tex->GetResource(), GoalRear[g].WH * Zoom, FLinearColor::White);
			T.BlendMode = SE_BLEND_Translucent;
			C->DrawItem(T);
		}
		else DrawLayer(GoalRear[g]);
	}

	// shadows
	auto DrawShadow = [&](FVector2D Ground, float Scale, FVector2D Lies = FVector2D::ZeroVector, float Side = 0.f)   // Lies (v0.23 tackle23): the way a man on the ground lies on the screen, as long as he is down
	{
		At28(Ground); const FVector2D S = ToG(Ground) + FVector2D(FMath::RoundToFloat((5.f + Side) * SpriteScale * Scale), FMath::RoundToFloat((1.f - 2.f * FMath::Abs(Lies.X)) * SpriteScale * Scale));   // cast toward the lower right (ISS)
		const FVector2D Sz = FVector2D(FMath::RoundToFloat((26 + 26.f * FMath::Abs(Lies.X)) * SpriteScale * Scale), FMath::RoundToFloat((9 + 7.f * FMath::Abs(Lies.Y)) * SpriteScale * Scale));
		if (!ShadowTex) return;
		FCanvasTileItem T(S - Sz * 0.5f, ShadowTex->GetResource(), Sz, FLinearColor::White);
		T.BlendMode = SE_BLEND_Translucent;
		C->DrawItem(T);
	};
	// v0.23.3 celshadow24: a man sliding on his knees or his chest after a goal is drawn well ahead of the spot he slid from, and his shadow
	// stayed back by his boots: it lies under the drawing, as long as he is
	static const bool bCelSh = PF::Ship(TEXT("celshadow24"));
	for (const FPFPlayer& Pl : P) if (bCelSh && !Pl.bSentOff && Pl.Act == EPFAct::Celebrate && !Pl.bKeeper) DrawShadow(Pl.Pos, 1.f, FVector2D(Pl.CelLie, 0.f), Pl.CelSide);
	else if (!Pl.bSentOff && !(bBd && Pl.bKeeper && Pl.Act == EPFAct::Dive && !Pl.DiveDir.IsNearlyZero())) { const float Fl = FMath::Max(PFTackle23::Flat(Pl), Celeb27Flat(Pl)); DrawShadow(Pl.bKeeper ? GkShadowPos(Pl) : Pl.Pos, 1.f, Fl > 0.f ? Proj.DirToScreen(Pl.bTkFoul ? Pl.TkFace : Pl.Facing).GetSafeNormal() * Fl : FVector2D::ZeroVector); }
	// v0.29 the mouse game: whose man he is, at a glance, whatever the shirts: a ring under yours (light blue) and theirs (red)
	if (bBd && Setup.MouseTeam >= 0 && RingTex && Phase != EPFPhase::Goal && !InReplay())
		for (const FPFPlayer& Pl : P) if (!Pl.bSentOff && !(Pl.bKeeper && Pl.Act == EPFAct::Dive && !Pl.DiveDir.IsNearlyZero()))
		{
			const FVector2D S = ToG(Pl.bKeeper ? GkShadowPos(Pl) : Pl.Pos), Sz = FVector2D(30, 15) * SpriteScale * (PF::Ship(TEXT("small33")) ? 1.35f : 1.f); const bool bMine = Pl.Team == Setup.MouseTeam;
			for (int32 k = 0; k < 2; ++k) { const FVector2D Z = Sz * (k ? 1.f : 1.14f); FCanvasTileItem T(S - Z * 0.5f, RingTex->GetResource(), Z, k ? (bMine ? FLinearColor(0.20f, 0.72f, 1.f, 0.95f) : FLinearColor(1.f, 0.16f, 0.10f, 0.85f)) : FLinearColor(0.f, 0.02f, 0.f, 0.45f)); T.BlendMode = SE_BLEND_Translucent; C->DrawItem(T); }
		}
	// v0.34: whose turn it is: a ring under the man on the ball (or the one it is going to) and under the nearest of theirs
	if (Drawn34() && RingTex && (Phase == EPFPhase::Play || Phase == EPFPhase::Restart) && !InReplay())
	{
		int32 Rw[2] = { Phase == EPFPhase::Restart ? RestartTaker : Ball.Owner >= 0 ? Ball.Owner : P.IsValidIndex(Ball.LastTouch) ? P[Ball.LastTouch].KickTarget : -1, -1 }; float Bd = 1e9f; const FVector2D Bg(Ball.Pos.X, Ball.Pos.Y); const int32 Rt = P.IsValidIndex(Rw[0]) ? 1 - P[Rw[0]].Team : 1 - Setup.MouseTeam;
		for (const FPFPlayer& Q : P) if (Q.Team == Rt && !Q.bSentOff && !Q.bKeeper) { const float Dd = FVector2D::DistSquared(Q.Pos, Bg); if (Dd < Bd) { Bd = Dd; Rw[1] = Q.Index; } }
		for (const int32 I : Rw) if (P.IsValidIndex(I)) for (int32 k = 0; k < 2; ++k) { const bool bMine = P[I].Team == Setup.MouseTeam; const FVector2D Rs = ToG(P[I].Pos), Z = FVector2D(40, 17) * SpriteScale * (k ? 1.f : 1.1f); FCanvasTileItem T(Rs - Z * 0.5f, RingTex->GetResource(), Z, k ? (bMine ? FLinearColor(0.16f, 0.42f, 1.f) : FLinearColor(1.f, 0.10f, 0.06f)) : FLinearColor(0.f, 0.f, 0.f, 0.5f)); T.BlendMode = SE_BLEND_Translucent; C->DrawItem(T); }
	}
	// v0.32 ring32: in the pad's views the men are smaller: the one you have stands in a gold ring you cannot lose
	static const bool bRing32 = PF::Ship(TEXT("ring32"));
	if (bRing32 && bV && !bBd && RingTex && P.IsValidIndex(Human) && !Setup.bWatchOnly && !P[Human].bSentOff && Phase != EPFPhase::Goal && !InReplay())
		for (int32 k = 0; k < 2; ++k) { const FVector2D Rs = ToG(P[Human].Pos), Z = FVector2D(38, 19) * SpriteScale * (k ? 1.f : 1.16f); FCanvasTileItem T(Rs - Z * 0.5f, RingTex->GetResource(), Z, k ? FLinearColor(1.f, 0.72f, 0.05f) : FLinearColor(0.f, 0.02f, 0.f, 0.55f)); T.BlendMode = SE_BLEND_Translucent; C->DrawItem(T); }
	for (const FPFPlayer& Of : Officials) DrawShadow(Of.Pos, 1.f);
	for (const FPFPlayer& Mg : Managers) DrawShadow(Mg.Pos, 1.f);
	// sideline crew (static, behind the far touchline)
	for (const FCrew& Cr : Crew)
	{
		if (!Cr.Tex || (bV && V28.H.Y < 0.3f)) continue;
		const FVector2D Feet = ToG(Cr.Pos);
		const FVector2D Sz(Cr.Tex->GetSizeX() * SpriteScale, Cr.Tex->GetSizeY() * SpriteScale);
		FCanvasTileItem T(FVector2D(FMath::RoundToFloat(Feet.X - Sz.X * 0.5f), FMath::RoundToFloat(Feet.Y - Sz.Y)), Cr.Tex->GetResource(), Sz, FLinearColor::White);
		T.BlendMode = SE_BLEND_Translucent;
		C->DrawItem(T);
	}
	// v0.8 (owner: "the ball isn't held properly"): a ball in someone's hands (keeper, throw-in) is drawn with that player,
	// centred on the hands of the frame on screen (Tools/pipeline/hand_anchors.py), not at a guessed height
	int32 HeldBy = -1;
	static const bool bOldHold = FParse::Param(FCommandLine::Get(), TEXT("pfoldhold"));   // compare: v0.7 drew the ball at its physics height
	if (Ball.Owner >= 0 && !bOldHold)
	{
		const FPFPlayer& O = P[Ball.Owner];
		if ((O.bKeeper && bKeeperHands) || (O.Act == EPFAct::Clip && (O.PendingKick == EPFKick::Throw || (O.bKeeper && O.PendingKick == EPFKick::Punt)))) HeldBy = O.Index;
	}
	if (HeldBy < 0 && !bOldHold && Phase == EPFPhase::Restart && Restart == EPFRestart::ThrowIn && P.IsValidIndex(RestartTaker) && !SetPiecePose(P[RestartTaker]).IsNone()) HeldBy = RestartTaker;   // v0.10
	if (Phase == EPFPhase::Out && bOutCarry && !bOldHold) HeldBy = OutTaker;   // v0.11.4: carrying it to the touchline
	// v0.10 bug fix: no shadow on the grass while anyone holds the ball (the throw-in taker had one under his feet)
	if (!KeeperHolding() && HeldBy < 0) DrawShadow(V2(Ball.Pos), 0.45f * BallDrawK / 0.72f);   // v0.10: sized with the smaller ball; none while it is in his hands

	// throw-in: rings round the three team-mates the taker can pick, the picked one marked with an arrow
	if (Phase == EPFPhase::Restart && Restart == EPFRestart::ThrowIn && RestartTaker == Human && ThrowCands.Num())
		for (int32 i = 0; i < ThrowCands.Num(); ++i)
		{
			const FPFPlayer& Q = P[ThrowCands[i]];
			const bool bSel = i == ThrowPick;
			const FVector2D S = ToG(Q.Pos);
			const FVector2D Sz = FVector2D(34, 14) * SpriteScale * (bSel ? 1.15f : 1.f);
			FCanvasTileItem T(S - Sz * 0.5f, RingTex->GetResource(), Sz, bSel ? FLinearColor(1.f, 0.9f, 0.1f) : FLinearColor(1.f, 1.f, 1.f, 0.55f));
			T.BlendMode = SE_BLEND_Translucent;
			C->DrawItem(T);
			if (bSel && CursorTex)
			{
				const float Bob = FMath::RoundToFloat(FMath::Sin(Accum * 0.f + PhaseT * 9.f) * 2.f) * SpriteScale;
				const FVector2D Cz(16 * SpriteScale, 16 * SpriteScale);
				FCanvasTileItem A(FVector2D(FMath::RoundToFloat(S.X - Cz.X * 0.5f), FMath::RoundToFloat(S.Y - 96 * SpriteScale + Bob)), CursorTex->GetResource(), Cz, FLinearColor(1.f, 0.9f, 0.1f));
				A.BlendMode = SE_BLEND_Translucent;
				C->DrawItem(A);
			}
		}
	// v0.9.4: where the pad's through ball is going (a faint ring on the space) and who LB sent on a run (a ring under him)
	if (Human >= 0 && !Setup.bWatchOnly && Phase == EPFPhase::Play)
	{
		const int32 PadTeam = P[Human].Team;
		if (Ball.Owner < 0 && Ball.LastKind == int32(EPFKick::Through) && Ball.LastTeam == PadTeam && Ball.ThroughT < 2.5f)
		{
			const FVector2D S = ToG(Ball.ThroughAim);
			const float Pulse = 1.f + 0.12f * FMath::Sin(Ball.ThroughT * 12.f);
			const FVector2D Sz = FVector2D(30, 12) * SpriteScale * Pulse;
			FCanvasTileItem T(S - Sz * 0.5f, RingTex->GetResource(), Sz, FLinearColor(1.f, 1.f, 1.f, 0.5f * (1.f - Ball.ThroughT / 2.5f)));
			T.BlendMode = SE_BLEND_Translucent; C->DrawItem(T);
		}
		// v0.9.8: while A / Y is held, a ring under the man the stick and the bar pick right now (a ball into space or a
		// through ball: a ring on the spot too), so the aim reads before the ball goes
		if (bPassCharging && ChargeOwner == Human)
		{
			const FLinearColor Col = bPassChargeLob ? FLinearColor(1.f, 0.6f, 0.2f, 0.9f) : bPassChargeThrough ? FLinearColor(0.4f, 0.95f, 1.f, 0.9f) : FLinearColor(0.6f, 1.f, 0.45f, 0.9f);
			if (P.IsValidIndex(PassPick))
			{
				const FVector2D S = ToG(P[PassPick].Pos);
				const FVector2D Sz = FVector2D(34, 14) * SpriteScale;
				FCanvasTileItem T(S - Sz * 0.5f, RingTex->GetResource(), Sz, Col);
				T.BlendMode = SE_BLEND_Translucent; C->DrawItem(T);
			}
			if (bPassChargeThrough || bPassChargeLob || !P.IsValidIndex(PassPick))
			{
				const FVector2D S = ToG(PassPickPt);
				const FVector2D Sz = FVector2D(24, 10) * SpriteScale;
				FCanvasTileItem T(S - Sz * 0.5f, RingTex->GetResource(), Sz, FLinearColor(Col.R, Col.G, Col.B, 0.5f));
				T.BlendMode = SE_BLEND_Translucent; C->DrawItem(T);
			}
		}
		// v0.16: where the ball coming to him will meet him (anticipation): a ring on the spot he is running onto, the
		// shot's colour while B is already wound up for the first-time strike
		if (AntT < 90.f && Ball.Owner < 0 && !P[Human].bSentOff)
		{
			const FVector2D S = ToG(AntAt);
			const float Pulse = 1.f + 0.1f * FMath::Sin(PhaseT * 12.f);
			const FVector2D Sz = FVector2D(26, 10) * SpriteScale * Pulse;
			FCanvasTileItem T(S - Sz * 0.5f, RingTex->GetResource(), Sz, bPreShot ? FLinearColor(1.f, 0.45f, 0.15f, 0.85f) : FLinearColor(1.f, 1.f, 1.f, 0.6f));
			T.BlendMode = SE_BLEND_Translucent; C->DrawItem(T);
		}
		for (const FPFPlayer& Q : P)
			if (Q.Team == PadTeam && Q.RunT > 0.f && Q.Index != Human && !Q.bSentOff)
			{
				const FVector2D S = ToG(Q.Pos);
				const FVector2D Sz = FVector2D(30, 12) * SpriteScale;
				FCanvasTileItem T(S - Sz * 0.5f, RingTex->GetResource(), Sz, FLinearColor(1.f, 0.9f, 0.1f, 0.8f));
				T.BlendMode = SE_BLEND_Translucent; C->DrawItem(T);
			}
	}
	// controlled-player ring (ISS)
	if (Human >= 0 && !Setup.bWatchOnly && P.IsValidIndex(Human) && !P[Human].bSentOff)
	{
		const FPFPlayer& H = P[Human];
		const FVector2D S = ToG(H.Pos);
		const FVector2D Sz = FVector2D(30, 12) * SpriteScale;
		FCanvasTileItem T(S - Sz * 0.5f, RingTex->GetResource(), Sz, H.Team == 0 ? FLinearColor(0.25f, 0.45f, 1.f) : FLinearColor(1.f, 0.35f, 0.2f));
		T.BlendMode = SE_BLEND_Translucent;
		C->DrawItem(T);
	}

	// v0.9.5 (ISS Deluxe): a small cross on the grass where a high ball will come down, until it lands
	if (Ball.Owner < 0 && Ball.Pos.Z > 1.5f && Phase == EPFPhase::Play)
	{
		FVector Bp = Ball.Pos, Bv = Ball.Vel; float T = 0.f;
		while (Bp.Z > 0.11f && T < 4.f) { float Sp_ = 0.f; Bv.Z -= G * 0.02f; PFBallPhys::Air(Bv, Sp_, 0.02f); Bp += Bv * 0.02f; T += 0.02f; }
		if (T > 0.2f)
		{
			const FVector2D S = ToG(V2(Bp));
			const float Px = FMath::Max(1.f, FMath::RoundToFloat(SpriteScale));
			const FLinearColor Col(1.f, 0.95f, 0.4f, FMath::Clamp(T * 2.f, 0.3f, 0.85f));
			for (int32 k = -3; k <= 3; ++k)
				for (int32 sgn = -1; sgn <= 1; sgn += 2)
				{
					FCanvasTileItem Dt(FVector2D(S.X + k * Px - Px * 0.5f, S.Y + k * sgn * Px * 0.5f - Px * 0.5f), GWhiteTexture, FVector2D(Px, Px), Col);
					Dt.BlendMode = SE_BLEND_Translucent; C->DrawItem(Dt);
				}
		}
	}

	// sort sprites by ground depth (atlas y of the feet)
	struct FDrawItem { float Depth; int32 Kind; int32 Idx; };
	TArray<FDrawItem> Items;
	for (const FPFPlayer& Pl : P) if (!Pl.bSentOff) Items.Add({ (float)Proj.GroundToAtlas(Pl.Pos).Y, 0, Pl.Index });
	Items.Add({ (float)Proj.GroundToAtlas(V2(Ball.Pos)).Y, 1, 0 });
	for (const FPFPlayer& Of : Officials) Items.Add({ (float)Proj.GroundToAtlas(Of.Pos).Y, 2, Of.Index });
	for (const FPFPlayer& Mg : Managers) Items.Add({ (float)Proj.GroundToAtlas(Mg.Pos).Y, 3, Mg.Index });
	for (int32 g = 0; g < 2; ++g) Items.Add({ (float)Proj.GroundToAtlas(FVector2D((g == 0 ? -1.f : 1.f) * HalfLen, 0.f)).Y, 4, g });
	// v0.22.1 GoalOrder: the goal line runs across the screen at a slant, so one depth for the whole goal put the keeper in front of
	// the south goal's near post and behind the north goal's far one. Each man (and the ball) near a goal is now placed against the
	// goal's own box: 0 the whole goal is drawn over him, 1 the net behind him and the frame over him, 2 he is over the whole goal.
	// The far goal is the one the camera sees into; a keeper is always over that one and always under the near one.
	if (bGoalOrder)
		for (int32 g = 0; g < 2; ++g)
		{
			const float Sg = g == 0 ? -1.f : 1.f; const bool bFar = bV ? Sg * V28.H.X > -0.05f : Sg * (Proj.Ax.X * Proj.Ay.Y - Proj.Ay.X * Proj.Ax.Y) * Proj.Ay.X > 0.f;   // (up the screen on the grass is (Ay.X, -Ax.X) / det)
			auto Side = [&](const FDrawItem& It) -> int32
			{
				FVector2D Q; float Z = 0.f; bool bK = false;
				if (It.Kind == 0) { Q = P[It.Idx].Pos; bK = P[It.Idx].bKeeper; }
				else if (It.Kind == 1) { Q = V2(Ball.Pos); Z = Ball.Pos.Z; }
				else if (It.Kind == 2) Q = Officials[It.Idx].Pos;
				else if (It.Kind == 3) Q = Managers[It.Idx].Pos;
				else return -1;
				const float In = Sg * Q.X - HalfLen, Y = Q.Y;   // metres behind the goal line
				if (In < -9.f || In > 11.f || FMath::Abs(Y) > 14.f) return -1;   // nowhere near it: as he stands
				if (bK && In < 2.6f) return bFar ? 2 : 0;
				if (In <= 0.f) return bFar ? 2 : 0;
				if (In >= 2.f) return bFar ? 0 : 2;
				if (Z > GoalH) return 2;
				if (bV && FMath::Abs(V28.H.Y) < 0.3f && FMath::Abs(Y) > GoalHalf) return -1;   // v0.28: seen from behind or in front of it
				if (bV && V28.H.Y < 0.f && FMath::Abs(Y) > GoalHalf) return Y > 0.f ? 2 : 0;
				if (Y < -GoalHalf) return 2;
				if (Y > GoalHalf) return 0;
				return bFar ? 1 : 0;
			};
			float Fd = 0.f; FDrawItem* Fi = nullptr; TArray<TPair<FDrawItem*, int32>, TInlineAllocator<32>> Near;
			for (FDrawItem& It : Items) { if (It.Kind == 4 && It.Idx == g) { Fi = &It; Fd = It.Depth; } const int32 Sd = Side(It); if (Sd >= 0) Near.Add({ &It, Sd }); }
			if (!Fi) continue;
			const float E = 0.001f; float Net = Fd - 400.f;   // (atlas rows: behind everything, when nobody is behind it)
			if (!bFar) Net = Fd;
			for (const auto& N : Near) if (N.Value == 0) Net = FMath::Max(Net, N.Key->Depth + E);
			float Fr = FMath::Max(Net + E, bFar ? Net : Fd);
			for (const auto& N : Near) if (N.Value == 1) { N.Key->Depth = FMath::Max(N.Key->Depth, Net + E); Fr = FMath::Max(Fr, N.Key->Depth + E); }
			for (const auto& N : Near) if (N.Value == 2) N.Key->Depth = FMath::Max(N.Key->Depth, Fr + E);
			Fi->Depth = Fr; const FDrawItem Nt = { Net, 5, g }; Items.Add(Nt);   // (Fi and Near point into Items: not used after this)
		}
	Items.StableSort([](const FDrawItem& A, const FDrawItem& B) { return A.Depth < B.Depth; });
	// v0.10 (owner: "the soccer ball is a little too big"): 16 x 0.56 = 9 sprite pixels beside the 64-pixel man (about 0.15 of
	// his height; 0.72 was 11.5), never under 5 screen pixels; in the hands a sprite pixel smaller still
	// v0.22.1 number23: the engine sets up a whole view for every batch of material tiles, so the men's numbers wait here and go
	// out together, a batch for each kit; before anything is drawn over one of them (Put) all that wait are drawn first
	struct FNumTile { UMaterialInstanceDynamic* M; FVector2D At, Size, A, B; FLinearColor Say; };
	TArray<FNumTile, TInlineAllocator<24>> NumWait;
	auto NumFlush = [&]()
	{
		if (!NumWait.Num()) return;
		NumWait.Sort([](const FNumTile& X, const FNumTile& Y) { return X.M < Y.M; });   // (none of them lies on another: its man would have been drawn over it)
		for (const FNumTile& N : NumWait) { FCanvasTileItem NT(N.At, N.M->GetRenderProxy(), N.Size, N.A, N.B); NT.SetColor(N.Say); C->DrawItem(NT); }
		NumWait.Reset();
	};
	// v0.29: a man turned about his middle (a dive that goes up the screen): everything put down for him goes with him
	struct { bool b = false; FVector2D P = FVector2D::ZeroVector, Go = FVector2D::ZeroVector; float Ang = 0.f, Kx = 1.f; } Tw;
	auto Put = [&](FCanvasTileItem& I)
	{
		if (Tw.b)
		{
			I.Position.X = Tw.P.X + (I.Position.X - Tw.P.X) * Tw.Kx; I.Size.X *= Tw.Kx; I.PivotPoint = (Tw.P - I.Position) / FVector2D(FMath::Max(1., I.Size.X), FMath::Max(1., I.Size.Y));
			I.Position += Tw.Go; I.Rotation = FRotator(0.f, Tw.Ang, 0.f);
		}
		const double R = I.Rotation.IsZero() ? 0. : I.Size.Size();   // a turned tile: anywhere round it
		for (const FNumTile& N : NumWait)
			if (I.Position.X - R < N.At.X + N.Size.X && I.Position.X + I.Size.X + R > N.At.X && I.Position.Y - R < N.At.Y + N.Size.Y && I.Position.Y + I.Size.Y + R > N.At.Y) { NumFlush(); break; }
		C->DrawItem(I);
	};
	bBallDrawn30 = false;
	auto DrawBallAt = [&](FVector2D S, bool bHeld)
	{
		if (!BallTex) return;
		BallDrawn30 = S; bBallDrawn30 = true;
		if (Tw.b) { const FVector2D R = S - Tw.P; BallDrawn30 = Tw.P + Tw.Go + FVector2D(R.X * Tw.Kx, R.Y).GetRotated(Tw.Ang); }
		const int32 Frame = int32(Ball.Roll / 0.35f) % 5;
		const float Px = FMath::Max(5.f, FMath::RoundToFloat(16.f * SpriteScale * BallDrawK * (OnBoard29() ? 1.75f : V28.N && PF::Ship(TEXT("ball32")) ? 1.5f : 1.f) - (bHeld ? SpriteScale : 0.f)));
		FCanvasTileItem T(FVector2D(FMath::RoundToFloat(S.X - Px * 0.5f), FMath::RoundToFloat(S.Y - Px * 0.5f)), BallTex->GetResource(), FVector2D(Px, Px),
			FVector2D(Frame / 5.f, 0), FVector2D((Frame + 1) / 5.f, 1), Setup.Weather == 2 && PFWeather19::On() ? FLinearColor(1.f, 0.36f, 0.05f) : FLinearColor::White);   // v0.19.4: the orange ball for snow
		T.BlendMode = SE_BLEND_Masked;
		Put(T);
	};
	// the ball in the hands of a frame drawn at TopLeft (cell pixels -> screen); facing away, it goes behind him
	FVector2D HeldBlend = FVector2D::ZeroVector;   // v0.17 fix2b: a keeper's ball going over to a new take's hold point (GkDrawSettle)
	const FPFPlayer* HeldPl = nullptr;   // v0.18 match-keepers: the man drawn (his glove holding the ball: GkHand)
	auto HeldBall = [&](const FPFSpriteSet& Set, EPFDir Dir, FName Pose, FVector2D TopLeft, bool bFlipX, bool bBehind) -> bool
	{
		FVector2D Hc;
		FVector2D Body;
		if (const FVector2D* H = HeldPl && HeldPl->bGkHand && HeldPl->GkHandPose == Pose ? nullptr : Set.HandAt(Dir, Pose)) Hc = *H;
		else if (const FVector2D* Gv = GkOldMotion() ? nullptr : GkGloveFor(Set, Dir, Pose, HeldPl)) Hc = Set.Pivot + *Gv;   // v0.18 match-keepers: in his drawn gloves
		else if (GkHeldBody(Set, Dir, Pose, Body)) Hc = Set.Pivot + Body;      // v0.17 fix2: a keeper's get-up or dive frame: against his body
		else Hc = FVector2D(Set.Pivot.X, Set.Pivot.Y - 42.f * Set.Texels);      // no anchor: in front of the chest
		if (bFlipX) Hc.X = GkOldMotion() ? Set.Cell - Hc.X : 2.f * Set.Pivot.X - Hc.X;   // v0.17 fix2: about his feet (the approved takes' pivot is 0, not half a cell)
		Hc += HeldBlend;
		(void)bBehind;
		DrawBallAt(TopLeft + Hc * (SpriteScale / Set.Texels), true);
		return true;
	};
	// v0.29 what a man is made of this frame, for his outline and the shadow the sun throws of him
	struct FSil { const FTexture* R; FVector2D At, Size, A, B; }; TArray<FSil, TInlineAllocator<8>> SilL; bool bSil = false;
	const bool bNight29 = Setup.Stage.StartsWith(TEXT("Floodlit")), bDull29 = Setup.Weather >= 1;
	for (const FDrawItem& It : Items)
	{
		Tw.b = false;
		if (It.Kind == 4 || It.Kind == 5) NumFlush();   // the goals and nets draw themselves
		if (It.Kind == 4) { if (bGoalArt) DrawLayer(GoalFront[It.Idx]); else GoalFrame(It.Idx); continue; }
		if (It.Kind == 5) { GoalBack(It.Idx, 2); continue; }
		if (It.Kind == 1)
		{
			if (!BallTex || HeldBy >= 0) continue;
			At28(V2(Ball.Pos)); DrawBallAt(ToW(Ball.Pos), false);
			continue;
		}
		const FPFPlayer& Pl = It.Kind == 2 ? Officials[It.Idx] : It.Kind == 3 ? Managers[It.Idx] : P[It.Idx];
		if (!Sets.IsValidIndex(Pl.SpriteSet) || !SpriteMat) continue;
		At28(Pl.Pos); if (VPersp > 0.f && VQ(Pl.Pos) < 0.2f) continue;
		HeldBlend = It.Kind == 0 && Pl.bKeeper ? Pl.GkBallBlend : FVector2D::ZeroVector;
		HeldPl = It.Kind == 0 && Pl.bKeeper ? &Pl : nullptr;
		const FPFSpriteSet& Set = Sets[Pl.SpriteSet];
		const FPFKit* Kit = It.Kind >= 2 ? nullptr : Pl.bKeeper ? (Pl.Team == 0 ? &Setup.Home.KeeperKit : &Setup.Away.KeeperKit) : (Pl.Team == 0 ? &Setup.Home.Kit : &Setup.Away.Kit);
		if (It.Kind == 2 && !Set.Id.StartsWith(TEXT("R"))) continue;   // officials' sprites not built yet
		if (It.Kind == 3 && !Set.Id.StartsWith(TEXT("C"))) continue;   // managers' sprites not built yet
		FName Pose = PoseFor(Pl);
		if (It.Kind == 0 && GKReelWho >= 0) Pose = GKReelPose(Pl, Pose);   // v0.17 -pfgkreel: the take being filmed (test only)
		// v0.11.4 test hook: -pfanimlog counts the frames each approved take is drawn for (a PFANIM line a minute)
		{
			static const bool bAnimLog = FParse::Param(FCommandLine::Get(), TEXT("pfanimlog"));
			static TMap<FString, int32> Drawn; static double NextLog = 0.;
			if (bAnimLog && It.Kind == 0)
			{
				FString Tk, Fn; if (!Pose.ToString().Split(TEXT("_f"), &Tk, &Fn, ESearchCase::CaseSensitive, ESearchDir::FromEnd)) Tk = TEXT("still:") + Pose.ToString();
				++Drawn.FindOrAdd((Pl.bKeeper ? TEXT("K/") : TEXT("P/")) + Tk);
				if (FPlatformTime::Seconds() > NextLog)
				{
					NextLog = FPlatformTime::Seconds() + 60.; Drawn.KeySort(TLess<FString>());
					FString L; for (const auto& KV : Drawn) L += FString::Printf(TEXT("%s=%d "), *KV.Key, KV.Value);
					UE_LOG(LogPF, Display, TEXT("PFANIM %s"), *L);
				}
			}
		}
		// v0.9 arcade poses: a body that hasn't got them yet draws its v0.8 pose
		if (!Set.Has(Pose))
		{
			static const TMap<FName, FName> ArcFallback = {
				{ TEXT("shot_a_plant"), TEXT("shot_plant") }, { TEXT("shot_a_back"), TEXT("shot_back") }, { TEXT("shot_a_strike"), TEXT("shot_strike") },
				{ TEXT("shot_a_follow"), TEXT("shot_follow") }, { TEXT("slide_go"), TEXT("tackle_stand") }, { TEXT("slide_flat"), TEXT("slide") },
				{ TEXT("slide_hand"), TEXT("sit_ground") }, { TEXT("slide_up"), TEXT("getup_kneel") }, { TEXT("tackle_lunge"), TEXT("tackle_stand") },
				{ TEXT("tackle_poke"), TEXT("block") }, { TEXT("gk_push_R"), TEXT("gk_dive_low_R1") }, { TEXT("gk_push_L"), TEXT("gk_dive_low_L1") } };
			if (const FName* Fb = ArcFallback.Find(Pose)) Pose = *Fb;
		}
		if (Pose == TEXT("sit_ground") && !Set.Has(Pose)) Pose = TEXT("slide");
		if (!Set.Has(Pose))
		{
			const FString PS = Pose.ToString();
			Pose = (PS.StartsWith(TEXT("run")) || PS.StartsWith(TEXT("sprint")) || PS.StartsWith(TEXT("dribble"))) ? (Set.Has(TEXT("run_contactR")) ? FName(TEXT("run_contactR")) : FName(TEXT("jog_contactR"))) : FName(TEXT("idle"));
			if (PS.EndsWith(TEXT("L")) && Set.Has(TEXT("run_contactL"))) Pose = TEXT("run_contactL");
		}
		EPFDir DrawDir = ScreenDir(Pl.Facing);
		// v0.10.2: the turn-back take is drawn from the way he was running before he turned (the take turns him round itself)
		const bool bTurnTake = It.Kind == 0 && Pl.TurnT > 0.f && Pose.ToString().StartsWith(TEXT("turn_")) && Pose.ToString().Contains(TEXT("_f"));
		if (bTurnTake) DrawDir = ScreenDir(Pl.TurnFrom);
		// v0.11.4: a drag-back or cut turns him round itself (drawn from the way he was going); a backpedal faces the man on the ball
		const bool bSkillTurn = It.Kind == 0 && Pl.SkillT > 0.f && Pl.bSkillTurn && Pose.ToString().StartsWith(TEXT("skill_"));
		const bool bBackTake = It.Kind == 0 && P.IsValidIndex(Ball.Owner) && Pose.ToString().StartsWith(TEXT("backpedal_"));
		if (bSkillTurn) DrawDir = ScreenDir(Pl.TurnFrom);
		if (bBackTake) DrawDir = ScreenDir(P[Ball.Owner].Pos - Pl.Pos);
		// v0.9.2: hold the drawn view until the facing is clearly in the next one (12 degrees past the boundary)
		if (It.Kind == 0)
		{
			FPFPlayer& PW = P[It.Idx];
			const FVector2D Sd = Proj.DirToScreen(Pl.Facing);
			const float A = FMath::RadiansToDegrees(FMath::Atan2(Sd.X, Sd.Y));
			// v0.9.8: DrawDir is the slot of the direction actually drawn; keep it until the facing is 12 degrees past
			// the half-way line to the next drawn direction (45 or 30 degrees apart)
			if (PW.DrawDir < 24 && !bTurnTake && !bSkillTurn && !bBackTake)
			{
				const float Dd = FMath::Abs(FMath::FindDeltaAngleDegrees(PW.DrawDir * 15.f, A));
				if (Dd < Set.DirStep * 0.5f + 12.f) DrawDir = EPFDir(PW.DrawDir);
			}
			// v0.19.3: he turns through the views in between (a quarter turn in one frame is a jump), and does not go back to the
			// view he just left for a twitch of his facing
			static const bool bTurnSm = PF::Ship(TEXT("smooth193"));
			if (bTurnSm && !Pl.bKeeper && !bTurnTake && !bSkillTurn && !bBackTake)
			{
				const int32 Want = int32(DrawDir) % 24, Now = PW.LookDir; const int32 St = FMath::Max(1, FMath::RoundToInt(Set.DirStep / 15.f));
				const float Age = float(AtmosTime) - PW.LookT;
				if (Now >= 24 || Age < 0.f || Phase != EPFPhase::Play) { PW.LookDir = PW.LookPrev = uint8(Want); PW.LookT = float(AtmosTime); }
				else if (Want != Now)
				{
					int32 D = (Want - Now + 36) % 24 - 12;   // -12 .. 11, clockwise positive
					const bool bBack = Want == PW.LookPrev && FMath::Abs(D) <= St && Age < (Pl.Index == Human && !Setup.bWatchOnly ? 0.08f : 0.25f);
					const float Each = Pl.Index == Human && !Setup.bWatchOnly ? 0.012f : 0.028f;
					if (bBack) DrawDir = EPFDir(Now);
					else if (FMath::Abs(D) > St && Age < Each) DrawDir = EPFDir(Now);
					else
					{
						if (FMath::Abs(D) > St) DrawDir = EPFDir((Now + (D > 0 ? St : -St) + 24) % 24);
						PW.LookPrev = uint8(Now); PW.LookDir = uint8(DrawDir); PW.LookT = float(AtmosTime);
					}
				}
			}
			else PW.LookDir = 255;
			uint8 Drawn = uint8(DrawDir); Set.Get(DrawDir, Pose, &Drawn); DrawDir = EPFDir(Drawn);
			PW.DrawDir = uint8(DrawDir);
		}
		// v0.8: a slide is drawn side-on (toward or away from the camera it reads as a man standing with his arms out)
		if (It.Kind == 0 && PFTackle23::Drawn(Pose)) { if (Pl.bTkFoul) DrawDir = ScreenDir(Pl.TkFace); }   // v0.23: drawn in all eight facings
		else if (It.Kind == 0 && Pl.Act == EPFAct::Slide) DrawDir = Proj.DirToScreen(Pl.Facing).X >= 0 ? EPFDir::E : EPFDir::W;
		// v0.9 keeper take-off: drawn front-on like the flight frames, thrown toward the dive's side of the screen
		if (It.Kind == 0 && Pl.Act == EPFAct::Dive && (Pose == TEXT("gk_push_R") || Pose == TEXT("gk_push_L")) && !Pl.DiveDir.IsNearlyZero())
		{
			DrawDir = EPFDir::S;
			Pose = Proj.DirToScreen(Pl.DiveDir).X < 0 ? FName(TEXT("gk_push_R")) : FName(TEXT("gk_push_L"));   // facing the camera, his right is screen-left
		}
		{
			static const bool bAud = FParse::Param(FCommandLine::Get(), TEXT("pfposeaudit"));
			if (bAud && It.Kind == 0) { FString Tk, Fn; int32 An = 0; if (Pose.ToString().Split(TEXT("_f"), &Tk, &Fn, ESearchCase::CaseSensitive, ESearchDir::FromEnd)) if (const FPFAnim* Aa = Set.Anims.Find(FName(*Tk))) An = Aa->N; PoseAudit(Pl, Pose, uint8(DrawDir), An); }
		}
		const bool bM29 = bV && It.Kind == 0 && Pl.bKeeper && !(Pl.Act == EPFAct::Dive && !Pl.DiveDir.IsNearlyZero()) && GkMir29(Pl, Pose);
		if (bM29)   // the other way round, a save to his left is the one to his right
		{
			const FString Ps = Pose.ToString(); static const TCHAR* Lr[][2] = { { TEXT("gks_tipl"), TEXT("gks_tipr") }, { TEXT("gks_parryl"), TEXT("gks_parryr") }, { TEXT("gks_shl"), TEXT("gks_shr") }, { TEXT("gks_shufl"), TEXT("gks_shufr") }, { TEXT("gks_shuffle_l"), TEXT("gks_shuffle_r") } };
			for (const auto& Q : Lr) for (int32 z = 0; z < 2; ++z) if (Ps.StartsWith(Q[z])) { const FName Nw(*(FString(Q[1 - z]) + Ps.Mid(FCString::Strlen(Q[z])))); if (Set.Has(Nw)) Pose = Nw; z = 2; }
		}
		if (It.Kind == 0 && Pl.bKeeper && bBd && !bSil)   // v0.33 gk33: drawn for these cameras
		{
			FName Tk; int32 Fk = 0; bool bMk3 = false; float Lf = 0.f; const bool bHs = HeldBy == Pl.Index;
			if (Keeper33(Pl, bHs, Tk, Fk, bMk3, Lf))
			{
				FVector2D U0, U1, Pv3, Hd; float Cl3 = 0.f;
				if (UTexture2D* Kx = Keeper33Tex(Pl, Tk, Fk, U0, U1, Pv3, Cl3, Hd))
				{
					const float K3 = SpriteScale / 1.42f; FVector2D Ft = ToG(Pl.Act == EPFAct::Dive ? Pl.Pos : GkDrawPos(Pl)) + FVector2D(Pv.Az.X, Pv.Az.Y) * (Lf * Zoom);
					if (Pl.Act == EPFAct::Dive && !Pl.DiveDir.IsNearlyZero() && Pl.Clip != TEXT("gk_smother") && FVector2D::Distance(Pl.DivePos0, Pl.Pos) < 7.f)
					{
						// his gloves go to where the ball is met: across as far as the dive was judged, half a metre out, as high as the ball; then down on to the grass
						// there, and up from it to where the match has him
						const float Fl3 = Pl.Clip.ToString().Contains(TEXT("high")) ? 0.45f : 0.29f, Tm = Pl.DiveMeetT > 0.12f ? FMath::Min(Pl.DiveMeetT, Fl3) : Fl3 * 0.8f, Le = Pl.ActLen - Pl.ActT; FVector2D Q0, Q1, Pp, H5; float Cc = 0.f;
						static const FName Up3(TEXT("up")), Dn3(TEXT("down")); Keeper33Tex(Pl, Proj.DirToScreen(Pl.DiveDir).Y < 0. ? Up3 : Dn3, 5, Q0, Q1, Pp, Cc, H5); if (bMk3) H5.X = -H5.X;
						const FVector2D To = Pl.DivePos0 + FVector2D(AttackDir(Pl.Team) * 0.5f, 0.f) + SafeN(Pl.DiveDir) * FMath::Max(0.2f, float(Pl.DiveDir.Size()) * Pl.A.KeeperReach - 0.3f), Az3(Pv.Az.X * Zoom, Pv.Az.Y * Zoom);
						const float Z3 = Pl.ActT < Fl3 ? Pl.DiveZ : FMath::Lerp(Pl.DiveZ, 0.12f, FMath::Clamp((Pl.ActT - Fl3) / 0.14f, 0.f, 1.f)); const FVector2D Body = ToG(To) + Az3 * Z3 - H5 * K3;
						Ft = FMath::Lerp(ToG(Pl.DivePos0), Body, double(FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Pl.ActT / Tm, 0.f, 1.f)))); if (Le < 0.42f && Pl.ActLen > Fl3 + 0.6f) Ft = FMath::Lerp(Body + FVector2D(0., 14.f * K3), ToG(Pl.Pos), double(FMath::SmoothStep(0.f, 1.f, 1.f - Le / 0.42f)));
					}
					if (bMk3) { Swap(U0.X, U1.X); Pv3.X = Cl3 - Pv3.X; Hd.X = -Hd.X; }
					FCanvasTileItem I(FVector2D(FMath::RoundToFloat(Ft.X - Pv3.X * K3), FMath::RoundToFloat(Ft.Y - Pv3.Y * K3)), Kx->GetResource(), FVector2D(Cl3, Cl3) * K3, U0, U1, FLinearColor::White); I.BlendMode = SE_BLEND_Translucent; Put(I);
					if (HeadScreen.IsValidIndex(It.Idx)) HeadScreen[It.Idx] = FVector2D(Ft.X, Ft.Y - 66.f * SpriteScale);
					if (bHs) DrawBallAt(Ft + Hd * K3, true);
					continue;
				}
			}
		}
		const FPFFrame& F = Set.Get(DrawDir, Pose);
		if (!F.bValid) continue;
		const float SpS = SpriteScale / Set.Texels;   // v0.12: screen pixels per atlas texel
		const bool bHolds = It.Kind == 0 && HeldBy == Pl.Index;
		const bool bAway = uint8(DrawDir) >= uint8(EPFDir::NE) && uint8(DrawDir) <= uint8(EPFDir::NW);
		FVector2D Feet = ToG(It.Kind == 0 && (Pl.bKeeper || !Pl.GkPin.IsZero()) ? GkDrawPos(Pl) : Pl.Pos);   // v0.17: a keeper's in-place take holds his planted foot (GkPin; and the overhead kick's get-up)
		if (It.Kind == 0 && HeadScreen.IsValidIndex(It.Idx)) HeadScreen[It.Idx] = FVector2D(Feet.X, Feet.Y - 66.f * SpriteScale);
		if (It.Kind == 0 && Pl.HopT > 0.f && Pl.Act == EPFAct::None && !PFTackle23::Drawn(Pose)) Feet.Y -= 15.f * SpriteScale * FMath::Sin(PI * Pl.HopT / 0.36f);   // v0.19.4: the shadow stays on the grass
		if (It.Kind == 0 && Pl.bKeeper && Pl.DiveLift > 0.f) Feet.Y -= DiveLiftNow(Pl) * SpS;   // v0.19.5: his shadow stays on the grass
		if (It.Kind == 0 && P.IsValidIndex(It.Idx))   // v0.23.3 celshadow24: where this drawing lies about his spot, for the shadow
		{
			FPFPlayer& Pc = P[It.Idx]; const bool bC = Pc.Act == EPFAct::Celebrate && F.bRect && F.Px.Y > 1.f;
			const float Wd = bC ? float(F.Px.X / F.Px.Y) : 0.f, Ly = FMath::Clamp((Wd - 1.1f) / 0.9f, 0.f, 1.f), Sd = bC ? float(F.Off.X + 0.5f * F.Px.X) / Set.Texels : 0.f;
			Pc.CelLie += (Ly - Pc.CelLie) * 0.3f; Pc.CelSide += (Sd - Pc.CelSide) * 0.3f;
		}
		const FVector2D Size(Set.Cell * SpS, Set.Cell * SpS);
		// v0.10.3 (play test S08): a locomotion frame drawn with its feet above the pivot is lowered onto the ground (shadow)
		FVector2D Pos(FMath::RoundToFloat(Feet.X - Set.Pivot.X * SpS), FMath::RoundToFloat(Feet.Y - (Set.Pivot.Y - F.Lift) * SpS));   // whole pixels: no sub-texel bleed (v0.8 audit)
		UMaterialInstanceDynamic* Mid = MidFor(SpriteMat, Pl.SpriteSet, Kit);
		// v0.12: the hi-res art carries its own colours (no kit keys) and its own mips, so it is drawn straight from the texture:
		// the kit material samples it point by point and darkened it
		const bool bArt = Set.Texels > 1.01f && Set.Atlas;
		// v0.17 looks (-pflooks only): a match player's takes go through his own look instance (null without the switch)
		UMaterialInstanceDynamic* LookMid = (bArt && It.Kind == 0 && PFLooks::On()) ? LookMidFor(Pl) : nullptr;
		// v0.17 heads (-pfheads only): his head type's sprite for the drawing's facing and tilt at its neck point (the drawn
		// head is erased from the atlas): the upper part before the body (the drawn neck, collar and raised arms in front of
		// it), the hanging hair (ponytails, dreads, long hair below the collar line) after it
		const int32 HeadT = (bArt && It.Kind == 0 && PFHeads::On()) ? HeadFor(Pl) : -1;
		// v0.17 heads_keepers: bAfter false = before the body is drawn, true = after it. Per frame (Tools/coupe/heads.py flags):
		// the upper part before the body unless the drawn head lay over his torso or arm (bit 0); the hanging hair after it
		// unless he faces the camera or his head is hidden (bit 1), its tilt held within 30 degrees of screen-down (H9). A
		// keeper's head cell is drawn bigger about the neck point (his drawn head is, H3). A man on the France head keeps
		// his drawn head: no cell, the overlay of the drawn head before the erase over the body (H12)
		const bool bKeepHead = HeadT >= 0 && PFHeads::KeepsDrawn(HeadT);
		auto DrawHead = [&](const FPFFrame& Fr, bool bMir, bool bAfter, FVector2D Shift = FVector2D::ZeroVector)
		{
			if (HeadT < 0 || !Fr.bRect || Fr.HeadDir < 0) return;
			const bool bFl = Fr.bFlip != bMir;
			FVector2D Off = Fr.Off; if (bMir) Off.X = -(Off.X + Fr.Px.X);
			const FVector2D TL(FMath::RoundToFloat(Feet.X + Off.X * SpS) + Shift.X, FMath::RoundToFloat(Feet.Y + Off.Y * SpS) + Shift.Y);
			if (bKeepHead)
			{
				if (!bAfter || !Set.HeadOrig || Fr.HeadOrigPx.X <= 0.f) return;
				const float X = bFl ? Fr.Px.X - (Fr.HeadOrigOff.X + Fr.HeadOrigPx.X) : Fr.HeadOrigOff.X;
				FVector2D A = Fr.HeadOrigUV0, B = Fr.HeadOrigUV1;
				if (bFl) Swap(A.X, B.X);
				const FVector2D At = TL + FVector2D(X, Fr.HeadOrigOff.Y) * SpS;   // on the body's own texel grid (no rounding)
				if (bSil) { SilL.Add({ Set.HeadOrig->GetResource(), At, Fr.HeadOrigPx * SpS, A, B }); return; }
				if (UMaterialInstanceDynamic* OM = OrigMidFor(Pl)) { FCanvasTileItem I(At, OM->GetRenderProxy(), Fr.HeadOrigPx * SpS, A, B); Put(I); return; }
				FCanvasTileItem I(At, Set.HeadOrig->GetResource(), Fr.HeadOrigPx * SpS, A, B, FLinearColor::White); I.BlendMode = SE_BLEND_Translucent; Put(I);
				return;
			}
			UTexture2D* HT = PFHeads::Atlas();
			if (!HT) return;
			const FVector2D Neck = TL + FVector2D(bFl ? Fr.Px.X - Fr.HeadP.X : Fr.HeadP.X, Fr.HeadP.Y) * SpS;
			const float HS = SpS * Set.HeadScale;
			for (int32 Part = 0; Part < 2; ++Part)
			{
				const bool bLower = Part == 1;
				const bool bNow = bLower ? (((Fr.HeadFlags & 2) != 0) != bAfter) : (((Fr.HeadFlags & 1) != 0) == bAfter);
				if (!bNow) continue;
				float Ang = float(Fr.HeadAng);
				if (bLower) { if (FMath::Abs(Ang) > 120.f) continue; Ang = FMath::Clamp(Ang, -30.f, 30.f); }
				PFHeads::FCell Cl;
				if (!PFHeads::Cell(HeadT, Fr.HeadDir, Ang, bLower, Cl)) continue;
				FVector2D A = Cl.UV0, B = Cl.UV1;
				if (bFl) Swap(A.X, B.X);   // a flipped drawing's head is the same head flipped (its tilt mirrors with it)
				const FVector2D At(FMath::RoundToFloat(Neck.X - (bFl ? Cl.Px.X - Cl.P.X : Cl.P.X) * HS), FMath::RoundToFloat(Neck.Y - Cl.P.Y * HS));
				if (bSil) { SilL.Add({ HT->GetResource(), At, Cl.Px * HS, A, B }); continue; }
				if (UMaterialInstanceDynamic* HM = HeadMidFor(Pl)) { FCanvasTileItem I(At, HM->GetRenderProxy(), Cl.Px * HS, A, B); Put(I); continue; }
				FCanvasTileItem I(At, HT->GetResource(), Cl.Px * HS, A, B, FLinearColor::White); I.BlendMode = SE_BLEND_Translucent; Put(I);
			}
		};
		auto Tile = [&](const FVector2D& At, const FVector2D& A, const FVector2D& B)
		{
			if (LookMid) return FCanvasTileItem(At, LookMid->GetRenderProxy(), Size, A, B);
			if (!bArt) return FCanvasTileItem(At, Mid->GetRenderProxy(), Size, A, B);
			FCanvasTileItem I(At, Set.Atlas->GetResource(), Size, A, B, FLinearColor::White); I.BlendMode = SE_BLEND_Translucent; return I;
		};
		// v0.14.1: a frame of the owner's approved takes is its own rectangle placed from the feet; bMir mirrors it about them
		auto TileF = [&](const FPFFrame& Fr, bool bMir)
		{
			FVector2D A = Fr.UV0, B = Fr.UV1;
			if (!Fr.bRect) { if (bMir != Fr.bFlip) Swap(A.X, B.X); return Tile(Pos, A, B); }
			FVector2D Off = Fr.Off; bool bFl = Fr.bFlip;
			if (bMir) { Off.X = -(Off.X + Fr.Px.X); bFl = !bFl; }
			if (bFl) Swap(A.X, B.X);
			if (LookMid) return FCanvasTileItem(FVector2D(FMath::RoundToFloat(Feet.X + Off.X * SpS), FMath::RoundToFloat(Feet.Y + Off.Y * SpS)), LookMid->GetRenderProxy(), Fr.Px * SpS, A, B);
			FCanvasTileItem I(FVector2D(FMath::RoundToFloat(Feet.X + Off.X * SpS), FMath::RoundToFloat(Feet.Y + Off.Y * SpS)), Set.Atlas->GetResource(), Fr.Px * SpS, A, B, FLinearColor::White);
			I.BlendMode = SE_BLEND_Translucent; return I;
		};
		// v0.29: a dark edge round him so he stands off the grass, and (on his feet) his own shape thrown on the ground: away from the sun by
		// day, two faint ones under the floodlights, hardly any in rain, snow and fog
		auto Edge29 = [&](const FPFFrame& Fr, bool bMir, bool bCast)
		{
			if (!bBd || !bArt || !Fr.bRect) return;
			SilL.Reset(); bSil = true; DrawHead(Fr, bMir, false); DrawHead(Fr, bMir, true); bSil = false;
			FVector2D A = Fr.UV0, B = Fr.UV1, Off = Fr.Off; bool bFl = Fr.bFlip; if (bMir) { Off.X = -(Off.X + Fr.Px.X); bFl = !bFl; } if (bFl) Swap(A.X, B.X);
			SilL.Add({ Set.Atlas->GetResource(), FVector2D(FMath::RoundToFloat(Feet.X + Off.X * SpS), FMath::RoundToFloat(Feet.Y + Off.Y * SpS)), Fr.Px * SpS, A, B });
			if (bCast)
				for (int32 n = 0; n < (bNight29 ? 2 : 1); ++n)
				{
					const FVector2D K = bNight29 ? FVector2D(n ? 0.42f : -0.42f, 0.16f) : Setup.Stage == TEXT("Sunset") ? FVector2D(0.95f, 0.30f) : FVector2D(0.52f, 0.24f);
					const FLinearColor Cc(0.f, 0.01f, 0.03f, (bNight29 ? 0.20f : 0.36f) * (bDull29 ? 0.45f : 1.f));
					auto Dn = [&](double X, double Y) { const double H = Feet.Y - Y; return FVector2D(X + H * K.X, Feet.Y + H * K.Y); };
					for (const FSil& Q : SilL)
					{
						const FVector2D P0 = Dn(Q.At.X, Q.At.Y), P1 = Dn(Q.At.X + Q.Size.X, Q.At.Y), P2 = Dn(Q.At.X + Q.Size.X, Q.At.Y + Q.Size.Y), P3 = Dn(Q.At.X, Q.At.Y + Q.Size.Y);
						TArray<FCanvasUVTri> Tr; Tr.SetNum(2);
						Tr[0].V0_Pos = P0; Tr[0].V1_Pos = P1; Tr[0].V2_Pos = P2; Tr[0].V0_UV = Q.A; Tr[0].V1_UV = FVector2D(Q.B.X, Q.A.Y); Tr[0].V2_UV = Q.B;
						Tr[1].V0_Pos = P0; Tr[1].V1_Pos = P2; Tr[1].V2_Pos = P3; Tr[1].V0_UV = Q.A; Tr[1].V1_UV = Q.B; Tr[1].V2_UV = FVector2D(Q.A.X, Q.B.Y);
						for (FCanvasUVTri& Tq : Tr) Tq.V0_Color = Tq.V1_Color = Tq.V2_Color = Cc;
						FCanvasTriangleItem TI(Tr, Q.R); TI.BlendMode = SE_BLEND_Translucent; C->DrawItem(TI);
					}
				}
			const float E1 = FMath::Max(1.f, FMath::RoundToFloat(SH / 1080.f * 1.1f));
			static const FVector2D O4[4] = { FVector2D(-1, 0), FVector2D(1, 0), FVector2D(0, -1), FVector2D(0, 1) };
			for (const FSil& Q : SilL) for (const FVector2D& O : O4) { FCanvasTileItem I(Q.At + O * E1, Q.R, Q.Size, Q.A, Q.B, FLinearColor(0.f, 0.012f, 0.02f, 0.5f)); I.BlendMode = SE_BLEND_Translucent; Put(I); }
		};
		FVector2D UV0 = F.UV0, UV1 = F.UV1;
		if (F.bFlip) Swap(UV0.X, UV1.X);
		if (It.Kind == 0 && !Set.bStatic && Pl.Act == EPFAct::Dive && !Pl.DiveDir.IsNearlyZero() && (Pose.ToString().StartsWith(TEXT("gk_dive_")) || Pose.ToString().StartsWith(TEXT("gk_getup")) || Pose.ToString().StartsWith(TEXT("gk_getball")) || Pose.ToString().StartsWith(TEXT("gk_smother"))) && Pose.ToString().Contains(TEXT("_f")))
		{
			// v0.9.9: the owner's approved dive, drawn as it was approved (front-on, diving to screen-left = his right);
			// a dive to screen-right is the same take mirrored. The game moves him; the art carries the height.
			const FPFFrame& DF = Set.Get(EPFDir::S, Pose);
			if (DF.bValid)
			{
				float DiveAng = 0.f; const bool bRight = DiveRight29(Pl, &DiveAng); const FVector2D Feet0 = Feet;
				// v0.29: turned the way he goes. His middle keeps its distance along the dive and its height over the grass; how far he is turned
				// goes by how flat the drawing lies, so he leans into it, flies along it, lies along it and stands up out of it
				const bool bMk = bV && GkMir29(Pl, FName(TEXT("gks_set"))), bUp29 = Pose.ToString().StartsWith(TEXT("gk_get"));
				auto Turn29 = [&](const FPFFrame& Fr, bool bMir, bool bDrR, FName bDrPose)   // bMir: shown the other way round; bDrR: the drawing of the dive to the right
				{
					if (!bV || !Fr.bRect) return;
					FPFPlayer& Pw = P[It.Idx]; const double Now = FPlatformTime::Seconds(); const float Dn = Pw.Tw29T < 0. || Now - Pw.Tw29T > 0.25 ? 1.f : 1.f - FMath::Exp(-float(Now - Pw.Tw29T) * (Dive30() && Pl.ActT < DiveFlightFor(Pl) ? 70.f : 22.f));
					const float Ra = float(Fr.Px.X / FMath::Max(1., Fr.Px.Y)); float Flat = bUp29 ? FMath::Clamp((Ra - 0.92f) / 0.3f, 0.f, 1.f) : FMath::Clamp((Ra - 0.74f) / 0.22f, 0.f, 1.f);
					if (Dive30() && Pl.Clip.ToString().StartsWith(TEXT("gk_dive")) && !bUp29) Flat = FMath::Max(Flat, FMath::SmoothStep(0.08f, 0.22f, Pl.ActT / DiveFlightFor(Pl)));   // v0.30: off the ground he is turned the whole way
					// how the drawing lies: from its size, less how thick he is; down to the right, or up to the left
					const float Tk = 38.f * Set.Texels, Li = FMath::RadiansToDegrees(FMath::Atan2(FMath::Max(0.f, float(Fr.Px.Y) - Tk), FMath::Max(1.f, float(Fr.Px.X) - Tk))), Own = bDrR ? Li : 180.f + Li;
					const float Ad29 = bMir != bMk ? 180.f - DiveAng : DiveAng; float Want = FMath::Clamp(float(FMath::FindDeltaAngleDegrees(Own, Ad29)), -110.f, 110.f) * (Dive30() ? 0.96f : 0.8f) * Flat; if (bMir) Want = -Want; Pw.Tw29T = Now; Pw.Tw29 = Dn >= 1.f ? Want : Pw.Tw29 + (Want - Pw.Tw29) * Dn;
					const FVector2D Ds = Proj.DirToScreen(Pl.DiveDir).GetSafeNormal(); double Ox = Fr.Off.X; if (bMir) Ox = -(Ox + Fr.Px.X);
					const FVector2D Mid29 = Feet + FVector2D(Ox + 0.5 * Fr.Px.X, Fr.Off.Y + 0.5 * Fr.Px.Y) * SpS; const FVector2D Cr = Mid29 - Feet0;
					const float Al = float(Cr.X) * (bDrR != bMir ? 1.f : -1.f), Kx = FMath::Lerp(1.f, 0.82f, FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Pw.Tw29))));
					Tw.b = true; Tw.P = Mid29; Tw.Ang = Pw.Tw29; Tw.Kx = Kx; Tw.Go = Feet0 + Ds * (Al * Kx) + FVector2D(0, Cr.Y) - Mid29;
					FVector2D Ln30 = Ds; const float Px30 = Dive30() && FMath::Abs(Ds.Y) > 0.5 ? float(Proj.DirToScreen(FVector2D(AttackDir(Pl.Team), 0)).GetSafeNormal().X) : 0.f;
					if (Px30 != 0.f) { Ln30 = FVector2D(Ds.X + 0.68f * Px30 * FMath::Abs(Ds.Y), Ds.Y).GetSafeNormal(); Tw.Go.X += Px30 * 15.f * Flat * SpriteScale; }   // (his legs stay out of the net)
					float Air = 0.f, Lf = 0.f; FVector2D Gl = FVector2D::ZeroVector;
					if (Dive30())
					{
						// v0.30: off the grass in an arc, down with a small bounce; his shadow stays under him
						const float Fl = DiveFlightFor(Pl), T = Pl.ActT; const bool bHi = Pl.Clip.ToString().Contains(TEXT("high"));
						if (Pl.Clip.ToString().StartsWith(TEXT("gk_dive"))) Air = T < Fl ? (bHi ? 9.f : 5.f) * FMath::Sin(PI * T / Fl) : T < Fl + 0.17f ? (bHi ? 4.f : 2.5f) * FMath::Sin(PI * (T - Fl) / 0.17f) : 0.f;
						Lf = DiveLiftNow(Pl) / FMath::Max(0.25f, Set.Texels); if (T < Fl) Air = FMath::Max(0.f, Air - Lf); Tw.Go.Y -= Air * SpriteScale;   // (he may be up already, to reach the ball)
						// his gloves go to the ball: the last sixth of a second before it is there; what that took is given back while he lies and gets up
						if (Pw.Gl30N != Pl.ActN) { Pw.Gl30N = Pl.ActN; Pw.Gl30 = FVector2D::ZeroVector; }
						if (Pl.DiveMeetT > 0.f && T <= Pl.DiveMeetT && !bHolds)
						{
							const FVector2D Gv = Feet + GkHoldAt(Set, bDrPose, EPFDir::S, bMir, &Pl) * SpS - Tw.P; const FVector2D R = FVector2D(Gv.X * Kx, Gv.Y).GetRotated(Tw.Ang);
							const float Ta = Pl.DiveMeetT - T; const FVector Bm(Ball.Pos.X + Ball.Vel.X * Ta, Ball.Pos.Y + Ball.Vel.Y * Ta, FMath::Max(0.11f, float(Ball.Pos.Z + Ball.Vel.Z * Ta) - 0.5f * G * Ta * Ta));   // (where it will be when he meets it)
							FVector2D E = BallScreen29(Bm) - (Tw.P + Tw.Go + R); const float Cap = 34.f * SpriteScale; if (E.Size() > Cap) E *= Cap / E.Size();
							const float W = FMath::SmoothStep(0.f, 1.f, FMath::Clamp((T - Pl.DiveMeetT + 0.17f) / 0.17f, 0.f, 1.f)); Pw.Gl30 = E * (W * (Ball.bBeatsKeeper ? 0.7f : 1.f) / SpriteScale);
						}
						Gl = Pw.Gl30 * FMath::Exp(-3.5f * FMath::Max(0.f, T - Pl.DiveMeetT - 0.06f)); Tw.Go += Gl * SpriteScale;
					}
					Pw.BdC = Tw.P + Tw.Go - Feet0; Pw.bBdDive = true;
					if (bBd && ShadowTex)
					{
						const float Sk = 1.f - 0.022f * Air; const FVector2D At = Feet0 + Ds * (Al * Kx) + FVector2D(3.f + 0.35f * Air, 2.f + 0.15f * Air) * SpriteScale + FVector2D(0.f, Lf * SpriteScale) + FVector2D(Gl.X * SpriteScale + Px30 * 15.f * Flat * SpriteScale, 0.f), L = FVector2D(FMath::Lerp(26.f, 58.f, Flat), 13.f) * (SpriteScale * Sk);
						FCanvasTileItem Sd(At - L * 0.5f, ShadowTex->GetResource(), L, FLinearColor::White); Sd.BlendMode = SE_BLEND_Translucent; Sd.Rotation = FRotator(0.f, FMath::RadiansToDegrees(float(FMath::Atan(Ln30.Y / (FMath::Abs(Ln30.X) < 0.01 ? 0.01 : Ln30.X)))) * Flat, 0.f); Sd.PivotPoint = FVector2D(0.5f, 0.5f); C->DrawItem(Sd);
					}
				};
				// test only (the -pfgkreel films): where the ball is against his feet, in sprite texels, frame by frame
				if (Pl.Index == GKReelWho)
				{
					const FVector2D BO = (Pv.ToAtlas(Ball.Pos) - Proj.GroundToAtlas(Pl.Pos)) * Zoom / SpS;
					{ const FVector2D Dp = GkDrawPos(Pl); UE_LOG(LogPF, Display, TEXT("PFGKD2 pose %s right %d ball %.1f %.1f z %.2f pos %.3f %.3f t %.3f draw %.3f %.3f"), *Pose.ToString(), bRight ? 1 : 0, BO.X, BO.Y, Ball.Pos.Z, Pl.Pos.X, Pl.Pos.Y, Pl.ActT, Dp.X, Dp.Y); }   // (draw: where he is drawn, the pins included)
				}
				// v0.17 candidate -pfgkdive2 (PFGkDive2.cpp): the take's frame for this side of the screen, drawn as its entry
				// says (since the dive mirror the screen-right entry is the screen-left drawing with the flip bit set)
				if (PFGkDive2::On())
				{
					const FName RP(*(Pose.ToString() + (bRight ? TEXT("_dr") : TEXT("_dl"))));
					if (Set.Has(RP))
					{
						const FPFFrame& RF = Set.Get(EPFDir::S, RP);
						if (RF.bValid)
						{
							if (Pose.ToString().StartsWith(TEXT("gk_getup"))) Feet.Y += Pl.RiseDrop * SpS;   // v0.19.4
							FVector2D Rise = FVector2D::ZeroVector; if (Pose.ToString().StartsWith(TEXT("gk_getup22")) || Pose.ToString().StartsWith(TEXT("gk_getball22"))) { Rise = Pl.RiseOff * SpS; Feet += Rise; }   // v0.21.1: from exactly where he lies
							Turn29(RF, bMk, bRight, RP); Edge29(RF, bMk, false);
							FCanvasTileItem RT = TileF(RF, bMk);
							DrawHead(RF, bMk, false);   // -pfheads: the redrawn frame carries its own neck point
							Put(RT);
							DrawHead(RF, bMk, true);
							if (bHolds) HeldBall(Set, EPFDir::S, RP, Pos + Rise, bMk, false);   // v0.17 merge: on the frame drawn (its entry is this side's already)
							continue;
						}
					}
				}
				FCanvasTileItem DT = TileF(DF, bRight);
				// v0.17 test hook -pfgkside (the owner: north-goal dives "dive and lean back" instead of going sideways): the dive
				// carries him along his goal line, which this camera sees as a 40-degree slope, so a flight drawn flat to the
				// side climbs up (or drops down) the screen. Drawing only: the sprite keeps the sideways part of that travel and
				// loses the up/down part (the game's position, and so every save, is unchanged).
				FVector2D SideOff = FVector2D::ZeroVector;
				{
					// It eases back onto his real place while he gets up. -pfgkside=tilt instead keeps the travel and turns the flying
					// body onto it (about the feet), so a body lying flat lies along the goal line as the camera sees it.
					static int32 GKSide = -1;
					if (GKSide < 0) { FString V; GKSide = FParse::Value(FCommandLine::Get(), TEXT("pfgkside="), V) ? (V == TEXT("tilt") ? 2 : 1) : (FParse::Param(FCommandLine::Get(), TEXT("pfgkside")) ? 1 : 0); }
					if (GKSide > 0 && Pl.Clip.ToString().StartsWith(TEXT("gk_dive")))
					{
						const float MoveT = DiveMoveFor(Pl);
						const float In = FMath::Min(Pl.ActT / MoveT, 1.f);
						const float Out = FMath::Clamp(1.f - (Pl.ActT - MoveT - 0.25f) / 0.5f, 0.f, 1.f);
						if (GKSide == 1)
						{
							const FVector2D Trav = Pl.DiveDir * Pl.A.KeeperReach * In;
							SideOff.Y = -FMath::RoundToFloat(Proj.DirToScreen(Trav).Y * Zoom * Out);
							DT.Position += SideOff;
						}
						else
						{
							const FVector2D S = Proj.DirToScreen(Pl.DiveDir).GetSafeNormal();
							const float Slope = FMath::RadiansToDegrees(FMath::Atan2(S.Y, FMath::Abs(S.X)));   // + = the travel drops down the screen
							// only a body lying flat is turned the whole way (a rising, upright frame keeps its own angle): by how wide the frame is
							const float Flat = DF.bRect ? FMath::Clamp((DF.Px.X / FMath::Max(1.f, DF.Px.Y) - 1.f) / 1.2f, 0.f, 1.f) : 1.f;
							DT.Rotation = FRotator(0.f, (bRight ? Slope : -Slope) * Flat * In * Out, 0.f);
							DT.PivotPoint = (Feet - DT.Position) / DT.Size;
						}
					}
				}
				Turn29(DF, bRight, false, Pose); Edge29(DF, bRight, false);
				DrawHead(DF, bRight, false, SideOff);
				Put(DT);
				DrawHead(DF, bRight, true, SideOff);
				if (bHolds) HeldBall(Set, EPFDir::S, Pose, Pos + SideOff, bRight, false);
				continue;
			}
		}
		if (It.Kind == 0 && !Set.bStatic && Pl.Act == EPFAct::Dive && !Pl.DiveDir.IsNearlyZero() && !Pose.ToString().Contains(TEXT("_f")))   // v0.10: approved frames (the get-up's settle) are drawn as they are
		{
			const FString ClipPose = PFClips::Get(Pl.Clip).At(Pl.ActT * Pl.A.AnimRate).ToString();
			if (ClipPose.StartsWith(TEXT("gk_stretch")))
			{
				// ISS dive: the keeper flies flat. The front-on full-stretch still is turned so his hands lead along the
				// dive as the camera sees it, and lifted to the dive's height (high dives fly higher).
				FName SP = ClipPose.EndsWith(TEXT("R")) ? FName(TEXT("gk_stretch_R")) : FName(TEXT("gk_stretch_L"));
				if (!Set.Has(SP)) SP = Set.Has(TEXT("gk_catch_high")) ? FName(TEXT("gk_catch_high")) : FName(TEXT("idle"));
				const FVector2D DS = SafeN(Proj.DirToScreen(Pl.DiveDir), FVector2D(1, 0));
				const bool bHighDive = Pl.Clip.ToString().Contains(TEXT("high"));
				// the club's own flat dive (owner's R08 pack, audited): drawn as is, hands leading toward the dive on screen
				const FName Fly = DS.X < 0 ? (bHighDive ? FName(TEXT("gk_fly_high_L")) : FName(TEXT("gk_fly_low_L"))) : (bHighDive ? FName(TEXT("gk_fly_high_R")) : FName(TEXT("gk_fly_low_R")));
				// v0.9 (owner: dives "more convincing and drawn better"): the body's own 5-frame dive, front-on - reach,
				// full flat flight on an arc, landing flat - with turf thrown up where he lands (SpawnDust)
				if (Set.Has(TEXT("gk_fly_R")) && Set.Has(TEXT("gk_land_L")))
				{
					const TCHAR* Sd = DS.X < 0 ? TEXT("R") : TEXT("L");   // facing the camera, his right is screen-left
					const float Pr = FMath::Clamp(Pl.ActT / DiveFlightFor(Pl), 0.f, 1.f);
					const bool bLanded = Pr >= 1.f;
					const FName FP(*FString::Printf(TEXT("%s_%s"), bLanded ? TEXT("gk_land") : Pr < 0.62f ? TEXT("gk_reach") : TEXT("gk_fly"), Sd));
					const FPFFrame& FF = Set.Get(EPFDir::S, FP);
					const float Peak = bHighDive ? 1.05f : 0.5f;
					const float Z = bLanded ? 0.f : 0.1f + Peak * FMath::Sin(PI * FMath::Min(1.f, Pr * 1.05f));
					const FVector2D Body = ToW(FVector(Pl.Pos.X, Pl.Pos.Y, Z));
					const FVector2D DTL(FMath::RoundToFloat(Body.X - Set.Pivot.X * SpriteScale), FMath::RoundToFloat(Body.Y - Set.Pivot.Y * SpriteScale));
					FVector2D U0 = FF.UV0, U1 = FF.UV1;
					if (FF.bFlip) Swap(U0.X, U1.X);
					FCanvasTileItem DT = Tile(DTL, U0, U1);
					Put(DT);
					if (bHolds) HeldBall(Set, EPFDir::S, FP, DTL, false, false);
					continue;
				}
				if (Set.Has(Fly))
				{
					// v0.8 ISS-style dive: take-off, a flat flight on an arc (higher for a high dive), then he lands
					// full length on the turf (the smother frame) and the clip's get-up follows
					const float Pr = FMath::Clamp(Pl.ActT / DiveFlightFor(Pl), 0.f, 1.f);   // airborne part only; the body keeps moving to DiveMoveT
					const bool bLanded = Pr >= 1.f && Set.Has(TEXT("gk_smother"));
					FName FP = bLanded ? FName(TEXT("gk_smother")) : Fly;
					// v0.9: the body's own reach frame (arms out past his head) as he leaves the ground, then the flat flight
					bool bReach = false;
					if (!bLanded && Pr < 0.22f && Set.Has(TEXT("gk_reach_R")) && Set.Has(TEXT("gk_reach_L"))) { FP = DS.X < 0 ? FName(TEXT("gk_reach_R")) : FName(TEXT("gk_reach_L")); bReach = true; }
					const FPFFrame& FF = Set.Get(EPFDir::S, FP);
					// the smother frame lies with the hands to screen-left; mirror it for a dive to the right
					const bool bMir = bLanded && DS.X >= 0 && !bReach;
					const float Peak = bHighDive ? 1.05f : 0.45f;
					const float Z = bLanded ? 0.f : 0.12f + Peak * FMath::Sin(PI * FMath::Min(1.f, Pr * 1.1f));
					const FVector2D Body = ToW(FVector(Pl.Pos.X, Pl.Pos.Y, Z));
					const FVector2D DTL(Body.X - Set.Pivot.X * SpriteScale, Body.Y - Set.Pivot.Y * SpriteScale);
					FVector2D U0 = FF.UV0, U1 = FF.UV1;
					if (bMir != FF.bFlip) Swap(U0.X, U1.X);
					FCanvasTileItem DT = Tile(DTL, U0, U1);
					Put(DT);
					if (bHolds) HeldBall(Set, EPFDir::S, FP, DTL, bMir, false);
					continue;
				}
				const FPFFrame& SF = Set.Get(EPFDir::S, SP);
				if (SF.bValid)
				{
					const float Ang = FMath::RadiansToDegrees(FMath::Atan2(DS.X, -DS.Y));      // clockwise from "head up"
					const float Z = Pl.Clip.ToString().Contains(TEXT("high")) ? 1.15f : 0.45f;
					const FVector2D Body = ToW(FVector(Pl.Pos.X, Pl.Pos.Y, Z));
					const FVector2D Piv(0.5f, 56.f / 96.f);
					FVector2D SU0 = SF.UV0, SU1 = SF.UV1;
					if (SF.bFlip) Swap(SU0.X, SU1.X);
					FCanvasTileItem DT = Tile(Body - Size * Piv, SU0, SU1);
					DT.Rotation = FRotator(0, Ang, 0); DT.PivotPoint = Piv;
					Put(DT);
					continue;
				}
			}
		}
		// v0.29: up from a dive that was turned: his drawing goes over to where he stands, it does not jump there
		if (bV && It.Kind == 0 && Pl.bKeeper && F.bRect)
		{
			FPFPlayer& Pw = P[It.Idx]; const FVector2D Mc((bM29 ? -1. : 1.) * (F.Off.X * SpS + 0.5 * F.Px.X * SpS), F.Off.Y * SpS + 0.5 * F.Px.Y * SpS); const double Now = FPlatformTime::Seconds();
			if (Pw.bBdDive) { Pw.BdOff = (Pw.BdC - Mc) / SpS; Pw.bBdDive = false; if (Pw.BdOff.Size() > 160.) Pw.BdOff = FVector2D::ZeroVector; }
			else Pw.BdOff *= FMath::Exp(-FMath::Clamp(float(Now - Pw.Tw29T), 0.f, 0.1f) * 5.f);
			Pw.Tw29T = Now; if (Pw.BdOff.SizeSquared() > 0.25) { Feet += Pw.BdOff * SpS; Pos += Pw.BdOff * SpS; }
		}
		// v0.16: a throw-in frame says itself whether the ball is behind him (SetPieceHands)
		bool bBallBack = bAway;
		if (bHolds) if (const bool* Hb = Set.HandBehindAt(DrawDir, Pose)) bBallBack = *Hb;   // v0.17 -pfgkhold: the frame says (the tucked ball "c" is behind his arm)
		if (bHolds && ThrowBehind.Num()) if (const TArray<FName>* Rv = Set.Resolved.Find(Pose)) if (const bool* Bb = ThrowBehind.Find((*Rv)[uint8(DrawDir) % 24])) bBallBack = *Bb;
		if (bHolds && bBallBack) HeldBall(Set, DrawDir, Pose, Pos, bM29, true);
		FCanvasTileItem T = F.bRect ? TileF(F, bM29) : Tile(Pos, UV0, UV1);
		Edge29(F, bM29, PFTackle23::Flat(Pl) <= 0.05f);
		DrawHead(F, bM29, false);
		Put(T);
		// v0.22.1 number23: his own number on the drawing's shirt and shorts (one tile over the body, on its texel grid)
		if (It.Kind == 0 && F.bRect && Set.NumMap)
		{
			FVector2D NAt, NSz, NA, NB;
			if (PFNum23::Tile(Set, F, F.bFlip != bM29, NAt, NSz, NA, NB))
				if (UMaterialInstanceDynamic* NM = NumMidFor(Pl)) NumWait.Add({ NM, T.Position + NAt * SpS, NSz * SpS, NA, NB, PFNum23::Say(Pl.Setup.Number) });
		}
		DrawHead(F, bM29, true);
		if (bHolds && !bBallBack) HeldBall(Set, DrawDir, Pose, Pos, bM29, false);
		// the card in the referee's raised hand
		if (It.Kind == 2 && It.Idx == 0 && Pl.Act == EPFAct::Clip && Pl.Clip == TEXT("ref_card") && Pose == TEXT("ref_card"))
		{
			const FVector2D Hand(Feet.X + (F.bFlip ? -6.f : 6.f) * SpriteScale, Feet.Y - 74.f * SpriteScale);
			FCanvasTileItem Cd(FVector2D(FMath::RoundToFloat(Hand.X - 3 * SpriteScale), FMath::RoundToFloat(Hand.Y - 5 * SpriteScale)), GWhiteTexture, FVector2D(6, 8) * SpriteScale, CardColor);
			Put(Cd);
		}
	}
	NumFlush();
	// v0.9.8: the near side (boards, dugouts, the paddock) is nearer the camera than anyone on the pitch
	// v0.10 set pieces: the orange arrow at the ball / the throw-in's dotted line and rings, over the taker (PFSetPiece.cpp)
	DrawSetPiece(C, [&](float X, float Y, float Z) { return W2S(X, Y, Z); }, SpriteScale);
	SpriteScale = SS0; if (bStadium3D && bV) ViewStands(C, Pv, TL, Zoom, SS0, 2, CrowdV); else if (bStadium3D) Stadium3D.DrawNear(C, TL, Zoom, SpriteScale, CrowdV);
	if (bBd) DrawProps31(C);   // v0.31
	if (PFWeather19::On()) PFWeather19::Over(Wx19);   // v0.19
	if (bBd) Light29(C);
	// turf and dust (slides, keeper landings): chunky sprite-pixel flecks, grass green and earth brown, fading out
	for (const FDust& D : Dust)
	{
		const FVector2D S = ToW(D.Pos);
		const float A = FMath::Clamp(1.f - D.T / D.Life, 0.f, 1.f);
		// v0.10.3 (play test N05): the colours were linear values and drew as pale grey-white specks; now sRGB turf and earth
		FLinearColor Col = FLinearColor::FromSRGBColor(D.Kind == 0 ? FColor(58, 104, 30) : FColor(96, 70, 40));
		Col.A = D.Kind == 0 ? A : A * 0.9f;
		const float Sz = FMath::Max(2.f, FMath::RoundToFloat(SpriteScale * 1.5f));
		FCanvasTileItem T(FVector2D(FMath::RoundToFloat(S.X), FMath::RoundToFloat(S.Y)), GWhiteTexture, FVector2D(Sz, Sz), Col);
		T.BlendMode = SE_BLEND_Translucent; C->DrawItem(T);
	}
	// off-screen team-mates (ISS lesson: with a close camera you pass to people you can't see): while the pad's side has
	// the ball, a small arrow at the screen edge points at each team-mate within 40 m who is off screen
	if (Human >= 0 && !Setup.bWatchOnly && Ball.Owner >= 0 && P[Ball.Owner].Team == P[Human].Team && CursorTex)
		for (const FPFPlayer& Q : P)
		{
			if (Q.Team != P[Human].Team || Q.Index == Ball.Owner || Q.bSentOff || Q.bKeeper) continue;
			if (FVector2D::Distance(Q.Pos, P[Ball.Owner].Pos) > 40.f) continue;
			const FVector2D S = ToG(Q.Pos) - FVector2D(0, 40.f * SpriteScale); SpriteScale = SS0;
			// v0.10 bug fix: the arrows were pinned 22 px from the screen's edges, so a man below the screen got his arrow
			// under the HUD's bottom band (over the names and the radar) and one up in a top corner over the score or the
			// clock; the edges are now the HUD's (UPFFlow::DrawMatchHUD layout), scaled with the screen
			const float Uh = SH / 1080.f, M = 22.f * Uh;
			const float Bot = SH - FMath::RoundToFloat(SH * 0.09f) - M;   // the bottom band's top
			if (S.X > M && S.X < SW - M && S.Y > M && S.Y < Bot) continue;
			FVector2D E(FMath::Clamp(S.X, M, SW - M), FMath::Clamp(S.Y, M, Bot));
			const float RW = FMath::RoundToFloat(SW * 0.36f), RTop = SH - RW * 0.3f - 8.f * Uh - M;   // the radar stands up out of the band
			if (E.X > SW * 0.5f - RW * 0.5f - M && E.X < SW * 0.5f + RW * 0.5f + M) E.Y = FMath::Min(E.Y, RTop);
			if (E.Y < 120.f * Uh && (E.X < 340.f * Uh || E.X > SW - 260.f * Uh)) E.Y = 120.f * Uh;          // the score and the clock
			const FVector2D Sz(12 * SpriteScale, 12 * SpriteScale);
			FCanvasTileItem T(E - Sz * 0.5f, CursorTex->GetResource(), Sz, Q.Team == 0 ? FLinearColor(0.45f, 0.65f, 1.f, 0.85f) : FLinearColor(1.f, 0.5f, 0.35f, 0.85f));
			T.Rotation = FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(S.X - E.X, -(S.Y - E.Y))) + 180.f, 0); T.PivotPoint = FVector2D(0.5f, 0.5f);
			T.BlendMode = SE_BLEND_Translucent;
			C->DrawItem(T);
		}
	// cursor over the controlled player (bobs gently)
	if (Human >= 0 && !Setup.bWatchOnly && CursorTex && P.IsValidIndex(Human) && !P[Human].bSentOff)
	{
		const FPFPlayer& H = P[Human];
		const FVector2D Feet = ToG(H.Pos);
		const float Bob = FMath::RoundToFloat(FMath::Sin(Accum * 0.f + MatchClock * 40.f) * 2.f) * SpriteScale;
		const FVector2D Sz(16 * SpriteScale, 16 * SpriteScale);
		FCanvasTileItem T(FVector2D(FMath::RoundToFloat(Feet.X - Sz.X * 0.5f), FMath::RoundToFloat(Feet.Y - 84 * SpriteScale + Bob)), CursorTex->GetResource(), Sz,
			H.Team == 0 ? FLinearColor(0.45f, 0.65f, 1.f) : FLinearColor(1.f, 0.5f, 0.35f));
		T.BlendMode = SE_BLEND_Translucent;
		C->DrawItem(T);
	}
}
