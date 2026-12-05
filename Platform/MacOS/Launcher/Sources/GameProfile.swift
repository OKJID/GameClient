import SwiftUI

struct LauncherTheme {
    let accent: Color
    let accentSoft: Color
    let panel: Color
    let panelBorder: Color
    let backgroundImageName: String

    static let zeroHour = LauncherTheme(
        accent: Color(red: 0.10, green: 0.50, blue: 1.00),
        accentSoft: Color(red: 0.45, green: 0.72, blue: 1.00),
        panel: Color(red: 0.06, green: 0.09, blue: 0.14),
        panelBorder: Color(red: 0.16, green: 0.34, blue: 0.58),
        backgroundImageName: "background"
    )

    static let generals = LauncherTheme(
        accent: Color(red: 0.90, green: 0.32, blue: 0.10),
        accentSoft: Color(red: 1.00, green: 0.60, blue: 0.32),
        panel: Color(red: 0.14, green: 0.06, blue: 0.03),
        panelBorder: Color(red: 0.64, green: 0.26, blue: 0.09),
        backgroundImageName: "background"
    )

    static let contra = LauncherTheme(
        accent: Color(red: 1.00, green: 0.78, blue: 0.18),
        accentSoft: Color(red: 1.00, green: 0.90, blue: 0.55),
        panel: Color(red: 0.14, green: 0.11, blue: 0.03),
        panelBorder: Color(red: 0.72, green: 0.55, blue: 0.14),
        backgroundImageName: "background_mod"
    )

    private static let modThemes: [String: LauncherTheme] = ["contra": .contra]

    static func mod(named name: String) -> LauncherTheme {
        modThemes[name] ?? .contra
    }
}

enum SettingKey: String, CaseIterable, Identifiable {
    case gameLanguage
    case windowedEdgeScroll
    case showHotkeyLabels
    case wasdMapScroll
    case commandAsControl
    case genOnlineMenusOverMods
    case genOnlineCommunityPatch
    case cameraMaxHeight
    case cameraMaxHeightLocal
    case cameraMinHeight
    case cameraSpeed
    case limitFramerate
    case fpsLimit
    case statsOverlay
    case altEndpoint
    case easyAntiCheat
    case verboseLogging

    var id: String { rawValue }
}

struct GameID: RawRepresentable, Hashable, Identifiable {
    let rawValue: String

    init(rawValue: String) {
        self.rawValue = rawValue
    }

    static let zeroHour = GameID(rawValue: "z_generals")
    static let generals = GameID(rawValue: "g_generals")

    var id: String { rawValue }
}

enum GameKind {
    case base
    case mod
    case ownMod
}

struct ModSpec {
    let baseGameID: GameID
    let dirName: String
    let packageVersion: Int
    let downloadURLs: [URL]
    let downloadSizeMB: Int
    let diskSizeMB: Int
    let markers: [String]
    let bannerPath: String?
    let medallionPath: String?

    static let configFileName = "config.json"
    static let modsDirName = "Mods"
    static let legacyPackageVersion = 1

    private struct PackageConfig: Decodable {
        let packageVersion: Int?
    }

    var partCount: Int { downloadURLs.count }

    static func packageVersion(inPackageAt directory: URL) -> Int {
        let configURL = directory.appendingPathComponent(configFileName)
        guard let data = try? Data(contentsOf: configURL),
              let config = try? JSONDecoder().decode(PackageConfig.self, from: data) else {
            return 0
        }

        return config.packageVersion ?? legacyPackageVersion
    }
}

struct GameProfile: Identifiable {
    let id: GameID
    let displayName: String
    let shortName: String
    let logsArchivePrefix: String
    let theme: LauncherTheme
    let userDataDirName: String
    let requiredArchive: String
    let forbiddenArchive: String?
    let bundleName: String
    let executableName: String
    let worldBuilderExecutableName: String?
    let patchAssetsDirName: String
    let patchMarkers: [String]
    let localeLanguages: [String]
    let localeRequiredFiles: [String]
    let localeDirName: String
    let localeFileName: String
    let onlineSettingsRelativePath: String?
    let supportedSettings: Set<SettingKey>
    let kind: GameKind
    let mod: ModSpec?

    var isMod: Bool { mod != nil }
    var isOwnMod: Bool { kind == .ownMod }
    var extendsBaseGame: Bool { kind != .base }

    var baseProfile: GameProfile {
        if isOwnMod {
            return GameProfile.profile(for: OwnModProfile.baseGameID)
        }

        guard let mod else { return self }
        return GameProfile.profile(for: mod.baseGameID)
    }

    var localeMarkers: [String] {
        localeLanguages.flatMap { language in
            localeRequiredFiles.map { "\(localeDirName)/\(language)/\($0)" }
        }
    }

    var optionsFileURL: URL {
        userDataDirURL.appendingPathComponent("Options.ini")
    }

    var replaysRelativePath: String {
        if isOwnMod {
            return OwnModProfile.replaysRelativePath
        }

        guard let mod else { return "Replays" }
        return "Replays/\(mod.dirName)"
    }

    var onlineSettingsFileURL: URL? {
        guard let relativePath = onlineSettingsRelativePath else {
            return nil
        }

        return userDataDirURL.appendingPathComponent(relativePath)
    }

    var easyAntiCheatSettingsFileName: String {
        "Settings_\(executableName).json"
    }

    var easyAntiCheatBootstrapperURL: URL? {
        let contentsURL = Bundle.main.bundleURL.appendingPathComponent("Contents")
        let bootstrapperURL = contentsURL.appendingPathComponent("start_protected_game.app/Contents/MacOS/start_protected_game")
        let settingsURL = contentsURL
            .appendingPathComponent("EasyAntiCheat")
            .appendingPathComponent(easyAntiCheatSettingsFileName)
        guard FileManager.default.fileExists(atPath: bootstrapperURL.path),
              FileManager.default.fileExists(atPath: settingsURL.path) else {
            return nil
        }

        return bootstrapperURL
    }

    func supports(_ key: SettingKey) -> Bool {
        guard supportedSettings.contains(key) else {
            return false
        }

        guard key == .easyAntiCheat else {
            return true
        }

        return easyAntiCheatBootstrapperURL != nil
    }

    func supportsAny(_ keys: [SettingKey]) -> Bool {
        keys.contains { supportedSettings.contains($0) }
    }

    var userDataDirURL: URL {
        FolderLocations.shared.location(of: .playerData).appendingPathComponent(userDataDirName)
    }

    var onlineDataDirURL: URL {
        userDataDirURL.appendingPathComponent(GameProfile.onlineDataDirName, isDirectory: true)
    }

    func matchesInstall(at directory: URL) -> Bool {
        let fm = FileManager.default
        guard let entries = try? fm.contentsOfDirectory(atPath: directory.path) else {
            return false
        }

        let archives = Set(entries.map { $0.lowercased() })
        guard archives.contains(requiredArchive.lowercased()) else {
            return false
        }

        guard let forbidden = forbiddenArchive else {
            return true
        }

        return !archives.contains(forbidden.lowercased())
    }

    func modDirectory(installRoot: URL) -> URL? {
        guard let mod else { return nil }
        return installRoot
            .appendingPathComponent(ModSpec.modsDirName)
            .appendingPathComponent(mod.dirName)
    }

    func missingModFiles(installRoot: URL) -> [String] {
        guard let mod, let directory = modDirectory(installRoot: installRoot) else { return [] }

        let fm = FileManager.default
        return mod.markers.filter { marker in
            !fm.fileExists(atPath: directory.appendingPathComponent(marker).path)
        }
    }

    func isModInstalled(installRoot: URL) -> Bool {
        guard isMod else { return false }
        return missingModFiles(installRoot: installRoot).isEmpty
    }

    func isModOutdated(installRoot: URL) -> Bool {
        guard let mod, let directory = modDirectory(installRoot: installRoot) else { return false }
        return ModSpec.packageVersion(inPackageAt: directory) < mod.packageVersion
    }

    func isModDamaged(installRoot: URL) -> Bool {
        guard let directory = modDirectory(installRoot: installRoot),
              FileManager.default.fileExists(atPath: directory.path) else {
            return false
        }

        return !missingModFiles(installRoot: installRoot).isEmpty
    }

    func isPatchInstalled(at directory: URL) -> Bool {
        let fm = FileManager.default
        let filesPresent = (patchMarkers + localeMarkers).allSatisfy { marker in
            fm.fileExists(atPath: directory.appendingPathComponent(marker).path)
        }

        guard filesPresent, PatchVersions.isCurrent(at: directory) else {
            return false
        }

        return PatchManifest.foreignArchives(at: directory).isEmpty
    }

    func installedLanguages(at directory: URL) -> [String] {
        let fm = FileManager.default
        let localeRoot = directory.appendingPathComponent(localeDirName)
        guard let entries = try? fm.contentsOfDirectory(
            at: localeRoot,
            includingPropertiesForKeys: [.isDirectoryKey],
            options: .skipsHiddenFiles
        ) else {
            return GameProfile.fallbackLanguages
        }

        let found = entries.compactMap { entry -> String? in
            guard fm.fileExists(atPath: entry.appendingPathComponent(localeFileName).path) else {
                return nil
            }

            return entry.lastPathComponent.lowercased()
        }

        guard !found.isEmpty else {
            return GameProfile.fallbackLanguages
        }

        return Set(found).sorted(by: GameProfile.languagePrecedes)
    }
}

extension GameProfile {
    static let onlineDataDirName = "GeneralsOnlineData"

    static let patchLanguages = [
        "English", "German", "French", "Spanish", "Italian",
        "Korean", "Chinese", "Polish", "Brazilian",
        "Russian", "Ukrainian"
    ]

    static let localeFilesRequiredToBoot = [
        "generals.csf",
        "Language.ini",
        "HeaderTemplate.ini",
        "CommandMap.ini"
    ]

    static let fallbackLanguages = [SettingsDefaults.gameLanguage]

    private static let languageOrder = [
        "english", "german", "french", "spanish", "italian",
        "korean", "chinese", "polish", "brazilian",
        "russian", "ukrainian"
    ]

    private static func languagePrecedes(_ lhs: String, _ rhs: String) -> Bool {
        let lhsRank = languageOrder.firstIndex(of: lhs) ?? languageOrder.count
        let rhsRank = languageOrder.firstIndex(of: rhs) ?? languageOrder.count
        guard lhsRank == rhsRank else {
            return lhsRank < rhsRank
        }

        return lhs < rhs
    }

    static let zeroHour = GameProfile(
        id: .zeroHour,
        displayName: "Generals Zero Hour",
        shortName: "ZERO HOUR",
        logsArchivePrefix: "GeneralsZHLogs",
        theme: .zeroHour,
        userDataDirName: "Command and Conquer Generals Zero Hour Data",
        requiredArchive: "INIZH.big",
        forbiddenArchive: nil,
        bundleName: "genonline_zerohour.app",
        executableName: "genonline_zerohour",
        worldBuilderExecutableName: "WorldBuilderZH",
        patchAssetsDirName: "Assets",
        patchMarkers: [
            "310_ExpandedLANLobbyMenu.big",
            "340_ControlBarPro1080ZH.big",
            "340_ControlBarProHideIpZH.big",
            "340_ControlBarProHideMailZH.big",
            "340_ControlBarProZH.big",
            "400_ControlBarHDBaseZH.big",
            "400_ControlBarHDEnglishZH.big",
            "990_DecalsZH.big"
        ],
        localeLanguages: GameProfile.patchLanguages,
        localeRequiredFiles: GameProfile.localeFilesRequiredToBoot,
        localeDirName: "Data",
        localeFileName: "generals.csf",
        onlineSettingsRelativePath: "GeneralsOnlineData/settings.client.json",
        supportedSettings: [
            .gameLanguage,
            .windowedEdgeScroll,
            .showHotkeyLabels,
            .wasdMapScroll,
            .commandAsControl,
            .cameraMaxHeight,
            .cameraMaxHeightLocal,
            .cameraMinHeight,
            .limitFramerate,
            .fpsLimit,
            .genOnlineCommunityPatch,
            .easyAntiCheat,
            .verboseLogging
        ],
        kind: .base,
        mod: nil
    )

    static let generals = GameProfile(
        id: .generals,
        displayName: "Generals",
        shortName: "GENERALS",
        logsArchivePrefix: "GeneralsLogs",
        theme: .generals,
        userDataDirName: "Command and Conquer Generals Data",
        requiredArchive: "INI.big",
        forbiddenArchive: "INIZH.big",
        bundleName: "genonline_generals.app",
        executableName: "genonline_generals",
        worldBuilderExecutableName: "WorldBuilderV",
        patchAssetsDirName: "AssetsGenerals",
        patchMarkers: [
            "GenTool/fullviewport.dat",
            "Window/ControlBar.wnd",
            "Data/INI/ControlBarScheme.ini"
        ],
        localeLanguages: GameProfile.patchLanguages,
        localeRequiredFiles: GameProfile.localeFilesRequiredToBoot,
        localeDirName: "Data",
        localeFileName: "generals.csf",
        onlineSettingsRelativePath: nil,
        supportedSettings: [
            .gameLanguage,
            .windowedEdgeScroll,
            .showHotkeyLabels,
            .wasdMapScroll,
            .commandAsControl,
            .cameraMaxHeightLocal,
            .verboseLogging
        ],
        kind: .base,
        mod: nil
    )

    static func zeroHourMod(
        id: GameID,
        displayName: String,
        shortName: String,
        theme: LauncherTheme,
        mod: ModSpec
    ) -> GameProfile {
        GameProfile.zeroHour.derived(
            id: id,
            displayName: displayName,
            shortName: shortName,
            theme: theme,
            kind: .mod,
            mod: mod
        )
    }

    func derived(
        id: GameID,
        displayName: String,
        shortName: String,
        theme: LauncherTheme,
        kind: GameKind,
        mod: ModSpec?
    ) -> GameProfile {
        GameProfile(
            id: id,
            displayName: displayName,
            shortName: shortName,
            logsArchivePrefix: logsArchivePrefix,
            theme: theme,
            userDataDirName: userDataDirName,
            requiredArchive: requiredArchive,
            forbiddenArchive: forbiddenArchive,
            bundleName: bundleName,
            executableName: executableName,
            worldBuilderExecutableName: worldBuilderExecutableName,
            patchAssetsDirName: patchAssetsDirName,
            patchMarkers: patchMarkers,
            localeLanguages: localeLanguages,
            localeRequiredFiles: localeRequiredFiles,
            localeDirName: localeDirName,
            localeFileName: localeFileName,
            onlineSettingsRelativePath: onlineSettingsRelativePath,
            supportedSettings: kind == .base ? supportedSettings : supportedSettings.subtracting(GameProfile.baseOnlySettings).union(GameProfile.modOnlySettings),
            kind: kind,
            mod: mod
        )
    }

    static let modOnlySettings: [SettingKey] = [.genOnlineMenusOverMods]
    static let baseOnlySettings: [SettingKey] = [.genOnlineCommunityPatch]

    static let baseGames: [GameProfile] = [.generals, .zeroHour]

    static var mods: [GameProfile] {
        ModCatalog.shared.mods
    }

    static var all: [GameProfile] {
        baseGames + mods
    }

    private static let selectionKey = "SelectedGameID"

    static var selectedID: GameID {
        get {
            guard let raw = UserDefaults.standard.string(forKey: selectionKey) else {
                return .zeroHour
            }

            return GameID(rawValue: raw)
        }
        set {
            UserDefaults.standard.set(newValue.rawValue, forKey: selectionKey)
        }
    }

    static var current: GameProfile {
        profile(for: selectedID)
    }

    static func profile(for id: GameID) -> GameProfile {
        if id == .ownMod {
            return OwnModProfile.profile
        }

        return all.first { $0.id == id } ?? .zeroHour
    }

    static func installDirectory(for id: GameID, under root: URL) -> URL? {
        let profile = profile(for: id)
        let fm = FileManager.default
        guard let entries = try? fm.contentsOfDirectory(
            at: root,
            includingPropertiesForKeys: [.isDirectoryKey],
            options: .skipsHiddenFiles
        ) else {
            return nil
        }

        return entries.first { entry in
            guard let isDir = try? entry.resourceValues(forKeys: [.isDirectoryKey]).isDirectory, isDir else {
                return false
            }

            return profile.matchesInstall(at: entry)
        }
    }
}
