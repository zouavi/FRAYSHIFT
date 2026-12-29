#pragma once

#include <cmath>

namespace RixeLobby
{
	// Per viewport, never synchronized with the world clock or another player.
	struct FMotion
	{
		double Phase = 0;
		bool bPaused = false;

		double Slide(double Delta, bool bPerformance)
		{
			if (!bPaused && !bPerformance && Delta > 0)
				Phase = std::fmod(Phase + (Delta > 0.1 ? 0.1 : Delta), 48.0);
			return 42.0 * std::sin(Phase * (6.283185307179586 / 48.0));
		}
	};

	struct FPlace { double Side, Depth; };

	// Local player in front. Stagger the other rows to keep faces apart in projection.
	inline FPlace Formation(int Index)
	{
		if (Index == 0) return {0, 0};
		if (Index <= 2) return {Index == 1 ? -100. : 100., 90};
		if (Index <= 6) return {-237. + 126. * (Index - 3), 210};
		return {-340. + 143. * (Index - 7), 340};
	}

	inline bool CanLaunch(int Members, int Ready, bool bLaunching)
	{
		return !bLaunching && Members > 0 && Members == Ready;
	}
}
