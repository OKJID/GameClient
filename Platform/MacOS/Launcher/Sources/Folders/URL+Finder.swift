import AppKit

extension URL {
    var existsOnDisk: Bool {
        FileManager.default.fileExists(atPath: path)
    }

    var isExistingDirectory: Bool {
        (try? resourceValues(forKeys: [.isDirectoryKey]).isDirectory) ?? false
    }

    func revealInFinder() {
        guard existsOnDisk else { return }

        if isExistingDirectory {
            NSWorkspace.shared.open(self)
            return
        }

        NSWorkspace.shared.activateFileViewerSelecting([self])
    }
}
