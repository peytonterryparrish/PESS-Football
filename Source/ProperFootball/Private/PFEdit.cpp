#include "PFEdit.h"
#include "PFTactics.h"
#include "PFWorld.h"
#include "PFCore.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Base64.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

namespace PFEdit
{
	static TSharedPtr<FJsonObject> Lay[2];   // 0 Mods/coupe98.json, 1 the editor's own
	static bool bLoaded = false;
	static int32 Ver = 1;

	FString Dir()
	{
		static FString D;
		if (D.IsEmpty())
		{
			FString O;
			D = FParse::Value(FCommandLine::Get(), TEXT("pfedits="), O) && !O.IsEmpty() ? O : FPaths::ProjectSavedDir() / TEXT("Coupe98");
			D = FPaths::ConvertRelativePathToFull(D); FPaths::NormalizeDirectoryName(D);
		}
		return D;
	}
	int32 Version() { return Ver; }
	static FString ImgDir(int32 L) { return (L ? Dir() : PFWorld::ModsDir()) / TEXT("Images"); }

	static TSharedPtr<FJsonObject> ReadFile(const FString& File, FString& Why)
	{
		if (IFileManager::Get().FileSize(*File) > 128 * 1024 * 1024) { Why = TEXT("the file is bigger than 128 MB"); return nullptr; }
		FString S;
		if (!FFileHelper::LoadFileToString(S, *File)) { Why = TEXT("it can't be opened"); return nullptr; }
		TSharedPtr<FJsonObject> O;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(S), O) || !O.IsValid()) { Why = TEXT("it isn't valid JSON"); return nullptr; }
		FString F;
		if (!O->TryGetStringField(TEXT("format"), F) || F != TEXT("coupe98-mod")) { Why = TEXT("it isn't a Bonjour Football 98 mod file"); return nullptr; }
		return O;
	}

	static bool bShut26 = false;   // v0.26: the edits file is there and another program holds it: nothing is saved over it this time
	static void Load()
	{
		if (bLoaded) return;
		bLoaded = true;
		const FString F[2] = { PFWorld::ModsDir() / TEXT("coupe98.json"), Dir() / TEXT("edits.json") };
		for (int32 i = 0; i < 2; ++i)
		{
			Lay[i] = nullptr;
			const bool bThere = FPaths::FileExists(F[i]); if (!bThere && (i == 0 || (!FPaths::FileExists(F[i] + TEXT(".tmp")) && !FPaths::FileExists(F[i] + TEXT(".bak"))))) continue;
			FString Why; if (bThere) Lay[i] = ReadFile(F[i], Why); else Why = TEXT("is gone");
			if (i == 1 && bThere && !Lay[i].IsValid())
			{
				TArray<uint8> Raw; bool bOpen = false; for (int32 k = 0; k < 5 && !(bOpen = FFileHelper::LoadFileToArray(Raw, *F[i], FILEREAD_Silent)); ++k) FPlatformProcess::Sleep(0.05f);   // a virus scanner or a backup has it for a moment
				if (bOpen) Lay[i] = ReadFile(F[i], Why); else { bShut26 = true; UE_LOG(LogPF, Error, TEXT("PF edits: %s is there and cannot be read; nothing is saved over it this time"), *F[i]); }
			}
			if (i == 1 && !Lay[i].IsValid())   // v0.26: your edits do not load: kept aside, and the copy beside it is used (the editor writes the file again)
			{
				if (bThere && !bShut26) IFileManager::Get().Copy(*(Dir() / TEXT("edits_bad.json")), *F[i], true, true);
				for (const TCHAR* X : { TEXT(".tmp"), TEXT(".bak") }) { FString W2; if (!Lay[i].IsValid() && FPaths::FileExists(F[i] + X)) Lay[i] = ReadFile(F[i] + X, W2); }
				if (Lay[i].IsValid()) UE_LOG(LogPF, Warning, TEXT("PF edits: %s %s; the copy beside it was used"), *F[i], *Why);
			}
			if (Lay[i].IsValid()) { UE_LOG(LogPF, Log, TEXT("PF edits: %s read"), *F[i]); }
			else { UE_LOG(LogPF, Warning, TEXT("PF mod %s ignored: %s"), *F[i], *Why); }
		}
	}

	static TSharedPtr<FJsonObject> Node(int32 L, const FString& Path, bool bMake = false)
	{
		Load();
		if (!Lay[L].IsValid())
		{
			if (!bMake) return nullptr;
			Lay[L] = MakeShared<FJsonObject>(); Lay[L]->SetStringField(TEXT("format"), TEXT("coupe98-mod")); Lay[L]->SetNumberField(TEXT("version"), 1);
		}
		TSharedPtr<FJsonObject> O = Lay[L];
		TArray<FString> P; Path.ParseIntoArray(P, TEXT("/"));
		for (const FString& K : P)
		{
			const TSharedPtr<FJsonObject>* N = nullptr;
			if (O->TryGetObjectField(K, N) && N && N->IsValid()) { TSharedPtr<FJsonObject> Nx = *N; O = Nx; continue; }
			if (!bMake) return nullptr;
			TSharedPtr<FJsonObject> M = MakeShared<FJsonObject>(); O->SetObjectField(K, M); O = M;
		}
		return O;
	}

	// ------------------------------------------------------------------------------------------------ pictures
	bool ValidPicture(const FString& Abs, FString& Why)
	{
		if (!FPaths::FileExists(Abs)) { Why = TEXT("file not found"); return false; }
		const FString E = FPaths::GetExtension(Abs).ToLower();
		if (E != TEXT("png") && E != TEXT("jpg") && E != TEXT("jpeg")) { Why = TEXT("not a .png or .jpg"); return false; }
		if (IFileManager::Get().FileSize(*Abs) > 20 * 1024 * 1024) { Why = TEXT("bigger than 20 MB"); return false; }
		TArray<uint8> Raw; int32 W = 0, H = 0;
		if (!PF::ImageSize(Abs, W, H)) { Why = TEXT("not a readable picture"); return false; }
		if (W < 32 || H < 32 || W > 2048 || H > 2048) { Why = FString::Printf(TEXT("%d x %d pixels (32 to 2048 allowed)"), W, H); return false; }
		if (!PF::LoadPngRaw(Abs, Raw, W, H) || W <= 0 || H <= 0) { Why = TEXT("not a readable picture"); return false; }
		return true;
	}

	// a plain file name only: no folders, drives or addresses
	static bool Plain(const FString& F)
	{
		if (F.IsEmpty() || F.Len() > 120 || F.Contains(TEXT("/")) || F.Contains(TEXT("\\")) || F.Contains(TEXT(":")) || F.Contains(TEXT(".."))) return false;
		return FPaths::ValidatePath(F);
	}

	static FString Pic(int32 L, const FString& File)
	{
		if (File.IsEmpty()) return FString();
		static TMap<FString, bool> Known; static int32 KnownVer = 0;
		if (KnownVer != Ver) { Known.Reset(); KnownVer = Ver; }
		const FString Abs = ImgDir(L) / File;
		if (const bool* K = Known.Find(Abs)) return *K ? Abs : FString();
		FString Why = TEXT("only a file name in the Images folder is allowed");
		const bool bOk = Plain(File) && ValidPicture(Abs, Why);
		if (!bOk) { UE_LOG(LogPF, Warning, TEXT("PF mod picture %s ignored: %s"), *File, *Why); }
		Known.Add(Abs, bOk);
		return bOk ? Abs : FString();
	}
	FString PicturePath(const FString& File) { return Pic(1, File); }

	TArray<FString> Pictures()
	{
		TArray<FString> F, O;
		for (const TCHAR* E : { TEXT("*.png"), TEXT("*.jpg"), TEXT("*.jpeg") }) { TArray<FString> G; IFileManager::Get().FindFiles(G, *(ImgDir(1) / E), true, false); F.Append(G); }
		F.Sort();
		for (const FString& X : F) if (!Pic(1, X).IsEmpty()) O.Add(X);
		return O;
	}

	// ------------------------------------------------------------------------------------------------ laying it over the data
	static void Txt(const TSharedPtr<FJsonObject>& O, const TCHAR* K, FString& D, int32 Lo, int32 Hi, const FString& Ctx)
	{
		const TSharedPtr<FJsonValue> J = O->TryGetField(K);
		if (!J.IsValid()) return;
		if (J->Type != EJson::String) { UE_LOG(LogPF, Warning, TEXT("PF mod %s: %s must be text, ignored"), *Ctx, K); return; }
		FString V = J->AsString(); V.TrimStartAndEndInline();
		for (TCHAR& Ch : V) if (Ch < 32) Ch = TEXT(' ');
		if (V.Len() >= Lo && V.Len() <= Hi) D = V;
		else { UE_LOG(LogPF, Warning, TEXT("PF mod %s: %s must be %d to %d characters, ignored"), *Ctx, K, Lo, Hi); }
	}
	static bool Num(const TSharedPtr<FJsonObject>& O, const TCHAR* K, int32 Lo, int32 Hi, int32& V)
	{
		const TSharedPtr<FJsonValue> J = O->TryGetField(K);
		if (!J.IsValid() || J->Type != EJson::Number) return false;
		const double D = J->AsNumber(); if (!FMath::IsFinite(D)) return false;
		V = FMath::Clamp(FMath::RoundToInt32(FMath::Clamp(D, -1e6, 1e6)), Lo, Hi); return true;
	}

	void ApplyNation(FPFClub& N)
	{
		for (int32 L = 0; L < 2; ++L)
		{
			TSharedPtr<FJsonObject> O = Node(L, TEXT("nations/") + N.Id); if (!O.IsValid()) continue;
			Txt(O, TEXT("name"), N.Name, 1, 24, N.Id); Txt(O, TEXT("short"), N.Short, 2, 4, N.Id); N.Short.ToUpperInline();
			for (int32 k = 0; k < 3; ++k)
			{
				static const TCHAR* Kn[3] = { TEXT("home"), TEXT("away"), TEXT("keeper1") };
				if (TSharedPtr<FJsonObject> K = Node(L, FString::Printf(TEXT("nations/%s/kits/%s"), *N.Id, Kn[k]))) PFWorld::MergeKit(k == 0 ? N.Kits.Home : k == 1 ? N.Kits.Away : N.Kits.Keeper1, K, N.Id + TEXT(" ") + Kn[k]);
			}
			FString F;
			if (O->TryGetStringField(TEXT("flag"), F)) { const FString P = Pic(L, F); if (!P.IsEmpty()) { N.Badge = P; N.BadgeSmall = P; } }
			if (O->TryGetStringField(TEXT("crest"), F)) N.Crest = Pic(L, F);
		}
	}

	void ApplySquad(const FString& Id, FPFSquadFile& S)
	{
		for (int32 L = 0; L < 2; ++L)
		{
			TSharedPtr<FJsonObject> N = Node(L, TEXT("nations/") + Id); if (!N.IsValid()) continue;
			FString Fm; if (N->TryGetStringField(TEXT("formation"), Fm) && PFTactics::FindForm(Fm)) S.Formation = Fm;
			for (int32 i = 0; i < S.Players.Num(); ++i)
			{
				const FString Path = FString::Printf(TEXT("nations/%s/players/%d"), *Id, i + 1);
				TSharedPtr<FJsonObject> O = Node(L, Path); if (!O.IsValid()) continue;
				FPFSquadPlayer& P = S.Players[i]; const FString Ctx = FString::Printf(TEXT("%s player %d"), *Id, i + 1);
				Txt(O, TEXT("name"), P.Name, 1, 32, Ctx); Txt(O, TEXT("shirt"), P.Shirt, 0, 30, Ctx);   // v0.19.5: names up to 30 letters (they were 24 and 14)
				int32 V = 0; if (Num(O, TEXT("number"), 1, 99, V)) P.Number = V;
				if (Num(O, TEXT("age"), 15, 45, V)) P.Age = V;
				FString Pos; if (O->TryGetStringField(TEXT("position"), Pos) && !PFWorld::ParseRole(Pos, P.Role)) { UE_LOG(LogPF, Warning, TEXT("PF mod %s: position %s unknown"), *Ctx, *Pos); }
				if (TSharedPtr<FJsonObject> St = Node(L, Path + TEXT("/stats"))) for (int32 k = 0; k < PFWorld::NumStats; ++k) if (Num(St, PFWorld::StatName(k), 1, 99, V)) PFWorld::StatRef(P.Stats, k) = uint8(V);
			}
		}
		// a side without a keeper can't kick off: the first man goes in goal
		if (S.Players.Num() && !S.Players.ContainsByPredicate([](const FPFSquadPlayer& P) { return P.Role == EPFRole::GK; })) S.Players[0].Role = EPFRole::GK;
	}

	FString Portrait(const FString& Id, int32 Place)
	{
		for (int32 L = 1; L >= 0; --L)
			if (TSharedPtr<FJsonObject> O = Node(L, FString::Printf(TEXT("nations/%s/players/%d"), *Id, Place)))
			{
				FString F; if (!O->TryGetStringField(TEXT("portrait"), F)) continue;
				const FString P = Pic(L, F); if (!P.IsEmpty()) return P;
			}
		return FString();
	}

	FSticker Sticker(const FString& Id, int32 Place)
	{
		FSticker S;
		for (int32 L = 0; L < 2; ++L)
		{
			TSharedPtr<FJsonObject> O = Node(L, FString::Printf(TEXT("stickers/%s_%d"), *Id, Place)); if (!O.IsValid()) continue;
			const FString Ctx = FString::Printf(TEXT("sticker %s_%d"), *Id, Place);
			Txt(O, TEXT("caption"), S.Caption, 0, 30, Ctx); Num(O, TEXT("frame"), -1, 7, S.Frame);
			FString F; if (O->TryGetStringField(TEXT("picture"), F)) { const FString P = Pic(L, F); if (!P.IsEmpty() || F.IsEmpty()) S.Picture = P; }
			FLinearColor Cc; if (O->TryGetStringField(TEXT("back"), F) && PFWorld::ParseHex(F, Cc)) S.Back = F;
		}
		return S;
	}

	// ------------------------------------------------------------------------------------------------ editing
	static void Touch() { ++Ver; PFWorld::ReloadNations(); }
	void Set(const FString& Path, const TCHAR* Key, const FString& V) { Node(1, Path, true)->SetStringField(Key, V); Touch(); }
	void Set(const FString& Path, const TCHAR* Key, int32 V) { Node(1, Path, true)->SetNumberField(Key, V); Touch(); }
	bool Has(const FString& Path) { TSharedPtr<FJsonObject> O = Node(1, Path); return O.IsValid() && O->Values.Num() > 0; }
	bool KitEdited(const FString& Id, bool bAway) { const FString P = FString::Printf(TEXT("nations/%s/kits/%s"), *Id, bAway ? TEXT("away") : TEXT("home")); return Node(0, P).IsValid() || Node(1, P).IsValid(); }
	void Reset(const FString& Path)
	{
		FString A, B;
		if (!Path.Split(TEXT("/"), &A, &B, ESearchCase::IgnoreCase, ESearchDir::FromEnd)) return;
		if (TSharedPtr<FJsonObject> O = Node(1, A)) O->RemoveField(B);
		Touch();
	}
	static void Keep() { const FString F = Dir() / TEXT("edits.json"); if (FPaths::FileExists(F)) IFileManager::Get().Copy(*(Dir() / TEXT("edits_before.json")), *F); }
	void ResetAll() { Load(); Keep(); Lay[1] = nullptr; Touch(); Save(); }
	bool Save()
	{
		Node(1, FString(), true); if (bShut26) return false;
		FString S; FJsonSerializer::Serialize(Lay[1].ToSharedRef(), TJsonWriterFactory<>::Create(&S));
		const FString F = Dir() / TEXT("edits.json");
		for (const FString& D : { Dir(), ImgDir(1), Dir() / TEXT("Shared") }) IFileManager::Get().MakeDirectory(*D, true);
		return PF::SaveSafe(F, S);
	}
	int32 Count()
	{
		int32 C = 0;
		if (TSharedPtr<FJsonObject> N = Node(1, TEXT("nations")))
			for (const auto& KV : N->Values)
			{
				const TSharedPtr<FJsonObject>* O = nullptr; const TSharedPtr<FJsonObject>* P = nullptr;
				if (!KV.Value->TryGetObject(O)) continue;
				const bool bP = (*O)->TryGetObjectField(TEXT("players"), P); if (bP) C += (*P)->Values.Num();
				C += (*O)->Values.Num() > (bP ? 1 : 0);
			}
		if (TSharedPtr<FJsonObject> S = Node(1, TEXT("stickers"))) C += S->Values.Num();
		return C;
	}

	// ------------------------------------------------------------------------------------------------ sharing
	static void Gather(const TSharedPtr<FJsonObject>& O, TSet<FString>& F)
	{
		for (const auto& KV : O->Values)
		{
			const FString K(*KV.Key); const TSharedPtr<FJsonObject>* C = nullptr; FString S;
			if (K == TEXT("images")) continue;
			if (KV.Value->TryGetObject(C)) Gather(*C, F);
			else if ((K == TEXT("flag") || K == TEXT("crest") || K == TEXT("portrait") || K == TEXT("picture")) && KV.Value->TryGetString(S) && !S.IsEmpty()) F.Add(S);
		}
	}

	FString Export(FString& Why)
	{
		if (!Count()) { Why = TEXT("nothing has been changed yet"); return FString(); }
		Save();
		TSharedPtr<FJsonObject> O = ReadFile(Dir() / TEXT("edits.json"), Why); if (!O.IsValid()) return FString();
		TSet<FString> F; Gather(O, F);
		TSharedPtr<FJsonObject> Im = MakeShared<FJsonObject>();
		for (const FString& N : F) { const FString P = PicturePath(N); TArray<uint8> B; if (!P.IsEmpty() && FFileHelper::LoadFileToArray(B, *P)) Im->SetStringField(N, FBase64::Encode(B)); }
		O->SetObjectField(TEXT("images"), Im);
		FString S; FJsonSerializer::Serialize(O.ToSharedRef(), TJsonWriterFactory<>::Create(&S));
		FString Name; int32 n = 1; do { Name = FString::Printf(TEXT("coupe98_mod_%02d.json"), n++); } while (FPaths::FileExists(Dir() / TEXT("Shared") / Name) && n < 1000);
		if (!FFileHelper::SaveStringToFile(S, *(Dir() / TEXT("Shared") / Name), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) { Why = TEXT("the file can't be written"); return FString(); }
		return Name;
	}

	TArray<FString> Shared() { TArray<FString> F; IFileManager::Get().FindFiles(F, *(Dir() / TEXT("Shared") / TEXT("*.json")), true, false); F.Sort(); return F; }

	bool Import(const FString& File, FString& Why)
	{
		if (!Plain(File)) { Why = TEXT("a bad file name"); return false; }
		TSharedPtr<FJsonObject> O = ReadFile(Dir() / TEXT("Shared") / File, Why); if (!O.IsValid()) return false;
		Load(); Save(); Keep();
		const TSharedPtr<FJsonObject>* Im = nullptr; int32 Bad = 0;
		if (O->TryGetObjectField(TEXT("images"), Im))
			for (const auto& KV : (*Im)->Values)
			{
				const FString N(*KV.Key), E = FPaths::GetExtension(N).ToLower(); FString S, W2; TArray<uint8> B;
				if (!Plain(N) || (E != TEXT("png") && E != TEXT("jpg") && E != TEXT("jpeg")) || !KV.Value->TryGetString(S) || S.Len() > 28 * 1024 * 1024 || !FBase64::Decode(S, B)) { Bad++; continue; }
				// written under a spare name first, so a broken picture never replaces a good one
				const FString T = ImgDir(1) / (TEXT("_new.") + E); FFileHelper::SaveArrayToFile(B, *T);
				if (ValidPicture(T, W2)) IFileManager::Get().Move(*(ImgDir(1) / N), *T, true, true); else { Bad++; IFileManager::Get().Delete(*T); }
			}
		O->RemoveField(TEXT("images")); Lay[1] = O; Touch();
		if (!Save()) { Why = TEXT("the edits can't be written"); return false; }
		Why = Bad ? FString::Printf(TEXT("%d pictures were left out (unreadable)"), Bad) : FString();
		return true;
	}
	void OpenFolder() { Save(); FPlatformProcess::ExploreFolder(*Dir()); }

	// ------------------------------------------------------------------------------------------------ test
	void SelfTest()
	{
		int32 Bad = 0;
		auto Ok = [&Bad](bool b, const TCHAR* T) { Bad += !b; UE_LOG(LogPF, Display, TEXT("PFEDIT %s: %s"), T, b ? TEXT("ok") : TEXT("FAILED")); };
		FString Ov; if (!FParse::Value(FCommandLine::Get(), TEXT("pfedits="), Ov)) { UE_LOG(LogPF, Display, TEXT("PFEDIT needs -pfedits=<an empty test folder>")); return; }
		const FString Fr = TEXT("france"), N0 = PFWorld::FindNation(Fr)->Name; FPFSquadFile S0; PFWorld::LoadNationSquad(Fr, S0);
		TArray<uint8> Png; FFileHelper::LoadFileToArray(Png, *PF::DataPath(TEXT("GameData/Portraits/france_10.png")));
		Save(); FFileHelper::SaveArrayToFile(Png, *(ImgDir(1) / TEXT("me.png"))); FFileHelper::SaveStringToFile(TEXT("this is no picture"), *(ImgDir(1) / TEXT("broken.png"))); ++Ver;
		Set(TEXT("nations/france"), TEXT("name"), FString(TEXT("Test Republic"))); Set(TEXT("nations/france"), TEXT("short"), FString(TEXT("TST"))); Set(TEXT("nations/france"), TEXT("flag"), FString(TEXT("me.png"))); Set(TEXT("nations/france/kits/home"), TEXT("shirt"), FString(TEXT("#FF00AA")));
		const FString P10 = TEXT("nations/france/players/10");
		Set(P10, TEXT("name"), FString(TEXT("Z. Tester"))); Set(P10, TEXT("shirt"), FString(TEXT("TESTER"))); Set(P10, TEXT("number"), 77); Set(P10 + TEXT("/stats"), TEXT("shooting"), 99); Set(P10, TEXT("portrait"), FString(TEXT("me.png")));
		Set(TEXT("stickers/france_10"), TEXT("caption"), FString(TEXT("THE TESTER"))); Set(TEXT("stickers/france_10"), TEXT("frame"), 3);
		auto Check = [&Ok, Fr](const TCHAR* When)
		{
			const FPFClub* F = PFWorld::FindNation(Fr); FPFSquadFile S; PFWorld::LoadNationSquad(Fr, S); const FPFTeamSetup T = PFWorld::NationTeam(*F);
			const FPFPlayerSetup* X = T.XI.FindByPredicate([](const FPFPlayerSetup& P) { return P.Name == TEXT("Z. Tester"); });
			Ok(F->Name == TEXT("Test Republic") && F->Short == TEXT("TST") && F->Badge.EndsWith(TEXT("me.png")) && F->Kits.Home.Shirt.B > 0.6f, *FString::Printf(TEXT("nation %s"), When));
			Ok(S.Players.IsValidIndex(9) && S.Players[9].Name == TEXT("Z. Tester") && S.Players[9].Number == 77 && S.Players[9].Stats.Shooting == 99, *FString::Printf(TEXT("player %s"), When));
			Ok(T.Short == TEXT("TST") && X && X->Shirt == TEXT("TESTER") && X->Number == 77, *FString::Printf(TEXT("match side %s"), When));
			Ok(Portrait(Fr, 10).EndsWith(TEXT("me.png")) && Sticker(Fr, 10).Caption == TEXT("THE TESTER") && Sticker(Fr, 10).Frame == 3, *FString::Printf(TEXT("sticker %s"), When));
		};
		Check(TEXT("edited"));
		Ok(Save(), TEXT("save")); bLoaded = false; Lay[1] = nullptr; Touch(); Check(TEXT("after a reload from disk"));
		FString Why; const FString X = Export(Why); Ok(!X.IsEmpty(), TEXT("export"));
		ResetAll(); Ok(PFWorld::FindNation(Fr)->Name == N0 && Count() == 0, TEXT("reset all"));
		IFileManager::Get().Delete(*(ImgDir(1) / TEXT("me.png"))); ++Ver;
		Ok(Import(X, Why), TEXT("import")); Check(TEXT("after the import (the picture came inside the file)"));
		Reset(P10); { FPFSquadFile S; PFWorld::LoadNationSquad(Fr, S); Ok(S.Players[9].Name == S0.Players[9].Name && PFWorld::FindNation(Fr)->Name == TEXT("Test Republic"), TEXT("reset of one player only")); }
		static const TCHAR* Junk[] = { TEXT("{ broken"), TEXT("{}"), TEXT("{\"format\":\"coupe98-mod\",\"nations\":[1,2],\"stickers\":7,\"images\":{\"../x.png\":\"AAAA\",\"a.png\":\"%%%%\",\"b.exe\":\"AAAA\",\"c.png\":\"AAAA\"}}"),
			TEXT("{\"format\":\"coupe98-mod\",\"nations\":{\"france\":{\"name\":5,\"short\":\"TOOLONGCODE\",\"flag\":\"../../secret.png\",\"kits\":{\"home\":\"red\"},\"players\":{\"10\":{\"number\":\"x\",\"stats\":[],\"position\":\"WIZARD\"},\"99\":{}}}}}") };
		for (const TCHAR* J : Junk)
		{
			ResetAll(); FFileHelper::SaveStringToFile(J, *(Dir() / TEXT("Shared/bad.json"))); const bool b = Import(TEXT("bad.json"), Why); FPFSquadFile S; PFWorld::LoadNationSquad(Fr, S); const FPFClub* F = PFWorld::FindNation(Fr);
			Ok(S.Players.Num() == 22 && F->Short == TEXT("FRA") && F->Name == N0 && S.Players[9].Name == S0.Players[9].Name, TEXT("a bad file does no harm"));
			UE_LOG(LogPF, Display, TEXT("PFEDIT   %s (%s)"), b ? TEXT("read, bad values dropped") : TEXT("refused"), *Why);
		}
		Ok(PicturePath(TEXT("broken.png")).IsEmpty() && PicturePath(TEXT("../me.png")).IsEmpty() && PicturePath(TEXT("http://x/y.png")).IsEmpty(), TEXT("bad pictures refused"));
		ResetAll(); UE_LOG(LogPF, Display, TEXT("PFEDIT self test: %d failed"), Bad);
	}
}
