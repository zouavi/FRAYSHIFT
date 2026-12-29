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
	GroupVolumes.Init(1.f, static_cast<int32>(ERixeVolumeGroup::Count));
}

void URixeSoundPrefs::Sanitize()
{
	Choices.SetNum(static_cast<int32>(ERixeSoundCategory::Count));
	for (FRixeSoundChoice& C : Choices)
	{
		C.Choice = FMath::Clamp(C.Choice, 0, NumChoices - 1);
		C.Volume = RixeSafeClamp(C.Volume, 0.f, 1.f, 1.f);
	}
	GroupVolumes.SetNum(FMath::Min(GroupVolumes.Num(), static_cast<int32>(ERixeVolumeGroup::Count)));
	while (GroupVolumes.Num() < static_cast<int32>(ERixeVolumeGroup::Count))
	{
		GroupVolumes.Add(1.f);	// a save from before this setting
	}
	for (float& Volume : GroupVolumes)
	{
		Volume = RixeSafeClamp(Volume, 0.f, 1.f, 1.f);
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

ERixeVolumeGroup URixeSoundPrefs::GroupOf(ERixeSound Sound)
{
	switch (Sound)
	{
	case ERixeSound::ShotPistol:
	case ERixeSound::ShotRevolver:
	case ERixeSound::ShotAR:
	case ERixeSound::ShotSMG:
	case ERixeSound::ShotLMG:
	case ERixeSound::ShotDMR:
	case ERixeSound::ShotSniper:
	case ERixeSound::ShotShotgun:
	case ERixeSound::ShotLauncher:
	case ERixeSound::ReloadStart:
	case ERixeSound::ReloadEnd:
	case ERixeSound::EmptyClick:
	case ERixeSound::WeaponSwap:
	case ERixeSound::Impact:
		return ERixeVolumeGroup::Weapons;
	case ERixeSound::Footstep:
	case ERixeSound::Jump:
	case ERixeSound::Land:
	case ERixeSound::Slide:
	case ERixeSound::Mantle:
		return ERixeVolumeGroup::Steps;
	case ERixeSound::Explosion:
		return ERixeVolumeGroup::Explosions;
	case ERixeSound::ChatMessage:
		return ERixeVolumeGroup::Messages;
	case ERixeSound::None:
	case ERixeSound::Pickup:
	case ERixeSound::Death:
	case ERixeSound::OtherDeath:
	case ERixeSound::DoorOpen:
	case ERixeSound::DoorClose:
		return ERixeVolumeGroup::Count;
	default:	// hit and kill feedback with its variants, respawn, match start and end, menu clicks
		return ERixeVolumeGroup::Interface;
	}
}

float URixeSoundPrefs::VolumeOf(ERixeSound Sound) const
{
	const int32 Group = static_cast<int32>(GroupOf(Sound));
	return GroupVolumes.IsValidIndex(Group) ? GroupVolumes[Group] : 1.f;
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
