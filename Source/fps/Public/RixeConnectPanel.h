// RIXE private match screen (spec 12, phase 3 item 3): create and copy a connection code, or paste one and join.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class URixeLocalProfileSubsystem;
class URixePrivateCodeSubsystem;
class SVerticalBox;
class SEditableTextBox;

/**
 * Slate panel over URixePrivateCodeSubsystem and the favourite servers of URixeLocalProfileSubsystem. It says who sees
 * whose IP address before the player hosts or joins, and never displays an address (a favourite shows its name only).
 */
class FPS_API SRixeConnectPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeConnectPanel) : _Codes(nullptr), _Profile(nullptr) {}
		SLATE_ARGUMENT(URixePrivateCodeSubsystem*, Codes)
		/** Holds the favourite servers; null hides that section. */
		SLATE_ARGUMENT(URixeLocalProfileSubsystem*, Profile)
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
	bool AddServer(const FString& Name, const FString& Address);
	void RemoveServer(FString Name);
	/** Joins a favourite server; closes the panel when the connection starts. */
	bool JoinServer(FString Name);
	int32 NumServerRows() const { return ServerRows; }
	const FString& GetStatus() const { return Status; }
	/** Widget to focus when the panel opens. */
	TSharedPtr<SWidget> GetInitialFocus() const;

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void RebuildServers();

	TWeakObjectPtr<URixePrivateCodeSubsystem> Codes;
	TWeakObjectPtr<URixeLocalProfileSubsystem> Profile;
	int32 ServerRows = 0;
	TSharedPtr<SEditableTextBox> ServerNameBox;
	TSharedPtr<SEditableTextBox> ServerAddressBox;
	TSharedPtr<SVerticalBox> ServerList;
	FString Status;
	FSimpleDelegate OnClose;
	TSharedPtr<SEditableTextBox> CodeBox;
	TSharedPtr<SEditableTextBox> AddressBox;
};
