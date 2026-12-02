#include "PFFlow.h"
#include "PFGame.h"
#include "PFWorld.h"
#include "PFCareer.h"
#include "PFPresent.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "CanvasItem.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "Components/AudioComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"

static void PFPassTests();   // v0.9.8 (RunFeelTest)
static void PFAttackTests();   // v0.10 (RunFeelTest, -pfattacktest)

// ------------------------------------------------------------------------------------------------ font
bool FPFFont::Load(const FString& Name)
{
	TSharedPtr<FJsonObject> J = PF::LoadJson(FString::Printf(TEXT("GameData/UI/font_%s.json"), *Name));
	if (!J.IsValid()) return false;
	Pixel = J->HasField(TEXT("pixel")) ? (int32)J->GetNumberField(TEXT("pixel")) : 0;   // v0.11
	bSmooth = J->HasField(TEXT("smooth")) && J->GetNumberField(TEXT("smooth")) > 0;
	Tex = PF::LoadTexture(FString::Printf(TEXT("GameData/UI/font_%s.png"), *Name), true, bSmooth);
	Line = J->GetIntegerField(TEXT("line"));
	Space = J->GetIntegerField(TEXT("space"));
	const TArray<TSharedPtr<FJsonValue>>& Sh = J->GetArrayField(TEXT("sheet"));
	Sheet = FVector2D(Sh[0]->AsNumber(), Sh[1]->AsNumber());
	for (const auto& KV : J->GetObjectField(TEXT("glyphs"))->Values)
	{
		const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
		Glyphs.Add(FCString::Atoi(*KV.Key), { (int32)A[0]->AsNumber(), (int32)A[1]->AsNumber(), (int32)A[2]->AsNumber(), (int32)A[3]->AsNumber(), (int32)A[4]->AsNumber(), (int32)A[5]->AsNumber() });
	}
	return Tex != nullptr;
}

float FPFFont::Measure(const FString& S, float Scale) const
{
	float W = 0;
	for (TCHAR Ch : S)
	{
		if (Ch == ' ') { W += Space * Scale; continue; }
		const FGlyph* G = Glyphs.Find((int32)FChar::ToUpper(Ch) == Ch ? (int32)Ch : (int32)Ch);
		if (!G) G = Glyphs.Find((int32)FChar::ToUpper(Ch));
		W += (G ? G->Adv + 1 : Space) * Scale;
	}
	return W;
}

// ------------------------------------------------------------------------------------------------ subsystem
UPFFlow* UPFFlow::Get(const UObject* Ctx)
{
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UPFFlow>() : nullptr;
}

void UPFFlow::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FontScore.Load(TEXT("score"));
	FontSquad.Load(TEXT("squad"));
	if (FontScore.Tex) Keep.Add(FontScore.Tex);
	if (FontSquad.Tex) Keep.Add(FontSquad.Tex);
	PFWorld::Clubs();
	PickBackground(TEXT("England"));
	LoadOptions();
}

void UPFFlow::PickBackground(const FString& Collection)
{
	TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/UI/backgrounds.json"));
	if (!J.IsValid()) return;
	TArray<FString> Paths;
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("items")))
	{
		const TSharedPtr<FJsonObject>& O = V->AsObject();
		const FString Col = O->GetStringField(TEXT("collection"));
		if (Collection.IsEmpty() || Col.Contains(Collection) || (Collection == TEXT("England") && (Col.Contains(TEXT("Terrace")) || Col.Contains(TEXT("Floodlit")) || Col.Contains(TEXT("Broadcast_Arcade")))))
			Paths.Add(O->GetStringField(TEXT("path")));
	}
	if (Paths.Num()) BgPath = Paths[FMath::RandRange(0, Paths.Num() - 1)];
}

void UPFFlow::Begin(UWorld* World)
{
	WorldRef = World;
	if (!MatchActor || !IsValid(MatchActor))
	{
		MatchActor = World->SpawnActor<APFMatchActor>();
	}
	const TArray<FPFClub>& C = PFWorld::Clubs();
	if (C.Num() > 1) { FriendlyHome = FMath::RandRange(0, C.Num() - 1); FriendlyAway = (FriendlyHome + 1 + FMath::RandRange(0, C.Num() - 2)) % C.Num(); }
	// command line: -pfmatch jumps straight into a friendly (autotests, captures)
	{
		// -pfhome=<slug> -pfaway=<slug> pick the friendly's clubs (captures of a club's own sprites)
		FString HS, AS;
		if (FParse::Value(FCommandLine::Get(), TEXT("pfhome="), HS)) for (int32 i = 0; i < C.Num(); ++i) if (C[i].Slug == HS) FriendlyHome = i;
		if (FParse::Value(FCommandLine::Get(), TEXT("pfaway="), AS)) for (int32 i = 0; i < C.Num(); ++i) if (C[i].Slug == AS) FriendlyAway = i;
		FParse::Value(FCommandLine::Get(), TEXT("pfstage="), FriendlyStage);   // 0 3 pm, 1 evening, 2 floodlights
	}
	FParse::Value(FCommandLine::Get(), TEXT("pfshots="), ShotsLeft);
	FParse::Value(FCommandLine::Get(), TEXT("pfshotgap="), ShotGap);
	if (FParse::Param(FCommandLine::Get(), TEXT("pfwatch"))) FriendlySide = 2;
	if (FParse::Param(FCommandLine::Get(), TEXT("pfmanage"))) { FriendlySide = 2; bManageView = true; }
	int32 TestMatches = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("pfsimtest="), TestMatches)) { RunMatchTest(TestMatches); return; }
	if (FParse::Param(FCommandLine::Get(), TEXT("pffeeltest"))) { RunFeelTest(); return; }
	if (FParse::Param(FCommandLine::Get(), TEXT("pfattacktest"))) { PFAttackTests(); QuitAt = Time + 0.5f; return; }   // v0.10: attacking runs and the cross bar
	if (FParse::Param(FCommandLine::Get(), TEXT("pfpasstest"))) { PFPassTests(); QuitAt = Time + 0.5f; return; }   // v0.9.8: only the pad passing tests
	if (FParse::Param(FCommandLine::Get(), TEXT("pfsetpiecetest"))) { PFSetPieceTests(); QuitAt = Time + 0.5f; return; }   // v0.10: the pad's set pieces (PFSetPiece.cpp)
	int32 TestSeasons = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("pfcareertest="), TestSeasons)) { RunCareerTest(TestSeasons); return; }
	FString CScreen;
	if (FParse::Value(FCommandLine::Get(), TEXT("pfcareerscreen="), CScreen))
	{
		if (UPFCareer* Car = UPFCareer::Get(this))
		{
			Car->Sim.NewCareer(7, TEXT("Test Gaffer"));
			for (int32 i = 0; i < 6; ++i) Car->Sim.PlayMatchday();
			Car->Screen = (EPFCScreen)FCString::Atoi(*CScreen);
			if (Car->Screen == EPFCScreen::Table) Car->TableDiv = Car->Sim.UserClub().Division;
			if (Car->Screen == EPFCScreen::PlayerCard) Car->SelPerson = Car->Sim.UserClub().Squad[0];
			Screen = EPFScreen::Career;
		}
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("pfmenushots"))) { MenuShot = 0; MenuShotT = 0.f; Go(EPFScreen::Title); return; }   // v0.11
	if (FParse::Param(FCommandLine::Get(), TEXT("pfmatch"))) StartFriendly();
	else Go(EPFScreen::Title);
}

// v0.9.8 pad passing test (owner: "if I tap it, it's a very short pass to the closest player ... the longer I hold it, the
// further the ball will travel to a different player"; "wherever I'm aiming is where it actually passes"; "the through
// balls are atrocious"). The stick is aimed on screen at one team-mate (exactly, or a thumb's 6-7 degrees off), A is held
// for that man's distance on the power bar; did the ball go to him? Through balls: Y aimed at the space ahead of a
// forward, held for the lead; did he run onto it in stride, onside?
// how long a player holds the button for that distance (the bar: a tap, then 12-42 m / a 5-24 m lead over 0.12-0.45 s)
static float PFPassHoldFor(float Dist) { return Dist < FPFMatch::PassMinD + 1.f ? 0.05f : FPFMatch::PassTapT + (FPFMatch::PassFullT - FPFMatch::PassTapT) * FMath::Clamp((Dist - FPFMatch::PassMinD) / (FPFMatch::PassMaxD - FPFMatch::PassMinD), 0.f, 1.f); }
static float PFThroughHoldFor(float Lead) { return Lead < 6.5f ? 0.05f : FPFMatch::PassTapT + (FPFMatch::PassFullT - FPFMatch::PassTapT) * FMath::Clamp((Lead - FPFMatch::ThroughMinLead) / (FPFMatch::ThroughMaxLead - FPFMatch::ThroughMinLead), 0.f, 1.f); }
static FVector2D PFRotScreen(FVector2D S, float Deg) { const float R = FMath::DegreesToRadians(Deg), Cc = FMath::Cos(R), Ss = FMath::Sin(R); return FVector2D(S.X * Cc - S.Y * Ss, S.X * Ss + S.Y * Cc); }
// v0.10 attacking play and the cross bar (owner: "nobody's making runs ... X should have a power bar as well")
// PFATTACK: the pad's man has the ball with his side in its defending shape and the opponents live; how the team-mates
// move in the next 3 s (wide men up, strikers split, men ahead of the ball, runs). PFCROSS: from the wing, X tapped,
// held to the middle, held full - who it picks, how high it goes, where it comes down, who wins it.
static void PFAttackTests()
{
	const TArray<FPFClub>& C = PFWorld::Clubs();
	auto NewMatch = [&C](FPFMatch& M, uint64 Seed, int32 Ci)
	{
		FPFMatchSetup S; S.Seed = Seed;
		S.Home = PFWorld::FriendlyTeam(C[(Ci * 5) % C.Num()], false, 11 + Ci); S.Away = PFWorld::FriendlyTeam(C[(Ci * 7 + 3) % C.Num()], true, 13 + Ci);
		S.Home.bHuman = true; S.HalfSeconds = 150.f; S.StadiumSlug = C[0].Stadium;
		M.Init(S);
		{ FPFPadInput In; In.bPass = true; M.Tick(1.f / 120.f, In); }
		FPFPadInput In; for (int32 f = 0; f < 60; ++f) M.Tick(1.f / 120.f, In);
		for (FPFPlayer& Q : M.P) { Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0; Q.RunT = 0; Q.BoostT = 0; Q.AtkRun = 0; Q.AtkRunCool = 0; }
	};
	auto GiveBall = [](FPFMatch& M, int32 Who, FVector2D At)
	{
		FPFPlayer& H = M.P[Who];
		H.Pos = At; H.Vel = FVector2D::ZeroVector; H.Facing = FVector2D(M.AttackSign(0), 0);
		M.Human = Who; M.Phase = EPFPhase::Play;
		M.Ball = FPFBall(); M.Ball.Owner = Who; M.Ball.Pos = FVector(H.Pos, 0.11f); M.Ball.LastTouch = Who; M.Ball.LastTeam = 0;
	};
	// ---- PFATTACK
	{
		int32 N = 0; float WideUp = 0, Split = 0, Ahead0 = 0, Ahead1 = 0, Line0 = 0, Line1 = 0; int64 Runs = 0, RunsHold = 0; int32 Kept = 0;
		static const float Starts[] = { -15.f, 0.f, 15.f };
		for (int32 s = 0; s < 3; ++s)
			for (int32 k = 0; k < 6; ++k)
			{
				FPFMatch M; NewMatch(M, 7100 + s * 10 + k, k);
				const int32 Ad = M.AttackSign(0);
				int32 Cm = -1;   // a centre mid has it (owner: "my left mid and right mid should be moving up the field as my center mids have the ball")
				for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && Q.Setup.Role == EPFRole::MID && FMath::Abs(Q.Setup.Slot.Y) < 0.5f && (Cm < 0 || (k & 1))) Cm = Q.Index;
				GiveBall(M, Cm, FVector2D(Ad * Starts[s], (k % 3 - 1) * 6.f));
				M.TestTakeShape();
				auto Snap = [&](float& Ahead, float& Line)
				{
					int32 A = 0; float L = 0; int32 Nn = 0;
					for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && !Q.bKeeper && !Q.bSentOff) { L += Q.Pos.X * Ad; Nn++; if (Q.Index != M.Ball.Owner && (Q.Pos.X - M.Ball.Pos.X) * Ad > 3.f) A++; }
					Ahead += A; Line += Nn ? L / Nn : 0.f;
				};
				TMap<int32, float> X0;
				for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && Q.Setup.Role == EPFRole::MID && FMath::Abs(Q.Setup.Slot.Y) >= 0.6f) X0.Add(Q.Index, Q.Pos.X * Ad);
				float A0 = 0, L0 = 0, A1 = 0, L1 = 0;
				Snap(A0, L0); Ahead0 += A0; Line0 += L0;
				const int64 R0 = FPFMatch::AtkDiag[10] + FPFMatch::AtkDiag[12] + FPFMatch::AtkDiag[13] + FPFMatch::AtkDiag[14] + FPFMatch::AtkDiag[17];
				// he shields it (stick idle) for 2.5 s, then holds A for 0.4 s (a forward should set off for a long pass)
				FPFPadInput In; bool bLost = false;
				for (int32 f = 0; f < 300 && !bLost; ++f) { M.Tick(1.f / 120.f, In); if (M.Ball.Owner < 0 || M.P[M.Ball.Owner].Team != 0) bLost = true; }
				const int64 R1 = FPFMatch::AtkDiag[10] + FPFMatch::AtkDiag[12] + FPFMatch::AtkDiag[13] + FPFMatch::AtkDiag[14] + FPFMatch::AtkDiag[17];
				int64 R2 = R1;
				if (!bLost)
				{
					Kept++;
					FPFPadInput Q; Q.bPass = true; Q.bPassHeld = true;
					M.Tick(1.f / 120.f, Q); Q.bPass = false;
					for (int32 f = 0; f < 40 && M.Ball.Owner == Cm; ++f) M.Tick(1.f / 120.f, Q);
					R2 = FPFMatch::AtkDiag[10] + FPFMatch::AtkDiag[12] + FPFMatch::AtkDiag[13] + FPFMatch::AtkDiag[14] + FPFMatch::AtkDiag[17];
				}
				Snap(A1, L1); Ahead1 += A1; Line1 += L1;
				float Wu = 0; for (const auto& KV : X0) Wu += M.P[KV.Key].Pos.X * Ad - KV.Value;
				WideUp += X0.Num() ? Wu / X0.Num() : 0.f;
				TArray<float> SY; for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && Q.Setup.Role == EPFRole::FWD) SY.Add(Q.Pos.Y);
				if (SY.Num() >= 2) Split += FMath::Abs(SY[0] - SY[1]);
				Runs += R1 - R0; RunsHold += R2 - R1; N++;
				UE_LOG(LogPF, Display, TEXT("PFATTACK %2d: ball at %+.0f m, %s; wide mids moved up %.1f m, strikers %.1f m apart, men ahead of the ball %d -> %d, runs %lld (+%lld with A held)"),
					N, Starts[s], bLost ? TEXT("lost it") : TEXT("kept it"), X0.Num() ? Wu / X0.Num() : 0.f, SY.Num() >= 2 ? FMath::Abs(SY[0] - SY[1]) : 0.f, int32(A0), int32(A1), R1 - R0, R2 - R1);
			}
		UE_LOG(LogPF, Display, TEXT("PFATTACK total %d cases (kept it %d): wide mids moved up %.1f m on average in 2.5 s, strikers %.1f m apart, men ahead of the ball %.1f -> %.1f, team line %+.1f -> %+.1f m, runs started %.2f a case, %.2f more with A held"),
			N, Kept, N ? WideUp / N : 0.f, N ? Split / N : 0.f, N ? Ahead0 / N : 0.f, N ? Ahead1 / N : 0.f, N ? Line0 / N : 0.f, N ? Line1 / N : 0.f, N ? float(Runs) / N : 0.f, Kept ? float(RunsHold) / Kept : 0.f);
	}
	// ---- PFCROSS
	{
		static const float Holds[] = { 0.05f, 0.22f, 0.5f };
		static const TCHAR* Names[] = { TEXT("tap"), TEXT("middle"), TEXT("full") };
		for (int32 h = 0; h < 3; ++h)
		{
			int32 N = 0, Near = 0, Mid = 0, Far = 0, None = 0, Won = 0, Heads = 0; float PeakSum = 0, LandSum = 0;
			for (int32 k = 0; k < 8; ++k)
			{
				FPFMatch M; NewMatch(M, 7300 + h * 20 + k, k);
				const int32 Ad = M.AttackSign(0);
				const float Side = (k & 1) ? 1.f : -1.f;
				int32 Wm = -1; for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && Q.Setup.Role == EPFRole::MID && FMath::Sign(Q.Setup.Slot.Y * Ad) == Side && FMath::Abs(Q.Setup.Slot.Y) >= 0.6f) Wm = Q.Index;
				if (Wm < 0) continue;
				GiveBall(M, Wm, FVector2D(Ad * (52.5f - 9.f - (k % 3) * 3.f), Side * 25.f));
				M.TestTakeShape();
				// three in the box: near post, the spot, far post; the rest of ours and theirs out of the way but their keeper
				TArray<int32> Box;
				for (FPFPlayer& Q : M.P)
				{
					if (Q.Index == Wm || Q.bKeeper) continue;
					if (Q.Team == 0 && Box.Num() < 3 && (Q.Setup.Role == EPFRole::FWD || Q.Setup.Role == EPFRole::MID)) { Box.Add(Q.Index); continue; }
					if (Q.Team == 1 && Q.Setup.Role == EPFRole::DEF && k >= 4) { Q.Pos = FVector2D(Ad * (52.5f - 7.f), (Q.Setup.Slot.Y) * 10.f); Q.Vel = FVector2D::ZeroVector; continue; }   // half the cases: their back four in the box
					if (Q.Team == 1 && Q.Setup.Role == EPFRole::DEF && FMath::Abs(Q.Setup.Slot.Y) > 0.6f) { Q.Pos = FVector2D(Ad * 51.5f, FMath::Sign(Q.Setup.Slot.Y) * 31.f); Q.Vel = FVector2D::ZeroVector; continue; }   // else two on the goal line out wide (an onside line, out of the way)
					Q.bSentOff = true; Q.Pos = FVector2D(0, 90);
				}
				if (Box.Num() < 3) continue;
				const FVector2D Spots[3] = { FVector2D(Ad * 47.5f, Side * 2.f), FVector2D(Ad * 41.5f, 0.f), FVector2D(Ad * 46.5f, -Side * 6.7f) };
				for (int32 i = 0; i < 3; ++i) { FPFPlayer& Q = M.P[Box[i]]; Q.Pos = Spots[i]; Q.Vel = FVector2D::ZeroVector; Q.bSettled = true; }
				FPFPadInput Q; Q.bLob = true; Q.bLobHeld = true;
				M.Tick(1.f / 120.f, Q); Q.bLob = false;
				float T = 1.f / 120.f;
				while (T < Holds[h] && M.Ball.Owner == Wm) { M.Tick(1.f / 120.f, Q); T += 1.f / 120.f; }
				Q.bLobHeld = false;
				for (int32 f = 0; f < 4 && M.Ball.Owner == Wm; ++f) M.Tick(1.f / 120.f, Q);
				if (M.Ball.Owner == Wm) continue;
				N++;
				const int32 Pick = M.P[Wm].KickTarget;
				if (Pick == Box[0]) Near++; else if (Pick == Box[1]) Mid++; else if (Pick == Box[2]) Far++; else None++;
				const FVector2D K0(M.Ball.Pos.X, M.Ball.Pos.Y);
				float Peak = 0, Land = 0; bool bLanded = false; FPFPadInput Idle;
				for (int32 f = 0; f < 480; ++f)
				{
					M.Tick(1.f / 120.f, Idle);
					Peak = FMath::Max(Peak, (float)M.Ball.Pos.Z);
					if (!bLanded && M.Ball.Vel.Z < 0.f && M.Ball.Pos.Z < 1.8f) { bLanded = true; Land = FVector2D::Distance(K0, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)); }
					if (M.Ball.LastTouch != Wm) break;
				}
				if (!bLanded) Land = FVector2D::Distance(K0, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y));   // touched before it dropped to head height
				PeakSum += Peak; LandSum += Land;
				const int32 Lt = M.Ball.LastTouch;
				if (M.P.IsValidIndex(Lt) && M.P[Lt].Team == 0 && Lt != Wm) { Won++; if (M.Ball.LastKind == int32(EPFKick::Header)) Heads++; }
				UE_LOG(LogPF, Display, TEXT("PFCROSS %s %d: picked %s, peak %.1f m, came down to head height %.1f m out, won by %s (kind %d)"), Names[h], k,
					Pick == Box[0] ? TEXT("near post") : Pick == Box[1] ? TEXT("the spot") : Pick == Box[2] ? TEXT("far post") : TEXT("nobody"), Peak, Land,
					!M.P.IsValidIndex(Lt) || Lt == Wm ? TEXT("nobody") : M.P[Lt].Team == 0 ? TEXT("us") : M.P[Lt].bKeeper ? TEXT("their keeper") : TEXT("them"), M.Ball.LastKind);
			}
			UE_LOG(LogPF, Display, TEXT("PFCROSS %s total %d crosses: near post %d, the spot %d, far post %d, nobody %d; peak %.1f m, head height reached %.1f m from the crosser; won by us %d (headers %d)"),
				Names[h], N, Near, Mid, Far, None, N ? PeakSum / N : 0.f, N ? LandSum / N : 0.f, Won, Heads);
		}
	}
}

static void PFPassTests()
{
	const TArray<FPFClub>& C = PFWorld::Clubs();
	auto NewMatch = [&C](FPFMatch& M, uint64 Seed, int32 Ci)
	{
		FPFMatchSetup S; S.Seed = Seed;
		S.Home = PFWorld::FriendlyTeam(C[(Ci * 5) % C.Num()], false, 11 + Ci); S.Away = PFWorld::FriendlyTeam(C[(Ci * 7 + 3) % C.Num()], true, 13 + Ci);
		S.Home.bHuman = true; S.HalfSeconds = 150.f; S.StadiumSlug = C[0].Stadium;
		M.Init(S);
		{ FPFPadInput In; In.bPass = true; M.Tick(1.f / 120.f, In); }
		FPFPadInput In; for (int32 f = 0; f < 60; ++f) M.Tick(1.f / 120.f, In);
		for (FPFPlayer& Q : M.P) { Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0; Q.RunT = 0; Q.BoostT = 0; }
	};
	auto GiveBall = [](FPFMatch& M, int32 Who)
	{
		FPFPlayer& H = M.P[Who];
		H.Vel = FVector2D::ZeroVector; H.Facing = FVector2D(M.AttackSign(0), 0);
		M.Human = Who; M.Phase = EPFPhase::Play;
		M.Ball = FPFBall(); M.Ball.Owner = Who; M.Ball.Pos = FVector(H.Pos, 0.11f); M.Ball.LastTouch = Who; M.Ball.LastTeam = 0;
	};
	// press, hold for Hold seconds with the stick on Stick, release; returns the receiver the passer picked (-2: no kick)
	auto PressHold = [](FPFMatch& M, bool bThrough, FVector2D Stick, float Hold)
	{
		const int32 From = M.Human;
		FPFPadInput Q; Q.Move = Stick;
		if (bThrough) { Q.bThrough = true; Q.bThroughHeld = true; } else { Q.bPass = true; Q.bPassHeld = true; }
		M.Tick(1.f / 120.f, Q); Q.bPass = Q.bThrough = false;
		float T = 1.f / 120.f;
		while (T < Hold && M.Ball.Owner == From) { M.Tick(1.f / 120.f, Q); T += 1.f / 120.f; }
		Q.bPassHeld = Q.bThroughHeld = false;
		for (int32 f = 0; f < 3 && M.Ball.Owner == From; ++f) M.Tick(1.f / 120.f, Q);
		return M.Ball.Owner == From ? -2 : M.P[From].KickTarget;
	};
	// ---- A: aim, nobody in the way (8 team-mates round the passer, opponents off), the stick on each, 0 / +7 / -7 degrees
	{
		static const FVector2D Lay[] = { {10, 0}, {24, 3}, {12, 12}, {2, 10}, {16, -14}, {30, -6}, {-8, -8}, {6, -22} };
		int32 N = 0, Picked = 0, Got = 0, PickedJ = 0, NJ = 0, Space = 0;
		for (int32 Yp = 0; Yp < 3; ++Yp)
			for (int32 t = 0; t < 8; ++t)
				for (int32 j = 0; j < 3; ++j)
				{
					FPFMatch M; NewMatch(M, 4100 + Yp * 100 + t * 10 + j, t);
					const int32 Ad = M.AttackSign(0);
					int32 Pa = -1; TArray<int32> Mates;
					for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && !Q.bKeeper && Pa < 0 && Q.Setup.Role == EPFRole::MID) Pa = Q.Index;
					for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && !Q.bKeeper && Q.Index != Pa) Mates.Add(Q.Index);
					{ int32 Kept = 0; for (FPFPlayer& Q : M.P) if (Q.Team == 1) { if (Q.bKeeper || (Q.Setup.Role == EPFRole::DEF && Kept++ == 0)) { Q.Pos = FVector2D(Ad * (Q.bKeeper ? 51.f : 46.f), Q.bKeeper ? 0.f : 31.f); Q.Vel = FVector2D::ZeroVector; } else { Q.bSentOff = true; Q.Pos = FVector2D(0, -80); } } }   // their keeper and one defender deep (a real offside line)
					const FVector2D From(Ad * -12.f, (Yp - 1) * 14.f);
					M.P[Pa].Pos = From;
					for (int32 i = 0; i < Mates.Num(); ++i)
					{
						FPFPlayer& Q = M.P[Mates[i]];
						if (i < 8) { Q.Pos = From + FVector2D(Ad * Lay[i].X, Lay[i].Y * Ad); Q.Vel = FVector2D::ZeroVector; Q.bSettled = true; }
						else { Q.bSentOff = true; Q.Pos = FVector2D(0, 80); }
					}
					GiveBall(M, Pa);
					const int32 Tg = Mates[t];
					const float Jit = j == 0 ? 0.f : j == 1 ? 7.f : -7.f;
					const FVector2D Stick = PFRotScreen(M.StickFor(M.P[Tg].Pos - From), Jit);
					const float Hold = PFPassHoldFor(FVector2D::Distance(M.P[Tg].Pos, From));
					const int32 R = PressHold(M, false, Stick, Hold);
					float T = 0; while (T < 4.f && M.Ball.Owner < 0 && M.Phase == EPFPhase::Play) { M.Tick(1.f / 120.f, FPFPadInput()); T += 1.f / 120.f; }
					++N; Picked += R == Tg; Got += M.Ball.Owner == Tg; Space += R == -1;
					if (j) { ++NJ; PickedJ += R == Tg; }
					if (R != Tg) UE_LOG(LogPF, Display, TEXT("PFPASS A miss: aimed at mate %d (%.0f m, %+.0f deg thumb, hold %.2f s) -> picked %d, ball with %d"), t, FVector2D::Distance(M.P[Tg].Pos, From), Jit, Hold, R, M.Ball.Owner);
				}
		UE_LOG(LogPF, Display, TEXT("PFPASS A (open, aimed) %d passes: picked the aimed man %d (%.0f%%; %d / %d with the thumb 7 deg off), he got it %d (%.0f%%), into space %d"),
			N, Picked, 100.f * Picked / FMath::Max(1, N), PickedJ, NJ, Got, 100.f * Got / FMath::Max(1, N), Space);
	}
	// ---- B: a full side in shape against a full side; aim at each team-mate 6-40 m away (thumb 0 / +-6 deg), hold for his distance
	{
		int32 N = 0, Picked = 0, Got = 0, Lost = 0, Bn[3] = { 0, 0, 0 }, Bp[3] = { 0, 0, 0 };
		for (int32 k = 0; k < 12; ++k)
			for (int32 t = 0; t < 10; ++t)
			{
				FPFMatch M; NewMatch(M, 5200 + k, k);
				const int32 Ad = M.AttackSign(0);
				int32 Pa = -1;
				for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && Q.Setup.Role == EPFRole::MID && (Pa < 0 || FMath::Abs(Q.Setup.Slot.Y) < FMath::Abs(M.P[Pa].Setup.Slot.Y))) Pa = Q.Index;
				M.P[Pa].Pos = FVector2D(Ad * (-20.f + (k % 4) * 10.f), ((k / 4) % 3 - 1) * 12.f);
				GiveBall(M, Pa);
				M.TestTakeShape();
				TArray<int32> Mates;
				for (const FPFPlayer& Q : M.P) { const float D = FVector2D::Distance(Q.Pos, M.P[Pa].Pos); if (Q.Team == 0 && !Q.bKeeper && Q.Index != Pa && D > 6.f && D < 40.f) Mates.Add(Q.Index); }
				if (t >= Mates.Num()) break;
				const int32 Tg = Mates[t];
				const FVector2D From = M.P[Pa].Pos;
				const float Jit = ((k + t) % 3 == 0) ? 0.f : ((k + t) % 3 == 1) ? 6.f : -6.f;
				const float D = FVector2D::Distance(M.P[Tg].Pos, From);
				const FVector2D Stick = PFRotScreen(M.StickFor(M.P[Tg].Pos - From), Jit);
				const int32 R = PressHold(M, false, Stick, PFPassHoldFor(D));
				float T = 0; while (T < 4.f && M.Ball.Owner < 0 && M.Phase == EPFPhase::Play) { M.Tick(1.f / 120.f, FPFPadInput()); T += 1.f / 120.f; }
				const int32 Band = D < 15.f ? 0 : D < 27.f ? 1 : 2;
				++N; ++Bn[Band]; Picked += R == Tg; Bp[Band] += R == Tg; Got += M.Ball.Owner == Tg; Lost += M.Ball.Owner >= 0 && M.P[M.Ball.Owner].Team != 0;
				if (R != Tg) { UE_LOG(LogPF, Display, TEXT("PFPASS B miss: aimed at %d (%.0f m, %+.0f deg) -> picked %d (%.0f m), ball with %d"), Tg, D, Jit, R, R >= 0 ? (float)FVector2D::Distance(M.P[R].Pos, From) : -1.f, M.Ball.Owner); }
				else if (M.Ball.Owner != Tg) UE_LOG(LogPF, Display, TEXT("PFPASS B picked but not got: %d (%.0f m, %+.0f deg), ball with %d (team %d) after %.2f s, ball %.1f m from him"), Tg, D, Jit, M.Ball.Owner, M.Ball.Owner >= 0 ? M.P[M.Ball.Owner].Team : -1, T, (float)FVector2D::Distance(M.P[Tg].Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)));
			}
		UE_LOG(LogPF, Display, TEXT("PFPASS B (in shape, aimed) %d passes: picked the aimed man %d (%.0f%%: under 15 m %d/%d, 15-27 m %d/%d, 27-40 m %d/%d), he got it %d (%.0f%%), lost to the opponents %d"),
			N, Picked, 100.f * Picked / FMath::Max(1, N), Bp[0], Bn[0], Bp[1], Bn[1], Bp[2], Bn[2], Got, 100.f * Got / FMath::Max(1, N), Lost);
	}
	// ---- C: tap vs hold along one line: two team-mates on the stick's line at 9 m and 26 m; a tap should find the near
	// one, a long hold the far one
	{
		int32 TapNear = 0, HoldFar = 0, N = 0;
		for (int32 k = 0; k < 12; ++k)
		{
			for (int32 Mode = 0; Mode < 2; ++Mode)
			{
				FPFMatch M; NewMatch(M, 6100 + k, k);
				const int32 Ad = M.AttackSign(0);
				int32 Pa = -1; TArray<int32> Mates;
				for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && !Q.bKeeper) { if (Pa < 0) Pa = Q.Index; else Mates.Add(Q.Index); }
				{ int32 Kept = 0; for (FPFPlayer& Q : M.P) if (Q.Team == 1) { if (Q.bKeeper || (Q.Setup.Role == EPFRole::DEF && Kept++ == 0)) { Q.Pos = FVector2D(Ad * (Q.bKeeper ? 51.f : 46.f), Q.bKeeper ? 0.f : 31.f); Q.Vel = FVector2D::ZeroVector; } else { Q.bSentOff = true; Q.Pos = FVector2D(0, -80); } } }   // their keeper and one defender deep (a real offside line)
				const FVector2D From(Ad * -10.f, (k % 3 - 1) * 10.f);
				const float Ang = FMath::DegreesToRadians(-50.f + k * 9.f);
				const FVector2D Line = FVector2D(FMath::Cos(Ang) * Ad, FMath::Sin(Ang));
				M.P[Pa].Pos = From;
				for (int32 i = 0; i < Mates.Num(); ++i) { FPFPlayer& Q = M.P[Mates[i]]; if (i < 2) { Q.Pos = From + Line * (i == 0 ? 9.f : 26.f) + FVector2D(0, i == 0 ? 0.8f : -1.2f); Q.bSettled = true; } else { Q.bSentOff = true; Q.Pos = FVector2D(0, 80); } }
				GiveBall(M, Pa);
				const int32 R = PressHold(M, false, M.StickFor(Line), Mode == 0 ? 0.03f : PFPassHoldFor(26.f));
				if (Mode == 0) TapNear += R == Mates[0]; else HoldFar += R == Mates[1];
			}
			++N;
		}
		UE_LOG(LogPF, Display, TEXT("PFPASS C (two men on one line, 9 m and 26 m) %d lines: a tap found the near man %d, a long hold the far man %d"), N, TapNear, HoldFar);
	}
	// ---- D: through balls with the pad: a full side in shape against a full side; Y aimed at the space 6 or 12 m ahead of
	// a forward (thumb 0 / +-5 deg), held for that lead. Did he run onto it in stride, onside?
	{
		int32 N = 0, Picked = 0, Got = 0, Mate = 0, Off = 0, ByDef = 0, ByKeeper = 0, Out = 0, Dead = 0, Stride = 0, Carried = 0;
		float SpdSum = 0, TSum = 0, LeadSum = 0;
		for (int32 k = 0; k < 36; ++k)
		{
			FPFMatch M; NewMatch(M, 7300 + k, k);
			const int32 Ad = M.AttackSign(0);
			int32 Pa = -1;
			for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && Q.Setup.Role == EPFRole::MID && (Pa < 0 || FMath::Abs(Q.Setup.Slot.Y) < FMath::Abs(M.P[Pa].Setup.Slot.Y))) Pa = Q.Index;
			M.P[Pa].Pos = FVector2D(Ad * (-8.f + (k % 3) * 7.f), ((k / 3) % 3 - 1) * 10.f);
			GiveBall(M, Pa);
			M.TestTakeShape();
			FPFPadInput Idle; for (int32 f = 0; f < 20; ++f) M.Tick(1.f / 120.f, Idle);
			if (M.Ball.Owner != Pa || M.Phase != EPFPhase::Play) continue;
			TArray<int32> Fw;
			for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && !Q.bKeeper && Q.Index != Pa && (Q.Pos.X - M.P[Pa].Pos.X) * Ad > 6.f && Q.Setup.Role != EPFRole::DEF) Fw.Add(Q.Index);
			if (!Fw.Num()) continue;
			const int32 Tg = Fw[k % Fw.Num()];
			const float Lead = (k / 9) % 2 ? 12.f : 6.f;
			const FVector2D From = M.P[Pa].Pos, RFrom = M.P[Tg].Pos;
			const FVector2D Space = RFrom + FVector2D(Ad * Lead, -FMath::Sign(RFrom.Y) * FMath::Min(FMath::Abs(RFrom.Y) * 0.15f, 3.f));
			const float Jit = (k % 3 == 0) ? 0.f : (k % 3 == 1) ? 5.f : -5.f;
			const int32 R = PressHold(M, true, PFRotScreen(M.StickFor(Space - From), Jit), PFThroughHoldFor(Lead));
			if (R == -2) continue;
			++N; Picked += R == Tg;
			const int32 Run = R >= 0 ? R : Tg;
			const FVector2D BallDir0 = FVector2D(M.Ball.Vel.X, M.Ball.Vel.Y).GetSafeNormal();
			const float BallV0 = FVector2D(M.Ball.Vel.X, M.Ball.Vel.Y).Size();
			const float Margin0 = M.DbgThroughMargin;
			const float RunTop = M.P[Run].A.MaxSpeed * M.P[Run].A.SprintMul;
			float T = 0;
			while (T < 6.f && M.Ball.Owner < 0 && M.Phase == EPFPhase::Play) { M.Tick(1.f / 120.f, FPFPadInput()); T += 1.f / 120.f; }
			const TCHAR* What = TEXT("dead");
			if (M.Ball.Owner >= 0 && M.P[M.Ball.Owner].Team == 0)
			{
				const FPFPlayer& O = M.P[M.Ball.Owner];
				const float Sp = O.Vel.Size(); const FVector2D Dir0 = O.Vel.GetSafeNormal();
				if (M.Ball.Owner == Run) ++Got; else ++Mate;
				SpdSum += Sp / RunTop; TSum += T; LeadSum += FVector2D::Distance(RFrom, O.Pos);
				const bool bStride = Sp > 0.7f * RunTop && FVector2D::DotProduct(Dir0, BallDir0) > 0.2f;   // at speed, running on with the ball (a diagonal run onto it counts, checking back does not)
				Stride += bStride;
				// his first touch carries him on (the stick left alone)
				const FVector2D P0 = O.Pos; const int32 Who = M.Ball.Owner;
				for (int32 f = 0; f < 48 && M.Ball.Owner == Who; ++f) M.Tick(1.f / 120.f, FPFPadInput());
				Carried += M.Ball.Owner == Who && (M.P[Who].Pos - P0).Size() > 2.f;
				What = Who == Run ? (bStride ? TEXT("runner, in stride") : TEXT("runner, checked")) : TEXT("team-mate");
				UE_LOG(LogPF, Display, TEXT("PFTHRU2 %2d: aimed %.0f m ahead of %d (%+.0f deg) -> picked %d, %s after %.2f s at %.1f m/s (%.0f%% of his sprint, %.0f deg off the ball's line), %.1f m from where he started; ball launched %.1f m/s"),
					k, Lead, Tg, Jit, R, What, T, Sp, 100.f * Sp / RunTop, FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((float)FVector2D::DotProduct(Dir0, BallDir0), -1.f, 1.f))), (float)FVector2D::Distance(RFrom, P0), BallV0);
				continue;
			}
			else if (M.Ball.Owner >= 0) { if (M.P[M.Ball.Owner].bKeeper) { ++ByKeeper; What = TEXT("keeper"); } else { ++ByDef; What = TEXT("defender"); } }
			else if (M.Banner == TEXT("OFFSIDE")) { ++Off; What = TEXT("offside"); }
			else if (M.Phase != EPFPhase::Play) { ++Out; What = TEXT("out of play"); }
			else ++Dead;
			UE_LOG(LogPF, Display, TEXT("PFTHRU2 %2d: aimed %.0f m ahead of %d (%+.0f deg) -> picked %d, %s after %.2f s (ball launched %.1f m/s, now %.1f, travelled %.1f m; runner %.1f m from it; predicted margin %.2f)"), k, Lead, Tg, Jit, R, What, T,
				BallV0, FVector2D(M.Ball.Vel.X, M.Ball.Vel.Y).Size(), (float)FVector2D::Distance(From, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)), (float)FVector2D::Distance(M.P[Run].Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)), Margin0);
		}
		const int32 Dn = Got + Mate;
		UE_LOG(LogPF, Display, TEXT("PFTHRU2 total %d pad through balls: picked the aimed runner %d (%.0f%%), runner got it %d (%.0f%%), a team-mate %d, defender %d, keeper %d, offside %d, out %d, dead %d; of those received: in stride %d, first touch carried him on %d, at %.0f%% of sprint on average, after %.2f s, %.1f m from his start"),
			N, Picked, 100.f * Picked / FMath::Max(1, N), Got, 100.f * Got / FMath::Max(1, N), Mate, ByDef, ByKeeper, Off, Out, Dead, Stride, Carried, Dn ? 100.f * SpdSum / Dn : 0.f, Dn ? TSum / Dn : 0.f, Dn ? LeadSum / Dn : 0.f);
	}
	// ---- E: the goal kick routine (owner: "the keeper steps back about four steps, then runs up and kicks when the button
	// is pressed"): the ball goes out off an opponent over our goal line; the keeper's steps and when it is struck. Pad
	// (B held and let go, or A tapped for a short one) and AI.
	for (int32 Mode = 0; Mode < 3; ++Mode)
	{
		FPFMatch M; NewMatch(M, 8100 + Mode, Mode);
		if (Mode == 2) M.Setup.Home.bHuman = false;
		const int32 Ad = M.AttackSign(0);
		int32 Opp = -1; for (const FPFPlayer& Q : M.P) if (Q.Team == 1 && !Q.bKeeper) { Opp = Q.Index; break; }
		M.Phase = EPFPhase::Play;
		M.Ball = FPFBall(); M.Ball.Pos = FVector(-Ad * 51.5f, 12.f, 0.11f); M.Ball.Vel = FVector(-Ad * 6.f, 0.f, 0.f); M.Ball.LastTouch = Opp; M.Ball.LastTeam = 1;
		float T = 0, MaxBack = 0, KickAt = -1; FVector2D Start(0, 0); int32 Kp = -1; bool bSeen = false; float Launch = 0;
		bool bPressed = false;
		while (T < 8.f)
		{
			FPFPadInput Q;
			if (M.Phase == EPFPhase::Restart && !bSeen) { bSeen = true; for (const FPFPlayer& K : M.P) if (K.Team == 0 && K.bKeeper) { Kp = K.Index; Start = K.Pos; } T = 0; }
			// v0.10 bug pass: since the set-piece bar (PFSetPiece.cpp) X only lowers the kick; the long goal kick is B held and
			// let go (here 0.45 s: about half a bar), which starts the run-up - X never struck it, so this case read -1.00 s
			if (bSeen && Mode < 2 && !bPressed && T > 0.3f) { bPressed = true; if (Mode == 0) { Q.bShootPressed = true; Q.bShootHeld = true; } else Q.bPass = true; }
			if (bSeen && Mode == 0 && bPressed && T < 0.75f) Q.bShootHeld = true;
			M.Tick(1.f / 120.f, Q); T += 1.f / 120.f;
			if (bSeen && Kp >= 0) MaxBack = FMath::Max(MaxBack, (float)FVector2D::Distance(M.P[Kp].Pos, Start));
			if (bSeen && KickAt < 0 && M.Ball.Owner < 0 && M.Phase == EPFPhase::Play && FVector2D(M.Ball.Vel.X, M.Ball.Vel.Y).Size() > 3.f) { KickAt = T; Launch = M.Ball.Vel.Size(); break; }
		}
		UE_LOG(LogPF, Display, TEXT("PFGK %s: goal kick seen %d, keeper stepped back up to %.1f m, ball struck %.2f s after the restart at %.1f m/s (kind %d)"),
			Mode == 0 ? TEXT("pad B ") : Mode == 1 ? TEXT("pad A ") : TEXT("AI    "), bSeen ? 1 : 0, MaxBack, KickAt, Launch, M.Ball.LastKind);
	}
}

void UPFFlow::RunFeelTest()
{
	// headless: the human player in a friendly, stick scripted. Measures how fast the controls answer, for a slow and a fast player.
	FPFMatch::GameSpeed = FPFMatch::NormalSpeed;   // v0.10: tests run at the default pace
	const TArray<FPFClub>& C = PFWorld::Clubs();
	for (int32 Variant = 0; Variant < 4; ++Variant)
	{
		FPFMatch M;
		FPFMatchSetup S; S.Seed = 77;
		S.Home = PFWorld::FriendlyTeam(C[0], false, 11); S.Away = PFWorld::FriendlyTeam(C[1], true, 13);
		S.Home.bHuman = true; S.HalfSeconds = 150.f; S.StadiumSlug = C[0].Stadium;
		M.Init(S);
		auto Run = [&M](float Secs, FVector2D Stick, bool bSprint) { FPFPadInput In; In.Move = Stick; In.bSprint = bSprint; for (int32 f = 0; f < int32(Secs * 120); ++f) M.Tick(1.f / 120.f, In); };
		// get into open play
		{ FPFPadInput In; In.bPass = true; M.Tick(1.f / 120.f, In); }
		Run(0.5f, FVector2D::ZeroVector, false);
		FPFPlayer& H = M.P[M.Human];
		H.Setup.Stats.Pace = H.Setup.Stats.Accel = H.Setup.Stats.Agility = Variant < 2 ? 30 : 90;
		H.A = PFAbility(H.Setup.Stats, false);
		H.Pos = FVector2D(0, 20); H.Vel = FVector2D::ZeroVector;
		for (FPFPlayer& O : M.P) if (O.Index != M.Human) O.bSentOff = true;   // an empty pitch: nothing but the controls
		const bool bBall = (Variant % 2) == 1;
		if (bBall) { M.Ball.Owner = M.Human; M.Ball.Pos = FVector(H.Pos, 0.11f); } else { M.Ball.Owner = -1; M.Ball.Pos = FVector(0, -30, 0.11f); M.Ball.Vel = FVector::ZeroVector; }
		const FVector2D R(1, 0), L(-1, 0);
		// time to top speed from a standstill
		float T = 0; FPFPadInput In; In.Move = R;
		while (T < 3.f) { M.Tick(1.f / 120.f, In); T += 1.f / 120.f; if (H.Vel.Size() > H.A.MaxSpeed * (bBall ? 0.76f : 0.95f)) break; }
		const float TTop = T;
		Run(0.6f, R, false);
		// reversal: time until moving the other way, time until facing it, speed after 0.1 s
		const FVector2D Before = H.Vel.GetSafeNormal();
		T = 0; float TMove = -1, TFace = -1; In.Move = L; float Sp100 = 0;
		while (T < 1.f)
		{
			M.Tick(1.f / 120.f, In); T += 1.f / 120.f;
			if (TMove < 0 && FVector2D::DotProduct(H.Vel.GetSafeNormal(), Before) < -0.9f) TMove = T;
			if (TFace < 0 && FVector2D::DotProduct(H.Facing, Before) < -0.9f) TFace = T;
			if (FMath::IsNearlyEqual(T, 0.1f, 0.005f)) Sp100 = H.Vel.Size();
		}
		// stop
		T = 0; In.Move = FVector2D::ZeroVector; const int32 HumanBefore = M.Human;
		while (T < 1.f && H.Vel.Size() > 0.2f) { M.Tick(1.f / 120.f, In); T += 1.f / 120.f; }
		if (M.Human != HumanBefore) UE_LOG(LogPF, Display, TEXT("PFFEEL control switched during the stop test (%d -> %d)"), HumanBefore, M.Human);
		UE_LOG(LogPF, Display, TEXT("PFFEEL %s player%s: top speed %.1f m/s reached in %.2f s; reverse: moving back in %.3f s, facing back in %.3f s, %.1f m/s after 0.1 s; stop in %.2f s"),
			Variant < 2 ? TEXT("slow") : TEXT("fast"), bBall ? TEXT(" dribbling") : TEXT(""), H.A.MaxSpeed, TTop, TMove, TFace, Sp100, T);
	}
	// passing at a high frame rate (300 fps: most frames run no 120 Hz step) and how far the dribble runs from the boots
	for (int32 Trial = 0; Trial < 2; ++Trial)
	{
		FPFMatch M;
		FPFMatchSetup S; S.Seed = 91 + Trial;
		S.Home = PFWorld::FriendlyTeam(C[0], false, 11); S.Away = PFWorld::FriendlyTeam(C[1], true, 13);
		S.Home.bHuman = true; S.HalfSeconds = 150.f; S.StadiumSlug = C[0].Stadium;
		M.Init(S);
		{ FPFPadInput In; In.bPass = true; M.Tick(1.f / 120.f, In); }
		FPFPadInput In; for (int32 f = 0; f < 60; ++f) M.Tick(1.f / 120.f, In);
		for (FPFPlayer& O : M.P) if (O.Team == 1) O.bSentOff = true;
		FPFPlayer& H = M.P[M.Human];
		H.Pos = FVector2D(-10, 0); H.Vel = FVector2D::ZeroVector; H.Act = EPFAct::None;
		M.Phase = EPFPhase::Play;   // v0.9.4: some seeds had the kick-off go out (a restart): the dribble was never measured
		M.Ball.Owner = M.Human; M.Ball.Pos = FVector(H.Pos, 0.11f); M.Ball.Vel = FVector::ZeroVector;
		In.Move = FVector2D(1, 0); In.bSprint = Trial == 1;
		float MaxAhead = 0;
		for (int32 f = 0; f < 300; ++f) { M.Tick(1.f / 300.f, In); if (M.Ball.Owner == M.Human) MaxAhead = FMath::Max(MaxAhead, (float)FVector2D::Distance(H.Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y))); }
		int32 Presses = 0, Passed = 0; float LatSum = 0, LatMax = 0;
		for (int32 k = 0; k < 20; ++k)
		{
			// give the ball back, run a few frames, press on one frame only
			FPFPlayer& Hk = M.P[M.Human];
			Hk.Act = EPFAct::None; M.Ball.Owner = M.Human; M.Ball.Pos = FVector(Hk.Pos, 0.11f); M.Ball.Vel = FVector::ZeroVector;
			FPFPadInput Q; Q.Move = FVector2D(1, 0);
			for (int32 f = 0; f < 7 + k; ++f) M.Tick(1.f / 300.f, Q);
			const int32 Who = M.Human;
			Q.bPass = true; M.Tick(1.f / 300.f, Q); Q.bPass = false; ++Presses;
			float T = 1.f / 300.f;
			while (T < 0.5f && M.Ball.Owner == Who) { M.Tick(1.f / 300.f, Q); T += 1.f / 300.f; }
			if (M.Ball.Owner != Who) { ++Passed; LatSum += T; LatMax = FMath::Max(LatMax, T); }
			for (int32 f = 0; f < 150; ++f) M.Tick(1.f / 300.f, Q);
		}
		UE_LOG(LogPF, Display, TEXT("PFFEEL pass at 300 fps: %d / %d presses passed, ball away in %.3f s on average (worst %.3f s); dribble%s: ball at most %.2f m from the player"),
			Passed, Presses, Passed ? LatSum / Passed : -1.f, LatMax, Trial == 1 ? TEXT(" sprinting") : TEXT(""), MaxAhead);
	}
	// v0.9.3 aim test (owner: "if I aim far left the ball should go far left ... near post, near post"): shots from three
	// spots at the near post, the centre and the far post, on an empty goal; where they cross the line
	for (int32 Spot = 0; Spot < 3; ++Spot)
		for (int32 Tg = 0; Tg < 3; ++Tg)
		{
			FPFMatch M;
			FPFMatchSetup S; S.Seed = 300 + Spot * 3 + Tg;
			S.Home = PFWorld::FriendlyTeam(C[0], false, 11); S.Away = PFWorld::FriendlyTeam(C[1], true, 13);
			S.Home.bHuman = true; S.HalfSeconds = 150.f; S.StadiumSlug = C[0].Stadium;
			M.Init(S);
			{ FPFPadInput In; In.bPass = true; M.Tick(1.f / 120.f, In); }
			FPFPadInput In; for (int32 f = 0; f < 60; ++f) M.Tick(1.f / 120.f, In);
			for (FPFPlayer& O : M.P) if (O.Index != M.Human) { O.bSentOff = true; O.Act = EPFAct::None; O.PendingKick = EPFKick::None; O.Pos = FVector2D(0, -60); }
			FPFPlayer& H = M.P[M.Human];
			H.Setup.Stats.Shooting = 75; H.A = PFAbility(H.Setup.Stats, false);
			const FVector2D G = M.AttackGoal(H.Team);
			const float Sg = G.X > 0 ? 1.f : -1.f;
			H.Pos = FVector2D(G.X - Sg * 18.f, (Spot - 1) * 10.f); H.Vel = FVector2D::ZeroVector; H.Act = EPFAct::None; H.Facing = FVector2D(Sg, 0);
			M.Ball.Owner = M.Human; M.Ball.Pos = FVector(H.Pos, 0.11f); M.Ball.Vel = FVector::ZeroVector;
			M.Phase = EPFPhase::Play;   // some seeds put the earlier kick-off out of play (a throw-in)
			const float Side = H.Pos.Y > 0 ? 1.f : H.Pos.Y < 0 ? -1.f : 1.f;
			const FVector2D Target(G.X, Tg == 1 ? 0.f : (Tg == 0 ? Side : -Side) * 3.0f);   // Tg 0 near post, 1 centre, 2 far post
			FPFPadInput Q; Q.Move = M.StickFor(Target - H.Pos);
			Q.bShootPressed = true; Q.bShootHeld = true; M.Tick(1.f / 120.f, Q); Q.bShootPressed = false;
			for (int32 f = 0; f < 24; ++f) M.Tick(1.f / 120.f, Q);
			Q.bShootHeld = false; Q.bShootReleased = true; M.Tick(1.f / 120.f, Q); Q.bShootReleased = false; Q.Move = FVector2D::ZeroVector;
			float T = 0; while (T < 3.f && FMath::Abs(M.Ball.Pos.X) < FMath::Abs(G.X)) { M.Tick(1.f / 120.f, Q); T += 1.f / 120.f; }
			UE_LOG(LogPF, Display, TEXT("PFAIM from y %+.0f aiming y %+.1f: crossed the line at y %+.2f (z %.1f) after %.2f s; shots %d, last kick %d, owner %d, phase %d, stick %.2f %.2f"), H.Pos.Y, Target.Y, M.Ball.Pos.Y, M.Ball.Pos.Z, T, M.Shots[0] + M.Shots[1], M.Ball.LastKind, M.Ball.Owner, int32(M.Phase), M.StickFor(Target - H.Pos).X, M.StickFor(Target - H.Pos).Y);
		}
	// v0.9.6 placement test (owner: "everything goes near post ... far post or near post ... bad shot right at the goalie
	// ... good: left or right, the goalie saves it or misses it ... amazing: in the goal"): 54 shots against a real keeper
	// from the left, centre and right at 17 m, the stick toward goal / up / down, B tapped, held right, or held to the end
	{
		int32 N = 0, Near = 0, Far = 0, Gl[3] = { 0, 0, 0 }, Nn[3] = { 0, 0, 0 };
		for (int32 k = 0; k < 54; ++k)
		{
			const int32 Spot = k % 3, Stk = (k / 3) % 3, Hold = (k / 9) % 3, Shooter = (k / 27) % 2;
			FPFMatch M;
			FPFMatchSetup S; S.Seed = 900 + k;
			S.Home = PFWorld::FriendlyTeam(C[0], false, 11); S.Away = PFWorld::FriendlyTeam(C[1], true, 13);
			S.Home.bHuman = true; S.HalfSeconds = 150.f; S.StadiumSlug = C[0].Stadium;
			M.Init(S);
			{ FPFPadInput In; In.bPass = true; M.Tick(1.f / 120.f, In); }
			FPFPadInput In; for (int32 f = 0; f < 60; ++f) M.Tick(1.f / 120.f, In);
			FPFPlayer& H = M.P[M.Human];
			const FVector2D G = M.AttackGoal(H.Team);
			const float Sg = G.X > 0 ? 1.f : -1.f;
			int32 Kp = -1;
			for (FPFPlayer& O : M.P)
				if (O.Index != M.Human)
				{
					O.Act = EPFAct::None; O.PendingKick = EPFKick::None;
					if (O.bKeeper && O.Team != H.Team) { Kp = O.Index; O.Pos = FVector2D(G.X - Sg * 1.5f, 0); O.Vel = FVector2D::ZeroVector; }
					else { O.bSentOff = true; O.Pos = FVector2D(0, -60); }
				}
			H.Setup.Stats.Shooting = Shooter ? 85 : 60; H.A = PFAbility(H.Setup.Stats, false);
			H.Pos = FVector2D(G.X - Sg * 17.f, (Spot - 1) * 8.f); H.Vel = FVector2D::ZeroVector; H.Act = EPFAct::None; H.Facing = FVector2D(Sg, 0);
			M.Ball.Owner = M.Human; M.Ball.Pos = FVector(H.Pos, 0.11f); M.Ball.Vel = FVector::ZeroVector; M.Phase = EPFPhase::Play;
			const FVector2D StickW = Stk == 0 ? FVector2D(Sg, 0) : FVector2D(Sg * 0.5f, Stk == 1 ? 1.f : -1.f);
			FPFPadInput Q; Q.Move = M.StickFor(StickW);
			Q.bShootPressed = true; Q.bShootHeld = true; M.Tick(1.f / 120.f, Q); Q.bShootPressed = false;
			const int32 Frames = Hold == 0 ? 8 : Hold == 1 ? 37 : 60;
			for (int32 f = 0; f < Frames && M.Ball.Owner == M.Human; ++f) M.Tick(1.f / 120.f, Q);
			Q.bShootHeld = false; Q.bShootReleased = true; M.Tick(1.f / 120.f, Q); Q.bShootReleased = false;
			// v0.10 bug pass: at GameSpeed 0.89 about one frame in nine runs no 120 Hz step, so the release can be struck on the
			// next frame; the note was read before it (blank = graded "bad": 26 of 54). Stick held until the ball has gone.
			for (int32 f = 0; f < 6 && M.Ball.Owner == M.Human; ++f) M.Tick(1.f / 120.f, Q);
			Q.Move = FVector2D::ZeroVector;
			const FString Note = M.LastShotNote; const int32 Sc0 = M.Score[H.Team];
			float LineY = 99, LineZ = 0;
			for (int32 f = 0; f < 300; ++f)
			{
				M.Tick(1.f / 120.f, Q);
				if (FMath::Abs(M.Ball.Pos.X) > FMath::Abs(G.X) - 0.2f && LineY > 98.f) { LineY = M.Ball.Pos.Y; LineZ = M.Ball.Pos.Z; }
				if (M.Score[H.Team] != Sc0 || (M.Ball.Owner == Kp && Kp >= 0)) break;
			}
			const bool bGoal = M.Score[H.Team] != Sc0;
			const int32 Gr = Note.Contains(TEXT("amazing")) ? 2 : Note.Contains(TEXT("good")) ? 1 : 0;
			++N; Near += Note.StartsWith(TEXT("near")); Far += Note.StartsWith(TEXT("far")); Nn[Gr]++; Gl[Gr] += bGoal;
			UE_LOG(LogPF, Display, TEXT("PFPLACE  from y %+.0f stick %s hold %d shooting %d: %s -> %s, at the line y %+.1f z %.1f"),
				H.Pos.Y, Stk == 0 ? TEXT("goal") : Stk == 1 ? TEXT("up  ") : TEXT("down"), Frames, H.Setup.Stats.Shooting, *Note,
				bGoal ? TEXT("GOAL") : M.Ball.Owner == Kp ? TEXT("caught") : TEXT("no goal"), LineY, LineZ);
		}
		UE_LOG(LogPF, Display, TEXT("PFPLACE %d shots: near post %d, far post %d; bad %d (goals %d), good %d (goals %d), amazing %d (goals %d)"),
			N, Near, Far, Nn[0], Gl[0], Nn[1], Gl[1], Nn[2], Gl[2]);
	}
	// v0.9.3 save test (owner: saves should be "a proper dive, catching the ball"): 18 shots at the near and far post
	// against a real keeper; how he deals with each
	{
		int32 Dives = 0, Standing = 0, Goals = 0, Caught = 0, N = 0;
		for (int32 k = 0; k < 18; ++k)
		{
			FPFMatch M;
			FPFMatchSetup S; S.Seed = 500 + k;
			S.Home = PFWorld::FriendlyTeam(C[0], false, 11); S.Away = PFWorld::FriendlyTeam(C[1], true, 13);
			S.Home.bHuman = true; S.HalfSeconds = 150.f; S.StadiumSlug = C[0].Stadium;
			M.Init(S);
			{ FPFPadInput In; In.bPass = true; M.Tick(1.f / 120.f, In); }
			FPFPadInput In; for (int32 f = 0; f < 60; ++f) M.Tick(1.f / 120.f, In);
			FPFPlayer& H = M.P[M.Human];
			const FVector2D G = M.AttackGoal(H.Team);
			const float Sg = G.X > 0 ? 1.f : -1.f;
			int32 Kp = -1;
			for (FPFPlayer& O : M.P)
				if (O.Index != M.Human)
				{
					O.Act = EPFAct::None; O.PendingKick = EPFKick::None;
					if (O.bKeeper && O.Team != H.Team) { Kp = O.Index; O.Pos = FVector2D(G.X - Sg * 1.5f, 0); O.Vel = FVector2D::ZeroVector; }
					else { O.bSentOff = true; O.Pos = FVector2D(0, -60); }
				}
			H.Setup.Stats.Shooting = 70; H.A = PFAbility(H.Setup.Stats, false);
			H.Pos = FVector2D(G.X - Sg * 17.f, (k % 3 - 1) * 8.f); H.Vel = FVector2D::ZeroVector; H.Act = EPFAct::None; H.Facing = FVector2D(Sg, 0);
			M.Ball.Owner = M.Human; M.Ball.Pos = FVector(H.Pos, 0.11f); M.Ball.Vel = FVector::ZeroVector; M.Phase = EPFPhase::Play;
			const float Ty = ((k / 3) % 2 == 0 ? 1.f : -1.f) * 2.9f;
			FPFPadInput Q; Q.Move = M.StickFor(FVector2D(G.X, Ty) - H.Pos);
			Q.bShootPressed = true; Q.bShootHeld = true; M.Tick(1.f / 120.f, Q); Q.bShootPressed = false;
			for (int32 f = 0; f < 30; ++f) M.Tick(1.f / 120.f, Q);
			Q.bShootHeld = false; Q.bShootReleased = true; M.Tick(1.f / 120.f, Q); Q.bShootReleased = false; Q.Move = FVector2D::ZeroVector;
			bool bDived = false, bStood = false; const int32 Sc0 = M.Score[H.Team];
			float MinD = 99, LineY = 0, LineZ = 0, DiveAt = -1, T = 0; FName Clip; const float V0 = M.Ball.Vel.Size();
			for (int32 f = 0; f < 300; ++f)
			{
				M.Tick(1.f / 120.f, Q); T += 1.f / 120.f;
				if (Kp >= 0) { const FPFPlayer& K = M.P[Kp]; if (K.Act == EPFAct::Dive && !K.DiveDir.IsNearlyZero()) { if (!bDived) { DiveAt = T; Clip = K.Clip; } bDived = true; } else if (K.Act != EPFAct::None && !bDived) bStood = true;
					MinD = FMath::Min(MinD, (float)FVector2D::Distance(K.Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y))); }
				if (FMath::Abs(M.Ball.Pos.X) > FMath::Abs(G.X) - 0.2f && LineZ == 0) { LineY = M.Ball.Pos.Y; LineZ = M.Ball.Pos.Z; }
				if (M.Score[H.Team] != Sc0 || (M.Ball.Owner == Kp && Kp >= 0)) break;
			}
			if (Kp >= 0) UE_LOG(LogPF, Display, TEXT("PFSAVE   shot %2d at %.0f m/s, keeper %d (reach %.1f m): %s, dived at %.2f s (%s), nearest the ball %.2f m, ball at the line y %+.1f z %.1f"),
				k, V0, M.P[Kp].Setup.Stats.Keeping, M.P[Kp].A.KeeperReach, M.Score[H.Team] != Sc0 ? TEXT("GOAL") : M.Ball.Owner == Kp ? TEXT("caught") : TEXT("kept out"), DiveAt, *Clip.ToString(), MinD, LineY, LineZ);
			++N; Dives += bDived; Standing += (!bDived && bStood); Goals += M.Score[H.Team] != Sc0; Caught += (Kp >= 0 && M.Ball.Owner == Kp);
		}
		UE_LOG(LogPF, Display, TEXT("PFSAVE %d shots at the corners: keeper dived %d, stood %d, caught %d, goals %d"), N, Dives, Standing, Caught, Goals);
	}
	// v0.9.4 through-ball test (owner: "those through balls are broken ... the balls need to go much further ... the
	// player that is supposed to run along with it and retrieve it"): a midfielder in his own half or around halfway,
	// a full side against a full side in shape. Pad: Y with the stick up the pitch (every other one after an LB call);
	// AI: the carrier's through ball. Completed = a team-mate has it before the opponents do.
	for (int32 Mode = 0; Mode < 2; ++Mode)
	{
		int32 N = 0, Done = 0, ToMan = 0, Off = 0, ByKeeper = 0, ByDef = 0, Dead = 0, OutN = 0;
		float BallSum = 0, BallMax = 0, TSum = 0, RunSum = 0, LeadSum = 0, BoostSum = 0;
		for (int32 k = 0; k < 24; ++k)
		{
			FPFMatch M;
			FPFMatchSetup S; S.Seed = 700 + k;
			S.Home = PFWorld::FriendlyTeam(C[(k * 5) % C.Num()], false, 11 + k); S.Away = PFWorld::FriendlyTeam(C[(k * 7 + 3) % C.Num()], true, 13 + k);
			S.Home.bHuman = true; S.HalfSeconds = 150.f; S.StadiumSlug = C[0].Stadium;
			M.Init(S);
			{ FPFPadInput In; In.bPass = true; M.Tick(1.f / 120.f, In); }
			FPFPadInput In; for (int32 f = 0; f < 60; ++f) M.Tick(1.f / 120.f, In);
			const int32 Ad = M.AttackSign(0);
			int32 Cr = -1;
			for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && Q.Setup.Role == EPFRole::MID && (Cr < 0 || FMath::Abs(Q.Setup.Slot.Y) < FMath::Abs(M.P[Cr].Setup.Slot.Y))) Cr = Q.Index;
			if (Cr < 0) continue;
			for (FPFPlayer& Q : M.P) { Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0; Q.RunT = 0; }
			{
				FPFPlayer& H = M.P[Cr];
				H.Pos = FVector2D(Ad * (-10.f + (k % 4) * 5.f), ((k / 4) % 3 - 1) * 12.f); H.Vel = FVector2D::ZeroVector; H.Facing = FVector2D(Ad, 0);
				M.Human = Cr; M.Phase = EPFPhase::Play;
				M.Ball = FPFBall(); M.Ball.Owner = Cr; M.Ball.Pos = FVector(H.Pos, 0.11f); M.Ball.LastTouch = Cr; M.Ball.LastTeam = 0;
			}
			// both sides in shape round him (he shields it a moment, the stick idle)
			M.TestTakeShape();
			for (int32 f = 0; f < 30 && M.Ball.Owner == Cr; ++f) M.Tick(1.f / 120.f, In);
			if (M.Ball.Owner != Cr || M.Phase != EPFPhase::Play) continue;
			int32 Rc = -1;
			if (Mode == 0)
			{
				if (k % 2) { FPFPadInput Lb; Lb.bSwitch = true; M.Tick(1.f / 120.f, Lb); for (int32 f = 0; f < 50; ++f) M.Tick(1.f / 120.f, In); }
				if (M.Ball.Owner != Cr) continue;
				FPFPadInput Y; Y.bThrough = true; Y.Move = M.StickFor(FVector2D(Ad, 0)); M.Tick(1.f / 120.f, Y);
				Rc = M.P[Cr].KickTarget;
			}
			else
			{
				M.Setup.Home.bHuman = false; M.Human = -1;
				Rc = M.TestThroughBall(Cr, FVector2D(Ad, 0));
			}
			if (Rc < 0 || M.Ball.Owner == Cr) continue;
			const FVector2D From(M.Ball.Pos.X, M.Ball.Pos.Y), RcFrom = M.P[Rc].Pos;
			const float RcAhead = (RcFrom.X - From.X) * Ad, Lead = FVector2D::Distance(RcFrom, M.Ball.ThroughAim), Boost = M.P[Rc].BoostMul;
			float T = 0;
			TArray<FVector2D> DefFrom; for (const FPFPlayer& Q : M.P) DefFrom.Add(Q.Pos);
			float RcTop = 0, RcSum = 0; int32 RcN = 0; const float BallZ0 = M.Ball.Vel.Z, BallV0 = FVector2D(M.Ball.Vel.X, M.Ball.Vel.Y).Size();
			while (T < 7.f && M.Ball.Owner < 0 && M.Phase == EPFPhase::Play)
			{
				M.Tick(1.f / 120.f, FPFPadInput()); T += 1.f / 120.f;
				const float V = M.P[Rc].Vel.Size(); RcTop = FMath::Max(RcTop, V); RcSum += V; ++RcN;
			}
			UE_LOG(LogPF, Display, TEXT("PFTHRU   predicted margin %+.2f s (best ground %+.2f), runner there in %.2f s; ball launched %.1f m/s (up %.1f); runner top %.1f m/s, average %.1f (his top speed %.1f, sprint %.1f), boost left %.2f"), M.DbgThroughMargin, M.DbgMaxM, M.DbgThroughRun, BallV0, BallZ0, RcTop, RcN ? RcSum / RcN : 0.f, M.P[Rc].A.MaxSpeed, M.P[Rc].A.MaxSpeed * M.P[Rc].A.SprintMul, M.P[Rc].BoostT);
			++N;
			const FVector2D At(M.Ball.Pos.X, M.Ball.Pos.Y);
			const float BallD = FVector2D::Distance(From, At);
			const TCHAR* What = TEXT("dead");
			if (M.Ball.Owner >= 0 && M.P[M.Ball.Owner].Team == 0)
			{
				++Done; ToMan += M.Ball.Owner == Rc; BallSum += BallD; BallMax = FMath::Max(BallMax, BallD); TSum += T;
				RunSum += FVector2D::Distance(RcFrom, M.P[M.Ball.Owner].Pos); What = M.Ball.Owner == Rc ? TEXT("runner") : TEXT("team-mate");
			}
			else if (M.Ball.Owner >= 0)
			{
				if (M.P[M.Ball.Owner].bKeeper) { ++ByKeeper; What = TEXT("keeper"); } else { ++ByDef; What = TEXT("defender"); }
				UE_LOG(LogPF, Display, TEXT("PFTHRU   lost: the runner was %.1f m from the ball (ball z %.1f, %.1f from the space), the winner (role %d) ran %.1f m"), FVector2D::Distance(M.P[Rc].Pos, At), M.Ball.Pos.Z, FVector2D::Distance(At, M.Ball.ThroughAim), int32(M.P[M.Ball.Owner].Setup.Role), FVector2D::Distance(DefFrom[M.Ball.Owner], At));
			}
			else if (M.Banner == TEXT("OFFSIDE")) { ++Off; What = TEXT("offside"); }
			else if (M.Phase != EPFPhase::Play) { ++OutN; What = TEXT("out of play"); }
			else ++Dead;
			LeadSum += Lead; BoostSum += Boost;
			UE_LOG(LogPF, Display, TEXT("PFTHRU %s %2d: receiver %d (%.0f m ahead of the ball, burst x%.2f), played %.0f m beyond him -> %s after %.2f s, ball travelled %.1f m"), Mode == 0 ? TEXT("pad") : TEXT("ai "), k, Rc, RcAhead, Boost, Lead, What, T, BallD);
		}
		UE_LOG(LogPF, Display, TEXT("PFTHRU %s total: %d through balls, completed %d (%.0f%%, to the runner %d), cut out by a defender %d, keeper %d, offside %d, out %d, dead %d; completed ones travelled %.1f m on average (longest %.1f m) in %.2f s, the runner ran %.1f m; played %.1f m beyond the runner on average, burst x%.2f"),
			Mode == 0 ? TEXT("pad") : TEXT("ai"), N, Done, N ? 100.f * Done / N : 0.f, ToMan, ByDef, ByKeeper, Off, OutN, Dead, Done ? BallSum / Done : 0.f, BallMax, Done ? TSum / Done : 0.f, Done ? RunSum / Done : 0.f, N ? LeadSum / N : 0.f, N ? BoostSum / N : 0.f);
	}
	PFPassTests();   // v0.9.8
	PFAttackTests();   // v0.10
	QuitAt = Time + 0.5f;
}

void UPFFlow::RunMatchTest(int32 N)
{
	// headless AI v AI matches through the real match engine: goals, shots, restarts, stuck time
	const TArray<FPFClub>& C = PFWorld::Clubs();
	int32 TotGoals = 0, TotShots = 0, Stuck = 0;
	TMap<int32, int32> GoalHist;
	const double T0 = FPlatformTime::Seconds();
	FMemory::Memzero(FPFMatch::Diag, sizeof(FPFMatch::Diag));
	FMemory::Memzero(FPFMatch::AtkDiag, sizeof(FPFMatch::AtkDiag));
	FMemory::Memzero(FPFMatch::HeatDiag, sizeof(FPFMatch::HeatDiag)); FPFMatch::HeatBursts.Reset();   // v0.10.3
	FPFMatch::GameSpeed = FPFMatch::NormalSpeed;   // v0.10: the sim always runs at the default pace (not the player's option)
	for (int32 m = 0; m < N; ++m)
	{
		FPFMatch M;
		FPFMatchSetup S;
		S.Seed = 1000 + m;
		const int32 H = (m * 7) % C.Num(), A = (m * 13 + 5) % C.Num();
		S.Home = PFWorld::FriendlyTeam(C[H], false, S.Seed * 3);
		S.Away = PFWorld::FriendlyTeam(C[A], true, S.Seed * 5);
		S.bWatchOnly = true; S.HalfSeconds = 150.f; S.StadiumSlug = C[H].Stadium;
		M.Init(S);
		int32 Restarts = 0; float BallStill = 0, MaxStill = 0;
		EPFPhase Prev = M.Phase;
		for (int32 f = 0; f < 60 * 60 * 12 && !M.bFinished; ++f)
		{
			M.Tick(1.f / 60.f, FPFPadInput());
			if (M.Phase == EPFPhase::Restart && Prev != EPFPhase::Restart) Restarts++;
			Prev = M.Phase;
			if (M.Phase == EPFPhase::Play && M.Ball.Vel.Size() < 0.2f && M.Ball.Owner < 0) { BallStill += 1.f / 60.f; MaxStill = FMath::Max(MaxStill, BallStill); } else BallStill = 0;
		}
		if (MaxStill > 6.f) Stuck++;
		TotGoals += M.Score[0] + M.Score[1]; TotShots += M.Shots[0] + M.Shots[1];
		GoalHist.FindOrAdd(M.Score[0] + M.Score[1])++;
		UE_LOG(LogPF, Display, TEXT("PFSIM %2d  %s %d-%d %s  shots %d-%d  fouls %d yel %d red %d  restarts %d  maxstill %.1fs  finished %d  (str %d v %d)"), m, *S.Home.Short, M.Score[0], M.Score[1], *S.Away.Short,
			M.Shots[0], M.Shots[1], M.Fouls[0] + M.Fouls[1], M.Yellows[0] + M.Yellows[1], M.Reds[0] + M.Reds[1], Restarts, MaxStill, M.bFinished ? 1 : 0, C[H].Tier, C[A].Tier);
	}
	{
		const int64* Dg = FPFMatch::Diag; const float Nn = float(FMath::Max(1, N));
		UE_LOG(LogPF, Display, TEXT("PFSIM diag per match: shots %.1f (avg %.1f m, %.1f inside 12 m), standing saves %.1f, AI tackles %.1f won %.1f, slides %.1f, lost on cut %.1f, passes %.1f"),
			Dg[0] / Nn, Dg[0] ? Dg[1] / 10.f / Dg[0] : 0.f, Dg[9] / Nn, Dg[2] / Nn, Dg[3] / Nn, Dg[4] / Nn, Dg[5] / Nn, Dg[6] / Nn, Dg[7] / Nn);
		UE_LOG(LogPF, Display, TEXT("PFSIM keepers per match: dives %.1f, dive saves %.1f, goals with keeper off his line %.1f; raw cut/og %lld passes/gkgoal %lld"), Dg[8] / Nn, Dg[10] / Nn, Dg[11] / Nn, Dg[6], Dg[7]);
		UE_LOG(LogPF, Display, TEXT("PFSIM goals by last kick: none %lld pass %lld lob %lld through %lld shot %lld clear %lld volley %lld header %lld punt %lld throw %lld poke %lld"), Dg[16], Dg[17], Dg[18], Dg[19], Dg[20], Dg[21], Dg[22], Dg[23], Dg[24], Dg[25], Dg[31]);
		UE_LOG(LogPF, Display, TEXT("PFSIM goal ball: loose %lld, carried in by attacker %lld, by defender %lld; blocks per match %.1f"), Dg[26], Dg[27], Dg[28], Dg[29] / Nn);
		UE_LOG(LogPF, Display, TEXT("PFSIM laws per match: offsides %.1f, keeper 8 s corners %.1f, keeper hand pick-ups %.1f; kicks %.1f with %.1f players offside; goals ruled out %lld; shots gathered by keeper %.1f, shots wide/over %.1f, shots taken by a defender %.1f / by a team-mate %.1f"), Dg[32] / Nn, Dg[33] / Nn, Dg[34] / Nn, Dg[36] / Nn, Dg[35] / Nn, Dg[37], Dg[38] / Nn, Dg[39] / Nn, Dg[40] / Nn, Dg[41] / Nn);
		UE_LOG(LogPF, Display, TEXT("PFSIM passes per match %.1f: completed %.0f%%, intercepted %.0f%%, dead %.0f%%, avg length %.1f m; of the intercepted, never came within 2 m of the receiver %lld, taken in the air %lld"), Dg[42] / Nn, Dg[42] ? 100.f * Dg[43] / Dg[42] : 0.f, Dg[42] ? 100.f * Dg[45] / Dg[42] : 0.f, Dg[42] ? 100.f * Dg[46] / Dg[42] : 0.f, Dg[42] ? float(Dg[44]) / Dg[42] : 0.f, Dg[47], Dg[30]);
		{
			// v0.10 attack (owner: "nobody's making runs"): the side in possession, both teams together
			const int64* Ak = FPFMatch::AtkDiag; const float Tk = float(FMath::Max<int64>(1, Ak[0]));
			UE_LOG(LogPF, Display, TEXT("PFATTACK sim per match: line height in possession %+.1f m (mean of the ten, + = their half), width %.1f m, depth spread %.1f m, men ahead of the ball %.2f; runs seen %.1f; completed passes %.1f, to a man on a run %.1f (%.0f%%), received beyond their line %.1f; crosses %.1f won %.1f; AI runs started: in behind %.1f, check short %.1f, channel %.1f, overlap %.1f, third man %.1f, pass and go %.1f, recycled %.1f"),
				Ak[1] / 100.f / Tk, Ak[2] / 100.f / Tk, Ak[9] / 100.f / Tk, Ak[16] / Tk, Ak[3] / Nn, Ak[4] / Nn, Ak[5] / Nn, Ak[4] ? 100.f * Ak[5] / Ak[4] : 0.f, Ak[6] / Nn, Ak[7] / Nn, Ak[8] / Nn,
				Ak[10] / Nn, Ak[11] / Nn, Ak[12] / Nn, Ak[13] / Nn, Ak[14] / Nn, Ak[17] / Nn, Ak[15] / Nn);
			UE_LOG(LogPF, Display, TEXT("PFATTACK sim ball: in possession it is at %+.1f m on average, %.0f%% of the time in the final third, %.1f entries into it a match, %.2f shots an entry"),
				Ak[18] / 100.f / Tk, 100.f * Ak[19] / Tk, Ak[20] / Nn, Ak[20] ? float(Dg[0]) / Ak[20] : 0.f);
		}
		UE_LOG(LogPF, Display, TEXT("PFSIM acts per match: punches %.2f, smothers %.2f, volleys %.2f, overhead kicks %.2f, diving headers %.2f, tip-overs %.2f, standing parries %.2f"),
			Dg[56] / Nn, Dg[57] / Nn, Dg[58] / Nn, Dg[59] / Nn, Dg[60] / Nn, Dg[61] / Nn, Dg[62] / Nn);
		UE_LOG(LogPF, Display, TEXT("PFSIM presser: ticks %lld, avg dist to ball %.2f m, in reach %.1f%%, avg speed %.2f"), Dg[12], Dg[12] ? Dg[13] / 100.f / Dg[12] : 0.f, Dg[12] ? 100.f * Dg[14] / Dg[12] : 0.f, Dg[12] ? Dg[15] / 100.f / Dg[12] : 0.f);
		// v0.10 bug pass (match logic): own goals and keeper-touched goals have their own slots now (they were folded into the
		// cut and pass counts above); carriers over their own goal line; sliders next to a loose ball; penalty keeper guesses
		UE_LOG(LogPF, Display, TEXT("PFSIM bugpass: own goals %lld, goals last touched by a keeper %lld, ball carried over own goal line %lld (AI %lld), slider-by-loose-ball ticks %lld, penalties %lld (goals %lld)"),
			Dg[48], Dg[49], Dg[51], Dg[52], Dg[50], Dg[53], Dg[54]);
	}
	{
		// v0.10.3 (fable_iss_advice_v3 P1.1): ISS is loud 40% of the match, bursts 3-10 s (typical 5), calm gaps 7-25 s
		const int64* Hd = FPFMatch::HeatDiag; TArray<float> B = FPFMatch::HeatBursts; B.Sort();
		const float Med = B.Num() ? B[B.Num() / 2] : 0.f;
		UE_LOG(LogPF, Display, TEXT("PFSIM crowd loud %.0f%% of open play, %.1f bursts a match, median burst %.1f s, mean calm gap %.1f s; near misses %.1f a match"),
			Hd[0] ? 100.0 * Hd[1] / Hd[0] : 0.0, Hd[2] / float(FMath::Max(1, N)), Med, Hd[4] ? Hd[5] / 1e6 / Hd[4] : 0.0, Hd[3] / float(FMath::Max(1, N)));
	}
	UE_LOG(LogPF, Display, TEXT("PFSIM total: %d matches, %.2f goals/match, %.1f shots/match, stuck %d, %.1fs"), N, TotGoals / float(FMath::Max(1, N)), TotShots / float(FMath::Max(1, N)), Stuck, FPlatformTime::Seconds() - T0);
	QuitAt = Time + 0.5f;
}

void UPFFlow::RunCareerTest(int32 Seasons)
{
	// headless: N seasons with instant results, logging tables, promotions, the manager's moves, a save/load round trip
	UPFCareer* Car = UPFCareer::Get(this);
	if (!Car) return;
	FPFCareerSim& Sim = Car->Sim;
	const double T0 = FPlatformTime::Seconds();
	// v0.11: -pfcareerregens starts with random regens instead of the clubs' starting squads
	const bool bSquads = !FParse::Param(FCommandLine::Get(), TEXT("pfcareerregens"));
	Sim.NewCareer(12345, TEXT("Test Gaffer"), bSquads);
	UE_LOG(LogPF, Display, TEXT("PFTEST start: %s at %s (%s), clubs %d, people %d, %s: %d clubs from squad files"), *Sim.S.ManagerName, *Sim.UserClub().Name, *Sim.DivisionName(Sim.UserClub().Division), Sim.S.Clubs.Num(), Sim.S.People.Num(),
		bSquads ? TEXT("starting squads") : TEXT("random regens"), Sim.SquadsFromFiles);
	const int32 FirstGenId = Sim.S.NextPersonId;   // everyone below this id existed at the start
	auto DivLog = [&Sim](const TCHAR* Tag)
	{
		for (int32 D = 0; D < PF_NUM_DIVS; ++D)
		{
			int32 N = 0; float Str = 0;
			for (const FPFCareerClub& C : Sim.S.Clubs) if (C.Division == D) { N++; Str += C.Strength; }
			UE_LOG(LogPF, Display, TEXT("PFTEST %s div %d %s: %d clubs, mean strength %.1f"), Tag, D, *Sim.DivisionName(D), N, N ? Str / N : 0.f);
		}
	};
	DivLog(TEXT("start"));
	TArray<int32> DivAtStart; for (const FPFCareerClub& C : Sim.S.Clubs) DivAtStart.Add(C.Division);
	int32 Guard = 0;
	for (int32 s = 0; s < Seasons && Guard < 4000; ++Guard)
	{
		if (Sim.S.Phase == TEXT("Offers") || Sim.S.bUnemployed)
		{
			UE_LOG(LogPF, Display, TEXT("PFTEST season end: %s"), Sim.S.History.Num() ? *Sim.S.History.Last() : TEXT("-"));
			// v0.11: who went up and down between the four tiers
			{
				int32 Up[PF_NUM_DIVS] = {}, Down[PF_NUM_DIVS] = {};
				FString Moves;
				for (int32 i = 0; i < Sim.S.Clubs.Num(); ++i)
				{
					const int32 D0 = DivAtStart[i], D1 = Sim.S.Clubs[i].Division;
					if (D1 < D0) { Up[D0]++; Moves += FString::Printf(TEXT(" %s^%d"), *Sim.S.Clubs[i].Short, D1); }
					if (D1 > D0) { Down[D0]++; Moves += FString::Printf(TEXT(" %sv%d"), *Sim.S.Clubs[i].Short, D1); }
				}
				int32 Orig = 0; for (const FPFPerson& P : Sim.S.People) if (P.Id < FirstGenId && P.Club >= 0) Orig++;
				UE_LOG(LogPF, Display, TEXT("PFTEST moves: down from D0 %d, D1 %d, D2 %d, D3 %d; up from D1 %d, D2 %d, D3 %d;%s"), Down[0], Down[1], Down[2], Down[3], Up[1], Up[2], Up[3], *Moves);
				UE_LOG(LogPF, Display, TEXT("PFTEST players from the start still at a club: %d (people %d)"), Orig, Sim.S.People.Num());
				for (const FPFCup& Cu : Sim.S.Cups) UE_LOG(LogPF, Display, TEXT("PFTEST cup %s winner %s"), *Cu.Name, Sim.S.Clubs.IsValidIndex(Cu.Winner) ? *Sim.S.Clubs[Cu.Winner].Name : TEXT("-"));
				DivLog(TEXT("season"));
				DivAtStart.Reset(); for (const FPFCareerClub& C : Sim.S.Clubs) DivAtStart.Add(C.Division);
			}
			UE_LOG(LogPF, Display, TEXT("PFTEST rep %d board %d unemployed %d offers %d people %d"), Sim.S.Reputation, Sim.S.BoardConfidence, Sim.S.bUnemployed ? 1 : 0, Sim.S.Offers.Num(), Sim.S.People.Num());
			if (Sim.S.Phase == TEXT("Offers")) s++;
			Sim.AcceptOffer(Sim.S.bUnemployed ? 0 : (Sim.S.Offers.Num() ? (Sim.Rng.Unit() < 0.5f ? 0 : -1) : -1));
			if (Sim.S.UserClub >= 0) UE_LOG(LogPF, Display, TEXT("PFTEST now managing %s (%s)"), *Sim.UserClub().Name, *Sim.DivisionName(Sim.UserClub().Division));
			continue;
		}
		if (Sim.S.Matchday == 30 && !Sim.S.bUnemployed) for (int32 Id : TArray<int32>(Sim.UserClub().Squad)) if (const FPFPerson* P = Sim.Person(Id)) if (P->ContractYears <= 1 && P->Ovr() >= Sim.UserClub().Strength - 6) Sim.OfferContract(Id);
		Sim.PlayMatchday();
		if (Sim.S.Matchday == 20 && s == 0)
		{
			// a youth scouting trip and a user bid mid-season
			Sim.SendScout(0, EPFRegion::WestAfrica);
			const TArray<FPFTableRow> T = Sim.Table(Sim.UserClub().Division);
			UE_LOG(LogPF, Display, TEXT("PFTEST md20 leader %s %d pts"), *Sim.S.Clubs[T[0].Club].Name, T[0].Pts);
		}
	}
	// a youth match through the real engine (scouting path)
	{
		FPFMatchSetup Y = Sim.YouthMatchSetup(EPFRegion::WestAfrica, 99);
		Y.HalfSeconds = 60.f;
		FPFMatch M; M.Init(Y);
		for (int32 f = 0; f < 60 * 60 * 6 && !M.bFinished; ++f) M.Tick(1.f / 60.f, FPFPadInput());
		float Best = 0, Worst = 99; for (const FPFPlayerSetup& PS : Y.Home.XI) { Best = FMath::Max(Best, PFAbility(PS.Stats, false).MaxSpeed); Worst = FMath::Min(Worst, PFAbility(PS.Stats, false).MaxSpeed); }
		UE_LOG(LogPF, Display, TEXT("PFTEST youth match %s %d-%d %s finished %d, kids' top speed %.1f .. %.1f m/s"), *Y.Home.Short, M.Score[0], M.Score[1], *Y.Away.Short, M.bFinished ? 1 : 0, Worst, Best);
		// does the best prospect stand out? top-speed vs potential across the region's kids
		TArray<TPair<int32, float>> PV;
		for (const FPFPerson& Pp : Sim.S.People) if (Pp.bScoutedOnly && Pp.Club < 0 && Pp.Region == EPFRegion::WestAfrica) PV.Add({ Pp.Potential, PFAbility(Pp.Stats, false).MaxSpeed });
		PV.Sort([](const TPair<int32, float>& A, const TPair<int32, float>& B) { return A.Key > B.Key; });
		for (int32 i = 0; i < PV.Num(); i += FMath::Max(1, PV.Num() / 6)) UE_LOG(LogPF, Display, TEXT("PFTEST kid potential %d -> top speed %.1f m/s"), PV[i].Key, PV[i].Value);
	}
	// division sizes stay intact
	for (int32 D = 0; D < PF_NUM_DIVS; ++D) { int32 N = 0; for (const FPFCareerClub& C : Sim.S.Clubs) if (C.Division == D) N++; UE_LOG(LogPF, Display, TEXT("PFTEST end div %d: %d clubs"), D, N); }
	const bool bSaved = Sim.Save(TEXT("pftest"));
	FPFCareerSim Copy; const bool bLoad = Copy.Load(TEXT("pftest"));
	UE_LOG(LogPF, Display, TEXT("PFTEST save %d load %d same people %d same season %d prospects %d"), bSaved, bLoad, Copy.S.People.Num() == Sim.S.People.Num(), Copy.S.Season == Sim.S.Season, Sim.S.Prospects.Num());
	int32 Wonder = 0; for (const FPFPerson& P : Sim.S.People) if (P.Age <= 19 && P.Potential >= 85) Wonder++;
	UE_LOG(LogPF, Display, TEXT("PFTEST wonderkids (<=19, pot 85+): %d   seconds %.1f"), Wonder, FPlatformTime::Seconds() - T0);
	QuitAt = Time + 0.5f;
}

void UPFFlow::LoadOptions()
{
	FString S;
	if (FFileHelper::LoadFileToString(S, *(FPaths::ProjectSavedDir() / TEXT("pf_options.txt"))))
	{
		TArray<FString> L; S.ParseIntoArrayLines(L);
		for (const FString& Ln : L)
		{
			FString K, V;
			if (!Ln.Split(TEXT("="), &K, &V)) continue;
			if (K == TEXT("music")) MusicVol = FMath::Clamp(FCString::Atoi(*V), 0, 10);
			if (K == TEXT("sfx")) SfxVol = FMath::Clamp(FCString::Atoi(*V), 0, 10);
			if (K == TEXT("halflen")) FriendlyLen = FMath::Clamp(FCString::Atoi(*V), 0, 3);
			if (K == TEXT("cam12b")) CameraOpt = FMath::Clamp(FCString::Atoi(*V), 0, NumCameras - 1);   // v0.11.1: twelve presets (older keys are ignored)
			if (K == TEXT("size")) SizeOpt = FMath::Clamp(FCString::Atoi(*V), 0, 2);
			if (K == TEXT("speed")) SpeedOpt = FMath::Clamp(FCString::Atoi(*V), 0, 2);
		}
	}
	ApplyCamera();
}

void UPFFlow::ApplyCamera()
{
	// v0.9 (owner: "running across the field feels like an eternity", "hard to move the ball around"): players are drawn
	// at true size against the pitch (HeightScale 1, was 0.5), and the camera pulls back by the same amount, so the
	// sprites are exactly as big on screen as before but you see twice as much of the pitch (about 28 m across, ISS
	// shows 22 m) and the pitch is half as many screens long. -pfscale=0.5 brings back the v0.8 framing.
	// v0.9.5 (owner: players "look too thin on the field"; the ISS study: its players stand about 2x real size against
	// the pitch, ours 0.6x): a PLAYER SIZE option, MEDIUM the default. -pfscale=X overrides it (captures, A/B).
	// v0.9.6 (owner: LARGE made the players "way too big for the field"; "revert back to the same size ... and zoom in a
	// touch more"): the v0.9.1-v0.9.4 size again, no PLAYER SIZE option, and every camera 15% closer.
	float Hs = 0.6f;
	FParse::Value(FCommandLine::Get(), TEXT("pfscale="), Hs); Hs = FMath::Clamp(Hs, 0.25f, 2.f);
	FPFMatch::HeightScale = Hs;
	// v0.9 (owner: "5 different camera angles, 2 even closer and 3 even further away"): six zooms, the v0.9 default
	// third. Sprite pixels at 1080p: 3:1, 2.5:1, 2:1 (default), 1.67:1, 1.33:1, 1:1. -pfcam=N picks one (captures).
	// v0.11.1 (owner: "a bunch of different camera angles ... mini zoomed in, mini zoomed out, and slight variations"):
	// twelve presets (zoom, look-ahead, ball height on screen, pan speed), Back / Tab cycles them during a match
	{ int32 Cf = -1; if (FParse::Value(FCommandLine::Get(), TEXT("pfcam="), Cf)) CameraOpt = FMath::Clamp(Cf, 0, NumCameras - 1); }
	CameraOpt = FMath::Clamp(CameraOpt, 0, NumCameras - 1);
	const FPFCamPreset& Cp = CamPresets()[CameraOpt];
	FPFMatch::CamLead = Cp.Lead; FPFMatch::CamBiasY = Cp.BiasY; FPFMatch::CamSpeed = Cp.Speed; FPFMatch::bCamLock = Cp.bLock; FPFMatch::CamDead = Cp.Dead;
	// v0.10 GAME SPEED (owner: "a touch too fast, probably 15% too fast"): NORMAL is 15% slower than v0.9.9, FAST is v0.9.9
	{ static const float Sp[] = { 0.74f, FPFMatch::NormalSpeed, 0.95f }; FPFMatch::GameSpeed = Sp[FMath::Clamp(SpeedOpt, 0, 2)]; }
	FPFMatch::CamZoom = Cp.Zoom;   // v0.9.1: the zoom frames the pitch; HeightScale alone sets the players' size (owner: "players 40% smaller")
}

void UPFFlow::SaveOptions()
{
	ApplyCamera();
	FFileHelper::SaveStringToFile(FString::Printf(TEXT("music=%d\nsfx=%d\nhalflen=%d\ncam12b=%d\nsize=%d\nspeed=%d\n"), MusicVol, SfxVol, FriendlyLen, CameraOpt, SizeOpt, SpeedOpt), *(FPaths::ProjectSavedDir() / TEXT("pf_options.txt")));
	if (Music) Music->SetVolumeMultiplier((MusicName == TEXT("crowd_loop") ? 0.55f * SfxVol : 0.45f * MusicVol) / 10.f);
}

void UPFFlow::PlaySfx(FName Name, float Volume)
{
	Volume *= SfxVol / 10.f;
	if (Volume <= 0.f) return;
	if (Name.IsNone() || !WorldRef.IsValid()) return;
	TObjectPtr<USoundBase>* F = Sounds.Find(Name);
	if (!F) { USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/PF/Audio/%s.%s"), *Name.ToString(), *Name.ToString())); F = &Sounds.Add(Name, S); }
	if (*F) UGameplayStatics::PlaySound2D(WorldRef.Get(), *F, Volume);
}

USoundBase* UPFFlow::FindSound(FName Name)
{
	TObjectPtr<USoundBase>* F = Sounds.Find(Name);
	if (!F) { USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/PF/Audio/%s.%s"), *Name.ToString(), *Name.ToString())); F = &Sounds.Add(Name, S); }
	return *F;
}

void UPFFlow::StopCrowdLayers()
{
	if (CrowdHi) { CrowdHi->Stop(); CrowdHi = nullptr; }
	if (Chant) { Chant->Stop(); Chant = nullptr; }
	HeatMix = 0.f; CalmT = 0.f; ChantT = 0.f; ChantGap = 12.f;
}

// v0.10.3 (fable_iss_advice_v3 P1.1): ISS's crowd is a three-level bed - calm, mid (+5 dB) and loud (+8 dB, mostly in the
// upper band) - switching in under a second as an attack comes on. The loop plays at 0.45 / 0.7 / 0.9 of its old level
// and a brighter, denser roar (crowd_roar_loop, made from our own loop by Tools/ue/synth_audio.py) is cross-faded in on
// top; the mix moves at 2.5 a second up and 1.5 down. P2.8: in the calm spells a chant (claps, a horn drone, an "oh-oh")
// starts now and then - more often when the home side is ahead - and fades out in 0.4 s when the crowd goes loud.
void UPFFlow::CrowdMix(float Dt, const FPFMatch& M)
{
	if (!Music || MusicName != FName(TEXT("crowd_loop")) || !WorldRef.IsValid()) return;
	const float Base = 0.55f * SfxVol / 10.f;
	if (FPFMatch::bOldAtmos) { Music->SetVolumeMultiplier(Base + 0.0001f); return; }
	const float Want = M.CrowdHeat;
	HeatMix = Want > HeatMix ? FMath::Min(Want, HeatMix + 2.5f * Dt) : FMath::Max(Want, HeatMix - 1.5f * Dt);
	const float H = HeatMix;
	const float Bed = H <= 0.5f ? FMath::Lerp(0.45f, 0.7f, H * 2.f) : FMath::Lerp(0.7f, 0.9f, (H - 0.5f) * 2.f);
	const float Hi = H <= 0.5f ? FMath::Lerp(0.f, 0.3f, H * 2.f) : FMath::Lerp(0.3f, 1.f, (H - 0.5f) * 2.f);
	Music->SetVolumeMultiplier(Base * Bed + 0.0001f);
	if (!CrowdHi)
		if (USoundBase* S = FindSound(TEXT("crowd_roar_loop")))
		{
			CrowdHi = UGameplayStatics::CreateSound2D(WorldRef.Get(), S, 0.0001f, 1.f, 0.f, nullptr, true);
			if (CrowdHi) CrowdHi->Play();
		}
	if (CrowdHi) CrowdHi->SetVolumeMultiplier(Base * 0.85f * Hi + 0.0001f);
	// the chant layer
	CalmT = H < 0.25f ? CalmT + Dt : 0.f;
	const int32 Lead = M.Score[0] - M.Score[1];
	const bool bChase = M.LastMinuteChase(0) || M.LastMinuteChase(1);
	if (Chant)
	{
		ChantT -= Dt;
		Chant->SetVolumeMultiplier(Base * 0.45f * 0.6f + 0.0001f);
		if (H > 0.75f || M.Phase == EPFPhase::Goal || ChantT <= 0.f)
		{
			Chant->FadeOut(0.4f, 0.f); Chant = nullptr;
			ChantGap = FMath::FRandRange(20.f, 40.f) * (Lead > 0 ? 0.45f : Lead < 0 ? 1.6f : 1.f);
		}
	}
	else
	{
		ChantGap -= Dt;
		// a restart taken in a calm spell can set one off (ISS: a chant starts 0.3 s after the keeper's punt)
		const bool bRestartGo = PrevMatchPhase == EPFPhase::Restart && M.Phase == EPFPhase::Play && ChantGap < 10.f;
		if (CalmT > 3.f && M.Phase != EPFPhase::Goal && (ChantGap <= 0.f || bRestartGo))
		{
			static const TCHAR* Loops[] = { TEXT("chant_clap_loop"), TEXT("chant_horn_loop"), TEXT("chant_ohoh_loop") };
			const int32 Pick = bChase ? 0 : FMath::RandRange(0, 2);
			if (USoundBase* S = FindSound(Loops[Pick]))
			{
				// the clap speeds up 15% when one side chases the game in the last 30 s (P3.21)
				Chant = UGameplayStatics::CreateSound2D(WorldRef.Get(), S, Base * 0.45f * 0.6f + 0.0001f, (bChase && Pick == 0) ? 1.15f : 1.f, 0.f, nullptr, true);
				if (Chant) { Chant->FadeIn(0.5f, Base * 0.45f * 0.6f + 0.0001f); }
			}
			ChantT = FMath::FRandRange(8.f, 20.f) * (Lead > 0 ? 1.5f : Lead < 0 ? 0.7f : 1.f);
			ChantGap = 999.f;
		}
	}
	PrevMatchPhase = M.Phase;
}

void UPFFlow::SetMusic(FName Name)
{
	if (Name == MusicName) return;
	MusicName = Name;
	if (Music) { Music->Stop(); Music = nullptr; }
	StopCrowdLayers();   // v0.10.3
	if (Name.IsNone() || !WorldRef.IsValid()) return;
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/PF/Audio/%s.%s"), *Name.ToString(), *Name.ToString())))
	{
		Music = UGameplayStatics::CreateSound2D(WorldRef.Get(), S, (Name == TEXT("crowd_loop") ? 0.55f * SfxVol : 0.45f * MusicVol) / 10.f + 0.0001f, 1.f, 0.f, nullptr, true);
		if (Music) Music->Play();
	}
}

void UPFFlow::Go(EPFScreen S)
{
	Screen = S; Sel = 0; bPause = false; ScreenT = 0;
	if (S == EPFScreen::Main || S == EPFScreen::Title) PickBackground(TEXT("England"));
	SetMusic(S == EPFScreen::Title ? FName(TEXT("music_title")) : S == EPFScreen::Match ? FName(TEXT("crowd_loop")) : FName(TEXT("music_menu")));
}

UTexture2D* UPFFlow::GetTex(const FString& Path)
{
	if (TObjectPtr<UTexture2D>* T = TexCache.Find(Path)) return *T;
	UTexture2D* T = PF::LoadTexture(Path, true, Path.Contains(TEXT("/nov28/")));   // v0.11: the menu kit is HD art drawn at any size (bilinear)
	TexCache.Add(Path, T);
	return T;
}

void UPFFlow::StartMatch(const FPFMatchSetup& S, TFunction<void(const FPFMatch&)> OnDone)
{
	if (!MatchActor && WorldRef.IsValid()) MatchActor = WorldRef->SpawnActor<APFMatchActor>();
	MatchActor->StartMatch(S);
	MatchDone = OnDone;
	Go(EPFScreen::PreMatch);
	PreMatchT = 0;
}

void UPFFlow::StartFriendly()
{
	const TArray<FPFClub>& C = PFWorld::Clubs();
	if (!C.Num()) return;
	const FPFClub& H = C[FriendlyHome];
	const FPFClub& A = C[FriendlyAway];
	FPFMatchSetup S;
	S.Seed = FPlatformTime::Cycles64();
	S.Home = PFWorld::FriendlyTeam(H, false, S.Seed * 31 + 1);
	S.Away = PFWorld::FriendlyTeam(A, false, S.Seed * 31 + 2);
	S.Away.Kit = PFWorld::AwayKitFor(S.Home.Kit, A.Kits, S.Away.bAwayKit);
	// v0.10.5 (play test B12: Chelsea's black keeper looked like one of Barnet's all-black outfielders): each keeper is
	// checked against the other side's outfield kit too, and changes to his second kit when they clash
	S.Away.bKeeper2 = PFWorld::KitsClash(S.Home.KeeperKit, A.Kits.Keeper1) || PFWorld::KitsClash(S.Home.Kit, A.Kits.Keeper1);
	S.Away.KeeperKit = S.Away.bKeeper2 ? A.Kits.Keeper2 : A.Kits.Keeper1;
	if (PFWorld::KitsClash(S.Away.Kit, S.Home.KeeperKit) && !PFWorld::KitsClash(S.Away.Kit, H.Kits.Keeper2) && !PFWorld::KitsClash(S.Away.KeeperKit, H.Kits.Keeper2)) { S.Home.KeeperKit = H.Kits.Keeper2; S.Home.bKeeper2 = true; }
	S.Home.bHuman = FriendlySide == 0;
	S.Away.bHuman = FriendlySide == 1;
	S.bWatchOnly = FriendlySide == 2;
	S.StadiumSlug = H.Stadium;
	static const TCHAR* Stages[] = { TEXT("Daylight"), TEXT("Sunset"), TEXT("Floodlit_Night") };
	S.Stage = Stages[FriendlyStage % 3];
	static const float Len[] = { 90.f, 150.f, 240.f, 300.f };
	S.HalfSeconds = Len[FriendlyLen % 4];
	{ float Hl = 0.f; if (FParse::Value(FCommandLine::Get(), TEXT("pfhalflen="), Hl) && Hl > 5.f) S.HalfSeconds = Hl; }   // v0.10.3 test hook: short halves (clock / half-time / full-time captures)
	StartMatch(S, [this](const FPFMatch&) { Go(EPFScreen::Result); });
}

// v0.11 -pfmenushots: every menu screen in turn (a throwaway career for the career screens - never saved), one screenshot
// each to Saved/Screenshots/<platform>/menu_<nn>_<name>.png, then quit
void UPFFlow::MenuShotsTick(float Dt)
{
	static const TCHAR* Names[] = { TEXT("title"), TEXT("main"), TEXT("friendly"), TEXT("friendly_rows"), TEXT("options"), TEXT("prematch"), TEXT("pause"), TEXT("result"),
		TEXT("career_entry"), TEXT("career_newmode"), TEXT("career_pickclub"), TEXT("career_pickclub_club"), TEXT("career_appointed"), TEXT("career_hub"), TEXT("career_matchday"),
		TEXT("career_squad"), TEXT("career_player"), TEXT("career_tactics"), TEXT("career_table"), TEXT("career_fixtures"), TEXT("career_transfers"), TEXT("career_bid"),
		TEXT("career_academy"), TEXT("career_scouting"), TEXT("career_prospects"), TEXT("career_office"), TEXT("career_history"), TEXT("career_offers"), TEXT("career_message") };
	const int32 N = UE_ARRAY_COUNT(Names);
	if (MenuShot >= N) { if (QuitAt < 0) QuitAt = Time + 1.5f; return; }
	const FString Nm = Names[MenuShot];
	UPFCareer* Car = UPFCareer::Get(this);
	if (MenuShotT == 0.f)
	{
		auto CareerAt = [&](EPFCScreen S) { if (!Car) return; Screen = EPFScreen::Career; Car->Screen = S; Car->Sel = 0; Car->Scroll = 0; };
		static bool bCareerMade = false;
		const bool bSetup = Nm == TEXT("career_entry") || Nm == TEXT("career_newmode") || Nm.StartsWith(TEXT("career_pickclub"));
		if (Car && Nm.StartsWith(TEXT("career_")) && !bSetup && !bCareerMade)
		{
			bCareerMade = true;
			Car->Sim.NewCareer(7, TEXT("Test Gaffer"));
			for (int32 i = 0; i < 6; ++i) Car->Sim.PlayMatchday();
			int32 K = 0;
			for (const FPFPerson& P : Car->Sim.S.People) if (P.bScoutedOnly && P.Club < 0 && K++ < 8) Car->Sim.S.Prospects.Add(P.Id);
		}
		if (Nm == TEXT("title")) Go(EPFScreen::Title);
		else if (Nm == TEXT("main")) Go(EPFScreen::Main);
		else if (Nm == TEXT("friendly")) Go(EPFScreen::Friendly);
		else if (Nm == TEXT("friendly_rows")) { Go(EPFScreen::Friendly); Sel = 3; }
		else if (Nm == TEXT("options")) Go(EPFScreen::Options);
		else if (Nm == TEXT("prematch")) StartFriendly();
		else if (Nm == TEXT("pause")) { Go(EPFScreen::Match); bPause = true; PauseSel = 0; }
		else if (Nm == TEXT("result")) { Screen = EPFScreen::Result; ScreenT = 0; bPause = false; }
		else if (Nm == TEXT("career_entry")) { Go(EPFScreen::Career); if (Car) Car->Enter(); }
		else if (Car)
		{
			const FPFCareerState& S = Car->Sim.S;
			if (Nm == TEXT("career_newmode")) CareerAt(EPFCScreen::NewMode);
			else if (Nm == TEXT("career_pickclub")) { CareerAt(EPFCScreen::PickClub); Car->PickLeague = 3; }
			else if (Nm == TEXT("career_pickclub_club")) { CareerAt(EPFCScreen::PickClub); Car->PickLeague = 0; Car->Sel = 3; }
			else if (Nm == TEXT("career_appointed")) CareerAt(EPFCScreen::Appointed);
			else if (Nm == TEXT("career_hub")) CareerAt(EPFCScreen::Hub);
			else if (Nm == TEXT("career_matchday")) CareerAt(EPFCScreen::MatchChoice);
			else if (Nm == TEXT("career_squad")) { CareerAt(EPFCScreen::Squad); Car->Sel = 2; }
			else if (Nm == TEXT("career_player")) { CareerAt(EPFCScreen::PlayerCard); Car->SelPerson = S.Clubs[S.UserClub].Squad[0]; }
			else if (Nm == TEXT("career_tactics")) CareerAt(EPFCScreen::Tactics);
			else if (Nm == TEXT("career_table")) { CareerAt(EPFCScreen::Table); Car->TableDiv = S.Clubs[S.UserClub].Division; }
			else if (Nm == TEXT("career_fixtures")) CareerAt(EPFCScreen::Fixtures);
			else if (Nm == TEXT("career_transfers")) { CareerAt(EPFCScreen::Transfers); Car->TransferDiv = 2; Car->Sel = 1; }
			else if (Nm == TEXT("career_bid")) { CareerAt(EPFCScreen::TransferTarget); for (int32 c = 0; c < S.Clubs.Num(); ++c) if (c != S.UserClub && S.Clubs[c].Squad.Num()) { Car->SelPerson = S.Clubs[c].Squad[0]; break; } }
			else if (Nm == TEXT("career_academy")) CareerAt(EPFCScreen::Academy);
			else if (Nm == TEXT("career_scouting")) CareerAt(EPFCScreen::Scouting);
			else if (Nm == TEXT("career_prospects")) { CareerAt(EPFCScreen::Prospects); Car->Message.Reset(); }
			else if (Nm == TEXT("career_office")) CareerAt(EPFCScreen::Club);
			else if (Nm == TEXT("career_history")) CareerAt(EPFCScreen::History);
			else if (Nm == TEXT("career_offers")) CareerAt(EPFCScreen::Offers);
			else if (Nm == TEXT("career_message")) { CareerAt(EPFCScreen::Message); Car->Message = TEXT("Career saved."); Car->AfterMessage = EPFCScreen::Hub; }
		}
	}
	MenuShotT += Dt;
	const bool bMatch = Nm == TEXT("prematch") || Nm == TEXT("pause") || Nm == TEXT("result");
	const float Wait = bMatch ? 4.f : 1.6f;
	if (MenuShotT >= Wait && MenuShotT - Dt < Wait) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("menu_%02d_%s.png"), MenuShot, *Nm), false, false);
	if (MenuShotT >= Wait + 0.6f) { MenuShot++; MenuShotT = 0.f; }
}

// ------------------------------------------------------------------------------------------------ tick
void UPFFlow::Tick(float Dt, const FPFPadState& Pad)
{
	Time += Dt;
	// capture mode (-pfshots=N -pfshotgap=S): timed screenshots to Saved/Screenshots, then quit
	if (ShotsLeft > 0 && Time > NextShot)
	{
		NextShot = Time + ShotGap;
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("pf_%02d.png"), ShotIndex++), false, false);
		if (--ShotsLeft == 0) QuitAt = Time + 1.5f;
	}
	if (QuitAt > 0 && Time > QuitAt && WorldRef.IsValid()) { QuitAt = -1; UKismetSystemLibrary::QuitGame(WorldRef.Get(), nullptr, EQuitPreference::Quit, false); }
	if (MenuShot >= 0) MenuShotsTick(Dt);   // v0.11 -pfmenushots
	// test hooks (v0.10 HUD bug hunt): -pfbanner=SOME_TEXT (underscores for spaces) holds that banner up in the match (long-banner captures);
	// -pfscreen=main|options|friendly opens that menu screen (menu captures with -pfshots)
	{
		static FString TestBanner; static bool bRead = false;
		if (!bRead) { bRead = true; FParse::Value(FCommandLine::Get(), TEXT("pfbanner="), TestBanner); TestBanner.ReplaceCharInline(TEXT('_'), TEXT(' ')); FString Sc; if (FParse::Value(FCommandLine::Get(), TEXT("pfscreen="), Sc)) { Screen = Sc == TEXT("options") ? EPFScreen::Options : Sc == TEXT("friendly") ? EPFScreen::Friendly : EPFScreen::Main; Sel = 0; FParse::Value(FCommandLine::Get(), TEXT("pfsel="), Sel); } }
		if (!TestBanner.IsEmpty() && Screen == EPFScreen::Match && MatchActor) { MatchActor->Match.Banner = TestBanner; MatchActor->Match.BannerT = 1.f; }
	}
	const TArray<FPFClub>& C = PFWorld::Clubs();
	switch (Screen)
	{
	case EPFScreen::Title:
		if (Pad.pA || Pad.pStart) Go(EPFScreen::Main);
		break;
	case EPFScreen::Main:
	{
		TArray<FPFMenuItem> Items;
		Items.Add({ TEXT("CAREER"), nullptr, nullptr, [this]() { Go(EPFScreen::Career); if (UPFCareer* Car = UPFCareer::Get(this)) Car->Enter(); } });
		Items.Add({ TEXT("FRIENDLY MATCH"), nullptr, nullptr, [this]() { Go(EPFScreen::Friendly); } });
		Items.Add({ TEXT("OPTIONS"), nullptr, nullptr, [this]() { Go(EPFScreen::Options); } });
		Items.Add({ TEXT("QUIT"), nullptr, nullptr, [this]() { if (WorldRef.IsValid()) UKismetSystemLibrary::QuitGame(WorldRef.Get(), nullptr, EQuitPreference::Quit, false); } });
		MenuInput(Items, Sel, Pad);
		if (Pad.pB) Go(EPFScreen::Title);
		break;
	}
	case EPFScreen::Friendly:
	{
		TArray<FPFMenuItem> Items;
		const int32 N = C.Num();
		// v0.9.4: the two cyclers skip each other's club (a club can't play itself)
		Items.Add({ TEXT("HOME"), [this, &C]() { return C.IsValidIndex(FriendlyHome) ? C[FriendlyHome].Name : FString(); }, [this, N](int32 D) { FriendlyHome = (FriendlyHome + D + N) % N; if (FriendlyHome == FriendlyAway && N > 1) FriendlyHome = (FriendlyHome + D + N) % N; } });
		Items.Add({ TEXT("AWAY"), [this, &C]() { return C.IsValidIndex(FriendlyAway) ? C[FriendlyAway].Name : FString(); }, [this, N](int32 D) { FriendlyAway = (FriendlyAway + D + N) % N; if (FriendlyAway == FriendlyHome && N > 1) FriendlyAway = (FriendlyAway + D + N) % N; } });
		Items.Add({ TEXT("YOU PLAY"), [this]() { return FString(FriendlySide == 0 ? TEXT("HOME") : FriendlySide == 1 ? TEXT("AWAY") : TEXT("WATCH")); }, [this](int32 D) { FriendlySide = (FriendlySide + D + 3) % 3; } });
		Items.Add({ TEXT("KICK-OFF"), [this]() { return FString(FriendlyStage == 0 ? TEXT("3 PM") : FriendlyStage == 1 ? TEXT("EVENING") : TEXT("FLOODLIGHTS")); }, [this](int32 D) { FriendlyStage = (FriendlyStage + D + 3) % 3; } });
		Items.Add({ TEXT("HALF LENGTH"), [this]() { static const TCHAR* L[] = { TEXT("1.5 MIN"), TEXT("2.5 MIN"), TEXT("4 MIN"), TEXT("5 MIN") }; return FString(L[FriendlyLen % 4]); }, [this](int32 D) { FriendlyLen = (FriendlyLen + D + 4) % 4; SaveOptions(); } });   // v0.9.4: kept, as in Options
		Items.Add({ TEXT("PLAY"), nullptr, nullptr, [this]() { StartFriendly(); } });
		MenuInput(Items, Sel, Pad);
		if (Pad.pB) Go(EPFScreen::Main);
		break;
	}
	case EPFScreen::Match:
	{
		if (!MatchActor) break;
		FPFMatch& M = MatchActor->Match;
		CrowdMix(Dt, M);   // v0.10.3: the crowd bed follows the heat
		if (Pad.pStart) { bPause = !bPause; PauseSel = 0; }
		// v0.11.1: Back (Tab / View) cycles the camera presets during play, with a toast naming the new one
		if (Pad.pBack && !bPause && !bManageView) { CameraOpt = (CameraOpt + 1) % NumCameras; SaveOptions(); CamToastT = 2.5f; PlaySfx(TEXT("ui_move"), 0.5f); }
		CamToastT = FMath::Max(0.f, CamToastT - Dt);
		if (bPause)
		{
			TArray<FPFMenuItem> Items;
			Items.Add({ TEXT("RESUME"), nullptr, nullptr, [this]() { bPause = false; } });
			Items.Add({ TEXT("QUIT MATCH"), nullptr, nullptr, [this, &M]() { bPause = false; M.bQuit = true; M.bFinished = true; } });
			MenuInput(Items, PauseSel, Pad);
			if (Pad.pB) bPause = false;
			break;
		}
		FPFPadInput In;
		In.Move = Pad.Move; In.bSprint = Pad.bSprint;
		// v0.7 (owner): A pass, B shoot (hold for power), X cross, Y through ball, LB + B chip, LB on its own switches; right stick flicks = skills
		In.bPass = Pad.pA; In.bLob = Pad.pX; In.bThrough = Pad.pY; In.bSwitch = Pad.pLB;
		In.bPassHeld = Pad.bA; In.bThroughHeld = Pad.bY; In.bLobHeld = Pad.bX;   // v0.10: hold X to fill the cross bar   // v0.9.8: hold A / Y to fill the pass power bar
		In.bShootHeld = Pad.bB; In.bShootPressed = Pad.pB; In.bShootReleased = Pad.rB; In.bChipMod = Pad.bLB;
		In.bFeintL = Pad.pFlickL; In.bFeintR = Pad.pFlickR; In.Look = Pad.Look;   // v0.10: right stick up / down = set-piece height
		const int32 Sub = (bManageView && M.Highlight <= 0.f) ? 8 : 1;
		for (int32 k = 0; k < Sub && !M.bFinished; ++k) M.Tick(Dt, k == 0 ? In : FPFPadInput());
		// sounds (muted while a managed match runs at speed, except the big moments)
		TSet<FName> Played;
		for (FName N : M.Sfx)
		{
			if (N.IsNone() || Played.Contains(N)) continue;
			Played.Add(N);
			if (Sub > 1 && !N.ToString().StartsWith(TEXT("whistle")) && N != FName(TEXT("crowd_goal")) && N != FName(TEXT("net"))) continue;
			PlaySfx(N, N.ToString().StartsWith(TEXT("crowd")) ? 0.8f : 0.7f);
		}
		M.Sfx.Reset();
		if (M.bFinished)
		{
			auto Done = MatchDone; MatchDone = nullptr;
			if (Done) Done(M); else Go(EPFScreen::Result);
		}
		break;
	}
	case EPFScreen::Result:
		ScreenT += Dt;
		if (ScreenT > 1.f && (Pad.pA || Pad.pB || Pad.pStart)) Go(EPFScreen::Main);   // v0.9.4: a pass pressed at the whistle no longer skips it
		{
			// long playtests (-pfautopad): straight into the next friendly, new clubs, ground and kick-off time
			static const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("pfautopad"));
			static float ResT = 0; ResT += Dt;
			if (bAuto && ResT > 3.f && C.Num() > 1)
			{
				ResT = 0;
				FriendlyHome = FMath::RandRange(0, C.Num() - 1); FriendlyAway = (FriendlyHome + 1 + FMath::RandRange(0, C.Num() - 2)) % C.Num();
				FriendlyStage = FMath::RandRange(0, 2); FriendlySide = 0;
				StartFriendly();
			}
		}
		break;
	case EPFScreen::Options:
	{
		TArray<FPFMenuItem> Items;
		Items.Add({ TEXT("MUSIC"), nullptr, [this](int32 D) { MusicVol = FMath::Clamp(MusicVol + D, 0, 10); SaveOptions(); } });
		Items.Add({ TEXT("SOUND EFFECTS & CROWD"), nullptr, [this](int32 D) { SfxVol = FMath::Clamp(SfxVol + D, 0, 10); SaveOptions(); PlaySfx(TEXT("ui_select")); } });
		Items.Add({ TEXT("HALF LENGTH"), nullptr, [this](int32 D) { FriendlyLen = (FriendlyLen + D + 4) % 4; SaveOptions(); } });
		Items.Add({ TEXT("CAMERA"), nullptr, [this](int32 D) { CameraOpt = (CameraOpt + D + NumCameras) % NumCameras; SaveOptions(); ApplyCamera(); } });
		Items.Add({ TEXT("GAME SPEED"), nullptr, [this](int32 D) { SpeedOpt = (SpeedOpt + D + 3) % 3; SaveOptions(); } });
		Items.Add({ TEXT("BACK"), nullptr, nullptr, [this]() { Go(EPFScreen::Main); } });
		MenuInput(Items, Sel, Pad);
		if (Pad.pB) Go(EPFScreen::Main);
		break;
	}
	case EPFScreen::PreMatch:
		PreMatchT += Dt;
		if (Pad.pB && !MatchDone && ShotsLeft <= 0) { Go(EPFScreen::Friendly); break; }   // v0.9.4: back out of a friendly before kick-off
		if (Pad.pA || Pad.pStart || (MatchActor && MatchActor->Match.Setup.bWatchOnly && PreMatchT > 2.f) || ShotsLeft > 0 || ((FParse::Param(FCommandLine::Get(), TEXT("pfautopad")) || FCString::Strifind(FCommandLine::Get(), TEXT("pfrestart=")) != nullptr) && PreMatchT > 2.f)) { Go(EPFScreen::Match); PlaySfx(TEXT("whistle_short"), 0.7f); }
		break;
	case EPFScreen::Career:
		if (UPFCareer* Car = UPFCareer::Get(this)) Car->Tick(Dt, Pad);
		break;
	default: break;
	}
}

bool UPFFlow::MenuInput(TArray<FPFMenuItem>& Items, int32& S, const FPFPadState& Pad)
{
	if (!Items.Num()) return false;
	S = FMath::Clamp(S, 0, Items.Num() - 1);
	if (Pad.pDown) { S = (S + 1) % Items.Num(); PlaySfx(TEXT("ui_move"), 0.5f); }
	if (Pad.pUp) { S = (S - 1 + Items.Num()) % Items.Num(); PlaySfx(TEXT("ui_move"), 0.5f); }
	FPFMenuItem& It = Items[S];
	if (It.OnChange && (Pad.pLeft || Pad.pRight)) It.OnChange(Pad.pLeft ? -1 : 1);
	if (Pad.pA && It.bEnabled)
	{
		PlaySfx(TEXT("ui_select"), 0.6f);
		if (It.OnSelect) { It.OnSelect(); return true; }
		if (It.OnChange) It.OnChange(1);
	}
	return false;
}

// ------------------------------------------------------------------------------------------------ drawing
void UPFFlow::Text(UCanvas* C, const FString& S, float X, float Y, float Scale, FLinearColor Col, EPFAlign Align, bool bSquad)
{
	TextFont(C, bSquad ? FontSquad : FontScore, S, X, Y, Scale * U, Col, Align);
}

void UPFFlow::Tex(UCanvas* C, const FString& Path, float X, float Y, float W, float H, FLinearColor Tint)
{
	UTexture2D* T = GetTex(Path);
	if (!T) return;
	FCanvasTileItem It(FVector2D(FMath::RoundToFloat(X), FMath::RoundToFloat(Y)), T->GetResource(), FVector2D(FMath::RoundToFloat(W), FMath::RoundToFloat(H)), Tint);
	It.BlendMode = SE_BLEND_Translucent;
	C->DrawItem(It);
}

void UPFFlow::Box(UCanvas* C, float X, float Y, float W, float H, FLinearColor Col)
{
	FCanvasTileItem It(FVector2D(X, Y), GWhiteTexture, FVector2D(W, H), Col);
	It.BlendMode = SE_BLEND_Translucent;
	C->DrawItem(It);
}

// v0.11: every menu stands on the ISS Deluxe backdrop - the blue grid tile of the owner's title-screen kit, a royal glow
// from the top, faint scanlines and the gold ball as a watermark (the old broadcast photo plates are no longer drawn)
void UPFFlow::DrawBackground(UCanvas* C, float Dim)
{
	BeginLayout(C);
	Box(C, 0, 0, C->ClipX, C->ClipY, FLinearColor(0.012f, 0.025f, 0.1f, 1));
	if (UTexture2D* T = GetTex(TEXT("GameData/UI/nov28/bg_grid.png")))
	{
		const float TS = FMath::Max(64.f, FMath::RoundToFloat(192.f * MU));
		for (float Y = 0; Y < C->ClipY; Y += TS) for (float X = 0; X < C->ClipX; X += TS) TexUV(C, T, X, Y, TS, TS, 0, 0, T->GetSizeX(), T->GetSizeY(), FLinearColor(1, 1, 1, 0.85f));
	}
	const int32 Bands = 24;
	for (int32 i = 0; i < Bands; ++i)
	{
		const float F = i / (float)(Bands - 1), Y0 = FMath::RoundToFloat(C->ClipY * i / Bands), Y1 = FMath::RoundToFloat(C->ClipY * (i + 1) / Bands);
		Box(C, 0, Y0, C->ClipX, Y1 - Y0, FLinearColor(0.1f, 0.25f, 0.85f, 0.3f * (1.f - F) * (1.f - F)));
		Box(C, 0, Y0, C->ClipX, Y1 - Y0, FLinearColor(0.f, 0.f, 0.02f, 0.5f * F * F));
	}
	const float Step = FMath::Max(3.f, FMath::RoundToFloat(3.f * MU)), LH = FMath::Max(1.f, FMath::RoundToFloat(MU));
	for (float Y = 0; Y < C->ClipY; Y += Step) Box(C, 0, Y, C->ClipX, LH, FLinearColor(0, 0, 0, 0.12f));
	DTex(C, TEXT("title_ball"), 1440, 600, 560, 560, FLinearColor(1, 1, 1, 0.06f));
	if (Dim > 0) Box(C, 0, 0, C->ClipX, C->ClipY, FLinearColor(0, 0, 0, Dim));
}

void UPFFlow::DrawTitle(UCanvas* C)
{
	DrawBackground(C);
	const float Bob = FMath::Sin(Time * 2.f) * 6.f;
	DTex(C, TEXT("vfx_speed"), 40, 250, 920, 402, FLinearColor(1, 1, 1, 0.35f));
	DTex(C, TEXT("title_flame"), 210, 300, 1500, 391, FLinearColor(1, 1, 1, 0.95f));
	DTex(C, TEXT("title_ball"), 1440, 150 + Bob, 330, 330);
	// the game's own name (v0.11: kept as "Proper Football"; SUPERSTAR 96 is the art pack's name, not the game's)
	DText(C, TEXT("PROPER"), 960 + 4, 236 + 6, 1.25f, FLinearColor(0, 0, 0, 0.45f), EPFAlign::Center, EPFFont::Gold);
	DText(C, TEXT("PROPER"), 960, 236, 1.25f, FLinearColor::White, EPFAlign::Center, EPFFont::Gold);
	DText(C, TEXT("FOOTBALL"), 960 + 4, 352 + 6, 1.25f, FLinearColor(0, 0, 0, 0.45f), EPFAlign::Center, EPFFont::Gold);
	DText(C, TEXT("FOOTBALL"), 960, 352, 1.25f, FLinearColor::White, EPFAlign::Center, EPFFont::Gold);
	DTex(C, TEXT("chrome_ribbon"), 460, 500, 1000, 200);
	DTextV(C, TEXT("ENGLISH FOOTBALL - EVERY TIER - NO END"), 960, 560, 80, 0.75f, FLinearColor::White, EPFAlign::Center);
	if (FMath::Fmod(Time, 1.f) < 0.65f)
	{
		const float W = DMeasure(TEXT("PRESS START"), 1.f) + 90;
		DTexFit(C, TEXT("pad_st"), 960 - W * 0.5f, 780, 80, 48);
		DTextV(C, TEXT("PRESS START"), 960 - W * 0.5f + 90, 780, 48, 1.f, FLinearColor(1.f, 0.85f, 0.25f));
	}
	static const FString Ver = []() { FString V = TEXT("0.9.4"); GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), V, GGameIni); return TEXT("V") + V; }();   // v0.9.4: was a fixed "v0.1.0"
	DText(C, Ver, 1880, 1030, 0.5f, FLinearColor(0.6f, 0.7f, 0.9f), EPFAlign::Right);
	DText(C, TEXT("1 PLAYER  -  92 CLUBS  -  4 DIVISIONS"), 40, 1030, 0.5f, FLinearColor(0.6f, 0.7f, 0.9f));
}

void UPFFlow::DrawMatchHUD(UCanvas* C, const FPFMatch& M)
{
	const float W = C->ClipX, H = C->ClipY;
	const bool bNew = !FPFMatch::bOldAtmos;   // v0.10.3: -pfoldatmos draws the v0.10.2 HUD
	// v0.10 bug fix (owner's screenshots: the band and the radar sat over players near the bottom): who is on screen
	// behind a part of the HUD - a man's body runs from his head to his feet (66 sprite pixels), the ball is a point
	auto Behind = [&](float X0, float Y0, float X1, float Y1)
	{
		for (int32 i = 0; i < M.HeadScreen.Num(); ++i)
		{
			const FVector2D Hs = M.HeadScreen[i];
			if (Hs.X < -1e8f) continue;
			if (Hs.X > X0 - 10 * U && Hs.X < X1 + 10 * U && Hs.Y + 66.f * M.DrawSpriteScale > Y0 && Hs.Y < Y1) return true;
		}
		return false;
	};
	const bool bPad = M.Human >= 0 && !M.Setup.bWatchOnly && M.P.IsValidIndex(M.Human);
	// radar: v0.10 36% of the width standing up out of the band (19% of the height); v0.10.3 (screenshot fix 7, ISS 10%
	// of the height): 12.5% of the height, up to 31% of the width; it fades when someone on the pitch is behind it
	auto DrawRadar = [&]()
	{
		const float MW = bNew ? FMath::RoundToFloat(FMath::Min(W * 0.31f, H * 0.125f / 0.25f)) : FMath::RoundToFloat(W * 0.36f);
		const float MH = bNew ? FMath::RoundToFloat(H * 0.125f) : FMath::RoundToFloat(MW * 0.3f);
		const float MX = FMath::RoundToFloat(W * 0.5f - MW * 0.5f), MY = H - MH - 8 * U;
		const bool bBehind = Behind(MX, MY, MX + MW, MY + MH);
		const float Al = bBehind ? 0.3f : 1.f;
		const float Ad = bBehind ? 0.8f : 1.f;   // v0.10 bug fix: the dots stay readable when the box fades (they went to 0.3 with it)
		Box(C, MX, MY, MW, MH, FLinearColor(0.5f, 0.5f, 0.55f, 0.55f * Al));
		const FLinearColor Ln(1, 1, 1, 0.7f * Al);
		const float Lw = FMath::Max(1.f, FMath::RoundToFloat(2 * U));
		auto RS = [&](float WX, float WY) { return FVector2D(MX + (WX / 105.f + 0.5f) * MW, MY + (0.5f - WY / 68.f) * MH); };
		Box(C, MX, MY, MW, Lw, Ln); Box(C, MX, MY + MH - Lw, MW, Lw, Ln); Box(C, MX, MY, Lw, MH, Ln); Box(C, MX + MW - Lw, MY, Lw, MH, Ln);
		Box(C, MX + MW * 0.5f - Lw * 0.5f, MY, Lw, MH, Ln);
		{ const FVector2D A = RS(-9.15f, 9.15f), B = RS(9.15f, -9.15f); Box(C, A.X, A.Y, B.X - A.X, Lw, Ln); Box(C, A.X, B.Y - Lw, B.X - A.X, Lw, Ln); Box(C, A.X, A.Y, Lw, B.Y - A.Y, Ln); Box(C, B.X - Lw, A.Y, Lw, B.Y - A.Y, Ln); }   // the centre circle, square at this size
		for (int32 g = -1; g <= 1; g += 2)
		{
			const FVector2D A = RS(g * 52.5f, 20.15f), B = RS(g * (52.5f - 16.5f), -20.15f);
			const float X0 = FMath::Min(A.X, B.X), X1 = FMath::Max(A.X, B.X);
			Box(C, X0, A.Y, X1 - X0, Lw, Ln); Box(C, X0, B.Y - Lw, X1 - X0, Lw, Ln); Box(C, g < 0 ? X1 - Lw : X0, A.Y, Lw, B.Y - A.Y, Ln);
		}
		const float Dd = FMath::Max(3.f, FMath::RoundToFloat((bNew ? 5 : 6) * U));
		const bool bBlink = FMath::Fmod(M.MatchClock * 60.f, 0.5f) < 0.3f;
		for (const FPFPlayer& Pl : M.P)
		{
			if (Pl.bSentOff) continue;
			const FVector2D S = RS(Pl.Pos.X, Pl.Pos.Y);
			if (bPad && Pl.Index == M.Human && bBlink) Box(C, S.X - Dd * 0.5f - Lw, S.Y - Dd * 0.5f - Lw, Dd + 2 * Lw, Dd + 2 * Lw, FLinearColor(1, 1, 1, Ad));
			else if (bBehind) Box(C, S.X - Dd * 0.5f - 1.f, S.Y - Dd * 0.5f - 1.f, Dd + 2.f, Dd + 2.f, FLinearColor(0, 0, 0, 0.5f));   // a dark edge over the pitch
			Box(C, S.X - Dd * 0.5f, S.Y - Dd * 0.5f, Dd, Dd, Pl.Team == 0 ? FLinearColor(0.25f, 0.45f, 1.f, Ad) : FLinearColor(1.f, 0.25f, 0.2f, Ad));
		}
		const FVector2D Bs = RS(M.Ball.Pos.X, M.Ball.Pos.Y);
		if (bBehind) Box(C, Bs.X - Dd * 0.4f - 1.f, Bs.Y - Dd * 0.4f - 1.f, Dd * 0.8f + 2.f, Dd * 0.8f + 2.f, FLinearColor(0, 0, 0, 0.5f));
		Box(C, Bs.X - Dd * 0.4f, Bs.Y - Dd * 0.4f, Dd * 0.8f, Dd * 0.8f, FLinearColor(1, 1, 1, Ad));
	};
	// v0.10 goal show: during the replay only the REPLAY tag (and the fade) are drawn (PFPresent.cpp); v0.10.3 (ISS) the
	// radar stays on through the replay
	// the scale Text() really draws at (half-pixel steps) and the width of a string in the score font at it
	auto TextSc = [&](float Scale) { return FMath::Max(1.f, FMath::RoundToFloat(Scale * U * 2.f)) / 2.f; };
	auto TextW = [&](const FString& S, float Scale) { return FontScore.Tex ? FontScore.Measure(S, TextSc(Scale)) : S.Len() * 20.f * Scale * U; };
	float HudA = 1.f;   // v0.10.3: the top-left score fades when a player runs under it
	auto Outlined = [&](const FString& S, float TX, float TY, float Sc, FLinearColor Col, EPFAlign Al)
	{
		const float O = FMath::Max(1.f, FMath::RoundToFloat(2 * U));
		for (int32 k = 0; k < 4; ++k) Text(C, S, TX + (k == 0 ? -O : k == 1 ? O : 0.f), TY + (k == 2 ? -O : k == 3 ? O : 0.f), Sc, FLinearColor(0.05f, 0.04f, 0.1f, 0.95f * HudA), Al);
		Text(C, S, TX, TY, Sc, FLinearColor(Col.R, Col.G, Col.B, Col.A * HudA), Al);
	};
	// v0.10.3 (P1.7) half-time: after the 2 s band the HUD goes; the players walk off, fade to black, the first half's stats
	if (bNew && M.Phase == EPFPhase::HalfTime && M.PhaseTime() >= 2.f)
	{
		const float Pt = M.PhaseTime();
		const float Fa = FMath::Clamp((Pt - 6.f) / 0.5f, 0.f, 1.f);
		if (Fa > 0.f) Box(C, 0, 0, W, H, FLinearColor(0.f, 0.f, 0.f, Fa * 0.82f));
		if (Pt >= 6.5f) DrawMatchStats(C, M, TEXT("HALF TIME"), FMath::Clamp((Pt - 6.5f) / 0.3f, 0.f, 1.f));
		return;
	}
	// v0.10 (ISS layout, fable advice v2 section 8): top-left straight on the grass, no box - badge, code under it, the
	// score in yellow with a dark edge, badge, code
	const float X = 36 * U, Y = 24 * U;
	if (bNew && Behind(X - 10 * U, Y - 10 * U, X + 300 * U, Y + 80 * U)) HudA = 0.7f;   // v0.10.3 (screenshot fix 6); 0.7 since the plate (play test N01: at 0.35 it was unreadable)
	// v0.10.3 (play test E02: "1-0 sits over the TURBO board"): a dark translucent plate with rounded (stepped) corners behind
	// the badges and the score, like the bottom name band's
	if (bNew)
	{
		const float PX0 = X - 14 * U, PY0 = Y - 10 * U, PW = 320 * U, PH = 98 * U, Rr = FMath::Max(2.f, FMath::RoundToFloat(6 * U));
		const FLinearColor Pc(0.02f, 0.03f, 0.08f, HudA < 1.f ? 0.8f : 0.86f);   // v0.10.5 (play test B3: a player and an ad board showed through between the digits)
		Box(C, PX0 + Rr, PY0, PW - 2 * Rr, PH, Pc);
		Box(C, PX0, PY0 + Rr, Rr, PH - 2 * Rr, Pc); Box(C, PX0 + PW - Rr, PY0 + Rr, Rr, PH - 2 * Rr, Pc);
	}
	Tex(C, M.Setup.Home.BadgePath, X, Y, 48 * U, 48 * U, FLinearColor(1, 1, 1, HudA));
	Outlined(M.Setup.Home.Short, X + 24 * U, Y + 52 * U, 0.6f, FLinearColor::White, EPFAlign::Center);
	// v0.10.3 (play test E06: the GOAL banner showed the old score for a few frames, and the HUD still read 1-1 under "GOAL"):
	// the score is the new one from the moment the ball crosses the line (the card in the middle shows it at once too)
	const bool bScoreWas = !bNew && M.GoalT >= 0.f && M.GoalT < FPFMatch::GoalScore0 + 0.3f;
	Outlined(FString::Printf(TEXT("%d - %d"), bScoreWas ? M.GoalScoreWas[0] : M.Score[0], bScoreWas ? M.GoalScoreWas[1] : M.Score[1]), X + 142 * U, Y + 6 * U, 1.3f, FLinearColor(1.f, 0.88f, 0.2f), EPFAlign::Center);
	Tex(C, M.Setup.Away.BadgePath, X + 236 * U, Y, 48 * U, 48 * U, FLinearColor(1, 1, 1, HudA));
	Outlined(M.Setup.Away.Short, X + 260 * U, Y + 52 * U, 0.6f, FLinearColor::White, EPFAlign::Center);
	// v0.9.2 (owner: "overall of the players, overall of the teams ... who's good, who sucks"): team ratings, small, under
	// the score; each player's rating over his head (red under 55, amber to 69, green 70 and up)
	// v0.10.3 (screenshot fixes 1, 6): both now live on the pre-match card and the name band only (a 12 px number over a
	// man read as a bug, and "57 OVR 68" was drawn across a player running under the score)
	auto RCol = [](int32 R) { return R >= 70 ? FLinearColor(0.45f, 1.f, 0.45f) : R >= 55 ? FLinearColor(1.f, 0.8f, 0.3f) : FLinearColor(1.f, 0.38f, 0.32f); };
	if (!bNew)
	{
		const int32 H0 = M.TeamOverall(0), A0 = M.TeamOverall(1);
		// v0.10 bug fix (1280x720: "73OVR67"): text snaps to half-pixel scales, so small text is relatively bigger on a
		// small screen and the three fixed positions ran together; the numbers now sit off the measured "OVR"
		const float Gap = FMath::Max(6.f, 8 * U), Half = TextW(TEXT("OVR"), 0.5f) * 0.5f;
		Outlined(TEXT("OVR"), X + 142 * U, Y + 56 * U, 0.5f, FLinearColor(0.8f, 0.82f, 0.9f), EPFAlign::Center);
		Outlined(FString::FromInt(H0), X + 142 * U - Half - Gap, Y + 56 * U, 0.5f, RCol(H0), EPFAlign::Right);
		Outlined(FString::FromInt(A0), X + 142 * U + Half + Gap, Y + 56 * U, 0.5f, RCol(A0), EPFAlign::Left);
	}
	HudA = 1.f;
	// v0.10 goal show: during the replay only the REPLAY tag (and the fade) are drawn (PFPresent.cpp); v0.10.3 (ISS) the
	// radar stays on through the replay, and (play test E13) so does the score above, so the replay reads as the payoff
	if (M.InReplay()) { if (bNew) DrawRadar(); float Ny = 0.f; PFPresent::DrawGoalOverlay(C, M, U, Ny); return; }
	// the clock, top-right, with a small clock face
	{
		const int32 Min = FMath::FloorToInt(M.MatchClock), Sec = FMath::FloorToInt(FMath::Fmod(M.MatchClock, 1.f) * 60.f);
		const float CX = W - 40 * U, CY = Y + 8 * U, R = 15 * U, O = FMath::Max(1.f, FMath::RoundToFloat(3 * U));
		FString Clk = FString::Printf(TEXT("%02d:%02d"), Min, Sec);
		FLinearColor ClkCol = FLinearColor::White;
		if (bNew)
		{
			// v0.10.4 (play test N03: "two clocks", a 1:02 count-down over a 27' minute tag that meant different things):
			// one clock, the match time counting up like a broadcast. It stops at 45:00 / 90:00 and the hidden added time
			// shows beside it as "+N" in orange, blinking; the last 10 real seconds of normal time are red.
			const float MC = M.MatchClock;   // already held at 45:00 / 90:00 through added time
			Clk = FString::Printf(TEXT("%02d:%02d"), FMath::FloorToInt(MC), FMath::FloorToInt(FMath::Fmod(MC, 1.f) * 60.f));
			const FLinearColor Red(1.f, 0.35f, 0.1f), Orange(1.f, 0.55f, 0.2f);
			const int32 L = FMath::CeilToInt(M.ClockLeft());
			if (M.InAddedTime())
			{
				const FString Ml = M.MinuteLabel();   // "90+2'"
				int32 Plus = 0; if (Ml.FindChar(TCHAR('+'), Plus)) Clk += TEXT(" ") + Ml.Mid(Plus).LeftChop(1);
				ClkCol = FMath::Fmod(M.AtmosTime, 0.5f) < 0.3f ? Orange : FLinearColor(1.f, 0.55f, 0.2f, 0.45f);
			}
			else if (L <= 10 && M.Phase != EPFPhase::PreKick) ClkCol = Red;
		}
		Outlined(Clk, CX, CY, 1.1f, ClkCol, EPFAlign::Right);
		// v0.10 bug fix: the face sat a fixed 170 px left of the edge, a wide gap from the smaller 720p digits
		const float IX = CX - TextW(Clk, 1.1f) - R - O - 14 * U, IY = CY + FontScore.Line * TextSc(1.1f) * 0.5f;
		Box(C, IX - R - O, IY - R - O, 2 * (R + O), 2 * (R + O), FLinearColor(0.05f, 0.04f, 0.1f, 0.9f));
		Box(C, IX - R, IY - R, 2 * R, 2 * R, FLinearColor(0.95f, 0.95f, 0.98f, 1.f));
		Box(C, IX - O * 0.5f, IY - R * 0.8f, O, R * 0.8f, FLinearColor(0.1f, 0.1f, 0.2f, 1.f));
		Box(C, IX, IY - O * 0.5f, R * 0.6f, O, FLinearColor(0.1f, 0.1f, 0.2f, 1.f));
	}
	// v0.10 bug fix (owner's screenshots: "63" over every head): the rating sat on top of the controlled man's cursor and
	// the ball in a thrower's hands, and twenty-two numbers cluttered the pitch. Now only the controlled man, the man on
	// the ball and the man the pass bar picks carry one, stacked above the cursor; none in the goal show. The bars over
	// the head stack above the rating (TagTop).
	const bool bPadMan = M.Human >= 0 && !M.Setup.bWatchOnly && M.P.IsValidIndex(M.Human);
	const float SS = M.DrawSpriteScale;
	const float TagH = FontSquad.Tex ? FontSquad.Line * FMath::Max(1.f, FMath::RoundToFloat(0.55f * U * 2.f)) / 2.f : 16 * U;
	auto TagTop = [&](int32 i) -> float
	{
		// the cursor's top is 18 sprite pixels over his head (bobbing 2 more); the tag sits a little above it
		const FVector2D Hs = M.HeadScreen[i];
		const bool bCursor = bPadMan && i == M.Human && !M.P[i].bSentOff;
		return Hs.Y - (bCursor ? 21.f : 3.f) * SS;
	};
	// v0.11.4 (owner: "show the overalls over their heads again"): over every man, in play and at restarts
	const bool bRatingsNow = bNew && M.GoalT < 0.f && (M.Phase == EPFPhase::Play || M.Phase == EPFPhase::Out || M.Phase == EPFPhase::Restart || M.Phase == EPFPhase::PreKick);
	auto ShowRating = [&](int32 i) { return bRatingsNow || (!bNew && M.GoalT < 0.f && ((bPadMan && i == M.Human) || i == M.Ball.Owner || (M.bPassCharging && i == M.PassPick))); };   // v0.10.3: off in matches (screenshot fix 1)
	for (int32 i = 0; i < M.P.Num() && i < M.HeadScreen.Num() && !bDotsNow; ++i)   // v0.9.4: not over the manage view's dots
	{
		const FVector2D Hs = M.HeadScreen[i];
		if (Hs.X < -1e8f || M.P[i].bSentOff || !ShowRating(i)) continue;
		const int32 R = M.P[i].Setup.Stats.Overall(M.P[i].bKeeper);
		Text(C, FString::Printf(TEXT("%d"), R), Hs.X, TagTop(i) - TagH, 0.55f, RCol(R), EPFAlign::Center, true);
	}
	// where a bar over a man's head goes: above his rating (or the cursor)
	auto BarY = [&](int32 i, float BH) { return FMath::RoundToFloat(TagTop(i) - (ShowRating(i) ? TagH + 2 * U : 0.f) - 4 * U - BH); };
	// v0.9.8 pass power bar, over the controlled player while A / Y is held: three bands (a tap: the nearest man that way;
	// medium; long and driven), ticks where they meet; green for a pass, cyan for a through ball
	if (M.bPassCharging && M.Human >= 0 && M.HeadScreen.IsValidIndex(M.Human) && M.HeadScreen[M.Human].X > -1e8f && !bDotsNow && !M.Setup.bWatchOnly)
	{
		const FVector2D Hs = M.HeadScreen[M.Human];
		const float BW = FMath::RoundToFloat(72 * U), BH = FMath::RoundToFloat(10 * U), Px = FMath::Max(1.f, FMath::RoundToFloat(2 * U));
		const float X0 = FMath::RoundToFloat(Hs.X - BW * 0.5f), Y0 = BarY(M.Human, BH);
		const bool bCross = M.bPassChargeLob;   // v0.10: X's cross bar (orange): low / head height / high and long
		const float T1 = FPFMatch::PassTapT / M.BarFullT(), T2 = (bCross ? FPFMatch::CrossMidT : 0.28f) / M.BarFullT();
		const float Ch = FMath::Clamp(M.PassCharge, 0.f, 1.f);
		const bool bThru = M.bPassChargeThrough && !bCross;
		FLinearColor Band = Ch < T1 ? (bThru ? FLinearColor(0.55f, 0.95f, 1.f) : FLinearColor(0.55f, 1.f, 0.45f))
			: Ch < T2 ? (bThru ? FLinearColor(0.3f, 0.75f, 1.f) : FLinearColor(1.f, 0.88f, 0.25f)) : (bThru ? FLinearColor(0.35f, 0.45f, 1.f) : FLinearColor(1.f, 0.45f, 0.2f));
		if (bCross) Band = Ch < T1 ? FLinearColor(1.f, 0.8f, 0.45f) : Ch < T2 ? FLinearColor(1.f, 0.6f, 0.15f) : FLinearColor(0.95f, 0.32f, 0.1f);
		Box(C, X0 - Px, Y0 - Px, BW + 2 * Px, BH + 2 * Px, FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Box(C, X0, Y0, BW, BH, FLinearColor(0.08f, 0.1f, 0.16f, 0.9f));
		Box(C, X0, Y0, FMath::RoundToFloat(BW * FMath::Max(Ch, 0.04f)), BH, Band);
		Box(C, X0, Y0, FMath::RoundToFloat(BW * FMath::Max(Ch, 0.04f)), Px, FLinearColor(1.f, 1.f, 1.f, 0.35f));   // top highlight
		Box(C, FMath::RoundToFloat(X0 + BW * T1), Y0, Px, BH, FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Box(C, FMath::RoundToFloat(X0 + BW * T2), Y0, Px, BH, FLinearColor(0.f, 0.f, 0.f, 0.85f));
	}
	// v0.10 set pieces: over the taker, the bar (the pass bar's look, in orange) and a three-step height meter beside it;
	// a line of the controls under the minimap's top edge
	if (M.bSPAim && M.Human >= 0 && M.HeadScreen.IsValidIndex(M.Human) && M.HeadScreen[M.Human].X > -1e8f && !bDotsNow && !M.Setup.bWatchOnly)
	{
		const FVector2D Hs = M.HeadScreen[M.Human];
		const bool bThrow = M.SetPieceKind() == EPFRestart::ThrowIn;
		const float BW = FMath::RoundToFloat(72 * U), BH = FMath::RoundToFloat(10 * U), Px = FMath::Max(1.f, FMath::RoundToFloat(2 * U));
		const float X0 = FMath::RoundToFloat(Hs.X - BW * 0.5f), Y0 = BarY(M.Human, BH);
		const float Ch = FMath::Clamp(M.SPCharge, 0.f, 1.f);
		const FLinearColor Fill = Ch < 0.5f ? FLinearColor(1.f, 0.78f, 0.2f) : Ch < 0.85f ? FLinearColor(1.f, 0.55f, 0.1f) : FLinearColor(1.f, 0.3f, 0.12f);
		Box(C, X0 - Px, Y0 - Px, BW + 2 * Px, BH + 2 * Px, FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Box(C, X0, Y0, BW, BH, FLinearColor(0.08f, 0.1f, 0.16f, 0.9f));
		if (M.bSPCharging) { Box(C, X0, Y0, FMath::RoundToFloat(BW * FMath::Max(Ch, 0.04f)), BH, Fill); Box(C, X0, Y0, FMath::RoundToFloat(BW * FMath::Max(Ch, 0.04f)), Px, FLinearColor(1.f, 1.f, 1.f, 0.35f)); }
		if (M.SetPieceKind() == EPFRestart::Penalty || M.bSPShot) Box(C, FMath::RoundToFloat(X0 + BW * 0.8f), Y0, Px, BH, FLinearColor(1.f, 0.2f, 0.15f, 0.95f));   // past here it can fly over
		if (!bThrow)
		{
			// LOW / MED / HIGH: three steps rising to the right of the bar, lit up to the chosen one
			const float SX = X0 + BW + 8 * U, SW = FMath::RoundToFloat(7 * U);
			for (int32 k = 0; k < 3; ++k)
			{
				const float SH = FMath::RoundToFloat((6 + 6 * k) * U), XX = FMath::RoundToFloat(SX + k * (SW + 3 * U)), YY = Y0 + BH - SH;
				Box(C, XX - Px, YY - Px, SW + 2 * Px, SH + 2 * Px, FLinearColor(0.f, 0.f, 0.f, 0.85f));
				Box(C, XX, YY, SW, SH, k <= M.SPHeight ? FLinearColor(1.f, 0.55f, 0.08f) : FLinearColor(0.2f, 0.22f, 0.28f, 0.9f));
			}
			static const TCHAR* HN[3] = { TEXT("LOW"), TEXT("MED"), TEXT("HIGH") };
			const FString Lbl = M.bSPShot ? FString::Printf(TEXT("SHOT  %s"), HN[FMath::Clamp(M.SPHeight, 0, 2)]) : FString(HN[FMath::Clamp(M.SPHeight, 0, 2)]);
			Text(C, Lbl, Hs.X, Y0 - TagH - 4 * U, 0.55f, FLinearColor(1.f, 0.75f, 0.3f), EPFAlign::Center, true);
		}
		const FString Help = bThrow ? FString(TEXT("STICK AIM    TAP A SHORT    HOLD A LONGER"))
			: M.SetPieceKind() == EPFRestart::Penalty ? FString(TEXT("STICK AIM    Y / X HEIGHT    HOLD B POWER"))
			: FString(TEXT("STICK AIM    Y / X HEIGHT    HOLD B POWER    TAP A SHORT"));
		const float HW = 760 * U, HY = 120 * U;   // top centre: the ground below the taker stays clear
		Box(C, W * 0.5f - HW * 0.5f, HY, HW, 36 * U, FLinearColor(0.02f, 0.04f, 0.14f, 0.75f));
		Text(C, Help, W * 0.5f, HY + 8 * U, 0.6f, FLinearColor(1.f, 0.8f, 0.4f), EPFAlign::Center, true);
	}
	// banner
	if (bNew && M.BannerT > 0 && !M.Banner.IsEmpty() && !(M.GoalT >= 0.f && M.Banner == TEXT("GOAL!")))
	{
		// v0.10.3 (fable_iss_advice_v3 P1.6, ISS): a full-width translucent band, 8% of the screen high, centred 38% down;
		// the letters fly in from the right 40 ms apart; FOUL and the cards flash between two colours at 2 Hz
		const float BH = FMath::RoundToFloat(H * 0.08f), BY = FMath::RoundToFloat(H * 0.38f - BH * 0.5f);
		const float In = FMath::Clamp(M.BannerAge / 0.12f, 0.f, 1.f), Out = FMath::Clamp(M.BannerT / 0.15f, 0.f, 1.f);
		const float BA = FMath::Min(In, Out);
		Box(C, 0, BY, W, BH, FLinearColor(0.55f, 0.65f, 0.85f, 0.45f * BA));
		Box(C, 0, BY, W, FMath::Max(1.f, 2 * U), FLinearColor(1.f, 1.f, 1.f, 0.35f * BA));
		Box(C, 0, BY + BH - FMath::Max(1.f, 2 * U), W, FMath::Max(1.f, 2 * U), FLinearColor(0.1f, 0.12f, 0.3f, 0.35f * BA));
		float Big = 1.4f;
		while (Big > 0.6f && TextW(M.Banner, Big) > W - 120 * U) Big -= 0.2f;
		const bool bFlashy = M.Banner.StartsWith(TEXT("FOUL")) || M.Banner.Contains(TEXT("CARD")) || M.Banner.StartsWith(TEXT("PENALTY"));
		const bool bPhase = FMath::Fmod(M.BannerAge, 0.5f) < 0.25f;
		FLinearColor Face = FLinearColor(1.f, 0.92f, 0.45f);
		if (bFlashy) Face = bPhase ? FLinearColor(1.f, 0.25f, 0.25f) : FLinearColor(0.78f, 0.35f, 1.f);
		const float TotalW = TextW(M.Banner, Big);
		const float TY = BY + BH * 0.5f - FontScore.Line * TextSc(Big) * 0.5f;
		float Cx = W * 0.5f - TotalW * 0.5f;
		for (int32 i = 0; i < M.Banner.Len(); ++i)
		{
			const FString Ch = M.Banner.Mid(i, 1);
			const float Cw = TextW(M.Banner.Left(i + 1), Big) - TextW(M.Banner.Left(i), Big);
			// v0.10.5 (play test B14: "GOAL KICK" read "GOAL" alone for two frames): that one's letters land right to left
			const int32 Order = M.Banner.StartsWith(TEXT("GOAL K")) ? M.Banner.Len() - 1 - i : i;
			const float A = FMath::Clamp((M.BannerAge - 0.04f * Order) / 0.16f, 0.f, 1.f);
			if (A > 0.f && Ch != TEXT(" "))
			{
				const float Fly = FMath::Square(1.f - A) * W * 0.6f;
				Outlined(Ch, Cx + Fly, TY, Big, FLinearColor(Face.R, Face.G, Face.B, A * Out), EPFAlign::Left);
			}
			Cx += Cw;
		}
	}
	// SAVE! in small letters over the keeper for 0.8 s (ISS shows no banner at a save; our box covered the players)
	if (bNew && M.SaveTagT > 0.f && M.HeadScreen.IsValidIndex(M.SaveTagBy) && M.HeadScreen[M.SaveTagBy].X > -1e8f && M.GoalT < 0.f)
	{
		const FVector2D Hs = M.HeadScreen[M.SaveTagBy];
		const float A = FMath::Clamp(M.SaveTagT / 0.2f, 0.f, 1.f), Rise = (0.8f - M.SaveTagT) * 30.f * U;
		Outlined(TEXT("SAVE!"), Hs.X, Hs.Y - 34 * U - Rise, 0.7f, FLinearColor(1.f, 0.9f, 0.35f, A), EPFAlign::Center);
	}
	// v0.10.3 (P1.7) full time: after the FULL TIME band, the score in big digits on the band for 2 s
	if (bNew && M.Phase == EPFPhase::FullTime && M.PhaseTime() >= 3.f && M.PhaseTime() < 5.f)
	{
		const float BH = FMath::RoundToFloat(H * 0.12f), BY = FMath::RoundToFloat(H * 0.38f - BH * 0.5f);
		Box(C, 0, BY, W, BH, FLinearColor(0.55f, 0.65f, 0.85f, 0.45f));
		const float SPx = FMath::RoundToFloat(H * 0.08f / 7.f), Gap = 9.f * SPx, Yc = BY + BH * 0.5f;
		const FLinearColor Face(1, 1, 1, 1), Side(0.12f, 0.3f, 0.85f, 1.f), Sh(0, 0, 0.1f, 0.7f);
		PFPresent::PixelText(C, TEXT("-"), W * 0.5f + SPx * 0.5f, Yc - 3.5f * SPx, SPx, Face, Side, Sh);
		PFPresent::PixelText(C, FString::FromInt(M.Score[0]), W * 0.5f - Gap, Yc - 3.5f * SPx, SPx, Face, Side, Sh);
		PFPresent::PixelText(C, FString::FromInt(M.Score[1]), W * 0.5f + Gap, Yc - 3.5f * SPx, SPx, Face, Side, Sh);
		Tex(C, M.Setup.Home.BadgePath, W * 0.5f - Gap - 140 * U, Yc - 40 * U, 80 * U, 80 * U);
		Tex(C, M.Setup.Away.BadgePath, W * 0.5f + Gap + 60 * U, Yc - 40 * U, 80 * U, 80 * U);
	}
	if (!bNew && M.BannerT > 0 && !M.Banner.IsEmpty() && !(M.GoalT >= 0.f && M.Banner == TEXT("GOAL!")))   // v0.10: the goal show draws its own letters
	{
		float Big = M.Banner == TEXT("GOAL!") ? 3.f : 1.4f;
		// v0.10 bug fix: a long banner ("PENALTY!  SECOND YELLOW - RED CARD") ran out of its fixed 800-pixel box; the box
		// now fits the text, and the text steps down a size if it would not fit the screen
		auto BannerW = [&](float Sc) { return FontScore.Tex ? FontScore.Measure(M.Banner, FMath::Max(1.f, FMath::RoundToFloat(Sc * U * 2.f)) / 2.f) : M.Banner.Len() * 26.f * Sc * U; };
		while (Big > 0.6f && BannerW(Big) > W - 120 * U) Big -= 0.2f;
		const float BoxW = FMath::Max(800 * U, BannerW(Big) + 80 * U);
		Box(C, W * 0.5f - BoxW * 0.5f, H * 0.22f - 10 * U, BoxW, (Big * 38 + 30) * U, FLinearColor(0.02f, 0.03f, 0.1f, 0.75f));
		Text(C, M.Banner, W * 0.5f, H * 0.22f, Big, M.Banner == TEXT("GOAL!") ? FLinearColor(1, 0.85f, 0.2f) : FLinearColor::White, EPFAlign::Center);
	}
	// v0.10 (ISS layout): one translucent grey band across the bottom - my man left (name, position and number, stamina),
	// the radar in the middle standing up out of it, the opponent nearest the ball right
	{
		const float BH = FMath::RoundToFloat(H * 0.09f), BY = H - BH;
		// the band goes see-through on the side a man is behind (ISS: the pitch shows through)
		const bool bBandL = Behind(0, BY, W * 0.5f, H), bBandR = Behind(W * 0.5f, BY, W, H);
		Box(C, 0, BY, W * 0.5f, BH, FLinearColor(0.5f, 0.5f, 0.55f, bBandL ? 0.2f : 0.55f));
		Box(C, W * 0.5f, BY, W - W * 0.5f, BH, FLinearColor(0.5f, 0.5f, 0.55f, bBandR ? 0.2f : 0.55f));
		Box(C, 0, BY, W, FMath::Max(1.f, 2 * U), FLinearColor(1.f, 1.f, 1.f, 0.35f));
		auto Nearest = [&](int32 Team) { int32 Bi = -1; float Bd = 1e9f; for (const FPFPlayer& Q : M.P) if (Q.Team == Team && !Q.bSentOff) { const float D = FVector2D::DistSquared(Q.Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)); if (D < Bd) { Bd = D; Bi = Q.Index; } } return Bi; };
		const int32 L = bPad ? M.Human : Nearest(0);
		const int32 R = M.P.IsValidIndex(L) ? Nearest(1 - M.P[L].Team) : Nearest(1);
		auto Plate = [&](int32 Idx, bool bLeft)
		{
			if (!M.P.IsValidIndex(Idx)) return;
			const FPFPlayer& Q = M.P[Idx];
			static const TCHAR* Pos[] = { TEXT("GK"), TEXT("DF"), TEXT("MF"), TEXT("FW") };
			const float TX = bLeft ? 40 * U : W - 40 * U; const EPFAlign Al = bLeft ? EPFAlign::Left : EPFAlign::Right;
			// the name in yellow over a brown drop (ISS's yellow-to-brown lettering)
			Text(C, Q.Setup.Name.ToUpper(), TX + 2 * U, BY + 14 * U, 1.f, FLinearColor(0.45f, 0.25f, 0.08f, 1.f), Al);
			Text(C, Q.Setup.Name.ToUpper(), TX, BY + 12 * U, 1.f, FLinearColor(1.f, 0.86f, 0.25f), Al);
			const FString Sub = FString::Printf(TEXT("%s %d"), Pos[FMath::Clamp(int32(Q.Setup.Role), 0, 3)], Q.Setup.Number);
			Text(C, Sub, TX, BY + 54 * U, 0.6f, FLinearColor(0.95f, 0.95f, 1.f), Al, true);
			const int32 Rt = Q.Setup.Stats.Overall(Q.bKeeper);
			Text(C, FString::FromInt(Rt), bLeft ? TX + 110 * U : TX - 110 * U, BY + 54 * U, 0.6f, RCol(Rt), Al, true);
			const float SW = 160 * U, SX = bLeft ? TX + 170 * U : TX - 170 * U - SW;
			Box(C, SX, BY + 60 * U, SW, 8 * U, FLinearColor(0.f, 0.f, 0.f, 0.6f));
			Box(C, SX + U, BY + 61 * U, (SW - 2 * U) * FMath::Clamp(Q.Stamina, 0.f, 1.f), 6 * U, FLinearColor(0.4f, 0.95f, 0.4f, 0.95f));
		};
		Plate(L, true); Plate(R, false);
		// v0.11.4 (owner): the red crosses, small, bottom left: three, and the next slide tackle is a certain foul
		if (bPad)
		{
			const float XX = 40 * U, XY = BY - 46 * U, XW = 30 * U;
			const bool bFlash = M.FoulXT > 0.f && FMath::Fmod(M.FoulXT, 0.3f) < 0.15f;
			Box(C, XX - 8 * U, XY - 4 * U, 3 * XW + 12 * U, 36 * U, FLinearColor(0.f, 0.f, 0.f, 0.45f));
			for (int32 k = 0; k < 3; ++k)
				Text(C, TEXT("X"), XX + (k + 0.5f) * XW, XY, 0.8f, k < M.FoulX ? (bFlash && k == M.FoulX - 1 ? FLinearColor::White : FLinearColor(1.f, 0.08f, 0.06f)) : FLinearColor(0.35f, 0.35f, 0.4f, 0.7f), EPFAlign::Center, true);
			if (M.FoulX >= 3) Text(C, TEXT("NEXT SLIDE = FOUL"), XX + 3 * XW + 14 * U, XY + 4 * U, 0.5f, FLinearColor(1.f, 0.3f, 0.2f), EPFAlign::Left, true);
		}
		DrawRadar();
	}
	// the shot bar over the shooter's head, like the pass bar (fable section 8)
	if (M.Human >= 0 && !M.Setup.bWatchOnly && M.P.IsValidIndex(M.Human) && M.P[M.Human].bCharging && M.HeadScreen.IsValidIndex(M.Human) && M.HeadScreen[M.Human].X > -1e8f && !bDotsNow)
	{
		const FVector2D Hs = M.HeadScreen[M.Human];
		const float BW = FMath::RoundToFloat(72 * U), BH = FMath::RoundToFloat(10 * U), Px = FMath::Max(1.f, FMath::RoundToFloat(2 * U));
		const float X0 = FMath::RoundToFloat(Hs.X - BW * 0.5f), Y0 = BarY(M.Human, BH);
		Box(C, X0 - Px, Y0 - Px, BW + 2 * Px, BH + 2 * Px, FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Box(C, X0, Y0, BW, BH, FLinearColor(0.08f, 0.1f, 0.16f, 0.9f));
		Box(C, X0, Y0, FMath::RoundToFloat(BW * FMath::Clamp(M.P[M.Human].Charge, 0.04f, 1.f)), BH, FLinearColor(1.f, 0.75f, 0.1f, 1.f));
	}
	// v0.10 goal show: G-O-A-L, the score card with the scorer under it, the fade to the kick-off (PFPresent.cpp)
	{
		float Ny = 0.f;
		if (PFPresent::DrawGoalOverlay(C, M, U, Ny))
		{
			Text(C, M.GoalWho, W * 0.5f + 2 * U, Ny + 2 * U, 1.2f, FLinearColor(0.02f, 0.04f, 0.2f, 0.9f), EPFAlign::Center);
			Text(C, M.GoalWho, W * 0.5f, Ny, 1.2f, FLinearColor::White, EPFAlign::Center);
			// v0.10 bug fix: the badge goes beside the name (under it, it stood on the celebrating players' heads)
			const FString& Bp = M.GoalTeam == 0 ? M.Setup.Home.BadgePath : M.Setup.Away.BadgePath;
			const float NW = FontScore.Tex ? FontScore.Measure(M.GoalWho, FMath::Max(1.f, FMath::RoundToFloat(1.2f * U * 2.f)) / 2.f) : 300 * U;
			Tex(C, Bp, W * 0.5f - NW * 0.5f - 76 * U, Ny - 12 * U, 60 * U, 60 * U);
		}
		// v0.10.3 (fable_iss_advice_v3 P1.5, ISS "Allejo 2 GOALS"): the scorer and his tally under the letters, from 0.6 s
		if (bNew && M.GoalT >= FPFMatch::GoalLetters0 + 0.6f && M.GoalT < FPFMatch::GoalLettersEnd - 0.05f && !M.GoalTally.IsEmpty())
		{
			const float Px = FMath::RoundToFloat(H * 0.22f / 7.f);
			const float TY = H * 0.25f + 3.5f * Px + 18 * U;
			const float A = FMath::Clamp((M.GoalT - FPFMatch::GoalLetters0 - 0.6f) / 0.15f, 0.f, 1.f);
			Outlined(M.GoalTally, W * 0.5f, TY, 1.5f, FLinearColor(1.f, 1.f, 1.f, A), EPFAlign::Center);
		}
	}
}

// v0.10.3 (fable_iss_advice_v3 P1.7): the stats table for half-time and full-time - drawn over the match itself (dimmed)
// instead of a menu backdrop; each side's scorers in a column that scrolls when there are more than four
void UPFFlow::DrawMatchStats(UCanvas* C, const FPFMatch& M, const FString& Title, float A)
{
	// v0.11: restyled as an ISS Deluxe results board (gold championship frame, gold score, dual stat bars)
	BeginLayout(C);
	const FLinearColor Wt(1, 1, 1, A), Lb(0.7f, 0.85f, 1.f, A), Gd(1, 0.85f, 0.3f, A);
	DPanel(C, TEXT("gold"), 250, 96, 1420, 890, FString(), A);
	DNine(C, TEXT("ribbon_blue"), 700, 128, 520, 64, 0.5f, FLinearColor(1, 1, 1, A));
	DTextFit(C, Title, 960, 128, 64, 480, 0.55f, Wt, EPFAlign::Center, EPFFont::Gold);
	Tex(C, M.Setup.Home.BadgePath, DP(380, 210).X, DP(380, 210).Y, 220 * MU, 220 * MU, FLinearColor(1, 1, 1, A));
	Tex(C, M.Setup.Away.BadgePath, DP(1320, 210).X, DP(1320, 210).Y, 220 * MU, 220 * MU, FLinearColor(1, 1, 1, A));
	DText(C, FString::FromInt(M.Score[0]), 900, 236, 1.6f, Wt, EPFAlign::Right, EPFFont::Gold);
	DText(C, TEXT("-"), 960, 270, 1.6f, Gd, EPFAlign::Center);
	DText(C, FString::FromInt(M.Score[1]), 1020, 236, 1.6f, Wt, EPFAlign::Left, EPFFont::Gold);
	DTextFit(C, M.Setup.Home.Name.ToUpper(), 490, 440, 40, 420, 0.75f, Wt, EPFAlign::Center);
	DTextFit(C, M.Setup.Away.Name.ToUpper(), 1430, 440, 40, 420, 0.75f, Wt, EPFAlign::Center);
	TArray<const FPFMatchEvent*> Ev[2];
	for (const FPFMatchEvent& E : M.Events) Ev[FMath::Clamp(E.Team, 0, 1)].Add(&E);
	for (int32 Tm = 0; Tm < 2; ++Tm)
	{
		const int32 N = Ev[Tm].Num();
		const int32 First = N > 4 ? (int32(Time / 1.5f) % (N - 3)) : 0;   // scrolls a line every 1.5 s
		for (int32 k = 0; k < 4 && First + k < N; ++k)
		{
			const float EY = 500 + k * 34;
			DTexFit(C, TEXT("ico_goal"), Tm == 0 ? 870 : 1026, EY + 4, 24, 24, FLinearColor(1, 1, 1, A));
			DTextFit(C, Ev[Tm][First + k]->Text.ToUpper(), Tm == 0 ? 856 : 1064, EY, 32, 520, 0.5f, FLinearColor(0.9f, 0.94f, 1.f, A), Tm == 0 ? EPFAlign::Right : EPFAlign::Left);
		}
	}
	const float PT = M.PossT[0] + M.PossT[1];
	const int32 PossH = PT < 1.f ? 50 : FMath::RoundToInt(100.f * M.PossT[0] / PT);
	const int32 Vals[][2] = { { PossH, 100 - PossH }, { M.Shots[0], M.Shots[1] }, { M.Corners[0], M.Corners[1] }, { M.Fouls[0], M.Fouls[1] }, { M.Yellows[0], M.Yellows[1] }, { M.Reds[0], M.Reds[1] } };
	static const TCHAR* Labels[] = { TEXT("POSSESSION"), TEXT("SHOTS"), TEXT("CORNERS"), TEXT("FOULS"), TEXT("YELLOW CARDS"), TEXT("RED CARDS") };
	for (int32 r = 0; r < 6; ++r)
	{
		const float RY = 650 + r * 50;
		const int32 Hv = Vals[r][0], Av = Vals[r][1];
		DNine(C, TEXT("row_sub"), 420, RY, 1080, 42, 0.5f, FLinearColor(1, 1, 1, A));
		const FString HS = r == 0 ? FString::Printf(TEXT("%d%%"), Hv) : FString::FromInt(Hv), AS = r == 0 ? FString::Printf(TEXT("%d%%"), Av) : FString::FromInt(Av);
		DTextV(C, HS, 520, RY, 42, 0.75f, Wt, EPFAlign::Right);
		DTextV(C, AS, 1400, RY, 42, 0.75f, Wt, EPFAlign::Left);
		DTextV(C, Labels[r], 960, RY, 42, 0.5f, Lb, EPFAlign::Center);
		// a dual bar, home cyan from the left, away red from the right
		const float Tot = FMath::Max(1, Hv + Av), BW = 260;
		DBox(C, 550, RY + 15, BW, 12, FLinearColor(0.02f, 0.03f, 0.1f, 0.9f * A));
		DBox(C, 550 + BW * (1.f - Hv / Tot), RY + 15, BW * Hv / Tot, 12, FLinearColor(0.25f, 0.85f, 1.f, A));
		DBox(C, 1110, RY + 15, BW, 12, FLinearColor(0.02f, 0.03f, 0.1f, 0.9f * A));
		DBox(C, 1110, RY + 15, BW * Av / Tot, 12, FLinearColor(1.f, 0.35f, 0.3f, A));
	}
}

void UPFFlow::DrawDots(UCanvas* C, const FPFMatch& M)
{
	// a flat 2D pitch with dots: the fast part of a managed match
	const float W = C->ClipX, H = C->ClipY;
	Box(C, 0, 0, W, H, FLinearColor(0.01f, 0.02f, 0.05f, 1));
	const float PW = W * 0.8f, PH = PW * 68.f / 105.f, PX = (W - PW) * 0.5f, PY = (H - PH) * 0.5f + 40 * U;
	for (int32 s = 0; s < 10; ++s) Box(C, PX + s * PW / 10.f, PY, PW / 10.f, PH, s % 2 ? FLinearColor(0.07f, 0.33f, 0.1f, 1) : FLinearColor(0.08f, 0.38f, 0.12f, 1));
	const FLinearColor Line(1, 1, 1, 0.6f);
	Box(C, PX, PY, PW, 2, Line); Box(C, PX, PY + PH - 2, PW, 2, Line); Box(C, PX, PY, 2, PH, Line); Box(C, PX + PW - 2, PY, 2, PH, Line); Box(C, PX + PW * 0.5f - 1, PY, 2, PH, Line);
	const float BoxW = PW * 16.5f / 105.f, BoxH = PH * 40.3f / 68.f;
	Box(C, PX, PY + (PH - BoxH) * 0.5f, BoxW, 2, Line); Box(C, PX, PY + (PH + BoxH) * 0.5f, BoxW, 2, Line); Box(C, PX + BoxW, PY + (PH - BoxH) * 0.5f, 2, BoxH, Line);
	Box(C, PX + PW - BoxW, PY + (PH - BoxH) * 0.5f, BoxW, 2, Line); Box(C, PX + PW - BoxW, PY + (PH + BoxH) * 0.5f, BoxW, 2, Line); Box(C, PX + PW - BoxW, PY + (PH - BoxH) * 0.5f, 2, BoxH, Line);
	auto ToS = [&](FVector2D P) { return FVector2D(PX + (P.X / 105.f + 0.5f) * PW, PY + (0.5f - P.Y / 68.f) * PH); };
	for (const FPFPlayer& Pl : M.P)
	{
		const FVector2D S = ToS(Pl.Pos);
		const FLinearColor Col = Pl.bKeeper ? (Pl.Team == 0 ? M.Setup.Home.KeeperKit.Shirt : M.Setup.Away.KeeperKit.Shirt) : (Pl.Team == 0 ? M.Setup.Home.Kit.Shirt : M.Setup.Away.Kit.Shirt);
		Box(C, S.X - 11 * U, S.Y - 11 * U, 22 * U, 22 * U, FLinearColor(0, 0, 0, 0.8f));
		Box(C, S.X - 8 * U, S.Y - 8 * U, 16 * U, 16 * U, Col);
	}
	const FVector2D B = ToS(FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y));
	Box(C, B.X - 6 * U, B.Y - 6 * U - M.Ball.Pos.Z * 4 * U, 12 * U, 12 * U, FLinearColor::White);
}

void UPFFlow::Draw(UCanvas* C, UMaterialInterface* SpriteMat)
{
	if (!C) return;
	U = C->ClipY / 1080.f;
	BeginLayout(C);
	const TArray<FPFClub>& Cl = PFWorld::Clubs();
	const TArray<FPFLeague>& Lg = PFWorld::Leagues();
	static const TCHAR* LenL[] = { TEXT("1.5 MIN"), TEXT("2.5 MIN"), TEXT("4 MIN"), TEXT("5 MIN") };
	static const FString Ver = []() { FString V = TEXT("0.9.4"); GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), V, GGameIni); return TEXT("V") + V; }();
	// a club's team-select card: the P1 cyan or CPU lime selector window, badge, name, stars, kit, league
	auto TeamCard = [&](float X, float Y, float W, float H, const FString& Side, bool bHuman, const FString& Badge, const FString& Name, int32 Stars, const FPFKit& Kit, const FString& Sub, bool bArrows)
	{
		DNine(C, bHuman ? TEXT("sel_p1") : TEXT("sel_cpu"), X, Y, W, H, 0.5f);
		DTextV(C, Side, X + 110, Y + 18, 64, 1.f, FLinearColor::White);
		DTexFit(C, bHuman ? TEXT("badge_p1") : TEXT("badge_cpu"), X + W - 210, Y + 18, 96, 64);
		const float BS = FMath::Min(220.f, H * 0.4f);
		Tex(C, Badge, DP(X + (W - BS) * 0.5f, Y + 100).X, DP(X + (W - BS) * 0.5f, Y + 100).Y, BS * MU, BS * MU);
		if (bArrows)
		{
			const float Bob = FMath::RoundToFloat(4.f * FMath::Sin(Time * 9.f));
			DTexFit(C, TEXT("arrow_l"), X + (W - BS) * 0.5f - 70 - Bob, Y + 100 + BS * 0.5f - 30, 40, 60);
			DTexFit(C, TEXT("arrow_r"), X + (W + BS) * 0.5f + 30 + Bob, Y + 100 + BS * 0.5f - 30, 40, 60);
		}
		float TY = Y + 110 + BS;
		DTextFit(C, Name.ToUpper(), X + W * 0.5f, TY, 44, W - 60, 1.f, FLinearColor(1.f, 0.9f, 0.4f), EPFAlign::Center);
		TY += 52;
		DStars(C, Stars, X + W * 0.5f - 90, TY, 40);
		// kit swatch: shirt / shorts / socks
		const float KX = X + 44, KY = Y + H - 110;
		DBox(C, KX - 3, KY - 3, 66, 78, FLinearColor(0.02f, 0.03f, 0.1f, 1));
		DBox(C, KX, KY, 60, 40, Kit.Shirt);
		if (Kit.Pattern == 1) for (int32 i = 0; i < 60; i += 20) DBox(C, KX + i, KY, 10, 40, Kit.Trim);
		DBox(C, KX, KY + 40, 60, 20, Kit.Shorts); DBox(C, KX, KY + 60, 60, 12, Kit.Socks);
		if (!Sub.IsEmpty()) DTextFit(C, Sub, X + W * 0.5f, TY + 48, 32, W - 260, 0.75f, FLinearColor(0.65f, 0.85f, 1.f), EPFAlign::Center);
	};
	switch (Screen)
	{
	case EPFScreen::Title: DrawTitle(C); break;
	case EPFScreen::Main:
	{
		DrawBackground(C);
		DHeader(C, TEXT("MAIN MENU"), TEXT("PROPER FOOTBALL"), Ver);
		TArray<FPFMenuItem> Items;
		Items.Add({ TEXT("CAREER") }); Items.Last().Icon = TEXT("ico_trophy_hd");
		Items.Add({ TEXT("FRIENDLY MATCH") }); Items.Last().Icon = TEXT("medal_ball");
		Items.Add({ TEXT("OPTIONS") }); Items.Last().Icon = TEXT("ico_options");
		Items.Add({ TEXT("QUIT") }); Items.Last().Icon = TEXT("ico_esc");
		DText(C, TEXT("PROPER"), 120, 150, 0.8f, FLinearColor::White, EPFAlign::Left, EPFFont::Gold);
		DText(C, TEXT("FOOTBALL"), 120, 222, 0.8f, FLinearColor::White, EPFAlign::Left, EPFFont::Gold);
		DrawMenu(C, FString(), Items, Sel, 120, 350, 720, 86, 22);
		// the highlighted mode, explained (the reference front end's preview panel)
		static const TCHAR* Ttl[] = { TEXT("MANAGER CAREER"), TEXT("FRIENDLY MATCH"), TEXT("OPTIONS"), TEXT("QUIT") };
		static const TCHAR* Ico[] = { TEXT("medal_trophy"), TEXT("medal_ball"), TEXT("ico_gear"), TEXT("ico_esc") };
		static const TCHAR* Why[] = {
			TEXT("TAKE CHARGE OF ONE OF THE 92 CLUBS IN THE FOUR ENGLISH DIVISIONS. SIGN PLAYERS, GROW KIDS, KEEP THE BOARD HAPPY - SEASON AFTER SEASON, NO END."),
			TEXT("PICK ANY TWO CLUBS, THE KICK-OFF TIME AND THE HALF LENGTH. PLAY HOME, AWAY OR JUST WATCH."),
			TEXT("MUSIC, SOUND, HALF LENGTH, CAMERA AND GAME SPEED."),
			TEXT("BACK TO THE DESKTOP.") };
		const int32 K = FMath::Clamp(Sel, 0, 3);
		DPanel(C, TEXT("royal"), 960, 150, 860, 760, Ttl[K]);
		DTexFit(C, Ico[K], 1240, 250, 300, 300);
		DTextWrap(C, Why[K], 1020, 600, 740, 0.75f, FLinearColor(0.9f, 0.94f, 1.f), EPFAlign::Left, 7, 1.6f);
		DHints(C, { TEXT("UD:MOVE"), TEXT("A:SELECT"), TEXT("B:TITLE") });
		break;
	}
	case EPFScreen::Friendly:
	{
		DrawBackground(C);
		DHeader(C, TEXT("FRIENDLY MATCH"), TEXT("TEAM SELECT"), TEXT("PICK TWO CLUBS"));
		auto Card = [&](int32 Idx, float X, const FString& Side, bool bHuman, bool bSel)
		{
			if (!Cl.IsValidIndex(Idx)) return;
			const FPFClub& K = Cl[Idx];
			const FString LgName = Lg.IsValidIndex(K.League - 1) ? Lg[K.League - 1].Name.ToUpper() : FString();
			TeamCard(X, 124, 760, 470, Side, bHuman, K.Badge, K.Name, K.Tier, K.Kits.Home, LgName, bSel);
			if (bSel) DSelector(C, X, 124, 760, 470, false);
		};
		Card(FriendlyHome, 110, TEXT("HOME"), FriendlySide == 0, Sel == 0);
		Card(FriendlyAway, 1050, TEXT("AWAY"), FriendlySide == 1, Sel == 1);
		DTexFit(C, TEXT("vs"), 880, 270, 160, 110);
		TArray<FPFMenuItem> Items;
		auto V = [](FString S) { return [S]() { return S; }; };
		Items.Add({ TEXT("YOU PLAY"), V(FriendlySide == 0 ? TEXT("HOME") : FriendlySide == 1 ? TEXT("AWAY") : TEXT("WATCH")), [](int32) {} });
		Items.Add({ TEXT("KICK-OFF"), V(FriendlyStage == 0 ? TEXT("3 PM") : FriendlyStage == 1 ? TEXT("EVENING") : TEXT("FLOODLIGHTS")), [](int32) {} });
		Items.Add({ TEXT("HALF LENGTH"), V(LenL[FriendlyLen % 4]), [](int32) {} });
		Items.Add({ TEXT("PLAY") });
		Items[0].Icon = TEXT("ico_squad"); Items[1].Icon = TEXT("ico_calendar"); Items[2].Icon = TEXT("ico_bolt"); Items[3].Icon = TEXT("medal_ball");
		DrawMenu(C, FString(), Items, Sel - 2, 470, 622, 980, 54, 8);
		DHints(C, { TEXT("UD:MOVE"), TEXT("LR:CHANGE"), TEXT("A:SELECT"), TEXT("B:BACK") });
		break;
	}
	case EPFScreen::Match:
		if (MatchActor)
		{
			bDotsNow = bManageView && MatchActor->Match.Highlight <= 0.f && MatchActor->Match.Phase == EPFPhase::Play;
			if (bDotsNow) DrawDots(C, MatchActor->Match);
			else MatchActor->Match.Draw(C, SpriteMat);
			DrawMatchHUD(C, MatchActor->Match);
			if (CamToastT > 0.f && !bPause)
			{
				const float A = FMath::Clamp(CamToastT / 0.4f, 0.f, 1.f);
				const FString T = FString::Printf(TEXT("CAMERA %d/%d  %s"), CameraOpt + 1, NumCameras, CamPresets()[CameraOpt].Name);
				Text(C, T, C->ClipX * 0.5f + 3 * U, C->ClipY - 150 * U + 3 * U, 0.8f, FLinearColor(0, 0, 0, 0.6f * A), EPFAlign::Center);
				Text(C, T, C->ClipX * 0.5f, C->ClipY - 150 * U, 0.8f, FLinearColor(1, 0.9f, 0.4f, A), EPFAlign::Center);
				Text(C, TEXT("TAB / VIEW: NEXT CAMERA"), C->ClipX * 0.5f, C->ClipY - 110 * U, 0.5f, FLinearColor(0.8f, 0.85f, 1.f, A), EPFAlign::Center);
			}
			if (bManageView) Text(C, MatchActor->Match.Highlight > 0.f ? TEXT("HIGHLIGHT") : TEXT("SIMULATING  x8"), C->ClipX - 40 * U, 40 * U, 0.8f, FLinearColor(1, 0.85f, 0.3f), EPFAlign::Right);
			if (bPause)
			{
				Box(C, 0, 0, C->ClipX, C->ClipY, FLinearColor(0, 0.01f, 0.05f, 0.6f));
				DPanel(C, TEXT("cyan"), 610, 300, 700, 420, TEXT("PAUSED"));
				TArray<FPFMenuItem> Items; Items.Add({ TEXT("RESUME") }); Items.Add({ TEXT("QUIT MATCH") });
				Items[0].Icon = TEXT("medal_ball"); Items[1].Icon = TEXT("ico_esc");
				DrawMenu(C, FString(), Items, PauseSel, 700, 430, 520, 64, 18);
				const FPFMatch& Pm = MatchActor->Match;
				DTextV(C, FString::Printf(TEXT("%s %d - %d %s"), *Pm.Setup.Home.Short, Pm.Score[0], Pm.Score[1], *Pm.Setup.Away.Short), 960, 610, 50, 0.75f, FLinearColor(1.f, 0.88f, 0.3f), EPFAlign::Center);
				DHints(C, { TEXT("UD:MOVE"), TEXT("A:SELECT"), TEXT("B:RESUME") });
			}
		}
		break;
	case EPFScreen::Result:
		if (MatchActor)
		{
			// v0.10.3 (P1.7): the stats over the ground itself - the final whistle's scene, dimmed - not a menu backdrop
			if (!FPFMatch::bOldAtmos) { MatchActor->Match.Draw(C, SpriteMat); Box(C, 0, 0, C->ClipX, C->ClipY, FLinearColor(0.f, 0.01f, 0.04f, 0.55f)); }
			else DrawBackground(C);
			DrawMatchStats(C, MatchActor->Match, TEXT("FULL TIME"), 1.f);
			DHints(C, { TEXT("A:CONTINUE") });
		}
		break;
	case EPFScreen::Career:
		if (UPFCareer* Car = UPFCareer::Get(this)) Car->Draw(C, SpriteMat);
		break;
	case EPFScreen::Options:
	{
		DrawBackground(C);
		DHeader(C, TEXT("OPTIONS"), TEXT("GAME SETTINGS"), Ver);
		static const TCHAR* SpL[] = { TEXT("SLOW"), TEXT("NORMAL"), TEXT("FAST") };
		const FString H = LenL[FriendlyLen % 4], Cm = CamPresets()[FMath::Clamp(CameraOpt, 0, NumCameras - 1)].Name, Spd = SpL[FMath::Clamp(SpeedOpt, 0, 2)];
		TArray<FPFMenuItem> Items;
		Items.Add({ TEXT("MUSIC"), nullptr, [](int32) {} }); Items.Last().Slider = MusicVol / 10.f; Items.Last().Icon = TEXT("ico_whistle_hd");
		Items.Add({ TEXT("SOUND EFFECTS & CROWD"), nullptr, [](int32) {} }); Items.Last().Slider = SfxVol / 10.f; Items.Last().Icon = TEXT("ico_stadium");
		Items.Add({ TEXT("HALF LENGTH"), [H]() { return H; }, [](int32) {} }); Items.Last().Icon = TEXT("ico_bolt");
		Items.Add({ TEXT("CAMERA"), [Cm]() { return Cm; }, [](int32) {} }); Items.Last().Icon = TEXT("ico_scout");
		Items.Add({ TEXT("GAME SPEED"), [Spd]() { return Spd; }, [](int32) {} }); Items.Last().Icon = TEXT("ico_cone2");
		Items.Add({ TEXT("BACK") }); Items.Last().Icon = TEXT("ico_home");
		DPanel(C, TEXT("royal"), 300, 150, 1320, 800, TEXT("SETTINGS"));
		DrawMenu(C, FString(), Items, Sel, 400, 260, 1120, 76, 26);
		DHints(C, { TEXT("UD:MOVE"), TEXT("LR:CHANGE"), TEXT("A:SELECT"), TEXT("B:BACK") });
		break;
	}
	case EPFScreen::PreMatch:
		if (MatchActor)
		{
			const FPFMatchSetup& S = MatchActor->Match.Setup;
			const FPFMatch& Mm = MatchActor->Match;
			DrawBackground(C);
			static const TMap<FString, FString> StageName = { { TEXT("Daylight"), TEXT("3PM KICK-OFF") }, { TEXT("Sunset"), TEXT("EVENING KICK-OFF") }, { TEXT("Floodlit_Night"), TEXT("UNDER THE LIGHTS") } };
			const FString* SN = StageName.Find(S.Stage);
			DHeader(C, S.bWatchOnly ? TEXT("TODAYS MATCH") : TEXT("KICK-OFF"), SN ? *SN : S.Stage, S.bWatchOnly ? TEXT("CPU V CPU") : TEXT("1 PLAYER"));
			auto StarsOf = [](int32 Ovr) { return FMath::Clamp((Ovr - 30) / 12 + 1, 1, 5); };
			const FString OH = FPFMatch::bOldAtmos ? FString() : FString::Printf(TEXT("TEAM OVR %d"), Mm.TeamOverall(0));
			const FString OA = FPFMatch::bOldAtmos ? FString() : FString::Printf(TEXT("TEAM OVR %d"), Mm.TeamOverall(1));
			TeamCard(110, 150, 760, 600, TEXT("HOME"), S.Home.bHuman, S.Home.BadgePath, S.Home.Name, StarsOf(Mm.TeamOverall(0)), S.Home.Kit, OH, false);
			TeamCard(1050, 150, 760, 600, TEXT("AWAY"), S.Away.bHuman, S.Away.BadgePath, S.Away.Name, StarsOf(Mm.TeamOverall(1)), S.Away.Kit, OA, false);
			DTexFit(C, TEXT("vs_fiery"), 860, 330, 200, 130);
			if (!S.bWatchOnly && FMath::Fmod(Time, 1.f) < 0.7f)
			{
				const float W = DMeasure(TEXT("PRESS A TO KICK OFF"), 1.f) + 60;
				DTexFit(C, TEXT("pad_a"), 960 - W * 0.5f, 820, 48, 48);
				DTextV(C, TEXT("PRESS A TO KICK OFF"), 960 - W * 0.5f + 60, 820, 48, 1.f, FLinearColor(1.f, 0.85f, 0.25f));
			}
			if (MatchDone) DHints(C, { TEXT("A:KICK OFF") });
			else DHints(C, { TEXT("A:KICK OFF"), TEXT("B:BACK") });
		}
		break;
	default: break;
	}
}
