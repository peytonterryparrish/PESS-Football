// Proper Football v0.17 - the owner's animation picks (default on; GameData/Sprites/W98A/picks.json, see PFMoves.h).
//
// Owner's marks on the animation board (ArtWork/board_v017_anim, ids anim_<group>_<take>): NO takes leave the game's pool,
// BEST and YES stay, unmarked stay as they are. "Some roles share a drawing (pass_00 is the same drawing as
// pass_short_00): a drop applies to every role that uses that drawing." An action left with no take plays the nearest
// approved one (a long pass the through-ball takes, a normal shot the hard-shot takes): never a standing pose.
// celebrate_01, _02, _04 "need to freeze on last frame"; volley_01 "is a bicycle kick": it is drawn only for the overhead
// kick (PFMatch Possession) and never for an ordinary volley.
#include "PFMoves.h"
#include "PFSprites.h"
#include "PFCore.h"
#include "Dom/JsonObject.h"

namespace
{
	FString FamilyOf(const FString& Take)
	{
		const int32 L = Take.Len();
		if (L > 3 && Take[L - 3] == TCHAR('_') && FChar::IsDigit(Take[L - 2]) && FChar::IsDigit(Take[L - 1])) return Take.Left(L - 3);
		return FString();
	}

	TArray<FString> Strings(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
	{
		TArray<FString> Out;
		const TArray<TSharedPtr<FJsonValue>>* A;
		if (O.IsValid() && O->TryGetArrayField(Field, A)) for (const TSharedPtr<FJsonValue>& V : *A) Out.Add(V->AsString());
		return Out;
	}

	// a plain pose name (an action's own frames, "shot_fNN", or a still, "idle") now draws another take's frames
	// the picks of a set: its kind ("outfield", "keeper"), the keeper drawn from behind its own ("keeper_back": its takes are
	// other drawings under the same names)
	FString Section(const FPFSpriteSet& S) { return S.Kind == TEXT("keeper") && S.Id.Contains(TEXT("back")) ? FString(TEXT("keeper_back")) : S.Kind; }

	void Alias(FPFSpriteSet& S, FName Plain, FName To)
	{
		const FPFAnim* T = S.Anims.Find(To);
		if (!T) return;
		const FPFAnim Copy = *T;
		S.Anims.Add(Plain, Copy);
		for (int32 i = 0; i < Copy.N; ++i)
		{
			const FName From = FPFSpriteSet::AnimFrame(Plain, i), Src = FPFSpriteSet::AnimFrame(To, i);
			if (const TArray<FName>* R = S.Resolved.Find(Src)) { const TArray<FName> RC = *R; S.Resolved.Add(From, RC); }
			if (const TArray<uint8>* RS = S.ResolvedSlot.Find(Src)) { const TArray<uint8> RSC = *RS; S.ResolvedSlot.Add(From, RSC); }
			S.Poses.Add(From);
		}
	}
}

void PFAnimPicks::Apply(FPFSpriteSet& S)
{
	if (!S.bTakes) return;
	static TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/Sprites/W98A/picks.json"));
	const TSharedPtr<FJsonObject>* KO = nullptr;
	if (!J.IsValid() || !J->TryGetObjectField(Section(S), KO)) return;
	if (GkOldMotion() && S.Kind == TEXT("keeper")) return;   // -pfoldgkmotion: the keeper as before v0.17 anim-moves (every take)
	const TSharedPtr<FJsonObject>& O = *KO;
	// the drawings marked NO (by src): every take drawn from one of them goes
	TSet<FName> DropSrc, HoldSrc;
	for (const FString& T : Strings(O, TEXT("drop"))) if (const FPFAnim* A = S.Anims.Find(FName(*T))) DropSrc.Add(A->Src.IsNone() ? FName(*T) : A->Src);
	for (const FString& T : Strings(O, TEXT("hold_last"))) if (const FPFAnim* A = S.Anims.Find(FName(*T))) HoldSrc.Add(A->Src.IsNone() ? FName(*T) : A->Src);
	TMap<FName, FName> OwnSrc;   // drawing -> the action it is kept for
	const TSharedPtr<FJsonObject>* Own;
	if (O->TryGetObjectField(TEXT("own"), Own))
		for (const auto& KV : (*Own)->Values) if (const FPFAnim* A = S.Anims.Find(FName(*KV.Key))) OwnSrc.Add(A->Src.IsNone() ? FName(*KV.Key) : A->Src, FName(*KV.Value->AsString()));
	int32 Dropped = 0;
	for (auto& KV : S.Anims)
	{
		const FName Src = KV.Value.Src.IsNone() ? KV.Key : KV.Value.Src;
		if (HoldSrc.Contains(Src)) { KV.Value.bHoldLast = true; KV.Value.bLoop = false; }
	}
	TArray<FName> Fams; S.AnimTakes.GetKeys(Fams);
	for (const FName& Fm : Fams)
	{
		TArray<FName>& Pool = S.AnimTakes[Fm];
		Pool.RemoveAll([&](const FName& Tk)
		{
			const FPFAnim* A = S.Anims.Find(Tk); const FName Src = A && !A->Src.IsNone() ? A->Src : Tk;
			const bool bGo = DropSrc.Contains(Src) || (OwnSrc.Contains(Src) && OwnSrc[Src] != Fm);
			Dropped += bGo; return bGo;
		});
	}
	for (const auto& KV : OwnSrc)
		for (const auto& A : S.Anims)
			if ((A.Value.Src.IsNone() ? A.Key : A.Value.Src) == KV.Key && !FamilyOf(A.Key.ToString()).IsEmpty()) { S.AnimTakes.FindOrAdd(KV.Value).AddUnique(A.Key); break; }
	// prefer: an action's pool in this order (the rest dropped), e.g. the get-ups that line up with the dives
	const TSharedPtr<FJsonObject>* Pref;
	if (O->TryGetObjectField(TEXT("prefer"), Pref))
		for (const auto& KV : (*Pref)->Values)
		{
			TArray<FName> P;
			for (const TSharedPtr<FJsonValue>& V : KV.Value->AsArray()) { const FName Tk(*V->AsString()); if (S.Anims.Contains(Tk)) P.Add(Tk); }
			if (P.Num()) S.AnimTakes.Add(FName(*KV.Key), P);
		}
	// fallback: an action left with no take plays the nearest approved one
	const TSharedPtr<FJsonObject>* Fb;
	if (O->TryGetObjectField(TEXT("fallback"), Fb))
		for (const auto& KV : (*Fb)->Values)
		{
			const FName Fm(*KV.Key), To(*KV.Value->AsString());
			TArray<FName>* Pool = S.AnimTakes.Find(Fm);
			const TArray<FName>* Alt = S.AnimTakes.Find(To);
			if ((!Pool || Pool->Num() == 0) && Alt && Alt->Num()) S.AnimTakes.Add(Fm, *Alt);
		}
	// a plain name (an action's own frames, used where the code asks by name: the shot's wind-up, the idle still) drawn from
	// a dropped drawing draws the first take left in its pool
	for (const FName& Fm : Fams)
	{
		const FPFAnim* A = S.Anims.Find(Fm);
		if (!A || !DropSrc.Contains(A->Src.IsNone() ? Fm : A->Src)) continue;
		const TArray<FName>* Pool = S.AnimTakes.Find(Fm);
		if (!Pool || !Pool->Num()) continue;
		const FName To = (*Pool)[0];
		Alias(S, Fm, To);
		// the still of the same name ("idle": every missing pose falls back to it) is that take's first frame
		const FName Still0 = FPFSpriteSet::AnimFrame(To, 0);
		if (S.Resolved.Contains(Fm) && S.Resolved.Contains(Still0))
		{
			const TArray<FName> R = S.Resolved[Still0]; const TArray<uint8> RS = S.ResolvedSlot.FindRef(Still0);
			S.Resolved.Add(Fm, R); if (RS.Num()) S.ResolvedSlot.Add(Fm, RS);
		}
	}
	UE_LOG(LogPF, Log, TEXT("PF picks %s (%s): %d takes left the pools, %d drawings dropped, %d held on the last frame"), *S.Id, *S.Kind, Dropped, DropSrc.Num(), HoldSrc.Num());
}

int32 PFAnimPicks::Check(const FPFSpriteSet& S, FString& Why)
{
	static TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/Sprites/W98A/picks.json"));
	const TSharedPtr<FJsonObject>* KO = nullptr;
	if (!J.IsValid() || !J->TryGetObjectField(Section(S), KO)) return 0;
	if (GkOldMotion() && S.Kind == TEXT("keeper")) return 0;
	const TSharedPtr<FJsonObject>& O = *KO;
	int32 Bad = 0;
	auto Say = [&](const FString& W) { ++Bad; if (Why.Len() < 400) Why += W + TEXT("; "); };
	auto SrcOf = [&](FName T) { const FPFAnim* A = S.Anims.Find(T); return A && !A->Src.IsNone() ? A->Src : T; };
	TMap<FName, FName> DropSrc;   // drawing -> the take marked NO
	for (const FString& T : Strings(O, TEXT("drop"))) { if (S.Anims.Contains(FName(*T))) DropSrc.Add(SrcOf(FName(*T)), FName(*T)); else Say(T + TEXT(" is not in the set")); }
	for (const auto& KV : S.AnimTakes)
	{
		if (!KV.Value.Num()) { if (DropSrc.Contains(SrcOf(KV.Key))) Say(KV.Key.ToString() + TEXT(" has no take left")); continue; }
		for (const FName& T : KV.Value) if (DropSrc.Contains(SrcOf(T))) Say(FString::Printf(TEXT("%s still plays %s (drawn as %s)"), *KV.Key.ToString(), *T.ToString(), *DropSrc[SrcOf(T)].ToString()));
		// the action's plain frames and its still draw no dropped drawing
		if (S.Anims.Contains(KV.Key) && DropSrc.Contains(SrcOf(KV.Key))) Say(KV.Key.ToString() + TEXT(" frames are a dropped drawing"));
		if (const TArray<FName>* Still = S.Resolved.Find(KV.Key))
			for (const auto& D : DropSrc)
				if (const TArray<FName>* R = S.Resolved.Find(FPFSpriteSet::AnimFrame(D.Value, 0))) if (*Still == *R) Say(KV.Key.ToString() + TEXT(" still is ") + D.Value.ToString());
	}
	for (const FString& T : Strings(O, TEXT("hold_last"))) if (const FPFAnim* A = S.Anims.Find(FName(*T))) { if (!A->bHoldLast || A->bLoop) Say(T + TEXT(" loops")); }
	const TSharedPtr<FJsonObject>* Own;
	if (O->TryGetObjectField(TEXT("own"), Own))
		for (const auto& KV : (*Own)->Values)
		{
			const FName Src = SrcOf(FName(*KV.Key)), Act(*KV.Value->AsString());
			const TArray<FName>* Mine = S.AnimTakes.Find(Act);
			if (!Mine || !Mine->ContainsByPredicate([&](FName T) { return SrcOf(T) == Src; })) Say(Act.ToString() + TEXT(" does not play ") + KV.Key);
			for (const auto& P : S.AnimTakes) if (P.Key != Act) for (const FName& T : P.Value) if (SrcOf(T) == Src) Say(P.Key.ToString() + TEXT(" still plays ") + KV.Key);
		}
	return Bad;
}
