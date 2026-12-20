import Foundation

enum MsiDatabaseError: LocalizedError {
    case missingStream(String)
    case missingTable(String)
    case missingInstallDirectory

    var errorDescription: String? {
        switch self {
        case .missingStream(let name): return "The installer database has no stream \(name)"
        case .missingTable(let name): return "The installer database has no table \(name)"
        case .missingInstallDirectory: return "The installer database does not define INSTALLDIR"
        }
    }
}

struct MsiStreams {
    private static let mimeAlphabet = Array("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._")
    private static let tablePrefix: UInt16 = 0x4840
    private static let singleCharacterBase: UInt16 = 0x4800
    private static let pairBase: UInt16 = 0x3800

    private let container: CompoundFile
    private let entriesByName: [String: CompoundFile.Entry]

    init(container: CompoundFile) {
        self.container = container
        self.entriesByName = Dictionary(
            container.entries.map { (Self.decodeName($0.name), $0) },
            uniquingKeysWith: { first, _ in first }
        )
    }

    func contains(_ name: String) -> Bool {
        entriesByName[name] != nil
    }

    func data(_ name: String) throws -> Data {
        guard let entry = entriesByName[name] else {
            throw MsiDatabaseError.missingStream(name)
        }

        return try container.contents(of: entry)
    }

    static func decodeName(_ units: [UInt16]) -> String {
        units.map(decodeUnit).joined()
    }

    private static func decodeUnit(_ unit: UInt16) -> String {
        if unit == tablePrefix {
            return "!"
        }

        if unit >= singleCharacterBase && unit < tablePrefix {
            return String(mimeAlphabet[Int(unit - singleCharacterBase)])
        }

        if unit >= pairBase && unit < singleCharacterBase {
            let value = Int(unit - pairBase)
            return String([mimeAlphabet[value & 0x3F], mimeAlphabet[(value >> 6) & 0x3F]])
        }

        return String(utf16CodeUnits: [unit], count: 1)
    }
}

struct MsiStringPool {
    private static let longReferenceFlag: UInt16 = 0x8000

    let referenceSize: Int
    private let strings: [Int: String]

    init(pool: Data, data: Data) {
        let words = stride(from: 0, through: pool.count - 2, by: 2).map { pool.littleEndianUInt16(at: $0) }
        let codepage = words.count > 1 ? UInt32(words[0]) | UInt32(words[1] & ~Self.longReferenceFlag) << 16 : 0
        self.referenceSize = words.count > 1 && words[1] & Self.longReferenceFlag != 0 ? 3 : 2
        self.strings = Self.parse(words: words, data: data, encoding: Self.encoding(forCodepage: codepage))
    }

    subscript(id: Int) -> String? {
        strings[id]
    }

    private static func encoding(forCodepage codepage: UInt32) -> String.Encoding {
        guard codepage != 0 else { return .windowsCP1252 }

        let cfEncoding = CFStringConvertWindowsCodepageToEncoding(codepage)
        guard cfEncoding != kCFStringEncodingInvalidId else { return .windowsCP1252 }
        return String.Encoding(rawValue: CFStringConvertEncodingToNSStringEncoding(cfEncoding))
    }

    private static func parse(words: [UInt16], data: Data, encoding: String.Encoding) -> [Int: String] {
        var result: [Int: String] = [:]
        var index = 1
        var id = 1
        var offset = 0
        let count = words.count / 2

        while index < count {
            var length = Int(words[index * 2])
            let references = words[index * 2 + 1]

            if length == 0 && references == 0 {
                index += 1
                id += 1
                continue
            }

            if length == 0 && index * 2 + 3 < words.count {
                length = (Int(words[index * 2 + 3]) << 16) + Int(words[index * 2 + 2])
                index += 2
            } else {
                index += 1
            }

            let start = min(offset, data.count)
            let end = min(start + length, data.count)
            result[id] = String(data: data.subdata(in: start..<end), encoding: encoding) ?? ""
            offset = end
            id += 1
        }
        return result
    }
}

struct MsiRow {
    private var strings: [String: String] = [:]
    private var integers: [String: Int] = [:]

    func string(_ column: String) -> String? {
        strings[column]
    }

    func integer(_ column: String) -> Int? {
        integers[column]
    }

    mutating func setString(_ value: String?, for column: String) {
        strings[column] = value
    }

    mutating func setInteger(_ value: Int?, for column: String) {
        integers[column] = value
    }
}

struct MsiTables {
    private struct Column {
        let name: String
        let type: Int
    }

    private static let validFlag = 0x0100
    private static let stringFlag = 0x0800
    private static let nullableFlag = 0x1000
    private static let shortIntegerBias = 0x8000
    private static let longIntegerBias = 0x8000_0000

    private let streams: MsiStreams
    private let strings: MsiStringPool
    private let schema: [String: [Column]]

    init(streams: MsiStreams, strings: MsiStringPool) throws {
        self.streams = streams
        self.strings = strings
        self.schema = try Self.loadSchema(streams: streams, strings: strings)
    }

    func rows(of table: String) throws -> [MsiRow] {
        guard let columns = schema[table] else {
            throw MsiDatabaseError.missingTable(table)
        }

        let streamName = "!" + table
        guard streams.contains(streamName) else { return [] }

        let widths = columns.map { Self.width(of: $0.type, referenceSize: strings.referenceSize) }
        let blob = ColumnwiseBlob(data: try streams.data(streamName), widths: widths)
        return (0..<blob.rowCount).map { row in
            var values = MsiRow()
            for (index, column) in columns.enumerated() {
                store(blob.value(row: row, column: index), width: widths[index], of: column, in: &values)
            }
            return values
        }
    }

    private func store(_ raw: Int, width: Int, of column: Column, in row: inout MsiRow) {
        if Self.isBinary(column.type) {
            return
        }

        if column.type & Self.stringFlag != 0 {
            row.setString(raw == 0 ? nil : strings[raw], for: column.name)
            return
        }

        let bias = width == 2 ? Self.shortIntegerBias : Self.longIntegerBias
        row.setInteger(raw == 0 ? nil : raw - bias, for: column.name)
    }

    private static func loadSchema(streams: MsiStreams, strings: MsiStringPool) throws -> [String: [Column]] {
        let reference = strings.referenceSize
        let blob = ColumnwiseBlob(data: try streams.data("!_Columns"), widths: [reference, 2, reference, 2])
        var numbered: [String: [(Int, Column)]] = [:]

        for row in 0..<blob.rowCount {
            let table = strings[blob.value(row: row, column: 0)] ?? ""
            let number = blob.value(row: row, column: 1) - shortIntegerBias
            let name = strings[blob.value(row: row, column: 2)] ?? ""
            let type = blob.value(row: row, column: 3) - shortIntegerBias
            numbered[table, default: []].append((number, Column(name: name, type: type)))
        }

        return numbered.mapValues { columns in columns.sorted { $0.0 < $1.0 }.map(\.1) }
    }

    private static func isBinary(_ type: Int) -> Bool {
        type & ~nullableFlag == stringFlag | validFlag
    }

    private static func width(of type: Int, referenceSize: Int) -> Int {
        if isBinary(type) {
            return 2
        }

        if type & stringFlag != 0 {
            return referenceSize
        }

        return type & 0xFF <= 2 ? 2 : 4
    }
}

private struct ColumnwiseBlob {
    let rowCount: Int
    private let data: Data
    private let widths: [Int]
    private let offsets: [Int]

    init(data: Data, widths: [Int]) {
        let rowSize = max(widths.reduce(0, +), 1)
        let rowCount = data.count / rowSize
        self.rowCount = rowCount
        self.data = data
        self.widths = widths
        self.offsets = widths.indices.map { column in widths.prefix(column).reduce(0, +) * rowCount }
    }

    func value(row: Int, column: Int) -> Int {
        let width = widths[column]
        let start = offsets[column] + row * width
        return (0..<width).reduce(0) { value, byte in
            value | Int(data[data.startIndex + start + byte]) << (8 * byte)
        }
    }
}
