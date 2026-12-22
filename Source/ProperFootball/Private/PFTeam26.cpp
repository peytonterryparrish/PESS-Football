// v0.26 "team26": the saves that survive a crash or a power cut, and small helpers of the team side (PFNation, PFCup, PFEdit,
// PFTacticsUI). A save is written beside, the good one before it is kept as .bak, and reading takes the first whole one of the
// three; a file that is there and cannot be read is never written over.
#include "PFCore.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace PF
{
	bool SaveSafe(const FString& File, const FString& Text)
	{
		IFileManager& Fm = IFileManager::Get(); const FString Tmp = File + TEXT(".tmp"), Bak = File + TEXT(".bak");
		if (!FFileHelper::SaveStringToFile(Text, *Tmp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return false;
		if (PF::Ship(TEXT("safesave26")) && Fm.FileSize(*File) > 0) Fm.Copy(*Bak, *File, true, true);
		return Fm.Move(*File, *Tmp, true, true);
	}

	int32 LoadSafe(const FString& File, FString& Out, const TCHAR* Head, const TCHAR* Tail)
	{
		IFileManager& Fm = IFileManager::Get(); Out.Reset(); bool bLocked = false, bBad = false;
		static const TCHAR* Suf[3] = { TEXT(""), TEXT(".tmp"), TEXT(".bak") };
		for (int32 i = 0; i < (PF::Ship(TEXT("safesave26")) ? 3 : 1); ++i)
		{
			const FString F = File + Suf[i]; if (!Fm.FileExists(*F)) continue;
			FString S; bool bRead = false;
			for (int32 k = 0; k < 5 && !(bRead = FFileHelper::LoadFileToString(S, *F, FFileHelper::EHashOptions::None, FILEREAD_Silent)); ++k) FPlatformProcess::Sleep(0.05f);   // a virus scanner or a backup has it for a moment
			if (!bRead) { bLocked |= i == 0; if (i == 0) break; continue; }
			// the save itself, cut short: a whole one beside it is better (without one it is taken as it is: saves from long ago end differently)
			if (i == 0 && S.Contains(Head) && !(S.Contains(Tail) && S.EndsWith(TEXT("\n"))) && PF::Ship(TEXT("safesave26")))
			{
				bool bWhole = false; for (int32 k = 1; k < 3 && !bWhole; ++k) { FString W; bWhole = Fm.FileExists(*(File + Suf[k])) && FFileHelper::LoadFileToString(W, *(File + Suf[k]), FFileHelper::EHashOptions::None, FILEREAD_Silent) && W.Contains(Head) && W.Contains(Tail) && W.EndsWith(TEXT("\n")); }
				if (bWhole) { bBad = true; continue; }
			}
			// the half-written one beside it counts only when it is whole: its last line is there
			if (S.Contains(Head) && (i != 1 || (S.Contains(Tail) && S.EndsWith(TEXT("\n"))))) { Out = MoveTemp(S); if (i) UE_LOG(LogPF, Warning, TEXT("PF save: %s could not be used, read %s instead"), *File, Suf[i]); if (i && bBad) Fm.Copy(*(File + TEXT(".bad")), *File, true, true); return 1; }
			bBad |= i == 0;
		}
		if (bLocked) { UE_LOG(LogPF, Error, TEXT("PF save: %s is there and cannot be read; nothing is saved over it this time"), *File); return -1; }
		if (bBad) { Fm.Copy(*(File + TEXT(".bad")), *File, true, true); UE_LOG(LogPF, Error, TEXT("PF save: %s is not a save any more; it is kept as .bad"), *File); }
		return 0;
	}

	// -pfnationtest: a save that vanished, was cut short, or was emptied comes back from the copy beside it
	int32 SafeTest()
	{
		IFileManager& Fm = IFileManager::Get(); const FString F = FPaths::ProjectSavedDir() / TEXT("pf_safetest.txt"); int32 Bad = 0; FString S;
		auto Clean = [&]() { for (const TCHAR* X : { TEXT(""), TEXT(".tmp"), TEXT(".bak"), TEXT(".bad") }) Fm.Delete(*(F + X), false, true, true); };
		auto Put = [&](const TCHAR* X, const TCHAR* T) { FFileHelper::SaveStringToFile(FString(T), *(F + X), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); };
		auto Is = [&](const TCHAR* What, int32 Want, const TCHAR* Has) { const int32 R = LoadSafe(F, S, TEXT("started="), TEXT("teamname=")); const bool b = R == Want && (Want != 1 || S.Contains(Has)); Bad += !b; UE_LOG(LogPF, Display, TEXT("PFSAFE %s %s"), b ? TEXT("ok  ") : TEXT("FAIL"), What); };
		Clean(); Is(TEXT("no save yet"), 0, TEXT(""));
		Bad += !SaveSafe(F, TEXT("started=1\nn=1\nteamname=\n")); Bad += !SaveSafe(F, TEXT("started=1\nn=2\nteamname=\n")); Is(TEXT("the save as it is"), 1, TEXT("n=2"));
		Fm.Delete(*F, false, true, true); Is(TEXT("the save gone: the copy before it"), 1, TEXT("n=1"));
		Put(TEXT(".tmp"), TEXT("started=1\nn=3\nteamname=\n")); Is(TEXT("cut off at the move: the new one beside it"), 1, TEXT("n=3"));
		Put(TEXT(".tmp"), TEXT("started=1\nn=3\nxi=1,2")); Is(TEXT("cut off while writing: the copy before it"), 1, TEXT("n=1"));
		Put(TEXT(""), TEXT("")); Is(TEXT("an emptied save: the copy before it"), 1, TEXT("n=1")); Bad += !Fm.FileExists(*(F + TEXT(".bad")));
		Clean(); Put(TEXT(""), TEXT("started=1\nn=5\n")); Is(TEXT("an old save that ends differently, alone: taken"), 1, TEXT("n=5"));
		Put(TEXT(".bak"), TEXT("started=1\nn=4\nteamname=\n")); Put(TEXT(""), TEXT("started=1\nn=5\nxi=1,2")); Is(TEXT("the save cut short: the whole copy before it"), 1, TEXT("n=4"));
		Clean(); return Bad;
	}
}
