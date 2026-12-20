#include "PreRTS.h"

#include "GameNetwork/GenOnline/GenOnlineReleaseBuild.h"

#include "Common/GlobalData.h"
#include "GameNetwork/GenOnline/GenOnlineDefines.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/HTTP/HTTPManager.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeRest.h"

#include <map>
#include <optional>
#include <string>

static std::optional<uint32_t> s_executableCRC;

#if defined(__APPLE__)
// The first answer after a release waits for the service to download that release.
static constexpr int RELEASE_BUILD_TIMEOUT_MS = 15000;

static void ApplyReleaseBuildAnswer(const GenOnlineRealtime::RestOutcome& outcome)
{
	GenOnlineRealtime::ReleaseBuildResponse answer;
	if (!outcome.Data(answer))
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[ReleaseBuild] The service named no release build (status %d, error '%s'), the exe CRC stays %u",
			outcome.status, outcome.error.code.c_str(), TheGlobalData->m_exeCRC);
		return;
	}

	s_executableCRC = answer.crc;
	TheWritableGlobalData->refreshExeCRC();
	NetworkLog(ELogVerbosity::LOG_RELEASE, "[ReleaseBuild] %s of %lld bytes has CRC %u and SHA-256 %s, the exe CRC is now %u",
		answer.file_name.c_str(), static_cast<long long>(answer.size), answer.crc, answer.sha256.c_str(), TheGlobalData->m_exeCRC);
}

static void SendReleaseBuildRequest(GenOnlineRealtimeBridge::HTTPDoneCallback fnAnswer)
{
	GenOnlineServicesManager* manager = GenOnlineServicesManager::GetInstance();
	if (manager == nullptr || manager->GetHTTPManager() == nullptr)
	{
		fnAnswer(false, 0, std::string(), nullptr);
		return;
	}

	const std::string strURI = GenOnlineServicesManager::GetAPIEndpoint("") + GenOnlineRealtime::RestReleaseBuildPath(GENONLINE_CLIENT_ID);
	std::map<std::string, std::string> mapHeaders;
	manager->GetHTTPManager()->SendGETRequest(strURI.c_str(), EIPProtocolVersion::DONT_CARE, mapHeaders, fnAnswer, nullptr, RELEASE_BUILD_TIMEOUT_MS);
}

void GenOnlineReleaseBuild::Fetch(std::function<void()> fnDone)
{
	GenOnlineServicesManager* owner = GenOnlineServicesManager::GetInstance();
	GenOnlineRealtimeBridge::SendWithStandbyRetry("GET /api/v1/release_build",
		SendReleaseBuildRequest,
		[fnDone](bool bSuccess, int statusCode, std::string strBody, HTTPRequest*)
		{
			ApplyReleaseBuildAnswer(GenOnlineRealtime::MakeRestOutcome(bSuccess, statusCode, strBody));
			fnDone();
		},
		[owner]()
		{
			return GenOnlineServicesManager::GetInstance() == owner;
		});
}
#else
void GenOnlineReleaseBuild::Fetch(std::function<void()> fnDone)
{
	fnDone();
}
#endif

bool GenOnlineReleaseBuild::GetExecutableCRC(uint32_t& crc)
{
	if (!s_executableCRC.has_value())
	{
		return false;
	}

	crc = *s_executableCRC;
	return true;
}
