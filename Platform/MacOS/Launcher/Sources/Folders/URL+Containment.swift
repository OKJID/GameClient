import Foundation

extension URL {
    func isInside(_ directory: URL) -> Bool {
        let path = standardizedFileURL.path
        let directoryPath = directory.standardizedFileURL.path
        return path == directoryPath || path.hasPrefix(directoryPath + "/")
    }

    func rebased(from source: URL, to target: URL) -> URL {
        let suffix = standardizedFileURL.path.dropFirst(source.standardizedFileURL.path.count)
        return URL(fileURLWithPath: target.standardizedFileURL.path + suffix)
    }
}
