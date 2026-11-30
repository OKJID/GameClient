import Foundation

enum DiscInstallState: Equatable {
    case idle
    case installing(progress: Double)
    case completed
    case failed(String)

    var isRunning: Bool {
        guard case .installing = self else { return false }
        return true
    }

    var progress: Double {
        guard case .installing(let progress) = self else { return 0 }
        return progress
    }

    var progressText: String {
        guard isRunning else { return "" }
        return String(format: L10n.local.discInstalling, progress * 100)
    }
}

final class DiscInstaller: ObservableObject {
    static let destinationDirName = "Generals Online from CD"

    static var destinationRoot: URL {
        FileManager.default.homeDirectoryForCurrentUser
            .appendingPathComponent(destinationDirName, isDirectory: true)
    }

    @Published private(set) var state: DiscInstallState = .idle

    func install(_ products: [[URL]], into root: URL, onCompleted: @escaping (URL) -> Void) {
        guard !state.isRunning, !products.isEmpty else { return }

        state = .installing(progress: 0)

        DispatchQueue.global(qos: .userInitiated).async {
            let job = DiscInstallJob(products: products, root: root) { [weak self] fraction in
                self?.publishProgress(fraction)
            }
            let result = Result { try job.run() }
            DispatchQueue.main.async {
                self.finish(result, root: root, onCompleted: onCompleted)
            }
        }
    }

    func reset() {
        guard !state.isRunning else { return }
        state = .idle
    }

    private func finish(_ result: Result<[URL], Error>, root: URL, onCompleted: (URL) -> Void) {
        switch result {
        case .success:
            state = .completed
            onCompleted(root)
        case .failure(let error):
            state = .failed(error.localizedDescription)
        }
    }

    private func publishProgress(_ fraction: Double) {
        DispatchQueue.main.async {
            guard self.state.isRunning else { return }
            self.state = .installing(progress: fraction)
        }
    }
}
