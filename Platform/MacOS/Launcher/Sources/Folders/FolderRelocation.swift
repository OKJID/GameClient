import Foundation

enum FolderRelocationError: LocalizedError {
    case insideItself(URL)
    case unwritableParent(URL)

    var errorDescription: String? {
        switch self {
        case .insideItself(let url): return String(format: L10n.folders.insideItself, url.path)
        case .unwritableParent(let url): return String(format: L10n.folders.unwritable, url.path)
        }
    }
}

struct FolderRelocationResult {
    let transfers: [FolderTransfer]
    let leftovers: [URL]
}

struct FolderRelocation {
    typealias PendingMove = FolderLocations.PendingMove

    let anchor: FolderAnchor
    let parent: URL
    let store: FolderLocations
    let reportProgress: (Double) -> Void

    func run() throws -> FolderRelocationResult? {
        let from = store.location(of: anchor)
        let to = anchor.relocated(from, into: parent)
        guard to.standardizedFileURL.path != from.standardizedFileURL.path else {
            return nil
        }

        let fm = FileManager.default
        let transfers = anchor.transfers(from: from, to: to).filter { fm.fileExists(atPath: $0.source.path) }
        try checkDestination(for: transfers, fm: fm)

        let sameVolume = transfers.allSatisfy { Self.isSameVolume($0.source, parent) }
        let move = PendingMove(
            anchor: anchor, fromPath: from.path, toPath: to.path, transfers: transfers,
            phase: sameVolume ? .renaming : .copying
        )
        try store.beginMove(move)
        try transfer(move, fm: fm)

        let leftovers = sameVolume ? [] : try removeSources(of: move)
        try store.completeMove()
        return FolderRelocationResult(transfers: transfers, leftovers: leftovers)
    }

    static func resumeInterruptedMove(in store: FolderLocations) {
        guard let move = store.pendingMove else {
            return
        }

        let fm = FileManager.default
        switch move.phase {
        case .renaming:
            for transfer in move.transfers where fm.fileExists(atPath: transfer.source.path) && !fm.fileExists(atPath: transfer.target.path) {
                try? fm.moveItem(at: transfer.source, to: transfer.target)
            }
            try? store.completeMove()
        case .copying:
            StagedDirectoryCopy(transfers: move.transfers).rollBack()
            try? store.abandonMove()
        case .removingSources:
            _ = removeExistingSources(of: move.transfers, fm: fm)
            try? store.completeMove()
        }
    }

    private func checkDestination(for transfers: [FolderTransfer], fm: FileManager) throws {
        guard fm.isWritableFile(atPath: parent.path) else {
            throw FolderRelocationError.unwritableParent(parent)
        }

        if let nested = transfers.first(where: { parent.isInside($0.source) }) {
            throw FolderRelocationError.insideItself(nested.source)
        }

        if let occupied = transfers.first(where: { fm.fileExists(atPath: $0.target.path) }) {
            throw StagedCopyError.targetExists(occupied.target)
        }
    }

    private func transfer(_ move: PendingMove, fm: FileManager) throws {
        do {
            if move.phase == .renaming {
                try rename(move.transfers, fm: fm)
            } else {
                try StagedDirectoryCopy(transfers: move.transfers, reportProgress: reportProgress).run()
            }
        } catch {
            try? store.abandonMove()
            throw error
        }
    }

    private func rename(_ transfers: [FolderTransfer], fm: FileManager) throws {
        var renamed: [FolderTransfer] = []
        do {
            for transfer in transfers {
                try fm.moveItem(at: transfer.source, to: transfer.target)
                renamed.append(transfer)
            }
        } catch {
            renamed.reversed().forEach { try? fm.moveItem(at: $0.target, to: $0.source) }
            throw error
        }
    }

    private func removeSources(of move: PendingMove) throws -> [URL] {
        try store.advanceMove(to: .removingSources)
        return Self.removeExistingSources(of: move.transfers, fm: FileManager.default)
    }

    private static func removeExistingSources(of transfers: [FolderTransfer], fm: FileManager) -> [URL] {
        transfers.compactMap { transfer in
            guard fm.fileExists(atPath: transfer.source.path) else {
                return nil
            }

            return (try? fm.removeItem(at: transfer.source)) == nil ? transfer.source : nil
        }
    }

    private static func isSameVolume(_ first: URL, _ second: URL) -> Bool {
        guard let firstVolume = volumeIdentifier(of: first), let secondVolume = volumeIdentifier(of: second) else {
            return false
        }

        return firstVolume.isEqual(secondVolume)
    }

    private static func volumeIdentifier(of url: URL) -> NSObjectProtocol? {
        (try? url.resourceValues(forKeys: [.volumeIdentifierKey]))?.volumeIdentifier
    }
}
