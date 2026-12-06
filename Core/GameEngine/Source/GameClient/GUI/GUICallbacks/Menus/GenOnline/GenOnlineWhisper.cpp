#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GenOnlineWhisper.h"

#include "GameClient/GenOnlineMenus.h"
#include "GameClient/GUI/ChatCompletionSets.h"
#include "GameClient/InGameUI.h"
#include "GameNetwork/GenOnline/GenOnlineInclude.h"
#include "GameNetwork/GenOnline/GenOnlineInit.h"
#include "GameNetwork/GenOnline/GenOnlineSocialInterface.h"

#include <wctype.h>

namespace
{
struct WhisperTarget
{
	int64_t id;
	std::wstring name;
	bool online;
};

bool SameNameNoCase( const std::wstring& a, const std::wstring& b )
{
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); ++i)
	{
		if (towlower(a[i]) != towlower(b[i]))
			return false;
	}
	return true;
}

std::vector<WhisperTarget> WhisperTargets()
{
	std::vector<WhisperTarget> targets;
	GenOnlineSocialInterface* pSocial = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (pSocial == nullptr)
		return targets;

	for (const auto& entry : pSocial->GetCachedFriendsList())
		targets.push_back( { entry.first, from_utf8(entry.second.display_name), entry.second.online } );
	for (const auto& conversation : pSocial->GetNonFriendConversations())
		targets.push_back( { conversation.first, from_utf8(conversation.second), true } );
	return targets;
}

void ShowLine( const UnicodeString& text )
{
	RGBColor violet;
	violet.setFromInt(0xB2B7FF);
	TheInGameUI->messageColor( true, &violet, UnicodeString(L"%ls"), text.str() );
}
}

void GenOnlineWhisperNames( std::vector<std::wstring>& names )
{
	for (const WhisperTarget& target : WhisperTargets())
	{
		if (target.online)
			AppendChatName( names, target.name, std::wstring() );
	}
}

Bool GenOnlineWhisperFindPeer( const std::wstring& name, int64_t& peerID, std::wstring& displayName )
{
	for (const WhisperTarget& target : WhisperTargets())
	{
		if (SameNameNoCase( target.name, name ))
		{
			peerID = target.id;
			displayName = target.name;
			return TRUE;
		}
	}
	return FALSE;
}

void GenOnlineWhisperPeerName( int64_t peerID, UnicodeString& name )
{
	UnicodeString status;
	std::string dot;
	GenOnlineGetConversationPeer( peerID, name, dot, status );
}

Bool GenOnlineWhisperLastPeer( int64_t& peerID, std::wstring& displayName )
{
	GenOnlineSocialInterface* pSocial = GenOnlineServicesManager::GetInterface<GenOnlineSocialInterface>();
	if (pSocial == nullptr || pSocial->GetLastIncomingPeer() < 0)
		return FALSE;

	peerID = pSocial->GetLastIncomingPeer();
	UnicodeString name;
	GenOnlineWhisperPeerName( peerID, name );
	displayName = name.str();
	return TRUE;
}

Bool GenOnlineWhisperSend( int64_t peerID, const UnicodeString& text )
{
	UnicodeString failure;
	if (!GenOnlineSendConversationLine( peerID, text, &failure ))
	{
		if (failure.isEmpty())
			failure = UnicodeString(L"The private message could not be sent.");
		TheInGameUI->messageNoFormat( failure );
		return FALSE;
	}

	UnicodeString name;
	GenOnlineWhisperPeerName( peerID, name );
	UnicodeString echo;
	echo.format( L"To %ls: %ls", name.str(), text.str() );
	ShowLine( echo );
	return TRUE;
}
