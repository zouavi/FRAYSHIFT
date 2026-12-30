// Radar, team markers and contextual pings of the player's own HUD (sections 26, 45, 46.1 and 88).
#include "RixeRadar.h"
#include "RixeSaveFile.h"
#include "RixeAudio.h"
#include "RixeMatchClock.h"
#include "RixePlayerState.h"
#include "RixePresentation.h"
#include "RixeRadarPanel.h"
#include "RixeSafetySubsystem.h"
#include "RixeTeamColours.h"
#include "Brushes/SlateColorBrush.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Rendering/DrawElements.h"
#include "SceneView.h"
#include "Styling/CoreStyle.h"
#include "UserSettings/EnhancedInputUserSettings.h"

#define LOCTEXT_NAMESPACE "RixeRadar"

DEFINE_LOG_CATEGORY_STATIC(LogRixeRadar, Log, All);

const TCHAR* const URixeRadarPrefs::SlotName = TEXT("RixeRadar");

namespace RixeRadar
{
	static constexpr double NearRange = 2000.0;
	static constexpr double WideRange = 3000.0;
	static constexpr double RefusedSeconds = 1.5;

	/** Pointer travel of the wheel, in the units of the look input. */
	static constexpr double WheelDead = 2.0;
	static constexpr double WheelMax = 8.0;

	/** Made at the first call: in a package the engine's keys may not exist yet while static values are built. */
	static FKey& CurrentKey()
	{
		static FKey Key = EKeys::MiddleMouseButton;
		return Key;
	}

	FKey PingKey()
	{
		return CurrentKey();
	}

	TConstArrayView<FKey> PingKeys()
	{
		static const FKey Keys[] = { EKeys::MiddleMouseButton, EKeys::G, EKeys::T, EKeys::X, EKeys::B, EKeys::F,
			EKeys::ThumbMouseButton, EKeys::ThumbMouseButton2 };
		return Keys;
	}

	static constexpr double SectorSize = 2000.0;

	FString Sector(const FVector2D& Position)
	{
		// X points north. Centre the origin in M13 so the spawn area's centre is not a boundary.
		const int32 Column = FMath::FloorToInt32(Position.Y / SectorSize + 0.5) + 12;
		const int32 Row = 13 - FMath::FloorToInt32(Position.X / SectorSize + 0.5);
		return Column >= 0 && Column < 26 && Row > 0 && Row <= 26
			? FString::Printf(TEXT("%c%d"), 'A' + Column, Row) : FString();
	}

	FVector2D ToRadar(const FVector2D& Offset, double Yaw, double Range)
	{
		double Sin, Cos;
		FMath::SinCos(&Sin, &Cos, FMath::DegreesToRadians(Yaw));
		const double Forward = Offset.X * Cos + Offset.Y * Sin;
		const double Right = Offset.Y * Cos - Offset.X * Sin;
		return FVector2D(Right, -Forward) / FMath::Max(Range, 1.0);
	}

	FVector2D FromRadar(const FVector2D& Point, double Yaw, double Range)
	{
		double Sin, Cos;
		FMath::SinCos(&Sin, &Cos, FMath::DegreesToRadians(Yaw));
		const double Forward = -Point.Y * Range;
		const double Right = Point.X * Range;
		return FVector2D(Forward * Cos - Right * Sin, Forward * Sin + Right * Cos);
	}

	bool ClampToEdge(FVector2D& Point, double Edge)
	{
		const double Length = Point.Size();
		if (Length <= Edge)
		{
			return false;
		}
		Point *= Edge / Length;
		return true;
	}

	bool ToScreen(const FVector& View, const FVector2D& Cot, const FVector2D& Screen, double Margin, FVector2D& OutPoint, double& OutAngle)
	{
		const FVector2D Half = Screen * 0.5;
		const FVector2D Inside(FMath::Max(Half.X - Margin, 1.0), FMath::Max(Half.Y - Margin, 1.0));
		OutAngle = 0.0;
		FVector2D Way(View.Y, -View.Z);
		if (View.X > 1.0)
		{
			Way = FVector2D(View.Y / View.X * Cot.X * Half.X, -View.Z / View.X * Cot.Y * Half.Y);
			if (FMath::Abs(Way.X) <= Inside.X && FMath::Abs(Way.Y) <= Inside.Y)
			{
				OutPoint = Half + Way;
				return false;
			}
		}
		if (Way.IsNearlyZero())
		{
			Way = FVector2D(0.0, 1.0);	// exactly behind
		}
		const double Scale = FMath::Min(Inside.X / FMath::Max(FMath::Abs(Way.X), UE_DOUBLE_SMALL_NUMBER),
			Inside.Y / FMath::Max(FMath::Abs(Way.Y), UE_DOUBLE_SMALL_NUMBER));
		OutPoint = Half + Way * Scale;
		OutAngle = FMath::Atan2(Way.X, -Way.Y);
		return true;
	}
}

URixeRadarPrefs::URixeRadarPrefs()
	: PingKey(EKeys::MiddleMouseButton.GetFName())
{
}

void URixeRadarPrefs::Sanitize()
{
	const auto Fix = [](float& Value, float Min, float Max, float Default)
	{
		Value = FMath::IsFinite(Value) ? FMath::Clamp(Value, Min, Max) : Default;
	};
	Fix(Size, MinSize, MaxSize, 190.f);
	Fix(Opacity, MinOpacity, 1.f, 0.75f);
	Fix(MarkerSize, MinMarker, MaxMarker, 1.f);
	if (!RixeRadar::PingKeys().Contains(FKey(PingKey)))
	{
		PingKey = EKeys::MiddleMouseButton.GetFName();
	}
}

FColor FRixeMapGrid::Colour(ERixeMapCell Kind, int32 Above, bool bEdge, bool bContrast)
{
	switch (Kind)
	{
	case ERixeMapCell::Wall:
		if (bContrast)
		{
			return bEdge ? FColor::White : FColor(120, 120, 120);
		}
		return bEdge ? FColor(228, 245, 250) : FColor(105, 139, 158);
	case ERixeMapCell::Floor:
	{
		if (bContrast)
		{
			return bEdge ? FColor(150, 150, 150) : FColor(26, 26, 26);
		}
		if (bEdge)
		{
			return FColor(134, 152, 164);
		}
		// Darker below the player, lighter above: a pit and a platform are told apart from the ground.
		const float Shade = FMath::Clamp(1.f + Above / 400.f, 0.5f, 1.5f);
		return FColor(FMath::RoundToInt32(48 * Shade), FMath::RoundToInt32(60 * Shade), FMath::RoundToInt32(70 * Shade));
	}
	default:
		return FColor(0, 0, 0, 0);
	}
}

void FRixeMapGrid::Reset()
{
	CheckedPositions = 0;
	Cells.Init(FCell(), Side * Side);
	Pixels.Init(FColor(0, 0, 0, 0), Side * Side);
	bChanged = true;
}

const FRixeMapGrid::FCell* FRixeMapGrid::Find(int32 X, int32 Y) const
{
	const FCell& Found = Cells[Index(X, Y)];
	return Found.X == X && Found.Y == Y ? &Found : nullptr;
}

void FRixeMapGrid::Draw(int32 X, int32 Y)
{
	const FCell* Mine = Find(X, Y);
	if (!Mine)
	{
		return;
	}
	bool bEdge = false;
	for (const FIntPoint& Way : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
	{
		const FCell* Next = Find(X + Way.X, Y + Way.Y);
		if (!Next || Next->Kind == ERixeMapCell::Unknown)
		{
			continue;	// not known yet: drawn again when it is
		}
		if (Mine->Kind == ERixeMapCell::Wall)
		{
			bEdge |= Next->Kind != ERixeMapCell::Wall;
		}
		else if (Mine->Kind == ERixeMapCell::Floor)
		{
			bEdge |= Next->Kind == ERixeMapCell::Void || (Next->Kind == ERixeMapCell::Floor && Mine->Height - Next->Height > 40);
		}
	}
	const FColor New = Colour(Mine->Kind, Mine->Height - FMath::RoundToInt32(LevelZ), bEdge, bContrast);
	FColor& Pixel = Pixels[Index(X, Y)];
	if (Pixel != New)
	{
		Pixel = New;
		bChanged = true;
	}
}

void FRixeMapGrid::Set(int32 X, int32 Y, ERixeMapCell Kind, int32 Height)
{
	if (Cells.IsEmpty())
	{
		Reset();
	}
	Cells[Index(X, Y)] = { X, Y, Level, Height, Kind };
	Draw(X, Y);
	Draw(X + 1, Y);
	Draw(X - 1, Y);
	Draw(X, Y + 1);
	Draw(X, Y - 1);
}

int32 FRixeMapGrid::Update(const UWorld& World, const FVector& Feet, bool bGrounded, double Range, bool bInContrast)
{
	const int32 MeX = FMath::FloorToInt32(Feet.X / Cell);
	const int32 MeY = FMath::FloorToInt32(Feet.Y / Cell);
	// Three cells more than what is shown, so that the edge is ready before the player comes near it.
	const int32 Reach = FMath::Min(FMath::CeilToInt32(Range / Cell) + 3, Side / 2 - 1);
	// A new life somewhere else, or another range: the places kept in the table are not those around the player any more.
	if (Cells.IsEmpty() || Reach != LastReach || FMath::Abs(MeX - Last.X) > Side / 4 || FMath::Abs(MeY - Last.Y) > Side / 4)
	{
		Reset();
		LevelZ = Feet.Z;
		LastReach = Reach;
	}
	if (Last != FIntPoint(MeX, MeY))
	{
		CheckedPositions = 0;
	}
	Last = FIntPoint(MeX, MeY);
	// A new floor: the old picture stays until each cell is looked at again. Not during a jump.
	if (bGrounded && FMath::Abs(Feet.Z - LevelZ) > 100.0)
	{
		LevelZ = Feet.Z;
		++Level;
		CheckedPositions = 0;
	}
	if (bContrast != bInContrast)
	{
		bContrast = bInContrast;
		for (int32 i = 0; i < Side * Side; ++i)
		{
			if (Cells[i].Kind != ERixeMapCell::Unknown)
			{
				Draw(Cells[i].X, Cells[i].Y);
			}
		}
	}

	const int32 Width = 2 * Reach + 1;
	const int32 Area = Width * Width;
	const int32 Steps = FMath::Min(Area, StepsPerFrame);
	// The square fits in the ring without aliasing. Once visited, every in-range cell
	// would hit the cache. Advance exactly as before so moving resumes in the same order.
	if (CheckedPositions >= Area)
	{
		Cursor = (Cursor + Steps) % Area;
		return 0;
	}

	FCollisionResponseContainer Only(ECR_Ignore);
	Only.SetResponse(ECC_WorldStatic, ECR_Block);
	const FCollisionResponseParams Response(Only);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RixeRadarMap), false);
	// Chest height: low obstacles and the ground stay out, walls and high cover are in.
	const FCollisionShape Box = FCollisionShape::MakeBox(FVector(Cell * 0.45, Cell * 0.45, 30.0));

	int32 Looked = 0;
	for (int32 Step = 0; Step < Steps && Looked < PerFrame; ++Step)
	{
		++CheckedPositions;
		Cursor = (Cursor + 1) % Area;
		const int32 DX = Cursor % Width - Reach;
		const int32 DY = Cursor / Width - Reach;
		if (DX * DX + DY * DY > (Reach + 1) * (Reach + 1))
		{
			continue;
		}
		const int32 X = MeX + DX;
		const int32 Y = MeY + DY;
		const FCell& Found = Cells[Index(X, Y)];
		if (Found.X == X && Found.Y == Y && Found.Level == Level)
		{
			continue;
		}
		++Looked;
		const FVector Middle((X + 0.5) * Cell, (Y + 0.5) * Cell, LevelZ);
		if (World.OverlapBlockingTestByChannel(Middle + FVector(0.0, 0.0, 140.0), FQuat::Identity, ECC_WorldStatic, Box, Params, Response))
		{
			Set(X, Y, ERixeMapCell::Wall, 0);
			continue;
		}
		FHitResult Ground;
		const bool bGround = World.LineTraceSingleByChannel(Ground, Middle + FVector(0.0, 0.0, 110.0), Middle - FVector(0.0, 0.0, 400.0),
			ECC_WorldStatic, Params, Response);
		Set(X, Y, bGround ? ERixeMapCell::Floor : ERixeMapCell::Void, bGround ? FMath::RoundToInt32(Ground.ImpactPoint.Z) : 0);
	}
	return Looked;
}

namespace
{
	const FLinearColor RadarInk(0.004f, 0.01f, 0.02f);

	/** Triangles of one colour each, sent in one call. */
	struct FRadarMesh
	{
		const FSlateRenderTransform& Transform;
		TArray<FSlateVertex> Vertices;
		TArray<SlateIndex> Indices;

		explicit FRadarMesh(const FSlateRenderTransform& InTransform) : Transform(InTransform) {}

		/** A convex shape. */
		void Add(TConstArrayView<FVector2f> Points, const FLinearColor& Colour)
		{
			const int32 First = Vertices.Num();
			const FColor Packed = Colour.ToFColor(false);
			for (const FVector2f& Point : Points)
			{
				Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Point, FVector2f(0.5f, 0.5f), Packed));
			}
			for (int32 i = 2; i < Points.Num(); ++i)
			{
				Indices.Add(static_cast<SlateIndex>(First));
				Indices.Add(static_cast<SlateIndex>(First + i - 1));
				Indices.Add(static_cast<SlateIndex>(First + i));
			}
		}

		void AddDisc(const FVector2f& Centre, float Radius, const FLinearColor& Colour, int32 Sides)
		{
			TArray<FVector2f, TInlineAllocator<64>> Points;
			for (int32 i = 0; i < Sides; ++i)
			{
				float Sin, Cos;
				FMath::SinCos(&Sin, &Cos, UE_TWO_PI * i / Sides);
				Points.Add(Centre + FVector2f(Cos, Sin) * Radius);
			}
			Add(Points, Colour);
		}

		/** The mark of a player: an arrow with a notch, turned by Angle (0 = up, clockwise). */
		void AddArrow(const FVector2f& At, float Size, double Angle, const FLinearColor& Colour)
		{
			float Sin, Cos;
			FMath::SinCos(&Sin, &Cos, static_cast<float>(Angle));
			const auto P = [&](float X, float Y) { return At + FVector2f(X * Cos - Y * Sin, X * Sin + Y * Cos) * Size; };
			Add({ P(0.f, -1.1f), P(0.8f, 0.9f), P(0.f, 0.45f) }, Colour);
			Add({ P(0.f, -1.1f), P(0.f, 0.45f), P(-0.8f, 0.9f) }, Colour);
		}

		/** What the player sees: a light that goes out towards the edge. */
		void AddCone(const FVector2f& At, float Radius, double HalfAngle, const FLinearColor& Colour)
		{
			constexpr int32 Parts = 12;
			const int32 First = Vertices.Num();
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, At, FVector2f(0.5f, 0.5f), Colour.ToFColor(false)));
			const FColor Rim = FLinearColor(Colour.R, Colour.G, Colour.B, 0.f).ToFColor(false);
			for (int32 i = 0; i <= Parts; ++i)
			{
				float Sin, Cos;
				FMath::SinCos(&Sin, &Cos, static_cast<float>(HalfAngle * (2.0 * i / Parts - 1.0)));
				Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, At + FVector2f(Sin, -Cos) * Radius, FVector2f(0.5f, 0.5f), Rim));
				if (i > 0)
				{
					Indices.Append({ static_cast<SlateIndex>(First), static_cast<SlateIndex>(First + i), static_cast<SlateIndex>(First + i + 1) });
				}
			}
		}

		void Draw(FSlateWindowElementList& Out, int32 Layer) const
		{
			if (Indices.Num() > 0)
			{
				FSlateDrawElement::MakeCustomVerts(Out, Layer, FSlateResourceHandle(), Vertices, Indices, nullptr, 0, 0);
			}
		}
	};

	using FStroke = TArray<FVector2f>;

	/** One outline for each kind, so that the colour is never the only difference. */
	TArray<FStroke> PingShape(ERixePing Kind, const FVector2f& At, float Size)
	{
		const auto P = [&At, Size](float X, float Y) { return At + FVector2f(X, Y) * Size; };
		switch (Kind)
		{
		case ERixePing::Enemy:	// a cross in a square
			return { { P(-1, -1), P(1, -1), P(1, 1), P(-1, 1), P(-1, -1) }, { P(-0.5f, -0.5f), P(0.5f, 0.5f) }, { P(0.5f, -0.5f), P(-0.5f, 0.5f) } };
		case ERixePing::Danger:	// a warning triangle
			return { { P(0, -1), P(1.1f, 0.9f), P(-1.1f, 0.9f), P(0, -1) }, { P(0, -0.3f), P(0, 0.25f) }, { P(0, 0.5f), P(0, 0.65f) } };
		case ERixePing::Help:	// a plus
			return { { P(0, -1), P(0, 1) }, { P(-1, 0), P(1, 0) } };
		case ERixePing::Regroup:	// four arrows' corners towards the middle
			return { { P(-1, -0.35f), P(-0.35f, -0.35f), P(-0.35f, -1) }, { P(1, -0.35f), P(0.35f, -0.35f), P(0.35f, -1) },
				{ P(-1, 0.35f), P(-0.35f, 0.35f), P(-0.35f, 1) }, { P(1, 0.35f), P(0.35f, 0.35f), P(0.35f, 1) } };
		case ERixePing::Defend:	// a shield
			return { { P(-0.9f, -0.9f), P(0.9f, -0.9f), P(0.9f, 0.1f), P(0, 1.1f), P(-0.9f, 0.1f), P(-0.9f, -0.9f) } };
		case ERixePing::Reloading: // circular arrow
			return { { P(0.7f, -0.8f), P(-0.2f, -1), P(-1, -0.2f), P(-0.8f, 0.6f), P(0.1f, 1), P(0.9f, 0.4f) }, { P(0.4f, 0.3f), P(0.9f, 0.4f), P(1, 0.95f) } };
		case ERixePing::WellPlayed: // check
			return { { P(-1, 0), P(-0.2f, 0.8f), P(1, -1) } };
		case ERixePing::Thanks: // heart
			return { { P(0, -0.45f), P(-0.55f, -0.9f), P(-1, -0.45f), P(-0.8f, 0.2f), P(0, 1), P(0.8f, 0.2f), P(1, -0.45f), P(0.55f, -0.9f), P(0, -0.45f) } };
		default:	// a diamond
			return { { P(0, -1), P(1, 0), P(0, 1), P(-1, 0), P(0, -1) } };
		}
	}

	/** Every line has a dark edge: readable on a light and on a dark wall. */
	void DrawStroke(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer, const FStroke& Points, const FLinearColor& Colour, float Thickness)
	{
		const FLinearColor Dark(0.f, 0.f, 0.f, Colour.A);
		FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Dark, true, Thickness + 3.f);
		FSlateDrawElement::MakeLines(Out, Layer + 1, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Colour, true, Thickness);
	}

	void DrawPing(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer, ERixePing Kind, const FVector2f& At, float Size, const FLinearColor& Colour)
	{
		for (const FStroke& Stroke : PingShape(Kind, At, Size))
		{
			DrawStroke(Geometry, Out, Layer, Stroke, Colour, FMath::Max(Size * 0.22f, 1.5f));
		}
	}

	/** Centred text on a dark plate. Returns the height of the plate. */
	float DrawLabel(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer, const FString& Text, const FVector2f& TopCentre,
		int32 Size, const FLinearColor& Colour, const FLinearColor& Plate)
	{
		static const FSlateColorBrush White(FLinearColor::White);
		const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", Size);
		const FVector2f Extent(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font));
		const FVector2f Box = Extent + FVector2f(12.f, 4.f);
		const FVector2f Corner(TopCentre.X - Box.X * 0.5f, TopCentre.Y);
		FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Box, FSlateLayoutTransform(Corner)), &White, ESlateDrawEffect::None, Plate);
		FSlateDrawElement::MakeText(Out, Layer + 1, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Corner + FVector2f(6.f, 2.f))),
			Text, Font, ESlateDrawEffect::None, Colour);
		return Box.Y;
	}

	FLinearColor Faded(FLinearColor Colour, float Alpha)
	{
		Colour.A *= Alpha;
		return Colour;
	}

	FLinearColor PingColour(const UObject* World, ERixePing Kind, int32 Team, bool bContrast)
	{
		if (bContrast) return FLinearColor::White;
		if (Kind == ERixePing::Danger) return FLinearColor(1.f, 0.62f, 0.05f);
		const int32 Of = Kind == ERixePing::Enemy ? 1 - Team : Team;
		return RixeColours::MarkerColour(World, Of, Team);
	}
}

void URixeRadarWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	ForceVolatile(true);
}

void URixeRadarWidget::NativeDestruct()
{
	SetWheel(nullptr, false);
	Super::NativeDestruct();
}

const URixeRadarPrefs* URixeRadarWidget::Prefs() const
{
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	URixeRadarSubsystem* Radar = Player ? Player->GetSubsystem<URixeRadarSubsystem>() : nullptr;
	return Radar ? Radar->GetPrefs() : GetDefault<URixeRadarPrefs>();
}

bool URixeRadarWidget::IsHidden(const FRixePing& Ping) const
{
	const APlayerController* PC = GetOwningPlayer();
	if (!PC || !IsValid(Ping.Sender) || !Prefs()->bPings)
	{
		return true;
	}
	const URixeSafetySubsystem* Safety = GetGameInstance() ? GetGameInstance()->GetSubsystem<URixeSafetySubsystem>() : nullptr;
	return Ping.Sender != PC->PlayerState && Safety && Safety->IsPlayerStateBlocked(Ping.Sender);
}

void URixeRadarWidget::AddPing(const FRixePing& Ping)
{
	const UWorld* World = GetWorld();
	if (!World || IsHidden(Ping))
	{
		return;
	}
	// One marker for each player: the new one says what is true now.
	Pings.RemoveAll([&Ping](const FShown& Old) { return Old.Ping.Sender == Ping.Sender; });
	Pings.Add({ Ping, World->GetRealTimeSeconds() });
	UE_LOG(LogRixeRadar, Log, TEXT("Ping %d shown, %d on the screen."), static_cast<int32>(Ping.Kind), Pings.Num());

	URixeAudioSubsystem* Audio = GetGameInstance() ? GetGameInstance()->GetSubsystem<URixeAudioSubsystem>() : nullptr;
	if (Audio && Prefs()->bPingSound)
	{
		Audio->Preview(ERixeSound::ChatMessage, 0.6f);
	}
}

void URixeRadarWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	APlayerController* PC = GetOwningPlayer();
	const UWorld* World = GetWorld();
	if (!PC || !World)
	{
		return;
	}
	const APawn* Pawn = PC->GetPawn();
	const ARixeGameState* GS = World->GetGameState<ARixeGameState>();
	const bool bAlive = RixePings::IsAlive(Pawn);
	const bool bTeams = RixePings::InTeamMatch(World);
	Team = RixePings::TeamOf(Pawn) >= 0 || !PC->GetPlayerState<ARixePlayerState>() ? RixePings::TeamOf(Pawn) : PC->GetPlayerState<ARixePlayerState>()->RixeTeam;

	const double Now = World->GetRealTimeSeconds();
	Pings.RemoveAll([Now, bTeams](const FShown& Shown) { return !bTeams || !IsValid(Shown.Ping.Sender) || Now - Shown.Start >= RixePings::Life(Shown.Ping.Kind); });
	TickInput(*PC, bAlive && bTeams && RixePings::TeamOf(Pawn) >= 0 && !PC->bShowMouseCursor);

	bRadarShown = Prefs()->bRadar && bAlive && GS && GS->GetWinningTeam() == 0 && RixePings::TeamOf(Pawn) >= 0;
	Allies.Reset();
	if (!bRadarShown)
	{
		return;
	}
	const double Range = Prefs()->bWide ? RixeRadar::WideRange : RixeRadar::NearRange;
	Centre = Pawn->GetActorLocation();
	Yaw = PC->GetControlRotation().Yaw;
	const UPawnMovementComponent* Movement = Pawn->GetMovementComponent();
	const FVector Feet = Centre - FVector(0.0, 0.0, Pawn->GetSimpleCollisionHalfHeight());
	Grid.Update(*World, Feet, !Movement || !Movement->IsFalling(), Range, Prefs()->bContrast);
	SendMap(Now);
	HalfView = PC->PlayerCameraManager ? FMath::DegreesToRadians(FMath::Clamp(PC->PlayerCameraManager->GetFOVAngle(), 20.f, 140.f) * 0.5) : 0.8;

	for (TActorIterator<APawn> It(World); bTeams && It; ++It)
	{
		if (*It == Pawn || RixePings::TeamOf(*It) != Team || !RixePings::IsAlive(*It))
		{
			continue;
		}
		const FVector Offset = It->GetActorLocation() - Centre;
		FAlly& Ally = Allies.AddDefaulted_GetRef();
		Ally.Point = RixeRadar::ToRadar(FVector2D(Offset), Yaw, Range);
		Ally.bFar = RixeRadar::ClampToEdge(Ally.Point, 0.93);
		Ally.Facing = FMath::DegreesToRadians(It->GetActorRotation().Yaw - Yaw);
		Ally.Floor = Offset.Z > 200.0 ? 1 : (Offset.Z < -200.0 ? -1 : 0);
	}
}

void URixeRadarWidget::SendMap(double Now)
{
	if (!Grid.bChanged || Now - MapTime < 0.1 || !FApp::CanEverRender())
	{
		return;
	}
	constexpr int32 Side = FRixeMapGrid::Side;
	if (!Map)
	{
		// A new HUD can start while the renderer still owns the previous round’s texture.
		Map = UTexture2D::CreateTransient(Side, Side, PF_B8G8R8A8);
		if (!Map)
		{
			return;
		}
		Map->SRGB = true;
		Map->Filter = TF_Bilinear;
		Map->AddressX = TA_Wrap;
		Map->AddressY = TA_Wrap;
		Map->NeverStream = true;
		Map->UpdateResource();
		MapBrush.SetResourceObject(Map);
		MapBrush.ImageSize = FVector2f(Side, Side);
	}
	MapTime = Now;
	Grid.bChanged = false;
	// The render thread reads this copy later and gives it back.
	const TArray<FColor>& Picture = Grid.Picture();
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Side, Side);
	uint8* Copy = static_cast<uint8*>(FMemory::Malloc(Picture.NumBytes()));
	FMemory::Memcpy(Copy, Picture.GetData(), Picture.NumBytes());
	Map->UpdateTextureRegions(0, 1, Region, Side * sizeof(FColor), sizeof(FColor), Copy, [](uint8* Data, const FUpdateTextureRegion2D* Regions)
	{
		FMemory::Free(Data);
		delete Regions;
	});
}

void URixeRadarWidget::SetWheel(APlayerController* PC, bool bOpen)
{
	if (bOpen == bWheel)
	{
		return;
	}
	bWheel = bOpen;
	WheelAim = FVector2D::ZeroVector;
	// The view stays still while the mouse chooses; exactly one call to undo for each one made.
	if (bOpen)
	{
		LookHeld = PC;
		PC->SetIgnoreLookInput(true);
	}
	else if (LookHeld.IsValid())
	{
		LookHeld->SetIgnoreLookInput(false);
		LookHeld.Reset();
	}
}

void URixeRadarWidget::TickInput(APlayerController& PC, bool bCanPing)
{
	const FKey Key = RixeRadar::PingKey();
	const FKey Pad = EKeys::Gamepad_DPad_Up;
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (!bCanPing)
	{
		// A menu or a death: nothing is sent, even when the key comes up later.
		bPressed = false;
		SetWheel(&PC, false);
		return;
	}
	if (PC.WasInputKeyJustPressed(Key) || PC.WasInputKeyJustPressed(Pad))
	{
		bPressed = true;
		PressTime = Now;
	}
	if (!bPressed)
	{
		return;
	}
	if (bWheel)
	{
		float X = 0.f, Y = 0.f;
		PC.GetInputMouseDelta(X, Y);
		WheelAim += FVector2D(X, -Y);
		RixeRadar::ClampToEdge(WheelAim, RixeRadar::WheelMax);
		const FVector2D Stick(PC.GetInputAnalogKeyState(EKeys::Gamepad_RightX), -PC.GetInputAnalogKeyState(EKeys::Gamepad_RightY));
		if (Stick.Size() > 0.5)
		{
			WheelAim = Stick.GetSafeNormal() * RixeRadar::WheelMax;
		}
	}
	if (PC.IsInputKeyDown(Key) || PC.IsInputKeyDown(Pad))
	{
		if (!bWheel && Now - PressTime >= HoldSeconds)
		{
			SetWheel(&PC, true);
		}
		return;
	}
	const bool bChosen = bWheel;
	const int32 Sector = RixePings::Sector(WheelAim, RixePings::Wheel().Num(), RixeRadar::WheelDead);
	bPressed = false;
	SetWheel(&PC, false);
	if (!bChosen)
	{
		SendPing(PC, ERixePing::Auto);
	}
	else if (Sector >= 0)
	{
		SendPing(PC, RixePings::Wheel()[Sector]);
	}
}

void URixeRadarWidget::SendPing(const APlayerController& PC, ERixePing Kind)
{
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (!Rate.Allow(Now))
	{
		RefusedTime = Now;
		return;
	}
	if (ARixePlayerState* State = PC.GetPlayerState<ARixePlayerState>())
	{
		State->ServerRixePing(Kind);
	}
}

int32 URixeRadarWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!FSlateApplication::IsInitialized() || !GetWorld())
	{
		return LayerId;
	}
	if (Pings.Num() > 0)
	{
		PaintMarkers(AllottedGeometry, OutDrawElements, LayerId + 1);
	}
	if (bRadarShown)
	{
		PaintRadar(AllottedGeometry, OutDrawElements, LayerId + 5);
	}
	if (bWheel || GetWorld()->GetRealTimeSeconds() - RefusedTime < RixeRadar::RefusedSeconds)
	{
		PaintWheel(AllottedGeometry, OutDrawElements, LayerId + 14);
	}
	return LayerId + 18;
}

void URixeRadarWidget::PaintRadar(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const
{
	const URixeRadarPrefs& P = *Prefs();
	const double Range = P.bWide ? RixeRadar::WideRange : RixeRadar::NearRange;
	const float R = P.Size * 0.5f;
	const FVector2f Middle(P.bRight ? Geometry.GetLocalSize().X - 24.f - R : 24.f + R, 24.f + R);
	const auto At = [&Middle, R](const FVector2D& Point) { return Middle + FVector2f(Point) * R; };

	FRadarMesh Mesh(Geometry.GetAccumulatedRenderTransform());
	Mesh.AddDisc(Middle, R, Faded(RadarInk, P.bContrast ? 0.95f : 0.8f * P.Opacity), 64);

	Mesh.Draw(Out, Layer);

	// The map: one disc cut out of the picture, which goes round and turns with the player.
	if (Map)
	{
		constexpr double Whole = FRixeMapGrid::Side * FRixeMapGrid::Cell;
		const FVector2D Start(FMath::Frac(Centre.X / Whole), FMath::Frac(Centre.Y / Whole));
		const FColor Tint = FLinearColor(1.f, 1.f, 1.f, P.bContrast ? 1.f : P.Opacity).ToFColor(false);
		const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
		TArray<FSlateVertex> Vertices;
		TArray<SlateIndex> Indices;
		const auto Add = [&](const FVector2D& Point)
		{
			const FVector2D Place = Start + RixeRadar::FromRadar(Point, Yaw, Range) / Whole;
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, At(Point), FVector2f(Place), Tint));
		};
		Add(FVector2D::ZeroVector);
		for (int32 i = 0; i <= 64; ++i)
		{
			double Sin, Cos;
			FMath::SinCos(&Sin, &Cos, UE_DOUBLE_TWO_PI * i / 64);
			Add(FVector2D(Cos, Sin));
			if (i > 0)
			{
				Indices.Append({ SlateIndex(0), static_cast<SlateIndex>(i), static_cast<SlateIndex>(i + 1) });
			}
		}
		FSlateDrawElement::MakeCustomVerts(Out, Layer + 1, FSlateApplication::Get().GetRenderer()->GetResourceHandle(MapBrush), Vertices, Indices,
			nullptr, 0, 0, ESlateDrawEffect::None, ESlateBatchDrawFlag::TileU | ESlateBatchDrawFlag::TileV);
	}
	// Clip world-aligned sector boundaries to the disc, behind the cone and all markers.
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		const double Mid = Axis == 0 ? Centre.X : Centre.Y;
		const double Cell = RixeRadar::SectorSize;
		const double First = (FMath::CeilToDouble((Mid - Range) / Cell - 0.5) + 0.5) * Cell;
		for (double D = First - Mid; D < Range; D += Cell)
		{
			const double Span = FMath::Sqrt(FMath::Max(0., Range * Range - D * D));
			const auto End = [&](double T)
			{
				return At(RixeRadar::ToRadar(Axis == 0 ? FVector2D(D, T) : FVector2D(T, D), Yaw, Range));
			};
			FSlateDrawElement::MakeLines(Out, Layer + 2, Geometry.ToPaintGeometry(), { End(-Span), End(Span) },
				ESlateDrawEffect::None, Faded(FLinearColor::White, P.bContrast ? 0.35f : 0.22f * P.Opacity), true, 1.f);
		}
	}
	FRadarMesh View(Geometry.GetAccumulatedRenderTransform());
	View.AddCone(Middle, R, FMath::Min(HalfView, 1.2), FLinearColor(1.f, 1.f, 1.f, 0.48f));
	View.Draw(Out, Layer + 2);

	FStroke Ring;
	for (int32 i = 0; i <= 64; ++i)
	{
		float Sin, Cos;
		FMath::SinCos(&Sin, &Cos, UE_TWO_PI * i / 64);
		Ring.Add(Middle + FVector2f(Cos, Sin) * R);
	}
	DrawStroke(Geometry, Out, Layer + 2, Ring, P.bContrast ? FLinearColor::White : Faded(RixePresentation::Signal, P.Opacity), 1.5f);

	// North, so that players can tell each other a direction.
	const FVector2D North = RixeRadar::ToRadar(FVector2D(1.0, 0.0), Yaw, 1.0);
	DrawLabel(Geometry, Out, Layer + 4, TEXT("N"), At(North) - FVector2f(0.f, 11.f), 12, FLinearColor::White, RadarInk);
	const FString Sector = RixeRadar::Sector(FVector2D(Centre));
	if (!Sector.IsEmpty())
	{
		DrawLabel(Geometry, Out, Layer + 4, Sector, Middle + FVector2f(0.f, R + 14.f), 12,
			P.bContrast ? FLinearColor::White : RixePresentation::Signal, RadarInk);
	}

	FRadarMesh Marks(Geometry.GetAccumulatedRenderTransform());
	const FLinearColor Mine = PingColour(this, ERixePing::Here, Team, P.bContrast);
	for (const FAlly& Ally : Allies)
	{
		const FVector2f Point = At(Ally.Point);
		if (Ally.bFar)
		{
			Marks.AddDisc(Point, 4.5f, FLinearColor::Black, 12);
			Marks.AddDisc(Point, 3.f, Mine, 12);
		}
		else
		{
			Marks.AddArrow(Point, 9.f, Ally.Facing, FLinearColor::Black);
			Marks.AddArrow(Point, 6.5f, Ally.Facing, Mine);
		}
		if (Ally.Floor != 0)
		{
			// A small triangle over or under the mark: a floor up or down.
			const float Way = Ally.Floor > 0 ? -1.f : 1.f;
			Marks.Add({ Point + FVector2f(0.f, Way * 14.f), Point + FVector2f(4.f, Way * 8.f), Point + FVector2f(-4.f, Way * 8.f) }, FLinearColor::White);
		}
	}
	Marks.AddArrow(Middle, 11.f, 0.0, FLinearColor::Black);
	Marks.AddArrow(Middle, 8.f, 0.0, FLinearColor::White);
	Marks.Draw(Out, Layer + 5);

	const double Now = GetWorld()->GetRealTimeSeconds();
	for (const FShown& Shown : Pings)
	{
		if (IsHidden(Shown.Ping))
		{
			continue;
		}
		FVector2D Point = RixeRadar::ToRadar(FVector2D(Shown.Ping.Location - Centre), Yaw, Range);
		RixeRadar::ClampToEdge(Point, 0.9);
		DrawPing(Geometry, Out, Layer + 6, Shown.Ping.Kind, At(Point), 6.f,
			Faded(PingColour(this, Shown.Ping.Kind, Team, P.bContrast), RixePings::Opacity(Shown.Ping.Kind, Now - Shown.Start)));
	}
}

void URixeRadarWidget::PaintMarkers(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const
{
	const APlayerController* PC = GetOwningPlayer();
	const ULocalPlayer* Player = PC ? PC->GetLocalPlayer() : nullptr;
	FSceneViewProjectionData Projection;
	if (!Player || !Player->ViewportClient || !Player->GetProjectionData(Player->ViewportClient->Viewport, Projection))
	{
		return;
	}
	const URixeRadarPrefs& P = *Prefs();
	const FVector2D Screen(Geometry.GetLocalSize());
	const FVector2D Cot(Projection.ProjectionMatrix.M[0][0], Projection.ProjectionMatrix.M[1][1]);
	FVector Eye;
	FRotator Look;
	PC->GetPlayerViewPoint(Eye, Look);
	const double Now = GetWorld()->GetRealTimeSeconds();
	const float Size = 12.f * P.MarkerSize;
	const int32 TextSize = FMath::RoundToInt32(12.f * P.MarkerSize);

	for (const FShown& Shown : Pings)
	{
		if (IsHidden(Shown.Ping))
		{
			continue;
		}
		FVector2D Place;
		double Angle = 0.0;
		const FVector Location(Shown.Ping.Location);
		const bool bEdge = RixeRadar::ToScreen(Look.UnrotateVector(Location - Eye), Cot, Screen, 70.0, Place, Angle);
		const FVector2f At(Place);
		// Over the aim point the marker lets the view through.
		const float Cover = (Place - Screen * 0.5).Size() < 90.0 ? 0.65f : 1.f;
		const float Alpha = Cover * RixePings::Opacity(Shown.Ping.Kind, Now - Shown.Start);
		const FLinearColor Colour = Faded(PingColour(this, Shown.Ping.Kind, Team, P.bContrast), Alpha);
		DrawPing(Geometry, Out, Layer, Shown.Ping.Kind, At, Size, Colour);
		if (bEdge)
		{
			const FVector2f Way(FMath::Sin(Angle), -FMath::Cos(Angle));
			const FVector2f Across(-Way.Y, Way.X);
			const FVector2f Tip = At + Way * (Size * 2.6f);
			DrawStroke(Geometry, Out, Layer, { Tip - Way * Size * 0.7f + Across * Size * 0.7f, Tip, Tip - Way * Size * 0.7f - Across * Size * 0.7f }, Colour, 2.5f);
		}
		const FLinearColor Plate = Faded(RadarInk, (P.bContrast ? 0.95f : 0.65f) * Alpha);
		const FText What = FText::Format(LOCTEXT("Marker", "{0} · {1} m"), RixePings::Label(Shown.Ping.Kind),
			FText::AsNumber(FMath::RoundToInt32(FVector::Dist(Eye, Location) / 100.0)));
		const FString Who = Shown.Ping.Sender == PC->PlayerState ? LOCTEXT("You", "Vous").ToString() : Shown.Ping.Sender->GetPlayerName();
		FVector2f Below = At + FVector2f(0.f, Size + 6.f);
		Below.X = FMath::Clamp(Below.X, 100.f, FMath::Max(static_cast<float>(Screen.X) - 100.f, 100.f));
		Below.Y += DrawLabel(Geometry, Out, Layer + 2, What.ToString(), Below, TextSize, Faded(FLinearColor::White, Alpha), Plate);
		DrawLabel(Geometry, Out, Layer + 2, Who, Below, FMath::Max(TextSize - 2, 10), Faded(FLinearColor(0.75f, 0.9f, 1.f), Alpha), Plate);
	}
}

void URixeRadarWidget::PaintWheel(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer) const
{
	const FVector2f Middle = FVector2f(Geometry.GetLocalSize()) * 0.5f;
	const FLinearColor Plate = Faded(RadarInk, 0.85f);
	if (!bWheel)
	{
		DrawLabel(Geometry, Out, Layer, LOCTEXT("TooMany", "Trop de repères : patientez").ToString(), Middle + FVector2f(0.f, 90.f), 14, FLinearColor::White, Plate);
		return;
	}
	const TConstArrayView<ERixePing> Kinds = RixePings::Wheel();
	const int32 Chosen = RixePings::Sector(WheelAim, Kinds.Num(), RixeRadar::WheelDead);
	for (int32 i = 0; i < Kinds.Num(); ++i)
	{
		float Sin, Cos;
		FMath::SinCos(&Sin, &Cos, UE_TWO_PI * i / Kinds.Num());
		const FVector2f At = Middle + FVector2f(Sin * 225.f, -Cos * 152.f);
		const bool bChosen = i == Chosen;
		DrawPing(Geometry, Out, Layer, Kinds[i], At - FVector2f(0.f, 18.f), bChosen ? 15.f : 11.f, bChosen ? RixePresentation::Signal : FLinearColor::White);
		DrawLabel(Geometry, Out, Layer + 2, RixePings::Label(Kinds[i]).ToString(), At + FVector2f(0.f, 4.f), bChosen ? 16 : 14,
			bChosen ? RadarInk : FLinearColor::White, bChosen ? RixePresentation::Signal : Plate);
	}
	DrawLabel(Geometry, Out, Layer + 2, (Chosen >= 0 ? LOCTEXT("Release", "Relâcher : envoyer") : LOCTEXT("Cancel", "Au centre : annuler")).ToString(),
		Middle + FVector2f(0.f, 24.f), 12, FLinearColor::White, Plate);
}

void URixeRadarSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	GetPrefs();
}

void URixeRadarSubsystem::Deinitialize()
{
	ClosePanel();
	Super::Deinitialize();
}

void URixeRadarSubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);
	if (!NewPlayerController || !NewPlayerController->IsLocalController() || IsRunningDedicatedServer())
	{
		return;
	}
	if (Widget && Widget->GetOwningPlayer() == NewPlayerController && Widget->IsInViewport())
	{
		return;
	}
	if (Widget)
	{
		Widget->RemoveFromParent();
	}
	Widget = CreateWidget<URixeRadarWidget>(NewPlayerController, URixeRadarWidget::StaticClass(), TEXT("RixeRadar"));
	if (Widget)
	{
		Widget->AddToPlayerScreen(2);	// above the ammunition widget (0), whose hit frame would hide it; under the sound indicator and the summary of a death
	}
}

void URixeRadarSubsystem::ReceivePing(const FRixePing& Ping)
{
	if (Widget)
	{
		Widget->AddPing(Ping);
	}
}

URixeRadarPrefs* URixeRadarSubsystem::GetPrefs()
{
	if (!Prefs)
	{
		Prefs = Cast<URixeRadarPrefs>(RixeSaveFile::LoadSlot(URixeRadarPrefs::SlotName));
		if (!Prefs)
		{
			Prefs = NewObject<URixeRadarPrefs>(this);
		}
		Prefs->Sanitize();
		RixeRadar::CurrentKey() = FKey(Prefs->PingKey);
	}
	return Prefs;
}

void URixeRadarSubsystem::ReloadPrefs()
{
	Prefs = nullptr;
	bSaveFailed = false;
	GetPrefs();
}

void URixeRadarSubsystem::SavePrefs()
{
	GetPrefs()->Sanitize();
	RixeRadar::CurrentKey() = FKey(Prefs->PingKey);
	bSaveFailed = !UGameplayStatics::SaveGameToSlot(Prefs, URixeRadarPrefs::SlotName, 0);
}

void URixeRadarSubsystem::ResetPrefs()
{
	Prefs = NewObject<URixeRadarPrefs>(this);
	SavePrefs();
}

bool URixeRadarSubsystem::IsKeyUsed(const FKey& Key) const
{
	const UEnhancedInputLocalPlayerSubsystem* Input = GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	const UEnhancedInputUserSettings* Settings = Input ? Input->GetUserSettings() : nullptr;
	const UEnhancedPlayerMappableKeyProfile* Profile = Settings ? Settings->GetActiveKeyProfile() : nullptr;
	if (Profile)
	{
		for (const TPair<FName, FKeyMappingRow>& Row : Profile->GetPlayerMappingRows())
		{
			for (const FPlayerKeyMapping& Mapping : Row.Value.Mappings)
			{
				if (Mapping.GetCurrentKey() == Key)
				{
					return true;
				}
			}
		}
	}
	return false;
}

void URixeRadarSubsystem::NextPingKey()
{
	const TConstArrayView<FKey> Keys = RixeRadar::PingKeys();
	const int32 Current = Keys.Find(RixeRadar::PingKey());
	for (int32 Step = 1; Step < Keys.Num(); ++Step)
	{
		const FKey& Next = Keys[(Current + Step) % Keys.Num()];
		if (!IsKeyUsed(Next))
		{
			GetPrefs()->PingKey = Next.GetFName();
			SavePrefs();
			return;
		}
	}
}

void URixeRadarSubsystem::OpenPanel()
{
	UGameInstance* Game = GetLocalPlayer()->GetGameInstance();
	UGameViewportClient* Viewport = Game ? Game->GetGameViewportClient() : nullptr;
	if (!Viewport || !FSlateApplication::IsInitialized())
	{
		return;
	}
	ClosePanel();
	Panel = SNew(SRixeRadarPanel).Radar(this);
	Viewport->AddViewportWidgetContent(Panel.ToSharedRef(), 100);
	FSlateApplication::Get().SetKeyboardFocus(Panel);
}

void URixeRadarSubsystem::ClosePanel()
{
	if (Panel)
	{
		UGameInstance* Game = GetLocalPlayer()->GetGameInstance();
		if (UGameViewportClient* Viewport = Game ? Game->GetGameViewportClient() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(Panel.ToSharedRef());
		}
		Panel.Reset();
	}
}

#undef LOCTEXT_NAMESPACE
