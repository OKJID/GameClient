import Foundation

enum ResourceCopyState: Equatable {
    case idle
    case copying(progress: Double)
    case completed
    case failed(String)

    var isRunning: Bool {
        guard case .copying = self else { return false }
        return true
    }

    var progressText: String {
        guard case .copying(let progress) = self else { return "" }
        return String(format: L10n.local.copying, progress * 100)
    }
}

enum ResourceCopyError: LocalizedError {
    case unreadableSource(URL)
    case unwritableDestination(URL)
    case destinationNotEmpty(URL)

    var errorDescription: String? {
        switch self {
        case .unreadableSource(let url): return "No read access to \(url.path)"
        case .unwritableDestination(let url): return "No write access to \(url.path)"
        case .destinationNotEmpty(let url): return "\(url.path) already exists and is not empty"
        }
    }
}

class ResourceCopier: ObservableObject {
    @Published private(set) var state: ResourceCopyState = .idle

    func copy(_ sources: [URL], to destination: URL, onCompleted: @escaping (URL) -> Void) {
        guard !state.isRunning, !sources.isEmpty else { return }

        state = .copying(progress: 0)

        DispatchQueue.global(qos: .userInitiated).async {
            let result = Result { try self.copyAll(sources, to: destination) }
            DispatchQueue.main.async {
                self.finish(result, destination: destination, onCompleted: onCompleted)
            }
        }
    }

    func reset() {
        guard !state.isRunning else { return }
        state = .idle
    }

    private func finish(_ result: Result<Void, Error>, destination: URL, onCompleted: (URL) -> Void) {
        switch result {
        case .success:
            state = .completed
            onCompleted(destination)
        case .failure(let error):
            state = .failed(error.localizedDescription)
        }
    }

    private func copyAll(_ sources: [URL], to destination: URL) throws {
        let fm = FileManager.default
        try Self.checkAccess(sources, destination: destination, fm: fm)

        let createsRoot = !fm.fileExists(atPath: destination.path)
        let copy = StagedDirectoryCopy(
            transfers: sources.map { FolderTransfer(source: $0, target: destination.appendingPathComponent($0.lastPathComponent, isDirectory: true)) },
            prepareStaged: { try Self.grantOwnerWrite(to: $0, fm: fm) },
            reportProgress: { [weak self] in self?.publishProgress($0) }
        )

        do {
            try fm.createDirectory(at: destination, withIntermediateDirectories: true)
            try copy.run()
        } catch {
            if createsRoot {
                try? fm.removeItem(at: destination)
            }
            throw error
        }
    }

    private func publishProgress(_ fraction: Double) {
        DispatchQueue.main.async {
            guard self.state.isRunning else { return }
            self.state = .copying(progress: fraction)
        }
    }

    private static func checkAccess(_ sources: [URL], destination: URL, fm: FileManager) throws {
        if let unreadable = sources.first(where: { !fm.isReadableFile(atPath: $0.path) }) {
            throw ResourceCopyError.unreadableSource(unreadable)
        }

        let writableDir = fm.fileExists(atPath: destination.path) ? destination : destination.deletingLastPathComponent()
        guard fm.isWritableFile(atPath: writableDir.path) else {
            throw ResourceCopyError.unwritableDestination(writableDir)
        }

        let visibleEntries = (try? fm.contentsOfDirectory(at: destination, includingPropertiesForKeys: nil, options: .skipsHiddenFiles)) ?? []
        guard visibleEntries.isEmpty else {
            throw ResourceCopyError.destinationNotEmpty(destination)
        }
    }

    private static func grantOwnerWrite(to staging: URL, fm: FileManager) throws {
        try addOwnerWrite(to: staging, fm: fm)

        guard let enumerator = fm.enumerator(at: staging, includingPropertiesForKeys: nil) else { return }
        for case let item as URL in enumerator {
            try addOwnerWrite(to: item, fm: fm)
        }
    }

    private static func addOwnerWrite(to url: URL, fm: FileManager) throws {
        let attributes = try fm.attributesOfItem(atPath: url.path)
        guard attributes[.type] as? FileAttributeType != .typeSymbolicLink else { return }

        let permissions = (attributes[.posixPermissions] as? NSNumber)?.intValue ?? 0
        guard permissions & 0o200 == 0 else { return }

        try fm.setAttributes([.posixPermissions: permissions | 0o200], ofItemAtPath: url.path)
    }
}
