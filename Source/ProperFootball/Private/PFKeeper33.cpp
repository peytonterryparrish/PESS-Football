// BONJOUR FOOTBALL 98 v0.33 gk33 (-pfnogk33) - the keeper of the mouse game (owner: "redraw all the goalkeeper animations for this camera angle to make
// sure all the dives and everything look good. So use Pixel Lab for that"). GameData/Match/gk33 (Tools/coupe/gk33.py): one man seen from up there, facing
// along the pitch, in a magenta kit; each team's keeper is made from it in his own colours, skin and hair. He dives up and down the screen, as he does in
// these cameras. What he does is the match's business as before; only which drawing is shown is decided here
#include "PFMatch.h"
#include "PFCore.h"
#include "PFSprites.h"
#include "PFView28.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"
#include "Dom/JsonObject.h"

static float Flight33(const FPFPlayer& Pl) { return Pl.Clip.ToString().Contains(TEXT("high")) ? 0.45f : 0.29f; }   // PFMatch.cpp, DiveFlightFor

namespace
{
	struct FTake { int32 Row = 0, N = 0; TArray<FVector2D> Hands; };
	struct FArt { TArray<uint8> Raw; int32 W = 0, H = 0, Cell = 160; FVector2D Pivot = FVector2D(80, 116); TMap<FName, FTake> Takes; bool bOk = false; };
	const FArt& Art()
	{
		static FArt A; static bool bTried = false; if (bTried) return A; bTried = true;
		const TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/Match/gk33/gk33.json")); if (!J.IsValid() || !PF::LoadPngRaw(TEXT("GameData/Match/gk33/gk33.png"), A.Raw, A.W, A.H)) { UE_LOG(LogPF, Warning, TEXT("PF gk33: no drawings")); return A; }
		A.Cell = J->GetIntegerField(TEXT("cell")); const TArray<TSharedPtr<FJsonValue>>& Pv = J->GetArrayField(TEXT("pivot")); A.Pivot = FVector2D(Pv[0]->AsNumber(), Pv[1]->AsNumber());
		for (const auto& K : J->GetObjectField(TEXT("takes"))->Values)
		{
			const TSharedPtr<FJsonObject> T = K.Value->AsObject(); FTake& Tk = A.Takes.Add(FName(*FString(*K.Key))); Tk.Row = T->GetIntegerField(TEXT("row")); Tk.N = T->GetIntegerField(TEXT("n"));
			for (const auto& V : T->GetArrayField(TEXT("hands"))) Tk.Hands.Add(FVector2D(V->AsArray()[0]->AsNumber(), V->AsArray()[1]->AsNumber()));
		}
		A.bOk = A.Takes.Num() >= 12; return A;
	}
	// the magenta becomes the shirt and the socks, the drawn skin and hair his own; everything keeps its light and shade
	UTexture2D* Dress(const FLinearColor& Shirt, const FLinearColor* Ramp)
	{
		const FArt& A = Art(); TArray<uint8> Px = A.Raw; const FColor Sc = Shirt.ToFColorSRGB();
		auto At = [&](int32 From, float L) { const float X = FMath::Clamp(L, 0.f, 1.f) * 4.f; const int32 I = FMath::Min(int32(X), 3); return FMath::Lerp(Ramp[From + I], Ramp[From + I + 1], X - I).ToFColorSRGB(); };
		for (int32 i = 0; i < Px.Num(); i += 4)
		{
			if (!Px[i + 3]) continue; const int32 B = Px[i], G = Px[i + 1], R = Px[i + 2]; FColor O;
			if (FMath::Min(R, B) - G > 12) { const float L = FMath::Min(1.12f, R / 205.f); O = FColor(uint8(FMath::Min(255.f, Sc.R * L + 6.f)), uint8(FMath::Min(255.f, Sc.G * L + 6.f)), uint8(FMath::Min(255.f, Sc.B * L + 6.f))); }
			else if (Ramp && R > 105 && R - B > 45 && R >= G) O = At(0, (R * 0.6f + G * 0.4f - 95.f) / 125.f);
			else if (Ramp && R > 26 && R <= 105 && R - B > 9 && R > G) O = At(5, (R - 20.f) / 95.f);
			else continue;
			Px[i] = O.B; Px[i + 1] = O.G; Px[i + 2] = O.R;
		}
		return PF::MakeTexture(Px, A.W, A.H, true, true, true);
	}
}

// which drawing: false when these have nothing for it (a celebration, a man sent off), and the old ones are used
bool FPFMatch::Keeper33(const FPFPlayer& Pl, bool bHolds, FName& Take, int32& Fr, bool& bMir, float& Lift) const
{
	static const bool bOn = PF::Ship(TEXT("gk33")); if (!bOn || !OnBoard29() || !Pl.bKeeper || !Art().bOk) return false;
	const FVector2D Out = Proj.DirToScreen(FVector2D(AttackDir(Pl.Team), 0)).GetSafeNormal(); if (FMath::Abs(Out.X) < 0.8) return false;   // the goals are at the top and the bottom of the picture
	static const FName Up(TEXT("up")), Down(TEXT("down")), Rise(TEXT("rise")), Chest(TEXT("chest")), Over(TEXT("over")), Low(TEXT("low")), Throw(TEXT("throw")), Punt(TEXT("punt")), Set(TEXT("set")), Side(TEXT("side")), Run(TEXT("run")), Stand(TEXT("stand"));
	bMir = Out.X < 0.; Lift = 0.f; const float T = Pl.ActT, Len = FMath::Max(0.1f, Pl.ActLen), Pg = FMath::Clamp(T / Len, 0.f, 0.999f); const FString Cl = Pl.Clip.ToString();
	if (Pl.Act == EPFAct::Dive && !Pl.DiveDir.IsNearlyZero() && Pl.Clip != TEXT("gk_smother"))
	{
		const float Fl = FMath::Max(0.1f, Flight33(Pl)), Left = Len - T; Take = Proj.DirToScreen(Pl.DiveDir).Y < 0. ? Up : Down;
		if (T < Fl) { const float Tm33 = Pl.DiveMeetT > 0.12f ? FMath::Min(Pl.DiveMeetT, Fl) : Fl * 0.8f; Fr = FMath::Min(5, int32(T / (Tm33 * 0.85f) * 5.f)); }
		else if (Left < 0.42f && Len > Fl + 0.6f) { Take = Rise; Fr = FMath::Clamp(int32((1.f - Left / 0.42f) * 6.f), 0, 5); }
		else Fr = 6 + FMath::Min(5, int32((T - Fl) / 0.055f));
		return true;
	}
	if (Pl.Act == EPFAct::Dive || (Pl.Act == EPFAct::Clip && Pl.PendingKick == EPFKick::None && Cl.StartsWith(TEXT("gk_"))))
	{
		Take = Cl.Contains(TEXT("high")) || Cl.Contains(TEXT("tip")) || Cl.Contains(TEXT("punch")) ? Over : Cl.Contains(TEXT("low")) || Cl.Contains(TEXT("smother")) || Cl.Contains(TEXT("pick")) || Ball.Pos.Z < 0.45f ? Low : Chest;
		Fr = FMath::Min(7, int32(Pg * 8.5f)); return true;
	}
	if (Pl.Act == EPFAct::Clip)
	{
		// the ball goes on the drawing that lets it go
		const FPFClip& C = PFClips::Get(Pl.Clip); float Ev = 0.5f; if (C.EventIndex >= 0) { float S = 0.f; for (int32 i = 0; i < C.EventIndex && i < C.Times.Num(); ++i) S += C.Times[i]; Ev = FMath::Clamp(S / FMath::Max(0.05f, C.Length()), 0.1f, 0.9f); }
		Take = Cl == TEXT("gk_throw") ? Throw : Punt; const float At = Take == Throw ? 4.f : 4.f; Fr = FMath::Clamp(int32(Pg < Ev ? Pg / Ev * At : At + (Pg - Ev) / (1.f - Ev) * (8.f - At)), 0, 7); return true;
	}
	if (Pl.Act != EPFAct::None) return false;
	static float Ph[64] = {}; static double Tm[64] = {}; const int32 I = FMath::Clamp(Pl.Index, 0, 63); const double Now = FPlatformTime::Seconds(); const float Dt = float(FMath::Clamp(Now - Tm[I], 0., 0.1)), Sp = Pl.Vel.Size(); Tm[I] = Now;
	const FVector2D V = Proj.DirToScreen(Pl.Vel);
	if (Sp > 0.7f)
	{
		const bool bLat = FMath::Abs(V.Y) > FMath::Abs(V.X) * 1.2 && Sp < 3.4f; Ph[I] += Dt * (bLat ? 3.f + Sp * 2.6f : 4.f + Sp * 1.45f); Take = bLat ? Side : Run; Fr = int32(Ph[I]) % (bLat ? 8 : 6);
		if (!bLat && FMath::Abs(V.X) > 0.25 * FMath::Abs(V.Y)) bMir = V.X < 0.;
		return true;
	}
	Ph[I] += Dt * 7.f;
	if (bHolds) { Take = Chest; Fr = 7; return true; }
	if (Phase == EPFPhase::Play && FVector2D::Distance(FVector2D(Ball.Pos.X, Ball.Pos.Y), Pl.Pos) < 34.f) { static const int32 Sq[8] = { 2, 3, 4, 5, 6, 5, 4, 3 }; Take = Set; Fr = Sq[int32(Ph[I]) % 8]; }
	else { static const int32 Sq[6] = { 0, 0, 0, 0, 0, 0 }; Take = Stand; Fr = Sq[int32(Ph[I]) % 6]; }
	return true;
}

// his sheet, made when he is first drawn; Uv, how big and where it lies about his feet, where his gloves are (drawing pixels)
UTexture2D* FPFMatch::Keeper33Tex(const FPFPlayer& Pl, FName Take, int32 Fr, FVector2D& Uv0, FVector2D& Uv1, FVector2D& Pivot, float& Cell, FVector2D& Hand) const
{
	const FArt& A = Art(); const FTake* T = A.Takes.Find(Take); if (!A.bOk || !T) return nullptr; Fr = FMath::Clamp(Fr, 0, T->N - 1);
	static TMap<FString, TStrongObjectPtr<UTexture2D>> Made; const FPFTeamSetup& Tm = Pl.Team == 0 ? Setup.Home : Setup.Away; const FString Key = FString::Printf(TEXT("%s|%s|%s"), *Tm.KeeperKit.Shirt.ToString(), *Pl.Setup.Portrait, *Pl.Setup.Name);
	TStrongObjectPtr<UTexture2D>* Tx = Made.Find(Key);
	if (!Tx)
	{
		if (Made.Num() > 5) Made.Reset(); FLinearColor R[10]; FString Nation, Kind; if (Sets.IsValidIndex(Pl.SpriteSet)) Sets[Pl.SpriteSet].Id.Mid(4).Split(TEXT("_"), &Nation, &Kind, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		const bool bR = PFLooks::Ramps(Pl.Setup.Portrait, Nation, Pl.Setup.Name, R); Tx = &Made.Add(Key, TStrongObjectPtr<UTexture2D>(Dress(Tm.KeeperKit.Shirt, bR ? R : nullptr)));
	}
	const double C = A.Cell; Uv0 = FVector2D(Fr * C / A.W, T->Row * C / A.H); Uv1 = FVector2D((Fr + 1) * C / A.W, (T->Row + 1) * C / A.H); Pivot = A.Pivot; Cell = float(C); Hand = T->Hands.IsValidIndex(Fr) ? T->Hands[Fr] : FVector2D(12, -45); return Tx->Get();
}
