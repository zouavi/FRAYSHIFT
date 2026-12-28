// RIXE audio output check, see RixeAudioOutput.h.
#include "RixeAudioOutput.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsPlatformMisc.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogRixeAudioOutput, Log, All);

namespace RixeAudioOutputImpl
{
	/** Volume and mute of a device as Windows shows them. Reads only. Returns -1 when unknown. */
	float SystemLevel(const FString& Id, bool& bOutMuted)
	{
		bOutMuted = false;
		float Level = -1.f;
#if PLATFORM_WINDOWS
		if (!FWindowsPlatformMisc::CoInitialize())
		{
			return Level;
		}
		IMMDeviceEnumerator* Enumerator = nullptr;
		IMMDevice* Device = nullptr;
		IAudioEndpointVolume* Volume = nullptr;
		if (SUCCEEDED(::CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&Enumerator)))
			&& SUCCEEDED(Id.IsEmpty() ? Enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &Device) : Enumerator->GetDevice(*Id, &Device))
			&& SUCCEEDED(Device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&Volume))))
		{
			float Scalar = 0.f;
			::BOOL Muted = 0;
			if (SUCCEEDED(Volume->GetMasterVolumeLevelScalar(&Scalar)) && SUCCEEDED(Volume->GetMute(&Muted)))
			{
				Level = Scalar;
				bOutMuted = Muted != 0;
			}
		}
		if (Volume) { Volume->Release(); }
		if (Device) { Device->Release(); }
		if (Enumerator) { Enumerator->Release(); }
		FWindowsPlatformMisc::CoUninitialize();
#endif
		return Level;
	}
}

TArray<int16> URixeAudioOutput::TestSamples(ERixeOutputSide Side)
{
	const int32 Notes = Side == ERixeOutputSide::Left ? 1 : Side == ERixeOutputSide::Right ? 2 : 3;
	const float Pitch = Side == ERixeOutputSide::Left ? 440.f : Side == ERixeOutputSide::Right ? 660.f : 550.f;
	const int32 NoteFrames = TestSampleRate * 3 / 10;
	const int32 GapFrames = TestSampleRate / 10;
	const int32 FadeFrames = TestSampleRate / 100;
	TArray<int16> Samples;
	Samples.SetNumZeroed(2 * Notes * (NoteFrames + GapFrames));
	for (int32 Note = 0; Note < Notes; ++Note)
	{
		for (int32 i = 0; i < NoteFrames; ++i)
		{
			const float Fade = FMath::Clamp(static_cast<float>(FMath::Min(i, NoteFrames - 1 - i)) / FadeFrames, 0.f, 1.f);
			const int16 Value = static_cast<int16>(8000.f * Fade * FMath::Sin(2.f * PI * Pitch * i / TestSampleRate));
			const int32 Frame = Note * (NoteFrames + GapFrames) + i;
			Samples[2 * Frame] = Side == ERixeOutputSide::Right ? 0 : Value;
			Samples[2 * Frame + 1] = Side == ERixeOutputSide::Left ? 0 : Value;
		}
	}
	return Samples;
}

FString URixeAudioOutput::Describe(ERixeOutputSide Side, int32 Channels, float Level, bool bMuted)
{
	if (bMuted)
	{
		return NSLOCTEXT("RixeAudioOutput", "LabelThisOutputIsMutedInWindowsUnmute26", "Cette sortie est coupée dans Windows : réactivez le son pour entendre le test.").ToString();
	}
	if (Level >= 0.f && Level < 0.005f)
	{
		return NSLOCTEXT("RixeAudioOutput", "LabelWindowsVolumeIsZeroForThisOutput27", "Le volume de cette sortie est à zéro dans Windows.").ToString();
	}
	FString Text = Side == ERixeOutputSide::Left ? NSLOCTEXT("RixeAudioOutput", "LabelOneLowToneOnTheLeft28", "Une note grave à gauche.").ToString()
		: Side == ERixeOutputSide::Right ? NSLOCTEXT("RixeAudioOutput", "LabelTwoHighTonesOnTheRight29", "Deux notes aiguës à droite.").ToString() : NSLOCTEXT("RixeAudioOutput", "LabelThreeTonesOnBothSides30", "Trois notes des deux côtés.").ToString();
	if (Channels == 1)
	{
		Text += NSLOCTEXT("RixeAudioOutput", "LabelMonoOutputLeftAndRightCannotBeDi31", " Cette sortie n'a qu'un canal : la gauche et la droite ne peuvent pas être distinguées.").ToString();
	}
	if (Level >= 0.f)
	{
		Text += FString::Format(*NSLOCTEXT("RixeAudioOutput", "LabelWindowsVolume032", " Volume Windows : {0} %.").ToString(), {FString::FromInt(FMath::RoundToInt(Level * 100.f))});
	}
	return Text + NSLOCTEXT("RixeAudioOutput", "LabelNoSoundCheckTheOutputAndMasterVo33", " Rien entendu ? Vérifiez la sortie choisie et le volume général du jeu.").ToString();
}

FString URixeAudioOutput::NextId(const TArray<FAudioOutputDeviceInfo>& Known, const FString& Current)
{
	const int32 Index = Current.IsEmpty() ? INDEX_NONE : Known.IndexOfByPredicate([&Current](const FAudioOutputDeviceInfo& D) { return D.DeviceId == Current; });
	if (!Current.IsEmpty() && Index == INDEX_NONE)
	{
		return FString();	// unplugged meanwhile
	}
	return Known.IsValidIndex(Index + 1) ? Known[Index + 1].DeviceId : FString();
}

void URixeAudioOutput::Refresh()
{
	FOnAudioOutputDevicesObtained Done;
	Done.BindDynamic(this, &URixeAudioOutput::OnDevices);
	UAudioMixerBlueprintLibrary::GetAvailableAudioOutputDevices(this, Done);
}

void URixeAudioOutput::OnDevices(const TArray<FAudioOutputDeviceInfo>& Found)
{
	Devices = Found;
	bAsked = true;
	UE_LOG(LogRixeAudioOutput, Log, TEXT("[RIXE Audio] output devices: %d"), Devices.Num());
	if (Devices.IsEmpty())
	{
		Status = NSLOCTEXT("RixeAudioOutput", "LabelNoAudioDeviceFoundYouCanPlayWith34", "Aucune sortie audio trouvée. Le jeu reste jouable sans son.").ToString();
	}
	else if (!ChosenId.IsEmpty() && !Devices.ContainsByPredicate([this](const FAudioOutputDeviceInfo& D) { return D.DeviceId == ChosenId; }))
	{
		Swap(FString());
		Status = NSLOCTEXT("RixeAudioOutput", "LabelDeviceUnavailableUsingTheWindows35", "La sortie choisie n'est plus disponible : retour à la sortie par défaut de Windows.").ToString();
	}
}

void URixeAudioOutput::NextDevice()
{
	Swap(NextId(Devices, ChosenId));
	Refresh();	// a headset plugged in meanwhile is in the list at the next press
}

void URixeAudioOutput::Swap(const FString& Id)
{
	Stop();
	ChosenId = Id;
	Status = NSLOCTEXT("RixeAudioOutput", "LabelSwitchingOutput36", "Changement de sortie...").ToString();
	FOnCompletedDeviceSwap Done;
	Done.BindDynamic(this, &URixeAudioOutput::OnSwapped);
	UAudioMixerBlueprintLibrary::SwapAudioOutputDevice(this, Id, Done);
}

void URixeAudioOutput::OnSwapped(const FSwapAudioOutputResult& Result)
{
	const bool bOk = Result.Result == ESwapAudioOutputDeviceResultState::Success;
	UE_LOG(LogRixeAudioOutput, Log, TEXT("[RIXE Audio] output change %s (%s)"), bOk ? TEXT("accepted") : TEXT("refused"),
		Result.RequestedDeviceId.IsEmpty() ? TEXT("default") : TEXT("chosen device"));
	if (Result.RequestedDeviceId != ChosenId)
	{
		return;	// a newer request is on its way
	}
	if (bOk)
	{
		Status = NSLOCTEXT("RixeAudioOutput", "LabelOutputChangedForThisSessionOnlyR38", "Sortie changée pour le jeu seulement, jusqu'à sa fermeture. Lancez un test.").ToString();
	}
	else
	{
		// The label would name a device that does not play.
		ChosenId = Devices.ContainsByPredicate([&Result](const FAudioOutputDeviceInfo& D) { return D.DeviceId == Result.CurrentDeviceId && !D.bIsSystemDefault; })
			? Result.CurrentDeviceId : FString();
		Status = NSLOCTEXT("RixeAudioOutput", "LabelCannotUseThisDeviceTryAgainShort39", "Cette sortie n'a pas pu être utilisée. Réessayez dans un instant.").ToString();
	}
}

void URixeAudioOutput::PlayTest(ERixeOutputSide Side)
{
	Stop();
	if (bAsked && Devices.IsEmpty())
	{
		Status = NSLOCTEXT("RixeAudioOutput", "LabelNoAudioDeviceFoundYouCanPlayWith34", "Aucune sortie audio trouvée. Le jeu reste jouable sans son.").ToString();
		Refresh();
		return;
	}
	const FAudioOutputDeviceInfo* Device = Devices.FindByPredicate([this](const FAudioOutputDeviceInfo& D)
		{ return ChosenId.IsEmpty() ? D.bIsSystemDefault != 0 : D.DeviceId == ChosenId; });
	bool bMuted = false;
	const float Level = RixeAudioOutputImpl::SystemLevel(ChosenId, bMuted);
	Status = Describe(Side, Device ? Device->NumChannels : 2, Level, bMuted);

	const TArray<int16> Samples = TestSamples(Side);
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(TestSampleRate);
	Wave->NumChannels = 2;
	Wave->Duration = Samples.Num() / (2.f * TestSampleRate);
	Wave->bLooping = false;
	Wave->SoundGroup = SOUNDGROUP_Effects;
	Wave->Priority = 2.f;
	Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * sizeof(int16));
	Voice = UGameplayStatics::SpawnSound2D(this, Wave);
	UE_LOG(LogRixeAudioOutput, Log, TEXT("[RIXE Audio] output test side=%d voice=%d channels=%d level=%.2f muted=%d"),
		static_cast<int32>(Side), Voice != nullptr, Device ? Device->NumChannels : 0, Level, bMuted);
	if (!Voice)
	{
		Status = NSLOCTEXT("RixeAudioOutput", "LabelTestUnavailableWhileGameAudioIsO40", "Le test n'a pas pu être joué : le son du jeu est désactivé.").ToString();
	}
	Refresh();	// says so if the device was unplugged
}

void URixeAudioOutput::Stop()
{
	// A procedural wave never ends by itself; the voice is silent after the notes and stops here or with the level.
	if (IsValid(Voice))
	{
		Voice->Stop();
	}
	Voice = nullptr;
}

FString URixeAudioOutput::GetDeviceLabel() const
{
	const FAudioOutputDeviceInfo* Device = Devices.FindByPredicate([this](const FAudioOutputDeviceInfo& D)
		{ return ChosenId.IsEmpty() ? D.bIsSystemDefault != 0 : D.DeviceId == ChosenId; });
	if (ChosenId.IsEmpty())
	{
		return Device ? FString::Format(*NSLOCTEXT("RixeAudioOutput", "LabelOutputWindowsDefault041", "Sortie : par défaut de Windows ({0})").ToString(), {Device->Name}) : NSLOCTEXT("RixeAudioOutput", "LabelOutputWindowsDefault42", "Sortie : par défaut de Windows").ToString();
	}
	return FString::Format(*NSLOCTEXT("RixeAudioOutput", "LabelOutput0756", "Sortie : {0}").ToString(), {FString(Device ? *Device->Name : *NSLOCTEXT("RixeAudioOutput", "Unavailable", "indisponible").ToString())});
}
