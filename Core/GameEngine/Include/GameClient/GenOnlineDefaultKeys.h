#pragma once

#include "Common/MessageStream.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/MetaEvent.h"

// A GenOnline key command and the key it takes when CommandMap.ini names none.
struct GenOnlineDefaultKey
{
	GameMessage::Type meta;
	MappableKeyType key;
	MappableKeyModState modState;
	CommandUsableInType usableIn;
	// a held key opens a command on DOWN and closes it on UP
	MappableKeyTransition transition = DOWN;
};

// Every key here is free in the retail CommandMap.ini of both games where the command works. Tab opens the communicator only in the
// menus, as in a match Tab opens Diplomacy, and F10 opens it everywhere. GenOnlineDefaultKeysTest keeps it that way.
inline constexpr GenOnlineDefaultKey GenOnlineDefaultKeys[] =
{
	{ GameMessage::MSG_META_TOGGLE_COMMUNICATOR, MK_TAB, NONE, COMMANDUSABLE_SHELL },
	{ GameMessage::MSG_META_ALT_TOGGLE_COMMUNICATOR, MK_F10, NONE, COMMANDUSABLE_EVERYWHERE },
	{ GameMessage::MSG_META_CAMERA_PITCH_STEP_UP, MK_KP9, CTRL, COMMANDUSABLE_GAME },
	{ GameMessage::MSG_META_CAMERA_PITCH_STEP_DOWN, MK_KP3, CTRL, COMMANDUSABLE_GAME },
	{ GameMessage::MSG_META_ALT_CAMERA_PITCH_STEP_UP, MK_PGUP, CTRL, COMMANDUSABLE_GAME },
	{ GameMessage::MSG_META_ALT_CAMERA_PITCH_STEP_DOWN, MK_PGDN, CTRL, COMMANDUSABLE_GAME },
	{ GameMessage::MSG_META_CAMERA_ZOOM_STEP_IN, MK_KP8, CTRL, COMMANDUSABLE_GAME },
	{ GameMessage::MSG_META_CAMERA_ZOOM_STEP_OUT, MK_KP2, CTRL, COMMANDUSABLE_GAME },
	{ GameMessage::MSG_META_TOGGLE_NETWORK_DETAILS, MK_F10, SHIFT, COMMANDUSABLE_GAME },
	{ GameMessage::MSG_META_TOGGLE_QUICK_OPTIONS, MK_INS, NONE, COMMANDUSABLE_GAME },
	{ GameMessage::MSG_META_TOGGLE_ALL_INTERFACE, MK_F9, SHIFT, COMMANDUSABLE_GAME },
	{ GameMessage::MSG_META_INCREASE_OBSERVER_NOTIFICATION_FONT, MK_RIGHT, SHIFT, COMMANDUSABLE_GAME },
	{ GameMessage::MSG_META_DECREASE_OBSERVER_NOTIFICATION_FONT, MK_LEFT, SHIFT, COMMANDUSABLE_GAME },
	{ GameMessage::MSG_META_INCREASE_OBSERVER_STATS_FONT, MK_UP, SHIFT, COMMANDUSABLE_GAME },
	{ GameMessage::MSG_META_DECREASE_OBSERVER_STATS_FONT, MK_DOWN, SHIFT, COMMANDUSABLE_GAME },
	{ GameMessage::MSG_META_BEGIN_PING_WHEEL, MK_CAPS, NONE, COMMANDUSABLE_GAME, DOWN },
	{ GameMessage::MSG_META_END_PING_WHEEL, MK_CAPS, NONE, COMMANDUSABLE_GAME, UP },
};
