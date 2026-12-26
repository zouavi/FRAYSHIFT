#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RixeArtDirection.generated.h"

struct FRixeGraphicsValues;
class APostProcessVolume;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/** Local presentation only. No replicated actors, per-frame work or changes to geometry. */
UCLASS()
class URixeArtDirection final : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;

	// These are local presentation choices only, driven by applied scalability.
	void AddQualitySurface(UStaticMeshComponent& Mesh, int32 Slot, UMaterialInterface& Base,
		UMaterialInstanceDynamic& Detailed, int32 MinimumShading, float HighNormal, float UltraNormal);
	void AddPerformanceSurface(UStaticMeshComponent& Mesh, int32 Slot, UMaterialInterface& Base, UMaterialInterface& Low);
	void RefreshQuality();
	void ApplyImageOptions(const FRixeGraphicsValues& Values);
	void ApplyQuality(int32 Shading, int32 PostProcess);

private:
	struct FQualitySurface
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		int32 Slot = 0;
		TWeakObjectPtr<UMaterialInterface> Base;
		TWeakObjectPtr<UMaterialInstanceDynamic> Detailed;
		TWeakObjectPtr<UMaterialInterface> Low;
		int32 MinimumShading = 3;
		float HighNormal = 1.f;
		float UltraNormal = 1.f;
	};
	TArray<FQualitySurface> Surfaces;
	// Keep both variants alive while the other one is not assigned to a component.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> SurfaceMaterials;
	TWeakObjectPtr<APostProcessVolume> GradeVolume;
	bool bEstuaireGrade = false;
	int32 BloomChoice = 0;
};
