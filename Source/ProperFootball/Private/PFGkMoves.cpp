// Proper Football v0.17 candidate - the keeper's seven moves that had no drawing (-pfgkmoves; off until the lead turns it on).
//
// Owner: "the goalkeeper, low catch, and ball in the net, gathering the ball on the ground, kicking from the hands, rolling it
// out and stuff, just make sure that he's not sliding". The game fell back to standing still for seven moments: a low ball
// caught standing (gk_catch), beaten with the ball in the net (gk_conceded), a ground ball gathered (gk_pickup), the kick
// from his hands (gk_punt), the roll out (gk_roll), the dive at a forward's feet (gk_smother) and the throw (gk_throw).
// Tools/wc98/gk_moves.py draws them with PixelLab (the gk_hold pipeline: the France keeper base figure, a skeleton job per
// facing), Tools/coupe/gk_moves_atlas.py packs the owner-test picks onto the keeper sets:
//   GameData/Sprites/W98A/<role>_moves2.{json,png}   <role> as it is (every frame where it was) with the new takes below
//   <role>_moves2_{head,uv,parts}.png, <role>_moves2_hands.json   its kit maps and the glove anchors of the new frames
// The takes are named gkm_<move>_NN (gkm_catch, gkm_conceded, gkm_pickup, gkm_punt, gkm_roll, gkm_smother, gkm_throw) so
// they never clash with the gk_hold sets' one-frame gk_catch; PoseFor / PresentPose draw them only with the switch.
#include "PFMoves.h"
#include "PFSprites.h"
#include "PFCore.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"

bool PFGkMoves::On()
{
	static const bool b = PF::Ship(TEXT("gkmoves"));   // v0.17 ship state: on (-pfnogkmoves: the seven moments stand still again)
	return b;
}

bool PFGkMoves::Role(FString& Role, TMap<FName, FVector2D>& Hands)
{
	if (!On() || !Role.StartsWith(TEXT("keeper")) || Role.EndsWith(TEXT("_moves2"))) return false;
	const FString R = Role + TEXT("_moves2");
	if (!FPaths::FileExists(PF::DataPath(FString::Printf(TEXT("GameData/Sprites/W98A/%s.json"), *R))))
	{
		UE_LOG(LogPF, Warning, TEXT("PF gkmoves: no GameData/Sprites/W98A/%s.json, %s is used without the new moves (Tools/coupe/gk_moves_atlas.py %s makes it)"), *R, *Role, *Role);
		return false;
	}
	if (TSharedPtr<FJsonObject> HJ = PF::LoadJson(FString::Printf(TEXT("GameData/Sprites/W98A/%s_hands.json"), *R)))
		for (const auto& KV : HJ->Values)
		{
			const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
			if (A.Num() >= 2) Hands.Add(FName(*KV.Key), FVector2D(A[0]->AsNumber(), A[1]->AsNumber()));
		}
	UE_LOG(LogPF, Log, TEXT("PF gkmoves: %s (%d glove anchors)"), *R, Hands.Num());
	Role = R;
	return true;
}

// the candidate a move plays: GameData/Sprites/W98A/picks.json "keeper_moves" ({"gk_throw": "a", ...}); -pfgkmv=b plays
// candidate b of every move, -pfgkmv=gk_throw:b,gk_punt:c only those (the films of the runners-up)
TCHAR PFGkMoves::Variant(const FString& Move)
{
	static TMap<FString, TCHAR> Pick;
	static bool bRead = false;
	if (!bRead)
	{
		bRead = true;
		if (TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/Sprites/W98A/picks.json")))
		{
			const TSharedPtr<FJsonObject>* KM = nullptr;
			if (J->TryGetObjectField(TEXT("keeper_moves"), KM))
				for (const auto& KV : (*KM)->Values) { FString V; if (KV.Value->TryGetString(V) && V.Len() == 1) Pick.Add(FString(KV.Key), TCHAR(FChar::ToLower(V[0]))); }
		}
		FString O;
		if (FParse::Value(FCommandLine::Get(), TEXT("pfgkmv="), O))
		{
			TArray<FString> Parts; O.ParseIntoArray(Parts, TEXT(","));
			for (const FString& Pt : Parts)
			{
				FString M, V;
				if (Pt.Split(TEXT(":"), &M, &V)) { if (V.Len() == 1) Pick.Add(M, TCHAR(FChar::ToLower(V[0]))); }
				else if (Pt.Len() == 1) for (const TCHAR* Mv : { TEXT("gk_catch"), TEXT("gk_conceded"), TEXT("gk_pickup"), TEXT("gk_punt"), TEXT("gk_roll"), TEXT("gk_smother"), TEXT("gk_throw") }) Pick.Add(FString(Mv), TCHAR(FChar::ToLower(Pt[0])));
			}
		}
	}
	const TCHAR* V = Pick.Find(Move);
	return V && *V >= TCHAR('a') && *V <= TCHAR('c') ? *V : TCHAR('a');
}

// v0.21.4 (switch gkout22, off with -pfnogkout22): the throw, the roll out and the kick from his hands drawn for the match
// camera like his saves (Tools/wc98/gk_stand22.py: toss, bowl, punt), in the sets that have them
bool PFGkMoves::Out22On() { static const bool b = PF::Ship(TEXT("gkout22")) && PF::Ship(TEXT("gkstand22")); return b; }
FName PFGkMoves::Out22(const FPFSpriteSet& S, FName Clip, bool bShort)
{
	if (!Out22On()) return NAME_None;
	static const FName Th(TEXT("gk_throw")), Pu(TEXT("gk_punt")), Toss(TEXT("gks_toss")), Bowl(TEXT("gks_bowl")), Punt(TEXT("gks_punt"));
	const FName T = Clip == Th ? (bShort ? Bowl : Toss) : Clip == Pu ? Punt : FName(NAME_None);
	return !T.IsNone() && S.Anims.Contains(T) ? T : NAME_None;
}

// "gk_throw" -> gkm_throw_NN of this set (NN = 2 x candidate, +1 the mirror image), none without the switch or the take
FName PFGkMoves::Take(const FPFSpriteSet& S, const FString& Move, bool bFlip)
{
	if (!On() || !Move.StartsWith(TEXT("gk_"))) return NAME_None;
	const FName T(*FString::Printf(TEXT("gkm_%s_%02d"), *Move.Mid(3), 2 * int32(Variant(Move) - TCHAR('a')) + (bFlip ? 1 : 0)));
	return S.Anims.Contains(T) ? T : NAME_None;
}
