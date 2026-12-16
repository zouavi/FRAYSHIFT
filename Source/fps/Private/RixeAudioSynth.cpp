// RIXE sound effects: the synthesizer. A sound is a few layers (filtered noise, sine or square sweeps), each
// with its own start, length, level and decay.
#include "RixeAudioSynth.h"

#include "Math/RandomStream.h"

namespace
{
	enum class EWave : uint8 { Noise, Sine, Square };

	struct FLayer
	{
		EWave Wave;
		float Start;	// seconds
		float Length;	// seconds
		float Freq0;	// tone: start frequency; noise: low-pass cutoff
		float Freq1;	// value reached at the end of the layer
		float Level;	// 0..1
		float Decay;	// exponential decay rate, 1/s
	};

	// Gun shots: a bright crack, a body of low-passed noise and a falling thump. Each family differs by its
	// length, brightness and weight.
	TArray<FLayer> Shot(float Length, float Crack, float Body, float Thump, float Weight)
	{
		return {
			{ EWave::Noise, 0.f, Length * 0.25f, Crack, Crack * 0.6f, 0.55f, 40.f },
			{ EWave::Noise, 0.f, Length, Body, Body * 0.25f, 0.60f * Weight, 6.f / Length },
			{ EWave::Sine, 0.f, Length * 0.7f, Thump, Thump * 0.4f, 0.55f * Weight, 5.f / Length },
		};
	}

	/** A short mechanical knock. */
	void Click(TArray<FLayer>& L, float At, float Cutoff, float Tone, float Level)
	{
		L.Add({ EWave::Noise, At, 0.025f, Cutoff, Cutoff * 0.5f, Level, 120.f });
		L.Add({ EWave::Sine, At, 0.040f, Tone, Tone * 0.8f, Level * 0.6f, 90.f });
	}

	void Note(TArray<FLayer>& L, float At, float Length, float Freq, float Level, EWave Wave = EWave::Sine)
	{
		L.Add({ Wave, At, Length, Freq, Freq, Level, 3.5f / Length });
	}

	TArray<FLayer> Layers(ERixeSound Sound)
	{
		TArray<FLayer> L;
		switch (Sound)
		{
		case ERixeSound::ShotPistol:	return Shot(0.16f, 9000.f, 2600.f, 190.f, 0.80f);
		case ERixeSound::ShotRevolver:	return Shot(0.30f, 8000.f, 2000.f, 140.f, 1.00f);
		case ERixeSound::ShotAR:		return Shot(0.18f, 10000.f, 3200.f, 160.f, 0.90f);
		case ERixeSound::ShotSMG:		return Shot(0.11f, 11000.f, 4200.f, 230.f, 0.70f);
		case ERixeSound::ShotLMG:		return Shot(0.22f, 7000.f, 1900.f, 110.f, 1.00f);
		case ERixeSound::ShotDMR:		return Shot(0.34f, 12000.f, 2600.f, 125.f, 0.95f);
		case ERixeSound::ShotSniper:	return Shot(0.60f, 13000.f, 1600.f, 85.f, 1.00f);
		case ERixeSound::ShotShotgun:	return Shot(0.42f, 6000.f, 1300.f, 70.f, 1.10f);
		case ERixeSound::ShotLauncher:
			L.Add({ EWave::Sine, 0.f, 0.30f, 180.f, 60.f, 0.80f, 12.f });
			L.Add({ EWave::Noise, 0.f, 0.22f, 1400.f, 300.f, 0.50f, 16.f });
			return L;
		case ERixeSound::ReloadStart:
			Click(L, 0.00f, 3500.f, 420.f, 0.6f);
			L.Add({ EWave::Noise, 0.05f, 0.16f, 900.f, 2500.f, 0.20f, 8.f });
			Click(L, 0.22f, 2500.f, 300.f, 0.5f);
			return L;
		case ERixeSound::ReloadEnd:
			Click(L, 0.00f, 3000.f, 360.f, 0.6f);
			Click(L, 0.09f, 6000.f, 720.f, 0.8f);
			return L;
		case ERixeSound::EmptyClick:
			Click(L, 0.00f, 7000.f, 1500.f, 0.6f);
			return L;
		case ERixeSound::WeaponSwap:
			L.Add({ EWave::Noise, 0.00f, 0.12f, 700.f, 3000.f, 0.30f, 6.f });
			Click(L, 0.11f, 4000.f, 500.f, 0.5f);
			return L;
		case ERixeSound::Pickup:
			Note(L, 0.00f, 0.09f, 660.f, 0.35f);
			Note(L, 0.07f, 0.14f, 990.f, 0.35f);
			return L;
		case ERixeSound::HitBody:
			L.Add({ EWave::Sine, 0.f, 0.070f, 1250.f, 1000.f, 0.55f, 45.f });
			L.Add({ EWave::Noise, 0.f, 0.012f, 8000.f, 8000.f, 0.35f, 100.f });
			return L;
		case ERixeSound::HitHead:
			L.Add({ EWave::Sine, 0.f, 0.130f, 1900.f, 1850.f, 0.50f, 26.f });
			L.Add({ EWave::Sine, 0.f, 0.130f, 2850.f, 2800.f, 0.30f, 30.f });
			L.Add({ EWave::Noise, 0.f, 0.012f, 10000.f, 10000.f, 0.35f, 100.f });
			return L;
		case ERixeSound::Elimination:
			Note(L, 0.00f, 0.10f, 784.f, 0.40f, EWave::Square);
			Note(L, 0.08f, 0.26f, 1175.f, 0.40f, EWave::Square);
			Note(L, 0.08f, 0.26f, 1568.f, 0.25f);
			return L;
		case ERixeSound::DamageTaken:
			L.Add({ EWave::Sine, 0.f, 0.16f, 150.f, 60.f, 0.75f, 18.f });
			L.Add({ EWave::Noise, 0.f, 0.09f, 1100.f, 400.f, 0.45f, 30.f });
			return L;
		case ERixeSound::Death:
			L.Add({ EWave::Sine, 0.f, 0.80f, 300.f, 55.f, 0.60f, 3.f });
			L.Add({ EWave::Noise, 0.f, 0.60f, 1500.f, 120.f, 0.30f, 5.f });
			return L;
		case ERixeSound::OtherDeath:
			L.Add({ EWave::Sine, 0.f, 0.30f, 120.f, 50.f, 0.60f, 10.f });
			L.Add({ EWave::Noise, 0.03f, 0.25f, 900.f, 200.f, 0.40f, 12.f });
			return L;
		case ERixeSound::Respawn:
			L.Add({ EWave::Sine, 0.f, 0.45f, 220.f, 880.f, 0.30f, 4.f });
			Note(L, 0.28f, 0.30f, 1320.f, 0.20f);
			return L;
		case ERixeSound::Footstep:
			L.Add({ EWave::Noise, 0.f, 0.09f, 700.f, 250.f, 0.55f, 40.f });
			L.Add({ EWave::Sine, 0.f, 0.07f, 110.f, 70.f, 0.35f, 40.f });
			return L;
		case ERixeSound::Jump:
			L.Add({ EWave::Noise, 0.f, 0.14f, 500.f, 1800.f, 0.30f, 14.f });
			return L;
		case ERixeSound::Land:
			L.Add({ EWave::Noise, 0.f, 0.16f, 900.f, 200.f, 0.60f, 22.f });
			L.Add({ EWave::Sine, 0.f, 0.16f, 95.f, 50.f, 0.60f, 18.f });
			return L;
		case ERixeSound::Slide:
			L.Add({ EWave::Noise, 0.f, 0.55f, 2200.f, 600.f, 0.35f, 3.f });
			return L;
		case ERixeSound::Mantle:
			L.Add({ EWave::Noise, 0.f, 0.18f, 800.f, 1600.f, 0.30f, 10.f });
			L.Add({ EWave::Noise, 0.20f, 0.14f, 700.f, 250.f, 0.45f, 20.f });
			return L;
		case ERixeSound::DoorOpen:
			L.Add({ EWave::Square, 0.f, 0.25f, 90.f, 150.f, 0.12f, 4.f });
			L.Add({ EWave::Noise, 0.f, 0.28f, 1200.f, 2400.f, 0.30f, 6.f });
			Click(L, 0.00f, 3000.f, 260.f, 0.5f);
			return L;
		case ERixeSound::DoorClose:
			L.Add({ EWave::Noise, 0.f, 0.22f, 2000.f, 900.f, 0.25f, 6.f });
			L.Add({ EWave::Sine, 0.21f, 0.20f, 100.f, 55.f, 0.70f, 20.f });
			Click(L, 0.21f, 2500.f, 220.f, 0.6f);
			return L;
		case ERixeSound::Impact:
			L.Add({ EWave::Noise, 0.f, 0.06f, 5000.f, 1500.f, 0.40f, 60.f });
			return L;
		case ERixeSound::Explosion:
			L.Add({ EWave::Noise, 0.f, 1.10f, 2500.f, 90.f, 0.80f, 3.5f });
			L.Add({ EWave::Sine, 0.f, 0.80f, 80.f, 30.f, 0.80f, 4.f });
			return L;
		case ERixeSound::MatchStart:
			Note(L, 0.00f, 0.18f, 523.f, 0.35f);
			Note(L, 0.16f, 0.18f, 659.f, 0.35f);
			Note(L, 0.32f, 0.45f, 784.f, 0.40f);
			return L;
		case ERixeSound::CountdownTick:
			Note(L, 0.00f, 0.09f, 880.f, 0.35f);
			return L;
		case ERixeSound::MatchWin:
			Note(L, 0.00f, 0.18f, 523.f, 0.35f);
			Note(L, 0.15f, 0.18f, 659.f, 0.35f);
			Note(L, 0.30f, 0.18f, 784.f, 0.35f);
			Note(L, 0.45f, 0.70f, 1047.f, 0.40f);
			Note(L, 0.45f, 0.70f, 659.f, 0.25f);
			return L;
		case ERixeSound::MatchLose:
			Note(L, 0.00f, 0.28f, 392.f, 0.35f);
			Note(L, 0.24f, 0.28f, 330.f, 0.35f);
			Note(L, 0.48f, 0.75f, 262.f, 0.40f);
			return L;
		case ERixeSound::MatchDraw:
			Note(L, 0.00f, 0.25f, 523.f, 0.35f);
			Note(L, 0.25f, 0.60f, 523.f, 0.35f);
			return L;
		case ERixeSound::UiClick:
			L.Add({ EWave::Sine, 0.f, 0.035f, 1400.f, 1100.f, 0.35f, 90.f });
			return L;
		case ERixeSound::ChatMessage:
			Note(L, 0.00f, 0.08f, 1047.f, 0.22f);
			Note(L, 0.06f, 0.10f, 1319.f, 0.18f);
			return L;
		case ERixeSound::HitBodyB:		// a dry tick
			L.Add({ EWave::Noise, 0.f, 0.025f, 6500.f, 3000.f, 0.75f, 110.f });
			L.Add({ EWave::Sine, 0.f, 0.040f, 620.f, 520.f, 0.35f, 70.f });
			return L;
		case ERixeSound::HitBodyC:		// a soft knock
			L.Add({ EWave::Sine, 0.f, 0.090f, 520.f, 430.f, 0.65f, 32.f });
			return L;
		case ERixeSound::HitHeadB:		// a small bell
			L.Add({ EWave::Sine, 0.f, 0.200f, 2350.f, 2340.f, 0.45f, 18.f });
			L.Add({ EWave::Sine, 0.f, 0.200f, 3530.f, 3520.f, 0.20f, 22.f });
			return L;
		case ERixeSound::HitHeadC:
			Note(L, 0.00f, 0.05f, 1760.f, 0.45f, EWave::Square);
			Note(L, 0.04f, 0.09f, 2637.f, 0.40f);
			return L;
		case ERixeSound::EliminationB:	// three rising notes
			Note(L, 0.00f, 0.09f, 659.f, 0.35f);
			Note(L, 0.07f, 0.09f, 880.f, 0.35f);
			Note(L, 0.14f, 0.25f, 1319.f, 0.40f);
			return L;
		case ERixeSound::EliminationC:	// a low drum
			L.Add({ EWave::Sine, 0.f, 0.28f, 210.f, 70.f, 0.75f, 9.f });
			L.Add({ EWave::Noise, 0.f, 0.05f, 4000.f, 1500.f, 0.45f, 60.f });
			Note(L, 0.09f, 0.18f, 988.f, 0.25f);
			return L;
		case ERixeSound::DamageTakenB:
			L.Add({ EWave::Noise, 0.f, 0.14f, 700.f, 200.f, 0.80f, 24.f });
			return L;
		case ERixeSound::DamageTakenC:
			L.Add({ EWave::Square, 0.f, 0.12f, 130.f, 80.f, 0.45f, 20.f });
			L.Add({ EWave::Sine, 0.f, 0.18f, 90.f, 55.f, 0.55f, 16.f });
			return L;
		default:
			return L;
		}
	}
}

TArray<int16> RixeAudioSynth::Render(ERixeSound Sound)
{
	const TArray<FLayer> All = Layers(Sound);
	float Total = 0.f;
	for (const FLayer& L : All)
	{
		Total = FMath::Max(Total, L.Start + L.Length);
	}
	const int32 Num = FMath::CeilToInt32(Total * SampleRate);
	TArray<float> Mix;
	Mix.SetNumZeroed(Num);

	FRandomStream Random(1000 + static_cast<int32>(Sound));
	for (const FLayer& L : All)
	{
		const int32 First = FMath::FloorToInt32(L.Start * SampleRate);
		const int32 Count = FMath::Min(Num - First, FMath::FloorToInt32(L.Length * SampleRate));
		double Phase = 0.0;
		float Low = 0.f;
		for (int32 i = 0; i < Count; ++i)
		{
			const float T = static_cast<float>(i) / SampleRate;
			const float Alpha = T / L.Length;
			const float Freq = FMath::Lerp(L.Freq0, L.Freq1, Alpha);
			float Value;
			if (L.Wave == EWave::Noise)
			{
				const float Coeff = 1.f - FMath::Exp(-2.f * PI * Freq / SampleRate);
				Low += Coeff * (Random.FRandRange(-1.f, 1.f) - Low);
				Value = Low;
			}
			else
			{
				Phase += 2.0 * PI * Freq / SampleRate;
				const float S = static_cast<float>(FMath::Sin(Phase));
				Value = L.Wave == EWave::Sine ? S : (S >= 0.f ? 0.5f : -0.5f);
			}
			// 1 ms attack and a fade over the last tenth: no clicks at the layer edges.
			const float Envelope = FMath::Exp(-L.Decay * T) * FMath::Min(1.f, T / 0.001f) * FMath::Min(1.f, (1.f - Alpha) / 0.1f);
			Mix[First + i] += Value * Envelope * L.Level;
		}
	}

	TArray<int16> Out;
	Out.SetNumUninitialized(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		// Soft clip, then 90 % of full scale at most.
		Out[i] = static_cast<int16>(FMath::RoundToInt32(FMath::Tanh(Mix[i]) * 0.9f * 32767.f));
	}
	return Out;
}

const TArray<int16>& RixeAudioSynth::Samples(ERixeSound Sound)
{
	check(IsInGameThread() && Sound < ERixeSound::Count);
	static TArray<int16> Kept[static_cast<int32>(ERixeSound::Count)];
	TArray<int16>& Entry = Kept[static_cast<int32>(Sound)];
	if (Entry.IsEmpty())
	{
		Entry = Render(Sound);
	}
	return Entry;
}

const TCHAR* RixeAudioSynth::Name(ERixeSound Sound)
{
	static const TCHAR* const Names[] = {
		TEXT("None"), TEXT("ShotPistol"), TEXT("ShotRevolver"), TEXT("ShotAR"), TEXT("ShotSMG"), TEXT("ShotLMG"),
		TEXT("ShotDMR"), TEXT("ShotSniper"), TEXT("ShotShotgun"), TEXT("ShotLauncher"), TEXT("ReloadStart"), TEXT("ReloadEnd"),
		TEXT("EmptyClick"), TEXT("WeaponSwap"), TEXT("Pickup"), TEXT("HitBody"), TEXT("HitHead"),
		TEXT("Elimination"), TEXT("DamageTaken"), TEXT("Death"), TEXT("OtherDeath"), TEXT("Respawn"),
		TEXT("Footstep"), TEXT("Jump"), TEXT("Land"), TEXT("Slide"), TEXT("Mantle"), TEXT("DoorOpen"),
		TEXT("DoorClose"), TEXT("Impact"), TEXT("Explosion"), TEXT("MatchStart"), TEXT("CountdownTick"),
		TEXT("MatchWin"), TEXT("MatchLose"), TEXT("MatchDraw"), TEXT("UiClick"), TEXT("ChatMessage"), TEXT("HitBodyB"),
		TEXT("HitBodyC"), TEXT("HitHeadB"), TEXT("HitHeadC"), TEXT("EliminationB"), TEXT("EliminationC"),
		TEXT("DamageTakenB"), TEXT("DamageTakenC") };
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(ERixeSound::Count), "one name per sound");
	return Sound < ERixeSound::Count ? Names[static_cast<int32>(Sound)] : TEXT("?");
}
