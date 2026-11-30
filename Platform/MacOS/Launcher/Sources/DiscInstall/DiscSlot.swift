import Foundation

enum DiscGame: CaseIterable {
    case generals
    case zeroHour

    static let detectionOrder: [DiscGame] = [.zeroHour, .generals]

    var mainArchive: String {
        switch self {
        case .generals: return "INI.big"
        case .zeroHour: return "INIZH.big"
        }
    }

    var secondDiscCabinet: String {
        switch self {
        case .generals: return "Data2.cab"
        case .zeroHour: return "Language.cab"
        }
    }
}

enum DiscSlot: Int, CaseIterable, Identifiable {
    case generalsFirst
    case generalsSecond
    case zeroHourFirst
    case zeroHourSecond

    static func slot(for game: DiscGame, firstDisc: Bool) -> DiscSlot {
        switch game {
        case .generals: return firstDisc ? .generalsFirst : .generalsSecond
        case .zeroHour: return firstDisc ? .zeroHourFirst : .zeroHourSecond
        }
    }

    var id: Int { rawValue }

    var game: DiscGame {
        switch self {
        case .generalsFirst, .generalsSecond: return .generals
        case .zeroHourFirst, .zeroHourSecond: return .zeroHour
        }
    }

    var isFirstDisc: Bool {
        self == .generalsFirst || self == .zeroHourFirst
    }

    var title: String {
        switch self {
        case .generalsFirst: return L10n.disc.generalsFirst
        case .generalsSecond: return L10n.disc.generalsSecond
        case .zeroHourFirst: return L10n.disc.zeroHourFirst
        case .zeroHourSecond: return L10n.disc.zeroHourSecond
        }
    }

    var hint: String {
        switch self {
        case .generalsFirst: return L10n.disc.generalsFirstHint
        case .generalsSecond: return L10n.disc.generalsSecondHint
        case .zeroHourFirst: return L10n.disc.zeroHourFirstHint
        case .zeroHourSecond: return L10n.disc.zeroHourSecondHint
        }
    }
}
