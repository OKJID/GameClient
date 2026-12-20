#pragma once

#include <cstdint>
#include <functional>

// A build for another platform starts its exe CRC from the Windows release executable, so it joins the lobbies of the Windows players.
namespace GenOnlineReleaseBuild
{
	void Fetch(std::function<void()> fnDone);
	bool GetExecutableCRC(uint32_t& crc);
}
