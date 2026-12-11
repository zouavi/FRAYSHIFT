// RIXE private match screen (spec 12, phase 3 item 3): create and copy a connection code, or paste one and join.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class URixePrivateCodeSubsystem;
class SEditableTextBox;

/**
 * Slate panel over URixePrivateCodeSubsystem. It says who sees whose IP address before the player hosts or joins,
 * and never displays an address.
 */
class FPS_API SRixeConnectPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeConnectPanel) : _Codes(nullptr) {}
		SLATE_ARGUMENT(URixePrivateCodeSubsystem*, Codes)
		/** Code already pasted elsewhere (main menu, chat), waiting for the player to confirm. */
		SLATE_ARGUMENT(FString, InitialCode)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Host: creates a code (empty Address: this PC's local network address) and copies it. */
	bool CreateAndCopy(const FString& Address);
	void Revoke();
	/** Joins with a pasted code; closes the panel when the connection starts. */
	bool SubmitCode(const FString& Code);
	const FString& GetStatus() const { return Status; }
	/** Widget to focus when the panel opens. */
	TSharedPtr<SWidget> GetInitialFocus() const;

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	TWeakObjectPtr<URixePrivateCodeSubsystem> Codes;
	FString Status;
	FSimpleDelegate OnClose;
	TSharedPtr<SEditableTextBox> CodeBox;
	TSharedPtr<SEditableTextBox> AddressBox;
};
