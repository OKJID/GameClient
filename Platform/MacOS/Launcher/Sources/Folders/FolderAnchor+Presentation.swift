import Foundation

extension FolderAnchor {
    static func installs(for tab: LauncherViewModel.Tab) -> [FolderAnchor] {
        switch tab {
        case .steam: return [.steamInstall]
        case .local: return [.discInstall, .resourceCopy]
        }
    }

    var title: String {
        switch self {
        case .steamInstall: return L10n.folders.steamInstall
        case .discInstall: return L10n.folders.discInstall
        case .resourceCopy: return L10n.folders.resourceCopy
        case .playerData: return L10n.folders.playerData
        case .steamCMD: return L10n.folders.steamCMD
        case .launcherCache: return L10n.folders.launcherCache
        }
    }

    var clearConsequence: String {
        switch self {
        case .steamInstall: return L10n.folders.consequenceSteamInstall
        case .discInstall: return L10n.folders.consequenceDiscInstall
        case .resourceCopy: return L10n.folders.consequenceResourceCopy
        case .steamCMD: return L10n.folders.consequenceSteamCMD
        case .launcherCache: return L10n.folders.consequenceLauncherCache
        case .playerData: return ""
        }
    }
}

extension FolderAnchor.Section {
    static let shared: [FolderAnchor.Section] = [.playerData, .service]

    var title: String {
        switch self {
        case .game: return L10n.folders.sectionGame
        case .playerData: return L10n.folders.sectionPlayerData
        case .service: return L10n.folders.sectionService
        }
    }

    var anchors: [FolderAnchor] {
        FolderAnchor.allCases.filter { $0.section == self }
    }
}

extension PlayerDataCategory {
    var title: String {
        switch self {
        case .saves: return L10n.folders.categorySaves
        case .maps: return L10n.folders.categoryMaps
        case .settings: return L10n.folders.categorySettings
        case .online: return L10n.folders.categoryOnline
        case .screenshots: return L10n.folders.categoryScreenshots
        case .logs: return L10n.folders.categoryLogs
        case .caches: return L10n.folders.categoryCaches
        case .other: return L10n.folders.categoryOther
        }
    }
}

extension FolderClearScope {
    var buttonTitle: String {
        switch self {
        case .everything: return L10n.folders.clear
        case .logs: return L10n.folders.clearLogs
        case .caches: return L10n.folders.clearCaches
        }
    }

    func confirmation(for anchor: FolderAnchor, at location: URL) -> String {
        switch self {
        case .everything: return String(format: L10n.folders.confirmClearEverything, location.path) + " " + anchor.clearConsequence
        case .logs: return L10n.folders.confirmClearLogs
        case .caches: return L10n.folders.confirmClearCaches
        }
    }
}
