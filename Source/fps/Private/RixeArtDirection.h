#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RixeArtDirection.generated.h"

/** Local presentation only. No replicated actors, per-frame work or changes to geometry. */
UCLASS()
class URixeArtDirection final : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
};
