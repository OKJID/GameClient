#pragma once

#include "Lib/BaseType.h"

#include <cstdint>

class GameWindow;

// The history and the entry line of one conversation, hosted by the communicator. The key is a DM peer or GroupConversationKey of a group id.
// The rect is relative to the parent. Showing another key or another size rebuilds the pane, showing the same one only moves it.
void GenOnlineConversationPaneShow(GameWindow *parent, int64_t key, Int left, Int top, Int width, Int height);
void GenOnlineConversationPaneHide();
// The key the pane shows, -1 while it is hidden.
int64_t GenOnlineConversationPaneKey();
// Forgets a conversation, and hides the pane when it shows that conversation.
void GenOnlineDockCloseConversation(int64_t conversationKey);
