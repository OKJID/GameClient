import Foundation

final class FolderLocations {
    enum MovePhase: String, Codable {
        case renaming
        case copying
        case removingSources
    }

    struct PendingMove: Codable, Equatable {
        let anchor: FolderAnchor
        let fromPath: String
        let toPath: String
        let transfers: [FolderTransfer]
        var phase: MovePhase

        var from: URL { URL(fileURLWithPath: fromPath, isDirectory: true) }
        var to: URL { URL(fileURLWithPath: toPath, isDirectory: true) }
    }

    private struct Record: Codable {
        var locations: [String: String]
        var pendingMove: PendingMove?
    }

    static let shared = FolderLocations()
    static let cacheFileName = "folders.json"
    static let engineDocumentsEnvironmentKey = "GENERALS_USER_DOCUMENTS_DIR"
    static let genOnlineRootEnvironmentKey = "GENONLINE_ROOT_DIR"

    private let queue = DispatchQueue(label: "FolderLocations")
    private var record: Record

    private init() {
        record = Self.loadRecord()
        FolderRelocation.resumeInterruptedMove(in: self)
    }

    var pendingMove: PendingMove? {
        queue.sync { record.pendingMove }
    }

    func location(of anchor: FolderAnchor) -> URL {
        guard anchor != .launcherCache else {
            return ApiCache.folderURL
        }

        let stored = queue.sync { record.locations[anchor.rawValue] }
        return stored.map { URL(fileURLWithPath: $0, isDirectory: true) } ?? Self.builtInLocation(of: anchor)
    }

    func beginMove(_ move: PendingMove) throws {
        try update { $0.pendingMove = move }
    }

    func advanceMove(to phase: MovePhase) throws {
        try update { $0.pendingMove?.phase = phase }
    }

    func completeMove() throws {
        try update { record in
            guard let move = record.pendingMove else { return }
            record.locations[move.anchor.rawValue] = move.toPath
            record.pendingMove = nil
        }
    }

    func abandonMove() throws {
        try update { $0.pendingMove = nil }
    }

    private func update(_ change: (inout Record) -> Void) throws {
        try queue.sync {
            var next = record
            change(&next)
            try Self.save(next)
            record = next
        }
    }

    private static func loadRecord() -> Record {
        let cached = (try? ApiCache.load(cacheFileName) { try? JSONDecoder().decode(Record.self, from: $0) }) ?? nil
        var record = cached ?? Record(locations: [:], pendingMove: nil)
        let missing = storedAnchors.filter { record.locations[$0.rawValue] == nil }
        guard !missing.isEmpty else {
            return record
        }

        for anchor in missing {
            record.locations[anchor.rawValue] = builtInLocation(of: anchor).path
        }
        try? save(record)
        return record
    }

    private static func save(_ record: Record) throws {
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        try ApiCache.write(encoder.encode(record), as: cacheFileName)
    }

    private static var storedAnchors: [FolderAnchor] {
        FolderAnchor.allCases.filter { $0 != .launcherCache }
    }

    private static func builtInLocation(of anchor: FolderAnchor) -> URL {
        let fm = FileManager.default
        let home = fm.homeDirectoryForCurrentUser
        switch anchor {
        case .steamInstall:
            return fm.urls(for: .documentDirectory, in: .userDomainMask)[0].appendingPathComponent("Generals Online", isDirectory: true)
        case .discInstall:
            return home.appendingPathComponent("Generals Online from CD", isDirectory: true)
        case .resourceCopy:
            return home.appendingPathComponent("Generals Online Mac-Native", isDirectory: true)
        case .playerData:
            return home
        case .steamCMD:
            return fm.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0].appendingPathComponent("Generals Online", isDirectory: true)
        case .launcherCache:
            return ApiCache.folderURL
        }
    }
}
