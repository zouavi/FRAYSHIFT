// Radar, team markers and contextual pings of the player's own HUD (sections 26, 45, 46.1 and 88).
// The radar shows a map of the place around the player, their living team and the team's pings. It never shows an enemy.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/SaveGame.h"
#include "InputCoreTypes.h"
#include "Styling/SlateBrush.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "RixePing.h"
#include "RixeRadar.generated.h"

class SRixeRadarPanel;
class URixeRadarSubsystem;
class UTexture2D;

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

	/** Local 20 m sector, independent of heading and zoom. */
	FPS_API FString Sector(const FVector2D& Position);

	/** Place on the radar (X right, Y down, 1 = the edge) of something Offset centimetres away from a player facing Yaw. */
	FPS_API FVector2D ToRadar(const FVector2D& Offset, double Yaw, double Range);

	/** The opposite of ToRadar: how far, in centimetres, the place under this point of the radar is. */
	FPS_API FVector2D FromRadar(const FVector2D& Point, double Yaw, double Range);

	/** Keeps a point inside the edge; true when it had to be moved. */
	FPS_API bool ClampToEdge(FVector2D& Point, double Edge);

	/**
	 * Place of a marker on a screen of this size. View is the place seen from the camera (X forward, Y right, Z up).
	 * Cot holds the first two diagonal values of the projection matrix. OutAngle is the direction of its arrow (0 = up, clockwise,
	 * radians) when it had to stay at the edge: the function is then true.
	 */
	FPS_API bool ToScreen(const FVector& View, const FVector2D& Cot, const FVector2D& Screen, double Margin, FVector2D& OutPoint, double& OutAngle);
}

enum class ERixeMapCell : uint8
{
	Unknown,
	/** No ground within reach. */
	Void,
	Floor,
	/** Something at chest height. */
	Wall
};

/**
 * The map around the player, found from the collision a few cells at a time: walls at chest height, floors with their height.
 * The picture goes round like the table, so walking replaces only the cells left behind.
 */
struct FPS_API FRixeMapGrid
{
	static constexpr int32 Side = 128;
	static constexpr double Cell = 50.0;
	static constexpr int32 PerFrame = 64;
	/** Cells whose age is checked in one frame. */
	static constexpr int32 StepsPerFrame = 2048;

	struct FCell
	{
		int32 X = MAX_int32;
		int32 Y = MAX_int32;
		int32 Level = 0;
		/** Of the floor, in centimetres. */
		int32 Height = 0;
		ERixeMapCell Kind = ERixeMapCell::Unknown;
	};

	/** The cell's own place in the table and in the picture. */
	static int32 Index(int32 X, int32 Y) { return (X & (Side - 1)) + (Y & (Side - 1)) * Side; }

	/** Colour of a cell. Above: the floor's height over the player's own floor. bEdge: the outline of a wall or the top of a ledge. */
	static FColor Colour(ERixeMapCell Kind, int32 Above, bool bEdge, bool bContrast);

	/** Finds the missing cells within Range of Feet. Returns how many were looked at. */
	int32 Update(const UWorld& World, const FVector& Feet, bool bGrounded, double Range, bool bInContrast);

	/** Writes one cell and draws it again with its four neighbours. */
	void Set(int32 X, int32 Y, ERixeMapCell Kind, int32 Height);
	void Reset();

	/** Side x Side colours, in the order of Index. */
	const TArray<FColor>& Picture() const { return Pixels; }

	/** The picture is not the one last sent to the graphics card. */
	bool bChanged = false;

private:
	const FCell* Find(int32 X, int32 Y) const;
	void Draw(int32 X, int32 Y);

	TArray<FCell> Cells;
	TArray<FColor> Pixels;
	FIntPoint Last = FIntPoint::ZeroValue;
	int32 LastReach = 0;
	int32 Cursor = 0;
	/** Consecutive positions checked for the current centre, range and floor. */
	int32 CheckedPositions = 0;
	int32 Level = 0;
	double LevelZ = 0.0;
	bool bContrast = false;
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
		/** Where they look on the radar, 0 = up, clockwise, in radians. */
		double Facing = 0.0;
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

	/** Sends the changed map to its texture, at most ten times a second. */
	void SendMap(double Now);

	FRixeMapGrid Grid;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Map;
	UPROPERTY(Transient)
	FSlateBrush MapBrush;
	double MapTime = -10.0;
	/** Half of the horizontal field of view, in radians. */
	double HalfView = 0.8;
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
	void ReloadPrefs();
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
