#include "GameNetwork/GenOnline/GenOnlineMemoryLog.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"

void GenOnlineMemoryLogTick()
{
#if defined(_WIN32)
	static uint64_t s_lastLogMs = 0;
	const uint64_t nowMs = GetTickCount64();
	if (!GenOnlineMemoryLogIsDue(nowMs, s_lastLogMs))
		return;
	s_lastLogMs = nowMs;
	NetworkLog(ELogVerbosity::LOG_RELEASE, "%s", GenOnlineFormatMemoryUse(GenOnlineReadMemoryUse()).c_str());
#endif
}
