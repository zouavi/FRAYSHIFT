#include "RixeTrial.h"
#include "Async/Async.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <commdlg.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace TrialMusic
{
	constexpr int32 MaxBytes = 64*1024*1024;

	// Deliberately narrow PCM subset. Never hand a personal filename to the media framework or log.
	bool Decode(TArray<uint8>& Data, int32& Rate, int32& Channels)
	{
		if (Data.Num()<46 || Data.Num()>MaxBytes) return false;
		auto U16 = [&](int32 N) { return Data[N]+(Data[N+1]<<8); };
		auto U32 = [&](int32 N) { return uint32(U16(N))+(uint32(U16(N+2))<<16); };
		auto Tag = [&](int32 N,const char* S) { return !FMemory::Memcmp(Data.GetData()+N,S,4); };
		if (!Tag(0,"RIFF") || U32(4)!=uint32(Data.Num()-8) || !Tag(8,"WAVE") || !Tag(12,"fmt ") ||
			U32(16)!=16 || U16(20)!=1 || U16(34)!=16) return false;
		Channels = U16(22);
		Rate = U32(24);
		if ((Channels!=1 && Channels!=2) || Rate<8000 || Rate>96000 || U16(32)!=Channels*2 ||
			U32(28)!=uint32(Rate*Channels*2)) return false;
		for (int32 N=36; N<=Data.Num()-8;)
		{
			const uint32 Size = U32(N+4);
			if (Size>uint32(Data.Num()-N-8)) return false;
			if (Tag(N,"data"))
			{
				if (Size<uint32(Rate*Channels) || Size%(Channels*2)) return false;
				Data.SetNum(N+8+Size,EAllowShrinking::No);
				Data.RemoveAt(0,N+8,EAllowShrinking::No);
				return true;
			}
			N += 8+Size+(Size&1);
		}
		return false;
	}

	bool ReadLocal(FString Path,TArray<uint8>& Data)
	{
#if PLATFORM_WINDOWS
		Path.ReplaceInline(TEXT("/"),TEXT("\\"));
		if (Path.Len()<4 || Path.Mid(1,2)!=TEXT(":\\") || Path.Mid(2).Contains(TEXT(":")) ||
			!Path.EndsWith(TEXT(".wav")) || GetDriveTypeW(*Path.Left(3))!=DRIVE_FIXED) return false;
		for (int32 I=3; I<Path.Len(); ++I)
			if (Path[I]=='\\' && (GetFileAttributesW(*Path.Left(I))&FILE_ATTRIBUTE_REPARSE_POINT)) return false;
		HANDLE File = CreateFileW(*Path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
		if (File==INVALID_HANDLE_VALUE) return false;
		WCHAR Final[4096];
		const DWORD Len = GetFinalPathNameByHandleW(File,Final,UE_ARRAY_COUNT(Final),0);
		LARGE_INTEGER Size = {};
		bool Ok = Len>4 && Len<UE_ARRAY_COUNT(Final) && Path.Equals(Final+4,ESearchCase::IgnoreCase) &&
			GetFileSizeEx(File,&Size) && Size.QuadPart>=46 && Size.QuadPart<=MaxBytes;
		if (Ok)
		{
			Data.SetNumUninitialized(int32(Size.QuadPart));
			DWORD Read = 0;
			Ok = ReadFile(File,Data.GetData(),Data.Num(),&Read,nullptr) && Read==DWORD(Data.Num());
		}
		CloseHandle(File);
		return Ok;
#else
		return false;
#endif
	}

	TArray<FString> Pick()
	{
		TArray<FString> Out;
#if PLATFORM_WINDOWS
		FPlatformMisc::CoInitialize();
		WCHAR Buffer[16384] = {};
		OPENFILENAMEW Dialog = {};
		Dialog.lStructSize = sizeof(Dialog);
		Dialog.lpstrFilter = L"WAV PCM 16-bit (64 MiB)\0*.wav\0\0";
		Dialog.lpstrFile = Buffer;
		Dialog.nMaxFile = UE_ARRAY_COUNT(Buffer);
		Dialog.Flags = OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_ALLOWMULTISELECT|OFN_DONTADDTORECENT|OFN_NODEREFERENCELINKS;
		if (GetOpenFileNameW(&Dialog))
		{
			const WCHAR* Item = Buffer+FCString::Strlen(Buffer)+1;
			if (!*Item) Out.Add(Buffer);
			else while (*Item && Out.Num()<32)
			{
				Out.AddUnique(FString(Buffer)+TEXT("\\")+Item);
				Item += FCString::Strlen(Item)+1;
			}
		}
		FPlatformMisc::CoUninitialize();
#endif
		return Out;
	}
}

void ARixeTrial::PlayTrack()
{
	if (Player) Player->Stop();
	Player = nullptr;
	Wave = nullptr;
	Samples.Empty();
	bBusy = true;
	bPaused = bError = false;
	Async(EAsyncExecution::ThreadPool,[Weak=TWeakObjectPtr<ARixeTrial>(this),Path=Tracks[Track],Local=Track!=0]()
	{
		TArray<uint8> Data;
		int32 Rate=0, Channels=0;
		const bool Loaded = Local ? TrialMusic::ReadLocal(Path,Data) :
			FFileHelper::LoadFileToArray(Data,*(FPaths::ProjectContentDir()/TEXT("Trial/Drift.wav")));
		if (!Loaded || !TrialMusic::Decode(Data,Rate,Channels)) Data.Empty();
		AsyncTask(ENamedThreads::GameThread,[Weak,Data=MoveTemp(Data),Rate,Channels]() mutable
		{
			auto* T = Weak.Get();
			if (!T || !T->HasActorBegunPlay()) return;
			T->bBusy = false;
			T->bError = Data.IsEmpty();
			if (T->bError) return;
			T->Samples = MoveTemp(Data);
			T->Wave = NewObject<USoundWaveProcedural>(T);
			T->Wave->SetSampleRate(Rate);
			T->Wave->NumChannels = Channels;
			T->Wave->Duration = INDEFINITELY_LOOPING_DURATION;
			T->Cursor = 0;
			T->FeedAudio();
			T->Player = UGameplayStatics::SpawnSound2D(T,T->Wave,T->Volume,1,0,nullptr,false,false);
			T->bError = !T->Player;
		});
	});
}

void ARixeTrial::UpdateMusic(APlayerController* PC)
{
	if (PC->WasInputKeyJustPressed(EKeys::Down) || PC->WasInputKeyJustPressed(EKeys::Up))
	{
		Volume = FMath::Clamp(Volume+(PC->WasInputKeyJustPressed(EKeys::Down) ? -.1f : .1f),0.f,1.f);
		if (Volume<.01f) Volume=0;
		if (Player) Player->SetVolumeMultiplier(Volume);
	}
	if (bBusy) return;
	if (PC->WasInputKeyJustPressed(EKeys::F7))
	{
		bBusy = true;
		Async(EAsyncExecution::Thread,[Weak=TWeakObjectPtr<ARixeTrial>(this)]()
		{
			auto Paths = TrialMusic::Pick();
			AsyncTask(ENamedThreads::GameThread,[Weak,Paths=MoveTemp(Paths)]()
			{
				auto* T = Weak.Get();
				if (!T || !T->HasActorBegunPlay()) return;
				T->bBusy = false;
				if (Paths.IsEmpty()) return;
				T->Tracks.SetNum(1);
				T->Tracks.Append(Paths);
				T->Track = 1;
				T->PlayTrack();
			});
		});
	}
	else if (PC->WasInputKeyJustPressed(EKeys::F8))
	{
		Track = (Track+1)%Tracks.Num();
		PlayTrack();
	}
	else if (Player && PC->WasInputKeyJustPressed(EKeys::P))
	{
		bPaused = !bPaused;
		Player->SetPaused(bPaused);
	}
	if (Wave && Player && !bPaused) FeedAudio();
}

// Queue bounded chunks even for a long local recording.
void ARixeTrial::FeedAudio()
{
	int32 Left = 384000-Wave->GetAvailableAudioByteCount();
	if (Left<96000) return;
	while (Left>0)
	{
		const int32 N = FMath::Min(Left,Samples.Num()-Cursor);
		Wave->QueueAudio(Samples.GetData()+Cursor,N);
		Cursor = (Cursor+N)%Samples.Num();
		Left -= N;
	}
}


#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrialMusicTest,"RIXE.Trial.Audio",EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FTrialMusicTest::RunTest(const FString&)
{
	TArray<uint8> Bytes = {'R','I','F','F',0xa4,0x3e,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,1,0,0x40,0x1f,0,0,0x80,0x3e,0,0,2,0,16,0,'d','a','t','a',0x80,0x3e,0,0};
	Bytes.AddZeroed(16000);
	int32 Rate=0,Channels=0;
	TArray<uint8> PCM = Bytes;
	TestTrue(TEXT("Synthetic mono PCM"),TrialMusic::Decode(PCM,Rate,Channels) && Rate==8000 && Channels==1 && PCM.Num()==16000);
	Bytes[43]=255;
	TestFalse(TEXT("Reject oversized chunk"),TrialMusic::Decode(Bytes,Rate,Channels));
	Bytes.SetNum(34);
	TestFalse(TEXT("Reject truncation"),TrialMusic::Decode(Bytes,Rate,Channels));
	TestFalse(TEXT("Reject network before opening"),TrialMusic::ReadLocal(TEXT("\\\\invalid\\share\\test.wav"),Bytes));
	return true;
}
#endif
