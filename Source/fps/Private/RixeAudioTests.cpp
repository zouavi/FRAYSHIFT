// RIXE sound effects: the synthesizer, the triggers, and the Blueprint names the observer reads.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "RixeAudio.h"
#include "RixeAudioEvents.h"
#include "RixeAudioSynth.h"
#include "RixeSoundIndicator.h"
#include "RixeSoundPrefs.h"

#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	bool Has(const TArray<FRixeAudioEvent>& Events, ERixeSound Sound)
	{
		return Events.ContainsByPredicate([Sound](const FRixeAudioEvent& E) { return E.Sound == Sound; });
	}

	FRixePawnSnapshot Soldier(uint32 Key, bool bLocal)
	{
		FRixePawnSnapshot S;
		S.Key = Key;
		S.bLocal = bLocal;
		S.bHpKnown = true;
		S.Hp = 100.0;
		S.NumWeapons = 2;
		S.WeaponKey = Key * 10;
		S.Shot = ERixeSound::ShotAR;
		S.Bullets = 30;
		return S;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeAudioWeaponMemoryTest, "RIXE.Audio.WeaponMemory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRixeAudioWeaponMemoryTest::RunTest(const FString&)
{
	FRixeAudioTracker T;
	TArray<FRixeAudioEvent> E;
	T.ObservePawn(Soldier(7, false), 0.1, E);
	T.Prune(0.1);
	TestEqual(TEXT("known"), T.NumWeapons(), 1);
	T.Prune(FRixeAudioTracker::WeaponMemory * 0.5);
	TestEqual(TEXT("a holstered weapon is remembered"), T.NumWeapons(), 1);
	T.Prune(FRixeAudioTracker::WeaponMemory);
	TestEqual(TEXT("a destroyed weapon is forgotten"), T.NumWeapons(), 0);

	// A new weapon with a reused id and fewer rounds must not sound like a shot.
	E.Reset();
	FRixePawnSnapshot New = Soldier(7, false);
	New.Bullets = 8;
	T.ObservePawn(New, 0.1, E);
	TestFalse(TEXT("no shot from a reused id"), Has(E, ERixeSound::ShotAR));

	// A weapon in hand is never forgotten.
	for (int32 i = 0; i < 50; ++i)
	{
		T.ObservePawn(New, 1.0, E);
		T.Prune(1.0);
	}
	TestEqual(TEXT("in hand"), T.NumWeapons(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeAudioSynthTest, "RIXE.Audio.Synth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRixeAudioSynthTest::RunTest(const FString&)
{
	for (int32 i = 1; i < static_cast<int32>(ERixeSound::Count); ++i)
	{
		const ERixeSound Sound = static_cast<ERixeSound>(i);
		const FString Name = RixeAudioSynth::Name(Sound);
		const TArray<int16> A = RixeAudioSynth::Render(Sound);
		int32 Peak = 0;
		for (const int16 S : A)
		{
			Peak = FMath::Max(Peak, FMath::Abs(static_cast<int32>(S)));
		}
		TestTrue(Name + TEXT(": between 20 ms and 2 s"), A.Num() > RixeAudioSynth::SampleRate / 50 && A.Num() < 2 * RixeAudioSynth::SampleRate);
		TestTrue(Name + TEXT(": audible and not clipped"), Peak > 1500 && Peak < 32000);
		TestTrue(Name + TEXT(": starts and ends near silence"), A.Num() > 1 && FMath::Abs(static_cast<int32>(A[0])) < 200 && FMath::Abs(static_cast<int32>(A.Last())) < 600);
		TestTrue(Name + TEXT(": deterministic"), A == RixeAudioSynth::Render(Sound));
		TestTrue(Name + TEXT(": kept samples are the rendered ones"), RixeAudioSynth::Samples(Sound) == A && RixeAudioSynth::Samples(Sound).GetData() == RixeAudioSynth::Samples(Sound).GetData());
		for (int32 j = 1; j < i; ++j)
		{
			TestFalse(Name + TEXT(": differs from ") + RixeAudioSynth::Name(static_cast<ERixeSound>(j)), A == RixeAudioSynth::Render(static_cast<ERixeSound>(j)));
		}
	}
	TestEqual(TEXT("None is silent"), RixeAudioSynth::Render(ERixeSound::None).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeAudioEventsTest, "RIXE.Audio.Events",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRixeAudioEventsTest::RunTest(const FString&)
{
	FRixeAudioTracker T;
	TArray<FRixeAudioEvent> E;
	FRixePawnSnapshot Me = Soldier(1, true);
	FRixePawnSnapshot Foe = Soldier(2, false);
	auto Step = [&](const FRixePawnSnapshot& S, double Dt = 1.0)
	{
		E.Reset();
		T.ObservePawn(S, Dt, E);
	};

	Step(Me);
	Step(Foe);
	TestEqual(TEXT("first sight is silent"), E.Num(), 0);

	Me.Bullets = 29;
	Step(Me);
	TestTrue(TEXT("shot"), Has(E, ERixeSound::ShotAR) && !E[0].bSpatial);
	Foe.Bullets = 25;
	Step(Foe);
	TestTrue(TEXT("another player's shot is in the world"), Has(E, ERixeSound::ShotAR) && E[0].bSpatial);
	Step(Me);
	TestEqual(TEXT("nothing changed, nothing played"), E.Num(), 0);

	Me.bReloading = true;
	Step(Me);
	TestTrue(TEXT("reload start"), Has(E, ERixeSound::ReloadStart));
	Me.bReloading = false;
	Me.Bullets = 30;
	Step(Me);
	TestTrue(TEXT("reload end"), Has(E, ERixeSound::ReloadEnd));

	Me.Bullets = 0;
	TestTrue(TEXT("empty trigger"), FRixeAudioTracker::IsEmptyTrigger(Me));
	TestFalse(TEXT("loaded weapon"), FRixeAudioTracker::IsEmptyTrigger(Foe));
	Me.Bullets = 30;

	Me.WeaponKey = 11;
	Step(Me);
	TestTrue(TEXT("swap"), Has(E, ERixeSound::WeaponSwap));
	TestFalse(TEXT("a swap is not a shot"), Has(E, ERixeSound::ShotAR));
	Me.NumWeapons = 3;
	Step(Me);
	TestTrue(TEXT("pickup"), Has(E, ERixeSound::Pickup));

	Me.Velocity = FVector(600.0, 0.0, 0.0);
	Step(Me, 0.5);
	TestTrue(TEXT("footstep"), Has(E, ERixeSound::Footstep));
	Me.bCrouched = true;
	Step(Me, 0.5);
	TestTrue(TEXT("crouched step is quiet"), Has(E, ERixeSound::Footstep) && E[0].Volume < 0.5f);
	Me.bCrouched = false;

	Me.bOnGround = false;
	Me.bFalling = true;
	Me.Velocity = FVector(0.0, 0.0, 400.0);
	Step(Me, 0.1);
	TestTrue(TEXT("jump"), Has(E, ERixeSound::Jump));
	Step(Me, 0.3);
	Me.bOnGround = true;
	Me.bFalling = false;
	Me.Velocity = FVector::ZeroVector;
	Step(Me, 0.1);
	TestTrue(TEXT("landing"), Has(E, ERixeSound::Land));

	Me.bSliding = true;
	Step(Me);
	TestTrue(TEXT("slide"), Has(E, ERixeSound::Slide));
	Me.bSliding = false;
	Me.bMantling = true;
	Step(Me);
	TestTrue(TEXT("mantle"), Has(E, ERixeSound::Mantle));
	Me.bMantling = false;

	Me.Hp = 60.0;
	Step(Me);
	TestTrue(TEXT("damage taken"), Has(E, ERixeSound::DamageTaken));
	Me.Hp = 0.0;
	Step(Me);
	TestTrue(TEXT("death, not damage"), Has(E, ERixeSound::Death) && !Has(E, ERixeSound::DamageTaken));
	Step(Me);
	TestEqual(TEXT("dies once"), E.Num(), 0);
	Foe.bDead = true;
	Step(Foe);
	TestTrue(TEXT("other death"), Has(E, ERixeSound::OtherDeath));
	Step(Soldier(3, true));
	TestTrue(TEXT("respawn"), Has(E, ERixeSound::Respawn));

	// A weapon receiving its first ammunition is not a reload.
	FRixePawnSnapshot Fresh = Soldier(4, false);
	Fresh.Bullets = 0;
	Step(Fresh, 0.01);
	Fresh.Bullets = 30;
	Step(Fresh, 0.01);
	TestEqual(TEXT("initial ammunition is silent"), E.Num(), 0);

	// Match: start, countdown, result.
	T.Reset();
	E.Reset();
	T.ObserveMatch(0, 0, 600, true, E);
	TestTrue(TEXT("match start"), Has(E, ERixeSound::MatchStart));
	E.Reset();
	T.ObserveMatch(0, 0, 11, true, E);
	TestEqual(TEXT("no tick above ten seconds"), E.Num(), 0);
	T.ObserveMatch(0, 0, 10, true, E);
	T.ObserveMatch(0, 0, 10, true, E);
	T.ObserveMatch(0, 0, 9, true, E);
	TestEqual(TEXT("one tick per second"), E.Num(), 2);
	E.Reset();
	T.ObserveMatch(1, 0, 0, true, E);
	TestTrue(TEXT("win"), Has(E, ERixeSound::MatchWin));
	const TPair<int32, ERixeSound> Results[] = { { 2, ERixeSound::MatchLose }, { 3, ERixeSound::MatchDraw } };
	for (const TPair<int32, ERixeSound>& R : Results)
	{
		T.Reset();
		E.Reset();
		T.ObserveMatch(0, 0, 100, true, E);
		T.ObserveMatch(R.Key, 0, 0, true, E);
		TestTrue(TEXT("result"), Has(E, R.Value));
	}

	// Eliminations and server-confirmed hits.
	E.Reset();
	T.ObserveKills(5, 2, E);
	T.ObserveHit(6, 4, 1, ERixeSound::ShotAR, E);
	TestEqual(TEXT("earlier kills and hits are a baseline"), E.Num(), 0);
	T.ObserveKills(5, 3, E);
	TestTrue(TEXT("elimination"), Has(E, ERixeSound::Elimination));
	E.Reset();
	T.ObserveHit(6, 5, 1, ERixeSound::ShotAR, E);
	T.ObserveHit(6, 6, 2, ERixeSound::ShotAR, E);
	TestTrue(TEXT("body and head hits"), Has(E, ERixeSound::HitBody) && Has(E, ERixeSound::HitHead));
	E.Reset();
	T.ObserveHit(6, 7, 1, ERixeSound::ShotAR, E);
	T.ObserveHit(6, 8, 1, ERixeSound::ShotShotgun, E);
	TestTrue(TEXT("each weapon has its hit signature"), E.Num() == 2 && E[0].Pitch != E[1].Pitch);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeAudioPrefsTest, "RIXE.Audio.Choices",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRixeAudioPrefsTest::RunTest(const FString&)
{
	URixeSoundPrefs* P = NewObject<URixeSoundPrefs>();
	auto Event = [](ERixeSound Sound) { FRixeAudioEvent E; E.Sound = Sound; return E; };

	FRixeAudioEvent E = Event(ERixeSound::HitBody);
	TestTrue(TEXT("default is the base sound"), P->Apply(E) && E.Sound == ERixeSound::HitBody && E.Volume == 1.f);
	P->Choice(ERixeSoundCategory::HitBody).Choice = 2;
	P->Choice(ERixeSoundCategory::HitBody).Volume = 0.5f;
	E = Event(ERixeSound::HitBody);
	TestTrue(TEXT("chosen sound and volume"), P->Apply(E) && E.Sound == ERixeSound::HitBodyC && E.Volume == 0.5f);
	P->Choice(ERixeSoundCategory::Elimination).bEnabled = false;
	E = Event(ERixeSound::Elimination);
	TestFalse(TEXT("turned off"), P->Apply(E));
	E = Event(ERixeSound::Footstep);
	TestTrue(TEXT("game sounds cannot be turned off here"), P->Apply(E) && E.Sound == ERixeSound::Footstep);

	P->Choice(ERixeSoundCategory::HitHead).Volume = 9.f;
	P->Choice(ERixeSoundCategory::HitHead).Choice = -4;
	P->Size = NAN;
	P->Sanitize();
	TestTrue(TEXT("edited values are clamped"), P->Choice(ERixeSoundCategory::HitHead).Volume == 1.f
		&& P->Choice(ERixeSoundCategory::HitHead).Choice == 0 && P->Size == 1.f);

	// Indicator: off by default, never more than the audio.
	TestFalse(TEXT("indicator off by default"), P->Shows(ERixeIndicatorCategory::Steps));
	P->bIndicator = true;
	P->Categories = 1 << static_cast<int32>(ERixeIndicatorCategory::Shots);
	TestTrue(TEXT("category filter"), P->Shows(ERixeIndicatorCategory::Shots) && !P->Shows(ERixeIndicatorCategory::Steps));
	using namespace RixeSoundMarkers;
	TestEqual(TEXT("out of earshot"), Audibility(InnerRadius + Falloff, 1.f, false), 0.f);
	TestTrue(TEXT("walls weaken"), Audibility(500.f, 1.f, true) < Audibility(500.f, 1.f, false));
	TestEqual(TEXT("ahead"), Sector(90.f, FVector::ZeroVector, FVector(0.0, 100.0, 0.0)), 0);
	TestEqual(TEXT("right"), Sector(0.f, FVector::ZeroVector, FVector(0.0, 100.0, 0.0)), 2);
	TestEqual(TEXT("behind"), Sector(0.f, FVector::ZeroVector, FVector(-100.0, 0.0, 0.0)), 4);
	TestTrue(TEXT("own hit feedback has no marker"), RixeSoundMarkers::CategoryOf(ERixeSound::HitBody) == ERixeIndicatorCategory::Count);

	TArray<FRixeSoundMarker> M;
	RixeSoundMarkers::Add(M, ERixeIndicatorCategory::Shots, 2, 0.01f, 1.0);
	TestEqual(TEXT("too quiet to show"), M.Num(), 0);
	RixeSoundMarkers::Add(M, ERixeIndicatorCategory::Shots, 2, 0.1f, 1.0);
	RixeSoundMarkers::Add(M, ERixeIndicatorCategory::Shots, 2, 0.9f, 1.1);
	TestTrue(TEXT("one marker per category and sector"), M.Num() == 1 && M[0].Strength == 3);
	RixeSoundMarkers::Add(M, ERixeIndicatorCategory::Steps, 0, 0.2f, 5.0);
	TestTrue(TEXT("old markers go"), M.Num() == 1 && M[0].Category == ERixeIndicatorCategory::Steps);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeAudioVolumesTest, "RIXE.Audio.GroupVolumes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRixeAudioVolumesTest::RunTest(const FString&)
{
	URixeSoundPrefs* P = NewObject<URixeSoundPrefs>();
	TestEqual(TEXT("full volume by default"), P->VolumeOf(ERixeSound::Footstep), 1.f);
	P->GroupVolume(ERixeVolumeGroup::Weapons) = 0.25f;
	P->GroupVolume(ERixeVolumeGroup::Steps) = 0.f;
	TestEqual(TEXT("a shot follows the weapons"), P->VolumeOf(ERixeSound::ShotSniper), 0.25f);
	TestEqual(TEXT("a reload follows the weapons"), P->VolumeOf(ERixeSound::ReloadStart), 0.25f);
	TestEqual(TEXT("a footstep follows the steps"), P->VolumeOf(ERixeSound::Footstep), 0.f);
	TestEqual(TEXT("explosions stay as they were"), P->VolumeOf(ERixeSound::Explosion), 1.f);
	TestEqual(TEXT("doors only follow the general volume"), P->VolumeOf(ERixeSound::DoorOpen), 1.f);
	TestTrue(TEXT("every variant of a chosen sound stays in one group"),
		URixeSoundPrefs::GroupOf(ERixeSound::HitBodyC) == URixeSoundPrefs::GroupOf(ERixeSound::HitBody)
		&& URixeSoundPrefs::GroupOf(ERixeSound::EliminationB) == ERixeVolumeGroup::Interface);

	P->GroupVolumes = { 7.f, NAN, -2.f };	// an edited or older save
	P->Sanitize();
	TestTrue(TEXT("values brought back, missing ones at full volume"),
		P->GroupVolumes.Num() == static_cast<int32>(ERixeVolumeGroup::Count) && P->GroupVolumes[0] == 1.f && P->GroupVolumes[1] == 1.f
		&& P->GroupVolumes[2] == 0.f && P->GroupVolumes[4] == 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeAudioVoicesTest, "RIXE.Audio.OwnVoicesKeptFree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRixeAudioVoicesTest::RunTest(const FString&)
{
	TestTrue(TEXT("a sound of the world below the limit"), URixeAudioSubsystem::HasFreeVoice(31, 32, true));
	TestFalse(TEXT("a sound of the world at the limit"), URixeAudioSubsystem::HasFreeVoice(32, 32, true));
	TestTrue(TEXT("the player's own damage when the others fill the limit"), URixeAudioSubsystem::HasFreeVoice(32, 32, false));
	TestFalse(TEXT("own sounds are limited too"), URixeAudioSubsystem::HasFreeVoice(40, 32, false));
	return true;
}

// The observer reads Blueprint variables by name: a rename would silence a sound without any compile error.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeAudioNamesTest, "RIXE.Audio.BlueprintNames",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRixeAudioNamesTest::RunTest(const FString&)
{
	const TCHAR* const Expected[][2] = {
		{ TEXT("/Game/Variant_Shooter/Blueprints/BP_ShooterCharacter.BP_ShooterCharacter_C"), TEXT("Current HP,bDeadRep,Team Byte,Current Weapon,Owned Weapons") },
		{ TEXT("/Game/Variant_Shooter/Blueprints/AI/BP_ShooterNPC.BP_ShooterNPC_C"), TEXT("Current HP,bDeadRep,Team Byte,Weapon") },
		{ TEXT("/Game/Variant_Shooter/Blueprints/Pickups/BP_ShooterWeaponBase.BP_ShooterWeaponBase_C"), TEXT("Current Bullets,Mag Size,RixeReloading") },
		{ TEXT("/Game/Variant_Shooter/Blueprints/BP_ShooterPlayerController.BP_ShooterPlayerController_C"), TEXT("RixeHitSeq,RixeHitKind") },
		{ TEXT("/Game/Rixe/Blueprints/BP_RixeGameState.BP_RixeGameState_C"), TEXT("ChatLog,WinningTeam") },
	};
	for (const auto& Row : Expected)
	{
		const UClass* Class = LoadClass<UObject>(nullptr, Row[0]);
		if (!TestNotNull(Row[0], Class))
		{
			continue;
		}
		TArray<FString> Names;
		FString(Row[1]).ParseIntoArray(Names, TEXT(","));
		for (const FString& Name : Names)
		{
			TestNotNull(Class->GetName() + TEXT(".") + Name, Class->FindPropertyByName(*Name));
		}
	}
	const TPair<const TCHAR*, ERixeSound> Weapons[] = {
		{ TEXT("/Game/Rixe/Weapons/Blueprints/BP_Rixe_AR.BP_Rixe_AR_C"), ERixeSound::ShotAR },
		{ TEXT("/Game/Rixe/Weapons/Blueprints/BP_Rixe_Pistol.BP_Rixe_Pistol_C"), ERixeSound::ShotPistol },
		{ TEXT("/Game/Rixe/Weapons/Blueprints/BP_Rixe_Sniper.BP_Rixe_Sniper_C"), ERixeSound::ShotSniper },
		{ TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_GrenadeLauncher.BP_ShooterWeapon_GrenadeLauncher_C"), ERixeSound::ShotLauncher },
	};
	for (const auto& W : Weapons)
	{
		TestEqual(W.Key, URixeAudioSubsystem::ShotFor(LoadClass<UObject>(nullptr, W.Key)), W.Value);
	}
	TestTrue(TEXT("bullet class"), URixeAudioSubsystem::IsBulletClass(LoadClass<UObject>(nullptr,
		TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Projectiles/BP_ShooterProjectile_Bullet.BP_ShooterProjectile_Bullet_C"))));
	TestFalse(TEXT("grenade class"), URixeAudioSubsystem::IsBulletClass(LoadClass<UObject>(nullptr,
		TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Projectiles/BP_ShooterProjectile_Grenade.BP_ShooterProjectile_Grenade_C"))));
	return true;
}

#endif
