#!/bin/bash

# Assemble the final macOS distribution package (.zip + .dmg)
# Requires a successful CMake build of the game first.
#
# Run standalone (from Platform/MacOS/Launcher/):
#   sh assemble_distribution.sh
#
# Or via the root build script:
#   sh build_mac.sh --launcher            # build + assemble
#   sh build_mac.sh --launcher --clean    # clean build + assemble
#
# Prerequisites:
#   - dylibbundler  (brew install dylibbundler)
#   - create-dmg    (brew install create-dmg)  — optional, for premium DMG
#   - the Developer ID Application and Developer ID Installer certificates of
#     team GUDMPDW2D2 in the keychain
#   - the notary keychain profile "generals-online", set up once with
#     xcrun notarytool store-credentials generals-online --apple-id <Apple ID> --team-id GUDMPDW2D2

VERSION="3.0.4"
BUILD="54"

if [ -f ".env" ]; then
    set -a
    . ./.env
    set +a
fi

LAUNCHER_NAME="GeneralsLauncher"
FINAL_APP_NAME="Generals Online"
CMAKE_APP_DIR="../../../build/macos/GeneralsMD/genonline_zerohour.app"
CMAKE_VANILLA_APP_DIR="../../../build/macos/Generals/genonline_generals.app"
VANILLA_BINARY_NAME="genonline_generals"
CMAKE_WORLDBUILDER_ZH_APP_DIR="../../../build/macos/GeneralsMD/WorldBuilderZH.app"
WORLDBUILDER_ZH_BINARY_NAME="WorldBuilderZH"
CMAKE_WORLDBUILDER_V_APP_DIR="../../../build/macos/Generals/WorldBuilderV.app"
WORLDBUILDER_V_BINARY_NAME="WorldBuilderV"
DIST_DIR="build/dist"
OUTPUTS_DIR="outputs"
FINAL_APP_DIR="$DIST_DIR/$FINAL_APP_NAME.app"
ZIP_NAME="Generals_Online_macOS.zip"
DMG_NAME="Generals_Online_macOS.dmg"
INSTRUCTIONS_NAME="Instructions.html"
SIGNING_IDENTITY="Developer ID Application: Dmytriy Okladnoy (GUDMPDW2D2)"
INSTALLER_IDENTITY="Developer ID Installer: Dmytriy Okladnoy (GUDMPDW2D2)"
NOTARY_PROFILE="generals-online"
NOTARIZATION_ARCHIVE="$DIST_DIR/notarization.zip"
PKG_NAME="Generals_Online_macOS.pkg"
PKG_IDENTIFIER="com.playgenerals.online.pkg"
PKG_WORK_DIR="build/installer"
PKG_ROOT="$PKG_WORK_DIR/root"
PKG_COMPONENTS="$PKG_WORK_DIR/components.plist"
PKG_COMPONENT_NAME="GeneralsOnline.pkg"
PKG_DISTRIBUTION="$PKG_WORK_DIR/distribution.xml"
PKG_SCRIPTS_DIR="installer/scripts"
PLUGIN_MANIFEST_SCRIPT="../../../Dependencies/genonline-plugin-sdk/cmake/GeneratePluginManifest.cmake"
PLUGIN_SIGNING_KEY="$HOME/.minisign/genonline_plugins_macos.key"
PLUGIN_SIGNING_KEY_SECRET="GENONLINE_PLUGIN_SIGNING_KEY_MACOS"
EAC_BOOTSTRAPPER_ENTITLEMENTS="EacBootstrapper.entitlements"
EAC_GAME_ENTITLEMENTS="EacGame.entitlements"
EAC_PRIVATE_KEY="$HOME/.eac/genonline/base_private.key"
EAC_CERTIFICATE="$HOME/.eac/genonline/base_public.cer"
EAC_CATALOG_CONFIG="anticheat_integritytool.cfg"
EAC_TOOLS_ARCHIVE="../../../Dependencies/eac_plugin/EOS/Tools/EOS_AntiCheatTools-mac-2.2.0.zip"
EAC_TOOLS_DIR="build/eac_tools"
INSTRUCTIONS_BUILDER="../../../Dependencies/general_online_zh/build.sh"
API_SNAPSHOTS_DIR="../../../Dependencies/general_online_zh/public/api"
DONATION_ICONS_INLINER="../../../Dependencies/general_online_zh/scripts/put_svg_string.sh"
SECRET_READER="../../../Dependencies/general_online_zh/scripts/read_secret.sh"
BUNDLE_SECRETS="GO_GA_MEASUREMENT_ID GO_GA_API_SECRET GO_UPDATE_PUBLIC_KEY"

# A key missing from .env comes from the Firebase secrets of the private site
# repository. Without that repository or without firebase login the build
# goes on and the matching feature stays disabled.
load_bundle_secret() {
    name="$1"
    eval "current=\${$name}"
    if [ -n "$current" ]; then
        echo "   🔑 $name ← .env"
        return
    fi

    if [ ! -f "$SECRET_READER" ]; then
        echo "   ⚠️ $name: not in .env and $SECRET_READER not found"
        return
    fi

    if ! value=$(sh "$SECRET_READER" "$name"); then
        echo "   ⚠️ $name: not in .env and not readable from Firebase"
        return
    fi

    eval "$name=\$value"
    echo "   🔑 $name ← Firebase"
}

echo "=========================================="
echo "📦 Assembling Final Distribution Package"
echo "=========================================="

echo "🔑 Loading bundle secrets..."
for name in $BUNDLE_SECRETS; do
    load_bundle_secret "$name"
done

echo "🧹 Cleaning previous distribution..."
killall "$LAUNCHER_NAME" 2>/dev/null || true
rm -rf "$DIST_DIR" "$OUTPUTS_DIR"
mkdir -p "$DIST_DIR"
mkdir -p "$OUTPUTS_DIR"

if [ ! -d "$CMAKE_APP_DIR" ]; then
    echo "🚨 ERROR: CMake game build not found at $CMAKE_APP_DIR!"
    echo "Please build the game using CMake first."
    exit 1
fi

echo "📂 Copying game build to distribution folder..."
cp -R "$CMAKE_APP_DIR" "$FINAL_APP_DIR"

CONTENTS_DIR="$FINAL_APP_DIR/Contents"
MACOS_DIR="$CONTENTS_DIR/MacOS"
RESOURCES_DIR="$CONTENTS_DIR/Resources"
FRAMEWORKS_DIR="$CONTENTS_DIR/Frameworks"
GAME_BINARY="$MACOS_DIR/genonline_zerohour"
VANILLA_BINARY="$MACOS_DIR/$VANILLA_BINARY_NAME"
EAC_BOOTSTRAPPER="$CONTENTS_DIR/start_protected_game.app"

# The launcher picks the Easy Anti-Cheat settings of a game binary by this name.
eac_settings_name() {
    echo "Settings_$1.json"
}

# Both games share this shell: their Resources are byte-identical and classic
# Generals carries no libraries of its own, so it needs only its binary here.
if [ -f "$CMAKE_VANILLA_APP_DIR/Contents/MacOS/$VANILLA_BINARY_NAME" ]; then
    echo "📂 Adding classic Generals binary..."
    cp "$CMAKE_VANILLA_APP_DIR/Contents/MacOS/$VANILLA_BINARY_NAME" "$VANILLA_BINARY"
    # Both games share the Easy Anti-Cheat bootstrapper, each with its own settings file.
    VANILLA_EAC_SETTINGS="$CMAKE_VANILLA_APP_DIR/Contents/EasyAntiCheat/$(eac_settings_name "$VANILLA_BINARY_NAME")"
    if [ -f "$VANILLA_EAC_SETTINGS" ] && [ -d "$CONTENTS_DIR/EasyAntiCheat" ]; then
        cp "$VANILLA_EAC_SETTINGS" "$CONTENTS_DIR/EasyAntiCheat/"
    fi
else
    echo "⚠️ Warning: $CMAKE_VANILLA_APP_DIR not built, shipping Zero Hour only."
    VANILLA_BINARY=""
fi

# Each game's WorldBuilder runs from the same shell as the games; it needs its
# binary and the dialog resources it loads from Resources/<binary name>.
add_worldbuilder() {
    app_dir="$1"
    binary_name="$2"
    if [ ! -f "$app_dir/Contents/MacOS/$binary_name" ]; then
        echo "⚠️ Warning: $app_dir not built, shipping without $binary_name."
        return 1
    fi
    echo "📂 Adding $binary_name..."
    cp "$app_dir/Contents/MacOS/$binary_name" "$MACOS_DIR/$binary_name"
    cp -R "$app_dir/Contents/Resources/$binary_name" "$RESOURCES_DIR/$binary_name"
}

WORLDBUILDER_ZH_BINARY="$MACOS_DIR/$WORLDBUILDER_ZH_BINARY_NAME"
add_worldbuilder "$CMAKE_WORLDBUILDER_ZH_APP_DIR" "$WORLDBUILDER_ZH_BINARY_NAME" || WORLDBUILDER_ZH_BINARY=""

WORLDBUILDER_V_BINARY="$MACOS_DIR/$WORLDBUILDER_V_BINARY_NAME"
add_worldbuilder "$CMAKE_WORLDBUILDER_V_APP_DIR" "$WORLDBUILDER_V_BINARY_NAME" || WORLDBUILDER_V_BINARY=""

echo "📦 [1/7] Bundling third-party dynamic libraries..."
export PATH="/opt/homebrew/bin:$PATH"

if ! command -v dylibbundler &>/dev/null; then
    echo "🚨 ERROR: dylibbundler not found. Install with: brew install dylibbundler"
    exit 1
fi

set -- -x "$GAME_BINARY"
if [ -n "$VANILLA_BINARY" ]; then
    set -- "$@" -x "$VANILLA_BINARY"
fi
if [ -n "$WORLDBUILDER_ZH_BINARY" ]; then
    set -- "$@" -x "$WORLDBUILDER_ZH_BINARY"
fi
if [ -n "$WORLDBUILDER_V_BINARY" ]; then
    set -- "$@" -x "$WORLDBUILDER_V_BINARY"
fi

dylibbundler -od -b "$@" \
    -d "$FRAMEWORKS_DIR" \
    -p @executable_path/../Frameworks/

if [ $? -ne 0 ]; then
    echo "❌ dylibbundler failed!"
    exit 1
fi

echo "🔒 [2/7] Cleaning RPATHs..."

retarget_rpaths() {
    binary="$1"
    existing=$(otool -l "$binary" | grep -A 2 LC_RPATH | awk '/path / {print $2}')
    for rp in $existing; do
        while install_name_tool -delete_rpath "$rp" "$binary" 2>/dev/null; do true; done
    done
    install_name_tool -add_rpath "@executable_path/../Frameworks/" "$binary"
}

retarget_rpaths "$GAME_BINARY"
if [ -n "$VANILLA_BINARY" ]; then
    retarget_rpaths "$VANILLA_BINARY"
fi
if [ -n "$WORLDBUILDER_ZH_BINARY" ]; then
    retarget_rpaths "$WORLDBUILDER_ZH_BINARY"
fi
if [ -n "$WORLDBUILDER_V_BINARY" ]; then
    retarget_rpaths "$WORLDBUILDER_V_BINARY"
fi

echo "🔨 [3/7] Compiling Swift Launcher into the package..."
swiftc $(find Sources -name "*.swift") \
       -o "$MACOS_DIR/$LAUNCHER_NAME" \
       -target arm64-apple-macosx13.0

if [ $? -ne 0 ]; then
    echo "❌ Swift compilation failed!"
    exit 1
fi

echo "🎨 [4/7] Injecting Launcher UI assets and patching..."
cp assets/background.png "$RESOURCES_DIR/background.png" 2>/dev/null || true
cp assets/background_mod.png "$RESOURCES_DIR/background_mod.png" 2>/dev/null || true
cp assets/dir_image.png "$RESOURCES_DIR/dir_image.png" 2>/dev/null || true
cp assets/author_logo.png "$RESOURCES_DIR/author_logo.png" 2>/dev/null || true
cp assets/medallion_logo.png "$RESOURCES_DIR/medallion_logo.png" 2>/dev/null || true
cp assets/mod_banner_default.png "$RESOURCES_DIR/mod_banner_default.png" 2>/dev/null || true
cp assets/hacker.png "$RESOURCES_DIR/hacker.png" 2>/dev/null || true
cp assets/worldbuilder_zh.png "$RESOURCES_DIR/worldbuilder_zh.png" 2>/dev/null || true
cp assets/worldbuilder_generals.png "$RESOURCES_DIR/worldbuilder_generals.png" 2>/dev/null || true
cp assets/worldbuilder_mod.png "$RESOURCES_DIR/worldbuilder_mod.png" 2>/dev/null || true
cp assets/worldbuilder_own_mod.png "$RESOURCES_DIR/worldbuilder_own_mod.png" 2>/dev/null || true
cp assets/Install_Final.bmp "$RESOURCES_DIR/Install_Final.bmp" 2>/dev/null || true
cp Generals.png "$RESOURCES_DIR/AppIcon.png" 2>/dev/null || true

# The launcher reads the API only through its cache and seeds that cache from these
# snapshots, so a bundle without them cannot start offline.
echo "🎨 Inlining donation icons into the donations.json snapshot..."
if ! sh "$DONATION_ICONS_INLINER"; then
    echo "🚨 ERROR: Donation icons could not be inlined into donations.json"
    exit 1
fi

API_SNAPSHOTS=$(find "$API_SNAPSHOTS_DIR" -maxdepth 1 -name "*.json")
if [ -z "$API_SNAPSHOTS" ]; then
    echo "🚨 ERROR: No API snapshots found in $API_SNAPSHOTS_DIR"
    exit 1
fi

mkdir -p "$RESOURCES_DIR/api"
cp $API_SNAPSHOTS "$RESOURCES_DIR/api/"
ls "$RESOURCES_DIR/api" | sed 's/^/   API snapshot: /'

PLIST_FILE="$CONTENTS_DIR/Info.plist"
APP_BUNDLE_IDENTIFIER=$(/usr/libexec/PlistBuddy -c "Print :CFBundleIdentifier" "$PLIST_FILE")
/usr/libexec/PlistBuddy -c "Set :CFBundleExecutable $LAUNCHER_NAME" "$PLIST_FILE"
/usr/libexec/PlistBuddy -c "Set :CFBundleName $FINAL_APP_NAME" "$PLIST_FILE"
/usr/libexec/PlistBuddy -c "Delete :CFBundleIconFile" "$PLIST_FILE" 2>/dev/null || true
/usr/libexec/PlistBuddy -c "Add :CFBundleIconFile string AppIcon.png" "$PLIST_FILE"

/usr/libexec/PlistBuddy -c "Delete :GOLauncherVersion" "$PLIST_FILE" 2>/dev/null || true
/usr/libexec/PlistBuddy -c "Add :GOLauncherVersion string $VERSION" "$PLIST_FILE"
/usr/libexec/PlistBuddy -c "Delete :GOLauncherBuild" "$PLIST_FILE" 2>/dev/null || true
/usr/libexec/PlistBuddy -c "Add :GOLauncherBuild string $BUILD" "$PLIST_FILE"
echo "   Launcher version: v$VERSION (build $BUILD)"

GAME_MIN_MACOS=$(vtool -show-build "$GAME_BINARY" | awk '/minos/ { print $2; exit }')
if [ -z "$GAME_MIN_MACOS" ]; then
    echo "🚨 ERROR: Could not read the minimum macOS version from $GAME_BINARY"
    exit 1
fi
/usr/libexec/PlistBuddy -c "Delete :LSMinimumSystemVersion" "$PLIST_FILE" 2>/dev/null || true
/usr/libexec/PlistBuddy -c "Add :LSMinimumSystemVersion string $GAME_MIN_MACOS" "$PLIST_FILE"
echo "   Minimum macOS: $GAME_MIN_MACOS"

if [ -n "$GO_GA_MEASUREMENT_ID" ] && [ -n "$GO_GA_API_SECRET" ]; then
    /usr/libexec/PlistBuddy -c "Delete :GAMeasurementId" "$PLIST_FILE" 2>/dev/null || true
    /usr/libexec/PlistBuddy -c "Add :GAMeasurementId string $GO_GA_MEASUREMENT_ID" "$PLIST_FILE"
    /usr/libexec/PlistBuddy -c "Delete :GAApiSecret" "$PLIST_FILE" 2>/dev/null || true
    /usr/libexec/PlistBuddy -c "Add :GAApiSecret string $GO_GA_API_SECRET" "$PLIST_FILE"
    echo "   Analytics: enabled ($GO_GA_MEASUREMENT_ID)"
else
    echo "   Analytics: disabled (no .env keys)"
fi

/usr/libexec/PlistBuddy -c "Delete :GOUpdatePublicKey" "$PLIST_FILE" 2>/dev/null || true
if [ -n "$GO_UPDATE_PUBLIC_KEY" ]; then
    /usr/libexec/PlistBuddy -c "Add :GOUpdatePublicKey string $GO_UPDATE_PUBLIC_KEY" "$PLIST_FILE"
    echo "   Self-update: enabled"
else
    echo "   Self-update: disabled (no GO_UPDATE_PUBLIC_KEY, the banner opens the browser)"
fi

echo "🔏 [5/7] Signing and notarizing the finished bundle..."
# Signing has to come last: compiling the launcher in and editing Info.plist
# both invalidate an earlier seal. Nested code is signed from the inside out
# and the bundle itself last. The EOS SDK is signed again as well, because the
# hardened runtime loads no library signed by another team.
sign() {
    codesign --force --timestamp --options runtime -s "$SIGNING_IDENTITY" "$@"
}

# The notary service checks a submitted archive or installer, and the ticket
# it issues is stapled onto the app or the installer itself.
notarize() {
    submission="$1"
    target="$2"

    echo "   📮 Waiting for the notary service: $(basename "$target")..."
    if ! xcrun notarytool submit "$submission" --keychain-profile "$NOTARY_PROFILE" --wait; then
        echo "❌ Notarization of $target failed!"
        return 1
    fi

    if ! xcrun stapler staple "$target"; then
        echo "❌ No notarization ticket to staple to $target, see: xcrun notarytool history --keychain-profile $NOTARY_PROFILE"
        return 1
    fi
}

is_game_binary() {
    [ "$1" = "$GAME_BINARY" ] || { [ -n "$VANILLA_BINARY" ] && [ "$1" = "$VANILLA_BINARY" ]; }
}

# A game with an Easy Anti-Cheat bootstrapper loads the module of Epic, which
# maps code into memory and which the hardened runtime refuses without the
# exceptions in its entitlements.
sign_game_binary_as_app() {
    if [ -f "$CONTENTS_DIR/EasyAntiCheat/$(eac_settings_name "$(basename "$1")")" ]; then
        sign --identifier "$APP_BUNDLE_IDENTIFIER" --entitlements "$EAC_GAME_ENTITLEMENTS" "$1"
        return
    fi

    sign --identifier "$APP_BUNDLE_IDENTIFIER" "$1"
}

sign_nested_code() {
    for item in "$FRAMEWORKS_DIR"/*.dylib "$RESOURCES_DIR"/plugins/*/*.dylib "$MACOS_DIR"/*; do
        if [ ! -f "$item" ] || [ "$item" = "$MACOS_DIR/$LAUNCHER_NAME" ]; then
            continue
        fi

        if is_game_binary "$item"; then
            if ! sign_game_binary_as_app "$item"; then
                return 1
            fi
            continue
        fi

        if ! sign "$item"; then
            return 1
        fi
    done
}

# The bootstrapper loads the Easy Anti-Cheat module signed by Epic, which the
# hardened runtime refuses without the exception in its entitlements.
sign_eac_bootstrapper() {
    if [ ! -d "$EAC_BOOTSTRAPPER" ]; then
        return 0
    fi

    sign --entitlements "$EAC_BOOTSTRAPPER_ENTITLEMENTS" "$EAC_BOOTSTRAPPER"
}

resolve_plugin_signing_key() {
    if [ -f "$PLUGIN_SIGNING_KEY" ]; then
        echo "$PLUGIN_SIGNING_KEY"
        return 0
    fi

    key_file=$(mktemp)
    if ! sh "$SECRET_READER" "$PLUGIN_SIGNING_KEY_SECRET" > "$key_file"; then
        rm -f "$key_file"
        return 1
    fi
    echo "$key_file"
}

# Apple signing rewrites the plugin library, so every plugin manifest is
# written and signed again over the files as they ship.
seal_plugin_manifests() {
    for plugin_dir in "$RESOURCES_DIR"/plugins/*; do
        if [ ! -f "$plugin_dir/plugin.manifest" ]; then
            continue
        fi

        plugin_name=$(basename "$plugin_dir")
        plugin_version=$(plutil -extract version raw -o - "$plugin_dir/plugin.manifest")
        # The manifest script finds no files under a relative folder and writes an empty list.
        plugin_dir_absolute=$(cd "$plugin_dir" && pwd)
        if ! cmake -DPLUGIN_DIR="$plugin_dir_absolute" -DPLUGIN_NAME="$plugin_name" -DPLUGIN_VERSION="$plugin_version" \
            -DPLUGIN_API_VERSION=1 -P "$PLUGIN_MANIFEST_SCRIPT"; then
            echo "❌ Writing the manifest of $plugin_name failed!"
            return 1
        fi

        if ! key_file=$(resolve_plugin_signing_key); then
            echo "❌ No plugin signing key: neither $PLUGIN_SIGNING_KEY nor $PLUGIN_SIGNING_KEY_SECRET in Firebase"
            return 1
        fi

        minisign -S -s "$key_file" -m "$plugin_dir/plugin.manifest" -x "$plugin_dir/plugin.manifest.minisig"
        signed=$?
        if [ "$key_file" != "$PLUGIN_SIGNING_KEY" ]; then
            rm -f "$key_file"
        fi
        if [ $signed -ne 0 ]; then
            echo "❌ Signing the manifest of $plugin_name failed!"
            return 1
        fi
        echo "   🔏 $plugin_name $plugin_version: manifest signed"
    done
}

eac_product_id() {
    plutil -extract productid raw -o - "$CONTENTS_DIR/EasyAntiCheat/$(eac_settings_name "$(basename "$GAME_BINARY")")"
}

run_integrity_tool() {
    (cd "$EAC_TOOLS_DIR/devtools" && ./anticheat_integritytool "$@")
}

unpack_integrity_tool() {
    if [ ! -f "$EAC_TOOLS_ARCHIVE" ]; then
        echo "❌ No Easy Anti-Cheat tools at $EAC_TOOLS_ARCHIVE"
        return 1
    fi

    rm -rf "$EAC_TOOLS_DIR"
    unzip -q "$EAC_TOOLS_ARCHIVE" "devtools/anticheat_integritytool" -d "$EAC_TOOLS_DIR" &&
        chmod +x "$EAC_TOOLS_DIR/devtools/anticheat_integritytool"
}

# Sealing the bundle afterwards signs only the launcher binary again, and the catalog config leaves that binary out.
write_eac_catalog() {
    if [ ! -d "$EAC_BOOTSTRAPPER" ]; then
        return 0
    fi

    if [ ! -f "$EAC_PRIVATE_KEY" ] || [ ! -f "$EAC_CERTIFICATE" ]; then
        echo "❌ No Easy Anti-Cheat keys for the integrity catalog: $EAC_PRIVATE_KEY, $EAC_CERTIFICATE"
        return 1
    fi

    if ! unpack_integrity_tool; then
        return 1
    fi

    contents_absolute=$(cd "$CONTENTS_DIR" && pwd)
    catalog="$contents_absolute/EasyAntiCheat/Certificates/base.bin"
    run_integrity_tool -productid "$(eac_product_id)" -inkey "$EAC_PRIVATE_KEY" -incert "$EAC_CERTIFICATE" \
        -target_game_dir "$contents_absolute" "$(pwd)/$EAC_CATALOG_CONFIG"
    if [ ! -f "$catalog" ]; then
        echo "❌ Writing the Easy Anti-Cheat integrity catalog failed!"
        return 1
    fi

    run_integrity_tool list "$catalog"
}

verify_eac_catalog() {
    if [ ! -d "$EAC_BOOTSTRAPPER" ]; then
        return 0
    fi

    run_integrity_tool -productid "$(eac_product_id)" verify "$(cd "$CONTENTS_DIR" && pwd)"
}

if ! sign_nested_code || ! sign_eac_bootstrapper || ! seal_plugin_manifests; then
    echo "❌ Signing with $SIGNING_IDENTITY failed!"
    exit 1
fi

if ! write_eac_catalog; then
    exit 1
fi

if ! sign "$FINAL_APP_DIR"; then
    echo "❌ Signing with $SIGNING_IDENTITY failed!"
    exit 1
fi

if ! codesign --verify --deep --strict "$FINAL_APP_DIR"; then
    echo "❌ The signed bundle does not verify!"
    exit 1
fi

ditto -c -k --keepParent "$FINAL_APP_DIR" "$NOTARIZATION_ARCHIVE"
if ! notarize "$NOTARIZATION_ARCHIVE" "$FINAL_APP_DIR"; then
    exit 1
fi
rm -f "$NOTARIZATION_ARCHIVE"

if ! spctl --assess --type execute -v "$FINAL_APP_DIR"; then
    echo "❌ Gatekeeper rejects the notarized bundle!"
    exit 1
fi

if ! verify_eac_catalog; then
    echo "❌ The Easy Anti-Cheat integrity catalog does not match the notarized bundle!"
    exit 1
fi

echo "📝 [6/7] Building HTML instructions..."
# The generator lives in the site repository, which is an optional dependency
# here. Without it the checked-in www/instructions.html ships as it is.
if [ -f "$INSTRUCTIONS_BUILDER" ]; then
    sh "$INSTRUCTIONS_BUILDER"
else
    echo "⚠️ Warning: $INSTRUCTIONS_BUILDER not found, shipping www/instructions.html as is."
fi

if [ -f "www/instructions.html" ]; then
    cp "www/instructions.html" "$OUTPUTS_DIR/$INSTRUCTIONS_NAME"
else
    echo "⚠️ Warning: www/instructions.html not found, skipping HTML instructions."
fi

echo "🗜️ [7/7] Creating final deployment ZIP and installer..."
# Enter dist so the archive carries the app itself at its root, without build/dist
cd "$DIST_DIR" || exit
zip -qry "../../$OUTPUTS_DIR/$ZIP_NAME" "$FINAL_APP_NAME.app"
cd ../..

# Enter outputs and add the instructions inside the finished ZIP
cd "$OUTPUTS_DIR" || exit
if [ -f "$INSTRUCTIONS_NAME" ]; then
    zip -rq "$ZIP_NAME" "$INSTRUCTIONS_NAME"
fi
cd ..

# The ZIP stays for the self-update, the installer is the first download.
# It accepts only Apple Silicon and the macOS the game binary was built for.
write_installer_distribution() {
    cat <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>$FINAL_APP_NAME</title>
    <options customize="never" require-scripts="false" hostArchitectures="arm64"/>
    <allowed-os-versions>
        <os-version min="$GAME_MIN_MACOS"/>
    </allowed-os-versions>
    <domains enable_anywhere="false" enable_currentUserHome="false" enable_localSystem="true"/>
    <volume-check>
        <allowed-os-versions>
            <os-version min="$GAME_MIN_MACOS"/>
        </allowed-os-versions>
    </volume-check>
    <choices-outline>
        <line choice="$PKG_IDENTIFIER"/>
    </choices-outline>
    <choice id="$PKG_IDENTIFIER" visible="false">
        <pkg-ref id="$PKG_IDENTIFIER"/>
    </choice>
    <pkg-ref id="$PKG_IDENTIFIER" version="$VERSION" onConclusion="none">$PKG_COMPONENT_NAME</pkg-ref>
</installer-gui-script>
EOF
}

echo "   📦 Building the installer..."
rm -rf "$PKG_WORK_DIR"
mkdir -p "$PKG_ROOT"
ditto "$FINAL_APP_DIR" "$PKG_ROOT/$FINAL_APP_NAME.app"

# The app always lands in /Applications, even when an older copy lies
# elsewhere, and replaces the installed one whatever CFBundleVersion it
# carries: the launcher version lives in GOLauncherVersion.
pkgbuild --analyze --root "$PKG_ROOT" "$PKG_COMPONENTS"
/usr/libexec/PlistBuddy -c "Delete :0:BundleIsRelocatable" "$PKG_COMPONENTS" 2>/dev/null || true
/usr/libexec/PlistBuddy -c "Add :0:BundleIsRelocatable bool false" "$PKG_COMPONENTS"
/usr/libexec/PlistBuddy -c "Delete :0:BundleIsVersionChecked" "$PKG_COMPONENTS" 2>/dev/null || true
/usr/libexec/PlistBuddy -c "Add :0:BundleIsVersionChecked bool false" "$PKG_COMPONENTS"

if ! pkgbuild --root "$PKG_ROOT" --component-plist "$PKG_COMPONENTS" --scripts "$PKG_SCRIPTS_DIR" \
        --identifier "$PKG_IDENTIFIER" --version "$VERSION" --install-location /Applications \
        "$PKG_WORK_DIR/$PKG_COMPONENT_NAME"; then
    echo "❌ pkgbuild failed!"
    exit 1
fi

write_installer_distribution > "$PKG_DISTRIBUTION"
if ! productbuild --distribution "$PKG_DISTRIBUTION" --package-path "$PKG_WORK_DIR" \
        --sign "$INSTALLER_IDENTITY" --timestamp "$OUTPUTS_DIR/$PKG_NAME"; then
    echo "❌ productbuild with $INSTALLER_IDENTITY failed!"
    exit 1
fi

if ! notarize "$OUTPUTS_DIR/$PKG_NAME" "$OUTPUTS_DIR/$PKG_NAME"; then
    exit 1
fi

if ! spctl --assess --type install -v "$OUTPUTS_DIR/$PKG_NAME"; then
    echo "❌ Gatekeeper rejects the notarized installer!"
    exit 1
fi

# echo "💿 [7/7] Creating DMG installer image..."
# sh build_dmg.sh

echo "✅ Distribution package successfully created in: $OUTPUTS_DIR"
ls -lah "$OUTPUTS_DIR"

# Drop build_launcher.sh now that everything is assembled here
rm -f build_launcher.sh 2>/dev/null || true
