#include <gtest/gtest.h>

#include "Common/NameKeyGenerator.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GameWindowTransitions.h"

namespace
{
	// The dummy manager returns some window for every name, a mod layout mismatch returns none.
	class NoWindowsManager : public GameWindowManagerDummy
	{
	public:
		virtual GameWindow *winGetWindowFromId(GameWindow *window, Int id) override
		{
			return GameWindowManager::winGetWindowFromId(window, id);
		}
	};

	TransitionWindow *newEntry(const char *winName, Int style)
	{
		TransitionWindow *entry = new TransitionWindow;
		entry->m_winName = winName;
		entry->m_style = style;
		return entry;
	}
}

class GenOnlineTransitionMissingWindow : public testing::Test
{
protected:
	virtual void SetUp() override
	{
		m_previousNames = TheNameKeyGenerator;
		m_previousWindows = TheWindowManager;
		TheNameKeyGenerator = &m_names;
		TheNameKeyGenerator->init();
		TheWindowManager = &m_windows;
	}

	virtual void TearDown() override
	{
		TheWindowManager = m_previousWindows;
		TheNameKeyGenerator = m_previousNames;
	}

	NameKeyGenerator m_names;
	NoWindowsManager m_windows;
	NameKeyGenerator *m_previousNames;
	GameWindowManager *m_previousWindows;
};

TEST_F(GenOnlineTransitionMissingWindow, SkipsAnEntryWhoseWindowDoesNotExist)
{
	TransitionWindow *entry = newEntry("MainMenu.wnd:ButtonWorldBuilder", BUTTON_TRANSITION_FLASH);
	EXPECT_FALSE(entry->init());
	EXPECT_EQ(entry->m_win, nullptr);
	EXPECT_EQ(entry->m_transition, nullptr);
	EXPECT_TRUE(entry->isFinished());

	entry->update(1);
	entry->draw();
	entry->skip();
	entry->reverse(10);
	entry->unlinkGameWindow(nullptr);
	EXPECT_EQ(entry->getTotalFrames(), 0);
	delete entry;
}

TEST_F(GenOnlineTransitionMissingWindow, RunsAWindowlessStyleWithoutItsWindow)
{
	TransitionWindow *entry = newEntry("MainMenu.wnd:NoSuchWindow", REVERSE_SOUND_TRANSITION);
	EXPECT_TRUE(entry->init());
	EXPECT_NE(entry->m_transition, nullptr);
	delete entry;
}

TEST_F(GenOnlineTransitionMissingWindow, GroupWithMissingWindowsFinishesWithoutDrawing)
{
	TransitionGroup group;
	group.addWindow(newEntry("MainMenu.wnd:ButtonWorldBuilder", BUTTON_TRANSITION_FLASH));
	group.addWindow(newEntry("MainMenu.wnd:StaticTextMissing", TEXT_TYPE_TRANSITION));
	group.addWindow(newEntry("MainMenu.wnd:WinMissing", MAINMENU_MEDIUM_SCALE_UP_TRANSITION));
	group.addWindow(newEntry("MainMenu.wnd:CountMissing", COUNT_UP_TRANSITION));

	group.init();
	group.draw();
	EXPECT_TRUE(group.isFinished());
	group.skip();
	group.reverse();
	group.draw();
	EXPECT_TRUE(group.isFinished());
}

TEST_F(GenOnlineTransitionMissingWindow, ReversingAnUnknownGroupDoesNothing)
{
	GameWindowTransitionsHandler handler;
	handler.init();
	handler.reverse("NoSuchGroup");
	EXPECT_TRUE(handler.isFinished());

	handler.setGroup("NoSuchGroup", FALSE);
	handler.reverse("NoSuchGroup");
	EXPECT_TRUE(handler.isFinished());
}
