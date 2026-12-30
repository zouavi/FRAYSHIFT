// RIXE sound effects: observation of the local world and playback.
#include "RixeAudio.h"

#include "RixeCharacterMovement.h"
#include "RixeCharacter.h"
#include "RixeDoor.h"
#include "RixeMatchClock.h"
#include "RixePlayerState.h"
#include "RixeReflect.h"
#include "RixeSaveFile.h"
#include "RixeAudioOutput.h"
#include "RixeSoundPanel.h"
#include "RixeSoundPrefs.h"

#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputAction.h"
#include "Kismet/GameplayStatics.h"
#include "Layout/WidgetPath.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeAudio, Log, All);

static TAutoConsoleVariable<int32> CVarRixeAudioEnabled(TEXT("rixe.audio.Enabled"), 1,
	TEXT("1 = play the RIXE sound effects."), ECVF_Default);
static TAutoConsoleVariable<int32> CVarRixeAudioLog(TEXT("rixe.audio.Log"), 0,
	TEXT("1 = log every sound effect played (test aid)."), ECVF_Default);
static TAutoConsoleVariable<int32> CVarRixeAudioWorldVoices(TEXT("rixe.audio.WorldVoices"), 32,
	TEXT("Sounds of the world played at the same time (lower it to test a full mix)."), ECVF_Default);

namespace RixeAudio
{
	constexpr int32 OwnVoices = 8;		// kept free for the player's own sounds

	static void LogPlay(const FRixeAudioEvent& Event, const TCHAR* Outcome)
	{
		if (CVarRixeAudioLog.GetValueOnGameThread() != 0)
		{
			UE_LOG(LogRixeAudio, Log, TEXT("play %s%s volume %.2f pitch %.2f: %s"), RixeAudioSynth::Name(Event.Sound),
				Event.bSpatial ? TEXT(" (in the world)") : TEXT(""), Event.Volume, Event.Pitch, Outcome);
		}
	}

	// Read for every character, every frame.
	static const FName CurrentHp(TEXT("Current HP"));
	static const FName DeadRep(TEXT("bDeadRep"));
	static const FName CurrentWeapon(TEXT("Current Weapon"));
	static const FName BotWeapon(TEXT("Weapon"));
	static const FName CurrentBullets(TEXT("Current Bullets"));
	static const FName Reloading(TEXT("RixeReloading"));
	static const FName OwnedWeapons(TEXT("Owned Weapons"));

	static bool ReadNumber(const UObject* Obj, FName Name, double& Out)
	{
		const FNumericProperty* P = RixeReflect::Find<FNumericProperty>(Obj, Name);
		if (!P)
		{
			return false;
		}
		const void* V = P->ContainerPtrToValuePtr<void>(Obj);
		Out = P->IsFloatingPoint() ? P->GetFloatingPointPropertyValue(V) : static_cast<double>(P->GetSignedIntPropertyValue(V));
		return true;
	}

	static bool ReadBool(const UObject* Obj, FName Name)
	{
		const FBoolProperty* P = RixeReflect::Find<FBoolProperty>(Obj, Name);
		return P && P->GetPropertyValue_InContainer(Obj);
	}

	static const UObject* ReadObject(const UObject* Obj, FName Name)
	{
		const FObjectPropertyBase* P = RixeReflect::Find<FObjectPropertyBase>(Obj, Name);
		return P ? P->GetObjectPropertyValue_InContainer(Obj) : nullptr;
	}

	/** A whole Blueprint variable as text, to notice that it changed (the chat log). */
	static bool ReadText(const UObject* Obj, const TCHAR* Name, FString& Out)
	{
		const FProperty* P = Obj ? Obj->GetClass()->FindPropertyByName(Name) : nullptr;
		if (!P)
		{
			return false;
		}
		Out.Reset();
		P->ExportText_InContainer(0, Out, Obj, nullptr, nullptr, PPF_None);
		return true;
	}

	/** The loudness of each sound before the player's volume setting. Own feedback stays under the game sounds. */
	static float Level(ERixeSound Sound)
	{
		switch (Sound)
		{
		case ERixeSound::Footstep:		return 0.35f;
		case ERixeSound::Jump:
		case ERixeSound::Land:
		case ERixeSound::Slide:
		case ERixeSound::Mantle:		return 0.5f;
		case ERixeSound::UiClick:
		case ERixeSound::ChatMessage:
		case ERixeSound::Impact:		return 0.4f;
		case ERixeSound::ShotSniper:
		case ERixeSound::ShotShotgun:
		case ERixeSound::Explosion:		return 0.9f;
		default:						return 0.65f;
		}
	}
}

// Watches input without consuming it (Slate's pre-input events exist in editor builds only).
class FRixeClickListener : public IInputProcessor
{
public:
	explicit FRixeClickListener(URixeAudioSubsystem* InOwner) : Owner(InOwner) {}
	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& Event) override
	{
		if (URixeAudioSubsystem* Audio = Owner.Get()) { Audio->HandleKeyDown(Event); }
		return false;
	}
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& Event) override
	{
		if (URixeAudioSubsystem* Audio = Owner.Get()) { Audio->HandleMouseDown(Event); }
		return false;
	}
	virtual const TCHAR* GetDebugName() const override { return TEXT("RixeClickListener"); }

private:
	TWeakObjectPtr<URixeAudioSubsystem> Owner;
};

bool URixeAudioSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

void URixeAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Attenuation = NewObject<USoundAttenuation>(this);
	Attenuation->Attenuation.bAttenuate = true;
	Attenuation->Attenuation.bSpatialize = true;
	Attenuation->Attenuation.AttenuationShapeExtents = FVector(RixeSoundMarkers::InnerRadius, 0.f, 0.f);
	Attenuation->Attenuation.FalloffDistance = RixeSoundMarkers::Falloff;
	// Walls and doors muffle what is behind them (spec 33.3).
	Attenuation->Attenuation.bEnableOcclusion = true;
	Attenuation->Attenuation.OcclusionTraceChannel = ECC_Visibility;
	Attenuation->Attenuation.OcclusionLowPassFilterFrequency = 900.f;
	Attenuation->Attenuation.OcclusionVolumeAttenuation = RixeSoundMarkers::OcclusionVolume;
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &URixeAudioSubsystem::Tick), 0.f);
	if (FSlateApplication::IsInitialized())
	{
		ClickListener = MakeShared<FRixeClickListener>(this);
		FSlateApplication::Get().RegisterInputPreProcessor(ClickListener);
	}
}

void URixeAudioSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	if (ClickListener && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(ClickListener);
	}
	ClickListener.Reset();
	CloseSoundPanel();
	LeaveWorld();
	Super::Deinitialize();
}

ERixeSound URixeAudioSubsystem::ShotFor(const UClass* WeaponClass)
{
	if (!WeaponClass)
	{
		return ERixeSound::None;
	}
	const FString Name = WeaponClass->GetName();
	if (Name.Contains(TEXT("GrenadeLauncher")))	{ return ERixeSound::ShotLauncher; }
	if (Name.Contains(TEXT("Revolver")))		{ return ERixeSound::ShotRevolver; }
	if (Name.Contains(TEXT("Pistol")))			{ return ERixeSound::ShotPistol; }
	if (Name.Contains(TEXT("SMG")))				{ return ERixeSound::ShotSMG; }
	if (Name.Contains(TEXT("LMG")))				{ return ERixeSound::ShotLMG; }
	if (Name.Contains(TEXT("DMR")))				{ return ERixeSound::ShotDMR; }
	if (Name.Contains(TEXT("Sniper")))			{ return ERixeSound::ShotSniper; }
	if (Name.Contains(TEXT("Shotgun")))			{ return ERixeSound::ShotShotgun; }
	return ERixeSound::ShotAR;
}

FRixePawnSnapshot URixeAudioSubsystem::Snapshot(const APawn* Pawn, bool bLocal)
{
	FRixePawnSnapshot S;
	if (!Pawn)
	{
		return S;
	}
	S.Key = Pawn->GetUniqueID();
	S.bLocal = bLocal;
	S.Location = Pawn->GetActorLocation();
	S.Velocity = Pawn->GetVelocity();
	S.bHpKnown = RixeAudio::ReadNumber(Pawn, RixeAudio::CurrentHp, S.Hp);
	S.bDead = RixeAudio::ReadBool(Pawn, RixeAudio::DeadRep);

	if (const ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		if (const UCharacterMovementComponent* Move = Character->GetCharacterMovement())
		{
			S.bOnGround = Move->IsMovingOnGround();
			S.bFalling = Move->IsFalling();
			if (const URixeCharacterMovement* Rixe = Cast<URixeCharacterMovement>(Move))
			{
				S.bSliding = Rixe->RixeIsSliding();
				S.bMantling = Rixe->RixeIsMantling();
			}
		}
		S.bCrouched = Character->bIsCrouched;
	}

	const UObject* Weapon = RixeAudio::ReadObject(Pawn, RixeAudio::CurrentWeapon);
	if (!Weapon)
	{
		Weapon = RixeAudio::ReadObject(Pawn, RixeAudio::BotWeapon);	// bots carry one weapon
	}
	if (Weapon)
	{
		S.WeaponKey = Weapon->GetUniqueID();
		S.Shot = ShotFor(Weapon->GetClass());
		double Bullets = 0.0;
		if (RixeAudio::ReadNumber(Weapon, RixeAudio::CurrentBullets, Bullets))
		{
			S.Bullets = static_cast<int32>(Bullets);
		}
		S.bReloading = RixeAudio::ReadBool(Weapon, RixeAudio::Reloading);
	}
	if (const FArrayProperty* Owned = RixeReflect::Find<FArrayProperty>(Pawn, RixeAudio::OwnedWeapons))
	{
		S.NumWeapons = FScriptArrayHelper(Owned, Owned->ContainerPtrToValuePtr<void>(Pawn)).Num();
	}
	return S;
}

void URixeAudioSubsystem::EnterWorld(UWorld* World)
{
	LeaveWorld();
	TrackedWorld = World;
	if (World)
	{
		SpawnHandle = World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &URixeAudioSubsystem::WatchActor));
	}
}

void URixeAudioSubsystem::LeaveWorld()
{
	StopFinished(true);
	if (UWorld* World = TrackedWorld.Get())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	TrackedWorld.Reset();
	TrackedGameState.Reset();
	LastLocalPawn.Reset();
	Tracker.Reset();
	Markers.Reset();
	CloseSoundPanel();
	Doors.Reset();
	Pending.Reset();
	LocalSnapshot.Reset();
	LastChat.Reset();
	bChatKnown = false;
}

bool URixeAudioSubsystem::IsBulletClass(const UClass* Class)
{
	// Every projectile that does not explode: the weapons' bullets.
	for (const UClass* C = Class; C; C = C->GetSuperClass())
	{
		if (C->GetName().Contains(TEXT("Grenade")))
		{
			return false;
		}
		if (C->GetName() == TEXT("BP_ShooterProjectileBase_C"))
		{
			return true;
		}
	}
	return false;
}

void URixeAudioSubsystem::WatchActor(AActor* Actor)
{
	if (Actor && ARixeGameState::InPrematch(Actor->GetWorld())) return;
	if (!Actor)
	{
		return;
	}
	const FString Class = Actor->GetClass()->GetName();
	if (Class.Contains(TEXT("GrenadeExplosion")))
	{
		FRixeAudioEvent& E = Pending.AddDefaulted_GetRef();
		E.Sound = ERixeSound::Explosion;
		E.Location = Actor->GetActorLocation();
		E.bSpatial = true;
	}
	else if (IsBulletClass(Actor->GetClass()))
	{
		Actor->OnActorHit.AddUniqueDynamic(this, &URixeAudioSubsystem::HandleProjectileHit);
	}
}

void URixeAudioSubsystem::HandleProjectileHit(AActor* SelfActor, AActor* OtherActor, FVector NormalImpulse, const FHitResult& Hit)
{
	if (SelfActor)
	{
		SelfActor->OnActorHit.RemoveDynamic(this, &URixeAudioSubsystem::HandleProjectileHit);
	}
	// Surfaces only: a hit on a character is confirmed by the server's hit marker.
	if (!Cast<APawn>(OtherActor))
	{
		FRixeAudioEvent& E = Pending.AddDefaulted_GetRef();
		E.Sound = ERixeSound::Impact;
		E.Location = Hit.ImpactPoint;
		E.bSpatial = true;
	}
}

void URixeAudioSubsystem::CheckDoors(UWorld* World, TArray<FRixeAudioEvent>& Out)
{
	for (TActorIterator<ARixeDoor> It(World); It; ++It)
	{
		const bool bOpen = It->RixeIsOpen();
		bool* Known = Doors.Find(*It);
		if (!Known)
		{
			Doors.Add(*It, bOpen);
		}
		else if (*Known != bOpen)
		{
			*Known = bOpen;
			FRixeAudioEvent& E = Out.AddDefaulted_GetRef();
			E.Sound = bOpen ? ERixeSound::DoorOpen : ERixeSound::DoorClose;
			E.Location = It->GetActorLocation();
			E.bSpatial = true;
		}
	}
}

void URixeAudioSubsystem::CheckTrigger(UWorld* World, APlayerController* PC, const FRixePawnSnapshot& Local)
{
	if (!FRixeAudioTracker::IsEmptyTrigger(Local) || PC->ShouldShowMouseCursor())
	{
		return;
	}
	if (!FireAction.IsValid())
	{
		for (TObjectIterator<UInputAction> It; It; ++It)
		{
			if (It->GetName() == TEXT("IA_Shoot"))
			{
				FireAction = *It;
				break;
			}
		}
	}
	const UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
	if (!Input || !FireAction.IsValid())
	{
		return;
	}
	for (const FKey& Key : Input->QueryKeysMappedToAction(FireAction.Get()))	// follows the player's rebinding
	{
		if (PC->WasInputKeyJustPressed(Key))
		{
			FRixeAudioEvent E;
			E.Sound = ERixeSound::EmptyClick;
			Play(World, E);
			return;
		}
	}
}

bool URixeAudioSubsystem::Tick(float DeltaTime)
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	if (World != TrackedWorld.Get())
	{
		EnterWorld(World);
	}
	StopFinished(false);
	if (!World || !World->HasBegunPlay() || World->IsPaused())
	{
		return true;
	}
	ULocalPlayer* LP = GI->GetFirstGamePlayer();
	APlayerController* PC = LP ? LP->GetPlayerController(World) : nullptr;
	if (!PC)
	{
		return true;
	}

	TArray<FRixeAudioEvent> Events = MoveTemp(Pending);
	Pending.Reset();

	const AGameStateBase* GS = World->GetGameState();
	// Pawn and clock replicate on separate channels. Wait for both before the start cue.
	const ARixeGameState* State = Cast<ARixeGameState>(GS);
	const ARixeCharacter* Character = Cast<ARixeCharacter>(PC->GetPawn());
	const bool bPractice = State && (!State->HasOfficiallyStarted() || (Character && Character->bPracticePawn));
	if (GS != TrackedGameState.Get() || bPracticeAudio != bPractice)
	{
		if (bPracticeAudio)
		{
			// A fresh official pawn is not a respawn. Discard practice tails and indicators.
			StopFinished(true);
			Markers.Reset();
			Events.Reset();
		}
		bPracticeAudio = bPractice;
		TrackedGameState = GS;
		Tracker.Reset();
		bChatKnown = false;
		LastLocalPawn.Reset();
	}

	APawn* LocalPawn = PC->GetPawn();
	if (LocalPawn)
	{
		LastLocalPawn = LocalPawn;
	}
	else
	{
		LocalPawn = LastLocalPawn.Get();	// the controller may let go of the pawn at death
	}

	LocalSnapshot.Reset();
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		if (State && !State->CanObserve(LocalPawn, *It)) continue;
		const FRixePawnSnapshot S = Snapshot(*It, *It == LocalPawn);
		Tracker.ObservePawn(S, DeltaTime, Events);
		if (S.bLocal)
		{
			LocalSnapshot.Add(S);
		}
	}
	Tracker.Prune(DeltaTime);
	const FRixePawnSnapshot Local = LocalSnapshot.Num() > 0 ? LocalSnapshot[0] : FRixePawnSnapshot();

	if (const ARixeGameState* Match = Cast<ARixeGameState>(GS))
	{
		double Team = -1.0;
		RixeAudio::ReadNumber(LocalPawn, TEXT("Team Byte"), Team);
		int32 Winning = Match->GetWinningTeam();
		int32 LocalTeam = static_cast<int32>(Team);
		if (Match->bGunGame && Winning != 0)
		{
			// Free-for-all: win, draw or defeat comes from the Gun Game winners, seen as team 0.
			Winning = URixeMatchLibrary::FreeForAllResultFor(Match->GunGameWinners, PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString());
			LocalTeam = 0;
		}
		Tracker.ObserveMatch(Winning, LocalTeam, Match->GetRemainingSeconds(), !bPracticeAudio && Local.Key != 0, Events);
	}
	if (const ARixePlayerState* PS = Cast<ARixePlayerState>(PC->PlayerState))
	{
		Tracker.ObserveKills(PS->GetUniqueID(), PS->RixeKills, Events);
	}

	// The hit marker counter lives on the pawn or its controller.
	const UObject* HitOwner = LocalPawn;
	double HitSeq = 0.0;
	if (!RixeAudio::ReadNumber(HitOwner, TEXT("RixeHitSeq"), HitSeq))
	{
		HitOwner = PC;
		if (!RixeAudio::ReadNumber(HitOwner, TEXT("RixeHitSeq"), HitSeq))
		{
			HitOwner = nullptr;
		}
	}
	if (HitOwner)
	{
		double Kind = 1.0;
		RixeAudio::ReadNumber(HitOwner, TEXT("RixeHitKind"), Kind);
		Tracker.ObserveHit(HitOwner->GetUniqueID(), static_cast<int32>(HitSeq), static_cast<int32>(Kind), Local.Shot, Events);
	}

	CheckDoors(World, Events);

	// The whole log is exported to text to compare it: a few times a second is enough for a notification.
	FString Chat;
	const double Now = FPlatformTime::Seconds();
	const bool bCheckChat = !bChatKnown || Now >= NextChatCheck;
	if (bCheckChat)
	{
		NextChatCheck = Now + 0.2;
	}
	if (bCheckChat && RixeAudio::ReadText(GS, TEXT("ChatLog"), Chat))
	{
		if (bChatKnown && Chat != LastChat)
		{
			FRixeAudioEvent& E = Events.AddDefaulted_GetRef();
			E.Sound = ERixeSound::ChatMessage;
		}
		LastChat = MoveTemp(Chat);
		bChatKnown = true;
	}

	for (FRixeAudioEvent& Event : Events)
	{
		if (GetPrefs()->Apply(Event))	// false: the player turned this sound off
		{
			Mark(World, Event);
			Play(World, Event);
		}
	}
	CheckTrigger(World, PC, Local);
	return true;
}

URixeSoundPrefs* URixeAudioSubsystem::GetPrefs()
{
	if (!Prefs)
	{
		Prefs = Cast<URixeSoundPrefs>(RixeSaveFile::LoadSlot(URixeSoundPrefs::SlotName));
		if (!Prefs)
		{
			Prefs = NewObject<URixeSoundPrefs>(this);
		}
		Prefs->Sanitize();
	}
	return Prefs;
}

void URixeAudioSubsystem::SavePrefs()
{
	GetPrefs()->Sanitize();
	bSaveFailed = !UGameplayStatics::SaveGameToSlot(Prefs, URixeSoundPrefs::SlotName, 0);
}

void URixeAudioSubsystem::ResetPrefs()
{
	Prefs = NewObject<URixeSoundPrefs>(this);
	Markers.Reset();
	SavePrefs();
}

void URixeAudioSubsystem::ReloadPrefs()
{
	Prefs = nullptr;
	Markers.Reset();
	GetPrefs();
}

void URixeAudioSubsystem::Preview(ERixeSound Sound, float Volume)
{
	FRixeAudioEvent E;
	E.Sound = Sound;
	E.Volume = FMath::Clamp(Volume, 0.f, 1.f);
	Play(TrackedWorld.Get(), E);
}

URixeAudioOutput* URixeAudioSubsystem::GetOutput()
{
	if (!Output)
	{
		Output = NewObject<URixeAudioOutput>(this);
	}
	return Output;
}

void URixeAudioSubsystem::OpenSoundPanel()
{
	UGameViewportClient* Viewport = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr;
	if (!Viewport || SoundPanel)
	{
		return;
	}
	GetOutput()->Refresh();
	SoundPanel = SNew(SRixeSoundPanel).Audio(this);
	Viewport->AddViewportWidgetContent(SoundPanel.ToSharedRef(), 100);
	FSlateApplication::Get().SetKeyboardFocus(SoundPanel);
}

void URixeAudioSubsystem::CloseSoundPanel()
{
	if (!SoundPanel)
	{
		return;
	}
	if (UGameViewportClient* Viewport = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(SoundPanel.ToSharedRef());
	}
	SoundPanel.Reset();
	GetOutput()->Stop();
}

void URixeAudioSubsystem::Mark(UWorld* World, const FRixeAudioEvent& Event)
{
	const ERixeIndicatorCategory Category = RixeSoundMarkers::CategoryOf(Event.Sound);
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!Event.bSpatial || !PC || !GetPrefs()->Shows(Category))
	{
		return;	// only sounds from the world, never the player's own
	}
	FVector Listener;
	FRotator View;
	PC->GetPlayerViewPoint(Listener, View);
	const float Level = RixeAudio::Level(Event.Sound) * Event.Volume;
	const float Distance = FVector::Dist(Listener, Event.Location);
	if (RixeSoundMarkers::Audibility(Distance, Level, false) < RixeSoundMarkers::Threshold)
	{
		return;
	}
	// The wall test of the audio's occlusion: what is muffled in the ears is weaker on screen.
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RixeSoundIndicator), false, PC->GetPawn());
	const bool bOccluded = World->LineTraceTestByChannel(Listener, Event.Location, ECC_Visibility, Params);
	RixeSoundMarkers::Add(Markers, Category, RixeSoundMarkers::Sector(View.Yaw, Listener, Event.Location),
		RixeSoundMarkers::Audibility(Distance, Level, bOccluded), FPlatformTime::Seconds());
}

bool URixeAudioSubsystem::HasFreeVoice(int32 Playing, int32 WorldVoices, bool bSpatial)
{
	return Playing < WorldVoices + (bSpatial ? 0 : RixeAudio::OwnVoices);
}

void URixeAudioSubsystem::Play(UWorld* World, const FRixeAudioEvent& Event)
{
	if (!World || Event.Sound == ERixeSound::None || CVarRixeAudioEnabled.GetValueOnGameThread() == 0)
	{
		return;
	}
	if (!GEngine || !GEngine->UseSound() || !HasFreeVoice(Voices.Num(), CVarRixeAudioWorldVoices.GetValueOnGameThread(), Event.bSpatial))
	{
		RixeAudio::LogPlay(Event, TEXT("no audio"));
		return;
	}
	// The group volume only changes what is heard: the visual indicator still shows what the character can hear.
	const float GroupVolume = GetPrefs()->VolumeOf(Event.Sound);
	if (GroupVolume <= 0.f)
	{
		RixeAudio::LogPlay(Event, TEXT("group volume at zero"));
		return;
	}
	const TArray<int16>& Samples = RixeAudioSynth::Samples(Event.Sound);
	const float Seconds = static_cast<float>(Samples.Num()) / RixeAudioSynth::SampleRate;

	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(RixeAudioSynth::SampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = Seconds;
	Wave->bLooping = false;
	Wave->SoundGroup = SOUNDGROUP_Effects;
	Wave->Priority = Event.bSpatial ? 1.f : 2.f;	// the engine has its own limit of voices
	Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * sizeof(int16));

	const float Volume = RixeAudio::Level(Event.Sound) * Event.Volume * GroupVolume;
	UAudioComponent* Voice = Event.bSpatial
		? UGameplayStatics::SpawnSoundAtLocation(World, Wave, Event.Location, FRotator::ZeroRotator, Volume, Event.Pitch, 0.f, Attenuation)
		: UGameplayStatics::SpawnSound2D(World, Wave, Volume, Event.Pitch);
	RixeAudio::LogPlay(Event, Voice ? TEXT("voice started") : TEXT("out of earshot"));
	if (Voice)	// null when the sound is out of earshot
	{
		Voices.Add(Voice);
		VoiceEnds.Add(FPlatformTime::Seconds() + Seconds / FMath::Max(0.1f, Event.Pitch) + 0.1);
	}
}

void URixeAudioSubsystem::StopFinished(bool bAll)
{
	// A procedural wave never ends by itself.
	const double Now = FPlatformTime::Seconds();
	for (int32 i = Voices.Num() - 1; i >= 0; --i)
	{
		if (bAll || Now >= VoiceEnds[i] || !IsValid(Voices[i]))
		{
			if (IsValid(Voices[i]))
			{
				Voices[i]->Stop();
			}
			Voices.RemoveAtSwap(i);
			VoiceEnds.RemoveAtSwap(i);
		}
	}
}

bool URixeAudioSubsystem::IsOverButton(const FVector2D& ScreenPosition) const
{
	FSlateApplication& Slate = FSlateApplication::Get();
	const FWidgetPath Path = Slate.LocateWindowUnderMouse(ScreenPosition, Slate.GetInteractiveTopLevelWindows());
	for (int32 i = 0; i < Path.Widgets.Num(); ++i)
	{
		const FString Type = Path.Widgets[i].Widget->GetTypeAsString();
		if ((Type.Contains(TEXT("Button")) || Type.Contains(TEXT("CheckBox")) || Type.Contains(TEXT("ComboBox"))) && Path.Widgets[i].Widget->IsEnabled())
		{
			return true;
		}
	}
	return false;
}

void URixeAudioSubsystem::PlayUiClick()
{
	FRixeAudioEvent E;
	E.Sound = ERixeSound::UiClick;
	Play(TrackedWorld.Get(), E);
}

void URixeAudioSubsystem::HandleMouseDown(const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() == EKeys::LeftMouseButton && IsOverButton(Event.GetScreenSpacePosition()))
	{
		PlayUiClick();
	}
}

void URixeAudioSubsystem::HandleKeyDown(const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Event.IsRepeat() || (Key != EKeys::Enter && Key != EKeys::Virtual_Gamepad_Accept.GetVirtualKey() && Key != EKeys::Gamepad_FaceButton_Bottom))
	{
		return;
	}
	const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetUserFocusedWidget(Event.GetUserIndex());
	if (Focused && Focused->GetTypeAsString().Contains(TEXT("Button")))
	{
		PlayUiClick();
	}
}
