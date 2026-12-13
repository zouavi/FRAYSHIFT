#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"

class UUserWidget;
class SWidget;
class UTexture2D;

namespace RixePresentation
{
	inline const FLinearColor Signal(0.08f, 0.88f, 0.76f);
	inline const FLinearColor Ink(0.006f, 0.013f, 0.025f, 0.97f);
	inline const FLinearColor Edge(0.075f, 0.15f, 0.21f);

	const FButtonStyle& Button();
	const FSlateBrush* Panel();
	TSharedRef<SWidget> Title(const FText& Label);
	UTexture2D* MenuArt();
	void Apply(UUserWidget& Screen);
}
