// Blueprint variables read from C++ every frame: the property found once per class and name.
#pragma once

#include "CoreMinimal.h"
#include "UObject/UnrealType.h"

namespace RixeReflect
{
	/** The property, remembered after the first search, "not found" included. Game thread only. */
	const FProperty* FindCached(const UClass* Class, FName Name);

	/** Typed lookup. The editor recompiles Blueprints, which rebuilds their properties in place, so it always searches. */
	template <typename PropertyType>
	const PropertyType* Find(const UObject* Obj, FName Name)
	{
		if (!Obj)
		{
			return nullptr;
		}
#if WITH_EDITOR
		return CastField<PropertyType>(Obj->GetClass()->FindPropertyByName(Name));
#else
		return CastField<PropertyType>(FindCached(Obj->GetClass(), Name));
#endif
	}
}
