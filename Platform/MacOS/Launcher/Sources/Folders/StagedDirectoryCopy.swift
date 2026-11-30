import Foundation

struct FolderTransfer: Codable, Equatable {
    let source: URL
    let target: URL
}

enum StagedCopyError: LocalizedError {
    case targetExists(URL)

    var errorDescription: String? {
        switch self {
        case .targetExists(let url): return String(format: L10n.folders.targetExists, url.path)
        }
    }
}

struct StagedDirectoryCopy {
    private struct CopyItem {
        let source: URL
        let target: URL
        let bytes: Int64
    }

    private static let stagingSuffix = ".copying"

    let transfers: [FolderTransfer]
    var prepareStaged: (URL) throws -> Void = { _ in }
    var reportProgress: (Double) -> Void = { _ in }

    func run() throws {
        let fm = FileManager.default
        if let occupied = transfers.first(where: { fm.fileExists(atPath: $0.target.path) }) {
            throw StagedCopyError.targetExists(occupied.target)
        }

        do {
            try stageAll(fm: fm)
            try copyContents(fm: fm)
            try transfers.forEach { try prepareStaged(Self.stagingURL(for: $0)) }
            try promoteAll(fm: fm)
        } catch {
            rollBack()
            throw error
        }
    }

    func rollBack() {
        let fm = FileManager.default
        for transfer in transfers {
            try? fm.removeItem(at: Self.stagingURL(for: transfer))
            try? fm.removeItem(at: transfer.target)
        }
    }

    private func stageAll(fm: FileManager) throws {
        for transfer in transfers {
            let staging = Self.stagingURL(for: transfer)
            try? fm.removeItem(at: staging)
            try fm.createDirectory(at: staging, withIntermediateDirectories: true)
        }
    }

    private func copyContents(fm: FileManager) throws {
        let items = try transfers.flatMap { try Self.copyItems(of: $0, fm: fm) }
        let total = max(items.reduce(Int64(0)) { $0 + $1.bytes }, 1)
        var copied: Int64 = 0

        for item in items {
            try fm.copyItem(at: item.source, to: item.target)
            copied += item.bytes
            reportProgress(Double(copied) / Double(total))
        }
    }

    private func promoteAll(fm: FileManager) throws {
        for transfer in transfers {
            try fm.moveItem(at: Self.stagingURL(for: transfer), to: transfer.target)
        }
    }

    private static func copyItems(of transfer: FolderTransfer, fm: FileManager) throws -> [CopyItem] {
        let staging = stagingURL(for: transfer)
        return try fm.contentsOfDirectory(at: transfer.source, includingPropertiesForKeys: nil).map { child in
            CopyItem(
                source: child,
                target: staging.appendingPathComponent(child.lastPathComponent),
                bytes: DirectorySize.bytes(of: child)
            )
        }
    }

    private static func stagingURL(for transfer: FolderTransfer) -> URL {
        transfer.target
            .deletingLastPathComponent()
            .appendingPathComponent(".\(transfer.target.lastPathComponent)\(stagingSuffix)", isDirectory: true)
    }
}
