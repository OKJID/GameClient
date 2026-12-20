import Foundation

enum DiscSlotState: Equatable {
    case empty
    case checking(URL)
    case ready(DiscIdentity)
    case rejected(URL, String)
}

final class DiscSelection: ObservableObject {
    @Published private(set) var states: [DiscSlot: DiscSlotState] = Dictionary(
        uniqueKeysWithValues: DiscSlot.allCases.map { ($0, .empty) }
    )
    @Published private(set) var isScanning = false

    private let probeQueue = DispatchQueue(label: "DiscSelection.probe")

    var missingSlots: [DiscSlot] {
        DiscSlot.allCases.filter { identity(for: $0) == nil }
    }

    var isComplete: Bool {
        missingSlots.isEmpty && !isScanning
    }

    var productSources: [[URL]] {
        DiscGame.allCases.map { game in
            DiscSlot.allCases.filter { $0.game == game }.compactMap { identity(for: $0)?.source }
        }
    }

    func state(of slot: DiscSlot) -> DiscSlotState {
        states[slot] ?? .empty
    }

    func choose(_ url: URL, for slot: DiscSlot) {
        let source = DiscProbe.source(for: url)
        states[slot] = .checking(source)

        probeQueue.async {
            let outcome = Result { try DiscProbe.identify(source) }
            DispatchQueue.main.async {
                self.apply(outcome, to: slot, source: source)
            }
        }
    }

    func chooseAll(_ urls: [URL]) {
        isScanning = true

        probeQueue.async {
            let identities = DiscScanner.candidates(in: urls).compactMap { try? DiscProbe.identify($0) }
            DispatchQueue.main.async {
                self.assign(identities)
                self.isScanning = false
            }
        }
    }

    private func identity(for slot: DiscSlot) -> DiscIdentity? {
        guard case .ready(let identity) = state(of: slot) else { return nil }
        return identity
    }

    private func apply(_ outcome: Result<DiscIdentity?, Error>, to slot: DiscSlot, source: URL) {
        guard state(of: slot) == .checking(source) else { return }

        switch outcome {
        case .failure(let error):
            states[slot] = .rejected(source, error.localizedDescription)
        case .success(.none):
            states[slot] = .rejected(source, L10n.disc.unrecognized)
        case .success(.some(let identity)) where identity.slot != slot:
            states[slot] = .rejected(source, String(format: L10n.disc.wrongSlot, identity.slot.title))
        case .success(.some(let identity)) where !identity.missingCabinets.isEmpty:
            states[slot] = .rejected(source, String(format: L10n.disc.missingCabinets, identity.missingCabinets.joined(separator: ", ")))
        case .success(.some(let identity)):
            states[slot] = .ready(identity)
        }
        crossCheck()
    }

    private func assign(_ identities: [DiscIdentity]) {
        for identity in identities where identity.missingCabinets.isEmpty && self.identity(for: identity.slot) == nil {
            states[identity.slot] = .ready(identity)
        }
        crossCheck()
    }

    private func crossCheck() {
        for game in DiscGame.allCases {
            guard let first = identity(for: .slot(for: game, firstDisc: true)),
                  let second = identity(for: .slot(for: game, firstDisc: false)) else {
                continue
            }

            let missing = first.otherDiscCabinets.filter { !second.fileNames.contains($0.lowercased()) }
            guard !missing.isEmpty else { continue }

            states[second.slot] = .rejected(second.source, String(format: L10n.disc.missingCabinets, missing.joined(separator: ", ")))
        }
    }
}
