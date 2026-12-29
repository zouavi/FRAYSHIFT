// The loose props of a map, held still so that every machine has the same cover.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RixeSharedProps.generated.h"

class UPrimitiveComponent;

/**
 * A prop that physics moves (the crates of the Arena map) is moved by each machine on its own: nothing sends its place to
 * the others. Once it was pushed, the host and the players had it at different places, with whoever stood on it: a
 * character was drawn metres away from where the host had it, and a player could hide behind a crate that was not there
 * for the others. This class stops these props before the first frame, on every machine.
 */
UCLASS()
class FPS_API URixeSharedProps : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The map is loaded and nothing has moved yet: a client can wait several frames for the start of the match. */
	virtual void OnWorldComponentsUpdated(UWorld& World) override;

	/** True for a part that physics moves and that stops characters, when the host does not send its place to the others. */
	static bool IsLoose(const UPrimitiveComponent* Part);

	/** Lets every loose prop of the world down on what is under it, and holds it there. Returns how many there were. */
	static int32 HoldLooseProps(UWorld& World);

protected:
	/** Game and PIE worlds only (not the editor world). */
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
};
