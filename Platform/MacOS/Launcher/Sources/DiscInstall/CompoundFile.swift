import Foundation

enum CompoundFileError: LocalizedError {
    case notCompoundFile(String)
    case truncated(String)
    case brokenChain(String)

    var errorDescription: String? {
        switch self {
        case .notCompoundFile(let name): return "\(name) is not a Windows Installer database"
        case .truncated(let name): return "\(name) ends too early"
        case .brokenChain(let name): return "\(name) has a broken sector chain"
        }
    }
}

struct CompoundFile {
    struct Entry {
        let name: [UInt16]
        let startSector: UInt32
        let size: Int
    }

    private struct DirectoryRecord {
        let entry: Entry
        let type: UInt8
    }

    private static let signature: [UInt8] = [0xD0, 0xCF, 0x11, 0xE0, 0xA1, 0xB1, 0x1A, 0xE1]
    private static let headerSize = 512
    private static let entrySize = 128
    private static let streamType: UInt8 = 2
    private static let rootType: UInt8 = 5

    let entries: [Entry]
    private let reader: CompoundSectorReader
    private let fat: [UInt32]
    private let miniFat: [UInt32]
    private let miniStream: Data
    private let miniSectorSize: Int
    private let miniStreamCutoff: Int

    init(url: URL) throws {
        let name = url.lastPathComponent
        let data = try Data(contentsOf: url, options: .mappedIfSafe)
        guard data.count >= Self.headerSize, Array(data.prefix(Self.signature.count)) == Self.signature else {
            throw CompoundFileError.notCompoundFile(name)
        }

        let reader = CompoundSectorReader(data: data, name: name)
        let fat = try reader.loadFat()
        let records = Self.parseDirectory(try reader.readChain(from: data.littleEndianUInt32(at: 0x30), fat: fat))
        guard let root = records.first(where: { $0.type == Self.rootType }) else {
            throw CompoundFileError.notCompoundFile(name)
        }

        let rootStream = try reader.readChain(from: root.entry.startSector, fat: fat)
        self.reader = reader
        self.fat = fat
        self.miniFat = try reader.readChain(from: data.littleEndianUInt32(at: 0x3C), fat: fat).littleEndianUInt32Array()
        self.miniStream = Data(rootStream.prefix(root.entry.size))
        self.miniSectorSize = 1 << Int(data.littleEndianUInt16(at: 0x20))
        self.miniStreamCutoff = Int(data.littleEndianUInt32(at: 0x38))
        self.entries = records.filter { $0.type == Self.streamType }.map(\.entry)
    }

    func contents(of entry: Entry) throws -> Data {
        if entry.size < miniStreamCutoff {
            return try readMiniChain(from: entry.startSector, size: entry.size)
        }

        return Data(try reader.readChain(from: entry.startSector, fat: fat).prefix(entry.size))
    }

    private func readMiniChain(from start: UInt32, size: Int) throws -> Data {
        var result = Data()
        var sector = start
        var visited = 0

        while sector < CompoundSectorReader.maxRegularSector, result.count < size {
            let offset = Int(sector) * miniSectorSize
            guard Int(sector) < miniFat.count, visited <= miniFat.count, offset + miniSectorSize <= miniStream.count else {
                throw CompoundFileError.brokenChain(reader.name)
            }

            result.append(miniStream.subdata(in: offset..<(offset + miniSectorSize)))
            sector = miniFat[Int(sector)]
            visited += 1
        }

        return Data(result.prefix(size))
    }

    private static func parseDirectory(_ directory: Data) -> [DirectoryRecord] {
        stride(from: 0, through: directory.count - entrySize, by: entrySize).compactMap { offset in
            let type = directory[directory.startIndex + offset + 0x42]
            let nameBytes = Int(directory.littleEndianUInt16(at: offset + 0x40))
            guard type != 0, nameBytes >= 2, nameBytes <= 64 else { return nil }

            let name = (0..<(nameBytes / 2 - 1)).map { directory.littleEndianUInt16(at: offset + $0 * 2) }
            let entry = Entry(
                name: name,
                startSector: directory.littleEndianUInt32(at: offset + 0x74),
                size: Int(directory.littleEndianUInt32(at: offset + 0x78))
            )
            return DirectoryRecord(entry: entry, type: type)
        }
    }
}

struct CompoundSectorReader {
    static let maxRegularSector: UInt32 = 0xFFFF_FFFA

    private static let headerDifatCount = 109
    private static let headerDifatOffset = 0x4C

    let data: Data
    let name: String
    private let sectorSize: Int

    init(data: Data, name: String) {
        self.data = data
        self.name = name
        self.sectorSize = 1 << Int(data.littleEndianUInt16(at: 0x1E))
    }

    func loadFat() throws -> [UInt32] {
        let fatSectorCount = Int(data.littleEndianUInt32(at: 0x2C))
        var fat: [UInt32] = []

        for sector in try difatEntries().prefix(fatSectorCount) {
            fat.append(contentsOf: try self.sector(sector).littleEndianUInt32Array())
        }
        return fat
    }

    func readChain(from start: UInt32, fat: [UInt32]) throws -> Data {
        var result = Data()
        var current = start
        var visited = 0

        while current < Self.maxRegularSector {
            guard Int(current) < fat.count, visited <= fat.count else {
                throw CompoundFileError.brokenChain(name)
            }

            result.append(try sector(current))
            current = fat[Int(current)]
            visited += 1
        }
        return result
    }

    private func difatEntries() throws -> [UInt32] {
        var entries = (0..<Self.headerDifatCount).map { data.littleEndianUInt32(at: Self.headerDifatOffset + $0 * 4) }
        var next = data.littleEndianUInt32(at: 0x44)
        var remaining = Int(data.littleEndianUInt32(at: 0x48))

        while remaining > 0, next < Self.maxRegularSector {
            let words = try sector(next).littleEndianUInt32Array()
            entries.append(contentsOf: words.dropLast())
            next = words.last ?? Self.maxRegularSector
            remaining -= 1
        }
        return entries.filter { $0 < Self.maxRegularSector }
    }

    private func sector(_ index: UInt32) throws -> Data {
        let offset = (Int(index) + 1) * sectorSize
        guard offset < data.count else {
            throw CompoundFileError.truncated(name)
        }

        let end = min(offset + sectorSize, data.count)
        var sector = data.subdata(in: (data.startIndex + offset)..<(data.startIndex + end))
        sector.append(Data(count: sectorSize - sector.count))
        return sector
    }
}

extension Data {
    func littleEndianUInt16(at offset: Int) -> UInt16 {
        let base = startIndex + offset
        return UInt16(self[base]) | UInt16(self[base + 1]) << 8
    }

    func littleEndianUInt32(at offset: Int) -> UInt32 {
        let base = startIndex + offset
        return UInt32(self[base]) | UInt32(self[base + 1]) << 8 | UInt32(self[base + 2]) << 16 | UInt32(self[base + 3]) << 24
    }

    func littleEndianUInt32Array() -> [UInt32] {
        stride(from: 0, through: count - 4, by: 4).map { littleEndianUInt32(at: $0) }
    }
}
