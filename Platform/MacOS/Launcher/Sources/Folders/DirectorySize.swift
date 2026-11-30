import Foundation

enum DirectorySize {
    static func bytes(of url: URL) -> Int64 {
        var total = fileSize(of: url)
        guard let enumerator = FileManager.default.enumerator(at: url, includingPropertiesForKeys: [.fileSizeKey]) else {
            return total
        }

        for case let child as URL in enumerator {
            total += fileSize(of: child)
        }
        return total
    }

    private static func fileSize(of url: URL) -> Int64 {
        Int64((try? url.resourceValues(forKeys: [.fileSizeKey]))?.fileSize ?? 0)
    }
}
