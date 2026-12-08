import Foundation

enum ApiCache {
    struct DiskAccessError: Error {}

    private static let bundleSubdirectory = "api"
    private static let etagExtension = "etag"

    static let folderURL: URL = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
        .appendingPathComponent("GeneralsOnlineLauncher", isDirectory: true)

    static func load<Value>(_ name: String, decode: (Data) -> Value?) throws -> Value? {
        if let cached = read(name).flatMap(decode) {
            return cached
        }

        try restoreFromBundle(name)
        return read(name).flatMap(decode)
    }

    static func write(_ data: Data, as name: String, etag: String? = nil) throws {
        removeEtag(of: name)

        do {
            try FileManager.default.createDirectory(at: folderURL, withIntermediateDirectories: true)
            try data.write(to: folderURL.appendingPathComponent(name), options: .atomic)
        } catch {
            throw DiskAccessError()
        }

        guard let etag else { return }
        try? Data(etag.utf8).write(to: etagURL(of: name), options: .atomic)
    }

    static func etag(of name: String) -> String? {
        guard FileManager.default.fileExists(atPath: folderURL.appendingPathComponent(name).path),
              let data = try? Data(contentsOf: etagURL(of: name)) else {
            return nil
        }

        return String(data: data, encoding: .utf8)
    }

    private static func read(_ name: String) -> Data? {
        try? Data(contentsOf: folderURL.appendingPathComponent(name))
    }

    private static func etagURL(of name: String) -> URL {
        folderURL.appendingPathComponent(name).appendingPathExtension(etagExtension)
    }

    private static func removeEtag(of name: String) {
        try? FileManager.default.removeItem(at: etagURL(of: name))
    }

    private static func restoreFromBundle(_ name: String) throws {
        guard let bundled = Bundle.main.url(forResource: name, withExtension: nil, subdirectory: bundleSubdirectory),
              let data = try? Data(contentsOf: bundled) else {
            return
        }

        try write(data, as: name)
    }
}
