// RIXE test-only console commands (not compiled in Shipping). They drive the private-code flow from the
// command line (-ExecCmds) so a headless host (VM, -nullrhi) and a client can run the EOS P2P test without
// anyone typing /code or /join in the chat. Both wait for the EOS login to finish before acting.
//   rixe.test.host [minutes]  host: after login, reopens the current map as a listen server (so it listens
//                             through EOS P2P when rixe.net.EOSP2P=1), creates a code and writes it to
//                             <ProjectLogDir>/rixe_code.txt (test machines only; the code is never logged).
//   rixe.test.join CODE|file  player: after login, joins with CODE, or with the code read from that file.
//   rixe.test.writepuid       after login, writes the local EOS product user id to <ProjectLogDir>/rixe_puid.txt.
//   rixe.test.invite [party]  host: once its code exists (or, with "party", once it leads a group) and
//                             rixe_puid.txt is there, invites that player (to the match or to the group).
//   rixe.test.rehost S [G]    host: S s after the command, leaves to the offline map; G s later (default 15)
//                             hosts again and creates a new code (tests that a group follows its leader again).
//   rixe.test.accept          player: waits for an invitation, then accepts it (/accepter).
//   rixe.test.report [S]      every S s (default 5) logs the map, the local pawn and the widgets on screen; a host
//                             also logs every player's pawn and team (checks what survives a match restart).
//   rixe.test.rename N NAME  player: once in a match, asks N times (one per second) to be renamed NAME1, NAME2...
//                             (checks the server's name rules; NAME may contain ':', never ',').
//   rixe.test.chat [delay] /cmd  runs a chat command (for example /epic, /amis) after the EOS login has finished
//                             and delay more seconds, and logs the note the player would see.
//   rixe.test.connecthost [R] [ADDRESS]  host, connection code (no EOS): reopens the current map as a listen server,
//                             creates a code for ADDRESS (default 127.0.0.1) and writes it to rixe_code.txt;
//                             with R > 0, revokes it R s later.
//   rixe.test.connectjoin [S] player, connection code (no EOS): S s after the command, joins with the code of
//                             rixe_code.txt and logs the message the player would see.
//   rixe.test.whenplayer NAME /cmd  host: once the remote player NAME has a pawn, runs the chat command, then logs
//                             whether that pawn is gone and how many pawns of its class have no controller.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "RixeOnlineSubsystem.h"
#include "RixePrivateCodeSubsystem.h"
#include "RixeInviteSubsystem.h"
#include "RixePartySubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Containers/Ticker.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeTest, Log, All);

namespace RixeTest
{
static constexpr double MaxWaitSeconds = 180.0;

static FString CodeFile()
{
	return FPaths::Combine(FPaths::ProjectLogDir(), TEXT("rixe_code.txt"));
}

/** True once the EOS login has finished, whatever the outcome; bOk tells whether it succeeded. */
static bool LoginFinished(const UGameInstance* GI, bool& bOk)
{
	const URixeOnlineSubsystem* Online = GI ? GI->GetSubsystem<URixeOnlineSubsystem>() : nullptr;
	if (!Online)
	{
		bOk = false;
		return true;
	}
	const ERixeEOSLoginState State = Online->GetLoginState();
	bOk = State == ERixeEOSLoginState::LoggedIn;
	return State != ERixeEOSLoginState::NotLoggedIn && State != ERixeEOSLoginState::LoggingIn;
}

static bool P2PActive(const UGameInstance* GI)
{
	const URixeOnlineSubsystem* Online = GI ? GI->GetSubsystem<URixeOnlineSubsystem>() : nullptr;
	return Online && Online->IsP2PActive();
}

static void Host(const TArray<FString>& Args, UWorld* World)
{
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	const int32 Minutes = Args.Num() > 0 ? FMath::Max(1, FCString::Atoi(*Args[0])) : 30;
	const double Start = FPlatformTime::Seconds();
	IFileManager::Get().Delete(*CodeFile(), false, false, true);
	int32 Stage = 0;	// 0: wait for login, 1: wait for the listen server, 2: wait for the code
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Minutes, Start, Stage](float) mutable -> bool
	{
		UGameInstance* GI = WeakGI.Get();
		if (!GI || FPlatformTime::Seconds() - Start > MaxWaitSeconds)
		{
			UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.host: gave up (stage %d)"), Stage);
			return false;
		}
		UWorld* W = GI->GetWorld();
		URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>();
		if (Stage == 0)
		{
			bool bOk = false;
			if (!LoginFinished(GI, bOk) || !W)
			{
				return true;
			}
			const FString Map = W->GetOutermost()->GetName();
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.host: login %s, P2P %s, opening %s?listen"),
				bOk ? TEXT("OK") : TEXT("failed"), P2PActive(GI) ? TEXT("on") : TEXT("off"), *Map);
			if (!bOk)
			{
				return false;
			}
			GEngine->Exec(W, *FString::Printf(TEXT("open %s?listen"), *Map));
			Stage = 1;
			return true;
		}
		if (Stage == 1)
		{
			if (!W || W->GetNetMode() != NM_ListenServer || !W->HasBegunPlay() || !Codes)
			{
				return true;
			}
			Codes->CreateCode(Minutes, URixePrivateCodeSubsystem::DefaultGuestSeats);
			Stage = 2;
			return true;
		}
		const FString Code = Codes ? Codes->GetCurrentCode() : FString();
		if (Code.IsEmpty())
		{
			return true;
		}
		FFileHelper::SaveStringToFile(Code, *CodeFile());
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.host: code ready (written to %s)"), *CodeFile());
		return false;
	}), 1.0f);
}

static void Join(const TArray<FString>& Args, UWorld* World)
{
	if (Args.Num() < 1)
	{
		UE_LOG(LogRixeTest, Warning, TEXT("Usage: rixe.test.join CODE|file"));
		return;
	}
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	const FString Arg = Args[0];
	const double Start = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Arg, Start](float) -> bool
	{
		UGameInstance* GI = WeakGI.Get();
		if (!GI || FPlatformTime::Seconds() - Start > MaxWaitSeconds)
		{
			UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.join: gave up"));
			return false;
		}
		bool bOk = false;
		if (!LoginFinished(GI, bOk))
		{
			return true;
		}
		FString Code = Arg;
		if (Arg.Equals(TEXT("file"), ESearchCase::IgnoreCase) && !FFileHelper::LoadFileToString(Code, *CodeFile()))
		{
			return true;	// the host has not written its code yet
		}
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.join: login %s, P2P %s, joining"),
			bOk ? TEXT("OK") : TEXT("failed"), P2PActive(GI) ? TEXT("on") : TEXT("off"));
		if (URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>())
		{
			Codes->JoinWithCode(Code.TrimStartAndEnd(), TEXT("Tester"));
		}
		return false;
	}), 1.0f);
}

static void Chat(const TArray<FString>& Args, UWorld* World)
{
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	double Delay = 0.0;
	TArray<FString> Rest = Args;
	if (Rest.Num() > 0 && Rest[0].IsNumeric())
	{
		Delay = FCString::Atod(*Rest[0]);
		Rest.RemoveAt(0);
	}
	const FString Msg = FString::Join(Rest, TEXT(" "));
	const double Start = FPlatformTime::Seconds();
	double LoggedInAt = 0.0;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Msg, Delay, Start, LoggedInAt](float) mutable
	{
		UGameInstance* GI = WeakGI.Get();
		if (!GI || FPlatformTime::Seconds() - Start > MaxWaitSeconds + Delay)
		{
			return false;
		}
		bool bOk = false;
		if (!LoginFinished(GI, bOk))
		{
			return true;
		}
		if (LoggedInAt == 0.0)
		{
			LoggedInAt = FPlatformTime::Seconds();
		}
		if (FPlatformTime::Seconds() - LoggedInAt < Delay)
		{
			return true;
		}
		FString Note;
		URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>();
		const bool bHandled = Codes && Codes->HandleChatCommand(Msg, Note);
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.chat %s: %s"), *Msg, bHandled ? *Note : TEXT("(not handled)"));
		return false;
	}), 1.0f);
}

static FString PuidFile()
{
	return FPaths::Combine(FPaths::ProjectLogDir(), TEXT("rixe_puid.txt"));
}

/** Runs Step every second for at most MaxWaitSeconds, until it returns true. */
static void Every(UWorld* World, TFunction<bool(UGameInstance*)> Step)
{
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	const double Start = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Start, Step](float)
	{
		UGameInstance* GI = WeakGI.Get();
		if (!GI || FPlatformTime::Seconds() - Start > MaxWaitSeconds)
		{
			return false;
		}
		return !Step(GI);
	}), 1.0f);
}

static void WhenPlayer(const TArray<FString>& Args, UWorld* World)
{
	if (Args.Num() < 2 || !World)
	{
		UE_LOG(LogRixeTest, Warning, TEXT("Usage: rixe.test.whenplayer NAME /command ..."));
		return;
	}
	const FString Name = Args[0];
	const FString Msg = FString::Join(TArrayView<const FString>(Args).RightChop(1), TEXT(" "));
	TWeakObjectPtr<UGameInstance> WeakGI = World->GetGameInstance();
	TWeakObjectPtr<APawn> Target;
	TWeakObjectPtr<UClass> PawnClass;
	int32 Seen = 0;
	int32 After = -1;	// seconds since the command ran
	const double Start = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Name, Msg, Target, PawnClass, Seen, After, Start](float) mutable
	{
		UGameInstance* GI = WeakGI.Get();
		UWorld* W = GI ? GI->GetWorld() : nullptr;
		if (!GI || FPlatformTime::Seconds() - Start > 900.0)	// several clients start one after the other
		{
			return false;
		}
		if (!W)
		{
			return true;
		}
		if (After >= 0)
		{
			if (++After < 8)	// past the respawn delay
			{
				return true;
			}
			int32 Loose = 0;
			for (TActorIterator<APawn> It(W); It; ++It)
			{
				Loose += It->GetClass() == PawnClass.Get() && !It->GetController() && !It->IsHidden() ? 1 : 0;
			}
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.whenplayer %s: pawn %s, uncontrolled=%d"), *Name,
				Target.IsValid() ? TEXT("still there") : TEXT("gone"), Loose);
			return false;
		}
		APawn* Pawn = nullptr;
		for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			if (PC && !PC->IsLocalController() && PC->PlayerState && PC->PlayerState->GetPlayerName() == Name)
			{
				Pawn = PC->GetPawn();
			}
		}
		if (!Pawn || ++Seen < 4)
		{
			return true;
		}
		Target = Pawn;
		PawnClass = Pawn->GetClass();
		FString Note;
		URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>();
		const bool bHandled = Codes && Codes->HandleChatCommand(Msg, Note);
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.whenplayer %s: %s -> %s"), *Name, *Msg, bHandled ? *Note : TEXT("(not handled)"));
		After = 0;
		return true;
	}), 1.0f);
}

static void WritePuid(const TArray<FString>&, UWorld* World)
{
	Every(World, [](UGameInstance* GI)
	{
		bool bOk = false;
		const URixeOnlineSubsystem* Online = GI->GetSubsystem<URixeOnlineSubsystem>();
		if (!LoginFinished(GI, bOk) || !Online)
		{
			return false;
		}
		FFileHelper::SaveStringToFile(Online->GetProductUserId(), *PuidFile());
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.writepuid: %s"), bOk ? TEXT("written") : TEXT("login failed"));
		return true;
	});
}

static void Invite(const TArray<FString>& Args, UWorld* World)
{
	const bool bParty = Args.Num() > 0 && Args[0].Equals(TEXT("party"), ESearchCase::IgnoreCase);
	Every(World, [bParty](UGameInstance* GI)
	{
		URixeInviteSubsystem* Invites = GI->GetSubsystem<URixeInviteSubsystem>();
		const URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>();
		const URixePartySubsystem* Party = GI->GetSubsystem<URixePartySubsystem>();
		const bool bReady = bParty ? (Party && Party->IsInParty()) : (Codes && !Codes->GetCurrentCode().IsEmpty());
		FString Puid;
		if (!Invites || !bReady || !FFileHelper::LoadFileToString(Puid, *PuidFile()))
		{
			return false;
		}
		FString Note;
		const bool bSent = Invites->InviteProductUsers({ Puid.TrimStartAndEnd() }, TEXT("Tester"), Note);
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.invite: %s (%s)"), bSent ? TEXT("sent") : TEXT("not sent"), *Note);
		return true;
	});
}

static void Accept(const TArray<FString>&, UWorld* World)
{
	Every(World, [](UGameInstance* GI)
	{
		URixeInviteSubsystem* Invites = GI->GetSubsystem<URixeInviteSubsystem>();
		if (!Invites || !Invites->HasPendingInvite())
		{
			return false;
		}
		FString Note;
		Invites->HandleChatCommand(TEXT("/accepter"), Note);
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.accept: %s"), *Note);
		return true;
	});
}

static void Rehost(const TArray<FString>& Args, UWorld* World)
{
	const double LeaveAfter = Args.Num() > 0 ? FCString::Atod(*Args[0]) : 60.0;
	const double Gap = Args.Num() > 1 ? FCString::Atod(*Args[1]) : 15.0;
	const double Start = FPlatformTime::Seconds();
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	int32 Stage = 0;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Start, LeaveAfter, Gap, Stage](float) mutable
	{
		UGameInstance* GI = WeakGI.Get();
		UWorld* W = GI ? GI->GetWorld() : nullptr;
		const double T = FPlatformTime::Seconds() - Start;
		if (!GI || !W || T > LeaveAfter + Gap + MaxWaitSeconds)
		{
			return false;
		}
		const FString Map = W->GetOutermost()->GetName();
		if (Stage == 0 && T >= LeaveAfter)
		{
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.rehost: leaving the match (offline map)"));
			GEngine->Exec(W, *FString::Printf(TEXT("open %s"), *Map));
			Stage = 1;
		}
		else if (Stage == 1 && T >= LeaveAfter + Gap)
		{
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.rehost: hosting again"));
			GEngine->Exec(W, *FString::Printf(TEXT("open %s?listen"), *Map));
			Stage = 2;
		}
		else if (Stage == 2 && W->GetNetMode() == NM_ListenServer && W->HasBegunPlay())
		{
			if (URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>())
			{
				Codes->CreateCode(30, URixePrivateCodeSubsystem::DefaultGuestSeats);
				UE_LOG(LogRixeTest, Log, TEXT("rixe.test.rehost: new code requested"));
			}
			return false;
		}
		return true;
	}), 1.0f);
}

/** The Blueprint team variable of a pawn (0 red, 1 blue), or -1. */
static int32 TeamOf(const APawn* Pawn)
{
	const FByteProperty* Prop = Pawn ? FindFProperty<FByteProperty>(Pawn->GetClass(), TEXT("Team Byte")) : nullptr;
	return Prop ? Prop->GetPropertyValue_InContainer(Pawn) : -1;
}

static void ReportOnce(UWorld* W)
{
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(W, Widgets, UUserWidget::StaticClass(), true);
	TMap<FString, int32> Counts;
	for (const UUserWidget* Widget : Widgets)
	{
		++Counts.FindOrAdd(Widget->GetClass()->GetName());
	}
	Counts.KeySort(TLess<FString>());
	TArray<FString> Parts;
	for (const TPair<FString, int32>& Pair : Counts)
	{
		Parts.Add(FString::Printf(TEXT("%s=%d"), *Pair.Key, Pair.Value));
	}
	const APlayerController* Local = W->GetGameInstance()->GetFirstLocalPlayerController();
	const TCHAR* Mode = W->GetNetMode() == NM_Client ? TEXT("client") : (W->GetNetMode() == NM_ListenServer ? TEXT("host") : TEXT("alone"));
	UE_LOG(LogRixeTest, Log, TEXT("Report: world=%u mode=%s map=%s time=%.0f pawn=%s team=%d widgets[%s]"),
		W->GetUniqueID(), Mode, *W->GetMapName(), W->GetTimeSeconds(),
		Local && Local->GetPawn() ? *Local->GetPawn()->GetClass()->GetName() : TEXT("none"),
		TeamOf(Local ? Local->GetPawn() : nullptr), *FString::Join(Parts, TEXT(" ")));
	if (W->GetNetMode() == NM_Client)
	{
		return;
	}
	TArray<FString> Players;
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (PC)
		{
			Players.Add(FString::Printf(TEXT("%s:%s:team%d"), PC->PlayerState ? *PC->PlayerState->GetPlayerName() : TEXT("?"),
				PC->GetPawn() ? TEXT("pawn") : TEXT("nopawn"), TeamOf(PC->GetPawn())));
		}
	}
	UE_LOG(LogRixeTest, Log, TEXT("Report: players=%d [%s]"), Players.Num(), *FString::Join(Players, TEXT(" ")));
}

static void Report(const TArray<FString>& Args, UWorld* World)
{
	const float Interval = Args.Num() > 0 ? FMath::Max(1.f, FCString::Atof(*Args[0])) : 5.f;
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI](float)
	{
		UGameInstance* GI = WeakGI.Get();
		if (!GI)
		{
			return false;
		}
		if (UWorld* W = GI->GetWorld())
		{
			ReportOnce(W);
		}
		return true;
	}), Interval);
}

static void ConnectHost(const TArray<FString>& Args, UWorld* World)
{
	const double RevokeAfter = Args.Num() > 0 ? FCString::Atod(*Args[0]) : 0.0;
	const FString Address = Args.Num() > 1 ? Args[1] : FString(TEXT("127.0.0.1"));
	IFileManager::Get().Delete(*CodeFile(), false, false, true);
	int32 Stage = 0;	// 0: open the listen server, 1: create the code, 2: wait before revoking
	double CreatedAt = 0.0;
	Every(World, [RevokeAfter, Address, Stage, CreatedAt](UGameInstance* GI) mutable
	{
		UWorld* W = GI->GetWorld();
		URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>();
		if (!W || !Codes || !W->HasBegunPlay())
		{
			return false;
		}
		if (Stage == 0)
		{
			GEngine->Exec(W, *FString::Printf(TEXT("open %s?listen"), *W->GetOutermost()->GetName()));
			Stage = 1;
			return false;
		}
		if (Stage == 1)
		{
			if (W->GetNetMode() != NM_ListenServer)
			{
				return false;
			}
			const bool bCreated = Codes->CreateConnectCode(30, URixePrivateCodeSubsystem::DefaultGuestSeats, Address);
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.connecthost: %s"), *Codes->GetLastMessage());
			if (!bCreated)
			{
				return true;
			}
			FFileHelper::SaveStringToFile(Codes->GetConnectCode(), *CodeFile());
			CreatedAt = FPlatformTime::Seconds();
			Stage = 2;
			return RevokeAfter <= 0.0;
		}
		if (FPlatformTime::Seconds() - CreatedAt < RevokeAfter)
		{
			return false;
		}
		Codes->RevokeConnectCode();
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.connecthost: code revoked"));
		return true;
	});
}

static void ConnectJoin(const TArray<FString>& Args, UWorld* World)
{
	const double Delay = Args.Num() > 0 ? FCString::Atod(*Args[0]) : 0.0;
	const double Start = FPlatformTime::Seconds();
	Every(World, [Delay, Start](UGameInstance* GI)
	{
		URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>();
		FString Code;
		if (!Codes || !GI->GetFirstLocalPlayerController() || FPlatformTime::Seconds() - Start < Delay
			|| !FFileHelper::LoadFileToString(Code, *CodeFile()))
		{
			return false;
		}
		const bool bJoining = Codes->JoinConnectCode(Code);
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.connectjoin: %s (%s)"), bJoining ? TEXT("joining") : TEXT("refused"), *Codes->GetLastMessage());
		return true;
	});
}

static FAutoConsoleCommandWithWorldAndArgs ConnectHostCmd(TEXT("rixe.test.connecthost"),
	TEXT("Test only: host, create a connection code and write it to Saved/Logs/rixe_code.txt. Args: [revoke after s] [address]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ConnectHost));

static FAutoConsoleCommandWithWorldAndArgs ConnectJoinCmd(TEXT("rixe.test.connectjoin"),
	TEXT("Test only: join with the connection code of Saved/Logs/rixe_code.txt. Args: [delay s]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ConnectJoin));

static FAutoConsoleCommandWithWorldAndArgs ReportCmd(TEXT("rixe.test.report"),
	TEXT("Test only: log the map, local pawn, team and on-screen widgets (host: all players) every S s. Args: [S]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Report));

static void Rename(const TArray<FString>& Args, UWorld* World)
{
	if (Args.Num() < 2)
	{
		UE_LOG(LogRixeTest, Warning, TEXT("Usage: rixe.test.rename N NAME"));
		return;
	}
	const int32 Count = FMath::Clamp(FCString::Atoi(*Args[0]), 1, 100);
	const FString Name = Args[1];
	int32 Sent = 0;
	Every(World, [Count, Name, Sent](UGameInstance* GI) mutable
	{
		const UWorld* W = GI->GetWorld();
		APlayerController* PC = GI->GetFirstLocalPlayerController();
		if (!W || W->GetNetMode() != NM_Client || !PC || !PC->PlayerState || !PC->GetPawn())
		{
			return false;
		}
		++Sent;
		PC->SetName(FString::Printf(TEXT("%s%d"), *Name, Sent));
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.rename: request %d sent"), Sent);
		return Sent >= Count;
	});
}

static FAutoConsoleCommandWithWorldAndArgs RenameCmd(TEXT("rixe.test.rename"),
	TEXT("Test only: once in a match, ask N times to be renamed NAME<i>. Args: N NAME"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Rename));

static FAutoConsoleCommandWithWorldAndArgs RehostCmd(TEXT("rixe.test.rehost"),
	TEXT("Test only: leave the hosted match after S seconds, host again G seconds later and create a new code. Args: S [G]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Rehost));

static FAutoConsoleCommandWithWorldAndArgs WritePuidCmd(TEXT("rixe.test.writepuid"),
	TEXT("Test only: after EOS login, write the local product user id to Saved/Logs/rixe_puid.txt."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&WritePuid));

static FAutoConsoleCommandWithWorldAndArgs InviteCmd(TEXT("rixe.test.invite"),
	TEXT("Test only: host, once its code exists, invites the player whose id is in Saved/Logs/rixe_puid.txt."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Invite));

static FAutoConsoleCommandWithWorldAndArgs AcceptCmd(TEXT("rixe.test.accept"),
	TEXT("Test only: wait for an invitation and accept it."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Accept));

static FAutoConsoleCommandWithWorldAndArgs ChatCmd(TEXT("rixe.test.chat"),
	TEXT("Test only: after EOS login (+ optional delay in s), run a chat command such as /epic or /amis and log the result. Args: [delay] /command ..."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Chat));

static FAutoConsoleCommandWithWorldAndArgs WhenPlayerCmd(TEXT("rixe.test.whenplayer"),
	TEXT("Test only: host, once the remote player NAME has a pawn, run a chat command. Args: NAME /command ..."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&WhenPlayer));

static FAutoConsoleCommandWithWorldAndArgs HostCmd(TEXT("rixe.test.host"),
	TEXT("Test only: after EOS login, reopen the current map as a listen server, create a private code and write it to Saved/Logs/rixe_code.txt. Args: [minutes]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Host));

static FAutoConsoleCommandWithWorldAndArgs JoinCmd(TEXT("rixe.test.join"),
	TEXT("Test only: after EOS login, join with a private code. Args: CODE | file (read Saved/Logs/rixe_code.txt)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Join));
}
#endif
