#include "RixeReflect.h"

#include "UObject/ObjectKey.h"

const FProperty* RixeReflect::FindCached(const UClass* Class, FName Name)
{
	check(IsInGameThread());
	if (!Class)
	{
		return nullptr;
	}
	// The key carries the object's serial number: a class loaded again at the same address is another entry.
	static TMap<TPair<TObjectKey<UClass>, FName>, const FProperty*> Known;
	const TPair<TObjectKey<UClass>, FName> Key(Class, Name);
	if (const FProperty* const* Found = Known.Find(Key))
	{
		return *Found;
	}
	return Known.Add(Key, Class->FindPropertyByName(Name));
}
