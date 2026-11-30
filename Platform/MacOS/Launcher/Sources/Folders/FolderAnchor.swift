import Foundation

enum FolderAnchor: String, CaseIterable, Codable, Identifiable {
    case steamInstall
    case discInstall
    case resourceCopy
    case playerData
    case steamCMD
    case launcherCache

    enum Section: CaseIterable {
        case game
        case playerData
        case service
    }

    var id: String { rawValue }

    var section: Section {
        switch self {
        case .steamInstall, .discInstall, .resourceCopy:
            return .game
        case .playerData:
            return .playerData
        case .steamCMD, .launcherCache:
            return .service
        }
    }

    var isMovable: Bool {
        section != .service
    }

    var holdsGameInstall: Bool {
        section == .game
    }

    var clearScopes: [FolderClearScope] {
        section == .playerData ? [.logs, .caches] : [.everything]
    }

    var keptEntryNames: Set<String> {
        self == .launcherCache ? [FolderLocations.cacheFileName] : []
    }

    func contentRoots(at location: URL) -> [URL] {
        guard let entries = sharedParentEntries else {
            return [location]
        }

        return entries.map { location.appendingPathComponent($0, isDirectory: true) }
    }

    func relocated(_ location: URL, into parent: URL) -> URL {
        guard sharedParentEntries == nil else {
            return parent
        }

        return parent.appendingPathComponent(location.lastPathComponent, isDirectory: true)
    }

    func transfers(from location: URL, to destination: URL) -> [FolderTransfer] {
        zip(contentRoots(at: location), contentRoots(at: destination)).map { source, target in
            FolderTransfer(source: source, target: target)
        }
    }

    private var sharedParentEntries: [String]? {
        guard self == .playerData else {
            return nil
        }

        return GameProfile.baseGames.map(\.userDataDirName)
    }
}
