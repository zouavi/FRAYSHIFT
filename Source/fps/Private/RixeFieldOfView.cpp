#include "RixeFieldOfView.h"

#include "Engine/GameInstance.h"
#include "UObject/UnrealType.h"

namespace RixeFieldOfView
{
	static const FNumericProperty* FindValue(const UGameInstance& Game)
	{
		const FNumericProperty* Prop = CastField<FNumericProperty>(Game.GetClass()->FindPropertyByName(TEXT("FieldOfView")));
		return Prop && Prop->IsFloatingPoint() ? Prop : nullptr;
	}

	double Clamp(double Degrees)
	{
		return FMath::IsFinite(Degrees) ? FMath::Clamp(Degrees, Min, Max) : Default;
	}

	bool Read(const UGameInstance& Game, double& OutDegrees)
	{
		const FNumericProperty* Prop = FindValue(Game);
		if (Prop)
		{
			OutDegrees = Prop->GetFloatingPointPropertyValue(Prop->ContainerPtrToValuePtr<void>(&Game));
		}
		return Prop != nullptr;
	}

	bool Write(UGameInstance& Game, double Degrees)
	{
		const FNumericProperty* Prop = FindValue(Game);
		if (Prop)
		{
			Prop->SetFloatingPointPropertyValue(Prop->ContainerPtrToValuePtr<void>(&Game), Clamp(Degrees));
		}
		return Prop != nullptr;
	}

	void ApplyAtStart(UGameInstance& Game, bool bHasSave)
	{
		double Saved = Default;
		if (Read(Game, Saved))
		{
			Write(Game, bHasSave ? Saved : Default);
		}
	}
}
