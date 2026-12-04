# Core GameEngine code needs a game to compile, so g_googletest and z_googletest compile these sources.
set(COREI_GOOGLETEST_SRC
    GoogleTestMain.cpp
    GameEngine/Common/AsciiStringTest.cpp
    GameEngine/Common/FramePacerTest.cpp
    GameEngine/Common/FileSystemTest.cpp
    GameEngine/Common/FileSystemTestFixture.h
    GameEngine/Common/INITest.cpp
    GameEngine/GameClient/DisplayStringDummyTest.cpp
    GameEngine/GameClient/GenOnlineChatSpansTest.cpp
    GameEngine/GameClient/GenOnlineMotdImagesTest.cpp
    GameEngine/GameClient/GenOnlineMotdTest.cpp
    GameEngine/GameClient/GenOnlineRankProgressTest.cpp
    GameEngine/GameClient/GenOnlineScrollScaleTest.cpp
    GameEngine/GameLogic/PathfindHierarchyTest.cpp
    GameEngine/GameLogic/PathfindTieBreakingTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineSlotValidationTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineLocalApiPipeTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineFailureTextTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlinePluginRolesTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineRealtimeTimeoutTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineClientFileGameFolderTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineClientFileOverlayTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineTestProfile.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlinePresenceTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineCameraDefaultViewTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineModerationKickTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineChatMuteTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineGlobalStatsTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineMatchReportTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineStaffActionsTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineAnticheatReportTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineNameTagTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineChatFilterTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineChatFilterListTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineOptionValuesTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineRegionPingTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlinePortalUpdateTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineMatchUploadsTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineMeshReconnectTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineMeshRaceTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineBadgesTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineDirectMessageUnreadTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineRealtimeEventLogTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineLobbyGameTest.cpp
    GameEngine/GameNetwork/GenOnline/GenOnlineMapVotesTest.cpp
    GameEngine/GameNetwork/NetCommandWrapperListTest.cpp
    GameEngineDevice/StdDevice/Common/StdLocalFileSystemTest.cpp
    Libraries/Compression/CompressionManagerTest.cpp
    Libraries/WWVegas/WW3D2/GenOnlineRawAnimStepTest.cpp
    Libraries/WWVegas/WW3D2/TextureAtlasTest.cpp
    Libraries/WWVegas/WW3D2/hlod_test.cpp
    Libraries/WWVegas/WW3D2/soundrobj_test.cpp
    Libraries/WWVegas/WWMath/WWMathCalls.h
    Libraries/WWVegas/WWMath/WWMathDumps.h
    Libraries/WWVegas/WWMath/WWMathKeys.h
    Libraries/WWVegas/WWMath/WWMathTest.cpp
    Libraries/WWVegas/WWMath/WWMathTestCase.h
)

add_library(corei_googletest INTERFACE)

target_sources(corei_googletest INTERFACE ${COREI_GOOGLETEST_SRC})

target_link_libraries(corei_googletest INTERFACE
    comctl32
    depsi_googletest
    GTest::gtest
    imm32
    vfw32
    winmm
)
