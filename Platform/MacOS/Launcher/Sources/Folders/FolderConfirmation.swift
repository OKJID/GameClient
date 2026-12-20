import Foundation

enum FolderConfirmation: Identifiable {
    case clear(FolderAnchor, FolderClearScope)
    case removeMod(GameProfile, URL)

    var id: String {
        switch self {
        case .clear(let anchor, let scope): return "clear:\(anchor.rawValue):\(scope.rawValue)"
        case .removeMod(let profile, let root): return "mod:\(profile.id.rawValue):\(root.path)"
        }
    }

    var title: String {
        switch self {
        case .clear(let anchor, _): return anchor.clearVerb.confirmationTitle(for: anchor)
        case .removeMod(let profile, _): return String(format: L10n.mod.confirmRemoveTitle, profile.displayName)
        }
    }

    var actionTitle: String {
        switch self {
        case .clear(let anchor, _): return anchor.clearVerb.confirmationAction
        case .removeMod: return L10n.mod.remove
        }
    }

    func message(in folders: FolderManager) -> String {
        switch self {
        case .clear(let anchor, let scope): return scope.confirmation(for: anchor, at: folders.location(of: anchor))
        case .removeMod: return L10n.mod.confirmRemoveMsg
        }
    }
}
