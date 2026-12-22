#include "PFWorld.h"
#include "PFEdit.h"
#include "PFTactics.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace PFWorld
{
	FLinearColor Hex(const FString& H)
	{
		const FColor C = FColor::FromHex(H);
		// sRGB code values in 0..1: the sprite material linearises kit colours itself
		return FLinearColor(C.R / 255.f, C.G / 255.f, C.B / 255.f, 1.f);
	}

	// ------------------------------------------------------------------------------------------------ v0.11 modding
	FString ModsDir()
	{
		static FString Dir;
		if (!Dir.IsEmpty()) return Dir;
		FString Over;
		if (FParse::Value(FCommandLine::Get(), TEXT("pfmods="), Over) && !Over.IsEmpty()) Dir = FPaths::ConvertRelativePathToFull(Over);
#if WITH_EDITOR
		else Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Mods"));   // editor / uncooked runs
#else
		else Dir = FPaths::ConvertRelativePathToFull(FPaths::RootDir() / TEXT("Mods"));      // packaged: beside ProperFootball.exe
#endif
		FPaths::NormalizeDirectoryName(Dir);
		UE_LOG(LogPF, Log, TEXT("PF mods folder: %s%s"), *Dir, FPaths::DirectoryExists(Dir) ? TEXT("") : TEXT(" (not present)"));
		return Dir;
	}

	bool ParseHex(const FString& In, FLinearColor& Out)
	{
		FString H = In.TrimStartAndEnd();
		if (H.StartsWith(TEXT("#"))) H.RightChopInline(1);
		if (H.Len() != 6) return false;
		for (TCHAR Ch : H) if (!FChar::IsHexDigit(Ch)) return false;
		Out = Hex(H);
		return true;
	}

	static int32 PatternOf(const FString& In, bool& bValid)
	{
		const FString S = In.TrimStartAndEnd().ToLower();
		bValid = true;
		if (S == TEXT("vertical") || S == TEXT("stripes")) return 1;
		if (S == TEXT("hoops") || S == TEXT("horizontal")) return 2;
		if (S == TEXT("halves")) return 3;
		// older art packs' patterns ("panel", "sleeves", ...) draw plain
		bValid = S == TEXT("solid") || S == TEXT("plain") || S == TEXT("panel") || S == TEXT("sleeves") || S == TEXT("pinstripes") || S == TEXT("sash") || S == TEXT("quarters");
		return 0;
	}

	void MergeKit(FPFKit& K, const TSharedPtr<FJsonObject>& O, const FString& Ctx)
	{
		if (!O.IsValid()) return;
		struct FField { const TCHAR* Key; FLinearColor FPFKit::* M; };
		static const FField Fields[] = { { TEXT("shirt"), &FPFKit::Shirt }, { TEXT("trim"), &FPFKit::Trim }, { TEXT("shorts"), &FPFKit::Shorts }, { TEXT("socks"), &FPFKit::Socks } };
		for (const FField& F : Fields)
		{
			FString V;
			if (!O->TryGetStringField(F.Key, V)) continue;
			FLinearColor Cc;
			if (ParseHex(V, Cc)) K.*F.M = Cc;
			else UE_LOG(LogPF, Warning, TEXT("PF mod %s: %s \"%s\" is not a #RRGGBB colour, ignored"), *Ctx, F.Key, *V);
		}
		FString P;
		if (O->TryGetStringField(TEXT("pattern"), P))
		{
			bool bOk = true;
			const int32 Pat = PatternOf(P, bOk);
			if (bOk) K.Pattern = Pat;
			else UE_LOG(LogPF, Warning, TEXT("PF mod %s: pattern \"%s\" unknown (solid, vertical, hoops, halves), ignored"), *Ctx, *P);
		}
	}

	// a badge / emblem image: a readable PNG, roughly square, 32..1024 px
	static bool ValidBadge(const FString& Abs, FString& Why)
	{
		if (!FPaths::FileExists(Abs)) { Why = TEXT("file not found"); return false; }
		if (!Abs.EndsWith(TEXT(".png"), ESearchCase::IgnoreCase)) { Why = TEXT("not a .png"); return false; }
		TArray<uint8> Raw; int32 W = 0, H = 0;
		if (!PF::LoadPngRaw(Abs, Raw, W, H) || W <= 0 || H <= 0) { Why = TEXT("not a readable PNG"); return false; }
		if (W < 32 || H < 32 || W > 1024 || H > 1024) { Why = FString::Printf(TEXT("%dx%d px (must be 32 to 1024, 256x256 recommended)"), W, H); return false; }
		if (FMath::Abs(W - H) > FMath::Max(2, FMath::Max(W, H) / 20)) { Why = FString::Printf(TEXT("%dx%d px is not square"), W, H); return false; }
		return true;
	}

	static FString ModImage(const FString& Sub, const FString& File)
	{
		if (File.IsEmpty()) return FString();
		return FPaths::IsRelative(File) ? ModsDir() / Sub / File : File;
	}

	// fields a club entry may carry (the shipped clubs.json and the user's Mods/clubs.json share them)
	static void ApplyClub(FPFClub& Cl, const TSharedPtr<FJsonObject>& O, bool bMod)
	{
		const FString Ctx = bMod ? FString::Printf(TEXT("clubs.json %s"), *Cl.Id) : Cl.Id;
		auto Text = [&](const TCHAR* Key, FString& Dst, int32 MinLen, int32 MaxLen)
		{
			FString V;
			if (!O->TryGetStringField(Key, V)) return;
			V.TrimStartAndEndInline();
			if (V.Len() >= MinLen && V.Len() <= MaxLen) Dst = V;
			else UE_LOG(LogPF, Warning, TEXT("PF mod %s: %s \"%s\" must be %d to %d characters, ignored"), *Ctx, Key, *V, MinLen, MaxLen);
		};
		auto Int = [&](const TCHAR* Key, int32& Dst, int32 Lo, int32 Hi)
		{
			double V = 0;
			if (!O->TryGetNumberField(Key, V)) return;
			if (V >= Lo && V <= Hi) Dst = FMath::RoundToInt(V);
			else UE_LOG(LogPF, Warning, TEXT("PF mod %s: %s %g must be %d to %d, ignored"), *Ctx, Key, V, Lo, Hi);
		};
		Text(TEXT("name"), Cl.Name, 1, 32);
		Text(TEXT("short"), Cl.Short, 2, 4); Cl.Short.ToUpperInline();
		Text(TEXT("city"), Cl.City, 1, 32);
		Text(TEXT("stadium_name"), Cl.StadiumName, 1, 32);
		Int(TEXT("tier"), Cl.Tier, 1, 5);
		Int(TEXT("league"), Cl.League, 1, 4);
		const TSharedPtr<FJsonObject>* K;
		if (O->TryGetObjectField(TEXT("kits"), K))
		{
			const TSharedPtr<FJsonObject>* Kk;
			if ((*K)->TryGetObjectField(TEXT("home"), Kk)) MergeKit(Cl.Kits.Home, *Kk, Ctx + TEXT(" home"));
			if ((*K)->TryGetObjectField(TEXT("away"), Kk)) MergeKit(Cl.Kits.Away, *Kk, Ctx + TEXT(" away"));
			if ((*K)->TryGetObjectField(TEXT("keeper1"), Kk)) MergeKit(Cl.Kits.Keeper1, *Kk, Ctx + TEXT(" keeper1"));
			if ((*K)->TryGetObjectField(TEXT("keeper2"), Kk)) MergeKit(Cl.Kits.Keeper2, *Kk, Ctx + TEXT(" keeper2"));
		}
		if (!bMod)
		{
			O->TryGetStringField(TEXT("slug"), Cl.Slug); O->TryGetStringField(TEXT("stadium"), Cl.Stadium);
			O->TryGetStringField(TEXT("badge"), Cl.Badge); O->TryGetStringField(TEXT("badge_small"), Cl.BadgeSmall);
			O->TryGetStringField(TEXT("jersey_home"), Cl.JerseyHome); O->TryGetStringField(TEXT("jersey_away"), Cl.JerseyAway);
			return;
		}
		FString B;
		if (O->TryGetStringField(TEXT("badge"), B) && !B.IsEmpty())
		{
			FString Why;
			const FString Abs = ModImage(TEXT("Badges"), B);
			if (ValidBadge(Abs, Why)) { Cl.Badge = Abs; Cl.BadgeSmall = Abs; }
			else UE_LOG(LogPF, Warning, TEXT("PF mod %s: badge %s: %s - keeping the shipped badge"), *Ctx, *B, *Why);
		}
	}

	const TArray<FPFClub>& Clubs()
	{
		static TArray<FPFClub> C;
		if (C.Num()) return C;
		TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/Clubs/clubs.json"));
		if (!J.IsValid()) return C;
		for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("items")))
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			if (!O.IsValid()) continue;
			FPFClub Cl;
			Cl.Id = O->GetStringField(TEXT("id"));
			ApplyClub(Cl, O, false);
			C.Add(Cl);
		}
		UE_LOG(LogPF, Log, TEXT("PF clubs loaded: %d"), C.Num());
		// ---- the user's mods, merged by club id
		const FString Dir = ModsDir();
		TArray<int32> LeagueBefore; for (const FPFClub& Cl : C) LeagueBefore.Add(Cl.League);
		int32 Edited = 0, Badges = 0;
		const FString ClubsMod = Dir / TEXT("clubs.json");
		if (FPaths::FileExists(ClubsMod))
		{
			TSharedPtr<FJsonObject> M = PF::LoadJson(ClubsMod);
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (!M.IsValid()) { UE_LOG(LogPF, Warning, TEXT("PF mod clubs.json could not be read (check the JSON: commas, quotes, brackets) - using the shipped clubs")); }
			else if (!M->TryGetArrayField(TEXT("clubs"), Arr) && !M->TryGetArrayField(TEXT("items"), Arr)) { UE_LOG(LogPF, Warning, TEXT("PF mod clubs.json has no \"clubs\" list - ignored")); }
			else for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				const TSharedPtr<FJsonObject>* O;
				FString Id;
				if (!V->TryGetObject(O) || !(*O)->TryGetStringField(TEXT("id"), Id)) { UE_LOG(LogPF, Warning, TEXT("PF mod clubs.json: an entry without an \"id\" - ignored")); continue; }
				FPFClub* Cl = C.FindByPredicate([&Id](const FPFClub& X) { return X.Id.Equals(Id, ESearchCase::IgnoreCase); });
				if (!Cl) { UE_LOG(LogPF, Warning, TEXT("PF mod clubs.json: no club with id %s (ids are C001..C%03d) - ignored"), *Id, C.Num()); continue; }
				ApplyClub(*Cl, *O, true);
				Edited++;
			}
		}
		// a league may not end up with fewer than 4 or more than 24 clubs (46 matchdays): if one would, no club moves
		{
			int32 Count[5] = { 0, 0, 0, 0, 0 };
			for (const FPFClub& Cl : C) Count[FMath::Clamp(Cl.League, 1, 4)]++;
			for (int32 L = 1; L <= 4; ++L)
				if (Count[L] < 4 || Count[L] > 24)
				{
					UE_LOG(LogPF, Warning, TEXT("PF mod clubs.json: league %d would have %d clubs (4 to 24 allowed) - league moves ignored"), L, Count[L]);
					for (int32 i = 0; i < C.Num(); ++i) C[i].League = LeagueBefore[i];
					break;
				}
		}
		// Mods/Badges/<id>.png replaces a club's badge (no clubs.json entry needed)
		for (FPFClub& Cl : C)
		{
			const FString B = Dir / TEXT("Badges") / (Cl.Id + TEXT(".png"));
			if (!FPaths::FileExists(B)) continue;
			FString Why;
			if (ValidBadge(B, Why)) { Cl.Badge = B; Cl.BadgeSmall = B; Badges++; }
			else UE_LOG(LogPF, Warning, TEXT("PF mod Badges/%s.png: %s - keeping the shipped badge"), *Cl.Id, *Why);
		}
		if (Edited || Badges) UE_LOG(LogPF, Log, TEXT("PF mods: %d club entries, %d badges applied"), Edited, Badges);
		return C;
	}

	const FPFClub* FindClub(const FString& Id)
	{
		for (const FPFClub& C : Clubs()) if (C.Id == Id) return &C;
		return nullptr;
	}

	static TArray<FPFClub>& NationList() { static TArray<FPFClub> C; return C; }
	static void ReadNations(TArray<FPFClub>& C);
	const TArray<FPFClub>& Nations() { TArray<FPFClub>& C = NationList(); if (!C.Num()) ReadNations(C); return C; }
	// v0.13: filled in place, so a reference to a nation stays good through an edit
	void ReloadNations() { TArray<FPFClub> N; ReadNations(N); TArray<FPFClub>& C = NationList(); if (C.Num() == N.Num()) { for (int32 i = 0; i < N.Num(); ++i) C[i] = N[i]; } else C = N; }
	void RecolourFigure(TArray<uint8>& Px, int32 W, int32 H, const FString& Nation, const FString& Kind)
	{
		const bool bAway = Kind == TEXT("away"); if (Kind == TEXT("keeper") || !PFEdit::KitEdited(Nation, bAway)) return;
		static TMap<FString, FPFKitSet> Shipped;
		if (!Shipped.Num())
			if (TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/Nations/nations.json")))
				for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("items"))) { FPFClub N; N.Id = V->AsObject()->GetStringField(TEXT("id")); ApplyClub(N, V->AsObject(), false); Shipped.Add(N.Id, N.Kits); }
		const FPFKitSet* S0 = Shipped.Find(Nation); const FPFClub* Nw = FindNation(Nation); if (!S0 || !Nw) return;
		const FPFKit& A = bAway ? S0->Away : S0->Home; const FPFKit& B = bAway ? Nw->Kits.Away : Nw->Kits.Home;
		int32 Y0 = H, Y1 = 0; for (int32 y = 0; y < H; ++y) for (int32 x = 0; x < W; x += 2) if (Px[(y * W + x) * 4 + 3] > 128) { Y0 = FMath::Min(Y0, y); Y1 = FMath::Max(Y1, y); break; }
		const float Span = FMath::Max(1, Y1 - Y0); const bool bBust = Span < H * 0.98f ? false : W < 460 && H < 380;
		auto Like = [](float r, float g, float b, const FLinearColor& c)
		{
			const FLinearColor Pq = FLinearColor(r, g, b).LinearRGBToHSV(), Cq = c.LinearRGBToHSV();
			if (Cq.G < 0.18f) return Cq.B > 0.5f ? Pq.G < 0.22f && Pq.B > 0.45f : Pq.B < 0.30f && Pq.B > 0.07f && Pq.G < 0.5f;
			const float Dh = FMath::Abs(FMath::FindDeltaAngleDegrees(Pq.R, Cq.R)); return Dh < 17.f && Pq.G > 0.45f * Cq.G && Pq.B > 0.12f;
		};
		for (int32 y = Y0; y <= Y1 && y < H; ++y)
		{
			const float f = bBust ? 0.3f : (y - Y0) / Span; if (f < 0.13f) continue;      // the head stays as it is
			const FLinearColor& Fa = f < 0.50f ? A.Shirt : f < 0.68f ? A.Shorts : A.Socks; const FLinearColor& Fb = f < 0.50f ? B.Shirt : f < 0.68f ? B.Shorts : B.Socks;
			for (int32 x = 0; x < W; ++x)
			{
				uint8* Q = &Px[(y * W + x) * 4]; if (Q[3] < 20) continue;
				const float b = Q[0] / 255.f, g = Q[1] / 255.f, r = Q[2] / 255.f; const FLinearColor* To = Like(r, g, b, Fa) ? &Fb : Like(r, g, b, A.Trim) ? &B.Trim : nullptr; if (!To) continue;
				const FLinearColor& Fr = To == &Fb ? Fa : A.Trim; const float K = FMath::Clamp(FMath::Max3(r, g, b) / FMath::Max(0.2f, FMath::Max3(Fr.R, Fr.G, Fr.B)), 0.35f, 1.1f);
				Q[2] = uint8(FMath::Clamp(To->R * K, 0.f, 1.f) * 255); Q[1] = uint8(FMath::Clamp(To->G * K, 0.f, 1.f) * 255); Q[0] = uint8(FMath::Clamp(To->B * K, 0.f, 1.f) * 255);
			}
		}
	}

	FString FlagPath(const FString& Id) { const FPFClub* N = FindNation(Id); return N ? N->Badge : FString::Printf(TEXT("GameData/Nations/flags/%s.png"), *Id); }
	FString ShirtName(const FString& Name, const FString& Shirt)
	{
		if (!Shirt.IsEmpty()) return Shirt.ToUpper();
		FString A, B; return (Name.Len() > 3 && Name[1] == '.' && Name.Split(TEXT(" "), &A, &B) ? B : Name).ToUpper();
	}
	FString FitName(const FString& Name, int32 Max)
	{
		static const bool bOn = PF::Ship(TEXT("fitname"));
		if (!bOn || Name.Len() <= Max) return Name;
		TArray<FString> W; FString Cur; for (TCHAR Ch : Name) { if (Ch == ' ' || Ch == '-') { if (Cur.Len()) W.Add(Cur); Cur.Reset(); } else Cur.AppendChar(Ch); } if (Cur.Len()) W.Add(Cur);
		for (int32 k = 1; k < W.Num(); ++k)   // the first k parts become initials
		{
			FString S; for (int32 i = 0; i < k; ++i) { S.AppendChar(W[i][0]); S.AppendChar('.'); }
			for (int32 i = k; i < W.Num(); ++i) { S += TEXT(" "); S += W[i]; }
			if (S.Len() <= Max || k == W.Num() - 1) return S.Len() <= Max + 2 ? S : S.Left(Max - 1) + TEXT(".");
		}
		return Name.Left(Max - 1) + TEXT(".");
	}
	bool TwoLines(const FString& Name, FString& A, FString& B)
	{
		int32 Best = -1; for (int32 i = 2; i < Name.Len() - 2; ++i) if ((Name[i] == ' ' || Name[i] == '-') && (Best < 0 || FMath::Abs(i * 2 - Name.Len()) < FMath::Abs(Best * 2 - Name.Len()))) Best = i;
		if (Best < 0) return false;
		A = Name.Left(Name[Best] == '-' ? Best + 1 : Best); B = Name.Mid(Best + 1); return true;
	}
	struct FPFStatKey { const TCHAR* Key; uint8 FPFStats::* M; };
	static const FPFStatKey StatKeys[NumStats] = { { TEXT("pace"), &FPFStats::Pace }, { TEXT("accel"), &FPFStats::Accel }, { TEXT("agility"), &FPFStats::Agility }, { TEXT("control"), &FPFStats::Control }, { TEXT("passing"), &FPFStats::Passing }, { TEXT("shooting"), &FPFStats::Shooting },
		{ TEXT("heading"), &FPFStats::Heading }, { TEXT("tackling"), &FPFStats::Tackling }, { TEXT("positioning"), &FPFStats::Positioning }, { TEXT("reactions"), &FPFStats::Reactions }, { TEXT("stamina"), &FPFStats::Stamina }, { TEXT("keeping"), &FPFStats::Keeping } };
	const TCHAR* StatName(int32 i) { return StatKeys[i].Key; }
	uint8& StatRef(FPFStats& S, int32 i) { return S.*StatKeys[i].M; }

	static void ReadNations(TArray<FPFClub>& C)
	{
		TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/Nations/nations.json"));
		if (!J.IsValid()) return;
		// v0.17 kits2 (-pfkits2, pending the owner's approval): each nation's kit colours are its kit strip's
		// (GameData/Kits/kits2.json, Tools/coupe/kits2_designs.py), so the kit clash test, the referee's change and the HUD
		// see the kit that is drawn; the keeper's is his own nation's design. An edit (PFEdit) still goes on top.
		static const TSharedPtr<FJsonObject> K2 = PF::Ship(TEXT("kits2")) ? PF::LoadJson(TEXT("GameData/Kits/kits2.json")) : nullptr;
		const TSharedPtr<FJsonObject>* K2N = nullptr;
		if (K2.IsValid()) K2->TryGetObjectField(TEXT("nations"), K2N);
		// v0.18 kits3 (-pfnokits3): the strips drawn again closer to the owner's sheets (GameData/Kits/kits3/kits3.json,
		// Tools/kits3/kits3_designs.py) bring their own colours, on top of kits2's
		static const TSharedPtr<FJsonObject> K3 = PF::Ship(TEXT("kits2")) && PF::Ship(TEXT("kits3")) ? PF::LoadJson(TEXT("GameData/Kits/kits3/kits3.json")) : nullptr;
		const TSharedPtr<FJsonObject>* K3N = nullptr;
		if (K3.IsValid()) K3->TryGetObjectField(TEXT("nations"), K3N);
		// v0.22.1 awaykits23 (-pfnoawaykits23): the away kits from the owner's away sheets (Tools/kits3/away23_designs.py), on top of both
		static const TSharedPtr<FJsonObject> KA = PF::Ship(TEXT("kits2")) && PF::Ship(TEXT("awaykits23")) ? PF::LoadJson(TEXT("GameData/Kits/away23/away23.json")) : nullptr;
		const TSharedPtr<FJsonObject>* KAN = nullptr;
		if (KA.IsValid()) KA->TryGetObjectField(TEXT("nations"), KAN);
		for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("items")))
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			if (!O.IsValid()) continue;
			FPFClub N;
			N.Id = O->GetStringField(TEXT("id"));
			ApplyClub(N, O, false);
			const TSharedPtr<FJsonObject>* KN = nullptr;
			if (K2N && (*K2N)->TryGetObjectField(N.Id, KN))
			{
				const TSharedPtr<FJsonObject>* Kk = nullptr;
				if ((*KN)->TryGetObjectField(TEXT("home"), Kk)) MergeKit(N.Kits.Home, *Kk, N.Id + TEXT(" kits2 home"));
				if ((*KN)->TryGetObjectField(TEXT("away"), Kk)) MergeKit(N.Kits.Away, *Kk, N.Id + TEXT(" kits2 away"));
				if ((*KN)->TryGetObjectField(TEXT("keeper"), Kk)) MergeKit(N.Kits.Keeper1, *Kk, N.Id + TEXT(" kits2 keeper"));
			}
			if (K3N && (*K3N)->TryGetObjectField(N.Id, KN))
			{
				const TSharedPtr<FJsonObject>* Kk = nullptr;
				if ((*KN)->TryGetObjectField(TEXT("home"), Kk)) MergeKit(N.Kits.Home, *Kk, N.Id + TEXT(" kits3 home"));
				if ((*KN)->TryGetObjectField(TEXT("away"), Kk)) MergeKit(N.Kits.Away, *Kk, N.Id + TEXT(" kits3 away"));
			}
			if (KAN && (*KAN)->TryGetObjectField(N.Id, KN))
			{
				const TSharedPtr<FJsonObject>* Kk = nullptr;
				if ((*KN)->TryGetObjectField(TEXT("away"), Kk)) MergeKit(N.Kits.Away, *Kk, N.Id + TEXT(" away23"));
			}
			O->TryGetStringField(TEXT("group"), N.Group); O->TryGetStringField(TEXT("formation"), N.Formation);
			N.Rating = O->GetIntegerField(TEXT("rating")); N.FirstSticker = O->GetIntegerField(TEXT("first_sticker"));
			N.Stadium = N.Id;
			PFEdit::ApplyNation(N);
			C.Add(N);
		}
		UE_LOG(LogPF, Verbose, TEXT("PF nations loaded: %d"), C.Num());
	}

	const FPFClub* FindNation(const FString& Id)
	{
		for (const FPFClub& N : Nations()) if (N.Id == Id) return &N;
		return nullptr;
	}

	static bool ApplyLeagues(TArray<FPFLeague>& Ls, const TSharedPtr<FJsonObject>& J, bool bMod)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!J.IsValid() || (!J->TryGetArrayField(TEXT("leagues"), Arr) && !J->TryGetArrayField(TEXT("items"), Arr))) return false;
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const TSharedPtr<FJsonObject>* O; FString Id;
			if (!V->TryGetObject(O) || !(*O)->TryGetStringField(TEXT("id"), Id)) continue;
			FPFLeague* Lg = Ls.FindByPredicate([&Id](const FPFLeague& X) { return X.Id.Equals(Id, ESearchCase::IgnoreCase); });
			if (!Lg) { UE_LOG(LogPF, Warning, TEXT("PF leagues.json: no league %s (L1..L4) - ignored"), *Id); continue; }
			FString S;
			if ((*O)->TryGetStringField(TEXT("name"), S)) { S.TrimStartAndEndInline(); if (S.Len() >= 1 && S.Len() <= 32) Lg->Name = S; else UE_LOG(LogPF, Warning, TEXT("PF leagues.json %s: name must be 1 to 32 characters"), *Id); }
			if ((*O)->TryGetStringField(TEXT("short"), S)) { S.TrimStartAndEndInline(); if (S.Len() >= 1 && S.Len() <= 6) Lg->Short = S.ToUpper(); }
			if ((*O)->TryGetStringField(TEXT("emblem"), S) && !S.IsEmpty())
			{
				if (!bMod) Lg->Emblem = S;
				else { FString Why; const FString Abs = ModImage(TEXT("Leagues"), S); if (ValidBadge(Abs, Why)) Lg->Emblem = Abs; else UE_LOG(LogPF, Warning, TEXT("PF mod leagues.json %s: emblem %s: %s"), *Id, *S, *Why); }
			}
		}
		return true;
	}

	const TArray<FPFLeague>& Leagues()
	{
		static TArray<FPFLeague> L;
		if (L.Num()) return L;
		static const TCHAR* Def[] = { TEXT("Premier Division"), TEXT("The Championship"), TEXT("League One"), TEXT("League Two") };
		for (int32 i = 0; i < 4; ++i) L.Add({ FString::Printf(TEXT("L%d"), i + 1), Def[i], FString::Printf(TEXT("L%d"), i + 1), FString::Printf(TEXT("GameData/Leagues/L%d.png"), i + 1) });
		ApplyLeagues(L, PF::LoadJson(TEXT("GameData/Leagues/leagues.json")), false);
		const FString Mod = ModsDir() / TEXT("leagues.json");
		if (FPaths::FileExists(Mod) && !ApplyLeagues(L, PF::LoadJson(Mod), true)) UE_LOG(LogPF, Warning, TEXT("PF mod leagues.json could not be read - using the shipped league names"));
		for (FPFLeague& Lg : L)
		{
			const FString E = ModsDir() / TEXT("Leagues") / (Lg.Id + TEXT(".png"));
			FString Why;
			if (FPaths::FileExists(E)) { if (ValidBadge(E, Why)) Lg.Emblem = E; else UE_LOG(LogPF, Warning, TEXT("PF mod Leagues/%s.png: %s"), *Lg.Id, *Why); }
		}
		return L;
	}

	// ---- starting squads
	bool ParseRole(const FString& In, EPFRole& R)
	{
		const FString S = In.TrimStartAndEnd().ToUpper();
		static const TCHAR* GK[] = { TEXT("GK"), TEXT("G"), TEXT("GOALKEEPER"), TEXT("KEEPER") };
		static const TCHAR* DF[] = { TEXT("DEF"), TEXT("D"), TEXT("DF"), TEXT("DEFENDER"), TEXT("CB"), TEXT("LB"), TEXT("RB"), TEXT("FB"), TEXT("WB") };
		static const TCHAR* MF[] = { TEXT("MID"), TEXT("M"), TEXT("MF"), TEXT("MIDFIELDER"), TEXT("CM"), TEXT("LM"), TEXT("RM"), TEXT("DM"), TEXT("AM") };
		static const TCHAR* FW[] = { TEXT("FWD"), TEXT("F"), TEXT("FW"), TEXT("FORWARD"), TEXT("STRIKER"), TEXT("ST"), TEXT("CF"), TEXT("ATT"), TEXT("LW"), TEXT("RW") };
		for (const TCHAR* X : GK) if (S == X) { R = EPFRole::GK; return true; }
		for (const TCHAR* X : DF) if (S == X) { R = EPFRole::DEF; return true; }
		for (const TCHAR* X : MF) if (S == X) { R = EPFRole::MID; return true; }
		for (const TCHAR* X : FW) if (S == X) { R = EPFRole::FWD; return true; }
		return false;
	}

	static bool ParseSquad(const FString& Path, const FString& ClubId, int32 BaseOvr, FPFSquadFile& Out, FString& Why)
	{
		Out = FPFSquadFile();
		TSharedPtr<FJsonObject> J = PF::LoadJson(Path);
		if (!J.IsValid()) { Why = TEXT("could not be read (check the JSON: commas, quotes, brackets)"); return false; }
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!J->TryGetArrayField(TEXT("players"), Arr) && !J->TryGetArrayField(TEXT("items"), Arr)) { Why = TEXT("has no \"players\" list"); return false; }
		Out.Formation = TEXT("4-4-2");
		FString Fm;
		if (J->TryGetStringField(TEXT("formation"), Fm))
		{
			Fm.TrimStartAndEndInline();
			if (PFTactics::FindForm(Fm)) Out.Formation = Fm;
			else UE_LOG(LogPF, Warning, TEXT("PF squad %s: formation %s unknown (4-4-2, 4-3-3, 5-3-2, 3-5-2, 4-5-1, 4-2-3-1, 4-3-1-2, 3-4-3, 5-4-1)"), *ClubId, *Fm);
		}
		struct FStatKey { const TCHAR* Key; uint8 FPFStats::* M; };
		static const FStatKey Keys[] = { { TEXT("pace"), &FPFStats::Pace }, { TEXT("accel"), &FPFStats::Accel }, { TEXT("agility"), &FPFStats::Agility }, { TEXT("control"), &FPFStats::Control },
			{ TEXT("passing"), &FPFStats::Passing }, { TEXT("shooting"), &FPFStats::Shooting }, { TEXT("heading"), &FPFStats::Heading }, { TEXT("tackling"), &FPFStats::Tackling },
			{ TEXT("positioning"), &FPFStats::Positioning }, { TEXT("reactions"), &FPFStats::Reactions }, { TEXT("stamina"), &FPFStats::Stamina }, { TEXT("keeping"), &FPFStats::Keeping } };
		int32 Skipped = 0, Keepers = 0;
		for (int32 i = 0; i < Arr->Num(); ++i)
		{
			const TSharedPtr<FJsonObject>* O;
			if (!(*Arr)[i]->TryGetObject(O)) { Skipped++; continue; }
			FPFSquadPlayer P;
			FString Pos;
			(*O)->TryGetStringField(TEXT("name"), P.Name); P.Name.TrimStartAndEndInline();
			if (P.Name.IsEmpty() || P.Name.Len() > 32) { UE_LOG(LogPF, Warning, TEXT("PF squad %s player %d: name must be 1 to 32 characters - skipped"), *ClubId, i + 1); Skipped++; continue; }
			if (!(*O)->TryGetStringField(TEXT("position"), Pos) || !ParseRole(Pos, P.Role)) { UE_LOG(LogPF, Warning, TEXT("PF squad %s %s: position \"%s\" must be GK, DEF, MID or FWD - skipped"), *ClubId, *P.Name, *Pos); Skipped++; continue; }
			double D = 0;
			if ((*O)->TryGetNumberField(TEXT("age"), D)) P.Age = FMath::Clamp(FMath::RoundToInt(D), 15, 45);
			if ((*O)->TryGetNumberField(TEXT("number"), D)) P.Number = FMath::Clamp(FMath::RoundToInt(D), 0, 99);
			if ((*O)->TryGetNumberField(TEXT("potential"), D)) P.Potential = FMath::Clamp(FMath::RoundToInt(D), 1, 99);
			(*O)->TryGetStringField(TEXT("nationality"), P.Nationality);
			const TSharedPtr<FJsonObject>* St = nullptr;
			const bool bStats = (*O)->TryGetObjectField(TEXT("stats"), St);
			// the level missing stats are rolled around: "overall", else the mean of the given outfield stats, else the club's level
			int32 Ovr = BaseOvr;
			if ((*O)->TryGetNumberField(TEXT("overall"), D)) Ovr = FMath::Clamp(FMath::RoundToInt(D), 1, 99);
			else if (bStats)
			{
				int32 Sum = 0, N = 0;
				for (const FStatKey& K : Keys) if (FCString::Strcmp(K.Key, TEXT("keeping")) != 0 && (*St)->TryGetNumberField(K.Key, D)) { Sum += FMath::Clamp(FMath::RoundToInt(D), 1, 99); N++; }
				if (N) Ovr = Sum / N;
			}
			PF::FRng R(uint64(GetTypeHash(ClubId + P.Name)) * 2654435761ull + 11);
			P.Stats = RollStats(R, Ovr, P.Role);
			if (bStats) for (const FStatKey& K : Keys) if ((*St)->TryGetNumberField(K.Key, D)) P.Stats.*K.M = (uint8)FMath::Clamp(FMath::RoundToInt(D), 1, 99);
			if (P.Role == EPFRole::GK) Keepers++;
			Out.Players.Add(P);
			if (Out.Players.Num() >= 40) { UE_LOG(LogPF, Warning, TEXT("PF squad %s: only the first 40 players are used"), *ClubId); break; }
		}
		if (Out.Players.Num() < 11 || Keepers < 1) { Why = FString::Printf(TEXT("needs 11+ valid players with a GK (has %d, %d keepers, %d skipped)"), Out.Players.Num(), Keepers, Skipped); return false; }
		return true;
	}

	bool LoadSquad(const FString& ClubId, int32 BaseOvr, FPFSquadFile& Out)
	{
		FString Why;
		const FString Mod = ModsDir() / TEXT("Squads") / (ClubId + TEXT(".json"));
		if (FPaths::FileExists(Mod))
		{
			if (ParseSquad(Mod, ClubId, BaseOvr, Out, Why)) { Out.Source = TEXT("mod"); return true; }
			UE_LOG(LogPF, Warning, TEXT("PF mod Squads/%s.json %s - using the shipped squad"), *ClubId, *Why);
		}
		const FString Def = FString::Printf(TEXT("GameData/Squads/%s.json"), *ClubId);
		if (FPaths::FileExists(PF::DataPath(Def)))
		{
			if (ParseSquad(Def, ClubId, BaseOvr, Out, Why)) { Out.Source = TEXT("shipped"); return true; }
			UE_LOG(LogPF, Warning, TEXT("PF squad %s %s"), *Def, *Why);
		}
		return false;
	}

	// v0.19.5 -pflongnames=N (a test): every man gets a name of N letters, to see that stickers, boxes and shirts hold it
	static void TestNames(FPFSquadFile& Out)
	{
		static int32 Nl = -1; if (Nl < 0) { Nl = 0; FParse::Value(FCommandLine::Get(), TEXT("pflongnames="), Nl); }
		if (Nl < 1) return;
		static const TCHAR* Parts[] = { TEXT("Montgomery"), TEXT("Wolfeschlegel"), TEXT("Hautefeuille"), TEXT("Brandenburg"), TEXT("Ximenez"), TEXT("Kwiatkowski"), TEXT("Van Der Meer"), TEXT("Pontevecchio") };
		for (int32 i = 0; i < Out.Players.Num(); ++i)
		{
			// (v0.20: whole words, the last one the length that is left: cut words looked like a fault of the boxes)
			static const TCHAR* Ends[] = { TEXT(""), TEXT(""), TEXT("Xi"), TEXT("Moe"), TEXT("Wang"), TEXT("Gomez"), TEXT("Wimmer"), TEXT("Hofmann"), TEXT("Hoffmann"), TEXT("Schneider"), TEXT("Montgomery"), TEXT("Brandenburg"), TEXT("Hautefeuille"), TEXT("Wolfeschlegel"), TEXT("Brandenburg-Xi"), TEXT("Brandenburg-Moe") };
			FString S; for (int32 k = 0; S.Len() < Nl; ++k)
			{
				const FString Wd = Parts[(i + k * 3) % UE_ARRAY_COUNT(Parts)]; const int32 Left = Nl - S.Len() - (k ? 1 : 0);
				if (k) S += (i % 2) ? TEXT("-") : TEXT(" ");
				if (Wd.Len() <= Left - 3 || Wd.Len() == Left) S += Wd; else S += Left < 2 ? TEXT("O") : Ends[FMath::Min(Left, 15)];
			}
			S = S.Left(Nl);
			Out.Players[i].Name = FString::Printf(TEXT("%c. %s"), TEXT('A') + i % 26, *S); Out.Players[i].Shirt.Reset();
		}
	}
	static bool LoadNationSquad0(const FString& Id, FPFSquadFile& Out);
	bool LoadNationSquad(const FString& Id, FPFSquadFile& Out) { const bool b = LoadNationSquad0(Id, Out); if (b) TestNames(Out); return b; }
	static bool LoadNationSquad1(const FString& Id, FPFSquadFile& Out);
	// v0.26 squadcache26: a squad is read from the disk once, and again only when an edit or its mod file changed (Play Now, the
	// main menu and the editor read and parsed two or three of them every picture)
	static bool LoadNationSquad0(const FString& Id, FPFSquadFile& Out)
	{
		static const bool bOn = PF::Ship(TEXT("squadcache26")); if (!bOn || !IsInGameThread()) return LoadNationSquad1(Id, Out);
		struct FKept { FPFSquadFile Sq; FDateTime Mod; double At = 0.; bool bOk = false; }; static TMap<FString, FKept> Kept; static int32 Ver = -1;
		if (Ver != PFEdit::Version()) { Kept.Reset(); Ver = PFEdit::Version(); }
		const double Now = FPlatformTime::Seconds(); const FString Mod = ModsDir() / TEXT("Nations") / (Id + TEXT(".json")); FKept* K = Kept.Find(Id);
		if (K && Now - K->At > 1.) { K->At = Now; if (IFileManager::Get().GetTimeStamp(*Mod) != K->Mod) K = nullptr; }
		if (!K) { FKept& New = Kept.Add(Id); New.Sq = FPFSquadFile(); New.Mod = IFileManager::Get().GetTimeStamp(*Mod); New.At = Now; New.bOk = LoadNationSquad1(Id, New.Sq); K = &New; }
		Out = K->Sq; return K->bOk;
	}
	static bool LoadNationSquad1(const FString& Id, FPFSquadFile& Out)
	{
		const FPFClub* N = FindNation(Id);
		const int32 Ovr = N ? N->Rating : 70;
		FString Why;
		const FString Mod = ModsDir() / TEXT("Nations") / (Id + TEXT(".json"));
		if (FPaths::FileExists(Mod))
		{
			if (ParseSquad(Mod, Id, Ovr, Out, Why)) { Out.Source = TEXT("mod"); PFEdit::ApplySquad(Id, Out); return true; }
			UE_LOG(LogPF, Warning, TEXT("PF mod Nations/%s.json %s - using the shipped squad"), *Id, *Why);
		}
		if (!ParseSquad(FString::Printf(TEXT("GameData/Nations/squads/%s.json"), *Id), Id, Ovr, Out, Why)) return false;
		// v0.19: the shape it really played in, unless an edit says otherwise
		static const bool bTac = PF::Ship(TEXT("tactics19")); if (const TCHAR* Sh = bTac ? PFTactics::ShapeOf(Id) : nullptr) { Out.Formation = Sh; Out.bShape = true; }
		const FString F0 = Out.Formation;
		PFEdit::ApplySquad(Id, Out); if (Out.Formation != F0) Out.bShape = false;
		return true;
	}

	FPFTeamSetup NationTeam(const FPFClub& N)
	{
		FPFTeamSetup T;
		T.Name = N.Name; T.Short = N.Short; T.BadgePath = N.Badge; T.Kit = N.Kits.Home; T.KeeperKit = N.Kits.Keeper1;
		T.ClubSlug = N.Id; T.Figure = N.Id;
		FPFSquadFile Sq;
		if (!LoadNationSquad(N.Id, Sq)) { UE_LOG(LogPF, Warning, TEXT("PF nation %s has no squad"), *N.Id); return T; }
		// v0.19: three at the back: the wing-backs are its full-backs (picked as a back five, then moved up)
		const bool bThree = Sq.bShape && Sq.Formation == TEXT("3-5-2"); const FString PickF = bThree ? FString(TEXT("5-3-2")) : Sq.Formation;
		const TArray<FVector2D> Slots = FormationSlots(PickF);
		const TArray<EPFRole> Roles = FormationRoles(PickF);
		T.Formation = Sq.Formation;
		TSet<int32> Used;
		for (int32 i = 0; i < 11; ++i)
		{
			int32 Pick = -1;
			for (int32 k = 0; k < Sq.Players.Num() && Pick < 0; ++k) if (!Used.Contains(k) && Sq.Players[k].Role == Roles[i]) Pick = k;
			for (int32 k = 0; k < Sq.Players.Num() && Pick < 0; ++k) if (!Used.Contains(k) && (Sq.Players[k].Role == EPFRole::GK) == (Roles[i] == EPFRole::GK)) Pick = k;
			for (int32 k = 0; k < Sq.Players.Num() && Pick < 0; ++k) if (!Used.Contains(k)) Pick = k;
			Used.Add(Pick);
			const FPFSquadPlayer& S = Sq.Players[Pick];
			FPFPlayerSetup P;
			P.Name = S.Name; P.Number = S.Number > 0 ? S.Number : i + 1; P.Role = Roles[i]; P.Slot = Slots[i]; P.Stats = S.Stats; P.Sprite = N.Id; P.Shirt = S.Shirt; P.Portrait = FString::Printf(TEXT("%s_%d"), *N.Id, Pick + 1);
			T.XI.Add(P);
		}
		if (bThree) FPFMatch::Reform(T.XI, Sq.Formation);
		static const bool bTac = PF::Ship(TEXT("tactics19"));
		if (bTac) PFTactics::OfNation(N.Id, T);   // v0.19: the way they play and what each man is told
		return T;
	}

	void DressTeams(FPFMatchSetup& S, const FPFKitSet& H, const FPFKitSet& A)
	{
		// only two sets of shirts are drawn per nation, so the third, generated kit of AwayKitFor is never used here: the away
		// side keeps whichever of its two is further from the home shirt
		S.Home.Kit = H.Home; S.Home.bAwayKit = false;
		auto D = [](const FLinearColor& X, const FLinearColor& Y) { return FMath::Abs(X.R - Y.R) + FMath::Abs(X.G - Y.G) + FMath::Abs(X.B - Y.B); };
		const bool b1 = KitsClash(H.Home, A.Home), b2 = KitsClash(H.Home, A.Away);
		S.Away.bAwayKit = b1 && (!b2 || D(H.Home.Shirt, A.Away.Shirt) > D(H.Home.Shirt, A.Home.Shirt));
		S.Away.Kit = S.Away.bAwayKit ? A.Away : A.Home;
		// v0.17 kits2: a striped or chequered home shirt (Paraguay, Croatia) can clash with both of the visitors' kits; then
		// the home side changes instead (only behind -pfkits2, so the game without it dresses every match as before)
		static const bool bKits2 = PF::Ship(TEXT("kits2"));
		if (bKits2 && b1 && b2 && !KitsClash(H.Away, A.Home)) { S.Home.Kit = H.Away; S.Home.bAwayKit = true; S.Away.Kit = A.Home; S.Away.bAwayKit = false; }
		// test only: -pfbothaway puts both sides in their away kits, to film them
		static const bool bBoth = FParse::Param(FCommandLine::Get(), TEXT("pfbothaway"));
		if (bBoth) { S.Home.Kit = H.Away; S.Away.Kit = A.Away; S.Home.bAwayKit = S.Away.bAwayKit = true; }
		S.Home.KeeperKit = H.Keeper1; S.Away.KeeperKit = A.Keeper1;
		DressKeepers(S);
	}

	// v0.20 (play test: Mexico's keeper in orange against the Netherlands): a keeper whose shirt is the colour of either side's
	// men borrows another nation's keeper shirt, the one furthest from everything on the pitch
	void DressKeepers(FPFMatchSetup& S)
	{
		static const bool bOn = PF::Ship(TEXT("gkshirt20")); if (!bOn) return;
		auto D = [](const FLinearColor& X, const FLinearColor& Y) { return FMath::Abs(X.R - Y.R) + FMath::Abs(X.G - Y.G) + FMath::Abs(X.B - Y.B); };
		for (int32 t = 0; t < 2; ++t)
		{
			FPFTeamSetup& T = t ? S.Away : S.Home; const FPFTeamSetup& O = t ? S.Home : S.Away;
			if (!T.KeeperFigure.IsEmpty()) { if (const FPFClub* Own = FindNation(T.Figure)) T.KeeperKit = Own->Kits.Keeper1; T.KeeperFigure.Reset(); }
			auto Bad = [&](const FPFKit& K) { return KitsClash(K, O.Kit) || KitsClash(K, T.Kit); };
			if (!Bad(T.KeeperKit)) continue;
			float Best = -1.f; const FPFClub* Pick = nullptr;
			UE_LOG(LogPF, Verbose, TEXT("PF keeper shirt: %s v %s"), *T.Figure, *O.Figure);
			for (const FPFClub& N : Nations())
			{
				if (Bad(N.Kits.Keeper1)) continue;
				const float V = FMath::Min3(D(N.Kits.Keeper1.Shirt, O.Kit.Shirt), D(N.Kits.Keeper1.Shirt, T.Kit.Shirt), D(N.Kits.Keeper1.Shirt, O.KeeperKit.Shirt) + 0.4f);
				if (V > Best) { Best = V; Pick = &N; }
			}
			if (Pick) { T.KeeperKit = Pick->Kits.Keeper1; T.KeeperFigure = Pick->Id; }
		}
	}

	static TArray<FString> ListSprites(const TCHAR* Prefix)
	{
		TArray<FString> Files, Out;
		IFileManager::Get().FindFiles(Files, *PF::DataPath(TEXT("GameData/Sprites/*.json")), true, false);
		for (const FString& F : Files) if (F.StartsWith(Prefix)) Out.Add(FPaths::GetBaseFilename(F));
		Out.Sort();
		return Out;
	}
	const TArray<FString>& OutfieldSprites() { static TArray<FString> S = ListSprites(TEXT("O")); return S; }
	const TArray<FString>& KeeperSprites() { static TArray<FString> S = ListSprites(TEXT("K")); return S; }

	FString RandomName(PF::FRng& R, bool bFull)
	{
		static const TCHAR* First[] = { TEXT("Alan"), TEXT("Barry"), TEXT("Craig"), TEXT("Darren"), TEXT("Danny"), TEXT("Gary"), TEXT("Gareth"), TEXT("Jamie"), TEXT("Jermaine"), TEXT("Kieran"),
			TEXT("Lee"), TEXT("Marcus"), TEXT("Neil"), TEXT("Paul"), TEXT("Rob"), TEXT("Ryan"), TEXT("Scott"), TEXT("Shaun"), TEXT("Steve"), TEXT("Tom"), TEXT("Wayne"), TEXT("Ade"),
			TEXT("Kofi"), TEXT("Luis"), TEXT("Marek"), TEXT("Nico"), TEXT("Olly"), TEXT("Rio"), TEXT("Sol"), TEXT("Tony"), TEXT("Zak"), TEXT("Callum"), TEXT("Dean"), TEXT("Ellis"), TEXT("Femi"),
			TEXT("Harvey"), TEXT("Ian"), TEXT("Jonjo"), TEXT("Kev"), TEXT("Lenny"), TEXT("Mo"), TEXT("Nathan"), TEXT("Phil"), TEXT("Reece"), TEXT("Stuart"), TEXT("Theo"), TEXT("Vince"), TEXT("Wes") };
		// v0.10.3 (play test E03: "Petrov, Vidic, Pickering, Rowntree and Underhill appear for nearly every club ... Vidic is a
		// real player's name"): real footballers' surnames are out (Vidic, Petrov, Bellamy, Costa, Rossi) and the pool is about
		// twice as big (fictional, mostly northern English); FriendlyTeam draws each club's names from its own seed
		static const TCHAR* Last[] = { TEXT("Ashworth"), TEXT("Bramley"), TEXT("Calloway"), TEXT("Danbury"), TEXT("Ellison"), TEXT("Fenwick"), TEXT("Gristwood"), TEXT("Hartigan"), TEXT("Ingleby"),
			TEXT("Jessop"), TEXT("Kettering"), TEXT("Lomax"), TEXT("Marlow"), TEXT("Netherton"), TEXT("Okafor"), TEXT("Pemberton"), TEXT("Quarmby"), TEXT("Rowntree"), TEXT("Sowerby"), TEXT("Thwaite"),
			TEXT("Underhill"), TEXT("Varley"), TEXT("Whitlock"), TEXT("Yardley"), TEXT("Ashcroft"), TEXT("Crowther"), TEXT("Dunmore"), TEXT("Eastwood"), TEXT("Fairclough"),
			TEXT("Garside"), TEXT("Holroyd"), TEXT("Illingworth"), TEXT("Kenyon"), TEXT("Lister"), TEXT("Mensah"), TEXT("Norcross"), TEXT("Oduya"), TEXT("Pickering"), TEXT("Radcliffe"),
			TEXT("Shacklock"), TEXT("Tranter"), TEXT("Walmsley"), TEXT("Adeyemi"), TEXT("Brennan"), TEXT("Duffy"), TEXT("Haddock"), TEXT("Kowalski"), TEXT("Lindqvist"),
			TEXT("Mbeki"), TEXT("Novak"), TEXT("O'Rourke"), TEXT("Sandoval"), TEXT("Tiernan"), TEXT("Wainwright"), TEXT("Akinola"), TEXT("Byrne"),
			TEXT("Ackroyd"), TEXT("Allerton"), TEXT("Appleyard"), TEXT("Birtwistle"), TEXT("Blenkinsop"), TEXT("Bottomley"), TEXT("Brearley"), TEXT("Cawthorne"), TEXT("Clegg"),
			TEXT("Cottam"), TEXT("Dewhurst"), TEXT("Drabble"), TEXT("Entwistle"), TEXT("Fothergill"), TEXT("Gaukroger"), TEXT("Greenhalgh"), TEXT("Haworth"), TEXT("Hepworth"),
			TEXT("Horsfall"), TEXT("Ibbotson"), TEXT("Kershaw"), TEXT("Lightfoot"), TEXT("Lumb"), TEXT("Midgley"), TEXT("Mottram"), TEXT("Murgatroyd"), TEXT("Nuttall"),
			TEXT("Oldroyd"), TEXT("Ormerod"), TEXT("Pilling"), TEXT("Pollard"), TEXT("Quayle"), TEXT("Ramsbottom"), TEXT("Rishworth"), TEXT("Scargill"), TEXT("Sutcliffe"),
			TEXT("Tattersall"), TEXT("Thistlethwaite"), TEXT("Turton"), TEXT("Uttley"), TEXT("Wadsworth"), TEXT("Whiteley"), TEXT("Wolstenholme"), TEXT("Ackerley"), TEXT("Bancroft"),
			TEXT("Crabtree"), TEXT("Fawcett"), TEXT("Gledhill"), TEXT("Halliwell"), TEXT("Holgate"), TEXT("Inskip"), TEXT("Jowett"), TEXT("Kitching"), TEXT("Mellor"),
			TEXT("Naylor"), TEXT("Ogden"), TEXT("Priestley"), TEXT("Raistrick"), TEXT("Sedgwick"), TEXT("Shuttleworth"), TEXT("Thackray"), TEXT("Adewale"), TEXT("Balogun"),
			TEXT("Mwangi"), TEXT("Osei"), TEXT("Quigley"), TEXT("Rourke"), TEXT("Tolan"), TEXT("Varga"), TEXT("Zelenko") };
		const FString L = Last[R.Int(UE_ARRAY_COUNT(Last))];
		const FString F = First[R.Int(UE_ARRAY_COUNT(First))];
		return bFull ? F + TEXT(" ") + L : FString::Printf(TEXT("%c. %s"), F[0], *L);
	}

	FPFStats RollStats(PF::FRng& R, int32 Ovr, EPFRole Role)
	{
		auto S = [&](float Bias) { return (uint8)FMath::Clamp(FMath::RoundToInt(Ovr + Bias + R.Gauss() * 8.f), 1, 99); };
		FPFStats St;
		const bool bGK = Role == EPFRole::GK, bDef = Role == EPFRole::DEF, bFwd = Role == EPFRole::FWD;
		St.Pace = S(bFwd ? 5 : bGK ? -15 : 0); St.Accel = S(bFwd ? 5 : bGK ? -10 : 0); St.Agility = S(0); St.Control = S(bDef ? -6 : 3);
		St.Passing = S(Role == EPFRole::MID ? 6 : 0); St.Shooting = S(bFwd ? 9 : bDef ? -12 : bGK ? -30 : 0); St.Heading = S(bDef ? 6 : 0);
		St.Tackling = S(bDef ? 10 : bFwd ? -14 : bGK ? -25 : 0); St.Positioning = S(0); St.Reactions = S(0); St.Stamina = S(0);
		St.Keeping = bGK ? S(8) : (uint8)FMath::Clamp(R.Int(15) + 1, 1, 99);
		return St;
	}

	// v0.19: the formations are PFTactics::Forms (nine of them); anything unknown plays 4-4-2
	TArray<FVector2D> FormationSlots(const FString& F) { const PFTactics::FForm* X = PFTactics::FindForm(F); return X ? X->Slots : PFTactics::Forms()[0].Slots; }
	TArray<EPFRole> FormationRoles(const FString& F) { const PFTactics::FForm* X = PFTactics::FindForm(F); return X ? X->Roles : PFTactics::Forms()[0].Roles; }

	bool KitsClash(const FPFKit& A, const FPFKit& B)
	{
		// v0.9 bug fix: a striped (hooped, halved) shirt reads as both its colours, so black-with-white-stripes against
		// white-with-black-stripes clashes even though the base shirt colours are far apart
		auto D = [](const FLinearColor& X, const FLinearColor& Y) { return FMath::Abs(X.R - Y.R) + FMath::Abs(X.G - Y.G) + FMath::Abs(X.B - Y.B); };
		if (D(A.Shirt, B.Shirt) < 0.45f) return true;
		// v0.10.5 (play test B11: Barnet's black against Chelsea's royal blue drew as two sets of dark silhouettes): two dark
		// shirts clash however far apart their hues are; on the pitch they only read by brightness
		auto Lum = [](const FLinearColor& X) { return 0.299f * X.R + 0.587f * X.G + 0.114f * X.B; };
		if (Lum(A.Shirt) < 0.36f && Lum(B.Shirt) < 0.36f && FMath::Abs(Lum(A.Shirt) - Lum(B.Shirt)) < 0.22f) return true;
		if (A.Pattern != 0 && B.Pattern != 0 && D(A.Shirt, B.Trim) < 0.45f && D(A.Trim, B.Shirt) < 0.45f) return true;
		// v0.17 kits2 (-pfkits2 only): two patterned shirts that share a light colour read alike on the pitch (Argentina's
		// sky-and-white stripes against Croatia's red-and-white checks)
		static const bool bKits2 = PF::Ship(TEXT("kits2"));
		auto Shared = [&](const FLinearColor& X, const FLinearColor& Y) { return D(X, Y) < 0.45f && Lum(X) > 0.5f; };
		if (bKits2 && A.Pattern != 0 && B.Pattern != 0 && (Shared(A.Shirt, B.Trim) || Shared(A.Trim, B.Shirt) || Shared(A.Trim, B.Trim))) return true;
		// v0.19.2: pale stripes against a plain pale shirt (Argentina's sky and white against England's white) read alike whatever the shorts
		auto Pale = [&](const FPFKit& X, const FPFKit& Y) { return X.Pattern != 0 && Lum(X.Shirt) > 0.5f && Lum(X.Trim) > 0.5f && Lum(Y.Shirt) > 0.5f && FMath::Min(D(X.Trim, Y.Shirt), D(X.Shirt, Y.Shirt)) < 0.45f; };
		if (Pale(A, B) || Pale(B, A)) return true;
		if (A.Pattern != 0 && D(A.Trim, B.Shirt) < 0.45f && D(A.Shorts, B.Shorts) < 0.45f) return true;
		if (B.Pattern != 0 && D(B.Trim, A.Shirt) < 0.45f && D(A.Shorts, B.Shorts) < 0.45f) return true;
		return false;
	}

	FPFKit AwayKitFor(const FPFKit& HomeKit, const FPFKitSet& AwayKits, bool& bAwayKit)
	{
		bAwayKit = false;
		if (!KitsClash(HomeKit, AwayKits.Home)) return AwayKits.Home;
		bAwayKit = true;
		if (!KitsClash(HomeKit, AwayKits.Away)) return AwayKits.Away;
		auto D = [](const FLinearColor& X, const FLinearColor& Y) { return FMath::Abs(X.R - Y.R) + FMath::Abs(X.G - Y.G) + FMath::Abs(X.B - Y.B); };
		static const FLinearColor Cand[] = { FLinearColor(0.95f, 0.95f, 0.93f), FLinearColor(0.98f, 0.82f, 0.12f), FLinearColor(0.80f, 0.10f, 0.12f),
			FLinearColor(0.45f, 0.72f, 0.95f), FLinearColor(0.08f, 0.08f, 0.10f), FLinearColor(0.10f, 0.55f, 0.25f), FLinearColor(0.95f, 0.45f, 0.10f) };
		FLinearColor Best = Cand[0]; float BestD = -1.f;
		for (const FLinearColor& Cc : Cand)
		{
			const float Dd = FMath::Min(D(Cc, HomeKit.Shirt), HomeKit.Pattern != 0 ? D(Cc, HomeKit.Trim) : 9.f);
			if (Dd > BestD) { BestD = Dd; Best = Cc; }
		}
		FPFKit K;
		K.Shirt = Best; K.Pattern = 0;
		K.Trim = D(Best, FLinearColor::White) < 0.6f ? FLinearColor(0.08f, 0.08f, 0.10f) : FLinearColor(0.95f, 0.95f, 0.93f);
		K.Shorts = D(Best, HomeKit.Shorts) < 0.45f ? K.Trim : Best;
		K.Socks = K.Shorts;
		return K;
	}

	FPFTeamSetup FriendlyTeam(const FPFClub& C, bool bAwayKit, uint64 Seed)
	{
		PF::FRng R(Seed);
		FPFTeamSetup T;
		T.Name = C.Name; T.Short = C.Short; T.BadgePath = C.Badge;
		T.Kit = bAwayKit ? C.Kits.Away : C.Kits.Home;
		T.KeeperKit = C.Kits.Keeper1;
		T.ClubSlug = C.Slug; T.bAwayKit = bAwayKit;
		const TArray<FVector2D> Slots = FormationSlots(TEXT("4-4-2"));
		const TArray<EPFRole> Roles = FormationRoles(TEXT("4-4-2"));
		const int32 Base = 46 + C.Tier * 6;    // tier 1 ~52, tier 5 ~76
		const TArray<FString>& OS = OutfieldSprites();
		const TArray<FString>& KS = KeeperSprites();
		// v0.10.3 (play test E03): the names come from the club's own seed (the same squad names every match; no surname twice
		// in the squad), not the match's (which gave every club the same few); FPFMatch::Init keeps them unique across both sides
		PF::FRng NameR(uint64(GetTypeHash(C.Slug.IsEmpty() ? C.Name : C.Slug)) * 2654435761ull + 97);
		T.bGenNames = true;
		TSet<FString> Used;
		auto Sur = [](const FString& N) { FString L, R; return N.Split(TEXT(" "), &L, &R, ESearchCase::IgnoreCase, ESearchDir::FromEnd) ? R : N; };
		for (int32 i = 0; i < 11; ++i)
		{
			FPFPlayerSetup P;
			P.Role = Roles[i]; P.Slot = Slots[i]; P.Number = i + 1;
			P.Name = RandomName(NameR);
			for (int32 k = 0; k < 40 && Used.Contains(Sur(P.Name)); ++k) P.Name = RandomName(NameR);
			Used.Add(Sur(P.Name));
			P.Stats = RollStats(R, Base + R.Int(25) - 12, P.Role);   // v0.9.2: a real spread inside a squad (+-12)
			P.Sprite = P.Role == EPFRole::GK ? (KS.Num() ? KS[R.Int(KS.Num())] : (OS.Num() ? OS[0] : TEXT("O01"))) : (OS.Num() ? OS[R.Int(OS.Num())] : TEXT("O01"));
			T.XI.Add(P);
		}
		return T;
	}
}
