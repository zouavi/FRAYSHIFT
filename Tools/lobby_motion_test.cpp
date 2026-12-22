// g++ -std=c++17 Tools/lobby_motion_test.cpp -o /tmp/lobby_motion && /tmp/lobby_motion
#include "../Source/fps/Public/RixeLobbyMotion.h"
#include <cassert>

int main()
{
	using namespace RixeLobby;
	// The first three slots are the labelled foreground. Keep 12 distinct positions.
	for (int i = 0; i < 12; ++i)
	{
		auto slot = Formation(i);
		assert(slot.Depth >= 0);
		for (int j = 0; j < i; ++j)
		{
			auto other = Formation(j);
			assert(std::hypot(slot.Side - other.Side, slot.Depth - other.Depth) > 85);
		}
	}
	assert(Formation(0).Side == 0 && Formation(0).Depth == 0);
	assert(Formation(1).Side == -Formation(2).Side);
	FMotion local, guest;
	for (int i = 0; i < 360; ++i) local.Slide(1./60, false);
	const double frame = local.Slide(0, false);
	assert(frame > 29 && frame < 30);
	local.bPaused = true;
	for (int i = 0; i < 720; ++i)
	{
		assert(local.Slide(1./60, false) == frame);
		guest.Slide(1./60, false);
	}
	assert(std::abs(guest.Slide(0, false) - 42) < 1e-8);
	local.bPaused = false;
	assert(local.Slide(120, true) == frame);
	assert(local.Slide(1./60, false) > frame);
	for (int i = 0; i < 2160; ++i) guest.Slide(1./60, false);
	assert(std::abs(guest.Slide(0, false)) < 1e-8);
	assert(!CanLaunch(0, 0, false));
	assert(!CanLaunch(3, 2, false));
	assert(CanLaunch(3, 3, false));
	assert(!CanLaunch(3, 3, true));
}
