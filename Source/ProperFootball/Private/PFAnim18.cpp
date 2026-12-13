// Proper Football v0.18 anim-new candidates (see PFAnim18.h). Owner, round 18:
//   12 "When we're dribbling north, I don't like how the arms go out like that. We need the arms going across the chest"
//    6 "The overhead throws of the goalkeepers can be more realistic and masculine looking"
//   10 the keeper gets up holding the ball after a diving save
// Drawn by Tools/wc98/dribble2.py and Tools/wc98/gk_moves18.py, packed by Tools/coupe/anim18_atlas.py onto twins of the
// sets the game loads, so no approved frame moves and no existing file changes. Off by default: nothing ships on.
#include "PFAnim18.h"
#include "PFRun22.h"
#include "PFTackle23.h"
#include "PFSprites.h"
#include "PFCore.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"

namespace PFAnim18
{
	// -pf<Name>=a|b|c (or the bare switch: a); 0 when off
	static TCHAR Letter(const TCHAR* Name)
	{
		const TCHAR* Cmd = FCommandLine::Get();
		FString V;
		if (FParse::Value(Cmd, *FString::Printf(TEXT("pf%s="), Name), V) && V.Len() >= 1)
		{
			const TCHAR C = FChar::ToLower(V[0]);
			return C >= TCHAR('a') && C <= TCHAR('c') ? C : TCHAR(0);
		}
		return FParse::Param(Cmd, *FString::Printf(TEXT("pf%s"), Name)) ? TCHAR('a') : TCHAR(0);
	}
	TCHAR Dribble2() { static const TCHAR c = Letter(TEXT("dribble2")); return c; }
	// v0.18 the owner's picks on the board (2026-12-06): the throw seen from the front B, from behind A. Ship state "gkthrow2"
	// (-pfnogkthrow2: today's throw); -pfgkthrow2=a|b|c still plays one candidate at both ends (the board films). 's' = the picks
	TCHAR GkThrow2() { static const TCHAR c = Letter(TEXT("gkthrow2")) ? Letter(TEXT("gkthrow2")) : PF::Ship(TEXT("gkthrow2")) ? TCHAR('s') : TCHAR(0); return c; }
	static TCHAR GkThrow2For(const FPFSpriteSet& S) { const TCHAR c = GkThrow2(); return c == TCHAR('s') ? (S.Id.Contains(TEXT("back")) ? TCHAR('a') : TCHAR('b')) : c; }
	// v0.18 the owner's picks (board, 2026-12-06: "A, B, B, A"): front low dive A, front high B, behind low B, behind high A.
	// Ship state "gkgetball" (-pfnogkgetball: today's get-up); -pfgkgetball=a|b|c plays one candidate everywhere. 's' = the picks
	TCHAR GkGetBall() { static const TCHAR c = Letter(TEXT("gkgetball")) ? Letter(TEXT("gkgetball")) : PF::Ship(TEXT("gkgetball")) ? TCHAR('s') : TCHAR(0); return c; }
	static TCHAR GkGetBallFor(const FPFSpriteSet& S, bool bHigh)
	{
		const TCHAR c = GkGetBall();
		if (c != TCHAR('s')) return c;
		return S.Id.Contains(TEXT("back")) ? (bHigh ? TCHAR('a') : TCHAR('b')) : (bHigh ? TCHAR('b') : TCHAR('a'));
	}

	bool Role(FString& Role, TMap<FName, FVector2D>& Hands)
	{
		FString R;
		if (Role == TEXT("player"))
		{
			// v0.21.3: the outfield set with the new strides, strikes and stops in rows below (it holds the dribble trials' rows too)
			const bool b22 = PFRun22::Any() && FPaths::FileExists(PF::DataPath(TEXT("GameData/Sprites/W98A/player_run22.json")));
			if (!b22 && !Dribble2()) return false;
			R = b22 ? TEXT("player_run22") : TEXT("player_drib18");
			// v0.23: the same set with the tackling moves in rows below (PFTackle23.cpp, Tools/coupe/tackle23_atlas.py); without the file, without them
			if (b22 && PFTackle23::On() && FPaths::FileExists(PF::DataPath(TEXT("GameData/Sprites/W98A/player_tk23.json")))) R = TEXT("player_tk23");
		}
		else if (Role.StartsWith(TEXT("keeper")) && !Role.EndsWith(TEXT("_gk18")) && !Role.EndsWith(TEXT("_gk22")) && !Role.EndsWith(TEXT("_gk23")))
		{
			if (!GkThrow2() && !GkGetBall()) return false;
			R = Role + TEXT("_gk18");
			// v0.21 (gkdive22, off with -pfnogkdive22): the same set with the dives, saves and get-ups drawn for this camera
			static const bool b22 = PF::Ship(TEXT("gkdive22")); static const bool b23 = FParse::Param(FCommandLine::Get(), TEXT("pfgk23")); const FString R22 = Role + (b23 ? TEXT("_gk23") : TEXT("_gk22"));
			if (b22 && FPaths::FileExists(PF::DataPath(FString::Printf(TEXT("GameData/Sprites/W98A/%s.json"), *R22)))) R = R22;
		}
		else return false;
		if (!FPaths::FileExists(PF::DataPath(FString::Printf(TEXT("GameData/Sprites/W98A/%s.json"), *R))))
		{
			UE_LOG(LogPF, Warning, TEXT("PF anim18: no GameData/Sprites/W98A/%s.json, %s is used without the new takes (Tools/coupe/anim18_atlas.py makes the twins of the ship state's sets)"), *R, *Role);
			return false;
		}
		const FString HandsRel = FString::Printf(TEXT("GameData/Sprites/W98A/%s_hands.json"), *R);
		int32 N = 0;
		if (FPaths::FileExists(PF::DataPath(HandsRel)))
			if (TSharedPtr<FJsonObject> HJ = PF::LoadJson(HandsRel))
				for (const auto& KV : HJ->Values)
				{
					const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
					if (A.Num() >= 2) { Hands.Add(FName(*KV.Key), FVector2D(A[0]->AsNumber(), A[1]->AsNumber())); ++N; }
				}
		UE_LOG(LogPF, Log, TEXT("PF anim18: %s -> %s (dribble2 %c, gkthrow2 %c, gkgetball %c; %d glove anchors)"), *Role, *R,
			Dribble2() ? Dribble2() : TCHAR('-'), GkThrow2() ? GkThrow2() : TCHAR('-'), GkGetBall() ? GkGetBall() : TCHAR('-'), N);
		Role = R;
		return true;
	}

	FName DribbleTake(const FPFSpriteSet& S)
	{
		if (!Dribble2()) return NAME_None;
		const FName T(*FString::Printf(TEXT("dribble2_%c"), Dribble2()));
		return S.Anims.Contains(T) ? T : NAME_None;
	}

	FName ThrowTake(const FPFSpriteSet& S, bool bFlip)
	{
		const TCHAR C = GkThrow2For(S);
		if (!C) return NAME_None;
		const FName T(*FString::Printf(TEXT("gkm_throw2_%02d"), 2 * int32(C - TCHAR('a')) + (bFlip ? 1 : 0)));
		return S.Anims.Contains(T) ? T : NAME_None;
	}

	const TArray<FName>* GetBallPool(const FPFSpriteSet& S, bool bHigh)
	{
		const TCHAR L = GkGetBallFor(S, bHigh);
		if (!L) return nullptr;
		// per set, by its id and atlas size (held by pointer: the address handed out stays put as the map grows)
		static TMap<FString, TSharedPtr<TArray<FName>>> Pools;
		const FString Key = FString::Printf(TEXT("%s|%.0fx%.0f|%c"), *S.Id, S.AtlasPx.X, S.AtlasPx.Y, L);
		if (const TSharedPtr<TArray<FName>>* Hit = Pools.Find(Key)) return (*Hit)->Num() ? Hit->Get() : nullptr;
		TArray<FName>& P = *Pools.Add(Key, MakeShared<TArray<FName>>());
		const int32 C = int32(L - TCHAR('a'));
		for (int32 k = 0; k < 4; ++k)
		{
			const FName T(*FString::Printf(TEXT("gk_getball_%02d"), 4 * C + k));
			if (S.Anims.Contains(T)) P.Add(T);
		}
		return P.Num() ? &P : nullptr;
	}
}
