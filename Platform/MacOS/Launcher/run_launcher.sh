#!/bin/bash

# Run the assembled Generals Online.app with logs piped to terminal.
#
# Run:
#   sh run_launcher.sh
#   sh run_launcher.sh --refresh_swift             # recompile the Swift launcher first
#   sh run_launcher.sh 2>&1 | tee launcher.log     # also save to file

# pkill -SEGV -x 'genonline_zerohour|genonline_generals'

LAUNCHER_NAME="GeneralsLauncher"
APP_DIR="build/dist/Generals Online.app"
APP_PATH="$APP_DIR/Contents/MacOS/$LAUNCHER_NAME"
RESOURCES_DIR="$APP_DIR/Contents/Resources"
LAUNCHER_ASSETS="background.png background_mod.png dir_image.png author_logo.png medallion_logo.png mod_banner_default.png hacker.png worldbuilder_zh.png worldbuilder_generals.png worldbuilder_mod.png worldbuilder_own_mod.png Install_Final.bmp"
API_SNAPSHOTS_DIR="../../../Dependencies/general_online_zh/public/api"
SIGNING_IDENTITY="Developer ID Application: Dmytriy Okladnoy (GUDMPDW2D2)"
REFRESH_SWIFT=0

for arg in "$@"; do
    case "$arg" in
        --refresh_swift) REFRESH_SWIFT=1 ;;
        *) echo "🚨 ERROR: Unknown option: $arg"; exit 1 ;;
    esac
done

if [ ! -d "$APP_DIR" ]; then
    echo "🚨 ERROR: Distribution bundle not found at: $APP_DIR"
    echo "Run 'sh assemble_distribution.sh' first."
    exit 1
fi

if [ "$REFRESH_SWIFT" -eq 1 ]; then
    echo "🔨 Recompiling the Swift launcher..."
    killall "$LAUNCHER_NAME" 2>/dev/null || true

    swiftc $(find Sources -name "*.swift") \
           -o "$APP_PATH" \
           -target arm64-apple-macosx13.0

    if [ $? -ne 0 ]; then
        echo "❌ Swift compilation failed!"
        exit 1
    fi

    echo "🎨 Refreshing launcher assets..."
    for asset in $LAUNCHER_ASSETS; do
        cp "assets/$asset" "$RESOURCES_DIR/$asset" 2>/dev/null || true
    done

    echo "🗂️ Refreshing API snapshots..."
    mkdir -p "$RESOURCES_DIR/api"
    cp "$API_SNAPSHOTS_DIR"/*.json "$RESOURCES_DIR/api/"

    # The nested binaries keep their signatures; only the launcher and the
    # resources are new. The same identity keeps the macOS permissions granted.
    echo "🔏 Re-signing the bundle..."
    codesign --force --options runtime -s "$SIGNING_IDENTITY" "$APP_DIR"
fi

if [ ! -f "$APP_PATH" ]; then
    echo "🚨 ERROR: Launcher not found at: $APP_PATH"
    echo "Run 'sh assemble_distribution.sh' first."
    exit 1
fi

killall "$LAUNCHER_NAME" 2>/dev/null || true

echo "🚀 Launching from distribution bundle..."
echo "==========================================="
"$APP_PATH"
