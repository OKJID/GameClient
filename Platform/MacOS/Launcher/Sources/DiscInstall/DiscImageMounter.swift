import Foundation

enum DiscImageError: LocalizedError {
    case commandFailed(String, String)
    case noMountPoint(String)

    var errorDescription: String? {
        switch self {
        case .commandFailed(let verb, let message): return "hdiutil \(verb) failed: \(message)"
        case .noMountPoint(let name): return "\(name) has no file system macOS can mount"
        }
    }
}

struct MountedDisc {
    let root: URL
    let ownsMount: Bool
}

enum DiscImageMounter {
    private static let hdiutil = URL(fileURLWithPath: "/usr/bin/hdiutil")
    private static let warningPrefix = "hdiutil: WARNING:"

    static func mount(_ source: URL) throws -> MountedDisc {
        if isDirectory(source) {
            return MountedDisc(root: source, ownsMount: false)
        }

        if let existing = try existingMountPoint(of: source) {
            return MountedDisc(root: existing, ownsMount: false)
        }

        let output = try run(["attach", "-readonly", "-nobrowse", "-noautoopen", "-noverify", "-plist", source.path])
        guard let mountPoint = mountPoints(inPlist: output).first else {
            throw DiscImageError.noMountPoint(source.lastPathComponent)
        }

        return MountedDisc(root: URL(fileURLWithPath: mountPoint, isDirectory: true), ownsMount: true)
    }

    static func unmount(_ disc: MountedDisc) {
        guard disc.ownsMount else { return }
        _ = try? run(["detach", disc.root.path])
    }

    private static func isDirectory(_ url: URL) -> Bool {
        (try? url.resourceValues(forKeys: [.isDirectoryKey]))?.isDirectory == true
    }

    private static func existingMountPoint(of image: URL) throws -> URL? {
        let output = try run(["info", "-plist"])
        guard let plist = try? PropertyListSerialization.propertyList(from: output, format: nil) as? [String: Any],
              let images = plist["images"] as? [[String: Any]] else {
            return nil
        }

        let imagePath = image.resolvingSymlinksInPath().path
        let attached = images.first { entry in
            guard let path = entry["image-path"] as? String else { return false }
            return URL(fileURLWithPath: path).resolvingSymlinksInPath().path == imagePath
        }
        guard let mountPoint = attached.flatMap({ mountPoints(in: $0).first }) else {
            return nil
        }

        return URL(fileURLWithPath: mountPoint, isDirectory: true)
    }

    private static func mountPoints(inPlist data: Data) -> [String] {
        guard let plist = try? PropertyListSerialization.propertyList(from: data, format: nil) as? [String: Any] else {
            return []
        }

        return mountPoints(in: plist)
    }

    private static func mountPoints(in dictionary: [String: Any]) -> [String] {
        let entities = dictionary["system-entities"] as? [[String: Any]] ?? []
        return entities.compactMap { $0["mount-point"] as? String }
    }

    private static func run(_ arguments: [String]) throws -> Data {
        let process = Process()
        let output = Pipe()
        let errors = Pipe()
        process.executableURL = hdiutil
        process.arguments = arguments
        process.standardOutput = output
        process.standardError = errors

        try process.run()
        let data = output.fileHandleForReading.readDataToEndOfFile()
        let message = String(decoding: errors.fileHandleForReading.readDataToEndOfFile(), as: UTF8.self)
        process.waitUntilExit()

        guard process.terminationStatus == 0 else {
            throw DiscImageError.commandFailed(arguments.first ?? "", withoutWarnings(message))
        }
        return data
    }

    private static func withoutWarnings(_ message: String) -> String {
        message
            .split(separator: "\n")
            .filter { !$0.hasPrefix(warningPrefix) }
            .joined(separator: "\n")
            .trimmingCharacters(in: .whitespacesAndNewlines)
    }
}
