#!/bin/bash

# Run:
#   sh build_run_mac.sh                       # build + run
#   sh build_run_mac.sh --clean               # clean + build + run
#   sh build_run_mac.sh --screenshot          # build + run + screenshot after 12s
#   sh build_run_mac.sh --screenshot=8.5      # build + run + screenshot after 8.5s
#   sh build_run_mac.sh --test                # build + run tests
#   sh build_run_mac.sh --lldb                # build + run with lldb
#   sh build_run_mac.sh --release             # configure/build game with debug logging/crashing
#   sh build_run_mac.sh --crc_logs            # build + run with full crc logs
#   sh build_run_mac.sh --rep_def             # build + ran replay
#   sh build_run_mac.sh --mod=Contra007       # build + run with a mod (see MOD_PATH) Silent_Death | Apocalptic | ShockWave | RotR
#   sh build_run_mac.sh --eac                 # build with the genonline_eos plugin + run through the Easy Anti-Cheat bootstrapper
#   sh build_run_mac.sh --mod=X --buildmapcache  # build + write <install>/Maps/MapCache.ini from every visible map, then quit
#   sh build_run_mac.sh --dumphotkeys         # build + write Platform/MacOS/Build/Logs/hotkey-dump.json headless, then quit
#   sh build_run_mac.sh --dumphotkeys=/abs/path.json  # same, custom dump path (combine with --mod=X for a mod's set)
#   sh build_run_mac.sh --applyhotkeys=/abs/edit.json --dumphotkeys=/abs/path.json  # apply hotkey edits, then write a fresh dump

export PATH="/opt/homebrew/bin:$PATH"
export GENERALS_INSTALL_PATH="/Users/okji/dev/games/General Online Common"
# export GENERALS_INSTALL_PATH="/Users/okji/Documents/Generals Online"
REPLAY_NAME="00000000"
# REPLAY_NAME="my_side_00000000"
# REPLAY_NAME="opponent_side_00000000"

# ── Game Selection ──
# RUN_VANILLA picks the game, RUN_WB launches that game's WorldBuilder instead of the game.
RUN_VANILLA=false
RUN_WB=false

# ── Game Command-Line Flags ──
# Toggle on/off: true = pass to game, false = skip
GAME_FLAG_NOSHELLMAP=false
GAME_FLAG_QUICKSTART=false
GAME_FLAG_NOAUDIO=false
GAME_FLAG_WIN=false
GAME_FLAG_XRES=""       # e.g. "1024"
GAME_FLAG_YRES=""       # e.g. "768"
GAME_FPS_LIMIT=""       # "" = in-game setting, "0" = uncapped, below 60 is clamped up to 60
MOD_PATH=""


DO_CLEAN=false
DO_SCREENSHOT=false
DO_TEST=false
DO_LLDB=false
DO_CRC_LOGS=false
DO_BUILD_MAP_CACHE=false
DO_DUMP_HOTKEYS=false
HOTKEY_DUMP_FILE=""
HOTKEY_EDIT_FILE=""
DO_CONSOLE_LOGS=true
DO_DEBUG=true
DO_EAC=false
TEST_FILTER=""
SCREENSHOT_DELAY=""

for arg in "$@"; do
    case "$arg" in
        --clean)
            DO_CLEAN=true
            ;;
        --test)
            DO_TEST=true
            ;;
        --test=*)
            DO_TEST=true
            TEST_FILTER="${arg#--test=}"
            ;;
        --screenshot=*)
            DO_SCREENSHOT=true
            SCREENSHOT_DELAY="${arg#--screenshot=}"
            ;;
        --screenshot)
            DO_SCREENSHOT=true
            ;;
        --lldb)
            DO_LLDB=true
            ;;
        --release)
            DO_DEBUG=false
            ;;
        --crc_logs)
            DO_CRC_LOGS=true
            ;;
        --rep_def)
            DO_REPLAY_DEF=true
            ;;
        --buildmapcache)
            DO_BUILD_MAP_CACHE=true
            ;;
        --dumphotkeys=*)
            DO_DUMP_HOTKEYS=true
            HOTKEY_DUMP_FILE="${arg#--dumphotkeys=}"
            ;;
        --dumphotkeys)
            DO_DUMP_HOTKEYS=true
            ;;
        --applyhotkeys=*)
            HOTKEY_EDIT_FILE="${arg#--applyhotkeys=}"
            ;;
        --mod=*)
            MOD_PATH="${arg#--mod=}"
            ;;
        --eac)
            DO_EAC=true
            ;;
    esac
done

# Bind the Mac debug logging to the script's debug flag, unless explicitly overriden
if [ -z "$GENERALS_MAC_DEBUG" ]; then
    if [ "$DO_DEBUG" = true ]; then
        export GENERALS_MAC_DEBUG=1
    else
        export GENERALS_MAC_DEBUG=0
    fi
else
    export GENERALS_MAC_DEBUG="$GENERALS_MAC_DEBUG"
fi

if [ "$DO_CONSOLE_LOGS" = true ]; then
    export GENERALS_MAC_DEBUG_CONSOLE=1
else
    export GENERALS_MAC_DEBUG_CONSOLE=0
fi

if [ "$RUN_VANILLA" = true ]; then
    GAME_BUILD_DIR="build/macos/Generals"
    GAME_DATA_DIR="$HOME/Command and Conquer Generals Data"
    GAME_EXECUTABLE="genonline_generals"
    GAME_RESOURCE_DIR="$GENERALS_INSTALL_PATH/Command and Conquer Generals"
    STEAM_RESOURCE_DIR="$GENERALS_INSTALL_PATH/ZH_Generals"
    GENONLINE_GAME="generals"
    WB_EXECUTABLE="WorldBuilderV"
    WB_BUILD_OPTION="RTS_BUILD_GENERALS_WORLDBUILDER"
else
    GAME_BUILD_DIR="build/macos/GeneralsMD"
    GAME_DATA_DIR="$HOME/Command and Conquer Generals Zero Hour Data"
    GAME_EXECUTABLE="genonline_zerohour"
    GAME_RESOURCE_DIR="$GENERALS_INSTALL_PATH/Command and Conquer Generals Zero Hour"
    STEAM_RESOURCE_DIR="$GENERALS_INSTALL_PATH/Assets"
    GENONLINE_GAME="zerohour"
    WB_EXECUTABLE="WorldBuilderZH"
    WB_BUILD_OPTION="RTS_BUILD_ZEROHOUR_WORLDBUILDER"
fi
if [ ! -d "$GAME_RESOURCE_DIR" ] && [ -d "$STEAM_RESOURCE_DIR" ]; then
    GAME_RESOURCE_DIR="$STEAM_RESOURCE_DIR"
fi
export GENONLINE_ROOT_DIR="$GAME_DATA_DIR/GeneralsOnlineData"

if [ "$RUN_WB" = true ]; then
    GAME_NAME="$WB_EXECUTABLE"
    LOG_NAME="worldbuilder.log"
else
    GAME_NAME="$GAME_EXECUTABLE"
    LOG_NAME="game.log"
fi
GAME_BUNDLE="$GAME_BUILD_DIR/$GAME_NAME.app"
GAME_CMD="$GAME_BUNDLE/Contents/MacOS/$GAME_NAME"

if [ "$DO_CLEAN" = true ]; then
    echo "Cleaning build directory..."
    rm -rf build
fi

if [ ! -d "build/macos" ]; then
    echo "Configuring CMake preset..."
    cmake --preset macos
    if [ $? -ne 0 ]; then
        exit 1
    fi
fi

if [ "$RUN_WB" = true ]; then
    WB_BUILD_VALUE="ON"
else
    WB_BUILD_VALUE="OFF"
fi
echo "WorldBuilder target ($WB_BUILD_OPTION): $WB_BUILD_VALUE"
if [ "$DO_EAC" = true ]; then
    EAC_BUILD_VALUE="ON"
else
    EAC_BUILD_VALUE="OFF"
fi
echo "Easy Anti-Cheat (MACOS_GENONLINE_EAC): $EAC_BUILD_VALUE"
cmake -S . -B build/macos "-D$WB_BUILD_OPTION=$WB_BUILD_VALUE" "-DMACOS_GENONLINE_EAC=$EAC_BUILD_VALUE" > /dev/null
if [ $? -ne 0 ]; then
    exit 1
fi

echo "Building project..."
cmake --build build/macos
if [ $? -ne 0 ]; then
    exit 1
fi

# ── Test Mode ──
if [ "$DO_TEST" = true ]; then
    mkdir -p Platform/MacOS/Build/Logs
    TEST_LOG="Platform/MacOS/Build/Logs/test_results.log"
    echo ""
    echo "Running DX8→Metal Bridge Tests..."
    echo ""
    if [ -n "$TEST_FILTER" ]; then
        ./build/macos/Platform/MacOS/Tests/metal_bridge_tests "$TEST_FILTER" 2>&1 | tee "$TEST_LOG"
    else
        ./build/macos/Platform/MacOS/Tests/metal_bridge_tests 2>&1 | tee "$TEST_LOG"
    fi
    TEST_EXIT=${PIPESTATUS[0]}
    echo ""
    echo "Test log saved to: $TEST_LOG"
    exit $TEST_EXIT
fi

# ── Generals Online Data Pack ──
# Players get this pack with the community patch, a development run packs GenOnline/data itself.
GENONLINE_PACK_DIR="build/macos/genonline_data"
if ! python3 GenOnline/tools/pack_genonline_data.py "$GENONLINE_GAME" mac "$GENONLINE_PACK_DIR"; then
    exit 1
fi
if ! cp -f "$GENONLINE_PACK_DIR/genonline_$GENONLINE_GAME@mac.gpk" "$GAME_RESOURCE_DIR/Data/genonline_$GENONLINE_GAME.gpk"; then
    exit 1
fi

sleep 1

LOG_DIR="Platform/MacOS/Build/Logs"
LOG_FILE="$LOG_DIR/$LOG_NAME"
LOG_KEEP=5

if [ "$DO_DUMP_HOTKEYS" = true ]; then
    [ -z "$HOTKEY_DUMP_FILE" ] && HOTKEY_DUMP_FILE="$LOG_DIR/hotkey-dump.json"
    case "$HOTKEY_DUMP_FILE" in
        /*) ;;
        *) HOTKEY_DUMP_FILE="$PWD/$HOTKEY_DUMP_FILE" ;;
    esac
    mkdir -p "$(dirname "$HOTKEY_DUMP_FILE")"
    rm -f "$HOTKEY_DUMP_FILE"
fi

if [ -n "$HOTKEY_EDIT_FILE" ]; then
    case "$HOTKEY_EDIT_FILE" in
        /*) ;;
        *) HOTKEY_EDIT_FILE="$PWD/$HOTKEY_EDIT_FILE" ;;
    esac
    if [ ! -f "$HOTKEY_EDIT_FILE" ]; then
        echo "ERROR: hotkey edit file not found: $HOTKEY_EDIT_FILE"
        exit 1
    fi
fi

if [ -f "$LOG_FILE" ]; then
    gen=$((LOG_KEEP - 1))
    while [ $gen -ge 3 ]; do
        [ -f "$LOG_FILE.bak$((gen - 1))" ] && mv "$LOG_FILE.bak$((gen - 1))" "$LOG_FILE.bak$gen"
        gen=$((gen - 1))
    done
    [ -f "$LOG_FILE.bak" ] && mv "$LOG_FILE.bak" "$LOG_FILE.bak2"
    cp "$LOG_FILE" "$LOG_FILE.bak"
    rm -f "$LOG_FILE"
    echo "Logs rotated: $LOG_NAME → $LOG_NAME.bak (keeping $LOG_KEEP runs)"
fi

echo "Selected game: $GAME_NAME"

echo "Killing previous $GAME_NAME instances..."
if [ "$RUN_WB" = true ]; then
    killall -9 WorldBuilderZH 2>/dev/null
    killall -9 WorldBuilderV 2>/dev/null
else
    killall -9 genonline_zerohour 2>/dev/null
    killall -9 genonline_generals 2>/dev/null
fi
killall -9 lldb 2>/dev/null

sleep 1

EXTRACT_FOLDER="temp_mac_logs"
if [ "$REPLAY_NAME" != "00000000" ]; then
    EXTRACT_FOLDER="${EXTRACT_FOLDER}_${REPLAY_NAME}"
fi

if [ "$DO_CRC_LOGS" = true ]; then
    echo "Clearing old CRC logs..."
    mkdir -p "$PWD/.agent/$EXTRACT_FOLDER"
    rm -rf "$PWD/.agent/$EXTRACT_FOLDER/CRCLogs"/* 2>/dev/null
    rm -rf "$PWD/.agent/$EXTRACT_FOLDER/CRCLogs2"/* 2>/dev/null
    mkdir -p "$PWD/.agent/$EXTRACT_FOLDER/CRCLogs"
    mkdir -p "$PWD/.agent/$EXTRACT_FOLDER/CRCLogs2"
fi


# Purge previous-run diagnostics from the game dir BEFORE the run, so append-mode
# ("a") diags never mix two runs. Same patterns the gather step collects below.
# The replay (.rep) is explicitly preserved. Only when collecting CRC logs.
if [ "$DO_CRC_LOGS" = true ]; then
    echo "Purging previous-run diagnostic logs from game dir (keeping replay)..."
    find "$GENERALS_INSTALL_PATH" -maxdepth 2 -type f \( -name "*Diag*.txt" -o -name "*Log*.txt" -o -name "*Debug*.txt" \) ! -name "*.rep" -delete 2>/dev/null
    rm -rf "$PWD/CRCLogs" 2>/dev/null
fi

# Copy splash screen into app bundle
SPLASH_SRC="Platform/MacOS/Launcher/assets/Install_Final.bmp"
if [ "$RUN_WB" != true ] && [ -f "$SPLASH_SRC" ]; then
    mkdir -p "$GAME_BUNDLE/Contents/Resources"
    cp -f "$SPLASH_SRC" "$GAME_BUNDLE/Contents/Resources/Install_Final.bmp"
fi

# Copy intro port credit medallion into app bundle
MEDALLION_SRC="Platform/MacOS/Launcher/assets/medallion_logo.png"
if [ "$RUN_WB" != true ] && [ -f "$MEDALLION_SRC" ]; then
    mkdir -p "$GAME_BUNDLE/Contents/Resources"
    cp -f "$MEDALLION_SRC" "$GAME_BUNDLE/Contents/Resources/medallion_logo.png"
fi

# Sign the game as the release does, so the Keychain keeps its permission across rebuilds
GAME_SIGNING_IDENTITY="Developer ID Application: Dmytriy Okladnoy (GUDMPDW2D2)"
GAME_SIGNING_IDENTIFIER="com.playgenerals.online"
if [ "$RUN_WB" != true ] && security find-identity -v -p codesigning | grep -qF "$GAME_SIGNING_IDENTITY"; then
    if ! codesign --force --identifier "$GAME_SIGNING_IDENTIFIER" -s "$GAME_SIGNING_IDENTITY" "$GAME_BUNDLE"; then
        exit 1
    fi
fi

export GENERALS_FPS_LIMIT="$GAME_FPS_LIMIT"

# Screenshot delay (default 12s)
if [ -z "$SCREENSHOT_DELAY" ]; then
    SCREENSHOT_DELAY=12
fi

# ── Build Game Args ──
GAME_ARGS=()
[ "$GAME_FLAG_NOSHELLMAP" = true ] && GAME_ARGS+=(-noshellmap)
[ "$GAME_FLAG_QUICKSTART" = true ] && GAME_ARGS+=(-quickstart)
[ "$GAME_FLAG_NOAUDIO" = true ]    && GAME_ARGS+=(-noaudio)
[ "$GAME_FLAG_WIN" = true ]        && GAME_ARGS+=(-win)
[ -n "$GAME_FLAG_XRES" ]           && GAME_ARGS+=(-xRes "$GAME_FLAG_XRES")
[ -n "$GAME_FLAG_YRES" ]           && GAME_ARGS+=(-yRes "$GAME_FLAG_YRES")
[ "$DO_REPLAY_DEF" = true ]        && GAME_ARGS+=(-headless -replay "${REPLAY_NAME}.rep")
[ "$DO_CRC_LOGS" = true ]          && GAME_ARGS+=(-saveDebugCRCPerFrame "$PWD/.agent/$EXTRACT_FOLDER/CRCLogs" -keepCRCSave -logObjectCRCs -logRandom)
[ "$DO_BUILD_MAP_CACHE" = true ]   && GAME_ARGS+=(-buildmapcache)
[ "$DO_DUMP_HOTKEYS" = true ]      && GAME_ARGS+=(-headless -dumpHotkeys "$HOTKEY_DUMP_FILE")
[ -n "$HOTKEY_EDIT_FILE" ]         && GAME_ARGS+=(-headless -applyHotkeys "$HOTKEY_EDIT_FILE")

if [ -n "$MOD_PATH" ]; then
    case "$MOD_PATH" in
        /*) ;;
        *) MOD_PATH="$GENERALS_INSTALL_PATH/Mods/$MOD_PATH" ;;
    esac

    if [ -d "$MOD_PATH" ]; then
        MOD_PATH="$MOD_PATH/config.json"
    fi

    if [ ! -f "$MOD_PATH" ]; then
        echo "ERROR: mod manifest not found: $MOD_PATH"
        exit 1
    fi

    echo "Mod: $MOD_PATH"
    GAME_ARGS+=(-mod "$MOD_PATH")
fi

# Zero Hour without a mod loads the community patch of Generals Online, as the launcher does
if [ -z "$MOD_PATH" ] && [ "$GENONLINE_GAME" = "zerohour" ] && [ "$RUN_WB" != true ] && [ -f "$GAME_RESOURCE_DIR/Data/community_patch.gpk" ]; then
    GAME_ARGS+=(-settings '{"data":{"include":["data/genonline_zerohour.gpk","data/community_patch.gpk"]}}')
fi

# The plugin list rides on a settings overlay, so the run never rewrites settings.client.json
EAC_BOOTSTRAPPER="$GAME_BUNDLE/Contents/start_protected_game.app/Contents/MacOS/start_protected_game"
if [ "$DO_EAC" = true ] && [ "$RUN_WB" != true ]; then
    if [ ! -x "$EAC_BOOTSTRAPPER" ]; then
        echo "ERROR: Easy Anti-Cheat bootstrapper not found at $EAC_BOOTSTRAPPER"
        echo "       The build stages it only when the EOS client pair is in the environment or in Firebase."
        exit 1
    fi
    GAME_ARGS+=(-settings '{"plugins":[{"name":"genonline_eos","anticheat":true}]}')
fi

if [ ! -x "$GAME_CMD" ]; then
    echo "ERROR: $GAME_NAME executable not found at $GAME_CMD"
    echo "       Check RUN_VANILLA and RUN_WB in the Game Selection section."
    exit 1
fi

if [ ${#GAME_ARGS[@]} -gt 0 ]; then
    echo "Game args: ${GAME_ARGS[*]}"
fi

OPEN_ENV=(
    --env GENERALS_INSTALL_PATH="$GENERALS_INSTALL_PATH"
    --env GENERALS_FPS_LIMIT="$GENERALS_FPS_LIMIT"
    --env GENERALS_MAC_DEBUG="$GENERALS_MAC_DEBUG"
    --env GENERALS_MAC_DEBUG_CONSOLE="$GENERALS_MAC_DEBUG_CONSOLE"
    --env GENONLINE_ROOT_DIR="$GENONLINE_ROOT_DIR"
)

echo "Starting game..."
if [ "$DO_LLDB" = true ]; then
    echo "Launching under lldb (attach-on-start)..."
    echo "  lldb will attach as soon as the app launches via 'open'"
    echo "  After crash: type 'bt' for backtrace, 'bt all' for all threads"
    LLDB_LOG="$PWD/Platform/MacOS/Build/Logs/lldb_logs.log"
    # Start lldb waiting for process, then launch .app via open
    lldb -n "$GAME_NAME" --wait-for -o "continue" &
    LLDB_PID=$!
    sleep 1
    if [ ${#GAME_ARGS[@]} -gt 0 ]; then
        open -n "$GAME_BUNDLE" --stdout "$LLDB_LOG" --stderr "$LLDB_LOG" "${OPEN_ENV[@]}" --args "${GAME_ARGS[@]}"
    else
        open -n "$GAME_BUNDLE" --stdout "$LLDB_LOG" --stderr "$LLDB_LOG" "${OPEN_ENV[@]}"
    fi
    wait $LLDB_PID
elif [ "$DO_SCREENSHOT" = true ]; then
    "$GAME_CMD" "${GAME_ARGS[@]}" > "$LOG_FILE" 2>&1 &
    GAME_PID=$!
    echo "Waiting ${SCREENSHOT_DELAY}s for game to load..."
    sleep ${SCREENSHOT_DELAY}
    python3 Platform/MacOS/Build/screenshot.py --pid $GAME_PID
    echo "Killing game (pid=$GAME_PID)..."
    kill $GAME_PID 2>/dev/null
    wait $GAME_PID 2>/dev/null
elif [ "$DO_EAC" = true ] && [ "$RUN_WB" != true ]; then
    # The bootstrapper starts the game as its own process and exits, so the run waits for the game itself
    "$EAC_BOOTSTRAPPER" "-anticheat_settings=Settings_$GAME_EXECUTABLE.json" "${GAME_ARGS[@]}" > "$LOG_FILE" 2>&1
    GAME_PID=$(pgrep -n -f "$GAME_EXECUTABLE.app/Contents/.*MacOS/$GAME_EXECUTABLE")
    if [ -z "$GAME_PID" ]; then
        echo "ERROR: the bootstrapper did not start the game, see ~/Library/Caches/com.epicgames.easyanticheat/*/*/anticheatlauncher.log"
        exit 1
    fi
    echo "Game started by the Easy Anti-Cheat bootstrapper (pid=$GAME_PID), waiting for it to exit..."
    while kill -0 "$GAME_PID" 2>/dev/null; do
        sleep 1
    done
else
    if [ ${#GAME_ARGS[@]} -gt 0 ]; then
        open -W -n "$GAME_BUNDLE" --stdout "$PWD/$LOG_FILE" --stderr "$PWD/$LOG_FILE" "${OPEN_ENV[@]}" --args "${GAME_ARGS[@]}"
    else
        open -W -n "$GAME_BUNDLE" --stdout "$PWD/$LOG_FILE" --stderr "$PWD/$LOG_FILE" "${OPEN_ENV[@]}"
    fi
fi

if [ "$DO_CRC_LOGS" = true ]; then
    echo "Gathering diagnostic logs from $GENERALS_INSTALL_PATH to .agent/$EXTRACT_FOLDER/..."
    mkdir -p "$PWD/.agent/$EXTRACT_FOLDER"
    # Copy (not move) so the logs remain in the game dir for later inspection;
    # the purge step before the next run clears them so nothing accumulates.
    find "$GENERALS_INSTALL_PATH" -maxdepth 2 -type f \( -name "*Diag*.txt" -o -name "*Log*.txt" -o -name "*Debug*.txt" \) -exec cp {} "$PWD/.agent/$EXTRACT_FOLDER/" \; 2>/dev/null
    
    if [ -d "$PWD/CRCLogs" ]; then
        rm -rf "$PWD/.agent/$EXTRACT_FOLDER/CRCLogs"
        mv "$PWD/CRCLogs" "$PWD/.agent/$EXTRACT_FOLDER/"
    fi

    REPLAY_DIR="$GAME_DATA_DIR/Replays"
    if [ -n "$MOD_PATH" ]; then
        REPLAY_DIR="$REPLAY_DIR/$(basename "$(dirname "$MOD_PATH")")"
    fi
    REPLAY_FILE="$REPLAY_DIR/${REPLAY_NAME}.rep"
    if [ -f "$REPLAY_FILE" ]; then
        cp -f "$REPLAY_FILE" "$PWD/.agent/$EXTRACT_FOLDER/${REPLAY_NAME}.rep"
        echo "Copied last replay: ${REPLAY_NAME}.rep"
    fi
    
    echo "Logs successfully collected into .agent/$EXTRACT_FOLDER/"
fi

if [ "$DO_DUMP_HOTKEYS" = true ]; then
    if [ -f "$HOTKEY_DUMP_FILE" ]; then
        echo "Hotkey dump written: $HOTKEY_DUMP_FILE"
    else
        echo "ERROR: hotkey dump not written, see $LOG_FILE (grep 'HotkeyDump -')"
    fi
fi

if [ -n "$HOTKEY_EDIT_FILE" ]; then
    grep -h "HotkeyApply -" "$LOG_FILE"
fi
