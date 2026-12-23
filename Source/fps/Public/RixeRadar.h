// Radar, team markers and contextual pings of the player's own HUD (sections 26, 45, 46.1 and 88).
// The radar shows the walls around the player, their living team and the team's pings. It never shows an enemy.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/SaveGame.h"
#include "InputCoreTypes.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "RixePing.h"
#include "RixeRadar.generated.h"

class SRixeRadarPanel;
class URixeRadarSubsystem;

/** This player's choices, kept on this computer only. */
UCLASS()
class FPS_API URixeRadarPrefs : public USaveGame
{
	GENERATED_BODY()

public:
	static const TCHAR* const SlotName;

	static constexpr float MinSize = 140.f;
	static constexpr float MaxSize = 280.f;
	static constexpr float MinOpacity = 0.3f;
	static constexpr float MinMarker = 0.8f;
	static constexpr float MaxMarker = 1.6f;

	UPROPERTY() bool bRadar = true;
	UPROPERTY() bool bRight = false;
	/** 30 m around the player instead of 20 m. */
	UPROPERTY() bool bWide = false;
	UPROPERTY() float Size = 190.f;
	UPROPERTY() float Opacity = 0.75f;
	UPROPERTY() bool bPings = true;
	UPROPERTY() bool bPingSound = true;
	UPROPERTY() float MarkerSize = 1.f;
	/** White shapes on a dark plate instead of the team colours. */
	UPROPERTY() bool bContrast = false;
	UPROPERTY() FName PingKey;

	URixeRadarPrefs();

	/** A damaged or older file gives usable values. */
	void Sanitize();
};

namespace RixeRadar
{
	/** The keyboard or mouse key of the pings on this computer. */
	FPS_API FKey PingKey();

	/** The keys a player can choose, in the order of the settings. */
	FPS_API TConstArrayView<FKey> PingKeys();

	/** Place on the radar (X right, Y down, 1 = the edge) of something Offset centimetres away from a player facing Yaw. */
	FPS_API FVector2D ToRadar(const FVector2D& Offset, double Yaw, double Range);

	/** Keeps a point inside the edge; true when it had to be moved. */
	FPS_API bool ClampToEdge(FVector2D& Point, double Edge);

	/**
	 * Place of a marker on a screen of this size. View is the place seen from the camera (X forward, Y right, Z up).
	 * Cot holds the first two diagonal values of the projection matrix. OutAngle is the direction of its arrow (0 = up, clockwise,
	 * radians) when it had to stay at the edge: the function is then true.
	 */
	FPS_API bool ToScreen(const FVector& View, const FVector2D& Cot, const FVector2D& Screen, double Margin, FVector2D& OutPoint, double& OutAngle);
}

/** The walls around the player at chest height, one square metre at a time, found a few at a time. */
struct FPS_API FRixeWallGrid
{
	static constexpr int32 Side = 64;
	static constexpr double Cell = 100.0;
	static constexpr int32 PerFrame = 64;

	struct FCell
	{
		int32 X = MAX_int32;
		int32 Y = MAX_int32;
		int32 Level = 0;
		bool bWall = false;
	};

	/** The cell's own place in the table; it goes round, so walking replaces only the cells left behind. */
	static int32 Index(int32 X, int32 Y) { return (X & (Side - 1)) + (Y & (Side - 1)) * Side; }

	/** Finds the state of the missing cells within Range of Feet. Returns how many were looked at. */
	int32 Update(const UWorld& World, const FVector& Feet, bool bGrounded, double Range);
	bool IsWall(int32 X, int32 Y) const;

private:
	TArray<FCell> Cells;
	int32 Cursor = 0;
	int32 Level = 0;
	double LevelZ = 0.0;
};

/** One widget paints everything; it never takes the mouse or the keyboard. */
UCLASS()
class FPS_API URixeRadarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Seconds the ping key is held before the wheel opens. */
	static constexpr double HoldSeconds = 0.2;

	void AddPing(const FRixePing& Ping);
	int32 NumPings() const { return Pings.Num(); }

	/** What the player sees now, for the tests. */
	bool IsRadarShown() const { return bRadarShown; }
	bool IsWheelOpen() const { return bWheel; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	struct FShown
	{
		FRixePing Ping;
		double Start = 0.0;
	};

	struct FAlly
	{
		FVector2D Point = FVector2D::ZeroVector;
		bool bFar = false;
		/** -1 a floor below, 1 a floor above. */
		int32 Floor = 0;
	};

	const URixeRadarPrefs* Prefs() const;
	bool IsHidden(const FRixePing& Ping) const;
	void TickInput(APlayerController& PC, bool bCanPing);
	void SetWheel(APlayerController* PC, bool bOpen);
	void SendPing(const APlayerController& PC, ERixePing Kind);
	void PaintRadar(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const;
	void PaintMarkers(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const;
	void PaintWheel(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const;

	FRixeWallGrid Grid;
	TArray<FShown> Pings;
	TArray<FAlly> Allies;
	FVector Centre = FVector::ZeroVector;
	double Yaw = 0.0;
	int32 Team = -1;
	bool bRadarShown = false;

	/** The key or the pad button went down here, and neither a menu nor a death came since. */
	bool bPressed = false;
	bool bWheel = false;
	double PressTime = 0.0;
	FVector2D WheelAim = FVector2D::ZeroVector;
	/** The same limit as the server's, so that the player is told. */
	FRixePingRate Rate;
	double RefusedTime = -10.0;
	TWeakObjectPtr<APlayerController> LookHeld;
};

/** Puts the radar on the local player's screen and keeps their choices. */
UCLASS()
class FPS_API URixeRadarSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

	/** A ping of the player's own team, from the server. */
	void ReceivePing(const FRixePing& Ping);

	URixeRadarPrefs* GetPrefs();
	void SavePrefs();
	void ResetPrefs();
	bool HasSaveFailed() const { return bSaveFailed; }

	/** The next key that no other action uses. */
	void NextPingKey();

	void OpenPanel();
	void ClosePanel();
	bool IsPanelOpen() const { return Panel.IsValid(); }

	URixeRadarWidget* GetWidget() const { return Widget; }

private:
	bool IsKeyUsed(const FKey& Key) const;

	UPROPERTY(Transient)
	TObjectPtr<URixeRadarWidget> Widget;

	UPROPERTY(Transient)
	TObjectPtr<URixeRadarPrefs> Prefs;

	TSharedPtr<SRixeRadarPanel> Panel;
	bool bSaveFailed = false;
};
