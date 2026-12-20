import Foundation

struct MsiCabinet {
    let name: String
    let lastSequence: Int
    let volumeLabel: String
    let diskPrompt: String

    var discKey: String {
        volumeLabel.isEmpty ? diskPrompt : volumeLabel
    }
}

struct MsiFile {
    let key: String
    let name: String
    let directory: String?
    let cabinet: String?
    let sequence: Int
    let size: Int

    var relativePath: String? {
        guard let directory else { return nil }
        return directory.isEmpty ? name : directory + "/" + name
    }
}

struct MsiDatabase {
    private static let installDirectoryKey = "INSTALLDIR"
    private static let maxDirectoryDepth = 64

    let cabinets: [MsiCabinet]
    let files: [MsiFile]

    init(url: URL) throws {
        let streams = MsiStreams(container: try CompoundFile(url: url))
        let strings = MsiStringPool(pool: try streams.data("!_StringPool"), data: try streams.data("!_StringData"))
        let tables = try MsiTables(streams: streams, strings: strings)
        let cabinets = try Self.loadCabinets(tables)
        self.cabinets = cabinets
        self.files = try Self.loadFiles(tables, cabinets: cabinets)
    }

    func files(in cabinet: MsiCabinet) -> [MsiFile] {
        files.filter { $0.cabinet == cabinet.name }
    }

    private static func loadCabinets(_ tables: MsiTables) throws -> [MsiCabinet] {
        try tables.rows(of: "Media")
            .compactMap { row -> MsiCabinet? in
                guard let name = row.string("Cabinet"), let lastSequence = row.integer("LastSequence") else {
                    return nil
                }

                return MsiCabinet(
                    name: name,
                    lastSequence: lastSequence,
                    volumeLabel: row.string("VolumeLabel") ?? "",
                    diskPrompt: row.string("DiskPrompt") ?? ""
                )
            }
            .sorted { $0.lastSequence < $1.lastSequence }
    }

    private static func loadFiles(_ tables: MsiTables, cabinets: [MsiCabinet]) throws -> [MsiFile] {
        let directories = try installRelativeDirectories(tables.rows(of: "Directory"))
        let componentDirectories = try componentDirectoryMap(tables.rows(of: "Component"))

        return try tables.rows(of: "File")
            .compactMap { row -> MsiFile? in
                guard let key = row.string("File"),
                      let fileName = row.string("FileName"),
                      let component = row.string("Component_"),
                      let sequence = row.integer("Sequence") else {
                    return nil
                }

                let directoryKey = componentDirectories[component] ?? ""
                return MsiFile(
                    key: key,
                    name: longName(fileName),
                    directory: directories[directoryKey] ?? nil,
                    cabinet: cabinets.first { sequence <= $0.lastSequence }?.name,
                    sequence: sequence,
                    size: row.integer("FileSize") ?? 0
                )
            }
            .sorted { $0.sequence < $1.sequence }
    }

    private static func componentDirectoryMap(_ rows: [MsiRow]) -> [String: String] {
        let pairs = rows.compactMap { row -> (String, String)? in
            guard let component = row.string("Component"), let directory = row.string("Directory_") else {
                return nil
            }

            return (component, directory)
        }
        return Dictionary(pairs, uniquingKeysWith: { first, _ in first })
    }

    private static func installRelativeDirectories(_ rows: [MsiRow]) throws -> [String: String?] {
        let byKey = Dictionary(
            rows.compactMap { row in row.string("Directory").map { ($0, row) } },
            uniquingKeysWith: { first, _ in first }
        )
        guard byKey[installDirectoryKey] != nil else {
            throw MsiDatabaseError.missingInstallDirectory
        }

        return byKey.mapValues { row in
            installRelativePath(of: row.string("Directory") ?? "", directories: byKey)
        }
    }

    private static func installRelativePath(of key: String, directories: [String: MsiRow]) -> String? {
        var components: [String] = []
        var current = key

        for _ in 0..<maxDirectoryDepth {
            if current == installDirectoryKey {
                return components.reversed().joined(separator: "/")
            }

            guard let row = directories[current],
                  let parent = row.string("Directory_Parent"),
                  parent != current else {
                return nil
            }

            let name = targetDirectoryName(row.string("DefaultDir") ?? ".")
            if name != "." {
                components.append(name)
            }
            current = parent
        }
        return nil
    }

    private static func targetDirectoryName(_ defaultDir: String) -> String {
        let target = defaultDir.split(separator: ":", maxSplits: 1, omittingEmptySubsequences: false).first
        return longName(target.map(String.init) ?? defaultDir)
    }

    private static func longName(_ value: String) -> String {
        value.split(separator: "|", omittingEmptySubsequences: false).last.map(String.init) ?? value
    }
}
