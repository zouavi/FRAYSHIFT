#pragma once

#include "CoreMinimal.h"

class AActor;
class UWorld;

/**
 * Presentation-only detail for the Arena and the Range (issue 293): edge trims, wall relief,
 * landmarks and finished stands. Everything is transient and local. Nothing collides, blocks
 * navigation, overlaps or casts a shadow, and what stands inside the play area stays flush
 * with an existing wall or above the players, so cover and sightlines keep their exact shape.
 */
namespace RixeSceneDetail
{
	/** rixe.art.Detail: 1 shows the detail, 0 hides it (frame-time comparison inside one match). */
	bool IsEnabled();

	/** Builds the detail of the current map. Returns null on any other map. */
	AActor* Build(UWorld& World);

	/** Optional workmanship from Balanced on Depot and High elsewhere, hidden according to the applied shading setting. */
	TArray<AActor*> BuildQualityLayers(UWorld& World);

	/** Refresh only visibility; geometry, collision and lighting never change. */
	void SetQualityLayersVisible(UWorld& World, int32 AppliedShading);
}
