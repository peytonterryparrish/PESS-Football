// v0.23, test only: -pfstuckprobe[=corners] plays corner after corner with the pad's bot (both ends, both sides, new teams now and then)
// and looks for what the owner saw ("when there's a corner kick and the ball gets cleared away ... he just stays in that animation and he
// floats on the field. And then the screen gets really blurry"): a man who covers ground while one drawing that is not a stride is held, a
// take that will not end, a ball that stays in the air, and how long the camera stays at a zoom that is not its own after the kick.
#include "PFMatch.h"
#include "PFWorld.h"
#include "Misc/CommandLine.h"

void PFStuckProbe() { FPFMatch::StuckProbe(); }
int32 FPFMatch::StuckProbe()
{
	int32 N = 200; FParse::Value(FCommandLine::Get(), TEXT("pfstuckprobe="), N);
	const TArray<FPFClub>& C = PFWorld::Nations(); constexpr float Dt = 1.f / 60.f; GameSpeed = NormalSpeed;
	TUniquePtr<FPFMatch> M; struct FMan { FName Pose, Take; FVector2D At = FVector2D::ZeroVector, AtT = FVector2D::ZeroVector; float T = 0.f, Tt = 0.f; bool bSaid = false; }; TArray<FMan> Q;
	TMap<FString, FVector2D> Held;   // the longest one drawing was held by a moving man, by take: seconds, metres
	const bool bIdle = FParse::Param(FCommandLine::Get(), TEXT("pfstuckidle"));   // nobody touches the pad after the kick
	TMap<FString, int32> Cnt; TMap<FString, FString> Ex; int32 Heads = 0, HeadsMax = 0; float WideMax = 0.f, WideSum = 0.f, AirMax = 0.f; int32 Wides = 0, Logged = 0;
	auto Hit = [&](const FString& K, const FString& E) { ++Cnt.FindOrAdd(K); if (!Ex.Contains(K)) Ex.Add(K, E); if (Logged++ < 60) UE_LOG(LogPF, Display, TEXT("PFSTUCK   %s | %s"), *K, *E); };
	for (int32 i = 0; i < N; ++i)
	{
		if (i % 20 == 0)
		{
			M = MakeUnique<FPFMatch>(); FPFMatchSetup S; S.Seed = 5000 + i; const int32 H = (i / 20 * 7) % C.Num(), A = (i / 20 * 13 + 5) % C.Num();
			S.Home = PFWorld::NationTeam(C[H]); S.Away = PFWorld::NationTeam(C[A == H ? (A + 1) % C.Num() : A]); S.Home.bHuman = true; S.bWatchOnly = false; S.HalfSeconds = 3600.f; S.StadiumSlug = C[H].Stadium;
			M->Init(S); for (int32 f = 0; f < 240; ++f) M->Tick(Dt, M->AutoPad(Dt));
		}
		FPFMatch& G = *M; const int32 Tm = (i / 2) % 2;
		for (FPFPlayer& P0 : G.P) { P0.Act = EPFAct::None; P0.PendingKick = EPFKick::None; P0.Strike = 0; }
		G.TestRestart(EPFRestart::Corner, Tm, G.TestRestartSpot(EPFRestart::Corner, Tm, i)); G.Phase = EPFPhase::Restart;
		Q.Reset(); Q.SetNum(G.P.Num()); float Wide = 0.f, Air = 0.f; bool bKicked = false; float Since = 0.f; int32 Hs = 0, PrevKind = -1, PrevBy = -1;
		for (int32 f = 0; f < 60 * 22; ++f)
		{
			G.Tick(Dt, bIdle && bKicked ? FPFPadInput() : G.AutoPad(Dt));
			if (G.Phase == EPFPhase::Play) { bKicked = true; Since += Dt; } else if (bKicked) break;
			if (!bKicked || Since > 13.f) { if (Since > 13.f) break; continue; }
			if (G.Ball.LastKind == int32(EPFKick::Header) && (PrevKind != G.Ball.LastKind || PrevBy != G.Ball.LastTouch)) ++Hs; PrevKind = G.Ball.LastKind; PrevBy = G.Ball.LastTouch;
			Wide += G.SpZoom < 0.999f ? Dt : 0.f; Air = G.Ball.Owner < 0 && G.Ball.Pos.Z > 0.4f ? Air + Dt : 0.f; AirMax = FMath::Max(AirMax, Air);
			for (const FPFPlayer& Pl : G.P)
			{
				if (Pl.bSentOff) continue;
				FMan& R = Q[Pl.Index]; const FName Po = G.PoseFor(Pl); FString Tk = Po.ToString(), Fn; { FString L; if (Tk.Split(TEXT("_f"), &L, &Fn, ESearchCase::CaseSensitive, ESearchDir::FromEnd) && Fn.IsNumeric()) Tk = L; }
				const bool bStride = Tk.StartsWith(TEXT("run")) || Tk.StartsWith(TEXT("sprint")) || Tk.StartsWith(TEXT("jog")) || Tk.StartsWith(TEXT("walk")) || Tk.StartsWith(TEXT("dribble")) || Tk.StartsWith(TEXT("gks_sh")) || Tk.StartsWith(TEXT("gk_run")) || Tk.StartsWith(TEXT("gk_walk"));
				const FName Tn(*Tk); const FString W = FString::Printf(TEXT("corner %d team %d, man %d%s team %d%s, %.2f s in, act %d %s t %.2f/%.2f strike %d rise %.2f pres %s %.2f kick %s speed %.1f ball %.1f m z %.2f owner %d"), i, Tm, Pl.Index, Pl.bKeeper ? TEXT("K") : TEXT(""), Pl.Team, Pl.Index == G.Human ? TEXT(" (pad)") : TEXT(""), Since, int32(Pl.Act), *Pl.Clip.ToString(), Pl.ActT, Pl.ActLen, Pl.Strike, Pl.RiseT, *Pl.PresClip.ToString(), Pl.PresT, *Pl.KickAnim.ToString(), Pl.Vel.Size(), FVector2D::Distance(Pl.Pos, FVector2D(G.Ball.Pos.X, G.Ball.Pos.Y)), G.Ball.Pos.Z, G.Ball.Owner);
				if (Po != R.Pose) { R.Pose = Po; R.At = Pl.Pos; R.T = 0.f; R.bSaid = false; } else R.T += Dt;
				if (Tn != R.Take) { R.Take = Tn; R.AtT = Pl.Pos; R.Tt = 0.f; } else R.Tt += Dt;
				const float Mv = FVector2D::Distance(Pl.Pos, R.At);
				if (Mv > 0.8f) { FVector2D& Hd = Held.FindOrAdd(Tk); if (R.T > Hd.X) Hd = FVector2D(R.T, Mv); }
				if (!R.bSaid && R.T > 0.3f && Mv > 1.2f) { R.bSaid = true; Hit(FString::Printf(TEXT("floats in %s%s"), *Tk, bStride ? TEXT(" (a stride)") : TEXT("")), FString::Printf(TEXT("%.2f s %.1f m | "), R.T, Mv) + W); }
				if (!bStride && !R.bSaid && R.Tt > 1.6f && FVector2D::Distance(Pl.Pos, R.AtT) > 2.5f) { R.bSaid = true; Hit(FString::Printf(TEXT("long %s"), *Tk), FString::Printf(TEXT("%.2f s | "), R.Tt) + W); }
			}
		}
		Heads += Hs; HeadsMax = FMath::Max(HeadsMax, Hs); WideMax = FMath::Max(WideMax, Wide); WideSum += Wide; ++Wides; if (Air > 4.f) Hit(TEXT("ball hangs"), FString::Printf(TEXT("corner %d %.1f s z %.2f v %.1f"), i, Air, G.Ball.Pos.Z, G.Ball.Vel.Size()));
	}
	for (const auto& KV : Held) if (KV.Value.X > 0.2f) UE_LOG(LogPF, Display, TEXT("PFSTUCK held longest %s: %.2f s, %.1f m"), *KV.Key, KV.Value.X, KV.Value.Y);
	Cnt.ValueSort([](int32 A, int32 B) { return A > B; });
	for (const auto& KV : Cnt) UE_LOG(LogPF, Display, TEXT("PFSTUCK %5d  %s  (%s)"), KV.Value, *KV.Key, *Ex[KV.Key]);
	UE_LOG(LogPF, Display, TEXT("PFSTUCK done: %d corners; the camera away from its own zoom %.1f s of play after the kick on average, %.1f s at most; the ball loose in the air %.1f s at most; headers a corner %.2f, %d at most"), N, WideSum / FMath::Max(1, Wides), WideMax, AirMax, Heads / float(FMath::Max(1, N)), HeadsMax);
	return Cnt.Num();
}
