// Proper Football v0.17 - the take reels (test only; no switch, no change to a match).
//
// Owner: "I need to do a smoke test for all the goalkeeper animations in the actual match engine ... trigger every animation
// in the actual match engine, and I will approve". -pfgkreel stages every keeper take of the W98A sets (from the front,
// keeper.json, and from behind, keeper_back.json) one after another in a match scene - pitch, goal, ball, kits, the shooter,
// a cross, team-mates near - and films each from two cameras: the match camera (A) and a closer one (B), 15 frames a
// second of game time, from a second before the shot to most of a second after he is back on his feet.
//   gkr_<scene>_<A|B>_<frame>.png in Saved/Screenshots/WindowsEditor, and a PFGKREEL log line per scene (view, category, take,
//   how it was triggered); Tools/pipeline/gkreel_gifs.py makes the GIFs, contact sheets and index.json.
// Each take is put on the screen by the engine's own code (StartClip, the dive picker's KickAnim, PresentPose, Draw); the
// situation is scripted (the ball's flight, the save) so every take gets the moment it belongs to. GKReelPose then asks
// Draw for the take being filmed in place of the one the engine would have drawn from the same family (same frame, same
// timing). Takes the engine never draws (the goal kick's walk back, signal and run-up) are played over their phase of the
// goal kick ("forced"). Clips with no approved take (catch, pick-up, carrying the ball, throw, roll, punt, smother) are
// filmed too, to show what the engine draws for them today.
// Run it with -pfmatch -pfwatch -pfgkreel (Tools/ue/gkreel.sh does, off screen, in parts; without -pfwatch it stalls).
//   -pfgkreelfrom=N -pfgkreelcount=M  only those scenes (a run in parts);  -pfgkreelonly=TEXT  only scenes whose category or take has it (v0.18: or any of a comma list)
//   -pfgkside             the dives drawn with the sideways fix (Draw: FPFMatch::Draw, the approved dive branch);
//   -pfgkside=tilt        the other fix: the flying body turned onto his travel
//   -pfgkreelas=ID        v0.18: the filmed keeper drawn with that man's head and look (heads_players.json / looks.json id)
//   -pfreel               the outfield takes instead (shots, volleys, headers, tackles, slides, celebrations, throw-ins, runs)
// v0.18 anim-new (the board films of -pfdribble2 / -pfgkthrow2 / -pfgkgetball, before and after):
//   -pfgkreelheld         the dives are caught and held (one low and one high take a view, both sides): his get-up with the ball
//   -pfreeldirs           the dribble run in the 8 screen directions (category dribble_<dir>), both cameras following him
//   -pfreelzoomb=Z        the close camera's zoom against the match camera (default 2.2; 4 films the drawing at 4x)
//   -pfreelcamc           a third camera C: the match camera's zoom centred where the close camera is (gkr_<scene>_C_<frame>)
//   -pfreelfps=N          N filmed frames a second of game time (default 15; v0.18: 30 for the keeper's throw, a quick move)
#include "PFMatch.h"
#include "PFMoves.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Dom/JsonObject.h"

namespace PFGkReelNS
{
	constexpr float RHalfLen = 52.5f, RGoalHalf = 3.66f, RG = 13.f;   // as PFMatch.cpp
	inline float FrameDt()   // game seconds per filmed frame: 15 a second (v0.18 -pfreelfps=N: N a second, 5..60)
	{
		static const float D = [] { int32 F = 15; FParse::Value(FCommandLine::Get(), TEXT("pfreelfps="), F); return 1.f / FMath::Clamp(F, 5, 60); }();
		return D;
	}
	inline FVector2D RSafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	inline FVector2D RRot(FVector2D V, float Deg) { const float R = FMath::DegreesToRadians(Deg), C = FMath::Cos(R), S = FMath::Sin(R); return FVector2D(V.X * C - V.Y * S, V.X * S + V.Y * C); }
	FString Family(const FString& Take)
	{
		const int32 L = Take.Len();
		if (L > 3 && Take[L - 3] == TCHAR('_') && FChar::IsDigit(Take[L - 2]) && FChar::IsDigit(Take[L - 1])) return Take.Left(L - 3);
		return Take;
	}
	float ClipEvT(FName Clip)
	{
		const FPFClip& C = PFClips::Get(Clip);
		float T = 0.f; for (int32 i = 0; i < C.EventIndex && i < C.Times.Num(); ++i) T += C.Times[i];
		return T;
	}

	enum class EK : uint8 { Dive, Getup, Set, Ready, HighCatch, Punch, Tip, Parry, Walk, Run, GoalKick, Catch, Pickup, Carry, Throw, Roll, Punt, Smother, Conceded,
		OKick, OHeader, OChest, OFirstTouch, OTackle, OSlide, OBlock, OCeleb, OThrowIn, OLoco, OIdle, OJockey };
	struct FReelScene
	{
		int32 View = 0;          // 0 the keeper of the north goal (drawn from the front), 1 the south goal (from behind); outfield: 0
		FString Cat;             // output folder: dive_high, dive_high_back, ...
		FName Take;              // the take filmed (the sprite JSON's id); for a clip with no take, the clip
		EK Kind = EK::Dive;
		int32 Side = 1;          // +1: the dive goes to world +Y (screen left, drawn as approved); -1 mirrored
		float Frac = 0.6f, Z = 1.f;
		FString Mode;            // engine / engine+swap / forced / no take
		FString Note;
		FName Clip;              // outfield: the clip that plays the take
		int32 Dir8 = -1;         // v0.18 -pfreeldirs: the screen direction run in (0 south, 1 south-east, ... 45 degrees a step)
	};
}
using namespace PFGkReelNS;

FName FPFMatch::GKReelPose(const FPFPlayer& Pl, FName Pose) const
{
	if (Pl.Index != GKReelWho || !Sets.IsValidIndex(Pl.SpriteSet)) return Pose;
	const FPFSpriteSet& S = Sets[Pl.SpriteSet];
	if (!GKReelForce.IsNone())
		if (const FPFAnim* A = S.Anims.Find(GKReelForce))
		{
			const int32 I = int32(GKReelForceT / FMath::Max(0.03f, A->Dt));
			return FPFSpriteSet::AnimFrame(GKReelForce, bGKReelLoop ? I % A->N : FMath::Min(I, A->N - 1));
		}
	if (GKReelTake.IsNone()) return Pose;
	FString Tk, Fn;
	if (!Pose.ToString().Split(TEXT("_f"), &Tk, &Fn, ESearchCase::CaseSensitive, ESearchDir::FromEnd) || !Fn.IsNumeric()) return Pose;
	if (Tk == GKReelTake.ToString() || Family(Tk) != Family(GKReelTake.ToString())) return Pose;
	if (const FPFAnim* A = S.Anims.Find(GKReelTake)) return FPFSpriteSet::AnimFrame(GKReelTake, FMath::Clamp(A->bHoldLast && Pl.Act == EPFAct::Celebrate ? int32(FMath::Max(0.f, Pl.ActT) / FMath::Max(0.05f, A->Dt)) : FCString::Atoi(*Fn), 0, A->N - 1));   // v0.23.3: it stops on its last drawing, as in a match
	return Pose;
}

bool FPFMatch::GKReel(float Dt)
{
	static int32 On = -1;
	static bool bOutfield = false;
	if (On < 0)
	{
		bOutfield = FParse::Param(FCommandLine::Get(), TEXT("pfreel"));
		On = (bOutfield || FParse::Param(FCommandLine::Get(), TEXT("pfgkreel"))) ? 1 : 0;
	}
	if (!On || P.Num() < 22) return false;

	static TArray<FReelScene> Scenes;
	static int32 Sc = -1, Last = 0, Fr = 0, Parity = 0, Who = -1, Sh = -1, A2 = -1, D1 = -1, D2 = -1;
	static float T = 0.f, Wait = 5.0f, DoneAt = -1.f, Z0 = 0.f, TEnd = 99.f;
	static FVector2D CamA, CamB, K0, Spot; static float ZoomB = 2.2f;
	static bool bStarted = false, bTouched = false, bLaunched = false, bFlag = false, bReaim = false;
	static float Td = 0.f, Tc = 0.f, Reach = 2.5f;
	static FVector Target;
	static FVector2D AimAt;   // v0.17 integration: where the keeper stood when the shot was aimed (a dive scene)

	// ------------------------------------------------------------ the scene list (once)
	if (Scenes.Num() == 0)
	{
		auto KeeperFor = [&](int32 View) -> int32 { for (const FPFPlayer& Q : P) if (Q.bKeeper && Q.SetFront >= 0 && Q.SpriteSet == (View ? Q.SetBack : Q.SetFront)) return Q.Index; return -1; };
		if (!bOutfield)
		{
			static const TCHAR* Fams[] = { TEXT("gk_dive_high"), TEXT("gk_dive_low"), TEXT("gk_set"), TEXT("gk_ready"), TEXT("gk_getup"), TEXT("gk_high"), TEXT("gk_punch"), TEXT("gk_tip"), TEXT("gk_parry"),
				TEXT("walk"), TEXT("run"), TEXT("gk_walkback"), TEXT("gk_signal"), TEXT("gk_runup"), TEXT("gk_goalkick") };
			for (int32 View = 0; View < 2; ++View)
			{
				const int32 Ki = KeeperFor(View);
				if (Ki < 0) { UE_LOG(LogPF, Warning, TEXT("PFGKREEL no keeper drawn %s"), View ? TEXT("from behind") : TEXT("from the front")); continue; }
				const FPFSpriteSet& S = Sets[P[Ki].SpriteSet];
				// the drawing each take was made from ("src"): a "_flip" take is filmed diving the mirrored way
				TMap<FName, FString> Src;
				if (TSharedPtr<FJsonObject> J = PF::LoadJson(View ? TEXT("GameData/Sprites/W98A/keeper_back.json") : TEXT("GameData/Sprites/W98A/keeper.json")))
				{
					const TSharedPtr<FJsonObject>* An;
					if (J->TryGetObjectField(TEXT("anims"), An))
						for (const auto& KV : (*An)->Values) { const TSharedPtr<FJsonObject>* O; FString Sv; if (KV.Value->TryGetObject(O) && (*O)->TryGetStringField(TEXT("src"), Sv)) Src.Add(FName(*KV.Key), Sv); }
				}
				const FString Bk = View ? TEXT("_back") : TEXT("");
				for (const TCHAR* Fm : Fams)
				{
					const TArray<FName>* Tks0 = S.AnimTakes.Find(Fm);
					if (!Tks0) continue;
					TArray<FName> Tks = *Tks0; Tks.Sort([](const FName& X, const FName& Y) { return X.ToString() < Y.ToString(); });
					for (const FName& Tk : Tks)
					{
						const FPFAnim* A = S.Anims.Find(Tk);
						if (!A) continue;
						FReelScene Z; Z.View = View; Z.Take = Tk; Z.Mode = TEXT("engine+swap");
						const FString F(Fm), Sv = Src.FindRef(Tk);
						Z.Note = Sv;
						if (F.StartsWith(TEXT("gk_dive")))
						{
							Z.Kind = EK::Dive; Z.Cat = (F == TEXT("gk_dive_high") ? TEXT("dive_high") : TEXT("dive_low")) + Bk; Z.Mode = TEXT("engine");
							Z.Side = Sv.EndsWith(TEXT("_flip")) ? -1 : 1; if (FParse::Param(FCommandLine::Get(), TEXT("pfreelflip"))) Z.Side = -Z.Side;
							const FString C = A->Cat.ToString();
							if (C == TEXT("gk_short")) { Z.Frac = 0.35f; Z.Z = 0.3f; }
							else if (C == TEXT("gk_low")) { Z.Frac = 0.65f; Z.Z = 0.35f; }
							else if (C == TEXT("gk_mid")) { Z.Frac = 0.6f; Z.Z = 1.45f; }
							else if (C == TEXT("gk_high")) { Z.Frac = 0.7f; Z.Z = 1.9f; }
							else if (C == TEXT("gk_long")) { Z.Frac = 0.9f; Z.Z = 1.6f; }
							else { Z.Frac = 1.f; Z.Z = 2.15f; }
							Z.Note = FString::Printf(TEXT("%s (%s), %s dive, ball at %.2f m"), *Sv, *C, Z.Side > 0 ? TEXT("screen-left (as drawn)") : TEXT("screen-right (mirrored)"), Z.Z);
								// v0.17 gkdive2 films: -pfgkreeldistinct keeps one take of each drawing (a _flip twin is the same frames),
								// -pfgkreelboth films every dive to both sides (category <cat>_L / <cat>_R)
								static const bool bDistinct = FParse::Param(FCommandLine::Get(), TEXT("pfgkreeldistinct")), bBoth = FParse::Param(FCommandLine::Get(), TEXT("pfgkreelboth"));
								if (bDistinct)
								{
									bool bSame = false;
									for (const FName& Ot : Tks)
									{
										if (Ot == Tk) break;
										const FPFAnim* OA = S.Anims.Find(Ot);
										if (!OA || OA->N != A->N) continue;
										bool bAll = true;
										for (int32 i = 0; i < A->N && bAll; ++i)
										{
											const FPFFrame& F1 = S.Get(EPFDir::S, FPFSpriteSet::AnimFrame(Tk, i)); const FPFFrame& F2 = S.Get(EPFDir::S, FPFSpriteSet::AnimFrame(Ot, i));
											bAll = F1.UV0.Equals(F2.UV0) && F1.UV1.Equals(F2.UV1) && F1.bFlip == F2.bFlip;
										}
										if (bAll) { bSame = true; break; }
									}
									if (bSame) continue;
								}
								if (bBoth)
								{
									for (int32 Sd : { 1, -1 })
									{
										FReelScene Z2 = Z; Z2.Side = Sd; Z2.Cat = Z.Cat + (Sd > 0 ? TEXT("_L") : TEXT("_R"));
										Z2.Note = FString::Printf(TEXT("%s (%s), %s dive, ball at %.2f m"), *Sv, *C, Sd > 0 ? TEXT("screen-left") : TEXT("screen-right"), Z.Z);
										Scenes.Add(Z2);
									}
									continue;
								}
						}
						else if (F == TEXT("gk_set")) { Z.Kind = EK::Set; Z.Cat = TEXT("set") + Bk; }
						else if (F == TEXT("gk_ready")) { Z.Kind = EK::Ready; Z.Cat = TEXT("ready") + Bk; Z.Note += TEXT(" - the engine draws only gk_ready (its first take) for a keeper standing with the ball near; the others are swapped in"); }
						else if (F == TEXT("gk_getup")) { Z.Kind = EK::Getup; Z.Cat = TEXT("getup") + Bk; }
						else if (F == TEXT("gk_high")) { Z.Kind = EK::HighCatch; Z.Cat = TEXT("catch_high") + Bk; }
						else if (F == TEXT("gk_punch")) { Z.Kind = EK::Punch; Z.Cat = TEXT("punch") + Bk; }
						else if (F == TEXT("gk_tip")) { Z.Kind = EK::Tip; Z.Cat = TEXT("tip") + Bk; }
						else if (F == TEXT("gk_parry")) { Z.Kind = EK::Parry; Z.Cat = TEXT("parry") + Bk; }
						else if (F == TEXT("walk")) { Z.Kind = EK::Walk; Z.Cat = TEXT("walk") + Bk; }
						else if (F == TEXT("run")) { Z.Kind = EK::Run; Z.Cat = TEXT("run") + Bk; }
						else { Z.Kind = EK::GoalKick; Z.Cat = TEXT("goalkick") + Bk; Z.Mode = F == TEXT("gk_goalkick") ? TEXT("engine") : TEXT("forced"); if (F != TEXT("gk_goalkick")) Z.Note += TEXT(" - never drawn by the engine today; played over its phase of the goal kick"); }
						Scenes.Add(Z);
					}
				}
				// clips with no approved take: what the engine draws today
				struct FNo { EK K; const TCHAR* Clip; const TCHAR* Note; };
				static const FNo No[] = {
					{ EK::Carry, TEXT("gk_carry"), TEXT("walking with the ball in his hands (no gk_hold_walk / gk_carry take): the still gk_hold_ball, missing in W98A, so Draw falls back to idle") },
					{ EK::Catch, TEXT("gk_catch"), TEXT("a low ball caught standing (no gk_catch take)") },
					{ EK::Pickup, TEXT("gk_pickup"), TEXT("a ground ball gathered (no gk_scoop take)") },
					{ EK::Throw, TEXT("gk_throw"), TEXT("throw out (no gk_throw take)") },
					{ EK::Roll, TEXT("gk_roll"), TEXT("short roll out (no gk_roll take)") },
					{ EK::Punt, TEXT("gk_punt"), TEXT("kick from the hands (no gk_punt / gk_punt2 take)") },
					{ EK::Smother, TEXT("gk_smother"), TEXT("down at a forward's feet (no gk_smother takes)") },
					{ EK::Conceded, TEXT("gk_conceded"), TEXT("beaten, the ball in the net (no gk_conceded take)") } };
				for (const FNo& N : No) { FReelScene Z; Z.View = View; Z.Kind = N.K; Z.Take = N.Clip; Z.Cat = TEXT("no_take") + Bk; Z.Mode = TEXT("no take"); Z.Note = N.Note; Scenes.Add(Z); }
			}
		}
		else
		{
			// the outfield takes (W98A player): by family, each played by the clip the engine plays it with
			const FPFPlayer* Ref = nullptr; for (const FPFPlayer& Q : P) if (!Q.bKeeper && Q.Team == 1) { Ref = &Q; break; }
			if (Ref)
			{
				const FPFSpriteSet& S = Sets[Ref->SpriteSet];
				struct FOf { const TCHAR* Fam; EK K; const TCHAR* Clip; const TCHAR* Cat; };
				static const FOf Of[] = {
					{ TEXT("shot"), EK::OKick, TEXT("shot"), TEXT("shot") }, { TEXT("shot_hard"), EK::OKick, TEXT("shot"), TEXT("shot") }, { TEXT("volley"), EK::OKick, TEXT("volley"), TEXT("volley") }, { TEXT("bicycle"), EK::OKick, TEXT("bicycle"), TEXT("volley") },
					{ TEXT("header"), EK::OHeader, TEXT("header"), TEXT("header") }, { TEXT("pass"), EK::OKick, TEXT("pass"), TEXT("pass") }, { TEXT("pass_short"), EK::OKick, TEXT("pass"), TEXT("pass") },
					{ TEXT("pass_long"), EK::OKick, TEXT("pass"), TEXT("pass") }, { TEXT("through_ball"), EK::OKick, TEXT("pass"), TEXT("pass") }, { TEXT("cross"), EK::OKick, TEXT("lob"), TEXT("cross") },
					{ TEXT("corner"), EK::OKick, TEXT("lob"), TEXT("cross") }, { TEXT("chest"), EK::OChest, TEXT("chest"), TEXT("control") }, { TEXT("first_touch"), EK::OFirstTouch, TEXT(""), TEXT("control") },
					{ TEXT("tackle"), EK::OTackle, TEXT("tackle"), TEXT("tackle") }, { TEXT("slide"), EK::OSlide, TEXT("slide"), TEXT("tackle") }, { TEXT("block"), EK::OBlock, TEXT("block"), TEXT("tackle") },
					{ TEXT("celebrate"), EK::OCeleb, TEXT("celebrate"), TEXT("celebrate") }, { TEXT("throwin"), EK::OThrowIn, TEXT("throwin"), TEXT("throwin") },
					{ TEXT("dribble"), EK::OLoco, TEXT(""), TEXT("run") }, { TEXT("run"), EK::OLoco, TEXT(""), TEXT("run") }, { TEXT("sprint"), EK::OLoco, TEXT(""), TEXT("run") },
					{ TEXT("jog"), EK::OLoco, TEXT(""), TEXT("run") }, { TEXT("walk"), EK::OLoco, TEXT(""), TEXT("run") }, { TEXT("idle"), EK::OIdle, TEXT(""), TEXT("idle") }, { TEXT("jockey"), EK::OJockey, TEXT(""), TEXT("idle") } };
				for (const FOf& O : Of)
					if (const TArray<FName>* Tks = S.AnimTakes.Find(O.Fam))
						for (const FName& Tk : *Tks) { FReelScene Z; Z.Kind = O.K; Z.Take = Tk; Z.Cat = O.Cat; Z.Clip = FName(O.Clip); Z.Mode = TEXT("engine+swap"); Z.Note = O.Fam; Scenes.Add(Z); }
			}
		}
		// v0.18 -pfgkreelheld: the dives caught and held, one low and one high take of each view, to both sides
		if (!bOutfield && FParse::Param(FCommandLine::Get(), TEXT("pfgkreelheld")))
		{
			TArray<FReelScene> Held; TSet<FString> Seen;
			for (const FReelScene& Z : Scenes)
				if (Z.Kind == EK::Dive && !Seen.Contains(FString::Printf(TEXT("%d%s"), Z.View, *Family(Z.Take.ToString()))))
				{
					Seen.Add(FString::Printf(TEXT("%d%s"), Z.View, *Family(Z.Take.ToString())));
					for (int32 Sd : { 1, -1 }) { FReelScene Z2 = Z; Z2.Side = Sd; Z2.Cat = TEXT("held_") + Z.Cat + (Sd > 0 ? TEXT("_L") : TEXT("_R")); Z2.Note = Z.Note + TEXT(" - caught and held"); Held.Add(Z2); }
				}
			Scenes = Held;
		}
		// v0.18 -pfreeldirs: the dribble in the 8 screen directions
		if (bOutfield && FParse::Param(FCommandLine::Get(), TEXT("pfreeldirs")))
		{
			static const TCHAR* DN[8] = { TEXT("south"), TEXT("south-east"), TEXT("east"), TEXT("north-east"), TEXT("north"), TEXT("north-west"), TEXT("west"), TEXT("south-west") };
			TArray<FReelScene> Dirs;
			for (const FReelScene& Z : Scenes)
				if (Z.Kind == EK::OLoco && Family(Z.Take.ToString()) == TEXT("dribble"))
				{
					for (int32 d = 0; d < 8; ++d) { FReelScene Z2 = Z; Z2.Dir8 = d; Z2.Cat = FString::Printf(TEXT("dribble_%s"), DN[d]); Dirs.Add(Z2); }
					break;
				}
			Scenes = Dirs;
		}
		// filters
		FString Only; FParse::Value(FCommandLine::Get(), TEXT("pfgkreelonly="), Only, false);   // (not stopping at a comma)
		TArray<FString> Onlys; Only.ParseIntoArray(Onlys, TEXT(","));   // (v0.18: a comma list, any of them)
		if (Onlys.Num()) Scenes.RemoveAll([&](const FReelScene& Z) { return !Onlys.ContainsByPredicate([&](const FString& O) { return Z.Cat.Contains(O) || Z.Take.ToString().Contains(O); }); });
		int32 From = 0, Count = 100000;
		FParse::Value(FCommandLine::Get(), TEXT("pfgkreelfrom="), From); FParse::Value(FCommandLine::Get(), TEXT("pfgkreelcount="), Count);
		Sc = From - 1; Last = FMath::Min(Scenes.Num(), From + Count);
		UE_LOG(LogPF, Display, TEXT("PFGKREEL %d scenes, filming %d..%d%s"), Scenes.Num(), From, Last - 1, FString(FCommandLine::Get()).Contains(TEXT("pfgkside")) ? TEXT(" (-pfgkside)") : TEXT(""));
		Z0 = CamZoom;
		Phase = EPFPhase::Play; SetBanner(TEXT(""), 0);
		if (Scenes.Num() == 0) { FPlatformMisc::RequestExit(false); return true; }
	}

	// warm-up: the stadium and the sprites load while the first frames draw
	if (Wait > 0.f) { Wait -= Dt; Phase = EPFPhase::Play; PresentTick(Dt); return true; }
	if (Sc >= Last) { static float Q = 0.f; Q += Dt; GKReelWho = -1; if (Q > 1.5f) FPlatformMisc::RequestExit(false); return true; }

	// ------------------------------------------------------------ the second camera of the frame just filmed: no step
	// v0.18 -pfreelcamc: a third camera, the match camera's zoom on the close camera's spot (the man at match size, centred)
	static const bool bCamC = FParse::Param(FCommandLine::Get(), TEXT("pfreelcamc"));
	if (Parity == 2 && bStarted)
	{
		CamZoom = Z0; CamCenter = CamB; CamFocusS = CamB; CamVel = FVector2D::ZeroVector;
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("gkr_%04d_C_%03d.png"), Sc, Fr), false, false);
		Parity = 0; ++Fr;
		return true;
	}
	if (Parity == 1 && bStarted)
	{
		CamZoom = Z0 * ZoomB; CamCenter = CamB; CamFocusS = CamB; CamVel = FVector2D::ZeroVector;
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("gkr_%04d_B_%03d.png"), Sc, Fr), false, false);
		if (bCamC) { Parity = 2; return true; }
		Parity = 0; ++Fr;
		return true;
	}

	// ------------------------------------------------------------ a new scene
	auto Others = [&]()
	{
		for (FPFPlayer& Q : P) if (Q.Index != Who && Q.Index != Sh && Q.Index != A2 && Q.Index != D1 && Q.Index != D2) { Q.Vel = FVector2D::ZeroVector; Q.Act = EPFAct::None; Q.Wish = FVector2D::ZeroVector; }
	};
	if (!bStarted || (DoneAt >= 0.f && T > DoneAt + 0.8f) || T > TEnd)
	{
		if (bStarted)
			UE_LOG(LogPF, Display, TEXT("PFGKREEL scene %d frames %d"), Sc, Fr);
		++Sc; bStarted = true;
		if (Sc >= Last) return true;
		const FReelScene& Z = Scenes[Sc];
		T = -1.0f; Fr = 0; Parity = 0; DoneAt = -1.f; TEnd = 7.5f; bTouched = bLaunched = bFlag = bReaim = false;
		GKReelTake = NAME_None; GKReelForce = NAME_None; GKReelForceT = 0.f; bGKReelLoop = true;
		bKeeperHands = false; HoldT = 0.f; Ball = FPFBall(); Dust.Reset();
		Phase = EPFPhase::Play; GoalT = -1.f; Highlight = 0.f; SetBanner(TEXT(""), 0);
		// who: the keeper with the view's takes (or an outfielder), a shooter and a second forward, two defenders
		Who = -1;
		for (const FPFPlayer& Q : P)
			if (bOutfield ? (!Q.bKeeper && Q.Team == 1) : (Q.bKeeper && Q.SetFront >= 0 && Q.SpriteSet == (Z.View ? Q.SetBack : Q.SetFront))) { Who = Q.Index; break; }
		if (Who < 0) { UE_LOG(LogPF, Warning, TEXT("PFGKREEL scene %d: nobody to film"), Sc); bStarted = true; DoneAt = -10.f; return true; }
		Sh = A2 = D1 = D2 = -1;
		if (!bOutfield && Who >= 0 && FParse::Param(FCommandLine::Get(), TEXT("pfreelother"))) for (const FPFPlayer& Q : P) if (Q.bKeeper && Q.Team != P[Who].Team) { Who = Q.Index; break; }   // v0.29 test: the man in the other goal
		const int32 MyT = P[Who].Team;
		for (const FPFPlayer& Q : P)
		{
			if (Q.bKeeper || Q.Index == Who) continue;
			if (Q.Team != MyT) { if (Sh < 0) Sh = Q.Index; else if (A2 < 0) A2 = Q.Index; }
			else { if (D1 < 0) D1 = Q.Index; else if (D2 < 0) D2 = Q.Index; }
		}
		for (FPFPlayer& Q : P) { Q.Act = EPFAct::None; Q.Vel = FVector2D::ZeroVector; Q.PresClip = NAME_None; Q.bCharging = false; Q.PendingKick = EPFKick::None; Q.SetT = 0.f; Q.ReactWait = 0.f; Q.TurnT = 0.f; Q.SkillT = 0.f; Q.TouchT = 0.f; Q.PlantT = 0.f; Q.PrevSpeed = 0.f; Q.DrawDir = 255; Q.LocoBand = 255; Q.NoTouch = 0.f; Q.KickAnim = NAME_None; Q.bOneHand = false; Q.DiveDir = FVector2D::ZeroVector; Q.bRestAdded = false; }
		GKReelWho = Who;
		// v0.18 anim-fix (test only): -pfgkreelas=<portrait id> (e.g. france_7) films the keeper with that man's head and look,
		// for the heads films (a keeper with long dreadlocks); his cached head type and look materials are made again
		{
			static FString As; static const bool bAs = FParse::Value(FCommandLine::Get(), TEXT("pfgkreelas="), As);
			FPFPlayer& Kq = P[Who];
			if (bAs && Kq.Setup.Portrait != As)
			{
				Kq.Setup.Portrait = As;
				HeadTypes.Remove(uint32(Kq.Team) * 256u + uint32(Kq.Index));
				const uint32 Lo = uint32(Kq.Team * 0x100 + Kq.Index);
				for (auto It = Mids.CreateIterator(); It; ++It) { const uint32 L = uint32(It.Key() & 0xFFFFFFFFull); if (L == 0x10000 + Lo || L == 0x20000 + Lo || L == 0x30000 + Lo) It.RemoveCurrent(); }
			}
		}
		// the goal he defends (outfield scenes: the goal team 1 attacks, the shooter's view)
		FPFPlayer& K = P[Who];
		const float Gx = bOutfield ? GoalCentre(MyT, true).X : GoalCentre(MyT, false).X, In = Gx < 0.f ? 1.f : -1.f;
		const float Xk = Gx + In * 0.9f;
		Reach = K.A.KeeperReach;
		K.Pos = FVector2D(Xk, 0.f); K.Facing = FVector2D(In, 0.f);
		Spot = FVector2D(Gx, 0.f);
		// the others near the goal in their places for a shot from the edge of the box
		auto Put = [&](int32 i, FVector2D At, FVector2D Face) { if (i >= 0) { P[i].Pos = At; P[i].Facing = RSafeN(Face); P[i].Vel = FVector2D::ZeroVector; } };
		Put(Sh, FVector2D(Gx + In * 17.f, -Z.Side * 3.f), FVector2D(-In, 0)); Put(A2, FVector2D(Gx + In * 10.f, Z.Side * 6.f), FVector2D(-In, 0));
		Put(D1, FVector2D(Gx + In * 9.f, -Z.Side * 1.f), FVector2D(In, 0)); Put(D2, FVector2D(Gx + In * 7.f, Z.Side * 9.f), FVector2D(In, 0));
		Ball.Pos = FVector(Gx + In * 16.4f, -Z.Side * 3.f, 0.11f);
		// the scene's own set-up
		const float Rh = FMath::Max(Reach, 0.5f);
		switch (Z.Kind)
		{
		case EK::Dive: case EK::Getup:
		{
			const bool bHigh = Z.Kind == EK::Dive && Z.Take.ToString().StartsWith(TEXT("gk_dive_high"));
			const float MoveT = (bHigh ? 0.45f : 0.29f) + 0.08f, Frac = Z.Kind == EK::Getup ? 0.85f : Z.Frac;
			const float Y0 = -Z.Side * 0.9f;
			K.Pos.Y = Y0; AimAt = K.Pos;
			Tc = 0.75f; Td = Tc - 0.7f * MoveT;
			const float Hy = Y0 + Z.Side * (Rh * Frac * 0.7f + 0.5f * 0.7f);
			Target = Z.Kind == EK::Getup ? FVector(Gx - In * 0.4f, Z.Side * (RGoalHalf + 0.7f), 0.3f) : FVector(Xk, FMath::Clamp(Hy, -RGoalHalf - 0.6f, RGoalHalf + 0.6f), Z.Z);
			if (Z.Kind == EK::Getup) GKReelTake = Z.Take;
			break;
		}
		case EK::Set: GKReelTake = Z.Take; P[Sh].Pos = FVector2D(Gx + In * 24.f, -Z.Side * 3.f); Tc = 0.8f; Target = FVector(Gx - In * 0.5f, Z.Side * (RGoalHalf + 1.6f), 0.7f); break;
		case EK::Ready: GKReelTake = Z.Take; K.Pos = FVector2D(Xk + In * 1.5f, 0.f); P[Sh].Pos = FVector2D(Gx + In * 24.f, -6.f); P[A2].Pos = FVector2D(Gx + In * 22.f, 7.f); Ball.Pos = FVector(P[Sh].Pos + FVector2D(-In * 0.6f, 0.f), 0.11f); TEnd = 3.4f; break;
		case EK::HighCatch: case EK::Punch:
			GKReelTake = Z.Take; K.Pos = FVector2D(Xk, Z.Side * 1.f);
			P[Sh].Pos = FVector2D(Gx + In * 13.f, Z.Side * 27.f); P[Sh].Facing = RSafeN(FVector2D(-In * 0.3f, -Z.Side));
			Ball.Pos = FVector(P[Sh].Pos + P[Sh].Facing * 0.6f, 0.11f);
			P[A2].Pos = FVector2D(Gx + In * 7.f, -Z.Side * 1.f); P[D1].Pos = FVector2D(Gx + In * 5.f, Z.Side * 1.5f);
			Tc = 1.1f; Target = FVector(Xk + In * 2.4f, -Z.Side * 0.3f, Z.Kind == EK::Punch ? 2.45f : 2.3f);
			break;
		case EK::Tip: GKReelTake = Z.Take; Tc = 0.7f; Target = FVector(Xk, 0.3f * Z.Side, 2.25f); break;
		case EK::Parry: GKReelTake = Z.Take; Tc = 0.62f; Target = FVector(Xk, 0.15f * Z.Side, 1.1f); break;
		case EK::Catch: Tc = 0.7f; Target = FVector(Xk, 0.1f, 0.6f); break;
		case EK::Walk: GKReelTake = Z.Take; K.Pos = FVector2D(Xk, -2.4f); P[Sh].Pos = FVector2D(Gx + In * 26.f, 4.f); Ball.Pos = FVector(P[Sh].Pos + FVector2D(-In * 0.6f, 0.f), 0.11f); TEnd = 4.6f; break;
		case EK::Run: GKReelTake = Z.Take; P[Sh].Pos = FVector2D(Gx + In * 32.f, 0.f); Ball.Pos = FVector(P[Sh].Pos + FVector2D(-In * 0.6f, 0.f), 0.11f); Tc = 1.25f; Target = FVector(Gx + In * 9.f, Z.Side * 3.f, 0.11f); TEnd = 3.6f; break;
		case EK::Pickup: K.Pos = FVector2D(Xk + In * 1.f, 0.f); Tc = 1.4f; Target = FVector(Xk + In * 2.f, 0.f, 0.11f); TEnd = 3.6f; break;
		case EK::Carry: case EK::Throw: case EK::Roll: case EK::Punt:
			K.Pos = FVector2D(Gx + In * (Z.Kind == EK::Carry ? 1.5f : 8.f), 0.f); GiveKeeperHands(K); K.Facing = FVector2D(In, 0.f);
			P[D1].Pos = FVector2D(Gx + In * 22.f, -10.f); P[D2].Pos = FVector2D(Gx + In * 14.f, 18.f); P[Sh].Pos = FVector2D(Gx + In * 25.f, 6.f); P[A2].Pos = FVector2D(Gx + In * 18.f, -4.f);
			TEnd = Z.Kind == EK::Carry ? 6.0f : 3.4f; T = -0.4f;
			break;
		case EK::Smother: P[Sh].Pos = FVector2D(Gx + In * 13.f, 1.f); Ball.Pos = FVector(P[Sh].Pos + FVector2D(-In * 0.6f, 0.f), 0.11f); Ball.Owner = Sh; TEnd = 3.8f; break;
		case EK::Conceded:
			K.Pos = FVector2D(Xk, Z.Side * 1.2f); K.Act = EPFAct::Celebrate; K.Clip = TEXT("dejected"); K.ActT = -0.2f; K.ActLen = 99.f;
			Ball.Pos = FVector(Gx - In * 1.2f, -Z.Side * 2.f, 0.11f); TEnd = 3.0f; T = -0.2f;
			break;
		case EK::GoalKick:
		{
			const FString F = Family(Z.Take.ToString());
			if (F == TEXT("gk_goalkick")) GKReelTake = Z.Take;
			Spot = FVector2D(Gx + In * 5.5f, -Z.Side * 5.f);
			Ball.Pos = FVector(Spot, 0.11f);
			const FVector2D Line = RSafeN(FVector2D(-Spot.X * 0.3f, -Spot.Y));
			K.Pos = Spot - Line * 0.6f; K.Facing = Line;
			P[Sh].Pos = FVector2D(Gx + In * 30.f, 6.f); P[A2].Pos = FVector2D(Gx + In * 36.f, -8.f); P[D1].Pos = FVector2D(Gx + In * 20.f, 12.f); P[D2].Pos = FVector2D(Gx + In * 18.f, -14.f);
			Target = FVector(Spot + Line * 45.f, 0.11f);
			TEnd = 6.5f; T = -0.4f;
			break;
		}
		default:
		{
			// outfield: the man on the edge of the box (shots, passes, control) or out on the pitch
			K.Pos = FVector2D(Gx + In * 17.f, -3.f); K.Facing = FVector2D(-In, 0.f);
			Ball.Pos = FVector(K.Pos + K.Facing * 0.55f, 0.11f);
			if (Z.Clip == TEXT("lob")) { K.Pos = FVector2D(Gx + In * 12.f, -30.f); K.Facing = RSafeN(FVector2D(-In * 0.4f, 1.f)); Ball.Pos = FVector(K.Pos + K.Facing * 0.55f, 0.11f); }
			if (Z.Clip == TEXT("bicycle")) { K.Pos = FVector2D(Gx + In * 8.f, 1.f); K.Facing = FVector2D(In, 0.f); Ball.Pos = FVector(Gx + In * 12.f, 26.f, 0.11f); }   // v0.17: back to goal, the cross to come from the wing
			if (Z.Kind == EK::OThrowIn) { K.Pos = FVector2D(Gx + In * 30.f, -34.4f); K.Facing = FVector2D(0.f, 1.f); }
			for (FPFPlayer& Q : P) if (Q.bKeeper && Q.Team != P[Who].Team) { Q.Pos = FVector2D(Gx + In * 0.9f, 0.f); Q.Facing = FVector2D(In, 0.f); }
			GKReelTake = Z.Take; TEnd = 3.4f;
			// v0.18 -pfreeldirs: the dribbler alone (everyone else 25 m off, out of his way and the close camera's frame)
			// v0.23.3: nobody else stands on his spot or in front of him in the takes he does alone (two men drawn over each other hid the drawing)
			if (Z.Kind == EK::OCeleb || Z.Kind == EK::OKick || Z.Kind == EK::OHeader || Z.Kind == EK::OChest || Z.Kind == EK::OSlide) for (FPFPlayer& Q : P) if (Q.Index != Who && !Q.bKeeper && FVector2D::Distance(Q.Pos, K.Pos) < 3.f) Q.Pos = K.Pos + FVector2D(-In * 14.f, Q.Index % 2 ? 9.f : -9.f);
			if (Z.Dir8 >= 0) for (FPFPlayer& Q : P) if (Q.Index != Who && !Q.bKeeper) Q.Pos = K.Pos + FVector2D(Q.Index % 2 ? 25.f : -25.f, Q.Pos.Y >= K.Pos.Y ? 25.f : -25.f);
			break;
		}
		}
		K0 = K.Pos;
		// cameras: A the match camera's framing (between the man and the play), B closer on him and where he goes
		const FVector2D PlayAt = FVector2D(Ball.Pos.X, Ball.Pos.Y);
		CamA = Proj.ToAtlas(FVector(FMath::Lerp(K.Pos, PlayAt, 0.3f), 0.f));
		FVector2D BAt = K.Pos;
		if (Z.Kind == EK::Dive || Z.Kind == EK::Getup) BAt = K.Pos + FVector2D(0.f, Z.Side * Rh * 0.45f);
		if (Z.Kind == EK::Walk) BAt = K.Pos + FVector2D(In * 1.f, 2.4f);
		if (Z.Kind == EK::Carry) BAt = K.Pos + FVector2D(In * 3.5f, 0.f);
		if (Z.Kind == EK::Run || Z.Kind == EK::Pickup) BAt = FMath::Lerp(K.Pos, FVector2D(Target.X, Target.Y), 0.6f);
		if (Z.Kind == EK::HighCatch || Z.Kind == EK::Punch) BAt = FMath::Lerp(K.Pos, FVector2D(Target.X, Target.Y), 0.7f);
		if (Z.Kind == EK::GoalKick) BAt = K.Pos - RSafeN(FVector2D(-Spot.X * 0.3f, -Spot.Y)) * 1.5f;
		CamB = Proj.ToAtlas(FVector(BAt.X, BAt.Y, Z.Kind == EK::Dive || Z.Kind == EK::Getup ? 0.5f : 0.9f));   // a dive: his take-off and his landing both in frame
		ZoomB = 2.2f; FParse::Value(FCommandLine::Get(), TEXT("pfreelzoomb="), ZoomB);   // v0.18: -pfreelzoomb=4 films the drawing at 4x
		UE_LOG(LogPF, Display, TEXT("PFGKREEL scene %d | view %s | cat %s | take %s | mode %s | keeper %d team %d | %s"), Sc, Z.View ? TEXT("back") : TEXT("front"), *Z.Cat, *Z.Take.ToString(), *Z.Mode, Who, MyT, *Z.Note);
	}

	// ------------------------------------------------------------ step the scene by one filmed frame (120 Hz inside)
	const FReelScene& Z = Scenes[Sc];
	FPFPlayer& K = P[Who];
	const float Gx = bOutfield ? GoalCentre(K.Team, true).X : GoalCentre(K.Team, false).X, In = Gx < 0.f ? 1.f : -1.f;
	const float Xk = Gx + In * 0.9f;
	const int32 NS = 8; const float H = FrameDt() / NS;
	auto Launch = [&](const FVector& From, const FVector& To, float Tt)
	{
		Ball.Owner = -1; bKeeperHands = false; Ball.Pos = From;
		FVector V = (To - From) / Tt; V.Z = (To.Z - From.Z) / Tt + 0.5f * RG * Tt;
		Ball.Vel = V; Ball.LastKind = int32(EPFKick::Shot); bLaunched = true;
	};
	// v0.17 fix2: a keeper's legs at the game's pace (MovePlayers: GkCadence)
	auto Gait = [&](FPFPlayer& Q, float Spd)
	{
		if (Spd <= 0.35f) return;
		const float Vr = Spd / HeightScale, Cad = Spd < 2.2f ? 1.2f : FMath::Clamp(Vr / (0.8f + 0.44f * Vr), 1.3f, 1.95f);
		Q.Gait += (Q.bKeeper && !GkOldMotion() ? GkCadence(Q, Spd < 2.2f ? FMath::Clamp(Spd / 0.45f, 1.2f, 2.2f) : FMath::Clamp(Spd / 0.96f, Cad, 2.6f)) : Cad) * H;
	};
	auto MoveTo = [&](FPFPlayer& Q, FVector2D To, float Spd, bool bFace = true) -> bool
	{
		const FVector2D D = To - Q.Pos; const float L = D.Size();
		if (L < 0.05f) { Q.Vel = FVector2D::ZeroVector; return true; }
		const float S = FMath::Min(Spd, L / H);
		Q.Vel = D / L * S; Q.Pos += Q.Vel * H; if (bFace) Q.Facing = D / L; Gait(Q, S); return false;
	};
	auto ActStep = [&](FPFPlayer& Q)
	{
		if (Q.Act == EPFAct::None) return;
		Q.ActT += H;
		if (Q.Act == EPFAct::Dive && !Q.DiveDir.IsNearlyZero() && Q.Clip.ToString().StartsWith(TEXT("gk_dive")))
		{
			const float FlT = Q.Clip.ToString().Contains(TEXT("high")) ? 0.45f : 0.29f, MoveT = FlT + 0.08f;
			// v0.17 -pfgkdive2: along the take's ground path (= the match, FPFMatch::Dive2Pos)
			const FPFAnim* DA = Dive2Begin(Q);
			FVector2D& VP = DA ? Q.DiveVPos : Q.Pos; if (DA && Q.Index == GKReelWho) DiveMeetBall(Q, *DA);
			if (Q.ActT - H < MoveT) VP += Q.DiveDir * Q.A.KeeperReach / MoveT * H;
			if (DA && Q.ActT - H <= FlT) Q.Pos = Dive2Pos(Q, *DA);
			// test only (gkdive2_check.py M6): his first dive tick as the game has him (the films are drawn every few ticks)
			if (DA && Q.Index == GKReelWho && Q.ActT - H < 1e-4f) { const FVector2D Dq = GkDrawPos(Q); UE_LOG(LogPF, Display, TEXT("PFGKD2T pose %s pos %.3f %.3f t %.3f draw %.3f %.3f"), *PoseFor(Q).ToString(), Q.Pos.X, Q.Pos.Y, Q.ActT, Dq.X, Dq.Y); }
			if (Q.ActT - H < FlT && Q.ActT >= FlT) SpawnDust(Q.Pos, Q.DiveDir, 10, 2.5f);
			Q.Vel = FVector2D::ZeroVector;
		}
		else if (Q.Act == EPFAct::Dive && Q.Clip == TEXT("gk_smother")) { if (Q.ActT < 0.2f) Q.Pos += Q.DiveDir * 1.5f * H; }
		if (Q.Act != EPFAct::Celebrate && Q.ActT >= Q.ActLen) { OnActEnd(Q); Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; }
	};
	auto Fired = [&](FPFPlayer& Q) -> bool
	{
		if (Q.Act != EPFAct::Clip || Q.bEventFired) return false;
		const FPFClip& C = PFClips::Get(Q.Clip); int32 Idx = 0; C.At(Q.ActT * Q.A.AnimRate, &Idx);
		if (C.EventIndex >= 0 && Idx >= C.EventIndex) { Q.bEventFired = true; return true; }
		return false;
	};
	for (int32 s = 0; s < NS; ++s)
	{
		const float Tp = T; T += H;
		auto At = [&](float X) { return Tp < X && T >= X; };
		Others();
		for (FPFPlayer& Q : P) if (Q.Index != Who) ActStep(Q);
		ActStep(K);
		if (K.Act == EPFAct::None && K.Index == Who && !bOutfield && Ball.Owner != Who) K.Facing = RSafeN(FVector2D(Ball.Pos.X, Ball.Pos.Y) - K.Pos, K.Facing);
		switch (Z.Kind)
		{
		case EK::Dive: case EK::Getup: case EK::Set: case EK::Tip: case EK::Parry: case EK::Catch:
		{
			FPFPlayer& S = P[Sh];
			const float EvT = ClipEvT(TEXT("shot")) / S.A.AnimRate;
			const FVector2D BallG(Ball.Pos.X, Ball.Pos.Y);
			if (Z.Kind == EK::Set && T < -EvT) { const FVector2D To = FVector2D(Gx + In * 17.f, -Z.Side * 3.f); MoveTo(S, To, 4.2f); S.Facing = RSafeN(FVector2D(-In, Z.Side * 0.15f)); Ball.Owner = Sh; Ball.Pos = FVector(S.Pos + S.Facing * 0.55f, 0.11f); }
			else if (T < -EvT - 0.05f) { const FVector2D Behind = BallG + FVector2D(In * 0.6f, 0.f); MoveTo(S, Behind, 3.f); S.Facing = RSafeN(FVector2D(-In, 0.f)); }
			if (At(-EvT)) { StartClip(S, TEXT("shot"), EPFKick::None); S.Vel = FVector2D::ZeroVector; S.KickAnim = TEXT("-"); }
			if (!bLaunched && T >= 0.f)
			{
				// v0.17 integration: a dive's shot is aimed by where he stands as it is struck (v017-anim-moves' hand-over into the set
				// stance moves him a few centimetres off his spot), so the ball flies the approved films' path to him
				if (Z.Kind == EK::Dive) { Target += FVector(K.Pos - AimAt, 0.f); AimAt = K.Pos; }
				Launch(FVector(Ball.Pos.X, Ball.Pos.Y, 0.15f), Target, Tc); Ball.LastTouch = Sh; Ball.LastTeam = S.Team;
			}
			// the keeper reads it: his set stance, then the save
			if (T > -0.6f && T < ((Z.Kind == EK::Dive || Z.Kind == EK::Getup) ? Td : Tc) && !bTouched && K.Act == EPFAct::None) K.ReactWait = -1.f;
			else if (K.Act == EPFAct::None) K.ReactWait = 0.f;
			if (Z.Kind == EK::Dive || Z.Kind == EK::Getup)
			{
				const bool bHigh = Z.Kind == EK::Dive && Z.Take.ToString().StartsWith(TEXT("gk_dive_high"));
				if (At(Td))
				{
					Dive2Stance(K);   // v0.17 -pfgkdive2: the stance he dives from (= the match)
					StartClip(K, bHigh ? (Z.Side > 0 ? TEXT("gk_dive_high_L") : TEXT("gk_dive_high_R")) : (Z.Side > 0 ? TEXT("gk_dive_low_L") : TEXT("gk_dive_low_R")));
					K.Act = EPFAct::Dive; K.DiveDir = FVector2D(0.f, Z.Side * (Z.Kind == EK::Getup ? 0.85f : Z.Frac)); K.ReactWait = 0.f; K.Facing = FVector2D(In, 0.f);
					K.DiveZ = Target.Z;   // v0.17 -pfgkdive2: the height he dives for
					K.KickAnim = Z.Kind == EK::Dive ? Z.Take : (Sets[K.SpriteSet].Anims.Contains(TEXT("gk_dive_low_16")) ? FName(TEXT("gk_dive_low_16")) : FName(TEXT("gk_dive_low_04")));
				}
				// v0.17 -pfgkdive2: a dive pushed out of the net (DivePush) lands further out; the shot is re-aimed by the same
				// amount so the glove still meets the ball (once, on his first dive tick). v0.17 integration: and by where he really
				// began the dive against the spot the shot was aimed at (v017-anim-moves leaves him a little off it; the take's path
				// is from where he began)
				if (Z.Kind == EK::Dive && !bReaim && K.Act == EPFAct::Dive && K.DiveP0N == K.ActN)
				{
					bReaim = true;
					const float FlR = bHigh ? 0.45f : 0.29f;
					FVector2D Off = K.DivePos0 - AimAt;   // (what is left after the aim at the strike)
					if (const FPFAnim* DA = Dive2Take(K))
					{
						// and the goal line's hold on his path (Dive2Pos), at the save
						FPFPlayer Qc = K; Qc.ActT = FMath::Min(Tc - Td, FlR);
						Off += Dive2Pos(Qc, *DA) - Dive2Pos(Qc, *DA, true);
					}
					if ((!K.DivePush.IsNearlyZero() || !Off.IsNearlyZero(0.005f)) && Tc - T > 0.05f)
					{
						Launch(Ball.Pos, Target + FVector(K.DivePush * FMath::Min(1.f, (Tc - Td) / FlR) + Off, 0.f), Tc - T);
						UE_LOG(LogPF, Display, TEXT("PFGKREEL push %d %.3f %.3f off %.3f %.3f"), Sc, K.DivePush.X, K.DivePush.Y, Off.X, Off.Y);
					}
				}
				if (Z.Kind == EK::Dive && At(Tc) && K.Act == EPFAct::Dive)
				{
					// parried: the whole take plays (flight, down, the take's own get-up)
						{
							// where the ball meets him, against his feet in sprite texels (the frame drawn then: the next PFGKD2 line)
							FPFProjection Pv = Proj; Pv.Az *= HeightScale;
							const float Tex = Pv.Az.Size() * PlayerHeightM / 64.f / FMath::Max(0.25f, Sets[K.SpriteSet].Texels);
							const FVector2D BO = (Pv.ToAtlas(Ball.Pos) - Proj.GroundToAtlas(GkDrawPos(K))) / Tex;   // (where he is drawn: v017-anim-moves' line hold)
							UE_LOG(LogPF, Display, TEXT("PFGKREEL contact %d ball %.1f %.1f z %.2f actT %.3f"), Sc, BO.X, BO.Y, Ball.Pos.Z, K.ActT);
						}
					bTouched = true;
					static const bool bHeldDive = FParse::Param(FCommandLine::Get(), TEXT("pfgkreelheld"));
					if (bHeldDive) { GiveKeeperHands(K); Ball.LastTouch = Who; Ball.LastTeam = K.Team; OnDiveTouch(K, true); }   // v0.18: caught and held
					else
					{
					Ball.Vel = FVector(-Ball.Vel.X * 0.22f, Z.Side * FMath::Max(6.5f, FMath::Abs((float)Ball.Vel.Y) * 0.5f + 3.f), 3.f);
					Ball.LastTouch = Who; Ball.LastTeam = K.Team; Ball.LastKind = 18;
					OnDiveTouch(K, false);
					}
				}
				if (T > Td + 0.1f && K.Act == EPFAct::None && DoneAt < 0.f) DoneAt = T;
			}
			else if (Z.Kind == EK::Set) { if (T > Tc + 0.2f) K.ReactWait = 0.f; if (T > Tc + 1.f && DoneAt < 0.f) DoneAt = T; }
			else
			{
				const float Lead = Z.Kind == EK::Tip ? 0.2f : Z.Kind == EK::Parry ? 0.12f : 0.18f;
				if (At(Tc - Lead)) { StartClip(K, Z.Kind == EK::Tip ? TEXT("gk_catch_high") : TEXT("gk_catch")); K.Act = EPFAct::Dive; K.DiveDir = FVector2D::ZeroVector; K.ReactWait = 0.f; K.Facing = FVector2D(In, 0.f); }
				if (At(Tc))
				{
					bTouched = true;
					if (Z.Kind == EK::Tip)
					{
						const float Dg = FMath::Abs(Gx - (float)Ball.Pos.X), Vx = FMath::Min(7.f, Dg / 0.16f), Tb = Dg / Vx;
						Ball.Vel = FVector(FMath::Sign(Gx) * Vx, 0.f, (2.95f - Ball.Pos.Z) / Tb + 0.5f * RG * Tb);
						K.Clip = TEXT("gk_tip"); K.ActT = 0.f; K.ActLen = PFClips::Get(K.Clip).Length();
					}
					else if (Z.Kind == EK::Parry)
					{
						Ball.Vel = FVector(-Ball.Vel.X * 0.22f, Z.Side * 7.f, 3.f);
						K.Clip = TEXT("gk_parry"); K.ActT = 0.f; K.ActLen = PFClips::Get(K.Clip).Length();
					}
					else GiveKeeperHands(K);
					Ball.LastTouch = Who; Ball.LastTeam = K.Team;
				}
				if (T > Tc && K.Act == EPFAct::None && DoneAt < 0.f) DoneAt = T + (Z.Kind == EK::Catch ? 0.6f : 0.f);
			}
			break;
		}
		case EK::Ready:
		{
			// two forwards knock it about 20 m out; he stands, the ball near
			FPFPlayer& S = P[Sh]; FPFPlayer& S2 = P[A2];
			const float Ev = ClipEvT(TEXT("pass")) / S.A.AnimRate;
			S.Facing = RSafeN(S2.Pos - S.Pos); S2.Facing = RSafeN(S.Pos - S2.Pos);
			if (At(0.2f - Ev)) { StartClip(S, TEXT("pass"), EPFKick::None); S.KickAnim = TEXT("-"); }
			if (At(0.2f)) { Launch(FVector(Ball.Pos.X, Ball.Pos.Y, 0.11f), FVector(S2.Pos.X, S2.Pos.Y, 0.11f), 1.0f); Ball.Vel.Z = 0.f; }
			if (At(1.25f)) { Ball.Owner = A2; Ball.Vel = FVector::ZeroVector; }
			if (At(1.9f - Ev)) { StartClip(S2, TEXT("pass"), EPFKick::None); S2.KickAnim = TEXT("-"); }
			if (At(1.9f)) { Launch(FVector(Ball.Pos.X, Ball.Pos.Y, 0.11f), FVector(S.Pos.X, S.Pos.Y, 0.11f), 1.0f); Ball.Vel.Z = 0.f; }
			if (At(2.95f)) { Ball.Owner = Sh; Ball.Vel = FVector::ZeroVector; }
			break;
		}
		case EK::HighCatch: case EK::Punch:
		{
			FPFPlayer& S = P[Sh];
			const float Ev = ClipEvT(TEXT("lob")) / S.A.AnimRate;
			if (At(-Ev)) { StartClip(S, TEXT("lob"), EPFKick::None); S.KickAnim = TEXT("cross"); S.CrossPeak = 3.f; }
			if (!bLaunched && T >= 0.f) Launch(FVector(Ball.Pos.X, Ball.Pos.Y, 0.15f), Target, Tc);
			// the forwards attack the ball; he comes for it
			if (T > 0.f) { MoveTo(P[A2], FVector2D(Target.X, Target.Y) + FVector2D(In * 1.5f, -Z.Side * 0.8f), 5.f); MoveTo(P[D1], FVector2D(Target.X, Target.Y) + FVector2D(In * 0.8f, Z.Side * 1.f), 4.f); }
			if (T > 0.15f && K.Act == EPFAct::None && !bTouched) MoveTo(K, FVector2D(Target.X, Target.Y) - FVector2D(In * 0.15f, 0.f), 4.5f, false);
			if (Z.Kind == EK::HighCatch)
			{
				if (At(Tc - 0.22f)) { StartClip(K, TEXT("gk_catch_high")); K.Act = EPFAct::Dive; K.DiveDir = FVector2D::ZeroVector; K.Vel = FVector2D::ZeroVector; K.Facing = FVector2D(In, 0.f); }
				if (At(Tc)) { bTouched = true; GiveKeeperHands(K); }
			}
			else
			{
				if (At(Tc - 0.25f)) { StartClip(K, TEXT("gk_punch")); K.Vel = FVector2D::ZeroVector; K.Facing = FVector2D(In, 0.f); }
				if (At(Tc)) { bTouched = true; K.bEventFired = true; Ball.Vel = FVector(RSafeN(FVector2D(In, -Z.Side * 0.7f)) * 14.f, 5.f); Ball.LastTouch = Who; }
			}
			if (bTouched && K.Act == EPFAct::None && DoneAt < 0.f) DoneAt = T + (Z.Kind == EK::HighCatch ? 0.5f : 0.f);
			break;
		}
		case EK::Walk:
		{
			// along his line facing the play, then out toward it (the walk drawn the way he faces, then the way he goes)
			FPFPlayer& S = P[Sh];
			MoveTo(S, S.Pos + FVector2D(-In * 0.5f, 0.f), 1.2f); Ball.Owner = Sh; Ball.Pos = FVector(S.Pos + S.Facing * 0.55f, 0.11f);
			if (T > 0.f && T < 2.f) { MoveTo(K, FVector2D(Xk, 2.4f), 1.4f, false); K.Facing = RSafeN(FVector2D(Ball.Pos.X, Ball.Pos.Y) - K.Pos); }
			else if (T >= 2.f && T < 3.6f) MoveTo(K, FVector2D(Xk + In * 2.6f, 2.4f), 1.5f);
			else K.Vel = FVector2D::ZeroVector;
			break;
		}
		case EK::Run: case EK::Pickup:
		{
			FPFPlayer& S = P[Sh];
			if (Z.Kind == EK::Run)
			{
				const float Ev = ClipEvT(TEXT("pass")) / S.A.AnimRate;
				S.Facing = RSafeN(FVector2D(Target.X, Target.Y) - S.Pos);
				if (At(-Ev)) { StartClip(S, TEXT("pass"), EPFKick::None); S.KickAnim = TEXT("through_ball"); }
				if (!bLaunched && T >= 0.f) { Launch(FVector(Ball.Pos.X, Ball.Pos.Y, 0.11f), Target, Tc); Ball.Vel.Z = 0.f; Ball.Vel *= 1.12f; }
				if (T > 0.1f && !bTouched) MoveTo(K, FVector2D(Target.X, Target.Y) - FVector2D(-In * 0.5f, 0.f), 6.2f);
				MoveTo(P[A2], FVector2D(Target.X, Target.Y) + FVector2D(In * 4.f, 0.f), T > 0.f ? 6.f : 0.f);
				if (!bTouched && T > 0.3f && FVector2D::Distance(K.Pos, FVector2D(Ball.Pos.X, Ball.Pos.Y)) < 1.2f) { bTouched = true; K.Vel = FVector2D::ZeroVector; StartClip(K, TEXT("gk_pickup")); GiveKeeperHands(K); }
			}
			else
			{
				// v0.17: rolled hard enough to reach him through the grass's drag (at 1/Tc of the way it stopped 3 m short)
				if (At(0.f)) { Launch(FVector(Gx + In * 16.f, 0.f, 0.11f), Target, Tc); Ball.Vel.Z = 0.f; Ball.Vel.X *= 1.76f; Ball.Vel.Y *= 1.76f; }
				if (!bTouched && T > 0.f && FVector2D::Distance(K.Pos, FVector2D(Ball.Pos.X, Ball.Pos.Y)) < 0.9f) { bTouched = true; K.Vel = FVector2D::ZeroVector; StartClip(K, TEXT("gk_pickup")); GiveKeeperHands(K); }
			}
			if (bTouched && K.Act == EPFAct::None && DoneAt < 0.f) DoneAt = T + 0.4f;
			break;
		}
		case EK::Carry:
			if (T > 0.6f && T < 4.4f) { MoveTo(K, FVector2D(Gx + In * 15.5f, 0.f), 1.6f); HoldT = FMath::Max(HoldT, 1.f); }
			else { K.Vel = FVector2D::ZeroVector; K.Facing = FVector2D(In, 0.f); }
			HoldT += H;
			break;
		case EK::Throw: case EK::Roll: case EK::Punt:
		{
			HoldT += H; K.Facing = FVector2D(In, 0.f);
			const FName Cl = Z.Kind == EK::Punt ? FName(TEXT("gk_punt")) : FName(TEXT("gk_throw"));
			// v0.17: the roll goes to the nearer man (17 m: the game rolls anything under 18 m), the throw to the farther (19 m)
			const FVector2D Aim = Z.Kind == EK::Punt ? K0 + FVector2D(In * 50.f, 4.f) : Z.Kind == EK::Roll ? P[D1].Pos : P[D2].Pos;
			if (At(0.3f)) { StartClip(K, Cl, Z.Kind == EK::Punt ? EPFKick::Punt : EPFKick::Throw); K.KickAim = Aim; K.KickTarget = Z.Kind == EK::Roll ? D1 : Z.Kind == EK::Throw ? D2 : -1; K.KickPower = 0.6f; }
			if (Fired(K) || (K.Act == EPFAct::Clip && !bLaunched && K.bEventFired))
			{
				const FVector From(K.Pos + K.Facing * 0.5f, Z.Kind == EK::Punt ? 0.6f : Z.Kind == EK::Roll ? 0.15f : 1.8f);
				Launch(From, FVector(Aim, 0.11f), Z.Kind == EK::Punt ? 2.6f : Z.Kind == EK::Roll ? 1.6f : 1.1f);
				if (Z.Kind == EK::Roll) Ball.Vel.Z = 0.f;
				Ball.LastTouch = Who; Ball.LastTeam = K.Team; K.PendingKick = EPFKick::None;
			}
			if (bLaunched && K.Act == EPFAct::None && DoneAt < 0.f) DoneAt = T + 0.2f;
			break;
		}
		case EK::Smother:
		{
			FPFPlayer& S = P[Sh];
			if (!bTouched) { MoveTo(S, FVector2D(Gx + In * 2.f, 0.6f), 4.5f); Ball.Owner = Sh; Ball.Pos = FVector(S.Pos + S.Facing * 0.6f, 0.11f); }
			if (!bTouched && T > 0.f && K.Act == EPFAct::None) MoveTo(K, FVector2D(Ball.Pos.X, Ball.Pos.Y), 4.f);
			if (!bTouched && FVector2D::Distance(K.Pos, FVector2D(Ball.Pos.X, Ball.Pos.Y)) < 1.4f)
			{
				bTouched = true; K.Vel = FVector2D::ZeroVector; S.Vel = FVector2D::ZeroVector;
				StartClip(K, TEXT("gk_smother")); K.Act = EPFAct::Dive; K.DiveDir = RSafeN(FVector2D(Ball.Pos.X, Ball.Pos.Y) - K.Pos) * 0.3f; GiveKeeperHands(K); K.ActLen = 0.95f;
			}
			if (bTouched && K.Act == EPFAct::None && DoneAt < 0.f) DoneAt = T + 0.5f;
			break;
		}
		case EK::Conceded: break;
		case EK::GoalKick:
		{
			// PFMatch.cpp's goal kick routine (v0.9.8): stand 0.4 s, four steps back on a line 20 deg off the kick, settle, a
			// three-stride run-up and the strike; a forced take plays over its own phase (the signal holds the settle longer)
			const FString F = Family(Z.Take.ToString());
			const FVector2D Line = RSafeN(FVector2D(-Spot.X * 0.3f, -Spot.Y));
			const FVector2D KickPos = Spot - Line * 0.6f, BackDir = -RSafeN(RRot(Line, Spot.Y >= 0.f ? -20.f : 20.f)), BackPos = KickPos + BackDir * 3.f;
			const float TStand = 0.4f, TBack = 1.12f, TSettle = F == TEXT("gk_signal") ? 1.6f : 0.25f, TRun = 0.55f, T0 = TStand + TBack + TSettle;
			const float Tk = FMath::Max(0.f, T);
			GKReelForce = NAME_None;
			if (K.Act == EPFAct::None && !bLaunched)
			{
				if (Tk < TStand) { K.Pos = KickPos; K.Vel = FVector2D::ZeroVector; }
				else if (Tk < TStand + TBack) { K.Pos = KickPos + BackDir * 3.f * ((Tk - TStand) / TBack); K.Vel = BackDir * 1.9f; K.Gait -= 1.8f * H; if (F == TEXT("gk_walkback")) { GKReelForce = Z.Take; GKReelForceT = Tk - TStand; } }
				else if (Tk < T0) { K.Pos = BackPos; K.Vel = FVector2D::ZeroVector; if (F == TEXT("gk_signal")) { GKReelForce = Z.Take; GKReelForceT = Tk - TStand - TBack; } }
				else if (Tk < T0 + TRun)
				{
					const float U = FMath::Clamp((Tk - T0) / TRun, 0.f, 1.f);
					K.Pos = FMath::Lerp(BackPos, KickPos, 0.6f * U + 0.4f * U * U); K.Vel = RSafeN(KickPos - BackPos) * FMath::Lerp(3.f, 6.f, U); K.Gait += 2.2f * H;
					if (F == TEXT("gk_runup")) { GKReelForce = Z.Take; GKReelForceT = Tk - T0; bGKReelLoop = false; }
				}
				else { K.Vel = FVector2D::ZeroVector; StartClip(K, TEXT("goal_kick"), EPFKick::Clear); K.KickAnim = TEXT("-"); }
				if (K.Act == EPFAct::None) K.Facing = RSafeN(Spot - K.Pos, Line);
			}
			if (Fired(K)) { Launch(FVector(Spot, 0.11f), FVector(Target.X, Target.Y, 0.11f), 2.6f); Ball.LastTouch = Who; }
			if (bLaunched && K.Act == EPFAct::None && DoneAt < 0.f) DoneAt = T + 0.3f;
			break;
		}
		default:
		{
			// ---- outfield takes
			const FString F = Z.Note;
			const FVector2D GoalAt(Gx, 0.f);
			switch (Z.Kind)
			{
			case EK::OKick:
			{
				if (Z.Clip == TEXT("bicycle"))
				{
					// v0.17 the overhead kick as the match plays it (FPFMatch::Possession / MovePlayers): a cross from the wing drops
					// to head height onto him with his back to goal; he goes up BikeLead early and strikes it at the goal
					const float Tc2 = 1.1f;
					if (At(0.f)) { Launch(FVector(Ball.Pos.X, Ball.Pos.Y, 0.15f), FVector(K.Pos + K.Facing * 0.25f, 1.85f), Tc2); Ball.LastKind = int32(EPFKick::Lob); }
					if (At(Tc2 - BikeLead)) { StartClip(K, Z.Clip, EPFKick::None); K.KickAnim = Z.Take; }
					if (At(Tc2)) { K.bEventFired = true; Launch(Ball.Pos, FVector(Gx, 1.2f, 1.6f), 0.55f); }
					if (T > Tc2 && K.Act == EPFAct::None && DoneAt < 0.f) DoneAt = T + 0.6f;
					break;
				}
				const float Ev = ClipEvT(Z.Clip) / K.A.AnimRate;
				if (T < -Ev) { Ball.Owner = Who; Ball.Pos = FVector(K.Pos + K.Facing * 0.55f, 0.11f); }
				if (At(-Ev)) { StartClip(K, Z.Clip, EPFKick::None); K.KickAnim = Z.Take; if (Z.Clip == TEXT("lob")) K.CrossPeak = 3.f; }
				if (!bLaunched && T >= 0.f)
				{
					const bool bShot = Z.Clip == TEXT("shot") || Z.Clip == TEXT("volley");
					const FVector To = bShot ? FVector(Gx, 2.4f, 1.2f) : Z.Clip == TEXT("lob") ? FVector(Gx + In * 8.f, 0.f, 1.8f) : FVector(P[A2].Pos, 0.11f);
					Launch(FVector(Ball.Pos.X, Ball.Pos.Y, Z.Clip == TEXT("volley") ? 0.7f : 0.15f), To, bShot ? 0.8f : Z.Clip == TEXT("lob") ? 1.4f : 0.9f);
					if (!bShot && Z.Clip != TEXT("lob")) Ball.Vel.Z = 0.f;
				}
				if (bLaunched && K.Act == EPFAct::None && DoneAt < 0.f) DoneAt = T + 0.5f;
				break;
			}
			case EK::OHeader: case EK::OChest: case EK::OFirstTouch:
			{
				const FName Cl = Z.Kind == EK::OHeader ? FName(TEXT("header")) : Z.Kind == EK::OChest ? FName(TEXT("chest")) : NAME_None;
				const float Tc2 = 1.0f, Ev = Cl.IsNone() ? 0.f : ClipEvT(Cl) / K.A.AnimRate;
				const FVector Meet(K.Pos + K.Facing * 0.3f, Z.Kind == EK::OHeader ? 1.75f : Z.Kind == EK::OChest ? 1.25f : 0.15f);
				if (At(0.f)) { Launch(FVector(K.Pos + K.Facing * 18.f + FVector2D(0.f, 6.f), 0.2f), Meet, Tc2); if (Z.Kind == EK::OFirstTouch) Ball.Vel.Z = 0.f; }
				if (!Cl.IsNone() && At(Tc2 - Ev)) { StartClip(K, Cl, Z.Kind == EK::OHeader ? EPFKick::Header : EPFKick::None); K.KickAnim = Z.Take; }
				if (At(Tc2))
				{
					if (Z.Kind == EK::OHeader) { Ball.Vel = FVector(RSafeN(GoalAt - K.Pos) * 14.f, 1.5f); }
					else { Ball.Owner = Who; Ball.Vel = FVector::ZeroVector; K.TouchT = 0.8f; }
				}
				if (T > Tc2 && Ball.Owner == Who) Ball.Pos = FVector(K.Pos + K.Facing * 0.55f, 0.11f);
				if (T > Tc2 + 1.0f && DoneAt < 0.f) DoneAt = T;
				break;
			}
			case EK::OTackle: case EK::OSlide: case EK::OBlock:
			{
				FPFPlayer& S = P[Sh == Who ? A2 : A2];
				if (At(-0.6f)) { S.Pos = K.Pos + K.Facing * 4.5f; S.Facing = -K.Facing; }
				if (T < 0.f) { MoveTo(S, K.Pos + K.Facing * 1.2f, 3.f, false); S.Facing = -K.Facing; Ball.Owner = S.Index; Ball.Pos = FVector(S.Pos - K.Facing * 0.5f, 0.11f); }
				if (At(0.f)) { StartClip(K, Z.Kind == EK::OSlide ? FName(TEXT("slide")) : Z.Kind == EK::OBlock ? FName(TEXT("block")) : FName(TEXT("tackle"))); if (Z.Kind == EK::OSlide) { K.Act = EPFAct::Slide; K.Vel = K.Facing * 5.f; } }
				if (K.Act == EPFAct::Slide) { K.Pos += K.Vel * H; K.Vel *= FMath::Exp(-H * 3.4f); }
				if (At(0.2f)) { Ball.Owner = -1; Ball.Vel = FVector(RRot(K.Facing, 60.f) * 6.f, 0.5f); }
				if (T > 0.3f && K.Act == EPFAct::None && DoneAt < 0.f) DoneAt = T + 0.3f;
				break;
			}
			case EK::OCeleb:
				if (At(0.f)) { K.Act = EPFAct::Celebrate; K.Clip = TEXT("celebrate"); K.ActT = 0.f; K.ActLen = 99.f; Ball.Pos = FVector(Gx - In * 1.f, 1.f, 0.11f); Ball.Vel = FVector::ZeroVector; }
				if (T > 2.6f && DoneAt < 0.f) DoneAt = T;
				break;
			case EK::OThrowIn:
			{
				const float Ev = ClipEvT(TEXT("throwin")) / K.A.AnimRate;
				Ball.Owner = -1;
				if (!bLaunched) { Ball.Pos = FVector(K.Pos + K.Facing * 0.1f, 1.9f); Ball.Vel = FVector::ZeroVector; }
				if (At(0.2f)) { StartClip(K, TEXT("throwin"), EPFKick::Throw); K.KickAnim = Z.Take; }
				if (Fired(K)) { Launch(FVector(K.Pos, 2.1f), FVector(K.Pos + FVector2D(In * 3.f, 12.f), 0.11f), 1.f); }
				if (bLaunched && K.Act == EPFAct::None && DoneAt < 0.f) DoneAt = T + 0.4f;
				(void)Ev;
				break;
			}
			case EK::OLoco:
			{
				const float Spd = F == TEXT("walk") ? 1.5f : F == TEXT("jog") ? 4.f : F == TEXT("sprint") ? K.A.MaxSpeed * K.A.SprintMul : F == TEXT("dribble") ? 4.5f : K.A.MaxSpeed * 0.8f;
				K.bSprint = F == TEXT("sprint"); K.bJog = F == TEXT("jog");
				FVector2D Dir = RSafeN(FVector2D(-In, 0.35f));
				if (Z.Dir8 >= 0)
				{
					// v0.18 -pfreeldirs: the way on the grass that the camera shows as this screen direction
					float Best = 1e9f;
					for (int32 a = 0; a < 360; ++a)
					{
						const FVector2D W = RRot(FVector2D(1.f, 0.f), float(a)), Sd = Proj.DirToScreen(W);
						const float Ang = FMath::RadiansToDegrees(FMath::Atan2(Sd.X, Sd.Y)), Dd = FMath::Abs(FMath::FindDeltaAngleDegrees(Ang, Z.Dir8 * 45.f));
						if (Dd < Best) { Best = Dd; Dir = W; }
					}
				}
				if (T > 0.f && T < 2.4f) { K.Facing = Dir; K.Vel = Dir * Spd; K.Pos += K.Vel * H; Gait(K, Spd); }
				else K.Vel = FVector2D::ZeroVector;
				if (F == TEXT("dribble")) { Ball.Owner = Who; Ball.Pos = FVector(K.Pos + K.Facing * 0.6f, 0.11f); }
				else Ball.Pos = FVector(K0 + FVector2D(0.f, 6.f), 0.11f);
				if (T > 2.8f && DoneAt < 0.f) DoneAt = T;
				break;
			}
			case EK::OIdle: case EK::OJockey:
				if (Z.Kind == EK::OJockey) { FPFPlayer& S = P[A2]; S.Pos = K.Pos + K.Facing * 3.f; S.Facing = -K.Facing; Ball.Owner = A2; Ball.Pos = FVector(S.Pos - K.Facing * 0.5f, 0.11f); }
				else Ball.Pos = FVector(K0 + FVector2D(0.f, 8.f), 0.11f);
				if (T > 2.6f && DoneAt < 0.f) DoneAt = T;
				break;
			default: break;
			}
			break;
		}
		}
		// the ball: in his hands, at a man's feet, or flying (gravity, a bounce, the grass), caught by the net
		if (Ball.Owner >= 0 && P.IsValidIndex(Ball.Owner))
		{
			const FPFPlayer& O = P[Ball.Owner];
			Ball.Pos = (bKeeperHands && O.Index == Ball.Owner) ? FVector(O.Pos, 1.0f) : (Z.Kind == EK::Dive ? Ball.Pos : Ball.Pos);
			Ball.Vel = FVector::ZeroVector;
		}
		else
		{
			Ball.Pos += Ball.Vel * H; Ball.Vel.Z -= RG * H;
			if (Ball.Pos.Z < 0.11f) { Ball.Pos.Z = 0.11f; Ball.Vel.Z = Ball.Vel.Z < -1.5f ? -Ball.Vel.Z * 0.45f : 0.f; }
			if (Ball.Pos.Z < 0.13f) { Ball.Vel.X *= FMath::Exp(-H * 0.9f); Ball.Vel.Y *= FMath::Exp(-H * 0.9f); }
			if (FMath::Abs(Ball.Pos.X) > RHalfLen + 0.2f && FMath::Abs(Ball.Pos.Y) < RGoalHalf && Ball.Pos.Z < 2.44f) { Ball.Vel.X *= 0.2f; Ball.Vel.Y *= 0.5f; }   // the net
			if (FMath::Abs(Ball.Pos.X) > RHalfLen + 1.8f) { Ball.Vel.X = 0.f; Ball.Vel.Y *= 0.5f; }
			Ball.Roll += FVector2D(Ball.Vel.X, Ball.Vel.Y).Size() * H;
		}
		MatchClock += H / 60.f;
	}
	PresentTick(FrameDt());
	// v0.18 -pfreeldirs: both cameras on the dribbler
	if (Z.Dir8 >= 0) { CamA = Proj.ToAtlas(FVector(K.Pos, 0.f)); CamB = Proj.ToAtlas(FVector(K.Pos, 0.9f)); }
	// ------------------------------------------------------------ the first camera: film the frame
	CamZoom = Z0; CamCenter = CamA; CamFocusS = CamA; CamVel = FVector2D::ZeroVector;
	FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("gkr_%04d_A_%03d.png"), Sc, Fr), false, false);
	Parity = 1;
	(void)bFlag;
	return true;
}
