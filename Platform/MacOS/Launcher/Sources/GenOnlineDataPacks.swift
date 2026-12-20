import Foundation

struct GenOnlineDataPacks {
    static let communityPatchFileName = "community_patch.gpk"

    private static let communityPatchEnabledKey = "GenOnlineCommunityPatchEnabled"
    private static let communityPatchIncludeList = [
        "data/genonline_zerohour.gpk",
        "data/\(communityPatchFileName)"
    ]

    static var isCommunityPatchEnabled: Bool {
        get {
            UserDefaults.standard.object(forKey: communityPatchEnabledKey) as? Bool ?? SettingsDefaults.genOnlineCommunityPatch
        }
        set {
            UserDefaults.standard.set(newValue, forKey: communityPatchEnabledKey)
        }
    }

    static func communityPatchArguments(installDirectory: URL) -> [String] {
        let patchURL = installDirectory
            .appendingPathComponent("Data")
            .appendingPathComponent(communityPatchFileName)
        guard FileManager.default.fileExists(atPath: patchURL.path) else { return [] }
        guard let overlay = _includeOverlay(communityPatchIncludeList) else { return [] }

        return ["-settings", overlay]
    }

    private static func _includeOverlay(_ packs: [String]) -> String? {
        let settings = ["data": ["include": packs]]
        guard let json = try? JSONSerialization.data(withJSONObject: settings, options: [.withoutEscapingSlashes]) else {
            return nil
        }

        return String(data: json, encoding: .utf8)
    }
}
