#pragma once

// Keep interactive native settings over the private lobby; friends/connect
// use their established higher modal layer (500), controller hint is 1000.
namespace RixeViewportLayers
{
	inline constexpr int PrivateLobby = 200;
	inline constexpr int NativeSettings = 201;
	static_assert(NativeSettings > PrivateLobby, "An interactive settings panel must cover the lobby");
}
