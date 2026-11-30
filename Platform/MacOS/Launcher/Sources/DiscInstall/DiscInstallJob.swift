import Foundation

enum DiscInstallError: LocalizedError {
    case noInstallerDatabase
    case unknownProduct(String)
    case missingCabinet(MsiCabinet)
    case ambiguousCabinet(MsiCabinet)
    case fileOutsideCabinets(String)
    case extractionFailed(String, String)
    case missingExtractedFile(String, String)
    case destinationNotEmpty(URL)

    var errorDescription: String? {
        switch self {
        case .noInstallerDatabase:
            return "No Windows Installer database (.msi) was found on the selected discs"
        case .unknownProduct(let name):
            return "\(name) installs neither Generals nor Zero Hour"
        case .missingCabinet(let cabinet):
            return "\(cabinet.name) from \(cabinet.diskPrompt) (\(cabinet.volumeLabel)) is not among the selected discs"
        case .ambiguousCabinet(let cabinet):
            return "Several selected discs hold \(cabinet.name); keep only \(cabinet.diskPrompt) (\(cabinet.volumeLabel))"
        case .fileOutsideCabinets(let name):
            return "\(name) is not stored in any cabinet on the discs"
        case .extractionFailed(let cabinet, let message):
            return "Extracting \(cabinet) failed: \(message)"
        case .missingExtractedFile(let key, let cabinet):
            return "\(cabinet) does not contain \(key)"
        case .destinationNotEmpty(let url):
            return "\(url.path) already exists and is not empty"
        }
    }
}

final class DiscInstallJob {
    private struct InstallerSource {
        let database: MsiDatabase
        let name: String
        let root: URL
    }

    private struct CabinetStep {
        let cabinet: MsiCabinet
        let url: URL
        let files: [MsiFile]
        let bytes: Int64
    }

    private struct ProductPlan {
        let destination: URL
        let steps: [CabinetStep]
    }

    private static let products = [
        (archive: "INIZH.big", directory: "Command and Conquer Generals Zero Hour"),
        (archive: "INI.big", directory: "Command and Conquer Generals")
    ]
    private static let stagingSuffix = ".installing"
    private static let errorLogName = ".tar-errors.log"
    private static let tar = URL(fileURLWithPath: "/usr/bin/tar")
    private static let pollInterval: TimeInterval = 0.3

    private let products: [[URL]]
    private let root: URL
    private let onProgress: (Double) -> Void
    private let fm = FileManager.default

    init(products: [[URL]], root: URL, onProgress: @escaping (Double) -> Void) {
        self.products = products
        self.root = root
        self.onProgress = onProgress
    }

    func run() throws -> [URL] {
        var discs: [MountedDisc] = []
        defer { discs.forEach(DiscImageMounter.unmount) }

        var plans: [ProductPlan] = []
        for sources in products {
            var roots: [URL] = []
            for source in sources {
                let disc = try DiscImageMounter.mount(source)
                discs.append(disc)
                roots.append(disc.root)
            }

            let plan = try productPlan(roots: roots)
            if !plans.contains(where: { $0.destination == plan.destination }) {
                plans.append(plan)
            }
        }
        try plans.forEach { try prepareDestination($0.destination) }

        let totalBytes = max(plans.flatMap(\.steps).reduce(Int64(0)) { $0 + $1.bytes }, 1)
        var finishedBytes: Int64 = 0
        var installed: [URL] = []

        do {
            for plan in plans {
                try install(plan, totalBytes: totalBytes, finishedBytes: &finishedBytes)
                installed.append(plan.destination)
            }
        } catch {
            installed.forEach { try? fm.removeItem(at: $0) }
            throw error
        }
        return installed
    }

    private func productPlan(roots: [URL]) throws -> ProductPlan {
        let installers = roots.flatMap { root in
            topLevelFiles(of: root)
                .filter { $0.pathExtension.lowercased() == "msi" }
                .compactMap { url in (try? MsiDatabase(url: url)).map { InstallerSource(database: $0, name: url.lastPathComponent, root: root) } }
                .filter { !$0.database.cabinets.isEmpty }
        }
        guard let installer = installers.first else {
            throw DiscInstallError.noInstallerDatabase
        }

        return try productPlan(installer, roots: roots)
    }

    private func productPlan(_ installer: InstallerSource, roots: [URL]) throws -> ProductPlan {
        let database = installer.database
        let names = Set(database.files.map { $0.name.lowercased() })
        guard let product = Self.products.first(where: { names.contains($0.archive.lowercased()) }) else {
            throw DiscInstallError.unknownProduct(installer.name)
        }

        if let stray = database.files.first(where: { $0.relativePath != nil && $0.cabinet == nil }) {
            throw DiscInstallError.fileOutsideCabinets(stray.name)
        }

        let steps = try database.cabinets.map { cabinet in
            let cabinetFiles = database.files(in: cabinet)
            return CabinetStep(
                cabinet: cabinet,
                url: try locate(cabinet, installerRoot: installer.root, roots: roots),
                files: cabinetFiles,
                bytes: cabinetFiles.reduce(Int64(0)) { $0 + Int64($1.size) }
            )
        }
        return ProductPlan(destination: root.appendingPathComponent(product.directory, isDirectory: true), steps: steps)
    }

    private func locate(_ cabinet: MsiCabinet, installerRoot: URL, roots: [URL]) throws -> URL {
        let candidates = roots.compactMap { root in
            topLevelFiles(of: root).first { $0.lastPathComponent.caseInsensitiveCompare(cabinet.name) == .orderedSame }
        }
        guard !candidates.isEmpty else {
            throw DiscInstallError.missingCabinet(cabinet)
        }

        if candidates.count == 1 {
            return candidates[0]
        }

        let labelled = candidates.filter { isVolume($0.deletingLastPathComponent(), labelled: cabinet.volumeLabel) }
        if labelled.count == 1 {
            return labelled[0]
        }

        if let besideInstaller = candidates.first(where: { $0.deletingLastPathComponent().standardizedFileURL == installerRoot.standardizedFileURL }) {
            return besideInstaller
        }
        throw DiscInstallError.ambiguousCabinet(cabinet)
    }

    private func isVolume(_ root: URL, labelled label: String) -> Bool {
        !label.isEmpty && root.lastPathComponent.caseInsensitiveCompare(label) == .orderedSame
    }

    private func prepareDestination(_ destination: URL) throws {
        guard fm.fileExists(atPath: destination.path) else {
            try fm.createDirectory(at: root, withIntermediateDirectories: true)
            return
        }

        let visibleEntries = try fm.contentsOfDirectory(at: destination, includingPropertiesForKeys: nil, options: .skipsHiddenFiles)
        guard visibleEntries.isEmpty else {
            throw DiscInstallError.destinationNotEmpty(destination)
        }

        try fm.removeItem(at: destination)
    }

    private func install(_ plan: ProductPlan, totalBytes: Int64, finishedBytes: inout Int64) throws {
        let staging = root.appendingPathComponent("." + plan.destination.lastPathComponent + Self.stagingSuffix, isDirectory: true)
        try? fm.removeItem(at: staging)
        try fm.createDirectory(at: staging, withIntermediateDirectories: true)

        do {
            for (index, step) in plan.steps.enumerated() {
                try installCabinet(step, index: index, into: staging, totalBytes: totalBytes, finishedBytes: finishedBytes)
                finishedBytes += step.bytes
                onProgress(Double(finishedBytes) / Double(totalBytes))
            }
            try fm.moveItem(at: staging, to: plan.destination)
        } catch {
            try? fm.removeItem(at: staging)
            throw error
        }
    }

    private func installCabinet(_ step: CabinetStep, index: Int, into staging: URL, totalBytes: Int64, finishedBytes: Int64) throws {
        let workspace = staging.appendingPathComponent(".cab-\(index)", isDirectory: true)
        try fm.createDirectory(at: workspace, withIntermediateDirectories: true)

        try extract(step.url, into: workspace) { extractedBytes in
            self.onProgress(Double(finishedBytes + min(extractedBytes, step.bytes)) / Double(totalBytes))
        }
        try place(step.files, from: workspace, cabinet: step.cabinet.name, into: staging)
        try fm.removeItem(at: workspace)
    }

    private func extract(_ cabinet: URL, into workspace: URL, onBytes: (Int64) -> Void) throws {
        let errorLog = workspace.deletingLastPathComponent().appendingPathComponent(Self.errorLogName)
        fm.createFile(atPath: errorLog.path, contents: nil)
        defer { try? fm.removeItem(at: errorLog) }

        let process = Process()
        process.executableURL = Self.tar
        process.arguments = ["-xf", cabinet.path, "-C", workspace.path]
        process.standardOutput = FileHandle.nullDevice
        process.standardError = try FileHandle(forWritingTo: errorLog)

        try process.run()
        while process.isRunning {
            Thread.sleep(forTimeInterval: Self.pollInterval)
            onBytes(directorySize(workspace))
        }

        guard process.terminationStatus == 0 else {
            let message = (try? String(contentsOf: errorLog, encoding: .utf8)) ?? ""
            throw DiscInstallError.extractionFailed(cabinet.lastPathComponent, message.trimmingCharacters(in: .whitespacesAndNewlines))
        }
    }

    private func place(_ files: [MsiFile], from workspace: URL, cabinet: String, into staging: URL) throws {
        for file in files {
            guard let relativePath = file.relativePath else { continue }

            let extracted = workspace.appendingPathComponent(file.key)
            guard fm.fileExists(atPath: extracted.path) else {
                throw DiscInstallError.missingExtractedFile(file.key, cabinet)
            }

            let target = staging.appendingPathComponent(relativePath)
            try fm.createDirectory(at: target.deletingLastPathComponent(), withIntermediateDirectories: true)
            try fm.moveItem(at: extracted, to: target)
        }
    }

    private func topLevelFiles(of root: URL) -> [URL] {
        (try? fm.contentsOfDirectory(at: root, includingPropertiesForKeys: nil, options: .skipsHiddenFiles)) ?? []
    }

    private func directorySize(_ directory: URL) -> Int64 {
        guard let enumerator = fm.enumerator(at: directory, includingPropertiesForKeys: [.fileSizeKey]) else {
            return 0
        }

        var total: Int64 = 0
        for case let url as URL in enumerator {
            total += Int64((try? url.resourceValues(forKeys: [.fileSizeKey]))?.fileSize ?? 0)
        }
        return total
    }
}
