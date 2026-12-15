#pragma once

#include "Lib/BaseType.h"

class GameWindow;

// The feedback screen: a bug report, balance note, feature request or other feedback with the build and match it was sent from.
// It shows only while the player is signed in and the service turns client.feedback.enabled on.
Bool GenOnlineFeedbackAvailable();
// Opens the screen over whatever is shown and reads the build and match it reports at that moment. After a match the screen
// reports the match that just ended instead of a running one.
void GenOnlineOpenFeedbackDialog(Bool afterMatch = FALSE);
void GenOnlineCloseFeedbackDialog();

// Adds a Send feedback button under the Options button of an Esc menu, with the look of that button, and moves the buttons under it
// down a row. A menu keeps its button, so a later call only shows or hides it.
void GenOnlineShowEscMenuFeedbackButton(GameWindow *optionsButton);
// TRUE for the Send feedback button of an Esc menu.
Bool GenOnlineIsEscMenuFeedbackButton(GameWindow *control);

// Keeps a Send feedback button in the bottom row of an online menu, in the place of slot `slot` of the row that runs from the
// first button to the last one, `slots` places apart, with the look of the last button. Call it every update of the menu.
void GenOnlineUpdateMenuFeedbackButton(GameWindow *first, GameWindow *last, Int slot, Int slots);
// TRUE for the Send feedback button of an online menu.
Bool GenOnlineIsMenuFeedbackButton(GameWindow *control);

// Keeps a Send feedback button in the bottom row of the score screen of the OK button, with the look of OK and before it.
// The shown buttons of the row share its width, so the row is laid out again whenever one of them shows or hides.
// Call it every update of the score screen.
void GenOnlineUpdateScoreScreenFeedbackButton(GameWindow *okButton);
// Forgets the row of a score screen that closes.
void GenOnlineForgetScoreScreenFeedbackButton();
// TRUE for the Send feedback button of a score screen.
Bool GenOnlineIsScoreScreenFeedbackButton(GameWindow *control);
