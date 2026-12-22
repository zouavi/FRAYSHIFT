// Display changes that must be confirmed (spec section 30.8): a new window mode or resolution is only tried. Without an
// answer in time it is undone, so a black screen repairs itself. The working display is written to disk before the
// attempt, and the next start puts it back when the game stopped in the middle of one.
#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"

struct FPS_API FRixeDisplayMode
{
	EWindowMode::Type Window = EWindowMode::Windowed;
	FIntPoint Size = FIntPoint::ZeroValue;

	bool operator==(const FRixeDisplayMode& Other) const { return Window == Other.Window && Size == Other.Size; }
	bool IsValid() const;
	/** "windowed 1280 720"; also the form kept on disk. */
	FString ToString() const;
	static bool FromString(const FString& Text, FRixeDisplayMode& Out);
};

/** One attempt at a time. The engine side is given by the owner, so the rules are tested without touching a window. */
class FPS_API FRixeDisplayChange
{
public:
	/** Seconds the player has to keep a new display. */
	static constexpr double AnswerSeconds = 15.0;

	/** Shows a mode without saving it; shows it and saves it as the player's choice. */
	using FAction = TFunction<void(const FRixeDisplayMode&)>;

	FRixeDisplayChange(const FString& InPath, FAction InShow, FAction InSave);

	/** Writes the working display to disk, then shows the new one. False, and nothing changes, when that write fails,
	 *  when an attempt is already waiting or when the modes make no sense. */
	bool Try(const FRixeDisplayMode& Working, const FRixeDisplayMode& Wanted, double Now);

	/** The player kept the new display. False when nothing was waiting. */
	bool Keep();

	/** Back to the working display. False when nothing was waiting. */
	bool Revert();

	/** Reverts when the time is over; true at that moment. */
	bool Tick(double Now);

	/** At startup: puts the working display back when the last run ended during an attempt. */
	bool RestoreAfterStop();

	bool IsWaiting() const { return bWaiting; }
	int32 SecondsLeft(double Now) const;

private:
	void Forget();

	FString Path;
	FAction Show;
	FAction Save;
	FRixeDisplayMode Before;
	FRixeDisplayMode After;
	double Deadline = 0.0;
	bool bWaiting = false;
};
