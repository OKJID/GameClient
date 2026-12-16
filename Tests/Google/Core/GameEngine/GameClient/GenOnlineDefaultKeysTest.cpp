#include <gtest/gtest.h>

#include "GameClient/GenOnlineDefaultKeys.h"

namespace
{
	struct TakenKey
	{
		MappableKeyType key;
		MappableKeyModState modState;
		Int usableIn = COMMANDUSABLE_EVERYWHERE;
	};

	// The keys of the retail CommandMap.ini of Generals and Zero Hour (English) and the defaults MetaMap::generateMetaMap gives
	// commands outside the GenOnline table. Tab (Diplomacy) and Home (camera pitch reset) only work in a match.
	const TakenKey TakenKeys[] =
	{
		{ MK_0, NONE }, { MK_0, CTRL }, { MK_0, ALT }, { MK_0, SHIFT }, { MK_1, NONE }, { MK_1, CTRL }, { MK_1, ALT }, { MK_1, SHIFT },
		{ MK_2, NONE }, { MK_2, CTRL }, { MK_2, ALT }, { MK_2, SHIFT }, { MK_3, NONE }, { MK_3, CTRL }, { MK_3, ALT }, { MK_3, SHIFT },
		{ MK_4, NONE }, { MK_4, CTRL }, { MK_4, ALT }, { MK_4, SHIFT }, { MK_5, NONE }, { MK_5, CTRL }, { MK_5, ALT }, { MK_5, SHIFT },
		{ MK_6, NONE }, { MK_6, CTRL }, { MK_6, ALT }, { MK_6, SHIFT }, { MK_7, NONE }, { MK_7, CTRL }, { MK_7, ALT }, { MK_7, SHIFT },
		{ MK_8, NONE }, { MK_8, CTRL }, { MK_8, ALT }, { MK_8, SHIFT }, { MK_9, NONE }, { MK_9, CTRL }, { MK_9, ALT }, { MK_9, SHIFT },
		{ MK_B, CTRL }, { MK_C, CTRL }, { MK_E, NONE }, { MK_F, NONE }, { MK_F, CTRL }, { MK_H, NONE }, { MK_H, CTRL }, { MK_S, NONE },
		{ MK_X, NONE }, { MK_T, SHIFT_ALT_CTRL }, { MK_BACKSPACE, NONE }, { MK_BACKSPACE, SHIFT_CTRL }, { MK_DEL, NONE }, { MK_ENTER, NONE },
		{ MK_ESC, NONE }, { MK_SPACE, NONE }, { MK_TAB, NONE, COMMANDUSABLE_GAME }, { MK_UP, CTRL }, { MK_DOWN, CTRL }, { MK_LEFT, CTRL }, { MK_RIGHT, CTRL },
		{ MK_F1, NONE }, { MK_F1, CTRL }, { MK_F2, NONE }, { MK_F2, CTRL }, { MK_F3, NONE }, { MK_F3, CTRL }, { MK_F4, NONE }, { MK_F4, CTRL },
		{ MK_F5, NONE }, { MK_F5, CTRL }, { MK_F6, NONE }, { MK_F6, CTRL }, { MK_F7, NONE }, { MK_F7, CTRL }, { MK_F8, NONE }, { MK_F8, CTRL },
		{ MK_F9, NONE }, { MK_F12, NONE }, { MK_F12, CTRL }, { MK_KP2, NONE }, { MK_KP4, NONE }, { MK_KP5, NONE }, { MK_KP6, NONE },
		{ MK_KP8, NONE }, { MK_KP4, CTRL }, { MK_KP6, CTRL }, { MK_KPPLUS, CTRL }, { MK_KPMINUS, CTRL }, { MK_KPPLUS, SHIFT_CTRL },
		{ MK_KPMINUS, SHIFT_CTRL }, { MK_M, NONE }, { MK_P, NONE }, { MK_P, SHIFT }, { MK_O, NONE }, { MK_O, SHIFT }, { MK_I, CTRL },
		{ MK_KP3, NONE }, { MK_KP7, NONE }, { MK_KP9, NONE }, { MK_PGUP, NONE }, { MK_PGDN, NONE }, { MK_HOME, NONE, COMMANDUSABLE_GAME },
	};
}

TEST(GenOnlineDefaultKeys, TakeNoRetailOrEngineKey)
{
	for (const GenOnlineDefaultKey& own : GenOnlineDefaultKeys)
	{
		for (const TakenKey& taken : TakenKeys)
		{
			EXPECT_FALSE(own.key == taken.key && own.modState == taken.modState && (own.usableIn & taken.usableIn) != 0)
				<< "GenOnline command " << own.meta << " takes the key " << own.key << " with modifiers " << own.modState;
		}
	}
}

TEST(GenOnlineDefaultKeys, GiveEachKeyOneCommand)
{
	const size_t count = sizeof(GenOnlineDefaultKeys) / sizeof(GenOnlineDefaultKeys[0]);
	for (size_t a = 0; a < count; ++a)
	{
		for (size_t b = a + 1; b < count; ++b)
		{
			EXPECT_FALSE(GenOnlineDefaultKeys[a].key == GenOnlineDefaultKeys[b].key && GenOnlineDefaultKeys[a].modState == GenOnlineDefaultKeys[b].modState
				&& GenOnlineDefaultKeys[a].transition == GenOnlineDefaultKeys[b].transition);
			EXPECT_NE(GenOnlineDefaultKeys[a].meta, GenOnlineDefaultKeys[b].meta);
		}
	}
}

TEST(GenOnlineDefaultKeys, OpenThePanelTabsOnTheChosenKeys)
{
	auto keyOf = [](GameMessage::Type meta)
	{
		for (const GenOnlineDefaultKey& own : GenOnlineDefaultKeys)
		{
			if (own.meta == meta)
			{
				return own;
			}
		}
		return GenOnlineDefaultKey{ GameMessage::MSG_INVALID, MK_NONE, NONE, COMMANDUSABLE_NONE };
	};
	EXPECT_EQ(keyOf(GameMessage::MSG_META_TOGGLE_COMMUNICATOR).key, MK_TAB);
	EXPECT_EQ(keyOf(GameMessage::MSG_META_TOGGLE_COMMUNICATOR).modState, NONE);
	EXPECT_EQ(keyOf(GameMessage::MSG_META_TOGGLE_COMMUNICATOR).usableIn, COMMANDUSABLE_SHELL);
	EXPECT_EQ(keyOf(GameMessage::MSG_META_ALT_TOGGLE_COMMUNICATOR).key, MK_F10);
	EXPECT_EQ(keyOf(GameMessage::MSG_META_ALT_TOGGLE_COMMUNICATOR).modState, NONE);
	EXPECT_EQ(keyOf(GameMessage::MSG_META_ALT_TOGGLE_COMMUNICATOR).usableIn, COMMANDUSABLE_EVERYWHERE);
	EXPECT_EQ(keyOf(GameMessage::MSG_META_TOGGLE_QUICK_OPTIONS).key, MK_INS);
	EXPECT_EQ(keyOf(GameMessage::MSG_META_TOGGLE_ALL_INTERFACE).key, MK_F9);
	EXPECT_EQ(keyOf(GameMessage::MSG_META_TOGGLE_ALL_INTERFACE).modState, SHIFT);
	EXPECT_EQ(keyOf(GameMessage::MSG_META_TOGGLE_NETWORK_DETAILS).modState, SHIFT);
}

TEST(GenOnlineDefaultKeys, HoldThePingWheelOnCapsLock)
{
	Int found = 0;
	for (const GenOnlineDefaultKey& own : GenOnlineDefaultKeys)
	{
		if (own.meta == GameMessage::MSG_META_BEGIN_PING_WHEEL || own.meta == GameMessage::MSG_META_END_PING_WHEEL)
		{
			EXPECT_EQ(own.key, MK_CAPS);
			EXPECT_EQ(own.modState, NONE);
			EXPECT_EQ(own.usableIn, COMMANDUSABLE_GAME);
			EXPECT_EQ(own.transition, own.meta == GameMessage::MSG_META_BEGIN_PING_WHEEL ? DOWN : UP);
			++found;
		}
	}
	EXPECT_EQ(found, 2);
}

TEST(GenOnlineDefaultKeys, StepTheCameraWithControlAndTheHeldCameraKeys)
{
	const struct
	{
		GameMessage::Type meta;
		MappableKeyType key;
	} steps[] =
	{
		{ GameMessage::MSG_META_CAMERA_PITCH_STEP_UP, MK_KP9 },
		{ GameMessage::MSG_META_CAMERA_PITCH_STEP_DOWN, MK_KP3 },
		{ GameMessage::MSG_META_ALT_CAMERA_PITCH_STEP_UP, MK_PGUP },
		{ GameMessage::MSG_META_ALT_CAMERA_PITCH_STEP_DOWN, MK_PGDN },
		{ GameMessage::MSG_META_CAMERA_ZOOM_STEP_IN, MK_KP8 },
		{ GameMessage::MSG_META_CAMERA_ZOOM_STEP_OUT, MK_KP2 },
	};
	for (const auto& step : steps)
	{
		bool found = false;
		for (const GenOnlineDefaultKey& own : GenOnlineDefaultKeys)
		{
			if (own.meta == step.meta)
			{
				found = true;
				EXPECT_EQ(own.key, step.key);
				EXPECT_EQ(own.modState, CTRL);
				EXPECT_EQ(own.usableIn, COMMANDUSABLE_GAME);
			}
		}
		EXPECT_TRUE(found) << "No default key for command " << step.meta;
	}
}
