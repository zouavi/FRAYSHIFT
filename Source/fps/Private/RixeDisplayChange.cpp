// Display changes that must be confirmed, see RixeDisplayChange.h.
#include "RixeDisplayChange.h"

#include "RixeSaveFile.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"

namespace
{
	const TCHAR* const WindowNames[] = { TEXT("fullscreen"), TEXT("borderless"), TEXT("windowed") };
	constexpr int32 MaxFileBytes = 1024;	// one line, see FRixeDisplayMode::ToString
	static_assert(EWindowMode::Fullscreen == 0 && EWindowMode::WindowedFullscreen == 1 && EWindowMode::Windowed == 2);
}

bool FRixeDisplayMode::IsValid() const
{
	return Window >= EWindowMode::Fullscreen && Window <= EWindowMode::Windowed
		&& Size.X >= 320 && Size.Y >= 200 && Size.X <= 16384 && Size.Y <= 16384;
}

FString FRixeDisplayMode::ToString() const
{
	const int32 Name = FMath::Clamp<int32>(Window, 0, UE_ARRAY_COUNT(WindowNames) - 1);
	return FString::Printf(TEXT("%s %d %d"), WindowNames[Name], Size.X, Size.Y);
}

bool FRixeDisplayMode::FromString(const FString& Text, FRixeDisplayMode& Out)
{
	TArray<FString> Parts;
	Text.ParseIntoArrayWS(Parts);
	if (Parts.Num() != 3 || !Parts[1].IsNumeric() || !Parts[2].IsNumeric())
	{
		return false;
	}
	for (int32 i = 0; i < UE_ARRAY_COUNT(WindowNames); ++i)
	{
		if (Parts[0] == WindowNames[i])
		{
			FRixeDisplayMode Read;
			Read.Window = static_cast<EWindowMode::Type>(i);
			Read.Size = FIntPoint(FCString::Atoi(*Parts[1]), FCString::Atoi(*Parts[2]));
			if (Read.IsValid())
			{
				Out = Read;
				return true;
			}
		}
	}
	return false;
}

FRixeDisplayChange::FRixeDisplayChange(const FString& InPath, FAction InShow, FAction InSave)
	: Path(InPath), Show(MoveTemp(InShow)), Save(MoveTemp(InSave))
{
}

bool FRixeDisplayChange::Try(const FRixeDisplayMode& Working, const FRixeDisplayMode& Wanted, double Now)
{
	if (bWaiting || !Working.IsValid() || !Wanted.IsValid() || !FFileHelper::SaveStringToFile(Working.ToString(), *Path))
	{
		return false;
	}
	Before = Working;
	After = Wanted;
	Deadline = Now + AnswerSeconds;
	bWaiting = true;
	Show(After);
	return true;
}

bool FRixeDisplayChange::Keep()
{
	if (!bWaiting)
	{
		return false;
	}
	bWaiting = false;
	Save(After);
	// If the file cannot be deleted, the next start must put back the kept mode, not the old one.
	FFileHelper::SaveStringToFile(After.ToString(), *Path);
	Forget();
	return true;
}

bool FRixeDisplayChange::Revert()
{
	if (!bWaiting)
	{
		return false;
	}
	bWaiting = false;
	Save(Before);
	Forget();
	return true;
}

bool FRixeDisplayChange::Tick(double Now)
{
	return bWaiting && Now >= Deadline && Revert();
}

bool FRixeDisplayChange::RestoreAfterStop()
{
	FString Text;
	bool bTooLarge = false;
	if (bWaiting || (!RixeSaveFile::ReadText(Path, MaxFileBytes, Text, bTooLarge) && !bTooLarge))
	{
		return false;
	}
	FRixeDisplayMode Working;
	const bool bRead = !bTooLarge && FRixeDisplayMode::FromString(Text, Working);
	if (bRead)
	{
		Save(Working);
	}
	Forget();	// unreadable: the settings keep what they hold, the old mode except for a stop right after the attempt began
	return bRead;
}

int32 FRixeDisplayChange::SecondsLeft(double Now) const
{
	return bWaiting ? FMath::Max(0, FMath::CeilToInt32(Deadline - Now)) : 0;
}

void FRixeDisplayChange::Forget()
{
	IFileManager::Get().Delete(*Path, false, true, true);
}
