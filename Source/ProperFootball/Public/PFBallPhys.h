// Ball physics from the v0.14 study (side-session notes: ball_physics_study.md): a size-5 ball, 0.43 kg, r 0.11 m.
//  - Air drag a = K * Cd(v) * v^2, Cd falling from 0.47 (slow) to 0.20 (fast) through the drag crisis near 12.5 m/s, in the air
//    and on the ground.
//  - On the ground a kicked ball first skids (sliding friction Mu*g; its spin r*w builds at 1.5*Mu*g, so the slip falls at
//    2.5*Mu*g), then rolls (rolling resistance A0 plus drag). Below 0.10 m/s it stops: no endless creep.
//  - A bounce keeps e = 0.72 - 0.015*|vz| of its fall (0.45 .. 0.72; heavy ground 0.10 less); friction in the contact takes
//    J = min(Mu*(1+e)*|vz|, 0.4*|slip|) off the pace and turns it into spin (backspin checks, topspin skips on). It rolls
//    once it comes up at under 0.6 m/s.
// Spin is kept as r*w along the ball's line (m/s, topspin +): pure rolling has Spin == ground speed.
#pragma once
#include "CoreMinimal.h"
#include "Misc/Parse.h"
#include "Misc/CommandLine.h"

namespace PFBallPhys
{
	constexpr float K = 0.053f;      // rho * A / (2m), 1/m
	constexpr float R = 0.11f;       // radius, m
	constexpr float GR = 9.81f;      // real gravity for friction (the match's flight gravity is its own, see PFMatch G)
	constexpr float StopV = 0.10f;   // m/s: slower than this and it has stopped
	constexpr float SpinTau = 10.f;  // s: spin decay in flight

	// B (1/s): v0.16 match grass - a resistance that grows with the ball's speed (the blades it combs through), on top of
	// the study's rolling resistance A0. The study's own surfaces (B 0) are kept for the physics test (StudySurface).
	struct FSurface { float A0 = 0.75f, Mu = 0.45f, EDrop = 0.f, B = 0.f; const TCHAR* Name = TEXT("dry"); };

	// the study's pitches (ball_physics_study.md): rain makes it slick, snow heavy
	inline FSurface StudySurface(int32 Weather)
	{
		FSurface S;
		if (Weather == 1) { S.A0 = 0.55f; S.Mu = 0.30f; S.Name = TEXT("wet"); }
		else if (Weather == 2) { S.A0 = 1.15f; S.Mu = 0.55f; S.EDrop = 0.10f; S.Name = TEXT("heavy"); }
		return S;
	}
	// v0.16 (owner: "if we mispass a ball, the ball continues to roll forever"): the match's grass is twice the study's
	// rolling resistance plus a speed-proportional drag (B), so a ball rolling at 10 m/s stops in about 16 m and 4 s (the
	// study's billiard-table turf: 30 m and 7.7 s), a 20 m/s drive in about 31 m (48 m). -pfoldroll: the study's grass.
	inline FSurface Surface(int32 Weather)
	{
		FSurface S = StudySurface(Weather);
		static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("pfoldroll"));
		if (!bOld) { S.A0 *= 2.f; S.B = Weather == 2 ? 0.14f : Weather == 1 ? 0.07f : 0.10f; }
		return S;
	}

	inline float Cd(float V) { return 0.20f + 0.27f / (1.f + FMath::Exp((V - 12.5f) / 1.5f)); }
	inline float Drag(float V) { return K * Cd(V) * V * V; }

	// in flight: drag (gravity is the caller's), spin decays
	inline void Air(FVector& V, float& Spin, float Dt)
	{
		const float S = V.Size();
		if (S > 0.01f) V -= V * (FMath::Min(Drag(S) * Dt, S) / S);
		Spin *= FMath::Exp(-Dt / SpinTau);
	}

	// on the grass: horizontal velocity and spin, one step
	inline void Ground(FVector2D& V, float& Spin, const FSurface& Sf, float Dt)
	{
		const float S = V.Size();
		if (S < StopV) { V = FVector2D::ZeroVector; Spin = 0.f; return; }
		const float Slip = S - Spin, Fr = Sf.Mu * GR, Gr = Sf.B * S;
		float Ns;
		if (Slip > 0.02f)          // skidding: friction slows it and spins it up
		{
			Ns = S - (Fr + Drag(S) + Gr) * Dt; Spin += 1.5f * Fr * Dt;
			if (Ns <= Spin) Spin = Ns = FMath::Max(Ns, 0.f);
		}
		else if (Slip < -0.02f)    // over-spun (topspin off a bounce): friction pulls it on
		{
			Ns = S + (Fr - Drag(S) - Gr) * Dt; Spin -= 1.5f * Fr * Dt;
			if (Ns >= Spin) Spin = Ns;
		}
		else { Ns = S - (Sf.A0 + Drag(S) + Gr) * Dt; Spin = Ns; }   // rolling
		if (Ns < StopV) { V = FVector2D::ZeroVector; Spin = 0.f; return; }
		V *= Ns / S;
	}

	// the ball hits the grass falling at V.Z < 0: returns true if it bounces up, false if it now rolls
	inline bool Bounce(FVector& V, float& Spin, const FSurface& Sf)
	{
		const float Vz = FMath::Abs(V.Z);
		const float E = FMath::Clamp(0.72f - 0.015f * Vz, 0.45f, 0.72f) - Sf.EDrop;
		FVector2D H(V.X, V.Y); const float S = H.Size();
		if (S > 0.01f)
		{
			const float Slip = S - Spin;
			const float J = FMath::Sign(Slip) * FMath::Min(Sf.Mu * (1.f + E) * Vz, 0.4f * FMath::Abs(Slip));
			const float Ns = FMath::Max(0.f, S - J); Spin += 1.5f * J;
			H *= Ns / S; V.X = H.X; V.Y = H.Y;
		}
		const float Up = E * Vz;
		if (Up < 0.6f) { V.Z = 0.f; return false; }
		V.Z = Up; return true;
	}

	// a ground ball struck at V0 with spin SpinFrac * V0: how far it goes before it is down to VEnd (and how long it takes)
	inline float GroundDist(float V0, float VEnd, float SpinFrac, const FSurface& Sf, float* OutT = nullptr, float Dt = 1.f / 120.f)
	{
		FVector2D V(V0, 0.f); float Spin = SpinFrac * V0, X = 0.f, T = 0.f;
		VEnd = FMath::Max(VEnd, StopV);
		while (V.X >= VEnd && T < 30.f) { Ground(V, Spin, Sf, Dt); X += V.X * Dt; T += Dt; }
		if (OutT) *OutT = T;
		return X;
	}

	// v0.25.1 fast25: one step of Ground for a ball along one line (V >= 0): the same sums without the second axis and the square root
	inline void Ground1(double& V, float& Spin, const FSurface& Sf, float Dt)
	{
		const float S = float(V);
		if (S < StopV) { V = 0.; Spin = 0.f; return; }
		const float Slip = S - Spin, Fr = Sf.Mu * GR, Gr = Sf.B * S;
		float Ns;
		if (Slip > 0.02f) { Ns = S - (Fr + Drag(S) + Gr) * Dt; Spin += 1.5f * Fr * Dt; if (Ns <= Spin) Spin = Ns = FMath::Max(Ns, 0.f); }
		else if (Slip < -0.02f) { Ns = S + (Fr - Drag(S) - Gr) * Dt; Spin -= 1.5f * Fr * Dt; if (Ns >= Spin) Spin = Ns; }
		else { Ns = S - (Sf.A0 + Drag(S) + Gr) * Dt; Spin = Ns; }
		if (Ns < StopV) { V = 0.; Spin = 0.f; return; }
		V *= Ns / S;
	}
	// GroundDist(V0, ..) < D, and no further than it takes to know (it only ever goes on)
	inline bool GroundShort(float V0, float VEnd, float SpinFrac, const FSurface& Sf, float Dt, float D)
	{
		double V = V0; float Spin = SpinFrac * V0, X = 0.f, T = 0.f;
		VEnd = FMath::Max(VEnd, StopV);
		while (V >= VEnd && T < 30.f) { Ground1(V, Spin, Sf, Dt); X += V * Dt; if (X >= D) return false; T += Dt; }
		return X < D;
	}
	// the same launch speed as LaunchFor's, at about a third of the work
	inline float LaunchFast(float D, float Arrive, float SpinFrac, const FSurface& Sf)
	{
		float Lo = FMath::Max(Arrive, StopV), Hi = 45.f;
		if (GroundShort(Hi, Arrive, SpinFrac, Sf, 1.f / 60.f, D)) return Hi;
		for (int32 i = 0; i < 26; ++i) { const float Mid = 0.5f * (Lo + Hi); if (GroundShort(Mid, Arrive, SpinFrac, Sf, 1.f / 60.f, D)) Lo = Mid; else Hi = Mid; }
		return 0.5f * (Lo + Hi);
	}

	// the launch speed for a ground ball to cover D metres and still be moving at Arrive m/s there
	inline float LaunchFor(float D, float Arrive, float SpinFrac, const FSurface& Sf)
	{
		float Lo = FMath::Max(Arrive, StopV), Hi = 45.f;
		if (GroundDist(Hi, Arrive, SpinFrac, Sf, nullptr, 1.f / 60.f) < D) return Hi;
		for (int32 i = 0; i < 26; ++i) { const float Mid = 0.5f * (Lo + Hi); if (GroundDist(Mid, Arrive, SpinFrac, Sf, nullptr, 1.f / 60.f) < D) Lo = Mid; else Hi = Mid; }
		return 0.5f * (Lo + Hi);
	}

	// pass error (study, section 6): 1-sigma line error (deg) and pace error (fraction of the pace), from the passing rating
	// (0..1), the pass length (m), the nearest opponent (m) and the angle between his facing and the pass (deg)
	inline void PassSigma(float Pass01, float Len, float OppDist, float BodyDeg, float& OutDeg, float& OutPace)
	{
		const float Pr = FMath::Clamp((3.f - OppDist) / 2.f, 0.f, 1.f), B = FMath::Clamp((BodyDeg - 30.f) / 120.f, 0.f, 1.f);
		OutDeg = FMath::Lerp(4.0f, 0.9f, Pass01) * (1.f + 0.5f * Len / 30.f) * (1.f + 1.2f * Pr * (1.f - 0.5f * Pass01)) * (1.f + B * B);
		OutPace = FMath::Lerp(0.12f, 0.025f, Pass01) * (1.f + 0.3f * Len / 30.f) * (1.f + 0.8f * Pr * (1.f - 0.5f * Pass01)) * (1.f + 0.6f * B * B);
	}
}
