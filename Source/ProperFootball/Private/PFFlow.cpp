#include "PFFlow.h"
#include "PFFeel28.h"
#include "PFFrame25.h"
#include "PFTactics.h"
#include "PFWeather19.h"
#include "PFBallPlay.h"   // v0.18 match-ball
#include "PFGame.h"
#include "PFWorld.h"
#include "PFNation.h"
#include "PFCup.h"
#include "PFModes.h"
#include "PFEdit.h"
#include "PFEditor.h"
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
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "Components/AudioComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
void PFStuckProbe();   // PFStuck23.cpp (test only)

static void PFPassTests();   // v0.9.8 (RunFeelTest)
static void PFAttackTests();   // v0.10 (RunFeelTest, -pfattacktest)

// ------------------------------------------------------------------------------------------------ font
bool FPFFont::Load(const FString& Name)
{
	TSharedPtr<FJsonObject> J = PF::LoadJson(FString::Printf(TEXT("GameData/UI/font_%s.json"), *Name));
	if (!J.IsValid()) return false;
	Pixel = J->HasField(TEXT("pixel")) ? (int32)J->GetNumberField(TEXT("pixel")) : 0;   // v0.11
	bSmooth = J->HasField(TEXT("smooth")) && J->GetNumberField(TEXT("smooth")) > 0;
	Tex = PF::LoadTexture(FString::Printf(TEXT("GameData/UI/font_%s.png"), *Name), true, bSmooth || J->HasField(TEXT("aa")), bSmooth || J->HasField(TEXT("aa")));   // v0.12 "aa": anti-aliased glyphs at the HUD's half-step scales
	Line = J->GetIntegerField(TEXT("line"));
	Space = J->GetIntegerField(TEXT("space"));
	const TArray<TSharedPtr<FJsonValue>>& Sh = J->GetArrayField(TEXT("sheet"));
	Sheet = FVector2D(Sh[0]->AsNumber(), Sh[1]->AsNumber());
	for (const auto& KV : J->GetObjectField(TEXT("glyphs"))->Values)
	{
		const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
		Glyphs.Add(FCString::Atoi(*KV.Key), { (int32)A[0]->AsNumber(), (int32)A[1]->AsNumber(), (int32)A[2]->AsNumber(), (int32)A[3]->AsNumber(), (int32)A[4]->AsNumber(), (int32)A[5]->AsNumber() });
	}
	// v0.18.4 a smooth font's letters as they are seen: the columns of each one's cell (a sticker's numbers are centred on
	// them), and its cell cut 3 rows under its lowest ink, so small text no longer shows specks of the row below in the sheet
	TArray<uint8> Raw; int32 Tw = 0, Th = 0;
	if (bSmooth && PF::LoadPngRaw(FString::Printf(TEXT("GameData/UI/font_%s.png"), *Name), Raw, Tw, Th))
		for (auto& KV : Glyphs)
		{
			FGlyph& G = KV.Value; int32 Low = -1;
			for (int32 v = 0; v < G.H && G.Y + v < Th; ++v) for (int32 u = 0; u < G.W && G.X + u < Tw; ++u)
			{
				const uint8 Al = Raw[((G.Y + v) * Tw + G.X + u) * 4 + 3];
				if (Al > 8) Low = v;
				if (Al > 127) { if (G.InkR < 0) { G.InkL = u; G.InkR = u + 1; } else { G.InkL = FMath::Min(G.InkL, u); G.InkR = FMath::Max(G.InkR, u + 1); } }
			}
			if (Low >= 0) G.H = FMath::Min(G.H, Low + 4);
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
	if (PF::Ship(TEXT("speed21")) && PF::Ship(TEXT("speed23"))) { FPFMatch::NormalSpeed = 0.656f * 0.95f; FPFMatch::GameSpeed = FPFMatch::NormalSpeed; }   // v0.23 (owner: "make the game speed 5% more slower. It's almost perfect")
	if (PF::Ship(TEXT("speed21")) && PF::Ship(TEXT("speed23")) && PF::Ship(TEXT("speed28"))) { FPFMatch::NormalSpeed *= 0.95f; FPFMatch::GameSpeed = FPFMatch::NormalSpeed; }   // v0.28 (owner: "the overall match speed can be slowed down by another 5%")
	{ int32 Fo = -1; if (FParse::Value(FCommandLine::Get(), TEXT("pffeelopt="), Fo)) Feel28Opt = FMath::Clamp(Fo, 0, PFFeelPick::Num - 1); }
	if (!PF::Ship(TEXT("goalshow28"))) { FPFMatch::GoalReplay0 = 7.f; FPFMatch::GoalReplayFull = 5.f; FPFMatch::GoalFade0 = 14.4f; FPFMatch::GoalEnd = 14.7f; }
	FPFMatch::Feel28 = PF::Ship(TEXT("feel28")) ? PFFeelPick::Get(Feel28Opt).Bits : 0u; { FString Fn; if (FParse::Value(FCommandLine::Get(), TEXT("pffeel28="), Fn, false)) FPFMatch::Feel28 = FPFMatch::FeelBits(Fn); }
	{ FString Ft; if (FParse::Value(FCommandLine::Get(), TEXT("pffeeltest="), Ft)) { FPFMatch::FeelTest28(Ft); QuitAt = Time + 0.5f; return; } }
	if (!PF::Ship(TEXT("speed21"))) { FPFMatch::NormalSpeed = 0.82f; FPFMatch::GameSpeed = 0.82f; }   // v0.21.1: -pfnospeed21, the v0.20.1 pace
	if (!MatchActor || !IsValid(MatchActor))
	{
		MatchActor = World->SpawnActor<APFMatchActor>();
	}
	const TArray<FPFClub>& C = PFWorld::Nations();   // v0.12: matches are between the 32 nations
	if (C.Num() > 1) { FriendlyHome = FMath::RandRange(0, C.Num() - 1); FriendlyAway = (FriendlyHome + 1 + FMath::RandRange(0, C.Num() - 2)) % C.Num(); }
	// command line: -pfmatch jumps straight into a friendly (autotests, captures)
	{
		// -pfhome=<slug> -pfaway=<slug> pick the friendly's clubs (captures of a club's own sprites)
		FString HS, AS;
		if (FParse::Value(FCommandLine::Get(), TEXT("pfhome="), HS)) for (int32 i = 0; i < C.Num(); ++i) if (C[i].Slug == HS) FriendlyHome = i;
		if (FParse::Value(FCommandLine::Get(), TEXT("pfaway="), AS)) for (int32 i = 0; i < C.Num(); ++i) if (C[i].Slug == AS) FriendlyAway = i;
		for (const FString& X : { HS, AS }) if (!X.IsEmpty() && !C.ContainsByPredicate([&](const FPFClub& Q) { return Q.Slug == X; })) UE_LOG(LogPF, Warning, TEXT("PF: there is no nation called '%s' (-pfhome= / -pfaway=): a random one plays"), *X);
		FParse::Value(FCommandLine::Get(), TEXT("pfstage="), FriendlyStage);   // 0 3 pm, 1 evening, 2 floodlights
	}
	FParse::Value(FCommandLine::Get(), TEXT("pfweather="), FriendlyWx); FParse::Value(FCommandLine::Get(), TEXT("pfvenue="), FriendlyVenue);   // v0.13
	FParse::Value(FCommandLine::Get(), TEXT("pfshots="), ShotsLeft);
	FParse::Value(FCommandLine::Get(), TEXT("pfshotgap="), ShotGap);
	if (FParse::Param(FCommandLine::Get(), TEXT("pfwatch"))) FriendlySide = 2;
	if (FParse::Param(FCommandLine::Get(), TEXT("pfmanage"))) { FriendlySide = 2; bManageView = true; }
	int32 TestMatches = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("pfsimtest="), TestMatches)) { RunMatchTest(TestMatches); return; }
	if (FParse::Param(FCommandLine::Get(), TEXT("pftacticstest"))) { PFTactics::SelfTest(); TacTest(); QuitAt = Time + 0.5f; return; }   // v0.19
	if (FParse::Param(FCommandLine::Get(), TEXT("pfnationtest"))) { if (UPFNation* Nt = UPFNation::Get(this)) Nt->SelfTest(); QuitAt = Time + 0.5f; return; }   // v0.12: packs, odds, kit clashes
	if (FParse::Param(FCommandLine::Get(), TEXT("pfstickertest"))) { if (UPFNation* Nt = UPFNation::Get(this)) Nt->StickerTest(); QuitAt = Time + 0.5f; return; }   // v0.19: the sticker layouts against every head
	if (FParse::Param(FCommandLine::Get(), TEXT("pfkittest24"))) { KitTest24(); QuitAt = Time + 0.5f; return; }   // v0.23.2
	if (FParse::Param(FCommandLine::Get(), TEXT("pfchemtest"))) { if (UPFNation* Nt = UPFNation::Get(this)) Nt->ChemTest(); QuitAt = Time + 0.5f; return; }   // v0.16: chemistry and the living crowd, headless
	if (FParse::Param(FCommandLine::Get(), TEXT("pfedittest"))) { PFEdit::SelfTest(); QuitAt = Time + 0.5f; return; }   // v0.13
	if (FParse::Param(FCommandLine::Get(), TEXT("pfroomtest"))) { RoomTest33(9); QuitAt = Time + 0.5f; return; }   // v0.33
	if (FParse::Param(FCommandLine::Get(), TEXT("pfcuptest"))) { if (UPFCup* Cu = UPFCup::Get(this)) Cu->SelfTest(); QuitAt = Time + 0.5f; return; }
	if (FParse::Param(FCommandLine::Get(), TEXT("pffeeltest"))) { RunFeelTest(); return; }
	if (FParse::Param(FCommandLine::Get(), TEXT("pfattacktest"))) { PFAttackTests(); QuitAt = Time + 0.5f; return; }   // v0.10: attacking runs and the cross bar
	if (FParse::Param(FCommandLine::Get(), TEXT("pfpasstest"))) { PFPassTests(); QuitAt = Time + 0.5f; return; }   // v0.9.8: only the pad passing tests
	if (FParse::Param(FCommandLine::Get(), TEXT("pfteamtest"))) { if (UPFNation* Na = UPFNation::Get(this)) { Go(EPFScreen::Nation); Na->Enter(false); Na->TestFill(); Na->Screen = EPFNScreen::Team; Na->Sel = 0; TeamTestT = 0.f; } return; }   // v0.14: the 3D team screen by pad and mouse
	if (FParse::Param(FCommandLine::Get(), TEXT("pfanimtest"))) { PFAnimTests(); QuitAt = Time + 0.5f; return; }   // v0.14.1
	if (FParse::Param(FCommandLine::Get(), TEXT("pfballtest"))) { PFBallTests(); QuitAt = Time + 0.5f; return; }
	if (FParse::Param(FCommandLine::Get(), TEXT("pfroundtest")) || FCString::Strifind(FCommandLine::Get(), TEXT("-pfroundtest="))) { PFRoundTests(); QuitAt = Time + 0.5f; return; }   // v0.16: loose balls, first-time strikes, 1v1s, dribbles, the goal hold   // v0.14: ball physics and pass error
	{ FString T24; if (FParse::Value(FCommandLine::Get(), TEXT("pf24test="), T24)) { FPFMatch::Tests25(T24); PF24Tests(T24); QuitAt = Time + 0.5f; return; } }   // v0.23.1: keepers on 1v1s and crosses, aimed shots, loose balls (PFTest24.cpp)
	if (FParse::Param(FCommandLine::Get(), TEXT("pfhandsofftest"))) { PFHandsOffTests(); QuitAt = Time + 0.5f; return; }   // v0.21.1: no buttons, balls in the air: the pad's side strikes nothing (PFControl.cpp)
	if (FParse::Param(FCommandLine::Get(), TEXT("pfstuckprobe")) || FCString::Strifind(FCommandLine::Get(), TEXT("-pfstuckprobe="))) { PFStuckProbe(); QuitAt = Time + 0.5f; return; }   // v0.23 (PFStuck23.cpp)
	if (FParse::Param(FCommandLine::Get(), TEXT("pfsynctest"))) { PFSyncTests(); QuitAt = Time + 0.5f; return; }   // v0.18 match-ball: kick contact frames (PFBallPlay.cpp)
	{ FString Bp; if (FParse::Value(FCommandLine::Get(), TEXT("pfballplay="), Bp)) { PFBallPlayRun(Bp); QuitAt = Time + 0.5f; return; } }   // v0.18: one match-ball part on its own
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
	// v0.12 test: -pfmynation -pfautopad plays a whole My Nation match from the opponent screen to the reward (never saved)
	if (FParse::Param(FCommandLine::Get(), TEXT("pfmynation")))
		if (UPFNation* Nt = UPFNation::Get(this))
		{
			Nt->TestFill(); Go(EPFScreen::Nation); Nt->Screen = EPFNScreen::Opponent; Nt->Sel = 8;
			FPFPadState Pd; Pd.pA = true; Nt->Tick(0.f, Pd);
			return;
		}
	{ FString Mt; if (FParse::Value(FCommandLine::Get(), TEXT("pfmodetest="), Mt)) if (UPFModes* Mo = UPFModes::Get(this)) { Mo->Test(Mt); return; } }   // v0.35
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
				for (int32 f = 0; f < 48 && M.Ball.Owner == Wm; ++f) M.Tick(1.f / 120.f, Q);   // v0.18 strikesync: the ball leaves on the contact frame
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
	PFCrossTests(false);   // v0.18 match-ball: crosses into the box, the AI's and the pad's (PFXSTAT, PFBallPlay.cpp)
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
		for (int32 f = 0; f < 48 && M.Ball.Owner == From; ++f) M.Tick(1.f / 120.f, Q);   // v0.18 strikesync: the ball leaves on the contact frame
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
	PFTapPassTests();   // v0.18 match-ball part F: taps to a team-mate 5, 8 and 12 m away (PFTAP, PFBallPlay.cpp)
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
			for (int32 f = 0; f < 48 && M.Ball.Owner == M.Human; ++f) M.Tick(1.f / 120.f, Q);   // v0.18 strikesync: the ball leaves on the contact frame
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
	const TArray<FPFClub>& C = PFWorld::Nations();
	int32 TotGoals = 0, TotShots = 0, Stuck = 0;
	TMap<int32, int32> GoalHist;
	const double T0 = FPlatformTime::Seconds();
	FMemory::Memzero(FPFMatch::Diag, sizeof(FPFMatch::Diag));
	FMemory::Memzero(FPFMatch::AtkDiag, sizeof(FPFMatch::AtkDiag)); FMemory::Memzero(FPFMatch::DefDiag, sizeof(FPFMatch::DefDiag));
	FMemory::Memzero(FPFMatch::HeatDiag, sizeof(FPFMatch::HeatDiag)); FPFMatch::HeatBursts.Reset();   // v0.10.3
	FPFMatch::GameSpeed = FPFMatch::NormalSpeed;   // v0.10: the sim always runs at the default pace (not the player's option)
	// v0.18 opp18 win-rate sims: -pfsimvs=weak|strong: the away side is one of the 4 weakest / strongest national elevens (by
	// their squad overall); -pfsimopp: the away side on the opponents' table (UPFNation::ScaleOpponents, as My Nation plays
	// them); -pfsimalbum: the home side is the album's own eleven with its chemistry, built exactly as a My Nation match (MySetup)
	TArray<int32> Vs;
	{
		FString Vw;
		if (FParse::Value(FCommandLine::Get(), TEXT("pfsimvs="), Vw))
		{
			TArray<TPair<int32, int32>> O;
			for (int32 i = 0; i < C.Num(); ++i) { const FPFTeamSetup T = PFWorld::NationTeam(C[i]); int32 Sm = 0; for (const FPFPlayerSetup& P : T.XI) Sm += P.Stats.Overall(P.Role == EPFRole::GK); O.Add({ T.XI.Num() ? FMath::RoundToInt(Sm / float(T.XI.Num())) : 0, i }); }
			O.Sort([](const TPair<int32, int32>& X, const TPair<int32, int32>& Y) { return X.Key < Y.Key; });
			FString Ln;
			for (int32 k = 0; k < 4; ++k) { const TPair<int32, int32>& Pk = O[Vw == TEXT("strong") ? O.Num() - 1 - k : k]; Vs.Add(Pk.Value); Ln += FString::Printf(TEXT(" %s %d (table %d)"), *C[Pk.Value].Short, Pk.Key, UPFNation::OppOvr(Pk.Key)); }
			UE_LOG(LogPF, Display, TEXT("PFSIM opponents (%s):%s"), *Vw, *Ln);
		}
	}
	const bool bSimOpp = FParse::Param(FCommandLine::Get(), TEXT("pfsimopp"));
	UPFNation* SimNa = FParse::Param(FCommandLine::Get(), TEXT("pfsimalbum")) ? UPFNation::Get(this) : nullptr;
	int32 Wins = 0, Draws = 0, Losses = 0; FPFMatch::FLife28 Life;   // v0.28
	static const float SimHalf = []() { float V = PFLen28::Secs(1); FParse::Value(FCommandLine::Get(), TEXT("pfsimhalf="), V); return V; }();
	for (int32 m = 0; m < N; ++m)
	{
		if (m % 4 == 3) CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);   // (the whole run is one frame: a gigabyte of drawings a match stayed in memory)
		FPFMatch M;
		FPFMatchSetup S;
		S.Seed = 1000 + m;
		int32 H = (m * 7) % C.Num(), A = (m * 13 + 5) % C.Num();
		if (Vs.Num()) A = Vs[m % Vs.Num()];
		if (A == H) { H = (H + 1) % C.Num(); if (Vs.Num() == 0) A = (A + 1) % C.Num(); }
		S.Home = PFWorld::NationTeam(C[H]);
		S.Away = PFWorld::NationTeam(C[A]);
		PFWorld::DressTeams(S, C[H].Kits, C[A].Kits);
		S.bWatchOnly = true; S.HalfSeconds = SimHalf; S.StadiumSlug = C[H].Stadium;
		FString Why;
		FPFMatchSetup Sa;   // MySetup fills a fresh setup (it adds to the eleven)
		if (SimNa && SimNa->MySetup(Sa, A, Why)) { S = Sa; S.Seed = 1000 + m; S.bWatchOnly = true; S.HalfSeconds = SimHalf; }
		else if (bSimOpp) UPFNation::ScaleOpponents(S.Away);
		{
			// v0.18 -pfsimcards=<home print>,<away print>: every man as his My Nation card of that print (0 the base WHITE .. 7 the
			// LEGEND; -1 his own rating), to see base v base and legend v legend matches play (UPFNation::CardStats)
			FString Sc; int32 Ct[2] = { -1, -1 };
			if (FParse::Value(FCommandLine::Get(), TEXT("pfsimcards="), Sc, false)) { FString L, R; if (!Sc.Split(TEXT(","), &L, &R)) L = R = Sc; Ct[0] = FCString::Atoi(*L); Ct[1] = FCString::Atoi(*R); }
			for (int32 t = 0; t < 2; ++t) if (Ct[t] >= 0) for (FPFPlayerSetup& P : (t ? S.Away : S.Home).XI) P.Stats = UPFNation::CardStats(P.Stats, P.Role == EPFRole::GK, Ct[t]);
			if (m == 0 && (Ct[0] >= 0 || Ct[1] >= 0)) UE_LOG(LogPF, Display, TEXT("PFSIM cards: home print %d, away print %d (-1 own ratings)"), Ct[0], Ct[1]);
		}
		int32 Ov[2] = { 0, 0 }; for (int32 t = 0; t < 2; ++t) { const FPFTeamSetup& Ts = t ? S.Away : S.Home; int32 Sm = 0; for (const FPFPlayerSetup& P : Ts.XI) Sm += P.Stats.Overall(P.Role == EPFRole::GK); Ov[t] = Ts.XI.Num() ? FMath::RoundToInt(Sm / float(Ts.XI.Num())) : 0; }
		// v0.19.2 -pfsimstyle=<n>: both sides play that ready-made style, -pfsimform=<4-3-3> in that formation (what the tactics screen really does to a match)
		{
			static int32 Sty = -1; static FString Fm; static const bool bSt = FParse::Value(FCommandLine::Get(), TEXT("pfsimstyle="), Sty), bFm = FParse::Value(FCommandLine::Get(), TEXT("pfsimform="), Fm);
			for (FPFTeamSetup* T : { &S.Home, &S.Away }) { if (bFm && PFTactics::FindForm(Fm)) { FPFMatch::Reform(T->XI, Fm); T->Formation = Fm; } if (bSt && PFTactics::Styles().IsValidIndex(Sty)) { T->Tac = PFTactics::Styles()[Sty].T; for (FPFPlayerSetup& Pm : T->XI) Pm.Orders = FPFOrders(); } }
		}
		// v0.19.2 -pfsimpad -pfautopad: the home side played by the scripted pad, to see what the computer does to a player's side
		static const bool bPadSim = FParse::Param(FCommandLine::Get(), TEXT("pfsimpad")); if (bPadSim) { S.bWatchOnly = false; S.Home.bHuman = true; }
		M.Init(S);
		int32 Restarts = 0; float BallStill = 0, MaxStill = 0;
		EPFPhase Prev = M.Phase;
		for (int32 f = 0; f < 60 * 60 * 12 && !M.bFinished; ++f)
		{
			M.Tick(1.f / 60.f, FPFPadInput()); M.Life28(Life);
			// v0.19 -pftrace=<csv>: where everyone is, five times a second, for the first two matches (Tools/ue/trace_plot.py draws it)
			if (m < 2 && f % 12 == 0 && M.Phase == EPFPhase::Play) { static FString TrF; static const bool bTr = FParse::Value(FCommandLine::Get(), TEXT("pftrace="), TrF); if (bTr) { FString Ln = FString::Printf(TEXT("%d,%.2f,%d,%d,%.1f,%.1f,%.1f"), m, M.MatchClock, M.Ball.Owner, M.AttackSign(0), M.Ball.Pos.X, M.Ball.Pos.Y, M.Ball.Pos.Z); for (const FPFPlayer& Q : M.P) Ln += FString::Printf(TEXT(",%.1f,%.1f,%d"), Q.Pos.X, Q.Pos.Y, int32(Q.AtkRun)); FFileHelper::SaveStringToFile(Ln + TEXT("\n"), *TrF, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append); } }
			if (M.Phase == EPFPhase::Restart && Prev != EPFPhase::Restart) Restarts++;
			Prev = M.Phase;
			if (M.Phase == EPFPhase::Play && M.Ball.Vel.Size() < 0.2f && M.Ball.Owner < 0) { BallStill += 1.f / 60.f; MaxStill = FMath::Max(MaxStill, BallStill);
				if (BallStill > 1.5f && BallStill <= 1.5f + 1.f / 59.f)   // v0.21.2: who is near a ball that lies still, and why nobody takes it
				{
					TArray<int32> Nr; for (const FPFPlayer& Q : M.P) if (!Q.bSentOff) Nr.Add(Q.Index); Nr.Sort([&](int32 A, int32 B) { return FVector2D::DistSquared(M.P[A].Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)) < FVector2D::DistSquared(M.P[B].Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)); });
					FString L; for (int32 q = 0; q < 4 && q < Nr.Num(); ++q) { const FPFPlayer& Q = M.P[Nr[q]]; L += FString::Printf(TEXT(" | %d%s team %d at %.1f,%.1f (%.2f m) v %.1f act %d %s t %.2f/%.2f notouch %.2f wish %.2f strike %d"), Q.Index, Q.bKeeper ? TEXT("K") : TEXT(""), Q.Team, Q.Pos.X, Q.Pos.Y, FVector2D::Distance(Q.Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)), Q.Vel.Size(), int32(Q.Act), *Q.Clip.ToString(), Q.ActT, Q.ActLen, Q.NoTouch, Q.Wish.Size(), Q.Strike); }
					UE_LOG(LogPF, Display, TEXT("PFSTILL clock %.1f ball %.2f %.2f %.2f last touch %d kind %d owner %d%s"), M.MatchClock, M.Ball.Pos.X, M.Ball.Pos.Y, M.Ball.Pos.Z, M.Ball.LastTouch, M.Ball.LastKind, M.Ball.Owner, *L);
				}
			} else BallStill = 0;
		}
		if (MaxStill > 6.f) Stuck++;
		(M.Score[0] > M.Score[1] ? Wins : M.Score[0] == M.Score[1] ? Draws : Losses)++;
		TotGoals += M.Score[0] + M.Score[1]; TotShots += M.Shots[0] + M.Shots[1];
		static int32 Sd[5] = {}; Sd[0] += M.Score[0]; Sd[1] += M.Score[1]; Sd[2] += M.Shots[0]; Sd[3] += M.Shots[1]; Sd[4] += M.Fouls[0] + M.Fouls[1];
		if (m == N - 1) { const int64* B = FPFMatch::BallDiag; const float Fn = float(N); UE_LOG(LogPF, Display, TEXT("PFBALL193 a match: shots aimed %.1f (top corner %.1f, off target %.1f, curled %.1f), headers at goal %.1f (high %.1f), nodded on %.1f, cleared %.1f, first-time strikes planned %.1f; contests kept out %.1f (rivals going up with a header %.1f, trips given as fouls %.1f): dived for %.1f (top corner %.1f), held %.1f, pushed away %.1f, over the bar %.1f, round the post %.1f"),
			B[0] / Fn, B[1] / Fn, B[2] / Fn, B[3] / Fn, B[4] / Fn, B[5] / Fn, B[6] / Fn, B[7] / Fn, B[8] / Fn, B[15] / Fn, B[16] / Fn, B[17] / Fn, B[9] / Fn, B[10] / Fn, B[11] / Fn, B[14] / Fn, B[12] / Fn, B[13] / Fn); }
		if (m == N - 1) UE_LOG(LogPF, Display, TEXT("PFATT sides a match: goals %.2f - %.2f, shots %.1f - %.1f, fouls %.1f"), Sd[0] / float(N), Sd[1] / float(N), Sd[2] / float(N), Sd[3] / float(N), Sd[4] / float(N));
		GoalHist.FindOrAdd(M.Score[0] + M.Score[1])++;
		UE_LOG(LogPF, Display, TEXT("PFSIM %2d  %s %d-%d %s  shots %d-%d  fouls %d yel %d red %d  restarts %d  maxstill %.1fs  finished %d  (str %d v %d, ovr %d v %d)"), m, *S.Home.Short, M.Score[0], M.Score[1], *S.Away.Short,
			M.Shots[0], M.Shots[1], M.Fouls[0] + M.Fouls[1], M.Yellows[0] + M.Yellows[1], M.Reds[0] + M.Reds[1], Restarts, MaxStill, M.bFinished ? 1 : 0, C[H].Tier, C[A].Tier, Ov[0], Ov[1]);
	}
	for (int32 t = 0; t < 2; ++t) { const int64* Sd = FPFMatch::SideDiag[t]; const double K = double(FMath::Max<int64>(Sd[0], 1)); UE_LOG(LogPF, Display, TEXT("PFATT %s spells %.1f a match: %.1f s on the ball, got to %+.1f m, into the last third %.0f%%, never out of their half %.0f%%; lost by a pass %.0f%%, off the foot %.0f%% (to the pad's own man %.0f%% and %.0f%%)"), t ? TEXT("away") : TEXT("home"), Sd[0] / double(N), Sd[1] / K / 100., Sd[2] / K / 100., 100. * Sd[5] / K, 100. * Sd[6] / K, 100. * Sd[3] / K, 100. * Sd[4] / K, 100. * Sd[7] / K, 100. * Sd[8] / K); }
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
		{
			// v0.19 (owner: "all the defenders are just hanging back the whole game"): the side without the ball
			const int64* Df = FPFMatch::DefDiag; auto Av = [&](int32 S, int32 N, float K) { return Df[N] ? Df[S] / K / float(Df[N]) : 0.f; };
			UE_LOG(LogPF, Display, TEXT("PFDEF line (metres from its own goal line): %.1f on average; ball in our third %.1f, in the middle %.1f, in their third %.1f; three or more defenders in their own box with the ball outside our third %.0f%% of the time; line to highest man %.1f m; nearest man to the carrier %.1f m"),
				52.5f + Av(1, 0, 100.f), 52.5f + Av(3, 2, 100.f), 52.5f + Av(5, 4, 100.f), 52.5f + Av(7, 6, 100.f), Df[9] ? 100.f * Df[8] / Df[9] : 0.f, Av(10, 0, 100.f), Av(13, 14, 100.f));
			UE_LOG(LogPF, Display, TEXT("PFDEF full-backs: %.1f runs past the ball in their half a match (%.0f spells of possession), %.1f m from their own goal line while we have it, %.2f s to get back goal-side (%.1f times a match); runs in behind tracked %.1f s a match; carrier decisions: passes %.1f, carries %.1f a match"),
				Df[11] / Nn, Df[12] / Nn, 52.5f + Av(17, 18, 100.f), Av(15, 16, 1000.f), Df[16] / Nn, Df[20] / 60.f / Nn, Df[21] / Nn, Df[22] / Nn);
			const int64* At = FPFMatch::AttDiag; auto Pc = [](int64 A, int64 B) { return double(A) / double(FMath::Max<int64>(B, 1)); };
			UE_LOG(LogPF, Display, TEXT("PFATT ball in the two end quarters: middle 20 m %.0f%%, outer 12 m %.0f%%; with it in their last 30 m: in the box %.2f, within 35 m %.2f, behind halfway %.2f, wide and high %.2f; ball in our last 30 m: beyond 45 m %.2f, highest man at %.1f m; one defender 8 m behind the rest %.1f%%"),
				100. * Pc(At[1], At[0]), 100. * Pc(At[2], At[0]), Pc(At[4], At[3]), Pc(At[5], At[3]), Pc(At[6], At[3]), Pc(At[7], At[3]), Pc(At[9], At[8]), Pc(At[10], At[8]) / 100., 100. * Pc(At[12], At[11]));
			for (int32 k : { 16, 22 }) UE_LOG(LogPF, Display, TEXT("PFATT wide men, ball %s: %.1f m from the middle (told %.1f), %.1f m ahead of the ball, free %.0f%%, on a run %.0f%%"), k == 22 ? TEXT("in the last 30 m") : TEXT("in the middle"), Pc(At[k + 1], At[k]) / 100., Pc(At[k + 5], At[k]) / 100., Pc(At[k + 2], At[k]) / 100., 100. * Pc(At[k + 3], At[k]), 100. * Pc(At[k + 4], At[k]));
			UE_LOG(LogPF, Display, TEXT("PFATT wing spells %.1f a match: %.2f s, got to %.1f m, %.0f%% past 28 m; ended lob %.0f%%, pass %.0f%%, shot %.0f%%, through %.0f%%, other kick %.0f%%, lost it %.0f%%"), At[32] / Nn, Pc(At[34], At[32]) / 100., Pc(At[33], At[32]) / 100., 100. * Pc(At[41], At[32]), 100. * Pc(At[35], At[32]), 100. * Pc(At[36], At[32]), 100. * Pc(At[37], At[32]), 100. * Pc(At[38], At[32]), 100. * Pc(At[39], At[32]), 100. * Pc(At[40], At[32]));
			UE_LOG(LogPF, Display, TEXT("PFATT who has it: %.0f receptions a match, wide men %.0f%%, full-backs %.0f%%"), At[29] / Nn, 100. * Pc(At[30], At[29]), 100. * Pc(At[31], At[29]));
			UE_LOG(LogPF, Display, TEXT("PFDEF through balls a match: looked up with a man running %.1f, weighed %.1f, race won by 0.2 s %.1f, level %.1f, lost by under 0.2 s %.1f"), Df[27] / Nn, Df[23] / Nn, Df[24] / Nn, Df[25] / Nn, Df[26] / Nn);
		}
		UE_LOG(LogPF, Display, TEXT("PFSIM v0.16 goals from shots %lld: the contest beat the keeper in %lld (of %lld shots it gave), off a rebound %lld (of %lld rebound shots), mean distance %.1f m; of the rest the keeper was diving in %lld, over 4 m out of his goal in %lld"),
			Dg[69], Dg[64], Dg[68], Dg[66], Dg[65], Dg[69] ? Dg[67] / 10.f / Dg[69] : 0.f, Dg[70], Dg[71]);
		{ const double Nm = FMath::Max(1.0, double(Nn)); UE_LOG(LogPF, Display, TEXT("PFSIM play27 per match: take-ons %.2f (%.2f bought), cut-backs %.2f, early balls %.2f, switches %.2f, drives from distance %.2f"), FPFMatch::Play27N[0] / Nm, FPFMatch::Play27N[5] / Nm, FPFMatch::Play27N[1] / Nm, FPFMatch::Play27N[2] / Nm, FPFMatch::Play27N[3] / Nm, FPFMatch::Play27N[4] / Nm); }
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
	FPFMatch::LifeReport28(Life, N);
	FPFMatch::Report23(N); FPFMatch::Report25(N);
	PFBallPlayReport(TEXT("sim"));   // v0.18 match-ball: kick timing, the ball in the net, crosses
	{ const int64* A = FPFMatch::D24; UE_LOG(LogPF, Display, TEXT("PFSIM one to a ball: ball loose, two of a side in each other %.2f%%, within 2 m %.1f%% of the time; a keeper dived and a team-mate had it: %lld, he stayed up %lld"), A[25] ? 100.0 * A[26] / A[25] : 0.0, A[25] ? 100.0 * A[27] / A[25] : 0.0, (long long)A[24], (long long)A[29]); }
	UE_LOG(LogPF, Display, TEXT("PFSIM total: %d matches, %.2f goals/match, %.1f shots/match, stuck %d, %.1fs"), N, TotGoals / float(FMath::Max(1, N)), TotShots / float(FMath::Max(1, N)), Stuck, FPlatformTime::Seconds() - T0);
	UE_LOG(LogPF, Display, TEXT("PFSIM home side: won %d, drew %d, lost %d (%.0f%% won)"), Wins, Draws, Losses, 100.f * Wins / FMath::Max(1, N));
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
	FString S; bool bCam32 = false;
	// v0.34: the mouse game is the game now (a test's command line, which plays with the pad or watches, says so itself with -pfmouse)
	{ const TCHAR* Cl = FCommandLine::Get(); bool bTest = false; for (const TCHAR* At = FCString::Stristr(Cl, TEXT("-pf")); At; At = FCString::Stristr(At + 3, TEXT("-pf"))) if (FCString::Strnicmp(At, TEXT("-pfno"), 5)) bTest = true; bMouse28 = FPFMatch::Draw34() && (!bTest || FParse::Param(Cl, TEXT("pfmouse"))); }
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
			if (K == TEXT("numbers")) RateOpt = FMath::Clamp(FCString::Atoi(*V), 0, 2);   // v0.19.4
			if (K == TEXT("menulife")) MenuLife = FCString::Atoi(*V) ? 1 : 0;   // v0.21.2
			if (K.StartsWith(TEXT("kit24_")) && FCString::Atoi(*V) == 2) KitOwn.Add(K.Mid(6), 2);   // v0.23.2
			if (K == TEXT("cam32")) bCam32 = true;   // v0.32
			if (K == TEXT("mouse34") && bMouse28) bMouse28 = FCString::Atoi(*V) != 0;   // v0.34
			if (K == TEXT("voice31")) Voice31 = FCString::Atoi(*V) ? 1 : 0;   // v0.31
			if (K == TEXT("help31")) Help31 = FMath::Max(0, FCString::Atoi(*V));   // v0.31
			if (K == TEXT("board29")) Board29 = FMath::Clamp(FCString::Atoi(*V), 0, PFView28::Boards - 1);   // v0.29
			if (K == TEXT("view28")) View28 = FMath::Clamp(FCString::Atoi(*V), 0, PFView28::Num - 1);   // v0.28
			if (K == TEXT("feel28")) { Feel28Opt = FMath::Clamp(FCString::Atoi(*V), 0, PFFeelPick::Num - 1); }
			if (K == TEXT("speed")) SpeedOpt = FMath::Clamp(FCString::Atoi(*V), 0, 2);
		}
	}
	// v0.32 cam32 (-pfnocam32): the TV gantry, with the stands in the picture, is the pad's first camera (the old one showed grass and nothing else).
	// Once for everybody who still had the old one; a view picked after that is theirs
	if (!bCam32 && View28 == 0 && PF::Ship(TEXT("cam32"))) View28 = 10;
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
	const bool b34 = MatchActor && (MatchActor->Match.Drawn34() || MatchActor->Match.Setup.Mode35 == FPFMatch::MD_Tsu); float Hs = b34 ? 1.2f : 0.6f;   // v0.34 (owner: "the players have to be a lot bigger"): the mouse game, a man about a sixth of the screen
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
	{ static const bool b21 = PF::Ship(TEXT("speed21")); const float K23 = (b21 && PF::Ship(TEXT("speed23")) ? 0.95f : 1.f) * (b21 && PF::Ship(TEXT("speed23")) && PF::Ship(TEXT("speed28")) ? 0.95f : 1.f), Sp[] = { b21 ? 0.59f * K23 : 0.74f, FPFMatch::NormalSpeed, b21 ? 0.76f * K23 : 0.95f }; FPFMatch::GameSpeed = Sp[FMath::Clamp(SpeedOpt, 0, 2)]; }
	FPFMatch::ViewOpt = ViewWas; if (ViewWas > 0) { const FPFView28& V = PFView28::Get(ViewWas); FPFMatch::CamZoom = 1.f; FPFMatch::CamLead = V.Lead; FPFMatch::CamBiasY = 0.f; FPFMatch::CamSpeed = V.Speed; FPFMatch::bCamLock = false; FPFMatch::CamDead = 0.06f; return; }   // v0.28
	FPFMatch::CamZoom = Cp.Zoom;   // v0.9.1: the zoom frames the pitch; HeightScale alone sets the players' size (owner: "players 40% smaller")
}

// v0.28: the fifteen views (PFView28.h). 0 is the game's own camera with its presets, which stay as they were
void UPFFlow::ViewStep(int32 D) { View28 = (View28 + D + PFView28::Num) % PFView28::Num; ViewCheck(); SaveOptions(); }
FString UPFFlow::ViewName() const { return View28 > 0 ? FString::Printf(TEXT("%d  %s"), View28, PFView28::Get(View28).Name) : FString(TEXT("OFF")); }
void UPFFlow::ViewCheck()
{
	static int32 Cv = -1; static const bool bCv = FParse::Value(FCommandLine::Get(), TEXT("pfview="), Cv); if (bCv && Cv >= 0) View28 = FMath::Clamp(Cv, 0, PFView28::Num - 1);
	static int32 Cb = -1; static const bool bCb = FParse::Value(FCommandLine::Get(), TEXT("pfboardcam="), Cb); if (bCb && Cb >= 0) Board29 = FMath::Clamp(Cb, 0, PFView28::Boards - 1);
	if (FPFMatch::BoardView >= 0) View28 = FPFMatch::BoardView;
	const int32 V = MatchActor && MatchActor->Match.Setup.Mode35 ? MatchActor->Match.ModeView35() : !MatchActor || MatchActor->Match.OpeningNow() || bManageView || MatchActor->Match.Drawn34() ? 0 : MatchActor->Match.Setup.MouseTeam >= 0 ? PFView28::Mouse + Board29 : View28;
	const bool b34 = MatchActor && (MatchActor->Match.Drawn34() || MatchActor->Match.Setup.Mode35 == FPFMatch::MD_Tsu); if (b34 != bWas34) { bWas34 = b34; ApplyCamera(); }   // v0.34
	if (V != ViewWas) { ViewWas = V; ApplyCamera(); }
}

void UPFFlow::SaveOptions()
{
	ApplyCamera();
	FString Kits24; for (const auto& K : KitOwn) if (K.Value == 2) Kits24 += FString::Printf(TEXT("kit24_%s=2\n"), *K.Key);
	FFileHelper::SaveStringToFile(Kits24 + FString::Printf(TEXT("music=%d\nsfx=%d\nhalflen=%d\ncam12b=%d\nsize=%d\nspeed=%d\nnumbers=%d\nmenulife=%d\nview28=%d\nfeel28=%d\nboard29=%d\nhelp31=%d\nvoice31=%d\nmouse34=%d\ncam32=1\n"), MusicVol, SfxVol, FriendlyLen, CameraOpt, SizeOpt, SpeedOpt, RateOpt, MenuLife, View28, Feel28Opt, Board29, Help31, Voice31, bMouse28 ? 1 : 0), *(FPaths::ProjectSavedDir() / TEXT("pf_options.txt")));
	if (Music) Music->SetVolumeMultiplier((MusicName == TEXT("crowd_loop") ? 0.55f * SfxVol : 0.45f * MusicVol) / 10.f);
}

void UPFFlow::PlaySfx(FName Name, float Volume)
{
	if (Play26(Name, Volume)) return;   // v0.26
	Volume *= SfxVol / 10.f;
	if (Volume <= 0.f) return;
	if (Name.IsNone() || !WorldRef.IsValid()) return;
	TObjectPtr<USoundBase>* F = Sounds.Find(Name);
	if (!F) { const PFFrame25::FLoad Note(TEXT("sound"), Name.ToString()); USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/PF/Audio/%s.%s"), *Name.ToString(), *Name.ToString())); F = &Sounds.Add(Name, S); }
	if (*F) UGameplayStatics::PlaySound2D(WorldRef.Get(), *F, Volume);
}

USoundBase* UPFFlow::FindSound(FName Name)
{
	TObjectPtr<USoundBase>* F = Sounds.Find(Name);
	if (!F) { const PFFrame25::FLoad Note(TEXT("sound"), Name.ToString()); USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/PF/Audio/%s.%s"), *Name.ToString(), *Name.ToString())); F = &Sounds.Add(Name, S); }
	return *F;
}

void UPFFlow::StopCrowdLayers()
{
	RainLoop26(nullptr);
	for (TObjectPtr<UAudioComponent>* L : { &CrowdHi, &Chant }) if (*L) { if (Audio26()) (*L)->FadeOut(0.45f, 0.f); else (*L)->Stop(); *L = nullptr; }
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
	Hush26 = FMath::FInterpConstantTo(Hush26, Audio26() && bPause ? 0.35f : 1.f, Dt, 3.f);   // v0.26: held down behind the pause menu
	const float Base = 0.55f * SfxVol / 10.f * Hush26;
	RainLoop26(&M);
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
	const bool bSoft = Audio26() && Music; if (Music) { if (bSoft) Music->FadeOut(0.45f, 0.f); else Music->Stop(); Music = nullptr; }
	StopCrowdLayers();   // v0.10.3
	if (Name.IsNone() || !WorldRef.IsValid()) return;
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/PF/Audio/%s.%s"), *Name.ToString(), *Name.ToString())))
	{
		Music = UGameplayStatics::CreateSound2D(WorldRef.Get(), S, (Name == TEXT("crowd_loop") ? 0.55f * SfxVol : 0.45f * MusicVol) / 10.f + 0.0001f, 1.f, 0.f, nullptr, true);
		if (Music) { if (bSoft) Music->FadeIn(0.45f); else Music->Play(); }
	}
}

void UPFFlow::Go(EPFScreen S)
{
	Screen = S; Sel = 0; bPause = false; ScreenT = 0;
	SetMusic(S == EPFScreen::Title ? FName(TEXT("music_title")) : S == EPFScreen::Match ? FName(TEXT("crowd_loop")) : FName(TEXT("music_menu")));
}

UTexture2D* UPFFlow::GetTex(const FString& Path)
{
	if (TObjectPtr<UTexture2D>* T = TexCache.Find(Path)) return *T;
	if (Path.EndsWith(TEXT("#g")))
	{
		// v0.18: the picture in grey (a sticker not found yet); "<path>#n#g" keeps hard pixels
		FString Src = Path.LeftChop(2); const bool bNear = Src.EndsWith(TEXT("#n")); if (bNear) Src.LeftChopInline(2);
		TArray<uint8> Raw; int32 Wd = 0, Ht = 0; UTexture2D* Gt = nullptr;
		if (PF::LoadPngRaw(Src, Raw, Wd, Ht))
		{
			for (int32 i = 0; i + 3 < Raw.Num(); i += 4) { const uint8 L = uint8(FMath::Clamp(Raw[i] * 0.11f + Raw[i + 1] * 0.59f + Raw[i + 2] * 0.30f, 0.f, 255.f)); Raw[i] = Raw[i + 1] = Raw[i + 2] = L; }   // B G R A
			Gt = PF::MakeTexture(Raw, Wd, Ht, true, !bNear, !bNear);
		}
		TexCache.Add(Path, Gt);
		if (Path.Contains(TEXT("/Portraits/"))) { static TArray<FString> UsedG; UsedG.Add(Path); if (UsedG.Num() > 120) { for (int32 i = 0; i < 40; ++i) TexCache.Remove(UsedG[i]); UsedG.RemoveAt(0, 40); } }
		return Gt;
	}
	if (Path.EndsWith(TEXT("#n"))) { UTexture2D* Nt = PF::LoadTexture(Path.LeftChop(2), true, false, false); TexCache.Add(Path, Nt); return Nt; }   // v0.13: hard pixels, for pixel art drawn larger than it is
	const bool bPx = Path.Contains(TEXT("/c98/px/")), bBg = Path.Contains(TEXT("/c98/bg/"));   // v0.13: pixel chrome stays hard; the painted scenes are drawn one to one
	const bool bFr = !bPx && (Path.Contains(TEXT("/coupe/")) || Path.Contains(TEXT("/Nations/")) || Path.Contains(TEXT("/Portraits/")) || Path.Contains(TEXT("/c98/")) || Path.Contains(TEXT("/Images/")));
	UTexture2D* T = nullptr;
	if (Path.Contains(TEXT("/figures/")) || Path.Contains(TEXT("/busts/")))
	{
		TArray<uint8> Raw; int32 Wd = 0, Ht = 0; FString Nt, Kd;   // v0.13: an edited kit colours the figure too
		if (PF::LoadPngRaw(Path, Raw, Wd, Ht)) { if (FPaths::GetBaseFilename(Path).Split(TEXT("_"), &Nt, &Kd, ESearchCase::IgnoreCase, ESearchDir::FromEnd)) PFWorld::RecolourFigure(Raw, Wd, Ht, Nt, Kd); T = PF::MakeTexture(Raw, Wd, Ht, true, true, true); }
	}
	else T = PF::LoadTexture(Path, true, bFr || Path.Contains(TEXT("/nov28/")), bFr && !bBg);
	if (T && (Path.EndsWith(TEXT("foil.png")) || Path.EndsWith(TEXT("sheen.png")))) { T->AddressX = TA_Wrap; T->AddressY = TA_Wrap; T->UpdateResource(); }   // v0.11: the menu kit is HD art drawn at any size (bilinear)
	TexCache.Add(Path, T);
	if (Path.Contains(TEXT("/Portraits/")))
	{
		// v0.13: 704 portraits: the ones longest ago loaded make room
		static TArray<FString> Used; Used.Add(Path);
		if (Used.Num() > 220) { for (int32 i = 0; i < 60; ++i) TexCache.Remove(Used[i]); Used.RemoveAt(0, 60); }
	}
	return T;
}

void UPFFlow::StartMatch(const FPFMatchSetup& S, TFunction<void(const FPFMatch&)> OnDone)
{
	if (!MatchActor && WorldRef.IsValid()) MatchActor = WorldRef->SpawnActor<APFMatchActor>();
	for (auto It = TexCache.CreateIterator(); It; ++It) if (It.Key().Contains(TEXT("/c98/bg/"))) It.RemoveCurrent();   // v0.13: the painted scenes make room for the ground
	BgUse.Reset();
	{ static const bool bTac = PF::Ship(TEXT("tactics19")); FPFMatchSetup S2 = S; if (bTac) TacApply(S2); Tac.bOpen = false;
		// v0.34: with the mouse picked, the cup and your own team are played with it too (they knew only the pad)
		if (!S2.Mode35 && bMouse28 && FPFMatch::Draw34() && S2.MouseTeam < 0 && !S2.bTraining && !S2.bWatchOnly && S2.Home.bHuman != S2.Away.bHuman) { S2.MouseTeam = S2.Home.bHuman ? 0 : 1; S2.Home.bHuman = S2.Away.bHuman = false; S2.bWatchOnly = true; }
		if (Screen != EPFScreen::Friendly && Screen != EPFScreen::PreMatch && PF::Ship(TEXT("kitpick24"))) for (int32 t = 0; t < 2; ++t) { const FPFTeamSetup& T = t ? S2.Away : S2.Home; if ((T.bHuman || (FPFMatch::Draw34() && S2.MouseTeam == t)) && !S2.bTraining && KitOwn.FindRef(T.TacKey.IsEmpty() ? T.ClubSlug : T.TacKey) == 2 && KitOk24(S2, t, true)) KitSwap24(S2, t, true); }   // v0.23.2: the kit you chose for this side last time
		MatchActor->StartMatch(S2); }   // v0.19: the player's side as he last set it
	Warm25();
	MatchDone = OnDone; AfterResult = nullptr;
	// v0.18: B on the kick-off screen goes back here (the friendly's last screen, the cup, My Nation, the career)
	PreMatchFrom = Screen == EPFScreen::Match || Screen == EPFScreen::Result || Screen == EPFScreen::PreMatch ? EPFScreen::Main : Screen; PreMatchSel = Sel;
	Go(EPFScreen::PreMatch);
	PreMatchT = 0;
}

// v0.13: a nation against a nation, dressed; Side 0 home, 1 away, 2 watch
FPFMatchSetup UPFFlow::NationMatch(const FPFClub& H, const FPFClub& A, int32 Side)
{
	FPFMatchSetup S;
	S.Seed = FPlatformTime::Cycles64();
	S.Home = PFWorld::NationTeam(H);
	S.Away = PFWorld::NationTeam(A);
	PFWorld::DressTeams(S, H.Kits, A.Kits);
	if (Screen == EPFScreen::Friendly)
	{
		if (KitPickH) { S.Home.bAwayKit = KitPickH == 2; S.Home.Kit = KitPickH == 2 ? H.Kits.Away : H.Kits.Home; if (!KitPickA) { S.Away.bAwayKit = PFWorld::KitsClash(S.Home.Kit, A.Kits.Home); S.Away.Kit = S.Away.bAwayKit ? A.Kits.Away : A.Kits.Home; } }
		if (KitPickA) { S.Away.bAwayKit = KitPickA == 2; S.Away.Kit = KitPickA == 2 ? A.Kits.Away : A.Kits.Home; }
		PFWorld::DressKeepers(S);
		S.Venue = Venues()[FriendlyVenue % Venues().Num()].Id; S.Weather = FriendlyWx;
	}
	S.Home.bHuman = Side == 0;
	S.Away.bHuman = Side == 1;
	S.bWatchOnly = Side == 2;
	S.StadiumSlug = H.Stadium;
	static const TCHAR* Stages[] = { TEXT("Daylight"), TEXT("Sunset"), TEXT("Floodlit_Night") };
	S.Stage = Stages[FriendlyStage % 3];
	S.HalfSeconds = PFLen28::Secs(FriendlyLen % 4);
	{ float Hl = 0.f; if (FParse::Value(FCommandLine::Get(), TEXT("pfhalflen="), Hl) && Hl > 5.f) S.HalfSeconds = Hl; }   // v0.10.3 test hook: short halves (clock / half-time / full-time captures)
	return S;
}

void UPFFlow::StartFriendly()
{
	const TArray<FPFClub>& C = PFWorld::Nations();
	if (!C.IsValidIndex(FriendlyHome) || !C.IsValidIndex(FriendlyAway)) return;
	if (Screen != EPFScreen::Friendly) Screen = EPFScreen::Friendly;
	FPFMatchSetup S = NationMatch(C[FriendlyHome], C[FriendlyAway], FriendlySide);
	static const bool bMs = FParse::Param(FCommandLine::Get(), TEXT("pfmouse"));
	if ((bMouse28 && FriendlySide != 2) || bMs) { S.MouseTeam = FriendlySide == 1 ? 1 : 0; S.Home.bHuman = S.Away.bHuman = false; S.bWatchOnly = true; }   // v0.28: the side plays itself until the mouse says something
	StartMatch(S, [this](const FPFMatch&) { Go(EPFScreen::Result); });
}

// v0.11 -pfmenushots: every menu screen in turn (a throwaway career for the career screens - never saved), one screenshot
// each to Saved/Screenshots/<platform>/menu_<nn>_<name>.png, then quit
void UPFFlow::MenuShotsTick(float Dt)
{
	static const TCHAR* Names[] = { TEXT("title"), TEXT("nation_store_street"), TEXT("nation_store_street2"), TEXT("nation_store_tap"), TEXT("nation_store_tap_wall"), TEXT("nation_club_type"), TEXT("main"), TEXT("main_play"), TEXT("main_nation"), TEXT("main_album"), TEXT("main_editor"), TEXT("friendly"), TEXT("friendly_away"), TEXT("friendly_rows"), TEXT("friendly_rain"), TEXT("friendly_snow"), TEXT("friendly_night"), TEXT("options"), TEXT("options_controls"),
		TEXT("cup_pick"), TEXT("cup_groups"), TEXT("cup_bracket"), TEXT("cup_pens"), TEXT("cup_trophy"), TEXT("nation_hub"), TEXT("nation_opponent"),
		TEXT("nation_team"), TEXT("nation_pick"), TEXT("nation_packs"), TEXT("nation_open"), TEXT("nation_open_done"), TEXT("nation_album"), TEXT("nation_page"), TEXT("nation_zoom"), TEXT("nation_zoom_rubis"), TEXT("nation_club"), TEXT("nation_message"), TEXT("nation_store"), TEXT("nation_store_wall"), TEXT("nation_store_counter"), TEXT("nation_store_promo"), TEXT("nation_open_promo"), TEXT("intcup_start"), TEXT("intcup_groups"),
		TEXT("edit_home"), TEXT("edit_nations"), TEXT("edit_nation"), TEXT("edit_squad"), TEXT("edit_player"), TEXT("edit_sticker"), TEXT("edit_import"), TEXT("typing"), TEXT("prematch"), TEXT("prematch_ground"), TEXT("prematch_second"), TEXT("pause"), TEXT("pause_tactics"), TEXT("result"), TEXT("nation_zoom_grey"), TEXT("nation_tactics"), TEXT("nation_tactics_men"), TEXT("nation_tactics_men2"), TEXT("main_room"), TEXT("room_trophies"), TEXT("room_grounds"), TEXT("room_souvenirs"), TEXT("room_locked") };   // v0.18: a man's prints not found yet, in grey
	const int32 N = UE_ARRAY_COUNT(Names);
	// v0.19 -pfstickers=0,1,..: the shots again for each sticker layout (file names end _s<layout>), one run for the board
	static TArray<int32> Sty; static int32 StyAt = 0; static bool bSty = false;
	if (!bSty) { bSty = true; FString V; if (FParse::Value(FCommandLine::Get(), TEXT("pfstickers="), V, false)) { TArray<FString> Pp; V.ParseIntoArray(Pp, TEXT(","), true); for (const FString& Q : Pp) Sty.Add(FCString::Atoi(*Q)); } if (Sty.Num()) UPFNation::SetStickerStyle(Sty[0]); }
	if (MenuShot >= N && StyAt + 1 < Sty.Num()) { UPFNation::SetStickerStyle(Sty[++StyAt]); MenuShot = 1; MenuShotT = 0.f; return; }
	if (MenuShot >= N) { if (QuitAt < 0) QuitAt = Time + 1.5f; return; }
	const FString Nm = Names[MenuShot];
	{ static FString Only; static bool bRead = false; if (!bRead) { bRead = true; FParse::Value(FCommandLine::Get(), TEXT("pfmenuonly="), Only, false); }   // v0.14: -pfmenuonly=a,b shoots only those
	  if (MenuShot > 0 && !Only.IsEmpty() && !(TEXT(",") + Only + TEXT(",")).Contains(TEXT(",") + Nm + TEXT(","))) { MenuShot++; MenuShotT = 0.f; return; } }
	if (FParse::Param(FCommandLine::Get(), TEXT("pfpensfilm")) && Nm == TEXT("cup_pens") && MenuShotT > 0.f) return;   // v0.31, test: PFPens31.cpp films it and ends the run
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
		UPFNation* Na = UPFNation::Get(this);
		if (MenuShot == 0 && Na) Na->TestFill();
		if (Nm.StartsWith(TEXT("nation_")) && Na)
		{
			Go(EPFScreen::Nation); Na->Sel = 0;
			static const TMap<FString, EPFNScreen> Sc = { { TEXT("nation_hub"), EPFNScreen::Hub }, { TEXT("nation_opponent"), EPFNScreen::Opponent }, { TEXT("nation_team"), EPFNScreen::Team }, { TEXT("nation_pick"), EPFNScreen::Team }, { TEXT("nation_packs"), EPFNScreen::Packs }, { TEXT("nation_open"), EPFNScreen::Packs },
				{ TEXT("nation_open_done"), EPFNScreen::Open }, { TEXT("nation_album"), EPFNScreen::Album }, { TEXT("nation_page"), EPFNScreen::Page }, { TEXT("nation_zoom"), EPFNScreen::Zoom }, { TEXT("nation_zoom_rubis"), EPFNScreen::Zoom }, { TEXT("nation_zoom_grey"), EPFNScreen::Zoom }, { TEXT("nation_club"), EPFNScreen::Club }, { TEXT("nation_message"), EPFNScreen::Packs }, { TEXT("nation_store"), EPFNScreen::Store }, { TEXT("nation_store_wall"), EPFNScreen::Store }, { TEXT("nation_store_counter"), EPFNScreen::Store }, { TEXT("nation_store_promo"), EPFNScreen::Store }, { TEXT("nation_open_promo"), EPFNScreen::Open } };
			Na->Screen = Sc.FindRef(Nm);
			if (Nm.StartsWith(TEXT("nation_tactics")))   // v0.19
			{
				bTacNoSave = true; Na->OpenTactics(EPFNScreen::Hub); Tac.Row = 4; Tac.T = PFTactics::Styles()[3].T; Tac.T.Width = 4; Tac.T.Style = 255;
				if (Nm != TEXT("nation_tactics")) { Tac.bMen = true; Tac.Form = Nm == TEXT("nation_tactics_men") ? TEXT("4-4-2") : TEXT("4-2-3-1"); if (Tac.OnForm) Tac.OnForm(Tac); const PFTactics::FForm* Fm = PFTactics::FindForm(Tac.Form); for (int32 i = 1; i < 11; ++i) Tac.O[i] = PFTactics::Legal(PFTactics::PlaceOf(Fm->Roles[i], Fm->Slots[i]), FPFOrders{ uint8(i % 4), uint8((i + 1) % 4) }); Tac.Man = 9; }
			}
			FPFPadState Pd; Pd.pA = true;
			if (Nm == TEXT("nation_team")) Na->Sel = 9;
			if (Nm == TEXT("nation_pick")) { Na->Sel = 6; Na->Tick(0.f, Pd); }
			if (Nm == TEXT("nation_open")) { Na->Sel = 2; Na->Tick(0.f, Pd); Na->OpenT = 1.5f; Na->Shown = 2; }
			if (Nm == TEXT("nation_open_done")) { Na->OpenCards[0] = 5 * 8 + 2; Na->OpenCards[1] = 190 * 8 + 4; Na->OpenCards[2] = 400 * 8 + 5; Na->OpenCards[3] = 251 * 8 + 6; Na->OpenCards[4] = 185 * 8 + 7; Na->OpenT = 5.f; Na->PickSlot = 4; Na->Shown = 5; Na->FlipT = -1.f; Na->OpenSum26(); }
			if (Nm == TEXT("nation_open_promo")) { Na->BuyPack(UPFNation::PackPromoIdx, true); Na->Screen = EPFNScreen::Open; Na->OpenT = 5.f; Na->Shown = 5; Na->FlipT = -1.f; Na->OpenSum26(); }   // v0.15.1 (TestFill: never saved)
			if (Nm == TEXT("nation_page")) Na->PageNation = 8;
			// v0.16: the street through the window (two places, traffic well under way), the tap on a shelf and on a high
			// row of the wall (the buy itself comes 0.45 s before the shot, below), typing your team's name
			if (Nm.StartsWith(TEXT("nation_store_street")) || Nm.StartsWith(TEXT("nation_store_tap")))
			{
				Na->Screen = EPFNScreen::Store; Na->StoreEnter(); FPFPadState Pz;
				Na->StoreX = Nm == TEXT("nation_store_street") ? 330.f : Nm == TEXT("nation_store_street2") ? 1290.f : Nm == TEXT("nation_store_tap") ? Na->StorePack[2].GetCenter().X + 2.f : Na->StoreNat[1].GetCenter().X + 2.f;
				Na->Tick(0.016f, Pz); Na->StoreT = Nm == TEXT("nation_store_street2") ? 23.f : 9.f;
				if (Nm == TEXT("nation_store_tap_wall")) { Pz.pA = true; Na->Tick(0.016f, Pz); Na->PackNation = 1; }
			}
			if (Nm == TEXT("nation_club_type")) { Na->Screen = EPFNScreen::Club; AskText(TEXT("NAME YOUR TEAM"), TEXT("Les Bleus de Marcel"), 20, nullptr); }
			if (Nm.StartsWith(TEXT("nation_zoom"))) { Na->ZoomPerson = 8 * 22 + 9; Na->ZoomTier = Nm == TEXT("nation_zoom") ? 7 : 6; }
			if (Nm == TEXT("nation_zoom_grey")) { for (int32 i = 0; i < 22; ++i) { const int32 Pn = 8 * 22 + i; if (Pn != 8 * 22 + 9 && Na->Best(Pn) >= 0 && Na->Best(Pn) < 6) { Na->ZoomPerson = Pn; break; } } Na->ZoomTier = 7; for (int32 t = 7; t >= 0; --t) if (!Na->Own.Contains(Na->ZoomPerson * 8 + t)) { Na->ZoomTier = t; break; } }
			if (Nm == TEXT("nation_message")) { Pd = FPFPadState(); Pd.pY = true; Na->Tick(0.f, Pd); }
			if (Nm.StartsWith(TEXT("nation_store")) && !Nm.StartsWith(TEXT("nation_store_street")) && !Nm.StartsWith(TEXT("nation_store_tap"))) { Na->Screen = EPFNScreen::Store; Na->StoreEnter(); Na->StoreX = Nm == TEXT("nation_store") ? 1150.f : Nm == TEXT("nation_store_wall") ? 1800.f : Nm == TEXT("nation_store_promo") ? Na->StorePromo.GetCenter().X : 2420.f; FPFPadState Pz; Na->Tick(0.016f, Pz); if (Nm == TEXT("nation_store_wall")) { Pz.pA = true; Na->Tick(0.016f, Pz); Na->PackNation = 11; } if (Nm == TEXT("nation_store_counter")) { Pz.pA = true; Na->Tick(0.016f, Pz); } }
		}
		if (Nm.StartsWith(TEXT("intcup_"))) if (UPFCup* Cu = UPFCup::Get(this)) { Go(EPFScreen::Cup); Cu->Enter(true); if (Nm == TEXT("intcup_groups")) Cu->TestAt(0); }
		if (Nm.StartsWith(TEXT("cup_"))) if (UPFCup* Cu = UPFCup::Get(this)) { Go(EPFScreen::Cup); if (Nm == TEXT("cup_pick")) { Cu->Screen = EPFCupScreen::Pick; Cu->Sel = 8; } else Cu->TestAt(Nm == TEXT("cup_groups") ? 0 : Nm == TEXT("cup_bracket") ? 1 : Nm == TEXT("cup_pens") ? 2 : 3); }
		if (Nm.StartsWith(TEXT("edit_"))) if (UPFEditor* Ed = UPFEditor::Get(this)) { Go(EPFScreen::Editor); Ed->Sel = Nm == TEXT("edit_nations") ? 8 : Nm == TEXT("edit_squad") ? 9 : 3; Ed->Nation = 8; Ed->Player = 9; static const TMap<FString, EPFEdScreen> Sc = { { TEXT("edit_home"), EPFEdScreen::Home }, { TEXT("edit_nations"), EPFEdScreen::Nations }, { TEXT("edit_nation"), EPFEdScreen::Nation }, { TEXT("edit_squad"), EPFEdScreen::Squad }, { TEXT("edit_player"), EPFEdScreen::Player }, { TEXT("edit_sticker"), EPFEdScreen::Sticker }, { TEXT("edit_import"), EPFEdScreen::Import } }; Ed->Screen = Sc.FindRef(Nm); }
		if (Nm != TEXT("nation_club_type")) bTyping = false;
		if (Nm == TEXT("typing")) AskText(TEXT("NAME ON THE SHIRT"), FParse::Param(FCommandLine::Get(), TEXT("pfuiaudit")) ? TEXT("WOLFESCHLEGEL-XIMENEZ-PONTEVEC") : TEXT("HAUTEFEUILLE"), 30, nullptr);
		// v0.18 kitcards: -pfkitnation=a,b puts nation a (and b) on the kit screens: Play Now's cards (a home, b away), its
		// kits panel in both second kits, the pre-match in both first kits, the cup's pick, NAME & KIT and the editor's nation
		static TArray<FString> KitNats; static int32 Ka = 0, Kb = 1;
		{
			static bool bKn = false;
			if (!bKn)
			{
				bKn = true; FString V;
				if (FParse::Value(FCommandLine::Get(), TEXT("pfkitnation="), V, false)) V.ParseIntoArray(KitNats, TEXT(","), true);
				const TArray<FPFClub>& Ns = PFWorld::Nations();
				auto Idx = [&Ns](const FString& Id) { return FMath::Max(0, Ns.IndexOfByPredicate([&Id](const FPFClub& X) { return X.Id == Id; })); };
				if (KitNats.Num()) { Ka = Idx(KitNats[0]); Kb = KitNats.Num() > 1 ? Idx(KitNats[1]) : (Ka + 1) % FMath::Max(1, Ns.Num()); }
			}
			if (KitNats.Num())
			{
				FriendlyHome = Ka; FriendlyAway = Kb;
				if (Nm == TEXT("friendly_rows")) KitPickH = KitPickA = 2;
				if (Nm.StartsWith(TEXT("prematch"))) KitPickH = KitPickA = 1;
				if (Nm == TEXT("nation_club")) if (UPFNation* Nk = UPFNation::Get(this)) Nk->KitNation = KitNats[0];
				if (Nm == TEXT("cup_pick")) if (UPFCup* Ck = UPFCup::Get(this)) Ck->Sel = Ka;
				if (Nm == TEXT("edit_nation")) if (UPFEditor* Ek = UPFEditor::Get(this)) Ek->Nation = Ka;
			}
		}
		if (Nm == TEXT("title")) Go(EPFScreen::Title);
		else if (Nm == TEXT("main_play")) { Go(EPFScreen::Main); Sel = 1; }
		else if (Nm == TEXT("main_editor")) { Go(EPFScreen::Main); Sel = 4; }
		else if (Nm == TEXT("friendly_rain")) { Go(EPFScreen::Friendly); PNStage = 2; Sel = 4; FriendlyWx = 1; FriendlyVenue = 1; }
		else if (Nm == TEXT("friendly_snow")) { Go(EPFScreen::Friendly); PNStage = 2; Sel = 4; FriendlyWx = 2; FriendlyVenue = 4; }
		else if (Nm == TEXT("friendly_night")) { Go(EPFScreen::Friendly); PNStage = 2; Sel = 3; FriendlyWx = 0; FriendlyVenue = 9; FriendlyStage = 2; }
		else if (Nm == TEXT("main_nation")) { Go(EPFScreen::Main); Sel = 2; }
		else if (Nm == TEXT("main_room")) { RoomTest33(0); Go(EPFScreen::Main); Sel = 7; }   // v0.33
		else if (Nm.StartsWith(TEXT("room_"))) { const int32 k = Nm == TEXT("room_grounds") ? 1 : Nm == TEXT("room_souvenirs") ? 2 : 0; RoomTest33(k); Go(EPFScreen::Room); RoomT = 0.f; Sel = Nm == TEXT("room_locked") ? 6 : k == 2 ? 3 : 0; }
		else if (Nm == TEXT("main_album")) { Go(EPFScreen::Main); Sel = 3; }
		else if (Nm == TEXT("friendly_away")) { Go(EPFScreen::Friendly); PNStage = 1; Sel = FriendlyAway; }
		else if (Nm == TEXT("main")) Go(EPFScreen::Main);
		else if (Nm == TEXT("friendly")) { Go(EPFScreen::Friendly); PNStage = 0; Sel = FriendlyHome = 8; FriendlyAway = 0; }
		else if (Nm == TEXT("friendly_rows")) { Go(EPFScreen::Friendly); PNStage = 2; Sel = 1; }
		else if (Nm == TEXT("options")) Go(EPFScreen::Options);
		else if (Nm == TEXT("options_controls")) { Go(EPFScreen::Options); bCtl = true; }
		else if (Nm == TEXT("prematch") || Nm == TEXT("prematch_ground")) { FriendlyStage = 0; FriendlyVenue = 0; StartFriendly(); if (Nm == TEXT("prematch_ground")) PreMatchT = 4.f; }
		else if (Nm == TEXT("prematch_second")) { StartFriendly(); if (PreKits24()) KitToggle24(); PreMatchT = 4.f; }
		else if (Nm == TEXT("pause")) { Go(EPFScreen::Match); bPause = true; PauseSel = 0; }
		else if (Nm == TEXT("pause_tactics")) { bTacNoSave = true; Go(EPFScreen::Match); bPause = true; PauseSel = 1; TacOpenMatch(); }
		else if (Nm == TEXT("result"))
		{ RoomTest33(3);   // v0.33: with two pieces just won
			Screen = EPFScreen::Result; ScreenT = 0; bPause = false;
			if (MatchActor && !MatchActor->Match.Events.Num() && MatchActor->Match.P.Num() > 20)   // (the pictures only: a match that has been played, not one stopped at the kick-off)
			{
				FPFMatch& Mt = MatchActor->Match; Mt.Score[0] = 2; Mt.Score[1] = 1; Mt.P[9].Goals = 2; Mt.P[20].Goals = 1; Mt.Shots[0] = 9; Mt.Shots[1] = 7; Mt.Corners[0] = 5; Mt.Corners[1] = 3; Mt.Fouls[0] = 8; Mt.Fouls[1] = 11; Mt.Yellows[1] = 2; Mt.PossT[0] = 54.f; Mt.PossT[1] = 46.f;
				auto Sur = [&](int32 i) { FString L, R, S = Mt.P[i].Setup.Name; if (S.Split(TEXT(". "), &L, &R)) S = R; return S.ToUpper(); };
				Mt.Events = { { 23.f, 0, TEXT("23' ") + Sur(9) }, { 51.f, 1, TEXT("51' ") + Sur(20) }, { 78.f, 0, TEXT("78' ") + Sur(9) } };
			}
		}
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
		if (KitNats.Num() && Nm == TEXT("friendly")) { Sel = FriendlyHome = Ka; FriendlyAway = Kb; }   // v0.18 -pfkitnation (above)
	}
	MenuShotT += Dt;
	if (Nm.StartsWith(TEXT("nation_store_tap")) && MenuShotT >= 1.15f && MenuShotT - Dt < 1.15f) if (UPFNation* Nb = UPFNation::Get(this)) { FPFPadState Pe; Pe.pA = true; Nb->Tick(0.f, Pe); }
	if (Nm == TEXT("nation_open") && MenuShotT > 0.f) { if (UPFNation* Nb = UPFNation::Get(this)) if (Nb->Shown < 3 && Nb->FlipT < 0.f && MenuShotT > 1.f) { FPFPadState Pe; Pe.pA = true; Nb->Tick(0.f, Pe); } }
	const bool bMatch = Nm.StartsWith(TEXT("prematch")) || Nm.StartsWith(TEXT("pause")) || Nm == TEXT("result");
	const float Wait = Nm == TEXT("prematch") ? 2.4f : bMatch ? 4.f : 1.6f;
	if (MenuShotT >= Wait && MenuShotT - Dt < Wait) AuditShot = FString::Printf(TEXT("%02d_%s"), MenuShot, *Nm);
	if (MenuShotT >= Wait && MenuShotT - Dt < Wait) FScreenshotRequest::RequestScreenshot(Sty.Num() ? FString::Printf(TEXT("menu_%02d_%s_s%02d.png"), MenuShot, *Nm, UPFNation::StickerStyle()) : FString::Printf(TEXT("menu_%02d_%s.png"), MenuShot, *Nm), false, false);
	if (MenuShotT >= Wait + 0.6f) { MenuShot++; MenuShotT = 0.f; }
}

// ------------------------------------------------------------------------------------------------ tick
void UPFFlow::Tick(float Dt, const FPFPadState& PadIn)
{
	Time += Dt;
	// v0.13: the mouse points at what is drawn and clicks press its button; Escape is "back" outside a match; typing has its own box
	FPFPadState Pad = PadIn;
	if (TeamTestT >= 0.f) { TeamTestT += Dt; UPFNation* Na = UPFNation::Get(this); if (!Na || !Na->TeamTest(TeamTestT, Pad)) { TeamTestT = -1.f; QuitAt = Time + 1.f; } }   // v0.14
	static const bool bPadShow = FParse::Param(FCommandLine::Get(), TEXT("pfpadhints"));   // test: the controller's button names on every screen
	if (Pad.bPadUsed || bPadShow) bPadLast = true; else if (Pad.bKeyUsed || Pad.pClick || Pad.bMouse) bPadLast = false;
	MouseU = (Pad.Mouse - FVector2D(OX, OY)) / FMath::Max(MU, 0.01f);
	const bool bMenus = Screen != EPFScreen::Match || bPause;
	MouseShow = Screen == EPFScreen::Match && !bPause && MatchActor && MatchActor->Match.Setup.MouseTeam >= 0 ? 4.f : !bMenus ? 0.f : Pad.bMouse || Pad.pClick ? 4.f : FMath::Max(0.f, MouseShow - Dt);
	if (bMenus && MouseShow > 0.f && (Pad.bMouse || Pad.pClick))
		for (int32 i = Hots.Num() - 1; i >= 0; --i)
		{
			const FPFHot& H = Hots[i]; if (!H.B.IsInside(MouseU)) continue;
			if (H.Sel && *H.Sel != H.Idx && H.Key != '<' && H.Key != '>') { *H.Sel = H.Idx; PlaySfx(TEXT("ui_move"), 0.35f); }
			if (Pad.pClick)
			{
				if (H.Sel && *H.Sel != H.Idx) *H.Sel = H.Idx;
				switch (H.Key) { case 'A': Pad.pA = true; break; case 'B': Pad.pB = true; break; case 'X': Pad.pX = true; break; case 'Y': Pad.pY = true; break; case 'Q': Pad.pLB = true; break; case 'E': Pad.pRB = true; break; case '<': Pad.pLeft = true; break; case '>': Pad.pRight = true; break; default: break; }
			}
			if (!H.Sel && !Pad.pClick) continue;
			break;
		}
	if (bMenus && Pad.pRClick) Pad.pB = true;
	if (bMenus && Pad.Wheel > 0) Pad.pDown = true;
	if (bMenus && Pad.Wheel < 0) Pad.pUp = true;
	if (bMenus && Pad.pEsc && !bPause && !bTyping) { Pad.pB = true; Pad.pStart = false; }
	if (bTyping) { TickTyping(Pad); Pad = FPFPadState(); }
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
	const TArray<FPFClub>& C = PFWorld::Nations();
	switch (Screen)
	{
	case EPFScreen::Title:
		if (Pad.pA || Pad.pStart) Go(EPFScreen::Main);
		break;
	case EPFScreen::Main:
	{
		CTickMain(Pad);
		break;
	}
	case EPFScreen::Room: RoomTick33(Pad); break;
	case EPFScreen::Modes: if (UPFModes* Mo = UPFModes::Get(this)) Mo->Tick(Dt, Pad); break;   // v0.35
	case EPFScreen::Friendly:
		CTickFriendly(Pad);
		break;
	case EPFScreen::Match:
	{
		if (!MatchActor) break;
		FPFMatch& M = MatchActor->Match;
		CrowdMix(Dt, M);   // v0.10.3: the crowd bed follows the heat
		if (Pad.pStart && !(bPause && (Tac.bOpen || bCtl))) { bPause = !bPause; PauseSel = 0; }
		if (const TCHAR* Why = AwayNow(); Why && !bPause && !M.bFinished && (M.Setup.MouseTeam >= 0 || (!M.Setup.bWatchOnly && (M.Setup.Home.bHuman || M.Setup.Away.bHuman)))) { bPause = true; PauseSel = 0; PauseWhy = Why; }   // v0.21.5
		if (!bPause) { PauseWhy = nullptr; bQuitAsk = false; }
		// v0.19: push the side up or pull it back (the d-pad while the stick plays, or the keys 1 and 2)
		if (Pad.Push != 0 && !bPause && !M.bFinished && (M.Setup.Home.bHuman || M.Setup.Away.bHuman) && !M.Setup.bWatchOnly) { M.Push(M.Setup.Home.bHuman ? 0 : 1, Pad.Push); PlaySfx(TEXT("ui_move"), 0.5f); }
		// v0.11.1: Back (Tab / View) cycles the camera presets during play, with a toast naming the new one
		ViewCheck();   // v0.28
		UPFModes* Mo35 = M.Setup.Mode35 ? UPFModes::Get(this) : nullptr;   // v0.35
		if (Mo35 && !bPause && Mo35->MatchTick(Pad, Dt, M)) {}
		else if (Mo35 && M.Setup.MouseTeam < 0) {}
		else if (M.Setup.MouseTeam >= 0) { if (!bPause) MouseTick28(Pad, Dt, M); }
		else if (Pad.pBack && !bPause && !bManageView && View28 > 0) { ViewStep(1); if (!View28) ViewStep(1); CamToastT = 2.5f; PlaySfx(TEXT("ui_move"), 0.5f); }
		else if (Pad.pBack && !bPause && !bManageView) { CameraOpt = (CameraOpt + 1) % NumCameras; SaveOptions(); CamToastT = 2.5f; PlaySfx(TEXT("ui_move"), 0.5f); }
		if (!MatchActor || !MatchActor->Match.OpeningNow()) CamToastT = FMath::Max(0.f, CamToastT - Dt);
		if (bPause)
		{
			TArray<FPFMenuItem> Items; if (MatchActor) MatchActor->Match.ViewTick(0.f);   // v0.28: a view chosen here is seen behind the panel
			if (Tac.bOpen) { TacTick(Pad); break; }   // v0.19
			if (bCtl) { if (Pad.pB || Pad.pA || Pad.pStart) { bCtl = false; PlaySfx(TEXT("ui_back"), 0.6f); } break; }   // v0.21.2
			Items.Add({ TEXT("RESUME"), nullptr, nullptr, [this]() { bPause = false; } });
			Items.Add({ TEXT("TACTICS"), nullptr, nullptr, [this]() { TacOpenMatch(); } });
			// v0.15 (owner looked for the camera switch): CAMERA in the pause menu, left/right changes it
			Items.Add({ TEXT("CAMERA"), nullptr, [this, &M](int32 D) { if (M.Drawn34()) { Board29 = (Board29 + (D < 0 ? 2 : 1)) % 3; Wheel34 = 1.f; SaveOptions(); return; } if (M.Setup.MouseTeam >= 0) { BoardStep29(D); return; } CameraOpt = (CameraOpt + D + NumCameras) % NumCameras; SaveOptions(); }, [this, &M]() { if (M.Setup.MouseTeam >= 0) { BoardStep29(1); return; } CameraOpt = (CameraOpt + 1) % NumCameras; SaveOptions(); } });
			Items.Add({ TEXT("NEW VIEW"), nullptr, [this](int32 D) { ViewStep(D); }, [this]() { ViewStep(1); } });   // v0.28: fifteen views from somewhere else
			Items.Add({ TEXT("FEEL"), nullptr, [this](int32 D) { Feel28Opt = (Feel28Opt + D + PFFeelPick::Num) % PFFeelPick::Num; FPFMatch::Feel28 = PFFeelPick::Get(Feel28Opt).Bits; SaveOptions(); }, [this]() { Feel28Opt = (Feel28Opt + 1) % PFFeelPick::Num; FPFMatch::Feel28 = PFFeelPick::Get(Feel28Opt).Bits; SaveOptions(); } });
			Items.Add({ TEXT("GAME SPEED"), nullptr, [this](int32 D) { SpeedOpt = (SpeedOpt + D + 3) % 3; SaveOptions(); }, [this]() { SpeedOpt = (SpeedOpt + 1) % 3; SaveOptions(); } });   // v0.21.5: felt at once
			Items.Add({ TEXT("CONTROLS"), nullptr, nullptr, [this]() { bCtl = true; } });
			Items.Add({ TEXT("QUIT MATCH"), nullptr, nullptr, [this, &M]() { if (!bQuitAsk) { bQuitAsk = true; return; } bPause = false; M.bQuit = true; M.bFinished = true; } });
			MenuInput(Items, PauseSel, Pad); if (PauseSel != Items.Num() - 1) bQuitAsk = false;
			if (Pad.pB) { if (bQuitAsk) bQuitAsk = false; else bPause = false; }
			break;
		}
		FPFPadInput In;
		In.Move = Pad.bBenchPad ? FVector2D::ZeroVector : Pad.Move; In.bSprint = Pad.bSprint;
		// v0.7 (owner): A pass, B shoot (hold for power), X cross, Y through ball, LB + B chip, LB on its own switches; right stick flicks = skills
		In.bPass = Pad.pA; In.bLob = Pad.pX; In.bThrough = Pad.pY; In.bSwitch = Pad.pLB;
		In.bPassHeld = Pad.bA; In.bThroughHeld = Pad.bY; In.bLobHeld = Pad.bX;   // v0.10: hold X to fill the cross bar   // v0.9.8: hold A / Y to fill the pass power bar
		In.bShootHeld = Pad.bB; In.bShootPressed = Pad.pB; In.bShootReleased = Pad.rB; In.bChipMod = Pad.bLB;
		In.bFinesseMod = Pad.bRB;   // v0.16: RB + B, the finesse shot
		In.bFeintL = Pad.pFlickL; In.bFeintR = Pad.pFlickR; In.Look = Pad.Look; if (Mo35) Mo35->MatchPad(Pad, Dt, M, In);   // v0.10: right stick up / down = set-piece height
		const int32 Sub = (bManageView && M.Highlight <= 0.f) ? 8 : 1;
		for (int32 k = 0; k < Sub && !M.bFinished; ++k) M.Tick(Dt, k == 0 ? In : FPFPadInput());
		// sounds (muted while a managed match runs at speed, except the big moments)
		TSet<FName> Played;
		for (FName N : M.Sfx)
		{
			if (N.IsNone() || Played.Contains(N)) continue;
			Played.Add(N);
			if (Sub > 1 && !N.ToString().StartsWith(TEXT("whistle")) && N != FName(TEXT("crowd_goal")) && N != FName(TEXT("net"))) continue;
			if (Audio26()) MatchSfx26(N, M); else PlaySfx(N, N.ToString().StartsWith(TEXT("crowd")) ? 0.8f : 0.7f);
		}
		M.Sfx.Reset(); if (Sub == 1) { Touches26(M); Voice31Tick(M); }
		if (M.bFinished)
		{
			RoomMatch33(M);   // v0.33
			auto Done = MatchDone; MatchDone = nullptr;
			if (Done) Done(M); else Go(EPFScreen::Result);
		}
		break;
	}
	case EPFScreen::Result:
		ScreenT += Dt;
		if (ScreenT > 1.f && (Pad.pA || Pad.pB || Pad.pStart)) { TFunction<void()> Af = AfterResult; AfterResult = nullptr; if (Af) Af(); else { Go(EPFScreen::Main); Sel = 1; } break; }   // v0.9.4: a pass pressed at the whistle no longer skips it
		{
			// long playtests (-pfautopad): straight into the next friendly, new clubs, ground and kick-off time
			static const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("pfautopad"));
			static float ResT = 0; ResT += Dt;
			if (bAuto && AfterResult && ScreenT > 3.f) { TFunction<void()> Af = AfterResult; AfterResult = nullptr; Af(); break; }   // a My Nation match under test
			if (AfterResult) ResT = 0;   // v0.13: a cup or My Nation match goes on to its own next screen, never to a random friendly
			if (bAuto && !AfterResult && ResT > 3.f && C.Num() > 1)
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
		if (bCtl) { if (Pad.pB || Pad.pA || Pad.pStart) { bCtl = false; PlaySfx(TEXT("ui_back"), 0.6f); } break; }
		TArray<FPFMenuItem> Items = CItems(EPFScreen::Options);
		if (MenuInput(Items, Sel, Pad)) break;
		if (Pad.pB) { Go(EPFScreen::Main); Sel = 5; }
		break;
	}
	case EPFScreen::PreMatch:
		if (Tac.bOpen) { TacTick(Pad); break; }   // v0.19.4: the tactics from the kick-off screen
		PreMatchT += Dt;
		if (Pad.pY && PreMatchT > 0.3f && ShotsLeft <= 0 && PreKits24()) { KitToggle24(); PlaySfx(TEXT("ui_select"), 0.6f); break; }   // v0.23.2
		if (Pad.pX && PreMatchT > 0.3f && ShotsLeft <= 0 && PreTactics()) { TacOpenMatch(); PlaySfx(TEXT("ui_select"), 0.6f); break; }
		{
			// v0.18 (owner: "When we go into kickoff, and if we want to back out, allow us to back out. Right now it just says
			// kickoff"): B (or Esc, which is B in the menus) goes back to the screen the match was started from, whatever the
			// match (a friendly, the Coupe, the International Cup, My Nation, the career): nothing was played, nothing is saved.
			// v0.9.4's back-out only worked with no MatchDone, and every match has one now. -pfnokickback: as v0.17.
			static const bool bKickBack = PF::Ship(TEXT("kickback"));
			if (bKickBack && Pad.pB && PreMatchT > 0.3f && ShotsLeft <= 0)
			{
				const EPFScreen To = PreMatchFrom; const int32 S0 = PreMatchSel;
				MatchDone = nullptr; if (To == EPFScreen::Career) bManageView = false;
				Go(To); Sel = S0; PlaySfx(TEXT("ui_move"), 0.6f);
				UE_LOG(LogPF, Display, TEXT("PF kick-off screen: backed out to screen %d"), int32(To));
				break;
			}
			if (!bKickBack && Pad.pB && PreMatchT > 0.3f && Screen == EPFScreen::PreMatch && !MatchDone && ShotsLeft <= 0) { Go(EPFScreen::Friendly); break; }   // v0.9.4: back out of a friendly before kick-off
		}
		if (Pad.pA || Pad.pStart || (MatchActor && MatchActor->Match.Setup.bWatchOnly && (MatchActor->Match.Setup.MouseTeam < 0 || FParse::Param(FCommandLine::Get(), TEXT("pfmouse"))) && PreMatchT > 2.f) || ShotsLeft > 0 || ((FParse::Param(FCommandLine::Get(), TEXT("pfautopad")) || FCString::Strifind(FCommandLine::Get(), TEXT("pfrestart=")) != nullptr) && PreMatchT > 2.f)) { Go(EPFScreen::Match); PlaySfx(TEXT("whistle_short"), 0.7f); CamToastT = 4.f; }   // v0.15: the camera toast at kick-off says how to change it
		break;
	case EPFScreen::Career:
		if (UPFCareer* Car = UPFCareer::Get(this)) Car->Tick(Dt, Pad);
		break;
	case EPFScreen::Nation:
		if (UPFNation* Na = UPFNation::Get(this)) Na->Tick(Dt, Pad);
		break;
	case EPFScreen::Cup:
		if (UPFCup* Cu = UPFCup::Get(this)) Cu->Tick(Dt, Pad);
		break;
	case EPFScreen::Editor:
		if (UPFEditor* Ed = UPFEditor::Get(this)) Ed->Tick(Dt, Pad);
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
	if (UiRec && Tint.A > 0.15f) UiRec->Add(FString::Printf(TEXT("p\t%.1f\t%.1f\t%.1f\t%.1f\t%s"), X, Y, X + W, Y + H, *Path));
	FCanvasTileItem It(FVector2D(FMath::RoundToFloat(X), FMath::RoundToFloat(Y)), T->GetResource(), FVector2D(FMath::RoundToFloat(W), FMath::RoundToFloat(H)), Tint);
	It.BlendMode = SE_BLEND_Translucent;
	C->DrawItem(It);
}

void UPFFlow::Box(UCanvas* C, float X, float Y, float W, float H, FLinearColor Col)
{
	if (UiRec && Col.A > 0.15f) UiRec->Add(FString::Printf(TEXT("b\t%.1f\t%.1f\t%.1f\t%.1f\t%s"), X, Y, X + W, Y + H, *Col.ToFColor(true).ToHex()));
	FCanvasTileItem It(FVector2D(X, Y), GWhiteTexture, FVector2D(W, H), Col);
	It.BlendMode = SE_BLEND_Translucent;
	C->DrawItem(It);
}

// v0.11: every menu stands on the ISS Deluxe backdrop - the blue grid tile of the owner's title-screen kit, a royal glow
// from the top, faint scanlines and the gold ball as a watermark (the old broadcast photo plates are no longer drawn)
void UPFFlow::DrawBackground(UCanvas* C, float Dim)
{
	BeginLayout(C);
	if (Photo29() && PhotoDraw29(C, TEXT("menu"), FMath::Max(0.35f, Dim))) return;   // v0.29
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

void UPFFlow::DrawMatchHUD(UCanvas* C, const FPFMatch& M)
{
	if (bPause) return;   // v0.13: the pause panel has the score; nothing sits under its hint bar
	if (M.OpeningNow()) { DrawOpening(C, M); return; }   // v0.19.4
	const float W = C->ClipX, H = C->ClipY;
	const bool bNew = !FPFMatch::bOldAtmos;   // v0.10.3: -pfoldatmos draws the v0.10.2 HUD
	// v0.10 bug fix (owner's screenshots: the band and the radar sat over players near the bottom): who is on screen
	// behind a part of the HUD - a man's body runs from his head to his feet (66 sprite pixels), the ball is a point
	static const bool bKey20 = PF::Ship(TEXT("hudfade20"));   // v0.20 (play test: it greyed out for any man who ran by): only for the man on the ball and your own man
	auto Behind = [&](float X0, float Y0, float X1, float Y1)
	{
		for (int32 i = 0; i < M.HeadScreen.Num(); ++i)
		{
			const FVector2D Hs = M.HeadScreen[i];
			if (Hs.X < -1e8f || (bKey20 && i != M.Ball.Owner && (i != M.Human || M.Setup.bWatchOnly))) continue;
			if (Hs.X > X0 - 10 * U && Hs.X < X1 + 10 * U && Hs.Y + 66.f * M.DrawSpriteScale > Y0 && Hs.Y < Y1) return true;
		}
		return false;
	};
	const bool bPad = M.Human >= 0 && !M.Setup.bWatchOnly && M.P.IsValidIndex(M.Human);
	// radar: v0.10 36% of the width standing up out of the band (19% of the height); v0.10.3 (screenshot fix 7, ISS 10%
	// of the height): 12.5% of the height, up to 31% of the width; it fades when someone on the pitch is behind it
	auto DrawRadar = [&]()
	{
		const bool b34 = M.Drawn34(), bH19 = Hud19(); const float Rs = b34 ? 0.165f : bH19 ? 0.092f : 0.125f;   // v0.19.4
		const float MW = bNew ? FMath::RoundToFloat(FMath::Min(W * 0.31f, H * Rs / 0.25f)) : FMath::RoundToFloat(W * 0.36f);
		const float MH = bNew ? FMath::RoundToFloat(H * Rs) : FMath::RoundToFloat(MW * 0.3f);
		const float MX = FMath::RoundToFloat(W * 0.5f - MW * 0.5f), MY = H - MH - (bH19 ? 24 : 8) * U;
		// v0.19.3: it fades and comes back over a third of a second, and stays faded a moment (it flickered with every man who ran by)
		static float Fd = 0.f, Hold = 0.f, LastT = 0.f; const float Dr = FMath::Clamp(M.AtmosTime - LastT, 0.f, 0.1f); LastT = M.AtmosTime;
		if (Behind(MX, MY, MX + MW, MY + MH)) Hold = 0.8f; else Hold = FMath::Max(0.f, Hold - Dr);
		Fd = FMath::FInterpConstantTo(Fd, Hold > 0.f ? 1.f : 0.f, Dr, 3.f);
		// v0.19.4 (play test: faded in half of all frames): one see-through glass that never changes, the dots always full
		static const bool bGlass = PF::Ship(TEXT("radar194")), bRd195 = PF::Ship(TEXT("hud195"));   // v0.19.5: darker glass (the dots were lost over the crowd)
		const float Al = bGlass ? (b34 ? 0.58f : bRd195 ? 0.82f : 0.62f) : FMath::Lerp(1.f, 0.3f, Fd);
		const float Ad = bGlass ? 1.f :FMath::Lerp(1.f, 0.8f, Fd);   // v0.10 bug fix: the dots stay readable when the box fades (they went to 0.3 with it)
		if (bH19) { const float E = FMath::Max(1.f, FMath::RoundToFloat(2 * U)); Box(C, MX - E, MY - E, MW + 2 * E, MH + 2 * E, PFHex(0x0A1030, Al)); }
		else { const float Uu = MU; CNine(C, TEXT("ring"), (MX - OX) / Uu - 12, (MY - OY) / Uu - 12, MW / Uu + 24, MH / Uu + 24, FMath::Max(Al, 0.5f)); const uint32 Tri[3] = { 0x1F3FB8, 0xF4F1E6, 0xE0262E }; for (int32 i = 0; i < 3; ++i) Box(C, MX + MW * i / 3.f, MY - 6 * U, MW / 3.f + 1, 6 * U, PFHex(Tri[i], FMath::Max(Al, 0.5f))); }   // v0.13
		if (!bH19 && bKey20) Box(C, MX, MY, MW, MH, PFHex(0x0A1030, Al));   // v0.20: the same dark glass as the small one (white dots were lost over a blue and white crowd)
		Box(C, MX, MY, MW, MH, PFHex(0x0F2A54, 0.84f * Al));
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
		const float Dd = FMath::Max(bH19 ? 3.f : 4.f, FMath::RoundToFloat((bH19 ? 7 : 9) * U));
		const bool bBlink = FMath::Fmod(M.MatchClock * 60.f, 0.5f) < 0.3f;
		const bool bRep = M.InReplay() && M.Replay.IsValidIndex(M.ReplayIdx) && M.Replay[M.ReplayIdx].P.Num() > 0;   // v0.19.3: the men as they were, not lined up for the kick-off
		const FLinearColor Sc[2] = { M.SideColour(0), M.SideColour(1) }; const float In = bRd195 ? 51.2f : 52.5f, Iy = bRd195 ? 32.f : 34.f;   // the dots and the ball inside the frame
		for (const FPFPlayer& Pl : bRep ? M.Replay[M.ReplayIdx].P : M.P)
		{
			if (Pl.bSentOff) continue;
			const FVector2D S = RS(FMath::Clamp(float(Pl.Pos.X), -In, In), FMath::Clamp(float(Pl.Pos.Y), -Iy, Iy));
			if (bPad && Pl.Index == M.Human && bBlink) Box(C, S.X - Dd * 0.5f - Lw, S.Y - Dd * 0.5f - Lw, Dd + 2 * Lw, Dd + 2 * Lw, FLinearColor(1, 1, 1, Ad));
			else Box(C, S.X - Dd * 0.5f - 1.f, S.Y - Dd * 0.5f - 1.f, Dd + 2.f, Dd + 2.f, FLinearColor(0, 0, 0, 0.5f));   // a dark edge over the pitch
			const FLinearColor& Cc = Sc[Pl.Team == 1]; Box(C, S.X - Dd * 0.5f, S.Y - Dd * 0.5f, Dd, Dd, FLinearColor(Cc.R, Cc.G, Cc.B, Ad));
		}
		const FVector Bp = bRep ? M.Replay[M.ReplayIdx].Ball.Pos : M.Ball.Pos; const FVector2D Bs = RS(FMath::Clamp(float(Bp.X), -In, In), FMath::Clamp(float(Bp.Y), -Iy, Iy));
		Box(C, Bs.X - Dd * 0.4f - 1.f, Bs.Y - Dd * 0.4f - 1.f, Dd * 0.8f + 2.f, Dd * 0.8f + 2.f, FLinearColor(0, 0, 0, 0.5f));
		{ FLinearColor Bc = M.SideColour(2); Bc.A = Ad; Box(C, Bs.X - Dd * 0.4f, Bs.Y - Dd * 0.4f, Dd * 0.8f, Dd * 0.8f, Bc); }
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
	{
		const bool bHid = bNew && Behind(X - 10 * U, Y - 10 * U, X + 520 * U, Y + 80 * U);
		static float Sf = 0.f, SfT = 0.f; const float Sd = FMath::Clamp(M.AtmosTime - SfT, 0.f, 0.1f); SfT = M.AtmosTime; Sf = FMath::FInterpConstantTo(Sf, bHid ? 1.f : 0.f, Sd, 3.f);
		HudA = bKey20 ? FMath::Lerp(1.f, 0.7f, Sf) : bHid ? 0.7f : 1.f;
	}
	static const bool bHud195 = PF::Ship(TEXT("hud195")); const float Ex = bHud195 ? OX / FMath::Max(0.01f, MU) : 0.f;   // v0.19.5: Ex, to the screen's own edge on a wide screen
	// v0.13 the score bug: flag, code, score, code, flag, all in one board; the clock has its own beside it
	if (!Hud19()) CNine(C, TEXT("shell"), 24 - Ex, 22, 452, 66, HudA);
	if (!Hud19())
	{
		const FVector2D F0 = DP(52 - Ex, 37), F1 = DP(394 - Ex, 37);
		BadgeFit(C, M.Setup.Home.BadgePath, F0.X, F0.Y, 54 * MU, 36 * MU, FLinearColor(1, 1, 1, HudA)); BadgeFit(C, M.Setup.Away.BadgePath, F1.X, F1.Y, 54 * MU, 36 * MU, FLinearColor(1, 1, 1, HudA));
		CTxV(C, M.Setup.Home.Short, 150 - Ex, 22, 66, 34, FLinearColor(1, 1, 1, HudA), EPFAlign::Center, false, 78, 2); CTxV(C, M.Setup.Away.Short, 350 - Ex, 22, 66, 34, FLinearColor(1, 1, 1, HudA), EPFAlign::Center, false, 78, 2);
		CPx(C, FString::Printf(TEXT("%d-%d"), M.Score[0], M.Score[1]), 250 - Ex, 38, 2.f, EPFAlign::Center, false, 130, HudA);
	}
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
	const float HudA19 = bHud195 ? 1.f : HudA; HudA = 1.f;   // (the small board never fades)
	if (M.Drawn34() && M.InReplay()) HudRetro34(C, M, FString(), FString()); else if (Hud19() && M.InReplay()) HudScore19(C, M, HudA19, M.MinuteLabel(), FString());
	// v0.10 goal show: during the replay only the REPLAY tag (and the fade) are drawn (PFPresent.cpp); v0.10.3 (ISS) the
	// radar stays on through the replay, and (play test E13) so does the score above, so the replay reads as the payoff
	if (M.InReplay()) { if (bNew && (M.Setup.MouseTeam < 0 || M.Drawn34())) DrawRadar(); float Ny = 0.f; PFPresent::DrawGoalOverlay(C, M, U, Ny); return; }
	// the clock beside the score: one clock, the match time counting up like a broadcast. It stops at 45:00 / 90:00 and the
	// hidden added time shows beside it as "+N", blinking; the last 10 real seconds of normal time blink as well (v0.10.4)
	{
		const float MC = M.MatchClock;
		FString Clk = FString::Printf(TEXT("%02d:%02d"), FMath::FloorToInt(MC), FMath::FloorToInt(FMath::Fmod(MC, 1.f) * 60.f)), Plus; bool bHot = false;
		if (M.InAddedTime()) { const FString Ml = M.MinuteLabel(); int32 At = 0; if (Ml.FindChar(TCHAR('+'), At)) Plus = Ml.Mid(At).LeftChop(1); bHot = true; }
		else if (FMath::CeilToInt(M.ClockLeft()) <= 10 && M.Phase != EPFPhase::PreKick) bHot = true;
		if (M.Drawn34()) HudRetro34(C, M, bHot && FMath::Fmod(M.AtmosTime, 0.5f) > 0.36f ? FString() : Clk, Plus);   // v0.34
		else if (Hud19()) HudScore19(C, M, HudA19, bHot && FMath::Fmod(M.AtmosTime, 0.5f) > 0.36f ? FString() : Clk, Plus);
		else {
		CNine(C, TEXT("slot"), 484 - Ex, 27, 152, 56, HudA); CPx(C, Clk, 560 - Ex, 46, 1.5f, EPFAlign::Center, !bHot, 136, HudA);
		if (!Plus.IsEmpty() && FMath::Fmod(M.AtmosTime, 0.5f) < 0.36f) { CNine(C, TEXT("slot"), 642 - Ex, 27, 74, 56, HudA); CPx(C, Plus, 679 - Ex, 46, 1.5f, EPFAlign::Center, false, 60, HudA); }
		}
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
	const bool bSaveTag = bNew && M.SaveTagT > 0.f;   // v0.19.4: no number through the SAVE! letters
	// v0.19.5 (play test: "72" on a flag, "81" on the clock): no number inside the display's own boxes
	auto InBoxes = [&](int32 i) -> bool
	{
		if (!bHud195 || !bNew) return false;
		const float Dx = (M.HeadScreen[i].X - OX) / MU, Dy = (TagTop(i) - TagH * 0.5f - OY) / MU, Ho = 22.f, Vo = 12.f, L = Dx + OX / MU, Rr = (W - OX) / MU - Dx;
		const bool b19 = Hud19();
		if (Dy < (b19 ? 66 : 92) + Vo && L < (b19 ? 438 : 640) + Ho) return true;
		if (Dy > (b19 ? 982 : 962) - Vo && (L < (b19 ? 326 : 468) + Ho || Rr < (b19 ? 326 : 468) + Ho)) return true;
		return Dy > (b19 ? 955 : 928) - Vo && FMath::Abs(Dx - 960.f) < (b19 ? 200 : 280) + Ho;
	};
	auto ShowRating = [&](int32 i) { if ((M.OnBoard29() && M.Setup.MouseTeam >= 0) || M.Drawn34() || M.Quick35()) return false;   /* v0.29: twenty-two numbers hid the men; a name and number shows for the man on the ball and the one pointed at */ if (InBoxes(i) || (bKey20 && M.P[i].bKeeper && M.P[i].Act == EPFAct::Dive)) return false; if (bNew && (M.HoldsIt24(i) || (M.Ball.Pos.Z > 1.35f && FVector2D::Distance(M.P[i].Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)) < 1.8f))) return false;   /* v0.23.2: not over the ball in his hands or at his head */ if (bNew && (RateOpt == 2 || (bSaveTag && i == M.SaveTagBy) || (RateOpt == 1 && i != M.Ball.Owner && !(bPadMan && i == M.Human) && FVector2D::Distance(M.P[i].Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)) > 12.f))) return false; return bRatingsNow || (!bNew && M.GoalT < 0.f && ((bPadMan && i == M.Human) || i == M.Ball.Owner || (M.bPassCharging && i == M.PassPick))); };   // v0.10.3: off in matches (screenshot fix 1)
	// v0.19.3: in a crowd the numbers stacked up and none could be read: the pad's man's and the man on the ball's first, then
	// by how near the ball; one that would sit on another is left out
	TArray<int32, TInlineAllocator<32>> Ro; for (int32 i = 0; i < M.P.Num() && i < M.HeadScreen.Num() && !bDotsNow; ++i) Ro.Add(i);   // v0.9.4: not over the manage view's dots
	{ auto Key = [&](int32 i) { return i == M.Ball.Owner || (bPadMan && i == M.Human) ? -1.f : float(FVector2D::Distance(M.P[i].Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y))); }; Ro.StableSort([&](int32 X, int32 Y) { return Key(X) < Key(Y); }); }
	TArray<FVector2D, TInlineAllocator<32>> Put;
	for (const int32 i : Ro)
	{
		const FVector2D Hs = M.HeadScreen[i];
		if (Hs.X < -1e8f || M.P[i].bSentOff || !ShowRating(i)) continue;
		{ const FVector2D At(Hs.X, TagTop(i)); bool bOn = false; for (const FVector2D& Q : Put) if (FMath::Abs(Q.X - At.X) < (bKey20 ? 42.f : 30.f) * MU && FMath::Abs(Q.Y - At.Y) < TagH * (bKey20 ? 1.1f : 0.9f)) { bOn = true; break; } if (bOn) continue; Put.Add(At); }
		const int32 R = M.P[i].Setup.Stats.Overall(M.P[i].bKeeper);
		CTxV(C, FString::FromInt(R), (Hs.X - OX) / MU, (TagTop(i) - TagH - OY) / MU, TagH / MU, 22, RCol(R), EPFAlign::Center, false, 0, 2);   // v0.13: the same size on every screen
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
		{ const float Hw = CMeasure(Help, 26) + 60, Hc0 = bHud195 ? FMath::Max(960.f, 668.f + Hw * 0.5f) : 960.f; const bool bLow = bKey20 && Y0 < 120.f * MU + OY && FMath::Abs((Hs.X - OX) / MU - Hc0) < Hw * 0.5f + 80.f;   // v0.20: from the far corner flag the taker stood behind the line: it goes to the right of him over the crowd (no room there: over the radar)
			const float Hr = (Hs.X - OX) / MU + 130.f + Hw * 0.5f; const bool bRight = bLow && Hr + Hw * 0.5f < 1890.f;
			const float Hc = bRight ? Hr : bLow ? 960.f : Hc0, Hy = bRight ? 22.f : bLow ? 866.f : bHud195 ? 22.f : 116.f; DBox(C, Hc - Hw * 0.5f, Hy, Hw, 46, PFHex(0x050A1E, 0.88f)); CTxV(C, Help, Hc, Hy, 46, 26, PFHex(0xF4F1E6), EPFAlign::Center); }   // top centre: the ground below the taker stays clear
	}
	// banner
	if (bNew && M.BannerT > 0 && !M.Banner.IsEmpty() && !(M.GoalT >= 0.f && M.Banner == TEXT("GOAL!")))
	{
		// v0.13 the call-outs are ribbons with fixed colours: red for fouls and cards, blue for corners, kicks and throws, grey for
		// time, gold for the rest; they slide in from the right, and the fouls blink. The icon says it without reading.
		const FString& B = M.Banner; const float In = FMath::Clamp(M.BannerAge / 0.18f, 0.f, 1.f), Out = FMath::Min(FMath::Clamp(M.BannerT / 0.15f, 0.f, 1.f), bHud195 && M.Phase == EPFPhase::Restart && M.bSPAim ? FMath::Clamp((0.75f - M.BannerAge) / 0.15f, 0.f, 1.f) : 1.f), Ba = FMath::Min(In, Out);   // (v0.19.5: gone as soon as he aims)
		const bool bCard = B.Contains(TEXT("CARD")), bRed = B.StartsWith(TEXT("FOUL")) || bCard || B.StartsWith(TEXT("PENALTY")) || B.Contains(TEXT("OFFSIDE")) || B.Contains(TEXT("WARNING")) || B.Contains(TEXT("YELLOW")) || B.Contains(TEXT("SECOND"));
		const bool bTime = B.StartsWith(TEXT("HALF")) || B.StartsWith(TEXT("FULL")), bSet = B.Contains(TEXT("CORNER")) || B.Contains(TEXT("KICK")) || B.Contains(TEXT("THROW"));
		const float Cx = 960 + FMath::Square(1.f - In) * 1300.f; const bool bBlink = false;   // v0.19.4 (play test: FOUL! went out for a frame twice a second)
		if (!bBlink)
		{
			const float Tw = FMath::Max(620.f, CPxW(B, 3.f) + 300.f);
			CRibbon(C, B, bRed ? 1 : bTime ? 3 : bSet ? 2 : 0, Cx, 236, FMath::Min(Tw, 1860.f), Ba, 2.5f);
			const TCHAR* Ic = B.Contains(TEXT("RED")) ? TEXT("card_r") : bCard || B.Contains(TEXT("YELLOW")) ? TEXT("card_y") : B.StartsWith(TEXT("FOUL")) || B.Contains(TEXT("OFFSIDE")) ? TEXT("whistle") : bTime ? TEXT("clock") : nullptr;
			if (Ic) CIcon(C, Ic, Cx - FMath::Min(Tw, 1860.f) * 0.5f + 66, 206, 76, 104, Ba);
		}
	}
	// SAVE! in small letters over the keeper for 0.8 s (ISS shows no banner at a save; our box covered the players)
	if (bNew && M.SaveTagT > 0.f && M.HeadScreen.IsValidIndex(M.SaveTagBy) && M.HeadScreen[M.SaveTagBy].X > -1e8f && M.GoalT < 0.f)
	{
		const FVector2D Hs = M.HeadScreen[M.SaveTagBy];
		const float A = FMath::Clamp(M.SaveTagT / 0.2f, 0.f, 1.f), Rise = (0.8f - M.SaveTagT) * 30.f * U;
		CPx(C, M.bSaveBig ? TEXT("WHAT A SAVE!") : TEXT("SAVE!"), (Hs.X - OX) / MU, (Hs.Y - 104 * U - Rise - OY) / MU, 1.5f, EPFAlign::Center, false, 0, A);   // v0.19.4: clear of the man and the ball in his hands (was 44)
	}
	// v0.10.3 (P1.7) full time: after the FULL TIME band, the score in big digits on the band for 2 s
	if (bNew && M.Phase == EPFPhase::FullTime && M.PhaseTime() >= 3.f && M.PhaseTime() < 5.f)
	{
		CWin(C, 560, 300, 800, 220, TEXT("FULL TIME"), true);
		CPx(C, FString::Printf(TEXT("%d - %d"), M.Score[0], M.Score[1]), 960, 370, 5.f, EPFAlign::Center);
		const FVector2D F0 = DP(600, 360), F1 = DP(1170, 360); BadgeFit(C, M.Setup.Home.BadgePath, F0.X, F0.Y, 150 * MU, 110 * MU); BadgeFit(C, M.Setup.Away.BadgePath, F1.X, F1.Y, 150 * MU, 110 * MU);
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
		// (v0.19.4: only for the ball or a man right behind the plate, easing over a third of a second: any man in that half made it blink)
		static float Pf[2] = { 0.f, 0.f }, PfT = 0.f; const float Pd = FMath::Clamp(M.AtmosTime - PfT, 0.f, 0.1f); PfT = M.AtmosTime;
		const float Pw0 = (Hud19() ? 330.f : 476.f) * MU;
		for (int32 s = 0; s < 2; ++s) Pf[s] = FMath::FInterpConstantTo(Pf[s], (s ? Behind(W - Pw0, BY, W, H) : Behind(0, BY, Pw0, H)) ? 1.f : 0.f, Pd, 3.f);
		const float Pl0 = bHud195 && Hud19() ? 1.f : 0.6f, BandA[2] = { FMath::Lerp(1.f, Pl0, Pf[0]), FMath::Lerp(1.f, Pl0, Pf[1]) };   // (the small plates never fade)
		auto Nearest = [&](int32 Team) { int32 Bi = -1; float Bd = 1e9f; for (const FPFPlayer& Q : M.P) if (Q.Team == Team && !Q.bSentOff) { const float D = FVector2D::DistSquared(Q.Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)); if (D < Bd) { Bd = D; Bi = Q.Index; } } return Bi; };
		const int32 L = bPad ? M.Human : Nearest(0);
		const int32 R = M.P.IsValidIndex(L) ? Nearest(1 - M.P[L].Team) : Nearest(1);
		auto Plate = [&](int32 Idx, bool bLeft)
		{
			if (!M.P.IsValidIndex(Idx)) return;
			const FPFPlayer& Q = M.P[Idx];
			// v0.13: a name plate: number and shirt name, place, rating, what is left in his legs, and his face
			const float A = BandA[bLeft ? 0 : 1], Pw = 430, X0 = bLeft ? 36.f - Ex : 1920 - 36 - Pw + Ex, Y0 = 964;
			CNine(C, TEXT("plate"), X0, Y0, Pw, 92, A);
			const int32 Rt = Q.Setup.Stats.Overall(Q.bKeeper); const float Fx = bLeft ? X0 + 14 : X0 + Pw - 88, Tx = bLeft ? X0 + 100 : X0 + 24;
			if (UPFNation* Na = UPFNation::Get(this)) Na->DrawFace(C, Q.Setup.Portrait, Fx, Y0 + 11, 74, 70, A);
			CTxV(C, FString::Printf(TEXT("%d  %s"), Q.Setup.Number, *PFWorld::FitName(PFWorld::ShirtName(Q.Setup.Name, Q.Setup.Shirt), 17)), Tx, Y0 + 12, 40, 35, FLinearColor(1, 1, 1, A), EPFAlign::Left, false, 300, 2);
			if (A > 0.5f) CTag(C, int32(Q.Setup.Role), Tx, Y0 + 54, 26);
			const FLinearColor Rc = RCol(Rt); CTxV(C, FString::FromInt(Rt), Tx + 50, Y0 + 54, 26, 28, FLinearColor(Rc.R, Rc.G, Rc.B, A));
			CNine(C, TEXT("track"), Tx + 90, Y0 + 57, 214, 20, A, 2.f); DBox(C, Tx + 94, Y0 + 61, 206 * FMath::Clamp(Q.Stamina, 0.f, 1.f), 12, PFHex(Q.Stamina > 0.35f ? 0x37D050 : 0xE0262E, A));
		};
		if (M.Drawn34()) { PlateRetro34(C, M, L, true); PlateRetro34(C, M, R, false); }   // v0.34
		else if (Hud19()) { HudPlate19(C, M, L, true, BandA[0]); HudPlate19(C, M, R, false, BandA[1]); if (bPad) HudCross19(C, M); }
		else { Plate(L, true); Plate(R, false); }
		// v0.11.4 (owner): the red crosses, small, bottom left: three, and the next slide tackle is a certain foul
		// (v0.19.4: named, and only there once there is a cross to show: three grey ones all match long meant nothing)
		if (bPad && !Hud19() && M.FoulX > 0)
		{
			const bool bFlash = M.FoulXT > 0.f && FMath::Fmod(M.FoulXT, 0.3f) < 0.15f;
			CNine(C, TEXT("slot"), 36 - Ex, 912, 202, 46); CTxV(C, TEXT("SLIDES"), 50 - Ex, 912, 46, 24, PFHex(0xA9B0D0), EPFAlign::Left, true, 84);
			for (int32 k = 0; k < 3; ++k)
				CTxV(C, TEXT("X"), 150 - Ex + k * 32, 912, 46, 34, k < M.FoulX ? (bFlash && k == M.FoulX - 1 ? FLinearColor::White : PFHex(0xFF2A2A)) : PFHex(0x4A5378), EPFAlign::Center, true);
			if (M.FoulX >= 3) CTxV(C, TEXT("NEXT SLIDE = FOUL"), 252 - Ex, 912, 46, 26, PFHex(0xFF6A5A), EPFAlign::Left, false, 0, 2);
		}
		if (M.Setup.MouseTeam < 0 || M.Drawn34()) DrawRadar();
	}
	// the shot bar over the shooter's head, like the pass bar (fable section 8)
	if (M.Human >= 0 && !M.Setup.bWatchOnly && M.P.IsValidIndex(M.Human) && M.Phase == EPFPhase::Play && (M.P[M.Human].bCharging || M.bPreShot) && M.HeadScreen.IsValidIndex(M.Human) && M.HeadScreen[M.Human].X > -1e8f && !bDotsNow)
	{
		const FVector2D Hs = M.HeadScreen[M.Human];
		const float BW = FMath::RoundToFloat(72 * U), BH = FMath::RoundToFloat(10 * U), Px = FMath::Max(1.f, FMath::RoundToFloat(2 * U));
		const float X0 = FMath::RoundToFloat(Hs.X - BW * 0.5f), Y0 = BarY(M.Human, BH);
		Box(C, X0 - Px, Y0 - Px, BW + 2 * Px, BH + 2 * Px, FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Box(C, X0, Y0, BW, BH, FLinearColor(0.08f, 0.1f, 0.16f, 0.9f));
		Box(C, X0, Y0, FMath::RoundToFloat(BW * FMath::Clamp(M.P[M.Human].Charge, 0.04f, 1.f)), BH, M.P[M.Human].Charge >= 0.98f ? FLinearColor(1.f, 0.3f, 0.1f, 1.f) : FLinearColor(1.f, 0.75f, 0.1f, 1.f));
		// v0.16: what B will strike - the bar full is a power shot, RB a finesse, LB a chip; FIRST TIME while the ball is still coming
		const TCHAR* Kind = M.ShotKindLive == 3 ? TEXT("CHIP") : M.ShotKindLive == 2 ? TEXT("FINESSE") : M.P[M.Human].Charge >= 0.98f ? TEXT("POWER") : nullptr;
		const FString Lab = FString::Printf(TEXT("%s%s%s"), M.bPreShot ? TEXT("FIRST TIME") : TEXT(""), (M.bPreShot && Kind) ? TEXT(" ") : TEXT(""), Kind ? Kind : TEXT(""));
		if (!Lab.IsEmpty()) { const float Ly = Y0 - 34 * U; Text(C, Lab, Hs.X + U, Ly + U, 0.75f, FLinearColor(0.f, 0.f, 0.f, 0.8f), EPFAlign::Center); Text(C, Lab, Hs.X, Ly, 0.75f, FLinearColor(1.f, 0.9f, 0.4f, 1.f), EPFAlign::Center); }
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
			BadgeFit(C, Bp, W * 0.5f - NW * 0.5f - 76 * U, Ny - 12 * U, 60 * U, 60 * U);
		}
		// v0.10.3 (fable_iss_advice_v3 P1.5, ISS "Allejo 2 GOALS"): the scorer and his tally under the letters, from 0.6 s
		if (bNew && M.GoalT >= FPFMatch::GoalLetters0 + 0.6f && M.GoalT < FPFMatch::GoalLettersEnd - 0.05f && !M.GoalTally.IsEmpty())
		{
			const float Px = FMath::RoundToFloat(H * 0.22f / 7.f);
			const float TY = H * 0.25f + 3.5f * Px + 18 * U;
			const float A = FMath::Clamp((M.GoalT - FPFMatch::GoalLetters0 - 0.6f) / 0.15f, 0.f, 1.f);
			CRibbon(C, M.GoalTally, 0, 960 + PFPresent::GoalSide31(M) * W / MU, (TY - OY) / MU, 700, A, 2.f);
		}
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

// v0.25.1 framenote25: which screen, or which part of a match, the last picture was (PFFrame25.cpp)
void UPFFlow::Warm25()
{
	if (!PF::Ship(TEXT("preload25")) || !MatchActor) return;
	const FPFMatchSetup& S = MatchActor->Match.Setup;
	TArray<FString> Faces;
	if (UPFNation* Na = UPFNation::Get(this))
		for (const FPFTeamSetup* T : { &S.Home, &S.Away }) for (const FPFPlayerSetup& Q : T->XI)
		{
			const int32 Pn = Na->FindPerson(Q.Portrait);
			if (Na->People.IsValidIndex(Pn) && !Na->People[Pn].Portrait.IsEmpty() && !HasTex(Na->People[Pn].Portrait)) Faces.Add(Na->People[Pn].Portrait);
		}
	// the match's chrome (its ribbons, rows and slots) and the banners' icons: made into pictures here, one a frame
	{
		TArray<FString> Px; IFileManager::Get().FindFiles(Px, *PF::DataPath(TEXT("GameData/UI/c98/px/*.png")), true, false);
		for (const FString& F : Px) if (!F.StartsWith(TEXT("_"))) { const FString K = TEXT("GameData/UI/c98/px/") + F; if (!HasTex(K)) Faces.Add(K); }
		for (const TCHAR* X : { TEXT("whistle"), TEXT("card_r"), TEXT("card_y"), TEXT("clock") }) { const FString K = FString::Printf(TEXT("GameData/UI/c98/ic/%s.png"), X); if (!HasTex(K)) Faces.Add(K); }
	}
	PFFrame25::Preload(Faces, true);
	// the men's heads and numbers (the first picture of the match) and the match's own chrome: unpacked here, made when they are first drawn
	static const TCHAR* Sheets[] = { TEXT("GameData/Sprites/W98A/heads.png"), TEXT("GameData/Sprites/W98A/heads_looks.png"), TEXT("GameData/Sprites/W98A/numbers23.png") };
	TArray<FString> Sh; for (const TCHAR* X : Sheets) if (!HasTex(X)) Sh.Add(X);
	PFFrame25::Preload(Sh, false);
	static const TCHAR* Snd[] = { TEXT("ball_bounce"), TEXT("catch"), TEXT("crowd_clap"), TEXT("crowd_goal"), TEXT("crowd_groan"), TEXT("crowd_ooh"), TEXT("crowd_roar_loop"), TEXT("chant_clap_loop"), TEXT("chant_horn_loop"), TEXT("chant_ohoh_loop"),
		TEXT("kick_header"), TEXT("kick_pass"), TEXT("kick_shot"), TEXT("net"), TEXT("post"), TEXT("slide"), TEXT("whistle_long"), TEXT("whistle_short"), TEXT("whistle_three"), TEXT("crowd_loop") };
	WarmSnd.Reset(); for (const TCHAR* X : Snd) { const FName N(X); if (!Sounds.Contains(N)) WarmSnd.Add(N); }
	{ TArray<FName> W26; WarmNames26(W26); for (const FName& N : W26) if (!Sounds.Contains(N)) WarmSnd.Add(N); }
}

void UPFFlow::FrameNote()
{
	// v0.25.1 preload25: one a frame, a face already unpacked made into a picture, else a sound loaded
	{ FString R; if (PFFrame25::NextTex(R)) { if (HasTex(R)) { TArray<uint8> Raw; int32 W = 0, H = 0; PFFrame25::TakeRaw(R, Raw, W, H); } else GetTex(R); } else if (WarmSnd.Num()) FindSound(WarmSnd.Pop()); }
	PFFrame25::Gc(Screen == EPFScreen::Match && MatchActor && !bPause && MatchActor->Match.Phase == EPFPhase::Play && !MatchActor->Match.InReplay());
	if (Screen == EPFScreen::Match && MatchActor)
	{
		const FPFMatch& M = MatchActor->Match;
		PFFrame25::Frame(*FString::Printf(TEXT("match %.1f' phase %d%s%s"), M.MatchClock, int32(M.Phase), M.InReplay() ? TEXT(" replay") : TEXT(""), bPause ? TEXT(" pause") : TEXT("")), !bPause);
	}
	else PFFrame25::Frame(*FString::Printf(TEXT("screen %d"), int32(Screen)), false);
}

void UPFFlow::Draw(UCanvas* C, UMaterialInterface* SpriteMat)
{
	if (!C) return;
	U = C->ClipY / 1080.f;
	// v0.19.5 -pfuiaudit: the frame of each menu shot, written down (texts, boxes, pictures) beside the picture
	static const bool bAud = FParse::Param(FCommandLine::Get(), TEXT("pfuiaudit")); static TArray<FString> Rec;
	struct FRecEnd { bool b; FString N; ~FRecEnd() { if (b) { UPFFlow::UiRec = nullptr; FFileHelper::SaveStringArrayToFile(Rec, *(FPaths::ProjectSavedDir() / TEXT("uiaudit") / N + TEXT(".txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); } } } Re{ false };
	if (bAud && !AuditShot.IsEmpty()) { Rec.Reset(); Rec.Add(FString::Printf(TEXT("s\t%.0f\t%.0f"), C->ClipX, C->ClipY)); UiRec = &Rec; Re.b = true; Re.N = AuditShot; AuditShot.Reset(); }
	BeginLayout(C);
	Hots.Reset();
	switch (Screen)
	{
	case EPFScreen::Title: CDrawTitle(C); break;
	case EPFScreen::Main: CDrawMain(C); break;
	case EPFScreen::Room: RoomDraw33(C); break;
	case EPFScreen::Modes: if (UPFModes* Mo = UPFModes::Get(this)) Mo->Draw(C); break;
	case EPFScreen::Friendly: CDrawFriendly(C); break;
	case EPFScreen::Nation: if (UPFNation* Na = UPFNation::Get(this)) Na->Draw(C); break;
	case EPFScreen::Cup: if (UPFCup* Cu = UPFCup::Get(this)) Cu->Draw(C); break;
	case EPFScreen::Editor: if (UPFEditor* Ed = UPFEditor::Get(this)) Ed->Draw(C); break;
	case EPFScreen::Match:
		if (MatchActor)
		{
			bDotsNow = bManageView && MatchActor->Match.Highlight <= 0.f && MatchActor->Match.Phase == EPFPhase::Play;
			if (bDotsNow) DrawDots(C, MatchActor->Match);
			else { const PFFrame25::FPart Part(PFFrame25::Men); MatchActor->Match.Draw(C, SpriteMat); if (!PFWeather19::On()) CWeather(C, MatchActor->Match.Setup.Weather); }
			if (FilmShoot(MatchActor->Match)) break;   // v0.21.4: the menu films are recorded with nothing over the pitch
			const PFFrame25::FPart PartH(PFFrame25::Hud);
			DrawMatchHUD(C, MatchActor->Match); if (MatchActor->Match.Setup.MouseTeam >= 0 && !bPause && MatchActor->Match.Setup.Mode35 != FPFMatch::MD_Tac) MouseDraw28(C, MatchActor->Match);
			if (MatchActor->Match.Setup.Mode35 && !bPause) if (UPFModes* Mo = UPFModes::Get(this)) Mo->MatchDraw(C, MatchActor->Match);
			if (const FPFMatch& Mh = MatchActor->Match; Mh.MoodToast > 0.f && !bPause)
			{
				// v0.19: what the bench has just told the side, a small tag under the score
				const int32 Ht = Mh.Setup.Home.bHuman ? 0 : 1, Md = Mh.Mood[Ht]; const float A = FMath::Clamp(Mh.MoodToast / 0.4f, 0.f, 1.f);
				CNine(C, TEXT("slot"), 36, 104, 430, 54, A); CTxV(C, FPFMatch::MoodName(Md), 251, 104, 54, 25, Md > 0 ? PFHex(0xFFD23C, A) : Md < 0 ? PFHex(0x7FC4FF, A) : PFHex(0xF4F1E6, A), EPFAlign::Center, true, 320);
				for (int32 k = 0; k < FMath::Abs(Md); ++k) for (int32 r = 0; r < 4; ++r) { const float W = 4.f + r * 4.f, Yy = Md > 0 ? 124.f + r * 4.f : 136.f - r * 4.f; DBox(C, 62 + k * 22 - W * 0.5f + 4, Yy, W, 4, PFHex(Md > 0 ? 0xFFD23C : 0x7FC4FF, A)); }
			}
			if (CamToastT > 0.f && !bPause && !MatchActor->Match.OpeningNow() && MatchActor->Match.Setup.MouseTeam < 0)
			{
				const float A = FMath::Clamp(CamToastT / 0.4f, 0.f, 1.f);
				const FString T = View28 > 0 ? FString::Printf(TEXT("VIEW %d/15  %s"), View28, PFView28::Get(View28).Name) : FString::Printf(TEXT("CAMERA %d/%d  %s"), CameraOpt + 1, NumCameras, CamPresets()[CameraOpt].Name);
				CNine(C, TEXT("slot"), 560, 800, 800, 92, A); CPx(C, T, 960, 816, 1.5f, EPFAlign::Center, false, 760, A); CTxV(C, View28 > 0 ? TEXT("TAB / VIEW: THE NEXT ONE.  PAUSE, NEW VIEW: OFF") : TEXT("TAB / VIEW: NEXT CAMERA"), 960, 852, 30, 24, PFHex(0xA9B0D0, A), EPFAlign::Center);
			}
			if (bManageView) Text(C, MatchActor->Match.Highlight > 0.f ? TEXT("HIGHLIGHT") : TEXT("SIMULATING  x8"), C->ClipX - 40 * U, 40 * U, 0.8f, FLinearColor(1, 0.85f, 0.3f), EPFAlign::Right);
			if (bPause) CDrawPause(C);
		}
		break;
	case EPFScreen::Result:
		if (MatchActor)
		{
			// v0.13: the gallery goes wild when the player has won, is calm otherwise
			const FPFMatch& Mt = MatchActor->Match; const int32 Hm = Mt.Setup.MouseTeam >= 0 ? Mt.Setup.MouseTeam : Mt.Setup.Home.bHuman ? 0 : Mt.Setup.Away.bHuman ? 1 : -1;
			{ const bool bWon = Hm >= 0 && Mt.Score[Hm] > Mt.Score[1 - Hm]; CBg(C, bWon ? U2(TEXT("2069"), TEXT("ui2/26_tricolor_grandstand")) : (Photo29() && Mt.Setup.Weather != 1 ? FString(Hm >= 0 && Mt.Score[Hm] < Mt.Score[1 - Hm] ? TEXT("ph/despair") : Mt.Setup.Stage.StartsWith(TEXT("Floodlit")) ? TEXT("ph/night") : TEXT("ph/cheer")) : U2(TEXT("2041"), TEXT("ui2/29_training_ground"))), 0.35f); } CHead(C, TEXT("FULL TIME"), TEXT("THE FINAL WHISTLE"), FString(), PlaceLine(Mt.Setup));
			DrawMatchStats(C, MatchActor->Match, TEXT("RESULT"), 1.f); RoomNews33(C);
			CHints(C, { TEXT("A:CONTINUE") });
		}
		break;
	case EPFScreen::Career:
		if (UPFCareer* Car = UPFCareer::Get(this)) Car->Draw(C, SpriteMat);
		break;
	case EPFScreen::Options: CDrawOptions(C); break;
	case EPFScreen::PreMatch: CDrawPreMatch(C); break;
	default: break;
	}
	if (bTyping) DrawTyping(C);
	static const bool bPtr32 = PF::Ship(TEXT("ptr32"));   // v0.32: no pointer over a goal and its replay
	if (MouseShow > 0.f && !(bPtr32 && Screen == EPFScreen::Match && !bPause && MatchActor && (MatchActor->Match.Phase == EPFPhase::Goal || MatchActor->Match.InReplay())) && (Screen != EPFScreen::Match || bPause || (MatchActor && MatchActor->Match.Setup.MouseTeam >= 0))) CPart(C, TEXT("arrow"), MouseU.X, MouseU.Y, Screen == EPFScreen::Match && !bPause ? 1.25f : 2.f);
}
