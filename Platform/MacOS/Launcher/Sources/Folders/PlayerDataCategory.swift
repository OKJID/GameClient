import Foundation

struct PlayerDataGroup: Identifiable {
    let category: PlayerDataCategory
    let entries: [FolderEntry]

    var id: PlayerDataCategory { category }
}

enum PlayerDataCategory: CaseIterable, Identifiable {
    case saves
    case maps
    case settings
    case online
    case screenshots
    case logs
    case caches
    case other

    private static let saveNames: Set<String> = ["Save", "Replays"]
    private static let replayExtension = "rep"
    private static let mapNames: Set<String> = ["Maps", "maps", "MapPreviews", "GeneralsOnlineGameData"]
    private static let settingsExtension = "ini"
    private static let settingsNames: Set<String> = ["Hotkeys"]
    private static let onlineNames: Set<String> = [GameProfile.onlineDataDirName]
    private static let screenshotNames: Set<String> = ["GeneralsOnlineScreenshots", "Screenshots"]

    var id: Self { self }

    var clearScope: FolderClearScope? {
        switch self {
        case .logs: return .logs
        case .caches: return .caches
        case .saves, .maps, .settings, .online, .screenshots, .other: return nil
        }
    }

    static func grouped(_ entries: [FolderEntry]) -> [PlayerDataGroup] {
        let byCategory = Dictionary(grouping: entries, by: category(of:))
        return allCases.compactMap { category in
            byCategory[category].map { PlayerDataGroup(category: category, entries: $0) }
        }
    }

    private static func category(of entry: FolderEntry) -> PlayerDataCategory {
        allCases.first { $0.contains(entry) } ?? .other
    }

    private func contains(_ entry: FolderEntry) -> Bool {
        let name = entry.name
        let fileExtension = entry.url.pathExtension.lowercased()
        switch self {
        case .saves: return Self.saveNames.contains(name) || fileExtension == Self.replayExtension
        case .maps: return Self.mapNames.contains(name)
        case .settings: return Self.settingsNames.contains(name) || fileExtension == Self.settingsExtension
        case .online: return Self.onlineNames.contains(name)
        case .screenshots: return Self.screenshotNames.contains(name)
        case .logs: return FolderClearScope.logs.matches(name)
        case .caches: return FolderClearScope.caches.matches(name)
        case .other: return true
        }
    }
}
