import Foundation

enum FolderActivity: Equatable {
    case idle
    case moving(FolderAnchor, progress: Double)
    case clearing(FolderAnchor)
    case problem(String)

    var isRunning: Bool {
        switch self {
        case .moving, .clearing: return true
        case .idle, .problem: return false
        }
    }
}

final class FolderManager: ObservableObject {
    @Published private(set) var activity: FolderActivity = .idle
    @Published private(set) var sizes: [FolderAnchor: Int64] = [:]

    private let store = FolderLocations.shared

    var isBusy: Bool {
        activity.isRunning
    }

    func location(of anchor: FolderAnchor) -> URL {
        store.location(of: anchor)
    }

    func contentRoots(of anchor: FolderAnchor) -> [URL] {
        anchor.contentRoots(at: location(of: anchor))
    }

    func measureSizes() {
        let roots = FolderAnchor.allCases.map { ($0, contentRoots(of: $0)) }
        DispatchQueue.global(qos: .utility).async {
            let measured = roots.map { anchor, urls in
                (anchor, urls.reduce(Int64(0)) { $0 + DirectorySize.bytes(of: $1) })
            }
            DispatchQueue.main.async {
                self.sizes = Dictionary(uniqueKeysWithValues: measured)
            }
        }
    }

    func move(_ anchor: FolderAnchor, into parent: URL, onMoved: @escaping (FolderRelocationResult) -> Void) {
        guard !isBusy else { return }

        activity = .moving(anchor, progress: 0)
        let relocation = FolderRelocation(anchor: anchor, parent: parent, store: store) { [weak self] fraction in
            DispatchQueue.main.async { self?.publishProgress(fraction, for: anchor) }
        }

        DispatchQueue.global(qos: .userInitiated).async {
            let result = Result { try relocation.run() }
            DispatchQueue.main.async {
                self.finishMove(result, onMoved: onMoved)
            }
        }
    }

    func clear(_ scope: FolderClearScope, of anchor: FolderAnchor, onCleared: @escaping () -> Void) {
        guard !isBusy else { return }

        activity = .clearing(anchor)
        let location = location(of: anchor)

        DispatchQueue.global(qos: .userInitiated).async {
            let result = Result { try FolderCleaner.clear(scope, of: anchor, at: location) }
            DispatchQueue.main.async {
                self.finish(result.map { [] })
                onCleared()
            }
        }
    }

    func report(_ problem: String) {
        guard !isBusy else { return }
        activity = .problem(problem)
    }

    func dismissProblem() {
        guard case .problem = activity else { return }
        activity = .idle
    }

    private func publishProgress(_ fraction: Double, for anchor: FolderAnchor) {
        guard case .moving(let moving, _) = activity, moving == anchor else { return }
        activity = .moving(anchor, progress: fraction)
    }

    private func finishMove(_ result: Result<FolderRelocationResult?, Error>, onMoved: (FolderRelocationResult) -> Void) {
        guard case .success(let relocation?) = result else {
            finish(result.map { _ in [] })
            return
        }

        finish(.success(relocation.leftovers))
        onMoved(relocation)
    }

    private func finish(_ result: Result<[URL], Error>) {
        switch result {
        case .success(let leftovers) where leftovers.isEmpty:
            activity = .idle
        case .success(let leftovers):
            activity = .problem(String(format: L10n.folders.leftovers, leftovers.map(\.path).joined(separator: ", ")))
        case .failure(let error):
            activity = .problem(error.localizedDescription)
        }
        measureSizes()
    }
}
