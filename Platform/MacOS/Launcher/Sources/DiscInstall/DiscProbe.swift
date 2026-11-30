import Foundation
import UniformTypeIdentifiers

struct DiscIdentity: Equatable {
    let slot: DiscSlot
    let source: URL
    let fileNames: Set<String>
    let missingCabinets: [String]
    let otherDiscCabinets: [String]
}

enum DiscProbe {
    static func source(for url: URL) -> URL {
        if isDirectory(url) || isDiskImage(url) {
            return url
        }

        return url.deletingLastPathComponent()
    }

    static func identify(_ source: URL) throws -> DiscIdentity? {
        let disc = try DiscImageMounter.mount(source)
        defer { DiscImageMounter.unmount(disc) }

        return identify(root: disc.root, source: source)
    }

    static func isDiskImage(_ url: URL) -> Bool {
        guard let type = (try? url.resourceValues(forKeys: [.contentTypeKey]))?.contentType else {
            return false
        }

        return type.conforms(to: .diskImage)
    }

    static func isDirectory(_ url: URL) -> Bool {
        let values = try? url.resourceValues(forKeys: [.isDirectoryKey, .isPackageKey])
        return values?.isDirectory == true && values?.isPackage != true
    }

    static func isDiscRoot(_ url: URL) -> Bool {
        topLevelFiles(of: url).contains { ["msi", "cab"].contains($0.pathExtension.lowercased()) }
    }

    static func topLevelFiles(of root: URL) -> [URL] {
        let options: FileManager.DirectoryEnumerationOptions = .skipsHiddenFiles
        return (try? FileManager.default.contentsOfDirectory(at: root, includingPropertiesForKeys: nil, options: options)) ?? []
    }

    private static func identify(root: URL, source: URL) -> DiscIdentity? {
        let files = topLevelFiles(of: root)
        let names = Set(files.map { $0.lastPathComponent.lowercased() })

        if let installer = firstDiscInstaller(among: files) {
            return DiscIdentity(
                slot: .slot(for: installer.game, firstDisc: true),
                source: source,
                fileNames: names,
                missingCabinets: installer.ownCabinets.filter { !names.contains($0.lowercased()) },
                otherDiscCabinets: installer.otherCabinets
            )
        }

        guard let game = DiscGame.allCases.first(where: { names.contains($0.secondDiscCabinet.lowercased()) }) else {
            return nil
        }

        return DiscIdentity(
            slot: .slot(for: game, firstDisc: false),
            source: source,
            fileNames: names,
            missingCabinets: [],
            otherDiscCabinets: []
        )
    }

    private static func firstDiscInstaller(among files: [URL]) -> (game: DiscGame, ownCabinets: [String], otherCabinets: [String])? {
        for url in files where url.pathExtension.lowercased() == "msi" {
            guard let database = try? MsiDatabase(url: url), let firstCabinet = database.cabinets.first else { continue }

            let installed = Set(database.files.map { $0.name.lowercased() })
            guard let game = DiscGame.detectionOrder.first(where: { installed.contains($0.mainArchive.lowercased()) }) else {
                continue
            }

            let own = database.cabinets.filter { $0.discKey == firstCabinet.discKey }.map(\.name)
            let other = database.cabinets.filter { $0.discKey != firstCabinet.discKey }.map(\.name)
            return (game, own, other)
        }
        return nil
    }
}

enum DiscScanner {
    private static let maxDepth = 4

    static func candidates(in urls: [URL]) -> [URL] {
        var result: [URL] = []
        for url in urls {
            collect(url, depth: 0, into: &result)
        }
        return result
    }

    private static func collect(_ url: URL, depth: Int, into result: inout [URL]) {
        if DiscProbe.isDiskImage(url) || (DiscProbe.isDirectory(url) && DiscProbe.isDiscRoot(url)) {
            append(url, to: &result)
            return
        }

        guard DiscProbe.isDirectory(url) else {
            appendParentDisc(of: url, depth: depth, to: &result)
            return
        }

        guard depth < maxDepth else { return }

        for child in DiscProbe.topLevelFiles(of: url) {
            collect(child, depth: depth + 1, into: &result)
        }
    }

    private static func appendParentDisc(of file: URL, depth: Int, to result: inout [URL]) {
        guard depth == 0 else { return }

        let parent = file.deletingLastPathComponent()
        guard DiscProbe.isDiscRoot(parent) else { return }
        append(parent, to: &result)
    }

    private static func append(_ url: URL, to result: inout [URL]) {
        let standardized = url.standardizedFileURL
        guard !result.contains(where: { $0.standardizedFileURL == standardized }) else { return }
        result.append(url)
    }
}
