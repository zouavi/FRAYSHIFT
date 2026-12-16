// RIXE customisable crosshair (spec section 21). Purely visual: it reads only the local pawn's own
// movement and aim state, never any information about other players.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "RixeCrosshair.generated.h"

UENUM(BlueprintType)
enum class ERixeCrosshairShape : uint8
{
	Cross,
	Round,
};

/** One crosshair look. Every value is clamped by URixeCrosshairSubsystem::Sanitize. */
USTRUCT(BlueprintType)
struct FRixeCrosshairStyle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Crosshair")
	ERixeCrosshairShape Shape = ERixeCrosshairShape::Cross;

	/** Global scale applied to every length below (0.5 to 3). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Crosshair")
	float Size = 1.f;

	/** Line thickness in px (1 to 8). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Crosshair")
	float Thickness = 2.f;

	/** Cross: distance from the centre to each arm in px (0 to 40). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Crosshair")
	float Gap = 5.f;

	/** Cross: arm length in px (2 to 40). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Crosshair")
	float ArmLength = 8.f;

	/** Round: circle diameter in px (4 to 80). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Crosshair")
	float CircleDiameter = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Crosshair")
	FLinearColor Color = FLinearColor(0.f, 1.f, 1.f, 1.f);

	/** 0.1 to 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Crosshair")
	float Opacity = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Crosshair")
	bool bCenterDot = true;

	/** Thin black outline around every line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Crosshair")
	bool bOutline = true;

	/** Soft dark contrast halo behind the crosshair. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Crosshair")
	bool bHalo = false;

	/** Opens with the local player's own movement and jumps; static when false. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Crosshair")
	bool bDynamic = true;
};

UCLASS()
class FPS_API URixeCrosshairSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FRixeCrosshairStyle Active;

	/** Custom profile slots (3). */
	UPROPERTY()
	TArray<FRixeCrosshairStyle> Profiles;

	UPROPERTY()
	bool bEnabled = true;
};

/** Full-screen, non-interactive overlay that paints the crosshair at the screen centre. */
UCLASS()
class FPS_API URixeCrosshairWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Draws Style centred in Geometry. Spread adds to the cross gap / circle radius. Shared with a future live preview. */
	static int32 PaintCrosshair(const FRixeCrosshairStyle& Style, float Spread, float AlphaScale, const FGeometry& Geometry,
		FSlateWindowElementList& OutDrawElements, int32 LayerId);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	float CurrentSpread = 0.f;
	float CurrentAlpha = 1.f;
};

/** Owns the local player's crosshair: saved settings, profiles, presets, the overlay widget and the /xhair chat command. */
UCLASS()
class FPS_API URixeCrosshairSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

	UFUNCTION(BlueprintPure, Category = "RIXE|Crosshair")
	const FRixeCrosshairStyle& GetStyle() const { return Style; }

	/** Applies (clamped) and saves. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|Crosshair")
	void SetStyle(const FRixeCrosshairStyle& NewStyle);

	UFUNCTION(BlueprintPure, Category = "RIXE|Crosshair")
	bool IsCrosshairEnabled() const { return bEnabled; }

	UFUNCTION(BlueprintCallable, Category = "RIXE|Crosshair")
	void SetCrosshairEnabled(bool bInEnabled);

	/** Presets: classique, point, rond, precis. Returns false for an unknown name. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|Crosshair")
	bool ApplyPreset(const FString& Name);

	UFUNCTION(BlueprintCallable, Category = "RIXE|Crosshair")
	void ResetToDefault();

	/** Reads the save slot again (defaults when it is missing). Used after a full local data reset. */
	void ReloadSettings() { LoadSettings(); }

	/** Slot 1 to 3. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|Crosshair")
	bool SaveProfile(int32 Slot);

	UFUNCTION(BlueprintCallable, Category = "RIXE|Crosshair")
	bool LoadProfile(int32 Slot);

	/** Applies (clamped) without saving, for a slider being dragged. SaveStyle writes it. */
	void PreviewStyle(const FRixeCrosshairStyle& NewStyle) { Style = Sanitize(NewStyle); }
	void SaveStyle() const { SaveSettings(); }
	/** True when the last save could not be written: the settings screen says so. */
	bool IsSaveFailed() const { return bSaveFailed; }

	/** The crosshair screen with its live preview. ClosePanel saves. */
	void OpenPanel();
	void ClosePanel();

	/** Handles "/xhair ..." typed in the chat box (local only, never sent). */
	bool HandleChatCommand(const FString& Line, FString& OutNote);

	static FRixeCrosshairStyle Sanitize(const FRixeCrosshairStyle& In);
	static constexpr int32 NumProfiles = 3;

private:
	void LoadSettings();
	void SaveSettings() const;
	void EnsureWidget(APlayerController* PC);
	FString Describe() const;
	static bool ParseColor(const FString& Text, FLinearColor& Out);
	static bool ParseOnOff(const FString& Text, bool& Out);

	mutable bool bSaveFailed = false;

	UPROPERTY()
	FRixeCrosshairStyle Style;

	UPROPERTY()
	TArray<FRixeCrosshairStyle> Profiles;

	bool bEnabled = true;

	UPROPERTY()
	TObjectPtr<URixeCrosshairWidget> Widget;

	TSharedPtr<class SRixeCrosshairPanel> Panel;
};
