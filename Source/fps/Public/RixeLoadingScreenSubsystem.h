// Custom loading-screen background (spec 72): one local image, shown while a map loads. Never sent anywhere.
#pragma once

#include "CoreMinimal.h"
#include "Templates/Atomic.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RixeLoadingScreenSubsystem.generated.h"

struct FImage;
class SWidget;
class UTexture2D;
struct FWorldContext;

/** How the image is shown. */
struct FRixeLoadingFraming
{
	/** Darkness of the veil that keeps the loading text readable. */
	float Veil = 0.45f;
	float Zoom = 1.f;
	/** -1..1 inside the part that "cover" framing cuts off. */
	FVector2f Pan = FVector2f::ZeroVector;
};

UCLASS()
class FPS_API URixeLoadingScreenSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Checks, decodes and downscales a file. Any thread once the ImageWrapper module is loaded. */
	static bool ReadImage(const FString& Path, FImage& Out, FText& OutError,
		int64 ExpectedBytes = 0, const TCHAR* ExpectedSha1 = nullptr);

	/** Opens the computer's file selector; the chosen image becomes a preview, nothing is saved. */
	void ChooseFile();
	void SetCandidate(const FImage& Image);
	bool HasCandidate() const { return Candidate != nullptr; }
	/** Stores the previewed image (a downscaled copy, the player's file is not touched). */
	bool Confirm();
	void Cancel();
	/** Back to the official default background. */
	bool RemoveImage();

	UTexture2D* GetShownTexture() const { return Candidate ? Candidate : Current; }
	/** The settings preview uses the same default background and framing as travel. */
	UTexture2D* GetPreviewTexture() const { return GetShownTexture() ? GetShownTexture() : OfficialArt.Get(); }
	FRixeLoadingFraming GetPreviewFraming() const { return GetShownTexture() ? Framing : DefaultFraming(); }
	bool IsUltraLoading() const;
	bool IsLoadingMotionReduced() const;
	const FRixeLoadingFraming& GetFraming() const { return Framing; }
	/** Clamped; SaveFraming writes it. */
	void SetFraming(const FRixeLoadingFraming& Value);
	/** False when it could not be written; GetStatus then says so. */
	bool SaveFraming();
	const FText& GetStatus() const { return Status; }

	void OpenPanel();
	void ClosePanel();

	/** Re-reads the disk: a full data reset may have removed both files. */
	void Refresh();

	FString ImagePath() const;
	void SetRootForTests(const FString& Dir) { RootOverride = Dir; }

private:
	FString FramingPath() const;
	void LoadStored();
	void LoadMapArt();
	void CancelMapArt();
	void CaptureDestination(const FWorldContext& Context, const FString& Destination);
	UTexture2D* TravelTexture(const FString& Destination) const;
	UTexture2D* SelectTravelTexture(const FString& Destination, bool bUltra) const;
#if WITH_DEV_AUTOMATION_TESTS
	friend class FRixeLoadingArtSelectionTest;
#endif
	FRixeLoadingFraming DefaultFraming() const;
	void ShowTravelScreen(UWorld* World, const FString& MapName);
	void HideTravelScreen(UWorld* World);
	void PrepareMovieScreen();

	UPROPERTY()
	TObjectPtr<UTexture2D> Current;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> OfficialArt;

	// Three preloaded official derivatives, selected only on Ultra for a known map.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> MapArt;
	TSharedPtr<TAtomic<bool>, ESPMode::ThreadSafe> MapArtRequest;
	FString PendingDestination;

	UPROPERTY()
	TObjectPtr<UTexture2D> Candidate;

	/** Pixels of Candidate, kept until Confirm or Cancel. */
	TSharedPtr<FImage> CandidateImage;
	FRixeLoadingFraming Framing;
	FText Status;
	bool bFramingFailed = false;
	FString RootOverride;
	TSharedPtr<SWidget> Panel;
	TSharedPtr<SWidget> TravelScreen;
	/** Drops the result of a startup read overtaken by the player. */
	int32 Generation = 0;
	bool bChoosing = false;
};
