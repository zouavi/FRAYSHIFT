// RIXE sound choices, see RixeSoundPrefs.h.
#include "RixeSoundPrefs.h"

const TCHAR* const URixeSoundPrefs::SlotName = TEXT("RixeSounds");

namespace
{
	const ERixeSound RixeSoundLibrary[static_cast<int32>(ERixeSoundCategory::Count)][URixeSoundPrefs::NumChoices] = {
		{ ERixeSound::HitBody, ERixeSound::HitBodyB, ERixeSound::HitBodyC },
		{ ERixeSound::HitHead, ERixeSound::HitHeadB, ERixeSound::HitHeadC },
		{ ERixeSound::Elimination, ERixeSound::EliminationB, ERixeSound::EliminationC },
		{ ERixeSound::DamageTaken, ERixeSound::DamageTakenB, ERixeSound::DamageTakenC },
	};

	float RixeSafeClamp(float Value, float Min, float Max, float Fallback)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, Min, Max) : Fallback;
	}
}

URixeSoundPrefs::URixeSoundPrefs()
{
	Choices.SetNum(static_cast<int32>(ERixeSoundCategory::Count));
}

void URixeSoundPrefs::Sanitize()
{
	Choices.SetNum(static_cast<int32>(ERixeSoundCategory::Count));
	for (FRixeSoundChoice& C : Choices)
	{
		C.Choice = FMath::Clamp(C.Choice, 0, NumChoices - 1);
		C.Volume = RixeSafeClamp(C.Volume, 0.f, 1.f, 1.f);
	}
	Opacity = RixeSafeClamp(Opacity, 0.2f, 1.f, 0.8f);
	Size = RixeSafeClamp(Size, 0.5f, 2.f, 1.f);
	Radius = RixeSafeClamp(Radius, 0.08f, 0.45f, 0.22f);
	Categories &= 0x1F;
}

ERixeSound URixeSoundPrefs::Variant(ERixeSoundCategory Category, int32 Index)
{
	if (Category >= ERixeSoundCategory::Count)
	{
		return ERixeSound::None;
	}
	return RixeSoundLibrary[static_cast<int32>(Category)][FMath::Clamp(Index, 0, NumChoices - 1)];
}

ERixeSoundCategory URixeSoundPrefs::CategoryOf(ERixeSound Sound)
{
	for (int32 i = 0; i < static_cast<int32>(ERixeSoundCategory::Count); ++i)
	{
		if (Sound == RixeSoundLibrary[i][0])
		{
			return static_cast<ERixeSoundCategory>(i);
		}
	}
	return ERixeSoundCategory::Count;
}

bool URixeSoundPrefs::Apply(FRixeAudioEvent& Event) const
{
	const ERixeSoundCategory Category = CategoryOf(Event.Sound);
	if (Category == ERixeSoundCategory::Count || !Choices.IsValidIndex(static_cast<int32>(Category)))
	{
		return true;
	}
	const FRixeSoundChoice& C = Choices[static_cast<int32>(Category)];
	Event.Sound = Variant(Category, C.Choice);
	Event.Volume *= C.Volume;
	return C.bEnabled && C.Volume > 0.f;
}
