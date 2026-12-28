#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

struct FRixeInspectionChoice
{
	FString Weapon;
	FString Label;
	int32 Skin = 0;
	int32 Bits = 0;
	UStaticMesh* Model = nullptr;
	FVector Alignment = FVector::ZeroVector;
	FString Describe() const;
	bool operator==(const FRixeInspectionChoice&) const = default;
};

class SRixeInspection : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeInspection) {}
	SLATE_END_ARGS()
	TFunction<void(bool)> OnGallery;
	bool bReduceMotion = false;
	void Construct(const FArguments&);
	bool Update(const FRixeInspectionChoice& Choice, bool bInMatch);
	void Close();
	virtual void Tick(const FGeometry&, double, float Delta) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent&) override;
	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override;
	virtual FReply OnMouseMove(const FGeometry&, const FPointerEvent&) override;
	virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent&) override;
	virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent&) override;
	virtual FReply OnAnalogValueChanged(const FGeometry&, const FAnalogInputEvent&) override;
private:
#if WITH_DEV_AUTOMATION_TESTS
	friend class FRixeInspectionTest;
#endif
	void ResetPose();
	void Move(float X, float Y, float Z);
	void Refresh();

	FRixeInspectionChoice Current;
	TSharedPtr<struct FRixeStudio> Studio;
	bool bMatch = true;
	bool bOpen = false;
	bool bExpanded = false;
	bool bDirty = false;
	float Spin = 0, Tilt = 0, Zoom = 1, Motion = 0, MagazineMotion = 0;
	int32 Compare = INDEX_NONE;
};
