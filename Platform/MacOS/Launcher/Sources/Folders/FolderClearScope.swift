import Foundation

enum FolderClearScope: String, Identifiable {
    case everything
    case logs
    case caches

    private static let onlineDataDirName = "GeneralsOnlineData"
    private static let logFileMarkers = ["MacCrash.txt", "MacDebug.txt"]
    private static let logEntryNames: Set<String> = ["GeneralsOnlineCrashData", "GeneralsOnline.log"]
    private static let crashInfoPrefix = "ReleaseCrashInfo"
    private static let cacheEntryNames: Set<String> = ["AudioCache", "Cache", "_tmpChunk.dat"]
    private static let mapCrcPrefix = "CRCAfter"
    private static let mapCrcSuffix = "Maps.dat"

    var id: String { rawValue }

    func scannedDirectories(in root: URL) -> [URL] {
        guard self == .logs else {
            return [root]
        }

        return [root, root.appendingPathComponent(Self.onlineDataDirName, isDirectory: true)]
    }

    func matches(_ entryName: String) -> Bool {
        switch self {
        case .everything:
            return true
        case .logs:
            return Self.isLog(entryName)
        case .caches:
            return Self.isCache(entryName)
        }
    }

    private static func isLog(_ name: String) -> Bool {
        if logEntryNames.contains(name) || name.hasPrefix(crashInfoPrefix) {
            return true
        }

        return logFileMarkers.contains { name.contains($0) }
    }

    private static func isCache(_ name: String) -> Bool {
        if cacheEntryNames.contains(name) {
            return true
        }

        return name.hasPrefix(mapCrcPrefix) && name.hasSuffix(mapCrcSuffix)
    }
}
