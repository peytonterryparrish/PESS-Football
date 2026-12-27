// v0.15 the CARD STORE (owner: "a pixel card store that feels alive, and there's a man that says, what can I help you
// with? ... Make it 2.5D. Basically, it's a side scroller ... when you hit open packs, it'll literally be the card store").
// Your own man (the match sprite in your kit) walks through a pixel shop three screens wide with parallax layers; at a
// shelf A buys that pack, at the wall of 32 national packs A picks a nation first, at the counter the shopkeeper sells any
// pack from a list and buys your doubles. The art is GameData/UI/store/ (store.json: layers, shopkeeper, display spots);
// without it a plain shop is drawn so the screen always works. Shop pixels are drawn 2x (960 x 540 a screen).
#include "PFNation.h"
#include "PFFlow.h"
#include "PFGame.h"
#include "PFCore.h"
#include "PFSprites.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"

namespace PFStoreArt
{
	constexpr float S = 2.f;                 // design units per shop pixel
	constexpr float ViewW = 960.f;           // shop pixels across the screen
	constexpr float TapHitT = 0.42f, TapEndT = 1.0f;   // v0.16 the tap: the finger touches the pack, the pack opens
	const TCHAR* const StoreDir = TEXT("GameData/UI/store/");
	FBox2D Bx(const TArray<TSharedPtr<FJsonValue>>& A) { return A.Num() >= 4 ? FBox2D(FVector2D(A[0]->AsNumber(), A[1]->AsNumber()), FVector2D(A[0]->AsNumber() + A[2]->AsNumber(), A[1]->AsNumber() + A[3]->AsNumber())) : FBox2D(FVector2D(0, 0), FVector2D(1, 1)); }
}

using namespace PFStoreArt;

void UPFNation::StoreLoad()
{
	if (bStoreLoaded) return;
	bStoreLoaded = true;
	StorePack.Reset(); StoreNat.Reset(); StoreLayers.Reset(); StoreAmb.Reset(); KeeperIdle.Reset(); KeeperTalk.Reset();
	if (TSharedPtr<FJsonObject> J = PF::LoadJson(FString(PFStoreArt::StoreDir) + TEXT("store.json")))
	{
		bStoreArt = true;
		double V = 0; if (J->TryGetNumberField(TEXT("width"), V)) StoreW = V; if (J->TryGetNumberField(TEXT("floor_y"), V)) StoreFloor = V; if (J->TryGetNumberField(TEXT("counter_x"), V)) CounterX = V;
		const TArray<TSharedPtr<FJsonValue>>* A;
		if (J->TryGetArrayField(TEXT("walk"), A) && A->Num() == 2) { StoreX0 = (*A)[0]->AsNumber(); StoreX1 = (*A)[1]->AsNumber(); }
		if (J->TryGetArrayField(TEXT("layers"), A)) for (const TSharedPtr<FJsonValue>& L : *A)
		{
			const TSharedPtr<FJsonObject>& O = L->AsObject(); FStoreLayer Ly; Ly.Tex = FString(PFStoreArt::StoreDir) + O->GetStringField(TEXT("tex"));
			if (O->TryGetNumberField(TEXT("parallax"), V)) Ly.Par = V; Ly.X = O->HasField(TEXT("x")) ? O->GetNumberField(TEXT("x")) : 0.; Ly.Y = O->HasField(TEXT("y")) ? O->GetNumberField(TEXT("y")) : 0.;
			StoreLayers.Add(Ly);
		}
		const TSharedPtr<FJsonObject>* K;
		if (J->TryGetObjectField(TEXT("keeper"), K))
		{
			KeeperX = (*K)->GetNumberField(TEXT("x")); KeeperY = (*K)->GetNumberField(TEXT("y")); if ((*K)->TryGetNumberField(TEXT("dt"), V)) KeeperDt = V;
			if ((*K)->TryGetArrayField(TEXT("idle"), A)) for (const TSharedPtr<FJsonValue>& F : *A) KeeperIdle.Add(FString(PFStoreArt::StoreDir) + F->AsString());
			if ((*K)->TryGetArrayField(TEXT("talk"), A)) for (const TSharedPtr<FJsonValue>& F : *A) KeeperTalk.Add(FString(PFStoreArt::StoreDir) + F->AsString());
		}
		if (J->TryGetArrayField(TEXT("ambient"), A)) for (const TSharedPtr<FJsonValue>& L : *A)
		{
			const TSharedPtr<FJsonObject>& O = L->AsObject(); FStoreAmb Am; const TArray<TSharedPtr<FJsonValue>>* Fr;
			if (O->TryGetArrayField(TEXT("frames"), Fr)) for (const TSharedPtr<FJsonValue>& F : *Fr) Am.Frames.Add(FString(PFStoreArt::StoreDir) + F->AsString());
			if (O->TryGetNumberField(TEXT("dt"), V)) Am.Dt = V; Am.X = O->GetNumberField(TEXT("x")); Am.Y = O->GetNumberField(TEXT("y")); if (O->TryGetNumberField(TEXT("parallax"), V)) Am.Par = V;
			if (Am.Frames.Num()) StoreAmb.Add(Am);
		}
		// v0.18 (owner: "I also gave you textures for inside of the shop"): the shop and the street outside in the owner's own
		// material tiles (room2.png, far2.png: Tools/coupe/store_tiles.py); -pfnoshop2 the v0.15 paint
		if (PF::Ship(TEXT("shop2")))
			for (FStoreLayer& L : StoreLayers)
				for (const TCHAR* Nm : { TEXT("room"), TEXT("far") })
				{
					const FString Old = FString(PFStoreArt::StoreDir) + Nm + TEXT(".png"), New = FString(PFStoreArt::StoreDir) + Nm + TEXT("2.png");
					if (L.Tex == Old && FPaths::FileExists(PF::DataPath(New))) L.Tex = New;
				}
		// v0.18 street2 (the owner marked it best on the board: ship state, -pfnostreet2 = v0.18's first street): tricolour banners on the street's lampposts (far2s.png)
		if (PF::Ship(TEXT("street2")))
			for (FStoreLayer& L : StoreLayers)
				if (L.Tex == FString(PFStoreArt::StoreDir) + TEXT("far2.png") && FPaths::FileExists(PF::DataPath(FString(PFStoreArt::StoreDir) + TEXT("far2s.png")))) L.Tex = FString(PFStoreArt::StoreDir) + TEXT("far2s.png");
		// v0.19.5 (candidates, off): the room and the street drawn one picture pixel a screen pixel
		for (FStoreLayer& L : StoreLayers)
		{
			const FString Fn = FPaths::GetBaseFilename(L.Tex); const TCHAR* Nw = nullptr;
			if (Fn == TEXT("room2") && PF::Ship(TEXT("storeroom"))) Nw = TEXT("room4s"); else if (Fn == TEXT("near") && PF::Ship(TEXT("storeroom"))) Nw = TEXT("near4s"); else if (Fn.StartsWith(TEXT("far2")) && PF::Ship(TEXT("storestreet"))) Nw = TEXT("far4s");
			const FString New = FString(PFStoreArt::StoreDir) + (Nw ? Nw : TEXT("")) + TEXT(".png"); if (Nw && FPaths::FileExists(PF::DataPath(New))) { L.Tex = New; L.Px = 2.f; }
		}
		if (Shop29())   // v0.29 the photographed shop (PFStore29.cpp): the same world, its own street and room; what stands in front is drawn thing by thing
		{
			StoreLayers.RemoveAll([](const FStoreLayer& L) { return L.Par > 1.f; });
			for (FStoreLayer& L : StoreLayers) { if (L.Par < 0.999f) { L.Tex = Shop29Tex(FString(StoreDir) + TEXT("far29.png")); L.Px = 2.f; } else { L.Tex = Shop29Tex(FString(StoreDir) + TEXT("room29.png")); L.Px = 8.f / 3.f; } }
			StoreAmb.Reset();
		}
		ClerkLoad();
		if (J->TryGetArrayField(TEXT("packs"), A)) for (const TSharedPtr<FJsonValue>& B : *A) StorePack.Add(PFStoreArt::Bx(B->AsArray()));
		if (J->TryGetArrayField(TEXT("nations"), A)) for (const TSharedPtr<FJsonValue>& B : *A) StoreNat.Add(PFStoreArt::Bx(B->AsArray()));
		if (J->TryGetArrayField(TEXT("promo"), A) && A->Num() == 4) StorePromo = PFStoreArt::Bx(*A);
	}
	// v0.16 the street outside: traffic and walkers in far.png's pixels; the far layer moves up so the road shows in the window
	StreetCars.Reset(); StreetBikes.Reset(); StreetWalk.Reset(); StreetLanes.Reset(); bStreet = false;
	if (TSharedPtr<FJsonObject> J = PF::LoadJson(FString(PFStoreArt::StoreDir) + TEXT("street/street.json")))
	{
		double V = 0; const TArray<TSharedPtr<FJsonValue>>* A;
		if (J->TryGetNumberField(TEXT("far_y"), V)) StreetFarY = V; if (J->TryGetNumberField(TEXT("parallax"), V)) StreetPar = V;
		if (J->TryGetArrayField(TEXT("loop"), A) && A->Num() == 2) { StreetL0 = (*A)[0]->AsNumber(); StreetL1 = (*A)[1]->AsNumber(); }
		auto Kind = [](const TSharedPtr<FJsonObject>& O) { FStreetKind K; double V = 0; K.Tex = Shop29Tex(FString(PFStoreArt::StoreDir) + O->GetStringField(TEXT("tex"))); K.N = FMath::Max(1, int32(O->GetNumberField(TEXT("n")))); K.W = O->GetNumberField(TEXT("w")); K.H = O->GetNumberField(TEXT("h"));
			if (O->TryGetNumberField(TEXT("speed"), V)) K.Speed = V; if (O->TryGetNumberField(TEXT("stride"), V)) K.Stride = FMath::Max(0.5, V); if (O->TryGetNumberField(TEXT("wheel"), V)) K.Wheel = V; if (O->TryGetNumberField(TEXT("weight"), V)) K.Weight = V;
			if (O->TryGetNumberField(TEXT("scale"), V) && V == 1.) K.Px = 2.f; if (O->TryGetNumberField(TEXT("x"), V)) K.X = V; if (O->TryGetNumberField(TEXT("y"), V)) K.Y = V; return K; };
		if (J->TryGetArrayField(TEXT("vehicles"), A)) for (const TSharedPtr<FJsonValue>& L : *A) { const TSharedPtr<FJsonObject>& O = L->AsObject(); (O->GetStringField(TEXT("kind")) == TEXT("bike") ? StreetBikes : StreetCars).Add(Kind(O)); }
		if (J->TryGetArrayField(TEXT("walkers"), A)) for (const TSharedPtr<FJsonValue>& L : *A) StreetWalk.Add(Kind(L->AsObject()));
		if (J->TryGetArrayField(TEXT("lanes"), A)) for (const TSharedPtr<FJsonValue>& L : *A)
		{
			const TSharedPtr<FJsonObject>& O = L->AsObject(); FStreetLane Ln; const FString Kd = O->GetStringField(TEXT("kind"));
			Ln.Y = O->GetNumberField(TEXT("y")); Ln.Kind = Kd == TEXT("car") ? 2 : Kd == TEXT("bike") ? 1 : 0;
			if (O->TryGetNumberField(TEXT("dir"), V)) Ln.Dir = int32(V); if (O->TryGetNumberField(TEXT("speed"), V)) Ln.Speed = V; Ln.Slots = O->TryGetNumberField(TEXT("slots"), V) ? int32(V) : 7;
			StreetLanes.Add(Ln);
		}
		// v0.18 street2 (owner: best; -pfnostreet2 turns it off): the new 1998 cars, vans, moped, bus and walkers (and a busier street: "slots")
		// (street/street2.json) join the street's own; "only": true has them alone
		if (PF::Ship(TEXT("street2")))
			if (TSharedPtr<FJsonObject> J2 = PF::LoadJson(FString(PFStoreArt::StoreDir) + TEXT("street/street2.json")))
			{
				bool bOnly = false; J2->TryGetBoolField(TEXT("only"), bOnly);
				TArray<FStreetKind> Cars, Bikes, Walk;
				if (J2->TryGetArrayField(TEXT("vehicles"), A)) for (const TSharedPtr<FJsonValue>& L : *A) { const TSharedPtr<FJsonObject>& O = L->AsObject(); (O->GetStringField(TEXT("kind")) == TEXT("bike") ? Bikes : Cars).Add(Kind(O)); }
				if (J2->TryGetArrayField(TEXT("walkers"), A)) for (const TSharedPtr<FJsonValue>& L : *A) Walk.Add(Kind(L->AsObject()));
				if (bOnly) { if (Cars.Num()) StreetCars.Reset(); if (Bikes.Num()) StreetBikes.Reset(); if (Walk.Num()) StreetWalk.Reset(); }
				StreetCars.Append(Cars); StreetBikes.Append(Bikes); StreetWalk.Append(Walk);
				const TSharedPtr<FJsonObject>* Sl; if (J2->TryGetObjectField(TEXT("slots"), Sl)) for (FStreetLane& Ln : StreetLanes) { double M = 0; if ((*Sl)->TryGetNumberField(Ln.Kind == 2 ? TEXT("car") : Ln.Kind == 1 ? TEXT("bike") : TEXT("walk"), M)) Ln.Slots = FMath::Max(1, int32(Ln.Slots * M + 0.5)); }
				UE_LOG(LogPF, Display, TEXT("PFSTORE street2: %d cars, %d bikes, %d walkers (only %d)"), Cars.Num(), Bikes.Num(), Walk.Num(), bOnly ? 1 : 0);
			}
		StreetStay.Reset();
		if (PF::Ship(TEXT("storestreet")))
			if (TSharedPtr<FJsonObject> J3 = PF::LoadJson(FString(PFStoreArt::StoreDir) + TEXT("street/street19.json")))
			{
				if (J3->TryGetArrayField(TEXT("walkers"), A) && A->Num()) { StreetWalk.Reset(); for (const TSharedPtr<FJsonValue>& L : *A) StreetWalk.Add(Kind(L->AsObject())); }
				if (J3->TryGetArrayField(TEXT("idlers"), A)) for (const TSharedPtr<FJsonValue>& L : *A) { FStreetKind K = Kind(L->AsObject()); double M = 0; K.Stride = L->AsObject()->TryGetNumberField(TEXT("dt"), M) ? M : 0.12; StreetStay.Add(K); }
				UE_LOG(LogPF, Display, TEXT("PFSTORE street19: %d walkers, %d who stay"), StreetWalk.Num(), StreetStay.Num());
			}
		bStreet = StreetLanes.Num() > 0 && (StreetCars.Num() || StreetWalk.Num());
		if (bStreet) for (FStoreLayer& L : StoreLayers) if (L.Tex.EndsWith(TEXT("far.png")) || L.Tex.EndsWith(TEXT("far2.png")) || L.Tex.EndsWith(TEXT("far2s.png")) || L.Tex.EndsWith(TEXT("far4s.png")) || L.Tex.EndsWith(TEXT("far29.png"))) { L.Y = StreetFarY; StreetPar = L.Par; }
	}
	// a plain shop when the art is not there (or is missing spots)
	if (StorePack.Num() < 5) { StorePack.Reset(); for (int32 i = 0; i < 5; ++i) StorePack.Add(FBox2D(FVector2D(560 + i * 190, 236), FVector2D(560 + i * 190 + 80, 236 + 112))); }
	if (StoreNat.Num() < 32) { StoreNat.Reset(); for (int32 i = 0; i < 32; ++i) StoreNat.Add(FBox2D(FVector2D(1600 + (i % 8) * 70, 110 + (i / 8) * 80), FVector2D(1600 + (i % 8) * 70 + 52, 110 + (i / 8) * 80 + 70))); }
	if (!bStoreArt) { StoreW = 2880; StoreFloor = 470; StoreX0 = 60; StoreX1 = 2820; CounterX = 2420; KeeperX = 2520; KeeperY = 250; }
}

void UPFNation::StoreEnter()
{
	Load(); StoreLoad(); PromoRefresh();
	StoreX = StoreX0 + 120.f; StoreTarget = -1.f; StoreFace = 1; StoreWalk = 0.f; bWallPick = false; bCounterMenu = false; StoreT = 0.f; TapT = -1.f; TapWhat = -1;
	TalkLine = TEXT("WHAT CAN I HELP YOU WITH?"); TalkT = 0.f;   // v0.19.4: he speaks when one comes to the counter, not from beyond the edge of the picture
	// your man, in your kit (the match's recoloured set, kept for the next time)
	if (!Walker.IsValid() || WalkerKit != KitNation)
	{
		Walker = MakeShared<FPFSpriteSet>(); WalkerKit = KitNation;
		if (!Walker->Load(FString::Printf(TEXT("W98/%s_player"), *KitNation))) Walker.Reset();
		else if (PF::Ship(TEXT("storesharp")) && Walker->Atlas) { Walker->Atlas->Filter = TF_Nearest; Walker->Atlas->UpdateResource(); }   // v0.20: hard pixels, as the shop round him (he was drawn smoothed)
	}
}

void UPFNation::StoreTick(float Dt, const FPFPadState& Pad)
{
	UPFFlow* Fl = F(); if (!Fl) return;
	StoreT += Dt; TalkT = FMath::Max(0.f, TalkT - Dt);
	StoreFxWarm(); ClerkTick(Dt); if (bClerkOpen || Screen == EPFNScreen::Open) return;   // v0.19.5: he is handing the pack over
	auto Pick = [Fl]() { Fl->PlaySfx(TEXT("ui_select"), 0.6f); }; auto Move = [Fl]() { Fl->PlaySfx(TEXT("ui_move"), 0.5f); };
	// v0.16 the tap: he walks under it, jumps with his arm up and touches the pack with a finger, then it opens
	if (TapT >= 0.f)
	{
		if (FMath::Abs(TapX - StoreX) > 3.f && TapWalkT < 1.2f)
		{
			TapWalkT += Dt; const float D = TapX - StoreX; StoreFace = D > 0 ? 1 : -1;
			StoreX += FMath::Sign(D) * FMath::Min(FMath::Abs(D), 300.f * Dt); StoreWalk += Dt * 300.f / (ShopMan() ? 190.f : 120.f);
		}
		else
		{
			StoreWalk = 0.f; StoreX = TapX;
			const bool bBefore = TapT < TapHitT; TapT += Dt;
			if (bBefore && TapT >= TapHitT) { bTapHit = true; Fl->PlaySfx(TEXT("ui_select"), 0.9f); }
			if (TapT >= TapEndT) { TapT = -1.f; TapWhat = -1; Screen = EPFNScreen::Open; }
		}
		StoreCam = FMath::Clamp(StoreX - ViewW * 0.5f, 0.f, FMath::Max(0.f, StoreW - ViewW));
		return;
	}
	auto Buy = [&](int32 Pack, int32 Tap)
	{
		if (BuyPack(Pack, false))
		{
			Pick(); bWallPick = bCounterMenu = false;
			if (Tap < 0 && ClerkPlay(TEXT("give"))) { bClerkOpen = true; TalkT = 0.f; return; }   // v0.19.5 over the counter
			if (Tap < 0 || !Walker.IsValid()) { Screen = EPFNScreen::Open; return; }
			// where his finger has to go: the pack's bottom edge, a little inside
			const FBox2D& B = Tap < 5 ? StorePack[Tap] : Tap == 5 ? StoreNat[FMath::Clamp(PackNation, 0, StoreNat.Num() - 1)] : StorePromo;
			const FPFFrame& Up = Walker->Get(EPFDir::N, FName(TEXT("celebrate_04_f07")));
			const float Reach = Up.bValid && Up.bRect ? -Up.Off.Y : 117.f, Need = (StoreFloor - Reach) - (B.Max.Y - 10.f);
			TapT = 0.f; TapWalkT = 0.f; TapWhat = Tap; bTapHit = false; TapX = B.GetCenter().X + 2.f;
			TapLift = FMath::Clamp(Need, 8.f, 60.f); TapDrop = FMath::Max(0.f, Need - 60.f);
			// v0.21.2: the big man reaches as high as the pack hangs and jumps only for what is above his full stretch
			float Hx = 0.f, Jp = 0.f; if (ShopManReach(StoreFloor - (B.Max.Y - 10.f), Hx, Jp)) { TapX = B.GetCenter().X + 2.f - Hx; TapLift = FMath::Min(Jp, 70.f); TapDrop = FMath::Max(0.f, Jp - 70.f); }
		}
		else if (Pack == PackPromoIdx && PromoLeft() <= 0) { TalkLine = TEXT("THAT'S YOUR FIVE PROMO PACKS THIS WEEK. A NEW GROUP ON MONDAY!"); TalkT = 3.5f; Fl->PlaySfx(TEXT("ui_back"), 0.5f); }
		else { TalkLine = FString::Printf(TEXT("THAT ONE IS %d FRANCS. WIN SOME MATCHES!"), PackPrice[Pack]); TalkT = 3.f; Fl->PlaySfx(TEXT("ui_back"), 0.5f); }
	};
	// the counter's list: every pack, then selling the doubles
	if (bCounterMenu)
	{
		const int32 N = NumPacks + 1;
		if (Pad.pDown) { CounterSel = (CounterSel + 1) % N; Move(); }
		if (Pad.pUp) { CounterSel = (CounterSel + N - 1) % N; Move(); }
		if (CounterSel == PackNationIdx && (Pad.pLeft || Pad.pRight)) { PackNation = (PackNation + (Pad.pRight ? 1 : 31)) % 32; Move(); }
		if (Pad.pA)
		{
			if (CounterSel < NumPacks) Buy(CounterSel, -1);
			else { const int64 V = SellDoubles(true); if (V <= 0 || !Fl->Play26(TEXT("s26_coin"), 0.9f)) Pick(); TalkLine = V > 0 ? FString::Printf(TEXT("YOUR DOUBLES? %lld FRANCS. DEAL!"), V) : FString(TEXT("YOU HAVE NO DOUBLES TO SELL.")); TalkT = 3.5f; }
		}
		else if (Pad.pB) { bCounterMenu = false; Move(); }
		return;
	}
	static const bool bMouse26 = PF::Ship(TEXT("team26"));
	// the wall of nations: pick one, A buys its pack
	if (bWallPick)
	{
		const int32 Was = PackNation;
		if (Pad.pRight) PackNation = FMath::Min(31, PackNation + 1); if (Pad.pLeft) PackNation = FMath::Max(0, PackNation - 1);
		if (Pad.pDown && PackNation + 8 < 32) PackNation += 8; if (Pad.pUp && PackNation >= 8) PackNation -= 8;
		bool bBuyIt = Pad.pA;
		if (bMouse26 && Pad.pClick && !Pad.pA && Fl->MouseU.X >= 0.f)   // v0.26: a click takes a nation's pack in the hand, a second one buys it
		{ const FVector2D M(StoreCam + Fl->MouseU.X / S, Fl->MouseU.Y / S); for (int32 i = 0; i < 32; ++i) if (StoreNat[i].IsInside(M)) { bBuyIt = i == PackNation; PackNation = i; break; } }
		if (Was != PackNation) Move();
		if (bBuyIt) Buy(PackNationIdx, 5);
		else if (Pad.pB) { bWallPick = false; Move(); }
		return;
	}
	// walking: the stick or the arrows, or a click on a shelf walks him there
	const float Cam = StoreCam;
	bool bGo26 = Pad.pA; if (bGo26 && Pad.pClick && bMouse26) StoreTarget = -1.f;
	if (Pad.pClick && Fl->MouseU.X >= 0.f && !(bMouse26 && (Pad.pA || Pad.pB || Pad.pX || Pad.pY || Fl->MouseU.Y > 1015.f)))   // v0.26: a click on A:BUY is A, not a walk
	{
		const FVector2D M(Cam + Fl->MouseU.X / S, Fl->MouseU.Y / S);
		StoreTarget = FMath::Clamp(M.X, StoreX0, StoreX1);
		for (int32 i = 0; i < 5; ++i) if (StorePack[i].ExpandBy(10).IsInside(M)) StoreTarget = StorePack[i].GetCenter().X;
		for (int32 i = 0; i < 32; ++i) if (StoreNat[i].IsInside(M)) { StoreTarget = (StoreNat[0].Min.X + StoreNat[31].Max.X) * 0.5f; PackNation = i; }
		if (StorePromo.ExpandBy(20).IsInside(M)) StoreTarget = StorePromo.GetCenter().X;
		// v0.26: a click on what he stands at buys it (or opens the wall, or the counter)
		if (bMouse26 && StoreNear >= 0 && ((StoreNear < 5 && StorePack[StoreNear].ExpandBy(10).IsInside(M)) || (StoreNear == 5 && StoreNat.ContainsByPredicate([&M](const FBox2D& B) { return B.IsInside(M); })) || (StoreNear == 6 && FMath::Abs(M.X - CounterX) < 110.f) || (StoreNear == 7 && StorePromo.ExpandBy(20).IsInside(M)))) { bGo26 = true; StoreTarget = -1.f; }
	}
	float Mx = FMath::Abs(Pad.Move.X) > 0.25f ? FMath::Sign(Pad.Move.X) : 0.f;
	if (Mx != 0.f) StoreTarget = -1.f;
	else if (StoreTarget >= 0.f) { const float D = StoreTarget - StoreX; if (FMath::Abs(D) < 4.f) StoreTarget = -1.f; else Mx = FMath::Sign(D); }
	const float Speed = Pad.bSprint ? 300.f : 190.f;   // shop pixels a second
	if (Mx != 0.f) { StoreFace = Mx > 0 ? 1 : -1; StoreX = FMath::Clamp(StoreX + Mx * Speed * Dt, StoreX0, StoreX1); StoreWalk += Dt * Speed / (ShopMan() ? 190.f : 120.f); } else StoreWalk = 0.f;
	StoreCam = FMath::Clamp(StoreX - ViewW * 0.5f, 0.f, FMath::Max(0.f, StoreW - ViewW));
	// what he stands at
	StoreNear = -1;
	for (int32 i = 0; i < 5; ++i) if (FMath::Abs(StorePack[i].GetCenter().X - StoreX) < FMath::Max(48.f, StorePack[i].GetSize().X * 0.7f)) StoreNear = i;
	if (StoreNear < 0 && StoreX > StoreNat[0].Min.X - 30 && StoreX < StoreNat[31].Max.X + 30) StoreNear = 5;
	if (StoreNear < 0 && FMath::Abs(StoreX - CounterX) < 90.f) StoreNear = 6;
	if (StoreNear < 0 && FMath::Abs(StoreX - StorePromo.GetCenter().X) < 64.f) StoreNear = 7;   // v0.15.1 the promo stand
	static int32 WasNear = -1;
	if (StoreNear == 6 && WasNear != 6) { ClerkPlay(TEXT("greet")); TalkLine = TEXT("WHAT CAN I HELP YOU WITH?"); TalkT = 3.f; }
	if (StoreNear == 7 && WasNear != 7 && PromoLeft() <= 0) { TalkLine = PromoLeft() > 0 ? FString::Printf(TEXT("THIS WEEK'S PROMO: %s! FIVE PACKS A CUSTOMER."), *PromoGroupName()) : FString(TEXT("NO MORE PROMO FOR YOU THIS WEEK. A NEW GROUP ON MONDAY!")); TalkT = 3.5f; }   // v0.19.4: the strip at the top has the promo already
	WasNear = StoreNear;
	if (bGo26 && Mx == 0.f)
	{
		static const int32 Shelf[5] = { 0, 1, 2, 3, 4 };   // the shelf spots run ROOKIE .. ICON
		if (StoreNear >= 0 && StoreNear < 5) Buy(Shelf[StoreNear], StoreNear);
		else if (StoreNear == 5) { bWallPick = true; Pick(); TalkLine = TEXT("EVERY NATION HAS ITS OWN PACK."); TalkT = 2.5f; }
		else if (StoreNear == 6) { bCounterMenu = true; CounterSel = 1; Pick(); TalkLine = TEXT("WHAT CAN I HELP YOU WITH?"); TalkT = 4.f; }
		else if (StoreNear == 7) Buy(PackPromoIdx, 7);
	}
	else if (Pad.pY) { const int64 V = SellDoubles(true); if (V <= 0 || !Fl->Play26(TEXT("s26_coin"), 0.9f)) Pick(); TalkLine = V > 0 ? FString::Printf(TEXT("YOUR DOUBLES? %lld FRANCS. DEAL!"), V) : FString(TEXT("YOU HAVE NO DOUBLES TO SELL.")); TalkT = 3.5f; }
	else if (Pad.pB) { Screen = EPFNScreen::Hub; Sel = 3; Fl->PlaySfx(TEXT("ui_back"), 0.5f); }
}

void UPFNation::StoreDraw(UCanvas* C)
{
	UPFFlow* Fl = F(); if (!Fl) return;
	StoreLoad();
	const FLinearColor Wt = FLinearColor::White, Gold = PFHex(0xFFD23C), Soft = PFHex(0xA9B0D0);
	const float Cam = StoreCam; const bool b29 = Shop29() && bStoreArt;
	auto ToD = [&](float X, float Y, float Par = 1.f) { return FVector2D((X - Cam * Par) * S, Y * S); };   // shop pixels to design units
	auto Layer = [&](const FStoreLayer& L)
	{
		UTexture2D* T = Fl->GetTex(b29 ? L.Tex : L.Tex + TEXT("#n")); if (!T) return;
		const float Tw = T->GetSizeX() / L.Px, Th = T->GetSizeY() / L.Px, U0 = FMath::Max(0.f, Cam * L.Par - L.X), U1 = FMath::Min(Tw, U0 + ViewW);
		if (U1 <= U0) return;
		const FVector2D A = Fl->DP((L.X + U0 - Cam * L.Par) * S, L.Y * S), B = Fl->DP((L.X + U1 - Cam * L.Par) * S, (L.Y + Th) * S);
		Fl->TexUV(C, T, A.X, A.Y, B.X - A.X, B.Y - A.Y, U0 * L.Px, 0, U1 * L.Px, Th * L.Px, Wt);
	};
	auto Sprite = [&](const FString& Path, float X, float Y, float Par, float A = 1.f)
	{
		UTexture2D* T = Fl->GetTex(Path + TEXT("#n")); if (!T) return;
		const FVector2D P = ToD(X, Y, Par); Fl->DTex(C, Path + TEXT("#n"), P.X, P.Y, T->GetSizeX() * S, T->GetSizeY() * S, FLinearColor(1, 1, 1, A));
	};
	// v0.16 the street through the window: walkers on the far pavement, bikes, then the two lanes of traffic. Every slot
	// runs round a loop wider than the street, so nothing is kept between frames; which car comes round is hashed per lap
	auto Street = [&]()
	{
		if (!bStreet) return;
		const float Tm = StoreT + 41.f, Len = FMath::Max(400.f, StreetL1 - StreetL0);
		auto Hs = [](uint32 a) { a ^= a >> 16; a *= 0x7feb352dU; a ^= a >> 15; a *= 0x846ca68bU; a ^= a >> 16; return a; };
		auto Put = [&](const FStreetKind& K, int32 Fr, float Xc, float Yb, bool bLeft)
		{
			const float Kw = K.W / K.Px, Kh = K.H / K.Px, X0 = FMath::RoundToFloat((Xc - Kw * 0.5f) * K.Px) / K.Px, Y0 = Yb - Kh + 1.f + StreetFarY, Sx = (X0 - Cam * StreetPar) * S;
			if (Sx > 1980.f || Sx + Kw * S < -60.f) return;
			UTexture2D* T = Fl->GetTex(K.Tex.Contains(TEXT("/store29/")) ? K.Tex : K.Tex + TEXT("#n")); if (!T) return;
			const FVector2D A = Fl->DP(Sx, Y0 * S), B = Fl->DP(Sx + Kw * S, (Y0 + Kh) * S);
			const float U0 = float(((Fr % K.N) + K.N) % K.N) * K.W, U1 = U0 + K.W;
			Fl->TexUV(C, T, A.X, A.Y, B.X - A.X, B.Y - A.Y, bLeft ? U1 : U0, 0, bLeft ? U0 : U1, K.H, Wt);
		};
		for (int32 i = 0; i < StreetStay.Num(); ++i) { const FStreetKind& K = StreetStay[i]; Put(K, int32((StoreT + i * 1.37f) / FMath::Max(0.03f, K.Stride)), K.X, K.Y, false); }   // v0.19.5 those who stay: a cafe table, friends talking
		for (int32 li = 0; li < StreetLanes.Num(); ++li)
		{
			const FStreetLane& Ln = StreetLanes[li];
			const TArray<FStreetKind>& Ks = Ln.Kind == 2 ? StreetCars : Ln.Kind == 1 ? StreetBikes : StreetWalk;
			if (!Ks.Num()) continue;
			for (int32 s = 0; s < Ln.Slots; ++s)
			{
				const uint32 H0 = Hs(uint32(li * 7919 + s * 104729 + 17));
				if (Ln.Kind == 0)
				{
					// a walker keeps his slot: his own pace and his own way along the pavement
					const FStreetKind& K = Ks[(s * 3 + li * 5) % Ks.Num()]; const bool bLeft = (H0 & 1) != 0;
					const float U = (H0 % 1000) / 1000.f * Len + Tm * K.Speed, P = FMath::Fmod(U, Len);
					Put(K, int32(U / K.Stride), bLeft ? StreetL1 - P : StreetL0 + P, Ln.Y + float((H0 >> 3) % 3), bLeft);
					continue;
				}
				const float U = s * Len / Ln.Slots + float(H0 % 97) + Tm * Ln.Speed; const int32 It = FMath::FloorToInt(U / Len);
				const uint32 H1 = Hs(H0 + uint32(It) * 2654435761u);
				if (H1 % 100 < (Ln.Kind == 2 ? 22u : 40u)) continue;   // a gap in the traffic this time round
				float Wsum = 0.f; for (const FStreetKind& K : Ks) Wsum += K.Weight;
				float Pk = float((H1 >> 8) % 10000) / 10000.f * Wsum; int32 Ki = 0;
				for (; Ki < Ks.Num() - 1; ++Ki) { Pk -= Ks[Ki].Weight; if (Pk < 0.f) break; }
				const FStreetKind& K = Ks[Ki]; const bool bLeft = Ln.Dir < 0;
				const float P = FMath::Fmod(U, Len) + float((H1 >> 20) % 40), X = bLeft ? StreetL1 - P : StreetL0 + P;
				{ const float Sx = (FMath::RoundToFloat(X - K.W * 0.5f) + 3.f - Cam * StreetPar) * S; if (Sx < 1980.f && Sx + K.W * S > -60.f) Fl->DBox(C, Sx, (Ln.Y + StreetFarY - 1.f) * S, (K.W - 6.f) * S, 2.f * S, PFHex(0x000000, 0.22f)); }
				Put(K, int32(U * K.Wheel), X, Ln.Y, bLeft);
			}
		}
	};
	// v0.16 the pack he taps: it jumps under his finger and flashes; a high one on the wall slides down to meet it
	const float TapFx = TapT >= 0.f && bTapHit ? FMath::Clamp(1.f - (TapT - TapHitT) / 0.4f, 0.f, 1.f) : 0.f;
	const float TapShk = TapFx * 3.f * FMath::Sin(StoreT * 70.f), TapDip = TapT >= 0.f ? TapDrop * FMath::SmoothStep(0.05f, 0.38f, TapT) : 0.f;
	Fl->Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x120A08));
	Fl->BeginLayout(C);
	// the back of the shop (the street, then the room over it with its windows open)
	if (bStoreArt)
	{
		for (const FStoreLayer& L : StoreLayers) if (L.Par < 0.999f) Layer(L);
		Street();
		for (const FStoreLayer& L : StoreLayers) if (L.Par >= 0.999f && L.Par <= 1.f) Layer(L);
	}
	else
	{
		// the plain shop: a papered wall with a dado rail, a tiled floor, shelves, a counter
		const FVector2D W0 = ToD(0, 0); const float Ww = StoreW * S;
		Fl->DBox(C, W0.X, 0, Ww, 330 * S, PFHex(0x6B3A24)); for (float x = 0; x < StoreW; x += 24) Fl->DBox(C, ToD(x, 0).X, 0, 8 * S, 330 * S, PFHex(0x5E3220));
		Fl->DBox(C, W0.X, 320 * S, Ww, 14 * S, PFHex(0x3A1E12)); Fl->DBox(C, W0.X, 334 * S, Ww, (StoreFloor - 334) * S, PFHex(0x8A5A34));
		for (float x = 0; x < StoreW; x += 40) for (float y = 0; y < 3; ++y) Fl->DBox(C, ToD(x + (int32(y) % 2) * 20, 0).X, (334 + y * 46) * S, 20 * S, 46 * S, PFHex(0x7A4C2C));
		Fl->DBox(C, W0.X, StoreFloor * S, Ww, (540 - StoreFloor) * S, PFHex(0x3E2A1C)); for (float x = 0; x < StoreW; x += 32) Fl->DBox(C, ToD(x, 0).X, StoreFloor * S, 16 * S, (540 - StoreFloor) * S, PFHex(0x4A3222));
		for (int32 i = 0; i < 5; ++i) { const FBox2D& B = StorePack[i]; const FVector2D P = ToD(B.Min.X - 16, B.Max.Y); Fl->DBox(C, P.X, P.Y, (B.GetSize().X + 32) * S, 8 * S, PFHex(0x2A160C)); Fl->DBox(C, P.X, P.Y - 150 * S, 4 * S, 158 * S, PFHex(0x2A160C)); }
		{ const FVector2D P = ToD(StoreNat[0].Min.X - 20, StoreNat[0].Min.Y - 20); Fl->DBox(C, P.X, P.Y, (StoreNat[31].Max.X - StoreNat[0].Min.X + 40) * S, (StoreNat[31].Max.Y - StoreNat[0].Min.Y + 40) * S, PFHex(0x2E3A5A)); }
		{ const FVector2D P = ToD(KeeperX - 40, KeeperY - 10); Fl->DBox(C, P.X + 40 * S, P.Y + 20 * S, 60 * S, 90 * S, PFHex(0x2C2C3A)); Fl->DBox(C, P.X + 52 * S, P.Y - 10 * S, 36 * S, 36 * S, PFHex(0xE0A070)); }
		{ const FVector2D P = ToD(KeeperX - 140, 330); Fl->DBox(C, P.X, P.Y, 320 * S, (StoreFloor - 330) * S, PFHex(0x4A2614)); Fl->DBox(C, P.X, P.Y, 320 * S, 12 * S, PFHex(0x8A5030)); }
		const FVector2D Sg = ToD(150, 40); Fl->CPx(C, TEXT("LE COIN DES CARTES"), Sg.X + 300, Sg.Y, 2.f, EPFAlign::Center);
	}
	// v0.19.5: before the new houses the neon hangs higher, clear of the cafe's own lettering
	static const bool bNeonUp = PF::Ship(TEXT("storestreet"));
	for (const FStoreAmb& Am : StoreAmb) Sprite(Am.Frames[int32(StoreT / FMath::Max(0.03f, Am.Dt)) % Am.Frames.Num()], Am.X, Am.Y - (bNeonUp && Am.Frames[0].Contains(TEXT("neon")) ? 46.f : 0.f), Am.Par);
	// the shopkeeper: breathing, talking while he has something to say
	{
		const TArray<FString>& Fr = TalkT > 0.f && KeeperTalk.Num() ? KeeperTalk : KeeperIdle;
		if (b29) Shop29Room(C);
		else if (Clerk.Num()) ClerkDraw(C);
		else if (Fr.Num()) Sprite(Fr[int32(StoreT / FMath::Max(0.05f, KeeperDt)) % Fr.Num()], KeeperX, KeeperY, 1.f);
	}
	// v0.15.1 the promo stand in the shop window: this week's group, five pips for the five packs you may buy
	{
		const FBox2D& B = StorePromo; const bool bNear = StoreNear == 7; const int32 Left = PromoLeft();
		auto Rect = [&](float X, float Y, float W, float H, FLinearColor Col) { const FVector2D P = ToD(X, Y); Fl->DBox(C, P.X, P.Y, W * S, H * S, Col); };
		const float L = B.Min.X - 20, R = B.Max.X + 20, Top = B.Min.Y - 30, Bot = B.Max.Y + 40;
		Rect(L + 8, Bot, 4, 10, PFHex(0x2A160C)); Rect(R - 12, Bot, 4, 10, PFHex(0x2A160C));
		if (b29) { const FVector2D Q = ToD(L, Top); Shop29Stand(C, Q.X, Q.Y, (R - L) * S, (Bot - Top) * S); }
		else {
		Rect(L, Top, R - L, Bot - Top, PFHex(0x2A0410)); Rect(L + 2, Top + 2, R - L - 4, Bot - Top - 4, PFHex(0xFFD86A)); Rect(L + 4, Top + 4, R - L - 8, Bot - Top - 8, PFHex(0x8E0E26));
		{ const FVector2D H = ToD(B.GetCenter().X, Top + 4); Fl->CTxV(C, TEXT("PROMO"), H.X, H.Y, 24 * S, 20 * S, PFHex(0xFFD86A), EPFAlign::Center, true); }
		}
		const bool bTapped = TapWhat == 7;
		const FVector2D P = ToD(B.Min.X + (bTapped ? TapShk : 0.f), B.Min.Y + (bNear ? -3.f - 2.f * FMath::Sin(StoreT * 4.f) : 0.f) - (bTapped ? 5.f * TapFx : 0.f)), Sz = B.GetSize() * S;
		if (bNear && StoreFxOn()) StoreFx(C, TEXT("glow_shelf"), P.X + Sz.X * 0.5f, P.Y + Sz.Y * 0.5f, StoreT);
		else if (bNear) Fl->DBox(C, P.X - 8, P.Y - 8, Sz.X + 16, Sz.Y + 16, PFHex(0xF6B91C, 0.35f + 0.2f * FMath::Sin(StoreT * 6.f)));
		Fl->DTexFit(C, PackArtAt(PackPromoIdx, TEXT("shelf")), P.X, P.Y, Sz.X, Sz.Y, Left > 0 || bTapped ? PackTint(PackPromoIdx) : FLinearColor(0.45f, 0.45f, 0.5f));
		if (bTapped && TapFx > 0.f) Fl->DBox(C, P.X, P.Y, Sz.X, Sz.Y, FLinearColor(1, 1, 1, 0.55f * TapFx));
		if (Left <= 0) { const FVector2D M = ToD(B.GetCenter().X, B.GetCenter().Y - 8); Fl->DBox(C, M.X - Sz.X * 0.5f - 6, M.Y, Sz.X + 12, 34, PFHex(0x050A1E)); Fl->CTxV(C, TEXT("COMPLET"), M.X, M.Y, 34, 24, PFHex(0xFFD86A), EPFAlign::Center, true); }
		const FVector2D T = ToD(B.GetCenter().X, B.Max.Y + 8); Fl->DBox(C, T.X - 60, T.Y, 120, 30, PFHex(0xF4F1E6)); Fl->CTxV(C, FString::Printf(TEXT("%d F"), PackPrice[PackPromoIdx]), T.X, T.Y, 30, 22, PFHex(0x8A1420), EPFAlign::Center, true);
		for (int32 i = 0; i < PromoPerWeek; ++i) Rect(B.GetCenter().X - 23 + i * 10, B.Max.Y + 26, 6, 6, i < Left ? PFHex(0xFFD86A) : PFHex(0x3A0410));
	}
	// the packs on their shelves: a little bob and a light that runs over them
	for (int32 i = 0; i < 5; ++i)
	{
		const FBox2D& B = StorePack[i]; const bool bNear = StoreNear == i, bTapped = TapWhat == i;
		const FVector2D P = ToD(B.Min.X + (bTapped ? TapShk : 0.f), B.Min.Y + (bNear ? -4.f - 2.f * FMath::Sin(StoreT * 4.f) : 0.f) - (bTapped ? 5.f * TapFx : 0.f)), Sz = B.GetSize() * S;
		if (bNear && StoreFxOn()) StoreFx(C, TEXT("glow_shelf"), P.X + Sz.X * 0.5f, P.Y + Sz.Y * 0.5f, StoreT);
		else if (bNear) Fl->DBox(C, P.X - 8, P.Y - 8, Sz.X + 16, Sz.Y + 16, PFHex(0xF6B91C, 0.35f + 0.2f * FMath::Sin(StoreT * 6.f)));
		Fl->DTexFit(C, PackArtAt(i, TEXT("shelf")), P.X, P.Y, Sz.X, Sz.Y, PackTint(i));
		{ const int32 Gk = int32(StoreT / 3.6f); if (StoreFxOn() && (Gk * 7 + 3) % 5 == i) StoreFx(C, TEXT("glint_shelf"), P.X + Sz.X * 0.5f, P.Y + Sz.Y * 0.5f, StoreT - Gk * 3.6f); }   // one pack at a time catches the light
		if (bTapped && TapFx > 0.f) Fl->DBox(C, P.X, P.Y, Sz.X, Sz.Y, FLinearColor(1, 1, 1, 0.55f * TapFx));
		const FVector2D T = ToD(B.GetCenter().X, B.Max.Y + 10); Fl->DBox(C, T.X - 52, T.Y, 104, 30, PFHex(0xF4F1E6)); Fl->CTxV(C, FString::Printf(TEXT("%d F"), PackPrice[i]), T.X, T.Y, 30, 22, PFHex(0x8A1420), EPFAlign::Center, true);
	}
	// the wall of nations (the one he taps last, so it comes down in front of the others)
	const int32 NWall = FMath::Min(32, PFWorld::Nations().Num()), Last = TapWhat == 5 ? FMath::Clamp(PackNation, 0, NWall - 1) : -1;
	for (int32 q = 0; q < NWall; ++q)
	{
		const int32 k = Last < 0 ? q : q < Last ? q : q == NWall - 1 ? Last : q + 1;
		const bool bTapped = TapWhat == 5 && k == PackNation;
		const FBox2D& B = StoreNat[k]; const FVector2D P = ToD(B.Min.X + (bTapped ? TapShk : 0.f), B.Min.Y + (bTapped ? TapDip - 5.f * TapFx : 0.f)), Sz = B.GetSize() * S; const bool bSel = (bWallPick || bTapped) && k == PackNation;
		if (bSel) { if (StoreFxOn()) StoreFx(C, TEXT("glow_nation"), P.X + Sz.X * 0.5f, P.Y + Sz.Y * 0.5f, StoreT); Fl->DBox(C, P.X - 6, P.Y - 6, Sz.X + 12, Sz.Y + 12, PFHex(0xF6B91C)); }
		const int32 Was = PackNation; PackNation = k; const FString Art = PackArt(PackNationIdx), ArtW = PackArtAt(PackNationIdx, TEXT("wall")); PackNation = Was;
		if (Art.Contains(TEXT("/packs/nation_"))) Fl->DTexFit(C, ArtW, P.X, P.Y, Sz.X, Sz.Y);
		else { Fl->DBox(C, P.X, P.Y, Sz.X, Sz.Y, PFHex(0x050A1E)); Fl->CFlag(C, PFWorld::Nations()[k].Id, P.X + 4, P.Y + Sz.Y * 0.25f, Sz.X - 8, (Sz.X - 8) * 2.f / 3.f, false); }
		{ const int32 Gk = int32((StoreT + 1.8f) / 3.6f); if (StoreFxOn() && (Gk * 13 + 5) % 32 == k) StoreFx(C, TEXT("glint_nation"), P.X + Sz.X * 0.5f, P.Y + Sz.Y * 0.5f, StoreT + 1.8f - Gk * 3.6f); }
		if (bTapped && TapFx > 0.f) Fl->DBox(C, P.X, P.Y, Sz.X, Sz.Y, FLinearColor(1, 1, 1, 0.55f * TapFx));
	}
	// your man: walking, facing the shelf he browses, or the shopkeeper
	if (Walker.IsValid() && Walker->Atlas)
	{
		const bool bWalking = StoreWalk > 0.f, bTap = TapT >= 0.f && !bWalking;
		const EPFDir D = bWalking ? (StoreFace > 0 ? EPFDir::E : EPFDir::W) : bTap || (StoreNear >= 0 && StoreNear <= 5) || StoreNear == 7 ? EPFDir::N : StoreNear == 6 ? EPFDir::E : EPFDir::S;
		FName Tk; const FPFAnim* A = Walker->FindAnim(bWalking ? TEXT("walk") : TEXT("idle"), 0, &Tk);
		FName Pose = A ? FPFSpriteSet::AnimFrame(Tk, bWalking ? int32(StoreWalk * A->N) % A->N : int32(StoreT / FMath::Max(0.05f, A->Dt)) % A->N) : FName(TEXT("idle"));
		float Lift = 0.f;
		if (bTap)
		{
			// v0.16 the tap: crouch, spring up with his arm straight up, the finger on the pack (held), down and land
			static const int32 Seq[8] = { 3, 4, 5, 6, 7, 8, 9, 10 }; static const float Until[8] = { 0.08f, 0.18f, 0.26f, 0.34f, 0.56f, 0.64f, 0.72f, 0.82f };
			int32 f = 10; for (int32 i = 0; i < 8; ++i) if (TapT < Until[i]) { f = Seq[i]; break; }
			Pose = FPFSpriteSet::AnimFrame(TEXT("celebrate_04"), f);
			if (TapT > 0.18f && TapT < 0.72f) Lift = TapLift * FMath::Sin(PI * (TapT - 0.18f) / 0.54f);
		}
		const FPFFrame& Fr = Walker->Get(D, Pose);
		// v0.21.2: drawn big (PFStore22.cpp); his shadow grows with him. Where there is no big drawing of him, the match figure at that size
		const bool bBig = ShopMan(); bool bDrawn = false;
		if (bBig)
		{
			const FVector2D Ft = ToD(StoreX, StoreFloor); const float Sh = FMath::Clamp(1.f - Lift / 90.f, 0.4f, 1.f);
			const float Up = !bTap ? -1.f : TapT < 0.30f ? FMath::SmoothStep(0.f, 0.30f, TapT) : TapT < 0.60f ? 1.f : 1.f - FMath::SmoothStep(0.60f, 0.92f, TapT);
			if (b29) Shop29Shadow(C, Ft.X, Ft.Y - 4.f, 210.f * Sh, 0.62f * Sh);
			else for (int32 i = 0; i < 4; ++i) { const float W = (150 - i * 26) * Sh; Fl->DBox(C, FMath::RoundToFloat(Ft.X - W * 0.5f), Ft.Y - 8 + i * 4 - (i > 1 ? 0 : 4), W, 4, PFHex(0x000000, 0.3f * Sh)); }
			if (b29 && Me31(C, Ft.X, Ft.Y - FMath::RoundToFloat(Lift * 0.35f) * S, D == EPFDir::N ? 2 : D == EPFDir::E ? 1 : D == EPFDir::W ? 3 : 0, bWalking, StoreWalk, Up)) bDrawn = true; else
			bDrawn = ShopManDraw(C, Ft.X, Ft.Y - FMath::RoundToFloat(Lift) * S, D == EPFDir::N ? 2 : D == EPFDir::E ? 1 : D == EPFDir::W ? 3 : 0, bWalking, StoreWalk, Up);
		}
		if (!bDrawn && Fr.bValid && Fr.bRect)
		{
			const FVector2D Feet = ToD(StoreX, StoreFloor - FMath::RoundToFloat(Lift)); const float K = bBig ? S * 2.f : S, Sh = FMath::Clamp(1.f - Lift / 90.f, 0.4f, 1.f);
			if (!bBig) Fl->DBox(C, Feet.X - 34 * Sh, ToD(StoreX, StoreFloor).Y - 6, 68 * Sh, 12, PFHex(0x000000, 0.35f * Sh));
			const FVector2D P0 = Fl->DP(Feet.X + Fr.Off.X * K, Feet.Y + Fr.Off.Y * K), P1 = Fl->DP(Feet.X + (Fr.Off.X + Fr.Px.X) * K, Feet.Y + (Fr.Off.Y + Fr.Px.Y) * K);
			const float U0 = Fr.UV0.X * Walker->AtlasPx.X, U1 = Fr.UV1.X * Walker->AtlasPx.X, V0 = Fr.UV0.Y * Walker->AtlasPx.Y, V1 = Fr.UV1.Y * Walker->AtlasPx.Y;
			// v0.17 heads (-pfheads only): the takes' drawn head is erased, so your man gets the France head back from the heads
			// atlas (the upper part before the body, any hanging hair after it), as PFMatch draws a match player's head
			auto StoreHead = [&](bool bLower)
			{
				if (!PFHeads::On() || Fr.HeadDir < 0) return;
				static const bool bSharp = PF::Ship(TEXT("storesharp")); UTexture2D* HT = bSharp ? PFHeads::AtlasSharp() : PFHeads::Atlas(); PFHeads::FCell Cl;
				if (!HT || !PFHeads::Cell(PFHeads::HeadOf(FString(), FString(), FString()), Fr.HeadDir, Fr.HeadAng, bLower, Cl)) return;
				const float NX = Feet.X + (Fr.Off.X + (Fr.bFlip ? Fr.Px.X - Fr.HeadP.X : Fr.HeadP.X)) * K, NY = Feet.Y + (Fr.Off.Y + Fr.HeadP.Y) * K;
				const float AX = NX - (Fr.bFlip ? Cl.Px.X - Cl.P.X : Cl.P.X) * K, AY = NY - Cl.P.Y * K;
				const FVector2D Q0 = Fl->DP(AX, AY), Q1 = Fl->DP(AX + Cl.Px.X * K, AY + Cl.Px.Y * K);
				const float TW = HT->GetSizeX(), TH = HT->GetSizeY();
				const float HU0 = Cl.UV0.X * TW, HU1 = Cl.UV1.X * TW;
				Fl->TexUV(C, HT, Q0.X, Q0.Y, Q1.X - Q0.X, Q1.Y - Q0.Y, Fr.bFlip ? HU1 : HU0, Cl.UV0.Y * TH, Fr.bFlip ? HU0 : HU1, Cl.UV1.Y * TH, Wt);
			};
			StoreHead(false);
			Fl->TexUV(C, Walker->Atlas, P0.X, P0.Y, P1.X - P0.X, P1.Y - P0.Y, Fr.bFlip ? U1 : U0, V0, Fr.bFlip ? U0 : U1, V1, Wt);
			{
				// v0.22.1 number23: the drawn 10 is out of the atlas, so it is written on him here
				static UMaterialInstanceDynamic* Ten = nullptr; static FString TenKit; FVector2D NAt, NSz, NA, NB;
				if (PFNum23::Tile(*Walker, Fr, Fr.bFlip, NAt, NSz, NA, NB))
				{
					if (TenKit != Walker->Id) { if (Ten) Ten->RemoveFromRoot(); Ten = PFNum23::Make(*Walker); if (Ten) Ten->AddToRoot(); TenKit = Walker->Id; }
					const FVector2D Q0 = Fl->DP(Feet.X + (Fr.Off.X + NAt.X) * K, Feet.Y + (Fr.Off.Y + NAt.Y) * K), Q1 = Fl->DP(Feet.X + (Fr.Off.X + NAt.X + NSz.X) * K, Feet.Y + (Fr.Off.Y + NAt.Y + NSz.Y) * K);
					if (Ten) { FCanvasTileItem NT(Q0, Ten->GetRenderProxy(), Q1 - Q0, NA, NB); NT.SetColor(PFNum23::Say(10)); C->DrawItem(NT); }
				}
			}
			StoreHead(true);
		}
	}
	// v0.16 the touch: a little burst of gold where his finger meets the pack
	if (TapT >= 0.f && bTapHit && TapWhat >= 0)
	{
		const FBox2D& B = TapWhat < 5 ? StorePack[FMath::Clamp(TapWhat, 0, StorePack.Num() - 1)] : TapWhat == 5 ? StoreNat[FMath::Clamp(PackNation, 0, StoreNat.Num() - 1)] : StorePromo;
		const float Tt = TapT - TapHitT, Al = FMath::Clamp(1.f - Tt / 0.45f, 0.f, 1.f); const FVector2D O = ToD(TapX, B.Max.Y - 10.f + TapDip);
		if (Al > 0.f) for (int32 i = 0; i < 10; ++i) { const float An = i * 0.628f + 0.3f, R = 10.f + Tt * 260.f; Fl->DBox(C, FMath::RoundToFloat(O.X + FMath::Cos(An) * R) - 3, FMath::RoundToFloat(O.Y + FMath::Sin(An) * R * 0.8f) - 3, 6, 6, PFHex(i % 2 ? 0xFFD86A : 0xFFFFFF, Al)); }
	}
	// v0.19.5: what stands at the front (the plant, the ball basket, the card stand, the cat) turns see-through, as a whole,
	// while your man is behind it, so he is never lost
	static const bool bSee = PF::Ship(TEXT("storesee"));
	static const float Things[6][2] = { { 0, 173 }, { 1319, 1391 }, { 1442, 1519 }, { 2148, 2254 }, { 2755, 2801 }, { 3230, 3300 } }; static float ThA[6] = { 1, 1, 1, 1, 1, 1 };
	if (bStoreArt) for (const FStoreLayer& L : StoreLayers) if (L.Par > 1.f)
	{
		UTexture2D* T = Fl->GetTex(L.Tex + TEXT("#n")); if (!T) continue;
		if (!bSee || FMath::Abs(T->GetSizeX() / L.Px - 3360.f) > 1.f) { Layer(L); continue; }
		for (int32 i = 0; i < 6; ++i)
		{
			const float X0 = L.X + Things[i][0] - Cam * L.Par, X1 = L.X + Things[i][1] - Cam * L.Par, Me = StoreX - Cam;   // on the screen, in shop pixels
			const bool bBehind = Me + 60.f > X0 && Me - 60.f < X1;   // (v0.20: from a little before he is behind it, and thinner)
			ThA[i] = FMath::FInterpConstantTo(ThA[i], bBehind ? 0.16f : 1.f, FMath::Min(0.05f, GWorld ? GWorld->GetDeltaSeconds() : 0.016f), 4.f);
			const FVector2D A = Fl->DP(X0 * S, L.Y * S), B = Fl->DP(X1 * S, (L.Y + T->GetSizeY() / L.Px) * S); if (B.X < -8.f || A.X > C->ClipX + 8.f) continue;
			Fl->TexUV(C, T, A.X, A.Y, B.X - A.X, B.Y - A.Y, Things[i][0] * L.Px, 0, Things[i][1] * L.Px, T->GetSizeY(), FLinearColor(1, 1, 1, ThA[i]));
		}
	}
	if (b29) Shop29Front(C);
	// v0.19.5 dust in the light
	if (StoreFxOn()) { const float Dx = FMath::Fmod(Cam * 1.1f * S, 960.f); for (int32 x = 0; x < 3; ++x) for (int32 y = 0; y < 2; ++y) StoreFx(C, TEXT("dust"), x * 960.f - Dx + 480.f, y * 540.f + 270.f, StoreT, 0.5f); }
	// the shopkeeper's words
	if (TalkT > 0.f && !TalkLine.IsEmpty())
	{
		// v0.19.5: the tail points at the head of the clerk who is drawn (the new one stands elsewhere than the old one did)
		const FClerkTake* Ck = Clerk.Find(ClerkTake); const FVector2D K = Ck ? FVector2D((ClerkX - Cam) * S + Ck->W * 0.5f - 10.f, ClerkY * S + 20.f) : ToD(KeeperX, KeeperY); const float Bw = FMath::Min(760.f, Fl->CMeasure(TalkLine, 30, true) + 60.f);
		// over his head; while the counter's list is open, left of it; when he is off screen, from the edge he is beyond
		const bool bOff = K.X < -40.f || K.X > 1960.f; static const bool bLow = PF::Ship(TEXT("storelow"));   // v0.19.5: heard from afar, his words stand over the hints, not over the headings
		const float Left = bCounterMenu ? 790.f : 20.f, Right = 1900.f;
		const float Me = (StoreX - Cam) * S, Beside = !ShopMan() ? 960.f - Bw * 0.5f : Me > 960.f ? FMath::Max(Left, Me - 130.f - Bw) : FMath::Min(Right - Bw, Me + 130.f);   // v0.21.1: beside the big man, not over his feet
		const float Bx0 = bOff ? (bLow ? Beside : K.X < 0.f ? Left : Right - Bw) : FMath::Clamp(K.X - Bw * 0.5f, Left, Right - Bw), By0 = bOff ? (bLow ? 920.f : 160.f) : FMath::Max(160.f, K.Y - 110.f);
		Fl->DBox(C, Bx0 - 4, By0 - 4, Bw + 8, 72, PFHex(0x050A1E)); Fl->DBox(C, Bx0, By0, Bw, 64, PFHex(0xFBF8EE));
		if (!bOff) Fl->DBox(C, FMath::Clamp(K.X, Bx0 + 20, Bx0 + Bw - 40), By0 + 64, 20, 18, PFHex(0xFBF8EE));
		Fl->CTxV(C, TalkLine, Bx0 + Bw * 0.5f, By0, 64, 30, PFHex(0x0B1638), EPFAlign::Center, true, Bw - 20);
	}
	// the top line: the shop's name, your purse; what A does here
	Fl->DBox(C, 0, 0, 1920, 86, PFHex(0x050A1E, 0.78f));
	Fl->CPx(C, TEXT("CARD STORE"), 40, 18, 2.6f);
	Fl->CTxV(C, FString::Printf(TEXT("%lld F"), Francs), 1880, 14, 58, 46, Gold, EPFAlign::Right, true);
	FString What;
	if (StoreNear >= 0 && StoreNear < 5) What = FString::Printf(TEXT("%s - %d F - %s"), *PackTitle(StoreNear), PackPrice[StoreNear], PackLine[StoreNear]);
	else if (StoreNear == 5) What = bWallPick ? FString::Printf(TEXT("%s - %d F - 5 PLAYERS OF THAT NATION"), *PackTitle(PackNationIdx), PackPrice[PackNationIdx]) : FString(TEXT("NATION PACKS: ONE FOR EACH OF THE 32"));
	else if (StoreNear == 6) What = TEXT("THE COUNTER - EVERY PACK, AND HE BUYS YOUR DOUBLES");
	else if (StoreNear == 7)
	{
		FString Nn; for (int32 n : PromoNations()) Nn += (Nn.IsEmpty() ? TEXT("") : TEXT(", ")) + PFWorld::Nations()[n].Name.ToUpper();
		What = FString::Printf(TEXT("%s - %d F - %d OF %d LEFT THIS WEEK - %s"), *PackTitle(PackPromoIdx), PackPrice[PackPromoIdx], PromoLeft(), int32(PromoPerWeek), *Nn);
	}
	if (!What.IsEmpty()) { Fl->DBox(C, 360, 92, 1200, 52, PFHex(0x050A1E, 0.75f)); Fl->CTxV(C, What, 960, 92, 52, 28, Wt, EPFAlign::Center, false, 1170); }
	// the counter's list
	if (bCounterMenu)
	{
		Fl->CWin(C, 40, 160, 720, 690, TEXT("AT THE COUNTER"), true);
		for (int32 i = 0; i <= NumPacks; ++i)
		{
			const float Y = 226 + i * 66; const bool bSel = i == CounterSel; Fl->CRow(C, 70, Y, 660, 58, bSel); Fl->Hot(70, Y, 660, 58, &CounterSel, i);
			if (i < NumPacks)
			{
				const bool bOut = i == PackPromoIdx && PromoLeft() <= 0;
				Fl->DTexFit(C, PackArtAt(i, TEXT("list")), 84, Y + 3, 37, 52, bOut ? FLinearColor(0.45f, 0.45f, 0.5f) : PackTint(i));
				const FString Ti = i == PackPromoIdx ? FString::Printf(TEXT("%s (%d LEFT)"), *PackTitle(i), PromoLeft()) : PackTitle(i);
				Fl->CTxV(C, i == PackNationIdx ? (bSel ? TEXT("<  ") + Ti + TEXT("  >") : Ti) : Ti, 136, Y, 58, 26, bOut ? Soft : Wt, EPFAlign::Left, true, 440);
				Fl->CTxV(C, FString::Printf(TEXT("%d F"), PackPrice[i]), 710, Y, 58, 28, Francs >= PackPrice[i] && !bOut ? Gold : PFHex(0xC01828), EPFAlign::Right, true);
			}
			else Fl->CTxV(C, FString::Printf(TEXT("SELL YOUR DOUBLES  +%lld F"), SellDoubles(false)), 100, Y, 58, 26, Wt, EPFAlign::Left, true, 600);
		}
		Fl->CTxV(C, CounterSel < NumPacks ? FString(PackLine[CounterSel]) : FString(TEXT("ONE OF EACH STAYS IN YOUR ALBUM")), 400, 784, 36, 28, Wt, EPFAlign::Center, false, 660);
		if (CounterSel == PackNationIdx) Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("LR:NATION"), TEXT("A:BUY"), TEXT("B:BACK") }); else Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:BUY"), TEXT("B:BACK") });
		return;
	}
	if (bWallPick) { Fl->CHints(C, { TEXT("UD:NATION"), TEXT("A:BUY THIS PACK"), TEXT("B:BACK") }); return; }
	if (StoreNear < 0) Fl->CHints(C, { TEXT("LR:WALK TO A SHELF"), TEXT("Y:SELL DOUBLES"), TEXT("B:LEAVE") });
	else Fl->CHints(C, { TEXT("LR:WALK"), StoreNear == 6 ? TEXT("A:TALK") : StoreNear == 5 ? TEXT("A:CHOOSE A NATION") : StoreNear == 7 ? TEXT("A:BUY A PROMO PACK") : TEXT("A:BUY"), TEXT("Y:SELL DOUBLES"), TEXT("B:LEAVE") });
}
