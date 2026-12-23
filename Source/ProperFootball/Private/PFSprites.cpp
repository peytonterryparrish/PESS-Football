#include "PFSprites.h"
#include "PFAnim18.h"
#include "PFWorld.h"
#include "PFCore.h"
#include "Engine/Texture2D.h"
#include "PFEdit.h"
#include "Misc/Paths.h"
#include "Async/ParallelFor.h"
#include "PFMatch.h"
#include "PFMoves.h"

namespace
{
	// v0.14.1: the owner's approved takes are drawn in the France kit (Tools/coupe/build_anims.py); each nation's colours come
	// from the export's kit maps (GameData/Sprites/W98A/kitmaps.json): every pixel near a France kit colour (RGB distance up
	// to 40) moves by that colour's offset, skin and hair never. An edited kit then takes each colour's part (shirt, trim,
	// shorts, socks) from the nation's shipped kit.
	FColor HexC(const FString& H) { const FColor C = FColor::FromHex(H); return FColor(C.R, C.G, C.B); }
	bool Skin(int32 R, int32 G, int32 B)
	{
		const int32 Mx = FMath::Max3(R, G, B), Mn = FMath::Min3(R, G, B); const float Ch = (Mx - Mn) / 255.f, L = (Mx + Mn) / 510.f;
		if (Ch <= 0.1f || L >= 0.8f) return false;
		float H = 0.f; const float D = float(Mx - Mn);
		if (Mx == R) H = 60.f * FMath::Fmod((G - B) / D + 6.f, 6.f); else if (Mx == G) H = 60.f * ((B - R) / D + 2.f); else H = 60.f * ((R - G) / D + 4.f);
		return H >= 12.f && H <= 45.f;
	}
	// v0.15 (owner, USA: "they all have gray ... white hair, and there's a lot of white bleed through on the shorts"): the
	// outfield atlas comes with a part map (Tools/coupe/kit_parts.py, player_parts.png: part * 16 + source), so every kit
	// pixel takes its own part's colour (shirt, trim, shorts, socks, number) from the nation's kit as it is now (edited or
	// not), shaded by its brightness against the France colour it was drawn in. Hair, skin and boots are never in it.
	// (v0.18 anim-new: a twin of the outfield set, -pfdribble2's player_drib18, has its own <role>_parts.png of its size)
	bool RecolourByParts(TArray<uint8>& Px, const FString& Nation, bool bAway, const FString& Role)
	{
		struct FPm { TArray<uint8> Parts; bool bTried = false; int32 PW = 0, PH = 0; };
		static TMap<FString, FPm> Pms;
		const FString PRole = Role.StartsWith(TEXT("player_")) ? Role : FString(TEXT("player"));
		FPm& Pm = Pms.FindOrAdd(PRole);
		TArray<uint8>& Parts = Pm.Parts; int32& PW = Pm.PW; int32& PH = Pm.PH;
		if (!Pm.bTried) { Pm.bTried = true; TArray<uint8> Raw; if (PF::LoadPngRaw(FString::Printf(TEXT("GameData/Sprites/W98A/%s_parts.png"), *PRole), Raw, PW, PH)) { Parts.SetNumUninitialized(PW * PH); for (int32 i = 0; i < PW * PH; ++i) Parts[i] = Raw[i * 4 + 2]; PFNum23::PatchMap(PRole, Parts, 1, PW, PH); } }
		const FPFClub* Nw = PFWorld::FindNation(Nation);
		if (!Nw || Parts.Num() * 4 != Px.Num()) return false;
		const FPFKit& K = bAway ? Nw->Kits.Away : Nw->Kits.Home;
		const int32 Rows = 64, Per = (PW * PH + Rows - 1) / Rows;
		ParallelFor(Rows, [&](int32 R) { const int32 A = R * Per, N = FMath::Min(Per, PW * PH - A); if (N > 0) PFKitParts::Recolour(&Px[A * 4], &Parts[A], N, K); });
		return true;
	}

	// v0.17 kits2 (-pfkits2; off until the owner approves it. Owner: "every nation needs to have their own jersey ... And I
	// need to approve everything before it goes in the game"; keepers: "fix all the speckled issues or boot change color
	// issues"): each nation's own kit, a 64 x 64 strip (GameData/Kits/<nation>_<home|away|keeper>.png,
	// Tools/coupe/kits2_designs.py) painted through the atlas's UV map (GameData/Sprites/W98A/<role>_uv.png,
	// Tools/coupe/kits2.py: garment, U round the body, V down it). The keepers no longer go through the per-colour maps
	// (their 560,000 shades against 25 keys left speckle, and the boots' black moved with the kit's): only the pixels of
	// their part map change, so boots, gloves, skin and hair stay as drawn in every frame (kits2.py check asserts it).
	bool Kits2() { static const bool b = PF::Ship(TEXT("kits2")); return b; }   // v0.17 ship state: on (-pfnokits2: the old kits)
	// v0.18 kits3 (owner, after v0.17: "Belgium has the old kits ... Mexico ... Netherlands, Bulgaria, Paraguay, Nigeria, Spain,
	// Denmark, South Africa, France ... Argentina, Colombia ... where's the kits that I gave you for these teams?"): the
	// strips that lost their sheet's detail at pixel scale are drawn again closer to the owner's sheets
	// (GameData/Kits/kits3/<nation>_<home|away>.png, Tools/kits3/kits3_designs.py); the rest keep their kits2 strip.
	bool Kits3() { static const bool b = PF::Ship(TEXT("kits3")); return b; }   // v0.18 ship state: on (-pfnokits3: the v0.17 strips)

	// <role><Suffix>.png read once: 1 channel (a part map) or 3 (a UV map: U, V, garment * 16 + source)
	const TArray<uint8>* RoleMap(const FString& Role, const TCHAR* Suffix, int32 Channels)
	{
		static TMap<FString, TArray<uint8>> Maps;
		const FString Key = Role + Suffix;
		if (const TArray<uint8>* Hit = Maps.Find(Key)) return Hit->Num() ? Hit : nullptr;
		TArray<uint8>& M = Maps.Add(Key); TArray<uint8> Raw; int32 W = 0, H = 0;
		if (PF::LoadPngRaw(FString::Printf(TEXT("GameData/Sprites/W98A/%s%s.png"), *Role, Suffix), Raw, W, H))
		{
			M.SetNumUninitialized(int64(W) * H * Channels);
			for (int64 i = 0; i < int64(W) * H; ++i)
			{
				if (Channels == 1) M[i] = Raw[i * 4 + 2];
				else { M[i * 3] = Raw[i * 4 + 2]; M[i * 3 + 1] = Raw[i * 4 + 1]; M[i * 3 + 2] = Raw[i * 4]; }
			}
			PFNum23::PatchMap(Role, M, Channels, W, H);   // v0.22.1
		}
		else UE_LOG(LogPF, Warning, TEXT("PF kits2: no GameData/Sprites/W98A/%s%s.png"), *Role, Suffix);
		return M.Num() ? &M : nullptr;
	}

	bool RecolourByStrip(TArray<uint8>& Px, const FString& Nation, const FString& Kind, const FString& Role)
	{
		const TArray<uint8>* Uv = RoleMap(Role, TEXT("_uv"), 3);
		if (!Uv || Uv->Num() / 3 * 4 != Px.Num()) return false;
		TArray<uint8> S; FString From;
		if (!PFKitParts::LoadStrip(Nation, Kind, S, &From)) return false;
		const int32 N = Px.Num() / 4, Rows = 64, Per = (N + Rows - 1) / Rows;
		ParallelFor(Rows, [&](int32 R) { const int32 A = R * Per, Nn = FMath::Min(Per, N - A); if (Nn > 0) PFKitParts::RecolourStrip(&Px[int64(A) * 4], &(*Uv)[int64(A) * 3], Nn, S.GetData()); });
		UE_LOG(LogPF, Log, TEXT("PF kits2: %s %s from %s"), *Nation, *Role, *From);
		return true;
	}

	// a keeper's edited (or missing) strip: his part map (keeper_parts.png) in the nation's keeper colours
	bool RecolourKeeperParts(TArray<uint8>& Px, const FString& Nation, const FString& Role)
	{
		const TArray<uint8>* Parts = RoleMap(Role, TEXT("_parts"), 1);
		const FPFClub* Nw = PFWorld::FindNation(Nation);
		if (!Parts || !Nw || Parts->Num() * 4 != Px.Num()) return false;
		const FPFKit& K = Nw->Kits.Keeper1;
		const int32 N = Parts->Num(), Rows = 64, Per = (N + Rows - 1) / Rows;
		ParallelFor(Rows, [&](int32 R) { const int32 A = R * Per, Nn = FMath::Min(Per, N - A); if (Nn > 0) PFKitParts::Recolour(&Px[int64(A) * 4], &(*Parts)[A], Nn, K); });
		return true;
	}

	void RecolourTakes(TArray<uint8>& Px, const FString& Nation, const FString& Kind, const FString& Role)
	{
		static TSharedPtr<FJsonObject> KM = PF::LoadJson(TEXT("GameData/Sprites/W98A/kitmaps.json"));
		if (!KM.IsValid() || Nation == TEXT("france") && !PFEdit::KitEdited(Nation, Kind == TEXT("away")) && Kind != TEXT("away")) return;
		if (Kits2())
		{
			const bool bEdited = Kind != TEXT("keeper") && PFEdit::KitEdited(Nation, Kind == TEXT("away"));
			if (!bEdited && RecolourByStrip(Px, Nation, Kind, Role)) return;
			if (Kind == TEXT("keeper") && RecolourKeeperParts(Px, Nation, Role)) return;
		}
		if (Kind != TEXT("keeper") && !FParse::Param(FCommandLine::Get(), TEXT("pfoldkits")) && RecolourByParts(Px, Nation, Kind == TEXT("away"), Role)) return;
		// v0.16 (owner: "their heads are still changing color on the top of the hair"): the per-colour maps move France's
		// black and dark greys (the keeper's kit), and his hair, its outline and his eyes are as dark; the atlas's head mask
		// (Tools/coupe/kit_parts.py, <role>_head.png: hair, face and the outline round them) keeps the head as drawn
		static TMap<FString, TArray<uint8>> Heads;
		TArray<uint8>* Head = Heads.Find(Role);
		if (!Head)
		{
			Head = &Heads.Add(Role); TArray<uint8> Raw; int32 HW = 0, HH = 0;
			if (PF::LoadPngRaw(FString::Printf(TEXT("GameData/Sprites/W98A/%s_head.png"), *Role), Raw, HW, HH)) { Head->SetNumUninitialized(HW * HH); for (int32 i = 0; i < HW * HH; ++i) (*Head)[i] = Raw[i * 4 + 2]; }
			else UE_LOG(LogPF, Warning, TEXT("PF takes: no head mask GameData/Sprites/W98A/%s_head.png, the per-colour kit maps may touch the hair"), *Role);
		}
		const uint8* Keep = Head->Num() * 4 == Px.Num() ? Head->GetData() : nullptr;
		const TSharedPtr<FJsonObject>* NJ; const TSharedPtr<FJsonObject>* MJ;
		if (!KM->TryGetObjectField(Nation, NJ) || !(*NJ)->TryGetObjectField(Kind == TEXT("keeper") ? TEXT("keeper") : Kind == TEXT("away") ? TEXT("away") : TEXT("player"), MJ)) return;
		TArray<TPair<FColor, FColor>> Map;
		for (const auto& KV : (*MJ)->Values) Map.Add({ HexC(FString(*KV.Key)), HexC(KV.Value->AsString()) });
		// an edited kit: each colour's part of the shipped kit, moved to the edited part's colour at the same brightness
		if (Kind != TEXT("keeper") && PFEdit::KitEdited(Nation, Kind == TEXT("away")))
		{
			static TMap<FString, FPFKitSet> Shipped;
			if (!Shipped.Num()) if (TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/Nations/nations.json")))
				for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("items")))
				{
					FPFClub N; N.Id = V->AsObject()->GetStringField(TEXT("id")); const TSharedPtr<FJsonObject>& K = V->AsObject()->GetObjectField(TEXT("kits"));
					auto Kit = [&K](const TCHAR* Nm, FPFKit& O) { const TSharedPtr<FJsonObject>& X = K->GetObjectField(Nm); PFWorld::ParseHex(X->GetStringField(TEXT("shirt")), O.Shirt); PFWorld::ParseHex(X->GetStringField(TEXT("trim")), O.Trim); PFWorld::ParseHex(X->GetStringField(TEXT("shorts")), O.Shorts); PFWorld::ParseHex(X->GetStringField(TEXT("socks")), O.Socks); };
					FPFKitSet S; Kit(TEXT("home"), S.Home); Kit(TEXT("away"), S.Away); Shipped.Add(N.Id, S);
				}
			const FPFKitSet* S0 = Shipped.Find(Nation); const FPFClub* Nw = PFWorld::FindNation(Nation);
			if (S0 && Nw)
			{
				const FPFKit& A = Kind == TEXT("away") ? S0->Away : S0->Home; const FPFKit& B = Kind == TEXT("away") ? Nw->Kits.Away : Nw->Kits.Home;
				const FLinearColor Fa[4] = { A.Shirt, A.Trim, A.Shorts, A.Socks }, Fb[4] = { B.Shirt, B.Trim, B.Shorts, B.Socks };
				for (TPair<FColor, FColor>& M : Map)
				{
					const FLinearColor C(M.Value.R / 255.f, M.Value.G / 255.f, M.Value.B / 255.f);
					int32 Bi = 0; float Bd = 1e9f;
					for (int32 i = 0; i < 4; ++i) { const float D = FMath::Abs(C.R - Fa[i].R) + FMath::Abs(C.G - Fa[i].G) + FMath::Abs(C.B - Fa[i].B); if (D < Bd) { Bd = D; Bi = i; } }
					const float La = FMath::Max(0.05f, Fa[Bi].GetLuminance()), K = FMath::Clamp(C.GetLuminance() / La, 0.3f, 1.4f);
					const FLinearColor O = Fb[Bi] * K;
					M.Value = FColor(uint8(FMath::Clamp(O.R, 0.f, 1.f) * 255.f), uint8(FMath::Clamp(O.G, 0.f, 1.f) * 255.f), uint8(FMath::Clamp(O.B, 0.f, 1.f) * 255.f));
				}
			}
		}
		TMap<uint32, uint32> Cache; Cache.Reserve(8192);
		for (int64 i = 0; i < Px.Num(); i += 4)
		{
			if (Px[i + 3] == 0 || (Keep && Keep[i / 4])) continue;
			const uint32 K = (uint32(Px[i + 2]) << 16) | (uint32(Px[i + 1]) << 8) | Px[i];
			if (const uint32* Hit = Cache.Find(K)) { Px[i + 2] = uint8(*Hit >> 16); Px[i + 1] = uint8(*Hit >> 8); Px[i] = uint8(*Hit); continue; }
			int32 R = Px[i + 2], G = Px[i + 1], B = Px[i];
			if (!Skin(R, G, B))
			{
				int32 Bd = 41; const TPair<FColor, FColor>* Bm = nullptr;
				for (const TPair<FColor, FColor>& M : Map) { const int32 D = FMath::Abs(R - M.Key.R) + FMath::Abs(G - M.Key.G) + FMath::Abs(B - M.Key.B); if (D < Bd) { Bd = D; Bm = &M; } }
				if (Bm) { R = FMath::Clamp(R + Bm->Value.R - Bm->Key.R, 0, 255); G = FMath::Clamp(G + Bm->Value.G - Bm->Key.G, 0, 255); B = FMath::Clamp(B + Bm->Value.B - Bm->Key.B, 0, 255); }
			}
			const uint32 V = (uint32(R) << 16) | (uint32(G) << 8) | uint32(B); Cache.Add(K, V);
			Px[i + 2] = uint8(R); Px[i + 1] = uint8(G); Px[i] = uint8(B);
		}
	}
}

const TCHAR* FPFSpriteSet::DirName(EPFDir D)
{
	// slot k is k*15 degrees clockwise from south; the 45-degree slots keep PixelLab's 8 names, the 30-degree ones are aNNN
	static const TCHAR* N[24] = { TEXT("south"), TEXT("a015"), TEXT("a030"), TEXT("south-east"), TEXT("a060"), TEXT("a075"), TEXT("east"), TEXT("a105"),
		TEXT("a120"), TEXT("north-east"), TEXT("a150"), TEXT("a165"), TEXT("north"), TEXT("a195"), TEXT("a210"), TEXT("north-west"), TEXT("a240"),
		TEXT("a255"), TEXT("west"), TEXT("a285"), TEXT("a300"), TEXT("south-west"), TEXT("a330"), TEXT("a345") };
	return N[((int32(D) % 24) + 24) % 24];
}

int32 FPFSpriteSet::SlotOf(const FString& Name)
{
	for (int32 k = 0; k < 24; ++k) if (Name == DirName(EPFDir(k))) return k;
	return -1;
}

namespace PFGkHold { void Role(FString& Role, TMap<FName, FVector2D>& Hands, TMap<FName, bool>& Behind, const FString& Nation); }

// v0.26 names26: "run" and 3 is "run_f03". It was put together from text and looked up in the table of names every time, for nearly every man in every
// picture and every step; now each is made once and read from a list
FName FPFSpriteSet::AnimFrame(FName Anim, int32 I)
{
	static const bool bOn = PF::Ship(TEXT("names26"));
	auto Make = [&](int32 k) { return FName(*FString::Printf(TEXT("%s_f%02d"), *Anim.ToString(), k)); };
	if (!bOn || I < 0 || I > 255 || !IsInGameThread()) return Make(I);
	static TMap<FName, TArray<FName>> All; TArray<FName>& L = All.FindOrAdd(Anim);
	while (L.Num() <= I) L.Add(Make(L.Num()));
	return L[I];
}

bool FPFSpriteSet::Load(const FString& InId)
{
	Id = InId;
	// v0.14.1: a nation's match figure plays the owner's approved takes (W98A), recoloured to its kit; -pfstill keeps the
	// v0.12 still pose
	FString JsonRel = FString::Printf(TEXT("GameData/Sprites/%s.json"), *Id), TakeNation, TakeKind, TakeRole;
	if (InId.StartsWith(TEXT("W98/")) && !FParse::Param(FCommandLine::Get(), TEXT("pfstill")) && InId.Mid(4).Split(TEXT("_"), &TakeNation, &TakeKind, ESearchCase::IgnoreCase, ESearchDir::FromEnd))
	{
		TakeRole = TakeKind == TEXT("keeper") ? TEXT("keeper") : TakeKind == TEXT("keeperback") ? TEXT("keeper_back") : TEXT("player");
		if (TakeRole != TEXT("player")) PFGkHold::Role(TakeRole, Hands, HandsBehind, TakeNation);   // v0.17 -pfgkhold candidate (PFGkHold.cpp); nothing without it
		if (TakeRole != TEXT("player")) PFGkDive2::Role(TakeRole);   // v0.17 -pfgkdive2: after gkhold, so keeper_gkhold_<v> becomes keeper_gkhold_<v>_gkdive2 (nothing without it)
		const FString Rel = FString::Printf(TEXT("GameData/Sprites/W98A/%s.json"), *TakeRole);
		if (TakeKind == TEXT("keeperback")) TakeKind = TEXT("keeper");   // v0.15: the keeper drawn from behind wears the keeper kit map
		if (FPaths::FileExists(PF::DataPath(Rel))) JsonRel = Rel; else TakeNation.Empty();
	}
	else TakeNation.Empty();
	if (!TakeNation.IsEmpty() && TakeRole != TEXT("player") && PFGkMoves::Role(TakeRole, Hands)) JsonRel = FString::Printf(TEXT("GameData/Sprites/W98A/%s.json"), *TakeRole);   // v0.17 -pfgkmoves (PFGkMoves.cpp), after gkhold / gkdive2; nothing without it
	if (!TakeNation.IsEmpty() && PFAnim18::Role(TakeRole, Hands)) JsonRel = FString::Printf(TEXT("GameData/Sprites/W98A/%s.json"), *TakeRole);   // v0.18 anim-new candidates (PFAnim18.cpp), after the rest; nothing without a switch
	// a nation's recoloured set is kept for the next match (the last six; each is a 128 MB atlas): a match reuses it
	static TMap<FString, FPFSpriteSet> Made; static TArray<FString> MadeOrder;
	if (!TakeNation.IsEmpty()) if (const FPFSpriteSet* Hit = Made.Find(InId)) { *this = *Hit; MadeOrder.Remove(InId); MadeOrder.Add(InId); return true; }
	static TMap<FString, TSharedPtr<FJsonObject>> JsonCache;   // the takes' manifests are big: read once
	TSharedPtr<FJsonObject> J = TakeNation.IsEmpty() ? PF::LoadJson(JsonRel) : nullptr;
	if (!TakeNation.IsEmpty()) { if (TSharedPtr<FJsonObject>* Hit = JsonCache.Find(JsonRel)) J = *Hit; else { J = PF::LoadJson(JsonRel); JsonCache.Add(JsonRel, J); } }
	if (!J.IsValid()) return false;
	Kind = J->GetStringField(TEXT("kind"));
	Cell = J->GetIntegerField(TEXT("cell"));
	bKitKeyed = J->GetBoolField(TEXT("kit_keyed"));
	const TArray<TSharedPtr<FJsonValue>>& Pv = J->GetArrayField(TEXT("pivot"));
	Pivot = FVector2D(Pv[0]->AsNumber(), Pv[1]->AsNumber());
	const TArray<TSharedPtr<FJsonValue>>& Sz = J->GetArrayField(TEXT("size"));
	AtlasPx = FVector2D(Sz[0]->AsNumber(), Sz[1]->AsNumber());
	// kit-keyed atlases must keep raw 8-bit codes, so they load as linear textures; the material decodes sRGB itself
	TArray<uint8> Px; int32 PxW = 0, PxH = 0;
	TArray<uint8> OrigPx; int32 OrigW = 0, OrigH = 0;   // v0.17 heads_keepers: the drawn-head overlay (PFHeads::BuildOrig)
	if (!TakeNation.IsEmpty())
	{
		// the France atlas decoded once, then this nation's copy recoloured
		struct FRaw { TArray<uint8> Px; int32 W = 0, H = 0; };
		static TMap<FString, FRaw> RawCache;
		FRaw* R = RawCache.Find(JsonRel);
		if (!R) { FRaw N; if (!PF::LoadPngRaw(J->GetStringField(TEXT("atlas")), N.Px, N.W, N.H)) return false; PFNum23::PatchAtlas(TakeRole, N.Px, N.W, N.H); R = &RawCache.Add(JsonRel, MoveTemp(N)); }
		Px = R->Px; PxW = R->W; PxH = R->H;
		const double T0 = FPlatformTime::Seconds();
		RecolourTakes(Px, TakeNation, TakeKind, TakeRole);
		if (PFHeads::On())
		{
			// v0.17 heads_keepers (H12): the drawn heads as they are, for the men who keep theirs, before the erase
			if (PFHeads::BuildOrig(TakeRole, J, Px, PxW, PxH, OrigPx, OrigW, OrigH)) UE_LOG(LogPF, Log, TEXT("PF heads: %s drawn-head overlay %d x %d"), *TakeRole, OrigW, OrigH);
			PFHeads::ApplyOps(TakeRole, Px, PxW, PxH);   // v0.17 heads (-pfheads only): the drawn heads erased
		}
		UE_LOG(LogPF, Log, TEXT("PF takes %s %s: recoloured in %.2f s"), *TakeNation, *TakeKind, FPlatformTime::Seconds() - T0);
	}
	else if (!PF::LoadPngRaw(J->GetStringField(TEXT("atlas")), Px, PxW, PxH)) return false;
	if (InId.StartsWith(TEXT("W98/")) && TakeNation.IsEmpty()) { FString Nt, Kd; if (InId.Mid(4).Split(TEXT("_"), &Nt, &Kd, ESearchCase::IgnoreCase, ESearchDir::FromEnd)) PFWorld::RecolourFigure(Px, PxW, PxH, Nt, Kd); }   // v0.13: an edited kit
	double Tx = 1.; if (J->TryGetNumberField(TEXT("texels"), Tx)) Texels = FMath::Max(0.25f, float(Tx));
	J->TryGetBoolField(TEXT("static"), bStatic);
	J->TryGetBoolField(TEXT("takes"), bTakes); J->TryGetBoolField(TEXT("rects"), bRects);
	Atlas = PF::MakeTexture(Px, PxW, PxH, !bKitKeyed, Texels > 1.01f, Texels > 1.01f);
	if (!Atlas) return false;
	if (!TakeNation.IsEmpty() && PFLooks::On()) Looks = PFLooks::LookTexture(TakeRole, Px, PxW, PxH, Texels > 1.01f);   // v0.17 looks (-pflooks only)
	if (OrigPx.Num()) { HeadOrig = PF::MakeTexture(OrigPx, OrigW, OrigH, !bKitKeyed, Texels > 1.01f, Texels > 1.01f); if (PFLooks::On()) HeadOrigLook = PFHeads::OrigLook(TakeRole); }
	const TSharedPtr<FJsonObject>& F = J->GetObjectField(TEXT("frames"));
	for (const auto& KV : F->Values)
	{
		const FString Key = *KV.Key;
		const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
		FPFFrame Fr;
		if (bRects && A.Num() >= 7)
		{
			// v0.14.1: [x, y, flip, w, h, offset x, offset y] in atlas pixels
			const double X = A[0]->AsNumber(), Y = A[1]->AsNumber(), Wd = A[3]->AsNumber(), Hd = A[4]->AsNumber();
			Fr.UV0 = FVector2D(X / AtlasPx.X, Y / AtlasPx.Y); Fr.UV1 = FVector2D((X + Wd) / AtlasPx.X, (Y + Hd) / AtlasPx.Y);
			Fr.bFlip = A[2]->AsNumber() > 0.5; Fr.bValid = true; Fr.bRect = true; Fr.Px = FVector2D(Wd, Hd); Fr.Off = FVector2D(A[5]->AsNumber(), A[6]->AsNumber());
			Frames.Add(FName(*KV.Key), Fr);
			FString Dir, Pose; if (FString(*KV.Key).Split(TEXT("/"), &Dir, &Pose)) Poses.Add(FName(*Pose));
			continue;
		}
		const double X = A[0]->AsNumber() * Cell, Y = A[1]->AsNumber() * Cell;
		Fr.UV0 = FVector2D(X / AtlasPx.X, Y / AtlasPx.Y);
		Fr.UV1 = FVector2D((X + Cell) / AtlasPx.X, (Y + Cell) / AtlasPx.Y);
		Fr.bFlip = A.Num() > 2 && A[2]->AsNumber() > 0.5;
		Fr.bValid = true;
		// v0.10.3 (play test S08: "the referee floats 15-20 px above his shadow"): a locomotion frame's lowest opaque row is
		// put on the pivot. Walks, jogs and stands fully (officials' runs too); a player's run, sprint or dribble keeps up to
		// 2 px of its bounce.
		{
			FString D0, Ps;
			Key.Split(TEXT("/"), &D0, &Ps);
			const bool bOfficial = Kind == TEXT("official") || Kind == TEXT("coach");
			const bool bWalk = Ps.StartsWith(TEXT("walk")) || Ps.StartsWith(TEXT("idle")) || Ps.StartsWith(TEXT("jog"));
			const bool bRun = Ps.StartsWith(TEXT("run")) || Ps.StartsWith(TEXT("sprint")) || Ps.StartsWith(TEXT("dribble")) || Ps.StartsWith(TEXT("jockey"));
			if (bWalk || bRun)
			{
				const int32 X0 = int32(X), Y0 = int32(Y);
				int32 Bottom = -1;
				for (int32 yy = Cell - 1; yy >= 0 && Bottom < 0; --yy)
				{
					const int32 Row = Y0 + yy;
					if (Row < 0 || Row >= PxH) continue;
					for (int32 xx = 0; xx < Cell; ++xx)
					{
						const int32 Col = X0 + xx;
						if (Col >= 0 && Col < PxW && Px[(int64(Row) * PxW + Col) * 4 + 3] > 96) { Bottom = yy; break; }
					}
				}
				if (Bottom >= 0 && !bStatic)
				{
					const int32 Up = int32(Pivot.Y) - Bottom;   // > 0: the feet are above the pivot
					const int32 Keep = (bRun && !bOfficial) ? 2 : 0;
					Fr.Lift = int8(FMath::Clamp(Up - Keep, 0, 24));
				}
			}
		}
		Frames.Add(FName(*Key), Fr);
		FString Dir, Pose;
		if (Key.Split(TEXT("/"), &Dir, &Pose)) Poses.Add(FName(*Pose));
	}
	if (!TakeNation.IsEmpty() && PFHeads::On()) PFHeads::ReadAnchors(TakeRole, Frames, &HeadScale);   // v0.17 heads (-pfheads only)
	if (!TakeNation.IsEmpty()) PFNum23::Bind(*this, TakeRole, TakeNation, TakeKind);   // v0.22.1 number23
	if (Kind == TEXT("official")) { Raw = MoveTemp(Px); RawW = PxW; RawH = PxH; }
	// v0.8: hand anchors (Tools/pipeline/hand_anchors.py), so a held ball is drawn in the gloves
	// v0.9.4: officials and managers never hold the ball and have no anchors: only look when the file is there (no log warning)
	const FString HandsRel = FString::Printf(TEXT("GameData/Sprites/%s_hands.json"), *Id);
	if (TSharedPtr<FJsonObject> HJ = FPaths::FileExists(PF::DataPath(HandsRel)) ? PF::LoadJson(HandsRel) : nullptr)
		for (const auto& KV : HJ->Values)
		{
			const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
			if (A.Num() >= 2) Hands.Add(FName(*KV.Key), FVector2D(A[0]->AsNumber(), A[1]->AsNumber()));
		}
	if (!TakeNation.IsEmpty() && TakeRole != TEXT("player")) PFGkCatch::Load(TakeRole, Gloves, GloveBlobs);   // v0.18 match-keepers: his drawn gloves
	// v0.9.9: approved animations
	if (J->HasField(TEXT("anims")))
		for (const auto& KV : J->GetObjectField(TEXT("anims"))->Values)
		{
			const TSharedPtr<FJsonObject>& O = KV.Value->AsObject();
			FPFAnim A; A.N = O->GetIntegerField(TEXT("n")); A.Dt = O->GetNumberField(TEXT("dt")); A.bLoop = O->GetBoolField(TEXT("loop")); A.Ev = O->GetIntegerField(TEXT("ev"));
			// v0.10.1: per-direction contact frames and the directions the take may be drawn in
			const TSharedPtr<FJsonObject>* ED;
			if (O->TryGetObjectField(TEXT("ev_dir"), ED))
			{
				bLegacy = false;
				for (const auto& E : (*ED)->Values) { const int32 Sl = SlotOf(FString(*E.Key)); if (Sl >= 0) A.EvDir.Add(Sl, int32(E.Value->AsNumber())); }
			}
			const TArray<TSharedPtr<FJsonValue>>* OK;
			if (O->TryGetArrayField(TEXT("dirs_ok"), OK))
				for (const TSharedPtr<FJsonValue>& V : *OK) { const int32 Sl = SlotOf(V->AsString()); if (Sl >= 0) A.OkSlots.Add(Sl); }
			const TArray<TSharedPtr<FJsonValue>>* Gr;
			if (O->TryGetArrayField(TEXT("ground"), Gr) && Gr->Num() >= 3) for (int32 g = 0; g < 3; ++g) A.Ground[g] = FMath::Clamp(int32((*Gr)[g]->AsNumber()), 0, FMath::Max(0, A.N - 1));
			{
				// v0.16: "gk_dramatic_right_back_06_flip" -> "gk_dramatic" (the keeper's dives are picked by the move drawn)
				FString Src;
				if (O->TryGetStringField(TEXT("src"), Src))
				{
					A.Src = FName(*Src);
					TArray<FString> Parts; Src.ParseIntoArray(Parts, TEXT("_"));
					FString C;
					for (const FString& Pt : Parts) { if (Pt == TEXT("left") || Pt == TEXT("right") || Pt == TEXT("back") || Pt == TEXT("flip") || Pt.IsNumeric()) continue; C += (C.IsEmpty() ? TEXT("") : TEXT("_")) + Pt; }
					A.Cat = FName(*C);
				}
			}
			const TSharedPtr<FJsonObject>* O22;
			if (O->TryGetObjectField(TEXT("d22"), O22)) { for (const TSharedPtr<FJsonValue>& V : (*O22)->GetArrayField(TEXT("sx"))) A.Sx.Add(FMath::Abs(float(V->AsNumber()))); A.Off22 = (*O22)->GetIntegerField(TEXT("off"));
				const TSharedPtr<FJsonObject>* M22 = nullptr; if ((*O22)->TryGetObjectField(TEXT("meet"), M22)) for (const auto& MV : (*M22)->Values) { const TArray<TSharedPtr<FJsonValue>>& Xy = MV.Value->AsArray(); A.Meet22.Add(FName(*MV.Key), FVector2D(Xy[0]->AsNumber(), Xy[1]->AsNumber())); } }
			if (A.N > 0) Anims.Add(FName(*KV.Key), A);
		}
	// v0.17 -pfgkdive2: each dive's ground path (FPFAnim::D2Path)
	if (J->HasField(TEXT("gkdive2_path")))
		for (const auto& KV : J->GetObjectField(TEXT("gkdive2_path"))->Values)
		{
			FPFAnim* A = Anims.Find(FName(*KV.Key));
			const TSharedPtr<FJsonObject> O = KV.Value->AsObject();
			if (!A || !O) continue;
			const TArray<TSharedPtr<FJsonValue>>* Pa; const TArray<TSharedPtr<FJsonValue>>* Ex;
			if (O->TryGetArrayField(TEXT("a"), Pa))
				for (const TSharedPtr<FJsonValue>& V : *Pa) { const TArray<TSharedPtr<FJsonValue>>& Q = V->AsArray(); if (Q.Num() >= 2) A->D2Path.Add(FVector2D(Q[0]->AsNumber(), Q[1]->AsNumber())); }
			if (O->TryGetArrayField(TEXT("ext"), Ex) && Ex->Num() >= 4)
				for (int32 k = 0; k < 4; ++k) { const TArray<TSharedPtr<FJsonValue>>& Q = (*Ex)[k]->AsArray(); if (Q.Num() >= 2) A->D2Ext[k] = FVector2D(Q[0]->AsNumber(), Q[1]->AsNumber()); }
			const TArray<TSharedPtr<FJsonValue>>* Mr;
			if (O->TryGetArrayField(TEXT("meet_r"), Mr) && Mr->Num() >= 2) A->D2MeetR = FVector2D((*Mr)[0]->AsNumber(), (*Mr)[1]->AsNumber());
		}
	// v0.17 -pfgkdive2: where the stance and take-off frames stand ([bottom, centre x, centre y, standing, foot x ...])
	if (J->HasField(TEXT("gkdive2_feet")))
		for (const auto& KV : J->GetObjectField(TEXT("gkdive2_feet"))->Values)
		{
			const TArray<TSharedPtr<FJsonValue>>& Q = KV.Value->AsArray();
			if (Q.Num() < 4) continue;
			FFeet& Ft = D2Feet.Add(FName(*KV.Key));
			Ft.Bottom = Q[0]->AsNumber(); Ft.Cen = FVector2D(Q[1]->AsNumber(), Q[2]->AsNumber()); Ft.bStand = Q[3]->AsNumber() > 0.5;
			for (int32 i = 4; i < Q.Num(); ++i) Ft.Cx.Add(Q[i]->AsNumber());
		}
	for (const auto& KV : Anims)
	{
		// "header_02" with no plain "header": a take of the action "header"
		FString K = KV.Key.ToString(), Base, Num;
		if (K.Split(TEXT("_"), &Base, &Num, ESearchCase::IgnoreCase, ESearchDir::FromEnd) && Num.Len() == 2 && Num.IsNumeric() && (Id == TEXT("P01") || Id == TEXT("PK1") || bTakes || !Anims.Contains(FName(*Base))))
			AnimTakes.FindOrAdd(FName(*Base)).Add(KV.Key);
	}
	for (auto& KV : AnimTakes) KV.Value.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	// v0.19.5 (the jitter check of all takes): a runner's whole figure went 14-16 texels up and down in one stride (a man is 90
	// high), most of it between two frames; 45% of that is taken out, so his head runs level. A low dive no longer starts
	// with a hop: the push-off frame stands on the ground.
	static const bool bLevel = PF::Ship(TEXT("level195"));
	if (bRects && bLevel)
		for (const auto& An : Anims)
		{
			const FString Nm = An.Key.ToString(); const bool bRun = Nm.StartsWith(TEXT("run")) || Nm.StartsWith(TEXT("sprint")) || Nm.StartsWith(TEXT("jog")), bLow = Nm.StartsWith(TEXT("gk_dive_low"));
			if ((!bRun && !bLow) || An.Value.Off22 >= 0) continue;
			for (int32 Sl = 0; Sl < 24; ++Sl) for (const TCHAR* Sfx : { TEXT(""), TEXT("_dl"), TEXT("_dr") })
			{
				if (bRun && *Sfx) continue;
				TArray<FPFFrame*> L; float Sum = 0.f;
				for (int32 i = 0; i < An.Value.N; ++i) if (FPFFrame* Q = Frames.Find(FName(*FString::Printf(TEXT("%s/%s_f%02d%s"), DirName(EPFDir(Sl)), *Nm, i, Sfx)))) { L.Add(Q); Sum += Q->Off.Y + (Q->HeadDir >= 0 ? Q->HeadP.Y : 0.f); }
				if (L.Num() < 4) continue;
				if (bRun) { const float Mean = Sum / L.Num(); for (FPFFrame* Q : L) Q->Off.Y -= FMath::RoundToFloat(0.45f * (Q->Off.Y + (Q->HeadDir >= 0 ? Q->HeadP.Y : 0.f) - Mean)); }
				else for (int32 i = 1; i < L.Num() - 1; ++i) { const float B = L[i]->Off.Y + L[i]->Px.Y; if (B < 3.f) L[i]->Off.Y += FMath::Min(8.f, FMath::RoundToFloat(3.f - B)); }
			}
		}
	// v0.9.8: resolve every pose's 24 slots to the nearest direction drawn (8- or 12-direction art, or a mix)
	TMap<FName, TArray<int32>> Have;
	TSet<int32> AllSlots;
	for (const auto& KV : Frames)
	{
		FString Dir, Pose;
		if (!KV.Key.ToString().Split(TEXT("/"), &Dir, &Pose)) continue;
		const int32 Sl = SlotOf(Dir);
		if (Sl >= 0) { Have.FindOrAdd(FName(*Pose)).AddUnique(Sl); AllSlots.Add(Sl); }
	}
	DirStep = (AllSlots.Contains(2) || AllSlots.Contains(4) || AllSlots.Contains(8) || AllSlots.Contains(10)) ? 30.f : 45.f;
	// v0.10.1: an approved take's frames resolve only over the directions it may be drawn in (dirs_ok), if any of them is drawn
	for (auto& KV : Have)
	{
		FString PS = KV.Key.ToString(), An, Fn;
		if (!PS.Split(TEXT("_f"), &An, &Fn, ESearchCase::CaseSensitive, ESearchDir::FromEnd) || !Fn.IsNumeric()) continue;
		const FPFAnim* A = Anims.Find(FName(*An));
		if (!A || !A->OkSlots.Num()) continue;
		TArray<int32> Ok = KV.Value.FilterByPredicate([A](int32 Sl) { return A->OkSlots.Contains(Sl); });
		if (Ok.Num()) KV.Value = Ok;
	}
	for (const auto& KV : Have)
	{
		TArray<FName>& R = Resolved.Add(KV.Key); TArray<uint8>& RS = ResolvedSlot.Add(KV.Key);
		R.SetNum(24); RS.SetNum(24);
		for (int32 k = 0; k < 24; ++k)
		{
			int32 Best = KV.Value[0], BestD = 99;
			for (int32 Sl : KV.Value) { const int32 Dd = FMath::Min((Sl - k + 24) % 24, (k - Sl + 24) % 24); if (Dd < BestD || (Dd == BestD && Sl > Best)) { BestD = Dd; Best = Sl; } }
			R[k] = FName(*FString::Printf(TEXT("%s/%s"), DirName(EPFDir(Best)), *KV.Key.ToString())); RS[k] = uint8(Best);
		}
	}
	// v0.10.1: per slot, the contact frame of the direction drawn and how far off it is
	for (auto& KV : Anims)
	{
		FPFAnim& A = KV.Value;
		A.EvAt.Init(A.Ev, 24); A.OffAt.Init(0, 24);
		const TArray<uint8>* RS = ResolvedSlot.Find(AnimFrame(KV.Key, 0));
		if (!RS) continue;
		for (int32 k = 0; k < 24; ++k)
		{
			const int32 Sl = (*RS)[k];
			if (const int32* E = A.EvDir.Find(Sl)) A.EvAt[k] = FMath::Clamp(*E, 0, A.N - 1);
			A.OffAt[k] = 15 * FMath::Min((Sl - k + 24) % 24, (k - Sl + 24) % 24);
		}
	}
	PFAnimPicks::Apply(*this);   // v0.17: the owner's picks (GameData/Sprites/W98A/picks.json): marked-NO takes leave the pools
	UE_LOG(LogPF, Log, TEXT("PF sprite set %s: %d frames, %d poses, %d hand anchors, %d-direction art, %d approved animations"), *Id, Frames.Num(), Poses.Num(), Hands.Num(), DirStep < 40.f ? 12 : 8, Anims.Num());
	if (!TakeNation.IsEmpty() && Atlas)
	{
		Atlas->AddToRoot(); if (HeadOrig) HeadOrig->AddToRoot(); Made.Add(InId, *this); MadeOrder.Add(InId);
		while (MadeOrder.Num() > 6) { if (FPFSpriteSet* Old = Made.Find(MadeOrder[0])) { if (Old->Atlas) Old->Atlas->RemoveFromRoot(); if (Old->HeadOrig) Old->HeadOrig->RemoveFromRoot(); Made.Remove(MadeOrder[0]); } MadeOrder.RemoveAt(0); }
	}
	return true;
}

bool FPFSpriteSet::D2Handover(FName From, FName To, FVector2D& OutTex) const
{
	const FFeet* A = D2Feet.Find(From); const FFeet* B = D2Feet.Find(To);
	if (!A || !B) return false;
	if (A->bStand && B->bStand && A->Cx.Num() && B->Cx.Num())
	{
		float Best = 1e9f;
		for (float Xa : A->Cx) for (float Xb : B->Cx)
		{
			const FVector2D D(Xb - Xa, B->Bottom - A->Bottom);
			if (D.Size() < Best) { Best = D.Size(); OutTex = D; }
		}
		return true;
	}
	OutTex = B->Cen - A->Cen;
	return true;
}

const FPFFrame& FPFSpriteSet::Get(EPFDir Dir, FName Pose, uint8* OutSlot) const
{
	static FPFFrame None;
	const int32 D = ((int32(Dir) % 24) + 24) % 24;
	for (FName P : { Pose, FName(TEXT("idle")) })
		if (const TArray<FName>* R = Resolved.Find(P))
			if (const FPFFrame* F = Frames.Find((*R)[D])) { if (OutSlot) *OutSlot = ResolvedSlot[P][D]; return *F; }
	return None;
}

const FPFAnim* FPFSpriteSet::FindAnim(FName Action, int32 Seed, FName* OutName) const
{
	// v0.11.1: several approved takes of an action win over its plain name (P01 keeps "shot" for the code that asks for it
	// by name, and "shot_00".."shot_05" for variety)
	if (const TArray<FName>* T = AnimTakes.Find(Action))
		if (T->Num())
		{
			const FName N = (*T)[((Seed % T->Num()) + T->Num()) % T->Num()];
			if (OutName) *OutName = N;
			return Anims.Find(N);
		}
	if (const FPFAnim* A = Anims.Find(Action)) { if (OutName) *OutName = Action; return A; }
	return nullptr;
}

int32 FPFSpriteSet::EvFor(FName Anim, int32 Slot) const
{
	const FPFAnim* A = Anims.Find(Anim);
	if (!A) return -1;
	const int32 k = ((Slot % 24) + 24) % 24;
	return A->EvAt.IsValidIndex(k) ? A->EvAt[k] : A->Ev;
}

int32 FPFSpriteSet::DirOff(FName Anim, int32 Slot) const
{
	const FPFAnim* A = Anims.Find(Anim);
	if (!A) return 0;
	const int32 k = ((Slot % 24) + 24) % 24;
	return A->OffAt.IsValidIndex(k) ? A->OffAt[k] : 0;
}

const FVector2D* FPFSpriteSet::HandAt(EPFDir Dir, FName Pose) const
{
	const int32 D = ((int32(Dir) % 24) + 24) % 24;
	if (const TArray<FName>* R = Resolved.Find(Pose)) return Hands.Find((*R)[D]);
	return nullptr;
}

const FVector2D* FPFSpriteSet::GloveAt(EPFDir Dir, FName Pose) const
{
	if (Gloves.Num() == 0) return nullptr;
	const int32 D = ((int32(Dir) % 24) + 24) % 24;
	if (const TArray<FName>* R = Resolved.Find(Pose)) return Gloves.Find((*R)[D]);
	return nullptr;
}

const TArray<FVector3f>* FPFSpriteSet::GloveBlobsAt(EPFDir Dir, FName Pose) const
{
	if (GloveBlobs.Num() == 0) return nullptr;
	const int32 D = ((int32(Dir) % 24) + 24) % 24;
	if (const TArray<FName>* R = Resolved.Find(Pose)) return GloveBlobs.Find((*R)[D]);
	return nullptr;
}

const bool* FPFSpriteSet::HandBehindAt(EPFDir Dir, FName Pose) const
{
	if (HandsBehind.Num() == 0) return nullptr;
	const int32 D = ((int32(Dir) % 24) + 24) % 24;
	if (const TArray<FName>* R = Resolved.Find(Pose)) return HandsBehind.Find((*R)[D]);
	return nullptr;
}

FName FPFClip::At(float T, int32* OutIndex) const
{
	float Acc = 0;
	for (int32 i = 0; i < Poses.Num(); ++i)
	{
		Acc += Times[i];
		if (T < Acc || i == Poses.Num() - 1) { if (OutIndex) *OutIndex = i; return Poses[i]; }
	}
	if (OutIndex) *OutIndex = 0;
	return Poses.Num() ? Poses[0] : NAME_None;
}

namespace PFClips
{
	static TMap<FName, FPFClip> Make()
	{
		TMap<FName, FPFClip> M;
		auto Add = [&M](const TCHAR* Name, std::initializer_list<const TCHAR*> P, std::initializer_list<float> T, int32 Ev = -1)
		{
			FPFClip C;
			for (const TCHAR* S : P) C.Poses.Add(FName(S));
			for (float F : T) C.Times.Add(F);
			C.EventIndex = Ev;
			M.Add(FName(Name), C);
		};
		// timings in seconds at animation rate 1.0; the ball leaves on EventIndex
		// v0.9 arcade poses (Tools/pixellab/poses_base.py ARC_*): bodies without them draw the v0.8 pose instead
		// (FPFMatch::Draw, ArcFallback). Big back-swing, strike, a long-held high follow-through.
		Add(TEXT("shot"),     { TEXT("shot_a_plant"), TEXT("shot_a_back"), TEXT("shot_a_strike"), TEXT("shot_a_follow"), TEXT("idle") }, { 0.05f, 0.07f, 0.06f, 0.14f, 0.04f }, 2);   // v0.10: the lock ends 0.18 s after contact; the follow-through finishes drawing (PFPresent.cpp)
		// v0.9.8 goal kick after the run-up (ISS study: plant 0.08, strike 0.06, a long follow-through 0.25)
		Add(TEXT("goal_kick"), { TEXT("shot_a_plant"), TEXT("shot_a_back"), TEXT("shot_a_strike"), TEXT("shot_a_follow"), TEXT("idle") }, { 0.08f, 0.06f, 0.06f, 0.25f, 0.04f }, 2);
		Add(TEXT("pass"),     { TEXT("pass_back"), TEXT("pass_strike"), TEXT("idle") }, { 0.06f, 0.08f, 0.02f }, 1);   // v0.10: wind-up f03-f04 0.06, contact held, the rest at the take's pace (PFPresent.cpp)
		Add(TEXT("lob"),      { TEXT("shot_a_back"), TEXT("shot_a_strike"), TEXT("shot_a_follow") }, { 0.06f, 0.08f, 0.14f }, 1);
		Add(TEXT("volley"),   { TEXT("volley_strike"), TEXT("shot_follow") }, { 0.10f, 0.14f }, 0);
		Add(TEXT("header"),   { TEXT("header_stand"), TEXT("header"), TEXT("header_stand") }, { 0.10f, 0.18f, 0.10f }, 1);
		// ISS slide (docs/ISS_STUDY.md 5.3): drop 0.05 s, one held flat slide 0.33 s, hand down, crouch up: ~0.73 s
		Add(TEXT("slide"),    { TEXT("slide_go"), TEXT("slide_flat"), TEXT("slide_hand"), TEXT("slide_up"), TEXT("idle") }, { 0.06f, 0.38f, 0.14f, 0.18f, 0.03f }, 1);   // v0.9: the flat slide held a little longer than ISS so it reads
		Add(TEXT("block"),    { TEXT("tackle_lunge"), TEXT("tackle_lunge"), TEXT("idle") }, { 0.20f, 0.25f, 0.10f });   // v0.10.2: a defender in a shot's path (approved "block" takes)
		Add(TEXT("tackle"),   { TEXT("tackle_lunge"), TEXT("tackle_poke"), TEXT("idle") }, { 0.07f, 0.15f, 0.05f }, 0);
		Add(TEXT("fall"),     { TEXT("stumble"), TEXT("fall_ground"), TEXT("fall_ground"), TEXT("getup_kneel"), TEXT("idle") }, { 0.15f, 0.45f, 0.45f, 0.35f, 0.15f });   // v0.10: down 0.80 s, then up (fable section 4: fouled 1.3 s)
		Add(TEXT("celebrate"),{ TEXT("celebrate_arms_up"), TEXT("celebrate_fist"), TEXT("celebrate_arms_up"), TEXT("celebrate_point") }, { 0.4f, 0.4f, 0.4f, 0.8f });   // v0.8: the airplane frames failed the sprite audit (66 broken cells)
		Add(TEXT("knee_slide"),{ TEXT("celebrate_knee_slide"), TEXT("celebrate_arms_up") }, { 1.0f, 1.0f });
		Add(TEXT("chest"),    { TEXT("chest_control"), TEXT("idle") }, { 0.20f, 0.05f });
		Add(TEXT("throwin"),  { TEXT("throwin_back"), TEXT("throwin_release"), TEXT("idle") }, { 0.25f, 0.15f, 0.08f }, 1);
		Add(TEXT("dejected"), { TEXT("hands_on_head") }, { 2.0f });
		Add(TEXT("feint"),    { TEXT("turn_plant"), TEXT("dribble_touchR") }, { 0.12f, 0.12f });   // right-stick skill move
		// goalkeeper
		// v0.9.5 (ISS frame-by-frame): spring, one long-held stretch through the flight (low 0.29 s, high 0.45 s), down
		// flat about 0.4 s, then a kneel and up (ISS: back up 21-29 frames after landing)
		// v0.10 (owner: "if we miss and the goalie dives, make him stay down for like a second"): flight, 0.70 s down, a
		// 0.40 s get-up and a 0.15 s settle (a missed dive); a held or parried ball shortens it (FPFMatch::OnDiveTouch)
		Add(TEXT("gk_dive_low_R"), { TEXT("gk_ready"), TEXT("gk_push_R"), TEXT("gk_stretch_R"), TEXT("getup_kneel"), TEXT("gk_ready") }, { 0.03f, 0.06f, 0.95f, 0.35f, 0.15f }, 2);
		Add(TEXT("gk_dive_high_R"), { TEXT("gk_ready"), TEXT("gk_push_R"), TEXT("gk_stretch_R"), TEXT("getup_kneel"), TEXT("gk_ready") }, { 0.03f, 0.06f, 1.11f, 0.35f, 0.15f }, 2);
		Add(TEXT("gk_dive_low_L"), { TEXT("gk_ready"), TEXT("gk_push_L"), TEXT("gk_stretch_L"), TEXT("getup_kneel"), TEXT("gk_ready") }, { 0.03f, 0.06f, 0.95f, 0.35f, 0.15f }, 2);
		Add(TEXT("gk_dive_high_L"), { TEXT("gk_ready"), TEXT("gk_push_L"), TEXT("gk_stretch_L"), TEXT("getup_kneel"), TEXT("gk_ready") }, { 0.03f, 0.06f, 1.11f, 0.35f, 0.15f }, 2);
		// v0.9.5 (ISS: after a ground or chest catch he always goes down on the ball, 0.7-1.8 s): catch, kneel on it, up
		Add(TEXT("gk_catch"),  { TEXT("gk_catch_chest"), TEXT("getup_kneel"), TEXT("gk_hold_ball") }, { 0.18f, 0.38f, 0.2f });
		Add(TEXT("gk_catch_high"), { TEXT("gk_catch_high"), TEXT("gk_hold_ball") }, { 0.22f, 0.2f });
		// v0.11.4: drawn from the approved takes (PFPresent.cpp); the poses here are only a fallback
		Add(TEXT("gk_smother"), { TEXT("gk_catch_chest"), TEXT("getup_kneel"), TEXT("gk_hold_ball") }, { 0.18f, 0.38f, 0.2f });
		Add(TEXT("gk_tip"),    { TEXT("gk_catch_high") }, { 0.60f });
		Add(TEXT("gk_parry"),  { TEXT("gk_catch_chest") }, { 0.50f });
		Add(TEXT("gk_punch"),  { TEXT("gk_catch_high"), TEXT("idle") }, { 0.25f, 0.45f });
		Add(TEXT("header_dive"), { TEXT("header") }, { 0.95f });
		Add(TEXT("bicycle"),   { TEXT("volley_strike") }, { 1.05f });
		Add(TEXT("gk_pickup"), { TEXT("gk_scoop"), TEXT("gk_catch_chest"), TEXT("getup_kneel"), TEXT("gk_hold_ball") }, { 0.16f, 0.10f, 0.30f, 0.15f });   // gathers a ground ball into his arms
		if (PFGkMoves::Out22On())   // v0.21.4: a real wind-up and a follow through (thirteen drawings instead of three)
		{
			Add(TEXT("gk_punt"),   { TEXT("gk_hold_ball"), TEXT("gk_punt_drop"), TEXT("gk_punt_strike"), TEXT("idle") }, { 0.2f, 0.16f, 0.22f, 0.24f }, 2);
			Add(TEXT("gk_throw"),  { TEXT("gk_throw_back"), TEXT("gk_throw_release"), TEXT("idle") }, { 0.34f, 0.22f, 0.22f }, 1);
		}
		else
		{
			Add(TEXT("gk_punt"),   { TEXT("gk_hold_ball"), TEXT("gk_punt_drop"), TEXT("gk_punt_strike"), TEXT("idle") }, { 0.15f, 0.12f, 0.16f, 0.1f }, 2);
			Add(TEXT("gk_throw"),  { TEXT("gk_throw_back"), TEXT("gk_throw_release"), TEXT("idle") }, { 0.2f, 0.14f, 0.08f }, 1);
		}
		// officials
		Add(TEXT("ref_whistle"), { TEXT("ref_whistle") }, { 0.8f });
		Add(TEXT("ref_card"),    { TEXT("ref_point"), TEXT("ref_card"), TEXT("ref_card") }, { 0.3f, 0.8f, 0.8f });
		Add(TEXT("lino_flag"),   { TEXT("lino_flag_up") }, { 1.2f });
		return M;
	}

	const FPFClip& Get(FName Name)
	{
		static const TMap<FName, FPFClip> M = Make();
		static FPFClip Empty;
		const FPFClip* C = M.Find(Name);
		return C ? *C : Empty;
	}
}

void PFKitParts::Recolour(uint8* Px, const uint8* Parts, int32 Num, const FPFKit& K, bool bOnlyKit)
{
	auto C3 = [](const FLinearColor& L) { return FVector3f(FMath::Clamp(L.R, 0.f, 1.f) * 255.f, FMath::Clamp(L.G, 0.f, 1.f) * 255.f, FMath::Clamp(L.B, 0.f, 1.f) * 255.f); };
	auto Lum = [](const FVector3f& C) { return (0.299f * C.X + 0.587f * C.Y + 0.114f * C.Z) / 255.f; };
	FVector3f Col[6] = { FVector3f::ZeroVector, C3(K.Shirt), C3(K.Trim), C3(K.Shorts), C3(K.Socks), C3(K.Trim) };
	// a number the colour of its shirt would vanish: black or white instead, whichever shows
	if (FMath::Abs(Lum(Col[5]) - Lum(Col[1])) < 0.22f && FMath::Abs(Col[5].X - Col[1].X) + FMath::Abs(Col[5].Y - Col[1].Y) + FMath::Abs(Col[5].Z - Col[1].Z) < 160.f)
		Col[5] = Lum(Col[1]) > 0.5f ? FVector3f(24, 24, 28) : FVector3f(244, 244, 244);
	bool bLight[6]; for (int32 i = 0; i < 6; ++i) bLight[i] = Lum(Col[i]) > 0.59f;
	// v0.17: sources 3-5 are the keeper's yellow, black and grey (keeper_parts.png, -pfkits2 only); the outfield's are 0-2
	static const float Ref[6] = { 0.25f, 0.945f, 0.354f, 0.705f, 0.143f, 0.364f };
	for (int32 i = 0; i < Num; ++i)
	{
		uint8* P = &Px[i * 4]; const uint8 V = Parts[i]; const int32 Pt = V >> 4;
		if (Pt == 7) continue;   // the picker's model: a kit pixel of no family (the chest band's edge), kept as drawn
		if (!V || Pt < 1 || Pt > 5) { if (bOnlyKit) P[3] = 0; continue; }
		if (P[3] == 0) continue;
		const float L = (0.299f * P[2] + 0.587f * P[1] + 0.114f * P[0]) / 255.f;
		float Kf = L / Ref[FMath::Min(V & 15, 5)];
		Kf = bLight[Pt] ? FMath::Clamp(0.45f + 0.55f * Kf, 0.55f, 1.04f) : FMath::Clamp(Kf, 0.35f, 1.3f);
		const FVector3f& C = Col[Pt];
		P[2] = uint8(FMath::Clamp(C.X * Kf, 0.f, 255.f)); P[1] = uint8(FMath::Clamp(C.Y * Kf, 0.f, 255.f)); P[0] = uint8(FMath::Clamp(C.Z * Kf, 0.f, 255.f));
	}
}

void PFKitParts::RecolourStrip(uint8* Px, const uint8* Uv, int32 Num, const uint8* Strip)
{
	// the strip (Tools/coupe/kits2_designs.py): rows 0-31 torso (x = U / 4, y = V / 8), 32-39 sleeve (x = along / 4,
	// y = 32 + side / 32), 40-47 shorts, 48-55 socks (y = 40 or 48 + V / 32), pixel (0, 56) the number. The same
	// arithmetic as kits2.recolour2, which draws the approval board.
	static const float Ref[6] = { 0.25f, 0.945f, 0.354f, 0.705f, 0.143f, 0.364f };
	for (int32 i = 0; i < Num; ++i)
	{
		const uint8 B = Uv[i * 3 + 2]; const int32 G = B >> 4;
		if (G < 1 || G > 5) continue;
		uint8* P = &Px[int64(i) * 4];
		if (P[3] == 0) continue;
		const int32 U = Uv[i * 3], V = Uv[i * 3 + 1];
		int32 X = U >> 2, Y = 0;
		switch (G)
		{
		case 1: Y = V >> 3; break;
		case 2: Y = 32 + (V >> 5); break;
		case 3: Y = 40 + (V >> 5); break;
		case 4: Y = 48 + (V >> 5); break;
		default: X = 0; Y = 56; break;
		}
		const uint8* C = &Strip[(Y * 64 + X) * 4];
		const float Cr = C[2], Cg = C[1], Cb = C[0];
		const float L = (0.299f * P[2] + 0.587f * P[1] + 0.114f * P[0]) / 255.f;
		float Kf = L / Ref[FMath::Min(B & 15, 5)];
		Kf = (0.299f * Cr + 0.587f * Cg + 0.114f * Cb) / 255.f > 0.59f ? FMath::Clamp(0.45f + 0.55f * Kf, 0.55f, 1.04f) : FMath::Clamp(Kf, 0.35f, 1.3f);
		P[2] = uint8(FMath::Clamp(Cr * Kf, 0.f, 255.f)); P[1] = uint8(FMath::Clamp(Cg * Kf, 0.f, 255.f)); P[0] = uint8(FMath::Clamp(Cb * Kf, 0.f, 255.f));
	}
}

bool PFKitParts::KitModel(const FPFKit& K, TArray<uint8>& Out, int32& OutW, int32& OutH)
{
	static TArray<uint8> Img, Parts; static int32 W = 0, H = 0; static bool bTried = false;
	if (!bTried)
	{
		bTried = true; TArray<uint8> Raw; int32 Pw = 0, Ph = 0;
		if (PF::LoadPngRaw(TEXT("GameData/Sprites/W98A/kit_model.png"), Img, W, H) && PF::LoadPngRaw(TEXT("GameData/Sprites/W98A/kit_model_parts.png"), Raw, Pw, Ph) && Pw == W && Ph == H)
		{ Parts.SetNumUninitialized(W * H); for (int32 i = 0; i < W * H; ++i) Parts[i] = Raw[i * 4 + 2]; }
		else Img.Reset();
	}
	if (!Img.Num()) return false;
	Out = Img; OutW = W; OutH = H;
	Recolour(Out.GetData(), Parts.GetData(), W * H, K, true);
	return true;
}

bool PFKitParts::AwayKits23() { static const bool b = PF::Ship(TEXT("awaykits23")); return b; }

bool PFKitParts::LoadStrip(const FString& Nation, const FString& Kind, TArray<uint8>& S, FString* From)
{
	const TCHAR* Kit = Kind == TEXT("keeper") ? TEXT("keeper") : Kind == TEXT("away") ? TEXT("away") : TEXT("home");
	TArray<FString> Paths;
	// v0.22.1 (owner, 13 Dec 2026: "the away kits to add into the game for each of the nations"; -pfnoawaykits23): the away kits from his
	// 31 away sheets (Tools/kits3/away23_designs.py); Iran, which has none, keeps its own
	if (Kind == TEXT("away") && AwayKits23()) Paths.Add(FString::Printf(TEXT("GameData/Kits/away23/%s_away.png"), *Nation));
	if (Kits3() && Kind != TEXT("keeper")) Paths.Add(FString::Printf(TEXT("GameData/Kits/kits3/%s_%s.png"), *Nation, Kit));
	Paths.Add(FString::Printf(TEXT("GameData/Kits/%s_%s.png"), *Nation, Kit));
	for (const FString& P : Paths)
	{
		int32 SW = 0, SH = 0;
		if ((P.Contains(TEXT("/kits3/")) || P.Contains(TEXT("/away23/"))) && !FPaths::FileExists(PF::DataPath(P))) continue;   // only the redrawn nations have one
		if (PF::LoadPngRaw(P, S, SW, SH) && SW == 64 && SH == 64) { if (From) *From = P; return true; }
	}
	return false;
}

bool PFKitParts::KitModelStrip(const FString& Nation, const FString& Kind, TArray<uint8>& Out, int32& OutW, int32& OutH, bool bFrontOnly, bool bKitOnly)
{
	static TArray<uint8> Img, Uv; static int32 W = 0, H = 0, FrontW = 0; static bool bTried = false;
	if (!bTried)
	{
		bTried = true; TArray<uint8> Raw; int32 Uw = 0, Uh = 0;
		if (PF::LoadPngRaw(TEXT("GameData/Sprites/W98A/kit_model3.png"), Img, W, H) && PF::LoadPngRaw(TEXT("GameData/Sprites/W98A/kit_model3_uv.png"), Raw, Uw, Uh) && Uw == W && Uh == H)
		{
			Uv.SetNumUninitialized(W * H * 3);
			for (int32 i = 0; i < W * H; ++i) { Uv[i * 3] = Raw[i * 4 + 2]; Uv[i * 3 + 1] = Raw[i * 4 + 1]; Uv[i * 3 + 2] = Raw[i * 4]; }
			// the front figure is the left one: up to the first empty column after its first kit pixel
			bool bIn = false;
			for (int32 x = 0; x < W && !FrontW; ++x)
			{
				bool bAny = false; for (int32 y = 0; y < H && !bAny; ++y) bAny = Img[(y * W + x) * 4 + 3] > 0;
				if (bAny) bIn = true; else if (bIn) FrontW = x + 1;
			}
		}
		else { Img.Reset(); UE_LOG(LogPF, Warning, TEXT("PF kitcards: no GameData/Sprites/W98A/kit_model3.png / kit_model3_uv.png")); }
	}
	TArray<uint8> S;
	if (!Img.Num() || !LoadStrip(Nation, Kind, S)) return false;
	TArray<uint8> Px = Img;
	RecolourStrip(Px.GetData(), Uv.GetData(), W * H, S.GetData());
	// the kit alone (owner, v0.15: "crop out the skin and just have the shorts and the jersey and the socks")
	if (bKitOnly) for (int32 i = 0; i < W * H; ++i) { const int32 G = Uv[i * 3 + 2] >> 4; if (G < 1 || G > 5) Px[i * 4 + 3] = 0; }
	// both figures as the picker draws them, or the front one cut to its kit (one clear pixel round it)
	int32 X0 = 0, Y0 = 0, X1 = W, Y1 = H;
	if (bFrontOnly && FrontW > 0)
	{
		X0 = FrontW; Y0 = H; X1 = 0; Y1 = 0;
		for (int32 y = 0; y < H; ++y) for (int32 x = 0; x < FrontW; ++x) if (Px[(y * W + x) * 4 + 3]) { X0 = FMath::Min(X0, x); X1 = FMath::Max(X1, x + 1); Y0 = FMath::Min(Y0, y); Y1 = FMath::Max(Y1, y + 1); }
		if (X1 <= X0) return false;
		X0 = FMath::Max(0, X0 - 1); Y0 = FMath::Max(0, Y0 - 1); X1 = FMath::Min(W, X1 + 1); Y1 = FMath::Min(H, Y1 + 1);
	}
	const int32 Cw = X1 - X0, Ch = Y1 - Y0;
	Out.SetNumUninitialized(Cw * Ch * 4);
	for (int32 y = 0; y < Ch; ++y) FMemory::Memcpy(&Out[y * Cw * 4], &Px[((Y0 + y) * W + X0) * 4], Cw * 4);
	OutW = Cw; OutH = Ch;
	return true;
}

// ------------------------------------------------------------------------------------------------ v0.17 looks (-pflooks)
// Owner (v0.17 round): "more skin tones and hairstyles". Every man in a match is the one France-drawn figure; with -pflooks
// each is drawn through M_PFSpriteLooks with his own ramps. The look map (Tools/coupe/looks.py, <role>_looks.png) marks his
// skin (R) and hair (G) and their place in the drawing's own ramps (B, A); the ramps were measured on the owner's 1998
// models, and which one a man wears is read off his portrait. Kit, boots, gloves, eyes and outlines are never in the map.
bool PFLooks::On() { static const bool b = PF::Ship(TEXT("looks")); return b; }   // v0.17 ship state: on (-pfnolooks)

namespace
{
	struct FLooksData
	{
		bool bOk = false;
		FLinearColor FrSkin[5], FrHair[5];
		TArray<TArray<FLinearColor>> Skins, Hairs;
		TMap<FString, FIntVector> Players;   // skin, hair, style (0 as drawn, 1 shaved, 2 bald)
		TArray<FString> Ids;   // sorted, for the name fallback
	};
	const FLooksData& LooksData()
	{
		static FLooksData D; static bool bTried = false;
		if (bTried) return D;
		bTried = true;
		TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/Sprites/W98A/looks.json"));
		if (!J.IsValid()) { UE_LOG(LogPF, Warning, TEXT("PF looks: no GameData/Sprites/W98A/looks.json")); return D; }
		auto Stops = [](const TArray<TSharedPtr<FJsonValue>>& A, FLinearColor* Out)
		{
			for (int32 i = 0; i < 5 && i < A.Num(); ++i)
			{
				const TArray<TSharedPtr<FJsonValue>>& C = A[i]->AsArray();
				Out[i] = FLinearColor::FromSRGBColor(FColor(uint8(C[0]->AsNumber()), uint8(C[1]->AsNumber()), uint8(C[2]->AsNumber())));
			}
		};
		Stops(J->GetArrayField(TEXT("france_skin")), D.FrSkin); Stops(J->GetArrayField(TEXT("france_hair")), D.FrHair);
		for (const TCHAR* F : { TEXT("skins"), TEXT("hairs") })
			for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(F))
			{
				TArray<FLinearColor> R; R.SetNum(5); Stops(V->AsObject()->GetArrayField(TEXT("stops")), R.GetData());
				(FCString::Strcmp(F, TEXT("skins")) == 0 ? D.Skins : D.Hairs).Add(R);
			}
		for (const auto& KV : J->GetObjectField(TEXT("players"))->Values)
		{
			const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
			if (A.Num() >= 2) { const FString Id(*KV.Key); D.Players.Add(Id, FIntVector(int32(A[0]->AsNumber()), int32(A[1]->AsNumber()), A.Num() > 2 ? int32(A[2]->AsNumber()) : 0)); D.Ids.Add(Id); }
		}
		D.Ids.Sort();
		D.bOk = D.Skins.Num() > 0 && D.Hairs.Num() > 0;
		UE_LOG(LogPF, Log, TEXT("PF looks: %d skin tones, %d hair colours, %d men"), D.Skins.Num(), D.Hairs.Num(), D.Players.Num());
		return D;
	}
}

bool PFLooks::Ramps(const FString& Portrait, const FString& Nation, const FString& Name, FLinearColor Out[10], int32* OutSkin, int32* OutHair)
{
	const FLooksData& D = LooksData();
	if (!D.bOk) return false;
	const FIntVector* L = D.Players.Find(Portrait);
	if (!L)
	{
		// an edited picture (or none): a squad mate's look, picked by his name, so it stays his from match to match
		const uint32 H = FCrc::StrCrc32(*Name);
		TArray<const FString*> Mates;
		for (const FString& Id : D.Ids) if (Id.StartsWith(Nation + TEXT("_"))) Mates.Add(&Id);
		if (Mates.Num()) L = D.Players.Find(*Mates[H % Mates.Num()]);
		else if (D.Ids.Num()) L = D.Players.Find(D.Ids[H % D.Ids.Num()]);
	}
	if (!L) return false;
	const int32 S = FMath::Clamp(L->X, 0, D.Skins.Num() - 1), Hc = FMath::Clamp(L->Y, 0, D.Hairs.Num() - 1), St = L->Z;
	// his skin ramp at a level (0..1), piecewise linear in linear light (looks.ramp_at)
	auto SkinAt = [&D, S](float Lv) { const float X = FMath::Clamp(Lv, 0.f, 1.f) * 4.f; const int32 I = FMath::Min(int32(X), 3); return FMath::Lerp(D.Skins[S][I], D.Skins[S][I + 1], X - I); };
	for (int32 i = 0; i < 5; ++i)
	{
		const float Lv = i * 0.25f;
		// the hair's target (looks.hair_target): as drawn, or his scalp: shaved = his skin a shade down with a third of
		// the hair colour for the stubble, bald = his skin alone
		const FLinearColor Hair = St == 1 ? SkinAt(0.1f + 0.5f * Lv) * (0.65f * 0.85f) + D.Hairs[Hc][i] * 0.35f : St == 2 ? SkinAt(0.2f + 0.6f * Lv) : D.Hairs[Hc][i];
		Out[i] = D.Skins[S][i]; Out[5 + i] = Hair;
	}
	if (OutSkin) *OutSkin = S;
	if (OutHair) *OutHair = Hc;
	return true;
}

namespace
{
	// a look map (BGRA, the atlas's size) as a texture whose mips are weighted by the atlas's alpha (PFLooks, PFHeads)
	UTexture2D* MakeLookTexture(TArray<uint8> L, int32 W, int32 H, const TArray<uint8>& AtlasBGRA, bool bMips)
	{
		UTexture2D* T = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
		if (!T) return nullptr;
		T->Filter = bMips ? TF_Trilinear : TF_Nearest; T->SRGB = false; T->NeverStream = true;
		T->LODGroup = bMips ? TEXTUREGROUP_UI : TEXTUREGROUP_Pixels2D;   // as the atlas (PF::MakeTexture), so both pick the same mip
		T->AddressX = TA_Clamp; T->AddressY = TA_Clamp;
		FMemory::Memcpy(T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE), L.GetData(), int64(W) * H * 4);
		T->GetPlatformData()->Mips[0].BulkData.Unlock();
		if (bMips)
		{
			// the atlas's mips are alpha-weighted (PF::MakeTexture); the look map's are weighted by the same alpha, so a filtered
			// texel's weights and levels are those of the very texels its colour came from
			TArray<uint8> Al; Al.SetNumUninitialized(int64(W) * H);
			for (int64 i = 0; i < int64(W) * H; ++i) Al[i] = AtlasBGRA[i * 4 + 3];
			while (W > 1 && H > 1 && T->GetPlatformData()->Mips.Num() < 7)
			{
				const int32 W2 = W / 2, H2 = H / 2;
				TArray<uint8> O; O.SetNumUninitialized(int64(W2) * H2 * 4); TArray<uint8> A2; A2.SetNumUninitialized(int64(W2) * H2);
				ParallelFor(H2, [&](int32 y)
				{
					for (int32 x = 0; x < W2; ++x)
					{
						int32 Sum[4] = { 0, 0, 0, 0 }, A = 0;
						for (int32 k = 0; k < 4; ++k)
						{
							const int64 Si = int64(y * 2 + (k >> 1)) * W + x * 2 + (k & 1);
							const int32 Aw = Al[Si]; A += Aw;
							for (int32 c = 0; c < 4; ++c) Sum[c] += L[Si * 4 + c] * Aw;
						}
						uint8* D = &O[(int64(y) * W2 + x) * 4];
						for (int32 c = 0; c < 4; ++c) D[c] = A > 0 ? uint8(Sum[c] / A) : L[(int64(y * 2) * W + x * 2) * 4 + c];
						A2[int64(y) * W2 + x] = uint8(A / 4);
					}
				});
				FTexture2DMipMap* M = new FTexture2DMipMap(W2, H2, 1);
				T->GetPlatformData()->Mips.Add(M);
				M->BulkData.Lock(LOCK_READ_WRITE);
				FMemory::Memcpy(M->BulkData.Realloc(int64(W2) * H2 * 4), O.GetData(), int64(W2) * H2 * 4);
				M->BulkData.Unlock();
				L = MoveTemp(O); Al = MoveTemp(A2); W = W2; H = H2;
			}
		}
		T->UpdateResource();
		T->AddToRoot();
		return T;
	}
}

UTexture2D* PFLooks::LookTexture(const FString& Role, const TArray<uint8>& AtlasBGRA, int32 Wd, int32 Ht, bool bMips)
{
	static TMap<FString, UTexture2D*> Made;
	if (UTexture2D** Hit = Made.Find(Role)) return *Hit;
	Made.Add(Role, nullptr);
	TArray<uint8> L; int32 W = 0, H = 0;
	if (!PF::LoadPngRaw(FString::Printf(TEXT("GameData/Sprites/W98A/%s_looks.png"), *Role), L, W, H) || W != Wd || H != Ht || AtlasBGRA.Num() < int64(W) * H * 4)
	{
		UE_LOG(LogPF, Warning, TEXT("PF looks: no GameData/Sprites/W98A/%s_looks.png of the atlas's size"), *Role);
		return nullptr;
	}
	if (PFHeads::On())
	{
		PFHeads::MakeOrigLook(Role, L, W, H, bMips);   // v0.17 heads_keepers (H12): the drawn heads' looks, before the erase
		PFHeads::ApplyOps(Role, L, W, H);   // v0.17 heads (-pfheads only): a copied pixel keeps its look
	}
	UTexture2D* T = MakeLookTexture(MoveTemp(L), W, H, AtlasBGRA, bMips);
	if (!T) return nullptr;
	Made[Role] = T;
	UE_LOG(LogPF, Log, TEXT("PF looks: %s look map %d x %d, %d mips"), *Role, Wd, Ht, T->GetPlatformData()->Mips.Num());
	return T;
}

// ------------------------------------------------------------------------------------------------ v0.17 heads (-pfheads)
// Owner (2026-12-05): "draw a bunch of new heads ... and then you just attach them to the animations, because really all it
// is just new heads". Tools/coupe/heads.py matched the France head in every drawing (facing, tilt, neck point), wrote the
// ops that erase it (<role>_hdops.png) and drew each head type once per facing and tilt (heads.png). PFMatch draws his head
// type at the drawing's neck point: the upper part before the body, the hanging hair after it.
bool PFHeads::On() { static const bool b = PF::Ship(TEXT("heads")); return b; }   // v0.17 ship state: on (-pfnoheads)

namespace
{
	struct FHeadOps { TArray<int32> Dst, Src; int32 W = 0, H = 0; };   // Src -1: cleared
	const FHeadOps* HeadOps(const FString& Role)
	{
		static TMap<FString, FHeadOps> Cache;
		if (const FHeadOps* Hit = Cache.Find(Role)) return Hit->W ? Hit : nullptr;
		FHeadOps& O = Cache.Add(Role);
		TArray<uint8> Raw; int32 W = 0, H = 0;
		if (!PF::LoadPngRaw(FString::Printf(TEXT("GameData/Sprites/W98A/%s_hdops.png"), *Role), Raw, W, H))
		{
			UE_LOG(LogPF, Warning, TEXT("PF heads: no GameData/Sprites/W98A/%s_hdops.png"), *Role); return nullptr;
		}
		for (int32 i = 0; i < W * H; ++i)
		{
			const uint8 Op = Raw[int64(i) * 4 + 2];
			if (Op == 0) continue;
			const int32 Dx = int32(Raw[int64(i) * 4 + 1]) - 128, Dy = int32(Raw[int64(i) * 4]) - 128;
			const int32 X = i % W + Dx, Y = i / W + Dy;
			O.Dst.Add(i); O.Src.Add(Op == 2 && X >= 0 && X < W && Y >= 0 && Y < H ? Y * W + X : -1);
		}
		O.W = W; O.H = H;
		UE_LOG(LogPF, Log, TEXT("PF heads: %s erase ops on %d texels"), *Role, O.Dst.Num());
		return &O;
	}

	struct FHeadsData
	{
		bool bOk = false;
		TArray<FString> Names; TMap<FString, int32> Index;
		TArray<int32> Angles; int32 NDir = 8;
		TArray<TArray<PFHeads::FCell>> Cells;   // [head][(dir * angles + angle) * 2 + lower]
		TMap<FString, int32> Players; TArray<FString> Ids;
		TSet<int32> Basic;   // the shared heads (heads_players.json "basic"): the only ones a fallback may hand out
		FVector2D Size = FVector2D(1, 1);
	};
	const FHeadsData& HeadsData()
	{
		static FHeadsData D; static bool bTried = false;
		if (bTried) return D;
		bTried = true;
		TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/Sprites/W98A/heads.json"));
		TSharedPtr<FJsonObject> P = PF::LoadJson(TEXT("GameData/Sprites/W98A/heads_players.json"));
		if (!J.IsValid() || !P.IsValid()) { UE_LOG(LogPF, Warning, TEXT("PF heads: no GameData/Sprites/W98A/heads.json / heads_players.json")); return D; }
		const TArray<TSharedPtr<FJsonValue>>& Sz = J->GetArrayField(TEXT("size"));
		D.Size = FVector2D(Sz[0]->AsNumber(), Sz[1]->AsNumber());
		for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("angles"))) D.Angles.Add(int32(V->AsNumber()));
		D.NDir = J->GetArrayField(TEXT("dirs")).Num();
		for (const auto& KV : J->GetObjectField(TEXT("heads"))->Values)
		{
			const int32 Hi = D.Names.Add(FString(*KV.Key)); D.Index.Add(D.Names[Hi], Hi);
			TArray<PFHeads::FCell>& C = D.Cells.AddDefaulted_GetRef();
			for (const TSharedPtr<FJsonValue>& Slot : KV.Value->AsArray())
				for (const TSharedPtr<FJsonValue>& Part : Slot->AsArray())
				{
					PFHeads::FCell Cl;
					const TArray<TSharedPtr<FJsonValue>>* R;
					if (Part->TryGetArray(R) && R->Num() >= 6)
					{
						const double X = (*R)[0]->AsNumber(), Y = (*R)[1]->AsNumber(), Wd = (*R)[2]->AsNumber(), Ht = (*R)[3]->AsNumber();
						Cl.UV0 = FVector2D(X / D.Size.X, Y / D.Size.Y); Cl.UV1 = FVector2D((X + Wd) / D.Size.X, (Y + Ht) / D.Size.Y);
						Cl.Px = FVector2D(Wd, Ht); Cl.P = FVector2D((*R)[4]->AsNumber(), (*R)[5]->AsNumber()); Cl.bValid = true;
					}
					C.Add(Cl);
				}
		}
		for (const auto& KV : P->GetObjectField(TEXT("players"))->Values)
			if (const int32* Hi = D.Index.Find(KV.Value->AsString())) { D.Players.Add(FString(*KV.Key), *Hi); D.Ids.Add(FString(*KV.Key)); }
		// v0.27 looks27: fifty more men with a head of their own (heads_players.json "looks27": man -> head); the map above keeps what each wore before
		const TSharedPtr<FJsonObject>* L27 = nullptr;
		if (PF::Board(TEXT("looks27")) && P->TryGetObjectField(TEXT("looks27"), L27))
			for (const auto& KV : (*L27)->Values) if (const int32* Hi = D.Index.Find(KV.Value->AsString())) { if (!D.Players.Contains(FString(*KV.Key))) D.Ids.Add(FString(*KV.Key)); D.Players.Add(FString(*KV.Key), *Hi); }
		// v0.28 looks28: and fifty more, off until the owner has said yes to their board
		if (PF::Board(TEXT("looks28")) && P->TryGetObjectField(TEXT("looks28"), L27))
			for (const auto& KV : (*L27)->Values) if (const int32* Hi = D.Index.Find(KV.Value->AsString())) { if (!D.Players.Contains(FString(*KV.Key))) D.Ids.Add(FString(*KV.Key)); D.Players.Add(FString(*KV.Key), *Hi); }
		D.Ids.Sort();
		const TArray<TSharedPtr<FJsonValue>>* BA = nullptr;
		if (P->TryGetArrayField(TEXT("basic"), BA)) for (const TSharedPtr<FJsonValue>& V : *BA) if (const int32* Hi = D.Index.Find(V->AsString())) D.Basic.Add(*Hi);
		D.bOk = D.Names.Num() > 0 && D.Angles.Num() > 0;
		UE_LOG(LogPF, Log, TEXT("PF heads: %d head types, %d men, atlas %d x %d"), D.Names.Num(), D.Players.Num(), int32(D.Size.X), int32(D.Size.Y));
		return D;
	}
	TArray<uint8>& HeadsRaw() { static TArray<uint8> R; return R; }
}

void PFHeads::ApplyOps(const FString& Role, TArray<uint8>& BGRA, int32 W, int32 H)
{
	const FHeadOps* O = HeadOps(Role);
	if (!O || O->W != W || O->H != H || BGRA.Num() < int64(W) * H * 4) { if (O) UE_LOG(LogPF, Warning, TEXT("PF heads: %s ops are not the atlas's size"), *Role); return; }
	uint32* Px = reinterpret_cast<uint32*>(BGRA.GetData());
	// a copy's source is never itself erased (heads.py takes it from the body), so the ops run in place
	for (int32 i = 0; i < O->Dst.Num(); ++i) Px[O->Dst[i]] = O->Src[i] >= 0 ? Px[O->Src[i]] : 0u;
}

namespace
{
	TSharedPtr<FJsonObject> HeadsJson(const FString& Role)
	{
		static TMap<FString, TSharedPtr<FJsonObject>> Cache;
		if (const TSharedPtr<FJsonObject>* Hit = Cache.Find(Role)) return *Hit;
		TSharedPtr<FJsonObject> J = PF::LoadJson(FString::Printf(TEXT("GameData/Sprites/W98A/%s_heads.json"), *Role));
		Cache.Add(Role, J);
		if (!J.IsValid()) UE_LOG(LogPF, Warning, TEXT("PF heads: no GameData/Sprites/W98A/%s_heads.json"), *Role);
		return J;
	}
	FIntPoint OrigSize(const TSharedPtr<FJsonObject>& J)
	{
		const TArray<TSharedPtr<FJsonValue>>* O = nullptr;
		if (!J.IsValid() || !J->TryGetArrayField(TEXT("orig"), O) || O->Num() < 2) return FIntPoint(0, 0);
		return FIntPoint(int32((*O)[0]->AsNumber()), int32((*O)[1]->AsNumber()));
	}
	// v0.17 heads_keepers (H12): which atlas texel goes to which overlay texel, per role (the same for every nation), and
	// whether it is drawn (an erased texel or the ring round it) or only lends its colour to the filter (alpha 0)
	struct FHeadOrig { TArray<int32> Src, Dst; TArray<bool> In; TArray<uint8> Alpha; int32 OW = 0, OH = 0; bool bTried = false; };
	TMap<FString, FHeadOrig>& OrigCache() { static TMap<FString, FHeadOrig> C; return C; }
	TMap<FString, UTexture2D*>& OrigLooks() { static TMap<FString, UTexture2D*> C; return C; }
}

void PFHeads::ReadAnchors(const FString& Role, TMap<FName, FPFFrame>& Frames, float* OutScale)
{
	TSharedPtr<FJsonObject> J = HeadsJson(Role);
	if (!J.IsValid()) return;
	double Sc = 1.;
	if (OutScale && J->TryGetNumberField(TEXT("scale"), Sc)) *OutScale = FMath::Clamp(float(Sc), 0.5f, 2.f);
	const FIntPoint OS = OrigSize(J);
	int32 N = 0, NO = 0;
	for (const auto& KV : J->GetObjectField(TEXT("frames"))->Values)
	{
		FPFFrame* F = Frames.Find(FName(*KV.Key));
		const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
		if (!F || A.Num() < 4) continue;
		F->HeadDir = int8(A[0]->AsNumber()); F->HeadAng = int16(A[1]->AsNumber()); F->HeadP = FVector2D(A[2]->AsNumber(), A[3]->AsNumber()); ++N;
		if (A.Num() >= 5) F->HeadFlags = uint8(A[4]->AsNumber());
		if (A.Num() >= 11 && OS.X > 0 && OS.Y > 0 && A[7]->AsNumber() > 0)
		{
			const double Ox = A[5]->AsNumber(), Oy = A[6]->AsNumber(), Wd = A[7]->AsNumber(), Ht = A[8]->AsNumber(), Rx = A[9]->AsNumber(), Ry = A[10]->AsNumber();
			F->HeadOrigOff = FVector2D(Ox, Oy); F->HeadOrigPx = FVector2D(Wd, Ht);
			F->HeadOrigUV0 = FVector2D(Rx / OS.X, Ry / OS.Y); F->HeadOrigUV1 = FVector2D((Rx + Wd) / OS.X, (Ry + Ht) / OS.Y); ++NO;
		}
	}
	UE_LOG(LogPF, Log, TEXT("PF heads: %s %d of %d frames carry a head anchor (%d an overlay box), head scale %.3f"), *Role, N, Frames.Num(), NO, OutScale ? *OutScale : 1.f);
}

bool PFHeads::BuildOrig(const FString& Role, const TSharedPtr<FJsonObject>& RoleJson, const TArray<uint8>& BGRA, int32 W, int32 H, TArray<uint8>& Out, int32& OW, int32& OH)
{
	FHeadOrig& O = OrigCache().FindOrAdd(Role);
	if (!O.bTried)
	{
		O.bTried = true;
		TSharedPtr<FJsonObject> J = HeadsJson(Role);
		const FHeadOps* Ops = HeadOps(Role);
		const FIntPoint OS = OrigSize(J);
		if (!J.IsValid() || !Ops || Ops->W != W || Ops->H != H || OS.X <= 0 || OS.Y <= 0 || !RoleJson.IsValid()) return false;
		TBitArray<> Erased(false, W * H);
		for (const int32 D : Ops->Dst) Erased[D] = true;
		const TSharedPtr<FJsonObject>& RF = RoleJson->GetObjectField(TEXT("frames"));
		TSet<int64> Done;
		for (const auto& KV : J->GetObjectField(TEXT("frames"))->Values)
		{
			const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
			if (A.Num() < 11 || A[7]->AsNumber() <= 0) continue;
			const int32 Rx = int32(A[9]->AsNumber()), Ry = int32(A[10]->AsNumber());
			bool bSeen = false; Done.Add(int64(Ry) * OS.X + Rx, &bSeen);
			if (bSeen) continue;
			const TArray<TSharedPtr<FJsonValue>>* R = nullptr;
			if (!RF->TryGetArrayField(KV.Key, R) || R->Num() < 2) continue;
			const int32 X0 = int32((*R)[0]->AsNumber()) + int32(A[5]->AsNumber()), Y0 = int32((*R)[1]->AsNumber()) + int32(A[6]->AsNumber());
			const int32 Wd = int32(A[7]->AsNumber()), Ht = int32(A[8]->AsNumber());
			for (int32 y = 0; y < Ht; ++y)
				for (int32 x = 0; x < Wd; ++x)
				{
					const int32 Sx = X0 + x, Sy = Y0 + y, Dx = Rx + x, Dy = Ry + y;
					if (Sx < 0 || Sy < 0 || Sx >= W || Sy >= H || Dx >= OS.X || Dy >= OS.Y) continue;
					// drawn: an erased texel, or an opaque one next to it (over the body's own copy of it nothing changes, and the
					// filter sees no gap at the seam); a soft edge texel is left to the body (drawn twice it would thicken)
					bool bIn = Erased[Sy * W + Sx];
					if (!bIn && BGRA[(int64(Sy) * W + Sx) * 4 + 3] == 255)
						for (int32 k = 0; k < 9 && !bIn; ++k) { const int32 Qx = Sx + k % 3 - 1, Qy = Sy + k / 3 - 1; bIn = Qx >= 0 && Qy >= 0 && Qx < W && Qy < H && Erased[Qy * W + Qx]; }
					O.Src.Add(Sy * W + Sx); O.Dst.Add(Dy * OS.X + Dx); O.In.Add(bIn);
				}
		}
		O.OW = OS.X; O.OH = OS.Y;
	}
	if (!O.Src.Num() || BGRA.Num() < int64(W) * H * 4) return false;
	OW = O.OW; OH = O.OH;
	Out.SetNumZeroed(int64(OW) * OH * 4);
	uint32* D = reinterpret_cast<uint32*>(Out.GetData()); const uint32* S = reinterpret_cast<const uint32*>(BGRA.GetData());
	for (int32 i = 0; i < O.Src.Num(); ++i) D[O.Dst[i]] = O.In[i] ? S[O.Src[i]] : (S[O.Src[i]] & 0x00FFFFFFu);
	if (!O.Alpha.Num()) { O.Alpha.SetNumUninitialized(int64(OW) * OH * 4); FMemory::Memcpy(O.Alpha.GetData(), Out.GetData(), int64(OW) * OH * 4); }
	return true;
}

void PFHeads::MakeOrigLook(const FString& Role, const TArray<uint8>& L, int32 W, int32 H, bool bMips)
{
	if (OrigLooks().Contains(Role)) return;
	OrigLooks().Add(Role, nullptr);
	const FHeadOrig* O = OrigCache().Find(Role);
	if (!O || !O->Src.Num() || O->Alpha.Num() < int64(O->OW) * O->OH * 4 || L.Num() < int64(W) * H * 4) return;
	TArray<uint8> Out; Out.SetNumZeroed(int64(O->OW) * O->OH * 4);
	uint32* D = reinterpret_cast<uint32*>(Out.GetData()); const uint32* S = reinterpret_cast<const uint32*>(L.GetData());
	for (int32 i = 0; i < O->Src.Num(); ++i) D[O->Dst[i]] = S[O->Src[i]];
	OrigLooks()[Role] = MakeLookTexture(MoveTemp(Out), O->OW, O->OH, O->Alpha, bMips);
}

UTexture2D* PFHeads::OrigLook(const FString& Role) { UTexture2D* const* T = OrigLooks().Find(Role); return T ? *T : nullptr; }

bool PFHeads::KeepsDrawn(int32 Head) { return HeadName(Head) == TEXT("mullet"); }

int32 PFHeads::HeadOf(const FString& Portrait, const FString& Nation, const FString& Name)
{
	const FHeadsData& D = HeadsData();
	if (!D.bOk) return -1;
	if (const int32* H = D.Players.Find(Portrait)) return *H;
	// an edited picture (or none): a squad mate's head by his name, so it stays his from match to match (as PFLooks). Only a
	// mate wearing a shared basic head: a distinctive head belongs to its one man (owner, heads board)
	const uint32 C = FCrc::StrCrc32(*Name);
	TArray<const FString*> Mates;
	for (const FString& Id : D.Ids) if (Id.StartsWith(Nation + TEXT("_")) && D.Basic.Contains(D.Players[Id])) Mates.Add(&Id);
	if (Mates.Num()) return D.Players[*Mates[C % Mates.Num()]];
	if (const int32* M = D.Index.Find(TEXT("mullet"))) return *M;
	return -1;
}

bool PFHeads::IsBasic(int32 Head) { return HeadsData().Basic.Contains(Head); }

FString PFHeads::HeadName(int32 Head) { const FHeadsData& D = HeadsData(); return D.Names.IsValidIndex(Head) ? D.Names[Head] : FString(TEXT("none")); }

bool PFHeads::Cell(int32 Head, int32 Dir, float Ang, bool bLower, FCell& Out)
{
	const FHeadsData& D = HeadsData();
	if (!D.bOk || !D.Cells.IsValidIndex(Head) || Dir < 0 || Dir >= D.NDir) return false;
	// the nearest drawn tilt (heads.py ANGLES: -180 .. 165 every 15)
	int32 Best = 0; float Bd = 1e9f;
	for (int32 i = 0; i < D.Angles.Num(); ++i) { const float Dd = FMath::Abs(FMath::FindDeltaAngleDegrees(Ang, float(D.Angles[i]))); if (Dd < Bd) { Bd = Dd; Best = i; } }
	const int32 Ix = ((Dir * D.Angles.Num()) + Best) * 2 + (bLower ? 1 : 0);
	if (!D.Cells[Head].IsValidIndex(Ix) || !D.Cells[Head][Ix].bValid) return false;
	Out = D.Cells[Head][Ix];
	return true;
}

UTexture2D* PFHeads::Atlas()
{
	static UTexture2D* T = nullptr; static bool bTried = false;
	if (bTried) return T;
	bTried = true;
	int32 W = 0, H = 0;
	if (!PF::LoadPngRaw(TEXT("GameData/Sprites/W98A/heads.png"), HeadsRaw(), W, H)) { UE_LOG(LogPF, Warning, TEXT("PF heads: no GameData/Sprites/W98A/heads.png")); return nullptr; }
	T = PF::MakeTexture(HeadsRaw(), W, H, true, true, true);   // as a W98A atlas (sRGB, smooth, mipped)
	if (T) T->AddToRoot();
	return T;
}

UTexture2D* PFHeads::AtlasSharp()   // v0.20: the same heads with hard pixels, for the store
{
	static UTexture2D* T = nullptr; static bool bTried = false;
	if (bTried) return T;
	bTried = true; const UTexture2D* A = Atlas();
	if (A && HeadsRaw().Num() >= int64(A->GetSizeX()) * A->GetSizeY() * 4) { T = PF::MakeTexture(HeadsRaw(), A->GetSizeX(), A->GetSizeY()); if (T) T->AddToRoot(); }
	return T ? T : Atlas();
}

UTexture2D* PFHeads::Look()
{
	static UTexture2D* T = nullptr; static bool bTried = false;
	if (bTried) return T;
	bTried = true;
	if (!Atlas()) return nullptr;
	TArray<uint8> L; int32 W = 0, H = 0;
	const int32 AW = int32(HeadsData().Size.X), AH = int32(HeadsData().Size.Y);
	if (!PF::LoadPngRaw(TEXT("GameData/Sprites/W98A/heads_looks.png"), L, W, H) || W != AW || H != AH || HeadsRaw().Num() < int64(W) * H * 4)
	{
		UE_LOG(LogPF, Warning, TEXT("PF heads: no GameData/Sprites/W98A/heads_looks.png of heads.png's size")); return nullptr;
	}
	T = MakeLookTexture(MoveTemp(L), W, H, HeadsRaw(), true);
	return T;
}
