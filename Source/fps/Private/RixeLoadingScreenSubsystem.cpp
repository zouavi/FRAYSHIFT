// RIXE custom loading screen, see RixeLoadingScreenSubsystem.h.
#include "RixeLoadingScreenSubsystem.h"
#include "RixeViewportLayers.h"

#include "RixeLoadingImage.h"
#include "RixeGraphicsPresets.h"
#include "RixePresentation.h"
#include "RixeLoadingScreenPanel.h"
#include "RixeMatchClock.h"
#include "RixeSaveFile.h"

#include "Async/Async.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#if !UE_BUILD_SHIPPING
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif
#include "Misc/SecureHash.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "MoviePlayer.h"
#include "Subsystems/SubsystemCollection.h"
#include "UObject/UObjectGlobals.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <commdlg.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

#define LOCTEXT_NAMESPACE "RixeLoadingScreen"

namespace
{
#if PLATFORM_WINDOWS
	/** Blocking: call from a thread of its own. Empty when the player cancels. */
	FString RixeAskImagePath(const void* Owner)
	{
		FPlatformMisc::CoInitialize();
		wchar_t Buffer[2048] = L"";
		OPENFILENAMEW Dialog;
		FMemory::Memzero(Dialog);
		Dialog.lStructSize = sizeof(Dialog);
		Dialog.hwndOwner = static_cast<HWND>(const_cast<void*>(Owner));
		Dialog.lpstrFilter = L"Images (PNG, JPEG)\0*.png;*.jpg;*.jpeg\0\0";
		Dialog.lpstrFile = Buffer;
		Dialog.nMaxFile = UE_ARRAY_COUNT(Buffer);
		Dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
		const bool bPicked = GetOpenFileNameW(&Dialog) != 0;
		FPlatformMisc::CoUninitialize();
		return bPicked ? FString(Buffer) : FString();
	}
#endif
}

bool URixeLoadingScreenSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

void URixeLoadingScreenSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	OfficialArt = RixePresentation::MenuArt();
	// Loaded here so worker threads can decode.
	FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	Refresh();
	LoadStored();
	if (auto* Graphics=Collection.InitializeDependency<URixeGraphicsSubsystem>())
		Graphics->OnSettingsApplied.AddUObject(this,&URixeLoadingScreenSubsystem::LoadMapArt);
	LoadMapArt();
	FCoreUObjectDelegates::PreLoadMapWithContext.AddUObject(this,&URixeLoadingScreenSubsystem::CaptureDestination);
	if (IsMoviePlayerEnabled() && GetMoviePlayer())
	{
		GetMoviePlayer()->OnPrepareLoadingScreen().AddUObject(this, &URixeLoadingScreenSubsystem::PrepareMovieScreen);
	}
	// Seamless travel (match restart) never goes through LoadMap, so MoviePlayer does not cover it.
	FWorldDelegates::OnSeamlessTravelStart.AddUObject(this, &URixeLoadingScreenSubsystem::ShowTravelScreen);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &URixeLoadingScreenSubsystem::HideTravelScreen);
}

void URixeLoadingScreenSubsystem::Deinitialize()
{
	if (IsMoviePlayerEnabled() && GetMoviePlayer())
	{
		GetMoviePlayer()->OnPrepareLoadingScreen().RemoveAll(this);
	}
	FCoreUObjectDelegates::PreLoadMapWithContext.RemoveAll(this);
	FWorldDelegates::OnSeamlessTravelStart.RemoveAll(this);
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
	ClosePanel();
	HideTravelScreen(nullptr);
	if (auto* Graphics=GetGameInstance() ? GetGameInstance()->GetSubsystem<URixeGraphicsSubsystem>() : nullptr)
		Graphics->OnSettingsApplied.RemoveAll(this);
	CancelMapArt();
	Super::Deinitialize();
}

FString URixeLoadingScreenSubsystem::ImagePath() const
{
	return FPaths::Combine(RootOverride.IsEmpty() ? FPaths::ProjectSavedDir() : RootOverride, TEXT("RixeLocal"), TEXT("LoadingScreen.jpg"));
}

FString URixeLoadingScreenSubsystem::FramingPath() const
{
	return FPaths::ChangeExtension(ImagePath(), TEXT("txt"));
}

bool URixeLoadingScreenSubsystem::ReadImage(const FString& Path, FImage& Out, FText& OutError,
	int64 ExpectedBytes, const TCHAR* ExpectedSha1)
{
	using namespace RixeLoadingImage;
	const int64 FileSize = IFileManager::Get().FileSize(*Path);
	TArray<uint8> Bytes;
	if (FileSize > MaxBytes || (ExpectedSha1 && FileSize != ExpectedBytes))
	{
		OutError = Describe(EProblem::TooBig);
		return false;
	}
	if (FileSize < 0 || !FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
	{
		OutError = LOCTEXT("Unreadable", "Fichier introuvable ou illisible.");
		return false;
	}
	if (ExpectedSha1 && (ExpectedBytes <= 0 || FileSize != ExpectedBytes || Bytes.Num() != ExpectedBytes
		|| !FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num()).ToString().Equals(ExpectedSha1, ESearchCase::IgnoreCase)))
	{
		OutError = Describe(EProblem::Format);
		return false;
	}
	FIntPoint Size;
	const EProblem Problem = Check(Bytes, Size);
	if (Problem != EProblem::None)
	{
		OutError = Describe(Problem);
		return false;
	}
	FImage Decoded;
	if (!FImageUtils::DecompressImage(Bytes.GetData(), Bytes.Num(), Decoded))
	{
		OutError = Describe(EProblem::Format);
		return false;
	}
	FImage Plain;
	Decoded.CopyTo(Plain, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	const int32 Long = FMath::Max(Plain.SizeX, Plain.SizeY);
	if (Long <= DisplaySide)
	{
		Out = MoveTemp(Plain);
		return true;
	}
	Out.Init(FMath::Max(1, Plain.SizeX * DisplaySide / Long), FMath::Max(1, Plain.SizeY * DisplaySide / Long),
		ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	FImageCore::ResizeImage(Plain, Out);
	return true;
}

void URixeLoadingScreenSubsystem::LoadStored()
{
	const FString Path = ImagePath();
	if (!FPaths::FileExists(Path))
	{
		return;
	}
	const TWeakObjectPtr<URixeLoadingScreenSubsystem> Self(this);
	const int32 Started = Generation;
	// Never waited on: until it is ready, or if the file is damaged, the default background is shown.
	Async(EAsyncExecution::ThreadPool, [Self, Path, Started]()
	{
		TSharedRef<FImage> Image = MakeShared<FImage>();
		FText Error;
		if (!ReadImage(Path, *Image, Error))
		{
			return;
		}
		AsyncTask(ENamedThreads::GameThread, [Self, Image, Started]()
		{
			if (Self.IsValid() && Self->Generation == Started)
			{
				Self->Current = FImageUtils::CreateTexture2DFromImage(*Image);
			}
		});
	});
}

void URixeLoadingScreenSubsystem::Refresh()
{
	if (!FPaths::FileExists(ImagePath()))
	{
		Current = nullptr;
	}
	FRixeLoadingFraming Value;
	FString Text;
	TArray<FString> Parts;
	bool bTooLarge = false;
	constexpr int32 MaxFramingBytes = 1024;	// four numbers, see SaveFraming
	if (RixeSaveFile::ReadText(FramingPath(), MaxFramingBytes, Text, bTooLarge)
		&& Text.ParseIntoArray(Parts, TEXT(";")) == 4)
	{
		Value.Veil = FCString::Atof(*Parts[0]);
		Value.Zoom = FCString::Atof(*Parts[1]);
		Value.Pan = FVector2f(FCString::Atof(*Parts[2]), FCString::Atof(*Parts[3]));
	}
	SetFraming(Value);
}

void URixeLoadingScreenSubsystem::SetFraming(const FRixeLoadingFraming& Value)
{
	auto Keep = [](float V, float Min, float Max, float Default) { return FMath::IsFinite(V) ? FMath::Clamp(V, Min, Max) : Default; };
	Framing.Veil = Keep(Value.Veil, 0.f, 0.9f, 0.45f);
	Framing.Zoom = Keep(Value.Zoom, 1.f, RixeLoadingImage::MaxZoom, 1.f);
	Framing.Pan = FVector2f(Keep(Value.Pan.X, -1.f, 1.f, 0.f), Keep(Value.Pan.Y, -1.f, 1.f, 0.f));
}

bool URixeLoadingScreenSubsystem::SaveFraming()
{
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(FramingPath()), true);
	const bool bSaved = RixeSaveFile::WriteText(FramingPath(), FString::Printf(TEXT("%.3f;%.3f;%.3f;%.3f"),
		Framing.Veil, Framing.Zoom, Framing.Pan.X, Framing.Pan.Y));
	if (!bSaved)
	{
		Status = LOCTEXT("FramingNotSaved", "Cadrage non enregistré (écriture impossible).");
	}
	else if (bFramingFailed)
	{
		Status = FText::GetEmpty();
	}
	bFramingFailed = !bSaved;
	return bSaved;
}

void URixeLoadingScreenSubsystem::ChooseFile()
{
#if PLATFORM_WINDOWS
	if (bChoosing || !FSlateApplication::IsInitialized())
	{
		return;
	}
	bChoosing = true;
	Status = LOCTEXT("Choosing", "Choisissez un fichier PNG ou JPEG…");
	const void* Owner = FSlateApplication::Get().FindBestParentWindowHandleForDialogs(nullptr);
	const TWeakObjectPtr<URixeLoadingScreenSubsystem> Self(this);
	// Its own thread: a modal dialog on the game thread would freeze a hosted match.
	Async(EAsyncExecution::Thread, [Self, Owner]()
	{
		const FString Path = RixeAskImagePath(Owner);
		TSharedRef<FImage> Image = MakeShared<FImage>();
		FText Error;
		const bool bRead = !Path.IsEmpty() && ReadImage(Path, *Image, Error);
		AsyncTask(ENamedThreads::GameThread, [Self, Image, Error, bRead]()
		{
			if (!Self.IsValid())
			{
				return;
			}
			Self->bChoosing = false;
			Self->Status = Error;
			if (bRead)
			{
				Self->SetCandidate(*Image);
			}
		});
	});
#endif
}

void URixeLoadingScreenSubsystem::SetCandidate(const FImage& Image)
{
	Candidate = FImageUtils::CreateTexture2DFromImage(Image);
	CandidateImage = Candidate ? MakeShared<FImage>(Image).ToSharedPtr() : nullptr;
	Status = LOCTEXT("Preview", "Aperçu : « Valider » pour garder cette image.");
}

bool URixeLoadingScreenSubsystem::Confirm()
{
	TArray64<uint8> Encoded;
	if (!CandidateImage || !FImageUtils::CompressImage(Encoded, TEXT("jpg"), *CandidateImage, 92))
	{
		return false;
	}
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(ImagePath()), true);
	if (!RixeSaveFile::Write(ImagePath(), TArray<uint8>(Encoded.GetData(), static_cast<int32>(Encoded.Num()))))
	{
		Status = LOCTEXT("NotSaved", "L'image n'a pas pu être enregistrée.");
		return false;
	}
	++Generation;
	Current = Candidate;
	Cancel();
	if (SaveFraming())
	{
		Status = LOCTEXT("Saved", "Image enregistrée sur ce PC.");
	}
	return true;
}

void URixeLoadingScreenSubsystem::Cancel()
{
	Candidate = nullptr;
	CandidateImage.Reset();
	Status = FText::GetEmpty();
}

bool URixeLoadingScreenSubsystem::RemoveImage()
{
	Cancel();
	++Generation;
	Current = nullptr;
	// Only the game's own copy; the player's original file is never touched.
	const bool bGone = !FPaths::FileExists(ImagePath()) || IFileManager::Get().Delete(*ImagePath(), false, true);
	IFileManager::Get().Delete(*FramingPath(), false, true, true);
	SetFraming(FRixeLoadingFraming());
	Status = bGone ? LOCTEXT("Removed", "Fond par défaut rétabli.") : LOCTEXT("NotRemoved", "L'image n'a pas pu être supprimée.");
	return bGone;
}

void URixeLoadingScreenSubsystem::OpenPanel()
{
	const ULocalPlayer* Player = GetGameInstance() ? GetGameInstance()->GetFirstGamePlayer() : nullptr;
	UGameViewportClient* Viewport = Player ? Player->ViewportClient.Get() : nullptr;
	if (!Viewport)
	{
		return;
	}
	// A level change removes viewport widgets without telling us: always start from a new one.
	ClosePanel();
	Refresh();
	const TSharedRef<SRixeLoadingPanel> New = SNew(SRixeLoadingPanel).Screen(this);
	Panel = New;
	Viewport->AddViewportWidgetContent(New, RixeViewportLayers::NativeSettings);
	FSlateApplication::Get().SetKeyboardFocus(New->GetFirstControl());
}

void URixeLoadingScreenSubsystem::ClosePanel()
{
	if (!Panel)
	{
		return;
	}
	if (UGameViewportClient* Viewport = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(Panel.ToSharedRef());
	}
	Panel.Reset();
	Cancel();
}

bool URixeLoadingScreenSubsystem::IsUltraLoading() const
{
	const auto* Graphics=GetGameInstance() ? GetGameInstance()->GetSubsystem<URixeGraphicsSubsystem>() : nullptr;
	return Graphics && Graphics->GetActive().Preset==ERixeGraphicsPreset::Ultra;
}

bool URixeLoadingScreenSubsystem::IsLoadingMotionReduced() const
{
	const auto* Graphics=GetGameInstance() ? GetGameInstance()->GetSubsystem<URixeGraphicsSubsystem>() : nullptr;
	return Graphics && Graphics->IsMotionReduced();
}

FRixeLoadingFraming URixeLoadingScreenSubsystem::DefaultFraming() const
{
	FRixeLoadingFraming Value;
	// Header/footer contrast is now supplied by static gradients. Preserve the
	// user's own veil unchanged; only the official default brightens.
	Value.Veil=IsUltraLoading() ? .12f : .28f;
	return Value;
}

void URixeLoadingScreenSubsystem::CancelMapArt()
{
	if (MapArtRequest) MapArtRequest->Store(false);
	MapArtRequest.Reset();
	MapArt.Reset();
}

void URixeLoadingScreenSubsystem::LoadMapArt()
{
	// Selected Ultra only. Leave no new allocations on lower settings;
	// an in-flight decode may finish but cannot upload after cancellation.
	if (!IsUltraLoading()) { CancelMapArt(); return; }
	if (MapArtRequest) return;
	const auto Request=MakeShared<TAtomic<bool>, ESPMode::ThreadSafe>(true);
	MapArtRequest=Request;
	// The three approved, bounded JPEG derivatives are staged as UFS files.
	// Preload on a worker on entering Ultra, never from a travel callback.
	// Missing or altered files leave an empty slot; originals stay private.
	const FString Root=FPaths::ProjectContentDir()/TEXT("Slate/Loading");
	MapArt.SetNum(3);
	const TWeakObjectPtr<URixeLoadingScreenSubsystem> Self(this);
	Async(EAsyncExecution::ThreadPool,[Self,Root,Request]()
	{
		struct FMapImage { const TCHAR* Name; int64 Bytes; const TCHAR* Sha1; };
		// SHA-1 is a runtime corruption check, not release clearance. The
		// independent package audit uses SHA-256 for the exact staged bytes.
		const FMapImage Images[]={
			{TEXT("Arena-Ultra.jpg"),521140,TEXT("53c1076f9f393cdc06090ffbafb2ea4bd744d28e")},
			{TEXT("Depot-Ultra.jpg"),627379,TEXT("b6dd7420e1028cfedae1a104c6b87504a6aa535c")},
			{TEXT("Estuaire-Ultra.jpg"),614720,TEXT("6e8d2daae21ef3f2dbfa69fa7b9c35ef90c377f9")}
		};
		for (int32 I=0;Request->Load() && I<UE_ARRAY_COUNT(Images);++I)
		{
			const FString Path=Root/Images[I].Name;
			TSharedRef<FImage> Image=MakeShared<FImage>();
			FText Error;
			if (!ReadImage(Path,*Image,Error,Images[I].Bytes,Images[I].Sha1)) continue;
			if (Image->SizeX!=1600 || Image->SizeY!=900) continue;
			AsyncTask(ENamedThreads::GameThread,[Self,Image,I,Request]()
			{
				if (Request->Load() && Self.IsValid() && Self->IsUltraLoading() && Self->MapArt.IsValidIndex(I))
					Self->MapArt[I]=FImageUtils::CreateTexture2DFromImage(*Image);
			});
		}
	});
}

UTexture2D* URixeLoadingScreenSubsystem::TravelTexture(const FString& Destination) const
{
	UTexture2D* Chosen = SelectTravelTexture(Destination, IsUltraLoading());
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("RixeLoadingDiagnostics")))
	{
		const int32 Index=MapArt.IndexOfByPredicate([Chosen](const TObjectPtr<UTexture2D>& Texture){return Chosen && Texture.Get()==Chosen;});
		UE_LOG(LogTemp, Display, TEXT("RixeLoadingSelection map=%d ultra=%d artSlot=%d personal=%d"),
			static_cast<int32>(RixeLoadingMapFor(Destination)), IsUltraLoading() ? 1 : 0, Index, Current && Chosen==Current.Get() ? 1 : 0);
	}
#endif
	return Chosen;
}

UTexture2D* URixeLoadingScreenSubsystem::SelectTravelTexture(const FString& Destination, bool bUltra) const
{
	if (Current) return Current.Get();
	if (bUltra)
	{
		const auto Map=RixeLoadingMapFor(Destination);
		const int32 Index=Map==ERixeLoadingMap::Arena ? 0 : Map==ERixeLoadingMap::Depot ? 1 : Map==ERixeLoadingMap::Estuaire ? 2 : INDEX_NONE;
		if (MapArt.IsValidIndex(Index) && MapArt[Index]) return MapArt[Index].Get();
	}
	return OfficialArt.Get();
}

void URixeLoadingScreenSubsystem::CaptureDestination(const FWorldContext& Context,const FString& Destination)
{
	if (Context.OwningGameInstance!=GetGameInstance()) return;
	// This delegate precedes the MoviePlayer's PreLoadMap callback in UE5.8.
	// Store only the canonical known package name; never a join code/URL.
	switch (RixeLoadingMapForTravel(Destination,false,false))
	{
	case ERixeLoadingMap::Arena: PendingDestination=TEXT("Lvl_ArenaShooter"); break;
	case ERixeLoadingMap::Depot: PendingDestination=TEXT("Lvl_RixeDepot"); break;
	case ERixeLoadingMap::Estuaire: PendingDestination=TEXT("Lvl_RixeEstuaire"); break;
	case ERixeLoadingMap::Range: PendingDestination=TEXT("Lvl_RixeRange"); break;
	default: PendingDestination.Reset(); break;
	}
}

void URixeLoadingScreenSubsystem::PrepareMovieScreen()
{
	Refresh();
	FLoadingScreenAttributes Screen;
	Screen.bAutoCompleteWhenLoadingCompletes = true;
	Screen.WidgetLoadingScreen = RixeMakeLoadingView(TravelTexture(PendingDestination),Current ? Framing : DefaultFraming(),
		PendingDestination,IsUltraLoading(),IsLoadingMotionReduced());
	PendingDestination.Reset();
	GetMoviePlayer()->SetupLoadingScreen(Screen);
}

void URixeLoadingScreenSubsystem::ShowTravelScreen(UWorld* World, const FString& Destination)
{
	UGameViewportClient* Viewport = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr;
	if (!Viewport || !World || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	HideTravelScreen(nullptr);
	Refresh();
	const ARixeGameState* Match=World->GetGameState<ARixeGameState>();
	const bool bReturningToLobby=Match && Match->bReturnToLobby;
	const FString SafeDestination=RixeLoadingMapForTravel(Destination,true,bReturningToLobby)==ERixeLoadingMap::Unknown ? FString() : Destination;
	TravelScreen = RixeMakeLoadingView(TravelTexture(SafeDestination),Current ? Framing : DefaultFraming(),
		SafeDestination,IsUltraLoading(),IsLoadingMotionReduced());
	Viewport->AddViewportWidgetContent(TravelScreen.ToSharedRef(), 200);
}

void URixeLoadingScreenSubsystem::HideTravelScreen(UWorld* LoadedWorld)
{
	if (LoadedWorld && LoadedWorld->GetGameInstance() && LoadedWorld->GetGameInstance()!=GetGameInstance()) return;
	PendingDestination.Reset();
	if (!TravelScreen)
	{
		return;
	}
	if (UGameViewportClient* Viewport = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(TravelScreen.ToSharedRef());
	}
	TravelScreen.Reset();
}

#undef LOCTEXT_NAMESPACE
