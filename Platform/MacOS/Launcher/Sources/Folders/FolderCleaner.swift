import Foundation

enum FolderCleaner {
    static func clear(_ scope: FolderClearScope, of anchor: FolderAnchor, at location: URL) throws {
        let fm = FileManager.default
        if scope == .everything && anchor.keptEntryNames.isEmpty {
            try removeIfPresent(location, fm: fm)
            return
        }

        for root in anchor.contentRoots(at: location) {
            for directory in scope.scannedDirectories(in: root) {
                try removeEntries(in: directory, matching: scope, keeping: anchor.keptEntryNames, fm: fm)
            }
        }
    }

    private static func removeEntries(
        in directory: URL,
        matching scope: FolderClearScope,
        keeping kept: Set<String>,
        fm: FileManager
    ) throws {
        let entries = (try? fm.contentsOfDirectory(at: directory, includingPropertiesForKeys: nil)) ?? []
        for entry in entries where scope.matches(entry.lastPathComponent) && !kept.contains(entry.lastPathComponent) {
            try fm.removeItem(at: entry)
        }
    }

    private static func removeIfPresent(_ url: URL, fm: FileManager) throws {
        guard fm.fileExists(atPath: url.path) else {
            return
        }

        try fm.removeItem(at: url)
    }
}
