import SwiftUI
import AppKit
import Combine

class LauncherViewModel: ObservableObject {
    enum Tab: String, CaseIterable {
        case steam = "Steam"
        case local = "Local Archive"
    }

    enum Route {
        case home
        case settings
        case hotkeys
        case guide
        case folders
    }

    struct ModConfirmation: Identifiable {
        enum Kind {
            case reinstall
            case remove
        }

        let id = UUID()
        let kind: Kind
        let profile: GameProfile
    }

    enum Sheet: Identifiable {
        case modRequest
        case modAuthorRequest(GameProfile)
        case support
        case crash(PendingCrash)
        case discInstall

        var id: String {
            switch self {
            case .modRequest: return "modRequest"
            case .modAuthorRequest(let profile): return "modAuthorRequest:\(profile.id.rawValue)"
            case .support: return "support"
            case .crash(let crash): return "crash:\(crash.id)"
            case .discInstall: return "discInstall"
            }
        }
    }

    private static let activeTabKey = "ActiveTab"

    private static var restoredTab: Tab {
        guard let raw = UserDefaults.standard.string(forKey: activeTabKey),
              let tab = Tab(rawValue: raw) else {
            return .steam
        }

        return tab
    }

    @Published var activeTab: Tab = LauncherViewModel.restoredTab {
        didSet {
            UserDefaults.standard.set(activeTab.rawValue, forKey: LauncherViewModel.activeTabKey)
            invalidateValidation()
            syncHotkeyPresetsToInstall()
        }
    }
    @Published var selectedGameID: GameID = GameProfile.selectedID
    @Published var installPath: String = UserDefaults.standard.string(forKey: "GENERALS_INSTALL_PATH") ?? "" {
        didSet {
            invalidateValidation()
            syncHotkeyPresetsToInstall()
        }
    }
    @Published var isLaunching: Bool = false
    @Published var alertMessage: String? = nil
    @Published var steamUsername: String = ""
    @Published var steamPassword: String = ""
    @Published private(set) var storedPasswordAccount: String? = nil
    @Published var isAskingAboutStoredPassword: Bool = false
    @Published var isUpdateDismissed: Bool = false
    @Published var route: Route = .home
    @Published var guideArticleID: String? = nil
    @Published var highlightedSetting: SettingKey? = nil
    @Published var showPatchConfirmation: Bool = false
    @Published var modConfirmation: ModConfirmation? = nil
    @Published var folderConfirmation: FolderConfirmation? = nil
    @Published var logsShareProblem: String? = nil
    @Published var isConfirmingLocaleRemoval = false
    @Published var activeSheet: Sheet? = nil
    @Published var selectedLanguage: String = L10n.current
    @Published var isWindowedEdgeScrollEnabled: Bool = false {
        didSet {
            let valStr = isWindowedEdgeScrollEnabled ? "yes" : "no"
            OptionsIniHelper.writeValues([
                "ScreenEdgeScrollEnabledInWindowedApp": valStr,
                "CursorCaptureEnabledInWindowedGame": isWindowedEdgeScrollEnabled ? "yes" : "no"
            ])
            reportSettingChange("windowed_edge_scroll", isWindowedEdgeScrollEnabled)
        }
    }
    @Published var showHotkeyLabels: Bool = SettingsDefaults.showHotkeyLabels {
        didSet {
            OptionsIniHelper.writeValue(value: showHotkeyLabels ? "yes" : "no", forKey: "ShowHotKeyLabels")
            reportSettingChange("hotkey_labels", showHotkeyLabels)
        }
    }
    @Published var wasdMapScroll: Bool = SettingsDefaults.wasdMapScroll {
        didSet {
            OptionsIniHelper.writeValue(value: wasdMapScroll ? "yes" : "no", forKey: "WASDMapScroll")
            reportSettingChange("wasd_map_scroll", wasdMapScroll)
        }
    }
    @Published var commandAsControl: Bool = SettingsDefaults.commandAsControl {
        didSet {
            OptionsIniHelper.writeValue(value: commandAsControl ? "yes" : "no", forKey: "CommandAsControl")
            reportSettingChange("command_as_control", commandAsControl)
        }
    }
    @Published var genOnlineMenusOverMods: Bool = SettingsDefaults.genOnlineMenusOverMods {
        didSet {
            OptionsIniHelper.writeValue(value: genOnlineMenusOverMods ? "yes" : "no", forKey: "GenOnlineMenusOverMods")
            reportSettingChange("genonline_menus_over_mods", genOnlineMenusOverMods)
        }
    }
    @Published var genOnlineCommunityPatch: Bool = GenOnlineDataPacks.isCommunityPatchEnabled {
        didSet {
            GenOnlineDataPacks.isCommunityPatchEnabled = genOnlineCommunityPatch
            reportSettingChange("genonline_community_patch", genOnlineCommunityPatch)
        }
    }
    @Published var gameLanguage: String = SettingsDefaults.gameLanguage {
        didSet {
            guard !isInitializing else { return }
            OptionsIniHelper.writeValue(value: gameLanguage, forKey: "Language")
            reportSettingChange("game_language", gameLanguage)
        }
    }
    
    @Published var cameraMinHeight: Double = SettingsDefaults.cameraMinHeight {
        didSet { saveSettings() }
    }
    @Published var cameraMaxHeight: Double = SettingsDefaults.cameraMaxHeight {
        didSet { saveSettings() }
    }
    @Published var cameraMaxHeightLocal: Double = SettingsDefaults.cameraMaxHeightLocal {
        didSet { saveCameraMaxHeightLocal() }
    }
    @Published var cameraMoveSpeed: Double = SettingsDefaults.cameraMoveSpeed {
        didSet { saveSettings() }
    }
    
    @Published var limitFramerate: Bool = SettingsDefaults.limitFramerate {
        didSet {
            saveSettings()
            reportSettingChange("limit_framerate", limitFramerate)
        }
    }
    @Published var fpsLimit: Double = SettingsDefaults.fpsLimit {
        didSet { saveSettings() }
    }
    @Published var statsOverlay: Bool = SettingsDefaults.statsOverlay {
        didSet {
            saveSettings()
            reportSettingChange("stats_overlay", statsOverlay)
        }
    }
    
    @Published var useAlternativeEndpoint: Bool = SettingsDefaults.useAlternativeEndpoint {
        didSet {
            saveSettings()
            reportSettingChange("alternative_endpoint", useAlternativeEndpoint)
        }
    }

    @Published var easyAntiCheat: Bool = SettingsDefaults.easyAntiCheat {
        didSet {
            saveSettings()
            reportSettingChange("easy_anti_cheat", easyAntiCheat)
        }
    }

    @Published var verboseLogging: Bool = SettingsDefaults.verboseLogging {
        didSet {
            OptionsIniHelper.writeValue(value: verboseLogging ? "yes" : "no", forKey: "VerboseEngineLogging")
            reportSettingChange("verbose_logging", verboseLogging)
        }
    }

    var steamCMD = SteamCMDManager()
    var assetPatcher = AssetPatcher()
    var resourceCopier = ResourceCopier()
    var discInstaller = DiscInstaller()
    private(set) var discSelection = DiscSelection()
    let folderManager = FolderManager()
    var modInstaller = ModInstaller()
    var localeInstaller = LocaleInstaller()
    var hotkeyPresetInstaller = HotkeyPresetInstaller()
    var hotkeyPresetReapplier = HotkeyPresetReapplier()
    var updateChecker = UpdateChecker()
    var launcherUpdater = LauncherUpdater()
    var announcements = AnnouncementsFeed()
    lazy var ownMod = OwnModController { [weak self] in
        OwnModValidationContext(installRoot: self?.installRootURL)
    }
    lazy var apiSync = ApiSync(resources: [
        updateChecker, announcements, ModCatalog.shared, ModAboutCatalog.shared, LocaleCatalog.shared,
        DonationsCatalog.shared, HotkeyPresetCatalog.shared, GuideCatalog.shared
    ])
    private var cancellables = Set<AnyCancellable>()
    private var isInitializing = true
    private var returnsToGuide = false
    private var isSendingCrashReport = false

    private struct ModStatus {
        let installed: Bool
        let damaged: Bool
        let outdated: Bool
        let missingCount: Int

        static let unknown = ModStatus(installed: false, damaged: false, outdated: false, missingCount: 0)
    }

    private var validationEpoch: Int = 0
    private var validationToken: String = ""
    private var installDirCache: [GameID: URL?] = [:]
    private var baseReadyCache: [GameID: Bool] = [:]
    private var modStatusCache: [GameID: ModStatus] = [:]
    private var pathValidCache: Bool?
    private var readOnlyInstallCache: Bool?
    private var steamAssetsValidCache: Bool?

    init() {
        steamCMD.objectWillChange.sink { [weak self] _ in
            self?.objectWillChange.send()
        }.store(in: &cancellables)

        assetPatcher.objectWillChange.sink { [weak self] _ in
            self?.objectWillChange.send()
        }.store(in: &cancellables)

        resourceCopier.objectWillChange.sink { [weak self] _ in
            self?.objectWillChange.send()
        }.store(in: &cancellables)

        discInstaller.objectWillChange.sink { [weak self] _ in
            self?.objectWillChange.send()
        }.store(in: &cancellables)

        folderManager.objectWillChange.sink { [weak self] _ in
            self?.objectWillChange.send()
        }.store(in: &cancellables)

        modInstaller.objectWillChange.sink { [weak self] _ in
            self?.objectWillChange.send()
        }.store(in: &cancellables)

        ownMod.objectWillChange.sink { [weak self] _ in
            self?.objectWillChange.send()
        }.store(in: &cancellables)

        localeInstaller.objectWillChange.sink { [weak self] _ in
            self?.objectWillChange.send()
        }.store(in: &cancellables)

        launcherUpdater.objectWillChange.sink { [weak self] _ in
            self?.objectWillChange.send()
        }.store(in: &cancellables)

        LocaleCatalog.shared.$packs
            .receive(on: RunLoop.main)
            .sink { [weak self] _ in
                self?.objectWillChange.send()
            }
            .store(in: &cancellables)

        updateChecker.$availableUpdate
            .receive(on: RunLoop.main)
            .sink { [weak self] _ in
                self?.launcherUpdater.clearFailure()
                self?.objectWillChange.send()
            }
            .store(in: &cancellables)

        announcements.$items
            .receive(on: RunLoop.main)
            .sink { [weak self] _ in
                self?.objectWillChange.send()
            }
            .store(in: &cancellables)

        ModCatalog.shared.$mods
            .receive(on: RunLoop.main)
            .sink { [weak self] _ in
                self?.invalidateValidation()
                self?.objectWillChange.send()
            }
            .store(in: &cancellables)

        ModAboutCatalog.shared.$entries
            .receive(on: RunLoop.main)
            .sink { [weak self] _ in
                self?.objectWillChange.send()
            }
            .store(in: &cancellables)

        HotkeyPresetCatalog.shared.$package
            .receive(on: RunLoop.main)
            .sink { [weak self] package in
                self?.syncHotkeyPresets(package)
            }
            .store(in: &cancellables)

        apiSync.$status
            .receive(on: RunLoop.main)
            .sink { [weak self] status in
                self?.objectWillChange.send()
                guard status == .current else { return }
                self?.checkForCrash()
            }
            .store(in: &cancellables)

        apiSync.$isDiskAccessDenied
            .removeDuplicates()
            .filter { $0 }
            .receive(on: RunLoop.main)
            .sink { [weak self] _ in
                self?.reportDiskAccessDenied()
            }
            .store(in: &cancellables)

        steamCMD.$state
            .removeDuplicates()
            .sink { [weak self] state in
                guard !state.isRunning else { return }
                self?.invalidateValidation()
                self?.syncHotkeyPresetsToInstall()
            }
            .store(in: &cancellables)

        steamCMD.loginOutcome
            .sink { [weak self] outcome in
                self?.rememberSteamLogin(outcome)
            }
            .store(in: &cancellables)

        assetPatcher.$state
            .removeDuplicates()
            .sink { [weak self] state in
                guard !state.isRunning else { return }
                self?.invalidateValidation()
            }
            .store(in: &cancellables)

        modInstaller.$job
            .map { job in job?.state.isRunning ?? false }
            .removeDuplicates()
            .sink { [weak self] isRunning in
                guard !isRunning else { return }
                self?.invalidateValidation()
            }
            .store(in: &cancellables)

        if let username = KeychainHelper.savedUsername() {
            steamUsername = username
            storedPasswordAccount = username
        }

        loadSettings()
        _removeLegacyHotkeyFiles()

        self.isInitializing = false
        apiSync.start()
        syncHotkeyPresetsToInstall()

        Analytics.logOpen(
            uiLanguage: selectedLanguage,
            baseReady: isBaseReady(for: selectedProfile),
            hasStoredPath: !installPath.isEmpty
        )
        Analytics.logSettingsSnapshot(self)
    }

    private func loadSettings() {
        let path = OptionsIniHelper.optionsFilePath
        if !FileManager.default.fileExists(atPath: path.path) {
            OptionsIniHelper.writeValues([
                "ScreenEdgeScrollEnabledInWindowedApp": "no",
                "CursorCaptureEnabledInWindowedGame": "yes"
            ])
        }

        isWindowedEdgeScrollEnabled = OptionsIniHelper.readValue(forKey: "ScreenEdgeScrollEnabledInWindowedApp") == "yes"
        showHotkeyLabels = OptionsIniHelper.readValue(forKey: "ShowHotKeyLabels") == "yes"
        wasdMapScroll = OptionsIniHelper.readValue(forKey: "WASDMapScroll") == "yes"
        commandAsControl = OptionsIniHelper.readValue(forKey: "CommandAsControl") == "yes"
        genOnlineMenusOverMods = OptionsIniHelper.readValue(forKey: "GenOnlineMenusOverMods") == "yes"
        verboseLogging = OptionsIniHelper.readValue(forKey: "VerboseEngineLogging") == "yes"
        gameLanguage = OptionsIniHelper.readValue(forKey: "Language") ?? SettingsDefaults.gameLanguage

        if !storesOnlineSettings {
            cameraMaxHeightLocal = OptionsIniHelper.readValue(forKey: "MaxCameraHeight").flatMap(Double.init) ?? SettingsDefaults.cameraMaxHeightLocal
        }

        loadOnlineSettings()
    }

    private func loadOnlineSettings() {
        if let json = SettingsJsonHelper.readSettings() {
            _applyOnlineSettings(json)
        } else if let legacyJson = SettingsJsonHelper.readLegacySettings() {
            _applyOnlineSettings(legacyJson)
            _writeOnlineSettings()
        }

        _dropAntiCheatWithoutBootstrapper()
        _persistAntiCheatDefaultIfNeeded()
    }

    private func _applyOnlineSettings(_ json: [String: Any]) {
        let camera = json["camera"] as? [String: Any]
        cameraMinHeight = camera?["min_height"] as? Double ?? SettingsDefaults.cameraMinHeight
        cameraMaxHeight = camera?["max_height_only_when_lobby_host"] as? Double ?? SettingsDefaults.cameraMaxHeight
        cameraMaxHeightLocal = camera?["max_height_local"] as? Double ?? SettingsDefaults.cameraMaxHeightLocal

        let render = json["render"] as? [String: Any]
        limitFramerate = render?["limit_framerate"] as? Bool ?? SettingsDefaults.limitFramerate
        if let fps = render?["fps_limit"] as? Int {
            fpsLimit = Double(fps)
        } else if let fpsDouble = render?["fps_limit"] as? Double {
            fpsLimit = fpsDouble
        } else {
            fpsLimit = SettingsDefaults.fpsLimit
        }

        easyAntiCheat = SettingsJsonHelper.isAntiCheatPluginEnabled(in: json)
    }

    // A plugin left on by a build with Easy Anti-Cheat stops online play in a build that ships no bootstrapper.
    private func _dropAntiCheatWithoutBootstrapper() {
        guard easyAntiCheat, !GameProfile.current.supports(.easyAntiCheat) else {
            return
        }

        easyAntiCheat = false
        _writeOnlineSettings()
    }

    private func _persistAntiCheatDefaultIfNeeded() {
        guard GameProfile.current.supports(.easyAntiCheat) else {
            return
        }

        let json = SettingsJsonHelper.readSettings() ?? [:]
        guard !SettingsJsonHelper.hasAntiCheatPluginEntry(in: json) else {
            return
        }

        easyAntiCheat = SettingsDefaults.easyAntiCheat
        _writeOnlineSettings()
    }

    func selectGame(_ id: GameID) {
        guard id != selectedGameID else {
            return
        }

        let previous = selectedGameID
        isInitializing = true
        GameProfile.selectedID = id
        selectedGameID = id
        loadSettings()
        isInitializing = false

        Analytics.logGameSwitched(from: previous)
        Analytics.logSettingsSnapshot(self)
    }

    func openGuide(article id: String? = nil, source: String) {
        if let id {
            guideArticleID = id
        }

        returnsToGuide = false
        route = .guide
        Analytics.logGuideOpened(source: source)
    }

    func leavePage() {
        route = returnsToGuide ? .guide : .home
        returnsToGuide = false
    }

    func follow(_ link: LauncherLink) {
        switch link {
        case .guide(let id):
            guideArticleID = id
            route = .guide
        case .settings(let key):
            highlightedSetting = key
            leaveGuide(to: .settings)
        case .hotkeys:
            leaveGuide(to: .hotkeys)
        case .folders:
            openFolders()
        case .tab(let tab):
            activeTab = tab
            leaveGuide(to: .home)
        case .support:
            activeSheet = .support
        }
    }

    private func leaveGuide(to destination: Route) {
        returnsToGuide = route == .guide && destination != .home
        route = destination
    }

    func revealStoredPassword() {
        guard let account = storedPasswordAccount, account == steamUsername else { return }

        storedPasswordAccount = nil
        steamPassword = KeychainHelper.load(account: account) ?? ""
    }

    func dismissStoredPassword() {
        storedPasswordAccount = nil
    }

    private func rememberSteamLogin(_ outcome: SteamLoginOutcome) {
        switch outcome {
        case .accepted(let credentials):
            KeychainHelper.save(account: credentials.username, password: credentials.password)
        case .rejected(let credentials):
            forgetRejectedPassword(credentials)
        }
    }

    private func forgetRejectedPassword(_ credentials: SteamCredentials) {
        guard KeychainHelper.load(account: credentials.username) == credentials.password else { return }

        KeychainHelper.delete(account: credentials.username)

        guard storedPasswordAccount == credentials.username else { return }
        storedPasswordAccount = nil
    }

    private func reportDiskAccessDenied() {
        alertMessage = String(format: L10n.alerts.diskAccess, ApiCache.folderURL.path)
    }

    private func reportSettingChange(_ key: String, _ value: Any) {
        guard !isInitializing else { return }
        Analytics.logSettingChanged(key, value: value)
    }

    private var storesOnlineSettings: Bool {
        GameProfile.current.onlineSettingsRelativePath != nil
    }

    private func saveCameraMaxHeightLocal() {
        if storesOnlineSettings {
            saveSettings()
            return
        }

        guard !isInitializing else { return }
        OptionsIniHelper.writeValue(
            value: String(format: SettingsDefaults.cameraMaxHeightLocalFormat, cameraMaxHeightLocal),
            forKey: "MaxCameraHeight"
        )
    }

    private func saveSettings() {
        guard !isInitializing else { return }
        _writeOnlineSettings()
    }

    private func _writeOnlineSettings() {
        SettingsJsonHelper.writeSettings(
            cameraMinHeight: cameraMinHeight,
            cameraMaxHeight: cameraMaxHeight,
            cameraMaxHeightLocal: cameraMaxHeightLocal,
            limitFramerate: limitFramerate,
            fpsLimit: Int(fpsLimit),
            easyAntiCheat: easyAntiCheat
        )
    }

    func resetAllSettings() {
        isWindowedEdgeScrollEnabled = SettingsDefaults.isWindowedEdgeScrollEnabled
        showHotkeyLabels = SettingsDefaults.showHotkeyLabels
        wasdMapScroll = SettingsDefaults.wasdMapScroll
        commandAsControl = SettingsDefaults.commandAsControl
        genOnlineMenusOverMods = SettingsDefaults.genOnlineMenusOverMods
        genOnlineCommunityPatch = SettingsDefaults.genOnlineCommunityPatch
        gameLanguage = SettingsDefaults.gameLanguage
        cameraMinHeight = SettingsDefaults.cameraMinHeight
        cameraMaxHeight = SettingsDefaults.cameraMaxHeight
        cameraMaxHeightLocal = SettingsDefaults.cameraMaxHeightLocal
        cameraMoveSpeed = SettingsDefaults.cameraMoveSpeed
        limitFramerate = SettingsDefaults.limitFramerate
        fpsLimit = SettingsDefaults.fpsLimit
        statsOverlay = SettingsDefaults.statsOverlay
        useAlternativeEndpoint = SettingsDefaults.useAlternativeEndpoint
        easyAntiCheat = SettingsDefaults.easyAntiCheat
        verboseLogging = SettingsDefaults.verboseLogging
    }

    var hasStoredPassword: Bool {
        guard let account = storedPasswordAccount else { return false }
        return account == steamUsername
    }

    var areSteamAssetsValid: Bool {
        syncValidationCache()
        if let cached = steamAssetsValidCache { return cached }

        let valid = steamCMD.areAssetsValid
        steamAssetsValidCache = valid
        return valid
    }

    var isPathValid: Bool {
        syncValidationCache()
        if let cached = pathValidCache { return cached }

        let valid = !installPath.isEmpty && _validateGameFolder(at: URL(fileURLWithPath: installPath))
        pathValidCache = valid
        return valid
    }

    var isInstallReadOnly: Bool {
        guard activeTab == .local, isPathValid, let root = installRootURL else { return false }
        if let cached = readOnlyInstallCache { return cached }

        let directories = [root] + patchTargets.map(\.directory)
        let readOnly = directories.contains { !FileManager.default.isWritableFile(atPath: $0.path) }
        readOnlyInstallCache = readOnly
        return readOnly
    }

    // MARK: - Validation cache

    private func invalidateValidation() {
        validationEpoch += 1
        ownMod.revalidate()
    }

    private func syncValidationCache() {
        let token = "\(activeTab.rawValue)|\(effectiveInstallPath)|\(validationEpoch)"
        guard token != validationToken else { return }

        validationToken = token
        installDirCache.removeAll()
        baseReadyCache.removeAll()
        modStatusCache.removeAll()
        pathValidCache = nil
        readOnlyInstallCache = nil
        steamAssetsValidCache = nil
    }

    var selectedProfile: GameProfile {
        let profile = GameProfile.profile(for: selectedGameID)
        guard profile.extendsBaseGame, !isBaseReady(for: profile) else { return profile }
        return profile.baseProfile
    }

    func installDirectory(for profile: GameProfile) -> URL? {
        syncValidationCache()
        if let cached = installDirCache[profile.id] { return cached }

        let resolved = _resolveInstallDirectory(for: profile)
        installDirCache[profile.id] = resolved
        return resolved
    }

    private func _resolveInstallDirectory(for profile: GameProfile) -> URL? {
        switch activeTab {
        case .steam:
            return [steamCMD.assetsDir, steamCMD.baseGameDir].first { profile.matchesInstall(at: $0) }
        case .local:
            guard !installPath.isEmpty else { return nil }
            return GameProfile.installDirectory(for: profile.id, under: URL(fileURLWithPath: installPath))
        }
    }

    var patchTargets: [PatchTarget] {
        GameProfile.baseGames.compactMap { profile in
            guard let directory = installDirectory(for: profile) else { return nil }
            return PatchTarget(profile: profile, directory: directory)
        }
    }

    // MARK: - Mods

    var installRootURL: URL? {
        let path = effectiveInstallPath
        guard !path.isEmpty else { return nil }
        return URL(fileURLWithPath: path)
    }

    func isBaseReady(for profile: GameProfile) -> Bool {
        syncValidationCache()

        let base = profile.baseProfile
        if let cached = baseReadyCache[base.id] { return cached }

        let ready = installDirectory(for: base)
            .map { assetPatcher.isCommunityPatchInstalled(base, at: $0) } ?? false
        baseReadyCache[base.id] = ready
        return ready
    }

    var availableMods: [GameProfile] {
        GameProfile.mods.filter { isBaseReady(for: $0) }
    }

    var isOwnModAvailable: Bool {
        isBaseReady(for: OwnModProfile.profile)
    }

    var installingMod: GameProfile? {
        guard let id = modInstaller.runningModID else { return nil }
        return GameProfile.mods.first { $0.id == id }
    }

    var installingModState: ModInstallState {
        modInstaller.job?.state ?? .idle
    }

    func isModInstalled(_ profile: GameProfile) -> Bool {
        modStatus(profile).installed
    }

    func isModDamaged(_ profile: GameProfile) -> Bool {
        modStatus(profile).damaged
    }

    func isModOutdated(_ profile: GameProfile) -> Bool {
        modStatus(profile).outdated
    }

    func missingModFileCount(_ profile: GameProfile) -> Int {
        modStatus(profile).missingCount
    }

    private func modStatus(_ profile: GameProfile) -> ModStatus {
        syncValidationCache()
        if let cached = modStatusCache[profile.id] { return cached }

        let status = _resolveModStatus(profile)
        modStatusCache[profile.id] = status
        return status
    }

    private func _resolveModStatus(_ profile: GameProfile) -> ModStatus {
        guard profile.isMod, let root = installRootURL,
              let directory = profile.modDirectory(installRoot: root) else {
            return .unknown
        }

        let missing = profile.missingModFiles(installRoot: root)
        guard missing.isEmpty else {
            let exists = FileManager.default.fileExists(atPath: directory.path)
            return ModStatus(installed: false, damaged: exists, outdated: false, missingCount: missing.count)
        }

        guard profile.isModOutdated(installRoot: root) else {
            return ModStatus(installed: true, damaged: false, outdated: false, missingCount: 0)
        }

        return ModStatus(installed: false, damaged: false, outdated: true, missingCount: 0)
    }

    func modState(_ profile: GameProfile) -> ModInstallState {
        guard let root = installRootURL else { return .idle }

        let state = modInstaller.state(for: profile.id, in: root)
        guard case .idle = state else { return state }

        return isModInstalled(profile) ? .completed : .idle
    }

    func requestModReinstall(_ profile: GameProfile) {
        modConfirmation = ModConfirmation(kind: .reinstall, profile: profile)
    }

    func requestModRemoval(_ profile: GameProfile) {
        modConfirmation = ModConfirmation(kind: .remove, profile: profile)
    }

    func confirmModAction(_ confirmation: ModConfirmation) {
        switch confirmation.kind {
        case .reinstall: installMod(confirmation.profile)
        case .remove: removeMod(confirmation.profile)
        }
    }

    func installMod(_ profile: GameProfile) {
        guard let root = installRootURL else {
            Analytics.logModInstallFailed(profile.id, stage: "precheck", reason: "folder_not_selected")
            alertMessage = L10n.alerts.folderNotSelected
            return
        }

        apiSync.tick()
        modInstaller.install(profile, installRoot: root)
    }

    func removeMod(_ profile: GameProfile) {
        guard let root = installRootURL else { return }
        modInstaller.remove(profile, installRoot: root)
    }

    // MARK: - Locale packs

    private var selectedGameLanguage: String {
        gameLanguage.lowercased()
    }

    var localePackStatus: LocalePackStatus {
        guard selectedGameLanguage != SettingsDefaults.gameLanguage, isBaseReady(for: selectedProfile) else {
            return .hidden
        }

        let state = localeInstaller.state(for: selectedGameLanguage)
        if state.isRunning {
            return .running(state)
        }

        guard let pack = LocaleCatalog.shared.pack(for: selectedGameLanguage) else {
            return hasNativeVoices ? .native : .hidden
        }

        if case .failed(let message) = state {
            return .failed(message, pack)
        }

        if let version = installedLocaleVersion(of: pack) {
            return version < pack.packageVersion ? .outdated(pack) : .installed(pack)
        }

        return hasNativeVoices ? .native : .available(pack)
    }

    private var hasNativeVoices: Bool {
        let base = selectedProfile.baseProfile
        guard let directory = installDirectory(for: base) else { return false }
        return LocaleLayout.hasNativeVoices(language: selectedGameLanguage, profile: base, at: directory)
    }

    private func installedLocaleVersion(of pack: LocalePack) -> Int? {
        let targets = patchTargets
        let versions = targets.compactMap { LocaleManifest.read(language: pack.id, in: $0.directory)?.packageVersion }
        guard let version = versions.min() else { return nil }

        let complete = pack.markers.allSatisfy { marker in
            guard let url = LocaleLayout.installedURL(for: marker, targets: targets) else { return true }
            return FileManager.default.fileExists(atPath: url.path)
        }
        return complete ? version : nil
    }

    func installLocalePack() {
        guard let pack = LocaleCatalog.shared.pack(for: selectedGameLanguage) else { return }
        guard !modInstaller.isBusy, !assetPatcher.state.isRunning, !steamCMD.state.isRunning else { return }

        localeInstaller.install(pack, targets: patchTargets)
    }

    func removeLocalePack() {
        guard !modInstaller.isBusy, !assetPatcher.state.isRunning else { return }
        localeInstaller.remove(language: selectedGameLanguage, targets: patchTargets)
    }

    var isSteamPatchReady: Bool {
        assetPatcher.isCommunityPatchInstalled(.zeroHour, at: steamCMD.assetsDir)
    }

    var isPatchReady: Bool {
        isBaseReady(for: selectedProfile)
    }

    var needsPatching: Bool {
        switch activeTab {
        case .steam:
            return areSteamAssetsValid && !isPatchReady
                && !steamCMD.state.isRunning && !assetPatcher.state.isRunning
        case .local:
            return isPathValid && !isPatchReady && !assetPatcher.state.isRunning
        }
    }

    var needsResourceCopy: Bool {
        needsPatching && isInstallReadOnly
    }

    var manualCopyHint: String {
        let folderNames = patchTargets.map(\.directory.lastPathComponent).joined(separator: ", ")
        return String(format: L10n.local.copyManually, folderNames, installPath)
    }

    var canLaunch: Bool {
        guard !modInstaller.isBusy, !localeInstaller.isBusy else { return false }

        if selectedProfile.isMod {
            guard isModInstalled(selectedProfile), !isModDamaged(selectedProfile) else { return false }
        }

        if selectedProfile.isOwnMod {
            guard ownMod.state.isLaunchable else { return false }
        }

        switch activeTab {
        case .steam: return areSteamAssetsValid && isPatchReady
            && !steamCMD.state.isRunning && !assetPatcher.state.isRunning
        case .local: return isPathValid && isPatchReady && !assetPatcher.state.isRunning
        }
    }

    var hasRunningJobs: Bool {
        modInstaller.isBusy || localeInstaller.isBusy || assetPatcher.state.isRunning || steamCMD.state.isRunning
            || resourceCopier.state.isRunning || discInstaller.state.isRunning || folderManager.isBusy
    }

    func canInstallInPlace(_ update: AppUpdate) -> Bool {
        guard launcherUpdater.state.acceptsInstall else { return false }
        return launcherUpdater.canInstall(update)
    }

    var canRequestUpdateAccessAgain: Bool {
        launcherUpdater.state == .accessDenied && LauncherBundle.canRequestAccessAgain
    }

    func installUpdate(_ update: AppUpdate) {
        guard isReadyToReplaceBundle() else { return }
        launcherUpdater.install(update)
    }

    func requestUpdateAccessAgain(_ update: AppUpdate) {
        guard isReadyToReplaceBundle() else { return }
        launcherUpdater.requestAccessAgain(update)
    }

    private func isReadyToReplaceBundle() -> Bool {
        guard !hasRunningJobs else { return false }
        guard !LauncherBundle.hasRunningSiblings else {
            alertMessage = L10n.update.gameRunning
            return false
        }

        return true
    }

    var effectiveInstallPath: String {
        switch activeTab {
        case .steam: return steamCMD.installDir.path
        case .local: return installPath
        }
    }

    func chooseFolder() {
        guard !modInstaller.isBusy, !localeInstaller.isBusy, !resourceCopier.state.isRunning,
              !discInstaller.state.isRunning, !folderManager.isBusy else { return }

        let panel = NSOpenPanel()
        panel.canChooseFiles = false
        panel.canChooseDirectories = true
        panel.allowsMultipleSelection = false
        panel.message = NSLocalizedString("Select the Windows Game Folder (containing .big files)", comment: "")

        if panel.runModal() == .OK, let url = panel.url {
            Analytics.logFolderChosen(isValid: _validateGameFolder(at: url))
            resourceCopier.reset()
            discInstaller.reset()

            DispatchQueue.main.async {
                self.installPath = url.path
                UserDefaults.standard.set(self.installPath, forKey: "GENERALS_INSTALL_PATH")
                self.objectWillChange.send()
            }
        }
    }

    func requestPatching() {
        guard !modInstaller.isBusy, !localeInstaller.isBusy, !needsResourceCopy else { return }

        switch activeTab {
        case .steam:
            confirmPatching()
        case .local:
            showPatchConfirmation = true
        }
    }

    func confirmPatching() {
        guard !modInstaller.isBusy, !localeInstaller.isBusy else { return }

        Analytics.logPatchStarted(source: activeTab.rawValue)

        let rootDir: URL
        switch activeTab {
        case .steam: rootDir = steamCMD.installDir
        case .local: rootDir = URL(fileURLWithPath: installPath)
        }

        assetPatcher.startPatching(rootDir: rootDir, targets: patchTargets)
    }

    func copyGameResources() {
        guard needsResourceCopy, !hasRunningJobs else { return }

        let destination = folderManager.location(of: .resourceCopy)
        if _validateGameFolder(at: destination) {
            useInstallPath(destination)
            return
        }

        resourceCopier.copy(patchTargets.map(\.directory), to: destination) { [weak self] copied in
            self?.useInstallPath(copied)
        }
    }

    func openDiscInstall() {
        guard !hasRunningJobs, activeSheet == nil else { return }

        discSelection = DiscSelection()
        activeSheet = .discInstall
    }

    func startDiscInstall() {
        guard discSelection.isComplete, !hasRunningJobs else { return }

        resourceCopier.reset()
        discInstaller.install(discSelection.productSources, into: folderManager.location(of: .discInstall)) { [weak self] root in
            self?.switchToDiscInstall(root)
        }
    }

    private func switchToDiscInstall(_ root: URL) {
        guard _validateGameFolder(at: root) else { return }

        useInstallPath(root)
        guard needsPatching else { return }
        requestPatching()
    }

    private func useInstallPath(_ url: URL) {
        storeInstallPath(url.path)
    }

    private func storeInstallPath(_ path: String) {
        installPath = path
        UserDefaults.standard.set(installPath, forKey: "GENERALS_INSTALL_PATH")
    }

    // MARK: - Folders

    func shareLogs() {
        LogsSharer.share { [weak self] problem in
            self?.logsShareProblem = problem
        }
    }

    func openFolders() {
        folderManager.dismissProblem()
        folderManager.measureSizes()
        leaveGuide(to: .folders)
    }

    func closeFolders() {
        guard !folderManager.isBusy else { return }
        leavePage()
    }

    func moveFolder(_ anchor: FolderAnchor, into parent: URL) {
        guard isFolderChangeAllowed() else { return }

        folderManager.move(anchor, into: parent) { [weak self] relocation in
            self?.followMovedFolders(relocation.transfers)
        }
    }

    func requestFolderClear(_ anchor: FolderAnchor, scope: FolderClearScope) {
        folderConfirmation = .clear(anchor, scope)
    }

    func requestFolderModRemoval(_ profile: GameProfile, under root: URL) {
        folderConfirmation = .removeMod(profile, root)
    }

    func cancelFolderConfirmation() {
        folderConfirmation = nil
    }

    func confirmFolderAction(_ confirmation: FolderConfirmation) {
        folderConfirmation = nil

        switch confirmation {
        case .clear(let anchor, let scope): clearFolder(anchor, scope: scope)
        case .removeMod(let profile, let root): removeMod(profile, under: root)
        }
    }

    private func clearFolder(_ anchor: FolderAnchor, scope: FolderClearScope) {
        guard isFolderChangeAllowed() else { return }

        let location = folderManager.location(of: anchor)
        folderManager.clear(scope, of: anchor) { [weak self] in
            self?.forgetClearedInstall(at: location, of: anchor, scope: scope)
        }
    }

    private func removeMod(_ profile: GameProfile, under root: URL) {
        guard isFolderChangeAllowed() else { return }
        modInstaller.remove(profile, installRoot: root)
    }

    private func isFolderChangeAllowed() -> Bool {
        if hasRunningJobs {
            folderManager.report(L10n.folders.busy)
            return false
        }

        if LauncherBundle.hasRunningSiblings {
            folderManager.report(L10n.folders.gameRunning)
            return false
        }

        return true
    }

    private func followMovedFolders(_ transfers: [FolderTransfer]) {
        invalidateValidation()
        guard !installPath.isEmpty else { return }

        let installURL = URL(fileURLWithPath: installPath)
        guard let transfer = transfers.first(where: { installURL.isInside($0.source) }) else { return }

        storeInstallPath(installURL.rebased(from: transfer.source, to: transfer.target).path)
    }

    private func forgetClearedInstall(at location: URL, of anchor: FolderAnchor, scope: FolderClearScope) {
        invalidateValidation()
        guard scope == .everything, anchor.holdsGameInstall, !installPath.isEmpty else { return }
        guard URL(fileURLWithPath: installPath).isInside(location) else { return }

        storeInstallPath("")
    }

    func launchGame() {
        guard canLaunch else { return }
        isLaunching = true

        let profile = selectedProfile
        guard let executableURL = Bundle.main.executableURL?
            .deletingLastPathComponent()
            .appendingPathComponent(profile.executableName) else {
            Analytics.logLaunchFailed(reason: "executable_path_unresolved")
            isLaunching = false
            return
        }

        guard FileManager.default.fileExists(atPath: executableURL.path) else {
            Analytics.logLaunchFailed(reason: "binary_not_found")
            alertMessage = String(format: L10n.alerts.binaryNotFound, profile.displayName, executableURL.path)
            isLaunching = false
            return
        }

        let arguments: [String]
        switch _launchArguments(for: profile) {
        case .success(let modArguments):
            arguments = modArguments + _dataPackArguments(for: profile)
        case .failure(let error):
            Analytics.logLaunchFailed(reason: error.analyticsReason)
            alertMessage = error.alertMessage(for: profile)
            isLaunching = false
            return
        }

        let launch = _launchCommand(for: profile, gameURL: executableURL, arguments: arguments)
        let task = Process()
        task.executableURL = launch.executableURL
        task.currentDirectoryURL = executableURL.deletingLastPathComponent()
        task.arguments = launch.arguments
        task.environment = _launchEnvironment(for: profile)

        do {
            try task.run()

            DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) {
                if let app = NSRunningApplication(processIdentifier: task.processIdentifier) {
                    app.activate(options: .activateIgnoringOtherApps)
                }

                Analytics.logGameLaunched {
                    NSApplication.shared.terminate(nil)
                }
            }
        } catch {
            Analytics.logLaunchFailed(reason: "process_run_failed")
            alertMessage = String(format: L10n.alerts.launchFailed, error.localizedDescription)
            isLaunching = false
        }
    }

    var worldBuilderURL: URL? {
        guard let name = selectedProfile.worldBuilderExecutableName,
              let url = Bundle.main.executableURL?.deletingLastPathComponent().appendingPathComponent(name),
              FileManager.default.fileExists(atPath: url.path) else {
            return nil
        }

        return url
    }

    func launchWorldBuilder() {
        guard canLaunch, let executableURL = worldBuilderURL else { return }

        let profile = selectedProfile
        let arguments: [String]
        switch _launchArguments(for: profile) {
        case .success(let modArguments):
            arguments = modArguments
        case .failure(let error):
            alertMessage = error.alertMessage(for: profile)
            return
        }

        let task = Process()
        task.executableURL = executableURL
        task.currentDirectoryURL = executableURL.deletingLastPathComponent()
        task.arguments = arguments
        task.environment = _worldBuilderEnvironment(for: profile)

        do {
            try task.run()
        } catch {
            alertMessage = String(format: L10n.alerts.launchFailed, error.localizedDescription)
            return
        }

        DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) {
            NSRunningApplication(processIdentifier: task.processIdentifier)?.activate(options: .activateIgnoringOtherApps)
        }
    }

    private func _launchEnvironment(for profile: GameProfile) -> [String: String] {
        var env = ProcessInfo.processInfo.environment
        env["GENERALS_INSTALL_PATH"] = effectiveInstallPath
        env[FolderLocations.engineDocumentsEnvironmentKey] = folderManager.location(of: .playerData).path
        env[FolderLocations.genOnlineRootEnvironmentKey] = profile.onlineDataDirURL.path
        env[LauncherSession.startedAtEnvironmentKey] = String(Int(LauncherSession.startedAt.timeIntervalSince1970))
        env[SupportIdentity.environmentKey] = SupportIdentity.current
        return env
    }

    // The bootstrapper consumes -anticheat_settings and forwards the other arguments to the game.
    private func _launchCommand(for profile: GameProfile, gameURL: URL, arguments: [String]) -> (executableURL: URL, arguments: [String]) {
        guard profile.supports(.easyAntiCheat), easyAntiCheat, let bootstrapperURL = profile.easyAntiCheatBootstrapperURL else {
            return (gameURL, arguments)
        }

        return (bootstrapperURL, ["-anticheat_settings=\(profile.easyAntiCheatSettingsFileName)"] + arguments)
    }

    private func _worldBuilderEnvironment(for profile: GameProfile) -> [String: String] {
        var env = _launchEnvironment(for: profile)
        guard let mod = profile.mod else { return env }

        env[ModArtwork.worldBuilderMedallionEnvironmentKey] = ModArtwork.shared.medallionFilePath(for: mod)
        return env
    }

    private enum ModLaunchError: Error {
        case folderMissing
        case configMissing
        case ownMod(OwnModLaunchFailure)

        var analyticsReason: String {
            switch self {
            case .folderMissing: return "mod_folder_missing"
            case .configMissing: return "mod_config_missing"
            case .ownMod(let failure): return failure.analyticsReason
            }
        }

        func alertMessage(for profile: GameProfile) -> String {
            switch self {
            case .folderMissing: return L10n.alerts.modFolderMissing
            case .configMissing: return String(format: L10n.alerts.modConfigMissing, profile.displayName, ModSpec.configFileName)
            case .ownMod(let failure): return failure.message
            }
        }
    }

    private func _launchArguments(for profile: GameProfile) -> Result<[String], ModLaunchError> {
        guard profile.isOwnMod else { return _modArguments(for: profile) }
        return ownMod.launchArguments().mapError(ModLaunchError.ownMod)
    }

    private func _modArguments(for profile: GameProfile) -> Result<[String], ModLaunchError> {
        guard profile.isMod else { return .success([]) }

        guard let root = installRootURL,
              let modDir = profile.modDirectory(installRoot: root) else {
            return .failure(.folderMissing)
        }

        let configURL = modDir.appendingPathComponent(ModSpec.configFileName)
        guard FileManager.default.fileExists(atPath: configURL.path) else {
            return .failure(.configMissing)
        }

        return .success(["-mod", configURL.path])
    }

    private func _dataPackArguments(for profile: GameProfile) -> [String] {
        guard genOnlineCommunityPatch, profile.supports(.genOnlineCommunityPatch) else { return [] }
        guard let directory = installDirectory(for: profile) else { return [] }

        return GenOnlineDataPacks.communityPatchArguments(installDirectory: directory)
    }

    func hotkeyFiles(for profile: GameProfile) -> HotkeyFiles? {
        guard _hotkeyProfileRoot(for: profile) != nil else { return nil }
        return HotkeyFiles(directory: profile.hotkeyWorkDirURL(language: gameLanguage))
    }

    func syncHotkeyPresets(_ package: HotkeyPresetPackage?) {
        hotkeyPresetInstaller.syncIfNeeded(package, targets: patchTargets)
    }

    func hotkeyInstallRoot(for profile: GameProfile) -> URL? {
        _hotkeyProfileRoot(for: profile)?.resolvingSymlinksInPath()
    }

    func syncHotkeyPresetsToInstall() {
        guard !isInitializing else { return }

        let profiles = GameProfile.baseGames + GameProfile.mods
        hotkeyPresetReapplier.sync(profiles.compactMap(_hotkeyReapplyJob(for:)))
    }

    private func _hotkeyReapplyJob(for profile: GameProfile) -> HotkeyReapplyJob? {
        guard let installRoot = hotkeyInstallRoot(for: profile),
              FileManager.default.fileExists(atPath: installRoot.path),
              let files = hotkeyFiles(for: profile),
              let launch = hotkeyEngineLaunch(for: profile) else {
            return nil
        }

        return HotkeyReapplyJob(profile: profile, files: files, launch: launch, installRoot: installRoot)
    }

    func hotkeyEngineLaunch(for profile: GameProfile) -> HotkeyEngineLaunch? {
        guard let executableURL = Bundle.main.executableURL?
            .deletingLastPathComponent()
            .appendingPathComponent(profile.executableName),
              FileManager.default.fileExists(atPath: executableURL.path),
              case .success(let modArguments) = _modArguments(for: profile) else {
            return nil
        }

        return HotkeyEngineLaunch(
            executable: executableURL,
            arguments: ["-headless"] + modArguments,
            environment: _launchEnvironment(for: profile)
        )
    }

    private func _hotkeyProfileRoot(for profile: GameProfile) -> URL? {
        guard profile.isMod else { return installDirectory(for: profile) }
        guard let installRoot = installRootURL else { return nil }

        return profile.modDirectory(installRoot: installRoot)
    }

    private func _removeLegacyHotkeyFiles() {
        guard !HotkeyLegacyFiles.isRemoved, let installRoot = installRootURL else { return }

        let baseDataDirs = patchTargets.map { $0.directory.appendingPathComponent($0.profile.localeDirName) }
        let modsRoot = installRoot.appendingPathComponent(ModSpec.modsDirName)
        let modDirs = (try? FileManager.default.contentsOfDirectory(at: modsRoot, includingPropertiesForKeys: nil)) ?? []
        let modDataDirs = modDirs.map { $0.appendingPathComponent(GameProfile.zeroHour.localeDirName) }

        HotkeyLegacyFiles.remove(fromDataDirectories: baseDataDirs + modDataDirs)
    }

    func checkForCrash() {
        guard activeSheet == nil, !isSendingCrashReport, let crash = CrashReports.pending() else { return }

        guard CrashReports.wasPrompted(crash) else {
            CrashReports.markPrompted(crash)
            activeSheet = .crash(crash)
            return
        }

        sendCrashReport(crash)
    }

    private func sendCrashReport(_ crash: PendingCrash) {
        isSendingCrashReport = true
        SupportSender.send(.crashReport(crash)) { [weak self] outcome in
            self?.isSendingCrashReport = false
            guard outcome == .sent else { return }
            CrashReports.markReported(crash)
        }
    }

    private func _validateGameFolder(at url: URL) -> Bool {
        let fm = FileManager.default
        guard let items = try? fm.contentsOfDirectory(at: url, includingPropertiesForKeys: [.isDirectoryKey], options: .skipsHiddenFiles) else {
            return false
        }

        var hasZH = false
        var hasBase = false

        for itemURL in items {
            guard let isDir = try? itemURL.resourceValues(forKeys: [.isDirectoryKey]).isDirectory, isDir else { continue }
            guard let subItems = try? fm.contentsOfDirectory(atPath: itemURL.path) else { continue }

            if subItems.contains(where: { $0.lowercased() == "inizh.big" }) { hasZH = true }
            if subItems.contains(where: { $0.lowercased() == "ini.big" }) { hasBase = true }

            if hasZH && hasBase { return true }
        }

        return false
    }
}
