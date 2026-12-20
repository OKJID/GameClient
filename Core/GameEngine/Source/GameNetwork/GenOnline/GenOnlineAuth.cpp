#include "GameNetwork/GenOnline/GenOnlineInterfaces.h"

#include "GameNetwork/GenOnline/HTTP/HTTPManager.h"
#include "GameNetwork/GenOnline/HTTP/HTTPRequest.h"
#include "GameNetwork/GenOnline/GenOnlineModeration.h"
#include "GameNetwork/GenOnline/GenOnlineRealtimeBridge.h"
#include "GameNetwork/GenOnline/Realtime/RealtimeRest.h"
#include "GameNetwork/GenOnline/json.hpp"
#include <algorithm>
#include <chrono>
#include <random>
#include <windows.h>
#include "GameNetwork/GenOnline/CredentialStore.h"
#include "GameNetwork/GenOnline/GenOnlineClientFile.h"
#include "GameNetwork/GenOnline/GenOnlineDefines.h"
#include <filesystem>
#include "GameNetwork/GameSpyOverlay.h"
#include "Common/GameEngine.h"
#include "Common/ArchiveFileSystem.h"
#ifdef __APPLE__
#include "Common/System/NativeFileSystem.h"
#endif
#include "../json.hpp"

#pragma comment(lib, "Crypt32.lib")

#include <curl/curl.h>
#include "GameClient/ClientInstance.h"
#include "GameNetwork/GenOnline/GenOnlineBotRunner.h"

void GenOnlineAuthInterface::GoToDetermineNetworkCaps()
{
	const int loginAttempt = m_loginAttempt;
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Get, GenOnlineRealtime::RestConfigPath(), std::string(), [=](const GenOnlineRealtime::RestOutcome& outcome)
		{
			// GenOnline @bugfix arcticdolphin 09/11/2026 The player cancelled the sign-in while it was finishing.
			if (loginAttempt != m_loginAttempt)
			{
				return;
			}

			try
			{
				GenOnlineRealtime::ConfigResponse config;
				if (!outcome.Data(config))
				{
					throw std::runtime_error("no config");
				}

				GenOnlineServicesManager::GetInstance()->ProcessMOTD(config.motd.c_str());

				ELoginResult loginResult = ELoginResult::Success;

				// WS should be connected by this point
				std::shared_ptr<WebSocket>  pWS = GenOnlineServicesManager::GetWebSocket();
				bool bWSConnected = pWS == nullptr ? false : pWS->IsConnected();
				if (!bWSConnected)
				{
					loginResult = ELoginResult::Failed;
					// GenOnline @bugfix arcticdolphin 09/11/2026 The stage shows the failure, so Cancel is gone while the error box or dialog step is up.
					m_loginStage = ELoginStage::Failed;
				}

				// NOTE: Don't need to get stats here, PopulatePlayerInfoWindows is called as part of going to MP...
				// cache our local stats 
				// 
				// go to next screen
				ClearGSMessageBoxes();

				if (m_cb_LoginPendingCallback != nullptr)
				{
					m_cb_LoginPendingCallback(loginResult);
				}


			}
			catch (...)
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "MOTD: Failed to parse response");

				// if MOTD was bad, still proceed, its a soft error
				GenOnlineServicesManager::GetInstance()->ProcessMOTD("Error retrieving MOTD");

				ELoginResult loginResult = ELoginResult::Success;

				// WS should be connected by this point
				std::shared_ptr<WebSocket>  pWS = GenOnlineServicesManager::GetWebSocket();;
				bool bWSConnected = pWS == nullptr ? false : pWS->IsConnected();
				if (!bWSConnected)
				{
					loginResult = ELoginResult::Failed;
					// GenOnline @bugfix arcticdolphin 09/11/2026 The stage shows the failure, so Cancel is gone while the error box or dialog step is up.
					m_loginStage = ELoginStage::Failed;
				}

				// NOTE: Don't need to get stats here, PopulatePlayerInfoWindows is called as part of going to MP...
				// cache our local stats 
				// 
				// go to next screen
				ClearGSMessageBoxes();

				if (m_cb_LoginPendingCallback != nullptr)
				{
					m_cb_LoginPendingCallback(loginResult);
				}
			}
		});
}

void GenOnlineAuthInterface::RequestSignInToken(const std::string& strProvider, std::function<void(const std::string& strToken)> fnDone)
{
	GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Post, GenOnlineRealtime::RestSignInTokenPath(strProvider), "", [fnDone, strProvider](const GenOnlineRealtime::RestOutcome& outcome)
		{
			GenOnlineRealtime::SignInTokenResponse token;
			if (!outcome.Succeeded() || !outcome.Data(token) || token.token.empty())
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[AC] Sign in token request for %s failed: status %d code %s", strProvider.c_str(), outcome.status, outcome.error.code.c_str());
				fnDone(std::string());
				return;
			}
			// The token is a credential, so only its length and lifetime are logged.
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[AC] Got a sign in token for %s (%zu chars, %d s)", strProvider.c_str(), token.token.size(), token.expires_in);
			fnDone(token.token);
		});
}

void GenOnlineAuthInterface::SendMiddlewareToken(const std::string& strProvider, const std::string& strProof)
{
    // login
    GenOnlineRealtime::LinkAccountBody body;
    body.proof = strProof;

    GenOnlineRealtimeBridge::CallRest(GenOnlineRealtimeBridge::RestMethod::Put, GenOnlineRealtime::RestLinkedAccountPath(strProvider), nlohmann::json(body).dump(), [](const GenOnlineRealtime::RestOutcome& outcome)
        {
            if (!outcome.Succeeded())
            {
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[AC] MW LOGIN: Failed: status %d code %s", outcome.status, outcome.error.code.c_str());
				GenOnlineServicesManager* pManager = GenOnlineServicesManager::GetInstance();
				if (pManager != nullptr)
				{
					pManager->SetPendingFullTeardown(EGOTearDownReason::MIDDLEWARE_LOGIN_FAILED);
				}
            }
            else
            {
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[AC] MW LOGIN: Logged in");
            }

        });
}

bool GenOnlineAuthInterface::ReportLoginFailure(const wchar_t* szTitle, const wchar_t* szText)
{
	// The bot runner has no windows, so it takes the failure through the login callback.
	if (!m_bSignInDialog && !GenOnlineBotRunner::IsActive())
	{
		return false;
	}

	m_loginStage = ELoginStage::Failed;
	m_strLoginFailureTitle = szTitle;
	m_strLoginFailureText = szText;
	if (m_cb_LoginPendingCallback != nullptr)
	{
		m_cb_LoginPendingCallback(ELoginResult::Failed);
	}
	return true;
}

void GenOnlineAuthInterface::BeginLogin()
{
	auto* manager = GenOnlineServicesManager::GetInstance();
	if (!manager)
	{
		return;
	}
	m_strLoginFailureTitle.clear();
	m_strLoginFailureText.clear();
	manager->EnsureServiceRoute([](bool success)
	{
		auto* auth = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
		if (!auth)
		{
			return;
		}
		if (success)
		{
			auth->BeginLoginOnSelectedRoute();
		}
		else
		{
			ClearGSMessageBoxes();
			const bool proxyAuth = GenOnlineServicesManager::GetInstance() != nullptr && GenOnlineServicesManager::GetInstance()->RouteFailedProxyAuth();
			const wchar_t* szText = proxyAuth ? L"The proxy did not accept the login. Try again, or check the proxy settings in Options." : L"No trusted service route could be reached. Check Connection settings in Options, then try again.";
			if (auth->ReportLoginFailure(L"Connection failed", szText))
			{
				return;
			}
			GSMessageBoxOk(UnicodeString(L"Connection failed"), UnicodeString(proxyAuth ? L"The proxy did not accept the login. Try again, or check the proxy settings in Options." : L"No trusted service route could be reached. Check Connection settings in Options, then try again."), []() { TheShell->pop(); });
		}
	});
}

void GenOnlineAuthInterface::UseAnotherAccount()
{
	if (m_loginStage != ELoginStage::SavedLogin)
	{
		return;
	}

	NetworkLog(ELogVerbosity::LOG_RELEASE, "LOGIN: Forgetting the saved login, the player chose another account");
	++m_loginAttempt;
	DeleteSavedCredentials();
	m_strRefreshToken = std::string();
	StartBrowserSignIn(m_loginAttempt, true);
}

void GenOnlineAuthInterface::CancelLogin()
{
	// GenOnline @feature arcticdolphin 08/11/2026 Drop the replies still on their way and stop polling, so a cancelled login never completes later.
	++m_loginAttempt;
	m_pSignIn->Cancel();
	AbandonRefresh();

	if (GenOnlineServicesManager::GetInstance() != nullptr)
	{
		GenOnlineServicesManager::RequestFullTeardown(EGOTearDownReason::USER_REQUESTED_SILENT);

		// GenOnline @bugfix arcticdolphin 09/11/2026 Nothing on the main menu acts on the pending teardown, so tear down now. This also closes a websocket a finishing login opened.
		GenOnlineServicesManager::GetInstance()->ConsumePendingFullTeardown();
		TearDownGenOnline();
	}

	OnLoginComplete(ELoginResult::UserCancelled, "");
}

void GenOnlineAuthInterface::OnLoginComplete(ELoginResult loginResult, const char* szWSAddr)
{
	m_loginStage = loginResult == ELoginResult::Success ? ELoginStage::Finishing : (loginResult == ELoginResult::Failed ? ELoginStage::Failed : ELoginStage::None);

	if (loginResult == ELoginResult::Success)
	{
		GenOnlineServicesManager::UpdateSentryUser();
		NetworkLog(ELogVerbosity::LOG_RELEASE, "LOGIN: Logged in as user %lld", GetUserID());
		RefreshOwnChatMute();

		// TODO_AC: Consider chaining this
		// login to AC
		GenOnlinePluginHost::LinkedAccount::SignIn();

		const int loginAttempt = m_loginAttempt;
		GenOnlineServicesManager::GetInstance()->OnLogin(loginResult, szWSAddr, [=]() // wait for WS to connect
			{
				// GenOnline @bugfix arcticdolphin 09/11/2026 The player cancelled the sign-in before the websocket connected.
				if (loginAttempt != m_loginAttempt)
				{
					return;
				}

                // move on to network capabilities section
                ClearGSMessageBoxes();
                GoToDetermineNetworkCaps();
			});
	}
	else
	{
		if (m_cb_LoginPendingCallback != nullptr)
		{
			m_cb_LoginPendingCallback(loginResult);
		}

		// GenOnline @bugfix arcticdolphin 09/11/2026 A failed login leaves the screen through the OK of the message box of the login callback, so only a cancel pops here.
		// GenOnline @feature arcticdolphin 09/11/2026 The sign-in dialog closes itself on cancel, so there is no screen to pop.
		if (loginResult == ELoginResult::UserCancelled && !m_bSignInDialog)
		{
			TheShell->pop();
		}
	}
}

static int64_t UtcNowMs();

static const int64_t LOGOUT_TIMEOUT_MS = 3000;

void GenOnlineAuthInterface::LogoutOfMyAccount(std::function<void()> fnDone)
{
	// A second logout while one runs only waits for the first.
	if (m_logoutDone != nullptr)
	{
		return;
	}
	m_logoutDone = fnDone != nullptr ? fnDone : []() {};
	m_logoutDeadline = UtcNowMs() + LOGOUT_TIMEOUT_MS;

	// A refresh that finishes after the logout would save a new refresh token, so it is dropped.
	m_pSignIn->Cancel();
	AbandonRefresh();

	// The session ends first, then the refresh token is revoked. The token is attached here because the session is cleared before the request starts.
	const std::string strOrigin = ServiceOrigin();
	const std::string strRefreshToken = m_strRefreshToken;
	const std::string strURI = strOrigin + "/api/v1/auth/session";
	const std::string strAuthorization = "Bearer " + m_strToken;
	// Each send gets the full wait for its answer, so standby retries during a service switch finish before the teardown.
	auto fnRestartWait = [this]()
	{
		if (m_logoutDone != nullptr)
		{
			m_logoutDeadline = UtcNowMs() + LOGOUT_TIMEOUT_MS;
		}
	};
	// A standby retry ends with the logout, so a late answer never revokes during a new sign-in.
	GenOnlineRealtimeBridge::SendWithStandbyRetry("DELETE /api/v1/auth/session",
		[strURI, strAuthorization, fnRestartWait](GenOnlineRealtimeBridge::HTTPDoneCallback fnAnswer)
		{
			fnRestartWait();
			GenOnlineServicesManager* pManager = GenOnlineServicesManager::GetInstance();
			if (pManager == nullptr || pManager->GetHTTPManager() == nullptr)
			{
				fnAnswer(false, 0, std::string(), nullptr);
				return;
			}
			std::map<std::string, std::string> mapHeaders;
			mapHeaders["Authorization"] = strAuthorization;
			pManager->GetHTTPManager()->SendDELETERequest(strURI.c_str(), EIPProtocolVersion::DONT_CARE, mapHeaders, "", fnAnswer);
		},
		[this, strOrigin, strRefreshToken, fnRestartWait](bool, int statusCode, std::string, HTTPRequest*)
		{
			NetworkLog(ELogVerbosity::LOG_RELEASE, "[AUTH]: Session ended with status %d", statusCode);
			m_pSignIn->Revoke(strOrigin, strRefreshToken, [this]()
				{
					FinishLogout();
				}, fnRestartWait);
		},
		[this]()
		{
			return GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>() == this && m_logoutDone != nullptr;
		});
	DeleteSavedCredentials();
	ClearSession();
}

void GenOnlineAuthInterface::FinishLogout()
{
	if (m_logoutDone == nullptr)
	{
		return;
	}
	std::function<void()> fnDone;
	fnDone.swap(m_logoutDone);
	m_logoutDeadline = -1;
	fnDone();
}

void GenOnlineAuthInterface::DeleteSavedCredentials()
{
	// The token file of the bot is not a saved login of this machine.
	if (GenOnlineBotRunner::IsActive())
	{
		return;
	}
	ServiceConnection::DeleteRefreshToken(CredentialServerKey());
	GenOnlineRealtimeBridge::ForgetPermissionTicket();
}

void GenOnlineAuthInterface::LoginAsSecondaryDevAccount()
{

}

bool GenOnlineAuthInterface::GetCredentials()
{
	if (GenOnlineBotRunner::IsActive())
	{
		return GenOnlineBotRunner::LoadRefreshToken(m_strRefreshToken);
	}
#if defined(_DEBUG) && !defined(GENONLINE_BUILD_ENVIRONMENT)
	return false;
#endif
	std::string strToken;
	const std::string serverKey = CredentialServerKey();
	if (!ServiceConnection::LoadRefreshToken(serverKey, strToken))
	{
		// A login saved before each game kept its own goes to the first game that asks, and the service refuses it to the other game.
		const std::string legacyKey = ServiceConnection::CredentialServerKey(GenOnlineServicesManager::Settings.Network_GetConnectionSettings());
		if (!ServiceConnection::ClaimLegacyLogin(legacyKey, serverKey) || !ServiceConnection::LoadRefreshToken(serverKey, strToken))
		{
			return false;
		}
	}
	m_strRefreshToken = strToken;
	return true;
}

// Generals and Zero Hour sign in as different OAuth clients and share the credentials file, so each keeps its own login.
std::string GenOnlineAuthInterface::CredentialServerKey()
{
	const std::string serverKey = ServiceConnection::CredentialServerKey(GenOnlineServicesManager::Settings.Network_GetConnectionSettings());
	return serverKey.empty() ? serverKey : serverKey + "|" + GENONLINE_CLIENT_ID;
}

// The test and the live services keep their logins in separate files
static const char* CredentialsFileName()
{
	return GenOnlineServicesManager::GetEnvironment() == GenOnlineServicesManager::EEnvironment::TEST ? "credentials_env_test.json" : "credentials.json";
}

std::string GenOnlineAuthInterface::GetCredentialsFilePath()
{
	// Empty when the GenOnline root cannot be resolved, the store then keeps the login for this session only.
	const std::wstring root = GenOnlineClientFile::RootFolder();
	if (root.empty())
	{
		return std::string();
	}
	std::error_code ec;
#ifdef __APPLE__
	std::filesystem::create_directories(NativeFileSystem::native_path(root), ec);
#else
	std::filesystem::create_directories(root, ec);
#endif
	// debug supports multi inst, so needs seperate tokens
#if defined(_DEBUG) && !defined(GENONLINE_BUILD_ENVIRONMENT)
	const std::wstring file = std::format(L"credentials_dev_env_{}.json", rts::ClientInstance::getInstanceIndex());
#else
	const std::wstring file = std::filesystem::path(CredentialsFileName()).wstring();
#endif
#ifdef __APPLE__
	return NativeFileSystem::native_path(root + L"\\" + file).string();
#elif !defined(_WIN32)
	return (std::filesystem::path(root) / file).string();
#else
	return std::filesystem::path(root + L"\\" + file).string();
#endif
}


static int64_t UtcNowMs()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

std::string GenOnlineAuthInterface::ServiceOrigin()
{
	return GenOnlineRealtime::OriginOfBase(GenOnlineServicesManager::GetAPIEndpoint(""));
}

void GenOnlineAuthInterface::BeginLoginOnSelectedRoute()
{
	const int loginAttempt = ++m_loginAttempt;
	AbandonRefresh();
	if (ServiceOrigin().empty())
	{
		FailLogin(L"No trusted service route could be reached. Check Connection settings in Options, then try again.");
		return;
	}

	if (!GetCredentials() || m_strRefreshToken.empty())
	{
		// The reasons a player is sent to the browser are logged, so reports of frequent sign-ins can be told apart.
		const std::string strPath = GetCredentialsFilePath();
		std::error_code ec;
		const bool bFile = !strPath.empty() && std::filesystem::exists(strPath, ec);
		NetworkLog(ELogVerbosity::LOG_RELEASE, "LOGIN: No saved login for this game, signing in with the browser (credentials file %s)",
			strPath.empty() ? "has no folder" : (bFile ? "present" : "missing"));
		StartBrowserSignIn(loginAttempt, true);
		return;
	}

	m_loginStage = ELoginStage::SavedLogin;
	m_pSignIn->Refresh(ServiceOrigin(), m_strRefreshToken, [this, loginAttempt](const GenOnlineSignIn::Result& result)
		{
			if (loginAttempt != m_loginAttempt)
			{
				return;
			}
			if (result.outcome == GenOnlineSignIn::Outcome::Succeeded)
			{
				CompleteSignIn(result.tokens, loginAttempt);
				return;
			}
			if (result.outcome == GenOnlineSignIn::Outcome::InvalidGrant)
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "LOGIN: The saved login is no longer valid, signing in again (%s)", result.error.c_str());
				DeleteSavedCredentials();
				m_strRefreshToken = std::string();
				StartBrowserSignIn(loginAttempt, false);
				return;
			}
			NetworkLog(ELogVerbosity::LOG_RELEASE, "LOGIN: The saved login could not be checked, keeping it (%s)", result.error.c_str());
			FailLogin(L"The sign-in service could not be reached. Try again later.");
		});
}

void GenOnlineAuthInterface::StartBrowserSignIn(int loginAttempt, bool promptLogin)
{
	// The bot runner never opens the browser, a missing or revoked token file ends the login.
	if (GenOnlineBotRunner::IsActive())
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[BOT] The token file has no valid login, the browser sign-in is not used");
		FailLogin(L"The bot login is missing or no longer valid.");
		return;
	}
	AbandonRefresh();
	// The accounts page offers every sign-in provider, so the client opens it directly.
	m_loginStage = ELoginStage::WaitingForBrowser;
	if (!m_bSignInScreen)
	{
		ClearGSMessageBoxes();
		GSMessageBoxCancel(UnicodeString(L"Logging In"), UnicodeString(L"Please continue in your web browser"), []()
			{
				GenOnlineAuthInterface* pAuthInterface = GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>();
				if (pAuthInterface != nullptr)
				{
					pAuthInterface->CancelLogin();
				}
			});
	}

	m_pSignIn->Start(ServiceOrigin(), [this, loginAttempt](const GenOnlineSignIn::Result& result)
		{
			if (loginAttempt != m_loginAttempt)
			{
				return;
			}
			if (result.outcome == GenOnlineSignIn::Outcome::Succeeded)
			{
				CompleteSignIn(result.tokens, loginAttempt);
				return;
			}
			if (result.outcome == GenOnlineSignIn::Outcome::Cancelled)
			{
				CancelLogin();
				return;
			}
			FailLogin(L"The sign-in did not complete. Try again.");
		}, promptLogin);
}

// A body without the moderation.banned code leaves the length of the ban unsaid.
static OnlineBanDetails BanDetailsFromError(const GenOnlineRealtime::ApiErrorInfo& error)
{
	OnlineBanDetails ban;
	ban.reason = error.reason.value_or(std::string());
	ban.expiresAt = error.expires_at;
	ban.bKnown = error.code == "moderation.banned";
	return ban;
}

void GenOnlineAuthInterface::CompleteSignIn(const GenOnlineRealtime::TokenResponse& tokens, int loginAttempt)
{
	ApplyTokens(tokens);
	m_loginStage = ELoginStage::Finishing;
	RegisterSession([this, loginAttempt](int statusCode, const std::string& strBody)
		{
			if (loginAttempt != m_loginAttempt)
			{
				return;
			}
			if (statusCode == 200)
			{
				try
				{
					const GenOnlineRealtime::AuthSessionResult session = nlohmann::json::parse(strBody).get<GenOnlineRealtime::AuthSessionResult>();
					m_userID = session.user_id;
					m_strDisplayName = session.display_name;
					OnLoginComplete(ELoginResult::Success, session.ws_url.c_str());
					return;
				}
				catch (const std::exception&)
				{
					NetworkLog(ELogVerbosity::LOG_RELEASE, "LOGIN: Malformed session registration response");
				}
			}
			else if (statusCode == 403)
			{
				const GenOnlineRealtime::ApiErrorInfo error = GenOnlineRealtime::ParseApiError(strBody);
				ClearSession();
				// A build the service does not accept is no ban.
				if (error.code == "session.build_not_accepted")
				{
					NetworkLog(ELogVerbosity::LOG_RELEASE, "LOGIN: The service does not accept this build");
					FailLogin(GenOnlineRealtimeBridge::FailureText(error.code, error.params).c_str());
					return;
				}
				if (GenOnlineBotRunner::IsActive())
				{
					FailLogin(L"The bot account is banned.");
					return;
				}
				m_loginStage = ELoginStage::Failed;
				ClearGSMessageBoxes();
				ShowLoginBanDialog(BanDetailsFromError(error));
				return;
			}
			else
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "LOGIN: Session registration answered %d", statusCode);
			}
			if (statusCode == 401)
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "LOGIN: Dropping the saved login, session registration answered 401 after a successful sign-in");
				DeleteSavedCredentials();
				ClearSession();
				FailLogin(GenOnlineRealtimeBridge::FailureText("unauthorized", nlohmann::json::object()).c_str());
				return;
			}
			ClearSession();
			FailLogin(L"The game session could not be registered. Try again.");
		});
}

void GenOnlineAuthInterface::ApplyTokens(const GenOnlineRealtime::TokenResponse& tokens)
{
	m_strToken = tokens.access_token;
	m_strRefreshToken = tokens.refresh_token;
	// A failed save keeps the token for this session.
	if (GenOnlineBotRunner::IsActive())
	{
		GenOnlineBotRunner::SaveRefreshToken(m_strRefreshToken);
	}
	else
	{
		// The service has already spent the previous refresh token, so a login that is not saved here makes the next start sign in again.
		if (!ServiceConnection::SaveRefreshToken(CredentialServerKey(), m_strRefreshToken))
		{
			NetworkLog(ELogVerbosity::LOG_RELEASE, "LOGIN: The renewed login could not be saved, the next start will need the browser");
		}
	}
	// The refresh runs 2 minutes before the expiry, or halfway through a token that lasts 4 minutes or less.
	const int64_t lifetimeMs = std::max<int64_t>(tokens.expires_in, 60) * 1000;
	const int64_t now = UtcNowMs();
	m_accessTokenExpiry = now + lifetimeMs;
	m_accessTokenRefreshAt = now + std::max<int64_t>(lifetimeMs / 2, lifetimeMs - 120 * 1000);
	m_nextRefreshRetry = -1;
}

static std::vector<std::string> GameFolderArchiveNames()
{
	std::vector<std::string> names;
	if (TheArchiveFileSystem == nullptr)
	{
		return names;
	}
	for (const AsciiString& path : TheArchiveFileSystem->getGameFolderArchives())
	{
#ifdef __APPLE__
		names.push_back(NativeFileSystem::native_path(std::string(path.str())).filename().string());
#else
		names.push_back(std::filesystem::path(path.str()).filename().string());
#endif
	}
	return names;
}

// The session carries the build identity, so the lobby and queue calls of this session do not.
void GenOnlineAuthInterface::RegisterSession(std::function<void(int statusCode, const std::string& strBody)> fnDone)
{
	GenOnlineRealtime::AuthSessionRequest request;
	request.machine_guid = GetMachineGuid();
	request.mac_addr = GetPrimaryMacAddress();
	request.vol_serial = GetVolumeSerial();
	request.exe_crc = TheGlobalData->m_exeCRC;
	request.ini_crc = TheGlobalData->m_iniCRC;
	request.anticheat_id = GenOnlinePluginHost::GetAnticheatIdentifier();
	request.data_archives = GameFolderArchiveNames();
#ifdef __APPLE__
	nlohmann::json jsonBody = request;
	jsonBody["platform"] = "macos";
	const std::string strBody = jsonBody.dump();
#else
	const std::string strBody = nlohmann::json(request).dump();
#endif

	// A cancelled sign-in, a new sign-in or a logout during a standby wait drops the registration.
	const int loginAttempt = m_loginAttempt;
	GenOnlineRealtimeBridge::SendWithStandbyRetry("POST /api/v1/auth/session",
		[this, strBody](GenOnlineRealtimeBridge::HTTPDoneCallback fnAnswer)
		{
			GenOnlineServicesManager* pManager = GenOnlineServicesManager::GetInstance();
			if (pManager == nullptr || pManager->GetHTTPManager() == nullptr)
			{
				fnAnswer(false, 0, std::string(), nullptr);
				return;
			}
			const std::string strURI = ServiceOrigin() + "/api/v1/auth/session";
			std::map<std::string, std::string> mapHeaders;
			mapHeaders["Content-Type"] = "application/json";
			mapHeaders["Authorization"] = "Bearer " + m_strToken;
			pManager->GetHTTPManager()->SendPOSTRequest(strURI.c_str(), EIPProtocolVersion::DONT_CARE, mapHeaders, strBody.c_str(), fnAnswer, nullptr, -1, true);
		},
		[fnDone](bool bSuccess, int statusCode, std::string strResponse, HTTPRequest*)
		{
			fnDone(bSuccess ? statusCode : 0, strResponse);
		},
		[this, loginAttempt]()
		{
			return GenOnlineServicesManager::GetInterface<GenOnlineAuthInterface>() == this && loginAttempt == m_loginAttempt && !m_strToken.empty();
		});
}

// Callers that arrive while a refresh runs wait for it, since a second refresh would spend the rotated token twice.
void GenOnlineAuthInterface::RefreshTokens(std::function<void(bool bRefreshed)> fnDone)
{
	if (fnDone)
	{
		m_refreshWaiters.push_back(fnDone);
	}
	if (m_bRefreshInFlight)
	{
		return;
	}
	m_bRefreshInFlight = true;
	m_pSignIn->Refresh(ServiceOrigin(), m_strRefreshToken, [this](const GenOnlineSignIn::Result& result)
		{
			m_bRefreshInFlight = false;
			bool bRefreshed = false;
			if (result.outcome == GenOnlineSignIn::Outcome::Succeeded)
			{
				ApplyTokens(result.tokens);
				bRefreshed = true;
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[AUTH]: Token refreshed");
				RefreshOwnChatMute();
			}
			else if (result.outcome == GenOnlineSignIn::Outcome::InvalidGrant)
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[AUTH]: The sign-in was revoked, dropping the saved login and tearing down (%s)", result.error.c_str());
				DeleteSavedCredentials();
				m_strRefreshToken = std::string();
				StopRefreshing();
				GenOnlineServicesManager::RequestFullTeardown(EGOTearDownReason::AUTH_FAILED);
			}
			else if (UtcNowMs() + m_secondsUntilRefreshRetry * 1000 < m_accessTokenExpiry)
			{
				m_nextRefreshRetry = UtcNowMs() + m_secondsUntilRefreshRetry * 1000;
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[AUTH]: Token refresh failed, retrying in %ds", m_secondsUntilRefreshRetry);
			}
			else
			{
				NetworkLog(ELogVerbosity::LOG_RELEASE, "[AUTH]: Token refresh failed before the token expired, tearing down");
				StopRefreshing();
				GenOnlineServicesManager::RequestFullTeardown(EGOTearDownReason::AUTH_FAILED);
			}

			std::vector<std::function<void(bool)>> waiters;
			waiters.swap(m_refreshWaiters);
			for (auto& waiter : waiters)
			{
				waiter(bRefreshed);
			}
		});
}

void GenOnlineAuthInterface::RecoverRealtimeSession(bool bRefreshToken, bool bRegisterSession, std::function<void(bool bRecovered)> fnDone)
{
	if (!IsLoggedIn() || (bRefreshToken && m_strRefreshToken.empty()))
	{
		fnDone(false);
		return;
	}
	std::function<void()> fnRegister = [this, bRegisterSession, fnDone]()
		{
			if (!bRegisterSession)
			{
				fnDone(true);
				return;
			}
			RegisterSession([fnDone](int statusCode, const std::string& strBody)
				{
					NetworkLog(ELogVerbosity::LOG_RELEASE, "[AUTH]: Session registered again with status %d", statusCode);
					// A ban ends the session with its dialog, which a later teardown reason does not replace.
					const GenOnlineRealtime::ApiErrorInfo error = GenOnlineRealtime::ParseApiError(strBody);
					if (statusCode == 403 && error.code == "moderation.banned")
					{
						HandleModerationBan(BanDetailsFromError(error));
					}
					if (statusCode == 200)
					{
						RefreshOwnChatMute();
					}
					fnDone(statusCode == 200);
				});
		};
	if (!bRefreshToken)
	{
		fnRegister();
		return;
	}
	RefreshTokens([fnRegister, fnDone](bool bRefreshed)
		{
			if (!bRefreshed)
			{
				fnDone(false);
				return;
			}
			fnRegister();
		});
}

void GenOnlineAuthInterface::RenewRejectedToken(const std::string& strRejectedToken, std::function<void(bool bRenewed)> fnDone)
{
	if (!IsLoggedIn())
	{
		fnDone(false);
		return;
	}
	if (m_strToken != strRejectedToken)
	{
		fnDone(true);
		return;
	}
	// The expiry is unset once StopRefreshing ended the sign-in.
	if (m_strRefreshToken.empty() || m_accessTokenExpiry == -1 || m_nextRefreshRetry != -1)
	{
		fnDone(false);
		return;
	}
	RefreshTokens(fnDone);
}

void GenOnlineAuthInterface::FailLogin(const wchar_t* szText)
{
	m_loginStage = ELoginStage::Failed;
	ClearGSMessageBoxes();
	if (ReportLoginFailure(L"Login Failed", szText))
	{
		return;
	}
	GSMessageBoxOk(UnicodeString(L"Login Failed"), UnicodeString(szText), []()
		{
			TheShell->pop();
		});
}

void GenOnlineAuthInterface::ClearSession()
{
	m_strToken = std::string();
	m_strRefreshToken = std::string();
	m_userID = -1;
	ClearChatMutes();
	ClearModerationWarnings();
	ClearReportOutcomes();
	StopRefreshing();
}

// The teardown waits for the menus, so a match keeps ticking, so without this the tick refreshes again at once every time.
void GenOnlineAuthInterface::StopRefreshing()
{
	m_accessTokenExpiry = -1;
	m_accessTokenRefreshAt = -1;
	m_nextRefreshRetry = -1;
}

// The sign-in object runs one request at a time. Starting another one drops a running refresh, whose waiters fail.
void GenOnlineAuthInterface::AbandonRefresh()
{
	if (!m_bRefreshInFlight)
	{
		return;
	}
	m_bRefreshInFlight = false;
	std::vector<std::function<void(bool)>> waiters;
	waiters.swap(m_refreshWaiters);
	for (auto& waiter : waiters)
	{
		waiter(false);
	}
}

void GenOnlineAuthInterface::Tick()
{
	m_pSignIn->Tick();

	// A connection that failed while the login finishes ends the login in the sign-in dialog, which has no teardown check of its own.
	GenOnlineServicesManager* pManager = GenOnlineServicesManager::GetInstance();
	if (m_bSignInDialog && m_loginStage == ELoginStage::Finishing && pManager != nullptr && pManager->IsPendingFullTeardown()
		&& pManager->GetTeardownReason() == EGOTearDownReason::LOST_CONNECTION)
	{
		FailLogin(L"The online service did not answer. Try again in a moment.");
	}

	if (m_logoutDeadline != -1 && UtcNowMs() >= m_logoutDeadline)
	{
		NetworkLog(ELogVerbosity::LOG_RELEASE, "[AUTH]: The service did not answer the logout in time");
		FinishLogout();
	}

	if (!IsLoggedIn() || m_accessTokenExpiry == -1 || m_bRefreshInFlight)
	{
		return;
	}
	// Refreshing before the expiry leaves room for a retry.
	const int64_t now = UtcNowMs();
	const bool bRetryDue = m_nextRefreshRetry != -1 && now >= m_nextRefreshRetry;
	const bool bRefreshDue = m_nextRefreshRetry == -1 && now >= m_accessTokenRefreshAt;
	if (bRetryDue || bRefreshDue)
	{
		m_nextRefreshRetry = -1;
		RefreshTokens(nullptr);
	}
}
